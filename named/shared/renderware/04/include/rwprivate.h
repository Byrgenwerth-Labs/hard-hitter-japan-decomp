#ifndef RWPRIVATE_H
#define RWPRIVATE_H

#include "rwsdk.h"

/* Private type, field and macro names absent from the symbols are ours. */
#define NULL ((void *)0)
#define TRUE 1
#define FALSE 0
#define rwOBJECTSBLOCK 20
#define rwCHUNKHEADERSIZE 12
#define rwVERSION 0x304
#define rwBASEVERSION 0x301
#define VALIDVERSION(v) ((v) >= rwBASEVERSION && (v) <= rwVERSION)
#define rpLIGHT 3
#define rpLIGHTCOSVERSION 0x303
#define rwMAXCHANNEL 255
#define rwOBJECTTYPEMASK 0xff
#define rwOBJECTFLAGSMASK 0xff
#define RwObjectInitialize(obj, kind, subtype, mask, priv) do { \
    (obj)->type = (kind); \
    (obj)->subType = (subtype); \
    (obj)->flags = (mask); \
    (obj)->privateFlags = (priv); \
    (obj)->parent = NULL; \
} while (0)

typedef struct rpLightGlobals {
    RwFreeList *lightFreeList;
} rpLightGlobals;

typedef struct rpMaterialGlobals {
    RwFreeList *materialFreeList;
} rpMaterialGlobals;

extern RwUInt8 ourGlobals[16384];
#define RwEngineInstance ((RwGlobals *)ourGlobals)
#define MODULEGLOBALS(type, module) ((type *)(ourGlobals + (module).globalsOffset))
#define RwMalloc(bytes) RwEngineInstance->memoryFuncs.rwmalloc(bytes)
#define RwRealloc(ptr, bytes) RwEngineInstance->memoryFuncs.rwrealloc(ptr, bytes)
#define RwFree(ptr) RwEngineInstance->memoryFuncs.rwfree(ptr)
#define RwFreeListAlloc(pool) RwEngineInstance->memoryAlloc(pool)
#define RwFreeListFree(pool, obj) RwEngineInstance->memoryFree(pool, obj)
#define RwLinkListInitialize(list) do { \
    (list)->link.next = &(list)->link; \
    (list)->link.prev = &(list)->link; \
} while (0)
#define RwLLLinkInitialize(link) ((link)->next = (link)->prev = NULL)
#define RwLLLinkRemove(link) do { \
    (link)->prev->next = (link)->next; \
    (link)->next->prev = (link)->prev; \
} while (0)
#define RwLinkListAdd(list, entry) do { \
    (entry)->next = (list)->link.next; \
    (entry)->prev = &(list)->link; \
    (list)->link.next->prev = (entry); \
    (list)->link.next = (entry); \
} while (0)
#define WORLDERROR(code, args...) do { \
    RwError error; \
    error.pluginID = rwID_WORLDPLUGIN; \
    error.errorCode = _rwerror(code, ## args); \
    RwErrorSet(&error); \
} while (0)
#define WRITEHEADER(stream, id, size) rwStreamWriteVersionedChunkHeader(stream, id, size, rwVERSION)

void *memset(void *, int, unsigned int);
float cosf(float);
float acosf(float);
float sqrtf(float);

RwInt32 _rwerror(RwInt32 code, ...);
RwError *RwErrorSet(RwError *error);
RwFreeList *RwFreeListCreate(RwInt32 size, RwInt32 count, RwInt32 alignment);
RwBool RwFreeListDestroy(RwFreeList *list);
RwFreeList *RwFreeListForAllUsed(RwFreeList *list, RwFreeListCallBack callback, void *data);
RwObjectHasFrame *rwObjectHasFrameReleaseFrame(RwObjectHasFrame *object);
RwObjectHasFrame *rwObjectHasFrameSetFrame(RwObjectHasFrame *object, RwFrame *frame);
RwBool RwResourcesFreeResEntry(RwResEntry *entry);

RwInt32 rwPluginRegistryAddPlugin(RwPluginRegistry *, RwInt32, RwUInt32,
    RwPluginObjectConstructor, RwPluginObjectDestructor, RwPluginObjectCopy);
RwInt32 rwPluginRegistryAddPluginStream(RwPluginRegistry *, RwUInt32,
    RwPluginDataChunkReadCallBack, RwPluginDataChunkWriteCallBack, RwPluginDataChunkGetSizeCallBack);
RwInt32 rwPluginRegistryAddPluginStreamAlwaysCB(RwPluginRegistry *, RwUInt32,
    RwPluginDataChunkAlwaysCallBack);
RwInt32 rwPluginRegistryGetPluginOffset(const RwPluginRegistry *, RwUInt32);
const RwPluginRegistry *rwPluginRegistryInitObject(const RwPluginRegistry *, void *);
const RwPluginRegistry *rwPluginRegistryDeInitObject(const RwPluginRegistry *, void *);
const RwPluginRegistry *rwPluginRegistryCopyObject(const RwPluginRegistry *, void *, const void *);
RwInt32 rwPluginRegistryGetSize(const RwPluginRegistry *, const void *);
const RwPluginRegistry *rwPluginRegistryReadDataChunks(const RwPluginRegistry *, RwStream *, void *);
const RwPluginRegistry *rwPluginRegistryWriteDataChunks(const RwPluginRegistry *, RwStream *, const void *);

RwStream *rwStreamWriteVersionedChunkHeader(RwStream *, RwUInt32, RwUInt32, RwUInt32);
RwStream *RwStreamWriteInt32(RwStream *stream, const RwInt32 *data, RwUInt32 bytes);
RwStream *RwStreamReadInt32(RwStream *stream, RwInt32 *data, RwUInt32 bytes);
RwStream *RwStreamWrite(RwStream *, const void *, RwUInt32);
RwUInt32 RwStreamRead(RwStream *, void *, RwUInt32);
RwStream *RwStreamSkip(RwStream *, RwUInt32);
void *RwMemLittleEndian32(void *, RwUInt32);
void *RwMemNative32(void *, RwUInt32);
void *RwMemRealToFloat32(void *, RwUInt32);
void *RwMemFloat32ToReal(void *, RwUInt32);

RwInt32 RpLightGetType(const RpLight *light);
RwUInt32 RpLightGetFlags(const RpLight *light);
RwUInt32 RpLightStreamGetSize(const RpLight *light);
RwTexture *RwTextureAddRef(RwTexture *texture);
RwUInt32 RwTextureStreamGetSize(const RwTexture *texture);
RwTexture *RwTextureStreamRead(RwStream *stream);
const RwTexture *RwTextureStreamWrite(const RwTexture *texture, RwStream *stream);
RpMaterial *RpMaterialCreate(void);
RwBool RpMaterialDestroy(RpMaterial *material);
RpMaterial *RpMaterialAddRef(RpMaterial *material);
RpMaterial *RpMaterialSetTexture(RpMaterial *material, RwTexture *texture);
RpMaterial *RpMaterialSetColor(RpMaterial *material, const RwRGBA *color);
RpMaterial *RpMaterialSetSurfaceProperties(RpMaterial *material, const RwSurfaceProperties *props);
void _rpMaterialSetDefaultSurfaceProperties(const RwSurfaceProperties *props);
RwUInt32 RpMaterialStreamGetSize(const RpMaterial *material);
RpMaterial *RpMaterialStreamRead(RwStream *stream);
const RpMaterial *RpMaterialStreamWrite(const RpMaterial *material, RwStream *stream);

RpMaterialList *_rpMaterialListInitialize(RpMaterialList *list);
RpMaterialList *_rpMaterialListDeinitialize(RpMaterialList *list);
RpMaterial *_rpMaterialListGetMaterial(const RpMaterialList *list, RwInt32 index);
RwInt32 _rpMaterialListAppendMaterial(RpMaterialList *list, RpMaterial *material);
RwInt32 _rpMaterialListFindMaterialIndex(const RpMaterialList *list, const RpMaterial *material);
RwUInt32 _rpMaterialListStreamGetSize(const RpMaterialList *list);
RpMaterialList *_rpMaterialListStreamRead(RwStream *stream, RpMaterialList *list);
const RpMaterialList *_rpMaterialListStreamWrite(const RpMaterialList *list, RwStream *stream);

#define rpNOMATERIAL (-1)
#define rpBOUNDEXPANSION 1.001f
RwBBox *RwBBoxCalculate(RwBBox *, const RwV3d *, RwInt32);
RwReal _rwV3dNormalize(RwV3d *, const RwV3d *);
RpBuildMesh *_rpBuildMeshCreate(RwUInt32 capacity);
RwBool _rpBuildMeshDestroy(RpBuildMesh *mesh);
RwBool _rpMeshDestroy(RpMeshHeader *header);
RpBuildMesh *_rpBuildMeshAddTriangle(RpBuildMesh *mesh, RpMaterial *material,
    RwInt32 first, RwInt32 second, RwInt32 third);
RpMeshHeader *_rpMeshOptimise(RpBuildMesh *mesh, RwUInt32 flags);
RpMeshHeader *_rpMeshHeaderForAllMeshes(RpMeshHeader *header, RpMeshCallBack callback, void *data);

RpGeometry *RpGeometryCreate(RwInt32 numVertices, RwInt32 numTriangles, RwUInt32 flags);
RpGeometry *RpGeometryCreateSpace(RwReal radius);
RpGeometry *RpGeometryLock(RpGeometry *geometry, RwInt32 lockMode);
RpGeometry *RpGeometryUnlock(RpGeometry *geometry);
RpGeometry *RpGeometryRemoveMorphTarget(RpGeometry *geometry, RwInt32 index);
RwBool RpGeometryDestroy(RpGeometry *geometry);
RpGeometry *_rpGeometryAddRef(RpGeometry *geometry);
RpMaterial *RpGeometryTriangleGetMaterial(const RpGeometry *, const RpTriangle *);
RwUInt32 RpGeometryStreamGetSize(const RpGeometry *geometry);
const RpGeometry *RpGeometryStreamWrite(const RpGeometry *geometry, RwStream *stream);
RpGeometry *RpGeometryStreamRead(RwStream *stream);

typedef struct rpMeshGlobals {
    RwUInt16 nextSerial;
    RwUInt8 reserved[6]; /* Unknown fields before the first conversion table. */
    RwUInt8 flagsToPrim[31]; /* guess: the reverse table begins at byte 39 */
    RwUInt8 primToFlags[7];
} rpMeshGlobals;

typedef struct rpMeshChunkHeader {
    RwInt32 flags;
    RwInt32 numMeshes;
    RwInt32 totalIndices;
} rpMeshChunkHeader;

typedef struct rpMeshChunk {
    RwInt32 numIndices;
    RwInt32 materialIndex;
} rpMeshChunk;

extern RwModuleInfo meshModule;
#define rpTRILIST 0
#define rpINDEXBLOCK 256
#define rpMESHESPERBLOCK 50
RpMeshHeader *_rpMeshRead(RwStream *, const void *object, const RpMaterialList *);
RwStream *_rpMeshWrite(const RpMeshHeader *, const void *object, RwStream *, const RpMaterialList *);
RwUInt32 _rpMeshSize(const RpMeshHeader *, const void *object);

RwTexture *RpMaterialGetTexture(const RpMaterial *material);
const RwRGBA *RpMaterialGetColor(const RpMaterial *material);
const RwSurfaceProperties *RpMaterialGetSurfaceProperties(const RpMaterial *material);
const RpMaterial *RpMaterialGetRenderPipeline(const RpMaterial *material, RxPipeline **pipeline);
RpMaterial *RpMaterialSetRenderPipeline(RpMaterial *material, RxPipeline *pipeline);

#define rpATOMIC 1
#define rpCLUMP 2
#define rpCLUMPSPERBLOCK 10
#define rpGEOMETRYLISTVERSION 0x304
#define rpERRATOMICNOFRAME 5 /* guess: world error for cloning an unframed atomic */
#define RwOffsetOf(type, member) ((RwUInt32)&((type *)0)->member)
#define LINKOBJECT(link, type, member) \
    ((type *)((RwUInt8 *)(link) - RwOffsetOf(type, member)))
#define RwV3dAdd(out, a, b) do { \
    (out)->x = (a)->x + (b)->x; \
    (out)->y = (a)->y + (b)->y; \
    (out)->z = (a)->z + (b)->z; \
} while (0)
#define RwV3dSub(out, a, b) do { \
    (out)->x = (a)->x - (b)->x; \
    (out)->y = (a)->y - (b)->y; \
    (out)->z = (a)->z - (b)->z; \
} while (0)
#define RwV3dScale(out, v, factor) do { \
    (out)->x = (v)->x * (factor); \
    (out)->y = (v)->y * (factor); \
    (out)->z = (v)->z * (factor); \
} while (0)
#define DOT(v, w) ((v)->x * (w)->x + (v)->y * (w)->y + (v)->z * (w)->z)
#define RwSqrt(out, value) do { *(out) = sqrtf(value); } while (0)
#define MAXIMUM(a, b) ((a) < (b) ? (b) : (a))

typedef struct rpClumpGlobals {
    RwFreeList *atomicFreeList;
    RwFreeList *clumpFreeList;
} rpClumpGlobals;

typedef struct rpGeometryList {
    RpGeometry **geometries;
    RwInt32 numGeometries;
} rpGeometryList;

typedef struct rpClumpWriteData {
    RwStream *stream;
    rwFrameList frames;
    rpGeometryList geometries;
    RwBool success;
} rpClumpWriteData;

typedef struct rpClumpCloneData {
    RpClump *source;
    RpClump *clone;
    RwBool success;
} rpClumpCloneData;

typedef struct rpAtomicChunk {
    RwInt32 frameIndex;
    RwInt32 geometryIndex;
    RwUInt32 flags;
    RwUInt32 unused;
} rpAtomicChunk;

typedef struct rpOldAtomicChunk {
    RwInt32 frameIndex;
    RwUInt32 flags;
    RwUInt32 unused;
} rpOldAtomicChunk;

extern RwInt32 rxPipelineGlobalsOffset;
RxPipeline *RxPipelineExecute(RxPipeline *, void *, RwBool);
RwBool RwFrameDirty(const RwFrame *);
RwFrame *RwFrameGetRoot(const RwFrame *);
RwBool RwFrameDestroyHierarchy(RwFrame *);
RwFrame *rwFrameCloneAndLinkClones(RwFrame *);
RwFrame *rwFramePurgeClone(RwFrame *);
rwFrameList *rwFrameListInitialize(rwFrameList *, RwFrame *);
rwFrameList *rwFrameListDeinitialize(rwFrameList *);
RwBool rwFrameListFindFrame(const rwFrameList *, const RwFrame *, RwInt32 *);
rwFrameList *rwFrameListStreamRead(RwStream *, rwFrameList *);
const rwFrameList *rwFrameListStreamWrite(const rwFrameList *, RwStream *);
RwUInt32 rwFrameListStreamGetSize(const rwFrameList *);
RpAtomic *RpAtomicCreate(void);
RwBool RpAtomicDestroy(RpAtomic *atomic);
RpAtomic *RpAtomicSetGeometry(RpAtomic *atomic, RpGeometry *geometry, RwUInt32 flags);
RwUInt32 RpAtomicStreamGetSize(const RpAtomic *atomic);
RpClump *RpClumpCreate(void);
RpClump *RpClumpAddAtomic(RpClump *clump, RpAtomic *atomic);
RwInt32 RpClumpGetNumAtomics(RpClump *clump);

#define rpGEOMETRY 8
#define rpERRGEOMETRYORDER 0x8000001d /* guess: unsorted material groups in stream */
typedef struct rpMorphChunk {
    RwSphere sphere;
    RwBool points;
    RwBool normals;
} rpMorphChunk;

RwStream *RwStreamReadReal(RwStream *, RwReal *, RwUInt32);
RwStream *RwStreamWriteReal(RwStream *, const RwReal *, RwUInt32);
const RpGeometry *RpGeometryIsCorrectlySorted(const RpGeometry *, RwBool *);

#endif
