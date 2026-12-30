#include "rwprivate.h"

#define STRING_BLOCK 64
#define TEXTURE_NAME_BUFFER 128
#define FILTER_MASK 0xff
#define ADDRESS_U_MASK 0x0f
#define ADDRESS_V_MASK 0xf0
#define ADDRESS_SHIFT 8
#define FLAGS_SHIFT 16

static RwBool babintexIssuedVersionWarning = FALSE;
static RwChar nullString[] = "";
static RwTexture *addNativeTextureSize(RwTexture *texture, void *data);
static RwTexture *countTexturesInDictionary(RwTexture *texture, void *data);
static RwTexture *writeNativeTexture(RwTexture *texture, void *data);
static RwTexture *destroyTexture(RwTexture *texture, void *data);

/* Read an ordinary string in blocks, allocating storage if needed. */
static inline RwChar *readString(RwChar *dest, RwStream *stream, RwUInt32 length)
{
    RwUInt8 block[STRING_BLOCK];
    RwChar *out;
    RwUInt32 remaining = length;
    if (!dest) {
        dest = GLOBALS->memoryFuncs.rwmalloc(length);
        if (!dest) {
            CORE_ERROR((E_RW_NOMEM, length));
            return NULL;
        }
    }
    out = dest;
    while (remaining) {
        RwUInt32 i;
        RwUInt32 bytes = remaining <= sizeof(block) ? remaining : sizeof(block);
        RwUInt32 got = RwStreamRead(stream, block, bytes);
        if (got != bytes)
            return NULL;
        remaining -= got;
        for (i = 0; i < bytes; ++i)
            out[i] = block[i];
        out += bytes;
    }
    return dest;
}

/* Narrow each little-endian 16-bit character to its low byte. */
static inline RwChar *readUnicodeString(RwChar *dest, RwStream *stream, RwUInt32 length)
{
    RwUInt16 block[STRING_BLOCK];
    RwChar *out;
    RwBool allocated = FALSE;
    RwUInt32 remaining = length;
    if (!dest) {
        dest = GLOBALS->memoryFuncs.rwmalloc(length);
        if (!dest) {
            CORE_ERROR((E_RW_NOMEM, length));
            return NULL;
        }
        allocated = TRUE;
    }
    out = dest;
    while (remaining) {
        RwUInt32 i;
        RwUInt32 bytes = remaining <= sizeof(block) ? remaining : sizeof(block);
        RwUInt32 got = RwStreamRead(stream, block, bytes);
        if (got != bytes) {
            if (allocated)
                GLOBALS->memoryFuncs.rwfree(dest);
            return NULL;
        }
        remaining -= got;
        {
            RwUInt32 characters = got / sizeof(RwUInt16);
            for (i = 0; i < characters; ++i)
                out[i] = (RwChar)block[i];
            out += characters;
        }
    }
    return dest;
}

/* Find and read the next byte or wide string chunk. */
RwChar *rwStringStreamFindAndRead(RwChar *dest, RwStream *stream)
{
    RwUInt32 type, length, version;
    while (rwStreamReadChunkHeader(stream, &type, &length, &version)) {
        RwBool supported = SUPPORTED_VERSION(version);
        RwBool warn = !babintexIssuedVersionWarning && version < RW_VERSION;
        if (!supported) {
            CORE_ERROR((E_RW_BADVERSION));
            return NULL;
        }
        if (warn)
            babintexIssuedVersionWarning |= warn;
        if (type == rwID_STRING)
            return readString(dest, stream, length);
        if (type == rwID_UNICODESTRING)
            return readUnicodeString(dest, stream, length);
        if (!RwStreamSkip(stream, length))
            return NULL;
    }
    return NULL;
}

/* Include a terminator and round the string payload to a word boundary. */
static inline RwUInt32 stringSize(const RwChar *string)
{
    if (!string)
        string = nullString;
    return (GLOBALS->stringFuncs.vecStrlen(string) + 4) & ~3U;
}

/* Write a string chunk, substituting the empty string for a null pointer. */
static inline const RwChar *writeString(const RwChar *string, RwStream *stream)
{
    RwUInt32 size;
    if (!string)
        string = nullString;
    size = stringSize(string);
    if (!WRITE_HEADER(stream, rwID_STRING, size))
        return NULL;
    if (!RwStreamWrite(stream, string, size))
        return NULL;
    return string;
}

/* Sum the packed texture settings, both names and plugin data. */
static inline RwUInt32 textureSize(const RwTexture *texture)
{
    RwUInt32 size = HEADER_SIZE + sizeof(RwInt32);
    size += HEADER_SIZE + stringSize(texture->name);
    size += HEADER_SIZE + stringSize(texture->mask);
    size += HEADER_SIZE + rwPluginRegistryGetSize(&textureTKList, texture);
    return size;
}

/* Serialize a texture reference, including its sampling settings and names. */
const RwTexture *RwTextureStreamWrite(const RwTexture *texture, RwStream *stream)
{
    RwInt32 settings;
    RwInt32 flags, filtering, u, v;
    if (!WRITE_HEADER(stream, rwID_TEXTURE, textureSize(texture)))
        return NULL;
    if (!WRITE_HEADER(stream, rwID_STRUCT, sizeof(settings)))
        return NULL;
    filtering = texture->filtering;
    u = texture->addressingU;
    v = texture->addressingV;
    flags = rwNATEXTURESTREAMFLAG;
    if (texture->raster && !(texture->raster->cFormat & (rwRASTERFORMATAUTOMIPMAP >> 8)))
        flags = rwTEXTURESTREAMFLAGSUSERMIPMAPS;
    settings = (filtering & FILTER_MASK) |
               ((u & ADDRESS_U_MASK) << ADDRESS_SHIFT) |
               ((v & ADDRESS_V_MASK) << ADDRESS_SHIFT) |
               (flags << FLAGS_SHIFT);
    RwMemLittleEndian32(&settings, sizeof(settings));
    if (!RwStreamWrite(stream, &settings, sizeof(settings)))
        return NULL;
    if (!writeString(texture->name, stream))
        return NULL;
    if (!writeString(texture->mask, stream))
        return NULL;
    if (!rwPluginRegistryWriteDataChunks(&textureTKList, stream, texture))
        return NULL;
    return texture;
}

/* Load a texture by name with temporary mipmap settings from its header. */
RwTexture *RwTextureStreamRead(RwStream *stream)
{
    RwUInt32 length, version;
    RwInt32 settings;
    if (!RwStreamFindChunk(stream, rwID_STRUCT, &length, &version))
        return NULL;
    if (SUPPORTED_VERSION(version)) {
        RwChar name[TEXTURE_NAME_BUFFER], mask[TEXTURE_NAME_BUFFER];
        RwTexture *texture;
        RwTextureFilterMode filter;
        RwTextureAddressMode u, v;
        RwInt32 flags;
        RwBool mipmap, automatic;
        settings = 0;
        if (RwStreamRead(stream, &settings, length) != length)
            return NULL;
        RwMemNative32(&settings, sizeof(settings));
        filter = settings & FILTER_MASK;
        u = (settings >> ADDRESS_SHIFT) & ADDRESS_U_MASK;
        v = (settings >> ADDRESS_SHIFT) & ADDRESS_V_MASK;
        flags = settings >> FLAGS_SHIFT;
        if (!v)
            v = u;
        mipmap = RwTextureGetMipmapping();
        automatic = RwTextureGetAutoMipmapping();
        if (filter >= rwFILTERMIPNEAREST && filter <= rwFILTERLINEARMIPLINEAR) {
            RwTextureSetMipmapping(TRUE);
            if (flags & rwTEXTURESTREAMFLAGSUSERMIPMAPS)
                RwTextureSetAutoMipmapping(FALSE);
            else
                RwTextureSetAutoMipmapping(TRUE);
        } else {
            RwTextureSetMipmapping(FALSE);
            RwTextureSetAutoMipmapping(FALSE);
        }
        if (!rwStringStreamFindAndRead(name, stream)) {
            RwTextureSetMipmapping(mipmap);
            RwTextureSetAutoMipmapping(automatic);
            return NULL;
        }
        if (!rwStringStreamFindAndRead(mask, stream)) {
            RwTextureSetMipmapping(mipmap);
            RwTextureSetAutoMipmapping(automatic);
            return NULL;
        }
        texture = RwTextureRead(name, mask);
        if (!texture) {
            rwPluginRegistrySkipDataChunks(&textureTKList, stream);
            RwTextureSetMipmapping(mipmap);
            RwTextureSetAutoMipmapping(automatic);
            return NULL;
        }
        if (texture->refCount == 1) {
            RwTextureSetFilterMode(texture, filter);
            RwTextureSetAddressingU(texture, u);
            RwTextureSetAddressingV(texture, v);
        }
        RwTextureSetMipmapping(mipmap);
        RwTextureSetAutoMipmapping(automatic);
        if (!rwPluginRegistryReadDataChunks(&textureTKList, stream, texture))
            return NULL;
        return texture;
    }
    CORE_ERROR((E_RW_BADVERSION));
    return NULL;
}

/* Accumulate the size of all platform-specific textures in the dictionary. */
static inline RwUInt32 dictionarySize(const RwTexDictionary *dict)
{
    TextureSize total;
    total.size = HEADER_SIZE + sizeof(RwInt32);
    total.success = TRUE;
    RwTexDictionaryForAllTextures(dict, addNativeTextureSize, &total);
    if (!total.success)
        return 0;
    total.size += HEADER_SIZE + rwPluginRegistryGetSize(&texDictTKList, dict);
    return total.size;
}

/* Write the native texture count, contents and dictionary extensions. */
const RwTexDictionary *RwTexDictionaryStreamWrite(const RwTexDictionary *dict, RwStream *stream)
{
    TextureWriter writer;
    RwUInt32 size = dictionarySize(dict);
    RwInt32 count;
    if (!size)
        return NULL;
    if (!WRITE_HEADER(stream, rwID_TEXDICTIONARY, size))
        return NULL;
    if (!WRITE_HEADER(stream, rwID_STRUCT, sizeof(count)))
        return NULL;
    count = 0;
    RwTexDictionaryForAllTextures(dict, countTexturesInDictionary, &count);
    RwMemLittleEndian32(&count, sizeof(count));
    if (!RwStreamWrite(stream, &count, sizeof(count)))
        return NULL;
    writer.stream = stream;
    writer.success = TRUE;
    RwTexDictionaryForAllTextures(dict, writeNativeTexture, &writer);
    if (!rwPluginRegistryWriteDataChunks(&texDictTKList, stream, dict))
        writer.success = FALSE;
    return writer.success ? dict : NULL;
}

/* Dispose of the textures already loaded into an incomplete dictionary. */
static inline void discardDictionary(RwTexDictionary *dict)
{
    RwTexDictionaryForAllTextures(dict, destroyTexture, NULL);
    RwTexDictionaryDestroy(dict);
}

/* Read a dictionary of device-native textures and their plugin chunks. */
RwTexDictionary *RwTexDictionaryStreamRead(RwStream *stream)
{
    RwUInt32 length, version;
    RwInt32 count;
    RwTexture *texture;
    if (!RwStreamFindChunk(stream, rwID_STRUCT, &length, &version))
        return NULL;
    if (SUPPORTED_VERSION(version)) {
        RwTexDictionary *dict;
        count = 0;
        if (RwStreamRead(stream, &count, length) != length)
            return NULL;
        RwMemNative32(&count, sizeof(count));
        dict = RwTexDictionaryCreate();
        if (!dict)
            return NULL;
        while (count--) {
            if (!RwStreamFindChunk(stream, rwID_TEXTURENATIVE, &length, &version)) {
                discardDictionary(dict);
                return NULL;
            }
            if (!SUPPORTED_VERSION(version)) {
                discardDictionary(dict);
                CORE_ERROR((E_RW_BADVERSION));
                return NULL;
            }
            if (!GLOBALS->stdFunc[STD_NATIVE_TEXTURE_READ](stream, &texture, length)) {
                discardDictionary(dict);
                return NULL;
            }
            if (!texture) {
                discardDictionary(dict);
                return NULL;
            }
            if (!rwPluginRegistryReadDataChunks(&textureTKList, stream, texture)) {
                discardDictionary(dict);
                return NULL;
            }
            RwTexDictionaryAddTexture(dict, texture);
        }
        if (!rwPluginRegistryReadDataChunks(&texDictTKList, stream, dict)) {
            discardDictionary(dict);
            return NULL;
        }
        return dict;
    }
    CORE_ERROR((E_RW_BADVERSION));
    return NULL;
}

/* Release a dynamically allocated string. */
RwBool rwStringDestroy(RwChar *string)
{
    GLOBALS->memoryFuncs.rwfree(string);
    return TRUE;
}

/* Return the padded size of a serialized string. */
RwUInt32 rwStringStreamGetSize(const RwChar *string)
{
    return stringSize(string);
}

/* Write a complete string chunk. */
const RwChar *rwStringStreamWrite(const RwChar *string, RwStream *stream)
{
    RwUInt32 size;
    if (!string)
        string = nullString;
    size = stringSize(string);
    if (!WRITE_HEADER(stream, rwID_STRING, size))
        return NULL;
    if (!RwStreamWrite(stream, string, size))
        return NULL;
    return string;
}

/* Register the stream callbacks for a Texture plugin. */
RwInt32 RwTextureRegisterPluginStream(RwUInt32 id, RwPluginDataChunkReadCallBack read,
                                    RwPluginDataChunkWriteCallBack write,
                                    RwPluginDataChunkGetSizeCallBack size)
{
    return rwPluginRegistryAddPluginStream(&textureTKList, id, read, write, size);
}

/* Set the callback that runs even when the plugin has no chunk. */
RwInt32 RwTextureSetStreamAlwaysCallBack(RwUInt32 id, RwPluginDataChunkAlwaysCallBack callback)
{
    return rwPluginRegistryAddPluginStreamAlwaysCB(&textureTKList, id, callback);
}

/* Return the texture reference payload size. */
RwUInt32 RwTextureStreamGetSize(const RwTexture *texture)
{
    return textureSize(texture);
}

/* Decode the filter and address fields and skip any extra structure data. */
RwTextureChunkInfo *RwTextureChunkInfoRead(RwStream *stream, RwTextureChunkInfo *info, RwInt32 *bytesRead)
{
    RwUInt32 length;
    if (RwStreamFindChunk(stream, rwID_STRUCT, &length, NULL)) {
        RwInt32 settings[sizeof(RwTextureChunkInfo) / sizeof(RwInt32)];
        RwUInt32 size = sizeof(settings);
        memset(settings, 0, size);
        if (RwStreamRead(stream, settings, size) != size)
            return NULL;
        *bytesRead = length + HEADER_SIZE;
        RwStreamSkip(stream, length - size);
        RwMemNative32(settings, sizeof(RwInt32));
        info->filtering = settings[0] & FILTER_MASK;
        info->addressing = (settings[0] >> ADDRESS_SHIFT) & (ADDRESS_U_MASK | ADDRESS_V_MASK);
        return info;
    }
    return NULL;
}

/* Register the stream callbacks for a TexDictionary plugin. */
RwInt32 RwTexDictionaryRegisterPluginStream(RwUInt32 id, RwPluginDataChunkReadCallBack read,
                                    RwPluginDataChunkWriteCallBack write,
                                    RwPluginDataChunkGetSizeCallBack size)
{
    return rwPluginRegistryAddPluginStream(&texDictTKList, id, read, write, size);
}

/* Set the callback that runs even when the plugin has no chunk. */
RwInt32 RwTexDictionarySetStreamAlwaysCallBack(RwUInt32 id, RwPluginDataChunkAlwaysCallBack callback)
{
    return rwPluginRegistryAddPluginStreamAlwaysCB(&texDictTKList, id, callback);
}

/* Return the dictionary payload size or zero on device failure. */
RwUInt32 RwTexDictionaryStreamGetSize(const RwTexDictionary *dict)
{
    TextureSize total;
    total.size = HEADER_SIZE + sizeof(RwInt32);
    total.success = TRUE;
    RwTexDictionaryForAllTextures(dict, addNativeTextureSize, &total);
    if (!total.success)
        return 0;
    total.size += HEADER_SIZE + rwPluginRegistryGetSize(&texDictTKList, dict);
    return total.size;
}

/* Add the device data and extension sizes for one texture. */
static RwTexture *addNativeTextureSize(RwTexture *texture, void *data)
{
    TextureSize *total = data;
    RwUInt32 size;
    if (!GLOBALS->stdFunc[STD_NATIVE_TEXTURE_SIZE](&size, texture, 0)) {
        total->success = FALSE;
        return NULL;
    }
    total->size += HEADER_SIZE + size;
    total->size += HEADER_SIZE + rwPluginRegistryGetSize(&textureTKList, texture);
    return texture;
}

/* Count one dictionary entry. */
static RwTexture *countTexturesInDictionary(RwTexture *texture, void *data)
{
    RwInt32 *count = data;
    ++*count;
    return texture;
}

/* Write one native texture and stop iteration on failure. */
static RwTexture *writeNativeTexture(RwTexture *texture, void *data)
{
    RwUInt32 size;
    TextureWriter *writer = data;
    if (!GLOBALS->stdFunc[STD_NATIVE_TEXTURE_SIZE](&size, texture, 0)) {
        writer->success = FALSE;
        return NULL;
    }
    size += HEADER_SIZE + rwPluginRegistryGetSize(&textureTKList, texture);
    if (!WRITE_HEADER(writer->stream, rwID_TEXTURENATIVE, size) ||
        !GLOBALS->stdFunc[STD_NATIVE_TEXTURE_WRITE](writer->stream, texture, size) ||
        !rwPluginRegistryWriteDataChunks(&textureTKList, writer->stream, texture)) {
        writer->success = FALSE;
        return NULL;
    }
    return texture;
}

/* Release the current entry and continue traversing the dictionary. */
static RwTexture *destroyTexture(RwTexture *texture, void *data)
{
    RwTextureDestroy(texture);
    return texture;
}
