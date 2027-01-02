#ifndef HOST_H
#define HOST_H
/* What the program under the game offers. Safe for the game's side too: only plain C types. */
#ifdef GAME_SIDE
#define NARROW_POINTER(type) type                       /* port/host/low.h has the other side */
#else
#include "low.h"
#endif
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
EITHER_SIDE void *patch_at(const char *name);
EITHER_SIDE void limits_note(int kind), limits_report(void);     /* port/sdk/limits.c */
int patch_missing(void);                        /* how many functions were called that do not exist yet */

/* disc.c */
int disc_open(const char *path, char *why, int size);
EITHER_SIDE int disc_is_patched(void);                      /* it is the one with the English patch */
EITHER_SIDE int disc_find(const char *name, unsigned *sector, unsigned *size);      /* "\\ETC\\FONT.BIN;1" */
EITHER_SIDE void disc_read(unsigned sector, unsigned count, void *to);              /* 2,048 bytes each */
EITHER_SIDE void disc_read_raw(unsigned sector, unsigned char to[2336]);             /* with the 8 bytes that say what kind of sector it is */
EITHER_SIDE void disc_loaded(unsigned sector, void *to);                            /* a file was read to here: a program? */

/* video.c: the window, the picture, the pad and the time */
int video_start(void);
void video_setup(int new);
int video_window_wide(void);                    /* how wide the window is to be, for its height and the picture's shape */
void video_apply(void);                         /* the settings have changed */
EITHER_SIDE void video_blank(void);                         /* one more picture of the console's TV: 59.83 a second */
EITHER_SIDE unsigned video_blanks(void);
EITHER_SIDE void video_breathe(void);                       /* in the middle of the game's work: shows a picture in between if one is due */

/* audio.c */
EITHER_SIDE void audio_cd(const short *sound, int count, int rate, int channels);        /* sound that has come from the disc */
EITHER_SIDE void audio_cd_stop(void);
EITHER_SIDE void saturn_film_behind(void);                  /* for our own subtitles: the film of the patched disc runs beside it */
EITHER_SIDE int saturn_film_open(const char *name, int english);    /* "OP01": port/host/saturn_film.c; english: with the fans' subtitles */
EITHER_SIDE int saturn_film_go(double seconds);
EITHER_SIDE void saturn_film_close(void);
EITHER_SIDE int saturn_film_sound(const char *name);        /* only its sound, for the PlayStation's film of that name; 0 = not there, or not the same */
EITHER_SIDE int saturn_film_sounds(void);
EITHER_SIDE void saturn_film_hear(double seconds);          /* so much more of it */
const unsigned char *saturn_film_picture(int *w, int *h);       /* 0 = none is running */
EITHER_SIDE void audio_blank(void);                         /* the sound of one picture's time */

void audio_pause(int on);
enum { SOUND_OPEN, SOUND_MOVE, SOUND_OK, SOUND_BACK, MENU_SOUNDS };
void menu_sound(int which);                     /* one of the game's own menu sounds, while the game stands still */
int audio_drops(void);                          /* how often the speakers had to wait */

/* menu.c: the settings, over the game's picture */
struct SDL_Renderer;
union SDL_Event;
int menu_open(void);
void menu_toggle(void);
void menu_key(void);                            /* the same as the player's own doing, with a sound */
int menu_in_setup(void);
EITHER_SIDE void menu_open_keys(void);                      /* opens it with the keybinds */
void menu_setup(int new);                         /* opens it as the setup of the first start */
int menu_event(const union SDL_Event *e);       /* 1 = the menu has used it */
void menu_scroll(int by);                        /* a long list moves, as with the mouse wheel; up = less than 0 */
void menu_buttons(unsigned held);               /* what the controller holds, for moving in the menu */
void menu_forget(void);                         /* what draws it is about to go */
void menu_draw(struct SDL_Renderer *to, int w, int h);      /* 0 = OpenGL shows it (port/render/render.c); w, h: the window */

#ifndef GAME_SIDE
EITHER_SIDE int menu_ask(const char *title, const unsigned *names, const unsigned *helps, int count);     /* a question before anything goes on; gives which answer */
#endif
enum { PAUSE_ON, PAUSE_RESUME, PAUSE_SETTINGS, PAUSE_TITLE, PAUSE_QUIT };
int menu_live(void);                            /* the pause's menu is open: the game's loop goes on */
void menu_ask_while(int (*over)(void));         /* the next question ends by itself as soon as this says so; 0 = no longer */
void menu_ask_deaf(int ms);                      /* it takes no answer for so long: a button may just have been pressed for something else */

/* update.c */
void update_look(void);                         /* in the background */
EITHER_SIDE void update_offer(void);

/* card.c */
EITHER_SIDE unsigned char *card_open(void);                 /* 128 KB, or 0 */
EITHER_SIDE void card_empty(void);
EITHER_SIDE void card_seal(int frame);
EITHER_SIDE int card_store(void);
enum { SAVE_SLOTS = 99 };                            /* games of their own (slots.c); 0 is the one on the card */
EITHER_SIDE unsigned char *slot_block(int slot, int which);
EITHER_SIDE int slot_store(int slot);
EITHER_SIDE void slot_stamp(unsigned char *block);

typedef struct {
    NARROW_POINTER(const char *) items; NARROW_POINTER(const char *) say; NARROW_POINTER(const char *) film; NARROW_POINTER(const char *) warp;     /* warp: test: "900 2 0,1500 0 14": when, where to (warp.h), which floor */
    int tour, setup, pad;
    unsigned items_from;
    int frames, fast;                  /* fast: do not wait */
    unsigned watch;
    int rules;                                  /* test: which rules a new game has, without asking; -1 = as it should */
    int region;                                 /* a new game begins there, without films; -1 = as it should */
#ifndef GAME_SIDE
    const char *disc, *shots, *keys, *mouse, *press, *sound, *other[6], *updates;      /* updates: tests: another list of releases */
#endif
} Options;
extern Options options;
const char *host_folder(void);                  /* where the program is */
void host_log(const char *format, ...);
int host_choose_other(int which);               /* asks for a disc with English conversations: 1 = the fans', 2 = the remake; 3 = the Saturn's; 4 = the Japanese one */
EITHER_SIDE int host_game_disc(void);                       /* in the setup: 0 = none yet, 1 = the Japanese one, 2 = with the English patch */
void host_choose_game(void);
void host_again(int setup);                     /* the program ends and starts again; 1 = with the setup, 0 = asks for the disc */
void host_restart(const char *program);          /* this one in its place, with the same words */
void host_end(const char *why);                 /* the program ends, with a message if there is one */
#define SEPHIRAH_VERSION "0.9.10"
#endif
