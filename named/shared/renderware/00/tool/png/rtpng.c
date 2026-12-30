#include "rwprivate.h"

#define PNG_PLUGIN_ID 0x10d
#define PNG_VERSION "1.0.5"
#define PNG_GRAY 0
#define PNG_RGB 2
#define PNG_PALETTE 3
#define PNG_GRAY_ALPHA 4
#define PNG_RGBA 6
#define PNG_INFO_PLTE 8
#define PNG_INFO_tRNS 16
#define PNG_FILLER_AFTER 1

static void *PNGMalloc(PngState *, RwUInt32);
static void PNGFree(PngState *, void *);
static void PNGRead(PngState *, RwUInt8 *, RwUInt32);
static void PNGWrite(PngState *, RwUInt8 *, RwUInt32);
static void PNGFlush(PngState *);

/* Encode an indexed or RGBA image, splitting palette alpha into a tRNS chunk. */
RwImage *RtPNGImageWrite(RwImage *image, const RwChar *name)
{
    RwStream *stream;
    if (name && image && (stream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMWRITE, name))) {
        RwUInt8 **rows = NULL;
        PngInfo *info = NULL;
        PngState *png = NULL;
        RwUInt64 width = 0, height = 0;
        RwInt32 depth, bits = 0, type = 0, stride, i;
        RwRGBA *palette = NULL;
        PngColor *colors;
        RwUInt8 *alpha, *pixels;

        png = png_create_write_struct_2(PNG_VERSION, NULL, NULL, NULL, NULL, PNGMalloc, PNGFree);
        if (!png) {
            RwStreamClose(stream, NULL);
            return NULL;
        }
        info = png_create_info_struct(png);
        if (!info) {
            RwStreamClose(stream, NULL);
            png_destroy_write_struct(&png, NULL);
            return NULL;
        }
        if (setjmp(png->jmpbuf)) {
            RwStreamClose(stream, NULL);
            png_destroy_write_struct(&png, NULL);
            return NULL;
        }
        png_set_write_fn(png, stream, PNGWrite, PNGFlush);
        depth = RwImageGetDepth(image);
        width = RwImageGetWidth(image);
        height = RwImageGetHeight(image);
        switch (depth) {
        case 32:
            bits = 8;
            type = PNG_RGBA;
            palette = NULL;
            break;
        case 4:
        case 8:
            bits = 8;
            palette = RwImageGetPalette(image);
            type = PNG_PALETTE;
            break;
        }
        png_set_IHDR(png, info, width, height, bits, type, 0, 0, 0);
        if (type == PNG_PALETTE) {
            colors = PNGMalloc(png, sizeof(PngColor) * (1 << depth));
            alpha = PNGMalloc(png, 1 << depth);
            for (i = 0; i < (1 << depth); i++) {
                colors[i].red = palette[i].red;
                colors[i].green = palette[i].green;
                colors[i].blue = palette[i].blue;
                alpha[i] = palette[i].alpha;
            }
            png_set_PLTE(png, info, colors, 1 << depth);
            png_set_tRNS(png, info, alpha, 1 << depth, NULL);
        } else {
            colors = NULL;
            alpha = NULL;
        }
        png_write_info(png, info);
        pixels = RwImageGetPixels(image);
        stride = image->stride;
        rows = RwMalloc((RwInt32)height * sizeof(*rows));
        if (!rows) {
            png_destroy_write_struct(&png, NULL);
            RwStreamClose(stream, NULL);
            return NULL;
        }
        for (i = 0; i < (RwInt32)height; i++)
            rows[i] = pixels + stride * i;
        png_write_image(png, rows);
        png_write_end(png, info);
        if (colors) {
            PNGFree(png, colors);
            PNGFree(png, alpha);
        }
        png_destroy_write_struct(&png, NULL);
        RwStreamClose(stream, NULL);
    }
    return image;
}

/* Decode PNG rows into the image's own stride and reconstruct its palette. */
RwImage *RtPNGImageRead(const RwChar *name)
{
    RwImage *image;
    RwStream *stream;
    if (name) {
        stream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMREAD, name);
        if (stream) {
            RwUInt8 **rows = NULL;
            PngInfo *info = NULL;
            PngState *png = NULL;
            RwUInt64 width = 0, height = 0, depth = 0;
            RwInt32 bits, type, interlace, count, numAlpha, stride, i;
            PngColor *colors;
            RwUInt8 *alpha, *pixels;
            void *transparent;
            RwRGBA *palette;

            png = png_create_read_struct_2(PNG_VERSION, NULL, NULL, NULL, NULL, PNGMalloc, PNGFree);
            if (!png) {
                RwStreamClose(stream, NULL);
                return NULL;
            }
            info = png_create_info_struct(png);
            if (!info) {
                RwStreamClose(stream, NULL);
                png_destroy_read_struct(&png, NULL, NULL);
                return NULL;
            }
            if (setjmp(png->jmpbuf)) {
                if (rows) {
                    RwFree(rows);
                    rows = NULL;
                }
                RwStreamClose(stream, NULL);
                png_destroy_read_struct(&png, &info, NULL);
                png = NULL;
                info = NULL;
                return NULL;
            }
            png_set_read_fn(png, stream, PNGRead);
            png_read_info(png, info);
            png_get_IHDR(png, info, &width, &height, &bits, &type, &interlace, NULL, NULL);
            png_set_strip_16(png);
            switch (type) {
            case PNG_PALETTE:
                depth = 8;
                if (bits < 8) {
                    png_set_packing(png);
                    depth = 4;
                }
                break;
            case PNG_GRAY:
                depth = 8;
                if (bits < 8) {
                    png_set_gray_1_2_4_to_8(png);
                    depth = 4;
                }
                break;
            case PNG_GRAY_ALPHA:
                depth = 32;
                png_set_gray_to_rgb(png);
                break;
            case PNG_RGB:
                depth = 32;
                png_set_filler(png, 255, PNG_FILLER_AFTER);
                break;
            case PNG_RGBA:
                depth = 32;
                break;
            }
            image = RwImageCreate(width, height, depth);
            if (image) {
                if (!RwImageAllocatePixels(image)) {
                    RwImageDestroy(image);
                    RwStreamClose(stream, NULL);
                    return NULL;
                }
                pixels = RwImageGetPixels(image);
                palette = RwImageGetPalette(image);
                stride = image->stride;
                rows = RwMalloc((RwInt32)height * sizeof(*rows));
                if (!rows) {
                    RwImageFreePixels(image);
                    RwImageDestroy(image);
                    RwStreamClose(stream, NULL);
                    return NULL;
                }
                for (i = 0; i < (RwInt32)height; i++)
                    rows[i] = pixels + i * stride;
                if ((depth == 4 || depth == 8) && palette) {
                    for (i = 0; i < (1 << depth); i++) {
                        palette[i].red = palette[i].green = palette[i].blue = i;
                        palette[i].alpha = 255;
                    }
                    if (png_get_valid(png, info, PNG_INFO_PLTE)) {
                        png_get_PLTE(png, info, &colors, &count);
                        for (i = 0; i < count; i++) {
                            palette[i].red = colors[i].red;
                            palette[i].green = colors[i].green;
                            palette[i].blue = colors[i].blue;
                        }
                    }
                    if (png_get_valid(png, info, PNG_INFO_tRNS)) {
                        png_get_tRNS(png, info, &alpha, &numAlpha, &transparent);
                        for (i = 0; i < numAlpha; i++)
                            palette[i].alpha = alpha[i];
                    }
                }
                png_read_image(png, rows);
                png_read_end(png, info);
                png_destroy_read_struct(&png, &info, NULL);
                png = NULL;
                info = NULL;
                RwFree(rows);
                rows = NULL;
            }
            RwStreamClose(stream, NULL);
            return image;
        }
    } else {
        RW_ERROR(PNG_PLUGIN_ID, (E_RW_NULLP));
    }
    return NULL;
}

/* Report use of the legacy entry point and forward the write. */
RwImage *RwImageWritePNG(RwImage *image, const RwChar *name)
{
    RW_ERROR(PNG_PLUGIN_ID, (E_RW_REDUNDANT_FUNCTION));
    return RtPNGImageWrite(image, name);
}

/* Report use of the legacy entry point and forward the read. */
RwImage *RwImageReadPNG(const RwChar *name)
{
    RW_ERROR(PNG_PLUGIN_ID, (E_RW_REDUNDANT_FUNCTION));
    return RtPNGImageRead(name);
}

/* Route libpng allocations through the engine. */
static void *PNGMalloc(PngState *png, RwUInt32 size)
{
    return RwMalloc(size);
}

/* Release a libpng allocation through the engine. */
static void PNGFree(PngState *png, void *memory)
{
    RwFree(memory);
}

/* Supply compressed bytes from the bound stream. */
static void PNGRead(PngState *png, RwUInt8 *data, RwUInt32 length)
{
    if (png->io_ptr)
        RwStreamRead(png->io_ptr, data, length);
    else
        png_error(png, NULL);
}

/* Send compressed bytes to the bound stream. */
static void PNGWrite(PngState *png, RwUInt8 *data, RwUInt32 length)
{
    if (png->io_ptr)
        RwStreamWrite(png->io_ptr, data, length);
    else
        png_error(png, NULL);
}

/* No separate flush operation is performed. */
static void PNGFlush(PngState *png)
{
}
