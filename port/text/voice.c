/* The voices of the PlayStation 2 remake (USA) for the conversations, from the player's disc. SOUND_EN/BRQSOUND.SFS has all of its sounds: first the places of all of them, in sectors from
 * its beginning, then the sounds. The voices are the last 1,934, one channel in Sony's four bits, 22,050 times a second, each behind 48 bytes with its length ("VAGp"). Which one belongs
 * to a text is written in the remake's file for that text (dialogue.c), and which part of it in dialogue.txt, where the PlayStation game has two texts for one there. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../host/host.h"
#include "../host/settings.h"
#include "text.h"
#include "image.h"

enum { FIRST = 0xba, VOICES = 1934, TABLE = 5 * 2048, SLOW = 22050, FADE = 1300 };
static Image disc;
static unsigned begins, places[TABLE / 4];
static short *samples;                          /* what is being said */
static int count, at, half, fades, unheard;

static unsigned word(const unsigned char *p) { return p[0] | p[1] << 8 | p[2] << 16 | (unsigned)p[3] << 24; }

int voice_there(void) { return !!disc.file; }
int voice_plays(void) { return at < count && !fades; }
void voice_stop(void) { fades = at < count && !fades ? FADE : fades; }
void voice_heard(void) { unheard = 0; }         /* the game goes on: said for each of its pictures */

int voice_open(const char *path) {
    static unsigned char table[TABLE];
    Image m;
    unsigned size, i;
    if (!image_open(&m, path)) {
        return 0;
    }
    if (!image_find(&m, "SOUND_EN\\BRQSOUND.SFS", &begins, &size)) {
        image_close(&m);
        return 0;
    }
    image_read(&m, begins, TABLE, table);
    for (i = 0; i < TABLE / 4; i++) {
        places[i] = word(table + i * 4);
    }
    if (places[0] != 5 || places[FIRST + VOICES] * 2048 != size) {
        host_log("%s: the voices are not where they should be", path);
        image_close(&m);
        return 0;
    }
    image_close(&disc);
    disc = m;
    return 1;
}

/* from, until: hundredths of a second; until 0 = to its end */
int voice_start(int number, int from, int until) {
    static const int before[5] = {0, 60, 115, 98, 122}, before_that[5] = {0, 0, -52, -55, -60};
    unsigned char *d;
    unsigned long_, i, k;
    int one = 0, two = 0, first, n = 0;
    count = at = half = fades = 0;
    if (!disc.file || number < 0 || number >= VOICES) {
        return 0;
    }
    long_ = (places[FIRST + number + 1] - places[FIRST + number]) * 2048;
    if (long_ < 64 || long_ > 1 << 22) {
        return 0;
    }
    d = malloc(long_);
    image_read(&disc, begins + places[FIRST + number], long_, d);
    if (memcmp(d, "VAGp", 4)) {
        free(d);
        return 0;
    }
    i = d[12] << 24 | d[13] << 16 | d[14] << 8 | d[15];
    long_ = i < long_ - 48 ? i + 48 : long_;
    free(samples);
    samples = malloc((long_ / 16 * 28 + 1) * sizeof *samples);
    for (i = 48; i + 16 <= long_ && d[i + 1] != 7; i += 16) {
        int shift = d[i] & 15, kind = d[i] >> 4 < 5 ? d[i] >> 4 : 0;
        for (k = 0; k < 28; k++) {
            int s = (short)((k & 1 ? d[i + 2 + k / 2] >> 4 : d[i + 2 + k / 2] & 15) << 12) >> shift;
            s += (one * before[kind] + two * before_that[kind] + 32) >> 6;
            s = s > 32767 ? 32767 : s < -32768 ? -32768 : s;
            samples[n++] = s;
            two = one;
            one = s;
        }
        if (d[i + 1] & 1) {
            break;
        }
    }
    free(d);
    first = from * (SLOW / 50) / 2;
    count = until && until * (SLOW / 50) / 2 < n ? until * (SLOW / 50) / 2 : n;
    at = first < count ? first : count;
    for (k = 0; k < 220 && first && at + k < (unsigned)count; k++) {      /* no click where it is cut */
        samples[at + k] = samples[at + k] * (int)k / 220;
    }
    for (k = 0; k < 220 && count < n && count - 1 - (int)k > at; k++) {
        samples[count - 1 - k] = samples[count - 1 - k] * (int)k / 220;
    }
    unheard = 0;
    return 1;
}

/* Adds it to the game's sound, 44,100 times a second: every other sample is worked out from the six around it. loud: 65536 = as it is */
void voice_mix(short *sound, int much, int loud) {
    if (at < count && ++unheard > 12) {         /* the game stands still: so does the voice */
        if (unheard > 900) {
            at = count;
        }
        return;
    }
    for (; much && at < count; much--, sound += 2) {
#define S(i) (at + (i) >= 0 && at + (i) < count ? samples[at + (i)] : 0)
        int s = half ? (3 * (S(-2) + S(3)) - 25 * (S(-1) + S(2)) + 150 * (S(0) + S(1))) / 256 : S(0), c;
        s = (int)((long long)s * loud >> 16);
        if (fades) {
            s = s * fades / FADE;
            if (!--fades) {
                at = count;
            }
        }
        for (c = 0; c < 2; c++) {
            int all = sound[c] + s;
            sound[c] = all > 32767 ? 32767 : all < -32768 ? -32768 : all;
        }
        at += half;
        half ^= 1;
    }
    if (at >= count) {
        fades = 0;
    }
}
