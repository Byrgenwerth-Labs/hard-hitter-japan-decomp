#ifndef RWPRIVATE_H
#define RWPRIVATE_H

#include "rwsdk.h"

/* Private type, field, macro and constant names are ours. Global symbols
 * are from the executable. The engine uses a fixed 16 KiB instance. */
#define NULL ((void *)0)
#define TRUE 1
#define FALSE 0
extern RwUInt8 ourGlobals[16384];
#define ENGINE ((RwGlobals *)ourGlobals)
#define MODULE(type, info) ((type *)(ourGlobals + (info).globalsOffset))
#define STANDARD(index) (ENGINE->stdFunc[index])
#define ALLOC(list) ENGINE->memoryAlloc(list)
#define FREE(list, item) ENGINE->memoryFree(list, item)

#define INIT_LIST(list) do { \
    (list)->link.next = &(list)->link; \
    (list)->link.prev = &(list)->link; \
} while (0)
#define UNLINK(linkPtr) do { \
    (linkPtr)->prev->next = (linkPtr)->next; \
    (linkPtr)->next->prev = (linkPtr)->prev; \
} while (0)
#define PUSH_LINK(list, linkPtr) do { \
    (linkPtr)->next = (list)->link.next; \
    (linkPtr)->prev = &(list)->link; \
    (list)->link.next->prev = (linkPtr); \
    (list)->link.next = (linkPtr); \
} while (0)
#define LINK_OWNER(linkPtr, type, field) \
    ((type *)((RwUInt8 *)(linkPtr) - (unsigned int)&((type *)0)->field))

RwInt32 _rwerror(RwInt32 code, ...);
RwError *RwErrorSet(RwError *error);
#define CORE_ERROR(args) do { \
    RwError error; \
    error.pluginID = rwID_COREPLUGIN; \
    error.errorCode = _rwerror args; \
    RwErrorSet(&error); \
} while (0)

void *memset(void *ptr, int c, unsigned int count);
void *memcpy(void *dest, const void *src, unsigned int count);
RwFreeList *RwFreeListCreate(RwInt32 size, RwInt32 count, RwInt32 alignment);
RwBool RwFreeListDestroy(RwFreeList *list);
RwFreeList *RwFreeListForAllUsed(RwFreeList *list, RwFreeListCallBack cb, void *data);
RwInt32 rwGetNumEngineInstances(void);
RwInt32 rwPluginRegistryAddPlugin(RwPluginRegistry *reg, RwInt32 size, RwUInt32 id,
    RwPluginObjectConstructor construct, RwPluginObjectDestructor destruct,
    RwPluginObjectCopy copy);
RwInt32 rwPluginRegistryGetPluginOffset(const RwPluginRegistry *reg, RwUInt32 id);
const RwPluginRegistry *rwPluginRegistryInitObject(const RwPluginRegistry *reg, void *object);
const RwPluginRegistry *rwPluginRegistryDeInitObject(const RwPluginRegistry *reg, void *object);
void rwResourcesPurge(void);

enum {
    STD_RASTER_CREATE = 4, STD_RASTER_DESTROY = 5,
    STD_TEXTURE_RASTER = 8, STD_RASTER_CONTEXT = 11, STD_RASTER_SUB = 12,
    STD_RASTER_CLEAR_RECT = 13, STD_RASTER_CLEAR = 14,
    STD_RASTER_LOCK = 15, STD_RASTER_UNLOCK = 16,
    STD_RASTER_RENDER = 17, STD_RASTER_SCALED = 18, STD_RASTER_FAST = 19,
    STD_RASTER_SHOW = 20, STD_PALETTE_LOCK = 23, STD_PALETTE_UNLOCK = 24,
    STD_RASTER_LEVELS = 28
};

typedef struct RasterGlobals {
    RwRaster *stack[10];
    RwInt32 top;
    RwRaster dummy;
    RwFreeList *freeList;
} RasterGlobals;

RwInt32 RwRasterGetFormat(const RwRaster *raster);
RwInt32 RwRasterGetNumLevels(RwRaster *raster);

enum { CHUNK_HEADER_SIZE = 12, VERSION_MIN = 0x301, VERSION_CURRENT = 0x304 };
RwStream *RwStreamSkip(RwStream *stream, RwUInt32 offset);
RwBool rwStreamReadChunkHeader(RwStream *stream, RwUInt32 *id, RwUInt32 *size, RwUInt32 *version);
RwStream *rwStreamWriteVersionedChunkHeader(RwStream *stream, RwUInt32 id,
                                             RwUInt32 size, RwUInt32 version);
RwFrame *RwFrameForAllObjects(RwFrame *frame, RwObjectCallBack callback, void *data);

extern const unsigned char _ctype_[];
char *ctime(const RwInt64 *time);
int sprintf(char *str, const char *format, ...);
int vsprintf(char *str, const char *format, void *args);
int sscanf(const char *str, const char *format, ...);
char *strcpy(char *dst, const char *src);
char *strncpy(char *dst, const char *src, size_t length);
char *strcat(char *dst, const char *src);
char *strncat(char *dst, const char *src, size_t length);
char *strstr(const char *str, const char *part);
int strcmp(const char *a, const char *b);
size_t strlen(const char *str);
char *strtok(char *str, const char *delim);

typedef struct ResourceGlobals {
    RwInt32 arenaSize, allocated, evicted;
    RwLinkList firstList, secondList;
    RwLinkList *old, *current;
} ResourceGlobals;

typedef struct StreamGlobals {
    RwFreeList *freeList;
} StreamGlobals;

#define MEM ENGINE->memoryFuncs
#define FILES ENGINE->fileFuncs
#define STRINGS ENGINE->stringFuncs

typedef struct TextureGlobals {
    RwLinkList dictionaries;
    RwFreeList *textures, *dicts;
    RwTexDictionary *current;
    RwTextureCallBackRead read;
    RwBool mipmap, autoMipmap;
    /* Guess from the pointer and halfword cleared together on close. */
    RwUInt8 *buffer;
    RwUInt16 bufferSize;
    RwTextureCallBackMipmapGeneration generate;
    RwTextureCallBackMipmapName mipName;
} TextureGlobals;
extern RwPluginRegistry textureTKList, texDictTKList;

/* Quantizer fields are inferred from rwPalQuantInit. The roles of the
 * two work arrays are guesses based on their element sizes. */
typedef struct PaletteQuantizer {
    RwUInt64 *keys;
    RwUInt32 *indices;
    void *root;
    RwFreeList *nodes;
} PaletteQuantizer;

RwBool rwPalQuantInit(PaletteQuantizer *quant);
void rwPalQuantTerm(PaletteQuantizer *quant);
void rwPalQuantAddImage(PaletteQuantizer *quant, RwImage *image, RwReal weight);
RwInt32 rwPalQuantResolvePalette(RwRGBA *palette, RwInt32 count, PaletteQuantizer *quant);
void rwPalQuantMatchImage(RwUInt8 *pixels, RwInt32 stride, RwInt32 depth, RwBool dither,
                          PaletteQuantizer *quant, RwImage *image);
#define RGBA_DEPTH 32
const RwChar *RwImageFindFileType(const RwChar *name);
RwImage *RwImageCreate(RwInt32 width, RwInt32 height, RwInt32 depth);
RwImage *RwImageAllocatePixels(RwImage *image);
RwImage *RwImageFreePixels(RwImage *image);
RwImage *RwImageCopy(RwImage *dst, const RwImage *src);
RwImage *RwImageResample(RwImage *dst, const RwImage *src);
RwImage *RwImageCreateResample(const RwImage *src, RwInt32 width, RwInt32 height);
RwRGBA *RwImageGetPalette(const RwImage *image);
RwUInt8 *RwImageGetPixels(const RwImage *image);
RwImage *RwImageSetPalette(RwImage *image, RwRGBA *palette);
RwImage *RwImageGammaCorrect(RwImage *image);
RwImage *RwImageSetFromRaster(RwImage *image, RwRaster *raster);
RwBool RwTextureGenerateMipmapName(RwChar *name, RwChar *mask, RwUInt8 level, RwInt32 format);
RwTexDictionary *RwTexDictionaryForAllTextures(RwTexDictionary *dict, RwTextureCallBack cb,
                                                void *data);

typedef struct VectorGlobals {
    RwUInt32 *sqrtTable, *invSqrtTable;
    rwVectorMultFn point, vector;
} VectorGlobals;

#endif
