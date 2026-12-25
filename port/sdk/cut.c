#include "types.h"
#include "globals.h"
#include "creature.h"
#include "item.h"
#include "rooms.h"
#include "story.h"
#include "bag.h"
#include "../host/settings.h"
/* Five items that the PlayStation version has no numbers for. On the Saturn they are complete, but nothing ever gives them (docs/saturn.md of baroque-decomp; saturn/src/cut_items.c
 * is what they do there). Their names are still in this version's texts. Here they stand behind the last item of their kind, so every other number stays as it is.
 *
 * With the setting they can be found like any other item. What is in the bag or in a saved game works without it too. They do not count among the 242 items of the gallery and of
 * the conversations. */

enum { SPIRIT_WINGS = 0x40e, CHAOS_TORTURER = 0xa19, STAIRS_BONE = 0xc18, TREASURE_BONE = 0xc19, PROBE_PARASITE = 0xd18, CUTS = 5, FIRST_BIT = 242 };
#define KNOWN ((u8 *)0x8010c7a8)                /* one bit for each item; these five have the last ones of the byte that the others end in */

extern s32 n_game_item_info(u16 id), n_game_item_known_bit(u16 id), n_game_item_pick_kind(u16 kind), n_game_items_known_count(void), n_game_kind_know(u16 kind);
extern void n_game_bone_use(void), n_game_parasite_step(void), n_game_player_wing_power(ItemPower *out);
extern void n_bone_strike(Actor *item, Actor *user), n_torturer_strike(Actor *item, Actor *user), n_parasite_strike(Actor *item, Actor *user);
extern u16 item_level(void);
extern u8 item_is_known(u16 id);
extern void bone_restore_a_little(u16 which), go_to_the_light(Actor *item, Actor *user), item_hit(Actor *item, Actor *user);
extern s32 actor_send_to_room(Actor *actor, u16 room), actor_put_in_room(Actor *actor, u16 room), map_room_at(Actor *actor), room_is_allowed(Actor *actor, u16 how, Room *room);
extern void *effect_add(void *owner, void *update);
extern Actor *item_put_down(void *update, u16 place);
extern void bone_use_chosen(Actor *item);
extern __declspec(data) u8 g_number_text[];
extern u8 big_cloud[], g_say_no_effect[], g_say_moved[];

/* What the Saturn has in its tables; only how often they are found is ours, since it says never. Chances: to be known at once, by how deep it is. */
static u16 texts[CUTS][2] = {{0xeae, 0xeb8}, {0x202e, 0x2038}, {0x2850, 0x2856}, {0x28a0, 0x28a6}, {0x2d3c, 0x2d42}};
static u16 chances[CUTS][8] = {
    {0, 0, 0, 0, 256, 254, 254, 254}, {0, 0, 0, 0, 256, 250, 250, 250}, {0, 0, 0, 0, 256, 50, 50, 50}, {0, 0, 0, 0, 256, 150, 50, 50}, {0, 0, 0, 0, 256, 200, 200, 200},
};
static ItemBonus stairs[] = {{4, 3}, {3, 5}, {2, 8}}, treasure[] = {{4, 1}, {3, 3}, {2, 12}};       /* how many */
static u16 wing[6], probe[6] = {0x1040, 0, 0, 0x18};       /* boxes; and the parasites 0xd14 and 0xd15 */
static ItemInfo infos[CUTS] = {
    {texts[0], chances[0], 95, 0, wing}, {texts[1], chances[1], 40, 0, 0}, {texts[2], chances[2], 0, stairs, 0}, {texts[3], chances[3], 0, treasure, 0}, {texts[4], chances[4], 81, 0, probe},
};
static const u16 ids[CUTS] = {SPIRIT_WINGS, CHAOS_TORTURER, STAIRS_BONE, TREASURE_BONE, PROBE_PARASITE};
static const u8 found[CUTS][4] = {{0, 16, 20, 20}, {12, 16, 16, 16}, {24, 22, 20, 14}, {16, 18, 18, 16}, {14, 20, 18, 16}};      /* of 256 of their kind: like its other ones */

static s32 cut_number(u16 id) {
    s32 n;
    for (n = 0; n < CUTS; n++) {
        if (ids[n] == id) {
            return n;
        }
    }
    return -1;
}

ItemInfo *cut_item_info(u16 id) {
    s32 n = cut_number(id);
    return n < 0 ? (ItemInfo *)n_game_item_info(id) : &infos[n];
}

u16 cut_item_known_bit(u16 id) {
    s32 n = cut_number(id);
    return n < 0 ? n_game_item_known_bit(id) : (FIRST_BIT + n) >> 3 << 8 | 1 << (FIRST_BIT + n & 7);
}

u16 cut_items_known_count(void) {
    s32 n, count = n_game_items_known_count();
    for (n = 0; n < CUTS; n++) {
        count -= item_is_known(ids[n]) != 0;
    }
    return count;
}

u16 cut_kind_know(u16 kind) {
    s32 n, count = n_game_kind_know(kind);
    for (n = 0; n < CUTS && settings.cut_items; n++) {
        if ((ids[n] & 0xff00) == kind && !item_is_known(ids[n])) {
            item_know(ids[n]);
            count++;
        }
    }
    return count;
}

u16 cut_item_pick_kind(u16 kind) {
    s32 n, luck;
    if (settings.cut_items && (kind == WING || kind == TORTURER || kind == BONE || kind == PARASITE)) {
        luck = random_range(0, 255);
        for (n = 0; n < CUTS; n++) {
            if ((ids[n] & 0xff00) == kind) {
                luck -= found[n][item_level() & 3];
                if (luck < 0) {
                    return ids[n];
                }
            }
        }
    }
    return n_game_item_pick_kind(kind);
}

/* ---- what they do ---- */

static void useless(Actor *item, Actor *user) {
    if (user == &g_player) {
        sound_play(0x10f, 0, 0);
    } else {
        sound_play(0x130, 0, 0);
    }
    message_show(g_say_no_effect, 0, 0);
    actor_remove(item);
}

/* To the first item that lies in a room one may go to; if there is none, to the way down. */
static void treasure_hit(Actor *item, Actor *user) {
    Actor *other;
    ActorInfo *info;
    s32 room = g_region & 0xff00;
    if (room == 0 || room == 0x300) {
        useless(item, user);
        return;
    }
    for (other = &g_actors[1]; other < &g_actors[65]; other++) {
        info = actor_info(other);
        if (other == item || !other->model || info->id || !info->item.id) {
            continue;
        }
        room = map_room_at(other);
        if (map_room_at(user) == room) {
            useless(item, user);
            return;
        }
        if (room != 0xff && room_is_allowed(other, 0xff, room_get(room)) && actor_put_in_room(user, room)) {
            sound_play(0xaaa6, 0, 0);
            message_show(g_say_moved, 0, 0);
            actor_remove(item);
            return;
        }
    }
    go_to_the_light(item, user);
}

void cut_bone_strike(Actor *item, Actor *user) {
    u16 id = actor_info(item)->item.id;
    if (id != STAIRS_BONE && id != TREASURE_BONE) {
        n_bone_strike(item, user);
        return;
    }
    if (user == &g_player) {
        bone_restore_a_little(3);
    }
    if (id == STAIRS_BONE) {
        go_to_the_light(item, user);
    } else {
        treasure_hit(item, user);
    }
}

/* Everybody but its user is somewhere else afterwards. (This version has the creatures of the lower floors as numbers of their own; 27 is no ordinary one.) */
void cut_torturer_strike(Actor *item, Actor *user) {
    Actor *actor;
    u16 room;
    if (actor_info(item)->item.id != CHAOS_TORTURER) {
        n_torturer_strike(item, user);
        return;
    }
    sound_play(0xaa1c, 0, 0);
    for (actor = g_actors; actor < &g_actors[15]; actor++) {
        if (actor->model && actor != user && !(actor->flags & 0x1000) && actor_kind(actor) < 50 && actor_kind(actor) != 27) {
            room = room_inside(actor);
            if (actor != &g_player) {
                effect_add(actor, big_cloud);
            }
            actor_send_to_room(actor, room);
            if (actor == &g_player) {
                effect_add(actor, big_cloud);
            }
        }
    }
    actor_remove(item);
}

void cut_parasite_strike(Actor *item, Actor *user) {
    if (actor_info(item)->item.id != PROBE_PARASITE) {
        n_parasite_strike(item, user);
        return;
    }
    item_hit(item, user);
    actor_remove(item);
}

/* Two more of everything, and four with the sword and the coat of the three elements. */
void cut_player_wing_power(ItemPower *out) {
    s32 more = g_weapon == 29 && g_coat == 19 ? 4 : 2;
    n_game_player_wing_power(out);
    if (g_wing == (SPIRIT_WINGS & 0xff)) {
        out->hp += more;
        out->vt += more;
        out->attack += more;
        out->defence += more;
        out->critical_more += more;
    }
}

/* A bone that moves one somewhere has to lie in the world for a moment, as the others of the kind do. */
void cut_bone_use(void) {
    Item *item = bag_item(g_bag_place);
    Actor *actor;
    if (item->id != STAIRS_BONE && item->id != TREASURE_BONE) {
        n_game_bone_use();
        return;
    }
    g_use_changed = item->flags & 0x8000 ? 1 : 0;
    actor = item_put_down(bone_use_chosen, g_bag_place);
    if (actor) {
        actor->x = g_player.x;
        actor->y = 0;
        actor->z = g_player.z;
        actor->angle = g_shake_angle;
        g_use_step = 1;
    } else {
        g_use_step = 2;
        g_use_changed = 1;
    }
}

/* On a box it says what is in it, and whether it is trapped. The game still has that step (parasite_look_into), but nothing led to it any more. As it was it took every box's number for
 * an item; in some it is how much health they give, or how many things come out, or there is none until they are opened. */
void cut_parasite_look_into(void) {
    Item *box = bag_item(g_list_place);
    u16 x, id = box->bonus >= 0x100 ? box->bonus : 0;
    switch (box->id & 0xff) {
    case 6:                                     /* the thing that one had last */
        id = g_bag[20].id;
        break;
    case 21:                                    /* what it has eaten */
        id = box->bonus ? box->kept_id : 0;
        break;
    case 25:                                    /* it goes by how much has been killed */
        id = box->kills < 6 ? 0x90a : box->kills < 11 ? 0x601 : box->kills < 21 ? 0x602 : box->kills < 31 ? 0x603 : 0x906;
        break;
    }
    screen_clear(1, 12, 23, 26);
    text_set_font(62);
    item_name_draw(box, 4, 14, 0x1000);
    if (id || box->id == 0x702) {
        x = text_draw(TEXT(0x47c), 3, 18, 0, 0);
        if (id) {
            text_draw(item_text(id), x, 18, 0, 0);
        } else {
            x = text_draw(TEXT(4), x, 18, 0, 0);
            text_set_number(box->bonus);
            text_draw(g_number_text, x + 1, 18, 0, 0);
        }
    } else {
        text_draw(TEXT(0x458), 3, 18, 0, 0);    /* no reaction */
    }
    if (box->id == 0x713 || box->id == 0x714) {
        text_draw(TEXT(box->id == 0x713 ? 0x4ba : 0x4d2), 3, 20, 0, 0);
    } else if (box->trapped) {
        text_draw(TEXT(0x492), 3, 20, 0, 0);
    }
    text_flush();
    sound_play(0xaa0e, 0, 0);
}

void cut_parasite_step(void) {
    n_game_parasite_step();
    if (g_chosen_other && bag_item(g_bag_place)->id == PROBE_PARASITE && (bag_item(g_list_place)->id & 0xff00) == BOX) {
        g_effect_step = 6;
    }
}
