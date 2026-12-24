#ifndef GTE_H
#define GTE_H
/* Stands in for the decompilation's include/sdk/gte.h, whose instructions only CodeWarrior knows: the same names on the geometry processor written
 * in C (port/gte, from Zeptar). */
#include "../../gte/inline_c.h"

#undef gte_stsz3c
#undef gte_dpcl
#define gte_stsz3c(r) (stgte_swc2(17, (void *)(r)), stgte_swc2(18, (char *)(r) + 4), stgte_swc2(19, (char *)(r) + 8))
#define gte_dpcl() stgte_command(STGTE_DCPL)
#define gte_strgb3_g4(p) (stgte_swc2(20, (char *)(p) + 4), stgte_swc2(21, (char *)(p) + 12), stgte_swc2(22, (char *)(p) + 20))
#define gte_strgb3_gt4(p) (stgte_swc2(20, (char *)(p) + 4), stgte_swc2(21, (char *)(p) + 16), stgte_swc2(22, (char *)(p) + 28))
#define gte_stmac2(r) stgte_swc2(26, (void *)(r))
/* c = a * b, without the places */
#define gte_MulMatrix0(a, b, c)                                                       \
    { gte_SetRotMatrix(a);                                                            \
      gte_ldclmv(b); gte_rtir(); gte_stclmv(c);                                       \
      gte_ldclmv((char *)(b) + 2); gte_rtir(); gte_stclmv((char *)(c) + 2);           \
      gte_ldclmv((char *)(b) + 4); gte_rtir(); gte_stclmv((char *)(c) + 4); }
#endif
