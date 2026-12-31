#ifndef RENDER_H
#define RENDER_H
#include "../host/host.h"
/* The new picture: the console's drawing commands, drawn by the PC's graphics chip in a high resolution (render.c). Plain C types. */
EITHER_SIDE int render_on(void);                            /* the player sees this picture, not the console's */

/* the shape of the picture (port/sdk/render.c) */
EITHER_SIDE int render_squeeze(void);                       /* 0x1000 = the console's 384 dots are all; less = they hold more of the world */
EITHER_SIDE float render_view_by(void);                     /* how much larger the world is drawn than the game does: less than 1 = a wider view */
EITHER_SIDE float render_reach(void);                       /* how far it is drawn, 16 = a unit */
EITHER_SIDE float render_darkness(float z);                 /* 1 = nothing is left of the light at this distance */
EITHER_SIDE float render_fog_bend(void);                    /* how the fog is drawn out (port/sdk/render.c) */
EITHER_SIDE int render_sky(int which);
/* the town's sky and the tower in it, as they stand around the world. tiles, figure: the game's primitives, 64 x 8 and 10 x 16 pictures of 8 x 8 dots;
 * figure 0 = it is not to be seen; figure_at: in which direction it is, in degrees */
typedef struct { int there; NARROW_POINTER(const unsigned *) tiles; NARROW_POINTER(const unsigned *) figure; float figure_at; } Sky;
_Static_assert(sizeof(Sky) == 16, "both sides of the 64-bit program use it (docs/ARCHITECTURE.md)");
EITHER_SIDE const Sky *render_sky_there(void);
EITHER_SIDE void walk_mouse(float *turned, float *looked);  /* port/sdk/walk.c */
EITHER_SIDE float walk_steepest(void);
EITHER_SIDE void render_wide(int on);                       /* what is drawn and shown from now on is the world, not a picture as it is */
/* Where something flat belongs. SHADE = in the middle, but what is at the edge goes on to the edge; FAR = part of the world, by its angle; NOT = it is not
 * to be seen. */
enum { GROUP_MIDDLE, GROUP_LEFT, GROUP_SHADE, GROUP_SKY, GROUP_FAR, GROUP_NOT };
EITHER_SIDE int render_group(const void *words, int *x, int *y);
void render_shown(void);                        /* the game has said what part of the memory is to be seen */

/* from port/gpu/gp0.c, before the console's own picture is changed */
int render_polygon(const unsigned *words);        /* 1 = it is a face of the world, and the console's picture is not needed */
void render_rectangle(const unsigned *words, int w, int h);
void render_line(const int from[5], const int to[5], int see_through);        /* x, y, r, g, b */
void render_fill(int x, int y, int w, int h, unsigned color);
void render_before_load(void);
void render_loaded(int x, int y, int w, int h);        /* after it */

/* from port/host/video.c */
struct SDL_Window;
struct SDL_Surface;
int render_start(struct SDL_Window *window);   /* 0 = the PC cannot do it */
void render_settings(void);
/* the picture into the window, whichever is wanted: dots = the console's own one, or 0; over = what is written over a film, or 0; over_new = it is another one than the last time; now = the time, in the console's pictures */
void render_show(const unsigned char *dots, int w, int h, struct SDL_Surface *over, int over_new, double now, int film);     /* film: 0, FILM_SATURN, FILM_PS1 (port/host/film_look.h) */
/* The menu and the small displays (port/host/pixel.c), for the next render_show: which one, its dots (red, green, blue, how much of it, as bytes), and where in the window. dark: all below them is darker. */
enum { LAYER_WIDE = 480, LAYER_HIGH = 270, LAYERS = 3 };
void render_layer(int n, const unsigned *dots, int x, int y, int w, int h);
void render_layer_dark(void);
struct SDL_Surface *render_read(void);         /* what is in the window, for tests */
#endif
