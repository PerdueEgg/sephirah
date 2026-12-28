/* The disc with the English patch as the game's disc. The patch has put its own texts and letters where the Japanese ones were and changed the tables that say where a text is. This
 * program expects the original disc, so the files are put back as they were while they are read: patched.txt has the old numbers of the tables. Where the Japanese texts were
 * there are made-up letters now, as long as the real ones; their English is found by the same numbers as ever (find.c), and the letters are the patch's. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../host/host.h"
#include "text.h"

typedef struct { unsigned at, was; } Word;
typedef struct { char name[24]; Word *words; int count; unsigned char *all; unsigned size; } Fixed;
static Fixed fixed[64];
static int fixed_count;
typedef struct { unsigned made, real; } Made;
static Made *made;
static int made_count;
static unsigned char letters[1088 * 64];
extern const char text_patched[], text_patched_end[];

static int by_made(const void *a, const void *b) {
    unsigned x = ((const Made *)a)->made, y = ((const Made *)b)->made;
    return x < y ? -1 : x > y;
}

EITHER_SIDE unsigned patched_number(unsigned number) {
    Made want = {number, 0}, *m = made_count ? bsearch(&want, made, made_count, sizeof *made, by_made) : 0;
    return m ? m->real : number;
}

static void words_read(Fixed *f, char *p) {
    int room = 0;
    unsigned at = 0;
    strtoul(p, &p, 16);                         /* the sum, for tests */
    while (*p == ' ') {
        at += strtoul(p, &p, 16) * 4;
        if (f->count == room) {
            f->words = realloc(f->words, (room = room * 2 + 256) * sizeof(Word));
        }
        f->words[f->count].at = at;
        f->words[f->count++].was = strtoul(p + 1, &p, 16);
    }
}

static int digit(char c) { return c >= 'a' ? c - 'a' + 10 : c - '0'; }

static void text_read(Fixed *f, char *p) {
    static int room;
    unsigned n = 0, k, turn = f->size = strtoul(p, &p, 16), at = 0;
    f->all = malloc(f->size + 2);
    memset(f->all, 0xff, f->size + 2);
    for (p++; *p && *p != ' '; ) {
        if (*p == 'J' || *p == 'K') {
            int two = *p == 'K';
            for (k = strtoul(p + 1, &p, 10); k; k--) {
                turn = turn * 1103515245 + 12345;
                if (two && n + 1 < f->size) {
                    f->all[n++] = 0xf8 + (turn >> 16) % 3;
                    f->all[n++] = 1 + (turn >> 20) % 0xf0;
                    f->all[n - 1] += f->all[n - 2] == 0xfa && f->all[n - 1] == 0x11;     /* that one is the line under a name */
                } else if (n < f->size) {
                    f->all[n++] = 1 + (turn >> 16) % 0xa0;
                }
            }
            p++;
        } else {
            f->all[n++] = digit(p[0]) << 4 | digit(p[1]);
            p += 2;
        }
        if (n >= f->size) {
            break;
        }
    }
    p += strcspn(p, " ");
    while (*p == ' ') {
        at += strtoul(p, &p, 16);
        if (made_count == room) {
            made = realloc(made, (room = room * 2 + 1024) * sizeof *made);
        }
        made[made_count].made = text_number(f->all + at);
        made[made_count++].real = strtoul(p + 1, &p, 16);
    }
}

/* The Japanese font's place for each Latin letter and sign, with our letter in the middle; the buttons' signs are the patch's. */
void patched_letters(const unsigned char *fan) {
    static const unsigned char pairs[][2] = {{0xac, 0xf1}, {0xad, 0xf1}, {0xf1, 0xf1}, {0xf4, 0xf4}, {0xb1, 0x98}};
    static const unsigned char wide[][2] = {{0xf2, 0x9a}, {0xf5, 0x9c}, {0xf3, 0x9e}, {0xb7, 0xa0}};
    unsigned c, i, row, column;
    memset(letters, 0, sizeof letters);
    for (c = 0xa2; c < 0xf8; c++) {
        unsigned from = c, two = 0, all = c <= 0xab || c >= 0xae && c < 0xf2 || c >= 0xf6;
        for (i = 0; i < sizeof pairs / 2; i++) {
            if (pairs[i][0] == c) {
                from = pairs[i][1], all = 1;
            }
        }
        for (i = 0; i < sizeof wide / 2; i++) {
            if (wide[i][0] == c) {
                from = wide[i][1], all = two = 1;
            }
        }
        if (c == 0xb0) {                        /* a dot in the middle: what stands in front of a known thing's name, and between two states */
            for (row = 5; row < 11; row++) {
                for (column = 5; column < 11; column++) {
                    unsigned in = row > 5 && row < 10 && column > 5 && column < 10;
                    letters[c * 64 + (row / 8 * 2 + column / 8) * 16 + row % 8 * 2 + column % 8 / 4] |= (in ? 1 : 3) << (6 - 2 * (column % 4));
                }
            }
            continue;
        }
        if (!two && all) {                      /* our own letters, as everywhere */
            static const char signs[] = "?!-'\"\"()[]<>,.";
            unsigned char dots[16 * 16];
            char one[2] = {c <= 0xab ? '0' + c - 0xa2 : c == 0xac || c == 0xad || c == 0xf1 ? '-' : c == 0xf4 ? '/' : c == 0xf0 ? '+' : c >= 0xd6 && c < 0xf0 ? 'a' + c - 0xd6 : c >= 0xbc && c < 0xf0 ? 'A' + c - 0xbc : c >= 0xae && c < 0xbc ? signs[c - 0xae] : 0};
            int w = one[0] ? text_wide(one) : 0;
            if (w) {
                text_line(one, dots, 16);
                for (row = 0; row < 16; row++) {
                    for (column = 0; column < (unsigned)w && column + (16 - w) / 2 < 16; column++) {
                        unsigned x = column + (16 - w) / 2;
                        letters[c * 64 + (row / 8 * 2 + x / 8) * 16 + row % 8 * 2 + x % 8 / 4] |= dots[row * 16 + column] << (6 - 2 * (x % 4));
                    }
                }
                continue;
            }
        }
        for (row = 0; row < 16 && all; row++) {
            for (column = 0; column < (two ? 16 : 8); column++) {
                const unsigned char *g = fan + (from + column / 8) * 64 + (row / 8) * 16 + row % 8 * 2 + column % 8 / 4;
                unsigned x = column + (two ? 0 : 4);
                letters[c * 64 + (row / 8 * 2 + x / 8) * 16 + row % 8 * 2 + x % 8 / 4] |= (*g >> (6 - 2 * (column % 4)) & 3) << (6 - 2 * (x % 4));
            }
        }
    }
    for (row = 13; row < 16; row++) {           /* the line under each letter of a name: light with a dark edge */
        memset(letters + 0x311 * 64 + 32 + (row - 8) * 2, row == 14 ? 0x55 : 0xff, 2);
        memset(letters + 0x311 * 64 + 48 + (row - 8) * 2, row == 14 ? 0x55 : 0xff, 2);
    }
}

void patched_open(const unsigned char *fan) {
    static int open;
    char *all, *p;
    size_t size = text_patched_end - text_patched;
    patched_letters(fan);
    if (open++) {
        return;
    }
    all = malloc(size + 1);
    memcpy(all, text_patched, size);
    all[size] = 0;
    for (p = all; *p;) {
        char *line = p, *name;
        int is_text = !strncmp(p, "text ", 5);
        p += strcspn(p, "\n");
        if (*p) {
            *p++ = 0;
        }
        if ((is_text || !strncmp(line, "file ", 5)) && fixed_count < 64) {
            Fixed *f = &fixed[fixed_count++];
            name = line + 5;
            line = strchr(name, ' ');
            *line = 0;
            snprintf(f->name, sizeof f->name, "\\%s;1", name);
            if (is_text) {
                text_read(f, line + 1);
            } else {
                words_read(f, line + 1);
            }
        }
    }
    free(all);
    qsort(made, made_count, sizeof *made, by_made);
}

/* 2,048 bytes of a file, as they were */
void patched_sector(const char *name, unsigned at, unsigned char *d) {
    int i, k;
    if (!strcmp(name, "\\ETC\\FONT.BIN;1")) {
        memset(d, 0, 2048);
        if (at < sizeof letters) {
            memcpy(d, letters + at, sizeof letters - at < 2048 ? sizeof letters - at : 2048);
        }
        return;
    }
    for (i = 0; i < fixed_count; i++) {
        Fixed *f = &fixed[i];
        if (_stricmp(f->name, name)) {
            continue;
        }
        if (f->all) {
            for (k = 0; k < 2048; k++) {
                d[k] = at + k < f->size ? f->all[at + k] : 0;
            }
        }
        for (k = 0; k < f->count; k++) {
            if (f->words[k].at >= at && f->words[k].at < at + 2048) {
                memcpy(d + f->words[k].at - at, &f->words[k].was, 4);
            }
        }
        return;
    }
}
