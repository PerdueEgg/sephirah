/* The voices of the PlayStation 2 remake for the conversations, from the player's disc: English ones from that for the USA, Japanese ones from that for Japan, where the recordings have the same
 * numbers. SOUND_EN/BRQSOUND.SFS (in Japan SOUND/BRQSOUND.SFS) has all of its sounds: first the places of all of them, in sectors from
 * its beginning, then the sounds. The voices are the last 1,934, one channel in Sony's four bits, 22,050 times a second (some Japanese ones 24,000), each behind 48 bytes with its length ("VAGp"). Which one belongs
 * to a text is written in the remake's file for that text (dialogue.c), and which part of it in dialogue.txt, where the PlayStation game has two texts for one there. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../host/host.h"
#include "../host/settings.h"
#include "text.h"
#include "image.h"

enum { FIRST = 0xba, EFFECTS = 157, VOICES = 1934, TABLE = 5 * 2048, SLOW = 22050, FADE = 1300 };
typedef struct { Image disc; unsigned begins, places[TABLE / 4]; } Recordings;
static Recordings discs[2];                     /* English, Japanese */
static short *samples;                          /* what is being said */
static int all, count, at, half, fades, unheard;        /* all: how much there is; count: where it ends now */
static int until_text, piece_begins, piece_ends, last = -1;     /* until_text: so far the text has to wait for it; the piece of the last line, and where the next line would go on; last: the recording */
static int within;                              /* the last line was cut within a sentence */
static int holds;                               /* it begins only after so many dots, -1 = when it is told to */

static unsigned word(const unsigned char *p) { return p[0] | p[1] << 8 | p[2] << 16 | (unsigned)p[3] << 24; }

int voice_have(int japanese) { return !!discs[japanese].disc.file; }
int voice_there(void) { return voice_have(settings.voices == 2); }
EITHER_SIDE int voice_plays(void) { return at < until_text && at < count && !fades; }
int voice_number(void) { return last; }
EITHER_SIDE int voice_goes_beyond(void) { return within; }
EITHER_SIDE void voice_stop(void) { fades = at < count && !fades ? FADE : fades; }
EITHER_SIDE void voice_heard(void) { unheard = 0; }         /* the game goes on: said for each of its pictures */

int voice_open(const char *path, int japanese) {
    Recordings *to = &discs[japanese];
    static unsigned char table[TABLE];
    Image m;
    unsigned size, i, begins, places[TABLE / 4];
    if (!image_open(&m, path)) {
        return 0;
    }
    if (!image_find(&m, japanese ? "SOUND\\BRQSOUND.SFS" : "SOUND_EN\\BRQSOUND.SFS", &begins, &size)) {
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
    image_close(&to->disc);
    to->disc = m;
    to->begins = begins;
    memcpy(to->places, places, sizeof places);
    return 1;
}

/* Another speed: between each two dots, by the four around the place. */
static short *at_our_speed(short *from, int *n, int speed) {
    int count = (int)((long long)*n * SLOW / speed), i, k;
    short *to = malloc((count + 1) * sizeof *to);
    for (i = 0; i < count; i++) {
        double x = (double)i * speed / SLOW, t = x - (int)x, p[4], s;
        for (k = 0; k < 4; k++) {
            int j = (int)x + k - 1;
            p[k] = from[j < 0 ? 0 : j >= *n ? *n - 1 : j];
        }
        s = p[1] + t * (p[2] - p[0] + t * (2 * p[0] - 5 * p[1] + 4 * p[2] - p[3] + t * (3 * (p[1] - p[2]) + p[3] - p[0]))) / 2;
        to[i] = s > 32767 ? 32767 : s < -32768 ? -32768 : (short)s;
    }
    free(from);
    *n = count;
    return to;
}

/* a recording's dots; 0 = there is none */
static short *voice_read(int number, int *n) {
    static const int before[5] = {0, 60, 115, 98, 122}, before_that[5] = {0, 0, -52, -55, -60};
    unsigned char *d;
    short *to;
    unsigned long_, i, k;
    int one = 0, two = 0, speed;
    Recordings *r = &discs[settings.voices == 2];
    const unsigned *places = r->places;
    *n = 0;
    if (!r->disc.file || number < -EFFECTS || number >= VOICES) {      /* below 0: the effects that lie before them, in the same form (not all are as fast) */
        return 0;
    }
    long_ = (places[FIRST + number + 1] - places[FIRST + number]) * 2048;
    if (long_ < 64 || long_ > 1 << 22) {
        return 0;
    }
    d = malloc(long_);
    image_read(&r->disc, r->begins + places[FIRST + number], long_, d);
    if (memcmp(d, "VAGp", 4)) {
        free(d);
        return 0;
    }
    i = d[12] << 24 | d[13] << 16 | d[14] << 8 | d[15];
    long_ = i < long_ - 48 ? i + 48 : long_;
    speed = d[16] << 24 | d[17] << 16 | d[18] << 8 | d[19];
    to = malloc((long_ / 16 * 28 + 1) * sizeof *to);
    for (i = 48; i + 16 <= long_ && d[i + 1] != 7; i += 16) {
        int shift = d[i] & 15, kind = d[i] >> 4 < 5 ? d[i] >> 4 : 0;
        for (k = 0; k < 28; k++) {
            int s = (short)((k & 1 ? d[i + 2 + k / 2] >> 4 : d[i + 2 + k / 2] & 15) << 12) >> shift;
            s += (one * before[kind] + two * before_that[kind] + 32) >> 6;
            s = s > 32767 ? 32767 : s < -32768 ? -32768 : s;
            to[(*n)++] = s;
            two = one;
            one = s;
        }
        if (d[i + 1] & 1) {
            break;
        }
    }
    free(d);
    return speed > SLOW * 21 / 20 && speed <= 48000 && *n ? at_our_speed(to, n, speed) : to;
}

static int place(int hundredths, int most) {
    int p = hundredths * (SLOW / 50) / 2;
    return hundredths && p < most ? p : most;
}

/* Between sentences the actors take their time. A text does not wait for silence at its end, and does not begin with it. */
enum { QUIET = 400 };
static void text_until(int p) {
    int k;
    piece_ends = until_text = p;
    for (k = p - 1; k > at && abs(samples[k]) < QUIET; k--) {
    }
    k += SLOW / 8;
    until_text = k < p ? k : p;
}

/* from, until: hundredths of a second; until 0 = to its end */
int voice_start(int number, int from, int until) {
    int k;
    free(samples);
    samples = voice_read(number, &all);
    count = place(until, all);
    at = from ? place(from, all) : 0;
    for (k = at; k < count && abs(samples[k]) < QUIET; k++) {
    }
    at = k < count && k - SLOW / 16 > at ? k - SLOW / 16 : at;
    piece_begins = at;
    text_until(count);
    half = fades = unheard = holds = within = 0;
    last = samples ? number : -1;
    for (k = 0; k < 220 && at && at + k < count; k++) {         /* no click where it begins in the middle */
        samples[at + k] = samples[at + k] * k / 220;
    }
    return !!samples;
}

/* The one that has just been started should be through after so many hundredths: its pauses are made shorter, as far as that is needed and as they go. */
void voice_fit(int hundredths) {
    enum { LEFT = SLOW / 8 };
    int want = hundredths * (SLOW / 50) / 2, over = until_text - at - want, spare = 0, pass, k, from, to = at;
    if (!samples || over <= 0) {
        return;
    }
    for (pass = 0; pass < 2; pass++) {
        for (k = at; k < until_text;) {
            for (from = k; k < until_text && abs(samples[k]) < QUIET; k++) {
            }
            if (k - from > LEFT) {
                int less = pass ? (int)((long long)(k - from - LEFT) * (over < spare ? over : spare) / spare) : 0, keep = (k - from - less) / 2;
                spare += pass ? 0 : k - from - LEFT;
                if (pass) {
                    memmove(samples + to, samples + from, keep * sizeof *samples);
                    memmove(samples + to + keep, samples + from + keep + less, (k - from - less - keep) * sizeof *samples);
                    to += k - from - less;
                }
            } else if (pass) {
                memmove(samples + to, samples + from, (k - from) * sizeof *samples);
                to += k - from;
            }
            if (k < until_text) {
                samples[to] = pass ? samples[k] : samples[to];
                to += pass;
                k++;
            }
        }
        if (!spare) {
            return;
        }
    }
    memmove(samples + to, samples + until_text, (all - until_text) * sizeof *samples);
    k = until_text - to;
    until_text -= k;
    piece_ends -= k;
    count -= k;
    all -= k;
}

/* The next line's piece of the same recording, which is still to be heard: it just goes on. */
int voice_goes_on(int number, int from, int until) {
    int p = place(from, all);
    if (number != last || at >= count || !from || p != piece_ends) {
        return 0;
    }
    count = place(until, all);
    piece_begins = p;
    text_until(count);
    fades = within = 0;
    return 1;
}

/* The one that has just been started waits: so many hundredths, or (below 0) until this is said again. */
EITHER_SIDE void voice_waits(int hundredths) { holds = hundredths < 0 ? -1 : hundredths * (SLOW / 50) / 2; }

/* hundredths until the last line's piece begins, or ends */
EITHER_SIDE int voice_until(int ends) {
    int left = at < count ? (ends ? piece_ends : piece_begins) - at + (holds > 0 ? holds : 0) : 0;
    return left > 0 ? left * 2 / (SLOW / 50) : 0;
}

/* It was cut within a sentence: it goes on a little, for the next line. */
void voice_leave(int until) {
    int p = place(until, all);
    within = 1;
    text_until(p);
    count = p + SLOW * 6 / 10 < all ? p + SLOW * 6 / 10 : all;
}

/* another one behind it */
int voice_more(int number, int from, int until) {
    int n, first, k;
    short *more = voice_read(number, &n), *both;
    if (!more) {
        return 0;
    }
    first = from ? place(from, n) : 0;
    n = place(until, n) - first;
    both = malloc((count + SLOW / 5 + n + 1) * sizeof *both);
    memcpy(both, samples, count * sizeof *both);
    memset(both + count, 0, SLOW / 5 * sizeof *both);
    for (k = 0; k < n; k++) {
        both[count + SLOW / 5 + k] = more[first + k];
    }
    free(more);
    free(samples);
    samples = both;
    all = count = count + SLOW / 5 + n;
    text_until(count);
    last = number;
    return 1;
}

/* ---- a second one ---- */

static short *under;
static int under_all, under_at, under_loops, under_loud, under_left, under_fade;       /* under_left of under_fade: how much of the fading is still to come; 0 = it does not fade */

void voice_under(int number, int loops, int percent) {
    free(under);
    under = voice_read(number, &under_all);
    under_at = under_left = under_fade = 0;
    under_loops = loops;
    under_loud = percent;
}

void voice_under_fades(int tenths) {
    if (under && !under_fade) {
        under_left = under_fade = tenths * SLOW / 5;
    }
}

static void under_mix(short *sound, int much, int loud) {
    static int half;
    for (; under && much; much--, sound += 2) {
        int after = under_at + 1 < under_all ? under[under_at + 1] : under_loops ? under[0] : 0, s = half ? (under[under_at] + after) / 2 : under[under_at], c;
        s = (int)((long long)s * loud * under_loud / 100 >> 16);
        if (under_fade) {
            s = (int)((long long)s * under_left / under_fade);
            under_left--;
        }
        for (c = 0; c < 2; c++) {
            int all = sound[c] + s;
            sound[c] = all > 32767 ? 32767 : all < -32768 ? -32768 : all;
        }
        under_at += half;
        half ^= 1;
        if (under_at >= under_all && under_loops) {
            under_at = 0;
        }
        if (under_at >= under_all || under_fade && under_left <= 0) {
            free(under);
            under = 0;
        }
    }
}

/* Adds it to the game's sound, 44,100 times a second: every other sample is worked out from the six around it. loud: 65536 = as it is */
void voice_mix(short *sound, int much, int loud) {
    if (unheard <= 12 || at >= count) {
        under_mix(sound, much, loud);
    }
    if (at < count && ++unheard > 12) {         /* the game stands still: so does the voice */
        if (unheard > 900) {
            at = count;
        }
        return;
    }
    if (at < count && holds) {
        static int waited;                      /* nobody lets it go on: whoever wanted to speak has gone */
        waited = holds < 0 ? waited + much : 0;
        if (fades || waited > SLOW * 2 * 5) {
            at = count;
            waited = fades = 0;
        } else if (holds > 0) {
            holds = holds > much / 2 ? holds - much / 2 : 0;
        }
        return;
    }
    for (; much && at < count; much--, sound += 2) {
#define S(i) (at + (i) >= 0 && at + (i) < count ? samples[at + (i)] : 0)
        int s = half ? (3 * (S(-2) + S(3)) - 25 * (S(-1) + S(2)) + 150 * (S(0) + S(1))) / 256 : S(0), c;
        s = (int)((long long)s * loud >> 16);
        if (count < all && count - at < 220) {  /* no click where it is cut */
            s = s * (count - at) / 220;
        }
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
