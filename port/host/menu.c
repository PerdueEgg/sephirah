/* The settings, over the game's picture (F1, or both sticks pressed in). The game stands still while they are open. */
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>
#include "../text/text.h"
#include "host.h"
#include "settings.h"
#include "controls.h"
#include "warp.h"

/* Everything is laid out on 480 x 270 dots, and drawn as large as the window allows. */
#define WIDE 480
#define HIGH 270
enum { SECTIONS = 9, CONTROLS = 6, ROWS = 20, LEFT = 118, TOP = 44, STEP = 17, FIT = 10 };

typedef struct {
    const char *name, *help;
    int *at, kind;                              /* below */
    int low, high, step;
    const char *const *names;
} Row;
enum { NONE, SWITCH, CHOICE, PERCENT, KEY, AGAIN_KEYS, OTHER_DISC, QUIT, NAMED, DOUBLED, ENGLISH_DISC, OTHER_KEYS, WARP, WARP_NUMBER };

static const char *const on_off[] = {"Off", "On"}, *const pictures[] = {"Sharp dots", "Smooth", "Soft-edged dots"}, *const depths[] = {"PlayStation", "Exact"}, *const televisions[] = {"Off", "Subtle", "Strong"}, *const looks[] = {"PlayStation's own", "New"}, *const lights[] = {"PlayStation", "Saturn"},
    *const shapes[] = {"As the window", "16:10", "16:9", "21:9", "32:9", "4:3 TV"}, *const sizes[] = {"As the window", "1 x", "2 x", "3 x", "4 x", "5 x", "6 x", "7 x", "8 x", "9 x"}, *const languages[] = {"Japanese", "English"}, *const ways[] = {"PlayStation", "Modern"}, *const rounds[] = {"Normal", "Inverted"}, *const talks[] = {"Japanese", "Fan translation", "Official (remake)"}, *const films[] = {"Japanese", "English subtitles"};
static const int windows[] = {480, 720, 960, 1200, 1440, 1920};

static const Row display[] = {
    {"Picture", "New: drawn by the graphics card in a high resolution, with straight edges and without grain. PlayStation's own: dot by dot as the console did.", &settings.new_picture, SWITCH, 0, 1, 1, looks},
    {"Shape", "16:10 is the PlayStation's picture with nothing bent. Wider ones show more of the world at the sides. 4:3 TV presses it together, as a television did.", &settings.aspect, NAMED, 0, 5, 1, shapes},
    {"Resolution", "For the new picture: how many times the PlayStation's 384 x 240. More than the window needs makes edges softer.", &settings.resolution, NAMED, 0, 9, 1, sizes},
    {"Textures", "For the new picture: walls and creatures with sharp dots as they were drawn, smooth, or dots whose edges do not flicker.", &settings.smooth_pictures, NAMED, 0, 2, 1, pictures},
    {"Anti-aliasing", "For the new picture: the edges of walls and creatures without steps.", &settings.samples, DOUBLED, 1, 8},
    {"Anisotropic filtering", "For the new picture: floors and walls seen from the side stay clear and do not shimmer.", &settings.finer, DOUBLED, 1, 16},
    {"Light", "For the new picture. Saturn: the light of the Saturn version, with deeper black and stronger colors, and less dark in the distance.", &settings.saturn_light, SWITCH, 0, 1, 1, lights},
    {"Full screen", "The whole screen, or a window. F11 and Alt+Enter change it too.", &settings.fullscreen, SWITCH, 0, 1, 1, on_off},
    {"Window size", "How large the window is. You can also drag its edges.", &settings.window, CHOICE},
    {"Old picture's dots", "For the PlayStation's own picture and the films: every dot as it is, or softened.", &settings.smooth, SWITCH, 0, 1, 1, pictures},
};
static const Row view[] = {
    {"Smooth motion", "The game draws 20 to 30 pictures a second. On: pictures in between, as many as your screen shows.", &settings.motion, SWITCH, 0, 1, 1, on_off},
    {"Depth", "Exact: what is nearer covers what is farther, dot by dot. PlayStation: whole faces one after the other, which sometimes come out in the wrong order.", &settings.depth, SWITCH, 0, 1, 1, depths},
    {"Field of view", "How much of the world is in the picture, in degrees across. 53 is the game's own. Wider shapes of the picture add to it.", &settings.view, PERCENT, 40, 100, 1},
    {"Draw everything", "Walls, creatures and things are drawn as far as anything can be seen, so nothing appears out of nowhere. The dark in the distance stays as it is.", &settings.reach, SWITCH, 0, 1, 1, on_off},
    {"Darkness distance", "How far away the dark begins, in percent. 100 is the game's own; more lets you see farther.", &settings.fog, PERCENT, 50, 400, 10},
};
static const Row effects[] = {
    {"Ambient occlusion", "Soft shadows in corners and where things meet the floor.", &settings.corners, PERCENT, 0, 100, 5},
    {"Vignette", "The picture gets darker toward its corners.", &settings.edges, PERCENT, 0, 100, 5},
    {"Film grain", "A fine, moving grain, as on film.", &settings.grain, PERCENT, 0, 100, 5},
    {"Chromatic aberration", "Red and blue drift apart toward the edges, as through a cheap lens.", &settings.colors_apart, PERCENT, 0, 100, 5},
    {"Deeper shadows", "Makes dark places darker still, and leaves the bright ones as they are.", &settings.deeper, PERCENT, 0, 100, 5},
    {"Brightness", "Of the world, not of texts and gauges. 100 is as it is; more brings out what is in the dark.", &settings.bright, PERCENT, 50, 200, 5},
    {"Television", "The picture as on an old television: lines, a mask of colors, and with Strong a curved screen.", &settings.television, NAMED, 0, 2, 1, televisions},
};
static const Row sound[] = {
    {"Volume", "Everything together.", &settings.volume, PERCENT, 0, 100, 5},
    {"Music and films", "What comes from the disc: the music, and the sound of the films.", &settings.music, PERCENT, 0, 100, 5},
    {"Sound effects", "Steps, swords, creatures, menus.", &settings.effects, PERCENT, 0, 100, 5},
};
static const Row play[] = {
    {"Language", "Of the menus, the items and the messages. Texts change the next time the game writes them.",
     &settings.english, SWITCH, 0, 1, 1, languages},
    {"Conversations", "Fan translation: from The Nerve Tower (nervetower.neocities.org). Official: from the PlayStation 2 remake. Each needs its disc, below; one fills the other's gaps.",
     &settings.dialogue, NAMED, 0, 2, 1, talks},
    {"Films", "The films with the fan translation's subtitles, if its disc is there.", &settings.film_words, SWITCH, 0, 1, 1, films},
    {"Fan translation's disc", "Track 1 (.bin) of the PlayStation disc after the fan patch 1.0.2 by Plissken was applied to it. Enter chooses another file.", 0, ENGLISH_DISC, 1},
    {"Remake's disc", "The .iso of the American PlayStation 2 disc. Enter chooses another file.", 0, ENGLISH_DISC, 2},
    {"Skip films", "Start ends any film. Without this the game allows it only for films that you have seen before.", &settings.skip_films, SWITCH, 0, 1, 1, on_off},
    {"Choose another disc", "Forgets the disc image. The program starts again and asks for one. What you have not saved is lost.", 0, OTHER_DISC},
    {"Quit the game", "Closes the program. What you have not saved is lost.", 0, QUIT},
};
static const Row handling[] = {
    {"Controls", "Modern: mouse and keyboard, or two sticks: one walks, the other looks. PlayStation: as on the console, with the d-pad. Changing this resets the keys.", &settings.modern, OTHER_KEYS, 0, 1, 1, ways},
    {"Look up and down", "With Modern and the new picture. Off: straight ahead only, and the sky of the PlayStation.", &settings.look, SWITCH, 0, 1, 1, on_off},
    {"Mouse speed", "In percent. 0 leaves the mouse alone.", &settings.mouse_speed, PERCENT, 0, 300, 5},
    {"Mouse up and down", "Inverted: the mouse pulled toward you looks up.", &settings.mouse_invert, SWITCH, 0, 1, 1, rounds},
    {"Stick speed", "How fast the right stick looks around, in percent.", &settings.stick_speed, PERCENT, 20, 300, 5},
    {"Stick up and down", "Inverted: the stick pulled toward you looks up.", &settings.stick_invert, SWITCH, 0, 1, 1, rounds},
    {"Dead zone", "How far a stick moves before it counts, in percent. More, if you walk or turn without touching it.", &settings.dead_zone, PERCENT, 0, 60, 1},
};
static const Row restored[] = {
    {"Lost movements", "The Hungones sways on its rope, Death's blade, the Absolute God's feathers and the ventilators and machines of floor 16 move, as in the Saturn version.", &settings.lost_moves, SWITCH, 0, 1, 1, on_off},
    {"Lost sounds", "The sounds of some rooms (water, machines) and the rumbling of the Tower, which are silent in the PlayStation version.", &settings.lost_sounds, SWITCH, 0, 1, 1, on_off},
    {"Music between floors", "On: the music goes on while the next floor is loaded, and fades out if that floor has another one. Off: it stops, as on the PlayStation.", &settings.lost_music, SWITCH, 0, 1, 1, on_off},
};
static int warp_to = 1;
#define NO_SAVE " After a warp nothing is saved until you are back at the title."
static const Row warps[] = {
    {"Go to floor", "Left and right choose the floor of the tower, 0 is the town. Enter goes there." NO_SAVE, &warp_to, WARP_NUMBER, 0, WARP_FLOORS - 1, 1},
    {"To the way down", "Next to the light that leads to the next floor: to hear the music go on." , 0, WARP, WARP_LIGHT},
    {"Hungones", "The hanged man, before you. It wakes when you walk under it; then step back and look." NO_SAVE, 0, WARP, WARP_HUNGONES},
    {"Ventilators", "Floor 16. They stand still in the PlayStation version. Look up a little." NO_SAVE, 0, WARP, WARP_SQUARES},
    {"Death", "In the same room as you. The blade is thrown when its scythe has hit you." NO_SAVE, 0, WARP, WARP_DEATH},
    {"Tower", "It looks like a wall before you and wakes when you come near. Step back then: it shakes and rumbles." NO_SAVE, 0, WARP, WARP_TOWER},
    {"Absolute God", "The bottom, with an Angelic Rifle in the bag. Equip it, walk on until the god is bright, and shoot: the feathers." NO_SAVE, 0, WARP, WARP_GOD},
    {"Room sounds, floor 10", "In a room that has got its sound back. Switch Lost sounds off and on to compare." NO_SAVE, 0, WARP, WARP_ROOM_1},
    {"Room sounds, floor 11", "In a room that has got its sound back. Switch Lost sounds off and on to compare." NO_SAVE, 0, WARP, WARP_ROOM_2},
    {"Room sounds, floor 13", "In a room that has got its sound back. Switch Lost sounds off and on to compare." NO_SAVE, 0, WARP, WARP_ROOM_3},
    {"Room sounds, floor 15", "In a room that has got its sound back. Switch Lost sounds off and on to compare." NO_SAVE, 0, WARP, WARP_ROOM_4},
    {"Nothing hurts me", "No creature can take your health away. Off again when the program is closed.", &settings.unhurt, SWITCH, 0, 1, 1, on_off},
};
static Row controls[ACTIONS + 1];
static const struct { const char *name; const Row *rows; int count; } sections[SECTIONS] = {
    {"Game", play, 8}, {"Display", display, 10}, {"View", view, 5}, {"Effects", effects, 7}, {"Sound", sound, 3}, {"Controls", handling, 7}, {"Keys", controls, ACTIONS + 1}, {"Saturn", restored, 3}, {"Warp", warps, 12},
};

static int open, section, row, first, in_rows, waiting, sure, mouse_x, mouse_y;     /* waiting: for a key or button for this row; sure: asks once more */
static unsigned held_before = ~0u, held_since;
static SDL_Texture *letters;                    /* every letter that has been needed, 16 x 16 dots each */
static float scale, off_x, off_y;

int menu_open(void) { return open; }

void menu_toggle(void) {
    int i;
    for (i = 0; i <= ACTIONS; i++) {
        Row r = {i < ACTIONS ? action_names[i] : "Back to the first ones", i < ACTIONS ? "Enter or a click, then the new key, mouse button or button of the controller. Each keeps the last "
                 "two. Delete takes them all away. Escape is always back or pause." : "All keys and buttons as they were in the beginning.", 0, i < ACTIONS ? KEY : AGAIN_KEYS, i};
        controls[i] = r;
    }
    open = !open;
    waiting = sure = 0;
    held_before = ~0u;
    if (!open) {
        settings_save();
    }
}

static const Row *now(void) { return &sections[section].rows[row]; }

static void change(const Row *r, int by, int round) {
    int i, n = sizeof windows / sizeof *windows;
    if (r->kind == SWITCH || r->kind == OTHER_KEYS) {
        *r->at = !*r->at;
        if (r->kind == OTHER_KEYS) {
            settings_default_controls();
        }
    } else if (r->kind == PERCENT || r->kind == WARP_NUMBER) {
        *r->at += by * r->step;
        *r->at = *r->at < r->low ? r->low : *r->at > r->high ? r->high : *r->at;
    } else if (r->kind == DOUBLED) {
        i = by > 0 ? *r->at * 2 : *r->at / 2;
        *r->at = i < r->low ? r->low : i > r->high ? (round ? r->low : r->high) : i;
    } else if (r->kind == NAMED) {
        i = *r->at + by;
        *r->at = i < r->low ? r->low : i > r->high ? (round ? r->low : r->high) : i;
    } else if (r->kind == CHOICE) {
        for (i = 0; i < n - 1 && windows[i] < *r->at; i++) {
        }
        i += by;
        *r->at = windows[i < 0 ? 0 : i >= n ? (round ? 0 : n - 1) : i];
        settings.fullscreen = 0;
    }
    video_apply();
}

static void choose(void) {
    const Row *r = now();
    if (r->kind == KEY) {
        waiting = 1;
    } else if (r->kind == AGAIN_KEYS) {
        settings_default_controls();
    } else if (r->kind == WARP || r->kind == WARP_NUMBER) {
        if (controls_stage()) {
            warp_ask(r->kind == WARP ? r->low : WARP_FLOOR, warp_to);
            menu_toggle();
        }
    } else if (r->kind == ENGLISH_DISC) {
        host_choose_other(r->low);
    } else if (r->kind == QUIT || r->kind == OTHER_DISC) {
        if (!sure) {
            sure = 1;
            return;
        }
        settings_save();
        if (r->kind == QUIT) {
            host_end(0);
        }
        host_again();
    } else if (r->kind != PERCENT) {
        change(r, 1, 1);
    }
}

static void move(int x, int y) {
    sure = 0;
    if (y && !in_rows) {
        section = (section + y + SECTIONS) % SECTIONS;
        row = first = 0;
    } else if (y) {
        row = (row + y + sections[section].count) % sections[section].count;
    } else if (!in_rows) {
        in_rows = x > 0;
    } else if (now()->at) {
        change(now(), x, 0);
    } else if (x < 0) {
        in_rows = 0;
    }
    first = row < first ? row : row >= first + FIT ? row - FIT + 1 : first;
}

static void ok(void) {
    if (!in_rows) {
        in_rows = 1;
    } else {
        choose();
    }
}

static void back(void) {
    if (sure) {
        sure = 0;
    } else if (in_rows) {
        in_rows = 0;
    } else {
        menu_toggle();
    }
}

/* A new key goes in front, the one that was there behind it. One key does one thing. */
static void bind(int first, int value) {
    int i, *b = settings.binds[now()->low] + first;
    if (value < 0) {
        for (i = 0; i < SLOTS; i++) {
            settings.binds[now()->low][i] = -1;
        }
    } else if (b[0] != value) {
        for (i = 0; i < ACTIONS; i++) {
            int *o = settings.binds[i] + first;
            if (o[1] == value) {
                o[1] = -1;
            }
            if (o[0] == value) {
                o[0] = o[1];
                o[1] = -1;
            }
        }
        b[1] = b[0];
        b[0] = value;
    }
    waiting = 0;
    held_before = ~0u;
}

static int inside(float x, float y, float w, float h) { return mouse_x >= x && mouse_x < x + w && mouse_y >= y && mouse_y < y + h; }

static void pointed(int click) {
    int i;
    for (i = 0; i < SECTIONS; i++) {
        if (click && inside(14, TOP + i * STEP, LEFT - 24, STEP)) {
            section = i;
            row = first = in_rows = sure = 0;
            return;
        }
    }
    for (i = 0; i < FIT && first + i < sections[section].count; i++) {
        if (inside(LEFT, TOP + i * STEP, WIDE - LEFT - 14, STEP)) {
            sure = row == first + i ? sure : 0;
            row = first + i;
            in_rows = 1;
            if (click && now()->kind == PERCENT) {
                const Row *r = now();
                int v = mouse_x < 330 ? 0 : (mouse_x - 330) * (r->high - r->low) / 100;
                v = r->low + (v + r->step / 2) / r->step * r->step;
                *r->at = v > r->high ? r->high : v;
                video_apply();
            } else if (click) {
                choose();
            }
            return;
        }
    }
}

int menu_event(const SDL_Event *e) {
    if (e->type == SDL_EVENT_KEY_DOWN && e->key.scancode == SDL_SCANCODE_F1 && !e->key.repeat) {
        menu_toggle();
        return 1;
    }
    if (!open) {
        return 0;
    }
    if (e->type == SDL_EVENT_KEY_DOWN) {
        SDL_Scancode k = e->key.scancode;
        if (waiting) {
            if (k == SDL_SCANCODE_ESCAPE) {
                waiting = 0;
            } else if (k == SDL_SCANCODE_DELETE) {
                bind(0, -1);
            } else if (!e->key.repeat && k != SDL_SCANCODE_F11) {
                bind(0, k);
            }
            return 1;
        }
        switch (k) {
        case SDL_SCANCODE_UP: move(0, -1); break;
        case SDL_SCANCODE_DOWN: move(0, 1); break;
        case SDL_SCANCODE_LEFT: move(-1, 0); break;
        case SDL_SCANCODE_RIGHT: move(1, 0); break;
        case SDL_SCANCODE_RETURN:
            if (e->key.mod & SDL_KMOD_ALT) {
                return 0;
            }
            /* fall through */
        case SDL_SCANCODE_SPACE:
            if (!e->key.repeat) {
                ok();
            }
            break;
        case SDL_SCANCODE_ESCAPE: case SDL_SCANCODE_BACKSPACE: back(); break;
        default: return 0;
        }
        return 1;
    }
    if (waiting && e->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
        bind(2, e->gbutton.button);
        return 1;
    }
    if (waiting && e->type == SDL_EVENT_GAMEPAD_AXIS_MOTION && e->gaxis.value > 16000 && (e->gaxis.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER || e->gaxis.axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)) {
        bind(2, e->gaxis.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER ? TRIGGER_LEFT : TRIGGER_RIGHT);
        return 1;
    }
    if (scale > 0 && (e->type == SDL_EVENT_MOUSE_MOTION || e->type == SDL_EVENT_MOUSE_BUTTON_DOWN)) {
        mouse_x = (int)(((e->type == SDL_EVENT_MOUSE_MOTION ? e->motion.x : e->button.x) - off_x) / scale);
        mouse_y = (int)(((e->type == SDL_EVENT_MOUSE_MOTION ? e->motion.y : e->button.y) - off_y) / scale);
        if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN && waiting) {
            if (e->button.button <= 5) {
                bind(0, MOUSE_FIRST + e->button.button);
            }
        } else {
            pointed(e->type == SDL_EVENT_MOUSE_BUTTON_DOWN);
        }
        return 1;
    }
    if (e->type == SDL_EVENT_MOUSE_WHEEL && !waiting) {
        in_rows = 1;
        move(0, e->wheel.y > 0 ? -1 : 1);
        return 1;
    }
    return 0;
}

/* SDL's own buttons, a bit each, so that the menu works whatever the player has made of the others. Once a picture. */
void menu_buttons(unsigned held) {
    unsigned new = held & ~held_before;
    const unsigned ways = 1 << SDL_GAMEPAD_BUTTON_DPAD_UP | 1 << SDL_GAMEPAD_BUTTON_DPAD_DOWN | 1 << SDL_GAMEPAD_BUTTON_DPAD_LEFT | 1 << SDL_GAMEPAD_BUTTON_DPAD_RIGHT;
    if (held != held_before) {
        held_since = 0;
    } else if (++held_since > 24 && held_since % 5 == 0) {
        new = held & ways;
    }
    held_before = held;
    if (waiting) {
        return;
    }
    if (new & 1 << SDL_GAMEPAD_BUTTON_DPAD_UP) {
        move(0, -1);
    } else if (new & 1 << SDL_GAMEPAD_BUTTON_DPAD_DOWN) {
        move(0, 1);
    } else if (new & 1 << SDL_GAMEPAD_BUTTON_DPAD_LEFT) {
        move(-1, 0);
    } else if (new & 1 << SDL_GAMEPAD_BUTTON_DPAD_RIGHT) {
        move(1, 0);
    } else if (new & 1 << SDL_GAMEPAD_BUTTON_SOUTH) {
        ok();
    } else if (new & (1 << SDL_GAMEPAD_BUTTON_EAST)) {
        back();
    } else if (new & 1 << SDL_GAMEPAD_BUTTON_START) {
        menu_toggle();
    }
}

/* ---- drawing ---- */

static void box(SDL_Renderer *to, float x, float y, float w, float h, unsigned color) {
    SDL_FRect r = {off_x + x * scale, off_y + y * scale, w * scale, h * scale};
    SDL_SetRenderDrawBlendMode(to, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(to, color >> 24, color >> 16, color >> 8, color);
    SDL_RenderFillRect(to, &r);
}

static float text(SDL_Renderer *to, float x, float y, const char *say, unsigned color) {
    static unsigned char all[16 * 95 * 16], dots[16 * 16];
    char one[2] = {0};
    if (!letters) {
        static unsigned char rgba[95 * 16 * 16][4];
        int i, a, b;
        for (i = 0; i < 95; i++) {
            one[0] = 32 + i;
            text_line(one, dots, 16);
            for (a = 0; a < 16; a++) {
                for (b = 0; b < 16; b++) {
                    int d = all[a * 95 * 16 + i * 16 + b] = dots[a * 16 + b];
                    unsigned char *p = rgba[a * 95 * 16 + i * 16 + b];
                    p[0] = p[1] = p[2] = d == 1 ? 255 : 0;
                    p[3] = d == 1 ? 255 : d ? 160 : 0;
                }
            }
        }
        letters = SDL_CreateTexture(to, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, 95 * 16, 16);
        SDL_UpdateTexture(letters, 0, rgba, 95 * 16 * 4);
        SDL_SetTextureBlendMode(letters, SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(letters, SDL_SCALEMODE_NEAREST);
    }
    SDL_SetTextureColorMod(letters, color >> 24, color >> 16, color >> 8);
    SDL_SetTextureAlphaMod(letters, color);
    for (; *say; say++) {
        if (*say > 32 && *say < 127) {
            SDL_FRect from = {(*say - 32) * 16, 0, 16, 16}, at = {off_x + x * scale, off_y + y * scale, 16 * scale, 16 * scale};
            SDL_RenderTexture(to, letters, &from, &at);
        }
        one[0] = *say;
        x += text_wide(one) - 1;
    }
    return x;
}

static void text_in_lines(SDL_Renderer *to, float x, float y, int room, const char *say, unsigned color) {
    char line[200];
    while (*say) {
        int n = 0, good = 0;
        for (;;) {
            if (say[n] == ' ' || !say[n]) {
                snprintf(line, sizeof line, "%.*s", n, say);
                if (good && text_wide(line) > room) {
                    break;
                }
                good = n;
                if (!say[n]) {
                    break;
                }
            }
            n++;
        }
        snprintf(line, sizeof line, "%.*s", good, say);
        text(to, x, y, line, color);
        y += 14;
        say += good;
        while (*say == ' ') {
            say++;
        }
    }
}

void menu_forget(void) {
    SDL_DestroyTexture(letters);
    letters = 0;
}

#define PALE 0xe8dcc8ff
#define DIM 0x9a8f80ff
#define LIT 0xffb070ff
#define RUST 0x7a2a18c0

void menu_draw(SDL_Renderer *to) {
    int w, h, i;
    const Row *r;
    char say[80];
    SDL_GetRenderOutputSize(to, &w, &h);
    scale = w * HIGH > h * WIDE ? h / (float)HIGH : w / (float)WIDE;
    if (scale >= 2) {
        scale = (int)(scale * 2) / 2.0f;        /* whole dots look better */
    }
    off_x = (int)((w - WIDE * scale) / 2);
    off_y = (int)((h - HIGH * scale) / 2);
    SDL_SetRenderDrawBlendMode(to, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(to, 0, 0, 0, 150);
    SDL_RenderFillRect(to, 0);
    box(to, 6, 6, WIDE - 12, HIGH - 12, 0x100a08e0);
    box(to, 6, 30, WIDE - 12, 1, RUST);
    box(to, LEFT - 8, 31, 1, HIGH - 76, RUST);
    box(to, 6, HIGH - 45, WIDE - 12, 1, RUST);
    text(to, 16, 11, "SEPHIRAH", LIT);
    text(to, LEFT, 11, sections[section].name, PALE);
    for (i = 0; i < SECTIONS; i++) {
        if (i == section) {
            box(to, 12, TOP + i * STEP, LEFT - 24, STEP - 1, in_rows ? 0x7a2a1850 : RUST);
        }
        text(to, 18, TOP + i * STEP, sections[i].name, i == section ? PALE : DIM);
    }
    if (section == CONTROLS) {
        text(to, 215, 28, "Keys and mouse", DIM);
        text(to, 356, 28, "Controller", DIM);
    }
    for (i = 0; i < FIT && first + i < sections[section].count; i++) {
        int y = TOP + i * STEP, is = in_rows && first + i == row;
        unsigned color = is ? 0xffffffff : PALE;
        r = &sections[section].rows[first + i];
        if (is) {
            box(to, LEFT - 4, y, WIDE - LEFT - 8, STEP - 1, RUST);
        }
        text(to, LEFT + 2, y, r->name, color);
        if (r->kind == SWITCH || r->kind == NAMED || r->kind == OTHER_KEYS) {
            text(to, 330, y, r->names[*r->at], color);
        } else if (r->kind == CHOICE) {
            snprintf(say, sizeof say, "%d x %d", video_window_wide(), *r->at);
            text(to, 330, y, say, color);
        } else if (r->kind == DOUBLED) {
            snprintf(say, sizeof say, *r->at > 1 ? "%d x" : "Off", *r->at);
            text(to, 330, y, say, color);
        } else if (r->kind == PERCENT) {
            box(to, 330, y + 7, 100, 3, 0x000000ff);
            box(to, 330, y + 7, (*r->at - r->low) * 100 / (r->high - r->low), 3, LIT);
            snprintf(say, sizeof say, "%d", *r->at);
            text(to, 440, y, say, color);
        } else if (r->kind == WARP || r->kind == WARP_NUMBER) {
            snprintf(say, sizeof say, r->kind == WARP ? "Go" : *r->at ? "< %d >" : "< Town >", *r->at);
            text(to, 330, y, controls_stage() ? say : "Only during the game", controls_stage() ? color : DIM);
        } else if (r->kind == KEY) {
            if (is && waiting) {
                text(to, 230, y, "Press a key or a button ...", LIT);
            } else {
                static const int places[SLOTS] = {215, 285, 356, 420};
                int k;
                for (k = 0; k < SLOTS; k++) {
                    const char *name = settings_bind_name(k, settings.binds[r->low][k], 0);
                    text(to, places[k], y, k % 2 && !strcmp(name, "-") ? "" : name, color);
                }
            }
        } else if (r->kind == ENGLISH_DISC) {
            text(to, 330, y, dialogue_have(r->low) ? "Found" : "Not there yet", dialogue_have(r->low) ? color : LIT);
        } else if (is && sure) {
            text(to, 330, y, "Sure? Once more.", LIT);
        }
    }
    if (first > 0) {
        text(to, WIDE - 40, 28, "more", DIM);
    }
    if (first + FIT < sections[section].count) {
        text(to, WIDE - 40, TOP + FIT * STEP - 4, "more", DIM);
    }
    text_in_lines(to, 16, HIGH - 42, WIDE - 34, in_rows ? now()->help : "Up and down: section.  Right or Enter: its settings.  Escape or F1: back to the game.", DIM);
    if (section == CONTROLS && !in_rows) {
        text(to, 16, HIGH - 28, "This menu itself always uses the arrow keys, Enter and Escape, or the controller's cross and A / B.", DIM);
    }
}
