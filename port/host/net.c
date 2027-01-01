/* A file from the net, as a whole: with what Windows has for it, on Linux with the libcurl that nearly every system has. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef __linux__
#include <SDL3/SDL.h>
#else
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winhttp.h>
#endif
#include "net.h"
#include "host.h"

#define AGENT "Sephirah/" SEPHIRAH_VERSION

static int more(NetFile *f, const void *data, size_t n) {
    if (f->stop || n > f->most - f->size) {
        return 0;
    }
    if (f->size + n > f->room) {
        size_t room = f->room ? f->room * 2 : 1 << 16;
        unsigned char *to;
        while (room < f->size + n) {
            room *= 2;
        }
        to = realloc(f->data, room);
        if (!to) {
            return 0;
        }
        f->data = to;
        f->room = room;
    }
    memcpy(f->data + f->size, data, n);
    f->size += n;
    return 1;
}

#ifdef __linux__
static size_t curl_gives(char *data, size_t one, size_t n, void *to) { return more(to, data, one * n) ? one * n : 0; }

int net_get(const char *url, NetFile *f) {
    enum { WRITEDATA = 10001, URL = 10002, USERAGENT = 10018, WRITEFUNCTION = 20011, LOW_SPEED_LIMIT = 19, LOW_SPEED_TIME = 20, FAILONERROR = 45, FOLLOWLOCATION = 52, CONNECTTIMEOUT = 78, NOSIGNAL = 99,
        PROTOCOLS = 181, REDIR_PROTOCOLS = 182 };
    static const char *const names[] = {"libcurl.so.4", "libcurl-gnutls.so.4", "libcurl-nss.so.4"};
    static void *(*start)(void);
    static int (*set)(void *, int, ...), (*go)(void *);
    static void (*end)(void *);
    void *c;
    int i, r;
    long kinds = strncmp(url, "https:", 6) ? 3 : 2;         /* http only if it was asked for (tests) */
    for (i = 0; !end && i < 3; i++) {
        SDL_SharedObject *lib = SDL_LoadObject(names[i]);
        if (lib) {
            start = (void *(*)(void))SDL_LoadFunction(lib, "curl_easy_init");
            set = (int (*)(void *, int, ...))SDL_LoadFunction(lib, "curl_easy_setopt");
            go = (int (*)(void *))SDL_LoadFunction(lib, "curl_easy_perform");
            end = start && set && go ? (void (*)(void *))SDL_LoadFunction(lib, "curl_easy_cleanup") : 0;
        }
    }
    if (!end || !(c = start())) {
        host_log("net: there is no libcurl");
        return 0;
    }
    set(c, URL, url);
    set(c, USERAGENT, AGENT);
    set(c, WRITEFUNCTION, curl_gives);
    set(c, WRITEDATA, f);
    set(c, FAILONERROR, 1L);
    set(c, FOLLOWLOCATION, 1L);
    set(c, PROTOCOLS, kinds);
    set(c, REDIR_PROTOCOLS, kinds);
    set(c, NOSIGNAL, 1L);
    set(c, CONNECTTIMEOUT, 10L);
    set(c, LOW_SPEED_LIMIT, 100L);
    set(c, LOW_SPEED_TIME, 20L);
    r = go(c);
    end(c);
    if (r) {
        host_log("net: error %d", r);
    }
    return !r;
}
#else
int net_get(const char *url, NetFile *f) {
    static wchar_t wide[2048], host[256], path[2048];
    URL_COMPONENTS u = {sizeof u};
    HINTERNET s = 0, c = 0, r = 0;
    DWORD code = 0, n = sizeof code, got;
    int ok = 0;
    char part[16384];
    MultiByteToWideChar(CP_UTF8, 0, url, -1, wide, 2048);
    u.lpszHostName = host, u.dwHostNameLength = 256, u.lpszUrlPath = path, u.dwUrlPathLength = 2048;
    if (WinHttpCrackUrl(wide, 0, 0, &u)) {
        s = WinHttpOpen(L"" AGENT, 4 /* WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY */, 0, 0, 0);
        s = s ? s : WinHttpOpen(L"" AGENT, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, 0, 0, 0);
    }
    if (s) {
        WinHttpSetTimeouts(s, 10000, 10000, 20000, 20000);
        c = WinHttpConnect(s, host, u.nPort, 0);
    }
    if (c) {                                    /* (from https it never goes on to http: that is the rule of WinHTTP) */
        r = WinHttpOpenRequest(c, L"GET", path, 0, 0, 0, u.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0);
    }
    if (r && WinHttpSendRequest(r, 0, 0, 0, 0, 0, 0) && WinHttpReceiveResponse(r, 0)
        && WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, 0, &code, &n, 0) && code == 200) {
        while ((ok = WinHttpReadData(r, part, sizeof part, &got)) && got && (ok = more(f, part, got))) {
        }
    }
    if (!ok) {
        host_log("net: error %u, answer %u", (unsigned)GetLastError(), (unsigned)code);
    }
    if (r) WinHttpCloseHandle(r);
    if (c) WinHttpCloseHandle(c);
    if (s) WinHttpCloseHandle(s);
    return ok;
}
#endif
