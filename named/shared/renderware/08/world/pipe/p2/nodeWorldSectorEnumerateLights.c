#include "rwprivate.h"

static RpLight *WorldLightsCB(RpLight *, void *);

/* Gather global and local lights for the sector. */
static RwBool WorldSectorEnumerateLightsNodeBody(RxPipelineNode *node, const RxPipelineNodeParam *params)
{
    RxPacket *packet = takePacket();
    RxCluster *lights = RxClusterLockWrite(packet, 0, node);
    RpWorldSector *sector;
    lights = RxClusterInitializeData(lights, LIGHT_BLOCK, sizeof(RpLight *));
    sector = params->dataParam;
    if (((RwObject *)sector)->flags & rpWORLDLIGHT) {
        _rpWorldForAllGlobalLights(WorldLightsCB, lights);
        _rpWorldSectorForAllLocalLights(sector, WorldLightsCB, lights);
    }
    dispatchPacket(node, 0);
    return TRUE;
}

/* Return the WorldSectorEnumerateLights node definition and its cluster requirements. */
RxNodeDefinition *RxNodeDefinitionGetWorldSectorEnumerateLights(void)
{
    static RxClusterRef gNodeClusters[] = {
        {&RxClLights, rxCLALLOWABSENT, 0}
    };
    static RxClusterValidityReq gNodeReqs[] = {
        rxCLREQ_DONTWANT
    };
    static RxClusterValid gNodeOut1[] = {
        rxCLVALID_VALID
    };
    static RxOutputSpec gNodeOuts[] = {
        {"DefaultOutput", gNodeOut1, rxCLVALID_NOCHANGE}
    };
    static RxNodeDefinition nodeWorldSectorEnumerateLightsCSL = {
        "WorldSectorEnumerateLights.csl", {WorldSectorEnumerateLightsNodeBody},
        {1, gNodeClusters, gNodeReqs, 1, gNodeOuts},
        0, rxNODEDEFCONST, 0
    };
    return &nodeWorldSectorEnumerateLightsCSL;
}

/* Include only lights that affect world geometry. */
static RpLight *WorldLightsCB(RpLight *light, void *data)
{
    if (light->object.object.flags & rpLIGHTLIGHTWORLD)
        appendLight(data, light);
    return light;
}
