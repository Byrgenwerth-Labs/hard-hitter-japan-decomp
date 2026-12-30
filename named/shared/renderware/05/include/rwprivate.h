#ifndef RWPRIVATE_H
#define RWPRIVATE_H
#include "rwsdk.h"

/* Private type, field, constant and macro names are ours. The layouts and
 * callback signatures are inferred from the code in this executable. */
#define NULL ((void *)0)
#define TRUE 1
#define FALSE 0
#define RW_OFFSET(type, object, offset) ((type *)((RwUInt8 *)(object) + (offset)))
#define ENTRY(link, type, field) \
    ((type *)((RwUInt8 *)(link) - (RwUInt32)&((type *)0)->field))
#define NEGATE_VECTOR(dst, src) do { \
    (dst).x = -(src).x; \
    (dst).y = -(src).y; \
    (dst).z = -(src).z; \
} while (0)
#define LIST_INIT(list) do { \
    (list).link.next = &(list).link; \
    (list).link.prev = &(list).link; \
} while (0)
#define LIST_ADD(list, node) do { \
    (node).next = (list).link.next; \
    (node).prev = &(list).link; \
    (list).link.next->prev = &(node); \
    (list).link.next = &(node); \
} while (0)
#define UNLINK(node) do { \
    (node).prev->next = (node).next; \
    (node).next->prev = (node).prev; \
} while (0)

enum {
    WORLD_OBJECT = 7, WORLD_LEAF = -1, BUILD_LEAF = -2,
    WORLD_DEPTH = 64, COLL_DEPTH = 16, COLL_SPLIT = 0x80,
    MAT_MODULE = 0x501, MESH_MODULE, GEOM_MODULE, CLUMP_MODULE, LIGHT_MODULE,
    WORLD_MODULE = 0x507, WORLD_OBJ_MODULE = 0x509, SECTOR_MODULE = 0x50a,
    BIN_WORLD_MODULE = 0x50b
};
typedef struct WorldEntry {
    RpWorld *world;
    RwUInt32 size;
    RwLLLink link;
} WorldEntry;

typedef struct WorldGlobals {
    RwFreeList *entries;
    RwLinkList worlds;
} WorldGlobals;

typedef struct SectorSearch {
    const RpWorldSector *sector;
    RwBool found;
} SectorSearch;

extern RwGlobals ourGlobals;
extern RwInt32 rxPipelineGlobalsOffset;
extern RwPluginRegistry sectorTKList, worldTKList;

#define INIT_WORLD_OBJECT(world) do { \
    (world)->object.type = WORLD_OBJECT; \
    (world)->object.subType = 0; \
    (world)->object.flags = 0; \
    (world)->object.privateFlags = 0; \
    (world)->object.parent = NULL; \
} while (0)
#define CURRENT_WORLD ((RpWorld *)ourGlobals.curWorld)
#define CURRENT_CAMERA ((RwCamera *)ourGlobals.curCamera)
#define MALLOC(size) ourGlobals.memoryFuncs.rwmalloc(size)
#define FREE(ptr) ourGlobals.memoryFuncs.rwfree(ptr)
#define REALLOC(ptr, size) ourGlobals.memoryFuncs.rwrealloc(ptr, size)
#define WORLD_ERROR(args) do { \
    RwError error; \
    error.pluginID = rwID_WORLDPLUGIN; \
    error.errorCode = _rwerror args; \
    RwErrorSet(&error); \
} while (0)

RwInt32 _rwerror(RwInt32 code, ...);
RwError *RwErrorSet(RwError *);
RwFreeList *RwFreeListCreate(RwInt32, RwInt32, RwInt32);
RwBool RwFreeListDestroy(RwFreeList *);
RwInt32 rwPluginRegistryAddPlugin(RwPluginRegistry *, RwInt32, RwUInt32,
    RwPluginObjectConstructor, RwPluginObjectDestructor, RwPluginObjectCopy);
RwInt32 rwPluginRegistryAddPluginStream(RwPluginRegistry *, RwUInt32,
    RwPluginDataChunkReadCallBack, RwPluginDataChunkWriteCallBack, RwPluginDataChunkGetSizeCallBack);
RwInt32 rwPluginRegistryAddPluginStreamAlwaysCB(RwPluginRegistry *, RwUInt32,
    RwPluginDataChunkAlwaysCallBack);
RwInt32 rwPluginRegistryGetPluginOffset(const RwPluginRegistry *, RwUInt32);
const RwPluginRegistry *rwPluginRegistryInitObject(const RwPluginRegistry *, void *);
const RwPluginRegistry *rwPluginRegistryDeInitObject(const RwPluginRegistry *, void *);
RwInt32 RwEngineRegisterPlugin(RwInt32, RwUInt32, RwPluginObjectConstructor, RwPluginObjectDestructor);

#define MODULE_CALLBACKS(name) \
    void *name##Open(void *, RwInt32, RwInt32); \
    void *name##Close(void *, RwInt32, RwInt32)
MODULE_CALLBACKS(_rpSector);
MODULE_CALLBACKS(_rpMaterial);
MODULE_CALLBACKS(_rpMesh);
MODULE_CALLBACKS(_rpGeometry);
MODULE_CALLBACKS(_rpClump);
MODULE_CALLBACKS(_rpLight);
MODULE_CALLBACKS(_rpBinaryWorld);

RpMeshHeader *_rpMeshHeaderForAllMeshes(RpMeshHeader *, RpMeshCallBack, void *);
RpWorldSector *_rpWorldSectorInstancePolygon(const RpMaterialList *, RwUInt32,
    RpWorldSector *, RwInt32, RpWorldVertex *, RpMaterial **);
RpWorldSector *RpWorldSectorRender(RpWorldSector *);
RpWorldSector *_rpSectorDefaultRenderCallBack(RpWorldSector *);
RpWorld *RpWorldAddClump(RpWorld *, RpClump *);
RpWorld *RpWorldUnlock(RpWorld *);
RpWorld *RpWorldLock(RpWorld *);
RwBool RpWorldDestroy(RpWorld *);
RpWorld *RpWorldSetFlags(RpWorld *, RwUInt32);
void _rpWorldRegisterWorld(RpWorld *, RwUInt32);
void _rpWorldUnregisterWorld(RpWorld *);
RwBool _rpWorldFindBBox(RpWorld *, RwBBox *);
RwInt32 _rpCollSectorFindSize(const RpCollSector *);
RwBool _rpWorldObjRegisterExtensions(void);
RwBool _rxWorldDevicePluginAttach(void);
RwBool rpWorldPipelineOpen(void);
void rpWorldPipelineClose(void);
RxPipeline *RxPipelineExecute(RxPipeline *, void *, RwBool);
RwBool RwResourcesFreeResEntry(RwResEntry *);
RwBBox *RwBBoxInitialize(RwBBox *, const RwV3d *);
RwBBox *RwBBoxAddPoint(RwBBox *, const RwV3d *);
RwCamera *RwCameraForAllSectorsInFrustum(RwCamera *, RpWorldSectorCallBack, void *);
const RwSphere *_rpAtomicCalcWorldBoundingSphere(RpAtomic *);
RwBool _rpTieDestroy(RpTie *);
RwBool _rpLightTieDestroy(RpLightTie *);
RpMaterialList *_rpMaterialListInitialize(RpMaterialList *);
RpMaterialList *_rpMaterialListDeinitialize(RpMaterialList *);
RpBuildMesh *_rpBuildMeshCreate(RwUInt32);
RpBuildMesh *_rpBuildMeshAddTriangle(RpBuildMesh *, RpMaterial *, RwUInt32, RwUInt32, RwUInt32);
RwBool _rpBuildMeshDestroy(RpBuildMesh *);
RpMeshHeader *_rpMeshOptimise(RpBuildMesh *, RwUInt32);
RwBool _rpMeshDestroy(RpMeshHeader *);

typedef struct WorldCameraExt {
    RpWorldSector **sectors;
    RwInt32 capacity;
    RwInt32 count;
    RpWorld *world;
    RwCameraBeginUpdateFunc begin;
    RwCameraEndUpdateFunc end;
    RwObjectHasFrameSyncFunction sync;
} WorldCameraExt;

typedef struct WorldFrameExt {
    RpWorld *world;
    RwObjectHasFrameSyncFunction sync;
} WorldFrameExt;

typedef struct WorldClumpExt {
    RpWorld *world;
} WorldClumpExt;

typedef struct WorldObjectGlobals {
    RwFreeList *ties;
    RwFreeList *lightTies;
} WorldObjectGlobals;

typedef union RealBits {
    RwReal real;
    RwInt32 bits;
} RealBits;

#define OBJECT_PLUGIN(name) \
    RwInt32 name##RegisterPlugin(RwInt32, RwUInt32, RwPluginObjectConstructor, \
        RwPluginObjectDestructor, RwPluginObjectCopy)
OBJECT_PLUGIN(RwCamera);
OBJECT_PLUGIN(RpAtomic);
OBJECT_PLUGIN(RpClump);
OBJECT_PLUGIN(RpLight);
OBJECT_PLUGIN(RpGeometry);
OBJECT_PLUGIN(RpWorldSector);
RwInt32 RpGeometryRegisterPluginStream(RwUInt32, RwPluginDataChunkReadCallBack,
    RwPluginDataChunkWriteCallBack, RwPluginDataChunkGetSizeCallBack);
RwInt32 RpWorldSectorRegisterPluginStream(RwUInt32, RwPluginDataChunkReadCallBack,
    RwPluginDataChunkWriteCallBack, RwPluginDataChunkGetSizeCallBack);
RwBool _rpWorldPipeAttach(void);
RwFrame *RpLightGetFrame(const RpLight *);
RwInt32 RpLightGetType(const RpLight *);
RwStream *_rpMeshWrite(const RpMeshHeader *, const void *, RwStream *, const RpMaterialList *);
RpMeshHeader *_rpMeshRead(RwStream *, void *, RpMaterialList *);
RwInt32 _rpMeshSize(const RpMeshHeader *);
RwStream *_rpGeometryNativeWrite(RwStream *, const RpGeometry *);
RpGeometry *_rpGeometryNativeRead(RwStream *, RpGeometry *);
RwInt32 _rpGeometryNativeSize(const RpGeometry *);

/* Stream helpers and inferred module interfaces. */
void *memset(void *, int, unsigned int);
void *memcpy(void *, const void *, unsigned int);
RwStream *rwStreamWriteVersionedChunkHeader(RwStream *, RwUInt32, RwUInt32, RwUInt32);
RwUInt32 RwStreamRead(RwStream *, void *, RwUInt32);
RwStream *RwStreamSkip(RwStream *, RwUInt32);
RwStream *RwStreamReadReal(RwStream *, RwReal *, RwUInt32);
RwStream *RwStreamWrite(RwStream *, const void *, RwUInt32);
RwStream *RwStreamWriteReal(RwStream *, const RwReal *, RwUInt32);
RwStream *RwStreamWriteInt16(RwStream *, const RwInt16 *, RwUInt32);
void *RwMemNative32(void *, RwUInt32);
void *RwMemNative16(void *, RwUInt32);
void *RwMemLittleEndian32(void *, RwUInt32);
void *RwMemFloat32ToReal(void *, RwUInt32);
void *RwMemRealToFloat32(void *, RwUInt32);
RwInt32 rwPluginRegistryGetSize(const RwPluginRegistry *, const void *);
const RwPluginRegistry *rwPluginRegistryWriteDataChunks(const RwPluginRegistry *, RwStream *, const void *);
const RwPluginRegistry *rwPluginRegistryReadDataChunks(const RwPluginRegistry *, RwStream *, void *);
RwUInt32 _rpMaterialListStreamGetSize(const RpMaterialList *);
const RpMaterialList *_rpMaterialListStreamWrite(const RpMaterialList *, RwStream *);
RpMaterialList *_rpMaterialListStreamRead(RwStream *, RpMaterialList *);
RwUInt32 RpWorldGetFlags(const RpWorld *);
RwInt32 RpWorldSectorGetNumVertices(const RpWorldSector *);
RpWorld *RpWorldSetRenderOrder(RpWorld *, RpWorldRenderOrder);
RpWorld *RpWorldSetSectorRenderCallBack(RpWorld *, RpWorldSectorCallBackRender);
RpWorld *_rpWorldSetSurfaceProperties(RpWorld *, const RwSurfaceProperties *);
const RwSurfaceProperties *_rpWorldGetSurfaceProperties(const RpWorld *);
RwTexture *RpMaterialGetTexture(const RpMaterial *);
RpMaterial *RpMaterialSetTexture(RpMaterial *, RwTexture *);

/* Mesh storage inferred from _rpMeshOpen and the strip generators. */
typedef struct MeshGlobals {
    RwUInt16 serial;
    RwFreeList *strips;
    RwUInt8 primFromFlags[32];
    RwUInt8 flagsFromPrim[8];
} MeshGlobals;

typedef struct MeshMethods {
    RpMeshHeader empty;
    RpTriStripMeshCallBack generate;
    void *data;
} MeshMethods;

typedef struct Strip {
    RxVertexIndex *indices;
    RwUInt32 count, capacity;
    struct Strip *next;
} Strip;

typedef struct StripEdge {
    RxVertexIndex first, second;
    RwUInt32 triangle[2];
    struct StripEdge *next;
    RwUInt8 count, remaining;
    struct StripEdge *trialNext;
    RwUInt8 trialRemaining;
} StripEdge;

typedef struct StripEntry StripEntry;
typedef struct StripLinks {
    StripEdge *edges[3];
    StripEntry *next, *prev;
    RwUInt8 neighbours;
    RwBool used;
} StripLinks;

struct StripEntry {
    RwUInt32 index;
    StripLinks live, trial;
};
typedef struct StripBin {
    StripEntry *live, *trial;
} StripBin;
typedef struct StripPools {
    RwFreeList *entries, *edges;
} StripPools;

extern RwModuleInfo meshModule;
void qsort(void *, unsigned int, unsigned int, int (*)(const void *, const void *));
RwInt32 RwRasterGetFormat(const RwRaster *);
RpMeshHeader *RpTriStripMeshDefaultGenerate(RpBuildMesh *, void *);
RpMeshHeader *_rpTriListMeshGenerate(RpBuildMesh *, void *);

RxCluster *RxClusterLockWrite(RxPacket *, RwUInt32, RxPipelineNode *);
RwReal _rwV3dNormalize(RwV3d *, const RwV3d *);
float sqrtf(float);
#endif
