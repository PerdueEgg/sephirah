#include "types.h"
#include "globals.h"
#include "../host/settings.h"
#include "creature.h"
#include "main.h"
#include "story.h"
#include "../host/host.h"
#include "../text/saturn.h"
/* The Saturn ruleset's way through the tower: 20 floors, one for each floor file BF01 to BF20 in order, then the shaft (21) and the bottom.
 *
 * This version goes through the same files in another order, some of them twice, and much of its code asks for the number of the region to know which floor it is on. So the
 * region keeps this version's number for the file, and only what is shown, and what goes by depth, uses the Saturn's (progress_number). What comes after a floor is in
 * progress_leave, after the Saturn's own function at 0x060587dc in BRQ.BIN.
 *
 * Nearly every floor has other creatures there. A floor file here only has its own ones, so the others come as guests from another floor file, which lies in memory of our own
 * with its pointers moved, and whose functions the program has once more for that place (tools/build.py). Their pictures and sounds are loaded instead of the floor's. */

extern u16 g_region;
#include "rules.h"
extern s32 n_floor_prepare(void);
extern u16 n_stage_leave(void);
extern void n_number_draw_large(s32 number, u16 x, u16 y), n_gauge_draw_level(s32 tiles, u16 level), n_game_number_draw(s32 number, u16 x, u16 y, s32 look);
extern void n_score_insert(u16 place, GameState *game);
extern void *n_floor_choose(void);
extern __declspec(data) u16 g_big_letters[];
extern __declspec(data) u8 g_eliza_state, g_little_crystal_taken, g_alice_state;
extern __declspec(data) u16 g_floor_music[34];
extern __declspec(data) u16 *g_region_banks[4];
extern __declspec(data) FloorData *g_tower_floors[], g_tower_15b;
typedef struct { s32 pictures, cluts; u16 kind; } CreatureFiles;
extern __declspec(data) CreatureFiles g_enemy_files[8];
extern const char *disc_program(void);
extern u32 guest_load(const char *file);        /* port/host/guests.c */
extern s32 below_here(void), below_goal(void);  /* port/sdk/below.c */
extern FileLoad *below_choose(void);
extern void below_left(void), below_begin(void), below_numbers(void);
extern const SaturnFloor *below_floor(void);

#define FALLEN STORY_FLOOR_FALLEN
#define BOTTOM STORY_FLOOR_BOTTOM
#define PICTURES 0x80e80000u                    /* a place for the pictures of each of the eight kinds that a floor can have */
#define PICTURES_ROOM 0x20000

/* the Saturn's floor -> this version's region with the same file */
static const u8 regions[21] = {0x00, 0x01, 0x02, 0x06, 0x03, 0x07, 0x04, 0x08, 0x0a, 0x0b, 0x0d, 0x0e, 0x0f, 0x10, 0x12, 0x14, 0x16, 0x18, 0x1a, 0x1c, 0x1d};

s32 progress_region(s32 floor) { return 0x100 + regions[floor > 20 ? 20 : floor]; }

/* The number of the floor that is shown. */
s32 progress_number(void) {
    s32 n, region = g_region & 0xff;
    if ((g_region & 0xff00) != 0x100) {
        return region;
    }
    if (g_progress.flags & BOTTOM) {
        return region == 0x05 ? 7 : region == 0x11 ? 14 : region == 0x16 ? 17 : region == 0x18 ? 18 : 22;
    }
    if (g_progress.flags & FALLEN) {
        return region == 0x10 ? 13 : region == 0x15 ? 16 : region == 0x17 ? 17 : 21;
    }
    for (n = 20; n > 0 && regions[n] != region; n--) {
    }
    return n;
}

/* ---- what comes after a floor ---- */

u16 progress_leave(void) {
    s32 n, shaft = 0;
    if (g_game_flags & 0x2000 && rule(RULE_TOWER) && (g_progress.death_region & 0xff00) == 0x100) {
        g_progress.death_region = 0x100 + progress_number();       /* only its depth counts */
    }
    if (!rule(RULE_TOWER) || g_game_flags & 0x2000a000 || (g_region & 0xff00) != 0x100 || g_progress.flags & (BOTTOM | FALLEN)) {
        return n_stage_leave();                 /* from the shafts and the bottom it goes on as here */
    }
    n = progress_number() + 1;
    if (g_progress.tries == 0) {
        if (n == 7) {
            g_progress.flags |= BOTTOM;
            g_region = 0x105;
            return 0x400;
        }
    } else {
        shaft = n == 13 && !(g_eliza_state & 0x80) ? 0x110 : n == 16 && !(g_little_crystal_taken & 1) ? 0x115 : n == 17 && !(g_alice_state & 2) ? 0x117 : n == 21 ? 0x11f : 0;
    }
    if (shaft) {
        g_progress.flags |= FALLEN;
    }
    g_region = shaft ? shaft : progress_region(n);
    return 0x400;
}

/* ---- where the number is shown ---- */

/* Which floor is the lowest one: a bone tells it (this version's number -> the Saturn's). */
s32 progress_lowest(s32 number) {
    if (below_here()) {
        return below_goal();
    }
    if (!rule(RULE_TOWER)) {
        return number;
    }
    return number == 5 ? 7 : number == 17 ? 14 : number == 22 ? 17 : number == 24 ? 18 : 22;
}

extern s32 depth_draw_large(void), depth_draw_bag(void);
void progress_draw_large(s32 number, u16 x, u16 y) {
    if ((x == 0x1c && y == 2 && settings.cubits) || (x == 0x1f && y == 2 && depth_draw_large())) {       /* the 1 of 1F: port/sdk/depth.c */
        return;
    }
    n_number_draw_large(rule(RULE_TOWER) && x == 0x1f && y == 2 ? progress_number() : number, x, y);
}
void progress_draw_level(s32 tiles, u16 level) { n_gauge_draw_level(tiles, rule(RULE_TOWER) && tiles == (s32)g_big_letters ? progress_number() : level); }
extern s32 language_list;
void progress_draw(s32 number, u16 x, u16 y, s32 look) {
    if (language_list && (x == 39 || x == 40)) {
        x += 4;                                 /* (port/sdk/language.c) */
    }
    if (x == 11 && y == 1 && !look && depth_draw_bag()) {
        return;
    }
    n_game_number_draw(rule(RULE_TOWER) && x == 11 && y == 1 && !look ? progress_number() : number, x, y, look);
}

void progress_score(u16 place, GameState *game) {
    u16 region = game->region;
    if (game == &g_state && rule(RULE_TOWER) && (region & 0xff00) == 0x100) {
        game->region = 0x100 + progress_number();
    }
    n_score_insert(place, game);
    game->region = region;
}

/* ---- the creatures ---- */

/* For each creature from 1 to 24: its pictures among the disc's files, and which floor file has it. */
static const u8 files[27] = {0, 0x24, 0x26, 0x1a, 0x19, 0x1f, 0x23, 0x2a, 0x27, 0x1e, 0x22, 0x21, 0x1d, 0x17, 0x2b, 0x18, 0x2c, 0x28, 0x25, 0x29, 0x20, 0x2d, 0x1b, 0x1c, 0x1a, 0x1e, 0x25};
enum { BF03, BF05_0, BF09_2, BF12, BF12F, BF14, BF15_0, BF17, BF20_0, TURO, NONE };
static const struct { const char *file; u8 region; } houses[] = {{"BF03", 6}, {"BF05_0", 5}, {"BF09_2", 0x0c}, {"BF12", 0x0f}, {"BF12F", 0}, {"BF14", 0x12}, {"BF15_0", 0x13}, {"BF17", 0x18}, {"BF20_0", 0x1e}, {"TURO", 0xff}};
static const u8 homes[27] = {NONE, BF15_0, BF17, BF05_0, BF17, BF20_0, BF14, BF20_0, BF09_2, BF14, BF05_0, BF09_2, BF12, BF09_2, BF20_0, BF05_0, BF12, BF03, NONE, BF14, BF12F, BF12, BF17, BF05_0, BF05_0, TURO, TURO};

/* This version's region -> the number in its floor file's name, which the Saturn's floor has too; some come twice (BF05 and BF05_0). The Saturn's creatures on this version's way go by it. */
static const u8 files_of[32] = {0, 1, 2, 4, 6, 5, 3, 5, 7, 7, 8, 9, 9, 10, 11, 12, 13, 14, 14, 15, 15, 16, 16, 17, 17, 18, 18, 19, 19, 20, 20, 21};

enum { CURSEBRINGER = 43 };                     /* the Saturn's number; here 66 */
static u16 own_music[34], own_banks[39][4];
static s32 kept;
static FileLoad list[16];
static u32 here;                                /* the guests that are there: a bit each */
static u32 guests_at[NONE];

/* The Cursebringer's floor belongs to the way, not to the creatures: with this version's ones he comes to them as a guest. */
static SaturnFloor with_him;
static s32 he_comes(void) { return rule(RULE_TOWER) && (g_region & 0xff00) == 0x100 && !(g_progress.flags & (FALLEN | BOTTOM)) && progress_number() == 4; }

static const SaturnFloor *floor_there(void) {
    char name[12];
    s32 n = rule(RULE_TOWER) || (g_region & 0xff00) != 0x100 ? progress_number() : files_of[g_region & 0x1f];
    if (below_here()) {
        return below_floor();
    }
    if (!rule(RULE_ENEMIES)) {
        return he_comes() ? &with_him : 0;
    }
    if (g_progress.flags & FALLEN) {
        return saturn_floor(g_region == 0x110 ? "BF21_2" : g_region == 0x11f ? "BF21" : "BF21_3");
    }
    if ((g_region & 0xff00) != 0x100 || n < 1 || n > 20 || g_progress.flags & BOTTOM) {
        return 0;
    }
    name[0] = 'B';
    name[1] = 'F';
    name[2] = '0' + n / 10;
    name[3] = '0' + n % 10;
    name[4] = 0;
    return saturn_floor(name);
}

static s32 bank_of(s32 kind) { return kind == 22 ? 0x0f00 : kind >= 1 && kind <= 21 ? (0x0f + kind) << 8 : 0; }

/* The files of the floor that comes: its own pictures of creatures out, the Saturn's in. */
void *progress_choose(void) {
    FileLoad *from, *to = list;
    const SaturnFloor *f;
    s32 n, slot = 0, row;
    u32 had = 0;
    if (g_progress.unused_36 & 0x100) {         /* the last film's mark, which below_here puts away */
        g_progress.unused_36 &= ~0x100;
        g_progress.flags |= STORY_END_4;
    }
    below_begin();
    if (below_here()) {
        if (g_progress.flags & STORY_END_4) {
            g_progress.unused_36 |= 0x100;
            g_progress.flags &= ~STORY_END_4;
        }
        from = below_choose();
    } else {
        below_left();
        from = n_floor_choose();
    }
    if (!kept) {
        memcpy(own_music, g_floor_music, sizeof own_music);
        memcpy(own_banks, g_region_banks[1], sizeof own_banks);
        kept = 1;
    }
    memcpy(g_floor_music, own_music, sizeof own_music);
    memcpy(g_region_banks[1], own_banks, sizeof own_banks);
    if (rule(RULE_TOWER)) {
        for (n = 0; n < 21; n++) {
            g_floor_music[regions[n]] = saturn_16(0x0608b860 + 2 * n);
        }
        g_floor_music[31] = saturn_16(0x0608b860 + 2 * 21);
        g_floor_music[32] = saturn_16(0x0608b860 + 2 * 22);
    }
    f = floor_there();
    if (!f || !from) {
        return from;
    }
    if (f == &with_him) {                       /* whose pictures are loaded, that one is there */
        FileLoad *own;
        s32 kind;
        memset(&with_him, 0, sizeof with_him);
        for (own = from, n = 0; own->id != 0xffff; own++) {
            for (kind = 1; kind < 24 && !(own->packed == 1 && own->id == files[kind]); kind++) {
            }
            if (kind < 24) {
                with_him.kinds[n++] = kind;
            }
        }
        with_him.kinds[n] = CURSEBRINGER;
    }
    /* sounds: the first bank belongs to the place, the others to the creatures */
    row = below_here() ? 38 : g_region & 0xff;     /* (the dungeon's sounds: below_banks) */
    row = below_here() ? row : g_progress.flags & FALLEN ? (g_region == 0x115 ? 0x21 : 0x22) : row > 12 && row < 17 && !(g_game_flags & 0x400000) ? row + 22 : row;
    memset(g_region_banks[1] + row * 4 + 1, 0, 6);
    for (n = 0, to = list; f->kinds[n] && n < 24; n++) {
        s32 kind = f->kinds[n], same = kind == 24 ? 3 : kind == 25 ? 9 : kind == 26 ? 18 : kind, k;
        if (kind == CURSEBRINGER && he_comes()) {        /* he is on the Saturn's floor 4 too; the other people are the same in both versions */
            to->id = 0x64;
            to->packed = 1;
            to->dest = (void *)(PICTURES + PICTURES_ROOM * slot++);
            to++;
        }
        if (kind > 26) {
            continue;
        }
        for (k = 1; bank_of(same) && k < 4 && g_region_banks[1][row * 4 + k] != bank_of(same); k++) {
            if (!g_region_banks[1][row * 4 + k]) {
                g_region_banks[1][row * 4 + k] = bank_of(same);
                break;
            }
        }
        if (!(had & 1 << same)) {
            had |= 1 << same;
            to->id = files[same];
            to->packed = 1;
            to->dest = (void *)(PICTURES + PICTURES_ROOM * slot++);
            to++;
        }
    }
    {                                           /* the floor file first, as ever; the creatures' pictures here are 0x16 to 0x2d */
        FileLoad mine[16], *at = mine;
        s32 made = to - list;
        for (; from->id != 0xffff; from++) {
            if (from->packed == 1 && from->id >= 0x16 && from->id <= 0x2d) {
                continue;
            }
            *at = *from;
            if (from->packed == 1) {
                at->dest = (void *)(PICTURES + PICTURES_ROOM * slot++);
            }
            at++;
            if (at - mine == 2) {
                memcpy(at, list, made * sizeof *list);
                at += made;
            }
        }
        at->id = 0xffff;
        memcpy(list, mine, (at - mine + 1) * sizeof *list);
    }
    if (slot > 8) {
        host_log("region %x: %d kinds of pictures", g_region, slot);
    }
    return list;
}

/* The floor's file is there, and nothing of it is used yet: its creatures become the Saturn's. Rooms ask for people by their place in the floor's list (and some places lie behind
 * its counted ones), so the list keeps those: the Saturn's creatures take the places of the floor's own, and what is too much stands behind everything. */
enum { PLACES = 16 };
static SpawnEntry spawns[PLACES + 8], loads[16];
static u16 shares[PLACES + 9];

static s32 one_more;

static s32 creature_find(s32 kind, const SpawnEntry *own, s32 count, SpawnEntry *to) {
    s32 k, house;
    FloorData *floor;
    for (k = 0; k < count; k++) {
        if (own[k].kind == kind) {
            *to = own[k];
            return 1;
        }
    }
    house = kind < 27 ? homes[kind] : kind == 66 ? BF05_0 : NONE;
    if (house == NONE) {
        host_log("no home for creature %d", kind);
        return 0;
    }
    if (!(here & 1 << house)) {
        guests_at[house] = guest_load(houses[house].file);
        here |= 1 << house;
    }
    if (guests_at[house]) {
        floor = (FloorData *)((u32)(houses[house].region ? g_tower_floors[houses[house].region == 0xff ? 0 : houses[house].region] : &g_tower_15b) - 0x8010e000 + guests_at[house]);
        for (k = 0; k < floor->spawn_count; k++) {
            if (floor->spawns[k].kind == kind) {
                *to = floor->spawns[k];
                return 1;
            }
        }
    }
    host_log("creature %d is not in %s", kind, houses[house].file);
    return 0;
}

static s32 creatures_come(const SaturnFloor *f, SpawnEntry *own, s32 count) {
    SpawnEntry one;
    s32 n, k, load = 0, place = 0, more = PLACES, last = -1;
    one_more = 0;
    here = 0;                                   /* fresh guests for each floor: they keep things in their files */
    memcpy(spawns, own, PLACES * sizeof *own);
    memset(shares, 0, sizeof shares);
    if (below_here()) {                         /* this version's lessons have others; nothing there asks for a place in the list */
        for (n = 0; f->kinds[n] && n < 8 && creature_find(f->kinds[n], own, 0, &spawns[n]); n++) {
            loads[n] = spawns[n];
        }
        return n;
    }
    for (n = count; n < PLACES; n++) {          /* is there anything behind the counted ones? */
        if (own[n].kind < 1 || own[n].kind > 79 || (u32)own[n].create - 0x8010e000 >= 0x33800 || (u32)own[n].files - 0x8010e000 >= 0x33800) {
            spawns[n].kind = 0xff;
            spawns[n].create = 0;
        }
    }
    for (n = 0; f->kinds[n] && n < 24; n++) {
        if (f->kinds[n] > 26 || !creature_find(f->kinds[n], own, count, &one)) {
            continue;
        }
        while (place < count && own[place].kind >= 50) {
            place++;
        }
        k = place < count ? place++ : more++;
        if (k == PLACES + 8) {
            break;
        }
        spawns[k] = loads[load++] = one;
        shares[k] = f->shares[n];
        last = k;
    }
    for (n = 0; f->kinds[n] && n < 24; n++) {
        if (f->kinds[n] == CURSEBRINGER && he_comes() && spawns[count].kind == 0xff && creature_find(66, own, count, &one)) {
            spawns[count] = loads[load++] = one;
            one_more = 1;
        }
    }
    for (k = 0; k < count; k++) {
        if (own[k].kind >= 50) {
            loads[load++] = own[k];
        } else if (k >= place && last >= 0) {   /* the Saturn has fewer kinds: one of them again, but not by chance */
            spawns[k] = spawns[last];
        }
    }
    g_floor->enemy_shares = shares;
    return load;
}

extern void rules_floor(void);
s32 progress_prepare(void) {
    const SaturnFloor *f = floor_there();
    SpawnEntry *own = g_floor->spawns;
    s32 result, n, count = own ? g_floor->spawn_count : 0;
    if (rule(RULE_FLOORS) || rule(RULE_ENEMIES)) {
        rules_floor();
    }
    if (f == &with_him && own) {
        s32 k;
        memset(&with_him, 0, sizeof with_him);
        for (n = k = 0; k < count && k < 16; k++) {
            if (own[k].kind < 27) {
                with_him.kinds[n] = own[k].kind;
                with_him.shares[n++] = g_floor->enemy_shares[k];
            }
        }
        with_him.kinds[n] = CURSEBRINGER;
    }
    if (below_here() && g_region - 0x200 >= below_goal()) {
        below_numbers();
    }
    if (!f || !own || below_here() && g_region - 0x200 >= below_goal()) {
        return n_floor_prepare();
    }
    g_floor->spawn_count = creatures_come(f, own, count);
    g_floor->spawns = loads;                    /* in the order of their files */
    result = n_floor_prepare();
    g_floor->spawns = spawns;
    g_floor->spawn_count = count + one_more;
    if (below_here()) {
        for (n = 0; f->kinds[n]; n++) {
        }
        g_floor->spawn_count = n;
        below_numbers();
    }
    for (n = 0; n < 8 && g_enemy_files[n].pictures; n++) {
        s32 by = PICTURES + PICTURES_ROOM * n - g_enemy_files[n].pictures;
        g_enemy_files[n].pictures += by;
        g_enemy_files[n].cluts += by;
    }
    return result;
}
