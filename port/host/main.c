/* Sephirah: starts the host's side, loads the main program from the disc and runs it. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commdlg.h>
#include <SDL3/SDL.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "host.h"
#include "../text/text.h"
#include "../text/saturn.h"
#include "settings.h"
#include "../text/text.h"

EITHER_SIDE extern void n_program_start(void);     /* src/main/game.c */

Options options = {.region = -1, .rules = -1};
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
    limits_report();
    host_log("%u pictures, %d functions missing", video_blanks(), patch_missing());
    ExitProcess(why ? 1 : 0);
}

static int argc;
static char **argv;

/* Starts again without a disc, so that it asks for one. */
void host_again(int setup) {
    char name[MAX_PATH + 16], line[MAX_PATH + 20];
    STARTUPINFOA how = {sizeof how};
    PROCESS_INFORMATION what;
    snprintf(name, sizeof name, "%s" SLASH "sephirah.ini", folder);
    WritePrivateProfileStringA("sephirah", setup ? "setup" : "disc", setup ? "0" : "", name);        /* asks for it again */
    fclose(log_file);
    log_file = 0;
    GetModuleFileNameA(0, name, sizeof name);
    snprintf(line, sizeof line, "\"%s\"", name);
    CreateProcessA(name, line, 0, 0, 0, 0, 0, folder, &how, &what);
    ExitProcess(0);
}

/* A new version of it is in its place (update.c). */
void host_restart(const char *program) {
    settings_save();
    fclose(log_file);
    log_file = 0;
#ifdef __linux__
    argv[0] = (char *)program;
    SDL_Quit();
    execv(program, argv);
#else
    {
        STARTUPINFOA how = {sizeof how};
        PROCESS_INFORMATION what;
        CreateProcessA(program, _strdup(GetCommandLineA()), 0, 0, 0, 0, 0, folder, &how, &what);
    }
#endif
    ExitProcess(0);
}

/* One instruction of ours, as far as it is needed here: what stands before it, and where the byte is that says what it works on. */
#ifdef WIDE_POINTERS
typedef DWORD64 Register;
#define PLACE Rip
#define STACK Rsp
#else
typedef DWORD Register;
#define PLACE Eip
#define STACK Esp
#endif
typedef struct { const unsigned char *what; int small, reg_more, base_more; } Instruction;

static Instruction instruction_at(const CONTEXT *c) {
    Instruction i = {(const unsigned char *)c->PLACE};
    while (*i.what == 0x66 || *i.what == 0x67 || *i.what == 0xf2 || *i.what == 0xf3) {
        i.small |= *i.what++ == 0x66;
    }
#ifdef WIDE_POINTERS
    if (*i.what >> 4 == 4) {                    /* registers 8 to 15 */
        i.reg_more = (*i.what & 4) << 1;
        i.base_more = (*i.what++ & 1) << 3;
    }
#endif
    return i;
}

static Register *register_of(CONTEXT *c, int n) {
#ifdef WIDE_POINTERS
    return &c->Rax + n;                         /* they lie in the order of their numbers */
#else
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
#endif
}

/* The console's processor goes on after a division by 0: the result is -1 (1 for a negative number), the rest is the number. A PC's processor stops, so the
 * result is put in here and the instruction skipped. */
static int divided_by_0(CONTEXT *c) {
    Instruction in = instruction_at(c);
    const unsigned char *p = in.what;
    Register *a = register_of(c, 0), *d = register_of(c, 2);
    int length = 2, sign;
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
    if (in.small) {
        *d = (*d & ~(Register)0xffff) | (*a & 0xffff);
        *a = (*a & ~(Register)0xffff) | (sign && (short)*a < 0 ? 1 : 0xffff);
    } else {
        *d = (unsigned)*a;
        *a = sign && (int)*a < 0 ? 1 : 0xffffffff;
    }
    c->PLACE = (Register)(size_t)(p + length);
    return 1;
}

/* On the console the memory begins at address 0 as well as at 0x80000000, so the game may read through a pointer that is 0 and never know. Here
 * nothing is at 0: the register with the address is moved to 0x80000000 for this one instruction, and put back after it. */
static Register moved_value;
static int g_moved = -1;

static int low_address(EXCEPTION_RECORD *r, CONTEXT *c) {
    Instruction in = instruction_at(c);
    const unsigned char *p = in.what;
    int n;
    if (r->ExceptionInformation[1] >= 0x200000 || g_moved >= 0) {
        return 0;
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
    n += in.base_more;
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
    now = *(unsigned *)(size_t)options.watch;
    if (now != before && count < 200) {
        count++;
        host_log("%u: %08x becomes %08x before %08x", video_blanks(), before, now, (unsigned)c->PLACE);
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
    EXCEPTION_RECORD *r = e->ExceptionRecord;
    char text[512];
    Register *stack = (Register *)e->ContextRecord->STACK;
    const Register from = (Register)(size_t)GetModuleHandleA(0) + 0x1000;
    int i, n = 0;
    if (r->ExceptionCode == STATUS_ACCESS_VIOLATION && r->ExceptionInformation[1] == (size_t)e->ContextRecord->PLACE) {
        host_log("no code at %08x", (unsigned)e->ContextRecord->PLACE);      /* a jump went wrong: nothing can be read there */
    } else if ((r->ExceptionCode == STATUS_INTEGER_DIVIDE_BY_ZERO || r->ExceptionCode == STATUS_INTEGER_OVERFLOW) && divided_by_0(e->ContextRecord)) {
        return EXCEPTION_CONTINUE_EXECUTION;
    } else if ((r->ExceptionCode == STATUS_ACCESS_VIOLATION && low_address(r, e->ContextRecord)) || (r->ExceptionCode == STATUS_SINGLE_STEP && low_address_done(e->ContextRecord))) {
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    if (r->ExceptionCode == STATUS_SINGLE_STEP && watched(e->ContextRecord)) {
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    if ((r->ExceptionCode & 0xf0000000) != 0xc0000000 || once++) {
        return EXCEPTION_CONTINUE_SEARCH;
    }
    host_log("crash %08x at %p, address %p", (unsigned)r->ExceptionCode, r->ExceptionAddress, r->NumberParameters > 1 ? (void *)r->ExceptionInformation[1] : 0);
    for (i = 0; i < 400 && n < 24 && !IsBadReadPtr(stack + i, sizeof *stack); i++) {
        if (stack[i] > from && stack[i] < from + 0x300000) {
            host_log("  %08x", (unsigned)stack[i]);
            n++;
        }
    }
    snprintf(text, sizeof text, "The game crashed (%08x at %p).\nSee sephirah.log for details.", (unsigned)r->ExceptionCode, r->ExceptionAddress);
    host_end(text);
    return EXCEPTION_CONTINUE_SEARCH;
}

const char *host_folder(void) { return folder; }

static char game_disc[1024];                    /* once it is open */
static int setting_up;
static char line_unused[1200];

/* The first start, and whenever the player asks for it: a setup in place of the bare question for the disc. */
static int setup_wanted(void) {
    char ini[MAX_PATH + 16], path[4];
    int done;
    snprintf(ini, sizeof ini, "%s" SLASH "sephirah.ini", folder);
    done = GetPrivateProfileIntA("sephirah", "setup", -1, ini);
    GetPrivateProfileStringA("sephirah", "disc", "", path, sizeof path, ini);
    return options.setup || !options.frames && !options.disc && (!done || done < 0 && !path[0]);
}

EITHER_SIDE int host_game_disc(void) { return !game_disc[0] ? 0 : disc_is_patched() ? 2 : 1; }

static int game_try(const char *path, char *why, int size) {
    char before[1024];
    snprintf(before, sizeof before, "%s", game_disc);
    game_disc[0] = 0;
    if (disc_open(path, why, size)) {
        snprintf(game_disc, sizeof game_disc, "%s", path);
        return 1;
    }
    if (before[0] && disc_open(before, line_unused, sizeof line_unused)) {
        snprintf(game_disc, sizeof game_disc, "%s", before);
    }
    return 0;
}

static int disc_ask(char *path, int size) {
    OPENFILENAMEA o;
    memset(&o, 0, sizeof o);
    path[0] = 0;
    o.lStructSize = sizeof o;
    o.lpstrFilter = "Disc image (*.cue, *.bin)\0*.cue;*.bin\0";
    o.lpstrFile = path;
    o.nMaxFile = size;
    o.lpstrTitle = "Select Baroque Disc Image (SLPM-86341)";
    o.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY;
    return GetOpenFileNameA(&o);
}

static void others_find(int again);

/* The disc is asked for once and remembered in sephirah.ini beside the program. */
static void disc_choose(void) {
    static char path[1024];
    char ini[MAX_PATH + 16], why[1200] = "";
    snprintf(ini, sizeof ini, "%s" SLASH "sephirah.ini", folder);
    if (options.disc) {
        if (!disc_open(options.disc, why, sizeof why)) {
            host_end(why);
        }
        return;
    }
    GetPrivateProfileStringA("sephirah", "disc", "", path, sizeof path, ini);
    while (!path[0] || !disc_open(path, why, sizeof why)) {
        if (path[0]) {
            MessageBoxA(0, why, "Sephirah", MB_OK | MB_ICONWARNING);
        }
        if (!disc_ask(path, sizeof path)) {
            host_end(0);
        }
    }
    WritePrivateProfileStringA("sephirah", "disc", path, ini);
}

/* In the setup. */
void host_choose_game(void) {
    static char path[1024];
    char why[1200] = "";
    if (disc_ask(path, sizeof path) && !game_try(path, why, sizeof why)) {
        MessageBoxA(0, why, "Sephirah", MB_OK | MB_ICONWARNING);
    } else if (path[0]) {
        others_find(1);                         /* beside it may be others */
    }
}

/* ---- the discs with English conversations (port/text/dialogue.c): looked for once near the program and the game's disc, or chosen in the menu ---- */

static const char *const other_names[] = {"fan_disc", "remake_disc", "saturn_disc", "japanese_disc", "saturn_patch", "remake_disc_japan"};

static void other_keep(int which) {
    char ini[MAX_PATH + 16];
    if (!options.frames) {
        snprintf(ini, sizeof ini, "%s" SLASH "sephirah.ini", folder);
        WritePrivateProfileStringA("sephirah", other_names[which - 1], dialogue_where(which), ini);
    }
}

/* The Japanese disc of the Saturn is better than the one with the English patch, which can be there beside it. */
static int missing(int which) { return !dialogue_have(which) || which == 3 && saturn_patched() || which == 5 && !saturn_fan_apart() || which == 4 && setting_up && !dialogue_where(4)[0]; }
static int missing_any(void) { return missing(1) || missing(2) || missing(3) || missing(4) || missing(5) || missing(6); }

static int other_try(int which, const char *path) {
    if (which == 3 && dialogue_have(3)) {       /* only for the Japanese one, then */
        return saturn_is_japanese(path) && dialogue_open(3, path) > 0;
    }
    return dialogue_open(which, path) > 0;
}

static void look_in(const char *place, int deeper) {
    char name[1100];
    WIN32_FIND_DATAA f;
    HANDLE h;
    int which;
    snprintf(name, sizeof name, "%s" SLASH "*", place);
    h = FindFirstFileA(name, &f);
    if (h == INVALID_HANDLE_VALUE) {
        return;
    }
    do {
        const char *end = strrchr(f.cFileName, '.');
        snprintf(name, sizeof name, "%s" SLASH "%s", place, f.cFileName);
        if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (deeper && f.cFileName[0] != '.') {
                look_in(name, 0);
            }
        } else if (end && !_stricmp(end, ".xdelta") && f.nFileSizeLow > 1 << 20) {       /* the fans' patch by itself */
            for (which = 1; which <= 5; which += 4) {
                if (missing(which) && dialogue_open(which, name) > 0) {
                    other_keep(which);
                    break;
                }
            }
        } else if (end && (!_stricmp(end, ".bin") || !_stricmp(end, ".iso") || !_stricmp(end, ".img")) && (f.nFileSizeHigh || f.nFileSizeLow > 100 << 20)) {
            for (which = 1; which <= 6; which++) {
                if (missing(which) && other_try(which, name)) {
                    other_keep(which);
                    break;
                }
            }
        }
    } while (missing_any() && FindNextFileA(h, &f));
    FindClose(h);
}

static void look_around(const char *ini);
static void others_find(int again) {
    char ini[MAX_PATH + 16], path[1024];
    int which;
    snprintf(ini, sizeof ini, "%s" SLASH "sephirah.ini", folder);
    for (which = 1; which <= 6 && !again; which++) {
        if (options.other[which - 1]) {
            dialogue_open(which, options.other[which - 1]);
            continue;
        }
        GetPrivateProfileStringA("sephirah", other_names[which - 1], "", path, sizeof path, ini);
        if (path[0]) {
            dialogue_open(which, path);
        }
    }
    if (options.frames || !setting_up && dialogue_have(1) && dialogue_have(2) && dialogue_have(3) && (!missing_any() || GetPrivateProfileIntA("sephirah", "looked", 0, ini) >= 5)) {
        return;
    }
    WritePrivateProfileStringA("sephirah", "looked", "5", ini);         /* 2: also for the Saturn's disc with the patch; 3: for the Japanese one beside a patched one; 4: the same for the Saturn; 5: for the Japanese PS2 disc */
    if (saturn_patched() && missing(5)) {       /* until 2026-12-27 it was the only one: it stays for its texts */
        snprintf(path, sizeof path, "%s", dialogue_where(3));
        if (dialogue_open(5, path) > 0) {
            other_keep(5);
        }
    }
    look_around(ini);
    if (missing(5) && !saturn_patched() && dialogue_have(3)) {  /* a patch may have been met before the disc it is for */
        look_around(ini);
    }
}

static void look_around(const char *ini) {
    char place[1024];
    char *cut;
    snprintf(place, sizeof place, "%s", folder);
    look_in(place, 0);
    cut = strrchr(place, SLASH[0]);
    if (cut && cut > place + DRIVE) {               /* not a whole drive */
        *cut = 0;
        look_in(place, 1);
    }
    if (setting_up) {
        snprintf(place, sizeof place, "%s", game_disc);
    } else {
        GetPrivateProfileStringA("sephirah", "disc", "", place, sizeof place, ini);
    }
    cut = strrchr(place, SLASH[0]);
    if (cut && cut > place + DRIVE) {
        *cut = 0;
        look_in(place, 0);
        cut = strrchr(place, SLASH[0]);
        if (cut && cut > place + DRIVE) {
            *cut = 0;
            look_in(place, 1);
        }
    }
}

/* The player chooses one: 1 = it can be used. */
int host_choose_other(int which) {
    static char path[1024];
    OPENFILENAMEA o;
    const char *end;
    int ok;
    memset(&o, 0, sizeof o);
    path[0] = 0;
    o.lStructSize = sizeof o;
    o.lpstrFilter = which == 1 || which == 5 ? "Patch or patched disc image (*.xdelta, *.bin)\0*.xdelta;*.bin;*.img\0" : which != 2 ? "Disc image (*.bin)\0*.bin;*.img\0" : "Disc image (*.iso)\0*.iso;*.bin\0";
    o.lpstrFile = path;
    o.nMaxFile = sizeof path;
    o.lpstrTitle = which == 1 ? "Select Fan Patch 1.0.2 (.xdelta) or Patched Disc Image (Track 1)" : which == 5 ? "Select Saturn Fan Patch (.xdelta) or Patched Saturn Disc Image (Track 1)" : which == 4 ? "Select Japanese PS1 Disc Image (Track 1)" : which == 3 ? "Select Baroque Saturn Disc Image (Track 1)" : "Select Baroque PS2 Disc Image (USA or Japan)";
    o.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY;
    if (!GetOpenFileNameA(&o)) {
        return 0;
    }
    ok = dialogue_open(which, path);
    if (which == 2 && ok <= 0 && dialogue_open(6, path) > 0) {      /* the same row takes both */
        other_keep(6);
        return 1;
    }
    if (ok > 0) {
        other_keep(which);
        if (which == 3 && !saturn_fan_apart() && dialogue_where(5)[0]) {        /* a patch is read through the disc */
            dialogue_open(5, dialogue_where(5));
        }
        return 1;
    }
    end = strrchr(path, '.');
    MessageBoxA(0, which == 1 ? (ok ? "Unsupported fan translation version. Version 1.0.2 is required."
        : end && !_stricmp(end, ".xdelta") ? "This patch cannot be used. It requires the original Japanese disc as the PS1 Disc."
        : "Fan translation not found. Select patch 1.0.2 (.xdelta), or Track 1 (.bin) with it applied.")
        : which == 3 ? (ok ? "Unsupported Saturn disc version. Baroque for Saturn (Japan, T-33901G) is required." : "Not a Baroque Saturn disc image. Select Track 1 (.bin).")
        : which == 5 ? (ok ? "Unsupported fan patch version for the Saturn disc." : end && !_stricmp(end, ".xdelta") ? "This patch cannot be used. It requires the original Japanese Saturn disc as the Saturn Disc."
            : "Saturn fan translation not found. Select the Saturn patch (.xdelta), or Track 1 (.bin) of a Saturn disc with it applied.")
        : which == 4 ? "Not the original Japanese PS1 disc image. Select Track 1 (.bin) without the patch." : "Not a disc image of the PS2 version (USA or Japan).", "Sephirah", MB_OK | MB_ICONWARNING);
    return 0;
}

/* Before the game: which discs there are, how it looks, what it plays like (port/host/menu.c draws it). */
static void setup(void) {
    char ini[MAX_PATH + 16], path[1024];
    int had;
    snprintf(ini, sizeof ini, "%s" SLASH "sephirah.ini", folder);
    setting_up = 1;
    GetPrivateProfileStringA("sephirah", "disc", "", path, sizeof path, ini);
    had = path[0] != 0;
    if (options.disc || path[0]) {
        game_try(options.disc ? options.disc : path, line_unused, sizeof line_unused);
    }
    others_find(0);
    if (!game_disc[0] && (dialogue_where(4)[0] || dialogue_have(1))) {      /* one of those near the program is a game's disc too */
        snprintf(path, sizeof path, "%s", dialogue_where(dialogue_where(4)[0] ? 4 : 1));
        if (game_try(path, line_unused, sizeof line_unused) && missing(1)) {    /* the fans' patch is read through the game's disc, which was not known yet */
            others_find(1);
        }
    }
    if (!video_start()) {
        host_end("Failed to create the window.");
    }
    video_setup((int)GetPrivateProfileIntA("sephirah", "setup", -1, ini) < 0 && !had);
    setting_up = 0;
    if (!options.frames) {
        WritePrivateProfileStringA("sephirah", "disc", game_disc, ini);
        WritePrivateProfileStringA("sephirah", "setup", "1", ini);
        WritePrivateProfileStringA("sephirah", "looked", "5", ini);
    }
}


static void begin(void) {
    char name[MAX_PATH + 16];
    unsigned sector, size, i;
    unsigned *head;
    static unsigned char first[2048];
    int k, ready;
    /* before anything else can take the place */
    k = memory_start();
#ifdef __linux__
    if (!k) {
        start_again(argv);
    }
#endif
    GetModuleFileNameA(0, folder, sizeof folder);
    *strrchr(folder, SLASH[0]) = 0;
    snprintf(name, sizeof name, "%s" SLASH "sephirah.log", folder);
    log_file = fopen(name, "w");
    host_log("Sephirah %s, %d bits, %s", SEPHIRAH_VERSION, (int)sizeof(void *) * 8, SLASH[0] == '/' ? "Linux" : "Windows");
#ifdef __linux__
    if ((i = started_again()) != 0) {
        host_log("begun again for its places in memory: %u", i);
    }
#endif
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
        } else if (!strcmp(argv[i], "--mouse") && i + 1 < (unsigned)argc) {
            options.mouse = argv[++i];
        } else if (!strcmp(argv[i], "--press") && i + 1 < (unsigned)argc) {
            options.press = argv[++i];
        } else if (!strcmp(argv[i], "--sound") && i + 1 < (unsigned)argc) {
            options.sound = argv[++i];
        } else if (!strcmp(argv[i], "--watch") && i + 1 < (unsigned)argc) {
            options.watch = strtoul(argv[++i], 0, 16);
        } else if (!strcmp(argv[i], "--warp") && i + 1 < (unsigned)argc) {
            options.warp = NARROW(_strdup(argv[++i]));
        } else if (!strcmp(argv[i], "--items") && i + 1 < (unsigned)argc) {
            options.items = NARROW(_strdup(argv[++i]));
            options.items_from = 750;
        } else if (!strcmp(argv[i], "--film") && i + 1 < (unsigned)argc) {      /* tests: this one in place of the first one, END03A,795 */
            options.film = NARROW(_strdup(argv[++i]));
        } else if (!strcmp(argv[i], "--say") && i + 1 < (unsigned)argc) {
            options.say = NARROW(_strdup(argv[++i]));
        } else if (!strcmp(argv[i], "--tour") && i + 1 < (unsigned)argc) {
            options.tour = atoi(argv[++i]);
        } else if (!strcmp(argv[i], "--fan") && i + 1 < (unsigned)argc) {
            options.other[0] = argv[++i];
        } else if (!strcmp(argv[i], "--remake") && i + 1 < (unsigned)argc) {
            options.other[1] = argv[++i];
        } else if (!strcmp(argv[i], "--saturn") && i + 1 < (unsigned)argc) {
            options.other[2] = argv[++i];
        } else if (!strcmp(argv[i], "--japanese") && i + 1 < (unsigned)argc) {
            options.other[3] = argv[++i];
        } else if (!strcmp(argv[i], "--saturn-patch") && i + 1 < (unsigned)argc) {
            options.other[4] = argv[++i];
        } else if (!strcmp(argv[i], "--remake-japan") && i + 1 < (unsigned)argc) {
            options.other[5] = argv[++i];
        } else if (!strcmp(argv[i], "--rules") && i + 1 < (unsigned)argc) {
            options.rules = atoi(argv[++i]);
        } else if (!strcmp(argv[i], "--updates") && i + 1 < (unsigned)argc) {
            options.updates = argv[++i];
        } else if (!strcmp(argv[i], "--unlock")) {
            settings.unlocked = 1;
        } else if (!strcmp(argv[i], "--pad")) {                                  /* tests: a controller that is not there, which says when it rumbles */
            options.pad = 1;
        } else if (!strcmp(argv[i], "--setup")) {
            options.setup = 1;
        } else if (!strcmp(argv[i], "--fast")) {
            options.fast = 1;
        }
    }
    if (!log_file && !options.frames) {         /* a folder that only an administrator may change, or a disc that cannot be written */
        MessageBoxA(0, "Sephirah cannot write to its folder. Settings and saves will not be kept.\n\nMove the folder somewhere you can save files, such as Documents.", "Sephirah", MB_OK | MB_ICONWARNING);
    }
    AddVectoredExceptionHandler(1, crashed);
    if (!k) {
        host_end("Not enough memory available. Restart the program.");
    }
    settings_load();
    ready = setup_wanted();
    if (ready) {
        setup();
    } else {
        disc_choose();
        others_find(0);
    }
    disc_find("\\SLPM_863.41;1", &sector, &size);
    disc_read(sector, 1, first);
    head = (unsigned *)first;                   /* Sony's header: 0x18 where to, 0x1c how much, 0x28 and 0x2c what is to be cleared */
    disc_read(sector + 1, (size - 1) / 2048, (void *)(size_t)head[6]);
    memset((void *)(size_t)head[10], 0, head[11]);
    patch_program(port_functions_main);
    if (disc_find("\\ETC\\FONT.BIN;1", &sector, &size)) {    /* its signs for the controller's buttons stand among our letters */
        static const short signs[6] = {0xf5, 0xf3, 0xf2, 0xb7, 0xf6, 0xf7};
        static unsigned char font[72 * 1024];
        disc_read(sector, size / 2048 < 36 ? (size + 2047) / 2048 : 36, font);
        text_game_font(font, signs);
    }
    if (!ready && !video_start()) {
        host_end("Failed to create the window.");
    }
    update_look();
    if (options.watch) {
        watch_start();
    }
    n_program_start();
    ExitProcess(0);
}

int main(int count, char **words) {
    argc = count;
    argv = words;
#ifdef WIDE_POINTERS
    if (!low_start()) {
#ifdef __linux__
        start_again(words);
#endif
        MessageBoxA(0, "Not enough memory available. Restart the program.", "Sephirah", MB_OK | MB_ICONWARNING);
        return 1;
    }
    low_stack(begin);
#endif
    begin();
    return 0;
}
