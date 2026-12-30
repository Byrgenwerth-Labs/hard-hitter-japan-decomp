#include "rwprivate.h"

/* Expand a vertex's prelight bytes to floating-point color channels. */
static void setPrelight(RxCamSpace3DVertex *dest, RxObjSpace3DVertex *source)
{
    RwRGBA color = source->c.preLitColor;
    dest->col.red = color.red;
    dest->col.green = color.green;
    dest->col.blue = color.blue;
    dest->col.alpha = color.alpha;
}

/* Initialize the colors of the vertices selected by the step cluster. */
static RwBool _PreLightFn(RxPipelineNode *node, const RxPipelineNodeParam *params)
{
    RxPacket *packet = takePacket();
    RxMeshStateVector *state = readCluster(packet, 0)->currentData;
    if (!state->ClipFlagsAnd) {
        RxCluster *object = readCluster(packet, 1);
        RxCluster *camera = RxClusterLockWrite(packet, 2, node);
        RxCluster *steps = readCluster(packet, 3);
        RxObjSpace3DVertex *src = object->currentData;
        RxCamSpace3DVertex *dst = camera->currentData;
        RwUInt32 stride = object->stride;
        RwInt32 count;
        if (steps && steps->numUsed) {
            RwUInt8 *step = steps->data;
            count = steps->numUsed;
            src = RWPLUGIN(RxObjSpace3DVertex, src, stride * *step);
            dst += *step++;
            while (count--) {
                RwInt32 skip;
                setPrelight(dst, src);
                skip = *step++;
                do {
                    src = RWPLUGIN(RxObjSpace3DVertex, src, stride);
                    ++dst;
                } while (--skip);
            }
        } else {
            count = state->NumVertices;
            while (count--) {
                setPrelight(dst, src);
                src = RWPLUGIN(RxObjSpace3DVertex, src, stride);
                ++dst;
            }
        }
    }
    dispatchPacket(node, 0);
    return TRUE;
}

/* Return the PreLight node definition and its cluster requirements. */
RxNodeDefinition *RxNodeDefinitionGetPreLight(void)
{
    static RxClusterRef PreLightCLI[] = {
        {&RxClMeshState, rxCLALLOWABSENT, 0},
        {&RxClObjSpace3DVertices, rxCLALLOWABSENT, 0},
        {&RxClCamSpace3DVertices, rxCLALLOWABSENT, 0},
        {&RxClVSteps, rxCLALLOWABSENT, 0}
    };
    static RxClusterValidityReq PreLightInputVR[] = {
        rxCLREQ_REQUIRED, rxCLREQ_REQUIRED, rxCLREQ_REQUIRED, rxCLREQ_OPTIONAL
    };
    static RxClusterValid PreLightOutputV[] = {
        rxCLVALID_VALID, rxCLVALID_VALID, rxCLVALID_VALID, rxCLVALID_NOCHANGE
    };
    static RxOutputSpec PreLightOutput[] = {
        {"Output", PreLightOutputV, rxCLVALID_NOCHANGE}
    };
    static RxNodeDefinition nodePreLightCSL = {
        "PreLight.csl", {_PreLightFn},
        {4, PreLightCLI, PreLightInputVR, 1, PreLightOutput},
        0, rxNODEDEFCONST, 0
    };
    return &nodePreLightCSL;
}
