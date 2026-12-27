#include "types.h"
#include "globals.h"
#include "../host/host.h"
#include "../host/controls.h"
/* The controller's motors. The PS1 game has one use for them, 10 frames of the big one at 0x70 whenever the player is hit; here they run as in the PS2 version, which tells
 * four things apart (its times are in 1/30 s): a hit, being pushed back, harm that does not make the player flinch (there a floor, here poison), and death. */
extern void push_fading(Actor *actor), push_measured(Actor *actor), push_to_wall(Actor *actor);
extern void n_player_die(Actor *player);
#define FRAMES(n) ((n) * 2)                     /* 1/30 s in blanks */
#define PUSH_AT_LEAST FRAMES(6)                 /* here a push is often over in 1/10 s, too short to be felt */
#define PUSH_AT_MOST 120                        /* blanks */

static s32 g_big, g_small, g_left, g_is_push;

static void start(s32 big, s32 small, s32 blanks, s32 is_push) {
    g_big = big;
    g_small = small;
    g_left = blanks;
    g_is_push = is_push;
}

static s32 is_pushed(void) {
    void *does = (void *)g_actors[0].update;
    return does == (void *)push_fading || does == (void *)push_measured || does == (void *)push_to_wall;
}

/* The game calls this at the end of each hit, when it is known what comes of it. */
s32 rumble_hit(u8 strength, s16 frames) {
    if (is_pushed()) {
        start(128, 1, PUSH_AT_MOST, 1);
    } else if (!(g_actors[0].flags & 0x1000)) {
        start(180, 0, FRAMES(6), 0);
    }
    return 1;
}

s32 rumble_ready(void) { return 1; }

void rumble_die(Actor *player) {
    n_player_die(player);
    start(160, 0, FRAMES(8), 0);
}

void rumble_poison(void) {
    if (g_left == 0) {
        start(0, 1, FRAMES(5), 0);
    }
}

void rumble_stop(void) { g_left = 0; }

/* Every blank. */
void rumble_blank(void) {
    if (g_left && g_is_push && g_left <= PUSH_AT_MOST - PUSH_AT_LEAST && !is_pushed()) {
        g_left = 0;
    }
    controls_rumble(g_left ? g_big : 0, g_left && g_small);
    if (g_left) {
        g_left--;
    }
}
