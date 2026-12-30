#ifndef RWPRIVATE_H
#define RWPRIVATE_H

#include "rwsdk.h"

/* Private type, member and macro names are ours. Global and function
 * symbols come from SLES_506.36. */
#define NULL ((void *)0)
#define TRUE 1
#define FALSE 0

enum StandardOperation {
    STANDARD_RGB_TO_PIXEL = 2,
    STANDARD_PIXEL_TO_RGB = 3,
    STANDARD_IMAGE_FROM_RASTER = 6,
    STANDARD_RASTER_FROM_IMAGE = 7,
    STANDARD_RASTER_FORMAT = 9
};

/* The symbol spans 16 KiB. Registered module data follows the fixed globals. */
extern RwUInt8 ourGlobals[16384] __attribute__((aligned(16)));
#define ENGINE (*(RwGlobals *)ourGlobals)
#define MODULE_GLOBALS(type, module) \
    ((type *)(ourGlobals + (module).globalsOffset))

RwInt32 _rwerror(RwInt32 code, ...);
RwError *RwErrorSet(RwError *error);
#define CORE_ERROR(args) do { \
    RwError error; \
    error.pluginID = rwID_COREPLUGIN; \
    error.errorCode = _rwerror args; \
    RwErrorSet(&error); \
} while (0)

RwInt32 RwRasterGetFormat(const RwRaster *raster);
RwImage *RwImageCreate(RwInt32 width, RwInt32 height, RwInt32 depth);
RwImage *RwImageSetPixels(RwImage *image, RwUInt8 *pixels);
RwImage *RwImageAllocatePixels(RwImage *image);
RwImage *RwImageFreePixels(RwImage *image);
RwFreeList *RwFreeListCreate(RwInt32 size, RwInt32 count, RwInt32 alignment);
RwBool RwFreeListDestroy(RwFreeList *list);

#define IMAGE_EXTENSION_SIZE 20
#define IMAGE_BUFFER_SIZE 256
#define IMAGE_GAMMA_SIZE 256
#define IMAGE_POOL_SIZE 20
#define FORMAT_POOL_SIZE 3
#define STREAM_VERSION 0x304
#define CHUNK_HEADER_SIZE 12

typedef struct ImageFormat {
    RwChar lower[IMAGE_EXTENSION_SIZE];
    RwChar upper[IMAGE_EXTENSION_SIZE];
    RwImageCallBackRead read;
    RwImageCallBackWrite write;
    struct ImageFormat *next;
} ImageFormat;

typedef struct ImageGlobals {
    RwFreeList *images;
    RwChar *path;
    RwInt32 pathSize;
    RwUInt8 correct[IMAGE_GAMMA_SIZE];
    RwUInt8 uncorrect[IMAGE_GAMMA_SIZE];
    RwReal gamma;
    RwChar *fullName;
    RwInt32 fullNameSize;
    RwFreeList *formats;
    ImageFormat *firstFormat;
} ImageGlobals;

typedef struct ImageReadRequest {
    RwImageCallBackRead read;
    RwImage *image;
} ImageReadRequest;

typedef struct ImageStreamHeader {
    RwInt32 width, height, depth, stride;
} ImageStreamHeader;

typedef RwChar *(*ImagePathCallback)(RwChar *name, void *data);

void *memcpy(void *dst, const void *src, size_t size);
void *memset(void *dst, int value, size_t size);
RwReal powf(RwReal x, RwReal y);
RwBool _rwpathisabsolute(const RwChar *path);
RwInt32 rwPluginRegistryAddPlugin(RwPluginRegistry *reg, RwInt32 size, RwUInt32 id,
                                  RwPluginObjectConstructor ctor,
                                  RwPluginObjectDestructor dtor, RwPluginObjectCopy copy);
RwInt32 rwPluginRegistryGetPluginOffset(const RwPluginRegistry *reg, RwUInt32 id);
const RwPluginRegistry *rwPluginRegistryInitObject(const RwPluginRegistry *reg, void *object);
const RwPluginRegistry *rwPluginRegistryDeInitObject(const RwPluginRegistry *reg, void *object);
RwStream *rwStreamWriteVersionedChunkHeader(RwStream *stream, RwUInt32 type,
                                            RwUInt32 size, RwUInt32 version);
RwUInt32 RwStreamRead(RwStream *stream, void *buffer, RwUInt32 size);
RwStream *RwStreamWrite(RwStream *stream, const void *buffer, RwUInt32 size);
RwStream *RwStreamSkip(RwStream *stream, RwUInt32 size);
void *RwMemNative32(void *data, RwUInt32 size);
void *RwMemLittleEndian32(void *data, RwUInt32 size);
RwBool RwImageSetGamma(RwReal gamma);
RwImage *RwImageCopy(RwImage *dst, const RwImage *src);
RwUInt32 RwImageStreamGetSize(const RwImage *image);
void _rwImageGammaCorrectArrayOfRGBA(RwRGBA *dst, const RwRGBA *src, RwInt32 count);
void _rwImageGammaUnCorrectArrayOfRGBA(RwRGBA *dst, const RwRGBA *src, RwInt32 count);

void *malloc(size_t size);
void free(void *ptr);
void *realloc(void *ptr, size_t size);
void qsort(void *base, size_t count, size_t size, int (*compare)(const void *, const void *));

typedef union MatrixStorage {
    RwMatrix matrix;
    RwUInt64 words[sizeof(RwMatrix) / sizeof(RwUInt64)];
} MatrixStorage;

typedef struct MatrixGlobals {
    RwFreeList *matrices;
    RwUInt32 optimizations;
    rwMatrixMultFn multiply;
} MatrixGlobals;

RwReal sqrtf(RwReal x);
RwReal fabsf(RwReal x);
RwReal sinf(RwReal x);
RwReal cosf(RwReal x);
RwReal atan2f(RwReal y, RwReal x);
RwReal RwV3dLength(const RwV3d *v);

#define RAS_MAGIC_LE 0x956aa659u
#define RAS_ESCAPE 0x80
#define BMP_SIGNATURE 0x4d42
#define BMP_FILE_SIZE 14
#define BMP_INFO_SIZE 40
#define BMP_CORE_SIZE 12
#define MAX_PALETTE 256
#define OPAQUE 255

enum RasEncoding { RAS_OLD, RAS_STANDARD, RAS_ENCODED, RAS_RGB };
enum RasMap { RAS_NO_MAP, RAS_RGB_MAP, RAS_RAW_MAP };
typedef struct RasHeader {
    RwUInt32 magic;
    RwInt32 width, height, depth, length, type, mapType, mapLength;
} RasHeader;

enum BmpVariant { BMP_WINDOWS = 1, BMP_OS2 = 2 };
enum BmpCompression { BMP_RGB, BMP_RLE8, BMP_RLE4 };
typedef struct BmpInfo {
    RwUInt16 signature;
    RwInt32 fileSize;
    RwUInt16 reserved1, reserved2;
    RwInt32 pixelOffset, headerSize;
    RwInt32 width, height;
    RwInt16 planes, depth;
    RwInt32 compression, imageSize, xResolution, yResolution;
    RwInt32 colours, important;
} BmpInfo;

typedef union BmpBuffer {
    RwUInt8 bytes[MAX_PALETTE * 4];
    struct {
        RwUInt32 size;
        RwUInt16 reserved1, reserved2;
        RwInt32 offset, headerSize;
    } file;
    struct {
        RwInt16 width, height, planes, depth;
    } core;
    struct {
        RwInt32 width, height;
        RwInt16 planes, depth;
        RwInt32 compression, imageSize, xResolution, yResolution, colours, important;
    } info;
} BmpBuffer;

RwStream *RwStreamWriteInt32(RwStream *stream, const RwInt32 *values, RwUInt32 size);

#endif
