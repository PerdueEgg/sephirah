#include "types.h"
#include "globals.h"
#include "creature.h"
#include "rooms.h"
#include "story.h"
#include "item.h"
#include "saves.h"
#include "../host/controls.h"
#include "../host/host.h"
#include "../host/settings.h"
#include "../host/warp.h"
/* Warps: the game leaves the floor by its own way (stage_run ends with 0x4000 in g_game_flags, stage_leave changes nothing with 0x20000000), and is told another
 * one when it chooses the next. On the new floor what is to be seen is put near the player, or the floor is made again until it has the room for it.
 *
 * And the music between floors: status_screen, which every floor begins with, stops the disc. The Saturn lets it play (port/sdk/cd.c has the rest). */

typedef struct { u16 region; u8 bottom, kind, rooms[2]; } Spot;     /* bottom: 1 = the bottom of the tower, 2 = ventilators are wanted, 3 = the shaft above the bottom */
static s32 first_life;                           /* tests: a warp may be the first descent */
static const Spot spots[] = {                   /* rooms: which of the floor's rooms, + 1 */
    [WARP_HUNGONES] = {0x10e, 0, 12}, [WARP_SQUARES] = {0x110, 2}, [WARP_DEATH] = {0x10d, 0, 13}, [WARP_TOWER] = {0x10e, 0, 16}, [WARP_GOD] = {0x120, 1},
    [WARP_COFFIN] = {0},
    [WARP_ROOM_1] = {0x10a, 0, 0, {2, 3}}, [WARP_ROOM_2] = {0x10b, 0, 0, {2, 3}}, [WARP_ROOM_3] = {0x10d, 0, 0, {2, 3}}, [WARP_ROOM_4] = {0x10f, 0, 0, {7, 11}},
};
static s32 asked = -1, going, warped, wanted_floor;
static Spot spot;

extern void *progress_choose(void);
extern void below_left(void);
extern FileLoad *g_floor_files[];
#include "rules.h"
extern s32 progress_region(s32 floor), progress_number(void);
extern u16 n_status_screen(void);
extern void below_stage_start(void);
extern s32 n_save_store(GameState *game, s32 how), n_save_load(GameState *game);
extern void n_scores_update(GameState *game);
extern void rules_begin(s32 how), rules_floor(void), rules_log(void);
extern void n_hp_take(u16 amount);
extern __declspec(data) s16 g_hp, g_vt;
extern void below_floor_make(u16 count);
extern void music_keep(s32 on), music_let_go(void);
extern void *patch_at(const char *name);
extern u32 random_range(u32 low, u32 high);
extern Actor *enemy_create(void);
extern void actor_put_on_square(Actor *actor, u16 square);
extern s32 square_is_free(Actor *actor, u16 square, void *map);
extern s32 actor_put_in_room(Actor *actor, u16 room);
extern void item_make(void *place, u16 id);
extern u16 bag_add(Item *item);
extern Item *bag_find(u16 id, s32 a1);
extern Actor *g_way_out_light;

void warp_ask(int what, int floor) {
    asked = what;
    wanted_floor = floor;
}

int warp_floor_now(void) { return (g_region & 0xff00) == 0x100 ? g_region & 0xff : 0; }

/* Beside a square, and looking at it. */
static s32 stand_near(s32 x, s32 z, s32 far) {
    static const s8 ways[4][2] = {{0, 1}, {1, 0}, {0, -1}, {-1, 0}};
    s32 column = (x >> 19) + 32, row = 31 - (z >> 19), n, k;
    s32 old_x = g_player.x, old_z = g_player.z;
    for (k = far; k > 0; k--) {
        for (n = 0; n < 4; n++) {
            s32 c = column + ways[n][0] * k, r = row + ways[n][1] * k;
            if (c < 0 || c > 63 || r < 0 || r > 63) {
                continue;
            }
            actor_put_on_square(g_actors, (r << 6) + c);
            if (square_is_free(g_actors, (r << 6) + c, g_map_objects)) {
                g_player.turn.y = direction_to(g_actors, &(Actor){.x = x, .z = z}) << 4 & 0xfff;
                g_player.angle = g_player.turn.y;
                return 1;
            }
        }
    }
    g_player.x = old_x;
    g_player.z = old_z;
    return 0;
}

extern s32 cheat_do(s32 what, s32 how);
extern u16 g_player_status_time[6];
extern void rumble_poison(void);
static s32 stay;

/* As if the player had seen so many endings. What has been said in the conversations stays. */
static void story_set(s32 ends) {
    static const s32 marks[5] = {0, STORY_END_1, STORY_END_2, STORY_END_3, STORY_END_4};
    s32 n;
    g_progress.flags &= ~(STORY_END_1 | STORY_END_1_DEATH | STORY_END_2 | STORY_END_2_SHOT | STORY_END_3 | STORY_END_3_SHOT | STORY_END_4 | STORY_END_4_SHOT | STORY_END_2_ODD | STORY_DIED);
    for (n = 1; n <= ends; n++) {
        g_progress.flags |= marks[n];
    }
    g_progress.tries = ends && g_progress.tries < ends ? ends : ends ? g_progress.tries : 0;
    first_life = !ends;
}

/* The scenes of the dead brother (floor/bf01.c): 0 = in the first life, 1 = after Eliza and the player have become one, then his 13 visits in two wordings (the second: STORY_END_2_ODD). */
static void brother_set(s32 scene) {
    extern __declspec(data) u16 g_brother_texts_shown, g_brother_talks;
    extern __declspec(data) u8 g_eliza_state, g_mind_reader_told_04, g_clone_1_crystal;
    first_life = !scene;
    g_progress.tries = !scene ? 0 : g_progress.tries ? g_progress.tries : 1;
    g_brother_talks = 0;
    g_eliza_state = scene == 1 ? g_eliza_state | 0x80 : g_eliza_state & ~0x80;
    if (scene >= 2) {                           /* all but this one have been, and its time in the story has come */
        g_brother_texts_shown = 0x1fff & ~(1 << (scene - 2) / 2);
        g_progress.flags |= STORY_END_2;
        g_mind_reader_told_04 |= 1;
        g_clone_1_crystal |= 1;
    }
    g_progress.flags = scene >= 2 && scene & 1 ? g_progress.flags | STORY_END_2_ODD : g_progress.flags & ~STORY_END_2_ODD;
}

/* Once a frame while the game goes on (port/sdk/walk.c). */
void warp_tick(void) {
    static s32 was;
    if (options.warp && was != g_region) {
        was = g_region;
        host_log("%d: region %x", video_blanks(), was);
    }
    if (options.warp && *options.warp && video_blanks() >= atoi((char *)options.warp)) {
        s32 w = atoi(strchr(options.warp, ' ') + 1), f = atoi(strchr(strchr(options.warp, ' ') + 1, ' ') + 1);
        options.warp = strchr(options.warp, ',') ? strchr(options.warp, ',') + 1 : "";
        warp_ask(w, f);
    }
    s32 what = asked;
    if (what < 0 || g_player.flags & 0x1000) {
        return;
    }
    asked = -1;
    if (cheat_do(what, wanted_floor)) {
        return;
    }
    if (what == 99) {                           /* tests: the floor is over / so often tried */
        g_game_flags |= 0x4000;
        stay = wanted_floor;                    /* 1 = and the menu between the floors waits */
        return;
    }
    if (what == 87) {                           /* tests: onto a square with this piece, 999 = any (thousands: which of them; millions: the way to look, in eighths) */
        s32 n, piece = wanted_floor % 1000, left = wanted_floor / 1000 % 1000;
        for (n = 0; n < 4096; n++) {
            if (piece == 999 ? square_is_free(g_actors, n, g_map_objects) && left-- == 0 : (g_map_objects[n] & 0xff) == piece && left-- == 0) {
                actor_put_on_square(g_actors, n);
                g_player.turn.y = g_player.angle = wanted_floor / 1000000 * 0x200 & 0xfff;
                host_log("%d: on square %d %d, %x", video_blanks(), n & 63, n >> 6, g_map_objects[n] & 0xffff);
                break;
            }
        }
        return;
    }
    if (what == 98) {
        g_progress.tries = wanted_floor;
        first_life = !wanted_floor;
        return;
    }
    if (what == 97) {                           /* tests: so often in the dungeon */
        g_progress.visit = wanted_floor;
        return;
    }
    if (what == 89) {                           /* tests: the Collector's chest, with what is in the bag */
        extern void chest_open(void);
        extern __declspec(data) u16 g_chest_size;
        g_chest_size = 10;
        memcpy((Item *)0x8010bf10, g_state.bag, 10 * sizeof(Item));
        memset(g_state.bag, 0, 10 * sizeof(Item));
        chest_open();
        return;
    }
    if (what == 90) {                           /* tests: how far the Worker Angel's story is */
        extern __declspec(data) u8 g_worker_2_stories;
        g_worker_2_stories = wanted_floor, *(u32 *)((u8 *)&g_state + 0x218) |= wanted_floor >> 8;
        return;
    }
    if (what == 88) {                           /* tests: which shafts are open: 1 = Eliza's, 2 = the Little's, 4 = Alice's */
        extern __declspec(data) u8 g_eliza_state, g_little_crystal_taken, g_alice_state;
        g_eliza_state |= wanted_floor & 1 ? 0x80 : 0;
        g_little_crystal_taken |= wanted_floor >> 1 & 1;
        g_alice_state |= wanted_floor >> 1 & 2;
        return;
    }
    if (what == 92) {                           /* tests: marks of the story */
        g_state.story_flags |= wanted_floor;
        return;
    }
    if (what == 91) {                           /* tests: how often the Archangel has given his order */
        extern __declspec(data) u8 g_archangel_order_number;
        g_archangel_order_number = wanted_floor;
        return;
    }
    if (what == 86) {                           /* tests: puddles of blood around the player, as large as this creature's */
        s32 n;
        for (n = 0; n < 8; n++) {
            HitEffect *puddle = hit_effect_add(g_actors);
            puddle->x += fixed_mul_cos_sin(0xa0000 + (n * 3 & 7) * 0x18000, 0, g_player.angle + n * 0x90 - 0x200 & 0xfff);
            puddle->z += fixed_mul_cos_cos(0xa0000 + (n * 3 & 7) * 0x18000, 0, g_player.angle + n * 0x90 - 0x200 & 0xfff);
            puddle->kind = wanted_floor;
        }
        return;
    }
    if (what == 93) {                           /* tests: the player dies, and keeps the things in the bag */
        s32 n;
        for (n = 0; n < 20; n++) {
            g_state.bag[n].brand = 7;
        }
        g_vt = 0;                               /* of hunger */
        g_hp = 1;
        return;
    }
    if (what == 94) {                           /* tests: a Sense Sphere takes everything that lies there */
        extern u16 below_keeper_take(Actor *actor);
        s32 n;
        for (n = 15; n < 65; n++) {
            if (g_actors[n].update && actor_info(&g_actors[n])->item.id) {
                host_log("%x taken: %d", actor_info(&g_actors[n])->item.id, below_keeper_take(&g_actors[n]));
            }
        }
        return;
    }
    if (what == 95) {                           /* tests: to somebody who is there */
        s32 n;
        for (n = 1; n < 15; n++) {
            if (g_actors[n].update && g_actors[n].model && actor_kind(&g_actors[n]) == wanted_floor) {
                stand_near(g_actors[n].x, g_actors[n].z, 1);
                break;
            }
        }
        return;
    }
    if (what == 96) {                           /* tests: to a place, in squares of the map; what it is turned to = the thousands */
        g_player.x = (wanted_floor % 100 - 50) << 19 | 0x40000;
        g_player.z = (wanted_floor / 100 % 100 - 50) << 19 | 0x40000;
        g_player.turn.y = g_player.angle = wanted_floor / 10000 << 10;
        return;
    }
    if (what == WARP_LIGHT) {
        if (g_way_out_light && !stand_near(g_way_out_light->x, g_way_out_light->z, 2)) {
            host_log("no free square near the light");
        }
        return;
    }
    memset(&spot, 0, sizeof spot);
    if (what == WARP_STORY) {                   /* to the town */
        story_set(wanted_floor);
    } else if (what == WARP_BROTHER) {
        brother_set(wanted_floor);
        spot.region = 0x101;
        spot.kind = 55;
    } else if (what == WARP_FLOOR) {
        spot.region = !wanted_floor ? 0 : rule(RULE_TOWER) && wanted_floor < 21 ? progress_region(wanted_floor) : 0x100 + wanted_floor % 100;
        spot.bottom = wanted_floor > 200 ? 1 : wanted_floor > 100 || wanted_floor == 31 || (rule(RULE_TOWER) && wanted_floor >= 21) ? 3 : 0;
        if (rule(RULE_TOWER) && wanted_floor >= 21 && wanted_floor < 100) {
            spot.region = 0x11f;                /* the Saturn's 21 is the last shaft */
        }
        if (wanted_floor > 300) {               /* the dungeon */
            s32 floor = wanted_floor - 300;
            floor = !rule(RULE_TRAINING) && floor > 7 ? 7 : floor;
            spot.region = 0x200 + floor;
            spot.bottom = 0;
            if (!options.warp) {                /* how deep it is goes by how often the player has been to its end */
                g_progress.visit = !rule(RULE_TRAINING) ? 0 : floor <= 4 ? 0 : floor <= 7 ? 1 : 2;
            }
        }       /* there the way always goes the deep way down */
    } else if (what >= 100) {                   /* test: creature what - 100 on a floor */
        spot.region = rule(RULE_TOWER) && wanted_floor < 21 ? progress_region(wanted_floor) : rule(RULE_TOWER) ? 0x11f : 0x100 + wanted_floor;
        spot.region = wanted_floor > 300 ? 0x200 + wanted_floor - 300 : spot.region;
        spot.bottom = spot.region == 0x11f ? 3 : 0;
        spot.kind = what - 100;
        settings.unhurt = 1;
    } else {
        spot = spots[what];
        if (what == WARP_GOD) {
            s32 seen = g_progress.flags;        /* the bottom that comes next */
            spot.region = seen & (STORY_END_3 | STORY_END_3_SHOT) ? 0x120 : seen & (STORY_END_2 | STORY_END_2_SHOT) ? 0x118 : seen & (STORY_END_1 | STORY_END_1_DEATH) || g_progress.tries ? 0x111 : 0x105;
            first_life = spot.region == 0x105;
        }
        spot.kind = what == WARP_COFFIN ? 60 : spot.kind;
    }
    going = warped = 1;
    g_game_flags |= 0x20004000;
}

static s32 for_below;
void *warp_floor_choose(void) {
    void *list;
    if (options.region >= 0) {                  /* --region 105 */
        g_region = options.region;
    }
    if (going) {
        g_region = spot.region;
        g_progress.flags &= ~(STORY_FLOOR_FALLEN | STORY_FLOOR_BOTTOM | STORY_FLOOR_GOAL);
        g_progress.flags |= spot.bottom == 1 ? STORY_FLOOR_BOTTOM : spot.bottom == 3 ? STORY_FLOOR_FALLEN : 0;
        g_progress.seed = video_blanks() * 0x41c64e6d + 12345;
        if (g_progress.tries == 0 && !first_life) {            /* the first descent has floors of its own */
            g_progress.tries = 1;
        }
        g_game_flags |= 0x400000;               /* the power is on: water runs, and one hears it */
        spot.region = 0;
    }
    if (going) {
        below_left();
    }
    list = progress_choose();
    if (going && !list && (g_region & 0xff00) == 0x200) {
        list = g_floor_files[51 + g_progress.visit % 3];
    }
    if (going && (g_region & 0xff00) == 0x200 && !(g_progress.flags & STORY_END_4)) {
        g_progress.flags |= STORY_END_4;        /* floors behind the dungeon's first one are only loaded with this; warp_status_screen puts it away again */
        for_below = 1;
    }
    return list;
}

u16 warp_status_screen(void) {
    u16 stops;
    if (for_below) {
        for_below = 0;
        g_progress.flags &= ~STORY_END_4;
    }
    controls_auto(going || (options.warp && !stay) ? g_state.buttons[0] : 0);       /* "Continue" chooses itself */
    music_keep(1);                             /* it goes on from floor to floor, as on the Saturn */
    stops = n_status_screen();
    music_keep(0);
    controls_auto(0);
    if (stops) {
        music_let_go();
    }
    return stops;
}

/* After a warp the state in the save stays the one from before it, until the game reads a save again (after the title or a film). The list of the best games stays too. */
s32 warp_save_store(GameState *game, s32 how) {
    static GameState before;
    if (warped) {
        memcpy(&before, &((SaveFile *)((u8 *)SHARED + SAVE_AT))->state, sizeof before);
        game = &before;
    }
    if (options.warp) {
        host_log("%d: saves region %x, is in %x", video_blanks(), *(u16 *)((u8 *)game + ((u8 *)&g_region - (u8 *)&g_state)), g_region);
    }
    return n_save_store(game, how);
}

extern void slots_game_begins(void), options_before_load(void), options_after_load(void);
s32 warp_is_on(void) { return warped; }

s32 warp_save_load(GameState *game) {
    asked = -1;
    going = warped = 0;
    {
        s32 how;
        options_before_load();
        how = n_save_load(game);
        options_after_load();
        slots_game_begins();
        rules_begin(how);
        return how;
    }
}

void warp_scores_update(GameState *game) {
    if (!warped) {
        n_scores_update(game);
    }
}

void warp_hp_take(u16 amount) {
    if (!settings.unhurt) {
        if (amount == 1 && g_actors[0].flags & POISONED && !(g_player_status_time[2] & 0x3f)) {
            rumble_poison();
        }
        n_hp_take(amount);
    }
}

static s32 has_room(void) {
    s32 n;
    for (n = 0; n < 64; n++) {
        if (g_room_map[n] != 0xff && (g_room_map[n] + 1 == spot.rooms[0] || g_room_map[n] + 1 == spot.rooms[1])) {
            return g_room_map[n];
        }
    }
    return -1;
}

static SmallEffect *square_find(void) {
    static const char *const names[3] = {"bf13_square_spin", "bf13_square_tremble", "bf13_square_sway"};
    s32 n, k;
    for (k = 0; k < 3; k++) {
        void *at = patch_at(names[k]);
        for (n = 0; at && n < 30; n++) {
            if ((void *)g_small_effects[n].update == at) {
                return &g_small_effects[n];
            }
        }
    }
    return 0;
}

/* The floor is made by chance: until it has what is looked for. */
void warp_floor_make(u16 count) {
    static u8 actors[sizeof(Actor) * ACTOR_COUNT], infos[sizeof(ActorInfo) * ENEMY_COUNT], small[sizeof(SmallEffect) * 30];
    s32 tries = 0, squares = going && spot.bottom == 2;
    if (!going || (!spot.rooms[0] && !squares)) {
        below_floor_make(count);
        return;
    }
    memcpy(actors, g_actors, sizeof actors);
    memcpy(infos, g_actor_infos, sizeof infos);
    memcpy(small, g_small_effects, sizeof small);
    for (;;) {
        below_floor_make(count);
        if (squares ? square_find() != 0 : has_room() >= 0) {
            break;
        }
        if (++tries > 200) {
            host_log("the floor has not got it");
            break;
        }
        memcpy(g_actors, actors, sizeof actors);
        memcpy(g_actor_infos, infos, sizeof infos);
        memcpy(g_small_effects, small, sizeof small);
    }
}

void warp_stage_start(void) {
    s32 n, room;
    below_stage_start();
    if (options.warp) {
        rules_log();
    }
    music_let_go();                             /* if this floor has none */
    if (!going) {
        return;
    }
    for (n = 1; n < 15 && (spot.rooms[0] || spot.bottom == 2); n++) {       /* in peace */
        if (g_actors[n].update && g_actors[n].model) {
            actor_remove(&g_actors[n]);
        }
    }
    if (spot.rooms[0] && (room = has_room()) >= 0) {
        actor_put_in_room(g_actors, room);
    }
    if (spot.bottom == 2) {
        SmallEffect *square = square_find();
        if (options.warp) {
            for (n = 0; n < 30; n++) {
                host_log("small %d: %x at %x %x %x", n, g_small_effects[n].update, g_small_effects[n].x, g_small_effects[n].y, g_small_effects[n].z);
            }
        }
        if (square) {
            stand_near(square->x, square->z, 2);
        }
    }
    if (spot.kind) {
        Actor *who = 0;
        for (n = 1; n < 15 && !who; n++) {
            if (g_actors[n].update && (g_actors[n].model || spot.kind == 55) && actor_kind(&g_actors[n]) == spot.kind) {     /* (the brother has no body before his scene) */
                who = &g_actors[n];
            }
        }
        for (n = 1; n < 15 && !who; n++) {      /* room for it */
            if (g_actors[n].update && g_actors[n].model) {
                actor_remove(&g_actors[n]);
            }
        }
        for (n = 0; n < 400 && !who; n++) {
            Actor *made = enemy_create();
            if (made && actor_kind(made) == spot.kind) {
                who = made;
            } else if (made) {
                actor_remove(made);
            }
        }
        if (who) {                              /* alone with the player, a few squares away */
            for (n = 1; n < 15 && spot.kind != 60; n++) {
                if (g_actors[n].update && g_actors[n].model && &g_actors[n] != who) {
                    actor_remove(&g_actors[n]);
                }
            }
            if (!stand_near(who->x, who->z, spot.kind == 13 ? 4 : spot.kind == 60 ? 1 : 2)) {
                host_log("no free square near the creature");
            }
            if (options.warp) {
                host_log("creature %d at %x %x, player %x %x", spot.kind, who->x, who->z, g_player.x, g_player.z);
            }
        } else {
            host_log("creature %d did not come", spot.kind);
        }
    }
    if (spot.bottom == 1 && !bag_find(0x201, 0)) {      /* the Angelic Rifle: its feathers come when the Absolute God is shot */
        Item item;
        memset(&item, 0, sizeof item);
        item_make(&item, 0x201);
        item.flags |= 0x8000;
        bag_add(&item);
    }
    going = 0;
}
