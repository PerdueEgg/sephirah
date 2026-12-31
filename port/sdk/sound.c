#include "types.h"
#include "sdk/psx.h"
#include "../spu/spu.h"
#include "sound_tables.h"
/* Sony's sound libraries: libsnd (a bank of instruments, "VAB", and short pieces of notes for it, "SEP") and libspu (the sound chip's voices one by
 * one). They work the chip's registers as the originals do, at the same moments: port/spu is the chip. The part for single notes follows Zeptar's.
 *
 * The game's pieces need notes, volume, pan, pitch bend, tempo, and repeats inside a piece; what the library can do beyond that is left out.
 * Notes are only remembered when they are played; the registers are written at the beginning of the next tick (voices_flush), 240 times a second. */

#define VOICES SPU_VOICES                       /* 24 as on the console, and 8 more */
#define BANKS 16
#define SEPS 32
#define TICKS 240

extern void host_log(const char *format, ...);
extern void limits_note(int kind);

/* ---- the chip's memory: blocks from 0x1010 on ---- */

static struct { u32 at, size, used; } blocks[33];
static s32 block_count;

void SpuInitMalloc(s32 count, void *table) {
    block_count = 1;
    blocks[0].at = 0x1010;
    blocks[0].size = SPU_RAM_SIZE - 0x1010;
    blocks[0].used = 0;
}

s32 SpuMalloc(s32 size) {
    s32 i, k;
    size = (size + 7) & ~7;
    for (i = 0; i < block_count; i++) {
        if (!blocks[i].used && blocks[i].size >= (u32)size) {
            if (blocks[i].size > (u32)size && block_count < 33) {
                for (k = block_count++; k > i + 1; k--) {
                    blocks[k] = blocks[k - 1];
                }
                blocks[i + 1].at = blocks[i].at + size;
                blocks[i + 1].size = blocks[i].size - size;
                blocks[i + 1].used = 0;
                blocks[i].size = size;
            }
            blocks[i].used = 1;
            return blocks[i].at;
        }
    }
    return -1;
}

void SpuFree(u32 at) {
    s32 i, k;
    for (i = 0; i < block_count; i++) {
        if (blocks[i].used && blocks[i].at == at) {
            blocks[i].used = 0;
        }
    }
    for (i = 0; i + 1 < block_count;) {         /* free neighbors become one */
        if (blocks[i].used || blocks[i + 1].used) {
            i++;
            continue;
        }
        blocks[i].size += blocks[i + 1].size;
        block_count--;
        for (k = i + 1; k < block_count; k++) {
            blocks[k] = blocks[k + 1];
        }
    }
}

/* ---- the chip's voices ---- */

#define R(voice, n) (SPU_VOICE(voice) + (n))
static u32 keys_on;                             /* which voices were told to sound last */

static void two(u32 at, u32 mask) {             /* a mask of 24 voices in two registers */
    spu_write(at, mask);
    spu_write(at + 2, mask >> 16);
}

static void control(u16 bit, s32 on) { spu_write(SPU_CNT, on ? spu_read(SPU_CNT) | bit : spu_read(SPU_CNT) & ~bit); }

void SpuSetKey(s32 on, u32 voices) {
    two(on ? SPU_KON : SPU_KOFF, voices);
    keys_on = on ? keys_on | voices : keys_on & ~voices;
}

/* 0 = off, 1 = on, 2 = off but still to be heard, 3 = on, but it has run out */
s32 SpuGetKeyStatus(u32 voices) {
    s32 v;
    for (v = 0; v < VOICES; v++) {
        if (voices & (1u << v)) {
            s32 heard = spu_read(R(v, SPU_V_ENVX)) != 0;
            return keys_on >> v & 1 ? (heard ? 1 : 3) : heard ? 2 : 0;
        }
    }
    return -1;
}

void SpuSetVoiceVolume(s32 voice, s16 left, s16 right) {
    spu_write(R(voice, SPU_V_VOLL), left & 0x7fff);
    spu_write(R(voice, SPU_V_VOLR), right & 0x7fff);
}

/* attr->mask: what of it counts (0 = everything) */
void SpuSetVoiceAttr(SpuVoiceAttr *attr) {
    u32 m = attr->mask ? attr->mask : 0xffffffff;
    s32 v;
    for (v = 0; v < VOICES; v++) {
        u16 one = spu_read(R(v, SPU_V_ADSR1)), other = spu_read(R(v, SPU_V_ADSR2));
        if (!(attr->voice & (1 << v))) {
            continue;
        }
        if (m & 0x10) {
            spu_write(R(v, SPU_V_PITCH), attr->pitch);
        }
        if (m & 1) {
            spu_write(R(v, SPU_V_VOLL), attr->volume.left & 0x7fff);
        }
        if (m & 2) {
            spu_write(R(v, SPU_V_VOLR), attr->volume.right & 0x7fff);
        }
        if (m & 0x80) {
            spu_write(R(v, SPU_V_START), (attr->addr + 7) >> 3);
        }
        /* how it swells and dies away */
        if (m & 0x900) {
            one = (one & 0x00ff) | (attr->ar > 0x7f ? 0x7f : attr->ar) << 8 | (attr->a_mode == 5 ? 0x8000 : 0);
        }
        if (m & 0x1000) {
            one = (one & 0xff0f) | (attr->dr > 15 ? 15 : attr->dr) << 4;
        }
        if (m & 0x8000) {
            one = (one & 0xfff0) | (attr->sl > 15 ? 15 : attr->sl);
        }
        if (m & 0x2200) {
            other = (other & 0x003f) | (attr->sr > 0x7f ? 0x7f : attr->sr) << 6 | (attr->s_mode == 1 ? 0 : attr->s_mode == 5 ? 0x8000 : attr->s_mode == 7 ? 0xc000 : 0x4000);
        }
        if (m & 0x4400) {
            other = (other & 0xffc0) | (attr->rr > 31 ? 31 : attr->rr) | (attr->r_mode == 7 ? 0x20 : 0);
        }
        if (m & 0xff00) {
            spu_write(R(v, SPU_V_ADSR1), one);
            spu_write(R(v, SPU_V_ADSR2), other);
        }
    }
}

void SpuSetKeyOnWithAttr(SpuVoiceAttr *attr) {
    SpuSetVoiceAttr(attr);
    SpuSetKey(1, attr->voice);
}

void SpuSetNoiseVoice(s32 on, s32 voices) {
    u32 now = spu_read(SPU_NON) | spu_read(SPU_NON + 2) << 16;
    two(SPU_NON, on ? now | voices : now & ~voices);
}

static u32 transfer_at;
void SpuSetTransferMode(s32 mode) {}
u32 SpuSetTransferStartAddr(u32 at) { return transfer_at = (at + 7) & ~7; }
s32 SpuIsTransferCompleted(s32 mode) { return 1; }

u32 SpuWrite(void *from, u32 size) {
    if (size > SPU_RAM_SIZE - 0x1010) {
        size = SPU_RAM_SIZE - 0x1010;
    }
    spu_dma_write(transfer_at, from, size);
    return size;
}

/* ---- the echo ---- */

void SpuReserveReverbWorkArea(s32 on) {}
void SpuSetReverb(s32 on) { control(0x80, on); }
void SsUtReverbOn(void) { control(0x80, 1); }

/* The game uses kind 1, a room (the values are in psx-spx, "SPU Reverb Examples"). */
void SsUtSetReverbType(s32 type) {
    static const u16 room[32] = {0x007d, 0x005b, 0x6d80, 0x54b8, 0xbed0, 0, 0, 0xba80, 0x5800, 0x5300, 0x04d6, 0x0333, 0x03f0, 0x0227, 0x0374, 0x01ef,
                                 0x0334, 0x01b5, 0, 0, 0, 0, 0, 0, 0, 0, 0x01b4, 0x0136, 0x00b8, 0x005c, 0x8000, 0x8000};
    s32 on = spu_read(SPU_CNT) & 0x80, i;
    if (type != 1) {
        host_log("an echo of kind %d is not there", type);
        return;
    }
    control(0x80, 0);
    two(SPU_RVOLL, 0);
    for (i = 0; i < 32; i++) {
        spu_write(SPU_REVERB + i * 2, room[i]);
    }
    spu_write(SPU_MBASE, 0xfb28);
    control(0x80, on);
}

void SsUtSetReverbDepth(s16 left, s16 right) {
    spu_write(SPU_RVOLL, left * 0x7fff / 127);
    spu_write(SPU_RVOLR, right * 0x7fff / 127);
}

/* ---- volumes of everything, and of the CD ---- */

static s32 mono;
void SsSetMono(void) { mono = 1; }
void SsSetStereo(void) { mono = 0; }

void SsSetMVol(s16 left, s16 right) {
    spu_write(SPU_MVOLL, left * 129 & 0x7fff);
    spu_write(SPU_MVOLR, right * 129 & 0x7fff);
}

void SsSetSerialAttr(s8 n, s8 attr, s8 mode) {
    if (n == 0) {
        control(attr == 0 ? 1 : 4, mode);
    }
}

void SsSetSerialVol(s16 n, s16 left, s16 right) {
    if (n == 0) {
        spu_write(SPU_CDVOLL, (left > 127 ? 127 : left) * 258);
        spu_write(SPU_CDVOLR, (right > 127 ? 127 : right) * 258);
    }
}

/* ---- the bank of instruments ----
 * A header with 128 programs of 16 bytes, for each used program 16 tones of 32 bytes (each is one sample over a range of notes), and the samples' sizes. */

typedef struct { u8 *head, *programs, *tones; u32 at, size; s32 state; } Bank;       /* 1 = ready, 2 = without its samples */
static Bank banks[BANKS];

static u16 half(u8 *p) { return p[0] | p[1] << 8; }

s16 SsVabOpenHead(void *addr, s16 id) {
    u8 *head = addr, *sizes;
    u32 total = 0, size[256];
    s32 i, used, at;
    Bank *b;
    if (id == -1) {
        for (id = 0; id < BANKS && banks[id].state; id++) {
        }
    }
    if (id < 0 || id >= BANKS || banks[id].state || head[1] != 'B' || head[2] != 'A' || head[3] != 'V') {
        return -1;
    }
    b = &banks[id];
    b->head = head;
    b->programs = head + 32;
    b->tones = b->programs + 128 * 16;
    /* the library writes into the programs which block of tones they have, and where their samples lie */
    for (i = used = 0; i < 128; i++) {
        b->programs[i * 16 + 8] = used;
        b->programs[i * 16 + 9] = 0;
        used += b->programs[i * 16] != 0;
    }
    sizes = b->tones + half(head + 18) * 512;
    for (i = 0; i <= head[22]; i++) {
        total += size[i] = half(sizes + i * 2) << 3;
    }
    at = SpuMalloc(total);
    if (at == -1) {
        return -1;
    }
    b->at = at;
    b->size = total;
    for (i = 0; i <= head[22]; i++) {
        u8 *p = b->programs + i / 2 * 16 + (i & 1 ? 14 : 12);
        at += size[i];
        p[0] = at >> 3;
        p[1] = at >> 11;
    }
    b->state = 2;
    return id;
}

s16 SsVabTransBody(void *addr, s16 id) {
    if (id < 0 || id >= BANKS || banks[id].state != 2) {
        return -1;
    }
    spu_dma_write(banks[id].at, addr, banks[id].size);
    banks[id].state = 1;
    return id;
}

s16 SsVabTransCompleted(s16 mode) { return 1; }

/* ---- the library's voices ---- */

typedef struct {
    s16 key;                                    /* 0 = free, 1 = sounds, 2 = noise */
    u16 age, heard;                             /* heard: the envelope at the last tick */
    s16 sequence, bank, program, block, tone, note, priority, velocity, channel, pan, sample;
    u16 left, right, pitch, start, adsr1, adsr2;
    u8 changed;                                 /* 1 = volume, 4 = pitch, 8 = start, 0x10 = envelope */
} Voice;
static Voice voices[VOICES];
static s32 voice_count;                         /* the first ones belong to the library, the others of the console's 24 to the game */
/* The library also has the 8 that the console lacks, for when its own are all taken. In town the wind keeps 11 of its 17, and the chime of the pause and the menus takes 12: its
 * second half cut off the first, which was still ringing, with a crackle at each note. */
#define OURS(v) ((v) < voice_count || (v) >= SPU_CHIP_VOICES)
#define NONE VOICES
static u32 pending_on, pending_off, echo, silent[16], silent_now;

static void voice_off(s32 v) {
    voices[v].key = 0;
    voices[v].sample = 0;
    pending_off |= 1 << v;
    pending_on &= ~pending_off;
}

static void voices_flush(void) {
    s32 v;
    u32 quiet = 0xffffffff;
    silent_now = (silent_now + 1) & 15;
    silent[silent_now] = 0;
    for (v = 0; v < VOICES; v++) if (OURS(v)) {
        voices[v].heard = spu_read(R(v, SPU_V_ENVX));
        if (!voices[v].heard) {
            silent[silent_now] |= 1 << v;
        }
    }
    for (v = 0; v < 15; v++) {                  /* silent for that long: it is free again */
        quiet &= silent[v];
    }
    for (v = 0; v < VOICES; v++) if (OURS(v)) {
        if (quiet & (1 << v)) {
            voices[v].key = 0;
        }
    }
    pending_on &= ~pending_off;
    for (v = 0; v < VOICES; v++) {
        Voice *p = &voices[v];
        if (p->changed & 1) {
            SpuSetVoiceVolume(v, p->left, p->right);
        }
        if (p->changed & 4) {
            spu_write(R(v, SPU_V_PITCH), p->pitch);
        }
        if (p->changed & 8) {
            spu_write(R(v, SPU_V_START), p->start);
        }
        if (p->changed & 0x10) {
            spu_write(R(v, SPU_V_ADSR1), p->adsr1);
            spu_write(R(v, SPU_V_ADSR2), p->adsr2);
        }
        p->changed = 0;
    }
    SpuSetKey(0, pending_off);
    SpuSetKey(1, pending_on);
    two(SPU_EON, echo);
    two(SPU_NON, 0);
    pending_on = pending_off = 0;
}

/* The first free voice; else, among those that are not more important, the softest and then the oldest. NONE = none. */
static s32 voice_find(s32 priority) {
    s32 v, best = -1, best_priority = priority;
    u32 best_heard = 0xffff, best_age = 0;
    for (v = 0; v < VOICES; v++) if (OURS(v)) {
        Voice *p = &voices[v];
        if (!p->key && !p->heard) {
            best = v;
            break;
        }
        if (p->priority < best_priority || (p->priority == best_priority && (p->heard < best_heard || (p->heard == best_heard && best_age < p->age)))) {
            best_priority = p->priority;
            best_heard = p->heard;
            best_age = p->age;
            best = v;
        } else if (p->priority == best_priority && best < 0) {
            best = 99;                          /* (as the library: there is one, but none is better) */
        }
    }
    if (best < 0) {
        return NONE;
    }
    if (best < VOICES) {
        for (v = 0; v < VOICES; v++) if (OURS(v)) {
            voices[v].age++;
        }
        voices[best].age = 0;
        voices[best].priority = priority;
    }
    return best;
}

/* For notes far below a tone's own the library reads what lies before its table of steps. The main program is where the console has it, so we can too. */
#ifndef BEFORE_STEPS
#define BEFORE_STEPS(n) (((u16 *)0x800652d4)[n])
#endif

/* note, in 128 parts more, for a tone */
static u16 note_pitch(s32 note, s32 fine, u8 *tone) {
    static u16 steps[192];                      /* an octave in 192 steps */
    s32 octave, n;
    u32 r;
    fine = (fine + tone[5]) / 8;
    if (!steps[0]) {
        s32 i;
        for (i = 0; i < 192; i++) {
            steps[i] = (u16)(4096 * __builtin_pow(2, i / 192.0) + 1e-9);
        }
    }
    note = (s16)(note + 60 - tone[4]);
    if (fine >= 16) {
        fine -= 16;
        note++;
    }
    octave = note / 12 - 5;
    n = note % 12 * 16 + fine;
    r = n < 0 ? BEFORE_STEPS(n) : steps[n];
    return octave > 0 ? r << octave : r >> -octave;
}

/* ---- the pieces ---- */

typedef struct {
    u8 *at, *start, *loop;
    s32 state;                                  /* 1 = plays, 2 = is to pause, 4 = is to stop, 0x200 = has ended */
    u8 playing, status, channel, bank;
    u8 loop_inside, loop_begins, loop_count;
    u8 times, played;                           /* 0 times = for ever */
    s16 beat, wait_ticks, step, first_step;     /* parts of a quarter; so many ticks a part (or 0 and less) or parts, in 10, a tick */
    s32 first_wait, wait;                       /* in 10ths of a part */
    u16 left, right;
    u8 pan[16], program[16];
    s16 volume[16];
} Sequence;

static Sequence sequences[SEPS][14];
static u32 seps_open;
static s32 per_sep = 14, seps = 5, running;
#define ID(sep, n) ((sep) | (n) << 8)

/* How long until the next event; numbers of 7 bits a byte. */
static s32 read_wait(Sequence *s) {
    u32 r = 0;
    u8 b;
    do {
        b = *s->at++;
        r = r << 7 | (b & 0x7f);
    } while (b & 0x80);
    return r * 10;
}

static void set_tempo(Sequence *s, u32 microseconds) {
    u32 a_minute = 60000000 / microseconds, parts;
    if (60000000 % microseconds > microseconds >> 1 && s->at == 0) {
        a_minute++;
    }
    parts = s->beat * a_minute * 10;
    if (parts < TICKS * 60) {
        s->wait_ticks = s->step = TICKS * 600 / (s->beat * a_minute);
    } else {
        s->wait_ticks = -1;
        s->step = parts / (TICKS * 60) + (parts % (TICKS * 60) > TICKS * 30);
    }
}

/* What reaches the speakers: the note's own volume, times the bank's, program's, tone's and piece's; then three pans; then squared, for the ear. */
static void voice_volume(Voice *p, Sequence *s, s32 volume, s32 pan) {
    Bank *b = &banks[p->bank];
    u8 *program = b->programs + p->program * 16, *tone = b->tones + (p->block * 16 + p->tone) * 32;
    s32 pans[3] = {tone[3], program[4], pan}, i;
    u32 all = (u32)(volume * (b->head[24] * 0x3fff)) / 16129, left, right;
    all = all * program[1] * tone[2] / 16129;
    left = all * s->left / 127;
    right = all * s->right / 127;
    for (i = 0; i < 3; i++) {
        if (pans[i] < 64) {
            right = right * pans[i] / 63;
        } else {
            left = left * (127 - pans[i]) / 63;
        }
    }
    if (mono) {
        left = right = left < right ? right : left;
    }
    p->left = left * left / 16383;
    p->right = right * right / 16383;
    p->changed |= 3;
}

static void note_off(s32 id, Sequence *s, s32 note) {
    s32 v;
    for (v = 0; v < VOICES; v++) if (OURS(v)) {
        Voice *p = &voices[v];
        if (p->note == note && p->program == s->program[s->channel] && p->sequence == id && p->bank == s->bank) {
            voice_off(v);
        }
    }
}

static s32 program_there(s32 bank, s32 program) { return bank < BANKS && banks[bank].state == 1 && program < 128; }

static void note_on(s32 id, Sequence *s, s32 note, s32 velocity) {
    s32 program = s->program[s->channel], n, v, i;
    Bank *b = &banks[s->bank];
    if (!program_there(s->bank, program) || b->programs[program * 16 + 8] >= half(b->head + 18)) {
        return;
    }
    for (n = 0; n < b->programs[program * 16]; n++) {
        s32 block = b->programs[program * 16 + 8];
        u8 *tone = b->tones + (block * 16 + n) * 32;
        Voice *p;
        if (note < tone[6] || note > tone[7]) {
            continue;
        }
        v = voice_find(tone[0]);
        if (v >= VOICES) {
            limits_note(8);
            continue;
        }
        if (voices[v].key && spu_read(R(v, SPU_V_ENVX))) {
            limits_note(7);
        }
        p = &voices[v];
        p->key = 1;
        p->sequence = id;
        p->bank = s->bank;
        p->program = program;
        p->block = block;
        p->tone = n;
        p->note = note;
        p->velocity = velocity;
        p->channel = s->channel;
        p->pan = s->pan[s->channel];
        p->sample = half(tone + 22);
        p->heard = 0x7fff;
        for (i = 0; i < 16; i++) {
            silent[i] &= ~(1 << v);
        }
        p->start = half(b->programs + (p->sample - 1) / 2 * 16 + (p->sample & 1 ? 12 : 14));
        p->adsr1 = half(tone + 16);
        p->adsr2 = half(tone + 18);
        p->pitch = note_pitch(note, 0, tone);
        voice_volume(p, s, velocity * s->volume[s->channel] / 127, p->pan);
        p->changed |= 0x1c;
        echo = tone[1] & 4 ? echo | 1 << v : echo & ~(1 << v);
        pending_on |= 1 << v;
        pending_off &= ~pending_on;
    }
}

/* A channel's volume or pan has changed: the notes that sound follow. (All notes of the program do, as in the library.) */
static void channel_volume(s32 id, Sequence *s, s32 volume, s32 pan) {
    s32 v;
    for (v = 0; v < VOICES; v++) if (OURS(v)) {
        Voice *p = &voices[v];
        if (p->sequence == id && p->program == s->program[s->channel] && p->bank == s->bank && program_there(p->bank, p->program)) {
            voice_volume(p, s, p->velocity * (volume ? volume : 1) / 127, pan ? pan : 1);
        }
    }
}

static void piece_volume(s32 id, Sequence *s, u16 left, u16 right) {
    s32 v;
    s->left = left > 127 ? 127 : left;
    s->right = right > 127 ? 127 : right;
    for (v = 0; v < VOICES; v++) if (OURS(v)) {
        Voice *p = &voices[v];
        if (p->sequence == id && p->bank == s->bank && program_there(p->bank, p->program)) {
            voice_volume(p, s, p->velocity * s->volume[p->channel] / 127, p->pan);
        }
    }
}

static void bend(s32 id, Sequence *s, s32 much) {
    s32 v;
    much -= 64;
    for (v = 0; v < VOICES; v++) if (OURS(v)) {
        Voice *p = &voices[v];
        if (p->sequence == id && p->bank == s->bank && p->program == s->program[s->channel]) {
            u8 *tone = banks[p->bank].tones + (p->block * 16 + p->tone) * 32;
            s32 note = p->note, fine = 0, by;
            if (much > 0) {
                by = much * tone[13];
                note += by / 63;
                fine = by % 63 * 2;
            } else if (much < 0) {
                by = much * tone[12];
                note += by / 64 - 1;
                fine = by % 64 * 2 + 127;
            }
            p->pitch = note_pitch(note, fine, tone);
            p->changed |= 4;
        }
    }
}

static void piece_off(s32 id) {
    s32 v;
    for (v = 0; v < VOICES; v++) if (OURS(v)) {
        if (voices[v].sequence == id) {
            voice_off(v);
        }
    }
}

static void piece_ends(s32 id, Sequence *s) {
    s->played++;
    if (!s->times || s->played < s->times) {
        s->loop_begins = 0;
        s->wait = 0;
        s->at = s->start;
        return;
    }
    s->state = (s->state & ~(1 | 8 | 2)) | 0x200 | 4;
    s->playing = 0;
    s->loop = s->start;
    piece_off(id);
    s->wait = s->step;
}

static void set_control(s32 id, Sequence *s, s32 which) {
    u8 value = *s->at++;
    switch (which) {
    case 0:
        s->bank = value;
        break;
    case 6:                                     /* after "a part to repeat begins": how often */
        if (s->loop_begins == 1 && !s->loop_inside) {
            s->loop_count = value;
            s->loop_begins = 0;
            s->loop_inside = 1;
        }
        break;
    case 7:
        channel_volume(id, s, value, s->pan[s->channel]);
        s->volume[s->channel] = value;
        break;
    case 10:
        channel_volume(id, s, s->volume[s->channel], value);
        s->pan[s->channel] = value;
        break;
    case 11:                                    /* changes the program in the bank itself */
        if (program_there(s->bank, s->program[s->channel])) {
            banks[s->bank].programs[s->program[s->channel] * 16 + 1] = value;
        }
        channel_volume(id, s, s->volume[s->channel], s->pan[s->channel]);
        break;
    case 99:                                    /* 20 = a part to repeat begins, 30 = it ends */
        if (value == 20) {
            s->loop_begins = 1;
            s->wait = read_wait(s);
            s->loop = s->at;
            return;
        }
        if (value == 30 && s->loop_count) {
            if (s->loop_count >= 0x7f) {        /* for ever */
                s->wait = 0;
                s->at = s->loop;
                return;
            }
            s->loop_count--;
            s->wait = read_wait(s);
            if (s->loop_count) {
                s->at = s->loop;
            } else {
                s->loop_inside = 0;
            }
            return;
        }
        if (value == 30) {
            s->loop_inside = 0;
        }
        break;
    }
    s->wait = read_wait(s);
}

/* One event. A byte below 0x80 where the kind of event is expected = the same kind as before. */
static void event(s32 id, Sequence *s) {
    u8 b = *s->at++, velocity;
    if (b & 0x80) {
        s->channel = b & 15;
        s->status = b & 0xf0;
        b = *s->at++;
    }
    switch (s->status) {
    case 0x90:
        velocity = *s->at++;
        s->wait = read_wait(s);
        if (velocity) {
            note_on(id, s, b, velocity);
        } else {
            note_off(id, s, b);
        }
        break;
    case 0xb0:
        set_control(id, s, b);
        break;
    case 0xc0:
        s->program[s->channel] = b;
        s->wait = read_wait(s);
        break;
    case 0xe0:
        bend(id, s, *s->at++);
        s->wait = read_wait(s);
        break;
    case 0xf0:
        if (b == 0x2f) {
            piece_ends(id, s);
        } else if (b == 0x51) {
            u8 *p = s->at;
            set_tempo(s, p[0] << 16 | p[1] << 8 | p[2]);
            s->at = p + 3;
            s->wait = read_wait(s);
        } else {
            s->wait = read_wait(s);
        }
        break;
    }
}

static void piece_plays(s32 id, Sequence *s) {
    s32 passed;
    if (s->wait - s->step > 0) {
        if (s->wait_ticks > 0) {
            s->wait_ticks--;
        } else if (s->wait_ticks == 0) {
            s->wait_ticks = s->step;
            s->wait--;
        } else {
            s->wait -= s->step;
        }
        return;
    }
    passed = s->wait;
    do {
        do {
            event(id, s);
        } while (s->wait == 0);
        passed += s->wait;
    } while (passed < s->step);
    s->wait = passed - s->step;
}

static void piece_stops(s32 id, Sequence *s) {
    s32 i;
    piece_off(id);
    s->state = 0;
    s->playing = s->loop_begins = s->loop_count = s->loop_inside = s->status = s->channel = s->played = 0;
    s->wait = s->first_wait;
    s->step = s->first_step;
    s->at = s->loop = s->start;
    for (i = 0; i < 16; i++) {
        s->program[i] = i;
        s->pan[i] = 64;
        s->volume[i] = 127;
    }
}

/* 240 times a second */
void sound_tick(void) {
    s32 i, k;
    if (!running) {
        return;
    }
    voices_flush();
    for (i = 0; i < seps; i++) {
        if (seps_open & (1 << i)) {
            for (k = 0; k < per_sep; k++) {
                Sequence *s = &sequences[i][k];
                if (s->state & 1) {
                    piece_plays(ID(i, k), s);
                }
                if (s->state & 4) {
                    piece_stops(ID(i, k), s);
                }
            }
        }
    }
}

s16 SsSepOpen(void *addr, s16 bank, s16 count) {
    u8 *p = addr;
    s32 id, n, i;
    u32 size, tempo;
    for (id = 0; id < seps && seps_open & (1 << id); id++) {
    }
    if (id == seps || count > per_sep) {
        limits_note(9);
        return -1;
    }
    seps_open |= 1 << id;
    p += 6;                                     /* "pQES" and a version */
    for (n = 0; n < count; n++) {
        Sequence *s = &sequences[id][n];
        u16 left = s->left, right = s->right;
        for (i = 0; i < sizeof *s; i++) {
            ((u8 *)s)[i] = 0;
        }
        s->left = left;
        s->right = right;
        s->times = 1;
        s->bank = bank;
        s->beat = p[2] << 8 | p[3];
        tempo = p[4] << 16 | p[5] << 8 | p[6];
        size = p[9] << 24 | p[10] << 16 | p[11] << 8 | p[12];
        set_tempo(s, tempo);
        s->first_step = s->step;
        s->at = p + 13;
        s->first_wait = s->wait = read_wait(s);
        s->start = s->loop = s->at;
        for (i = 0; i < 16; i++) {
            s->program[i] = i;
            s->pan[i] = 64;
            s->volume[i] = 127;
        }
        p += 13 + size;
    }
    return id;
}

void SsSepClose(s16 id) {
    s32 n;
    if (id < 0 || id >= seps) {
        return;
    }
    piece_volume(id, &sequences[id][0], 0, 0);
    piece_off(id);
    seps_open &= ~(1 << id);
    for (n = 0; n < per_sep; n++) {
        sequences[id][n].state = 0;
        sequences[id][n].left = sequences[id][n].right = 127;
    }
}

void SsSepPlay(s16 id, s16 which, s8 mode, s16 times) {
    Sequence *s;
    if (id < 0 || id >= seps || which < 0 || which >= per_sep) {
        return;
    }
    s = &sequences[id][which];
    s->at = s->loop = s->start;
    s->state &= ~(0x200 | 4);
    s->times = times;
    if (mode == 1) {
        s->state |= 1;
        s->playing = 1;
        s->played = 0;
        piece_volume(ID(id, which), s, s->left, s->right);
    }
}

void SsSepStop(s16 id, s16 which) {
    if (id >= 0 && id < seps && which >= 0 && which < per_sep) {
        piece_stops(ID(id, which), &sequences[id][which]);
        sequences[id][which].state = 4;         /* (the next tick does it once more) */
    }
}

void SsSepSetVol(s16 id, s16 which, s16 left, s16 right) {
    Sequence *s;
    if (id < 0 || id >= seps || which < 0 || which >= per_sep) {
        return;
    }
    s = &sequences[id][which];
    if (s->state != 1) {
        s->left = left;
        s->right = right;
    } else {
        piece_volume(ID(id, which), s, left, right);
    }
}

/* 1 = it is still playing */
s16 SsIsEos(s16 id, s16 which) { return id >= 0 && id < seps && which >= 0 && which < per_sep ? sequences[id][which].playing : 0; }

void SsSetTableSize(void *table, s16 ids, s16 count) {
    s32 i, k;
    seps = ids > SEPS ? SEPS : ids;
    per_sep = count > 14 ? 14 : count;
    seps_open = 0;
    for (i = 0; i < SEPS; i++) {
        for (k = 0; k < 14; k++) {
            sequences[i][k].state = 0;
            sequences[i][k].left = sequences[i][k].right = 127;
        }
    }
}

/* 2 = 240 times a second. (The library notes it just before its table of steps, where low notes read: see above.) */
void SsSetTickMode(s32 mode) {
    BEFORE_STEPS(-10) = mode;
    BEFORE_STEPS(-8) = 0;
}
void SsSetReservedVoice(s32 count) { voice_count = count; }
void SsStart(void) { running = 1; }

/* ---- the beginning ---- */

void SpuInit(void) {
    static const u8 nothing[16] = {0, 7};       /* a sound of nothing that goes on for ever */
    s32 v;
    spu_reset();
    spu_dma_write(0x1000, nothing, 16);
    for (v = 0; v < VOICES; v++) {
        spu_write(R(v, SPU_V_PITCH), 0x3fff);
        spu_write(R(v, SPU_V_START), 0x200);
    }
    two(SPU_KON, 0xffffffff);
    two(SPU_KOFF, 0xffffffff);
    spu_write(SPU_CNT, 0xc000);
    spu_write(SPU_MBASE, 0xfffe);
    keys_on = 0;
}

void SsInit(void) {
    s32 v;
    SpuInit();
    SpuInitMalloc(32, 0);
    voice_count = SPU_CHIP_VOICES;
    for (v = 0; v < BANKS; v++) {
        banks[v].state = 0;
    }
    for (v = 0; v < VOICES; v++) {
        Voice *p = &voices[v];
        p->key = p->heard = p->changed = p->bank = p->program = 0;
        p->age = SPU_CHIP_VOICES;
        p->sequence = -1;
        p->tone = p->sample = 255;
        spu_write(R(v, SPU_V_PITCH), 0x1000);
        spu_write(R(v, SPU_V_START), 0x200);
        spu_write(R(v, SPU_V_ADSR1), 0x80ff);
        spu_write(R(v, SPU_V_ADSR2), 0x4000);
    }
    spu_write(SPU_MVOLL, 0x3fff);
    spu_write(SPU_MVOLR, 0x3fff);
    echo = pending_on = pending_off = 0;
    running = mono = 0;
}

/* ---- one sound apart from the game ----
 * For the settings menu, which stands over the paused game (menu_sound in port/host/audio.c): one of the game's pieces (0xaann) is played by the same library and chip into "to", and then both are
 * as they were. Returns how many samples of two channels it has; 0 = the game has not loaded its sounds yet. */
extern void bzero(void *at, s32 size);
extern s16 g_vab;
extern u8 g_sequence_data[], g_piece_counts[], g_effect_volumes[];
extern s32 g_piece_offsets[];
extern Effect g_effects[];

s32 sound_apart(s32 sound, s16 *to, s32 room) {
    enum { TICK = SPU_RATE / TICKS, QUIET = 8 };
    static Voice kept_voices[VOICES];
    static Sequence kept_sequences[SEPS][14];
    static u32 kept_silent[16];
    u32 kept[6] = {keys_on, pending_on, pending_off, echo, silent_now, seps_open};
    Effect *e = &g_effects[sound & 0xff];
    s32 count = 0, quiet = 0, i;
    s16 id;
    if (!running || g_vab < 0) {
        return 0;
    }
    memcpy(kept_voices, voices, sizeof voices);
    memcpy(kept_sequences, sequences, sizeof sequences);
    memcpy(kept_silent, silent, sizeof silent);
    spu_aside(1);
    bzero(voices, sizeof voices);
    bzero(silent, sizeof silent);
    for (i = 0; i < VOICES; i++) {
        voices[i].sequence = -1;
        voices[i].tone = voices[i].sample = 255;
        voices[i].age = SPU_CHIP_VOICES;
    }
    keys_on = pending_on = pending_off = echo = silent_now = seps_open = 0;
    id = SsSepOpen(&g_sequence_data[g_piece_offsets[e->piece]], g_vab, g_piece_counts[e->piece]);
    if (id >= 0) {
        SsSepSetVol(id, e->which, g_effect_volumes[7] * 127 / 100, g_effect_volumes[7] * 127 / 100);
        SsSepPlay(id, e->which, 1, 1);
        while (count + TICK <= room && quiet < TICKS / 10) {        /* until nothing has been heard for a tenth of a second */
            s32 loudest = 0;
            sound_tick();
            spu_render(to + count * 2, TICK);
            for (i = count * 2; i < (count + TICK) * 2; i++) {
                loudest = abs(to[i]) > loudest ? abs(to[i]) : loudest;
            }
            quiet = loudest < QUIET && !SsIsEos(id, e->which) ? quiet + 1 : 0;
            count += TICK;
        }
    }
    spu_aside(0);
    memcpy(voices, kept_voices, sizeof voices);
    memcpy(sequences, kept_sequences, sizeof sequences);
    memcpy(silent, kept_silent, sizeof silent);
    keys_on = kept[0];
    pending_on = kept[1];
    pending_off = kept[2];
    echo = kept[3];
    silent_now = kept[4];
    seps_open = kept[5];
    return count;
}
