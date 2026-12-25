#ifndef EXACT_H
#define EXACT_H
/* What the console rounds away. The geometry processor gives whole dots and the primitives hold bytes; here is what they were before, found again by the
 * address of the word in the primitive (port/render/exact.c). Plain C types: both sides use it. */
typedef struct {
    unsigned word, stamp;                       /* what the console's own word was, and in which picture */
    union {
        struct { float x, y, z; } point;        /* on the screen, and how far away */
        struct { unsigned raw; short light[3], dark; } color;          /* before the light: the corner's own color, the light, 0x1000 = nothing is left of it */
        struct { float u, v; unsigned char least_u, least_v, most_u, most_v; } dot;      /* in the picture; and where this picture begins and ends */
    } is;
} Exact;

/* the game's side (port/override/sdk/gte.h, port/sdk/render.c) */
void exact_project(int three);
void exact_light(void);
void exact_store(unsigned reg, void *at);
Exact *exact_new(const void *at, unsigned word);

/* the renderer's */
const Exact *exact_find(const void *at, unsigned mask);        /* 0 = nothing is known */
void exact_next_picture(void);
#endif
