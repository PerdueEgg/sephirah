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
/* what the high resolution needs goes along (port/render/exact.h) */
#include "../../render/exact.h"
#undef gte_rtps
#undef gte_nclip
#undef gte_rtpt
#undef gte_dpcl
#undef gte_stsxy
#undef gte_strgb
#undef gte_strgb3_g4
#undef gte_strgb3_gt4
#undef gte_stsxy3_f4
#undef gte_stsxy3_g4
#undef gte_stsxy3_gt4
#define exact_three(reg, p, a, b, c) (exact_store(reg, (char *)(p) + (a)), exact_store((reg) + 1, (char *)(p) + (b)), exact_store((reg) + 2, (char *)(p) + (c)))
#define gte_rtps() exact_project(0)
#define gte_rtpt() exact_project(1)
#define gte_dpcl() exact_light()
#define gte_nclip() exact_nclip()
#define gte_stsxy(r) exact_store(14, (void *)(r))
#define gte_strgb(r) exact_store(22, (void *)(r))
#define gte_strgb3_g4(p) exact_three(20, p, 4, 12, 20)
#define gte_strgb3_gt4(p) exact_three(20, p, 4, 16, 28)
#define gte_stsxy3_f4(p) exact_three(12, p, 8, 12, 16)
#define gte_stsxy3_g4(p) exact_three(12, p, 8, 16, 24)
#define gte_stsxy3_gt4(p) exact_three(12, p, 8, 20, 32)
/* c = a * b, without the places */
#define gte_MulMatrix0(a, b, c)                                                       \
    { gte_SetRotMatrix(a);                                                            \
      gte_ldclmv(b); gte_rtir(); gte_stclmv(c);                                       \
      gte_ldclmv((char *)(b) + 2); gte_rtir(); gte_stclmv((char *)(c) + 2);           \
      gte_ldclmv((char *)(b) + 4); gte_rtir(); gte_stclmv((char *)(c) + 4); }
#endif
