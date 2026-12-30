#include "rwprivate.h"

#define IN_CAMERA_VERTICES 0
#define IN_SCREEN_VERTICES 1
#define IN_INDICES         2
#define IN_MESH_STATE      3
#define IN_RENDER_STATE    4
#define IN_INTERPOLANTS    5
#define OUT_VISIBLE        0
#define OUT_ALL_CLIPPED    1

/* Recheck the remaining clip planes after a pair of cuts. */
static __inline__ RwInt32 polygonFlags(RxCluster *camera, RxVertexIndex *ring, RwInt32 first, RwInt32 end)
{
    RwInt32 flags = CAM_AT(camera, ring[first])->clipFlags;
    RwInt32 i = CLIP_NEXT(first);
    do
    {
        flags |= CAM_AT(camera, ring[i])->clipFlags;
        i = CLIP_NEXT(i);
    } while (i != end);
    return flags;
}

/* Clip one triangle in depth, then vertically and horizontally. Return the output count. */
static __inline__ RwUInt32 clipTriangle(RxCluster *camera, RxCluster *screen, RxCluster *indices,
                                       RxCluster *interpolants, RwUInt32 stride,
                                       RxRenderStateVector *state, RwInt32 flags,
                                       RxVertexIndex a, RxVertexIndex b, RxVertexIndex c,
                                       RwBool perspective,
                                       rwClipGenerator *const *generate)
{
    RxVertexIndex ring[CLIP_RING_SIZE], *prim, center;
    RwInt32 first, end, cursor;
    RwUInt32 emitted;

    first = 0;
    end = 3;
    ring[0] = a;
    ring[1] = b;
    ring[2] = c;
    prim = indices->currentData;

    if (flags & rwZCLIP)
    {
        if ((flags & rwZLOCLIP) &&
            _rwForAllEdges(camera, screen, interpolants, ring, &first, &end,
                           rwZLOCLIP, generate[GEN_ZLO]) < 3)
            return 0;
        if ((flags & rwZHICLIP) &&
            _rwForAllEdges(camera, screen, interpolants, ring, &first, &end,
                           rwZHICLIP, generate[GEN_ZHI]) < 3)
            return 0;
        flags = polygonFlags(camera, ring, first, end);
    }
    if (flags & rwYCLIP)
    {
        if ((flags & rwYLOCLIP) &&
            _rwForAllEdges(camera, screen, interpolants, ring, &first, &end,
                           rwYLOCLIP, generate[GEN_YLO]) < 3)
            return 0;
        if ((flags & rwYHICLIP) &&
            _rwForAllEdges(camera, screen, interpolants, ring, &first, &end,
                           rwYHICLIP, generate[GEN_YHI]) < 3)
            return 0;
        flags = polygonFlags(camera, ring, first, end);
    }
    if (flags & rwXCLIP)
    {
        if ((flags & rwXLOCLIP) &&
            _rwForAllEdges(camera, screen, interpolants, ring, &first, &end,
                           rwXLOCLIP, generate[GEN_XLO]) < 3)
            return 0;
        if ((flags & rwXHICLIP) &&
            _rwForAllEdges(camera, screen, interpolants, ring, &first, &end,
                           rwXHICLIP, generate[GEN_XHI]) < 3)
            return 0;
    }

    cursor = first;
    do
    {
        RxVertexIndex index = ring[cursor];
        RxCamSpace3DVertex *vertex = CAM_AT(camera, index);
        if (vertex->clipFlags & rwCLIPMASK)
            projectClipped(vertex, SCR_AT(screen, index), perspective);
        cursor = CLIP_NEXT(cursor);
    } while (cursor != end);

    if (!(state->ShadeMode & rwSHADEMODEGOURAUD))
    {
        while (ring[first] != a)
        {
            ring[end] = ring[first];
            first = CLIP_NEXT(first);
            end = CLIP_NEXT(end);
        }
    }
    emitted = 1;
    center = ring[first];
    prim[0] = center;
    prim[1] = ring[CLIP_NEXT(first)];
    cursor = (first + 2) & (CLIP_RING_SIZE - 1);
    prim[2] = ring[cursor];

    /* Keep the first triangle in place and append the rest of the fan. */
    indices->currentData = CLUSTER_AT(indices, indices->numUsed - 3);
    while (CLIP_NEXT(cursor) != end)
    {
        RxVertexIndex *extra;
        indices->currentData = (RwUInt8 *)indices->currentData + 3 * stride;
        extra = indices->currentData;
        extra[0] = center;
        extra[1] = ring[cursor];
        cursor = CLIP_NEXT(cursor);
        extra[2] = ring[cursor];
        emitted++;
    }
    indices->currentData = prim;
    return emitted;
}

/* Clip triangles in perspective projection and update the packet's geometry counts. */
static RwBool PerspectiveClipProcessPacket(RxPipelineNode *node, RxPacket *packet)
{
    static rwClipGenerator *const PerspClipFuncs[CLIP_PLANES] = {
        _rwGeneratePerspClippedVertexZLO,
        _rwGeneratePerspClippedVertexZHI,
        _rwGeneratePerspClippedVertexYLO,
        _rwGeneratePerspClippedVertexYHI,
        _rwGeneratePerspClippedVertexXLO,
        _rwGeneratePerspClippedVertexXHI
    };
    RwBool success = TRUE;
    RxCluster *camera = RxClusterLockWrite(packet, IN_CAMERA_VERTICES, node);
    RxCluster *screen = RxClusterLockWrite(packet, IN_SCREEN_VERTICES, node);
    RxCluster *indices = RxClusterLockWrite(packet, IN_INDICES, node);
    RxCluster *meshes = RxClusterLockWrite(packet, IN_MESH_STATE, node);
    RxCluster *states = readCluster(packet, IN_RENDER_STATE);
    RxCluster *interpolants;
    RwUInt32 stride;
    RxMeshStateVector *mesh;
    RxRenderStateVector *state;
    RwUInt32 i, count;

    state = states && states->data ? states->currentData : &PIPE_GLOBALS->defaultRenderState;
    interpolants = RxClusterLockWrite(packet, IN_INTERPOLANTS, node);
    mesh = meshes->currentData;
    stride = indices->stride;

    if (interpolants)
    {
        interpolants->numUsed = 0;
        interpolants->stride = sizeof(RxInterp);
    }
    if (mesh->ClipFlagsOr)
    {
        count = mesh->NumElements;
        for (i = 0; i < count; i++)
        {
            RwUInt32 emitted = 0;
            RxVertexIndex *prim = indices->currentData;
            RxVertexIndex a = prim[0], b = prim[1], c = prim[2];
            RwUInt32 savedVerts = camera->numUsed;
            RwInt32 flagsA = CAM_AT(camera, a)->clipFlags;
            RwInt32 flagsB = CAM_AT(camera, b)->clipFlags;
            RwInt32 flagsC = CAM_AT(camera, c)->clipFlags;
            RwInt32 flags = flagsA | flagsB | flagsC;

            if (!flags)
                emitted = 1;
            else if (!(flagsA & flagsB & flagsC))
            {
                if (indices->numAlloced < indices->numUsed + CLIP_EXTRA_INDICES)
                {
                    success = RxClusterResizeData(indices, indices->numAlloced + (count - i) +
                                                  CLIP_EXTRA_INDICES) != NULL;
                    if (!success)
                        break;
                    indices->currentData = CLUSTER_AT(indices, i * 3);
                }
                if (camera->numAlloced < camera->numUsed + CLIP_EXTRA_VERTS)
                {
                    success = RxClusterResizeData(camera, camera->numAlloced + (count - i) +
                                                 CLIP_EXTRA_VERTS) != NULL;
                    if (!success)
                        break;
                }
                if (screen->numAlloced < screen->numUsed + CLIP_EXTRA_VERTS)
                {
                    success = RxClusterResizeData(screen, screen->numAlloced + (count - i) +
                                                 CLIP_EXTRA_VERTS) != NULL;
                    if (!success)
                        break;
                }
                if (interpolants && interpolants->numAlloced < interpolants->numUsed + CLIP_EXTRA_VERTS)
                {
                    RwUInt32 capacity = interpolants->numAlloced + (count - i) + CLIP_EXTRA_VERTS;
                    RxCluster *resized;
                    if (!interpolants->numAlloced)
                        resized = RxClusterInitializeData(interpolants, capacity, sizeof(RxInterp));
                    else
                        resized = RxClusterResizeData(interpolants, capacity);
                    if (!resized)
                    {
                        success = FALSE;
                        break;
                    }
                    interpolants->currentData = CLUSTER_AT(interpolants, interpolants->numUsed);
                }

                emitted = clipTriangle(camera, screen, indices, interpolants, stride,
                                       state, flags, a, b, c, TRUE, PerspClipFuncs);
            }

            if (!emitted)
            {
                RwUInt32 added = camera->numUsed - savedVerts;
                RxVertexIndex *last = (RxVertexIndex *)CLUSTER_AT(indices, 3 * (count - 1));
                RxVertexIndex *tail = (RxVertexIndex *)CLUSTER_AT(indices, indices->numUsed - 3);
                prim = indices->currentData;
                count--;
                indices->numUsed -= 3;
                camera->numUsed = screen->numUsed = savedVerts;
                prim[0] = last[0];
                prim[1] = last[1];
                prim[2] = last[2];
                last[0] = tail[0];
                last[1] = tail[1];
                last[2] = tail[2];
                if (interpolants)
                {
                    interpolants->numUsed -= added;
                    while (added--)
                        interpolants->currentData = (RwUInt8 *)interpolants->currentData - interpolants->stride;
                }
                i--;
            }
            else
            {
                indices->numUsed += (emitted - 1) * 3;
                indices->currentData = (RwUInt8 *)indices->currentData + 3 * stride;
            }
        }
        if (!success)
        {
            _rxPacketDestroy(packet);
            return FALSE;
        }
        mesh->NumElements = indices->numUsed / 3;
        mesh->NumVertices = camera->numUsed;
    }
    if (!mesh->NumElements)
        dispatchPacket(node, OUT_ALL_CLIPPED);
    else
        dispatchPacket(node, OUT_VISIBLE);
    return success;
}

/* Clip triangles in parallel projection and update the packet's geometry counts. */
static RwBool ParallelClipProcessPacket(RxPipelineNode *node, RxPacket *packet)
{
    static rwClipGenerator *const ParaClipFuncs[CLIP_PLANES] = {
        _rwGenerateParallelZLOClippedVertex,
        _rwGenerateParallelZHIClippedVertex,
        _rwGenerateParallelYLOClippedVertex,
        _rwGenerateParallelYHIClippedVertex,
        _rwGenerateParallelXLOClippedVertex,
        _rwGenerateParallelXHIClippedVertex
    };
    RwBool success = TRUE;
    RxCluster *camera = RxClusterLockWrite(packet, IN_CAMERA_VERTICES, node);
    RxCluster *screen = RxClusterLockWrite(packet, IN_SCREEN_VERTICES, node);
    RxCluster *indices = RxClusterLockWrite(packet, IN_INDICES, node);
    RxCluster *meshes = RxClusterLockWrite(packet, IN_MESH_STATE, node);
    RxCluster *states = readCluster(packet, IN_RENDER_STATE);
    RxCluster *interpolants;
    RwUInt32 stride;
    RxMeshStateVector *mesh;
    RxRenderStateVector *state;
    RwUInt32 i, count;

    state = states && states->data ? states->currentData : &PIPE_GLOBALS->defaultRenderState;
    interpolants = RxClusterLockWrite(packet, IN_INTERPOLANTS, node);
    mesh = meshes->currentData;
    stride = indices->stride;

    if (interpolants)
    {
        interpolants->numUsed = 0;
        interpolants->stride = sizeof(RxInterp);
    }
    if (mesh->ClipFlagsOr)
    {
        count = mesh->NumElements;
        for (i = 0; i < count; i++)
        {
            RwUInt32 emitted = 0;
            RxVertexIndex *prim = indices->currentData;
            RxVertexIndex a = prim[0], b = prim[1], c = prim[2];
            RwUInt32 savedVerts = camera->numUsed;
            RwInt32 flagsA = CAM_AT(camera, a)->clipFlags;
            RwInt32 flagsB = CAM_AT(camera, b)->clipFlags;
            RwInt32 flagsC = CAM_AT(camera, c)->clipFlags;
            RwInt32 flags = flagsA | flagsB | flagsC;

            if (!flags)
                emitted = 1;
            else if (!(flagsA & flagsB & flagsC))
            {
                if (indices->numAlloced < indices->numUsed + CLIP_EXTRA_INDICES)
                {
                    success = RxClusterResizeData(indices, indices->numAlloced + (count - i) +
                                                  CLIP_EXTRA_INDICES) != NULL;
                    if (!success)
                        break;
                    indices->currentData = CLUSTER_AT(indices, i * 3);
                }
                if (camera->numAlloced < camera->numUsed + CLIP_EXTRA_VERTS)
                {
                    success = RxClusterResizeData(camera, camera->numAlloced + (count - i) +
                                                 CLIP_EXTRA_VERTS) != NULL;
                    if (!success)
                        break;
                }
                if (screen->numAlloced < screen->numUsed + CLIP_EXTRA_VERTS)
                {
                    success = RxClusterResizeData(screen, screen->numAlloced + (count - i) +
                                                 CLIP_EXTRA_VERTS) != NULL;
                    if (!success)
                        break;
                }
                if (interpolants && interpolants->numAlloced < interpolants->numUsed + CLIP_EXTRA_VERTS)
                {
                    RwUInt32 capacity = interpolants->numAlloced + (count - i) + CLIP_EXTRA_VERTS;
                    RxCluster *resized;
                    if (!interpolants->numAlloced)
                        resized = RxClusterInitializeData(interpolants, capacity, sizeof(RxInterp));
                    else
                        resized = RxClusterResizeData(interpolants, capacity);
                    if (!resized)
                    {
                        success = FALSE;
                        break;
                    }
                    interpolants->currentData = CLUSTER_AT(interpolants, interpolants->numUsed);
                }

                emitted = clipTriangle(camera, screen, indices, interpolants, stride,
                                       state, flags, a, b, c, FALSE, ParaClipFuncs);
            }

            if (!emitted)
            {
                RwUInt32 added = camera->numUsed - savedVerts;
                RxVertexIndex *last = (RxVertexIndex *)CLUSTER_AT(indices, 3 * (count - 1));
                RxVertexIndex *tail = (RxVertexIndex *)CLUSTER_AT(indices, indices->numUsed - 3);
                prim = indices->currentData;
                count--;
                indices->numUsed -= 3;
                camera->numUsed = screen->numUsed = savedVerts;
                prim[0] = last[0];
                prim[1] = last[1];
                prim[2] = last[2];
                last[0] = tail[0];
                last[1] = tail[1];
                last[2] = tail[2];
                if (interpolants)
                {
                    interpolants->numUsed -= added;
                    while (added--)
                        interpolants->currentData = (RwUInt8 *)interpolants->currentData - interpolants->stride;
                }
                i--;
            }
            else
            {
                indices->numUsed += (emitted - 1) * 3;
                indices->currentData = (RwUInt8 *)indices->currentData + 3 * stride;
            }
        }
        if (!success)
        {
            _rxPacketDestroy(packet);
            return FALSE;
        }
        mesh->NumElements = indices->numUsed / 3;
        mesh->NumVertices = camera->numUsed;
    }
    if (!mesh->NumElements)
        dispatchPacket(node, OUT_ALL_CLIPPED);
    else
        dispatchPacket(node, OUT_VISIBLE);
    return success;
}

/* Refresh viewport and depth constants, then select the triangle clipper. */
static RwBool TriangleClipNode(RxPipelineNode *node, const RxPipelineNodeParam *params)
{
    static RwBool (*ClipFunc[2])(RxPipelineNode *, RxPacket *) = {
        ParallelClipProcessPacket, PerspectiveClipProcessPacket
    };
    RwCamera *camera = CAMERA;
    RwRaster *raster = RwCameraGetRaster(camera);
    RwBool perspective = camera->projectionType == rwPERSPECTIVE;
    RwBool (*clip)(RxPipelineNode *, RxPacket *) = ClipFunc[perspective];

    setClipInfo(camera, raster);
    return clip(node, receivePacket());
}

/* Describe the ClipTriangle node and its cluster requirements. */
RxNodeDefinition *RxNodeDefinitionGetClipTriangle(void)
{
    static RxClusterRef N5clofinterest[] = {
        { &RxClCamSpace3DVertices, rxCLALLOWABSENT, 0 },
        { &RxClScrSpace2DVertices, rxCLALLOWABSENT, 0 },
        { &RxClIndices, rxCLALLOWABSENT, 0 },
        { &RxClMeshState, rxCLALLOWABSENT, 0 },
        { &RxClRenderState, rxCLALLOWABSENT, 0 },
        { &RxClInterpolants, rxCLALLOWABSENT, 0 }
    };
    static RxClusterValidityReq N5inputreqs[] = {
        rxCLREQ_REQUIRED, rxCLREQ_REQUIRED, rxCLREQ_REQUIRED,
        rxCLREQ_REQUIRED, rxCLREQ_OPTIONAL, rxCLREQ_DONTWANT
    };
    static RxClusterValid N5outcl1[] = {
        rxCLVALID_VALID, rxCLVALID_VALID, rxCLVALID_VALID,
        rxCLVALID_VALID, rxCLVALID_NOCHANGE, rxCLVALID_VALID
    };
    static RxClusterValid N5outcl2[] = {
        rxCLVALID_VALID, rxCLVALID_VALID, rxCLVALID_INVALID,
        rxCLVALID_VALID, rxCLVALID_NOCHANGE, rxCLVALID_INVALID
    };
    static RwChar _ClipOut[] = "ClipOut";
    static RwChar _ClipAllClipped[] = "ClipAllClipped";
    static RxOutputSpec N5outputs[] = {
        { _ClipOut, N5outcl1, rxCLVALID_NOCHANGE },
        { _ClipAllClipped, N5outcl2, rxCLVALID_NOCHANGE }
    };
    static RwChar _ClipTriangle_csl[] = "ClipTriangle.csl";
    static RxNodeDefinition nodeClipTriangleCSL = {
        _ClipTriangle_csl, { TriangleClipNode },
        { 6, N5clofinterest, N5inputreqs, 2, N5outputs },
        0, rxNODEDEFCONST, 0
    };

    return &nodeClipTriangleCSL;
}
