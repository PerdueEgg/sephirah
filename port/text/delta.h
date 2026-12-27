#ifndef DELTA_H
#define DELTA_H
#include <stdio.h>
/* A file that exists only as another file and a patch for it (VCDIFF, as xdelta3 writes it): read as if the patch had been applied. */
typedef struct Delta Delta;
int delta_is(FILE *patch);                          /* is it such a patch? */
Delta *delta_open(FILE *patch, FILE *base);         /* takes both files over; 0 = it cannot be read (they are closed) */
void delta_close(Delta *d);
unsigned delta_read(Delta *d, long long at, unsigned char *to, unsigned size);     /* how much there was */
#endif
