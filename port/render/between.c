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
static float eye_was[3], eye_now[3];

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

/* The console rounds the place of every part of the world anew for each picture, so that they tremble against each other when the camera moves. What is where it
 * was in the picture before, as nearly as that rounding, is exactly there. */
static void hold_still(const Moment *was, const Moment *now) {
    static int heads[1024], *next, room_next;
    int i, k, n;
    if (room_next < room) {
        room_next = room;
        next = realloc(next, room * sizeof *next);
    }
    memset(heads, 0, sizeof heads);
#define HEAD(w) heads[((unsigned)(size_t)(w)->model >> 2 ^ (unsigned)(size_t)(w)->model >> 12) & 1023]
    for (i = 1; i < was->count; i++) {
        next[i] = HEAD(&was->ways[i]);
        HEAD(&was->ways[i]) = i;
    }
    for (i = 1; i < now->count; i++) {
        const Way *w = &now->ways[i];
        for (k = w->kind == WAY_HAND ? 0 : HEAD(w); k; k = next[k]) {
            const Place *o = &place_was[k];
            Place *p = &place_now[i];
            float most = 0;
            if (was->ways[k].model != w->model || was->ways[k].kind != w->kind || apart(o->t, p->t) > 12) {
                continue;
            }
            for (n = 0; n < 9; n++) {
                float d = fabsf(o->m[n / 3][n % 3] - p->m[n / 3][n % 3]);
                most = d > most ? d : most;
            }
            if (most < 0.002f || w->kind == WAY_FACING) {
                memcpy(p->t, o->t, sizeof p->t);
                if (w->kind != WAY_FACING) {
                    memcpy(p->m, o->m, sizeof p->m);
                }
                break;
            }
        }
    }
#undef HEAD
}

void moment_pair(const Moment *was, const Moment *now) {
    static char *taken;
    static const Moment *last;
    static double last_at;
    float back[3][3];
    int i, k, most = was->count > now->count ? was->count : now->count;
    Place *other;
    if (room < most) {
        room = most + 1000;
        place_was = realloc(place_was, room * sizeof *place_was);
        place_now = realloc(place_now, room * sizeof *place_now);
        pair = realloc(pair, room * sizeof *pair);
        taken = realloc(taken, room);
    }
    memset(taken, 0, room);
    other = place_was;
    place_was = place_now;
    place_now = other;
    if (last != was || last_at != was->at) {    /* otherwise they are known, and what stood still stays there */
        invert(was->eye.m, back);
        to_world(was, back, place_was);
    }
    invert(now->eye.m, back);
    to_world(now, back, place_now);
    last = now;
    last_at = now->at;
    memcpy(eye_was, was->eye.at, sizeof eye_was);
    memcpy(eye_now, now->eye.at, sizeof eye_now);
    camera_jumps = !was->eye.is || !now->eye.is || apart(eye_was, eye_now) > 9 * UNIT * UNIT || alike(was->eye.fine, now->eye.fine) < 0.8f;
    hold_still(was, now);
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

/* The eye turned by the mouse since the game knew of it: around the world's upright, then up or down. `to` = the eye's own three directions, each as long as it is. */
static void turn_eye(float m[3][3], float by, float up) {
    float c = cosf(by / 57.29578f), s = sinf(by / 57.29578f), long_[3];
    int i, k;
    for (i = 0; i < 3; i++) {
        float x = m[i][0] * c + m[i][2] * s, z = m[i][2] * c - m[i][0] * s;
        m[i][0] = x;
        m[i][2] = z;
        long_[i] = sqrtf(m[i][0] * m[i][0] + m[i][1] * m[i][1] + m[i][2] * m[i][2]);
    }
    c = cosf(up / 57.29578f);
    s = sinf(up / 57.29578f);
    for (k = 0; k < 3 && long_[1] > 0 && long_[2] > 0; k++) {
        float down = m[1][k] / long_[1], ahead = m[2][k] / long_[2];
        m[1][k] = (down * c + ahead * s) * long_[1];
        m[2][k] = (ahead * c - down * s) * long_[2];
    }
}

/* How far a creature's picture leans back when one looks up or down: it stands upright, but not when one looks at it from high above. */
EITHER_SIDE float upright(float up) { return up > 45 ? 45 : up < -45 ? -45 : up; }

void moment_between(const Moment *was, const Moment *now, float part, const Lead *lead, Way *out, float sky[2], Eye *seen) {
    float eye[3][3], at[3], up, lean, c, s, squeeze;
    int i, k, n, still = part >= 1 || camera_jumps;
    memcpy(out, now->ways, now->count * sizeof *out);
    *seen = now->eye;
    sky[0] = sky[1] = 0;
    part = still ? 1 : part;
    for (n = 0; n < 2 && !still; n++) {
        if (was->sky[n] && now->sky[n]) {
            sky[n] = -around(was->sky[n] - now->sky[n]) * (1 - part);
        }
    }
    for (i = 0; i < 3; i++) {                   /* the camera: its place, and where it looks, each row as long as it should be */
        float a = 0, b = 0, d = 0;
        at[i] = still ? eye_now[i] : eye_was[i] + (eye_now[i] - eye_was[i]) * part;
        for (k = 0; k < 3; k++) {
            float x = still ? now->eye.fine[i][k] : was->eye.fine[i][k], y = now->eye.fine[i][k];
            eye[i][k] = x + (y - x) * part;
            a += x * x;
            b += y * y;
            d += eye[i][k] * eye[i][k];
        }
        d = d > 0 ? (sqrtf(a) + (sqrtf(b) - sqrtf(a)) * part) / sqrtf(d) : 1;
        for (k = 0; k < 3; k++) {
            eye[i][k] *= d;
        }
    }
    up = still ? now->eye.up : was->eye.up + (now->eye.up - was->eye.up) * part;
    if (lead->is) {
        const Eye *old = still ? &now->eye : &was->eye;
        float more = lead->looked - (old->looked + (now->eye.looked - old->looked) * part);
        more = up + more > lead->most ? lead->most - up : up + more < -lead->most ? -lead->most - up : more;
        float x = eye[2][0], z = eye[2][2], long_ = sqrtf(x * x + z * z);
        turn_eye(eye, lead->turned - (old->turned + (now->eye.turned - old->turned) * part), 0);
        if (long_ > 0) {                        /* the eye goes around the player's place, a little before it */
            at[0] += (x - eye[2][0]) / long_ * now->eye.behind;
            at[2] += (z - eye[2][2]) / long_ * now->eye.behind;
        }
        turn_eye(eye, 0, more);
        up += more;
        /* A flat sky goes along, as the game moves it: 512 dots for once around, and the tower by the sine of its direction (ground_background_turn, ground_sun_turn). */
        x = lead->turned - (old->turned + (now->eye.turned - old->turned) * part);
        sky[0] -= now->sky[0] ? x * 512 / 360 : 0;
        if (now->sky[1]) {
            float is = around(-(now->sky[1] - 1) - 0x88) + sky[1], way = asinf(is > 256 ? 1 : is < -256 ? -1 : is / 256);
            sky[1] += 256 * (sinf(way - x / 57.29578f) - sinf(way));
        }
    }
    memcpy(seen->m, eye, sizeof eye);
    seen->up = up;
    lean = (upright(up) - upright(now->eye.up)) / 57.29578f;
    c = cosf(lean);
    s = sinf(lean);
    for (i = 0, squeeze = 0; i < 3; i++) {
        squeeze += eye[1][i] * eye[1][i];
    }
    squeeze = sqrtf(squeeze);
    for (i = 1; i < now->count; i++) {
        Place p = place_now[i];
        if (out[i].kind == WAY_HAND) {
            continue;
        }
        if (pair[i] && !still) {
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
        } else if (lean) {
            for (k = 0; k < 3 && squeeze > 0; k++) {
                float down = out[i].m[1][k] / squeeze, ahead = out[i].m[2][k];
                out[i].m[1][k] = (down * c + ahead * s) * squeeze;
                out[i].m[2][k] = ahead * c - down * s;
            }
        }
    }
}
