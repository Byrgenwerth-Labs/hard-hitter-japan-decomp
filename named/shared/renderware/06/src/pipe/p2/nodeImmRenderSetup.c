#include "rwprivate.h"

#define IN_OBJECT_VERTICES 0
#define IN_CAMERA_VERTICES 1
#define IN_SCREEN_VERTICES 2
#define IN_MESH_STATE      3
#define IN_RENDER_STATE    4
#define IN_INDICES         5
#define OUT_INDEXED        0
#define OUT_UNINDEXED      1

/* Reattach the stashed vertices, refresh state and select the indexed or plain path. */
static RwBool _ImmRenderSetupNode(RxPipelineNode *node, const RxPipelineNodeParam *params)
{
    rwIm3DPoolStash *stash = params->dataParam;
    RxRenderStateVector *state;
    RxPacket *packet;
    RxCluster *objects, *cluster;
    RwUInt32 elements;

    if (!stash->objVerts)
        return TRUE;

    state = RxRenderStateVectorCreate(TRUE);
    packet = RxPacketCreate(node);
    objects = RxClusterLockWrite(packet, IN_OBJECT_VERTICES, node);
    if (objects)
        RxClusterSetExternalData(objects, stash->objVerts, sizeof(RxObjSpace3DVertex), stash->numVerts);
    if (stash->camVerts)
    {
        cluster = RxClusterLockWrite(packet, IN_CAMERA_VERTICES, node);
        RxClusterSetExternalData(cluster, stash->camVerts, sizeof(RxCamSpace3DVertex), stash->numVerts);
    }
    if (stash->devVerts)
    {
        cluster = RxClusterLockWrite(packet, IN_SCREEN_VERTICES, node);
        RxClusterSetExternalData(cluster, stash->devVerts, sizeof(RxScrSpace2DVertex), stash->numVerts);
    }
    cluster = RxClusterLockWrite(packet, IN_MESH_STATE, node);
    RxClusterSetExternalData(cluster, stash->meshState, sizeof(RxMeshStateVector), 1);
    switch (stash->primType)
    {
    case rwPRIMTYPETRILIST:
        elements = stash->numIndices / 3;
        break;
    case rwPRIMTYPEPOINTLIST:
        elements = stash->numIndices;
        break;
    case rwPRIMTYPELINELIST:
        elements = stash->numIndices / 2;
        break;
    case rwPRIMTYPEPOLYLINE:
        elements = stash->numIndices - 1;
        break;
    case rwPRIMTYPETRIFAN:
    case rwPRIMTYPETRISTRIP:
        elements = stash->numIndices - 2;
        break;
    default:
        return FALSE;
    }
    stash->meshState->NumElements = elements;
    stash->meshState->PrimType = stash->primType;

    cluster = RxClusterLockWrite(packet, IN_RENDER_STATE, node);
    if (stash->renderState)
    {
        RwUInt32 flags;
        RxClusterSetExternalData(cluster, stash->renderState, sizeof(*state), 1);
        flags = stash->renderState->Flags;
        *stash->renderState = *state;
        if (!(flags & rxRENDERSTATEFLAG_VERTEXALPHAENABLE))
            stash->renderState->Flags &= ~rxRENDERSTATEFLAG_VERTEXALPHAENABLE;
    }
    else
    {
        cluster = RxClusterInitializeData(cluster, 1, sizeof(*state));
        *(RxRenderStateVector *)cluster->currentData = *state;
        cluster->numUsed++;
    }
    RxRenderStateVectorDestroy(state);

    if (stash->indices)
    {
        cluster = RxClusterLockWrite(packet, IN_INDICES, node);
        RxClusterSetExternalData(cluster, stash->indices, sizeof(RxVertexIndex), stash->numIndices);
        dispatchPacket(node, OUT_INDEXED);
    }
    else
        dispatchPacket(node, OUT_UNINDEXED);
    return TRUE;
}

/* Describe the ImmRenderSetup node and its cluster requirements. */
RxNodeDefinition *RxNodeDefinitionGetImmRenderSetup(void)
{
    static RxClusterRef N1clofinterest[] = {
        { &RxClObjSpace3DVertices, rxCLALLOWABSENT, 0 },
        { &RxClCamSpace3DVertices, rxCLALLOWABSENT, 0 },
        { &RxClScrSpace2DVertices, rxCLALLOWABSENT, 0 },
        { &RxClMeshState, rxCLALLOWABSENT, 0 },
        { &RxClRenderState, rxCLALLOWABSENT, 0 },
        { &RxClIndices, rxCLALLOWABSENT, 0 }
    };
    static RxClusterValidityReq N1inputreqs[] = {
        rxCLREQ_DONTWANT, rxCLREQ_DONTWANT, rxCLREQ_DONTWANT,
        rxCLREQ_DONTWANT, rxCLREQ_DONTWANT, rxCLREQ_DONTWANT
    };
    static RxClusterValid N1outcl1[] = {
        rxCLVALID_VALID, rxCLVALID_VALID, rxCLVALID_VALID,
        rxCLVALID_VALID, rxCLVALID_VALID, rxCLVALID_VALID
    };
    static RxClusterValid N1outcl2[] = {
        rxCLVALID_VALID, rxCLVALID_VALID, rxCLVALID_VALID,
        rxCLVALID_VALID, rxCLVALID_VALID, rxCLVALID_INVALID
    };
    static RwChar _ImmRenderSetupOut[] = "ImmRenderSetupOut";
    static RwChar _ImmRenderSetupOutUnindexed[] = "ImmRenderSetupOutUnindexed";
    static RxOutputSpec N1outputs[] = {
        { _ImmRenderSetupOut, N1outcl1, rxCLVALID_INVALID },
        { _ImmRenderSetupOutUnindexed, N1outcl2, rxCLVALID_INVALID }
    };
    static RwChar _ImmRenderSetup_csl[] = "ImmRenderSetup.csl";
    static RxNodeDefinition nodeImmRenderSetupCSL = {
        _ImmRenderSetup_csl, { _ImmRenderSetupNode },
        { 6, N1clofinterest, N1inputreqs, 2, N1outputs },
        0, rxNODEDEFCONST, 0
    };

    return &nodeImmRenderSetupCSL;
}
