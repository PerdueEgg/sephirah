/* More games than one: slot 0 is the memory card's own (baroque.mcd), the others are files in the folder "saves" beside the program, one for each: 16 KB, the game's two files (the
 * awakening data and the suspended game) one behind the other, each as it would lie on the card. Empty = it does not begin with "SC", as every file on a card does. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "host.h"
#define BLOCK 0x2000
static unsigned char *slots[SAVE_SLOTS];

static void name_of(char *path, int size, int slot) { snprintf(path, size, "%s" SLASH "saves" SLASH "slot%02d.sav", host_folder(), slot + 1); }

/* which: 0 = awakening, 1 = suspended. The place in memory, also if nothing is in it yet */
EITHER_SIDE unsigned char *slot_block(int slot, int which) {
    if (slot < 1 || slot >= SAVE_SLOTS) {
        return 0;
    }
    if (!slots[slot]) {
        char path[MAX_PATH + 40];
        FILE *f;
        slots[slot] = VirtualAlloc(0, 2 * BLOCK, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        if (!slots[slot]) {
            return 0;
        }
        name_of(path, sizeof path, slot);
        f = fopen(path, "rb");
        if (f) {
            if (fread(slots[slot], 1, 2 * BLOCK, f) != 2 * BLOCK) {
                host_log("%s is not complete", path);
            }
            fclose(f);
        } else if (GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES) {
            host_log("%s cannot be read", path);
            memcpy(slots[slot], "??", 2);       /* somebody else has it: not empty, so no new game takes its place */
        }
    }
    return slots[slot] + which * BLOCK;
}

/* Written beside the old one, which it then replaces; without anything in it the file goes. */
EITHER_SIDE int slot_store(int slot) {
    char path[MAX_PATH + 40], beside[MAX_PATH + 48];
    FILE *f;
    int good;
    unsigned char *both = slot_block(slot, 0);
    if (!both) {
        return 0;
    }
    name_of(path, sizeof path, slot);
    if (!both[0] && !both[BLOCK]) {
        return DeleteFileA(path) || GetLastError() == ERROR_FILE_NOT_FOUND || GetLastError() == ERROR_PATH_NOT_FOUND;
    }
    snprintf(beside, sizeof beside, "%s" SLASH "saves", host_folder());
    CreateDirectoryA(beside, 0);
    snprintf(beside, sizeof beside, "%s.new", path);
    f = fopen(beside, "wb");
    if (!f) {
        host_log("the save slot cannot be written: %s", beside);
        return 0;
    }
    good = fwrite(both, 1, 2 * BLOCK, f) == 2 * BLOCK;
    good = !fclose(f) && good;
    good = good && MoveFileExA(beside, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    if (!good) {
        host_log("the save slot was not written: %s", path);
    }
    return good;
}

/* When it was saved: in 12 bytes of a card file's first part that nothing else uses. */
EITHER_SIDE void slot_stamp(unsigned char *block) {
    SYSTEMTIME t;
    unsigned short words[4];
    GetLocalTime(&t);
    words[0] = t.wYear;
    words[1] = t.wMonth << 8 | t.wDay;
    words[2] = t.wHour << 8 | t.wMinute;
    words[3] = t.wSecond;
    memcpy(block + 0x50, "SEPH", 4);
    memcpy(block + 0x54, words, 8);
}
