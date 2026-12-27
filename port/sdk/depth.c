#include "types.h"
#include "globals.h"
#include "creature.h"
#include "story.h"
#include "../host/controls.h"
#include "../host/settings.h"
#include "signs.h"
extern int text_is_english(void);
int disc_find(const char *name, unsigned *sector, unsigned *size);
void disc_read(unsigned sector, unsigned count, void *to);
/* Two things of the remake, as options.
 *
 * The depth in cubits instead of the number of the floor, as in the remake: 0 in the room where one enters the tower ("1F"), then 100 more for each floor, shown as -100 and so on, for they lie
 * below the ground. The place of the Absolute God is no floor and has -99999; so the bottoms of the first two descents are at 400 and 1600, as there (and as the Archangel says). In the picture the level stays in its ring and the depth stands below HP and VT, and it counts on when a floor is left.
 *
 * The map over the running game: the button turns it on and off, where the game shows it only while the button is held, and stands still. */

#include "rules.h"
extern s32 progress_number(void);
extern u16 g_region;
#define FLOOR (g_region & 0xff)

#define AT_THE_BOTTOM 99999
#define IN_THE_TOWER ((g_region & 0xff00) == 0x100)
static s32 depth_now(void) { return IN_THE_TOWER && g_progress.flags & STORY_FLOOR_BOTTOM ? AT_THE_BOTTOM : (rule(RULE_TOWER) ? progress_number() : FLOOR) * 100; }
/* floor: the number of the lowest one, that is, of the Absolute God's place in the tower */
s32 depth_of_lowest(s32 floor) { return (floor - IN_THE_TOWER) * 100; }
/* What is said of cubits is true: they are shown, and the bottom is where the remake has it. */
int depth_as_remake(void) { return settings.cubits && !rule(RULE_TOWER); }

/* ---- the word: its small letters are among the pictures of the bag, but for a T with an edge all around ---- */

#define BAG_PICTURES ((u8 *)0x801ad800)         /* ETC/ITMWIN.BIN */
static u16 word[6] = {0x62, 0x74, 0x61, 0x68, 0xab, 0x72};     /* C U B I T S */
#define BAG_MINUS_TALL 0xac                     /* 0xab and 0xac are empty in the file */

/* Our own ones, drawn as the game's: # = the edge, o = the letter's darker side. */
static const char letter_t[] = "########" "#1oooo1#" "###1o###" "..#1o#.." "..#1o#.." "..#1o#.." "..#1o#.." "..####..",
    minus[] = "........" "........" "........" ".######." ".#1111#." ".######." "........" "........",
    minus_tall[] = ".######." "#o1111o#" "#o1111o#" ".######." "........" "........" "........" "........",
    minus_large[] = "........" "........" "..######" "..#o1111" "..#11111" "..#o1111" "..######" "........" "........" "........" "######.." "1111o#.." "11111#.." "1111o#.." "######.." "........";

static void sign_put(u8 *to, const char *sign, s32 tiles) {
    s32 i;
    for (i = 0; i < tiles * 32; i++) {
        s32 k, two = 0;
        for (k = 0; k < 2; k++) {
            char c = sign[i * 2 + k];
            two |= (c == '1' ? 1 : c == 'o' ? 2 : c == '#' ? 3 : 0) << k * 4;
        }
        to[i] = two;
    }
}

/* Puts them into six empty tiles of another picture, and the small minus into one if it is wanted. colors: what the letters' three colors are there. */
static void word_copy(u8 *pictures, s32 first, s32 below, const u8 colors[4]) {
    static u8 file[2 * 2048];                   /* from the disc: before the first floor the bag's pictures are not in their place yet */
    static u8 small[7][32];
    s32 n, i;
    u32 sector, size;
    if (!file[word[0] * 32 + 4] && disc_find("\\ETC\\ITMWIN.BIN;1", &sector, &size)) {
        disc_read(sector, 2, file);
        for (n = 0; n < 6; n++) {
            for (i = 0; i < 32; i++) {
                small[n][i] = word[n] * 32 + i < sizeof file ? file[word[n] * 32 + i] : 0;
            }
        }
        sign_put(small[4], letter_t, 1);
        sign_put(small[6], minus, 1);
    }
    sign_put(BAG_PICTURES + word[4] * 32, letter_t, 1);
    sign_put(BAG_PICTURES + BAG_MINUS_TALL * 32, minus_tall, 1);
    for (n = 0; n < (below ? 7 : 6); n++) {
        const u8 *from = small[n];
        u8 *to = pictures + (n < 6 ? first + n : below) * 32;
        for (i = 0; i < 32; i++) {
            to[i] = colors[from[i] >> 4 & 3] << 4 | colors[from[i] & 3];
        }
    }
}

/* ---- the gauges ---- */

#define GAUGE_MAP ((u16 *)0x801d7800)
#define GAUGE_PICTURES ((u8 *)0x801a9800)       /* ETC/GAUGE.BIN; 0x19a to 0x19f are empty, 0x18a to 0x18f too; 0x1a0 is the bars' */
#define WORD_AT 0x19a
#define GAUGE_MINUS 0x18f
#define ROW 0x180                               /* below VT */
extern void n_gauge_draw_all(void), n_gauge_update(void), bars_draw_picture(void);
extern __declspec(data) u16 g_gauge_digit_tiles[];
extern u16 g_gauge_time, g_gauge_state;
static s32 shown = -1;                          /* the number that stands there; -1 = none */

static void depth_draw(s32 number) {
    u16 *map = GAUGE_MAP + ROW + 9;             /* below the H of HP */
    s32 n, rest = number, end = number == AT_THE_BOTTOM ? 5 : 4;
    if (number == shown) {
        return;
    }
    for (n = 0; n < 13; n++) {
        map[n] = 0x400;
    }
    if (number >= 0) {
        for (n = end; !rest && n == end || rest; n--) {
            map[n] = 0x2400 + g_gauge_digit_tiles[rest % 10];
            rest /= 10;
        }
        if (number) {
            map[n] = 0x2400 + GAUGE_MINUS;
        }
        for (n = 0; n < 6; n++) {
            map[end + 2 + n] = 0x2400 + WORD_AT + n;
        }
    }
    shown = number;
    bars_draw_picture();
}

void depth_gauge_draw_all(void) {
    static const u8 colors[4] = {0, 1, 4, 7};
    word_copy(GAUGE_PICTURES, WORD_AT, GAUGE_MINUS, colors);
    n_gauge_draw_all();
    shown = -1;
}

void depth_gauge_update(void) {
    static s32 last;                            /* where the player was before this floor */
    s32 is = settings.cubits && (IN_THE_TOWER || FLOOR && FLOOR < 101), to = is ? depth_now() : 0;
    if (is) {
        last = shown < 0 && (last > to || last < to - 100) ? to : last;
        last += last < to ? to - last < 3 || to == AT_THE_BOTTOM ? to - last : 3 : last > to ? to - last : 0;
        /* the ring does not turn over to the floor, or turns back */
        if (g_gauge_state & 0x40 && !(g_gauge_state & 0x80)) {
            g_gauge_state |= 0x80;
        } else if (!(g_gauge_state & 0xc0)) {
            g_gauge_time = 60;
        }
    } else if (!g_region) {
        last = 0;
    }
    depth_draw(is ? last : -1);
    n_gauge_update();
}

/* ---- the screen between two floors ---- */

#define CARD_PICTURES ((u8 *)0x801b1800)        /* ETC/CHUDAN.BIN; 0x10a to 0x10f are empty, 0x12a to 0x12f too; its map begins at 0x130 */
#define CARD_WORD 0x12a
#define CARD_MINUS 0x10a
extern void n_card_status_draw(void), n_tiles_draw(u16 *tiles, u16 color, s32 w, u16 h, u16 x, u16 y);
extern __declspec(data) u16 g_card_label_floor[], g_card_label_first[], g_card_label_change[], g_card_label_town[], g_card_label_300[], g_digits_large[10][6];
s32 depth_draw_large(void);

/* The names of three places are Japanese pictures there. In English ours take the tiles of those; only one is ever to be seen. */
static const struct { u16 *label; const char *sign; s32 wide; } places[3] = {
    {g_card_label_town, sign_outer, (sizeof sign_outer - 1) / 32 / 8}, {g_card_label_300, sign_laboratory, (sizeof sign_laboratory - 1) / 32 / 8}, {g_card_label_change, sign_bottom, (sizeof sign_bottom - 1) / 32 / 8},
};
static const u16 place_tiles[5][2] = {{208, 256}, {256, 266}, {272, 282}, {288, 298}};     /* from, until: only these pictures use them */
#define PLACE_MIDDLE 34                         /* where the Japanese ones have their middle, about */

static s32 place_draw(u16 *label) {
    static u16 map[4 * 24];
    s32 n, i, k, x, y, part = 0, tile = place_tiles[0][0];
    for (n = 0; n < 3 && places[n].label != label; n++) {
    }
    if (n == 3 || !text_is_english()) {
        return 0;
    }
    for (y = 0; y < 4; y++) {
        for (x = 0; x < places[n].wide; x++) {
            const char *from = places[n].sign + (y * 8 * places[n].wide + x) * 8;
            u8 *to = CARD_PICTURES + tile * 32, any = 0;
            for (i = 0; i < 64; i++) {
                any |= from[i / 8 * places[n].wide * 8 + i % 8] - '0';
            }
            map[y * places[n].wide + x] = any && tile ? tile : 0;
            if (!any || !tile) {
                continue;
            }
            for (i = 0; i < 32; i++) {
                const char *two = from + i / 4 * places[n].wide * 8 + i % 4 * 2;
                to[i] = two[0] - '0' | (two[1] - '0') << 4;
            }
            tile++;
            if (tile == place_tiles[part][1]) {
                tile = place_tiles[++part][0];
            }
        }
    }
    k = PLACE_MIDDLE - places[n].wide / 2;
    k = k + places[n].wide > 44 ? 44 - places[n].wide : k;
    vram_copy(0x25e08000, CARD_PICTURES, 0x2600);
    n_tiles_draw(map, 0x1000, places[n].wide, 4, k, 2);
    return 1;
}

/* What was drawn over comes back from the disc, for the player may have changed the language. */
static void places_back(void) {
    static u8 file[6 * 2048];
    u32 sector, size;
    s32 n;
    if (!file[208 * 32 + 16] && !file[256 * 32 + 16] && disc_find("\\ETC\\CHUDAN.BIN;1", &sector, &size)) {
        disc_read(sector, 6, file);
    }
    for (n = 0; place_tiles[n][0]; n++) {
        memcpy(CARD_PICTURES + place_tiles[n][0] * 32, file + place_tiles[n][0] * 32, (place_tiles[n][1] - place_tiles[n][0]) * 32);
    }
}

void depth_card_status_draw(void) {
    static const u8 colors[4] = {0, 1, 2, 3};
    word_copy(CARD_PICTURES, CARD_WORD, 0, colors);
    sign_put(CARD_PICTURES + CARD_MINUS * 32, minus_large, 2);
    places_back();
    n_card_status_draw();
}

void depth_tiles_draw(u16 *tiles, u16 color, s32 w, u16 h, u16 x, u16 y) {
    if (settings.cubits && tiles == g_card_label_floor) {       /* "BF" */
        return;
    }
    if (place_draw(tiles)) {
        return;
    }
    if (settings.cubits && tiles == g_card_label_first) {       /* "F" of 1F */
        depth_draw_large();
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
    if (number > 0) {
        name[0] = CARD_MINUS;
        name[1] = CARD_MINUS + 1;
        n_tiles_draw(name, 0x1000, 2, 1, x - 2, 3);
    }
    for (n = 10000; n; n /= 10) {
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
    static u16 below[2] = {0, BAG_MINUS_TALL};
    s32 number = depth_now(), n, x = 3;
    if (!settings.cubits) {
        return 0;
    }
    if (number > 0) {
        n_game_label_draw(below, x++, 1, 1, 2);
    }
    for (n = 10000; n; n /= 10) {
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
extern void quick_update(Actor *player);          /* quick.c */
static s32 map_on;

void map_player_update(Actor *self, Actor *other) {
    if (settings.map_live && !(self->flags & 0x1000) && !g_task && !(g_game_flags & 2) && g_pad.pressed & g_button_map && !(g_pad.pressed & g_button_bag)) {
        g_pad.pressed &= ~g_button_map;
        map_on = !map_on;
    }
    quick_update(self);
    n_player_update(self, other);
}

/* While the button is held: the controls are those of the running game, or the button would count as let go (port/host/controls.c). */
void map_wait_release(void) {
    Moves m;
    controls_doing(DOING_PLAY, g_state.buttons);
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
