/* The thing that can be thrown (port/sdk/quick.c), in the lower right corner: its name in a frame, with the letters and frames of the settings menu. */
#include <stdio.h>
#include <string.h>
#include "host.h"
#include "pixel.h"
#include "slot.h"

enum { MARGIN = 10, LEAST = 110, TALL = 24 };
static char says[128];
static int is_dim;
static unsigned shown_at, changes = 1;

EITHER_SIDE void slot_show(const char *say, int dim) {
    say = say ? say : "";
    if (strcmp(say, says) || dim != is_dim) {
        snprintf(says, sizeof says, "%s", say);
        is_dim = dim;
        changes++;
    }
    shown_at = video_blanks() + 1;
}

EITHER_SIDE unsigned slot_state(void) { return *says && shown_at && video_blanks() + 1 - shown_at < 10 ? changes : 0; }

void slot_draw(struct SDL_Renderer *to, const float at[4]) {
    int text, wide, high = (int)at[3], across = high * WIDE / HIGH;
    if (!slot_state()) {
        return;
    }
    text = pixel_wide(says);
    wide = text + 20 < LEAST ? LEAST : text + 20;
    pixel_clear();
    pixel_frame(WIDE - MARGIN - wide, HIGH - MARGIN - TALL, wide, TALL);
    pixel_text(WIDE - MARGIN - wide + (wide - text) / 2, HIGH - MARGIN - TALL + 4, says, is_dim ? PIXEL_GREY : PIXEL_WHITE);
    pixel_show(to, LAYER_SLOT, (int)(at[0] + at[2]) - across, (int)at[1], across, high);
}
