#ifndef CONTROLS_H
#define CONTROLS_H
/* Keyboard, mouse and controller (controls.c). Plain C types: both sides use it. */

/* What the game is doing, by which some keys mean something else. */
enum { DOING_OTHER, DOING_PLAY, DOING_MENU };                   /* menu = the bag, the map, a question: the world is there, but the player does not walk */
EITHER_SIDE void controls_auto(unsigned button);              /* presses this one again and again; 0 = no more */
EITHER_SIDE int controls_stage(void);                       /* the player is on a floor */
EITHER_SIDE void controls_doing(int what, const unsigned short buttons[5]);  /* from the game's side, every frame of it; what the game's own buttons are: strike and yes, the bag, back, the map, sorting */
EITHER_SIDE void controls_still(void);                      /* the world stands still in this picture: the mouse does not turn it */
void controls_left(void);                       /* another program is loaded: no floor is there any more */

typedef struct {
    float ahead, side;                          /* -1 to 1: to the front, to the right */
    float turn, look;                           /* degrees since the last time, by keys and the right stick: to the right, up */
    float mouse_turn, mouse_look;               /* the same by the mouse */
    int level;                                  /* the player wants to look straight ahead */
} Moves;
EITHER_SIDE void controls_moves(Moves *m);
EITHER_SIDE int controls_items(void);                       /* how many things on the player has chosen since the last time; back = less than 0 */
EITHER_SIDE int controls_throw(int can);                    /* 1 = the player wants to throw. can: whether it is possible now; if not, the wish is kept for a moment */

/* Where the mouse has been moved to since the game looked at it last: the picture turns at once. */
void controls_mouse(float *turn, float *look);

/* The mouse in the game's own menus (port/sdk/pointer.c). x, y: where it is, in dots of the menus. 0 = there is no pointer to be seen; 1 = there is; 3 = it has been moved since the last
 * time. Whoever asks says with controls_over whether something to choose lies under it: a click is "yes" then (which button that is: yes), and nothing otherwise. */
EITHER_SIDE int controls_pointer(int *x, int *y, unsigned yes);
EITHER_SIDE void controls_over(int is);
EITHER_SIDE int controls_wheel(void);                       /* notches since the last time, up = -1. While somebody asks every picture, the wheel is not up and down */
EITHER_SIDE void controls_rumble(int big, int small);        /* every picture: how strongly the console's two motors run, 0 to 255 and 0 or 1 */
EITHER_SIDE void menu_open_keys(void);                      /* port/host/menu.c */
EITHER_SIDE int controls_mouse_held(void);                  /* the left button is down: for something that is drawn along */
EITHER_SIDE void controls_click_starts(int is);              /* the title picture: a click is Start */
EITHER_SIDE int controls_clicked(void);                     /* a click that means something else than "yes": 1 = there was one, and it is used up */

/* from the picture's side: where it is in the window, and how many of the console's dots it has; across: how much wider the world is than those (port/render/render.c) */
void controls_where(float at[4]);                /* left, top, width, height */
void controls_picture(float x, float y, float wide, float high, float dots_wide, float dots_high, float across);

EITHER_SIDE unsigned controls_pad(int *plain, unsigned char sticks[4]);     /* the controller as the console hears it: a bit is 0 when held */
#endif
