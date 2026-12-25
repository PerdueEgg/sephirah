#ifndef RENDER_H
#define RENDER_H
/* The new picture: the console's drawing commands, drawn by the PC's graphics chip in a high resolution (render.c). Plain C types. */
int render_on(void);                            /* the player sees this picture, not the console's */

/* from port/gpu/gp0.c, before the console's own picture is changed */
void render_polygon(const unsigned *words);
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
/* the picture into the window, whichever is wanted: dots = the console's own one, or 0; over = the menu, or 0 */
void render_show(const unsigned char *dots, int w, int h, struct SDL_Surface *over);
struct SDL_Surface *render_read(void);         /* what is in the window, for tests */
#endif
