#ifndef BETWEEN_H
#define BETWEEN_H
#include "exact.h"
/* What the camera sees between two pictures of the game (between.c). */
typedef struct { Way *ways; int count, room; Eye eye; int sky[2]; double at; } Moment;        /* at: when, in the console's pictures of 1/60 s */
void moment_take(Moment *m, double at);         /* the picture that the game has just drawn */
/* What the mouse has done since: is there anything? All that it has turned so far; the steepest that one can look. In degrees. */
typedef struct { int is; float turned, looked, most; } Lead;

/* The ways at a point between two: part 0 = as in the first, 1 = as in the second. out has room for now->count. sky = how far the sky and its figure are moved,
 * if they are flat; seen = the camera then. */
void moment_between(const Moment *was, const Moment *now, float part, const Lead *lead, Way *out, float sky[2], Eye *seen);
EITHER_SIDE float upright(float up);
void moment_pair(const Moment *was, const Moment *now);        /* which things are the same; before the first moment_between */
#endif
