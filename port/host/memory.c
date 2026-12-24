#include <windows.h>
#include "host.h"

int memory_start(void) {
    /* 2 MB of memory, and the 1 KB that is fast on the console */
    return VirtualAlloc((void *)RAM_START, RAM_SIZE, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE) == (void *)RAM_START &&
           VirtualAlloc((void *)0x1f800000, 0x10000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE) == (void *)0x1f800000;
}
