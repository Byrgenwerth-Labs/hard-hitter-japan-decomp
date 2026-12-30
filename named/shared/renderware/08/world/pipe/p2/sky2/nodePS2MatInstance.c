#include "rwprivate.h"

/* Count inline quadwords for a batch of one standard attribute. */
static __inline__ RwInt32 fieldSize(RwInt32 type, RwInt32 count)
{
    switch (type) {
    case CL_XYZ: return (count * 3 + 3) >> 2;
    case CL_UV: return (count * 2 + 3) >> 2;
    case CL_RGBA: return (count + 3) >> 2;
    case CL_NORMAL: return (count * 3 + 15) >> 4;
    }
    return 0;
}

/* Calculate offsets, VU slots and the distance between consecutive batches. */
static __inline__ void layoutBatch(rxInstanceData *data, rxBatch *batch, RwBool strip)
{
    RwInt32 i, external = 0, slot = 0, previous = 0;
    RwInt32 skip = data->opaque ? 1 : 2;
    RwInt32 offset;
    for (i = 0; i < CL_MAXCL; i++) {
        RwUInt32 attr = data->formats[i].attributes;
        if (attr & CL_ATTRIB_REQUIRED) {
            if (attr & CL_ATTRIB_OPAQUE)
                skip += fieldSize(i, batch->size) + 1;
            else {
                skip += 2;
                external++;
            }
        }
    }
    if (strip)
        data->numExternal = external;
    offset = external * 2 + 1;
    for (i = 0; i < CL_MAXCL; i++) {
        RwUInt32 attr = data->formats[i].attributes;
        rxField *field = &batch->fields[i];
        if (attr & CL_ATTRIB_REQUIRED) {
            field->slot = slot++;
            if (attr & CL_ATTRIB_OPAQUE) {
                field->count = batch->size;
                offset += previous + 1;
                field->offset = offset;
                field->skip = skip;
                field->tailAdjust = 0;
                previous = fieldSize(i, batch->size);
            } else {
                field->count = field->offset = 0;
                field->skip = field->tailAdjust = 0;
            }
        } else if (strip && (attr & CL_ATTRIB_PLACEHOLDER)) {
            field->slot = slot++;
            field->count = field->offset = 0;
            field->skip = field->tailAdjust = 0;
        }
    }
}

/* Determine the maximum batch lengths and the number of batches per DMA tag. */
static RwBool RabinsConstructionTimeCode(rxInstanceData *data)
{
    RwInt32 i, fields = 0, size;
    RwBool opaque = TRUE;
    RwBool points = (data->primMask & rpMESHHEADERPOINTLIST) != 0;
    for (i = 0; i < CL_MAXCL; i++) {
        RwUInt32 attr = data->formats[i].attributes;
        if (attr & CL_ATTRIB_REQUIRED) {
            if (!(attr & CL_ATTRIB_OPAQUE))
                opaque = FALSE;
            ++fields;
        } else if (attr & CL_ATTRIB_PLACEHOLDER)
            ++fields;
    }
    data->opaque = opaque;
    data->numFields = fields;
    if (!fields || fields != data->stride)
        return FALSE;
    if (!points) {
        if (opaque) {
            size = (data->stripBuffer / fields) & ~3;
            data->strip.size = size;
            data->strip.maxBatches = DMA_MAX_COUNT /
                (5 + ((size * 2) >> 2) + ((size * 3) >> 2) + (size >> 2) + ((size * 3 + 15) >> 4));
        } else {
            data->strip.size = ((data->stripBuffer / fields - STRIP_OVERLAP) & ~3) + STRIP_OVERLAP;
            data->strip.maxBatches = 1;
        }
    }
    if (!points)
        data->list.size = (data->listBuffer / fields / 12) * 12;
    else
        data->list.size = (data->pointBuffer / fields) & ~3;
    size = data->list.size;
    if (opaque)
        data->list.maxBatches = DMA_MAX_COUNT /
            (5 + fieldSize(CL_UV, size) + fieldSize(CL_XYZ, size) +
             fieldSize(CL_RGBA, size) + fieldSize(CL_NORMAL, size));
    else
        data->list.maxBatches = 1;
    if (!points)
        layoutBatch(data, &data->strip, TRUE);
    layoutBatch(data, &data->list, FALSE);
    return TRUE;
}

/* The index table encodes the cycle for lists, triangle fans and polylines.
 * The EE masks shifts to five bits. A shift of 255 puts the low bit at bit 31,
 * which drops out when scaled by the index size or narrowed to a short. */
static __inline__ void initWalk(rxIndexWalk *walk, RpMesh *mesh, RwUInt32 flags)
{
    static const RwUInt8 IndexLUT[] = {
        0, 0, 0, 0, 255, 0, 1,
        9, 1, 255, 255, 255, 255, 0, 0, 0, 1, 0,
        1, 0, 255, 255, 0, 0, 1, 0
    };
    const RwUInt8 *table;
    RwUInt32 period;
    walk->overlap = (flags & rpMESHHEADERTRISTRIP) ? STRIP_OVERLAP : 0;
    if (flags & rpMESHHEADERTRIFAN) {
        table = IndexLUT + 7;
        period = 3;
    } else if (flags & rpMESHHEADERPOLYLINE) {
        table = IndexLUT + 18;
        period = 2;
    } else {
        table = IndexLUT + 2;
        period = 1;
    }
    walk->transitions = table[0];
    walk->initial = table[1];
    walk->vertexShift = table + 2;
    walk->indexShift = walk->vertexShift + period;
    walk->advance = walk->indexShift + period;
    if (flags & rpMESHHEADERUNINDEXED) {
        const RwUInt8 *swap = walk->indexShift;
        walk->indexShift = walk->vertexShift;
        walk->vertexShift = swap;
        walk->indices = (const RxVertexIndex *)IndexLUT;
    } else
        walk->indices = mesh->indices;
}

/* Walk batches, including the two shared vertices of adjacent strips. */
#define FOR_FIELD(fieldIndex, body) do { \
    rxField *field = &res->fields[fieldIndex]; \
    RwUInt128 *base = res->data + field->offset; \
    RwInt32 left = count; \
    RwUInt32 pos = walk.initial, phase = 0; \
    while (left > 0) { \
        RwInt32 n; \
        RwUInt8 *dst; \
        if (left <= res->batchSize) { \
            n = left; \
            left = 0; \
            base -= field->tailAdjust; \
        } else { \
            n = field->count; \
            left -= n - walk.overlap; \
        } \
        dst = (RwUInt8 *)base; \
        while (n--) { \
            RwUInt32 offset = (pos << (walk.indexShift[phase] & 31)) * sizeof(RxVertexIndex); \
            RxVertexIndex index = *RWPLUGIN(const RxVertexIndex, walk.indices, offset) + \
                                  (pos << (walk.vertexShift[phase] & 31)); \
            body \
            pos += walk.advance[phase]; \
            phase = (walk.transitions >> (phase * 2)) & 3; \
        } \
        pos -= walk.overlap; \
        base += field->skip; \
    } \
} while (0)

#define PUT_VERTEX(vertex) { \
    RwV3d value = (vertex); \
    *(RwV3d *)dst = value; \
    dst += sizeof(value); \
}
#define PUT_UV(coords) { \
    *(RwTexCoords *)dst = (coords); \
    dst += sizeof(RwTexCoords); \
}
#define PUT_COLOR(rgba) { \
    *(RwUInt32 *)dst = (rgba); \
    dst += sizeof(RwUInt32); \
}

/* Fill the immediate-mode fields supplied by the transform stash. */
static RwBool reInstanceFromIm3D(rxResourceData *res, RpMesh *mesh, RwUInt32 flags,
                                  RwInt32 count, RwUInt16 dirty, RxPS2DMASessionRecord *session)
{
    rwIm3DPoolStash *stash = session->sourceObject.agnostic;
    rxIndexWalk walk;
    initWalk(&walk, mesh, flags);
    if (stash->flags & rwIM3D_VERTEXXYZ)
        FOR_FIELD(CL_XYZ, PUT_VERTEX(stash->objVerts[index].objVertex));
    if (stash->flags & rwIM3D_VERTEXUV)
        FOR_FIELD(CL_UV, {
            RwTexCoords uv;
            uv.u = stash->objVerts[index].u;
            uv.v = stash->objVerts[index].v;
            PUT_UV(uv);
        });
    if (stash->flags & rwIM3D_VERTEXRGBA)
        FOR_FIELD(CL_RGBA, {
            RwRGBA color = stash->objVerts[index].c.color;
            PUT_COLOR(PACK_RGBA(color));
        });
    return TRUE;
}

/* Copy indexed sector vertices, packing normals to three bytes for inline fields. */
static RwBool reInstanceFromWorldSector(rxInstanceData *data, rxResourceData *res, RpMesh *mesh,
                                        RwUInt32 flags, RwInt32 count, RxPS2DMASessionRecord *session)
{
    RpWorld *world = CURRENT_WORLD;
    RpWorldSector *sector = session->sourceObject.worldSector;
    rxIndexWalk walk;
    initWalk(&walk, mesh, flags);
    if (CLUSTER_FILL(data, CL_XYZ))
        FOR_FIELD(CL_XYZ, PUT_VERTEX(sector->vertices[index]));
    if (CLUSTER_FILL(data, CL_UV) && (world->object.flags & rpWORLDTEXTURED))
        FOR_FIELD(CL_UV, PUT_UV(sector->vertexTexCoords[index]));
    if (CLUSTER_FILL(data, CL_RGBA))
        FOR_FIELD(CL_RGBA, PUT_COLOR((world->object.flags & rpWORLDPRELIT) ?
                                      PACK_RGBA(sector->preLitLum[index]) : BLACK_OPAQUE));
    if (CLUSTER_FILL(data, CL_NORMAL) && (world->object.flags & rpWORLDNORMALS))
        FOR_FIELD(CL_NORMAL, {
            RpVertexNormal *normal = &sector->normals[index];
            *dst++ = normal->x;
            *dst++ = normal->y;
            *dst++ = normal->z;
            if (!(data->formats[CL_NORMAL].attributes & CL_ATTRIB_OPAQUE))
                *dst++ = 0;
        });
    return TRUE;
}

/* Opaque normals use V3-8. Visible normal clusters use V4-8. */
#define PUT_NORMAL(n) { \
    *dst++ = (RwInt32)((n).x * NORMAL_MAX); \
    *dst++ = (RwInt32)((n).y * NORMAL_MAX); \
    *dst++ = (RwInt32)((n).z * NORMAL_MAX); \
    if (!(data->formats[CL_NORMAL].attributes & CL_ATTRIB_OPAQUE)) \
        *dst++ = 0; \
}

/* Update the atomic fields affected by geometry locks or morphing. */
static RwBool reInstanceFromAtomic(rxInstanceData *data, rxResourceData *res, RpMesh *mesh,
                                   RwUInt32 flags, RwInt32 count, RwUInt16 dirty,
                                   RxPS2DMASessionRecord *session)
{
    RpAtomic *atomic = session->sourceObject.atomic;
    RpGeometry *geometry = atomic->geometry;
    RpInterpolator *interp = &atomic->interpolator;
    RwInt32 start = interp->startMorphTarget, end = interp->endMorphTarget;
    RwBool positions, normals;
    rxIndexWalk walk;
    initWalk(&walk, mesh, flags);
    positions = CLUSTER_FILL(data, CL_XYZ) && (dirty & (rpGEOMETRYLOCKPOLYGONS | rpGEOMETRYLOCKVERTICES));
    normals = CLUSTER_FILL(data, CL_NORMAL) && (dirty & (rpGEOMETRYLOCKPOLYGONS | rpGEOMETRYLOCKNORMALS));
    if (start >= geometry->numMorphTargets || end >= geometry->numMorphTargets)
        start = end = 0;
    if (start == end) {
        RpMorphTarget *target = &geometry->morphTarget[start];
        if (positions)
            FOR_FIELD(CL_XYZ, PUT_VERTEX(target->verts[index]));
        if (normals && (geometry->object.flags & rpGEOMETRYNORMALS))
            FOR_FIELD(CL_NORMAL, PUT_NORMAL(target->normals[index]));
    } else {
        RpMorphTarget *a = &geometry->morphTarget[start];
        RpMorphTarget *b = &geometry->morphTarget[end];
        RwReal factor = interp->recipTime * interp->position;
        if (positions)
            FOR_FIELD(CL_XYZ, {
                RwV3d *position = (RwV3d *)dst;
                LERP_VECTOR(*position, a->verts[index], b->verts[index], factor);
                dst += sizeof(*position);
            });
        if (normals && (geometry->object.flags & rpGEOMETRYNORMALS))
            FOR_FIELD(CL_NORMAL, {
                RwV3d normal;
                LERP_VECTOR(normal, a->normals[index], b->normals[index], factor);
                PUT_NORMAL(normal);
            });
    }
    if (CLUSTER_FILL(data, CL_UV) && (dirty & (rpGEOMETRYLOCKPOLYGONS | rpGEOMETRYLOCKTEXCOORDS)) &&
        (geometry->object.flags & rpGEOMETRYTEXTURED))
        FOR_FIELD(CL_UV, PUT_UV(geometry->vertexTexCoords[index]));
    if (CLUSTER_FILL(data, CL_RGBA) && (dirty & (rpGEOMETRYLOCKPOLYGONS | rpGEOMETRYLOCKPRELIGHT)))
        FOR_FIELD(CL_RGBA, PUT_COLOR((geometry->object.flags & rpGEOMETRYPRELIT) ?
                                      PACK_RGBA(geometry->preLitLum[index]) : BLACK_OPAQUE));
    return TRUE;
}

/* Number of 32-bit words in a single unpacked vertex attribute. */
static __inline__ RwInt32 formatWords(RwUInt32 attributes)
{
    switch (attributes & VIF_FORMAT_MASK) {
    case CL_S32:
    case CL_V2_16:
    case CL_V4_8: return 1;
    case CL_V2_32:
    case CL_V4_16: return 2;
    case CL_V3_32: return 3;
    default: return 4;
    }
}

/* Expose the application's non-opaque fields as external packet clusters. */
static __inline__ void bindStorage(rxInstanceData *data, rxResourceData *res)
{
    RwUInt32 i;
    for (i = 0; i < data->numClusters; i++) {
        RxCluster *cluster = data->clusters[i];
        RxClusterSetExternalData(cluster, res->storage[i].data, res->storage[i].stride, res->numVertices);
        cluster->flags |= CLUSTER_EXTERNAL | CLUSTER_MODIFIED;
    }
}

/* Size the final short batch and assign storage after the chain for visible fields. */
static __inline__ RwInt32 sizeMesh(rxInstanceData *data, rxField *fields, RwInt32 count,
                                   RwInt32 size, RwInt32 batches, RwInt32 maxBatches, RwInt32 total)
{
    RwInt32 i, words = 0, adjust = 0, last = total - size * (batches - 1);
    if (data->opaque) {
        RwInt32 tags = 1;
        RwInt32 unused = size * batches - total;
        for (i = CL_XYZ; i <= CL_NORMAL; i++) {
            fields[i].tailAdjust = adjust;
            if (fields[i].skip) {
                ++tags;
                if (i == CL_NORMAL)
                    words += fieldSize(i, size) * (batches - 1) + fieldSize(i, last);
                else {
                    words += fieldSize(i, total);
                    adjust += (unused * (3 - i)) >> 2;
                }
            }
        }
        words += tags * batches + (batches + maxBatches - 1) / maxBatches;
    } else {
        RwInt32 offset = 2 * (data->numExternal + 1) * batches;
        for (i = 0; i < CL_MAXCL; i++) {
            RwUInt32 attr = data->formats[i].attributes;
            if (attr & CL_ATTRIB_REQUIRED) {
                if (attr & CL_ATTRIB_OPAQUE) {
                    RwInt32 full = fieldSize(i, size);
                    offset = fields[i].offset + fields[i].skip * (batches - 1) + full + 1;
                    fields[i].tailAdjust = adjust;
                    adjust += full - fieldSize(i, last);
                } else {
                    fields[i].count = count;
                    fields[i].tailAdjust = 0;
                    words += (count * data->formats[i].words + 3) >> 2;
                }
            }
        }
        offset -= adjust;
        words += offset;
        for (i = 0; i < CL_MAXCL; i++) {
            RwUInt32 attr = data->formats[i].attributes;
            if ((attr & CL_ATTRIB_REQUIRED) && !(attr & CL_ATTRIB_OPAQUE)) {
                fields[i].offset = offset;
                offset += (count * data->formats[i].words + 3) >> 2;
            }
        }
    }
    return words * QWORD_BYTES + sizeof(rxResourceData) + DMA_ALIGN + sizeof(RwUInt32) - 1;
}

/* Emit reference transfers, inline unpack commands and the VU program calls.
 * Our guess is that adjacent opaque groups share a tag. */
static __inline__ void buildChain(rxInstanceData *data, rxResourceData *res, RwInt32 batches,
                                  RwInt32 total, RwInt32 maxBatches)
{
    RwUInt128 *out = res->data, *tag = out;
    RwInt32 batch, i;
    RwBool sharedTag = FALSE;
    RwUInt32 cycle = VIF_STCYCL | data->numFields;
    for (batch = 0; batch < batches; batch++) {
        RwInt32 count = batch < batches - 1 ? res->batchSize : total - res->batchSize * (batches - 1);
        RwUInt32 elements;
        if (!(batch % maxBatches)) {
            *tag = QWORD((DMA_CNT << DMA_ID_SHIFT) | (out - tag - 1),
                         batch ? 0 : DWORD(VIF_FLUSHA, VIF_MSKPATH3 | VIF_MASK_PATH));
            tag = out;
            if (data->opaque && batch)
                sharedTag = TRUE;
            else
                ++out;
        }
        for (i = 0; i < CL_MAXCL; i++) {
            RwUInt32 attr = data->formats[i].attributes;
            if ((attr & CL_ATTRIB_REQUIRED) && !(attr & CL_ATTRIB_OPAQUE)) {
                RwInt32 words = formatWords(attr);
                RwInt32 stride = res->batchSize - ((res->meshFlags & rpMESHHEADERTRISTRIP) ? STRIP_OVERLAP : 0);
                RwInt32 length = (count * words + 3) >> 2;
                RwInt32 padded = count + (length * 4 - count * words + words - 1) / words;
                RwUInt32 *src = (RwUInt32 *)(res->data + res->fields[i].offset) + batch * stride * words;
                RwUInt32 unpack = (attr & CL_TYPE_MASK) | VIF_RELATIVE | res->fields[i].slot |
                                  (padded << VIF_NUM_SHIFT);
                *tag = QWORD(DWORD((DMA_REF << DMA_ID_SHIFT) | length, (RwUInt32)src), DWORD(cycle, unpack));
                *out++ = QWORD(DMA_CNT << DMA_ID_SHIFT, 0);
                tag = out++;
            }
        }
        for (i = CL_XYZ; i <= CL_NORMAL; i++) {
            RwUInt32 attr = data->formats[i].attributes;
            if ((attr & CL_ATTRIB_REQUIRED) && (attr & CL_ATTRIB_OPAQUE)) {
                RwUInt32 format, unpack;
                RwUInt64 mark;
                switch (i) {
                case CL_XYZ: format = CL_V3_32; break;
                case CL_UV: format = CL_V2_32; break;
                case CL_RGBA: format = CL_V4_8 | CL_USN; break;
                default: format = VIF_UNPACK_NORMAL; break;
                }
                if (sharedTag) {
                    mark = ((rxQuadWord *)out)->halves[0];
                    sharedTag = FALSE;
                } else
                    mark = DWORD(VIF_MARK | (sweDebugMark++ & DMA_MAX_COUNT), VIF_STMOD);
                unpack = format | VIF_RELATIVE | (count << VIF_NUM_SHIFT) | res->fields[i].slot;
                *out++ = QWORD(mark, DWORD(cycle, unpack));
                out += fieldSize(i, count);
                *out = QWORD(0, 0);
            }
        }
        elements = res->meshFlags & (rpMESHHEADERLINELIST | rpMESHHEADERPOLYLINE) ? count / 2 : count;
        *out++ = QWORD(DWORD(VIF_ITOP | elements, batch ? VIF_MSCNT : VIF_MSCALF), 0);
    }
    /* The final batch carries the flush and path release. */
    ((rxQuadWord *)(out - 1))->halves[1] = DWORD(VIF_FLUSH, VIF_MSKPATH3);
    ((rxQuadWord *)tag)->halves[0] = (DMA_RET << DMA_ID_SHIFT) | (out - tag - 1);
    if (!data->opaque)
        ((rxQuadWord *)tag)->halves[1] = 0;
}

/* Reuse clean meshes, otherwise prepare a DMA resource and refill changed fields. */
RwBool _rwRabinsMatInstanceCode(RxPS2DMASessionRecord *session, RxPS2Mesh *ps2Mesh, rxInstanceData *data)
{
    rxField fields[CL_MAXCL];
    RwResEntry **slot = ps2Mesh->cacheEntryRef;
    RpMesh *mesh = ps2Mesh->mesh;
    RpMeshHeader *header;
    rxResourceData *res = NULL;
    RwUInt32 count = mesh->numIndices, textured, dirty = 0;
    RwInt32 bytes = 0, size = 0, maxBatches = 0, batches = 0, total = 0;
    RwInt32 i;
    if (session->objType == rxOBJTYPE_WORLDSECTOR) {
        header = session->sourceObject.worldSector->mesh;
        textured = CURRENT_WORLD->object.flags & rpWORLDTEXTURED;
    } else if (session->objType == rxOBJTYPE_ATOMIC) {
        RpAtomic *atomic = session->sourceObject.atomic;
        RpGeometry *geometry = atomic->geometry;
        header = geometry->mesh;
        textured = geometry->object.flags & rpGEOMETRYTEXTURED;
        dirty = geometry->lockedSinceLastInst;
        if (RpGeometryGetNumMorphTargets(geometry) != 1 &&
            (atomic->interpolator.flags & rpINTERPOLATORDIRTYINSTANCE))
            dirty |= rpGEOMETRYLOCKPOLYGONS | rpGEOMETRYLOCKVERTICES | rpGEOMETRYLOCKNORMALS;
    } else {
        header = (RpMeshHeader *)mesh - 1;
        textured = 0;
        dirty = rpGEOMETRYLOCKALL;
    }
    if ((header->flags & data->primMask) != (header->flags & rpMESHHEADERPRIMMASK))
        return FALSE;
    if (header->flags & rpMESHHEADERTRIFAN)
        count = (count - 2) * 3;
    else if (header->flags & rpMESHHEADERPOLYLINE)
        count = (count - 1) * 2;
    if (*slot) {
        res = RESDATA(*slot);
        session->serialNum = header->serialNum;
        if ((RwUInt16)res->serialNum != header->serialNum || res->textured != textured ||
            (dirty & rpGEOMETRYLOCKPOLYGONS)) {
            if (res->numVertices == count && res->meshFlags == header->flags &&
                !(dirty & rpGEOMETRYLOCKPOLYGONS)) {
                bytes = (*slot)->size;
                for (i = 0; i < CL_MAXCL; i++) fields[i] = res->fields[i];
                size = res->batchSize;
                maxBatches = res->maxBatches;
            }
            (*slot)->ownerRef = NULL;
            *slot = NULL;
            dirty = rpGEOMETRYLOCKALL;
        }
    } else
        dirty = rpGEOMETRYLOCKALL;
    if (*slot) {
        if (!dirty) {
            bindStorage(data, res);
            RwResourcesUseResEntry(*slot);
            return TRUE;
        }
        RwResourcesUseResEntry(*slot);
    } else {
        rxClusterStorage *storage;
        if (!bytes) {
            rxBatch *layout;
            if (header->flags & rpMESHHEADERTRISTRIP) {
                layout = &data->strip;
                batches = (count + layout->size - 5) / (layout->size - STRIP_OVERLAP);
                total = count + STRIP_OVERLAP * (batches - 1);
            } else {
                layout = &data->list;
                batches = (count + layout->size - 1) / layout->size;
                total = count;
            }
            size = layout->size;
            maxBatches = layout->maxBatches;
            for (i = 0; i < CL_MAXCL; i++) fields[i] = layout->fields[i];
            bytes = sizeMesh(data, fields, count, size, batches, maxBatches, total);
        }
        if (session->objType == rxOBJTYPE_IM3D) {
            *slot = circularMalloc(circAllocator, bytes + sizeof(RwResEntry), 2);
            (*slot)->link.next = (*slot)->link.prev = NULL;
            (*slot)->size = bytes;
            (*slot)->owner = session->sourceObject.agnostic;
            (*slot)->ownerRef = NULL;
            (*slot)->destroyNotify = NULL;
        } else if (session->objType == rxOBJTYPE_ATOMIC) {
            RpAtomic *atomic = session->sourceObject.atomic;
            RpGeometry *geometry = atomic->geometry;
            if (RpGeometryGetNumMorphTargets(geometry) == 1)
                _rwResourcesAllocateResEntry(geometry, slot, bytes, !(geometry->instanceFlags & rpGEOMETRYINSTANCE), reDestroyCallback);
            else
                _rwResourcesAllocateResEntry(atomic, slot, bytes, TRUE, reDestroyCallback);
        } else
            _rwResourcesAllocateResEntry(session->sourceObject.worldSector, slot, bytes, TRUE, reDestroyCallback);
        res = RESDATA(*slot);
        res->inUse = res->queuedRefs = 0;
        session->serialNum = header->serialNum - 1;
        res->serialNum = header->serialNum;
        res->textured = textured;
        res->numVertices = count;
        for (i = 0; i < CL_MAXCL; i++) res->fields[i] = fields[i];
        res->batchSize = size;
        res->maxBatches = maxBatches;
        res->meshFlags = header->flags;
        res->material = mesh->material;
        res->data = ALIGN_PTR(res + 1, QWORD_BYTES);
        if (data->opaque)
            res->data = ALIGN_PTR(res->data, DMA_ALIGN);
        storage = res->storage;
        for (i = 0; i < CL_MAXCL; i++) {
            RwUInt32 attr = data->formats[i].attributes;
            if ((attr & CL_ATTRIB_REQUIRED) && !(attr & CL_ATTRIB_OPAQUE)) {
                storage->data = res->data + res->fields[i].offset;
                storage->stride = data->formats[i].words * sizeof(RwUInt32);
                ++storage;
            }
        }
        buildChain(data, res, batches, total, maxBatches);
    }
    if (data->numClusters)
        bindStorage(data, res);
    if (session->objType == rxOBJTYPE_WORLDSECTOR)
        return reInstanceFromWorldSector(data, res, mesh, header->flags, count, session);
    if (session->objType == rxOBJTYPE_ATOMIC)
        return reInstanceFromAtomic(data, res, mesh, header->flags, count, dirty, session);
    return reInstanceFromIm3D(res, mesh, header->flags, count, dirty, session);
}

#define CLUSTER_ERROR(message, name) { \
    RwChar description[MAX_DIAGNOSTIC]; \
    ourGlobals.stringFuncs.vecSprintf(description, message, name); \
    return FALSE; \
}

/* Validate the requested VIF formats and find each visible cluster's input. */
RwBool _rwPS2MatInstancePipelineNodeInit(RxPipelineNode *node)
{
    rxInstanceData *data = node->privateData;
    rxInstanceInit *init = RxPipelineNodeGetInitData(node);
    RwInt32 i, count = 0;
    if (init) {
        data->stride = init->stride;
        data->primMask = init->primMask;
        data->stripBuffer = init->stripBuffer;
        data->listBuffer = init->listBuffer;
        data->pointBuffer = init->pointBuffer;
        if (!data->primMask)
            data->primMask = MESH_PRIMITIVES;
        data->numClusters = 0;
        for (i = 0; i < CL_MAXCL; i++) {
            RxClusterDefinition *def = init->definitions[i];
            if (def) {
                RwUInt32 attr = def->defaultAttributes;
                ++count;
                if (attr & CL_ATTRIB_REQUIRED) {
                    data->formats[i].attributes = attr;
                    if (def->defaultAttributes & CL_ATTRIB_PLACEHOLDER)
                        CLUSTER_ERROR("_rwPS2MatInstancePipelineNodeInit; cluster %s has both CL_ATTRIB_REQUIRED and CL_ATTRIB_PLACEHOLDER set in its attributes - illegal!", def->name);
                    data->formats[i].words = formatWords(attr);
                    if (def->defaultAttributes & CL_ATTRIB_READWRITE) {
                        RxIoSpec *io = &node->nodeDef->io;
                        RwUInt32 input = 0;
                        if (def->defaultAttributes & CL_ATTRIB_OPAQUE)
                            CLUSTER_ERROR("_rwPS2MatInstancePipelineNodeInit; cluster %s has both (CL_ATTRIB_READ or CL_ATTRIB_WRITE) and CL_ATTRIB_OPAQUE set, these are mutually incompatible", def->name);
                        while (input < io->numClustersOfInterest && io->clustersOfInterest[input].clusterDef != def)
                            ++input;
                        if (input == io->numClustersOfInterest)
                            CLUSTER_ERROR("_rwPS2MatInstancePipelineNodeInit; could not locate cluster %s in node definition clusters of interest", def->name);
                        if (node->inputToClusterSlot[input] == (RwUInt32)-1)
                            CLUSTER_ERROR("Cluster %s not present (subsequent nodes don't require it). You should not be requiring this cluster to be visible (CL_ATTRIB_READ or CL_ATTRIB_WRITE) in its creation attributes [read during the call to RxPS2MatInstanceGenerateCluster()]", def->name);
                        data->inputs[data->numClusters++] = input;
                    } else {
                        if (i >= CL_USER1)
                            CLUSTER_ERROR("_rwPS2MatInstancePipelineNodeInit; user clusters must have attributes set to CL_ATTRIB_PLACEHOLDER or CL_ATTRIB_WRITE or they will have no effect!", def->name);
                        if (def->defaultAttributes & CL_ATTRIB_DONT_FILL)
                            CLUSTER_ERROR("_rwPS2MatInstancePipelineNodeInit; non-user clusters with CL_ATTRIB_DONTFILL attributes must also have either CL_ATTRIB_PLACEHOLDER or CL_ATTRIB_WRITE attributes, or uninitialised junk will be uploaded to VU1", def->name);
                    }
                } else if (attr & CL_ATTRIB_PLACEHOLDER) {
                    data->formats[i].attributes = attr;
                    data->formats[i].words = formatWords(attr);
                } else {
                    RwChar name[CLUSTER_NAME_SIZE];
                    switch (i) {
                    case CL_XYZ: strcpy(name, "XYZ"); break;
                    case CL_UV: strcpy(name, "UV"); break;
                    case CL_RGBA: strcpy(name, "RGBA"); break;
                    case CL_NORMAL: strcpy(name, "Normal"); break;
                    case CL_USER1: strcpy(name, "User1"); break;
                    case CL_USER2: strcpy(name, "User2"); break;
                    case CL_USER3: strcpy(name, "User3"); break;
                    case CL_USER4: strcpy(name, "User4"); break;
                    default: strcpy(name, "!UNKNOWN!"); break;
                    }
                    CLUSTER_ERROR("_rwPS2MatInstancePipelineNodeInit; %s cluster has unrecognised attributes", name);
                }
            } else
                data->formats[i].attributes = 0;
        }
    } else {
        data->stride = VU_STRIDE;
        data->listBuffer = VU_DEFAULT_LIST;
        data->pointBuffer = VU_DEFAULT_POINTS;
        data->primMask = MESH_PRIMITIVES;
        data->stripBuffer = VU_DEFAULT_STRIP;
    }
    if (!init || !count)
        return FALSE;
    return RabinsConstructionTimeCode(data);
}

/* Lock all writable inputs and instance the mesh before passing it to the bridge. */
static RwBool PS2MatInstanceNodeBody(RxPipelineNode *node, const RxPipelineNodeParam *params)
{
    rxInstanceData *data = node->privateData;
    RxPacket *packet = takePacket();
    RxCluster *session = readCluster(packet, 0);
    RxCluster *mesh = readCluster(packet, 1);
    RwUInt32 i;
    for (i = 0; i < data->numClusters; i++)
        data->clusters[i] = RxClusterLockWrite(packet, data->inputs[i], node);
    _rwRabinsMatInstanceCode(session->data, mesh->data, data);
    dispatchPacket(node, 0);
    return TRUE;
}

/* Initialize empty cluster slots and the default VU buffer sizes. */
static RwBool createInstanceInit(RxPipelineNode *node)
{
    rxInstanceInit *init = RxPipelineNodeCreateInitData(node, sizeof(rxInstanceInit));
    if (init) {
        RwUInt32 i;
        for (i = 0; i < CL_MAXCL; i++) {
            init->definitions[i] = NULL;
            init->stride = VU_STRIDE;
            init->listBuffer = VU_DEFAULT_LIST;
            init->stripBuffer = VU_DEFAULT_STRIP;
            init->pointBuffer = VU_DEFAULT_POINTS;
            init->primMask = 0;
        }
        return TRUE;
    }
    return FALSE;
}

/* Check the PS2 attribute set and add an output for a visible cluster. */
RxPipelineNode *RxPipelineNodePS2MatInstanceGenerateCluster(RxPipelineNode *node,
                                       RxClusterDefinition *cluster, RxPS2ClusterType type)
{
    RxPipelineNode *result = NULL;
    if (node && cluster) {
        switch (type) {
        case CL_XYZ:
            if (!(cluster->defaultAttributes & CL_V3_32) || strcmp(cluster->attributeSet, RxPS2AttributeSet))
                return NULL;
            break;
        case CL_UV:
            if (!(cluster->defaultAttributes & CL_V2_32) || strcmp(cluster->attributeSet, RxPS2AttributeSet))
                return NULL;
            break;
        case CL_RGBA:
            if (!(cluster->defaultAttributes & CL_V4_8) || !(cluster->defaultAttributes & CL_USN) ||
                strcmp(cluster->attributeSet, RxPS2AttributeSet))
                return NULL;
            break;
        case CL_NORMAL:
            if (!(cluster->defaultAttributes & CL_V4_8) || strcmp(cluster->attributeSet, RxPS2AttributeSet))
                return NULL;
            break;
        }
        if (!strcmp(cluster->attributeSet, RxPS2AttributeSet)) {
            if (cluster->defaultAttributes & CL_ATTRIB_READWRITE) {
                RxNodeDefinition *def = RxPipelineNodeCloneDefinition(node, cluster);
                if (def) {
                    if (def->io.numOutputs)
                        def->io.outputs[0].outputClusters[def->io.numClustersOfInterest - 1] = rxCLVALID_VALID;
                    result = node;
                }
            } else
                result = node;
            if (result == node) {
                rxInstanceInit *init = RxPipelineNodeGetInitData(node);
                if (!init) {
                    if (!createInstanceInit(node))
                        return NULL;
                    init = RxPipelineNodeGetInitData(node);
                }
                init->definitions[type] = cluster;
            }
        }
    } else {
        WORLDERROR((E_RW_NULLP));
    }
    return result;
}

/* Return the PS2MatInstance node definition and its cluster requirements. */
RxNodeDefinition *RxNodeDefinitionGetPS2MatInstance(void)
{
    static RxClusterRef nodeClusters[] = {
        {&RxClPS2DMASessionRecord, rxCLALLOWABSENT, 0},
        {&RxClPS2Mesh, rxCLALLOWABSENT, 0}
    };
    static RxClusterValidityReq nodeReqs[] = {
        rxCLREQ_REQUIRED, rxCLREQ_REQUIRED
    };
    static RxClusterValid nodeOut1[] = {
        rxCLVALID_VALID, rxCLVALID_VALID
    };
    static RxOutputSpec nodeOuts[] = {
        {"DefaultOutput", nodeOut1, rxCLVALID_NOCHANGE}
    };
    static RxNodeDefinition nodePS2MatInstanceCSL = {
        "PS2MatInstance.csl", {PS2MatInstanceNodeBody, NULL, NULL, _rwPS2MatInstancePipelineNodeInit},
        {2, nodeClusters, nodeReqs, 1, nodeOuts},
        sizeof(rxInstanceData), rxNODEDEFCONST, 0
    };
    return &nodePS2MatInstanceCSL;
}

/* Reserve strip and triangle list storage unless this is a point-only node. */
RxPipelineNode *RxPipelineNodePS2MatInstanceSetVUBufferSizes(RxPipelineNode *node, RwUInt32 stride,
                                                            RwUInt32 strip, RwUInt32 list)
{
    rxInstanceInit *init = RxPipelineNodeGetInitData(node);
    if (init) {
        if (init->primMask & rpMESHHEADERPOINTLIST)
            return NULL;
    } else {
        if (!createInstanceInit(node))
            return NULL;
        init = RxPipelineNodeGetInitData(node);
    }
    init->primMask = MESH_PRIMITIVES;
    init->stride = stride;
    init->stripBuffer = strip * stride;
    init->listBuffer = 3 * list * stride;
    return node;
}

/* Reserve point list storage on a node with no line or triangle buffers. */
RxPipelineNode *RxPipelineNodePS2MatInstanceSetPointListVUBufferSize(RxPipelineNode *node,
                                                           RwUInt32 stride, RwUInt32 points)
{
    rxInstanceInit *init = RxPipelineNodeGetInitData(node);
    if (init) {
        if (init->primMask & MESH_PRIMITIVES)
            return NULL;
    } else {
        if (!createInstanceInit(node))
            return NULL;
        init = RxPipelineNodeGetInitData(node);
    }
    init->primMask = rpMESHHEADERPOINTLIST;
    init->stride = stride;
    init->pointBuffer = points * stride;
    return node;
}

/* Drain pending transfers before destroying the resource. */
void reDestroyCallback(RwResEntry *entry)
{
    while (RESDATA(entry)->inUse)
        _sweFlush();
}
