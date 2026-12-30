#include "rwprivate.h"

RwInt32 skyRasterExt, skyCameraExt;
RwInt32 skyFSAA0VisibleWidth, skyFSAA0RenderWidth, skyFSAA0RenderHeight;
RwInt32 skyFrameBit;
RwInt64 skyZbuf_1, skyFrame_1, skyTest_1, skyXyoffset_1;
RwInt64 skyFogcol, skyClamp_1, skyTex1_1, skyAlpha_1, skyPrim_State;
RwInt64 skyXOff, skyYOff;
static RwUInt64 skyRenderTime;
static RwBool skyRenderTimeInProgress;
static RwInt32 currentMode, currentCameraFormat, zBufferDepth = 16;
static RwBool engineStarted;
static RwInt32 skyDitherState;
static RwUInt32 skyDefaultMipmapKL = 0xfc0;
static RwVideoMode videoModes[] = {
    {256, 256, 16, rwVIDEOMODEEXCLUSIVE},
    {320, 256, 16, rwVIDEOMODEEXCLUSIVE},
    {384, 256, 16, rwVIDEOMODEEXCLUSIVE},
    {512, 256, 16, rwVIDEOMODEEXCLUSIVE},
    {640, 256, 16, rwVIDEOMODEEXCLUSIVE},
    {512, 512, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEFSAA0},
    {640, 512, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEFSAA0},
    {256, 512, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE},
    {320, 512, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE},
    {384, 512, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE},
    {512, 512, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE},
    {640, 512, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE},
    {256, 512, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE | rwVIDEOMODEFSAA1},
    {320, 512, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE | rwVIDEOMODEFSAA1},
    {384, 512, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE | rwVIDEOMODEFSAA1},
    {512, 512, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE | rwVIDEOMODEFSAA1},
    {640, 512, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE | rwVIDEOMODEFSAA1},
    {256, 256, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEFFINTERLACE},
    {320, 256, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEFFINTERLACE},
    {384, 256, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEFFINTERLACE},
    {512, 256, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEFFINTERLACE},
    {640, 256, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEFFINTERLACE},
    {256, 256, 32, rwVIDEOMODEEXCLUSIVE},
    {320, 256, 32, rwVIDEOMODEEXCLUSIVE},
    {384, 256, 32, rwVIDEOMODEEXCLUSIVE},
    {512, 256, 32, rwVIDEOMODEEXCLUSIVE},
    {640, 256, 32, rwVIDEOMODEEXCLUSIVE},
    {512, 512, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEFSAA0},
    {640, 512, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEFSAA0},
    {256, 512, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE},
    {320, 512, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE},
    {384, 512, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE},
    {512, 512, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE},
    {640, 512, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE},
    {256, 512, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE | rwVIDEOMODEFSAA1},
    {320, 512, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE | rwVIDEOMODEFSAA1},
    {384, 512, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE | rwVIDEOMODEFSAA1},
    {512, 512, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE | rwVIDEOMODEFSAA1},
    {640, 512, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE | rwVIDEOMODEFSAA1},
    {256, 256, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEFFINTERLACE},
    {320, 256, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEFFINTERLACE},
    {384, 256, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEFFINTERLACE},
    {512, 256, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEFFINTERLACE},
    {640, 256, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEFFINTERLACE},
    {256, 224, 16, rwVIDEOMODEEXCLUSIVE},
    {320, 224, 16, rwVIDEOMODEEXCLUSIVE},
    {384, 224, 16, rwVIDEOMODEEXCLUSIVE},
    {512, 224, 16, rwVIDEOMODEEXCLUSIVE},
    {640, 224, 16, rwVIDEOMODEEXCLUSIVE},
    {512, 448, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEFSAA0},
    {640, 448, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEFSAA0},
    {256, 448, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE},
    {320, 448, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE},
    {384, 448, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE},
    {512, 448, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE},
    {640, 448, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE},
    {256, 448, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE | rwVIDEOMODEFSAA1},
    {320, 448, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE | rwVIDEOMODEFSAA1},
    {384, 448, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE | rwVIDEOMODEFSAA1},
    {512, 448, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE | rwVIDEOMODEFSAA1},
    {640, 448, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE | rwVIDEOMODEFSAA1},
    {256, 224, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEFFINTERLACE},
    {320, 224, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEFFINTERLACE},
    {384, 224, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEFFINTERLACE},
    {512, 224, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEFFINTERLACE},
    {640, 224, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEFFINTERLACE},
    {256, 224, 32, rwVIDEOMODEEXCLUSIVE},
    {320, 224, 32, rwVIDEOMODEEXCLUSIVE},
    {384, 224, 32, rwVIDEOMODEEXCLUSIVE},
    {512, 224, 32, rwVIDEOMODEEXCLUSIVE},
    {640, 224, 32, rwVIDEOMODEEXCLUSIVE},
    {512, 448, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEFSAA0},
    {640, 448, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEFSAA0},
    {256, 448, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE},
    {320, 448, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE},
    {384, 448, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE},
    {512, 448, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE},
    {640, 448, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE},
    {256, 448, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE | rwVIDEOMODEFSAA1},
    {320, 448, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE | rwVIDEOMODEFSAA1},
    {384, 448, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE | rwVIDEOMODEFSAA1},
    {512, 448, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE | rwVIDEOMODEFSAA1},
    {640, 448, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE | rwVIDEOMODEFSAA1},
    {256, 224, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEFFINTERLACE},
    {320, 224, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEFFINTERLACE},
    {384, 224, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEFFINTERLACE},
    {512, 224, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEFFINTERLACE},
    {640, 224, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEFFINTERLACE}
};
#define SKY_MODES 88
#define SKY_MAX_TEXTURE 1024
#define SKY_VRAM_WORDS 0x100000
#define SKY_RASTER_PLUGIN 0x40c
#define SKY_TEXTURE_PLUGIN 0x110
#define SKY_FOG_SAMPLES 96
#define SKY_DITHER 0x6071243571603524ULL
#define SKY_FIXED_ALPHA (128LL << 32)
#define PRIM_GOURAUD 8
#define PRIM_TEXTURE 0x10
#define PRIM_FOG 0x20
#define PRIM_ALPHA 0x40
#define PRIM_FIXED_UV 0x100
#define GS_Z_TEST 0x70000
#define GS_Z_ALWAYS 0x30000
#define GS_Z_GEQUAL 0x50000
#define GS_FOGCOL 0x3d
#define GS_TEXA 0x3b
#define GS_PABE 0x49
#define SET_GS(reg, value) do { sweOpenLocalPkt(SWE_VIF1, -2); SKY_GIF(1); SKY_WRITE(value, reg); } while (0)

RwVideoMode *skyVideoMode;
RwBool cacheOpened, needCache = TRUE, skyAlphaTex, skyVertexAlpha;
RwRaster *skyTextureRaster;
SkyDeviceGlobals dgGGlobals;
SkyDisplay db;
SkyFogPacket *fogTable;
static RwInt32 skyTextureExt, textureBankStart;
static RwInt32 skySrcBlend = 2, skyDestBlend = 3, skyMaxMipLevels = 4;
static RwBool skyBufferAlphaPolys;
static SkyFogPacket skyLinearFog, skyExpFog, skyExp2Fog, skyMungedUserFog;
static RwUInt8 skyUserFog[256];
static SkyStoreImage skySis;
static RwInt32 skyBlendStates[6][6] = {
    {0x8a, 0x0a, 0x88, 0x02, 0x98, 0x12},
    {0x4a, 0x68, 0x48, -1,   0x58, -1},
    {0x89, 0x09, -1,   0x01, -1,   -1},
    {0x46, -1,   0x44, -1,   -1,   -1},
    {0x99, 0x19, -1,   -1,   -1,   0x11},
    {0x56, -1,   -1,   -1,   0x54, -1}
};

static RwBool SkyNoStandard(void *, void *, RwInt32);
static RwStream *skyReadTexCB(RwStream *, RwInt32, RwTexture *, RwInt32, RwInt32);
static RwStream *skyWriteTexCB(RwStream *, RwInt32, const RwTexture *, RwInt32, RwInt32);
static RwInt32 skyGetSizeTexCB(const RwTexture *, RwInt32, RwInt32);
static RwBool SkyCameraBeginUpdate(void *, RwCamera *, RwInt32);
static RwBool SkyCameraEndUpdate(void *, RwCamera *, RwInt32);
static RwBool SkyCameraClear(RwCamera *, RwRGBA *, RwInt32);
static RwBool SkyRasterShowRaster(RwRaster *, RwInt32, RwInt32);
static RwBool SkyRasterDestroy(void *, RwRaster *, RwInt32);
static RwBool SkyRasterCreate(void *, RwRaster *, RwInt32);
static RwBool SkyRasterSubRaster(RwRaster *, RwRaster *, RwInt32);
static RwBool SkyTextureSetRaster(RwTexture *, RwRaster *, RwInt32);
static RwBool SkyRasterLock(RwUInt8 **, RwRaster *, RwInt32);
static RwBool SkyRasterUnlock(void *, RwRaster *, RwInt32);
static RwBool SkyRasterLockPalette(RwUInt8 **, RwRaster *, RwInt32);
static RwBool SkyRasterUnlockPalette(void *, RwRaster *, RwInt32);
static RwBool SkyHintRenderFront2Back(void *, void *, RwInt32);
static RwBool SkyNativeTextureGetSize(RwUInt32 *, RwTexture *, RwInt32);
static RwBool SkyNativeTextureWrite(RwStream *, RwTexture *, RwInt32);
static RwBool SkyNativeTextureRead(RwStream *, RwTexture **, RwInt32);
static RwBool SkyRasterGetMipLevels(RwInt32 *, RwRaster *, RwInt32);

static SkyStandard saGStandards[] = {
    {1, SkyCameraBeginUpdate},
    {10, SkyCameraEndUpdate},
    {21, SkyCameraClear},
    {20, SkyRasterShowRaster},
    {2, _rwSkyRGBToPixel},
    {3, _rwSkyPixelToRGB},
    {7, _rwSkyRasterSetImage},
    {6, _rwSkyImageGetRaster},
    {5, SkyRasterDestroy},
    {4, SkyRasterCreate},
    {12, SkyRasterSubRaster},
    {9, _rwSkyImageFindRasterFormat},
    {8, SkyTextureSetRaster},
    {15, SkyRasterLock},
    {16, SkyRasterUnlock},
    {23, SkyRasterLockPalette},
    {24, SkyRasterUnlockPalette},
    {14, _rwSkyRasterClear},
    {13, _rwSkyRasterClearRect},
    {17, _rwSkyRasterRender},
    {18, _rwSkyRasterRenderScaled},
    {19, _rwSkyRasterRenderFast},
    {11, _rwSkyRasterSetContext},
    {22, SkyHintRenderFront2Back},
    {25, SkyNativeTextureGetSize},
    {27, SkyNativeTextureWrite},
    {26, SkyNativeTextureRead},
    {28, SkyRasterGetMipLevels}
};
static RwBool SkySystem(RwInt32, void *, void *, RwInt32);
static RwBool SkyGetRenderState(RwRenderState, void *);

/* Set the primitive blend bit for either texture or vertex alpha. */
static inline void updateAlpha(void)
{
    if (skyVertexAlpha || skyAlphaTex)
        skyPrim_State |= PRIM_ALPHA;
    else
        skyPrim_State &= ~PRIM_ALPHA;
}

/* Select one component of the GS blend equation. */
static inline RwBool setBlend(RwInt32 *index, RwUInt32 mode)
{
    switch (mode) {
    case rwBLENDZERO: *index = 0; break;
    case rwBLENDONE: *index = 1; break;
    case rwBLENDSRCALPHA: *index = 2; break;
    case rwBLENDINVSRCALPHA: *index = 3; break;
    case rwBLENDDESTALPHA: *index = 4; break;
    case rwBLENDINVDESTALPHA: *index = 5; break;
    default: return FALSE;
    }
    skyAlpha_1 = skyBlendStates[skyDestBlend][skySrcBlend];
    if (skyAlpha_1 < 0)
        return FALSE;
    if (skySrcBlend == 1 && skyDestBlend == 1)
        skyAlpha_1 |= SKY_FIXED_ALPHA;
    SET_GS(GS_ALPHA_1, skyAlpha_1);
    return TRUE;
}

/* Apply a standard render state and submit any affected GS registers. */
RwBool _rwSkySetRenderState(RwRenderState state, void *value)
{
    RwUInt32 mode = (RwUInt32)value;
    switch (state) {
    case rwRENDERSTATETEXTURERASTER:
        skyTextureRaster = value;
        skyAlphaTex = FALSE;
        if (skyTextureRaster) {
            RwInt32 format;
            skyPrim_State |= PRIM_TEXTURE;
            skyTexCacheAccessRaster(skyTextureRaster, FALSE);
            format = RASTER_FORMAT(skyTextureRaster) & rwRASTERFORMATPIXELFORMATMASK;
            if (format == rwRASTERFORMAT1555 || format == rwRASTERFORMAT8888)
                skyAlphaTex = TRUE;
        } else
            skyPrim_State &= ~PRIM_TEXTURE;
        updateAlpha();
        if (skyAlphaTex) {
            if (!(skyTest_1 & 1)) {
                skyTest_1 |= 1;
                SET_GS(GS_TEST_1, skyTest_1);
            }
        } else if (skyTest_1 & 1) {
            skyTest_1 &= ~1;
            SET_GS(GS_TEST_1, skyTest_1);
        }
        break;
    case rwRENDERSTATETEXTUREADDRESS:
        switch (mode) {
        case rwTEXTUREADDRESSWRAP: skyClamp_1 = 0; break;
        case rwTEXTUREADDRESSCLAMP: skyClamp_1 = 5; break;
        case rwTEXTUREADDRESSMIRROR:
        default: return FALSE;
        }
        SET_GS(GS_CLAMP_1, skyClamp_1);
        break;
    case rwRENDERSTATETEXTUREADDRESSU:
        switch (mode) {
        case rwTEXTUREADDRESSWRAP: skyClamp_1 &= ~3; break;
        case rwTEXTUREADDRESSCLAMP: skyClamp_1 |= 1; break;
        case rwTEXTUREADDRESSMIRROR:
        default: return FALSE;
        }
        SET_GS(GS_CLAMP_1, skyClamp_1);
        break;
    case rwRENDERSTATETEXTUREADDRESSV:
        switch (mode) {
        case rwTEXTUREADDRESSWRAP: skyClamp_1 &= ~12; break;
        case rwTEXTUREADDRESSCLAMP: skyClamp_1 |= 4; break;
        case rwTEXTUREADDRESSMIRROR:
        default: return FALSE;
        }
        SET_GS(GS_CLAMP_1, skyClamp_1);
        break;
    case rwRENDERSTATETEXTUREPERSPECTIVE:
        if (!mode) return FALSE;
        skyPrim_State &= ~PRIM_FIXED_UV;
        break;
    case rwRENDERSTATEZTESTENABLE:
        if (mode) skyTest_1 = (skyTest_1 & ~GS_Z_TEST) | GS_Z_GEQUAL;
        else skyTest_1 = (skyTest_1 & ~GS_Z_TEST) | GS_Z_ALWAYS;
        SET_GS(GS_TEST_1, skyTest_1);
        break;
    case rwRENDERSTATESHADEMODE:
        if (mode == rwSHADEMODEFLAT) skyPrim_State &= ~PRIM_GOURAUD;
        else if (mode == rwSHADEMODEGOURAUD) skyPrim_State |= PRIM_GOURAUD;
        else return FALSE;
        break;
    case rwRENDERSTATEZWRITEENABLE:
        if (mode) {
            skyZbuf_1 &= ~GS_ZMASK;
            if (!(skyTest_1 & 0x10000))
                skyTest_1 = (skyTest_1 & ~GS_Z_TEST) | GS_Z_ALWAYS;
        } else
            skyZbuf_1 |= GS_ZMASK;
        sweOpenLocalPkt(SWE_VIF1, -3);
        SKY_GIF(2);
        SKY_WRITE(skyZbuf_1, GS_ZBUF_1);
        SKY_WRITE(skyTest_1, GS_TEST_1);
        break;
    case rwRENDERSTATETEXTUREFILTER:
        switch (mode) {
        case rwFILTERNEAREST: skyTex1_1 &= ~GS_FILTER_MASK; break;
        case rwFILTERLINEAR: skyTex1_1 = (skyTex1_1 & ~GS_FILTER_MASK) | 0x60; break;
        case rwFILTERMIPNEAREST: skyTex1_1 = (skyTex1_1 & ~GS_FILTER_MASK) | 0x80; break;
        case rwFILTERMIPLINEAR: skyTex1_1 = (skyTex1_1 & ~GS_FILTER_MASK) | 0x120; break;
        case rwFILTERLINEARMIPNEAREST: skyTex1_1 = (skyTex1_1 & ~GS_FILTER_MASK) | 0xc0; break;
        case rwFILTERLINEARMIPLINEAR: skyTex1_1 = (skyTex1_1 & ~GS_FILTER_MASK) | 0x160; break;
        default: return FALSE;
        }
        SET_GS(GS_TEX1_1, skyTex1_1);
        break;
    case rwRENDERSTATESRCBLEND: return setBlend(&skySrcBlend, mode);
    case rwRENDERSTATEDESTBLEND: return setBlend(&skyDestBlend, mode);
    case rwRENDERSTATEVERTEXALPHAENABLE:
        skyVertexAlpha = mode != 0;
        updateAlpha();
        break;
    case rwRENDERSTATEFOGENABLE:
        if (mode) {
            skyPrim_State |= PRIM_FOG;
            skyTransType |= 1;
        } else {
            skyPrim_State &= ~PRIM_FOG;
            skyTransType &= ~1;
        }
        break;
    case rwRENDERSTATEFOGCOLOR:
        sweOpenLocalPkt(SWE_VIF1, -2);
        skyFogcol = ((mode >> 16) & 255) | (mode & 0xff00) | ((mode & 255) << 16);
        SKY_GIF(1);
        SKY_WRITE(skyFogcol, GS_FOGCOL);
        break;
    case rwRENDERSTATEFOGTYPE:
        if (mode != rwFOGTYPELINEAR) return FALSE;
        fogTable = &skyLinearFog;
        break;
    case rwRENDERSTATEALPHAPRIMITIVEBUFFER:
        if (mode) return FALSE;
        break;
    default: return FALSE;
    }
    return TRUE;
}

/* Verify the cached ALPHA equation before decoding a blend factor. */
static inline RwBool getBlend(RwUInt32 index, RwInt32 *value)
{
    RwInt64 equation;
    if (skyAlpha_1 < 0) return FALSE;
    equation = skyBlendStates[skyDestBlend][skySrcBlend];
    if (skySrcBlend == 1 && skyDestBlend == 1) {
        if (skyAlpha_1 != (equation | SKY_FIXED_ALPHA)) return FALSE;
    } else if (skyAlpha_1 != equation)
        return FALSE;
    switch (index) {
    case 0: *value = rwBLENDZERO; break;
    case 1: *value = rwBLENDONE; break;
    case 2: *value = rwBLENDSRCALPHA; break;
    case 3: *value = rwBLENDINVSRCALPHA; break;
    case 4: *value = rwBLENDDESTALPHA; break;
    case 5: *value = rwBLENDINVDESTALPHA; break;
    default: return FALSE;
    }
    return TRUE;
}

/* Decode the cached primitive, texture, blend and fog registers. */
static RwBool SkyGetRenderState(RwRenderState state, void *output)
{
    RwInt32 *value = output;
    switch (state) {
    case rwRENDERSTATETEXTURERASTER: *(RwRaster **)output = skyTextureRaster; break;
    case rwRENDERSTATETEXTUREADDRESS:
        if ((skyClamp_1 & 3) != (skyClamp_1 & 12))
            *value = rwTEXTUREADDRESSNATEXTUREADDRESS;
        else
            *value = (skyClamp_1 & 3) ? rwTEXTUREADDRESSCLAMP : rwTEXTUREADDRESSWRAP;
        break;
    case rwRENDERSTATETEXTUREADDRESSU:
        *value = (skyClamp_1 & 3) ? rwTEXTUREADDRESSCLAMP : rwTEXTUREADDRESSWRAP;
        break;
    case rwRENDERSTATETEXTUREADDRESSV:
        *value = (skyClamp_1 & 12) ? rwTEXTUREADDRESSCLAMP : rwTEXTUREADDRESSWRAP;
        break;
    case rwRENDERSTATETEXTUREPERSPECTIVE: *value = !(skyPrim_State & PRIM_FIXED_UV); break;
    case rwRENDERSTATEZTESTENABLE: *value = (skyTest_1 & 0x60000) == 0x40000; break;
    case rwRENDERSTATESHADEMODE:
        *value = (skyPrim_State & PRIM_GOURAUD) ? rwSHADEMODEGOURAUD : rwSHADEMODEFLAT;
        break;
    case rwRENDERSTATEZWRITEENABLE: *value = !((skyZbuf_1 >> 32) & 1); break;
    case rwRENDERSTATETEXTUREFILTER:
        switch (skyTex1_1 & GS_FILTER_MASK) {
        case 0: *value = rwFILTERNEAREST; break;
        case 0x60: *value = rwFILTERLINEAR; break;
        case 0x80: *value = rwFILTERMIPNEAREST; break;
        case 0x120: *value = rwFILTERMIPLINEAR; break;
        case 0xc0: *value = rwFILTERLINEARMIPNEAREST; break;
        case 0x160: *value = rwFILTERLINEARMIPLINEAR; break;
        default: return FALSE;
        }
        break;
    case rwRENDERSTATESRCBLEND: return getBlend(skySrcBlend, value);
    case rwRENDERSTATEDESTBLEND: return getBlend(skyDestBlend, value);
    case rwRENDERSTATEVERTEXALPHAENABLE: *value = skyVertexAlpha; break;
    case rwRENDERSTATEFOGENABLE: *value = (skyPrim_State >> 5) & 1; break;
    case rwRENDERSTATEFOGCOLOR:
        *value = ((skyFogcol & 255) << 16) | (skyFogcol & 0xff00) |
                 ((skyFogcol >> 16) & 255) | 0xff000000;
        break;
    case rwRENDERSTATEFOGTYPE:
        if (fogTable == &skyLinearFog) *value = rwFOGTYPELINEAR;
        else if (fogTable == &skyExpFog) *value = rwFOGTYPEEXPONENTIAL;
        else if (fogTable == &skyExp2Fog) *value = rwFOGTYPEEXPONENTIAL2;
        else *value = rwFOGTYPENAFOGTYPE;
        break;
    case rwRENDERSTATEFOGTABLE:
        if (fogTable != &skyMungedUserFog) return FALSE;
        *(RwUInt8 **)output = skyUserFog;
        break;
    case rwRENDERSTATEALPHAPRIMITIVEBUFFER: *value = skyBufferAlphaPolys; break;
    default: return FALSE;
    }
    return TRUE;
}

/* Set the GS dither matrix, blend equation, alpha test or fog distance. */
RwBool RpSkyRenderStateSet(RpSkyRenderState state, void *value)
{
    RwUInt32 bits = (RwUInt32)value;
    RwUInt64 matrix;
    SkyStateValue plane;
    switch (state) {
    case rpSKYRENDERSTATEDITHER:
        if (videoModes[currentMode].depth == 32 || !engineStarted)
            return FALSE;
        if (!sweOpenLocalPkt(SWE_VIF1, -2))
            return FALSE;
        SKY_GIF(1);
        if (!bits) {
            skyDitherState = 0;
            matrix = 0;
        } else if (bits == 0x55555555) {
            skyDitherState = bits;
            matrix = 0x1212303012123030ULL;
        } else {
            skyDitherState = 1;
            matrix = SKY_DITHER;
        }
        SKY_WRITE(matrix, GS_DIMX);
        break;
    case rpSKYRENDERSTATEALPHA_1:
        if (!sweOpenLocalPkt(SWE_VIF1, -2))
            return FALSE;
        SKY_GIF(1);
        skyAlpha_1 = (bits & 0xff) | ((RwUInt64)(bits & 0xff000000) << 8);
        SKY_WRITE(skyAlpha_1, GS_ALPHA_1);
        break;
    case rpSKYRENDERSTATEATEST_1:
        if (!sweOpenLocalPkt(SWE_VIF1, -2))
            return FALSE;
        SKY_GIF(1);
        skyTest_1 = (skyTest_1 & ~0xffffLL) | (bits & 0xffff);
        SKY_WRITE(skyTest_1, GS_TEST_1);
        break;
    case rpSKYRENDERSTATEFARFOGPLANE:
        plane.bits = bits;
        useFarClip = FALSE;
        farFogPlane = plane.real;
        break;
    default:
        return FALSE;
    }
    return TRUE;
}

/* Select the screen back buffer or translate the camera texture's TEX0 to FRAME. */
static inline RwBool cameraFrame(RwRaster *raster)
{
    if (RASTER_TYPE(raster) == rwRASTERTYPECAMERATEXTURE) {
        SkyRasterData *ext = SKYRASTER(raster);
        RwUInt32 tex;
        if (!ext->flags) return FALSE;
        tex = ext->tex0Lo;
        skyFrame_1 = ((tex >> 5) & 0x1ff) | ((tex << 2) & 0x3f0000) | ((tex << 4) & 0x2f000000);
    } else if (skyFrameBit & 1)
        skyFrame_1 = db.buffer[0].draw.frame;
    else
        skyFrame_1 = db.buffer[1].draw.frame;
    return TRUE;
}

#define VEC_SUB(d,a,b) do { (d).x = (a).x - (b).x; (d).y = (a).y - (b).y; (d).z = (a).z - (b).z; } while (0)
#define VEC_ADD(d,a,b) do { (d).x = (a).x + (b).x; (d).y = (a).y + (b).y; (d).z = (a).z + (b).z; } while (0)
#define VEC_SCALE(v,s) do { (v).x *= (s); (v).y *= (s); (v).z *= (s); } while (0)
#define GS_CLIP_LIMIT 2047.93738f

/* Extend a four-corner frustum face to the GS guard band. */
static inline void expandCorners(RwV3d *out, const RwV3d *in, RwReal x, RwReal y)
{
    RwV3d vertical, horizontal, sum, diff;
    VEC_SUB(vertical, in[1], in[2]);
    VEC_SUB(horizontal, in[3], in[2]);
    VEC_SCALE(vertical, y);
    VEC_SCALE(horizontal, x);
    VEC_ADD(sum, vertical, horizontal);
    VEC_SUB(diff, vertical, horizontal);
    VEC_ADD(out[0], in[0], sum);
    VEC_ADD(out[1], in[1], diff);
    VEC_SUB(out[2], in[2], sum);
    VEC_SUB(out[3], in[3], diff);
}

/* Select the bounding-box corner from the sign of one plane component. */
static inline RwUInt8 closestSide(RwReal component)
{
    SkyStateValue value;
    value.real = component;
    return ((RwInt32)value.bits >> 31) + 1;
}

/* Construct an inward-facing clipping plane from two edges and a point. */
static inline void makePlane(RwFrustumPlane *p, const RwV3d *a, const RwV3d *b, const RwV3d *point)
{
    RwV3d *n = &p->plane.normal;
    n->x = a->y * b->z - a->z * b->y;
    n->y = a->z * b->x - a->x * b->z;
    n->z = a->x * b->y - a->y * b->x;
    _rwV3dNormalize(n, n);
    p->plane.distance = point->x * n->x + point->y * n->y + point->z * n->z;
    p->closestX = closestSide(n->x);
    p->closestY = closestSide(n->y);
    p->closestZ = closestSide(n->z);
}

/* Install camera registers and compute the expanded frustum for the Sky pipeline. */
static RwBool SkyCameraBeginUpdate(void *out, RwCamera *camera, RwInt32 flags)
{
    SkyCameraData *ext = SKYCAMERA(camera);
    RwRaster *frame;
    RwUInt64 xy, scissor;
    RwReal x, y;
    RwV3d along, across;
    RwFrustumPlane *planes = ext->planes;
    if (!skyRenderTimeInProgress) {
        skyRenderTime -= _sweReadTimer();
        skyRenderTimeInProgress = TRUE;
    }
    if (!cameraFrame(camera->frameBuffer))
        return FALSE;
    _sweGarbageCollectChain();
    sweOpenLocalPkt(SWE_VIF1, -7);
    SKY_GIF(6);
    frame = camera->frameBuffer;
    if (RASTER_TYPE(frame) == rwRASTERTYPECAMERATEXTURE) {
        RwInt32 left = GS_CENTER - (frame->width >> 1);
        RwInt32 top = GS_CENTER - (frame->height >> 1);
        skyXyoffset_1 = (((RwInt64)(frame->nOffsetX & 0xfff) + left) << 4) |
                        (((RwInt64)(frame->nOffsetY & 0xfff) + top) << 36);
    } else {
        xy = ((skyXOff + (frame->nOffsetX & 0xfff)) << 4) |
             ((skyYOff + (frame->nOffsetY & 0xfff)) << 36);
        skyXyoffset_1 = skyFieldOffset(xy);
    }
    SKY_WRITE(skyXyoffset_1, GS_XYOFFSET_1);
    SKY_WRITE(skyXyoffset_1, GS_XYOFFSET_2);
    frame = camera->frameBuffer;
    scissor = (frame->nOffsetX & 0x7ff) | ((frame->width + frame->nOffsetX - 1) << 16)
            | ((RwUInt64)(frame->nOffsetY & 0x7ff) << 32)
            | (((RwUInt64)(frame->height + frame->nOffsetY) - 1) << 48);
    SKY_WRITE(scissor, GS_SCISSOR_1);
    SKY_WRITE(scissor, GS_SCISSOR_2);
    SKY_WRITE(skyFrame_1, GS_FRAME_1);
    SKY_WRITE(skyFrame_1, GS_FRAME_2);
    _rwSkyPipeSetupForCamera(camera);
    x = (GS_CLIP_LIMIT / (camera->frameBuffer->width >> 1) - 1.0f) / 2.0f;
    y = (GS_CLIP_LIMIT / (camera->frameBuffer->height >> 1) - 1.0f) / 2.0f;
    expandCorners(ext->corners, camera->frustumCorners, x, y);
    expandCorners(ext->corners + 4, camera->frustumCorners + 4, x, y);
    planes[0] = camera->frustumPlanes[0];
    planes[1] = camera->frustumPlanes[1];
    VEC_SUB(along, ext->corners[1], ext->corners[5]);
    VEC_SUB(across, ext->corners[6], ext->corners[5]);
    makePlane(&planes[2], &along, &across, &ext->corners[1]);
    VEC_SUB(across, ext->corners[4], ext->corners[5]);
    makePlane(&planes[3], &across, &along, &ext->corners[1]);
    VEC_SUB(along, ext->corners[3], ext->corners[7]);
    VEC_SUB(across, ext->corners[4], ext->corners[7]);
    makePlane(&planes[4], &along, &across, &ext->corners[3]);
    VEC_SUB(across, ext->corners[6], ext->corners[7]);
    makePlane(&planes[5], &across, &along, &ext->corners[3]);
    return TRUE;
}

/* Mask off unrequested buffers and draw a clear sprite over the camera viewport. */
static RwBool SkyCameraClear(RwCamera *camera, RwRGBA *color, RwInt32 flags)
{
    RwRaster *frame;
    RwUInt64 xy;
    RwUInt32 rgba;
    if (!cameraFrame(camera->frameBuffer))
        return FALSE;
    sweOpenLocalPkt(SWE_VIF1, -14);
    SKY_GIF(13);
    if (flags & rwCAMERACLEARIMAGE)
        SKY_WRITE(skyFrame_1 & ~GS_FBMASK, GS_FRAME_1);
    else
        SKY_WRITE(skyFrame_1 | GS_FBMASK, GS_FRAME_1);
    if (flags & rwCAMERACLEARZ)
        SKY_WRITE(skyZbuf_1 & ~GS_ZMASK, GS_ZBUF_1);
    else
        SKY_WRITE(skyZbuf_1 | GS_ZMASK, GS_ZBUF_1);
    SKY_WRITE((skyTest_1 & ~0x54001) | GS_Z_ALWAYS, GS_TEST_1);
    SKY_WRITE(0, GS_XYOFFSET_1);
    SKY_WRITE(GS_FULL_SCISSOR, GS_SCISSOR_1);
    SKY_WRITE(6, GS_PRIM);
    frame = camera->frameBuffer;
    SKY_WRITE(GS_XY(frame->nOffsetX, frame->nOffsetY), GS_XYZ2);
    if (flags & rwCAMERACLEARIMAGE)
        rgba = ((RwUInt32)(RwInt32)(color->alpha * 0.502f) << 24) | (color->blue << 16) |
               (color->green << 8) | color->red;
    else
        rgba = 0;
    SKY_WRITE(rgba, GS_RGBAQ);
    frame = camera->frameBuffer;
    SKY_WRITE(GS_XY(frame->width + frame->nOffsetX, frame->height + frame->nOffsetY), GS_XYZ2);
    SKY_WRITE(skyFrame_1, GS_FRAME_1);
    SKY_WRITE(skyZbuf_1, GS_ZBUF_1);
    xy = skyFieldOffset(skyXyoffset_1 & ~GS_HALF_Y);
    SKY_WRITE(xy, GS_XYOFFSET_1);
    SKY_WRITE(xy, GS_XYOFFSET_2);
    return TRUE;
}

#define FORMAT_ERROR(code) do { RW_ERROR((code)); return FALSE; } while (0)
#define REQUIRE_DEPTH(d) do { \
    if (raster->depth && raster->depth != (d)) FORMAT_ERROR(E_RW_INVRASTERDEPTH); \
    raster->depth = (d); \
} while (0)

/* Validate the format flags and supply the type's default depth and format. */
static RwBool SkyGetRasterFormat(void *out, RwRaster *raster, RwInt32 flags)
{
    RwInt32 mip = flags & SKY_MIP_FLAGS;
    RwInt32 pal = flags & SKY_PAL;
    RwInt32 format = flags & rwRASTERFORMATPIXELFORMATMASK;
    raster->cType = flags & rwRASTERTYPEMASK;
    raster->cFlags = flags & (0xff & ~rwRASTERTYPEMASK);
    switch (raster->cType) {
    case rwRASTERTYPENORMAL:
    case rwRASTERTYPECAMERATEXTURE:
        if (pal || mip) FORMAT_ERROR(E_RW_INVRASTERFORMAT);
        /* fall through */
    case rwRASTERTYPETEXTURE:
        if (!format) {
            switch (raster->depth) {
            case 4: format = rwRASTERFORMATPAL4 | rwRASTERFORMAT1555; break;
            case 8: format = rwRASTERFORMATPAL8 | rwRASTERFORMAT1555; break;
            case 24: format = rwRASTERFORMAT888; break;
            case 32: format = rwRASTERFORMAT8888; break;
            default: format = rwRASTERFORMAT1555; break;
            }
        }
        raster->cFormat = (format | mip | pal) >> 8;
        switch (pal) {
        case 0:
            switch (format) {
            case rwRASTERFORMAT1555: REQUIRE_DEPTH(16); break;
            case rwRASTERFORMAT888: REQUIRE_DEPTH(24); break;
            case rwRASTERFORMAT8888: REQUIRE_DEPTH(32); break;
            default: FORMAT_ERROR(E_RW_INVRASTERFORMAT);
            }
            break;
        case rwRASTERFORMATPAL4:
            REQUIRE_DEPTH(4);
            if (format != rwRASTERFORMAT1555 && format != rwRASTERFORMAT8888)
                FORMAT_ERROR(E_RW_INVRASTERFORMAT);
            break;
        case rwRASTERFORMATPAL8:
            REQUIRE_DEPTH(8);
            if (format != rwRASTERFORMAT1555 && format != rwRASTERFORMAT8888)
                FORMAT_ERROR(E_RW_INVRASTERFORMAT);
            break;
        default: FORMAT_ERROR(E_RW_INVRASTERFORMAT);
        }
        break;
    case rwRASTERTYPECAMERA:
        if (mip || pal) FORMAT_ERROR(E_RW_INVRASTERFORMAT);
        REQUIRE_DEPTH(videoModes[currentMode].depth);
        if (format && format != currentCameraFormat) FORMAT_ERROR(E_RW_INVRASTERFORMAT);
        raster->cFormat = currentCameraFormat >> 8;
        break;
    case rwRASTERTYPEZBUFFER:
        if (mip || pal) FORMAT_ERROR(E_RW_INVRASTERFORMAT);
        REQUIRE_DEPTH(zBufferDepth);
        if (format && (zBufferDepth == 16 ? format != rwRASTERFORMAT16 : format != rwRASTERFORMAT32))
            FORMAT_ERROR(E_RW_INVRASTERFORMAT);
        format = zBufferDepth == 16 ? rwRASTERFORMAT16 : rwRASTERFORMAT32;
        raster->cFormat = format >> 8;
        break;
    default: return FALSE;
    }
    return TRUE;
}

#define BLOCK32(n) (((n) & ~30) | (((n) & 2) << 1) | (((n) & 4) << 2) | \
                    (((n) & 8) >> 2) | (((n) & 16) >> 1))
#define BLOCK16(n) (((n) & ~31) | (((n) & 1) << 1) | (((n) & 2) << 2) | \
                    (((n) & 4) >> 2) | (((n) & 8) >> 1) | ((n) & 16))
#define BLOCK16S(n) (((n) & ~31) | (((n) & 1) << 1) | (((n) & 2) << 3) | \
                     (((n) & 4) >> 2) | ((n) & 8) | (((n) & 16) >> 2))
#define SWIZZLE_BLOCK(psm,n,out) do { \
    switch (psm) { \
    case PSMCT32: case PSMCT24: case PSMT8: case PSMT8H: case PSMT4HL: case PSMT4HH: \
        (out) = (RwInt32)BLOCK32(n); break; \
    case PSMCT16: case PSMT4: (out) = (RwInt32)BLOCK16(n); break; \
    case PSMCT16S: (out) = (RwInt32)BLOCK16S(n); break; \
    case PSMZ32: case PSMZ24: (out) = (RwInt32)(BLOCK32(n) ^ 24); break; \
    case PSMZ16: (out) = (RwInt32)(BLOCK16(n) ^ 24); break; \
    case PSMZ16S: (out) = (RwInt32)(BLOCK16S(n) ^ 24); break; \
    default: (out) = (RwInt32)(n); break; \
    } \
} while (0)
#define MAX_DIM(a,b) ((a) > (b) ? (a) : (b))

/* Pack smaller mip levels into free strips of GS pages, then swizzle block numbers. */
static void calcOffsets(RwUInt32 width, RwUInt32 height, RwUInt32 format,
                        RwUInt64 *offsets, RwUInt32 *size, RwUInt32 *clut)
{
    RwUInt32 pitch[8], rows[8], base[8], freeH[8], freeW[8], freeBase[8];
    RwUInt32 pageW, pageH, blockW, blockH, x = 0, y = 0, palette = 0;
    RwInt32 i, levels = 1, spaces = 0, last;
    RwInt32 minSize = width < height ? width : height;
    RwBool stacked = FALSE;
    switch (format) {
    case PSMCT32: case PSMCT24: case PSMT8H: case PSMT4HL: case PSMT4HH:
    case PSMZ32: case PSMZ24:
        blockW = 8; blockH = 8; pageW = 64; pageH = 32; break;
    case PSMT8:
        blockW = 16; blockH = 16; pageW = 128; pageH = 64; break;
    case PSMT4:
        blockW = 32; blockH = 16; pageW = pageH = 128; break;
    default:
        blockW = 16; blockH = 8; pageW = pageH = 64; break;
    }
    while (minSize > 8 && levels < skyMaxMipLevels) {
        minSize >>= 1;
        levels++;
    }
    offsets[0] = 0;
    pitch[0] = SKY_PAGES(width, pageW) * (pageW >> 6);
    rows[0] = SKY_PAGES(height, pageH);
    base[0] = 0;
    for (i = 1; i < levels; i++) {
        RwUInt32 w = MAX_DIM(width, blockW), h = MAX_DIM(height, blockH);
        RwUInt32 across = SKY_PAGES(width, blockW);
        RwUInt32 down = SKY_PAGES(height, blockH) * (pageW / blockW);
        if (width >= pageW && height >= pageH) {
            offsets[i] = offsets[i - 1] + (width / blockW) * (height / blockH);
            x = y = 0;
            width >>= 1;
            height >>= 1;
            pitch[i] = SKY_PAGES(width, pageW) * (pageW >> 6);
            rows[i] = SKY_PAGES(height, pageH);
            base[i] = offsets[i];
            continue;
        }
        pitch[i] = pitch[i - 1];
        rows[i] = rows[i - 1];
        base[i] = base[i - 1];
        if (width >= pageW) {
            if (y + h < pageH) {
                y += h;
                offsets[i] = offsets[i - 1] + down * (pitch[i] / (pageW >> 6));
            } else {
                x += w;
                offsets[i] = offsets[i - 1] + across;
            }
        } else if (x + w < (height >= pageH ? pageW : pitch[i] * 64)) {
            freeH[spaces] = h;
            freeW[spaces] = w;
            freeBase[spaces++] = offsets[i - 1] + down;
            x += w;
            offsets[i] = offsets[i - 1] + across;
        } else if (height >= pageH && !spaces) {
            y += h;
            offsets[i] = offsets[i - 1] + down;
        } else if (height < pageH && y + h < rows[i] * pageH && !stacked) {
            y += height;
            stacked = TRUE;
            offsets[i] = offsets[i - 1] + down;
        } else {
            RwInt32 slot = spaces - 1;
            width >>= 1;
            height >>= 1;
            w = MAX_DIM(width, blockW);
            h = MAX_DIM(height, blockH);
            offsets[i] = freeBase[slot];
            if (w < freeW[slot]) {
                freeBase[slot] += SKY_PAGES(width, blockW);
                freeW[slot] -= w;
            } else if (h < freeH[slot]) {
                freeBase[slot] += SKY_PAGES(height, blockH) * (pageW / blockW);
                freeH[slot] -= h;
            } else
                spaces--;
            stacked = TRUE;
            continue;
        }
        width >>= 1;
        height >>= 1;
    }
    last = levels - 1;
    if (pitch[last] * 64 == width && rows[last] * pageH == height) {
        if (format == PSMT8 || format == PSMT4)
            palette = base[last] + (width / blockW) * height / blockH;
    } else if (format == PSMT8) {
        RwUInt32 pages = pitch[last] * 64 / pageW;
        palette = base[last] + pages * rows[last] * SKY_PAGE_BLOCKS - pages * (pageW / blockW) - 2;
    } else if (format == PSMT4) {
        palette = base[last] + (pitch[last] * 64 / pageW) * rows[last] * SKY_PAGE_BLOCKS - 1;
    }
    for (i = 0; i < levels; i++)
        SWIZZLE_BLOCK(format, offsets[i], offsets[i]);
    SWIZZLE_BLOCK(format, palette, *clut);
    *size = (base[last] + (pitch[last] * 64 / blockW) * (rows[last] * pageH / blockH)) * SKY_BLOCK_WORDS;
}

#define FRAME_AREA(r) ((((r)->width + 63) >> 6) * (r)->height)
#define MIP_PAIR(n) ((offset[n] & 0x3fff) | (pitch[n] << 14))
#define MIP_REG(n) (MIP_PAIR(n) | (MIP_PAIR((n)+1) << 20) | (MIP_PAIR((n)+2) << 40))

/* Configure GS storage, mipmap and palette offsets and allocate CPU-side pixels. */
static RwBool SkyRasterCreate(void *out, RwRaster *raster, RwInt32 flags)
{
    static const RwUInt32 rasterPageWidths[32] = {
        128,128,128,128,128,128,128,128, 64,64,64,64,64,64,64,64,
        64,64,64,64,64,64,64,64, 64,64,64,64,64,64,64,64
    };
    static const RwUInt32 rasterPageHeights[32] = {
        128,128,128,128,64,64,64,64, 64,64,64,64,64,64,64,64,
        32,32,32,32,32,32,32,32, 32,32,32,32,32,32,32,32
    };
    static const RwUInt32 PSCMT3224BlockOffsets[8] = {0,2,2,8,8,10,10,32};
    static const RwUInt32 PSCMT16BlockOffsets[8] = {0,1,4,5,16,17,20,21};
    static const RwUInt32 PSCMT16SBlockOffsets[8] = {0,1,8,9,4,5,12,13};
    static const RwUInt32 PSMT8BlockOffsets[8] = {0,2,2,8,8,10,10,32};
    static const RwUInt32 PSMT4BlockOffsets[8] = {0,1,4,5,16,17,20,21};
    SkyRasterData *ext = SKYRASTER(raster);
    RwUInt32 pageW, pageH, i;
    if (!SkyGetRasterFormat(out, raster, flags))
        return FALSE;
    raster->cpPixels = raster->palette = NULL;
    ext->flags = ext->mipLevels = ext->uploadFlags = 0;
    ext->palettePacket = NULL;
    for (i = 0; i < SKY_MIP_COUNT; i++)
        ext->mipPacket[i] = NULL;
    ext->cacheFlags = 0;
    if (!raster->width || !raster->height) {
        raster->stride = 0;
        raster->cFlags = rwRASTERDONTALLOCATE;
    } else switch (raster->cType) {
    case rwRASTERTYPECAMERATEXTURE:
        if (RASTER_FORMAT(raster) & SKY_PAL) FORMAT_ERROR(E_RW_INVRASTERFORMAT);
        if (RASTER_FORMAT(raster) & SKY_MIP_FLAGS) FORMAT_ERROR(E_RW_INVRASTERFORMAT);
        if (FRAME_AREA(raster) > FRAME_AREA(&videoModes[currentMode])) FORMAT_ERROR(E_RW_INVRASTERFORMAT);
        /* fall through */
    case rwRASTERTYPETEXTURE: {
        RwInt32 tw, th, format;
        RwUInt32 palWidth, palHeight, palBytes, clutPageW, clutPageH, psm;
        pageW = rasterPageWidths[raster->depth - 1];
        pageH = rasterPageHeights[raster->depth - 1];
        tw = _rwSkyFindMSB(raster->width);
        tw += (1 << tw) < raster->width;
        th = _rwSkyFindMSB(raster->height);
        th += (1 << th) < raster->height;
        ext->tex0Lo = ((MAX_DIM(pageW, raster->width) >> 6) << 14) | ((tw & 15) << 26) | (th << 30);
        ext->tex0Hi = (th & 15) >> 2;
        ext->mipmapKL = skyDefaultMipmapKL;
        ext->mipLevels = 1;
        format = RASTER_FORMAT(raster) & rwRASTERFORMATPIXELFORMATMASK;
        switch (RASTER_FORMAT(raster) & SKY_PAL) {
        case 0:
            palWidth = palHeight = palBytes = clutPageW = clutPageH = 0;
            switch (format) {
            case rwRASTERFORMAT1555:
                ext->tex0Lo |= PSMCT16S << 20;
                ext->tex0Hi |= SKY_USE_ALPHA;
                break;
            case rwRASTERFORMAT888: ext->tex0Lo |= PSMCT24 << 20; break;
            case rwRASTERFORMAT8888: ext->tex0Hi |= SKY_USE_ALPHA; break;
            default: FORMAT_ERROR(E_RW_INVRASTERFORMAT);
            }
            break;
        case rwRASTERFORMATPAL4:
        case rwRASTERFORMATPAL8:
            if (RASTER_FORMAT(raster) & rwRASTERFORMATPAL4) {
                ext->tex0Lo |= PSMT4 << 20;
                palWidth = 8;
                palHeight = 2;
            } else {
                ext->tex0Lo |= PSMT8 << 20;
                palWidth = palHeight = 16;
            }
            ext->tex0Hi |= SKY_CLUT_LOAD | SKY_USE_ALPHA;
            clutPageW = 64;
            if (format == rwRASTERFORMAT1555) {
                ext->tex0Hi |= SKY_CLUT16;
                palBytes = 2;
                clutPageH = 64;
            } else if (format == rwRASTERFORMAT8888) {
                palBytes = 4;
                clutPageH = 32;
            } else FORMAT_ERROR(E_RW_INVRASTERFORMAT);
            break;
        default: FORMAT_ERROR(E_RW_INVRASTERFORMAT);
        }
        raster->stride = (raster->depth * raster->width) >> 3;
        psm = (ext->tex0Lo >> 20) & 63;
        if (RASTER_FORMAT(raster) & rwRASTERFORMATMIPMAP) {
            RwUInt64 offset[7] = {0}, pitch[7] = {1,1,1,1,1,1,1};
            RwUInt64 reg1, reg2, prevPitch;
            RwUInt32 words = 0, clut, bytes = 0, prevBase = 0;
            RwUInt32 w = raster->width, h = raster->height;
            prevPitch = MAX_DIM(w, pageW) >> 6;
            for (i = 0; w && h && i < skyMaxMipLevels; i++, w >>= 1, h >>= 1) {
                RwUInt32 n, page, stride;
                if (raster->width >= 8 && raster->height >= 8 && (w < 8 || h < 8))
                    break;
                bytes += ALIGN_UP((raster->depth * w * h) >> 3, 15);
                pitch[i] = MAX_DIM(w, pageW) >> 6;
                stride = (raster->depth * (pitch[i] << 6)) >> 3;
                if (pitch[i] != prevPitch) {
                    RwUInt32 pages = SKY_PAGES(raster->width >> (i - 1), pageW) *
                                     SKY_PAGES(raster->height >> (i - 1), pageH);
                    words = (prevBase + pages * SKY_PAGE_WORDS) & ~(SKY_PAGE_WORDS - 1);
                }
                prevPitch = pitch[i];
                words = ALIGN_UP(words, SKY_BLOCK_WORDS - 1);
                n = (words & (SKY_PAGE_WORDS - 1)) >> 8;
                page = (words / SKY_PAGE_WORDS) * SKY_PAGE_BLOCKS;
                switch (psm) {
                case PSMCT32: case PSMCT24: offset[i] = page + PSCMT3224BlockOffsets[n]; break;
                case PSMCT16: offset[i] = page + PSCMT16BlockOffsets[n]; break;
                case PSMCT16S: offset[i] = page + PSCMT16SBlockOffsets[n]; break;
                case PSMT8: offset[i] = page + PSMT8BlockOffsets[n]; break;
                case PSMT4: offset[i] = page + PSMT4BlockOffsets[n]; break;
                }
                prevBase = words;
                words = ALIGN_UP(words + ((stride * h) >> 2), SKY_BLOCK_WORDS - 1);
            }
            calcOffsets(raster->width, raster->height, psm, offset, &words, &clut);
            reg1 = MIP_REG(1);
            reg2 = MIP_REG(4);
            ext->tex1 = (i - 1) << 2;
            ext->miptbp1Lo = reg1;
            ext->miptbp1Hi = reg1 >> 32;
            ext->miptbp2Lo = reg2;
            ext->miptbp2Hi = reg2 >> 32;
            ext->pixelSize = bytes;
            ext->paletteSize = palWidth * palHeight * palBytes;
            ext->totalSize = words;
            ext->clutOffset = ext->paletteSize ? clut : 0;
            if (ext->paletteSize && clut * SKY_BLOCK_WORDS == words)
                ext->totalSize += SKY_PAGE_WORDS;
        } else {
            RwUInt32 pagesX, pagesY;
            ext->miptbp1Hi = ext->miptbp2Hi = SKY_MIP_BASE_HI;
            ext->miptbp1Lo = ext->miptbp2Lo = SKY_MIP_BASE_LO;
            ext->tex1 = 0;
            ext->pixelSize = ALIGN_UP(raster->height * raster->stride, 15);
            ext->paletteSize = palWidth * palHeight * palBytes;
            pagesX = SKY_PAGES(raster->width, pageW);
            pagesY = SKY_PAGES(raster->height, pageH);
            ext->totalSize = pagesX * pagesY * SKY_PAGE_WORDS;
            if (ext->paletteSize) {
                ext->clutOffset = ext->totalSize / SKY_BLOCK_WORDS;
                if (raster->width < (RwInt32)(pagesX * pageW) || raster->height < (RwInt32)(pagesY * pageH))
                    ext->clutOffset -= 4;
                else {
                    RwUInt32 pages = SKY_PAGES(palWidth, clutPageW) * SKY_PAGES(palHeight, clutPageH);
                    ext->totalSize = (ext->totalSize + pages * SKY_PAGE_WORDS) & ~(SKY_PAGE_WORDS - 1);
                }
            } else ext->clutOffset = 0;
        }
        ext->pixelSize = ALIGN_UP(ext->pixelSize, 15);
        raster->cpPixels = RwMalloc(ext->pixelSize + ext->paletteSize);
        if (!raster->cpPixels) {
            RW_ERROR((E_RW_NOMEM, ext->pixelSize + ext->paletteSize));
            return FALSE;
        }
        if (ext->paletteSize) raster->palette = raster->cpPixels + ext->pixelSize;
        skyPrepareUploadRaster(raster);
        break;
    }
    case rwRASTERTYPENORMAL:
        pageW = rasterPageWidths[raster->depth - 1];
        pageH = rasterPageHeights[raster->depth - 1];
        raster->stride = (raster->width * raster->depth) >> 3;
        ext->pixelSize = raster->height * raster->stride;
        ext->totalSize = SKY_PAGES(raster->width, pageW) * SKY_PAGES(raster->height, pageH) * SKY_PAGE_WORDS;
        if (raster->cFlags & rwRASTERDONTALLOCATE)
            raster->cpPixels = NULL;
        else if (!(raster->cpPixels = RwMalloc(ext->pixelSize))) {
            RW_ERROR((E_RW_NOMEM, ext->pixelSize));
            return FALSE;
        }
        break;
    case rwRASTERTYPEZBUFFER:
        if (FRAME_AREA(raster) > FRAME_AREA(&videoModes[currentMode])) FORMAT_ERROR(E_RW_INVRASTERSIZE);
        raster->stride = 0;
        raster->cFlags = rwRASTERDONTALLOCATE;
        raster->cpPixels = NULL;
        break;
    case rwRASTERTYPECAMERA:
        if (raster->width > videoModes[currentMode].width || raster->height > videoModes[currentMode].height)
            FORMAT_ERROR(E_RW_INVRASTERSIZE);
        raster->cpPixels = NULL;
        raster->cFlags = rwRASTERDONTALLOCATE;
        raster->stride = SKY_BPP(&videoModes[currentMode]) * ALIGN_UP(videoModes[currentMode].width, 63);
        break;
    default: return FALSE;
    }
    SKYRASTER(raster)->cache = SKYRASTER(raster)->inUse = 0;
    return TRUE;
}

/* Expand a camera texture to GS-aligned boundaries and derive its pixel origin. */
static RwBool SkyRasterSubRaster(RwRaster *sub, RwRaster *raster, RwInt32 flags)
{
    RwRaster *parent = raster->parent;
    sub->cFormat = raster->cFormat;
    sub->stride = raster->stride;
    sub->depth = raster->depth;
    if ((raster->cType & rwRASTERTYPECAMERA) && (sub->cType & rwRASTERTYPECAMERATEXTURE)) {
        SkyRasterData *ext;
        RwInt32 delta;
        RwInt64 base;
        sub->cType = raster->cType | rwRASTERDONTALLOCATE;
        delta = sub->nOffsetX & 63;
        sub->nOffsetX -= delta;
        sub->width += delta;
        delta = sub->width & ((1 << _rwSkyFindMSB(sub->width)) - 1);
        if (delta) sub->width = (sub->width - delta) << 1;
        delta = sub->nOffsetX + sub->width - raster->width;
        if (delta > 0 && delta < sub->nOffsetX)
            sub->nOffsetX -= delta;
        delta = sub->nOffsetY & (320 / (raster->stride >> 8) - 1);
        sub->nOffsetY -= delta;
        sub->height += delta;
        delta = sub->height & ((1 << _rwSkyFindMSB(sub->height)) - 1);
        if (delta) sub->height = (sub->height - delta) << 1;
        delta = sub->nOffsetY + sub->height - raster->height;
        if (delta > 0 && delta < sub->nOffsetY)
            sub->nOffsetY -= delta;
        base = sub->nOffsetY * (raster->stride >> 8) + ((sub->nOffsetX & 0xfff) >> 1);
        ext = SKYRASTER(sub);
        ext->tex0Lo = (base & 0x1ff) | (((skyFrame_1 >> 16) & 63) << 14)
                      | (((skyFrame_1 >> 24) & 63) << 20);
        ext->tex0Lo |= (_rwSkyFindMSB(sub->width) & 15) << 26;
        ext->tex0Lo |= _rwSkyFindMSB(sub->height) << 30;
        ext->tex0Hi |= (_rwSkyFindMSB(sub->height) & 15) >> 2;
    } else
        sub->cType = raster->cType;
    sub->cpPixels = parent->cpPixels + parent->stride * sub->nOffsetY + sub->nOffsetX * SKY_BPP(parent);
    return TRUE;
}

/* Release per-level and palette upload packets now or after DMA. */
static inline void freeUploads(SkyRasterData *ext, RwBool deferred)
{
    RwInt32 i;
    if (ext->palettePacket) {
        if (deferred) _sweAddPkt(ext->palettePacket, SWE_FREE);
        else RwFree(ext->palettePacket);
        ext->palettePacket = NULL;
    }
    for (i = 0; i < SKY_MIP_COUNT; i++) {
        if (ext->mipPacket[i]) {
            if (deferred) _sweAddPkt(ext->mipPacket[i], SWE_FREE);
            else RwFree(ext->mipPacket[i]);
            ext->mipPacket[i] = NULL;
        }
    }
}

/* Release owned pixels and upload packets after dropping the texture cache entry. */
static RwBool SkyRasterDestroy(void *out, RwRaster *raster, RwInt32 flags)
{
    skyTexCacheReleaseRaster(raster);
    if (!(raster->cFlags & rwRASTERDONTALLOCATE)) {
        SkyRasterData *ext;
        if (!SKYRASTER(raster)->inUse) {
            if (raster->cpPixels) RwFree(raster->cpPixels);
        } else
            _sweAddPkt(raster->cpPixels, SWE_FREE);
        ext = SKYRASTER(raster);
        if (!ext->inUse) freeUploads(ext, FALSE);
        else freeUploads(ext, TRUE);
    }
    return TRUE;
}

#define GS_STORE_MAX 0xffff0
#define ALIGN_PIXELS(p) ((RwUInt8 *)ALIGN_UP((RwUInt32)(p), 15))

/* Read camera pixels back in aligned strips or expose the requested texture level. */
static RwBool SkyRasterLock(RwUInt8 **pixels, RwRaster *raster, RwInt32 mode)
{
    RwUInt8 level = (mode & 0xff00) >> 8;
    mode &= 0xff & ~rwRASTERLOCKNOFETCH;
    switch (RASTER_TYPE(raster)) {
    case rwRASTERTYPECAMERA: {
        RwInt32 y, remaining, lines, stride;
        RwUInt8 *dest;
        if (mode & ~(rwRASTERLOCKREAD | rwRASTERLOCKNOFETCH)) FORMAT_ERROR(E_RW_INVRASTERLOCKREQ);
        if (level) FORMAT_ERROR(E_RW_INVRASTERMIPLEVEL);
        if (!raster->cpPixels || ((RwUInt32)raster->cpPixels & 15))
            return FALSE;
        while (sweCurrentBase != sweChainEnd || sweFlipPending)
            _sweFlush();
        sceGsSyncPath(0, 0);
        stride = SKY_PIXELS(raster);
        lines = GS_STORE_MAX / stride;
        remaining = raster->height;
        y = raster->nOffsetY;
        dest = raster->cpPixels;
        if (lines < remaining) {
            while ((lines * stride) & 15) lines--;
            if (!lines) return FALSE;
        } else lines = remaining;
        SyncDCache(raster->cpPixels, raster->cpPixels + SKY_PIXELS(raster) * raster->height);
        while (remaining) {
            sceGsSetDefStoreImage(&skySis, (skyFrame_1 & 0x1ff) << 5, (skyFrame_1 >> 16) & 63,
                                  (skyFrame_1 >> 24) & 0x2f, raster->nOffsetX & 0x7ff,
                                  y & 0x7ff, raster->width, lines);
            SyncDCache(&skySis, &skySis + 1);
            while (sceDmaGetChan(SWE_VIF1)->chcr & DMA_RUNNING)
                ;
            while (sceDmaGetChan(SWE_GIF)->chcr & DMA_RUNNING)
                ;
            sceGsSyncPath(0, 0);
            if (sceGsExecStoreImage(&skySis, dest) == -1 && sceGsExecStoreImage(&skySis, dest) == -1)
                return FALSE;
            remaining -= lines;
            y += lines;
            dest += SKY_PIXELS(raster) * lines;
            if (remaining < lines) lines = remaining;
        }
        *pixels = raster->cpPixels;
        raster->privateFlags |= rwRASTERPIXELLOCKEDREAD;
        raster->stride = SKY_PIXELS(raster);
        return TRUE;
    }
    case rwRASTERTYPEZBUFFER:
        FORMAT_ERROR(E_RW_INVRASTERLOCKREQ);
    default: {
        SkyRasterData *ext = SKYRASTER(raster);
        RwUInt8 i;
        if (level > (ext->tex1 >> 2)) FORMAT_ERROR(E_RW_INVRASTERMIPLEVEL);
        if (mode & rwRASTERLOCKWRITE) skyTexCacheReleaseRaster(raster);
        raster->originalPixels = raster->cpPixels;
        raster->originalStride = raster->stride;
        raster->originalWidth = raster->width;
        raster->originalHeight = raster->height;
        for (i = 0; i < level; i++) {
            raster->cpPixels = ALIGN_PIXELS(raster->cpPixels);
            raster->stride = (raster->depth * raster->width) >> 3;
            raster->cpPixels += raster->stride * raster->height;
            raster->width >>= 1;
            raster->height >>= 1;
        }
        raster->cpPixels = ALIGN_PIXELS(raster->cpPixels);
        raster->stride = (raster->depth * raster->width) >> 3;
        *pixels = raster->cpPixels;
        ext->lockedLevel = level;
        if (mode & rwRASTERLOCKREAD) raster->privateFlags |= rwRASTERPIXELLOCKEDREAD;
        if (mode & rwRASTERLOCKWRITE) raster->privateFlags |= rwRASTERPIXELLOCKEDWRITE;
        return TRUE;
    }
    }
}

/* Write the native raster header and its contiguous pixel and CLUT data. */
static RwRaster *writeTEXToStream(RwStream *stream, RwRaster *raster, RwUInt32 size)
{
    SkyTextureHeader h;
    SkyRasterData *ext;
    RwUInt32 bytes;
    if (raster->privateFlags & (SKY_PIXEL_LOCK | SKY_PALETTE_LOCK))
        return NULL;
    ext = SKYRASTER(raster);
    h.width = raster->width;
    h.height = raster->height;
    h.depth = raster->depth;
    h.format = raster->cType | RASTER_FORMAT(raster);
    h.tex0Lo = ext->tex0Lo;
    h.tex0Hi = ext->tex0Hi;
    h.clutOffset = ext->clutOffset;
    h.tex1 = ext->tex1;
    h.miptbp1Lo = ext->miptbp1Lo;
    h.miptbp1Hi = ext->miptbp1Hi;
    h.miptbp2Lo = ext->miptbp2Lo;
    h.miptbp2Hi = ext->miptbp2Hi;
    h.pixelSize = ext->pixelSize;
    h.paletteSize = ext->paletteSize;
    h.totalSize = ext->totalSize;
    h.version = 0;
    h.mipmapKL = ext->mipmapKL;
    bytes = h.pixelSize + h.paletteSize;
    if (!rwStreamWriteVersionedChunkHeader(stream, rwID_STRUCT, sizeof(h), SKY_VERSION))
        return NULL;
    if (!RwStreamWriteInt32(stream, (RwInt32 *)&h, sizeof(h)))
        return NULL;
    if (rwStreamWriteVersionedChunkHeader(stream, rwID_STRUCT, bytes, SKY_VERSION))
        return RwStreamWrite(stream, raster->cpPixels, bytes) ? raster : NULL;
    return NULL;
}

/* Recreate a native raster and populate its GS fields and image storage. */
static RwRaster *readTEXFromStream(RwStream *stream, RwUInt32 size)
{
    SkyTextureHeader h;
    RwUInt32 length, version;
    RwRaster *raster;
    SkyRasterData *ext;
    if (RwStreamFindChunk(stream, rwID_STRUCT, &length, &version)) {
        if (SKY_COMPATIBLE(version)) {
            memset(&h, 0, sizeof(h));
            if (!RwStreamReadInt32(stream, (RwInt32 *)&h, length))
                return NULL;
            raster = RwRasterCreate(h.width, h.height, h.depth, h.format);
            if (!raster)
                return NULL;
            ext = SKYRASTER(raster);
            ext->tex0Lo = h.tex0Lo;
            ext->tex0Hi = h.tex0Hi;
            ext->clutOffset = h.clutOffset;
            ext->tex1 = h.tex1;
            ext->miptbp1Lo = h.miptbp1Lo;
            ext->miptbp1Hi = h.miptbp1Hi;
            ext->miptbp2Lo = h.miptbp2Lo;
            ext->miptbp2Hi = h.miptbp2Hi;
            ext->pixelSize = h.pixelSize;
            ext->paletteSize = h.paletteSize;
            ext->totalSize = h.totalSize;
            ext->mipmapKL = h.mipmapKL;
            raster->palette = raster->cpPixels + ext->pixelSize;
            if (!RwStreamFindChunk(stream, rwID_STRUCT, &length, &version)) {
                RwRasterDestroy(raster);
                return NULL;
            }
            if (SKY_COMPATIBLE(version)) {
                if (RwStreamRead(stream, raster->cpPixels, length) != length) {
                    RwRasterDestroy(raster);
                    return NULL;
                }
                SYNC_RANGE(raster->cpPixels, length);
            } else {
                RW_ERROR((E_RW_BADVERSION));
                return NULL;
            }
            return raster;
        } else {
            RW_ERROR((E_RW_BADVERSION));
        }
    }
    return NULL;
}

/* Write the PS2 identifier, sampling modes, names and native raster. */
static RwBool SkyNativeTextureWrite(RwStream *stream, RwTexture *texture, RwInt32 flags)
{
    SkyNativeHeader h;
    RwRaster *raster = texture->raster;
    RwUInt32 size;
    if (!rwStreamWriteVersionedChunkHeader(stream, rwID_STRUCT, sizeof(h), SKY_VERSION))
        return FALSE;
    memcpy(h.platform.name, "PS2", sizeof(h.platform.name));
    h.modes = (texture->filtering & 255) | ((texture->addressingU & 15) << 8)
            | ((texture->addressingV & 0xf0) << 8);
    RwMemLittleEndian32(&h.modes, sizeof(h.modes));
    if (!RwStreamWrite(stream, &h, sizeof(h)) ||
        !rwStringStreamWrite(texture->name, stream) || !rwStringStreamWrite(texture->mask, stream))
        return FALSE;
    size = SKY_TEX_SIZE(SKYRASTER(raster));
    if (!rwStreamWriteVersionedChunkHeader(stream, rwID_STRUCT, size, SKY_VERSION))
        return FALSE;
    return writeTEXToStream(stream, raster, size) != NULL;
}

/* Check the PS2 stream header and build a texture from the named raster. */
static RwBool SkyNativeTextureRead(RwStream *stream, RwTexture **texture, RwInt32 flags)
{
    SkyNativeHeader h;
    RwChar name[128], mask[128];
    RwUInt32 length, version;
    RwRaster *raster;
    RwInt32 u, v;
    *texture = NULL;
    if (!RwStreamFindChunk(stream, rwID_STRUCT, &length, &version))
        return FALSE;
    if (SKY_COMPATIBLE(version)) {
        memset(&h, 0, sizeof(h));
        if (RwStreamRead(stream, &h, length) != length)
            return FALSE;
        RwMemNative32(&h.modes, sizeof(h.modes));
        if (h.platform.id != SKY_PS2_ID)
            return FALSE;
        if (!rwStringStreamFindAndRead(name, stream) || !rwStringStreamFindAndRead(mask, stream))
            return FALSE;
        if (!RwStreamFindChunk(stream, rwID_STRUCT, &length, &version))
            return FALSE;
        if (SKY_COMPATIBLE(version)) {
            raster = readTEXFromStream(stream, length);
            if (!raster)
                return FALSE;
        } else {
            RW_ERROR((E_RW_BADVERSION));
            return FALSE;
        }
        *texture = RwTextureCreate(raster);
        if (!*texture) {
            RwRasterDestroy(raster);
            return FALSE;
        }
        RwTextureSetName(*texture, name);
        RwTextureSetMaskName(*texture, mask);
        RwTextureSetFilterMode(*texture, h.modes & 255);
        u = (h.modes >> 8) & 15;
        v = (h.modes >> 8) & 0xf0;
        if (!v) v = u;
        RwTextureSetAddressingU(*texture, u);
        RwTextureSetAddressingV(*texture, v);
        return TRUE;
    }
    RW_ERROR((E_RW_BADVERSION));
    return FALSE;
}

/* Establish the default primitive and blend state and send the initial GIF packet. */
static void setInitialRenderState(void)
{
    u_long128 tag, alpha, clamp, pabe, texa, dither;
    skyPrim_State = PRIM_GOURAUD;
    skySrcBlend = 2;
    skyDestBlend = 3;
    skyAlpha_1 = skyBlendStates[skyDestBlend][skySrcBlend];
    skyVertexAlpha = skyAlphaTex = FALSE;
    skyTextureRaster = NULL;
    skyClamp_1 = 0;
    tag = SKY_QWORD(GIF_TAG(5), GIF_AD);
    alpha = SKY_QWORD(skyAlpha_1, GS_ALPHA_1);
    clamp = SKY_QWORD(skyClamp_1, GS_CLAMP_1);
    pabe = SKY_QWORD(0, GS_PABE);
    texa = SKY_QWORD(SKY_FIXED_ALPHA, GS_TEXA);
    dither = SKY_QWORD(SKY_DITHER, GS_DIMX);
    skyDitherState = 1;
    sweOpenLocalPkt(SWE_VIF1, -6);
    *sweLocalPacket++ = tag;
    *sweLocalPacket++ = alpha;
    *sweLocalPacket++ = clamp;
    *sweLocalPacket++ = pabe;
    *sweLocalPacket++ = texa;
    *sweLocalPacket++ = dither;
}

/* Enable coprocessor 2 via CP0 and build interleaved VIF fog tables. */
static RwBool SkyOpen(void)
{
    RwUInt32 status;
    RwInt32 i, j;
    u_long128 command;
    asm("mfc0 %0,$12" : "=r"(status));
    status |= 0x40000000;
    asm("mtc0 %0,$12" : : "r"(status));
    command = SKY_QWORD(DMA_END | 13, 0x0500000001000102ULL);
    skyLinearFog.packet[0] = skyMungedUserFog.packet[0] =
        skyExp2Fog.packet[0] = skyExpFog.packet[0] = command;
    command = SKY_QWORD(0x3f3f3f3f20000000ULL, 0x71304001);
    skyLinearFog.packet[1] = skyMungedUserFog.packet[1] =
        skyExp2Fog.packet[1] = skyExpFog.packet[1] = command;
    command = SKY_QWORD(0, 0x7130420200000000ULL);
    skyMungedUserFog.packet[7] = skyLinearFog.packet[7] =
        skyExp2Fog.packet[7] = skyExpFog.packet[7] = command;
    for (i = 0, j = SKY_FOG_SAMPLES - 1; i < SKY_FOG_SAMPLES; i++, j--) {
        RwInt32 slot = (j & 1 ? 64 : 14) + (j >> 1);
        skyLinearFog.values[slot] = (RwInt32)(255.0f - i * 2.6842f) << 4;
        skyExpFog.values[slot] = (RwInt32)(255.0f / powf(256.0f, i / 95.0f)) << 4;
        skyExp2Fog.values[slot] = (RwInt32)(255.0f / powf(256.0f, i * (i / 9025.0f))) << 4;
    }
    SYNC_RANGE(&skyLinearFog, sizeof(SkyFogPacket));
    SYNC_RANGE(&skyExpFog, sizeof(SkyFogPacket));
    SYNC_RANGE(&skyExp2Fog, sizeof(SkyFogPacket));
    SYNC_RANGE(&skyMungedUserFog, sizeof(SkyFogPacket));
    fogTable = &skyLinearFog;
    currentMode = SKY_MODES - 1;
    engineStarted = FALSE;
    currentCameraFormat = videoModes[currentMode].depth == 32 ? rwRASTERFORMAT8888 : rwRASTERFORMAT1555;
    return TRUE;
}

static SkyClearPacket skyInitialClear __attribute__((aligned(16)));

/* Configure video timing, GS buffers and texture memory before starting DMA. */
static RwBool SkyStart(void)
{
    RwVideoMode *mode;
    RwInt32 tv, zFormat, format;
    RwBool started;
    SkyGifTag *tag = &skyInitialClear.tag;
    tag->loops = 1;
    tag->end = 1;
    tag->reserved = 0;
    tag->pre = 0;
    tag->prim = 0;
    tag->format = 0;
    tag->nreg = 12;
    tag->reg0 = tag->reg1 = tag->reg2 = tag->reg3 = GIF_AD;
    tag->reg4 = tag->reg5 = tag->reg6 = tag->reg7 = GIF_AD;
    tag->reg8 = tag->reg9 = tag->reg10 = tag->reg11 = GIF_AD;
    skyInitialClear.alpha = 0;
    skyInitialClear.alphaReg = GS_ALPHA_1;
    skyInitialClear.frame = 16 << 16;
    skyInitialClear.frameReg = GS_FRAME_1;
    skyInitialClear.prmodecont = 1;
    skyInitialClear.prmodecontReg = GS_PRMODECONT;
    skyInitialClear.scissor = 0x03ff000003ff0000ULL;
    skyInitialClear.scissorReg = GS_SCISSOR_1;
    skyInitialClear.test = GS_Z_ALWAYS;
    skyInitialClear.testReg = GS_TEST_1;
    skyInitialClear.xyoffset = 0;
    skyInitialClear.xyoffsetReg = GS_XYOFFSET_1;
    skyInitialClear.zbuf = GS_ZMASK | (PSMCT16S << 24) | 256;
    skyInitialClear.zbufReg = GS_ZBUF_1;
    skyInitialClear.prim = 6;
    skyInitialClear.primReg = GS_PRIM;
    skyInitialClear.rgba1 = skyInitialClear.rgba2 = 0;
    skyInitialClear.rgba1Reg = skyInitialClear.rgba2Reg = GS_RGBAQ;
    skyInitialClear.xyz1 = 0;
    skyInitialClear.xyz2 = 0x3fff3fff;
    skyInitialClear.xyz1Reg = skyInitialClear.xyz2Reg = GS_XYZ2;
    SYNC_RANGE(&skyInitialClear, sizeof(skyInitialClear));
    _rwSkyInitConfigSystem();
    sceGsSyncV(0);
    mode = &videoModes[currentMode];
    tv = mode->height == 256 || mode->height == 512 ? GS_PAL : GS_NTSC;
    if (mode->flags & (rwVIDEOMODEFFINTERLACE | rwVIDEOMODEFSAA0))
        sceGsResetGraph(0, 1, tv, 1);
    else if (mode->flags & rwVIDEOMODEINTERLACE)
        sceGsResetGraph(0, 1, tv, 0);
    else
        sceGsResetGraph(0, 0, tv, 1);
    sceDmaSendN(sceDmaGetChan(SWE_GIF), &skyInitialClear, sizeof(skyInitialClear) / sizeof(u_long128));
    mode = &videoModes[currentMode];
    format = mode->depth == 16 ? PSMCT16S : PSMCT32;
    zFormat = zBufferDepth == 16 ? PSMZ16S : PSMZ32;
    if (mode->flags & rwVIDEOMODEFSAA0) {
        RwInt32 height = mode->height >> 1;
        if (!skyFSAA0VisibleWidth) skyFSAA0VisibleWidth = mode->width >> 1;
        sceGsSetDefDBuffDc(&db, format, skyFSAA0VisibleWidth, height, 2, zFormat, 0);
        db.buffer[0].draw.xyoffset = ((GS_CENTER - (RwUInt64)skyFSAA0VisibleWidth) << 4) |
                                     ((GS_CENTER - (RwUInt64)height) << 36);
    } else
        sceGsSetDefDBuffDc(&db, format, mode->width, mode->height, 2, zFormat, 0);
    mode = &videoModes[currentMode];
    if (mode->flags & rwVIDEOMODEINTERLACE) {
        RwInt32 pixels = mode->width * mode->height;
        RwInt32 pages = SKY_PAGES(GS_WORDS(pixels, mode->depth), SKY_PAGE_WORDS);
        RwInt32 i;
        GS_SET_BASE(db.buffer[0].draw.frame, pages);
        GS_SET_BASE(db.buffer[0].draw2.frame, pages);
        GS_ADVANCE_BASE(db.buffer[0].draw.zbuf, pages);
        GS_ADVANCE_BASE(db.buffer[0].draw2.zbuf, pages);
        GS_ADVANCE_BASE(db.buffer[1].draw.zbuf, pages);
        GS_ADVANCE_BASE(db.buffer[1].draw2.zbuf, pages);
        db.disp[1].dispfb.FBP = pages;
        if (mode->flags & rwVIDEOMODEFSAA1) {
            tcaaDisp.dmaDisp1[0] = tcaaDisp.dmaDisp2[0] = SKY_QWORD(0x70000003, 0);
            tcaaDisp.dmaDisp1[1] = tcaaDisp.dmaDisp2[1] = SKY_QWORD(GIF_TAG(2), GIF_AD);
            tcaaDisp.dmaDisp1[2] = SKY_QWORD(*(RwUInt64 *)&db.disp[0].dispfb, GS_DISPFB1);
            tcaaDisp.dmaDisp2[2] = SKY_QWORD(*(RwUInt64 *)&db.disp[1].dispfb, GS_DISPFB1);
            tcaaDisp.dmaDisp1[3] = SKY_QWORD(*(RwUInt64 *)&db.disp[0].display, GS_DISPLAY1);
            tcaaDisp.dmaDisp2[3] = SKY_QWORD(*(RwUInt64 *)&db.disp[1].display, GS_DISPLAY1);
            SYNC_RANGE(tcaaDisp.dmaDisp1, sizeof(tcaaDisp.dmaDisp1));
            SYNC_RANGE(tcaaDisp.dmaDisp2, sizeof(tcaaDisp.dmaDisp2));
        }
        tcaaDisp.display10 = db.disp[0].display;
        tcaaDisp.dispfb10 = db.disp[0].dispfb;
        tcaaDisp.display11 = db.disp[1].display;
        tcaaDisp.dispfb11 = db.disp[1].dispfb;
        for (i = 0; i < 2; i++) {
            db.disp[i].display.DH--;
            db.disp[i].pmode = (db.disp[i].pmode & ~0xff00) | 0x8003;
            db.disp[i].display.DX += 2;
            db.disp[i].dispfb.DBY = 1;
        }
        SYNC_RANGE(&db, sizeof(db));
    }
    mode = &videoModes[currentMode];
    if (mode->flags & rwVIDEOMODEFSAA0) {
        RwUInt32 visible = ALIGN_UP(skyFSAA0VisibleWidth, 63) * ALIGN_UP(mode->height >> 1, 63);
        RwUInt32 pixels = mode->width * mode->height;
        skyFSAA0RenderWidth = mode->width;
        skyFSAA0RenderHeight = mode->height;
        textureBankStart = GS_WORDS(visible, mode->depth);
        db.buffer[1].draw.frame = (db.buffer[1].draw.frame & 0x00c0fe00) |
                ((RwUInt64)(mode->depth == 16 ? PSMCT16S : PSMCT32) << 24) |
                (((mode->width >> 6) & 63) << 16) | ((textureBankStart >> 11) & GS_PAGE_MASK);
        textureBankStart = ALIGN_UP(textureBankStart + GS_WORDS(pixels, mode->depth), SKY_PAGE_WORDS - 1);
        db.buffer[1].draw.zbuf = (db.buffer[1].draw.zbuf & ~(GS_ZMASK | 0x0f0001ff)) |
                ((RwUInt64)(zBufferDepth == 16 ? PSMCT16S : PSMCT32) << 24) |
                ((textureBankStart >> 11) & GS_PAGE_MASK);
        textureBankStart = ALIGN_UP(textureBankStart + GS_WORDS(pixels, zBufferDepth), SKY_PAGE_WORDS - 1);
        db.buffer[0].draw.frame = db.buffer[1].draw.frame;
        db.buffer[0].draw.zbuf = db.buffer[1].draw.zbuf;
        db.disp[1] = db.disp[0];
    } else {
        RwUInt32 width = ((db.buffer[1].draw.frame >> 16) & 63) << 6;
        RwUInt32 base = db.buffer[1].draw.zbuf & GS_PAGE_MASK;
        textureBankStart = db.buffer[0].draw.zbuf & GS_PAGE_MASK;
        if (textureBankStart < base) textureBankStart = base;
        textureBankStart *= SKY_PAGE_WORDS;
        if (((db.buffer[1].draw.zbuf >> 24) & 15) >= PSMCT16)
            textureBankStart += width * ALIGN_UP(mode->height, 63) / 2;
        else
            textureBankStart += width * ALIGN_UP(mode->height, 31);
        textureBankStart = ALIGN_UP(textureBankStart, SKY_PAGE_WORDS - 1);
    }
    skyTexCacheOpenCache(textureBankStart, SKY_VRAM_WORDS - textureBankStart);
    cacheOpened = TRUE;
    started = _sweOpen();
    if (!started) {
        skyTexCacheCloseCache();
        return started;
    }
    db.buffer[0].draw.test |= GS_ALPHA_TEST;
    db.buffer[1].draw.test |= GS_ALPHA_TEST;
    db.buffer[1].draw.xyoffset = db.buffer[0].draw.xyoffset;
    SYNC_RANGE(&db, sizeof(db));
    skyFrameBit = 1;
    sceGsSwapDBuffDc(&db, 0);
    sceDmaReset(1);
    sceDmaSend(sceDmaGetChan(SWE_VIF1), gs_set_up);
    skyXyoffset_1 = db.buffer[0].draw.xyoffset & ~GS_HALF_Y;
    skyYOff = (skyXyoffset_1 >> 36) & 0xfff;
    skyXOff = (skyXyoffset_1 >> 4) & 0xfff;
    skyFrame_1 = db.buffer[0].draw.frame;
    skyZbuf_1 = db.buffer[0].draw.zbuf;
    skyTest_1 = db.buffer[0].draw.test;
    useFarClip = TRUE;
    setInitialRenderState();
    sweUseHalfOffset = (videoModes[currentMode].flags & rwVIDEOMODEFFINTERLACE) != 0;
    engineStarted = TRUE;
    skyVideoMode = &videoModes[currentMode];
    _sweAddPkt(fogTable, 0x501);
    return started;
}

/* Handle device lifecycle, mode queries, plugin registration and standard callbacks. */
static RwBool SkySystem(RwInt32 request, void *out, void *in, RwInt32 n)
{
    RwBool result = FALSE;
    switch (request) {
    case rwDEVICESYSTEMUSEMODE:
        if (!engineStarted) result = n < SKY_MODES;
        if (result) {
            currentMode = n;
            currentCameraFormat = videoModes[n].depth == 32 ? rwRASTERFORMAT8888 : rwRASTERFORMAT1555;
        }
        break;
    case rwDEVICESYSTEMGETNUMMODES:
        *(RwInt32 *)out = SKY_MODES;
        result = TRUE;
        break;
    case rwDEVICESYSTEMGETMODEINFO:
        result = n < SKY_MODES;
        if (result) *(RwVideoMode *)out = videoModes[n];
        break;
    case rwDEVICESYSTEMGETMODE:
        *(RwInt32 *)out = currentMode;
        result = TRUE;
        break;
    case rwDEVICESYSTEMREGISTER:
        *(RwDevice *)out = *_rwDeviceGetHandle();
        dgGGlobals.memory = in;
        skyRasterExt = RwRasterRegisterPlugin(sizeof(SkyRasterData), SKY_RASTER_PLUGIN, NULL, NULL, NULL);
        result = skyRasterExt >= 0;
        if (result) {
            skyCameraExt = RwCameraRegisterPlugin(sizeof(SkyCameraData), SKY_RASTER_PLUGIN, NULL, NULL, NULL);
            result = skyCameraExt >= 0;
        }
        if (result) {
            skyTextureExt = RwTextureRegisterPlugin(0, SKY_TEXTURE_PLUGIN, NULL, NULL, NULL);
            result = skyTextureExt >= 0;
        }
        if (result) {
            skyTextureExt = RwTextureRegisterPluginStream(SKY_TEXTURE_PLUGIN, skyReadTexCB, skyWriteTexCB, skyGetSizeTexCB);
            result = skyTextureExt >= 0;
        }
        break;
    case rwDEVICESYSTEMOPEN: result = SkyOpen(); break;
    case rwDEVICESYSTEMSTART: result = SkyStart(); break;
    case rwDEVICESYSTEMSTOP:
        _sweClose();
        skyTexCacheCloseCache();
        engineStarted = FALSE;
        needCache = TRUE;
        cacheOpened = FALSE;
        result = TRUE;
        break;
    case rwDEVICESYSTEMFINALIZESTART:
        _rwSkyOverloadPipelines();
        result = _rwSkyRasterFinaliseStart();
        if (!result)
            _rwSkyUnOverloadPipelines();
        else {
            rwMatrixSetMultFn(matrixASMMult);
            rwVectorSetMultFn(vectorASMMultPoint, vectorASMMultVector);
        }
        break;
    case rwDEVICESYSTEMINITIATESTOP:
        _rwSkyRasterInitiateStop();
        _rwSkyUnOverloadPipelines();
        result = TRUE;
        break;
    case rwDEVICESYSTEMGETMAXTEXTURESIZE:
        *(RwInt32 *)out = SKY_MAX_TEXTURE;
        result = TRUE;
        break;
    case rwDEVICESYSTEMGETTEXMEMSIZE:
        result = engineStarted;
        if (result) *(RwInt32 *)out = (SKY_VRAM_WORDS - textureBankStart) * 4;
        break;
    case rwDEVICESYSTEMSTANDARDS: {
        RwStandardFunc *table = out;
        SkyStandard *standard = saGStandards;
        RwInt32 i;
        for (i = 0; i < n; i++) table[i] = SkyNoStandard;
        for (i = sizeof(saGStandards) / sizeof(*standard); i > 0; i--, standard++)
            if (standard->id < n && standard->id >= 0)
                table[standard->id] = standard->function;
        result = TRUE;
        break;
    }
    case rwDEVICESYSTEMCLOSE:
    case rwDEVICESYSTEMFOCUS:
    case rwDEVICESYSTEMINITPIPELINE:
        result = TRUE;
        break;
    }
    return result;
}

/* Return the driver's device descriptor. */
RwDevice *_rwDeviceGetHandle(void)
{
    static RwDevice dGSkyDevice = {
        1.0f, SkySystem, 65535.0f, 0.0f, _rwSkySetRenderState, SkyGetRenderState
    };
    return &dGSkyDevice;
}

/* Index of the highest set bit, or -1 for zero. */
RwInt32 _rwSkyFindMSB(RwUInt32 value)
{
    RwInt32 bit = -1;
    while (value) {
        value >>= 1;
        bit++;
    }
    return bit;
}

/* Select a supported output width before starting the device. */
RwBool _rwSkyFSAAMode0SetVisibleWidth(RwInt32 width)
{
    RwBool valid = FALSE;
    if (!engineStarted) {
        if (width == 256 || width == 320 || width == 384 || width == 512 || width == 640)
            valid = TRUE;
    }
    if (valid)
        skyFSAA0VisibleWidth = width;
    return valid;
}

/* Select depth storage and its corresponding near screen Z value. */
RwBool RpSkySelectDeepZBuffer(RwBool deep)
{
    if (deep) {
        zBufferDepth = 32;
        ourGlobals.dOpenDevice.zBufferNear = 16777215.0f;
    } else {
        zBufferDepth = 16;
        ourGlobals.dOpenDevice.zBufferNear = 65535.0f;
    }
    return FALSE;
}

/* Quantize a signed mip bias to the 12-bit GS K field. */
static inline RwInt32 mipBias(RwReal bias)
{
    RwInt32 k = (RwInt32)(bias * SKY_MIP_SCALE);
    if (k < -2048)
        k = -2048;
    else if (k > 2047)
        k = 2047;
    return k;
}

/* Sign extend the fixed point K field. */
static inline RwReal decodeBias(RwUInt32 kl)
{
    RwInt32 k = kl & SKY_MIP_K;
    if (k & SKY_MIP_SIGN)
        k |= ~SKY_MIP_K;
    return k / SKY_MIP_SCALE;
}

/* Add the requested bias to the default bit field and return its quantized value. */
RwReal RpSkyTextureSetDefaultMipmapK(RwReal K)
{
    RwInt32 k = mipBias(K);
    skyDefaultMipmapKL |= k & SKY_MIP_K;
    return k / SKY_MIP_SCALE;
}

/* Set default L bits, saturating to the two-bit range. */
RwUInt32 RpSkyTextureSetDefaultMipmapL(RwUInt32 L)
{
    if (L > 3)
        L = 3;
    skyDefaultMipmapKL |= L << 12;
    return L;
}

/* Read the default mip bias. */
RwReal RpSkyTextureGetDefaultMipmapK(void)
{
    return decodeBias(skyDefaultMipmapKL);
}

/* Read the default mip scale. */
RwUInt32 RpSkyTextureGetDefaultMipmapL(void)
{
    return (skyDefaultMipmapKL & SKY_MIP_L) >> 12;
}

/* Replace the texture raster's K field. The success value is the texture address. */
RwBool RpSkyTextureSetMipmapK(RwTexture *texture, RwReal K)
{
    if (texture && texture->raster) {
        RwInt32 k = mipBias(K);
        SkyRasterData *ext = SKYRASTER(texture->raster);
        ext->mipmapKL = (ext->mipmapKL & ~SKY_MIP_K) | (k & SKY_MIP_K);
        return (RwBool)texture;
    }
    return FALSE;
}

/* Replace L while preserving K and the upper flags. */
RwBool RpSkyTextureSetMipmapL(RwTexture *texture, RwInt32 L)
{
    if (texture && texture->raster) {
        SkyRasterData *ext = SKYRASTER(texture->raster);
        RwUInt32 level = (RwUInt32)L < 4 ? L : 3;
        ext->mipmapKL = (ext->mipmapKL & ~SKY_MIP_L) | (level << 12);
        return (RwBool)texture;
    }
    return FALSE;
}

/* Return a texture's signed mip bias. */
RwReal RpSkyTextureGetMipmapK(const RwTexture *texture)
{
    if (texture && texture->raster) {
        RwInt32 k = SKYRASTER(texture->raster)->mipmapKL & SKY_MIP_K;
        if (k & SKY_MIP_SIGN) k |= ~SKY_MIP_K;
        return k / SKY_MIP_SCALE;
    }
    return 0.0f;
}

/* Return a texture's mip scale. */
RwUInt32 RpSkyTextureGetMipmapL(const RwTexture *texture)
{
    if (texture && texture->raster)
        return (SKYRASTER(texture->raster)->mipmapKL & SKY_MIP_L) >> 12;
    return 0;
}

/* Select the triangle strip clipper mode. */
RwBool RpSkySelectTrueTSClipper(RwBool enable)
{
    skyTSClipperMode = enable;
    return TRUE;
}

/* Select the triangle list clipper mode. */
RwBool RpSkySelectTrueTLClipper(RwBool enable)
{
    skyTLClipperMode = enable;
    return TRUE;
}

/* Read back the Sky-specific render state in its public representation. */
RwBool RpSkyRenderStateGet(RpSkyRenderState state, void *value)
{
    switch (state) {
    case rpSKYRENDERSTATEDITHER:
        if (videoModes[currentMode].depth == 32 || !engineStarted)
            return FALSE;
        *(RwInt32 *)value = skyDitherState;
        break;
    case rpSKYRENDERSTATEALPHA_1:
        *(RwInt32 *)value = (skyAlpha_1 & 0xff) | ((skyAlpha_1 >> 8) & 0xff000000);
        break;
    case rpSKYRENDERSTATEATEST_1:
        *(RwInt32 *)value = skyTest_1;
        break;
    case rpSKYRENDERSTATEFARFOGPLANE:
        if (useFarClip)
            *(RwReal *)value = 0.0f;
        else
            *(RwReal *)value = farFogPlane;
        break;
    default:
        return FALSE;
    }
    return TRUE;
}

/* Read the four-byte texture plugin data. */
static RwStream *skyReadTexCB(RwStream *stream, RwInt32 length, RwTexture *texture,
                              RwInt32 offset, RwInt32 size)
{
    RwInt32 kl;
    if (length == sizeof(kl) && texture && texture->raster &&
        RwStreamReadInt32(stream, &kl, sizeof(kl))) {
        SKYRASTER(texture->raster)->mipmapKL = kl;
        return stream;
    }
    return NULL;
}

/* Write the texture's packed mipmap settings. */
static RwStream *skyWriteTexCB(RwStream *stream, RwInt32 length, const RwTexture *texture,
                               RwInt32 offset, RwInt32 size)
{
    if (texture && texture->raster) {
        RwInt32 kl = SKYRASTER(texture->raster)->mipmapKL;
        return RwStreamWriteInt32(stream, &kl, sizeof(kl)) ? stream : NULL;
    }
    return NULL;
}

/* The streamed mipmap settings occupy one word. */
static RwInt32 skyGetSizeTexCB(const RwTexture *texture, RwInt32 offset, RwInt32 size)
{
    return sizeof(RwInt32);
}

/* Drain camera work, flush the texture buffer if necessary and stop timing. */
static RwBool SkyCameraEndUpdate(void *out, RwCamera *camera, RwInt32 flags)
{
    _sweFlush();
    if (RASTER_TYPE(camera->frameBuffer) == rwRASTERTYPECAMERATEXTURE) {
        sweOpenLocalPkt(SWE_VIF1, -2);
        SKY_GIF(1);
        SKY_WRITE(0, GS_TEXFLUSH);
    }
    if (skyRenderTimeInProgress) {
        skyRenderTime += _sweReadTimer();
        skyRenderTimeInProgress = FALSE;
    }
    return TRUE;
}

/* Finish the frame and queue a display buffer flip. */
static RwBool SkyRasterShowRaster(RwRaster *raster, RwInt32 flags, RwInt32 unused)
{
    if (skyRenderTime) {
        sweFrameRenderCount = skyRenderTime;
        skyRenderTime = 0;
        skyRenderTimeInProgress = FALSE;
    }
    skyTexCacheEndFrame();
    _sweReqFlip(&db, skyFrameBit++, flags);
    return TRUE;
}

/* Attach the raster to the texture. */
static RwBool SkyTextureSetRaster(RwTexture *texture, RwRaster *raster, RwInt32 flags)
{
    texture->raster = raster;
    return TRUE;
}

/* Restore level zero, synchronize the pixels and generate automatic mipmaps. */
static RwBool SkyRasterUnlock(void *out, RwRaster *raster, RwInt32 flags)
{
    switch (RASTER_TYPE(raster)) {
    case rwRASTERTYPECAMERA:
    case rwRASTERTYPEZBUFFER:
        break;
    default:
        raster->width = raster->originalWidth;
        raster->height = raster->originalHeight;
        raster->stride = raster->originalStride;
        raster->cpPixels = raster->originalPixels;
    }
    if (raster->cpPixels)
        SYNC_RANGE(raster->cpPixels, raster->width * raster->height * raster->depth / 8);
    if ((raster->privateFlags & rwRASTERPIXELLOCKEDWRITE) &&
        (raster->cFormat & (SKY_MIP_FLAGS >> 8)) == (SKY_MIP_FLAGS >> 8)) {
        raster->privateFlags &= ~SKY_PIXEL_LOCK;
        RwTextureRasterGenerateMipmaps(raster, NULL);
    } else
        raster->privateFlags &= ~SKY_PIXEL_LOCK;
    return TRUE;
}

/* Expose the palette, invalidating the cached copy on write access. */
static RwBool SkyRasterLockPalette(RwUInt8 **pixels, RwRaster *raster, RwInt32 mode)
{
    if (raster->cFormat & (SKY_PAL >> 8)) {
        if (mode & rwRASTERLOCKWRITE)
            skyTexCacheReleaseRaster(raster);
        *pixels = raster->palette;
        if (mode & rwRASTERLOCKWRITE)
            raster->privateFlags |= rwRASTERPALETTELOCKEDWRITE;
        if (mode & rwRASTERLOCKREAD)
            raster->privateFlags |= rwRASTERPALETTELOCKEDREAD;
        return TRUE;
    }
    return FALSE;
}

/* Write the palette back to memory and release its lock. */
static RwBool SkyRasterUnlockPalette(void *out, RwRaster *raster, RwInt32 flags)
{
    RwInt32 format = RwRasterGetFormat(raster);
    if (format & SKY_PAL) {
        if (raster->palette) {
            RwInt32 entries = (format & rwRASTERFORMATPAL4) ? 16 : 256;
            RwInt32 size;
            switch (format & rwRASTERFORMATPIXELFORMATMASK) {
            case rwRASTERFORMAT1555:
                size = entries * 2;
                break;
            case rwRASTERFORMAT8888:
                size = entries * 4;
                break;
            default:
                RW_ERROR((E_RW_INVRASTERFORMAT));
                return FALSE;
            }
            SYNC_RANGE(raster->palette, size);
            raster->privateFlags &= ~SKY_PALETTE_LOCK;
        }
        return TRUE;
    }
    return FALSE;
}

/* Count the base image and additional levels encoded in TEX1. */
static RwBool SkyRasterGetMipLevels(RwInt32 *levels, RwRaster *raster, RwInt32 flags)
{
    SkyRasterData *ext = SKYRASTER(raster);
    if (raster->cpPixels) {
        if (raster->cFormat & (rwRASTERFORMATMIPMAP >> 8)) {
            if (ext)
                *levels = (ext->tex1 >> 2) + 1;
            else
                *levels = 1;
        } else
            *levels = 1;
    } else
        return FALSE;
    return TRUE;
}

/* Sum the native header, string chunks, raster metadata and pixel data. */
static RwBool SkyNativeTextureGetSize(RwUInt32 *size, RwTexture *texture, RwInt32 flags)
{
    RwUInt32 rasterSize;
    *size = sizeof(SkyNativeHeader) + CHUNK_HEADER_SIZE;
    *size += CHUNK_HEADER_SIZE + rwStringStreamGetSize(texture->name);
    *size += CHUNK_HEADER_SIZE + rwStringStreamGetSize(texture->mask);
    rasterSize = SKY_TEX_SIZE(SKYRASTER(texture->raster));
    *size += CHUNK_HEADER_SIZE + rasterSize;
    return TRUE;
}

/* Accept the front-to-back drawing hint. */
static RwBool SkyHintRenderFront2Back(void *out, void *in, RwInt32 flags)
{
    return TRUE;
}

/* Reject unsupported standard operations. */
static RwBool SkyNoStandard(void *out, void *in, RwInt32 flags)
{
    return FALSE;
}
