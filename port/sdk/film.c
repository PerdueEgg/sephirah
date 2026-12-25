#include "types.h"
#include "sdk/psx.h"
#include "../host/host.h"
#include "../mdec/mdec.h"
#include "../mdec/xa_adpcm.h"
/* Films: Sony's libraries for reading pictures from the running disc (the St functions of libcd) and for the picture processor (libpress), on
 * Zeptar's decoder (port/mdec). The game's film player follows Sony's example program: it takes a packed picture from a ring of sectors, unpacks it, and is
 * called back for every strip that is done.
 *
 * The disc turns with the TV's pictures: 150 sectors a second. A sector with sound goes to the speakers, one with a part of a picture to the ring. */

typedef struct { u16 id, type, part, parts; u32 number; s32 bytes; u16 width, height; u32 rest[3]; } Header;     /* the first 32 bytes of a sector */
#define DATA 2016
#define SECTORS_A_BLANK (150 / 59.826)
#define ROOM 4                                  /* so many pictures wait at most */
#define PARTS 24

extern void blank(void);
typedef struct { s32 state; u32 order; s32 got; Header head; u8 data[PARTS * DATA]; } Picture;        /* 0 free, 1 on its way, 2 whole, 3 with the game */
static Picture pictures[ROOM];
static u32 orders, from_picture, next_sector;
static s32 turning;
static double behind;
static XaDecoder voice;

void film_stop(void) {
    if (turning) {
        audio_film_stop();
    }
    turning = 0;
}

void film_start(u32 sector) {
    next_sector = sector;
    behind = 0;
    turning = 1;
    xa_reset(&voice);
}

static void picture_part(u8 *from) {
    Header *h = (Header *)from;
    Picture *p = 0;
    s32 i;
    if (h->id != 0x160 || h->parts > PARTS || h->part >= h->parts || h->number < from_picture) {
        return;
    }
    for (i = 0; i < ROOM; i++) {
        if (pictures[i].state == 1 && pictures[i].head.number == h->number) {
            p = &pictures[i];
        } else if (pictures[i].state == 1) {
            pictures[i].state = 0;              /* the next one begins: this one never got whole */
        }
    }
    for (i = 0; i < ROOM && !p; i++) {
        if (!pictures[i].state) {
            p = &pictures[i];
            p->state = 1;
            p->got = 0;
            p->order = orders++;
        }
    }
    if (p) {
        p->head = *h;
        memcpy(p->data + h->part * DATA, from + sizeof(Header), DATA);
        if (++p->got == h->parts) {
            p->state = 2;
        }
    }
}

/* once for every picture of the TV */
void film_blank(void) {
    static u8 sector[2336];
    static s16 sound[18 * 224 * 2];
    s32 rate, channels, count;
    if (!turning) {
        return;
    }
    for (behind += SECTORS_A_BLANK; behind >= 1; behind--) {
        disc_read_raw(next_sector++, sector);   /* 8 bytes say what it is: file, channel, kind, coding, and again */
        if (sector[2] & 4) {
            count = xa_decode_sector(&voice, sector + 8, sector[3], sound, &rate, &channels);
            audio_film(sound, count, rate, channels);
        } else {
            picture_part(sector + 8);
        }
    }
}

static void clear_ring(void) {
    s32 i;
    for (i = 0; i < ROOM; i++) {
        pictures[i].state = 0;
    }
}

void StSetRing(u32 *ring, u32 size) { clear_ring(); }           /* ours is somewhere else */
void StUnSetRing(void) { clear_ring(); }
void StCdInterrupt(void) {}
void StSetStream(u32 mode, u32 first, u32 last, void (*each)(void), void (*end)(void)) { from_picture = first; }

/* 0 = there is one. While there is none, the disc goes on. */
u32 StGetNext(u32 **data, u32 **header) {
    Picture *p = 0;
    s32 i;
    for (i = 0; i < ROOM; i++) {
        if (pictures[i].state == 2 && (!p || pictures[i].order < p->order)) {
            p = &pictures[i];
        }
    }
    if (!p) {
        if (turning) {
            blank();
        }
        return 1;
    }
    p->state = 3;
    *data = (u32 *)p->data;
    *header = (u32 *)&p->head;
    return 0;
}

u32 StFreeRing(u32 *data) {
    s32 i;
    for (i = 0; i < ROOM; i++) {
        if (data == (u32 *)pictures[i].data) {
            pictures[i].state = 0;
            return 0;
        }
    }
    return 1;
}

/* ---- the picture processor ---- */

static MdecState mdec;
static void (*g_strip_done)(void);
static s32 g_in_strip, g_strip_more;

void DecDCTReset(s32 mode) {
    mdec_init(&mdec);
    mdec_load_default_tables(&mdec);
    g_strip_more = 0;
}

s32 DecDCTvlc(u32 *from, u32 *to) { return mdec_vlc(from, to, 320 / 2 * 256) == MDEC_VLC_OK ? 0 : -1; }
s32 DecDCToutCallback(void (*function)(void)) { g_strip_done = function; return 0; }

/* mode 1 = three bytes a dot, 2 = the dots' highest bit */
void DecDCTin(u32 *from, s32 mode) {
    from[0] = (from[0] & ~0x1a000000) | (mode & 1 ? MDEC_DEPTH_24BIT : MDEC_DEPTH_15BIT) << 27 | (mode & 2 ? 0x02000000 : 0);
    mdec_begin(&mdec, from);
}

/* The strip is there at once. The function that is told so asks for the next one from inside: that one's turn comes when it is back. */
void DecDCTout(u32 *to, s32 size) {
    s32 got = mdec_read(&mdec, to, size);
    while (got < size) {
        to[got++] = 0;
    }
    g_strip_more = 1;
    if (g_in_strip) {
        return;
    }
    g_in_strip = 1;
    while (g_strip_more && g_strip_done) {
        g_strip_more = 0;
        g_strip_done();
    }
    g_in_strip = 0;
}
