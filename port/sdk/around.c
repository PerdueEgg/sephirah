#include <math.h>
#include "types.h"
#include "globals.h"
#include "model.h"
#include "scene.h"
#include "math3d.h"
#include "rooms.h"
#include "../host/host.h"
#include "../host/settings.h"
#include "../render/exact.h"
/* What the console left out because one hardly saw it, and what shows now that everything is drawn to where the light ends:
 *  - beams, grates and rails are boxes of pictures with holes, and each side was drawn only from the front, so one looked through the holes and out at the back;
 *  - lamps, pipes, brackets and beams have no side where they meet the wall, or none inside, so from there one saw loose pieces in the air;
 *  - walls too: from a corridor of grates one saw into all rooms around it, from behind, and across the whole floor.
 * The first are drawn from both sides. For the second, black walls stand around every room and corridor, wherever there is no way through. */

extern u16 g_region;
extern __declspec(data) DrawJob g_view;
extern void CompMatrixLV(Matrix *a, Matrix *b, Matrix *out);
extern void render_job_run(DrawJob *job, Matrix *m);
#define FILE_AT 0x80181800
enum { EDGE = 4096, NONE = 0xff, WALLS = 0xec, HIGH = 32000, LOW = 24000, OUT = 12 };
enum { EAST, WEST, NORTH, SOUTH };              /* +x, -x, +z, -z */

/* ---- from both sides ---- */

/* Is a fiftieth of the picture empty? */
static s32 has_holes(FloorData *floor, s32 image, s32 table) {
    FloorImage *is = &floor->images[image];
    u8 *at = (u8 *)FILE_AT + is->at;
    u16 *colors = (u16 *)((u8 *)FILE_AT + floor->cluts) + table * 16;
    s32 n, holes = 0, all = is->width * is->height;
    if (image >= floor->image_count || table >= floor->clut_count) {
        return 0;
    }
    for (n = 0; n < all; n++) {
        holes += colors[at[n / 2] >> (n & 1) * 4 & 15] == 0;
    }
    return holes * 50 > all && holes < all;
}

/* Light and smoke are half transparent: twice would be too much (as models_find_images has it). */
static s32 soft(TexturedFace *face) {
    return (face->flags & 0x1040) != 0 && (face->flags & 0x1040) != 0x1040 || (face->flags & 13) || 0xca >> (face->mode & 7) & 1 || face->mode & 0x100 || face->clut & 0x80000000;
}

/* Walls, floors and ceilings of a whole square: nobody gets behind them. */
static s32 large(TexturedModel *model, s32 face) {
    s32 i, k, least = 0x7fffffff;
    for (i = 0; i < 2; i++) {                   /* the corners go around: two sides next to each other */
        Vertex *a = &model->verts[model->shapes[face].vert[i]], *b = &model->verts[model->shapes[face].vert[i + 1]];
        float x = a->x - b->x, y = a->y - b->y, z = a->z - b->z;
        k = (s32)sqrtf(x * x + y * y + z * z);
        least = k < least ? k : least;
    }
    return least >= 100 * 64;
}

/* Which faces are to be seen from behind as well: those with holes, and the solid ones of everything that is not as large as a room's wall. A model that is half transparent somewhere has its
 * solid faces one-sided on purpose: the secret wall of BF15 is open from one side, and the domes in town would show what is in them. */
static s32 mark(FloorData *floor, FloorModels *piece) {
    static struct { u16 image, table; s32 holes; } known[256];
    s32 n, i, k, count = 0, marked = 0, solid;
    for (; piece->parts; piece++) {
        for (n = 0; n < piece->count; n++) {
            TexturedModel *model = piece->parts[n].model;
            solid = 1;
            for (i = 0; i < model->face_count; i++) {
                solid &= !soft(&model->faces[i]);
            }
            for (i = 0; i < model->face_count; i++) {
                TexturedFace *face = &model->faces[i];
                if (face->flags & (0x2000 | EXACT_BOTH | EXACT_SOLID) || soft(face)) {
                    continue;
                }
                for (k = 0; k < count && (known[k].image != face->page || known[k].table != face->clut); k++) {
                }
                if (k == count) {
                    if (count == 256) {
                        continue;
                    }
                    known[count].image = face->page;
                    known[count].table = face->clut;
                    known[count++].holes = has_holes(floor, face->page, face->clut);
                }
                if (known[k].holes || solid && !large(model, i)) {
                    face->flags |= known[k].holes ? EXACT_BOTH : EXACT_SOLID;
                    marked++;
                }
            }
        }
    }
    return marked;
}

/* ---- the lamps on the walls in town ---- */

/* Their caps are cups without an inner side, so one saw the wall between cap and light. The two faces are drawn after the lamp and not put into it: the game changes the colors of some rooms by
 * tables that have as many entries as the model has faces. */
static struct { TexturedModel *lamp, more; FaceShape shapes[2]; TexturedFace faces[2]; u32 *shades[2]; } lamp;

/* The corner of the cup's opening that belongs to this one of its end: the other end of the edge that leads away from it. */
static s32 opening(TexturedModel *model, u8 *end, u8 corner) {
    s32 i, k, t;
    for (i = 2; i < model->face_count; i++) {
        u8 *v = model->shapes[i].vert;
        for (k = 0; k < 4; k++) {
            for (t = 1; t < 4 && v[k] == corner; t += 2) {
                u8 to = v[(k + t) & 3];
                if (to != end[0] && to != end[1] && to != end[2] && to != end[3]) {
                    return to;
                }
            }
        }
    }
    return -1;
}

static void lamp_find(FloorModels *piece) {
    s32 n, i, k;
    lamp.lamp = 0;
    for (; !(g_region & 0xff00) && piece->parts; piece++) {
        for (n = 0; n < piece->count; n++) {
            TexturedModel *model = piece->parts[n].model;
            if (model->face_count != 11 || model->vert_count != 24 || model->shapes[0].normal[0] != 4096 || model->shapes[1].normal[0] != -4096) {
                continue;
            }
            for (i = 0; i < 2; i++) {
                for (k = 0; k < 4; k++) {       /* the other way around, as it looks the other way */
                    s32 to = opening(model, model->shapes[i].vert, model->shapes[i].vert[k ^ 1]);
                    if (to < 0) {
                        return;
                    }
                    lamp.shapes[i].vert[k] = to;
                }
                lamp.shapes[i].normal[0] = -model->shapes[i].normal[0];
            }
            lamp.lamp = model;
            return;
        }
    }
}

/* What is to be drawn after this model, or 0. */
TexturedModel *around_more(TexturedModel *model) {
    s32 i;
    if (!model || model != lamp.lamp || !settings.depth || !settings.geometry) {
        return 0;
    }
    lamp.more = *model;
    for (i = 0; i < 2; i++) {
        lamp.faces[i] = model->faces[i];
        lamp.shades[i] = model->shades ? model->shades[i] : 0;
    }
    lamp.more.shapes = lamp.shapes;
    lamp.more.faces = lamp.faces;
    lamp.more.shades = model->shades ? lamp.shades : 0;
    lamp.more.face_count = 2;
    return &lamp.more;
}

/* ---- the black walls ---- */

static u8 closed[4096];                         /* for each square: on which sides (1 << EAST, ...) a wall stands */
static s32 sum_was, region_was;
static struct { u8 done, wall, out; } known[2][256];       /* of each piece: sides that a wall of its own closes, sides where it reaches into the next square */

void around_load(FloorData *floor) {
    s32 n = mark(floor, floor->models_a) + mark(floor, floor->models_b);
    lamp_find(floor->models_a);
    memset(known, 0, sizeof known);
    sum_was = 0;
    if (options.warp) {
        host_log("%d faces from both sides", n);
    }
}

/* Does a line from the middle of the square to its side, so high and so far beside, meet this triangle? */
static s32 meets(float p[3][3], s32 side, float y, float beside) {
    s32 far = side < NORTH ? 0 : 2, across = 2 - far, i;
    float a[3], area, at = 0;
    for (i = 0; i < 3; i++) {                   /* twice the areas that the line's point makes with the other two corners */
        float *b = p[(i + 1) % 3], *c = p[(i + 2) % 3];
        a[i] = (b[across] - beside) * (c[1] - y) - (b[1] - y) * (c[across] - beside);
    }
    area = a[0] + a[1] + a[2];
    if (fabsf(area) < 1 || a[0] * area < 0 || a[1] * area < 0 || a[2] * area < 0) {
        return 0;
    }
    for (i = 0; i < 3; i++) {
        at += p[i][far] * a[i] / area;
    }
    at = side & 1 ? -at : at;
    return at > 64 && at <= EDGE + 64;
}

static void piece_look(FloorModels *piece, u8 *wall, u8 *out) {
    static const s16 lines[6][2] = {{-24 * 64, -10 * 64}, {-24 * 64, 1 * 64}, {-24 * 64, 10 * 64}, {-56 * 64, -10 * 64}, {-56 * 64, 1 * 64}, {-56 * 64, 10 * 64}};
    static const u8 thirds[2][3] = {{0, 1, 2}, {0, 2, 3}};
    s32 n, i, k, side, line, t, met[4] = {0, 0, 0, 0};
    *wall = *out = 0;
    for (n = 0; n < piece->count; n++) {
        ModelPart *part = &piece->parts[n];
        Matrix m;
        s32 place[3] = {part->x, part->y, part->z};
        matrix_rotation(part->turn_x, part->turn_y, part->turn_z, &m);
        for (i = 0; i < part->model->face_count; i++) {
            float at[4][3], p[3][3];
            for (k = 0; k < 4; k++) {
                Vertex *v = &part->model->verts[part->model->shapes[i].vert[k]];
                for (t = 0; t < 3; t++) {
                    at[k][t] = (m.m[t][0] * v->x + m.m[t][1] * v->y + m.m[t][2] * v->z) / 4096.0f + place[t] * 64;
                }
                *out |= (at[k][0] > EDGE + OUT) << EAST | (at[k][0] < -EDGE - OUT) << WEST | (at[k][2] > EDGE + OUT) << NORTH | (at[k][2] < -EDGE - OUT) << SOUTH;
            }
            for (t = 0; t < 2; t++) {
                for (k = 0; k < 3; k++) {
                    memcpy(p[k], at[thirds[t][k]], sizeof p[k]);
                }
                for (side = 0; side < 4; side++) {
                    for (line = 0; line < 6; line++) {
                        met[side] |= meets(p, side, lines[line][0], lines[line][1]) << line;
                    }
                }
            }
        }
    }
    for (side = 0; side < 4; side++) {
        *wall |= (met[side] == 63) << side;
    }
}

/* The sides as they lie on the map, once the piece is turned. */
static s32 turned(s32 sides, s32 quarters) {
    static const u8 next[4] = {SOUTH, NORTH, EAST, WEST};      /* a quarter turn: x becomes -z, z becomes x */
    s32 side, n, out = 0;
    for (side = 0; side < 4; side++) {
        s32 to = side;
        for (n = 0; n < quarters; n++) {
            to = next[to];
        }
        out |= (sides >> side & 1) << to;
    }
    return out;
}

static void square_look(s32 what, s32 *wall, s32 *out) {
    s32 model = what & 0xff, list = model >= WALLS, n = list ? model - WALLS : model;
    if (model == NONE) {
        *wall = *out = 0;
        return;
    }
    if (!known[list][n].done) {
        known[list][n].done = 1;
        piece_look(list ? &g_floor->models_b[n] : &g_floor->models_a[n], &known[list][n].wall, &known[list][n].out);
    }
    *wall = turned(known[list][n].wall, list ? 0 : what >> 14 & 3);
    *out = turned(known[list][n].out, list ? 0 : what >> 14 & 3);
}

static void walls_find(void) {
    static u8 owner[4096];                      /* which room a square is of */
    static const s16 step[4] = {1, -1, -64, 64};
    s32 n, i, side, count = 0;
    memset(owner, NONE, sizeof owner);
    memset(closed, 0, sizeof closed);
    for (n = 0; g_rooms && n < g_rooms->count; n++) {
        Room *room = &g_rooms->rooms[n];
        if (room->flags & 0x2000) {
            s32 x0 = (room->place[0] & 7) * 8 + room->shape->x, y0 = (room->place[0] & 0xf8) + room->shape->y;
            for (i = 0; i < room->shape->w * room->shape->h; i++) {
                s32 x = x0 + i % room->shape->w, y = y0 + i / room->shape->w;
                if (x < 64 && y < 64 && room->shape->squares[i] != NONE) {
                    owner[(y << 6) + x] = n;
                }
            }
        }
    }
    for (n = 65; n < 4031; n++) {               /* a gap in a room, with the same room on three sides, is a part of it: one sees across */
        if (owner[n] == NONE && (g_map_objects[n] & 0xff) == NONE) {
            for (i = 0; i < 4; i++) {
                s32 same = 0;
                for (side = 0; side < 4; side++) {
                    same += owner[n + step[side]] == owner[n + step[i]] && (g_map_objects[n + step[side]] & 0xff) != NONE;
                }
                if (same >= 3 && owner[n + step[i]] != NONE) {
                    owner[n] = owner[n + step[i]];
                    break;
                }
            }
        }
    }
    for (n = 0; n < 4096; n++) {
        s32 wall, out, other_wall, other_out;
        if ((g_map_objects[n] & 0xff) == NONE && owner[n] == NONE) {
            continue;
        }
        square_look(g_map_objects[n], &wall, &out);
        for (side = 0; side < 4; side++) {
            s32 edge = side == EAST ? (n & 63) == 63 : side == WEST ? (n & 63) == 0 : side == NORTH ? n < 64 : n >= 4032, next = edge ? -1 : n + step[side];
            if (out >> side & 1 || owner[n] != NONE && next >= 0 && owner[next] == owner[n]) {
                continue;
            }
            if (next >= 0 && (g_map_objects[next] & 0xff) != NONE) {
                square_look(g_map_objects[next], &other_wall, &other_out);
                if (!(wall >> side & 1) && !(other_wall >> (side ^ 1) & 1)) {
                    continue;                   /* a way through */
                }
            }
            closed[n] |= 1 << side;
            count++;
        }
    }
    if (options.warp) {
        host_log("%d black walls", count);
    }
}

/* Once a picture, before the floor is drawn. */
void around_begin(void) {
    s32 n, sum = 1;
    if (!settings.depth || !settings.geometry || !(g_region & 0xff00) || g_layers[2].quads && g_layers[2].shown) {      /* under the sky one may see far */
        region_was = 0;
        return;
    }
    for (n = 0; n < 4096; n++) {
        sum = sum * 31 + (g_map_objects[n] & 0xc0ff);
    }
    if (sum != sum_was || region_was != g_region) {
        sum_was = sum;
        region_was = g_region;
        walls_find();
    }
    if (options.warp) {                         /* tests: nobody may ever go through one */
        static s32 was, region;
        s32 x = (g_player.x + 0x1000000) >> 19, y = (0x1000000 - g_player.z) >> 19, now = (y & 63) << 6 | (x & 63), by = now - was;
        s32 side = by == 1 ? EAST : by == -1 ? WEST : by == -64 ? NORTH : by == 64 ? SOUTH : -1;
        if (region == g_region && side >= 0 && (closed[was] >> side & 1 || closed[now] >> (side ^ 1) & 1)) {
            host_log("went through a black wall: %d %d side %d, %x to %x", was & 63, was >> 6, side, g_map_objects[was] & 0xffff, g_map_objects[now] & 0xffff);
        }
        was = now;
        region = g_region;
    }
}

s32 around_has(s32 n) { return region_was && closed[n]; }

/* The walls of one square: each looks into it, so nobody sees them from outside. */
void around_square(s32 n, Vec3 *at) {
    static Vertex verts[8];
    static FaceShape shapes[16][4];
    static TexturedFace faces[4];
    static TexturedModel models[16];
    static const u8 corners[4][4] = {{5, 4, 6, 7}, {0, 1, 3, 2}, {4, 0, 2, 6}, {1, 5, 7, 3}};     /* as seen from inside: above left, above right, below right, below left */
    DrawJob job;
    Matrix place;
    s32 i, side;
    if (!region_was || !closed[n]) {
        return;
    }
    if (!models[1].verts) {
        for (i = 0; i < 8; i++) {               /* bit 0: +z or -z ... */
            verts[i].x = i & 4 ? EDGE : -EDGE;
            verts[i].y = i & 2 ? LOW : -HIGH;
            verts[i].z = i & 1 ? -EDGE : EDGE;
        }
        for (i = 0; i < 4; i++) {
            faces[i].flags = 4;
            faces[i].clut = 0;
        }
        for (i = 1; i < 16; i++) {
            TexturedModel *m = &models[i];
            m->radius = 0x3000000;
            m->verts = verts;
            m->vert_count = 8;
            m->shapes = shapes[i];
            m->faces = faces;
            for (side = 0; side < 4; side++) {
                if (i >> side & 1) {
                    memcpy(shapes[i][m->face_count++].vert, corners[side], 4);
                }
            }
        }
    }
    memset(&job, 0, sizeof job);
    matrix_scale(0x1000, 0x1000, 0x1000, &place);
    place.t[0] = at->x;
    place.t[1] = at->y;
    place.t[2] = at->z;
    job.m = g_view.m;
    CompMatrixLV(&g_view.m, &place, &job.m);
    job.model = &models[closed[n]];
    job.size_x = job.size_y = job.size_z = 0x1000;
    render_job_run(&job, 0);
}
