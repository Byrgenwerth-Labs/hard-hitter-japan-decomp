#include "rwprivate.h"

#define IN_OBJECT_VERTICES 0
#define IN_CAMERA_VERTICES 1
#define IN_SCREEN_VERTICES 2
#define IN_MESH_STATE      3
#define IN_RENDER_STATE    4

/* Preserve the transform output for later renders and release the packet. */
static RwBool PL2ImmStashNodeBody(RxPipelineNode *node, const RxPipelineNodeParam *params)
{
    rwIm3DPool *pool = params->dataParam;
    rwIm3DPoolStash *stash = &pool->stash;
    RxPacket *packet = receivePacket();
    RxCluster *objects, *camera, *screen, *meshes, *states;
    RxMeshStateVector *mesh;

    memset(stash, 0, sizeof(*stash));
    objects = readCluster(packet, IN_OBJECT_VERTICES);
    objects->flags |= RX_CLUSTER_EXTERNAL;
    stash->objVerts = objects->currentData;
    camera = readCluster(packet, IN_CAMERA_VERTICES);
    camera->flags |= RX_CLUSTER_EXTERNAL;
    stash->camVerts = camera->currentData;
    screen = readCluster(packet, IN_SCREEN_VERTICES);
    screen->flags |= RX_CLUSTER_EXTERNAL;
    stash->devVerts = screen->currentData;

    meshes = readCluster(packet, IN_MESH_STATE);
    mesh = meshes->currentData;
    stash->numVerts = mesh->NumVertices;
    meshes->flags |= RX_CLUSTER_EXTERNAL;
    stash->meshState = mesh;
    states = readCluster(packet, IN_RENDER_STATE);
    states->flags |= RX_CLUSTER_EXTERNAL;
    stash->renderState = states->currentData;
    _rxPacketDestroy(packet);
    return TRUE;
}

/* Describe the ImmStash node and its cluster requirements. */
RxNodeDefinition *RxNodeDefinitionGetImmStash(void)
{
    static RxClusterRef nodeClusters[] = {
        { &RxClObjSpace3DVertices, rxCLALLOWABSENT, 0 },
        { &RxClCamSpace3DVertices, rxCLALLOWABSENT, 0 },
        { &RxClScrSpace2DVertices, rxCLALLOWABSENT, 0 },
        { &RxClMeshState, rxCLALLOWABSENT, 0 },
        { &RxClRenderState, rxCLALLOWABSENT, 0 }
    };
    static RxClusterValidityReq nodeReqs[] = {
        rxCLREQ_OPTIONAL, rxCLREQ_OPTIONAL, rxCLREQ_OPTIONAL,
        rxCLREQ_OPTIONAL, rxCLREQ_OPTIONAL
    };
    static RwChar _ImmStash_csl[] = "ImmStash.csl";
    static RxNodeDefinition nodeImmStashCSL = {
        _ImmStash_csl, { PL2ImmStashNodeBody },
        { 5, nodeClusters, nodeReqs, 0, NULL },
        0, rxNODEDEFCONST, 0
    };

    return &nodeImmStashCSL;
}
