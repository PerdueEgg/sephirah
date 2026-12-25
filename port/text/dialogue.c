/* The conversations in English, from discs that the player has: the fans' translation from a disc image with their patch (1.0.2, for SLPM-86328), the official one
 * from the PlayStation 2 remake (USA). Nothing of either is in this program: dialogue.txt only says where on those discs the text for a Japanese one is. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../host/host.h"
#include "../host/settings.h"
#include "text.h"

/* ---- a disc image that is not the game's ---- */

typedef struct { FILE *file; int step, skip; } Image;

static void image_read(const Image *m, unsigned sector, unsigned size, unsigned char *to) {
    unsigned char s[2048];
    for (; size; sector++) {
        unsigned n = size < 2048 ? size : 2048;
        if (_fseeki64(m->file, (long long)sector * m->step + m->skip, SEEK_SET) || fread(s, 1, 2048, m->file) != 2048) {
            memset(s, 0, 2048);
        }
        memcpy(to, s, n);
        to += n;
        size -= n;
    }
}

static unsigned word(const unsigned char *p) { return p[0] | p[1] << 8 | p[2] << 16 | (unsigned)p[3] << 24; }

static int image_open(Image *m, const char *path) {
    static const int steps[2][2] = {{2352, 24}, {2048, 0}};
    unsigned char s[8];
    int i;
    m->file = path && *path ? fopen(path, "rb") : 0;
    for (i = 0; m->file && i < 2; i++) {
        m->step = steps[i][0];
        m->skip = steps[i][1];
        image_read(m, 16, 6, s);
        if (!memcmp(s + 1, "CD001", 5)) {
            return 1;
        }
    }
    if (m->file) {
        fclose(m->file);
        m->file = 0;
    }
    return 0;
}

static void image_close(Image *m) {
    if (m->file) {
        fclose(m->file);
        m->file = 0;
    }
}

/* "MSG\\MSG0.MSB": 0 = there is none */
static int image_find(const Image *m, const char *name, unsigned *sector, unsigned *size) {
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

/* ---- the two translations ---- */

enum { TALKS = 1590, TALK_SIZE = 2048 };
static const struct { const char *name; char letter; } fan_files[] = {
    {"ETC\\ALLMSG.MSB", 'a'}, {"MSG\\MSG0.MSB", '0'}, {"MSG\\MSG1.MSB", '1'}, {"MSG\\MSG2.MSB", '2'}, {"ETC\\ITEM.MSB", 'i'},
};
static unsigned char *fan[5], *remake;
static unsigned fan_size[5];
static Image fan_image;                         /* stays open: its films have subtitles */
static char where[2][1024];                     /* the image files: the fans', the remake */

typedef struct { unsigned number; const char *what; Translation made[3]; } Place;     /* made: put together when it is needed */
static Place *places;
static int place_count;
extern const char text_dialogue[], text_dialogue_end[];

static int by_number(const void *a, const void *b) {
    unsigned x = ((const Place *)a)->number, y = ((const Place *)b)->number;
    return x < y ? -1 : x > y;
}

static void places_read(void) {
    char *all, *p;
    int room = 0;
    size_t size = text_dialogue_end - text_dialogue;
    if (places) {
        return;
    }
    all = malloc(size + 1);
    memcpy(all, text_dialogue, size);
    all[size] = 0;
    for (p = all; *p;) {
        char *line = p, *end;
        p += strcspn(p, "\r\n");
        while (*p == '\r' || *p == '\n') {
            *p++ = 0;
        }
        if (*line == '#' || !*line) {
            continue;
        }
        if (place_count == room) {
            places = realloc(places, (room = room * 2 + 1024) * sizeof *places);
        }
        memset(&places[place_count], 0, sizeof *places);
        places[place_count].number = strtoul(line, &end, 16);
        places[place_count++].what = end;
    }
    qsort(places, place_count, sizeof *places, by_number);
}

static int fan_open(const char *path) {
    static const unsigned known[5] = {0x16a2963b, 0x1cdeb9b1, 0x71a6b70e, 0x3b7fd76b, 0xcf254777};
    Image m;
    unsigned sector, size, i, k, sum;
    if (!image_open(&m, path)) {
        return 0;
    }
    for (i = 0; i < 5; i++) {
        unsigned char *d;
        if (!image_find(&m, fan_files[i].name, &sector, &size) || size > 1 << 20) {
            image_close(&m);
            return 0;
        }
        d = malloc(size + 1);
        image_read(&m, sector, size, d);
        d[size] = 0xff;
        for (sum = 0x811c9dc5, k = 0; k < size; k++) {
            sum = (sum ^ d[k]) * 0x01000193;
        }
        if (sum != known[i]) {                  /* another version of the patch: the places in dialogue.txt would be wrong */
            host_log("%s: %s is not the one of patch 1.0.2 (%08x)", path, fan_files[i].name, sum);
            free(d);
            image_close(&m);
            return -1;
        }
        free(fan[i]);
        fan[i] = d;
        fan_size[i] = size;
    }
    image_close(&fan_image);
    fan_image = m;
    return 1;
}

static int remake_open(const char *path) {
    Image m;
    unsigned sector, size, data, i, first = 0;
    unsigned char *dir;
    if (!image_open(&m, path)) {
        return 0;
    }
    if (!image_find(&m, "DATA.DIR", &sector, &size) || size > 1 << 22 || !image_find(&m, "DATA.BIN", &data, &i)) {
        image_close(&m);
        return 0;
    }
    dir = calloc(size + 32, 1);
    image_read(&m, sector, size, dir);
    for (i = 0; i + 32 <= size && i < 4096 && !first; i += 32) {    /* its folders: name, ?, ?, how many files, where their list is */
        if (!strcmp((char *)dir + i, "TALK_EN") && word(dir + i + 24) == TALKS) {
            unsigned at = word(dir + i + 28);
            if (at + 28 <= size && !strcmp((char *)dir + at, "C00A_V02.TLK")) {
                first = word(dir + at + 24);
            }
        }
    }
    free(dir);
    if (first) {
        free(remake);
        remake = malloc(TALKS * TALK_SIZE);
        image_read(&m, data + first / 2048, TALKS * TALK_SIZE, remake);
    }
    image_close(&m);
    return first ? 1 : -1;
}

int dialogue_have(int which) { return which == 1 ? !!fan[0] : which == 2 ? !!remake : 1; }
const char *dialogue_where(int which) { return where[which - 1]; }

/* which: 1 = the fans' translation, 2 = the remake. 1 = it is that; -1 = it is, but another version; 0 = something else */
int dialogue_open(int which, const char *path) {
    int i, k, ok = which == 1 ? fan_open(path) : remake_open(path);
    if (ok > 0) {
        snprintf(where[which - 1], sizeof where[0], "%s", path);
        host_log("%s: %s", which == 1 ? "the fans' translation" : "the remake's texts", path);
        places_read();
        for (i = 0; i < place_count; i++) {
            for (k = 0; k < 3; k++) {
                free((char *)places[i].made[k].text);
                places[i].made[k].text = 0;
            }
        }
    }
    return ok;
}

int dialogue_film_sector(unsigned sector, unsigned char to[2336]) {
    if (!fan_image.file || !settings.english || !settings.film_words || fan_image.step != 2352) {
        return 0;
    }
    return !_fseeki64(fan_image.file, (long long)sector * 2352 + 16, SEEK_SET) && fread(to, 1, 2336, fan_image.file) == 2336;
}

/* The patch's letters. In the names of things a small picture of two signs says what kind it is; here a word behind the name does. */
static char *from_fan(int file, unsigned at) {
    static const char *const kinds[][2] = {{"\x79", "Flesh"}, {"\x7d", "Rifle"}, {"\x7f", "Sword"}, {"\x81", "Coat"}, {"\x83", "Wings"}, {"\x85", "Heart"}, {"\x87", "Box"}, {"\x89", "Fluid"},
        {"\x8b", "Brand"}, {"\x8d", "Pattern"}, {"\x8f", "Bone"}, {"\x91", "Worm"}, {"\x93", "Torturer"}, {"\x95", "Crystal"}};
    static const char *const signs[] = {"\xe2\x96\xb3", "", "\xe2\x97\x8b", "", "\xe2\x96\xa1", "", "\xc3\x97", ""};      /* 0x9a on: the buttons, two places each */
    static const char *const rest[] = {"...", "~", "?", "!", "-", "'", "\"", "\"", "'", "'", "(", ")", "<", ">", ",", "."};  /* 0xac on */
    static const char *const last[] = {"+", "-", "No.", "~", "/", "~", "\xe2\x96\xb2", "\xe2\x96\xbc"};                       /* 0xf0 on */
    static char text[1200];
    const unsigned char *s = fan[file] + at, *end = fan[file] + fan_size[file];
    const char *kind = 0;
    char *to = text;
    unsigned i;
    for (i = 0; i < at && s[-1 - (int)i] == 0; i++) {
    }
    if (i > 2) {                                /* a picture made of letters: its first line stands as far in as its second one */
        const unsigned char *next = memchr(s, 0xfe, end - s);
        for (; next && *++next == 0 && next[1] == 0 || next && *next == 0 && to > text; ) {
            *to++ = ' ';
        }
    }
    for (; s < end && *s != 0xff && to < text + sizeof text - 40; s++) {
        unsigned c = *s;
        const char *say = "";
        char one[2] = {0};
        if (c >= 0xbc && c < 0xf0) {
            one[0] = c < 0xd6 ? 'A' + c - 0xbc : 'a' + c - 0xd6;
            say = one;
        } else if (c == 0) {
            say = to > text && to[-1] != '|' ? " " : at ? " " : "";
        } else if (c == 0xfe) {
            say = "|";
        } else if (c == 0xfc) {
            say = "#";                          /* the game's number */
        } else if (c >= 0xf8) {
            s++;
            say = c == 0xfa && *s == 0x19 ? ":" : "";
        } else if (c >= 0xf0) {
            say = last[c - 0xf0];
        } else if (c >= 0xac) {
            say = rest[c - 0xac];
        } else if (c >= 0xa2) {
            one[0] = '0' + c - 0xa2;
            say = one;
        } else if (c >= 0x9a) {
            say = signs[c - 0x9a];
        } else {
            for (i = 0; i < sizeof kinds / sizeof *kinds; i++) {
                if (c == (unsigned char)kinds[i][0][0] && s == fan[file] + at) {
                    kind = kinds[i][1];
                }
            }
        }
        while (*say) {
            *to++ = *say++;
        }
    }
    while (to > text && to[-1] == ' ') {
        to--;
    }
    *to = 0;
    if (kind && (!strcmp(text, "Seed") || !strcmp(text, "Fruit"))) {
        memmove(text + 6, text, strlen(text) + 1);
        memcpy(text, "Heart ", 6);
    } else if (kind && strcmp(text, kind) && strcmp(text, "Injection")) {
        snprintf(to, 40, " %s", kind);
    }
    return _strdup(text);
}

/* " 120 121.30.25": files of the remake, whole or a piece of one (from where, how much) */
static char *from_remake(const char *what) {
    static const struct { unsigned char a, b; const char *say; } signs[] = {
        {0x81, 0x63, "..."}, {0x81, 0x67, "\""}, {0x81, 0x68, "\""}, {0x81, 0x83, "<"}, {0x81, 0x84, ">"}, {0x81, 0x62, ""}, {0x81, 0x40, " "}, {0x81, 0x47, ";"}, {0x81, 0x60, "~"},
    };
    static char text[2600];
    char *to = text;
    while (*what == ' ' && to < text + 1200) {
        char *next;
        unsigned n = strtoul(what + 1, &next, 10), from = 0, much = TALK_SIZE, i;
        const unsigned char *s, *end;
        if (*next == '.') {
            from = strtoul(next + 1, &next, 10);
            much = *next == '.' ? strtoul(next + 1, &next, 10) : much;
        }
        what = next;
        if (n >= TALKS || from >= TALK_SIZE) {
            continue;
        }
        s = remake + n * TALK_SIZE;
        end = s + (from + much > TALK_SIZE ? TALK_SIZE : from + much);
        if (to > text) {
            *to++ = '|';
        }
        for (s += from; s < end && *s && to < text + sizeof text - 8; s++) {
            if (*s >= 0x81) {
                for (i = 0; i < sizeof signs / sizeof *signs; i++) {
                    if (signs[i].a == s[0] && signs[i].b == s[1]) {
                        to += sprintf(to, "%s", signs[i].say);
                    }
                }
                s++;
            } else if (*s == '\n' || *s == ';') {      /* ; = the end of a page */
                *to++ = s[1] == ' ' && s[2] == ' ' ? '|' : ' ';
            } else if (*s == '%' && s[1] == 'd') {
                *to++ = '#';
                s++;
            } else if (*s >= ' ' && !(*s == ' ' && (to == text || to[-1] == ' ' || to[-1] == '|'))) {
                *to++ = *s;
            }
        }
        while (to > text && to[-1] == ' ') {
            to--;
        }
    }
    *to = 0;
    return _strdup(text);
}

/* own: what english.txt has for it, if anything. A name or a description that is on the fans' disc too comes from there if the player prefers it. */
const Translation *dialogue_find(unsigned number, const Translation *own) {
    Place want, *p;
    int which, turn;
    if (!settings.dialogue || !place_count) {
        return own;
    }
    want.number = number;
    p = bsearch(&want, places, place_count, sizeof *places, by_number);
    if (!p) {
        return own;
    }
    for (turn = 0; turn < 2; turn++) {
        which = turn ? 3 - settings.dialogue : settings.dialogue;
        if (turn && own) {
            return own;
        }
        if (p->made[which].text) {
            return &p->made[which];
        }
        if (which == 1 && fan[0]) {
            const char *colon = strchr(p->what, ':');
            unsigned i, at;
            for (i = 0; colon && i < 5; i++) {
                at = strtoul(colon + 1, 0, 16);
                if (fan_files[i].letter == colon[-1] && at < fan_size[i]) {
                    p->made[1].text = from_fan(i, at);
                    p->made[1].number = number;
                    p->made[1].room = own ? own->room : 0;
                    p->made[1].from = 1;
                    if (own && own->room) {     /* the description of a thing has the list's width, not the console's */
                        char *c = (char *)p->made[1].text;
                        for (; *c; c++) {
                            *c = *c == '|' ? ' ' : *c;
                        }
                    }
                    return &p->made[1];
                }
            }
        }
        if (which == 2 && remake) {
            const char *what = strchr(p->what, ':');
            what = what ? strchr(what, ' ') : p->what;
            if (what && *what == ' ') {
                p->made[2].text = from_remake(what);
                p->made[2].number = number;
                p->made[2].room = 0;
                p->made[2].from = 2;
                return &p->made[2];
            }
        }
    }
    return own;
}
