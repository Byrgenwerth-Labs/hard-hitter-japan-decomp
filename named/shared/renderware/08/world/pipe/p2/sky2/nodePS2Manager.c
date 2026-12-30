#include "rwprivate.h"

/* Initialize each manager stage using the standalone node's initialization code. */
static RwBool PS2ManagerPipelineNodeInit(RxPipelineNode *node)
{
    rxManagerData *data;
    RwBool result;
    if (!_rwPS2ObjAllInOnePipelineNodeInit(node))
        return FALSE;
    data = node->privateData;
    {
        rxInstanceFirst temp;
        node->privateData = &temp;
        COPY_STAGES(&temp, data);
        result = _rwPS2MatInstancePipelineNodeInit(node);
        COPY_STAGES(data, &temp);
        node->privateData = data;
    }
    if (!result)
        return FALSE;
    {
        rxBridgeFirst temp;
        node->privateData = &temp;
        COPY_STAGES(&temp, data);
        result = _rwPS2MatBridgePipelineNodeInit(node);
        COPY_STAGES(data, &temp);
        node->privateData = data;
    }
    data->callback = NULL;
    data->primInfo.divisor[rwPRIMTYPELINELIST] = 1;
    data->primInfo.divisor[rwPRIMTYPEPOLYLINE] = 2;
    data->primInfo.divisor[rwPRIMTYPETRILIST] = 1;
    data->primInfo.divisor[rwPRIMTYPETRISTRIP] = 1;
    data->primInfo.divisor[rwPRIMTYPETRIFAN] = 3;
    data->primInfo.divisor[rwPRIMTYPEPOINTLIST] = 1;
    data->primInfo.overlap[rwPRIMTYPELINELIST] = 0;
    data->primInfo.overlap[rwPRIMTYPEPOLYLINE] = 1;
    data->primInfo.overlap[rwPRIMTYPETRILIST] = 0;
    data->primInfo.overlap[rwPRIMTYPETRISTRIP] = 2;
    data->primInfo.overlap[rwPRIMTYPETRIFAN] = 2;
    data->primInfo.overlap[rwPRIMTYPEPOINTLIST] = 0;
    return result;
}

/* Map the manager's cluster slots to the local cluster array.
 * The executable copies the old data pointer to the cursor before clearing data. */
#define PREPARE_CLUSTERS(node, stage, clustersLocal) { \
    rxInstanceData *instance = (stage); \
    RwUInt32 index; \
    for (index = 0; index < instance->numClusters; index++) { \
        RwUInt32 slot = (node)->inputToClusterSlot[instance->inputs[index]]; \
        RxCluster *cluster = &(clustersLocal)[slot]; \
        RxPipelineCluster *ref = (node)->slotClusterRefs[slot]; \
        cluster->attributes = ref->creationAttributes; \
        instance->clusters[index] = cluster; \
        cluster->currentData = cluster->data; \
        cluster->flags = 0; \
        cluster->clusterRef = ref; \
        cluster->data = NULL; \
    } \
}

/* Pass the mesh, session and visible clusters to the application hook. */
#define CALL_INSTANCE_HOOK(managerData, ps2mesh, dmaSession) { \
    if ((managerData)->callback) { \
        void *args[CL_MAXCL + 2]; \
        rxResourceData *res = RESDATA(*(ps2mesh)->cacheEntryRef); \
        RwUInt32 index, count = (managerData)->instance.numClusters; \
        args[0] = (ps2mesh); \
        args[1] = (dmaSession); \
        for (index = 0; index < count; index++) \
            args[index + 2] = res->storage[index].data; \
        (managerData)->callback(args, count + 2); \
    } \
}

/* Split immediate primitives into batches that fit the circular allocator. */
static RwBool PS2ManagerIm3DNodeBody(RxPipelineNode *node, const RxPipelineNodeParam *params)
{
    RxPS2DMASessionRecord session;
    RxPS2Mesh ps2Mesh;
    RxCluster clusters[MAX_MANAGER_CLUSTERS];
    RwIm3DVertex first, saved;
    RwResEntry *entry;
    rxSingleMesh single;
    rwIm3DPoolStash *stash = params->dataParam;
    rxManagerData *manager = node->privateData;
    rxInstanceData *data = &manager->instance;
    RwPrimitiveType prim = stash->primType;
    RwBool strip = prim == rwPRIMTYPETRISTRIP, fan = prim == rwPRIMTYPETRIFAN;
    RwUInt32 firstIndex = 0, savedIndex = 0;
    RwUInt32 verts, size, batches, capacity, step, limit, i;
    RwUInt32 fields = 0, opaque = 0, bytes = 0, offset = 0, skip = 0;
    RwIm3DVertex *original;

    session.objType = rxOBJTYPE_IM3D;
    session.sourceObject.agnostic = stash;
    _rwIm3DObjAllInOneCode(&session, &manager->object);
    single.header.flags = RWPLUGIN(rxMeshGlobals, &ourGlobals, meshModule.globalsOffset)->primFlags[prim & 255];
    single.header.numMeshes = 1;
    single.header.totalIndicesInMesh = stash->numIndices;
    single.header.serialNum = 0;
    single.header.firstMeshOffset = 0;
    entry = NULL;
    ps2Mesh.mesh = &single.mesh;
    ps2Mesh.cacheEntryRef = &entry;
    session.serialNum = 0;
    if (!stash->indices)
        single.header.flags |= rpMESHHEADERUNINDEXED;
    verts = stash->numIndices;
    if (fan) verts = (verts - 2) * 3;
    else if (prim == rwPRIMTYPEPOLYLINE) verts = (verts - 1) * 2;
    if (strip) {
        size = data->strip.size;
        batches = (verts + size - 5) / (size - 2);
    } else {
        size = data->list.size;
        batches = (verts + size - 1) / size;
    }
    original = stash->objVerts;
    if (fan) {
        if (single.header.flags & rpMESHHEADERUNINDEXED) {
            first = *original;
            saved = first;
        } else
            firstIndex = savedIndex = stash->indices[0];
    }
    for (i = 0; i < CL_MAXCL; i++) {
        if (data->formats[i].attributes & CL_ATTRIB_REQUIRED) {
            ++fields;
            if (data->formats[i].attributes & CL_ATTRIB_OPAQUE) {
                rxField *field = strip ? &data->strip.fields[i] : &data->list.fields[i];
                skip = field->skip * QWORD_BYTES;
                offset = field->offset * QWORD_BYTES;
                ++opaque;
            } else
                bytes += data->formats[i].words * sizeof(RwUInt32);
        }
    }
    fields -= opaque;
    if (!opaque)
        offset = 2 * (fields + 1) * QWORD_BYTES * batches;
    capacity = (sweCircAllocBlockSize - (offset + fields * QWORD_BYTES + IM3D_OVERHEAD)) /
               (size * bytes + skip + 2 * (fields + 1) * QWORD_BYTES + opaque * QWORD_BYTES);
    if (capacity < batches) {
        step = capacity * (size / manager->primInfo.divisor[prim]);
        if (strip) step -= 2 * capacity;
        limit = step + manager->primInfo.overlap[prim];
    } else
        step = limit = single.header.totalIndicesInMesh;
    single.mesh.material = NULL;
    PREPARE_CLUSTERS(node, data, clusters);
    single.mesh.numIndices = limit;
    single.mesh.indices = stash->indices;
    while (single.header.totalIndicesInMesh) {
        entry = NULL;
        _rwRabinsMatInstanceCode(&session, &ps2Mesh, data);
        CALL_INSTANCE_HOOK(manager, &ps2Mesh, &session);
        _rwRabinsBridgeNodeCode(&session, &ps2Mesh, &manager->bridge);
        if (fan) {
            if (single.mesh.indices) single.mesh.indices[0] = savedIndex;
            else *stash->objVerts = saved;
        }
        if (single.header.totalIndicesInMesh < step)
            single.header.totalIndicesInMesh = 0;
        else {
            single.header.totalIndicesInMesh -= step;
            if (single.header.totalIndicesInMesh <= limit)
                single.mesh.numIndices = single.header.totalIndicesInMesh;
            if (single.mesh.indices) {
                single.mesh.indices += step;
                if (fan) {
                    savedIndex = single.mesh.indices[0];
                    single.mesh.indices[0] = firstIndex;
                }
            } else {
                stash->objVerts += step;
                if (fan) {
                    saved = *stash->objVerts;
                    *stash->objVerts = first;
                }
            }
        }
    }
    stash->objVerts = original;
    return TRUE;
}

/* Rebind native storage after loading or relocating an atomic. */
static __inline__ void bindNative(rxInstanceData *data, RxPS2Mesh *mesh)
{
    if (data->numClusters) {
        rxResourceData *res = RESDATA(*mesh->cacheEntryRef);
        RwUInt32 i;
        if (res->relocated) {
            rxClusterStorage *storage = res->storage;
            for (i = 0; i < CL_MAXCL; i++) {
                RwUInt32 flags = data->formats[i].attributes;
                if ((flags & CL_ATTRIB_REQUIRED) && !(flags & CL_ATTRIB_OPAQUE)) {
                    storage->data = res->data + res->fields[i].offset;
                    storage->stride = data->formats[i].words * sizeof(RwUInt32);
                    ++storage;
                }
            }
            res->relocated = FALSE;
        }
        for (i = 0; i < data->numClusters; i++) {
            RxCluster *cluster = data->clusters[i];
            RxClusterSetExternalData(cluster, res->storage[i].data, res->storage[i].stride, res->numVertices);
            cluster->flags |= CLUSTER_EXTERNAL | CLUSTER_MODIFIED;
        }
    }
}

/* Instance and submit each mesh of the sector. */
static RwBool PS2ManagerWorldSectorNodeBody(RxPipelineNode *node, const RxPipelineNodeParam *params)
{
    RxPS2DMASessionRecord session;
    RxPS2Mesh ps2Mesh;
    RxCluster clusters[MAX_MANAGER_CLUSTERS];
    RpWorldSector *sector = params->dataParam;
    rxManagerData *data = node->privateData;
    RpMeshHeader *header;
    rxMeshCache *cache;
    RpMesh *mesh;
    RwUInt32 i;

    session.sourceObject.worldSector = sector;
    session.objType = rxOBJTYPE_WORLDSECTOR;
    if (!sector->numVertices)
        return TRUE;
    _rwRabinsObjAllInOneCode(&session, &data->object);
    header = sector->mesh;
    cache = *rpObjectGetMeshCache(MESHCACHE(sector, rwPip2WorldSectorOffset), header->numMeshes);
    mesh = (RpMesh *)(header + 1);
    for (i = 0; i < header->numMeshes; mesh++, i++) {
        ps2Mesh.mesh = mesh;
        ps2Mesh.cacheEntryRef = &cache->entries[i];
        PREPARE_CLUSTERS(node, &data->instance, clusters);
        _rwRabinsMatInstanceCode(&session, &ps2Mesh, &data->instance);
        CALL_INSTANCE_HOOK(data, &ps2Mesh, &session);
        _rwRabinsBridgeNodeCode(&session, &ps2Mesh, &data->bridge);
    }
    return TRUE;
}

/* Instance and submit each mesh of the atomic. */
static RwBool PS2ManagerAtomicNodeBody(RxPipelineNode *node, const RxPipelineNodeParam *params)
{
    RxPS2DMASessionRecord session;
    RxPS2Mesh ps2Mesh;
    RxCluster clusters[MAX_MANAGER_CLUSTERS];
    RpAtomic *atomic = params->dataParam;
    rxManagerData *data = node->privateData;
    RpMeshHeader *header;
    rxMeshCache *cache;
    RpMesh *mesh;
    RwUInt32 i;
    RpGeometry *geometry;
    RpInterpolator *interpolator;

    session.sourceObject.atomic = atomic;
    session.objType = rxOBJTYPE_ATOMIC;
    _rwRabinsObjAllInOneCode(&session, &data->object);
    geometry = atomic->geometry;
    header = geometry->mesh;
    if (RpGeometryGetNumMorphTargets(geometry) != 1)
        cache = *rpObjectGetMeshCache(MESHCACHE(atomic, rwPip2AtomicOffset), header->numMeshes);
    else
        cache = *rpObjectGetMeshCache(MESHCACHE(geometry, rwPip2GeometryOffset), header->numMeshes);
    mesh = (RpMesh *)(header + 1);
    for (i = 0; i < header->numMeshes; mesh++, i++) {
        ps2Mesh.mesh = mesh;
        ps2Mesh.cacheEntryRef = &cache->entries[i];
        PREPARE_CLUSTERS(node, &data->instance, clusters);
        if (!(geometry->instanceFlags & rpGEOMETRYPERSISTENT))
            _rwRabinsMatInstanceCode(&session, &ps2Mesh, &data->instance);
        else
            bindNative(&data->instance, &ps2Mesh);
        CALL_INSTANCE_HOOK(data, &ps2Mesh, &session);
        _rwRabinsBridgeNodeCode(&session, &ps2Mesh, &data->bridge);
    }
    geometry = atomic->geometry;
    interpolator = RpAtomicGetInterpolator(atomic);
    geometry->lockedSinceLastInst = 0;
    interpolator->flags &= ~rpINTERPOLATORDIRTYINSTANCE;
    return TRUE;
}

/* Pick the manager node for the requested input object. */
RxNodeDefinition *RxNodeDefinitionGetPS2Manager(RwInt32 type)
{
    RxNodeDefinition *def = NULL;
    static RxNodeDefinition nodePS2ManagerIm3DCSL = {
        "PS2ManagerIm3D.csl", {PS2ManagerIm3DNodeBody, NULL, NULL, PS2ManagerPipelineNodeInit},
        {0}, sizeof(rxManagerData), rxNODEDEFCONST, 0
    };
    static RxNodeDefinition nodePS2ManagerWorldSectorCSL = {
        "PS2ManagerWorldSector.csl", {PS2ManagerWorldSectorNodeBody, NULL, NULL, PS2ManagerPipelineNodeInit},
        {0}, sizeof(rxManagerData), rxNODEDEFCONST, 0
    };
    static RxNodeDefinition nodePS2ManagerAtomicCSL = {
        "PS2ManagerAtomic.csl", {PS2ManagerAtomicNodeBody, NULL, NULL, PS2ManagerPipelineNodeInit},
        {0}, sizeof(rxManagerData), rxNODEDEFCONST, 0
    };
    switch (type) {
    case rxOBJTYPE_IM3D:
        def = &nodePS2ManagerIm3DCSL;
        break;
    case rxOBJTYPE_WORLDSECTOR:
        def = &nodePS2ManagerWorldSectorCSL;
        break;
    case rxOBJTYPE_ATOMIC:
        def = &nodePS2ManagerAtomicCSL;
        break;
    default:
        break;
    }
    return def;
}

/* Set the object stage lighting callback. */
void RxPipelineNodePS2ManagerSetLighting(RxPipelineNode *node, rxWorldLightingCallback callback)
{
    RxPipelineNodePS2ObjAllInOneSetLighting(node, callback);
}

/* Configure the strip and list buffers of the instance stage. */
RxPipelineNode *RxPipelineNodePS2ManagerSetVUBufferSizes(RxPipelineNode *node, RwUInt32 stride,
                                                        RwUInt32 strip, RwUInt32 list)
{
    return RxPipelineNodePS2MatInstanceSetVUBufferSizes(node, stride, strip, list);
}

/* Configure the instance stage for point lists. */
RxPipelineNode *RxPipelineNodePS2ManagerSetPointListVUBufferSize(RxPipelineNode *node,
                                                        RwUInt32 stride, RwUInt32 points)
{
    return RxPipelineNodePS2MatInstanceSetPointListVUBufferSize(node, stride, points);
}

/* Require a slot for clusters exposed to the application. */
RxPipelineNode *RxPipelineNodePS2ManagerGenerateCluster(RxPipelineNode *node,
                                      RxClusterDefinition *cluster, RxPS2ClusterType type)
{
    RxPipelineNode *result = RxPipelineNodePS2MatInstanceGenerateCluster(node, cluster, type);
    if (cluster->defaultAttributes & CL_ATTRIB_READWRITE) {
        RxIoSpec *io = &node->nodeDef->io;
        io->clustersOfInterest[io->numClustersOfInterest - 1].forcePresent = rxCLFORCEPRESENT;
    }
    return result;
}

/* Expose the bridge data to the VU1CodeArray setter, then restore the manager layout. */
RxPipelineNode *RxPipelineNodePS2ManagerSetVU1CodeArray(RxPipelineNode *node, void **code)
{
    rxManagerData *data = node->privateData;
    rxBridgeFirst temp;
    RxPipelineNode *result;
    if (!data)
        return NULL;
    node->privateData = &temp;
    COPY_STAGES(&temp, data);
    result = RxNodePS2MatBridgeSetVU1CodeArray(node, code);
    COPY_STAGES(data, &temp);
    node->privateData = data;
    return result;
}

/* Expose the bridge data to the VIFOffset setter, then restore the manager layout. */
RxPipelineNode *RxPipelineNodePS2ManagerSetVIFOffset(RxPipelineNode *node, RwUInt32 offset)
{
    rxManagerData *data = node->privateData;
    rxBridgeFirst temp;
    RxPipelineNode *result;
    if (!data)
        return NULL;
    node->privateData = &temp;
    COPY_STAGES(&temp, data);
    result = RxNodePS2MatBridgeSetVIFOffset(node, offset);
    COPY_STAGES(data, &temp);
    node->privateData = data;
    return result;
}

/* Set the optional application callback run between instancing and submission. */
RxPipelineNode *RxPipelineNodePS2ManagerSetInstanceCallBack(RxPipelineNode *node,
                                                  RxNodePS2ManagerInstanceCallBack callback)
{
    rxManagerData *data;
    if (!node)
        return NULL;
    if (!callback)
        return NULL;
    data = node->privateData;
    if (!data)
        return NULL;
    data->callback = callback;
    return node;
}
