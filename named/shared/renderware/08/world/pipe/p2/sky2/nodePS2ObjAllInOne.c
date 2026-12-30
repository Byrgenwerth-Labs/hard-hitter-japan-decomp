#include "rwprivate.h"

enum { LIGHT_BUFFER_QWORDS = 34 };
static RwUInt128 lightBuffer[LIGHT_BUFFER_QWORDS];
static RwReal *lightFillPos;
static RwUInt32 qWordsWritten;
RwRGBAReal surfLightCoeffs;
static RpLight *_sectorDoApplyLight(RpLight *, void *);
static RpLight *_atomicDoApplyLight(RpLight *, void *);
static RpLight *_atomicDoApplyLightFrame(RpLight *, void *);
static RwBool PS2ObjAllInOneWorldSectorNodeBody(RxPipelineNode *, const RxPipelineNodeParam *);
static RwBool PS2ObjAllInOneAtomicNodeBody(RxPipelineNode *, const RxPipelineNodeParam *);

/* Append the transform once and encode each light as one to three quadwords. */
static void SkyWorldApplyLight(RpLight *light, RwMatrix *matrix, RwReal scale,
                               RwSurfaceProperties *surface)
{
    RpLightType type = RpLightGetType(light);
    const RwRGBAReal *color = RpLightGetColor(light);
    RwFrame *frame = RpLightGetFrame(light);
    RwV3d *pos = NULL, *dir = NULL;
    rxLightColor *out;

    if (qWordsWritten >= LIGHT_LIMIT)
        return;
    if (!qWordsWritten) {
        if (matrix) {
            *lightFillPos++ = matrix->right.x;
            *lightFillPos++ = matrix->right.y;
            *lightFillPos++ = matrix->right.z;
            *lightFillPos++ = scale;
            *lightFillPos++ = matrix->up.x;
            *lightFillPos++ = matrix->up.y;
            *lightFillPos++ = matrix->up.z;
            *lightFillPos++ = scale;
            *lightFillPos++ = matrix->at.x;
            *lightFillPos++ = matrix->at.y;
            *lightFillPos++ = matrix->at.z;
            *lightFillPos++ = scale;
            *lightFillPos++ = matrix->pos.x;
            *lightFillPos++ = matrix->pos.y;
            *lightFillPos++ = matrix->pos.z;
            *lightFillPos++ = scale;
        } else {
            *lightFillPos++ = 1.0f;
            *lightFillPos++ = 0.0f;
            *lightFillPos++ = 0.0f;
            *lightFillPos++ = scale;
            *lightFillPos++ = 0.0f;
            *lightFillPos++ = 1.0f;
            *lightFillPos++ = 0.0f;
            *lightFillPos++ = scale;
            *lightFillPos++ = 0.0f;
            *lightFillPos++ = 0.0f;
            *lightFillPos++ = 1.0f;
            *lightFillPos++ = scale;
            *lightFillPos++ = 0.0f;
            *lightFillPos++ = 0.0f;
            *lightFillPos++ = 0.0f;
            *lightFillPos++ = scale;
        }
        qWordsWritten += 4;
        surfLightCoeffs.red = surface->ambient * 255.0f;
        surfLightCoeffs.green = surface->specular * 255.0f;
        surfLightCoeffs.blue = surface->diffuse * 255.0f;
    }
    if (frame) {
        RwMatrix *ltm = RwFrameGetLTM(frame);
        pos = &ltm->pos;
        dir = &ltm->at;
    }
    out = (rxLightColor *)lightFillPos;
    out->type = type;
    out->red = color->red;
    out->green = color->green;
    out->blue = color->blue;
    switch (type) {
    case rpLIGHTDIRECTIONAL:
        lightFillPos += 4;
        *lightFillPos++ = dir->x;
        *lightFillPos++ = dir->y;
        *lightFillPos++ = dir->z;
        *lightFillPos++ = 0.0f;
        qWordsWritten += 2;
        break;
    case rpLIGHTAMBIENT:
        lightFillPos += 4;
        ++qWordsWritten;
        break;
    case rpLIGHTPOINT:
        lightFillPos += 4;
        *lightFillPos++ = pos->x;
        *lightFillPos++ = pos->y;
        *lightFillPos++ = pos->z;
        *lightFillPos++ = light->radius;
        qWordsWritten += 2;
        break;
    case rpLIGHTSPOT:
    case rpLIGHTSPOTSOFT:
        lightFillPos += 4;
        *lightFillPos++ = pos->x;
        *lightFillPos++ = pos->y;
        *lightFillPos++ = pos->z;
        *lightFillPos++ = light->radius;
        *lightFillPos++ = dir->x;
        *lightFillPos++ = dir->y;
        *lightFillPos++ = dir->z;
        *lightFillPos++ = light->minusCosAngle;
        qWordsWritten += 3;
        break;
    }
}

/* Test the object against the camera, select a transform and open its light packet. */
RwBool _rwRabinsObjAllInOneCode(RxPS2DMASessionRecord *session, RxNodePS2ObjAllInOneData *data)
{
    RwMatrix objectToCamera, *matrix;
    RpMeshHeader *header;
    RwPrimitiveType prim;
    RwFrustumPlane *plane;
    RwUInt32 count;
    switch (session->objType) {
    case rxOBJTYPE_WORLDSECTOR: {
        RpWorldSector *sector = session->sourceObject.worldSector;
        header = sector->mesh;
        if (!header->numMeshes)
            return TRUE;
        session->inFrustum = rwSPHEREINSIDE;
        plane = RWPLUGIN(rxCameraExt, CURRENT_CAMERA, skyCameraExt)->planes;
        for (count = 6; count--; plane++) {
            RwV3d corner;
            RwV3d *box = &sector->boundingBox.sup;
            corner.x = box[1 - plane->closestX].x;
            corner.y = box[1 - plane->closestY].y;
            corner.z = box[1 - plane->closestZ].z;
            if (DOT(corner, plane->plane.normal) - plane->plane.distance > 0.0f) {
                session->inFrustum = rwSPHEREBOUNDARY;
                break;
            }
        }
        matrix = &CURRENT_CAMERA->viewMatrix;
        break;
    }
    case rxOBJTYPE_ATOMIC: {
        RpAtomic *atomic = session->sourceObject.atomic;
        RwSphere *sphere;
        if (!atomic->geometry)
            return FALSE;
        header = atomic->geometry->mesh;
        if (!header->numMeshes)
            return TRUE;
        session->inFrustum = rwSPHEREINSIDE;
        sphere = _rpAtomicCalcWorldBoundingSphere(atomic);
        plane = RWPLUGIN(rxCameraExt, CURRENT_CAMERA, skyCameraExt)->planes;
        for (count = 6; count--; plane++) {
            if (DOT(sphere->center, plane->plane.normal) - plane->plane.distance > -sphere->radius) {
                session->inFrustum = rwSPHEREBOUNDARY;
                break;
            }
        }
        RwMatrixMultiply(&objectToCamera, RwFrameGetLTM(atomic->object.object.parent),
                         &CURRENT_CAMERA->viewMatrix);
        matrix = &objectToCamera;
        break;
    }
    default:
        return FALSE;
    }
    if (header->flags & rpMESHHEADERTRISTRIP) {
        prim = rwPRIMTYPETRISTRIP;
        session->transType = session->inFrustum == rwSPHEREINSIDE ? skyTransType : skyTransType | SKY_CLIP;
    } else if ((header->flags & rpMESHHEADERTRIFAN) || !(header->flags & rpMESHHEADERPRIMMASK)) {
        prim = rwPRIMTYPETRILIST;
        session->transType = skyTransType | SKY_LIST | (session->inFrustum == rwSPHEREINSIDE ? 0 : SKY_CLIP);
    } else if (header->flags & rpMESHHEADERPOINTLIST) {
        prim = rwPRIMTYPETRISTRIP;
        session->transType = session->inFrustum == rwSPHEREINSIDE ? skyTransType : skyTransType | SKY_CLIP;
    } else {
        prim = rwPRIMTYPELINELIST;
        session->transType = skyTransType | SKY_LINE | SKY_LIST | (session->inFrustum == rwSPHEREINSIDE ? 0 : SKY_CLIP);
    }

    qWordsWritten = 0;
    lightFillPos = (RwReal *)(lightBuffer + 1);
    if (session->objType == rxOBJTYPE_WORLDSECTOR) {
        RpWorldSector *sector = session->sourceObject.worldSector;
        if (((RwObject *)sector)->flags & rpWORLDLIGHT)
            data->lightingCallback(rxOBJTYPE_WORLDSECTOR, sector, &CURRENT_WORLD->surfaceProps, SkyWorldApplyLight);
    } else {
        RpAtomic *atomic = session->sourceObject.atomic;
        if (atomic->geometry->object.flags & rpGEOMETRYLIGHT) {
            ++ourGlobals.lightFrame;
            data->lightingCallback(rxOBJTYPE_ATOMIC, atomic, &FIRST_MESH(header)->material->surfaceProps, SkyWorldApplyLight);
        }
    }
    if (qWordsWritten) {
        *(RwUInt128 *)lightFillPos = nullLightBlock[1];
        ++qWordsWritten;
        lightBuffer[0] = QWORD((DMA_CNT << DMA_ID_SHIFT) | qWordsWritten,
            DWORD(VIF_STCYCL_4, CL_V4_32 | (qWordsWritten << VIF_NUM_SHIFT) | VU_LIGHT_BASE));
        lightFillPos = (RwReal *)lightBuffer;
        ++qWordsWritten;
    } else {
        lightFillPos = (RwReal *)nullLightBlock;
        qWordsWritten = EMPTY_LIGHT_WORDS;
    }
    skyPrim_State |= PRIM_GOURAUD;
    return openVU1SetupPkt(prim, 0, matrix, lightFillPos, qWordsWritten);
}

/* Set up an unlit immediate-mode transform and primitive type. */
RwBool _rwIm3DObjAllInOneCode(RxPS2DMASessionRecord *session, RxNodePS2ObjAllInOneData *data)
{
    RwMatrix objectToCamera, *matrix;
    rwIm3DPoolStash *stash = session->sourceObject.agnostic;
    RwPrimitiveType prim;
    RwMatrix *view = &CURRENT_CAMERA->viewMatrix;
    RwMatrix *ltm = stash->ltm;
    session->inFrustum = rwSPHEREBOUNDARY;
    if (ltm) {
        matrix = &objectToCamera;
        RwMatrixMultiply(matrix, ltm, view);
    } else
        matrix = view;
    if (stash->primType == rwPRIMTYPETRISTRIP) {
        prim = rwPRIMTYPETRISTRIP;
        if (!(stash->flags & rwIM3D_NOCLIP))
            session->transType = skyTransType | SKY_CLIP;
        else
            session->transType = skyTransType;
    } else if (stash->primType == rwPRIMTYPETRILIST || stash->primType == rwPRIMTYPETRIFAN) {
        prim = rwPRIMTYPETRILIST;
        if (stash->flags & rwIM3D_NOCLIP)
            session->transType = skyTransType | SKY_LIST;
        else
            session->transType = skyTransType | SKY_LIST | SKY_CLIP;
    } else if (stash->primType == rwPRIMTYPEPOINTLIST) {
        prim = rwPRIMTYPETRISTRIP;
        if (stash->flags & rwIM3D_NOCLIP)
            session->transType = skyTransType;
        else
            session->transType = skyTransType | SKY_CLIP;
    } else {
        prim = rwPRIMTYPELINELIST;
        if (stash->flags & rwIM3D_NOCLIP)
            session->transType = skyTransType | SKY_LIST | SKY_LINE;
        else
            session->transType = skyTransType | SKY_LIST | SKY_LINE | SKY_CLIP;
    }
    qWordsWritten = EMPTY_LIGHT_WORDS;
    lightFillPos = (RwReal *)nullLightBlock;
    return openVU1SetupPkt(prim, 0, matrix, lightFillPos, qWordsWritten);
}

/* Construct a packet for each mesh and dispatch it to the selected material stage. */
static RwBool PS2ObjAllInOneNodeBody(RxPipelineNode *node, void *object, RxPS2ObjectType type)
{
    RxPS2DMASessionRecord session;
    RxPS2Mesh ps2Mesh;
    RxNodePS2ObjAllInOneData *data = node->privateData;
    RpInterpolator *interpolator = NULL;
    RpGeometry *geometry = NULL;
    RpMeshHeader *header = NULL;
    RxPipeline *fallback;
    rxMeshCache *cache = NULL;
    RpMesh *mesh;
    RwInt32 vertices;
    RwUInt32 i;

    session.objType = type;
    session.sourceObject.agnostic = object;
    if (type == rxOBJTYPE_WORLDSECTOR)
        vertices = session.sourceObject.worldSector->numVertices;
    else {
        geometry = session.sourceObject.atomic->geometry;
        vertices = RpGeometryGetNumVertices(geometry);
    }
    if (vertices <= 0)
        return TRUE;
    fallback = RpMaterialGetDefaultRenderPipeline();
    _rwRabinsObjAllInOneCode(&session, data);
    switch (type) {
    case rxOBJTYPE_WORLDSECTOR:
        header = session.sourceObject.worldSector->mesh;
        cache = *rpObjectGetMeshCache(MESHCACHE(object, rwPip2WorldSectorOffset), header->numMeshes);
        break;
    case rxOBJTYPE_ATOMIC:
        interpolator = RpAtomicGetInterpolator(object);
        header = geometry->mesh;
        if (RpGeometryGetNumMorphTargets(geometry) != 1)
            cache = *rpObjectGetMeshCache(MESHCACHE(object, rwPip2AtomicOffset), header->numMeshes);
        else
            cache = *rpObjectGetMeshCache(MESHCACHE(geometry, rwPip2GeometryOffset), header->numMeshes);
        break;
    }
    mesh = (RpMesh *)(header + 1);
    for (i = 0; i < header->numMeshes; i++, mesh++) {
        RxPipeline *pipe = fallback;
        RxPacket *packet;
        if (!data->groupMeshes && mesh->material->pipeline)
            pipe = mesh->material->pipeline;
        packet = RxPacketCreate(node);
        _rwInitMeshPacket(packet, node, &session, &ps2Mesh, mesh, &cache->entries[i]);
        if (data->groupMeshes)
            dispatchPacket(node, 0);
        else
            dispatchPipeline(pipe);
    }
    if (type == rxOBJTYPE_ATOMIC) {
        geometry->lockedSinceLastInst = 0;
        interpolator->flags &= ~rpINTERPOLATORDIRTYINSTANCE;
    }
    return TRUE;
}

/* Return the object stage definition for sectors or atomics. */
RxNodeDefinition *RxNodeDefinitionGetPS2ObjAllInOne(RxPS2ObjectType type)
{
    RxNodeDefinition *def = NULL;
    static RxClusterRef nodeClusters[] = {
        {&RxClPS2DMASessionRecord, rxCLFORCEPRESENT, 0},
        {&RxClPS2Mesh, rxCLFORCEPRESENT, 0}
    };
    static RxClusterValidityReq nodeReqs[] = {rxCLREQ_DONTWANT, rxCLREQ_DONTWANT};
    static RxClusterValid N1outcl1[] = {rxCLVALID_VALID, rxCLVALID_VALID};
    static RxOutputSpec N1OutputsWorldSector[] = {
        {"PS2ObjWorldSectorAllInOneOut", N1outcl1, rxCLVALID_NOCHANGE}
    };
    static RxNodeDefinition nodePS2ObjWorldSectorAllInOneCSL = {
        "PS2ObjWorldSectorAllInOne.csl",
        {PS2ObjAllInOneWorldSectorNodeBody, NULL, NULL, _rwPS2ObjAllInOnePipelineNodeInit},
        {2, nodeClusters, nodeReqs, 1, N1OutputsWorldSector},
        sizeof(RxNodePS2ObjAllInOneData), rxNODEDEFCONST, 0
    };
    static RxOutputSpec N1OutputsAtomic[] = {
        {"PS2ObjAtomicAllInOneOut", N1outcl1, rxCLVALID_NOCHANGE}
    };
    static RxNodeDefinition nodePS2ObjAtomicAllInOneCSL = {
        "PS2ObjAtomicAllInOne.csl",
        {PS2ObjAllInOneAtomicNodeBody, NULL, NULL, _rwPS2ObjAllInOnePipelineNodeInit},
        {2, nodeClusters, nodeReqs, 1, N1OutputsAtomic},
        sizeof(RxNodePS2ObjAllInOneData), rxNODEDEFCONST, 0
    };
    switch (type) {
    case rxOBJTYPE_WORLDSECTOR:
        def = &nodePS2ObjWorldSectorAllInOneCSL;
        break;
    case rxOBJTYPE_ATOMIC:
        def = &nodePS2ObjAtomicAllInOneCSL;
        break;
    default:
        break;
    }
    return def;
}

/* Select whether to dispatch meshes through the shared node output. */
RxPipelineNode *RxPipelineNodePS2ObjAllInOneSetGrouping(RxPipelineNode *node, RwBool group)
{
    RxNodePS2ObjAllInOneData *data = node->privateData;
    data->groupMeshes = group;
    return node;
}

/* Replace the lighting callback on this object node. */
void RxPipelineNodePS2ObjAllInOneSetLighting(RxPipelineNode *node, rxWorldLightingCallback callback)
{
    RxNodePS2ObjAllInOneData *data = node->privateData;
    data->lightingCallback = callback;
}

/* Start with per-material dispatch and the default lighting callback. */
RwBool _rwPS2ObjAllInOnePipelineNodeInit(RxPipelineNode *node)
{
    RxNodePS2ObjAllInOneData *data = node->privateData;
    data->groupMeshes = FALSE;
    data->lightingCallback = _rxWorldLightingDefaultCallback;
    return TRUE;
}

/* Bind the session and mesh records to the outgoing packet. */
RxPacket *_rwInitMeshPacket(RxPacket *packet, RxPipelineNode *node, RxPS2DMASessionRecord *session,
                            RxPS2Mesh *ps2Mesh, RpMesh *mesh, RwResEntry **slot)
{
    RxCluster *sessionCluster = RxClusterLockWrite(packet, 0, node);
    RxCluster *meshCluster = RxClusterLockWrite(packet, 1, node);
    RxClusterSetExternalData(sessionCluster, session, sizeof(*session), 1);
    ps2Mesh->mesh = mesh;
    ps2Mesh->cacheEntryRef = slot;
    RxClusterSetExternalData(meshCluster, ps2Mesh, sizeof(*ps2Mesh), 1);
    meshCluster->flags |= CLUSTER_EXTERNAL | CLUSTER_MODIFIED;
    meshCluster->numUsed = 1;
    return packet;
}

/* Enumerate applicable lights, transforming atomic lighting to local space. */
void _rxWorldLightingDefaultCallback(RxPS2ObjectType type, void *object,
                                     RwSurfaceProperties *surface, rxWorldApplyLightFunc apply)
{
    if (type == rxOBJTYPE_WORLDSECTOR) {
        if (((RwObject *)object)->flags & rpWORLDLIGHT) {
            RwSurfaceProperties *props = surface;
            _rpWorldForAllGlobalLights(_sectorDoApplyLight, &props);
            _rpWorldSectorForAllLocalLights(object, _sectorDoApplyLight, &props);
        }
    } else {
        RpAtomic *atomic = object;
        if (ourGlobals.curWorld && (atomic->geometry->object.flags & rpGEOMETRYLIGHT)) {
            rxLightContext ctx;
            RwLLLink *link;
            RwFrame *frame = atomic->object.object.parent;
            RwMatrix *ltm = RwFrameGetLTM(frame);
            RwMatrixInvert(&ctx.inverse, ltm);
            ctx.scale = 1.0f;
            ctx.surface = surface;
            _rpWorldForAllGlobalLights(_atomicDoApplyLight, &ctx);
            SECTORS_OF(atomic, link)
                _rpWorldSectorForAllLocalLights(SECTOR_AT(link), _atomicDoApplyLightFrame, &ctx);
        }
    }
}

/* Apply lights that illuminate world geometry. */
static RpLight *_sectorDoApplyLight(RpLight *light, void *data)
{
    if (light->object.object.flags & rpLIGHTLIGHTWORLD)
        SkyWorldApplyLight(light, NULL, 1.0f, *(RwSurfaceProperties **)data);
    return light;
}

/* Apply a global light to an atomic. */
static RpLight *_atomicDoApplyLight(RpLight *light, void *data)
{
    rxLightContext *ctx = data;
    if (light->object.object.flags & rpLIGHTLIGHTATOMICS)
        SkyWorldApplyLight(light, &ctx->inverse, ctx->scale, ctx->surface);
    return light;
}

/* Avoid applying a local light twice when sectors overlap. */
static RpLight *_atomicDoApplyLightFrame(RpLight *light, void *data)
{
    rxLightContext *ctx = data;
    if (light->lightFrame != ourGlobals.lightFrame) {
        if (light->object.object.flags & rpLIGHTLIGHTATOMICS)
            SkyWorldApplyLight(light, &ctx->inverse, ctx->scale, ctx->surface);
        light->lightFrame = ourGlobals.lightFrame;
    }
    return light;
}

/* Dispatch the WorldSector input to the shared object stage. */
static RwBool PS2ObjAllInOneWorldSectorNodeBody(RxPipelineNode *node, const RxPipelineNodeParam *params)
{
    return PS2ObjAllInOneNodeBody(node, params->dataParam, rxOBJTYPE_WORLDSECTOR);
}

/* Dispatch the Atomic input to the shared object stage. */
static RwBool PS2ObjAllInOneAtomicNodeBody(RxPipelineNode *node, const RxPipelineNodeParam *params)
{
    return PS2ObjAllInOneNodeBody(node, params->dataParam, rxOBJTYPE_ATOMIC);
}
