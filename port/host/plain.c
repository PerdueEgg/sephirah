/* What the game's side of the 64-bit program needs from the C library (the rest is in port/sdk/plain.c). */
#include <math.h>
#include "host.h"
#ifdef WIDE_POINTERS
EITHER_SIDE float host_cosf(float a) { return cosf(a); }
EITHER_SIDE float host_sinf(float a) { return sinf(a); }
EITHER_SIDE float host_tanf(float a) { return tanf(a); }
EITHER_SIDE float host_atan2f(float a, float b) { return atan2f(a, b); }
EITHER_SIDE float host_floorf(float a) { return floorf(a); }
EITHER_SIDE float host_sqrtf(float a) { return sqrtf(a); }
EITHER_SIDE float host_fabsf(float a) { return fabsf(a); }
EITHER_SIDE double host_pow(double a, double b) { return pow(a, b); }
EITHER_SIDE void host_log_line(const char *line) { host_log("%s", line); }
#endif
