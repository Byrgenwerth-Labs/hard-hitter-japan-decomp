#ifndef RWPRIVATE_H
#define RWPRIVATE_H

#include "rwsdk.h"

/* Private type, field and macro names are ours. External names come from the ELF. */
#define NULL ((void *)0)
#define TRUE 1
#define FALSE 0
#define RX_CLUSTER_EXTERNAL 2
#define RX_NO_SLOT (-1)

extern RwUInt8 ourGlobals[16384];
extern RwModuleInfo rxImmediModule;
extern rwImmediGlobals *gRwIm3DGlobals;
extern RwInt32 rxPipelineGlobalsOffset;
extern RxExecutionContext gExecCtx;

#define ENGINE ((RwGlobals *)ourGlobals)
#define CAMERA ((RwCamera *)ENGINE->curCamera)
#define IM3D ((rwImmediGlobals *)(ourGlobals + rxImmediModule.globalsOffset))
#define PIPE_GLOBALS ((rwPipeGlobals *)(ourGlobals + rxPipelineGlobalsOffset))

void *memset(void *, int, unsigned int);
RwInt32 _rwerror(RwInt32 code, ...);
RwError *RwErrorSet(RwError *error);
#define CORE_ERROR(args) do {                 \
    RwError error;                            \
    error.pluginID = rwID_COREPLUGIN;         \
    error.errorCode = _rwerror args;          \
    RwErrorSet(&error);                       \
} while (0)

RwBool _rxPipelineOpen(void);
RwBool _rxPipelineClose(void);
RxPipeline *RxPipelineCreate(void);
RxLockedPipe *RxPipelineLock(RxPipeline *pipe);
RxLockedPipe *RxLockedPipeAddFragment(RxLockedPipe *pipe, RwUInt32 *first,
                                      RxNodeDefinition *firstNode, ...);
RxPipelineNode *RxPipelineFindNodeByName(RxPipeline *pipe, const RwChar *name,
                                         RxPipelineNode *start, RwInt32 *index);
RxNodeOutput RxPipelineNodeFindOutputByName(RxPipelineNode *node, const RwChar *name);
RxNodeInput RxPipelineNodeFindInput(RxPipelineNode *node);
RxLockedPipe *RxLockedPipeAddPath(RxLockedPipe *pipe, RxNodeOutput output, RxNodeInput input);
RxPipeline *RxLockedPipeUnlock(RxLockedPipe *pipe);
void _rxPipelineDestroy(RxPipeline *pipe);
RxPipeline *RxPipelineExecute(RxPipeline *pipe, void *data, RwBool resetHeap);
RxHeap *RxHeapGetGlobalHeap(void);
void *RxHeapAlloc(RxHeap *heap, RwUInt32 size);
void RxHeapFree(RxHeap *heap, void *data);

RwBool rwIm3DCreatePlatformTransformPipeline(RxPipeline **pipe);
RwBool rwIm3DCreatePlatformRenderPipelines(rwIm3DRenderPipelines *pipes);
void rwIm3DDestroyPlatformTransformPipeline(RxPipeline **pipe);
void rwIm3DDestroyPlatformRenderPipelines(rwIm3DRenderPipelines *pipes);

RxNodeDefinition *RxNodeDefinitionGetImmInstance(void);
RxNodeDefinition *RxNodeDefinitionGetTransform(void);
RxNodeDefinition *RxNodeDefinitionGetImmStash(void);
RxNodeDefinition *RxNodeDefinitionGetImmRenderSetup(void);
RxNodeDefinition *RxNodeDefinitionGetImmMangleLineIndices(void);
RxNodeDefinition *RxNodeDefinitionGetImmMangleTriangleIndices(void);
RxNodeDefinition *RxNodeDefinitionGetCullTriangle(void);
RxNodeDefinition *RxNodeDefinitionGetClipLine(void);
RxNodeDefinition *RxNodeDefinitionGetClipTriangle(void);
RxNodeDefinition *RxNodeDefinitionGetSubmitLine(void);
RxNodeDefinition *RxNodeDefinitionGetSubmitTriangle(void);

extern RxClusterDefinition RxClObjSpace3DVertices, RxClCamSpace3DVertices;
extern RxClusterDefinition RxClScrSpace2DVertices, RxClIndices, RxClInterpolants;
extern RxClusterDefinition RxClMeshState, RxClRenderState;
RwBool RwIm2DRenderIndexedPrimitive(RwPrimitiveType type, RwIm2DVertex *vertices, RwInt32 numVertices,
                                    RwImVertexIndex *indices, RwInt32 numIndices);
RxPacket *RxPacketCreate(RxPipelineNode *node);
void _rxPacketDestroy(RxPacket *packet);
RxPipelineNode *_rxEmbeddedPacketBetweenNodes(RxPipeline *pipe, RxPipelineNode *node, RwUInt32 output);
RxCluster *RxClusterLockWrite(RxPacket *packet, RwUInt32 index, RxPipelineNode *node);
RxCluster *RxClusterInitializeData(RxCluster *cluster, RwUInt32 count, RwUInt32 stride);
RxCluster *RxClusterSetData(RxCluster *cluster, void *data, RwUInt32 stride, RwUInt32 count);
RxCluster *RxClusterSetExternalData(RxCluster *cluster, void *data, RwUInt32 stride, RwUInt32 count);
RxRenderStateVector *RxRenderStateVectorCreate(RwBool current);
void RxRenderStateVectorDestroy(RxRenderStateVector *state);
RwReal RwIm2DGetNearScreenZ(void);
RwReal RwIm2DGetFarScreenZ(void);

typedef struct rwClipInfo {
    RwReal zScale, zShift, nearPlane, farPlane;
    RwReal width, height, offsetX, offsetY;
    RwReal nearZ, farZ;
} rwClipInfo;
extern rwClipInfo gClipInfo;

/* Positions in the perspective and parallel clip generator tables. */
#define GEN_ZLO 0
#define GEN_ZHI 1
#define GEN_YLO 2
#define GEN_YHI 3
#define GEN_XLO 4
#define GEN_XHI 5
#define CLIP_PLANES 6

#define CLIP_RING_SIZE 16
#define CLIP_NEXT(i) (((i) + 1) & (CLIP_RING_SIZE - 1))
#define CLIP_EXTRA_VERTS 12
#define CLIP_EXTRA_INDICES 24
typedef RwReal rwClipGenerator(RxCamSpace3DVertex *out, RxCamSpace3DVertex *a, RxCamSpace3DVertex *b,
                               RxScrSpace2DVertex *screen, RxScrSpace2DVertex *sa, RxScrSpace2DVertex *sb);
extern rwClipGenerator _rwGeneratePerspClippedVertexZLO;
extern rwClipGenerator _rwGeneratePerspClippedVertexZHI;
extern rwClipGenerator _rwGeneratePerspClippedVertexYLO;
extern rwClipGenerator _rwGeneratePerspClippedVertexYHI;
extern rwClipGenerator _rwGeneratePerspClippedVertexXLO;
extern rwClipGenerator _rwGeneratePerspClippedVertexXHI;
extern rwClipGenerator _rwGenerateParallelZLOClippedVertex;
extern rwClipGenerator _rwGenerateParallelZHIClippedVertex;
extern rwClipGenerator _rwGenerateParallelYLOClippedVertex;
extern rwClipGenerator _rwGenerateParallelYHIClippedVertex;
extern rwClipGenerator _rwGenerateParallelXLOClippedVertex;
extern rwClipGenerator _rwGenerateParallelXHIClippedVertex;
RxCluster *RxClusterResizeData(RxCluster *cluster, RwUInt32 count);
RwInt32 _rwForOneEdge(RxCluster *camera, RxCluster *screen, RxVertexIndex *ring,
                      RwInt32 *start, RwInt32 *end, RwClipFlag plane, rwClipGenerator *generate);
RwInt32 _rwForAllEdges(RxCluster *camera, RxCluster *screen, RxCluster *interpolants,
                       RxVertexIndex *ring, RwInt32 *start, RwInt32 *end,
                       RwClipFlag plane, rwClipGenerator *generate);

/* Take the pending packet for the node now executing. */
static __inline__ RxPacket *receivePacket(void)
{
    RxPipeline *pipe = gExecCtx.pipeline;
    if (pipe->embeddedPacketState == rxPKST_PENDING)
    {
        pipe->embeddedPacketState = rxPKST_INUSE;
        return pipe->embeddedPacket;
    }
    return NULL;
}

#define CLUSTER_AT(cluster, index) \
    ((RwUInt8 *)(cluster)->data + (cluster)->stride * (index))

#define RESET_CURSOR(cluster) ((cluster)->currentData = (cluster)->data)

#define CAM_AT(cluster, index) ((RxCamSpace3DVertex *)CLUSTER_AT(cluster, index))
#define SCR_AT(cluster, index) ((RxScrSpace2DVertex *)CLUSTER_AT(cluster, index))

/* Set up the projection constants for the clipping nodes. */
static __inline__ void setClipInfo(RwCamera *camera, RwRaster *raster)
{
    gClipInfo.zScale = camera->zScale;
    gClipInfo.zShift = camera->zShift;
    gClipInfo.width = RwRasterGetWidth(raster);
    gClipInfo.height = RwRasterGetHeight(raster);
    gClipInfo.offsetX = raster->nOffsetX;
    gClipInfo.offsetY = raster->nOffsetY;
    gClipInfo.nearPlane = camera->nearPlane;
    gClipInfo.farPlane = camera->farPlane;
    gClipInfo.nearZ = RwIm2DGetNearScreenZ();
    gClipInfo.farZ = RwIm2DGetFarScreenZ();
}

/* Project a new boundary vertex, snapping the clipped coordinate to the viewport. */
static __inline__ void projectClipped(RxCamSpace3DVertex *cam, RxScrSpace2DVertex *screen,
                                      RwBool perspective)
{
    RwSky2DVertexFields *out = &screen->u.els;
    RwReal x = cam->cameraVertex.x, y = cam->cameraVertex.y, z = cam->cameraVertex.z;
    RwReal recipZ = perspective ? 1.0f / z : 1.0f;
    RwInt32 flags = cam->clipFlags;

    out->camVertex_z = z;
    out->recipZ = recipZ;
    if ((flags & rwXCLIP) == rwXLOCLIP)
        out->scrVertex.x = gClipInfo.offsetX;
    else if ((flags & rwXCLIP) == rwXHICLIP)
        out->scrVertex.x = gClipInfo.width + gClipInfo.offsetX;
    else
    {
        x = gClipInfo.width * x;
        if (perspective)
            x *= recipZ;
        out->scrVertex.x = x + gClipInfo.offsetX;
    }

    if ((flags & (rwYCLIP | rwXCLIP)) == rwYLOCLIP)
        out->scrVertex.y = gClipInfo.offsetY;
    else if ((flags & (rwYCLIP | rwXCLIP)) == rwYHICLIP)
        out->scrVertex.y = gClipInfo.height + gClipInfo.offsetY;
    else
    {
        y = gClipInfo.height * y;
        if (perspective)
            y *= recipZ;
        out->scrVertex.y = y + gClipInfo.offsetY;
    }

    if ((flags & rwCLIPMASK) == rwZLOCLIP)
        out->scrVertex.z = gClipInfo.nearZ;
    else if ((flags & rwCLIPMASK) == rwZHICLIP)
        out->scrVertex.z = gClipInfo.farZ;
    else
        out->scrVertex.z = gClipInfo.zScale * (perspective ? recipZ : z) + gClipInfo.zShift;
    out->u = cam->u;
    out->v = cam->v;
}

/* Reset the read cursor for a mapped input. */
static __inline__ RxCluster *readCluster(RxPacket *packet, RwUInt32 input)
{
    RwInt32 slot = packet->inputToClusterSlot[input];
    if (slot != RX_NO_SLOT)
    {
        RESET_CURSOR(&packet->clusters[slot]);
        return &packet->clusters[slot];
    }
    return NULL;
}

/* Run the next node and reclaim a packet left in the pipeline. */
#define dispatchPacket(node, output) do { \
    RxPipeline *pipe = gExecCtx.pipeline; \
    if (gExecCtx.exitCode) \
    { \
        RxPipelineNode *next = _rxEmbeddedPacketBetweenNodes(pipe, node, output); \
        if (next && !next->nodeDef->nodeMethods.nodeBody(next, &gExecCtx.params)) \
            gExecCtx.exitCode = FALSE; \
    } \
    if (pipe->embeddedPacketState > rxPKST_UNUSED) \
    { \
        pipe->embeddedPacketState = rxPKST_INUSE; \
        _rxPacketDestroy(pipe->embeddedPacket); \
    } \
} while (0)

#endif
