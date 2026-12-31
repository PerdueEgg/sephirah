#ifndef PIXEL_H
#define PIXEL_H
/* The settings menu's picture (port/host/pixel.c). Places are in its own dots, colors are 0xRRGGBBAA. */
struct SDL_Renderer;
enum { WIDE = 480, HIGH = 270 };
#define PIXEL_WHITE 0xffffffffu
#define PIXEL_RED 0xff2910ffu                   /* what is chosen, as in the game's menus */
#define PIXEL_GREY 0xa09c94ffu
void pixel_clear(void);
void pixel_box(int x, int y, int w, int h, unsigned color);
void pixel_frame(int x, int y, int w, int h);
EITHER_SIDE int pixel_wide(const char *say);
void pixel_text(int x, int y, const char *say, unsigned color);        /* y: three dots above the capitals, which are ten high */
enum { LAYER_SLOT, LAYER_PACE, LAYER_MENU };    /* one over the other */
void pixel_show(struct SDL_Renderer *to, int layer, int x, int y, int w, int h);  /* in the window */
void pixel_forget(void);                        /* what draws it is about to go */
#endif
