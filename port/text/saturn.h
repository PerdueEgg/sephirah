#ifndef SATURN_H
#define SATURN_H
/* What the Saturn version has in its tables, from the player's own disc. Plain C types: both sides use it. */
int saturn_open(const char *path);              /* 1 = it is that; -1 = it is, but another version; 0 = something else */
EITHER_SIDE int saturn_there(void);
EITHER_SIDE int saturn_patched(void);                       /* 1 = the disc has the English patch in it (1.0.0 or 1.0.1) */
int saturn_is_japanese(const char *path);       /* without opening it for good */
int saturn_fan_open(const char *path);          /* that patch (.xdelta) for the disc that is open, or another image with it; the same answers */
EITHER_SIDE int saturn_fan_there(void), saturn_fan_apart(void);     /* its texts and films can be read; from something else than the disc itself */
int saturn_fan_file(const char *name, unsigned *sector, unsigned *size);
void saturn_fan_read(unsigned sector, unsigned at, unsigned size, unsigned char *to);
EITHER_SIDE int saturn_file(const char *name, unsigned *sector, unsigned *size);    /* any file of the disc */
EITHER_SIDE void saturn_read(unsigned sector, unsigned at, unsigned size, unsigned char *to);
EITHER_SIDE unsigned saturn_16(unsigned at), saturn_32(unsigned at);        /* from BRQ.BIN, by the Saturn's address */

/* A floor file's own numbers. Each list of pairs is a number and its chance in 16. */
typedef struct {
    char name[12];
    int number;
    unsigned short plans[24], enemies[24], items[24], times[40], shares[24], kinds[24];
    int has_plans, has_enemies, has_items, has_times;
} SaturnFloor;
EITHER_SIDE const SaturnFloor *saturn_floor_of(const char *name, int number);       /* the file's floor of that number, from 0 */
EITHER_SIDE const SaturnFloor *saturn_floor(const char *name);              /* "BF09", as here; 0 = it has none of that name */
EITHER_SIDE unsigned saturn_word(const char *name, unsigned at), saturn_half(const char *name, unsigned at);       /* from a floor file */
#endif
