#ifndef RWPRIVATE_H
#define RWPRIVATE_H

#include "rwsdk.h"

/* Private type and field names are ours, inferred from the executable. */
#define NULL ((void *)0)
#define TRUE 1
#define FALSE 0

enum {
    ALPHA_OPAQUE = 1, ALPHA_BINARY, ALPHA_GRADIENT,
    ALPHA_LOW = 16, ALPHA_HIGH = 240
};
typedef void (*MipmapPixelFn)(RwRGBA *, const RwUInt8 *, const RwImage *, RwInt32);

extern RwGlobals ourGlobals;
RwUInt8 *RwImageGetPixels(const RwImage *image);
RwRGBA *RwImageGetPalette(const RwImage *image);
RwInt32 rwImageFindAlphaType(const RwImage *image);
RwInt32 rwImageFindNearestPaletteColor(const RwRGBA *, const RwRGBA *, RwInt32);
RwInt32 RwEngineGetCurrentVideoMode(void);
RwVideoMode *RwEngineGetVideoModeInfo(RwVideoMode *, RwInt32);
RwInt32 _rwSkyFindMSB(RwInt32);

void *memcpy(void *, const void *, unsigned int);
void SyncDCache(void *, void *);

/* The palette quantizer's node and box layouts are private. */
typedef union QuantNode QuantNode;
typedef struct QuantBox QuantBox;
typedef struct PalQuant {
    QuantBox *boxes;
    RwReal *variance;
    QuantNode *root;
    RwFreeList *nodes;
} PalQuant;
RwBool rwPalQuantInit(PalQuant *);
void rwPalQuantTerm(PalQuant *);
void rwPalQuantAddImage(PalQuant *, const RwImage *, RwReal);
RwInt32 rwPalQuantResolvePalette(RwRGBA *, RwInt32, PalQuant *);
void rwPalQuantMatchImage(RwUInt8 *, RwInt32, RwInt32, RwBool, PalQuant *, const RwImage *);

/* Private GS cache and raster extension. Sizes are in words in the allocator. */
typedef struct SkyBlock SkyBlock;
struct SkyBlock {
    RwUInt8 used, reserved;
    RwInt8 group;
    SkyBlock *prev, *next;
    RwLLLink link, age;
    RwRaster *raster;
    RwUInt32 address;
    RwInt32 size;
};
typedef struct SkyMemory {
    RwLinkList spare;
    SkyBlock *blocks;
    RwLinkList free;
    SkyBlock boundary;
} SkyMemory;
typedef struct SkyCacheGroup {
    RwInt16 active, newestFirst;
    RwLinkList blocks;
    RwUInt32 reserved;
    RwUInt16 hits, evictions;
} SkyCacheGroup;
typedef void (*SkyUploadFn)(RwRaster *, RwInt32);
typedef struct SkyCache {
    SkyMemory memory;
    SkyCacheGroup groups[3];
    RwLinkList current, previous, unused;
    RwRaster *raster;
    RwInt32 flags;
    RwBool enabled;
    SkyUploadFn upload;
    RwInt32 context;
} SkyCache;
typedef struct SkyTextureState {
    RwInt32 start;
    RwBool enabled;
    RwUInt128 flush, position, direction, dma, setup;
} SkyTextureState;
typedef struct SkyRegister {
    RwUInt32 lo, hi;
} SkyRegister;
typedef struct SkyRasterData {
    RwInt32 refs, pending;
    SkyRegister tex0;
    RwUInt32 paletteOffset;
    RwUInt16 lod;
    RwUInt8 levels, locked;
    SkyRegister miptbp1, miptbp2;
    RwUInt32 reserved, paletteSize;
    RwInt32 size;
    RwUInt8 persistent;
    void *palettePacket, *packets[7];
    union {
        SkyBlock *block;
        RwBool valid;
    } cache;
} SkyRasterData;
typedef struct SkyDrawBuffer {
    RwUInt64 setup[12], frame, other[33];
} SkyDrawBuffer;
typedef struct SkyDoubleBuffer {
    SkyDrawBuffer draw[2];
    RwUInt64 tail[10];
} SkyDoubleBuffer;

extern RwInt32 skyRasterExt, cacheOpened, skyFrameBit;
extern RwInt64 skyGNumTexMemBlocks;
extern RwUInt64 skyTex1_1;
extern SkyDoubleBuffer db;
extern void *circAllocator;
extern RwUInt128 *sweLocalPacket;
void *circularMalloc(void *, RwInt32, RwInt32);
void sweOpenLocalPkt(RwInt32, RwInt32);
void sweCloseLocalPkt(void);
void sweFinaliseOpenLocalPkt(RwUInt32, RwInt32);
void _sweAddPkt(void *, RwUInt32);
void _sweFlush(void);
void _sweProcrastinatedAddURef(SkyRasterData *);
RwInt32 _rwerror(RwInt32, ...);
RwError *RwErrorSet(RwError *);

/* EE MMI instruction used by the original packet writers to pair 64-bit halves. */
static __inline__ RwUInt128 skyQword(RwUInt64 high, RwUInt64 low)
{
    RwUInt128 pair;
    __asm__("pcpyld %0,%2,%1" : "=r"(pair) : "r"(low), "r"(high));
    return pair;
}
#define SKY_RASTER(r) ((SkyRasterData *)((RwUInt8 *)(r) + skyRasterExt))
#define SKY_REGISTER(r) ((RwUInt64)(r).lo | ((RwUInt64)(r).hi << 32))
#define SKY_EMIT(q) (*sweLocalPacket++ = (q))
#define SKY_EMIT_PAIR(hi, lo) do {           \
    RwUInt128 qword = skyQword(hi, lo);       \
    SKY_EMIT(qword);                          \
} while (0)
#define GIF_AD(n) skyQword(0x0e, 0x1000000000008000ULL | (n))

enum { QUANT_BITS = 5, QUANT_SIDE = 32, QUANT_CHILDREN = 16, MAX_COLORS = 256 };
struct QuantBox {
    RwRGBA low, high;
};
typedef struct QuantVolume {
    RwReal weight;
    RwRGBAReal sum;
    RwReal squares;
    RwUInt8 index;
} QuantVolume;
union QuantNode {
    QuantNode *child[QUANT_CHILDREN];
    QuantVolume leaf;
};
RwFreeList *RwFreeListCreate(RwInt32, RwInt32, RwInt32);
RwBool RwFreeListDestroy(RwFreeList *);

/* VU1 dispatch records and quadword views, names inferred here. */
typedef union SkyVector {
    RwUInt128 q;
    RwUInt32 words[4];
    RwReal f[4];
} SkyVector;
typedef RwBool (*SkyPacketFn)(RwUInt32, RwUInt32, RwUInt32, RwUInt32,
                              const RwUInt128 *, const RwMatrix *);
typedef struct SkyDispatch {
    SkyPacketFn open;
    const RwUInt128 *lineCode, *triCode;
} SkyDispatch;
typedef void (*SkyPrimFn)(const SkyDispatch *, const RwMatrix *,
                          const RwIm2DVertex *, RwUInt32);
typedef void (*SkyIndexedFn)(const SkyDispatch *, const RwMatrix *,
                             const RwIm2DVertex *, const RwImVertexIndex *, RwUInt32);

extern RwUInt128 vu1nfim2dll[], vu1nfim2dtl[], vu1im2dll[], vu1im2dtl[];
extern RwUInt128 vu1GenericPRS[], vu1GenericPRL[], vu1nullTrans[];
extern RwUInt128 contCmd128, dma10Header128, dma1End128, dma1Header128, dma1Ret128;
extern RwUInt128 gifTagPrim128, maskCmd128, runCmd128, unmaskCmd128, zero128;
extern SkyVector gifTag128, nullLightBlock[2], skyClipVect1, skyClipVect2;
extern const RwUInt128 *skyVU1Transforms[32], *skyUploadedCode;
extern RwUInt8 skyTransType;
extern RwUInt64 skyPrim_State;
extern RwVideoMode *skyVideoMode;
extern RwBool useFarClip;
extern RwReal farFogPlane;

#endif
