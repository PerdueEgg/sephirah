#ifndef IMAGE_H
#define IMAGE_H
#include <stdio.h>
typedef struct { FILE *file; int step, skip; } Image;
int image_open(Image *m, const char *path);
void image_close(Image *m);
void image_read(const Image *m, unsigned sector, unsigned size, unsigned char *to);
int image_find(const Image *m, const char *name, unsigned *sector, unsigned *size);     /* "MSG\\MSG0.MSB": 0 = there is none */
#endif
