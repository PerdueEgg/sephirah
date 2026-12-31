/* The settings menu's picture: 480 x 270 large dots, with the letters of the game's English texts (port/text/letters.c) and frames like those of its own menus. It becomes as large as the
 * window allows; between two dots there is one of the window that has some of both, so that all look equally large at any size. */
#include <SDL3/SDL.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "../text/text.h"
#include "../render/render.h"
#include "pixel.h"

_Static_assert((int)WIDE == (int)LAYER_WIDE && (int)HIGH == (int)LAYER_HIGH, "port/render/render.h");
static Uint32 dots[HIGH][WIDE], was[HIGH][WIDE];        /* red, green, blue, how much of it, as bytes; the colors already times that */
static SDL_Texture *picture;
static SDL_Renderer *made_for;
static int picture_wide, picture_high;

static void put(int x, int y, unsigned color) {
    unsigned char *d = (unsigned char *)&dots[y][x];
    unsigned a = color & 255;
    int k;
    if (x < 0 || y < 0 || x >= WIDE || y >= HIGH) {
        return;
    }
    for (k = 0; k < 4; k++) {
        unsigned is = k == 3 ? 255 : color >> (24 - 8 * k) & 255;
        d[k] = (is * a + d[k] * (255 - a) + 127) / 255;
    }
}

void pixel_clear(void) { memset(dots, 0, sizeof dots); }

void pixel_box(int x, int y, int w, int h, unsigned color) {
    int i, k;
    for (i = 0; i < h; i++) {
        for (k = 0; k < w; k++) {
            put(x + k, y + i, color);
        }
    }
}

/* Grey and violet, two dots each: grey is outside at the left and the top, and inside at the right and the bottom. */
void pixel_frame(int x, int y, int w, int h) {
    static const unsigned grey = 0x84847bff, violet = 0x524273ff;
    int i, k;
    pixel_box(x + 4, y + 4, w - 8, h - 8, 0x0c0a10c0);
    for (k = 0; k < 4; k++) {
        for (i = k; i < w - k; i++) {
            put(x + i, y + k, k < 2 ? grey : violet);
            put(x + i, y + h - 1 - k, k < 2 ? violet : grey);
        }
    }
    for (k = 0; k < 4; k++) {
        for (i = k + 1; i < h - k - 1; i++) {
            put(x + k, y + i, k < 2 ? grey : violet);
            put(x + w - 1 - k, y + i, k < 2 ? violet : grey);
        }
    }
    for (i = 0; i < 4; i++) {                   /* its corners are a little round */
        int cx = i & 1 ? x + w - 1 : x, cy = i & 2 ? y + h - 1 : y;
        if (cx >= 0 && cy >= 0 && cx < WIDE && cy < HIGH) {
            dots[cy][cx] = 0;
        }
    }
}

EITHER_SIDE int pixel_wide(const char *say) { return text_wide(say); }

void pixel_text(int x, int y, const char *say, unsigned color) {
    static unsigned char line[16 * WIDE];
    unsigned edge = color == PIXEL_RED ? 0x312921ff : 0x181c24ff;
    int i, k, wide = text_line(say, line, WIDE);
    for (i = 0; i < 16; i++) {
        for (k = 0; k < wide; k++) {
            unsigned char is = line[i * WIDE + k];
            if (is) {
                put(x + k, y + i, is == 3 ? edge : color);
            }
        }
    }
}

/* Where the dots of the window come from, along one side: from first[i] and the next one, with part[i] of 256 of that. */
static void places(int count, int from, short *first, short *part) {
    float by = count / (float)from;
    int i;
    for (i = 0; i < count; i++) {
        float at = (i + 0.5f) / by - 0.5f, f = floorf(at), p = (at - f - 0.5f) * (by > 1 ? by : 1) + 0.5f;
        first[i] = (short)f;
        part[i] = p <= 0 ? 0 : p >= 1 ? 256 : (short)(p * 256);
        if (first[i] < 0) {
            first[i] = part[i] = 0;
        } else if (first[i] >= from - 1) {
            first[i] = from - 2;
            part[i] = 256;
        }
    }
}

static Uint32 between(Uint32 a, Uint32 b, unsigned part) {
    Uint32 low = ((a & 0xff00ff) * (256 - part) + (b & 0xff00ff) * part) >> 8 & 0xff00ff, high = (a >> 8 & 0xff00ff) * (256 - part) + (b >> 8 & 0xff00ff) * part;
    return low | (high & 0xff00ff00);
}

/* to: 0 = OpenGL shows it (port/render/render.c); without that the same is done here */
void pixel_show(SDL_Renderer *to, int layer, int x, int y, int w, int h) {
    SDL_FRect at = {x, y, w, h};
    if (w < 2 || h < 2) {
        return;
    }
    if (!to) {
        render_layer(layer, dots[0], x, y, w, h);
        return;
    }
    if (!picture || made_for != to || picture_wide != w || picture_high != h || memcmp(dots, was, sizeof dots)) {
        short *first = malloc((w + h) * 2 * sizeof *first), *part = first + w + h;
        Uint32 *rows = malloc(w * HIGH * 4), *all = malloc(w * h * 4);
        int i, k;
        if (made_for != to || picture_wide != w || picture_high != h) {
            pixel_forget();
        }
        if (!picture) {
            picture = SDL_CreateTexture(to, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, w, h);
            SDL_SetTextureBlendMode(picture, SDL_BLENDMODE_BLEND_PREMULTIPLIED);
            SDL_SetTextureScaleMode(picture, SDL_SCALEMODE_NEAREST);
            made_for = to;
            picture_wide = w;
            picture_high = h;
        }
        places(w, WIDE, first, part);
        for (i = 0; i < HIGH; i++) {
            for (k = 0; k < w; k++) {
                rows[i * w + k] = between(dots[i][first[k]], dots[i][first[k] + 1], part[k]);
            }
        }
        places(h, HIGH, first, part);
        for (i = 0; i < h; i++) {
            Uint32 *a = rows + first[i] * w, *b = a + w, *d = all + i * w;
            if (part[i] == 0 || part[i] == 256) {
                memcpy(d, part[i] ? b : a, w * 4);
                continue;
            }
            for (k = 0; k < w; k++) {
                d[k] = between(a[k], b[k], part[i]);
            }
        }
        SDL_UpdateTexture(picture, 0, all, w * 4);
        memcpy(was, dots, sizeof was);
        free(all);
        free(rows);
        free(first);
    }
    SDL_RenderTexture(to, picture, 0, &at);
}

void pixel_forget(void) {
    SDL_DestroyTexture(picture);
    picture = 0;
    made_for = 0;
}
