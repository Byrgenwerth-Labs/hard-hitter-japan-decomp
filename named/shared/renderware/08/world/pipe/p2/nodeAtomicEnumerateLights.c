#include "rwprivate.h"

static RpLight *AtomicGlobalLightsCB(RpLight *, void *);
static RpLight *AtomicLocalLightsCB(RpLight *, void *);

/* Gather global and local lights for the atomic. */
static RwBool AtomicEnumerateLightsNodeBody(RxPipelineNode *node, const RxPipelineNodeParam *params)
{
    RpAtomic *atomic = params->dataParam;
    RxPacket *packet = takePacket();
    RxCluster *lights = RxClusterLockWrite(packet, 0, node);
    lights = RxClusterInitializeData(lights, LIGHT_BLOCK, sizeof(RpLight *));
    if ((atomic->geometry->object.flags & rpGEOMETRYLIGHT) && ourGlobals.curWorld) {
        RwLLLink *link;
        ++ourGlobals.lightFrame;
        _rpWorldForAllGlobalLights(AtomicGlobalLightsCB, lights);
        SECTORS_OF(atomic, link)
            _rpWorldSectorForAllLocalLights(SECTOR_AT(link), AtomicLocalLightsCB, lights);
    }
    dispatchPacket(node, 0);
    return TRUE;
}

/* Return the AtomicEnumerateLights node definition and its cluster requirements. */
RxNodeDefinition *RxNodeDefinitionGetAtomicEnumerateLights(void)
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
    static RxNodeDefinition nodeAtomicEnumerateLightsCSL = {
        "AtomicEnumerateLights.csl", {AtomicEnumerateLightsNodeBody},
        {1, gNodeClusters, gNodeReqs, 1, gNodeOuts},
        0, rxNODEDEFCONST, 0
    };
    return &nodeAtomicEnumerateLightsCSL;
}

/* Include only lights that affect atomics. */
static RpLight *AtomicGlobalLightsCB(RpLight *light, void *data)
{
    if (light->object.object.flags & rpLIGHTLIGHTATOMICS)
        appendLight(data, light);
    return light;
}

/* A light in several sectors contributes only once per atomic. */
static RpLight *AtomicLocalLightsCB(RpLight *light, void *data)
{
    if (light->lightFrame != ourGlobals.lightFrame) {
        if (light->object.object.flags & rpLIGHTLIGHTATOMICS)
            appendLight(data, light);
        light->lightFrame = ourGlobals.lightFrame;
    }
    return light;
}
