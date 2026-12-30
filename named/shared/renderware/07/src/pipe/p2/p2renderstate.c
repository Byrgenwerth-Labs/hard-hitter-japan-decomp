#include "rwprivate.h"

/* Copy the default settings, or initialize the default during startup. */
RxRenderStateVector *RxRenderStateVectorSetDefaultRenderStateVector(RxRenderStateVector *state)
{
    if (state) {
        if (RWGLOBALS->engineStatus == rwENGINESTATUSSTARTED) {
            *state = PIPEGLOBALS->defaultRenderState;
        } else if (state != &PIPEGLOBALS->defaultRenderState) {
            RWERROR((E_RW_PLUGINNOTINIT));
            return NULL;
        } else {
            RwRGBA white = { 255, 255, 255, 255 };
            state->Flags = rxRENDERSTATEFLAG_TEXTUREPERSPECTIVE |
                           rxRENDERSTATEFLAG_ZTESTENABLE |
                           rxRENDERSTATEFLAG_ZWRITEENABLE;
            state->ShadeMode = rwSHADEMODEGOURAUD;
            state->SrcBlend = rwBLENDSRCALPHA;
            state->DestBlend = rwBLENDINVSRCALPHA;
            state->TextureRaster = NULL;
            state->AddressModeU = rwTEXTUREADDRESSWRAP;
            state->AddressModeV = rwTEXTUREADDRESSWRAP;
            state->FilterMode = rwFILTERLINEAR;
            state->BorderColor = white;
            state->FogType = rwFOGTYPENAFOGTYPE;
            state->FogColor = white;
            state->FogTable = NULL;
        }
        return state;
    }
    RWERROR((E_RW_NULLP));
    return NULL;
}

/* Read the active driver's render settings into a vector. */
RxRenderStateVector *RxRenderStateVectorLoadDriverState(RxRenderStateVector *state)
{
    if (state) {
        RwBool enabled;
        state->Flags = 0;
        RwRenderStateGet(rwRENDERSTATETEXTUREPERSPECTIVE, &enabled);
        if (enabled)
            state->Flags |= rxRENDERSTATEFLAG_TEXTUREPERSPECTIVE;
        RwRenderStateGet(rwRENDERSTATEZTESTENABLE, &enabled);
        if (enabled)
            state->Flags |= rxRENDERSTATEFLAG_ZTESTENABLE;
        RwRenderStateGet(rwRENDERSTATEZWRITEENABLE, &enabled);
        if (enabled)
            state->Flags |= rxRENDERSTATEFLAG_ZWRITEENABLE;
        RwRenderStateGet(rwRENDERSTATEALPHAPRIMITIVEBUFFER, &enabled);
        if (enabled)
            state->Flags |= rxRENDERSTATEFLAG_ALPHAPRIMITIVEBUFFER;
        RwRenderStateGet(rwRENDERSTATEVERTEXALPHAENABLE, &enabled);
        if (enabled)
            state->Flags |= rxRENDERSTATEFLAG_VERTEXALPHAENABLE;

        RwRenderStateGet(rwRENDERSTATESHADEMODE, &state->ShadeMode);
        RwRenderStateGet(rwRENDERSTATESRCBLEND, &state->SrcBlend);
        RwRenderStateGet(rwRENDERSTATEDESTBLEND, &state->DestBlend);
        RwRenderStateGet(rwRENDERSTATETEXTURERASTER, &state->TextureRaster);
        if (RwRenderStateGet(rwRENDERSTATETEXTUREADDRESS, &state->AddressModeU)) {
            state->AddressModeV = state->AddressModeU;
        } else {
            RwRenderStateGet(rwRENDERSTATETEXTUREADDRESSU, &state->AddressModeU);
            RwRenderStateGet(rwRENDERSTATETEXTUREADDRESSV, &state->AddressModeV);
        }
        RwRenderStateGet(rwRENDERSTATETEXTUREFILTER, &state->FilterMode);
        RwRenderStateGet(rwRENDERSTATEBORDERCOLOR, &state->BorderColor);
        RwRenderStateGet(rwRENDERSTATEFOGTYPE, &state->FogType);
        RwRenderStateGet(rwRENDERSTATEFOGCOLOR, &state->FogColor);
        RwRenderStateGet(rwRENDERSTATEFOGTABLE, &state->FogTable);
        return state;
    }
    RWERROR((E_RW_NULLP));
    return NULL;
}

/* Get the default vector of a started engine. */
RxRenderStateVector *RxRenderStateVectorGetDefaultRenderStateVector(void)
{
    if (RWGLOBALS->engineStatus == rwENGINESTATUSSTARTED)
        return &PIPEGLOBALS->defaultRenderState;
    RWERROR((E_RW_PLUGINNOTINIT));
    return NULL;
}

/* Allocate a vector initialized from the driver or the pipeline defaults. */
RxRenderStateVector *RxRenderStateVectorCreate(RwBool loadDriverState)
{
    if (RWGLOBALS->engineStatus == rwENGINESTATUSSTARTED) {
        RxRenderStateVector *state = RwMalloc(sizeof(RxRenderStateVector));
        if (state) {
            if (loadDriverState) {
                if (!RxRenderStateVectorLoadDriverState(state))
                    RxRenderStateVectorDestroy(state);
            } else {
                *state = PIPEGLOBALS->defaultRenderState;
            }
            return state;
        }
        RWERROR((E_RW_NOMEM, sizeof(RxRenderStateVector)));
        return NULL;
    }
    RWERROR((E_RW_PLUGINNOTINIT));
    return NULL;
}

/* Free a render state vector. */
void RxRenderStateVectorDestroy(RxRenderStateVector *state)
{
    if (state)
        RwFree(state);
    else
        RWERROR((E_RW_NULLP));
}
