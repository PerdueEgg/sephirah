#include "types.h"
#include "globals.h"
#include "creature.h"
#include "item.h"
#include "rooms.h"
#include "story.h"
#include "saves.h"
#include "bag.h"
#include "../host/host.h"
#include "../host/settings.h"
#include "../host/warp.h"
/* Cheats, for trying things out (F1, Cheats). They are asked for like the warps, and warp_tick (port/sdk/warp.c) hands them on.
 *
 * Things: the bag has 20 places and there are 250 things, so they are laid on the floor around the player, as many at a time as the game can have there (50, with those of the floor).
 * The next time what is left of them goes, and the rest of the kind comes.
 *
 * The lists in the title menu: with settings.unlocked everything in them counts as seen. Only the answer changes, not what is kept: without it the lists are as they were. */

extern s32 square_is_free(Actor *actor, u16 square, void *map), map_room_at(Actor *actor);
extern void actor_put_on_square(Actor *actor, u16 square), item_make(void *place, u16 id), experience_add(s32 amount);
extern __declspec(data) s32 g_map_objects[];
extern __declspec(data) u16 g_kind_counts[14];
extern void item_lie(Actor *actor);
extern u16 n_movie_bits_get(u8 *bits, u16 which), n_movie_bits_get_from_top(u8 *bits, u16 which), n_movie_half_get_bit(u16 *half, u16 bit);
extern void n_movie_film_show(u16 number);

#define MOST 50
static struct { Actor *actor; u16 id; s32 serial; } given[MOST];
static s32 next, last_kind = -1;

/* All things one after the other, or those of one kind; 0 = no more. The cut ones stand behind the last of their kind. */
static u16 thing_number(s32 kind, s32 n) {
    static const u8 cut[14] = {[3] = 2, [6] = 1, [9] = 2, [11] = 2, [12] = 1};
    s32 k;
    for (k = 0; k < 14; k++) {
        s32 count = g_kind_counts[k] + (settings.cut_items ? cut[k] : 0);
        if (kind && kind != k + 1) {
            continue;
        }
        if (n < count) {
            return (k + 1) << 8 | n + 1;
        }
        n -= count;
    }
    return 0;
}

static void things_give(s32 kind) {
    static u16 squares[64 * 64];
    s32 n, count = 0, room, pass, far, free = 0, had = 0, from;
    Actor probe, *a;
    if (kind != last_kind) {
        next = 0;
        last_kind = kind;
    }
    for (n = 0; n < MOST; n++) {                /* what is still there from the last time */
        a = given[n].actor;
        if (a && a->update && a->serial == given[n].serial && actor_info(a)->item.id == given[n].id) {
            actor_remove(a);
        }
        given[n].actor = 0;
    }
    for (a = &g_actors[15]; a < &g_actors[65]; a++) {
        free += a->update == 0;
    }
    free -= 4;                                  /* for what creatures leave and what is thrown */
    probe = g_player;
    room = map_room_at(&g_player);
    for (pass = 0; pass < 2; pass++) {          /* first in this room */
        for (far = 1; far < 10; far++) {
            s32 x, z, column = (g_player.x >> 19) + 32, row = 31 - (g_player.z >> 19);
            for (z = row - far; z <= row + far; z++) {
                for (x = column - far; x <= column + far; x++) {
                    if ((abs(x - column) != far && abs(z - row) != far) || x < 0 || x > 63 || z < 0 || z > 63) {
                        continue;
                    }
                    actor_put_on_square(&probe, (z << 6) + x);
                    if ((map_room_at(&probe) == room) == !pass && square_is_free(&probe, (z << 6) + x, g_map_objects)) {
                        squares[count++] = (z << 6) + x;
                    }
                }
            }
        }
    }
    if (!count || free <= 0) {
        host_log("no room for things: %d squares, %d places", count, free);
        return;
    }
    from = next;
    for (n = 0; n < free && n < MOST; n++) {        /* four to a square, or as many as it takes */
        u16 id = thing_number(kind, next);
        s32 at = n / 4 % count;
        if (!id) {
            next = 0;
            break;
        }
        a = actor_add(item_lie, 15, 0);
        if (!a) {
            break;
        }
        item_make(a, id);
        actor_info(a)->item.flags |= 0x8000;    /* known */
        item_lie(a);
        actor_put_on_square(a, squares[at]);
        a->x += n & 1 ? 0x1c000 : -0x1c000;
        a->z += n & 2 ? 0x1c000 : -0x1c000;
        a->y = 0;
        given[n].actor = a;
        given[n].id = id;
        given[n].serial = a->serial;
        had++;
        next++;
    }
    if (next && !thing_number(kind, next)) {
        next = 0;
    }
    host_log("things of kind %d: %d from number %d, %d squares", kind, had, from, count);
}

/* 1 = it was a cheat */
s32 cheat_do(s32 what, s32 how) {
    s32 n;
    switch (what) {
    case CHEAT_THINGS:
        things_give(how);
        return 1;
    case CHEAT_WELL:
        player_values_update();
        g_hp = g_hp_max;
        g_vt = g_vt_max;
        return 1;
    case CHEAT_LEVEL:
        for (n = 0; n < 10 && g_level < 99; n++) {
            experience_add(g_next_level - g_experience);
        }
        g_hp = g_hp_max;
        return 1;
    }
    return 0;
}

/* ---- the lists in the title menu ---- */

u8 cheat_bits_get(u8 *bits, u16 which) { return settings.unlocked ? 1 : n_movie_bits_get(bits, which); }
u8 cheat_bits_get_from_top(u8 *bits, u16 which) { return settings.unlocked ? 1 : n_movie_bits_get_from_top(bits, which); }
u8 cheat_half_get_bit(u16 *half, u16 bit) { return settings.unlocked ? 1 : n_movie_half_get_bit(half, bit); }

/* A film that is only there by the cheat does not count as seen. */
void cheat_film_show(u16 number) {
    u16 before = SCORES->marks[0];
    n_movie_film_show(number);
    if (settings.unlocked && number & 0x8000) {
        SCORES->marks[0] = before;
    }
}
