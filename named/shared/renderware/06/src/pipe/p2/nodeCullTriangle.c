#include "rwprivate.h"

#define IN_CAMERA_VERTICES 0
#define IN_SCREEN_VERTICES 1
#define IN_INDICES         2
#define IN_MESH_STATE      3
#define OUT_VISIBLE        0
#define OUT_ALL_CULLED     1

/* Cull back faces in the camera XY plane, filling holes from the end. */
static RwBool ParallelCullProcessPacket(RxPipelineNode *node, RxPacket *packet)
{
    RxCluster *camera = readCluster(packet, IN_CAMERA_VERTICES);
    RxCluster *indices, *meshes;
    RxMeshStateVector *mesh;
    RwV2d edge1, edge2;
    RwSplitBits area;
    RwUInt32 i, stride;

    readCluster(packet, IN_SCREEN_VERTICES);
    indices = RxClusterLockWrite(packet, IN_INDICES, node);
    meshes = RxClusterLockWrite(packet, IN_MESH_STATE, node);
    mesh = meshes->currentData;
    stride = indices->stride;
    for (i = 0; i < mesh->NumElements; i++)
    {
        RxVertexIndex *tri = indices->currentData;
        RxCamSpace3DVertex *a = CAM_AT(camera, tri[0]);
        RxCamSpace3DVertex *b = CAM_AT(camera, tri[1]);
        RxCamSpace3DVertex *c = CAM_AT(camera, tri[2]);

        edge1.x = a->cameraVertex.x - b->cameraVertex.x;
        edge1.y = a->cameraVertex.y - b->cameraVertex.y;
        edge2.x = c->cameraVertex.x - b->cameraVertex.x;
        edge2.y = c->cameraVertex.y - b->cameraVertex.y;
        area.nReal = edge1.x * edge2.y - edge1.y * edge2.x;
        if (area.nInt < 0)
        {
            RwUInt32 numIndices = mesh->NumElements * 3;
            RxVertexIndex *last = (RxVertexIndex *)indices->data + (numIndices - 3);
            mesh->NumElements--;
            tri[0] = *last++;
            tri[1] = *last++;
            tri[2] = *last;
            i--;
        }
        else
            indices->currentData = (RwUInt8 *)tri + 3 * stride;
    }
    if (mesh->NumElements < indices->numUsed * 3)
        indices->numUsed = mesh->NumElements * 3;
    if (!mesh->NumElements)
        dispatchPacket(node, OUT_ALL_CULLED);
    else
        dispatchPacket(node, OUT_VISIBLE);
    return TRUE;
}

#define SUBTRACT(out, a, b) do { \
    (out)->x = (a)->x - (b)->x; \
    (out)->y = (a)->y - (b)->y; \
    (out)->z = (a)->z - (b)->z; \
} while (0)

#define CROSS_PRODUCT(out, a, b) do { \
    (out)->x = (a)->y * (b)->z - (a)->z * (b)->y; \
    (out)->y = (a)->z * (b)->x - (a)->x * (b)->z; \
    (out)->z = (a)->x * (b)->y - (a)->y * (b)->x; \
} while (0)

#define DOT_PRODUCT(a, b) \
    ((a)->x * (b)->x + (a)->y * (b)->y + (a)->z * (b)->z)

/* Test projected winding, using the camera-space normal for clipped triangles. */
static RwBool PerspectiveCullProcessPacket(RxPipelineNode *node, RxPacket *packet)
{
    RxCluster *camera = readCluster(packet, IN_CAMERA_VERTICES);
    RxCluster *screen = readCluster(packet, IN_SCREEN_VERTICES);
    RxCluster *indices = RxClusterLockWrite(packet, IN_INDICES, node);
    RxCluster *meshes = RxClusterLockWrite(packet, IN_MESH_STATE, node);
    RxMeshStateVector *mesh = meshes->currentData;
    RwUInt32 stride = indices->stride;
    RxVertexIndex *tri;
    RxVertexIndex ia, ib, ic;
    RxScrSpace2DVertex *a, *b, *c;
    RxCamSpace3DVertex *v1, *v2, *v3;
    RwV3d edge1, edge2, normal;
    RwSplitBits area;
    RwUInt32 i;

    if (!mesh->ClipFlagsOr)
    {
        for (i = 0; i < mesh->NumElements; i++)
        {
            tri = indices->currentData;
            ia = tri[0];
            ib = tri[1];
            ic = tri[2];
            a = SCR_AT(screen, ia);
            b = SCR_AT(screen, ib);
            c = SCR_AT(screen, ic);
            edge1.x = a->u.els.scrVertex.x - b->u.els.scrVertex.x;
            edge1.y = a->u.els.scrVertex.y - b->u.els.scrVertex.y;
            edge2.x = c->u.els.scrVertex.x - b->u.els.scrVertex.x;
            edge2.y = c->u.els.scrVertex.y - b->u.els.scrVertex.y;
            area.nReal = edge1.x * edge2.y - edge1.y * edge2.x;
            if (area.nInt <= 0)
            {
                RwUInt32 numIndices = mesh->NumElements * 3;
                RxVertexIndex *last = (RxVertexIndex *)indices->data + (numIndices - 3);
                mesh->NumElements--;
                tri[0] = *last++;
                tri[1] = *last++;
                tri[2] = *last;
                i--;
            }
            else
                indices->currentData = (RwUInt8 *)tri + 3 * stride;
        }
    }
    else
    {
        for (i = 0; i < mesh->NumElements; i++)
        {
            tri = indices->currentData;
            ia = tri[0];
            ib = tri[1];
            ic = tri[2];
            v1 = CAM_AT(camera, ia);
            v2 = CAM_AT(camera, ib);
            v3 = CAM_AT(camera, ic);

            if (!(v1->clipFlags & v2->clipFlags & v3->clipFlags))
            {
                if (v1->clipFlags | v2->clipFlags | v3->clipFlags)
                {
                    SUBTRACT(&edge1, &v1->cameraVertex, &v2->cameraVertex);
                    SUBTRACT(&edge2, &v3->cameraVertex, &v2->cameraVertex);
                    CROSS_PRODUCT(&normal, &edge1, &edge2);
                    area.nReal = DOT_PRODUCT(&normal, &v1->cameraVertex);
                }
                else
                {
                    a = SCR_AT(screen, ia);
                    b = SCR_AT(screen, ib);
                    c = SCR_AT(screen, ic);
                    edge1.x = a->u.els.scrVertex.x - b->u.els.scrVertex.x;
                    edge1.y = a->u.els.scrVertex.y - b->u.els.scrVertex.y;
                    edge2.x = c->u.els.scrVertex.x - b->u.els.scrVertex.x;
                    edge2.y = c->u.els.scrVertex.y - b->u.els.scrVertex.y;
                    area.nReal = edge1.x * edge2.y - edge1.y * edge2.x;
                }
                if (area.nInt > 0)
                {
                    indices->currentData = (RwUInt8 *)tri + 3 * stride;
                    continue;
                }
            }
            {
                RwUInt32 numIndices = mesh->NumElements * 3;
                RxVertexIndex *last = (RxVertexIndex *)indices->data + (numIndices - 3);
                mesh->NumElements--;
                tri[0] = *last++;
                tri[1] = *last++;
                tri[2] = *last;
                i--;
            }
        }
    }
    if (mesh->NumElements < indices->numUsed * 3)
        indices->numUsed = mesh->NumElements * 3;
    if (!mesh->NumElements)
        dispatchPacket(node, OUT_ALL_CULLED);
    else
        dispatchPacket(node, OUT_VISIBLE);
    return TRUE;
}

static RwBool _CullTriangleNode(RxPipelineNode *node, const RxPipelineNodeParam *params);

/* Describe the CullTriangle node and its cluster requirements. */
RxNodeDefinition *RxNodeDefinitionGetCullTriangle(void)
{
    static RxClusterRef N1clofinterest[] = {
        { &RxClCamSpace3DVertices, rxCLALLOWABSENT, 0 },
        { &RxClScrSpace2DVertices, rxCLALLOWABSENT, 0 },
        { &RxClIndices, rxCLALLOWABSENT, 0 },
        { &RxClMeshState, rxCLALLOWABSENT, 0 }
    };
    static RxClusterValidityReq N1inputreqs[] = {
        rxCLREQ_REQUIRED, rxCLREQ_REQUIRED, rxCLREQ_REQUIRED,
        rxCLREQ_REQUIRED
    };
    static RxClusterValid N1outcl1[] = {
        rxCLVALID_NOCHANGE, rxCLVALID_NOCHANGE, rxCLVALID_VALID,
        rxCLVALID_VALID
    };
    static RxClusterValid N1outcl2[] = {
        rxCLVALID_NOCHANGE, rxCLVALID_NOCHANGE, rxCLVALID_INVALID,
        rxCLVALID_VALID
    };
    static RwChar _CullTriangleOut[] = "CullTriangleOut";
    static RwChar _CullTriangleAllCulled[] = "CullTriangleAllCulled";
    static RxOutputSpec N1outputs[] = {
        { _CullTriangleOut, N1outcl1, rxCLVALID_NOCHANGE },
        { _CullTriangleAllCulled, N1outcl2, rxCLVALID_NOCHANGE }
    };
    static RwChar _CullTriangle_csl[] = "CullTriangle.csl";
    static RxNodeDefinition nodeCullTriangleCSL = {
        _CullTriangle_csl, { _CullTriangleNode },
        { 4, N1clofinterest, N1inputreqs, 2, N1outputs },
        0, rxNODEDEFCONST, 0
    };

    return &nodeCullTriangleCSL;
}

/* Select the winding test for the current camera. */
static RwBool _CullTriangleNode(RxPipelineNode *node, const RxPipelineNodeParam *params)
{
    static RwBool (*CullFunc[2])(RxPipelineNode *, RxPacket *) = {
        ParallelCullProcessPacket, PerspectiveCullProcessPacket
    };
    RwBool perspective = CAMERA->projectionType == rwPERSPECTIVE;
    RwBool (*cull)(RxPipelineNode *, RxPacket *) = CullFunc[perspective];
    return cull(node, receivePacket());
}
