#include <math.h>
extern void video_breathe(void);
#include "types.h"
#include "globals.h"
#include "scene.h"
#include "math3d.h"
#include "frame.h"
#include "model.h"
#include "scratch.h"
#include "rooms.h"
#include "sdk/psx.h"
#include "../host/settings.h"
#include "../host/controls.h"
extern void host_log(const char *format, ...);
#include "../render/exact.h"
#include "../render/render.h"
/* The new picture's part inside the game's own way of drawing: functions that stand in for the game's (port/host/patch.c), so that nothing is lost that the
 * high resolution can use. */

extern void n_game_quad_add_16(POLY_GT4 *from, POLY_GT4 *p, u32 *order);
extern void n_game_quad_add_4(POLY_GT4 *from, POLY_GT4 *p, u32 *order);
extern void n_game_picture_split(POLY_GT4 *from, POLY_GT4 *a, POLY_GT4 *b, POLY_GT4 *c, POLY_GT4 *d);

/* The console cuts what is near into 4 or 16 pieces, because its pictures bend. A parallelogram looks the same either way. In any other face the picture and the shape change with the cutting, so
 * they shifted when one came closer. So the distance does not count: such a face is always cut as from close up, and a parallelogram never. */
extern s32 n_game_face_finish_picture(s32 cut, POLY_GT4 *p, FaceVert *a, FaceVert *b, FaceVert *c, FaceVert *last);
s32 render_face_finish_picture(s32 cut, POLY_GT4 *p, FaceVert *a, FaceVert *b, FaceVert *c, FaceVert *last) {
    static s32 inside;                          /* the game's function calls itself for the pieces */
    s32 result;
    if (exact_open && !inside && cut >= 0) {
        enum { LITTLE = 4 };                    /* what the models' whole numbers leave: a sixteenth of a unit */
        cut = abs(a->x + last->x - b->x - c->x) <= LITTLE && abs(a->y + last->y - b->y - c->y) <= LITTLE && abs(a->z + last->z - b->z - c->z) <= LITTLE ? 0 : 2;
    }
    inside++;
    result = n_game_face_finish_picture(cut, p, a, b, c, last);
    inside--;
    return result;
}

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
extern s32 g_fog_far, g_cut_once, g_cut_twice, g_size_scale, g_screen_z, g_scene_floor, g_eye_back;
extern __declspec(data) DrawJob g_view;
extern __declspec(data) Matrix g_model_turn;
extern __declspec(data) s32 g_game_flags;
extern __declspec(data) Vec3 g_square_at;
extern s32 g_square_distance, g_parts_far;
extern __declspec(data) s32 g_light_table[256];
extern u16 g_model_colors;
extern __declspec(data) SVec3 g_square_angle;
extern void n_game_floor_draw(Vec3 *pos, SVec3 *angle);
extern void colors_done_clear(void);
extern void *square_colors(s32 *square, s32 changed);
extern void square_draw(FloorModels *models, void *unused, Vec3 *pos, s32 turned, void *colors);
extern DrawJob *model_draw_tiled(DrawJob *view, FloorModels *model, SVec3 *turn, Vec3 *pos, Vec3 *scale, s16 picture, s16 page, s32 *colors);
extern s32 n_actor_is_near_camera(Actor *actor);
extern s32 n_position_is_near_camera(Vec3 *pos);
extern DepthNode *g_depth_node;
#define BAG_OPEN 0x20
#define MORE_FRAMES 38
#define MORE_JOBS 4000
static s32 g_more_used;                         /* (see render_part_draw) */
static s32 g_floor_now;                         /* what is drawn stands still */
static s32 g_part_now;                          /* which part of a square of the floor comes next */
static s32 g_scene_drawn;                       /* the world is behind what is flat */

static float g_view_by = 1;                     /* more or less than 53 degrees wide: the world is drawn smaller or larger */
static DrawJob *g_first_more;
static s32 g_reach;                             /* how far the world is drawn: 0x10000 = a unit; a square has 8 */
static s32 g_fog_was, g_parts_was;

/* How much of the light is gone at a distance (16 = a unit), on the PlayStation, as the game has it. 1 = all. */
float render_darkness(float z) {
    float at = z / 4;
    s32 n = at < 0 ? 0 : (s32)at;
    return n >= 255 ? 1 : (g_light_table[n] + (g_light_table[n + 1] - g_light_table[n]) * (at < 0 ? 0 : at - n)) / 4096;
}

/* Fog Distance moves where the light ends, not where it begins to go: what is z away gets the light of z / (1 + bend * z). Near the player that is z itself,
 * and where the light is to end it is where the game's light ends. */
static float light_ends(void) {
    s32 n;
    for (n = 0; n < 255 && g_light_table[n] < 0x1000; n++) {
    }
    return n ? n * 4.0f : 4;
}

float render_fog_bend(void) {
    float by = settings.fog / 100.0f;
    return (by - 1) / (by * light_ends());
}

float render_view_by(void) { return g_view_by; }
float render_reach(void) { return g_reach / 4096.0f; }

/* How far the world is drawn. Off: to where it has the light that the game stops at. To Fog: to where the PlayStation's light ends, with the Saturn's too, which never
 * ends by itself (the shader takes the last of it away). Max: 16 squares, or as far as the fog if that is more. */
static void reach_find(void) {
    float ends = light_ends(), by = settings.fog / 100.0f, was = (g_fog_far + g_screen_z) / 4096.0f, far;
    far = was < ends ? was / (1 - render_fog_bend() * was) : was * by;
    if (settings.reach && far < ends * by) {
        far = ends * by;
    }
    if (settings.reach == 2 && far < 2048) {
        far = 2048;
    }
    g_reach = (s32)(far * 4096);
}

/* In town one Archangel stands far out in the desert, and another one comes to the player at the very beginning. The console drew only 36 units far, so nobody
 * saw both at once. Now the far one stays away until the near one has left, and comes a moment later, as the near one does (archangel_5_appear). */
extern s32 fixed_atan(s32 x, s32 z);
extern void sound_play(s32 id, s32 a1, s32 a2);
#define ARCHANGEL 52
static void archangel_waits(void) {
    static Actor *near_one, *far_one;
    static s32 wait;
    s32 n;
    if (g_region & 0xff00) {
        near_one = far_one = 0;
        return;
    }
    if (!near_one) {
        Actor *a = 0, *b = 0;
        for (n = 1; n < 65; n++) {
            Actor *actor = &g_actors[n];
            if (actor->update && actor_kind(actor) == ARCHANGEL) {
                if (actor->scale_x == 1) {      /* not there yet */
                    a = actor;
                } else {
                    b = actor;
                }
            }
        }
        if (a && b) {
            near_one = a;
            far_one = b;
            wait = 40;
        }
    }
    if (!near_one) {
        return;
    }
    if (!far_one->update || actor_kind(far_one) != ARCHANGEL) {
        near_one = far_one = 0;
        return;
    }
    if (abs(far_one->x - g_player.x) < 0xc0000 && abs(far_one->z - g_player.z) < 0xc0000) {
        wait = 0;                               /* the player is with him already */
    }
    if (wait && near_one->update && actor_kind(near_one) == ARCHANGEL) {
        far_one->scale_x = 1;
        far_one->scale_y = 0x4000;
    } else if (wait > 0) {
        if (--wait == 0) {
            sound_play(0xaa19, 0x200, (s32)far_one);
        }
    } else {
        far_one->scale_x += 0x4cc;
        far_one->scale_y = far_one->scale_y < 0x1ccc ? 0x1000 : far_one->scale_y - 0xccc;
        if (far_one->scale_x >= 0x1000) {
            far_one->scale_x = far_one->scale_y = 0x1000;
            near_one = far_one = 0;
        }
    }
}

extern float walk_look(void);
extern s32 g_eye_x, g_eye_y, g_eye_z;
extern s16 g_eye_turn_x, g_eye_turn_y, g_eye_turn_z;
extern void walk_fine(s32 yaw, float *up, float *around);
extern void walk_mouse(float *turned, float *looked);
extern s32 walk_in_hand;
extern float upright(float up);

/* The town's sky as something that stands around the world, and the tower in it (port/render/render.c draws them): only with looking up and down. */
static Sky g_sky;
const Sky *render_sky_there(void) { return &g_sky; }
static void sky_find(void) {
    const Layer *sky = &g_layers[2], *far = &g_layers[3];
    s32 behind = g_player.x > (s32)0xff880000 && g_player.x < (s32)0xff980000 && g_player.z < 0x200000 && g_player.turn.y > 0x600 && g_player.turn.y < 0xa00;
    g_sky.there = 0;
    if (!settings.modern || !settings.look || g_region & 0xff00 || !sky->quads || sky->columns != 64) {
        return;
    }
    /* the game took the sky away behind one wall, through which one would have seen it where it is not (ground_sun_visible) */
    g_sky.there = sky->shown || behind;
    g_sky.tiles = (const unsigned *)sky->quads;
    g_sky.figure = far->shown && far->quads && far->columns == 10 ? (const unsigned *)far->quads : 0;
    g_sky.figure_at = atan2f(-0x700000 - (float)g_player.x, 0x04000000 - (float)g_player.z) * 57.29578f;
}

/* The camera as exactly as it is known; the console keeps 12 bits, which makes the picture tremble as it turns. */
static void eye_fine(Eye *eye, float across, float down) {
    float up, around, a[3], s[3], c[3], *right = eye->fine[0], *below = eye->fine[1], *ahead = eye->fine[2];
    s32 n;
    walk_fine(g_eye_turn_y, &up, &around);
    a[0] = (g_eye_turn_x & 0xfff) + up;
    a[1] = (g_eye_turn_y & 0xfff) + around;
    a[2] = g_eye_turn_z & 0xfff;
    for (n = 0; n < 3; n++) {
        s[n] = sinf(a[n] * 6.2831853f / 4096);
        c[n] = cosf(a[n] * 6.2831853f / 4096);
    }
    /* as matrix_rotation, on its side */
    right[0] = s[0] * s[1] * s[2] + c[1] * c[2];
    right[1] = c[0] * s[2];
    right[2] = s[0] * c[1] * s[2] - s[1] * c[2];
    below[0] = s[0] * s[1] * c[2] - c[1] * s[2];
    below[1] = c[0] * c[2];
    below[2] = s[0] * c[1] * c[2] + s[1] * s[2];
    ahead[0] = c[0] * s[1];
    ahead[1] = -s[0];
    ahead[2] = c[0] * c[1];
    eye->at[0] = g_eye_x / 64.0f - ahead[0] * eye->behind;
    eye->at[1] = g_eye_y / 64.0f - ahead[1] * eye->behind;
    eye->at[2] = g_eye_z / 64.0f - ahead[2] * eye->behind;
    for (n = 0; n < 3; n++) {
        right[n] *= across;
        below[n] *= down;
    }
}

void render_scene_begin(void) {
    static DrawJob jobs[MORE_JOBS];
    s32 n, by = render_squeeze();
    extern void grates_update(void);
    static DepthNode nodes[(MORE_FRAMES + 1) * 1020];
    grates_update();
    g_more_used = 0;
    ((Frame *)0x80800000 + g_frame_index * MORE_FRAMES)->used = 0;
    n_game_scene_begin();
    if (render_on()) {
        archangel_waits();
        g_depth_node = nodes;                   /* the game's own are for 1,020 faces */
        g_next_job = g_first_more = jobs;                      /* and for 192 models */
        g_view_by = settings.view == 53 ? 1 : 0.5f / tanf(settings.view * 3.14159265f / 360);
        if (!exact_open) {
            reach_find();
        }
        if (!exact_open) {
            g_fog_was = g_fog_far;
            g_parts_was = g_parts_far;
        }
        g_fog_far = g_reach - g_screen_z;
        g_parts_far = 0x7fffffff;               /* beyond it the squares lose some of their parts */
        exact_open = 1;
        for (n = 0; n < 3; n++) {
            g_view.m.m[0][n] = (s32)floorf(g_view.m.m[0][n] * by / 4096.0f * g_view_by + 0.5f);
            g_view.m.m[1][n] = (s32)floorf(g_view.m.m[1][n] * g_view_by + 0.5f);
        }
        g_view.m.t[0] = (s32)(g_view.m.t[0] * (double)by / 4096 * g_view_by);
        g_view.m.t[1] = (s32)(g_view.m.t[1] * (double)g_view_by);
        {
            Eye eye;
            s32 k;
            for (n = 0; n < 3; n++) {
                for (k = 0; k < 3; k++) {
                    eye.m[n][k] = g_view.m.m[n][k] / 4096.0f;
                }
                eye.t[n] = g_view.m.t[n] / 64.0f;
            }
            eye.is = 1;
            eye.up = walk_look();
            eye.behind = -(g_eye_back + g_screen_z) / 64.0f;
            eye_fine(&eye, by / 4096.0f * g_view_by, g_view_by);
            walk_mouse(&eye.turned, &eye.looked);
            sky_find();
            exact_scene(&eye);
        }
    }
}

/* With pictures in between, the mouse turns the camera at once, and a quick hand turns it right around before the game draws again. So everything around the player is drawn then. */
static s32 all_around(void) { return settings.motion && settings.modern && settings.mouse_speed; }

/* Is a ball in the picture, or could it be before the next one? Its place as the camera has it, with what is across pressed together. */
static s32 in_picture(float x, float y, float z, float size) {
    float by = render_squeeze() / 4096.0f * g_view_by, wide = 0.5f / by, high = 0.3125f / g_view_by;      /* 192 dots to the side, 120 down, 384 to the plane */
    if (all_around()) {                         /* the dark goes by the depth, which is less at the sides: so farther than g_reach */
        float most = g_reach * sqrtf(1 + wide * wide) + size;
        x /= by;
        return x * x + z * z < most * most;
    }
    x = fabsf(x) / by;
    y = fabsf(y) / g_view_by;
    if (settings.motion && z > 0) {             /* the camera may turn to it before the next picture */
        size += z * 0.2f;
    }
    return z > -size && x - z * wide < size * sqrtf(1 + wide * wide) && y - z * high < size * sqrtf(1 + high * high);
}

/* The squares of a floor are 128 units wide, and what goes on in the next one has to meet there. Many corners are a little short of the edge, up to 9 of 4,096: one sees through the seam, as between
 * the halves of the domes in town. They are put on it, and what is next to a whole unit along the edge is put there, so that both sides agree. */
static void corners_meet(FloorModels *piece) {
    enum { EDGE = 4096, SHORT = 9, UNIT = 64, BESIDE = 7 };
    s32 n, i, k;
    for (; piece->parts; piece++) {
        for (n = 0; n < piece->count; n++) {
            ModelPart *part = &piece->parts[n];
            s16 *at = (s16 *)part->model->verts, place[3] = {part->x, part->y, part->z};
            Matrix m;
            if ((part->turn_x | part->turn_y | part->turn_z) & 1023) {
                continue;
            }
            matrix_rotation(part->turn_x, part->turn_y, part->turn_z, &m);
            for (i = 0; i < part->model->vert_count; i++, at += 3) {
                s32 is[3], off[3], on_edge = 0;
                for (k = 0; k < 3; k++) {
                    is[k] = (m.m[k][0] * at[0] + m.m[k][1] * at[1] + m.m[k][2] * at[2]) / 4096 + place[k] * UNIT;
                    on_edge |= k != 1 && abs(abs(is[k]) - EDGE) <= SHORT;
                }
                if (!on_edge) {
                    continue;
                }
                for (k = 0; k < 3; k++) {
                    s32 near = k != 1 && abs(abs(is[k]) - EDGE) <= SHORT ? is[k] < 0 ? -EDGE : EDGE : (is[k] + (is[k] < 0 ? -UNIT / 2 : UNIT / 2)) / UNIT * UNIT;
                    off[k] = k != 1 && abs(near) == EDGE || abs(near - is[k]) <= BESIDE ? near - is[k] : 0;
                }
                for (k = 0; k < 3; k++) {
                    at[k] += (m.m[0][k] * off[0] + m.m[1][k] * off[1] + m.m[2][k] * off[2]) / 4096;
                }
            }
        }
    }
}

/* The red picture of the domes in town is 126 dots wide and was filled up to 128 with one dark color: a black line where the halves meet. The last real column goes on instead. */
static void picture_to_its_edge(FloorData *floor) {
    enum { RED = 3, LINE = 64 };                /* two dots to a byte */
    FloorImage *image = &floor->images[RED];
    u8 *line = (u8 *)0x80181800 + image->at;
    s32 n;
    if (floor->image_count <= RED || image->width != 128 || image->height != 128) {
        return;
    }
    for (n = 0; n < 128; n++) {
        if (line[n * LINE + LINE - 1] != 0xdd) {        /* another picture */
            return;
        }
    }
    for (n = 0; n < 128; n++, line += LINE) {
        line[LINE - 1] = (line[LINE - 2] >> 4) * 0x11;
    }
}

extern s32 around_has(s32 n);
extern TexturedModel *around_more(TexturedModel *model);
extern void around_load(FloorData *floor), around_begin(void), around_square(s32 n, Vec3 *at);

/* A floor has been loaded, and its pictures are about to go to the video memory. */
extern void n_floor_images_load(FloorData *floor), grates_choose(FloorData *floor);
void render_floor_load(FloorData *floor) {
    corners_meet(floor->models_a);
    corners_meet(floor->models_b);
    picture_to_its_edge(floor);
    grates_choose(floor);
    around_load(floor);
    n_floor_images_load(floor);
}

/* The floor: every square that may be in the picture. The game looks at five squares around the player, and asks only how far the middle of a square is from
 * straight ahead, which leaves holes at the sides. */
void render_floor_draw(Vec3 *pos, SVec3 *angle) {
    s32 x, y, around = g_reach / 0x80000 * (all_around() ? 1.5f : 1) + 2;
    if (!render_on()) {
        n_game_floor_draw(pos, angle);
        return;
    }
    colors_done_clear();
    around_begin();
    g_floor_now = 1;
    for (y = 0; y < 64; y++) {
        for (x = 0; x < 64; x++) {
            Vec3 at = {x * 0x80000 - 0xfc0000, 0, 0xfc0000 - y * 0x80000};
            s32 *square = &g_map_objects[(y << 6) + x], what = *square, model = what & 0xff;
            VECTOR is;
            if (model == 0xff && !around_has((y << 6) + x) || abs(at.x - pos->x) > around * 0x80000 || abs(at.z - pos->z) > around * 0x80000) {
                continue;
            }
            point_transform((VECTOR *)&at, &g_view.m, &is);
            if (is.vz > g_reach + 0x80000 && !all_around() || !in_picture(is.vx, walk_look() ? is.vy : 0, is.vz, (walk_look() ? 14 : 9) * 65536.0f)) {        /* 5.7 to its corner; things stand out of it */
                continue;
            }
            g_part_now = PART_BEHIND;
            around_square((y << 6) + x, &at);
            g_part_now = 0;
            if (model == 0xff) {
                continue;
            }
            if (model < 0xec) {
                square_draw(&g_floor->models_a[model], 0, &at, what & 0xc000, square_colors(square, g_model_colors & 0x8000));
                if ((what & 0xf00) == 0x100) {
                    square_draw(&g_floor->models_b[19], 0, &at, (what & 0x3000) << 2, 0);
                }
            } else {
                model_draw_tiled(0, &g_floor->models_b[model - 0xec], &g_square_angle, &at, 0, 0x299, 0x85, 0);
            }
        }
    }
    g_floor_now = 0;
}

/* May a thing be seen? Nearly all who ask want to know whether to draw it. The game's answer is too narrow for a wide picture, and ends at 40 units. */
static s32 may_be_seen(s32 x, s32 z) {
    Vec3 at = {x, 0, z};
    VECTOR is;
    point_transform((VECTOR *)&at, &g_view.m, &is);
    return (is.vz < g_reach + 0x40000 || all_around()) && in_picture(is.vx, walk_look() ? is.vy : 0, is.vz, (walk_look() ? 9 : 5) * 65536.0f);
}

s32 render_actor_near(Actor *actor) { return render_on() && exact_open ? may_be_seen(actor->x, actor->z) : n_actor_is_near_camera(actor); }
s32 render_position_near(Vec3 *pos) { return render_on() && exact_open ? may_be_seen(pos->x, pos->z) : n_position_is_near_camera(pos); }

/* The console has room for 1,020 faces and 192 models in a picture. With more of the world to be seen that is not enough: the world's faces get room of their
 * own (render_job_run), and the list of models is another one (render_scene_begin). */
static s32 enough_seen(TexturedModel *model, VECTOR *at, Vec3 *scale, s32 *distance) {
    VECTOR way;
    float larger = 1;
    s32 radius = fixed_mul(model->radius, g_size_scale), z = at->vz;
    if (scale) {
        larger = (scale->x > scale->y ? scale->x > scale->z ? scale->x : scale->z : scale->y > scale->z ? scale->y : scale->z) / 4096.0f;
        larger = larger < 1 ? 1 : larger;
    }
    if (z - radius > g_fog_far && !all_around() || !in_picture(at->vx, at->vy, z, radius * larger)) {        /* the dark goes by the depth: so does this */
        return 0;
    }
    at->vz += radius;
    *distance = vector_normalize(at, &way) - radius;
    if (!settings.reach) {                      /* Extend Draw Distance is off: the game's own rule, which goes by the middle of each part (without the pressing of the view) */
        s32 more;
        VECTOR to = {(s32)(at->vx / (render_squeeze() / 4096.0f * g_view_by)), (s32)(at->vy / g_view_by), z};
        more = abs(to.vx) < z * 0.6f ? radius : 0;                 /* a large part reaches a little farther beside the middle, but what is not in the picture yet need not */
        to.vz += more;
        if (vector_normalize(&to, &way) - more > g_fog_far) {      /* (the game's own measure is a little short) */
            return 0;
        }
    }
    return all_around() || *distance >= -g_screen_z - model->radius;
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
    job_run(&job, m);
    return &job;
}

/* Many creatures are one half and its mirror image. What can be seen of them ends exactly in the middle, so now and then a line between them was open, in the shadow too. While such a model is drawn,
 * each half is a quarter of a dot closer to the other (by: 42 are a dot; less than 0 = back again). What lets the light through stays: it would be brighter where both are. */
enum { HALVES_MOST = 64 };
extern __declspec(data) Vec3 g_shadow_scale;
static s32 lets_through(u16 mode) { return 1 << (mode & 7) & (1 << 1 | 1 << 3 | 1 << 6 | 1 << 7); }       /* as in the game's faces */
static void halves_closer(TexturedModel *model, s32 by, u8 *moved) {
    enum { MIRRORED = 0x10, UPSIDE_DOWN = 0x20 };
    s32 i, k, n, count = model->face_count;
    u8 used[256];
    memset(used, 0, sizeof used);
    for (i = 0; i < count; i++) {
        for (n = 0; n < 4; n++) {
            used[model->shapes[i].vert[n]]++;
        }
    }
    for (i = 0; i < count; i++) {
        for (k = i + 1; k < count && by > 0; k++) {
            s32 flags = (model->faces[i].flags ^ model->faces[k].flags) & (MIRRORED | UPSIDE_DOWN), least[2][2], most[2][2], way = flags == UPSIDE_DOWN, alone = 1, f, first;
            if (flags != MIRRORED && flags != UPSIDE_DOWN || moved[i] || moved[k] || lets_through(model->faces[i].mode) || model->faces[i].flags & 0x2000 && model->faces[i].clut < 0) {
                continue;
            }
            for (f = 0; f < 2; f++) {
                least[f][0] = least[f][1] = 0x7fff;
                most[f][0] = most[f][1] = -0x8000;
                for (n = 0; n < 4; n++) {
                    u8 v = model->shapes[f ? k : i].vert[n];
                    s32 x = model->verts[v].x, y = model->verts[v].y;
                    alone &= used[v] == 1;
                    least[f][0] = x < least[f][0] ? x : least[f][0];
                    least[f][1] = y < least[f][1] ? y : least[f][1];
                    most[f][0] = x > most[f][0] ? x : most[f][0];
                    most[f][1] = y > most[f][1] ? y : most[f][1];
                }
            }
            first = least[1][way] < least[0][way];          /* the left or upper one */
            if (alone && least[0][!way] == least[1][!way] && most[0][!way] == most[1][!way] && abs(most[0][way] - least[0][way] - most[1][way] + least[1][way]) < 3 &&
                least[0][way] != least[1][way] && most[first][way] >= least[!first][way]) {
                moved[i] = (way ? 4 : 1) << (first == 0 ? 0 : 1);
                moved[k] = (way ? 4 : 1) << (first == 1 ? 0 : 1);
            }
        }
        for (n = 0; n < 4 && moved[i]; n++) {
            Vertex *v = &model->verts[model->shapes[i].vert[n]];
            v->x += moved[i] & 1 ? by : moved[i] & 2 ? -by : 0;
            v->y += moved[i] & 4 ? by : moved[i] & 8 ? -by : 0;
        }
    }
}

/* A picture that always faces the camera (creatures, smoke): the view does not press it together, as it does with all else. */
static s32 g_faces_camera;
s32 render_model_draw(DrawJob *view, TexturedModel *model, SVec3 *turn, Vec3 *pos, Vec3 *scale, s16 picture, s32 page, s32 colors, u16 mode) {
    s32 result, closer = 0;
    u8 moved[HALVES_MOST];
    static DrawJob level;
    if (exact_open && walk_in_hand && !view && walk_look()) {      /* as if one looked straight ahead */
        float up = walk_look() / 57.29578f, c = cosf(up), s = sinf(up), high = g_view_by;
        s32 n;
        level = g_view;
        for (n = 0; n < 4; n++) {
            float down = (n < 3 ? g_view.m.m[1][n] : g_view.m.t[1]) / high, ahead = n < 3 ? g_view.m.m[2][n] : g_view.m.t[2], a = (down * c - ahead * s) * high, b = ahead * c + down * s;
            if (n < 3) {
                level.m.m[1][n] = a;
                level.m.m[2][n] = b;
            } else {
                level.m.t[1] = a;
                level.m.t[2] = b;
            }
        }
        view = &level;
    }
    g_faces_camera = walk_in_hand ? 2 : 1;
    if (exact_open && settings.geometry && model && model->face_count > 1 && model->face_count <= HALVES_MOST && (!(mode & 0x100 || lets_through(mode)) || scale == &g_shadow_scale)) {
        memset(moved, 0, sizeof moved);
        closer = scale == &g_shadow_scale ? 30 : 10;      /* a shadow's edge is softer */
        halves_closer(model, closer, moved);
    }
    result = n_game_model_draw(view, model, turn, pos, scale, picture, page, colors, mode);
    if (closer) {
        halves_closer(model, -closer, moved);
    }
    g_faces_camera = 0;
    return result;
}

void render_job_run(DrawJob *job, Matrix *m) {
    Frame *frame = g_frame, *more = (Frame *)0x80800000 + g_frame_index * MORE_FRAMES + g_more_used;
    s32 crowded = g_more_used > 10;           /* the town with the fog far away: small portions, so that the lists get fuller */
    const s32 PORTION = !settings.depth ? 0x7fff : crowded ? 6 : 24;       /* (the console's order goes by whole models) */
    TexturedModel *whole;
    s32 colors, left, from = 0;
    if (!exact_open) {
        n_game_job_run(job, m);
        return;
    }
    if (g_faces_camera && job->model) {
        s32 n;
        float by = render_squeeze() / 4096.0f * g_view_by, up = upright(walk_look()) / 57.29578f, c = cosf(up), s = sinf(up);
        for (n = 0; n < 3 && up && g_faces_camera == 1; n++) {      /* it stands upright, wherever one looks */
            float down = job->m.m[1][n], ahead = job->m.m[2][n];
            job->m.m[1][n] = (s32)floorf(down * c + ahead * s + 0.5f);
            job->m.m[2][n] = (s32)floorf(ahead * c - down * s + 0.5f);
        }
        for (n = 0; n < 3; n++) {
            job->m.m[0][n] = (s32)floorf(job->m.m[0][n] * by + 0.5f);
            job->m.m[1][n] = (s32)floorf(job->m.m[1][n] * g_view_by + 0.5f);
        }
    }
    if (g_job_count > 150 && g_next_job < g_first_more + MORE_JOBS - 200) {
        g_job_count = 0;                        /* the game counts to 192 */
    }
    exact_job(job->model, g_faces_camera == 2 ? WAY_HAND : g_faces_camera ? WAY_FACING : g_floor_now ? WAY_STILL : WAY_THING);
    exact_part(g_floor_now ? g_part_now++ : -1, (const unsigned *)&g_work_flags);
    whole = job->model;
    colors = job->colors;
    left = whole ? whole->face_count : 0;
    do {                                        /* in portions: a bent face becomes up to 21 of the 1,020 that a list holds, so a ball alone could fill more than one */
        TexturedModel some;
        if (more->used > (crowded && settings.depth ? 890 : 500) && g_more_used < MORE_FRAMES - 1) {
            static s32 most;
            if (++g_more_used > most) {
                most = g_more_used;
                if (most % 6 == 5 || most == MORE_FRAMES - 1) {
                    host_log("the world needs %d lists of %d", most + 1, MORE_FRAMES);
                }
            }
            more++;
            more->used = 0;
        }
        if (left > PORTION || from) {
            some = *whole;
            some.shapes += from;
            some.faces += from;
            some.shades = some.shades ? some.shades + from : 0;
            some.face_count = left < PORTION ? left : PORTION;
            job->model = &some;
            job->colors = colors ? colors + from * 4 : 0;
        }
        g_frame = more;
        n_game_job_run(job, m);
        from += PORTION;
        left -= PORTION;
    } while (left > 0);
    job->model = around_more(whole);
    if (job->model) {
        job->colors = 0;
        n_game_job_run(job, m);
    }
    job->model = whole;
    job->colors = colors;
    exact_part(-1, 0);
    g_frame = frame;
    video_breathe();
}

/* Does all of it lie in the floor (within an 80th of a unit)? Then it is seen as a whole, whatever the rounding makes of the two planes. */
static s32 lies_flat(TexturedModel *model, Vec3 *pos, Vec3 *scale) {
    s32 n;
    if (!pos || pos->y > 0x320 || pos->y < -0x320 || !model->verts || model->vert_count > 64) {
        return 0;
    }
    for (n = 0; n < model->vert_count; n++) {
        Vertex *v = &model->verts[n];
        float x = v->x, y = v->y, z = v->z, high;
        if (scale) {
            x *= scale->x / 4096.0f;
            y *= scale->y / 4096.0f;
            z *= scale->z / 4096.0f;
        }
        high = pos->y / 64.0f + (g_model_turn.m[1][0] * x + g_model_turn.m[1][1] * y + g_model_turn.m[1][2] * z) / 4096;
        if (high > 12.8f || high < -12.8f) {
            return 0;
        }
    }
    return 1;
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
    exact_lying(job->model && lies_flat(model, pos, scale));
    job_run(job, 0);
    exact_lying(0);
    return (s32)job;
}

extern void map_live(void);                     /* port/sdk/depth.c */
void render_scene_end(void) {
    if (exact_open) {
        exact_open = 0;
        g_fog_far = g_fog_was;
        g_parts_far = g_parts_was;
    }
    g_scene_drawn = 1;
    n_game_scene_end();
    map_live();
}

void render_frame_draw(void) {
    extern __declspec(data) void *g_script;
    if (controls_stage() && g_script) {         /* the bag, the chest and what is asked there: the world is not drawn then (walk_camera_turn) */
        controls_doing(DOING_MENU, g_state.buttons);
    }
    render_wide(1);
    n_frame_draw();
    render_wide(0);
    g_scene_drawn = 0;
}

/* The game keeps its gauges and messages away from the edge, which a television may not show. In the corner they have the same distance from it as the performance display (port/host/pace.c).
 * The word PAUSE stands above them, where there is no room then: it goes below, into the row before the messages. */
enum { CORNER_X = 25, CORNER_Y = 16, PAUSE_ACROSS = 6 * 8 };
static s32 in_the_corner(const Layer *l, u32 place, s32 *x, s32 *y) {
    if (settings.hud_corner) {
        s32 above = place / sizeof(SPRT) / l->columns < 2;
        *x += above ? PAUSE_ACROSS - CORNER_X : -CORNER_X;
        *y = above ? (settings.cubits ? 52 : 44) - CORNER_Y : -CORNER_Y;
    }
    return GROUP_LEFT;
}

/* Which layer a tile belongs to, by its address. x: where it is, from the left; it can change. y: how much lower it is to be. */
s32 render_group(const void *words, s32 *x, s32 *y) {
    const u8 *at = (const u8 *)words - 4;
    s32 n;
    for (n = 0; n < 4; n++) {
        const Layer *l = &g_layers[n];
        if (l->quads) {
            u32 place = at - (const u8 *)l->quads;
            if (place < l->columns * l->rows * sizeof(POLY_FT4)) {
                if (g_sky.there && (n == 2 && l->columns == 64 || n == 3 && l->columns == 10)) {
                    return GROUP_NOT;           /* they stand in the world */
                }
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
            return n != 1 ? GROUP_MIDDLE : g_game_flags & BAG_OPEN ? GROUP_SHADE : g_scene_drawn ? in_the_corner(l, at - (const u8 *)l->sprites, x, y) : GROUP_MIDDLE;     /* the gauges and the messages below them */
        }
    }
    return GROUP_MIDDLE;
}

/* Where the sky and the figure in it are; 0 = there is none. (port/render/between.c) */
s32 render_sky(s32 which) {
    const Layer *l = &g_layers[which ? 3 : 2];
    return l->quads && l->columns == (which ? 10 : 64) && (!which || l->x != 0x70) ? (l->x & 511) + 1 : 0;
}
