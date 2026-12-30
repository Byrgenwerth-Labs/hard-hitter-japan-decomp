#ifndef RWPRIVATE_H
#define RWPRIVATE_H

#include "rwsdk.h"

/* Private type, field and macro names are ours. Global symbols come from the ELF. */
#define NULL ((void *)0)
#define TRUE 1
#define FALSE 0
#define GLOBALS_SIZE 0x4000
extern RwUInt8 _rwMsbBit[256];
extern RwUInt8 ourGlobals[GLOBALS_SIZE];
#define GLOBALS ((RwGlobals *)ourGlobals)
#define MODULE_DATA(type, module) ((type *)(ourGlobals + (module).globalsOffset))

RwInt32 _rwerror(RwInt32 code, ...);
RwError *RwErrorSet(RwError *error);
RwError *RwErrorGet(RwError *error);

#define CORE_ERROR(args) do { \
    RwError error; \
    error.pluginID = rwID_COREPLUGIN; \
    error.errorCode = _rwerror args; \
    RwErrorSet(&error); \
} while (0)

#define RW_VERSION 0x304
#define RW_MIN_VERSION 0x301

typedef struct ChunkHeader {
    RwUInt32 type, length, version;
} ChunkHeader;

void *memcpy(void *dest, const void *src, size_t size);
RwUInt32 RwStreamRead(RwStream *, void *, RwUInt32);
RwStream *RwStreamWrite(RwStream *, const void *, RwUInt32);
RwStream *RwStreamSkip(RwStream *, RwUInt32);
void *RwMemLittleEndian32(void *, RwUInt32);
void *RwMemNative32(void *, RwUInt32);
RwStream *rwStreamWriteVersionedChunkHeader(RwStream *, RwUInt32, RwUInt32, RwUInt32);
RwBool rwStreamReadChunkHeader(RwStream *, RwUInt32 *, RwUInt32 *, RwUInt32 *);
RwStream *RwStreamReadInt32(RwStream *, RwInt32 *, RwUInt32);
RwStream *RwStreamWriteInt32(RwStream *, const RwInt32 *, RwUInt32);
#define WRITE_HEADER(stream, type, length) \
    rwStreamWriteVersionedChunkHeader(stream, type, length, RW_VERSION)

extern RwPluginRegistry cameraTKList, frameTKList, texDictTKList, textureTKList;
typedef struct FrameGlobals {
    RwFreeList *frames;
} FrameGlobals;
typedef struct CameraGlobals {
    RwFreeList *cameras;
} CameraGlobals;

RwInt32 rwPluginRegistryAddPlugin(RwPluginRegistry *, RwInt32, RwUInt32,
                                  RwPluginObjectConstructor, RwPluginObjectDestructor, RwPluginObjectCopy);
RwInt32 rwPluginRegistryGetPluginOffset(const RwPluginRegistry *, RwUInt32);
const RwPluginRegistry *rwPluginRegistryInitObject(const RwPluginRegistry *, void *);
const RwPluginRegistry *rwPluginRegistryDeInitObject(const RwPluginRegistry *, void *);
const RwPluginRegistry *rwPluginRegistryCopyObject(const RwPluginRegistry *, void *, const void *);
RwBool _rwPluginRegistryOpen(void);
void _rwPluginRegistryClose(void);
RwBool _rwStringOpen(void);
void _rwStringClose(void);
RwBool _rwMemoryOpen(RwMemoryFunctions *);
void _rwMemoryClose(void);
RwBool _rwFileSystemOpen(void);
void _rwFileSystemClose(void);
void *_rwFreeListAllocReal(RwFreeList *);
RwFreeList *_rwFreeListFreeReal(RwFreeList *, void *);
RwDevice *_rwDeviceGetHandle(void);
RwBool RwImageSetGamma(RwReal);
RwInt32 _rwPipeAttach(void);
RwInt32 RwEngineRegisterPlugin(RwInt32, RwUInt32, RwPluginObjectConstructor, RwPluginObjectDestructor);
RwBool _rwDeviceSystemRequest(RwDevice *, RwInt32, void *, void *, RwInt32);

/* Module numbers and per-instance storage from CorePluginAttach. */
enum CoreModuleID {
    MODULE_ERROR = 0x40f,
    MODULE_VECTOR = 0x401,
    MODULE_COLOR = 0x40d,
    MODULE_MATRIX = 0x402,
    MODULE_FRAME = 0x403,
    MODULE_STREAMMODULE = 0x404,
    MODULE_CAMERA = 0x405,
    MODULE_IMAGE = 0x406,
    MODULE_RASTER = 0x407,
    MODULE_TEXTURE = 0x408,
    MODULE_RENDERPIPELINE = 0x409,
    MODULE_IM3D = 0x40a,
    MODULE_RESOURCES = 0x40b
};
#define VECTOR_GLOBALS_SIZE 16
#define MATRIX_GLOBALS_SIZE 12
#define STREAMMODULE_GLOBALS_SIZE 4
#define IMAGE_GLOBALS_SIZE 0x220
#define RASTER_GLOBALS_SIZE 0x64
#define TEXTURE_GLOBALS_SIZE 0x30
#define RESOURCES_GLOBALS_SIZE 0x24

void *_rwErrorOpen(void *, RwInt32, RwInt32);
void *_rwErrorClose(void *, RwInt32, RwInt32);
void *_rwVectorOpen(void *, RwInt32, RwInt32);
void *_rwVectorClose(void *, RwInt32, RwInt32);
void *_rwColorOpen(void *, RwInt32, RwInt32);
void *_rwColorClose(void *, RwInt32, RwInt32);
void *_rwMatrixOpen(void *, RwInt32, RwInt32);
void *_rwMatrixClose(void *, RwInt32, RwInt32);
void *_rwFrameOpen(void *, RwInt32, RwInt32);
void *_rwFrameClose(void *, RwInt32, RwInt32);
void *_rwStreamModuleOpen(void *, RwInt32, RwInt32);
void *_rwStreamModuleClose(void *, RwInt32, RwInt32);
void *_rwCameraOpen(void *, RwInt32, RwInt32);
void *_rwCameraClose(void *, RwInt32, RwInt32);
void *_rwImageOpen(void *, RwInt32, RwInt32);
void *_rwImageClose(void *, RwInt32, RwInt32);
void *_rwRasterOpen(void *, RwInt32, RwInt32);
void *_rwRasterClose(void *, RwInt32, RwInt32);
void *_rwTextureOpen(void *, RwInt32, RwInt32);
void *_rwTextureClose(void *, RwInt32, RwInt32);
void *_rwRenderPipelineOpen(void *, RwInt32, RwInt32);
void *_rwRenderPipelineClose(void *, RwInt32, RwInt32);
void *_rwIm3DOpen(void *, RwInt32, RwInt32);
void *_rwIm3DClose(void *, RwInt32, RwInt32);
void *_rwResourcesOpen(void *, RwInt32, RwInt32);
void *_rwResourcesClose(void *, RwInt32, RwInt32);

#define RW_ALIGNMENT 16
#define ALIGNED_SIZE(type) ((sizeof(type) + RW_ALIGNMENT - 1) & ~(RW_ALIGNMENT - 1))
#define LINK_OWNER(link, type, field) ((type *)((RwUInt8 *)(link) - (size_t)&((type *)0)->field))

RwFreeList *RwFreeListCreate(RwInt32, RwInt32, RwInt32);
RwBool RwFreeListDestroy(RwFreeList *);
RwBool rwPluginRegistrySetStaticPluginsSize(RwPluginRegistry *, RwInt32);
void rwFrameInit(RwFrame *);
void rwFrameDeInit(RwFrame *);
void _rwFrameSyncHierarchyLTM(RwFrame *);
RwBool RwFrameDestroyHierarchy(RwFrame *);
RwInt32 RwFrameCount(const RwFrame *);
RwFrame *RwFrameAddChild(RwFrame *, RwFrame *);
RwMatrix *RwMatrixOrthoNormalize(RwMatrix *, const RwMatrix *);

/* The aligned matrix copy uses eight doubleword transfers. */
#define COPY_MATRIX(dest, src) do { \
    ((RwUInt64 *)(dest))[0] = ((const RwUInt64 *)(src))[0]; \
    ((RwUInt64 *)(dest))[1] = ((const RwUInt64 *)(src))[1]; \
    ((RwUInt64 *)(dest))[2] = ((const RwUInt64 *)(src))[2]; \
    ((RwUInt64 *)(dest))[3] = ((const RwUInt64 *)(src))[3]; \
    ((RwUInt64 *)(dest))[4] = ((const RwUInt64 *)(src))[4]; \
    ((RwUInt64 *)(dest))[5] = ((const RwUInt64 *)(src))[5]; \
    ((RwUInt64 *)(dest))[6] = ((const RwUInt64 *)(src))[6]; \
    ((RwUInt64 *)(dest))[7] = ((const RwUInt64 *)(src))[7]; \
} while (0)

void *RwMemRealToFloat32(void *, RwUInt32);
void *RwMemFloat32ToReal(void *, RwUInt32);
RwInt32 rwPluginRegistryAddPluginStream(RwPluginRegistry *, RwUInt32, RwPluginDataChunkReadCallBack,
                                         RwPluginDataChunkWriteCallBack, RwPluginDataChunkGetSizeCallBack);
RwInt32 rwPluginRegistryAddPluginStreamAlwaysCB(RwPluginRegistry *, RwUInt32, RwPluginDataChunkAlwaysCallBack);
RwInt32 rwPluginRegistryGetSize(const RwPluginRegistry *, const void *);
const RwPluginRegistry *rwPluginRegistryReadDataChunks(const RwPluginRegistry *, RwStream *, void *);
const RwPluginRegistry *rwPluginRegistryWriteDataChunks(const RwPluginRegistry *, RwStream *, const void *);
RwReal rwMatrixNormalError(const RwMatrix *);
RwReal rwMatrixOrthogonalError(const RwMatrix *);
RwReal rwMatrixDeterminant(const RwMatrix *);

typedef struct StreamFrame {
    RwV3d right, up, at, pos;
    RwInt32 parentIndex;
    RwUInt32 flags;
} StreamFrame;

#define SUPPORTED_VERSION(v) ((v) >= RW_MIN_VERSION && (v) <= RW_VERSION)
#define HEADER_SIZE sizeof(ChunkHeader)

void *memset(void *, int, size_t);
RwBool RwTextureGetMipmapping(void);
RwBool RwTextureGetAutoMipmapping(void);
RwBool RwTextureSetMipmapping(RwBool);
RwBool RwTextureSetAutoMipmapping(RwBool);
RwTexture *RwTextureSetAddressingU(RwTexture *, RwTextureAddressMode);
RwTexture *RwTextureSetAddressingV(RwTexture *, RwTextureAddressMode);
const RwTexDictionary *RwTexDictionaryForAllTextures(const RwTexDictionary *, RwTextureCallBack, void *);
const RwPluginRegistry *rwPluginRegistrySkipDataChunks(const RwPluginRegistry *, RwStream *);

typedef struct TextureSize {
    RwUInt32 size;
    RwBool success;
} TextureSize;

typedef struct TextureWriter {
    RwStream *stream;
    RwBool success;
} TextureWriter;

enum StandardFunction {
    STD_CAMERA_BEGIN = 1,
    STD_CAMERA_END = 10,
    STD_CAMERA_CLEAR = 21,
    STD_NATIVE_TEXTURE_SIZE = 25,
    STD_NATIVE_TEXTURE_READ = 26,
    STD_NATIVE_TEXTURE_WRITE = 27
};

RwReal sqrtf(RwReal);
RwReal RwIm2DGetNearScreenZ(void);
RwReal RwIm2DGetFarScreenZ(void);
RwRaster *RwRasterShowRaster(RwRaster *, void *, RwUInt32);
RwObjectHasFrame *rwObjectHasFrameSetFrame(RwObjectHasFrame *, RwFrame *);
void rwObjectHasFrameReleaseFrame(RwObjectHasFrame *);
void rwFrameSyncDirty(void);
void _rwPipeInitForCamera(RwCamera *);
RwBBox *RwBBoxCalculate(RwBBox *, const RwV3d *, RwInt32);

#endif
