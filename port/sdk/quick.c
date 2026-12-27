#include "types.h"
#include "globals.h"
#include "creature.h"
#include "item.h"
#include "bag.h"
#include "../host/controls.h"
#include "../host/settings.h"
#include "../host/slot.h"
/* Throwing without opening the bag, as in the remake (F1, Controls, Quick Throw; only with the modern controls, which have buttons to spare). The slot is a place of the bag: the one where
 * the bag's list was left, and the list begins there again. What is thrown flies as if it had been thrown from the bag (item_let_go in src/game/bag_menu.c); what is worn cannot be thrown
 * from here, and is passed over when choosing, so that nobody loses a sword by a wrong button. */

extern void n_game_bag_script_start(void), n_game_bag_screen_close(void);
extern void language_item_say(Item *item, char *to, s32 size);
extern Actor *item_put_down(void *update, u16 place);
extern void item_fly_start(Actor *item, Actor *unused);
extern void items_remove(Item *items, s32 count, u16 *place);
extern __declspec(data) s32 g_game_flags;
extern u8 *g_text;
extern u16 g_text_wait;
#define PLACES 20
#define WORN 1
#define PAUSE_AFTER 8                           /* frames until the next throw or strike */
static s32 slot;

static s32 is_on(void) { return settings.modern && settings.quick_throw; }
static u16 place_of(s32 n) { return n < 10 ? n : n - 10 | 0xa00; }

/* What was at the end is gone: the last one there is. */
static void keep_in_bag(void) {
    while (slot > 0 && !g_bag[slot].id) {
        slot--;
    }
}

void quick_bag_open(void) {
    n_game_bag_script_start();
    if (is_on()) {
        keep_in_bag();
        g_bag_place = place_of(slot);
    }
}

void quick_bag_close(void) {
    s32 at = (g_bag_place & 0xff) + (g_bag_place >> 8);
    n_game_bag_screen_close();
    if ((g_bag_place & 0xff) < 10 && at < PLACES) {      /* (10 = what lies on the floor) */
        slot = at;
    }
}

static s32 choose(s32 by) {
    s32 way = by < 0 ? -1 : 1, was = slot, n, left;
    for (left = abs(by) % PLACES; left; left--) {
        for (n = 0; n < PLACES; n++) {
            slot = (slot + way + PLACES) % PLACES;
            if (g_bag[slot].id && !(g_bag[slot].flags & WORN)) {
                break;
            }
        }
        if (n == PLACES) {                      /* there is nothing to throw */
            slot = was;
        }
    }
    return slot != was;
}

static void throw_it(Actor *player) {
    Item *item = &g_bag[slot];
    u16 place = place_of(slot);
    Actor *actor = item->id && !(item->flags & WORN) ? item_put_down(item_fly_start, place) : 0;
    if (!actor) {
        sound_play(0xaa06, 0, 0);
        return;
    }
    actor->wait = 1;
    actor->push = 0;                            /* thrown, not put down */
    if ((item->id & 0xff00) == BONE) {          /* one of them */
        actor_info(actor)->item.bonus = 1;
        item->bonus--;
    }
    if ((item->id & 0xff00) != BONE || !item->bonus) {
        items_remove(g_bag, PLACES, &place);
        keep_in_bag();
        if (g_bag[slot].flags & WORN) {         /* rather one that can be thrown too */
            choose(1);
        }
    }
    player->wait = PAUSE_AFTER;
}

/* Every frame in which the player walks around. */
void quick_update(Actor *player) {
    char name[128];
    s32 by = controls_items();
    if (!is_on() || player->flags & 0x1000 || g_task || g_script) {
        controls_throw(1);
        return;
    }
    keep_in_bag();
    if (by) {
        if (choose(by)) {
            sound_play(0xaa09, 0, 0);
        }
    }
    /* like a strike: not during one, right after one, or while somebody speaks */
    if (controls_throw(!(g_game_flags & 0x12) && !player->wait)) {
        throw_it(player);
    }
    if (g_bag[slot].id && !g_text && !g_text_wait) {
        language_item_say(&g_bag[slot], name, sizeof name);
        slot_show(name, g_bag[slot].flags & WORN);
    }
}
