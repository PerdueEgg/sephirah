#include "gpu_internal.h"
/* The console's memory is where the console has it, so a link's 24 bits only lack the 0x80 in front. Behind it is the
 * port's own part (port/host/memory.c). */
void gpu_link_begin(const void *here) { (void)here; }
const uint32_t *gpu_link_resolve(uint32_t link, const void *from) {
    (void)from;
    if (link & 3 || link >= 0x200000 && link - 0x800000 >= 0x400000) {
        gpu_stats.bad_links++;
        return 0;
    }
    return (const uint32_t *)(size_t)(0x80000000u | link);
}
