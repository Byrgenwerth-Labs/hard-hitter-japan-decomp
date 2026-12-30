#include "rwprivate.h"

/* Clamp using the sign and magnitude of the channel's floating-point bits. */
static __inline__ void clampColor(RwReal *channel)
{
    RwSplitBits value, max;
    max.nReal = 255.0f;
    value.nReal = *channel;
    if (value.nUInt > max.nUInt)
        *channel = value.nInt < 0 ? 0.0f : max.nReal;
}

/* Step over the same number of camera and screen vertices. */
static __inline__ void advanceColors(RxCluster *camera, RxCluster *screen, RwUInt32 count)
{
    while (count--) {
        ADVANCE(camera);
        ADVANCE(screen);
    }
}

/* Modulate lit colors by the material and copy them to the screen vertices. */
static RwBool _PostLightFn(RxPipelineNode *node, const RxPipelineNodeParam *params)
{
    RxPacket *packet = takePacket();
    RxMeshStateVector *state = readCluster(packet, 0)->currentData;
    if (!state->ClipFlagsAnd) {
        RwRGBA color = state->MatCol;
        RwUInt8 single = 1;
        RxCluster *camera = RxClusterLockWrite(packet, 1, node);
        RxCluster *screen = RxClusterLockWrite(packet, 2, node);
        RxCluster *steps = readCluster(packet, 3);
        RwUInt8 *step;
        RwUInt32 increment;
        RwInt32 count;
        if (steps && steps->numUsed) {
            count = steps->numUsed;
            step = steps->data;
            advanceColors(camera, screen, *step++);
            increment = 1;
        } else {
            count = state->NumVertices;
            step = &single;
            increment = 0;
        }
        if (!(state->Flags & rxGEOMETRY_MODULATE) ||
            (color.red == 255 && color.green == 255 && color.blue == 255 && color.alpha == 255)) {
            while (count--) {
                RxCamSpace3DVertex *src = camera->currentData;
                RxScrSpace2DVertex *dst = screen->currentData;
                RwRGBAReal *col = &src->col;
                clampColor(&col->red);
                clampColor(&col->green);
                clampColor(&col->blue);
                dst->u.els.color.red = col->red;
                dst->u.els.color.green = col->green;
                dst->u.els.color.blue = col->blue;
                dst->u.els.color.alpha = col->alpha;
                advanceColors(camera, screen, *step);
                step += increment;
            }
        } else {
            RwRGBAReal factor;
            factor.red = color.red / 255.0f;
            factor.green = color.green / 255.0f;
            factor.blue = color.blue / 255.0f;
            factor.alpha = color.alpha / 255.0f;
            while (count--) {
                RxCamSpace3DVertex *src = camera->currentData;
                RxScrSpace2DVertex *dst = screen->currentData;
                RwRGBAReal *col = &src->col;
                col->red *= factor.red;
                col->green *= factor.green;
                col->blue *= factor.blue;
                col->alpha *= factor.alpha;
                clampColor(&col->red);
                clampColor(&col->green);
                clampColor(&col->blue);
                clampColor(&col->alpha);
                dst->u.els.color.red = col->red;
                dst->u.els.color.green = col->green;
                dst->u.els.color.blue = col->blue;
                dst->u.els.color.alpha = col->alpha;
                advanceColors(camera, screen, *step);
                step += increment;
            }
        }
    }
    dispatchPacket(node, 0);
    return TRUE;
}

/* Return the PostLight node definition and its cluster requirements. */
RxNodeDefinition *RxNodeDefinitionGetPostLight(void)
{
    static RxClusterRef PostLightCLI[] = {
        {&RxClMeshState, rxCLALLOWABSENT, 0},
        {&RxClCamSpace3DVertices, rxCLALLOWABSENT, 0},
        {&RxClScrSpace2DVertices, rxCLALLOWABSENT, 0},
        {&RxClVSteps, rxCLALLOWABSENT, 0}
    };
    static RxClusterValidityReq PostLightInputVR[] = {
        rxCLREQ_REQUIRED, rxCLREQ_REQUIRED, rxCLREQ_REQUIRED, rxCLREQ_OPTIONAL
    };
    static RxClusterValid PostLightOutputV[] = {
        rxCLVALID_NOCHANGE, rxCLVALID_VALID, rxCLVALID_VALID, rxCLVALID_NOCHANGE
    };
    static RxOutputSpec PostLightOutput[] = {
        {"Output", PostLightOutputV, rxCLVALID_NOCHANGE}
    };
    static RxNodeDefinition nodePostLightCSL = {
        "PostLight.csl", {_PostLightFn},
        {4, PostLightCLI, PostLightInputVR, 1, PostLightOutput},
        0, rxNODEDEFCONST, 0
    };
    return &nodePostLightCSL;
}
