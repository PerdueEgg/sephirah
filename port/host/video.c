/* The window, the picture, the pad and the time, with SDL. */
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include "host.h"
#include "controls.h"
#include "gpu.h"
#include "settings.h"
#include "controls_host.h"
#include "../render/render.h"
#include "../text/text.h"
#include "slot.h"
#include "pace.h"
#include "film_look.h"
#include <string.h>

#define BLANKS 59.826                           /* a second, on the console without interlace */

static SDL_Window *window;
static SDL_Renderer *renderer;
static SDL_Texture *picture;
static unsigned blanks;
static Uint64 next;
static unsigned char pixels[1024 * 512 * 4];

static int modern;                              /* OpenGL shows the picture (port/render); without it SDL does, and there is only the console's own picture */

static int window_was, shape_was;               /* the settings that the window has its size from */

int video_window_wide(void) {
    static const int shapes[][2] = {{16, 9}, {16, 10}, {16, 9}, {21, 9}, {32, 9}, {4, 3}};
    return settings.window * shapes[settings.aspect][0] / shapes[settings.aspect][1];
}

#ifdef __linux__
/* the window's picture: the one of 64 dots in sephirah.ico (Windows takes it out of the program by itself) */
static void show_icon(void) {
    extern const unsigned char text_icon[];
    static unsigned dots[64 * 64];
    int i, y;
    for (i = 0; i < text_icon[4]; i++) {
        const unsigned char *e = text_icon + 6 + 16 * i;
        const unsigned char *d = text_icon + (e[12] | e[13] << 8 | e[14] << 16) + 40;
        SDL_Surface *s;
        if (e[0] != 64) {
            continue;
        }
        for (y = 0; y < 64; y++) {              /* the lowest line comes first */
            memcpy(dots + 64 * y, d + 256 * (63 - y), 256);
        }
        s = SDL_CreateSurfaceFrom(64, 64, SDL_PIXELFORMAT_ARGB8888, dots, 256);
        if (s) {
            SDL_SetWindowIcon(window, s);
            SDL_DestroySurface(s);
        }
    }
}
#else
#define show_icon()
#endif

int video_start(void) {
    SDL_SetAppMetadata("Sephirah", SEPHIRAH_VERSION, "io.github.perdueegg.sephirah");
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
        host_log("SDL: %s", SDL_GetError());
        return 0;
    }
    window_was = settings.window;
    shape_was = settings.aspect;
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    window = SDL_CreateWindow("Sephirah " SEPHIRAH_VERSION, video_window_wide(), settings.window, SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | (settings.fullscreen ? SDL_WINDOW_FULLSCREEN : 0));
    if (window) {
        show_icon();
        modern = render_start(window);
        if (modern) {
#ifdef __linux__
            host_log("shown through %s", SDL_GetCurrentVideoDriver());
#endif
            next = SDL_GetTicksNS();
            return 1;
        }
        SDL_DestroyWindow(window);
    } else {
        host_log("OpenGL: %s", SDL_GetError());
    }
    if ( !SDL_CreateWindowAndRenderer("Sephirah " SEPHIRAH_VERSION, video_window_wide(), settings.window, SDL_WINDOW_RESIZABLE | (settings.fullscreen ? SDL_WINDOW_FULLSCREEN : 0), &window, &renderer)) {
        host_log("SDL: %s", SDL_GetError());
        return 0;
    }
    show_icon();
    host_log("SDL: %s, %s", SDL_GetCurrentVideoDriver(), SDL_GetRendererName(renderer));
    next = SDL_GetTicksNS();
    return 1;
}

EITHER_SIDE unsigned video_blanks(void) { return blanks; }

/* The settings have changed. */
void video_apply(void) {
    static int smooth_was = -1;
    int full = (SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN) != 0;
    if (full != settings.fullscreen) {
        SDL_SetWindowFullscreen(window, settings.fullscreen);
    }
    if ((window_was != settings.window || shape_was != settings.aspect) && !menu_in_setup()) {      /* (the setup stays as it is until it is over) */
        shape_was = settings.aspect;
        window_was = settings.window;
        SDL_SetWindowSize(window, video_window_wide(), settings.window);
        SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
    }
    if (modern) {
        render_settings();
    }
    if (picture && smooth_was != settings.smooth) {
        smooth_was = settings.smooth;
        SDL_SetTextureScaleMode(picture, settings.smooth ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST);
    }
}

static unsigned ticks;                          /* pictures, and those that the menu shows while the game stands still */
/* For tests: a file with lines "picture, buttons in hexadecimal, how many pictures". 10000 = F1; in the menu the directions, circle and cross are its own. */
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
        if (ticks >= list[i].from && ticks < list[i].from + list[i].count) {
            r |= list[i].buttons;
        }
    }
    return r;
}

unsigned controls_ticks(void) { return ticks; }
unsigned controls_test(void) { return options.keys ? keys_from_file() : 0; }

static void events(void) {
    SDL_Event e;
    Uint64 since = SDL_GetTicksNS();
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_EVENT_QUIT) {
            host_end(0);
        } else if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat &&
                   (e.key.scancode == SDL_SCANCODE_F11 || (e.key.scancode == SDL_SCANCODE_RETURN && (e.key.mod & SDL_KMOD_ALT)))) {
            settings.fullscreen = !(SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN);
            video_apply();
            settings_save();
        } else if (e.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED && modern) {
            render_settings();
        } else if (menu_event(&e)) {
            if (e.type == SDL_EVENT_MOUSE_BUTTON_UP) {
                controls_event(&e);
            }
        } else {
            controls_event(&e);
        }
    }
    pace_part(PACE_WINDOW, since);
}

static int wanted(void) {                       /* is this picture one for a file? */
    const char *p = options.shots;
    while (p && *p) {
        if ((unsigned)strtoul(p, (char **)&p, 10) == ticks) {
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
        if ((unsigned)strtoul(p, (char **)&p, 10) == ticks) {
            char name[64];
            SDL_Surface *s = modern ? render_read() : menu_open() ? SDL_RenderReadPixels(renderer, 0) : SDL_CreateSurfaceFrom(w, h, SDL_PIXELFORMAT_RGBA32, pixels, w * 4);
            snprintf(name, sizeof name, "shot_%05u.bmp", ticks);
            SDL_SaveBMP(s, name);
            SDL_DestroySurface(s);
        }
        p += *p == ',';
    }
}

/* What is written over a film, for OpenGL: SDL draws it into a picture of its own. new: it is not as it was */
static SDL_Surface *words_picture(int w, int h, const float at[4], int *new) {
    static SDL_Surface *s;
    static SDL_Renderer *own;
    static unsigned was;
    static float was_at[4];
    unsigned words = film_words_state();
    if (!words) {
        was = 0;
        return 0;
    }
    if (words == was && s && s->w == w && s->h == h && !memcmp(at, was_at, sizeof was_at)) {
        *new = 0;
        return s;
    }
    *new = 1;
    was = words;
    memcpy(was_at, at, sizeof was_at);
    if (!s || s->w != w || s->h != h) {
        menu_forget();
        SDL_DestroyRenderer(own);
        SDL_DestroySurface(s);
        s = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_RGBA32);
        own = SDL_CreateSoftwareRenderer(s);
    }
    SDL_SetRenderDrawBlendMode(own, SDL_BLENDMODE_NONE);
    SDL_SetRenderDrawColor(own, 0, 0, 0, 0);
    SDL_RenderClear(own);
    film_words_draw(own, at);
    SDL_RenderPresent(own);
    return s;
}

static double clock_is;                         /* in the console's pictures, with parts of one; stands still with the menu */

static int film_there(int *w, int *h) {          /* one of the Saturn's films: not from the console's memory */
    const unsigned char *film = saturn_film_picture(w, h);
    if (film) {
        memcpy(pixels, film, *w * *h * 4);
    }
    return film ? FILM_SATURN : 0;
}

/* Only the films have 24 bits a dot. */
static int film_is(const GpuDisplay *d, int w, int h) { return d->rgb24 && w == 320 && h == 240 ? FILM_PS1 : 0; }

/* The small displays stay inside what is seen of a film. */
static void inside(float at[4], int film) {
    if (film) {
        at[1] += at[3] * FILM_BARS / 240;
        at[3] -= at[3] * FILM_BARS / 120;
    }
}

static void show_modern(void) {
    int w = 0, h = 0, ww, wh, new = 0, film = film_there(&w, &h);
    float at[4];
    Uint64 since = SDL_GetTicksNS();
    SDL_Surface *over;
    GpuDisplay d;
    if (SDL_GetWindowFlags(window) & SDL_WINDOW_MINIMIZED) {       /* nobody sees it: no work for the graphics chip */
        return;
    }
    gpu_get_display(&d);
    if (!film && (!render_on() || d.rgb24)) {
        gpu_display_rgba(pixels, &w, &h);
        film = film_is(&d, w, h);
        film_words_clean(pixels, w, h);
    }
    if (film) {
        film_look(pixels, w, h);
    }
    SDL_GetWindowSizeInPixels(window, &ww, &wh);
    controls_where(at);
    over = words_picture(ww, wh, at, &new);
    if (menu_open()) {
        menu_draw(0, ww, wh);
    } else {
        inside(at, film);
        slot_draw(0, at);
        pace_draw(0, at);
    }
    render_show(w && h ? pixels : 0, w, h, over, new, clock_is, film);
    if (wanted()) {
        shot(w, h);
    }
    pace_part(PACE_DRAWING, since);
    since = SDL_GetTicksNS();
    SDL_GL_SwapWindow(window);
    pace_part(PACE_SCREEN, since);
}

static void show(void) {
    static int have_w, have_h;
    SDL_FRect to, seen;
    float form, at[4];
    int w, h, ww, wh, film;
    if (modern) {
        show_modern();
        return;
    }
    film = film_there(&w, &h);
    if (!film && !gpu_display_rgba(pixels, &w, &h)) {
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        SDL_RenderClear(renderer);
        if (menu_open()) {
            SDL_GetRenderOutputSize(renderer, &ww, &wh);
            menu_draw(renderer, ww, wh);
        }
        SDL_RenderPresent(renderer);
        return;
    }
    if (!film) {
        GpuDisplay d;
        gpu_get_display(&d);
        film = film_is(&d, w, h);
        film_words_clean(pixels, w, h);
    }
    seen = (SDL_FRect){0, 0, w, h};
    if (film) {                                 /* (as in port/render/render.c) */
        int rest = film == FILM_SATURN ? 2 : 0;
        film_look(pixels, w, h);
        seen = (SDL_FRect){0, FILM_BARS, w - rest, h - 2 * FILM_BARS - rest};
    }
    if (!picture || w != have_w || h != have_h) {
        SDL_DestroyTexture(picture);
        picture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, w, h);
        SDL_SetTextureScaleMode(picture, settings.smooth ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST);
        have_w = w;
        have_h = h;
    }
    SDL_UpdateTexture(picture, 0, pixels, w * 4);
    /* square dots, or 4 to 3 as on a TV */
    SDL_GetRenderOutputSize(renderer, &ww, &wh);
    form = film ? film_look_shape() * seen.w / w * h / seen.h : settings.aspect == 5 ? 4 / 3.0f : w / (float)h;
    to.w = ww > wh * form ? wh * form : ww;
    to.h = to.w / form;
    to.x = (ww - to.w) / 2;
    to.y = (wh - to.h) / 2;
    {                                           /* where the whole picture would be */
        float dot_wide = to.w / seen.w, dot_high = to.h / seen.h;
        at[0] = to.x, at[1] = to.y - seen.y * dot_high, at[2] = w * dot_wide, at[3] = h * dot_high;
        controls_picture(at[0], at[1], at[2], at[3], w, h, 1);
    }
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    SDL_RenderTexture(renderer, picture, &seen, &to);
    film_words_draw(renderer, at);
    if (!menu_open()) {
        inside(at, film);
        slot_draw(renderer, at);
        pace_draw(renderer, at);
    }
    if (menu_open()) {
        menu_draw(renderer, ww, wh);
        shot(w, h);
        SDL_RenderPresent(renderer);
        return;
    }
    SDL_RenderPresent(renderer);
    shot(w, h);
}

/* F1 or both sticks: the settings, and the game waits here until they are closed. */
static void menu_run(void);
static unsigned menu_held(unsigned test) {
    static const int own[7][2] = {{0x1000, SDL_GAMEPAD_BUTTON_DPAD_UP}, {0x4000, SDL_GAMEPAD_BUTTON_DPAD_DOWN}, {0x8000, SDL_GAMEPAD_BUTTON_DPAD_LEFT},
        {0x2000, SDL_GAMEPAD_BUTTON_DPAD_RIGHT}, {0x20, SDL_GAMEPAD_BUTTON_SOUTH}, {0x40, SDL_GAMEPAD_BUTTON_EAST}, {0x800, SDL_GAMEPAD_BUTTON_START}};
    unsigned held = 0;
    int i, accept = settings.swap_accept ? SDL_GAMEPAD_BUTTON_EAST : SDL_GAMEPAD_BUTTON_SOUTH;
    for (i = 0; i < 21; i++) {
        held |= controls_button(i) ? 1u << i : 0;
    }
    for (i = 0; i < (menu_live() ? 7 : 6); i++) {
        held |= test & own[i][0] ? 1u << (own[i][0] == 0x20 ? accept : own[i][0] == 0x40 ? SDL_GAMEPAD_BUTTON_SOUTH + SDL_GAMEPAD_BUTTON_EAST - accept : own[i][1]) : 0;
    }
    return held | controls_menu_stick();
}

static void menu(void) {
    static unsigned was;
    unsigned test = controls_test();
    SDL_Gamepad *pad = controls_gamepad();
    controls_tick(window, menu_open());
    if ((test & 0x10000 & ~was) || (pad && SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_LEFT_STICK) && SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_RIGHT_STICK))) {
        menu_key();
    }
    was = test;
    if (menu_live()) {
        menu_buttons(menu_held(options.keys ? test : 0));
        menu_scroll(controls_scroll());
    } else if (menu_open()) {
        menu_run();
        was = controls_test();
    }
}

static void menu_run(void) {
    static unsigned was;
    unsigned test;
    was = controls_test();
    audio_pause(1);
    while (menu_open()) {
        ticks++;
        events();
        controls_tick(window, menu_open());
        test = options.keys ? keys_from_file() : 0;
        menu_buttons(menu_held(test));
        menu_scroll(controls_scroll());
        if (test & 0x10000 & ~was && menu_open()) {
            menu_key();
        }
        was = test;
        if (options.frames && ticks >= (unsigned)options.frames) {
            host_end(0);
        }
        show();
        SDL_Delay(options.fast ? 0 : 15);
    }
    controls_let_go();
    audio_pause(0);
    pace_begin();
    next = SDL_GetTicksNS();
}

/* The setup, before there is a game: only the menu, on black. */
void video_setup(int new) {
    menu_setup(new);
    menu_run();
    video_apply();
}

static Uint64 last_shown, last_through, last_took;      /* when it began, when it was through, how long that was */
static int may_breathe;

static Uint64 screen_each(void) {               /* how long the screen shows a picture */
    static unsigned asked;
    static Uint64 each;
    if (!each || blanks - asked > 60) {         /* (the window may be on another one now) */
        const SDL_DisplayMode *mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window));
        double rate = mode && mode->refresh_rate > 20 ? mode->refresh_rate : 60;
        each = (Uint64)(SDL_NS_PER_SECOND / rate);
        asked = blanks;
        pace_refresh(rate);
    }
    return each;
}

/* The game works out a picture of the world in one go, 20 or 30 times a second. In town that takes longer than the screen shows a picture: without this the motion would stop for a moment each
 * time. (The last two pictures of the game are whole meanwhile: port/render/render.c.)
 * The game's speed is more important: it works at least as long as a picture takes to show before there is another one, and none is shown when it is late already. */
EITHER_SIDE void video_breathe(void) {
    Uint64 now, each;
    SDL_Event e;
    if (!may_breathe) {
        return;
    }
    now = SDL_GetTicksNS();
    each = screen_each();
    if (now < last_shown + each || now < last_through + last_took || now > next + 3 * SDL_NS_PER_SECOND / 120) {
        return;
    }
    may_breathe = 0;
    last_shown = now;
    if (controls_captured()) {                  /* only the mouse: all else waits until the game asks */
        SDL_PumpEvents();
        while (SDL_PeepEvents(&e, 1, SDL_GETEVENT, SDL_EVENT_MOUSE_MOTION, SDL_EVENT_MOUSE_MOTION) > 0) {
            controls_event(&e);
        }
    }
    clock_is = blanks + 1 + (now > next ? (double)(now - next) * BLANKS / SDL_NS_PER_SECOND : 0);
    show();
    pace_shown();
    last_through = SDL_GetTicksNS();
    last_took = last_through - now;
    pace_not(last_took);
    may_breathe = 1;
}

/* As many pictures as the screen shows, until the console's next one is due. */
static void show_often(Uint64 start, Uint64 end) {
    static int left_out;
    Uint64 each = screen_each(), now;
    if (next != start) {                        /* the menu was open */
        start = next;
        end = start + (Uint64)(SDL_NS_PER_SECOND / BLANKS);
    }
    now = SDL_GetTicksNS();
    if (now > end && ++left_out < 6) {          /* the computer cannot do so many: the game's speed is more important */
        return;
    }
    left_out = 0;
    do {
        now = SDL_GetTicksNS();
        if (now < last_shown + each * 9 / 10) {       /* the screen does not make us wait */
            SDL_DelayPrecise(last_shown + each - now);
            now = SDL_GetTicksNS();
        }
        last_shown = now;
        clock_is = blanks + (now > start ? (double)(now - start) / (end - start) : 0);
        if (controls_captured()) {              /* the picture turns with the mouse at once */
            events();
        }
        show();
        pace_shown();
        now = last_through = SDL_GetTicksNS();
        last_took = now - last_shown;
    } while (now + each / 2 < end);
}

EITHER_SIDE void video_blank(void) {
    static int swap_was = -1;
    int often = modern && settings.motion && !options.fast;
    Uint64 now, start = next, one = (Uint64)(SDL_NS_PER_SECOND / BLANKS);
    may_breathe = 0;
    pace_game(0);
    blanks++;
    ticks++;
    clock_is = blanks;
    events();
    menu();
    if (modern && often != swap_was) {
        swap_was = often;
        SDL_GL_SetSwapInterval(often);
    }
    if (often) {
        show_often(start, start + one);
    } else if (!options.fast || blanks % 256 == 0 || wanted()) {       /* (in a hurry: shows only some) */
        show();
    }
    if (options.frames && ticks >= (unsigned)options.frames) {
        host_end(0);
    }
    if (!options.fast) {
        next += one;
        now = SDL_GetTicksNS();
        if (now < next) {
            SDL_DelayPrecise(next - now);
        } else if (now - next > SDL_NS_PER_SECOND / 4) {
            next = now;                         /* the computer was busy or asleep: does not catch up */
        }
    }
    if (!often) {
        pace_shown();
    }
    pace_blank();
    may_breathe = often;
    pace_game(1);
}
