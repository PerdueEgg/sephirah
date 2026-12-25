#ifndef SETTINGS_H
#define SETTINGS_H
/* What the player can choose (the F1 menu, port/host/menu.c); kept in sephirah.ini beside the program. Only plain C types: the game's side reads it too. */
#define BUTTONS 14
#define TRIGGER_LEFT 100                        /* behind SDL's own numbers for a controller's buttons */
#define TRIGGER_RIGHT 101
typedef struct {
    int new_picture, resolution, smooth_pictures, saturn_light, aspect;     /* port/render; resolution: how many times the console's, 0 = as the window needs it;
                                                   aspect: 0 = as the window, 16:10, 16:9, 21:9, 32:9, 5 = 4:3 as on a TV */
    int samples, finer;                         /* for edges: 1, 2, 4, 8; for pictures seen from the side: 1 to 16. smooth_pictures: 2 = dots with soft edges */
    int view, reach, fog;                       /* degrees across (53 = the game's); 1 = the world is drawn as far as anything can be seen; how far the dark is, 100 = the game's */
    int corners, edges, grain, deeper, colors_apart, television;     /* effects, 0 to 100; television: 0, 1, 2 */
    int motion, depth;                          /* pictures between the game's; 1 = what is nearer covers what is farther, 0 = the console's order of drawing */
    int bright;                                 /* 100 = as it is */
    int fullscreen, window, smooth;             /* window: how high, in dots */
    int volume, music, effects;                 /* 0 to 100 */
    int english, skip_films;
    int dialogue, film_words;                   /* conversations: 0 = Japanese, 1 = the fans' translation, 2 = the remake's; films with the fans' subtitles */
    int keys[BUTTONS], pad[BUTTONS];            /* SDL's numbers; -1 = none */
    int dark_now;                               /* not chosen: the player is in darkness (for the Saturn's light) */
} Settings;
extern Settings settings;
extern const char *const button_names[BUTTONS];
extern const unsigned button_bits[BUTTONS];     /* as the console has them */
void settings_load(void);
void settings_save(void);
void settings_default_controls(void);
const char *settings_pad_name(int button);
#endif
