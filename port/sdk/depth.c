#include "types.h"
#include "globals.h"
#include "creature.h"
#include "story.h"
#include "../host/controls.h"
#include "../host/settings.h"
/* Two things of the remake, as options.
 *
 * The depth in cubits instead of the number of the floor. The remake counts 100 for each floor; here the first floor is 0, so that the bottoms of the first two descents are at 400 and
 * 1600 cubits, as there (and as the Archangel says). In the picture the level stays in its ring and the depth stands below HP and VT, and it counts on when a floor is left.
 *
 * The map over the running game: the button turns it on and off, where the game shows it only while the button is held, and stands still. */

extern s32 rules_saturn(void), progress_number(void);
extern u16 g_region;
#define FLOOR (g_region & 0xff)

s32 depth_cubits_of(s32 floor) { return (floor - 1) * 100; }
static s32 depth_now(void) { return depth_cubits_of(rules_saturn() ? progress_number() : FLOOR); }
/* What is said of cubits is true: they are shown, and the bottom is where the remake has it. */
int depth_as_remake(void) { return settings.cubits && !rules_saturn(); }

/* ---- the word: its small letters are among the pictures of the bag ---- */

#define BAG_PICTURES ((u8 *)0x801ad800)         /* ETC/ITMWIN.BIN */
static u16 word[6] = {0x62, 0x74, 0x61, 0x68, 0x73, 0x72};     /* C U B I T S */

/* Puts them into six empty tiles of another picture. colors: what the letters' three colors are there. */
static void word_copy(u8 *pictures, s32 first, const u8 colors[4]) {
    s32 n, i;
    for (n = 0; n < 6; n++) {
        const u8 *from = BAG_PICTURES + word[n] * 32;
        u8 *to = pictures + (first + n) * 32;
        for (i = 0; i < 32; i++) {
            to[i] = colors[from[i] >> 4 & 3] << 4 | colors[from[i] & 3];
        }
    }
}

/* ---- the gauges ---- */

#define GAUGE_MAP ((u16 *)0x801d7800)
#define GAUGE_PICTURES ((u8 *)0x801a9800)       /* ETC/GAUGE.BIN; 0x19a to 0x19f are empty */
#define WORD_AT 0x19a
#define ROW 0x180                               /* below VT */
extern void n_gauge_draw_all(void), n_gauge_update(void), bars_draw_picture(void);
extern __declspec(data) u16 g_gauge_digit_tiles[];
extern u16 g_gauge_time, g_gauge_state;
static s32 shown = -1;                          /* the number that stands there; -1 = none */

static void depth_draw(s32 number) {
    u16 *map = GAUGE_MAP + ROW + 9;
    s32 n, rest = number;
    if (number == shown) {
        return;
    }
    for (n = 3; n >= 0; n--) {
        map[n] = number < 0 || (!rest && n < 3) ? 0x400 : 0x2400 + g_gauge_digit_tiles[rest % 10];
        rest /= 10;
    }
    for (n = 0; n < 6; n++) {
        map[5 + n] = number < 0 ? 0x400 : 0x2400 + WORD_AT + n;
    }
    shown = number;
    bars_draw_picture();
}

void depth_gauge_draw_all(void) {
    static const u8 colors[4] = {0, 1, 4, 7};
    word_copy(GAUGE_PICTURES, WORD_AT, colors);
    n_gauge_draw_all();
    shown = -1;
}

void depth_gauge_update(void) {
    static s32 last;                            /* where the player was before this floor */
    s32 is = settings.cubits && FLOOR && FLOOR < 101, to = is ? depth_now() : 0;
    if (is) {
        last = shown < 0 && (last > to || last < to - 100) ? to : last;
        last += last < to ? to - last < 3 ? to - last : 3 : last > to ? to - last : 0;
        /* the ring does not turn over to the floor, or turns back */
        if (g_gauge_state & 0x40 && !(g_gauge_state & 0x80)) {
            g_gauge_state |= 0x80;
        } else if (!(g_gauge_state & 0xc0)) {
            g_gauge_time = 60;
        }
    } else if (!FLOOR) {
        last = 0;
    }
    depth_draw(is ? last : -1);
    n_gauge_update();
}

/* ---- the screen between two floors ---- */

#define CARD_PICTURES ((u8 *)0x801b1800)        /* ETC/CHUDAN.BIN; 0x10a to 0x10f are empty */
#define CARD_WORD 0x10a
extern void n_card_status_draw(void), n_tiles_draw(u16 *tiles, u16 color, s32 w, u16 h, u16 x, u16 y);
extern __declspec(data) u16 g_card_label_floor[], g_digits_large[10][6];

void depth_card_status_draw(void) {
    static const u8 colors[4] = {0, 1, 2, 3};
    word_copy(CARD_PICTURES, CARD_WORD, colors);
    n_card_status_draw();
}

void depth_tiles_draw(u16 *tiles, u16 color, s32 w, u16 h, u16 x, u16 y) {
    if (settings.cubits && tiles == g_card_label_floor) {       /* "BF" */
        return;
    }
    n_tiles_draw(tiles, color, w, h, x, y);
}

/* 1 = it has been drawn */
s32 depth_draw_large(void) {
    s32 number = depth_now(), n, x = 0x1a;
    u16 name[6];
    if (!settings.cubits) {
        return 0;
    }
    for (n = 1000; n; n /= 10) {
        if (number >= n || n == 1) {
            n_tiles_draw(g_digits_large[number / n % 10], 0x1000, 2, 3, x, 2);
            x += 2;
        }
    }
    for (n = 0; n < 6; n++) {
        name[n] = CARD_WORD + n;
    }
    n_tiles_draw(name, 0x1000, 6, 1, x + 1, 4);
    return 1;
}

/* ---- the bag ---- */

extern void n_game_label_draw(u16 *label, u16 x, u16 y, u16 width, u16 look);
extern __declspec(data) u16 g_label_floor[], g_digits_tall[10][2];
s32 depth_is_label(u16 *label) { return settings.cubits && label == g_label_floor; }

s32 depth_draw_bag(void) {
    s32 number = depth_now(), n, x = 3;
    if (!settings.cubits) {
        return 0;
    }
    for (n = 1000; n; n /= 10) {
        if (number >= n || n == 1) {
            n_game_label_draw(g_digits_tall[number / n % 10], x++, 1, 1, 2);
        }
    }
    n_game_label_draw(word, x + 1, 2, 6, 1);
    return 1;
}

/* ---- the map ---- */

extern u16 g_map_kind;                          /* 2 = the large one */
extern __declspec(data) u16 g_button_map, g_button_bag;
extern __declspec(data) s32 g_game_flags;
extern __declspec(data) Pad g_pad;
extern __declspec(data) void *g_task, *g_script;
extern void n_player_update(Actor *self, Actor *other), n_menu_wait_release(void), map_draw(void);
static s32 map_on;

void map_player_update(Actor *self, Actor *other) {
    if (settings.map_live && !(self->flags & 0x1000) && !g_task && !(g_game_flags & 2) && g_pad.pressed & g_button_map && !(g_pad.pressed & g_button_bag)) {
        g_pad.pressed &= ~g_button_map;
        map_on = !map_on;
    }
    n_player_update(self, other);
}

/* While the button is held: the controls are those of the running game, or the button would count as let go (port/host/controls.c). */
void map_wait_release(void) {
    Moves m;
    controls_doing(DOING_PLAY, g_state.buttons[0], g_button_map);
    controls_still();
    controls_moves(&m);                         /* where the mouse has gone meanwhile does not matter */
    n_menu_wait_release();
}

/* The end of every picture of the world. */
void map_live(void) {
    if (map_on && settings.map_live && !g_task && !g_script && !g_map_kind && !(g_player.flags & 0x1000)) {
        g_map_kind = 2;
        map_draw();
        g_map_kind = 0;
    }
}
