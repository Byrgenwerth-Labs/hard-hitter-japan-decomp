#include "rwprivate.h"

#define REQ_GROW 16
#define WORD_PAD (sizeof(RwUInt32) - 1)
#define DEP_ERROR(code) do { RWERROR((code)); return (code); } while (0)
#define ALIGN_WORD(p) ((RwUInt8 *)(((RwUInt32)(p) + WORD_PAD) & ~WORD_PAD))

static void _MyEnumPipelineClustersCallBack(RxClusterDefinition *, RwUInt32, void *);

/* Find an input by its cluster definition. */
static inline RwUInt32 clusterIndex(RxIoSpec *io, RxClusterDefinition *cluster)
{
    RwUInt32 i;
    for (i = 0; i < io->numClustersOfInterest; i++)
        if (io->clustersOfInterest[i].clusterDef == cluster)
            return i;
    return RX_INVALID_INDEX;
}

/* Read the output rule, using the catch-all rule for unlisted clusters. */
static inline RxClusterValid outputRule(RxIoSpec *io, RxOutputSpec *output,
                                       RxClusterDefinition *cluster)
{
    RwUInt32 i = clusterIndex(io, cluster);
    if (i == RX_INVALID_INDEX)
        return output->allOtherClusters;
    return output->outputClusters[i];
}

/* Find an entry in a node's temporary requirement list. */
static inline rxReqEntry *findEntry(rxReq *req, RxClusterDefinition *cluster)
{
    if (req->count) {
        RwUInt32 left = req->count;
        rxReqEntry *entry = req->entries;
        do {
            if (entry->cluster == cluster)
                return entry;
            entry++;
        } while (--left);
    }
    return NULL;
}

/* Add a requirement or promote a previously optional requirement. */
static inline rxReqEntry *addEntry(rxReq *req, RxClusterDefinition *cluster,
    RxClusterValidityReq requirement, RwUInt32 inputs, RxPipelineNode *origin)
{
    rxReqEntry *entry = findEntry(req, cluster);
    if (entry) {
        if (requirement == rxCLREQ_REQUIRED) {
            entry->requirement = rxCLREQ_REQUIRED;
            entry->origin = origin;
        }
        return entry;
    }
    if (req->count == req->capacity) {
        rxReqEntry *entries;
        req->capacity += req->growth;
        entries = RwRealloc(req->entries, req->capacity * sizeof(rxReqEntry));
        if (!entries) {
            req->capacity -= req->growth;
            return NULL;
        }
        req->entries = entries;
    }
    entry = &req->entries[req->count++];
    entry->cluster = cluster;
    entry->requirement = requirement;
    entry->inputs = inputs;
    entry->owner = req;
    entry->next = NULL;
    entry->scope = NULL;
    entry->outputs = 0;
    entry->slot = RX_INVALID_INDEX;
    entry->origin = origin;
    return entry;
}

/* Remove a requirement when its last possible incoming path is eliminated. */
static void _PropDownElimPath(RxPipeline *pipe, RxPipelineNode *node,
                              RxClusterDefinition *cluster)
{
    RxIoSpec *io = &node->nodeDef->io;
    rxReqEntry *entry = findEntry(node->topSortData->req, cluster);
    if (entry && --entry->inputs == 0) {
        rxReq *req = node->topSortData->req;
        RwUInt32 i;
        if (entry != &req->entries[req->count - 1])
            *entry = req->entries[req->count - 1];
        req->count--;
        for (i = 0; i < node->numOutputs; i++) {
            if (node->outputs[i] != RX_INVALID_INDEX) {
                RxOutputSpec *output = &node->nodeDef->io.outputs[i];
                if (outputRule(io, output, cluster) == rxCLVALID_NOCHANGE)
                    _PropDownElimPath(pipe, &pipe->nodes[node->outputs[i]], cluster);
            }
        }
    }
}

/* Initialize an empty list of requirements for this node. */
static inline rxReq *createReq(RxPipelineNode *node)
{
    rxReq *req = RwMalloc(sizeof(rxReq));
    if (req) {
        req->entries = NULL;
        req->capacity = 0;
        req->count = 0;
        req->growth = REQ_GROW;
        req->slotsUsed = 0;
        req->node = node;
        return req;
    }
    return NULL;
}

/* Propagate downstream inputs backwards and prune invalid optional paths. */
static RwInt32 _PropagateDependenciesAndKillDeadPaths(RxPipeline *pipe)
{
    RwUInt32 left = pipe->numNodes;
    RxPipelineNode *node = &pipe->nodes[left - 1];
    do {
        RxNodeDefinition *def = node->nodeDef;
        RxIoSpec *io = &def->io;
        rxReq *req;
        RwUInt32 i, j;
        for (i = 0; i < def->io.numClustersOfInterest; i++) {
            RxClusterDefinition *cluster = def->io.clustersOfInterest[i].clusterDef;
            if (!cluster) {
                RWERROR((E_RX_DEP_NULLCLUSTERDEF, def->name, i));
                return E_RX_DEP_NULLCLUSTERDEF;
            }
            for (j = i + 1; j < def->io.numClustersOfInterest; j++) {
                if (cluster == def->io.clustersOfInterest[j].clusterDef) {
                    RWERROR((E_RX_DEP_DUPLICATECLUSTERDEFS, def->name, cluster->name));
                    return E_RX_DEP_DUPLICATECLUSTERDEFS;
                }
            }
        }
        req = createReq(node);
        node->topSortData->req = req;
        if (!req)
            DEP_ERROR(E_RX_DEP_OUTOFMEMORY);

        for (i = 0; i < node->numOutputs; i++) {
            if (node->outputs[i] != RX_INVALID_INDEX) {
                RxPipelineNode *dest = &pipe->nodes[node->outputs[i]];
                RxOutputSpec *output = &node->nodeDef->io.outputs[i];
                for (j = 0; j < dest->topSortData->req->count; j++) {
                    rxReqEntry *entry = &dest->topSortData->req->entries[j];
                    RxClusterValid rule = outputRule(io, output, entry->cluster);
                    if (rule == rxCLVALID_NOCHANGE) {
                        if (!addEntry(node->topSortData->req, entry->cluster, entry->requirement,
                                      node->topSortData->numIns, entry->origin))
                            DEP_ERROR(E_RX_DEP_OUTOFMEMORY);
                    } else if (entry->requirement == rxCLREQ_REQUIRED) {
                        if (rule != rxCLVALID_VALID) {
                            RWERROR((E_RX_DEP_DEPENDENCIESMISMATCH, entry->cluster->name,
                                     entry->origin->nodeDef->name, node->nodeDef->name,
                                     i, output->name));
                            return E_RX_DEP_DEPENDENCIESMISMATCH;
                        }
                    } else if (rule == rxCLVALID_INVALID) {
                        _PropDownElimPath(pipe, dest, entry->cluster);
                    }
                }
            }
        }
        for (i = 0; i < io->numClustersOfInterest; i++) {
            if (io->inputRequirements[i] != rxCLREQ_DONTWANT &&
                !addEntry(node->topSortData->req, io->clustersOfInterest[i].clusterDef,
                          io->inputRequirements[i], node->topSortData->numIns, node))
                DEP_ERROR(E_RX_DEP_OUTOFMEMORY);
        }
        node--;
    } while (--left);
    return 0;
}

/* Include forced and generated clusters and mark the outputs that carry them. */
static RwInt32 _ForAllNodeReqsAddOutputClustersAndBuildContinuityBitfields(RxPipeline *pipe)
{
    RwUInt32 left = pipe->numNodes;
    RxPipelineNode *node = pipe->nodes;
    do {
        RwUInt32 i, j;
        RxIoSpec *io = &node->nodeDef->io;
        for (i = 0; i < io->numClustersOfInterest; i++) {
            if (io->clustersOfInterest[i].forcePresent &&
                !addEntry(node->topSortData->req, io->clustersOfInterest[i].clusterDef,
                          rxCLREQ_DONTWANT, 1, node))
                DEP_ERROR(E_RX_DEP_OUTOFMEMORY);
        }
        for (i = 0; i < node->numOutputs; i++) {
            if (node->outputs[i] != RX_INVALID_INDEX) {
                RxPipelineNode *dest = &pipe->nodes[node->outputs[i]];
                RxOutputSpec *output = &node->nodeDef->io.outputs[i];
                for (j = 0; j < dest->topSortData->req->count; j++) {
                    rxReqEntry *entry = &dest->topSortData->req->entries[j];
                    RxClusterValid rule = outputRule(io, output, entry->cluster);
                    if (rule != rxCLVALID_INVALID) {
                        rxReqEntry *source;
                        if (rule != rxCLVALID_NOCHANGE) {
                            source = addEntry(node->topSortData->req, entry->cluster,
                                              rxCLREQ_DONTWANT, 1, node);
                            if (!source)
                                DEP_ERROR(E_RX_DEP_OUTOFMEMORY);
                        } else {
                            source = findEntry(node->topSortData->req, entry->cluster);
                        }
                        if (source)
                            source->outputs |= 1U << i;
                    }
                }
            }
        }
        node++;
    } while (--left);
    return 0;
}

/* Join two connected lifetimes, keeping only their common root on the list. */
static inline void joinScopes(rxScope **list, rxScope *a, rxScope *b)
{
    while (a->parent)
        a = a->parent;
    while (b->parent)
        b = b->parent;
    if (a != b) {
        rxScope *tail = a;
        while (tail->continuation)
            tail = tail->continuation;
        tail->continuation = b;
        b->parent = a;
        while (*list != b)
            list = &(*list)->next;
        *list = (*list)->next;
    }
}

/* Start a new cluster lifetime at the head of the scope list. */
static inline rxScope *createScope(rxScope **list)
{
    rxScope *scope = RwMalloc(sizeof(rxScope));
    if (scope) {
        scope->continuation = NULL;
        scope->parent = NULL;
        scope->members = NULL;
        scope->next = *list;
        *list = scope;
        return scope;
    }
    return NULL;
}

/* Group entries connected by a path on which their cluster remains valid. */
static RwInt32 _TraceClusterScopes(RxPipeline *pipe, rxScope **list)
{
    RwUInt32 left = pipe->numNodes;
    RxPipelineNode *node = pipe->nodes;
    do {
        RwUInt32 i, j;
        for (j = 0; j < node->topSortData->req->count; j++) {
            rxReqEntry *entry = &node->topSortData->req->entries[j];
            if (!entry->scope) {
                rxScope *scope = createScope(list);
                entry->scope = scope;
                if (!scope)
                    DEP_ERROR(E_RX_DEP_OUTOFMEMORY);
                entry->next = scope->members;
                scope->members = entry;
            }
        }
        for (i = 0; i < node->numOutputs; i++) {
            if (node->outputs[i] != RX_INVALID_INDEX) {
                RxPipelineNode *dest = &pipe->nodes[node->outputs[i]];
                rxReq *req = dest->topSortData->req;
                for (j = 0; j < req->count; j++) {
                    rxReqEntry *entry = &req->entries[j];
                    if (entry->requirement != rxCLREQ_DONTWANT) {
                        rxReqEntry *source = findEntry(node->topSortData->req, entry->cluster);
                        if (source && (source->outputs & (1U << i))) {
                            if (!entry->scope) {
                                rxScope *scope = source->scope;
                                entry->scope = scope;
                                entry->next = scope->members;
                                scope->members = entry;
                            } else {
                                joinScopes(list, entry->scope, source->scope);
                            }
                        }
                    }
                }
            }
        }
        node++;
    } while (--left);
    return 0;
}

/* Count distinct definitions and optionally enumerate their first occurrences. */
static inline RwUInt32 enumClusters(rxScope *list, rxEnumClusterFn callback, void *data)
{
    RwUInt32 count = 0;
    rxScope *scope, *prev;
    for (scope = list; scope; scope = scope->next) {
        for (prev = list; prev != scope; prev = prev->next)
            if (prev->members->cluster == scope->members->cluster)
                break;
        if (prev == scope) {
            if (callback)
                callback(scope->members->cluster, count, data);
            count++;
        }
    }
    return count;
}

/* Lay out the packet, per-node maps, private data and pipeline input requirements. */
static RwInt32 _ForAllNodesWriteClusterAllocations(RxPipeline *pipe, rxScope *list)
{
    RwUInt32 numClusters = enumClusters(list, NULL, NULL);
    RwUInt32 numInputs = 0, slots = pipe->packetNumClusterSlots;
    RwUInt32 i, j, count, bytes, privateBytes = 0, mapBytes = 0;
    RxPipelineNode *node = pipe->nodes;
    rxReq *req = node->topSortData->req;
    RwUInt8 *cursor;
    RxPipelineCluster *clusters;
    RxPacket *packet;

    for (i = 0; i < req->count; i++) {
        RxClusterValidityReq kind = req->entries[i].requirement;
        if (kind == rxCLREQ_REQUIRED || kind == rxCLREQ_OPTIONAL)
            numInputs++;
    }
    /* Budget for word alignment of each part of the shared allocation. */
    bytes = numClusters * sizeof(RxPipelineCluster) + WORD_PAD;
    bytes += pipe->numNodes * (slots * sizeof(RxPipelineCluster *) +
                               (slots + 1) * sizeof(RwUInt32) + 3 * WORD_PAD);
    bytes += numInputs * sizeof(RxPipelineRequiresCluster) + WORD_PAD;
    count = pipe->numNodes;
    do {
        if (node->nodeDef->pipelineNodePrivateDataSize)
            privateBytes += node->nodeDef->pipelineNodePrivateDataSize + WORD_PAD;
        mapBytes += node->nodeDef->io.numClustersOfInterest * sizeof(RwUInt32) + WORD_PAD;
        node++;
    } while (--count);
    bytes += privateBytes + mapBytes;
    bytes += sizeof(RxPacket) + (slots - 1) * sizeof(RxCluster) + WORD_PAD;
    cursor = RwMalloc(bytes);
    if (!cursor)
        DEP_ERROR(E_RX_DEP_OUTOFMEMORY);
    pipe->superBlock = (RwUInt32 *)cursor;
    memset(cursor, 0, bytes);

    cursor = ALIGN_WORD(cursor);
    packet = (RxPacket *)cursor;
    packet->pipeline = pipe;
    packet->numClusters = pipe->packetNumClusterSlots;
    pipe->embeddedPacket = packet;
    pipe->embeddedPacketState = rxPKST_PACKETLESS;
    cursor += sizeof(RxPacket) + (pipe->packetNumClusterSlots - 1) * sizeof(RxCluster);
    cursor = ALIGN_WORD(cursor);
    clusters = (RxPipelineCluster *)cursor;
    enumClusters(list, _MyEnumPipelineClustersCallBack, &cursor);

    node = pipe->nodes;
    count = pipe->numNodes;
    do {
        RwUInt32 all = ~0U;
        RxNodeDefinition *def = node->nodeDef;
        cursor = ALIGN_WORD(cursor);
        node->slotClusterRefs = (RxPipelineCluster **)cursor;
        cursor += pipe->packetNumClusterSlots * sizeof(RxPipelineCluster *);
        cursor = ALIGN_WORD(cursor);
        node->slotsContinue = (RwUInt32 *)cursor;
        cursor += (pipe->packetNumClusterSlots + 1) * sizeof(RwUInt32);
        cursor = ALIGN_WORD(cursor);
        node->inputToClusterSlot = (RwUInt32 *)cursor;
        cursor += def->io.numClustersOfInterest * sizeof(RwUInt32);
        if (def->pipelineNodePrivateDataSize) {
            cursor = ALIGN_WORD(cursor);
            node->privateData = cursor;
            cursor += def->pipelineNodePrivateDataSize;
        }

        req = node->topSortData->req;
        for (i = 0; i < req->count; i++) {
            rxReqEntry *entry = &req->entries[i];
            RxPipelineCluster *ref = NULL;
            for (j = 0; j < numClusters; j++) {
                if (clusters[j].clusterRef == entry->cluster) {
                    ref = &clusters[j];
                    break;
                }
            }
            node->slotClusterRefs[entry->slot] = ref;
            node->slotsContinue[entry->slot + 1] = entry->outputs;
            all &= entry->outputs;
        }
        node->slotsContinue[0] = all;
        for (i = 0; i < def->io.numClustersOfInterest; i++) {
            node->inputToClusterSlot[i] = RX_INVALID_INDEX;
            for (j = 0; j < pipe->packetNumClusterSlots; j++) {
                if (node->slotClusterRefs[j] &&
                    node->slotClusterRefs[j]->clusterRef == node->nodeDef->io.clustersOfInterest[i].clusterDef) {
                    node->inputToClusterSlot[i] = j;
                    break;
                }
            }
        }
        node++;
    } while (--count);

    cursor = ALIGN_WORD(cursor);
    pipe->inputRequirements = (RxPipelineRequiresCluster *)cursor;
    req = pipe->nodes->topSortData->req;
    numInputs = 0;
    for (i = 0; i < req->count; i++) {
        rxReqEntry *entry = &req->entries[i];
        if (entry->requirement == rxCLREQ_REQUIRED || entry->requirement == rxCLREQ_OPTIONAL) {
            RxPipelineRequiresCluster *input = &pipe->inputRequirements[numInputs++];
            input->clusterDef = entry->cluster;
            input->slotIndex = entry->slot;
            input->rqdOrOpt = entry->requirement;
        }
    }
    pipe->numInputRequirements = numInputs;
    RadixExchangeSort(pipe->inputRequirements, numInputs, sizeof(RxPipelineRequiresCluster),
                      0, 0, ~0U);
    return 0;
}

/* Choose the lowest unused slot common to all nodes in each scope. */
static inline void assignSlots(RxPipeline *pipe, rxScope *list)
{
    RwUInt32 count = 0;
    rxScope *root, *scope;
    rxReqEntry *entry;
    for (root = list; root; root = root->next) {
        RwUInt32 used = 0, slot;
        scope = root;
        do {
            for (entry = scope->members; entry; entry = entry->next)
                used |= entry->owner->slotsUsed;
            scope = scope->continuation;
        } while (scope);
        for (slot = 0; used & 1; used >>= 1)
            slot++;
        if (slot >= count)
            count = slot + 1;
        scope = root;
        do {
            for (entry = scope->members; entry; entry = entry->next) {
                entry->slot = slot;
                entry->owner->slotsUsed |= 1U << slot;
            }
            scope = scope->continuation;
        } while (scope);
    }
    pipe->packetNumClusterSlots = count;
}

/* Release each scope chain and clear the list head. */
static inline void destroyScopes(rxScope **head)
{
    rxScope *list = *head;
    while (list) {
        rxScope *next = list->next;
        rxScope *scope = list;
        do {
            rxScope *part = scope;
            scope = scope->continuation;
            RwFree(part);
        } while (scope);
        list = next;
    }
    *head = NULL;
}

/* Resolve the pipeline and dispose of the temporary lists on either outcome. */
RwInt32 _rxChaseDependencies(RxPipeline *pipe)
{
    rxScope *list = NULL;
    RwInt32 error;
    RxPipelineNode *node;
    RwUInt32 count;

    error = _PropagateDependenciesAndKillDeadPaths(pipe);
    if (!error)
        error = _ForAllNodeReqsAddOutputClustersAndBuildContinuityBitfields(pipe);
    if (!error)
        error = _TraceClusterScopes(pipe, &list);
    if (!error) {
        assignSlots(pipe, list);
        error = _ForAllNodesWriteClusterAllocations(pipe, list);
    }
    destroyScopes(&list);
    node = pipe->nodes;
    count = pipe->numNodes;
    do {
        rxReq *req = node->topSortData->req;
        if (req) {
            if (req->entries)
                RwFree(req->entries);
            RwFree(req);
            node->topSortData->req = NULL;
        }
        node++;
    } while (--count);
    return error;
}

/* Append a definition and its default attributes to the packed cluster table. */
static void _MyEnumPipelineClustersCallBack(RxClusterDefinition *def, RwUInt32 index, void *data)
{
    RwUInt8 **cursor = data;
    RxPipelineCluster *cluster = (RxPipelineCluster *)*cursor;
    cluster->clusterRef = def;
    cluster->creationAttributes = def->defaultAttributes;
    *cursor += sizeof(RxPipelineCluster);
}
