/* sephirah.ini: what the player has chosen. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "host.h"
#include "settings.h"

Settings settings = {.new_picture = 1, .window = 720, .samples = 4, .finer = 4, .view = 53, .reach = 1, .fog = 100, .bright = 100, .motion = 1, .depth = 1, .volume = 100, .music = 100, .effects = 100, .voice = 100, .english = 1, .skip_films = 1, .film_sound = 1, .dialogue = 1, .film_words = 1,
    .lost_moves = 1, .lost_sounds = 1, .lost_music = 1, .missable = 1, .map_live = 1, .modern = 1, .look = 1, .mouse_speed = 100, .stick_speed = 100, .dead_zone = 15};
const char *const action_marks[ACTIONS] = {"ahead", "back", "step_left", "step_right", "look_up", "look_down", "look_level",
    "up", "down", "left", "right", "circle", "cross", "square", "triangle", "L1", "R1", "L2", "R2", "start", "select"};
const char *const action_names[ACTIONS] = {"Move Forward", "Move Back", "Strafe Left", "Strafe Right", "Look Up", "Look Down", "Center View",
    "D-Pad Up", "D-Pad Down", "Turn Left", "Turn Right", "Attack", "Map / Cancel", "Sort Items", "Items", "L1 (Strafe)", "R1 (Strafe)", "L2", "R2", "Pause", "Select"};
const unsigned button_bits[BUTTONS] = {0x1000, 0x4000, 0x8000, 0x2000, 0x20, 0x40, 0x80, 0x10, 4, 8, 1, 2, 0x0800, 0x0100};

static const struct { const char *name; int *at, low, high; } numbers[] = {
    {"new_picture", &settings.new_picture, 0, 1}, {"resolution", &settings.resolution, 0, 9}, {"smooth_pictures", &settings.smooth_pictures, 0, 2},
    {"aspect", &settings.aspect, 0, 5}, {"saturn_light", &settings.saturn_light, 0, 1}, {"fullscreen", &settings.fullscreen, 0, 1}, {"window", &settings.window, 240, 4320}, {"smooth", &settings.smooth, 0, 1},
    {"samples", &settings.samples, 1, 8}, {"finer", &settings.finer, 1, 16}, {"view", &settings.view, 40, 100}, {"reach", &settings.reach, 0, 1}, {"fog", &settings.fog, 50, 400},
    {"corners", &settings.corners, 0, 100}, {"edges", &settings.edges, 0, 100}, {"grain", &settings.grain, 0, 100}, {"deeper", &settings.deeper, 0, 100}, {"bright", &settings.bright, 50, 200}, {"motion", &settings.motion, 0, 1}, {"depth", &settings.depth, 0, 1},
    {"colors_apart", &settings.colors_apart, 0, 100}, {"television", &settings.television, 0, 2},
    {"volume", &settings.volume, 0, 100}, {"music", &settings.music, 0, 100}, {"effects", &settings.effects, 0, 100}, {"voice", &settings.voice, 0, 100}, {"voices", &settings.voices, 0, 1},
    {"english", &settings.english, 0, 1}, {"skip_films", &settings.skip_films, 0, 1}, {"saturn_films", &settings.saturn_films, 0, 1}, {"film_sound", &settings.film_sound, 0, 1},
    {"dialogue", &settings.dialogue, 1, 2}, {"film_words", &settings.film_words, 0, 1}, {"item_icons", &settings.item_icons, 0, 1},
    {"lost_moves", &settings.lost_moves, 0, 1}, {"lost_sounds", &settings.lost_sounds, 0, 1}, {"lost_music", &settings.lost_music, 0, 1}, {"missable", &settings.missable, 0, 1}, {"cut_items", &settings.cut_items, 0, 1}, {"known_color", &settings.known_color, 0, 1}, {"cubits", &settings.cubits, 0, 1}, {"map_live", &settings.map_live, 0, 1}, {"modern", &settings.modern, 0, 1}, {"look", &settings.look, 0, 1}, {"mouse_speed", &settings.mouse_speed, 0, 500}, {"mouse_invert", &settings.mouse_invert, 0, 1},
    {"stick_speed", &settings.stick_speed, 20, 300}, {"stick_invert", &settings.stick_invert, 0, 1}, {"dead_zone", &settings.dead_zone, 0, 60},
};

void settings_default_controls(void) {
    enum { L = MOUSE_FIRST + 1, R = MOUSE_FIRST + 3, N = -1 };
    static const int binds[2][ACTIONS][SLOTS] = {{
        {N, N, N, N}, {N, N, N, N}, {N, N, N, N}, {N, N, N, N}, {N, N, N, N}, {N, N, N, N}, {N, N, N, N},
        {SDL_SCANCODE_UP, N, SDL_GAMEPAD_BUTTON_DPAD_UP, N}, {SDL_SCANCODE_DOWN, N, SDL_GAMEPAD_BUTTON_DPAD_DOWN, N},
        {SDL_SCANCODE_LEFT, N, SDL_GAMEPAD_BUTTON_DPAD_LEFT, N}, {SDL_SCANCODE_RIGHT, N, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, N},
        {SDL_SCANCODE_X, N, SDL_GAMEPAD_BUTTON_EAST, N}, {SDL_SCANCODE_Z, N, SDL_GAMEPAD_BUTTON_SOUTH, N}, {SDL_SCANCODE_A, N, SDL_GAMEPAD_BUTTON_WEST, N},
        {SDL_SCANCODE_S, N, SDL_GAMEPAD_BUTTON_NORTH, N}, {SDL_SCANCODE_Q, N, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, N}, {SDL_SCANCODE_W, N, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, N},
        {SDL_SCANCODE_1, N, TRIGGER_LEFT, N}, {SDL_SCANCODE_2, N, TRIGGER_RIGHT, N}, {SDL_SCANCODE_RETURN, N, SDL_GAMEPAD_BUTTON_START, N},
        {SDL_SCANCODE_BACKSPACE, N, SDL_GAMEPAD_BUTTON_BACK, N},
    }, {
        {SDL_SCANCODE_W, N, N, N}, {SDL_SCANCODE_S, N, N, N}, {SDL_SCANCODE_A, N, N, N}, {SDL_SCANCODE_D, N, N, N},
        {SDL_SCANCODE_PAGEUP, SDL_SCANCODE_R, N, N}, {SDL_SCANCODE_PAGEDOWN, SDL_SCANCODE_V, N, N}, {SDL_SCANCODE_HOME, MOUSE_FIRST + 2, SDL_GAMEPAD_BUTTON_RIGHT_STICK, N},
        {SDL_SCANCODE_UP, N, SDL_GAMEPAD_BUTTON_DPAD_UP, N}, {SDL_SCANCODE_DOWN, N, SDL_GAMEPAD_BUTTON_DPAD_DOWN, N},
        {SDL_SCANCODE_LEFT, N, SDL_GAMEPAD_BUTTON_DPAD_LEFT, N}, {SDL_SCANCODE_RIGHT, N, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, N},
        {L, SDL_SCANCODE_SPACE, TRIGGER_RIGHT, SDL_GAMEPAD_BUTTON_SOUTH}, {R, SDL_SCANCODE_M, SDL_GAMEPAD_BUTTON_EAST, N}, {SDL_SCANCODE_F, N, SDL_GAMEPAD_BUTTON_WEST, N},
        {SDL_SCANCODE_TAB, SDL_SCANCODE_E, SDL_GAMEPAD_BUTTON_NORTH, N}, {SDL_SCANCODE_Q, N, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, N}, {N, N, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, N},
        {SDL_SCANCODE_1, N, TRIGGER_LEFT, N}, {SDL_SCANCODE_2, N, N, N}, {SDL_SCANCODE_RETURN, N, SDL_GAMEPAD_BUTTON_START, N}, {SDL_SCANCODE_BACKSPACE, N, SDL_GAMEPAD_BUTTON_BACK, N},
    }};
    memcpy(settings.binds, binds[settings.modern != 0], sizeof settings.binds);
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
    if (value >= MOUSE_FIRST) {
        return value < MOUSE_FIRST + COUNT(mouse_names) ? mouse_names[value - MOUSE_FIRST] : "-";
    }
    name = value > 0 ? SDL_GetScancodeName(value) : "-";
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
    i = SDL_GetScancodeFromName(text);
    return i ? i : -1;
}

static const char *file(void) {
    static char name[MAX_PATH + 16];
    snprintf(name, sizeof name, "%s\\sephirah.ini", host_folder());
    return name;
}

/* A line for each action: "circle=Mouse left | Space | RT | A" */
void settings_load(void) {
    char text[200];
    unsigned i;
    int k;
    for (i = 0; i < sizeof numbers / sizeof *numbers; i++) {
        int v = GetPrivateProfileIntA("settings", numbers[i].name, *numbers[i].at, file());
        *numbers[i].at = v < numbers[i].low ? numbers[i].low : v > numbers[i].high ? numbers[i].high : v;
    }
    settings_default_controls();
    for (i = 0; i < ACTIONS; i++) {
        char *p = text;
        GetPrivateProfileStringA("controls", action_marks[i], "", text, sizeof text, file());
        for (k = 0; *text && k < SLOTS; k++) {
            char *end = strstr(p, " | ");
            if (end) {
                *end = 0;
            }
            settings.binds[i][k] = bind_read(k, p);
            p = end ? end + 3 : p + strlen(p);
        }
    }
}

void settings_save(void) {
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
        WritePrivateProfileStringA("controls", action_marks[i], text, file());
    }
}
