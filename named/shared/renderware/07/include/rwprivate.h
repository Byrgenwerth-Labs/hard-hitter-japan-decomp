#ifndef RWPRIVATE_H
#define RWPRIVATE_H

#include "rwsdk.h"

/* Private type and macro names are ours. Global names come from the ELF. */
#define NULL ((void *)0)
#define TRUE 1
#define FALSE 0
#define RX_INVALID_INDEX (~0U)

enum {
    rxCLFLAGS_VALID = 1,
    rxCLFLAGS_EXTERNAL = 2,
    rxCLFLAGS_EXTERNALMODIFIABLE = 4,
    rxCLFLAGS_MODIFIED = 8
};

/* Recovered sort workspace. The two permutations are inverses. */
typedef struct rxSortContext {
    RxPipeline *pipeline;
    RwUInt32 sorted;
    RwUInt32 *position;
    RwUInt32 *original;
} rxSortContext;

/* The line clip node fills these fields from the camera, raster and driver. */
typedef struct rxClipInfo {
    RwReal zScale, zShift;
    RwReal nearPlane, farPlane;
    RwReal width, height;
    RwReal offsetX, offsetY;
    RwReal nearScreenZ, farScreenZ;
} rxClipInfo;
typedef RwReal (*rxClipGenerator)(RxCamSpace3DVertex *, RxCamSpace3DVertex *,
    RxCamSpace3DVertex *, RxScrSpace2DVertex *, RxScrSpace2DVertex *, RxScrSpace2DVertex *);

typedef struct rxSortRange {
    RwUInt8 *first, *last;
    RwUInt32 mask;
} rxSortRange;

/* Private dependency records. Names inferred from the allocation and traversal code. */
typedef struct rxScope rxScope;
typedef struct rxReqEntry rxReqEntry;
struct rxReq {
    RwUInt32 count;
    RwUInt32 capacity;
    RwUInt32 growth;
    RwUInt32 slotsUsed;
    rxReqEntry *entries;
    RxPipelineNode *node;
};

struct rxReqEntry {
    RxClusterDefinition *cluster;
    RxClusterValidityReq requirement;
    RwUInt32 inputs;
    rxScope *scope;
    rxReqEntry *next;
    rxReq *owner;
    RwUInt32 outputs;
    RwUInt32 slot;
    RxPipelineNode *origin;
};

struct rxScope {
    rxReqEntry *members;
    rxScope *continuation;
    rxScope *next;
    rxScope *parent;
};

typedef void (*rxEnumClusterFn)(RxClusterDefinition *, RwUInt32, void *);

/* EE variadic integer arguments are saved immediately below the stack arguments.
 * This pointer-only traversal is for functions whose named arguments fit in GPRs. */
typedef RwUInt8 *rxArgList;
#define RX_ARG_REGISTERS 8
#define rxArgStart(ap, last, named) \
    ((ap) = (RwUInt8 *)__builtin_next_arg(last) - (RX_ARG_REGISTERS - (named)) * sizeof(RwUInt64))
#define rxArgNext(ap, type) (*(type *)(((ap) += sizeof(RwUInt64)) - sizeof(RwUInt64)))

extern rxClipInfo gClipInfo;
extern RwUInt8 ourGlobals[16384];
extern RwInt32 rxPipelineGlobalsOffset;
extern RwUInt32 _rwRxHeapInitialSize;
extern RwBool RxPipelineInstanced;
extern RxHeap *gHeap;
extern rwPipeGlobals *gP2Globals;
extern RxExecutionContext gExecCtx;

#define RWGLOBALS ((RwGlobals *)ourGlobals)
#define PIPEGLOBALS ((rwPipeGlobals *)(ourGlobals + rxPipelineGlobalsOffset))
#define RwMalloc(size) RWGLOBALS->memoryFuncs.rwmalloc(size)
#define RwRealloc(ptr, size) RWGLOBALS->memoryFuncs.rwrealloc(ptr, size)
#define RwFree(ptr) RWGLOBALS->memoryFuncs.rwfree(ptr)
#define RWERROR(args) do { \
    RwError error; \
    error.pluginID = rwID_COREPLUGIN; \
    error.errorCode = _rwerror args; \
    RwErrorSet(&error); \
} while (0)

RwInt32 _rwerror(RwInt32 code, ...);
RwError *RwErrorSet(RwError *error);
RwBool RwRenderStateGet(RwRenderState state, void *value);
void *memset(void *, int, size_t);
void *memcpy(void *, const void *, size_t);
int strcmp(const char *a, const char *b);
char *strcpy(char *dst, const char *src);
size_t strlen(const char *text);

/* p2altmdl.c */
void _rxEmbeddedPacketBetweenPipelines(RxPipeline *from, RxPipeline *to);
RxPipelineNode *_rxEmbeddedPacketBetweenNodes(RxPipeline *pipeline,
                                               RxPipelineNode *node, RwUInt32 output);
void _rxPacketDestroy(RxPacket *packet);

/* p2clpcom.c */
RwUInt32 _rwForAllEdgesWithRxInterpolant(RxCluster *cam, RxCluster *screen, RxCluster *interpolants,
    RxVertexIndex *indices, RwUInt32 *start, RwUInt32 *end, RwUInt32 mask, rxClipGenerator generate);
RwReal _rwGeneratePerspClippedVertexZLO(
    RxCamSpace3DVertex *out, RxCamSpace3DVertex *a, RxCamSpace3DVertex *b,
    RxScrSpace2DVertex *pixel, RxScrSpace2DVertex *sa, RxScrSpace2DVertex *sb);
RwReal _rwGeneratePerspClippedVertexZHI(
    RxCamSpace3DVertex *out, RxCamSpace3DVertex *a, RxCamSpace3DVertex *b,
    RxScrSpace2DVertex *pixel, RxScrSpace2DVertex *sa, RxScrSpace2DVertex *sb);
RwReal _rwGeneratePerspClippedVertexYLO(
    RxCamSpace3DVertex *out, RxCamSpace3DVertex *a, RxCamSpace3DVertex *b,
    RxScrSpace2DVertex *pixel, RxScrSpace2DVertex *sa, RxScrSpace2DVertex *sb);
RwReal _rwGeneratePerspClippedVertexYHI(
    RxCamSpace3DVertex *out, RxCamSpace3DVertex *a, RxCamSpace3DVertex *b,
    RxScrSpace2DVertex *pixel, RxScrSpace2DVertex *sa, RxScrSpace2DVertex *sb);
RwReal _rwGenerateParallelZLOClippedVertex(
    RxCamSpace3DVertex *out, RxCamSpace3DVertex *a, RxCamSpace3DVertex *b,
    RxScrSpace2DVertex *pixel, RxScrSpace2DVertex *sa, RxScrSpace2DVertex *sb);
RwReal _rwGenerateParallelZHIClippedVertex(
    RxCamSpace3DVertex *out, RxCamSpace3DVertex *a, RxCamSpace3DVertex *b,
    RxScrSpace2DVertex *pixel, RxScrSpace2DVertex *sa, RxScrSpace2DVertex *sb);
RwReal _rwGenerateParallelYLOClippedVertex(
    RxCamSpace3DVertex *out, RxCamSpace3DVertex *a, RxCamSpace3DVertex *b,
    RxScrSpace2DVertex *pixel, RxScrSpace2DVertex *sa, RxScrSpace2DVertex *sb);
RwReal _rwGenerateParallelYHIClippedVertex(
    RxCamSpace3DVertex *out, RxCamSpace3DVertex *a, RxCamSpace3DVertex *b,
    RxScrSpace2DVertex *pixel, RxScrSpace2DVertex *sa, RxScrSpace2DVertex *sb);
RwUInt32 _rwForAllEdgesWithoutRxInterpolant(RxCluster *cam, RxCluster *screen, RxCluster *interpolants,
    RxVertexIndex *indices, RwUInt32 *start, RwUInt32 *end, RwUInt32 mask, rxClipGenerator generate);
RwUInt32 _rwForAllEdges(RxCluster *cam, RxCluster *screen, RxCluster *interpolants,
    RxVertexIndex *indices, RwUInt32 *start, RwUInt32 *end, RwUInt32 mask, rxClipGenerator generate);
RwUInt32 _rwForOneEdge(RxCluster *cam, RxCluster *screen, RxVertexIndex *indices,
    RwUInt32 *start, RwUInt32 *end, RwUInt32 mask, rxClipGenerator generate);
RwReal _rwGeneratePerspClippedVertexXLO(
    RxCamSpace3DVertex *out, RxCamSpace3DVertex *a, RxCamSpace3DVertex *b,
    RxScrSpace2DVertex *pixel, RxScrSpace2DVertex *sa, RxScrSpace2DVertex *sb);
RwReal _rwGeneratePerspClippedVertexXHI(
    RxCamSpace3DVertex *out, RxCamSpace3DVertex *a, RxCamSpace3DVertex *b,
    RxScrSpace2DVertex *pixel, RxScrSpace2DVertex *sa, RxScrSpace2DVertex *sb);
RwReal _rwGenerateParallelXLOClippedVertex(
    RxCamSpace3DVertex *out, RxCamSpace3DVertex *a, RxCamSpace3DVertex *b,
    RxScrSpace2DVertex *pixel, RxScrSpace2DVertex *sa, RxScrSpace2DVertex *sb);
RwReal _rwGenerateParallelXHIClippedVertex(
    RxCamSpace3DVertex *out, RxCamSpace3DVertex *a, RxCamSpace3DVertex *b,
    RxScrSpace2DVertex *pixel, RxScrSpace2DVertex *sa, RxScrSpace2DVertex *sb);

/* p2core.c */
RxCluster *RxClusterLockWrite(RxPacket *packet, RwUInt32 input, RxPipelineNode *node);
void _rxPipelineDestroy(RxPipeline *pipeline);
RwBool _rxPipelineOpen(void);
RwBool _rxPipelineClose(void);
RxPipeline *RxPipelineCreate(void);
RxHeap *RxHeapGetGlobalHeap(void);
RxPipeline *RxPipelineExecute(RxPipeline *pipeline, void *data, RwBool resetHeap);
RxPacket *RxPacketCreate(RxPipelineNode *node);
RxCluster *RxClusterSetStride(RxCluster *cluster, RwUInt16 stride);
RxCluster *RxClusterSetExternalData(RxCluster *cluster, void *data, RwUInt32 stride, RwUInt32 count);
RxCluster *RxClusterSetData(RxCluster *cluster, void *data, RwUInt32 stride, RwUInt32 count);
RxCluster *RxClusterInitializeData(RxCluster *cluster, RwUInt32 count, RwUInt16 stride);
RxCluster *RxClusterResizeData(RxCluster *cluster, RwUInt32 count);
RxCluster *RxClusterDestroyData(RxCluster *cluster);
void RxClusterUnlock(RxCluster *cluster);
RwUInt32 RxPipelineNodeSendConfigMsg(RxPipelineNode *node, RwUInt32 msg,
                                     RwUInt32 param, void *data);
RxPipelineNode *RxPipelineNodeForAllConnectedOutputs(RxPipelineNode *node,
    RxPipeline *pipeline, RxPipelineNodeOutputCallBack callback, void *data);
RxPipelineCluster *RxPipelineNodeGetPipelineCluster(RxPipelineNode *node, RwUInt32 input);
RwUInt32 RxPipelineClusterGetCreationAttributes(RxPipelineCluster *cluster);
RxPipelineCluster *RxPipelineClusterSetCreationAttributes(RxPipelineCluster *cluster, RwUInt32 attributes);
RwUInt32 RxClusterGetAttributes(RxCluster *cluster);
RxCluster *RxClusterSetAttributes(RxCluster *cluster, RwUInt32 attributes);
void _rwPipelineCheckForTramplingOfNodePrivateSpace(RxPipeline *pipeline);

/* p2define.c */
RxPipeline *RxLockedPipeUnlock(RxLockedPipe *pipe);
RxLockedPipe *RxPipelineLock(RxPipeline *pipe);
RxLockedPipe *RxLockedPipeAddFragment(RxLockedPipe *pipe, RwUInt32 *firstIndex,
                                       RxNodeDefinition *first, ...);
RxLockedPipe *RxLockedPipeDeleteNode(RxLockedPipe *pipe, RxPipelineNode *node);
RxPipeline *RxPipelineInsertDebugNode(RxPipeline *pipe, RxPipelineNode *before,
                                      RxPipelineNode *after, RxNodeDefinition *def);
RxNodeOutput RxPipelineNodeFindOutputByName(RxPipelineNode *node, const RwChar *name);
RxNodeOutput RxPipelineNodeFindOutputByIndex(RxPipelineNode *node, RwUInt32 index);
RxNodeInput RxPipelineNodeFindInput(RxPipelineNode *node);
RxNodeDefinition *RxPipelineNodeCloneDefinition(RxPipelineNode *node, RxClusterDefinition *extra);
RxLockedPipe *RxPipelineNodeRequestCluster(RxLockedPipe *pipe, RxPipelineNode *node,
                                            RxClusterDefinition *cluster);
RxLockedPipe *RxPipelineNodeReplaceCluster(RxLockedPipe *pipe, RxPipelineNode *node,
    RxClusterDefinition *oldCluster, RxClusterDefinition *newCluster);
void *RxPipelineNodeGetInitData(RxPipelineNode *node);
void *RxPipelineNodeCreateInitData(RxPipelineNode *node, RwUInt32 bytes);
RxPipeline *RxPipelineClone(RxPipeline *src);
RxPipelineNode *RxPipelineFindNodeByName(RxPipeline *pipe, const RwChar *name,
                                         RxPipelineNode *start, RwInt32 *remaining);
RxPipelineNode *RxPipelineFindNodeByIndex(RxPipeline *pipe, RwUInt32 index);
RxLockedPipe *RxLockedPipeReplaceNode(RxLockedPipe *pipe, RxPipelineNode *node,
                                      RxNodeDefinition *def);
RxLockedPipe *RxLockedPipeSetEntryPoint(RxLockedPipe *pipe, RxPipelineNode *node);
RxPipelineNode *RxLockedPipeGetEntryPoint(RxLockedPipe *pipe);
RxLockedPipe *RxLockedPipeAddPath(RxLockedPipe *pipe, RxNodeOutput output, RxNodeInput input);
RxLockedPipe *RxLockedPipeDeletePath(RxLockedPipe *pipe, RxNodeOutput output, RxNodeInput input);

/* p2dep.c */
RwInt32 _rxChaseDependencies(RxPipeline *pipe);

/* p2heap.c */
void RxHeapFree(RxHeap *heap, void *data);
void *RxHeapAlloc(RxHeap *heap, RwUInt32 size);
void *RxHeapRealloc(RxHeap *heap, void *data, RwUInt32 size, RwBool allowCopy);
RwBool RxHeapReset(RxHeap *heap);
RxHeap *RxHeapCreate(RwUInt32 size);
void RxHeapDestroy(RxHeap *heap);

/* p2renderstate.c */
RxRenderStateVector *RxRenderStateVectorSetDefaultRenderStateVector(RxRenderStateVector *state);
RxRenderStateVector *RxRenderStateVectorLoadDriverState(RxRenderStateVector *state);
RxRenderStateVector *RxRenderStateVectorGetDefaultRenderStateVector(void);
RxRenderStateVector *RxRenderStateVectorCreate(RwBool loadDriverState);
void RxRenderStateVectorDestroy(RxRenderStateVector *state);

/* p2resort.c */
void RadixExchangeSort(void *base, RwUInt32 count, RwUInt32 stride, RwUInt32 offset,
                       RwUInt32 lower, RwUInt32 upper);
void SelectionSort(void *base, RwUInt32 count, RwUInt32 stride, RwUInt32 offset,
                   RwUInt32 lower, RwUInt32 upper);

#endif
