#include "rwprivate.h"

static RwModuleInfo worldObjModule;
static RwInt32 cameraExtOffset = 0, atomicExtOffset = 0;
static RwInt32 clumpExtOffset = 0, lightExtOffset = 0;

#define OBJECT_GLOBALS RW_OFFSET(WorldObjectGlobals, &ourGlobals, worldObjModule.globalsOffset)
#define CAMERA_EXT(obj) RW_OFFSET(WorldCameraExt, obj, cameraExtOffset)
#define ATOMIC_EXT(obj) RW_OFFSET(WorldFrameExt, obj, atomicExtOffset)
#define CLUMP_EXT(obj) RW_OFFSET(WorldClumpExt, obj, clumpExtOffset)
#define LIGHT_EXT(obj) RW_OFFSET(WorldFrameExt, obj, lightExtOffset)

enum {
    MESH_PLUGIN = 0x50e, NATIVE_PLUGIN = 0x510,
    CLUMP_ALREADY_ATTACHED = 3, CLUMP_NOT_ATTACHED = 4,
    TIES_PER_BLOCK = 100, LIGHT_TIES_PER_BLOCK = 20,
    FRUSTUM_PLANES = 6, SECTOR_INCREMENT = 50, SET_RENDER_ORDER = 22
};

static void *WorldObjectOpen(void *, RwInt32, RwInt32);
static void *WorldObjectClose(void *, RwInt32, RwInt32);
#define EXT_CALLBACKS(name) \
    static void *WorldInit##name##Ext(void *, RwInt32, RwInt32); \
    static void *WorldCopy##name##Ext(void *, const void *, RwInt32, RwInt32); \
    static void *WorldDeInit##name##Ext(void *, RwInt32, RwInt32)
EXT_CALLBACKS(Camera);
EXT_CALLBACKS(Atomic);
EXT_CALLBACKS(Clump);
EXT_CALLBACKS(Light);
static RpAtomic *WorldAddClumpAtomic(RpAtomic *, void *);
static RpAtomic *WorldRemoveClumpAtomic(RpAtomic *, void *);
#define STREAM_CALLBACKS(name) \
    static RwStream *write##name(RwStream *, RwInt32, const void *, RwInt32, RwInt32); \
    static RwStream *read##name(RwStream *, RwInt32, void *, RwInt32, RwInt32); \
    static RwInt32 size##name(const void *, RwInt32, RwInt32)
STREAM_CALLBACKS(GeometryMesh);
STREAM_CALLBACKS(GeometryNative);
STREAM_CALLBACKS(SectorMesh);
static RwCamera *WorldCameraBeginUpdate(RwCamera *);
static RwCamera *WorldCameraEndUpdate(RwCamera *);
static RwObjectHasFrame *WorldCameraSync(RwObjectHasFrame *);
static RwObjectHasFrame *WorldAtomicSync(RwObjectHasFrame *);

/* Plane types select a coordinate by its byte displacement in a vector. */
#define COORD(v, axis) (*RW_OFFSET(RwReal, &(v), axis))
#define DESCEND_BOX(node, lower, upper) { \
    RpPlaneSector *plane = (RpPlaneSector *)(node); \
    if (COORD(lower, plane->type) < plane->leftValue) { \
        node = plane->leftSubTree; \
        if (COORD(upper, plane->type) > plane->rightValue) \
            stack[++depth] = plane->rightSubTree; \
    } else if (COORD(upper, plane->type) > plane->rightValue) { \
        node = plane->rightSubTree; \
    } else \
        node = stack[depth--]; \
}

/* Release a real atomic tie, leaving traversal markers alone. */
static inline RwBool ReleaseTie(RpTie *tie)
{
    if (tie->apAtom && tie->worldSector) {
        UNLINK(tie->lWorldSectorInAtomic);
        UNLINK(tie->lAtomicInWorldSector);
        ourGlobals.memoryFree(OBJECT_GLOBALS->ties, tie);
    }
    return TRUE;
}

/* Unlink both ends of a light tie and recycle it. */
static inline RwBool ReleaseLightTie(RpLightTie *tie)
{
    UNLINK(tie->WorldSectorInLight);
    UNLINK(tie->lightInWorldSector);
    ourGlobals.memoryFree(OBJECT_GLOBALS->lightTies, tie);
    return TRUE;
}

#define CLEAR_LIGHT_TIES(light) { \
    RwLLLink *link = (light)->WorldSectorsInLight.link.next; \
    RwLLLink *end = &(light)->WorldSectorsInLight.link; \
    while (link != end) { \
        RpLightTie *tie = ENTRY(link, RpLightTie, WorldSectorInLight); \
        link = link->next; \
        ReleaseLightTie(tie); \
    } \
}
#define CLEAR_ATOMIC_TIES(atomic) { \
    RwLLLink *link = (atomic)->llWorldSectorsInAtomic.link.next; \
    RwLLLink *end = &(atomic)->llWorldSectorsInAtomic.link; \
    while (link != end) { \
        RpTie *tie = ENTRY(link, RpTie, lWorldSectorInAtomic); \
        link = link->next; \
        ReleaseTie(tie); \
    } \
}

/* A clone joins the source object's world only when the source is attached. */
#define COPY_MEMBERSHIP(name, type) \
    static inline void Copy##name##Membership(type *copy, RpWorld *world) \
    { \
        if (world) \
            RpWorldAdd##name(world, copy); \
    }
COPY_MEMBERSHIP(Camera, RwCamera)
COPY_MEMBERSHIP(Clump, RpClump)
COPY_MEMBERSHIP(Light, RpLight)

/* Tie an atomic to every leaf overlapped by its bounding box. */
static void WorldAttachAtomicSphere(RpWorld *world, RpAtomic *atomic)
{
    RpSector *stack[WORLD_DEPTH];
    RwV3d lower, upper;
    RwInt32 depth = 0;
    const RwSphere *sphere = _rpAtomicCalcWorldBoundingSphere(atomic);
    RpSector *node = world->rootSector;
    upper = lower = sphere->center;
    lower.x -= sphere->radius;
    lower.y -= sphere->radius;
    lower.z -= sphere->radius;
    upper.x += sphere->radius;
    upper.y += sphere->radius;
    upper.z += sphere->radius;

    while (depth >= 0) {
        if (node->type < 0) {
            RpWorldSector *sector = (RpWorldSector *)node;
            RpTie *tie = ourGlobals.memoryAlloc(OBJECT_GLOBALS->ties);
            tie->worldSector = sector;
            tie->apAtom = atomic;
            if (atomic->object.object.flags & rpATOMICCOLLISIONTEST)
                LIST_ADD(sector->collAtomicsInWorldSector, tie->lAtomicInWorldSector);
            else
                LIST_ADD(sector->noCollAtomicsInWorldSector, tie->lAtomicInWorldSector);
            LIST_ADD(atomic->llWorldSectorsInAtomic, tie->lWorldSectorInAtomic);
            node = stack[depth--];
        } else
            DESCEND_BOX(node, lower, upper)
    }
}

/* Refresh local light ties after synchronizing the light frame. */
static RwObjectHasFrame *WorldLightSync(RwObjectHasFrame *object)
{
    RpLight *light = (RpLight *)object;
    WorldFrameExt *ext = LIGHT_EXT(light);
    if (ext->sync(object)) {
        if (RpLightGetType(light) >= rpLIGHTPOINT) {
            RpWorld *world = ext->world;
            RwFrame *frame = RpLightGetFrame(light);
            if (world && frame) {
                RpSector *stack[WORLD_DEPTH];
                RwV3d lower, upper;
                RwInt32 depth = 0;
                RpSector *node;
                RwReal radius = light->radius;
                CLEAR_LIGHT_TIES(light)
                upper = lower = RwFrameGetLTM(frame)->pos;
                upper.x += radius;
                upper.y += radius;
                upper.z += radius;
                lower.x -= radius;
                lower.y -= radius;
                lower.z -= radius;
                node = world->rootSector;
                while (depth >= 0) {
                    if (node->type < 0) {
                        RpWorldSector *sector = (RpWorldSector *)node;
                        RpLightTie *tie = ourGlobals.memoryAlloc(OBJECT_GLOBALS->lightTies);
                        tie->sect = sector;
                        tie->light = light;
                        LIST_ADD(sector->lightsInWorldSector, tie->lightInWorldSector);
                        LIST_ADD(light->WorldSectorsInLight, tie->WorldSectorInLight);
                        node = stack[depth--];
                    } else
                        DESCEND_BOX(node, lower, upper)
                }
            }
        }
    } else {
        WORLD_ERROR((E_RW_NULLP));
    }
    return object;
}

/* Make space for another block of visible leaves. */
static inline RwBool GrowSectorArray(WorldCameraExt *ext)
{
    RwInt32 bytes = (ext->capacity + SECTOR_INCREMENT) * sizeof(*ext->sectors);
    RpWorldSector **sectors = ext->sectors ? REALLOC(ext->sectors, bytes) : MALLOC(bytes);
    if (!sectors) {
        WORLD_ERROR((E_RW_NOMEM, bytes));
        return FALSE;
    }
    ext->sectors = sectors;
    ext->capacity += SECTOR_INCREMENT;
    return TRUE;
}

/* Cull leaves against the frustum and cache survivors in render order. */
static RpWorld *WorldSyncCamera(RpWorld *world, RwCamera *camera)
{
    RpSector *stack[WORLD_DEPTH];
    RwV3d eye, lower, upper;
    WorldCameraExt *ext = CAMERA_EXT(camera);
    RwFrustumPlane *planes = camera->frustumPlanes;
    RwInt32 count = 0, depth = 0;
    RwBool backToFront;
    RpSector *node;

    eye = RwFrameGetLTM(RwCameraGetFrame(camera))->pos;
    lower = camera->frustumBoundBox.inf;
    upper = camera->frustumBoundBox.sup;
    backToFront = world->renderOrder == rpWORLDRENDERBACK2FRONT;
    node = ext->world->rootSector;
    while (depth >= 0) {
        if (node->type < 0) {
            RpWorldSector *sector = (RpWorldSector *)node;
            RwInt32 i;
            for (i = 0; i < FRUSTUM_PLANES; ++i) {
                RwFrustumPlane *plane = &planes[i];
                RwV3d nearest;
                RealBits distance;
                nearest.x = (&sector->boundingBox.sup)[plane->closestX].x;
                nearest.y = (&sector->boundingBox.sup)[plane->closestY].y;
                nearest.z = (&sector->boundingBox.sup)[plane->closestZ].z;
                distance.real = nearest.x * plane->plane.normal.x +
                                nearest.y * plane->plane.normal.y +
                                nearest.z * plane->plane.normal.z - plane->plane.distance;
                if (distance.bits > 0)
                    break;
            }
            if (i == FRUSTUM_PLANES) {
                if (count >= ext->capacity) {
                    if (!GrowSectorArray(ext))
                        break;
                }
                ext->sectors[count++] = sector;
            }
            node = stack[depth--];
        } else {
            RpPlaneSector *plane = (RpPlaneSector *)node;
            RealBits left, right;
            left.real = COORD(lower, plane->type) - plane->leftValue;
            right.real = plane->rightValue - COORD(upper, plane->type);
            if (left.bits < 0) {
                if (right.bits < 0) {
                    RwBool eyeRight = COORD(eye, plane->type) > plane->value;
                    if ((backToFront && eyeRight) || (!backToFront && !eyeRight)) {
                        node = plane->leftSubTree;
                        stack[++depth] = plane->rightSubTree;
                    } else {
                        node = plane->rightSubTree;
                        stack[++depth] = plane->leftSubTree;
                    }
                } else
                    node = plane->leftSubTree;
            } else
                node = plane->rightSubTree;
        }
    }
    ext->count = count;
    return world;
}

/* Reserve world extensions and register mesh and native data handlers. */
RwBool _rpWorldObjRegisterExtensions(void)
{
    RwInt32 result;
    result = RwEngineRegisterPlugin(sizeof(WorldObjectGlobals), WORLD_OBJ_MODULE,
                                     WorldObjectOpen, WorldObjectClose);
    result |= cameraExtOffset = RwCameraRegisterPlugin(sizeof(WorldCameraExt), WORLD_OBJ_MODULE,
        WorldInitCameraExt, WorldDeInitCameraExt, WorldCopyCameraExt);
    result |= atomicExtOffset = RpAtomicRegisterPlugin(sizeof(WorldFrameExt), WORLD_OBJ_MODULE,
        WorldInitAtomicExt, WorldDeInitAtomicExt, WorldCopyAtomicExt);
    result |= clumpExtOffset = RpClumpRegisterPlugin(sizeof(WorldClumpExt), WORLD_OBJ_MODULE,
        WorldInitClumpExt, WorldDeInitClumpExt, WorldCopyClumpExt);
    result |= lightExtOffset = RpLightRegisterPlugin(sizeof(WorldFrameExt), WORLD_OBJ_MODULE,
        WorldInitLightExt, WorldDeInitLightExt, WorldCopyLightExt);
    result |= RpGeometryRegisterPlugin(0, MESH_PLUGIN, NULL, NULL, NULL);
    result |= RpWorldSectorRegisterPlugin(0, MESH_PLUGIN, NULL, NULL, NULL);
    result |= RpGeometryRegisterPluginStream(MESH_PLUGIN, readGeometryMesh, writeGeometryMesh, sizeGeometryMesh);
    result |= RpWorldSectorRegisterPluginStream(MESH_PLUGIN, readSectorMesh, writeSectorMesh, sizeSectorMesh);
    result |= RpGeometryRegisterPlugin(0, NATIVE_PLUGIN, NULL, NULL, NULL);
    result |= RpGeometryRegisterPluginStream(NATIVE_PLUGIN, readGeometryNative, writeGeometryNative, sizeGeometryNative);
    if (result < 0)
        return FALSE;
    if (!_rpWorldPipeAttach())
        return FALSE;
    return TRUE;
}

/* A temporary link keeps the next position valid when a callback removes a tie. */
#define INSERT_AFTER(link, marker) do { \
    (marker).next = (link)->next; \
    (marker).prev = (link); \
    (link)->next->prev = &(marker); \
    (link)->next = &(marker); \
} while (0)
#define VISIT_ATOMICS(list) { \
    link = (list).link.next; \
    end = &(list).link; \
    while (link != end) { \
        RpTie *tie = ENTRY(link, RpTie, lAtomicInWorldSector); \
        INSERT_AFTER(link, marker.lAtomicInWorldSector); \
        if (tie->apAtom && !callback(tie->apAtom, data)) { \
            UNLINK(marker.lAtomicInWorldSector); \
            return sector; \
        } \
        link = marker.lAtomicInWorldSector.next; \
        UNLINK(marker.lAtomicInWorldSector); \
    } \
}

/* Enumerate both collision-tested and untested atomics. */
RpWorldSector *RpWorldSectorForAllAtomics(RpWorldSector *sector, RpAtomicCallBack callback, void *data)
{
    RpTie marker;
    RwLLLink *link, *end;
    marker.apAtom = NULL;
    marker.worldSector = NULL;
    VISIT_ATOMICS(sector->collAtomicsInWorldSector)
    VISIT_ATOMICS(sector->noCollAtomicsInWorldSector)
    return sector;
}

/* Visit sector lights and then global lights of the owning world. */
RpWorldSector *RpWorldSectorForAllLights(RpWorldSector *sector, RpLightCallBack callback, void *data)
{
    RpLightTie marker;
    RpWorld *world;
    RwLLLink *link = sector->lightsInWorldSector.link.next;
    RwLLLink *end = &sector->lightsInWorldSector.link;
    marker.light = NULL;
    marker.sect = NULL;
    while (link != end) {
        RpLightTie *tie = ENTRY(link, RpLightTie, lightInWorldSector);
        INSERT_AFTER(link, marker.lightInWorldSector);
        if (tie->light && !callback(tie->light, data)) {
            UNLINK(marker.lightInWorldSector);
            return sector;
        }
        link = marker.lightInWorldSector.next;
        UNLINK(marker.lightInWorldSector);
    }
    world = RpWorldSectorGetWorld(sector);
    if (world) {
        link = world->directionalLightList.link.next;
        end = &world->directionalLightList.link;
        while (link != end) {
            RpLight *light = ENTRY(link, RpLight, inWorld);
            INSERT_AFTER(link, marker.lightInWorldSector);
            if (light && !callback(light, data)) {
                UNLINK(marker.lightInWorldSector);
                return sector;
            }
            link = marker.lightInWorldSector.next;
            UNLINK(marker.lightInWorldSector);
        }
    }
    return sector;
}

#define VISIT_CLUMPS(list) { \
    link = (list).link.next; \
    end = &(list).link; \
    while (link != end) { \
        RpClump *clump = ENTRY(link, RpTie, lAtomicInWorldSector)->apAtom->clump; \
        INSERT_AFTER(link, marker.lAtomicInWorldSector); \
        if (clump->renderFrame != frame) { \
            clump->renderFrame = frame; \
            if (!clump->callback(clump, data)) { \
                UNLINK(marker.lAtomicInWorldSector); \
                return camera; \
            } \
        } \
        link = marker.lAtomicInWorldSector.next; \
        UNLINK(marker.lAtomicInWorldSector); \
    } \
}

/* Invoke each visible clump's own callback once per camera traversal. */
RwCamera *RwCameraForAllClumpsInFrustum(RwCamera *camera, void *data)
{
    WorldCameraExt *ext = CAMERA_EXT(camera);
    if (ext->world) {
        RwInt32 count = ext->count;
        RpWorldSector **sector = ext->sectors;
        RwLLLink *link, *end;
        RwUInt16 frame;
        ++ourGlobals.renderFrame;
        frame = ourGlobals.renderFrame;
        camera->renderFrame = frame;
        while (count != 0) {
            RpTie marker;
            marker.worldSector = NULL;
            marker.apAtom = NULL;
            VISIT_CLUMPS((*sector)->collAtomicsInWorldSector)
            VISIT_CLUMPS((*sector)->noCollAtomicsInWorldSector)
            --count;
            ++sector;
        }
    }
    return camera;
}

/* Detach the camera and release its visible sector array. */
RpWorld *RpWorldRemoveCamera(RpWorld *world, RwCamera *camera)
{
    WorldCameraExt *ext = CAMERA_EXT(camera);
    if (ext->world) {
        if (ext->sectors)
            FREE(ext->sectors);
        ext->sectors = NULL;
        ext->capacity = 0;
        ext->count = 0;
        ext->world = NULL;
        return world;
    }
    return NULL;
}

/* Schedule a frame update and associate the camera with a world. */
RpWorld *RpWorldAddCamera(RpWorld *world, RwCamera *camera)
{
    WorldCameraExt *ext = CAMERA_EXT(camera);
    RwFrame *frame = RwCameraGetFrame(camera);
    if (frame)
        RwFrameUpdateObjects(frame);
    ext->world = world;
    return world;
}

/* Return the world attached to this camera. */
RpWorld *RwCameraGetWorld(const RwCamera *camera)
{
    return CAMERA_EXT(camera)->world;
}

/* Release the atomic's instance data and sector ties. */
RpWorld *RpWorldRemoveAtomic(RpWorld *world, RpAtomic *atomic)
{
    WorldFrameExt *ext = ATOMIC_EXT(atomic);
    if (atomic->repEntry)
        RwResourcesFreeResEntry(atomic->repEntry);
    CLEAR_ATOMIC_TIES(atomic)
    ext->world = NULL;
    return world;
}

/* Attach an atomic and mark its frame for synchronization. */
RpWorld *RpWorldAddAtomic(RpWorld *world, RpAtomic *atomic)
{
    WorldFrameExt *ext = ATOMIC_EXT(atomic);
    RwFrame *frame = atomic->object.object.parent;
    if (frame)
        RwFrameUpdateObjects(frame);
    ext->world = world;
    return world;
}

/* Return the attached world of an atomic. */
RpWorld *RpAtomicGetWorld(const RpAtomic *atomic)
{
    return ATOMIC_EXT(atomic)->world;
}

/* Add a previously detached clump and all its atomics. */
RpWorld *RpWorldAddClump(RpWorld *world, RpClump *clump)
{
    WorldClumpExt *ext = CLUMP_EXT(clump);
    if (!ext->world) {
        RwFrame *frame = clump->object.parent;
        LIST_ADD(world->clumpList, clump->inWorldLink);
        ++world->numClumpsInWorld;
        ext->world = world;
        RpClumpForAllAtomics(clump, WorldAddClumpAtomic, world);
        if (frame) {
            RwMatrixUpdate(&frame->modelling);
            RwFrameUpdateObjects(frame);
        }
        return world;
    }
    WORLD_ERROR((CLUMP_ALREADY_ATTACHED));
    return NULL;
}

/* Remove a clump and keep the world's iteration cursor valid. */
RpWorld *RpWorldRemoveClump(RpWorld *world, RpClump *clump)
{
    WorldClumpExt *ext = CLUMP_EXT(clump);
    RpWorld *owner = ext->world;
    if (owner) {
        --owner->numClumpsInWorld;
        if (&clump->inWorldLink == owner->currentClumpLink)
            owner->currentClumpLink = clump->inWorldLink.next;
        UNLINK(clump->inWorldLink);
        RpClumpForAllAtomics(clump, WorldRemoveClumpAtomic, world);
        ext->world = NULL;
        return world;
    }
    WORLD_ERROR((CLUMP_NOT_ATTACHED));
    return NULL;
}

/* Return the world containing a clump. */
RpWorld *RpClumpGetWorld(const RpClump *clump)
{
    return CLUMP_EXT(clump)->world;
}

/* Insert a light in the global or position-dependent light list. */
RpWorld *RpWorldAddLight(RpWorld *world, RpLight *light)
{
    LIGHT_EXT(light)->world = world;
    if (light->object.object.subType < rpLIGHTPOINT) {
        LIST_ADD(world->directionalLightList, light->inWorld);
    } else {
        RwFrame *frame = RpLightGetFrame(light);
        if (frame)
            RwFrameUpdateObjects(frame);
        LIST_ADD(world->lightList, light->inWorld);
    }
    return world;
}

/* Remove a light from all its sectors and from the world list. */
RpWorld *RpWorldRemoveLight(RpWorld *world, RpLight *light)
{
    LIGHT_EXT(light)->world = NULL;
    CLEAR_LIGHT_TIES(light)
    UNLINK(light->inWorld);
    return world;
}

/* Return the light's world. */
RpWorld *RpLightGetWorld(const RpLight *light)
{
    return LIGHT_EXT(light)->world;
}

/* Resume the clump scan, skipping those already visited in the frustum. */
RwCamera *RwCameraForAllClumpsNotInFrustum(RwCamera *camera, RwInt32 count, void *data)
{
    RpWorld *world = CAMERA_EXT(camera)->world;
    if (world) {
        RwLLLink *end = &world->clumpList.link;
        RwUInt16 frame = camera->renderFrame;
        RwLLLink *link = world->currentClumpLink;
        if (world->numClumpsInWorld < count)
            count = world->numClumpsInWorld;
        while (count--) {
            RwLLLink *next = link->next;
            if (end != link) {
                RpClump *clump = ENTRY(link, RpClump, inWorldLink);
                if (clump->renderFrame != frame) {
                    world->currentClumpLink = link;
                    if (!clump->callback(clump, data))
                        return camera;
                }
            }
            link = next;
        }
        world->currentClumpLink = link;
    }
    return camera;
}

/* Visit the sectors cached by camera synchronization. */
RwCamera *RwCameraForAllSectorsInFrustum(RwCamera *camera, RpWorldSectorCallBack callback, void *data)
{
    WorldCameraExt *ext = CAMERA_EXT(camera);
    RwInt32 count = ext->count;
    RpWorldSector **sector = ext->sectors;
    while (count != 0) {
        if (!callback(*sector, data))
            return camera;
        --count;
        ++sector;
    }
    return camera;
}

/* Visit all world leaves for a global light, or a local light's ties. */
RpLight *RpLightForAllWorldSectors(RpLight *light, RpWorldSectorCallBack callback, void *data)
{
    if (RpLightGetType(light) < rpLIGHTPOINT) {
        RpWorld *world = LIGHT_EXT(light)->world;
        if (world && !RpWorldForAllWorldSectors(world, callback, data))
            return NULL;
    } else {
        RwLLLink *link = light->WorldSectorsInLight.link.next;
        RwLLLink *end = &light->WorldSectorsInLight.link;
        while (link != end) {
            RpWorldSector *sector = ENTRY(link, RpLightTie, WorldSectorInLight)->sect;
            RwLLLink *next = link->next;
            if (!callback(sector, data))
                return light;
            link = next;
        }
    }
    return light;
}

/* Visit the leaf sectors occupied by the atomic. */
RpAtomic *RpAtomicForAllWorldSectors(RpAtomic *atomic, RpWorldSectorCallBack callback, void *data)
{
    RwLLLink *link = atomic->llWorldSectorsInAtomic.link.next;
    RwLLLink *end = &atomic->llWorldSectorsInAtomic.link;
    while (link != end) {
        RpWorldSector *sector = ENTRY(link, RpTie, lWorldSectorInAtomic)->worldSector;
        RwLLLink *next = link->next;
        if (!callback(sector, data))
            return atomic;
        link = next;
    }
    return atomic;
}

/* Release a real atomic tie, leaving traversal markers alone. */
RwBool _rpTieDestroy(RpTie *tie)
{
    return ReleaseTie(tie);
}

/* Unlink both ends of a light tie and recycle it. */
RwBool _rpLightTieDestroy(RpLightTie *tie)
{
    return ReleaseLightTie(tie);
}

/* Allocate both tie pools and start the render frame counter. */
static void *WorldObjectOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    worldObjModule.globalsOffset = offset;
    OBJECT_GLOBALS->ties = RwFreeListCreate(sizeof(RpTie), TIES_PER_BLOCK, 0);
    if (!OBJECT_GLOBALS->ties)
        return NULL;
    OBJECT_GLOBALS->lightTies = RwFreeListCreate(sizeof(RpLightTie), LIGHT_TIES_PER_BLOCK, 0);
    if (!OBJECT_GLOBALS->lightTies) {
        RwFreeListDestroy(OBJECT_GLOBALS->ties);
        OBJECT_GLOBALS->ties = NULL;
        return NULL;
    }
    ourGlobals.renderFrame = 1;
    ++worldObjModule.numInstances;
    return instance;
}

/* Release the object module's tie pools. */
static void *WorldObjectClose(void *instance, RwInt32 offset, RwInt32 size)
{
    if (OBJECT_GLOBALS->lightTies) {
        RwFreeListDestroy(OBJECT_GLOBALS->lightTies);
        OBJECT_GLOBALS->lightTies = NULL;
    }
    if (OBJECT_GLOBALS->ties) {
        RwFreeListDestroy(OBJECT_GLOBALS->ties);
        OBJECT_GLOBALS->ties = NULL;
    }
    --worldObjModule.numInstances;
    return instance;
}

/* Save the camera callbacks and install world-aware wrappers. */
static void *WorldInitCameraExt(void *object, RwInt32 offset, RwInt32 size)
{
    RwCamera *camera = object;
    WorldCameraExt *ext = CAMERA_EXT(camera);
    ext->sync = camera->object.sync;
    ext->begin = camera->beginUpdate;
    ext->end = camera->endUpdate;
    camera->object.sync = WorldCameraSync;
    camera->beginUpdate = WorldCameraBeginUpdate;
    camera->endUpdate = WorldCameraEndUpdate;
    ext->sectors = NULL;
    ext->capacity = 0;
    ext->count = 0;
    ext->world = NULL;
    return object;
}

/* Copy membership while leaving the new camera's sector cache empty. */
static void *WorldCopyCameraExt(void *dst, const void *src, RwInt32 offset, RwInt32 size)
{
    WorldCameraExt *ext = CAMERA_EXT(dst);
    RpWorld *world = CAMERA_EXT(src)->world;
    ext->sectors = NULL;
    ext->capacity = 0;
    ext->count = 0;
    CopyCameraMembership(dst, world);
    return dst;
}

/* Free cached sectors and restore the camera's original callbacks. */
static void *WorldDeInitCameraExt(void *object, RwInt32 offset, RwInt32 size)
{
    RwCamera *camera = object;
    WorldCameraExt *ext = CAMERA_EXT(camera);
    if (ext->sectors)
        FREE(ext->sectors);
    camera->object.sync = ext->sync;
    camera->beginUpdate = ext->begin;
    camera->endUpdate = ext->end;
    ext->capacity = 0;
    ext->count = 0;
    ext->sectors = NULL;
    return object;
}

/* Install atomic synchronization and allow rendering in the current frame. */
static void *WorldInitAtomicExt(void *object, RwInt32 offset, RwInt32 size)
{
    RpAtomic *atomic = object;
    WorldFrameExt *ext = ATOMIC_EXT(atomic);
    atomic->renderFrame = ourGlobals.renderFrame - 1;
    ext->sync = atomic->object.sync;
    atomic->object.sync = WorldAtomicSync;
    ext->world = NULL;
    return object;
}

/* An atomic copy keeps its initial world extension. */
static void *WorldCopyAtomicExt(void *dst, const void *src, RwInt32 offset, RwInt32 size)
{
    return dst;
}

/* Discard ties and restore the atomic's frame callback. */
static void *WorldDeInitAtomicExt(void *object, RwInt32 offset, RwInt32 size)
{
    RpAtomic *atomic = object;
    WorldFrameExt *ext = ATOMIC_EXT(atomic);
    CLEAR_ATOMIC_TIES(atomic)
    atomic->object.sync = ext->sync;
    return object;
}

/* Initialize a detached clump. */
static void *WorldInitClumpExt(void *object, RwInt32 offset, RwInt32 size)
{
    CLUMP_EXT(object)->world = NULL;
    return object;
}

/* Add the clump copy to the source's world when present. */
static void *WorldCopyClumpExt(void *dst, const void *src, RwInt32 offset, RwInt32 size)
{
    RpWorld *world = CLUMP_EXT(src)->world;
    CopyClumpMembership(dst, world);
    return dst;
}

/* The clump extension owns no storage to free. */
static void *WorldDeInitClumpExt(void *object, RwInt32 offset, RwInt32 size)
{
    return object;
}

/* Hook light synchronization and initialize world membership. */
static void *WorldInitLightExt(void *object, RwInt32 offset, RwInt32 size)
{
    RpLight *light = object;
    WorldFrameExt *ext = LIGHT_EXT(light);
    ext->sync = light->object.sync;
    light->object.sync = WorldLightSync;
    ext->world = NULL;
    return object;
}

/* Attach a copied light to the original light's world. */
static void *WorldCopyLightExt(void *dst, const void *src, RwInt32 offset, RwInt32 size)
{
    RpWorld *world = LIGHT_EXT(src)->world;
    CopyLightMembership(dst, world);
    return dst;
}

/* Release the light's remaining ties. */
static void *WorldDeInitLightExt(void *object, RwInt32 offset, RwInt32 size)
{
    RpLight *light = object;
    CLEAR_LIGHT_TIES(light)
    return object;
}

/* Attach one atomic during clump insertion. */
static RpAtomic *WorldAddClumpAtomic(RpAtomic *atomic, void *data)
{
    RpWorldAddAtomic(data, atomic);
    return atomic;
}

/* Detach one atomic during clump removal. */
static RpAtomic *WorldRemoveClumpAtomic(RpAtomic *atomic, void *data)
{
    RpWorldRemoveAtomic(data, atomic);
    return atomic;
}

/* Write mesh indices using the geometry's materials. */
static RwStream *writeGeometryMesh(RwStream *stream, RwInt32 length, const void *object,
                                    RwInt32 offset, RwInt32 size)
{
    const RpGeometry *geometry = object;
    return _rpMeshWrite(geometry->mesh, geometry, stream, &geometry->matList);
}

/* Install the mesh read from a geometry extension. */
static RwStream *readGeometryMesh(RwStream *stream, RwInt32 length, void *object,
                                   RwInt32 offset, RwInt32 size)
{
    RpGeometry *geometry = object;
    geometry->mesh = _rpMeshRead(stream, geometry, &geometry->matList);
    return geometry->mesh ? stream : NULL;
}

/* Measure the geometry mesh chunk. */
static RwInt32 sizeGeometryMesh(const void *object, RwInt32 offset, RwInt32 size)
{
    const RpGeometry *geometry = object;
    return _rpMeshSize(geometry->mesh);
}

/* Write the platform-specific geometry data. */
static RwStream *writeGeometryNative(RwStream *stream, RwInt32 length, const void *object,
                                      RwInt32 offset, RwInt32 size)
{
    return _rpGeometryNativeWrite(stream, object);
}

/* Read the platform-specific geometry data. */
static RwStream *readGeometryNative(RwStream *stream, RwInt32 length, void *object,
                                     RwInt32 offset, RwInt32 size)
{
    if (!_rpGeometryNativeRead(stream, object))
        return NULL;
    return stream;
}

/* Measure the native geometry chunk. */
static RwInt32 sizeGeometryNative(const void *object, RwInt32 offset, RwInt32 size)
{
    return _rpGeometryNativeSize(object);
}

/* Write sector meshes using the parent world's materials. */
static RwStream *writeSectorMesh(RwStream *stream, RwInt32 length, const void *object,
                                  RwInt32 offset, RwInt32 size)
{
    const RpWorldSector *sector = object;
    RpWorld *world = RpWorldSectorGetWorld(sector);
    return _rpMeshWrite(sector->mesh, world, stream, &world->matList);
}

/* Resolve sector mesh materials against the parent world. */
static RwStream *readSectorMesh(RwStream *stream, RwInt32 length, void *object,
                                 RwInt32 offset, RwInt32 size)
{
    RpWorldSector *sector = object;
    RpWorld *world = RpWorldSectorGetWorld(sector);
    sector->mesh = _rpMeshRead(stream, world, &world->matList);
    return sector->mesh ? stream : NULL;
}

/* Measure the sector mesh chunk. */
static RwInt32 sizeSectorMesh(const void *object, RwInt32 offset, RwInt32 size)
{
    const RpWorldSector *sector = object;
    return _rpMeshSize(sector->mesh);
}

/* Advance the frame and select the camera's world before updating. */
static RwCamera *WorldCameraBeginUpdate(RwCamera *camera)
{
    WorldCameraExt *ext = CAMERA_EXT(camera);
    ourGlobals.curWorld = ext->world;
    ++ourGlobals.renderFrame;
    return ext->begin(camera);
}

/* Clear the current world and end the camera update. */
static RwCamera *WorldCameraEndUpdate(RwCamera *camera)
{
    WorldCameraExt *ext = CAMERA_EXT(camera);
    ourGlobals.curWorld = NULL;
    return ext->end(camera);
}

/* Refresh visibility after the camera's own synchronization succeeds. */
static RwObjectHasFrame *WorldCameraSync(RwObjectHasFrame *object)
{
    RwCamera *camera = (RwCamera *)object;
    WorldCameraExt *ext = CAMERA_EXT(camera);
    if (ext->sync(object)) {
        RpWorld *world = ext->world;
        if (world) {
            RwStandardFunc setOrder = ourGlobals.stdFunc[SET_RENDER_ORDER];
            WorldSyncCamera(world, camera);
            setOrder(NULL, NULL, world->renderOrder == rpWORLDRENDERFRONT2BACK);
        }
        return object;
    }
    return NULL;
}

/* Rebuild an attached atomic's sector ties after a frame update. */
static RwObjectHasFrame *WorldAtomicSync(RwObjectHasFrame *object)
{
    RpAtomic *atomic = (RpAtomic *)object;
    WorldFrameExt *ext = ATOMIC_EXT(atomic);
    if (ext->sync(object)) {
        RpWorld *world = ext->world;
        if (world) {
            CLEAR_ATOMIC_TIES(atomic)
            WorldAttachAtomicSphere(world, atomic);
        }
        return object;
    }
    return NULL;
}
