#include "rwprivate.h"

/* Release an occupied slot and clear its ownership and size fields. */
static inline void clearCluster(RxCluster *cluster)
{
    if (cluster->clusterRef) {
        if (cluster->data && !(cluster->flags & rxCLFLAGS_EXTERNAL))
            RxHeapFree(gHeap, cluster->data);
        memset(cluster, 0, sizeof(cluster->flags) + sizeof(cluster->stride));
        cluster->data = NULL;
        cluster->numAlloced = 0;
        cluster->numUsed = 0;
        cluster->clusterRef = NULL;
    }
}

/* Move the clusters requested by the receiving pipeline into its packet. */
void _rxEmbeddedPacketBetweenPipelines(RxPipeline *from, RxPipeline *to)
{
    if (from->embeddedPacketState > rxPKST_UNUSED) {
        RxPacket *src = from->embeddedPacket;
        RxPacket *dst = to->embeddedPacket;
        RxPipelineNode *entry;
        RwUInt32 i, j;

        for (i = 0; i < to->numInputRequirements; i++) {
            RxPipelineRequiresCluster *req = &to->inputRequirements[i];
            for (j = 0; j < src->numClusters; j++) {
                if (src->clusters[j].clusterRef &&
                    src->clusters[j].clusterRef->clusterRef == req->clusterDef)
                    break;
            }
            if (j != src->numClusters && src->clusters[j].data) {
                dst->clusters[req->slotIndex] = src->clusters[j];
                src->clusters[j].data = NULL;
                dst->clusters[req->slotIndex].clusterRef =
                    to->nodes[0].slotClusterRefs[req->slotIndex];
            }
        }
        _rxPacketDestroy(src);
        to->embeddedPacketState = rxPKST_PENDING;
        entry = to->nodes;
        dst->inputToClusterSlot = entry->inputToClusterSlot;
        dst->slotClusterRefs = entry->slotClusterRefs;
        dst->slotsContinue = entry->slotsContinue;
    }
}

/* Follow a node output and discard clusters that end on that edge. */
RxPipelineNode *_rxEmbeddedPacketBetweenNodes(RxPipeline *pipeline,
                                               RxPipelineNode *node, RwUInt32 output)
{
    RwUInt32 index = node->outputs[output];
    if (index != RX_INVALID_INDEX) {
        RxPipelineNode *next = &pipeline->nodes[index];
        if (pipeline->embeddedPacketState > rxPKST_UNUSED) {
            RxPacket *packet = pipeline->embeddedPacket;
            RwUInt32 mask = 1U << output;
            if (!(packet->slotsContinue[0] & mask)) {
                RwUInt32 i = packet->numClusters;
                RxCluster *cluster = &packet->clusters[i - 1];
                do {
                    if (!(packet->slotsContinue[i] & mask))
                        clearCluster(cluster);
                    cluster--;
                } while (--i);
            }
            packet->inputToClusterSlot = next->inputToClusterSlot;
            packet->slotClusterRefs = next->slotClusterRefs;
            packet->slotsContinue = next->slotsContinue;
            pipeline->embeddedPacketState = rxPKST_PENDING;
        }
        return next;
    }
    return NULL;
}

/* Return the embedded packet to the pipeline and release its clusters. */
void _rxPacketDestroy(RxPacket *packet)
{
    RxCluster *cluster = packet->clusters;
    RwUInt32 count = packet->numClusters;
    packet->pipeline->embeddedPacketState = rxPKST_UNUSED;
    do {
        clearCluster(cluster);
        cluster++;
    } while (--count);
    packet->flags = 0;
}
