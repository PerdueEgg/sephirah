#ifndef CONTROLS_HOST_H
#define CONTROLS_HOST_H
/* controls.c, for the window (video.c) */
#include <SDL3/SDL.h>
void controls_event(const SDL_Event *e);
void controls_tick(SDL_Window *window, int menu);
void controls_let_go(void);                     /* the settings were closed: what is held counts only when it is pressed again */
int controls_captured(void);                    /* the mouse belongs to the game */
SDL_Gamepad *controls_gamepad(void);
int controls_button(int button);                /* one of the controller's (SDL's number) is down */
unsigned controls_menu_stick(void);              /* for the program's own menus: the left stick as the d-pad, a bit as in SDL_GamepadButton */
int controls_scroll(void);                      /* once a picture: the right stick as the mouse wheel: 1 = a notch down, -1 = up */
unsigned controls_ticks(void);                  /* pictures since the beginning, with those of the settings */
unsigned controls_test(void);                   /* buttons from the file of --keys */
#endif
