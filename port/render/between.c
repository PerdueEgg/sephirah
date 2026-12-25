/* Smoother motion. The game draws 20 or 30 pictures a second. Every corner of the world is kept with its place in its model, and every model with its way to
 * the camera; so the last picture can be drawn again with the camera and the things a part of the way from where they were in the one before. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "between.h"
#include "render.h"

#define UNIT 1024.0f                            /* a square has 8 */
typedef struct { float m[3][3], t[3]; } Place;  /* in the world */
static Place *place_was, *place_now;
static int *pair, room, camera_jumps;
static float turn_back[3][3], eye_was[3], eye_now[3];

void moment_take(Moment *m, double at) {
    const Way *w = exact_ways(&m->count, &m->eye);
    if (m->room < m->count) {
        m->room = m->count + 1000;
        free(m->ways);
        m->ways = malloc(m->room * sizeof *m->ways);
    }
    memcpy(m->ways, w, m->count * sizeof *w);
    m->sky[0] = render_sky(0);
    m->sky[1] = render_sky(1);
    m->at = at;
}

static void invert(const float a[3][3], float b[3][3]) {
    double d = a[0][0] * (double)(a[1][1] * a[2][2] - a[1][2] * a[2][1]) - a[0][1] * (double)(a[1][0] * a[2][2] - a[1][2] * a[2][0]) + a[0][2] * (double)(a[1][0] * a[2][1] - a[1][1] * a[2][0]);
    int i, k;
    for (i = 0; i < 3; i++) {
        for (k = 0; k < 3; k++) {
            int p = (k + 1) % 3, q = (k + 2) % 3, r = (i + 1) % 3, s = (i + 2) % 3;
            b[i][k] = d ? (a[p][r] * a[q][s] - a[p][s] * a[q][r]) / d : 0;
        }
    }
}

static void turn(const float a[3][3], const float v[3], float out[3]) {
    int i;
    for (i = 0; i < 3; i++) {
        out[i] = a[i][0] * v[0] + a[i][1] * v[1] + a[i][2] * v[2];
    }
}

static void multiply(const float a[3][3], const float b[3][3], float out[3][3]) {
    int i, k;
    for (i = 0; i < 3; i++) {
        for (k = 0; k < 3; k++) {
            out[i][k] = a[i][0] * b[0][k] + a[i][1] * b[1][k] + a[i][2] * b[2][k];
        }
    }
}

static void to_world(const Moment *m, float back[3][3], Place *out) {
    int i, k;
    for (i = 1; i < m->count; i++) {
        float t[3];
        for (k = 0; k < 3; k++) {
            t[k] = m->ways[i].t[k] - m->eye.t[k];
        }
        turn(back, t, out[i].t);
        multiply(back, m->ways[i].m, out[i].m);
    }
}

static float apart(const float a[3], const float b[3]) {
    float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
    return x * x + y * y + z * z;
}

/* How alike are two ways to look? 1 = the same. */
static float alike(const float a[3][3], const float b[3][3]) {
    float ab = 0, aa = 0, bb = 0;
    int i, k;
    for (i = 0; i < 3; i++) {
        for (k = 0; k < 3; k++) {
            ab += a[i][k] * b[i][k];
            aa += a[i][k] * a[i][k];
            bb += b[i][k] * b[i][k];
        }
    }
    return aa > 0 && bb > 0 ? ab / sqrtf(aa * bb) : 1;
}

void moment_pair(const Moment *was, const Moment *now) {
    static char *taken;
    float back[3][3], minus[3];
    int i, k, most = was->count > now->count ? was->count : now->count;
    if (room < most) {
        room = most + 1000;
        place_was = realloc(place_was, room * sizeof *place_was);
        place_now = realloc(place_now, room * sizeof *place_now);
        pair = realloc(pair, room * sizeof *pair);
        taken = realloc(taken, room);
    }
    memset(taken, 0, room);
    invert(was->eye.m, back);
    invert(now->eye.m, turn_back);
    for (k = 0; k < 3; k++) {
        minus[k] = -was->eye.t[k];
    }
    turn(back, minus, eye_was);
    for (k = 0; k < 3; k++) {
        minus[k] = -now->eye.t[k];
    }
    turn(turn_back, minus, eye_now);
    camera_jumps = !was->eye.is || !now->eye.is || apart(eye_was, eye_now) > 9 * UNIT * UNIT || alike(was->eye.m, now->eye.m) < 0.8f;
    to_world(was, back, place_was);
    to_world(now, turn_back, place_now);
    for (i = 1; i < now->count; i++) {
        const Way *w = &now->ways[i];
        float best = 6 * UNIT * UNIT;           /* faster than 2.4 units a picture nothing goes */
        pair[i] = 0;
        if (w->kind == WAY_STILL) {
            continue;
        }
        for (k = 1; k < was->count; k++) {
            const Way *o = &was->ways[k];
            if (o->kind == w->kind && o->model == w->model && !taken[k]) {
                float d = apart(place_was[k].t, place_now[i].t);
                if (d < best) {
                    best = d;
                    pair[i] = k;
                    if (d < 1) {
                        break;
                    }
                }
            }
        }
        taken[pair[i]] = 1;
    }
}

static int around(int d) { return (d & 511) > 255 ? (d & 511) - 512 : d & 511; }

void moment_between(const Moment *was, const Moment *now, float part, Way *out, float sky[2]) {
    float eye[3][3], at[3];
    int i, k, n;
    memcpy(out, now->ways, now->count * sizeof *out);
    sky[0] = sky[1] = 0;
    if (part >= 1 || camera_jumps) {
        return;
    }
    for (n = 0; n < 2; n++) {
        if (was->sky[n] && now->sky[n]) {
            sky[n] = -around(was->sky[n] - now->sky[n]) * (1 - part);
        }
    }
    for (i = 0; i < 3; i++) {                   /* the camera: its place, and where it looks, each row as long as it should be */
        float a = 0, b = 0, c = 0;
        at[i] = eye_was[i] + (eye_now[i] - eye_was[i]) * part;
        for (k = 0; k < 3; k++) {
            float x = was->eye.m[i][k], y = now->eye.m[i][k];
            eye[i][k] = x + (y - x) * part;
            a += x * x;
            b += y * y;
            c += eye[i][k] * eye[i][k];
        }
        c = c > 0 ? (sqrtf(a) + (sqrtf(b) - sqrtf(a)) * part) / sqrtf(c) : 1;
        for (k = 0; k < 3; k++) {
            eye[i][k] *= c;
        }
    }
    for (i = 1; i < now->count; i++) {
        Place p = place_now[i];
        if (pair[i]) {
            const Place *o = &place_was[pair[i]];
            int turns = out[i].kind == WAY_THING && alike(o->m, p.m) > 0.7f;
            for (n = 0; n < 3; n++) {
                p.t[n] = o->t[n] + (p.t[n] - o->t[n]) * part;
                for (k = 0; turns && k < 3; k++) {
                    p.m[n][k] = o->m[n][k] + (p.m[n][k] - o->m[n][k]) * part;
                }
            }
        }
        for (k = 0; k < 3; k++) {
            p.t[k] -= at[k];
        }
        turn(eye, p.t, out[i].t);
        if (out[i].kind != WAY_FACING) {
            multiply(eye, p.m, out[i].m);
        }
    }
}
