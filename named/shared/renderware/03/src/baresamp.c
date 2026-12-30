#include "rwprivate.h"

#define FIXED_ONE 65536
#define WHOLE(value) ((value) >> 16)
#define TO_FIXED(value) ((RwFixed)((value) * 65536.0f))
#define TO_REAL(value) ((RwReal)(value) / 65536.0f)
#define PACK(value) ((RwUInt8)(RwInt32)((value) * 255.0f + 0.5f))

/* Convert one packed pixel to unit-range components. */
static inline void unpackPixel(RwRGBAReal *out, const RwRGBA *pixel)
{
    out->red = pixel->red / 255.0f;
    out->green = pixel->green / 255.0f;
    out->blue = pixel->blue / 255.0f;
    out->alpha = pixel->alpha / 255.0f;
}

/* Weight all four channels by the covered fraction. */
static inline void scalePixel(RwRGBAReal *pixel, RwReal factor)
{
    pixel->red *= factor;
    pixel->green *= factor;
    pixel->blue *= factor;
    pixel->alpha *= factor;
}

/* Accumulate one weighted pixel. */
static inline void addPixel(RwRGBAReal *sum, const RwRGBAReal *pixel)
{
    sum->red += pixel->red;
    sum->green += pixel->green;
    sum->blue += pixel->blue;
    sum->alpha += pixel->alpha;
}

/* Average a horizontal interval with partial coverage at its ends. */
static void ImageResampleGetSpan(const RwImage *image, RwFixed left, RwFixed right,
                                 RwFixed y, RwRGBAReal *out)
{
    RwInt32 last = WHOLE(right);
    RwReal width = TO_REAL(right - left);
    const RwRGBA *pixel = (const RwRGBA *)(image->cpPixels + WHOLE(y) * image->stride)
                          + WHOLE(left);
    if (WHOLE(left) == last) {
        unpackPixel(out, pixel);
        scalePixel(out, width);
    } else {
        RwRGBAReal color;
        RwFixed x = TO_FIXED(WHOLE(left) + 1);
        unpackPixel(out, pixel);
        scalePixel(out, TO_REAL(x - left));
        pixel++;
        while (WHOLE(x) != last) {
            unpackPixel(&color, pixel);
            addPixel(out, &color);
            x += FIXED_ONE;
            pixel++;
        }
        unpackPixel(&color, pixel);
        scalePixel(&color, TO_REAL(right - x));
        addPixel(out, &color);
    }
    scalePixel(out, 1.0f / width);
}

/* Combine horizontal spans using the vertical overlap of each row. */
static void ImageResampleGetAvgPixel(const RwImage *image, RwFixed left, RwFixed right,
                                     RwFixed top, RwFixed bottom, RwRGBAReal *out)
{
    RwInt32 last = WHOLE(bottom);
    RwReal height = TO_REAL(bottom - top);
    if (WHOLE(top) == last) {
        ImageResampleGetSpan(image, left, right, top, out);
        scalePixel(out, height);
    } else {
        RwRGBAReal row;
        RwFixed y = TO_FIXED(WHOLE(top) + 1);
        ImageResampleGetSpan(image, left, right, top, out);
        scalePixel(out, TO_REAL(y - top));
        while (WHOLE(y) != last) {
            ImageResampleGetSpan(image, left, right, y, &row);
            addPixel(out, &row);
            y += FIXED_ONE;
        }
        ImageResampleGetSpan(image, left, right, y, &row);
        scalePixel(&row, TO_REAL(bottom - y));
        addPixel(out, &row);
    }
    scalePixel(out, 1.0f / height);
}

/* Resample RGBA pixels using fixed-point boundaries in the source image. */
RwImage *RwImageResample(RwImage *dst, const RwImage *src)
{
    RwRGBAReal color;
    RwFixed top = 0, dx, dy;
    RwInt32 width = RwImageGetWidth(dst);
    RwInt32 height = RwImageGetHeight(dst);
    RwInt32 srcWidth = RwImageGetWidth(src);
    RwInt32 srcHeight = RwImageGetHeight(src);
    RwInt32 x, y;
    dx = TO_FIXED((RwReal)srcWidth / width);
    dy = TO_FIXED((RwReal)srcHeight / height);
    dst->flags |= src->flags & rwIMAGEGAMMACORRECTED;
    for (y = 0; y < height; y++) {
        RwRGBA *pixel = (RwRGBA *)(dst->cpPixels + dst->stride * y);
        RwFixed left = 0, right = dx - 1;
        RwFixed bottom = top + dy;
        for (x = 0; x < width; x++) {
            ImageResampleGetAvgPixel(src, left, right, top, bottom - 1, &color);
            pixel->red = PACK(color.red);
            pixel->green = PACK(color.green);
            pixel->blue = PACK(color.blue);
            pixel->alpha = PACK(color.alpha);
            pixel++;
            right += dx;
            left += dx;
        }
        top = bottom;
    }
    return dst;
}

/* Allocate a destination and expand indexed sources before resampling. */
RwImage *RwImageCreateResample(const RwImage *src, RwInt32 width, RwInt32 height)
{
    RwImage *dst = RwImageCreate(width, height, RGBA_DEPTH);
    if (!dst)
        return NULL;
    if (!RwImageAllocatePixels(dst)) {
        RwImageDestroy(dst);
        return NULL;
    }
    if (RwImageGetDepth(src) != RGBA_DEPTH) {
        RwImage *temp = RwImageCreate(RwImageGetWidth(src), RwImageGetHeight(src), RGBA_DEPTH);
        if (!temp) {
            RwImageFreePixels(dst);
            RwImageDestroy(dst);
            return NULL;
        }
        if (!RwImageAllocatePixels(temp)) {
            RwImageDestroy(temp);
            RwImageFreePixels(dst);
            RwImageDestroy(dst);
            return NULL;
        }
        RwImageCopy(temp, src);
        if (!RwImageResample(dst, temp)) {
            RwImageFreePixels(temp);
            RwImageDestroy(temp);
            RwImageFreePixels(dst);
            RwImageDestroy(dst);
            return NULL;
        }
        RwImageFreePixels(temp);
        RwImageDestroy(temp);
    } else if (!RwImageResample(dst, src)) {
        RwImageFreePixels(dst);
        RwImageDestroy(dst);
        return NULL;
    }
    return dst;
}
