/* The letters of the movie subtitles: drawn from their outlines at the size that the window needs, each with a black border that follows its shape and has a soft edge. The font is
 * Belleza (OFL, third_party/fonts), cut down to the letters that are needed; stb_truetype (public domain, third_party/stb) makes pictures of them. */
#include <SDL3/SDL.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "type.h"
#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "../../third_party/stb/stb_truetype.h"
#pragma GCC diagnostic pop

#define FIRST 32
#define COUNT 95
#define EM 14.8f                                /* how high a line of letters is, in dots of a picture 240 high */
#define BORDER 1.35f                            /* the black around them, in the same dots; the outer half of it fades */
#define THICKER 0.09f                           /* the font has only thin letters: so much is added on each side */
#define CLOSER 0.12f                            /* and they stand so much closer */
#define FINE 4                                  /* they are thickened in pictures so many times larger */
#define ACROSS 512
extern const unsigned char text_film_font[];
static stbtt_fontinfo font;
static SDL_Texture *picture, *borders;
static float made_for, wide[COUNT], above;
static struct { short x, y, w, h, left, top, made; } at[COUNT];
static float border;                            /* of the size that is made */
static int room;                                /* around each letter, for its border */

static void ready(void) {
    int i, up, down, gap, w, side;
    if (above) {
        return;
    }
    stbtt_InitFont(&font, text_film_font, 0);
    stbtt_GetFontVMetrics(&font, &up, &down, &gap);
    above = up * stbtt_ScaleForPixelHeight(&font, EM);
    for (i = 0; i < COUNT; i++) {
        stbtt_GetCodepointHMetrics(&font, FIRST + i, &w, &side);
        wide[i] = w * stbtt_ScaleForPixelHeight(&font, EM) - CLOSER;
    }
}

/* how far it is to the next letter */
static float step(const char *say) {
    int i = *say - FIRST;
    return i < 0 || i >= COUNT ? 0 : wide[i] + (say[1] ? stbtt_GetCodepointKernAdvance(&font, *say, say[1]) * stbtt_ScaleForPixelHeight(&font, EM) : 0);
}

float type_wide(const char *say) {
    float x = 0;
    ready();
    for (; *say; say++) {
        x += step(say);
    }
    return x;
}

/* A picture whose shapes are larger all around: fully by `whole` dots, and fading until `until`. */
static void grow(const unsigned char *from, unsigned char *to, int w, int h, float whole, float until) {
    static short dx[1024], dy[1024];
    static int part[1024];
    int x, y, k, n = 0, r = (int)ceilf(until);
    r = r > 15 ? 15 : r;
    for (y = -r; y <= r; y++) {
        for (x = -r; x <= r; x++) {
            float away = sqrtf((float)(x * x + y * y)), p = away <= whole ? 1 : (until - away) / (until - whole);
            if (p > 0) {
                dx[n] = x, dy[n] = y, part[n++] = (int)(p * 256);
            }
        }
    }
    memset(to, 0, w * h);
    for (y = 0; y < h; y++) {
        for (x = 0; x < w; x++) {
            int is = from[y * w + x];
            for (k = 0; is && k < n; k++) {
                int tx = x + dx[k], ty = y + dy[k], v = is * part[k] >> 8;
                if (tx >= 0 && tx < w && ty >= 0 && ty < h && to[ty * w + tx] < v) {
                    to[ty * w + tx] = v;
                }
            }
        }
    }
}

static SDL_Texture *empty(SDL_Renderer *to, int across, int down) {
    unsigned char *all = calloc(across * down, 4);
    SDL_Texture *made = SDL_CreateTexture(to, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, across, down);
    SDL_UpdateTexture(made, 0, all, across * 4);
    SDL_SetTextureBlendMode(made, SDL_BLENDMODE_BLEND);
    free(all);
    return made;
}

static void put_letter(SDL_Texture *into, int i, const unsigned char *is) {
    int n = at[i].w * at[i].h, k;
    unsigned char *all = malloc(n * 4);
    for (k = 0; k < n; k++) {
        all[k * 4] = all[k * 4 + 1] = all[k * 4 + 2] = 255;
        all[k * 4 + 3] = is[k];
    }
    SDL_UpdateTexture(into, &(SDL_Rect){at[i].x, at[i].y, at[i].w, at[i].h}, all, at[i].w * 4);
    free(all);
}

/* Where each letter of this size will be. */
static void make(SDL_Renderer *to, float scale) {
    float size = stbtt_ScaleForPixelHeight(&font, EM * scale);
    int i, x = 0, y = 0, row = 0, across = scale > 3 ? 4 * ACROSS : 2 * ACROSS;
    border = BORDER * scale;
    border = border < 1.5f ? 1.5f : border > 14 ? 14 : border;
    room = (int)ceilf(border) + 2;
    for (i = 0; i < COUNT; i++) {
        int x0, y0, x1, y1;
        stbtt_GetCodepointBitmapBox(&font, FIRST + i, size, size, &x0, &y0, &x1, &y1);
        x0 -= room, y0 -= room, x1 += room, y1 += room;
        if (x + x1 - x0 > across) {
            x = 0;
            y += row;
            row = 0;
        }
        at[i].x = x, at[i].y = y, at[i].w = x1 - x0, at[i].h = y1 - y0, at[i].left = x0, at[i].top = y0, at[i].made = 0;
        x += x1 - x0;
        row = y1 - y0 > row ? y1 - y0 : row;
    }
    type_forget();
    picture = empty(to, across, y + row);
    borders = empty(to, across, y + row);
    made_for = scale;
}

/* A letter is drawn when it is needed for the first time. */
static void letter(int i) {
    float size = stbtt_ScaleForPixelHeight(&font, EM * made_for) * FINE, more = THICKER * made_for * FINE;
    int across = at[i].w, down = at[i].h, w = across * FINE, h = down * FINE, n, k;
    unsigned char *fine = calloc(w * h, 1), *fat = malloc(w * h), *one = malloc(across * down), *edge = malloc(across * down);
    stbtt_MakeCodepointBitmap(&font, fine + room * FINE * w + room * FINE, w - 2 * room * FINE, h - 2 * room * FINE, w, size, size, FIRST + i);
    grow(fine, fat, w, h, more, more + 1);
    for (n = 0; n < across * down; n++) {
        int sum = 0;
        for (k = 0; k < FINE * FINE; k++) {
            sum += fat[(n / across * FINE + k / FINE) * w + n % across * FINE + k % FINE];
        }
        one[n] = sum / (FINE * FINE);
    }
    grow(one, edge, across, down, border * 0.5f, border + 0.5f);
    put_letter(picture, i, one);
    put_letter(borders, i, edge);
    at[i].made = 1;
    free(fine);
    free(fat);
    free(one);
    free(edge);
}

/* color: of the letters; their border is black. made: the size that the letters are drawn for; a text that grows uses those of the others, larger or smaller. */
void type_draw(SDL_Renderer *to, float left, float top, float scale, float made, const char *say, unsigned color) {
    float line, x, by = scale / made;
    int k, exact = scale == made;
    const char *p;
    ready();
    if (!picture || made_for != made) {
        make(to, made);
    }
    SDL_SetTextureScaleMode(picture, exact ? SDL_SCALEMODE_NEAREST : SDL_SCALEMODE_LINEAR);
    SDL_SetTextureScaleMode(borders, exact ? SDL_SCALEMODE_NEAREST : SDL_SCALEMODE_LINEAR);
    SDL_SetTextureColorMod(borders, 0, 0, 0);
    SDL_SetTextureAlphaMod(borders, (color & 0xff) * 9 / 10);
    SDL_SetTextureColorMod(picture, color >> 24, color >> 16, color >> 8);
    SDL_SetTextureAlphaMod(picture, color);
    line = top + above * scale;
    line = exact ? floorf(line + 0.5f) : line;
    for (k = 0; k < 2; k++) {                   /* first the borders of all of them */
        for (p = say, x = left; *p; x += step(p++) * scale) {
            int i = *p - FIRST;
            if (i > 0 && i < COUNT) {
                SDL_FRect from = {at[i].x, at[i].y, at[i].w, at[i].h}, place = {(exact ? floorf(x + 0.5f) : x) + at[i].left * by, line + at[i].top * by, at[i].w * by, at[i].h * by};
                if (!at[i].made) {
                    letter(i);
                }
                SDL_RenderTexture(to, k ? picture : borders, &from, &place);
            }
        }
    }
}

void type_forget(void) {
    SDL_DestroyTexture(picture);
    SDL_DestroyTexture(borders);
    picture = borders = 0;
}
