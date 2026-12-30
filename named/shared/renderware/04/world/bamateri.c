#include "rwprivate.h"

static RwPluginRegistry materialTKList = { sizeof(RpMaterial), sizeof(RpMaterial) };
static RwSurfaceProperties defaultSurfaceProperties = { 1.0f, 1.0f, 1.0f };
static RwModuleInfo materialModule;
#define MATERIALGLOBALS MODULEGLOBALS(rpMaterialGlobals, materialModule)

/* Initialize an allocated material and its plugins. */
static inline RpMaterial *MaterialInitialize(RpMaterial *material)
{
    RwRGBA color;
    material->refCount = 1;
    color.red = rwMAXCHANNEL;
    color.green = rwMAXCHANNEL;
    color.blue = rwMAXCHANNEL;
    color.alpha = rwMAXCHANNEL;
    RpMaterialSetColor(material, &color);
    material->texture = NULL;
    material->pipeline = NULL;
    material->surfaceProps = defaultSurfaceProperties;
    rwPluginRegistryInitObject(&materialTKList, material);
    return material;
}

/* Create a white material with one reference and the current defaults. */
static inline RpMaterial *MaterialCreate(void)
{
    RpMaterial *material = RwFreeListAlloc(MATERIALGLOBALS->materialFreeList);
    if (!material)
        return NULL;
    return MaterialInitialize(material);
}

/* Drop a reference, keeping one during final plugin and texture cleanup. */
static inline RwBool MaterialDestroy(RpMaterial *material)
{
    if (--material->refCount <= 0) {
        if (++material->refCount > 0) {
            rwPluginRegistryDeInitObject(&materialTKList, material);
            RpMaterialSetTexture(material, NULL);
            material->refCount--;
            RwFreeListFree(MATERIALGLOBALS->materialFreeList, material);
        }
    }
    return TRUE;
}

/* Replace the material's surface coefficients. */
static inline RpMaterial *MaterialSetSurfaceProperties(RpMaterial *material, const RwSurfaceProperties *props)
{
    material->surfaceProps = *props;
    return material;
}

/* Include the texture, if present, and the plugin data in the size. */
static inline RwUInt32 MaterialStreamSize(const RpMaterial *material)
{
    RwUInt32 size = rwCHUNKHEADERSIZE + sizeof(RpMaterialChunkInfo);
    if (material->texture)
        size += rwCHUNKHEADERSIZE + RwTextureStreamGetSize(material->texture);
    size += rwCHUNKHEADERSIZE + rwPluginRegistryGetSize(&materialTKList, material);
    return size;
}

/* Clone the material's texture, color, pipeline, surface and plugin data. */
RpMaterial *RpMaterialClone(const RpMaterial *source)
{
    RpMaterial *material = MaterialCreate();
    RwTexture *texture;
    RxPipeline *pipeline;
    const RwSurfaceProperties *props;

    if (!material)
        return NULL;
    texture = RpMaterialGetTexture(source);
    if (texture && !RpMaterialSetTexture(material, texture)) {
        MaterialDestroy(material);
        return NULL;
    }
    RpMaterialSetColor(material, RpMaterialGetColor(source));
    if (!RpMaterialGetRenderPipeline(source, &pipeline) ||
        !RpMaterialSetRenderPipeline(material, pipeline)) {
        MaterialDestroy(material);
        return NULL;
    }
    props = RpMaterialGetSurfaceProperties(source);
    if (!props || !MaterialSetSurfaceProperties(material, props)) {
        MaterialDestroy(material);
        return NULL;
    }
    rwPluginRegistryCopyObject(&materialTKList, material, source);
    return material;
}

/* Read a material, using the current defaults for the older, shorter layout. */
RpMaterial *RpMaterialStreamRead(RwStream *stream)
{
    RpMaterialChunkInfo info;
    RwRGBA color;
    RpMaterial *material;
    RwUInt32 size, version;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, &version))
        return NULL;
    if (VALIDVERSION(version)) {
        memset(&info, 0, sizeof(info));
        if (RwStreamRead(stream, &info, size) != size)
            return NULL;
        color = info.color;
        RwMemNative32(&info, sizeof(info));
        info.color = color;
        material = MaterialCreate();
        if (!material)
            return NULL;
        RpMaterialSetColor(material, &info.color);
        if (size <= (RwUInt8 *)&info.surfaceProps - (RwUInt8 *)&info)
            material->surfaceProps = defaultSurfaceProperties;
        else {
            RwMemFloat32ToReal(&info.surfaceProps, sizeof(info.surfaceProps));
            material->surfaceProps = info.surfaceProps;
        }
        material->texture = NULL;
        if (info.textured) {
            if (!RwStreamFindChunk(stream, rwID_TEXTURE, NULL, &version)) {
                MaterialDestroy(material);
                return NULL;
            }
            if (VALIDVERSION(version)) {
                material->texture = RwTextureStreamRead(stream);
            } else {
                MaterialDestroy(material);
                WORLDERROR(E_RW_BADVERSION);
                return NULL;
            }
        }
        if (!rwPluginRegistryReadDataChunks(&materialTKList, stream, material)) {
            MaterialDestroy(material);
            return NULL;
        }
        return material;
    } else {
        WORLDERROR(E_RW_BADVERSION);
    }
    return NULL;
}

/* Write the surface, texture and extensions, preserving the byte order of RGBA. */
const RpMaterial *RpMaterialStreamWrite(const RpMaterial *material, RwStream *stream)
{
    RpMaterialChunkInfo info;
    if (!WRITEHEADER(stream, rwID_MATERIAL, MaterialStreamSize(material)))
        return NULL;
    if (!WRITEHEADER(stream, rwID_STRUCT, sizeof(info)))
        return NULL;
    info.flags = 0;
    if (material->texture)
        info.textured = TRUE;
    else
        info.textured = FALSE;
    info.surfaceProps = material->surfaceProps;
    RwMemRealToFloat32(&info.surfaceProps, sizeof(info.surfaceProps));
    RwMemLittleEndian32(&info, sizeof(info));
    info.color = material->color;
    if (!RwStreamWrite(stream, &info, sizeof(info)))
        return NULL;
    if (material->texture && !RwTextureStreamWrite(material->texture, stream))
        return NULL;
    if (!rwPluginRegistryWriteDataChunks(&materialTKList, stream, material))
        return NULL;
    return material;
}

/* Release the engine's material pool. */
void *_rpMaterialClose(void *instance, RwInt32 offset, RwInt32 size)
{
    if (MATERIALGLOBALS->materialFreeList) {
        RwFreeListDestroy(MATERIALGLOBALS->materialFreeList);
        MATERIALGLOBALS->materialFreeList = NULL;
    }
    materialModule.numInstances--;
    return instance;
}

/* Allocate the per-engine pool for material objects. */
void *_rpMaterialOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    materialModule.globalsOffset = offset;
    MATERIALGLOBALS->materialFreeList = RwFreeListCreate(materialTKList.sizeOfStruct, rwOBJECTSBLOCK, 0);
    if (!MATERIALGLOBALS->materialFreeList)
        return NULL;
    materialModule.numInstances++;
    return instance;
}

/* Set the surface properties for new materials, or restore the defaults. */
void _rpMaterialSetDefaultSurfaceProperties(const RwSurfaceProperties *props)
{
    if (!props) {
        defaultSurfaceProperties.ambient = 1.0f;
        defaultSurfaceProperties.diffuse = 1.0f;
        defaultSurfaceProperties.specular = 1.0f;
    } else {
        defaultSurfaceProperties = *props;
    }
}

/* Report the obsolete state query and issue a new counter value. */
RwUInt32 _rpMaterialGetState(const RpMaterial *material)
{
    static RwUInt32 stateCount;
    WORLDERROR(E_RW_REDUNDANT_FUNCTION);
    return stateCount++;
}

/* Create a white material with one reference and the current defaults. */
RpMaterial *RpMaterialCreate(void)
{
    RpMaterial *material = RwFreeListAlloc(MATERIALGLOBALS->materialFreeList);
    if (!material)
        return NULL;
    return MaterialInitialize(material);
}

/* Drop a reference, keeping one during final plugin and texture cleanup. */
RwBool RpMaterialDestroy(RpMaterial *material)
{
    return MaterialDestroy(material);
}

/* Acquire another reference to the material. */
RpMaterial *RpMaterialAddRef(RpMaterial *material)
{
    material->refCount++;
    return material;
}

/* Retain the new texture before releasing the previous one. */
RpMaterial *RpMaterialSetTexture(RpMaterial *material, RwTexture *texture)
{
    if (texture)
        RwTextureAddRef(texture);
    if (material->texture)
        RwTextureDestroy(material->texture);
    RpMaterialSetColor(material, &material->color);
    material->texture = texture;
    return material;
}

/* Return the material's texture. */
RwTexture *RpMaterialGetTexture(const RpMaterial *material)
{
    return material->texture;
}

/* Copy all four channels into the material. */
RpMaterial *RpMaterialSetColor(RpMaterial *material, const RwRGBA *color)
{
    material->color = *color;
    return material;
}

/* Return the material's color. */
const RwRGBA *RpMaterialGetColor(const RpMaterial *material)
{
    return &material->color;
}

/* Replace the material's surface coefficients. */
RpMaterial *RpMaterialSetSurfaceProperties(RpMaterial *material, const RwSurfaceProperties *props)
{
    return MaterialSetSurfaceProperties(material, props);
}

/* Return the material's surface coefficients. */
const RwSurfaceProperties *RpMaterialGetSurfaceProperties(const RpMaterial *material)
{
    return &material->surfaceProps;
}

/* Reserve plugin storage on each material. */
RwInt32 RpMaterialRegisterPlugin(RwInt32 size, RwUInt32 pluginID,
    RwPluginObjectConstructor construct, RwPluginObjectDestructor destruct,
    RwPluginObjectCopy copy)
{
    return rwPluginRegistryAddPlugin(&materialTKList, size, pluginID, construct, destruct, copy);
}

/* Install stream callbacks for a material plugin. */
RwInt32 RpMaterialRegisterPluginStream(RwUInt32 pluginID,
    RwPluginDataChunkReadCallBack readCB, RwPluginDataChunkWriteCallBack writeCB,
    RwPluginDataChunkGetSizeCallBack sizeCB)
{
    return rwPluginRegistryAddPluginStream(&materialTKList, pluginID, readCB, writeCB, sizeCB);
}

/* Install a callback that also runs when the plugin chunk is absent. */
RwInt32 RpMaterialSetStreamAlwaysCallBack(RwUInt32 pluginID,
    RwPluginDataChunkAlwaysCallBack alwaysCB)
{
    return rwPluginRegistryAddPluginStreamAlwaysCB(&materialTKList, pluginID, alwaysCB);
}

/* Locate a plugin's data in the material. */
RwInt32 RpMaterialGetPluginOffset(RwUInt32 pluginID)
{
    return rwPluginRegistryGetPluginOffset(&materialTKList, pluginID);
}

/* This build accepts all material plugin layouts. */
RwBool RpMaterialValidatePlugins(const RpMaterial *material)
{
    return TRUE;
}

/* Include the texture, if present, and the plugin data in the size. */
RwUInt32 RpMaterialStreamGetSize(const RpMaterial *material)
{
    return MaterialStreamSize(material);
}

/* Read the packed color without swapping its channels and supply legacy defaults. */
RpMaterialChunkInfo *RpMaterialChunkInfoRead(RwStream *stream,
    RpMaterialChunkInfo *info, RwInt32 *bytesRead)
{
    RwRGBA color;
    RwUInt32 size;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, NULL))
        return NULL;
    memset(info, 0, sizeof(*info));
    if (RwStreamRead(stream, info, size) != size)
        return NULL;
    *bytesRead = size + rwCHUNKHEADERSIZE;
    color = info->color;
    RwMemNative32(info, size);
    info->color = color;
    if (size <= sizeof(*info) - sizeof(RwSurfaceProperties)) {
        info->surfaceProps.ambient = 1.0f;
        info->surfaceProps.diffuse = 1.0f;
        info->surfaceProps.specular = 1.0f;
    } else {
        RwMemFloat32ToReal(&info->surfaceProps, sizeof(RwSurfaceProperties));
    }
    return info;
}
