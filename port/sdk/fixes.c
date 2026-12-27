#include "types.h"
#include "globals.h"
#include "creature.h"
#include "effect.h"
#include "../host/settings.h"
#include "../host/host.h"
/* Slips of the original game that show in play, mended (F1, Gameplay, Bug Fixes; the decompilation's docs/floor-files.md and docs/saturn.md have the list).
 * `before` = the game's function of the floor that is loaded (port/host/patch.c). Slips that never show are left alone: the talk counts cleared at the wrong
 * address, quad_draw's corners with colors, map_fill's tile added twice, fade_clear_layers, the score list's tie on the floor. */

void (*before_temperance_hit)(Actor *self, s32 effects), (*before_temperance_b_hit)(Actor *self, s32 effects);
void (*before_fool_flames)(Actor *self), (*before_angelicus6_07)(void);
void *place_fool_flame_away;                    /* where the floor that was loaded last has it */

/* ---- Temperance: the fourth strike of a row confuses ----
 * It hands over the bit of Actor.flags where the 16 bits of an attack are taken, so nothing was left of it (on the Saturn too). */
void restored_temperance_hit(Actor *self, s32 effects) { before_temperance_hit(self, settings.fixes && effects == CONFUSED ? CAUSES(CONFUSED) : effects); }
void restored_temperance_b_hit(Actor *self, s32 effects) { before_temperance_b_hit(self, settings.fixes && effects == CONFUSED ? CAUSES(CONFUSED) : effects); }

/* ---- the Fool: its flames fly apart when it dies ----
 * Each flame is to become three pieces, as when a single one goes out. The loop for it never counts down, so the first flame took every free place for effects and
 * nothing else could be shown until they were gone; and the Fool's place is added twice, so the pieces were somewhere else and the flames just vanished. */
CREATURE(Fool, s32 far_out; s32 spin; u8 flames_before; u8 unused_61; u16 pad62; u16 head_width; u16 head_height; Actor *body;)
EFFECT(FoolEffect, u32 flame; s32 pull; s32 life; s32 pad68; s32 way; s32 unused_70;)
#define FLAMES(body) (((u8 *)(body))[0x5e])

void restored_fool_flames(Actor *self) {
    Fool *my = (Fool *)self;
    Actor *body = my->body;
    Vec3 at;
    s32 way, n, k;
    if (!settings.fixes || !self->model || !((body->flags | self->flags) & 0x1000) || !place_fool_flame_away) {
        before_fool_flames(self);
        return;
    }
    self->x = body->x;
    self->z = body->z;
    self->y = body->y + actor_middle(body) + 0x10000;
    way = self->angle;
    for (n = 0; n < FLAMES(body); n++) {
        vector_turn(&at, 0, 0, my->far_out, 0, 0, (s16)way);
        for (k = 0; k < 3; k++) {
            BigEffect *new = big_effect_add(self, place_fool_flame_away);
            if (!new) {
                break;
            }
            ((FoolEffect *)new)->flame = self->own6c & 0xffff;
            new->x += at.x;
            new->z += at.z;
            new->y = self->y;
        }
        way += 0x400;
    }
    actor_remove(self);
}

/* ---- Doctor Angelicus' ride, the way back: the camera draws back while it gets dark ----
 * angelicus6_05 has (step << 12) - far for the same movement, angelicus6_07 (step - far) << 12: the eye was thousands of units away for those pictures. */
extern void n_game_camera_set_eye(s32 x, s32 y, s32 z);
#define EYE_FAR 0x130d7
static s32 g_way_back;

void restored_angelicus6_07(void) {
    g_way_back = settings.fixes;
    before_angelicus6_07();
    g_way_back = 0;
}

void fixes_camera_set_eye(s32 x, s32 y, s32 z) {
    if (g_way_back && z < -(EYE_FAR << 4)) {
        z = (((z >> 12) + EYE_FAR) << 12) - EYE_FAR;
    }
    n_game_camera_set_eye(x, y, z);
}

/* ---- the light of the PlayStation: no step at 560 ----
 * How much of the light is gone is two pieces of parabolas: up to the middle (560: 30 %), and from there to the end (900: all). The second one was begun at the
 * camera instead of at the middle, so that the darkness jumped from 30 to 58 % there. The console stopped drawing at 576 and hardly showed it. */
extern __declspec(data) s32 g_light_table[256];
extern s32 g_light_near, g_light_mid, g_light_far, g_light_width;
extern void n_game_light_table_build(void);
static s32 g_table_mended;

static void light_table(void) {
    s32 first = g_light_mid * g_light_mid >> 4, n;
    g_table_mended = settings.fixes;
    if (first <= 0 || g_light_width <= 0) {
        return;
    }
    first = (g_light_near << 12) / first;
    for (n = 0; n < 256; n++) {
        s32 light;
        if (n <= g_light_mid) {
            light = first * (n * n >> 4) >> 12;
        } else if (settings.fixes && g_light_width > g_light_mid) {
            long long far = n - g_light_mid, all = g_light_width - g_light_mid;
            light = g_light_near + (s32)(g_light_far * far * far / (all * all));
        } else {
            light = g_light_near + (((g_light_far << 12) / (g_light_width * g_light_width >> 4)) * (n * n >> 4) >> 12);
        }
        g_light_table[n] = light > 0x1000 ? 0x1000 : light;
    }
}

void fixes_light_table_build(void) {
    n_game_light_table_build();                 /* (takes the near part from g_light_far) */
    if (settings.fixes) {
        light_table();
    }
}

/* On a floor, every picture: the switch counts at once. */
void fixes_follow(void) {
    if (g_table_mended != settings.fixes) {
        light_table();
    }
}
