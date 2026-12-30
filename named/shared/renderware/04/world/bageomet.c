#include "rwprivate.h"

static RwPluginRegistry geometryTKList = { sizeof(RpGeometry), sizeof(RpGeometry) };
static RwModuleInfo geometryModule;
#define rpTRIANGLEINDEXMASK 0xffffUL
#define PACKINDICES(high, low) \
    ((((high) & rpTRIANGLEINDEXMASK) << 16) | ((low) & rpTRIANGLEINDEXMASK))
#define GEOMETRYGLOBALS MODULEGLOBALS(rpGeometryGlobals, geometryModule)

static void rpGeometryTidyDestroyGeometry(void *object, void *data);

/* Dismantle the geometry, releasing triangle references before the list itself. */
static RwBool GeometryAnnihilate(RpGeometry *geometry)
{
    RwInt32 i;

    geometry->refCount++;
    RpGeometryLock(geometry, rpGEOMETRYLOCKALL);
    rwPluginRegistryDeInitObject(&geometryTKList, geometry);
    if (geometry->preLitLum) {
        RwFree(geometry->preLitLum);
        geometry->preLitLum = NULL;
    }
    if (geometry->vertexTexCoords) {
        RwFree(geometry->vertexTexCoords);
        geometry->vertexTexCoords = NULL;
    }
    while (geometry->numMorphTargets)
        RpGeometryRemoveMorphTarget(geometry, geometry->numMorphTargets - 1);
    if (geometry->morphTarget) {
        RwFree(geometry->morphTarget);
        geometry->morphTarget = NULL;
    }
    for (i = 0; i < geometry->numTriangles; i++) {
        if (geometry->triangles[i].matIndex != rpNOMATERIAL) {
            RpMaterial *material = _rpMaterialListGetMaterial(&geometry->matList,
                                                            geometry->triangles[i].matIndex);
            if (material->refCount > 0)
                RpMaterialDestroy(material);
            geometry->triangles[i].matIndex = rpNOMATERIAL;
        }
    }
    if (geometry->triangles) {
        RwFree(geometry->triangles);
        geometry->triangles = NULL;
    }
    _rpMaterialListDeinitialize(&geometry->matList);
    geometry->refCount--;
    RwFreeListFree(GEOMETRYGLOBALS->geomFreeList, geometry);
    return TRUE;
}

/* Center a sphere on the vertex box and expand it just beyond the farthest vertex. */
RpMorphTarget *RpMorphTargetCalcBoundingSphere(RpMorphTarget *target, RwSphere *sphere)
{
    RwSphere bounds;
    RwBBox box;
    RwReal radius = 0.0f;
    RwInt32 count = target->parentGeom->numVertices;
    RwV3d *vertex;

    RwBBoxCalculate(&box, target->verts, count);
    RwV3dAdd(&bounds.center, &box.inf, &box.sup);
    RwV3dScale(&bounds.center, &bounds.center, 0.5f);
    vertex = target->verts;
    while (count--) {
        RwV3d delta;
        RwReal distance;
        RwV3dSub(&delta, vertex, &bounds.center);
        distance = DOT(&delta, &delta);
        if (distance > radius)
            radius = distance;
        vertex++;
    }
    if (radius > 0.0f) {
        RwSqrt(&radius, radius);
    }
    bounds.radius = radius * rpBOUNDEXPANSION;
    *sphere = bounds;
    return target;
}

/* Free the resource entry and geometry when the last reference goes away. */
static inline RwBool GeometryRelease(RpGeometry *geometry)
{
    RwBool result = TRUE;
    if (--geometry->refCount <= 0) {
        if (geometry->repEntry)
            RwResourcesFreeResEntry(geometry->repEntry);
        result = GeometryAnnihilate(geometry);
    }
    return result;
}

/* Build a mesh from the triangles if none is attached. */
static inline RpGeometry *GeometryUnlock(RpGeometry *geometry)
{
    if (!geometry->mesh) {
        RpBuildMesh *build = _rpBuildMeshCreate(geometry->numTriangles);
        RpMeshHeader *mesh;
        RwInt32 i;
        if (build) {
            for (i = 0; i < geometry->numTriangles; i++) {
                RpTriangle *triangle = &geometry->triangles[i];
                RpMaterial *material = triangle->matIndex != rpNOMATERIAL ?
                    _rpMaterialListGetMaterial(&geometry->matList, triangle->matIndex) : NULL;
                _rpBuildMeshAddTriangle(build, material, triangle->vertIndex[0],
                                        triangle->vertIndex[1], triangle->vertIndex[2]);
            }
            if (geometry->object.flags & rpGEOMETRYTRISTRIP)
                mesh = _rpMeshOptimise(build, rpMESHHEADERTRISTRIP);
            else
                mesh = _rpMeshOptimise(build, 0);
            if (mesh) {
                geometry->mesh = mesh;
                return geometry;
            }
            _rpBuildMeshDestroy(build);
        }
        return NULL;
    }
    return geometry;
}

/* Extend the target array, allocating positions and normals in one block. */
RwInt32 RpGeometryAddMorphTarget(RpGeometry *geometry)
{
    RwUInt32 bytes = (geometry->numMorphTargets + 1) * sizeof(RpMorphTarget);
    RpMorphTarget *target;
    if (geometry->morphTarget)
        target = RwRealloc(geometry->morphTarget, bytes);
    else
        target = RwMalloc(bytes);
    if (!target) {
        WORLDERROR(E_RW_NOMEM, bytes);
        return -1;
    }
    geometry->morphTarget = target;
    target += geometry->numMorphTargets;
    target->boundingSphere.center.x = 0.0f;
    target->boundingSphere.center.y = 0.0f;
    target->boundingSphere.center.z = 0.0f;
    target->boundingSphere.radius = 0.0f;
    target->parentGeom = geometry;
    target->verts = NULL;
    target->normals = NULL;
    if (geometry->numVertices) {
        if (geometry->object.flags & rpGEOMETRYNORMALS) {
            RwInt32 numVectors = 2 * geometry->numVertices;
            target->verts = RwMalloc(numVectors * sizeof(RwV3d));
            target->normals = target->verts + geometry->numVertices;
        } else {
            target->verts = RwMalloc(geometry->numVertices * sizeof(RwV3d));
        }
        if (!target->verts) {
            WORLDERROR(E_RW_NOMEM, geometry->numVertices * sizeof(RwV3d));
            return -1;
        }
    }
    geometry->numMorphTargets++;
    return geometry->numMorphTargets - 1;
}

/* Allocate geometry with the requested vertex attributes and one morph target. */
RpGeometry *RpGeometryCreate(RwInt32 numVertices, RwInt32 numTriangles, RwUInt32 flags)
{
    RpGeometry *geometry = RwFreeListAlloc(GEOMETRYGLOBALS->geomFreeList);
    RwInt32 i;

    if (!geometry)
        return NULL;
    if (!_rpMaterialListInitialize(&geometry->matList)) {
        RwFreeListFree(GEOMETRYGLOBALS->geomFreeList, geometry);
        return NULL;
    }
    geometry->morphTarget = NULL;
    RwObjectInitialize(&geometry->object, rpGEOMETRY, 0, 0, 0);
    geometry->repEntry = NULL;
    geometry->refCount = 1;
    geometry->lockedSinceLastInst = 0;
    geometry->numMorphTargets = 0;
    geometry->mesh = NULL;
    geometry->vertexTexCoords = NULL;
    geometry->preLitLum = NULL;
    geometry->instanceFlags = 0;
    geometry->object.flags = flags;
    geometry->numVertices = numVertices;
    if ((flags & rpGEOMETRYPRELIT) && numVertices) {
        RwUInt32 bytes = numVertices * sizeof(RwRGBA);
        geometry->preLitLum = RwMalloc(bytes);
        if (!geometry->preLitLum) {
            _rpMaterialListDeinitialize(&geometry->matList);
            RwFreeListFree(GEOMETRYGLOBALS->geomFreeList, geometry);
            WORLDERROR(E_RW_NOMEM, bytes);
            return NULL;
        }
    }
    if ((flags & rpGEOMETRYTEXTURED) && numVertices) {
        RwUInt32 bytes = numVertices * sizeof(RwTexCoords);
        geometry->vertexTexCoords = RwMalloc(bytes);
        if (!geometry->vertexTexCoords) {
            if (geometry->preLitLum)
                RwFree(geometry->preLitLum);
            _rpMaterialListDeinitialize(&geometry->matList);
            RwFreeListFree(GEOMETRYGLOBALS->geomFreeList, geometry);
            WORLDERROR(E_RW_NOMEM, bytes);
            return NULL;
        }
    }
    geometry->triangles = NULL;
    geometry->numTriangles = numTriangles;
    if (numTriangles) {
        RwUInt32 bytes = numTriangles * sizeof(RpTriangle);
        geometry->triangles = RwMalloc(bytes);
        if (!geometry->triangles) {
            if (geometry->preLitLum)
                RwFree(geometry->preLitLum);
            if (geometry->vertexTexCoords)
                RwFree(geometry->vertexTexCoords);
            _rpMaterialListDeinitialize(&geometry->matList);
            RwFreeListFree(GEOMETRYGLOBALS->geomFreeList, geometry);
            WORLDERROR(E_RW_NOMEM, bytes);
            return NULL;
        }
        for (i = 0; i < numTriangles; i++)
            geometry->triangles[i].matIndex = rpNOMATERIAL;
    }
    if (RpGeometryAddMorphTarget(geometry) < 0) {
        if (geometry->preLitLum)
            RwFree(geometry->preLitLum);
        if (geometry->vertexTexCoords)
            RwFree(geometry->vertexTexCoords);
        if (geometry->triangles)
            RwFree(geometry->triangles);
        _rpMaterialListDeinitialize(&geometry->matList);
        RwFreeListFree(GEOMETRYGLOBALS->geomFreeList, geometry);
        return NULL;
    }
    geometry->ignoredSurfaceProps.ambient = 1.0f;
    geometry->ignoredSurfaceProps.diffuse = 1.0f;
    geometry->ignoredSurfaceProps.specular = 1.0f;
    rwPluginRegistryInitObject(&geometryTKList, geometry);
    return geometry;
}

/* Record edits and discard the mesh if the polygons can change. */
static inline RpGeometry *GeometryLock(RpGeometry *geometry, RwInt32 lockMode)
{
    geometry->lockedSinceLastInst |= lockMode;
    if ((lockMode & rpGEOMETRYLOCKPOLYGONS) && geometry->mesh) {
        _rpMeshDestroy(geometry->mesh);
        geometry->mesh = NULL;
    }
    return geometry;
}

/* Render a single-target geometry for instancing and optionally discard its source arrays. */
RwBool _rpGeometryInstance(RpGeometry *geometry, RpAtomic *atomic, RwBool persistent)
{
    if (geometry->numMorphTargets != 1)
        return FALSE;
    geometry->instanceFlags = rpGEOMETRYINSTANCE;
    atomic->renderCallBack(atomic);
    if (persistent) {
        RpMeshHeader *header = RwMalloc(sizeof(RpMeshHeader) + geometry->mesh->numMeshes * sizeof(RpMesh));
        RpMesh *src = (RpMesh *)(geometry->mesh + 1);
        RpMesh *dest = (RpMesh *)(header + 1);
        RwInt32 i, count;

        header->numMeshes = geometry->mesh->numMeshes;
        header->flags = geometry->mesh->flags;
        header->totalIndicesInMesh = 0;
        header->firstMeshOffset = 0;
        header->serialNum = 1;
        count = geometry->mesh->numMeshes;
        for (i = 0; i < count; i++) {
            dest[i].indices = NULL;
            dest[i].numIndices = 0;
            dest[i].material = src[i].material;
        }
        geometry->refCount++;
        GeometryLock(geometry, rpGEOMETRYLOCKALL);
        if (geometry->morphTarget->verts) {
            RwFree(geometry->morphTarget->verts);
            geometry->morphTarget->verts = geometry->morphTarget->normals = NULL;
        }
        geometry->numVertices = 0;
        for (i = 0; i < geometry->numTriangles; i++) {
            RwInt32 index = geometry->triangles[i].matIndex;
            if (index != rpNOMATERIAL)
                RpMaterialDestroy(_rpMaterialListGetMaterial(&geometry->matList, index));
        }
        if (geometry->triangles) {
            RwFree(geometry->triangles);
            geometry->triangles = NULL;
            geometry->numTriangles = 0;
        }
        if (geometry->vertexTexCoords) {
            RwFree(geometry->vertexTexCoords);
            geometry->vertexTexCoords = NULL;
        }
        if (geometry->preLitLum) {
            RwFree(geometry->preLitLum);
            geometry->preLitLum = NULL;
        }
        GeometryUnlock(geometry);
        geometry->refCount--;
        geometry->mesh = header;
        geometry->instanceFlags = rpGEOMETRYPERSISTENT;
    }
    return TRUE;
}

/* Count fixed geometry fields, per-vertex data, triangles and morph targets. */
static inline RwUInt32 GeometryStructSize(const RpGeometry *geometry)
{
    RwUInt32 size = sizeof(RpGeometryChunkInfo);
    RwInt32 i;
    if (geometry->numVertices) {
        if (geometry->object.flags & rpGEOMETRYPRELIT)
            size += geometry->numVertices * sizeof(RwRGBA);
        if (geometry->object.flags & rpGEOMETRYTEXTURED)
            size += geometry->numVertices * sizeof(RwTexCoords);
        size += geometry->numTriangles * sizeof(RpTriangle);
    }
    for (i = 0; i < geometry->numMorphTargets; i++) {
        size += sizeof(rpMorphChunk);
        if (geometry->morphTarget[i].verts)
            size += geometry->numVertices * sizeof(RwV3d);
        if (geometry->morphTarget[i].normals)
            size += geometry->numVertices * sizeof(RwV3d);
    }
    return size;
}

/* Include material-list and extension chunks in the geometry stream size. */
RwUInt32 RpGeometryStreamGetSize(const RpGeometry *geometry)
{
    RwUInt32 size = rwCHUNKHEADERSIZE + GeometryStructSize(geometry);
    size += rwCHUNKHEADERSIZE + _rpMaterialListStreamGetSize(&geometry->matList);
    size += rwCHUNKHEADERSIZE + rwPluginRegistryGetSize(&geometryTKList, geometry);
    return size;
}

/* Identify the stream type for a geometry ordering error. */
static inline const RwChar *StreamTypeName(RwStreamType type)
{
    return type == rwNASTREAM ? "rwNASTREAM" :
           type == rwSTREAMFILE ? "rwSTREAMFILE" :
           type == rwSTREAMFILENAME ? "rwSTREAMFILENAME" :
           type == rwSTREAMMEMORY ? "rwSTREAMMEMORY" : "Unknown";
}

/* Write geometry attributes, packed triangle pairs, morph data and materials. */
const RpGeometry *RpGeometryStreamWrite(const RpGeometry *geometry, RwStream *stream)
{
    RpGeometryChunkInfo info;
    RwBool sorted;
    RwInt32 i;

    if (geometry->matList.numMaterials > 1) {
        if (!RpGeometryIsCorrectlySorted(geometry, &sorted))
            return NULL;
        if (!sorted) {
            WORLDERROR(rpERRGEOMETRYORDER, stream, StreamTypeName(stream->type));
            return NULL;
        }
    }
    if (!WRITEHEADER(stream, rwID_GEOMETRY, RpGeometryStreamGetSize(geometry)))
        return NULL;
    if (!WRITEHEADER(stream, rwID_STRUCT, GeometryStructSize(geometry)))
        return NULL;
    info.flags = geometry->object.flags;
    info.numTriangles = geometry->numTriangles;
    info.numVertices = geometry->numVertices;
    info.numMorphTargets = geometry->numMorphTargets;
    info.ignoredSurfaceProps = geometry->ignoredSurfaceProps;
    RwMemRealToFloat32(&info.ignoredSurfaceProps, sizeof(RwSurfaceProperties));
    RwMemLittleEndian32(&info, sizeof(info));
    if (!RwStreamWrite(stream, &info, sizeof(info)))
        return NULL;
    if (geometry->numVertices) {
        RwInt32 count;
        const RpTriangle *triangle;
        if ((geometry->object.flags & rpGEOMETRYPRELIT) &&
            !RwStreamWrite(stream, geometry->preLitLum, geometry->numVertices * sizeof(RwRGBA)))
            return NULL;
        if ((geometry->object.flags & rpGEOMETRYTEXTURED) &&
            !RwStreamWriteReal(stream, (const RwReal *)geometry->vertexTexCoords,
                               geometry->numVertices * sizeof(RwTexCoords)))
            return NULL;
        if (geometry->numTriangles) {
            triangle = geometry->triangles;
            count = geometry->numTriangles;
            while (count--) {
                RwUInt32 packed[2];
                packed[0] = PACKINDICES(triangle->vertIndex[0], triangle->vertIndex[1]);
                packed[1] = PACKINDICES(triangle->vertIndex[2], triangle->matIndex);
                triangle++;
                RwMemLittleEndian32(packed, sizeof(packed));
                if (!RwStreamWrite(stream, packed, sizeof(packed)))
                    return NULL;
            }
        }
    }
    for (i = 0; i < geometry->numMorphTargets; i++) {
        rpMorphChunk morph;
        morph.sphere = geometry->morphTarget[i].boundingSphere;
        morph.points = geometry->morphTarget[i].verts != NULL;
        morph.normals = geometry->morphTarget[i].normals != NULL;
        RwMemRealToFloat32(&morph.sphere, sizeof(RwSphere));
        RwMemLittleEndian32(&morph, sizeof(morph));
        if (!RwStreamWrite(stream, &morph, sizeof(morph)))
            return NULL;
        if (morph.points && !RwStreamWriteReal(stream, (const RwReal *)geometry->morphTarget[i].verts,
                                                geometry->numVertices * sizeof(RwV3d)))
            return NULL;
        if (morph.normals && !RwStreamWriteReal(stream, (const RwReal *)geometry->morphTarget[i].normals,
                                                 geometry->numVertices * sizeof(RwV3d)))
            return NULL;
    }
    if (!_rpMaterialListStreamWrite(&geometry->matList, stream))
        return NULL;
    if (!rwPluginRegistryWriteDataChunks(&geometryTKList, stream, geometry))
        return NULL;
    return geometry;
}

/* Read geometry arrays and restore per-triangle material references before unlocking. */
RpGeometry *RpGeometryStreamRead(RwStream *stream)
{
    RpGeometryChunkInfo info;
    RwUInt32 version;
    RwBool sorted;
    RpGeometry *geometry;
    RwInt32 i, triangleIndex;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, NULL, &version))
        return NULL;
    if (!VALIDVERSION(version)) {
        WORLDERROR(E_RW_BADVERSION);
        return NULL;
    }
    if (RwStreamRead(stream, &info, sizeof(info)) != sizeof(info))
        return NULL;
    RwMemNative32(&info, sizeof(info));
    RwMemFloat32ToReal(&info.ignoredSurfaceProps, sizeof(RwSurfaceProperties));
    geometry = RpGeometryCreate(info.numVertices, info.numTriangles, info.flags & rwOBJECTFLAGSMASK);
    if (!geometry)
        return NULL;
    geometry->ignoredSurfaceProps = info.ignoredSurfaceProps;
    while (--info.numMorphTargets > 0) {
        if (RpGeometryAddMorphTarget(geometry) < 0) {
            GeometryRelease(geometry);
            return NULL;
        }
    }
    if (geometry->numVertices) {
        if (info.flags & rpGEOMETRYPRELIT) {
            RwUInt32 bytes = geometry->numVertices * sizeof(RwRGBA);
            if (RwStreamRead(stream, geometry->preLitLum, bytes) != bytes) {
                GeometryRelease(geometry);
                return NULL;
            }
        }
        if ((info.flags & rpGEOMETRYTEXTURED) &&
            !RwStreamReadReal(stream, (RwReal *)geometry->vertexTexCoords,
                              geometry->numVertices * sizeof(RwTexCoords))) {
            GeometryRelease(geometry);
            return NULL;
        }
        if (geometry->numTriangles) {
            RwInt32 count = geometry->numTriangles;
            RpTriangle *triangle = geometry->triangles;
            RwUInt32 bytes = count * sizeof(RpTriangle);
            if (RwStreamRead(stream, triangle, bytes) != bytes) {
                GeometryRelease(geometry);
                return NULL;
            }
            RwMemNative32(triangle, bytes);
            while (count--) {
                RwUInt16 temp = triangle->vertIndex[1];
                triangle->vertIndex[1] = triangle->vertIndex[0];
                triangle->vertIndex[0] = temp;
                temp = triangle->matIndex;
                triangle->matIndex = triangle->vertIndex[2];
                triangle->vertIndex[2] = temp;
                triangle++;
            }
        }
    }
    for (i = 0; i < geometry->numMorphTargets; i++) {
        RpMorphTarget *target = &geometry->morphTarget[i];
        rpMorphChunk morph;
        if (RwStreamRead(stream, &morph, sizeof(morph)) != sizeof(morph)) {
            GeometryRelease(geometry);
            return NULL;
        }
        RwMemFloat32ToReal(&morph.sphere.center, sizeof(RwV3d));
        RwMemFloat32ToReal(&morph.sphere.radius, sizeof(RwReal));
        RwMemNative32(&morph, sizeof(morph));
        target->boundingSphere = morph.sphere;
        if (morph.points && morph.normals && target->normals - target->verts == geometry->numVertices) {
            if (!RwStreamReadReal(stream, (RwReal *)target->verts, geometry->numVertices * 2 * sizeof(RwV3d))) {
                GeometryRelease(geometry);
                return NULL;
            }
        } else {
            if (morph.points && !RwStreamReadReal(stream, (RwReal *)target->verts,
                                                  geometry->numVertices * sizeof(RwV3d))) {
                GeometryRelease(geometry);
                return NULL;
            }
            if (morph.normals && !RwStreamReadReal(stream, (RwReal *)target->normals,
                                                   geometry->numVertices * sizeof(RwV3d))) {
                GeometryRelease(geometry);
                return NULL;
            }
        }
    }
    if (!RwStreamFindChunk(stream, rwID_MATLIST, NULL, &version))
        return NULL;
    if (!VALIDVERSION(version)) {
        GeometryRelease(geometry);
        WORLDERROR(E_RW_BADVERSION);
        return NULL;
    }
    _rpMaterialSetDefaultSurfaceProperties(&info.ignoredSurfaceProps);
    if (!_rpMaterialListStreamRead(stream, &geometry->matList)) {
        GeometryRelease(geometry);
        return NULL;
    }
    _rpMaterialSetDefaultSurfaceProperties(NULL);
    for (triangleIndex = 0; triangleIndex < geometry->numTriangles; triangleIndex++)
        RpMaterialAddRef(_rpMaterialListGetMaterial(&geometry->matList,
                                                   geometry->triangles[triangleIndex].matIndex));
    if (!rwPluginRegistryReadDataChunks(&geometryTKList, stream, geometry)) {
        GeometryRelease(geometry);
        return NULL;
    }
    if (!GeometryUnlock(geometry)) {
        GeometryRelease(geometry);
        return NULL;
    }
    RpGeometryIsCorrectlySorted(geometry, &sorted);
    if (!sorted)
        WORLDERROR(rpERRGEOMETRYORDER, stream, StreamTypeName(stream->type));
    return geometry;
}

/* Release the engine's geometry pool. */
void *_rpGeometryClose(void *instance, RwInt32 offset, RwInt32 size)
{
    RwFreeListForAllUsed(GEOMETRYGLOBALS->geomFreeList, rpGeometryTidyDestroyGeometry, NULL);
    RwFreeListDestroy(GEOMETRYGLOBALS->geomFreeList);
    GEOMETRYGLOBALS->geomFreeList = NULL;
    geometryModule.numInstances--;
    return instance;
}

/* Allocate the per-engine pool for geometry objects. */
void *_rpGeometryOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    geometryModule.globalsOffset = offset;
    GEOMETRYGLOBALS->geomFreeList = RwFreeListCreate(geometryTKList.sizeOfStruct, rwOBJECTSBLOCK, 0);
    if (GEOMETRYGLOBALS->geomFreeList) {
        geometryModule.numInstances++;
        return instance;
    }
    return NULL;
}

/* Return the head of the geometry plugin registry. */
RwPluginRegEntry *_rpGeometryGetTKListFirstRegEntry(void)
{
    return geometryTKList.firstRegEntry;
}

/* Create empty geometry with a specified bounding radius. */
RpGeometry *RpGeometryCreateSpace(RwReal radius)
{
    RpGeometry *geometry = RpGeometryCreate(0, 0, 0);
    if (geometry) {
        RpMorphTarget *target = geometry->morphTarget;
        target->boundingSphere.center.x = 0.0f;
        target->boundingSphere.center.y = 0.0f;
        target->boundingSphere.center.z = 0.0f;
        target->boundingSphere.radius = radius;
    }
    if (!RpGeometryUnlock(geometry)) {
        RpGeometryDestroy(geometry);
        return NULL;
    }
    return geometry;
}

/* Free the resource entry and geometry when the last reference goes away. */
RwBool RpGeometryDestroy(RpGeometry *geometry)
{
    return GeometryRelease(geometry);
}

/* Retain the geometry. */
RpGeometry *_rpGeometryAddRef(RpGeometry *geometry)
{
    geometry->refCount++;
    return geometry;
}

/* Return the triangle count. */
RwInt32 RpGeometryGetNumTriangles(const RpGeometry *geometry)
{
    return geometry->numTriangles;
}

/* Return the vertex count. */
RwInt32 RpGeometryGetNumVertices(const RpGeometry *geometry)
{
    return geometry->numVertices;
}

/* Return the material count. */
RwInt32 RpGeometryGetNumMaterials(const RpGeometry *geometry)
{
    return geometry->matList.numMaterials;
}

/* Free the target's vertex block and close the gap in the array. */
RpGeometry *RpGeometryRemoveMorphTarget(RpGeometry *geometry, RwInt32 index)
{
    RpMorphTarget *target = &geometry->morphTarget[index];
    RwInt32 count = geometry->numMorphTargets;
    if (target) {
        if (target->verts) {
            RwFree(target->verts);
            target->verts = NULL;
        }
        target->normals = NULL;
        for (; index < count - 1; index++)
            geometry->morphTarget[index] = geometry->morphTarget[index + 1];
        geometry->numMorphTargets--;
        return geometry;
    }
    return NULL;
}

/* Return the number of morph targets. */
RwInt32 RpGeometryGetNumMorphTargets(const RpGeometry *geometry)
{
    return geometry->numMorphTargets;
}

/* Find a target by its position in the geometry's array. */
RpMorphTarget *RpGeometryGetMorphTarget(const RpGeometry *geometry, RwInt32 index)
{
    return &geometry->morphTarget[index];
}

/* Copy a bounding sphere to a morph target. */
RpMorphTarget *RpMorphTargetSetBoundingSphere(RpMorphTarget *morphTarget, const RwSphere *sphere)
{
    morphTarget->boundingSphere = *sphere;
    return morphTarget;
}

/* Return the target's local bounding sphere. */
const RwSphere *RpMorphTargetGetBoundingSphere(const RpMorphTarget *morphTarget)
{
    return &morphTarget->boundingSphere;
}

/* Get the first material's surface properties when available. */
const RwSurfaceProperties *_rpGeometryGetSurfaceProperties(const RpGeometry *geometry)
{
    if (geometry->matList.materials && geometry->matList.materials[0])
        return &geometry->matList.materials[0]->surfaceProps;
    return NULL;
}

/* Apply the same surface coefficients to every material. */
RpGeometry *_rpGeometrySetSurfaceProperties(RpGeometry *geometry, const RwSurfaceProperties *surfProps)
{
    RwInt32 i, count = geometry->matList.numMaterials;
    for (i = 0; i < count; i++)
        RpMaterialSetSurfaceProperties(geometry->matList.materials[i], surfProps);
    return geometry;
}

/* Return the triangle array. */
RpTriangle *RpGeometryGetTriangles(const RpGeometry *geometry)
{
    return geometry->triangles;
}

/* Return the precomputed vertex colors. */
RwRGBA *RpGeometryGetPreLightColors(const RpGeometry *geometry)
{
    return geometry->preLitLum;
}

/* Return the texture coordinate array. */
RwTexCoords *RpGeometryGetVertexTexCoords(const RpGeometry *geometry)
{
    return geometry->vertexTexCoords;
}

/* Return the morph target positions. */
RwV3d *RpMorphTargetGetVertices(const RpMorphTarget *morphTarget)
{
    return morphTarget->verts;
}

/* Return the morph target normals. */
RwV3d *RpMorphTargetGetVertexNormals(const RpMorphTarget *morphTarget)
{
    return morphTarget->normals;
}

/* Visit each material until a callback stops the traversal. */
const RpGeometry *RpGeometryForAllMaterials(const RpGeometry *geometry,
    RpMaterialCallBack fpCallBack, void *pData)
{
    RwInt32 i, count = geometry->matList.numMaterials;
    for (i = 0; i < count; i++)
        if (!fpCallBack(geometry->matList.materials[i], pData))
            return geometry;
    return geometry;
}

/* Record edits and discard the mesh if the polygons can change. */
RpGeometry *RpGeometryLock(RpGeometry *geometry, RwInt32 lockMode)
{
    return GeometryLock(geometry, lockMode);
}

/* Return a geometry material by index. */
RpMaterial *RpGeometryGetMaterial(const RpGeometry *geometry, RwInt32 index)
{
    return geometry->matList.materials[index];
}

/* Build a mesh from the triangles if none is attached. */
RpGeometry *RpGeometryUnlock(RpGeometry *geometry)
{
    return GeometryUnlock(geometry);
}

/* Iterate the meshes of unlocked geometry. */
const RpGeometry *RpGeometryForAllMeshes(const RpGeometry *geometry, RpMeshCallBack callback, void *data)
{
    if (geometry->mesh) {
        if (_rpMeshHeaderForAllMeshes(geometry->mesh, callback, data))
            return geometry;
    }
    return NULL;
}

/* Assign three vertex indices to a triangle. */
RpGeometry *RpGeometryTriangleSetVertexIndices(RpGeometry *geometry, RpTriangle *triangle,
    RwUInt16 first, RwUInt16 second, RwUInt16 third)
{
    triangle->vertIndex[0] = first;
    triangle->vertIndex[1] = second;
    triangle->vertIndex[2] = third;
    return geometry;
}

/* Reuse or append a material and transfer the triangle's reference. */
RpGeometry *RpGeometryTriangleSetMaterial(RpGeometry *geometry, RpTriangle *triangle, RpMaterial *material)
{
    RpMaterial *old = RpGeometryTriangleGetMaterial(geometry, triangle);
    if (material) {
        RwInt32 index = rpNOMATERIAL;
        RwInt32 i;
        for (i = 0; index == rpNOMATERIAL && i < geometry->matList.numMaterials; i++) {
            if (material == geometry->matList.materials[i])
                index = i;
        }
        if (index == rpNOMATERIAL) {
            index = _rpMaterialListAppendMaterial(&geometry->matList, material);
            if (index == rpNOMATERIAL)
                return NULL;
        }
        triangle->matIndex = index;
        RpMaterialAddRef(material);
    } else {
        triangle->matIndex = rpNOMATERIAL;
    }
    if (old)
        RpMaterialDestroy(old);
    return geometry;
}

/* Copy the requested vertex indices. */
const RpGeometry *RpGeometryTriangleGetVertexIndices(const RpGeometry *geometry,
    const RpTriangle *triangle, RwUInt16 *first, RwUInt16 *second, RwUInt16 *third)
{
    if (first)
        *first = triangle->vertIndex[0];
    if (second)
        *second = triangle->vertIndex[1];
    if (third)
        *third = triangle->vertIndex[2];
    return geometry;
}

/* Resolve a triangle's material index unless unassigned. */
RpMaterial *RpGeometryTriangleGetMaterial(const RpGeometry *geometry, const RpTriangle *triangle)
{
    if (triangle->matIndex == rpNOMATERIAL)
        return NULL;
    return geometry->matList.materials[triangle->matIndex];
}

/* Transform all morph targets, renormalize normals and rebuild the bounds. */
RpGeometry *RpGeometryTransform(RpGeometry *geometry, const RwMatrix *matrix)
{
    RwInt32 i;
    if (!RpGeometryLock(geometry, rpGEOMETRYLOCKVERTICES | rpGEOMETRYLOCKNORMALS))
        return NULL;
    for (i = 0; i < geometry->numMorphTargets; i++) {
        RpMorphTarget *target = &geometry->morphTarget[i];
        RwV3d *verts = target->verts;
        RwV3d *normals = target->normals;
        RwV3dTransformPoints(verts, verts, geometry->numVertices, matrix);
        if (normals) {
            RwInt32 count;
            RwV3dTransformVectors(normals, normals, geometry->numVertices, matrix);
            count = geometry->numVertices;
            while (count--) {
                _rwV3dNormalize(normals, normals);
                normals++;
            }
        }
        RpMorphTargetCalcBoundingSphere(target, &target->boundingSphere);
    }
    if (!RpGeometryUnlock(geometry)) {
        RpGeometryDestroy(geometry);
        return NULL;
    }
    return geometry;
}

/* Read the fixed geometry fields and account for the whole structure chunk. */
RpGeometryChunkInfo *RpGeometryChunkInfoRead(RwStream *stream,
    RpGeometryChunkInfo *info, RwInt32 *bytesRead)
{
    RwUInt32 size;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, NULL))
        return NULL;
    memset(info, 0, sizeof(*info));
    if (RwStreamRead(stream, info, sizeof(*info)) != sizeof(*info))
        return NULL;
    *bytesRead = size + rwCHUNKHEADERSIZE;
    RwStreamSkip(stream, size - sizeof(*info));
    RwMemNative32(info, sizeof(*info));
    RwMemFloat32ToReal(&info->ignoredSurfaceProps, sizeof(RwSurfaceProperties));
    return info;
}

/* Reserve plugin storage on each geometry. */
RwInt32 RpGeometryRegisterPlugin(RwInt32 size, RwUInt32 pluginID,
    RwPluginObjectConstructor construct, RwPluginObjectDestructor destruct,
    RwPluginObjectCopy copy)
{
    return rwPluginRegistryAddPlugin(&geometryTKList, size, pluginID, construct, destruct, copy);
}

/* Install stream callbacks for a geometry plugin. */
RwInt32 RpGeometryRegisterPluginStream(RwUInt32 pluginID,
    RwPluginDataChunkReadCallBack readCB, RwPluginDataChunkWriteCallBack writeCB,
    RwPluginDataChunkGetSizeCallBack sizeCB)
{
    return rwPluginRegistryAddPluginStream(&geometryTKList, pluginID, readCB, writeCB, sizeCB);
}

/* Install a callback that also runs when the plugin chunk is absent. */
RwInt32 RpGeometrySetStreamAlwaysCallBack(RwUInt32 pluginID,
    RwPluginDataChunkAlwaysCallBack alwaysCB)
{
    return rwPluginRegistryAddPluginStreamAlwaysCB(&geometryTKList, pluginID, alwaysCB);
}

/* Locate a plugin's data in the geometry. */
RwInt32 RpGeometryGetPluginOffset(RwUInt32 pluginID)
{
    return rwPluginRegistryGetPluginOffset(&geometryTKList, pluginID);
}

/* This build accepts all geometry plugin layouts. */
RwBool RpGeometryValidatePlugins(const RpGeometry *geometry)
{
    return TRUE;
}

/* Destroy a geometry still in use at shutdown. */
static void rpGeometryTidyDestroyGeometry(void *object, void *data)
{
    RpGeometryDestroy(object);
}
