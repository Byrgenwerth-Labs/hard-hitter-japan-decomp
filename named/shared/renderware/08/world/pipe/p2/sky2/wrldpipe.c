#include "rwprivate.h"

RwInt32 rwPip2GeometryOffset, rwPip2AtomicOffset, rwPip2WorldSectorOffset;

static void *_pluginObjectCreate(void *, RwInt32, RwInt32);
static void *_pluginObjectDestroy(void *, RwInt32, RwInt32);
static void *_pluginGeometryCopy(void *, const void *, RwInt32, RwInt32);
static void *_pluginAtomicCopy(void *, const void *, RwInt32, RwInt32);
static void *_pluginSectorCopy(void *, const void *, RwInt32, RwInt32);
static RwBool _initAtomicMeshCache(void *, RwInt32, RwInt32);
static RwBool _initSectorMeshCache(void *, RwInt32, RwInt32);

/* Register a mesh cache pointer and the post-read hooks for each object type. */
RwBool _rxWorldDevicePluginAttach(void)
{
    RwInt32 hooks;
    rwPip2GeometryOffset = RpGeometryRegisterPlugin(sizeof(rxMeshCache *), PS2_MESH_PLUGIN,
        _pluginObjectCreate, _pluginObjectDestroy, _pluginGeometryCopy);
    rwPip2AtomicOffset = RpAtomicRegisterPlugin(sizeof(rxMeshCache *), PS2_MESH_PLUGIN,
        _pluginObjectCreate, _pluginObjectDestroy, _pluginAtomicCopy);
    rwPip2WorldSectorOffset = RpWorldSectorRegisterPlugin(sizeof(rxMeshCache *), PS2_MESH_PLUGIN,
        _pluginObjectCreate, _pluginObjectDestroy, _pluginSectorCopy);
    hooks = RpAtomicSetStreamAlwaysCallBack(PS2_MESH_PLUGIN, _initAtomicMeshCache);
    hooks |= RpWorldSectorSetStreamAlwaysCallBack(PS2_MESH_PLUGIN, _initSectorMeshCache);
    if ((rwPip2GeometryOffset | rwPip2AtomicOffset | rwPip2WorldSectorOffset | hooks) < 0)
        return FALSE;
    return TRUE;
}

/* Build the WorldSector manager pipeline. */
static RxPipeline *CreatePS2ManagerWorldSectorPipeline(void)
{
    RxPipeline *pipe = RxPipelineCreate();
    if (pipe) {
        RxLockedPipe *locked = RxPipelineLock(pipe);
        if (locked) {
            RxNodeDefinition *instance = RxNodeDefinitionGetPS2Manager(rxOBJTYPE_WORLDSECTOR);
            RxPipelineNode *node;

            locked = RxLockedPipeAddFragment(locked, NULL, instance, NULL);
            node = RxPipelineFindNodeByName(locked, instance->name, NULL, NULL);
            RxPipelineNodePS2ManagerGenerateCluster(node, &RxClPS2xyz, CL_XYZ);
            RxPipelineNodePS2ManagerGenerateCluster(node, &RxClPS2uv, CL_UV);
            RxPipelineNodePS2ManagerGenerateCluster(node, &RxClPS2rgba, CL_RGBA);
            RxPipelineNodePS2ManagerGenerateCluster(node, &RxClPS2normal, CL_NORMAL);
            RxPipelineNodePS2ManagerSetVUBufferSizes(node, VU_STRIDE, VU_STRIP, VU_LIST);
            locked = RxLockedPipeUnlock(locked);
            if (locked) {
                node = RxPipelineFindNodeByName(locked, instance->name, NULL, NULL);
                RxPipelineNodePS2ManagerSetVIFOffset(node, VIF_OFFSET);
                return pipe;
            }
        }
        _rxPipelineDestroy(pipe);
    }
    WORLDERROR((E_RW_DEFAULTPIPELINECREATION));
    return NULL;
}

/* Build the WorldSector combined object and material pipeline. */
static RxPipeline *CreateAllInOneWorldSectorPipeline(void)
{
    RxPipeline *pipe = RxPipelineCreate();
    if (pipe) {
        RxLockedPipe *locked = RxPipelineLock(pipe);
        if (locked) {
            RxNodeDefinition *object = RxNodeDefinitionGetPS2ObjAllInOne(rxOBJTYPE_WORLDSECTOR);
            RxNodeDefinition *instance = RxNodeDefinitionGetPS2MatInstance();
            RxNodeDefinition *bridge = RxNodeDefinitionGetPS2MatBridge();
            RxPipelineNode *node;

            locked = RxLockedPipeAddFragment(locked, NULL, object, instance, bridge, NULL);
            node = RxPipelineFindNodeByName(locked, instance->name, NULL, NULL);
            RxPipelineNodePS2MatInstanceGenerateCluster(node, &RxClPS2xyz, CL_XYZ);
            RxPipelineNodePS2MatInstanceGenerateCluster(node, &RxClPS2uv, CL_UV);
            RxPipelineNodePS2MatInstanceGenerateCluster(node, &RxClPS2rgba, CL_RGBA);
            RxPipelineNodePS2MatInstanceGenerateCluster(node, &RxClPS2normal, CL_NORMAL);
            RxPipelineNodePS2MatInstanceSetVUBufferSizes(node, VU_STRIDE, VU_STRIP, VU_LIST);
            locked = RxLockedPipeUnlock(locked);
            if (locked) {
                node = RxPipelineFindNodeByName(locked, bridge->name, NULL, NULL);
                RxNodePS2MatBridgeSetVIFOffset(node, VIF_OFFSET);
                node = RxPipelineFindNodeByName(locked, object->name, NULL, NULL);
                RxPipelineNodePS2ObjAllInOneSetGrouping(node, TRUE);
                return pipe;
            }
        }
        _rxPipelineDestroy(pipe);
    }
    WORLDERROR((E_RW_DEFAULTPIPELINECREATION));
    return NULL;
}

/* Build the Atomic manager pipeline. */
static RxPipeline *CreatePS2ManagerAtomicPipeline(void)
{
    RxPipeline *pipe = RxPipelineCreate();
    if (pipe) {
        RxLockedPipe *locked = RxPipelineLock(pipe);
        if (locked) {
            RxNodeDefinition *instance = RxNodeDefinitionGetPS2Manager(rxOBJTYPE_ATOMIC);
            RxPipelineNode *node;

            locked = RxLockedPipeAddFragment(locked, NULL, instance, NULL);
            node = RxPipelineFindNodeByName(locked, instance->name, NULL, NULL);
            RxPipelineNodePS2ManagerGenerateCluster(node, &RxClPS2xyz, CL_XYZ);
            RxPipelineNodePS2ManagerGenerateCluster(node, &RxClPS2uv, CL_UV);
            RxPipelineNodePS2ManagerGenerateCluster(node, &RxClPS2rgba, CL_RGBA);
            RxPipelineNodePS2ManagerGenerateCluster(node, &RxClPS2normal, CL_NORMAL);
            RxPipelineNodePS2ManagerSetVUBufferSizes(node, VU_STRIDE, VU_STRIP, VU_LIST);
            locked = RxLockedPipeUnlock(locked);
            if (locked) {
                node = RxPipelineFindNodeByName(locked, instance->name, NULL, NULL);
                RxPipelineNodePS2ManagerSetVIFOffset(node, VIF_OFFSET);
                return pipe;
            }
        }
        _rxPipelineDestroy(pipe);
    }
    WORLDERROR((E_RW_DEFAULTPIPELINECREATION));
    return NULL;
}

/* Build the Atomic combined object and material pipeline. */
static RxPipeline *CreateAllInOneAtomicPipeline(void)
{
    RxPipeline *pipe = RxPipelineCreate();
    if (pipe) {
        RxLockedPipe *locked = RxPipelineLock(pipe);
        if (locked) {
            RxNodeDefinition *object = RxNodeDefinitionGetPS2ObjAllInOne(rxOBJTYPE_ATOMIC);
            RxNodeDefinition *instance = RxNodeDefinitionGetPS2MatInstance();
            RxNodeDefinition *bridge = RxNodeDefinitionGetPS2MatBridge();
            RxPipelineNode *node;

            locked = RxLockedPipeAddFragment(locked, NULL, object, instance, bridge, NULL);
            node = RxPipelineFindNodeByName(locked, instance->name, NULL, NULL);
            RxPipelineNodePS2MatInstanceGenerateCluster(node, &RxClPS2xyz, CL_XYZ);
            RxPipelineNodePS2MatInstanceGenerateCluster(node, &RxClPS2uv, CL_UV);
            RxPipelineNodePS2MatInstanceGenerateCluster(node, &RxClPS2rgba, CL_RGBA);
            RxPipelineNodePS2MatInstanceGenerateCluster(node, &RxClPS2normal, CL_NORMAL);
            RxPipelineNodePS2MatInstanceSetVUBufferSizes(node, VU_STRIDE, VU_STRIP, VU_LIST);
            locked = RxLockedPipeUnlock(locked);
            if (locked) {
                node = RxPipelineFindNodeByName(locked, bridge->name, NULL, NULL);
                RxNodePS2MatBridgeSetVIFOffset(node, VIF_OFFSET);
                node = RxPipelineFindNodeByName(locked, object->name, NULL, NULL);
                RxPipelineNodePS2ObjAllInOneSetGrouping(node, TRUE);
                return pipe;
            }
        }
        _rxPipelineDestroy(pipe);
    }
    WORLDERROR((E_RW_DEFAULTPIPELINECREATION));
    return NULL;
}

/* Build the PS2 material rendering pipeline. */
RwBool _rpCreatePlatformMaterialPipelines(void)
{
    RxPipeline *pipe = RxPipelineCreate();
    if (pipe) {
        RxLockedPipe *locked = RxPipelineLock(pipe);
        if (locked) {
            RxNodeDefinition *instance = RxNodeDefinitionGetPS2MatInstance();
            RxNodeDefinition *bridge = RxNodeDefinitionGetPS2MatBridge();
            RxPipelineNode *node;

            locked = RxLockedPipeAddFragment(locked, NULL, instance, bridge, NULL);
            node = RxPipelineFindNodeByName(locked, instance->name, NULL, NULL);
            RxPipelineNodePS2MatInstanceGenerateCluster(node, &RxClPS2xyz, CL_XYZ);
            RxPipelineNodePS2MatInstanceGenerateCluster(node, &RxClPS2uv, CL_UV);
            RxPipelineNodePS2MatInstanceGenerateCluster(node, &RxClPS2rgba, CL_RGBA);
            RxPipelineNodePS2MatInstanceGenerateCluster(node, &RxClPS2normal, CL_NORMAL);
            RxPipelineNodePS2MatInstanceSetVUBufferSizes(node, VU_STRIDE, VU_STRIP, VU_LIST);
            locked = RxLockedPipeUnlock(locked);
            if (locked) {
                node = RxPipelineFindNodeByName(locked, bridge->name, NULL, NULL);
                RxNodePS2MatBridgeSetVIFOffset(node, VIF_OFFSET);
                PIPES->platformMaterialPipeline = pipe;
                RpMaterialSetDefaultRenderPipeline(pipe);
                return TRUE;
            }
        }
        _rxPipelineDestroy(pipe);
    }
    WORLDERROR((E_RW_DEFAULTPIPELINECREATION));
    return FALSE;
}

/* Create an object-only pipeline that can dispatch to separate materials. */
static RxPipeline *createVanillaWorldSectorPipeline(void)
{
    RxPipeline *pipe = RxPipelineCreate();
    if (pipe) {
        RxLockedPipe *locked = RxPipelineLock(pipe);
        if (locked) {
            RxNodeDefinition *object = RxNodeDefinitionGetPS2ObjAllInOne(rxOBJTYPE_WORLDSECTOR);
            locked = RxLockedPipeAddFragment(locked, NULL, object, NULL);
            if (RxLockedPipeUnlock(locked))
                return pipe;
        }
        _rxPipelineDestroy(pipe);
    }
    WORLDERROR((E_RW_DEFAULTPIPELINECREATION));
    return NULL;
}

/* Release a complete or partially built set of WorldSector pipelines. */
static void destroyWorldSectorPipes(void)
{
    RpWorldSetDefaultSectorInstancePipeline(NULL);
    RELEASEPIPE(PIPES->platformWorldSectorPipeline);
    RELEASEPIPE(PIPES->allInOneWorldSectorPipeline);
    RELEASEPIPE(PIPES->vanillaWorldSectorPipeline);
}

/* Install all three WorldSector pipelines and make the manager the default. */
RwBool _rpCreatePlatformWorldSectorPipelines(void)
{
    if ((PIPES->platformWorldSectorPipeline = CreatePS2ManagerWorldSectorPipeline()) &&
        (PIPES->allInOneWorldSectorPipeline = CreateAllInOneWorldSectorPipeline()) &&
        (PIPES->vanillaWorldSectorPipeline = createVanillaWorldSectorPipeline())) {
        RpWorldSetDefaultSectorInstancePipeline(PIPES->platformWorldSectorPipeline);
        return TRUE;
    }
    destroyWorldSectorPipes();
    return FALSE;
}

/* Create an object-only pipeline that can dispatch to separate materials. */
static RxPipeline *createVanillaAtomicPipeline(void)
{
    RxPipeline *pipe = RxPipelineCreate();
    if (pipe) {
        RxLockedPipe *locked = RxPipelineLock(pipe);
        if (locked) {
            RxNodeDefinition *object = RxNodeDefinitionGetPS2ObjAllInOne(rxOBJTYPE_ATOMIC);
            locked = RxLockedPipeAddFragment(locked, NULL, object, NULL);
            if (RxLockedPipeUnlock(locked))
                return pipe;
        }
        _rxPipelineDestroy(pipe);
    }
    WORLDERROR((E_RW_DEFAULTPIPELINECREATION));
    return NULL;
}

/* Release a complete or partially built set of Atomic pipelines. */
static void destroyAtomicPipes(void)
{
    RpAtomicSetDefaultInstancePipeline(NULL);
    RELEASEPIPE(PIPES->platformAtomicPipeline);
    RELEASEPIPE(PIPES->allInOneAtomicPipeline);
    RELEASEPIPE(PIPES->vanillaAtomicPipeline);
}

/* Install all three Atomic pipelines and make the manager the default. */
RwBool _rpCreatePlatformAtomicPipelines(void)
{
    if ((PIPES->platformAtomicPipeline = CreatePS2ManagerAtomicPipeline()) &&
        (PIPES->allInOneAtomicPipeline = CreateAllInOneAtomicPipeline()) &&
        (PIPES->vanillaAtomicPipeline = createVanillaAtomicPipeline())) {
        RpAtomicSetDefaultInstancePipeline(PIPES->platformAtomicPipeline);
        return TRUE;
    }
    destroyAtomicPipes();
    return FALSE;
}

/* Return the PS2Manager pipeline for atomics. */
RxPipeline *RpAtomicSkyGetPS2ManagerPipeline(void)
{
    return PIPES->platformAtomicPipeline;
}

/* Return the AllInOne pipeline for atomics. */
RxPipeline *RpAtomicSkyGetAllInOnePipeline(void)
{
    return PIPES->allInOneAtomicPipeline;
}

/* Return the Vanilla pipeline for atomics. */
RxPipeline *RpAtomicSkyGetVanillaPipeline(void)
{
    return PIPES->vanillaAtomicPipeline;
}

/* Return the PS2Manager pipeline for world sectors. */
RxPipeline *RpWorldSectorSkyGetPS2ManagerPipeline(void)
{
    return PIPES->platformWorldSectorPipeline;
}

/* Return the AllInOne pipeline for world sectors. */
RxPipeline *RpWorldSectorSkyGetAllInOnePipeline(void)
{
    return PIPES->allInOneWorldSectorPipeline;
}

/* Return the Vanilla pipeline for world sectors. */
RxPipeline *RpWorldSectorSkyGetVanillaPipeline(void)
{
    return PIPES->vanillaWorldSectorPipeline;
}

/* Reset the default and release the platform Material pipelines. */
void _rpDestroyPlatformMaterialPipelines(void)
{
    RpMaterialSetDefaultRenderPipeline(NULL);
    RELEASEPIPE(PIPES->platformMaterialPipeline);
}

/* Reset the default and release the platform Atomic pipelines. */
void _rpDestroyPlatformAtomicPipelines(void)
{
    destroyAtomicPipes();
}

/* Reset the default and release the platform WorldSector pipelines. */
void _rpDestroyPlatformWorldSectorPipelines(void)
{
    destroyWorldSectorPipes();
}

/* Start with no cached meshes. */
static void *_pluginObjectCreate(void *object, RwInt32 offset, RwInt32 size)
{
    *MESHCACHE(object, offset) = NULL;
    return object;
}

/* Destroy any cache owned by this object. */
static void *_pluginObjectDestroy(void *object, RwInt32 offset, RwInt32 size)
{
    rxMeshCache *cache = *MESHCACHE(object, offset);
    if (cache)
        rpObjectDestroyMeshCache(cache);
    return object;
}

/* Prepare an independent mesh cache for the copied geometry. */
static void *_pluginGeometryCopy(void *dst, const void *src, RwInt32 offset, RwInt32 size)
{
    RpGeometry *object = dst;
    if (object->mesh) {
        if (!*rpObjectGetMeshCache(MESHCACHE(object, rwPip2GeometryOffset), object->mesh->numMeshes))
            return NULL;
    } else {
        *MESHCACHE(object, offset) = NULL;
    }
    return dst;
}

/* Prepare an independent mesh cache for the copied atomic. */
static void *_pluginAtomicCopy(void *dst, const void *src, RwInt32 offset, RwInt32 size)
{
    RpAtomic *object = dst;
    if (object->geometry->mesh) {
        if (!*rpObjectGetMeshCache(MESHCACHE(object, rwPip2AtomicOffset), object->geometry->mesh->numMeshes))
            return NULL;
    } else {
        *MESHCACHE(object, offset) = NULL;
    }
    return dst;
}

/* Prepare an independent mesh cache for the copied world sector. */
static void *_pluginSectorCopy(void *dst, const void *src, RwInt32 offset, RwInt32 size)
{
    RpWorldSector *object = dst;
    if (object->mesh) {
        if (!*rpObjectGetMeshCache(MESHCACHE(object, rwPip2WorldSectorOffset), object->mesh->numMeshes))
            return NULL;
    } else {
        *MESHCACHE(object, offset) = NULL;
    }
    return dst;
}

/* Share a single-target geometry cache, keeping morphing caches per atomic. */
static RwBool _initAtomicMeshCache(void *object, RwInt32 offset, RwInt32 size)
{
    RpAtomic *atomic = object;
    RpGeometry *geometry = atomic->geometry;
    if (geometry->mesh) {
        if (RpGeometryGetNumMorphTargets(geometry) == 1) {
            if (!*rpObjectGetMeshCache(MESHCACHE(geometry, rwPip2GeometryOffset),
                                       geometry->mesh->numMeshes))
                return FALSE;
        } else {
            if (!*rpObjectGetMeshCache(MESHCACHE(atomic, rwPip2AtomicOffset),
                                       geometry->mesh->numMeshes))
                return FALSE;
        }
    }
    return TRUE;
}

/* Allocate slots for the meshes read with the sector. */
static RwBool _initSectorMeshCache(void *object, RwInt32 offset, RwInt32 size)
{
    RpWorldSector *sector = object;
    if (sector->mesh) {
        if (!*rpObjectGetMeshCache(MESHCACHE(sector, rwPip2WorldSectorOffset),
                                   sector->mesh->numMeshes))
            return FALSE;
    }
    return TRUE;
}
