#ifndef RWPRIVATE_H
#define RWPRIVATE_H

#include "rwsdk.h"

/* Private type, field and constant names are ours. Global and function
 * symbols come from the executable. */
#define NULL ((void *)0)
#define TRUE 1
#define FALSE 0
#define ALIGN_UP(n, mask) (((n) + (mask)) & ~(mask))
#define CACHE_LINE 64
#define SYNC_RANGE(p, n) SyncDCache(p, (RwUInt8 *)(p) + (n) + 127)

extern RwGlobals ourGlobals;
#define RwMalloc(n) ourGlobals.memoryFuncs.rwmalloc(n)
#define RwFree(p) ourGlobals.memoryFuncs.rwfree(p)
void SyncDCache(void *, void *);
void FlushCache(int);
int printf(const char *, ...);
int scePrintf(const char *, ...);
void *memcpy(void *, const void *, unsigned int);
void sceDmaReset(int);
void sceGsResetPath(void);
void _rwSkyInitConfigSystem(void);
void matrixASMMult(RwMatrix *, const RwMatrix *, const RwMatrix *);
RwV3d *vectorASMMultPoint(RwV3d *, const RwV3d *, RwInt32, const RwMatrix *);
RwV3d *vectorASMMultVector(RwV3d *, const RwV3d *, RwInt32, const RwMatrix *);

typedef struct CircularBlock {
    struct CircularBlock *next;
    RwUInt32 used;
    RwInt32 refs;
    RwUInt8 *data;
    void *allocation;
} CircularBlock;

typedef struct CircularAllocator {
    RwUInt32 blockSize;
    CircularBlock *first, *current, *oldest;
    void *last;
    RwUInt32 lastSize;
    RwInt32 channel;
    RwBool preallocated, limited;
} CircularAllocator;

extern RwUInt32 sweCircAllocBlockSize;
CircularAllocator *circularAllocOpen(RwUInt32);
RwBool circularAllocPreAlloc(CircularAllocator *, RwInt32);
void *circularMalloc(CircularAllocator *, RwUInt32, RwInt32);
void *circularRealloc(CircularAllocator *, void *, RwUInt32);
void circularFree(CircularAllocator *, void *);
RwBool circularAllocClose(CircularAllocator *);
RwBool circularLimitAlloc(CircularAllocator *, RwBool);
void _sweFlush(void);
void _sweGarbageCollectChain(void);

#define SKY_PS2_ID ('P' | ('S' << 8) | ('2' << 16))
#define SKY_VERSION 0x304
#define SKY_COMPATIBLE(v) ((v) >= 0x301 && (v) <= SKY_VERSION)
#define CHUNK_HEADER_SIZE 12
#define SKY_PAL (rwRASTERFORMATPAL4 | rwRASTERFORMATPAL8)
#define SKY_PIXEL_LOCK (rwRASTERPIXELLOCKEDREAD | rwRASTERPIXELLOCKEDWRITE)
#define SKY_PALETTE_LOCK (rwRASTERPALETTELOCKEDREAD | rwRASTERPALETTELOCKEDWRITE)
#define RASTER_TYPE(r) ((r)->cType & rwRASTERTYPEMASK)
#define RASTER_FORMAT(r) ((r)->cFormat << 8)
#define SKY_MIP_K 0xfff
#define SKY_MIP_SIGN 0x800
#define SKY_MIP_L 0x3000
#define SKY_MIP_SCALE 16.0f
#define SKY_MIP_COUNT 7

typedef struct SkyRasterData {
    RwInt32 inUse;
    RwInt32 cache;
    RwUInt32 tex0Lo, tex0Hi, clutOffset;
    RwUInt16 mipmapKL;
    RwUInt8 tex1;
    RwUInt8 flags;
    RwUInt32 miptbp1Lo, miptbp1Hi, miptbp2Lo, miptbp2Hi;
    RwUInt32 pixelSize, paletteSize, totalSize;
    RwUInt8 mipLevels, lockedLevel;
    RwUInt8 uploadFlags, transferSize;
    void *palettePacket;
    void *mipPacket[SKY_MIP_COUNT];
    RwUInt32 cacheFlags;
} SkyRasterData;
typedef struct SkyTextureHeader {
    RwInt32 width, height, depth;
    RwUInt16 format, version;
    RwUInt32 tex0Lo, tex0Hi, clutOffset, tex1;
    RwUInt32 miptbp1Lo, miptbp1Hi, miptbp2Lo, miptbp2Hi;
    RwUInt32 pixelSize, paletteSize, totalSize, mipmapKL;
} SkyTextureHeader;
typedef struct SkyNativeHeader {
    union {
        RwChar name[4];
        RwUInt32 id;
    } platform;
    RwInt32 modes;
} SkyNativeHeader;
typedef struct SkyStandard {
    RwInt32 id;
    RwStandardFunc function;
} SkyStandard;
typedef union SkyStateValue {
    RwUInt32 bits;
    RwReal real;
} SkyStateValue;
typedef struct SkyDisplay SkyDisplay;

#define SKYRASTER(r) ((SkyRasterData *)((RwUInt8 *)(r) + skyRasterExt))
#define SKY_TEX_SIZE(e) ((e)->pixelSize + (e)->paletteSize + sizeof(SkyTextureHeader) + 2 * CHUNK_HEADER_SIZE)
#define RW_ERROR(args) do { RwError err; err.pluginID = rwID_COREPLUGIN; \
    err.errorCode = _rwerror args; RwErrorSet(&err); } while (0)
RwInt32 _rwerror(RwInt32, ...);
RwError *RwErrorSet(RwError *);
void *memset(void *, int, unsigned int);
RwInt32 RwRasterGetFormat(const RwRaster *);
RwBool RwTextureRasterGenerateMipmaps(RwRaster *, RwImage *);
void skyTexCacheReleaseRaster(RwRaster *);
void skyTexCacheEndFrame(void);
RwStream *RwStreamReadInt32(RwStream *, RwInt32 *, RwUInt32);
RwStream *RwStreamWriteInt32(RwStream *, const RwInt32 *, RwUInt32);
RwStream *rwStreamWriteVersionedChunkHeader(RwStream *, RwUInt32, RwUInt32, RwUInt32);
RwStream *RwStreamWrite(RwStream *, const void *, RwUInt32);
RwUInt32 RwStreamRead(RwStream *, void *, RwUInt32);
RwStream *rwStringStreamWrite(const RwChar *, RwStream *);
RwChar *rwStringStreamFindAndRead(RwChar *, RwStream *);
RwUInt32 rwStringStreamGetSize(const RwChar *);
void *RwMemLittleEndian32(void *, RwUInt32);
void *RwMemNative32(void *, RwUInt32);
RwTexture *RwTextureSetAddressingU(RwTexture *, RwTextureAddressMode);
RwTexture *RwTextureSetAddressingV(RwTexture *, RwTextureAddressMode);

extern RwInt32 skyRasterExt, skyCameraExt;
extern RwInt32 skyTSClipperMode, skyTLClipperMode;
extern RwInt32 skyFSAA0VisibleWidth, skyFSAA0RenderWidth, skyFSAA0RenderHeight;
extern RwInt32 skyFrameBit;
extern RwBool useFarClip;
extern RwReal farFogPlane;
extern RwInt64 skyZbuf_1, skyFrame_1, skyTest_1, skyXyoffset_1;
extern RwInt64 skyFogcol, skyClamp_1, skyTex1_1, skyAlpha_1, skyPrim_State;
extern RwInt64 skyXOff, skyYOff;
extern SkyDisplay db;
extern RwUInt64 sweFrameRenderCount;
extern u_long128 *sweLocalPacket;
RwBool sweOpenLocalPkt(RwInt32, RwInt32);
void _sweReqFlip(SkyDisplay *, RwInt32, RwInt32);
RwBool _sweAddPkt(void *, RwUInt32);
RwUInt64 _sweReadTimer(void);
RwInt32 _rwSkyFindMSB(RwUInt32);
RwBool _rwSkySetRenderState(RwRenderState, void *);
RwBool RpSkyRenderStateSet(RpSkyRenderState, void *);
RwBool RpSkyRenderStateGet(RpSkyRenderState, void *);

#define SWE_FREE 0x80000083U
#define SWE_VIF1 1
#define GIF_AD 0xe
#define GS_DIMX 0x44
#define GS_ALPHA_1 0x42
#define GS_TEST_1 0x47
#define GS_TEXFLUSH 0x3f
#define GIF_TAG(n) (0x1000000000008000ULL | (n))
/* EE multimedia instruction for packing two halves of a GIF quadword. */
#define SKY_QWORD(lo,hi) ({ u_long128 q; \
    asm("pcpyld %0,%2,%1" : "=r"(q) : "r"((RwUInt64)(lo)), "r"((RwUInt64)(hi))); q; })
#define SKY_WRITE(lo,hi) do { u_long128 data = SKY_QWORD(lo,hi); \
    *sweLocalPacket++ = data; } while (0)
#define SKY_GIF(n) SKY_WRITE(GIF_TAG(n), GIF_AD)


/* Guess for the packed double-buffer environment layout. */
typedef struct SkyDispEnv {
    RwUInt64 pmode, smode2;
    tGS_DISPFB1 dispfb;
    tGS_DISPLAY1 display;
    RwUInt64 bgcolor;
} SkyDispEnv;
typedef struct SkyDrawEnv {
    RwUInt64 frame, frameReg, zbuf, zbufReg, xyoffset, xyoffsetReg;
    RwUInt64 scissor, scissorReg, prmodecont, prmodecontReg, colclamp, colclampReg;
    RwUInt64 dthe, dtheReg, test, testReg;
} SkyDrawEnv;
typedef struct SkyDrawBuffer {
    u_long128 tag;
    SkyDrawEnv draw, draw2;
    u_long128 clear[6];
} SkyDrawBuffer;
struct SkyDisplay {
    SkyDispEnv disp[2];
    SkyDrawBuffer buffer[2];
};
extern RwBool sweUseHalfOffset, sweFlipPending;
extern RwInt32 sweNumFlipsInQueue;
extern RwUInt64 sweCurrentHalfOffset;
extern RwRaster *skyTextureRaster;
RwBool skyTexCacheAccessRaster(RwRaster *, RwBool);
#define GS_FRAME_1 0x4c
#define GS_ZBUF_1 0x4e
#define GS_XYOFFSET_1 0x18
#define GS_XYOFFSET_2 0x19
#define GS_PRIM 0
#define GS_RGBAQ 1
#define GS_UV 3
#define GS_XYZ2 5
#define GS_ZMASK (1LL << 32)
#define GS_FBMASK (0xffffffffULL << 32)
#define GS_HALF_Y (8LL << 32)
#define GS_FILTER_MASK 0x1e0
#define SKY_START_GIF(n) SKY_WRITE(0x1000000000000000ULL | (n), GIF_AD)
#define GS_XY(x,y) (((x) << 4) | ((y) << 20))
#define GS_OFFSET(x,y) (((RwUInt64)((x) & 0xfff) << 4) | ((RwUInt64)((y) & 0xfff) << 36))
#define SKY_BPP(r) (((r)->depth + 7) >> 3)
#define SKY_MIP_BASE_LO 0x4000
#define SKY_MIP_BASE_HI 0x400004
#define SKY_PAGE_WORDS 2048

/* EE interrupt control and CP0 status read. Repeat DI until EIE clears. */
#define SWE_DI() asm(".set push\n\t.set noat\n\t.set noreorder\n" \
    "1:\tdi\n\tsync.p\n\tmfc0 $1,$12\n\tnop\n\t" \
    "and $1,$1,%0\n\tbnez $1,1b\n\tnop\n\t.set pop" \
    : : "r"(0x10000) : "$1", "memory")
#define SWE_EI() asm("ei" : : : "memory")

/* Sample the field parity atomically with pending display changes. */
static inline RwUInt64 skyFieldOffset(RwUInt64 xy)
{
    if (sweUseHalfOffset) {
        RwUInt64 field;
        SWE_DI();
        field = sweFlipPending ^ (sweCurrentHalfOffset ^ (sweNumFlipsInQueue & 1));
        SWE_EI();
        xy |= field << 35;
    }
    return xy;
}

RwBool _rwSkyRasterClearRect(void *, RwRect *, RwInt32);
RwBool _rwSkyRasterClear(void *, void *, RwInt32);
RwBool _rwSkyRasterSetContext(void *, RwRaster *, RwInt32);
RwBool _rwSkyRasterRender(RwRaster *, RwRect *, RwInt32);
RwBool _rwSkyRasterRenderScaled(RwRaster *, RwRect *, RwInt32);
RwBool _rwSkyRasterRenderFast(RwRaster *, RwRect *, RwInt32);
RwBool _rwSkyRasterFinaliseStart(void);
void _rwSkyRasterInitiateStop(void);

typedef struct SweChannel {
    RwUInt32 chcr __attribute__((aligned(16)));
    void *madr __attribute__((aligned(16)));
    RwUInt32 qwc __attribute__((aligned(16)));
    void *tadr __attribute__((aligned(16)));
    void *asr0 __attribute__((aligned(16)));
    void *asr1 __attribute__((aligned(16)));
    void *sadr __attribute__((aligned(64)));
} SweChannel;
typedef struct SweDmaEnv {
    RwUInt8 release, mfd, sts, std, rcys;
    RwUInt8 priority[10];
    RwUInt32 control;
} SweDmaEnv;
typedef struct SweEntry {
    RwUInt32 channel;
    void *packet;
} SweEntry;
typedef struct SweRef {
    RwInt32 refs, pending;
} SweRef;
typedef union SweTag {
    u_long128 qword;
    RwUInt64 half[2];
    RwUInt32 word[4];
} SweTag;

#define SWE_VIF0 0
#define SWE_GIF 2
#define SWE_SPR 8
#define SWE_VBLANK 2
#define SWE_FLIP0 0x80
#define SWE_FLIP1 0x81
#define SWE_UNREF 0x82
#define SWE_RELEASE 0x83
#define SWE_LINK 0xff
#define SWE_DONE 0x40000000
#define SWE_OWNED 0x80000000U
#define SWE_LIST 0x20000000
#define SWE_CIRCULAR 0x08000000
#define SWE_DIRECT 0x88000501U
#define DMA_RUNNING 0x100
#define DMA_CHAIN 0x105
#define DMA_TIE 0x80
#define DMA_TTE 0x40
#define DMA_END 0xf0000000U
#define DMA_CNT 0x10000000U
#define DMA_NEXT 0x20000000U
#define VIF_DIRECT 0x50000000U
#define GS_CSR ((RwUInt64 *)0x12001000)
#define GS_FIELD() ((RwInt32)((*GS_CSR >> 13) & 1))
#define GS_CENTER 2048
#define GS_SCISSOR_1 0x40
#define GS_TEX0_1 6
#define GS_TEX1_1 0x14
#define GS_CLAMP_1 8
extern RwVideoMode *skyVideoMode;
extern _rwSkyTwoCircuit tcaaDisp;
extern RwInt32 sweLocalPacketState, sweLocalPacketSize, sweNumDispatched, sweNumHandler;
extern RwInt32 sweAutoFlip, sweMaxFlips, swePreAllocSize, swePreAllocCount, sweDebugMark;
extern RwBool swePreAllocLimit;
extern RwUInt64 sweFrameRenderCount2;
extern u_long128 *sweRealLocalPacketBase, *sweLocalPacketHigh;
extern SweTag *sweLocalPacketBase;
extern CircularAllocator *circAllocator;
extern SweEntry *sweCurrentBase, *sweChainBase, *sweChainEnd, *sweCurrentBlockBase;
extern void *swePacketToAddFirst;
extern RwUInt32 swePacketToAddFirstChannel;

void sweCloseLocalPkt(void);
void sweFlushPURef(void);
RwBool sweFinaliseOpenLocalPkt(RwUInt32, RwInt32);
void sweDmaSend(SweChannel *, void *, RwUInt32);
RwBool _sweOpen(void);
void _sweClose(void);
void _sweWaitFlip(void);
void _sweAddCont(u_long128);
void _sweAddPrim(u_long128);
void _sweProcrastinatedAddURef(SweRef *);
RwBool _sweAppendToChain(RwUInt64 *, void *);
RwBool _swePreAlloc(RwInt32, RwInt32, RwBool);
RwFreeList *RwFreeListCreate(RwInt32, RwInt32, RwInt32);
RwBool RwFreeListDestroy(RwFreeList *);
void *_rwFreeListAllocReal(RwFreeList *);
SweChannel *sceDmaGetChan(int);
void sceDmaGetEnv(SweDmaEnv *);
void sceDmaPutEnv(SweDmaEnv *);
void sceDmaRecvN(SweChannel *, void *, int);
void sceDmaSend(SweChannel *, void *);
int sceGsSyncPath(int, int);
void sceGsSetHalfOffset(SkyDrawEnv *, int, int, int);
void sceGsSetHalfOffset2(SkyDrawEnv *, int, int, int);
void sceGsSwapDBuffDc(SkyDisplay *, int);
int AddDmacHandler(int, int (*)(int), int);
int AddIntcHandler(int, int (*)(int), int);
int RemoveDmacHandler(int, int);
int RemoveIntcHandler(int, int);
int EnableDmac(int);
int EnableIntc(int);
int DisableDmac(int);
int DisableIntc(int);
typedef struct SkyDeviceGlobals {
    void *display;
    RwMemoryFunctions *memory;
} SkyDeviceGlobals;
typedef union SkyFogPacket {
    u_long128 packet[14];
    RwUInt16 values[112];
} SkyFogPacket;
typedef struct SkyStoreImage {
    u_long128 packet[7];
} SkyStoreImage;
extern SkyDeviceGlobals dgGGlobals;
extern RwBool cacheOpened, needCache, skyAlphaTex, skyVertexAlpha;
extern RwUInt8 skyTransType;
extern SkyFogPacket *fogTable;
RwDevice *_rwDeviceGetHandle(void);
RwInt32 RwRasterRegisterPlugin(RwInt32, RwUInt32, RwPluginObjectConstructor, RwPluginObjectDestructor, RwPluginObjectCopy);
RwInt32 RwCameraRegisterPlugin(RwInt32, RwUInt32, RwPluginObjectConstructor, RwPluginObjectDestructor, RwPluginObjectCopy);
RwInt32 RwTextureRegisterPlugin(RwInt32, RwUInt32, RwPluginObjectConstructor, RwPluginObjectDestructor, RwPluginObjectCopy);
RwInt32 RwTextureRegisterPluginStream(RwUInt32, RwPluginDataChunkReadCallBack, RwPluginDataChunkWriteCallBack, RwPluginDataChunkGetSizeCallBack);
void _rwSkyOverloadPipelines(void);
void _rwSkyUnOverloadPipelines(void);
void rwMatrixSetMultFn(rwMatrixMultFn);
void rwVectorSetMultFn(rwVectorMultFn, rwVectorMultFn);
void skyTexCacheCloseCache(void);
void skyTexCacheOpenCache(RwInt32, RwInt32);
void sceGsSetDefStoreImage(SkyStoreImage *, RwUInt16, RwUInt16, RwUInt16, RwUInt16, RwUInt16, RwInt16, RwInt16);
int sceGsExecStoreImage(SkyStoreImage *, void *);
RwReal powf(RwReal, RwReal);
RwBool _rwSkyRGBToPixel();
RwBool _rwSkyPixelToRGB();
RwBool _rwSkyRasterSetImage();
RwBool _rwSkyImageGetRaster();
RwBool _rwSkyImageFindRasterFormat();
#define PSMCT32 0
#define PSMCT24 1
#define PSMCT16 2
#define PSMCT16S 10
#define PSMT8 19
#define PSMT4 20
#define PSMT8H 27
#define PSMT4HL 36
#define PSMT4HH 44
#define PSMZ32 48
#define PSMZ24 49
#define PSMZ16 50
#define PSMZ16S 58
#define SKY_MIP_FLAGS (rwRASTERFORMATMIPMAP | rwRASTERFORMATAUTOMIPMAP)
#define SKY_BLOCK_WORDS 64
#define SKY_PAGE_BLOCKS 32
#define SKY_CLUT_LOAD 0x20000000
#define SKY_USE_ALPHA 4
#define SKY_CLUT16 (5 << 20)
#define SKY_PIXELS(r) ((r)->width * ((r)->depth >> 3))
#define SKY_PAGES(n,unit) (((n) + (unit) - 1) / (unit))
void skyPrepareUploadRaster(RwRaster *);
typedef struct SkyCameraData {
    RwV3d corners[8];
    RwFrustumPlane planes[6];
} SkyCameraData;
#define SKYCAMERA(c) ((SkyCameraData *)((RwUInt8 *)(c) + skyCameraExt))
#define GS_FRAME_2 0x4d
#define GS_SCISSOR_2 0x41
#define GS_FULL_SCISSOR 0x7fff00007fff0000ULL
void _rwSkyPipeSetupForCamera(RwCamera *);
RwReal _rwV3dNormalize(RwV3d *, const RwV3d *);
typedef struct SkyGifTag {
    RwUInt64 loops:15, end:1, reserved:30, pre:1, prim:11, format:2, nreg:4;
    RwUInt64 reg0:4, reg1:4, reg2:4, reg3:4, reg4:4, reg5:4, reg6:4, reg7:4;
    RwUInt64 reg8:4, reg9:4, reg10:4, reg11:4;
} SkyGifTag;
typedef struct SkyClearPacket {
    SkyGifTag tag;
    RwUInt64 alpha, alphaReg, frame, frameReg, prmodecont, prmodecontReg;
    RwUInt64 scissor, scissorReg, test, testReg, xyoffset, xyoffsetReg;
    RwUInt64 zbuf, zbufReg, prim, primReg, rgba1, rgba1Reg;
    RwUInt64 xyz1, xyz1Reg, rgba2, rgba2Reg, xyz2, xyz2Reg;
} SkyClearPacket;
extern u_long128 gs_set_up[];
int sceGsSyncV(int);
void sceGsResetGraph(int, int, int, int);
void sceDmaSendN(SweChannel *, void *, int);
void sceGsSetDefDBuffDc(SkyDisplay *, int, RwInt16, RwInt16, int, int, int);
#define GS_PAL 3
#define GS_NTSC 2
#define GS_PRMODECONT 0x1a
#define GS_DISPLAY1 0x12000080
#define GS_DISPFB1 0x12000070
#define GS_PAGE_MASK 0x1ff
#define GS_ALPHA_TEST 0x140b
#define GS_SET_BASE(reg,n) ((reg) = ((reg) & ~GS_PAGE_MASK) | ((n) & GS_PAGE_MASK))
#define GS_ADVANCE_BASE(reg,n) GS_SET_BASE(reg, (RwInt32)((reg) & GS_PAGE_MASK) + (n))
#define GS_WORDS(pixels,depth) ((depth) == 16 ? (pixels) >> 1 : (pixels))
#endif
