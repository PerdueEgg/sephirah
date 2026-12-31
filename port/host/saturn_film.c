/* The Saturn version's films (.CAK): Sega's FILM files with Cinepak pictures and CRI's ADX sound, read from the player's own disc image. Written from the formats' descriptions. */
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "host.h"
#include "../text/saturn.h"
#include "../text/text.h"

enum { WIDE = 352, HIGH = 224, EDGE = 8 };      /* the console shows 240 lines: 8 black ones above and below */
typedef struct { unsigned at, size, when, long_; } Sample;
static struct {
    char name[16];
    int on, english, count, next_picture, next_sound, shown, only_sound;
    unsigned sector, size, body, clock, rate, channels;
    Sample *samples;
    double time, owed;
} film;
static unsigned char pictures[2][WIDE * (HIGH + 2 * EDGE) * 4], *picture = pictures[0];
/* The same film from the disc with the English patch, run beside the Japanese one when our own subtitles are wanted: what is behind the Japanese letters can be seen there. */
static struct { unsigned sector, size, body; int count, next; Sample *samples; } second;

static unsigned get(const unsigned char *d, int bytes) {
    unsigned v = 0;
    while (bytes--) {
        v = v << 8 | *d++;
    }
    return v;
}

/* ---- Cinepak: squares of 4 x 4 dots, each from one or four entries of two books that the file changes as it goes on ---- */

typedef struct { unsigned char dot[4][3]; } Entry;
static Entry all_books[2][8][2][256], (*books)[2][256] = all_books[0];           /* for each strip: [0] four entries a square, [1] one */

static unsigned char limit(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }

static void book_read(const unsigned char *d, const unsigned char *end, int id, Entry *book) {
    int i, k, size = id & 4 ? 4 : 6;
    unsigned mask = 0, flags = 0;
    for (i = 0; i < 256; i++) {
        if (id & 1 && !(mask >>= 1)) {
            if (d + 4 > end) {
                return;
            }
            flags = get(d, 4);
            d += 4;
            mask = 0x80000000;
        }
        if (!(id & 1) || flags & mask) {
            int u = 0, v = 0;
            if (d + size > end) {
                return;
            }
            if (size == 6) {
                u = (signed char)d[4];
                v = (signed char)d[5];
            }
            for (k = 0; k < 4; k++) {
                book[i].dot[k][0] = limit(d[k] + v * 2);
                book[i].dot[k][1] = limit(d[k] - u / 2 - v);
                book[i].dot[k][2] = limit(d[k] + u * 2);
            }
            d += size;
        }
    }
}

static void dot(int x, int y, const unsigned char *c) {
    unsigned char *to = picture + ((y + EDGE) * WIDE + x) * 4;
    if (y >= HIGH - 2 || x >= WIDE - 2) {       /* rubbish in all of them; a TV does not show it */
        return;
    }
    to[0] = c[0], to[1] = c[1], to[2] = c[2], to[3] = 255;
}

static void squares(const unsigned char *d, const unsigned char *end, int id, Entry (*book)[256], int top, int bottom) {
    unsigned mask = 0, flags = 0;
    int x, y, i, k;
#define NEXT_BIT() if (!(mask >>= 1)) { if (d + 4 > end) { return; } flags = get(d, 4); d += 4; mask = 0x80000000; }
    for (y = top; y < bottom && y + 4 <= HIGH; y += 4) {
        for (x = 0; x < WIDE; x += 4) {
            if (id & 1) {
                NEXT_BIT()
                if (!(flags & mask)) {
                    continue;                   /* as it was */
                }
            }
            if (!(id & 2)) {
                NEXT_BIT()
            }
            if (id & 2 || !(flags & mask)) {
                if (d >= end) {
                    return;
                }
                for (i = 0; i < 16; i++) {
                    dot(x + i % 4, y + i / 4, book[1][*d].dot[i / 8 * 2 + i % 4 / 2]);
                }
                d++;
            } else {
                if (d + 4 > end) {
                    return;
                }
                for (k = 0; k < 4; k++) {
                    for (i = 0; i < 4; i++) {
                        dot(x + k % 2 * 2 + i % 2, y + k / 2 * 2 + i / 2, book[0][d[k]].dot[i]);
                    }
                }
                d += 4;
            }
        }
    }
#undef NEXT_BIT
}

static void picture_read(const unsigned char *d, unsigned size) {
    const unsigned char *end = d + size, *stop, *piece;
    int i, strips, flags, top = 0;
    if (size < 12) {
        return;
    }
    flags = d[0];
    strips = get(d + 8, 2);
    d += 10;
    if (get(d, 2) != 0x1000 && get(d, 2) != 0x1100) {   /* Sega has put 2 or 6 bytes between */
        d += end - d > 6 && d[0] == 0xfe && !get(d + 1, 2) && d[3] == 6 ? 6 : 2;
    }
    for (i = 0; i < strips && i < 8 && d + 12 <= end; i++) {
        int bottom = top + (int)get(d + 8, 2);
        stop = d + get(d + 2, 2);
        stop = stop > end || stop <= d ? end : stop;
        if (i && !(flags & 1)) {
            memcpy(books[i], books[i - 1], sizeof books[0]);
        }
        for (d += 12; d + 4 <= stop; d = piece) {
            int id = d[0];
            unsigned long_ = get(d + 1, 3);
            piece = long_ < 4 || d + long_ > stop ? stop : d + long_;
            if (id >= 0x20 && id < 0x28) {
                book_read(d + 4, piece, id, books[i][id >> 1 & 1]);
            } else if (id >= 0x30 && id < 0x33) {
                squares(d + 4, piece, id, books[i], top, bottom);
            }
        }
        d = stop;
        top = bottom;
    }
}

/* ---- ADX: 18 bytes are 32 samples of one channel ---- */

static struct { int begun, first, second, old[2][2], kept; unsigned char rest[36]; } adx;       /* rest: what a piece of the file had too much for whole samples */

static int sound_read(const unsigned char *new, unsigned size, short *to, int room) {
    int n = 0, i;
    unsigned c;
    unsigned char *all = malloc(size + sizeof adx.rest), *d = all;
    memcpy(all, adx.rest, adx.kept);
    memcpy(all + adx.kept, new, size);
    size += adx.kept;
    adx.kept = 0;
    if (!adx.begun && size > 32 && get(d, 2) == 0x8000) {
        double a = M_SQRT2 - cos(2 * M_PI * get(d + 16, 2) / get(d + 8, 4)), b = M_SQRT2 - 1, k = (a - sqrt(a * a - b * b)) / b;
        unsigned skip = get(d + 2, 2) + 4;
        film.channels = d[7] == 1 ? 1 : 2;      /* the English patch's films say 1 in their own header, and have 2 */
        film.rate = get(d + 8, 4);
        adx.first = (int)floor(k * 8192 + 0.5);
        adx.second = (int)floor(-k * k * 4096 + 0.5);
        adx.begun = 1;
        d += skip;
        size -= skip < size ? skip : size;
    }
    while (adx.begun && size >= 18 * film.channels && n + 32 <= room && !(d[0] & 0x80)) {
        for (c = 0; c < film.channels; c++, d += 18) {
            int scale = (int)(get(d, 2) & 0x1fff) + 1, *old = adx.old[c];
            for (i = 0; i < 32; i++) {
                int v = d[2 + i / 2] >> (i & 1 ? 0 : 4) & 15;
                v = (v & 8 ? v - 16 : v) * scale + ((adx.first * old[0] + adx.second * old[1]) >> 12);
                v = v > 32767 ? 32767 : v < -32768 ? -32768 : v;
                old[1] = old[0];
                old[0] = v;
                to[(n + i) * film.channels + c] = v;
            }
        }
        n += 32;
        size -= 18 * film.channels;
    }
    if (size < 18 * film.channels) {
        memcpy(adx.rest, d, adx.kept = size);
    }
    free(all);
    return n;
}

/* ---- the file ---- */

static void film_read(unsigned at, unsigned size, unsigned char *to) {
    if (film.english) {
        saturn_fan_read(film.sector, at, size, to);
    } else {
        saturn_read(film.sector, at, size, to);
    }
}

static unsigned char *sample_read(const Sample *s) {
    unsigned char *d = malloc(s->size + 8);
    memset(d, 0, s->size + 8);
    if (film.body + s->at + s->size <= film.size) {
        film_read(film.body + s->at, s->size, d);
    }
    return d;
}

EITHER_SIDE void saturn_film_close(void) {
    free(film.samples);
    free(second.samples);
    memset(&second, 0, sizeof second);
    film_words_behind(0);
    memset(&film, 0, sizeof film);
}

static Sample *table_read(int count) {
    unsigned char *table = malloc(count * 16);
    Sample *samples = malloc(count * sizeof(Sample));
    int i;
    film_read(64, count * 16, table);
    for (i = 0; i < count; i++) {
        samples[i].at = get(table + i * 16, 4);
        samples[i].size = get(table + i * 16 + 4, 4);
        samples[i].when = get(table + i * 16 + 8, 4);
        samples[i].long_ = get(table + i * 16 + 12, 4);
    }
    free(table);
    return samples;
}

/* name: "OP01"; english: the one with the fans' subtitles */
EITHER_SIDE int saturn_film_open(const char *name, int english) {
    char file[32];
    unsigned char head[64];
    int i;
    saturn_film_close();
    snprintf(file, sizeof file, "%s.CAK", name);
    snprintf(film.name, sizeof film.name, "%s", name);
    film.english = english;
    if (!(english ? saturn_fan_file(file, &film.sector, &film.size) : saturn_file(file, &film.sector, &film.size))) {
        return 0;
    }
    film_read(0, sizeof head, head);
    if (memcmp(head, "FILM", 4) || memcmp(head + 16, "FDSCcvid", 4) || memcmp(head + 24, "cvid", 4) || get(head + 28, 4) != HIGH || get(head + 32, 4) != WIDE || memcmp(head + 48, "STAB", 4)) {
        host_log("%s: not a film that is known", file);
        return 0;
    }
    film.body = get(head + 4, 4);
    film.channels = head[37] > 1 ? 2 : 1;
    film.rate = get(head + 40, 2);
    film.clock = get(head + 56, 4);
    film.count = get(head + 60, 4);
    if (!film.clock || !film.rate || film.count > 100000 || 64 + film.count * 16 > (int)film.body) {
        return 0;
    }
    film.samples = table_read(film.count);
    memset(pictures, 0, sizeof pictures);
    for (i = 3; i < (int)sizeof pictures; i += 4) {
        ((unsigned char *)pictures)[i] = 255;
    }
    memset(&adx, 0, sizeof adx);
    audio_cd_stop();
    film.owed = 0.12;                           /* so much sound waits */
    film.on = 1;
    host_log("%s from the Saturn's disc%s", file, english ? ", with the fans' subtitles" : "");
    return 1;
}

/* After saturn_film_open: also the one with the patch, if it is there. */
EITHER_SIDE void saturn_film_behind(void) {
    char file[32];
    unsigned char head[64];
    snprintf(file, sizeof file, "%s.CAK", film.name);
    if (film.english || !film.on || !saturn_fan_there() || !saturn_fan_file(file, &second.sector, &second.size)) {
        return;
    }
    saturn_fan_read(second.sector, 0, sizeof head, head);
    second.count = get(head + 60, 4);
    second.body = get(head + 4, 4);
    if (memcmp(head, "FILM", 4) || get(head + 28, 4) != HIGH || get(head + 32, 4) != WIDE || get(head + 56, 4) != film.clock || second.count > 100000 || 64 + second.count * 16 > (int)second.body) {
        second.count = 0;
        return;
    }
    {
        unsigned was = film.sector;             /* (the table is read from the film that is set) */
        film.sector = second.sector;
        film.english = 1;
        second.samples = table_read(second.count);
        film.sector = was;
        film.english = 0;
    }
}

static void second_go(void) {
    for (; second.next < second.count; second.next++) {
        Sample *s = &second.samples[second.next];
        if (s->when != 0xffffffff) {
            unsigned char *d;
            if ((s->when & 0x7fffffff) > film.time * film.clock) {
                break;
            }
            d = calloc(1, s->size + 8);
            if (second.body + s->at + s->size <= second.size) {
                saturn_fan_read(second.sector, second.body + s->at, s->size, d);
            }
            picture = pictures[1];
            books = all_books[1];
            picture_read(d, s->size);
            picture = pictures[0];
            books = all_books[0];
            free(d);
            film_words_behind(pictures[1]);
        }
    }
}

static void sound_go(double seconds) {
    static short sound[65536];
    film.owed += seconds;
    while (film.owed > 0 && film.next_sound < film.count) {
        Sample *s = &film.samples[film.next_sound++];
        if (s->when == 0xffffffff) {
            unsigned char *d = sample_read(s);
            int n = sound_read(d, s->size, sound, sizeof sound / 4), i;
            free(d);
            for (i = 0; i < n; i += 2048) {
                audio_cd(sound + i * film.channels, n - i < 2048 ? n - i : 2048, film.rate, film.channels);
            }
            film.owed -= n / (double)film.rate;
        }
    }
}

/* These begin at the same moment and are the same music on both discs; six of them were recorded far too quietly for the PlayStation's few bits. */
EITHER_SIDE int saturn_film_sound(const char *name) {
    static const char *const same[] = {"TITLE01", "OP01", "END01A", "END01B", "END02B1", "END02B2", "END03A", "END03B", "END04", "MULTILG"};
    unsigned i;
    for (i = 0; i < sizeof same / sizeof *same && strcmp(same[i], name); i++) {
    }
    if (i == sizeof same / sizeof *same || !saturn_film_open(name, 0)) {
        return 0;
    }
    film.owed = -0.05;                          /* the PlayStation's own begins to be heard that much later: more has to wait before it flows */
    film.only_sound = 1;
    return 1;
}

EITHER_SIDE int saturn_film_sounds(void) { return film.on && film.only_sound; }
EITHER_SIDE void saturn_film_hear(double seconds) { sound_go(seconds); }

/* seconds: since the last time. 0 = it is over */
EITHER_SIDE int saturn_film_go(double seconds) {
    static double last_until;
    if (!film.on) {
        return 0;
    }
    for (; film.next_picture < film.count; film.next_picture++) {
        Sample *s = &film.samples[film.next_picture];
        if (s->when == 0xffffffff) {
            continue;
        }
        if ((s->when & 0x7fffffff) > film.time * film.clock) {
            break;
        }
        {
            unsigned char *d = sample_read(s);
            picture_read(d, s->size);
            free(d);
        }
        last_until = ((s->when & 0x7fffffff) + s->long_) / (double)film.clock;
        film.shown = 1;
    }
    sound_go(seconds);
    second_go();
    film_words_at(film.time);
    film.time += seconds;
    film_voices_at(film.time);
    return film.next_picture < film.count || film.time < last_until;
}

const unsigned char *saturn_film_picture(int *w, int *h) {
    if (!film.on || !film.shown) {
        return 0;
    }
    *w = WIDE;
    *h = HIGH + 2 * EDGE;
    if (film.english || saturn_patched() || film_words_run()) {        /* (the next picture of the file builds on this one, so it stays as it is) */
        static unsigned char shown[sizeof pictures[0]];
        memcpy(shown, picture, sizeof shown);
        if (film_words_run()) {
            film_words_clean(shown, WIDE, HIGH + 2 * EDGE);
        } else {
            film_respell(film.name, film.time, shown, WIDE, EDGE);
        }
        return shown;
    }
    return picture;
}
