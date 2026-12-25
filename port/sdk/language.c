#include "types.h"
#include "globals.h"
#include "item.h"
#include "sdk/psx.h"
#include "../text/text.h"
#include "../host/settings.h"
#include "../host/host.h"
/* The game's texts in English. The game writes every text through a few functions; those below stand in their places (port/host/patch.c) and draw the English
 * text if there is one, else they call the game's own. The game's texts in memory stay as they are, so the language can change at any time.
 *
 * The letters are narrow ones, laid out dot by dot and then cut into pieces of 8 x 16 dots for the game's map of tiles. */

extern u16 g_text_tile, g_text_blank, g_text_x, g_text_y, g_text_left, g_text_speed, g_text_color, g_glyph_tile, g_digits;
extern u8 *g_text;
extern s32 g_text_number, g_glyph;
extern s16 g_letter_x, g_letter_y, g_letter_left;
extern u16 g_title_colors_256;
extern void glyphs_unpack(u32 tile, u16 *from, u16 color, u16 count);
extern s32 item_two_ids(Item *parasite);
extern u16 parasite_is_mixed(Item *parasite);

extern u16 n_text_draw(u8 *text, s16 x, s16 y, s32 color, u16 flags);
extern void n_message_show(void *text, s32 number, s32 name);
extern u16 n_game_item_name_draw(Item *item, u16 x, u16 y, s32 look);
extern u8 *n_movie_text_show_line(s32 font, u8 *text, u8 shade);
extern u8 *n_movie_text_write_line(u16 *font, u8 *text, u8 *layer, u16 line_size, u8 shade);

#define ROOM 384
#define LINES 10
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
static s32 lay_out(const char *text, s32 room) {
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

/* ---- the game and its menus: tiles ---- */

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
        if (any) {
            glyphs_unpack(g_glyph, (u16 *)cell, g_text_color, 2);
            tile = g_glyph_tile;
            below = tile + 1;
            g_glyph += 2;
            g_glyph_tile += 2;
        }
        map[(y << 6) + x] = tile;
        map[(y + 1 << 6) + x] = below;
    }
}

static u16 language_text_draw(u8 *text, s16 x, s16 y, s32 color, u16 flags) {
    const Translation *t = 0;
    const char *say;
    s32 n, count, wide = 0, japanese = 0, empty, tiles;
    if (text != (u8 *)message) {
        t = text_find(text);
        if (!t) {
            return n_text_draw(text, x, y, color, flags);
        }
        japanese = japanese_wide(text, &empty);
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
    say = t ? alone(t->text) : message;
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
    if (t && n > 8 && !strcmp(say + n - 8, "Parasite")) {
        tiles += 2;                             /* (the game takes the last letter of this name away for the next) */
    }
    g_text_x += tiles;
    return g_text_x;
}

/* "Fire/Ice Parasite": 0 = one of them has no English name */
static char *two_names(char *to, char *end, u8 *a, u8 *b) {
    const Translation *first = text_find(a), *second = text_find(b);
    const char *p;
    if (!first || !second) {
        return 0;
    }
    for (p = first->text; *p && *p != ' ' && to < end; p++) {
        *to++ = *p;
    }
    return put(put(to, end, "/"), end, second->text);
}

static u16 language_item_name_draw(Item *item, u16 x, u16 y, s32 look) {
    if ((item->flags & 0x8000) && (item->id & 0xff00) == 0xd00 && item->id != 0xd17 && parasite_is_mixed(item)) {
        s32 both = item_two_ids(item);
        if (two_names(message, message + sizeof message - 1, item_text(both & 0xffff), item_text((u32)both >> 16))) {
            return language_text_draw((u8 *)message, x, y, look, 0);
        }
    }
    return n_game_item_name_draw(item, x, y, look);
}

/* A message is a list of pieces: 1 = the name, 0 = the end. In English they become one line. "<A ~B": A goes in front of the piece before. */
static void language_message_show(void *text, s32 number, s32 name) {
    static u8 *one[2];
    static char line[256];
    u8 **piece;
    char part[128], *to = line, *before = line, *const end = line + sizeof line - 1;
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
        if (*say == '<') {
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

static void language_name_screen(u8 *self) {
    s32 begins = !(*(u16 *)(self + 0x24) & 1);
    n_movie_name_screen(self);
    if (begins && settings.english) {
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

static u8 *language_text_show_line(s32 font, u8 *text, u8 shade) {
    const Translation *t = g_title_colors_256 == 1 ? text_find(text) : 0;
    s32 n, count, japanese, right = 0;
    if (!t) {
        return n_movie_text_show_line(font, text, shade);
    }
    japanese = japanese_wide(text, &n);
    count = lay_out(alone(t->text), t->room);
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

static u8 *language_text_write_line(u16 *font, u8 *text, u8 *layer, u16 line_size, u8 shade) {
    const Translation *t = text_find(text);
    s32 n, count, row, room, right = 0;
    if (!t) {
        return n_movie_text_write_line(font, text, layer, line_size, shade);
    }
    count = lay_out(alone(t->text), t->room);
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

const struct { const char *name; void *function; } port_instead[] = {
    {"text_draw", language_text_draw}, {"message_show", language_message_show}, {"item_name_draw", language_item_name_draw},
    {"text_show_line", language_text_show_line}, {"text_write_line", language_text_write_line}, {"name_screen", language_name_screen},
    {0, 0},
};

/* --items 101,302: things in the bag from the beginning, all of them known. For tests. */
extern void item_make(void *place, u16 id);
extern u16 bag_add(Item *item);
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
        bag_add(&item);
        p += *p == ',';
    }
}
