#include "rwprivate.h"

static RwPluginRegistry atomicTKList = { sizeof(RpAtomic), sizeof(RpAtomic) };
static RwPluginRegistry clumpTKList = { sizeof(RpClump), sizeof(RpClump) };
static RwModuleInfo clumpModule;
#define CLUMPGLOBALS MODULEGLOBALS(rpClumpGlobals, clumpModule)
#define ATOMICFROMLINK(link) LINKOBJECT(link, RpAtomic, inClumpLink)

static void ClumpTidyDestroyClump(void *object, void *data);
static void ClumpTidyDestroyAtomic(void *object, void *data);
static RpAtomic *CountAtomic(RpAtomic *atomic, void *data);
static RwObjectHasFrame *AtomicSync(RwObjectHasFrame *object);
static RpAtomic *AtomicDefaultRenderCallBack(RpAtomic *atomic);
static RpAtomic *ClumpAtomicCloneAndAttach(RpAtomic *atomic, void *data);
static RpClump *ClumpCallBack(RpClump *clump, void *data);
static RpAtomic *DestroyClumpAtomic(RpAtomic *atomic, void *data);
static RpAtomic *ClumpAtomicAddSize(RpAtomic *atomic, void *data);

/* Look for an existing reference, optionally returning its list index. */
static inline RwBool GeometryListFind(const rpGeometryList *list,
                                      const RpGeometry *geometry, RwInt32 *index)
{
    RwInt32 i;
    for (i = 0; i < list->numGeometries; i++) {
        if (list->geometries[i] == geometry) {
            if (index)
                *index = i;
            return TRUE;
        }
    }
    return FALSE;
}

/* Retain one copy of every distinct geometry used by the clump. */
static inline rpGeometryList *GeometryListInitialize(rpGeometryList *list, RpClump *clump)
{
    RwInt32 count;
    RpGeometry **next;
    RwLLLink *link, *end;
    count = RpClumpGetNumAtomics(clump);
    if (count > 0) {
        list->geometries = RwMalloc(count * sizeof(RpGeometry *));
        if (!list->geometries) {
            WORLDERROR(E_RW_NOMEM, count * sizeof(RpGeometry *));
            return NULL;
        }
    } else {
        list->geometries = NULL;
    }
    list->numGeometries = 0;
    next = list->geometries;
    link = clump->atomicList.link.next;
    end = &clump->atomicList.link;
    for (; link != end; link = link->next) {
        RpGeometry *geometry = ATOMICFROMLINK(link)->geometry;
        if (!GeometryListFind(list, geometry, NULL)) {
            _rpGeometryAddRef(geometry);
            *next++ = geometry;
            list->numGeometries++;
        }
    }
    return list;
}

/* Drop temporary geometry references after processing the atomics. */
static inline void GeometryListDeinitialize(rpGeometryList *list)
{
    RwInt32 i;
    if (list->numGeometries) {
        for (i = 0; i < list->numGeometries; i++)
            RpGeometryDestroy(list->geometries[i]);
        RwFree(list->geometries);
    }
}

/* Count the geometry list structure and its nested chunks. */
static inline RwUInt32 GeometryListSize(const rpGeometryList *list)
{
    RwUInt32 size = sizeof(RwInt32) + rwCHUNKHEADERSIZE;
    RwInt32 i;
    for (i = 0; i < list->numGeometries; i++)
        size += rwCHUNKHEADERSIZE + RpGeometryStreamGetSize(list->geometries[i]);
    return size;
}

/* Write the shared geometries in list order. */
static const rpGeometryList *GeometryListStreamWrite(const rpGeometryList *list, RwStream *stream)
{
    RwInt32 count, i;
    if (!WRITEHEADER(stream, rwID_GEOMETRYLIST, GeometryListSize(list)))
        return NULL;
    if (!WRITEHEADER(stream, rwID_STRUCT, sizeof(count)))
        return NULL;
    count = list->numGeometries;
    RwMemLittleEndian32(&count, sizeof(count));
    if (!RwStreamWrite(stream, &count, sizeof(count)))
        return NULL;
    for (i = 0; i < list->numGeometries; i++) {
        const RpGeometry *geometry = list->geometries[i];
        if (!RpGeometryStreamWrite(geometry, stream))
            return NULL;
    }
    return list;
}

/* Read the geometry count and the corresponding geometry chunks. */
static rpGeometryList *GeometryListStreamRead(RwStream *stream, rpGeometryList *list)
{
    RwUInt32 size, version;
    RwInt32 count, i;
    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, &version))
        return NULL;
    if (VALIDVERSION(version)) {
        if (RwStreamRead(stream, &count, sizeof(count)) != sizeof(count))
            return NULL;
        RwMemNative32(&count, sizeof(count));
        list->numGeometries = count;
        if (count > 0) {
            list->geometries = RwMalloc(count * sizeof(RpGeometry *));
            if (!list->geometries) {
                WORLDERROR(E_RW_NOMEM, count * sizeof(RpGeometry *));
                return NULL;
            }
        } else {
            list->geometries = NULL;
        }
        for (i = 0; i < count; i++) {
            if (!RwStreamFindChunk(stream, rwID_GEOMETRY, NULL, &version))
                return NULL;
            if (!VALIDVERSION(version))
                return NULL;
            list->geometries[i] = RpGeometryStreamRead(stream);
            if (!list->geometries[i])
                return NULL;
        }
    } else {
        WORLDERROR(E_RW_BADVERSION);
        return NULL;
    }
    return list;
}

/* Write a standalone atomic or an atomic referring to the clump's shared data. */
static RpAtomic *ClumpAtomicStreamWrite(RpAtomic *atomic, void *data)
{
    rpClumpWriteData *write = data;
    rpAtomicChunk info;
    if (!write->geometries.numGeometries) {
        if (!WRITEHEADER(write->stream, rwID_ATOMIC, RpAtomicStreamGetSize(atomic))) {
            write->success = FALSE;
            return NULL;
        }
    } else {
        RwUInt32 size = sizeof(info) + 2 * rwCHUNKHEADERSIZE +
                        rwPluginRegistryGetSize(&atomicTKList, atomic);
        if (!WRITEHEADER(write->stream, rwID_ATOMIC, size)) {
            write->success = FALSE;
            return NULL;
        }
    }
    if (!WRITEHEADER(write->stream, rwID_STRUCT, sizeof(info)))
        return NULL;
    info.flags = atomic->object.object.flags;
    info.unused = 0;
    if (write->frames.numFrames &&
        !rwFrameListFindFrame(&write->frames, atomic->object.object.parent, &info.frameIndex)) {
        write->success = FALSE;
        return NULL;
    }
    if (write->geometries.numGeometries &&
        !GeometryListFind(&write->geometries, atomic->geometry, &info.geometryIndex)) {
        write->success = FALSE;
        return NULL;
    }
    RwMemLittleEndian32(&info, sizeof(info));
    if (!RwStreamWrite(write->stream, &info, sizeof(info))) {
        write->success = FALSE;
        return NULL;
    }
    if (!write->geometries.numGeometries && !RpGeometryStreamWrite(atomic->geometry, write->stream)) {
        write->success = FALSE;
        return NULL;
    }
    if (!rwPluginRegistryWriteDataChunks(&atomicTKList, write->stream, atomic)) {
        write->success = FALSE;
        return NULL;
    }
    return atomic;
}

/* Read either atomic layout and resolve its frame and geometry. */
static RpAtomic *ClumpAtomicStreamRead(RwStream *stream, const rwFrameList *frames,
                                       const rpGeometryList *geometries)
{
    RwUInt32 size, version;
    RpAtomic *atomic;
    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, &version)) {
        WORLDERROR(E_RW_READ);
        return NULL;
    }
    if (VALIDVERSION(version)) {
        rpOldAtomicChunk old;
        if (version >= rpGEOMETRYLISTVERSION) {
            rpAtomicChunk info;
            memset(&info, 0, sizeof(info));
            if (size != RwStreamRead(stream, &info, size)) {
                WORLDERROR(E_RW_READ);
                return NULL;
            }
            RwMemNative32(&info, sizeof(info));
            atomic = RpAtomicCreate();
            if (!atomic)
                return NULL;
            atomic->object.object.flags = info.flags;
            if (frames->numFrames)
                RpAtomicSetFrame(atomic, frames->frames[info.frameIndex]);
            if (geometries->numGeometries)
                RpAtomicSetGeometry(atomic, geometries->geometries[info.geometryIndex], 0);
            else {
                RpGeometry *geometry;
                if (!RwStreamFindChunk(stream, rwID_GEOMETRY, NULL, &version)) {
                    RpAtomicDestroy(atomic);
                    WORLDERROR(E_RW_READ);
                    return NULL;
                }
                if (VALIDVERSION(version)) {
                    geometry = RpGeometryStreamRead(stream);
                    if (!geometry) {
                        RpAtomicDestroy(atomic);
                        WORLDERROR(E_RW_READ);
                        return NULL;
                    }
                } else {
                    RpAtomicDestroy(atomic);
                    WORLDERROR(E_RW_BADVERSION);
                    return NULL;
                }
                RpAtomicSetGeometry(atomic, geometry, 0);
                RpGeometryDestroy(geometry);
            }
        } else {
            memset(&old, 0, sizeof(old));
            if (size != RwStreamRead(stream, &old, size)) {
                WORLDERROR(E_RW_READ);
                return NULL;
            }
            RwMemNative32(&old, sizeof(old));
            atomic = RpAtomicCreate();
            if (!atomic)
                return NULL;
            atomic->object.object.flags = old.flags;
            if (frames->numFrames)
                RpAtomicSetFrame(atomic, frames->frames[old.frameIndex]);
            {
                RpGeometry *geometry;
                if (!RwStreamFindChunk(stream, rwID_GEOMETRY, NULL, &version)) {
                    RpAtomicDestroy(atomic);
                    WORLDERROR(E_RW_READ);
                    return NULL;
                }
                if (VALIDVERSION(version)) {
                    geometry = RpGeometryStreamRead(stream);
                    if (!geometry) {
                        RpAtomicDestroy(atomic);
                        WORLDERROR(E_RW_READ);
                        return NULL;
                    }
                } else {
                    RpAtomicDestroy(atomic);
                    WORLDERROR(E_RW_BADVERSION);
                    return NULL;
                }
                RpAtomicSetGeometry(atomic, geometry, 0);
                RpGeometryDestroy(geometry);
            }
        }
        if (!rwPluginRegistryReadDataChunks(&atomicTKList, stream, atomic)) {
            WORLDERROR(E_RW_READ);
            return NULL;
        }
        return atomic;
    }
    WORLDERROR(E_RW_BADVERSION);
    return NULL;
}

/* Interpolate the local bounds, falling back to the first target for bad indices. */
void _rpAtomicResyncInterpolatedSphere(RpAtomic *atomic)
{
    RpGeometry *geometry = atomic->geometry;
    RpInterpolator *interp = &atomic->interpolator;
    if (geometry) {
        RwInt32 start = interp->startMorphTarget;
        RwInt32 end = interp->endMorphTarget;
        RwInt32 count = geometry->numMorphTargets;
        if (start == end || start >= count || end >= count) {
            if (start >= count || end >= count)
                atomic->boundingSphere = geometry->morphTarget[0].boundingSphere;
            else
                atomic->boundingSphere = geometry->morphTarget[start].boundingSphere;
        } else {
            RpMorphTarget *a = &geometry->morphTarget[start];
            RpMorphTarget *b = &geometry->morphTarget[end];
            RwReal factor = interp->recipTime * interp->position;
            atomic->boundingSphere.radius = (b->boundingSphere.radius - a->boundingSphere.radius) *
                                            factor + a->boundingSphere.radius;
            RwV3dSub(&atomic->boundingSphere.center, &b->boundingSphere.center, &a->boundingSphere.center);
            RwV3dScale(&atomic->boundingSphere.center, &atomic->boundingSphere.center, factor);
            RwV3dAdd(&atomic->boundingSphere.center, &atomic->boundingSphere.center, &a->boundingSphere.center);
        }
        interp->flags &= ~rpINTERPOLATORDIRTYSPHERE;
        atomic->object.object.privateFlags |= rpATOMICPRIVATEWORLDBOUNDDIRTY;
    }
}

/* Transform the local sphere using the longest axis of the frame matrix. */
const RwSphere *_rpAtomicCalcWorldBoundingSphere(RpAtomic *atomic)
{
    RwFrame *frame = atomic->object.object.parent;
    if (atomic->interpolator.flags & rpINTERPOLATORDIRTYSPHERE)
        _rpAtomicResyncInterpolatedSphere(atomic);
    if (RwFrameDirty(frame) || (atomic->object.object.privateFlags & rpATOMICPRIVATEWORLDBOUNDDIRTY)) {
        RwMatrix *matrix = RwFrameGetLTM(frame);
        RwReal scale;
        RwV3dTransformPoints(&atomic->worldBoundingSphere.center, &atomic->boundingSphere.center,
                             1, matrix);
        {
            const RwV3d *x = &matrix->right;
            const RwV3d *y = &matrix->up;
            const RwV3d *z = &matrix->at;
            RwReal right = DOT(x, x);
            RwReal up = DOT(y, y);
            RwReal at = DOT(z, z);
            scale = MAXIMUM(up, at);
            scale = MAXIMUM(right, scale);
            RwSqrt(&scale, scale);
        }
        atomic->worldBoundingSphere.radius = atomic->boundingSphere.radius * scale;
        atomic->object.object.privateFlags &= ~rpATOMICPRIVATEWORLDBOUNDDIRTY;
    }
    return &atomic->worldBoundingSphere;
}

/* Allocate an unattached atomic with default rendering and interpolation. */
RpAtomic *RpAtomicCreate(void)
{
    RpAtomic *atomic = RwFreeListAlloc(CLUMPGLOBALS->atomicFreeList);
    if (!atomic)
        return NULL;
    RwObjectInitialize(&atomic->object.object, rpATOMIC, 0,
                       rpATOMICCOLLISIONTEST | rpATOMICRENDER, rpATOMICPRIVATEWORLDBOUNDDIRTY);
    atomic->object.sync = AtomicSync;
    atomic->repEntry = NULL;
    RpAtomicSetFrame(atomic, NULL);
    atomic->geometry = NULL;
    atomic->boundingSphere.radius = 0.0f;
    atomic->boundingSphere.center.x = 0.0f;
    atomic->boundingSphere.center.y = 0.0f;
    atomic->boundingSphere.center.z = 0.0f;
    atomic->worldBoundingSphere.radius = 0.0f;
    atomic->worldBoundingSphere.center.x = 0.0f;
    atomic->worldBoundingSphere.center.y = 0.0f;
    atomic->worldBoundingSphere.center.z = 0.0f;
    atomic->renderCallBack = AtomicDefaultRenderCallBack;
    atomic->interpolator.startMorphTarget = 0;
    atomic->interpolator.endMorphTarget = 0;
    atomic->interpolator.time = 1.0f;
    atomic->interpolator.recipTime = 1.0f;
    atomic->interpolator.position = 0.0f;
    atomic->interpolator.flags = rpINTERPOLATORDIRTYINSTANCE | rpINTERPOLATORDIRTYSPHERE;
    RwLLLinkInitialize(&atomic->inClumpLink);
    atomic->clump = NULL;
    RwLinkListInitialize(&atomic->llWorldSectorsInAtomic);
    atomic->pipeline = NULL;
    rwPluginRegistryInitObject(&atomicTKList, atomic);
    return atomic;
}

/* Save the next link before invoking a callback that may destroy the atomic. */
static inline RpClump *ClumpVisitAtomics(RpClump *clump, RpAtomicCallBack callback, void *pData)
{
    RwLLLink *link = clump->atomicList.link.next;
    RwLLLink *end = &clump->atomicList.link;
    while (link != end) {
        RpAtomic *atomic = ATOMICFROMLINK(link);
        RwLLLink *next = link->next;
        if (!callback(atomic, pData))
            return clump;
        link = next;
    }
    return clump;
}

/* Insert an atomic at the head of the clump list. */
static inline RpClump *ClumpLinkAtomic(RpClump *clump, RpAtomic *atomic)
{
    RwLinkListAdd(&clump->atomicList, &atomic->inClumpLink);
    atomic->clump = clump;
    return clump;
}

/* Release clump plugins, atomics and the frame hierarchy. */
static inline RwBool ClumpRelease(RpClump *clump)
{
    rwPluginRegistryDeInitObject(&clumpTKList, clump);
    ClumpVisitAtomics(clump, DestroyClumpAtomic, NULL);
    if (clump->object.parent)
        RwFrameDestroyHierarchy(clump->object.parent);
    RwFreeListFree(CLUMPGLOBALS->clumpFreeList, clump);
    return TRUE;
}

/* Set up a new clump's links, default callback and plugin storage. */
static inline RpClump *ClumpInitialize(RpClump *clump)
{
    RwObjectInitialize(&clump->object, rpCLUMP, 0, 0, 0);
    RwLinkListInitialize(&clump->atomicList);
    RwLLLinkInitialize(&clump->inWorldLink);
    clump->callback = ClumpCallBack;
    rwPluginRegistryInitObject(&clumpTKList, clump);
    return clump;
}

/* Allocate and initialize an empty clump. */
static inline RpClump *ClumpAllocate(void)
{
    RpClump *clump = RwFreeListAlloc(CLUMPGLOBALS->clumpFreeList);
    if (!clump)
        return NULL;
    return ClumpInitialize(clump);
}

/* Total the frame and geometry lists, atomic chunks and clump extensions. */
RwUInt32 RpClumpStreamGetSize(RpClump *clump)
{
    rwFrameList frames;
    rpGeometryList geometries;
    RwUInt32 size = rwCHUNKHEADERSIZE + sizeof(RpClumpChunkInfo);

    if (!rwFrameListInitialize(&frames, clump->object.parent))
        return 0;
    size += rwCHUNKHEADERSIZE + rwFrameListStreamGetSize(&frames);
    rwFrameListDeinitialize(&frames);
    geometries.numGeometries = 0;
    if (!GeometryListInitialize(&geometries, clump))
        return 0;
    size += rwCHUNKHEADERSIZE + GeometryListSize(&geometries);
    GeometryListDeinitialize(&geometries);
    ClumpVisitAtomics(clump, ClumpAtomicAddSize, &size);
    size += rwCHUNKHEADERSIZE + rwPluginRegistryGetSize(&clumpTKList, clump);
    return size;
}

/* Write shared tables before the atomics that index them. */
RpClump *RpClumpStreamWrite(RpClump *clump, RwStream *stream)
{
    rpClumpWriteData write;
    RwInt32 count;
    RpClumpChunkInfo info;
    if (!WRITEHEADER(stream, rwID_CLUMP, RpClumpStreamGetSize(clump)))
        return NULL;
    if (!WRITEHEADER(stream, rwID_STRUCT, sizeof(info)))
        return NULL;
    count = 0;
    RpClumpForAllAtomics(clump, CountAtomic, &count);
    info.numAtomics = count;
    RwMemLittleEndian32(&info, sizeof(info));
    if (!RwStreamWrite(stream, &info, sizeof(info)))
        return NULL;
    if (!rwFrameListInitialize(&write.frames, clump->object.parent))
        return NULL;
    if (!rwFrameListStreamWrite(&write.frames, stream)) {
        rwFrameListDeinitialize(&write.frames);
        return NULL;
    }
    write.geometries.numGeometries = 0;
    if (!GeometryListInitialize(&write.geometries, clump))
        return NULL;
    if (!GeometryListStreamWrite(&write.geometries, stream)) {
        GeometryListDeinitialize(&write.geometries);
        return NULL;
    }
    write.stream = stream;
    write.success = TRUE;
    ClumpVisitAtomics(clump, ClumpAtomicStreamWrite, &write);
    GeometryListDeinitialize(&write.geometries);
    rwFrameListDeinitialize(&write.frames);
    if (!write.success)
        return NULL;
    if (!rwPluginRegistryWriteDataChunks(&clumpTKList, stream, clump))
        return NULL;
    return clump;
}

/* Rebuild a clump from the frame hierarchy, shared geometry and atomics. */
RpClump *RpClumpStreamRead(RwStream *stream)
{
    RwUInt32 size, version;
    RpClumpChunkInfo info;
    RwUInt32 chunkVersion;
    RpClump *clump;
    RwInt32 i;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, &version)) {
        WORLDERROR(E_RW_READ);
        return NULL;
    }
    if (VALIDVERSION(version)) {
        rwFrameList frames;
        rpGeometryList geometries;
        if (RwStreamRead(stream, &info, sizeof(info)) != sizeof(info)) {
            WORLDERROR(E_RW_READ);
            return NULL;
        }
        RwMemNative32(&info, sizeof(info));
        clump = ClumpAllocate();
        if (!clump)
            return NULL;
        if (!RwStreamFindChunk(stream, rwID_FRAMELIST, NULL, &chunkVersion)) {
            WORLDERROR(E_RW_READ);
            return NULL;
        }
        if (VALIDVERSION(chunkVersion)) {
            if (!rwFrameListStreamRead(stream, &frames)) {
                ClumpRelease(clump);
                WORLDERROR(E_RW_READ);
                return NULL;
            }
        } else {
            ClumpRelease(clump);
            WORLDERROR(E_RW_BADVERSION);
            return NULL;
        }
        if (version >= rpGEOMETRYLISTVERSION) {
            if (!RwStreamFindChunk(stream, rwID_GEOMETRYLIST, NULL, &chunkVersion)) {
                WORLDERROR(E_RW_READ);
                return NULL;
            }
            if (VALIDVERSION(chunkVersion)) {
                if (!GeometryListStreamRead(stream, &geometries)) {
                    rwFrameListDeinitialize(&frames);
                    ClumpRelease(clump);
                    WORLDERROR(E_RW_READ);
                    return NULL;
                }
            } else {
                rwFrameListDeinitialize(&frames);
                ClumpRelease(clump);
                WORLDERROR(E_RW_BADVERSION);
                return NULL;
            }
        } else {
            geometries.numGeometries = 0;
        }
        clump->object.parent = frames.frames[0];
        for (i = 0; i < info.numAtomics; i++) {
            RpAtomic *atomic;
            if (!RwStreamFindChunk(stream, rwID_ATOMIC, NULL, &version)) {
                GeometryListDeinitialize(&geometries);
                rwFrameListDeinitialize(&frames);
                ClumpRelease(clump);
                WORLDERROR(E_RW_READ);
                return NULL;
            }
            if (VALIDVERSION(version)) {
                atomic = ClumpAtomicStreamRead(stream, &frames, &geometries);
                if (!atomic) {
                    GeometryListDeinitialize(&geometries);
                    rwFrameListDeinitialize(&frames);
                    ClumpRelease(clump);
                    WORLDERROR(E_RW_READ);
                    return NULL;
                }
            } else {
                GeometryListDeinitialize(&geometries);
                rwFrameListDeinitialize(&frames);
                ClumpRelease(clump);
                WORLDERROR(E_RW_BADVERSION);
                return NULL;
            }
            ClumpLinkAtomic(clump, atomic);
        }
        GeometryListDeinitialize(&geometries);
        rwFrameListDeinitialize(&frames);
        if (!rwPluginRegistryReadDataChunks(&clumpTKList, stream, clump)) {
            ClumpRelease(clump);
            WORLDERROR(E_RW_READ);
            return NULL;
        }
        return clump;
    }
    WORLDERROR(E_RW_BADVERSION);
    return NULL;
}

/* Create the atomic pool followed by the smaller clump pool. */
void *_rpClumpOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    clumpModule.globalsOffset = offset;
    CLUMPGLOBALS->atomicFreeList = RwFreeListCreate(atomicTKList.sizeOfStruct, rwOBJECTSBLOCK, 0);
    if (CLUMPGLOBALS->atomicFreeList) {
        CLUMPGLOBALS->clumpFreeList = RwFreeListCreate(clumpTKList.sizeOfStruct, rpCLUMPSPERBLOCK, 0);
        if (CLUMPGLOBALS->clumpFreeList) {
            clumpModule.numInstances++;
            return instance;
        }
        RwFreeListDestroy(CLUMPGLOBALS->atomicFreeList);
        CLUMPGLOBALS->atomicFreeList = NULL;
    }
    return NULL;
}

/* Dispose of clumps before any remaining standalone atomics. */
void *_rpClumpClose(void *instance, RwInt32 offset, RwInt32 size)
{
    RwFreeListForAllUsed(CLUMPGLOBALS->clumpFreeList, ClumpTidyDestroyClump, NULL);
    RwFreeListForAllUsed(CLUMPGLOBALS->atomicFreeList, ClumpTidyDestroyAtomic, NULL);
    RwFreeListDestroy(CLUMPGLOBALS->atomicFreeList);
    RwFreeListDestroy(CLUMPGLOBALS->clumpFreeList);
    CLUMPGLOBALS->atomicFreeList = NULL;
    CLUMPGLOBALS->clumpFreeList = NULL;
    clumpModule.numInstances--;
    return instance;
}

/* Save the next link before invoking a callback that may destroy the atomic. */
RpClump *RpClumpForAllAtomics(RpClump *clump, RpAtomicCallBack callback, void *pData)
{
    RwLLLink *link = clump->atomicList.link.next;
    RwLLLink *end = &clump->atomicList.link;
    while (link != end) {
        RpAtomic *atomic = ATOMICFROMLINK(link);
        RwLLLink *next = link->next;
        if (!callback(atomic, pData))
            return clump;
        link = next;
    }
    return clump;
}

/* Attach the atomic to a frame and invalidate its world bounds. */
RpAtomic *RpAtomicSetFrame(RpAtomic *atomic, RwFrame *frame)
{
    rwObjectHasFrameSetFrame(&atomic->object, frame);
    atomic->object.object.privateFlags |= rpATOMICPRIVATEWORLDBOUNDDIRTY;
    return atomic;
}

/* Create a one-atomic clump representing a sphere at the given position. */
RpClump *RpClumpCreateSpace(const RwV3d *position, RwReal radius)
{
    RpGeometry *geometry = RpGeometryCreateSpace(radius);
    if (geometry) {
        RwFrame *frame = RwFrameCreate();
        if (frame) {
            RpAtomic *atomic;
            RwFrameGetMatrix(frame)->pos = *position;
            atomic = RpAtomicCreate();
            if (atomic) {
                RpClump *clump = RpClumpCreate();
                if (clump) {
                    RpAtomicSetFrame(atomic, frame);
                    RpAtomicSetGeometry(atomic, geometry, 0);
                    RpGeometryDestroy(geometry);
                    RpClumpAddAtomic(clump, atomic);
                    clump->object.parent = frame;
                    return clump;
                }
                RpAtomicDestroy(atomic);
            }
            RwFrameDestroy(frame);
        }
        RpGeometryDestroy(geometry);
    }
    return NULL;
}

/* Mark frame objects for update without adding matrix synchronization flags. */
RpInterpolator *RpAtomicGetInterpolator(RpAtomic *atomic)
{
    RwFrame *frame = atomic->object.object.parent;
    if (frame) {
        RwFrame *root = RwFrameGetRoot(frame);
        RwUInt32 rootFlags = root->object.privateFlags | ~rwFRAMEPRIVATEHIERARCHYSYNCLTM;
        RwUInt32 flags = frame->object.privateFlags | ~rwFRAMEPRIVATESUBTREESYNCLTM;
        RwFrameUpdateObjects(frame);
        root->object.privateFlags &= rootFlags;
        frame->object.privateFlags &= flags;
    }
    return &atomic->interpolator;
}

/* Synchronize and render each enabled atomic. */
RpClump *RpClumpRender(RpClump *clump)
{
    RwLLLink *end = &clump->atomicList.link;
    RwLLLink *link;
    for (link = end->next; link != end; link = link->next) {
        RpAtomic *atomic = ATOMICFROMLINK(link);
        if (atomic->object.object.flags & rpATOMICRENDER) {
            RwFrameGetLTM(atomic->object.object.parent);
            atomic->renderCallBack(atomic);
        }
    }
    return clump;
}

/* Unlink an atomic from its clump. */
RpClump *RpClumpRemoveAtomic(RpClump *clump, RpAtomic *atomic)
{
    RwLLLinkRemove(&atomic->inClumpLink);
    atomic->clump = NULL;
    return clump;
}

/* Insert an atomic at the head of the clump list. */
RpClump *RpClumpAddAtomic(RpClump *clump, RpAtomic *atomic)
{
    return ClumpLinkAtomic(clump, atomic);
}

/* Release clump plugins, atomics and the frame hierarchy. */
RwBool RpClumpDestroy(RpClump *clump)
{
    return ClumpRelease(clump);
}

/* Create an empty clump with the default callback. */
RpClump *RpClumpCreate(void)
{
    RpClump *clump = RwFreeListAlloc(CLUMPGLOBALS->clumpFreeList);
    if (!clump)
        return NULL;
    return ClumpInitialize(clump);
}

/* Clone the hierarchy and use its temporary frame links to attach new atomics. */
RpClump *RpClumpClone(RpClump *clump)
{
    rpClumpCloneData data;
    data.source = clump;
    data.clone = RpClumpCreate();
    if (data.clone) {
        data.clone->object.parent = rwFrameCloneAndLinkClones(data.source->object.parent);
        if (data.clone->object.parent) {
            data.success = TRUE;
            RpClumpForAllAtomics(data.source, ClumpAtomicCloneAndAttach, &data);
            rwFramePurgeClone(data.source->object.parent);
            if (data.success) {
                data.clone->callback = data.source->callback;
                rwPluginRegistryCopyObject(&clumpTKList, data.clone, data.source);
                return data.clone;
            }
        }
        RpClumpDestroy(data.clone);
    }
    return NULL;
}

/* Dispose of the atomic's plugins, resources, geometry and frame attachment. */
RwBool RpAtomicDestroy(RpAtomic *atomic)
{
    rwPluginRegistryDeInitObject(&atomicTKList, atomic);
    if (atomic->repEntry)
        RwResourcesFreeResEntry(atomic->repEntry);
    if (atomic->geometry) {
        RpGeometryDestroy(atomic->geometry);
        atomic->geometry = NULL;
        if (atomic->object.object.parent)
            RwFrameUpdateObjects(atomic->object.object.parent);
    }
    rwObjectHasFrameReleaseFrame(&atomic->object);
    RwFreeListFree(CLUMPGLOBALS->atomicFreeList, atomic);
    return TRUE;
}

/* Transfer geometry references and refresh the bounds unless explicitly preserved. */
static inline RpAtomic *AtomicSetGeometry(RpAtomic *atomic, RpGeometry *geometry, RwUInt32 flags)
{
    if (geometry != atomic->geometry) {
        if (geometry)
            _rpGeometryAddRef(geometry);
        if (atomic->geometry)
            RpGeometryDestroy(atomic->geometry);
        atomic->geometry = geometry;
        if (!(flags & rpATOMICSAMEBOUNDINGSPHERE)) {
            if (geometry)
                atomic->boundingSphere = geometry->morphTarget[0].boundingSphere;
            if (atomic->object.object.parent)
                RwFrameUpdateObjects(atomic->object.object.parent);
        }
    }
    return atomic;
}

/* Copy the atomic's object state and interpolation while sharing its geometry. */
RpAtomic *RpAtomicClone(const RpAtomic *source)
{
    RpAtomic *atomic = RpAtomicCreate();
    if (!atomic)
        return NULL;
    atomic->object.object.type = source->object.object.type;
    atomic->object.object.subType = source->object.object.subType;
    atomic->object.object.flags = source->object.object.flags;
    atomic->object.object.privateFlags = source->object.object.privateFlags;
    atomic->object.object.parent = NULL;
    RpAtomicSetFrame(atomic, NULL);
    AtomicSetGeometry(atomic, source->geometry, 0);
    atomic->boundingSphere = source->boundingSphere;
    atomic->renderCallBack = source->renderCallBack;
    atomic->interpolator = source->interpolator;
    rwPluginRegistryCopyObject(&atomicTKList, atomic, source);
    return atomic;
}

/* Transfer geometry references and refresh the bounds unless explicitly preserved. */
RpAtomic *RpAtomicSetGeometry(RpAtomic *atomic, RpGeometry *geometry, RwUInt32 flags)
{
    return AtomicSetGeometry(atomic, geometry, flags);
}

/* Install a callback or restore the default. */
RpClump *RpClumpSetCallBack(RpClump *clump, RpClumpCallBack callback)
{
    if (callback)
        clump->callback = callback;
    else
        clump->callback = ClumpCallBack;
    return clump;
}

/* Return only user-supplied callbacks. */
RpClumpCallBack RpClumpGetCallBack(const RpClump *clump)
{
    return clump->callback == ClumpCallBack ? NULL : clump->callback;
}

/* Count atomics through the clump visitor. */
RwInt32 RpClumpGetNumAtomics(RpClump *clump)
{
    RwInt32 count = 0;
    RpClumpForAllAtomics(clump, CountAtomic, &count);
    return count;
}

/* Count the standalone atomic structure, geometry and extensions. */
RwUInt32 RpAtomicStreamGetSize(const RpAtomic *atomic)
{
    RwUInt32 size = rwCHUNKHEADERSIZE + sizeof(rpAtomicChunk);
    size += rwCHUNKHEADERSIZE + RpGeometryStreamGetSize(atomic->geometry);
    size += rwCHUNKHEADERSIZE + rwPluginRegistryGetSize(&atomicTKList, atomic);
    return size;
}

/* Read an atomic without shared frame or geometry tables. */
RpAtomic *RpAtomicStreamRead(RwStream *stream)
{
    rwFrameList frames;
    rpGeometryList geometries;
    RwUInt32 version;
    frames.numFrames = 0;
    geometries.numGeometries = 0;
    if (!RwStreamFindChunk(stream, rwID_ATOMIC, NULL, &version) || !VALIDVERSION(version))
        return NULL;
    return ClumpAtomicStreamRead(stream, &frames, &geometries);
}

/* Serialize a single atomic with its geometry. */
RpAtomic *RpAtomicStreamWrite(RpAtomic *atomic, RwStream *stream)
{
    rpClumpWriteData write;
    write.stream = stream;
    write.success = TRUE;
    write.frames.numFrames = 0;
    write.geometries.numGeometries = 0;
    return ClumpAtomicStreamWrite(atomic, &write);
}

/* Read the fixed clump fields and account for the whole structure chunk. */
RpClumpChunkInfo *RpClumpChunkInfoRead(RwStream *stream,
    RpClumpChunkInfo *info, RwInt32 *bytesRead)
{
    RwUInt32 size;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, NULL))
        return NULL;
    memset(info, 0, sizeof(*info));
    if (RwStreamRead(stream, info, sizeof(*info)) != sizeof(*info))
        return NULL;
    *bytesRead = size + rwCHUNKHEADERSIZE;
    RwStreamSkip(stream, size - sizeof(*info));
    RwMemNative32(info, size);
    return info;
}

/* Reserve plugin storage on each atomic. */
RwInt32 RpAtomicRegisterPlugin(RwInt32 size, RwUInt32 pluginID,
    RwPluginObjectConstructor construct, RwPluginObjectDestructor destruct,
    RwPluginObjectCopy copy)
{
    return rwPluginRegistryAddPlugin(&atomicTKList, size, pluginID, construct, destruct, copy);
}

/* Reserve plugin storage on each clump. */
RwInt32 RpClumpRegisterPlugin(RwInt32 size, RwUInt32 pluginID,
    RwPluginObjectConstructor construct, RwPluginObjectDestructor destruct,
    RwPluginObjectCopy copy)
{
    return rwPluginRegistryAddPlugin(&clumpTKList, size, pluginID, construct, destruct, copy);
}

/* Install stream callbacks for an atomic plugin. */
RwInt32 RpAtomicRegisterPluginStream(RwUInt32 pluginID,
    RwPluginDataChunkReadCallBack readCB, RwPluginDataChunkWriteCallBack writeCB,
    RwPluginDataChunkGetSizeCallBack sizeCB)
{
    return rwPluginRegistryAddPluginStream(&atomicTKList, pluginID, readCB, writeCB, sizeCB);
}

/* Install a callback that also runs when the plugin chunk is absent. */
RwInt32 RpAtomicSetStreamAlwaysCallBack(RwUInt32 pluginID,
    RwPluginDataChunkAlwaysCallBack alwaysCB)
{
    return rwPluginRegistryAddPluginStreamAlwaysCB(&atomicTKList, pluginID, alwaysCB);
}

/* Install stream callbacks for a clump plugin. */
RwInt32 RpClumpRegisterPluginStream(RwUInt32 pluginID,
    RwPluginDataChunkReadCallBack readCB, RwPluginDataChunkWriteCallBack writeCB,
    RwPluginDataChunkGetSizeCallBack sizeCB)
{
    return rwPluginRegistryAddPluginStream(&clumpTKList, pluginID, readCB, writeCB, sizeCB);
}

/* Install a callback that also runs when the plugin chunk is absent. */
RwInt32 RpClumpSetStreamAlwaysCallBack(RwUInt32 pluginID,
    RwPluginDataChunkAlwaysCallBack alwaysCB)
{
    return rwPluginRegistryAddPluginStreamAlwaysCB(&clumpTKList, pluginID, alwaysCB);
}

/* Locate a plugin's data in the atomic. */
RwInt32 RpAtomicGetPluginOffset(RwUInt32 pluginID)
{
    return rwPluginRegistryGetPluginOffset(&atomicTKList, pluginID);
}

/* Locate a plugin's data in the clump. */
RwInt32 RpClumpGetPluginOffset(RwUInt32 pluginID)
{
    return rwPluginRegistryGetPluginOffset(&clumpTKList, pluginID);
}

/* This build accepts all atomic plugin layouts. */
RwBool RpAtomicValidatePlugins(const RpAtomic *atomic)
{
    return TRUE;
}

/* This build accepts all clump plugin layouts. */
RwBool RpClumpValidatePlugins(const RpClump *clump)
{
    return TRUE;
}

/* Dispose of a clump left in the pool at shutdown. */
static void ClumpTidyDestroyClump(void *object, void *data)
{
    RpClumpDestroy(object);
}

/* Dispose of an atomic left in the pool at shutdown. */
static void ClumpTidyDestroyAtomic(void *object, void *data)
{
    RpAtomicDestroy(object);
}

/* Increment the caller's atomic count. */
static RpAtomic *CountAtomic(RpAtomic *atomic, void *data)
{
    RwInt32 *count = data;
    (*count)++;
    return atomic;
}

/* Update local bounds as needed and invalidate the world sphere. */
static RwObjectHasFrame *AtomicSync(RwObjectHasFrame *object)
{
    RpAtomic *atomic = (RpAtomic *)object;
    if (atomic->interpolator.flags & rpINTERPOLATORDIRTYSPHERE)
        _rpAtomicResyncInterpolatedSphere(atomic);
    object->object.privateFlags |= rpATOMICPRIVATEWORLDBOUNDDIRTY;
    return object;
}

/* Run the atomic's own pipeline or the current default. */
static RpAtomic *AtomicDefaultRenderCallBack(RpAtomic *atomic)
{
    RxPipeline *pipeline = atomic->pipeline;
    if (!pipeline)
        pipeline = ((rwPipeGlobals *)(ourGlobals + rxPipelineGlobalsOffset))->currentAtomicPipeline;
    if (!RxPipelineExecute(pipeline, atomic, TRUE))
        return NULL;
    return atomic;
}

/* Clone an atomic and attach it to the corresponding cloned frame. */
static RpAtomic *ClumpAtomicCloneAndAttach(RpAtomic *atomic, void *data)
{
    rpClumpCloneData *copy = data;
    RpAtomic *clone = RpAtomicClone(atomic);
    RwFrame *frame;
    if (!clone) {
        copy->success = FALSE;
        return NULL;
    }
    frame = atomic->object.object.parent;
    if (!frame) {
        RpAtomicDestroy(clone);
        WORLDERROR(rpERRATOMICNOFRAME);
        return NULL;
    }
    RpAtomicSetFrame(clone, frame->root);
    RpClumpAddAtomic(copy->clone, clone);
    return atomic;
}

/* Default clump callback continues the traversal. */
static RpClump *ClumpCallBack(RpClump *clump, void *data)
{
    return clump;
}

/* Destroy this atomic and continue with the saved next link. */
static RpAtomic *DestroyClumpAtomic(RpAtomic *atomic, void *data)
{
    RpAtomicDestroy(atomic);
    return atomic;
}

/* Add the atomic structure and extensions to the clump size. */
static RpAtomic *ClumpAtomicAddSize(RpAtomic *atomic, void *data)
{
    RwUInt32 *size = data;
    *size += rwCHUNKHEADERSIZE + sizeof(rpAtomicChunk);
    *size += rwCHUNKHEADERSIZE + rwPluginRegistryGetSize(&atomicTKList, atomic);
    return atomic;
}

/* Report the obsolete state query and issue a new counter value. */
RwUInt32 _rpAtomicGetStateMacro(const RpAtomic *atomic)
{
    static RwUInt32 stateCount;
    WORLDERROR(E_RW_REDUNDANT_FUNCTION);
    return stateCount++;
}
