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

enum { TALKS = 1590, SCENES = 54, ALL_TALKS = TALKS + SCENES, TALK_SIZE = 2048 };   /* the scenes: only their texts, behind the others */
enum { FANS = 8, FONT = 5, MENUS = 6, FAN_FILES = 12 };        /* from MENUS on: the menus; from FANS on: the Saturn disc's */
static const struct { const char *name; char letter; } fan_files[FAN_FILES] = {
    {"ETC\\ALLMSG.MSB", 'a'}, {"MSG\\MSG0.MSB", '0'}, {"MSG\\MSG1.MSB", '1'}, {"MSG\\MSG2.MSB", '2'}, {"ETC\\ITEM.MSB", 'i'}, {"ETC\\FONT.BIN", 'f'}, {"ETC\\BP.MSB", 'b'}, {"ETC\\CUD.MSB", 'c'},
    {"ZMSG0.MSB", 's'}, {"ZMSG1.MSB", 't'}, {"ZMSG2.MSB", 'u'}, {"ZMSG3.MSB", 'v'},
};
static unsigned word(const unsigned char *p) { return p[0] | p[1] << 8 | p[2] << 16 | (unsigned)p[3] << 24; }
static unsigned char *fan[FAN_FILES], *remake;
static unsigned fan_size[FAN_FILES];
static Image fan_image;                         /* stays open: its films have subtitles */
static char where[6][1024];                     /* the image files: the fans', the remake, the Saturn's, the Japanese one, the fans' for the Saturn, the remake in Japanese */

typedef struct { unsigned number; const char *what; Translation made[3]; } Place;     /* made: put together when it is needed */
static Place *places;
static int place_count;
extern const char text_dialogue[], text_dialogue_end[], text_voices_japanese[], text_voices_japanese_end[];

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
    static const unsigned known[FANS] = {0x16a2963b, 0x1cdeb9b1, 0x71a6b70e, 0x3b7fd76b, 0xcf254777, 0x60db5013, 0xbacd705d, 0xaced6db3};
    Image m;
    unsigned sector, size, i, k, sum;
    if (!image_open(&m, path)) {
        return 0;
    }
    for (i = 0; i < FANS; i++) {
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
    text_fan_font(fan[FONT]);
    return 1;
}

static int remake_open(const char *path) {
    Image m;
    unsigned sector, size, data, i, first = 0;
    unsigned char *dir;
    struct { char name[20]; unsigned at; } scenes[SCENES], scene;
    int scene_count = 0, k;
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
    for (i = 0; i + 32 <= size && i < 4096 && !scene_count; i += 32) {
        if (!strcmp((char *)dir + i, "EVENT_EN") && word(dir + i + 24) == SCENES && word(dir + i + 28) + 28 * SCENES <= size) {
            for (; scene_count < SCENES; scene_count++) {       /* by their names */
                const unsigned char *at = dir + word(dir + i + 28) + 28 * scene_count;
                snprintf(scene.name, sizeof scene.name, "%.16s", (const char *)at);
                scene.at = word(at + 24);
                for (k = scene_count; k > 0 && strcmp(scenes[k - 1].name, scene.name) > 0; k--) {
                    scenes[k] = scenes[k - 1];
                }
                scenes[k] = scene;
            }
        }
    }
    free(dir);
    if (first) {
        free(remake);
        remake = calloc(ALL_TALKS, TALK_SIZE);
        image_read(&m, data + first / 2048, TALKS * TALK_SIZE, remake);
        for (k = 0; k < scene_count; k++) {
            image_read(&m, data + scenes[k].at / 2048, TALK_SIZE, remake + (TALKS + k) * TALK_SIZE);
        }
    }
    image_close(&m);
    return first ? 1 : -1;
}

/* The Japanese disc beside a game's disc with the English patch: only for its films, whose pictures have no English in them. The two have everything in the same places. */
static Image japanese;
static int japanese_open(const char *path) {
    static const struct { unsigned sector, sum; } films[] = {{172956, 0x9d2145b9}, {224365, 0x16239c4d}};       /* two sectors of films that the patch has changed */
    unsigned char d[2336];
    Image m;
    int i, k;
    if (!image_open(&m, path)) {
        return 0;
    }
    for (i = 0; i < 2; i++) {
        unsigned sum = 0x811c9dc5;
        if (m.delta || !image_raw(&m, films[i].sector, d)) {
            break;
        }
        for (k = 0; k < 2336; k++) {
            sum = (sum ^ d[k]) * 0x01000193;
        }
        if (sum != films[i].sum) {
            break;
        }
    }
    if (i < 2) {
        image_close(&m);
        return 0;
    }
    if (japanese.file) {
        image_close(&japanese);
    }
    japanese = m;
    return 1;
}

EITHER_SIDE int dialogue_have(int which) { return which == 4 ? !disc_is_patched() || japanese.file : which == 1 ? !!fan[0] : which == 2 ? !!remake : which == 3 ? saturn_there() : which == 5 ? saturn_fan_there() : which == 6 ? voice_have(1) : 1; }
const char *dialogue_where(int which) { return where[which - 1]; }

/* The lines that only the Saturn has, in English, if the fans' patch for it is there. Version 1.0.0 has them in other places than 1.0.1, which dialogue.txt is made from. */
static int saturn_old;
static void saturn_texts_read(void) {
    unsigned sector, size, k, sum = 0x811c9dc5;
    int i;
    for (i = FANS; i < FAN_FILES; i++) {
        free(fan[i]);
        fan[i] = 0;
        if (saturn_fan_file(fan_files[i].name, &sector, &size) && size < 1 << 20) {
            fan[i] = malloc(size + 1);
            saturn_fan_read(sector, 0, size, fan[i]);
            fan[i][size] = 0xff;
            fan_size[i] = size;
        }
    }
    for (k = 0; fan[FANS] && k < fan_size[FANS]; k++) {
        sum = (sum ^ fan[FANS][k]) * 0x01000193;
    }
    saturn_old = sum == 0x80f66762;
}

static unsigned saturn_place(char letter, unsigned at) {
    static const struct { char letter; unsigned from; int moved; } old[] = {{'s', 0x52fe, -15348}, {'s', 0x2760, 2760}, {'t', 0, -340}, {'u', 0x42c4, -1070}, {'u', 0, 5526}};
    unsigned i;
    for (i = 0; saturn_old && i < sizeof old / sizeof *old; i++) {
        if (old[i].letter == letter && at >= old[i].from) {
            return at + old[i].moved;
        }
    }
    return at;
}

/* which: 1 = the fans' translation, 2 = the remake, 3 = the Saturn version, 4 = the Japanese disc, 5 = the fans' translation of the Saturn version, 6 = the remake in Japanese (only its voices). 1 = it is that; -1 = it is, but another version; 0 = something else */
int dialogue_open(int which, const char *path) {
    int i, k, ok = which == 1 ? fan_open(path) : which == 2 ? remake_open(path) : which == 3 ? saturn_open(path) : which == 5 ? saturn_fan_open(path) : which == 6 ? voice_open(path, 1) : japanese_open(path);
    if (ok > 0 && which == 2) {
        voice_open(path, 0);
    }
    if (ok > 0) {
        snprintf(where[which - 1], sizeof where[0], "%s", path);
        if (which == 4 || which == 6) {
            host_log("%s: %s", which == 4 ? "the Japanese disc, for its films" : "the remake's Japanese voices", path);
            return ok;
        }
        if (which == 3 || which == 5) {
            saturn_texts_read();
        }
        host_log("%s: %s", which == 1 ? "the fans' translation" : which == 2 ? "the remake's texts" : which == 3 ? "the Saturn version" : "the fans' translation of the Saturn version", path);
        places_read();
        for (i = 0; i < place_count; i++) {
            for (k = 0; k < 3; k++) {
                free(WIDEN(char *, places[i].made[k].text));
                places[i].made[k].text = 0;
            }
        }
    }
    return ok;
}

int dialogue_film_sector(unsigned sector, unsigned char to[2336]) {
    if (disc_is_patched() && japanese.file && (film_words_run() || !settings.film_words)) {
        return image_raw(&japanese, sector, to);
    }
    if (film_words_run() || !fan_image.file || !settings.film_words || !settings.english && !disc_is_patched() || fan_image.step != 2352) {
        return 0;
    }
    return image_raw(&fan_image, sector, to);
}

/* The patch's letters. In the names of things a small picture of two signs says what kind it is; here a word behind the name does. */
static char *from_fan(int file, unsigned at, const Translation *own) {
    static const char *const kinds[][2] = {{"\x79", "Flesh"}, {"\x7d", "Rifle"}, {"\x7f", "Sword"}, {"\x81", "Coat"}, {"\x83", "Wings"}, {"\x85", "Heart"}, {"\x87", "Box"}, {"\x89", "Fluid"},
        {"\x8b", "Brand"}, {"\x8d", "Pattern"}, {"\x8f", "Bone"}, {"\x91", "Worm"}, {"\x93", "Torturer"}, {"\x95", "Crystal"}};
    static const char *const signs[] = {"\xe2\x96\xb3", "", "\xe2\x97\x8b", "", "\xe2\x96\xa1", "", "\xc3\x97", ""};      /* 0x9a on: the buttons, two places each */
    static const char *const rest[] = {"...", ":", "?", "!", "-", "'", "\"", "\"", "(", ")", "[", "]", "<", ">", ",", "."};  /* 0xac on */
    static const char *const last[] = {"+", "-", "No.", "*", "/", "&", "\xe2\x96\xb2", "\xe2\x96\xbc"};                       /* 0xf0 on */
    static char text[1200];
    const unsigned char *s = fan[file] + at, *end = fan[file] + fan_size[file];
    const char *kind = 0;
    int menus = file >= MENUS && file < FANS;
    char *to = text;
    unsigned i;
    for (i = 0; i < at && s[-1 - (int)i] == 0; i++) {
    }
    if (i > 2 && !menus) {                /* a picture made of letters: its first line stands as far in as its second one */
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
            say = menus && (to == text || to[-1] == '|') ? "" : to > text && to[-1] != '|' ? " " : at ? " " : "";     /* (menus: we put a line into the middle ourselves) */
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
            if (c >= 0x97) {
                say = c == 0x99 ? "%" : c == 0x97 ? "x" : "";
            }
            if (c == 0x7b && s + 1 < end && s[1] == 0x7c) {      /* the patch's small picture for what has rotted, behind a dash: a word, as for the kinds */
                to -= to > text && to[-1] == '-';
                say = "(rotten)";
                s++;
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
    for (i = 0; text[i]; i++) {                 /* one spelling everywhere, that of the official translation */
        if (!strncmp(text + i, "Sefir", 5) && strlen(text) + 3 < sizeof text) {
            memmove(text + i + 4, text + i + 3, strlen(text + i + 3) + 1);
            memcpy(text + i + 2, "ph", 2);
            if (!strncmp(text + i, "Sephirot", 8) && text[i + 8] != 'h') {
                memmove(text + i + 9, text + i + 8, strlen(text + i + 8) + 1);
                text[i + 8] = 'h';
            }
            to = text + strlen(text);
        }
    }
    if (kind && own && strlen(WIDEN(const char *, own->text)) > 4 && !strcmp(WIDEN(const char *, own->text) + strlen(WIDEN(const char *, own->text)) - 4, " Box")) {
        kind = "Box";                           /* (the patch has a sword at the empty box) */
    }
    if (kind && (!strcmp(text, "Seed") || !strcmp(text, "Fruit"))) {
        memmove(text + 6, text, strlen(text) + 1);
        memcpy(text, "Heart ", 6);
    } else if (kind && strcmp(text, kind) && strcmp(text, "Injection")) {
        char *name_ends = strstr(text, "  ");   /* in the list of all things more follows */
        name_ends = name_ends ? name_ends : to;
        memmove(name_ends + strlen(kind) + 1, name_ends, strlen(name_ends) + 1);
        *name_ends = ' ';
        memcpy(name_ends + 1, kind, strlen(kind));
    }
    return _strdup(text);
}

/* " 120 121.30.25": files of the remake, whole or a piece of one (from where, how much) */
static char *from_remake(const char *what) {
    static const struct { unsigned char a, b; const char *say; } signs[] = {
        {0x81, 0x63, "..."}, {0x81, 0x67, "\""}, {0x81, 0x68, "\""}, {0x81, 0x83, "<"}, {0x81, 0x84, ">"}, {0x81, 0x62, ""}, {0x81, 0x40, " "}, {0x81, 0x47, ";"}, {0x81, 0x60, "~"}, {0x81, 0x66, "'"},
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
        what = next + strcspn(next, " ");       /* (behind @: dialogue_voice) */
        if (n >= ALL_TALKS || from >= TALK_SIZE) {
            continue;
        }
        s = remake + n * TALK_SIZE;
        end = s + (from + much > TALK_SIZE ? TALK_SIZE : from + much);
        if (to > text) {
            *to++ = n >= TALKS ? ' ' : '|';
        }
        for (s += from; s < end && *s && to < text + sizeof text - 8; s++) {
            if (*s >= 0x81) {
                for (i = 0; i < sizeof signs / sizeof *signs; i++) {
                    if (signs[i].a == s[0] && signs[i].b == s[1] && (*signs[i].say != ' ' || to > text && to[-1] != ' ' && to[-1] != '|')) {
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
                if (*s == ',' && (s[1] | 32) >= 'a' && (s[1] | 32) <= 'z') {     /* one of theirs lacks its space */
                    *to++ = ' ';
                }
            }
        }
        while (to > text && to[-1] == ' ') {
            to--;
        }
    }
    *to = 0;
    return _strdup(text);
}

char *dialogue_scene(int scene, int first, int last) {
    const char *s, *end, *from, *to;
    char what[40];
    if (!remake || scene < 0 || scene >= ALL_TALKS) {
        return 0;
    }
    s = from = to = (const char *)remake + scene * TALK_SIZE;
    for (end = s + TALK_SIZE; s < end && *s && last >= 0; s = to + 1, first--, last--) {
        to = memchr(s, ';', end - s);
        to = to ? to : s + strnlen(s, end - s);
        from = first >= 0 ? s : from;
        if (to >= end || !*to) {
            break;
        }
    }
    if (first > 0) {
        return 0;
    }
    snprintf(what, sizeof what, " %d.%d.%d", scene, (int)(from - (const char *)remake) - scene * TALK_SIZE, (int)(to - from));
    return _strdup(from_remake(what));
}

/* own: what english.txt has for it, if anything. A name or a description that is on the fans' disc too comes from there if the player prefers it. */
/* Is the place in the fans' files? */
static int fan_at(const Place *p, int *file, unsigned *at) {
    const char *colon = strchr(p->what, ':');
    int i;
    for (i = 0; colon && i < FAN_FILES; i++) {
        *at = saturn_place(colon[-1], strtoul(colon + 1, 0, 16));
        if (fan[i] && fan_files[i].letter == colon[-1] && *at < fan_size[i]) {
            *file = i;
            return 1;
        }
    }
    return 0;
}

static const Translation *find(Place *p, const Translation *own) {
    int which, turn, i, wish = settings.dialogue;
    unsigned at, number = p->number;
    for (turn = 0; turn < 2; turn++) {
        which = turn ? 3 - wish : wish;
        if (turn && own && own->from != 3 && (own->from != 5 || wish == 2 && remake)) {
            return own;
        }
        if (p->made[which].text) {
            return &p->made[which];
        }
        if (which == 1 && fan_at(p, &i, &at)) {
            p->made[1].text = NARROW(from_fan(i, at, own));
            p->made[1].number = number;
            p->made[1].room = own ? own->room : 0;
            p->made[1].from = 1;
            if (own && own->room) {             /* the description of a thing has the list's width, not the console's */
                char *c = WIDEN(char *, p->made[1].text);
                if (i == FONT && strchr(c, '|')) {      /* the list of all things: its name and values have a line of their own */
                    c = strchr(c, '|') + 1;
                }
                for (; *c; c++) {
                    *c = *c == '|' ? ' ' : *c;
                }
            }
            return &p->made[1];
        }
        if (which == 2 && remake) {
            const char *what = strchr(p->what, ':');
            what = what ? strchr(what, ' ') : p->what;
            if (what && *what == ' ' && what[1] != '-') {
                p->made[2].text = NARROW(from_remake(what));
                p->made[2].number = number;
                p->made[2].room = 0;
                p->made[2].from = 2;
                return &p->made[2];
            }
        }
    }
    return own;
}

/* What the remake says here is only true of the game with one of its settings. With that setting it is said as there, and written so too (official translation). Without it the text is the
 * other one, and of the recording only what is true is heard: from when to when, in hundredths of a second. */
EITHER_SIDE extern int depth_as_remake(void);
EITHER_SIDE static int marked_by_color(void) { return settings.known_color; }
static const struct Unsure { unsigned number; int (EITHER_SIDE *as_remake)(void); const char *file; short voice, from, until, from_japanese, until_japanese; } unsure[] = {
    {0xb2d7535a, depth_as_remake, " 153", 162, 323, 0, 514, 0},         /* "The bottom floor here is 400 Cubits underground." Don't die. ... */
    {0x842e66aa, depth_as_remake, " 665", 798, 0, 283, 0, 255},         /* The number on the top left ... is your level. "Cubits tell you ..." */
    {0xd9c8f081, marked_by_color, " 1102", 1214, 370, 0, 275, 0},       /* "... different colored text?" That means it's already on the Item List. ... */
};
static Translation unsure_made[3];

static const struct Unsure *unsure_of(unsigned number) {
    unsigned i;
    for (i = 0; i < 3; i++) {
        if (unsure[i].number == number && remake) {
            return &unsure[i];
        }
    }
    return 0;
}

/* Where the Japanese recording for a text is (voices_japanese.txt), written like what is behind the @ in dialogue.txt; 0 = there is none. */
static const char *voice_japanese(unsigned number) {
    static struct { unsigned number; char what[32]; } *list;
    static int count;
    static char said[40];
    int from = 0, to;
    if (!list) {
        const char *p = text_voices_japanese;
        list = calloc((text_voices_japanese_end - p) / 10 + 1, sizeof *list);
        while (p < text_voices_japanese_end) {
            const char *end = memchr(p, '\n', text_voices_japanese_end - p), *after = end ? end : text_voices_japanese_end;
            int long_ = (int)(after - p) - 9;
            if (*p != '#' && long_ > 0) {
                char *space;
                list[count].number = strtoul(p, &space, 16);
                for (; long_ && (space[long_] == '\r'); long_--) {
                }
                snprintf(list[count++].what, sizeof list->what, "%.*s", long_, space + 1);
            }
            p = after + 1;
        }
    }
    for (to = count; from < to;) {
        int middle = (from + to) / 2;
        if (list[middle].number == number) {
            snprintf(said, sizeof said, "@%s%s", list[middle].what[0] == '@' ? "" : "c", list[middle].what + (list[middle].what[0] == '@'));
            return said;
        }
        *(list[middle].number < number ? &from : &to) = list[middle].number < number ? middle + 1 : middle;
    }
    return 0;
}

/* The remake's file for a text also has the number of its voice, at 1036; -1 = none, as for everything the player says. */
EITHER_SIDE int dialogue_voice(unsigned number) {
    Place want, *p;
    const char *what, *part;
    unsigned n;
    static int together = -1;                   /* what the last line was a part of */
    int voice, from = 0, until = 0, before = together;
    together = -1;
    const struct Unsure *u = unsure_of(number);
    if (u) {
        from = u->as_remake() ? 0 : settings.voices == 2 ? u->from_japanese : u->from;
        until = u->as_remake() ? 0 : settings.voices == 2 ? u->until_japanese : u->until;
        if (!voice_start(u->voice, from, until)) {
            return 0;
        }
        if (options.frames) {
            host_log("voice %d from %d to %d", u->voice, from, until);
        }
        return 1;
    }
    if (settings.voices == 2) {
        what = part = voice_japanese(number);
        if (!part) {
            return 0;
        }
    } else {
        want.number = number;
        p = place_count && remake ? bsearch(&want, places, place_count, sizeof *places, by_number) : 0;
        if (!p) {
            return 0;
        }
        what = strchr(p->what, ':');
        what = what ? strchr(what, ' ') : p->what;
        if (!what || *what != ' ') {
            return 0;
        }
        part = strchr(what, '@');
    }
    if (part && part[1] == '+') {               /* the line before says it too */
        together = before;
        return before >= 0 && voice_plays() ? 2 : 0;
    }
    if (part && part[1] == 's') {
        together = voice = strtoul(part + 2, 0, 10);
        return voice == before || voice_start(voice, 0, 0) ? 2 : 0;
    }
    if (part && part[1] == 'c') {               /* recordings one after the other: number.from.until, ~ = cut within a sentence; the next line goes on there */
        const char *other = strchr(part, '|');
        char *next;
        int said = 0;
        part++;
        if (other && (int)strtoul(other + 1, 0, 10) == voice_number()) {
            part = other;
        }
        do {
            voice = strtoul(part + 1, &next, 10);
            from = *next == '.' ? strtoul(next + 1, &next, 10) : 0;
            until = *next == '.' ? strtoul(next + 1, &next, 10) : 0;
            if (said ? voice_more(voice, from, until) : voice_goes_on(voice, from, until) || voice_start(voice, from, until)) {
                said = 1;
                if (options.frames) {
                    host_log("voice %d from %d to %d%s", voice, from, until, *next == '~' ? " and on" : "");
                }
            }
            if (*next == '~') {
                voice_leave(until);
                next++;
            }
            part = next;
        } while (*next == ',');
        return said;
    }
    if ((n = strtoul(what + 1, 0, 10)) >= TALKS) {
        return 0;
    }
    voice = (int)word(remake + n * TALK_SIZE + 1036);
    if (part && part[1] < '0') {                /* the first of the lines says all of them */
        together = voice;
        return voice >= 0 && (voice == before || voice_start(voice, 0, 0)) ? 2 : 0;
    }
    if (part) {
        char *next;
        from = strtoul(part + 1, &next, 10);
        until = *next == '.' ? strtoul(next + 1, 0, 10) : 0;
    }
    if (!voice_start(voice, from, until)) {
        return 0;
    }
    if (options.frames) {
        host_log("voice %d from %d to %d", voice, from, until);
    }
    return 1;
}

const Translation *dialogue_find(unsigned number, const Translation *own) {
    static int made_for;
    const Translation *t;
    Place want, *p;
    unsigned at, picture;
    int i;
    const struct Unsure *u = settings.dialogue == 2 ? unsure_of(number) : 0;
    if (own && own->from == 4) {
        return own;
    }
    own = own && (own->from == 3 || own->from == 5) && !remake && !fan[0] ? 0 : own;       /* conversations are Japanese then, all of them */
    if (u && u->as_remake()) {
        Translation *made = &unsure_made[u - unsure];
        if (!made->text) {
            made->number = number;
            made->from = 2;
            made->text = NARROW(from_remake(u->file));
        }
        return made;
    }
    if (number == unsure[2].number && marked_by_color() && own) {
        static Translation red = {0xd9c8f081};
        red.text = NARROW("See how some item names are red?|Those are already on the Item List.|I want to see the ones that aren't.");
        return &red;
    }
    if (number == 0x84bbbcfc && settings.dialogue == 2 && settings.voices == 1 && remake) {    /* Marie on the rifle: the remake's own text is not what is said there in English (1046 is the same sentence as 1089) */
        static Translation rifle = {0x84bbbcfc};
        rifle.text = NARROW("Marie said,|\"What's this?|You're using something like this?\"");
        return &rifle;
    }
    if (number == 0x01361f2f && text_icons()) {     /* what has rotted: the patch's small picture behind the name, which always has room; else a word (english.txt, from_fan) */
        static Translation rotten = {0x01361f2f};
        rotten.text = NARROW("\xee\x81\xbb\xee\x81\xbc");
        return &rotten;
    }
    if (made_for != settings.dialogue * 2 + text_icons()) {
        made_for = settings.dialogue * 2 + text_icons();
        for (i = 0; i < place_count; i++) {
            free(WIDEN(char *, places[i].made[0].text));
            places[i].made[0].text = 0;
        }
    }
    want.number = number;
    p = place_count ? bsearch(&want, places, place_count, sizeof *places, by_number) : 0;
    if (!p) {
        return own;
    }
    t = find(p, own);
    picture = !strncmp(p->what, " k:", 3) ? strtoul(p->what + 3, 0, 16) : fan_at(p, &i, &at) && i != FONT ? fan[i][at] : 0;
    if (t && text_icons() && picture >= 0x77 && picture < 0x97) {      /* the name of a thing: the patch's picture in front of it */
        if (!p->made[0].text) {
            int long_ = strlen(WIDEN(const char *, t->text));
            char *say = malloc(long_ + 8);
            picture = long_ > 4 && !strcmp(WIDEN(const char *, t->text) + long_ - 4, " Box") ? 0x87 : picture;
            sprintf(say, "\xee%c%c\xee%c%c %s", 0x80 | picture >> 6, 0x80 | picture & 63, 0x80 | picture + 1 >> 6, 0x80 | picture + 1 & 63, WIDEN(const char *, t->text));
            p->made[0] = *t;
            p->made[0].text = NARROW(say);
        }
        return &p->made[0];
    }
    return t;
}
