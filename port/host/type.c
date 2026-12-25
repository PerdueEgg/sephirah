/* The letters of the settings menu: drawn from their outlines at the size that the window needs, with soft edges. The font is Source Sans 3 (OFL, third_party/fonts), cut down to
 * the letters that are needed; stb_truetype (public domain, third_party/stb) makes pictures of them. */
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
#define EM 15.5f                                /* how high a line of letters is, in the menu's own dots */
#define ACROSS 512
extern const unsigned char text_menu_font[];
static stbtt_fontinfo font;
static SDL_Texture *picture;
static float made_for, wide[COUNT], above;
static struct { short x, y, w, h, left, top; } at[COUNT];

static void ready(void) {
    int i, up, down, gap, w, side;
    if (above) {
        return;
    }
    stbtt_InitFont(&font, text_menu_font, 0);
    stbtt_GetFontVMetrics(&font, &up, &down, &gap);
    above = up * stbtt_ScaleForPixelHeight(&font, EM);
    for (i = 0; i < COUNT; i++) {
        stbtt_GetCodepointHMetrics(&font, FIRST + i, &w, &side);
        wide[i] = w * stbtt_ScaleForPixelHeight(&font, EM);
    }
}

float type_wide(const char *say) {
    float x = 0;
    ready();
    for (; *say; say++) {
        x += *say >= FIRST && *say < 127 ? wide[*say - FIRST] : 0;
    }
    return x;
}

static void make(SDL_Renderer *to, float scale) {
    float size = stbtt_ScaleForPixelHeight(&font, EM * scale);
    int i, x = 1, y = 1, row = 0, across = scale > 3 ? 2 * ACROSS : ACROSS, down;
    unsigned char *one, *all;
    for (i = 0; i < COUNT; i++) {
        int x0, y0, x1, y1;
        stbtt_GetCodepointBitmapBox(&font, FIRST + i, size, size, &x0, &y0, &x1, &y1);
        if (x + x1 - x0 + 1 > across) {
            x = 1;
            y += row + 1;
            row = 0;
        }
        at[i].x = x, at[i].y = y, at[i].w = x1 - x0, at[i].h = y1 - y0, at[i].left = x0, at[i].top = y0;
        x += x1 - x0 + 1;
        row = y1 - y0 > row ? y1 - y0 : row;
    }
    down = y + row + 1;
    one = calloc(across * down, 1);
    all = malloc(across * down * 4);
    for (i = 0; i < COUNT; i++) {
        stbtt_MakeCodepointBitmap(&font, one + at[i].y * across + at[i].x, at[i].w, at[i].h, across, size, size, FIRST + i);
    }
    for (i = 0; i < across * down; i++) {
        all[i * 4] = all[i * 4 + 1] = all[i * 4 + 2] = 255;
        all[i * 4 + 3] = one[i];
    }
    SDL_DestroyTexture(picture);
    picture = SDL_CreateTexture(to, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, across, down);
    SDL_UpdateTexture(picture, 0, all, across * 4);
    SDL_SetTextureBlendMode(picture, SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(picture, SDL_SCALEMODE_NEAREST);
    free(one);
    free(all);
    made_for = scale;
}

void type_draw(SDL_Renderer *to, float left, float top, float scale, const char *say, unsigned color) {
    float line;
    ready();
    if (!picture || made_for != scale) {
        make(to, scale);
    }
    SDL_SetTextureColorMod(picture, color >> 24, color >> 16, color >> 8);
    SDL_SetTextureAlphaMod(picture, color);
    line = floorf(top + above * scale + 0.5f);
    for (; *say; say++) {
        int i = *say - FIRST;
        if (i >= 0 && i < COUNT) {
            SDL_FRect from = {at[i].x, at[i].y, at[i].w, at[i].h}, place = {floorf(left + 0.5f) + at[i].left, line + at[i].top, at[i].w, at[i].h};
            SDL_RenderTexture(to, picture, &from, &place);
            left += wide[i] * scale;
        }
    }
}

void type_forget(void) {
    SDL_DestroyTexture(picture);
    picture = 0;
}
