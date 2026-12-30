#ifndef EXACT_H
#define EXACT_H
/* What the console rounds away. The geometry processor gives whole dots and the primitives hold bytes; here is what they were before, found again by the
 * address of the word in the primitive (port/render/exact.c). Plain C types: both sides use it. */
typedef struct {
    unsigned word, stamp;                       /* what the console's own word was, and in which picture */
    union {
        struct { float x, y, z; } point;        /* on the screen, times how far away; and how far away: so it can lie behind the camera too */
        struct { float x, y, z; short at[3]; unsigned short job; int level; } corner;       /* the same, with its place in the model and the way there; of two faces in one plane the higher level is seen */
        struct { unsigned raw; short light[3], dark; } color;          /* before the light: the corner's own color, the light, 0x1000 = nothing is left of it */
        struct { float u, v; unsigned char least_u, least_v, most_u, most_v; } dot;      /* in the picture; and where this picture begins and ends */
    } is;
} Exact;

/* 1 = the world's faces are not thrown away for what the geometry processor cannot hold: corners behind the camera, or more than 64 units away */
extern int exact_open;

/* The way from a model to the camera. What is drawn between two pictures of the game is worked out from these (port/render/between.c). */
typedef struct {
    float m[3][3], t[3], h, x, y;               /* as the geometry processor had it */
    const void *model;
    int kind;                                   /* below */
} Way;
enum { WAY_STILL, WAY_THING, WAY_FACING, WAY_HAND };    /* part of the floor; moves on its own; always faces the camera; stays before it */
typedef struct {
    float m[3][3], t[3];                        /* from the world to the camera */
    int is;
    float up, turned, looked;                   /* how far it looks up; all that the mouse has turned it so far. In degrees. */
    float fine[3][3], at[3];                    /* the same without the console's rounding, and where it is in the world */
    float behind;                               /* how far it stands behind what it goes around */
} Eye;
EITHER_SIDE void exact_scene(const Eye *eye);               /* a new picture of the world */
EITHER_SIDE void exact_job(const void *model, int kind);
#define EXACT_SOLID 0x4000                     /* so is this one, but not from far away: without holes it hardly shows there */
#define EXACT_BOTH 0x8000                      /* a flag of the game's faces that it does not use: this one is seen from behind as well (port/sdk/around.c) */
#define PART_BEHIND -2                          /* below: it lies behind everything else in its plane */
EITHER_SIDE void exact_part(int part, const unsigned *flags);  /* what is drawn now is this part of a square of the floor, -1 = something else; where the game keeps the flags of its face */
const Way *exact_ways(int *count, Eye *eye);    /* of the last one */

/* the game's side (port/override/sdk/gte.h, port/sdk/render.c) */
EITHER_SIDE void exact_project(int three);
EITHER_SIDE void exact_light(void);
EITHER_SIDE void exact_nclip(void);
EITHER_SIDE void exact_store(unsigned reg, void *at);
EITHER_SIDE Exact *exact_new(const void *at, unsigned word);

/* the renderer's */
#define LEVEL_THINGS 128                        /* from here on: what is not part of the floor */
#define LEVEL_LYING 768                         /* a thing that lies flat on the floor (blood, footprints): every model is rounded for itself, so it is up to 1.5 of 1,024 too low, or a little tilted */
EITHER_SIDE void exact_lying(int is);
EITHER_SIDE const Exact *exact_find(const void *at, unsigned mask);        /* 0 = nothing is known */
EITHER_SIDE void exact_next_picture(void);
#endif
