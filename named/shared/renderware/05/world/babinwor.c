#include "rwprivate.h"

static RwModuleInfo binWorldModule;

enum {
    CHUNK_HEADER = 12, FIRST_VERSION = 0x301, WORLD_VERSION = 0x304,
    LEGACY_POLYGON_BYTES = 4, COLLISION_SLOTS = 128, COLLISION_BYTES = COLLISION_SLOTS * sizeof(RpCollSector)
};
#define WORD_ALIGN(n) (((n) + 3) & ~3)
#define WRITE_HEADER(id, bytes) rwStreamWriteVersionedChunkHeader(stream, id, bytes, WORLD_VERSION)
#define CHECK_VERSION(version) \
    if ((version) < FIRST_VERSION || (version) > WORLD_VERSION) { \
        WORLD_ERROR((E_RW_BADVERSION)); \
        return NULL; \
    }
#define TAKE_STORAGE(dest, bytes) { \
    (dest) = (void *)*cursor; \
    *cursor += (bytes); \
    if (!(dest)) { \
        WORLD_ERROR((E_RW_NOMEM, bytes)); \
        return NULL; \
    } \
}
#define ADD_OFFSET(v, delta) do { \
    (v).x += (delta)->x; \
    (v).y += (delta)->y; \
    (v).z += (delta)->z; \
} while (0)
#define VERTEX_BYTES(bytes, count, flags) { \
    (bytes) += (count) * sizeof(RwV3d); \
    if ((flags) & rpWORLDNORMALS) \
        (bytes) += (count) * sizeof(RpVertexNormal); \
    if ((flags) & rpWORLDPRELIT) \
        (bytes) += (count) * sizeof(RwRGBA); \
    if ((flags) & rpWORLDTEXTURED) \
        (bytes) += (count) * sizeof(RwTexCoords); \
}
#define SECTOR_BYTES(bytes, sector, flags) { \
    (bytes) = sizeof(RpWorldSectorChunkInfo); \
    VERTEX_BYTES(bytes, (sector)->numVertices, flags) \
    (bytes) += (sector)->numPolygons * sizeof(RpPolygon); \
    if ((sector)->colSectorRoot) \
        (bytes) += COLLISION_BYTES; \
}
/* Measure a leaf including its structure and extension chunk headers. */
static inline RwUInt32 LeafChunkSize(const RpWorldSector *sector, RwUInt32 flags)
{
    RwUInt32 bytes;
    RwUInt32 size;
    SECTOR_BYTES(bytes, sector, flags)
    size = CHUNK_HEADER + bytes;
    size += CHUNK_HEADER + rwPluginRegistryGetSize(&sectorTKList, sector);
    return size;
}

/* Apply a legacy world offset to vertices, bounding boxes and split planes. */
static RpSector *SectorOffsetRecurse(RpSector *node, const RwV3d *offset)
{
    if (node->type == WORLD_LEAF) {
        RpWorldSector *sector = (RpWorldSector *)node;
        RwInt32 count = RpWorldSectorGetNumVertices(sector);
        RwV3d *vertex = sector->vertices;
        while (count--) {
            ADD_OFFSET(*vertex, offset);
            ++vertex;
        }
        ADD_OFFSET(sector->boundingBox.inf, offset);
        ADD_OFFSET(sector->boundingBox.sup, offset);
    } else {
        RpPlaneSector *plane = (RpPlaneSector *)node;
        SectorOffsetRecurse(plane->leftSubTree, offset);
        SectorOffsetRecurse(plane->rightSubTree, offset);
        plane->value += *RW_OFFSET(const RwReal, offset, plane->type);
        plane->leftValue += *RW_OFFSET(const RwReal, offset, plane->type);
        plane->rightValue += *RW_OFFSET(const RwReal, offset, plane->type);
    }
    return node;
}

/* Write a leaf's header, vertex streams, polygons, collision tree and plugins. */
static const RpWorldSector *WorldSectorStreamWrite(const RpWorldSector *sector,
    RwStream *stream, const RpWorld *world, RwUInt32 flags)
{
    RpWorldSectorChunkInfo info;
    RwUInt32 bytes;
    RwUInt32 chunkSize;
    SECTOR_BYTES(chunkSize, sector, flags)
    chunkSize += 2 * CHUNK_HEADER + rwPluginRegistryGetSize(&sectorTKList, sector);
    if (!WRITE_HEADER(rwID_ATOMICSECT, chunkSize))
        return NULL;
    SECTOR_BYTES(bytes, sector, flags)
    if (!WRITE_HEADER(rwID_STRUCT, bytes))
        return NULL;

    info.matListWindowBase = sector->matListWindowBase;
    info.numPolygons = sector->numPolygons;
    info.numVertices = sector->numVertices;
    info.inf = sector->boundingBox.inf;
    info.sup = sector->boundingBox.sup;
    info.collSectorPresent = sector->colSectorRoot != NULL;
    info.unused = 0;
    RwMemRealToFloat32(&info.inf, sizeof(info.inf));
    RwMemRealToFloat32(&info.sup, sizeof(info.sup));
    RwMemLittleEndian32(&info, sizeof(info));
    if (!RwStreamWrite(stream, &info, sizeof(info)))
        return NULL;

    if (sector->numVertices) {
        if (!RwStreamWriteReal(stream, (const RwReal *)sector->vertices,
                               sector->numVertices * sizeof(RwV3d)))
            return NULL;
        if ((flags & rpWORLDNORMALS) && !RwStreamWrite(stream, sector->normals,
                                                        sector->numVertices * sizeof(RpVertexNormal)))
            return NULL;
        if ((flags & rpWORLDPRELIT) && !RwStreamWrite(stream, sector->preLitLum,
                                                       sector->numVertices * sizeof(RwRGBA)))
            return NULL;
        if ((flags & rpWORLDTEXTURED) && !RwStreamWriteReal(stream,
                (const RwReal *)sector->vertexTexCoords, sector->numVertices * sizeof(RwTexCoords)))
            return NULL;
    }
    if (sector->numPolygons && !RwStreamWriteInt16(stream, (const RwInt16 *)sector->polygons,
                                                   sector->numPolygons * sizeof(RpPolygon)))
        return NULL;
    if (sector->colSectorRoot) {
        RpCollSector collision[COLLISION_SLOTS];
        bytes = WORD_ALIGN(_rpCollSectorFindSize(sector->colSectorRoot));
        memcpy(collision, sector->colSectorRoot, bytes);
        if (!RwStreamWrite(stream, collision, sizeof(collision)))
            return NULL;
    }
    if (!rwPluginRegistryWriteDataChunks(&sectorTKList, stream, sector))
        return NULL;
    return sector;
}

/* Expand the four byte fields of each legacy polygon in place. */
static inline void ExpandPolygons(RpPolygon *poly, RwInt32 count)
{
    RwUInt8 *copy = MALLOC(count * LEGACY_POLYGON_BYTES);
    RwUInt8 *src = copy;
    memcpy(copy, poly, count * LEGACY_POLYGON_BYTES);
    while (count) {
        poly->matIndex = *src++;
        poly->vertIndex[0] = *src++;
        poly->vertIndex[1] = *src++;
        poly->vertIndex[2] = *src++;
        ++poly;
        --count;
    }
    FREE(copy);
}

/* Unpack a leaf into the world's contiguous allocation, expanding old indices. */
static RpWorldSector *WorldSectorStreamRead(RwStream *stream, RwUInt8 **cursor,
    RpWorld *world, RwUInt32 flags)
{
    RpWorldSectorChunkInfo info;
    RpWorldSector *sector;
    RwUInt32 version;
    if (!RwStreamFindChunk(stream, rwID_STRUCT, NULL, &version))
        return NULL;
    CHECK_VERSION(version)
    if (RwStreamRead(stream, &info, sizeof(info)) != sizeof(info))
        return NULL;
    RwMemNative32(&info, sizeof(info));
    RwMemFloat32ToReal(&info.inf, sizeof(info.inf));
    RwMemFloat32ToReal(&info.sup, sizeof(info.sup));

    TAKE_STORAGE(sector, sectorTKList.sizeOfStruct)
    sector->type = WORLD_LEAF;
    sector->boundingBox.inf = info.inf;
    sector->boundingBox.sup = info.sup;
    sector->matListWindowBase = info.matListWindowBase;
    sector->numPolygons = info.numPolygons;
    sector->numVertices = info.numVertices;
    sector->polygons = NULL;
    sector->vertices = NULL;
    sector->preLitLum = NULL;
    sector->normals = NULL;
    sector->vertexTexCoords = NULL;
    sector->colSectorRoot = NULL;
    sector->pipeline = NULL;
    sector->repEntry = NULL;
    sector->mesh = NULL;
    LIST_INIT(sector->collAtomicsInWorldSector);
    LIST_INIT(sector->noCollAtomicsInWorldSector);
    LIST_INIT(sector->lightsInWorldSector);
    if (info.numVertices) {
        RwInt32 bytes = info.numVertices * sizeof(RwV3d);
        TAKE_STORAGE(sector->vertices, bytes)
        if (!RwStreamReadReal(stream, (RwReal *)sector->vertices, bytes))
            return NULL;
        if (flags & rpWORLDNORMALS) {
            RwInt32 length = info.numVertices * sizeof(RpVertexNormal);
            TAKE_STORAGE(sector->normals, length)
            if (RwStreamRead(stream, sector->normals, length) != length)
                return NULL;
        }
        if (flags & rpWORLDPRELIT) {
            RwInt32 bytes = info.numVertices * sizeof(RwRGBA);
            TAKE_STORAGE(sector->preLitLum, bytes)
            if (!RwStreamRead(stream, sector->preLitLum, bytes))
                return NULL;
        }
        if (flags & rpWORLDTEXTURED) {
            RwInt32 bytes = sector->numVertices * sizeof(RwTexCoords);
            TAKE_STORAGE(sector->vertexTexCoords, bytes)
            if (!RwStreamReadReal(stream, (RwReal *)sector->vertexTexCoords, bytes))
                return NULL;
        }
    }
    if (info.numPolygons) {
        RwInt32 length;
        RwInt32 bytes = info.numPolygons * sizeof(RpPolygon);
        TAKE_STORAGE(sector->polygons, bytes)
        length = bytes;
        if (version < WORLD_VERSION)
            length >>= 1;
        if (RwStreamRead(stream, sector->polygons, length) != length)
            return NULL;
        if (version < WORLD_VERSION) {
            ExpandPolygons(sector->polygons, sector->numPolygons);
        } else
            RwMemNative16(sector->polygons, bytes);
    }
    if (info.collSectorPresent) {
        RpCollSector collision[COLLISION_SLOTS];
        RwInt32 bytes;
        RwInt32 length = sizeof(collision);
        if (RwStreamRead(stream, collision, length) != length)
            return NULL;
        bytes = WORD_ALIGN(_rpCollSectorFindSize(collision));
        TAKE_STORAGE(sector->colSectorRoot, bytes)
        memcpy(sector->colSectorRoot, collision, bytes);
    } else
        sector->colSectorRoot = NULL;
    rwPluginRegistryInitObject(&sectorTKList, sector);
    if (!rwPluginRegistryReadDataChunks(&sectorTKList, stream, sector))
        return NULL;
    return sector;
}

/* Measure the split record and its two nested sector chunks. */
static RwUInt32 PlaneSectorStreamGetSize(const RpPlaneSector *plane, const RpWorld *world, RwUInt32 flags)
{
    RwUInt32 bytes = CHUNK_HEADER + sizeof(RpPlaneSectorChunkInfo);
    if (plane->leftSubTree->type < 0) {
        bytes += CHUNK_HEADER + LeafChunkSize((const RpWorldSector *)plane->leftSubTree, flags);
    } else
        bytes += CHUNK_HEADER + PlaneSectorStreamGetSize((const RpPlaneSector *)plane->leftSubTree, world, flags);
    if (plane->rightSubTree->type < 0) {
        bytes += CHUNK_HEADER + LeafChunkSize((const RpWorldSector *)plane->rightSubTree, flags);
    } else
        bytes += CHUNK_HEADER + PlaneSectorStreamGetSize((const RpPlaneSector *)plane->rightSubTree, world, flags);
    return bytes;
}

#define WRITE_SUBTREE(node) \
    if ((node)->type < 0) { \
        if (!WorldSectorStreamWrite((const RpWorldSector *)(node), stream, world, flags)) \
            return NULL; \
    } else { \
        if (!PlaneSectorStreamWrite((const RpPlaneSector *)(node), stream, world, flags)) \
            return NULL; \
    }

/* Write a split and its children in preorder. */
static const RpPlaneSector *PlaneSectorStreamWrite(const RpPlaneSector *plane,
    RwStream *stream, const RpWorld *world, RwUInt32 flags)
{
    RpPlaneSectorChunkInfo info;
    if (!WRITE_HEADER(rwID_PLANESECT, PlaneSectorStreamGetSize(plane, world, flags)))
        return NULL;
    if (!WRITE_HEADER(rwID_STRUCT, sizeof(info)))
        return NULL;
    info.type = plane->type;
    info.value = plane->value;
    info.leftIsWorldSector = plane->leftSubTree->type < 0;
    info.rightIsWorldSector = plane->rightSubTree->type < 0;
    info.leftValue = plane->leftValue;
    info.rightValue = plane->rightValue;
    RwMemRealToFloat32(&info.value, sizeof(info.value));
    RwMemRealToFloat32(&info.leftValue, sizeof(info.leftValue));
    RwMemRealToFloat32(&info.rightValue, sizeof(info.rightValue));
    RwMemLittleEndian32(&info, sizeof(info));
    if (!RwStreamWrite(stream, &info, sizeof(info)))
        return NULL;
    WRITE_SUBTREE(plane->leftSubTree)
    WRITE_SUBTREE(plane->rightSubTree)
    return plane;
}

#define READ_SUBTREE(node, leaf) \
    if (leaf) { \
        if (!RwStreamFindChunk(stream, rwID_ATOMICSECT, NULL, &version)) \
            return NULL; \
        CHECK_VERSION(version) \
        (node) = (RpSector *)WorldSectorStreamRead(stream, cursor, world, flags); \
        if (!(node)) \
            return NULL; \
    } else { \
        if (!RwStreamFindChunk(stream, rwID_PLANESECT, NULL, &version)) \
            return NULL; \
        CHECK_VERSION(version) \
        (node) = (RpSector *)PlaneSectorStreamRead(stream, cursor, world, flags); \
        if (!(node)) \
            return NULL; \
    }

/* Restore a plane and its subtrees, handling older non-overlapping splits. */
static RpPlaneSector *PlaneSectorStreamRead(RwStream *stream, RwUInt8 **cursor,
    RpWorld *world, RwUInt32 flags)
{
    RpPlaneSectorChunkInfo info;
    RpPlaneSector *plane;
    RwUInt32 length, version;
    if (!RwStreamFindChunk(stream, rwID_STRUCT, &length, &version))
        return NULL;
    CHECK_VERSION(version)
    memset(&info, 0, sizeof(info));
    if (RwStreamRead(stream, &info, length) != length)
        return NULL;
    RwMemNative32(&info, sizeof(info));
    RwMemFloat32ToReal(&info.value, sizeof(info.value));
    RwMemFloat32ToReal(&info.leftValue, sizeof(info.leftValue));
    RwMemFloat32ToReal(&info.rightValue, sizeof(info.rightValue));
    TAKE_STORAGE(plane, sizeof(RpPlaneSector))
    plane->type = info.type;
    plane->value = info.value;
    if (flags & rpWORLDSECTORSOVERLAP) {
        plane->leftValue = info.leftValue;
        plane->rightValue = info.rightValue;
    } else {
        plane->leftValue = info.value;
        plane->rightValue = info.value;
    }
    READ_SUBTREE(plane->leftSubTree, info.leftIsWorldSector)
    READ_SUBTREE(plane->rightSubTree, info.rightIsWorldSector)
    return plane;
}

/* Measure the world structure, material list, sector tree and extensions. */
RwUInt32 RpWorldStreamGetSize(const RpWorld *world)
{
    RwUInt32 flags = RpWorldGetFlags(world);
    RwUInt32 bytes = sizeof(RpWorldChunkInfo) + 2 * CHUNK_HEADER +
                     _rpMaterialListStreamGetSize(&world->matList);
    if (world->rootSector->type < 0) {
        bytes += CHUNK_HEADER + LeafChunkSize((const RpWorldSector *)world->rootSector, flags);
    } else
        bytes += CHUNK_HEADER + PlaneSectorStreamGetSize((const RpPlaneSector *)world->rootSector, world, flags);
    bytes += CHUNK_HEADER + rwPluginRegistryGetSize(&worldTKList, world);
    return bytes;
}

/* Accumulate sector counts and storage requirements in a single traversal. */
static inline void CountSectors(const RpWorld *world, RwInt32 *polygons,
    RwInt32 *vertices, RwInt32 *planes, RwInt32 *leaves, RwInt32 *collision)
{
    RpSector *stack[WORLD_DEPTH];
    RwInt32 depth = 0;
    RpSector *node = world->rootSector;
    *polygons = 0;
    *vertices = 0;
    *planes = 0;
    *leaves = 0;
    *collision = 0;
    while (depth >= 0) {
        if (node->type < 0) {
            RpWorldSector *sector = (RpWorldSector *)node;
            ++*leaves;
            *polygons += sector->numPolygons;
            *vertices += sector->numVertices;
            *collision += WORD_ALIGN(_rpCollSectorFindSize(sector->colSectorRoot));
            node = stack[depth--];
        } else {
            RpPlaneSector *plane = (RpPlaneSector *)node;
            ++*planes;
            node = plane->leftSubTree;
            stack[++depth] = plane->rightSubTree;
        }
    }
}

/* Count the tree contents and write a world with explicit split bounds. */
const RpWorld *RpWorldStreamWrite(const RpWorld *world, RwStream *stream)
{
    RpWorldChunkInfo info;
    RwUInt32 flags = RpWorldGetFlags(world);
    RwInt32 polygons, vertices, planes, leaves, collision;
    if (!WRITE_HEADER(rwID_WORLD, RpWorldStreamGetSize(world)) ||
        !WRITE_HEADER(rwID_STRUCT, sizeof(info)))
        return NULL;
    CountSectors(world, &polygons, &vertices, &planes, &leaves, &collision);
    info.flags = flags | rpWORLDSECTORSOVERLAP;
    info.rootIsWorldSector = world->rootSector->type < 0;
    NEGATE_VECTOR(info.invWorldOrigin, world->worldOrigin);
    info.surfaceProps = *_rpWorldGetSurfaceProperties(world);
    info.numVertices = vertices;
    info.numPolygons = polygons;
    info.numPlaneSectors = planes;
    info.numWorldSectors = leaves;
    info.colSectorSize = collision;
    RwMemRealToFloat32(&info.invWorldOrigin, sizeof(info.invWorldOrigin));
    RwMemRealToFloat32(&info.surfaceProps, sizeof(info.surfaceProps));
    RwMemLittleEndian32(&info, sizeof(info));
    if (!RwStreamWrite(stream, &info, sizeof(info)))
        return NULL;
    if (!_rpMaterialListStreamWrite(&world->matList, stream))
        return NULL;
    WRITE_SUBTREE(world->rootSector)
    if (!rwPluginRegistryWriteDataChunks(&worldTKList, stream, world))
        return NULL;
    return world;
}

#define DISCARD_WORLD(world) { \
    _rpWorldUnregisterWorld(world); \
    FREE(world); \
    return NULL; \
}
#define READ_ROOT(id, readSector) { \
    if (!RwStreamFindChunk(stream, id, NULL, &version)) \
        DISCARD_WORLD(world) \
    if (version < FIRST_VERSION || version > WORLD_VERSION) { \
        WORLD_ERROR((E_RW_BADVERSION)); \
        DISCARD_WORLD(world) \
    } \
    world->rootSector = (RpSector *)readSector(stream, &cursor, world, info.flags); \
    if (!world->rootSector) \
        DISCARD_WORLD(world) \
}

/* Allocate and populate a streamed world, then build any missing meshes. */
RpWorld *RpWorldStreamRead(RwStream *stream)
{
    RpWorldChunkInfo info;
    RwUInt32 length, version;
    RwUInt8 *cursor;
    RwInt32 bytes, i;
    RpWorld *world;
    if (!RwStreamFindChunk(stream, rwID_STRUCT, &length, &version))
        return NULL;
    CHECK_VERSION(version)
    memset(&info, 0, sizeof(info));
    if (RwStreamRead(stream, &info, length) != length)
        return NULL;
    RwMemNative32(&info, sizeof(info));
    RwMemFloat32ToReal(&info.invWorldOrigin, sizeof(info.invWorldOrigin));
    RwMemFloat32ToReal(&info.surfaceProps, sizeof(info.surfaceProps));
    bytes = worldTKList.sizeOfStruct;
    bytes += info.numPlaneSectors * sizeof(RpPlaneSector);
    bytes += info.numWorldSectors * sectorTKList.sizeOfStruct;
    VERTEX_BYTES(bytes, info.numVertices, info.flags)
    bytes += info.numPolygons * sizeof(RpPolygon);
    bytes += info.colSectorSize;
    world = MALLOC(bytes);
    if (!world) {
        WORLD_ERROR((E_RW_NOMEM, bytes));
        return NULL;
    }
    memset(world, 0, bytes);
    cursor = (RwUInt8 *)world + worldTKList.sizeOfStruct;
    INIT_WORLD_OBJECT(world);
    world->object.privateFlags = rpWORLDSINGLEMALLOC;
    _rpWorldRegisterWorld(world, bytes);
    RpWorldSetFlags(world, info.flags & 0xff);
    RpWorldSetRenderOrder(world, rpWORLDRENDERBACK2FRONT);
    _rpWorldSetSurfaceProperties(world, &info.surfaceProps);
    NEGATE_VECTOR(world->worldOrigin, info.invWorldOrigin);
    world->rootSector = NULL;
    world->pipeline = NULL;
    if (!RwStreamFindChunk(stream, rwID_MATLIST, NULL, &version))
        DISCARD_WORLD(world)
    CHECK_VERSION(version)
    if (!_rpMaterialListStreamRead(stream, &world->matList))
        DISCARD_WORLD(world)
    if (info.rootIsWorldSector)
        READ_ROOT(rwID_ATOMICSECT, WorldSectorStreamRead)
    else
        READ_ROOT(rwID_PLANESECT, PlaneSectorStreamRead)
    LIST_INIT(world->clumpList);
    world->numClumpsInWorld = 0;
    world->currentClumpLink = &world->clumpList.link;
    LIST_INIT(world->lightList);
    LIST_INIT(world->directionalLightList);

    if (version <= WORLD_VERSION && (world->worldOrigin.x != 0.0f ||
        world->worldOrigin.y != 0.0f || world->worldOrigin.z != 0.0f)) {
        RwV3d offset;
        NEGATE_VECTOR(offset, world->worldOrigin);
        SectorOffsetRecurse(world->rootSector, &offset);
    }
    _rpWorldFindBBox(world, &world->boundingBox);
    RpWorldSetSectorRenderCallBack(world, _rpSectorDefaultRenderCallBack);
    for (i = 0; i < world->matList.numMaterials; ++i) {
        RpMaterial *material = world->matList.materials[i];
        RwTexture *texture = RpMaterialGetTexture(material);
        if (texture)
            RpMaterialSetTexture(material, texture);
    }
    rwPluginRegistryInitObject(&worldTKList, world);
    if (!rwPluginRegistryReadDataChunks(&worldTKList, stream, world))
        DISCARD_WORLD(world)
    if (version <= WORLD_VERSION) {
        world->worldOrigin.x = 0.0f;
        world->worldOrigin.y = 0.0f;
        world->worldOrigin.z = 0.0f;
    }
    if (!RpWorldUnlock(world)) {
        RpWorldDestroy(world);
        return NULL;
    }
    return world;
}

/* Count a new binary world module instance. */
void *_rpBinaryWorldOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    ++binWorldModule.numInstances;
    return instance;
}

/* Release a binary world module instance. */
void *_rpBinaryWorldClose(void *instance, RwInt32 offset, RwInt32 size)
{
    --binWorldModule.numInstances;
    return instance;
}

/* Read leaf bounds and skip the rest of the structure chunk. */
RpWorldSectorChunkInfo *RpWorldSectorChunkInfoRead(RwStream *stream,
    RpWorldSectorChunkInfo *info, RwInt32 *bytesRead)
{
    RwUInt32 length;
    if (RwStreamFindChunk(stream, rwID_STRUCT, &length, NULL)) {
        memset(info, 0, sizeof(*info));
        if (RwStreamRead(stream, info, sizeof(*info)) != sizeof(*info))
            return NULL;
        *bytesRead = length + CHUNK_HEADER;
        RwStreamSkip(stream, length - sizeof(*info));
        RwMemNative32(info, sizeof(*info));
        RwMemFloat32ToReal(&info->inf, sizeof(info->inf));
        RwMemFloat32ToReal(&info->sup, sizeof(info->sup));
        return info;
    }
    return NULL;
}

/* Read split values and skip the rest of the structure chunk. */
RpPlaneSectorChunkInfo *RpPlaneSectorChunkInfoRead(RwStream *stream,
    RpPlaneSectorChunkInfo *info, RwInt32 *bytesRead)
{
    RwUInt32 length;
    if (RwStreamFindChunk(stream, rwID_STRUCT, &length, NULL)) {
        memset(info, 0, sizeof(*info));
        if (RwStreamRead(stream, info, sizeof(*info)) != sizeof(*info))
            return NULL;
        *bytesRead = length + CHUNK_HEADER;
        RwStreamSkip(stream, length - sizeof(*info));
        RwMemNative32(info, sizeof(*info));
        RwMemFloat32ToReal(&info->value, sizeof(info->value));
        RwMemFloat32ToReal(&info->leftValue, sizeof(info->leftValue));
        RwMemFloat32ToReal(&info->rightValue, sizeof(info->rightValue));
        return info;
    }
    return NULL;
}

/* Read world totals and surface coefficients and skip the rest of the structure chunk. */
RpWorldChunkInfo *RpWorldChunkInfoRead(RwStream *stream,
    RpWorldChunkInfo *info, RwInt32 *bytesRead)
{
    RwUInt32 length;
    if (RwStreamFindChunk(stream, rwID_STRUCT, &length, NULL)) {
        memset(info, 0, sizeof(*info));
        if (RwStreamRead(stream, info, sizeof(*info)) != sizeof(*info))
            return NULL;
        *bytesRead = length + CHUNK_HEADER;
        RwStreamSkip(stream, length - sizeof(*info));
        RwMemNative32(info, sizeof(*info));
        RwMemFloat32ToReal(&info->invWorldOrigin, sizeof(info->invWorldOrigin));
        RwMemFloat32ToReal(&info->surfaceProps, sizeof(info->surfaceProps));
        return info;
    }
    return NULL;
}
