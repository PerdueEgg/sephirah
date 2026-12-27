#include "types.h"
#include "globals.h"
#include "../host/host.h"
/* Where the game runs out of room: counted, and written to sephirah.log at the end and (test runs only) when it happens. Nothing is changed here. */
extern u16 g_region;
extern Actor *n_actor_add(void *update, s32 first, u16 extra);
extern BigEffect *n_big_effect_add(Actor *owner, void *update);
extern SmallEffect *n_small_effect_add(void *update);
extern void *n_carried_add(Actor *owner, void *part, void *update);
extern void *n_clut_fade_find_free(void);

enum { ENEMIES, ITEMS, OTHER_ACTORS, BIG_EFFECTS, SMALL_EFFECTS, CARRIED, FADES, NOTES_CUT, NOTES_LOST, PIECES, KINDS };
static const char *const names[KINDS] = {"no room for a creature", "no room for an item: the farthest one goes", "no room for an actor", "no room for an effect", "no room for a small effect",
    "no room for a carried thing", "no room for a color fade", "a note cut off for another", "a note not played", "no room for a piece of sounds"};
static u32 counts[KINDS], shown[KINDS];

void limits_note(s32 kind) {
    counts[kind]++;
    if (options.frames && shown[kind] != (u32)g_region + 1) {       /* once a floor */
        shown[kind] = g_region + 1;
        host_log("%u: limit: %s (region %x)", video_blanks(), names[kind], g_region);
    }
}

void limits_report(void) {
    s32 n;
    for (n = 0; n < KINDS; n++) {
        if (counts[n]) {
            host_log("limits: %s, %u times", names[n], counts[n]);
        }
    }
}

static s32 actors_used(s32 from, s32 to) {
    s32 n, k = 0;
    for (n = from; n < to; n++) {
        k += g_actors[n].update != 0;
    }
    return k;
}

Actor *limits_actor_add(void *update, s32 first, u16 extra) {
    s32 full = first == 15 && actors_used(15, 65) == 50;
    Actor *actor = n_actor_add(update, first, extra);
    if (full) {
        limits_note(ITEMS);
    } else if (!actor && first != 1) {          /* (creatures: a floor is meant to hold 14 at most) */
        limits_note(OTHER_ACTORS);
    } else if (!actor) {
        limits_note(ENEMIES);
    }
    return actor;
}

BigEffect *limits_big_effect_add(Actor *owner, void *update) {
    BigEffect *effect = n_big_effect_add(owner, update);
    if (!effect) {
        limits_note(BIG_EFFECTS);
    }
    return effect;
}

SmallEffect *limits_small_effect_add(void *update) {
    SmallEffect *effect = n_small_effect_add(update);
    if (!effect) {
        limits_note(SMALL_EFFECTS);
    }
    return effect;
}

void *limits_carried_add(Actor *owner, void *part, void *update) {
    void *carried = n_carried_add(owner, part, update);
    if (!carried) {
        limits_note(CARRIED);
    }
    return carried;
}

void *limits_clut_fade_find_free(void) {
    void *fade = n_clut_fade_find_free();
    if (!fade) {
        limits_note(FADES);
    }
    return fade;
}
