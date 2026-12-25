#include <windows.h>
#include "host.h"

/* The console's 2 MB of memory. They are there four times in a row, as on the console: the game now and then counts to a place before or behind its
 * tables, and hits the copy without noticing. And the 1 KB that is fast on the console. */
int memory_start(void) {
    HANDLE memory = CreateFileMappingA(INVALID_HANDLE_VALUE, 0, PAGE_EXECUTE_READWRITE, 0, RAM_SIZE, 0);
    unsigned i;
    for (i = 0; memory && i < 4; i++) {
        void *at = (void *)(RAM_START + i * RAM_SIZE);
        if (MapViewOfFileEx(memory, FILE_MAP_ALL_ACCESS | FILE_MAP_EXECUTE, 0, 0, RAM_SIZE, at) != at && i == 0) {
            return 0;
        }
    }
    if (VirtualAlloc((void *)MORE_START, MORE_SIZE, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE) != (void *)MORE_START) {
        return 0;
    }
    return memory && VirtualAlloc((void *)0x1f800000, 0x10000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE) == (void *)0x1f800000;
}
