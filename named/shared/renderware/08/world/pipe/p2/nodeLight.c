#include "rwprivate.h"

/* Apply each light in object space to a mesh that survived clipping. */
static RwBool _LightFn(RxPipelineNode *node, const RxPipelineNodeParam *params)
{
    RxPacket *packet = takePacket();
    RxMeshStateVector *state = readCluster(packet, 0)->currentData;
    if (!state->ClipFlagsAnd) {
        RxCluster *lights = readCluster(packet, 3);
        RwUInt32 count = lights->numUsed;
        if (count) {
            RwMatrix *inverse = NULL;
            RwReal scale;
            if (state->Obj2World.flags & rwMATRIXINTERNALIDENTITY)
                scale = 1.0f;
            else {
                inverse = RwMatrixCreate();
                RwMatrixInvert(inverse, &state->Obj2World);
                scale = sqrtf(inverse->at.x * inverse->at.x + inverse->at.y * inverse->at.y +
                              inverse->at.z * inverse->at.z);
            }
            do {
                RpLight *light = *(RpLight **)lights->currentData;
                switch (RpLightGetType(light)) {
                case rpLIGHTAMBIENT:
                    _rwApplyAmbientLight(node, packet, light, inverse, scale, &state->SurfaceProperties);
                    break;
                case rpLIGHTDIRECTIONAL:
                    _rwApplyDirectionalLight(node, packet, light, inverse, scale, &state->SurfaceProperties);
                    break;
                case rpLIGHTPOINT:
                    _rwApplyPointLight(node, packet, light, inverse, scale, &state->SurfaceProperties);
                    break;
                case rpLIGHTSPOT:
                    _rwApplySpotLight(node, packet, light, inverse, scale, &state->SurfaceProperties);
                    break;
                case rpLIGHTSPOTSOFT:
                    _rwApplySpotSoftLight(node, packet, light, inverse, scale, &state->SurfaceProperties);
                    break;
                }
                ADVANCE(lights);
            } while (--count);
            if (inverse)
                RwMatrixDestroy(inverse);
        }
    }
    dispatchPacket(node, 0);
    return TRUE;
}

/* Return the Light node definition and its cluster requirements. */
RxNodeDefinition *RxNodeDefinitionGetLight(void)
{
    static RxClusterRef LightCLI[] = {
        {&RxClMeshState, rxCLALLOWABSENT, 0},
        {&RxClObjSpace3DVertices, rxCLALLOWABSENT, 0},
        {&RxClCamSpace3DVertices, rxCLALLOWABSENT, 0},
        {&RxClLights, rxCLALLOWABSENT, 0},
        {&RxClVSteps, rxCLALLOWABSENT, 0}
    };
    static RxClusterValidityReq LightInputVR[] = {
        rxCLREQ_REQUIRED, rxCLREQ_REQUIRED, rxCLREQ_REQUIRED, rxCLREQ_OPTIONAL, rxCLREQ_OPTIONAL
    };
    static RxClusterValid LightOutputV[] = {
        rxCLVALID_NOCHANGE, rxCLVALID_NOCHANGE, rxCLVALID_VALID, rxCLVALID_NOCHANGE, rxCLVALID_NOCHANGE
    };
    static RxOutputSpec LightOutput[] = {
        {"Output", LightOutputV, rxCLVALID_NOCHANGE}
    };
    static RxNodeDefinition nodeLightCSL = {
        "Light.csl", {_LightFn},
        {5, LightCLI, LightInputVR, 1, LightOutput},
        0, rxNODEDEFCONST, 0
    };
    return &nodeLightCSL;
}
