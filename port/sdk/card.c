#include "types.h"
/* Sony's library for the memory card (libmcrd). For now there is no card. */

static s32 g_command;

void MemCardInit(s32 shared) {}
void MemCardStart(void) {}
void MemCardStop(void) {}
s32 MemCardExist(s32 slot) { g_command = 1; return 1; }
s32 MemCardAccept(s32 slot) { g_command = 2; return 1; }
s32 MemCardFormat(s32 slot) { return 1; }

/* over, and there is none */
s32 MemCardSync(s32 mode, s32 *command, s32 *result) {
    if (command) {
        *command = g_command;
    }
    if (result) {
        *result = 1;
    }
    return 1;
}
