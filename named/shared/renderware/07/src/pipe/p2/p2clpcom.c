#include "rwprivate.h"

#define RING_MASK 15
#define CAM(i) ((RxCamSpace3DVertex *)((RwUInt8 *)cam->data + cam->stride * (i)))
#define SCREEN(i) ((RxScrSpace2DVertex *)((RwUInt8 *)screen->data + screen->stride * (i)))
#define PUSH_INDEX(i) do { \
    indices[write] = (i); \
    write = (write + 1) & RING_MASK; \
} while (0)

#define INTERPOLATE(field) ((b->field - a->field) * t + a->field)
#define COLOR_BITS 16
#define COLOR_HALF (1 << (COLOR_BITS - 1))
#define COLOR_CHANNEL(c) \
    pixel->u.els.color.c = sa->u.els.color.c + \
        (((RwInt32)(sb->u.els.color.c - sa->u.els.color.c) * weight + COLOR_HALF) >> COLOR_BITS)
/* Interpolate screen colors using a rounded 16.16 edge weight. */
static inline void interpolateColor(RxScrSpace2DVertex *pixel, RxScrSpace2DVertex *sa,
                                    RxScrSpace2DVertex *sb, RwReal t)
{
    RwInt32 weight = (RwInt32)(t * (1 << COLOR_BITS) + 0.5f);
    COLOR_CHANNEL(red);
    COLOR_CHANNEL(green);
    COLOR_CHANNEL(blue);
    COLOR_CHANNEL(alpha);
}

#define INTERPOLATE_ATTRIBUTES() do { \
    out->u = INTERPOLATE(u); \
    out->v = INTERPOLATE(v); \
    interpolateColor(pixel, sa, sb, t); \
} while (0)
#define CLIP_X(limit) do { \
    out->clipFlags |= (out->cameraVertex.x >= 0.0f ? \
        (out->cameraVertex.x > (limit) ? rwXHICLIP : 0) : rwXLOCLIP); \
} while (0)
#define CLIP_Y(limit) do { \
    out->clipFlags |= (out->cameraVertex.y >= 0.0f ? \
        (out->cameraVertex.y > (limit) ? rwYHICLIP : 0) : rwYLOCLIP); \
} while (0)

/* Clip a polygon in the index ring, recording the parent indices and weights. */
RwUInt32 _rwForAllEdgesWithRxInterpolant(RxCluster *cam, RxCluster *screen, RxCluster *interpolants,
    RxVertexIndex *indices, RwUInt32 *start, RwUInt32 *end, RwUInt32 mask, rxClipGenerator generate)
{
    RwUInt32 write = *end, stop = write, read = *start;
    RxVertexIndex next = indices[read], prev = indices[(write - 1) & RING_MASK];
    RxCamSpace3DVertex *a = CAM(prev), *b = CAM(next);
    RxScrSpace2DVertex *sa = SCREEN(prev), *sb = SCREEN(next);
    do {
        if (!(a->clipFlags & mask))
            PUSH_INDEX(prev);
        if ((a->clipFlags ^ b->clipFlags) & mask) {
            RxInterp *item = interpolants->currentData;
            RxVertexIndex index;
            RxCamSpace3DVertex *out;
            RxScrSpace2DVertex *pixel;
            index = cam->numUsed++;
            PUSH_INDEX(index);
            screen->numUsed++;
            out = CAM(index);
            pixel = SCREEN(index);
            if (a->clipFlags & mask) {
                item->interp = generate(out, a, b, pixel, sa, sb);
                item->originalVert = index;
                item->parentVert1 = prev;
                item->parentVert2 = next;
            } else {
                item->interp = generate(out, b, a, pixel, sb, sa);
                item->originalVert = index;
                item->parentVert1 = next;
                item->parentVert2 = prev;
            }
            interpolants->numUsed++;
            interpolants->currentData = (RwUInt8 *)interpolants->currentData + interpolants->stride;
        }
        read = (read + 1) & RING_MASK;
        prev = next;
        a = b;
        sa = sb;
        next = indices[read];
        b = CAM(next);
        sb = SCREEN(next);
    } while (read != stop);
    *start = read;
    *end = write;
    return (write - read) & RING_MASK;
}

/* Intersect the edge with the perspective ZLO plane. */
RwReal _rwGeneratePerspClippedVertexZLO(
    RxCamSpace3DVertex *out, RxCamSpace3DVertex *a, RxCamSpace3DVertex *b,
    RxScrSpace2DVertex *pixel, RxScrSpace2DVertex *sa, RxScrSpace2DVertex *sb)
{
    RwReal t = (gClipInfo.nearPlane - a->cameraVertex.z) /
               (b->cameraVertex.z - a->cameraVertex.z);
    out->cameraVertex.x = INTERPOLATE(cameraVertex.x);
    out->cameraVertex.y = INTERPOLATE(cameraVertex.y);
    out->cameraVertex.z = gClipInfo.nearPlane;
    INTERPOLATE_ATTRIBUTES();
    out->clipFlags = rwZLOCLIP;
    CLIP_Y(out->cameraVertex.z);
    CLIP_X(out->cameraVertex.z);
    return t;
}

/* Intersect the edge with the perspective ZHI plane. */
RwReal _rwGeneratePerspClippedVertexZHI(
    RxCamSpace3DVertex *out, RxCamSpace3DVertex *a, RxCamSpace3DVertex *b,
    RxScrSpace2DVertex *pixel, RxScrSpace2DVertex *sa, RxScrSpace2DVertex *sb)
{
    RwReal t = (gClipInfo.farPlane - a->cameraVertex.z) /
               (b->cameraVertex.z - a->cameraVertex.z);
    out->cameraVertex.x = INTERPOLATE(cameraVertex.x);
    out->cameraVertex.y = INTERPOLATE(cameraVertex.y);
    out->cameraVertex.z = gClipInfo.farPlane;
    INTERPOLATE_ATTRIBUTES();
    out->clipFlags = rwZHICLIP;
    CLIP_Y(out->cameraVertex.z);
    CLIP_X(out->cameraVertex.z);
    return t;
}

/* Intersect the edge with the perspective YLO plane. */
RwReal _rwGeneratePerspClippedVertexYLO(
    RxCamSpace3DVertex *out, RxCamSpace3DVertex *a, RxCamSpace3DVertex *b,
    RxScrSpace2DVertex *pixel, RxScrSpace2DVertex *sa, RxScrSpace2DVertex *sb)
{
    RwReal t = a->cameraVertex.y / (a->cameraVertex.y - b->cameraVertex.y);
    out->cameraVertex.x = INTERPOLATE(cameraVertex.x);
    out->cameraVertex.z = INTERPOLATE(cameraVertex.z);
    out->cameraVertex.y = 0.0f;
    INTERPOLATE_ATTRIBUTES();
    out->clipFlags = (a->clipFlags & ~(rwXCLIP | rwYCLIP)) | rwYLOCLIP;
    CLIP_X(out->cameraVertex.z);
    return t;
}

/* Intersect the edge with the perspective YHI plane. */
RwReal _rwGeneratePerspClippedVertexYHI(
    RxCamSpace3DVertex *out, RxCamSpace3DVertex *a, RxCamSpace3DVertex *b,
    RxScrSpace2DVertex *pixel, RxScrSpace2DVertex *sa, RxScrSpace2DVertex *sb)
{
    RwReal distance = a->cameraVertex.y - a->cameraVertex.z;
    RwReal t = distance / (distance - (b->cameraVertex.y - b->cameraVertex.z));
    out->cameraVertex.x = INTERPOLATE(cameraVertex.x);
    out->cameraVertex.z = INTERPOLATE(cameraVertex.z);
    out->cameraVertex.y = out->cameraVertex.z;
    INTERPOLATE_ATTRIBUTES();
    out->clipFlags = (a->clipFlags & ~(rwXCLIP | rwYCLIP)) | rwYHICLIP;
    CLIP_X(out->cameraVertex.z);
    return t;
}

/* Intersect the edge with the parallel ZLO plane. */
RwReal _rwGenerateParallelZLOClippedVertex(
    RxCamSpace3DVertex *out, RxCamSpace3DVertex *a, RxCamSpace3DVertex *b,
    RxScrSpace2DVertex *pixel, RxScrSpace2DVertex *sa, RxScrSpace2DVertex *sb)
{
    RwReal t = (gClipInfo.nearPlane - a->cameraVertex.z) /
               (b->cameraVertex.z - a->cameraVertex.z);
    out->cameraVertex.x = INTERPOLATE(cameraVertex.x);
    out->cameraVertex.y = INTERPOLATE(cameraVertex.y);
    out->cameraVertex.z = gClipInfo.nearPlane;
    INTERPOLATE_ATTRIBUTES();
    out->clipFlags = rwZLOCLIP;
    CLIP_Y(1.0f);
    CLIP_X(1.0f);
    return t;
}

/* Intersect the edge with the parallel ZHI plane. */
RwReal _rwGenerateParallelZHIClippedVertex(
    RxCamSpace3DVertex *out, RxCamSpace3DVertex *a, RxCamSpace3DVertex *b,
    RxScrSpace2DVertex *pixel, RxScrSpace2DVertex *sa, RxScrSpace2DVertex *sb)
{
    RwReal t = (gClipInfo.farPlane - a->cameraVertex.z) /
               (b->cameraVertex.z - a->cameraVertex.z);
    out->cameraVertex.x = INTERPOLATE(cameraVertex.x);
    out->cameraVertex.y = INTERPOLATE(cameraVertex.y);
    out->cameraVertex.z = gClipInfo.farPlane;
    INTERPOLATE_ATTRIBUTES();
    out->clipFlags = rwZHICLIP;
    CLIP_Y(1.0f);
    CLIP_X(1.0f);
    return t;
}

/* Intersect the edge with the parallel YLO plane. */
RwReal _rwGenerateParallelYLOClippedVertex(
    RxCamSpace3DVertex *out, RxCamSpace3DVertex *a, RxCamSpace3DVertex *b,
    RxScrSpace2DVertex *pixel, RxScrSpace2DVertex *sa, RxScrSpace2DVertex *sb)
{
    RwReal t = a->cameraVertex.y / (a->cameraVertex.y - b->cameraVertex.y);
    out->cameraVertex.x = INTERPOLATE(cameraVertex.x);
    out->cameraVertex.z = INTERPOLATE(cameraVertex.z);
    out->cameraVertex.y = 0.0f;
    INTERPOLATE_ATTRIBUTES();
    out->clipFlags = (a->clipFlags & ~(rwXCLIP | rwYCLIP)) | rwYLOCLIP;
    CLIP_X(1.0f);
    return t;
}

/* Intersect the edge with the parallel YHI plane. */
RwReal _rwGenerateParallelYHIClippedVertex(
    RxCamSpace3DVertex *out, RxCamSpace3DVertex *a, RxCamSpace3DVertex *b,
    RxScrSpace2DVertex *pixel, RxScrSpace2DVertex *sa, RxScrSpace2DVertex *sb)
{
    RwReal t = (1.0f - a->cameraVertex.y) / (b->cameraVertex.y - a->cameraVertex.y);
    out->cameraVertex.x = INTERPOLATE(cameraVertex.x);
    out->cameraVertex.z = INTERPOLATE(cameraVertex.z);
    out->cameraVertex.y = 1.0f;
    INTERPOLATE_ATTRIBUTES();
    out->clipFlags = (a->clipFlags & ~(rwXCLIP | rwYCLIP)) | rwYHICLIP;
    CLIP_X(1.0f);
    return t;
}

/* Clip a polygon in the index ring. */
RwUInt32 _rwForAllEdgesWithoutRxInterpolant(RxCluster *cam, RxCluster *screen, RxCluster *interpolants,
    RxVertexIndex *indices, RwUInt32 *start, RwUInt32 *end, RwUInt32 mask, rxClipGenerator generate)
{
    RwUInt32 write = *end, stop = write, read = *start;
    RxVertexIndex next = indices[read], prev = indices[(write - 1) & RING_MASK];
    RxCamSpace3DVertex *a = CAM(prev), *b = CAM(next);
    RxScrSpace2DVertex *sa = SCREEN(prev), *sb = SCREEN(next);
    do {
        if (!(a->clipFlags & mask))
            PUSH_INDEX(prev);
        if ((a->clipFlags ^ b->clipFlags) & mask) {
            RxVertexIndex index;
            RxCamSpace3DVertex *out;
            RxScrSpace2DVertex *pixel;
            index = cam->numUsed++;
            PUSH_INDEX(index);
            screen->numUsed++;
            out = CAM(index);
            pixel = SCREEN(index);
            if (a->clipFlags & mask) {
                generate(out, a, b, pixel, sa, sb);
            } else {
                generate(out, b, a, pixel, sb, sa);
            }
        }
        read = (read + 1) & RING_MASK;
        prev = next;
        a = b;
        sa = sb;
        next = indices[read];
        b = CAM(next);
        sb = SCREEN(next);
    } while (read != stop);
    *start = read;
    *end = write;
    return (write - read) & RING_MASK;
}

/* Select the polygon clipper appropriate to the available clusters. */
RwUInt32 _rwForAllEdges(RxCluster *cam, RxCluster *screen, RxCluster *interpolants,
    RxVertexIndex *indices, RwUInt32 *start, RwUInt32 *end, RwUInt32 mask, rxClipGenerator generate)
{
    return (interpolants ? _rwForAllEdgesWithRxInterpolant : _rwForAllEdgesWithoutRxInterpolant)
        (cam, screen, interpolants, indices, start, end, mask, generate);
}

/* Clip one line segment and append the surviving indices to the ring. */
RwUInt32 _rwForOneEdge(RxCluster *cam, RxCluster *screen, RxVertexIndex *indices,
    RwUInt32 *start, RwUInt32 *end, RwUInt32 mask, rxClipGenerator generate)
{
    RwUInt32 write = *end, initial = write;
    RxVertexIndex prev = indices[(*start + 1) & RING_MASK], next = indices[*start];
    RxCamSpace3DVertex *a = CAM(prev), *b = CAM(next);
    RxScrSpace2DVertex *sa = SCREEN(prev), *sb = SCREEN(next);
    if (!(a->clipFlags & mask))
        PUSH_INDEX(prev);
    if ((a->clipFlags ^ b->clipFlags) & mask) {
        RxVertexIndex index;
        RxCamSpace3DVertex *out;
        RxScrSpace2DVertex *pixel;
        index = cam->numUsed++;
        PUSH_INDEX(index);
        screen->numUsed++;
        out = CAM(index);
        pixel = SCREEN(index);
        if (a->clipFlags & mask)
            generate(out, a, b, pixel, sa, sb);
        else
            generate(out, b, a, pixel, sb, sa);
    }
    if (!(b->clipFlags & mask))
        PUSH_INDEX(next);
    *start = *end;
    *end = write;
    return (write - initial) & RING_MASK;
}

/* Intersect the edge with the perspective XLO plane. */
RwReal _rwGeneratePerspClippedVertexXLO(
    RxCamSpace3DVertex *out, RxCamSpace3DVertex *a, RxCamSpace3DVertex *b,
    RxScrSpace2DVertex *pixel, RxScrSpace2DVertex *sa, RxScrSpace2DVertex *sb)
{
    RwReal t = a->cameraVertex.x / (a->cameraVertex.x - b->cameraVertex.x);
    out->cameraVertex.y = INTERPOLATE(cameraVertex.y);
    out->cameraVertex.z = INTERPOLATE(cameraVertex.z);
    out->cameraVertex.x = 0.0f;
    INTERPOLATE_ATTRIBUTES();
    out->clipFlags = (a->clipFlags & ~(rwXCLIP)) | rwXLOCLIP;
    return t;
}

/* Intersect the edge with the perspective XHI plane. */
RwReal _rwGeneratePerspClippedVertexXHI(
    RxCamSpace3DVertex *out, RxCamSpace3DVertex *a, RxCamSpace3DVertex *b,
    RxScrSpace2DVertex *pixel, RxScrSpace2DVertex *sa, RxScrSpace2DVertex *sb)
{
    RwReal distance = a->cameraVertex.x - a->cameraVertex.z;
    RwReal t = distance / (distance - (b->cameraVertex.x - b->cameraVertex.z));
    out->cameraVertex.y = INTERPOLATE(cameraVertex.y);
    out->cameraVertex.z = INTERPOLATE(cameraVertex.z);
    out->cameraVertex.x = out->cameraVertex.z;
    INTERPOLATE_ATTRIBUTES();
    out->clipFlags = (a->clipFlags & ~(rwXCLIP)) | rwXHICLIP;
    return t;
}

/* Intersect the edge with the parallel XLO plane. */
RwReal _rwGenerateParallelXLOClippedVertex(
    RxCamSpace3DVertex *out, RxCamSpace3DVertex *a, RxCamSpace3DVertex *b,
    RxScrSpace2DVertex *pixel, RxScrSpace2DVertex *sa, RxScrSpace2DVertex *sb)
{
    RwReal t = a->cameraVertex.x / (a->cameraVertex.x - b->cameraVertex.x);
    out->cameraVertex.y = INTERPOLATE(cameraVertex.y);
    out->cameraVertex.z = INTERPOLATE(cameraVertex.z);
    out->cameraVertex.x = 0.0f;
    INTERPOLATE_ATTRIBUTES();
    out->clipFlags = (a->clipFlags & ~(rwXCLIP)) | rwXLOCLIP;
    return t;
}

/* Intersect the edge with the parallel XHI plane. */
RwReal _rwGenerateParallelXHIClippedVertex(
    RxCamSpace3DVertex *out, RxCamSpace3DVertex *a, RxCamSpace3DVertex *b,
    RxScrSpace2DVertex *pixel, RxScrSpace2DVertex *sa, RxScrSpace2DVertex *sb)
{
    RwReal t = (1.0f - a->cameraVertex.x) / (b->cameraVertex.x - a->cameraVertex.x);
    out->cameraVertex.y = INTERPOLATE(cameraVertex.y);
    out->cameraVertex.z = INTERPOLATE(cameraVertex.z);
    out->cameraVertex.x = 1.0f;
    INTERPOLATE_ATTRIBUTES();
    out->clipFlags = (a->clipFlags & ~(rwXCLIP)) | rwXHICLIP;
    return t;
}
