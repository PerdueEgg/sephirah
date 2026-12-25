#include "types.h"
#include "sdk/psx.h"
#include "../host/host.h"
#include "../mdec/xa_adpcm.h"
/* Sony's library for the CD drive (libcd), on the player's disc image. Files are read at once. Music and films are read as the disc turns: 75 sectors a
 * second, or 150, along with the TV's pictures. Their sound lies between other sectors: a piece of music shares its file with others, each has every fourth. */

#define BLANKS 59.826
extern void film_sector(u8 *sector);

static u32 g_sector;            /* where the drive stands */
static s32 g_last_command;
static u8 g_result[8];
static u8 g_mode;               /* 0x80 = twice as fast, 0x40 = sound goes to the speakers, 8 = only the file and channel that are wanted */
static u8 g_file, g_channel;
static s32 g_turning;           /* 1 = reads on and on, 2 = a film */
static double g_behind;
static XaDecoder g_voice;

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
s32 disc_turning(void) { return g_turning; }

static void turn(s32 how) {
    if (g_turning && !how) {
        audio_cd_stop();
    }
    if (how) {
        g_behind = 0;
        xa_reset(&g_voice);
        audio_cd_stop();
    }
    g_turning = how;
}

/* what the last command has answered */
s32 CdSync(s32 mode, u8 *result) {
    s32 i;
    for (i = 0; result && i < 8; i++) {
        result[i] = g_result[i];
    }
    return CdlComplete;
}

s32 CdControl(u8 command, u8 *param, u8 *result) {
    s32 i;
    g_last_command = command;
    for (i = 0; i < 8; i++) {
        g_result[i] = 0;
    }
    g_result[0] = 2;
    switch (command) {
    case CdlSetloc:
        g_sector = CdPosToInt((CdlLOC *)param);
        break;
    case CdlSetmode:
        g_mode = param[0];
        break;
    case CdlSetfilter:
        g_file = param[0];
        g_channel = param[1];
        break;
    case CdlReadS:
        if (param) {
            g_sector = CdPosToInt((CdlLOC *)param);
        }
        turn(1);
        break;
    case 8:                                     /* stop */
    case CdlPause:
        turn(0);
        break;
    case CdlGetlocP:                            /* track, index, place in the track, place on the disc */
        g_result[0] = g_result[1] = 1;
        CdIntToPos(g_sector - 150, (CdlLOC *)&g_result[2]);
        CdIntToPos(g_sector, (CdlLOC *)&g_result[5]);
        break;
    }
    return result ? (CdSync(0, result), 1) : 1;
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

/* A file; whatever else the drive was doing is over. */
s32 CdRead(s32 sectors, void *buf, s32 mode) {
    turn(0);
    disc_read(g_sector, sectors, buf);
    disc_loaded(g_sector, buf);
    g_sector += sectors;
    return 1;
}

s32 CdReadSync(s32 mode, u8 *result) { return 0; }
void CdFlush(void) {}

/* A film: the drive goes on reading by itself (film.c). */
s32 CdRead2(s32 mode) {
    g_mode = mode;
    turn(2);
    return 1;
}

/* once for every picture of the TV */
void disc_turns(void) {
    static u8 sector[2336];
    static s16 sound[18 * 224 * 2];
    s32 rate, channels, count;
    if (!g_turning) {
        return;
    }
    for (g_behind += (g_mode & 0x80 ? 150 : 75) / BLANKS; g_behind >= 1; g_behind--) {
        disc_read_raw(g_sector++, sector);      /* 8 bytes say what it is: file, channel, kind, coding, and again */
        if (sector[2] & 4) {
            if (g_mode & 0x40 && (!(g_mode & 8) || (sector[0] == g_file && sector[1] == g_channel))) {
                count = xa_decode_sector(&g_voice, sector + 8, sector[3], sound, &rate, &channels);
                audio_cd(sound, count, rate, channels);
            }
        } else if (g_turning == 2) {
            film_sector(sector);
        }
    }
}
