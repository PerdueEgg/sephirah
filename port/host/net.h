#ifndef NET_H
#define NET_H
#include <stddef.h>
typedef struct { unsigned char *data; size_t size, room, most; volatile int stop; } NetFile;     /* most: nothing larger; stop: from another thread */
int net_get(const char *url, NetFile *f);       /* 1 = it is there; data is to be freed either way */
#endif
