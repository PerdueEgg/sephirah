/* Draws a line of Latin letters into dots of two bits, as the game's own letters are: 1 = the letter, 3 = its dark edge. */
#include <string.h>
#include "letters.h"
#include "../host/settings.h"
#include "text.h"

/* The signs that the game's font has and ours has not, by their place in it. */
static const struct { unsigned sign; short place, wide; } game_signs[] = {
    {0x25cb, 0, 15}, {0x25a1, 0, 15}, {0x25b3, 0, 15}, {0xd7, 0, 15}, {0x25b2, 0, 15}, {0x25bc, 0, 15},
};
static short places[6];
static const unsigned char *game_font;

void text_game_font(const unsigned char *font, const short signs[6]) {
    game_font = font;
    memcpy(places, signs, sizeof places);
}

static unsigned next_letter(const char **p) {
    const unsigned char *s = (const unsigned char *)*p;
    unsigned c = s[0];
    int more = c >= 0xe0 ? 2 : c >= 0xc0 ? 1 : 0;
    if (more) {
        c &= more == 2 ? 15 : 31;
    }
    for (s++; more && *s; more--) {
        c = c << 6 | (*s++ & 63);
    }
    *p = (const char *)s;
    return c;
}

static int sign_of(unsigned c) {
    int i;
    for (i = 0; i < 6; i++) {
        if (game_signs[i].sign == c) {
            return i;
        }
    }
    return -1;
}

/* U+E100 and on: the letters of the game's own font, by their place in it (port/sdk/language.c, for the Japanese name of a thing) */
static int own_place(unsigned c) { return game_font && c >= 0xe100 && c < 0xe100 + 72 * 16 ? (int)(c - 0xe100) : -1; }

/* ---- the small pictures for the kinds of things, from the English patch ---- */

/* In a text they are the signs U+E077 to U+E096: the patch's own places in its font, each 8 dots wide, two for a picture. */
static const unsigned char *fan_font;
void text_fan_font(const unsigned char *font) { fan_font = font; }
int text_icons(void) { return fan_font && settings.item_icons; }
static int picture_of(unsigned c) { return fan_font && c >= 0xe077 && c <= 0xe096 ? c - 0xe000 : 0; }

static int letter_wide(unsigned c) { return c >= 32 && c < 127 ? letters[c - 32][0] : sign_of(c) >= 0 ? game_signs[sign_of(c)].wide : picture_of(c) ? 8 : own_place(c) >= 0 ? 16 : 0; }

EITHER_SIDE int text_wide(const char *text) {
    int wide = 0;
    while (*text && *text != '|') {
        wide += letter_wide(next_letter(&text));
    }
    return wide + 1;
}

/* Returns how wide it is. The dots are one byte each; room is the length of a line of them, and nothing goes past it. */
EITHER_SIDE int text_line(const char *text, unsigned char *to, int room) { return text_line_at(text, to, room, 0); }

EITHER_SIDE int text_line_at(const char *text, unsigned char *to, int room, int x) {
    int i, row, column;
    memset(to, 0, room * 16);
    while (*text && *text != '|') {
        unsigned c = next_letter(&text);
        if (c > 32 && c < 127) {
            for (row = 0; row < 16; row++) {
                for (column = 0; column < 16; column++) {
                    if (letters[c - 32][1 + row] & 0x8000 >> column && x + column < room) {
                        to[row * room + x + column] = 1;
                    }
                }
            }
        } else if (((i = sign_of(c)) >= 0 || own_place(c) >= 0) && game_font) {
            const unsigned char *from = game_font + (i >= 0 ? places[i] : own_place(c)) * 64;
            for (row = 0; row < 16; row++) {
                for (column = 0; column < 16; column++) {
                    int dot = from[((row >> 3) * 2 + (column >> 3)) * 16 + (row & 7) * 2 + (column >> 2 & 1)] >> (6 - 2 * (column & 3)) & 3;
                    if ((dot == 1 || dot == 2) && x + column < room) {
                        to[row * room + x + column] = dot;
                    }
                }
            }
        }
        for (row = 0; row < 16 && picture_of(c); row++) {
            for (column = 0; column < 8 && x + column < room; column++) {
                to[row * room + x + column] = fan_font[picture_of(c) * 64 + (row / 8) * 16 + row % 8 * 2 + column / 4] >> (6 - 2 * (column % 4)) & 3;
            }
        }
        x += letter_wide(c);
    }
    for (row = 0; row < 16; row++) {
        for (column = 0; column < room; column++) {
            int near = 0, a, b;
            if (to[row * room + column]) {
                continue;
            }
            for (a = -1; a < 2; a++) {
                for (b = -1; b < 2; b++) {
                    if (row + a >= 0 && row + a < 16 && column + b >= 0 && column + b < room) {
                        near |= to[(row + a) * room + column + b] & 1 || to[(row + a) * room + column + b] == 2;
                    }
                }
            }
            if (near) {
                to[row * room + column] = 4;    /* (3 only at the end, so that an edge has no edge) */
            }
        }
    }
    for (i = 0; i < room * 16; i++) {
        to[i] = to[i] == 4 ? 3 : to[i];
    }
    x++;
    return x < room ? x : room;
}
