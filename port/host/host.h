#ifndef HOST_H
#define HOST_H
/* What the program under the game offers. Safe for the game's side too: only plain C types. */
typedef struct { unsigned at; void *function; const char *name; } PortFunction;
typedef struct { const char *file; const PortFunction *functions; } PortProgram;
extern const PortFunction port_functions_main[];
typedef struct { const char *file; unsigned at; const PortFunction *functions; } PortGuest;
extern const PortGuest port_guests[];           /* floor files whose creatures can be on other floors (guests.c) */
extern const PortProgram port_programs[];        /* the others, by the file that they come from */

/* memory.c */
int memory_start(void);                         /* the console's memory at the console's addresses */
#define RAM_START 0x80000000u
#define RAM_SIZE 0x200000u
#define MORE_START 0x80800000u                  /* memory of our own that the lists for the graphics chip can point to */
#define MORE_SIZE 0x800000u                     /* from 0x80c00000 on: guests (tools/build.py), then pictures of creatures (port/sdk/creatures.c) */

/* patch.c */
void patch_guest(const PortFunction *list);
void patch_program(const PortFunction *list);   /* our functions over the originals of a program that was just loaded */
void *patch_at(const char *name);
void limits_note(int kind), limits_report(void);     /* port/sdk/limits.c */
int patch_missing(void);                        /* how many functions were called that do not exist yet */

/* disc.c */
int disc_open(const char *path, char *why, int size);
int disc_is_patched(void);                      /* it is the one with the English patch */
int disc_find(const char *name, unsigned *sector, unsigned *size);      /* "\\ETC\\FONT.BIN;1" */
void disc_read(unsigned sector, unsigned count, void *to);              /* 2,048 bytes each */
void disc_read_raw(unsigned sector, unsigned char to[2336]);             /* with the 8 bytes that say what kind of sector it is */
void disc_loaded(unsigned sector, void *to);                            /* a file was read to here: a program? */

/* video.c: the window, the picture, the pad and the time */
int video_start(void);
void video_setup(int new);
int video_window_wide(void);                    /* how wide the window is to be, for its height and the picture's shape */
void video_apply(void);                         /* the settings have changed */
void video_blank(void);                         /* one more picture of the console's TV: 59.83 a second */
unsigned video_blanks(void);
void video_breathe(void);                       /* in the middle of the game's work: shows a picture in between if one is due */

/* audio.c */
void audio_cd(const short *sound, int count, int rate, int channels);        /* sound that has come from the disc */
void audio_cd_stop(void);
void saturn_film_behind(void);                  /* for our own subtitles: the film of the patched disc runs beside it */
int saturn_film_open(const char *name, int english);    /* "OP01": port/host/saturn_film.c; english: with the fans' subtitles */
int saturn_film_go(double seconds);
void saturn_film_close(void);
int saturn_film_sound(const char *name);        /* only its sound, for the PlayStation's film of that name; 0 = not there, or not the same */
int saturn_film_sounds(void);
void saturn_film_hear(double seconds);          /* so much more of it */
const unsigned char *saturn_film_picture(int *w, int *h);       /* 0 = none is running */
void audio_blank(void);                         /* the sound of one picture's time */

void audio_pause(int on);
int audio_drops(void);                          /* how often the speakers had to wait */

/* menu.c: the settings, over the game's picture */
struct SDL_Renderer;
union SDL_Event;
int menu_open(void);
void menu_toggle(void);
int menu_in_setup(void);
void menu_open_keys(void);                      /* opens it with the keybinds */
void menu_setup(int new);                         /* opens it as the setup of the first start */
int menu_event(const union SDL_Event *e);       /* 1 = the menu has used it */
void menu_buttons(unsigned held);               /* what the controller holds, for moving in the menu */
void menu_forget(void);                         /* what draws it is about to go */
void menu_draw(struct SDL_Renderer *to);

/* card.c */
unsigned char *card_open(void);                 /* 128 KB, or 0 */
void card_empty(void);
void card_seal(int frame);
int card_store(void);
enum { SAVE_SLOTS = 99 };                            /* games of their own (slots.c); 0 is the one on the card */
unsigned char *slot_block(int slot, int which);
int slot_store(int slot);
void slot_stamp(unsigned char *block);

typedef struct {
    const char *disc, *shots, *keys, *mouse, *press, *sound, *items, *say, *film, *other[5];
    int tour, setup, pad;
    unsigned items_from;
    int frames, fast;                  /* fast: do not wait */
    unsigned watch;
    const char *warp;                           /* test: "900 2 0,1500 0 14": when, where to (warp.h), which floor */
    int rules;                                  /* test: which rules a new game has, without asking; -1 = as it should */
    int region;                                 /* a new game begins there, without films; -1 = as it should */
} Options;
extern Options options;
const char *host_folder(void);                  /* where the program is */
void host_log(const char *format, ...);
int host_choose_other(int which);               /* asks for a disc with English conversations: 1 = the fans', 2 = the remake; 3 = the Saturn's; 4 = the Japanese one */
int host_game_disc(void);                       /* in the setup: 0 = none yet, 1 = the Japanese one, 2 = with the English patch */
void host_choose_game(void);
void host_again(int setup);                     /* the program ends and starts again; 1 = with the setup, 0 = asks for the disc */
void host_end(const char *why);                 /* the program ends, with a message if there is one */
#define SEPHIRAH_VERSION "0.9.0"
#endif
