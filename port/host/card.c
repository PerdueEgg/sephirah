/* The memory card: a file beside the program, in the form that emulators use too (128 KB, as the card itself). */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "host.h"

#define SIZE 0x20000
static unsigned char card[SIZE];
static char path[MAX_PATH + 32];

static void seal(int frame) {                   /* the last byte of a frame of 128: all others together */
    unsigned char *p = card + frame * 128, x = 0;
    int i;
    for (i = 0; i < 127; i++) {
        x ^= p[i];
    }
    p[127] = x;
}

EITHER_SIDE void card_seal(int frame) { seal(frame); }

/* An empty card: "MC", 15 free blocks, the list of bad places with nothing in it. */
EITHER_SIDE void card_empty(void) {
    int i;
    memset(card, 0, 0x2000);
    memset(card + 0x2000, 0xff, SIZE - 0x2000);
    card[0] = 'M';
    card[1] = 'C';
    seal(0);
    for (i = 1; i < 16; i++) {
        card[i * 128] = 0xa0;
        card[i * 128 + 8] = card[i * 128 + 9] = 0xff;
        seal(i);
    }
    for (i = 16; i < 36; i++) {
        memset(card + i * 128, 0xff, 4);
        card[i * 128 + 8] = card[i * 128 + 9] = 0xff;
        seal(i);
    }
    memcpy(card + 63 * 128, card, 128);
}

/* 0 = there is a file, but it is no card or cannot be read: it is left alone, and the game has no card */
EITHER_SIDE unsigned char *card_open(void) {
    static int state;                           /* 1 = there, 2 = no use */
    FILE *f;
    if (state) {
        return state == 1 ? card : 0;
    }
    state = 1;
    snprintf(path, sizeof path, "%s" SLASH "baroque.mcd", host_folder());
    f = fopen(path, "rb");
    if (!f) {
        if (GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES) {
            state = 2;
        }
        card_empty();
    } else {
        if (fread(card, 1, SIZE, f) != SIZE || card[0] != 'M' || card[1] != 'C') {
            state = 2;
        }
        fclose(f);
    }
    if (state == 2) {
        host_log("baroque.mcd is not a memory card that can be used");
        return 0;
    }
    return card;
}

/* The whole card is written beside the old one and then takes its place, so that nothing is lost if it goes wrong half way. */
EITHER_SIDE int card_store(void) {
    char beside[MAX_PATH + 40];
    FILE *f;
    int good;
    snprintf(beside, sizeof beside, "%s.new", path);
    f = fopen(beside, "wb");
    if (!f) {
        host_log("the memory card cannot be written: %s", beside);
        return 0;
    }
    good = fwrite(card, 1, SIZE, f) == SIZE;
    good = !fclose(f) && good;
    good = good && MoveFileExA(beside, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    if (!good) {
        host_log("the memory card was not written: %s", path);
    }
    return good;
}
