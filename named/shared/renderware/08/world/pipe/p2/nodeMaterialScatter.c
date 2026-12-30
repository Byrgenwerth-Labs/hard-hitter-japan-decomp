#include "rwprivate.h"

/* Send the mesh to its material pipeline or the current default. */
static RwBool _MaterialScatterNode(RxPipelineNode *node, const RxPipelineNodeParam *params)
{
    RxPacket *packet = takePacket();
    RxMeshStateVector *state = readCluster(packet, 0)->currentData;
    if (state->Pipeline)
        dispatchPipeline(state->Pipeline);
    else
        dispatchPipeline(RpMaterialGetDefaultRenderPipeline());
    return TRUE;
}

/* Return the MaterialScatter node definition and its cluster requirements. */
RxNodeDefinition *RxNodeDefinitionGetMaterialScatter(void)
{
    static RxClusterRef N2clofinterest[] = {
        {&RxClMeshState, rxCLALLOWABSENT, 0},
        {&RxClObjSpace3DVertices, rxCLALLOWABSENT, 0},
        {&RxClIndices, rxCLALLOWABSENT, 0},
        {&RxClRenderState, rxCLALLOWABSENT, 0},
        {&RxClTriPlanes, rxCLALLOWABSENT, 0},
        {&RxClLights, rxCLALLOWABSENT, 0}
    };
    static RxClusterValidityReq N2inputreqs[] = {
        rxCLREQ_REQUIRED, rxCLREQ_OPTIONAL, rxCLREQ_OPTIONAL, rxCLREQ_OPTIONAL, rxCLREQ_OPTIONAL, rxCLREQ_OPTIONAL
    };
    static RxNodeDefinition nodeMaterialScatterCSL = {
        "MaterialScatter.csl", {_MaterialScatterNode},
        {6, N2clofinterest, N2inputreqs, 0, NULL},
        0, rxNODEDEFCONST, 0
    };
    return &nodeMaterialScatterCSL;
}
