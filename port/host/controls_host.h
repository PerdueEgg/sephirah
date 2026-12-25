#ifndef CONTROLS_HOST_H
#define CONTROLS_HOST_H
/* controls.c, for the window (video.c) */
#include <SDL3/SDL.h>
void controls_event(const SDL_Event *e);
void controls_tick(SDL_Window *window, int menu);
void controls_let_go(void);                     /* the settings were closed: what is held counts only when it is pressed again */
int controls_captured(void);                    /* the mouse belongs to the game */
SDL_Gamepad *controls_gamepad(void);
unsigned controls_ticks(void);                  /* pictures since the beginning, with those of the settings */
unsigned controls_test(void);                   /* buttons from the file of --keys */
#endif
