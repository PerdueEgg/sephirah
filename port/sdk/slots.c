#include "types.h"
#include "globals.h"
#include "saves.h"
#include "story.h"
#include "rules.h"
#include "../host/controls.h"
#include "../host/settings.h"
/* Several games, each with its own awakening data and its own suspended game. The game itself knows one of each; which slot's these are is card_slot (port/sdk/card.c). A new game gets
 * the first empty slot, and is in it from its first saving on. "Load Awakening" and "Resume" begin with the screen here, a list of the slots, in place of the game's question whether
 * to load; what comes after it is the game's own. The system data (scenes, items, ranking, the Collector's chest) stays one for all, as it is for one game after the other on the console. */
extern s32 card_slot;
extern u8 *card_slot_file(s32 slot, s32 which);
extern s32 card_slot_empty(s32 slot);
extern void card_slot_delete(s32 slot);
extern s32 progress_number(void);
extern u16 g_region;
extern u16 g_title_pressed, g_title_repeated;
extern s32 g_title_page;
extern __declspec(data) u8 title_busy;
extern void start_menu(u8 *self), title_fade_layer(s32 layer, s16 speed), title_area_clear(s32 x, s16 y, s32 w, s16 h, s32 rgb), frame_draw_box(u16 x, u16 y, u16 across, u32 down),
    title_frame_wait(void), text_place(s32 x, s32 y, s32 right, s32 gap, u16 line_gap), card_checks_stop(void), n_movie_save_begin(void);
extern void text_show_all(s32 font, s32 text, u16 shade);
extern __declspec(data) s16 start_menu_texts;
extern u8 *text_show_line(s32 font, u8 *text, u8 shade);
extern u8 menu_repeat(u8 *self);
extern void language_say(const char *say, s32 x, s32 y, s32 wide, s32 down, s32 shade);
extern int sprintf(char *to, const char *how, ...);
#define NEXT(self) (*(s32 *)(self))
#define BEGINS(self) ((self)[0x40])
#define CARD_STEP(self) ((self)[0x44])
#define KEY_WAIT(self) ((self)[0x5c])
#define KEY_HELD(self) ((self)[0x5d])
enum { LEFT = 0x28, WIDE = 0x24, TITLE = 0x0c, LIST = 0x2e, ABOUT = 0x92, ROOM = WIDE * 8 - 24, SHOWN = 5, ALL = 99, LIST_NOW = 1, WHAT_TO_DO, ASKS_DELETE };
enum { UP = 0x1000, DOWN = 0x4000, YES = 0x8a0, NO = 0x40 };

static s32 list[ALL], count, first, at;         /* the slots that have such a file, the first one shown, the one chosen */
static s32 mode, choice;                        /* 0 = not open */

/* A new game: the first slot with nothing in it. If there is none it takes the last one; the game asks before it writes over something. */
void slots_save_begin(void) {
    for (card_slot = 0; card_slot < ALL - 1 && !card_slot_empty(card_slot); card_slot++) {
    }
    n_movie_save_begin();
}

static u32 when(u8 *file) {                     /* to compare: the minutes, roughly */
    u16 *t = (u16 *)(file + 0x54);
    return *(u32 *)(file + 0x50) == 0x48504553 ? ((t[0] - 2000) * 12 + (t[1] >> 8)) * 31 * 1440 + (t[1] & 0xff) * 1440 + (t[2] >> 8) * 60 + (t[2] & 0xff) : 0;
}

static void look(s32 which) {
    s32 n;
    u32 newest = 0;
    count = at = first = 0;
    for (n = 0; n < ALL; n++) {
        u8 *file = card_slot_file(n, which);
        if (file) {
            if (when(file) >= newest) {
                newest = when(file);
                at = count;
            }
            list[count++] = n;
        }
    }
}

static u16 rules_of(SaveFile *save) { return *(u16 *)((u8 *)&save->state + 0x2e); }

/* Where a suspended game goes on. The numbers of the floors go by the game in memory, so it is this one for a moment. */
static void place_say(SaveFile *save, char *to) {
    s32 n, flags = g_progress.flags;
    u16 region = g_region, own = g_progress.unused_36;
    g_region = save->state.region;
    g_progress.flags = save->state.story_flags;
    g_progress.unused_36 = rules_of(save);
    n = rule(RULE_TOWER) ? progress_number() : g_region & 0xff;
    g_progress.unused_36 = own;
    if ((g_region & 0xff00) == 0) {
        sprintf(to, "Outer World");
    } else if ((g_region & 0xff00) == 0x300) {
        sprintf(to, "Laboratory");
    } else if (g_progress.flags & (STORY_FLOOR_BOTTOM | STORY_FLOOR_GOAL)) {
        sprintf(to, "Bottom Layer");
    } else if ((g_region & 0xff00) == 0x200) {
        sprintf(to, "Training Dungeon BF%d", (int)n);
    } else if (settings.cubits) {
        sprintf(to, n ? "-%d Cubits" : "0 Cubits", (int)n * 100);
    } else {
        sprintf(to, n ? "BF%d" : "1F", (int)n);
    }
    g_region = region;
    g_progress.flags = flags;
}

static void line(s32 n, const char *say, s32 lit) { language_say(say, LEFT + 12, ABOUT + 8 + 16 * n, ROOM, 1, lit); }

static s32 endings(SaveFile *save) {
    s32 story = save->state.story_flags;
    return !!(story & (STORY_END_1 | STORY_END_1_DEATH)) + !!(story & (STORY_END_2 | STORY_END_2_SHOT)) + !!(story & (STORY_END_3 | STORY_END_3_SHOT)) + !!(story & (STORY_END_4 | STORY_END_4_SHOT));
}

/* Has the slot's awakening data got further than its suspended game? Then going on with that one takes the slot back. After an ending the number of the run is still the same. */
static s32 is_old(s32 slot) {
    SaveFile *awake = (SaveFile *)card_slot_file(slot, 0), *suspended = (SaveFile *)card_slot_file(slot, 1);
    s32 by;
    if (!awake || !suspended) {
        return 0;
    }
    by = endings(awake) - endings(suspended);
    by = by ? by : awake->state.tries - suspended->state.tries;
    return by ? by > 0 : awake->state.time > suspended->state.time;
}

/* The awakening data has just been written (port/sdk/card.c). After a warp it is the one from before, so nothing is newer. */
extern s32 warp_is_on(void);
extern s32 MemCardDeleteFile(s32 slot, char *name);
void slots_awakening_saved(void) {
    if (!settings.old_suspends && !warp_is_on() && is_old(card_slot)) {
        MemCardDeleteFile(0, "BISLPM-86328BR-CONT");
    }
}

/* The box below: about the slot, or what to do with it */
static void about(s32 which) {
    static const char *const months[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    u8 *file = card_slot_file(list[at], which), *other = card_slot_file(list[at], 1);
    SaveFile *save = (SaveFile *)file;
    char say[120], place[40];
    u16 *t = (u16 *)(file + 0x54);
    s32 minutes = save->state.time / 3600;
    say[0] = 0;
    if (which && is_old(list[at])) {            /* also while it is asked what to do */
        sprintf(say, "Older than the awakening (Run %d).", ((SaveFile *)card_slot_file(list[at], 0))->state.tries + 1);
    }
    line(3, say, 1);
    if (mode == WHAT_TO_DO) {
        line(0, which ? "Resume" : "Load", choice == 0);
        line(1, "Delete", choice == 1);
        line(2, "Back", choice == 2);
        return;
    }
    if (mode == ASKS_DELETE) {
        line(0, card_slot_file(list[at], 0) && other ? "Delete this slot and its suspended game?" : "Delete this slot?", 0);
        line(1, "Yes", choice == 0);
        line(2, "No", choice == 1);
        return;
    }
    if (which) {
        place_say(save, place);
        sprintf(say, "%s   Level %d   HP %d", place, save->state.result.level, save->state.result.hp);
    } else {
        sprintf(say, "Endings: %d of 4   Play Time: %d:%02d", (int)endings(save), (int)minutes / 60, (int)minutes % 60);
    }
    line(0, say, 0);
    say[0] = 0;
    if (when(file) && t[1] >> 8 >= 1 && t[1] >> 8 <= 12) {
        s32 hour = t[2] >> 8;
        sprintf(say, "Saved: %s %d, %d   %d:%02d %s", months[(t[1] >> 8) - 1], t[1] & 0xff, t[0], hour % 12 ? (int)hour % 12 : 12, t[2] & 0xff, hour < 12 ? "AM" : "PM");
    }
    line(1, say, 0);
    say[0] = 0;
    if (which) {
        sprintf(say, "Deleted after loading.");
    } else if (other) {
        place_say((SaveFile *)other, place);
        sprintf(say, "Suspended game: %s", place);
    }
    line(2, say, which);
}

static const char *const rulesets[] = {"PS1", "Saturn", "Custom"};
static void rows(s32 which) {
    s32 n;
    char say[40];
    for (n = 0; n < SHOWN; n++) {
        s32 y = LIST + 8 + 16 * n, i = first + n, lit = i == at;
        SaveFile *save;
        u8 *name;
        s32 k;
        title_area_clear(LEFT + 8, y, ROOM + 8, 16, 0);
        if (i >= count) {
            continue;
        }
        save = (SaveFile *)card_slot_file(list[i], which);       /* an old suspended game can be of an earlier run than the awakening */
        sprintf(say, "%d", (int)list[i] + 1);
        language_say(say, LEFT + 12, y, 20, 1, lit);
        sprintf(say, "Run %d", save->state.tries + 1);
        language_say(say, LEFT + 136, y, 64, 1, lit);
        language_say(rulesets[rules_kind(rules_of(save))], LEFT + 208, y, 56, 1, lit);
        text_place(LEFT + 36, y, 0x14, 0, 0);
        for (name = save->name, k = 0; name && k < 6; k++) {
            name = text_show_line(0x801c6800, name, lit);
        }
    }
}

static void draw(s32 which) {
    if (at < first) {
        first = at;
    }
    if (at >= first + SHOWN) {
        first = at - SHOWN + 1;
    }
    rows(which);
    about(which);
}

static void open_list(u8 *self, s32 which) {
    char say[40];
    title_fade_layer(1, -4);
    title_area_clear(0, 0, 0x160, 0x200, 0);
    g_title_page = 0;
    frame_draw_box(LEFT, TITLE, WIDE, 4);
    frame_draw_box(LEFT, LIST, WIDE, 2 + 2 * SHOWN);
    frame_draw_box(LEFT, ABOUT, WIDE, 10);
    text_place(LEFT + 12, TITLE + 8, 0x14, 0, 0);
    text_show_all(0x801c6800, ((u16 *)&start_menu_texts)[which ? 1 : 2] + 0x801b6800, 0);      /* the menu's own words, in every translation */
    sprintf(say, count > SHOWN ? "%d slots" : "", (int)count);
    language_say(say, LEFT + 208, TITLE + 8, 60, 1, 0);
    mode = LIST_NOW;
    KEY_WAIT(self) = KEY_HELD(self) = 0;
    draw(which);
    title_frame_wait();
    title_fade_layer(1, 4);
}

static void leave(u8 *self) {
    mode = 0;
    NEXT(self) = (s32)start_menu;
    BEGINS(self) = 1;
}

/* On with the game's own steps, without its question. */
static void load(u8 *self) {
    s32 n;
    if (count) {
        card_slot = list[at];
    }
    mode = 0;
    for (n = 0x44; n < 0x4a; n++) {
        self[n] = 0;                            /* step 0: it looks what is on the card */
    }
    card_checks_stop();
}

static s32 moved(u8 *self, s32 *value, s32 most) {
    s32 to = *value;
    if (menu_repeat(self)) {
        return 0;
    }
    to += g_title_repeated & DOWN ? 1 : g_title_repeated & UP ? -1 : 0;
    if (to == *value) {
        return 0;
    }
    *value = to < 0 ? most - 1 : to >= most ? 0 : to;
    KEY_WAIT(self) = KEY_HELD(self) ? 7 : 14;
    KEY_HELD(self) = 1;
    return 1;
}

/* Stands before the game's two screens for loading (port/sdk/pointer.c). which: 0 = awakening, 1 = suspended. 1 = this picture was ours */
s32 slots_screen(u8 *self, s32 which) {
    s32 x, y, is, by, to = -1, change;
    if (BEGINS(self) & 1) {
        BEGINS(self) = 0;
        look(which);
        if (!count) {
            card_slot = 0;
            load(self);                         /* the game says that there is nothing */
            return 0;
        }
        open_list(self, which);
        return 1;
    }
    if (!mode) {
        return 0;
    }
    by = controls_wheel();
    if (title_busy) {
        return 1;
    }
    is = controls_pointer(&x, &y, 0x20);
    if (is && x >= LEFT + 8 && x < LEFT + WIDE * 8) {
        if (mode == LIST_NOW && y >= LIST + 8 && y < LIST + 8 + 16 * SHOWN) {
            to = first + (y - LIST - 8) / 16;
            to = to < count ? to : -1;
        } else if (mode != LIST_NOW && y >= ABOUT + 8 && y < ABOUT + 56) {
            to = (y - ABOUT - 8) / 16 - (mode == ASKS_DELETE);
        }
        controls_over(to >= 0);
    }
    change = moved(self, mode == LIST_NOW ? &at : &choice, mode == LIST_NOW ? count : mode == WHAT_TO_DO ? 3 : 2);
    if (is & 2 && to >= 0 && to != (mode == LIST_NOW ? at : choice)) {
        *(mode == LIST_NOW ? &at : &choice) = to;
        change = 1;
    }
    if (by && mode == LIST_NOW && count > SHOWN) {      /* the wheel moves the list; what is chosen stays in it */
        s32 was = first;
        first = first + by < 0 ? 0 : first + by > count - SHOWN ? count - SHOWN : first + by;
        at = to >= 0 ? at + first - was : at < first ? first : at >= first + SHOWN ? first + SHOWN - 1 : at;
        change |= was != first;
    }
    if (change) {
        sound_play(0xaa09, 0, 0);
        draw(which);
    } else if (g_title_pressed & NO) {
        sound_play(0xaa06, 0, 0);
        if (mode == LIST_NOW) {
            leave(self);
        } else {
            mode = LIST_NOW;
            draw(which);
        }
    } else if (g_title_pressed & YES) {
        sound_play(0xaa05, 0, 0);
        if (mode == LIST_NOW) {
            mode = WHAT_TO_DO;
            choice = 0;
        } else if (mode == WHAT_TO_DO && choice == 0) {
            load(self);
            return 0;
        } else if (mode == WHAT_TO_DO && choice == 1) {
            mode = ASKS_DELETE;
            choice = 1;
        } else {
            if (mode == ASKS_DELETE && choice == 0) {
                card_slot_delete(list[at]);
                look(which);
                if (!count) {
                    leave(self);
                    return 1;
                }
                open_list(self, which);
                return 1;
            }
            mode = LIST_NOW;
        }
        draw(which);
    }
    return 1;
}

/* Back at the title, everything is as if the program had just been started: the system data in memory (scenes, items, ranking, the Collector's storage) goes, and is read from the card
 * again when it is needed. The original keeps it, so that a game left without saving went back to its last saving, but the storage did not. */
extern void scores_file_new(void);
#include "../host/host.h"
static s32 has_played;

static void tell(const char *when) {            /* for tests */
    s32 n, ranks = 0, things = 0;
    u8 *seen = (u8 *)SCORES + 0xf98;
    for (n = 0; n < 50; n++) {
        ranks += SCORES->scores[n].fate != 0xff;
        things += *(u16 *)(0x8010bf10 + 44 * n) != 0;
    }
    if (options.frames) {
        host_log("%s: %d in the ranking, %d in the storage of %d, items known %02x %02x, state %d", when, (int)ranks, (int)things, *(u16 *)0x8010bf0c, seen[0], seen[1], g_scores_state);
    }
}

void slots_game_begins(void) {
    has_played = 1;
    tell("a game begins");
}

void slots_title(void) {
    if (has_played) {
        has_played = 0;
        tell("back at the title");
        scores_file_new();
        g_scores_state = 0;
    }
}
