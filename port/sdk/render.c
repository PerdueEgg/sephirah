#include "types.h"
#include "globals.h"
#include "sdk/psx.h"
#include "../host/settings.h"
#include "../render/exact.h"
#include "../render/render.h"
/* The new picture's part inside the game's own way of drawing: functions that stand in for the game's (port/host/patch.c), so that nothing is lost that the
 * high resolution can use. */

extern void n_game_quad_add_16(POLY_GT4 *from, POLY_GT4 *p, u32 *order);
extern void n_game_quad_add_4(POLY_GT4 *from, POLY_GT4 *p, u32 *order);
extern void n_game_picture_split(POLY_GT4 *from, POLY_GT4 *a, POLY_GT4 *b, POLY_GT4 *c, POLY_GT4 *d);

/* Faces that are too big for the console in one piece are not for us. */
void render_quad_add_16(POLY_GT4 *from, POLY_GT4 *p, u32 *order) {
    if (render_on()) {
        AddPrim(order, from);
    } else {
        n_game_quad_add_16(from, p, order);
    }
}

void render_quad_add_4(POLY_GT4 *from, POLY_GT4 *p, u32 *order) {
    if (render_on()) {
        AddPrim(order, from);
    } else {
        n_game_quad_add_4(from, p, order);
    }
}

static u8 *corner(POLY_GT4 *p, s32 n) { return (u8 *)p + 12 + 12 * n; }

typedef struct { float u, v; } Dot;
static void corner_set(POLY_GT4 *p, s32 n, float u, float v, const u8 *whole) {
    u8 *at = corner(p, n);
    Exact *e = exact_new(at, *(u32 *)at);
    e->is.dot.u = u;
    e->is.dot.v = v;
    e->is.dot.least_u = whole[0];
    e->is.dot.least_v = whole[1];
    e->is.dot.most_u = whole[2];
    e->is.dot.most_v = whole[3];
}

/* A face is cut into four: the console rounds the places in the picture to whole dots. */
void render_picture_split(POLY_GT4 *from, POLY_GT4 *a, POLY_GT4 *b, POLY_GT4 *c, POLY_GT4 *d) {
    Dot at[4], middle;
    u8 whole[4] = {255, 255, 0, 0};
    s32 n;
    const Exact *e;
    for (n = 0; n < 4 && (e = exact_find(corner(from, n), 0xffff)); n++) {
        at[n].u = e->is.dot.u;
        at[n].v = e->is.dot.v;
        memcpy(whole, &e->is.dot.least_u, 4);
    }
    if (n < 4) {                                /* the first cut */
        whole[0] = whole[1] = 255;
        whole[2] = whole[3] = 0;
        for (n = 0; n < 4; n++) {
            u8 *t = corner(from, n);
            whole[0] = t[0] < whole[0] ? t[0] : whole[0];
            whole[1] = t[1] < whole[1] ? t[1] : whole[1];
            whole[2] = t[0] > whole[2] ? t[0] : whole[2];
            whole[3] = t[1] > whole[3] ? t[1] : whole[3];
        }
        for (n = 0; n < 4; n++) {               /* the last dot belongs to the picture as well */
            u8 *t = corner(from, n);
            at[n].u = t[0] + (t[0] == whole[2] && whole[2] > whole[0]);
            at[n].v = t[1] + (t[1] == whole[3] && whole[3] > whole[1]);
        }
    }
    n_game_picture_split(from, a, b, c, d);
#define BETWEEN(i, k) (at[i].u + at[k].u) / 2, (at[i].v + at[k].v) / 2
    middle.u = (at[0].u + at[1].u + at[2].u + at[3].u) / 4;
    middle.v = (at[0].v + at[1].v + at[2].v + at[3].v) / 4;
    corner_set(a, 0, at[0].u, at[0].v, whole);
    corner_set(a, 1, BETWEEN(0, 1), whole);
    corner_set(a, 2, BETWEEN(0, 2), whole);
    corner_set(a, 3, middle.u, middle.v, whole);
    corner_set(b, 0, BETWEEN(0, 1), whole);
    corner_set(b, 1, at[1].u, at[1].v, whole);
    corner_set(b, 2, middle.u, middle.v, whole);
    corner_set(b, 3, BETWEEN(1, 3), whole);
    corner_set(c, 0, BETWEEN(0, 2), whole);
    corner_set(c, 1, middle.u, middle.v, whole);
    corner_set(c, 2, at[2].u, at[2].v, whole);
    corner_set(c, 3, BETWEEN(2, 3), whole);
    corner_set(d, 0, middle.u, middle.v, whole);
    corner_set(d, 1, BETWEEN(1, 3), whole);
    corner_set(d, 2, BETWEEN(2, 3), whole);
    corner_set(d, 3, at[3].u, at[3].v, whole);
}
