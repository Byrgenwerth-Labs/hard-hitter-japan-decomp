#include "rwprivate.h"

/* Interleave the sector's texture coordinates, colors, normals and positions. */
static void instanceVerts(RxObjSpace3DVertex *vertices, RpWorld *world, RpWorldSector *sector, RwUInt32 stride)
{
    static const RwRGBA opaqueBlack = {0, 0, 0, 255};
    RwUInt32 flags = CURRENT_WORLD->object.flags;
    RxObjSpace3DVertex *dst;
    RwUInt32 count;
    if (flags & rpWORLDTEXTURED) {
        RwTexCoords *uv = sector->vertexTexCoords;
        dst = vertices;
        count = sector->numVertices;
        while (count--) {
            dst->u = uv->u;
            dst->v = uv->v;
            ++uv;
            NEXT_VERT(dst, stride);
        }
    }
    dst = vertices;
    count = sector->numVertices;
    if (flags & rpWORLDPRELIT) {
        RwRGBA *colors = sector->preLitLum;
        while (count--) {
            dst->c.preLitColor = *colors++;
            NEXT_VERT(dst, stride);
        }
    } else {
        while (count--) {
            dst->c.preLitColor = opaqueBlack;
            NEXT_VERT(dst, stride);
        }
    }
    if (flags & rpWORLDNORMALS) {
        RpVertexNormal *normal = sector->normals;
        dst = vertices;
        count = sector->numVertices;
        while (count--) {
            RwV3d value;
            value.x = normal->x / 128.0f;
            value.y = normal->y / 128.0f;
            value.z = normal->z / 128.0f;
            dst->objNormal = value;
            ++normal;
            NEXT_VERT(dst, stride);
        }
    }
    {
        RwV3d *position = sector->vertices;
        dst = vertices;
        count = sector->numVertices;
        while (count--) {
            dst->objVertex = *position++;
            NEXT_VERT(dst, stride);
        }
    }
}

/* Convert meshes to local triangle lists, dropping degenerate strip triangles. */
static void instanceMeshes(rxSectorMesh *out, RpMeshHeader *header, RxVertexIndex *indices,
                           RxTriPlane *planes, RxObjSpace3DVertex *vertices, RwUInt32 stride)
{
    RpMesh *mesh = (RpMesh *)(header + 1);
    RwUInt32 meshes = header->numMeshes;
    RwUInt32 strip = header->flags & rpMESHHEADERTRISTRIP;
    RwUInt32 first = 0;
    while (meshes--) {
        RxVertexIndex *src = mesh->indices;
        RwUInt32 count = mesh->numIndices;
        out->stride = stride;
        out->material = mesh->material;
        out->indices = indices;
        out->planes = planes;
        out->source = mesh;
        if (header->flags & rpMESHHEADERUNINDEXED) {
            RxVertexIndex i;
            out->numVertices = count;
            out->vertices = VERT_AT(vertices, first, stride);
            first += count;
            if (strip) {
                out->numIndices = (count - 2) * 3;
                for (i = 0; i < count - 2; i++) {
                    *indices++ = i + (i & 1);
                    *indices++ = i + ((i & 1) ^ 1);
                    *indices++ = i + 2;
                }
            } else {
                out->numIndices = count;
                for (i = 0; i < count; i++)
                    *indices++ = i;
            }
        } else {
            RwUInt32 last = 0, i = count;
            first = MAX_VERTEX;
            while (i--) {
                if (src[i] > last) last = src[i];
                if (src[i] < first) first = src[i];
            }
            if (strip) {
                RwUInt32 flip = 0;
                out->numIndices = (count - 2) * 3;
                while (count >= 3) {
                    indices[0] = src[flip] - first;
                    indices[1] = src[flip ^ 1] - first;
                    indices[2] = src[2] - first;
                    if (indices[0] == indices[1] || indices[0] == indices[2] || indices[1] == indices[2])
                        out->numIndices -= 3;
                    else
                        indices += 3;
                    ++src;
                    flip ^= 1;
                    --count;
                }
            } else {
                out->numIndices = count;
                while (count >= 3) {
                    *indices++ = *src++ - first;
                    *indices++ = *src++ - first;
                    *indices++ = *src++ - first;
                    count -= 3;
                }
            }
            out->vertices = VERT_AT(vertices, first, stride);
            out->numVertices = last - first + 1;
        }
        planes += out->numIndices / 3;
        ++out;
        ++mesh;
    }
}

#define PLANE_SIGN_BIT 0x80000000u
#define PLANE_COMPONENT_MASK 255
#define PLANE_DISTANCE_BIAS 0.01f

/* Extract the sign of one plane component. */
static __inline__ RwUInt32 normalSign(RwReal component)
{
    RwSplitBits bits;
    bits.nReal = component;
    return bits.nUInt & PLANE_SIGN_BIT;
}

/* Pack a scaled unit normal and signed distance for each triangle. */
static void calcTriPlanes(RwUInt32 count, RxVertexIndex *index, RxTriPlane *planes, RwV3d *vertices)
{
    while (count--) {
        RwV3d *a = &vertices[index[0]], *b = &vertices[index[1]], *c = &vertices[index[2]];
        RwV3d u, v, normal, magnitude;
        RwReal length, distance;
        u.x = a->x - b->x;
        u.y = a->y - b->y;
        u.z = a->z - b->z;
        v.x = c->x - b->x;
        v.y = c->y - b->y;
        v.z = c->z - b->z;
        normal.x = u.y * v.z - u.z * v.y;
        normal.y = u.z * v.x - u.x * v.z;
        normal.z = u.x * v.y - u.y * v.x;
        length = DOT(normal, normal);
        if (length != 0.0f) {
            length = sqrtf(length);
            if (length > 0.0f) length = 1.0f / length;
            length *= PLANE_COMPONENT_MASK;
            normal.x *= length;
            normal.y *= length;
            normal.z *= length;
            distance = DOT((*a), normal);
        } else {
            normal.x = normal.y = normal.z = 0.0f;
            distance = -1.0f;
        }
        magnitude.x = (RwInt32)(fabsf(normal.x) + 0.5f);
        magnitude.y = (RwInt32)(fabsf(normal.y) + 0.5f);
        magnitude.z = (RwInt32)(fabsf(normal.z) + 0.5f);
        planes->N = (((RwUInt32)magnitude.z & PLANE_COMPONENT_MASK) << 16) |
                    (((RwUInt32)magnitude.y & PLANE_COMPONENT_MASK) << 8) | ((RwUInt32)magnitude.x & PLANE_COMPONENT_MASK) |
                    normalSign(normal.z) | (normalSign(normal.y) >> 1) | (normalSign(normal.x) >> 2);
        planes->w = distance;
        if ((distance < 0.0f ? distance + PLANE_DISTANCE_BIAS : distance) != 0.0f)
            planes->w = -planes->w;
        index += 3;
        ++planes;
    }
}

/* Cache the sector's instanced data and send one packet per nonempty mesh. */
static RwBool WorldSectorInstanceNodeFn(RxPipelineNode *node, const RxPipelineNodeParam *params)
{
    RpWorldSector *sector = params->dataParam;
    RpWorld *world = CURRENT_WORLD;
    RxTriPlane *planes;
    RpMeshHeader *header;
    RwResEntry *entry;
    rxSectorRep *rep;
    rxSectorMesh *mesh;
    RxObjSpace3DVertex *vertices;
    RxVertexIndex *indices;
    RwUInt32 numVertices = sector->numVertices;
    RwUInt32 numMeshes, numTriangles, flags, stride;

    if (!numVertices)
        return TRUE;
    header = sector->mesh;
    numMeshes = header->numMeshes;
    if (!numMeshes)
        return TRUE;
    flags = world->object.flags;
    entry = sector->repEntry;
    stride = VERT_OFFSET(objNormal);
    if (flags & rpWORLDNORMALS)
        stride = VERT_OFFSET(u);
    if (flags & rpWORLDTEXTURED)
        stride = sizeof(RxObjSpace3DVertex);
    if (header->flags & rpMESHHEADERTRISTRIP)
        numTriangles = header->totalIndicesInMesh - 2 * numMeshes;
    else
        numTriangles = header->totalIndicesInMesh / 3;
    if (entry) {
        rep = (rxSectorRep *)(entry + 1);
        if (rep->serial != header->serialNum) {
            RwResourcesFreeResEntry(entry);
            entry = NULL;
        }
    }
    if (!entry) {
        RwUInt32 bytes = sizeof(*rep) + (numMeshes - 1) * sizeof(*mesh) + stride * numVertices +
                        numTriangles * (3 * sizeof(RxVertexIndex) + sizeof(RxTriPlane));
        entry = _rwResourcesAllocateResEntry(sector, &sector->repEntry, bytes, TRUE, NULL);
        rep = (rxSectorRep *)(entry + 1);
        rep->serial = header->serialNum;
        vertices = (RxObjSpace3DVertex *)&rep->meshes[numMeshes];
        planes = (RxTriPlane *)VERT_AT(vertices, numVertices, stride);
        indices = (RxVertexIndex *)(planes + numTriangles);
        instanceVerts(vertices, world, sector, stride);
        instanceMeshes(rep->meshes, header, indices, planes, vertices, stride);
        calcTriPlanes(rep->meshes[0].numIndices / 3, indices, planes, sector->vertices);
    } else
        RwResourcesUseResEntry(entry);

    mesh = rep->meshes;
    while (numMeshes--) {
        if (mesh->numVertices && mesh->numIndices) {
            RxPacket *packet = RxPacketCreate(node);
            RxCluster *verts = RxClusterLockWrite(packet, 0, node);
            RxCluster *index = RxClusterLockWrite(packet, 1, node);
            RxCluster *meshState = RxClusterLockWrite(packet, 2, node);
            RxCluster *renderState = RxClusterLockWrite(packet, 3, node);
            RxCluster *triPlanes = RxClusterLockWrite(packet, 4, node);
            RxMeshStateVector *state;
            RxRenderStateVector *render;
            RpMaterial *material;
            meshState = RxClusterInitializeData(meshState, 1, sizeof(RxMeshStateVector));
            renderState = RxClusterInitializeData(renderState, 1, sizeof(RxRenderStateVector));
            RxClusterSetExternalData(verts, mesh->vertices, mesh->stride, mesh->numVertices);
            RxClusterSetExternalData(index, mesh->indices, sizeof(RxVertexIndex), mesh->numIndices);
            RxClusterSetExternalData(triPlanes, mesh->planes, sizeof(RxTriPlane), mesh->numIndices / 3);
            state = meshState->currentData;
            material = mesh->material;
            state->NumVertices = mesh->numVertices;
            state->SourceObject = material;
            state->NumElements = mesh->numIndices / 3;
            state->PrimType = rwPRIMTYPETRILIST;
            state->DataObject = params->dataParam;
            state->Obj2Cam = CURRENT_CAMERA->viewMatrix;
            state->Obj2World.right.x = state->Obj2World.up.y = state->Obj2World.at.z = 1.0f;
            state->Obj2World.right.y = state->Obj2World.right.z = state->Obj2World.up.x = 0.0f;
            state->Obj2World.up.z = state->Obj2World.at.x = state->Obj2World.at.y = 0.0f;
            state->Obj2World.pos.x = state->Obj2World.pos.y = state->Obj2World.pos.z = 0.0f;
            state->Obj2World.flags |= rwMATRIXINTERNALIDENTITY | rwMATRIXTYPEORTHONORMAL;
            state->SurfaceProperties = *RpMaterialGetSurfaceProperties(material);
            state->Flags = flags;
            state->Texture = RpMaterialGetTexture(material);
            state->MatCol = *RpMaterialGetColor(material);
            state->ClipFlagsOr = state->ClipFlagsAnd = 0;
            state->SourceMesh = mesh->source;
            state->Pipeline = material->pipeline;
            ++meshState->numUsed;
            render = renderState->currentData;
            *render = PIPES->defaultRenderState;
            if ((flags & rpWORLDTEXTURED) && state->Texture) {
                render->AddressModeU = state->Texture->addressingU;
                render->AddressModeV = state->Texture->addressingV;
                render->TextureRaster = state->Texture->raster;
                render->FilterMode = state->Texture->filtering;
            }
            ++renderState->numUsed;
            if (state->MatCol.alpha != 255)
                render->Flags |= rxRENDERSTATEFLAG_VERTEXALPHAENABLE;
            dispatchPacket(node, 0);
        }
        ++mesh;
    }
    return TRUE;
}

/* Return the WorldSectorInstance node definition and its cluster requirements. */
RxNodeDefinition *RxNodeDefinitionGetWorldSectorInstance(void)
{
    static RxClusterRef gNodeClusters[] = {
        {&RxClObjSpace3DVertices, rxCLALLOWABSENT, 0},
        {&RxClIndices, rxCLALLOWABSENT, 0},
        {&RxClMeshState, rxCLALLOWABSENT, 0},
        {&RxClRenderState, rxCLALLOWABSENT, 0},
        {&RxClTriPlanes, rxCLALLOWABSENT, 0}
    };
    static RxClusterValidityReq gNodeReqs[] = {
        rxCLREQ_DONTWANT, rxCLREQ_DONTWANT, rxCLREQ_DONTWANT, rxCLREQ_DONTWANT, rxCLREQ_DONTWANT
    };
    static RxClusterValid gNodeOut1[] = {
        rxCLVALID_VALID, rxCLVALID_VALID, rxCLVALID_VALID, rxCLVALID_VALID, rxCLVALID_VALID
    };
    static RxOutputSpec gNodeOuts[] = {
        {"Output", gNodeOut1, rxCLVALID_INVALID}
    };
    static RxNodeDefinition nodeWorldSectorInstanceCSL = {
        "WorldSectorInstance.csl", {WorldSectorInstanceNodeFn},
        {5, gNodeClusters, gNodeReqs, 1, gNodeOuts},
        0, rxNODEDEFCONST, 0
    };
    return &nodeWorldSectorInstanceCSL;
}
