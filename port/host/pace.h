#ifndef PACE_H
#define PACE_H
struct SDL_Renderer;
void pace_refresh(double rate);
void pace_shown(void);
void pace_game(int begins);
void pace_not(unsigned long long time);
enum { PACE_WINDOW, PACE_DRAWING, PACE_SCREEN, PACE_PARTS };
void pace_part(int part, unsigned long long since);         /* so long has this taken: what Windows wants, drawing, the wait for the screen */
void pace_held_up(double time, int alone);      /* the game's sound came late: into the log, with what took so long. In thousandths of a second; alone: played without the game */
void pace_goes_on(void);
void pace_begin(void);
void pace_blank(void);
unsigned pace_state(void);                      /* 0 = there is nothing to be seen; another number = it has changed */
void pace_draw(struct SDL_Renderer *to, const float at[4]);
#endif
