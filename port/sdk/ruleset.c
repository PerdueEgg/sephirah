#include "types.h"
#include "globals.h"
#include "saves.h"
#include "rules.h"
#include "../host/controls.h"
#include "../host/settings.h"
/* A screen of ours in the title program, before the one for the name: which ruleset does the new game have? The third one, a mix, has a second screen with a switch for
 * each difference. Both are made of the program's own frames; the letters are those of the English texts. */
extern u16 g_title_pressed, g_title_repeated;
extern u8 menu_repeat(u8 *self);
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
#define KEY_WAIT(self) ((self)[0x5c])
#define KEY_HELD(self) ((self)[0x5d])
enum { LEFT = 0x28, WIDE = 0x24, TITLE = 0x28, CHOICES = 0x50, ABOUT = 0x98, ROOM = WIDE * 8 - 24, KINDS = 3,
    MIX = 0x08, MIX_HIGH = 16, SWITCHES = 9, MIX_ROWS = SWITCHES + 1, MIX_ABOUT = 0xb8, MIX_VALUE = LEFT + 12 + 208 };

static const char *const names[] = {"PS1", "Saturn", "Custom"};
static const char *const helps[] = {"PS1 progression with 31 floors and additional story. Smaller floors and weaker enemies.",
    "Saturn progression with 21 larger floors. Tougher enemies and higher starting HP.",
    "Choose between PS1 and Saturn for each difference."};
static const struct { s32 rule; const char *name, *help[2]; } switches[SWITCHES] = {
    {RULE_TOWER, "Tower", {"31 floors with additional story.", "21 floors in the Saturn's order, without the additional story."}},
    {RULE_FLOORS, "Floor Size", {"Smaller floors with fewer enemies and items.", "Larger floors with more enemies and items."}},
    {RULE_ENEMIES, "Enemy Placement", {"Each floor has its PS1 enemies.", "Each floor has its Saturn enemies."}},
    {RULE_STATS, "Enemy Stats", {"Less health, but higher defense and more experience.", "More health, but lower defense and less experience."}},
    {RULE_HP, "Starting HP", {"99 HP at the start.", "166 HP at the start."}},
    {RULE_ITEMS, "Item Chances", {"PS1 odds for finding each item.", "Saturn odds for finding each item."}},
    {RULE_COLLECTOR, "Collector", {"Stays in the Outer World and stores items given to Sense Spheres.", "Not present. Items given to Sense Spheres lie in the Outer World in the next run."}},
    {RULE_TRAINING, "Training", {"Three training lessons.", "Random dungeon with 3, then 6, then 9 floors."}},
    {RULE_DIALOGUE, "Dialogue", {"Includes lines exclusive to PS1. The Archangel stops you at the beginning.", "Includes lines exclusive to Saturn. The Archangel does not stop you at the beginning."}},
};
static s32 step, place;                         /* step 0 = not asked yet, 1 = asks, 2 = has been answered, 3 = asks for the mix */
static s32 row, mix;                            /* a bit for each difference: 1 = the Saturn's */
s32 rules_picked = -1;                          /* such bits */

static void draw(void) {
    s32 n;
    for (n = 0; n < KINDS; n++) {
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

static void open_kinds(void) {
    title_fade_layer(1, -4);
    title_area_clear(0, 0, 0x160, 0x200, 0);
    g_title_page = 0;
    frame_draw_box(LEFT, TITLE, WIDE, 4);
    frame_draw_box(LEFT, CHOICES, WIDE, 2 + 2 * KINDS);
    frame_draw_box(LEFT, ABOUT, WIDE, 8);
    language_say("Ruleset", LEFT + 12, TITLE + 8, ROOM, 1, 0);
    language_say("Cannot be changed mid-playthrough.", LEFT + 12, ABOUT + 40, ROOM, 1, 1);
    draw();
    title_frame_wait();
    title_fade_layer(1, 4);
}

/* ---- the mix ---- */

static void mix_row(s32 n) {
    s32 y = MIX + 8 + MIX_HIGH * n;
    language_say(n < SWITCHES ? switches[n].name : "Start Game", LEFT + 12, y, 200, 1, n == row);
    language_say(n < SWITCHES ? names[mix >> switches[n].rule & 1] : "", MIX_VALUE, y, 48, 1, n == row);
}

static void mix_draw(void) {
    s32 n;
    for (n = 0; n < MIX_ROWS; n++) {
        mix_row(n);
    }
    language_say(row < SWITCHES ? switches[row].help[mix >> switches[row].rule & 1] : "Cannot be changed mid-playthrough.", LEFT + 12, MIX_ABOUT + 8, ROOM, 2, row == SWITCHES);
}

static void open_mix(u8 *self) {
    step = 3;
    row = 0;
    mix = settings.custom_rules & ~(1 << RULE_UNUSED);
    mix |= (mix >> RULE_DIALOGUE & 1) << RULE_UNUSED;       /* goes with it, so that all on Saturn is the Saturn ruleset */
    KEY_WAIT(self) = KEY_HELD(self) = 0;
    title_fade_layer(1, -4);
    title_area_clear(0, 0, 0x160, 0x200, 0);
    g_title_page = 0;
    frame_draw_box(LEFT, MIX, WIDE, 22);
    frame_draw_box(LEFT, MIX_ABOUT, WIDE, 6);
    mix_draw();
    title_frame_wait();
    title_fade_layer(1, 4);
}

static void mix_ends(u8 *self) {                /* what was chosen stays for the next time */
    KEY_WAIT(self) = KEY_HELD(self) = 0;
    if (settings.custom_rules != mix) {
        settings.custom_rules = mix;
        settings_save();
    }
}

static void mix_screen(u8 *self) {
    s32 x, y, is, to = row;
    is = controls_pointer(&x, &y, 0x20);
    if (is && x >= LEFT + 8 && x < LEFT + WIDE * 8 && y >= MIX + 8 && y < MIX + 8 + MIX_HIGH * MIX_ROWS) {
        controls_over(1);
        to = is & 2 ? (y - MIX - 8) / MIX_HIGH : to;
    }
    if (!menu_repeat(self) && g_title_repeated & 0x5000) {
        to = (row + (g_title_repeated & 0x4000 ? 1 : MIX_ROWS - 1)) % MIX_ROWS;
        KEY_WAIT(self) = KEY_HELD(self) ? 7 : 14;
        KEY_HELD(self) = 1;
    }
    if (to != row) {
        row = to;
        sound_play(0xaa09, 0, 0);
        mix_draw();
    } else if (g_title_pressed & 0x800 || (g_title_pressed & 0xa0 && row == SWITCHES)) {
        sound_play(0xaa05, 0, 0);
        mix_ends(self);
        rules_picked = mix;
        step = 2;
    } else if (row < SWITCHES && g_title_pressed & 0xa0a0) {      /* left, right or yes */
        sound_play(0xaa09, 0, 0);
        mix ^= 1 << switches[row].rule | (switches[row].rule == RULE_DIALOGUE) << RULE_UNUSED;
        mix_draw();
    } else if (g_title_pressed & 0x40) {
        sound_play(0xaa06, 0, 0);
        mix_ends(self);
        step = 1;
        open_kinds();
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
        open_kinds();
        return 1;
    }
    if (title_busy) {
        return 1;
    }
    if (step == 3) {
        mix_screen(self);
        return 1;
    }
    is = controls_pointer(&x, &y, 0x20);
    if (is && x >= LEFT + 8 && x < LEFT + 8 + WIDE * 8 && y >= CHOICES + 8 && y < CHOICES + 8 + 16 * KINDS) {
        controls_over(1);
        if (is & 2) {
            move((y - CHOICES - 8) / 16);
        }
    }
    if (g_title_pressed & 0x8a0) {
        sound_play(0xaa05, 0, 0);
        if (place == RULESET_CUSTOM) {
            open_mix(self);
            return 1;
        }
        rules_picked = place ? RULES_ALL : 0;
        step = 2;
    } else if (g_title_pressed & 0x40) {
        sound_play(0xaa06, 0, 0);
        step = 0;
        NEXT(self) = (s32)start_menu;
        BEGINS(self) = 1;
    } else if (g_title_pressed & 0x5000) {
        move((place + (g_title_pressed & 0x4000 ? 1 : KINDS - 1)) % KINDS);
    }
    return 1;
}
