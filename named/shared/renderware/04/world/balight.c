#include "rwprivate.h"

static RwPluginRegistry lightTKList = { sizeof(RpLight), sizeof(RpLight) };
static RwModuleInfo lightModule;
#define rpLIGHTTYPESHIFT 16
#define LIGHTGLOBALS MODULEGLOBALS(rpLightGlobals, lightModule)

static void LightTidyDestroyLight(void *object, void *data);
static RwObjectHasFrame *LightSync(RwObjectHasFrame *object);

/* Convert the five floating-point fields individually. */
static inline void LightFromFloat(RpLightChunkInfo *info)
{
    RwMemFloat32ToReal(&info->radius, sizeof(RwReal));
    RwMemFloat32ToReal(&info->red, sizeof(RwReal));
    RwMemFloat32ToReal(&info->green, sizeof(RwReal));
    RwMemFloat32ToReal(&info->blue, sizeof(RwReal));
    RwMemFloat32ToReal(&info->minusCosAngle, sizeof(RwReal));
}

#define LIGHTACHROMATIC(light) \
    ((light)->color.red == (light)->color.green && (light)->color.red == (light)->color.blue)

#define LIGHTSIZE(light) (sizeof(RpLightChunkInfo) + 2 * rwCHUNKHEADERSIZE + \
                          rwPluginRegistryGetSize(&lightTKList, light))

/* Pack the light parameters and write them before the extension data. */
const RpLight *RpLightStreamWrite(const RpLight *light, RwStream *stream)
{
    RpLightChunkInfo info;

    if (!WRITEHEADER(stream, rwID_LIGHT, LIGHTSIZE(light)))
        return NULL;
    if (!WRITEHEADER(stream, rwID_STRUCT, sizeof(info)))
        return NULL;

    info.radius = light->radius;
    info.red = light->color.red;
    info.green = light->color.green;
    info.blue = light->color.blue;
    info.minusCosAngle = light->minusCosAngle;
    info.typeAndFlags = (RpLightGetType(light) << rpLIGHTTYPESHIFT) | RpLightGetFlags(light);
    RwMemRealToFloat32(&info.radius, sizeof(RwReal));
    RwMemRealToFloat32(&info.red, sizeof(RwReal));
    RwMemRealToFloat32(&info.green, sizeof(RwReal));
    RwMemRealToFloat32(&info.blue, sizeof(RwReal));
    RwMemRealToFloat32(&info.minusCosAngle, sizeof(RwReal));
    RwMemLittleEndian32(&info, sizeof(info));
    if (!RwStreamWrite(stream, &info, sizeof(info)))
        return NULL;
    if (!rwPluginRegistryWriteDataChunks(&lightTKList, stream, light))
        return NULL;
    return light;
}

/* Load a light, converting the older cone representation when necessary. */
RpLight *RpLightStreamRead(RwStream *stream)
{
    RpLightChunkInfo info;
    RwUInt32 size, version;
    RpLight *light;

    if (RwStreamFindChunk(stream, rwID_STRUCT, &size, &version)) {
        if (VALIDVERSION(version)) {
            memset(&info, 0, sizeof(info));
            if (RwStreamRead(stream, &info, size) != size)
                return NULL;
            RwMemNative32(&info, sizeof(info));
            light = RpLightCreate((info.typeAndFlags >> rpLIGHTTYPESHIFT) & rwOBJECTTYPEMASK);
            if (!light)
                return NULL;
            LightFromFloat(&info);
            light->radius = info.radius;
            light->color.red = info.red;
            light->color.green = info.green;
            light->color.blue = info.blue;
            if (version < rpLIGHTCOSVERSION) {
                RwReal tangent = info.minusCosAngle;
                light->minusCosAngle = -sqrtf(1.0f / (tangent * tangent + 1.0f));
            } else {
                light->minusCosAngle = info.minusCosAngle;
            }
            if (LIGHTACHROMATIC(light))
                light->object.object.privateFlags = rpLIGHTPRIVATENOCHROMA;
            else
                light->object.object.privateFlags = 0;
            RpLightSetFlags(light, info.typeAndFlags & rwOBJECTFLAGSMASK);
            if (!rwPluginRegistryReadDataChunks(&lightTKList, stream, light))
                return NULL;
            return light;
        } else {
            WORLDERROR(E_RW_BADVERSION);
            return NULL;
        }
    }
    return NULL;
}

/* Allocate the per-engine pool for light objects. */
void *_rpLightOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    lightModule.globalsOffset = offset;
    LIGHTGLOBALS->lightFreeList = RwFreeListCreate(lightTKList.sizeOfStruct, rwOBJECTSBLOCK, 0);
    if (LIGHTGLOBALS->lightFreeList) {
        lightModule.numInstances++;
        return instance;
    }
    return NULL;
}

/* Release the engine's light pool. */
void *_rpLightClose(void *instance, RwInt32 offset, RwInt32 size)
{
    RwFreeListForAllUsed(LIGHTGLOBALS->lightFreeList, LightTidyDestroyLight, NULL);
    RwFreeListDestroy(LIGHTGLOBALS->lightFreeList);
    LIGHTGLOBALS->lightFreeList = NULL;
    lightModule.numInstances--;
    return instance;
}

/* Report the obsolete state query and issue a new counter value. */
RwUInt32 _rpLightGetState(const RpLight *light)
{
    static RwUInt32 stateCount;
    WORLDERROR(E_RW_REDUNDANT_FUNCTION);
    return stateCount++;
}

/* Allocate a white light with both world and atomic lighting enabled. */
RpLight *RpLightCreate(RwInt32 type)
{
    RpLight *light = RwFreeListAlloc(LIGHTGLOBALS->lightFreeList);

    if (!light)
        return NULL;
    RwObjectInitialize(&light->object.object, rpLIGHT, type, 0, rpLIGHTPRIVATENOCHROMA);
    light->object.sync = LightSync;
    light->radius = 0.0f;
    light->color.red = 1.0f;
    light->color.green = 1.0f;
    light->color.blue = 1.0f;
    light->color.alpha = 1.0f;
    RwLinkListInitialize(&light->WorldSectorsInLight);
    light->minusCosAngle = 1.0f;
    RwLLLinkInitialize(&light->inWorld);
    light->lightFrame = RwEngineInstance->lightFrame - 1;
    light->object.object.flags = rpLIGHTLIGHTATOMICS | rpLIGHTLIGHTWORLD;
    rwPluginRegistryInitObject(&lightTKList, light);
    return light;
}

/* Release plugin and frame links before returning the light to its pool. */
RwBool RpLightDestroy(RpLight *light)
{
    rwPluginRegistryDeInitObject(&lightTKList, light);
    rwObjectHasFrameReleaseFrame(&light->object);
    RwFreeListFree(LIGHTGLOBALS->lightFreeList, light);
    return TRUE;
}

/* Attach the light to a frame. */
RpLight *RpLightSetFrame(RpLight *light, RwFrame *frame)
{
    rwObjectHasFrameSetFrame(&light->object, frame);
    return light;
}

/* Get the attached frame. */
RwFrame *RpLightGetFrame(const RpLight *light)
{
    return light->object.object.parent;
}

/* Return the light subtype. */
RwInt32 RpLightGetType(const RpLight *light)
{
    return light->object.object.subType;
}

/* Select which objects the light affects. */
RpLight *RpLightSetFlags(RpLight *light, RwUInt32 flags)
{
    light->object.object.flags = flags;
    return light;
}

/* Return the lighting flags. */
RwUInt32 RpLightGetFlags(const RpLight *light)
{
    return light->object.object.flags;
}

/* Return the light's radius. */
RwReal RpLightGetRadius(const RpLight *light)
{
    return light->radius;
}

/* Change the radius and request a frame update if attached. */
RpLight *RpLightSetRadius(RpLight *light, RwReal radius)
{
    RwFrame *frame = RpLightGetFrame(light);
    light->radius = radius;
    if (frame)
        RwFrameUpdateObjects(frame);
    return light;
}

/* Return the light's color. */
const RwRGBAReal *RpLightGetColor(const RpLight *light)
{
    return &light->color;
}

/* Store the color and record whether the RGB channels are equal. */
RpLight *RpLightSetColor(RpLight *light, const RwRGBAReal *color)
{
    light->color = *color;
    if (LIGHTACHROMATIC(light))
        light->object.object.privateFlags = rpLIGHTPRIVATENOCHROMA;
    else
        light->object.object.privateFlags = 0;
    return light;
}

/* Recover the angle from the stored negative cosine. */
RwReal RpLightGetConeAngle(const RpLight *light)
{
    return acosf(-light->minusCosAngle);
}

/* Store the negative cosine of the cone angle. */
RpLight *RpLightSetConeAngle(RpLight *light, RwReal angle)
{
    light->minusCosAngle = -cosf(angle);
    return light;
}

/* Count the structure and extension chunks. */
RwUInt32 RpLightStreamGetSize(const RpLight *light)
{
    return LIGHTSIZE(light);
}

/* Read the fixed light fields and account for the whole structure chunk. */
RpLightChunkInfo *RpLightChunkInfoRead(RwStream *stream,
    RpLightChunkInfo *info, RwInt32 *bytesRead)
{
    RwUInt32 size;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, NULL))
        return NULL;
    memset(info, 0, sizeof(*info));
    if (RwStreamRead(stream, info, sizeof(*info)) != sizeof(*info))
        return NULL;
    *bytesRead = size + rwCHUNKHEADERSIZE;
    RwStreamSkip(stream, size - sizeof(*info));
    RwMemNative32(info, size);
    LightFromFloat(info);
    return info;
}

/* Reserve plugin storage on each light. */
RwInt32 RpLightRegisterPlugin(RwInt32 size, RwUInt32 pluginID,
    RwPluginObjectConstructor construct, RwPluginObjectDestructor destruct,
    RwPluginObjectCopy copy)
{
    return rwPluginRegistryAddPlugin(&lightTKList, size, pluginID, construct, destruct, copy);
}

/* Install stream callbacks for a light plugin. */
RwInt32 RpLightRegisterPluginStream(RwUInt32 pluginID,
    RwPluginDataChunkReadCallBack readCB, RwPluginDataChunkWriteCallBack writeCB,
    RwPluginDataChunkGetSizeCallBack sizeCB)
{
    return rwPluginRegistryAddPluginStream(&lightTKList, pluginID, readCB, writeCB, sizeCB);
}

/* Install a callback that also runs when the plugin chunk is absent. */
RwInt32 RpLightSetStreamAlwaysCallBack(RwUInt32 pluginID,
    RwPluginDataChunkAlwaysCallBack alwaysCB)
{
    return rwPluginRegistryAddPluginStreamAlwaysCB(&lightTKList, pluginID, alwaysCB);
}

/* Locate a plugin's data in the light. */
RwInt32 RpLightGetPluginOffset(RwUInt32 pluginID)
{
    return rwPluginRegistryGetPluginOffset(&lightTKList, pluginID);
}

/* This build accepts all light plugin layouts. */
RwBool RpLightValidatePlugins(const RpLight *light)
{
    return TRUE;
}

/* Destroy a light still in use at shutdown. */
static void LightTidyDestroyLight(void *object, void *data)
{
    RpLightDestroy(object);
}

/* Leave the light unchanged during frame synchronization. */
static RwObjectHasFrame *LightSync(RwObjectHasFrame *object)
{
    return object;
}
