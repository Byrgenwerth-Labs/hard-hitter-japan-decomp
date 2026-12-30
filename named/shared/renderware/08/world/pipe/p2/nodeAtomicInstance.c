#include "rwprivate.h"

/* Copy positions and normals or interpolate between two active morph targets. */
static void instanceVertPos(RxObjSpace3DVertex *dst, RpAtomic *atomic, RpGeometry *geometry, RwUInt32 stride)
{
    static const RwV3d zeroNormal = {0.0f, 0.0f, 0.0f};
    RpInterpolator *interp = &atomic->interpolator;
    RwInt32 start = interp->startMorphTarget, end = interp->endMorphTarget;
    RwInt32 count = geometry->numVertices;
    if (start >= geometry->numMorphTargets || end >= geometry->numMorphTargets)
        start = end = 0;
    if (start == end) {
        RpMorphTarget *target = &geometry->morphTarget[end];
        RwV3d *pos = target->verts;
        if (geometry->object.flags & rpGEOMETRYNORMALS) {
            RwV3d *normal = target->normals;
            while (count--) {
                dst->objVertex = *pos++;
                dst->objNormal = *normal++;
                NEXT_VERT(dst, stride);
            }
        } else {
            while (count--) {
                dst->objVertex = *pos++;
                dst->objNormal = zeroNormal;
                NEXT_VERT(dst, stride);
            }
        }
    } else {
        RpMorphTarget *from = &geometry->morphTarget[start], *to = &geometry->morphTarget[end];
        RwV3d *a = from->verts, *b = to->verts;
        RwReal factor = interp->recipTime * interp->position;
        if (geometry->object.flags & rpGEOMETRYNORMALS) {
            RwV3d *na = from->normals, *nb = to->normals;
            while (count--) {
                RwV3d value;
                LERP_VECTOR(value, *a, *b, factor);
                dst->objVertex = value;
                LERP_VECTOR(value, *na, *nb, factor);
                dst->objNormal = value;
                ++a;
                ++b;
                ++na;
                ++nb;
                NEXT_VERT(dst, stride);
            }
        } else {
            while (count--) {
                RwV3d value;
                LERP_VECTOR(value, *a, *b, factor);
                dst->objVertex = value;
                dst->objNormal = zeroNormal;
                ++a;
                ++b;
                NEXT_VERT(dst, stride);
            }
        }
    }
}

/* Convert meshes to local triangle lists, dropping degenerate strip triangles. */
static void instanceMeshes(rxAtomicMesh *out, RpMeshHeader *header, RxVertexIndex *indices,
                           RxObjSpace3DVertex *vertices, RwUInt32 stride)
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
            out->vertices = VERT_AT(vertices, first, stride);
            out->numVertices = last - first + 1;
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
        }
        ++out;
        ++mesh;
    }
}

/* Rebuild all vertex attributes and local index ranges after a full lock. */
static __inline__ void instanceAtomic(rxAtomicMesh *meshes, RpMeshHeader *header, RxVertexIndex *indices,
                                     RxObjSpace3DVertex *vertices, RwUInt32 stride,
                                     RpAtomic *atomic, RpGeometry *geometry)
{
    static const RwRGBA opaqueBlack = {0, 0, 0, 255};
    RwUInt32 flags = geometry->object.flags;
    RxObjSpace3DVertex *dst;
    RwUInt32 count;
    if (flags & rpGEOMETRYTEXTURED) {
        RwTexCoords *uv = RpGeometryGetVertexTexCoords(geometry);
        dst = vertices;
        count = geometry->numVertices;
        while (count--) {
            dst->u = uv->u;
            dst->v = uv->v;
            ++uv;
            NEXT_VERT(dst, stride);
        }
    }
    dst = vertices;
    count = geometry->numVertices;
    if (flags & rpGEOMETRYPRELIT) {
        RwRGBA *colors = geometry->preLitLum;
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
    instanceVertPos(vertices, atomic, geometry, stride);
    instanceMeshes(meshes, header, indices, vertices, stride);
}

/* Cache the atomic's instanced data and send one packet per nonempty mesh. */
static RwBool AtomicInstanceNode(RxPipelineNode *node, const RxPipelineNodeParam *params)
{
    RpAtomic *atomic = params->dataParam;
    RpGeometry *geometry = atomic->geometry;
    RpInterpolator *interp;
    void *owner;
    RwResEntry **slot;
    RpMeshHeader *header;
    RwResEntry *entry;
    rxAtomicRep *rep;
    rxAtomicMesh *mesh;
    RxObjSpace3DVertex *vertices;
    RxVertexIndex *indices;
    RwUInt32 numVertices = geometry->numVertices;
    RwUInt32 numMeshes, numTriangles, flags, stride;

    if (!numVertices)
        return TRUE;
    header = geometry->mesh;
    numMeshes = header->numMeshes;
    if (!numMeshes)
        return TRUE;
    flags = geometry->object.flags;
    if (RpGeometryGetNumMorphTargets(geometry) != 1) {
        owner = atomic;
        slot = &atomic->repEntry;
    } else {
        owner = geometry;
        slot = &geometry->repEntry;
    }
    interp = &atomic->interpolator;
    entry = *slot;
    stride = VERT_OFFSET(objNormal);
    if (flags & rpGEOMETRYNORMALS)
        stride = VERT_OFFSET(u);
    if (flags & rpGEOMETRYTEXTURED)
        stride = sizeof(RxObjSpace3DVertex);
    if (header->flags & rpMESHHEADERTRISTRIP)
        numTriangles = header->totalIndicesInMesh - 2 * numMeshes;
    else
        numTriangles = header->totalIndicesInMesh / 3;
    if (entry) {
        rep = (rxAtomicRep *)(entry + 1);
        vertices = (RxObjSpace3DVertex *)&rep->meshes[numMeshes];
        indices = (RxVertexIndex *)VERT_AT(vertices, numVertices, stride);
        if (rep->serial != header->serialNum) {
            RwResourcesFreeResEntry(entry);
            entry = NULL;
        }
    }
    if (!entry) {
        RwUInt32 bytes = sizeof(*rep) + (numMeshes - 1) * sizeof(*mesh) + stride * numVertices +
                        numTriangles * (3 * sizeof(RxVertexIndex));
        entry = _rwResourcesAllocateResEntry(owner, slot, bytes, TRUE, NULL);
        rep = (rxAtomicRep *)(entry + 1);
        rep->serial = header->serialNum;
        vertices = (RxObjSpace3DVertex *)&rep->meshes[numMeshes];
        indices = (RxVertexIndex *)VERT_AT(vertices, numVertices, stride);
        instanceAtomic(rep->meshes, header, indices, vertices, stride, atomic, geometry);
        geometry->lockedSinceLastInst = 0;
    } else {
        RwUInt32 dirty = geometry->lockedSinceLastInst;
        RwResourcesUseResEntry(entry);
        if (interp->flags & rpINTERPOLATORDIRTYINSTANCE) {
            dirty |= rpGEOMETRYLOCKVERTICES | rpGEOMETRYLOCKNORMALS;
            interp->flags &= ~rpINTERPOLATORDIRTYINSTANCE;
        }
        switch (dirty) {
        case 0:
            break;
        case rpGEOMETRYLOCKVERTICES:
        case rpGEOMETRYLOCKNORMALS:
        case rpGEOMETRYLOCKVERTICES | rpGEOMETRYLOCKNORMALS:
            instanceVertPos(vertices, atomic, geometry, stride);
            break;
        default:
            instanceAtomic(rep->meshes, header, indices, vertices, stride, atomic, geometry);
            break;
        }
        geometry->lockedSinceLastInst = 0;
    }

    mesh = rep->meshes;
    while (numMeshes--) {
        if (mesh->numVertices && mesh->numIndices) {
            RxPacket *packet = RxPacketCreate(node);
            RxCluster *verts = RxClusterLockWrite(packet, 0, node);
            RxCluster *index = RxClusterLockWrite(packet, 1, node);
            RxCluster *meshState = RxClusterLockWrite(packet, 2, node);
            RxCluster *renderState = RxClusterLockWrite(packet, 3, node);
            RxMeshStateVector *state;
            RxRenderStateVector *render;
            RpMaterial *material;
            meshState = RxClusterInitializeData(meshState, 1, sizeof(RxMeshStateVector));
            renderState = RxClusterInitializeData(renderState, 1, sizeof(RxRenderStateVector));
            RxClusterSetExternalData(verts, mesh->vertices, mesh->stride, mesh->numVertices);
            RxClusterSetExternalData(index, mesh->indices, sizeof(RxVertexIndex), mesh->numIndices);
            state = meshState->currentData;
            material = mesh->material;
            state->NumVertices = mesh->numVertices;
            state->SourceObject = material;
            state->NumElements = mesh->numIndices / 3;
            state->PrimType = rwPRIMTYPETRILIST;
            state->DataObject = params->dataParam;
            state->Obj2Cam = *RwFrameGetLTM(atomic->object.object.parent);
            RwMatrixTransform(&state->Obj2Cam, &CURRENT_CAMERA->viewMatrix, rwCOMBINEPOSTCONCAT);
            state->Obj2World = *RwFrameGetLTM(atomic->object.object.parent);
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
            if ((flags & rpGEOMETRYTEXTURED) && state->Texture) {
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

/* Return the AtomicInstance node definition and its cluster requirements. */
RxNodeDefinition *RxNodeDefinitionGetAtomicInstance(void)
{
    static RxClusterRef N1clofinterest[] = {
        {&RxClObjSpace3DVertices, rxCLALLOWABSENT, 0},
        {&RxClIndices, rxCLALLOWABSENT, 0},
        {&RxClMeshState, rxCLALLOWABSENT, 0},
        {&RxClRenderState, rxCLALLOWABSENT, 0}
    };
    static RxClusterValidityReq N1inputreqs[] = {
        rxCLREQ_DONTWANT, rxCLREQ_DONTWANT, rxCLREQ_DONTWANT, rxCLREQ_DONTWANT
    };
    static RxClusterValid N1outcl1[] = {
        rxCLVALID_VALID, rxCLVALID_VALID, rxCLVALID_VALID, rxCLVALID_VALID
    };
    static RxOutputSpec N1outputs[] = {
        {"AtomicInstanceOut", N1outcl1, rxCLVALID_NOCHANGE}
    };
    static RxNodeDefinition nodeAtomicInstanceCSL = {
        "AtomicInstance.csl", {AtomicInstanceNode},
        {4, N1clofinterest, N1inputreqs, 1, N1outputs},
        0, rxNODEDEFCONST, 0
    };
    return &nodeAtomicInstanceCSL;
}
