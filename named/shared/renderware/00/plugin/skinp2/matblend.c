#include "rwprivate.h"

#define SKIN_CLUSTERS 5
#define STRIP_VERTICES 42
#define LIST_TRIANGLES 13
#define SKIN_VIF_OFFSET 0x161
#define SKIN_MATRIX_BASE 0x2c3
#define QUADS_PER_MATRIX 4
#define NO_BONE 255
#define WEIGHT_MASK 0xffff0000U
#define VIF_STCYCL_4_4 0x01000404U
#define DMA_CNT 0x10000000U
#define DMA_END 0xf0000000U
#define SKIN_PACKET 0x88000501U

static SkinPipelines MatBlend = { NULL, NULL, NULL };
RwUInt128 *vucode[16];

/* The original uses the EE multimedia instruction to join the two
 * doublewords of a DMA tag in a 128-bit register. */
static inline RwUInt128 packTag(RwUInt64 low, RwUInt64 high)
{
    RwUInt128 tag;
    __asm__("pcpyld %0, %2, %1" : "=r"(tag) : "r"(low), "r"(high));
    return tag;
}

RwBool RxNodePS2MatBlendPS2ManagerInstanceCallBack(SkinInstanceData *);
RxNodeDefinition *RxNodeDefinitionGetPS2MatBlend(void);

/* Build the material, object and manager pipelines for matrix blending. */
RwBool rpSkinMBPluginAttach(void)
{
    RwInt32 i;
    RxPipeline *pipeline;
    RxPipelineNode *node;

    for (i = 15; i >= 0; i--)
        vucode[i] = rpskinnulltransform;
    vucode[0] = rpskintrans;
    vucode[2] = rpcullskintrans;

    pipeline = RxPipelineCreate();
    if (pipeline) {
        RxLockedPipe *pipe = RxPipelineLock(pipeline);
        if (pipe) {
            RxNodeDefinition *instance = RxNodeDefinitionGetPS2MatInstance();
            RxNodeDefinition *bridge = RxNodeDefinitionGetPS2MatBridge();
            pipe = RxLockedPipeAddFragment(pipe, NULL, instance,
                                           RxNodeDefinitionGetPS2MatBlend(), bridge, NULL);
            node = RxPipelineFindNodeByName(pipe, instance->name, NULL, NULL);
            RxPipelineNodePS2MatInstanceGenerateCluster(node, &RxClPS2xyz, CL_XYZ);
            RxPipelineNodePS2MatInstanceGenerateCluster(node, &RxClPS2uv, CL_UV);
            RxPipelineNodePS2MatInstanceGenerateCluster(node, &RxClPS2rgba, CL_RGBA);
            RxPipelineNodePS2MatInstanceGenerateCluster(node, &RxClPS2normal, CL_NORMAL);
            RxPipelineNodePS2MatInstanceGenerateCluster(node, &RxClPS2user1, CL_USER1);
            RxPipelineNodePS2MatInstanceSetVUBufferSizes(node, SKIN_CLUSTERS,
                                                        STRIP_VERTICES, LIST_TRIANGLES);
            pipe = RxLockedPipeUnlock(pipe);
            if (!pipe) {
                printf("Error building pipe\n");
                return FALSE;
            }
            node = RxPipelineFindNodeByName(pipe, RxNodeDefinitionGetPS2MatBridge()->name,
                                            NULL, NULL);
            RxNodePS2MatBridgeSetVIFOffset(node, SKIN_VIF_OFFSET);
        }
        node = RxPipelineFindNodeByName(pipe, RxNodeDefinitionGetPS2MatBridge()->name, NULL, NULL);
        if (!RxNodePS2MatBridgeSetVU1CodeArray(node, vucode)) {
            printf("Failed to set vucode array\n");
            return FALSE;
        }
        MatBlend.material = pipe;
    }
    pipeline = RxPipelineCreate();
    if (pipeline) {
        RxLockedPipe *pipe = RxPipelineLock(pipeline);
        if (pipe) {
            pipe = RxLockedPipeAddFragment(pipe, NULL, RxNodeDefinitionGetPS2ObjAllInOne(rxOBJTYPE_ATOMIC),
                                           NULL);
            pipe = RxLockedPipeUnlock(pipe);
            if (pipe)
                MatBlend.object = pipe;
        }
    }
    pipeline = RxPipelineCreate();
    if (pipeline) {
        RxLockedPipe *pipe = RxPipelineLock(pipeline);
        if (pipe) {
            RxNodeDefinition *manager = RxNodeDefinitionGetPS2Manager(rxOBJTYPE_ATOMIC);
            pipe = RxLockedPipeAddFragment(pipe, NULL, manager, NULL);
            node = RxPipelineFindNodeByName(pipe, manager->name, NULL, NULL);
            RxPipelineNodePS2ManagerGenerateCluster(node, &RxClPS2xyz, CL_XYZ);
            RxPipelineNodePS2ManagerGenerateCluster(node, &RxClPS2uv, CL_UV);
            RxPipelineNodePS2ManagerGenerateCluster(node, &RxClPS2rgba, CL_RGBA);
            RxPipelineNodePS2ManagerGenerateCluster(node, &RxClPS2normal, CL_NORMAL);
            RxPipelineNodePS2ManagerGenerateCluster(node, &RxClPS2user1, CL_USER1);
            RxPipelineNodePS2ManagerSetVUBufferSizes(node, SKIN_CLUSTERS, STRIP_VERTICES, LIST_TRIANGLES);
            pipe = RxLockedPipeUnlock(pipe);
            if (pipe) {
                node = RxPipelineFindNodeByName(pipe, manager->name, NULL, NULL);
                if (!RxPipelineNodePS2ManagerSetVIFOffset(node, SKIN_VIF_OFFSET)) {
                    printf("Failed to set VIF offset\n");
                    return FALSE;
                }
                if (!RxPipelineNodePS2ManagerSetVU1CodeArray(node, vucode)) {
                    printf("Failed to set vucode array\n");
                    return FALSE;
                }
                RxPipelineNodePS2ManagerSetInstanceCallBack(node,
                    RxNodePS2MatBlendPS2ManagerInstanceCallBack);
                MatBlend.manager = pipe;
                return TRUE;
            }
        }
    }
    return FALSE;
}

/* Bind the pipelines and pack matrix addresses into the low halves of the weights. */
RwBool rpSkinMBInitAtomic(RpAtomic *atomic)
{
    RpSkin *skin;
    RwInt32 i;
    RpAtomicSetInstancePipeline(atomic, MatBlend.manager);
    RpGeometryForAllMaterials(atomic->geometry, RpMaterialSetRenderPipeline, MatBlend.material);
    skin = ATOMIC_SKIN(atomic);
    if (!skin)
        return FALSE;

    for (i = 0; i < skin->totalVertices; i++) {
        RwUInt32 weight;
        RwUInt8 index;

        weight = *(RwUInt32 *)&skin->pMatrixWeightsMap[i].w0;
        weight &= WEIGHT_MASK;
        index = ((RwUInt8 *)&skin->pMatrixIndexMap[i])[0];
        weight |= (index + 1) * QUADS_PER_MATRIX;
        *(RwUInt32 *)&skin->pMatrixWeightsMap[i].w0 = weight;

        weight = *(RwUInt32 *)&skin->pMatrixWeightsMap[i].w1;
        weight &= WEIGHT_MASK;
        index = ((RwUInt8 *)&skin->pMatrixIndexMap[i])[1];
        if (index == NO_BONE || skin->pMatrixWeightsMap[i].w1 == 0.0f)
            weight = 0;
        else
            weight |= (index + 1) * QUADS_PER_MATRIX;
        *(RwUInt32 *)&skin->pMatrixWeightsMap[i].w1 = weight;

        weight = *(RwUInt32 *)&skin->pMatrixWeightsMap[i].w2;
        weight &= WEIGHT_MASK;
        index = ((RwUInt8 *)&skin->pMatrixIndexMap[i])[2];
        if (index == NO_BONE || skin->pMatrixWeightsMap[i].w2 == 0.0f)
            weight = 0;
        else
            weight |= (index + 1) * QUADS_PER_MATRIX;
        *(RwUInt32 *)&skin->pMatrixWeightsMap[i].w2 = weight;

        weight = *(RwUInt32 *)&skin->pMatrixWeightsMap[i].w3;
        weight &= WEIGHT_MASK;
        index = ((RwUInt8 *)&skin->pMatrixIndexMap[i])[3];
        if (index == NO_BONE || skin->pMatrixWeightsMap[i].w3 == 0.0f)
            weight = 0;
        else
            weight |= (index + 1) * QUADS_PER_MATRIX;
        *(RwUInt32 *)&skin->pMatrixWeightsMap[i].w3 = weight;
    }
    skin->pPlatformData = NULL;
    return TRUE;
}

/* Refresh the weight cluster and upload the matrices with EE pcpyld DMA tags. */
static RwBool CoreMatBlendFunc(RxPS2Mesh *meshData, RxPS2DMASessionRecord *session,
                               RpSkinVector *weights)
{
    RpMesh *mesh = meshData->mesh;
    SkinResource *resource = (SkinResource *)*meshData->cacheEntryRef;
    RpSkin *skin = ATOMIC_SKIN(session->sourceObject.atomic);
    RwInt32 i, numBones;
    RwUInt128 *matrix;
    RwUInt32 unpack;
    RwUInt64 commands, countTag;
    RwUInt128 tag;

    if (session->serialNum != resource->serialNum) {
        RwMatrixWeights *map = skin->pMatrixWeightsMap;
        RxVertexIndex *indices = mesh->indices;
        RwInt32 count = mesh->numIndices;
        for (i = 0; i < count; i++, weights++, indices++) {
            weights->x = map[*indices].w0;
            weights->y = map[*indices].w1;
            weights->z = map[*indices].w2;
            weights->w = map[*indices].w3;
        }
    }
    numBones = skin->numBones;
    sweFinaliseOpenLocalPkt(SKIN_PACKET, -(numBones * QUADS_PER_MATRIX + 2));
    if (!sweLocalPacket)
        return FALSE;
    unpack = CL_V4_32 | (numBones * QUADS_PER_MATRIX << 16) | SKIN_MATRIX_BASE;
    commands = ((RwUInt64)unpack << 32) | VIF_STCYCL_4_4;
    countTag = DMA_CNT | (numBones * QUADS_PER_MATRIX);
    tag = packTag(countTag, commands);
    *sweLocalPacket++ = tag;
    matrix = (RwUInt128 *)skin->pCurrentSkeleton->pMatrixArray;
    for (i = 0; i < numBones; i++, matrix += QUADS_PER_MATRIX) {
        tag = matrix[0];
        *sweLocalPacket++ = tag;
        tag = matrix[1];
        *sweLocalPacket++ = tag;
        tag = matrix[2];
        *sweLocalPacket++ = tag;
        tag = matrix[3];
        *sweLocalPacket++ = tag;
    }
    tag = packTag(DMA_END, 0);
    *sweLocalPacket++ = tag;
    sweFinaliseOpenLocalPkt(TRUE, 0);
    return TRUE;
}

/* Consume the three required clusters and pass the embedded packet downstream. */
static RwBool SkinMatBlendNodeBody(RxPipelineNode *node, const RxPipelineNodeParam *params)
{
    RxPipeline *pipe;
    RxPacket *packet = NULL;
    RxCluster *session, *mesh, *weights;

    if (gExecCtx.pipeline->embeddedPacketState == rxPKST_PENDING) {
        packet = gExecCtx.pipeline->embeddedPacket;
        gExecCtx.pipeline->embeddedPacketState = rxPKST_INUSE;
    }
    session = skinInputCluster(packet, 0);
    mesh = skinInputCluster(packet, 1);
    weights = skinInputCluster(packet, 2);
    CoreMatBlendFunc(mesh->currentData, session->currentData, weights->currentData);

    pipe = gExecCtx.pipeline;
    if (gExecCtx.exitCode) {
        RxPipelineNode *next = _rxEmbeddedPacketBetweenNodes(pipe, node, 0);
        if (next && !next->nodeDef->nodeMethods.nodeBody(next, &gExecCtx.params))
            gExecCtx.exitCode = FALSE;
    }
    if (pipe->embeddedPacketState > rxPKST_UNUSED) {
        pipe->embeddedPacketState = rxPKST_INUSE;
        _rxPacketDestroy(pipe->embeddedPacket);
    }
    return TRUE;
}

/* Adapt the manager's instance callback arguments to the blend routine. */
RwBool RxNodePS2MatBlendPS2ManagerInstanceCallBack(SkinInstanceData *data)
{
    return CoreMatBlendFunc(data->mesh, data->session, data->weights);
}

/* Select lighting on the atomic manager node. */
RwBool RpSkinSetPS2Lighting(RwBool lighting)
{
    RxNodeDefinition *manager = RxNodeDefinitionGetPS2Manager(rxOBJTYPE_ATOMIC);
    RxPipelineNode *node = RxPipelineFindNodeByName(MatBlend.manager, manager->name, NULL, NULL);
    return RxPipelineNodePS2ObjAllInOneSetLighting(node, lighting);
}

/* Release each pipeline in reverse order of creation. */
void rpSkinMBPipelineDestroy(void)
{
    if (MatBlend.manager) {
        _rxPipelineDestroy(MatBlend.manager);
        MatBlend.manager = NULL;
    }
    if (MatBlend.object) {
        _rxPipelineDestroy(MatBlend.object);
        MatBlend.object = NULL;
    }
    if (MatBlend.material) {
        _rxPipelineDestroy(MatBlend.material);
        MatBlend.material = NULL;
    }
}

/* Describe the node's three required inputs and single output. */
RxNodeDefinition *RxNodeDefinitionGetPS2MatBlend(void)
{
    static RxClusterRef nodeClusters[] = {
        { &RxClPS2DMASessionRecord, rxCLALLOWABSENT, 0 },
        { &RxClPS2Mesh, rxCLALLOWABSENT, 0 },
        { &RxClPS2user1, rxCLALLOWABSENT, 0 }
    };
    static RxClusterValidityReq nodeReqs[] = {
        rxCLREQ_REQUIRED, rxCLREQ_REQUIRED, rxCLREQ_REQUIRED
    };
    static RxClusterValid nodeOut1[] = { rxCLVALID_VALID, rxCLVALID_VALID, rxCLVALID_VALID };
    static RwChar _DefaultOutput[] = "DefaultOutput";
    static RxOutputSpec nodeOuts[] = { { _DefaultOutput, nodeOut1, rxCLVALID_NOCHANGE } };
    static RwChar _PS2MatBridge_csl[] = "PS2MatBlend.csl";
    static RxNodeDefinition nodePS2MatBlendCSL = {
        _PS2MatBridge_csl, { SkinMatBlendNodeBody },
        { 3, nodeClusters, nodeReqs, 1, nodeOuts }, 0, rxNODEDEFCONST, 0
    };
    return &nodePS2MatBlendCSL;
}
