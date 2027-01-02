/* Keyboard, mouse and controller. What the player does (settings.h) becomes a button of the console by what the game is doing. The game knows the console's fourteen buttons and two sticks; what is new (walking in any direction, looking around) goes to
 * port/sdk/walk.c directly. The speeds, the dead zone and the curve of the sticks are zeptar's (port/platform/sticks.c, MIT License). */
#include <SDL3/SDL.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "controls.h"
#include "controls_host.h"
#include "host.h"
#include "settings.h"

static SDL_Window *window;
static SDL_Gamepad *pad;
static unsigned mouse_down, wheel[2], wheel_since[2];          /* a bit for each of the mouse's buttons; the wheel: up, down: how many notches wait */
static float mouse_turn, mouse_look;                            /* degrees that the game does not know yet */
static int captured, stage_there;
static unsigned doing_at[3], moves_at;
static unsigned yes_button = 0x20, items_button = 0x10, back_button = 0x40, map_button = 0x40, sort_button = 0x80;
static unsigned not_yet, was;                                   /* held when something else began: counts again once it has been let go */
static unsigned escape_is, start_is;
static int what_before;

static unsigned auto_button;
EITHER_SIDE void controls_auto(unsigned button) { auto_button = button; }
EITHER_SIDE int controls_stage(void) { return stage_there; }
int controls_captured(void) { return captured; }

/* ---- what the game is doing ---- */

EITHER_SIDE void controls_doing(int what, const unsigned short buttons[5]) {
    doing_at[what] = video_blanks() + 1;
    yes_button = buttons[0];
    items_button = buttons[1];
    back_button = buttons[2];
    map_button = buttons[3];
    sort_button = buttons[4];
    stage_there = 1;
}

void controls_left(void) {
    stage_there = 0;
    memset(doing_at, 0, sizeof doing_at);
    yes_button = 0x20, items_button = 0x10, back_button = map_button = 0x40, sort_button = 0x80;    /* the other programs know nothing else */
}

/* ---- the pointer in the game's menus ---- */

static struct { float x, y, wide, high, dots_wide, dots_high, across; } picture;
static float point_x, point_y;                  /* in the window */
static int point_moved, point_over, point_click, point_asked, hidden = 1;      /* point_click: 1 + how often had been asked when it came */
static unsigned asked_at, yes_from, point_yes = 0x20;

void controls_picture(float x, float y, float wide, float high, float dots_wide, float dots_high, float across) {
    picture.x = x, picture.y = y, picture.wide = wide, picture.high = high;
    picture.dots_wide = dots_wide, picture.dots_high = dots_high, picture.across = across;
}

void controls_where(float at[4]) { at[0] = picture.x, at[1] = picture.y, at[2] = picture.wide, at[3] = picture.high; }

static int pointing(void) { return asked_at && video_blanks() + 1 - asked_at < 8 && !hidden && !captured; }

EITHER_SIDE int controls_pointer(int *x, int *y, unsigned yes) {
    float at = picture.wide > 0 ? (point_x - picture.x) / picture.wide * picture.dots_wide : 0;
    int moved = point_moved || point_click;     /* a click also chooses what lies under it */
    asked_at = video_blanks() + 1;
    point_yes = yes;
    if (hidden || captured || picture.wide <= 0 || !settings.modern) {
        return 0;
    }
    *x = (int)floorf(picture.dots_wide / 2 + (at - picture.dots_wide / 2) * picture.across);
    *y = (int)floorf((point_y - picture.y) / picture.high * picture.dots_high);
    point_moved = 0;
    point_asked++;
    point_over = 0;
    return moved ? 3 : 1;
}

EITHER_SIDE void controls_over(int is) { point_over = is; }

static int left_down;
EITHER_SIDE int controls_mouse_held(void) { return left_down; }

static int click_starts;
static unsigned start_from;
EITHER_SIDE void controls_click_starts(int is) { click_starts = is; }

EITHER_SIDE int controls_clicked(void) {
    int is = point_click != 0;
    point_click = 0;
    return is;
}

static int lately(int what) { return doing_at[what] && video_blanks() + 1 - doing_at[what] < 8; }
static int doing(void) { return lately(DOING_PLAY) ? DOING_PLAY : lately(DOING_MENU) ? DOING_MENU : DOING_OTHER; }

static int notches;
static unsigned wheel_asked;
static int wheel_taken(void) { return wheel_asked && video_blanks() + 1 - wheel_asked < 8; }

/* ---- keys ---- */

/* --press "900 26 10, 950 43 3": the key with this number (SDL's, or as in settings.h; 2000 + a controller's button; 2100 + 2 x an axis, 1 more = to the left or up) is down from this picture on for so many. For tests. */
static int pressed(int key) {
    const char *p = options.press;
    int from, which, count, used;
    while (p && sscanf(p, "%d %d %d%n", &from, &which, &count, &used) == 3) {
        if (which == key && (int)controls_ticks() >= from && (int)controls_ticks() < from + count) {
            return 1;
        }
        p += used;
        p += strspn(p, ", ");
    }
    return 0;
}

static float axis(SDL_GamepadAxis a) {
    float v = pad ? SDL_GetGamepadAxis(pad, a) / 32767.0f : 0;
    if (options.press && (pressed(2100 + 2 * a) || pressed(2101 + 2 * a))) {
        return pressed(2100 + 2 * a) ? 1 : -1;
    }
    return v < -1 ? -1 : v;
}

static int notch[2];                            /* on a floor: how many of the wheel's wait, up and down */
static unsigned notch_since[2];
static int down(int key) {
    if (options.press && pressed(key)) {
        return 1;
    }
    if (key == WHEEL_UP || key == WHEEL_DOWN) {
        return video_blanks() - notch_since[key - WHEEL_UP] < 3;
    }
    if (key >= MOUSE_FIRST) {
        return mouse_down >> (key - MOUSE_FIRST) & 1;
    }
    if (key == SDL_SCANCODE_RETURN && (SDL_GetModState() & SDL_KMOD_ALT)) {
        return 0;
    }
    return key > 0 && SDL_GetKeyboardState(0)[key];
}

static int pad_down(int button) {
    if (options.press && button >= 0 && pressed(2000 + button)) {
        return 1;
    }
    return !pad || button < 0 ? 0 : button == TRIGGER_LEFT ? axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > 0.25f : button == TRIGGER_RIGHT ? axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > 0.25f
           : SDL_GetGamepadButton(pad, button);
}

int controls_button(int button) { return pad_down(button); }

static int is_held(int action) {
    const int *b = settings.binds[action];
    return down(b[0]) || down(b[1]) || pad_down(b[2]) || pad_down(b[3]);
}

/* A key can mean one thing on a floor and another in a menu. What was held when the one ended does nothing in the other until it has been let go. */
static unsigned char over[ACTIONS];
static int does(int action) { return !over[action] && is_held(action); }

static unsigned buttons_now(int what) {
    static const struct { int action; unsigned button; } play[] = {{PAUSE, 0x800}, {TURN_LEFT, 0x8000}, {TURN_RIGHT, 0x2000}}, original[] = {{MOVE_AHEAD, 0x1000}, {MOVE_BACK, 0x4000}, {MOVE_LEFT, 4}, {MOVE_RIGHT, 8}},
        menus[] = {{PAUSE, 0x800}, {MENU_UP, 0x1000}, {MENU_DOWN, 0x4000}, {MENU_LEFT, 0x8000}, {MENU_RIGHT, 0x2000}, {PAGE_BACK, 4}, {PAGE_NEXT, 8}};
    unsigned is = (does(PLAIN_L2) ? 1 : 0) | (does(PLAIN_R2) ? 2 : 0) | (does(PLAIN_SELECT) ? 0x100 : 0);
    int i;
    if (what == DOING_PLAY) {
        for (i = 0; i < 3; i++) {
            is |= does(play[i].action) ? play[i].button : 0;
        }
        for (i = 0; i < 4 && !settings.modern; i++) {           /* (else controls_moves) */
            is |= does(original[i].action) ? original[i].button : 0;
        }
        return is | (does(ATTACK) ? yes_button : 0) | (does(ITEMS) ? items_button : 0) | (does(MAP) ? map_button : 0);
    }
    for (i = 0; i < 7; i++) {
        is |= does(menus[i].action) ? menus[i].button : 0;
    }
    is |= does(SORT) ? sort_button : 0;
    if (does(ACCEPT) || (stage_there && what == DOING_OTHER && does(ATTACK) && !does(CANCEL))) {        /* a talk in a scene goes on with the button to strike as well */
        return is | yes_button;
    }
    if (does(CANCEL) || (what == DOING_MENU && !(is & (4 | 8)) && (does(ITEMS) || does(MAP)))) {     /* what opened the bag or the map also closes it */
        return is | back_button;
    }
    return is | (what == DOING_OTHER && does(ITEMS) ? items_button : 0);
}

/* ---- the thing to throw (port/sdk/quick.c) ---- */

static int item_steps;
static unsigned throw_at;                       /* 1 + when */

static void items_now(int what) {
    static int was_down[3];
    int i;
    for (i = 0; i < 2; i++) {                   /* a notch: held for three pictures, then let go for three, like in the menus */
        if (what != DOING_PLAY) {
            notch[i] = 0;
        } else if (notch[i] && video_blanks() - notch_since[i] >= 6) {
            notch[i]--;
            notch_since[i] = video_blanks();
        }
    }
    for (i = 0; i < 3; i++) {
        int is = what == DOING_PLAY && does(THROW + i);
        if (is && !was_down[i]) {
            item_steps += (i == ITEM_NEXT - THROW) - (i == ITEM_BACK - THROW);
            throw_at = i ? throw_at : video_blanks() + 1;
        }
        was_down[i] = is;
    }
    if (what != DOING_PLAY) {
        item_steps = throw_at = 0;
    }
}

EITHER_SIDE int controls_items(void) {
    int is = item_steps;
    item_steps = 0;
    return is;
}

EITHER_SIDE int controls_throw(int can) {
    int is = throw_at && video_blanks() + 1 - throw_at < 15;
    throw_at = is && !can ? throw_at : 0;
    return is && can;
}

static int is_wheel(int action, int key) { return settings.binds[action][0] == key || settings.binds[action][1] == key; }
static void wheel_on_floor(int by) {            /* up = more than 0 */
    int i = by < 0, n = abs(by), key = i ? WHEEL_DOWN : WHEEL_UP;
    if (is_wheel(ITEM_BACK, key) || is_wheel(ITEM_NEXT, key)) {     /* as fast as it turns */
        item_steps += is_wheel(ITEM_NEXT, key) ? n : -n;
    } else {
        notch[i] = notch[i] + n > 3 ? 3 : notch[i] + n;
    }
}

/* 0 in the dead zone, then 0 to 1 */
static void stick(float *x, float *y, float curve) {
    float dead = settings.dead_zone / 100.0f, length = sqrtf(*x * *x + *y * *y), by;
    if (length <= dead) {
        *x = *y = 0;
        return;
    }
    by = (length - dead) / (1 - dead);
    by = powf(by > 1 ? 1 : by, curve) / length;
    *x *= by;
    *y *= by;
}

/* ---- the sticks in menus ---- */

unsigned controls_menu_stick(void) {
    static unsigned is;
    float x = axis(SDL_GAMEPAD_AXIS_LEFTX), y = axis(SDL_GAMEPAD_AXIS_LEFTY), far_ = fmaxf(fabsf(x), fabsf(y));
    if (far_ < (is ? 0.35f : 0.5f)) {           /* it lets go later than it takes hold: no second step from a hand that trembles */
        is = 0;
    } else if (!is || far_ > 0.5f) {
        is = 1u << (fabsf(y) >= fabsf(x) ? y < 0 ? SDL_GAMEPAD_BUTTON_DPAD_UP : SDL_GAMEPAD_BUTTON_DPAD_DOWN : x < 0 ? SDL_GAMEPAD_BUTTON_DPAD_LEFT : SDL_GAMEPAD_BUTTON_DPAD_RIGHT);
    }
    return is;
}

/* The farther it is pushed, the faster: 5 to 20 notches a second. */
int controls_scroll(void) {
    static float way;
    float y = axis(SDL_GAMEPAD_AXIS_RIGHTY), by = (fabsf(y) - 0.4f) / 0.6f;
    int n;
    if (by <= 0) {
        way = 0;
        return 0;
    }
    if (way == 0 || (way > 0) != (y > 0)) {     /* the first one at once */
        way = y > 0 ? 0.001f : -0.001f;
        return y > 0 ? 1 : -1;
    }
    way += (y > 0 ? 1 : -1) * (5 + 15 * (by > 1 ? 1 : by)) / 60;
    n = (int)way;
    way -= n;
    way = way == 0 ? y > 0 ? 0.001f : -0.001f : way;
    return n;
}

EITHER_SIDE unsigned controls_pad(int *plain, unsigned char sticks[4]) {
    static const unsigned arrows[2] = {0x1000, 0x4000};
    unsigned held = 0, now = video_blanks(), test = controls_test() & 0xffff;
    int i, what = doing(), focus = SDL_GetKeyboardFocus() == window;
    if (what != what_before) {                  /* walking goes on */
        for (i = what == DOING_PLAY ? LOOK_LEVEL + 1 : 0; i < ACTIONS; i++) {
            over[i] = 1;
        }
    }
    for (i = 0; i < ACTIONS; i++) {
        over[i] &= is_held(i);
    }
    items_now(what);
    held |= buttons_now(what);
    if (point_click && !pointing()) {
        point_click = 0;
    } else if (point_click && point_asked > point_click) {      /* the menu has seen where it came */
        yes_from = point_over ? now : yes_from;
        point_click = 0;
    }
    held |= click_starts && start_from && now - start_from < 5 ? 0x800 : 0;
    held |= yes_from && now - yes_from < 5 ? point_yes : 0;
    *plain = !pad;
    sticks[0] = sticks[1] = sticks[2] = sticks[3] = 0x80;
    if (pad && !(settings.modern && what == DOING_PLAY)) {
        static const SDL_GamepadAxis axes[4] = {SDL_GAMEPAD_AXIS_RIGHTX, SDL_GAMEPAD_AXIS_RIGHTY, SDL_GAMEPAD_AXIS_LEFTX, SDL_GAMEPAD_AXIS_LEFTY};
        for (i = 0; i < 4; i++) {
            sticks[i] = (unsigned char)((axis(axes[i]) + 1) * 127.5f);
        }
    }
    i = what == DOING_PLAY ? 0 : controls_scroll();
    if (i && wheel_taken()) {
        notches += i;
    } else if (i) {
        wheel[i > 0] = 1;
    }
    if (what != DOING_PLAY) {
        for (i = 0; i < 2; i++) {               /* a notch of the wheel: held for three pictures, then let go for three */
            if (wheel[i] && now - wheel_since[i] >= 6) {
                wheel[i]--;
                wheel_since[i] = now;
            }
            held |= now - wheel_since[i] < 3 ? arrows[i] : 0;
        }
    }
    if ((focus || options.press) && down(SDL_SCANCODE_ESCAPE)) {        /* always: back, or the game's pause. What it is when it is pressed, it stays. */
        escape_is = escape_is ? escape_is : what == DOING_MENU ? back_button : stage_there ? 0x800 : 0x840;
        held |= escape_is;
    } else {
        escape_is = 0;
    }
    if (settings.modern && held & 0x800 && !(escape_is & 0x800)) {      /* Enter chooses in the bag, where Start would stop the game */
        start_is = start_is ? start_is : what == DOING_MENU ? yes_button : 0x800;
        held = (held & ~0x800) | start_is;
    } else {
        start_is = 0;
    }
    if (what != what_before) {
        if (what != DOING_PLAY) {
            not_yet |= was | (held & 0xf000);
        }
        what_before = what;
    }
    was = held;
    not_yet &= held;
    held &= ~not_yet;
    held |= auto_button && now / 6 & 1 ? auto_button : 0;
    return ~(held | test) & 0xffff;
}

void controls_let_go(void) {
    not_yet = 0xffff;
    memset(over, 1, sizeof over);
}

/* ---- walking and looking ---- */

EITHER_SIDE void controls_moves(Moves *m) {
    unsigned now = video_blanks(), test = controls_test();
    float time = (now - moves_at) / 59.826f, x = axis(SDL_GAMEPAD_AXIS_LEFTX), y = axis(SDL_GAMEPAD_AXIS_LEFTY), fast = 200 * settings.stick_speed / 100.0f;
    time = time > 0.1f ? 0.05f : time;
    moves_at = now;
    memset(m, 0, sizeof *m);
    stick(&x, &y, 1);
    m->ahead = does(MOVE_AHEAD) - does(MOVE_BACK) - y + !!(test & 0x20000) - !!(test & 0x40000);
    m->side = does(MOVE_RIGHT) - does(MOVE_LEFT) + x + !!(test & 0x100000) - !!(test & 0x80000);
    m->ahead = m->ahead < -1 ? -1 : m->ahead > 1 ? 1 : m->ahead;
    m->side = m->side < -1 ? -1 : m->side > 1 ? 1 : m->side;
    x = axis(SDL_GAMEPAD_AXIS_RIGHTX);
    y = axis(SDL_GAMEPAD_AXIS_RIGHTY);
    stick(&x, &y, 1.6f);
    m->turn = x * fast * time;
    m->look = (settings.stick_invert ? y : -y) * fast * 0.6f * time + (does(LOOK_UP) - does(LOOK_DOWN) + !!(test & 0x200000) - !!(test & 0x400000)) * 90 * time;
    m->level = does(LOOK_LEVEL);
    m->mouse_turn = mouse_turn;
    m->mouse_look = mouse_look;
    mouse_turn = mouse_look = 0;
}

static unsigned still_at;
EITHER_SIDE void controls_still(void) { still_at = video_blanks() + 1; }
void controls_mouse(float *turn, float *look) {
    int is = doing() == DOING_PLAY && !(still_at && video_blanks() + 1 - still_at < 8);
    *turn = is ? mouse_turn : 0;
    *look = is && settings.look ? mouse_look : 0;           /* (else the game takes no notice of it) */
}

/* ---- the mouse ---- */

EITHER_SIDE int controls_wheel(void) {
    int is = wheel_taken() ? notches : 0;
    wheel_asked = video_blanks() + 1;
    wheel[0] = wheel[1] = 0;
    notches = 0;
    return is;
}

void controls_event(const SDL_Event *e) {
    if ((e->type == SDL_EVENT_MOUSE_BUTTON_DOWN || e->type == SDL_EVENT_MOUSE_BUTTON_UP) && e->button.button == SDL_BUTTON_LEFT) {
        left_down = e->type == SDL_EVENT_MOUSE_BUTTON_DOWN;
        start_from = left_down && click_starts ? video_blanks() : start_from;
    } else if (e->type == SDL_EVENT_WINDOW_FOCUS_LOST) {
        left_down = 0;
    }
    if (e->type == SDL_EVENT_MOUSE_MOTION && !captured) {
        float by = SDL_GetWindowPixelDensity(window);
        point_x = e->motion.x * by;
        point_y = e->motion.y * by;
        point_moved = 1;
    } else if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN && e->button.button == SDL_BUTTON_LEFT && pointing()) {
        point_click = 1 + point_asked;
    } else if (e->type == SDL_EVENT_MOUSE_MOTION && captured && settings.modern) {
        float by = 0.15f * settings.mouse_speed / 100;
        if (doing() == DOING_PLAY) {
            mouse_turn += e->motion.xrel * by;
            mouse_look += (settings.mouse_invert ? e->motion.yrel : -e->motion.yrel) * by;
        }
    } else if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN && settings.modern && e->button.button < 32) {
        mouse_down |= 1u << e->button.button;
    } else if (e->type == SDL_EVENT_MOUSE_BUTTON_UP && e->button.button < 32) {
        mouse_down &= ~(1u << e->button.button);
    } else if (e->type == SDL_EVENT_MOUSE_WHEEL && wheel_taken()) {
        notches -= (int)e->wheel.y;
    } else if (e->type == SDL_EVENT_MOUSE_WHEEL && settings.modern && doing() != DOING_PLAY) {
        int i = e->wheel.y < 0, n = abs((int)e->wheel.y);
        wheel[i] = wheel[i] + n > 5 ? 5 : wheel[i] + n;
    } else if (e->type == SDL_EVENT_MOUSE_WHEEL && settings.modern) {
        wheel_on_floor((int)e->wheel.y);
    } else if (e->type == SDL_EVENT_WINDOW_FOCUS_LOST) {
        mouse_down = wheel[0] = wheel[1] = 0;
    } else if (e->type == SDL_EVENT_GAMEPAD_ADDED && !pad) {
        pad = SDL_OpenGamepad(e->gdevice.which);
    } else if (e->type == SDL_EVENT_GAMEPAD_REMOVED && pad && e->gdevice.which == SDL_GetGamepadID(pad)) {
        SDL_CloseGamepad(pad);
        pad = 0;
    }
}

/* --mouse "350 120 80 0, 360 120 80 1": from this picture on it is there, in the window; 1 = and clicks, 2, 3 = turns the wheel up, down. For tests. */
static void test_pointer(int menu) {
    static const char *p;
    static int on;
    int at, x, y, click, used;
    if (!options.mouse) {
        return;
    }
    p = p ? p : options.mouse;
    if (sscanf(p, "%d%*[ :]%d%*[ :]%d%*[ :]%d%n", &at, &x, &y, &click, &used) == 4 && (int)controls_ticks() >= at) {
        point_moved |= point_x != x || point_y != y;
        point_x = x;
        point_y = y;
        if (menu) {
            SDL_Event e = {.motion = {.type = SDL_EVENT_MOUSE_MOTION, .x = x, .y = y}};
            SDL_PushEvent(&e);
            if (click == 1) {
                e = (SDL_Event){.button = {.type = SDL_EVENT_MOUSE_BUTTON_DOWN, .button = SDL_BUTTON_LEFT, .x = x, .y = y}};
                SDL_PushEvent(&e);
            } else if (click) {
                e = (SDL_Event){.wheel = {.type = SDL_EVENT_MOUSE_WHEEL, .y = click == 2 ? 1 : -1}};
                SDL_PushEvent(&e);
            }
            point_click = 0;
        } else if (click > 1) {
            SDL_Event e = {.wheel = {.type = SDL_EVENT_MOUSE_WHEEL, .y = click == 2 ? 1 : -1}};
            controls_event(&e);
        }
        point_click = click == 1 && !click_starts ? 1 + point_asked : point_click;
        start_from = click == 1 && click_starts ? video_blanks() : start_from;
        on = 1;
        p += used + (p[used] == ',');
    }
    hidden = !on;
}

/* Every picture: is the mouse the game's? While the player walks or looks into the bag; not in the pause, in the settings, or in another window. */
void controls_tick(SDL_Window *in, int menu) {
    static float x_was, y_was;
    static unsigned moved_at;
    static int shown_as_hidden;
    float x, y;
    int want, hide;
    window = in;
    if (options.keys && !menu) {                /* tests: a mouse that moves evenly */
        mouse_turn += controls_test() & 0x800000 ? 1.5f : 0;
        mouse_look += controls_test() & 0x1000000 ? 1 : 0;
    }
    want = settings.modern && settings.mouse_speed && !menu && stage_there && (doing() == DOING_PLAY || (captured && doing() == DOING_OTHER && video_blanks() + 1 - doing_at[DOING_PLAY] < 40))
           && (SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS) && !options.keys;
    if (want != captured) {
        captured = want;
        SDL_SetWindowRelativeMouseMode(window, want);
        mouse_turn = mouse_look = 0;
        moved_at = video_blanks() - 100;        /* the pointer is not to be seen before it is moved */
        SDL_GetMouseState(&x_was, &y_was);
    }
    SDL_GetMouseState(&x, &y);
    if (fabsf(x - x_was) + fabsf(y - y_was) > 1 || menu) {
        moved_at = video_blanks();
        x_was = x;
        y_was = y;
    }
    hide = !menu && video_blanks() - moved_at > 90;
    hidden = hide;
    test_pointer(menu);
    if (hide != shown_as_hidden) {
        shown_as_hidden = hide;
        (hide ? SDL_HideCursor : SDL_ShowCursor)();
    }
}

SDL_Gamepad *controls_gamepad(void) { return pad; }

static bool SDLCALL test_rumble(void *own, Uint16 low, Uint16 high) {
    host_log("%u: rumbles %04x %04x", video_blanks(), low, high);
    return true;
}

/* A little longer than until the next time, so that it ends by itself when the game stands still. */
EITHER_SIDE void controls_rumble(int big, int small) {
    static int was_big, was_small;
    static unsigned at;
    if (options.pad == 1) {
        SDL_VirtualJoystickDesc is;
        SDL_INIT_INTERFACE(&is);
        options.pad = 2;
        is.type = SDL_JOYSTICK_TYPE_GAMEPAD;
        is.naxes = SDL_GAMEPAD_AXIS_COUNT;
        is.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
        is.name = "Test";
        is.Rumble = test_rumble;
        if (!SDL_AttachVirtualJoystick(&is)) {
            host_log("no test controller: %s", SDL_GetError());
        }
    }
    if (!settings.vibration) {
        big = small = 0;
    }
    if (pad && (big != was_big || small != was_small || ((big || small) && video_blanks() - at >= 6))) {
        SDL_RumbleGamepad(pad, big * 257, small ? 0x8000 : 0, big || small ? 200 : 0);
        at = video_blanks();
    }
    was_big = big;
    was_small = small;
}
