#ifndef IMAGE_H
#define IMAGE_H
#include <stdio.h>
struct Delta;
typedef struct { FILE *file; struct Delta *delta; int step, skip; } Image;     /* delta: it is a patch (port/text/delta.c), read as the patched disc; file is then only a sign that it is open */
int image_open(Image *m, const char *path);
int image_open_on(Image *m, const char *path, const char *base);       /* a patch for another disc than that of image_base */
void image_close(Image *m);
void image_read(const Image *m, unsigned sector, unsigned size, unsigned char *to);
void image_base(const char *path);            /* the Japanese disc that a patch is for */
int image_raw(const Image *m, unsigned sector, unsigned char to[2336]);          /* a whole sector of a raw image, without its first 16 bytes; 0 = there is none */
int image_find(const Image *m, const char *name, unsigned *sector, unsigned *size);     /* "MSG\\MSG0.MSB": 0 = there is none */
#endif
