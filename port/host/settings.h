#ifndef SETTINGS_H
#define SETTINGS_H
/* What the player can choose (the F1 menu, port/host/menu.c); kept in sephirah.ini beside the program. Only plain C types: the game's side reads it too. */
/* What can be bound: what one does on a floor, what one does in menus, and three of the console's buttons that hardly do anything. The same key can be one of the first and one of the second.
 * Which button of the console that is depends on what the game is doing (port/host/controls.c). Four slots each: two for keys and the mouse's buttons, two for the controller's. */
enum { MOVE_AHEAD, MOVE_BACK, MOVE_LEFT, MOVE_RIGHT, TURN_LEFT, TURN_RIGHT, LOOK_UP, LOOK_DOWN, LOOK_LEVEL, ATTACK, ITEMS, MAP, PAUSE, THROW, ITEM_BACK, ITEM_NEXT,
    MENU_UP, MENU_DOWN, MENU_LEFT, MENU_RIGHT, ACCEPT, CANCEL, SORT, PAGE_BACK, PAGE_NEXT, PLAIN_L2, PLAIN_R2, PLAIN_SELECT, ACTIONS };
#define FIRST_IN_MENUS MENU_UP
#define FIRST_PLAIN PLAIN_L2
#define SLOTS 4
#define BRIGHT_LEAST 19
#define BRIGHT_MOST 181
#define MOUSE_FIRST 1000                        /* SDL's numbers for keys are smaller; 1001 = the left button, 1002 = the wheel, 1003 = the right one */
#define WHEEL_UP 1040                           /* a notch of the wheel; only for what is done on a floor */
#define WHEEL_DOWN 1041
#define TRIGGER_LEFT 100                        /* behind SDL's own numbers for a controller's buttons */
#define TRIGGER_RIGHT 101
typedef struct {
    int new_picture, resolution, smooth_pictures, saturn_light, aspect;     /* port/render; resolution: how many times the console's, 0 = as the window needs it;
                                                   aspect: 0 = as the window, 16:10, 16:9, 21:9, 32:9, 5 = 4:3 as on a TV */
    int samples, finer;                         /* for edges: 1, 2, 4, 8; for pictures seen from the side: 1 to 16. */
    int view, reach, fog;                       /* degrees across (53 = the game's); how far the world is drawn (0 = as the game does, 1 = to the fog, 2 = 16 squares); where the light ends, 100 = the game's */
    int bob;                                    /* how far the head goes down with each step, 0 to 100 */
    int corners, edges, grain, deeper, colors_apart, television;     /* effects, 0 to 100; television: 0, 1, 2 */
    int motion, depth;                          /* pictures between the game's; 1 = what is nearer covers what is farther, 0 = the console's order of drawing */
    int bright;                                 /* 100 = the game's own; the game's brightness screen has the same one (port/sdk/options.c) */
    int menu_memory, mono, vibration;           /* these too are also in the game's own settings, and music and effects below */
    int performance;                            /* 1 = how fast it runs is to be seen (pace.c) */
    int fullscreen, window, smooth;             /* window: how high, in dots */
    int volume, music, effects, voice;          /* 0 to 100 */
    int voices;                                 /* the remake's voices for the conversations (port/text/voice.c): 1 = English, 2 = Japanese */
    int english, skip_films, saturn_films;
    int film_sound;                             /* 1 = the PlayStation's films with the Saturn's sound */
    int film_filter, film_contrast;             /* better pictures for the films (film_look.c); a TV's range of brightness becomes the PC's */
    int item_icons;                             /* the patch's small pictures in front of the names of things */
    int dialogue, film_words;                   /* 1 = the fans' translation, 2 = the names and conversations of the remake; films with English written lines */
    int modern, look;                           /* 1 = mouse, two sticks, walking in any direction; 1 = one can look up and down */
    int quick_throw;                            /* the thing chosen in the bag is shown, and thrown without opening it (port/sdk/quick.c); only with modern */
    int mouse_speed, mouse_invert, stick_speed, stick_invert, dead_zone;        /* percent */
    int swap_accept;                            /* a controller's B accepts and A cancels: in the program's own menus, and the two are exchanged in binds (settings_swap_accept) */
    int control_defaults;                       /* which ones the file was written with (binds_newer) */
    int binds[ACTIONS][SLOTS];                  /* SDL's numbers; -1 = none */
    int ruleset;                                /* what is chosen first when a new game asks (port/sdk/ruleset.c): 1 = the Saturn's, 2 = a mix */
    int custom_rules;                           /* the last mix: a bit for each difference (port/sdk/rules.h) */
    int grates;                                 /* 1 = the Saturn's, on the floors BF01 to BF09 (port/sdk/grates.c) */
    int old_suspends;                           /* 0 = a suspended game goes when a newer awakening is saved (port/sdk/slots.c), 1 = it stays, as in the original */
    int fixes;                                  /* slips of the original that show in play are mended (port/sdk/fixes.c) */
    int hud_corner;                             /* the gauges and messages are closer to the corner than the game has them (new picture) */
    int geometry;                               /* what the console left out of its models is there: everything in port/sdk/around.c (needs depth) */
    int updates;                                /* looks for a newer version when it starts (update.c) */
    int diagonal;                               /* walking ahead and sideways at once is not faster (port/sdk/walk.c) */
    int missable;                               /* the scene that could be missed for good can be had (port/sdk/scene.c) */
    int cubits, map_live;                       /* the remake's: how deep it is in place of the floor's number; the map over the running game (port/sdk/depth.c) */
    int known_color;                            /* things on the item list: 0 = a dot in front of the name in the bag's description, 1 = the name is red there, else white */
    int cut_items;                              /* five items that no version ever gave (port/sdk/cut.c) can be found */
    int debug;                                  /* read from the file, never written: the settings have the pages Warp and Cheats */
    int early_depth;                            /* read from the file, never written: 0 = the graphics chip works out covered dots too (should a driver have trouble with it) */
    int unhurt, unlocked;                       /* not kept: nothing hurts the player; all in the title menu's lists is there (port/sdk/cheats.c) */
    int dark_now;                               /* not chosen: the player is in darkness (for the Saturn's light) */
} Settings;
extern Settings settings;
extern const char *const action_names[ACTIONS], *const action_marks[ACTIONS];   /* for the player; for the file */
void settings_load(void);
EITHER_SIDE void settings_save(void);
void settings_default_controls(void);
void settings_swap_accept(void);                /* brings the keybinds in line with swap_accept */
const char *settings_bind_name(int slot, int value, int file);   /* file: as it is written in sephirah.ini */
#endif
