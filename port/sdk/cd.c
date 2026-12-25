#include "types.h"
#include "sdk/psx.h"
#include "../host/host.h"
/* Sony's library for the CD drive (libcd), on the player's disc image. Reading is done at once. */

extern void film_stop(void), film_start(u32 sector);
static u32 g_sector;            /* where the drive stands */
static s32 g_last_command;

static s32 from_bcd(s32 v) { return (v >> 4) * 10 + (v & 15); }
static s32 to_bcd(s32 v) { return v / 10 << 4 | v % 10; }

CdlLOC *CdIntToPos(s32 sector, CdlLOC *pos) {
    sector += 150;
    pos->sector = to_bcd(sector % 75);
    pos->second = to_bcd(sector / 75 % 60);
    pos->minute = to_bcd(sector / 75 / 60);
    return pos;
}

s32 CdPosToInt(CdlLOC *pos) { return (from_bcd(pos->minute) * 60 + from_bcd(pos->second)) * 75 + from_bcd(pos->sector) - 150; }
s32 CdInit(void) { return 1; }
s32 CdLastCom(void) { return g_last_command; }

s32 CdSync(s32 mode, u8 *result) {
    if (result) {
        result[0] = 2;
    }
    return CdlComplete;
}

s32 CdControl(u8 command, u8 *param, u8 *result) {
    g_last_command = command;
    if (command == CdlPause || command == 8) {
        film_stop();
    }
    if (command == CdlSetloc) {
        g_sector = CdPosToInt((CdlLOC *)param);
    }
    if (result) {
        result[0] = 2;
    }
    return 1;
}

s32 CdControlF(u8 command, u8 *param) { return CdControl(command, param, 0); }
s32 CdControlB(u8 command, u8 *param, u8 *result) { return CdControl(command, param, result); }

CdlFILE *CdSearchFile(CdlFILE *file, char *name) {
    u32 sector, size;
    if (!disc_find(name, &sector, &size)) {
        return 0;
    }
    CdIntToPos(sector, &file->pos);
    file->size = size;
    return file;
}

s32 CdRead(s32 sectors, void *buf, s32 mode) {
    disc_read(g_sector, sectors, buf);
    disc_loaded(g_sector, buf);
    g_sector += sectors;
    return 1;
}

s32 CdReadSync(s32 mode, u8 *result) { return 0; }

void CdFlush(void) {}

/* A film: the drive goes on reading by itself (film.c). */
s32 CdRead2(s32 mode) {
    film_start(g_sector);
    return 1;
}
