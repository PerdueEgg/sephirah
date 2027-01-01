/* Looks for a newer release on GitHub while the program starts, asks at the title screen, and puts it in place of this one.
 * The list of releases says how large each download is and what its SHA-256 is; what does not match is not used. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "host.h"
#include "net.h"
#include "settings.h"
#include "unpack.h"

#define PAGE "https://github.com/PerdueEgg/sephirah/releases"
#define RELEASES "https://api.github.com/repos/PerdueEgg/sephirah/releases?per_page=10"
#define PARTS 64
#ifdef __linux__
#define KIND "-linux.tar.gz"
#define PROGRAM "sephirah"
#else
#define KIND "-win.zip"
#define PROGRAM "sephirah.exe"
#endif

static struct { char version[24], url[512], sha[65]; size_t size; } newest;
static SDL_AtomicInt looked, loaded;            /* 1 = it is over and something is there, 2 = nothing */
static NetFile list = {.most = 1 << 22}, file = {.most = 1 << 26};
static int asked;

/* ---- what there is ---- */

/* The value after "name": from p on. A quotation mark within a text has a \ before it, so no text can look like a name. */
static const char *value_of(const char *p, const char *end, const char *name, char *to, size_t room) {
    char key[40];
    size_t n = snprintf(key, sizeof key, "\"%s\":", name), i = 0;
    for (; p + n < end; p++) {
        if (!memcmp(p, key, n) && p[-1] != '\\') {
            int text;
            for (p += n; p < end && *p == ' '; p++) {
            }
            text = p < end && *p == '"';
            for (p += text; p < end && (text ? *p != '"' : *p != ',' && *p != '}') && i + 1 < room; p++) {
                to[i++] = *p;
            }
            to[i] = 0;
            return p;
        }
    }
    return 0;
}

static unsigned number(const char *v) {         /* "v0.9.10", "v.0.9.4"; 0 = none */
    unsigned n[3];
    while (*v && (*v < '0' || *v > '9')) {
        v++;
    }
    return sscanf(v, "%u.%u.%u", n, n + 1, n + 2) == 3 && n[0] < 1000 && n[1] < 1000 && n[2] < 1000 ? n[0] * 1000000 + n[1] * 1000 + n[2] : 0;
}

static int ends(const char *s, const char *with) { return strlen(s) >= strlen(with) && !strcmp(s + strlen(s) - strlen(with), with); }

static void choose(const char *text, size_t size) {
    const char *p = text + 1, *end = text + size, *next;
    char tag[64], after[64], name[128], sha[80], url[512], bytes[24];
    unsigned best = number(SEPHIRAH_VERSION);
    p = value_of(p, end, "tag_name", tag, sizeof tag);
    for (; p; p = next, strcpy(tag, after)) {
        const char *q = p, *stop;
        next = value_of(p, end, "tag_name", after, sizeof after);
        stop = next ? next : end;
        while (number(tag) > best && (q = value_of(q, stop, "name", name, sizeof name))) {
            if (ends(name, KIND) && value_of(q, stop, "size", bytes, sizeof bytes) && value_of(q, stop, "digest", sha, sizeof sha) && value_of(q, stop, "browser_download_url", url, sizeof url)
                && !strncmp(sha, "sha256:", 7) && strlen(sha) == 71 && (options.updates || !strncmp(url, PAGE "/download/", sizeof PAGE + 9))) {
                unsigned v = best = number(tag);
                snprintf(newest.version, sizeof newest.version, "%u.%u.%u", v / 1000000, v / 1000 % 1000, v % 1000);
                strcpy(newest.url, url);
                strcpy(newest.sha, sha + 7);
                newest.size = (size_t)strtoul(bytes, 0, 10);
                break;
            }
        }
    }
}

static int SDLCALL look(void *own) {
    const char *from = options.updates ? options.updates : RELEASES;
    int ok = net_get(from, &list);
    if (ok) {
        choose((char *)list.data, list.size);
    }
    free(list.data);
    host_log("updates: %s", !ok ? "could not look" : newest.version[0] ? newest.version : "none");
    SDL_SetAtomicInt(&looked, newest.version[0] ? 1 : 2);
    return 0;
}

static const char *in_folder(const char *name, const char *end) {
    static char path[2][MAX_PATH + 300];
    static int which;
    which = !which;
    snprintf(path[which], sizeof path[which], "%s" SLASH "%.255s%s", host_folder(), name, end);
    return path[which];
}

void update_look(void) {
    SDL_Thread *t;
    DeleteFileA(in_folder(PROGRAM, ".old"));    /* what the last update could not take away while it ran */
    DeleteFileA(in_folder("SDL3.dll", ".old"));
    if (!settings.updates || (options.frames && !options.updates)) {
        SDL_SetAtomicInt(&looked, 2);
        return;
    }
    t = SDL_CreateThread(look, "updates", 0);
    if (t) {
        SDL_DetachThread(t);
    } else {
        SDL_SetAtomicInt(&looked, 2);
    }
}

/* ---- in place of this one ---- */

static struct { char name[256]; int had, done; } parts[PARTS];
static int parts_count;

/* Beside the old file first: nothing of the old version is touched before all of the new one is on the disk. */
static int part_write(void *own, const char *name, const unsigned char *data, size_t size) {
    const char *in = strchr(name, '/');
    char *slash;
    FILE *f;
    int ok;
    if (!in || !in[1] || parts_count == PARTS || strlen(in) > 200) {       /* all of it is in one folder */
        return 0;
    }
    in++;
    if (!_stricmp(in, "sephirah.ini") || !_stricmp(in, "baroque.mcd") || !_strnicmp(in, "saves/", 6)) {     /* the player's own: never */
        return 1;
    }
    strcpy(parts[parts_count].name, in);
    parts[parts_count].had = parts[parts_count].done = 0;
    for (slash = parts[parts_count].name; (slash = strchr(slash, '/')); slash++) {
        *slash = 0;
        CreateDirectoryA(in_folder(parts[parts_count].name, ""), 0);
        *slash = SLASH[0];
    }
    f = fopen(in_folder(parts[parts_count++].name, ".new"), "wb");
    if (!f) {
        return 0;
    }
    ok = fwrite(data, 1, size, f) == size;
    ok = !fclose(f) && ok;
#ifdef __linux__
    if (ok && !strcmp(in, PROGRAM)) {
        ok = !chmod(in_folder(in, ".new"), 0755);
    }
#endif
    return ok;
}

static int install(void) {
    int i, ok, program = 0;
    parts_count = 0;
    ok = unpack(file.data, file.size, part_write, 0);
    for (i = 0; i < parts_count; i++) {
        program |= !strcmp(parts[i].name, PROGRAM);
    }
    ok = ok && program;
    for (i = 0; ok && i < parts_count; i++) {       /* (Windows lets a program that runs be renamed, not overwritten) */
        const char *name = parts[i].name;
        if (GetFileAttributesA(in_folder(name, "")) != INVALID_FILE_ATTRIBUTES) {
            DeleteFileA(in_folder(name, ".old"));
            ok = parts[i].had = MoveFileExA(in_folder(name, ""), in_folder(name, ".old"), MOVEFILE_REPLACE_EXISTING);
        }
        ok = ok && (parts[i].done = MoveFileExA(in_folder(name, ".new"), in_folder(name, ""), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH));
    }
    for (i = 0; i < parts_count; i++) {
        const char *name = parts[i].name;
        if (ok) {
            DeleteFileA(in_folder(name, ".old"));
        } else {                                /* all as it was */
            if (parts[i].done) {
                DeleteFileA(in_folder(name, ""));
            }
            if (parts[i].had) {
                MoveFileExA(in_folder(name, ".old"), in_folder(name, ""), MOVEFILE_REPLACE_EXISTING);
            }
            DeleteFileA(in_folder(name, ".new"));
        }
    }
    host_log("update %s: %s, %d files", newest.version, ok ? "in place" : "not possible", parts_count);
    return ok;
}

/* ---- what the player sees ---- */

static int SDLCALL load(void *own) {
    char sha[65] = "";
    int ok = net_get(newest.url, &file);
    if (ok) {
        sha256(file.data, file.size, sha);
        ok = file.size == newest.size && !SDL_strcasecmp(sha, newest.sha);
        host_log("update %s: %u bytes, %s", newest.version, (unsigned)file.size, ok ? "as they should be" : "not as they should be");
    }
    SDL_SetAtomicInt(&loaded, ok ? 1 : 2);
    return 0;
}

static char title[80], say[200];
static unsigned names[4], helps[4];
static void line(int n, const char *name, const char *help) {
    names[n] = NARROW(name);
    helps[n] = NARROW(help);
}

/* While the download goes on, once for each picture of the menu. 1 = it is over, the menu can go. */
static int loading(void) {
    snprintf(say, sizeof say, "%u%%", newest.size ? (unsigned)(file.size * 100.0 / newest.size) : 0);
    return SDL_GetAtomicInt(&loaded) != 0;
}

static void get(void) {
    SDL_Thread *t;
    SDL_SetAtomicInt(&loaded, 0);
    file.size = file.stop = 0;
    t = SDL_CreateThread(load, "update", 0);
    if (t) {
        snprintf(title, sizeof title, "Downloading Sephirah %s", newest.version);
        line(0, "Cancel", say);
        menu_ask_while(loading);
        menu_ask(title, names, helps, 1);
        menu_ask_while(0);
        if (!SDL_GetAtomicInt(&loaded)) {       /* "Cancel" */
            file.stop = 1;
            SDL_WaitThread(t, 0);
            host_log("update %s: cancelled", newest.version);
            return;
        }
        SDL_WaitThread(t, 0);
    }
    if (t && SDL_GetAtomicInt(&loaded) == 1 && install()) {
        host_restart(in_folder(PROGRAM, ""));
    }
    snprintf(title, sizeof title, "Update Failed");
    line(0, "Continue", "Starts the installed version. Nothing was changed.");
    line(1, "Release Page", "Opens the download page in your browser.");
    while (menu_ask(title, names, helps, 2) == 1) {
        SDL_OpenURL(PAGE);
    }
}

/* At the title screen. It is asked once; the answer of a slow connection is not waited for long and comes at the next title screen. */
EITHER_SIDE void update_offer(void) {
    static const char *const what[] = {"Update Now", "Release Notes", "Later", "Skip Version"};
    static char now[160];
    char ini[MAX_PATH + 16], skip[24];
    Uint64 until = SDL_GetTicks() + 2500;
    int k, first = sizeof(void *) == 8 ? 0 : 1;       /* (a 32-bit build, which has no releases, only gets told) */
    while (!asked && !SDL_GetAtomicInt(&looked) && SDL_GetTicks() < until) {
        SDL_PumpEvents();
        SDL_Delay(10);
    }
    if (asked || SDL_GetAtomicInt(&looked) != 1 || !settings.updates) {
        return;
    }
    asked = 1;
    snprintf(ini, sizeof ini, "%s" SLASH "sephirah.ini", host_folder());
    GetPrivateProfileStringA("sephirah", "skip_version", "", skip, sizeof skip, ini);
    if (!strcmp(skip, newest.version)) {
        return;
    }
    snprintf(now, sizeof now, "Downloads and installs the update, then restarts. Saves and settings are kept. Installed version: %s.", SEPHIRAH_VERSION);
    menu_ask_deaf(1000);                        /* (one that skips the film, say) */
    do {
        snprintf(title, sizeof title, "Sephirah %s Available", newest.version);
        line(0, what[0], now);
        line(1, what[1], "Opens the release page in your browser.");
        line(2, what[2], "Asks again at the next launch.");
        line(3, what[3], "Hides this version. Newer versions are still shown.");
        k = first + menu_ask(title, names + first, helps + first, 4 - first);
        if (k == 1) {
            SDL_OpenURL(PAGE);
        }
    } while (k == 1);
    if (k == 0) {
        get();
    } else if (k == 3) {
        WritePrivateProfileStringA("sephirah", "skip_version", newest.version, ini);
    }
}
