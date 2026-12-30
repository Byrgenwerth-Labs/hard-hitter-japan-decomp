#include "rwprivate.h"

#define MEMORY ENGINE.memoryFuncs
#define DEPTH_PAIR(src, dst) (((src) << 8) | (dst))
#define FIVE_BITS 0xf8
#define SIX_BITS 0xfc
#define UNPACK_INDICES(bits, output) do { \
    RwInt32 shift = 8 - (bits); \
    RwInt32 packed = *src++; \
    while (width--) { \
        RwInt32 index = (packed >> shift) & ((1 << (bits)) - 1); \
        output; \
        shift -= (bits); \
        if (shift < 0) { \
            packed = *src++; \
            shift = 8 - (bits); \
        } \
    } \
} while (0)

/* Unpack a file scanline into image indices or RGBA colours. */
static RwBool rwImageSetSpan(RwImage *image, RwInt32 y, const RwUInt8 *src,
                             RwInt32 depth, RwBool rgb)
{
    RwInt32 width = image->width;
    RwRGBA *palette = image->palette;
    RwUInt8 *dst = image->cpPixels + image->stride * y;
    RwRGBA *colour = (RwRGBA *)dst;
    const RwUInt16 *words;
    switch ((RwUInt32)DEPTH_PAIR(depth, image->depth)) {
    case DEPTH_PAIR(1, 4):
    case DEPTH_PAIR(1, 8):
        UNPACK_INDICES(1, *dst++ = index);
        break;
    case DEPTH_PAIR(4, 4):
    case DEPTH_PAIR(4, 8):
        UNPACK_INDICES(4, *dst++ = index);
        break;
    case DEPTH_PAIR(8, 8):
        memcpy(dst, src, width);
        break;
    case DEPTH_PAIR(1, 32):
        UNPACK_INDICES(1, *colour++ = palette[index]);
        break;
    case DEPTH_PAIR(4, 32):
        UNPACK_INDICES(4, *colour++ = palette[index]);
        break;
    case DEPTH_PAIR(8, 32):
        while (width--)
            *colour++ = palette[*src++];
        break;
    case DEPTH_PAIR(15, 32):
        words = (const RwUInt16 *)src;
        while (width--) {
            RwInt32 value = *words++;
            colour->red = (value >> 7) & FIVE_BITS;
            colour->green = (value >> 2) & FIVE_BITS;
            colour->blue = (value << 3) & FIVE_BITS;
            colour->alpha = OPAQUE;
            colour++;
        }
        break;
    case DEPTH_PAIR(16, 32):
        words = (const RwUInt16 *)src;
        while (width--) {
            RwInt32 value = *words++;
            colour->red = (value >> 8) & FIVE_BITS;
            colour->green = (value >> 3) & SIX_BITS;
            colour->blue = (value << 3) & FIVE_BITS;
            colour->alpha = OPAQUE;
            colour++;
        }
        break;
    case DEPTH_PAIR(24, 32):
        if (rgb) {
            while (width--) {
                colour->red = *src++;
                colour->green = *src++;
                colour->blue = *src++;
                colour->alpha = OPAQUE;
                colour++;
            }
        } else {
            while (width--) {
                colour->blue = *src++;
                colour->green = *src++;
                colour->red = *src++;
                colour->alpha = OPAQUE;
                colour++;
            }
        }
        break;
    case DEPTH_PAIR(32, 32):
        while (width--) {
            colour->red = *src++;
            colour->green = *src++;
            colour->blue = *src++;
            colour->alpha = OPAQUE;
            colour++;
            src++;
        }
        break;
    default:
        CORE_ERROR((E_RW_INVIMAGEDEPTH));
        return FALSE;
    }
    return TRUE;
}

/* Reverse the byte order of the eight words in a Sun raster header. */
static inline void SwapRasHeader(RasHeader *header)
{
    RwUInt32 *field = (RwUInt32 *)header;
    RwInt32 count = sizeof(*header) / sizeof(*field);
    while (count--) {
        RwUInt32 value = *field;
        RwUInt8 *bytes = (RwUInt8 *)&value;
        RwUInt8 temp = bytes[0];
        bytes[0] = bytes[3];
        bytes[3] = temp;
        temp = bytes[1];
        bytes[1] = bytes[2];
        bytes[2] = temp;
        *field++ = value;
    }
}

#define RAS_ROW_SIZE(h) (((((h).width * (h).depth + 7) / 8) + 1) & ~1)

/* Read a Sun raster, its optional colour map and raw or encoded rows. */
RwImage *RwImageReadRAS(const RwChar *name)
{
    RwStream *stream;
    CORE_ERROR((E_RW_REDUNDANT_FUNCTION));
    stream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMREAD, name);
    if (stream) {
        RwImage *image;
        RasHeader header;
        RwBool rgb;
        RwUInt8 *row;
        RwInt32 depth, stride, y, i;
        if (RwStreamRead(stream, &header, sizeof(header)) != sizeof(header)) {
            RwStreamClose(stream, NULL);
            return NULL;
        }
        rgb = FALSE;
        RwMemNative32(&header.magic, sizeof(header.magic));
        if (header.magic != RAS_MAGIC_LE) {
            RwStreamClose(stream, NULL);
            return NULL;
        }
        SwapRasHeader(&header);
        if (header.length)
            header.length = header.width * header.height;
        switch (header.depth) {
        case 1:
        case 4:
            depth = 4;
            break;
        case 8:
            depth = 8;
            break;
        case 24:
        case 32:
            depth = 32;
            break;
        default:
            CORE_ERROR((E_RW_INVIMAGEFORMAT));
            RwStreamClose(stream, NULL);
            return NULL;
        }
        image = RwImageCreate(header.width, header.height, depth);
        if (!image)
            return NULL;
        if (!RwImageAllocatePixels(image)) {
            RwImageDestroy(image);
            RwStreamClose(stream, NULL);
            return NULL;
        }
        if (header.mapType && header.mapLength) {
            RwUInt8 *map = MEMORY.rwmalloc(header.mapLength);
            if (!map) {
                CORE_ERROR((E_RW_NOMEM, header.mapLength));
                RwImageFreePixels(image);
                RwImageDestroy(image);
                RwStreamClose(stream, NULL);
                return NULL;
            }
            if (RwStreamRead(stream, map, header.mapLength) != header.mapLength) {
                RwImageFreePixels(image);
                RwImageDestroy(image);
                RwStreamClose(stream, NULL);
                return NULL;
            }
            switch (header.mapType) {
            case RAS_RGB_MAP:
            {
                RwInt32 count = header.mapLength / 3;
                for (i = 0; i < count; i++) {
                    image->palette[i].red = map[i];
                    image->palette[i].green = map[count + i];
                    image->palette[i].blue = map[2 * count + i];
                    image->palette[i].alpha = OPAQUE;
                }
                break;
            }
            case RAS_RAW_MAP:
                for (i = 0; i < header.mapLength; i++) {
                    image->palette[i].red = map[i];
                    image->palette[i].green = map[i];
                    image->palette[i].blue = map[i];
                    image->palette[i].alpha = OPAQUE;
                }
                break;
            }
            MEMORY.rwfree(map);
        } else if (header.depth == 1) {
            image->palette[0].red = 0;
            image->palette[0].green = 0;
            image->palette[0].blue = 0;
            image->palette[0].alpha = OPAQUE;
            image->palette[1].red = 255;
            image->palette[1].green = 255;
            image->palette[1].blue = 255;
            image->palette[1].alpha = OPAQUE;
            header.mapLength = 2;
        } else if (header.depth == 8) {
            for (i = 0; i < MAX_PALETTE; i++) {
                image->palette[i].red = i;
                image->palette[i].green = i;
                image->palette[i].blue = i;
            }
            header.mapLength = MAX_PALETTE;
        }
        stride = RAS_ROW_SIZE(header);
        row = MEMORY.rwmalloc(stride);
        if (!row) {
            CORE_ERROR((E_RW_NOMEM, stride));
            RwImageFreePixels(image);
            RwImageDestroy(image);
            RwStreamClose(stream, NULL);
            return NULL;
        }
        switch (header.type) {
        case RAS_RGB:
            rgb = TRUE;
            /* fall through */
        case RAS_STANDARD:
        case RAS_OLD:
            for (y = 0; y < header.height; y++) {
                if (RwStreamRead(stream, row, stride) != stride) {
                    MEMORY.rwfree(row);
                    RwImageFreePixels(image);
                    RwImageDestroy(image);
                    RwStreamClose(stream, NULL);
                    return NULL;
                }
                rwImageSetSpan(image, y, row, header.depth, rgb);
            }
            break;
        case RAS_ENCODED:
        {
            RwUInt8 *cursor = row, value, count;
            RwInt32 left = stride;
            y = header.height;
            /* The original tests the old count and advances the cursor across rows. */
            while (y) {
                if (RwStreamRead(stream, &value, 1) != 1) {
                    MEMORY.rwfree(row);
                    RwImageFreePixels(image);
                    RwImageDestroy(image);
                    RwStreamClose(stream, NULL);
                    return NULL;
                }
                if (value != RAS_ESCAPE) {
                    *cursor++ = value;
                    if (left-- <= 0) {
                        rwImageSetSpan(image, y--, row, header.depth, FALSE);
                        left = stride;
                    }
                } else {
                    if (RwStreamRead(stream, &count, 1) != 1) {
                        MEMORY.rwfree(row);
                        RwImageFreePixels(image);
                        RwImageDestroy(image);
                        RwStreamClose(stream, NULL);
                        return NULL;
                    }
                    if (count) {
                        if (RwStreamRead(stream, &value, 1) != 1) {
                            MEMORY.rwfree(row);
                            RwImageFreePixels(image);
                            RwImageDestroy(image);
                            RwStreamClose(stream, NULL);
                            return NULL;
                        }
                    } else
                        value = RAS_ESCAPE;
                    for (i = count; i >= 0; i--) {
                        *cursor++ = value;
                        if (left-- <= 0) {
                            rwImageSetSpan(image, y--, row, header.depth, FALSE);
                            left = stride;
                        }
                    }
                }
            }
            break;
        }
        default:
            CORE_ERROR((E_RW_INVIMAGEFORMAT));
            MEMORY.rwfree(row);
            RwImageFreePixels(image);
            RwImageDestroy(image);
            RwStreamClose(stream, NULL);
            return NULL;
        }
        MEMORY.rwfree(row);
        RwStreamClose(stream, NULL);
        return image;
    }
    return NULL;
}

/* Write three palette planes and then the indexed raster rows. */
static RwImage *rwImageWriteRAS4or8(RwImage *image, RwStream *stream, RwInt32 stride)
{
    RwRGBA colours[MAX_PALETTE];
    RwInt32 count = 1 << image->depth;
    RwRGBA *palette = image->palette;
    RwUInt8 *row;
    RwInt32 i;
    if (image->flags & rwIMAGEGAMMACORRECTED) {
        _rwImageGammaUnCorrectArrayOfRGBA(colours, palette, count);
        palette = colours;
    }
    for (i = 0; i < count; i++) {
        if (!RwStreamWrite(stream, &palette[i].red, 1)) {
            RwStreamClose(stream, NULL);
            return NULL;
        }
    }
    for (i = 0; i < count; i++) {
        if (!RwStreamWrite(stream, &palette[i].green, 1)) {
            RwStreamClose(stream, NULL);
            return NULL;
        }
    }
    for (i = 0; i < count; i++) {
        if (!RwStreamWrite(stream, &palette[i].blue, 1)) {
            RwStreamClose(stream, NULL);
            return NULL;
        }
    }
    row = image->cpPixels;
    for (i = 0; i < image->height; i++) {
        if (!RwStreamWrite(stream, row, stride)) {
            RwStreamClose(stream, NULL);
            return NULL;
        }
        row += image->stride;
    }
    return image;
}

/* Output true-colour Sun raster rows in BGR order with even byte lengths. */
static inline RwImage *WriteRasColours(RwImage *image, RwStream *stream, RwInt32 stride)
{
    RwInt32 x, y;
    RwUInt8 bgr[3];
    for (y = 0; y < image->height; y++) {
        RwRGBA *pixel = (RwRGBA *)(image->cpPixels + y * image->stride);
        for (x = 0; x < stride / 3; x++, pixel++) {
            if (image->flags & rwIMAGEGAMMACORRECTED) {
                RwRGBA colour;
                _rwImageGammaUnCorrectArrayOfRGBA(&colour, pixel, 1);
                bgr[2] = colour.red;
                bgr[1] = colour.green;
                bgr[0] = colour.blue;
            } else {
                bgr[2] = pixel->red;
                bgr[1] = pixel->green;
                bgr[0] = pixel->blue;
            }
            if (!RwStreamWrite(stream, bgr, sizeof(bgr))) {
                RwStreamClose(stream, NULL);
                return NULL;
            }
        }
        if (stride % 3 && !RwStreamWrite(stream, bgr, stride % 3)) {
            RwStreamClose(stream, NULL);
            return NULL;
        }
    }
    return image;
}

/* Write the big-endian raster header and dispatch the scanline writer. */
RwImage *RwImageWriteRAS(RwImage *image, const RwChar *name)
{
    RwStream *stream;
    CORE_ERROR((E_RW_REDUNDANT_FUNCTION));
    stream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMWRITE, name);
    if (stream) {
        RasHeader header;
        RwInt32 stride;
        switch (image->depth) {
        case 4:
        case 8:
            header.depth = image->depth;
            header.mapLength = 3 << image->depth;
            break;
        case 32:
            header.depth = 24;
            header.mapLength = 0;
            break;
        default:
            CORE_ERROR((E_RW_INVIMAGEDEPTH));
            return NULL;
        }
        header.width = image->width;
        header.height = image->height;
        header.type = RAS_STANDARD;
        header.mapType = RAS_RGB_MAP;
        stride = RAS_ROW_SIZE(header);
        header.length = stride * header.height;
        header.magic = 0;
        SwapRasHeader(&header);
        header.magic = RAS_MAGIC_LE;
        if (!RwStreamWrite(stream, &header, sizeof(header)))
            return NULL;
        switch (image->depth) {
        case 4:
        case 8:
            image = rwImageWriteRAS4or8(image, stream, stride);
            break;
        case 32:
            image = WriteRasColours(image, stream, stride);
            break;
        }
        RwStreamClose(stream, NULL);
        return image;
    }
    return NULL;
}

/* Decode a Windows or OS/2 bitmap, including RLE8 runs and literal spans. */
RwImage *RwImageReadBMP(const RwChar *name)
{
    RwStream *stream;
    CORE_ERROR((E_RW_REDUNDANT_FUNCTION));
    stream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMREAD, name);
    if (stream) {
        RwImage *image;
        BmpInfo info;
        BmpBuffer buffer;
        RwUInt8 *row;
        RwUInt32 position, size, signature;
        RwInt32 depth, stride, x, y;
        if (RwStreamRead(stream, &signature, sizeof(signature)) != sizeof(signature)) {
            RwStreamClose(stream, NULL);
            return NULL;
        }
        RwMemNative32(&signature, sizeof(signature));
        if ((RwUInt16)signature != BMP_SIGNATURE ||
            RwStreamRead(stream, buffer.bytes + 2, BMP_FILE_SIZE) != BMP_FILE_SIZE) {
            RwStreamClose(stream, NULL);
            return NULL;
        }
        info.pixelOffset = buffer.file.offset;
        info.headerSize = buffer.file.headerSize;
        info.colours = 0;
        size = info.headerSize - sizeof(RwInt32);
        if (RwStreamRead(stream, &buffer, size) != size) {
            RwStreamClose(stream, NULL);
            return NULL;
        }
        position = BMP_FILE_SIZE + size + sizeof(RwInt32);
        if (info.headerSize != BMP_CORE_SIZE) {
            info.width = buffer.info.width;
            info.height = buffer.info.height;
            info.planes = buffer.info.planes;
            info.depth = buffer.info.depth;
            info.compression = buffer.info.compression;
            info.colours = buffer.info.colours;
            if (info.compression == BMP_RLE4) {
                CORE_ERROR((E_RW_INVIMAGEFORMAT));
                RwStreamClose(stream, NULL);
                return NULL;
            }
        } else {
            info.width = buffer.core.width;
            info.height = buffer.core.height;
            info.planes = buffer.core.planes;
            info.depth = buffer.core.depth;
            info.colours = 0;
            info.compression = BMP_RGB;
        }
        if (info.colours <= 0 || info.colours > (1 << info.depth))
            info.colours = info.important = 1 << info.depth;
        switch (info.depth) {
        case 1:
        case 4:
            depth = 4;
            break;
        case 8:
            depth = 8;
            break;
        case 24:
        case 32:
        default:
            depth = 32;
            break;
        }
        image = RwImageCreate(info.width, info.height, depth);
        if (!image) {
            RwStreamClose(stream, NULL);
            return NULL;
        }
        if (!RwImageAllocatePixels(image)) {
            RwImageDestroy(image);
            RwStreamClose(stream, NULL);
            return NULL;
        }
        if (info.depth <= 8) {
            RwRGBA *palette = image->palette;
            if (info.headerSize == BMP_CORE_SIZE) {
                size = info.colours * 3;
                if (RwStreamRead(stream, &buffer, size) != size) {
                    RwStreamClose(stream, NULL);
                    return NULL;
                }
                position += size;
                for (x = 0; x < info.colours; x++) {
                    palette[x].red = buffer.bytes[x * 3 + 2];
                    palette[x].green = buffer.bytes[x * 3 + 1];
                    palette[x].blue = buffer.bytes[x * 3];
                    palette[x].alpha = OPAQUE;
                }
            } else if (info.headerSize == BMP_INFO_SIZE) {
                size = info.colours * 4;
                if (RwStreamRead(stream, &buffer, size) != size) {
                    RwStreamClose(stream, NULL);
                    return NULL;
                }
                position += size;
                for (x = 0; x < info.colours; x++) {
                    palette[x].red = buffer.bytes[x * 4 + 2];
                    palette[x].green = buffer.bytes[x * 4 + 1];
                    palette[x].blue = buffer.bytes[x * 4];
                    palette[x].alpha = OPAQUE;
                }
            } else {
                CORE_ERROR((E_RW_INVIMAGEFORMAT));
                RwStreamClose(stream, NULL);
                return NULL;
            }
        }
        if (!RwStreamSkip(stream, info.pixelOffset - position)) {
            RwImageDestroy(image);
            RwStreamClose(stream, NULL);
            return NULL;
        }
        stride = (info.width * info.depth + 7) / 8;
        stride = (stride + 3) & ~3;
        row = MEMORY.rwmalloc(((info.width + 7) & ~7) * 3);
        if (!row) {
            CORE_ERROR((E_RW_NOMEM, ((info.width + 7) & ~7) * 3));
            RwImageDestroy(image);
            RwStreamClose(stream, NULL);
            return NULL;
        }
        if (info.compression == BMP_RGB || info.depth == 24) {
            for (y = 0; y < info.height; y++) {
                if (RwStreamRead(stream, row, stride) != stride) {
                    MEMORY.rwfree(row);
                    RwImageDestroy(image);
                    RwStreamClose(stream, NULL);
                    return NULL;
                }
                rwImageSetSpan(image, info.height - y - 1, row, info.depth, FALSE);
            }
        } else if (info.compression == BMP_RLE8) {
            RwUInt8 run[2];
            for (y = 0; y < info.height; y++) {
                RwBool end = FALSE;
                x = 0;
                do {
                    if (RwStreamRead(stream, run, 2) != 2) {
                        MEMORY.rwfree(row);
                        RwImageDestroy(image);
                        RwStreamClose(stream, NULL);
                        return NULL;
                    }
                    if (run[0]) {
                        memset(row + x, run[1], run[0]);
                        x += run[0];
                    } else if (run[1] >= 3) {
                        if (RwStreamRead(stream, row + x, run[1]) != run[1]) {
                            MEMORY.rwfree(row);
                            RwImageDestroy(image);
                            RwStreamClose(stream, NULL);
                            return NULL;
                        }
                        x += run[1];
                        if ((run[1] & 1) && RwStreamRead(stream, run, 1) != 1) {
                            MEMORY.rwfree(row);
                            RwImageDestroy(image);
                            RwStreamClose(stream, NULL);
                            return NULL;
                        }
                    } else if (run[1] == 0)
                        end = TRUE;
                    else if (run[1] == 1) {
                        end = TRUE;
                        y = info.height - 1;
                    } else {
                        MEMORY.rwfree(row);
                        RwImageDestroy(image);
                        RwStreamClose(stream, NULL);
                        return NULL;
                    }
                } while (!end);
                rwImageSetSpan(image, info.height - y - 1, row, info.depth, TRUE);
            }
        } else {
            CORE_ERROR((E_RW_INVIMAGEFORMAT));
            MEMORY.rwfree(row);
            RwImageDestroy(image);
            RwStreamClose(stream, NULL);
            return NULL;
        }
        MEMORY.rwfree(row);
        RwStreamClose(stream, NULL);
        return image;
    }
    return NULL;
}

/* Get the size of the DIB header for a bitmap variant. */
static inline RwUInt32 BmpInfoSize(enum BmpVariant variant)
{
    RwUInt32 size = 0;
    switch (variant) {
    case BMP_WINDOWS:
        size = BMP_INFO_SIZE;
        break;
    case BMP_OS2:
        size = BMP_CORE_SIZE;
        break;
    }
    return size;
}

/* Compute the composite file and information header length. */
static inline RwUInt32 BmpPixelOffset(enum BmpVariant variant)
{
    RwUInt32 fileSize = 0;
    switch (variant) {
    case BMP_WINDOWS:
    case BMP_OS2:
        fileSize = BMP_FILE_SIZE;
        break;
    }
    return fileSize + BmpInfoSize(variant);
}

/* Compute the number of bytes per row, rounding up to a 32-bit boundary. */
static inline RwUInt32 BmpRowSize(enum BmpVariant variant, RwUInt32 depth, RwUInt32 width)
{
    RwUInt32 bytes = 0;
    switch (variant) {
    case BMP_WINDOWS:
    case BMP_OS2:
    {
        RwUInt32 bits = width * depth;
        if (bits % 32)
            bits += 32 - bits % 32;
        bytes = bits / 8;
        break;
    }
    }
    return bytes;
}

/* Write the two signature bytes, total length, reserved words and pixel offset. */
static RwUInt32 BMPwritefileheader(RwStream *stream, enum BmpVariant variant,
                                    RwUInt32 depth, RwUInt32 width, RwUInt32 height)
{
    RwUInt8 first, second;
    RwUInt16 reserved1, reserved2;
    RwInt32 fileSize, offset;
    first = 'B';
    RwStreamWrite(stream, &first, 1);
    second = 'M';
    RwStreamWrite(stream, &second, 1);
    fileSize = BmpPixelOffset(variant);
    fileSize += height * BmpRowSize(variant, depth, width);
    RwStreamWriteInt32(stream, &fileSize, sizeof(fileSize));
    reserved1 = 0;
    RwStreamWrite(stream, &reserved1, sizeof(reserved1));
    reserved2 = 0;
    RwStreamWrite(stream, &reserved2, sizeof(reserved2));
    offset = BmpPixelOffset(variant);
    RwStreamWriteInt32(stream, &offset, sizeof(offset));
    return BMP_FILE_SIZE;
}

/* Emit the Windows information header or the shorter OS/2 core header. */
static RwUInt32 BMPwriteinfoheader(RwStream *stream, enum BmpVariant variant,
                                    RwUInt32 depth, RwUInt32 width, RwUInt32 height)
{
    RwUInt16 planes, bits, coreWidth, coreHeight, corePlanes, coreBits;
    RwInt32 infoSize, columns, rows, compression, size, xRes, yRes, used, important, coreSize;
    RwUInt32 written = 0;
    RwUInt32 planesPerImage = 1;
    switch (variant) {
    case BMP_WINDOWS:
        written = BMP_INFO_SIZE;
        infoSize = written;
        RwStreamWriteInt32(stream, &infoSize, sizeof(infoSize));
        columns = width;
        RwStreamWriteInt32(stream, &columns, sizeof(columns));
        rows = height;
        RwStreamWriteInt32(stream, &rows, sizeof(rows));
        planes = planesPerImage;
        RwStreamWrite(stream, &planes, sizeof(planes));
        bits = depth;
        RwStreamWrite(stream, &bits, sizeof(bits));
        compression = BMP_RGB;
        RwStreamWriteInt32(stream, &compression, sizeof(compression));
        size = 0;
        RwStreamWriteInt32(stream, &size, sizeof(size));
        xRes = 0;
        RwStreamWriteInt32(stream, &xRes, sizeof(xRes));
        yRes = 0;
        RwStreamWriteInt32(stream, &yRes, sizeof(yRes));
        used = 0;
        RwStreamWriteInt32(stream, &used, sizeof(used));
        important = 0;
        RwStreamWriteInt32(stream, &important, sizeof(important));
        break;
    case BMP_OS2:
        written = BMP_CORE_SIZE;
        coreSize = written;
        RwStreamWriteInt32(stream, &coreSize, sizeof(coreSize));
        coreWidth = width;
        RwStreamWrite(stream, &coreWidth, sizeof(coreWidth));
        coreHeight = height;
        RwStreamWrite(stream, &coreHeight, sizeof(coreHeight));
        corePlanes = planesPerImage;
        RwStreamWrite(stream, &corePlanes, sizeof(corePlanes));
        coreBits = depth;
        RwStreamWrite(stream, &coreBits, sizeof(coreBits));
        break;
    }
    return written;
}

/* Resolve an indexed or direct-colour pixel for BMP output. */
static inline const RwRGBA *BmpColour(const RwImage *image, RwInt32 y, RwUInt32 x)
{
    if (image->depth == 32)
        return (const RwRGBA *)(image->cpPixels + (image->stride * y + x * sizeof(RwRGBA)));
    if (image->depth == 8 || image->depth == 4)
        return &image->palette[image->cpPixels[image->stride * y + x]];
    return NULL;
}

/* Write a padded BGR row in one pass or a pixel at a time without scratch space. */
static RwUInt32 BMPwriterow(RwStream *stream, const RwImage *image, RwInt32 y,
                            RwUInt32 width, RwUInt32 depth, RwUInt8 *buffer)
{
    RwUInt32 x, written = 0;
    if (buffer) {
        RwUInt8 *dst = buffer;
        for (x = 0; x < width; x++) {
            const RwRGBA *colour = BmpColour(image, y, x);
            dst[2] = colour->red;
            dst[1] = colour->green;
            dst[0] = colour->blue;
            dst += 3;
            written += 3;
        }
        RwStreamWrite(stream, buffer, written);
    } else {
        for (x = 0; x < width; x++) {
            RwUInt8 bgr[3];
            const RwRGBA *colour = BmpColour(image, y, x);
            bgr[2] = colour->red;
            bgr[1] = colour->green;
            bgr[0] = colour->blue;
            RwStreamWrite(stream, bgr, sizeof(bgr));
            written += 3;
        }
    }
    while (written % 4) {
        RwUInt8 pad = 0;
        RwStreamWrite(stream, &pad, 1);
        written++;
    }
    return written;
}

static RwBool BMPEncode(RwStream *stream, enum BmpVariant variant, RwUInt32 width,
                        RwUInt32 height, const RwImage *image);

/* Open and close the stream around the selected bitmap encoder. */
static inline RwImage *BmpWriteFile(RwImage *image, const RwChar *name, enum BmpVariant variant)
{
    RwStream *stream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMWRITE, name);
    if (!stream)
        return NULL;
    BMPEncode(stream, variant, image->width, image->height, image);
    RwStreamClose(stream, NULL);
    return image;
}

/* Encode a 24-bit bitmap from the last scanline to the first. */
static RwBool BMPEncode(RwStream *stream, enum BmpVariant variant, RwUInt32 width,
                        RwUInt32 height, const RwImage *image)
{
    RwUInt8 *buffer;
    RwInt32 y;
    BMPwritefileheader(stream, variant, 24, width, height);
    BMPwriteinfoheader(stream, variant, 24, width, height);
    buffer = MEMORY.rwmalloc(width * 3);
    for (y = height - 1; y >= 0; y--)
        BMPwriterow(stream, image, y, width, 24, buffer);
    if (buffer)
        MEMORY.rwfree(buffer);
    return variant == BMP_WINDOWS || variant == BMP_OS2;
}

/* Open a stream and write a Windows bitmap. */
RwImage *RwImageWriteBMP(RwImage *image, const RwChar *name)
{
    CORE_ERROR((E_RW_REDUNDANT_FUNCTION));
    return BmpWriteFile(image, name, BMP_WINDOWS);
}
