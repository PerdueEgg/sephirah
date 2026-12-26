#include "types.h"
#include "globals.h"
#include "saves.h"
#include "../host/controls.h"
#include "../host/settings.h"
/* A screen of ours in the title program, before the one for the name: which of the two rulesets does the new game have? It is made of the program's own frames; the letters are those of
 * the English texts. */
extern u16 g_title_pressed;
extern s32 g_title_page;
extern __declspec(data) u8 title_busy;
extern s32 g_menu_before;
extern void start_menu(u8 *self), title_fade_layer(s32 layer, s16 speed), title_area_clear(s32 x, s16 y, s32 w, s16 h, s32 rgb), frame_draw_box(u16 x, u16 y, u16 across, u32 down),
    title_frame_wait(void);
extern void language_say(const char *say, s32 x, s32 y, s32 wide, s32 down, s32 shade);
extern s32 rules_asks(void);
#define IS_SET_UP(self) (*(u16 *)((self) + 0x24) & 1)
#define NEXT(self) (*(s32 *)(self))
#define BEGINS(self) ((self)[0x40])
enum { LEFT = 0x28, WIDE = 0x24, TITLE = 0x28, CHOICES = 0x50, ABOUT = 0x88, ROOM = WIDE * 8 - 24 };

static const char *const names[] = {"PS1", "Saturn"};
static const char *const helps[] = {"PS1 progression with 31 floors and additional story. Smaller floors and weaker enemies.",
    "Saturn progression with 21 larger floors. Tougher enemies and higher starting HP."};
static s32 step, place;                         /* step 0 = not asked yet, 1 = asks, 2 = has been answered */
s32 rules_picked = -1;

static void draw(void) {
    s32 n;
    for (n = 0; n < 2; n++) {
        language_say(names[n], LEFT + 12, CHOICES + 8 + 16 * n, 80, 1, n == place);
    }
    language_say(helps[place], LEFT + 12, ABOUT + 8, ROOM, 2, 0);
}

static void move(s32 to) {
    if (to != place) {
        place = to;
        sound_play(0xaa09, 0, 0);
        draw();
    }
}

/* 1 = this picture was ours */
s32 rules_screen(u8 *self) {
    s32 x, y, is;
    if (IS_SET_UP(self)) {                      /* the name is being asked for */
        step = 0;
        return 0;
    }
    if (g_menu_before != (s32)start_menu || step == 2 || !rules_asks()) {
        return 0;
    }
    if (step == 0) {
        step = 1;
        place = settings.ruleset;
        rules_picked = -1;
        title_fade_layer(1, -4);
        title_area_clear(0, 0, 0x160, 0x200, 0);
        g_title_page = 0;
        frame_draw_box(LEFT, TITLE, WIDE, 4);
        frame_draw_box(LEFT, CHOICES, WIDE, 6);
        frame_draw_box(LEFT, ABOUT, WIDE, 8);
        language_say("Ruleset", LEFT + 12, TITLE + 8, ROOM, 1, 0);
        language_say("Cannot be changed mid-playthrough.", LEFT + 12, ABOUT + 40, ROOM, 1, 1);
        draw();
        title_frame_wait();
        title_fade_layer(1, 4);
        return 1;
    }
    if (title_busy) {
        return 1;
    }
    is = controls_pointer(&x, &y, 0x20);
    if (is && x >= LEFT + 8 && x < LEFT + 8 + WIDE * 8 && y >= CHOICES + 8 && y < CHOICES + 40) {
        controls_over(1);
        if (is & 2) {
            move((y - CHOICES - 8) / 16);
        }
    }
    if (g_title_pressed & 0x8a0) {
        sound_play(0xaa05, 0, 0);
        rules_picked = place;
        step = 2;
    } else if (g_title_pressed & 0x40) {
        sound_play(0xaa06, 0, 0);
        step = 0;
        NEXT(self) = (s32)start_menu;
        BEGINS(self) = 1;
    } else if (g_title_pressed & 0x5000) {
        move(!place);
    }
    return 1;
}
