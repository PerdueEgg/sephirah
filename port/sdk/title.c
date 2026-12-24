#include "types.h"
/* Stands in for MOVIE.BIN (films, title, options), which is not in the port yet: goes on to the program chosen on the command line, the depth screen
 * without a choice. What the title would have set is set here. */
extern u16 g_next_program;
extern int port_program(void);

void movie_program(void) {
    *(s32 *)0x8010b808 = 5038;                  /* the light, as after the title */
    *(s32 *)0x8010c9e8 = 5038;
    g_next_program = port_program();
}
