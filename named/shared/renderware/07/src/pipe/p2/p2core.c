#include "rwprivate.h"

/* The placement of these initialized globals in this file is a guess. */
RwUInt32 _rwRxHeapInitialSize = 2 * 1024 * 1024;
RwBool RxPipelineInstanced = FALSE;
RxHeap *gHeap = NULL;
rwPipeGlobals *gP2Globals = NULL;
RxExecutionContext gExecCtx = { 0 };
rxClipInfo gClipInfo = { 0 };

/* Replace owned storage and rewind the data cursor. */
static inline void allocateClusterStorage(RxCluster *cluster, RwUInt32 count, RwUInt16 stride)
{
    RwUInt32 bytes = count * stride;
    void *data;
    if (cluster->data && !(cluster->flags & rxCLFLAGS_EXTERNAL))
        RxHeapFree(gHeap, cluster->data);
    data = RxHeapAlloc(gHeap, bytes);
    cluster->currentData = cluster->data = data;
}

/* Initialize a writable cluster after detaching external data. */
static inline RxCluster *initializeCluster(RxCluster *cluster, RwUInt32 count, RwUInt16 stride)
{
    allocateClusterStorage(cluster, count, stride);
    cluster->numAlloced = count;
    cluster->stride = stride;
    cluster->numUsed = 0;
    cluster->flags |= rxCLFLAGS_VALID;
    return cluster;
}

/* Bind a slot for writing, copying read-only external data onto the heap. */
RxCluster *RxClusterLockWrite(RxPacket *packet, RwUInt32 input, RxPipelineNode *node)
{
    RwUInt32 slot = packet->inputToClusterSlot[input];
    if (slot != RX_INVALID_INDEX) {
        RxCluster *cluster = &packet->clusters[slot];
        if (!cluster->clusterRef) {
            cluster->clusterRef = packet->slotClusterRefs[slot];
            cluster->attributes = cluster->clusterRef->creationAttributes;
        }
        cluster->flags |= rxCLFLAGS_MODIFIED;
        if ((cluster->flags & (rxCLFLAGS_EXTERNAL | rxCLFLAGS_EXTERNALMODIFIABLE))
            == rxCLFLAGS_EXTERNAL) {
            RwUInt32 count = cluster->numAlloced;
            RwUInt16 stride = cluster->stride;
            void *source = cluster->data;
            RwUInt32 used = cluster->numUsed;
            cluster->flags &= ~rxCLFLAGS_EXTERNAL;
            cluster->data = NULL;
            if (!initializeCluster(cluster, count, stride)) {
                cluster->data = source;
                cluster->flags |= rxCLFLAGS_EXTERNAL;
                return NULL;
            }
            cluster->numUsed = used;
            memcpy(cluster->data, source, used * cluster->stride);
        }
        cluster->currentData = cluster->data;
        return cluster;
    }
    return NULL;
}

/* Terminate active nodes and release each node's owned storage. */
void _rxPipelineDestroy(RxPipeline *pipeline)
{
    if (pipeline) {
        RwUInt32 i;
        RxPipelineNode *node = pipeline->nodes;

        for (i = 0; i < pipeline->numNodes; i++, node++) {
            RxNodeDefinition *def = node->nodeDef;
            if (!pipeline->locked) {
                if (def->nodeMethods.pipelineNodeTerm)
                    def->nodeMethods.pipelineNodeTerm(node);
                if (--def->InputPipesCnt == 0) {
                    if (def->nodeMethods.nodeTerm)
                        def->nodeMethods.nodeTerm(def);
                    if (def->editable)
                        RwFree(def);
                }
            } else if (def->InputPipesCnt == 0 && def->editable) {
                RwFree(def);
            }
            if (node->topSortData) {
                if (node->topSortData->initialisationData) {
                    RwFree(node->topSortData->initialisationData);
                    node->topSortData->initialisationData = NULL;
                    node->topSortData->initialisationDataSize = 0;
                }
                RwFree(node->topSortData);
                node->topSortData = NULL;
            }
            if (node->outputs) {
                RwFree(node->outputs);
                node->outputs = NULL;
            }
            node->numOutputs = 0;
        }
        pipeline->numNodes = 0;
        pipeline->nodes = NULL;
        if (pipeline->superBlock) {
            RwFree(pipeline->superBlock);
            pipeline->superBlock = NULL;
        }
        if (pipeline->nodesBlock) {
            RwFree(pipeline->nodesBlock);
            pipeline->nodesBlock = NULL;
        }
        RwFree(pipeline);
    }
}

/* Initialize the pipeline heap, default render state and pipeline list. */
RwBool _rxPipelineOpen(void)
{
    if (!RxPipelineInstanced) {
        gHeap = RxHeapCreate(_rwRxHeapInitialSize);
        RxRenderStateVectorSetDefaultRenderStateVector(&PIPEGLOBALS->defaultRenderState);
        PIPEGLOBALS->allPipelines.link.prev = NULL;
        PIPEGLOBALS->allPipelines.link.next = NULL;
        gP2Globals = PIPEGLOBALS;
        RxPipelineInstanced = TRUE;
        return TRUE;
    }
    return FALSE;
}

/* Shut down the shared pipeline heap. */
RwBool _rxPipelineClose(void)
{
    if (RxPipelineInstanced) {
        RxHeapDestroy(gHeap);
        RxPipelineInstanced = FALSE;
    }
    return TRUE;
}

/* Allocate an empty, unlocked pipeline. */
RxPipeline *RxPipelineCreate(void)
{
    RxPipeline *pipeline = RwMalloc(sizeof(RxPipeline));
    if (pipeline) {
        memset(pipeline, 0, sizeof(RxPipeline));
        pipeline->locked = FALSE;
        return pipeline;
    }
    RWERROR((E_RW_NOMEM, sizeof(RxPipeline)));
    return NULL;
}

/* Return the heap used for packet storage. */
RxHeap *RxHeapGetGlobalHeap(void)
{
    return gHeap;
}

/* Run the entry node and dispose of any outstanding packet. */
RxPipeline *RxPipelineExecute(RxPipeline *pipeline, void *data, RwBool resetHeap)
{
    RxPipelineNode *entry;
    if (resetHeap)
        RxHeapReset(gHeap);
    gExecCtx.exitCode = TRUE;
    gExecCtx.params.dataParam = data;
    gExecCtx.params.heap = gHeap;
    gExecCtx.pipeline = pipeline;
    pipeline->embeddedPacketState = rxPKST_PACKETLESS;
    entry = pipeline->nodes;
    if (!entry->nodeDef->nodeMethods.nodeBody(entry, &gExecCtx.params))
        gExecCtx.exitCode = FALSE;

    if (pipeline->embeddedPacketState > rxPKST_UNUSED) {
        pipeline->embeddedPacketState = rxPKST_INUSE;
        _rxPacketDestroy(pipeline->embeddedPacket);
    }
    gExecCtx.params.dataParam = NULL;
    gExecCtx.params.heap = NULL;
    gExecCtx.pipeline = NULL;
    if (gExecCtx.exitCode)
        return pipeline;
    return NULL;
}

/* Make the executing pipeline's packet available at this node. */
RxPacket *RxPacketCreate(RxPipelineNode *node)
{
    RxPipeline *pipeline = gExecCtx.pipeline;
    RxPacket *packet = pipeline->embeddedPacket;
    pipeline->embeddedPacketState = rxPKST_INUSE;
    packet->inputToClusterSlot = node->inputToClusterSlot;
    packet->slotClusterRefs = node->slotClusterRefs;
    packet->slotsContinue = node->slotsContinue;
    return packet;
}

/* Set the byte spacing of cluster elements. */
RxCluster *RxClusterSetStride(RxCluster *cluster, RwUInt16 stride)
{
    cluster->stride = stride;
    return cluster;
}

/* Replace the cluster contents with externally owned data. */
RxCluster *RxClusterSetExternalData(RxCluster *cluster, void *data, RwUInt32 stride, RwUInt32 count)
{
    if (cluster->data && !(cluster->flags & rxCLFLAGS_EXTERNAL) && cluster->data != data) {
        RxHeapFree(gHeap, cluster->data);
        cluster->data = NULL;
    }
    cluster->currentData = cluster->data = data;
    cluster->stride = stride;
    cluster->numUsed = cluster->numAlloced = count;
    cluster->flags |= rxCLFLAGS_VALID | rxCLFLAGS_EXTERNAL;
    return cluster;
}

/* Replace the cluster contents with heap-allocated data. */
RxCluster *RxClusterSetData(RxCluster *cluster, void *data, RwUInt32 stride, RwUInt32 count)
{
    if (cluster->data && !(cluster->flags & rxCLFLAGS_EXTERNAL) && cluster->data != data) {
        RxHeapFree(gHeap, cluster->data);
        cluster->data = NULL;
    }
    cluster->currentData = cluster->data = data;
    cluster->stride = stride;
    cluster->numUsed = cluster->numAlloced = count;
    cluster->flags |= rxCLFLAGS_VALID;
    return cluster;
}

/* Reserve cluster storage for a new set of elements. */
RxCluster *RxClusterInitializeData(RxCluster *cluster, RwUInt32 count, RwUInt16 stride)
{
    allocateClusterStorage(cluster, count, stride);
    cluster->flags |= rxCLFLAGS_VALID;
    cluster->numAlloced = count;
    cluster->stride = stride;
    cluster->numUsed = 0;
    return cluster;
}

/* Resize the buffer, truncating the used count as needed. */
RxCluster *RxClusterResizeData(RxCluster *cluster, RwUInt32 count)
{
    cluster->currentData = cluster->data = RxHeapRealloc(gHeap, cluster->data,
                                                        count * cluster->stride, TRUE);
    cluster->flags |= rxCLFLAGS_VALID;
    if (cluster->numUsed > count)
        cluster->numUsed = count;
    cluster->numAlloced = count;
    cluster->currentData = cluster->data;
    return cluster;
}

/* Release owned data and invalidate the cluster. */
RxCluster *RxClusterDestroyData(RxCluster *cluster)
{
    if (!(cluster->flags & rxCLFLAGS_EXTERNAL))
        RxHeapFree(gHeap, cluster->data);
    cluster->data = NULL;
    cluster->numAlloced = 0;
    cluster->numUsed = 0;
    cluster->flags = 0;
    return NULL;
}

/* Unlocking has no work in this build. */
void RxClusterUnlock(RxCluster *cluster)
{
}

/* Forward a configuration message to a node's optional handler. */
RwUInt32 RxPipelineNodeSendConfigMsg(RxPipelineNode *node, RwUInt32 msg,
                                     RwUInt32 param, void *data)
{
    if (node) {
        if (node->nodeDef->nodeMethods.configMsgHandler)
            return node->nodeDef->nodeMethods.configMsgHandler(node, msg, param, data);
        return 0;
    }
    return RX_INVALID_INDEX;
}

/* Visit connected successors until the callback stops the traversal. */
RxPipelineNode *RxPipelineNodeForAllConnectedOutputs(RxPipelineNode *node,
    RxPipeline *pipeline, RxPipelineNodeOutputCallBack callback, void *data)
{
    RwUInt32 i;
    if (node && pipeline && node >= pipeline->nodes &&
        node < pipeline->nodes + pipeline->numNodes && callback) {
        for (i = 0; i < node->numOutputs; i++) {
            RwUInt32 index = node->outputs[i];
            if (index < pipeline->numNodes && !callback(node, &pipeline->nodes[index], data))
                break;
        }
        return node;
    }
    return NULL;
}

/* Resolve a node input to its allocated pipeline cluster. */
RxPipelineCluster *RxPipelineNodeGetPipelineCluster(RxPipelineNode *node, RwUInt32 input)
{
    RxPipelineCluster *cluster = NULL;
    if (node && input < node->nodeDef->io.numClustersOfInterest) {
        RwUInt32 slot = node->inputToClusterSlot[input];
        if (slot != RX_INVALID_INDEX)
            cluster = node->slotClusterRefs[slot];
    }
    return cluster;
}

/* Get the default cluster attributes. */
RwUInt32 RxPipelineClusterGetCreationAttributes(RxPipelineCluster *cluster)
{
    return cluster ? cluster->creationAttributes : RX_INVALID_INDEX;
}

/* Set the default cluster attributes. */
RxPipelineCluster *RxPipelineClusterSetCreationAttributes(RxPipelineCluster *cluster, RwUInt32 attributes)
{
    RxPipelineCluster *result = NULL;
    if (cluster) {
        cluster->creationAttributes = attributes;
        result = cluster;
    }
    return result;
}

/* Get the current cluster attributes. */
RwUInt32 RxClusterGetAttributes(RxCluster *cluster)
{
    return cluster ? cluster->attributes : RX_INVALID_INDEX;
}

/* Set the current cluster attributes. */
RxCluster *RxClusterSetAttributes(RxCluster *cluster, RwUInt32 attributes)
{
    RxCluster *result = NULL;
    if (cluster) {
        cluster->attributes = attributes;
        result = cluster;
    }
    return result;
}

/* Walk the nodes. The private data checks are absent in this build. */
void _rwPipelineCheckForTramplingOfNodePrivateSpace(RxPipeline *pipeline)
{
    RwUInt32 i;
    if (pipeline) {
        for (i = 0; i < pipeline->numNodes; i++) {
            RxPipelineNode *node = &pipeline->nodes[i];
            /* Guess: a debug build checks only nodes with private storage. */
            if (node->nodeDef && node->nodeDef->pipelineNodePrivateDataSize && node->privateData) {
                /* No guard check survives in this build. */
            }
        }
    }
}
