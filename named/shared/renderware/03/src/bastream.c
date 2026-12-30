#include "rwprivate.h"

static RwModuleInfo streamModule;
#define STREAM MODULE(StreamGlobals, streamModule)
#define STREAM_BLOCK 512
#define STREAMS_PER_BLOCK 10
#define SEEK_CUR 1

/* Open a file in binary mode using the engine's file interface. */
static inline RwStream *openFilename(RwStream *stream, RwStreamAccessType access,
                                      const RwChar *data)
{
    RwStream *result = NULL;
    void *file = NULL;
    switch (access) {
    case rwSTREAMREAD:
        file = FILES.rwfopen(data, "rb");
        break;
    case rwSTREAMWRITE:
        file = FILES.rwfopen(data, "wb");
        break;
    case rwSTREAMAPPEND:
        file = FILES.rwfopen(data, "ab");
        break;
    default:
        CORE_ERROR((E_RW_INVSTREAMACCESSTYPE));
        break;
    }
    if (file) {
        stream->Type.file.fpFile = file;
        result = stream;
    } else {
        CORE_ERROR((E_RW_BADOPEN, data));
    }
    return result;
}

/* Select the start of a memory block or the end for appending. */
static inline RwStream *openMemory(RwStream *stream, RwStreamAccessType access,
                                    const void *data)
{
    RwStream *result = NULL;
    const RwMemory *block = data;
    switch (access) {
    case rwSTREAMREAD:
        stream->Type.memory.position = 0;
        stream->Type.memory.nSize = block->length;
        stream->Type.memory.memBlock = block->start;
        result = stream;
        break;
    case rwSTREAMWRITE:
        stream->Type.memory.position = 0;
        stream->Type.memory.nSize = 0;
        stream->Type.memory.memBlock = NULL;
        result = stream;
        break;
    case rwSTREAMAPPEND:
        stream->Type.memory.position = block->length;
        stream->Type.memory.nSize = block->length;
        stream->Type.memory.memBlock = block->start;
        result = stream;
        break;
    default:
        CORE_ERROR((E_RW_INVSTREAMACCESSTYPE));
        break;
    }
    return result;
}

/* Set up borrowed files, named files, memory blocks or custom handlers. */
RwStream *rwStreamInitialize(RwStream *stream, RwBool owned, RwStreamType type,
                             RwStreamAccessType access, const void *data)
{
    RwStream *result = NULL;
    if (!stream)
        return NULL;
    stream->rwOwned = owned;
    stream->type = type;
    stream->accessType = access;
    switch (type) {
    case rwSTREAMFILE:
        stream->Type.file.fpFile = (void *)data;
        result = stream;
        break;
    case rwSTREAMFILENAME:
        result = openFilename(stream, access, data);
        break;
    case rwSTREAMMEMORY:
        result = openMemory(stream, access, data);
        break;
    case rwSTREAMCUSTOM:
        memcpy(&stream->Type.custom, data, sizeof(RwStreamCustom));
        result = stream;
        break;
    default:
        CORE_ERROR((E_RW_INVSTREAMTYPE));
        break;
    }
    return result;
}

/* Read up to length bytes and distinguish short reads from file errors. */
RwUInt32 RwStreamRead(RwStream *stream, void *buffer, RwUInt32 length)
{
    switch (stream->type) {
    case rwSTREAMFILE:
    case rwSTREAMFILENAME:
    {
        void *file = stream->Type.file.fpFile;
        RwUInt32 count = FILES.rwfread(buffer, 1, length, file);
        if (count != length) {
            if (FILES.rwfeof(file))
                CORE_ERROR((E_RW_ENDOFSTREAM));
            else
                CORE_ERROR((E_RW_READ));
        }
        return count;
    }
    case rwSTREAMMEMORY:
    {
        RwStreamMemory *mem = &stream->Type.memory;
        RwUInt32 left = mem->nSize - mem->position;
        if (length > left) {
            length = left;
            CORE_ERROR((E_RW_ENDOFSTREAM));
        }
        memcpy(buffer, mem->memBlock + mem->position, length);
        mem->position += length;
        return length;
    }
    case rwSTREAMCUSTOM:
        return stream->Type.custom.sfnread(stream->Type.custom.data, buffer, length);
    default:
        CORE_ERROR((E_RW_INVSTREAMTYPE));
        return 0;
    }
}

/* Write a complete block, growing memory streams in at least 512-byte steps. */
RwStream *RwStreamWrite(RwStream *stream, const void *buffer, RwUInt32 length)
{
    switch (stream->type) {
    case rwSTREAMFILE:
    case rwSTREAMFILENAME:
        if (FILES.rwfwrite(buffer, 1, length, stream->Type.file.fpFile) != length) {
            CORE_ERROR((E_RW_WRITE));
            return NULL;
        }
        return stream;
    case rwSTREAMMEMORY:
    {
        RwStreamMemory *mem = &stream->Type.memory;
        if (!mem->memBlock) {
            mem->memBlock = MEM.rwmalloc(STREAM_BLOCK);
            if (!mem->memBlock) {
                CORE_ERROR((E_RW_NOMEM, STREAM_BLOCK));
                return NULL;
            }
            mem->nSize = STREAM_BLOCK;
        }
        if (length > mem->nSize - mem->position) {
            RwUInt32 size = length < STREAM_BLOCK ? mem->nSize + STREAM_BLOCK : length + mem->nSize;
            RwUInt8 *block = MEM.rwrealloc(mem->memBlock, size);
            if (!block) {
                CORE_ERROR((E_RW_NOMEM, size - mem->nSize));
                return NULL;
            }
            mem->memBlock = block;
            mem->nSize = size;
        }
        memcpy(mem->memBlock + mem->position, buffer, length);
        mem->position += length;
        return stream;
    }
    case rwSTREAMCUSTOM:
        return stream->Type.custom.sfnwrite(stream->Type.custom.data, buffer, length) ? stream : NULL;
    default:
        CORE_ERROR((E_RW_INVSTREAMTYPE));
        return NULL;
    }
}

/* Seek a file forward, reporting attempts to move beyond its end. */
static inline RwStream *skipFile(RwStream *stream, RwUInt32 offset)
{
    void *file = stream->Type.file.fpFile;
    if (FILES.rwfseek(file, (RwInt64)offset, SEEK_CUR)) {
        if (FILES.rwfeof(file))
            CORE_ERROR((E_RW_ENDOFSTREAM));
        return NULL;
    }
    return stream;
}

/* Advance relative to the current position, stopping at the memory limit. */
RwStream *RwStreamSkip(RwStream *stream, RwUInt32 offset)
{
    if (!offset)
        return stream;
    switch (stream->type) {
    case rwSTREAMFILE:
    case rwSTREAMFILENAME:
        return skipFile(stream, offset);
    case rwSTREAMMEMORY:
    {
        RwStreamMemory *mem = &stream->Type.memory;
        RwUInt32 position = mem->position + offset;
        if (position > mem->nSize) {
            mem->position = mem->nSize;
            CORE_ERROR((E_RW_ENDOFSTREAM));
            return NULL;
        }
        mem->position = position;
        return stream;
    }
    case rwSTREAMCUSTOM:
        return stream->Type.custom.sfnskip(stream->Type.custom.data, offset) ? stream : NULL;
    default:
        CORE_ERROR((E_RW_INVSTREAMTYPE));
        return NULL;
    }
}

/* Allocate an owned stream and roll back on initialization failure. */
RwStream *RwStreamOpen(RwStreamType type, RwStreamAccessType accessType, const void *pData)
{
    RwStream *stream = ALLOC(STREAM->freeList);
    if (!rwStreamInitialize(stream, TRUE, type, accessType, pData)) {
        FREE(STREAM->freeList, stream);
        stream = NULL;
    }
    return stream;
}

/* Close the backend and hand a written memory buffer back to the caller. */
RwBool RwStreamClose(RwStream *stream, void *pData)
{
    RwBool success;
    switch (stream->type) {
    case rwSTREAMFILE:
        success = TRUE;
        break;
    case rwSTREAMFILENAME:
        success = FILES.rwfclose(stream->Type.file.fpFile) == 0;
        break;
    case rwSTREAMMEMORY:
        if (stream->accessType != rwSTREAMREAD && pData) {
            RwMemory *block = pData;
            block->start = stream->Type.memory.memBlock;
            block->length = stream->Type.memory.position;
        }
        success = TRUE;
        break;
    case rwSTREAMCUSTOM:
        if (stream->Type.custom.sfnclose)
            stream->Type.custom.sfnclose(stream->Type.custom.data);
        success = TRUE;
        break;
    default:
        CORE_ERROR((E_RW_INVSTREAMTYPE));
        return FALSE;
    }
    if (stream->rwOwned)
        FREE(STREAM->freeList, stream);
    return success;
}

/* Create the stream pool. */
void *_rwStreamModuleOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    streamModule.globalsOffset = offset;
    STREAM->freeList = RwFreeListCreate(sizeof(RwStream), STREAMS_PER_BLOCK, 0);
    if (!STREAM->freeList)
        return NULL;
    streamModule.numInstances++;
    return instance;
}

/* Release the stream pool. */
void *_rwStreamModuleClose(void *instance, RwInt32 offset, RwInt32 size)
{
    if (STREAM->freeList)
        RwFreeListDestroy(STREAM->freeList);
    streamModule.numInstances--;
    return instance;
}
