#include "rwprivate.h"

/* Read the DMA session and mesh clusters for submission to VU1. */
static RwBool PS2MatBridgeNodeBody(RxPipelineNode *node, const RxPipelineNodeParam *params)
{
    rxBridgeData *data = node->privateData;
    RxPacket *packet = takePacket();
    RxCluster *session = readCluster(packet, 0);
    RxCluster *mesh = readCluster(packet, 1);
    return _rwRabinsBridgeNodeCode(session->currentData, mesh->currentData, data);
}

/* Encode the DMA call and the VIF base and offset commands. */
static __inline__ void callChain(void *address, RwUInt32 offset)
{
    *sweLocalPacket++ = QWORD(DWORD(DMA_CALL << DMA_ID_SHIFT, (RwUInt32)address),
                              DWORD(VIF_BASE, VIF_OFFSET_CMD | offset));
    *sweLocalPacket++ = QWORD(VIF_END_TAG, 0);
}

/* Pack four real values for upload. */
static __inline__ RwUInt128 packVector(RwReal x, RwReal y, RwReal z, RwReal w)
{
    rxQuadWord v;
    v.reals[0] = x;
    v.reals[1] = y;
    v.reals[2] = z;
    v.reals[3] = w;
    return v.quad;
}

/* Select the VU program, emit material state and queue the mesh's DMA chain.
 * The original uses EE interrupt and COP0 status instructions around the use count. */
RwBool _rwRabinsBridgeNodeCode(RxPS2DMASessionRecord *session, RxPS2Mesh *mesh, rxBridgeData *bridge)
{
    enum { EE_STATUS_EIE = 1 << 16 };
    RwBool sync = FALSE, modulate;
    RwResEntry *entry;
    rxResourceData *res;
    void *code;
    RpMaterial *material;
    RwTexture immediate, *texture;
    RwSurfaceProperties plain, *surface;
    RwRGBA white, *color;
    RwUInt32 mode;
    RwReal scale;
    if (session->objType == rxOBJTYPE_WORLDSECTOR) {
        RpMeshHeader *header = session->sourceObject.worldSector->mesh;
        modulate = (RpWorldGetFlags(CURRENT_WORLD) & rpWORLDMODULATEMATERIALCOLOR) != 0;
        sync = session->serialNum != header->serialNum;
    } else if (session->objType == rxOBJTYPE_ATOMIC) {
        RpGeometry *geometry = session->sourceObject.atomic->geometry;
        modulate = (geometry->object.flags & rpGEOMETRYMODULATEMATERIALCOLOR) != 0;
        if (session->serialNum != geometry->mesh->serialNum)
            sync = !(geometry->instanceFlags & rpGEOMETRYPERSISTENT);
    } else {
        modulate = FALSE;
        sync = TRUE;
    }
    entry = *mesh->cacheEntryRef;
    res = RESDATA(entry);
    if (sync)
        SyncDCache(res->data, (RwUInt8 *)(entry + 1) + entry->size);
    if (bridge->code && bridge->code[session->transType])
        code = bridge->code[session->transType];
    else
        code = skyVU1Transforms[session->transType];
    if (skyUploadedCode != code) {
        sweFinaliseOpenLocalPkt(SKY_VIF_PACKET, -2);
        skyUploadedCode = code;
        callChain(code, bridge->vifOffset);
        sweFinaliseOpenLocalPkt(SKY_LOCAL, 0);
    }
    material = mesh->mesh->material;
    if (material || session->objType == rxOBJTYPE_IM3D) {
        if (session->objType == rxOBJTYPE_IM3D) {
            immediate.raster = skyTextureRaster;
            texture = &immediate;
            skyVertexAlpha = TRUE;
        } else {
            texture = material->texture;
            skyVertexAlpha = material->color.alpha != 255;
        }
        if (texture) {
            if (texture->raster != skyTextureRaster) {
                skyTextureRaster = texture->raster;
                skyAlphaTex = FALSE;
                if (skyTextureRaster) {
                    RwUInt32 format = (skyTextureRaster->cFormat << 8) & rwRASTERFORMATPIXELFORMATMASK;
                    skyPrim_State |= PRIM_TEXTURE;
                    skyAlphaTex = format == rwRASTERFORMAT8888 || format == rwRASTERFORMAT1555;
                    skyTexCacheAccessRaster(skyTextureRaster, FALSE);
                } else
                    skyPrim_State &= ~PRIM_TEXTURE;
                if (skyVertexAlpha || skyAlphaTex) skyPrim_State |= PRIM_ALPHA;
                else skyPrim_State &= ~PRIM_ALPHA;
                if (skyAlphaTex) skyTest_1 |= GS_ALPHA_TEST;
                else skyTest_1 &= ~GS_ALPHA_TEST;
            }
            if (session->objType != rxOBJTYPE_IM3D) {
                skyTex1_1 &= ~GS_FILTER_MASK;
                switch (texture->filtering) {
                case rwFILTERLINEARMIPLINEAR: skyTex1_1 |= GS_MAG_LINEAR | (5 << GS_MIN_SHIFT); break;
                case rwFILTERLINEARMIPNEAREST: skyTex1_1 |= 3 << GS_MIN_SHIFT; break;
                case rwFILTERMIPLINEAR: skyTex1_1 |= GS_MAG_LINEAR | (4 << GS_MIN_SHIFT); break;
                case rwFILTERMIPNEAREST: skyTex1_1 |= 2 << GS_MIN_SHIFT; break;
                case rwFILTERLINEAR: skyTex1_1 |= GS_MAG_LINEAR | (1 << GS_MIN_SHIFT); break;
                }
                skyClamp_1 = 0;
                if (texture->addressingU == rwTEXTUREADDRESSCLAMP) skyClamp_1 = GS_CLAMP_U;
                if (texture->addressingV == rwTEXTUREADDRESSCLAMP) skyClamp_1 |= GS_CLAMP_V;
            }
            sweOpenLocalPkt(SKY_LOCAL, -4);
            *sweLocalPacket++ = QWORD(GIF_AD_THREE, GIF_AD);
            *sweLocalPacket++ = QWORD(skyTest_1, GS_TEST_1);
            *sweLocalPacket++ = QWORD(skyTex1_1, GS_TEX1_1);
            *sweLocalPacket++ = QWORD(skyClamp_1, GS_CLAMP_1);
        } else
            _rwSkySetRenderState(rwRENDERSTATETEXTURERASTER, NULL);
    }
    sweFinaliseOpenLocalPkt(SKY_VIF_PACKET, -9);
    *sweLocalPacket++ = QWORD((DMA_CNT << DMA_ID_SHIFT) | MATERIAL_QWORDS,
        DWORD(VIF_STCYCL_4, CL_V4_32 | (MATERIAL_QWORDS << VIF_NUM_SHIFT) | VU_MATERIAL_BASE));
    gifTagPrim128.words[1] = (gifTagPrim128.words[1] & ~(GIF_PRIM_MASK << GIF_PRIM_SHIFT)) |
                             ((skyPrim_State & GIF_PRIM_MASK) << GIF_PRIM_SHIFT);
    *sweLocalPacket++ = gifTagPrim128.quad;
    material = mesh->mesh->material;
    if (session->objType == rxOBJTYPE_IM3D) {
        plain.ambient = plain.diffuse = plain.specular = 1.0f;
        surface = &plain;
    } else
        surface = &material->surfaceProps;
    if (modulate)
        color = &material->color;
    else {
        white.red = white.green = white.blue = white.alpha = 255;
        color = &white;
    }
    scale = (skyPrim_State & PRIM_TEXTURE) ? GS_COLOR_SCALE : 1.0f / 255.0f;
    *sweLocalPacket++ = packVector(color->red * scale, color->green * scale,
                                   color->blue * scale, color->alpha * GS_COLOR_SCALE);
    *sweLocalPacket++ = packVector(surface->ambient * GS_SURFACE_SCALE, surface->specular * GS_SURFACE_SCALE,
                                   surface->diffuse * GS_SURFACE_SCALE, 0.0f);
    mode = session->transType & SKY_MODE_MASK;
    if ((skyTSClipperMode && !(mode & SKY_LIST)) || (skyTLClipperMode && (mode & SKY_LIST)))
        mode |= SKY_ALT_CLIP;
    *sweLocalPacket++ = skyClipVect1;
    *sweLocalPacket++ = skyClipVect2;
    *sweLocalPacket++ = QWORD(mode, DWORD(skyUserSwitch1, skyUserSwitch2));
    callChain(res->data, bridge->vifOffset);
    sweFinaliseOpenLocalPkt(SKY_LOCAL, 0);
    /* Repeat DI until COP0 reports that the EE interrupt enable bit is clear. */
    __asm__(".set push\n\t.set noreorder\n"
            "1:\tdi\n\tsync.p\n\tmfc0 $2,$12\n\tnop\n\t"
            "and $2,$2,%0\n\tbnez $2,1b\n\tnop\n\t.set pop"
            : : "r"(EE_STATUS_EIE) : "$2", "memory");
    res = RESDATA(*mesh->cacheEntryRef);
    ++res->inUse;
    __asm__("ei" : : : "memory");
    if (++res->queuedRefs == 1)
        _sweProcrastinatedAddURef(res);
    if (session->objType == rxOBJTYPE_IM3D)
        _sweAddPkt(*mesh->cacheEntryRef, SKY_IM3D_PACKET);
    return TRUE;
}

/* Return the PS2MatBridge node definition and its cluster requirements. */
RxNodeDefinition *RxNodeDefinitionGetPS2MatBridge(void)
{
    static RxClusterRef nodeClusters[] = {
        {&RxClPS2DMASessionRecord, rxCLALLOWABSENT, 0},
        {&RxClPS2Mesh, rxCLALLOWABSENT, 0}
    };
    static RxClusterValidityReq nodeReqs[] = {
        rxCLREQ_REQUIRED, rxCLREQ_REQUIRED
    };
    static RxNodeDefinition nodePS2MatBridgeCSL = {
        "PS2MatBridge.csl", {PS2MatBridgeNodeBody, NULL, NULL, _rwPS2MatBridgePipelineNodeInit},
        {2, nodeClusters, nodeReqs, 0, NULL},
        sizeof(rxBridgeData), rxNODEDEFCONST, 0
    };
    return &nodePS2MatBridgeCSL;
}

/* Override the transform program table on a configured bridge. */
RxPipelineNode *RxNodePS2MatBridgeSetVU1CodeArray(RxPipelineNode *node, void **code)
{
    RxPipelineNode *result = NULL;
    if (node && code && node->slotClusterRefs) {
        rxBridgeData *data = node->privateData;
        if (data)
            data->code = code;
        result = node;
    }
    return result;
}

/* Set the VIF double-buffer offset. */
RxPipelineNode *RxNodePS2MatBridgeSetVIFOffset(RxPipelineNode *node, RwUInt32 offset)
{
    RxPipelineNode *result = NULL;
    if (node && node->slotClusterRefs) {
        rxBridgeData *data = node->privateData;
        if (data)
            data->vifOffset = offset;
        result = node;
    }
    return result;
}

/* Initialize a bridge to use the standard offset and built-in transform table. */
RwBool _rwPS2MatBridgePipelineNodeInit(RxPipelineNode *node)
{
    rxBridgeData *data = node->privateData;
    memset(data, 0, sizeof(*data));
    data->code = NULL;
    data->vifOffset = VIF_DEFAULT;
    return TRUE;
}
