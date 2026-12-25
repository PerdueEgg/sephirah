#include <math.h>
#include "types.h"
#include "globals.h"
#include "scene.h"
#include "math3d.h"
#include "frame.h"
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

/* ---- the shape of the picture ----
 *
 * The game's 384 dots across are as wide as they are high, in the 3D view as in the drawings: 16 to 10. For a wider picture the 3D view is pressed together
 * across so that more of the world falls on the 384 (all of the game's questions whether something is to be seen stay right), and the new picture pulls it
 * apart again. What is flat is pressed too, dot by dot, and so keeps its shape; here is said where it goes. */

extern void n_game_scene_begin(void);
extern void n_game_scene_end(void);
extern void n_frame_draw(void);
extern s32 n_vector_dot_short(VECTOR *a, VECTOR *b);
extern DrawJob *n_game_part_draw(DrawJob *view, TexturedModel *model, Matrix *m, Vec3 *scale, s16 picture, u32 page, s32 colors, u16 mode);
extern s32 n_game_model_show(DrawJob *view, TexturedModel *model, SVec3 *turn, Vec3 *pos, Vec3 *scale, s16 picture, s32 page, s32 colors, u16 mode);
extern s32 n_game_model_draw(DrawJob *view, TexturedModel *model, SVec3 *turn, Vec3 *pos, Vec3 *scale, s16 picture, s32 page, s32 colors, u16 mode);
extern void n_game_job_run(DrawJob *job, Matrix *m);
extern void point_transform(VECTOR *in, Matrix *m, VECTOR *out);
extern void CompMatrixLV(Matrix *a, Matrix *b, Matrix *out);
extern void job_run(DrawJob *job, Matrix *m);
extern u16 g_job_count;
extern DrawJob *g_next_job;
extern s32 g_fog_far, g_cut_once, g_cut_twice, g_size_scale, g_screen_z, g_scene_floor;
extern __declspec(data) DrawJob g_view;
extern __declspec(data) Matrix g_model_turn;
extern __declspec(data) s32 g_game_flags;
extern __declspec(data) Vec3 g_square_at;
extern s32 g_square_distance;
extern DepthNode *g_depth_node;
#define BAG_OPEN 0x20
#define MORE_FRAMES 9
static s32 g_more_used;                         /* (see render_part_draw) */
static s32 g_scene_drawn;                       /* the world is behind what is flat */

void render_scene_begin(void) {
    s32 n, by = render_squeeze();
    static DepthNode nodes[(MORE_FRAMES + 1) * 1020];
    g_more_used = 0;
    ((Frame *)0x80800000 + g_frame_index * MORE_FRAMES)->used = 0;
    n_game_scene_begin();
    if (render_on()) {
        g_depth_node = nodes;                   /* the game's own are for 1,020 faces */
    }
    if (by != 0x1000) {
        for (n = 0; n < 3; n++) {
            g_view.m.m[0][n] = g_view.m.m[0][n] * by + 0x800 >> 12;
        }
        g_view.m.t[0] = (s32)((long long)g_view.m.t[0] * by >> 12);
    }
}

/* Is a ball in the picture? Its place as the camera has it, with what is across pressed together. */
static s32 in_picture(float x, float y, float z, float size) {
    float by = render_squeeze() / 4096.0f, wide = 0.5f / by;                /* 192 dots to the side, 120 down, 384 to the plane */
    x = fabsf(x) / by;
    y = fabsf(y);
    return z > -size && x - z * wide < size * sqrtf(1 + wide * wide) && y - z * 0.3125f < size * 1.05f;
}

/* The square that comes next (g_square_at). The game asks only how far its middle is from straight ahead, which leaves holes at the sides, in a wide
 * picture more than in the console's. */
s32 render_square_ahead(VECTOR *a, VECTOR *b) {
    VECTOR at;
    if (!render_on()) {
        return n_vector_dot_short(a, b);
    }
    point_transform((VECTOR *)&g_square_at, &g_view.m, &at);
    g_square_distance = at.vz;                  /* the game looks at this next: not farther than 51 */
    return in_picture(at.vx, 0, at.vz, 9 * 65536.0f) ? 0x1000 : 0;          /* 5.7 to its corner; things stand out of it */
}

/* The console has room for 1,020 faces and 192 models in a picture. With more of the world to be seen that is not enough: what the floor is made of gets
 * room of its own, and gives its place in the list of models back. */
static s32 enough_seen(TexturedModel *model, VECTOR *at, Vec3 *scale, s32 *distance) {
    VECTOR way;
    float larger = 1;
    s32 radius = fixed_mul(model->radius, g_size_scale), z = at->vz;
    if (scale) {
        larger = (scale->x > scale->y ? scale->x > scale->z ? scale->x : scale->z : scale->y > scale->z ? scale->y : scale->z) / 4096.0f;
        larger = larger < 1 ? 1 : larger;
    }
    if (z - radius > g_fog_far || !in_picture(at->vx, at->vy, z, radius * larger)) {        /* the dark goes by the depth: so does this */
        return 0;
    }
    at->vz += radius;
    *distance = vector_normalize(at, &way) - radius;
    return *distance >= -g_screen_z - model->radius;
}

static void job_fill(DrawJob *job, TexturedModel *model, Vec3 *scale, s16 picture, s32 page, s32 colors, u16 mode) {
    job->model = model;
    job->size_x = scale ? scale->x : 0x1000;
    job->size_y = scale ? scale->y : 0x1000;
    job->size_z = scale ? scale->z : 0x1000;
    job->picture = picture;
    job->page = page;
    job->colors = colors;
    job->mode = mode;
    job->is_frame = 0;
}

/* A part of what the floor is made of. */
DrawJob *render_part_draw(DrawJob *view, TexturedModel *model, Matrix *m, Vec3 *scale, s16 picture, u32 page, s32 colors, u16 mode) {
    static DrawJob job;
    Frame *frame = g_frame, *more;
    VECTOR at = {0, 0, 0};
    s32 distance;
    if (!render_on()) {
        return n_game_part_draw(view, model, m, scale, picture, page, colors, mode);
    }
    if (!model) {
        return &job;
    }
    job.m = view->m;
    point_transform(&at, m, &at);
    at.vx <<= 6;
    at.vy <<= 6;
    at.vz <<= 6;
    point_transform(&at, &job.m, &at);
    if (!enough_seen(model, &at, scale, &distance)) {
        return &job;
    }
    if (at.vy > g_scene_floor) {
        job.cut = distance < g_cut_twice ? 2 : distance < g_cut_once;
    } else {
        job.cut = distance < g_cut_once / 2;
    }
    job_fill(&job, model, scale, picture, page, colors, mode);
    more = (Frame *)0x80800000 + g_frame_index * MORE_FRAMES + g_more_used;
    if (more->used > 500 && g_more_used < MORE_FRAMES - 1) {
        g_more_used++;
        more++;
        more->used = 0;
    }
    g_frame = more;
    job_run(&job, m);
    g_frame = frame;
    return &job;
}

/* A picture that always faces the camera (creatures, smoke): the view does not press it together, as it does with all else. */
static s32 g_faces_camera;
s32 render_model_draw(DrawJob *view, TexturedModel *model, SVec3 *turn, Vec3 *pos, Vec3 *scale, s16 picture, s32 page, s32 colors, u16 mode) {
    s32 result;
    g_faces_camera = 1;
    result = n_game_model_draw(view, model, turn, pos, scale, picture, page, colors, mode);
    g_faces_camera = 0;
    return result;
}

void render_job_run(DrawJob *job, Matrix *m) {
    if (g_faces_camera && job->model) {
        s32 n, by = render_squeeze();
        for (n = 0; n < 3; n++) {
            job->m.m[0][n] = job->m.m[0][n] * by + 0x800 >> 12;
        }
    }
    n_game_job_run(job, m);
}

/* A model in the world. */
s32 render_model_show(DrawJob *view, TexturedModel *model, SVec3 *turn, Vec3 *pos, Vec3 *scale, s16 picture, s32 page, s32 colors, u16 mode) {
    DrawJob *job = g_next_job;
    VECTOR at = {0, 0, 0};
    s32 distance;
    if (!render_on() || !model || g_job_count >= 192) {
        return n_game_model_show(view, model, turn, pos, scale, picture, page, colors, mode);
    }
    g_next_job++;
    g_job_count++;
    view = view ? view : &g_view;
    job->m = view->m;
    if (pos || turn) {
        if (turn) {
            matrix_rotation(turn->x, turn->y, turn->z, &g_model_turn);
        } else {
            matrix_scale(0x1000, 0x1000, 0x1000, &g_model_turn);
        }
        g_model_turn.t[0] = pos ? pos->x : 0;
        g_model_turn.t[1] = pos ? pos->y : 0;
        g_model_turn.t[2] = pos ? pos->z : 0;
        CompMatrixLV(&view->m, &g_model_turn, &job->m);
    }
    point_transform(&at, &job->m, &at);
    if (enough_seen(model, &at, scale, &distance)) {
        job->cut = distance < g_cut_once;
        job_fill(job, model, scale, picture, page, colors, mode);
    } else {
        job->model = 0;
        job->is_frame = 0;
    }
    job_run(job, 0);
    return (s32)job;
}

void render_scene_end(void) {
    g_scene_drawn = 1;
    n_game_scene_end();
}

void render_frame_draw(void) {
    render_wide(1);
    n_frame_draw();
    render_wide(0);
    g_scene_drawn = 0;
}

/* Which layer a tile belongs to, by its address. x: where it is, from the left; it can change. */
s32 render_group(const void *words, s32 *x) {
    const u8 *at = (const u8 *)words - 4;
    s32 n;
    for (n = 0; n < 4; n++) {
        const Layer *l = &g_layers[n];
        if (l->quads) {
            u32 place = at - (const u8 *)l->quads;
            if (place < l->columns * l->rows * sizeof(POLY_FT4)) {
                if (n == 2 && l->columns == 64) {
                    return GROUP_SKY;
                }
                if (n == 3 && l->columns == 10) {      /* the figure in the sky: 0x70 = it is behind the player */
                    *x = -(s16)l->x + place / sizeof(POLY_FT4) % 10 * 8;
                    return l->x == 0x70 ? GROUP_NOT : GROUP_FAR;
                }
                return GROUP_MIDDLE;
            }
        } else if ((u32)(at - (const u8 *)l->sprites) < l->columns * l->rows * sizeof(SPRT)) {
            return n != 1 ? GROUP_MIDDLE : g_game_flags & BAG_OPEN ? GROUP_SHADE : g_scene_drawn ? GROUP_LEFT : GROUP_MIDDLE;     /* the gauges and the messages below them */
        }
    }
    return GROUP_MIDDLE;
}
