#include "rwprivate.h"

/* Classify alpha values encountered in the image, including indexed pixels. */
RwInt32 rwImageFindAlphaType(const RwImage *image)
{
    RwBool transparent = FALSE;
    RwInt32 x, y;
    RwInt32 width = RwImageGetWidth(image);
    RwInt32 height = RwImageGetHeight(image);
    RwInt32 stride = image->stride;
    const RwUInt8 *row;
    const RwRGBA *palette;

    switch (RwImageGetDepth(image)) {
    case 4:
    case 8:
        row = image->cpPixels;
        palette = image->palette;
        for (y = 0; y < height; y++) {
            for (x = 0; x < width; x++) {
                RwUInt32 alpha = palette[row[x]].alpha;
                if (alpha < ALPHA_HIGH) {
                    if (alpha >= ALPHA_LOW)
                        return ALPHA_GRADIENT;
                    transparent = TRUE;
                }
            }
            row += stride;
        }
        break;
    case 32:
        row = image->cpPixels;
        for (y = 0; y < height; y++) {
            const RwRGBA *pixels = (const RwRGBA *)row;
            for (x = 0; x < width; x++) {
                RwUInt32 alpha = pixels[x].alpha;
                if (alpha != 255) {
                    if (alpha >= ALPHA_LOW)
                        return ALPHA_GRADIENT;
                    transparent = TRUE;
                }
            }
            row += stride;
        }
        break;
    }
    return !transparent ? ALPHA_OPAQUE : ALPHA_BINARY;
}

#define PACK8888(c) (((RwUInt32)(c)->alpha << 24) | ((c)->red << 16) |    \
                     ((c)->green << 8) | (c)->blue)
#define PACK888(c)  (0xff000000 | ((c)->red << 16) | ((c)->green << 8) | (c)->blue)
#define PACK4444(c) ((((c)->alpha << 8) & 0xf000U) | (((c)->red << 4) & 0x0f00) |\
                     ((c)->green & 0xf0) | ((c)->blue >> 4))
#define PACK1555(c) ((((c)->alpha << 8) & 0x8000U) | (((c)->red << 7) & 0x7c00) |\
                     (((c)->green << 2) & 0x03e0) | ((c)->blue >> 3))
#define PACK565(c)  ((((c)->red << 8) & 0xf800U) | (((c)->green << 3) & 0x07e0) |\
                     ((c)->blue >> 3))

#define RASTER_FROM_IMAGE(name, type, pack)                               \
RwBool name(RwUInt8 *dst, RwInt32 stride, const RwImage *image)           \
{                                                                         \
    RwInt32 x, y;                                                         \
    RwInt32 width = RwImageGetWidth(image);                               \
    RwInt32 height = RwImageGetHeight(image);                             \
    const RwUInt8 *src = RwImageGetPixels(image);                         \
    RwInt32 srcStride = image->stride;                                    \
    const RwRGBA *palette;                                                \
                                                                          \
    switch (image->depth) {                                               \
    case 4:                                                               \
    case 8:                                                               \
        palette = image->palette;                                         \
        for (y = 0; y < height; y++) {                                    \
            type *out = (type *)dst;                                      \
            const RwUInt8 *index = src;                                   \
            for (x = 0; x < width; x++) {                                 \
                const RwRGBA *color = &palette[index[x]];                 \
                out[x] = pack(color);                                     \
            }                                                             \
            dst += stride;                                                \
            src += srcStride;                                             \
        }                                                                 \
        break;                                                            \
    case 32:                                                              \
        for (y = 0; y < height; y++) {                                    \
            type *out = (type *)dst;                                      \
            const RwRGBA *color = (const RwRGBA *)src;                    \
            for (x = 0; x < width; x++) {                                 \
                *out++ = pack(color);                                     \
                color++;                                                  \
            }                                                             \
            dst += stride;                                                \
            src += srcStride;                                             \
        }                                                                 \
        break;                                                            \
    default:                                                              \
        return FALSE;                                                     \
    }                                                                     \
    return TRUE;                                                          \
}

/* Pack image rows as 8888. */
RASTER_FROM_IMAGE(rwRasterSetFromImage8888, RwUInt32, PACK8888)

/* Pack image rows as 888. */
RASTER_FROM_IMAGE(rwRasterSetFromImage888, RwUInt32, PACK888)

/* Pack image rows as 4444. */
RASTER_FROM_IMAGE(rwRasterSetFromImage4444, RwUInt16, PACK4444)

/* Pack image rows as 1555. */
RASTER_FROM_IMAGE(rwRasterSetFromImage1555, RwUInt16, PACK1555)

/* Pack image rows as 565. */
RASTER_FROM_IMAGE(rwRasterSetFromImage565, RwUInt16, PACK565)

/* Average one square of palette indices for a mipmap pixel. */
void rwRGBAFromImage8(RwRGBA *out, const RwUInt8 *src, const RwImage *image,
                      RwInt32 level)
{
    const RwRGBA *palette = RwImageGetPalette(image);
    RwInt32 alpha, red, green, blue, x, y;
    RwInt32 size = 1 << level;
    red = green = blue = alpha = 0;
    for (y = 0; y < size; y++) {
        const RwUInt8 *index = src;
        for (x = 0; x < size; x++) {
            const RwRGBA *color = &palette[*index++];
            red += color->red;
            green += color->green;
            blue += color->blue;
            alpha += color->alpha;
        }
        src += image->stride;
    }
    level *= 2;
    out->red = red >> level;
    out->green = green >> level;
    out->blue = blue >> level;
    out->alpha = alpha >> level;
}

/* Average one square of RGBA pixels for a mipmap pixel. */
void rwRGBAFromImage32(RwRGBA *out, const RwUInt8 *src, const RwImage *image,
                       RwInt32 level)
{
    RwInt32 alpha, red, green, blue, x, y;
    RwInt32 size = 1 << level;
    red = green = blue = alpha = 0;
    for (y = 0; y < size; y++) {
        const RwRGBA *color = (const RwRGBA *)src;
        for (x = 0; x < size; x++) {
            red += color->red;
            green += color->green;
            blue += color->blue;
            alpha += color->alpha;
            color++;
        }
        src += image->stride;
    }
    level *= 2;
    out->red = red >> level;
    out->green = green >> level;
    out->blue = blue >> level;
    out->alpha = alpha >> level;
}

static MipmapPixelFn mipmapPixFns[32] = {
    [8 - 1] = rwRGBAFromImage8,
    [32 - 1] = rwRGBAFromImage32
};

/* Minimize weighted squared differences. Each difference wraps to a byte. */
RwInt32 rwImageFindNearestPaletteColor(const RwRGBA *palette, const RwRGBA *color,
                                      RwInt32 count)
{
    RwInt32 bestDistance = 0x7fffffff;
    RwInt32 best = 0, i;
    RwRGBA delta;

    for (i = 0; i < count; i++) {
        RwInt32 distance;
        delta.red = color->red - palette->red;
        delta.green = color->green - palette->green;
        delta.blue = color->blue - palette->blue;
        delta.alpha = color->alpha - palette->alpha;
        distance = delta.red * delta.red * 30 + delta.green * delta.green * 59 +
                   delta.blue * delta.blue * 11 + delta.alpha * delta.alpha * 50;
        if (distance < bestDistance) {
            bestDistance = distance;
            best = i;
        }
        palette++;
    }
    return best;
}

/* The first three readers really do use the same byte for red and green. */
#define UNPACK_BYTES(c, p, opacity) do {                                  \
    (c)->alpha = (opacity);                                               \
    (c)->red = (p) >> 8;                                                  \
    (c)->green = (p) >> 8;                                                \
    (c)->blue = (p);                                                      \
} while (0)
#define UNPACK8888(c, p) UNPACK_BYTES(c, p, (p) >> 16)
#define UNPACK888(c, p)  UNPACK_BYTES(c, p, 255)
#define UNPACK4444(c, p) UNPACK_BYTES(c, p, (p) >> 16)
#define UNPACK1555(c, p) do {                                             \
    (c)->alpha = ((p) & 0x8000U) ? 255 : 0;                               \
    (c)->red = ((p) >> 7) & 0xf8;                                         \
    (c)->green = ((p) >> 2) & 0xf8;                                       \
    (c)->blue = ((p) << 3) & 0xf8;                                        \
} while (0)
#define UNPACK565(c, p) do {                                              \
    (c)->alpha = 255;                                                     \
    (c)->red = ((p) >> 8) & 0xf8;                                         \
    (c)->green = ((p) >> 3) & 0xfc;                                       \
    (c)->blue = ((p) << 3) & 0xf8;                                        \
} while (0)

#define IMAGE_FROM_RASTER(name, type, unpack)                             \
RwImage *name(RwImage *image, const RwUInt8 *src, RwInt32 stride)         \
{                                                                         \
    RwInt32 x, y;                                                         \
    RwUInt8 *dst = RwImageGetPixels(image);                               \
    RwInt32 dstStride = image->stride;                                    \
    RwInt32 width = RwImageGetWidth(image);                               \
    RwInt32 height = RwImageGetHeight(image);                             \
                                                                          \
    for (y = 0; y < height; y++) {                                        \
        RwRGBA *out = (RwRGBA *)dst;                                      \
        const type *in = (const type *)src;                               \
        for (x = 0; x < width; x++) {                                     \
            type pixel = *in;                                             \
            unpack(out, pixel);                                           \
            out++;                                                        \
            in++;                                                         \
        }                                                                 \
        dst += dstStride;                                                 \
        src += stride;                                                    \
    }                                                                     \
    return image;                                                         \
}

/* Read image rows from raster format 8888. */
IMAGE_FROM_RASTER(rwImageSetFromRaster8888, RwUInt32, UNPACK8888)

/* Read image rows from raster format 888. */
IMAGE_FROM_RASTER(rwImageSetFromRaster888, RwUInt32, UNPACK888)

/* Read image rows from raster format 4444. */
IMAGE_FROM_RASTER(rwImageSetFromRaster4444, RwUInt16, UNPACK4444)

/* Read image rows from raster format 1555. */
IMAGE_FROM_RASTER(rwImageSetFromRaster1555, RwUInt16, UNPACK1555)

/* Read image rows from raster format 565. */
IMAGE_FROM_RASTER(rwImageSetFromRaster565, RwUInt16, UNPACK565)

#define MIPMAP_FROM_IMAGE(name, type, pack)                               \
RwBool name(RwUInt8 *dst, RwInt32 stride, const RwImage *image,           \
            RwInt32 level)                                                \
{                                                                         \
    RwInt32 x, y;                                                         \
    type *out;                                                            \
    const RwUInt8 *in;                                                    \
    MipmapPixelFn sample = mipmapPixFns[RwImageGetDepth(image) - 1];      \
    const RwUInt8 *src = RwImageGetPixels(image);                         \
    RwInt32 height = RwImageGetHeight(image) >> level;                    \
    RwInt32 width = RwImageGetWidth(image) >> level;                      \
    RwInt32 step = 1 << level;                                            \
    RwInt32 rowStep = image->stride << level;                             \
    RwRGBA color;                                                         \
                                                                          \
    for (y = 0; y < height; y++) {                                        \
        out = (type *)dst;                                                \
        in = src;                                                         \
        for (x = 0; x < width; x++) {                                     \
            sample(&color, in, image, level);                             \
            *out++ = pack(&color);                                        \
            in += step;                                                   \
        }                                                                 \
        src += rowStep;                                                   \
        dst += stride;                                                    \
    }                                                                     \
    return TRUE;                                                          \
}

/* Filter and pack a mipmap level as 8888. */
MIPMAP_FROM_IMAGE(rwMipmapRasterSetFromImage8888, RwUInt32, PACK8888)

/* Filter and pack a mipmap level as 888. */
MIPMAP_FROM_IMAGE(rwMipmapRasterSetFromImage888, RwUInt32, PACK888)

/* Filter and pack a mipmap level as 4444. */
MIPMAP_FROM_IMAGE(rwMipmapRasterSetFromImage4444, RwUInt16, PACK4444)

/* Filter and pack a mipmap level as 1555. */
MIPMAP_FROM_IMAGE(rwMipmapRasterSetFromImage1555, RwUInt16, PACK1555)

/* Filter and pack a mipmap level as 565. */
MIPMAP_FROM_IMAGE(rwMipmapRasterSetFromImage565, RwUInt16, PACK565)
