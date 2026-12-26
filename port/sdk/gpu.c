#include "types.h"
#include "sdk/psx.h"
#include "../gpu/gpu.h"
#include "../host/settings.h"
#include "../render/exact.h"
/* Sony's drawing library (libgpu) on the software picture of the console's graphics chip in port/gpu, which comes from Zeptar.
 * It draws at once, so there is never anything to wait for. */

void ResetGraph(s32 mode) {
    if (mode != 1) {
        gpu_reset();
    }
}

void SetDispMask(s32 on) { gpu_set_display_enabled(on != 0); }
s32 DrawSync(s32 mode) { return 0; }

void LoadImage(RECT *area, void *data) {
    if (area->w > 0 && area->h > 0) {
        gpu_load_image(area->x, area->y, area->w, area->h, data);
    }
}

s32 StoreImage(RECT *area, void *data) {
    if (area->w > 0 && area->h > 0) {
        gpu_store_image(area->x, area->y, area->w, area->h, data);
    }
    return 0;
}

/* Fills an area; one that does not begin and end at multiples of 64 is drawn as a rectangle, as the library does it. */
void ClearImage(RECT *area, u8 r, u8 g, u8 b) {
    s32 w = area->w < 0 ? 0 : area->w > 1023 ? 1023 : area->w, h = area->h < 0 ? 0 : area->h > 511 ? 511 : area->h, n = 0;
    u32 code[12], color = r | g << 8 | b << 16, at = (u32)(u16)area->y << 16 | (u16)area->x, size = (u32)h << 16 | (u16)w;
    if (!(area->x & 63) && !(w & 63)) {
        code[n++] = 0xe6000000;
        code[n++] = 0x02000000 | color;
        code[n++] = at;
        code[n++] = size;
    } else {
        code[n++] = 0xe3000000;
        code[n++] = 0xe4ffffff;
        code[n++] = 0xe5000000;
        code[n++] = 0xe6000000;
        code[n++] = 0x60000000 | color;
        code[n++] = at;
        code[n++] = size;
        code[n++] = 0xe3000000 | gpu_info(3);
        code[n++] = 0xe4000000 | gpu_info(4);
        code[n++] = 0xe5000000 | gpu_info(5);
    }
    gpu_gp0(code, n);
}

void SetDefDrawEnv(DRAWENV *env, s32 x, s32 y, s32 w, s32 h) {
    env->clip.x = env->offset[0] = x;
    env->clip.y = env->offset[1] = y;
    env->clip.w = w;
    env->clip.h = h;
    env->window.x = env->window.y = env->window.w = env->window.h = 0;
    env->page = 10;
    env->dither = 1;
    env->draw_shown = h < 289;
    env->clear = env->r = env->g = env->b = 0;
}

void SetDefDispEnv(DISPENV *env, s32 x, s32 y, s32 w, s32 h) {
    env->shown.x = x;
    env->shown.y = y;
    env->shown.w = w;
    env->shown.h = h;
    env->screen.x = env->screen.y = env->screen.w = env->screen.h = 0;
    env->interlaced = env->rgb24 = env->pad0 = env->pad1 = 0;
}

static s32 inside(s32 v, s32 most) { return v < 0 ? 0 : v > most ? most : v; }

/* The commands that set up what a DRAWENV says. */
static s32 environment(u32 *code, DRAWENV *env) {
    s32 n = 0;
    code[n++] = 0xe3000000 | inside(env->clip.x, 1023) | inside(env->clip.y, 511) << 10;
    code[n++] = 0xe4000000 | inside(env->clip.x + env->clip.w - 1, 1023) | inside(env->clip.y + env->clip.h - 1, 511) << 10;
    code[n++] = 0xe5000000 | (env->offset[0] & 0x7ff) | (env->offset[1] & 0x7ff) << 11;
    code[n++] = 0xe1000000 | (env->dither ? 0x200 : 0) | (env->draw_shown ? 0x400 : 0) | (env->page & 0x9ff);
    code[n++] = 0xe2000000 | (-env->window.w & 0xff) >> 3 | (-env->window.h & 0xff) >> 3 << 5 | (env->window.x >> 3 & 31) << 10 | (env->window.y >> 3 & 31) << 15;
    code[n++] = 0xe6000000;
    if (env->clear) {
        s32 w = inside(env->clip.w, 1023), h = inside(env->clip.h, 511), whole = !(env->clip.x & 63) && !(w & 63);
        code[n++] = (whole ? 0x02000000 : 0x60000000) | env->r | env->g << 8 | env->b << 16;
        code[n++] = whole ? (u32)(u16)env->clip.y << 16 | (u16)env->clip.x : (u32)(u16)(env->clip.y - env->offset[1]) << 16 | (u16)(env->clip.x - env->offset[0]);
        code[n++] = (u32)h << 16 | w;
    }
    return n;
}

void PutDrawEnv(DRAWENV *env) {
    u32 code[12];
    gpu_gp0(code, environment(code, env));
}

void SetDrawEnv(DR_ENV *to, DRAWENV *env) { setlen(to, environment(to->code, env)); }
/* The films say 224 lines, but the console shows 240 whatever is said: 8 black ones, the film, 8 black ones. */
void PutDispEnv(DISPENV *env) { gpu_set_display(env->shown.x, env->shown.y, env->shown.w, env->rgb24 && env->shown.h == 224 ? 240 : env->shown.h, env->interlaced, env->rgb24); }

/* ---- lists of things to draw: each begins with the length and 24 bits of the next one's address ---- */

void ClearOTag(u32 *table, s32 count) {
    s32 i;
    for (i = 0; i < count - 1; i++) {
        table[i] = (u32)&table[i + 1] & 0xffffff;
    }
    table[count - 1] = 0xffffff;
}

void ClearOTagR(u32 *order, s32 count) {
    s32 i;
    for (i = count - 1; i > 0; i--) {
        order[i] = (u32)&order[i - 1] & 0xffffff;
    }
    order[0] = 0xffffff;
}

void AddPrim(void *order, void *primitive) {
    setaddr(primitive, getaddr(order));
    setaddr(order, primitive);
}

void AddPrims(void *order, void *first, void *last) {
    setaddr(last, getaddr(order));
    setaddr(order, first);
}

void DrawOTag(u32 *order) {
    extern s32 g_light_table[];
    settings.dark_now = g_light_table[80] >= 0xf00;       /* nothing is left of the light at 320: darkness */
    gpu_draw_otag(order);
    exact_next_picture();
}

/* ---- */

void SetPolyF4(POLY_F4 *p) { setlen(p, 5); setcode(p, 0x28); }
void SetLineF3(void *p) { setlen((POLY_F4 *)p, 6); setcode((POLY_F4 *)p, 0x4c); ((u32 *)p)[6] = 0x55555555; }
void SetPolyFT4(POLY_FT4 *p) { setlen(p, 9); setcode(p, 0x2c); }
void SetPolyG4(POLY_G4 *p) { setlen(p, 8); setcode(p, 0x38); }
void SetPolyGT4(POLY_GT4 *p) { setlen(p, 12); setcode(p, 0x3c); }

void SetSemiTrans(void *p, s32 on) {
    if (on) {
        ((u8 *)p)[7] |= 2;
    } else {
        ((u8 *)p)[7] &= ~2;
    }
}

void SetDrawTPage(DR_MODE *p, s32 on_shown, s32 dither, u16 page) {
    setlen(p, 1);
    p->code[0] = 0xe1000000 | (dither ? 0x200 : 0) | (on_shown ? 0x400 : 0) | (page & 0x9ff);
}

u16 GetTPage(s32 mode, s32 blend, s32 x, s32 y) { return (mode & 3) << 7 | (blend & 3) << 5 | (y & 0x100) >> 4 | (x & 0x3ff) >> 6; }
u16 GetClut(s32 x, s32 y) { return y << 6 | (x >> 4 & 0x3f); }

void SetSprt(void *p) { setlen((POLY_F4 *)p, 4); setcode((POLY_F4 *)p, 0x64); }
void DrawPrim(void *primitive) { gpu_draw_prim(primitive); }

/* Pictures in Sony's TIM format: 0x10, the kind (3 bits = dots of 4, 8, 16 or 24 bits; 8 = has a table of colors), then blocks of length, place, contents. */
typedef struct { u32 mode; RECT *colors_at; u32 *colors; RECT *at; u32 *dots; } TimImage;
static u32 *g_tim;
void OpenTIM(u32 *tim) { g_tim = tim; }

TimImage *ReadTIM(TimImage *image) {
    u32 *p = g_tim;
    if (*p++ != 0x10) {
        return 0;
    }
    image->mode = *p++;
    image->colors_at = 0;
    image->colors = 0;
    if (image->mode & 8) {
        image->colors_at = (RECT *)&p[1];
        image->colors = &p[3];
        p += *p / 4;
    }
    image->at = (RECT *)&p[1];
    image->dots = &p[3];
    g_tim = p + *p / 4;
    return image;
}
