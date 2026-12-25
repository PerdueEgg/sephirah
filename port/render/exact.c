/* A second, exact account of what the geometry processor works out (exact.h). */
#include <string.h>
#include "../gte/gte.h"
#include "exact.h"

#define START 0x80000000u
#define SIZE 0x200000u
#define MORE 0x800000u                          /* and the port's own part (port/host/memory.c) */
#define MORE_SIZE 0x400000u
static Exact list[(SIZE + MORE_SIZE) / 4];

static Exact *of(const void *at) {
    unsigned n = (unsigned)at - START;
    return n < SIZE ? &list[n / 4] : n - MORE < MORE_SIZE ? &list[(n - MORE + SIZE) / 4] : 0;
}
static unsigned picture = 2;
static int drawn;
static struct { float x, y, z; } points[3];     /* these two go along with the processor's own short lists */
static struct { unsigned raw; short light[3], dark; } colors[3];

int exact_open;
#define KNEE 30000

static short beside(float at, float middle, float z) {
    float s = z > 1 ? at / z : at < middle * z ? -1000 : 1000;
    return s < -1000 ? -1000 : s > 1000 ? 1000 : s;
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
}

void exact_project(int three) {
    int i;
    for (i = 0; i < (three ? 3 : 1); i++) {
        project(i);
    }
    stgte_command(three ? STGTE_RTPT : STGTE_RTPS);
    if (exact_open) {
        int all = (stgte.flag & 0x80000000u) != 0;
        for (i = three ? 0 : 2; i < 3; i++) {
            float z = points[i].z;
            if (all) {                          /* a corner behind the camera counts as far out on its side: then the game keeps the face if any of it may be seen */
                stgte.sxy[i][0] = beside(points[i].x, stgte.ofx / 65536.0f, z);
                stgte.sxy[i][1] = beside(points[i].y, stgte.ofy / 65536.0f, z);
                stgte.sz[i + 1] = z < 0 ? 0 : z < KNEE ? z : KNEE;
            }
            if (z > KNEE) {                     /* the game's order of drawing knows 1,023 depths: the far ones get closer together */
                stgte.sz[i + 1] = KNEE + 35500 * (z - KNEE) / (z - KNEE + 80000);
            }
        }
        stgte.flag = 0;
    }
}

/* Which way does a face look? Worked out in space, as a corner may be behind the camera. */
void exact_nclip(void) {
    stgte_command(STGTE_NCLIP);
    if (exact_open) {
        float a[3][3], d;
        int i;
        for (i = 0; i < 3; i++) {
            a[i][0] = points[i].x;
            a[i][1] = points[i].y;
            a[i][2] = points[i].z;
        }
        d = a[0][0] * (a[1][1] * a[2][2] - a[1][2] * a[2][1]) - a[0][1] * (a[1][0] * a[2][2] - a[1][2] * a[2][0]) + a[0][2] * (a[1][0] * a[2][1] - a[1][1] * a[2][0]);
        if (a[0][2] < 200 || a[1][2] < 200 || a[2][2] < 200 || a[0][2] > 60000 || a[1][2] > 60000 || a[2][2] > 60000) {
            stgte.mac[0] = d > 0 ? 1 : d < 0 ? -1 : 0;
        }
    }
}

void exact_light(void) {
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

Exact *exact_new(const void *at, unsigned word) {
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
void exact_store(unsigned reg, void *at) {
    stgte_swc2(reg, at);
    if (reg >= 12 && reg <= 14) {
        Exact *e = exact_new(at, *(unsigned *)at);
        e->is.point.x = points[reg - 12].x;
        e->is.point.y = points[reg - 12].y;
        e->is.point.z = points[reg - 12].z;
    } else if (reg >= 20 && reg <= 22) {
        Exact *e = exact_new(at, *(unsigned *)at);
        memcpy(&e->is.color, &colors[reg - 20], sizeof colors[0]);
    }
}

const Exact *exact_find(const void *at, unsigned mask) {
    const Exact *e = of(at);
    return e && e->stamp + 1 >= picture && !((e->word ^ *(const unsigned *)at) & mask) ? e : 0;
}

void exact_next_picture(void) { drawn = 1; }
