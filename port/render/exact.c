/* A second, exact account of what the geometry processor works out (exact.h). */
#include <math.h>
#include <string.h>
#include "../gte/gte.h"
#include "exact.h"
#include "../host/settings.h"

#define START 0x80000000u
#define SIZE 0x200000u
#define MORE 0x800000u                          /* and the port's own part (port/host/memory.c) */
#define MORE_SIZE 0x400000u                     /* only the part with the lists */
static Exact list[(SIZE + MORE_SIZE) / 4];

static Exact *of(const void *at) {
    unsigned n = (unsigned)(size_t)at - START;
    return n < SIZE ? &list[n / 4] : n - MORE < MORE_SIZE ? &list[(n - MORE + SIZE) / 4] : 0;
}
static unsigned picture = 2;
static int drawn;
static struct { float x, y, z; short at[3]; unsigned short job; } points[3];     /* these two go along with the processor's own short lists */
static struct { unsigned raw; short light[3], dark; } colors[3];

int exact_open;

#define WAYS 30000
static Way ways[WAYS];
static int way_count;
static Eye eye_now;
static short way_was[9];
static int way_was_at[3];
static const void *job_model;
static int job_kind, job_new;

EITHER_SIDE void exact_scene(const Eye *eye) {
    eye_now = *eye;
    way_count = 1;                              /* 0 = none */
    job_new = 1;
}

EITHER_SIDE void exact_job(const void *model, int kind) {
    job_model = model;
    job_kind = kind;
    job_new = 1;
}

static int part_now = -1;
static const unsigned *face_flags;
EITHER_SIDE void exact_part(int part, const unsigned *flags) {
    part_now = part;
    face_flags = flags;
}

/* Posters, signs and pipes lie in one plane with the wall. The game marks what comes first: a wall goes by its farthest corner (0x400), what lies on it by the middle (0x200) or the nearest one (0).
 * On the console that only decides together with the distance, so it could change with every step, and flicker. Of the same kind the earlier part of the square is on top, as there. */
static int from_behind;                         /* the face that is worked out now */
enum { LEVEL_BACK = -16, LEVEL_BEHIND = -32 };
static int lying;
EITHER_SIDE void exact_lying(int is) { lying = is; }

static int level(void) {
    if (lying) {
        return LEVEL_LYING;
    }
    if (part_now == PART_BEHIND) {
        return LEVEL_BEHIND;
    }
    if (from_behind && face_flags && *face_flags & (EXACT_BOTH | EXACT_SOLID)) {                          /* on the other side of a wall there can be another wall: that one is seen then */
        return LEVEL_BACK;
    }
    unsigned flags = face_flags ? *face_flags & 0x600 : 0;
    return part_now < 0 ? LEVEL_THINGS : (flags & 0x400 ? 0 : flags ? 32 : 64) + (part_now < 15 ? 15 - part_now : 0) * 2;
}

const Way *exact_ways(int *count, Eye *eye) {
    *count = way_count;
    *eye = eye_now;
    return ways;
}

static unsigned short way(void) {
    Way *w;
    int i, k;
    if (!exact_open) {
        return 0;
    }
    if (!job_new && !memcmp(way_was, stgte.rt, sizeof way_was) && !memcmp(way_was_at, stgte.tr, sizeof way_was_at)) {
        return way_count - 1;
    }
    if (way_count >= WAYS) {
        return 0;
    }
    job_new = 0;
    memcpy(way_was, stgte.rt, sizeof way_was);
    memcpy(way_was_at, stgte.tr, sizeof way_was_at);
    w = &ways[way_count++];
    for (i = 0; i < 3; i++) {
        for (k = 0; k < 3; k++) {
            w->m[i][k] = stgte.rt[i][k] / 4096.0f;
        }
        w->t[i] = stgte.tr[i];
    }
    w->h = stgte.h;
    w->x = stgte.ofx / 65536.0f;
    w->y = stgte.ofy / 65536.0f;
    w->model = job_model;
    w->kind = job_kind;
    return way_count - 1;
}
#define KNEE 30000

/* most: a corner behind the camera counts as at the edge itself. Farther out, the game would take the face for one that is too big, and set room aside to cut it up. */
static short beside(float at, float middle, float z, int most) {
    float s = z > 1 ? at / z : at < middle * z ? 0 : most;
    return s < -1000 ? -1000 : s > 1000 ? 1000 : s;
}

/* The game leaves out a face that is beside the picture; but it may come in before the next one. One corner is moved to the edge then, and no other: the game
 * puts see-through faces in order by where they lie over each other. It works out the fourth corner first. (Which models are looked at at all is decided
 * before, in port/sdk/render.c.) */
static short fourth[2];
static struct { double at[3]; short place[3]; } fourth_point;       /* the face's third corner as one goes around it; worked out before the others */
static void into_picture(int way, int most) {
    int i, low = fourth[way], high = low;
    for (i = 0; i < 3; i++) {
        low = stgte.sxy[i][way] < low ? stgte.sxy[i][way] : low;
        high = stgte.sxy[i][way] > high ? stgte.sxy[i][way] : high;
    }
    if (high < 0) {
        stgte.sxy[0][way] = 0;
    } else if (low > most) {
        stgte.sxy[0][way] = most;
    }
}

static void project(int n) {
    const short *v = stgte.v[n];
    float at[3], z;
    int i;
    for (i = 0; i < 3; i++) {
        at[i] = stgte.tr[i] + (stgte.rt[i][0] * v[0] + stgte.rt[i][1] * v[1] + (float)stgte.rt[i][2] * v[2]) / 4096.0f;
    }
    z = at[2];
    points[0] = points[1];
    points[1] = points[2];
    points[2].x = stgte.ofx / 65536.0f * z + at[0] * stgte.h;
    points[2].y = stgte.ofy / 65536.0f * z + at[1] * stgte.h;
    points[2].z = z;
    memcpy(points[2].at, v, sizeof points[2].at);
    points[2].job = way();
}

/* The depth of a corner behind the camera, or almost there. The game puts a see-through face one depth before the nearest solid one that it lies over, and never draws the
 * depth 0: so nothing solid may be nearer than the depth 2. A face that is behind the camera as a whole counts as far away, else it would pull all that is see-through
 * to the front. */
#define NEAREST 128
#define BEHIND 65472

EITHER_SIDE void exact_project(int three) {
    static int others;                          /* the three corners before this one are behind the camera */
    int i;
    for (i = 0; i < (three ? 3 : 1); i++) {
        project(i);
    }
    stgte_command(three ? STGTE_RTPT : STGTE_RTPS);
    if (exact_open) {
        int all = (stgte.flag & 0x80000000u) != 0;
        others = three ? points[0].z < 1 && points[1].z < 1 && points[2].z < 1 : others;
        for (i = three ? 0 : 2; i < 3; i++) {
            float z = points[i].z;
            if (all) {                          /* a corner behind the camera counts as far out on its side: then the game keeps the face if any of it may be seen */
                stgte.sxy[i][0] = beside(points[i].x, stgte.ofx / 65536.0f, z, 383);
                stgte.sxy[i][1] = beside(points[i].y, stgte.ofy / 65536.0f, z, 239);
                stgte.sz[i + 1] = z < 0 ? 0 : z < KNEE ? z : KNEE;
            }
            if (z < NEAREST) {
                stgte.sz[i + 1] = others && z < 1 ? BEHIND : NEAREST;
            }
            if (z > KNEE) {                     /* the game's order of drawing knows 1,023 depths: the far ones get closer together */
                stgte.sz[i + 1] = KNEE + 35500 * (z - KNEE) / (z - KNEE + 80000);
            }
        }
        if (three) {
            into_picture(0, 384);
            into_picture(1, 240);
        } else {
            fourth[0] = stgte.sxy[2][0];
            fourth[1] = stgte.sxy[2][1];
            fourth_point.at[0] = points[2].x;
            fourth_point.at[1] = points[2].y;
            fourth_point.at[2] = points[2].z;
            memcpy(fourth_point.place, points[2].at, sizeof points[2].at);
        }
        stgte.flag = 0;
    }
}

/* The camera stands a little behind the player, and so sometimes inside a pillar or beam. Its far sides, seen from within, would cover everything: what is nearer than this is left out, as on the console. */
#define TOO_NEAR 1600.0                          /* 1024 = a unit; the eye is 1.2 behind the player */
#define TOO_FAR (96 * 1024.0)                    /* 12 squares */
EITHER_SIDE extern float render_view_by(void);
EITHER_SIDE extern int render_squeeze(void);
static int too_near(double a[3][3]) {
    double down = 1 / (render_view_by() * stgte.h), across = down * 4096 / render_squeeze(), p[3][3], from[3], long_, at;
    int i, k;
    for (i = 0; i < 3; i++) {
        p[i][0] = (a[i][0] - stgte.ofx / 65536.0 * a[i][2]) * across;
        p[i][1] = (a[i][1] - stgte.ofy / 65536.0 * a[i][2]) * down;
        p[i][2] = a[i][2];
    }
    memcpy(from, p[0], sizeof from);            /* the nearest point of the face, which is close to a rectangle: as far along each of its sides as it goes */
    for (i = 1; i < 3; i++) {
        for (long_ = at = 0, k = 0; k < 3; k++) {
            long_ += (p[i][k] - p[0][k]) * (p[i][k] - p[0][k]);
            at -= p[0][k] * (p[i][k] - p[0][k]);
        }
        at = long_ < 1e-6 || at < 0 ? 0 : at > long_ ? 1 : at / long_;
        for (k = 0; k < 3; k++) {
            from[k] += at * (p[i][k] - p[0][k]);
        }
    }
    return from[0] * from[0] + from[1] * from[1] + from[2] * from[2] < TOO_NEAR * TOO_NEAR;
}

static int too_far(const double at[3]) {
    double x = (at[0] - stgte.ofx / 65536.0 * at[2]) * 4096 / (render_view_by() * stgte.h * render_squeeze());
    return x * x + at[2] * at[2] > TOO_FAR * TOO_FAR;
}

/* Which way does a face look? Worked out in space, as a corner may be behind the camera. */
EITHER_SIDE void exact_nclip(void) {
    stgte_command(STGTE_NCLIP);
    if (exact_open) {
        double a[3][3], d, least;
        int i;
        for (i = 0; i < 3; i++) {
            a[i][0] = points[i].x;
            a[i][1] = points[i].y;
            a[i][2] = points[i].z;
        }
        /* A triangle is a face with one corner twice. If that is among the three that are asked here, the console cannot tell and shows it from both sides: such pieces of the walls beside the
         * arches flickered with the wall behind them, and faces of the spheres in town showed through. The fourth corner decides then. Around the face the order is 0, 1, fourth, 2. */
        if (!memcmp(points[0].at, points[1].at, sizeof points[0].at)) {
            memcpy(a[1], fourth_point.at, sizeof a[1]);
        } else if (!memcmp(points[0].at, points[2].at, sizeof points[0].at)) {
            memcpy(a[2], fourth_point.at, sizeof a[2]);
        }
        d = a[0][0] * (a[1][1] * a[2][2] - a[1][2] * a[2][1]) - a[0][1] * (a[1][0] * a[2][2] - a[1][2] * a[2][0]) + a[0][2] * (a[1][0] * a[2][1] - a[1][1] * a[2][0]);
        /* Many faces are triangles with one corner twice: 0, which the game keeps. That must not become a little less than 0: smaller than a dot counts as 0. */
        least = a[0][2] > 200 && a[1][2] > 200 && a[2][2] > 200 ? a[0][2] * a[1][2] * a[2][2]
              : 1e-6 * ((fabs(a[0][0]) + fabs(a[0][1])) * (fabs(a[1][0]) + fabs(a[1][1])) * fabs(a[2][2]) + (fabs(a[1][0]) + fabs(a[1][1])) * (fabs(a[2][0]) + fabs(a[2][1])) * fabs(a[0][2])
                        + (fabs(a[2][0]) + fabs(a[2][1])) * (fabs(a[0][0]) + fabs(a[0][1])) * fabs(a[1][2]));
        d = fabs(d) < least ? 0 : d;
        from_behind = d < 0 && settings.depth && settings.geometry && face_flags && (*face_flags & EXACT_BOTH || *face_flags & EXACT_SOLID && !too_far(a[0])) && !too_near(a);
        stgte.mac[0] = d > 0 || from_behind ? 1 : d < 0 ? -1 : 0;
    }
}

EITHER_SIDE void exact_light(void) {
    int i;
    colors[0] = colors[1];
    colors[1] = colors[2];
    memcpy(&colors[2].raw, stgte.rgbc, 4);
    for (i = 0; i < 3; i++) {
        colors[2].light[i] = stgte.ir[i + 1];
    }
    colors[2].dark = stgte.ir[0];
    stgte_command(STGTE_DCPL);
}

EITHER_SIDE Exact *exact_new(const void *at, unsigned word) {
    static Exact nowhere;
    Exact *e = of(at);
    e = e ? e : &nowhere;
    if (drawn) {                                /* a new scene begins. While the game stands still it draws the last ones again and again */
        drawn = 0;
        picture++;
    }
    e->word = word;
    e->stamp = picture;
    return e;
}

/* Stores a register as the console does, and beside it what is known about it. */
EITHER_SIDE void exact_store(unsigned reg, void *at) {
    stgte_swc2(reg, at);
    if (reg >= 12 && reg <= 14) {
        Exact *e = exact_new(at, *(unsigned *)at);
        memcpy(&e->is.corner, &points[reg - 12], sizeof points[0]);
        e->is.corner.level = level();
    } else if (reg >= 20 && reg <= 22) {
        Exact *e = exact_new(at, *(unsigned *)at);
        memcpy(&e->is.color, &colors[reg - 20], sizeof colors[0]);
    }
}

EITHER_SIDE const Exact *exact_find(const void *at, unsigned mask) {
    const Exact *e = of(at);
    return e && e->stamp + 1 >= picture && !((e->word ^ *(const unsigned *)at) & mask) ? e : 0;
}

EITHER_SIDE void exact_next_picture(void) { drawn = 1; }
