#include "rwprivate.h"

/* Sum stream sizes for the header and the public size query. */
static inline RwInt32 extensionSize(const RwPluginRegistry *reg, const void *object)
{
    RwPluginRegEntry *entry;
    RwInt32 total = 0;
    for (entry = reg->firstRegEntry; entry; entry = entry->nextRegEntry) {
        if (entry->getSizeCB) {
            RwInt32 length = entry->getSizeCB(object, entry->offset, entry->size);
            if (length > 0)
                total += length + CHUNK_HEADER_SIZE;
        }
    }
    return total;
}

/* Read supported extension chunks, skip unknown ones and run final callbacks. */
const RwPluginRegistry *rwPluginRegistryReadDataChunks(const RwPluginRegistry *reg,
                                                       RwStream *stream, void *object)
{
    RwUInt32 remaining, version;
    RwPluginRegEntry *entry;
    if (RwStreamFindChunk(stream, rwID_EXTENSION, &remaining, &version)) {
        if (version >= VERSION_MIN && version <= VERSION_CURRENT) {
            while (remaining) {
                RwUInt32 id, length;
                if (!rwStreamReadChunkHeader(stream, &id, &length, NULL))
                    return NULL;
                entry = reg->firstRegEntry;
                while (entry && entry->pluginID != id)
                    entry = entry->nextRegEntry;
                if (entry && entry->readCB) {
                    if (!entry->readCB(stream, length, object, entry->offset, entry->size))
                        return NULL;
                } else if (!RwStreamSkip(stream, length))
                    return NULL;
                remaining -= length + CHUNK_HEADER_SIZE;
            }
            for (entry = reg->firstRegEntry; entry; entry = entry->nextRegEntry)
                if (entry->alwaysCB && !entry->alwaysCB(object, entry->offset, entry->size))
                    return NULL;
            return reg;
        } else {
            CORE_ERROR((E_RW_BADVERSION));
            return NULL;
        }
    }
    return NULL;
}

/* Set a registered plugin's stream handlers. */
RwInt32 rwPluginRegistryAddPluginStream(RwPluginRegistry *reg, RwUInt32 id,
    RwPluginDataChunkReadCallBack read, RwPluginDataChunkWriteCallBack write,
    RwPluginDataChunkGetSizeCallBack getSize)
{
    RwPluginRegEntry *entry = reg->firstRegEntry;
    while (entry && entry->pluginID != id)
        entry = entry->nextRegEntry;
    if (entry) {
        entry->readCB = read;
        entry->writeCB = write;
        entry->getSizeCB = getSize;
        return entry->offset;
    }
    return -1;
}

/* Install a callback that runs even when the plugin has no stream data. */
RwInt32 rwPluginRegistryAddPluginStreamAlwaysCB(RwPluginRegistry *reg, RwUInt32 id,
                                                 RwPluginDataChunkAlwaysCallBack always)
{
    RwPluginRegEntry *entry = reg->firstRegEntry;
    while (entry && entry->pluginID != id)
        entry = entry->nextRegEntry;
    if (entry) {
        entry->alwaysCB = always;
        return entry->offset;
    }
    return -1;
}

/* Write the extension header and each nonempty plugin chunk. */
const RwPluginRegistry *rwPluginRegistryWriteDataChunks(const RwPluginRegistry *reg,
                                                        RwStream *stream, const void *object)
{
    RwPluginRegEntry *entry;
    RwInt32 length = extensionSize(reg, object);
    if (!rwStreamWriteVersionedChunkHeader(stream, rwID_EXTENSION, length, VERSION_CURRENT))
        return NULL;
    for (entry = reg->firstRegEntry; entry; entry = entry->nextRegEntry) {
        if (entry->getSizeCB && entry->writeCB) {
            length = entry->getSizeCB(object, entry->offset, entry->size);
            if (length > 0) {
                if (!rwStreamWriteVersionedChunkHeader(stream, entry->pluginID, length, VERSION_CURRENT))
                    return NULL;
                if (!entry->writeCB(stream, length, object, entry->offset, entry->size))
                    return NULL;
            }
        }
    }
    return reg;
}

/* Walk past all subchunks in the extension. */
const RwPluginRegistry *rwPluginRegistrySkipDataChunks(const RwPluginRegistry *reg,
                                                       RwStream *stream)
{
    RwUInt32 remaining, length;
    if (!RwStreamFindChunk(stream, rwID_EXTENSION, &remaining, NULL))
        return NULL;
    while (remaining) {
        if (!rwStreamReadChunkHeader(stream, NULL, &length, NULL))
            return NULL;
        if (!RwStreamSkip(stream, length))
            return NULL;
        remaining -= length + CHUNK_HEADER_SIZE;
    }
    return reg;
}

/* Sum the payload and header sizes for plugins that write data. */
RwInt32 rwPluginRegistryGetSize(const RwPluginRegistry *reg, const void *object)
{
    return extensionSize(reg, object);
}
