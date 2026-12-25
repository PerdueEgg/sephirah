#include "types.h"
#include "math3d.h"
#include "sdk/gte.h"
/* Sony's library for the geometry processor (libgte). The tables and most of it are Zeptar's (port/gte/libgte.c). */

extern int stgte_rsin(int angle), stgte_rcos(int angle), stgte_catan(int value);
extern void stgte_InitGeom(void);

void InitGeom() { stgte_InitGeom(); }
s32 rsin(s32 angle) { return stgte_rsin(angle); }
s32 rcos(s32 angle) { return stgte_rcos(angle); }
s32 catan(s32 value) { return stgte_catan(value); }

void SetGeomOffset(s32 x, s32 y) { gte_SetGeomOffset(x, y); }
void SetGeomScreen(s32 h) { gte_SetGeomScreen(h); }
void SetFarColor(s32 r, s32 g, s32 b) { gte_SetFarColor(r, g, b); }

/* A matrix times a vector of 32-bit numbers: the upper parts, the lower 15 bits, and both together. */
VECTOR *ApplyMatrixLV(Matrix *m, VECTOR *in_, VECTOR *out_) {
    s32 *in = (s32 *)in_, *out = (s32 *)out_, i, high[3], sum[3];
    gte_SetRotMatrix(m);
    for (i = 0; i < 3; i++) {
        stgte_mtc2(9 + i, high[i] = in[i] < 0 ? -(-in[i] >> 15) : in[i] >> 15);
    }
    for (i = 0; i < 3; i++) {
        high[i] = in[i] < 0 ? -(-in[i] & 0x7fff) : in[i] & 0x7fff;
    }
    gte_rtir_sf0();
    for (i = 0; i < 3; i++) {
        sum[i] = stgte_mfc2(25 + i);
    }
    for (i = 0; i < 3; i++) {
        stgte_mtc2(9 + i, high[i]);
    }
    gte_rtir();
    for (i = 0; i < 3; i++) {
        out[i] = (sum[i] << 3) + stgte_mfc2(25 + i);
    }
    return out_;
}

/* Two matrices put together, their places too: out = first b, then a. */
Matrix *CompMatrixLV(Matrix *a, Matrix *b, Matrix *out) {
    VECTOR at, moved;
    s32 i;
    at.vx = b->t[0];
    at.vy = b->t[1];
    at.vz = b->t[2];
    {
        Matrix turn = *a;
        gte_MulMatrix0(&turn, b, out);
        ApplyMatrixLV(&turn, &at, &moved);
    }
    out->t[0] = moved.vx + a->t[0];
    out->t[1] = moved.vy + a->t[1];
    out->t[2] = moved.vz + a->t[2];
    return out;
}

void TransposeMatrix(Matrix *from, Matrix *to) {
    s16 m[3][3];
    s32 i, k;
    for (i = 0; i < 9; i++) {
        m[i / 3][i % 3] = ((s16 *)from)[i];
    }
    for (i = 0; i < 3; i++) {
        for (k = 0; k < 3; k++) {
            ((s16 *)to)[i * 3 + k] = m[k][i];
        }
    }
}

/* Makes a vector 0x1000 long. The library's short version (Zeptar's) does the same work, but keeps 16 bits. */
extern int stgte_vnorm(int *x, int *y, int *z);
s32 VectorNormal(VECTOR *in, VECTOR *out) {
    int x = in->vx, y = in->vy, z = in->vz, sum = stgte_vnorm(&x, &y, &z);
    out->vx = x;
    out->vy = y;
    out->vz = z;
    return sum;
}

/* What is at right angles to two vectors, 12 bits after the point. */
void OuterProduct12(VECTOR *a, VECTOR *b, VECTOR *out) {
    u32 m0 = stgte_cfc2(0), m2 = stgte_cfc2(2), m4 = stgte_cfc2(4);     /* the turn that is set stays */
    stgte_ctc2(0, a->vx);
    stgte_ctc2(2, a->vy);
    stgte_ctc2(4, a->vz);
    stgte_mtc2(9, b->vx);
    stgte_mtc2(10, b->vy);
    stgte_mtc2(11, b->vz);
    stgte_command(0x178000c);
    out->vx = stgte_mfc2(25);
    out->vy = stgte_mfc2(26);
    out->vz = stgte_mfc2(27);
    stgte_ctc2(0, m0);
    stgte_ctc2(2, m2);
    stgte_ctc2(4, m4);
}
