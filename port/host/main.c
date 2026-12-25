/* Sephirah: starts the host's side, loads the main program from the disc and runs it. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commdlg.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "host.h"
#include "settings.h"
#include "../text/text.h"

extern void n_program_start(void);     /* src/main/game.c */

Options options = {.region = -1};
static FILE *log_file;
static char folder[MAX_PATH];


void host_log(const char *format, ...) {
    va_list a;
    if (log_file) {
        va_start(a, format);
        vfprintf(log_file, format, a);
        va_end(a);
        fputc('\n', log_file);
        fflush(log_file);
    }
}

void host_end(const char *why) {
    if (why) {
        host_log("ended: %s", why);
        if (!options.frames) {
            MessageBoxA(0, why, "Sephirah", MB_OK | MB_ICONINFORMATION);
        }
    }
    host_log("%u pictures, %d functions missing", video_blanks(), patch_missing());
    ExitProcess(why ? 1 : 0);
}

/* Starts again without a disc, so that it asks for one. */
void host_again(void) {
    char name[MAX_PATH + 16], line[MAX_PATH + 2];
    STARTUPINFOA how = {sizeof how};
    PROCESS_INFORMATION what;
    snprintf(name, sizeof name, "%s\\sephirah.ini", folder);
    WritePrivateProfileStringA("sephirah", "disc", "", name);
    fclose(log_file);
    log_file = 0;
    GetModuleFileNameA(0, name, sizeof name);
    snprintf(line, sizeof line, "\"%s\"", name);
    CreateProcessA(name, line, 0, 0, 0, 0, 0, folder, &how, &what);
    ExitProcess(0);
}

/* The console's processor goes on after a division by 0: the result is -1 (1 for a negative number), the rest is the number. A PC's processor stops, so the
 * result is put in here and the instruction skipped. */
static int divided_by_0(CONTEXT *c) {
    const unsigned char *p = (const unsigned char *)c->Eip;
    int length = 2, sign, small = 0;
    if (*p == 0x66) {
        small = 1;
        p++;
        length++;
    }
    if (*p != 0xf7 || (p[1] >> 3 & 7) < 6) {
        return 0;
    }
    sign = (p[1] >> 3 & 7) == 7;
    if ((p[1] & 0xc0) != 0xc0) {                /* the divisor is in memory: how long is its address? */
        int place = p[1] >> 6, base = p[1] & 7;
        if (base == 4) {
            length++;
            base = p[2] & 7;
        }
        length += place == 1 ? 1 : place == 2 || base == 5 ? 4 : 0;
    }
    if (small) {
        c->Edx = (c->Edx & ~0xffff) | (c->Eax & 0xffff);
        c->Eax = (c->Eax & ~0xffff) | (sign && (short)c->Eax < 0 ? 1 : 0xffff);
    } else {
        c->Edx = c->Eax;
        c->Eax = sign && (int)c->Eax < 0 ? 1 : 0xffffffff;
    }
    c->Eip += length;
    return 1;
}

/* On the console the memory begins at address 0 as well as at 0x80000000, so the game may read through a pointer that is 0 and never know. Here
 * nothing is at 0: the register with the address is moved to 0x80000000 for this one instruction, and put back after it. */
static DWORD moved_value;
static int g_moved = -1;

static DWORD *register_of(CONTEXT *c, int n) {
    switch (n) {
    case 0: return &c->Eax;
    case 1: return &c->Ecx;
    case 2: return &c->Edx;
    case 3: return &c->Ebx;
    case 4: return &c->Esp;
    case 5: return &c->Ebp;
    case 6: return &c->Esi;
    }
    return &c->Edi;
}

static int low_address(EXCEPTION_RECORD *r, CONTEXT *c) {
    const unsigned char *p = (const unsigned char *)c->Eip;
    int n;
    if (r->ExceptionInformation[1] >= 0x200000 || g_moved >= 0) {
        return 0;
    }
    while (*p == 0x66 || *p == 0xf2 || *p == 0xf3) {
        p++;
    }
    p += *p == 0x0f ? 2 : 1;                    /* the instruction; then what it works on */
    n = *p & 7;
    if (*p >> 6 == 3 || (*p >> 6 == 0 && n == 5)) {
        return 0;
    }
    if (n == 4) {
        n = p[1] & 7;
        if (n == 5 && *p >> 6 == 0) {
            return 0;
        }
    }
    if (n == 4) {
        return 0;
    }
    moved_value = *register_of(c, n);
    *register_of(c, n) += 0x80000000;
    g_moved = n;
    c->EFlags |= 0x100;                         /* stop after one instruction */
    return 1;
}

static int low_address_done(CONTEXT *c) {
    if (g_moved < 0) {
        return 0;
    }
    if (*register_of(c, g_moved) == moved_value + 0x80000000) {      /* (else the instruction loaded something into it) */
        *register_of(c, g_moved) = moved_value;
    }
    g_moved = -1;
    c->EFlags &= ~0x100;
    return 1;
}

/* --watch ADDRESS: who writes to these four bytes? For the search for mistakes. */
static int watched(CONTEXT *c) {
    static unsigned before, count;
    unsigned now;
    if (!options.watch || !(c->Dr6 & 1)) {
        return 0;
    }
    c->Dr6 = 0;
    now = *(unsigned *)options.watch;
    if (now != before && count < 200) {
        count++;
        host_log("%u: %08x becomes %08x before %08lx", video_blanks(), before, now, c->Eip);
    }
    before = now;
    return 1;
}

static void watch_start(void) {
    CONTEXT c;
    c.ContextFlags = CONTEXT_DEBUG_REGISTERS;
    GetThreadContext(GetCurrentThread(), &c);
    c.Dr0 = options.watch;
    c.Dr7 = 0xd0001;                            /* four bytes, written */
    SetThreadContext(GetCurrentThread(), &c);
}

/* Where it went wrong, for the log: which of our functions, by its place in the program. */
static LONG CALLBACK crashed(EXCEPTION_POINTERS *e) {
    static int once;
    const EXCEPTION_RECORD *r = e->ExceptionRecord;
    char text[512];
    unsigned *stack = (unsigned *)e->ContextRecord->Esp;
    int i, n = 0;
    if ((r->ExceptionCode == STATUS_INTEGER_DIVIDE_BY_ZERO || r->ExceptionCode == STATUS_INTEGER_OVERFLOW) && divided_by_0(e->ContextRecord)) {
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    if ((r->ExceptionCode == STATUS_ACCESS_VIOLATION && low_address(r, e->ContextRecord)) || (r->ExceptionCode == STATUS_SINGLE_STEP && low_address_done(e->ContextRecord))) {
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    if (r->ExceptionCode == STATUS_SINGLE_STEP && watched(e->ContextRecord)) {
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    if ((r->ExceptionCode & 0xf0000000) != 0xc0000000 || once++) {
        return EXCEPTION_CONTINUE_SEARCH;
    }
    host_log("crash %08lx at %p, address %08lx", r->ExceptionCode, r->ExceptionAddress, r->NumberParameters > 1 ? r->ExceptionInformation[1] : 0);
    for (i = 0; i < 400 && n < 24 && !IsBadReadPtr(stack + i, 4); i++) {
        if (stack[i] > 0x401000 && stack[i] < 0x500000) {
            host_log("  %08x", stack[i]);
            n++;
        }
    }
    snprintf(text, sizeof text, "Something went wrong (%08lx at %p).\nThe details are in sephirah.log.", r->ExceptionCode, r->ExceptionAddress);
    host_end(text);
    return EXCEPTION_CONTINUE_SEARCH;
}

/* --region 105: the game's own number of the region and floor is set just before it chooses the first floor. */
extern void *n_floor_choose(void);              /* src/main/floors.c */
static void *choose_region(void) {
    if (options.region >= 0) {
        *(unsigned short *)0x800bf698 = options.region;
    }
    return n_floor_choose();
}

static void test_region(void) {
    static PortFunction list[2];
    list[0].at = 0x80029f68;
    list[0].function = choose_region;
    patch_program(list);
}

const char *host_folder(void) { return folder; }

/* The disc is asked for once and remembered in sephirah.ini beside the program. */
static void disc_choose(void) {
    static char path[1024];
    char ini[MAX_PATH + 16], why[1200] = "";
    snprintf(ini, sizeof ini, "%s\\sephirah.ini", folder);
    if (options.disc) {
        if (!disc_open(options.disc, why, sizeof why)) {
            host_end(why);
        }
        return;
    }
    GetPrivateProfileStringA("sephirah", "disc", "", path, sizeof path, ini);
    while (!path[0] || !disc_open(path, why, sizeof why)) {
        OPENFILENAMEA o;
        if (path[0]) {
            MessageBoxA(0, why, "Sephirah", MB_OK | MB_ICONWARNING);
        }
        memset(&o, 0, sizeof o);
        path[0] = 0;
        o.lStructSize = sizeof o;
        o.lpstrFilter = "Disc image (*.cue, *.bin)\0*.cue;*.bin\0";
        o.lpstrFile = path;
        o.nMaxFile = sizeof path;
        o.lpstrTitle = "Choose your disc image of Baroque (SLPM-86341)";
        o.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY;
        if (!GetOpenFileNameA(&o)) {
            host_end(0);
        }
    }
    WritePrivateProfileStringA("sephirah", "disc", path, ini);
}

int main(int argc, char **argv) {
    char name[MAX_PATH + 16];
    unsigned sector, size, i;
    unsigned *head;
    static unsigned char first[2048];
    int k;
    /* before anything else can take the place */
    k = memory_start();
    GetModuleFileNameA(0, folder, sizeof folder);
    *strrchr(folder, '\\') = 0;
    snprintf(name, sizeof name, "%s\\sephirah.log", folder);
    log_file = fopen(name, "w");
    for (i = 1; i < (unsigned)argc; i++) {
        if (!strcmp(argv[i], "--disc") && i + 1 < (unsigned)argc) {
            options.disc = argv[++i];
        } else if (!strcmp(argv[i], "--region") && i + 1 < (unsigned)argc) {
            options.region = strtoul(argv[++i], 0, 16);
        } else if (!strcmp(argv[i], "--frames") && i + 1 < (unsigned)argc) {
            options.frames = atoi(argv[++i]);
        } else if (!strcmp(argv[i], "--shots") && i + 1 < (unsigned)argc) {
            options.shots = argv[++i];
        } else if (!strcmp(argv[i], "--keys") && i + 1 < (unsigned)argc) {
            options.keys = argv[++i];
        } else if (!strcmp(argv[i], "--sound") && i + 1 < (unsigned)argc) {
            options.sound = argv[++i];
        } else if (!strcmp(argv[i], "--watch") && i + 1 < (unsigned)argc) {
            options.watch = strtoul(argv[++i], 0, 16);
        } else if (!strcmp(argv[i], "--items") && i + 1 < (unsigned)argc) {
            options.items = argv[++i];
            options.items_from = 750;
        } else if (!strcmp(argv[i], "--fast")) {
            options.fast = 1;
        }
    }
    AddVectoredExceptionHandler(1, crashed);
    if (!k) {
        host_end("Windows did not give the game its memory. Please start it again.");
    }
    settings_load();
    disc_choose();
    disc_find("\\SLPM_863.41;1", &sector, &size);
    disc_read(sector, 1, first);
    head = (unsigned *)first;                   /* Sony's header: 0x18 where to, 0x1c how much, 0x28 and 0x2c what is to be cleared */
    disc_read(sector + 1, (size - 1) / 2048, (void *)head[6]);
    memset((void *)head[10], 0, head[11]);
    patch_program(port_functions_main);
    if (disc_find("\\ETC\\FONT.BIN;1", &sector, &size)) {    /* its signs for the controller's buttons stand among our letters */
        static const short signs[6] = {0xf5, 0xf3, 0xf2, 0xb7, 0xf6, 0xf7};
        static unsigned char font[72 * 1024];
        disc_read(sector, size / 2048 < 36 ? (size + 2047) / 2048 : 36, font);
        text_game_font(font, signs);
    }
    if (options.region >= 0) {
        test_region();
    }
    if (!video_start()) {
        host_end("The window cannot be opened.");
    }
    if (options.watch) {
        watch_start();
    }
    n_program_start();
    return 0;
}
