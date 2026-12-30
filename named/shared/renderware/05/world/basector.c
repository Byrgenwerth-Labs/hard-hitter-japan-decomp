#include "rwprivate.h"

RwPluginRegistry sectorTKList = { sizeof(RpWorldSector), sizeof(RpWorldSector) };
static RwModuleInfo sectorModule;

/* Expand the three indexed corners and look up the polygon material. */
RpWorldSector *_rpWorldSectorInstancePolygon(const RpMaterialList *materials,
    RwUInt32 flags, RpWorldSector *sector, RwInt32 index,
    RpWorldVertex *vertices, RpMaterial **material)
{
    RpPolygon *poly = &sector->polygons[index];
    RwInt32 i;
    RwUInt16 *corner = poly->vertIndex;
    RwV3d *positions = sector->vertices;
    RpVertexNormal *normals = sector->normals;

    *material = materials->materials[sector->matListWindowBase + poly->matIndex];
    for (i = 0; i < 3; ++i) {
        RwUInt16 vertex = corner[i];
        RpWorldVertex *out = &vertices[i];
        out->vOC = positions[vertex];
        out->normal.x = normals[vertex].x / 128.0f;
        out->normal.y = normals[vertex].y / 128.0f;
        out->normal.z = normals[vertex].z / 128.0f;
    }

    if (flags & rpWORLDTEXTURED) {
        RwTexCoords *tex = sector->vertexTexCoords;
        for (i = 0; i < 3; ++i) {
            vertices[i].nU = tex[corner[i]].u;
            vertices[i].nV = tex[corner[i]].v;
        }
    }
    return sector;
}

/* Count a new sector module instance. */
void *_rpSectorOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    ++sectorModule.numInstances;
    return instance;
}

/* Release a sector module instance. */
void *_rpSectorClose(void *instance, RwInt32 offset, RwInt32 size)
{
    --sectorModule.numInstances;
    return instance;
}

/* Report the obsolete query and return a fresh state number. */
RwUInt32 _rpWorldSectorGetState(const RpWorldSector *sector)
{
    static RwUInt32 stateCount = 0;
    WORLD_ERROR((E_RW_REDUNDANT_FUNCTION));
    return stateCount++;
}

/* Return the number of polygons in the sector. */
RwInt32 RpWorldSectorGetNumPolygons(const RpWorldSector *sector)
{
    return sector->numPolygons;
}

/* Return the number of vertices in the sector. */
RwInt32 RpWorldSectorGetNumVertices(const RpWorldSector *sector)
{
    return sector->numVertices;
}

/* Render through the current world's sector callback. */
RpWorldSector *RpWorldSectorRender(RpWorldSector *sector)
{
    return CURRENT_WORLD->renderCallBack(sector);
}

/* Visit all meshes of an instanced sector. */
RpWorldSector *RpWorldSectorForAllMeshes(RpWorldSector *sector, RpMeshCallBack callback, void *data)
{
    if (sector->mesh && _rpMeshHeaderForAllMeshes(sector->mesh, callback, data))
        return sector;
    return NULL;
}

/* Return the sector bounds. */
const RwBBox *RpWorldSectorGetBBox(const RpWorldSector *sector)
{
    return &sector->boundingBox;
}

/* Reserve plugin storage and install the object callbacks. */
RwInt32 RpWorldSectorRegisterPlugin(RwInt32 size, RwUInt32 id,
    RwPluginObjectConstructor construct, RwPluginObjectDestructor destruct,
    RwPluginObjectCopy copy)
{
    return rwPluginRegistryAddPlugin(&sectorTKList, size, id, construct, destruct, copy);
}

/* Install the streaming callbacks for a registered plugin. */
RwInt32 RpWorldSectorRegisterPluginStream(RwUInt32 id,
    RwPluginDataChunkReadCallBack read, RwPluginDataChunkWriteCallBack write,
    RwPluginDataChunkGetSizeCallBack getSize)
{
    return rwPluginRegistryAddPluginStream(&sectorTKList, id, read, write, getSize);
}

/* Set the callback that runs even when the stream omits this plugin. */
RwInt32 RpWorldSectorSetStreamAlwaysCallBack(RwUInt32 id, RwPluginDataChunkAlwaysCallBack always)
{
    return rwPluginRegistryAddPluginStreamAlwaysCB(&sectorTKList, id, always);
}

/* Look up the plugin's offset in a sector. */
RwInt32 RpWorldSectorGetPluginOffset(RwUInt32 id)
{
    return rwPluginRegistryGetPluginOffset(&sectorTKList, id);
}

/* Plugin validation always succeeds in this build. */
RwBool RpWorldSectorValidatePlugins(const RpWorldSector *sector)
{
    return TRUE;
}
