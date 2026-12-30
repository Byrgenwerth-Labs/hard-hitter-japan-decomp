#include "rwprivate.h"

static RwModuleInfo imageModule;
static RwPluginRegistry imageTKList = { sizeof(RwImage), sizeof(RwImage), 0, 0, NULL, NULL };

#define IMAGES MODULE_GLOBALS(ImageGlobals, imageModule)
#define STRINGS ENGINE.stringFuncs
#define FILES ENGINE.fileFuncs
#define MEMORY ENGINE.memoryFuncs
#define ROW_BYTES(width, depth) ((((depth) + 7) >> 3) * (width))
#define IMAGE_READ_EXTRA 5
#define IS_INDEXED(depth) ((depth) == 4 || (depth) == 8)
#define PALETTE_BYTES(depth) (sizeof(RwRGBA) << (depth))
#define MINIMUM(a, b) ((a) < (b) ? (a) : (b))

static RwChar *ImageAttempRead(RwChar *name, void *data);
static RwChar *ImageDetermineExtender(RwChar *name, void *data);

/* Set up the image and format pools, gamma tables and path buffers. */
void *_rwImageOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    imageModule.globalsOffset = offset;
    IMAGES->images = RwFreeListCreate(imageTKList.sizeOfStruct, IMAGE_POOL_SIZE, 0);
    if (!IMAGES->images)
        return NULL;
    IMAGES->formats = RwFreeListCreate(sizeof(ImageFormat), FORMAT_POOL_SIZE, 0);
    if (!IMAGES->formats) {
        RwFreeListDestroy(IMAGES->images);
        IMAGES->images = NULL;
        return NULL;
    }
    IMAGES->pathSize = IMAGE_BUFFER_SIZE;
    IMAGES->path = MEMORY.rwmalloc(IMAGES->pathSize);
    if (!IMAGES->path) {
        RwFreeListDestroy(IMAGES->formats);
        IMAGES->formats = NULL;
        RwFreeListDestroy(IMAGES->images);
        IMAGES->images = NULL;
        return NULL;
    }
    IMAGES->path[0] = '\0';
    imageModule.numInstances++;
    RwImageSetGamma(1.0f);
    IMAGES->fullNameSize = IMAGE_BUFFER_SIZE;
    IMAGES->firstFormat = NULL;
    IMAGES->fullName = MEMORY.rwmalloc(IMAGES->fullNameSize);
    if (!IMAGES->fullName) {
        MEMORY.rwfree(IMAGES->path);
        IMAGES->path = NULL;
        IMAGES->pathSize = 0;
        RwFreeListDestroy(IMAGES->formats);
        IMAGES->formats = NULL;
        RwFreeListDestroy(IMAGES->images);
        IMAGES->images = NULL;
        return NULL;
    }
    return instance;
}

/* Release path buffers, registered formats and both pools. */
void *_rwImageClose(void *instance, RwInt32 offset, RwInt32 size)
{
    if (IMAGES->fullName) {
        MEMORY.rwfree(IMAGES->fullName);
        IMAGES->fullName = NULL;
        IMAGES->fullNameSize = 0;
    }
    if (IMAGES->path) {
        MEMORY.rwfree(IMAGES->path);
        IMAGES->path = NULL;
        IMAGES->pathSize = 0;
    }
    while (IMAGES->firstFormat) {
        ImageFormat *format = IMAGES->firstFormat;
        IMAGES->firstFormat = format->next;
        ENGINE.memoryFree(IMAGES->formats, format);
    }
    if (IMAGES->formats) {
        RwFreeListDestroy(IMAGES->formats);
        IMAGES->formats = NULL;
    }
    if (IMAGES->images) {
        RwFreeListDestroy(IMAGES->images);
        IMAGES->images = NULL;
    }
    imageModule.numInstances--;
    return instance;
}

/* Retain the overlapping rows and palette when resizing owned pixel storage. */
RwImage *RwImageResize(RwImage *image, RwInt32 width, RwInt32 height)
{
    if ((image->flags & rwIMAGEALLOCATED) && image->cpPixels) {
        RwBool indexed = IS_INDEXED(image->depth);
        RwInt32 paletteSize = indexed ? (sizeof(RwRGBA) * (1L << image->depth)) : 0;
        RwInt32 stride = (image->depth + 7) >> 3;
        RwInt32 pixelSize;
        RwUInt8 *pixels;
        RwRGBA *palette;
        RwUInt8 *src, *dst;
        RwInt32 bytes, rows, y;
        stride *= width;
        stride = (stride + 3) & ~3;
        pixelSize = stride * height;
        pixels = MEMORY.rwmalloc(pixelSize + paletteSize);
        if (!pixels) {
            CORE_ERROR((E_RW_NOMEM, pixelSize + paletteSize));
            return NULL;
        }
        palette = indexed ? (RwRGBA *)(pixels + pixelSize) : NULL;
        if (indexed)
            memcpy(palette, image->palette, paletteSize);
        bytes = ROW_BYTES(MINIMUM(width, image->width), image->depth);
        rows = MINIMUM(height, image->height);
        src = image->cpPixels;
        dst = pixels;
        for (y = 0; y < rows; y++) {
            memcpy(dst, src, bytes);
            src += image->stride;
            dst += stride;
        }
        MEMORY.rwfree(image->cpPixels);
        image->cpPixels = pixels;
        image->palette = palette;
        image->stride = stride;
    }
    image->width = width;
    image->height = height;
    return image;
}

/* Extract the largest component of an RGB triple. */
static inline RwInt32 MaskValue(const RwRGBA *colour)
{
    RwInt32 value = colour->red;
    if (colour->green > value)
        value = colour->green;
    if (colour->blue > value)
        value = colour->blue;
    return value;
}

/* Use the brightest colour channel as the mask alpha. */
RwImage *RwImageMakeMask(RwImage *image)
{
    RwInt32 x, y, count;
    RwUInt8 *row;
    RwRGBA *colour;
    switch (image->depth) {
    case 4:
    case 8:
        count = 1 << image->depth;
        colour = image->palette;
        for (x = 0; x < count; x++, colour++)
            colour->alpha = MaskValue(colour);
        break;
    case 32:
        row = image->cpPixels;
        for (y = 0; y < image->height; y++) {
            colour = (RwRGBA *)row;
            for (x = 0; x < image->width; x++) {
                colour->alpha = MaskValue(colour);
                colour++;
            }
            row += image->stride;
        }
        break;
    }
    return image;
}

/* Allocate the image header and construct its plugin data. */
static inline RwImage *ImageNew(RwInt32 width, RwInt32 height, RwInt32 depth)
{
    RwImage *image = ENGINE.memoryAlloc(IMAGES->images);
    if (image) {
        image->width = width;
        image->height = height;
        image->depth = depth;
        image->cpPixels = NULL;
        image->palette = NULL;
        image->flags = 0;
        rwPluginRegistryInitObject(&imageTKList, image);
        return image;
    }
    return NULL;
}

/* Allocate aligned rows followed by palette storage for indexed images. */
static inline RwImage *ImageAllocStorage(RwImage *image)
{
    RwInt32 depth = image->depth;
    RwBool indexed = IS_INDEXED(depth);
    RwInt32 paletteSize = indexed ? (sizeof(RwRGBA) * (1L << depth)) : 0;
    RwInt32 pixelSize;
    RwInt32 stride = ROW_BYTES(image->width, image->depth);
    image->stride = (stride + 3) & ~3;
    pixelSize = image->stride * image->height;
    image->cpPixels = MEMORY.rwmalloc(pixelSize + paletteSize);
    if (!image->cpPixels) {
        CORE_ERROR((E_RW_NOMEM, pixelSize + paletteSize));
        return NULL;
    }
    image->palette = indexed ? (RwRGBA *)(image->cpPixels + pixelSize) : NULL;
    image->flags |= rwIMAGEALLOCATED;
    return image;
}

/* Release owned pixels and plugins and return the header to its pool. */
static inline RwBool ImageDelete(RwImage *image)
{
    if (image->flags & rwIMAGEALLOCATED)
        RwImageFreePixels(image);
    rwPluginRegistryDeInitObject(&imageTKList, image);
    ENGINE.memoryFree(IMAGES->images, image);
    return TRUE;
}

/* Release the combined pixel and palette allocation. */
static inline RwImage *ImageReleaseStorage(RwImage *image)
{
    MEMORY.rwfree(image->cpPixels);
    image->cpPixels = NULL;
    image->palette = NULL;
    image->flags &= ~rwIMAGEALLOCATED;
    return image;
}

/* Promote indexed colours to RGBA and replace alpha with the mask. */
RwImage *RwImageApplyMask(RwImage *image, const RwImage *mask)
{
    RwImage *copy;
    RwUInt8 *src, *dst;
    RwRGBA *palette;
    RwInt32 x, y;
    switch (image->depth) {
    case 4:
    case 8:
        copy = ImageNew(image->width, image->height, image->depth);
        if (!copy)
            return NULL;
        if (!ImageAllocStorage(copy)) {
            ImageDelete(copy);
            return NULL;
        }
        RwImageCopy(copy, image);
        if (image->flags & rwIMAGEALLOCATED)
            ImageReleaseStorage(image);
        image->depth = 32;
        ImageAllocStorage(image);
        RwImageCopy(image, copy);
        ImageReleaseStorage(copy);
        ImageDelete(copy);
        /* fall through */
    case 32:
        src = mask->cpPixels;
        palette = mask->palette;
        dst = image->cpPixels;
        for (y = 0; y < image->height; y++) {
            RwRGBA *out = (RwRGBA *)dst;
            switch (mask->depth) {
            case 4:
            case 8:
                for (x = 0; x < image->width; x++)
                    out[x].alpha = palette[src[x]].alpha;
                break;
            case 32:
                for (x = 0; x < image->width; x++)
                    out[x].alpha = ((RwRGBA *)src)[x].alpha;
                break;
            }
            dst += image->stride;
            src += mask->stride;
        }
        break;
    default:
        CORE_ERROR((E_RW_INVIMAGEFORMAT));
        return NULL;
    }
    return image;
}

/* Grow the shared name buffer to hold a path and any extension. */
static inline RwChar *ImageNameBuffer(RwInt32 size)
{
    if (size > IMAGES->fullNameSize) {
        RwChar *name;
        if (IMAGES->fullName)
            name = MEMORY.rwrealloc(IMAGES->fullName, size);
        else
            name = MEMORY.rwmalloc(size);
        if (!name) {
            CORE_ERROR((E_RW_NOMEM, size));
            return NULL;
        }
        IMAGES->fullName = name;
        IMAGES->fullNameSize = size;
    }
    return IMAGES->fullName;
}

/* Visit possible full names until the callback stops the path search. */
static const RwChar *ImagePathForAllFullNames(const RwChar *name, RwInt32 extra,
                                               ImagePathCallback callback, void *data)
{
    const RwChar *path = IMAGES->path;
    RwChar *full;
    if (_rwpathisabsolute(name) || !path || !*path) {
        full = ImageNameBuffer(STRINGS.vecStrlen(name) + extra);
        if (!full)
            return NULL;
        STRINGS.vecStrcpy(full, name);
        callback(full, data);
    } else {
        while (path && *path) {
            const RwChar *next;
            RwInt32 len;
            /* The executable calls the search hook twice and uses the second result. */
            STRINGS.vecStrchr(path, ';');
            next = STRINGS.vecStrchr(path, ';');
            if (next)
                len = next++ - path;
            else
                len = STRINGS.vecStrlen(path);
            {
                RwInt32 length = len + STRINGS.vecStrlen(name);
                full = ImageNameBuffer(length + extra);
            }
            if (!full)
                return NULL;
            memcpy(full, path, len);
            STRINGS.vecStrcpy(full + len, name);
            if (!callback(full, data))
                break;
            path = next;
        }
    }
    return name;
}

/* Compare a filename extension with the two registered spellings. */
#define EXTENSION_MATCHES(format, ext) \
    (!STRINGS.vecStrcmp((format)->lower, ext) || !STRINGS.vecStrcmp((format)->upper, ext))

/* Find the first registered format with this extension. */
static inline ImageFormat *ImageFindFormat(const RwChar *ext)
{
    ImageFormat *format;
    for (format = IMAGES->firstFormat; format; format = format->next) {
        if (EXTENSION_MATCHES(format, ext))
            return format;
    }
    return NULL;
}

/* Locate a reader by the file extension and search the image path. */
RwImage *RwImageRead(const RwChar *name)
{
    const RwChar *base = name, *ext;
    ImageFormat *format;
    ImageReadRequest request;
    ext = STRINGS.vecStrrchr(base, ':');
    if (ext)
        base = ext;
    ext = STRINGS.vecStrrchr(base, '/');
    if (ext)
        base = ext;
    ext = STRINGS.vecStrrchr(base, '\\');
    if (ext)
        base = ext;
    ext = STRINGS.vecStrrchr(base, '.');
    if (ext) {
        format = ImageFindFormat(ext);
        if (format && format->read) {
            request.read = format->read;
            request.image = NULL;
            ImagePathForAllFullNames(name, IMAGE_READ_EXTRA, ImageAttempRead, &request);
            return request.image;
        }
    }
    return NULL;
}

/* Install or update handlers for the lower and upper case spellings. */
RwBool RwImageRegisterImageFormat(const RwChar *extension, RwImageCallBackRead read,
                                  RwImageCallBackWrite write)
{
    RwChar lower[IMAGE_EXTENSION_SIZE];
    ImageFormat *format = NULL, *entry;
    lower[0] = '.';
    STRINGS.vecStrncpy(lower + 1, extension, IMAGE_EXTENSION_SIZE - 2);
    lower[IMAGE_EXTENSION_SIZE - 1] = '\0';
    STRINGS.vecStrlwr(lower);
    entry = IMAGES->firstFormat;
    while (entry && !format) {
        if (!STRINGS.vecStrcmp(entry->lower, lower))
            format = entry;
        else
            entry = entry->next;
    }
    if (!format) {
        format = ENGINE.memoryAlloc(IMAGES->formats);
        if (!format)
            return FALSE;
        memcpy(format->lower, lower, sizeof(lower));
        format->upper[0] = '.';
        STRINGS.vecStrncpy(format->upper + 1, extension, IMAGE_EXTENSION_SIZE - 2);
        format->upper[IMAGE_EXTENSION_SIZE - 1] = '\0';
        STRINGS.vecStrupr(format->upper);
        format->read = NULL;
        format->write = NULL;
        format->next = IMAGES->firstFormat;
        IMAGES->firstFormat = format;
    }
    if (read)
        format->read = read;
    if (write)
        format->write = write;
    return TRUE;
}

/* Load a colour image and optionally apply a second image as its mask. */
RwImage *RwImageReadMaskedImage(const RwChar *name, const RwChar *maskName)
{
    RwImage *image = RwImageRead(name);
    if (!image)
        return NULL;
    if (maskName && *maskName) {
        RwImage *mask = RwImageRead(maskName);
        if (!mask) {
            ImageDelete(image);
            return NULL;
        }
        if (!RwImageMakeMask(mask) || !RwImageApplyMask(image, mask)) {
            ImageDelete(image);
            ImageDelete(mask);
            return NULL;
        }
        ImageDelete(mask);
    }
    return image;
}

#define DEPTH_PAIR(src, dst) (((src) << 8) | (dst))

/* Copy unpacked indices or expand palette entries into RGBA pixels. */
static RwBool ImageConvertDepth(RwImage *dst, const RwImage *src)
{
    RwBool success = FALSE;
    RwUInt8 *in = src->cpPixels, *out = dst->cpPixels;
    RwRGBA *palette = src->palette;
    RwInt32 width = dst->width, height = dst->height;
    RwInt32 x, y;
    switch ((RwUInt32)DEPTH_PAIR(src->depth, dst->depth)) {
    case DEPTH_PAIR(4, 8):
        for (y = 0; y < height; y++) {
            memcpy(out, in, width);
            in += src->stride;
            out += dst->stride;
        }
        success = TRUE;
        break;
    case DEPTH_PAIR(4, 32):
    case DEPTH_PAIR(8, 32):
        for (y = 0; y < height; y++) {
            RwRGBA *pixel = (RwRGBA *)out;
            for (x = 0; x < width; x++)
                pixel[x] = palette[in[x]];
            in += src->stride;
            out += dst->stride;
        }
        success = TRUE;
        break;
    case DEPTH_PAIR(4, 4):
    case DEPTH_PAIR(8, 8):
    case DEPTH_PAIR(32, 32):
        success = TRUE;
        break;
    case DEPTH_PAIR(32, 4):
    case DEPTH_PAIR(32, 8):
    default:
        CORE_ERROR((E_RW_INVIMAGEFORMAT));
        break;
    }
    return success;
}

/* Read image data, compensating for differences in scanline stride. */
RwImage *RwImageStreamRead(RwStream *stream)
{
    ImageStreamHeader header;
    RwUInt32 size, version;
    RwInt32 y, stride;
    RwImage *image = NULL;
    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, &version))
        return NULL;
    RwStreamRead(stream, &header, sizeof(header));
    RwMemNative32(&header, sizeof(header));
    image = ImageNew(header.width, header.height, header.depth);
    ImageAllocStorage(image);
    stride = image->stride;
    if (stride == header.stride)
        RwStreamRead(stream, image->cpPixels, image->height * stride);
    else {
        for (y = 0; y < header.height; y++) {
            if (header.stride < stride)
                RwStreamRead(stream, image->cpPixels + y * stride, header.stride);
            else {
                RwStreamRead(stream, image->cpPixels + y * stride, stride);
                RwStreamSkip(stream, header.stride - stride);
            }
        }
    }
    if (image->depth <= 8)
        RwStreamRead(stream, image->palette, PALETTE_BYTES(image->depth));
    return image;
}

/* Size the image payload including the nested structure chunk. */
static inline RwUInt32 ImagePayloadSize(const RwImage *image)
{
    RwUInt32 size = CHUNK_HEADER_SIZE + sizeof(ImageStreamHeader) + image->height * image->stride;
    if (image->depth <= 8)
        size += PALETTE_BYTES(image->depth);
    return size;
}

/* Write the image chunk, little-endian dimensions, pixels and optional palette. */
const RwImage *RwImageStreamWrite(const RwImage *image, RwStream *stream)
{
    ImageStreamHeader header;
    if (!rwStreamWriteVersionedChunkHeader(stream, rwID_IMAGE, ImagePayloadSize(image), STREAM_VERSION) ||
        !rwStreamWriteVersionedChunkHeader(stream, rwID_STRUCT, sizeof(header), STREAM_VERSION))
        return NULL;
    header.width = image->width;
    header.height = image->height;
    header.depth = image->depth;
    header.stride = image->stride;
    RwMemLittleEndian32(&header, sizeof(header));
    RwStreamWrite(stream, &header, sizeof(header));
    RwStreamWrite(stream, image->cpPixels, image->height * image->stride);
    if (image->depth <= 8)
        RwStreamWrite(stream, image->palette, PALETTE_BYTES(image->depth));
    return image;
}

/* Apply gamma to RGB and preserve alpha. */
static inline void ImageCorrectRow(RwRGBA *dst, const RwRGBA *src, RwInt32 count)
{
    const RwUInt8 *table = IMAGES->correct;
    while (count--) {
        dst->red = table[src->red];
        dst->green = table[src->green];
        dst->blue = table[src->blue];
        dst->alpha = src->alpha;
        dst++;
        src++;
    }
}

/* Apply the current gamma table to the palette or each RGBA scanline. */
RwImage *RwImageGammaCorrect(RwImage *image)
{
    RwInt32 width, height, y, count;
    RwRGBA *palette;
    RwUInt8 *row;
    switch (image->depth) {
    case 4:
    case 8:
        count = 1 << image->depth;
        palette = image->palette;
        if (!palette) {
            CORE_ERROR((E_RW_NULLP));
            return NULL;
        }
        ImageCorrectRow(palette, palette, count);
        break;
    case 32:
        row = image->cpPixels;
        width = image->width;
        height = image->height;
        if (!row) {
            CORE_ERROR((E_RW_NULLP));
            return NULL;
        }
        for (y = 0; y < height; y++) {
            ImageCorrectRow((RwRGBA *)row, (RwRGBA *)row, width);
            row += image->stride;
        }
        break;
    default:
        CORE_ERROR((E_RW_INVIMAGEDEPTH));
        return NULL;
    }
    image->flags |= rwIMAGEGAMMACORRECTED;
    return image;
}

/* Report use of the obsolete state query and advance its counter. */
RwInt32 _rwImageGetState(void)
{
    static RwInt32 stateCount;
    CORE_ERROR((E_RW_REDUNDANT_FUNCTION));
    return stateCount++;
}

/* Allocate the image header and construct its plugin data. */
RwImage *RwImageCreate(RwInt32 width, RwInt32 height, RwInt32 depth)
{
    return ImageNew(width, height, depth);
}

/* Release owned pixels and plugins and return the header to its pool. */
RwBool RwImageDestroy(RwImage *image)
{
    return ImageDelete(image);
}

/* Allocate aligned rows followed by palette storage for indexed images. */
RwImage *RwImageAllocatePixels(RwImage *image)
{
    return ImageAllocStorage(image);
}

/* Release the combined pixel and palette allocation. */
RwImage *RwImageFreePixels(RwImage *image)
{
    return ImageReleaseStorage(image);
}

/* Copy an image row by row, converting depth when necessary. */
RwImage *RwImageCopy(RwImage *dst, const RwImage *src)
{
    if (dst->depth == src->depth) {
        RwInt32 bytes, y;
        RwUInt8 *in, *out;
        if (dst->palette && src->palette && dst->depth <= 8)
            memcpy(dst->palette, src->palette, PALETTE_BYTES(dst->depth));
        bytes = ROW_BYTES(dst->width, dst->depth);
        in = src->cpPixels;
        out = dst->cpPixels;
        for (y = 0; y < dst->height; y++) {
            memcpy(out, in, bytes);
            out += dst->stride;
            in += src->stride;
        }
    } else if (!ImageConvertDepth(dst, src))
        dst = NULL;
    return dst;
}

/* Dispatch to the first writer registered for this extension. */
static inline RwImage *ImageWriteFormat(RwImage *image, const RwChar *name, const RwChar *ext)
{
    ImageFormat *format;
    for (format = IMAGES->firstFormat; format; format = format->next) {
        if (EXTENSION_MATCHES(format, ext) && format->write)
            return format->write(image, name);
    }
    return NULL;
}

/* Select an image writer using the last extension in the filename. */
RwImage *RwImageWrite(RwImage *image, const RwChar *name)
{
    const RwChar *ext = STRINGS.vecStrrchr(name, '.');
    if (ext)
        return ImageWriteFormat(image, name, ext);
    return NULL;
}

/* Get the current image search path. */
const RwChar *RwImageGetPath(void)
{
    return IMAGES->path;
}

/* Copy the search path, extending the buffer as required. */
const RwChar *RwImageSetPath(const RwChar *path)
{
    RwInt32 size = STRINGS.vecStrlen(path) + 1;
    if (size > IMAGES->pathSize) {
        RwChar *buffer = MEMORY.rwrealloc(IMAGES->path, size);
        if (!buffer) {
            CORE_ERROR((E_RW_NOMEM, size));
            return NULL;
        }
        IMAGES->path = buffer;
        IMAGES->pathSize = size;
    }
    memcpy(IMAGES->path, path, size);
    return path;
}

/* Set the image stride. */
RwImage *RwImageSetStride(RwImage *image, RwInt32 stride)
{
    image->stride = stride;
    return image;
}

/* Set the image pixels. */
RwImage *RwImageSetPixels(RwImage *image, RwUInt8 *pixels)
{
    image->cpPixels = pixels;
    return image;
}

/* Set the image palette. */
RwImage *RwImageSetPalette(RwImage *image, RwRGBA *palette)
{
    image->palette = palette;
    return image;
}

/* Get the image width. */
RwInt32 RwImageGetWidth(const RwImage *image)
{
    return image->width;
}

/* Get the image height. */
RwInt32 RwImageGetHeight(const RwImage *image)
{
    return image->height;
}

/* Get the image depth. */
RwInt32 RwImageGetDepth(const RwImage *image)
{
    return image->depth;
}

/* Get the image pixels. */
RwUInt8 *RwImageGetPixels(const RwImage *image)
{
    return image->cpPixels;
}

/* Get the image palette. */
RwRGBA *RwImageGetPalette(const RwImage *image)
{
    return image->palette;
}

/* Pack a colour using the device's pixel format. */
RwUInt32 RwRGBAToPixel(const RwRGBA *colour, RwInt32 format)
{
    RwUInt32 pixel;
    ENGINE.stdFunc[STANDARD_RGB_TO_PIXEL](&pixel, colour, format);
    return pixel;
}

/* Unpack a device pixel into RGBA channels. */
RwRGBA *RwRGBASetFromPixel(RwRGBA *colour, RwUInt32 pixel, RwInt32 format)
{
    ENGINE.stdFunc[STANDARD_PIXEL_TO_RGB](colour, &pixel, format);
    return colour;
}

/* Build forward and inverse lookup tables for the gamma exponent. */
RwBool RwImageSetGamma(RwReal gamma)
{
    RwReal inverse = 1.0f / gamma;
    RwInt32 i;
    IMAGES->gamma = gamma;
    IMAGES->correct[0] = 0;
    IMAGES->uncorrect[0] = 0;
    for (i = 1; i < IMAGE_GAMMA_SIZE; i++) {
        RwReal level = i / 255.0f;
        IMAGES->correct[i] = (RwInt32)(powf(level, inverse) * 255.0f + 0.5f);
        IMAGES->uncorrect[i] = (RwInt32)(powf(level, gamma) * 255.0f + 0.5f);
    }
    return TRUE;
}

/* Get the current gamma exponent. */
RwReal RwImageGetGamma(void)
{
    return IMAGES->gamma;
}

/* Gamma correct a single colour in place. */
RwRGBA *RwRGBAGammaCorrect(RwRGBA *colour)
{
    colour->red = IMAGES->correct[colour->red];
    colour->green = IMAGES->correct[colour->green];
    colour->blue = IMAGES->correct[colour->blue];
    return colour;
}

/* Register extra data and lifecycle callbacks on images. */
RwInt32 RwImageRegisterPlugin(RwInt32 size, RwUInt32 id, RwPluginObjectConstructor ctor,
                              RwPluginObjectDestructor dtor, RwPluginObjectCopy copy)
{
    return rwPluginRegistryAddPlugin(&imageTKList, size, id, ctor, dtor, copy);
}

/* Locate an image plugin's data by ID. */
RwInt32 RwImageGetPluginOffset(RwUInt32 id)
{
    return rwPluginRegistryGetPluginOffset(&imageTKList, id);
}

/* This build accepts all image plugin data. */
RwBool RwImageValidatePlugins(const RwImage *image)
{
    return TRUE;
}

/* Look for a registered extension that yields an existing file. */
const RwChar *RwImageFindFileType(const RwChar *name)
{
    const RwChar *ext = NULL;
    ImagePathForAllFullNames(name, IMAGE_EXTENSION_SIZE, ImageDetermineExtender, &ext);
    return ext;
}

/* Size the image payload including the nested structure chunk. */
RwUInt32 RwImageStreamGetSize(const RwImage *image)
{
    return ImagePayloadSize(image);
}

/* Apply gamma to RGB and preserve alpha. */
void _rwImageGammaCorrectArrayOfRGBA(RwRGBA *dst, const RwRGBA *src, RwInt32 count)
{
    ImageCorrectRow(dst, src, count);
}

/* Apply inverse gamma to RGB and preserve alpha. */
void _rwImageGammaUnCorrectArrayOfRGBA(RwRGBA *dst, const RwRGBA *src, RwInt32 count)
{
    const RwUInt8 *table = IMAGES->uncorrect;
    while (count--) {
        dst->red = table[src->red];
        dst->green = table[src->green];
        dst->blue = table[src->blue];
        dst->alpha = src->alpha;
        dst++;
        src++;
    }
}

/* Stop searching when the requested reader decodes the file. */
static RwChar *ImageAttempRead(RwChar *name, void *data)
{
    ImageReadRequest *request = data;
    if (FILES.rwfexist(name)) {
        request->image = request->read(name);
        if (request->image)
            return NULL;
    }
    return name;
}

/* Try both spellings of every extension on a candidate path. */
static RwChar *ImageDetermineExtender(RwChar *name, void *data)
{
    const RwChar **ext = data;
    RwChar *end = name + STRINGS.vecStrlen(name);
    ImageFormat *format;
    for (format = IMAGES->firstFormat; format; format = format->next) {
        STRINGS.vecStrcpy(end, format->lower);
        if (FILES.rwfexist(name)) {
            *ext = format->lower;
            return NULL;
        }
        STRINGS.vecStrcpy(end, format->upper);
        if (FILES.rwfexist(name)) {
            *ext = format->upper;
            return NULL;
        }
    }
    return name;
}
