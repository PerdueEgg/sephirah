#include "types.h"
#include "../host/host.h"
/* Sony's library for the memory card (libmcrd), on a card that is a file (port/host/card.c). There is one card, in the first slot. Everything is done at
 * once; the game asks later whether it is, and gets what came of it. */

enum { GOOD, NO_CARD, NO_ANSWER, NEW_CARD, NOT_FORMATTED, NO_FILE, FILE_THERE, NO_ROOM };
enum { EXIST = 1, ACCEPT, READ, WRITE };
#define FRAME 128
#define BLOCK 0x2000
#define BLOCKS 15

typedef struct { u8 state, pad[3]; s32 size; u16 next; char name[21]; u8 rest[97]; } Entry;       /* one for each block; 0x51 = a file begins, 0xa0 = free */
typedef struct { char name[20]; s32 attr, size; void *next; s32 head; char system[4]; } DIRENTRY;

static s32 g_command, g_result;

static Entry *entries(s32 slot) {               /* of block 1 and on */
    u8 *card = slot & 0xf0 || slot & 15 ? 0 : card_open();
    return card ? (Entry *)(card + FRAME) : 0;
}

static s32 done(s32 command, s32 result) {
    g_command = command;
    g_result = result;
    return 1;
}

void MemCardInit(s32 shared) {}
void MemCardStart(void) {}
void MemCardStop(void) {}
s32 MemCardExist(s32 slot) { return done(EXIST, entries(slot) ? GOOD : NO_CARD); }
s32 MemCardAccept(s32 slot) { return done(ACCEPT, entries(slot) ? GOOD : NO_CARD); }

/* 1 = what was begun is over, -1 = nothing was begun */
s32 MemCardSync(s32 mode, s32 *command, s32 *result) {
    if (!g_command) {
        return -1;
    }
    if (command) {
        *command = g_command;
    }
    if (result) {
        *result = g_result;
    }
    g_command = 0;
    return 1;
}

static s32 find(Entry *e, char *name) {
    s32 i, k;
    for (i = 0; i < BLOCKS; i++) {
        if (e[i].state == 0x51) {
            for (k = 0; k < 20 && name[k] == e[i].name[k]; k++) {
                if (!name[k]) {
                    return i;
                }
            }
            if (k == 20) {
                return i;
            }
        }
    }
    return -1;
}

/* Reads or writes a part of a file, block after block. */
static s32 transfer(s32 slot, char *name, u8 *memory, s32 at, s32 size, s32 write) {
    Entry *e = entries(slot);
    s32 i, n;
    if (!e) {
        return NO_CARD;
    }
    i = find(e, name);
    if (i < 0) {
        return NO_FILE;
    }
    for (; size > 0 && i < BLOCKS; i = e[i].next) {
        if (at >= BLOCK) {
            at -= BLOCK;
            continue;
        }
        n = BLOCK - at < size ? BLOCK - at : size;
        if (write) {
            memcpy(card_open() + (i + 1) * BLOCK + at, memory, n);
        } else {
            memcpy(memory, card_open() + (i + 1) * BLOCK + at, n);
        }
        memory += n;
        size -= n;
        at = 0;
    }
    return write && !card_store() ? NO_ANSWER : GOOD;
}

s32 MemCardReadFile(s32 slot, char *name, void *to, s32 from, s32 size) { return done(READ, transfer(slot, name, to, from, size, 0)); }
s32 MemCardWriteFile(s32 slot, char *name, void *from, s32 to, s32 size) { return done(WRITE, transfer(slot, name, from, to, size, 1)); }

/* the ones below answer at once */
static s32 fits(char *pattern, char *name) {
    if (*pattern == '*') {
        return fits(pattern + 1, name) || (*name && fits(pattern, name + 1));
    }
    if (!*name) {
        return !*pattern;
    }
    return (*pattern == '?' || *pattern == *name) && fits(pattern + 1, name + 1);
}

s32 MemCardGetDirentry(s32 slot, char *pattern, DIRENTRY *to, s32 *count, s32 from, s32 most) {
    Entry *e = entries(slot);
    s32 i, k, n = 0;
    if (!e) {
        return NO_CARD;
    }
    for (i = 0; i < BLOCKS && n < from + most; i++) {
        if (e[i].state == 0x51 && fits(pattern, e[i].name)) {
            if (n >= from) {
                DIRENTRY *d = &to[n - from];
                for (k = 0; k < 20; k++) {
                    d->name[k] = e[i].name[k];
                }
                d->attr = 0;
                d->size = e[i].size;
                d->next = 0;
                d->head = (i + 1) * 64;
            }
            n++;
        }
    }
    if (count) {
        *count = n > from ? n - from : 0;
    }
    return GOOD;
}

s32 MemCardCreateFile(s32 slot, char *name, s32 blocks) {
    Entry *e = entries(slot);
    s32 i, k, n, last = -1;
    if (!e) {
        return NO_CARD;
    }
    if (find(e, name) >= 0) {
        return FILE_THERE;
    }
    for (i = n = 0; i < BLOCKS; i++) {
        n += (e[i].state & 0xf0) == 0xa0;
    }
    if (n < blocks) {
        return NO_ROOM;
    }
    for (i = n = 0; n < blocks; i++) {
        if ((e[i].state & 0xf0) == 0xa0) {
            bzero(&e[i], FRAME);
            e[i].state = n == 0 ? 0x51 : n == blocks - 1 ? 0x53 : 0x52;
            e[i].next = 0xffff;
            if (n == 0) {
                e[i].size = blocks * BLOCK;
                for (k = 0; k < 20 && name[k]; k++) {
                    e[i].name[k] = name[k];
                }
            } else {
                e[last].next = i;
                card_seal(last + 1);
            }
            card_seal(i + 1);
            last = i;
            n++;
        }
    }
    return card_store() ? GOOD : NO_ANSWER;
}

s32 MemCardDeleteFile(s32 slot, char *name) {
    Entry *e = entries(slot);
    s32 i;
    if (!e) {
        return NO_CARD;
    }
    i = find(e, name);
    if (i < 0) {
        return NO_FILE;
    }
    while (i < BLOCKS) {
        e[i].state = 0xa0 | (e[i].state & 15);  /* as the console does it: everything else stays */
        card_seal(i + 1);
        i = e[i].next;
    }
    return card_store() ? GOOD : NO_ANSWER;
}

s32 MemCardFormat(s32 slot) {
    if (!entries(slot)) {
        return NO_CARD;
    }
    card_empty();
    return card_store() ? GOOD : NO_ANSWER;
}
