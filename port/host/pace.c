/* How evenly everything runs: the display in the upper right corner (F1, Display), and a few lines in sephirah.log where it did not. */
#include <SDL3/SDL.h>
#include <stdio.h>
#include "host.h"
#include "pixel.h"
#include "settings.h"
#include "pace.h"

enum { MARGIN = 8, TALL = 40 };
static char says[64], more[64];
static unsigned changes = 1;
static int shown;
static Uint64 since, shown_last, longest, worked, work_most, begun;
static int drops_told;
static double refresh;

void pace_refresh(double rate) { refresh = rate; }

/* a picture is in the window */
void pace_shown(void) {
    Uint64 now = SDL_GetTicksNS();
    if (shown_last && now - shown_last > longest) {
        longest = now - shown_last;
    }
    shown_last = now;
    shown++;
}

/* The game works between two pictures of the console: 1 = begins, 0 = is through. pace_not: so much of that time was spent on showing something. */
void pace_game(int begins) {
    Uint64 now = SDL_GetTicksNS();
    if (begins) {
        begun = now;
        worked = 0;
    } else if (begun) {
        worked = now - begun - worked;
        work_most = worked > work_most && worked < SDL_NS_PER_SECOND ? worked : work_most;
        begun = 0;
    }
}
void pace_not(unsigned long long time) { worked += time; }

static Uint64 parts[PACE_PARTS];
void pace_part(int part, unsigned long long since) { parts[part] += SDL_GetTicksNS() - since; }
void pace_goes_on(void) { SDL_zeroa(parts); }
void pace_held_up(double time, int alone) {
    static int told_of;
    if (told_of++ < 60) {
        double rest = time - (parts[0] + parts[1] + parts[2]) / 1e6;
        host_log("held up at %.1f s for %.0f ms (window %.0f, drawing %.0f, screen %.0f, game and files %.0f), the sound went on alone for %d ms", SDL_GetTicksNS() / 1e9, time, parts[PACE_WINDOW] / 1e6, parts[PACE_DRAWING] / 1e6, parts[PACE_SCREEN] / 1e6, rest > 0 ? rest : 0, alone);
    }
}

/* the menu was open, or a file was loaded: that says nothing */
void pace_begin(void) {
    since = SDL_GetTicksNS();
    shown = 0;
    shown_last = longest = work_most = 0;
    drops_told = audio_drops();
}

void pace_blank(void) {
    static int told;
    Uint64 now = SDL_GetTicksNS(), time = now - since;
    int drops = audio_drops() - drops_told;
    if (!since || time > 3 * SDL_NS_PER_SECOND) {
        pace_begin();
        return;
    }
    if (time < SDL_NS_PER_SECOND) {
        return;
    }
    snprintf(says, sizeof says, "%.0f FPS   CPU %.0f ms", shown * 1e9 / time, work_most / 1e6);
    snprintf(more, sizeof more, "Max %.0f ms   Audio Drops %d", longest / 1e6, audio_drops());
    changes++;
    if (settings.motion && (longest > 40000000 || drops) && told < 40) {
        told++;
        host_log("uneven at %.0f s: %d pictures (%.0f Hz), the longest %.0f ms, the game %.0f ms, sound ran out %d times", now / 1e9, shown, refresh, longest / 1e6, work_most / 1e6, drops);
    }
    pace_begin();
}

unsigned pace_state(void) { return settings.performance && *says ? changes : 0; }

void pace_draw(struct SDL_Renderer *to, const float at[4]) {
    int one = pixel_wide(says), two = pixel_wide(more), wide = (one > two ? one : two) + 20, high = (int)at[3], across = high * WIDE / HIGH;
    if (!pace_state()) {
        return;
    }
    pixel_clear();
    pixel_frame(WIDE - MARGIN - wide, MARGIN, wide, TALL);
    pixel_text(WIDE - MARGIN - wide + 10, MARGIN + 4, says, PIXEL_WHITE);
    pixel_text(WIDE - MARGIN - wide + 10, MARGIN + 20, more, PIXEL_WHITE);
    pixel_show(to, LAYER_PACE, (int)(at[0] + at[2]) - across, (int)at[1], across, high);
}
