#include "rwprivate.h"

enum { NATIVE_VERSION = 0x304, NATIVE_MIN_VERSION = 0x301, CHUNK_HEADER_SIZE = 12,
       WORDS_PER_QWORD = sizeof(RwUInt128) / sizeof(RwUInt32) };

/* Convert DMA reference addresses to quadword offsets for streaming. */
static RwBool makeRelative(rxResourceData *res)
{
    RwUInt32 *tag = (RwUInt32 *)res->data;
    RwBool done = FALSE, aligned = TRUE;
    do {
        RwUInt32 count = *tag & DMA_MAX_COUNT;
        switch ((*tag >> DMA_ID_SHIFT) & DMA_ID_MASK) {
        case DMA_CNT:
            tag += (count + 1) * WORDS_PER_QWORD;
            break;
        case DMA_REF:
            ++tag;
            *tag = (RwUInt128 *)*tag - res->data;
            aligned = FALSE;
            tag += WORDS_PER_QWORD - 1;
            break;
        case DMA_REFE:
        case DMA_RET:
        case DMA_END:
            done = TRUE;
            break;
        }
    } while (!done);
    return aligned;
}

/* Restore the local addresses in a mesh's DMA chain. */
static void makeAbsolute(rxResourceData *res)
{
    RwUInt32 *tag = (RwUInt32 *)res->data;
    RwBool done = FALSE;
    do {
        RwUInt32 count = *tag & DMA_MAX_COUNT;
        switch ((*tag >> DMA_ID_SHIFT) & DMA_ID_MASK) {
        case DMA_CNT:
            tag += (count + 1) * WORDS_PER_QWORD;
            break;
        case DMA_REF:
            ++tag;
            *tag = (RwUInt32)(res->data + *tag);
            tag += WORDS_PER_QWORD - 1;
            break;
        case DMA_REFE:
        case DMA_RET:
        case DMA_END:
            done = TRUE;
            break;
        }
    } while (!done);
}

/* Return the number of payload bytes following the aligned resource header. */
static RwInt32 payloadSize(RwResEntry *entry)
{
    return entry->size - ((RwUInt8 *)RESDATA(entry)->data - (RwUInt8 *)entry);
}

/* Serialize persistent meshes and their material references in PS2 format. */
RwStream *_rpGeometryNativeWrite(RwStream *stream, const RpGeometry *geometry)
{
    static RwUInt32 id = rwID_PS2;
    if (geometry->instanceFlags & rpGEOMETRYPERSISTENT) {
        rxMeshCache *cache = *MESHCACHE(geometry, rwPip2GeometryOffset);
        RwUInt32 i, size = sizeof(id);
        for (i = 0; i < cache->count; i++) {
            RwResEntry *entry = cache->entries[i];
            reDestroyCallback(entry);
            size += sizeof(rxResourceData) + 3 * sizeof(RwUInt32) + payloadSize(entry);
        }
        if (!rwStreamWriteVersionedChunkHeader(stream, rwID_STRUCT, size, NATIVE_VERSION))
            return NULL;
        if (!RwStreamWrite(stream, &id, sizeof(id)))
            return NULL;
        for (i = 0; i < cache->count; i++) {
            RwResEntry **slot = &cache->entries[i];
            RwResEntry *entry = *slot;
            rxResourceData *res = RESDATA(entry);
            RwInt32 bytes = entry->size - ((RwUInt8 *)res->data - (RwUInt8 *)entry);
            RwBool aligned;
            RwInt32 material;
            if (!RwStreamWrite(stream, &bytes, sizeof(bytes)))
                return NULL;
            aligned = makeRelative(res);
            if (!RwStreamWrite(stream, &aligned, sizeof(aligned)))
                return NULL;
            if (!RwStreamWrite(stream, res, sizeof(*res)))
                return NULL;
            if (!RwStreamWrite(stream, res->data, bytes))
                return NULL;
            makeAbsolute(res);
            material = _rpMaterialListFindMaterialIndex(&geometry->matList, res->material);
            if (!RwStreamWrite(stream, &material, sizeof(material)))
                return NULL;
            SyncDCache(entry, (RwUInt8 *)entry + entry->size + sizeof(RwResEntry));
        }
    }
    return stream;
}

/* Load PS2 meshes, relocating DMA references and resolving materials. */
RpGeometry *_rpGeometryNativeRead(RwStream *stream, RpGeometry *geometry)
{
    RwUInt32 version, id, i;
    rxMeshCache *cache;
    if (!RwStreamFindChunk(stream, rwID_STRUCT, NULL, &version))
        return NULL;
    if (version < NATIVE_MIN_VERSION || version > NATIVE_VERSION) {
        WORLDERROR((E_RW_BADVERSION));
        return NULL;
    }
    if (RwStreamRead(stream, &id, sizeof(id)) != sizeof(id))
        return NULL;
    if (id != rwID_PS2)
        return NULL;
    cache = *rpObjectGetMeshCache(MESHCACHE(geometry, rwPip2GeometryOffset),
                                   geometry->matList.numMaterials);
    for (i = 0; i < cache->count; i++) {
        RwUInt32 bytes;
        RwBool aligned;
        RwInt32 material;
        rxResourceData *res;
        RwResEntry **slot;
        if (RwStreamRead(stream, &bytes, sizeof(bytes)) != sizeof(bytes))
            return NULL;
        slot = &cache->entries[i];
        if (!_rwResourcesAllocateResEntry(geometry, slot, bytes + sizeof(*res) + DMA_ALIGN - 1,
                                          FALSE, reDestroyCallback))
            return NULL;
        res = RESDATA(*slot);
        if (RwStreamRead(stream, &aligned, sizeof(aligned)) != sizeof(aligned))
            return NULL;
        if (RwStreamRead(stream, res, sizeof(*res)) != sizeof(*res))
            return NULL;
        res->inUse = 0;
        res->queuedRefs = 0;
        res->relocated = TRUE;
        if (aligned)
            res->data = ALIGN_PTR(res + 1, DMA_ALIGN);
        else
            res->data = ALIGN_PTR(res + 1, QWORD_BYTES);
        if (RwStreamRead(stream, res->data, bytes) != bytes)
            return NULL;
        makeAbsolute(res);
        if (RwStreamRead(stream, &material, sizeof(material)) != sizeof(material))
            return NULL;
        res->material = _rpMaterialListGetMaterial(&geometry->matList, material);
        SyncDCache(*slot, (RwUInt8 *)*slot + (*slot)->size + sizeof(RwResEntry));
    }
    geometry->instanceFlags = rpGEOMETRYPERSISTENT;
    return geometry;
}

/* Measure the native chunk, including the chunk header and device ID. */
RwInt32 _rpGeometryNativeSize(const RpGeometry *geometry)
{
    RwInt32 size = 0;
    if (geometry->instanceFlags & rpGEOMETRYPERSISTENT) {
        rxMeshCache *cache = *MESHCACHE(geometry, rwPip2GeometryOffset);
        RwUInt32 i;
        size = CHUNK_HEADER_SIZE + sizeof(RwUInt32);
        for (i = 0; i < cache->count; i++)
            size += sizeof(rxResourceData) + 3 * sizeof(RwUInt32) + payloadSize(cache->entries[i]);
    }
    return size;
}
