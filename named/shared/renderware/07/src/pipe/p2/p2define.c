#include "rwprivate.h"

#define WORD_ALIGN(n) (((n) + 3) & ~3U)
#define NODE_ALIGNMENT 32U
#define RX_MAX_OUTPUTS 32
#define RX_MAX_CLUSTERS 32

/* Make an editable definition in one allocation, optionally appending a cluster. */
static RxNodeDefinition *_NodeClone(RxPipelineNode *node, RxClusterDefinition *extra)
{
    RxNodeDefinition *src = node->nodeDef;
    RxNodeDefinition *dst = NULL;
    RwUInt32 count = src->io.numClustersOfInterest + (extra != NULL);
    RwUInt32 bytes, i;
    RwUInt8 *cursor;

    bytes = sizeof(RxNodeDefinition) + WORD_ALIGN(strlen(src->name) + 1) +
            WORD_ALIGN(count * sizeof(RxClusterRef));
    bytes += WORD_ALIGN(count * sizeof(RxClusterValidityReq)) +
             WORD_ALIGN(src->io.numOutputs * sizeof(RxOutputSpec));
    for (i = 0; i < src->io.numOutputs; i++) {
        RxOutputSpec *output = &src->io.outputs[i];
        bytes += WORD_ALIGN(strlen(output->name) + 1);
        bytes += WORD_ALIGN(count * sizeof(RxClusterValid));
    }

    cursor = RwMalloc(bytes);
    if (cursor) {
        dst = (RxNodeDefinition *)cursor;
        cursor += sizeof(RxNodeDefinition);
        dst->name = (RwChar *)cursor;
        cursor += WORD_ALIGN(strlen(src->name) + 1);
        strcpy(dst->name, src->name);
        dst->nodeMethods = src->nodeMethods;
        dst->io.numClustersOfInterest = count;
        dst->io.clustersOfInterest = (RxClusterRef *)cursor;
        cursor += WORD_ALIGN(count * sizeof(RxClusterRef));
        for (i = 0; i < src->io.numClustersOfInterest; i++) {
            dst->io.clustersOfInterest[i].forcePresent = src->io.clustersOfInterest[i].forcePresent;
            dst->io.clustersOfInterest[i].clusterDef = src->io.clustersOfInterest[i].clusterDef;
            dst->io.clustersOfInterest[i].reserved = src->io.clustersOfInterest[i].reserved;
        }
        if (extra) {
            dst->io.clustersOfInterest[i].forcePresent = rxCLALLOWABSENT;
            dst->io.clustersOfInterest[i].clusterDef = extra;
            dst->io.clustersOfInterest[i].reserved = 0;
        }
        dst->io.inputRequirements = (RxClusterValidityReq *)cursor;
        cursor += WORD_ALIGN(count * sizeof(RxClusterValidityReq));
        memcpy(dst->io.inputRequirements, src->io.inputRequirements,
               src->io.numClustersOfInterest * sizeof(RxClusterValidityReq));
        if (extra)
            dst->io.inputRequirements[count - 1] = rxCLREQ_DONTWANT;

        dst->io.numOutputs = src->io.numOutputs;
        dst->io.outputs = (RxOutputSpec *)cursor;
        cursor += WORD_ALIGN(src->io.numOutputs * sizeof(RxOutputSpec));
        for (i = 0; i < src->io.numOutputs; i++) {
            dst->io.outputs[i].name = (RwChar *)cursor;
            cursor += WORD_ALIGN(strlen(src->io.outputs[i].name) + 1);
            strcpy(dst->io.outputs[i].name, src->io.outputs[i].name);
            dst->io.outputs[i].outputClusters = (RxClusterValid *)cursor;
            cursor += WORD_ALIGN(count * sizeof(RxClusterValid));
            memcpy(dst->io.outputs[i].outputClusters, src->io.outputs[i].outputClusters,
                   src->io.numClustersOfInterest * sizeof(RxClusterValid));
            if (extra)
                dst->io.outputs[i].outputClusters[count - 1] = src->io.outputs[i].allOtherClusters;
            dst->io.outputs[i].allOtherClusters = src->io.outputs[i].allOtherClusters;
        }
        dst->pipelineNodePrivateDataSize = src->pipelineNodePrivateDataSize;
        dst->editable = rxNODEDEFEDITABLE;
        if (!src->InputPipesCnt && src->editable)
            RwFree(src);
        dst->InputPipesCnt = 0;
        node->nodeDef = dst;
    } else {
        RWERROR((E_RW_NOMEM, bytes));
    }
    return dst;
}

/* Allocate a node's connections and topological sort record. */
static RwBool _NodeCreate(RxPipelineNode *node, RxNodeDefinition *def)
{
    RwUInt32 count = def->io.numOutputs;
    RxPipelineNodeTopSortData *sort;
    memset(node, 0, sizeof(RxPipelineNode));
    if (count) {
        RwBool failed = FALSE;
        RwUInt32 *output;

        if (count > RX_MAX_OUTPUTS) {
            RWERROR((E_RX_NODETOOMANYOUTPUTS));
            failed = TRUE;
        }
        if (def->io.numClustersOfInterest > RX_MAX_CLUSTERS) {
            RWERROR((E_RX_NODETOOMANYCLUSTERSOFINTEREST));
            failed = TRUE;
        }
        if (failed)
            return FALSE;

        output = RwMalloc(count * sizeof(RwUInt32));
        if (!output) {
            RWERROR((E_RW_NOMEM, count * sizeof(RwUInt32)));
            return FALSE;
        }
        node->outputs = output;
        node->numOutputs = count;
        do {
            *output++ = RX_INVALID_INDEX;
        } while (--count);
    }

    sort = RwMalloc(sizeof(RxPipelineNodeTopSortData));
    if (!sort) {
        RWERROR((E_RW_NOMEM, sizeof(RxPipelineNodeTopSortData)));
        if (node->outputs) {
            RwFree(node->outputs);
            node->outputs = NULL;
        }
        return FALSE;
    }
    node->nodeDef = def;
    node->topSortData = sort;
    sort->numInsVisited = 0;
    sort->req = NULL;
    sort->initialisationData = NULL;
    sort->initialisationDataSize = 0;
    sort->numIns = 0;
    return TRUE;
}

/* Place a ready node next and visit successors whose inputs are all accounted for. */
static void PipelineTopSort(rxSortContext *sort, RwUInt32 index)
{
    RwUInt32 next = sort->sorted;
    RxPipelineNode *node;
    RwUInt32 count, *output;

    if (next != index) {
        RxPipelineNode tmp = sort->pipeline->nodes[next];
        RwUInt32 old;
        sort->pipeline->nodes[next] = sort->pipeline->nodes[index];
        sort->pipeline->nodes[index] = tmp;
        old = sort->original[next];
        sort->original[next] = sort->original[index];
        sort->original[index] = old;
        sort->position[sort->original[next]] = next;
        sort->position[sort->original[index]] = index;
    }
    node = &sort->pipeline->nodes[sort->sorted];
    sort->sorted++;
    if (node->numOutputs) {
        count = node->numOutputs;
        output = node->outputs;
        do {
            if (*output != RX_INVALID_INDEX) {
                RwUInt32 dest = sort->position[*output];
                RxPipelineNode *successor = &sort->pipeline->nodes[dest];
                RxPipelineNodeTopSortData *data = successor->topSortData;
                data->numInsVisited++;
                if (data->numInsVisited == data->numIns)
                    PipelineTopSort(sort, dest);
            }
            output++;
        } while (--count);
    }
}

/* Duplicate nodes, connections and initialization storage. Return true on failure. */
static RwBool PipelineCopy(RxPipeline *dst, RxPipeline *src)
{
    RwUInt32 i;
    RwBool failed = FALSE;
    dst->numNodes = src->numNodes;
    for (i = 0; i < src->numNodes; i++)
        dst->nodes[i] = src->nodes[i];

    for (i = 0; i < src->numNodes; i++) {
        if (dst->nodes[i].nodeDef) {
            RwUInt32 bytes = dst->nodes[i].nodeDef->io.numOutputs * sizeof(RwUInt32);
            RwUInt32 *outputs = RwMalloc(bytes);
            if (!outputs) {
                dst->nodes[i].outputs = NULL;
                failed = TRUE;
            } else {
                memcpy(outputs, src->nodes[i].outputs, bytes);
                dst->nodes[i].outputs = outputs;
            }
        } else {
            dst->nodes[i].outputs = NULL;
            failed = TRUE;
        }
    }
    for (i = 0; i < src->numNodes; i++) {
        RxPipelineNodeTopSortData *sort = RwMalloc(sizeof(RxPipelineNodeTopSortData));
        if (!sort) {
            dst->nodes[i].topSortData = NULL;
            failed = TRUE;
        } else {
            void *init;
            *sort = *src->nodes[i].topSortData;
            dst->nodes[i].topSortData = sort;
            init = RwMalloc(src->nodes[i].topSortData->initialisationDataSize);
            if (init) {
                memcpy(init, src->nodes[i].topSortData->initialisationData,
                       src->nodes[i].topSortData->initialisationDataSize);
                dst->nodes[i].topSortData->initialisationData = init;
            } else {
                failed = TRUE;
                RwFree(dst->nodes[i].topSortData);
                dst->nodes[i].topSortData = NULL;
            }
        }
    }
    return failed;
}

/* Allocate the two permutation tables directly after the sort context. */
static inline rxSortContext *createSortContext(RxPipeline *pipe)
{
    RwUInt32 bytes = sizeof(rxSortContext) + 2 * pipe->numNodes * sizeof(RwUInt32);
    rxSortContext *sort = RwMalloc(bytes);
    if (sort) {
        RwInt32 i;
        sort->pipeline = pipe;
        sort->sorted = 0;
        sort->position = (RwUInt32 *)(sort + 1);
        sort->original = (RwUInt32 *)(sort + 1) + pipe->numNodes;
        if (pipe->numNodes) {
            i = pipe->numNodes - 1;
            do {
                sort->position[i] = i;
                sort->original[i] = i;
            } while (--i != -1);
        }
        return sort;
    }
    RWERROR((E_RW_NOMEM, bytes));
    return NULL;
}

/* Count inputs and apply a topological permutation to nodes and paths. */
static RxPipeline *PipelineUnlockTopSort(RxPipeline *pipe)
{
    rxSortContext *sort = createSortContext(pipe);
    RxPipelineNode *node;
    RwUInt32 i, count;
    if (!sort)
        return NULL;
    node = pipe->nodes;
    for (i = 0; i < pipe->numNodes; i++, node++) {
        if (node->nodeDef) {
            node->topSortData->numInsVisited = 0;
            node->topSortData->numIns = 0;
        }
    }
    node = pipe->nodes;
    for (i = 0; i < pipe->numNodes; i++, node++) {
        if (node->nodeDef && node->numOutputs) {
            RwUInt32 *output = node->outputs;
            count = node->numOutputs;
            do {
                RwInt32 dest = *output;
                if (dest != -1)
                    pipe->nodes[dest].topSortData->numIns++;
                output++;
            } while (--count);
        }
    }
    if (pipe->nodes[pipe->entryPoint].topSortData->numIns) {
        RwFree(sort);
        RWERROR((E_RX_INVALIDENTRYPOINT));
        return NULL;
    }
    for (i = 0; i < pipe->numNodes; i++) {
        if (i != pipe->entryPoint && !pipe->nodes[i].topSortData->numIns) {
            RwFree(sort);
            RWERROR((E_RX_FRAGMENTEDPIPELINE));
            return NULL;
        }
    }
    PipelineTopSort(sort, pipe->entryPoint);
    count = sort->pipeline->numNodes;
    node = sort->pipeline->nodes;
    do {
        if (node->nodeDef && node->numOutputs) {
            RwUInt32 *output = node->outputs;
            i = node->numOutputs;
            do {
                if (*output != RX_INVALID_INDEX)
                    *output = sort->position[*output];
                output++;
            } while (--i);
        }
        node++;
    } while (--count);

    for (i = 0; i < pipe->numNodes; i++) {
        RxPipelineNodeTopSortData *data = pipe->nodes[i].topSortData;
        if (data->numIns != data->numInsVisited) {
            RwFree(sort);
            RWERROR((E_RX_CYCLICPIPELINE));
            return NULL;
        }
    }
    if (pipe->numNodes != sort->sorted) {
        node = RwRealloc(pipe->nodes, sort->sorted * sizeof(RxPipelineNode));
        if (node) {
            pipe->nodes = node;
            pipe->numNodes = sort->sorted;
        }
    }
    RwFree(sort);
    pipe->entryPoint = 0;
    return pipe;
}

/* Sort a completed graph, resolve its dependencies and make it executable. */
RxPipeline *RxLockedPipeUnlock(RxLockedPipe *pipe)
{
    if (pipe && pipe->locked) {
        if (pipe->numNodes) {
            RwUInt32 i;
            if (pipe->entryPoint >= pipe->numNodes || !pipe->nodes[pipe->entryPoint].nodeDef) {
                RWERROR((E_RX_INVALIDENTRYPOINT));
                return NULL;
            }
            pipe = PipelineUnlockTopSort(pipe);
            if (!pipe)
                return NULL;
            if (_rxChaseDependencies(pipe))
                return NULL;

            i = pipe->numNodes - 1;
            do {
                RxNodeDefinition *def = pipe->nodes[i].nodeDef;
                if (def->InputPipesCnt++ == 0 && def->nodeMethods.nodeInit &&
                    !def->nodeMethods.nodeInit(def))
                    goto initFailed;
                if (def->nodeMethods.pipelineNodeInit &&
                    !def->nodeMethods.pipelineNodeInit(&pipe->nodes[i]))
                    goto initFailed;
            } while (--i != RX_INVALID_INDEX);

            i = pipe->numNodes - 1;
            do {
                RxNodeDefinition *def = pipe->nodes[i].nodeDef;
                if (def->nodeMethods.pipelineNodeConfig &&
                    !def->nodeMethods.pipelineNodeConfig(&pipe->nodes[i], pipe))
                    goto initFailed;
            } while (--i != RX_INVALID_INDEX);
        }
        pipe->locked = FALSE;
        return pipe;
    }
    if (!pipe)
        RWERROR((E_RW_NULLP));
    else
        RWERROR((E_RX_UNLOCKEDPIPE));
    return NULL;

    /* RULE-EXCEPTION: R14, both callback loops branch to the same cleanup at 0x22e3b0. */
initFailed:
    if (pipe->superBlock) {
        RwFree(pipe->superBlock);
        pipe->superBlock = NULL;
    }
    return NULL;
}

/* Terminate active nodes and release the dependency block before editing. */
RxLockedPipe *RxPipelineLock(RxPipeline *pipe)
{
    RwUInt32 i;
    if (!pipe->locked) {
        pipe->locked = TRUE;
        if (pipe->nodes) {
            for (i = 0; i < pipe->numNodes; i++) {
                RxNodeMethods *methods = &pipe->nodes[i].nodeDef->nodeMethods;
                if (methods->pipelineNodeTerm)
                    methods->pipelineNodeTerm(&pipe->nodes[i]);
                if (--pipe->nodes[i].nodeDef->InputPipesCnt == 0 && methods->nodeTerm)
                    methods->nodeTerm(pipe->nodes[i].nodeDef);
                pipe->nodes[i].slotClusterRefs = NULL;
            }
        }
        if (pipe->superBlock) {
            RwFree(pipe->superBlock);
            pipe->superBlock = NULL;
        }
    }
    return pipe;
}

/* Discard a node in an editable pipeline. */
static inline void discardNode(RxPipelineNode *node)
{
    RxPipelineNodeTopSortData *data = node->topSortData;
    if (data) {
        if (data->initialisationData) {
            RwFree(data->initialisationData);
            data->initialisationData = NULL;
            data->initialisationDataSize = 0;
        }
        RwFree(data);
        node->topSortData = NULL;
    }
    if (node->outputs) {
        RwFree(node->outputs);
        node->outputs = NULL;
    }
    node->numOutputs = 0;
    if (node->nodeDef->editable)
        RwFree(node->nodeDef);
    node->nodeDef = NULL;
}

/* Return the node index only for an aligned element of this pipeline. */
static inline RwUInt32 nodeIndex(RxPipeline *pipe, RxPipelineNode *node)
{
    RwUInt32 index = node - pipe->nodes;
    if (&pipe->nodes[index] == node && index < pipe->numNodes)
        return index;
    return RX_INVALID_INDEX;
}

/* Return an output handle if the index is in range. */
static inline RxNodeOutput findOutput(RxPipelineNode *node, RwUInt32 index)
{
    if (node && node->nodeDef && index < node->numOutputs)
        return &node->outputs[index];
    return NULL;
}

#define NODE_HAS_INPUT(n) ((n) && (n)->nodeDef)

/* Ask for a cluster on a diagnostic node, ignoring duplicates. */
static inline void requestDebugCluster(RxLockedPipe *pipe, RxPipelineNode *node,
                                       RxClusterDefinition *cluster)
{
    if (pipe && pipe->locked && node && node->nodeDef && cluster) {
        RwUInt32 i;
        RxIoSpec *io = &node->nodeDef->io;
        RxNodeDefinition *def;
        for (i = 0; i < io->numClustersOfInterest; i++)
            if (io->clustersOfInterest[i].clusterDef == cluster)
                return;
        def = _NodeClone(node, cluster);
        if (def)
            def->io.inputRequirements[def->io.numClustersOfInterest - 1] = rxCLREQ_OPTIONAL;
    }
}

/* Connect an unused output to a node of this pipeline. */
static inline RxLockedPipe *addPath(RxLockedPipe *pipe, RxNodeOutput output, RxNodeInput input)
{
    if (pipe && pipe->locked && output && *output == RX_INVALID_INDEX && input && input->nodeDef) {
        RwUInt32 index = nodeIndex(pipe, input);
        if (index != RX_INVALID_INDEX) {
            *output = index;
            return pipe;
        }
    }
    return NULL;
}

#define PATH_CONNECTED(p, out, in) \
    ((p) && (p)->locked && (out) && (in) && &(p)->nodes[*(out)] == (in))

/* Append a null-terminated list of node definitions as a chain. */
RxLockedPipe *RxLockedPipeAddFragment(RxLockedPipe *pipe, RwUInt32 *firstIndex,
                                       RxNodeDefinition *first, ...)
{
    if (pipe && pipe->locked) {
        rxArgList args;
        RwUInt32 count = 0;
        RxNodeDefinition *def;
        rxArgStart(args, first, 3);
        for (def = first; def; def = rxArgNext(args, RxNodeDefinition *))
            count++;
        if (count) {
            RwUInt32 bytes = (pipe->numNodes + count) * sizeof(RxPipelineNode) + NODE_ALIGNMENT - 1;
            void *block = RwMalloc(bytes);
            if (block) {
                void *oldBlock = pipe->nodesBlock;
                RwUInt32 start = pipe->numNodes;
                RxPipelineNode *oldNodes = pipe->nodes;
                RxPipelineNode *prev = NULL;
                RwUInt32 i;

                pipe->nodesBlock = block;
                pipe->nodes = (RxPipelineNode *)(((RwUInt32)block + NODE_ALIGNMENT - 1) &
                                                  ~(NODE_ALIGNMENT - 1));
                pipe->numNodes += count;
                if (oldBlock) {
                    memcpy(pipe->nodes, oldNodes, start * sizeof(RxPipelineNode));
                    RwFree(oldBlock);
                }

                rxArgStart(args, first, 3);
                for (i = 0, def = first; def; i++, def = rxArgNext(args, RxNodeDefinition *)) {
                    RxPipelineNode *node = &pipe->nodes[start + i];
                    if (!_NodeCreate(node, def))
                        break;
                    if (prev && !RxLockedPipeAddPath(pipe, findOutput(prev, 0),
                                                    (NODE_HAS_INPUT(node) ? node : NULL))) {
                        discardNode(node);
                        break;
                    }
                    prev = node;
                }
                if (i == count) {
                    if (firstIndex)
                        *firstIndex = start;
                    return pipe;
                }
                pipe->numNodes = start;
                while (i-- > 0)
                    discardNode(&pipe->nodes[pipe->numNodes + i]);
            } else {
                RWERROR((E_RW_NOMEM, bytes));
            }
        }
    } else if (!pipe) {
        RWERROR((E_RW_NULLP));
    } else {
        RWERROR((E_RX_UNLOCKEDPIPE));
    }
    return NULL;
}

/* Disconnect outputs pointing at a removed node. */
static inline void disconnectInputs(RxPipeline *pipe, RwUInt32 index)
{
    RxPipelineNode *current;
    RwUInt32 count;
    current = pipe->nodes;
    count = pipe->numNodes;
    do {
        if (current->nodeDef && current->numOutputs) {
            RwUInt32 *output = current->outputs;
            RwUInt32 left = current->numOutputs;
            do {
                if (*output == index)
                    *output = RX_INVALID_INDEX;
                output++;
            } while (--left);
        }
        current++;
    } while (--count);
}

/* Remove a node and clear every output referring to it. */
RxLockedPipe *RxLockedPipeDeleteNode(RxLockedPipe *pipe, RxPipelineNode *node)
{
    RwBool valid = pipe && pipe->locked && node && node->nodeDef;
    if (valid) {
        RwUInt32 index;
        discardNode(node);
        index = nodeIndex(pipe, node);
        disconnectInputs(pipe, index);
        return pipe;
    }
    return NULL;
}

/* Collect the distinct cluster definitions used at one end of a path. */
static inline RwUInt32 collectClusters(RxPipeline *pipe, RxPipelineNode *node,
                                       RxClusterDefinition **list, RwUInt32 count)
{
    RwUInt32 i, j;
    for (i = 0; i < pipe->packetNumClusterSlots; i++) {
        if (node->slotClusterRefs[i]) {
            RxClusterDefinition *def = node->slotClusterRefs[i]->clusterRef;
            for (j = 0; j < count; j++)
                if (list[j] == def)
                    break;
            if (j == count)
                list[count++] = def;
        }
    }
    return count;
}

/* Insert a diagnostic node and request the clusters of both neighbors. */
RxPipeline *RxPipelineInsertDebugNode(RxPipeline *pipe, RxPipelineNode *before,
                                      RxPipelineNode *after, RxNodeDefinition *def)
{
    if (pipe && (before || after) && def) {
        RwUInt32 inserted = RX_INVALID_INDEX, dest = RX_INVALID_INDEX;
        RwUInt32 output = RX_INVALID_INDEX, count = 0, i;
        RxClusterDefinition **list;
        RxLockedPipe *locked;
        RxPipelineNode *debug;

        if (!before) {
            if (after != pipe->nodes)
                return NULL;
        } else if (nodeIndex(pipe, before) == RX_INVALID_INDEX) {
            return NULL;
        }
        if (!after) {
            if (before->numOutputs)
                return NULL;
        } else {
            dest = nodeIndex(pipe, after);
            if (dest == RX_INVALID_INDEX)
                return NULL;
        }
        if (before && after) {
            for (i = 0; i < before->numOutputs; i++) {
                if (before->outputs[i] == dest) {
                    output = i;
                    break;
                }
            }
            if (output == RX_INVALID_INDEX)
                return NULL;
        }
        list = RwMalloc(2 * pipe->packetNumClusterSlots * sizeof(*list));
        if (!list) {
            RWERROR((E_RW_NOMEM, 2 * pipe->packetNumClusterSlots * sizeof(*list)));
            return NULL;
        }
        if (before)
            count = collectClusters(pipe, before, list, count);
        if (after)
            count = collectClusters(pipe, after, list, count);
        locked = RxPipelineLock(pipe);
        if (!locked)
            return NULL;
        locked = RxLockedPipeAddFragment(locked, &inserted, def, NULL);
        debug = &locked->nodes[inserted];
        for (i = 0; i < count; i++)
            requestDebugCluster(pipe, debug, list[i]);

        if (before) {
            RxNodeOutput path = findOutput(before, output);
            if (PATH_CONNECTED(locked, path, after))
                *path = RX_INVALID_INDEX;
            addPath(locked, findOutput(before, output), debug);
        }
        if (after)
            addPath(locked, findOutput(debug, 0), after);
        pipe = RxLockedPipeUnlock(locked);
        if (!pipe)
            _rxPipelineDestroy(locked);
        RwFree(list);
        return pipe;
    }
    return NULL;
}

/* Find the output corresponding to a named output specification. */
RxNodeOutput RxPipelineNodeFindOutputByName(RxPipelineNode *node, const RwChar *name)
{
    if (node && node->nodeDef && name) {
        RwInt32 i, count = node->nodeDef->io.numOutputs;
        RxOutputSpec *spec = node->nodeDef->io.outputs;
        for (i = 0; i < count; i++)
            if (!strcmp(spec[i].name, name))
                return &node->outputs[i];
    }
    return NULL;
}

/* Return an output handle if the index is in range. */
RxNodeOutput RxPipelineNodeFindOutputByIndex(RxPipelineNode *node, RwUInt32 index)
{
    return findOutput(node, index);
}

/* A defined node is its own input handle. */
RxNodeInput RxPipelineNodeFindInput(RxPipelineNode *node)
{
    if (NODE_HAS_INPUT(node))
        return node;
    return NULL;
}

/* Check whether the definition already lists this cluster. */
static inline RwBool hasCluster(RxIoSpec *io, RxClusterDefinition *cluster)
{
    RwUInt32 i;
    RwUInt32 index = RX_INVALID_INDEX;
    for (i = 0; i < io->numClustersOfInterest; i++) {
        if (io->clustersOfInterest[i].clusterDef == cluster) {
            index = i;
            break;
        }
    }
    return index != RX_INVALID_INDEX;
}

/* Clone a definition unless the extra cluster is already present. */
RxNodeDefinition *RxPipelineNodeCloneDefinition(RxPipelineNode *node, RxClusterDefinition *extra)
{
    RxNodeDefinition *copy = NULL;
    if (node && (!extra || !hasCluster(&node->nodeDef->io, extra)))
        copy = _NodeClone(node, extra);
    return copy;
}

/* Extend a locked node with an optional input. */
RxLockedPipe *RxPipelineNodeRequestCluster(RxLockedPipe *pipe, RxPipelineNode *node,
                                            RxClusterDefinition *cluster)
{
    if (pipe && pipe->locked && node && node->nodeDef && cluster) {
        RwUInt32 i;
        RxIoSpec *io = &node->nodeDef->io;
        RxNodeDefinition *def;
        for (i = 0; i < io->numClustersOfInterest; i++)
            if (io->clustersOfInterest[i].clusterDef == cluster)
                return NULL;
        def = _NodeClone(node, cluster);
        if (def) {
            def->io.inputRequirements[def->io.numClustersOfInterest - 1] = rxCLREQ_OPTIONAL;
            return pipe;
        }
    }
    return NULL;
}

/* Substitute a cluster definition without changing its input or output rules. */
RxLockedPipe *RxPipelineNodeReplaceCluster(RxLockedPipe *pipe, RxPipelineNode *node,
    RxClusterDefinition *oldCluster, RxClusterDefinition *newCluster)
{
    if (pipe && pipe->locked && node && node->nodeDef && oldCluster && newCluster) {
        RxIoSpec *io = &node->nodeDef->io;
        RxNodeDefinition *def;
        RwUInt32 i;
        for (i = 0; i < io->numClustersOfInterest; i++)
            if (io->clustersOfInterest[i].clusterDef == oldCluster)
                break;
        if (i == io->numClustersOfInterest)
            return NULL;
        def = _NodeClone(node, NULL);
        if (def) {
            def->io.clustersOfInterest[i].clusterDef = newCluster;
            return pipe;
        }
    }
    return NULL;
}

/* Return a node's initialization buffer. */
void *RxPipelineNodeGetInitData(RxPipelineNode *node)
{
    return node->topSortData->initialisationData;
}

/* Replace a node's initialization buffer. */
void *RxPipelineNodeCreateInitData(RxPipelineNode *node, RwUInt32 bytes)
{
    void *data;
    if (node->topSortData->initialisationData) {
        RwFree(node->topSortData->initialisationData);
        node->topSortData->initialisationData = NULL;
        node->topSortData->initialisationDataSize = 0;
    }
    data = RwMalloc(bytes);
    node->topSortData->initialisationData = data;
    if (!data) {
        RWERROR((E_RW_NOMEM, bytes));
        return NULL;
    }
    node->topSortData->initialisationDataSize = bytes;
    return data;
}

/* Copy an executable pipeline and resolve the new copy's dependencies. */
RxPipeline *RxPipelineClone(RxPipeline *src)
{
    if (src && !src->locked) {
        RxPipeline *dst = RxPipelineCreate();
        if (dst) {
            if (!src->numNodes)
                return dst;
            RxPipelineLock(dst);
            dst->nodesBlock = dst->nodes = RwMalloc(src->numNodes * sizeof(RxPipelineNode));
            if (dst->nodes && !PipelineCopy(dst, src) && RxLockedPipeUnlock(dst))
                return dst;
            _rxPipelineDestroy(dst);
        }
    }
    return NULL;
}

/* Search after an optional starting node and report the remaining node count. */
RxPipelineNode *RxPipelineFindNodeByName(RxPipeline *pipe, const RwChar *name,
                                         RxPipelineNode *start, RwInt32 *remaining)
{
    RwBool valid = pipe && name && pipe->numNodes;
    if (valid) {
        RxPipelineNode *node = pipe->nodes;
        RwInt32 count = pipe->numNodes;
        if (start) {
            while (node != start && count > 0) {
                node++;
                count--;
            }
            node++;
            count--;
        }
        while (count > 0) {
            if (node->nodeDef && !RWGLOBALS->stringFuncs.vecStrcmp(node->nodeDef->name, name)) {
                if (remaining)
                    *remaining = count;
                return node;
            }
            node++;
            count--;
        }
    }
    if (remaining)
        *remaining = -1;
    return NULL;
}

/* Look up a node by position. */
RxPipelineNode *RxPipelineFindNodeByIndex(RxPipeline *pipe, RwUInt32 index)
{
    if (pipe && index < pipe->numNodes)
        return &pipe->nodes[index];
    return NULL;
}

/* Replace a node, preserving as many output connections as will fit. */
RxLockedPipe *RxLockedPipeReplaceNode(RxLockedPipe *pipe, RxPipelineNode *node,
                                      RxNodeDefinition *def)
{
    if (pipe && pipe->locked && node && node->nodeDef && def) {
        RxPipelineNode replacement;
        if (_NodeCreate(&replacement, def)) {
            RwUInt32 count = node->numOutputs;
            if (replacement.numOutputs < count)
                count = replacement.numOutputs;
            if (count)
                memcpy(replacement.outputs, node->outputs, count * sizeof(RwUInt32));
            discardNode(node);
            *node = replacement;
            return pipe;
        }
    }
    return NULL;
}

/* Set a locked pipeline's entry to one of its defined nodes. */
RxLockedPipe *RxLockedPipeSetEntryPoint(RxLockedPipe *pipe, RxPipelineNode *node)
{
    if (pipe && pipe->locked && node && node->nodeDef) {
        RwUInt32 index = nodeIndex(pipe, node);
        if (index != RX_INVALID_INDEX) {
            pipe->entryPoint = index;
            return pipe;
        }
    }
    return NULL;
}

/* Resolve the entry index of an editable pipeline. */
RxPipelineNode *RxLockedPipeGetEntryPoint(RxLockedPipe *pipe)
{
    RxPipelineNode *entry = NULL;
    if (pipe && pipe->locked) {
        RwUInt32 index = pipe->entryPoint;
        if (index != RX_INVALID_INDEX)
            entry = RxPipelineFindNodeByIndex(pipe, index);
    }
    return entry;
}

/* Connect an unused output to a node of this pipeline. */
RxLockedPipe *RxLockedPipeAddPath(RxLockedPipe *pipe, RxNodeOutput output, RxNodeInput input)
{
    return addPath(pipe, output, input);
}

/* Disconnect an output if it leads to the specified input. */
RxLockedPipe *RxLockedPipeDeletePath(RxLockedPipe *pipe, RxNodeOutput output, RxNodeInput input)
{
    if (PATH_CONNECTED(pipe, output, input)) {
        *output = RX_INVALID_INDEX;
        return pipe;
    }
    return NULL;
}
