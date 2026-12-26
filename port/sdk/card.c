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

/* The game knows one saved game (SAVE) and one that is suspended (CONT). Both belong to a slot (port/sdk/slots.c); those of the first are on the card, those of the others files of
 * their own (port/host/slots.c). The system data (SYS) is always on the card, one for all. */
s32 card_slot;
static s32 same(char *a, const char *b) { while (*a && *a == *b) { a++, b++; } return *a == *b; }
static s32 kind(char *name) { return same(name, "BISLPM-86328BR-SAVE") ? 0 : same(name, "BISLPM-86328BR-CONT") ? 1 : -1; }
static u8 *apart(char *name) { return card_slot && kind(name) >= 0 ? slot_block(card_slot, kind(name)) : 0; }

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
    u8 *first = 0;
    if (!e) {
        return NO_CARD;
    }
    if (apart(name)) {
        u8 *file = apart(name);
        if (!*file) {
            return NO_FILE;
        }
        size = at + size > BLOCK ? BLOCK - at : size;
        if (write) {
            memcpy(file + at, memory, size);
            slot_stamp(file);
            return slot_store(card_slot) ? GOOD : NO_ANSWER;
        }
        memcpy(memory, file + at, size);
        return GOOD;
    }
    i = find(e, name);
    if (i < 0) {
        return NO_FILE;
    }
    if (write && kind(name) >= 0) {
        first = card_open() + (i + 1) * BLOCK;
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
    if (first) {
        slot_stamp(first);
    }
    return write && !card_store() ? NO_ANSWER : GOOD;
}

static void tell(const char *what, char *name) {
    if (options.frames) {                       /* for tests */
        host_log("%d: card: %s %s, slot %d", video_blanks(), what, name + 15, card_slot + 1);
    }
}

extern void slots_awakening_saved(void);
s32 MemCardReadFile(s32 slot, char *name, void *to, s32 from, s32 size) {
    tell("reads", name);
    return done(READ, transfer(slot, name, to, from, size, 0));
}

s32 MemCardWriteFile(s32 slot, char *name, void *from, s32 to, s32 size) {
    s32 result = transfer(slot, name, from, to, size, 1);
    tell("writes", name);
    if (result == GOOD && kind(name) == 0) {
        slots_awakening_saved();
    }
    return done(WRITE, result);
}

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
        if (e[i].state == 0x51 && fits(pattern, e[i].name) && !(card_slot && kind(e[i].name) >= 0)) {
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
    for (i = 0; card_slot && i < 2 && n < from + most; i++) {
        static char *const names[] = {"BISLPM-86328BR-SAVE", "BISLPM-86328BR-CONT"};
        if (*slot_block(card_slot, i) && fits(pattern, names[i])) {
            if (n >= from) {
                bzero(&to[n - from], sizeof *to);
                for (k = 0; names[i][k]; k++) {
                    to[n - from].name[k] = names[i][k];
                }
                to[n - from].size = BLOCK;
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
    if (apart(name)) {
        if (*apart(name)) {
            return FILE_THERE;
        }
        bzero(apart(name), BLOCK);
        apart(name)[0] = 'S';
        apart(name)[1] = 'C';
        return GOOD;                            /* it is on the disk when something is written into it */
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
    tell("deletes", name);
    if (!e) {
        return NO_CARD;
    }
    if (apart(name)) {
        if (!*apart(name)) {
            return NO_FILE;
        }
        bzero(apart(name), BLOCK);
        return slot_store(card_slot) ? GOOD : NO_ANSWER;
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

/* What a slot has: the file as it was written, or 0. which: 0 = awakening, 1 = suspended */
u8 *card_slot_file(s32 slot, s32 which) {
    static char *const names[] = {"BISLPM-86328BR-SAVE", "BISLPM-86328BR-CONT"};
    Entry *e;
    s32 i;
    if (slot) {
        u8 *file = slot_block(slot, which);
        return file && *file == 'S' ? file : 0;
    }
    e = entries(0);
    i = e ? find(e, names[which]) : -1;
    return i < 0 ? 0 : card_open() + (i + 1) * BLOCK;
}

s32 card_slot_empty(s32 slot) { return slot ? slot_block(slot, 0) && !*slot_block(slot, 0) && !*slot_block(slot, 1) : !card_slot_file(0, 0) && !card_slot_file(0, 1); }

void card_slot_delete(s32 slot) {
    s32 before = card_slot;
    card_slot = slot;
    MemCardDeleteFile(0, "BISLPM-86328BR-CONT");
    MemCardDeleteFile(0, "BISLPM-86328BR-SAVE");
    card_slot = before;
    g_command = 0;
}
