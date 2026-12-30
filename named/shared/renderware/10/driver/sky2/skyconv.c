#include "rwprivate.h"

#define FORMAT(f) (rwRASTERFORMAT##f >> 8)
#define PAL4 FORMAT(PAL4)
#define PAL8 FORMAT(PAL8)
#define PALMASK (PAL4 | PAL8)
#define PIXMASK FORMAT(PIXELFORMATMASK)
#define SKYFORMAT (PALMASK | PIXMASK)
#define MAX_TEXTURE_SIZE 1024
#define GS_ALPHA_MASK 0xff000000U
#define GS_ALPHA_SCALE 0x00808081U
#define GS_ALPHA_DIVISOR 0x00808080U
#define GS_OPAQUE 0x80000000U
#define SYNC_RANGE(start, bytes) SyncDCache(start, (start) + (bytes) + 127)

static const RwInt32 swapPalIndexBits[] = { 0, 16, 8, 24 };
#define CLUT_INDEX(i) (((i) & 0xe7) | swapPalIndexBits[((i) >> 3) & 3])
#define GET_NIBBLE(p, x) ((((x) + raster->nOffsetX) & 1) ? *p++ >> 4 : *p & 15)

#define SKY1555(c) ((((c)->blue << 7) & 0x7c00) | (((c)->green << 2) & 0x03e0) |\
                    ((c)->red >> 3) | (((c)->alpha << 8) & 0x8000U))
#define SKY8888(c) (((c)->blue << 16) | ((c)->green << 8) | (c)->red |    \
                    (((c)->alpha * GS_ALPHA_SCALE) & GS_ALPHA_MASK))
#define SKY888(c)  (GS_OPAQUE | (c)->red | ((c)->green << 8) | ((c)->blue << 16))

#define READ1555(c, p) {                                                  \
    (c)->blue = ((p) >> 7) & 0xf8;                                        \
    (c)->green = ((p) >> 2) & 0xf8;                                       \
    (c)->red = ((p) << 3) & 0xf8;                                         \
    (c)->alpha = ((p) & 0x8000) ? 255 : 0;                                \
}
#define READ8888(c, p) {                                                  \
    (c)->blue = (p) >> 16;                                                \
    (c)->green = (p) >> 8;                                                \
    (c)->red = (p);                                                       \
    (c)->alpha = ((p) & GS_ALPHA_MASK) / GS_ALPHA_DIVISOR;                \
}
#define READ888(c, p) {                                                   \
    (c)->red = (p);                                                       \
    (c)->green = (p) >> 8;                                                \
    (c)->blue = (p) >> 16;                                                \
    (c)->alpha = 255;                                                     \
}

#define READ_CLUT(type, unpack, count, index) {                           \
    const type *in = (const type *)raster->palette;                       \
    RwRGBA *out = palette;                                                \
    RwInt32 i;                                                            \
    for (i = 0; i < count; i++) {                                         \
        type pixel = in[index];                                           \
        unpack(out, pixel);                                               \
        out++;                                                            \
    }                                                                     \
}

#define READ_PAL4() {                                                     \
    RwInt32 x, y;                                                         \
    switch (raster->cFormat & PIXMASK) {                                  \
    case FORMAT(1555):                                                    \
        READ_CLUT(RwUInt16, READ1555, 16, i);                             \
        break;                                                            \
    case FORMAT(8888):                                                    \
        READ_CLUT(RwUInt32, READ8888, 16, i);                             \
        break;                                                            \
    }                                                                     \
    for (y = 0; y < raster->height; y++) {                                \
        const RwUInt8 *in = src;                                          \
        for (x = 0; x < raster->width; x++)                               \
            dst[x] = GET_NIBBLE(in, x);                                   \
        dst += image->stride;                                             \
        src += raster->stride;                                            \
    }                                                                     \
}

#define READ_INDEXED_ROW(type, unpack, index) {                           \
    const type *clut = (const type *)raster->palette;                     \
    const RwUInt8 *in = src;                                              \
    for (x = 0; x < raster->width; x++) {                                 \
        RwUInt32 entry = index;                                           \
        type pixel = clut[entry];                                         \
        unpack(out, pixel);                                               \
        out++;                                                            \
    }                                                                     \
}

#define UNLOCK_READ() {                                                   \
    if ((raster->cFormat & PALMASK) && !paletteLocked)                    \
        RwRasterUnlockPalette(raster);                                    \
    if (!pixelsLocked)                                                    \
        RwRasterUnlock(raster);                                           \
}

/* Read a raster into an indexed or RGBA image, retaining the caller's locks. */
RwBool _rwSkyImageGetRaster(RwImage *image, RwRaster *raster, RwInt32 flags)
{
    RwBool pixelsLocked, paletteLocked = FALSE;
    RwInt32 x, y;
    const RwUInt8 *src;
    RwUInt8 *dst;
    RwRGBA *palette;

    if (raster->privateFlags & rwRASTERPIXELLOCKEDREAD)
        pixelsLocked = TRUE;
    else
        pixelsLocked = FALSE;
    if (!pixelsLocked && !RwRasterLock(raster, 0, rwRASTERLOCKREAD))
        return FALSE;
    if (raster->cFormat & PALMASK) {
        if (raster->privateFlags & rwRASTERPALETTELOCKEDREAD)
            paletteLocked = TRUE;
        else
            paletteLocked = FALSE;
        if (!paletteLocked && !RwRasterLockPalette(raster, rwRASTERLOCKREAD))
            return FALSE;
    }
    src = raster->cpPixels;
    dst = image->cpPixels;
    palette = image->palette;
    switch (image->depth) {
    case 4:
        if (raster->cFormat & PAL4) {
            READ_PAL4();
        } else {
            UNLOCK_READ();
            return FALSE;
        }
        break;
    case 8:
        switch (raster->cFormat & PALMASK) {
        case PAL4:
            READ_PAL4();
            break;
        case PAL8:
            switch (raster->cFormat & PIXMASK) {
            case FORMAT(1555):
                READ_CLUT(RwUInt16, READ1555, 256, CLUT_INDEX(i));
                break;
            case FORMAT(8888):
                READ_CLUT(RwUInt32, READ8888, 256, CLUT_INDEX(i));
                break;
            }
            for (y = 0; y < raster->height; y++) {
                memcpy(dst, src, raster->width);
                dst += image->stride;
                src += raster->stride;
            }
            break;
        default:
            UNLOCK_READ();
            return FALSE;
        }
        break;
    case 32:
        for (y = 0; y < raster->height; y++) {
            RwRGBA *out = (RwRGBA *)dst;
            switch (raster->cFormat & SKYFORMAT) {
            case PAL4:
            case PAL4 | FORMAT(1555):
                READ_INDEXED_ROW(RwUInt16, READ1555, GET_NIBBLE(in, x));
                break;
            case PAL4 | FORMAT(8888):
                READ_INDEXED_ROW(RwUInt32, READ8888, GET_NIBBLE(in, x));
                break;
            case PAL8:
            case PAL8 | FORMAT(1555):
                READ_INDEXED_ROW(RwUInt16, READ1555, CLUT_INDEX(in[x]));
                break;
            case PAL8 | FORMAT(8888):
                READ_INDEXED_ROW(RwUInt32, READ8888, CLUT_INDEX(in[x]));
                break;
            case FORMAT(DEFAULT):
            case FORMAT(1555):
                for (x = 0; x < raster->width; x++) {
                    RwUInt16 pixel = ((const RwUInt16 *)src)[x];
                    READ1555(out, pixel);
                    out++;
                }
                break;
            case FORMAT(888):
            {
                const RwUInt8 *in = src;
                for (x = 0; x < raster->width; x++) {
                    RwUInt32 pixel = in[0] | (in[1] << 8) | (in[2] << 16);
                    READ888(out, pixel);
                    in += 3;
                    out++;
                }
                break;
            }
            case FORMAT(8888):
                for (x = 0; x < raster->width; x++) {
                    RwUInt32 pixel = ((const RwUInt32 *)src)[x];
                    READ8888(out, pixel);
                    out++;
                }
                break;
            default:
                UNLOCK_READ();
                return FALSE;
            }
            dst += image->stride;
            src += raster->stride;
        }
        break;
    default:
        UNLOCK_READ();
        return FALSE;
    }
    UNLOCK_READ();
    return TRUE;
}

#define WRITE_SMALL_CLUT(type, pack) {                                    \
    RwInt32 i;                                                            \
    type *dst = (type *)raster->palette;                                  \
    for (i = 0; i < 16; i++)                                              \
        *dst++ = pack(&palette[i]);                                       \
    SYNC_RANGE(raster->palette, 16 * sizeof(type));                       \
}

#define WRITE_LARGE_CLUT(type, pack) {                                    \
    RwInt32 i;                                                            \
    type *dst = (type *)raster->palette;                                  \
    for (i = 0; i < 256; i++) {                                           \
        const RwRGBA *color = &palette[CLUT_INDEX(i)];                    \
        *dst++ = pack(color);                                             \
    }                                                                     \
    SYNC_RANGE(raster->palette, 256 * sizeof(type));                      \
}

/* Convert palette entries, swapping index bits 3 and 4 for the 256-entry CLUT. */
static void copyRGBAPalette(RwRaster *raster, const RwRGBA *palette)
{
    switch (raster->cFormat & SKYFORMAT) {
    case PAL4:
    case PAL4 | FORMAT(1555):
        WRITE_SMALL_CLUT(RwUInt16, SKY1555);
        break;
    case PAL4 | FORMAT(8888):
        WRITE_SMALL_CLUT(RwUInt32, SKY8888);
        break;
    case PAL8:
    case PAL8 | FORMAT(1555):
        WRITE_LARGE_CLUT(RwUInt16, SKY1555);
        break;
    case PAL8 | FORMAT(8888):
        WRITE_LARGE_CLUT(RwUInt32, SKY8888);
        break;
    }
}

/* Reduce an image to the palette capacity of a locked raster. */
static __inline__ RwBool quantizeImage(RwRaster *raster, const RwImage *image)
{
    PalQuant quant;
    RwRGBA colors[256];
    RwInt32 count = 1 << RwRasterGetDepth(raster);
    RwBool result = FALSE;
    if (rwPalQuantInit(&quant)) {
        RwUInt8 *pixels;
        rwPalQuantAddImage(&quant, image, 1.0f);
        rwPalQuantResolvePalette(colors, count, &quant);
        pixels = raster->cpPixels;
        rwPalQuantMatchImage(pixels, raster->stride, raster->depth, TRUE, \
                             &quant, image);
        SYNC_RANGE(pixels, raster->stride * raster->height);
        copyRGBAPalette(raster, colors);
        rwPalQuantTerm(&quant);
        result = TRUE;
    }
    return result;
}

#define COPY_INDICES() {                                                  \
    copyRGBAPalette(raster, palette);                                     \
    for (y = 0; y < image->height; y++) {                                 \
        memcpy(dst, src, image->width);                                   \
        src += image->stride;                                             \
        dst += raster->stride;                                            \
    }                                                                     \
}

/* Write indexed pixels directly or quantize the image to the raster depth. */
static RwBool SkyRasterSetImageNormalPalettised(RwRaster *raster, const RwImage *image)
{
    RwBool result = TRUE;
    RwInt32 x, y;
    const RwRGBA *palette = image->palette;
    RwUInt8 *dst = raster->cpPixels;
    const RwUInt8 *src = image->cpPixels;

    switch (raster->cFormat & PALMASK) {
    case PAL4:
        switch (image->depth) {
        case 4:
            copyRGBAPalette(raster, palette);
            for (y = 0; y < image->height; y++) {
                RwUInt8 *out = dst;
                for (x = 0; x < image->width; x++) {
                    if ((x + raster->nOffsetX) & 1) {
                        *out &= 0x0f;
                        *out++ |= (src[x] & 15) << 4;
                    } else {
                        *out &= 0xf0;
                        *out |= src[x] & 15;
                    }
                }
                src += image->stride;
                dst += raster->stride;
            }
            break;
        case 8:
        case 32:
            result = quantizeImage(raster, image);
            break;
        default:
            result = FALSE;
        }
        break;
    case PAL8:
        switch (image->depth) {
        case 4:
            COPY_INDICES();
            break;
        case 8:
            COPY_INDICES();
            break;
        case 32:
            result = quantizeImage(raster, image);
            break;
        default:
            result = FALSE;
        }
        break;
    default:
        result = FALSE;
    }
    return result;
}

#define WRITE_ROW(getColor) {                                             \
    switch (raster->cFormat & SKYFORMAT) {                                \
    case FORMAT(DEFAULT):                                                 \
    case FORMAT(1555):                                                    \
        for (x = 0; x < raster->width; x++) {                             \
            const RwRGBA *color = getColor;                               \
            ((RwUInt16 *)dst)[x] = SKY1555(color);                        \
        }                                                                 \
        break;                                                            \
    case FORMAT(888):                                                     \
    {                                                                     \
        RwUInt8 *out = dst;                                               \
        for (x = 0; x < raster->width; x++) {                             \
            const RwRGBA *color = getColor;                               \
            RwUInt32 pixel = SKY888(color);                               \
            *out++ = pixel;                                               \
            *out++ = pixel >> 8;                                          \
            *out++ = pixel >> 16;                                         \
        }                                                                 \
        break;                                                            \
    }                                                                     \
    case FORMAT(8888):                                                    \
        for (x = 0; x < raster->width; x++) {                             \
            const RwRGBA *color = getColor;                               \
            ((RwUInt32 *)dst)[x] = SKY8888(color);                        \
        }                                                                 \
        break;                                                            \
    default:                                                              \
        return FALSE;                                                     \
    }                                                                     \
}

/* Convert indexed or true-color rows into direct GS pixels. */
static RwBool SkyRasterSetImageNormal(RwRaster *raster, const RwImage *image)
{
    RwInt32 x, y;
    RwUInt8 *dst = raster->cpPixels;
    const RwUInt8 *src = image->cpPixels;
    const RwRGBA *palette;

    switch (image->depth) {
    case 4:
    case 8:
        palette = image->palette;
        for (y = 0; y < raster->height; y++) {
            WRITE_ROW(&palette[src[x]]);
            SYNC_RANGE(dst, raster->stride);
            dst += raster->stride;
            src += image->stride;
        }
        break;
    case 32:
        for (y = 0; y < raster->height; y++) {
            WRITE_ROW(&((const RwRGBA *)src)[x]);
            dst += raster->stride;
            src += image->stride;
        }
        break;
    default:
        return FALSE;
    }
    return TRUE;
}

/* Pack a single RGBA value for the GS. */
RwBool _rwSkyRGBToPixel(RwUInt32 *pixel, const RwRGBA *color, RwInt32 format)
{
    switch (format & rwRASTERFORMATPIXELFORMATMASK) {
    case rwRASTERFORMATDEFAULT:
    case rwRASTERFORMAT1555:
        *pixel = SKY1555(color);
        break;
    case rwRASTERFORMAT8888:
        *pixel = SKY8888(color);
        break;
    case rwRASTERFORMAT888:
        *pixel = SKY888(color);
        break;
    default:
        return FALSE;
    }
    return TRUE;
}

/* Expand a GS pixel into the four image channels. */
RwBool _rwSkyPixelToRGB(RwRGBA *color, const RwUInt32 *pixel, RwInt32 format)
{
    RwUInt32 value = *pixel;
    switch (format & rwRASTERFORMATPIXELFORMATMASK) {
    case rwRASTERFORMATDEFAULT:
    case rwRASTERFORMAT1555:
        READ1555(color, value);
        break;
    case rwRASTERFORMAT8888:
        READ8888(color, value);
        break;
    case rwRASTERFORMAT888:
        READ888(color, value);
        break;
    default:
        return FALSE;
    }
    return TRUE;
}

/* Select a texture format and power-of-two dimensions for the current mode. */
RwBool _rwSkyImageFindRasterFormat(RwRaster *raster, const RwImage *image, RwInt32 flags)
{
    RwUInt32 mip = flags & (rwRASTERFORMATMIPMAP | rwRASTERFORMATAUTOMIPMAP);

    raster->width = image->width;
    raster->height = image->height;
    raster->cType = flags & rwRASTERTYPEMASK;
    raster->cFlags = flags & ~rwRASTERTYPEMASK;
    raster->depth = 0;
    switch (raster->cType) {
    case rwRASTERTYPETEXTURE:
    {
        RwVideoMode mode;
        RwInt32 format;
        RwInt32 alpha = rwImageFindAlphaType(image);
        RwEngineGetVideoModeInfo(&mode, RwEngineGetCurrentVideoMode());
        if (mode.depth == 16 && alpha != ALPHA_GRADIENT)
            format = rwRASTERFORMAT1555;
        else
            format = rwRASTERFORMAT8888;
        if (image->depth == 4)
            format |= rwRASTERFORMATPAL4;
        else if (image->depth == 8)
            format |= rwRASTERFORMATPAL8;
        raster->cFormat = (format >> 8) | (mip >> 8);
        raster->width = 1 << _rwSkyFindMSB(image->width);
        if (raster->width > MAX_TEXTURE_SIZE)
            raster->width = MAX_TEXTURE_SIZE;
        raster->height = 1 << _rwSkyFindMSB(image->height);
        if (raster->height > MAX_TEXTURE_SIZE)
            raster->height = MAX_TEXTURE_SIZE;
        return TRUE;
    }
    case rwRASTERTYPENORMAL:
    case rwRASTERTYPECAMERA:
    case rwRASTERTYPEZBUFFER:
        raster->cFormat = 0;
        return TRUE;
    }
    return FALSE;
}

/* Lock the writable planes and dispatch the appropriate image conversion. */
RwBool _rwSkyRasterSetImage(RwRaster *raster, const RwImage *image, RwInt32 flags)
{
    RwBool pixelsLocked, paletteLocked = FALSE;
    RwBool result;

    if (raster->privateFlags & rwRASTERPIXELLOCKEDWRITE)
        pixelsLocked = TRUE;
    else
        pixelsLocked = FALSE;
    if (!pixelsLocked && !RwRasterLock(raster, 0, rwRASTERLOCKWRITE))
        return FALSE;
    if (raster->cFormat & PALMASK) {
        if (raster->privateFlags & rwRASTERPALETTELOCKEDWRITE)
            paletteLocked = TRUE;
        else
            paletteLocked = FALSE;
        if (!paletteLocked && !RwRasterLockPalette(raster, rwRASTERLOCKWRITE))
            return FALSE;
    }

    switch (raster->cFormat & PALMASK) {
    case PAL8:
    case PAL4:
        result = SkyRasterSetImageNormalPalettised(raster, image);
        break;
    default:
        result = SkyRasterSetImageNormal(raster, image);
        break;
    }
    if ((raster->cFormat & PALMASK) && !paletteLocked)
        RwRasterUnlockPalette(raster);
    if (!pixelsLocked)
        RwRasterUnlock(raster);
    return result;
}
