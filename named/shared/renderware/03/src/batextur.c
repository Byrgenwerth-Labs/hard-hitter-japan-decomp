#include "rwprivate.h"

static RwModuleInfo textureModule;
RwPluginRegistry textureTKList = {sizeof(RwTexture), sizeof(RwTexture)};
RwPluginRegistry texDictTKList = {sizeof(RwTexDictionary), sizeof(RwTexDictionary)};

#define TEX MODULE(TextureGlobals, textureModule)
#define TEXTURES_PER_BLOCK 20
#define DICTIONARIES_PER_BLOCK 5
#define MAX_LEVELS 16
#define MAX_COLORS 256
#define PALETTE_MISMATCH 64
#define MAX_PATH_LENGTH 256
#define TEX_DICTIONARY_TYPE 6
#define PALETTED (rwRASTERFORMATPAL4 | rwRASTERFORMATPAL8)
#define WRITE_LEVEL (rwRASTERLOCKWRITE | rwRASTERLOCKNOFETCH)
#define COPY_NAME(dst, src) do { \
    STRINGS.vecStrncpy(dst, src, sizeof(dst)); \
    if (STRINGS.vecStrlen(src) >= sizeof(dst)) { \
        CORE_ERROR((E_RW_STRING_TRUNCATION, src, sizeof(dst), sizeof(dst) - 1, \
                    (src)[sizeof(dst) - 1])); \
        (dst)[sizeof(dst) - 1] = '\0'; \
    } \
} while (0)
#define COPY_PATHS(path, maskPath, name, mask) do { \
    COPY_NAME(path, name); \
    maskPath[0] = '\0'; \
    if ((mask) && *(mask)) \
        COPY_NAME(maskPath, mask); \
} while (0)

static RwBool TextureDefaultMipmapName(RwChar *name, RwChar *mask, RwUInt8 level, RwInt32 format);
static RwTexture *TextureDefaultRead(const RwChar *name, const RwChar *mask);
static RwTexture *TexDictTextureAnnihilate(RwTexture *texture, void *data);

/* Resolve image extensions, read the mask and rescale through a 32-bit image. */
static RwImage *TextureImageReadAndSize(const RwChar *name, const RwChar *mask,
    RwInt32 type, RwInt32 *width, RwInt32 *height, RwInt32 *depth, RwInt32 *format)
{
    RwChar path[MAX_PATH_LENGTH], maskPath[MAX_PATH_LENGTH];
    const RwChar *extension;
    RwImage *image;
    COPY_NAME(path, name);
    extension = RwImageFindFileType(name);
    if (extension)
        STRINGS.vecStrcat(path, extension);
    maskPath[0] = '\0';
    if (mask && *mask) {
        COPY_NAME(maskPath, mask);
        extension = RwImageFindFileType(mask);
        if (extension)
            STRINGS.vecStrcat(maskPath, extension);
    }
    image = RwImageReadMaskedImage(path, maskPath);
    if (!image)
        return NULL;
    if (!*width || !*height) {
        if (!RwImageFindRasterFormat(image, type, width, height, depth, format)) {
            RwImageDestroy(image);
            CORE_ERROR((E_RW_INVIMAGEFORMAT));
            return NULL;
        }
    }
    if (RwImageGetWidth(image) != *width || RwImageGetHeight(image) != *height) {
        RwImage *scaled;
        if (RwImageGetDepth(image) != RGBA_DEPTH) {
            RwImage *source = image;
            image = RwImageCreate(RwImageGetWidth(source), RwImageGetHeight(source), RGBA_DEPTH);
            if (!image) {
                RwImageDestroy(source);
                return NULL;
            }
            if (!RwImageAllocatePixels(image)) {
                RwImageDestroy(image);
                RwImageDestroy(source);
                return NULL;
            }
            RwImageCopy(image, source);
            RwImageDestroy(source);
        }
        scaled = RwImageCreate(*width, *height, RGBA_DEPTH);
        if (!scaled) {
            RwImageDestroy(image);
            return NULL;
        }
        if (!RwImageAllocatePixels(scaled)) {
            RwImageDestroy(scaled);
            RwImageDestroy(image);
            return NULL;
        }
        RwImageResample(scaled, image);
        RwImageDestroy(image);
        image = scaled;
    }
    return image;
}

/* Reuse a common palette or quantize all levels with area-based weights. */
static RwBool PalettizeMipmaps(RwRGBA *palette, RwImage *source, RwImage **images,
                               RwInt32 count, RwInt32 depth)
{
    PaletteQuantizer quant;
    RwInt32 level;
    if (RwImageGetPalette(images[0])) {
        for (level = 1; level < count; level++) {
            const RwUInt32 *base = (const RwUInt32 *)RwImageGetPalette(images[0]);
            const RwUInt32 *other = (const RwUInt32 *)RwImageGetPalette(images[level]);
            if (base && other) {
                RwInt32 i;
                for (i = 0; i < (1 << depth); i++) {
                    if (base[i] != other[i]) {
                        level = PALETTE_MISMATCH;
                        break;
                    }
                }
            } else {
                level = PALETTE_MISMATCH;
            }
        }
        if (level == count) {
            memcpy(palette, RwImageGetPalette(images[0]), MAX_COLORS * sizeof(RwRGBA));
            return TRUE;
        }
    }
    if (!rwPalQuantInit(&quant))
        return FALSE;
    for (level = 0; level < count; level++)
        rwPalQuantAddImage(&quant, images[level], (RwReal)(1 << (level * 2)));
    rwPalQuantResolvePalette(palette, 1 << depth, &quant);
    for (level = 0; level < count; level++) {
        RwImage *image = images[level];
        RwImage *indexed = RwImageCreate(RwImageGetWidth(image), RwImageGetHeight(image), depth);
        if (!indexed)
            return FALSE;
        RwImageAllocatePixels(indexed);
        rwPalQuantMatchImage(RwImageGetPixels(indexed), indexed->stride,
                             RwImageGetDepth(indexed), FALSE, &quant, image);
        RwImageSetPalette(indexed, palette);
        images[level] = indexed;
        if (image != source)
            RwImageDestroy(image);
    }
    rwPalQuantTerm(&quant);
    return TRUE;
}

/* Transfer the raster to a texture and record its source names. */
static inline RwTexture *createNamedTexture(RwRaster *raster, const RwChar *name,
                                             const RwChar *mask)
{
    RwTexture *texture = RwTextureCreate(raster);
    if (!texture) {
        RwRasterDestroy(raster);
        return NULL;
    }
    RwTextureSetName(texture, name);
    if (mask)
        RwTextureSetMaskName(texture, mask);
    else
        RwTextureSetMaskName(texture, "");
    return texture;
}

/* Read a single image and make a named texture from its raster. */
static RwTexture *TextureDefaultNormalRead(const RwChar *name, const RwChar *mask)
{
    RwRGBA palette[MAX_COLORS];
    RwChar path[MAX_PATH_LENGTH], maskPath[MAX_PATH_LENGTH];
    RwInt32 width, height, depth, format;
    RwImage *image;
    RwRaster *raster;

    COPY_PATHS(path, maskPath, name, mask);
    RwTextureGenerateMipmapName(path, maskPath, 0, rwRASTERTYPETEXTURE);
    width = 0;
    height = 0;
    image = TextureImageReadAndSize(path, maskPath, rwRASTERTYPETEXTURE,
                                    &width, &height, &depth, &format);
    if (!image)
        return NULL;
    raster = RwRasterCreate(width, height, depth, format);
    if (!raster) {
        RwImageDestroy(image);
        return NULL;
    }
    if (RwRasterGetFormat(raster) & PALETTED) {
        if (RwRasterGetFormat(raster) & rwRASTERFORMATPAL4)
            PalettizeMipmaps(palette, NULL, &image, 1, 4);
        else
            PalettizeMipmaps(palette, NULL, &image, 1, 8);
        RwImageSetPalette(image, palette);
    }
    RwImageGammaCorrect(image);
    if (!RwRasterSetFromImage(raster, image)) {
        RwRasterDestroy(raster);
        RwImageDestroy(image);
        return NULL;
    }
    RwImageDestroy(image);
    return createNamedTexture(raster, name, mask);
}

/* Load a named mip chain or let the raster generate it from level zero. */
static RwTexture *TextureDefaultMipmapRead(const RwChar *name, const RwChar *mask)
{
    RwImage *images[MAX_LEVELS];
    RwRGBA palette[MAX_COLORS];
    RwChar path[MAX_PATH_LENGTH], maskPath[MAX_PATH_LENGTH];
    RwInt32 width, height, depth, format, type, level, count;
    RwRaster *raster;

    COPY_PATHS(path, maskPath, name, mask);
    type = rwRASTERTYPETEXTURE;
    if (TEX->mipmap) {
        type |= rwRASTERFORMATMIPMAP;
        if (TEX->autoMipmap)
            type |= rwRASTERFORMATAUTOMIPMAP;
    }
    RwTextureGenerateMipmapName(path, maskPath, 0, type);
    width = 0;
    height = 0;
    images[0] = TextureImageReadAndSize(path, maskPath, type, &width, &height, &depth, &format);
    if (!images[0])
        return NULL;
    raster = RwRasterCreate(width, height, depth, format);
    if (!raster) {
        RwImageDestroy(images[0]);
        return NULL;
    }
    if (format & rwRASTERFORMATMIPMAP) {
        if (format & rwRASTERFORMATAUTOMIPMAP) {
            if (!RwRasterSetFromImage(raster, images[0])) {
                RwRasterDestroy(raster);
                RwImageDestroy(images[0]);
                return NULL;
            }
            RwImageDestroy(images[0]);
        } else {
            count = RwRasterGetNumLevels(raster);
            for (level = 1; level < count; level++) {
                COPY_PATHS(path, maskPath, name, mask);
                RwTextureGenerateMipmapName(path, maskPath, level, type);
                RwRasterLock(raster, level, WRITE_LEVEL);
                width = RwRasterGetWidth(raster);
                height = RwRasterGetHeight(raster);
                depth = RwRasterGetDepth(raster);
                format = RwRasterGetFormat(raster) | raster->cType;
                RwRasterUnlock(raster);
                images[level] = TextureImageReadAndSize(path, maskPath, type,
                                                        &width, &height, &depth, &format);
                if (!images[level]) {
                    while (--level >= 0)
                        RwImageDestroy(images[level]);
                    RwRasterDestroy(raster);
                    return NULL;
                }
            }
            if (RwRasterGetFormat(raster) & PALETTED) {
                if (RwRasterGetFormat(raster) & rwRASTERFORMATPAL4)
                    PalettizeMipmaps(palette, NULL, images, count, 4);
                else
                    PalettizeMipmaps(palette, NULL, images, count, 8);
                RwImageGammaCorrect(images[0]);
            } else {
                for (level = 0; level < count; level++)
                    RwImageGammaCorrect(images[level]);
            }
            for (level = 0; level < count; level++) {
                if (RwRasterLock(raster, level, WRITE_LEVEL)) {
                    if (!RwRasterSetFromImage(raster, images[level])) {
                        for (; level < count; level++)
                            RwImageDestroy(images[level]);
                        RwRasterDestroy(raster);
                        return NULL;
                    }
                    RwRasterUnlock(raster);
                }
                RwImageDestroy(images[level]);
            }
        }
    } else {
        RwImageGammaCorrect(images[0]);
        if (!RwRasterSetFromImage(raster, images[0])) {
            RwRasterDestroy(raster);
            RwImageDestroy(images[0]);
            return NULL;
        }
        RwImageDestroy(images[0]);
    }
    return createNamedTexture(raster, name, mask);
}

/* Resample successive levels while automatic generation is suspended. */
static RwRaster *TextureRasterDefaultBuildMipmaps(RwRaster *raster, RwImage *source)
{
    RwImage *images[MAX_LEVELS];
    RwRGBA palette[MAX_COLORS];
    RwInt32 width = RwRasterGetWidth(raster);
    RwInt32 height = RwRasterGetHeight(raster);
    RwInt32 count, level;
    RwInt32 automatic;
    RwRasterGetDepth(raster);
    if (!source) {
        images[0] = RwImageCreate(width, height, RGBA_DEPTH);
        if (images[0]) {
            RwImageAllocatePixels(images[0]);
            RwImageSetFromRaster(images[0], raster);
        }
    } else if (RwImageGetDepth(source) != RGBA_DEPTH) {
        images[0] = RwImageCreate(width, height, RGBA_DEPTH);
        if (images[0]) {
            RwImageAllocatePixels(images[0]);
            RwImageCopy(images[0], source);
        }
    } else {
        images[0] = source;
    }
    if (!images[0])
        return NULL;
    automatic = raster->cFormat & (rwRASTERFORMATAUTOMIPMAP >> 8);
    raster->cFormat &= ~automatic;
    count = RwRasterGetNumLevels(raster);
    for (level = 1; level < count; level++) {
        if (RwRasterLock(raster, level, rwRASTERLOCKREAD)) {
            RwInt32 levelWidth = RwRasterGetWidth(raster);
            RwInt32 levelHeight = RwRasterGetHeight(raster);
            images[level] = RwImageCreateResample(images[level - 1], levelWidth, levelHeight);
            RwRasterUnlock(raster);
        }
        /* The original tests this slot even when the read lock fails. */
        if (!images[level]) {
            while (--level >= 0)
                if (images[level] != source)
                    RwImageDestroy(images[level]);
            raster->cFormat |= automatic;
            return NULL;
        }
    }
    if (RwRasterGetFormat(raster) & PALETTED) {
        if (RwRasterGetFormat(raster) & rwRASTERFORMATPAL4) {
            if (!PalettizeMipmaps(palette, source, images, count, 4) && count > 0) {
                if (images[0] != source)
                    RwImageDestroy(images[0]);
                raster->cFormat |= automatic;
                return NULL;
            }
        } else if (!PalettizeMipmaps(palette, source, images, count, 8) && count > 0) {
            if (images[0] != source)
                RwImageDestroy(images[0]);
            raster->cFormat |= automatic;
            return NULL;
        }
        RwImageGammaCorrect(images[0]);
    } else {
        for (level = 0; level < count; level++)
            RwImageGammaCorrect(images[level]);
    }
    for (level = 0; level < count; level++) {
        if (RwRasterLock(raster, level, WRITE_LEVEL)) {
            RwRasterSetFromImage(raster, images[level]);
            RwRasterUnlock(raster);
        }
        if (images[level] != source)
            RwImageDestroy(images[level]);
    }
    raster->cFormat |= automatic;
    return raster;
}

/* Compare texture names using ASCII case folding. */
static inline RwBool sameName(const RwChar *left, const RwChar *right)
{
    while (*left && *right) {
        RwChar a = *left;
        RwChar b = *right;
        if (a >= 'a' && a <= 'z')
            a -= 'a' - 'A';
        if (b >= 'a' && b <= 'z')
            b -= 'a' - 'A';
        if (a != b)
            return FALSE;
        left++;
        right++;
    }
    if (*left == *right)
        return TRUE;
    return FALSE;
}

/* Search a single dictionary, newest entries first. */
static inline RwTexture *findTexture(RwTexDictionary *dict, const RwChar *name)
{
    RwLLLink *link, *end = &dict->texturesInDict.link;
    for (link = end->next; link != end; link = link->next) {
        RwTexture *texture = LINK_OWNER(link, RwTexture, lInDictionary);
        const RwChar *stored = texture->name;
        /* Both searches test the name pointer before reading its first byte. */
        if (stored && sameName(stored, name))
            return texture;
    }
    return NULL;
}

/* Move a texture to the head of its destination list. */
static inline RwTexture *addTexture(RwTexDictionary *dict, RwTexture *texture)
{
    if (texture->dict)
        UNLINK(&texture->lInDictionary);
    texture->dict = dict;
    PUSH_LINK(&dict->texturesInDict, &texture->lInDictionary);
    return texture;
}

/* Search every dictionary when none has been selected. */
static inline RwTexture *findInAllDictionaries(const RwChar *name)
{
    RwLLLink *link, *end = &TEX->dictionaries.link;
    for (link = end->next; link != end; link = link->next) {
        RwTexDictionary *dict = LINK_OWNER(link, RwTexDictionary, lInInstance);
        RwTexture *texture = RwTexDictionaryFindNamedTexture(dict, name);
        if (texture)
            return texture;
    }
    return NULL;
}

/* Share a cached texture or load one through the installed reader. */
RwTexture *RwTextureRead(const RwChar *name, const RwChar *maskName)
{
    RwTexture *texture;
    if (TEX->current) {
        texture = findTexture(TEX->current, name);
    } else {
        texture = findInAllDictionaries(name);
    }
    if (texture) {
        texture->refCount++;
        return texture;
    }
    texture = TEX->read(name, maskName);
    if (!texture) {
        if (maskName)
            CORE_ERROR((E_RW_READTEXMASK, name, maskName));
        else
            CORE_ERROR((E_RW_READTEXMASK, name, "(null)"));
        return NULL;
    }
    if (TEX->current)
        addTexture(TEX->current, texture);
    return texture;
}

/* A dictionary being torn down releases even multiply referenced textures. */
static inline void releaseAllReferences(RwTexture *texture)
{
    while (texture->refCount > 1)
        RwTextureDestroy(texture);
    RwTextureDestroy(texture);
}

/* Dispose of all textures, extensions and list membership of a dictionary. */
static inline void destroyDictionary(RwTexDictionary *dict)
{
    if (TEX->current == dict)
        TEX->current = NULL;
    RwTexDictionaryForAllTextures(dict, TexDictTextureAnnihilate, NULL);
    rwPluginRegistryDeInitObject(&texDictTKList, dict);
    UNLINK(&dict->lInInstance);
    FREE(TEX->dicts, dict);
}

/* Release temporary storage, live dictionaries and both texture pools. */
void *_rwTextureClose(void *instance, RwInt32 offset, RwInt32 size)
{
    if (TEX->buffer) {
        MEM.rwfree(TEX->buffer);
        TEX->buffer = NULL;
        TEX->bufferSize = 0;
    }
    if (TEX->textures && TEX->dicts) {
        RwLLLink *link, *next, *end = &TEX->dictionaries.link;
        for (link = end->next; link != end; link = next) {
            RwTexDictionary *dict = LINK_OWNER(link, RwTexDictionary, lInInstance);
            next = link->next;
            destroyDictionary(dict);
        }
    }
    if (TEX->textures) {
        RwFreeListDestroy(TEX->textures);
        TEX->textures = NULL;
    }
    if (TEX->dicts) {
        RwFreeListDestroy(TEX->dicts);
        TEX->dicts = NULL;
    }
    textureModule.numInstances--;
    return instance;
}

/* Initialize dictionary links and extensions after allocation. */
static inline void initDictionary(RwTexDictionary *dict)
{
    dict->object.type = TEX_DICTIONARY_TYPE;
    dict->object.subType = 0;
    dict->object.flags = 0;
    dict->object.privateFlags = 0;
    dict->object.parent = NULL;
    PUSH_LINK(&TEX->dictionaries, &dict->lInInstance);
    INIT_LIST(&dict->texturesInDict);
    rwPluginRegistryInitObject(&texDictTKList, dict);
}

/* Set up the first dictionary for a new instance. */
static inline RwTexDictionary *createInitialDictionary(void)
{
    RwTexDictionary *dict = ALLOC(TEX->dicts);
    if (!dict)
        return NULL;
    initDictionary(dict);
    return dict;
}

/* Open both pools and install the initial dictionary and default callbacks. */
void *_rwTextureOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    textureModule.globalsOffset = offset;
    TEX->textures = RwFreeListCreate(textureTKList.sizeOfStruct, TEXTURES_PER_BLOCK, 0);
    if (!TEX->textures)
        return NULL;
    TEX->dicts = RwFreeListCreate(texDictTKList.sizeOfStruct, DICTIONARIES_PER_BLOCK, 0);
    if (!TEX->dicts) {
        RwFreeListDestroy(TEX->textures);
        TEX->textures = NULL;
        return NULL;
    }
    INIT_LIST(&TEX->dictionaries);
    textureModule.numInstances++;
    TEX->current = createInitialDictionary();
    if (!TEX->current) {
        RwFreeListDestroy(TEX->dicts);
        TEX->dicts = NULL;
        RwFreeListDestroy(TEX->textures);
        TEX->textures = NULL;
        return NULL;
    }
    TEX->read = TextureDefaultRead;
    TEX->generate = TextureRasterDefaultBuildMipmaps;
    TEX->mipName = (RwTextureCallBackMipmapName)TextureDefaultMipmapName;
    TEX->mipmap = FALSE;
    TEX->autoMipmap = FALSE;
    TEX->buffer = NULL;
    TEX->bufferSize = 0;
    return instance;
}

/* Set the mipmapping flag. */
RwBool RwTextureSetMipmapping(RwBool mipmap)
{
    TEX->mipmap = mipmap;
    return TRUE;
}

/* Return the mipmapping flag. */
RwBool RwTextureGetMipmapping(void)
{
    return TEX->mipmap;
}

/* Set the automatic mipmapping flag. */
RwBool RwTextureSetAutoMipmapping(RwBool autoMipmap)
{
    TEX->autoMipmap = autoMipmap;
    return TRUE;
}

/* Return the automatic mipmapping flag. */
RwBool RwTextureGetAutoMipmapping(void)
{
    return TEX->autoMipmap;
}

/* Set the mipmap generator. */
RwBool RwTextureSetMipmapGenerationCallBack(RwTextureCallBackMipmapGeneration generate)
{
    TEX->generate = generate;
    return TRUE;
}

/* Return the mipmap generator. */
RwTextureCallBackMipmapGeneration RwTextureGetMipmapGenerationCallBack(void)
{
    return TEX->generate;
}

/* Set the mipmap naming callback. */
RwBool RwTextureSetMipmapNameCallBack(RwTextureCallBackMipmapName mipName)
{
    TEX->mipName = mipName;
    return TRUE;
}

/* Return the mipmap naming callback. */
RwTextureCallBackMipmapName RwTextureGetMipmapNameCallBack(void)
{
    return TEX->mipName;
}

/* Ask the naming callback to adjust both paths for the requested level. */
RwBool RwTextureGenerateMipmapName(RwChar *name, RwChar *mask, RwUInt8 level, RwInt32 format)
{
    if (TEX->mipName)
        return TEX->mipName(name, mask, level, format);
    return FALSE;
}

/* Run the installed mipmap generator. */
RwBool RwTextureRasterGenerateMipmaps(RwRaster *raster, RwImage *image)
{
    return TEX->generate(raster, image) != NULL;
}

/* Change both mipmapping flags together. */
RwBool _rwTextureSetAutoMipMapState(RwBool enabled)
{
    TEX->mipmap = enabled;
    TEX->autoMipmap = enabled;
    return TRUE;
}

/* Read the automatic generation state. */
RwBool _rwTextureGetAutoMipMapState(void)
{
    return TEX->autoMipmap;
}

/* Return the texture reader. */
RwTextureCallBackRead RwTextureGetReadCallBack(void)
{
    return TEX->read;
}

/* Replace the texture reader. */
RwBool RwTextureSetReadCallBack(RwTextureCallBackRead read)
{
    TEX->read = read;
    return TRUE;
}

/* Access the texture name. */
RwChar *RwTextureGetName(RwTexture *texture)
{
    return texture->name;
}

/* Access the mask name. */
RwChar *RwTextureGetMaskName(RwTexture *texture)
{
    return texture->mask;
}

/* Store a terminated texture name and report truncation. */
RwTexture *RwTextureSetName(RwTexture *texture, const RwChar *name)
{
    COPY_NAME(texture->name, name);
    return texture;
}

/* Store a terminated mask name and report truncation. */
RwTexture *RwTextureSetMaskName(RwTexture *texture, const RwChar *maskName)
{
    COPY_NAME(texture->mask, maskName);
    return texture;
}

/* Report this obsolete state query and advance its serial number. */
RwInt32 _rwTextureGetState(const RwTexture *object)
{
    static RwInt32 stateCount = 0;
    CORE_ERROR((E_RW_REDUNDANT_FUNCTION));
    return stateCount++;
}

/* Report this obsolete state query and advance its serial number. */
RwInt32 _rwTexDictionaryGetState(const RwTexDictionary *object)
{
    static RwInt32 stateCount = 0;
    CORE_ERROR((E_RW_REDUNDANT_FUNCTION));
    return stateCount++;
}

/* Create a dictionary in the engine's list. */
RwTexDictionary *RwTexDictionaryCreate(void)
{
    RwTexDictionary *dict = ALLOC(TEX->dicts);
    if (!dict)
        return NULL;
    initDictionary(dict);
    return dict;
}

/* Destroy a dictionary and all textures in it. */
RwBool RwTexDictionaryDestroy(RwTexDictionary *dict)
{
    destroyDictionary(dict);
    return TRUE;
}

/* Wrap a raster in a reference-counted texture with default sampling. */
RwTexture *RwTextureCreate(RwRaster *raster)
{
    RwTexture *texture = ALLOC(TEX->textures);
    if (texture) {
        texture->raster = raster;
        texture->dict = NULL;
        texture->name[0] = '\0';
        texture->mask[0] = '\0';
        texture->refCount = 1;
        texture->filtering = rwFILTERNEAREST;
        texture->addressingU = rwTEXTUREADDRESSWRAP;
        texture->addressingV = rwTEXTUREADDRESSWRAP;
        rwPluginRegistryInitObject(&textureTKList, texture);
    }
    return texture;
}

/* Retain a texture. */
RwTexture *RwTextureAddRef(RwTexture *texture)
{
    texture->refCount++;
    return texture;
}

/* Release a reference, holding the last one during plugin teardown. */
RwBool RwTextureDestroy(RwTexture *texture)
{
    if (--texture->refCount <= 0) {
        texture->refCount++;
        rwPluginRegistryDeInitObject(&textureTKList, texture);
        if (texture->dict)
            UNLINK(&texture->lInDictionary);
        if (texture->raster) {
            RwRasterDestroy(texture->raster);
            texture->raster = NULL;
        }
        texture->refCount--;
        FREE(TEX->textures, texture);
    }
    return TRUE;
}

/* Detach the raster or ask the device to bind a new one. */
RwTexture *RwTextureSetRaster(RwTexture *texture, RwRaster *raster)
{
    if (raster) {
        if (STANDARD(STD_TEXTURE_RASTER)(texture, raster, 0))
            return texture;
        return NULL;
    }
    texture->raster = NULL;
    return texture;
}

/* Set the sampling filter. */
RwTexture *RwTextureSetFilterMode(RwTexture *texture, RwTextureFilterMode filtering)
{
    texture->filtering = filtering;
    return texture;
}

/* Set addressing for both texture axes. */
RwTexture *RwTextureSetAddressing(RwTexture *texture, RwTextureAddressMode mode)
{
    texture->addressingU = mode;
    texture->addressingV = mode;
    return texture;
}

/* Set addressing for the U axis. */
RwTexture *RwTextureSetAddressingU(RwTexture *texture, RwTextureAddressMode mode)
{
    texture->addressingU = mode;
    return texture;
}

/* Set addressing for the V axis. */
RwTexture *RwTextureSetAddressingV(RwTexture *texture, RwTextureAddressMode mode)
{
    texture->addressingV = mode;
    return texture;
}

/* Transfer a texture to this dictionary. */
RwTexture *RwTexDictionaryAddTexture(RwTexDictionary *dict, RwTexture *texture)
{
    return addTexture(dict, texture);
}

/* Remove a texture from its dictionary without releasing it. */
RwTexture *RwTexDictionaryRemoveTexture(RwTexture *texture)
{
    if (texture->dict) {
        texture->dict = NULL;
        UNLINK(&texture->lInDictionary);
    }
    return texture;
}

/* Look up a texture by name without taking a reference. */
RwTexture *RwTexDictionaryFindNamedTexture(RwTexDictionary *dict, const RwChar *name)
{
    return findTexture(dict, name);
}

/* Return the active dictionary. */
RwTexDictionary *RwTexDictionaryGetCurrent(void)
{
    return TEX->current;
}

/* Select the dictionary used by texture reads. */
RwTexDictionary *RwTexDictionarySetCurrent(RwTexDictionary *dict)
{
    TEX->current = dict;
    return dict;
}

/* Return the dictionary containing this texture. */
RwTexDictionary *RwTextureGetDictionary(const RwTexture *texture)
{
    return texture->dict;
}

/* Save the next link before invoking a callback that can remove a texture. */
RwTexDictionary *RwTexDictionaryForAllTextures(RwTexDictionary *dict, RwTextureCallBack cb,
                                               void *data)
{
    RwLLLink *link, *next, *end = &dict->texturesInDict.link;
    for (link = end->next; link != end; link = next) {
        RwTexture *texture = LINK_OWNER(link, RwTexture, lInDictionary);
        next = link->next;
        if (!cb(texture, data))
            break;
    }
    return dict;
}

/* Reserve extension space on each RwTexture object. */
RwInt32 RwTextureRegisterPlugin(RwInt32 size, RwUInt32 id,
    RwPluginObjectConstructor construct, RwPluginObjectDestructor destruct,
    RwPluginObjectCopy copy)
{
    return rwPluginRegistryAddPlugin(&textureTKList, size, id, construct, destruct, copy);
}

/* Reserve extension space on each RwTexDictionary object. */
RwInt32 RwTexDictionaryRegisterPlugin(RwInt32 size, RwUInt32 id,
    RwPluginObjectConstructor construct, RwPluginObjectDestructor destruct,
    RwPluginObjectCopy copy)
{
    return rwPluginRegistryAddPlugin(&texDictTKList, size, id, construct, destruct, copy);
}

/* Find this plugin's offset in a RwTexture. */
RwInt32 RwTextureGetPluginOffset(RwUInt32 id)
{
    return rwPluginRegistryGetPluginOffset(&textureTKList, id);
}

/* Find this plugin's offset in a RwTexDictionary. */
RwInt32 RwTexDictionaryGetPluginOffset(RwUInt32 id)
{
    return rwPluginRegistryGetPluginOffset(&texDictTKList, id);
}

/* Plugin validation is disabled in this build. */
RwBool RwTextureValidatePlugins(const RwTexture *object)
{
    return TRUE;
}

/* Plugin validation is disabled in this build. */
RwBool RwTexDictionaryValidatePlugins(const RwTexDictionary *object)
{
    return TRUE;
}

/* Append an m and a hexadecimal level digit for levels one through fifteen. */
static RwBool TextureDefaultMipmapName(RwChar *name, RwChar *mask, RwUInt8 level, RwInt32 format)
{
    static const RwChar character[] = "0123456789abcdef";
    RwChar suffix[3], digit;
    suffix[0] = 'm';
    digit = level > 0 && level < MAX_LEVELS ? character[level] : '\0';
    suffix[2] = '\0';
    suffix[1] = digit;
    if (digit) {
        STRINGS.vecStrcat(name, suffix);
        if (mask && *mask)
            STRINGS.vecStrcat(mask, suffix);
    }
    return TRUE;
}

/* Select the single-image or mipmap reader. */
static RwTexture *TextureDefaultRead(const RwChar *name, const RwChar *mask)
{
    if (!TEX->mipmap)
        return TextureDefaultNormalRead(name, mask);
    return TextureDefaultMipmapRead(name, mask);
}

/* Drop all outstanding references when a dictionary is being destroyed. */
static RwTexture *TexDictTextureAnnihilate(RwTexture *texture, void *data)
{
    releaseAllReferences(texture);
    return texture;
}
