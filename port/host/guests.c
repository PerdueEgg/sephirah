/* Floor files for guests: read from the disc into memory of our own, and every pointer to the file itself moved there. */
#include <stdio.h>
#include <string.h>
#include "host.h"

#define FLOOR_AT 0x8010e000u
#define FLOOR_END 0x80141800u

EITHER_SIDE unsigned guest_load(const char *file) {
    int i;
    char name[40];
    unsigned sector, size, *p, by;
    int folder, found = 0;
    for (folder = 0; folder < 3 && !found; folder++) {
        snprintf(name, sizeof name, "\\BIN0%d\\%s.BIN;1", folder, file);
        found = disc_find(name, &sector, &size);
    }
    for (i = 0; port_guests[i].file; i++) {
        if (strcmp(port_guests[i].file, file)) {
            continue;
        }
        if (!found || size > FLOOR_END - FLOOR_AT) {
            break;
        }
        p = (unsigned *)(size_t)port_guests[i].at;
        by = port_guests[i].at - FLOOR_AT;
        memset(p, 0, FLOOR_END - FLOOR_AT);
        disc_read(sector, (size + 2047) / 2048, p);
        memset((char *)p + size, 0, FLOOR_END - FLOOR_AT - size);
        for (size /= 4; size; size--, p++) {
            if (*p >= FLOOR_AT && *p < FLOOR_END) {
                *p += by;
            }
        }
        patch_guest(port_guests[i].functions);
        return port_guests[i].at;
    }
    host_log("%s cannot be a guest", file);
    return 0;
}
