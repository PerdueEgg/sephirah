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

/* ---- the letters of the English patch ---- */

static const unsigned char *fan_font;
void text_fan_font(const unsigned char *font) { fan_font = font; }
int text_fan(void) { return fan_font && settings.patch_font; }

/* Where a letter is in it; two: it is as wide as two. "..." is one letter. */
static int fan_place(unsigned c, const char **after, int *two) {
    static const struct { char letter; unsigned char place; } others[] = {{'.', 0xbb}, {',', 0xba}, {'?', 0xae}, {'!', 0xaf}, {':', 0xad}, {';', 0xad}, {'-', 0xf1}, {'\'', 0xb1}, {'"', 0xb2},
        {'(', 0xb4}, {')', 0xb5}, {'[', 0xb6}, {']', 0xb7}, {'<', 0xb8}, {'>', 0xb9}, {'+', 0xf0}, {'#', 0xf2}, {'*', 0xf3}, {'/', 0xf4}, {'&', 0xf5}, {'%', 0x99}, {'_', 0x73}, {'~', 0xf1}, {'=', 0xf1}};
    static const unsigned char signs[] = {0x9c, 0x9e, 0x9a, 0xa0, 0xf6, 0xf7};
    unsigned i;
    *two = 0;
    if (c >= 0xe000 && c < 0xe100) {
        return c - 0xe000;
    }
    if (c >= 'a' && c <= 'z') {
        return 0xd6 + c - 'a';
    }
    if (c >= 'A' && c <= 'Z') {
        return 0xbc + c - 'A';
    }
    if (c >= '0' && c <= '9') {
        return 0xa2 + c - '0';
    }
    if (c == '.' && after && (*after)[0] == '.' && (*after)[1] == '.') {
        *after += 2;
        return 0xac;
    }
    for (i = 0; i < sizeof others / sizeof *others; i++) {
        if ((unsigned char)others[i].letter == c) {
            return others[i].place;
        }
    }
    if (sign_of(c) >= 0) {
        *two = sign_of(c) < 4;
        return signs[sign_of(c)];
    }
    return 0;
}

static int fan_line(const char *text, unsigned char *to, int room, int x) {
    int row, column, two, open = 1;
    if (to) {
        memset(to, 0, room * 16);
    }
    while (*text && *text != '|') {
        unsigned c = next_letter(&text);
        int place = fan_place(c, &text, &two);
        if (c == '"') {
            place += !open;
            open = !open;
        }
        for (row = 0; row < 16 && to && place; row++) {
            for (column = 0; column < 8 << two; column++) {
                if (x + column < room) {
                    to[row * room + x + column] = fan_font[(place + column / 8) * 64 + (row / 8) * 16 + row % 8 * 2 + column % 8 / 4] >> (6 - 2 * (column % 4)) & 3;
                }
            }
        }
        x += 8 << two;
    }
    return to && x > room ? room : x;
}

static int letter_wide(unsigned c) { return c >= 32 && c < 127 ? letters[c - 32][0] : sign_of(c) >= 0 ? game_signs[sign_of(c)].wide : 0; }

int text_wide(const char *text) {
    int wide = 0;
    if (text_fan()) {
        return fan_line(text, 0, 0, 0);
    }
    while (*text && *text != '|') {
        wide += letter_wide(next_letter(&text));
    }
    return wide + 1;
}

/* Returns how wide it is. The dots are one byte each; room is the length of a line of them, and nothing goes past it. */
int text_line(const char *text, unsigned char *to, int room) { return text_line_at(text, to, room, 0); }

int text_line_at(const char *text, unsigned char *to, int room, int x) {
    int i, row, column;
    if (text_fan()) {
        return fan_line(text, to, room, x);
    }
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
        } else if ((i = sign_of(c)) >= 0 && game_font) {
            const unsigned char *from = game_font + places[i] * 64;
            for (row = 0; row < 16; row++) {
                for (column = 0; column < 16; column++) {
                    int dot = from[((row >> 3) * 2 + (column >> 3)) * 16 + (row & 7) * 2 + (column >> 2 & 1)] >> (6 - 2 * (column & 3)) & 3;
                    if ((dot == 1 || dot == 2) && x + column < room) {
                        to[row * room + x + column] = dot;
                    }
                }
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
