#ifndef SETTINGS_H
#define SETTINGS_H
/* What the player can choose (the F1 menu, port/host/menu.c); kept in sephirah.ini beside the program. Only plain C types: the game's side reads it too. */
#define BUTTONS 14
#define TRIGGER_LEFT 100                        /* behind SDL's own numbers for a controller's buttons */
#define TRIGGER_RIGHT 101
typedef struct {
    int new_picture, resolution, smooth_pictures, saturn_light, aspect;     /* port/render; resolution: how many times the console's, 0 = as the window needs it;
                                                   aspect: 0 = as the window, 16:10, 16:9, 21:9, 32:9, 5 = 4:3 as on a TV */
    int fullscreen, window, smooth;             /* window: how high, in dots */
    int volume, music, effects;                 /* 0 to 100 */
    int english, skip_films;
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
