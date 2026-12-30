#define BAPIPEW_C
#include "rwprivate.h"

static int SortVertsByMaterialCB(const void *left, const void *right);

/* Test whether the combined vertex ranges of the materials fit in the geometry. */
const RpGeometry *RpGeometryIsCorrectlySorted(const RpGeometry *geometry, RwBool *sorted)
{
    RwInt32 i, j, total;
    rxVertexRange *ranges = RWMALLOC(geometry->matList.numMaterials * sizeof(rxVertexRange));

    if (!ranges)
        return NULL;
    for (i = 0; i < geometry->matList.numMaterials; i++) {
        ranges[i].first = MAX_VERTEX;
        ranges[i].last = 0;
    }
    for (i = 0; i < geometry->numTriangles; i++) {
        const RpTriangle *tri = &geometry->triangles[i];
        rxVertexRange *range = &ranges[tri->matIndex];
        const RwUInt16 *index = tri->vertIndex;
        for (j = 2; j >= 0; j--, index++) {
            RwUInt16 vertex = *index;
            if (vertex > range->last)
                range->last = vertex;
            if (vertex < range->first)
                range->first = vertex;
        }
    }
    total = 0;
    for (i = 0; i < geometry->matList.numMaterials; i++)
        total += 1 + ranges[i].last - ranges[i].first;
    RWFREE(ranges);
    if (total <= geometry->numVertices) {
        *sorted = TRUE;
    } else {
        *sorted = FALSE;
    }
    return geometry;
}

/* Rebuild the geometry so each material has its own contiguous set of vertices. */
RpGeometry *RpGeometrySortByMaterial(RpGeometry *geometry, RpGeometrySortByMaterialCallBack callback)
{
    RwInt32 i, j, count;
    RwUInt32 flags = geometry->object.flags;
    RwV3d **oldNorm, **newNorm, **oldPos, **newPos;
    RwRGBA *oldColor = NULL, *newColor = NULL;
    RwTexCoords *oldUV = NULL, *newUV = NULL;
    RwBool normals, colors, textured;
    rxSortVertex *corners;
    RwUInt16 *remap;
    RpGeometry *result;
    RwPluginRegEntry *plugin;

    oldNorm = RWMALLOC(geometry->numMorphTargets * sizeof(*oldNorm));
    newNorm = RWMALLOC(geometry->numMorphTargets * sizeof(*newNorm));
    oldPos = RWMALLOC(geometry->numMorphTargets * sizeof(*oldPos));
    newPos = RWMALLOC(geometry->numMorphTargets * sizeof(*newPos));
    corners = RWMALLOC(geometry->numTriangles * 3 * sizeof(*corners));
    if (((flags & rpGEOMETRYNORMALS) && (!oldNorm || !newNorm)) ||
        !oldPos || !newPos || !corners) {
        if (corners) RWFREE(corners);
        if (newPos) RWFREE(newPos);
        if (oldPos) RWFREE(oldPos);
        if (newNorm) RWFREE(newNorm);
        if (oldNorm) RWFREE(oldNorm);
        return NULL;
    }

    for (i = 0; i < geometry->numTriangles; i++) {
        RpTriangle *tri = &geometry->triangles[i];
        for (j = 0; j < 3; j++) {
            rxSortVertex *v = &corners[3 * i + j];
            v->material = tri->matIndex;
            v->corner = i | ((RwUInt32)j << CORNER_SHIFT);
            v->vertex = tri->vertIndex[j];
        }
    }
    qsort(corners, geometry->numTriangles * 3, sizeof(*corners), SortVertsByMaterialCB);
    count = -1;
    for (i = 0; i < geometry->numTriangles * 3; i++) {
        if (!i || SortVertsByMaterialCB(&corners[i-1], &corners[i]))
            ++count;
    }
    ++count;
    remap = RWMALLOC(count * sizeof(*remap));
    result = RpGeometryLock(RpGeometryCreate(count, geometry->numTriangles, flags),
                            rpGEOMETRYLOCKALL);
    if (!remap || !result) {
        RWFREE(corners);
        /* Both failure paths in the executable free the position arrays twice. */
        RWFREE(newPos);
        RWFREE(oldPos);
        RWFREE(newPos);
        RWFREE(oldPos);
        if (remap) RWFREE(remap);
        if (result) RpGeometryDestroy(result);
        return NULL;
    }
    j = -1;
    for (i = 0; i < geometry->numTriangles * 3; i++) {
        RwUInt32 vertex = corners[i].corner & CORNER_MASK;
        RwUInt32 tri = corners[i].corner & ~vertex;
        vertex >>= CORNER_SHIFT;
        if (!i || SortVertsByMaterialCB(&corners[i-1], &corners[i]))
            ++j;
        result->triangles[tri].vertIndex[vertex] = j;
        result->triangles[tri].matIndex = geometry->triangles[tri].matIndex;
        remap[j] = corners[i].vertex;
    }
    RWFREE(corners);
    for (i = 0; i < geometry->numMorphTargets - 1; i++)
        RpGeometryAddMorphTarget(result);
    if (result->numMorphTargets != geometry->numMorphTargets) {
        RpGeometryDestroy(result);
        RWFREE(newPos);
        RWFREE(oldPos);
        RWFREE(newPos);
        RWFREE(oldPos);
        RWFREE(remap);
        return NULL;
    }
    for (i = 0; i < geometry->numMorphTargets; i++) {
        oldPos[i] = RpMorphTargetGetVertices(RpGeometryGetMorphTarget(geometry, i));
        newPos[i] = RpMorphTargetGetVertices(RpGeometryGetMorphTarget(result, i));
    }
    if (flags & rpGEOMETRYNORMALS) {
        for (i = 0; i < geometry->numMorphTargets; i++) {
            oldNorm[i] = RpMorphTargetGetVertexNormals(RpGeometryGetMorphTarget(geometry, i));
            newNorm[i] = RpMorphTargetGetVertexNormals(RpGeometryGetMorphTarget(result, i));
        }
        normals = TRUE;
    } else
        normals = FALSE;
    if (flags & rpGEOMETRYPRELIT) {
        oldColor = RpGeometryGetPreLightColors(geometry);
        newColor = RpGeometryGetPreLightColors(result);
        colors = TRUE;
    } else
        colors = FALSE;
    if (flags & rpGEOMETRYTEXTURED) {
        oldUV = RpGeometryGetVertexTexCoords(geometry);
        newUV = RpGeometryGetVertexTexCoords(result);
        textured = TRUE;
    } else
        textured = FALSE;

    for (i = 0; i < count; i++) {
        RwUInt16 src = remap[i];
        if (colors == TRUE) newColor[i] = oldColor[src];
        if (textured == TRUE) newUV[i] = oldUV[src];
        for (j = 0; j < geometry->numMorphTargets; j++) {
            newPos[j][i] = oldPos[j][src];
            if (normals == TRUE) newNorm[j][i] = oldNorm[j][src];
        }
    }
    for (i = 0; i < result->numMorphTargets; i++) {
        RwSphere bounds;
        RpMorphTarget *target = RpGeometryGetMorphTarget(result, i);
        RpMorphTargetCalcBoundingSphere(target, &bounds);
        RpMorphTargetSetBoundingSphere(target, &bounds);
    }
    RWFREE(newPos);
    RWFREE(oldPos);
    RWFREE(newNorm);
    RWFREE(oldNorm);
    if (!_rpMaterialListCopy(&result->matList, &geometry->matList)) {
        RWFREE(remap);
        RpGeometryDestroy(result);
        return NULL;
    }
    for (i = 0; i < result->numTriangles; i++)
        RpMaterialAddRef(_rpMaterialListGetMaterial(&result->matList, result->triangles[i].matIndex));
    for (plugin = _rpGeometryGetTKListFirstRegEntry(); plugin; plugin = plugin->nextRegEntry) {
        if (plugin->size > 0)
            memcpy(RWPLUGIN(void, result, plugin->offset),
                   RWPLUGIN(void, geometry, plugin->offset), plugin->size);
    }
    if (callback)
        callback(geometry, result, remap, (RwUInt16)count);
    RWFREE(remap);
    if (!RpGeometryUnlock(result)) {
        RpGeometryDestroy(result);
        return NULL;
    }
    return result;
}

/* Close the device pipelines and release the generic fallbacks. */
void rpWorldPipelineClose(void)
{
    _fastIm3DPipesClose();
    _rpDestroyPlatformWorldSectorPipelines();
    _rpDestroyPlatformAtomicPipelines();
    _rpDestroyPlatformMaterialPipelines();
    PIPES->currentWorldSectorPipeline = NULL;
    RELEASEPIPE(PIPES->genericWorldSectorPipeline);
    PIPES->currentAtomicPipeline = NULL;
    RELEASEPIPE(PIPES->genericAtomicPipeline);
    PIPES->currentMaterialPipeline = NULL;
    RELEASEPIPE(PIPES->genericMaterialPipeline);
}

/* Install a generic pipeline and make it the initial default for its class. */
#define CREATE_GENERIC(result, kind, nodes...) { \
    RxPipeline *pipe; \
    (result) = TRUE; \
    pipe = RxPipelineCreate(); \
    if (pipe) { \
        RxLockedPipe *locked = RxPipelineLock(pipe); \
        if (locked && (pipe = RxLockedPipeUnlock(RxLockedPipeAddFragment(locked, NULL, nodes, NULL)))) { \
            PIPES->current##kind##Pipeline = PIPES->generic##kind##Pipeline = pipe; \
        } else { \
            _rxPipelineDestroy(pipe); \
            (result) = FALSE; \
        } \
    } else \
        (result) = FALSE; \
}

/* Build the generic pipelines before opening their platform counterparts. */
RwBool rpWorldPipelineOpen(void)
{
    RwBool success;
    CREATE_GENERIC(success, Material,
                   RxNodeDefinitionGetTransform(),
                   RxNodeDefinitionGetCullTriangle(),
                   RxNodeDefinitionGetPreLight(),
                   RxNodeDefinitionGetLight(),
                   RxNodeDefinitionGetPostLight(),
                   RxNodeDefinitionGetClipTriangle(),
                   RxNodeDefinitionGetSubmitTriangle());
    if (success)
        CREATE_GENERIC(success, Atomic,
                       RxNodeDefinitionGetAtomicInstance(),
                       RxNodeDefinitionGetAtomicEnumerateLights(),
                       RxNodeDefinitionGetMaterialScatter());
    if (success)
        CREATE_GENERIC(success, WorldSector,
                       RxNodeDefinitionGetWorldSectorInstance(),
                       RxNodeDefinitionGetWorldSectorEnumerateLights(),
                       RxNodeDefinitionGetMaterialScatter());
    if (success && _rpCreatePlatformMaterialPipelines() &&
        _rpCreatePlatformAtomicPipelines() && _rpCreatePlatformWorldSectorPipelines() &&
        _fastIm3DPipesOpen())
        return TRUE;
    rpWorldPipelineClose();
    return FALSE;
}

/* No additional registration is needed at attach time. */
RwBool _rpWorldPipeAttach(void)
{
    return TRUE;
}

/* Return the generic world sector pipeline. */
RxPipeline *RpWorldGetGenericSectorInstancePipeline(void)
{
    return PIPES->genericWorldSectorPipeline;
}

/* Select the world sector pipeline, falling back to the device and generic defaults. */
RxPipeline *RpWorldSetDefaultSectorInstancePipeline(RxPipeline *pipe)
{
    if (!pipe) {
        pipe = PIPES->platformWorldSectorPipeline;
        if (!pipe)
            pipe = PIPES->genericWorldSectorPipeline;
    }
    PIPES->currentWorldSectorPipeline = pipe;
    return pipe;
}

/* Return the default world sector pipeline. */
RxPipeline *RpWorldGetDefaultSectorInstancePipeline(void)
{
    return PIPES->currentWorldSectorPipeline;
}

/* Set the explicit pipeline for a world. */
RpWorld *RpWorldSetSectorInstancePipeline(RpWorld *world, RxPipeline *pipe)
{
    if (world) {
        world->pipeline = pipe;
    } else {
        WORLDERROR((E_RW_NULLP));
        return NULL;
    }
    return world;
}

/* Read the explicit pipeline for a world. */
const RpWorld *RpWorldGetSectorInstancePipeline(const RpWorld *world, RxPipeline **pipe)
{
    if (world) {
        *pipe = world->pipeline;
    } else {
        WORLDERROR((E_RW_NULLP));
        return NULL;
    }
    return world;
}

/* Set the explicit pipeline for a sector. */
RpWorldSector *RpWorldSectorSetInstancePipeline(RpWorldSector *sector, RxPipeline *pipe)
{
    if (sector) {
        sector->pipeline = pipe;
    } else {
        WORLDERROR((E_RW_NULLP));
        return NULL;
    }
    return sector;
}

/* Read the explicit pipeline for a sector. */
const RpWorldSector *RpWorldSectorGetInstancePipeline(const RpWorldSector *sector, RxPipeline **pipe)
{
    if (sector) {
        *pipe = sector->pipeline;
    } else {
        WORLDERROR((E_RW_NULLP));
        return NULL;
    }
    return sector;
}

/* Return the generic atomic pipeline. */
RxPipeline *RpAtomicGetGenericInstancePipeline(void)
{
    return PIPES->genericAtomicPipeline;
}

/* Return the default atomic pipeline. */
RxPipeline *RpAtomicGetDefaultInstancePipeline(void)
{
    return PIPES->currentAtomicPipeline;
}

/* Select the atomic pipeline, falling back to the device and generic defaults. */
RxPipeline *RpAtomicSetDefaultInstancePipeline(RxPipeline *pipe)
{
    if (!pipe) {
        pipe = PIPES->platformAtomicPipeline;
        if (!pipe)
            pipe = PIPES->genericAtomicPipeline;
    }
    PIPES->currentAtomicPipeline = pipe;
    return pipe;
}

/* Set the explicit pipeline for an atomic. */
RpAtomic *RpAtomicSetInstancePipeline(RpAtomic *atomic, RxPipeline *pipe)
{
    if (atomic) {
        atomic->pipeline = pipe;
    } else {
        WORLDERROR((E_RW_NULLP));
        return NULL;
    }
    return atomic;
}

/* Read the explicit pipeline for an atomic. */
const RpAtomic *RpAtomicGetInstancePipeline(const RpAtomic *atomic, RxPipeline **pipe)
{
    if (atomic) {
        *pipe = atomic->pipeline;
    } else {
        WORLDERROR((E_RW_NULLP));
        return NULL;
    }
    return atomic;
}

/* The generic material query reads the atomic slot in this build. */
RxPipeline *RpMaterialGetGenericRenderPipeline(void)
{
    return PIPES->genericAtomicPipeline;
}

/* Select the material pipeline, falling back to the device and generic defaults. */
RxPipeline *RpMaterialSetDefaultRenderPipeline(RxPipeline *pipe)
{
    if (!pipe) {
        pipe = PIPES->platformMaterialPipeline;
        if (!pipe)
            pipe = PIPES->genericMaterialPipeline;
    }
    PIPES->currentMaterialPipeline = pipe;
    return pipe;
}

/* Return the default material pipeline. */
RxPipeline *RpMaterialGetDefaultRenderPipeline(void)
{
    return PIPES->currentMaterialPipeline;
}

/* Set the explicit pipeline for a material. */
RpMaterial *RpMaterialSetRenderPipeline(RpMaterial *material, RxPipeline *pipe)
{
    if (material)
        material->pipeline = pipe;
    else
        WORLDERROR((E_RW_NULLP));
    return material;
}

/* Read the explicit pipeline for a material. */
const RpMaterial *RpMaterialGetRenderPipeline(const RpMaterial *material, RxPipeline **pipe)
{
    if (material) {
        *pipe = material->pipeline;
    } else {
        WORLDERROR((E_RW_NULLP));
        return NULL;
    }
    return material;
}

/* Order triangle corners by material, breaking ties by vertex number. */
static int SortVertsByMaterialCB(const void *left, const void *right)
{
    const rxSortVertex *a = left, *b = right;
    if (a->material > b->material)
        return 1;
    if (a->material < b->material)
        return -1;
    if (a->vertex > b->vertex)
        return 1;
    if (a->vertex < b->vertex)
        return -1;
    return 0;
}
