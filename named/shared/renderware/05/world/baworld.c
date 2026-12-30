#include "rwprivate.h"

RwPluginRegistry worldTKList = { sizeof(RpWorld), sizeof(RpWorld) };
static RwSurfaceProperties defaultSurfaceProps;
static RwModuleInfo worldModule;

#define WORLD_GLOBALS RW_OFFSET(WorldGlobals, &ourGlobals, worldModule.globalsOffset)
#define PIPE_GLOBALS RW_OFFSET(rwPipeGlobals, &ourGlobals, rxPipelineGlobalsOffset)
#define WORLD_BLOCK_SIZE 3

static RpWorldSector *WorldFindSector(RpWorldSector *, void *);
static RpWorldSector *WorldSectorRender(RpWorldSector *, void *);
static void WorldSectorDeinstanceAll(RpSector *);
static void *WorldClose(void *, RwInt32, RwInt32);
static void *WorldOpen(void *, RwInt32, RwInt32);

/* Save right subtrees while descending the left side of the partition. */
#define FOR_EACH_SECTOR(world, leaf) { \
    RpSector *stack[WORLD_DEPTH]; \
    RwInt32 depth = 0; \
    RpSector *node = (world)->rootSector; \
    while (depth >= 0) { \
        if (node->type < 0) { \
            RpWorldSector *leaf = (RpWorldSector *)node;
#define END_SECTORS \
            node = stack[depth--]; \
        } else { \
            RpPlaneSector *plane = (RpPlaneSector *)node; \
            node = plane->leftSubTree; \
            stack[++depth] = plane->rightSubTree; \
        } \
    } \
}

#define RENDER_ATOMICS(list) { \
    end = &(list).link; \
    for (link = (list).link.next; link != end; link = link->next) { \
        RpAtomic *atomic = ENTRY(link, RpTie, lAtomicInWorldSector)->apAtom; \
        if ((atomic->object.object.flags & rpATOMICRENDER) && \
            atomic->renderFrame != ourGlobals.renderFrame) { \
            const RwSphere *sphere = _rpAtomicCalcWorldBoundingSphere(atomic); \
            if (RwCameraFrustumTestSphere(CURRENT_CAMERA, sphere) != rwSPHEREOUTSIDE) \
                atomic->renderCallBack(atomic); \
            atomic->renderFrame = ourGlobals.renderFrame; \
        } \
    } \
}

/* Test and render each atomic at most once in this frame. */
static void WorldSectorRenderAtomics(RpWorldSector *sector)
{
    RwLLLink *link, *end;
    RENDER_ATOMICS(sector->collAtomicsInWorldSector);
    RENDER_ATOMICS(sector->noCollAtomicsInWorldSector);
}

#define DESTROY_TIES(list, type, field, destroy) { \
    RwLLLink *link = (list).link.next; \
    while (link != &(list).link) { \
        type *tie = ENTRY(link, type, field); \
        link = link->next; \
        destroy(tie); \
    } \
}

#define RELEASE_SECTOR(sector) { \
    if ((sector)->repEntry) \
        RwResourcesFreeResEntry((sector)->repEntry); \
    DESTROY_TIES((sector)->collAtomicsInWorldSector, RpTie, lAtomicInWorldSector, _rpTieDestroy); \
    DESTROY_TIES((sector)->noCollAtomicsInWorldSector, RpTie, lAtomicInWorldSector, _rpTieDestroy); \
    DESTROY_TIES((sector)->lightsInWorldSector, RpLightTie, lightInWorldSector, _rpLightTieDestroy); \
    rwPluginRegistryDeInitObject(&sectorTKList, sector); \
}

#define FREE_ARRAY(array) { \
    if (array) { \
        FREE(array); \
        (array) = NULL; \
    } \
}

/* Destroy a tree whose sectors and vertex arrays were allocated separately. */
static void WorldSectorDestroyRecurse(RpSector *node)
{
    switch (node->type) {
    case WORLD_LEAF:
    {
        RpWorldSector *sector = (RpWorldSector *)node;
        RELEASE_SECTOR(sector);
        FREE_ARRAY(sector->vertices);
        FREE_ARRAY(sector->normals);
        FREE_ARRAY(sector->preLitLum);
        FREE_ARRAY(sector->polygons);
        FREE_ARRAY(sector->colSectorRoot);
        FREE_ARRAY(sector->vertexTexCoords);
        FREE(sector);
        break;
    }
    case BUILD_LEAF:
        FREE(node);
        break;
    default:
    {
        RpPlaneSector *plane = (RpPlaneSector *)node;
        WorldSectorDestroyRecurse(plane->leftSubTree);
        plane->leftSubTree = NULL;
        WorldSectorDestroyRecurse(plane->rightSubTree);
        plane->rightSubTree = NULL;
        FREE(plane);
        break;
    }
    }
}

/* Install an optimized mesh and release a failed build. */
static inline RpWorld *InstallMesh(RpWorld *world, RpWorldSector *sector, RpBuildMesh *build)
{
    RpMeshHeader *mesh;
    if (world->object.flags & rpWORLDTRISTRIP)
        mesh = _rpMeshOptimise(build, rpMESHHEADERTRISTRIP);
    else
        mesh = _rpMeshOptimise(build, 0);
    if (!mesh) {
        _rpBuildMeshDestroy(build);
        return NULL;
    }
    sector->mesh = mesh;
    return world;
}

/* Build missing sector meshes using each sector's material window. */
RpWorld *RpWorldUnlock(RpWorld *world)
{
    FOR_EACH_SECTOR(world, sector)
        RpMaterial **materials = world->matList.materials + sector->matListWindowBase;
        if (!sector->mesh) {
            RwInt32 i;
            RpBuildMesh *build = _rpBuildMeshCreate(sector->numPolygons);
            if (!build)
                return NULL;
            for (i = 0; i < sector->numPolygons; ++i) {
                RpPolygon *poly = &sector->polygons[i];
                _rpBuildMeshAddTriangle(build, materials[poly->matIndex],
                    poly->vertIndex[0], poly->vertIndex[1], poly->vertIndex[2]);
            }
            world = InstallMesh(world, sector, build);
            if (!world)
                return NULL;
        }
    END_SECTORS;
    return world;
}

/* Discard generated meshes before editing world geometry. */
static inline RpWorld *DiscardMeshes(RpWorld *world)
{
    FOR_EACH_SECTOR(world, sector)
        if (sector->mesh) {
            _rpMeshDestroy(sector->mesh);
            sector->mesh = NULL;
        }
    END_SECTORS;
    return world;
}

/* Search the leaves of a world with separately allocated sectors. */
static inline RwBool SectorInTree(RpWorld *world, const RpWorldSector *sector)
{
    SectorSearch search;
    search.sector = sector;
    search.found = FALSE;
    RpWorldForAllWorldSectors(world, WorldFindSector, &search);
    return search.found;
}

/* Remove the world from the engine's allocation list. */
static inline void UnlinkWorld(RpWorld *world)
{
    RwLinkList *list = &WORLD_GLOBALS->worlds;
    RwLLLink *link;
    for (link = list->link.next; link != &list->link; link = link->next) {
        WorldEntry *entry = ENTRY(link, WorldEntry, link);
        if (entry->world == world) {
            UNLINK(entry->link);
            ourGlobals.memoryFree(WORLD_GLOBALS->entries, entry);
            return;
        }
    }
}

#define INSERT_WORLD(entry) do { \
    RwLLLink *head = &WORLD_GLOBALS->worlds.link; \
    (entry)->link.next = head->next; \
    (entry)->link.prev = head; \
    head->next->prev = &(entry)->link; \
    head->next = &(entry)->link; \
} while (0)

/* Record the world allocation for sector ownership queries. */
static inline void LinkWorld(RpWorld *world, RwUInt32 size)
{
    WorldEntry *entry = ourGlobals.memoryAlloc(WORLD_GLOBALS->entries);
    if (entry) {
        entry->size = size;
        entry->world = world;
        INSERT_WORLD(entry);
    }
}

/* Release resources in a tree held inside one world allocation. */
static inline void ReleaseSectorTree(RpSector *node)
{
    switch (node->type) {
    case WORLD_LEAF:
    {
        RpWorldSector *sector = (RpWorldSector *)node;
        RELEASE_SECTOR(sector);
        break;
    }
    case BUILD_LEAF:
        break;
    default:
    {
        RpPlaneSector *plane = (RpPlaneSector *)node;
        WorldSectorDeinstanceAll(plane->leftSubTree);
        WorldSectorDeinstanceAll(plane->rightSubTree);
        break;
    }
    }
}

/* Unregister the world and release meshes, materials, sectors and plugins. */
RwBool RpWorldDestroy(RpWorld *world)
{
    UnlinkWorld(world);
    DiscardMeshes(world);
    _rpMaterialListDeinitialize(&world->matList);
    if (world->object.privateFlags & rpWORLDSINGLEMALLOC) {
        ReleaseSectorTree(world->rootSector);
        rwPluginRegistryDeInitObject(&worldTKList, world);
        FREE(world);
    } else {
        WorldSectorDestroyRecurse(world->rootSector);
        rwPluginRegistryDeInitObject(&worldTKList, world);
        FREE(world);
    }
    return TRUE;
}

/* Create an empty world with a single leaf covering the supplied box. */
RpWorld *RpWorldCreate(RwBBox *boundingBox)
{
    RpWorldSector *sector;
    RpWorld *world = MALLOC(worldTKList.sizeOfStruct);
    if (!world) {
        WORLD_ERROR((E_RW_NOMEM, worldTKList.sizeOfStruct));
        return NULL;
    }
    INIT_WORLD_OBJECT(world);
    _rpMaterialListInitialize(&world->matList);
    world->renderOrder = rpWORLDRENDERBACK2FRONT;
    RpWorldSetFlags(world, 0);
    sector = MALLOC(sectorTKList.sizeOfStruct);
    if (!sector) {
        WORLD_ERROR((E_RW_NOMEM, sizeof(sector)));
        FREE(world);
        return NULL;
    }
    sector->type = WORLD_LEAF;
    sector->colSectorRoot = NULL;
    sector->repEntry = NULL;
    sector->mesh = NULL;
    LIST_INIT(sector->collAtomicsInWorldSector);
    LIST_INIT(sector->noCollAtomicsInWorldSector);
    LIST_INIT(sector->lightsInWorldSector);
    sector->numVertices = 0;
    sector->numPolygons = 0;
    sector->vertices = NULL;
    sector->polygons = NULL;
    sector->normals = NULL;
    sector->vertexTexCoords = NULL;
    sector->preLitLum = NULL;
    sector->boundingBox.inf = boundingBox->inf;
    sector->boundingBox.sup = boundingBox->sup;
    world->worldOrigin.x = world->worldOrigin.y = world->worldOrigin.z = 0.0f;
    sector->pipeline = NULL;
    world->rootSector = (RpSector *)sector;
    world->boundingBox.inf = boundingBox->inf;
    world->boundingBox.sup = boundingBox->sup;
    LIST_INIT(world->clumpList);
    world->numClumpsInWorld = 0;
    world->currentClumpLink = &world->clumpList.link;
    world->surfaceProps = defaultSurfaceProps;
    LIST_INIT(world->lightList);
    LIST_INIT(world->directionalLightList);
    world->renderCallBack = _rpSectorDefaultRenderCallBack;
    world->pipeline = NULL;
    LinkWorld(world, worldTKList.sizeOfStruct);
    rwPluginRegistryInitObject(&worldTKList, world);
    rwPluginRegistryInitObject(&sectorTKList, sector);
    if (!RpWorldUnlock(world)) {
        RpWorldDestroy(world);
        return NULL;
    }
    return world;
}

/* Register world modules and install the object and device extensions. */
RwBool RpWorldPluginAttach(void)
{
    RwInt32 result;
    result = RwEngineRegisterPlugin(sizeof(RwFreeList *), MAT_MODULE, _rpMaterialOpen, _rpMaterialClose);
    result |= RwEngineRegisterPlugin(sizeof(MeshGlobals), MESH_MODULE, _rpMeshOpen, _rpMeshClose);
    result |= RwEngineRegisterPlugin(sizeof(rpGeometryGlobals), GEOM_MODULE, _rpGeometryOpen, _rpGeometryClose);
    result |= RwEngineRegisterPlugin(2 * sizeof(RwFreeList *), CLUMP_MODULE, _rpClumpOpen, _rpClumpClose);
    result |= RwEngineRegisterPlugin(sizeof(RwFreeList *), LIGHT_MODULE, _rpLightOpen, _rpLightClose);
    result |= RwEngineRegisterPlugin(0, SECTOR_MODULE, _rpSectorOpen, _rpSectorClose);
    result |= RwEngineRegisterPlugin(sizeof(WorldGlobals), WORLD_MODULE, WorldOpen, WorldClose);
    result |= RwEngineRegisterPlugin(0, BIN_WORLD_MODULE, _rpBinaryWorldOpen, _rpBinaryWorldClose);
    if (result < 0)
        return FALSE;
    if (!_rpWorldObjRegisterExtensions())
        return FALSE;
    if (!_rxWorldDevicePluginAttach())
        return FALSE;
    return TRUE;
}

/* Enclose both corners of every leaf in the world box. */
RwBool _rpWorldFindBBox(RpWorld *world, RwBBox *box)
{
    RwBool initialized = FALSE;
    FOR_EACH_SECTOR(world, sector)
        if (!initialized) {
            RwBBoxInitialize(box, &sector->boundingBox.inf);
            initialized = TRUE;
        } else
            RwBBoxAddPoint(box, &sector->boundingBox.inf);
        RwBBoxAddPoint(box, &sector->boundingBox.sup);
    END_SECTORS;
    return TRUE;
}

/* Find the last occupied slot of the one-based collision tree. */
RwInt32 _rpCollSectorFindSize(const RpCollSector *tree)
{
    if (tree) {
        RwInt32 index = 1, last = 1;
        RwInt32 stack[COLL_DEPTH], depth = 0;
        while (depth >= 0) {
            if (index > last)
                last = index;
            if (tree[index].cType & COLL_SPLIT) {
                stack[++depth] = 2 * index + 1;
                index *= 2;
            } else
                index = stack[depth--];
        }
        return (last + 1) * sizeof(RpCollSector);
    }
    return 0;
}

/* Visit global lights in the current world. */
RwBool _rpWorldForAllGlobalLights(RpLightCallBack callback, void *data)
{
    RwLinkList *list = &CURRENT_WORLD->directionalLightList;
    RwLLLink *link = list->link.next;
    while (link != &list->link) {
        RpLight *light = ENTRY(link, RpLight, inWorld);
        RwLLLink *next = link->next;
        if (light && !callback(light, data))
            return TRUE;
        link = next;
    }
    return TRUE;
}

/* Visit the local lights tied to a sector. */
RpWorldSector *_rpWorldSectorForAllLocalLights(RpWorldSector *sector, RpLightCallBack callback, void *data)
{
    RwLLLink *link = sector->lightsInWorldSector.link.next;
    RwLLLink *end = &sector->lightsInWorldSector.link;
    while (link != end) {
        RpLight *light = ENTRY(link, RpLightTie, lightInWorldSector)->light;
        RwLLLink *next = link->next;
        if (light && !callback(light, data))
            return sector;
        link = next;
    }
    return sector;
}

/* Choose the sector, world or engine pipeline in order of preference. */
RpWorldSector *_rpSectorDefaultRenderCallBack(RpWorldSector *sector)
{
    RxPipeline *pipeline = sector->pipeline;
    if (!pipeline) {
        pipeline = CURRENT_WORLD->pipeline;
        if (!pipeline)
            pipeline = PIPE_GLOBALS->currentWorldSectorPipeline;
    }
    if (!RxPipelineExecute(pipeline, sector, TRUE))
        return NULL;
    return sector;
}

/* Discard generated meshes before editing world geometry. */
RpWorld *RpWorldLock(RpWorld *world)
{
    return DiscardMeshes(world);
}

/* Record the world allocation for sector ownership queries. */
void _rpWorldRegisterWorld(RpWorld *world, RwUInt32 size)
{
    LinkWorld(world, size);
}

/* Remove the world from the engine's allocation list. */
void _rpWorldUnregisterWorld(RpWorld *world)
{
    UnlinkWorld(world);
}

#define VISIT_LIST(list, type, field) { \
    if ((list).link.next != &(list).link) { \
        RwLLLink *link = (list).link.next; \
        RwLLLink *end = &(list).link; \
        while (end != link) { \
            type *object = ENTRY(link, type, field); \
            RwLLLink *next = link->next; \
            if (!callback(object, data)) \
                return world; \
            link = next; \
        } \
    } \
}

/* Visit clumps, saving the next link before calling the user. */
RpWorld *RpWorldForAllClumps(RpWorld *world, RpClumpCallBack callback, void *data)
{
    VISIT_LIST(world->clumpList, RpClump, inWorldLink);
    return world;
}

/* Visit the materials present when the traversal began. */
RpWorld *RpWorldForAllMaterials(RpWorld *world, RpMaterialCallBack callback, void *data)
{
    RwInt32 i, count = world->matList.numMaterials;
    for (i = 0; i < count; ++i)
        if (!callback(world->matList.materials[i], data))
            return world;
    return world;
}

/* Visit global lights before local lights. */
RpWorld *RpWorldForAllLights(RpWorld *world, RpLightCallBack callback, void *data)
{
    VISIT_LIST(world->directionalLightList, RpLight, inWorld);
    VISIT_LIST(world->lightList, RpLight, inWorld);
    return world;
}

/* Walk the leaf sectors in left-to-right order. */
RpWorld *RpWorldForAllWorldSectors(RpWorld *world, RpWorldSectorCallBack callback, void *data)
{
    FOR_EACH_SECTOR(world, sector)
        if (!callback(sector, data))
            return world;
    END_SECTORS;
    return world;
}

/* Render the sectors seen by the current camera. */
RpWorld *RpWorldRender(RpWorld *world)
{
    RwCameraForAllSectorsInFrustum(CURRENT_CAMERA, WorldSectorRender, world);
    return world;
}

/* Set the order of traversal for camera synchronization. */
RpWorld *RpWorldSetRenderOrder(RpWorld *world, RpWorldRenderOrder order)
{
    world->renderOrder = order;
    return world;
}

/* Return the world's traversal order. */
RpWorldRenderOrder RpWorldGetRenderOrder(const RpWorld *world)
{
    return world->renderOrder;
}

/* Report the obsolete query and return a fresh state number. */
RwUInt32 _rpWorldGetState(const RpWorld *world)
{
    static RwUInt32 stateCount = 0;
    WORLD_ERROR((E_RW_REDUNDANT_FUNCTION));
    return stateCount++;
}

/* Look up a material by its world index. */
RpMaterial *RpWorldGetMaterial(const RpWorld *world, RwInt32 index)
{
    return world->matList.materials[index];
}

/* Count materials in the world. */
RwInt32 RpWorldGetNumMaterials(const RpWorld *world)
{
    return world->matList.numMaterials;
}

/* Count clumps in the world. */
RwInt32 RpWorldGetNumClumps(const RpWorld *world)
{
    return world->numClumpsInWorld;
}

/* Return the extent of the world. */
const RwBBox *RpWorldGetBBox(const RpWorld *world)
{
    return &world->boundingBox;
}

/* Report the obsolete origin query and return the stored vector. */
const RwV3d *RpWorldGetOrigin(const RpWorld *world)
{
    WORLD_ERROR((E_RW_REDUNDANT_FUNCTION));
    return &world->worldOrigin;
}

/* Copy the world surface coefficients. */
RpWorld *_rpWorldSetSurfaceProperties(RpWorld *world, const RwSurfaceProperties *props)
{
    world->surfaceProps = *props;
    return world;
}

/* Return the world surface coefficients. */
const RwSurfaceProperties *_rpWorldGetSurfaceProperties(const RpWorld *world)
{
    return &world->surfaceProps;
}

/* Install the sector renderer. */
RpWorld *RpWorldSetSectorRenderCallBack(RpWorld *world, RpWorldSectorCallBackRender callback)
{
    world->renderCallBack = callback;
    return world;
}

/* Return the installed sector renderer. */
RpWorldSectorCallBackRender RpWorldGetSectorRenderCallBack(const RpWorld *world)
{
    return world->renderCallBack;
}

/* Locate the owning allocation, walking separately allocated trees as needed. */
RpWorld *RpWorldSectorGetWorld(const RpWorldSector *sector)
{
    RwLinkList *list = &WORLD_GLOBALS->worlds;
    RwLLLink *link;
    for (link = list->link.next; link != &list->link; link = link->next) {
        WorldEntry *entry = ENTRY(link, WorldEntry, link);
        RpWorld *world = entry->world;
        if (world->object.privateFlags & rpWORLDSINGLEMALLOC) {
            if ((const RwUInt8 *)sector >= (RwUInt8 *)world &&
                (const RwUInt8 *)sector < (RwUInt8 *)world + entry->size)
                return world;
        } else if (SectorInTree(world, sector))
            return entry->world;
    }
    return NULL;
}

/* Store the public world flags. */
RpWorld *RpWorldSetFlags(RpWorld *world, RwUInt32 flags)
{
    world->object.flags = flags;
    return world;
}

/* Return the public world flags. */
RwUInt32 RpWorldGetFlags(const RpWorld *world)
{
    return world->object.flags;
}

/* Expand one sector polygon using the world's materials and flags. */
RpWorld *RpWorldWorldSectorInstancePolygon(RpWorld *world, RpWorldSector *sector,
    RwInt32 index, RpWorldVertex *vertices, RpMaterial **material)
{
    if (!_rpWorldSectorInstancePolygon(&world->matList, world->object.flags,
                                        sector, index, vertices, material))
        return NULL;
    return world;
}

/* Reserve plugin storage and install the object callbacks. */
RwInt32 RpWorldRegisterPlugin(RwInt32 size, RwUInt32 id,
    RwPluginObjectConstructor construct, RwPluginObjectDestructor destruct,
    RwPluginObjectCopy copy)
{
    return rwPluginRegistryAddPlugin(&worldTKList, size, id, construct, destruct, copy);
}

/* Install the streaming callbacks for a registered plugin. */
RwInt32 RpWorldRegisterPluginStream(RwUInt32 id,
    RwPluginDataChunkReadCallBack read, RwPluginDataChunkWriteCallBack write,
    RwPluginDataChunkGetSizeCallBack getSize)
{
    return rwPluginRegistryAddPluginStream(&worldTKList, id, read, write, getSize);
}

/* Set the callback that runs even when the stream omits this plugin. */
RwInt32 RpWorldSetStreamAlwaysCallBack(RwUInt32 id, RwPluginDataChunkAlwaysCallBack always)
{
    return rwPluginRegistryAddPluginStreamAlwaysCB(&worldTKList, id, always);
}

/* Look up the plugin's offset in a world. */
RwInt32 RpWorldGetPluginOffset(RwUInt32 id)
{
    return rwPluginRegistryGetPluginOffset(&worldTKList, id);
}

/* Plugin validation always succeeds in this build. */
RwBool RpWorldValidatePlugins(const RpWorld *world)
{
    return TRUE;
}

/* Stop the search on reaching the requested sector. */
static RpWorldSector *WorldFindSector(RpWorldSector *sector, void *data)
{
    SectorSearch *search = data;
    if (search->sector == sector) {
        search->found = TRUE;
        return NULL;
    }
    return sector;
}

/* Render the sector and then its visible atomics. */
static RpWorldSector *WorldSectorRender(RpWorldSector *sector, void *data)
{
    if (RpWorldSectorRender(sector))
        WorldSectorRenderAtomics(sector);
    return sector;
}

/* Release resources in a tree held inside one world allocation. */
static void WorldSectorDeinstanceAll(RpSector *node)
{
    ReleaseSectorTree(node);
}

/* Release the registration pool and close world pipelines. */
static void *WorldClose(void *instance, RwInt32 offset, RwInt32 size)
{
    if (WORLD_GLOBALS->entries) {
        RwFreeListDestroy(WORLD_GLOBALS->entries);
        WORLD_GLOBALS->entries = NULL;
    }
    rpWorldPipelineClose();
    --worldModule.numInstances;
    return instance;
}

/* Set the surface defaults and initialize the world registry. */
static void *WorldOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    defaultSurfaceProps.ambient = 0.0f;
    defaultSurfaceProps.diffuse = 0.0f;
    defaultSurfaceProps.specular = 0.0f;
    worldModule.globalsOffset = offset;
    if (!rpWorldPipelineOpen())
        return NULL;
    WORLD_GLOBALS->entries = RwFreeListCreate(sizeof(WorldEntry), WORLD_BLOCK_SIZE, 0);
    if (!WORLD_GLOBALS->entries)
        return NULL;
    {
        RwLinkList *list = &WORLD_GLOBALS->worlds;
        LIST_INIT(*list);
    }
    ++worldModule.numInstances;
    return instance;
}
