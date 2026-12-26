/* The settings, over the game's picture (F1, or both sticks pressed in). The game stands still while they are open. */
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>
#include "../text/text.h"
#include "host.h"
#include "settings.h"
#include "type.h"
#include "controls.h"
#include "warp.h"

/* Everything is laid out on 480 x 270 dots, and drawn as large as the window allows. */
#define WIDE 480
#define HIGH 270
enum { SECTIONS = 11, CONTROLS = 7, ROWS = 20, LEFT = 118, TOP = 44, SIDE = 36, STEP = 17, FIT = 10, ASK_LEFT = 110, ASK_TOP = 106 };

typedef struct {
    const char *name, *help;
    int *at, kind;                              /* below */
    int low, high, step;
    const char *const *names;
} Row;
enum { NONE, SWITCH, CHOICE, PERCENT, KEY, AGAIN_KEYS, OTHER_DISC, QUIT, NAMED, DOUBLED, ENGLISH_DISC, OTHER_KEYS, WARP, WARP_NUMBER, WARP_NAMED, PRESET };

/* How to word these: 1 or 2 words that other games use, Title Case; a description of at most two short sentences that begins with what the option does. */
static const char *const on_off[] = {"Off", "On"}, *const filters[] = {"Nearest", "Bilinear", "Sharp Bilinear"}, *const depths[] = {"PS1", "Per-Pixel"}, *const crts[] = {"Off", "Subtle", "Strong"},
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
    {"Saturn Animations", "Restores Saturn animations missing on PS1, such as the swaying Hungones and spinning fans on floor 16.", &settings.lost_moves, SWITCH, 0, 1, 1, on_off},
    {"Saturn Ambience", "Restores Saturn room ambience on floors 10 to 16 and the Tower enemy's rumble.", &settings.lost_sounds, SWITCH, 0, 1, 1, on_off},
    {"Seamless Music", "Keeps music playing between floors, as on Saturn. When off, music restarts on every floor.", &settings.lost_music, SWITCH, 0, 1, 1, on_off},
    {"Missable Scene", "Unlocks the Collector's missable scene after three runs in a row without hitting him. The PS1 item list limit is removed.", &settings.missable, SWITCH, 0, 1, 1, on_off},
    {"Cut Items", "Adds eight cut items to the items you can find: two wings, two torturers, two bones, a parasite and a box.", &settings.cut_items, SWITCH, 0, 1, 1, on_off},
    {"Collected Marker", "Marks items already on the Item List in the inventory description. Dot adds a dot; Color shows collected names in red and others in white.", &settings.known_color, SWITCH, 0, 1, 1, markers},
    {"Depth Display", "Unit for the current depth in the HUD, the inventory and between floors. One floor is 100 Cubits, shown as a negative number.", &settings.cubits, SWITCH, 0, 1, 1, depth_units},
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
    {"Texture Filtering", "Filtering for 3D textures. Sharp Bilinear keeps texels square with soft edges.", &settings.smooth_pictures, NAMED, 0, 2, 1, filters},
    {"2D Filtering", "Filtering for movies and the Original renderer.", &settings.smooth, SWITCH, 0, 1, 1, filters},
    {"Anti-Aliasing", "MSAA. Smooths 3D edges.", &settings.samples, DOUBLED, 1, 8},
    {"Anisotropic Filtering", "Keeps angled floors and walls sharp without shimmer.", &settings.finer, DOUBLED, 1, 16},
    {"Depth Sorting", "Per-Pixel uses a depth buffer and fixes polygons drawn in the wrong order. PS1 sorts whole polygons.", &settings.depth, SWITCH, 0, 1, 1, depths},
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
static Row controls[ACTIONS + 1];
static const struct { const char *name; const Row *rows; int count; } sections[SECTIONS] = {
#define ROWS_OF(name, rows) {name, rows, sizeof rows / sizeof *rows}
    ROWS_OF("Gameplay", gameplay), ROWS_OF("Language", language), ROWS_OF("Display", display), ROWS_OF("Graphics", graphics), ROWS_OF("Effects", effects), ROWS_OF("Audio", audio),
    ROWS_OF("Controls", handling), ROWS_OF("Keybinds", controls), ROWS_OF("System", computer), ROWS_OF("Warp", warps), ROWS_OF("Cheats", cheats),
};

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
    int i;
    for (i = 0; i <= ACTIONS; i++) {
        Row r = {i < ACTIONS ? action_names[i] : "Reset to Defaults", i < ACTIONS ? "Press Enter, then a key or button. Each action keeps the last two bindings. Delete clears them."
            : "Resets all keybinds.", 0, i < ACTIONS ? KEY : AGAIN_KEYS, i};
        controls[i] = r;
    }
    open = !open;
    waiting = sure = 0;
    held_before = ~0u;
    if (!open) {
        settings_save();
    }
}

static const Row *now(void) { return &sections[section].rows[row]; }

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
    } else if (!in_rows) {
        in_rows = x > 0;
    } else if (now()->at) {
        change(now(), x, 0);
    } else if (x < 0) {
        in_rows = 0;
    }
    first = row < first ? row : row >= first + FIT ? row - FIT + 1 : first;
}

static void ok(void) {
    if (ask.count) {
        ask.count = 0;
        menu_toggle();
        return;
    }
    if (!in_rows) {
        in_rows = 1;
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

/* A new key goes in front, the one that was there behind it. One key does one thing. */
static void bind(int first, int value) {
    int i, *b = settings.binds[now()->low] + first;
    if (value < 0) {
        for (i = 0; i < SLOTS; i++) {
            settings.binds[now()->low][i] = -1;
        }
    } else if (b[0] != value) {
        for (i = 0; i < ACTIONS; i++) {
            int *o = settings.binds[i] + first;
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
        if (inside(ASK_LEFT, ASK_TOP + i * STEP, WIDE - 2 * ASK_LEFT, STEP)) {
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
        if (click && inside(14, SIDE + i * STEP, LEFT - 24, STEP)) {
            section = i;
            row = first = in_rows = sure = 0;
            return;
        }
    }
    for (i = 0; i < FIT && first + i < sections[section].count; i++) {
        if (inside(LEFT, TOP + i * STEP, WIDE - LEFT - 14, STEP)) {
            sure = row == first + i ? sure : 0;
            row = first + i;
            in_rows = 1;
            if (click && now()->kind == PERCENT) {
                const Row *r = now();
                int v = mouse_x < 330 ? 0 : (mouse_x - 330) * (r->high - r->low) / 100;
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
                bind(0, -1);
            } else if (!e->key.repeat && k != SDL_SCANCODE_F11) {
                bind(0, k);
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
        case SDL_SCANCODE_ESCAPE: case SDL_SCANCODE_BACKSPACE: back(); break;
        default: return 0;
        }
        return 1;
    }
    if (waiting && e->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
        bind(2, e->gbutton.button);
        return 1;
    }
    if (waiting && e->type == SDL_EVENT_GAMEPAD_AXIS_MOTION && e->gaxis.value > 16000 && (e->gaxis.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER || e->gaxis.axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)) {
        bind(2, e->gaxis.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER ? TRIGGER_LEFT : TRIGGER_RIGHT);
        return 1;
    }
    if (scale > 0 && (e->type == SDL_EVENT_MOUSE_MOTION || e->type == SDL_EVENT_MOUSE_BUTTON_DOWN)) {
        mouse_x = (int)(((e->type == SDL_EVENT_MOUSE_MOTION ? e->motion.x : e->button.x) - off_x) / scale);
        mouse_y = (int)(((e->type == SDL_EVENT_MOUSE_MOTION ? e->motion.y : e->button.y) - off_y) / scale);
        if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN && waiting) {
            if (e->button.button <= 5) {
                bind(0, MOUSE_FIRST + e->button.button);
            }
        } else {
            pointed(e->type == SDL_EVENT_MOUSE_BUTTON_DOWN);
        }
        return 1;
    }
    if (e->type == SDL_EVENT_MOUSE_WHEEL && !waiting) {
        in_rows = 1;
        move(0, e->wheel.y > 0 ? -1 : 1);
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

static void box(SDL_Renderer *to, float x, float y, float w, float h, unsigned color) {
    SDL_FRect r = {off_x + x * scale, off_y + y * scale, w * scale, h * scale};
    SDL_SetRenderDrawBlendMode(to, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(to, color >> 24, color >> 16, color >> 8, color);
    SDL_RenderFillRect(to, &r);
}

static void text(SDL_Renderer *to, float x, float y, const char *say, unsigned color) { type_draw(to, off_x + x * scale, off_y + (y - 1) * scale, scale, say, color); }

static void text_in_lines(SDL_Renderer *to, float x, float y, int room, const char *say, unsigned color) {
    char line[200];
    while (*say) {
        int n = 0, good = 0;
        for (;;) {
            if (say[n] == ' ' || !say[n]) {
                snprintf(line, sizeof line, "%.*s", n, say);
                if (good && type_wide(line) > room) {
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
        text(to, x, y, line, color);
        y += 14;
        say += good;
        while (*say == ' ') {
            say++;
        }
    }
}

void menu_forget(void) { type_forget(); }

#define PALE 0xe8dcc8ff
#define DIM 0x9a8f80ff
#define LIT 0xffb070ff
#define RUST 0x7a2a18c0

void menu_draw(SDL_Renderer *to) {
    int w, h, i;
    const Row *r;
    char say[80];
    SDL_GetRenderOutputSize(to, &w, &h);
    scale = w * HIGH > h * WIDE ? h / (float)HIGH : w / (float)WIDE;
    off_x = (int)((w - WIDE * scale) / 2);
    off_y = (int)((h - HIGH * scale) / 2);
    SDL_SetRenderDrawBlendMode(to, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(to, 0, 0, 0, 150);
    SDL_RenderFillRect(to, 0);
    if (ask.count) {
        box(to, ASK_LEFT - 20, 70, WIDE - 2 * ASK_LEFT + 40, 130, 0x100a08f0);
        text(to, ASK_LEFT, 76, ask.title, LIT);
        box(to, ASK_LEFT - 20, 95, WIDE - 2 * ASK_LEFT + 40, 1, RUST);
        for (i = 0; i < ask.count; i++) {
            if (i == ask.at) {
                box(to, ASK_LEFT - 6, ASK_TOP + i * STEP, WIDE - 2 * ASK_LEFT + 12, STEP - 1, RUST);
            }
            text(to, ASK_LEFT, ASK_TOP + i * STEP, ask.names[i], i == ask.at ? 0xffffffff : PALE);
        }
        box(to, ASK_LEFT - 20, 150, WIDE - 2 * ASK_LEFT + 40, 1, RUST);
        text_in_lines(to, ASK_LEFT, 155, WIDE - 2 * ASK_LEFT, ask.helps[ask.at], DIM);
        return;
    }
    box(to, 6, 6, WIDE - 12, HIGH - 12, 0x100a08e0);
    box(to, 6, 30, WIDE - 12, 1, RUST);
    box(to, LEFT - 8, 31, 1, HIGH - 76, RUST);
    box(to, 6, HIGH - 45, WIDE - 12, 1, RUST);
    text(to, 16, 11, "SEPHIRAH", LIT);
    text(to, LEFT, 11, sections[section].name, PALE);
    for (i = 0; i < SECTIONS; i++) {
        if (i == section) {
            box(to, 12, SIDE + i * STEP, LEFT - 24, STEP - 1, in_rows ? 0x7a2a1850 : RUST);
        }
        text(to, 18, SIDE + i * STEP, sections[i].name, i == section ? PALE : DIM);
    }
    if (section == CONTROLS) {
        text(to, 215, 28, "Keyboard / Mouse", DIM);
        text(to, 356, 28, "Controller", DIM);
    }
    for (i = 0; i < FIT && first + i < sections[section].count; i++) {
        int y = TOP + i * STEP, is = in_rows && first + i == row;
        unsigned color = is ? 0xffffffff : PALE;
        r = &sections[section].rows[first + i];
        if (is) {
            box(to, LEFT - 4, y, WIDE - LEFT - 8, STEP - 1, RUST);
        }
        text(to, LEFT + 2, y, r->name, color);
        if (r->kind == SWITCH || r->kind == NAMED || r->kind == OTHER_KEYS) {
            text(to, 330, y, r->names[r->at == &settings.english && disc_is_patched() ? 1 : *r->at], color);
        } else if (r->kind == PRESET) {
            text(to, 330, y, presets[preset_is()], color);
        } else if (r->kind == CHOICE) {
            snprintf(say, sizeof say, "%d x %d", video_window_wide(), *r->at);
            text(to, 330, y, say, color);
        } else if (r->kind == DOUBLED) {
            snprintf(say, sizeof say, *r->at > 1 ? "%dx" : "Off", *r->at);
            text(to, 330, y, say, color);
        } else if (r->kind == PERCENT) {
            box(to, 330, y + 7, 100, 3, 0x000000ff);
            box(to, 330, y + 7, (*r->at - r->low) * 100 / (r->high - r->low), 3, LIT);
            snprintf(say, sizeof say, "%d%s", *r->at, r->names ? r->names[0] : "");
            text(to, 435, y, say, color);
        } else if (r->kind == WARP || r->kind == WARP_NUMBER || r->kind == WARP_NAMED) {
            if (r->kind == WARP_NAMED) {
                snprintf(say, sizeof say, "< %s >", r->names[*r->at]);
            } else snprintf(say, sizeof say, r->kind == WARP ? "Go" : *r->at ? "< %d >" : "< Town >", *r->at);
            text(to, 330, y, controls_stage() ? say : "In-Game Only", controls_stage() ? color : DIM);
        } else if (r->kind == KEY) {
            if (is && waiting) {
                text(to, 230, y, "Press a key or button...", LIT);
            } else {
                static const int places[SLOTS] = {215, 285, 356, 420};
                int k;
                for (k = 0; k < SLOTS; k++) {
                    const char *name = settings_bind_name(k, settings.binds[r->low][k], 0);
                    text(to, places[k], y, k % 2 && !strcmp(name, "-") ? "" : name, color);
                }
            }
        } else if (r->kind == ENGLISH_DISC) {
            text(to, 330, y, dialogue_have(r->low) ? "Found" : "Not Set", dialogue_have(r->low) ? color : LIT);
        } else if (is && sure) {
            text(to, 330, y, "Press again to confirm", LIT);
        }
    }
    if (first > 0) {
        text(to, WIDE - 40, 28, "more", DIM);
    }
    if (first + FIT < sections[section].count) {
        text(to, WIDE - 40, TOP + FIT * STEP - 4, "more", DIM);
    }
    text_in_lines(to, 16, HIGH - 42, WIDE - 34, in_rows ? now()->help : "Up / Down: Category     Right / Enter: Select     Esc / F1: Close", DIM);
    if (section == CONTROLS && !in_rows) {
        text(to, 16, HIGH - 28, "Menu keys cannot be changed.", DIM);
    }
}
