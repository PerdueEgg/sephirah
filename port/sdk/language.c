#include "types.h"
#include "globals.h"
#include "item.h"
#include "main.h"
#include "sdk/psx.h"
#include "../text/text.h"
#include "../host/settings.h"
#include "../host/host.h"
/* The game's texts in English. The game writes every text through a few functions; those below stand in their places (port/host/patch.c) and draw the English
 * text if there is one, else they call the game's own. The game's texts in memory stay as they are, so the language can change at any time.
 *
 * The letters are narrow ones, laid out dot by dot and then cut into pieces of 8 x 16 dots for the game's map of tiles. */

extern u16 g_text_tile, g_text_blank, g_text_x, g_text_y, g_text_left, g_text_speed, g_text_wait, g_text_color, g_glyph_tile, g_digits;
extern u8 *g_text;
extern s32 g_text_number, g_glyph;
extern s16 g_letter_x, g_letter_y, g_letter_left;
extern u16 g_title_colors_256;
extern void glyphs_unpack(u32 tile, u16 *from, u16 color, u16 count);
extern s32 item_two_ids(Item *parasite);
extern u16 parasite_is_mixed(Item *parasite);

extern u16 n_text_draw(u8 *text, s16 x, s16 y, s32 color, u16 flags);
extern void n_message_show(void *text, s32 number, s32 name);
extern u8 *g_say_lowest_floor[];
extern s32 progress_lowest(s32 number), below_here(void);
extern __declspec(data) s32 g_game_flags;
extern u16 n_game_item_name_draw(Item *item, u16 x, u16 y, s32 look);
extern u8 *n_movie_text_show_line(s32 font, u8 *text, u8 shade);
extern u8 *n_movie_text_write_line(u16 *font, u8 *text, u8 *layer, u16 line_size, u8 shade);

#define ROOM 384
#define LINES 12
static char lines[LINES][200];
static char message[256];                       /* a text of our own: it is what it says */
static u8 dots[16 * ROOM];

/* How wide the Japanese text is, and how many empty places it has in front. */
static s32 japanese_wide(u8 *text, s32 *empty) {
    s32 now = 0, most = 0;
    *empty = 0;
    while (text[*empty] == 0) {
        ++*empty;
    }
    for (; *text != 0xff; text++) {
        if (*text == 0xfe) {
            now = 0;
            continue;
        }
        if (*text == 0xfc) {
            now += 3;
        } else if (*text >= 0xf8) {
            now += *text++ != 0xfd;
            continue;
        }
        now++;
        most = now > most ? now : most;
    }
    return most * 16;
}

/* What a text says where it stands alone. */
static const char *alone(const char *text) {
    const char *p = text;
    if (*p == '<') {
        while (*p && *p != '~') {
            p++;
        }
        return *p ? p + 1 : text + 1;
    }
    return text;
}

static char *put(char *to, char *end, const char *from) {
    while (*from && to < end) {
        *to++ = *from++;
    }
    *to = 0;
    return to;
}

/* the number that the game puts in: four digits, 0xf = none */
static char *put_number(char *to) {
    s32 i;
    for (i = 12; i >= 0; i -= 4) {
        if ((g_digits >> i & 15) < 10) {
            *to++ = '0' + (g_digits >> i & 15);
        }
    }
    *to = 0;
    return to;
}

/* Breaks it into lines, and puts the number in. */
static s32 lay_out_in(const char *text, s32 room) {
    s32 n = 0;
    char *to = lines[0], *space = 0;
    *to = 0;
    for (; *text; text++) {
        if (*text == '|') {
            if (++n == LINES) {
                return n;
            }
            to = lines[n];
            *to = 0;
            space = 0;
            continue;
        }
        if (*text == '#') {
            to = put_number(to);
        } else if (to < lines[n] + sizeof lines[0] - 8) {
            if (*text == ' ') {
                space = to;
            }
            *to++ = *text;
            *to = 0;
        }
        if (room && space && *text != ' ' && text_wide(lines[n]) > room && n + 1 < LINES) {
            char *rest = space + 1;
            to = put(lines[n + 1], lines[n + 1] + sizeof lines[0] - 8, rest);
            *space = 0;
            space = 0;
            n++;
        }
    }
    return n + 1;
}

/* No short word alone in the last line, if the lines before can spare one. */
static s32 lay_out(const char *text, s32 room) {
    s32 n = lay_out_in(text, room), less;
    for (less = 8; room && n > 1 && less <= room / 4 && text_wide(lines[n - 1]) < room / 5; less += 8) {
        s32 now = lay_out_in(text, room - less);
        if (now != n) {
            return lay_out_in(text, room);
        }
    }
    return n;
}

/* ---- the game and its menus: tiles ---- */

/* Equal pieces of letters share their tiles: English has more letters than Japanese, and the game has set aside only so many tiles for each part of its menus. */
static struct { u8 cell[32]; u16 tile, color; } same[256];
static s32 same_count, same_last;

extern void n_text_set_font(s32 font);
static void language_text_set_font(s32 font) {
    same_count = 0;
    n_text_set_font(font);
}

static void tiles_draw(const char *line, u16 *map, s32 x, s32 y) {
    s32 wide = text_line(line, dots, ROOM), column, row, i;
    for (column = 0; column * 8 < wide; column++, x++) {
        u8 cell[32];
        u32 any = 0;
        u16 tile = g_text_blank, below = g_text_blank;
        if (x < 0 || x > 63) {
            continue;
        }
        for (row = 0; row < 16; row++) {
            for (i = 0; i < 2; i++) {
                u8 *d = dots + row * ROOM + column * 8 + i * 4;
                any |= cell[row * 2 + i] = d[0] << 6 | d[1] << 4 | d[2] << 2 | d[3];
            }
        }
        if ((s32)g_glyph < same_last) {         /* the game begins again farther in front */
            same_count = 0;
        }
        for (i = map == (u16 *)TILE_MAP ? 0 : same_count; any && i < same_count && (same[i].color != g_text_color || memcmp(same[i].cell, cell, 32)); i++) {
        }
        if (any && i < same_count) {
            tile = same[i].tile;
            below = tile + 1;
        } else if (any) {
            glyphs_unpack(g_glyph, (u16 *)cell, g_text_color, 2);
            tile = g_glyph_tile;
            below = tile + 1;
            if (same_count < 256 && map == (u16 *)TILE_MAP) {
                memcpy(same[same_count].cell, cell, 32);
                same[same_count].tile = tile;
                same[same_count++].color = g_text_color;
            }
            g_glyph += 2;
            g_glyph_tile += 2;
        }
        same_last = g_glyph;
        map[(y << 6) + x] = tile;
        map[(y + 1 << 6) + x] = below;
    }
}

/* What a text says where it stands alone; "<A ~B" is a habit of english.txt. */
static const char *says(const Translation *t) { return t->from ? t->text : alone(t->text); }

static u16 language_text_draw(u8 *text, s16 x, s16 y, s32 color, u16 flags) {
    const Translation *t = 0;
    const char *say;
    s32 n, count, wide = 0, japanese = 0, empty, tiles;
    if (settings.known_color && text == TEXT(0xa4) && x == 3 && y == 14) {
        return x;                               /* the dot of a known thing */
    }
    if (text != (u8 *)message) {
        t = text_find(text);
        if (!t) {
            if (g_glyph & 2) {                  /* the game's letters are four tiles that must lie together; ours are two */
                g_glyph += 2;
                g_glyph_tile += 2;
            }
            return n_text_draw(text, x, y, color, flags);
        }
        japanese = japanese_wide(text, &empty);
    }
    if (t && x > 0 && (text == TEXT(0x404) || text == TEXT(0x502)) && x * 8 + text_wide(says(t)) > 22 * 8) {
        return x;                               /* "as the host" behind a long name: there is an arrow already, and what is past the box would stay */
    }
    g_text_color = color & 0xf000;
    g_text_color >>= 10;
    g_text_number = 0;
    if (x >= 0) {
        g_text_x = g_text_left = x;
    }
    if (y >= 0) {
        g_text_y = y;
    }
    g_text_tile = 2;
    g_text_speed = 0;
    g_text = 0;
    say = t ? says(t) : message;
    count = lay_out(say, t ? t->room : 0);
    for (n = 0; n < count; n++) {
        if (n) {
            g_text_x = g_text_left;
            g_text_y += 2;
        }
        wide = lines[n][0] ? text_wide(lines[n]) : 0;
        if (wide) {
            tiles_draw(lines[n], flags & 0x40 ? MESSAGE_MAP : (u16 *)TILE_MAP, g_text_x, g_text_y);
        }
    }
    /* where the next text begins: with a space between, but if it fits, not later than in Japanese (the game counts on that in places) */
    tiles = wide ? (wide + 3 + 7) / 8 : 0;
    if (wide <= japanese && tiles > japanese / 8) {
        tiles = japanese / 8;
    }
    n = strlen(say);
    if (t && (n > 8 && !strcmp(say + n - 8, "Parasite") || n > 5 && !strcmp(say + n - 5, " Worm"))) {
        tiles += 2;                             /* (the game takes the last letter of this name away for the next) */
    }
    g_text_x += tiles;
    return g_text_x;
}

/* "Fire/Ice Parasite": 0 = one of them has no English name */
static char *two_names(char *to, char *end, u8 *a, u8 *b) {
    const Translation *first = text_find(a), *second = text_find(b);
    const char *p, *last;
    s32 n;
    if (!first || !second) {
        return 0;
    }
    p = first->text;
    last = second->text;
    if (*p == '\xee') {                         /* the picture of their kind: once, in front */
        for (n = 0; n < 7 && to < end; n++) {
            *to++ = *p++;
        }
    }
    last += *last == '\xee' ? 7 : 0;
    for (; *p && *p != ' ' && to < end; p++) {
        *to++ = *p;
    }
    return put(put(to, end, "/"), end, last);
}

s32 language_list;                              /* 1 = the list of things is being drawn (also for port/sdk/progress.c) */
extern u8 item_is_known(u16 id);
static u16 language_item_name_draw(Item *item, u16 x, u16 y, s32 look) {
    s32 in_list = language_list;
    if (settings.known_color && y == 14 && look == 0x1000 && x >= 3 && x <= 5) {    /* the name above the description */
        look = item->flags & 0x8000 && item_is_known(item->id) ? look : 0;
        x = x == 5 ? 4 : x;
    }
    if ((item->flags & 0x8000) && (item->id & 0xff00) == 0xd00 && item->id != 0xd17 && parasite_is_mixed(item)) {
        s32 both = item_two_ids(item);
        if (two_names(message, message + sizeof message - 1, item_text(both & 0xffff), item_text((u32)both >> 16))) {
            return language_text_draw((u8 *)message, x, y, look, 0);
        }
    }
    language_list = 0;                          /* how many bones there are stands right behind the name, wherever that ends */
    x = n_game_item_name_draw(item, x, y, look);
    language_list = in_list;
    return x;
}

/* The name of a thing in one line, for what is not drawn by the game (port/sdk/quick.c): English, or the game's own letters as U+E100 and on. */
static char *put_text(char *to, char *end, u8 *text) {
    const Translation *t = text_find(text);
    if (t) {
        return put(to, end, says(t));
    }
    while (*text != 0xff && to < end - 3) {
        u32 letter = *text++;
        if (letter == 0xfe || letter == 0xfc) {
            continue;
        }
        if (letter == 0xfd) {
            text++;
            continue;
        }
        if (letter >= 0xf8) {
            letter = (letter & 7) + 1 << 8 | *text++;
        }
        if (!letter) {
            *to++ = ' ';
            continue;
        }
        letter += 0xe100;
        *to++ = 0xe0 | letter >> 12;
        *to++ = 0x80 | letter >> 6 & 63;
        *to++ = 0x80 | letter & 63;
    }
    *to = 0;
    return to;
}

extern s32 item_name(Item *item);
void language_item_say(Item *item, char *to, s32 size) {
    char *end = to + size - 1, *p = to;
    s32 name = item_name(item), known = item->flags & 0x8000;
    if (name & 1) {                             /* two parasites in one */
        s32 both = item_two_ids(item);
        p = two_names(to, end, item_text(both & 0xffff), item_text((u32)both >> 16));
        p = p ? p : put_text(to, end, item_text(both & 0xffff));
    } else {
        p = put_text(p, end, (u8 *)name);
    }
    if (known && (item->id & 0xff00) == BONE) {
        snprintf(p, end - p, " x%d", (u16)item->bonus);
    } else if (known && item->flags & 0x1000 && ((item->id & 0xff00) == HEART || (item->id & 0xff00) == FLESH)) {
        put_text(put(p, end, " "), end, TEXT(0x1014));
    }
}

/* The patch has moved the numbers of swords and coats, for its longer names, and clears a line more below. */
extern void n_game_item_list_draw(u16 place, s32 how, Item *bag, Item *with);
extern void n_game_label_draw(u16 *label, u16 x, u16 y, u16 width, u16 look);
extern void n_game_screen_clear(s32 x, s32 y, u16 x_end, u16 y_end);
static void language_item_list_draw(u16 place, s32 how, Item *bag, Item *with) {
    language_list = text_is_english();
    n_game_item_list_draw(place, how, bag, with);
    language_list = 0;
}
extern s32 depth_is_label(u16 *label), depth_of_lowest(s32 floor), depth_draw_bag(void);
extern u16 g_region;
extern __declspec(data) u16 g_label_level[];
static void language_label_draw(u16 *label, u16 x, u16 y, u16 width, u16 look) {
    if (depth_is_label(label)) {
        return;
    }
    if (label == g_label_level && g_region == 0x100) {
        depth_draw_bag();                       /* the room where one enters the tower: the game shows nothing there */
    }
    n_game_label_draw(label, language_list && (x == 38 || x == 39) ? x + 4 : x, y, width, look);
}
static void language_screen_clear(s32 x, s32 y, u16 x_end, u16 y_end) {
    if (text_is_english()) {
        x_end += language_list && x_end == 42 ? 4 : 0;
        y_end += x == 1 && y == 12 && x_end == 23 && y_end == 26 ? 2 : 0;
    }
    n_game_screen_clear(x, y, x_end, y_end);
}

/* A message is a list of pieces: 1 = the name, 0 = the end. In English they become one line. "<A ~B": A goes in front of the piece before. */
static void language_message_show(void *text, s32 number, s32 name) {
    static u8 *one[2];
    static char line[256];
    u8 **piece;
    char part[128], *to = line, *before = line, *const end = line + sizeof line - 1;
    if (text == (void *)g_say_lowest_floor) {
        number = progress_lowest(number);
        if (settings.cubits && text_is_english()) {
            sprintf(message, "The bottom is %d Cubits down", (int)depth_of_lowest(number));
            one[0] = (u8 *)message;
            one[1] = 0;
            n_message_show(one, number, 0);
            return;
        }
    }
    *to = 0;
    for (piece = text; *piece; piece++) {
        const Translation *t = 0;
        const char *say = part;
        if (*piece == (u8 *)1 && (name & 1)) {
            u8 **two = (u8 **)(name & ~1);
            if (!two_names(part, part + sizeof part - 1, two[0], two[1])) {
                break;
            }
        } else {
            t = text_find(*piece == (u8 *)1 ? (u8 *)name : *piece);
            if (!t) {
                break;
            }
            say = t->text;
        }
        if (*say == '<' && t && !t->from) {
            char front[128], *f = put(front, front + 127, say + 1), *rest = put(message, message + sizeof message - 1, before);
            for (f = front; *f && *f != '~'; f++) {
            }
            *f = 0;
            to = put(put(before, end, front), end, message);
        } else if (*say) {
            char *p = part;
            for (; *say && p < part + 120; say++) {
                if (*say == '#') {
                    p += sprintf(p, "%d", number & 0xffff);
                } else {
                    *p++ = *say == '|' ? ' ' : *say;
                }
            }
            *p = 0;
            if (to != line) {
                to = put(to, end, " ");
            }
            before = to;
            to = put(to, end, part);
        }
    }
    if (*piece) {                               /* there was one without English */
        n_message_show(text, number, name);
        return;
    }
    if (*line >= 'a' && *line <= 'z') {
        *line -= 'a' - 'A';
    }
    put(message, message + sizeof message - 1, line);
    one[0] = (u8 *)message;
    one[1] = 0;
    n_message_show(one, number, 0);
}

/* ---- the title and the lists: dots ---- */

static s32 middle(u8 *text, s32 wide) {         /* a text with empty places in front was meant to stand in the middle */
    s32 empty, japanese = japanese_wide(text, &empty);
    return empty > 1 && japanese > wide ? (japanese - wide) / 2 & ~1 : 0;
}

static void shades(u8 *d, s32 count, s32 shade) {
    for (; count; count--, d++) {
        if (*d) {
            *d += shade;
        }
    }
}

/* The game begins a name with hiragana; in English with A. The player can still go to the others. */
extern void n_movie_name_screen(u8 *self);
extern void name_keys_draw(u8 *self, u16 lit);
extern void text_place(s32 x, s32 y, s32 right, s32 gap, u16 line_gap);
extern void text_write_all(s32 font, u8 *text, u8 *layer, s32 line_size, u16 shade);
extern void picture_to_vram(u8 *from, u32 place, s32 w, u16 h, u16 colors_256);
extern u8 *text_write_line(u16 *font, u8 *text, u8 *layer, u16 line_size, u8 shade);
extern u16 title_name_texts[];
extern u8 g_letter_high;

extern void pointer_name(u8 *self), pointer_name_after(u8 *self);
extern s32 rules_screen(u8 *self);              /* port/sdk/ruleset.c */
static void language_name_screen(u8 *self) {
    s32 begins = !(*(u16 *)(self + 0x24) & 1);
    if (rules_screen(self)) {
        return;
    }
    pointer_name(self);
    n_movie_name_screen(self);
    pointer_name_after(self);
    if (begins && text_is_english()) {
        u8 *text = (u8 *)0x801b6800 + title_name_texts[2];
        self[0x42] = 2;
        *(u8 **)(self + 0x44) = text;
        name_keys_draw(self, 0x10);
        text_place(0, 0, 0x14, 0, 0);
        text_write_all(0x801c6800, text, (u8 *)0x8012e000, 0x110, 0);
        g_letter_high = *text;
        text_place(0, 0, 1, 0, 0);
        text_write_line((u16 *)0x801c6800, &g_letter_high, (u8 *)0x8012e000, 0x110, 1);
        picture_to_vram((u8 *)0x8012e000, 0x1a028, 0x110, 0x60, 1);
    }
}

/* The patch has made the first menu wider for its letters. */
extern void n_movie_frame_draw_box(u16 x, u16 y, u16 across, u32 down);
static void language_frame_draw_box(u16 x, u16 y, u16 across, u32 down) {
    s32 wider = x == 0x74 && y == 0x34 && across == 0x10 && text_is_english();     /* (pointer_start_menu_draw) */
    n_movie_frame_draw_box(x, y, across + wider * 2, down);
}

/* The box of the scene list: three lines, and every text there fits if it uses the whole width. */
#define BOX_WIDE 328
u8 *scenes_shown;                               /* the list's own memory, while it runs (port/sdk/pointer.c) */
static s32 lay_out_box(const char *text) {      /* the patch's own ends of lines are for a box half as wide */
    char flat[1200];
    s32 i, to = 0;
    for (i = 0; text[i] && to < sizeof flat - 1; i++) {
        char c = text[i] == '|' ? ' ' : text[i];
        if (c != ' ' || (to && flat[to - 1] != ' ')) {
            flat[to++] = c;
        }
    }
    flat[to] = 0;
    return lay_out(flat, BOX_WIDE);
}

static u8 *language_text_show_line(s32 font, u8 *text, u8 shade) {
    const Translation *t = g_title_colors_256 == 1 ? text_find(text) : 0;
    s32 n, count, japanese, right = 0;
    if (!t) {
        return n_movie_text_show_line(font, text, shade);
    }
    japanese = japanese_wide(text, &n);
    count = scenes_shown && g_letter_left == 0x11 && g_letter_y == 0xac ? lay_out_box(says(t)) : lay_out(says(t), t->room);
    for (n = 0; n < count; n++) {
        s32 wide = text_wide(lines[n]);
        right = wide > right ? wide : right;
    }
    right = middle(text, right);
    for (n = 0; n < count; n++) {
        if (n) {
            g_letter_y += 16;
        }
        if (lines[n][0]) {
            s32 wide = right + text_wide(lines[n]) + 1 & ~1;
            RECT area;
            wide = wide < japanese ? japanese : wide;       /* (some texts are meant to cover the one before) */
            wide = wide > ROOM ? ROOM : wide;
            text_line_at(lines[n], dots, wide, right);
            /* in the list of items the name is lit, what is said about it is not */
            shades(dots, wide * 16, (n && (shade & 15) == 2 && t->room ? 0 : shade & 15) << 2);
            area.x = g_letter_left / 2 + 0x180;
            area.y = g_letter_y;
            area.w = wide / 2;
            area.h = 16;
            DrawSync(0);
            LoadImage(&area, dots);
            if (shade & 0x80) {
                area.y ^= 0x100;
                LoadImage(&area, dots);
            }
            DrawSync(0);
        }
    }
    return 0;
}

/* A text of ours in the title program, so many dots wide and lines down. shade: 1 = lit */
void language_say(const char *say, s32 x, s32 y, s32 wide, s32 down, s32 shade) {
    s32 n, count = lay_out(say, wide);
    for (n = 0; n < down; n++) {
        RECT area;
        area.x = x / 2 + 0x180;
        area.y = y + 16 * n;
        area.w = wide / 2;
        area.h = 16;
        text_line_at(n < count ? lines[n] : "", dots, wide, 0);
        shades(dots, wide * 16, shade << 2);
        LoadImage(&area, dots);
        DrawSync(0);
    }
}

static u8 *language_text_write_line(u16 *font, u8 *text, u8 *layer, u16 line_size, u8 shade) {
    const Translation *t = text_find(text);
    s32 n, count, row, room, right = 0;
    if (!t) {
        return n_movie_text_write_line(font, text, layer, line_size, shade);
    }
    count = lay_out(says(t), t->room);
    for (n = 0; n < count; n++) {
        s32 wide = text_wide(lines[n]);
        right = wide > right ? wide : right;
    }
    right = middle(text, right);
    for (n = 0; n < count; n++) {
        u8 *to;
        if (n) {
            g_letter_x = g_letter_left;
            g_letter_y += 16;
        }
        to = layer + (u16)g_letter_y * line_size;
        if (g_letter_x == 0) {                  /* what was there before may have been longer */
            memset(to, 0, line_size * 16);
        }
        room = line_size - g_letter_x - right;
        if (room > 0 && lines[n][0]) {
            s32 wide = text_wide(lines[n]);
            wide = wide > room ? room : wide > ROOM ? ROOM : wide;
            text_line(lines[n], dots, wide);
            shades(dots, wide * 16, (u8)(shade << 2));
            for (row = 0; row < 16; row++) {
                memcpy(to + row * line_size + g_letter_x + right, dots + row * wide, wide);
            }
        }
    }
    return 0;
}

/* ---- the conversations: tiles, letter by letter ---- */

/* The game's text_start sets everything up for the Japanese text; g_text stays at its beginning until the English one is all there, then goes to its end, and
 * the game's text_update does the rest (the time to read it, the button, what the conversation changes). */
#define ACROSS 48                               /* tiles in a line of the picture */
#define DOWN 30
static struct {
    u8 *text;                                   /* the Japanese one; 0 = nothing of ours is being written */
    s32 count, letters, japanese, steps, shown, grid;
    struct { char say[200]; s32 x, y, letters, wide, done; u16 glyph[ACROSS], tile[ACROSS]; u8 dots[16 * ROOM]; } line[LINES];
} talk;
extern void n_text_start(u8 *text, u16 x, u16 y, u16 mode, s32 window, u16 speed, u16 pause);
extern void n_text_write(s32 flags);

static u8 *end_of(u8 *text, s32 *letters) {
    *letters = 0;
    for (; *text != 0xff; text++) {
        *letters += *text != 0xfe;
        if ((*text & 0xf8) == 0xf8 && *text < 0xfe) {
            text++;
        }
    }
    return text;
}

/* A picture made of letters (the signs in the box of the Coffin Man's cellar and the like) needs letters of one width. */
static s32 grid_line(const char *line, u8 *to) {
    static u8 one[16 * 16];
    s32 n, row, i;
    memset(to, 0, 16 * ROOM);
    for (n = 0; line[n] && n * 8 + 16 <= ROOM; n++) {
        char letter[2] = {line[n], 0};
        s32 w = text_line(letter, one, 16), shift = w < 9 ? (9 - w) / 2 : 0;
        if (line[n] == ' ') {
            continue;
        }
        for (row = 0; row < 16; row++) {
            for (i = 0; i < w; i++) {
                if (one[row * 16 + i] && to[row * ROOM + n * 8 + shift + i] != 1) {
                    to[row * ROOM + n * 8 + shift + i] = one[row * 16 + i];
                }
            }
        }
    }
    return n * 8 + 1;
}

/* ---- the voices ----
 *
 * A text stays until its voice is through and a little longer, however long the game would leave it there, unless the player presses the button; when it goes, the voice stops. Texts that the game never
 * takes away by itself stay. */
extern void n_text_update(void), n_text_erase(u16 x0, u16 y0, u16 x1, u16 y1), n_text_set_wait(u16 wait);
static s32 rests;                               /* the voice is through, and the text has its last moment */
static u32 updates;
static s32 cuts_in;                             /* so many conditions more do not wait for the voice */
static s32 spoken;                              /* 1 = this text alone, 2 = several one after another, by the game's own clock */

/* The dead brother shows himself in a light and says three lines, one below the other; a loud sound comes with the light, just before the second (floor/bf01.c, floor/bf14.c).
 * The voice waits for the sound to be nearly over, says all of it, and the second and the third line come as they are said. */
enum { AFTER_SOUND = 85, AFTER_SWELL = 170, BREATH = 16, INTO_LIGHT = 24, A_TICK = 5, REST = 10 };          /* hundredths; ticks from the last of g_work.text to the third line; hundredths for each */
extern __declspec(data) struct { u8 wait, line, text; } g_work;
static s32 in_light;                            /* the line that is there: 1 to 3; 0 = he is not; 4 and 5: the very first time, before and after his sound begins; 6: after the fusion */
static void light_line(u16 y, u16 mode, u16 pause) {
    if (mode == 0x12 && pause == 0x190 && spoken) {
        in_light = 1;
        voice_waits(-1);
    } else if (in_light == 1 && mode == 0x13 && spoken) {
        in_light = 2;
        voice_waits(AFTER_SOUND);
    } else if (in_light == 2 && mode == 0x23 && spoken) {
        in_light = 3;
        spoken = 1;                             /* they stay until he is through */
    } else if (mode == 0x22 && pause == 140 && spoken) {    /* in the first life he says one line while he comes, with a long sound soon after (bf01_meet_brother_again): the voice comes after it */
        in_light = 4;
        voice_waits(-1);
    } else if (g_region == 0x101 && y == 0x17 && mode == 2 && pause == 90 && spoken) {     /* a longer speech (bf01_first_talk_texts) */
        in_light = 6;
    } else {
        in_light = 0;
    }
}
static s32 light_line_waits(void) { return (in_light == 2 || in_light == 3) && voice_plays() && voice_until(0) > 10; }
static void light_waits(void) {
    if (in_light == 4 && !g_work.wait) {        /* the sound has just begun */
        in_light = 5;
        voice_waits(AFTER_SWELL);
    }
    if (in_light == 2 && !g_work.wait && !g_work.line && g_work.text && voice_plays()
        && (spoken == 2 ? voice_until(1) / 2 : voice_until(1)) > (g_work.text + INTO_LIGHT) * A_TICK) {
        g_work.text++;                          /* the game takes it away again */
    }
}
/* A line that is said is still there. */
s32 someone_speaks(void) { return spoken == 1 && g_text_tile && (g_text || g_text_wait || voice_plays()); }
static void voice_text_ends(void) {
    if (options.frames && spoken) {
        host_log("text over at %d%s", (int)updates, voice_plays() ? ", its voice cut" : "");
    }
    rests = 0;
    if (spoken == 1) {
        spoken = 0;
        if (voice_plays()) {                    /* before its time. (Otherwise it may go on a little, for a next line that is the rest of the sentence.) */
            voice_stop();
        }
    }
}
static void language_text_erase(u16 x0, u16 y0, u16 x1, u16 y1) {
    voice_text_ends();
    n_text_erase(x0, y0, x1, y1);
}
static void language_text_set_wait(u16 wait) {  /* the game ends it itself: whoever spoke has gone */
    if (wait < 3) {
        voice_text_ends();
    }
    n_text_set_wait(wait);
}
static void language_text_update(void) {
    s32 waits;
    voice_heard();
    updates++;
    cuts_in = 0;
    if (spoken == 1 && !g_text && g_text_wait) {
        if (voice_plays()) {
            g_text_wait = g_text_wait < 2 ? 2 : g_text_wait;
        } else if (!rests && (in_light == 0 || in_light == 6)) {
            rests = 1;                          /* the next line may be the rest of the sentence */
            g_text_wait = voice_goes_beyond() ? 1 : in_light ? BREATH : REST;
        }
    }
    light_waits();
    waits = !g_text && g_text_wait;
    n_text_update();
    if (!g_text_tile || waits && !g_text_wait) {
        voice_text_ends();
    }
}

/* Whom the player comes near, or looks at, begins to speak at once, whatever is being said: most conversations have their next line ready as soon as the last one is written, long before it is
 * said. With voices he waits until it is. What answers something that happens (TALK_AGAIN: 0x20) has only this moment and does not wait. */
extern s32 n_character_met(Actor *actor, u16 state);
extern __declspec(data) u8 g_coffin_man_told_05, g_coffin_man_told_09, g_coffin_man_told_0a;
/* One line is meant to cut in: "Hold on, let me measure your height", when the player walks on while the Coffin Man still tells him to wait. The two conditions behind this one are for how near he is and
 * where he looks. */
void coffin_man_cuts_in(void) { cuts_in = g_coffin_man_told_09 & 0x40 && !(g_coffin_man_told_05 & 8) && !(g_coffin_man_told_0a & 1) ? 2 : 0; }
s32 (*before_coffin_man_player_moves)(void);        /* port/host/patch.c */
s32 restored_coffin_moves(void) {
    s32 not = before_coffin_man_player_moves();
    cuts_in = 0;
    if (!not) {
        coffin_man_cuts_in();
    }
    return not;
}
static s32 voice_character_met(Actor *actor, u16 state) {
    s32 not = n_character_met(actor, state);
    if (cuts_in) {
        cuts_in--;
        return not;
    }
    return not || !(state & 0x20) && someone_speaks();
}

/* A line is over when the player looks away from whoever says it, by 0x2000 more than he may to begin it (actor_run_script). With voices it is over when it is said, or when he goes away. */
extern s32 n_direction_within(Actor *from, Actor *to, u16 view);
static s32 voice_direction_within(Actor *from, Actor *to, u16 view) {
    s32 n = n_direction_within(from, to, view), wide = view & 0xff00;
    if (n == 0xffff && from == g_actors && (wide == 0x3000 || wide == 0x3400 || wide == 0x3800 || wide == 0x4400 || wide == 0x6000) && someone_speaks()) {
        return 0;
    }
    return n;
}

/* The Coffin Man calls after a player who walks past him. If he is still saying something he does it when he has finished, wherever the player is then. */
s32 passes_when_quiet(s32 there, u32 *last) {   /* 1 = say it now, 0 = not now; last: when he did not have the time, 0 = he did */
    if (someone_speaks()) {
        *last = there || *last ? updates : 0;
        return 0;
    }
    there |= *last && updates - *last < 4;      /* (he has not been away in between) */
    *last = 0;
    return there;
}
s32 (*before_coffin_man_player_passes)(Actor *);   /* port/host/patch.c */
s32 restored_coffin_passes(Actor *self) {
    static u32 last;
    s32 x = g_player.x, z = g_player.z, not;
    if (!settings.voices) {
        return before_coffin_man_player_passes(self);
    }
    if (!passes_when_quiet(x < -0xbffff && x >= -0x140000 && z >= 0xb00000, &last)) {
        return 1;
    }
    g_player.x = -0x100000;                     /* where he was */
    g_player.z = 0xb00000;
    not = before_coffin_man_player_passes(self);     /* only once */
    g_player.x = x;
    g_player.z = z;
    return not;
}

static void language_text_start(u8 *text, u16 x, u16 y, u16 mode, s32 window, u16 speed, u16 pause) {
    const Translation *t = text_find(text);
    s32 n, wide = 0, left, top, room, grid;
    n_text_start(text, x, y, mode, window, speed, pause);
    rests = 0;
    spoken = settings.voices ? dialogue_voice(patched_number(text_number(text))) : 0;
    if (!spoken && in_light && (mode == 0x13 || mode == 0x23) && voice_plays()) {
        spoken = 2;                             /* a line in the middle that nobody says: the voice is still on its way through the others */
    }
    if (!spoken) {
        voice_stop();
    }
    light_line(y, mode, pause);
    if (below_here()) {
        g_game_flags |= 0x10;                   /* as everywhere else: port/sdk/below.c */
    }
    talk.text = 0;
    if (options.frames) {
        host_log("text %05x at %d x %x y %x mode %x window %x speed %d pause %d: %s", (u32)text - 0x801b6800, updates, x, y, mode, window, speed, pause, t ? t->text : "-");
    }
    if (!t) {
        return;
    }
    end_of(text, &talk.japanese);
    room = t->from == 1 ? 0 : 336;              /* the fans have broken it into lines for this screen, the others not */
    grid = strstr(says(t), "   ") || strstr(says(t), "|  ");
    talk.count = lay_out(says(t), room);
    for (n = 0; n < talk.count && !grid; n++) {
        if (text_wide(lines[n]) > ACROSS * 8 - 16) {
            talk.count = lay_out(says(t), ACROSS * 8 - 16);
            break;
        }
    }
    while (talk.count > 1 && !lines[talk.count - 1][0]) {
        talk.count--;
    }
    for (n = 0; n < talk.count && grid; n++) {  /* a frame: its right side belongs under the end of its first line */
        char *gap = strstr(lines[n], "   "), *dots_ = strstr(lines[n], "..."), end[8];
        if (gap && gap > lines[n] && lines[n][0] != ' ') {
            if (dots_ > gap) {
                put(gap + strspn(gap, " "), gap + 100, ":");
            } else if (dots_ == lines[n]) {
                lines[n][0] = ':';
                memmove(lines[n] + 1, lines[n] + 3, strlen(lines[n] + 3) + 1);
                gap = lines[n] + 1;
            }
            put(end, end + 7, gap + strspn(gap, " "));
            while (strlen(gap) && strlen(lines[n]) < strlen(lines[0])) {
                put(gap + strspn(gap, " ") + 1, gap + 100, end);
                gap[strspn(gap, " ")] = ' ';
            }
        }
    }
    for (n = 0; n < talk.count; n++) {
        s32 w = grid ? strlen(lines[n]) * 8 + 1 : text_wide(lines[n]);
        wide = w > wide ? w : wide;
    }
    left = x == 0xffff ? (ACROSS - (wide + 7) / 8) / 2 : (s16)x;
    if (mode & 4 && x != 0xffff) {              /* a column of Japanese: the English stands across it */
        left = (s16)x + 1 - (wide + 7) / 16;
    }
    left = left + (wide + 7) / 8 > ACROSS - 1 ? ACROSS - 1 - (wide + 7) / 8 : left;
    left = left < 1 ? 1 : left;
    top = y == 0xffff ? DOWN / 2 - talk.count : (s16)y;
    top = top + talk.count * 2 > DOWN - 1 ? DOWN - 1 - talk.count * 2 : top;
    top = top < 0 ? 0 : top;
    talk.letters = 0;
    for (n = 0; n < talk.count; n++) {
        put(talk.line[n].say, talk.line[n].say + sizeof talk.line[n].say - 1, lines[n]);
        talk.line[n].x = left;
        talk.line[n].y = top + n * 2;
        talk.line[n].letters = strlen(lines[n]);
        talk.line[n].wide = grid ? grid_line(lines[n], talk.line[n].dots) : text_line(lines[n], talk.line[n].dots, ROOM);
        talk.line[n].done = 0;
        talk.letters += talk.line[n].letters;
    }
    talk.steps = talk.shown = 0;
    talk.grid = grid;
    talk.text = text;
}

/* draws a line's dots from `done` up to `to` */
static void talk_line(s32 n, s32 to) {
    u16 *map = (u16 *)TILE_MAP;
    s32 column, row, i, from = talk.line[n].done / 8;
    for (column = from; column * 8 < to && column < ACROSS; column++) {
        u8 cell[32], full = 0;
        s32 x = talk.line[n].x + column;
        for (row = 0; row < 16; row++) {
            for (i = 0; i < 8; i++) {
                full |= talk.line[n].dots[row * ROOM + column * 8 + i];
            }
        }
        if (column > from || talk.line[n].done % 8 == 0) {
            talk.line[n].glyph[column] = g_glyph;
            talk.line[n].tile[column] = g_glyph_tile;
            if (full) {
                g_glyph += 2;
                g_glyph_tile += 2;
            }
        }
        if (full) {
            for (row = 0; row < 16; row++) {
                for (i = 0; i < 2; i++) {
                    u8 *d = talk.line[n].dots + row * ROOM + column * 8 + i * 4;
                    s32 k = column * 8 + i * 4;
                    cell[row * 2 + i] = (k < to ? d[0] << 6 : 0) | (k + 1 < to ? d[1] << 4 : 0) | (k + 2 < to ? d[2] << 2 : 0) | (k + 3 < to ? d[3] : 0);
                }
            }
            glyphs_unpack(talk.line[n].glyph[column], (u16 *)cell, g_text_color, 2);
            if (x >= 0 && x < 64) {
                map[(talk.line[n].y << 6) + x] = talk.line[n].tile[column];
                map[(talk.line[n].y + 1 << 6) + x] = talk.line[n].tile[column] + 1;
            }
        }
    }
    talk.line[n].done = to > talk.line[n].done ? to : talk.line[n].done;
}

static void language_text_write(s32 flags) {
    s32 n, until, none;
    if (!talk.text || g_text != talk.text || g_text_number != (s32)talk.text || flags & 0x40) {
        n_text_write(flags);
        return;
    }
    if (light_line_waits()) {
        return;
    }
    talk.steps++;
    /* it takes as long as the Japanese one */
    until = g_text_speed == 0 || talk.steps >= talk.japanese ? talk.letters : talk.letters * talk.steps / talk.japanese;
    talk.shown = until > talk.shown ? until : talk.shown;
    until = talk.shown;
    for (n = 0; n < talk.count && until > 0; n++) {
        if (until >= talk.line[n].letters) {
            talk_line(n, talk.line[n].wide);
        } else {
            char part[200];
            put(part, part + until, talk.line[n].say);
            talk_line(n, talk.grid ? until * 8 : text_wide(part) - 1);
        }
        until -= talk.line[n].letters;
    }
    if (talk.shown >= talk.letters) {
        g_text = end_of(talk.text, &none);
        talk.text = 0;
    }
}

/* The game's pause has a menu (port/host/menu.c). Its loop goes on below it and with it the music, and it ends with Start: that is what "Resume" gives it. */
extern __declspec(data) Pad g_pad;
extern void n_frame_end(void), n_frame_end_2(void), frame_wait(void), display_off(void);
EITHER_SIDE extern int menu_pause(int over);
static s32 paused;
static void pause_frame_end_2(void) {           /* only a pause begins with this one */
    n_frame_end_2();
    paused = 1;
}
static void pause_frame_end(void) {
    s32 answer;
    n_frame_end();
    if (!paused) {
        return;
    }
    answer = menu_pause(g_game_flags & 0x8000);
    g_pad.pressed &= ~0x800;
    if (answer == PAUSE_TITLE) {                /* what the console's four reset buttons do, at the same moment and in the same way */
        g_game_flags |= 0x8000;
        display_off();
        frame_wait();
    }
    if (answer != PAUSE_ON) {
        g_pad.pressed |= 0x800;
        paused = 0;
    }
}

const struct { const char *name; void *function; } port_instead[] = {
    {"frame_end", pause_frame_end}, {"frame_end_2", pause_frame_end_2},
    {"text_start", language_text_start}, {"text_update", language_text_update}, {"text_erase", language_text_erase}, {"text_set_wait", language_text_set_wait}, {"text_write", language_text_write},
    {"character_met", voice_character_met}, {"direction_within", voice_direction_within},
    {"text_draw", language_text_draw}, {"message_show", language_message_show}, {"item_name_draw", language_item_name_draw},
    {"text_show_line", language_text_show_line}, {"text_write_line", language_text_write_line}, {"name_screen", language_name_screen},
    {"text_set_font", language_text_set_font}, {"item_list_draw", language_item_list_draw}, {"label_draw", language_label_draw}, {"screen_clear", language_screen_clear}, {"frame_draw_box", language_frame_draw_box},
    {0, 0},
};

/* --items 101,302: things in the bag from the beginning, all of them known. For tests. */
extern void item_make(void *place, u16 id);
extern u16 bag_add(Item *item);
extern void item_know(u16 id);
void test_items(void) {
    static s32 done;
    const char *p = options.items;
    if (done) {
        return;
    }
    done = 1;
    while (*p) {
        Item item;
        memset(&item, 0, sizeof item);
        item_make(&item, strtoul(p, (char **)&p, 16));
        item.flags |= 0x8000;
        if (*p == '-') {                        /* rotten */
            item.flags |= 0x1000;
            p++;
        }
        bag_add(&item);
        if (*p == '+') {                        /* and on the item list */
            item_know(item.id);
            p++;
        }
        p += *p == ',';
    }
}

/* --say 2758,1a9: these texts one after the other, by their place in ETC/ALLMSG.MSB. For tests. */
void test_say(void) {
    static const char *p;
    char *next;
    if (!p) {
        p = options.say;
    }
    if (g_text || g_text_wait || !*p) {
        return;
    }
    language_text_start((u8 *)0x801b6800 + strtoul(p, &next, 16), 0xffff, 0x13, 2, 0, 1, 90);
    p = *next == ',' ? next + 1 : next;
}
