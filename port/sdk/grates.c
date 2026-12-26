#include "types.h"
#include "globals.h"
#include "sdk/psx.h"
#include "../host/settings.h"
/* The grates of the floors BF01 to BF09. The Saturn has slats there; for the PlayStation they were drawn anew, with six small windows. The slats are still on its disc, in the
 * pictures of the tower's entrance, and take the place of the others if the player wants them. The picture and its colors are used for nothing else. */

int disc_find(const char *name, unsigned *sector, unsigned *size);
void disc_read(unsigned sector, unsigned count, void *to);

enum { GRATE = 6, SIZE = 8192, SLATS = 0xb4a0, SLAT_COLORS = 0x18ea4 + 6 * 32 };       /* the last two: in MAP\TURO.TXD */
#define WINDOWS 0x02c6c767                      /* a sum of the picture with the windows */
#define FILE_AT 0x80181800
#define PLACES 0x299                            /* of the floor's pictures (decomp/src/main/picture.c) */
#define TABLES 0x85
extern __declspec(data) ImagePlace g_image_places[];
extern void clut_load(s32 index, void *src, u16 count);
static u8 kinds[2][SIZE + 32];                  /* the windows, the slats, each with its colors */
static FloorData *floor_is;                     /* this floor has them */
static s32 shown;

static void put(void) {
    u8 *kind = kinds[shown = settings.grates];
    memcpy((u8 *)FILE_AT + floor_is->images[GRATE].at, kind, SIZE);
    memcpy((u8 *)FILE_AT + floor_is->cluts + GRATE * 32, kind + SIZE, 32);
}

/* The floor's pictures are in memory, and about to go to the video memory. */
void grates_choose(FloorData *floor) {
    FloorImage *image = &floor->images[GRATE];
    u8 *at = (u8 *)FILE_AT + image->at;
    u32 sum = 0x811c9dc5, sector, size;
    s32 n;
    floor_is = 0;
    if (floor->image_count <= GRATE || image->width != 128 || image->height != 128) {
        return;
    }
    for (n = 0; n < SIZE; n++) {
        sum = (sum ^ at[n]) * 0x01000193;
    }
    if (sum != WINDOWS) {
        return;
    }
    memcpy(kinds[0], at, SIZE);
    memcpy(kinds[0] + SIZE, (u8 *)FILE_AT + floor->cluts + GRATE * 32, 32);
    if (!kinds[1][SIZE + 2]) {
        static u8 file[52 * 2048];
        if (!disc_find("\\MAP\\TURO.TXD;1", &sector, &size) || size < SLAT_COLORS + 32) {
            return;
        }
        disc_read(sector, sizeof file / 2048, file);
        memcpy(kinds[1], file + SLATS, SIZE);
        memcpy(kinds[1] + SIZE, file + SLAT_COLORS, 32);
    }
    floor_is = floor;
    put();
}

/* Once a picture: the player may have chosen the other ones. */
void grates_update(void) {
    ImagePlace *place = &g_image_places[PLACES + GRATE];
    RECT area;
    if (!floor_is || floor_is != g_floor || shown == settings.grates) {
        return;
    }
    put();
    area.x = place->x + place->u / 4;
    area.y = place->y + place->v;
    area.w = 32;
    area.h = 128;
    LoadImage(&area, (void *)(FILE_AT + floor_is->images[GRATE].at));
    clut_load(TABLES + GRATE, (void *)(FILE_AT + floor_is->cluts + GRATE * 32), 1);
    DrawSync(0);
}
