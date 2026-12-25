/* sephirah.ini: what the player has chosen. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "host.h"
#include "settings.h"

Settings settings = {.new_picture = 1, .window = 720, .samples = 4, .finer = 4, .view = 53, .reach = 1, .fog = 100, .bright = 100, .motion = 1, .depth = 1, .volume = 100, .music = 100, .effects = 100, .english = 1, .skip_films = 1, .dialogue = 1, .film_words = 1};
const char *const button_names[BUTTONS] = {"Up", "Down", "Left", "Right", "Circle", "Cross", "Square", "Triangle", "L1", "R1", "L2", "R2", "Start", "Select"};
const unsigned button_bits[BUTTONS] = {0x1000, 0x4000, 0x8000, 0x2000, 0x20, 0x40, 0x80, 0x10, 4, 8, 1, 2, 0x0800, 0x0100};

static const struct { const char *name; int *at, low, high; } numbers[] = {
    {"new_picture", &settings.new_picture, 0, 1}, {"resolution", &settings.resolution, 0, 9}, {"smooth_pictures", &settings.smooth_pictures, 0, 2},
    {"aspect", &settings.aspect, 0, 5}, {"saturn_light", &settings.saturn_light, 0, 1}, {"fullscreen", &settings.fullscreen, 0, 1}, {"window", &settings.window, 240, 4320}, {"smooth", &settings.smooth, 0, 1},
    {"samples", &settings.samples, 1, 8}, {"finer", &settings.finer, 1, 16}, {"view", &settings.view, 40, 100}, {"reach", &settings.reach, 0, 1}, {"fog", &settings.fog, 50, 400},
    {"corners", &settings.corners, 0, 100}, {"edges", &settings.edges, 0, 100}, {"grain", &settings.grain, 0, 100}, {"deeper", &settings.deeper, 0, 100}, {"bright", &settings.bright, 50, 200}, {"motion", &settings.motion, 0, 1}, {"depth", &settings.depth, 0, 1},
    {"colors_apart", &settings.colors_apart, 0, 100}, {"television", &settings.television, 0, 2},
    {"volume", &settings.volume, 0, 100}, {"music", &settings.music, 0, 100}, {"effects", &settings.effects, 0, 100},
    {"english", &settings.english, 0, 1}, {"skip_films", &settings.skip_films, 0, 1},
    {"dialogue", &settings.dialogue, 0, 2}, {"film_words", &settings.film_words, 0, 1},
};

void settings_default_controls(void) {
    static const int keys[BUTTONS] = {SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT, SDL_SCANCODE_X, SDL_SCANCODE_Z, SDL_SCANCODE_A,
        SDL_SCANCODE_S, SDL_SCANCODE_Q, SDL_SCANCODE_W, SDL_SCANCODE_1, SDL_SCANCODE_2, SDL_SCANCODE_RETURN, SDL_SCANCODE_BACKSPACE};
    static const int pad[BUTTONS] = {SDL_GAMEPAD_BUTTON_DPAD_UP, SDL_GAMEPAD_BUTTON_DPAD_DOWN, SDL_GAMEPAD_BUTTON_DPAD_LEFT, SDL_GAMEPAD_BUTTON_DPAD_RIGHT,
        SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_WEST, SDL_GAMEPAD_BUTTON_NORTH, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER,
        SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, TRIGGER_LEFT, TRIGGER_RIGHT, SDL_GAMEPAD_BUTTON_START, SDL_GAMEPAD_BUTTON_BACK};
    memcpy(settings.keys, keys, sizeof keys);
    memcpy(settings.pad, pad, sizeof pad);
}

static const char *const pad_names[] = {"A / bottom", "B / right side", "X / left side", "Y / top", "back", "guide", "start", "left stick", "right stick", "left shoulder", "right shoulder",
    "up", "down", "left", "right", "misc 1", "right paddle 1", "left paddle 1", "right paddle 2", "left paddle 2", "touchpad"};

const char *settings_pad_name(int button) {
    return button == TRIGGER_LEFT ? "left trigger" : button == TRIGGER_RIGHT ? "right trigger" : button >= 0 && button < (int)(sizeof pad_names / sizeof *pad_names) ? pad_names[button] : "-";
}

static const char *file(void) {
    static char name[MAX_PATH + 16];
    snprintf(name, sizeof name, "%s\\sephirah.ini", host_folder());
    return name;
}

void settings_load(void) {
    char text[64];
    unsigned i;
    int k;
    settings_default_controls();
    for (i = 0; i < sizeof numbers / sizeof *numbers; i++) {
        int v = GetPrivateProfileIntA("settings", numbers[i].name, *numbers[i].at, file());
        *numbers[i].at = v < numbers[i].low ? numbers[i].low : v > numbers[i].high ? numbers[i].high : v;
    }
    for (i = 0; i < BUTTONS; i++) {
        GetPrivateProfileStringA("keyboard", button_names[i], "", text, sizeof text, file());
        if (text[0]) {
            k = SDL_GetScancodeFromName(text);
            settings.keys[i] = k ? k : -1;
        }
        GetPrivateProfileStringA("controller", button_names[i], "", text, sizeof text, file());
        for (k = 0; text[0] && k <= TRIGGER_RIGHT; k++) {
            if (!strcmp(settings_pad_name(k), text)) {
                settings.pad[i] = k;
            }
        }
        if (!strcmp(text, "-")) {
            settings.pad[i] = -1;
        }
    }
}

void settings_save(void) {
    char text[64];
    unsigned i;
    if (options.frames) {                       /* a test changes nothing */
        return;
    }
    for (i = 0; i < sizeof numbers / sizeof *numbers; i++) {
        snprintf(text, sizeof text, "%d", *numbers[i].at);
        WritePrivateProfileStringA("settings", numbers[i].name, text, file());
    }
    for (i = 0; i < BUTTONS; i++) {
        WritePrivateProfileStringA("keyboard", button_names[i], settings.keys[i] > 0 ? SDL_GetScancodeName(settings.keys[i]) : "-", file());
        WritePrivateProfileStringA("controller", button_names[i], settings_pad_name(settings.pad[i]), file());
    }
}
