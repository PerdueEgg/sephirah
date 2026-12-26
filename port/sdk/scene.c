#include "types.h"
#include "globals.h"
#include "saves.h"
#include "../host/settings.h"
/* A scene that could be missed for good: number 100 of the scene list, the Collector's line about not being used to pain (text 0xdc06). The game wants, all at once:
 *   - three tries or more behind the player,
 *   - that he has never been hit in this saved game (8 in g_collector_answers, which nothing takes away again), and
 *   - fewer than 20 kinds in the item list.
 * The item list is kept with the scores and not with the saved game, and it never shrinks: a new game does not bring the line back, only erasing everything does. Whether one talks with
 * him does not matter.
 *
 * With the setting the item list does not count, and he gets over a blow: three whole tries without one, and he may say it. So the line keeps its meaning. When he was hit last is kept in
 * a place of his own record that the game does not use; it is part of the saved game. */

extern u32 g_collector_answers;
#define HIT 8
#define HIT_IN (*(u16 *)0x800bfe3c)             /* the try in which he was hit, counted from 1; 0 = not known */
#define TRY (g_progress.tries + 1)
#define PEACE 3
#define MOST_TRIES 999                          /* the game counts no further */

/* The player comes to the town. */
void collector_comes(void) {
    if (!settings.missable || !(g_collector_answers & HIT)) {
        return;
    }
    if (!HIT_IN || HIT_IN > TRY) {              /* hit before the port kept this */
        HIT_IN = TRY;
    }
    if (TRY - HIT_IN > PEACE || g_progress.tries >= MOST_TRIES) {
        g_collector_answers &= ~HIT;
        HIT_IN = 0;
    }
}

void (*before_collector_note_hit)(Actor *self);
void restored_collector_note_hit(Actor *self) {
    before_collector_note_hit(self);
    if (self->flags & 0x100 && self->flags & 0x800) {
        HIT_IN = TRY;
    }
}

/* What a conversation asks is answered the other way round: 1 = the list is too long for this line. */
s32 (*before_ground_knows_20_items)(void);
s32 restored_ground_knows_20_items(void) { return settings.missable ? 0 : before_ground_knows_20_items(); }
