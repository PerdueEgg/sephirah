#include "types.h"
#include "sdk/psx.h"
/* Sony's sound libraries (libsnd, libspu). Silent for now: every answer is the one the game gets when all goes well. */

static s16 g_vabs, g_seps;

void SsInit(void) {}
void SsStart(void) {}
void SsSetTableSize(void *table, s16 ids, s16 sequences) {}
void SsSetTickMode(s32 mode) {}
void SsSetReservedVoice(s32 count) {}
void SsSetMono(void) {}
void SsSetStereo(void) {}
void SsSetMVol(s16 left, s16 right) {}
void SsSetSerialAttr(s8 n, s8 attr, s8 mode) {}
void SsSetSerialVol(s16 n, s16 left, s16 right) {}
void SsUtReverbOn(void) {}
void SsUtSetReverbDepth(s16 left, s16 right) {}
void SsUtSetReverbType(s32 type) {}
s16 SsVabOpenHead(void *addr, s16 id) { return id >= 0 ? id : g_vabs++ & 15; }
s16 SsVabTransBody(void *addr, s16 id) { return id; }
s16 SsVabTransCompleted(s16 mode) { return 1; }
s16 SsSepOpen(void *addr, s16 vab, s16 count) { return g_seps++ & 31; }
void SsSepClose(s16 id) {}
void SsSepPlay(s16 id, s16 which, s8 mode, s16 times) {}
void SsSepStop(s16 id, s16 which) {}
void SsSepSetVol(s16 id, s16 which, s16 left, s16 right) {}
s16 SsIsEos(s16 id, s16 which) { return 0; }

void SpuInit(void) {}
void SpuInitMalloc(s32 count, void *table) {}
s32 SpuMalloc(s32 size) { static u32 at = 0x1010; u32 r = at; at += size + 63 & ~63; return r; }
void SpuFree(u32 addr) {}
void SpuReserveReverbWorkArea(s32 on) {}
void SpuSetKey(s32 on, u32 voices) {}
s32 SpuGetKeyStatus(u32 voice) { return 0; }
void SpuSetKeyOnWithAttr(SpuVoiceAttr *attr) {}
void SpuSetVoiceAttr(SpuVoiceAttr *attr) {}
void SpuSetVoiceVolume(s32 voice, s16 left, s16 right) {}
void SpuSetNoiseVoice(s32 on, s32 voices) {}
void SpuSetReverb(s32 on) {}
void SpuSetTransferMode(s32 mode) {}
u32 SpuSetTransferStartAddr(u32 addr) { return addr; }
u32 SpuWrite(void *from, u32 size) { return size; }
s32 SpuIsTransferCompleted(s32 mode) { return 1; }
