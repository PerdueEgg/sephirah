#ifndef TEXT_H
#define TEXT_H
#include "../host/host.h"
/* The game's texts in another language (port/text). Plain C types: both sides use it. */

/* letters.c */
EITHER_SIDE int text_wide(const char *text);                /* of one line; '|' or 0 ends it */
EITHER_SIDE int text_line(const char *text, unsigned char *to, int room);
EITHER_SIDE int text_line_at(const char *text, unsigned char *to, int room, int x);        /* begins at x */
void text_game_font(const unsigned char *font, const short signs[6]);  /* the font on the disc, for ○ □ △ × ▲ ▼ */

void text_fan_font(const unsigned char *font);  /* FONT.BIN of the English patch, for the small pictures of its kinds of things */
int text_icons(void);                           /* 1 = the player wants them, and they are there */
EITHER_SIDE int text_is_english(void);                         /* the menus are in English */

/* find.c */
typedef struct { unsigned number; short room, from; NARROW_POINTER(const char *) text; } Translation;    /* from: 0 = english.txt, 1 = the fans, 2 = the remake, 3 = english.txt, for want of the others, 4 = english.txt, whatever the translation, 5 = like 3, but before the fans with Official */
_Static_assert(sizeof(Translation) == 12, "both sides of the 64-bit program use it (docs/ARCHITECTURE.md)");
EITHER_SIDE unsigned text_number(const unsigned char *text);
EITHER_SIDE const Translation *text_find(const unsigned char *text);       /* 0 = there is none, or the player wants Japanese */

/* dialogue.c */
const Translation *dialogue_find(unsigned number, const Translation *own);
int dialogue_open(int which, const char *path);
EITHER_SIDE int dialogue_have(int which);
const char *dialogue_where(int which);
int dialogue_film_sector(unsigned sector, unsigned char to[2336]);     /* from the film with subtitles; 0 = there is none */

char *dialogue_scene(int scene, int first, int last);  /* the remake's lines of a scene, to be freed; 0 = there are none */
EITHER_SIDE int dialogue_voice(unsigned number);            /* says it: 0 = nobody does, 1 = it is that text alone, 2 = several texts together */

/* voice.c: the remake's voices */
int voice_open(const char *path, int japanese);
int voice_have(int japanese);
int voice_there(void);                          /* in the language that is wanted */
void voice_fit(int hundredths);
int voice_start(int number, int from, int until);
int voice_goes_on(int number, int from, int until);
int voice_more(int number, int from, int until);
void voice_leave(int until);
EITHER_SIDE void voice_waits(int hundredths);
EITHER_SIDE int voice_until(int ends);
EITHER_SIDE int voice_plays(void);
EITHER_SIDE int voice_goes_beyond(void);
int voice_number(void);
EITHER_SIDE void voice_stop(void);
void voice_under(int number, int loops, int percent);       /* a second one, together with the first; no such number: silence */
void voice_under_fades(int tenths);
EITHER_SIDE void voice_heard(void);
void voice_mix(short *sound, int much, int loud);

/* film_voices.c: the same voices over the films */
EITHER_SIDE void film_voices_begin(const char *name, int from_saturn);
EITHER_SIDE void film_voices_at(double seconds);
EITHER_SIDE void film_voices_end(void);
void film_respell(const char *name, double seconds, unsigned char *picture, int wide, int top);

/* film_words.c: our own written lines over the PlayStation's films */
struct SDL_Renderer;
EITHER_SIDE int film_words_wanted(void);                    /* the player wants English ones */
EITHER_SIDE int film_words_has(const char *name, int saturn);       /* there are some for this film */
EITHER_SIDE void film_words_begin(const char *name, int saturn);
EITHER_SIDE void film_words_at(double seconds);
EITHER_SIDE void film_words_end(void);
void film_words_behind(const unsigned char *picture);  /* the same picture with other letters, for what is behind the Japanese ones; 0 = there is none */
int film_words_run(void);
void film_words_clean(unsigned char *picture, int wide, int high);     /* RGBA: without the Japanese ones */
unsigned film_words_state(void);                /* the same number = what film_words_draw draws is the same; 0 = nothing */
void film_words_draw(struct SDL_Renderer *to, const float at[4]);      /* at: left, top, width, height of the film */

/* patched.c: the disc with the English patch as the game's disc */
void patched_open(const unsigned char *fan);    /* its FONT.BIN */
void patched_sector(const char *name, unsigned at, unsigned char *d);
EITHER_SIDE unsigned patched_number(unsigned number);
#endif
