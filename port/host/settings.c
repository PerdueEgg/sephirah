/* sephirah.ini: what the player has chosen. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "host.h"
#include "settings.h"

Settings settings = {.new_picture = 1, .window = 720, .samples = 4, .finer = 4, .view = 53, .reach = 1, .fog = 100, .bright = 100, .menu_memory = 1, .vibration = 1, .motion = 1, .depth = 1, .volume = 100, .music = 100, .effects = 100, .voice = 100, .english = 1, .skip_films = 1, .film_sound = 1, .film_filter = 1, .film_contrast = 1, .dialogue = 1, .film_words = 1,
    .missable = 1, .fixes = 1, .diagonal = 1, .updates = 1, .geometry = 1, .hud_corner = 1, .map_live = 1, .modern = 1, .look = 1, .quick_throw = 1, .mouse_speed = 100, .stick_speed = 100, .dead_zone = 5};
const char *const action_marks[ACTIONS] = {"forward", "backward", "strafe_left", "strafe_right", "turn_left", "turn_right", "look_up", "look_down", "look_center", "attack", "items", "map", "pause", "throw_item", "previous_item", "next_item",
    "menu_up", "menu_down", "menu_left", "menu_right", "accept", "cancel", "sort", "previous_page", "next_page", "L2", "R2", "select"};
const char *const action_names[ACTIONS] = {"Move Forward", "Move Back", "Strafe Left", "Strafe Right", "Turn Left", "Turn Right", "Look Up", "Look Down", "Center View", "Attack", "Items", "Map", "Pause", "Throw Item", "Previous Item", "Next Item",
    "Up", "Down", "Left", "Right", "Accept", "Cancel", "Sort Items", "Previous Page", "Next Page", "L2", "R2", "Select"};

static const struct { const char *name; int *at, low, high; } numbers[] = {
    {"new_picture", &settings.new_picture, 0, 1}, {"resolution", &settings.resolution, 0, 9}, {"smooth_pictures", &settings.smooth_pictures, 0, 1},
    {"aspect", &settings.aspect, 0, 5}, {"saturn_light", &settings.saturn_light, 0, 1}, {"fullscreen", &settings.fullscreen, 0, 1}, {"window", &settings.window, 240, 4320}, {"smooth", &settings.smooth, 0, 1},
    {"samples", &settings.samples, 1, 8}, {"finer", &settings.finer, 1, 16}, {"view", &settings.view, 40, 100}, {"draw_distance", &settings.reach, 0, 2}, {"fog", &settings.fog, 50, 400},
    {"corners", &settings.corners, 0, 100}, {"edges", &settings.edges, 0, 100}, {"grain", &settings.grain, 0, 100}, {"deeper", &settings.deeper, 0, 100}, {"brightness", &settings.bright, BRIGHT_LEAST, BRIGHT_MOST}, {"menu_memory", &settings.menu_memory, 0, 1}, {"mono", &settings.mono, 0, 1}, {"vibration", &settings.vibration, 0, 1}, {"motion", &settings.motion, 0, 1}, {"performance", &settings.performance, 0, 1}, {"depth", &settings.depth, 0, 1},
    {"colors_apart", &settings.colors_apart, 0, 100}, {"television", &settings.television, 0, 2}, {"head_bob", &settings.bob, 0, 100},
    {"volume", &settings.volume, 0, 100}, {"music", &settings.music, 0, 100}, {"effects", &settings.effects, 0, 100}, {"voice", &settings.voice, 0, 100}, {"voices", &settings.voices, 0, 2},
    {"english", &settings.english, 0, 1}, {"skip_films", &settings.skip_films, 0, 1}, {"saturn_films", &settings.saturn_films, 0, 1}, {"film_sound", &settings.film_sound, 0, 1}, {"movie_filter", &settings.film_filter, 0, 1}, {"movie_contrast", &settings.film_contrast, 0, 1},
    {"dialogue", &settings.dialogue, 1, 2}, {"film_words", &settings.film_words, 0, 1}, {"item_icons", &settings.item_icons, 0, 1},
    {"ruleset", &settings.ruleset, 0, 2}, {"custom_rules", &settings.custom_rules, 0, 1023}, {"grates", &settings.grates, 0, 1}, {"missable", &settings.missable, 0, 1}, {"fixes", &settings.fixes, 0, 1}, {"diagonal", &settings.diagonal, 0, 1}, {"check_updates", &settings.updates, 0, 1}, {"geometry", &settings.geometry, 0, 1}, {"hud_corner", &settings.hud_corner, 0, 1}, {"old_suspends", &settings.old_suspends, 0, 1}, {"cut_items", &settings.cut_items, 0, 1}, {"known_color", &settings.known_color, 0, 1}, {"cubits", &settings.cubits, 0, 1}, {"map_live", &settings.map_live, 0, 1}, {"modern", &settings.modern, 0, 1}, {"look", &settings.look, 0, 1}, {"quick_throw", &settings.quick_throw, 0, 1}, {"mouse_speed", &settings.mouse_speed, 0, 500}, {"mouse_invert", &settings.mouse_invert, 0, 1},
    {"stick_speed", &settings.stick_speed, 20, 300}, {"stick_invert", &settings.stick_invert, 0, 1}, {"dead_zone", &settings.dead_zone, 0, 60}, {"swap_accept", &settings.swap_accept, 0, 1}, {"control_defaults", &settings.control_defaults, 0, 2},
};

void settings_default_controls(void) {
    enum { L = MOUSE_FIRST + 1, R = MOUSE_FIRST + 3, N = -1 };
#define KEY(name) SDL_SCANCODE_##name
#define PAD(name) SDL_GAMEPAD_BUTTON_##name
    static const int binds[2][ACTIONS][SLOTS] = {{
        [MOVE_AHEAD] = {KEY(UP), N, PAD(DPAD_UP), N}, [MOVE_BACK] = {KEY(DOWN), N, PAD(DPAD_DOWN), N}, [MOVE_LEFT] = {KEY(Q), N, PAD(LEFT_SHOULDER), N}, [MOVE_RIGHT] = {KEY(W), N, PAD(RIGHT_SHOULDER), N},
        [TURN_LEFT] = {KEY(LEFT), N, PAD(DPAD_LEFT), N}, [TURN_RIGHT] = {KEY(RIGHT), N, PAD(DPAD_RIGHT), N}, [LOOK_UP] = {N, N, N, N}, [LOOK_DOWN] = {N, N, N, N}, [LOOK_LEVEL] = {N, N, N, N},
        [ATTACK] = {KEY(X), N, PAD(EAST), N}, [ITEMS] = {KEY(S), N, PAD(NORTH), N}, [MAP] = {KEY(Z), N, PAD(SOUTH), N}, [PAUSE] = {KEY(RETURN), N, PAD(START), N},
        [THROW] = {N, N, N, N}, [ITEM_BACK] = {N, N, N, N}, [ITEM_NEXT] = {N, N, N, N},
        [MENU_UP] = {KEY(UP), N, PAD(DPAD_UP), N}, [MENU_DOWN] = {KEY(DOWN), N, PAD(DPAD_DOWN), N}, [MENU_LEFT] = {KEY(LEFT), N, PAD(DPAD_LEFT), N}, [MENU_RIGHT] = {KEY(RIGHT), N, PAD(DPAD_RIGHT), N},
        [ACCEPT] = {KEY(X), N, PAD(EAST), N}, [CANCEL] = {KEY(Z), N, PAD(SOUTH), N}, [SORT] = {KEY(A), N, PAD(WEST), N}, [PAGE_BACK] = {KEY(Q), N, PAD(LEFT_SHOULDER), N}, [PAGE_NEXT] = {KEY(W), N, PAD(RIGHT_SHOULDER), N},
        [PLAIN_L2] = {KEY(1), N, TRIGGER_LEFT, N}, [PLAIN_R2] = {KEY(2), N, TRIGGER_RIGHT, N}, [PLAIN_SELECT] = {KEY(BACKSPACE), N, PAD(BACK), N},
    }, {
        [MOVE_AHEAD] = {KEY(W), KEY(UP), PAD(DPAD_UP), N}, [MOVE_BACK] = {KEY(S), KEY(DOWN), PAD(DPAD_DOWN), N}, [MOVE_LEFT] = {KEY(A), N, N, N}, [MOVE_RIGHT] = {KEY(D), N, N, N},
        [TURN_LEFT] = {KEY(LEFT), N, PAD(DPAD_LEFT), N}, [TURN_RIGHT] = {KEY(RIGHT), N, PAD(DPAD_RIGHT), N},
        [LOOK_UP] = {KEY(PAGEUP), KEY(R), N, N}, [LOOK_DOWN] = {KEY(PAGEDOWN), KEY(V), N, N}, [LOOK_LEVEL] = {KEY(HOME), MOUSE_FIRST + 2, PAD(RIGHT_STICK), N},
        [ATTACK] = {L, KEY(SPACE), TRIGGER_RIGHT, PAD(SOUTH)}, [ITEMS] = {KEY(TAB), N, PAD(NORTH), N}, [MAP] = {KEY(M), N, PAD(BACK), N}, [PAUSE] = {KEY(RETURN), N, PAD(START), N},
        [THROW] = {R, KEY(F), TRIGGER_LEFT, N}, [ITEM_BACK] = {WHEEL_UP, KEY(Z), PAD(LEFT_SHOULDER), N}, [ITEM_NEXT] = {WHEEL_DOWN, KEY(X), PAD(RIGHT_SHOULDER), N},
        [MENU_UP] = {KEY(W), KEY(UP), PAD(DPAD_UP), N}, [MENU_DOWN] = {KEY(S), KEY(DOWN), PAD(DPAD_DOWN), N}, [MENU_LEFT] = {KEY(A), KEY(LEFT), PAD(DPAD_LEFT), N}, [MENU_RIGHT] = {KEY(D), KEY(RIGHT), PAD(DPAD_RIGHT), N},
        [ACCEPT] = {L, KEY(SPACE), PAD(SOUTH), TRIGGER_RIGHT}, [CANCEL] = {R, KEY(BACKSPACE), PAD(EAST), N}, [SORT] = {KEY(F), N, PAD(WEST), N}, [PAGE_BACK] = {KEY(Q), N, PAD(LEFT_SHOULDER), N},
        [PAGE_NEXT] = {KEY(R), N, PAD(RIGHT_SHOULDER), N}, [PLAIN_L2] = {KEY(1), N, N, N}, [PLAIN_R2] = {KEY(2), N, N, N}, [PLAIN_SELECT] = {N, N, N, N},
    }};
#undef KEY
#undef PAD
    memcpy(settings.binds, binds[settings.modern != 0], sizeof settings.binds);
    settings_swap_accept();
}

static int has(int action, int button) { return settings.binds[action][2] == button || settings.binds[action][3] == button; }
static int accepts(int button) { return has(ACCEPT, button) && has(CANCEL, SDL_GAMEPAD_BUTTON_SOUTH + SDL_GAMEPAD_BUTTON_EAST - button); }

void settings_swap_accept(void) {
    int i, k;
    if (accepts(settings.swap_accept ? SDL_GAMEPAD_BUTTON_EAST : SDL_GAMEPAD_BUTTON_SOUTH)) {       /* the player has them so already */
        return;
    }
    for (i = ACCEPT; i <= CANCEL; i++) {
        for (k = 2; k < SLOTS; k++) {
            int *b = &settings.binds[i][k];
            *b = *b == SDL_GAMEPAD_BUTTON_EAST ? SDL_GAMEPAD_BUTTON_SOUTH : *b == SDL_GAMEPAD_BUTTON_SOUTH ? SDL_GAMEPAD_BUTTON_EAST : *b;
        }
    }
}

static const char *const pad_names[] = {"A", "B", "X", "Y", "Back", "Guide", "Start", "L stick", "R stick", "LB", "RB", "D-pad up", "D-pad down", "D-pad left", "D-pad right",
    "Misc", "Paddle 1", "Paddle 2", "Paddle 3", "Paddle 4", "Touchpad"};
static const char *const mouse_names[] = {"", "Mouse left", "Mouse mid", "Mouse right", "Mouse 4", "Mouse 5"};
#define COUNT(a) (int)(sizeof (a) / sizeof *(a))

const char *settings_bind_name(int slot, int value, int file) {
    const char *name;
    if (slot >= 2) {
        return value == TRIGGER_LEFT ? "LT" : value == TRIGGER_RIGHT ? "RT" : value >= 0 && value < COUNT(pad_names) ? pad_names[value] : "-";
    }
    if (value == WHEEL_UP || value == WHEEL_DOWN) {
        return value == WHEEL_UP ? file ? "Wheel up" : "Wheel Up" : file ? "Wheel down" : "Wheel Dn";
    }
    if (value >= MOUSE_FIRST) {
        static const char *const short_names[] = {"", "Mouse L", "Mouse M", "Mouse R", "Mouse 4", "Mouse 5"};
        if (!file && value < MOUSE_FIRST + COUNT(short_names)) {
            return short_names[value - MOUSE_FIRST];
        }
        return value < MOUSE_FIRST + COUNT(mouse_names) ? mouse_names[value - MOUSE_FIRST] : "-";
    }
    name = value == SDL_SCANCODE_MINUS ? "Minus" : value > 0 ? SDL_GetScancodeName(value) : "-";
    if (!file && value > 0) {                   /* shorter ones for the menu */
        static const char *const shorter[][2] = {{"PageUp", "PgUp"}, {"PageDown", "PgDn"}, {"Return", "Enter"}, {"Backspace", "Backsp."}, {"Left Shift", "L Shift"}, {"Right Shift", "R Shift"},
            {"Left Ctrl", "L Ctrl"}, {"Right Ctrl", "R Ctrl"}};
        int i;
        for (i = 0; i < COUNT(shorter); i++) {
            name = strcmp(name, shorter[i][0]) ? name : shorter[i][1];
        }
    }
    return *name ? name : "-";
}

static int bind_read(int slot, const char *text) {
    int i;
    if (slot >= 2) {
        for (i = 0; i <= TRIGGER_RIGHT; i++) {
            if (strcmp(text, "-") && !strcmp(settings_bind_name(slot, i, 1), text)) {
                return i;
            }
        }
        return -1;
    }
    for (i = 1; i < COUNT(mouse_names); i++) {
        if (!strcmp(text, mouse_names[i])) {
            return MOUSE_FIRST + i;
        }
    }
    if (!strncmp(text, "Wheel ", 6)) {
        return strcmp(text, "Wheel up") ? WHEEL_DOWN : WHEEL_UP;
    }
    if (!strcmp(text, "-")) {                   /* nothing; SDL calls a key so */
        return -1;
    }
    i = strcmp(text, "Minus") ? SDL_GetScancodeFromName(text) : SDL_SCANCODE_MINUS;
    return i ? i : -1;
}

static const char *file(void) {
    static char name[MAX_PATH + 16];
    snprintf(name, sizeof name, "%s" SLASH "sephirah.ini", host_folder());
    return name;
}

static int binds_read(const char *section, const char *mark, int to[SLOTS]) {
    char text[200], *p = text;
    int k;
    GetPrivateProfileStringA(section, mark, "", text, sizeof text, file());
    for (k = 0; *text && k < SLOTS; k++) {
        char *end = strstr(p, " | ");
        if (end) {
            *end = 0;
        }
        to[k] = bind_read(k, p);
        p = end ? end + 3 : p + strlen(p);
    }
    return *text != 0;
}

/* Until 2026-12-26 the console's buttons were bound, in a part of the file called [controls]. What each action is made of; two of them together where one button did two things. */
static void binds_from_before(void) {
    static const char *const from[ACTIONS][2] = {{"ahead", "up"}, {"back", "down"}, {"step_left", "L1"}, {"step_right", "R1"}, {"left"}, {"right"}, {"look_up"}, {"look_down"}, {"look_level"},
        {"circle"}, {"triangle"}, {"cross"}, {"start"}, {0}, {0}, {0}, {"ahead", "up"}, {"back", "down"}, {"step_left", "left"}, {"step_right", "right"}, {"circle"}, {"cross"}, {"square"}, {"L1"}, {"R1"}, {"L2"}, {"R2"}, {"select"}};
    int i, k, n, other[SLOTS];
    if (!binds_read("controls", "circle", other)) {
        return;
    }
    for (i = 0; i < ACTIONS; i++) {
        int *b = settings.binds[i];
        if (!from[i][0]) {                      /* there was no such thing yet */
            continue;
        }
        for (k = 0; k < SLOTS; k++) {
            b[k] = -1;
        }
        binds_read("controls", from[i][0], b);
        if (from[i][1] && binds_read("controls", from[i][1], other)) {
            for (k = 0; k < SLOTS; k++) {       /* into the places that are free, keys to keys */
                n = k & 2;
                if (other[k] >= 0 && b[n] != other[k] && b[n + 1] != other[k]) {
                    n += b[n] >= 0;
                    b[n] = b[n] < 0 ? other[k] : b[n];
                }
            }
        }
    }
    for (i = ACCEPT; i <= CANCEL; i++) {        /* a menu needs both on a controller */
        int button = settings.modern == (i == ACCEPT) ? SDL_GAMEPAD_BUTTON_SOUTH : SDL_GAMEPAD_BUTTON_EAST, *b = settings.binds[i], used = 0;
        for (k = FIRST_IN_MENUS; k < FIRST_PLAIN; k++) {
            used |= settings.binds[k][2] == button || settings.binds[k][3] == button;
        }
        if (!used && (b[2] < 0 || b[3] < 0)) {
            b[b[2] < 0 ? 2 : 3] = button;
        }
    }
}

/* A file from before the things to throw could be chosen on a floor (2026-12-27): their buttons are taken from what had them. The map had the right mouse button beside its key. */
static void binds_make_room(void) {
    int i, k, n, used = 0, *map = settings.binds[MAP];
    for (n = THROW; n <= ITEM_NEXT; n++) {
        for (k = 0; k < SLOTS; k++) {
            int v = settings.binds[n][k];
            for (i = 0; v >= 0 && i < ACTIONS; i++) {
                int *b = settings.binds[i] + (k & 2);
                if ((i >= THROW && i < FIRST_PLAIN)) {
                    continue;
                }
                if (b[1] == v) {
                    b[1] = -1;
                }
                if (b[0] == v) {
                    b[0] = b[1];
                    b[1] = -1;
                }
            }
        }
    }
    for (i = 0; i < FIRST_IN_MENUS; i++) {
        used |= settings.binds[i][0] == SDL_SCANCODE_M || settings.binds[i][1] == SDL_SCANCODE_M;
    }
    if (map[0] < 0 && !used) {
        map[0] = SDL_SCANCODE_M;
    }
}

/* A file from before 2026-12-28: what the player has left as it was then becomes what it is now. (Select on a controller is only a part of the console's four buttons for a reset.) */
static void binds_newer(void) {
    int i, used = 0, *items = settings.binds[ITEMS], *map = settings.binds[MAP] + 2, *plain = settings.binds[PLAIN_SELECT] + 2;
    settings.dead_zone = settings.dead_zone == 15 ? 5 : settings.dead_zone;
    if (!settings.modern) {
        return;
    }
    if (items[0] == SDL_SCANCODE_TAB && items[1] == SDL_SCANCODE_E) {
        items[1] = -1;
    }
    for (i = 0; i < FIRST_IN_MENUS; i++) {
        used |= settings.binds[i][2] == SDL_GAMEPAD_BUTTON_BACK || settings.binds[i][3] == SDL_GAMEPAD_BUTTON_BACK;
    }
    if (map[0] == SDL_GAMEPAD_BUTTON_EAST && map[1] < 0 && !used) {
        map[0] = SDL_GAMEPAD_BUTTON_BACK;
        plain[0] = plain[0] == SDL_GAMEPAD_BUTTON_BACK ? -1 : plain[0];
        plain[1] = plain[1] == SDL_GAMEPAD_BUTTON_BACK ? -1 : plain[1];
    }
}

/* A line for each action: "accept=Mouse left | Space | A | RT" */
void settings_load(void) {
    unsigned i, there = 0;
    for (i = 0; i < sizeof numbers / sizeof *numbers; i++) {
        int v = GetPrivateProfileIntA("settings", numbers[i].name, *numbers[i].at, file());
        v = numbers[i].at == &settings.smooth_pictures && v == 2 ? 0 : v;       /* there was a third kind that looked like the first one */
        *numbers[i].at = v < numbers[i].low ? numbers[i].low : v > numbers[i].high ? numbers[i].high : v;
    }
    if (GetPrivateProfileIntA("settings", "draw_distance", 9, file()) == 9) {      /* it was on or off until 0.9.3, and with the Saturn's light on = Max */
        i = GetPrivateProfileIntA("settings", "reach", 9, file());
        settings.reach = i == 9 ? settings.reach : i && settings.saturn_light ? 2 : i != 0;
    }
    settings.debug = GetPrivateProfileIntA("settings", "debug", 0, file()) != 0;
    settings.early_depth = GetPrivateProfileIntA("settings", "early_depth", 1, file()) != 0;
    settings.swap_accept = GetPrivateProfileIntA("settings", "swap_accept", !settings.modern, file()) != 0;
    settings_default_controls();
    binds_from_before();
    for (i = 0; i < ACTIONS; i++) {
        there |= binds_read("keybinds", action_marks[i], settings.binds[i]) << (i == THROW);
    }
    if (settings.modern && !(there & 2)) {
        binds_make_room();
    }
    if (settings.control_defaults < 2) {
        binds_newer();
        settings.control_defaults = 2;
    }
    if (GetPrivateProfileIntA("settings", "swap_accept", 9, file()) == 9) {     /* a file from before there was the option: as the player has it */
        settings.swap_accept = accepts(SDL_GAMEPAD_BUTTON_EAST);
    }
}

EITHER_SIDE void settings_save(void) {
    char text[200];
    unsigned i;
    if (options.frames) {                       /* a test changes nothing */
        return;
    }
    for (i = 0; i < sizeof numbers / sizeof *numbers; i++) {
        snprintf(text, sizeof text, "%d", *numbers[i].at);
        WritePrivateProfileStringA("settings", numbers[i].name, text, file());
    }
    for (i = 0; i < ACTIONS; i++) {
        const int *b = settings.binds[i];
        snprintf(text, sizeof text, "%s | %s | %s | %s", settings_bind_name(0, b[0], 1), settings_bind_name(1, b[1], 1), settings_bind_name(2, b[2], 1), settings_bind_name(3, b[3], 1));
        WritePrivateProfileStringA("keybinds", action_marks[i], text, file());
    }
}
