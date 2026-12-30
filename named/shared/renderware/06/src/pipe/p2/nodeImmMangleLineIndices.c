#include "rwprivate.h"

#define IN_MESH_STATE 0
#define IN_INDICES    1
#define OUT_DEFAULT   0

/* Expand polylines into independent lines, creating indices when needed. */
static RwBool _ImmMangleLineIndicesNode(RxPipelineNode *node, const RxPipelineNodeParam *params)
{
    RxPacket *packet = receivePacket();
    RxCluster *meshes = RxClusterLockWrite(packet, IN_MESH_STATE, node);
    RxMeshStateVector *mesh = meshes->currentData;
    RxCluster *indices = readCluster(packet, IN_INDICES);
    RwUInt32 i, total;
    RxVertexIndex *dst;

    /* Even the failure paths use the first output in this build. */
    if (!indices->numUsed)
    {
        RwUInt32 count;
        indices = RxClusterLockWrite(packet, IN_INDICES, node);
        if (mesh->PrimType == rwPRIMTYPELINELIST)
        {
            count = mesh->NumElements * 2;
            indices = RxClusterInitializeData(indices, count, sizeof(RxVertexIndex));
            dst = indices->currentData;
            for (i = 0; i < count; i++)
                *dst++ = i;
            indices->numUsed = count;
        }
        else if (mesh->PrimType == rwPRIMTYPEPOLYLINE)
        {
            count = mesh->NumElements * 2;
            indices = RxClusterInitializeData(indices, count, sizeof(RxVertexIndex));
            dst = indices->currentData;
            for (i = 0; i < mesh->NumElements; i++)
            {
                *dst++ = i;
                *dst++ = i + 1;
            }
            indices->numUsed = count;
            mesh->PrimType = rwPRIMTYPELINELIST;
        }
        else
        {
            dispatchPacket(node, OUT_DEFAULT);
            return FALSE;
        }
    }
    else
    {
        RwUInt32 count = indices->numUsed;
        RxVertexIndex *src;
        switch (mesh->PrimType)
        {
        case rwPRIMTYPELINELIST:
            break;

        case rwPRIMTYPEPOLYLINE:
        {
            RwUInt32 last = count - 2;
            src = (RxVertexIndex *)CLUSTER_AT(indices, last);
            total = count - 1;
            dst = RxHeapAlloc(params->heap, total * 2 * sizeof(RxVertexIndex));
            indices = RxClusterSetData(indices, dst, sizeof(RxVertexIndex), total * 2);
            dst = (RxVertexIndex *)CLUSTER_AT(indices, last * 2);
            for (i = 0; i < total; i++)
            {
                dst[1] = src[1];
                dst[0] = src[0];
                src--;
                dst -= 2;
            }
            indices->numUsed = total * 2;
            mesh->PrimType = rwPRIMTYPELINELIST;
            break;
        }

        default:
            dispatchPacket(node, OUT_DEFAULT);
            return FALSE;
        }
    }
    dispatchPacket(node, OUT_DEFAULT);
    return TRUE;
}

/* Describe the ImmMangleLineIndices node and its cluster requirements. */
RxNodeDefinition *RxNodeDefinitionGetImmMangleLineIndices(void)
{
    static RxClusterRef N1clofinterest[] = {
        { &RxClMeshState, rxCLALLOWABSENT, 0 },
        { &RxClIndices, rxCLALLOWABSENT, 0 }
    };
    static RxClusterValidityReq N1inputreqs[] = {
        rxCLREQ_REQUIRED, rxCLREQ_OPTIONAL
    };
    static RxClusterValid N1outValid[] = {
        rxCLVALID_VALID, rxCLVALID_VALID
    };
    static RxClusterValid N1outInvalid[] = {
        rxCLVALID_VALID, rxCLVALID_VALID
    };
    static RwChar _ImmRenderSetupOut[] = "ImmRenderSetupOut";
    static RwChar _ImmRenderSetupInvalidOut[] = "ImmRenderSetupInvalidOut";
    static RxOutputSpec N1outputs[] = {
        { _ImmRenderSetupOut, N1outValid, rxCLVALID_NOCHANGE },
        { _ImmRenderSetupInvalidOut, N1outInvalid, rxCLVALID_NOCHANGE }
    };
    static RwChar _ImmMangleLineIndices_csl[] = "ImmMangleLineIndices.csl";
    static RxNodeDefinition nodeImmMangleLineIndicesCSL = {
        _ImmMangleLineIndices_csl, { _ImmMangleLineIndicesNode },
        { 2, N1clofinterest, N1inputreqs, 2, N1outputs },
        0, rxNODEDEFCONST, 0
    };

    return &nodeImmMangleLineIndicesCSL;
}
