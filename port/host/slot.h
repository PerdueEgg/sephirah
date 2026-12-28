#ifndef SLOT_H
#define SLOT_H
/* The thing that can be thrown, in the lower right corner (port/host/slot.c). Plain C types: the game's side says what it is. */
struct SDL_Renderer;
EITHER_SIDE void slot_show(const char *say, int dim);        /* every picture of the game; without it, it goes. say: 0 = nothing; dim: it cannot be thrown */
EITHER_SIDE unsigned slot_state(void);                      /* the same number = it looks the same; 0 = there is none */
void slot_draw(struct SDL_Renderer *to, const float at[4]);     /* at: left, top, width, height of the picture in the window */
#endif
