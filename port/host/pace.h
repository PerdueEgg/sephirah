#ifndef PACE_H
#define PACE_H
struct SDL_Renderer;
void pace_refresh(double rate);
void pace_shown(void);
void pace_game(int begins);
void pace_not(unsigned long long time);
void pace_begin(void);
void pace_blank(void);
unsigned pace_state(void);                      /* 0 = there is nothing to be seen; another number = it has changed */
void pace_draw(struct SDL_Renderer *to, const float at[4]);
#endif
