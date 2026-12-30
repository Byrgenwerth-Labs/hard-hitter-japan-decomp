#include "rwprivate.h"

#define IN_OBJECT_VERTICES 0
#define IN_CAMERA_VERTICES 1
#define IN_SCREEN_VERTICES 2
#define IN_MESH_STATE      3
#define OUT_VISIBLE        0
#define OUT_ALL_CLIPPED    1

#define OBJECT_VERTEX ((RxObjSpace3DVertex *)objects->currentData)
#define CAMERA_VERTEX ((RxCamSpace3DVertex *)cameras->currentData)
#define SCREEN_VERTEX (((RxScrSpace2DVertex *)screens->currentData)->u.els)

#define SET_CAMERA_COLOR(dst, src) do { \
    (dst)->red = (src)->red; \
    (dst)->green = (src)->green; \
    (dst)->blue = (src)->blue; \
    (dst)->alpha = (src)->alpha; \
} while (0)

#define SET_SCREEN_COLOR(vertex, src) do { \
    (vertex).color.red = (src)->red; \
    (vertex).color.green = (src)->green; \
    (vertex).color.blue = (src)->blue; \
    (vertex).color.alpha = (src)->alpha; \
} while (0)

/* Store the packet's camera color and the device vertex color. */
static __inline__ void setVertexColor(RxCluster *objects, RxCluster *cameras, RxCluster *screens,
                                      RwBool colored, RwBool prelit, RwRGBA *color)
{
    if (prelit || colored)
    {
        *color = OBJECT_VERTEX->c.color;
        SET_CAMERA_COLOR(&CAMERA_VERTEX->col, color);
    }
    else
    {
        RxCamSpace3DVertex *camera = CAMERA_VERTEX;
        camera->col.red = 0.0f;
        camera->col.green = 0.0f;
        camera->col.blue = 0.0f;
        camera->col.alpha = 255.0f;
    }
    SET_SCREEN_COLOR(SCREEN_VERTEX, color);
}

#define CLIP_FLAGS(x, y, z, limit) \
    (((z) < gClipInfo.nearPlane ? rwZLOCLIP : (z) > gClipInfo.farPlane ? rwZHICLIP : 0) | \
     ((y) < 0.0f ? rwYLOCLIP : (y) > (limit) ? rwYHICLIP : 0) | \
     ((x) < 0.0f ? rwXLOCLIP : (x) > (limit) ? rwXHICLIP : 0))

/* Transform and project the vertex packet using parallel projection. */
static RwBool TransformNodeParallel(RxPipelineNode *node, RwCamera *camera)
{
    RwRaster *raster = RwCameraGetRaster(camera);
    RxPacket *packet;
    RxCluster *objects, *cameras, *screens, *meshes;
    RxMeshStateVector *mesh;
    RwBool colored, prelit, textured;
    RwV3d pos;
    RwRGBA color;
    RwMatrix *matrix;
    RwInt32 flagsOr, flagsAnd;
    RwInt32 count;
    RwUInt32 objStride, camStride, scrStride;

    gClipInfo.offsetX = raster->nOffsetX;
    gClipInfo.offsetY = raster->nOffsetY;
    gClipInfo.width = RwRasterGetWidth(raster);
    gClipInfo.height = RwRasterGetHeight(raster);
    gClipInfo.farPlane = camera->farPlane;
    gClipInfo.nearPlane = camera->nearPlane;
    gClipInfo.zScale = camera->zScale;
    gClipInfo.zShift = camera->zShift;

    packet = receivePacket();
    colored = FALSE;
    prelit = FALSE;
    objects = readCluster(packet, IN_OBJECT_VERTICES);
    cameras = RxClusterLockWrite(packet, IN_CAMERA_VERTICES, node);
    screens = RxClusterLockWrite(packet, IN_SCREEN_VERTICES, node);
    meshes = RxClusterLockWrite(packet, IN_MESH_STATE, node);
    mesh = meshes->currentData;
    if (!mesh->NumVertices)
        return TRUE;

    cameras = RxClusterInitializeData(cameras, mesh->NumVertices, sizeof(RxCamSpace3DVertex));
    screens = RxClusterInitializeData(screens, mesh->NumVertices, sizeof(RxScrSpace2DVertex));
    matrix = &mesh->Obj2Cam;
    count = mesh->NumVertices;
    if (mesh->Flags & rxGEOMETRY_COLORED)
        colored = TRUE;
    else if (mesh->Flags & rxGEOMETRY_PRELIT)
        prelit = TRUE;
    else
        color = mesh->MatCol;
    if (mesh->Flags & rxGEOMETRY_TEXTURED)
        textured = TRUE;
    else
        textured = FALSE;

    flagsOr = 0;
    flagsAnd = -1;
    objStride = objects->stride;
    camStride = cameras->stride;
    scrStride = screens->stride;
    while (count--)
    {
        RwReal x, y, z;
        RxCamSpace3DVertex *vertex;
        pos = OBJECT_VERTEX->objVertex;
        x = pos.x * matrix->right.x + pos.y * matrix->up.x + pos.z * matrix->at.x + matrix->pos.x;
        y = pos.x * matrix->right.y + pos.y * matrix->up.y + pos.z * matrix->at.y + matrix->pos.y;
        z = pos.x * matrix->right.z + pos.y * matrix->up.z + pos.z * matrix->at.z + matrix->pos.z;
        vertex = CAMERA_VERTEX;
        vertex->cameraVertex.x = x;
        vertex->cameraVertex.y = y;
        vertex->cameraVertex.z = z;
        setVertexColor(objects, cameras, screens, colored, prelit, &color);

        CAMERA_VERTEX->clipFlags = CLIP_FLAGS(x, y, z, 1.0f);
        flagsOr |= CAMERA_VERTEX->clipFlags;
        flagsAnd &= CAMERA_VERTEX->clipFlags;
        if (!CAMERA_VERTEX->clipFlags)
        {
            SCREEN_VERTEX.camVertex_z = z;
            SCREEN_VERTEX.recipZ = 1.0f;
            SCREEN_VERTEX.scrVertex.x = x * gClipInfo.width + gClipInfo.offsetX;
            SCREEN_VERTEX.scrVertex.y = y * gClipInfo.height + gClipInfo.offsetY;
            SCREEN_VERTEX.scrVertex.z = z * gClipInfo.zScale + gClipInfo.zShift;
            if (textured)
            {
                RwReal u = OBJECT_VERTEX->u, v = OBJECT_VERTEX->v;
                CAMERA_VERTEX->u = u;
                CAMERA_VERTEX->v = v;
                SCREEN_VERTEX.u = u;
                SCREEN_VERTEX.v = v;
            }
        }
        else
        {
            if (textured)
            {
                RwReal u = OBJECT_VERTEX->u, v = OBJECT_VERTEX->v;
                CAMERA_VERTEX->u = u;
                CAMERA_VERTEX->v = v;
            }
            SCREEN_VERTEX.recipZ = 0.0f;
            SCREEN_VERTEX.scrVertex.z = 0.0f;
        }
        objects->currentData = (RwUInt8 *)objects->currentData + objStride;
        cameras->currentData = (RwUInt8 *)cameras->currentData + camStride;
        screens->currentData = (RwUInt8 *)screens->currentData + scrStride;
    }
    screens->numUsed = mesh->NumVertices;
    cameras->numUsed = mesh->NumVertices;
    mesh->ClipFlagsOr = flagsOr;
    mesh->ClipFlagsAnd = flagsAnd;
    if (flagsAnd)
        dispatchPacket(node, OUT_ALL_CLIPPED);
    else
        dispatchPacket(node, OUT_VISIBLE);
    return TRUE;
}

/* Transform and project the vertex packet using perspective projection. */
static RwBool TransformNodePerspective(RxPipelineNode *node, RwCamera *camera)
{
    RwRaster *raster = RwCameraGetRaster(camera);
    RxPacket *packet;
    RxCluster *objects, *cameras, *screens, *meshes;
    RxMeshStateVector *mesh;
    RwBool colored, prelit, textured;
    RwV3d pos;
    RwRGBA color;
    RwMatrix *matrix;
    RwInt32 flagsOr, flagsAnd;
    RwInt32 count;
    RwUInt32 objStride, camStride, scrStride;

    gClipInfo.offsetX = raster->nOffsetX;
    gClipInfo.offsetY = raster->nOffsetY;
    gClipInfo.width = RwRasterGetWidth(raster);
    gClipInfo.height = RwRasterGetHeight(raster);
    gClipInfo.farPlane = camera->farPlane;
    gClipInfo.nearPlane = camera->nearPlane;
    gClipInfo.zScale = camera->zScale;
    gClipInfo.zShift = camera->zShift;

    packet = receivePacket();
    colored = FALSE;
    prelit = FALSE;
    objects = readCluster(packet, IN_OBJECT_VERTICES);
    cameras = RxClusterLockWrite(packet, IN_CAMERA_VERTICES, node);
    screens = RxClusterLockWrite(packet, IN_SCREEN_VERTICES, node);
    meshes = RxClusterLockWrite(packet, IN_MESH_STATE, node);
    mesh = meshes->currentData;
    if (!mesh->NumVertices)
        return TRUE;

    cameras = RxClusterInitializeData(cameras, mesh->NumVertices, sizeof(RxCamSpace3DVertex));
    screens = RxClusterInitializeData(screens, mesh->NumVertices, sizeof(RxScrSpace2DVertex));
    matrix = &mesh->Obj2Cam;
    count = mesh->NumVertices;
    if (mesh->Flags & rxGEOMETRY_COLORED)
        colored = TRUE;
    else if (mesh->Flags & rxGEOMETRY_PRELIT)
        prelit = TRUE;
    else
        color = mesh->MatCol;
    if (mesh->Flags & rxGEOMETRY_TEXTURED)
        textured = TRUE;
    else
        textured = FALSE;

    flagsOr = 0;
    flagsAnd = -1;
    objStride = objects->stride;
    camStride = cameras->stride;
    scrStride = screens->stride;
    while (count--)
    {
        RwReal x, y, z;
        RxCamSpace3DVertex *vertex;
        pos = OBJECT_VERTEX->objVertex;
        x = pos.x * matrix->right.x + pos.y * matrix->up.x + pos.z * matrix->at.x + matrix->pos.x;
        y = pos.x * matrix->right.y + pos.y * matrix->up.y + pos.z * matrix->at.y + matrix->pos.y;
        z = pos.x * matrix->right.z + pos.y * matrix->up.z + pos.z * matrix->at.z + matrix->pos.z;
        vertex = CAMERA_VERTEX;
        vertex->cameraVertex.x = x;
        vertex->cameraVertex.y = y;
        vertex->cameraVertex.z = z;
        setVertexColor(objects, cameras, screens, colored, prelit, &color);

        CAMERA_VERTEX->clipFlags = CLIP_FLAGS(x, y, z, z);
        flagsOr |= CAMERA_VERTEX->clipFlags;
        flagsAnd &= CAMERA_VERTEX->clipFlags;
        if (!CAMERA_VERTEX->clipFlags)
        {
            RwReal recipZ = 1.0f / z;
            SCREEN_VERTEX.camVertex_z = z;
            SCREEN_VERTEX.recipZ = recipZ;
            SCREEN_VERTEX.scrVertex.x = x * recipZ * gClipInfo.width + gClipInfo.offsetX;
            SCREEN_VERTEX.scrVertex.y = y * recipZ * gClipInfo.height + gClipInfo.offsetY;
            SCREEN_VERTEX.scrVertex.z = recipZ * gClipInfo.zScale + gClipInfo.zShift;
            if (textured)
            {
                RwReal u = OBJECT_VERTEX->u, v = OBJECT_VERTEX->v;
                CAMERA_VERTEX->u = u;
                CAMERA_VERTEX->v = v;
                SCREEN_VERTEX.u = u;
                SCREEN_VERTEX.v = v;
            }
        }
        else
        {
            if (textured)
            {
                RwReal u = OBJECT_VERTEX->u, v = OBJECT_VERTEX->v;
                CAMERA_VERTEX->u = u;
                CAMERA_VERTEX->v = v;
            }
            SCREEN_VERTEX.recipZ = 0.0f;
            SCREEN_VERTEX.scrVertex.z = 0.0f;
        }
        objects->currentData = (RwUInt8 *)objects->currentData + objStride;
        cameras->currentData = (RwUInt8 *)cameras->currentData + camStride;
        screens->currentData = (RwUInt8 *)screens->currentData + scrStride;
    }
    screens->numUsed = mesh->NumVertices;
    cameras->numUsed = mesh->NumVertices;
    mesh->ClipFlagsOr = flagsOr;
    mesh->ClipFlagsAnd = flagsAnd;
    if (flagsAnd)
        dispatchPacket(node, OUT_ALL_CLIPPED);
    else
        dispatchPacket(node, OUT_VISIBLE);
    return TRUE;
}

static RwBool TransformNode(RxPipelineNode *node, const RxPipelineNodeParam *params);

/* Describe the Transform node and its cluster requirements. */
RxNodeDefinition *RxNodeDefinitionGetTransform(void)
{
    static RxClusterRef N3clofinterest[] = {
        { &RxClObjSpace3DVertices, rxCLALLOWABSENT, 0 },
        { &RxClCamSpace3DVertices, rxCLALLOWABSENT, 0 },
        { &RxClScrSpace2DVertices, rxCLALLOWABSENT, 0 },
        { &RxClMeshState, rxCLALLOWABSENT, 0 }
    };
    static RxClusterValidityReq N3inputreqs[] = {
        rxCLREQ_REQUIRED, rxCLREQ_DONTWANT, rxCLREQ_DONTWANT,
        rxCLREQ_REQUIRED
    };
    static RxClusterValid N3outcl1[] = {
        rxCLVALID_NOCHANGE, rxCLVALID_VALID, rxCLVALID_VALID,
        rxCLVALID_VALID
    };
    static RxClusterValid N3outcl2[] = {
        rxCLVALID_NOCHANGE, rxCLVALID_VALID, rxCLVALID_VALID,
        rxCLVALID_VALID
    };
    static RwChar _TransformOut[] = "TransformOut";
    static RwChar _TransformOut2[] = "TransformOut2";
    static RxOutputSpec N3outputs[] = {
        { _TransformOut, N3outcl1, rxCLVALID_NOCHANGE },
        { _TransformOut2, N3outcl2, rxCLVALID_NOCHANGE }
    };
    static RwChar _Transform_csl[] = "Transform.csl";
    static RxNodeDefinition nodeTransformCSL = {
        _Transform_csl, { TransformNode },
        { 4, N3clofinterest, N3inputreqs, 2, N3outputs },
        0, rxNODEDEFCONST, 0
    };

    return &nodeTransformCSL;
}

/* Choose the transform for the current camera. */
static RwBool TransformNode(RxPipelineNode *node, const RxPipelineNodeParam *params)
{
    RwCamera *camera = CAMERA;
    if (camera->projectionType == rwPERSPECTIVE)
        return TransformNodePerspective(node, camera);
    return TransformNodeParallel(node, camera);
}
