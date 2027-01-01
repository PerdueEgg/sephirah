#include "types.h"
#include "globals.h"
#include "creature.h"
#include "item.h"
#include "saves.h"
#include "bag.h"
#include "../host/controls.h"
EITHER_SIDE extern void update_offer(void);      /* port/host/update.c */
/* The mouse in the game's own menus. Each function here stands before one of the game's (port/host/patch.c), looks what lies under the pointer, and puts the choice there: directly where
 * the game keeps it as a number that it draws anew in every picture, else by pressing a direction for it. A click is the button for "yes" (port/host/controls.c), and only counts over
 * something that can be chosen. Turning the wheel is up and down (in the lists of items and scenes it moves the list, in the bag it turns the pages), the right button goes back.
 *
 * Places are in dots of the menus: what the game says in its texts, moved by 8 to the right, and on a floor by 8 down. */

enum { UP = 0x1000, RIGHT = 0x2000, DOWN = 0x4000, LEFT = 0x8000, YES = 0x20, MOVED = 2 };
static int x, y;

static s32 in(s32 left, s32 top, s32 wide, s32 high) { return x >= left && x < left + wide && y >= top && y < top + high; }

/* Which line is it? The first one begins at top, each is as high as the next one is far; -1 = none. */
static s32 line_at(s32 left, s32 wide, s32 top, s32 high, s32 count) { return in(left, top, wide, high * count) ? (y - top) / high : -1; }

/* ---- on a floor ---- */

extern s32 n_game_list_move(u16 *place, u16 how);
extern void n_game_chest_move(u16 *place), n_game_item_menu_choose(void), n_leave_ask(void), n_card_menu_step(void);
extern s32 list_can_choose(u16 place, u16 how), chest_can_choose(u16 place);
extern __declspec(data) u16 g_chest_size;
extern __declspec(data) u8 g_scene_fade;
extern u8 g_choice;
extern __declspec(data) u8 g_about_page;
extern __declspec(data) Pad g_pad;
extern u16 g_script_answer, g_card_step, g_status_small;

static void press(u16 button) {
    g_pad.pressed = button;
    g_pad.stick_pressed = 0;
}

/* The list of things, ten to a page. Its arrows and those of what is on a thing (L1, R1) can be clicked. */
static void list_point(u16 *place, s32 how, s32 chest) {
    static s32 turned;
    s32 is = controls_pointer(&x, &y, g_state.buttons[0]), line, page = *place >> 8, by = controls_wheel();
    if (by && !g_pad.pressed) {                 /* the wheel turns the pages; what lies under the pointer then is chosen, as if it had been moved there */
        press(by < 0 ? LEFT : RIGHT);
        turned = page + 1;
        return;
    }
    if (turned && is) {
        is |= turned != page + 1 ? MOVED : 0;
    }
    turned = 0;
    if (!is) {
        return;
    }
    if (in(200, 12, 40, 22) || in(280, 12, 40, 22)) {
        if (controls_clicked()) {
            press(x < 260 ? LEFT : RIGHT);
        }
        return;
    }
    if (in(8, 116, 24, 24) || in(168, 116, 32, 24)) {
        if (controls_clicked()) {
            press(x < 100 ? 4 : 8);
        }
        return;
    }
    line = line_at(184, 192, 32, 16, 10);
    line = line < 0 && !chest && in(184, 200, 192, 18) ? 10 : line;
    if (line < 0 || !(chest ? chest_can_choose(page << 8 | line) : (line == 10 || g_bag[page + line].id) && list_can_choose(page << 8 | line, how))) {
        return;
    }
    controls_over(1);
    if (is & MOVED && line != (*place & 0xff)) {
        *place = page << 8 | line;
        g_about_page = 0;
        g_scene_fade = 0;
        sound_play(0xaa09, 0, 0);
    }
}

s32 pointer_list_move(u16 *place, u16 how) {
    list_point(place, how, 0);
    return n_game_list_move(place, how);
}

void pointer_chest_move(u16 *place) {
    list_point(place, 0, 1);
    n_game_chest_move(place);
}

void pointer_item_menu(void) {
    s32 is = controls_pointer(&x, &y, g_state.buttons[0]), line = is ? line_at(16, 168, 144, 16, 3) : -1;
    if (line >= 0) {
        controls_over(1);
        if (is & MOVED && line != g_choice) {
            g_choice = line;
            sound_play(0xaa09, 0, 0);
        }
    }
    n_game_item_menu_choose();
}

/* Down there? Yes or no. */
void pointer_leave_ask(void) {
    s32 is = controls_pointer(&x, &y, g_state.buttons[0]), line = is ? line_at(100, 200, 120, 16, 2) : -1;
    if (line >= 0) {
        controls_over(1);
        if (is & MOVED && line != g_scene_fade) {
            g_scene_fade = line;
            sound_play(0xaa09, 0, 0);
        }
    }
    n_leave_ask();
}

/* ---- between two floors ---- */

void pointer_card_menu(void) {
    static const struct { u8 step; u8 row; } beside[] = {{10, 19}, {12, 22}, {15, 21}, {50, 21}, {60, 19}, {70, 21}, {71, 21}, {100, 19}, {110, 19}};
    s32 is = controls_pointer(&x, &y, g_state.buttons[0]), line = -1, last = 1, upright = 1, n;
    if (is) {
        if (g_card_step == 0) {
            last = g_status_small ? 1 : 2;
            line = line_at(200, 160, g_status_small ? 128 : 112, 16, last + 1);
        } else if (g_card_step == 30 || g_card_step == 85) {
            line = line_at(168, 200, 144, 16, 2);
        } else if (g_card_step == 1000) {
            line = line_at(188, 180, 176, 16, 2);
        } else if (g_card_step == 2000 || g_card_step == 2200) {
            controls_over(1);                   /* a message that has been read */
        }
        for (n = 0; n < sizeof beside / sizeof *beside; n++) {
            if (beside[n].step == g_card_step) {
                upright = 0;
                line = in(200, beside[n].row * 8 + 8, 64, 16) ? 0 : in(264, beside[n].row * 8 + 8, 80, 16) ? 1 : -1;
            }
        }
        if (line >= 0) {
            controls_over(1);
            if (is & MOVED && line != g_script_answer) {       /* from beside it, one step */
                g_script_answer = line == last ? line - 1 : line + 1;
                press(line == last ? upright ? DOWN : RIGHT : upright ? UP : LEFT);
            }
        }
    }
    n_card_menu_step();
}

/* ---- the title's screens ---- */

extern u16 g_title_pressed, g_title_repeated, g_title_place, g_start_place, g_options_place, g_buttons_kind;
extern __declspec(data) u8 title_busy;
extern void n_movie_title_menu(u8 *self), n_movie_start_menu(u8 *self), n_movie_options_screen(u8 *self), n_movie_buttons_screen(u8 *self), n_movie_films_gallery(u8 *self),
    n_movie_items_gallery(u8 *self), n_movie_cards_gallery(u8 *self), n_movie_scores_screen(u8 *self), n_movie_save_copy_screen(u8 *self), n_movie_save_load_screen(u8 *self),
    n_movie_save_make_screen(u8 *self), n_movie_save_check_screen(u8 *self), n_movie_save_before_name_screen(u8 *self), n_movie_save_menu_run(u8 *self);
extern void title_menu_draw(u16 change), start_menu_draw(u16 change), options_draw(u16 place);
/* the parts of a screen's own memory */
#define IS_SET_UP(self) (*(u16 *)((self) + 0x24) & 1)
#define BEGINS(self) ((self)[0x40])
#define STEP(self) ((self)[0x40])
#define COLUMN(self) (*(s8 *)((self) + 0x44))
#define ROW(self) (*(s8 *)((self) + 0x45))
extern u16 g_title_held;
#define TOP(self) (*(s8 *)((self) + 0x46))
#define CARD_STEP(self) ((self)[0x44])
#define SAYS_NO(self) ((self)[0x49])
#define KEY_WAIT(self) (((Thing *)(self))->key_wait)
CREATURE(Thing, s32 pad58; u8 key_wait; u8 key_held;)
#define SCORES ((ScoreFile *)0x8010b810)

static void press_title(u16 button) {
    g_title_pressed = g_title_repeated = button;
}

static s32 title_point(void) { return title_busy ? 0 : controls_pointer(&x, &y, YES); }

extern void n_movie_warning_screen_show(void);
extern void slots_title(void);                  /* port/sdk/slots.c */
void pointer_press_start(void) {
    slots_title();
    update_offer();
    controls_click_starts(1);
    n_movie_warning_screen_show();
    controls_click_starts(0);
}

/* Two lists of words that keep their choice in a number and draw the old and the new one. */
static void words(u16 *place, s32 top, s32 count, void (*draw)(u16 change)) {
    s32 is = title_point(), line = is ? line_at(120, 148, top, 20, count) : -1;
    if (line >= 0) {
        controls_over(1);
        if (is & MOVED && line != *place) {
            u16 old = *place;
            *place = line;
            draw(line << 4 | old);
            sound_play(0xaa09, 0, 0);
        }
    }
}

void pointer_title_menu(u8 *self) {
    if (!BEGINS(self)) {
        words(&g_title_place, 0x3e, 6, title_menu_draw);
    }
    n_movie_title_menu(self);
}

/* The first menu with one line more than the game has: the last one ends the program. */
enum { STARTS = 5, QUITS = STARTS - 1, STARTS_TOP = 0x3e };
extern s16 start_menu_texts[];
extern void frame_draw_box(u16 x, u16 y, u16 across, u32 down), text_place(s32 x, s32 y, s32 right, s32 gap, u16 line_gap), text_show_all(s32 font, s32 text, u16 shade), card_checks_go_on(void),
    title_fade(s32 unused_too, s32 unused, s32 speed);
extern void language_say(const char *say, s32 x, s32 y, s32 wide, s32 down, s32 shade);
EITHER_SIDE extern void menu_quit(void);        /* port/host/menu.c */
static s32 by_keys;

static void start_line(s32 n) {
    s32 y = STARTS_TOP + n * 0x14, lit = n == g_start_place;
    if (n == QUITS) {
        language_say("Quit game", 0x84, y, 0x60, 1, lit);
    } else {
        text_place(0x84, y, 5, 0, 0);
        text_show_all(0x801c6800, (u16)start_menu_texts[n] + 0x801b6800, lit);
    }
}

void pointer_start_menu_draw(u16 change) {
    s32 n;
    if (change) {
        s32 old = change & 15, new = change >> 4;
        if (by_keys) {                          /* the game goes around after four */
            new = new >= STARTS ? 0 : (old == 0 && new == QUITS - 1) || (old == QUITS - 1 && new == 0) ? QUITS : new;
            g_start_place = new;
        }
        start_line(old);
        start_line(new);
        return;
    }
    frame_draw_box(0x74, STARTS_TOP - 10, 0x10, 15);
    for (n = 0; n < STARTS; n++) {
        start_line(n);
    }
    card_checks_go_on();
}

void pointer_start_menu(u8 *self) {
    if (!BEGINS(self)) {
        words(&g_start_place, STARTS_TOP - 2, STARTS, start_menu_draw);
        if (!title_busy && g_start_place == QUITS && g_title_pressed & 0x8a0) {
            sound_play(0xaa05, 0, 0);
            title_fade(0, 0x41, -0x10);
            menu_quit();
            return;
        }
    }
    by_keys = 1;
    n_movie_start_menu(self);
    by_keys = 0;
}

/* The options: what a line is set to can be clicked; the volumes go there step by step. */
extern s32 options_before(u8 *self);            /* port/sdk/options.c */
extern void options_after(void);
void pointer_options(u8 *self) {
    static s32 wanted = -1, wanted_at;
    s32 is = IS_SET_UP(self) ? title_point() : 0, line = is ? line_at(0x28, 0x130, 0x34, 0x18, 6) : -1, now;
    u16 *value;
    if (line >= 0) {
        if (is & MOVED && line != g_options_place) {
            u16 old = g_options_place;
            g_options_place = line;
            options_draw(line << 4 | old | 0x80);
            sound_play(0xaa09, 0, 0);
            wanted = -1;
        }
        if (line == g_options_place && line == 4) {
            controls_over(1);
        } else if (line == g_options_place && x >= 0xa0 && controls_clicked()) {
            wanted = line == 2 || line == 3 ? (x - 0xa2) / 0x14 : x >= 0xf0;
            wanted = wanted < 0 ? 0 : wanted > 7 ? 7 : wanted;
            wanted_at = line;
        }
    }
    if (wanted >= 0 && IS_SET_UP(self) && !title_busy) {
        value = wanted_at == 0 ? &SCORES->remember_place : wanted_at == 1 ? &SCORES->mono : wanted_at == 2 ? &SCORES->music_volume : wanted_at == 3 ? &SCORES->effects_volume : &SCORES->motor_off;
        now = *value;
        if (now == wanted || wanted_at != g_options_place || g_title_pressed) {
            wanted = -1;
        } else {
            press_title(now < wanted ? RIGHT : LEFT);
            KEY_WAIT(self) = 0;
        }
    }
    if (!options_before(self)) {
        n_movie_options_screen(self);
        options_after();
    }
}

/* The buttons: the first line is changed by a click, "end" lies below. What each button does is set with the controller. */
void pointer_buttons(u8 *self) {
    s32 is = IS_SET_UP(self) ? title_point() : 0;
    if (is) {
        if (in(0x80, 0x1c, 0x80, 24) && self[0x44] == 0 && controls_clicked()) {
            press_title(RIGHT);
        } else if (in(0x30, 0xb4, 0x120, 24) && controls_clicked()) {
            press_title(0x800);
        }
    }
    n_movie_buttons_screen(self);
}

/* Pictures in rows. The choice is put beside the wanted one and goes there by one step, so that the game does the rest. */
static void pictures(u8 *self, s32 left, s32 top, s32 wide, s32 high, s32 columns, s32 rows, s32 arrows) {
    s32 is = IS_SET_UP(self) && STEP(self) == 1 ? title_point() : 0, column, row;
    if (!is) {
        return;
    }
    if (arrows && (in(arrows, 4, 28, 28) || in(arrows, 124, 28, 28))) {
        if (controls_clicked()) {
            press_title(y < 60 ? 4 : 8);
        }
        return;
    }
    if (!in(left, top, wide * columns, high * rows)) {
        return;
    }
    column = (x - left) / wide;
    row = (y - top) / high;
    controls_over(1);
    if (is & MOVED && (column != COLUMN(self) || row != ROW(self)) && !(g_title_pressed & 0x60)) {
        COLUMN(self) = column ? column - 1 : 1;
        ROW(self) = row;
        press_title(column ? RIGHT : LEFT);
    }
}

void pointer_films(u8 *self) {
    pictures(self, 0x28, 0x13, 0x50, 0x36, 4, 3, 0);
    n_movie_films_gallery(self);
}

/* The wheel moves a long list itself, a row for each notch, and the choice stays where it is on the screen. The list is put six rows before the wanted place, and the button that turns to
 * the next page (R1) brings it there: so the game does the rest. */
static s32 scroll(u8 *self, s32 last) {
    s32 by = IS_SET_UP(self) && STEP(self) == 1 ? controls_wheel() : 0, to = TOP(self) + by;
    to = to < 0 ? 0 : to > last ? last : to;
    if (by && to != TOP(self) && !title_busy && !g_title_pressed && !(g_title_held & 0xf000)) {
        TOP(self) = to - 6;
        press_title(8);
        return 1;
    }
    return 0;
}

void pointer_items(u8 *self) {
    if (!scroll(self, 13)) {
        pictures(self, 0x17, 0x10, 0x18, 0x18, 13, 6, 0x150);
    }
    n_movie_items_gallery(self);
}

void pointer_cards(u8 *self) {
    extern u8 *scenes_shown;                    /* port/sdk/language.c */
    if (!scroll(self, 9)) {
        pictures(self, 0x30, 0x10, 0x18, 0x18, 13, 6, 0x10);
    }
    scenes_shown = self;
    n_movie_cards_gallery(self);
    scenes_shown = 0;
}

/* The list of games: a click changes between what they were like and how long they took. The wheel turns its pages. */
void pointer_scores(u8 *self) {
    if (IS_SET_UP(self) && STEP(self) == 1 && title_point() && controls_clicked()) {
        press_title(self[0x41] ? LEFT : RIGHT);
    }
    n_movie_scores_screen(self);
}

/* Yes or no, beside each other or (upright) one below the other. */
static void yes_no(u8 *self, s32 upright) {
    s32 is = title_point(), no = SAYS_NO(self) & 0x7f, line;
    if (!is) {
        return;
    }
    line = upright ? line_at(0x50, 0xe0, 0x78, 16, 2) : in(0x40, 0x7c, 0x78, 24) ? 0 : in(0xc0, 0x7c, 0x78, 24) ? 1 : -1;
    if (line >= 0) {
        controls_over(1);
        if (is & MOVED && line != no) {
            press_title(upright ? line ? DOWN : UP : line ? RIGHT : LEFT);
        }
    }
}

static void read_message(void) {                /* a click anywhere: it has been read */
    if (title_point()) {
        controls_over(1);
    }
}

extern s32 slots_screen(u8 *self, s32 which);   /* port/sdk/slots.c */
#define SAVE_SCREEN(name, function, first) \
    void name(u8 *self) { \
        if (first) { \
            return; \
        } \
        s32 step = BEGINS(self) & 1 ? 0 : CARD_STEP(self); \
        if (step == 241 || step == 1 && self_is_copy || step == 3 && self_is_copy || step == 30 && self_is_copy) { \
            yes_no(self, 0); \
        } else if (step == 51 && self_is_copy) { \
            yes_no(self, 1); \
        } else if (step == 111 || step == 140 || step == 141) { \
            read_message(); \
        } \
        function(self); \
    }
#define self_is_copy 1
SAVE_SCREEN(pointer_save_copy, n_movie_save_copy_screen, 0)
#undef self_is_copy
#define self_is_copy 0
SAVE_SCREEN(pointer_save_load, n_movie_save_load_screen, slots_screen(self, 0))
SAVE_SCREEN(pointer_save_make, n_movie_save_make_screen, slots_screen(self, 1))
SAVE_SCREEN(pointer_save_check, n_movie_save_check_screen, 0)
SAVE_SCREEN(pointer_save_before_name, n_movie_save_before_name_screen, 0)

/* The questions after an ending. */
extern __declspec(data) u16 g_pad_pressed;
void pointer_save_menu(u8 *self) {
    u16 step = *(u16 *)(self + 0x40), choice = *(u16 *)(self + 0x42);
    s32 is = controls_pointer(&x, &y, YES), line = -1, upright = 1;
    if (is) {
        if (step == 1) {
            line = line_at(0x30, 0x120, 0xa0, 20, 2);
        } else if (step == 51 || step == 61) {
            line = line_at(0x50, 0x100, 0x90, 16, 2);
        } else if (step == 3 || step == 101) {
            upright = 0;
            line = in(0x40, 0x9c, 0x80, 24) ? 0 : in(0xd0, 0x9c, 0x80, 24) ? 1 : -1;
        } else if (step >= 1001 && step % 100 == 1) {
            controls_over(1);
        }
        if (line >= 0) {
            controls_over(1);
            if (is & MOVED && line != choice) {
                g_pad_pressed = upright ? line ? DOWN : UP : line ? RIGHT : LEFT;
            }
        }
    }
    n_movie_save_menu_run(self);
}

/* ---- the brightness ----
 *
 * BRIGHT.BIN is a program of its own, with its own copy of what the controller says. */
extern u16 g_menu_cursor, g_confirm_cursor;
extern __declspec(data) u32 g_depth;
extern void menu_draw(void), confirm_draw(void), n_bright_depth_apply(void);
extern void n_bright_menu_input_task(void *task), n_bright_confirm_input_task(void *task), n_bright_test_input_task(void *task), n_bright_adjust_input_task(void *task);
#define BRIGHT_PAD (*(Pad *)0x801106f4)
#define BAR_LEFT 92
#define DEPTH_LEFT 0x17000
#define DEPTH_RIGHT 0xdf000

static void bright_list(u16 *place, s32 top, s32 count, void (*draw)(void)) {
    s32 is = controls_pointer(&x, &y, YES), line = is ? line_at(136, 160, top, 16, count) : -1;
    if (line >= 0) {
        controls_over(1);
        if (is & MOVED && line != *place) {
            *place = line;
            sound_play(0xaa09, 0, 0);
            draw();
        }
    }
}

void pointer_bright_menu(void *task) {
    bright_list(&g_menu_cursor, 56, 3, menu_draw);
    n_bright_menu_input_task(task);
}

void pointer_bright_confirm(void *task) {
    bright_list(&g_confirm_cursor, 40, 2, confirm_draw);
    n_bright_confirm_input_task(task);
}

/* The three answers and the line that stops the questions are the words to click on. */
void pointer_bright_test(void *task) {
    static const u16 answers[3] = {0x20, 0x80, 0x40};
    s32 is = controls_pointer(&x, &y, YES), line = is ? line_at(40, 320, 24, 16, 3) : -1;
    if ((line >= 0 || (is && in(72, 200, 240, 16))) && controls_clicked()) {
        BRIGHT_PAD.pressed = line >= 0 ? answers[line] : 0x800;
    }
    n_bright_test_input_task(task);
}

/* The bar can be drawn along. A click anywhere else is "that will do"; the game asks once more after it. */
void pointer_bright_adjust(void *task) {
    static s32 drawn;
    s32 is = controls_pointer(&x, &y, YES), on = is && in(BAR_LEFT - 8, 168, 217, 32);
    u32 to;
    if (on && controls_clicked()) {
        drawn = 1;
    } else if (!is || !controls_mouse_held()) {
        drawn = 0;
    }
    if (drawn || on) {
        controls_over(0);
    } else if (is) {
        controls_over(1);
    }
    if (drawn) {
        to = DEPTH_LEFT + (x < BAR_LEFT ? 0 : x - BAR_LEFT) * 0x1000;
        to = to > DEPTH_RIGHT ? DEPTH_RIGHT : to;
        if (to != g_depth) {
            g_depth = to;
            n_bright_depth_apply();
        }
    }
    n_bright_adjust_input_task(task);
}

/* ---- the name ----
 *
 * Six rows of letters with two gaps, and four words above them. Here the old letter is drawn plain and the new one lit, as the game does it for each step. */
extern void name_keys_draw(u8 *self, u16 lit), text_place(s32 x, s32 y, s32 right, s32 gap, u16 line_gap), picture_put(s32 unused, u8 *from, u32 place, s32 unused_b, u16 w, u16 h);
extern u8 *text_show_line(s32 font, u8 *text, u8 shade);
extern u8 g_letter_high;
extern __declspec(data) u8 title_letter_none[];
extern __declspec(data) u16 name_key_places[4];
extern s32 g_title_page;
#define NAME_X(self) (*(s32 *)((self) + 0x28))
#define NAME_Y(self) (*(s32 *)((self) + 0x2c))
#define IN_LETTERS(self) ((self)[0x43])

static void letter_show(u8 *self, s32 column, s32 row, s32 lit) {
    g_letter_high = ((u8 *)*(s32 *)(self + 0x44))[column + row * 18];
    if (g_letter_high) {
        text_place(column * 16 + 0x30, row * 16 + 0x70, 1, 0, 0);
        text_show_line(0x801c6800, &g_letter_high, lit);
    } else {                                    /* no letter: the frame, or nothing where it was */
        static u8 nothing[256];
        picture_put(1, lit ? title_letter_none : nothing, column * 16 + ((((u32)g_title_page >> 12) + 0x70 + row * 16) << 10) + 0x30, 0, 16, 16);
    }
}

/* With the patched disc there are only Latin letters, so the word that changes the kind of letters is empty and cannot be chosen. */
extern int disc_is_patched(void);
static s32 name_first_key(void) { return disc_is_patched() ? 1 : 0; }

/* After the game's own step with the buttons */
void pointer_name_after(u8 *self) {
    if (IS_SET_UP(self) && !IN_LETTERS(self) && NAME_X(self) < name_first_key()) {
        NAME_X(self) = g_title_repeated & 0x8000 ? 3 : 1;
        name_keys_draw(self, NAME_X(self));
    }
}

void pointer_name(u8 *self) {
    s32 is = IS_SET_UP(self) ? title_point() : 0, column, row, key;
    if (is) {
        column = in(0x38, 0x70, 17 * 16, 6 * 16) ? (x - 0x38) / 16 : -1;
        row = (y - 0x70) / 16;
        for (key = 3; key >= name_first_key() && !(in(name_key_places[key] + 4, 0x44, 400, 24)); key--) {
        }
        if (column >= 0 && column != 5 && column != 11) {
            controls_over(1);
            if (is & MOVED && (!IN_LETTERS(self) || column != NAME_X(self) || row != NAME_Y(self))) {
                if (IN_LETTERS(self)) {
                    letter_show(self, NAME_X(self), NAME_Y(self), 0);
                } else {
                    name_keys_draw(self, 0x10);
                    IN_LETTERS(self) = 1;
                }
                NAME_X(self) = column;
                NAME_Y(self) = row;
                letter_show(self, column, row, 1);
                sound_play(0xaa09, 0, 0);
            }
        } else if (key >= name_first_key()) {
            controls_over(1);
            if (is & MOVED && (IN_LETTERS(self) || key != NAME_X(self))) {
                if (IN_LETTERS(self)) {
                    letter_show(self, NAME_X(self), NAME_Y(self), 0);
                    self[0x4a] = NAME_X(self);
                    IN_LETTERS(self) = 0;
                }
                NAME_X(self) = key;
                name_keys_draw(self, key);
                sound_play(0xaa09, 0, 0);
            }
        }
    }
}
