#include "types.h"
#include "sdk/psx.h"
#include "../host/host.h"
#include "../host/controls.h"
/* Time, interrupts, the controller, and the few functions of the C library that the game calls through Sony's. */

static void (*g_every_blank)(void);
static u8 *g_pad_data;
static s32 g_pad_plain;
static u8 *g_motors;                            /* what the game wants of the two motors; the console looks there all the time */

extern void disc_turns(void);
extern void test_items(void), test_say(void);
extern s32 film_runs(void);

void blank(void) {
    video_blank();
    disc_turns();
    if (options.say && video_blanks() > 750) {
        test_say();
    }
    if (options.items && options.items[0] == 'a' && options.items[1] == 'l') {      /* tests: --items all = everything has been seen */
        memset((void *)0x8010c7a8, 0xff, 0x20);
        memset((void *)0x8010bee8, 0xff, 0x20);
        *(u16 *)0x8010bf08 = 0xffff;
    } else if (options.items && video_blanks() > options.items_from) {
        test_items();
    }
    audio_blank();
    if (g_pad_data) {                           /* the pad as the console hears it: 0 = it is there, its kind, the buttons (a bit is 0 when held), the sticks */
        static u32 start_until;
        u32 held = controls_pad(&g_pad_plain, g_pad_data + 4);
        if (film_runs()) {                      /* a film looks at the pad only 15 times a second or less: a short press of Start must not be lost */
            if (!(held & 0x0800)) {
                start_until = video_blanks() + 8;
            } else if (video_blanks() < start_until) {
                held &= ~0x0800;
            }
        }
        g_pad_data[0] = 0;
        g_pad_data[1] = g_pad_plain ? 0x41 : 0x73;
        g_pad_data[2] = held >> 8;
        g_pad_data[3] = held;
        controls_rumble(g_motors && !g_pad_plain ? g_motors[1] : 0, g_motors && !g_pad_plain && g_motors[0] == 1);
    }
    if (g_every_blank) {
        g_every_blank();
    }
}

/* -1 = how many pictures so far; 0 = waits for the next; more = until so many are over since the last time */
s32 VSync(s32 mode) {
    static u32 last;
    if (mode < 0) {
        return video_blanks();
    }
    if (mode == 1) {
        return 0;
    }
    do {
        blank();
    } while ((s32)(video_blanks() - last) < mode);
    last = video_blanks();
    return 0;
}

void VSyncCallback(void (*function)(void)) { g_every_blank = function; }
void StopCallback(void) { g_every_blank = 0; }
void ResetCallback(void) { g_every_blank = 0; }
s32 EnterCriticalSection(void) { return 1; }
void ExitCriticalSection(void) {}

void PadInitDirect(void *a, void *b) {
    g_pad_data = a;
    g_pad_data[0] = 0xff;
    *(u8 *)b = 0xff;
}

void PadStartCom(void) {}
s32 PadGetState(s32 port) { return g_pad_plain ? 2 : 6; }               /* found; its motors are known */
s32 PadInfoMode(s32 port, s32 what, s32 n) { return g_pad_plain ? 0 : 7; }    /* 7 = with sticks and motors */
void PadSetAct(s32 port, u8 *data, s32 size) { g_motors = data; }
s32 PadSetActAlign(s32 port, u8 *data) { return 1; }

/* the number that Sony's rand goes on from, where the console has it */
#define SEED (*(u32 *)0x800c80bc)
s32 rand(void) { SEED = SEED * 0x41c64e6d + 12345; return SEED >> 16 & 0x7fff; }
void srand(s32 seed) { SEED = seed; }
s32 abs(s32 v) { return v < 0 ? -v : v; }

void *memcpy(void *to, void *from, s32 size) {
    volatile u8 *a = to;
    u8 *b = from;
    while (size-- > 0) {
        *a++ = *b++;
    }
    return to;
}

void *bzero(void *to, s32 size) {
    volatile u8 *a = to;
    while (size-- > 0) {
        *a++ = 0;
    }
    return to;
}

s32 strcmp(char *a, char *b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return (u8)*a - (u8)*b;
}

/* Nothing interrupts the program here: a picture's end is reported from VSync. */
void interrupts_off(void) {
}

void interrupts_on(void) {
}
