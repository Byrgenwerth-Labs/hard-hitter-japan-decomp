#include "rwprivate.h"

#define CHAIN_PACKET 0x88000501U
#define VIF_CYCLE 0x01000404U
#define VIF_MASK 0x0600800013000000ULL
#define VIF_UNPACK 0x7c008000U
#define VIF_VERTEX_MASK 0xc000c00020000000ULL
#define DMA_COUNT 0x10000000U
#define DMA_CALL 0x50000000U
#define DMA_END 0xf0000000U
#define GS_PRIM_MASK 0x7ff
#define GS_TEXTURE 0x10
#define CLIP_LIMIT 2047.93738f
enum {
    TRANS_FOG = 1, TRANS_PARALLEL = 8, GS_LINE = 1, GS_TRIANGLE = 5,
    LINE_WORDS = 8, TRI_WORDS = 12, BATCH_HEADER = 3, BATCH_SIZE = 16,
    MAX_PACKET = 1022, PACKET_OVERHEAD = 32, SCREEN_CENTER = 2048
};

RwUInt128 contCmd128, dma10Header128, dma1End128, dma1Header128, dma1Ret128;
SkyVector gifTag128;
RwUInt128 gifTagPrim128, maskCmd128;
SkyVector nullLightBlock[2];
RwUInt128 runCmd128, unmaskCmd128, zero128;
SkyVector skyClipVect1, skyClipVect2;
static RwUInt128 baseOffsetCmd128;
static SkyVector colScaleNoTexCmd128, colScaleTexCmd128;
static RwUInt128 prologHeader2D128, prologHeader3D128;
static SkyVector vu1DataFarClip, vu1DataNearClip, vu1DataOffset2D, vu1DataOffset3D;
static SkyVector vu1DataXYZScale, vu1DataXYZShift, xMaxYMax128;
static RwUInt32 maxCopyLinePacketSize, maxCopyTriPacketSize;

#define EIGHT(p) p, p, p, p, p, p, p, p
const RwUInt128 *skyVU1Transforms[32] = {
    EIGHT(vu1GenericPRS), EIGHT(vu1GenericPRL), EIGHT(vu1nullTrans), EIGHT(vu1nullTrans)
};

static RwBool open2DVU1Pkt(RwUInt32, RwUInt32, RwUInt32, RwUInt32,
                           const RwUInt128 *, const RwMatrix *);
static RwBool open3DVU1Pkt(RwUInt32, RwUInt32, RwUInt32, RwUInt32,
                           const RwUInt128 *, const RwMatrix *);
static const SkyDispatch dispatchModel2DNoFog = { open2DVU1Pkt, vu1nfim2dll, vu1nfim2dtl };
static const SkyDispatch dispatchModel2DFog = { open2DVU1Pkt, vu1im2dll, vu1im2dtl };
static const SkyDispatch dispatchModel3DPer = { open3DVU1Pkt, vu1nullTrans, vu1nullTrans };
static const SkyDispatch dispatchModel3DIso = { open3DVU1Pkt, vu1nullTrans, vu1nullTrans };

#define BATCHES(n) (((n) + BATCH_SIZE - 1) / BATCH_SIZE)
#define PACKET_WORDS(n, header, words) (BATCHES(n) * (header) + (words) * (n))
#define PAIR(lo, hi) ((RwUInt64)(lo) | ((RwUInt64)(hi) << 32))
#define SET_PRIM(prim) (gifTag128.words[1] = (gifTag128.words[1] & ~(GS_PRIM_MASK << 15)) | \
                        ((RwUInt32)((skyPrim_State | (prim)) & GS_PRIM_MASK) << 15))

/* Emit a matrix row with the Z component duplicated in W. */
static __inline__ void sendRow(const RwV3d *row)
{
    RwSplitBits x, y, z;
    x.nReal = row->x;
    y.nReal = row->y;
    z.nReal = row->z;
    SKY_EMIT(skyQword(PAIR(z.nUInt, z.nUInt), PAIR(x.nUInt, y.nUInt)));
}

/* Emit the transform and camera constants shared by the 3D paths. */
static __inline__ void sendTransform(const RwMatrix *matrix)
{
    sendRow(&matrix->right);
    sendRow(&matrix->up);
    sendRow(&matrix->at);
    sendRow(&matrix->pos);
    SKY_EMIT(vu1DataNearClip.q);
    SKY_EMIT(vu1DataFarClip.q);
    SKY_EMIT(xMaxYMax128.q);
    SKY_EMIT(vu1DataXYZScale.q);
    SKY_EMIT(vu1DataXYZShift.q);
    SKY_EMIT(vu1DataOffset3D.q);
}

/* Issue a DMA call when the requested microprogram changes. */
static __inline__ void uploadCode(const RwUInt128 *code)
{
    if (skyUploadedCode != code) {
        SKY_EMIT(skyQword(0, PAIR(DMA_CALL, (RwUInt32)code)));
        skyUploadedCode = code;
    }
}

/* Open a 2D drawing packet with the current offset, primitive and color scale. */
static RwBool open2DVU1Pkt(RwUInt32 header, RwUInt32 words, RwUInt32 count,
                           RwUInt32 prim, const RwUInt128 *code, const RwMatrix *matrix)
{
    RwUInt32 size = PACKET_WORDS(count, header, words) + 9;
    sweOpenLocalPkt(CHAIN_PACKET, size + ((skyUploadedCode != code) ? 13 : 12));
    if (!sweLocalPacket)
        return FALSE;
    SKY_EMIT(dma1Header128);
    SKY_EMIT(skyQword(VIF_MASK, VIF_CYCLE));
    SKY_EMIT(prologHeader2D128);
    SKY_EMIT(vu1DataOffset2D.q);
    SET_PRIM(prim);
    SKY_EMIT(gifTag128.q);
    if (skyPrim_State & GS_TEXTURE)
        SKY_EMIT(colScaleTexCmd128.q);
    else
        SKY_EMIT(colScaleNoTexCmd128.q);
    SKY_EMIT(dma1Header128);
    SKY_EMIT(baseOffsetCmd128);
    uploadCode(code);
    return TRUE;
}

/* Open a transformed packet with a matrix and a null light block. */
static RwBool open3DVU1Pkt(RwUInt32 header, RwUInt32 words, RwUInt32 count,
                           RwUInt32 prim, const RwUInt128 *code, const RwMatrix *matrix)
{
    RwUInt32 size = PACKET_WORDS(count, header, words) + 21;
    sweOpenLocalPkt(CHAIN_PACKET, size + ((skyUploadedCode != code) ? 13 : 12));
    if (!sweLocalPacket)
        return FALSE;
    SKY_EMIT(dma1Header128);
    SKY_EMIT(skyQword(VIF_MASK, VIF_CYCLE));
    SKY_EMIT(prologHeader3D128);
    sendTransform(matrix);
    SET_PRIM(prim);
    SKY_EMIT(gifTag128.q);
    if (skyPrim_State & GS_TEXTURE)
        SKY_EMIT(colScaleTexCmd128.q);
    else
        SKY_EMIT(colScaleNoTexCmd128.q);
    SKY_EMIT(zero128);
    SKY_EMIT(dma1Header128);
    SKY_EMIT(baseOffsetCmd128);
    SKY_EMIT(nullLightBlock[0].q);
    SKY_EMIT(nullLightBlock[1].q);
    uploadCode(code);
    return TRUE;
}

/* Submit a matrix, lighting data and optional VU1 microprogram. */
RwBool openVU1SetupPkt(RwUInt32 prim, const RwUInt128 *code, const RwMatrix *matrix,
                       const RwUInt128 *lights, RwUInt32 count)
{
    sweFinaliseOpenLocalPkt(CHAIN_PACKET, count + (skyUploadedCode != code && code ? 20 : 19));
    if (!sweLocalPacket)
        return FALSE;
    SKY_EMIT(skyQword(PAIR(VIF_CYCLE, 0x6c0d03f0), DMA_COUNT | 13));
    sendTransform(matrix);
    SET_PRIM(prim);
    gifTagPrim128 = gifTag128.q;
    SKY_EMIT(gifTagPrim128);
    SKY_EMIT(zero128);
    SKY_EMIT(zero128);
    SKY_EMIT(dma1Header128);
    SKY_EMIT(baseOffsetCmd128);
    while (count--)
        SKY_EMIT(*lights++);
    if (code)
        uploadCode(code);
    SKY_EMIT(skyQword(0, DMA_END));
    sweFinaliseOpenLocalPkt(1, 0);
    return TRUE;
}

/* Pad and terminate a VU1 packet, restoring the VIF mask. */
static void closeAndDispatchVU1Packet(void)
{
    SKY_EMIT(dma10Header128);
    SKY_EMIT(zero128);
    SKY_EMIT(zero128);
    SKY_EMIT(zero128);
    SKY_EMIT(zero128);
    SKY_EMIT(zero128);
    SKY_EMIT(zero128);
    SKY_EMIT(zero128);
    SKY_EMIT(zero128);
    SKY_EMIT(zero128);
    SKY_EMIT((RwUInt128)0x11000000);
    SKY_EMIT(dma1End128);
    SKY_EMIT(unmaskCmd128);
    sweCloseLocalPkt();
}

/* Initialize VIF commands, GS constants and limits for copied primitives. */
static void initVu1DispatchStuff(void)
{
    prologHeader3D128 = skyQword(PAIR(0x06008000, 0x6c0d03f0), DMA_COUNT | 13);
    prologHeader2D128 = skyQword(PAIR(0x06008000, 0x6c0303f9), DMA_COUNT | 3);
    zero128 = skyQword(0, 0);
    xMaxYMax128.f[0] = skyVideoMode->width / (CLIP_LIMIT - (skyVideoMode->width >> 1));
    xMaxYMax128.f[1] = skyVideoMode->height / (CLIP_LIMIT - (skyVideoMode->height >> 1));
    gifTag128.q = skyQword(0x412, 0x3000400000000001ULL);
    dma1End128 = skyQword(0, DMA_END | 1);
    dma1Ret128 = skyQword(0, 0x60000001);
    dma1Header128 = skyQword(0, DMA_COUNT | 1);
    dma10Header128 = skyQword(0, DMA_COUNT | 10);
    runCmd128 = skyQword(0, 0x1500000011000000ULL);
    contCmd128 = skyQword(0, 0x1700000010000000ULL);
    baseOffsetCmd128 = skyQword(0, 0x020001e103000000ULL);
    colScaleNoTexCmd128.f[0] = colScaleNoTexCmd128.f[1] =
        colScaleNoTexCmd128.f[2] = 1.00003922f;
    colScaleNoTexCmd128.f[3] = 0.502000034f;
    colScaleTexCmd128.f[0] = colScaleTexCmd128.f[1] =
        colScaleTexCmd128.f[2] = colScaleTexCmd128.f[3] = 0.502000034f;
    maxCopyTriPacketSize = 0;
    do {
        maxCopyTriPacketSize++;
    } while (PACKET_WORDS(maxCopyTriPacketSize, BATCH_HEADER, TRI_WORDS) +
             PACKET_OVERHEAD < MAX_PACKET);
    maxCopyTriPacketSize--;
    maxCopyLinePacketSize = 0;
    do {
        maxCopyLinePacketSize++;
    } while (PACKET_WORDS(maxCopyLinePacketSize, BATCH_HEADER, TRI_WORDS) +
             PACKET_OVERHEAD < MAX_PACKET);
    maxCopyLinePacketSize--;
    maskCmd128 = skyQword(VIF_MASK, 0x1300000013000000ULL);
    unmaskCmd128 = skyQword(0x0600000000000000ULL, 0x11000000);
    nullLightBlock[0].q = skyQword(PAIR(VIF_CYCLE, 0x6c0103d4), DMA_COUNT | 1);
    nullLightBlock[1].words[0] = nullLightBlock[1].words[1] =
        nullLightBlock[1].words[2] = nullLightBlock[1].words[3] = 0;
    SyncDCache(nullLightBlock, (RwUInt8 *)(nullLightBlock + 2) + 127);
}

/* Determine how many primitives fit in the next packet and open it. */
static __inline__ RwUInt32 openCopy(const SkyDispatch *model, const RwMatrix *matrix,
                                   RwUInt32 count, RwUInt32 limit, RwUInt32 words,
                                   RwUInt32 prim, const RwUInt128 *code)
{
    if (count) {
        RwUInt32 n = limit < count ? limit : count;
        if (model->open(BATCH_HEADER, words, n, prim, code, matrix))
            return n;
    }
    return 0;
}

#define OPEN_LINES(n) openCopy(model, matrix, n, maxCopyLinePacketSize, LINE_WORDS, \
                               GS_LINE, model->lineCode)
#define OPEN_TRIS(n) openCopy(model, matrix, n, maxCopyTriPacketSize, TRI_WORDS, \
                              GS_TRIANGLE, model->triCode)

/* Set the DMA count and the VIF unpack length for a batch of vertices. */
static __inline__ void startBatch(RwUInt32 count, RwUInt32 words)
{
    RwUInt32 size = count * words;
    SKY_EMIT_PAIR(PAIR(0x04000000 | count, VIF_CYCLE), DMA_COUNT | ((RwUInt64)size + 2));
    SKY_EMIT_PAIR(PAIR(0, VIF_UNPACK | (size << 16)), VIF_VERTEX_MASK);
}

#define COPY_VERTEX(v) do {                                                 \
    SKY_EMIT((v)->u.qWords[0]);                                          \
    SKY_EMIT((v)->u.qWords[1]);                                          \
    SKY_EMIT((v)->u.qWords[2]);                                          \
    SKY_EMIT((v)->u.qWords[3]);                                          \
} while (0)

/* Send the two supplied vertices as a line. */
static void addCopyVU1Line(const SkyDispatch *model, const RwMatrix *matrix,
                           const RwIm2DVertex *v0, const RwIm2DVertex *v1)
{
    if (OPEN_LINES(1)) {
        startBatch(1, LINE_WORDS);
        COPY_VERTEX(v0);
        COPY_VERTEX(v1);
        SKY_EMIT(runCmd128);
        closeAndDispatchVU1Packet();
        _sweFlush();
    }
}

/* Send the three supplied vertices as a triangle. */
static void addCopyVU1Triangle(const SkyDispatch *model, const RwMatrix *matrix,
                               const RwIm2DVertex *v0, const RwIm2DVertex *v1,
                               const RwIm2DVertex *v2)
{
    if (OPEN_TRIS(1)) {
        startBatch(1, TRI_WORDS);
        COPY_VERTEX(v0);
        COPY_VERTEX(v1);
        COPY_VERTEX(v2);
        SKY_EMIT(runCmd128);
        closeAndDispatchVU1Packet();
        _sweFlush();
    }
}

#define COPY_PRIMITIVES(openPacket, words, copy) {                       \
    RwUInt32 packet;                                                     \
    while ((packet = openPacket(remaining)) != 0) {                      \
        RwUInt128 command = runCmd128;                                   \
        remaining -= packet;                                             \
        do {                                                             \
            RwUInt32 batch = packet < BATCH_SIZE ? packet : BATCH_SIZE;  \
            packet -= batch;                                             \
            startBatch(batch, words);                                    \
            while (batch--) {                                            \
                copy;                                                    \
            }                                                            \
            SKY_EMIT(command);                                           \
            command = contCmd128;                                        \
        } while (packet);                                                \
        closeAndDispatchVU1Packet();                                     \
        _sweFlush();                                                     \
    }                                                                    \
}

#define COPY_LINE(a, b) {                                                \
    const RwIm2DVertex *v0 = (a);                                        \
    const RwIm2DVertex *v1 = (b);                                        \
    COPY_VERTEX(v0);                                                     \
    COPY_VERTEX(v1);                                                     \
}
#define COPY_TRI(a, b, c) {                                              \
    const RwIm2DVertex *v0 = (a);                                        \
    const RwIm2DVertex *v1 = (b);                                        \
    const RwIm2DVertex *v2 = (c);                                        \
    COPY_VERTEX(v0);                                                     \
    COPY_VERTEX(v1);                                                     \
    COPY_VERTEX(v2);                                                     \
}

/* Batch independent lines. */
static void addCopyVU1PrimLineList(const SkyDispatch *model, const RwMatrix *matrix,
    const RwIm2DVertex *vertices, RwUInt32 count)
{
    RwUInt32 remaining = count / 2;
    COPY_PRIMITIVES(OPEN_LINES, LINE_WORDS,
        COPY_LINE(&vertices[0], &vertices[1]);
        vertices += 2);
}

/* Batch connected lines. */
static void addCopyVU1PrimPolyLine(const SkyDispatch *model, const RwMatrix *matrix,
    const RwIm2DVertex *vertices, RwUInt32 count)
{
    RwUInt32 remaining = count - 1;
    COPY_PRIMITIVES(OPEN_LINES, LINE_WORDS,
        COPY_LINE(&vertices[0], &vertices[1]);
        vertices += 1);
}

/* Batch independent triangles. */
static void addCopyVU1PrimTriList(const SkyDispatch *model, const RwMatrix *matrix,
    const RwIm2DVertex *vertices, RwUInt32 count)
{
    RwUInt32 remaining = count / 3;
    COPY_PRIMITIVES(OPEN_TRIS, TRI_WORDS,
        COPY_TRI(&vertices[0], &vertices[1], &vertices[2]);
        vertices += 3);
}

/* Batch strip triangles with alternating winding. */
static void addCopyVU1PrimTriStrip(const SkyDispatch *model, const RwMatrix *matrix,
    const RwIm2DVertex *vertices, RwUInt32 count)
{
    RwUInt32 remaining = count > 2 ? count - 2 : 0;
    RwUInt32 side = 1;
    COPY_PRIMITIVES(OPEN_TRIS, TRI_WORDS,
        COPY_TRI(&vertices[0], &vertices[side], &vertices[side ^ 3]);
        side ^= 3;
        vertices += 1);
}

/* Batch fan triangles around the first vertex. */
static void addCopyVU1PrimTriFan(const SkyDispatch *model, const RwMatrix *matrix,
    const RwIm2DVertex *vertices, RwUInt32 count)
{
    RwUInt32 remaining = count > 2 ? count - 2 : 0;
    const RwIm2DVertex *center = &vertices[0];
    COPY_PRIMITIVES(OPEN_TRIS, TRI_WORDS,
        COPY_TRI(center, &vertices[1], &vertices[2]);
        vertices += 1);
}

/* Batch indexed independent lines. */
static void addCopyVU1IndPrimLineList(const SkyDispatch *model, const RwMatrix *matrix,
    const RwIm2DVertex *vertices, const RwImVertexIndex *indices, RwUInt32 count)
{
    RwUInt32 remaining = count / 2;
    COPY_PRIMITIVES(OPEN_LINES, LINE_WORDS,
        COPY_LINE(&vertices[indices[0]], &vertices[indices[1]]);
        indices += 2);
}

/* Batch indexed connected lines. */
static void addCopyVU1IndPrimPolyLine(const SkyDispatch *model, const RwMatrix *matrix,
    const RwIm2DVertex *vertices, const RwImVertexIndex *indices, RwUInt32 count)
{
    RwUInt32 remaining = count - 1;
    COPY_PRIMITIVES(OPEN_LINES, LINE_WORDS,
        COPY_LINE(&vertices[indices[0]], &vertices[indices[1]]);
        indices += 1);
}

/* Batch indexed independent triangles. */
static void addCopyVU1IndPrimTriList(const SkyDispatch *model, const RwMatrix *matrix,
    const RwIm2DVertex *vertices, const RwImVertexIndex *indices, RwUInt32 count)
{
    RwUInt32 remaining = count / 3;
    COPY_PRIMITIVES(OPEN_TRIS, TRI_WORDS,
        COPY_TRI(&vertices[indices[0]], &vertices[indices[1]], &vertices[indices[2]]);
        indices += 3);
}

/* Batch indexed strip triangles with alternating winding. */
static void addCopyVU1IndPrimTriStrip(const SkyDispatch *model, const RwMatrix *matrix,
    const RwIm2DVertex *vertices, const RwImVertexIndex *indices, RwUInt32 count)
{
    RwUInt32 remaining = count > 2 ? count - 2 : 0;
    RwUInt32 side = 1;
    COPY_PRIMITIVES(OPEN_TRIS, TRI_WORDS,
        COPY_TRI(&vertices[indices[0]], &vertices[indices[side]], &vertices[indices[side ^ 3]]);
        side ^= 3;
        indices += 1);
}

/* Batch indexed fan triangles around the first vertex. */
static void addCopyVU1IndPrimTriFan(const SkyDispatch *model, const RwMatrix *matrix,
    const RwIm2DVertex *vertices, const RwImVertexIndex *indices, RwUInt32 count)
{
    RwUInt32 remaining = count > 2 ? count - 2 : 0;
    const RwIm2DVertex *center = &vertices[indices[0]];
    COPY_PRIMITIVES(OPEN_TRIS, TRI_WORDS,
        COPY_TRI(center, &vertices[indices[1]], &vertices[indices[2]]);
        indices += 1);
}

/* Derive viewport offsets, fog coefficients and clip vectors for a camera. */
void _rwSkyPipeSetupForCamera(RwCamera *camera)
{
    RwRaster *raster = camera->frameBuffer;
    RwReal x, y, invRange;
    RwInt32 offsetX, offsetY;

    vu1DataNearClip.f[0] = vu1DataNearClip.f[1] =
        vu1DataNearClip.f[2] = vu1DataNearClip.f[3] = camera->nearPlane;
    vu1DataFarClip.f[0] = vu1DataFarClip.f[1] =
        vu1DataFarClip.f[2] = vu1DataFarClip.f[3] = camera->farPlane;
    vu1DataXYZScale.f[0] = raster->width;
    vu1DataXYZScale.f[1] = raster->height;
    vu1DataXYZScale.f[2] = camera->zScale;
    vu1DataXYZScale.f[3] = 0.0f;
    vu1DataXYZShift.f[0] = raster->nOffsetX;
    vu1DataXYZShift.f[1] = raster->nOffsetY;
    vu1DataXYZShift.f[2] = camera->zShift;
    vu1DataXYZShift.f[3] = 0.0f;
    offsetX = raster->nOffsetX - (raster->parent->width / 2 - SCREEN_CENTER);
    offsetY = raster->nOffsetY - (raster->parent->height / 2 - SCREEN_CENTER);
    vu1DataOffset3D.f[0] = offsetX + raster->width / 2;
    vu1DataOffset3D.f[1] = offsetY + raster->height / 2;
    vu1DataOffset3D.f[2] = vu1DataOffset3D.f[3] = 0.0f;
    vu1DataOffset2D.f[0] = offsetX;
    vu1DataOffset2D.f[1] = offsetY;
    vu1DataOffset2D.f[2] = vu1DataOffset2D.f[3] = 0.0f;
    if (useFarClip) {
        xMaxYMax128.f[3] = camera->farPlane;
        xMaxYMax128.f[2] = 255.0f / (camera->farPlane - camera->fogPlane);
    } else {
        xMaxYMax128.f[3] = farFogPlane;
        xMaxYMax128.f[2] = 255.0f / (farFogPlane - camera->fogPlane);
    }
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
    x = CLIP_LIMIT - (skyVideoMode->width >> 1);
    y = CLIP_LIMIT - (skyVideoMode->height >> 1);
    invRange = 1.0f / (camera->farPlane - camera->nearPlane);
    skyClipVect1.f[0] = x;
    skyClipVect1.f[1] = 1.0f / x;
    skyClipVect1.f[3] = camera->farPlane;
    skyClipVect2.f[0] = y;
    skyClipVect2.f[1] = 1.0f / y;
    skyClipVect2.f[3] = camera->nearPlane;
    if (camera->projectionType == rwPERSPECTIVE) {
        skyClipVect1.f[2] = -2.0f * camera->nearPlane * camera->farPlane * invRange;
        skyClipVect2.f[2] = (camera->farPlane + camera->nearPlane) * invRange;
        skyTransType &= ~TRANS_PARALLEL;
    } else {
        skyClipVect2.f[2] = 2.0f * invRange;
        skyClipVect1.f[2] = (camera->farPlane + camera->nearPlane) * -invRange;
        skyTransType |= TRANS_PARALLEL;
    }
}

static RwBool SkyIm2DRenderLine(RwIm2DVertex *, RwInt32, RwInt32, RwInt32);
static RwBool SkyIm2DRenderTriangle(RwIm2DVertex *, RwInt32, RwInt32, RwInt32, RwInt32);
static RwBool SkyIm2DRenderPrimitive(RwPrimitiveType, RwIm2DVertex *, RwInt32);
static RwBool SkyIm2DRenderIndexedPrimitive(RwPrimitiveType, RwIm2DVertex *, RwInt32,
                                           RwImVertexIndex *, RwInt32);

/* Install the immediate-mode callbacks and prepare their VU1 packet constants. */
void _rwSkyOverloadPipelines(void)
{
    ourGlobals.dOpenDevice.fpIm2DRenderLine = SkyIm2DRenderLine;
    ourGlobals.dOpenDevice.fpIm2DRenderTriangle = SkyIm2DRenderTriangle;
    ourGlobals.dOpenDevice.fpIm2DRenderPrimitive = SkyIm2DRenderPrimitive;
    ourGlobals.dOpenDevice.fpIm2DRenderIndexedPrimitive = SkyIm2DRenderIndexedPrimitive;
    initVu1DispatchStuff();
}

/* The corresponding shutdown hook has no work in this build. */
void _rwSkyUnOverloadPipelines(void)
{
}

#define MODEL_2D ((skyTransType & TRANS_FOG) ? &dispatchModel2DFog : &dispatchModel2DNoFog)

/* Draw a line using two vertices from the supplied array. */
static RwBool SkyIm2DRenderLine(RwIm2DVertex *vertices, RwInt32 count, RwInt32 a, RwInt32 b)
{
    const SkyDispatch *model = MODEL_2D;
    addCopyVU1Line(model, NULL, &vertices[a], &vertices[b]);
    return TRUE;
}

/* Draw one triangle from three vertex positions. */
static RwBool SkyIm2DRenderTriangle(RwIm2DVertex *vertices, RwInt32 count,
                                   RwInt32 a, RwInt32 b, RwInt32 c)
{
    const SkyDispatch *model = MODEL_2D;
    addCopyVU1Triangle(model, NULL, &vertices[a], &vertices[b], &vertices[c]);
    return TRUE;
}

/* Dispatch supported 2D primitive arrays by primitive type. */
static RwBool SkyIm2DRenderPrimitive(RwPrimitiveType type, RwIm2DVertex *vertices, RwInt32 count)
{
    static SkyPrimFn SkyAddCopyVU1PrimFuncArray[] = {
        NULL, addCopyVU1PrimLineList, addCopyVU1PrimPolyLine,
        addCopyVU1PrimTriList, addCopyVU1PrimTriStrip, addCopyVU1PrimTriFan
    };
    const SkyDispatch *model = MODEL_2D;
    if (type >= rwPRIMTYPELINELIST && type <= rwPRIMTYPETRIFAN)
        SkyAddCopyVU1PrimFuncArray[type](model, NULL, vertices, count);
    return TRUE;
}

/* Dispatch indexed 2D primitive arrays by primitive type. */
static RwBool SkyIm2DRenderIndexedPrimitive(RwPrimitiveType type, RwIm2DVertex *vertices,
                                           RwInt32 count, RwImVertexIndex *indices,
                                           RwInt32 numIndices)
{
    static SkyIndexedFn SkyAddCopyVU1IndPrimFuncArray[] = {
        NULL, addCopyVU1IndPrimLineList, addCopyVU1IndPrimPolyLine,
        addCopyVU1IndPrimTriList, addCopyVU1IndPrimTriStrip, addCopyVU1IndPrimTriFan
    };
    const SkyDispatch *model = MODEL_2D;
    if (type >= rwPRIMTYPELINELIST && type <= rwPRIMTYPETRIFAN)
        SkyAddCopyVU1IndPrimFuncArray[type](model, NULL, vertices, indices, numIndices);
    return TRUE;
}
