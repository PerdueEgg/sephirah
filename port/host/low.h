#ifndef LOW_H
#define LOW_H
/* The 64-bit program has two sides (docs/ARCHITECTURE.md, "64 bits"). The game's side (decomp, port/sdk) keeps pointers of 4 bytes, as they are in the disc's files; the host's side (everything
 * else) has the PC's own ones. So whatever the game's side gets to see has to lie below 4 GB: the program itself, the stack, and what malloc gives. This file is put before each of the host's.
 * EITHER_SIDE (tools/build.py) stands before each function that one side has and the other calls: how arguments are handed over differs between the two. */
#include <stdlib.h>
#include <string.h>
#ifdef __linux__                                /* port/linux/windows.h has what of Windows is used */
#define SLASH "/"
#define DRIVE 0
#include <stdio.h>
#include <strings.h>
#define _fseeki64 fseeko
#define _ftelli64 ftello
#define _stricmp strcasecmp
#define _strnicmp strncasecmp
#else
#define SLASH "\\"
#define DRIVE 2                                 /* letters before a path: "C:" */
#endif
#if defined(_WIN64) || defined(__x86_64__)
#define WIDE_POINTERS 1
void *low_malloc(size_t size);
void *low_calloc(size_t count, size_t size);
void *low_realloc(void *p, size_t size);
void low_free(void *p);
char *low_strdup(const char *text);
void low_stack(void (*go)(void));               /* goes on there, on a stack below 4 GB, and never comes back */
int low_start(void);                            /* first of all; 0 = there is no room */
#define malloc(n) low_malloc(n)
#define calloc(n, s) low_calloc(n, s)
#define realloc(p, n) low_realloc(p, n)
#define free(p) low_free(p)
#define _strdup(s) low_strdup(s)
#endif

/* A pointer in a structure that both sides use: 4 bytes for both (on the game's side it is a pointer: port/host/host.h). */
#define NARROW_POINTER(type) unsigned
#define NARROW(p) low_shared(p)
#define WIDEN(type, v) ((type)(size_t)(v))
unsigned low_shared(const void *p);
#endif
