#ifndef CONTROLS_H
#define CONTROLS_H
/* Keyboard, mouse and controller (controls.c). Plain C types: both sides use it. */

/* What the game is doing, by which some keys mean something else. */
enum { DOING_OTHER, DOING_PLAY, DOING_MENU };                   /* menu = the bag, the map, a question: the world is there, but the player does not walk */
void controls_auto(unsigned button);              /* presses this one again and again; 0 = no more */
int controls_stage(void);                       /* the player is on a floor */
void controls_doing(int what, unsigned yes, unsigned back);     /* from the game's side, every frame of it; the game's own buttons for "yes" and "back" */
void controls_left(void);                       /* another program is loaded: no floor is there any more */

typedef struct {
    float ahead, side;                          /* -1 to 1: to the front, to the right */
    float turn, look;                           /* degrees since the last time, by keys and the right stick: to the right, up */
    float mouse_turn, mouse_look;               /* the same by the mouse */
    int level;                                  /* the player wants to look straight ahead */
} Moves;
void controls_moves(Moves *m);

/* Where the mouse has been moved to since the game looked at it last: the picture turns at once. */
void controls_mouse(float *turn, float *look);

unsigned controls_pad(int *plain, unsigned char sticks[4]);     /* the controller as the console hears it: a bit is 0 when held */
#endif
