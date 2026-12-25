/* The window, the picture, the pad and the time, with SDL. */
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include "host.h"
#include "gpu.h"

#define BLANKS 59.826                           /* a second, on the console without interlace */

static SDL_Window *window;
static SDL_Renderer *renderer;
static SDL_Texture *picture;
static SDL_Gamepad *pad;
static unsigned blanks;
static Uint64 next;
static unsigned char pixels[1024 * 512 * 4];

enum { SELECT = 0x0100, START = 0x0800, UP = 0x1000, RIGHT = 0x2000, DOWN = 0x4000, LEFT = 0x8000,
       L2 = 1, R2 = 2, L1 = 4, R1 = 8, TRIANGLE = 0x10, CIRCLE = 0x20, CROSS = 0x40, SQUARE = 0x80 };

static const struct { SDL_Scancode key; unsigned button; } keys[] = {
    {SDL_SCANCODE_UP, UP}, {SDL_SCANCODE_DOWN, DOWN}, {SDL_SCANCODE_LEFT, LEFT}, {SDL_SCANCODE_RIGHT, RIGHT},
    {SDL_SCANCODE_X, CIRCLE}, {SDL_SCANCODE_Z, CROSS}, {SDL_SCANCODE_A, SQUARE}, {SDL_SCANCODE_S, TRIANGLE},
    {SDL_SCANCODE_Q, L1}, {SDL_SCANCODE_W, R1}, {SDL_SCANCODE_1, L2}, {SDL_SCANCODE_2, R2},
    {SDL_SCANCODE_RETURN, START}, {SDL_SCANCODE_BACKSPACE, SELECT},
};
static const struct { SDL_GamepadButton key; unsigned button; } buttons[] = {
    {SDL_GAMEPAD_BUTTON_DPAD_UP, UP}, {SDL_GAMEPAD_BUTTON_DPAD_DOWN, DOWN}, {SDL_GAMEPAD_BUTTON_DPAD_LEFT, LEFT}, {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, RIGHT},
    {SDL_GAMEPAD_BUTTON_EAST, CIRCLE}, {SDL_GAMEPAD_BUTTON_SOUTH, CROSS}, {SDL_GAMEPAD_BUTTON_WEST, SQUARE}, {SDL_GAMEPAD_BUTTON_NORTH, TRIANGLE},
    {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, L1}, {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, R1}, {SDL_GAMEPAD_BUTTON_START, START}, {SDL_GAMEPAD_BUTTON_BACK, SELECT},
};

int video_start(void) {
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD) || !SDL_CreateWindowAndRenderer("Sephirah", 960, 720, SDL_WINDOW_RESIZABLE, &window, &renderer)) {
        host_log("SDL: %s", SDL_GetError());
        return 0;
    }
    host_log("SDL: %s, %s", SDL_GetCurrentVideoDriver(), SDL_GetRendererName(renderer));
    next = SDL_GetTicksNS();
    return 1;
}

unsigned video_blanks(void) { return blanks; }

/* For tests: a file with lines "picture, buttons in hexadecimal, how many pictures". */
static unsigned keys_from_file(void) {
    static struct { unsigned from, buttons, count; } list[4096];
    static int used = -1;
    unsigned r = 0;
    int i;
    if (used < 0) {
        FILE *f = fopen(options.keys, "r");
        used = 0;
        while (f && used < 4096 && fscanf(f, "%u %x %u", &list[used].from, &list[used].buttons, &list[used].count) == 3) {
            used++;
        }
        if (f) {
            fclose(f);
        }
    }
    for (i = 0; i < used; i++) {
        if (blanks >= list[i].from && blanks < list[i].from + list[i].count) {
            r |= list[i].buttons;
        }
    }
    return r;
}

unsigned video_pad(int *plain, unsigned char sticks[4]) {
    unsigned held = 0, i;
    const bool *down = SDL_GetKeyboardState(0);
    for (i = 0; i < sizeof keys / sizeof *keys; i++) {
        if (down[keys[i].key] && !(keys[i].key == SDL_SCANCODE_RETURN && (SDL_GetModState() & SDL_KMOD_ALT))) {
            held |= keys[i].button;
        }
    }
    *plain = 1;
    sticks[0] = sticks[1] = sticks[2] = sticks[3] = 0x80;
    if (pad) {
        static const SDL_GamepadAxis axes[4] = {SDL_GAMEPAD_AXIS_RIGHTX, SDL_GAMEPAD_AXIS_RIGHTY, SDL_GAMEPAD_AXIS_LEFTX, SDL_GAMEPAD_AXIS_LEFTY};
        for (i = 0; i < sizeof buttons / sizeof *buttons; i++) {
            if (SDL_GetGamepadButton(pad, buttons[i].key)) {
                held |= buttons[i].button;
            }
        }
        held |= SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > 8000 ? L2 : 0;
        held |= SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > 8000 ? R2 : 0;
        for (i = 0; i < 4; i++) {
            sticks[i] = (unsigned char)((SDL_GetGamepadAxis(pad, axes[i]) + 32768) >> 8);
        }
        *plain = 0;
    }
    if (options.keys) {
        held |= keys_from_file();
    }
    return ~held & 0xffff;
}

static void events(void) {
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_EVENT_QUIT) {
            host_end(0);
        } else if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat &&
                   (e.key.scancode == SDL_SCANCODE_F11 || (e.key.scancode == SDL_SCANCODE_RETURN && (e.key.mod & SDL_KMOD_ALT)))) {
            SDL_SetWindowFullscreen(window, !(SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN));
        } else if (e.type == SDL_EVENT_GAMEPAD_ADDED && !pad) {
            pad = SDL_OpenGamepad(e.gdevice.which);
        } else if (e.type == SDL_EVENT_GAMEPAD_REMOVED && pad && e.gdevice.which == SDL_GetGamepadID(pad)) {
            SDL_CloseGamepad(pad);
            pad = 0;
        }
    }
}

static int wanted(void) {                       /* is this picture one for a file? */
    const char *p = options.shots;
    while (p && *p) {
        if ((unsigned)strtoul(p, (char **)&p, 10) == blanks) {
            return 1;
        }
        p += *p == ',';
    }
    return 0;
}

/* --shots 60,120: the pictures with these numbers as files */
static void shot(int w, int h) {
    const char *p = options.shots;
    while (p && *p) {
        if ((unsigned)strtoul(p, (char **)&p, 10) == blanks) {
            char name[64];
            SDL_Surface *s = SDL_CreateSurfaceFrom(w, h, SDL_PIXELFORMAT_RGBA32, pixels, w * 4);
            snprintf(name, sizeof name, "shot_%05u.bmp", blanks);
            SDL_SaveBMP(s, name);
            SDL_DestroySurface(s);
        }
        p += *p == ',';
    }
}

static void show(void) {
    static int have_w, have_h;
    SDL_FRect to;
    int w, h, ww, wh;
    if (!gpu_display_rgba(pixels, &w, &h)) {
        SDL_RenderClear(renderer);
        SDL_RenderPresent(renderer);
        return;
    }
    if (!picture || w != have_w || h != have_h) {
        SDL_DestroyTexture(picture);
        picture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, w, h);
        SDL_SetTextureScaleMode(picture, SDL_SCALEMODE_NEAREST);
        have_w = w;
        have_h = h;
    }
    SDL_UpdateTexture(picture, 0, pixels, w * 4);
    /* as on a TV: 4 to 3, whatever the number of dots */
    SDL_GetRenderOutputSize(renderer, &ww, &wh);
    to.w = ww * 3 > wh * 4 ? wh * 4 / 3.0f : ww;
    to.h = to.w * 3 / 4;
    to.x = (ww - to.w) / 2;
    to.y = (wh - to.h) / 2;
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    SDL_RenderTexture(renderer, picture, 0, &to);
    SDL_RenderPresent(renderer);
    shot(w, h);
}

void video_blank(void) {
    Uint64 now;
    blanks++;
    events();
    if (!options.fast || blanks % 256 == 0 || wanted()) {       /* (in a hurry: shows only some) */
        show();
    }
    if (options.frames && blanks >= (unsigned)options.frames) {
        host_end(0);
    }
    if (!options.fast) {
        next += (Uint64)(SDL_NS_PER_SECOND / BLANKS);
        now = SDL_GetTicksNS();
        if (now < next) {
            SDL_DelayPrecise(next - now);
        } else if (now - next > SDL_NS_PER_SECOND / 4) {
            next = now;                         /* the computer was busy or asleep: does not catch up */
        }
    }
}
