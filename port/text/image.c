/* Reads disc images other than the game's own: raw ones of both kinds of sectors, and .iso. */
#include <stdio.h>
#include <string.h>
#include "image.h"
#include "delta.h"

static char base[1024];
void image_base(const char *path) { snprintf(base, sizeof base, "%s", path ? path : ""); }

static unsigned bytes(const Image *m, long long at, unsigned char *to, unsigned size) {
    if (m->delta) {
        return delta_read(m->delta, at, to, size);
    }
    return _fseeki64(m->file, at, SEEK_SET) ? 0 : (unsigned)fread(to, 1, size, m->file);
}

int image_raw(const Image *m, unsigned sector, unsigned char to[2336]) {
    return m->file && m->step == 2352 && bytes(m, (long long)sector * 2352 + 16, to, 2336) == 2336;
}

void image_read(const Image *m, unsigned sector, unsigned size, unsigned char *to) {
    unsigned char s[2048];
    for (; size; sector++) {
        unsigned n = size < 2048 ? size : 2048;
        if (bytes(m, (long long)sector * m->step + m->skip, s, 2048) != 2048) {
            memset(s, 0, 2048);
        }
        memcpy(to, s, n);
        to += n;
        size -= n;
    }
}

static unsigned word(const unsigned char *p) { return p[0] | p[1] << 8 | p[2] << 16 | (unsigned)p[3] << 24; }

/* The file of the second track beside that of the first ("... (Track 1).bin", "..._Track_01.bin"): a patch can be for both in one file. */
static FILE *second_track(const char *path) {
    char other[1024], *p = 0, *q;
    snprintf(other, sizeof other, "%s", path);
    for (q = other; *q; q++) {
        if (!_strnicmp(q, "track", 5)) {
            p = q + 5;
        }
    }
    while (p && *p && (*p < '1' || *p > '9')) {
        p = *p == '\\' || *p == '/' || *p == '.' ? 0 : p + 1;
    }
    if (!p || *p != '1' || p[1] >= '0' && p[1] <= '9') {
        return 0;
    }
    *p = '2';
    return fopen(other, "rb");
}

int image_open(Image *m, const char *path) { return image_open_on(m, path, base); }

int image_open_on(Image *m, const char *path, const char *base) {
    static const int steps[3][2] = {{2352, 24}, {2048, 0}, {2352, 16}};
    unsigned char s[8];
    int i;
    m->file = path && *path ? fopen(path, "rb") : 0;
    m->delta = 0;
    if (m->file && delta_is(m->file)) {          /* a patch: the disc it is for has to be known */
        m->delta = delta_open(m->file, base[0] ? fopen(base, "rb") : 0, base[0] ? second_track(base) : 0);
        if (!m->delta) {
            m->file = 0;
        }
    }
    for (i = 0; m->file && i < 3; i++) {
        m->step = steps[i][0];
        m->skip = steps[i][1];
        image_read(m, 16, 6, s);
        if (!memcmp(s + 1, "CD001", 5)) {
            return 1;
        }
    }
    image_close(m);
    return 0;
}

void image_close(Image *m) {
    if (m->delta) {
        delta_close(m->delta);                  /* (closes the file too) */
    } else if (m->file) {
        fclose(m->file);
    }
    m->file = 0;
    m->delta = 0;
}

/* "MSG\\MSG0.MSB": 0 = there is none */
int image_find(const Image *m, const char *name, unsigned *sector, unsigned *size) {
    unsigned char s[2048];
    unsigned at, long_, i;
    image_read(m, 16, 2048, s);
    at = word(s + 158);
    long_ = word(s + 166);
    for (;;) {
        unsigned n = strcspn(name, "\\"), found = 0, k;
        for (k = 0; k < (long_ + 2047) / 2048 && k < 64 && !found; k++) {
            image_read(m, at + k, 2048, s);
            for (i = 0; i + 33 < 2048 && s[i]; i += s[i]) {
                unsigned have = s[i + 32];
                while (have && s[i + 33 + have - 1] != ';' && memchr(s + i + 33, ';', have)) {
                    have--;
                }
                have -= have && s[i + 33 + have - 1] == ';';
                if (have == n && !_strnicmp((char *)s + i + 33, name, n)) {
                    *sector = word(s + i + 2);
                    *size = word(s + i + 10);
                    found = 1;
                    break;
                }
            }
        }
        if (!found) {
            return 0;
        }
        if (!name[n]) {
            return 1;
        }
        name += n + 1;
        at = *sector;
        long_ = *size;
    }
}
