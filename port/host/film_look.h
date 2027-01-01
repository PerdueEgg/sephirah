#ifndef FILM_LOOK_H
#define FILM_LOOK_H
/* film_look.c: better pictures for the films. Safe for the game's side too. */
float film_look_shape(void);                    /* width to height of its whole 240 lines */
EITHER_SIDE void film_look_begin(const char *name, int saturn);         /* "OP01" */
void film_look(unsigned char *picture, int wide, int high);
void film_look_smooth(unsigned char *lines, int wide, float packed);
extern int mdec_packed;                         /* port/mdec/mdec.c: how coarse the picture is packed that was unpacked last (1 to 63) */
enum { FILM_SATURN = 1, FILM_PS1 };
enum { FILM_BARS = 8 };                         /* so many of the films' 240 lines are black above and below */
#endif
