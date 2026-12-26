/* The settings, over the game's picture (F1, or both sticks pressed in). The game stands still while they are open. */
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>
#include "../text/text.h"
#include "host.h"
#include "settings.h"
#include "type.h"
#include "pixel.h"
#include "controls.h"
#include "warp.h"

/* Everything is laid out on 480 x 270 dots (pixel.h): the pages at the left, what is on one beside them, and below what the chosen option does. */
enum { SECTIONS = 11, CONTROLS = 7, ROWS = 20, SIDE_X = 6, SIDE_WIDE = 108, LEFT = 118, UPPER = 6, UPPER_HIGH = 196, SIDE = 13, SIDE_STEP = 16, STEP = 17, NAME = LEFT + 13, VALUE = 318,
    BAR = 100, KEYS = 236, KEYS_PAD = 362, HELP = 206, ASK_LEFT = 90, ASK_WIDE = 300, ASK_TOP = 92 };

typedef struct {
    const char *name, *help;
    int *at, kind;                              /* below */
    int low, high, step;
    const char *const *names;
} Row;
enum { NONE, SWITCH, CHOICE, PERCENT, KEY, AGAIN_KEYS, OTHER_DISC, QUIT, NAMED, DOUBLED, ENGLISH_DISC, OTHER_KEYS, WARP, WARP_NUMBER, WARP_NAMED, PRESET, HEADING };

/* How to word these: 1 or 2 words that other games use, Title Case; a description of at most two short sentences that begins with what the option does. */
static const char *const on_off[] = {"Off", "On"}, *const filters[] = {"Nearest", "Bilinear"}, *const depths[] = {"PS1", "Per-Pixel"}, *const crts[] = {"Off", "Subtle", "Strong"},
    *const renderers[] = {"Original", "Enhanced"}, *const lights[] = {"PS1", "Saturn"}, *const shapes[] = {"Match Window", "16:10", "16:9", "21:9", "32:9", "4:3"},
    *const sizes[] = {"Match Window", "1x (240p)", "2x (480p)", "3x (720p)", "4x (960p)", "5x (1200p)", "6x (1440p)", "7x (1680p)", "8x (1920p)", "9x (2160p)"},
    *const languages[] = {"Japanese", "English"}, *const ways[] = {"Original", "Modern"}, *const talks[] = {"Japanese", "Fan Translation", "Official (PS2)"}, *const percent[] = {"%"};
static const int windows[] = {480, 720, 960, 1200, 1440, 1920};

static const char *const markers[] = {"Dot (PS1)", "Color (PS2)"}, *const depth_units[] = {"Floors (PS1)", "Cubits (PS2)"}, *const map_modes[] = {"Hold (PS1)", "Toggle (PS2)"};
static const char *const presets[] = {"Original", "Remake", "Custom"};
static int preset;                              /* only to be shown: preset_is() */
static const Row gameplay[] = {
    {"Preset", "Sets Collected Marker, Depth Display, Map Mode, Translation and Voice Acting. Remake matches the PS2 version and requires its disc.", &preset, PRESET, 0, 1, 1, presets},
    {"Skip Movies", "Press Start to skip any movie. When off, only movies you have already seen can be skipped.", &settings.skip_films, SWITCH, 0, 1, 1, on_off},
    {"Scene List Fix", "Prevents a scene from being permanently missed. Off: original behavior.", &settings.missable, SWITCH, 0, 1, 1, on_off},
    {"Cut Items", "Adds eight cut items to the items you can find: two wings, two torturers, two bones, a parasite and a box.", &settings.cut_items, SWITCH, 0, 1, 1, on_off},
    {"Collected Marker", "Marks items already on the Item List in the inventory description. Dot adds a dot; Color shows collected names in red and others in white.", &settings.known_color, SWITCH, 0, 1, 1, markers},
    {"Depth Display", "Unit for the current depth in the HUD, the inventory and between floors. One floor is 100 Cubits.", &settings.cubits, SWITCH, 0, 1, 1, depth_units},
    {"Map Mode", "Toggle keeps the map on screen without pausing. Hold pauses the game while the Map button is held.", &settings.map_live, SWITCH, 0, 1, 1, map_modes},
};
static const Row language[] = {
    {"Language", "Language of all text.", &settings.english, SWITCH, 0, 1, 1, languages},
    {"Translation", "Fan Translation requires the fan translation disc. Official uses the names and dialogue of the PS2 version and requires its disc.", &settings.dialogue, NAMED, 1, 2, 1, talks},
    {"Item Icons", "Shows the fan translation's item type icons before item names. Requires the fan translation disc.", &settings.item_icons, SWITCH, 0, 1, 1, on_off},
    {"Movie Subtitles", "Shows English subtitles in movies. If the Game Disc has the fan patch, the Japanese Disc is required for them to follow Translation.", &settings.film_words, SWITCH, 0, 1, 1, on_off},
};
static const Row display[] = {
    {"Fullscreen", "Borderless fullscreen at desktop resolution. Toggle with F11 or Alt+Enter.", &settings.fullscreen, SWITCH, 0, 1, 1, on_off},
    {"Window Size", "Window size in windowed mode.", &settings.window, CHOICE},
    {"Renderer", "Enhanced uses the GPU for high resolution, widescreen and effects. Original is the PS1 software renderer.", &settings.new_picture, SWITCH, 0, 1, 1, renderers},
    {"Aspect Ratio", "Wider ratios show more at the sides. 16:10 has square pixels; 4:3 matches a CRT TV.", &settings.aspect, NAMED, 0, 5, 1, shapes},
    {"Resolution", "Internal resolution of the 3D scene. Values above the window size add supersampling.", &settings.resolution, NAMED, 0, 9, 1, sizes},
    {"Field of View", "Horizontal FOV in degrees. The PS1 default is 53.", &settings.view, PERCENT, 40, 100, 1},
    {"Interpolation", "Renders extra frames between game updates to match the display's refresh rate. When off, the game runs at 20 to 30 FPS.", &settings.motion, SWITCH, 0, 1, 1, on_off},
};
static const Row graphics[] = {
    {"Lighting", "Saturn lighting has deeper blacks, stronger colors and less distance darkening.", &settings.saturn_light, SWITCH, 0, 1, 1, lights},
    {"Texture Filtering", "Filtering for 3D textures. Nearest keeps pixels sharp; Bilinear smooths them.", &settings.smooth_pictures, SWITCH, 0, 1, 1, filters},
    {"2D Filtering", "Filtering for movies and the Original renderer.", &settings.smooth, SWITCH, 0, 1, 1, filters},
    {"Anti-Aliasing", "MSAA. Smooths 3D edges.", &settings.samples, DOUBLED, 1, 8},
    {"Anisotropic Filtering", "Keeps angled floors and walls sharp without shimmer.", &settings.finer, DOUBLED, 1, 16},
    {"Depth Sorting", "Per-Pixel uses a depth buffer and fixes polygons drawn in the wrong order. PS1 sorts whole polygons.", &settings.depth, SWITCH, 0, 1, 1, depths},
    {"Grates", "Metal grates on floors 1 to 9. Saturn uses the original slatted design; PS1 replaced it with lattice windows.", &settings.grates, SWITCH, 0, 1, 1, lights},
    {"Movies", "PS1 movies have better picture quality. Saturn movies have a different opening and require the Saturn disc.", &settings.saturn_films, SWITCH, 0, 1, 1, lights},
    {"Reduce Pop-In", "Draws walls, creatures and objects until the fog hides them.", &settings.reach, SWITCH, 0, 1, 1, on_off},
    {"Fog Distance", "Distance at which fog starts. Higher values increase visibility.", &settings.fog, PERCENT, 50, 400, 10, percent},
};
static const Row effects[] = {
    {"Brightness", "Brightness of the 3D scene. Text and HUD are not affected.", &settings.bright, PERCENT, 50, 200, 5, percent},
    {"Ambient Occlusion", "Soft shadows in corners and where objects meet the floor.", &settings.corners, PERCENT, 0, 100, 5, percent},
    {"Deeper Shadows", "Darkens shadows while keeping highlights.", &settings.deeper, PERCENT, 0, 100, 5, percent},
    {"Vignette", "Darkens the screen corners.", &settings.edges, PERCENT, 0, 100, 5, percent},
    {"Film Grain", "Adds animated grain to the 3D scene.", &settings.grain, PERCENT, 0, 100, 5, percent},
    {"Chromatic Aberration", "Separates red and blue toward the screen edges.", &settings.colors_apart, PERCENT, 0, 100, 5, percent},
    {"CRT Filter", "Simulates a CRT TV with scanlines and a phosphor mask. Strong adds screen curvature.", &settings.television, NAMED, 0, 2, 1, crts},
};
static const Row audio[] = {
    {"Master Volume", "Overall volume.", &settings.volume, PERCENT, 0, 100, 5, percent},
    {"Music", "Volume of music and movies.", &settings.music, PERCENT, 0, 100, 5, percent},
    {"Movie Audio", "Audio source for PS1 movies. Saturn has less noise and compression, and requires the Saturn disc.", &settings.film_sound, SWITCH, 0, 1, 1, lights},
    {"Sound Effects", "Volume of footsteps, attacks, creatures, ambience and menus.", &settings.effects, PERCENT, 0, 100, 5, percent},
    {"Voice Acting", "English voices of the PS2 version for dialogue. Requires its disc.", &settings.voices, SWITCH, 0, 1, 1, on_off},
    {"Voice Volume", "Volume of the voice acting.", &settings.voice, PERCENT, 0, 100, 5, percent},
};
static const Row handling[] = {
    {"Control Scheme", "Modern supports mouse look and dual analog sticks. Original uses the PS1 controls. Changing the scheme resets keybinds.", &settings.modern, OTHER_KEYS, 0, 1, 1, ways},
    {"Vertical Look", "Allows looking up and down and adds a full skybox. Requires Modern controls and the Enhanced renderer.", &settings.look, SWITCH, 0, 1, 1, on_off},
    {"Mouse Sensitivity", "Camera speed with the mouse. 0 disables mouse look.", &settings.mouse_speed, PERCENT, 0, 300, 5, percent},
    {"Invert Mouse Y", "Inverts vertical mouse look.", &settings.mouse_invert, SWITCH, 0, 1, 1, on_off},
    {"Stick Sensitivity", "Camera speed with the right stick.", &settings.stick_speed, PERCENT, 20, 300, 5, percent},
    {"Invert Stick Y", "Inverts vertical look on the right stick.", &settings.stick_invert, SWITCH, 0, 1, 1, on_off},
    {"Dead Zone", "Stick movement ignored around the center. Increase to stop stick drift.", &settings.dead_zone, PERCENT, 0, 60, 1, percent},
};
static const Row computer[] = {
    {"Game Disc", "PS1 disc image, Japanese or with fan patch 1.0.2 applied. Selecting another restarts the program; unsaved progress is lost.", 0, OTHER_DISC},
    {"Fan Translation Disc", "Track 1 (.bin) of the PS1 disc with fan patch 1.0.2 applied. Used for dialogue and names.", 0, ENGLISH_DISC, 1},
    {"Saturn Disc", "Track 1 (.bin) of the Saturn disc, Japanese or with fan patch 1.0.1 applied. Used for the Saturn ruleset and movies.", 0, ENGLISH_DISC, 3},
    {"PS2 Disc", "Disc image (.iso) of the US PS2 version. Used for the official dialogue and voice acting.", 0, ENGLISH_DISC, 2},
    {"Japanese Disc", "Track 1 (.bin) of the original PS1 disc. Provides movies without built-in English text when the Game Disc has the fan patch.", 0, ENGLISH_DISC, 4},
    {"Quit Game", "Closes the program. Unsaved progress is lost.", 0, QUIT},
};
static int warp_to = 1, warp_below = 1, give, story;
#define NO_SAVE " Disables saving until you return to the title screen."
static const Row warps[] = {
    {"Floor", "Select a tower floor with Left and Right, then press Enter. The Saturn ruleset has 21 floors." NO_SAVE, &warp_to, WARP_NUMBER, 0, WARP_FLOORS - 1, 1},
    {"Floor Exit", "Moves you next to the exit of the current floor.", 0, WARP, WARP_LIGHT},
    {"Coffin Man", "Warps to the entrance of the training dungeon." NO_SAVE, 0, WARP, WARP_COFFIN},
    {"Training Dungeon", "Select a dungeon floor with Left and Right, then press Enter. Saturn rewards are on floors 4, 7 and 10." NO_SAVE, &warp_below, WARP_NUMBER, 1, 10, 1},
    {"Hungones", "Walk under the Hungones to wake it, then step back." NO_SAVE, 0, WARP, WARP_HUNGONES},
    {"Fans", "Spinning fans on floor 16." NO_SAVE, 0, WARP, WARP_SQUARES},
    {"Death", "Warps to a room with Death." NO_SAVE, 0, WARP, WARP_DEATH},
    {"Tower", "Walk up to the wall to wake the Tower, then step back." NO_SAVE, 0, WARP, WARP_TOWER},
    {"Absolute God", "Warps to the final area for your story progress and adds an Angelic Rifle to your items." NO_SAVE, 0, WARP, WARP_GOD},
    {"Ambience, Floor 10", "Warps to a room with restored ambience." NO_SAVE, 0, WARP, WARP_ROOM_1},
    {"Ambience, Floor 11", "Warps to a room with restored ambience." NO_SAVE, 0, WARP, WARP_ROOM_2},
    {"Ambience, Floor 13", "Warps to a room with restored ambience." NO_SAVE, 0, WARP, WARP_ROOM_3},
    {"Ambience, Floor 15", "Warps to a room with restored ambience." NO_SAVE, 0, WARP, WARP_ROOM_4},
};
static const char *const kinds[] = {"All", "Swords", "Rifle", "Coats", "Wings", "Hearts", "Flesh", "Boxes", "Fluids", "Brands", "Torturers", "Traps", "Bones", "Parasites", "Crystals"},
    *const endings[] = {"New Game", "Ending 1", "Ending 2", "Ending 3", "Ending 4"};
static const Row cheats[] = {
    {"Unlock Gallery", "Unlocks every movie, scene and item in the title menu lists. Save data is not changed.", &settings.unlocked, SWITCH, 0, 1, 1, on_off},
    {"Invincibility", "Prevents all damage. Resets when the program closes.", &settings.unhurt, SWITCH, 0, 1, 1, on_off},
    {"Give Items", "Drops every item of the selected type around you, identified. Repeat to replace leftovers with the next batch.", &give, WARP_NAMED, 0, 14, 1, kinds},
    {"Refill HP and VT", "Restores HP and VT to maximum.", 0, WARP, CHEAT_WELL},
    {"Level Up", "Raises your level by 10.", 0, WARP, CHEAT_LEVEL},
    {"Story Progress", "Warps to town with the story set to after the selected ending." NO_SAVE, &story, WARP_NAMED, 0, 4, 1, endings},
};
static Row controls[ACTIONS + 4];             /* made in menu_toggle, with three headings and "Reset" */
static const struct { const char *name; const Row *rows; int count; } sections[SECTIONS] = {
#define ROWS_OF(name, rows) {name, rows, sizeof rows / sizeof *rows}
    ROWS_OF("Gameplay", gameplay), ROWS_OF("Language", language), ROWS_OF("Display", display), ROWS_OF("Graphics", graphics), ROWS_OF("Effects", effects), ROWS_OF("Audio", audio),
    ROWS_OF("Controls", handling), ROWS_OF("Keybinds", controls), ROWS_OF("System", computer), ROWS_OF("Warp", warps), ROWS_OF("Cheats", cheats),
};

static int column;                              /* of the keys: 0 = keyboard and mouse, 1 = controller */
static int open, section, row, first, in_rows, waiting, sure, mouse_x, mouse_y;     /* waiting: for a key or button for this row; sure: asks once more */
static unsigned held_before = ~0u, held_since;
static float scale, off_x, off_y;

/* A question before anything goes on: its answers one under the other. */
static struct { const char *title; const char *const *names, *const *helps; int count, at; } ask;
int menu_open(void) { return open; }

extern void ask_wait(void);                     /* port/sdk/rules.c: pictures go on, and with them this menu */
int menu_ask(const char *title, const char *const *names, const char *const *helps, int count) {
    if (open) {
        menu_toggle();
    }
    ask.title = title;
    ask.names = names;
    ask.helps = helps;
    ask.count = count;
    ask.at = 0;
    menu_toggle();
    while (open) {
        ask_wait();
    }
    return ask.at;
}


void menu_toggle(void) {
    int i, to = 0;
    for (i = 0; i < ACTIONS; i++) {
        static const Row headings[] = {{"Gameplay", "", 0, HEADING}, {"Menus", "", 0, HEADING}, {"PS1 Buttons", "", 0, HEADING}};
        Row r = {action_names[i], "Enter: rebind. Delete: clear. Left / Right: keyboard and mouse, or controller. Each action keeps its last two bindings on both.", 0, KEY, i};
        if (i == 0 || i == FIRST_IN_MENUS || i == FIRST_PLAIN) {
            controls[to++] = headings[i == 0 ? 0 : i == FIRST_IN_MENUS ? 1 : 2];
        }
        controls[to++] = r;
    }
    controls[to] = (Row){"Reset to Defaults", "Resets all keybinds.", 0, AGAIN_KEYS};
    open = !open;
    waiting = sure = 0;
    held_before = ~0u;
    if (!open) {
        settings_save();
    }
}

static const Row *now(void) { return &sections[section].rows[row]; }
static int top(void) { return section == CONTROLS ? 32 : 15; }  /* that page has a line above */
static int fit(void) { return section == CONTROLS ? 9 : 10; }

/* What a preset sets. 0 = as on the PlayStation, 1 = as in the remake, 2 = some of each */
static const struct { int *at, is[2]; } parts[] = {{&settings.known_color, {0, 1}}, {&settings.cubits, {0, 1}}, {&settings.map_live, {0, 1}}, {&settings.dialogue, {1, 2}}, {&settings.voices, {0, 1}}};

static int preset_is(void) {
    int i, k, is[2] = {1, 1};
    for (i = 0; i < (int)(sizeof parts / sizeof *parts); i++) {
        for (k = 0; k < 2; k++) {
            is[k] &= *parts[i].at == parts[i].is[k];
        }
    }
    return is[0] ? 0 : is[1] ? 1 : 2;
}

static void change(const Row *r, int by, int round) {
    int i, n = sizeof windows / sizeof *windows;
    if (r->at == &settings.english && disc_is_patched()) {
        return;                                 /* there is no Japanese on it */
    }
    if (r->kind == SWITCH || r->kind == OTHER_KEYS) {
        *r->at = !*r->at;
        if (r->kind == OTHER_KEYS) {
            settings_default_controls();
        }
    } else if (r->kind == PERCENT || r->kind == WARP_NUMBER || r->kind == WARP_NAMED) {
        *r->at += by * r->step;
        *r->at = *r->at < r->low ? r->low : *r->at > r->high ? r->high : *r->at;
    } else if (r->kind == PRESET) {
        n = preset_is() == 2 ? by > 0 : round ? !preset_is() : by > 0;
        for (i = 0; i < (int)(sizeof parts / sizeof *parts); i++) {
            *parts[i].at = parts[i].is[n];
        }
    } else if (r->kind == DOUBLED) {
        i = by > 0 ? *r->at * 2 : *r->at / 2;
        *r->at = i < r->low ? r->low : i > r->high ? (round ? r->low : r->high) : i;
    } else if (r->kind == NAMED) {
        i = *r->at + by;
        *r->at = i < r->low ? r->low : i > r->high ? (round ? r->low : r->high) : i;
    } else if (r->kind == CHOICE) {
        for (i = 0; i < n - 1 && windows[i] < *r->at; i++) {
        }
        i += by;
        *r->at = windows[i < 0 ? 0 : i >= n ? (round ? 0 : n - 1) : i];
        settings.fullscreen = 0;
    }
    video_apply();
}

static void choose(void) {
    const Row *r = now();
    if (r->kind == KEY) {
        waiting = 1;
    } else if (r->kind == AGAIN_KEYS) {
        settings_default_controls();
    } else if (r->kind == WARP || r->kind == WARP_NUMBER || r->kind == WARP_NAMED) {
        if (controls_stage() && r->kind == WARP_NAMED) {
            warp_ask(r->at == &give ? CHEAT_THINGS : WARP_STORY, *r->at);
            menu_toggle();
        } else if (controls_stage()) {
            warp_ask(r->kind == WARP ? r->low : WARP_FLOOR, r->at == &warp_below ? 300 + warp_below : warp_to);
            menu_toggle();
        }
    } else if (r->kind == ENGLISH_DISC) {
        host_choose_other(r->low);
    } else if (r->kind == QUIT || r->kind == OTHER_DISC) {
        if (!sure) {
            sure = 1;
            return;
        }
        settings_save();
        if (r->kind == QUIT) {
            host_end(0);
        }
        host_again();
    } else if (r->kind != PERCENT) {
        change(r, 1, 1);
    }
}

/* The headings between the rows cannot be chosen. by: where to go on from one. */
static void settle(int by) {
    int n = sections[section].count;
    while (now()->kind == HEADING) {
        row = (row + (by < 0 ? n - 1 : 1)) % n;
    }
    first = row < first ? row : row >= first + fit() ? row - fit() + 1 : first;
    first -= first == row && row && sections[section].rows[row - 1].kind == HEADING;
}

static void move(int x, int y) {
    if (ask.count) {
        ask.at = (ask.at + y + ask.count) % ask.count;
        return;
    }
    sure = 0;
    if (y && !in_rows) {
        section = (section + y + SECTIONS) % SECTIONS;
        row = first = 0;
    } else if (y) {
        row = (row + y + sections[section].count) % sections[section].count;
        settle(y);
    } else if (!in_rows) {
        in_rows = x > 0;
    } else if (now()->kind == KEY && column != (x > 0)) {
        column = x > 0;
        return;
    } else if (now()->kind == KEY && x > 0) {
        return;
    } else if (now()->at) {
        change(now(), x, 0);
    } else if (x < 0) {
        in_rows = 0;
    }
    settle(1);
}

static void ok(void) {
    if (ask.count) {
        ask.count = 0;
        menu_toggle();
        return;
    }
    if (!in_rows) {
        in_rows = 1;
        settle(1);
    } else {
        choose();
    }
}

static void back(void) {
    if (ask.count) {
        return;
    }
    if (sure) {
        sure = 0;
    } else if (in_rows) {
        in_rows = 0;
    } else {
        menu_toggle();
    }
}

/* A new key goes in front, the one that was there behind it. One key does one thing on a floor, and one in the menus. */
static void bind(int value) {
    int i, first = column * 2, action = now()->low, *b = settings.binds[action] + first, from = action < FIRST_IN_MENUS ? 0 : action < FIRST_PLAIN ? FIRST_IN_MENUS : 0,
        to = action < FIRST_IN_MENUS ? FIRST_IN_MENUS : action < FIRST_PLAIN ? FIRST_PLAIN : ACTIONS;
    if (value < 0) {
        b[0] = b[1] = -1;
    } else if (b[0] != value) {
        for (i = 0; i < ACTIONS; i++) {
            int *o = settings.binds[i] + first;
            if ((i < from || i >= to) && i < FIRST_PLAIN) {     /* (the plain buttons are the same everywhere) */
                continue;
            }
            if (o[1] == value) {
                o[1] = -1;
            }
            if (o[0] == value) {
                o[0] = o[1];
                o[1] = -1;
            }
        }
        b[1] = b[0];
        b[0] = value;
    }
    waiting = 0;
    held_before = ~0u;
}

static int inside(float x, float y, float w, float h) { return mouse_x >= x && mouse_x < x + w && mouse_y >= y && mouse_y < y + h; }

static void pointed(int click) {
    int i;
    for (i = 0; i < ask.count; i++) {
        if (inside(ASK_LEFT, ASK_TOP + 9 + i * STEP, ASK_WIDE, STEP)) {
            ask.at = i;
            if (click) {
                ok();
            }
            return;
        }
    }
    if (ask.count) {
        return;
    }
    for (i = 0; i < SECTIONS; i++) {
        if (click && inside(SIDE_X, SIDE + i * SIDE_STEP, SIDE_WIDE, SIDE_STEP)) {
            section = i;
            row = first = in_rows = sure = 0;
            return;
        }
    }
    for (i = 0; i < fit() && first + i < sections[section].count; i++) {
        if (inside(LEFT, top() + i * STEP, WIDE - LEFT - 6, STEP)) {
            if (sections[section].rows[first + i].kind == HEADING) {
                return;
            }
            sure = row == first + i ? sure : 0;
            row = first + i;
            in_rows = 1;
            column = now()->kind == KEY ? mouse_x >= KEYS_PAD - 6 : column;
            if (click && now()->kind == PERCENT) {
                const Row *r = now();
                int v = mouse_x < VALUE ? 0 : (mouse_x - VALUE) * (r->high - r->low) / BAR;
                if (mouse_x < VALUE - 8) {
                    return;                     /* its name, not the bar */
                }
                v = r->low + (v + r->step / 2) / r->step * r->step;
                *r->at = v > r->high ? r->high : v;
                video_apply();
            } else if (click) {
                choose();
            }
            return;
        }
    }
}

int menu_event(const SDL_Event *e) {
    if (e->type == SDL_EVENT_KEY_DOWN && e->key.scancode == SDL_SCANCODE_F1 && !e->key.repeat) {
        if (!ask.count) {
            menu_toggle();
        }
        return 1;
    }
    if (!open) {
        return 0;
    }
    if (e->type == SDL_EVENT_KEY_DOWN) {
        SDL_Scancode k = e->key.scancode;
        if (waiting) {
            if (k == SDL_SCANCODE_ESCAPE) {
                waiting = 0;
            } else if (k == SDL_SCANCODE_DELETE) {
                bind(-1);
            } else if (!e->key.repeat && k != SDL_SCANCODE_F11 && !column) {
                bind(k);
            }
            return 1;
        }
        switch (k) {
        case SDL_SCANCODE_UP: move(0, -1); break;
        case SDL_SCANCODE_DOWN: move(0, 1); break;
        case SDL_SCANCODE_LEFT: move(-1, 0); break;
        case SDL_SCANCODE_RIGHT: move(1, 0); break;
        case SDL_SCANCODE_RETURN:
            if (e->key.mod & SDL_KMOD_ALT) {
                return 0;
            }
            /* fall through */
        case SDL_SCANCODE_SPACE:
            if (!e->key.repeat) {
                ok();
            }
            break;
        case SDL_SCANCODE_DELETE:
            if (in_rows && !ask.count && now()->kind == KEY) {
                bind(-1);
            }
            break;
        case SDL_SCANCODE_ESCAPE: case SDL_SCANCODE_BACKSPACE: back(); break;
        default: return 0;
        }
        return 1;
    }
    if (waiting && e->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
        if (column) {
            bind(e->gbutton.button);
        } else {                                /* a key is wanted, and somebody has only the controller in hand */
            waiting = 0;
            held_before = ~0u;
        }
        return 1;
    }
    if (waiting && column && e->type == SDL_EVENT_GAMEPAD_AXIS_MOTION && e->gaxis.value > 16000 && (e->gaxis.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER || e->gaxis.axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)) {
        bind(e->gaxis.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER ? TRIGGER_LEFT : TRIGGER_RIGHT);
        return 1;
    }
    if (scale > 0 && (e->type == SDL_EVENT_MOUSE_MOTION || e->type == SDL_EVENT_MOUSE_BUTTON_DOWN)) {
        mouse_x = (int)(((e->type == SDL_EVENT_MOUSE_MOTION ? e->motion.x : e->button.x) - off_x) / scale);
        mouse_y = (int)(((e->type == SDL_EVENT_MOUSE_MOTION ? e->motion.y : e->button.y) - off_y) / scale);
        if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN && waiting) {
            if (column) {
                waiting = 0;
            } else if (e->button.button <= 5) {
                bind(MOUSE_FIRST + e->button.button);
            }
        } else {
            pointed(e->type == SDL_EVENT_MOUSE_BUTTON_DOWN);
        }
        return 1;
    }
    if (e->type == SDL_EVENT_MOUSE_WHEEL && !waiting) {
        int most = sections[section].count - fit(), was = first;
        if (ask.count) {
            move(0, e->wheel.y > 0 ? -1 : 1);
            return 1;
        }
        first -= (int)e->wheel.y;               /* a list that is longer than there is room moves; the choice is what lies under the pointer then */
        first = first > most ? most : first;
        first = first < 0 ? 0 : first;
        if (first != was) {
            sure = 0;
            row = row < first ? first : row >= first + fit() ? first + fit() - 1 : row;
            row += now()->kind == HEADING ? row > first ? -1 : 1 : 0;
            if (inside(LEFT, top(), WIDE - LEFT - 6, fit() * STEP)) {
                pointed(0);
            }
        }
        return 1;
    }
    return 0;
}

/* SDL's own buttons, a bit each, so that the menu works whatever the player has made of the others. Once a picture. */
void menu_buttons(unsigned held) {
    unsigned new = held & ~held_before;
    const unsigned ways = 1 << SDL_GAMEPAD_BUTTON_DPAD_UP | 1 << SDL_GAMEPAD_BUTTON_DPAD_DOWN | 1 << SDL_GAMEPAD_BUTTON_DPAD_LEFT | 1 << SDL_GAMEPAD_BUTTON_DPAD_RIGHT;
    if (held != held_before) {
        held_since = 0;
    } else if (++held_since > 24 && held_since % 5 == 0) {
        new = held & ways;
    }
    held_before = held;
    if (waiting) {
        return;
    }
    if (new & 1 << SDL_GAMEPAD_BUTTON_DPAD_UP) {
        move(0, -1);
    } else if (new & 1 << SDL_GAMEPAD_BUTTON_DPAD_DOWN) {
        move(0, 1);
    } else if (new & 1 << SDL_GAMEPAD_BUTTON_DPAD_LEFT) {
        move(-1, 0);
    } else if (new & 1 << SDL_GAMEPAD_BUTTON_DPAD_RIGHT) {
        move(1, 0);
    } else if (new & 1 << SDL_GAMEPAD_BUTTON_SOUTH) {
        ok();
    } else if (new & (1 << SDL_GAMEPAD_BUTTON_EAST)) {
        back();
    } else if (new & 1 << SDL_GAMEPAD_BUTTON_START) {
        if (ask.count) {
            ok();
        } else {
            menu_toggle();
        }
    }
}

/* ---- drawing ---- */

/* Up to so many lines, each as long as there is room. */
static void text_in_lines(int x, int y, int room, const char *say, unsigned color) {
    char line[200];
    while (*say) {
        int n = 0, good = 0;
        for (;;) {
            if (say[n] == ' ' || !say[n]) {
                snprintf(line, sizeof line, "%.*s", n, say);
                if (good && pixel_wide(line) > room) {
                    break;
                }
                good = n;
                if (!say[n]) {
                    break;
                }
            }
            n++;
        }
        snprintf(line, sizeof line, "%.*s", good, say);
        pixel_text(x, y, line, color);
        y += 15;
        say += good;
        while (*say == ' ') {
            say++;
        }
    }
}

void menu_forget(void) {
    type_forget();
    pixel_forget();
}

static void arrow(int x, int y, int up) {       /* there is more */
    int i;
    for (i = 0; i < 4; i++) {
        pixel_box(x - i, up ? y + i : y + 3 - i, 2 * i + 1, 1, PIXEL_GREY);
    }
}

/* A bar like those for HP and VT. */
static void bar(int x, int y, int part) {
    pixel_box(x - 1, y - 1, BAR + 2, 6, 0x181c24ff);
    pixel_box(x, y, BAR, 4, 0x35353cff);
    pixel_box(x, y, part, 1, 0xc8b08cff);
    pixel_box(x, y + 1, part, 1, 0xfff4d8ff);
    pixel_box(x, y + 2, part, 1, 0xe0d0a8ff);
    pixel_box(x, y + 3, part, 1, 0x8a6a42ff);
}

static void ask_draw(void) {
    int i;
    pixel_frame(ASK_LEFT, ASK_TOP - 34, ASK_WIDE, 30);
    pixel_text(ASK_LEFT + 14, ASK_TOP - 27, ask.title, PIXEL_WHITE);
    pixel_frame(ASK_LEFT, ASK_TOP, ASK_WIDE, 18 + ask.count * STEP);
    for (i = 0; i < ask.count; i++) {
        pixel_text(ASK_LEFT + 14, ASK_TOP + 9 + i * STEP, ask.names[i], i == ask.at ? PIXEL_RED : PIXEL_WHITE);
    }
    pixel_frame(ASK_LEFT, ASK_TOP + 22 + ask.count * STEP, ASK_WIDE, 62);
    text_in_lines(ASK_LEFT + 14, ASK_TOP + 31 + ask.count * STEP, ASK_WIDE - 26, ask.helps[ask.at], PIXEL_WHITE);
}

static void row_draw(const Row *r, int y, int is) {
    unsigned color = is ? PIXEL_RED : PIXEL_WHITE;
    char say[80];
    const char *value = say;
    pixel_text(r->kind == HEADING ? NAME - 4 : NAME, y, r->name, r->kind == HEADING ? PIXEL_GREY : color);
    *say = 0;
    if (r->kind == SWITCH || r->kind == NAMED || r->kind == OTHER_KEYS) {
        value = r->names[r->at == &settings.english && disc_is_patched() ? 1 : *r->at];
    } else if (r->kind == PRESET) {
        value = presets[preset_is()];
    } else if (r->kind == CHOICE) {
        snprintf(say, sizeof say, "%d x %d", video_window_wide(), *r->at);
    } else if (r->kind == DOUBLED) {
        snprintf(say, sizeof say, *r->at > 1 ? "%dx" : "Off", *r->at);
    } else if (r->kind == PERCENT) {
        bar(VALUE, y + 6, (*r->at - r->low) * BAR / (r->high - r->low));
        snprintf(say, sizeof say, "%d%s", *r->at, r->names ? r->names[0] : "");
        pixel_text(VALUE + BAR + 10, y, say, color);
        return;
    } else if (r->kind == WARP || r->kind == WARP_NUMBER || r->kind == WARP_NAMED) {
        if (r->kind == WARP_NAMED) {
            snprintf(say, sizeof say, "< %s >", r->names[*r->at]);
        } else {
            snprintf(say, sizeof say, r->kind == WARP ? "Go" : *r->at ? "< %d >" : "< Town >", *r->at);
        }
        if (!controls_stage()) {
            value = "In-Game Only";
            color = PIXEL_GREY;
        }
    } else if (r->kind == KEY) {
        static const int places[SLOTS] = {KEYS, 300, KEYS_PAD, 420};
        int k;
        for (k = 0; k < SLOTS; k++) {
            const char *name = settings_bind_name(k, settings.binds[r->low][k], 0);
            unsigned lit = is && k / 2 == column ? PIXEL_RED : PIXEL_WHITE;
            if (is && waiting && k / 2 == column) {
                pixel_text(places[k], y, k % 2 ? "" : column ? "Press a button" : "Press a key", lit);
            } else {
                pixel_text(places[k], y, k % 2 && !strcmp(name, "-") ? "" : name, lit);
            }
        }
        return;
    } else if (r->kind == HEADING) {
        return;
    } else if (r->kind == ENGLISH_DISC) {
        value = dialogue_have(r->low) ? "Found" : "Not Set";
        color = is || dialogue_have(r->low) ? color : PIXEL_GREY;
    } else if (is && sure) {
        value = "Press again to confirm";
    }
    pixel_text(VALUE, y, value, color);
}

void menu_draw(SDL_Renderer *to) {
    int w, h, i;
    SDL_GetRenderOutputSize(to, &w, &h);
    scale = w * HIGH > h * WIDE ? h / (float)HIGH : w / (float)WIDE;
    off_x = (int)((w - WIDE * scale) / 2);
    off_y = (int)((h - HIGH * scale) / 2);
    SDL_SetRenderDrawBlendMode(to, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(to, 0, 0, 0, 110);
    SDL_RenderFillRect(to, 0);
    pixel_clear();
    if (ask.count) {
        ask_draw();
    } else {
        pixel_frame(SIDE_X, UPPER, SIDE_WIDE, UPPER_HIGH);
        pixel_frame(LEFT, UPPER, WIDE - LEFT - 6, UPPER_HIGH);
        pixel_frame(SIDE_X, HELP, WIDE - 12, HIGH - HELP - 6);
        for (i = 0; i < SECTIONS; i++) {
            pixel_text(SIDE_X + 13, SIDE + i * SIDE_STEP, sections[i].name, i != section ? PIXEL_GREY : in_rows ? PIXEL_WHITE : PIXEL_RED);
        }
        if (section == CONTROLS) {
            pixel_text(KEYS, 14, "Keyboard / Mouse", in_rows && now()->kind == KEY && !column ? PIXEL_WHITE : PIXEL_GREY);
            pixel_text(KEYS_PAD, 14, "Controller", in_rows && now()->kind == KEY && column ? PIXEL_WHITE : PIXEL_GREY);
        }
        for (i = 0; i < fit() && first + i < sections[section].count; i++) {
            row_draw(&sections[section].rows[first + i], top() + i * STEP, in_rows && first + i == row);
        }
        if (first > 0) {
            arrow(WIDE - 18, 13, 1);
        }
        if (first + fit() < sections[section].count) {
            arrow(WIDE - 18, UPPER + UPPER_HIGH - 11, 0);
        }
        text_in_lines(SIDE_X + 13, HELP + 7, WIDE - 38, in_rows ? now()->help : "Up / Down: Category     Right / Enter: Select     Esc / F1: Close", PIXEL_WHITE);
        if (section == CONTROLS && !in_rows) {
            pixel_text(SIDE_X + 13, HELP + 22, "Menu keys cannot be changed.", PIXEL_GREY);
        }
    }
    pixel_show(to, (int)off_x, (int)off_y, (int)(WIDE * scale + 0.5f), (int)(HIGH * scale + 0.5f));
}
