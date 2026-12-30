#include "rwprivate.h"

#define IN_SCREEN_VERTICES 0
#define IN_INDICES         1
#define IN_MESH_STATE      2
#define IN_RENDER_STATE    3
#define OUT_DEFAULT        0

/* Apply packet state and submit the triangles to the 2D device. */
static RwBool SubmitTriangleNode(RxPipelineNode *node, const RxPipelineNodeParam *params)
{
    RxPacket *packet = receivePacket();
    RxCluster *vertices = readCluster(packet, IN_SCREEN_VERTICES);
    RxCluster *indices = readCluster(packet, IN_INDICES);
    RxCluster *meshes = readCluster(packet, IN_MESH_STATE);
    RxCluster *states = readCluster(packet, IN_RENDER_STATE);
    RxMeshStateVector *mesh = meshes->currentData;
    RxRenderStateVector *state;

    if (states && states->data)
        state = states->currentData;
    else
        state = &PIPE_GLOBALS->defaultRenderState;

    if (state->TextureRaster)
    {
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, state->TextureRaster);
        RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)state->FilterMode);
        if (state->AddressModeU == state->AddressModeV)
            RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)state->AddressModeU);
        else
        {
            RwRenderStateSet(rwRENDERSTATETEXTUREADDRESSU, (void *)state->AddressModeU);
            RwRenderStateSet(rwRENDERSTATETEXTUREADDRESSV, (void *)state->AddressModeV);
        }
    }
    else
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);

    RwRenderStateSet(rwRENDERSTATETEXTUREPERSPECTIVE,
                     (void *)((state->Flags & rxRENDERSTATEFLAG_TEXTUREPERSPECTIVE) != 0));
    RwRenderStateSet(rwRENDERSTATESHADEMODE, (void *)state->ShadeMode);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE,
                     (void *)((state->Flags & rxRENDERSTATEFLAG_VERTEXALPHAENABLE) != 0));
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)state->SrcBlend);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)state->DestBlend);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE,
                     (void *)((state->Flags & rxRENDERSTATEFLAG_ZTESTENABLE) != 0));
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE,
                     (void *)((state->Flags & rxRENDERSTATEFLAG_ZWRITEENABLE) != 0));

    if (indices && indices->numAlloced)
        RwIm2DRenderIndexedPrimitive(rwPRIMTYPETRILIST, vertices->currentData,
                                     mesh->NumVertices, indices->currentData, indices->numUsed);
    else
        RwIm2DRenderPrimitive(rwPRIMTYPETRILIST, vertices->currentData, mesh->NumVertices);
    dispatchPacket(node, OUT_DEFAULT);
    return TRUE;
}

/* Describe the SubmitTriangle node and its cluster requirements. */
RxNodeDefinition *RxNodeDefinitionGetSubmitTriangle(void)
{
    static RxClusterRef N1clofinterest[] = {
        { &RxClScrSpace2DVertices, rxCLALLOWABSENT, 0 },
        { &RxClIndices, rxCLALLOWABSENT, 0 },
        { &RxClMeshState, rxCLALLOWABSENT, 0 },
        { &RxClRenderState, rxCLALLOWABSENT, 0 }
    };
    static RxClusterValidityReq N1inputreqs[] = {
        rxCLREQ_REQUIRED, rxCLREQ_OPTIONAL, rxCLREQ_REQUIRED,
        rxCLREQ_OPTIONAL
    };
    static RxClusterValid N1outcl1[] = {
        rxCLVALID_VALID, rxCLVALID_NOCHANGE, rxCLVALID_VALID,
        rxCLVALID_NOCHANGE
    };
    static RwChar _SubmitOut[] = "SubmitOut";
    static RxOutputSpec N1outputs[] = {
        { _SubmitOut, N1outcl1, rxCLVALID_NOCHANGE }
    };
    static RwChar _SubmitTriangle_csl[] = "SubmitTriangle.csl";
    static RxNodeDefinition nodeSubmitTriangleCSL = {
        _SubmitTriangle_csl, { SubmitTriangleNode },
        { 4, N1clofinterest, N1inputreqs, 1, N1outputs },
        0, rxNODEDEFCONST, 0
    };

    return &nodeSubmitTriangleCSL;
}
