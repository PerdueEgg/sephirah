#ifndef SATURN_H
#define SATURN_H
/* What the Saturn version has in its tables, from the player's own disc. Plain C types: both sides use it. */
int saturn_open(const char *path);              /* 1 = it is that; -1 = it is, but another version; 0 = something else */
int saturn_there(void);
int saturn_patched(void);                       /* 1 = the disc with the English patch (1.0.1) */
int saturn_file(const char *name, unsigned *sector, unsigned *size);    /* any file of the disc */
void saturn_read(unsigned sector, unsigned at, unsigned size, unsigned char *to);
unsigned saturn_16(unsigned at), saturn_32(unsigned at);        /* from BRQ.BIN, by the Saturn's address */

/* A floor file's own numbers. Each list of pairs is a number and its chance in 16. */
typedef struct {
    char name[12];
    int number;
    unsigned short plans[24], enemies[24], items[24], times[40], shares[24], kinds[24];
    int has_plans, has_enemies, has_items, has_times;
} SaturnFloor;
const SaturnFloor *saturn_floor_of(const char *name, int number);       /* the file's floor of that number, from 0 */
const SaturnFloor *saturn_floor(const char *name);              /* "BF09", as here; 0 = it has none of that name */
unsigned saturn_word(const char *name, unsigned at), saturn_half(const char *name, unsigned at);       /* from a floor file */
#endif
