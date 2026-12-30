#include "rwprivate.h"

/* RwReal and the serialized float have the same representation here. */
#define CONVERT_REALS(data, bytes, from, to) do { \
    RwUInt32 remaining = (bytes) / sizeof(from); \
    from *value = (from *)(data); \
    while (remaining) { \
        *(to *)value = (to)*value; \
        ++value; \
        --remaining; \
    } \
} while (0)
#define REAL_TO_FLOAT(data, bytes) CONVERT_REALS(data, bytes, RwReal, float)
#define FLOAT_TO_REAL(data, bytes) CONVERT_REALS(data, bytes, float, RwReal)

static RwBool binaryIssuedVersionWarning = FALSE;

static RwBool ChunkIsComplex(const RwChunkHeaderInfo *info);

/* Fill the public chunk descriptor from the decoded words. */
static inline void describeChunk(RwChunkHeaderInfo *info, RwUInt32 type, RwUInt32 length, RwUInt32 version)
{
    info->type = type;
    info->length = length;
    info->version = version;
    info->isComplex = ChunkIsComplex(info);
}

/* Identify containers whose payload includes subchunks. */
static RwBool ChunkIsComplex(const RwChunkHeaderInfo *info)
{
    switch (info->type) {
    case rwID_STRUCT:
    case rwID_STRING:
    case rwID_EXTENSION:
    case rwID_MATRIX:
    case rwID_UNICODESTRING:
        return FALSE;
    case rwID_CAMERA:
    case rwID_TEXTURE:
    case rwID_MATERIAL:
    case rwID_MATLIST:
    case rwID_ATOMICSECT:
    case rwID_PLANESECT:
    case rwID_WORLD:
    case rwID_FRAMELIST:
    case rwID_GEOMETRY:
    case rwID_CLUMP:
    case rwID_LIGHT:
    case rwID_ATOMIC:
    case rwID_GEOMETRYLIST:
        return TRUE;
    default:
        return FALSE;
    }
}

/* Decode one header, returning only the fields the caller requested. */
static inline RwBool readHeader(RwStream *stream, RwUInt32 *type, RwUInt32 *length, RwUInt32 *version)
{
    ChunkHeader header;
    RwBool success = (RwStreamRead(stream, &header, sizeof(header)) == sizeof(header));
    if (!success) {
        CORE_ERROR((E_RW_READ));
        return FALSE;
    }
    RwMemNative32(&header, sizeof(header));
    if (type) *type = header.type;
    if (length) *length = header.length;
    if (version) *version = header.version;
    return TRUE;
}

/* Skip unrelated chunks and validate the version of the first matching one. */
RwBool RwStreamFindChunk(RwStream *stream, RwUInt32 type, RwUInt32 *lengthOut, RwUInt32 *versionOut)
{
    RwUInt32 id, length, version;
    do {
        if (!readHeader(stream, &id, &length, &version))
            return FALSE;
        if (id == type) {
            RwBool supported = version >= RW_MIN_VERSION && version <= RW_VERSION;
            RwBool warn = !binaryIssuedVersionWarning && version < RW_VERSION;
            if (!supported) {
                CORE_ERROR((E_RW_BADVERSION));
                return FALSE;
            }
            if (warn)
                binaryIssuedVersionWarning |= warn;
            if (lengthOut) *lengthOut = length;
            if (versionOut) *versionOut = version;
            return TRUE;
        }
    } while (RwStreamSkip(stream, length));
    return FALSE;
}

/* Write the three little-endian words of a chunk header. */
RwStream *rwStreamWriteVersionedChunkHeader(RwStream *stream, RwUInt32 type,
                                            RwUInt32 length, RwUInt32 version)
{
    ChunkHeader header;
    header.type = type;
    header.length = length;
    header.version = version;
    RwMemLittleEndian32(&header, sizeof(header));
    return RwStreamWrite(stream, &header, sizeof(header));
}

/* Convert and write real values in fixed-size blocks. */
RwStream *RwStreamWriteReal(RwStream *stream, const RwReal *values, RwUInt32 bytes)
{
    RwReal buffer[64];
    const RwUInt8 *src = (const RwUInt8 *)values;
    while (bytes) {
        RwUInt32 count = bytes <= sizeof(buffer) ? bytes : sizeof(buffer);
        memcpy(buffer, src, count);
        REAL_TO_FLOAT(buffer, count);
        if (!RwStreamWrite(stream, buffer, count))
            return NULL;
        bytes -= count;
        src += count;
    }
    return stream;
}

/* Write native 32-bit words directly on this little-endian target. */
RwStream *RwStreamWriteInt32(RwStream *stream, const RwInt32 *values, RwUInt32 bytes)
{
    RwStreamWrite(stream, values, bytes);
    return stream;
}

/* Write native 16-bit words directly on this little-endian target. */
RwStream *RwStreamWriteInt16(RwStream *stream, const RwInt16 *values, RwUInt32 bytes)
{
    RwStreamWrite(stream, values, bytes);
    return stream;
}

/* Read single-precision values and report an empty read. */
RwStream *RwStreamReadReal(RwStream *stream, RwReal *values, RwUInt32 bytes)
{
    if (!RwStreamRead(stream, values, bytes)) {
        CORE_ERROR((E_RW_READ));
        return NULL;
    }
    FLOAT_TO_REAL(values, bytes);
    return stream;
}

/* Read 32-bit words and report an empty read. */
RwStream *RwStreamReadInt32(RwStream *stream, RwInt32 *values, RwUInt32 bytes)
{
    if (!RwStreamRead(stream, values, bytes)) {
        CORE_ERROR((E_RW_READ));
        return NULL;
    }
    return stream;
}

/* Read 16-bit words and report an empty read. */
RwStream *RwStreamReadInt16(RwStream *stream, RwInt16 *values, RwUInt32 bytes)
{
    if (!RwStreamRead(stream, values, bytes)) {
        CORE_ERROR((E_RW_READ));
        return NULL;
    }
    return stream;
}

/* Native and little-endian 16-bit words coincide. */
void *RwMemLittleEndian16(void *data, RwUInt32 bytes)
{
    return data;
}

/* Native and little-endian 32-bit words coincide. */
void *RwMemLittleEndian32(void *data, RwUInt32 bytes)
{
    return data;
}

/* Native and little-endian 16-bit words coincide. */
void *RwMemNative16(void *data, RwUInt32 bytes)
{
    return data;
}

/* Native and little-endian 32-bit words coincide. */
void *RwMemNative32(void *data, RwUInt32 bytes)
{
    return data;
}

/* Convert a block of native real values to stream floats in place. */
void *RwMemRealToFloat32(void *data, RwUInt32 bytes)
{
    REAL_TO_FLOAT(data, bytes);
    return data;
}

/* Convert stream floats to the engine's real type in place. */
void *RwMemFloat32ToReal(void *data, RwUInt32 bytes)
{
    FLOAT_TO_REAL(data, bytes);
    return data;
}

/* Read and classify a chunk without consuming the payload. */
RwStream *RwStreamReadChunkHeaderInfo(RwStream *stream, RwChunkHeaderInfo *info)
{
    RwUInt32 type, length, version;
    if (!readHeader(stream, &type, &length, &version))
        return NULL;
    describeChunk(info, type, length, version);
    return stream;
}

/* Read the requested fields of the next chunk. */
RwBool rwStreamReadChunkHeader(RwStream *stream, RwUInt32 *type, RwUInt32 *length, RwUInt32 *version)
{
    return readHeader(stream, type, length, version);
}
