#include "rwprivate.h"

/* Copy raster data into an image and propagate gamma correction. */
RwImage *RwImageSetFromRaster(RwImage *image, RwRaster *raster)
{
    if (ENGINE.stdFunc[STANDARD_IMAGE_FROM_RASTER](image, raster, 0)) {
        if (raster->privateFlags & rwRASTERGAMMACORRECTED)
            image->flags |= rwIMAGEGAMMACORRECTED;
        return image;
    }
    return NULL;
}

/* Upload image data and its gamma flag to a raster. */
RwRaster *RwRasterSetFromImage(RwRaster *raster, RwImage *image)
{
    if (ENGINE.stdFunc[STANDARD_RASTER_FROM_IMAGE](raster, image, 0)) {
        if (image->flags & rwIMAGEGAMMACORRECTED)
            raster->privateFlags |= rwRASTERGAMMACORRECTED;
        return raster;
    }
    return NULL;
}

/* Read a one-pixel subraster directly into the caller's colour. */
RwRGBA *RwRGBAGetRasterPixel(RwRGBA *colour, RwRaster *raster, RwInt32 x, RwInt32 y)
{
    RwRaster *sub = RwRasterCreate(0, 0, 0, rwRASTERTYPENORMAL);
    if (sub) {
        RwRect rect;
        rect.x = x;
        rect.y = y;
        rect.w = 1;
        rect.h = 1;
        if (RwRasterSubRaster(sub, raster, &rect)) {
            RwImage *image = RwImageCreate(1, 1, 32);
            if (image) {
                RwImageSetPixels(image, (RwUInt8 *)colour);
                RwImageSetFromRaster(image, sub);
                RwImageDestroy(image);
                RwRasterDestroy(sub);
                return colour;
            }
        }
        RwRasterDestroy(sub);
    }
    return NULL;
}

/* Load an image into a new raster with device-selected depth. */
RwRaster *RwRasterRead(const RwChar *name)
{
    RwImage *image = RwImageRead(name);
    RwRaster *raster;
    if (!image)
        return NULL;
    raster = RwRasterCreate(RwImageGetWidth(image), RwImageGetHeight(image),
                            0, rwRASTERTYPENORMAL);
    if (!raster) {
        RwImageDestroy(image);
        return NULL;
    }
    RwRasterSetFromImage(raster, image);
    RwImageDestroy(image);
    return raster;
}

/* Load an image and its mask into a new raster. */
RwRaster *RwRasterReadMaskedRaster(const RwChar *name, const RwChar *mask)
{
    RwImage *image = RwImageReadMaskedImage(name, mask);
    RwRaster *raster;
    RwInt32 width, height;
    if (!image)
        return NULL;
    width = RwImageGetWidth(image);
    height = RwImageGetHeight(image);
    /* The original queries the depth but requests the device default below. */
    RwImageGetDepth(image);
    raster = RwRasterCreate(width, height, 0, rwRASTERTYPENORMAL);
    if (!raster) {
        RwImageDestroy(image);
        return NULL;
    }
    RwRasterSetFromImage(raster, image);
    RwImageDestroy(image);
    return raster;
}

/* Ask the device for the dimensions and format suitable for an image. */
RwImage *RwImageFindRasterFormat(RwImage *image, RwInt32 type, RwInt32 *width,
                                 RwInt32 *height, RwInt32 *depth, RwInt32 *format)
{
    RwRaster raster;
    if (!ENGINE.stdFunc[STANDARD_RASTER_FORMAT](&raster, image, type))
        return NULL;
    *format = RwRasterGetFormat(&raster) | raster.cType;
    *width = raster.width;
    *height = raster.height;
    *depth = raster.depth;
    return image;
}
