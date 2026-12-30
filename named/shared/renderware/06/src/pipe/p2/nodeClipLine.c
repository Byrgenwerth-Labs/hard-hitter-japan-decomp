#include "rwprivate.h"

#define IN_CAMERA_VERTICES 0
#define IN_SCREEN_VERTICES 1
#define IN_INDICES         2
#define IN_MESH_STATE      3
#define IN_RENDER_STATE    4
#define OUT_VISIBLE        0
#define OUT_ALL_CLIPPED    1

/* Recheck the remaining clip planes after a pair of cuts. */
static __inline__ RwInt32 lineFlags(RxCluster *camera, RxVertexIndex *ring, RwInt32 first)
{
    return CAM_AT(camera, ring[first])->clipFlags |
           CAM_AT(camera, ring[CLIP_NEXT(first)])->clipFlags;
}

/* Clip one line in depth, then vertically and horizontally. Return the output count. */
static __inline__ RwUInt32 clipLine(RxCluster *camera, RxCluster *screen, RxCluster *indices,
                                    RxRenderStateVector *state, RwInt32 flags,
                                    RxVertexIndex a, RxVertexIndex b, RwBool perspective,
                                    rwClipGenerator *const *generate)
{
    RxVertexIndex ring[CLIP_RING_SIZE], *prim;
    RwInt32 first, end, cursor;

    first = 0;
    end = 2;
    ring[0] = a;
    ring[1] = b;
    prim = indices->currentData;

    if (flags & rwZCLIP)
    {
        if ((flags & rwZLOCLIP) &&
            _rwForOneEdge(camera, screen, ring, &first, &end,
                          rwZLOCLIP, generate[GEN_ZLO]) < 2)
            return 0;
        if ((flags & rwZHICLIP) &&
            _rwForOneEdge(camera, screen, ring, &first, &end,
                          rwZHICLIP, generate[GEN_ZHI]) < 2)
            return 0;
        flags = lineFlags(camera, ring, first);
    }
    if (flags & rwYCLIP)
    {
        if ((flags & rwYLOCLIP) &&
            _rwForOneEdge(camera, screen, ring, &first, &end,
                          rwYLOCLIP, generate[GEN_YLO]) < 2)
            return 0;
        if ((flags & rwYHICLIP) &&
            _rwForOneEdge(camera, screen, ring, &first, &end,
                          rwYHICLIP, generate[GEN_YHI]) < 2)
            return 0;
        flags = lineFlags(camera, ring, first);
    }
    if (flags & rwXCLIP)
    {
        if ((flags & rwXLOCLIP) &&
            _rwForOneEdge(camera, screen, ring, &first, &end,
                          rwXLOCLIP, generate[GEN_XLO]) < 2)
            return 0;
        if ((flags & rwXHICLIP) &&
            _rwForOneEdge(camera, screen, ring, &first, &end,
                          rwXHICLIP, generate[GEN_XHI]) < 2)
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
    prim[0] = ring[first];
    prim[1] = ring[CLIP_NEXT(first)];
    return 1;
}

/* Clip lines in perspective projection and update the packet's geometry counts. */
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
    RwUInt32 stride;
    RxMeshStateVector *mesh;
    RxRenderStateVector *state;
    RwUInt32 i, count;

    state = states && states->data ? states->currentData : &PIPE_GLOBALS->defaultRenderState;
    mesh = meshes->currentData;
    stride = 2 * indices->stride;

    if (mesh->ClipFlagsOr)
    {
        count = mesh->NumElements;
        for (i = 0; i < count; i++)
        {
            RwUInt32 emitted = 0;
            RxVertexIndex *prim = indices->currentData;
            RxVertexIndex a = prim[0], b = prim[1];
            RwUInt32 savedVerts = camera->numUsed;
            RwInt32 flagsA = CAM_AT(camera, a)->clipFlags;
            RwInt32 flagsB = CAM_AT(camera, b)->clipFlags;
            RwInt32 flags = flagsA | flagsB;

            if (!flags)
                emitted = 1;
            else if (!(flagsA & flagsB))
            {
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

                emitted = clipLine(camera, screen, indices, state, flags, a, b,
                                   TRUE, PerspClipFuncs);
            }

            if (!emitted)
            {
                RxVertexIndex *last = (RxVertexIndex *)CLUSTER_AT(indices, 2 * (count - 1));
                prim = indices->currentData;
                count--;
                indices->numUsed -= 2;
                camera->numUsed = screen->numUsed = savedVerts;
                prim[0] = last[0];
                prim[1] = last[1];
                i--;
            }
            else
            {
                indices->currentData = (RwUInt8 *)indices->currentData + stride;
            }
        }
        if (!success)
        {
            _rxPacketDestroy(packet);
            return FALSE;
        }
        mesh->NumElements = indices->numUsed / 2;
        mesh->NumVertices = camera->numUsed;
    }
    if (!mesh->NumElements)
        dispatchPacket(node, OUT_ALL_CLIPPED);
    else
        dispatchPacket(node, OUT_VISIBLE);
    return success;
}

/* Clip lines in parallel projection and update the packet's geometry counts. */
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
    RwUInt32 stride;
    RxMeshStateVector *mesh;
    RxRenderStateVector *state;
    RwUInt32 i, count;

    state = states && states->data ? states->currentData : &PIPE_GLOBALS->defaultRenderState;
    mesh = meshes->currentData;
    stride = 2 * indices->stride;

    if (mesh->ClipFlagsOr)
    {
        count = mesh->NumElements;
        for (i = 0; i < count; i++)
        {
            RwUInt32 emitted = 0;
            RxVertexIndex *prim = indices->currentData;
            RxVertexIndex a = prim[0], b = prim[1];
            RwUInt32 savedVerts = camera->numUsed;
            RwInt32 flagsA = CAM_AT(camera, a)->clipFlags;
            RwInt32 flagsB = CAM_AT(camera, b)->clipFlags;
            RwInt32 flags = flagsA | flagsB;

            if (!flags)
                emitted = 1;
            else if (!(flagsA & flagsB))
            {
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

                emitted = clipLine(camera, screen, indices, state, flags, a, b,
                                   FALSE, ParaClipFuncs);
            }

            if (!emitted)
            {
                RxVertexIndex *last = (RxVertexIndex *)CLUSTER_AT(indices, 2 * (count - 1));
                prim = indices->currentData;
                count--;
                indices->numUsed -= 2;
                camera->numUsed = screen->numUsed = savedVerts;
                prim[0] = last[0];
                prim[1] = last[1];
                i--;
            }
            else
            {
                indices->currentData = (RwUInt8 *)indices->currentData + stride;
            }
        }
        if (!success)
        {
            _rxPacketDestroy(packet);
            return FALSE;
        }
        mesh->NumElements = indices->numUsed / 2;
        mesh->NumVertices = camera->numUsed;
    }
    if (!mesh->NumElements)
        dispatchPacket(node, OUT_ALL_CLIPPED);
    else
        dispatchPacket(node, OUT_VISIBLE);
    return success;
}

/* Refresh viewport and depth constants, then select the line clipper. */
static RwBool LineClipNode(RxPipelineNode *node, const RxPipelineNodeParam *params)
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

/* Describe the ClipLine node and its cluster requirements. */
RxNodeDefinition *RxNodeDefinitionGetClipLine(void)
{
    static RxClusterRef N5clofinterest[] = {
        { &RxClCamSpace3DVertices, rxCLALLOWABSENT, 0 },
        { &RxClScrSpace2DVertices, rxCLALLOWABSENT, 0 },
        { &RxClIndices, rxCLALLOWABSENT, 0 },
        { &RxClMeshState, rxCLALLOWABSENT, 0 },
        { &RxClRenderState, rxCLALLOWABSENT, 0 }
    };
    static RxClusterValidityReq N5inputreqs[] = {
        rxCLREQ_REQUIRED, rxCLREQ_REQUIRED, rxCLREQ_REQUIRED,
        rxCLREQ_REQUIRED, rxCLREQ_OPTIONAL
    };
    static RxClusterValid N5outcl1[] = {
        rxCLVALID_VALID, rxCLVALID_VALID, rxCLVALID_VALID,
        rxCLVALID_VALID, rxCLVALID_NOCHANGE
    };
    static RxClusterValid N5outcl2[] = {
        rxCLVALID_VALID, rxCLVALID_VALID, rxCLVALID_INVALID,
        rxCLVALID_VALID, rxCLVALID_NOCHANGE
    };
    static RwChar _ClipOut[] = "ClipOut";
    static RwChar _ClipAllClipped[] = "ClipAllClipped";
    static RxOutputSpec N5outputs[] = {
        { _ClipOut, N5outcl1, rxCLVALID_NOCHANGE },
        { _ClipAllClipped, N5outcl2, rxCLVALID_NOCHANGE }
    };
    static RwChar _ClipLine_csl[] = "ClipLine.csl";
    static RxNodeDefinition nodeClipLineCSL = {
        _ClipLine_csl, { LineClipNode },
        { 5, N5clofinterest, N5inputreqs, 2, N5outputs },
        0, rxNODEDEFCONST, 0
    };

    return &nodeClipLineCSL;
}
