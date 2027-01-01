#ifndef UNPACK_H
#define UNPACK_H
#include <stddef.h>
enum { UNPACK_MOST = 1 << 28 };
void sha256(const unsigned char *d, size_t size, char to[65]);      /* as text */
typedef int (*UnpackFile)(void *own, const char *name, const unsigned char *data, size_t size);      /* 0 = stop */
int unpack(const unsigned char *d, size_t size, UnpackFile each, void *own);       /* a .zip or a .tar.gz; 1 = every file was there and each() took it */
#endif
