/* The settings, over the game's picture (F1, or both sticks pressed in). The game stands still while they are open. */
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>
#include "../text/text.h"
#include "host.h"
#include "settings.h"
#include "type.h"
#include "pixel.h"
#include "../render/render.h"
#include "controls.h"
#include "controls_host.h"
#include "warp.h"

/* Everything is laid out on 480 x 270 dots (pixel.h): the pages at the left, what is on one beside them, and below what the chosen option does. */
enum { SECTIONS = 11, CONTROLS = 7, ROWS = 20, SIDE_X = 6, SIDE_WIDE = 108, LEFT = 118, UPPER = 6, UPPER_HIGH = 196, SIDE = 13, SIDE_STEP = 16, STEP = 17, NAME = LEFT + 13, VALUE = 318,
    BAR = 100, KEYS = 236, KEYS_PAD = 362, CARD_LEFT = LEFT + 10, CARD_ROOM = 336, HELP = 206, ASK_LEFT = 90, ASK_WIDE = 300, ASK_TOP = 92 };

typedef struct {
    const char *name, *help;
    int *at, kind;                              /* below */
    int low, high, step;
    const char *const *names;
} Row;
enum { NONE, SWITCH, CHOICE, PERCENT, KEY, AGAIN_KEYS, OTHER_DISC, QUIT, NAMED, DOUBLED, ENGLISH_DISC, OTHER_KEYS, WARP, WARP_NUMBER, WARP_NAMED, PRESET, HEADING, CARDS, GAME_DISC, NEXT, FINISH, SETUP_AGAIN };

/* How to word these: 1 or 2 words that other games use, Title Case; a description of at most two short sentences that begins with what the option does. */
static const char *const on_off[] = {"Off", "On"}, *const reaches[] = {"Off", "To Fog", "Max"}, *const filters[] = {"Nearest", "Bilinear"}, *const depths[] = {"PS1", "Per-Pixel"}, *const crts[] = {"Off", "Subtle", "Strong"},
    *const renderers[] = {"Original", "Enhanced"}, *const lights[] = {"PS1", "Saturn"}, *const rulesets[] = {"PS1", "Saturn", "Custom"}, *const voiced[] = {"Off", "English", "Japanese"}, *const shapes[] = {"Match Window", "16:10", "16:9", "21:9", "32:9", "4:3"},
    *const sizes[] = {"Match Window", "1x (240p)", "2x (480p)", "3x (720p)", "4x (960p)", "5x (1200p)", "6x (1440p)", "7x (1680p)", "8x (1920p)", "9x (2160p)"},
    *const languages[] = {"Japanese", "English"}, *const ways[] = {"Classic", "Modern"}, *const talks[] = {"Japanese", "Fan Translation", "Official (PS2)"}, *const percent[] = {"%"};
static const int windows[] = {480, 720, 960, 1200, 1440, 1920};

static const char *const markers[] = {"Dot (PS1)", "Color (PS2)"}, *const depth_units[] = {"Floors (PS1)", "Cubits (PS2)"}, *const map_modes[] = {"Hold (PS1)", "Toggle (PS2)"};
static const char *const hud_places[] = {"Original", "Corner"};
static const char *const presets[] = {"Recommended", "Modern", "PS1", "Saturn", "PS2", "Custom"};
#define RULESET_HELP "Ruleset highlighted when starting a new game. Saturn has larger floors and tougher enemies, Custom mixes both. Requires the Saturn disc."
static const char *const memories[] = {"Default", "Remember"}, *const outputs[] = {"Stereo", "Mono"};
static const char *const contrasts[] = {"Original", "Corrected"};
static const char *const suspends[] = {"Delete", "Keep"};
static int preset;                              /* only to be shown: preset_is() */
static const Row gameplay[] = {
    {"Default Ruleset", RULESET_HELP, &settings.ruleset, NAMED, 0, 2, 1, rulesets},
    {"Skip Movies", "Press Start to skip any movie. When off, only movies you have already seen can be skipped.", &settings.skip_films, SWITCH, 0, 1, 1, on_off},
    {"Old Suspends", "Delete removes a slot's suspended game when a newer awakening is saved. Keep: original behavior.", &settings.old_suspends, SWITCH, 0, 1, 1, suspends},
    {"Bug Fixes", "Fixes mistakes in the original game's code. Off: original behavior.", &settings.fixes, SWITCH, 0, 1, 1, on_off},
    {"Diagonal Speed Fix", "Prevents faster movement when walking and strafing at the same time. Off: original behavior.", &settings.diagonal, SWITCH, 0, 1, 1, on_off},
    {"Scene List Fix", "Prevents a scene from being permanently missed. Off: original behavior.", &settings.missable, SWITCH, 0, 1, 1, on_off},
    {"Cut Items", "Adds eight cut items to the items you can find: two wings, two torturers, two bones, a parasite and a box.", &settings.cut_items, SWITCH, 0, 1, 1, on_off},
    {"Menu Memory", "Remember reopens the inventory at the last selected item. Default starts at the top.", &settings.menu_memory, SWITCH, 0, 1, 1, memories},
    {"Collected Marker", "Marks items already on the Item List in the inventory description. Dot adds a dot; Color shows collected names in red and others in white.", &settings.known_color, SWITCH, 0, 1, 1, markers},
    {"Depth Display", "Unit for the current depth in the HUD, the inventory and between floors. One floor is 100 Cubits.", &settings.cubits, SWITCH, 0, 1, 1, depth_units},
    {"Map Mode", "Toggle keeps the map on screen without pausing. Hold pauses the game while the Map button is held.", &settings.map_live, SWITCH, 0, 1, 1, map_modes},
};
static const Row language[] = {
    {"Language", "Language of all text.", &settings.english, SWITCH, 0, 1, 1, languages},
    {"Translation", "Fan Translation requires the fan patch. Official uses the names and dialogue of the PS2 version and requires its disc.", &settings.dialogue, NAMED, 1, 2, 1, talks},
    {"Item Icons", "Shows the fan translation's item type icons before item names. Requires the fan patch.", &settings.item_icons, SWITCH, 0, 1, 1, on_off},
    {"Movie Subtitles", "Shows English subtitles in movies. If the PS1 Disc has the fan patch, the Japanese Disc is required for them to follow Translation.", &settings.film_words, SWITCH, 0, 1, 1, on_off},
};
static const Row display[] = {
    {"Fullscreen", "Borderless fullscreen at desktop resolution. Toggle with F11 or Alt+Enter.", &settings.fullscreen, SWITCH, 0, 1, 1, on_off},
    {"Window Size", "Window size in windowed mode.", &settings.window, CHOICE},
    {"Renderer", "Enhanced uses the GPU for high resolution, widescreen and effects. Original is the PS1 software renderer.", &settings.new_picture, SWITCH, 0, 1, 1, renderers},
    {"Aspect Ratio", "16:10 has the original proportions; 4:3 squeezes them like a CRT TV. Wider ratios show more at the sides and require the Enhanced renderer.", &settings.aspect, NAMED, 0, 5, 1, shapes},
    {"Resolution", "Internal resolution of the 3D scene. Values above the window size add supersampling.", &settings.resolution, NAMED, 0, 9, 1, sizes},
    {"Field of View", "Horizontal FOV in degrees. The PS1 default is 53.", &settings.view, PERCENT, 40, 100, 1},
    {"Interpolation", "Renders extra frames between game updates to match the display's refresh rate. When off, the game runs at 20 to 30 FPS.", &settings.motion, SWITCH, 0, 1, 1, on_off},
    {"HUD Position", "Corner moves the HUD, item messages and names closer to the screen edge. Original keeps the CRT safe area. Requires the Enhanced renderer.", &settings.hud_corner, SWITCH, 0, 1, 1, hud_places},
    {"Performance Display", "Shows FPS, CPU time per game update, longest frame time (Max) and audio drops.", &settings.performance, SWITCH, 0, 1, 1, on_off},
};
static const Row graphics[] = {
    {"Lighting", "Saturn lighting has deeper blacks, stronger colors and less distance darkening.", &settings.saturn_light, SWITCH, 0, 1, 1, lights},
    {"Texture Filtering", "Filtering for 3D textures. Nearest keeps pixels sharp; Bilinear smooths them.", &settings.smooth_pictures, SWITCH, 0, 1, 1, filters},
    {"2D Filtering", "Filtering for movies and the Original renderer.", &settings.smooth, SWITCH, 0, 1, 1, filters},
    {"Anti-Aliasing", "MSAA. Smooths 3D edges.", &settings.samples, DOUBLED, 1, 8},
    {"Anisotropic Filtering", "Keeps angled floors and walls sharp without shimmer.", &settings.finer, DOUBLED, 1, 16},
    {"Depth Sorting", "Per-Pixel uses a depth buffer and fixes polygons drawn in the wrong order. PS1 sorts whole polygons.", &settings.depth, SWITCH, 0, 1, 1, depths},
    {"Geometry Fixes", "Adds missing sides to beams, grates, lamps and pipes, and closes gaps in walls. Requires Per-Pixel depth. Off may improve performance.", &settings.geometry, SWITCH, 0, 1, 1, on_off},
    {"Grates", "Metal grates on floors 1 to 9. Saturn uses the original slatted design; PS1 replaced it with lattice windows.", &settings.grates, SWITCH, 0, 1, 1, lights},
    {"Movies", "PS1 movies have better picture quality. Saturn movies have a different opening and require the Saturn disc.", &settings.saturn_films, SWITCH, 0, 1, 1, lights},
    {"Movie Filter", "Removes compression artifacts from movies, smooths their colors and sharpens upscaling.", &settings.film_filter, SWITCH, 0, 1, 1, on_off},
    {"Movie Contrast", "Corrected restores full black and white in movies made for the limited range of TVs.", &settings.film_contrast, SWITCH, 0, 1, 1, contrasts},
    {"Extend Draw Distance", "Draws the world farther than the original. To Fog stops where the fog is darkest. Max is the farthest and may lower performance.", &settings.reach, NAMED, 0, 2, 1, reaches},
    {"Fog Distance", "Distance at which the fog is darkest. Higher values increase visibility.", &settings.fog, PERCENT, 50, 400, 10, percent},
};
static const Row effects[] = {
    {"Brightness", "Brightness of the 3D scene. Text and HUD are not affected. The brightness test is under Options on the title screen.", &settings.bright, PERCENT, 20, 180, 5, percent},
    {"Ambient Occlusion", "Soft shadows in corners and where objects meet the floor.", &settings.corners, PERCENT, 0, 100, 5, percent},
    {"Deeper Shadows", "Darkens shadows while keeping highlights.", &settings.deeper, PERCENT, 0, 100, 5, percent},
    {"Vignette", "Darkens the screen corners.", &settings.edges, PERCENT, 0, 100, 5, percent},
    {"Film Grain", "Adds animated grain to the 3D scene.", &settings.grain, PERCENT, 0, 100, 5, percent},
    {"Chromatic Aberration", "Separates red and blue toward the screen edges.", &settings.colors_apart, PERCENT, 0, 100, 5, percent},
    {"Head Bob", "Moves the camera up and down with each footstep. 0% turns it off.", &settings.bob, PERCENT, 0, 100, 5, percent},
    {"CRT Filter", "Simulates a CRT TV with scanlines and a phosphor mask. Strong adds screen curvature.", &settings.television, NAMED, 0, 2, 1, crts},
};
static const Row audio[] = {
    {"Master Volume", "Overall volume.", &settings.volume, PERCENT, 0, 100, 5, percent},
    {"Music", "Volume of music and movies.", &settings.music, PERCENT, 0, 100, 5, percent},
    {"Movie Audio", "Audio source for PS1 movies. Saturn has less noise and compression, and requires the Saturn disc.", &settings.film_sound, SWITCH, 0, 1, 1, lights},
    {"Sound Effects", "Volume of footsteps, attacks, creatures, ambience and menus.", &settings.effects, PERCENT, 0, 100, 5, percent},
    {"Voice Acting", "Voices of the PS2 version for dialogue and movies. English requires the US disc, Japanese the Japanese disc.", &settings.voices, NAMED, 0, 2, 1, voiced},
    {"Voice Volume", "Volume of the voice acting.", &settings.voice, PERCENT, 0, 100, 5, percent},
    {"Sound Output", "Mono plays the same sound on both sides.", &settings.mono, SWITCH, 0, 1, 1, outputs},
};
static const Row handling[] = {
    {"Control Scheme", "Modern supports mouse look and dual analog sticks. Classic uses the PS1 controls. Changing the scheme resets keybinds.", &settings.modern, OTHER_KEYS, 0, 1, 1, ways},
    {"Vertical Look", "Allows looking up and down and adds a full skybox. Requires Modern controls and the Enhanced renderer.", &settings.look, SWITCH, 0, 1, 1, on_off},
    {"Quick Throw", "Shows the selected item in the lower right corner. Throw or switch items without opening the inventory. Requires Modern controls.", &settings.quick_throw, SWITCH, 0, 1, 1, on_off},
    {"Mouse Sensitivity", "Camera speed with the mouse. 0 disables mouse look.", &settings.mouse_speed, PERCENT, 0, 300, 5, percent},
    {"Invert Mouse Y", "Inverts vertical mouse look.", &settings.mouse_invert, SWITCH, 0, 1, 1, on_off},
    {"Stick Sensitivity", "Camera speed with the right stick.", &settings.stick_speed, PERCENT, 20, 300, 5, percent},
    {"Invert Stick Y", "Inverts vertical look on the right stick.", &settings.stick_invert, SWITCH, 0, 1, 1, on_off},
    {"Dead Zone", "Stick movement ignored around the center. Increase to stop stick drift.", &settings.dead_zone, PERCENT, 0, 60, 1, percent},
    {"Swap Accept/Cancel", "Controller: B accepts and A cancels in all menus, as in the Japanese original. Also swaps the Accept and Cancel keybinds.", &settings.swap_accept, SWITCH, 0, 1, 1, on_off},
    {"Vibration", "Controller vibration when hit, knocked back, poisoned or killed.", &settings.vibration, SWITCH, 0, 1, 1, on_off},
};
static const Row computer[] = {
    {"Preset", "", &preset, PRESET, 0, 4, 1, presets},      /* help_now() */
    {"PS1 Disc", "PS1 disc image, Japanese or with fan patch 1.0.2 applied. Selecting another restarts the program; unsaved progress is lost.", 0, OTHER_DISC},
    {"Fan Patch", "Fan translation patch 1.0.2 (.xdelta), or Track 1 (.bin) of a disc with it applied. Used for dialogue and names.", 0, ENGLISH_DISC, 1},
    {"Saturn Disc", "Track 1 (.bin) of the Japanese Saturn disc. Used for the Saturn ruleset and movies.", 0, ENGLISH_DISC, 3},
    {"Saturn Fan Patch", "Fan translation patch for the Saturn disc (.xdelta), or Track 1 (.bin) of a disc with it applied. Used for movie subtitles and Saturn dialogue.", 0, ENGLISH_DISC, 5},
    {"PS2 Disc", "Disc image (.iso) of the PS2 version, US or Japanese. US: official dialogue and English voices. Japanese: Japanese voices. Both can be set.", 0, ENGLISH_DISC, 2},
    {"Japanese Disc", "Track 1 (.bin) of the original PS1 disc. Provides movies without built-in English text when the PS1 Disc has the fan patch.", 0, ENGLISH_DISC, 4},
    {"Check for Updates", "Checks GitHub for a new version at launch.", &settings.updates, SWITCH, 0, 1, 1, on_off},
    {"Setup Guide", "Opens the first-launch setup again. The program restarts; unsaved progress is lost.", 0, SETUP_AGAIN},
    {"Quit Game", "Closes the program. Unsaved progress is lost.", 0, QUIT},
};
static int warp_to = 1, warp_below = 1, give, story, brother;
#define NO_SAVE " Disables saving until you return to the title screen."
static const char *const brothers[] = {"First Life", "After Fusion", "Visit 1 A", "Visit 1 B", "Visit 2 A", "Visit 2 B", "Visit 3 A", "Visit 3 B", "Visit 4 A", "Visit 4 B", "Visit 5 A", "Visit 5 B", "Visit 6 A", "Visit 6 B",
    "Visit 7 A", "Visit 7 B", "Visit 8 A", "Visit 8 B", "Visit 9 A", "Visit 9 B", "Visit 10 A", "Visit 10 B", "Visit 11 A", "Visit 11 B", "Visit 12 A", "Visit 12 B", "Visit 13 A", "Visit 13 B"};
static const Row warps[] = {
    {"Floor", "Select a tower floor with Left and Right, then press Enter. The Saturn ruleset has 21 floors." NO_SAVE, &warp_to, WARP_NUMBER, 0, WARP_FLOORS - 1, 1},
    {"Floor Exit", "Moves you next to the exit of the current floor.", 0, WARP, WARP_LIGHT},
    {"Coffin Man", "Warps to the entrance of the training dungeon." NO_SAVE, 0, WARP, WARP_COFFIN},
    {"Training Dungeon", "Select a dungeon floor with Left and Right, then press Enter. Saturn rewards are on floors 4, 7 and 10." NO_SAVE, &warp_below, WARP_NUMBER, 1, 10, 1},
    {"Hungones", "Walk under the Hungones to wake it, then step back." NO_SAVE, 0, WARP, WARP_HUNGONES},
    {"Fans", "Spinning fans on floor 16." NO_SAVE, 0, WARP, WARP_SQUARES},
    {"Brother", "Warps to one of the Brother's scenes on floor 1. Walk forward to start it." NO_SAVE, &brother, WARP_NAMED, 0, 27, 1, brothers},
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
typedef struct { const char *name; const Row *rows; int count; } Page;
static const Page sections[SECTIONS] = {
#define ROWS_OF(name, rows) {name, rows, sizeof rows / sizeof *rows}
    ROWS_OF("Gameplay", gameplay), ROWS_OF("Language", language), ROWS_OF("Display", display), ROWS_OF("Graphics", graphics), ROWS_OF("Effects", effects), ROWS_OF("Audio", audio),
    ROWS_OF("Controls", handling), ROWS_OF("Keybinds", controls), ROWS_OF("System", computer), ROWS_OF("Warp", warps), ROWS_OF("Cheats", cheats),
};

/* ---- the setup of the first start: the same menu with other pages ---- */

enum { CARDS_PRESET, CARDS_GRAPHICS, CARDS_CONTROLS };
static const char *const looks[] = {"Original", "Enhanced"};
static const char *const card_helps[][6] = {
    {"Best for a first playthrough. Sharp picture, widescreen and modern controls, without added effects.", "Turns on every enhancement, including effects, vertical look, voice acting and cut items. Voices require the PS2 disc.",
        "PS1 lighting, movies and interface, with a sharp picture and modern controls.", "Saturn lighting and grates. Its ruleset, movies and movie audio require the Saturn disc.",
        "Official translation, voice acting and the PS2 version's interface. Requires the PS2 disc.", ""},
    {"Original 240p, 16:10, 20 to 30 FPS.", "High resolution, widescreen and high FPS."},
    {"PS1 button layout without a mouse or free camera.", "Mouse look and dual analog sticks.", "Choose a control scheme."},
};
static Row setup_discs[] = {
    {"Welcome! Sephirah reads the game from your own disc images.", "", 0, HEADING},
    {"PS1 Disc", "PS1 disc image, Japanese or with fan patch 1.0.2 applied. Disc images near the program are found automatically.", 0, GAME_DISC},
    {"", "", 0, ENGLISH_DISC, 1},               /* patch_row() */
    {"Saturn Disc", "Track 1 (.bin) of the Japanese Saturn disc.", 0, ENGLISH_DISC, 3},
    {"Saturn Fan Patch", "Fan translation patch for the Saturn disc (.xdelta), or Track 1 (.bin) of a disc with it applied.", 0, ENGLISH_DISC, 5},
    {"PS2 Disc", "Disc image (.iso) of the PS2 version, US or Japanese. Both can be set.", 0, ENGLISH_DISC, 2},
    {"Next", "Goes to the next page.", 0, NEXT},
};
/* Beside a Japanese disc it is the patch that adds something, beside a patched one the Japanese one. */
static void patch_row(void) {
    static const Row either[2] = {{"Fan Patch", "Fan translation patch 1.0.2 (.xdelta), or Track 1 (.bin) of a disc with it applied.", 0, ENGLISH_DISC, 1},
        {"Japanese Disc", "Track 1 (.bin) of the original PS1 disc.", 0, ENGLISH_DISC, 4}};
    setup_discs[2] = either[host_game_disc() == 2];
}
static const char *const disc_adds[] = {"Required. Japanese (SLPM-86341) or fan-patched.", "Fan-translated dialogue, for a Japanese PS1 Disc.", "US: official dialogue, English voices. Japanese: Japanese voices.",
    "Saturn ruleset, dialogue, movies and movie audio.", "Movies without built-in text, for a patched PS1 Disc.",
    "Fan-translated subtitles and dialogue of the Saturn version."};
static Row setup_graphics[12], setup_controls[12], setup_presets[12];       /* exactly as many as setup_rows makes: an empty one could be chosen */
static const Row setup_finish[] = {
    {"Setup complete.", "", 0, HEADING},
    {"F1, or both sticks pressed in: Settings", "", 0, HEADING},
    {"F11 or Alt+Enter: Fullscreen", "", 0, HEADING},
    {"Enter or the Start button: Skip Movie", "", 0, HEADING},
    {"", "", 0, HEADING},
    {"With a Saturn disc, each new game asks for its ruleset.", "", 0, HEADING},
    {"This setup can be opened again under System.", "", 0, HEADING},
    {"", "", 0, HEADING},
    {"Check for Updates", "Checks GitHub for a new version at launch.", &settings.updates, SWITCH, 0, 1, 1, on_off},
    {"Start Game", "Saves these settings and starts the game.", 0, FINISH},
};
enum { STEPS = 5 };
static const Page steps[STEPS] = {ROWS_OF("Discs", setup_discs), ROWS_OF("Presets", setup_presets), ROWS_OF("Graphics", setup_graphics), ROWS_OF("Controls", setup_controls), ROWS_OF("Finish", setup_finish)};

static int column;                              /* of the keys: 0 = keyboard and mouse, 1 = controller */
static int setup;                               /* it is the setup of the first start that is open */
static int open, section, row, first, in_rows, waiting, sure, mouse_x, mouse_y;     /* waiting: for a key or button for this row; sure: asks once more */
static unsigned held_before = ~0u, held_since;
static float scale, off_x, off_y;

/* A question before anything goes on: its answers one under the other. */
static struct { const char *title; const unsigned *names, *helps; int count, at; } ask;      /* (pointers of the game's side: low.h) */
int menu_open(void) { return open; }
int menu_in_setup(void) { return setup; }

static int (*ask_over)(void);
static Uint64 ask_deaf;
void menu_ask_deaf(int ms) { ask_deaf = SDL_GetTicks() + ms; }
void menu_ask_while(int (*over)(void)) { ask_over = over; }

EITHER_SIDE extern void ask_wait(void);                     /* port/sdk/rules.c: pictures go on, and with them this menu */
EITHER_SIDE int menu_ask(const char *title, const unsigned *names, const unsigned *helps, int count) {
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


/* The menu of the game's own pause (port/sdk/language.c asks once a frame). The settings come in its place and it comes back after them. */
static int pausing, pause_answer;
int menu_live(void) { return open && pausing; }
EITHER_SIDE void menu_quit(void);
static void pause_end(int answer) {
    pause_answer = answer;
    pausing = ask.count = 0;
    menu_toggle();
    controls_let_go();
}
EITHER_SIDE int menu_pause(int over) {
    static const char *const say[] = {"Resume", "Settings", "Return to Title", "Quit Game"}, *const more[] = {"", "", "Unsaved progress is lost.", "Unsaved progress is lost."};
    static unsigned names[4], helps[4];
    static int at;
    int i, answer = pause_answer;
    if (over && pausing) {                      /* the console's own buttons for it */
        pause_end(PAUSE_RESUME);
        answer = PAUSE_RESUME;
    }
    pause_answer = PAUSE_ON;
    if (open) {
        return PAUSE_ON;
    }
    if (answer == PAUSE_SETTINGS) {
        at = 1;
        menu_toggle();
        return PAUSE_ON;
    }
    if (answer == PAUSE_QUIT) {
        menu_quit();
    }
    if (answer != PAUSE_ON) {
        at = 0;
        return answer;
    }
    for (i = 0; i < 4; i++) {
        names[i] = NARROW(say[i]);
        helps[i] = NARROW(more[i]);
    }
    ask.title = 0;
    ask.names = names;
    ask.helps = helps;
    ask.count = 4;
    ask.at = at;
    menu_toggle();
    pausing = 1;
    return PAUSE_ON;
}

static void setup_rows(void), cards_set(int which, int k);
void menu_setup(int new) {                       /* new: nothing has ever been chosen */
    menu_toggle();
    setup_rows();
    if (new) {
        cards_set(CARDS_PRESET, 0);
    }
    setup = in_rows = 1;
    section = first = 0;
    row = 1;
}

void menu_toggle(void) {
    int i, to = 0;
    if (setup) {                                /* it ends with its last page */
        return;
    }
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

EITHER_SIDE void menu_open_keys(void) {
    if (open || setup) {
        return;
    }
    menu_toggle();
    section = CONTROLS;
    row = in_rows = 1;
    first = column = 0;
}

static const Page *page(void) { return setup ? &steps[section] : &sections[section]; }
static int pages(void) { return setup ? STEPS : settings.debug ? SECTIONS : SECTIONS - 2; }      /* Warp and Cheats are for tests: debug=1 in sephirah.ini */
static const Row *now(void) { return &page()->rows[row]; }
static int is_keys(void) { return !setup && section == CONTROLS; }
static int top(void) { return setup ? 12 : is_keys() ? 32 : 15; }       /* the keys' page has a line above */
static int fit(void) { return setup ? 99 : is_keys() ? 9 : 10; }
static int step_of(const Row *r) { return !setup ? STEP : r->kind == CARDS ? 26 : r->kind == GAME_DISC || r->kind == ENGLISH_DISC ? 32 : 16; }
static int row_at(int n) {                      /* where it is, from the top */
    int i, y = top();
    for (i = first; i < n; i++) {
        y += step_of(&page()->rows[i]);
    }
    return y;
}

/* What a preset sets: everything but what belongs to the player and the computer (discs, language, window, volumes, brightness, sensitivity, vibration, keybinds).
 * In the order of presets[]. PS1, Saturn and PS2 are like the first one wherever their version has nothing of its own. */
enum { PRESETS = 5 };
typedef struct { int *at, is[PRESETS]; } Part;
static const Part parts[] = {
    /* the version */
    {&settings.ruleset, {0, 0, 0, 1, 0}}, {&settings.saturn_light, {1, 1, 0, 1, 0}}, {&settings.grates, {0, 0, 0, 1, 0}}, {&settings.saturn_films, {0, 0, 0, 1, 0}}, {&settings.film_sound, {1, 1, 0, 1, 1}},
    {&settings.dialogue, {1, 2, 1, 1, 2}}, {&settings.voices, {0, 1, 0, 0, 1}}, {&settings.known_color, {0, 0, 0, 0, 1}}, {&settings.cubits, {0, 0, 0, 0, 1}}, {&settings.map_live, {1, 1, 0, 0, 1}},
    {&settings.item_icons, {0, 1, 0, 0, 1}}, {&settings.cut_items, {0, 1, 0, 0, 0}},
    /* the picture */
    {&settings.new_picture, {1, 1, 1, 1, 1}}, {&settings.aspect, {0, 0, 0, 0, 0}}, {&settings.resolution, {0, 0, 0, 0, 0}}, {&settings.view, {53, 70, 53, 53, 53}}, {&settings.motion, {1, 1, 1, 1, 1}}, {&settings.hud_corner, {1, 1, 0, 0, 1}},
    {&settings.samples, {4, 8, 4, 4, 4}}, {&settings.finer, {4, 16, 4, 4, 4}}, {&settings.depth, {1, 1, 1, 1, 1}}, {&settings.geometry, {1, 1, 1, 1, 1}}, {&settings.reach, {2, 2, 1, 2, 1}}, {&settings.fog, {100, 100, 100, 100, 100}},
    {&settings.smooth_pictures, {0, 0, 0, 0, 0}}, {&settings.smooth, {0, 0, 0, 0, 0}}, {&settings.film_filter, {1, 1, 1, 1, 1}}, {&settings.film_contrast, {1, 1, 1, 1, 1}},
    {&settings.corners, {0, 60, 0, 0, 0}}, {&settings.deeper, {0, 0, 0, 0, 0}}, {&settings.edges, {0, 60, 0, 0, 35}}, {&settings.grain, {0, 15, 0, 0, 15}}, {&settings.colors_apart, {0, 45, 0, 0, 0}},
    {&settings.television, {0, 0, 0, 0, 0}}, {&settings.bob, {0, 0, 0, 0, 0}},
    /* how it plays */
    {&settings.modern, {1, 1, 1, 1, 1}}, {&settings.look, {0, 1, 0, 0, 0}}, {&settings.quick_throw, {0, 1, 0, 0, 0}}, {&settings.menu_memory, {1, 1, 1, 1, 1}}, {&settings.skip_films, {1, 1, 1, 1, 1}},
    {&settings.old_suspends, {0, 0, 0, 0, 0}}, {&settings.fixes, {1, 1, 1, 1, 1}}, {&settings.diagonal, {1, 1, 1, 1, 1}}, {&settings.missable, {1, 1, 1, 1, 1}}, {&settings.film_words, {1, 1, 1, 1, 1}},
};
/* The setup's page of the graphics: as on the console, or not. */
static const Part look_parts[] = {{&settings.new_picture, {0, 1}}, {&settings.aspect, {1, 0}}, {&settings.resolution, {1, 0}}, {&settings.motion, {0, 1}}, {&settings.hud_corner, {0, 1}}, {&settings.samples, {1, 4}}, {&settings.finer, {1, 4}},
    {&settings.depth, {0, 1}}, {&settings.geometry, {0, 1}}, {&settings.reach, {0, 1}}, {&settings.view, {53, 53}}, {&settings.corners, {0, 0}}, {&settings.deeper, {0, 0}}, {&settings.edges, {0, 0}}, {&settings.grain, {0, 0}},
    {&settings.colors_apart, {0, 0}}, {&settings.film_filter, {0, 1}}, {&settings.film_contrast, {0, 1}}};
#define COUNT(a) (int)(sizeof (a) / sizeof *(a))

static int part_is(const Part *p, int k) {
    if (p->at == &settings.dialogue && p->is[k] == 1 && !dialogue_have(1) && dialogue_have(2)) {
        return 2;                               /* better than Japanese */
    }
    if (p->at == &settings.dialogue && p->is[k] == 2 && !dialogue_have(2) && dialogue_have(1)) {
        return 1;
    }
    if (p->at == &settings.voices && p->is[k] == 1 && !dialogue_have(2) && dialogue_have(6)) {
        return 2;
    }
    if (p == look_parts && !k) {
        return settings.saturn_light;           /* only the new renderer has that light; at 240p it looks nearly the same */
    }
    if (p->at == &settings.reach && p >= look_parts && p < look_parts + COUNT(look_parts) && k) {
        return settings.saturn_light ? 2 : 1;   /* the PlayStation's light shows nothing beyond the fog */
    }
    return p->is[k];
}

/* (Discs come and go: what a preset would have with all of them is right too.) */
static int part_fits(const Part *p, int k) { return *p->at == p->is[k] || *p->at == part_is(p, k); }

static int parts_are(const Part *p, int count, int kinds) {     /* kinds = none of them */
    int i, k;
    for (k = 0; k < kinds; k++) {
        for (i = 0; i < count && part_fits(&p[i], k); i++) {
        }
        if (i == count) {
            return k;
        }
    }
    return kinds;
}

static int swapped;                             /* Swap Accept/Cancel with the modern controls; the PlayStation's are always so at first */
static void swap_follow(void) { settings.swap_accept = !settings.modern || swapped; }
static void parts_set(const Part *p, int count, int k) {
    int i, was = settings.modern;
    swapped = was ? settings.swap_accept : swapped;
    for (i = 0; i < count; i++) {
        *p[i].at = part_is(&p[i], k);
    }
    if (settings.modern != was) {
        swap_follow();
        settings_default_controls();
    }
}

static int preset_is(void) { return parts_are(parts, COUNT(parts), PRESETS); }
static int cards_are(int which) { return which == CARDS_PRESET ? preset_is() : which == CARDS_GRAPHICS ? settings.new_picture && settings.resolution != 1 : settings.modern; }
static int cards_count(int which) { return which == CARDS_PRESET ? PRESETS + (preset_is() == PRESETS) : 2; }        /* "Custom" is there while it is so */
static int is_preset(const Row *r) { return r->kind == PRESET || r->kind == CARDS && r->low == CARDS_PRESET; }

static void scheme_set(int modern) {
    static int looked = 1;                      /* only the modern controls can look up and down; back to them it is as it was */
    if (settings.modern) {
        looked = settings.look;
        swapped = settings.swap_accept;
    }
    settings.modern = modern;
    settings.look = modern && looked;
    swap_follow();
    settings_default_controls();
}

static void cards_set(int which, int k) {
    if (which == CARDS_PRESET) {
        parts_set(parts, COUNT(parts), k);
    } else if (which == CARDS_GRAPHICS) {
        static int before[COUNT(look_parts)];   /* back from the original picture everything is as it was */
        int i;
        if (cards_are(which) == k) {
            return;
        }
        for (i = 0; i < COUNT(look_parts) && !k; i++) {
            before[i] = *look_parts[i].at;
        }
        parts_set(look_parts, COUNT(look_parts), k);
        for (i = 0; i < COUNT(look_parts) && k && before[4]; i++) {     /* (samples are never 0) */
            *look_parts[i].at = before[i];
        }
    } else if (settings.modern != k) {
        scheme_set(k);
    }
}

/* A preset would take away what the player has set: that has to be asked for twice. */
static int must_ask(const Row *r) {
    if (!is_preset(r) || preset_is() < PRESETS || sure) {
        sure = 0;
        return 0;
    }
    sure = 1;
    return 1;
}

static const char *card_name(int which, int k) { return which == CARDS_PRESET ? presets[k] : which == CARDS_GRAPHICS ? looks[k] : ways[k]; }

/* Where a card begins: each is as wide as its name needs, and all of them together fill the line. */
static int card_at(int which, int k) {
    int i, n = cards_count(which), all = 0, before = 0;
    for (i = 0; i < n; i++) {
        all += pixel_wide(card_name(which, i));
        before += i < k ? pixel_wide(card_name(which, i)) : 0;
    }
    return CARD_LEFT + (n == 2 ? k * CARD_ROOM / 2 : k * (CARD_ROOM - all) / n + before);
}

/* Does this choice need a disc that is not there? */
static int needs_disc(const Row *r) {
    const int *at = r->at;
    if (r->kind == HEADING || !at || !*at) {
        return 0;
    }
    return (at == &settings.ruleset || at == &settings.saturn_films || at == &settings.film_sound) && !dialogue_have(3) || (at == &settings.voices && *at == 1 || at == &settings.dialogue && *at == 2) && !dialogue_have(2)
           || at == &settings.voices && *at == 2 && !dialogue_have(6)
           || at == &settings.dialogue && *at == 1 && !dialogue_have(1);
}

static void setup_rows(void) {
    static const Row cards[3] = {{"", "", 0, CARDS, CARDS_PRESET}, {"", "", 0, CARDS, CARDS_GRAPHICS}, {"", "", 0, CARDS, CARDS_CONTROLS}};
    static const int *const graphics_at[] = {&settings.fullscreen, &settings.aspect, &settings.resolution, &settings.view, &settings.motion, &settings.samples, &settings.reach, &settings.corners, &settings.edges, &settings.grain},
        *const preset_at[] = {&settings.ruleset, &settings.saturn_light, &settings.grates, &settings.saturn_films, &settings.film_sound, &settings.dialogue, &settings.voices, &settings.known_color, &settings.cubits, &settings.map_live},
        *const control_at[] = {&settings.look, &settings.mouse_speed, &settings.mouse_invert, &settings.stick_speed};
    static const struct { const int *const *at; int count, kind; Row *to; } made[] = {{graphics_at, COUNT(graphics_at), CARDS_GRAPHICS, setup_graphics}, {preset_at, COUNT(preset_at), CARDS_PRESET, setup_presets},
        {control_at, COUNT(control_at), CARDS_CONTROLS, setup_controls}};
    static const int keys[] = {ATTACK, ITEMS, MAP, ACCEPT, CANCEL};      /* as many as the page has room for */
    int i, k, n, m;
    for (i = 0; i < COUNT(made); i++) {
        Row *to = made[i].to;
        *to++ = cards[made[i].kind];
        for (k = 0; k < made[i].count; k++) {   /* the rows of the ordinary pages */
            for (n = 0; n < SECTIONS; n++) {
                for (m = 0; m < sections[n].count; m++) {
                    if (sections[n].rows[m].at == made[i].at[k]) {
                        *to++ = sections[n].rows[m];
                    }
                }
            }
        }
        if (made[i].kind == CARDS_CONTROLS) {
            *to++ = (Row){"Keybinds", "", 0, HEADING, 1};
            for (k = 0; k < COUNT(keys); k++) {
                *to++ = (Row){action_names[keys[k]], "Enter: rebind. Delete: clear. All keybinds are in the settings menu.", 0, KEY, keys[k]};
            }
        }
        *to = setup_discs[COUNT(setup_discs) - 1];
    }
}

static void change(const Row *r, int by, int round) {
    int i, n = sizeof windows / sizeof *windows, classic = setup && cards_are(CARDS_GRAPHICS) == 0;
    if (r->at == &settings.english && disc_is_patched()) {
        return;                                 /* there is no Japanese on it */
    }
    if (r->kind == SWITCH || r->kind == OTHER_KEYS) {
        if (r->kind == OTHER_KEYS) {
            scheme_set(!settings.modern);
        } else {
            *r->at = !*r->at;
        }
        if (r->at == &settings.look && !settings.modern) {
            settings.look = 0;
        }
        if (r->at == &settings.swap_accept) {
            settings_swap_accept();
        }
    } else if (r->kind == PERCENT || r->kind == WARP_NUMBER || r->kind == WARP_NAMED) {
        *r->at += by * r->step;
        *r->at = *r->at < r->low ? r->low : *r->at > r->high ? r->high : *r->at;
    } else if (r->kind == PRESET || r->kind == CARDS) {
        int which = r->kind == PRESET ? CARDS_PRESET : r->low, is = cards_are(which);
        if (must_ask(r)) {
            return;
        }
        n = which == CARDS_PRESET ? PRESETS : 2;
        i = is == n ? by > 0 ? 0 : n - 1 : is + by;
        cards_set(which, i < 0 ? 0 : i >= n ? round ? 0 : n - 1 : i);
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
    if (classic && r->at == &settings.saturn_light) {
        settings.new_picture = settings.saturn_light;
    }
    video_apply();
}

/* the last line of the title's menu (port/sdk/pointer.c) */
EITHER_SIDE void menu_quit(void) {
    settings_save();
    host_end(0);
}

/* Where a page begins: on the setup's last one "Start Game", although something stands above it. */
static int row_first(void) { return setup && section == STEPS - 1 ? page()->count - 1 : 0; }
static void settle(int by);
static void choose(void) {
    const Row *r = now();
    if (r->kind == KEY) {
        waiting = 1;
    } else if (r->kind == AGAIN_KEYS) {
        settings_default_controls();
    } else if (r->kind == WARP || r->kind == WARP_NUMBER || r->kind == WARP_NAMED) {
        if (controls_stage() && r->kind == WARP_NAMED) {
            warp_ask(r->at == &give ? CHEAT_THINGS : r->at == &brother ? WARP_BROTHER : WARP_STORY, *r->at);
            menu_toggle();
        } else if (controls_stage()) {
            warp_ask(r->kind == WARP ? r->low : WARP_FLOOR, r->at == &warp_below ? 300 + warp_below : warp_to);
            menu_toggle();
        }
    } else if (r->kind == GAME_DISC || r->kind == ENGLISH_DISC) {
        int was = preset_is();
        if (r->kind == GAME_DISC) {
            host_choose_game();
        } else {
            host_choose_other(r->low);
        }
        if (was < PRESETS) {                          /* the same preset can mean another translation now */
            cards_set(CARDS_PRESET, was);
        }
    } else if (r->kind == NEXT || (r->kind == FINISH && !host_game_disc())) {
        section = r->kind == NEXT ? section + 1 : 0;            /* without a disc there is nothing to start */
        row = row_first();
        settle(1);
    } else if (r->kind == FINISH) {
        setup = 0;
        section = row = first = in_rows = 0;
        menu_toggle();
    } else if (r->kind == QUIT || r->kind == OTHER_DISC || r->kind == SETUP_AGAIN) {
        if (!sure) {
            sure = 1;
            return;
        }
        settings_save();
        if (r->kind == QUIT) {
            host_end(0);
        }
        host_again(r->kind == SETUP_AGAIN);
    } else if (r->kind != PERCENT) {
        change(r, 1, 1);
    }
}

/* The headings between the rows cannot be chosen. by: where to go on from one. */
static void settle(int by) {
    int n = page()->count;
    while (now()->kind == HEADING) {
        row = (row + (by < 0 ? n - 1 : 1)) % n;
    }
    first = row < first ? row : row >= first + fit() ? row - fit() + 1 : first;
    first -= first == row && row && page()->rows[row - 1].kind == HEADING;
}

/* What a sound is made for when it changes: where one is, and the value there. */
typedef struct { int at[7]; } Place;
static Place place_now(void) {
    const Row *r = now();
    int is = is_preset(r) ? preset_is() : r->kind == CARDS ? cards_are(r->low) : r->at ? *r->at : 0;
    return (Place){{ask.count, ask.at, section, row, in_rows, column, is}};
}
static void sound_if_moved(Place was) {
    Place is = place_now();
    if (memcmp(&was, &is, sizeof is)) {
        menu_sound(SOUND_MOVE);
    }
}

/* F1, both sticks, Start */
void menu_key(void) {
    if (pausing) {
        menu_sound(SOUND_OK);
        pause_end(PAUSE_SETTINGS);
        return;
    }
    int was = open;
    menu_toggle();
    if (open != was) {
        menu_sound(open ? SOUND_OPEN : SOUND_BACK);
    }
}

static void go(int x, int y) {
    if (ask.count) {
        sure = y ? 0 : sure;
        ask.at = (ask.at + y + ask.count) % ask.count;
        return;
    }
    if (!x || !in_rows || !is_preset(now())) {
        sure = 0;
    }
    if (y && !in_rows) {
        section = (section + y + pages()) % pages();
        first = 0;
        row = row_first();
    } else if (y) {
        row = (row + y + page()->count) % page()->count;
        settle(y);
    } else if (!in_rows) {
        in_rows = x > 0;
    } else if (now()->kind == KEY && column != (x > 0)) {
        column = x > 0;
        return;
    } else if (now()->kind == KEY && x > 0) {
        return;
    } else if (now()->at || now()->kind == CARDS) {
        change(now(), x, 0);
    } else if (x < 0) {
        in_rows = 0;
    }
    settle(1);
}

static void move(int x, int y) {
    Place was = place_now();
    go(x, y);
    sound_if_moved(was);
}

/* The row does what it is there for. */
static void press(void) {
    const Row *r = now();
    int warps = r->kind == WARP || r->kind == WARP_NUMBER || r->kind == WARP_NAMED;
    if (r->kind != PERCENT && !(warps && !controls_stage()) && !(r->at == &settings.english && disc_is_patched())) {
        menu_sound(SOUND_OK);                   /* (first: what it does can take a while, or end the program) */
    }
    choose();
}

static void ok(void) {
    if (ask.count) {
        if (SDL_GetTicks() < ask_deaf) {
            return;
        }
        if (pausing && ask.at == 0) {           /* (the game itself has a sound for it) */
            pause_end(PAUSE_RESUME);
            return;
        }
        menu_sound(SOUND_OK);
        if (pausing && ask.at > 1 && !sure) {
            sure = 1;
        } else if (pausing) {
            pause_end(PAUSE_RESUME + ask.at);
        }
        if (pausing || !ask.count) {
            return;
        }
        ask.count = 0;
        menu_toggle();
        return;
    }
    if (!in_rows) {
        menu_sound(SOUND_OK);
        in_rows = 1;
        settle(1);
    } else {
        press();
    }
}

static void back(void) {
    if (pausing && sure) {
        menu_sound(SOUND_BACK);
        sure = 0;
        return;
    }
    if (pausing) {
        pause_end(PAUSE_RESUME);
        return;
    }
    if (ask.count) {
        return;
    }
    if (!setup || sure || in_rows || section) {
        menu_sound(SOUND_BACK);
    }
    if (sure) {
        sure = 0;
    } else if (in_rows) {
        in_rows = 0;
    } else if (setup && section) {
        section--;
        row = 0;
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
    menu_sound(value < 0 ? SOUND_BACK : SOUND_OK);
}

/* no key after all */
static void bind_not(void) {
    waiting = 0;
    menu_sound(SOUND_BACK);
}

static int inside(float x, float y, float w, float h) { return mouse_x >= x && mouse_x < x + w && mouse_y >= y && mouse_y < y + h; }

static int ask_left(void) { return pausing ? 170 : ASK_LEFT; }
static void point(int click) {
    int i;
    for (i = 0; i < ask.count; i++) {
        if (inside(ask_left(), ASK_TOP + 9 + i * STEP, WIDE - 2 * ask_left(), STEP)) {
            sure = ask.at == i ? sure : 0;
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
    for (i = 0; i < pages(); i++) {
        if (click && inside(SIDE_X, SIDE + i * SIDE_STEP, SIDE_WIDE, SIDE_STEP)) {
            menu_sound(SOUND_OK);
            section = i;
            first = in_rows = sure = 0;
            row = row_first();
            waiting = 0;
            if (setup) {
                in_rows = 1;
                settle(1);
            }
            return;
        }
    }
    for (i = 0; i < fit() && first + i < page()->count; i++) {
        if (inside(LEFT, row_at(first + i), WIDE - LEFT - 6, step_of(&page()->rows[first + i]))) {
            if (page()->rows[first + i].kind == HEADING) {
                return;
            }
            sure = row == first + i ? sure : 0;
            row = first + i;
            in_rows = 1;
            column = now()->kind == KEY ? mouse_x >= KEYS_PAD - 6 : column;
            if (click && now()->kind == CARDS) {
                int n = cards_count(now()->low), k = n;
                while (k && mouse_x < card_at(now()->low, k)) {
                    k--;
                }
                if (mouse_x >= CARD_LEFT && k < (now()->low == CARDS_PRESET ? PRESETS : n) && !must_ask(now())) {
                    cards_set(now()->low, k);
                    video_apply();
                }
            } else if (click && now()->kind == PERCENT) {
                const Row *r = now();
                int v = mouse_x < VALUE ? 0 : (mouse_x - VALUE) * (r->high - r->low) / BAR;
                if (mouse_x < VALUE - 8) {
                    return;                     /* its name, not the bar */
                }
                v = r->low + (v + r->step / 2) / r->step * r->step;
                *r->at = v > r->high ? r->high : v;
                video_apply();
            } else if (click) {
                press();
            }
            return;
        }
    }
}

static void pointed(int click) {
    Place was = place_now(), is;
    int kind;
    point(click);
    is = place_now();
    kind = now()->kind;
    if (!click || (in_rows && is.at[2] == was.at[2] && (kind == PERCENT || kind == CARDS))) {       /* (other clicks have a sound of their own) */
        sound_if_moved(was);
    }
}

void menu_scroll(int by) {
    int most = page()->count - fit(), was = first;
    Place before = place_now();
    if (!by || !open || waiting) {
        return;
    }
    if (ask.count) {
        move(0, by < 0 ? -1 : 1);
        return;
    }
    first += by;                                /* a list that is longer than there is room moves; the choice is what lies under the pointer then */
    first = first > most ? most : first;
    first = first < 0 ? 0 : first;
    if (first != was) {
        sure = 0;
        row = row < first ? first : row >= first + fit() ? first + fit() - 1 : row;
        row += now()->kind == HEADING ? row > first ? -1 : 1 : 0;
        if (inside(LEFT, top(), WIDE - LEFT - 6, fit() * STEP)) {
            point(0);
        }
        sound_if_moved(before);
    }
}

int menu_event(const SDL_Event *e) {
    if (e->type == SDL_EVENT_KEY_DOWN && e->key.scancode == SDL_SCANCODE_F1 && !e->key.repeat) {
        if ((!ask.count || pausing) && !setup) {
            menu_key();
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
                bind_not();
            } else if (k == SDL_SCANCODE_DELETE) {
                bind(-1);
            } else if (!e->key.repeat && k != SDL_SCANCODE_F11 && !column) {
                bind(k);
            }
            return 1;
        }
        if (pausing && !e->key.repeat && k != SDL_SCANCODE_RETURN && k != SDL_SCANCODE_SPACE && (k == settings.binds[PAUSE][0] || k == settings.binds[PAUSE][1])) {
            back();                             /* the key that made it */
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
        case SDL_SCANCODE_ESCAPE: case SDL_SCANCODE_BACKSPACE:
            if (!pausing || !e->key.repeat) {
                back();
            }
            break;
        default: return 0;
        }
        return 1;
    }
    if (waiting && e->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
        if (column) {
            bind(e->gbutton.button);
        } else {                                /* a key is wanted, and somebody has only the controller in hand */
            bind_not();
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
                bind_not();
            } else if (e->button.button <= 5) {
                bind(MOUSE_FIRST + e->button.button);
            }
        } else {
            pointed(e->type == SDL_EVENT_MOUSE_BUTTON_DOWN);
        }
        return 1;
    }
    if (e->type == SDL_EVENT_MOUSE_WHEEL && waiting && !column && now()->low < FIRST_IN_MENUS && (e->wheel.y >= 1 || e->wheel.y <= -1)) {
        bind(e->wheel.y > 0 ? WHEEL_UP : WHEEL_DOWN);
        return 1;
    }
    if (e->type == SDL_EVENT_MOUSE_WHEEL && !waiting) {
        menu_scroll(-(int)e->wheel.y);
        return 1;
    }
    return 0;
}

/* SDL's own buttons, a bit each, so that the menu works whatever the player has made of the others. Once a picture. */
void menu_buttons(unsigned held) {
    unsigned new = held & ~held_before;
    const unsigned ways = 1 << SDL_GAMEPAD_BUTTON_DPAD_UP | 1 << SDL_GAMEPAD_BUTTON_DPAD_DOWN | 1 << SDL_GAMEPAD_BUTTON_DPAD_LEFT | 1 << SDL_GAMEPAD_BUTTON_DPAD_RIGHT;
    if (ask.count && ask_over && ask_over()) {
        ask.count = 0;
        menu_toggle();
        return;
    }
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
    } else if (new & 1 << (settings.swap_accept ? SDL_GAMEPAD_BUTTON_EAST : SDL_GAMEPAD_BUTTON_SOUTH)) {
        ok();
    } else if (new & 1 << (settings.swap_accept ? SDL_GAMEPAD_BUTTON_SOUTH : SDL_GAMEPAD_BUTTON_EAST)) {
        back();
    } else if (new & 1 << SDL_GAMEPAD_BUTTON_START) {
        if (pausing) {
            sure = 0;
            back();
        } else if (ask.count) {
            ok();
        } else {
            menu_key();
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
    const char *help = WIDEN(const char *, ask.helps[ask.at]);
    int i, left = ask_left();
    if (ask.title) {
        pixel_frame(ASK_LEFT, ASK_TOP - 34, ASK_WIDE, 30);
        pixel_text(ASK_LEFT + 14, ASK_TOP - 27, ask.title, PIXEL_WHITE);
    }
    pixel_frame(left, ASK_TOP, WIDE - 2 * left, 18 + ask.count * STEP);
    for (i = 0; i < ask.count; i++) {
        pixel_text(left + 14, ASK_TOP + 9 + i * STEP, WIDEN(const char *, ask.names[i]), i == ask.at ? PIXEL_RED : PIXEL_WHITE);
    }
    if (!*help) {
        return;
    }
    pixel_frame(ASK_LEFT, ASK_TOP + 22 + ask.count * STEP, ASK_WIDE, pausing ? 32 : 62);
    text_in_lines(ASK_LEFT + 14, ASK_TOP + 31 + ask.count * STEP, ASK_WIDE - 26, sure ? "Press again to confirm. Unsaved progress is lost." : help, sure ? PIXEL_RED : PIXEL_WHITE);
}

static void cards_draw(const Row *r, int y, int is) {
    int n = cards_count(r->low), at = cards_are(r->low), i, k;
    for (i = 0; i < n; i++) {
        const char *name = card_name(r->low, i);
        int x = card_at(r->low, i), w = card_at(r->low, i + 1) - x - 4;
        unsigned edge = i == at ? is ? PIXEL_RED : PIXEL_WHITE : 0x524273ff;
        pixel_box(x, y, w, 21, i == at ? 0x3a2c50ff : 0x15121cff);
        for (k = 0; k < 2; k++) {
            pixel_box(x, y + k * 20, w, 1, edge);
            pixel_box(x + k * (w - 1), y, 1, 21, edge);
        }
        pixel_text(x + (w - pixel_wide(name)) / 2, y + 3, name, i == at ? is ? PIXEL_RED : PIXEL_WHITE : is ? PIXEL_WHITE : PIXEL_GREY);
    }
}

static int loses(void) { return in_rows && is_preset(now()) && preset_is() == PRESETS; }
static const char *help_now(void) {
    if (loses()) {
        return sure ? "Press again to confirm. Your current settings will be lost." : "Changing the preset will lose your current settings.";
    }
    return is_preset(now()) ? card_helps[CARDS_PRESET][preset_is()] : now()->kind == CARDS ? card_helps[now()->low][cards_are(now()->low)] : now()->help;
}

static void row_draw(const Row *r, int y, int is) {
    unsigned color = is ? PIXEL_RED : PIXEL_WHITE;
    char say[80];
    const char *value = say;
    if (r->kind == CARDS) {
        cards_draw(r, y, is);
        return;
    }
    pixel_text(r->kind == HEADING ? NAME - 4 : NAME, y, r->name, r->kind == HEADING ? PIXEL_GREY : color);
    *say = 0;
    if (r->kind == SWITCH || r->kind == NAMED || r->kind == OTHER_KEYS) {
        value = r->names[r->at == &settings.english && disc_is_patched() ? 1 : *r->at];
    } else if (r->kind == PRESET) {
        value = is && sure ? "Press again to confirm" : presets[preset_is()];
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
        if (r->low) {                           /* the setup's keys */
            pixel_text(KEYS, y, "Keyboard / Mouse", PIXEL_GREY);
            pixel_text(KEYS_PAD, y, "Controller", PIXEL_GREY);
        }
        return;
    } else if (r->kind == ENGLISH_DISC || r->kind == GAME_DISC) {
        int game = setup ? host_game_disc() : 0, have = r->kind == GAME_DISC ? game : (dialogue_have(r->low) || r->low == 2 && dialogue_have(6)) && (!setup || game || r->low != 4);
        value = r->kind == GAME_DISC ? game == 2 ? "Fan Patch" : game ? "Japanese" : "Not Set" : have && r->low == 2 ? !dialogue_have(6) ? "US" : dialogue_have(2) ? "US, Japanese" : "Japanese" : have ? "Found" : "Not Set";
        color = is || have ? color : PIXEL_GREY;
        if (setup) {
            pixel_text(NAME + 8, y + 14, disc_adds[r->kind == GAME_DISC ? 0 : r->low], PIXEL_GREY);
        }
    } else if (is && sure) {
        value = "Press again to confirm";
    }
    pixel_text(VALUE, y, value, color);
    if (needs_disc(r)) {
        pixel_text(VALUE + pixel_wide(value) + 10, y, "No Disc", PIXEL_GREY);
    }
}

void menu_draw(SDL_Renderer *to, int w, int h) {
    int i;
    patch_row();
    scale = w * HIGH > h * WIDE ? h / (float)HIGH : w / (float)WIDE;
    off_x = (int)((w - WIDE * scale) / 2);
    off_y = (int)((h - HIGH * scale) / 2);
    if (to) {
        SDL_SetRenderDrawBlendMode(to, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(to, 0, 0, 0, 110);
        SDL_RenderFillRect(to, 0);
    } else {
        render_layer_dark();
    }
    pixel_clear();
    if (ask.count) {
        ask_draw();
    } else {
        int high = UPPER_HIGH + (setup ? 16 : 0), help = HELP + (setup ? 16 : 0);
        pixel_frame(SIDE_X, UPPER, SIDE_WIDE, high);
        pixel_frame(LEFT, UPPER, WIDE - LEFT - 6, high);
        pixel_frame(SIDE_X, help, WIDE - 12, HIGH - help - 6);
        for (i = 0; i < pages(); i++) {
            pixel_text(SIDE_X + 13, SIDE + i * SIDE_STEP, (setup ? steps : sections)[i].name, i != section ? PIXEL_GREY : in_rows ? PIXEL_WHITE : PIXEL_RED);
        }
        if (is_keys()) {
            pixel_text(KEYS, 14, "Keyboard / Mouse", in_rows && now()->kind == KEY && !column ? PIXEL_WHITE : PIXEL_GREY);
            pixel_text(KEYS_PAD, 14, "Controller", in_rows && now()->kind == KEY && column ? PIXEL_WHITE : PIXEL_GREY);
        }
        for (i = first; i < first + fit() && i < page()->count; i++) {
            row_draw(&page()->rows[i], row_at(i), in_rows && i == row);
        }
        if (first > 0) {
            arrow(WIDE - 18, 13, 1);
        }
        if (first + fit() < page()->count) {
            arrow(WIDE - 18, UPPER + UPPER_HIGH - 11, 0);
        }
        text_in_lines(SIDE_X + 13, help + 7, WIDE - 38, in_rows ? help_now() : setup ? "Up / Down: Page     Right / Enter: Select" : "Up / Down: Category     Right / Enter: Select     Esc / F1: Close", loses() ? PIXEL_RED : PIXEL_WHITE);
        if (in_rows && now()->kind == PRESET) {
            pixel_text(SIDE_X + 13, help + 37, settings.modern ? "Keeps volume, brightness, sensitivity, keybinds and window settings." : "Keeps volume, brightness, sensitivity and window settings. Resets keybinds.", PIXEL_GREY);
        }
        if (is_keys() && !in_rows) {
            pixel_text(SIDE_X + 13, HELP + 22, "Menu keys cannot be changed.", PIXEL_GREY);
        }
    }
    pixel_show(to, LAYER_MENU, (int)off_x, (int)off_y, (int)(WIDE * scale + 0.5f), (int)(HIGH * scale + 0.5f));
}
