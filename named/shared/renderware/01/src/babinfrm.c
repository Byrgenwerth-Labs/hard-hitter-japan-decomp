#include "rwprivate.h"

#define NO_PARENT (-1)
#define FRAME_TOLERANCE 0.01f
#define FRAME_DATA_SIZE(list) (sizeof(RwInt32) + (list)->numFrames * sizeof(StreamFrame))

static RwBool rwFrameListMakeBreadthFirst(RwFrame ***cursor, RwFrame *frame);

/* Include the structure header and an extension chunk for every frame. */
static inline RwUInt32 frameListSize(const rwFrameList *list)
{
    RwInt32 i;
    RwUInt32 size = HEADER_SIZE + FRAME_DATA_SIZE(list);
    for (i = 0; i < list->numFrames; ++i)
        size += HEADER_SIZE + rwPluginRegistryGetSize(&frameTKList, list->frames[i]);
    return size;
}

/* Translate a frame pointer to a serialized index. */
static inline RwBool findFrame(const rwFrameList *list, const RwFrame *frame, RwInt32 *index)
{
    RwInt32 i;
    for (i = 0; i < list->numFrames; ++i) {
        if (list->frames[i] == frame) {
            *index = i;
            return TRUE;
        }
    }
    return FALSE;
}

/* Write the count, transforms and parent indices, then each frame's extensions. */
const rwFrameList *rwFrameListStreamWrite(const rwFrameList *list, RwStream *stream)
{
    StreamFrame record;
    RwInt32 count, i;
    if (!WRITE_HEADER(stream, rwID_FRAMELIST, frameListSize(list)))
        return NULL;
    if (!WRITE_HEADER(stream, rwID_STRUCT, FRAME_DATA_SIZE(list)))
        return NULL;
    count = list->numFrames;
    RwMemLittleEndian32(&count, sizeof(count));
    if (!RwStreamWrite(stream, &count, sizeof(count)))
        return NULL;
    for (i = 0; i < list->numFrames; ++i) {
        RwFrame *frame = list->frames[i];
        RwMatrix *m = RwFrameGetMatrix(frame);
        record.right = m->right;
        record.up = m->up;
        record.at = m->at;
        record.pos = m->pos;
        if (frame->object.parent) {
            if (!findFrame(list, frame->object.parent, &record.parentIndex))
                return NULL;
        } else {
            record.parentIndex = NO_PARENT;
        }
        RwMemRealToFloat32(&record.right, sizeof(RwV3d));
        RwMemRealToFloat32(&record.up, sizeof(RwV3d));
        RwMemRealToFloat32(&record.at, sizeof(RwV3d));
        RwMemRealToFloat32(&record.pos, sizeof(RwV3d));
        record.flags = m->flags;
        RwMemLittleEndian32(&record, sizeof(record));
        if (!RwStreamWrite(stream, &record, sizeof(record)))
            return NULL;
    }
    for (i = 0; i < list->numFrames; ++i) {
        if (!rwPluginRegistryWriteDataChunks(&frameTKList, stream, list->frames[i]))
            return NULL;
    }
    return list;
}

/* Recreate the parent links, checking each transform before retaining its matrix type. */
rwFrameList *rwFrameListStreamRead(RwStream *stream, rwFrameList *list)
{
    RwUInt32 length, version;
    RwInt32 count, i;
    if (!RwStreamFindChunk(stream, rwID_STRUCT, &length, &version))
        return NULL;
    if (SUPPORTED_VERSION(version)) {
        if (RwStreamRead(stream, &count, sizeof(count)) != sizeof(count))
            return NULL;
        RwMemNative32(&count, sizeof(count));
        list->numFrames = count;
        list->frames = GLOBALS->memoryFuncs.rwmalloc(count * sizeof(RwFrame *));
        if (!list->frames) {
            CORE_ERROR((E_RW_NOMEM, count * sizeof(RwFrame *)));
            return NULL;
        }
        for (i = 0; i < count; ++i) {
            StreamFrame record;
            RwFrame *frame;
            RwMatrix *m;
            if (RwStreamRead(stream, &record, sizeof(record)) != sizeof(record)) {
                GLOBALS->memoryFuncs.rwfree(list->frames);
                return NULL;
            }
            RwMemNative32(&record, sizeof(record));
            RwMemFloat32ToReal(&record.right, sizeof(RwV3d));
            RwMemFloat32ToReal(&record.up, sizeof(RwV3d));
            RwMemFloat32ToReal(&record.at, sizeof(RwV3d));
            RwMemFloat32ToReal(&record.pos, sizeof(RwV3d));
            frame = RwFrameCreate();
            if (!frame) {
                GLOBALS->memoryFuncs.rwfree(list->frames);
                return NULL;
            }
            m = RwFrameGetMatrix(frame);
            m->right = record.right;
            m->up = record.up;
            m->at = record.at;
            m->pos = record.pos;
            if (rwMatrixNormalError(m) <= FRAME_TOLERANCE &&
                rwMatrixOrthogonalError(m) <= FRAME_TOLERANCE &&
                rwMatrixDeterminant(m) >= 1.0f - FRAME_TOLERANCE)
                m->flags &= ~rwMATRIXINTERNALIDENTITY;
            else
                m->flags &= ~(rwMATRIXINTERNALIDENTITY | rwMATRIXTYPEMASK);
            list->frames[i] = frame;
            if (record.parentIndex >= 0)
                RwFrameAddChild(list->frames[record.parentIndex], frame);
        }
    } else {
        CORE_ERROR((E_RW_BADVERSION));
        return NULL;
    }
    for (i = 0; i < count; ++i) {
        if (!rwPluginRegistryReadDataChunks(&frameTKList, stream, list->frames[i]))
            return NULL;
    }
    return list;
}

/* Register the stream callbacks for a Frame plugin. */
RwInt32 RwFrameRegisterPluginStream(RwUInt32 id, RwPluginDataChunkReadCallBack read,
                                    RwPluginDataChunkWriteCallBack write,
                                    RwPluginDataChunkGetSizeCallBack size)
{
    return rwPluginRegistryAddPluginStream(&frameTKList, id, read, write, size);
}

/* Set the callback that runs even when the plugin has no chunk. */
RwInt32 RwFrameSetStreamAlwaysCallBack(RwUInt32 id, RwPluginDataChunkAlwaysCallBack callback)
{
    return rwPluginRegistryAddPluginStreamAlwaysCB(&frameTKList, id, callback);
}

/* Visit siblings before descending to the first child. */
static inline RwBool appendFrames(RwFrame ***cursor, RwFrame *frame)
{
    if (frame) {
        *(*cursor)++ = frame;
        rwFrameListMakeBreadthFirst(cursor, frame->next);
        rwFrameListMakeBreadthFirst(cursor, frame->child);
    }
    return TRUE;
}

/* Allocate and fill an array of frames in stream order. */
rwFrameList *rwFrameListInitialize(rwFrameList *list, RwFrame *root)
{
    RwInt32 count = RwFrameCount(root);
    RwFrame **frames = GLOBALS->memoryFuncs.rwmalloc(count * sizeof(RwFrame *));
    RwFrame **cursor;
    if (!frames) {
        CORE_ERROR((E_RW_NOMEM, count * sizeof(RwFrame *)));
        return NULL;
    }
    cursor = frames;
    appendFrames(&cursor, root);
    list->numFrames = count;
    list->frames = frames;
    return list;
}

/* Find the first entry for the specified frame. */
RwBool rwFrameListFindFrame(const rwFrameList *list, const RwFrame *frame, RwInt32 *index)
{
    return findFrame(list, frame, index);
}

/* Release the pointer array without destroying its frames. */
rwFrameList *rwFrameListDeinitialize(rwFrameList *list)
{
    if (list->numFrames)
        GLOBALS->memoryFuncs.rwfree(list->frames);
    return list;
}

/* Return the frame list payload size. */
RwUInt32 rwFrameListStreamGetSize(const rwFrameList *list)
{
    return frameListSize(list);
}

/* Append the next branch in stream order. */
static RwBool rwFrameListMakeBreadthFirst(RwFrame ***cursor, RwFrame *frame)
{
    return appendFrames(cursor, frame);
}
