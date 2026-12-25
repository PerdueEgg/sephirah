/* The conversations in English, from discs that the player has: the fans' translation from a disc image with their patch (1.0.2, for SLPM-86328), the official one
 * from the PlayStation 2 remake (USA). Nothing of either is in this program: dialogue.txt only says where on those discs the text for a Japanese one is. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../host/host.h"
#include "../host/settings.h"
#include "text.h"
#include "image.h"
#include "saturn.h"

/* ---- the two translations ---- */

enum { TALKS = 1590, TALK_SIZE = 2048 };
static const struct { const char *name; char letter; } fan_files[] = {
    {"ETC\\ALLMSG.MSB", 'a'}, {"MSG\\MSG0.MSB", '0'}, {"MSG\\MSG1.MSB", '1'}, {"MSG\\MSG2.MSB", '2'}, {"ETC\\ITEM.MSB", 'i'}, {"ETC\\FONT.BIN", 'f'},
};
static unsigned word(const unsigned char *p) { return p[0] | p[1] << 8 | p[2] << 16 | (unsigned)p[3] << 24; }
static unsigned char *fan[6], *remake;
static unsigned fan_size[6];
static Image fan_image;                         /* stays open: its films have subtitles */
static char where[3][1024];                     /* the image files: the fans', the remake, the Saturn's */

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
    static const unsigned known[6] = {0x16a2963b, 0x1cdeb9b1, 0x71a6b70e, 0x3b7fd76b, 0xcf254777, 0x60db5013};
    Image m;
    unsigned sector, size, i, k, sum;
    if (!image_open(&m, path)) {
        return 0;
    }
    for (i = 0; i < 6; i++) {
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
    text_fan_font(fan[5]);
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

int dialogue_have(int which) { return which == 1 ? !!fan[0] : which == 2 ? !!remake : which == 3 ? saturn_there() : 1; }
const char *dialogue_where(int which) { return where[which - 1]; }

/* which: 1 = the fans' translation, 2 = the remake. 1 = it is that; -1 = it is, but another version; 0 = something else */
int dialogue_open(int which, const char *path) {
    int i, k, ok = which == 1 ? fan_open(path) : which == 2 ? remake_open(path) : saturn_open(path);
    if (ok > 0) {
        snprintf(where[which - 1], sizeof where[0], "%s", path);
        if (which == 3) {
            host_log("the Saturn version: %s", path);
            return ok;
        }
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
    if (!fan_image.file || !settings.film_words || !settings.english && !disc_is_patched() || fan_image.step != 2352) {
        return 0;
    }
    return !_fseeki64(fan_image.file, (long long)sector * 2352 + 16, SEEK_SET) && fread(to, 1, 2336, fan_image.file) == 2336;
}

/* The patch's letters. In the names of things a small picture of two signs says what kind it is; here a word behind the name does. */
static char *from_fan(int file, unsigned at) {
    static const char *const kinds[][2] = {{"\x79", "Flesh"}, {"\x7d", "Rifle"}, {"\x7f", "Sword"}, {"\x81", "Coat"}, {"\x83", "Wings"}, {"\x85", "Heart"}, {"\x87", "Box"}, {"\x89", "Fluid"},
        {"\x8b", "Brand"}, {"\x8d", "Pattern"}, {"\x8f", "Bone"}, {"\x91", "Worm"}, {"\x93", "Torturer"}, {"\x95", "Crystal"}};
    static const char *const signs[] = {"\xe2\x96\xb3", "", "\xe2\x97\x8b", "", "\xe2\x96\xa1", "", "\xc3\x97", ""};      /* 0x9a on: the buttons, two places each */
    static const char *const rest[] = {"...", ":", "?", "!", "-", "'", "\"", "\"", "(", ")", "[", "]", "<", ">", ",", "."};  /* 0xac on */
    static const char *const last[] = {"+", "-", "No.", "*", "/", "&", "\xe2\x96\xb2", "\xe2\x96\xbc"};                       /* 0xf0 on */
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
            if (c >= 0x77 && c < 0x9a) {        /* with the patch's letters: the picture itself */
                if (text_fan()) {
                    to += sprintf(to, "\xee%c%c", 0x80 | c >> 6, 0x80 | c & 63);
                } else if (c >= 0x97) {
                    say = c == 0x99 ? "%" : c == 0x97 ? "x" : "";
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
    if (text_fan()) {
        return _strdup(text);
    }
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
/* Is the place in the fans' files? */
static int fan_at(const Place *p, int *file, unsigned *at) {
    const char *colon = strchr(p->what, ':');
    int i;
    for (i = 0; colon && fan[0] && i < 6; i++) {
        *at = strtoul(colon + 1, 0, 16);
        if (fan_files[i].letter == colon[-1] && *at < fan_size[i]) {
            *file = i;
            return 1;
        }
    }
    return 0;
}

static const Translation *find(Place *p, const Translation *own) {
    int which, turn, i, wish = settings.dialogue ? settings.dialogue : disc_is_patched();
    unsigned at, number = p->number;
    if (!wish) {
        return own;
    }
    for (turn = 0; turn < 2; turn++) {
        which = turn ? 3 - wish : wish;
        if (turn && own) {
            return own;
        }
        if (p->made[which].text) {
            return &p->made[which];
        }
        if (which == 1 && fan_at(p, &i, &at)) {
            p->made[1].text = from_fan(i, at);
            p->made[1].number = number;
            p->made[1].room = own ? own->room : 0;
            p->made[1].from = 1;
            if (own && own->room) {             /* the description of a thing has the list's width, not the console's */
                char *c = (char *)p->made[1].text;
                for (; *c; c++) {
                    *c = *c == '|' ? ' ' : *c;
                }
            }
            return &p->made[1];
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

const Translation *dialogue_find(unsigned number, const Translation *own) {
    static int font;
    const Translation *t;
    Place want, *p;
    unsigned at;
    int i, k;
    if (font != text_fan()) {                   /* other letters: with or without the pictures */
        font = text_fan();
        for (i = 0; i < place_count; i++) {
            for (k = 0; k < 2; k++) {
                free((char *)places[i].made[k].text);
                places[i].made[k].text = 0;
            }
        }
    }
    want.number = number;
    p = place_count ? bsearch(&want, places, place_count, sizeof *places, by_number) : 0;
    if (!p) {
        return own;
    }
    t = find(p, own);
    if (t && t == own && font && fan_at(p, &i, &at) && fan[i][at] >= 0x77 && fan[i][at] < 0x97) {      /* another name for a thing: with the patch's picture in front */
        if (!p->made[0].text) {
            static const struct { unsigned char picture; char word[12]; } kinds[] = {{0x79, " Flesh"}, {0x7f, " Sword"}, {0x81, " Coat"}, {0x83, " Wings"}, {0x85, " Heart"}, {0x87, " Box"}, {0x89, " Fluid"},
                {0x8b, " Brand"}, {0x8d, " Disk"}, {0x8f, " Bone"}, {0x93, " Torturer"}, {0x95, " Crystal"}};
            unsigned a = fan[i][at], b = fan[i][at + 1], k, long_ = strlen(t->text), word;
            char *say = malloc(long_ + 8);
            sprintf(say, "\xee%c%c\xee%c%c%s", 0x80 | a >> 6, 0x80 | a & 63, 0x80 | b >> 6, 0x80 | b & 63, t->text);
            for (k = 0; k < sizeof kinds / sizeof *kinds; k++) {        /* the picture says it, and the lists have no room for both */
                word = strlen(kinds[k].word);
                if (long_ > word && !strcmp(t->text + long_ - word, kinds[k].word)) {
                    say[6 + long_ - word] = 0;
                    a = kinds[k].picture;       /* (the patch has a sword before the empty box) */
                    say[1] = say[4] = 0x80 | a >> 6;
                    say[2] = 0x80 | a & 63;
                    say[5] = 0x80 | a + 1 & 63;
                    say[4] = 0x80 | a + 1 >> 6;
                }
            }
            p->made[0] = *t;
            p->made[0].text = say;
        }
        return &p->made[0];
    }
    return t;
}
