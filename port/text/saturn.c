/* The Saturn version's disc (T-33901G). Its main program BRQ.BIN lies as it is at 0x06058000; the floor files are packed like this version's own files, and lie at
 * 0x060b8000. Everything is big endian. Where the tables are: docs/saturn.md of the decompilation. */
#include <stdlib.h>
#include <string.h>
#include "../host/host.h"
#include "image.h"
#include "saturn.h"

#define BRQ 0x06058000
#define FLOOR 0x060b8000
static Image image, fan;                        /* fan: the disc with the English patch, as a patch or as an image of its own; read only for its texts and films */
static char image_path[1024];
static unsigned char *brq;
static unsigned brq_size;
static SaturnFloor floors[48];
static int floor_count;
static unsigned char *program;                  /* the floor file that was read last */

static unsigned get(const unsigned char *d, unsigned size, unsigned at, int bytes) {
    unsigned v = 0;
    while (bytes--) {
        v = v << 8 | (at < size ? d[at] : 0);
        at++;
    }
    return v;
}

EITHER_SIDE unsigned saturn_16(unsigned at) { return get(brq, brq_size, at - BRQ, 2); }
EITHER_SIDE unsigned saturn_32(unsigned at) { return get(brq, brq_size, at - BRQ, 4); }
EITHER_SIDE int saturn_there(void) { return brq != 0; }
static int patched;
EITHER_SIDE int saturn_patched(void) { return brq && patched; }
EITHER_SIDE int saturn_file(const char *name, unsigned *sector, unsigned *size) { return brq && image_find(&image, name, sector, size); }

#define JAPANESE 0x5dee817a
#define ENGLISH 0x7cadbb34                      /* the English patch has changed only where the texts are; 1.0.0 and 1.0.1 are the same here */
/* Its main program, and which one it is. 0 = it is no such disc */
static unsigned char *main_program(const Image *m, unsigned *long_, unsigned *is) {
    unsigned sector, size, i, sum = 0x811c9dc5;
    unsigned char *d;
    if (!image_find(m, "BRQ.BIN", &sector, &size) || size > 1 << 20) {
        return 0;
    }
    d = malloc(size);
    image_read(m, sector, size, d);
    for (i = 0x0608cc48 - BRQ; i < 0x0608d088 - BRQ; i++) {     /* the player's and the creatures' values */
        sum = (sum ^ (i < size ? d[i] : 0)) * 0x01000193;
    }
    for (i = 0x060928e0 - BRQ; i < 0x06095c08 - BRQ; i++) {     /* the items */
        sum = (sum ^ (i < size ? d[i] : 0)) * 0x01000193;
    }
    *long_ = size;
    *is = sum;
    return d;
}

static void fan_forget(void) {
    if (fan.file) {
        image_close(&fan);
    }
}

int saturn_open(const char *path) {
    Image m;
    unsigned size, sum;
    unsigned char *d;
    if (!image_open(&m, path)) {
        return 0;
    }
    d = m.delta ? 0 : main_program(&m, &size, &sum);        /* (a patch is not a disc) */
    if (!d) {
        image_close(&m);
        return 0;
    }
    if (sum != JAPANESE && sum != ENGLISH) {
        host_log("%s: another version of the Saturn's disc (%08x)", path, sum);
        free(d);
        image_close(&m);
        return -1;
    }
    free(brq);
    patched = sum == ENGLISH;
    brq = d;
    brq_size = size;
    image_close(&image);
    image = m;
    if (fan.delta) {                            /* it was read through the other one */
        fan_forget();
    }
    snprintf(image_path, sizeof image_path, "%s", path);
    floor_count = 0;
    free(program);
    program = 0;
    return 1;
}

int saturn_is_japanese(const char *path) {
    Image m;
    unsigned size, sum = 0;
    if (!image_open(&m, path)) {
        return 0;
    }
    free(m.delta ? 0 : main_program(&m, &size, &sum));
    image_close(&m);
    return sum == JAPANESE;
}

int saturn_fan_open(const char *path) {
    Image m;
    unsigned size, sum = 0;
    unsigned char *d;
    if (!image_open_on(&m, path, brq && !patched ? image_path : "")) {
        return 0;
    }
    d = main_program(&m, &size, &sum);
    free(d);
    if (sum != ENGLISH) {
        image_close(&m);
        return d && sum != JAPANESE ? -1 : 0;
    }
    fan_forget();
    fan = m;
    return 1;
}

static const Image *english(void) { return fan.file ? &fan : saturn_patched() ? &image : 0; }
EITHER_SIDE int saturn_fan_there(void) { return english() != 0; }
EITHER_SIDE int saturn_fan_apart(void) { return fan.file != 0; }
int saturn_fan_file(const char *name, unsigned *sector, unsigned *size) { return english() && image_find(english(), name, sector, size); }
static void part_of(const Image *from, unsigned sector, unsigned at, unsigned size, unsigned char *to) {
    unsigned char *all = malloc(size + 4096);
    image_read(from, sector + at / 2048, at % 2048 + size, all);
    memcpy(to, all + at % 2048, size);
    free(all);
}
EITHER_SIDE void saturn_read(unsigned sector, unsigned at, unsigned size, unsigned char *to) { part_of(&image, sector, at, size, to); }
void saturn_fan_read(unsigned sector, unsigned at, unsigned size, unsigned char *to) { part_of(english() ? english() : &image, sector, at, size, to); }

/* The game's own packing: up to 127 bytes as they are, or a piece of what is there already. */
static unsigned char *unpacked(const unsigned char *d, unsigned size, unsigned *long_) {
    unsigned char *to = malloc(1 << 20);
    unsigned i = 0, n = 0;
    while (i < size && d[i] && n < (1 << 20) - 256) {
        unsigned c = d[i++];
        if (c & 0x80) {
            unsigned back = d[i++] + 1u;
            for (c = (c & 0x7f) + 3; c && back <= n; c--, n++) {
                to[n] = to[n - back];
            }
        } else {
            for (; c && i < size; c--) {
                to[n++] = d[i++];
            }
        }
    }
    *long_ = n;
    return to;
}

/* Pairs of a number and its chance, until the chances come to 16. */
static int pairs(const unsigned char *d, unsigned size, unsigned at, unsigned short *to) {
    unsigned all = 0, n = 0;
    at -= FLOOR;
    if (at >= size) {
        return 0;
    }
    while (all < 16 && n < 24) {
        to[n++] = get(d, size, at, 2);
        all += to[n++] = get(d, size, at + 2, 2);
        at += 4;
    }
    return all == 16;
}

/* A floor file as it is in the Saturn's memory; the last one is kept. */
static unsigned program_size;
static char program_name[12];

static int program_open(const char *name) {
    char file[24];
    unsigned sector, size;
    unsigned char *packed;
    if (!brq) {
        return 0;
    }
    if (program && !strcmp(program_name, name)) {
        return 1;
    }
    snprintf(file, sizeof file, "%s.BIN", name);
    if (!image_find(&image, file, &sector, &size) || size > 1 << 20) {
        return 0;
    }
    packed = malloc(size);
    image_read(&image, sector, size, packed);
    free(program);
    program = unpacked(packed, size, &program_size);
    free(packed);
    snprintf(program_name, sizeof program_name, "%s", name);
    return 1;
}

EITHER_SIDE unsigned saturn_word(const char *name, unsigned at) { return program_open(name) ? get(program, program_size, at - FLOOR, 4) : 0; }
EITHER_SIDE unsigned saturn_half(const char *name, unsigned at) { return program_open(name) ? get(program, program_size, at - FLOOR, 2) : 0; }

/* Some files are for more than one floor and have a table for each: number counts them from 0. */
EITHER_SIDE const SaturnFloor *saturn_floor(const char *name) { return saturn_floor_of(name, 0); }
EITHER_SIDE const SaturnFloor *saturn_floor_of(const char *name, int number) {
    unsigned long_, i, at;
    unsigned char *d;
    SaturnFloor *f;
    int k;
    if (!brq) {
        return 0;
    }
    for (k = 0; k < floor_count; k++) {
        if (!strcmp(floors[k].name, name) && floors[k].number == number) {
            return &floors[k];
        }
    }
    if (floor_count == 48 || !program_open(name)) {
        return 0;
    }
    d = program;
    long_ = program_size;
    f = &floors[floor_count++];
    memset(f, 0, sizeof *f);
    snprintf(f->name, sizeof f->name, "%s", name);
    f->number = number;
#define WORD(n) get(d, long_, 0x48 * number + 4 * (n), 4)
    f->has_plans = pairs(d, long_, WORD(10), f->plans);
    f->has_enemies = pairs(d, long_, WORD(15), f->enemies);
    f->has_items = pairs(d, long_, WORD(17), f->items);
    for (i = 0, at = WORD(12) - FLOOR; i < WORD(13) >> 16 && i < 23; i++) {
        f->kinds[i] = get(d, long_, at + 16 * i, 2);
    }
    for (i = 0, at = WORD(14) - FLOOR; at < long_ && i < 23; i++) {
        f->shares[i] = get(d, long_, at + 2 * i, 2);
    }
    for (i = 0, at = WORD(16) - FLOOR; at < long_ && i < 39 && get(d, long_, at + 2 * i, 2); i++) {
        f->times[i] = get(d, long_, at + 2 * i, 2);
    }
    f->has_times = i > 0;
#undef WORD
    return f;
}
