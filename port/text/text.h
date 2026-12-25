#ifndef TEXT_H
#define TEXT_H
/* The game's texts in another language (port/text). Plain C types: both sides use it. */

/* letters.c */
int text_wide(const char *text);                /* of one line; '|' or 0 ends it */
int text_line(const char *text, unsigned char *to, int room);
int text_line_at(const char *text, unsigned char *to, int room, int x);        /* begins at x */
void text_game_font(const unsigned char *font, const short signs[6]);  /* the font on the disc, for ○ □ △ × ▲ ▼ */

/* find.c */
typedef struct { unsigned number; short room, from; const char *text; } Translation;    /* from: 0 = english.txt, 1 = the fans, 2 = the remake */
const Translation *text_find(const unsigned char *text);       /* 0 = there is none, or the player wants Japanese */

/* dialogue.c */
const Translation *dialogue_find(unsigned number, const Translation *own);
int dialogue_open(int which, const char *path);
int dialogue_have(int which);
const char *dialogue_where(int which);
int dialogue_film_sector(unsigned sector, unsigned char to[2336]);     /* from the film with subtitles; 0 = there is none */
#endif
