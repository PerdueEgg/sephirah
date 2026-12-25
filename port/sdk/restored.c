#include "types.h"
#include "globals.h"
#include "creature.h"
#include "effect.h"
#include "../host/settings.h"
#include "../host/host.h"
/* What got lost when the game came from the Saturn to the PlayStation (docs/saturn.md in the decompilation), each with a setting of its own.
 *
 * Movements: some angles were converted by the wrong amount, so that every step is a whole turn. The game's own functions still run; what they add to an angle is
 * a whole turn and does not show, and here the right amount is added. `before` = the game's function of the floor that is loaded (port/host/patch.c). */

typedef void (*Move)(void *self);
Move before_hanged_man_swing, before_hanged_man_go, before_hanged_man_ground_strike, before_bf13_square_tremble, before_bf13_square_spin, before_bf13_square_sway,
    before_reaper_blade_thrown, before_absolute_god_feather, before_tower_choose;

/* ---- the Hanged Man (Hungones) ---- */

CREATURE(Hanged, s32 swing; u8 pause; u8 swings_left; u8 strike_wait; u8 pad5f; s32 pull;)
#define hanged ((Hanged *)self)
static s32 exact[128];                          /* the angle of each actor with 8 more places */

static s32 angle_kept(Actor *self, s16 now) {
    s32 *e = &exact[(self - g_actors) & 127];
    if (*e >> 8 != now) {
        *e = now << 8;
    }
    return *e;
}

void restored_hanged_man_swing(Actor *self) {
    s32 moves = hanged->pause == 0, was = self->turn.x, e;
    if (!settings.lost_moves || !moves) {
        before_hanged_man_swing(self);
        return;
    }
    e = angle_kept(self, was);
    before_hanged_man_swing(self);
    if (hanged->swings_left) {                  /* else it is over, and hangs straight */
        exact[(self - g_actors) & 127] = e += hanged->swing;
        self->turn.x = e >> 8;
    }
}

void restored_hanged_man_go(Actor *self) {
    s32 state = actor_info(self)->state, e;
    if (!settings.lost_moves) {
        before_hanged_man_go(self);
        return;
    }
    e = angle_kept(self, self->turn.z);
    before_hanged_man_go(self);
    if (actor_info(self)->state == state) {
        exact[(self - g_actors) & 127] = e += hanged->swing;
        self->turn.z = e >> 8;
    }
}

void restored_hanged_man_ground_strike(Actor *self) {
    s32 strikes = ((u8 *)self)[0x58] == 1;
    before_hanged_man_ground_strike(self);
    if (settings.lost_moves && strikes) {
        self->turn.x = 0x100;                   /* bends forward */
    }
}

/* ---- the squares of the floor BF13 ---- */

static void square_add(Actor *self, s32 x, s32 y, s32 z) {
    self->turn.x += x;
    self->turn.y += y;
    self->turn.z += z;
}

/* The game's function adds its whole turns and draws. So the right amount goes in first, and what it will add out of it. */
void restored_square_tremble(Actor *self) {
    static const s32 steps[3][2] = {{8, 0x800}, {-0x10, -0x1000}, {0x10, 0x1000}};
    u8 step = ((u8 *)self)[0x1c];
    if (settings.lost_moves && step < 3) {
        s32 by = steps[step][0] - steps[step][1];
        square_add(self, by, by, by);
    }
    before_bf13_square_tremble(self);
}

void restored_square_spin(Actor *self) {
    if (settings.lost_moves) {
        square_add(self, 0, 0, 0xa0 + 0x6000);
    }
    before_bf13_square_spin(self);
}

void restored_square_sway(Actor *self) {
    static const s32 steps[5] = {0, 0x10, -0x10, -0x10, 0x10};
    u8 step = ((u8 *)self)[0x1c];
    if (settings.lost_moves && step < 5) {
        square_add(self, 0, steps[step] - steps[step] * 0x100, 0);
    }
    before_bf13_square_sway(self);
}

/* ---- Death's blade, the Absolute God's feathers ---- */

void restored_reaper_blade_thrown(void *effect) {
    Effect *self = effect;
    s32 begins = !(self->state & STARTED);
    before_reaper_blade_thrown(self);
    if (settings.lost_moves && begins) {        /* from its second picture on */
        self->turn.z = 0xe40;
    }
}

void restored_absolute_god_feather(void *effect) {
    Effect *self = effect;
    s32 going = self->state & STARTED, adds;
    if (settings.lost_moves && going) {         /* before it draws */
        adds = (self->speed.x << 2) + (self->speed.x < 0 ? -0xa000 : 0xa000);
        self->turn.z += (adds >> 8) - (s16)adds;
    }
    before_absolute_god_feather(self);
    if (settings.lost_moves && !going && self->state & STARTED) {
        adds = (self->speed.x << 2) + (self->speed.x < 0 ? -0xa000 : 0xa000);
        self->turn.z += (adds >> 8) - (s16)adds;
    }
}

/* ---- sounds ---- */

/* The Tower rumbles as long as it shakes. */
void restored_tower_choose(Actor *self) {
    static u8 wait[128];
    u8 *w = &wait[(self - g_actors) & 127];
    s32 state = actor_info(self)->state;
    before_tower_choose(self);
    if (!settings.lost_sounds || actor_info(self)->state != state) {
        *w = 0;
    } else if (*w == 0) {
        *w = 15;
        sound_play(0xaa7c, 0, (s32)self);
        if (options.warp) {
            host_log("%d: rumble", video_blanks());
        }
    } else {
        --*w;
    }
}

/* Six of the pairs of sounds that rooms can have are set to nothing on the PlayStation. */
extern u8 g_room_sound_pairs[34][2];
extern void n_room_sounds_update(u16 region);
void restored_room_sounds(u16 region) {
    static const u8 lost[6][3] = {{6, 9, 0}, {7, 0, 12}, {8, 13, 14}, {9, 15, 16}, {14, 23, 24}, {15, 25, 26}};     /* which pair, as the Saturn has it */
    s32 i, k;
    for (i = 0; i < 6; i++) {
        for (k = 0; k < 2; k++) {
            g_room_sound_pairs[lost[i][0] - 1][k] = settings.lost_sounds ? lost[i][1 + k] : 0;
        }
    }
    n_room_sounds_update(region);
}
