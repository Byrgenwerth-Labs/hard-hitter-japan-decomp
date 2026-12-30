#include "rwprivate.h"

#define IN_OBJECT_VERTICES 0
#define IN_MESH_STATE      1
#define IN_RENDER_STATE    2
#define OUT_DEFAULT        0

#define SET_IDENTITY(matrix) do { \
    (matrix)->right.x = (matrix)->up.y = (matrix)->at.z = 1.0f; \
    (matrix)->right.y = (matrix)->right.z = (matrix)->up.x = 0.0f; \
    (matrix)->up.z = (matrix)->at.x = (matrix)->at.y = 0.0f; \
    (matrix)->pos.x = (matrix)->pos.y = (matrix)->pos.z = 0.0f; \
    (matrix)->flags |= rwMATRIXTYPEORTHONORMAL | rwMATRIXINTERNALIDENTITY; \
} while (0)

/* Build mesh and render state for the caller's object-space vertices. */
static RwBool ImmInstanceNode(RxPipelineNode *node, const RxPipelineNodeParam *params)
{
    RwRGBA white = { 255, 255, 255, 255 };
    rwIm3DPool *pool = params->dataParam;
    RwUInt32 count = pool->numElements;
    RxPacket *packet = RxPacketCreate(node);
    RxCluster *verts = RxClusterLockWrite(packet, IN_OBJECT_VERTICES, node);
    RxCluster *meshCluster = RxClusterLockWrite(packet, IN_MESH_STATE, node);
    RxCluster *stateCluster = RxClusterLockWrite(packet, IN_RENDER_STATE, node);
    RxMeshStateVector *mesh;
    RxRenderStateVector *state;

    meshCluster = RxClusterInitializeData(meshCluster, 1, sizeof(RxMeshStateVector));
    stateCluster = RxClusterInitializeData(stateCluster, 1, sizeof(RxRenderStateVector));
    RxClusterSetExternalData(verts, pool->elements, pool->stride, count);
    mesh = meshCluster->currentData;
    mesh->Flags = rxGEOMETRY_COLORED;
    mesh->SourceObject = pool;
    mesh->Flags |= (pool->stash.flags & rwIM3D_VERTEXUV) ? rxGEOMETRY_TEXTURED : 0;

    if (pool->stash.ltm)
    {
        mesh->Obj2Cam = *pool->stash.ltm;
        RwMatrixTransform(&mesh->Obj2Cam, &CAMERA->viewMatrix, rwCOMBINEPOSTCONCAT);
        mesh->Obj2World = *pool->stash.ltm;
    }
    else
    {
        mesh->Obj2Cam = CAMERA->viewMatrix;
        SET_IDENTITY(&mesh->Obj2World);
    }

    mesh->SurfaceProperties.ambient = 1.0f;
    mesh->SurfaceProperties.diffuse = 1.0f;
    mesh->SurfaceProperties.specular = 1.0f;
    mesh->Texture = NULL;
    mesh->MatCol = white;
    mesh->NumVertices = count;
    mesh->ClipFlagsOr = 0;
    mesh->NumElements = 0;
    mesh->ClipFlagsAnd = 0;
    mesh->PrimType = rwPRIMTYPENAPRIMTYPE;
    mesh->Pipeline = NULL;
    meshCluster->numUsed++;

    state = stateCluster->currentData;
    *state = PIPE_GLOBALS->defaultRenderState;
    state->Flags |= (pool->stash.flags & rwIM3D_ALLOPAQUE) ? 0 : rxRENDERSTATEFLAG_VERTEXALPHAENABLE;
    stateCluster->numUsed++;
    dispatchPacket(node, OUT_DEFAULT);
    return TRUE;
}

/* Describe the ImmInstance node and its cluster requirements. */
RxNodeDefinition *RxNodeDefinitionGetImmInstance(void)
{
    static RxClusterRef N1clofinterest[] = {
        { &RxClObjSpace3DVertices, rxCLALLOWABSENT, 0 },
        { &RxClMeshState, rxCLALLOWABSENT, 0 },
        { &RxClRenderState, rxCLALLOWABSENT, 0 }
    };
    static RxClusterValidityReq N1inputreqs[] = {
        rxCLREQ_DONTWANT, rxCLREQ_DONTWANT, rxCLREQ_DONTWANT
    };
    static RxClusterValid N1outcl1[] = {
        rxCLVALID_VALID, rxCLVALID_VALID, rxCLVALID_VALID
    };
    static RwChar _ImmInstanceOut[] = "ImmInstanceOut";
    static RxOutputSpec N1outputs[] = {
        { _ImmInstanceOut, N1outcl1, rxCLVALID_NOCHANGE }
    };
    static RwChar _ImmInstance_csl[] = "ImmInstance.csl";
    static RxNodeDefinition nodeImmInstanceCSL = {
        _ImmInstance_csl, { ImmInstanceNode },
        { 3, N1clofinterest, N1inputreqs, 1, N1outputs },
        0, rxNODEDEFCONST, 0
    };

    return &nodeImmInstanceCSL;
}
