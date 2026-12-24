#ifndef HOST_H
#define HOST_H
/* What the program under the game offers. Safe for the game's side too: only plain C types. */
typedef struct { unsigned at; void *function; const char *name; } PortFunction;
extern const PortFunction port_functions_main[], port_functions_game[], port_functions_bright[], port_functions_movie[];

/* memory.c */
int memory_start(void);                         /* the console's memory at the console's addresses */
#define RAM_START 0x80000000u
#define RAM_SIZE 0x200000u

/* patch.c */
void patch_program(const PortFunction *list);   /* our functions over the originals of a program that was just loaded */
int patch_missing(void);                        /* how many functions were called that do not exist yet */

/* disc.c */
int disc_open(const char *path, char *why, int size);
int disc_find(const char *name, unsigned *sector, unsigned *size);      /* "\\ETC\\FONT.BIN;1" */
void disc_read(unsigned sector, unsigned count, void *to);              /* 2,048 bytes each */
void disc_loaded(unsigned sector, void *to);                            /* a file was read to here: a program? */

/* video.c: the window, the picture, the pad and the time */
int video_start(void);
void video_blank(void);                         /* one more picture of the console's TV: 59.83 a second */
unsigned video_blanks(void);
unsigned video_pad(int *plain, unsigned char sticks[4]);        /* the pad's buttons, a bit is 0 when held */

typedef struct {
    const char *disc, *shots, *keys;
    int program, frames, fast;                  /* fast: do not wait */
} Options;
extern Options options;
void host_log(const char *format, ...);
void host_end(const char *why);                 /* the program ends, with a message if there is one */
#endif
