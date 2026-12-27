#include "types.h"
#include "globals.h"
#include "creature.h"
#include "item.h"
#include "saves.h"
#include "story.h"
#include "rooms.h"
extern u16 g_region;
#include "../host/host.h"
#include "../text/saturn.h"
#include "rules.h"
/* The rulesets. A game begins with one of them and keeps it in g_progress.unused_36, which nothing else uses (it lies in the saved game): 0 = this version's, 1 = the Saturn's, and with bit 1 a
 * mix of both, which has a bit for each difference (2 to 7, then 9 to 14; 0x100 is the last film's mark, port/sdk/progress.c). Each place asks for its own difference with rule().
 * Everything the Saturn has in tables is read from the player's disc and written over this version's tables, or these are put back.
 * So far: values of the player and the creatures, how likely items are, how large floors are, how many creatures and items, how soon new ones come. */
#define RULES g_progress.unused_36
enum { STATS = 0x0608cc78, FIRST = 0x0608cc48, POWERS = 0x06090fa8, ITEMS = 0x06095b58, KINDS = 0x06095bf8 };

extern EnemyStats g_enemy_stats[49];
extern u16 g_first_values[24], g_kind_counts[13];
extern u16 *g_kind_chances[4];
extern ItemInfo *g_item_infos[14];
extern s32 n_game_item_level(void);
extern int menu_ask(const char *title, const char *const *names, const char *const *helps, int count);
extern const char *disc_program(void);
extern s32 progress_number(void);
extern void below_new_game(void);
extern u16 g_floor_music[];
extern u16 g_enemy_powers[];                    /* counted from one place before */

static EnemyStats own_stats[26];
static u16 own_first[24], own_powers[40];
static s32 kept, told;

#define MIXED 2
#define BIT(which) ((which) < 6 ? 4 << (which) : 0x200 << ((which) - 6))
static s32 rules_have(s32 which) { return (RULES & 0xff) == 1 || (RULES & MIXED && RULES & BIT(which)); }
s32 rule(s32 which) { return rules_have(which) && saturn_there(); }
s32 rules_kind(u16 kept) { return kept & MIXED ? RULESET_CUSTOM : (kept & 0xff) == 1; }
static u16 rules_from(s32 mix) {                /* a bit for each difference, from 1 on */
    s32 n, to = MIXED;
    if (mix == 0 || mix == RULES_ALL) {
        return mix != 0;
    }
    for (n = 0; n < RULE_COUNT; n++) {
        to |= mix & 1 << n ? BIT(n) : 0;
    }
    return to;
}

/* The Saturn has five items more, so numbers behind them are one or two higher there. */
static s32 item_there(s32 kind, s32 n) {        /* this version's number (0 = the first) -> the Saturn's */
    return n + (kind == 4 && n >= 13) + (kind == 10 && n >= 15) + (kind == 12 && n >= 14) + (kind == 12 && n >= 15) + (kind == 13 && n >= 18);
}

static u16 item_here(u16 id) {
    s32 kind = id >> 8, n;
    for (n = 0; kind && n < 40; n++) {
        if (item_there(kind, n) == (id & 0xff) - 1) {
            return kind << 8 | (n + 1);
        }
    }
    return id;
}

u16 rules_item(u16 id) { return item_here(id); }

static void first_values(void) {
    s32 n;
    u16 v[24];
    for (n = 0; n < 24; n++) {
        v[n] = saturn_16(FIRST + 2 * n);
    }
    for (n = 0; n < 24; n++) {
        g_first_values[n] = n >= 2 && n < 6 ? v[n ^ 1] : n == 18 || n == 19 ? (v[n] >> 8 | v[n] << 8) : v[n];     /* two of 32 bits, then two pairs of bytes */
    }
}

static void creatures(void) {
    /* which of the Saturn's list each of these is; -1 = empty here */
    static const s8 power[39] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, -1, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, -1, 24, 25, 26, -1, 27, 28, 29, 30, 31, -1, 32, 33, 34};
    s32 n, k;
    for (n = 0; n < 26; n++) {
        u32 at = STATS + 40 * n;
        u16 *to = (u16 *)&g_enemy_stats[n];
        for (k = 0; k < 15; k++) {
            to[k] = saturn_16(at + 2 * k);
        }
        for (k = 0; k < 3; k++) {
            g_enemy_stats[n].drops[k] = item_here(g_enemy_stats[n].drops[k]);
        }
        for (k = 0; k < 10; k++) {
            ((u8 *)&to[15])[k] = saturn_16(at + 30 + (k & ~1)) >> (k & 1 ? 0 : 8);
        }
    }
    for (n = 0; n < 39; n++) {
        if (power[n] >= 0) {
            g_enemy_powers[n + 1] = saturn_16(POWERS + 2 * power[n]);
        }
    }
}

/* GAME.BIN's tables: fresh from the disc whenever a game begins. */
static void items(void) {
    static const u8 counts[14] = {29, 1, 19, 13, 3, 4, 27, 25, 22, 24, 22, 23, 23, 7};
    s32 kind, n, k;
    for (kind = 1; kind <= 14; kind++) {
        for (n = 0; n < counts[kind - 1]; n++) {
            ItemInfo *info = item_info(kind << 8 | (n + 1));
            u32 at = saturn_32(ITEMS + 4 * (kind - 1)) + 20 * item_there(kind, n), chances = saturn_32(at + 4), values = saturn_32(at + 16);
            for (k = 0; info->chances && chances && k < 8; k++) {
                info->chances[k] = saturn_16(chances + 2 * k);
            }
            if (kind == 3 && info->values && values) {
                info->values[4] = saturn_16(values + 8);        /* how often a coat sticks: one other number */
            }
            if (kind == 1 && info->values && values) {
                info->values[6] = saturn_16(values + 12);       /* the same for swords: nine other numbers */
            }
        }
    }
    for (k = 0; k < 4; k++) {
        for (n = 0; n < 13; n++) {
            g_kind_chances[k][n] = saturn_16(saturn_32(KINDS + 4 * k) + 2 * n);
        }
    }
}

static void apply(void) {
    if (!kept) {
        memcpy(own_stats, g_enemy_stats, sizeof own_stats);
        memcpy(own_first, g_first_values, sizeof own_first);
        memcpy(own_powers, &g_enemy_powers[1], sizeof own_powers);
        kept = 1;
    }
    memcpy(g_enemy_stats, own_stats, sizeof own_stats);
    memcpy(g_first_values, own_first, sizeof own_first);
    memcpy(&g_enemy_powers[1], own_powers, sizeof own_powers);
    if (rule(RULE_HP)) {
        first_values();
    }
    if (rule(RULE_STATS)) {
        creatures();
    }
    if (rule(RULE_ITEMS)) {
        items();
    }
}

/* Is there something to choose? (port/sdk/ruleset.c) */
extern s32 rules_picked;
s32 rules_asks(void) { return saturn_there() && (options.rules < 0 || options.rules == 2) && (!options.frames || options.rules == 2); }

/* A game begins (how = 0x100: a new one) or goes on. The program with the items' tables has just been loaded. */
void rules_begin(s32 how) {
    static const char *const ok[] = {"Continue"};
    static const char *const missing[] = {"This save uses Saturn rules. PS1 rules apply until the Saturn disc is set under System."};
    if (how == 0x100) {
        below_new_game();
        RULES = options.rules >= 16 ? rules_from(options.rules - 16) : options.rules == 0 || options.rules == 1 ? options.rules : rules_picked > 0 ? rules_from(rules_picked) : 0;
        rules_picked = -1;
    }
    told = 0;
    if (rules_kind(RULES) && !saturn_there() && !options.frames) {
        menu_ask("Saturn Disc Missing", ok, missing, 1);
    }
    apply();
}

s32 rules_item_level(void) {
    if (!rule(RULE_TOWER)) {                    /* goes by the floor's number */
        return n_game_item_level();
    }
    return g_progress.tries == 0 ? 0 : progress_number() <= 6 ? 1 : progress_number() <= 12 ? 2 : 3;
}

/* A floor's numbers, before anything of it is used. Its file has just been loaded, so nothing has to be put back. */
void rules_floor(void) {
    const SaturnFloor *f;
    char name[12];
    s32 n;
    if ((g_region & 0xff00) != 0x100 || g_progress.flags & STORY_FLOOR_BOTTOM) {
        return;
    }
    for (n = 0; n < 11 && (name[n] = disc_program()[n]) && name[n] != '.'; n++) {
    }
    name[n] = 0;
    f = saturn_floor(name);
    for (n = 0; !f && name[n]; n++) {           /* BF06_0 is BF06 for the first time */
        name[n] = name[n] == '_' ? 0 : name[n];
    }
    f = f ? f : saturn_floor(name);
    if (options.warp || options.region >= 0 || !f) {
        host_log("%d: Saturn rules on %s: %s", video_blanks(), name, f ? "yes" : "none");
    }
    if (!f) {
        return;
    }
    if (rule(RULE_FLOORS)) {
        g_floor->plans = f->has_plans ? (u16 *)f->plans : g_floor->plans;
        g_floor->enemy_counts = f->has_enemies ? (void *)f->enemies : g_floor->enemy_counts;
        g_floor->item_counts = f->has_items ? (void *)f->items : g_floor->item_counts;
        g_floor->spawn_times = f->has_times ? (u16 *)f->times : g_floor->spawn_times;
    }
    if (g_region == 0x100 && rule(RULE_ENEMIES)) {
        g_floor->enemy_shares = (u16 *)f->shares;       /* the same creatures there */
    }
}

extern s32 VSync(s32 mode);
void ask_wait(void) { VSync(0); }

/* For tests: what a floor has and what it came from. */
void rules_log(void) {
    s32 n, enemies = 0, things = 0, rooms = 0;
    for (n = 1; n < 65; n++) {
        if (options.warp && g_actors[n].update && n < 15) {
            host_log("actor %d: kind %d model %x at %x %x", n, actor_kind(&g_actors[n]), (u32)g_actors[n].model, g_actors[n].x, g_actors[n].z);
        }
        if (g_actors[n].update && g_actors[n].model) {
            enemies += n < 15;
            things += n >= 15;
            if (options.warp && n >= 15) {
                host_log("item %x flags %x at %x %x", actor_info(&g_actors[n])->item.id, actor_info(&g_actors[n])->item.flags, g_actors[n].x, g_actors[n].z);
            }
        }
    }
    for (n = 0; n < 64; n++) {
        rooms += (n == 0 || 1) && g_room_map[n] != 0xff;
    }
    host_log("region %x (%d) flags %x music %x: %d creatures, %d things, %d pieces of rooms; hp %d, kind 18: %d %d %d drops %x", g_region, progress_number(), g_progress.flags, g_floor_music[g_region & 0x1f], enemies, things, rooms, g_hp, g_enemy_stats[17].hp, g_enemy_stats[17].defence,
        g_enemy_stats[17].experience, g_enemy_stats[17].drops[0]);
}

extern void collector_comes(void);
/* The Collector came to the town with the PlayStation version. */
#define COLLECTOR(n) \
    Actor *(*before_collector_##n##_make)(void); \
    Actor *restored_collector_##n(void) { collector_comes(); return rule(RULE_COLLECTOR) ? 0 : before_collector_##n##_make(); }
/* So did the Archangel who stands in the player's way at the very beginning: he sends one to the east, to the distorted ones. */
Actor *(*before_archangel_5_make)(void);
Actor *restored_archangel_5(void) { return rule(RULE_ARCHANGEL) ? 0 : before_archangel_5_make(); }
COLLECTOR(1) COLLECTOR(2) COLLECTOR(3) COLLECTOR(4) COLLECTOR(5) COLLECTOR(6) COLLECTOR(7) COLLECTOR(8) COLLECTOR(9)
