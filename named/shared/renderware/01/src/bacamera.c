#include "rwprivate.h"

#define CAMERA_POOL MODULE_DATA(CameraGlobals, cameraModule)->cameras
#define CAMERA_FRAME(camera) ((RwFrame *)(camera)->object.object.parent)
#define CAMERAS_PER_BLOCK 4
#define CAMERA_TYPE 4
#define FRUSTUM_FACES 6
#define FRUSTUM_CORNERS 8
#define FACE_CORNERS 4
#define DEPTH_MARGIN 0.0001f
#define DEFAULT_NEAR 0.05f
#define DEFAULT_FAR 10.0f
#define DEFAULT_FOG 5.0f

static RwModuleInfo cameraModule;
RwPluginRegistry cameraTKList = { ALIGNED_SIZE(RwCamera), ALIGNED_SIZE(RwCamera) };
static RwObjectHasFrame *CameraSync(RwObjectHasFrame *object);
static RwCamera *CameraEndUpdate(RwCamera *camera);
static RwCamera *CameraBeginUpdate(RwCamera *camera);

#define DOT(a, b) ((a).x * (b).x + (a).y * (b).y + (a).z * (b).z)
#define SCALE(out, a, b) do { \
    (out).x = (a).x * (b); \
    (out).y = (a).y * (b); \
    (out).z = (a).z * (b); \
} while (0)
#define ADD_SCALED(out, a, b) do { \
    (out).x = (out).x + (a).x * (b); \
    (out).y = (out).y + (a).y * (b); \
    (out).z = (out).z + (a).z * (b); \
} while (0)
#define ADD(out, a, b) do { \
    (out).x = (a).x + (b).x; \
    (out).y = (a).y + (b).y; \
    (out).z = (a).z + (b).z; \
} while (0)
#define SUB(out, a, b) do { \
    (out).x = (a).x - (b).x; \
    (out).y = (a).y - (b).y; \
    (out).z = (a).z - (b).z; \
} while (0)
#define NEGATE(out, a) do { \
    (out).x = -(a).x; \
    (out).y = -(a).y; \
    (out).z = -(a).z; \
} while (0)

#define CROSS(out, a, b) do { \
    (out).x = (a).y * (b).z - (a).z * (b).y; \
    (out).y = (a).z * (b).x - (a).x * (b).z; \
    (out).z = (a).x * (b).y - (a).y * (b).x; \
} while (0)

/* Compute a reciprocal magnitude, leaving zero lengths unchanged. */
static inline RwReal inverseLength(RwReal square)
{
    RwReal length = sqrtf(square);
    if (length > 0.0f)
        return 1.0f / length;
    return length;
}

#define NORMALIZE(v) do { \
    RwReal square = DOT(v, v); \
    RwReal inverse = inverseLength(square); \
    SCALE(v, v, inverse); \
} while (0)

/* Read the sign bit of the plane coefficient, including the sign of zero. */
#define CLOSEST(component) ((((const RwSplitBits *)&(component))->nInt >> 31) + 1)

#define FINISH_PLANE(face, point) do { \
    (face).plane.distance = DOT(point, (face).plane.normal); \
    (face).closestX = CLOSEST((face).plane.normal.x); \
    (face).closestY = CLOSEST((face).plane.normal.y); \
    (face).closestZ = CLOSEST((face).plane.normal.z); \
} while (0)

/* Project the four window rays onto the near and far planes and build outward normals. */
static void CameraBuildPerspClipPlanes(RwCamera *camera)
{
    RwMatrix *ltm = &CAMERA_FRAME(camera)->ltm;
    RwFrustumPlane *faces = camera->frustumPlanes;
    RwV3d *corners = camera->frustumCorners;
    RwV3d ray, edge, width, height, offset;
    RwInt32 i;

    SCALE(offset, ltm->right, -camera->viewOffset.x);
    ADD_SCALED(offset, ltm->up, camera->viewOffset.y);
    SCALE(width, ltm->right, camera->viewWindow.x);
    ADD(ray, ltm->at, width);
    SCALE(height, ltm->up, camera->viewWindow.y);
    ADD(ray, ray, height);
    ADD(width, width, width);
    ADD(height, height, height);
    corners[0] = ray;
    SUB(ray, ray, width);
    corners[1] = ray;
    SUB(ray, ray, height);
    corners[2] = ray;
    ADD(ray, ray, width);
    corners[3] = ray;

    for (i = 0; i < FACE_CORNERS; ++i) {
        RwV3d *nearCorner = &corners[i];
        RwV3d *farCorner = &corners[i + FACE_CORNERS];
        SUB(ray, *nearCorner, offset);
        ADD(*nearCorner, offset, ltm->pos);
        ADD_SCALED(*nearCorner, ray, camera->nearPlane);
        ADD(*farCorner, offset, ltm->pos);
        ADD_SCALED(*farCorner, ray, camera->farPlane);
    }

    faces[0].plane.normal = ltm->at;
    FINISH_PLANE(faces[0], corners[4]);
    NEGATE(faces[1].plane.normal, faces[0].plane.normal);
    FINISH_PLANE(faces[1], corners[0]);

    SUB(ray, corners[1], corners[5]);
    SUB(edge, corners[6], corners[5]);
    CROSS(faces[2].plane.normal, ray, edge);
    NORMALIZE(faces[2].plane.normal);
    FINISH_PLANE(faces[2], corners[1]);
    SUB(edge, corners[4], corners[5]);
    CROSS(faces[3].plane.normal, edge, ray);
    NORMALIZE(faces[3].plane.normal);
    FINISH_PLANE(faces[3], corners[1]);

    SUB(ray, corners[3], corners[7]);
    SUB(edge, corners[4], corners[7]);
    CROSS(faces[4].plane.normal, ray, edge);
    NORMALIZE(faces[4].plane.normal);
    FINISH_PLANE(faces[4], corners[3]);
    SUB(edge, corners[6], corners[7]);
    CROSS(faces[5].plane.normal, edge, ray);
    NORMALIZE(faces[5].plane.normal);
    FINISH_PLANE(faces[5], corners[3]);
}

/* Build the world-to-view transform for a perspective projection. */
static RwCamera *CameraBuildPerspViewMatrix(RwCamera *camera)
{
    RwMatrix *ltm = &CAMERA_FRAME(camera)->ltm;
    RwMatrix *view = &camera->viewMatrix;
    RwV3d axis;
    RwReal scale;

    scale = camera->recipViewWindow.x * -0.5f;
    SCALE(axis, ltm->right, scale);
    scale = 0.5f - scale * camera->viewOffset.x;
    ADD_SCALED(axis, ltm->at, scale);
    view->right.x = axis.x;
    view->up.x = axis.y;
    view->at.x = axis.z;
    view->pos.x = 0.5f - (scale + DOT(ltm->pos, axis));

    scale = camera->recipViewWindow.y * -0.5f;
    SCALE(axis, ltm->up, scale);
    scale = scale * camera->viewOffset.y + 0.5f;
    ADD_SCALED(axis, ltm->at, scale);
    view->right.y = axis.x;
    view->up.y = axis.y;
    view->at.y = axis.z;
    view->pos.y = 0.5f - (scale + DOT(ltm->pos, axis));

    view->right.z = ltm->at.x;
    view->up.z = ltm->at.y;
    view->at.z = ltm->at.z;
    view->pos.z = -DOT(ltm->pos, ltm->at);
    RwMatrixUpdate(view);
    return camera;
}

/* Transform the parallel projection's corners and build three pairs of opposing planes. */
static void CameraBuildParallelClipPlanes(RwCamera *camera)
{
    RwMatrix *ltm = &CAMERA_FRAME(camera)->ltm;
    RwV3d *corners = camera->frustumCorners;
    RwFrustumPlane *faces = camera->frustumPlanes;
    RwV3d ray, edge;
    RwReal nearScale = 1.0f - camera->nearPlane;
    RwReal farScale = 1.0f - camera->farPlane;
    RwReal offset;

    corners[0].z = corners[1].z = corners[2].z = corners[3].z = camera->nearPlane;
    corners[4].z = corners[5].z = corners[6].z = corners[7].z = camera->farPlane;
    offset = nearScale * -camera->viewOffset.x;
    corners[0].x = corners[3].x = camera->viewWindow.x + offset;
    corners[1].x = corners[2].x = -camera->viewWindow.x + offset;
    offset = farScale * -camera->viewOffset.x;
    corners[4].x = corners[7].x = camera->viewWindow.x + offset;
    corners[5].x = corners[6].x = -camera->viewWindow.x + offset;
    offset = nearScale * camera->viewOffset.y;
    corners[0].y = corners[1].y = camera->viewWindow.y + offset;
    corners[2].y = corners[3].y = -camera->viewWindow.y + offset;
    offset = farScale * camera->viewOffset.y;
    corners[4].y = corners[5].y = camera->viewWindow.y + offset;
    corners[6].y = corners[7].y = -camera->viewWindow.y + offset;
    RwV3dTransformPoints(corners, corners, FRUSTUM_CORNERS, ltm);

    faces[0].plane.normal = ltm->at;
    FINISH_PLANE(faces[0], corners[4]);
    NEGATE(faces[1].plane.normal, faces[0].plane.normal);
    FINISH_PLANE(faces[1], corners[0]);

    SUB(ray, corners[1], corners[5]);
    SUB(edge, corners[6], corners[5]);
    CROSS(faces[2].plane.normal, ray, edge);
    NORMALIZE(faces[2].plane.normal);
    FINISH_PLANE(faces[2], corners[1]);
    SUB(edge, corners[4], corners[5]);
    CROSS(faces[3].plane.normal, edge, ray);
    NORMALIZE(faces[3].plane.normal);
    FINISH_PLANE(faces[3], corners[1]);
    NEGATE(faces[4].plane.normal, faces[2].plane.normal);
    FINISH_PLANE(faces[4], corners[3]);
    NEGATE(faces[5].plane.normal, faces[3].plane.normal);
    FINISH_PLANE(faces[5], corners[3]);
}

/* Build the world-to-view transform for a parallel projection. */
static RwCamera *CameraBuildParallelViewMatrix(RwCamera *camera)
{
    RwMatrix *ltm = &CAMERA_FRAME(camera)->ltm;
    RwMatrix *view = &camera->viewMatrix;
    RwV3d axis;
    RwReal scale;

    scale = camera->recipViewWindow.x * -0.5f;
    SCALE(axis, ltm->right, scale);
    scale = -(scale * camera->viewOffset.x);
    ADD_SCALED(axis, ltm->at, scale);
    view->right.x = axis.x;
    view->up.x = axis.y;
    view->at.x = axis.z;
    view->pos.x = 0.5f - (scale + DOT(ltm->pos, axis));

    scale = camera->recipViewWindow.y * -0.5f;
    SCALE(axis, ltm->up, scale);
    scale = scale * camera->viewOffset.y;
    ADD_SCALED(axis, ltm->at, scale);
    view->right.y = axis.x;
    view->up.y = axis.y;
    view->at.y = axis.z;
    view->pos.y = 0.5f - (scale + DOT(ltm->pos, axis));

    view->right.z = ltm->at.x;
    view->up.z = ltm->at.y;
    view->at.z = ltm->at.z;
    view->pos.z = -DOT(ltm->pos, ltm->at);
    RwMatrixUpdate(view);
    return camera;
}

/* Map the projected depth interval into the device's usable Z range. */
static inline void updateDepth(RwCamera *camera)
{
    RwReal screenNear = RwIm2DGetNearScreenZ();
    RwReal screenFar = RwIm2DGetFarScreenZ();
    RwReal nearZ, farZ, margin, scale, shift, range;
    switch (camera->projectionType) {
    case rwPARALLEL:
        farZ = camera->farPlane;
        nearZ = camera->nearPlane;
        break;
    case rwPERSPECTIVE:
    default:
        farZ = 1.0f / camera->farPlane;
        nearZ = 1.0f / camera->nearPlane;
        break;
    }
    range = screenFar - screenNear;
    margin = range * DEPTH_MARGIN;
    screenFar -= margin;
    screenNear += margin;
    range = screenFar - screenNear;
    scale = range / (farZ - nearZ);
    shift = ((screenFar + screenNear) - scale * (farZ + nearZ)) * 0.5f;
    camera->zScale = scale;
    camera->zShift = shift;
}

#define CLEAR_MATRIX_FLAGS(m) do { (m)->flags = 0; } while (0)
#define INIT_OBJECT(obj, kind) do { \
    (obj)->type = kind; \
    (obj)->subType = 0; \
    (obj)->flags = 0; \
    (obj)->privateFlags = 0; \
    (obj)->parent = NULL; \
} while (0)
#define INIT_CAMERA_OBJECT(obj) do { \
    INIT_OBJECT(&(obj)->object, CAMERA_TYPE); \
    (obj)->sync = CameraSync; \
} while (0)

/* Allocate a perspective camera with a unit view window. */
RwCamera *RwCameraCreate(void)
{
    RwCamera *camera = GLOBALS->memoryAlloc(CAMERA_POOL);
    if (!camera)
        return NULL;
    INIT_CAMERA_OBJECT(&camera->object);
    camera->beginUpdate = CameraBeginUpdate;
    camera->endUpdate = CameraEndUpdate;
    camera->frameBuffer = NULL;
    camera->zBuffer = NULL;
    camera->projectionType = rwPERSPECTIVE;
    camera->viewOffset.x = camera->viewOffset.y = 0.0f;
    camera->nearPlane = DEFAULT_NEAR;
    camera->farPlane = DEFAULT_FAR;
    camera->fogPlane = DEFAULT_FOG;
    camera->viewWindow.x = camera->viewWindow.y = 1.0f;
    camera->recipViewWindow.x = camera->recipViewWindow.y = 1.0f;
    updateDepth(camera);
    CLEAR_MATRIX_FLAGS(&camera->viewMatrix);
    rwPluginRegistryInitObject(&cameraTKList, camera);
    return camera;
}

/* Copy the projection and plugin state while sharing the frame and rasters. */
RwCamera *RwCameraClone(const RwCamera *camera)
{
    RwCamera *clone = RwCameraCreate();
    if (!clone)
        return NULL;
    rwObjectHasFrameSetFrame(&clone->object, CAMERA_FRAME(camera));
    clone->beginUpdate = camera->beginUpdate;
    clone->endUpdate = camera->endUpdate;
    clone->frameBuffer = camera->frameBuffer;
    clone->zBuffer = camera->zBuffer;
    clone->projectionType = camera->projectionType;
    clone->viewWindow.x = camera->viewWindow.x;
    clone->viewWindow.y = camera->viewWindow.y;
    clone->recipViewWindow.x = camera->recipViewWindow.x;
    clone->recipViewWindow.y = camera->recipViewWindow.y;
    clone->viewOffset.x = camera->viewOffset.x;
    clone->viewOffset.y = camera->viewOffset.y;
    clone->nearPlane = camera->nearPlane;
    clone->farPlane = camera->farPlane;
    clone->fogPlane = camera->fogPlane;
    updateDepth(clone);
    rwPluginRegistryCopyObject(&cameraTKList, clone, camera);
    return clone;
}

/* Invoke the camera's begin-update callback. */
RwCamera *RwCameraBeginUpdate(RwCamera *camera)
{
    return camera->beginUpdate(camera);
}

/* Invoke the camera's end-update callback. */
RwCamera *RwCameraEndUpdate(RwCamera *camera)
{
    return camera->endUpdate(camera);
}

/* Return the camera currently being updated. */
RwCamera *RwCameraGetCurrentCamera(void)
{
    return GLOBALS->curCamera;
}

/* Ask the device to clear the requested camera buffers. */
RwCamera *RwCameraClear(RwCamera *camera, RwRGBA *colour, RwInt32 clearMode)
{
    if (!GLOBALS->stdFunc[STD_CAMERA_CLEAR](camera, colour, clearMode))
        return NULL;
    return camera;
}

/* Present the camera's color raster. */
RwCamera *RwCameraShowRaster(RwCamera *camera, void *pDev, RwUInt32 flags)
{
    if (!RwRasterShowRaster(camera->frameBuffer, pDev, flags))
        return NULL;
    return camera;
}

/* Report obsolete state queries and return successive serial numbers. */
RwInt32 _rwCameraGetState(void)
{
    static RwInt32 stateCount = 0;
    CORE_ERROR((E_RW_REDUNDANT_FUNCTION));
    return stateCount++;
}

/* Release plugins and the frame attachment before returning the camera to its pool. */
RwBool RwCameraDestroy(RwCamera *camera)
{
    rwPluginRegistryDeInitObject(&cameraTKList, camera);
    rwObjectHasFrameReleaseFrame(&camera->object);
    GLOBALS->memoryFree(CAMERA_POOL, camera);
    return TRUE;
}

/* Attach the camera to a frame. */
RwCamera *RwCameraSetFrame(RwCamera *camera, RwFrame *frame)
{
    rwObjectHasFrameSetFrame(&camera->object, frame);
    return camera;
}

/* Return the camera's frame. */
RwFrame *RwCameraGetFrame(const RwCamera *camera)
{
    return CAMERA_FRAME(camera);
}

/* Assign the color buffer. */
RwCamera *RwCameraSetRaster(RwCamera *camera, RwRaster *raster)
{
    camera->frameBuffer = raster;
    return camera;
}

/* Return the color buffer. */
RwRaster *RwCameraGetRaster(const RwCamera *camera)
{
    return camera->frameBuffer;
}

/* Assign the depth buffer. */
RwCamera *RwCameraSetZRaster(RwCamera *camera, RwRaster *raster)
{
    camera->zBuffer = raster;
    return camera;
}

/* Return the depth buffer. */
RwRaster *RwCameraGetZRaster(const RwCamera *camera)
{
    return camera->zBuffer;
}

/* Set the view offset and request a camera update. */
RwCamera *RwCameraSetViewOffset(RwCamera *camera, const RwV2d *viewOffset)
{
    camera->viewOffset = *viewOffset;
    if (CAMERA_FRAME(camera))
        RwFrameUpdateObjects(CAMERA_FRAME(camera));
    return camera;
}

/* Access the view offset. */
const RwV2d *RwCameraGetViewOffset(const RwCamera *camera)
{
    return &camera->viewOffset;
}

/* Set the view window and request a camera update. */
RwCamera *RwCameraSetViewWindow(RwCamera *camera, const RwV2d *viewWindow)
{
    camera->viewWindow = *viewWindow;
    camera->recipViewWindow.x = 1.0f / camera->viewWindow.x;
    camera->recipViewWindow.y = 1.0f / camera->viewWindow.y;
    if (CAMERA_FRAME(camera))
        RwFrameUpdateObjects(CAMERA_FRAME(camera));
    return camera;
}

/* Access the view window. */
const RwV2d *RwCameraGetViewWindow(const RwCamera *camera)
{
    return &camera->viewWindow;
}

/* Select the projection and recalculate the depth mapping. */
RwCamera *RwCameraSetProjection(RwCamera *camera, RwCameraProjection projection)
{
    switch (projection) {
    case rwPERSPECTIVE:
    case rwPARALLEL:
        camera->projectionType = projection;
        if (CAMERA_FRAME(camera))
            RwFrameUpdateObjects(CAMERA_FRAME(camera));
        updateDepth(camera);
        return camera;
    default:
        CORE_ERROR((E_RW_BADPARAM, "Invalid projection type specified"));
        return NULL;
    }
}

/* Return the current projection type. */
RwCameraProjection RwCameraGetProjection(const RwCamera *camera)
{
    return camera->projectionType;
}

/* Access the world-to-view matrix. */
const RwMatrix *RwCameraGetViewMatrix(const RwCamera *camera)
{
    return &camera->viewMatrix;
}

/* Change the near clipping distance and refresh the depth mapping. */
RwCamera *RwCameraSetNearClipPlane(RwCamera *camera, RwReal distance)
{
    camera->nearPlane = distance;
    updateDepth(camera);
    if (CAMERA_FRAME(camera))
        RwFrameUpdateObjects(CAMERA_FRAME(camera));
    return camera;
}

/* Return the near clipping distance. */
RwReal RwCameraGetNearClipPlane(const RwCamera *camera)
{
    return camera->nearPlane;
}

/* Change the far clipping distance and refresh the depth mapping. */
RwCamera *RwCameraSetFarClipPlane(RwCamera *camera, RwReal distance)
{
    camera->farPlane = distance;
    updateDepth(camera);
    if (CAMERA_FRAME(camera))
        RwFrameUpdateObjects(CAMERA_FRAME(camera));
    return camera;
}

/* Return the far clipping distance. */
RwReal RwCameraGetFarClipPlane(const RwCamera *camera)
{
    return camera->farPlane;
}

/* Set the fog distance. */
RwCamera *RwCameraSetFogDistance(RwCamera *camera, RwReal fogDistance)
{
    camera->fogPlane = fogDistance;
    return camera;
}

/* Return the fog distance. */
RwReal RwCameraGetFogDistance(const RwCamera *camera)
{
    return camera->fogPlane;
}

/* Register a camera extension and its lifetime callbacks. */
RwInt32 RwCameraRegisterPlugin(RwInt32 size, RwUInt32 id, RwPluginObjectConstructor ctor,
                              RwPluginObjectDestructor dtor, RwPluginObjectCopy copy)
{
    return rwPluginRegistryAddPlugin(&cameraTKList, size, id, ctor, dtor, copy);
}

/* Find the extension's byte offset in a camera. */
RwInt32 RwCameraGetPluginOffset(RwUInt32 id)
{
    return rwPluginRegistryGetPluginOffset(&cameraTKList, id);
}

/* This build accepts all camera plugin data. */
RwBool RwCameraValidatePlugins(const RwCamera *camera)
{
    return TRUE;
}

/* Classify a sphere by its signed distance to each outward plane. */
RwFrustumTestResult RwCameraFrustumTestSphere(const RwCamera *camera, const RwSphere *sphere)
{
    const RwFrustumPlane *face = camera->frustumPlanes;
    RwFrustumTestResult result = rwSPHEREINSIDE;
    RwInt32 count = FRUSTUM_FACES;
    while (count--) {
        RwReal distance = DOT(sphere->center, face->plane.normal);
        distance -= face->plane.distance;
        if (distance > sphere->radius)
            return rwSPHEREOUTSIDE;
        if (distance > -sphere->radius)
            result = rwSPHEREBOUNDARY;
        ++face;
    }
    return result;
}

/* Destroy the camera free list and release the module. */
void *_rwCameraClose(void *instance, RwInt32 offset, RwInt32 size)
{
    if (CAMERA_POOL) {
        RwFreeListDestroy(CAMERA_POOL);
        CAMERA_POOL = NULL;
    }
    --cameraModule.numInstances;
    return instance;
}

/* Allocate the aligned camera pool including plugin storage. */
void *_rwCameraOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    cameraModule.globalsOffset = offset;
    CAMERA_POOL = RwFreeListCreate(cameraTKList.sizeOfStruct, CAMERAS_PER_BLOCK, RW_ALIGNMENT);
    if (!CAMERA_POOL)
        return NULL;
    ++cameraModule.numInstances;
    return instance;
}

/* Rebuild the view transform, frustum planes and bounding box after a frame change. */
static RwObjectHasFrame *CameraSync(RwObjectHasFrame *object)
{
    RwCamera *camera = (RwCamera *)object;
    if (camera->projectionType == rwPERSPECTIVE) {
        CameraBuildPerspViewMatrix(camera);
        CameraBuildPerspClipPlanes(camera);
    } else {
        CameraBuildParallelViewMatrix(camera);
        CameraBuildParallelClipPlanes(camera);
    }
    RwBBoxCalculate(&camera->frustumBoundBox, camera->frustumCorners, FRUSTUM_CORNERS);
    return object;
}

/* Finish rendering and clear the current camera on success. */
static RwCamera *CameraEndUpdate(RwCamera *camera)
{
    if (GLOBALS->stdFunc[STD_CAMERA_END](NULL, camera, 0)) {
        GLOBALS->curCamera = NULL;
        return camera;
    }
    return NULL;
}

/* Synchronize frames and initialize the rendering pipeline for the camera. */
static RwCamera *CameraBeginUpdate(RwCamera *camera)
{
    GLOBALS->curCamera = camera;
    rwFrameSyncDirty();
    if (GLOBALS->stdFunc[STD_CAMERA_BEGIN](NULL, camera, 0)) {
        _rwPipeInitForCamera(camera);
        return camera;
    }
    return NULL;
}
