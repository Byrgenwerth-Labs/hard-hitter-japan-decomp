#ifndef RWPRIVATE_H
#define RWPRIVATE_H
#include "rwsdk.h"

/* Private type, member and macro names are ours (guesses).
 * External identifiers follow the executable's symbols. */
#define NULL ((void *)0)
#define TRUE 1
#define FALSE 0

extern RwGlobals ourGlobals;
extern RwInt32 rxPipelineGlobalsOffset;
extern RwModuleInfo rxImmediModule;
#define RWPLUGIN(type, obj, offset) ((type *)((RwUInt8 *)(obj) + (offset)))
#define PIPES RWPLUGIN(rwPipeGlobals, &ourGlobals, rxPipelineGlobalsOffset)
#define IMMEDI RWPLUGIN(rwImmediGlobals, &ourGlobals, rxImmediModule.globalsOffset)
#define RWMALLOC(size) ourGlobals.memoryFuncs.rwmalloc(size)
#define RWFREE(ptr) ourGlobals.memoryFuncs.rwfree(ptr)
void *memset(void *, int, unsigned int);
void *memcpy(void *, const void *, unsigned int);
RwInt32 _rwerror(RwInt32, ...);
RwError *RwErrorSet(RwError *);
#define WORLDERROR(args) do { \
    RwError error; \
    error.pluginID = rwID_WORLDPLUGIN; \
    error.errorCode = _rwerror args; \
    RwErrorSet(&error); \
} while (0)

RxPipeline *RxPipelineCreate(void);
RxLockedPipe *RxPipelineLock(RxPipeline *);
RxLockedPipe *RxLockedPipeAddFragment(RxLockedPipe *, RwUInt32 *, RxNodeDefinition *, ...);
RxPipeline *RxLockedPipeUnlock(RxLockedPipe *);
void _rxPipelineDestroy(RxPipeline *);
RxPipelineNode *RxPipelineFindNodeByName(RxPipeline *, const RwChar *, RxPipelineNode *, RwUInt32 *);
#define RELEASEPIPE(pipe) { \
    if (pipe) { \
        _rxPipelineDestroy(pipe); \
        (pipe) = NULL; \
    } \
}
#ifdef BAPIPEW_C
RxNodeDefinition *RxNodeDefinitionGetTransform(void);
RxNodeDefinition *RxNodeDefinitionGetCullTriangle(void);
RxNodeDefinition *RxNodeDefinitionGetPreLight(void);
RxNodeDefinition *RxNodeDefinitionGetLight(void);
RxNodeDefinition *RxNodeDefinitionGetPostLight(void);
RxNodeDefinition *RxNodeDefinitionGetClipTriangle(void);
RxNodeDefinition *RxNodeDefinitionGetSubmitTriangle(void);
RxNodeDefinition *RxNodeDefinitionGetAtomicInstance(void);
RxNodeDefinition *RxNodeDefinitionGetAtomicEnumerateLights(void);
RxNodeDefinition *RxNodeDefinitionGetMaterialScatter(void);
RxNodeDefinition *RxNodeDefinitionGetWorldSectorInstance(void);
RxNodeDefinition *RxNodeDefinitionGetWorldSectorEnumerateLights(void);
#else
RxPipeline *RpMaterialGetDefaultRenderPipeline(void);
RxPipeline *RpWorldSetDefaultSectorInstancePipeline(RxPipeline *);
RxPipeline *RpAtomicSetDefaultInstancePipeline(RxPipeline *);
RxPipeline *RpMaterialSetDefaultRenderPipeline(RxPipeline *);
#endif
RxNodeDefinition *RxNodeDefinitionGetPS2MatInstance(void);
RxNodeDefinition *RxNodeDefinitionGetPS2MatBridge(void);
RxNodeDefinition *RxNodeDefinitionGetPS2Manager(RwInt32);
RxNodeDefinition *RxNodeDefinitionGetPS2ObjAllInOne(RxPS2ObjectType);
RwBool _rpCreatePlatformWorldSectorPipelines(void);
void _rpDestroyPlatformWorldSectorPipelines(void);
RwBool _rpCreatePlatformAtomicPipelines(void);
void _rpDestroyPlatformAtomicPipelines(void);
RwBool _rpCreatePlatformMaterialPipelines(void);
void _rpDestroyPlatformMaterialPipelines(void);
RwBool _fastIm3DPipesOpen(void);
void _fastIm3DPipesClose(void);

typedef struct rxSortVertex {
    RwUInt32 corner;
    RwInt16 material;
    RwUInt16 vertex;
} rxSortVertex;

typedef struct rxMeshCache {
    RwUInt32 count;
    RwResEntry *entries[1];
} rxMeshCache;
extern RwInt32 rwPip2GeometryOffset, rwPip2AtomicOffset, rwPip2WorldSectorOffset;
#define MESHCACHE(obj, offset) RWPLUGIN(rxMeshCache *, obj, offset)
void rpObjectDestroyMeshCache(rxMeshCache *);
rxMeshCache **rpObjectGetMeshCache(rxMeshCache **, RwUInt32);
RwBool RwResourcesFreeResEntry(RwResEntry *);
RwInt32 RpGeometryGetNumMorphTargets(const RpGeometry *);
RwInt32 RpGeometryRegisterPlugin(RwInt32, RwUInt32, RwPluginObjectConstructor,
                            RwPluginObjectDestructor, RwPluginObjectCopy);
RwInt32 RpAtomicRegisterPlugin(RwInt32, RwUInt32, RwPluginObjectConstructor,
                            RwPluginObjectDestructor, RwPluginObjectCopy);
RwInt32 RpWorldSectorRegisterPlugin(RwInt32, RwUInt32, RwPluginObjectConstructor,
                            RwPluginObjectDestructor, RwPluginObjectCopy);
RwInt32 RpAtomicSetStreamAlwaysCallBack(RwUInt32, RwPluginDataChunkAlwaysCallBack);
RwInt32 RpWorldSectorSetStreamAlwaysCallBack(RwUInt32, RwPluginDataChunkAlwaysCallBack);
enum { PS2_MESH_PLUGIN = 0x50f, VU_STRIDE = 4, VU_STRIP = 69, VU_LIST = 23,
       VIF_OFFSET = VU_STRIDE * VU_STRIP, VIF_DEFAULT = 481 };
extern RxClusterDefinition RxClPS2xyz, RxClPS2uv, RxClPS2rgba, RxClPS2normal;
RxPipelineNode *RxPipelineNodePS2ManagerGenerateCluster(RxPipelineNode *, RxClusterDefinition *, RxPS2ClusterType);
RxPipelineNode *RxPipelineNodePS2ManagerSetVUBufferSizes(RxPipelineNode *, RwUInt32, RwUInt32, RwUInt32);
RxPipelineNode *RxPipelineNodePS2ManagerSetPointListVUBufferSize(RxPipelineNode *, RwUInt32, RwUInt32);
RxPipelineNode *RxPipelineNodePS2MatInstanceGenerateCluster(RxPipelineNode *, RxClusterDefinition *, RxPS2ClusterType);
RxPipelineNode *RxPipelineNodePS2MatInstanceSetVUBufferSizes(RxPipelineNode *, RwUInt32, RwUInt32, RwUInt32);
RxPipelineNode *RxPipelineNodePS2MatInstanceSetPointListVUBufferSize(RxPipelineNode *, RwUInt32, RwUInt32);
RxPipelineNode *RxPipelineNodePS2ManagerSetVIFOffset(RxPipelineNode *, RwUInt32);
RxPipelineNode *RxNodePS2MatBridgeSetVIFOffset(RxPipelineNode *, RwUInt32);
RxPipelineNode *RxPipelineNodePS2ObjAllInOneSetGrouping(RxPipelineNode *, RwBool);
void RxPipelineNodePS2ObjAllInOneSetLighting(RxPipelineNode *, rxWorldLightingCallback);
RxPipeline *RwIm3DSetTransformPipeline(RxPipeline *);
RxPipeline *RwIm3DSetRenderPipeline(RxPipeline *, RwPrimitiveType);

typedef struct rxVertexRange {
    RwUInt16 first, last;
} rxVertexRange;
enum { CORNER_SHIFT = 30, CORNER_MASK = 3u << CORNER_SHIFT, MAX_VERTEX = 65535 };
void qsort(void *, unsigned int, unsigned int, int (*)(const void *, const void *));
RpGeometry *RpGeometryCreate(RwInt32, RwInt32, RwUInt32);
RpGeometry *RpGeometryLock(RpGeometry *, RwInt32);
RpGeometry *RpGeometryUnlock(RpGeometry *);
RwBool RpGeometryDestroy(RpGeometry *);
RwInt32 RpGeometryAddMorphTarget(RpGeometry *);
RpMorphTarget *RpGeometryGetMorphTarget(const RpGeometry *, RwInt32);
RwV3d *RpMorphTargetGetVertices(const RpMorphTarget *);
RwV3d *RpMorphTargetGetVertexNormals(const RpMorphTarget *);
RwRGBA *RpGeometryGetPreLightColors(const RpGeometry *);
RwTexCoords *RpGeometryGetVertexTexCoords(const RpGeometry *);
RwSphere *RpMorphTargetCalcBoundingSphere(const RpMorphTarget *, RwSphere *);
RpMorphTarget *RpMorphTargetSetBoundingSphere(RpMorphTarget *, const RwSphere *);
RpMaterialList *_rpMaterialListCopy(RpMaterialList *, const RpMaterialList *);
RpMaterial *_rpMaterialListGetMaterial(const RpMaterialList *, RwInt32);
RpMaterial *RpMaterialAddRef(RpMaterial *);
RwPluginRegEntry *_rpGeometryGetTKListFirstRegEntry(void);
extern RxExecutionContext gExecCtx;
extern RxClusterDefinition RxClLights, RxClObjSpace3DVertices, RxClIndices,
    RxClMeshState, RxClRenderState, RxClTriPlanes, RxClCamSpace3DVertices,
    RxClScrSpace2DVertices, RxClVSteps, RxClPS2DMASessionRecord, RxClPS2Mesh;
RxCluster *RxClusterLockWrite(RxPacket *, RwUInt32, RxPipelineNode *);
RxCluster *RxClusterResizeData(RxCluster *, RwUInt32);
RxCluster *RxClusterInitializeData(RxCluster *, RwUInt32, RwUInt32);
RxCluster *RxClusterSetExternalData(RxCluster *, void *, RwUInt32, RwUInt32);
RxPipelineNode *_rxEmbeddedPacketBetweenNodes(RxPipeline *, RxPipelineNode *, RwUInt32);
void _rxEmbeddedPacketBetweenPipelines(RxPipeline *, RxPipeline *);
void _rxPacketDestroy(RxPacket *);
void _rpWorldForAllGlobalLights(RpLightCallBack, void *);
void _rpWorldSectorForAllLocalLights(RpWorldSector *, RpLightCallBack, void *);
enum { LIGHT_BLOCK = 8, CLUSTER_EXTERNAL = 2, CLUSTER_MODIFIED = 4 };
#define ADVANCE(c) ((c)->currentData = (RwUInt8 *)(c)->currentData + (c)->stride)
#define SECTORS_OF(atomic, link) \
    for ((link) = (atomic)->llWorldSectorsInAtomic.link.next; \
         (link) != &(atomic)->llWorldSectorsInAtomic.link; (link) = (link)->next)
#define SECTOR_AT(link) (((RpTie *)((RwUInt8 *)(link) - \
    (RwUInt32)&((RpTie *)0)->lWorldSectorInAtomic))->worldSector)

/* Take ownership of the embedded packet passed to this node. */
static __inline__ RxPacket *takePacket(void)
{
    RxPipeline *pipe = gExecCtx.pipeline;
    if (pipe->embeddedPacketState == rxPKST_PENDING) {
        pipe->embeddedPacketState = rxPKST_INUSE;
        return pipe->embeddedPacket;
    }
    return NULL;
}

/* Map a node input to a cluster and rewind its read cursor. */
static __inline__ RxCluster *readCluster(RxPacket *packet, RwUInt32 input)
{
    RwInt32 slot = packet->inputToClusterSlot[input];
    if (slot != -1) {
        RxCluster *clusters = packet->clusters;
        clusters[slot].currentData = clusters[slot].data;
        return &packet->clusters[slot];
    }
    return NULL;
}

/* Dispose of a packet left over after a downstream node returns. */
static __inline__ void finishPacket(RxPipeline *pipe)
{
    if (pipe->embeddedPacketState > rxPKST_UNUSED) {
        pipe->embeddedPacketState = rxPKST_INUSE;
        _rxPacketDestroy(pipe->embeddedPacket);
    }
}

/* Send the packet through an output of this node. */
#define dispatchPacket(node, output) do { \
    RxPipeline *pipe = gExecCtx.pipeline; \
    if (gExecCtx.exitCode) { \
        RxPipelineNode *next = _rxEmbeddedPacketBetweenNodes(pipe, node, output); \
        if (next) { \
            if (!next->nodeDef->nodeMethods.nodeBody(next, &gExecCtx.params)) \
                gExecCtx.exitCode = FALSE; \
        } \
    } \
    finishPacket(pipe); \
} while (0)

/* Run the entry node of a second pipeline with the current packet. */
#define dispatchPipeline(destination) do { \
    RxPipeline *dest = (destination); \
    RxPipeline *pipe = gExecCtx.pipeline; \
    if (gExecCtx.exitCode) { \
        _rxEmbeddedPacketBetweenPipelines(pipe, dest); \
        gExecCtx.pipeline = dest; \
        if (!dest->nodes->nodeDef->nodeMethods.nodeBody(dest->nodes, &gExecCtx.params)) \
            gExecCtx.exitCode = FALSE; \
        gExecCtx.pipeline = pipe; \
    } \
    finishPacket(dest); \
} while (0)

/* Append a light, increasing cluster storage in blocks. */
static __inline__ void appendLight(void *data, RpLight *light)
{
    RxCluster *lights = data;
    if (lights->numUsed == lights->numAlloced)
        lights = RxClusterResizeData(lights, lights->numUsed + LIGHT_BLOCK);
    {
        RpLight **slot = (RpLight **)((RwUInt8 *)lights->data + lights->stride * lights->numUsed);
        lights->numUsed++;
        *slot = light;
    }
}

RwMatrix *RwMatrixCreate(void);
RwBool RwMatrixDestroy(RwMatrix *);
RpLightType RpLightGetType(const RpLight *);
RwReal sqrtf(RwReal);
void _rwApplyAmbientLight(RxPipelineNode *, RxPacket *, RpLight *, RwMatrix *, RwReal, RwSurfaceProperties *);
void _rwApplyDirectionalLight(RxPipelineNode *, RxPacket *, RpLight *, RwMatrix *, RwReal, RwSurfaceProperties *);
void _rwApplyPointLight(RxPipelineNode *, RxPacket *, RpLight *, RwMatrix *, RwReal, RwSurfaceProperties *);
void _rwApplySpotLight(RxPipelineNode *, RxPacket *, RpLight *, RwMatrix *, RwReal, RwSurfaceProperties *);
void _rwApplySpotSoftLight(RxPipelineNode *, RxPacket *, RpLight *, RwMatrix *, RwReal, RwSurfaceProperties *);

enum {
    MESH_PRIMITIVES = rpMESHHEADERTRISTRIP | rpMESHHEADERTRIFAN |
                      rpMESHHEADERLINELIST | rpMESHHEADERPOLYLINE,
    VU_DEFAULT_STRIP = 256, VU_DEFAULT_LIST = 64, VU_DEFAULT_POINTS = 256,
    DMA_ALIGN = 128, QWORD_BYTES = 16, DMA_MAX_COUNT = 65535,
    DMA_REFE = 0, DMA_CNT = 1, DMA_NEXT = 2, DMA_REF = 3,
    DMA_REFS = 4, DMA_CALL = 5, DMA_RET = 6, DMA_END = 7,
    DMA_ID_SHIFT = 28, DMA_ID_MASK = 7, VIF_NUM_SHIFT = 16
};
typedef struct rxClusterFormat {
    RwUInt32 attributes;
    RwInt32 words;
} rxClusterFormat;
typedef struct rxClusterStorage {
    void *data;
    RwUInt32 stride;
} rxClusterStorage;
typedef struct rxField {
    RwInt32 count;
    RwInt32 offset;
    RwInt16 skip;
    RwInt16 tailAdjust;
    RwUInt8 slot;
    RwUInt8 pad[3];
} rxField;
typedef struct rxBatch {
    RwInt32 size;
    RwInt32 maxBatches;
    rxField fields[CL_MAXCL];
} rxBatch;
typedef struct rxInstanceData {
    RwUInt32 numClusters;
    rxClusterFormat formats[CL_MAXCL];
    RwUInt32 inputs[CL_MAXCL];
    RxCluster *clusters[CL_MAXCL];
    RwInt32 primMask;
    RwInt32 stripBuffer, listBuffer, pointBuffer, stride;
    RwUInt32 flags;
    RwUInt8 opaque, numExternal, numFields, pad;
    rxBatch strip, list;
} rxInstanceData;
typedef struct rxInstanceInit {
    RxClusterDefinition *definitions[CL_MAXCL];
    RwInt32 stripBuffer, listBuffer, pointBuffer, stride, primMask;
} rxInstanceInit;
typedef struct rxBridgeData {
    RwUInt32 vifOffset;
    void **code;
} rxBridgeData;
typedef struct rxResourceData {
    RwUInt32 inUse;
    RwUInt32 queuedRefs;
    RwUInt128 *data;
    RwUInt32 serialNum;
    RwUInt16 textured, pad;
    RwUInt32 numVertices, meshFlags;
    RpMaterial *material;
    RwBool relocated;
    RwInt32 batchSize, maxBatches;
    rxClusterStorage storage[CL_MAXCL];
    rxField fields[CL_MAXCL];
} rxResourceData;
typedef struct rxPrimitiveInfo {
    RwUInt8 divisor[7], overlap[7];
} rxPrimitiveInfo;
typedef struct rxManagerData {
    RxNodePS2ObjAllInOneData object;
    rxInstanceData instance;
    rxBridgeData bridge;
    RxNodePS2ManagerInstanceCallBack callback;
    rxPrimitiveInfo primInfo;
} rxManagerData;
#define RESDATA(entry) ((rxResourceData *)((entry) + 1))
#define FIRST_MESH(header) RWPLUGIN(RpMesh, (header) + 1, (header)->firstMeshOffset)
#define ALIGN_PTR(p,a) ((void *)(((RwUInt32)(p) + ((a)-1)) & ~((a)-1)))
void _sweFlush(void);
void reDestroyCallback(RwResEntry *);
RwResEntry *_rwResourcesAllocateResEntry(void *, RwResEntry **, RwInt32, RwBool, RwResEntryDestroyNotify);
RwBool RwResourcesUseResEntry(RwResEntry *);
void SyncDCache(void *, void *);
RwInt32 _rpMaterialListFindMaterialIndex(const RpMaterialList *, const RpMaterial *);
RwStream *rwStreamWriteVersionedChunkHeader(RwStream *, RwUInt32, RwUInt32, RwUInt32);
RwStream *RwStreamWrite(RwStream *, const void *, RwUInt32);
RwUInt32 RwStreamRead(RwStream *, void *, RwUInt32);
RxPacket *RxPacketCreate(RxPipelineNode *);
RwBool _rwRabinsObjAllInOneCode(RxPS2DMASessionRecord *, RxNodePS2ObjAllInOneData *);
RwBool _rwIm3DObjAllInOneCode(RxPS2DMASessionRecord *, RxNodePS2ObjAllInOneData *);
RwBool _rwRabinsMatInstanceCode(RxPS2DMASessionRecord *, RxPS2Mesh *, rxInstanceData *);
RwBool _rwRabinsBridgeNodeCode(RxPS2DMASessionRecord *, RxPS2Mesh *, rxBridgeData *);
RwBool _rwPS2MatBridgePipelineNodeInit(RxPipelineNode *);
RwBool _rwPS2MatInstancePipelineNodeInit(RxPipelineNode *);
RwBool _rwPS2ObjAllInOnePipelineNodeInit(RxPipelineNode *);
RxPipelineNode *RxNodePS2MatBridgeSetVU1CodeArray(RxPipelineNode *, void **);
RxNodeDefinition *RxPipelineNodeCloneDefinition(RxPipelineNode *, RxClusterDefinition *);
void *RxPipelineNodeGetInitData(RxPipelineNode *);
void *RxPipelineNodeCreateInitData(RxPipelineNode *, RwUInt32);
extern RwChar RxPS2AttributeSet[];
int strcmp(const char *, const char *);
char *strcpy(char *, const char *);
RpInterpolator *RpAtomicGetInterpolator(RpAtomic *);
RwInt32 RpGeometryGetNumVertices(const RpGeometry *);

/* The manager temporarily exposes one stage at the start of privateData. */
typedef struct rxInstanceFirst {
    rxInstanceData instance;
    RxNodePS2ObjAllInOneData object;
    rxBridgeData bridge;
    RxNodePS2ManagerInstanceCallBack callback;
    rxPrimitiveInfo primInfo;
} rxInstanceFirst;
typedef struct rxBridgeFirst {
    rxBridgeData bridge;
    RxNodePS2ObjAllInOneData object;
    rxInstanceData instance;
    RxNodePS2ManagerInstanceCallBack callback;
    rxPrimitiveInfo primInfo;
} rxBridgeFirst;
typedef struct rxMeshGlobals {
    RwUInt8 reserved[39];
    RwUInt8 primFlags[256];
} rxMeshGlobals;
typedef struct rxSingleMesh {
    RpMeshHeader header;
    RpMesh mesh;
} rxSingleMesh;
extern RwModuleInfo meshModule;
extern RwUInt32 sweCircAllocBlockSize;
enum { MAX_MANAGER_CLUSTERS = 16, IM3D_OVERHEAD = 168 };
#define COPY_STAGES(to, from) { \
    (to)->bridge = (from)->bridge; \
    (to)->instance = (from)->instance; \
    (to)->object = (from)->object; \
    (to)->callback = (from)->callback; \
    (to)->primInfo = (from)->primInfo; \
}

typedef struct rxCameraExt {
    RwUInt8 reserved[96];
    RwFrustumPlane planes[6];
} rxCameraExt;
typedef struct rxLightContext {
    RwSurfaceProperties *surface;
    RwMatrix inverse;
    RwReal scale;
} rxLightContext;
typedef struct rxLightColor {
    RwReal red, green, blue;
    RpLightType type;
} rxLightColor;
typedef union rxQuadWord {
    RwUInt128 quad;
    RwUInt64 halves[2];
    RwUInt32 words[4];
    RwReal reals[4];
} rxQuadWord;
enum {
    LIGHT_LIMIT = 28, EMPTY_LIGHT_WORDS = 2, VU_LIGHT_BASE = 976,
    SKY_CLIP = 2, SKY_LIST = 4, SKY_LINE = 16, SKY_ALT_CLIP = 8,
    PRIM_GOURAUD = 8, PRIM_TEXTURE = 16, PRIM_ALPHA = 64,
    VIF_STCYCL_4 = 0x01000404, VIF_BASE = 0x03000000, VIF_OFFSET_CMD = 0x02000000
};
extern RwInt32 skyCameraExt;
extern RwUInt8 skyTransType;
extern RwUInt64 skyPrim_State;
extern RwUInt128 nullLightBlock[EMPTY_LIGHT_WORDS];
extern RwRGBAReal surfLightCoeffs;
const RwRGBAReal *RpLightGetColor(const RpLight *);
RwFrame *RpLightGetFrame(const RpLight *);
RwSphere *_rpAtomicCalcWorldBoundingSphere(RpAtomic *);
RwBool openVU1SetupPkt(RwPrimitiveType, RwUInt32, RwMatrix *, void *, RwUInt32);
RxPacket *_rwInitMeshPacket(RxPacket *, RxPipelineNode *, RxPS2DMASessionRecord *,
                           RxPS2Mesh *, RpMesh *, RwResEntry **);
void _rxWorldLightingDefaultCallback(RxPS2ObjectType, void *, RwSurfaceProperties *, rxWorldApplyLightFunc);
#define CURRENT_CAMERA ((RwCamera *)ourGlobals.curCamera)
#define CURRENT_WORLD ((RpWorld *)ourGlobals.curWorld)
#define DOT(a,b) ((a).x*(b).x + (a).y*(b).y + (a).z*(b).z)
/* Pack the two doublewords of a DMA command. */
static __inline__ RwUInt128 QWORD(RwUInt64 lo, RwUInt64 hi)
{
    rxQuadWord value;
    value.halves[0] = lo;
    value.halves[1] = hi;
    return value.quad;
}
#define DWORD(lo,hi) ((RwUInt64)(RwUInt32)(lo) | ((RwUInt64)(RwUInt32)(hi) << 32))

extern RwUInt128 *sweLocalPacket;
extern RwUInt32 sweDebugMark;
extern RwUInt64 skyTest_1, skyTex1_1, skyClamp_1;
extern RwUInt32 skyUserSwitch1, skyUserSwitch2;
extern RwBool skyVertexAlpha, skyAlphaTex, skyTSClipperMode, skyTLClipperMode;
extern RwRaster *skyTextureRaster;
extern void *skyVU1Transforms[32], *skyUploadedCode;
extern rxQuadWord gifTagPrim128;
extern RwUInt128 skyClipVect1, skyClipVect2;
RwUInt32 RpWorldGetFlags(const RpWorld *);
void sweFinaliseOpenLocalPkt(RwUInt32, RwInt32);
void sweOpenLocalPkt(RwUInt32, RwInt32);
void skyTexCacheAccessRaster(RwRaster *, RwBool);
void _rwSkySetRenderState(RwRenderState, void *);
void _sweProcrastinatedAddURef(rxResourceData *);
void _sweAddPkt(RwResEntry *, RwUInt32);
enum {
    SKY_LOCAL = 1, SKY_VIF_PACKET = 0x88000501u, SKY_IM3D_PACKET = 0x88000083u,
    GS_TEST_1 = 0x47, GS_TEX1_1 = 0x14, GS_CLAMP_1 = 8, GIF_AD = 14,
    GS_FILTER_MASK = 0x1e0, VU_MATERIAL_BASE = 1018, MATERIAL_QWORDS = 6,
    GS_MAG_LINEAR = 1 << 5, GS_MIN_SHIFT = 6, GS_ALPHA_TEST = 1,
    GS_CLAMP_U = 1, GS_CLAMP_V = 4, GIF_PRIM_MASK = 0x7ff, GIF_PRIM_SHIFT = 15,
    SKY_MODE_MASK = 7
};
/* Guess for the original expression, based on the two scale factors in the bridge. */
#define GS_COLOR_SCALE (128.1f / (255.0f * 255.0f))
#define GS_SURFACE_SCALE 255.000015f
#define GIF_AD_THREE 0x1000000000008003ULL
#define VIF_END_TAG 0xf0000000u

extern void *circAllocator;
void *circularMalloc(void *, RwUInt32, RwInt32);
enum { VIF_MARK = 0x07000000, VIF_UNSIGNED = 0x4000, VIF_RELATIVE = 0x8000,
       VIF_UNPACK_NORMAL = 0x6a000000, VIF_STCYCL = 0x01000100,
       VIF_ITOP = 0x04000000, VIF_STMOD = 0x05000000, VIF_MSCNT = 0x17000000,
       VIF_MSCALF = 0x15000000, VIF_FLUSH = 0x11000000, VIF_FLUSHA = 0x13000000,
       VIF_MSKPATH3 = 0x06000000, VIF_MASK_PATH = 0x8000, NORMAL_MAX = 127, BLACK_OPAQUE = 0xff000000u,
       STRIP_OVERLAP = 2, MAX_DIAGNOSTIC = 256, CLUSTER_NAME_SIZE = 32 };
#define VIF_FORMAT_MASK 0xff000000u
#define CLUSTER_FILL(data,i) \
    (((data)->formats[i].attributes & (CL_ATTRIB_REQUIRED | CL_ATTRIB_DONT_FILL)) == CL_ATTRIB_REQUIRED)
#define PACK_RGBA(c) ((RwUInt32)(c).red | ((RwUInt32)(c).green << 8) | \
                      ((RwUInt32)(c).blue << 16) | ((RwUInt32)(c).alpha << 24))
typedef struct rxIndexWalk {
    const RxVertexIndex *indices;
    const RwUInt8 *indexShift, *vertexShift, *advance;
    RwUInt32 transitions, initial, overlap;
} rxIndexWalk;

typedef struct rxAtomicMesh {
    RxVertexIndex *indices;
    RwUInt32 numIndices;
    RxObjSpace3DVertex *vertices;
    RwUInt32 numVertices, stride;
    RpMaterial *material;
    RpMesh *source;
} rxAtomicMesh;
typedef struct rxSectorMesh {
    RxVertexIndex *indices;
    RxTriPlane *planes;
    RwUInt32 numIndices;
    RxObjSpace3DVertex *vertices;
    RwUInt32 numVertices, stride;
    RpMaterial *material;
    RpMesh *source;
} rxSectorMesh;
typedef struct rxAtomicRep {
    RwUInt32 serial;
    rxAtomicMesh meshes[1];
} rxAtomicRep;
typedef struct rxSectorRep {
    RwUInt32 serial;
    rxSectorMesh meshes[1];
} rxSectorRep;
const RwSurfaceProperties *RpMaterialGetSurfaceProperties(const RpMaterial *);
RwTexture *RpMaterialGetTexture(const RpMaterial *);
const RwRGBA *RpMaterialGetColor(const RpMaterial *);
RwReal fabsf(RwReal);
#define VERT_AT(base, index, stride) RWPLUGIN(RxObjSpace3DVertex, base, (index) * (stride))
#define NEXT_VERT(v, stride) ((v) = RWPLUGIN(RxObjSpace3DVertex, v, stride))
#define VERT_OFFSET(member) ((RwUInt32)&((RxObjSpace3DVertex *)0)->member)
#define LERP_VECTOR(dst, a, b, t) { \
    (dst).x = (b).x - (a).x; \
    (dst).y = (b).y - (a).y; \
    (dst).z = (b).z - (a).z; \
    (dst).x *= (t); (dst).y *= (t); (dst).z *= (t); \
    (dst).x += (a).x; (dst).y += (a).y; (dst).z += (a).z; \
}
#endif
