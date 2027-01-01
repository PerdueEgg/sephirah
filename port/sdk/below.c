#include "types.h"
#include "globals.h"
#include "creature.h"
#include "item.h"
#include "rooms.h"
#include "story.h"
#include "script.h"
#include "bag.h"
#include "main.h"
#include "../host/host.h"
#include "../text/saturn.h"
/* The Coffin Man's dungeon by the Saturn's rules (region 0x201 on). This version made three lessons of seven floors of it; on the Saturn it is a small dungeon made by chance, which is
 * three floors deep at first, six the second time and nine from then on, with a thing to win on the floor behind them. The rooms are the same ones, so the second lesson's file is what
 * lies in memory; how many rooms and creatures there are, what lies in the rooms and what the guide and the Coffin Man say when comes from the Saturn's TRAIN.BIN and TOWN.BIN, which the
 * player's disc has. Which creatures: progress.c. */

extern u16 g_region;
#include "rules.h"
extern u16 rules_item(u16 id);
extern __declspec(data) FloorData g_below_second[];
extern FileLoad *g_floor_files[];
extern __declspec(data) u16 *g_region_banks[4];
extern void n_stage_start(void), n_game_shelf_lay_out(void), n_banks_choose(u16 region), n_actor_run_script(Actor *self, void *scripts), n_game_floor_make(u16 count), n_game_item_make(void *place, u16 id);
extern void room_take(u16 n, s32 take);
extern s32 item_lay_down(Item *item, s32 x, s32 z, s32 way, s32 angle);
extern void item_lie(Actor *actor);
extern s32 bag_has_kind(u16 id);
extern u16 text_get_tile(void);
extern void coffin_man_cuts_in(void);
extern s32 passes_when_quiet(s32 there, u32 *last);      /* language.c */
extern __declspec(data) u16 g_pad_stick_held;
extern void *patch_at(const char *name);
extern s32 g_text_shown;
extern __declspec(data) Pad g_pad;

static s32 files_there;                         /* the dungeon's files are in memory */

s32 below_here(void) { return rule(RULE_TRAINING) && (g_region & 0xff00) == 0x200; }
s32 below_goal(void) { return g_progress.visit == 0 ? 4 : g_progress.visit == 1 ? 7 : 10; }
const SaturnFloor *below_floor(void) { return saturn_floor_of("TRAIN", ((g_region & 0xff) - 1) / 3 % 3); }

/* ---- the floor ---- */

enum { TRAIN_ROOMS = 0x060c767c };
static RoomThing things[12];
static RoomFinds finds[12][2];
static RoomFind find[12][2];
static u16 shares[8];
static void below_start(void);

/* What lies in the rooms: one thing in some of them, not always. */
static void things_lay(void) {
    Room *rooms = g_floor->rooms->rooms;
    u32 n, from = saturn_word("TRAIN", TRAIN_ROOMS), k, at;
    for (n = 0; n < 12; n++) {
        u32 list = saturn_word("TRAIN", from + 36 * n + 28);
        rooms[n].things = 0;
        rooms[n].thing_count = 0;
        if (!saturn_half("TRAIN", from + 36 * n + 32) || saturn_half("TRAIN", list) != 4) {
            continue;
        }
        list = saturn_word("TRAIN", list + 4);
        at = saturn_word("TRAIN", list + 4);
        finds[n][0].story = saturn_half("TRAIN", list);
        finds[n][0].chance = saturn_half("TRAIN", list + 2);
        finds[n][0].finds = find[n];
        find[n][0].what = rules_item(saturn_half("TRAIN", at));
        find[n][0].x = saturn_half("TRAIN", at + 2);
        find[n][0].anywhere = saturn_half("TRAIN", at + 4);
        find[n][0].z = saturn_half("TRAIN", at + 6);
        find[n][1].what = 0xffff;
        things[n].kind = 4;
        things[n].data = finds[n];
        rooms[n].things = &things[n];
        rooms[n].thing_count = 1;
    }
}

/* The floor's numbers; its creatures stay the same ones. */
void below_numbers(void) {
    const SaturnFloor *f = below_floor();
    s32 n;
    if (!f || g_region - 0x200 >= below_goal()) {
        g_floor->start = 0;
        return;
    }
    for (n = 0; n < 8; n++) {
        shares[n] = f->shares[n];
    }
    g_floor->plans = (u16 *)f->plans;
    g_floor->enemy_counts = (void *)f->enemies;
    g_floor->enemy_shares = shares;
    g_floor->spawn_times = (u16 *)f->times;
    g_floor->item_counts = 0;
    g_floor->start = below_start;
    things_lay();
}

/* 0 = all is there already */
FileLoad *below_choose(void) {
    g_floor = g_below_second;
    if (g_region - 0x200 >= below_goal()) {
        g_progress.flags |= STORY_FLOOR_GOAL;
    }
    if (files_there && g_region != 0x201) {
        below_numbers();
        return 0;
    }
    files_there = 1;
    return g_floor_files[52];
}
void below_left(void) { files_there = 0; }

void below_banks(u16 region) {
    static const u16 banks[4] = {0x2700, 0x1200, 0x1800, 0x2100};       /* the place, the Empress, the Hermit, the Moon */
    u16 own[4], visit = g_progress.visit;
    if (!below_here()) {
        n_banks_choose(region);
        return;
    }
    memcpy(own, g_region_banks[2], sizeof own);
    memcpy(g_region_banks[2], banks, sizeof own);
    g_progress.visit = 0;
    n_banks_choose(region);
    g_progress.visit = visit;
    memcpy(g_region_banks[2], own, sizeof own);
}

/* This version makes the dungeon's floors and things in ways of their own. With another number for the region they become like everywhere else. */
void below_floor_make(u16 count) {
    u16 region = g_region;
    g_region = below_here() ? 0xf00 | region & 0xff : region;
    n_game_floor_make(count);
    g_region = region;
}
void below_item_make(void *place, u16 id) {
    u16 region = g_region;
    g_region = below_here() ? 0xf00 | region & 0xff : region;
    n_game_item_make(place, id);
    g_region = region;
}

static void sent_lay_out(void);
static Actor *thing_put(u16 id, s32 x, s32 z) {
    Actor *item = actor_add(item_lie, 15, 0);
    if (item) {
        item_make(item, id);
        item_lie(item);
        item->x = x;
        item->y = 0;
        item->z = z;
    }
    return item;
}

void below_stage_start(void) {
    s32 last = g_state.last_region, own;
    if (!below_here()) {
        n_stage_start();
        if (rule(RULE_TRAINING) && g_region == 0) {                 /* a sword lies near the coffin, and the other thing somewhere else */
            Actor *item;
            for (item = &g_actors[15]; item < &g_actors[65]; item++) {
                if (item->update && item->x == -0x768000 && actor_info(item)->item.id == 0xb01) {
                    item->x = -0x260000;
                }
            }
            thing_put(0x101, 0xffee0000, 0x00c20000);
        }
        if (rule(RULE_COLLECTOR) && g_region == 0) {
            sent_lay_out();
        }
        return;
    }
    own = g_progress.flags & STORY_END_4;
    g_progress.flags |= STORY_END_4;            /* what this version does for its hundred floors is what the Saturn does */
    n_stage_start();
    g_state.last_region = last;
    if (!own) {
        g_progress.flags &= ~STORY_END_4;
    }
    if (g_progress.flags & STORY_FLOOR_GOAL) {
        thing_put(rules_item(g_region == 0x204 ? 0xc18 : g_region == 0x207 ? 0x707 : 0x11b), 0xff1c0000, 0x00e40000);
    } else if (g_region == 0x201) {             /* what was lost in the dungeon lies on its first floor, not on the tower's */
        Item *item;
        for (item = g_state.shelf; item < (Item *)((u8 *)g_state.shelf + sizeof g_state.shelf) && g_progress.tries && (g_progress.death_region & 0xf00) == 0x200; item++) {
            if (item->id && !item_lay_down(item, 0, 0, -0x1000, 0)) {
                break;
            }
        }
        memset(g_state.shelf, 0, sizeof g_state.shelf);
    }
}

void below_shelf(void) {
    if (!rule(RULE_TRAINING) || g_progress.tries == 0 || (g_progress.death_region & 0xf00) != 0x200) {
        n_game_shelf_lay_out();
    }
}

/* ---- what the Sense Spheres take ----
 *
 * An item that a Sense Sphere has taken lies near the one in the town in the next life. This version put a chest and somebody who looks after it in between; the Saturn has neither. Its ten
 * places are the last ones of the chest's here, with a mark (0x100 in the item's flags) that nothing of this version uses. */

enum { SENT = 0x100, SENT_COUNT = 10 };
#define PLACES ((Item *)0x8010bf10 + 40)
extern __declspec(data) u8 g_archangel_heard_on;
extern u16 n_game_keeper_take(Actor *actor);
extern void n_game_shelf_forget(Item *item);

u16 below_keeper_take(Actor *actor) {
    Item *item, *to = 0;
    if (!rule(RULE_COLLECTOR)) {
        return n_game_keeper_take(actor);
    }
    g_archangel_heard_on |= 8;
    for (item = PLACES; item < PLACES + SENT_COUNT; item++) {
        to = !item->id && !to ? item : to;
    }
    if (!to) {
        return 0;
    }
    *to = actor_info(actor)->item;
    to->flags = (to->flags | SENT) & ~0xff;
    to->kills = 0;
    return 1;
}

static void sent_lay_out(void) {                /* in a circle */
    Item *item;
    s32 angle = 0;
    for (item = PLACES; item < PLACES + SENT_COUNT && g_progress.tries; item++) {
        if (item->id && item->flags & SENT) {
            if (item_lay_down(item, -0x700000, 0x880000, 0xb0000, angle) || item_lay_down(item, -0x600000, 0xb00000, 0xb0000, angle)) {
                angle += 0x100;
            }
        }
    }
}

/* Somebody has picked it up. */
void below_shelf_forget(Item *item) {
    Item *sent;
    n_game_shelf_forget(item);
    for (sent = PLACES; rule(RULE_COLLECTOR) && item->flags & SENT && !(item->flags & 0x200) && sent < PLACES + SENT_COUNT; sent++) {
        if (!memcmp(sent, item, sizeof *item)) {
            sent->id = 0;
            break;
        }
    }
}

void below_new_game(void) {
    Item *item;
    for (item = PLACES; item < PLACES + SENT_COUNT; item++) {
        if (item->flags & SENT) {
            memset(item, 0, sizeof *item);
        }
    }
}

/* ---- what is said ---- */

/* The game goes through the Saturn's conversations itself: they are made of the same words here. What has to be changed: the order of their bytes, and every address. */
enum { SATURN_STATE = 0x060985a0, STATE_SIZE = 0x7c0 };
#define TEXTS 0x801b6800u
typedef struct { u16 flags, part; u8 now[32], before[32]; } Talks;      /* g_talks: one for each character, 50 = the first */
#define talks_of(kind) (&((Talks *)((u8 *)&g_state + 0x38))[(kind) - 50])
typedef struct { u32 at; void *function; } Swap;       /* a function, or something in the saved game that lies elsewhere here */
static u8 *texts;                               /* the Saturn's ALLMSG.MSB */
static u32 words[5200];
static u32 words_used;                          /* of this place: below_begin */

static s32 texts_there(void) {
    unsigned sector, size;
    if (!texts && saturn_file("ALLMSG.MSB", &sector, &size) && size < 1 << 18) {
        texts = malloc(size + 1);
        saturn_read(sector, 0, size, texts);
        texts[size] = 0xff;
    }
    return texts != 0;
}

/* One conversation: where its text is, conditions, 0xffffffff, what it does, 0xffff.... text: its place in the original ALLMSG.MSB (the English patch has changed it in the scripts).
 * 0 = it asks for something that is not here. */
static u32 *talk_convert(const char *file, u32 at, u32 text, const Swap *swaps, const u32 *pictures, const u32 *own_pictures) {
    u32 *to = &words[words_used], *start = to, v, told = 0, left = 0, n;
    s32 place = 0;
    *to++ = (u32)texts + text - TEXTS;
    for (at += 4; to < &words[sizeof words / sizeof *words - 4]; at += 4) {
        v = saturn_word(file, at);
        if (place) {                            /* where a text stands: no address, and no end */
            place = 0;
            *to++ = v;
            continue;
        }
        for (n = 0; swaps[n].at && swaps[n].at != v; n++) {
        }
        if (swaps[n].at) {
            v = (u32)swaps[n].function;
        } else if (v - SATURN_STATE < STATE_SIZE) {
            v = v - SATURN_STATE + (u32)&g_state;
        } else if (v - 0x060b8000 < 0x40000) {
            for (n = 0; pictures && pictures[n] && pictures[n] != v; n++) {
            }
            if (!pictures || !pictures[n]) {
                host_log("%s: a conversation asks for %x", file, v);
                return 0;
            }
            v = own_pictures[n];
        } else if (v - 0x06090000 < 0x28000) {
            host_log("%s: a conversation reads %x (at %x, text %x)", file, v, at, text);
            return 0;
        } else if (!told && v == 0xffffffff) {
            told = 1;
        } else if (told && !left && v >> 16 == 0xffff) {
            left = (v & 4 ? 1 : 0) + ((v & 0x7f00) == 0 ? 0 : (v & 0x7f00) < 0x600 ? 1 : 2) + 1;
        } else if (told && !left && (v & 0xffff) == 14) {
            place = 1;
        }
        *to++ = v;
        if (left && --left == 0) {
            words_used = to - words;
            return start;
        }
    }
    return 0;
}

/* ---- the guide ---- */

CREATURE(Guide, u8 told; u8 chosen; u8 wait;)
#define guide ((Guide *)self)
typedef struct { u16 text; u8 note, bit; } Line;
enum { TRAIN_TALKS = 0x060d7508, GUIDE = 65 };
static const Line lines[] = {                   /* in the order of the Saturn's list; a note for each that has been told */
    {0x142c, 16, 1}, {0x1938, 17, 0x10}, {0x190c, 17, 8}, {0x18d2, 17, 4}, {0x1894, 17, 2}, {0x186e, 17, 1}, {0x184a, 16, 0x80}, {0x1828, 16, 0x40}, {0x1806, 16, 0x20}, {0x17ce, 16, 0x10},
    {0x1798, 16, 8}, {0x176e, 16, 4}, {0x172e, 16, 2}, {0x16f0, 19, 2}, {0x16aa, 19, 1}, {0x1664, 18, 0x80}, {0x161c, 18, 0x40}, {0x15d4, 18, 0x20}, {0x158e, 18, 0x10}, {0x1548, 18, 8},
    {0x1504, 18, 4}, {0x14ac, 18, 2}, {0x145e, 18, 1},
};
enum { LINES = sizeof lines / sizeof *lines };
static u32 guide_script[2 * LINES + 4], *guide_scripts[1];

static s32 guide_first(Actor *self) { return guide->told || guide->chosen ? 1 : (guide->chosen = 1, 0); }     /* one line on each floor. In all of these 0 = yes */
static s32 guide_no_sword(void) { return !bag_has_kind(0x100); }
static s32 guide_no_coat(void) { return !bag_has_kind(0x300); }
static s32 guide_hurt(void) { return g_hp_max / 3 <= g_hp; }
static s32 guide_tired(void) { return g_vt > 0x14; }
static s32 guide_hungry(void) { return g_vt > 0x1e; }
static s32 guide_strange(void) { return !(g_player.flags & 0x7f000000); }
static s32 guide_ache(void) { return !(g_player.flags & STOMACH_ACHE); }
static void guide_told(Actor *self) {
    s32 n;
    for (n = 0; n < LINES; n++) {
        if ((u32)g_text_shown == (u32)texts + lines[n].text) {
            talks_of(GUIDE)->now[lines[n].note] |= lines[n].bit;
        }
    }
    guide->told = 1;
}
static u16 nothing_worn;                        /* the sword and the coat that are worn: asked only together with whether the bag has one, and what is worn is in the bag */
static const Swap guide_swaps[] = {
    {0x0609965c, &nothing_worn}, {0x0609965e, &nothing_worn},
    {0x060d8c9c, guide_first}, {0x060d8ef8, guide_no_sword}, {0x060d8f44, guide_no_coat}, {0x060d8fbc, guide_hurt}, {0x060d901c, guide_tired}, {0x060d9100, guide_hungry},
    {0x060d9068, guide_strange}, {0x060d90b4, guide_ache}, {0x060d8c74, guide_told}, {0x060d8cc8, guide_told}, {0x060d8cf0, guide_told}, {0x060d8d18, guide_told}, {0x060d8d40, guide_told},
    {0x060d8d68, guide_told}, {0x060d8d90, guide_told}, {0x060d8db8, guide_told}, {0x060d8de0, guide_told}, {0x060d8e08, guide_told}, {0x060d8e30, guide_told}, {0x060d8e58, guide_told},
    {0x060d8e80, guide_told}, {0x060d8ea8, guide_told}, {0x060d8ed0, guide_told}, {0x060d8f1c, guide_told}, {0x060d8f68, guide_told}, {0x060d8f90, guide_told}, {0x060d8ff4, guide_told},
    {0x060d9040, guide_told}, {0x060d908c, guide_told}, {0x060d90d8, guide_told}, {0x060d9124, guide_told}, {0, 0},
};

static void guide_update(Actor *self) {         /* nobody sees him: he is a voice */
    if (guide->wait) {
        guide->wait--;
    } else if (guide->told) {
        actor_remove(self);
    } else {
        n_actor_run_script(self, guide_scripts);
    }
}

static void below_start(void) {
    Actor *self;
    u32 n, *to = guide_script;
    room_take(11, 0);
    if (!texts_there()) {
        return;
    }
    *to++ = 0x100;
    for (n = 0; n < LINES; n++) {
        u32 *talk = talk_convert("TRAIN", saturn_word("TRAIN", TRAIN_TALKS + 8 * n + 4), lines[n].text, guide_swaps, 0, 0);
        if (talk) {
            *to++ = 15;
            *to++ = (u32)talk;
        }
    }
    *to = 0xff;
    guide_scripts[0] = guide_script;
    self = actor_add(guide_update, 1, 0);
    if (self) {
        guide->told = guide->chosen = 0;
        guide->wait = 4;
    }
}

/* ---- the Coffin Man in the town ---- */

#define coffin talks_of(60)
#define coffin_wait_a coffin->now[9]
#define coffin_wait_b coffin->now[10]
extern __declspec(data) u8 g_coffin_man_gift, g_coffin_man_lesson;      /* the Saturn has these two in other bytes: see the end of coffin_swaps. With the first he steps aside (enemy/coffin_man.c) */
#define MOVES ((g_pad.held | g_pad_stick_held) & 0xf000)
static s32 coffin_passed;                       /* the player has walked past him */

static s32 coffin_player_weak(void) { return g_hp > 0x13 && g_vt > 0x13; }
static s32 coffin_player_died_there(void) { return g_state.story_flags & STORY_DIED && g_progress.death_region == 0; }
static void coffin_begin(void) {
    coffin->flags = 2;
    g_coffin_man_lesson = 1;
}
static void coffin_next(void) {
    coffin->flags++;
    coffin_wait_a = 0x94;
    g_coffin_man_gift = 1;
}
static s32 coffin_player_moves(void) {
    if (coffin_passed || !MOVES) {
        return 1;
    }
    coffin_wait_a = 0;
    coffin_wait_b = 0x99;
    coffin_man_cuts_in();
    return 0;
}
static s32 coffin_player_passes(void) {
    static u32 last;
    if (coffin_passed || !passes_when_quiet(g_player.x <= -0xc0000 && g_player.x >= -0x140000 && g_player.z >= 0xb00000, &last)) {
        return 1;
    }
    coffin_passed = 1;
    return 0;
}
static s32 coffin_waits(u8 *time) {             /* the player stands still until the time is over */
    if (!(*time & 0x80) || text_get_tile()) {
        return 1;
    }
    if (MOVES) {
        *time = 0;
        return 1;
    }
    if (--*time & 0x7f) {
        return 1;
    }
    *time = 0;
    return 0;
}
static s32 coffin_waited_a(void) { return coffin_waits(&coffin_wait_a); }
static s32 coffin_waited_b(void) { return coffin_passed ? 1 : coffin_waits(&coffin_wait_b); }
static s32 coffin_let_go(void) {
    coffin->flags = 0;
    g_coffin_man_lesson = 0;
    return 0;
}
static s32 coffin_not(Actor *self, u16 id) { return actor_info(self)->item.id != id; }
static s32 coffin_not_1(Actor *self) { return coffin_not(self, 0xe01); }
static s32 coffin_not_2(Actor *self) { return coffin_not(self, 0xe02); }
static s32 coffin_not_3(Actor *self) { return coffin_not(self, 0xe03); }
static s32 coffin_not_4(Actor *self) { return coffin_not(self, 0xe04); }
static s32 coffin_not_5(Actor *self) { return coffin_not(self, 0xe05); }
static s32 coffin_not_6(Actor *self) { return coffin_not(self, 0xe06) && coffin_not(self, 0xe07); }
static s32 coffin_gives_back(Actor *self) {     /* a crystal that he has been given; never what he says something about */
    s32 (*give)(Actor *) = patch_at("coffin_man_give_back");
    if ((actor_info(self)->item.id & 0xff00) == 0xe00 && give) {
        give(self);
    }
    return 1;
}
static const Swap coffin_swaps[] = {
    {0x060db3d4, coffin_player_weak}, {0x060db400, coffin_begin}, {0x060db420, coffin_player_died_there}, {0x060db44c, coffin_next}, {0x060db474, coffin_player_moves},
    {0x060db4b8, coffin_player_passes}, {0x060db504, coffin_waited_a}, {0x060db578, coffin_waited_b}, {0x060db5f8, coffin_let_go}, {0x060db618, coffin_not_1}, {0x060db640, coffin_not_2},
    {0x060db668, coffin_not_3}, {0x060db690, coffin_not_4}, {0x060db6b8, coffin_not_5}, {0x060db6e0, coffin_not_6}, {0x060db710, coffin_gives_back},
    {0x0609888f, &g_coffin_man_gift}, {0x06098890, &g_coffin_man_lesson}, {0, 0},
};
static const u32 coffin_pictures[] = {0x060d000c, 0x060d0180, 0x060d01d4, 0x060d0210, 0};
static const u16 coffin_lines_a[] = {0x111a, 0x4e, 0x112e, 0x1354, 0x1390, 0x13b0, 0x13da, 0x140a, 0x132c, 0};       /* whatever else is going on */
static const u16 coffin_lines_b[] = {0x100, 0xd4, 0xa8, 0x11a6, 0x116e, 0x114a, 0x11c6, 0x1204, 0x1218, 0x124a, 0x1254, 0x1266, 0x1312, 0x1288, 0x12d6, 0x12f8, 0x12c2, 0x1104, 0};
enum { TOWN_TALKS_A = 0x060d0910, TOWN_TALKS_B = 0x060d095c };

/* His script here, with the Saturn's conversations in it. The pictures that go with a text are the same four; here they are found in his own conversations. */
static u32 **coffin_convert(u32 **own) {
    static u32 script[96], *scripts[1];
    u32 pictures[5] = {0}, *from, *to = script, *talk, n, k, had = 0;
    for (from = own[0]; *from != 0xff && had < 4; from++) {
        if (*from == 15) {
            for (talk = (u32 *)*++from; *talk != 0xffffffff; talk++) {
            }
            for (talk++; *talk >> 16 != 0xffff; talk++) {
                if ((*talk & 0xffff) == 14) {
                    talk++;                     /* where it stands */
                } else if (*talk == 15) {
                    for (n = 0; n < had && pictures[n] < talk[1]; n++) {
                    }
                    if (n == had || pictures[n] != talk[1]) {
                        for (k = had++; k > n; k--) {
                            pictures[k] = pictures[k - 1];
                        }
                        pictures[n] = talk[1];
                    }
                    break;
                }
            }
        }
    }
    if (had != 4 || !texts_there()) {
        return own;
    }
    for (from = own[0]; *from != 16 && to < script + 20; ) {
        *to++ = *from++;
    }
    for (k = 0; k < 2; k++) {
        const u16 *text = k ? coffin_lines_b : coffin_lines_a;
        *to++ = k ? 17 : 16;
        for (n = 0; text[n]; n++) {
            talk = talk_convert("TOWN", saturn_word("TOWN", (k ? TOWN_TALKS_B : TOWN_TALKS_A) + 8 * n + 4), text[n], coffin_swaps, coffin_pictures, pictures);
            if (talk) {
                *to++ = 15;
                *to++ = (u32)talk;
            }
        }
    }
    for (; *from != 18; from++) {
    }
    do {
        *to++ = *from;
    } while (*from++ != 0xff);
    scripts[0] = script;
    return scripts;
}

/* ---- the Archangel in the town ----
 *
 * About forty of his texts are new in this version, so here he has the Saturn's whole list: what he says goes by how often he has given his order, as on the Saturn. */


extern __declspec(data) u8 g_archangel_order_number, g_archangel_order_given;
extern __declspec(data) u16 g_archangel_talks;

static void order(void) {
    g_archangel_order_given = 1;
    g_archangel_talks = 0x8004;
}
static void order_next(void) {
    order();
    g_archangel_order_number++;
}
static void order_goes_on(void) { g_archangel_talks++; }
static s32 order_gun(Actor *self) {             /* he puts the angel gun down */
    s32 (*give)(Actor *) = patch_at("archangel_give_gun");
    return give ? give(self) : 0;
}
static const Swap angel_swaps[] = {
    {0x0609866a, &g_archangel_order_number}, {0x060dd440, order}, {0x060dd460, order_goes_on}, {0x060dd488, order}, {0x060dd4a8, order_next}, {0x060dd4d4, order_goes_on}, {0x060dd4fc, order},
    {0x060dd51c, order_gun}, {0, 0},
};
static const u32 angel_pictures[] = {0x060d90ac, 0x060d90c4, 0x060d90e8, 0};
static const u16 angel_lines[] = {
    0x92c6, 0x326, 0x354, 0x372, 0x390, 0x2ac8, 0x2ad0, 0x2afe, 0x2b36, 0x2b66, 0x2b8a, 0x2b9c, 0x2bca, 0x2bfc, 0x2c0a, 0x2c22, 0x2c3c, 0x2c62, 0x2c68, 0x2c96, 0x2cb6, 0x2cbc, 0x2cca, 0x2cf4,
    0x2d04, 0x2d3c, 0x2d42, 0x2d72, 0x2d9c, 0x2da2, 0x2dd8, 0x2dec, 0x2e12, 0x2e26, 0x2e5c, 0x2e80, 0x2ea8, 0x2eca, 0x2edc, 0x2f0a, 0x2f1a, 0x2f56, 0x2f78, 0x2f8a, 0x2f94, 0x2fd0, 0x2fe2, 0x300c,
    0x3020, 0x3038, 0x3046, 0x3068, 0x30a4, 0x30d0, 0x30d6, 0x311a, 0x3142, 0x315c, 0x3162, 0x317c, 0x319c, 0x31cc, 0x31f0, 0x3226, 0x3234, 0x323a, 0x324a, 0x3256, 0x3264, 0x328c, 0x32a4, 0x32fa,
    0x3316, 0x3326, 0x334a, 0x336c, 0x33b4, 0x33de, 0x33ee, 0x3410, 0x344e, 0x3466, 0x349c, 0x34bc, 0x34ee, 0x350e, 0x3520, 0x3536, 0x3542, 0x3556, 0x356a, 0x3580, 0x35a6, 0x2ab8,
};
enum { ANGEL_LINES = sizeof angel_lines / sizeof *angel_lines, ANGEL_TALKS = 0x060da5e0 };

/* ---- everybody else ----
 *
 * The other lists differ in a few texts. They stay this version's, because each character's notes on what has been said are asked for by others. */

static s32 angel_ending(void) { return !(g_state.story_flags & 0x3c && talks_of(57)->now[0] & 0x80); }        /* one of the endings has been seen */
static s32 sentry_longneck_told(void) { return talks_of(62)->now[7] & 8; }

/* What only the Saturn's have, told once in each life at the most. next = this version's text that it comes before (or after, for the last one of a list). */
typedef struct { u16 next, after, text, y; u8 who, note; u32 story; s32 (*fits)(); u8 given; } More;
static const More more[] = {
    {0x027e, 0, 0x0f1c, 0x17, 59, 1, 0x20},                                             /* the Sentry Angel: after the third ending, with a shot */
    {0x027e, 0, 0x0ee2, 0x15, 59, 2, 0x10},                                             /* and without */
    {0x0556, 0, 0x0c9c, 0x17, 59, 4, 0x4000, sentry_longneck_told},
    {0x049a, 0, 0x0f88, 0x17, 59, 0, 0, coffin_not_2, 1},                               /* is given the player's crystal */
    {0x04fe, 0, 0x0ffe, 0x17, 59, 0, 0, coffin_not_5, 1},
    {0x11f0, 0, 0x1c70, 0x17, 62, 1, 0x8000},                                           /* Longneck, of the Coffin Man */
    {0x8e4c, 1, 0x76f4, 0x12, 57, 0, 0, angel_ending},                                 /* a Worker Angel */
};
enum { MORE = sizeof more / sizeof *more };

/* What only this version has: about the Collector, the Coffin Man's great dungeon, and others. */
static const u16 left_out[] = {0x1640, 0x15d2, 0x15fa, 0x1212, 0x1234, 0x125e, 0x1294, 0x179a, 0x18ba, 0x1726, 0x1c22, 0x1c46, 0x1c6e, 0x1c84, 0x1dd0, 0x1dfe, 0x152, 0x182, 0xe0,
                                 0x2796, 0x27e4, 0x27be, 0x283a, 0x2814, 0x286e};       /* the Archangel's voice on the first floors */
/* Some of them are untrue without what they are about, whichever lines are chosen. */
static s32 is_left_out(s32 text) {
    s32 n;
    if (text == 0x286e && rule(RULE_TOWER) || text == 0x1dd0 && rule(RULE_COLLECTOR) || (text == 0x1212 || text == 0x1234 || text == 0x1c22) && rule(RULE_TRAINING)) {
        return 1;                               /* the fifth floor is the lowest; what the Collector gathers; the great dungeon, and dying in the lessons */
    }
    for (n = 0; rule(RULE_DIALOGUE) && n < (s32)(sizeof left_out / sizeof *left_out); n++) {
        if (text == left_out[n]) {
            return 1;
        }
    }
    return 0;
}

/* The same moment with another text: this version's, the Saturn's. The last two are about the Collector, and other lines of the same person's wait for them; they become "Go to the lowest floor."
 * and this version's 0xe84, a piece of advice about the floors. */
static const struct { u16 own, other; u8 rule, here; } other_text[] = {
    {0x4d02, 0x442, RULE_TOWER}, {0x7964, 0x8518, RULE_DIALOGUE}, {0x7166, 0x6470, RULE_DIALOGUE}, {0x71a4, 0x64b2, RULE_DIALOGUE}, {0x71e0, 0x64ca, RULE_DIALOGUE},
    {0x3368, 0x3556, RULE_COLLECTOR}, {0x75a, 0xe84, RULE_COLLECTOR, 1},
};

static s32 talk_text(u32 *at) {                 /* of the conversation that a script's 15 is followed by; -1 = it is something else */
    u32 talk = *at;
    return talk & 3 || talk - 0x8010e000u >= 0x90000 ? -1 : *(u32 *)talk < 0xc000 ? (s32)*(u32 *)talk : -1;
}
static u32 talk_picture(u32 *talk) {
    while (*talk++ != 0xffffffff) {
    }
    for (; *talk >> 16 != 0xffff; talk++) {
        if (*talk == 15) {
            return talk[1];
        }
        talk += (*talk & 0xffff) == 14;
    }
    return 0;
}

/* One of more[], made the way this version makes them, with the picture of the one beside it. */
static u32 *talk_make(const More *m, u32 *beside) {
    u32 *to = &words[words_used], *start = to;
    Talks *who = talks_of(m->who);
    s32 n;
#define PUT(word) (*to++ = (u32)(word))
    PUT((u32)texts + m->text - TEXTS);
    if (m->given) {
        PUT(0);
    }
    PUT(0x05060000);                            /* not in the first life */
    if (m->given) {
        PUT(0x02030000), PUT(0x400);
    }
    if (m->fits) {
        PUT(0x000a0000), PUT(m->fits);
    }
    if (m->who == 62) {
        for (n = 1; beside[n] != 0x04070000 && beside[n] != 0xffffffff; n++) {          /* whether he is still there to talk to */
        }
        if (beside[n] == 0x04070000) {
            PUT(beside[n]), PUT(beside[n + 1]);
        }
    }
    if (m->story) {
        PUT(0x02090000), PUT(m->story), PUT(&g_state.story_flags);
    }
    if (m->note) {
        PUT(0x03070000 | m->note), PUT(&who->before[0x1c]);
    }
    if (m->given) {
        PUT(0x00010100);
    } else {
        PUT(0x0704ffff), PUT(0x00010080);
    }
    PUT(0x00021800);
    PUT(0xffffffff);
    PUT(0x0002000e), PUT(0xffff0000 | m->y);
    PUT(15), PUT(talk_picture(beside));
    PUT(0x00010012), PUT(&who->now[0]);
    if (m->given) {
        PUT(0x00100012), PUT(&who->now[0]);
    }
    if (m->note) {
        PUT(m->note << 16 | 0x12), PUT(&who->now[0x1c]);
    }
    PUT(0xffff0008);
#undef PUT
    words_used = to - words;
    return start;
}

static u32 *put_talk(u32 *to, u32 *talk) {
    if (talk) {
        *to++ = 15;
        *to++ = (u32)talk;
    }
    return to;
}

/* A script's list as the Saturn has it; the script itself if nothing is to be changed. */
static u32 *script_convert(u32 *own) {
    u32 *from, *to, *start, pictures[4] = {0};
    s32 n, text, changes = 0, angel = 0;
    for (from = own; *from != 0xff && from < own + 700; from++) {
        if (*from != 15 || (text = talk_text(from + 1)) < 0) {
            continue;
        }
        from++;
        for (n = 0; n < (s32)(sizeof other_text / sizeof *other_text); n++) {
            if (text == other_text[n].own && rule(other_text[n].rule)) {
                *(u32 *)*from = other_text[n].here ? other_text[n].other : (u32)texts + other_text[n].other - TEXTS;
            }
        }
        for (n = 0; n < MORE; n++) {
            changes += text == more[n].next && rule(RULE_DIALOGUE);
        }
        changes += is_left_out(text);
        n = !rule(RULE_DIALOGUE) ? -1 : text == 0x2e32 ? 0 : text == 0x2f66 ? 1 : text == 0x2ef4 ? 2 : -1;
        if (n >= 0) {
            pictures[n] = talk_picture((u32 *)*from);
            angel++;
        }
    }
    if (*from != 0xff || !changes && angel != 3 || words_used + (from - own) + 1900 > sizeof words / sizeof *words) {
        return own;
    }
    start = to = &words[words_used];
    words_used += from - own + 2 * (angel == 3 ? ANGEL_LINES : MORE) + 1;
    for (from = own; *from != 0xff; from++) {
        if (*from != 15 || (text = talk_text(from + 1)) < 0) {
            *to++ = *from;
            continue;
        }
        from++;
        if (angel) {
            for (n = 0; angel == 3 && n < ANGEL_LINES; n++) {
                to = put_talk(to, talk_convert("TOWN", saturn_word("TOWN", ANGEL_TALKS + 8 * n + 4), angel_lines[n], angel_swaps, angel_pictures, pictures));
            }
            angel = -1;
            continue;
        }
        for (n = 0; n < MORE; n++) {
            if (text == more[n].next && !more[n].after && rule(RULE_DIALOGUE)) {
                to = put_talk(to, talk_make(&more[n], (u32 *)*from));
            }
        }
        if (!is_left_out(text)) {
            to = put_talk(to, (u32 *)*from);
        }
        for (n = 0; n < MORE; n++) {
            if (text == more[n].next && more[n].after && rule(RULE_DIALOGUE)) {
                to = put_talk(to, talk_make(&more[n], (u32 *)*from));
            }
        }
    }
    *to = 0xff;
    host_log("a script at %x has the Saturn's conversations", (u32)own);
    return start;
}

/* ---- the scripts of this place that have been looked at ---- */

typedef struct { u32 *own, *here; } Known;
static Known known[512];
static s32 known_count;

static u32 *script_here(Actor *self, u32 *own) {
    u32 *one[1], hash = (u32)own >> 2 & 511;
    for (; known[hash].own; hash = (hash + 1) & 511) {
        if (known[hash].own == own) {
            return known[hash].here;
        }
    }
    if (known_count > 400) {
        return own;
    }
    known_count++;
    known[hash].own = own;
    one[0] = own;
    known[hash].here = !texts_there() ? own : rule(RULE_TRAINING) && g_region == 0 && (void *)self->update == patch_at("coffin_man") ? coffin_convert(one)[0] : script_convert(own);
    return known[hash].here;
}

void below_run_script(Actor *self, void *scripts) {
    static u32 *table[64];
    u32 **own = scripts, *script, *here;
    s32 n, state = actor_info(self)->state;
    if (state < 64 && (rule(RULE_TOWER) || rule(RULE_COLLECTOR) || rule(RULE_TRAINING) || rule(RULE_DIALOGUE))) {
        script = own[state];
        if (!((u32)script & ~0xff) && (u32)script < 64) {                               /* the same as another state's */
            state = (s32)script;
            script = own[state];
        }
        if ((u32)script - 0x8010e000u < 0x90000 && (here = script_here(self, script)) != script) {
            for (n = 0; n < 64; n++) {
                table[n] = own[n];
            }
            table[state] = here;
            scripts = table;
        }
    }
    n_actor_run_script(self, scripts);
}

/* Another place comes. */
void below_begin(void) {
    memset(known, 0, sizeof known);
    known_count = 0;
    words_used = 0;
    coffin_passed = 0;
}
