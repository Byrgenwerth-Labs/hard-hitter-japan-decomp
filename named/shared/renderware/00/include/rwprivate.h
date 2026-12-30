#ifndef RWPRIVATE_H
#define RWPRIVATE_H

#include "rwsdk.h"

/* Private type, field and macro names are ours. Symbol names come from the ELF. */
#define NULL ((void *)0)
#define TRUE 1
#define FALSE 0

void *memcpy(void *, const void *, unsigned int);
void *memset(void *, int, unsigned int);
unsigned int strlen(const char *);
float sqrtf(float);
float sinf(float);
float cosf(float);
float acosf(float);
float atan2f(float, float);
float fabsf(float);

extern RwGlobals ourGlobals;
#define RwMalloc(size) ourGlobals.memoryFuncs.rwmalloc(size)
#define RwFree(ptr) ourGlobals.memoryFuncs.rwfree(ptr)
#define RwFreeListAlloc(list) ourGlobals.memoryAlloc(list)
#define RwFreeListFree(list, ptr) ourGlobals.memoryFree(list, ptr)
RwFreeList *RwFreeListCreate(RwInt32, RwInt32, RwInt32);
RwBool RwFreeListDestroy(RwFreeList *);

RwInt32 RwEngineRegisterPlugin(RwInt32, RwUInt32, RwPluginObjectConstructor,
                               RwPluginObjectDestructor);
RwInt32 RpAtomicRegisterPlugin(RwInt32, RwUInt32, RwPluginObjectConstructor,
                               RwPluginObjectDestructor, RwPluginObjectCopy);
RwInt32 RpAtomicRegisterPluginStream(RwUInt32, RwPluginDataChunkReadCallBack,
                                     RwPluginDataChunkWriteCallBack, RwPluginDataChunkGetSizeCallBack);
RwInt32 RpGeometryGetNumVertices(const RpGeometry *);
RpAtomic *RpAtomicGetInstancePipeline(const RpAtomic *, RxPipeline **);
RpAtomic *RpAtomicSetInstancePipeline(RpAtomic *, RxPipeline *);

RwStream *RwStreamReadInt32(RwStream *, RwInt32 *, RwUInt32);
RwStream *RwStreamReadReal(RwStream *, RwReal *, RwUInt32);
RwStream *RwStreamWriteInt32(RwStream *, const RwInt32 *, RwUInt32);
RwStream *RwStreamWriteReal(RwStream *, const RwReal *, RwUInt32);
RwStream *rwStreamWriteVersionedChunkHeader(RwStream *, RwUInt32, RwUInt32, RwUInt32);

#define SKIN_PLUGIN_ID 0x116
#define SKIN_STREAM_VERSION 0x304

typedef struct SkinGlobals {
    RwInt32 offset;
    RwFreeList *skins;
    RwFreeList *animations;
} SkinGlobals;
extern SkinGlobals RpSkinAtomicGlobals;
#define ATOMIC_SKIN(obj) (*(RpSkin **)((RwUInt8 *)(obj) + RpSkinAtomicGlobals.offset))

RwBool rpSkinMBInitAtomic(RpAtomic *);
RwBool rpSkinMBPluginAttach(void);
void rpSkinMBPipelineDestroy(void);
RwInt32 RpSkinAnimStreamGetSize(const RpSkinAnim *);

RwInt32 _rwerror(RwInt32, ...);
RwError *RwErrorSet(RwError *);
#define RW_ERROR(id, args) do { \
    RwError error; \
    error.pluginID = (id); \
    error.errorCode = _rwerror args; \
    RwErrorSet(&error); \
} while (0)
RwUInt32 RwStreamRead(RwStream *, void *, RwUInt32);
RwStream *RwStreamWrite(RwStream *, const void *, RwUInt32);
RwImage *RwImageCreate(RwInt32, RwInt32, RwInt32);
RwImage *RwImageAllocatePixels(RwImage *);
RwImage *RwImageFreePixels(RwImage *);
RwUInt8 *RwImageGetPixels(const RwImage *);
RwRGBA *RwImageGetPalette(const RwImage *);

/* libpng 1.0.5 interface used here. Only the leading fields of the
 * library-owned state are accessed. Names for these declarations are ours. */
typedef struct PngInfo PngInfo;
typedef struct PngColor {
    RwUInt8 red, green, blue;
} PngColor;
typedef struct PngState {
    RwInt32 jmpbuf[11];
    void (*error_fn)();
    void (*warning_fn)();
    void *error_ptr;
    void (*write_data_fn)();
    void (*read_data_fn)();
    void *io_ptr;
} PngState;

int setjmp(RwInt32 *);
PngState *png_create_read_struct_2(const char *, void *, void (*)(), void (*)(), void *,
                                   void *(*)(PngState *, RwUInt32), void (*)(PngState *, void *));
PngState *png_create_write_struct_2(const char *, void *, void (*)(), void (*)(), void *,
                                    void *(*)(PngState *, RwUInt32), void (*)(PngState *, void *));
PngInfo *png_create_info_struct(PngState *);
void png_destroy_read_struct(PngState **, PngInfo **, PngInfo **);
void png_destroy_write_struct(PngState **, PngInfo **);
void png_error(PngState *, const char *);
void png_set_write_fn(PngState *, void *, void (*)(), void (*)());
void png_set_read_fn(PngState *, void *, void (*)());
void png_set_IHDR(PngState *, PngInfo *, RwUInt64, RwUInt64, int, int, int, int, int);
int png_get_IHDR(PngState *, PngInfo *, RwUInt64 *, RwUInt64 *, int *, int *, int *, int *, int *);
void png_set_PLTE(PngState *, PngInfo *, PngColor *, int);
int png_get_PLTE(PngState *, PngInfo *, PngColor **, int *);
void png_set_tRNS(PngState *, PngInfo *, RwUInt8 *, int, void *);
int png_get_tRNS(PngState *, PngInfo *, RwUInt8 **, int *, void **);
void png_write_info(PngState *, PngInfo *);
void png_write_image(PngState *, RwUInt8 **);
void png_write_end(PngState *, PngInfo *);
void png_read_info(PngState *, PngInfo *);
void png_read_image(PngState *, RwUInt8 **);
void png_read_end(PngState *, PngInfo *);
int png_get_valid(PngState *, PngInfo *, RwUInt64);
void png_set_strip_16(PngState *);
void png_set_packing(PngState *);
void png_set_gray_1_2_4_to_8(PngState *);
void png_set_gray_to_rgb(PngState *);
void png_set_filler(PngState *, RwUInt32, int);

RwReal RwV3dNormalize(RwV3d *, const RwV3d *);
#define RW_PI 3.14159265358979323846f
#define VEC_DOT(a, b) ((a).x * (b).x + (a).y * (b).y + (a).z * (b).z)
#define VEC_SCALE(dst, v, s) do { \
    (dst).x = (v).x * (s); \
    (dst).y = (v).y * (s); \
    (dst).z = (v).z * (s); \
} while (0)
#define VEC_CROSS(dst, a, b) do { \
    (dst).x = (a).y * (b).z - (a).z * (b).y; \
    (dst).y = (a).z * (b).x - (a).x * (b).z; \
    (dst).z = (a).x * (b).y - (a).y * (b).x; \
} while (0)
#define VEC_ADD_SCALED(dst, v, s) do { \
    (dst).x += (v).x * (s); \
    (dst).y += (v).y * (s); \
    (dst).z += (v).z * (s); \
} while (0)
#define QUAT_PRODUCT(dst, a, b) do { \
    (dst).real = (a).real * (b).real - VEC_DOT((a).imag, (b).imag); \
    VEC_CROSS((dst).imag, (a).imag, (b).imag); \
    VEC_ADD_SCALED((dst).imag, (b).imag, (a).real); \
    VEC_ADD_SCALED((dst).imag, (a).imag, (b).real); \
} while (0)

typedef struct CharsetBuffer {
    RwBool open;
    RtCharset *charset;
    RwUInt32 count;
    RwIm2DVertex *vertices;
    RwImVertexIndex *indices;
} CharsetBuffer;

typedef struct GlyphBounds {
    RwInt32 left, top, right, bottom;
} GlyphBounds;

float ceilf(float);
RwBool RwRenderStateGet(RwRenderState, void *);
RwBool RwIm2DRenderIndexedPrimitive(RwPrimitiveType, RwIm2DVertex *, RwInt32,
                                   RwImVertexIndex *, RwInt32);

/* PS2 skin pipeline types. Names are ours. Resource prefix beyond
 * RwResEntry and manager callback field names are guesses. */
typedef struct SkinPipelines {
    RxPipeline *material;
    RxPipeline *object;
    RxPipeline *manager;
} SkinPipelines;

typedef struct SkinResource {
    RwResEntry entry;
    RwUInt32 platformHeader[3];
    RwUInt32 serialNum;
} SkinResource;

typedef struct SkinInstanceData {
    RxPS2Mesh *mesh;
    RxPS2DMASessionRecord *session;
    RpSkinVector *weights;
} SkinInstanceData;

extern RxExecutionContext gExecCtx;
extern RxClusterDefinition RxClPS2xyz, RxClPS2uv, RxClPS2rgba, RxClPS2normal, RxClPS2user1;
extern RxClusterDefinition RxClPS2DMASessionRecord, RxClPS2Mesh;
extern RwUInt128 rpskinnulltransform[], rpskintrans[], rpcullskintrans[];
extern RwUInt128 *vucode[16];
extern RwUInt128 *sweLocalPacket;
void sweFinaliseOpenLocalPkt(RwUInt32, RwInt32);
int printf(const char *, ...);
RpMaterial *RpMaterialSetRenderPipeline(RpMaterial *, RxPipeline *);
RxPipeline *RxPipelineCreate(void);
RxLockedPipe *RxPipelineLock(RxPipeline *);
RxPipeline *RxLockedPipeUnlock(RxLockedPipe *);
RxLockedPipe *RxLockedPipeAddFragment(RxLockedPipe *, RwUInt32 *, RxNodeDefinition *, ...);
RxPipelineNode *RxPipelineFindNodeByName(RxPipeline *, const RwChar *, RxPipelineNode *, RwInt32 *);
RxNodeDefinition *RxNodeDefinitionGetPS2MatInstance(void);
RxNodeDefinition *RxNodeDefinitionGetPS2MatBridge(void);
RxNodeDefinition *RxNodeDefinitionGetPS2Manager(RxPS2ObjectType);
RxNodeDefinition *RxNodeDefinitionGetPS2ObjAllInOne(RxPS2ObjectType);
RwBool RxPipelineNodePS2MatInstanceGenerateCluster(RxPipelineNode *, RxClusterDefinition *, RxPS2ClusterType);
RwBool RxPipelineNodePS2ManagerGenerateCluster(RxPipelineNode *, RxClusterDefinition *, RxPS2ClusterType);
RwBool RxPipelineNodePS2MatInstanceSetVUBufferSizes(RxPipelineNode *, int, int, int);
RwBool RxPipelineNodePS2ManagerSetVUBufferSizes(RxPipelineNode *, int, int, int);
RwBool RxNodePS2MatBridgeSetVIFOffset(RxPipelineNode *, RwUInt32);
RwBool RxNodePS2MatBridgeSetVU1CodeArray(RxPipelineNode *, RwUInt128 **);
RwBool RxPipelineNodePS2ManagerSetVIFOffset(RxPipelineNode *, RwUInt32);
RwBool RxPipelineNodePS2ManagerSetVU1CodeArray(RxPipelineNode *, RwUInt128 **);
RwBool RxPipelineNodePS2ManagerSetInstanceCallBack(RxPipelineNode *, RxNodePS2ManagerInstanceCallBack);
RwBool RxPipelineNodePS2ObjAllInOneSetLighting(RxPipelineNode *, RwBool);
RxPipelineNode *_rxEmbeddedPacketBetweenNodes(RxPipeline *, RxPipelineNode *, RwUInt32);
void _rxPacketDestroy(RxPacket *);
void _rxPipelineDestroy(RxPipeline *);

/* Locate a mapped cluster and rewind its data cursor. */
static inline RxCluster *skinInputCluster(RxPacket *packet, RwUInt32 input)
{
    RwInt32 slot = packet->inputToClusterSlot[input];
    if (slot != -1) {
        packet->clusters[slot].currentData = packet->clusters[slot].data;
        return &packet->clusters[slot];
    }
    return NULL;
}

#endif
