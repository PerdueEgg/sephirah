/* What the films' packing has done to their pictures is taken back as far as it can be, on the PC's side, after the Japanese letters have gone (port/text/film_words.c) and before the picture is
 * enlarged (film_fragment in port/render/shaders.h).
 *
 * Blocks and the noise around edges: both consoles keep squares of dots apart from each other. So the picture is taken apart into squares of 8 x 8 again, at sixteen places that lie between the old
 * ones, what is weaker than the packing's own steps is left out, and the results are laid over each other (known as shifted transforms). The PlayStation's films say how coarse each picture was
 * packed (1 to 9), and it goes by that: a finely packed one is hardly touched.
 * Colors: both have one for four dots. In between they are blended, more towards the neighbor whose brightness is nearer, so that they stay inside their outlines.
 * Contrast: most films were made for a TV's range of brightness, where black is 16 and white 235. */
#include <emmintrin.h>
#include <math.h>
#include <string.h>
#include "host.h"
#include "settings.h"
#include "film_look.h"

enum { MOST_WIDE = 352, HIGH = 224, EDGE = 8, ROOM = MOST_WIDE + 2 * EDGE, ROOM_HIGH = HIGH + 2 * EDGE };

static struct { int black, white, saturn; } film = {0, 255, 0};

/* The films have square dots, with 240 lines for 4:3. Only in the title's film, on both discs, the scenes are drawn about 12 % too wide (its lights and spheres, measured) while the squares behind its
 * names are not: 4:3 for the 224 lines that are seen lies in between. In the other films round things are round, or a little too narrow. */
static int narrow;
float film_look_shape(void) { return narrow ? 4 / 3.0f * (240 - 2 * FILM_BARS) / 240 : 4 / 3.0f; }

EITHER_SIDE void film_look_begin(const char *name, int saturn) {
    static const struct { const char *name; int black[2], white[2]; } others[] = {     /* PlayStation, Saturn */
        {"END", {0, 0}, {255, 255}}, {"DEMO", {0, 19}, {255, 226}}, {"TITLE02", {28, 15}, {220, 234}}};
    unsigned i;
    film.black = 15;
    film.white = 234;
    film.saturn = saturn;
    narrow = !strcmp(name, "TITLE01");
    for (i = 0; i < sizeof others / sizeof *others; i++) {
        if (!strcmp(name, others[i].name)) {
            film.black = others[i].black[saturn];
            film.white = others[i].white[saturn];
        }
    }
}

/* ---- squares of 8 x 8 ---- */

typedef __m128 Square[8][2];
static float waves[4][4], halves[4][4];          /* the even and the odd ones, for the sums and the differences of opposite rows */

static void waves_make(void) {
    int k, n;
    for (k = 0; k < 4; k++) {
        for (n = 0; n < 4; n++) {
            waves[k][n] = (float)(cos(M_PI * (2 * n + 1) * (2 * k) / 16) * (k ? 0.5 : sqrt(0.125)));
            halves[k][n] = (float)(cos(M_PI * (2 * n + 1) * (2 * k + 1) / 16) * 0.5);
        }
    }
}

static inline void apart(Square b) {            /* down the columns */
    int c, k;
    for (c = 0; c < 2; c++) {
        __m128 s[4], d[4];
        for (k = 0; k < 4; k++) {
            s[k] = _mm_add_ps(b[k][c], b[7 - k][c]);
            d[k] = _mm_sub_ps(b[k][c], b[7 - k][c]);
        }
#define SUM(t, v) _mm_add_ps(_mm_add_ps(_mm_mul_ps(_mm_set1_ps(t[0]), v[0]), _mm_mul_ps(_mm_set1_ps(t[1]), v[1])), _mm_add_ps(_mm_mul_ps(_mm_set1_ps(t[2]), v[2]), _mm_mul_ps(_mm_set1_ps(t[3]), v[3])))
        for (k = 0; k < 4; k++) {
            b[2 * k][c] = SUM(waves[k], s);
            b[2 * k + 1][c] = SUM(halves[k], d);
        }
    }
}

static inline void together(Square b) {
    int c, n;
    for (c = 0; c < 2; c++) {
        __m128 even[4], odd[4];
#define TURNED(t, n, i) _mm_add_ps(_mm_add_ps(_mm_mul_ps(_mm_set1_ps(t[0][n]), b[i][c]), _mm_mul_ps(_mm_set1_ps(t[1][n]), b[i + 2][c])), \
    _mm_add_ps(_mm_mul_ps(_mm_set1_ps(t[2][n]), b[i + 4][c]), _mm_mul_ps(_mm_set1_ps(t[3][n]), b[i + 6][c])))
        for (n = 0; n < 4; n++) {
            even[n] = TURNED(waves, n, 0);
            odd[n] = TURNED(halves, n, 1);
        }
        for (n = 0; n < 4; n++) {
            b[n][c] = _mm_add_ps(even[n], odd[n]);
            b[7 - n][c] = _mm_sub_ps(even[n], odd[n]);
        }
    }
}

static inline void turn(Square b) {
    int k;
    _MM_TRANSPOSE4_PS(b[0][0], b[1][0], b[2][0], b[3][0]);
    _MM_TRANSPOSE4_PS(b[4][1], b[5][1], b[6][1], b[7][1]);
    _MM_TRANSPOSE4_PS(b[0][1], b[1][1], b[2][1], b[3][1]);
    _MM_TRANSPOSE4_PS(b[4][0], b[5][0], b[6][0], b[7][0]);
    for (k = 0; k < 4; k++) {
        __m128 t = b[k][1];
        b[k][1] = b[k + 4][0];
        b[k + 4][0] = t;
    }
}

/* least: what counts, for each wave (turned) */
static void smooth(float plane[ROOM_HIGH][ROOM], int wide, int high, float least[8][8]) {
    static float sum[ROOM_HIGH][ROOM] __attribute__((aligned(16))), much[ROOM_HIGH][ROOM] __attribute__((aligned(16)));
    static const signed char places[16][2] = {{0, 0}, {4, 4}, {0, 4}, {4, 0}, {2, 2}, {6, 6}, {2, 6}, {6, 2}, {1, 3}, {5, 7}, {3, 5}, {7, 1}, {3, 1}, {7, 5}, {1, 7}, {5, 3}};
    const __m128 sign = _mm_castsi128_ps(_mm_set1_epi32(0x7fffffff)), one = _mm_set1_ps(1);
    int x, y, i, p;
    for (y = 0; y < high + 2 * EDGE; y++) {     /* the edge goes on outside */
        int from = y < EDGE ? EDGE : y >= high + EDGE ? high + EDGE - 1 : y;
        if (from != y) {
            memcpy(plane[y], plane[from], sizeof plane[0]);
        }
        for (x = 0; x < EDGE; x++) {
            plane[y][x] = plane[from][EDGE];
            plane[y][wide + EDGE + x] = plane[from][wide + EDGE - 1];
        }
    }
    memset(sum, 0, sizeof sum);
    memset(much, 0, sizeof much);
    for (p = 0; p < 16; p++) {
        for (y = places[p][1]; y + 8 <= high + 2 * EDGE; y += 8) {
            for (x = places[p][0]; x + 8 <= wide + 2 * EDGE; x += 8) {
                Square b;
                __m128 count = _mm_setzero_ps(), weight;
                float all[4] __attribute__((aligned(16)));
                for (i = 0; i < 8; i++) {
                    b[i][0] = _mm_loadu_ps(&plane[y + i][x]);
                    b[i][1] = _mm_loadu_ps(&plane[y + i][x + 4]);
                }
                apart(b);
                turn(b);
                apart(b);
                for (i = 0; i < 8; i++) {
                    __m128 a = _mm_cmpge_ps(_mm_and_ps(b[i][0], sign), _mm_load_ps(&least[i][0])), c = _mm_cmpge_ps(_mm_and_ps(b[i][1], sign), _mm_load_ps(&least[i][4]));
                    b[i][0] = _mm_and_ps(b[i][0], a);
                    b[i][1] = _mm_and_ps(b[i][1], c);
                    count = _mm_add_ps(count, _mm_add_ps(_mm_and_ps(a, one), _mm_and_ps(c, one)));
                }
                together(b);
                turn(b);
                together(b);
                _mm_store_ps(all, count);
                weight = _mm_set1_ps(1 / (all[0] + all[1] + all[2] + all[3]));      /* the fewer waves say it, the likelier it is */
                for (i = 0; i < 8; i++) {
                    float *s = &sum[y + i][x], *m = &much[y + i][x];
                    _mm_storeu_ps(s, _mm_add_ps(_mm_loadu_ps(s), _mm_mul_ps(b[i][0], weight)));
                    _mm_storeu_ps(s + 4, _mm_add_ps(_mm_loadu_ps(s + 4), _mm_mul_ps(b[i][1], weight)));
                    _mm_storeu_ps(m, _mm_add_ps(_mm_loadu_ps(m), weight));
                    _mm_storeu_ps(m + 4, _mm_add_ps(_mm_loadu_ps(m + 4), weight));
                }
            }
        }
    }
    for (y = EDGE; y < high + EDGE; y++) {
        for (x = EDGE; x < wide + EDGE; x++) {
            plane[y][x] = sum[y][x] / much[y][x];
        }
    }
}

/* ---- the picture ---- */

static float light[ROOM_HIGH][ROOM] __attribute__((aligned(16))), blue[ROOM_HIGH][ROOM] __attribute__((aligned(16))), red[ROOM_HIGH][ROOM] __attribute__((aligned(16)));
static float coarse[HIGH / 2 + 2][MOST_WIDE / 2 + 2];       /* the brightness of four dots */

static unsigned char limit(float v) { return v <= 0 ? 0 : v >= 255 ? 255 : (unsigned char)(v + 0.5f); }

/* d: the film's own lines, "wide" dots each. packed: how coarse, in the PlayStation's steps */
void film_look_smooth(unsigned char *d, int wide, float packed) {
    static float least[8][8] __attribute__((aligned(16)));
    int x, y, i;
    if (!waves[0][0]) {
        waves_make();
    }
    for (y = 0; y < 8; y++) {                   /* the packing's steps grow with the wave: 2 to 10 for the finest packing */
        for (x = 0; x < 8; x++) {
            float step = (16 + 3.4f * (x + y)) * packed / 8;
            least[y][x] = x + y ? step * 0.75f : 0;
        }
    }
    for (y = 0; y < HIGH; y++) {
        const unsigned char *c = d + y * wide * 4;
        for (x = 0; x < wide; x++, c += 4) {
            light[y + EDGE][x + EDGE] = 0.299f * c[0] + 0.587f * c[1] + 0.114f * c[2];
        }
    }
    for (y = 0; y < HIGH / 2; y++) {
        const unsigned char *c = d + 2 * y * wide * 4;
        for (x = 0; x < wide / 2; x++, c += 8) {
            float r = 0, g = 0, b = 0, l;
            for (i = 0; i < 4; i++) {
                const unsigned char *e = c + (i & 1) * 4 + (i >> 1) * wide * 4;
                r += e[0], g += e[1], b += e[2];
            }
            l = 0.299f * r + 0.587f * g + 0.114f * b;
            blue[y + EDGE][x + EDGE] = (b - l) / 4;
            red[y + EDGE][x + EDGE] = (r - l) / 4;
        }
    }
    smooth(light, wide, HIGH, least);
    smooth(blue, wide / 2, HIGH / 2, least);
    smooth(red, wide / 2, HIGH / 2, least);
    for (y = 0; y < HIGH / 2 + 2; y++) {
        int v = y < 1 ? 0 : y > HIGH / 2 ? HIGH / 2 - 1 : y - 1;
        for (x = 0; x < wide / 2 + 2; x++) {
            int u = x < 1 ? 0 : x > wide / 2 ? wide / 2 - 1 : x - 1;
            const float *a = &light[2 * v + EDGE][2 * u + EDGE], *b = a + ROOM;
            coarse[y][x] = (a[0] + a[1] + b[0] + b[1]) / 4;
        }
    }
    for (y = 0; y < HIGH; y++) {
        unsigned char *c = d + y * wide * 4;
        for (x = 0; x < wide; x++, c += 4) {
            int u = (x + 1) / 2 - 1, v = (y + 1) / 2 - 1;       /* the four colors around the dot: at a quarter and three quarters */
            float l = light[y + EDGE][x + EDGE], all = 0, b = 0, r = 0;
            for (i = 0; i < 4; i++) {
                int p = u + (i & 1), q = v + (i >> 1);
                float w = ((x & 1) == (i & 1) ? 1 : 3) * ((y & 1) == i >> 1 ? 1 : 3) / (fabsf(coarse[q + 1][p + 1] - l) + 6);
                p = p < 0 ? 0 : p >= wide / 2 ? wide / 2 - 1 : p;
                q = q < 0 ? 0 : q >= HIGH / 2 ? HIGH / 2 - 1 : q;
                b += blue[q + EDGE][p + EDGE] * w;
                r += red[q + EDGE][p + EDGE] * w;
                all += w;
            }
            b /= all;
            r /= all;
            c[0] = limit(l + r);
            c[1] = limit(l - (0.299f * r + 0.114f * b) / 0.587f);
            c[2] = limit(l + b);
        }
    }
}

/* The picture as it is shown, RGBA, changes for the better. */
void film_look(unsigned char *picture, int wide, int high) {
    static unsigned char was[MOST_WIDE * (HIGH + 2 * EDGE) * 4], is[sizeof was];
    static int was_how = -1;
    int size = wide * high * 4, how = settings.film_filter | settings.film_contrast << 1 | film.black << 2 | wide << 10, i;
    if (!(how & 3) || (wide != 320 && wide != 352) || high != HIGH + 2 * EDGE) {
        return;
    }
    if (how != was_how || memcmp(was, picture, size)) {         /* the window shows it more than once */
        was_how = how;
        memcpy(was, picture, size);
        if (settings.film_filter) {
            film_look_smooth(picture + EDGE * wide * 4, wide, film.saturn ? 3 : mdec_packed);
        }
        if (settings.film_contrast && film.black + 255 - film.white) {
            unsigned char other[256];
            for (i = 0; i < 256; i++) {
                other[i] = limit((i - film.black) * 255.0f / (film.white - film.black));
            }
            for (i = 0; i < size; i += 4) {
                picture[i] = other[picture[i]];
                picture[i + 1] = other[picture[i + 1]];
                picture[i + 2] = other[picture[i + 2]];
            }
        }
        memcpy(is, picture, size);
    }
    memcpy(picture, is, size);
}
