#include "rwprivate.h"

#define IN_MESH_STATE 0
#define IN_INDICES    1
#define OUT_DEFAULT   0

/* Expand fans and strips into independent triangles, creating indices when needed. */
static RwBool _ImmMangleTriangleIndicesNode(RxPipelineNode *node, const RxPipelineNodeParam *params)
{
    RxPacket *packet = receivePacket();
    RxCluster *meshes = RxClusterLockWrite(packet, IN_MESH_STATE, node);
    RxMeshStateVector *mesh = meshes->currentData;
    RxCluster *indices = readCluster(packet, IN_INDICES);
    RwUInt32 count = indices->numUsed;
    RwUInt32 i, total;
    RxVertexIndex *dst;

    /* Even the failure paths use the first output in this build. */
    if (!count)
    {
        indices = RxClusterLockWrite(packet, IN_INDICES, node);
        switch (mesh->PrimType)
        {
        case rwPRIMTYPETRILIST:
            count = mesh->NumElements * 3;
            indices = RxClusterInitializeData(indices, count, sizeof(RxVertexIndex));
            dst = indices->currentData;
            for (i = 0; i < count; i++)
                *dst++ = i;
            indices->numUsed = count;
            break;

        case rwPRIMTYPETRIFAN:
            count = mesh->NumElements * 3;
            indices = RxClusterInitializeData(indices, count, sizeof(RxVertexIndex));
            dst = indices->currentData;
            for (i = 0; i < mesh->NumElements; i++)
            {
                *dst++ = 0;
                *dst++ = i + 1;
                *dst++ = i + 2;
            }
            indices->numUsed = count;
            mesh->PrimType = rwPRIMTYPETRILIST;
            break;

        case rwPRIMTYPETRISTRIP:
            count = mesh->NumElements * 3;
            indices = RxClusterInitializeData(indices, count, sizeof(RxVertexIndex));
            dst = indices->currentData;
            for (i = 0; i < mesh->NumElements; i++)
            {
                *dst++ = i + (i & 1);
                *dst++ = i + ((i & 1) ^ 1);
                *dst++ = i + 2;
            }
            indices->numUsed = count;
            mesh->PrimType = rwPRIMTYPETRILIST;
            break;

        default:
            dispatchPacket(node, OUT_DEFAULT);
            return FALSE;
        }
    }
    else
    {
        RxVertexIndex *src;
        switch (mesh->PrimType)
        {
        case rwPRIMTYPETRILIST:
            break;

        case rwPRIMTYPETRIFAN:
        {
            RxVertexIndex center;
            total = count - 2;
            src = (RxVertexIndex *)CLUSTER_AT(indices, count - 2);
            center = *(RxVertexIndex *)indices->currentData;
            dst = RxHeapAlloc(params->heap, total * 3 * sizeof(RxVertexIndex));
            indices = RxClusterSetData(indices, dst, sizeof(RxVertexIndex), total * 3);
            dst = (RxVertexIndex *)CLUSTER_AT(indices, (count - 3) * 3);
            for (i = 0; i < total; i++)
            {
                dst[2] = src[1];
                dst[1] = src[0];
                dst[0] = center;
                src--;
                dst -= 3;
            }
            indices->numUsed = total * 3;
            mesh->PrimType = rwPRIMTYPETRILIST;
            break;
        }

        case rwPRIMTYPETRISTRIP:
        {
            RwUInt32 parity;
            total = count - 2;
            src = (RxVertexIndex *)CLUSTER_AT(indices, count - 3);
            dst = RxHeapAlloc(params->heap, total * 3 * sizeof(RxVertexIndex));
            indices = RxClusterSetData(indices, dst, sizeof(RxVertexIndex), total * 3);
            dst = (RxVertexIndex *)CLUSTER_AT(indices, (count - 3) * 3);
            parity = total & 1;
            for (i = 0; i < total; i++)
            {
                RxVertexIndex second = src[parity];
                RxVertexIndex first = src[parity ^ 1];
                dst[2] = src[2];
                dst[1] = second;
                dst[0] = first;
                parity ^= 1;
                src--;
                dst -= 3;
            }
            indices->numUsed = total * 3;
            mesh->PrimType = rwPRIMTYPETRILIST;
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

/* Describe the ImmMangleTriangleIndices node and its cluster requirements. */
RxNodeDefinition *RxNodeDefinitionGetImmMangleTriangleIndices(void)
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
    static RwChar _ImmMangleTriangleIndices_csl[] = "ImmMangleTriangleIndices.csl";
    static RxNodeDefinition nodeImmMangleTriangleIndicesCSL = {
        _ImmMangleTriangleIndices_csl, { _ImmMangleTriangleIndicesNode },
        { 2, N1clofinterest, N1inputreqs, 2, N1outputs },
        0, rxNODEDEFCONST, 0
    };

    return &nodeImmMangleTriangleIndicesCSL;
}
