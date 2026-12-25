#ifndef TEXT_H
#define TEXT_H
/* The game's texts in another language (port/text). Plain C types: both sides use it. */

/* letters.c */
int text_wide(const char *text);                /* of one line; '|' or 0 ends it */
int text_line(const char *text, unsigned char *to, int room);
int text_line_at(const char *text, unsigned char *to, int room, int x);        /* begins at x */
void text_game_font(const unsigned char *font, const short signs[6]);  /* the font on the disc, for ○ □ △ × ▲ ▼ */

/* find.c */
typedef struct { unsigned number; short room; const char *text; } Translation;
const Translation *text_find(const unsigned char *text);       /* 0 = there is none, or the player wants Japanese */
#endif
