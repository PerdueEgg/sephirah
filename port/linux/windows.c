/* What port/ asks of Windows, on Linux (windows.h). */
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/personality.h>
#include <sys/stat.h>
#include <sys/uio.h>
#include <time.h>
#include <ucontext.h>
#include <SDL3/SDL.h>
#include "windows.h"
#include "../host/host.h"

/* ---- memory ---- */

#ifndef MAP_FIXED_NOREPLACE
#define MAP_FIXED_NOREPLACE 0x100000
#endif

static void *mapped(void *at, size_t size, int protect, int flags, int file) {
    void *p = mmap(at, size, protect, flags | (at ? MAP_FIXED_NOREPLACE : 0), file, 0);
    if (p != MAP_FAILED && at && p != at) {     /* before Linux 4.17 the place was only a wish */
        munmap(p, size);
        return 0;
    }
    return p == MAP_FAILED ? 0 : p;
}

void *VirtualAlloc(void *at, size_t size, DWORD type, DWORD protect) {
    int can = PROT_READ | PROT_WRITE | (protect == PAGE_EXECUTE_READWRITE ? PROT_EXEC : 0);
    if (type == MEM_COMMIT) {
        return mprotect(at, size, can) ? 0 : at;
    }
    return mapped(at, size, type & MEM_COMMIT ? can : PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | (type & MEM_COMMIT ? 0 : MAP_NORESERVE) | (at ? 0 : MAP_32BIT), -1);       /* the game's side sees it */
}

/* Linux puts the C library's heap at random up to 1 GB behind the program (since 6.9; 32 MB before), and so most often into a place that low.c or memory.c needs. Then the program is begun
 * once more without the chance in it; where that is not allowed (some containers), with new luck each time. Comes back only if nothing helps. */
#define AGAIN "SEPHIRAH_AGAIN"
void start_again(char **words) {
    const char *before = getenv(AGAIN);
    int tried = before ? atoi(before) : 0;
    char n[16];
    if (tried < 60) {
        snprintf(n, sizeof n, "%d", tried + 1);
        setenv(AGAIN, n, 1);
        personality(personality(0xffffffff) | ADDR_NO_RANDOMIZE);
        execv("/proc/self/exe", words);
    }
}
/* It has all its places: programs that it starts itself are to be as always. */
int started_again(void) {
    int tried = getenv(AGAIN) ? atoi(getenv(AGAIN)) : 0;
    if (tried) {
        personality(personality(0xffffffff) & ~ADDR_NO_RANDOMIZE);
        unsetenv(AGAIN);
    }
    return tried;
}

HANDLE CreateFileMappingA(HANDLE file, void *security, DWORD protect, DWORD high, DWORD low, const char *name) {
    int memory = memfd_create("sephirah", MFD_CLOEXEC);
    return memory < 0 || ftruncate(memory, low) ? 0 : (HANDLE)(size_t)(memory + 1);
}

void *MapViewOfFileEx(HANDLE memory, DWORD access, DWORD high, DWORD low, size_t size, void *at) {
    return mapped(at, size, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_SHARED, (int)(size_t)memory - 1);
}

BOOL IsBadReadPtr(const void *p, size_t size) {
    char to[64];
    struct iovec here = {to, size}, there = {(void *)p, size};
    return process_vm_readv(getpid(), &here, 1, &there, 1, 0) != (ssize_t)size;
}

/* ---- sephirah.ini: [section], then lines of name=value ---- */

static char *whole(const char *file) {
    FILE *f = fopen(file, "rb");
    char *text;
    long size;
    if (!f) {
        return 0;
    }
    fseek(f, 0, SEEK_END);
    size = ftell(f);
    rewind(f);
    text = malloc(size + 1);
    if (text) {
        text[fread(text, 1, size, f)] = 0;
    }
    fclose(f);
    return text;
}

static char *line_end(char *p) { return p + strcspn(p, "\n"); }

/* Where the section's lines begin; 0 = there is none. */
static char *section_of(char *text, const char *section) {
    size_t n = strlen(section);
    char *p;
    for (p = text; *p; p = *line_end(p) ? line_end(p) + 1 : line_end(p)) {
        p += strspn(p, " \t");
        if (*p == '[' && !strncasecmp(p + 1, section, n) && p[1 + n] == ']') {
            p = line_end(p);
            return *p ? p + 1 : p;
        }
    }
    return 0;
}

/* The line of this name in the section, and its value; or 0, and `value` is where the section ends. */
static char *line_of(char *p, const char *key, char **value) {
    size_t n = strlen(key);
    char *last = p;                             /* behind the last line that is not empty */
    while (*p) {
        char *line = p, *q = p + strspn(p, " \t");
        if (*q == '[') {
            break;
        }
        p = line_end(p);
        p += *p != 0;
        if (!strncasecmp(q, key, n) && q[n + strspn(q + n, " \t")] == '=') {
            *value = q + n + strspn(q + n, " \t") + 1;
            return line;
        }
        if (*q && *q != '\n' && *q != '\r') {
            last = p;
        }
    }
    *value = last;
    return 0;
}

DWORD GetPrivateProfileStringA(const char *section, const char *key, const char *otherwise, char *to, DWORD size, const char *file) {
    char *text = whole(file), *at = text ? section_of(text, section) : 0, *value;
    if (at && line_of(at, key, &value)) {
        char *end = line_end(value);
        value += strspn(value, " \t");
        while (end > value && isspace((unsigned char)end[-1])) {
            end--;
        }
        *(end > value ? end : value) = 0;
        if (!strncasecmp(value, "z:\\", 3)) {   /* written by the Windows program under Wine: its drive Z is the whole of Linux */
            for (value += 2, end = value; *end; end++) {
                *end = *end == '\\' ? '/' : *end;
            }
        }
        snprintf(to, size, "%s", value);
    } else {
        snprintf(to, size, "%s", otherwise);
    }
    free(text);
    return strlen(to);
}

UINT GetPrivateProfileIntA(const char *section, const char *key, int otherwise, const char *file) {
    char text[40];
    GetPrivateProfileStringA(section, key, "", text, sizeof text, file);
    return text[0] ? (UINT)strtol(text, 0, 10) : (UINT)otherwise;
}

/* Written beside the old file, which it then replaces: so there is always a whole one. */
BOOL WritePrivateProfileStringA(const char *section, const char *key, const char *value, const char *file) {
    char *text = whole(file), *at = text ? section_of(text, section) : 0, *line = 0, *place = 0, *rest, beside[MAX_PATH + 32];
    size_t n = text ? strlen(text) : 0;
    FILE *f;
    int good;
    if (at) {
        line = line_of(at, key, &place);
    }
    if (line) {
        rest = line_end(line);
        rest += *rest != 0;
        place = line;
    } else {
        rest = place = at ? place : text + n;
    }
    snprintf(beside, sizeof beside, "%s.new", file);
    f = fopen(beside, "wb");
    if (!f) {
        free(text);
        return 0;
    }
    if (text) {
        fwrite(text, 1, place - text, f);
        if (place > text && place[-1] != '\n') {
            fputc('\n', f);
        }
    }
    if (!at) {
        fprintf(f, "[%s]\n", section);
    }
    if (value) {
        fprintf(f, "%s=%s\n", key, value);
    }
    if (text) {
        fputs(rest, f);
    }
    good = !ferror(f);
    good = !fclose(f) && good && !rename(beside, file);
    free(text);
    return good;
}

/* ---- files ---- */

typedef struct { struct dirent **names; int count, at; char folder[MAX_PATH]; } Search;

static int not_dots(const struct dirent *d) { return strcmp(d->d_name, ".") && strcmp(d->d_name, ".."); }

BOOL FindNextFileA(HANDLE h, WIN32_FIND_DATAA *found) {
    Search *s = h;
    while (s->at < s->count) {
        const char *name = s->names[s->at++]->d_name;
        char path[MAX_PATH + 260];
        struct stat is;
        snprintf(path, sizeof path, "%s/%s", s->folder, name);
        if (stat(path, &is) || !S_ISDIR(is.st_mode) && !S_ISREG(is.st_mode)) {
            continue;
        }
        found->dwFileAttributes = S_ISDIR(is.st_mode) ? FILE_ATTRIBUTE_DIRECTORY : 0;
        found->nFileSizeHigh = (uint64_t)is.st_size >> 32;
        found->nFileSizeLow = (DWORD)is.st_size;
        snprintf(found->cFileName, sizeof found->cFileName, "%s", name);
        return 1;
    }
    return 0;
}

BOOL FindClose(HANDLE h) {
    Search *s = h;
    while (s->count) {
        (free)(s->names[--s->count]);           /* scandir's: the C library's own memory, not port/host/low.c's */
    }
    (free)(s->names);
    free(s);
    return 1;
}

HANDLE FindFirstFileA(const char *pattern, WIN32_FIND_DATAA *found) {
    Search *s = calloc(1, sizeof *s);
    char *cut;
    snprintf(s->folder, sizeof s->folder, "%s", pattern);
    cut = strrchr(s->folder, '/');
    if (cut) {
        *cut = 0;
    }
    s->count = scandir(s->folder[0] ? s->folder : "/", &s->names, not_dots, alphasort);
    if (s->count < 0) {
        free(s);
        return INVALID_HANDLE_VALUE;
    }
    if (!FindNextFileA(s, found)) {
        FindClose(s);
        return INVALID_HANDLE_VALUE;
    }
    return s;
}

DWORD GetFileAttributesA(const char *path) {
    struct stat is;
    return stat(path, &is) ? INVALID_FILE_ATTRIBUTES : S_ISDIR(is.st_mode) ? FILE_ATTRIBUTE_DIRECTORY : 0;
}

BOOL MoveFileExA(const char *from, const char *to, DWORD flags) {
    FILE *f = fopen(from, "rb");                /* first onto the disk, then in the other's place: after a power cut there is one or the other */
    if (f) {
        fsync(fileno(f));
        fclose(f);
    }
    return !rename(from, to);
}

BOOL DeleteFileA(const char *path) { return !unlink(path); }
BOOL CreateDirectoryA(const char *path, void *security) { return !mkdir(path, 0777); }
DWORD GetLastError(void) { return errno == ENOENT ? ERROR_FILE_NOT_FOUND : errno == ENOTDIR ? ERROR_PATH_NOT_FOUND : 5; }

void GetLocalTime(SYSTEMTIME *t) {
    time_t now = time(0);
    struct tm is;
    localtime_r(&now, &is);
    t->wYear = is.tm_year + 1900;
    t->wMonth = is.tm_mon + 1;
    t->wDayOfWeek = is.tm_wday;
    t->wDay = is.tm_mday;
    t->wHour = is.tm_hour;
    t->wMinute = is.tm_min;
    t->wSecond = is.tm_sec;
    t->wMilliseconds = 0;
}

/* ---- the program ---- */

extern char __executable_start;
HANDLE GetModuleHandleA(const char *name) { return &__executable_start; }

DWORD GetModuleFileNameA(HANDLE module, char *to, DWORD size) {
    ssize_t n = readlink("/proc/self/exe", to, size - 1);
    to[n < 0 ? 0 : n] = 0;
    return n < 0 ? 0 : n;
}

BOOL CreateProcessA(const char *name, char *line, void *a, void *b, BOOL c, DWORD d, void *e, const char *folder, STARTUPINFOA *how, PROCESS_INFORMATION *what) {
    char *const words[] = {(char *)name, 0};
    SDL_Quit();
    execv(name, words);
    return 0;
}

void ExitProcess(UINT result) {
    fflush(0);
    _exit(result);                              /* the sound's thread may still be at work: nothing is taken down before it */
}

/* ---- windows ---- */

int MessageBoxA(HANDLE window, const char *text, const char *title, UINT type) {
    if (!SDL_ShowSimpleMessageBox(type & 0x10 ? SDL_MESSAGEBOX_WARNING : SDL_MESSAGEBOX_INFORMATION, title, text, SDL_GetKeyboardFocus())) {
        fprintf(stderr, "%s: %s\n", title, text);
    }
    return 1;
}

static char chosen[MAX_PATH];
static SDL_AtomicInt answered;                  /* 1 = a file, 2 = none, 3 = there is nothing to ask with */

static void SDLCALL answer(void *data, const char *const *files, int filter) {
    if (files && files[0]) {
        snprintf(chosen, sizeof chosen, "%s", files[0]);
    }
    SDL_SetAtomicInt(&answered, !files ? 3 : files[0] ? 1 : 2);
}

BOOL GetOpenFileNameA(OPENFILENAMEA *o) {
    SDL_PropertiesID how = SDL_CreateProperties();
    SDL_DialogFileFilter filters[2] = {{o->lpstrFilter}, {"All files", "*"}};
    char pattern[100], place[MAX_PATH + 1], *to = pattern;
    const char *p = o->lpstrFilter + strlen(o->lpstrFilter) + 1;        /* "*.cue;*.bin": SDL wants "cue;bin" */
    for (; *p && to < pattern + sizeof pattern - 1; p++) {
        if (*p == '*' && p[1] == '.') {
            p++;
        } else {
            *to++ = *p;
        }
    }
    *to = 0;
    filters[0].pattern = pattern;
    snprintf(place, sizeof place, "%s/", host_folder());
    SDL_InitSubSystem(SDL_INIT_VIDEO);          /* the very first question comes before the window */
    SDL_SetPointerProperty(how, SDL_PROP_FILE_DIALOG_FILTERS_POINTER, filters);
    SDL_SetNumberProperty(how, SDL_PROP_FILE_DIALOG_NFILTERS_NUMBER, 2);
    SDL_SetPointerProperty(how, SDL_PROP_FILE_DIALOG_WINDOW_POINTER, SDL_GetKeyboardFocus());
    SDL_SetStringProperty(how, SDL_PROP_FILE_DIALOG_TITLE_STRING, o->lpstrTitle);
    SDL_SetStringProperty(how, SDL_PROP_FILE_DIALOG_LOCATION_STRING, place);
    SDL_SetAtomicInt(&answered, 0);
    SDL_ShowFileDialogWithProperties(SDL_FILEDIALOG_OPENFILE, answer, 0, how);
    while (!SDL_GetAtomicInt(&answered)) {
        SDL_PumpEvents();
        SDL_Delay(10);
    }
    SDL_DestroyProperties(how);
    if (SDL_GetAtomicInt(&answered) == 3) {
        host_log("no file dialog: %s", SDL_GetError());
        MessageBoxA(0, "Cannot open a file dialog. Install zenity, or put the disc images in the program's folder.", "Sephirah", MB_OK | MB_ICONWARNING);
    }
    if (SDL_GetAtomicInt(&answered) != 1) {
        return 0;
    }
    snprintf(o->lpstrFile, o->nMaxFile, "%s", chosen);
    return 1;
}

/* ---- what goes wrong ---- */

static LONG (*handler)(EXCEPTION_POINTERS *e);

static void caught(int signal, siginfo_t *info, void *context) {
    static const struct { int there; size_t here; } registers[] = {
        {REG_RAX, offsetof(CONTEXT, Rax)}, {REG_RCX, offsetof(CONTEXT, Rcx)}, {REG_RDX, offsetof(CONTEXT, Rdx)}, {REG_RBX, offsetof(CONTEXT, Rbx)}, {REG_RSP, offsetof(CONTEXT, Rsp)}, {REG_RBP, offsetof(CONTEXT, Rbp)},
        {REG_RSI, offsetof(CONTEXT, Rsi)}, {REG_RDI, offsetof(CONTEXT, Rdi)}, {REG_R8, offsetof(CONTEXT, R8)}, {REG_R9, offsetof(CONTEXT, R9)}, {REG_R10, offsetof(CONTEXT, R10)}, {REG_R11, offsetof(CONTEXT, R11)},
        {REG_R12, offsetof(CONTEXT, R12)}, {REG_R13, offsetof(CONTEXT, R13)}, {REG_R14, offsetof(CONTEXT, R14)}, {REG_R15, offsetof(CONTEXT, R15)}, {REG_RIP, offsetof(CONTEXT, Rip)}};
    greg_t *real = ((ucontext_t *)context)->uc_mcontext.gregs;
    int kept = errno;
    unsigned i;
    CONTEXT c = {0};
    EXCEPTION_RECORD r = {0};
    EXCEPTION_POINTERS e = {&r, &c};
#define HERE(n) (*(DWORD64 *)((char *)&c + registers[n].here))
    for (i = 0; i < sizeof registers / sizeof *registers; i++) {
        HERE(i) = real[registers[i].there];
    }
    c.EFlags = (DWORD)real[REG_EFL];
    r.ExceptionCode = signal == SIGFPE ? STATUS_INTEGER_DIVIDE_BY_ZERO : signal == SIGTRAP ? STATUS_SINGLE_STEP : signal == SIGILL ? STATUS_ILLEGAL_INSTRUCTION : STATUS_ACCESS_VIOLATION;
    r.ExceptionAddress = (void *)(size_t)c.Rip;
    r.NumberParameters = 2;
    r.ExceptionInformation[1] = info->si_code == SI_KERNEL ? ~(size_t)0 : (size_t)info->si_addr;       /* (Linux does not say which address when it is no possible one) */
    if (handler(&e) == EXCEPTION_CONTINUE_EXECUTION) {
        for (i = 0; i < sizeof registers / sizeof *registers; i++) {
            real[registers[i].there] = HERE(i);
        }
        real[REG_EFL] = c.EFlags;
        errno = kept;
        return;
    }
    sigaction(signal, &(struct sigaction){.sa_handler = SIG_DFL}, 0);      /* it happens again, and ends the program */
}

void *AddVectoredExceptionHandler(DWORD first, LONG (*with)(EXCEPTION_POINTERS *e)) {
    static const int signals[] = {SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGTRAP};
    struct sigaction how = {.sa_sigaction = caught, .sa_flags = SA_SIGINFO | SA_NODEFER};
    unsigned i;
    handler = with;
    for (i = 0; i < sizeof signals / sizeof *signals; i++) {
        sigaction(signals[i], &how, 0);
    }
    return handler;
}
