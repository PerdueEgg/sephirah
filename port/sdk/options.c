#include "types.h"
#include "globals.h"
#include "saves.h"
#include "../host/controls.h"
#include "../host/settings.h"
/* The game's own settings (title, Options: Settings and Brightness) and the ones of the F1 menu are the same: they are kept with the port's (sephirah.ini), once for all slots, and the
 * game's screens show and change those. What the game keeps of its own, in the system data and in each saved game, is written over before it is used. */
extern s32 g_motor_off;
extern u8 g_mono, g_effects_setting, g_music_setting;
extern u16 g_options_place, g_title_pressed;
extern u8 title_busy;
extern u16 g_buttons_first[5];
extern void n_sound_settings_apply(s32 quiet), n_bright_bright_main(void), sound_settings_apply(s32 quiet), sound_apply_mono(void), status_change_light(void), options_draw(u16 place);
#define LIGHT_SHARED (*(volatile s32 *)0x8010b808)
#define LIGHT_NOW (*(volatile s32 *)0x8010c9e8)
#define LIGHT 5038                              /* the game's own, 1.23 */
#define IS_SET_UP(self) (*(u16 *)((self) + 0x24) & 1)
#define FULL 7

static s32 light(void) { return LIGHT * settings.bright / 100; }
static s32 steps_of(s32 percent) { return (percent * FULL + 50) / 100; }       /* the game has 0 to 7 */
static s32 percent_of(s32 steps) { return (steps * 100 + FULL / 2) / FULL; }

static void put(void) {
    SCORES->remember_place = !settings.menu_memory;                             /* (0 = it remembers) */
    SCORES->mono = settings.mono;
    SCORES->motor_off = !settings.vibration;
    SCORES->music_volume = steps_of(settings.music);
    SCORES->effects_volume = steps_of(settings.effects);
}

/* The volumes are made where all is mixed (port/host/audio.c), the game itself always plays at its loudest. */
void options_sound_apply(s32 quiet) {
    g_effects_setting = g_music_setting = FULL;
    n_sound_settings_apply(quiet);
}

/* Around the game's loading of a saved or a new game (port/sdk/warp.c). Which button does what is chosen with the keybinds; the console's always have their first meaning. */
void options_before_load(void) {
    s32 n;
    put();
    for (n = 0; n < 5; n++) {
        SCORES->buttons[n] = g_buttons_first[n];
    }
    SCORES->buttons_kind = 0;
}

void options_after_load(void) {
    LIGHT_SHARED = LIGHT_NOW = light();
    g_motor_off = !settings.vibration;
    g_mono = 0;                                 /* mono is made in port/host/audio.c, for music and films too */
    sound_apply_mono();
}

/* On a floor, every picture: what has been changed in the F1 menu counts at once. */
void options_follow(void) {
    g_motor_off = !settings.vibration;
    g_state.flags = settings.menu_memory ? g_state.flags | 0x200000 : g_state.flags & ~0x200000;
    if (LIGHT_NOW != light()) {
        LIGHT_SHARED = LIGHT_NOW = light();
        status_change_light();
    }
}

/* Stands around the game's settings (port/sdk/pointer.c). 1 = this picture was ours */
s32 options_before(u8 *self) {
    if (SCORES->remember_place != !settings.menu_memory || SCORES->mono != settings.mono || SCORES->motor_off != !settings.vibration || SCORES->music_volume != steps_of(settings.music) ||
        SCORES->effects_volume != steps_of(settings.effects)) {
        if (IS_SET_UP(self) && title_busy) {
            return 0;
        }
        put();                                  /* changed in the F1 menu meanwhile */
        if (IS_SET_UP(self)) {
            options_draw(g_options_place);
        }
    }
    if (IS_SET_UP(self) && !title_busy && g_options_place == 4 && g_title_pressed & 0x8a0) {
        sound_play(0xaa05, 0, 0);
        g_title_pressed = 0;
        menu_open_keys();
        return 1;
    }
    return 0;
}

void options_after(void) {
    s32 music = SCORES->music_volume != steps_of(settings.music), effects = SCORES->effects_volume != steps_of(settings.effects);
    if (music || effects || SCORES->remember_place != !settings.menu_memory || SCORES->mono != settings.mono || SCORES->motor_off != !settings.vibration) {
        settings.music = music ? percent_of(SCORES->music_volume) : settings.music;                 /* the exact value stays if this one was not touched */
        settings.effects = effects ? percent_of(SCORES->effects_volume) : settings.effects;
        settings.menu_memory = !SCORES->remember_place;
        settings.mono = SCORES->mono;
        settings.vibration = !SCORES->motor_off;
        settings_save();
    }
    g_scores_state &= ~2;                       /* nothing of it is in the system data any more: the title need not ask whether to save that */
}

/* The brightness screen: begins with ours, and what is confirmed there is ours. */
void options_bright(void) {
    LIGHT_SHARED = light();
    n_bright_bright_main();
    if (g_mode == 1) {
        s32 percent = (LIGHT_SHARED * 100 + LIGHT / 2) / LIGHT;
        settings.bright = percent < BRIGHT_LEAST ? BRIGHT_LEAST : percent > BRIGHT_MOST ? BRIGHT_MOST : percent;
        settings_save();
    }
}
