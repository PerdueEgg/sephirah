#include "types.h"
/* The four functions that the game has in the console's machine language (src/main/game.c, src/main/math3d.c). */

s32 fixed_mul(s32 a, s32 b) {
    return (s32)((long long)a * b >> 12);
}

/* 32-bit division that keeps 12 fraction bits, four at a time. Dividing by 0 gives what the console's processor gives. */
u32 fixed_div_unsigned(u32 a, u32 b) {
    u32 r = 0;
    s32 i;
    for (i = 0; i < 4; i++) {
        u32 q = b ? a / b : 0xffffffff;
        u32 rest = b ? a % b : a;
        r = (r << 4) + q;
        a = rest << 4;
    }
    return r;
}

/* The game moves its stack to the fast memory for the 3D library, and back. That memory is too small for a PC's code, so ours stays where it is. */
void stack_switch(u32 top) {
}

void stack_restore(void) {
}
