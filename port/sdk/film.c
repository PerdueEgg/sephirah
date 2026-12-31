#include "types.h"
#include "sdk/psx.h"
#include "../host/host.h"
#include "../mdec/mdec.h"
#include "../host/settings.h"
#include "../host/film_look.h"
#include "../text/text.h"
#include "../text/saturn.h"
/* Films: Sony's libraries for reading pictures from the running disc (the St functions of libcd) and for the picture processor (libpress), on
 * Zeptar's decoder (port/mdec). The game's film player follows Sony's example program: it takes a packed picture from a ring of sectors, unpacks it, and is
 * called back for every strip that is done.
 *
 * Sectors with a part of a picture come from cd.c. */

typedef struct { u16 id, type, part, parts; u32 number; s32 bytes; u16 width, height; u32 rest[3]; } Header;     /* the first 32 bytes of a sector */
#define DATA 2016
#define ROOM 4                                  /* so many pictures wait at most */
#define PARTS 24

extern void blank(void);
extern s32 disc_turning(void);
typedef struct { s32 state; u32 order; s32 got; Header head; u8 data[PARTS * DATA]; } Picture;        /* 0 free, 1 on its way, 2 whole, 3 with the game */
static Picture pictures[ROOM];
static u32 orders, from_picture;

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

/* A sector that has come from the disc, without its first 16 bytes; 8 bytes say what it is: file, channel, kind, coding, and again. */
void film_sector(u8 *sector) {
    if (!(sector[2] & 4)) {
        picture_part(sector + 8);
    }
}

static void clear_ring(void) {
    s32 i;
    for (i = 0; i < ROOM; i++) {
        pictures[i].state = 0;
    }
}

void StSetRing(u32 *ring, u32 size) { clear_ring(); }           /* ours is somewhere else */
static s32 g_runs;
s32 film_runs(void) { return g_runs; }
void StUnSetRing(void) { clear_ring(); g_runs = 0; }
void StCdInterrupt(void) {}

extern s16 g_film_keys;                         /* what ends a film: 1 = the cancel button, 2 = Start. The game allows Start only from the second time on */
void StSetStream(u32 mode, u32 first, u32 last, void (*each)(void), void (*end)(void)) {
    from_picture = first;
    g_runs = 1;
    if (settings.skip_films) {
        g_film_keys |= 2;
    }
}

/* 0 = there is one. While there is none, the disc goes on. */
u32 StGetNext(u32 **data, u32 **header) {
    Picture *p = 0;
    s32 i;
    for (i = 0; i < ROOM; i++) {
        if (pictures[i].state == 2 && (!p || pictures[i].order < p->order)) {
            p = &pictures[i];
        }
    }
    voice_heard();
    if (!p) {
        if (disc_turning()) {
            blank();
        }
        return 1;
    }
    p->state = 3;
    film_voices_at((p->head.number - 1) / 15.0);
    film_words_at((p->head.number - 1) / 15.0);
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

/* ---- the Saturn's films ---- */

typedef struct { char *name; s32 full_color, first; u32 last; s32 x, y, w, h; } FilmInfo;
extern s32 n_movie_film_play(FilmInfo *info);
extern void pad_update(void), screen_read_pad(void);
extern u16 g_pad_pressed;
s32 film_play_either(FilmInfo *info) {
    RECT all = {0, 0, 1024, 512};
    char name[16];
    const char *from = info->name + strlen(info->name);
    s32 i, goes = 1, subtitles, from_fans, ours;
    if (options.film) {
        static char other[32];
        static FilmInfo changed;
        sprintf(other, "\\MOVIE\\%.*s.STR;1", (int)strcspn(options.film, ","), options.film);
        changed = *info;
        changed.name = other;
        changed.last = strtoul(options.film + strcspn(options.film, ",") + 1, 0, 10);
        options.film = 0;
        info = &changed;
        from = info->name + strlen(info->name);
    }
    while (from > info->name && from[-1] != '\\') {
        from--;
    }
    for (i = 0; i < 15 && from[i] && from[i] != '.'; i++) {
        name[i] = from[i];
    }
    name[i] = 0;
    /* The Saturn's: with the fans' subtitles, or with ours over the Japanese ones (also the official text), or as they are. With subtitles rather than without. */
    subtitles = (settings.english || disc_is_patched()) && settings.film_words;
    from_fans = subtitles && saturn_fan_there() && (settings.dialogue != 2 || saturn_patched());
    ours = subtitles && !from_fans && film_words_has(name, 1);
    if (!settings.saturn_films || options.region >= 0 || !saturn_there() || !saturn_film_open(name, from_fans)) {
        s32 whole;
        if (settings.film_sound && saturn_there()) {
            saturn_film_sound(name);
        }
        film_voices_begin(name, 0);
        film_words_begin(name, 0);
        film_look_begin(name, 0);
        whole = n_movie_film_play(info);
        film_words_end();
        film_voices_end();
        if (saturn_film_sounds()) {
            saturn_film_close();
            audio_cd_stop();
        }
        return whole;
    }
    ClearImage(&all, 0, 0, 0);
    DrawSync(0);
    film_voices_begin(name, 1);
    film_look_begin(name, 1);
    if (ours) {
        film_words_begin(name, 1);
        saturn_film_behind();
    }
    g_runs = 1;
    if (settings.skip_films) {
        g_film_keys |= 2;
    }
    while (goes) {
        pad_update();
        goes = saturn_film_go(1 / 59.826);
        VSync(0);
        screen_read_pad();
        SetDispMask(1);
        if (((g_film_keys & 1) && (g_pad_pressed & 0x40)) || ((g_film_keys & 2) && (g_pad_pressed & 0x800))) {
            break;
        }
    }
    film_voices_end();
    film_words_end();
    saturn_film_close();
    SetDispMask(0);
    g_runs = 0;
    audio_cd_stop();
    return !goes;
}
