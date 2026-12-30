#include "rwprivate.h"

rwImmediGlobals *gRwIm3DGlobals = NULL;
RwModuleInfo rxImmediModule = { 0, 0 };

#define IM3D_MAX_VERTICES 65536

/* Submit the caller's indices, trimming incomplete list primitives. */
RwBool RwIm3DRenderIndexedPrimitive(RwPrimitiveType primType, RwImVertexIndex *indices, RwInt32 numIndices)
{
    RwBool active = IM3D->curPool.elements != NULL;

    if (active)
    {
        rwIm3DPoolStash *stash = &IM3D->curPool.stash;
        stash->pipeline = NULL;
        stash->primType = primType;
        stash->indices = indices;
        stash->numIndices = numIndices;

        switch (primType)
        {
        case rwPRIMTYPETRILIST:
            stash->pipeline = IM3D->im3DRenderPipelines.triList;
            stash->numIndices = numIndices - numIndices % 3;
            break;
        case rwPRIMTYPETRIFAN:
            stash->pipeline = IM3D->im3DRenderPipelines.triFan;
            break;
        case rwPRIMTYPETRISTRIP:
            stash->pipeline = IM3D->im3DRenderPipelines.triStrip;
            break;
        case rwPRIMTYPELINELIST:
            stash->pipeline = IM3D->im3DRenderPipelines.lineList;
            stash->numIndices = (numIndices / 2) * 2;
            break;
        case rwPRIMTYPEPOLYLINE:
            stash->pipeline = IM3D->im3DRenderPipelines.polyLine;
            break;
        default:
            CORE_ERROR((E_RX_INVALIDPRIMTYPE, primType));
            break;
        }
        if (RxPipelineExecute(stash->pipeline, stash, FALSE))
            return TRUE;
    }
    else
    {
        CORE_ERROR((E_RX_IM3DNOTACTIVE));
    }
    return FALSE;
}

/* Submit the current vertices in their original order. */
RwBool RwIm3DRenderPrimitive(RwPrimitiveType primType)
{
    RwBool active = IM3D->curPool.elements != NULL;
    RxHeapGetGlobalHeap();

    if (active)
    {
        rwIm3DPoolStash *stash = &IM3D->curPool.stash;
        stash->pipeline = NULL;
        stash->primType = primType;
        stash->indices = NULL;
        stash->numIndices = IM3D->curPool.numElements;

        switch (primType)
        {
        case rwPRIMTYPETRILIST:
            stash->pipeline = IM3D->im3DRenderPipelines.triList;
            break;
        case rwPRIMTYPETRIFAN:
            stash->pipeline = IM3D->im3DRenderPipelines.triFan;
            break;
        case rwPRIMTYPETRISTRIP:
            stash->pipeline = IM3D->im3DRenderPipelines.triStrip;
            break;
        case rwPRIMTYPELINELIST:
            stash->pipeline = IM3D->im3DRenderPipelines.lineList;
            break;
        case rwPRIMTYPEPOLYLINE:
            stash->pipeline = IM3D->im3DRenderPipelines.polyLine;
            break;
        default:
            CORE_ERROR((E_RX_INVALIDPRIMTYPE, primType));
            break;
        }
        if (RxPipelineExecute(stash->pipeline, stash, FALSE))
            return TRUE;
    }
    else
    {
        CORE_ERROR((E_RX_IM3DNOTACTIVE));
    }
    return FALSE;
}

/* Install a render pipeline or restore the platform or generic default. */
RxPipeline *RwIm3DSetRenderPipeline(RxPipeline *pipe, RwPrimitiveType primType)
{
    if (pipe)
    {
        switch (primType)
        {
        case rwPRIMTYPETRILIST:
            IM3D->im3DRenderPipelines.triList = pipe;
            return pipe;
        case rwPRIMTYPETRIFAN:
            IM3D->im3DRenderPipelines.triFan = pipe;
            return pipe;
        case rwPRIMTYPETRISTRIP:
            IM3D->im3DRenderPipelines.triStrip = pipe;
            return pipe;
        case rwPRIMTYPELINELIST:
            IM3D->im3DRenderPipelines.lineList = pipe;
            return pipe;
        case rwPRIMTYPEPOLYLINE:
            IM3D->im3DRenderPipelines.polyLine = pipe;
            return pipe;
        case rwPRIMTYPEPOINTLIST:
            IM3D->im3DRenderPipelines.pointList = pipe;
            return pipe;
        default:
            CORE_ERROR((E_RX_INVALIDPRIMTYPE, primType));
            break;
        }
    }
    else
    {
        switch (primType)
        {
        case rwPRIMTYPETRILIST:
            if (IM3D->platformIm3DRenderPipelines.triList)
                IM3D->im3DRenderPipelines.triList = IM3D->platformIm3DRenderPipelines.triList;
            else
                IM3D->im3DRenderPipelines.triList = IM3D->genericIm3DRenderPipelines.triList;
            return IM3D->im3DRenderPipelines.triList;
        case rwPRIMTYPETRIFAN:
            if (IM3D->platformIm3DRenderPipelines.triFan)
                IM3D->im3DRenderPipelines.triFan = IM3D->platformIm3DRenderPipelines.triFan;
            else
                IM3D->im3DRenderPipelines.triFan = IM3D->genericIm3DRenderPipelines.triFan;
            return IM3D->im3DRenderPipelines.triFan;
        case rwPRIMTYPETRISTRIP:
            if (IM3D->platformIm3DRenderPipelines.triStrip)
                IM3D->im3DRenderPipelines.triStrip = IM3D->platformIm3DRenderPipelines.triStrip;
            else
                IM3D->im3DRenderPipelines.triStrip = IM3D->genericIm3DRenderPipelines.triStrip;
            return IM3D->platformIm3DRenderPipelines.triStrip;
        case rwPRIMTYPELINELIST:
            if (IM3D->platformIm3DRenderPipelines.lineList)
                IM3D->im3DRenderPipelines.lineList = IM3D->platformIm3DRenderPipelines.lineList;
            else
                IM3D->im3DRenderPipelines.lineList = IM3D->genericIm3DRenderPipelines.lineList;
            return IM3D->platformIm3DRenderPipelines.lineList;
        case rwPRIMTYPEPOLYLINE:
            if (IM3D->platformIm3DRenderPipelines.polyLine)
                IM3D->im3DRenderPipelines.polyLine = IM3D->platformIm3DRenderPipelines.polyLine;
            else
                IM3D->im3DRenderPipelines.polyLine = IM3D->genericIm3DRenderPipelines.polyLine;
            return IM3D->platformIm3DRenderPipelines.polyLine;
        case rwPRIMTYPEPOINTLIST:
            if (IM3D->platformIm3DRenderPipelines.pointList)
                IM3D->im3DRenderPipelines.pointList = IM3D->platformIm3DRenderPipelines.pointList;
            else
                IM3D->im3DRenderPipelines.pointList = IM3D->genericIm3DRenderPipelines.pointList;
            return IM3D->platformIm3DRenderPipelines.pointList;
        default:
            CORE_ERROR((E_RX_INVALIDPRIMTYPE, primType));
            break;
        }
    }
    return NULL;
}

/* Build the triangle pipeline and connect the unindexed and invalid outputs. */
static RxPipeline *Im3DCreateGenericTriRenderPipeline(void)
{
    RxPipeline *pipe = RxPipelineCreate();
    if (pipe)
    {
        RxLockedPipe *locked = RxPipelineLock(pipe);
        if (locked)
        {
            RxPipelineNode *setup, *mangle, *cull;
            locked = RxLockedPipeAddFragment(locked, NULL,
                RxNodeDefinitionGetImmRenderSetup(),
                RxNodeDefinitionGetImmMangleTriangleIndices(),
                RxNodeDefinitionGetCullTriangle(),
                RxNodeDefinitionGetClipTriangle(),
                RxNodeDefinitionGetSubmitTriangle(), NULL);

            setup = RxPipelineFindNodeByName(locked, "ImmRenderSetup.csl", NULL, NULL);
            mangle = RxPipelineFindNodeByName(locked, "ImmMangleTriangleIndices.csl", NULL, NULL);
            locked = RxLockedPipeAddPath(locked,
                RxPipelineNodeFindOutputByName(setup, "ImmRenderSetupOutUnindexed"),
                RxPipelineNodeFindInput(mangle));

            cull = RxPipelineFindNodeByName(locked, "CullTriangle.csl", NULL, NULL);
            locked = RxLockedPipeAddPath(locked,
                RxPipelineNodeFindOutputByName(mangle, "ImmRenderSetupInvalidOut"),
                RxPipelineNodeFindInput(cull));
            pipe = RxLockedPipeUnlock(locked);
            if (pipe)
                return pipe;
        }
        _rxPipelineDestroy(pipe);
    }
    return NULL;
}

/* Build the line pipeline and connect the unindexed and invalid outputs. */
static RxPipeline *Im3DCreateGenericLineRenderPipeline(void)
{
    RxPipeline *pipe = RxPipelineCreate();
    if (pipe)
    {
        RxLockedPipe *locked = RxPipelineLock(pipe);
        if (locked)
        {
            RxPipelineNode *setup, *mangle, *clip;
            locked = RxLockedPipeAddFragment(locked, NULL,
                RxNodeDefinitionGetImmRenderSetup(),
                RxNodeDefinitionGetImmMangleLineIndices(),
                RxNodeDefinitionGetClipLine(),
                RxNodeDefinitionGetSubmitLine(), NULL);

            setup = RxPipelineFindNodeByName(locked, "ImmRenderSetup.csl", NULL, NULL);
            mangle = RxPipelineFindNodeByName(locked, "ImmMangleLineIndices.csl", NULL, NULL);
            locked = RxLockedPipeAddPath(locked,
                RxPipelineNodeFindOutputByName(setup, "ImmRenderSetupOutUnindexed"),
                RxPipelineNodeFindInput(mangle));

            clip = RxPipelineFindNodeByName(locked, "ClipLine.csl", NULL, NULL);
            locked = RxLockedPipeAddPath(locked,
                RxPipelineNodeFindOutputByName(mangle, "ImmRenderSetupInvalidOut"),
                RxPipelineNodeFindInput(clip));
            pipe = RxLockedPipeUnlock(locked);
            if (pipe)
                return pipe;
        }
        _rxPipelineDestroy(pipe);
    }
    return NULL;
}

/* Release each shared render pipeline once and clear its aliases. */
static void Im3DDestroyGenericRenderPipelines(void)
{
    IM3D->im3DRenderPipelines.triList = NULL;
    IM3D->im3DRenderPipelines.triFan = NULL;
    IM3D->im3DRenderPipelines.triStrip = NULL;
    if (IM3D->genericIm3DRenderPipelines.triList)
        _rxPipelineDestroy(IM3D->genericIm3DRenderPipelines.triList);
    IM3D->genericIm3DRenderPipelines.triList = NULL;
    IM3D->genericIm3DRenderPipelines.triFan = NULL;
    IM3D->genericIm3DRenderPipelines.triStrip = NULL;

    IM3D->im3DRenderPipelines.lineList = NULL;
    IM3D->im3DRenderPipelines.polyLine = NULL;
    if (IM3D->genericIm3DRenderPipelines.lineList)
        _rxPipelineDestroy(IM3D->genericIm3DRenderPipelines.lineList);
    IM3D->genericIm3DRenderPipelines.lineList = NULL;
    IM3D->genericIm3DRenderPipelines.polyLine = NULL;
}

/* Assemble the transform, instance and stash stages. */
static __inline__ RwBool createTransformPipeline(void)
{
    RwBool success = TRUE;
    RxPipeline *pipe = RxPipelineCreate();

    if (pipe)
    {
        RxLockedPipe *locked = RxPipelineLock(pipe);
        if (locked && (pipe = RxLockedPipeUnlock(RxLockedPipeAddFragment(locked, NULL,
                RxNodeDefinitionGetImmInstance(), RxNodeDefinitionGetTransform(),
                RxNodeDefinitionGetImmStash(), NULL))) != NULL)
        {
            IM3D->genericIm3DTransformPipeline = pipe;
            IM3D->im3DTransformPipeline = pipe;
        }
        else
        {
            success = FALSE;
            _rxPipelineDestroy(pipe);
        }
    }
    else
        success = FALSE;
    return success;
}

/* Share one generic pipeline among all primitives of the same family. */
static __inline__ RwBool createRenderPipelines(void)
{
    rwIm3DRenderPipelines *pipes = &IM3D->genericIm3DRenderPipelines;
    RxPipeline *tri, *line;
    RwBool success;

    pipes->triList = NULL;
    pipes->triFan = NULL;
    pipes->triStrip = NULL;
    pipes->lineList = NULL;
    pipes->polyLine = NULL;
    pipes->pointList = NULL;
    tri = Im3DCreateGenericTriRenderPipeline();
    line = Im3DCreateGenericLineRenderPipeline();
    if (tri && line)
    {
        pipes->triList = tri;
        pipes->triFan = tri;
        pipes->triStrip = tri;
        pipes->lineList = line;
        pipes->polyLine = line;
        pipes = &IM3D->im3DRenderPipelines;
        pipes->triList = tri;
        pipes->triFan = tri;
        pipes->triStrip = tri;
        pipes->lineList = line;
        pipes->polyLine = line;
        pipes->pointList = NULL;
        success = TRUE;
    }
    else
    {
        success = FALSE;
        Im3DDestroyGenericRenderPipelines();
    }
    return success;
}

/* Unwind the platform stages before freeing the generic pipelines. */
static __inline__ void destroyPipelines(void)
{
    rwIm3DDestroyPlatformRenderPipelines(&IM3D->platformIm3DRenderPipelines);
    rwIm3DDestroyPlatformTransformPipeline(&IM3D->platformIm3DTransformPipeline);
    Im3DDestroyGenericRenderPipelines();
    IM3D->im3DTransformPipeline = NULL;
    if (IM3D->genericIm3DTransformPipeline)
    {
        _rxPipelineDestroy(IM3D->genericIm3DTransformPipeline);
        IM3D->genericIm3DTransformPipeline = NULL;
    }
}

/* Initialize the immediate mode plugin and create its pipelines. */
void *_rwIm3DOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    rxImmediModule.numInstances++;
    rxImmediModule.globalsOffset = offset;
    gRwIm3DGlobals = IM3D;
    memset(IM3D, 0, sizeof(*IM3D));

    if (createTransformPipeline() && createRenderPipelines() &&
        rwIm3DCreatePlatformTransformPipeline(&IM3D->platformIm3DTransformPipeline) &&
        rwIm3DCreatePlatformRenderPipelines(&IM3D->platformIm3DRenderPipelines))
        return instance;

    destroyPipelines();
    rxImmediModule.numInstances--;
    return NULL;
}

/* Release the immediate mode plugin's resources. */
void *_rwIm3DClose(void *instance, RwInt32 offset, RwInt32 size)
{
    destroyPipelines();
    rxImmediModule.numInstances--;
    return instance;
}

/* Return the current immediate mode vertex pool. */
rwIm3DPool *RwIm3DGetPool(void)
{
    return &IM3D->curPool;
}

/* Bind the caller's vertices and run the current transform pipeline. */
void *RwIm3DTransform(RwIm3DVertex *pVerts, RwUInt32 numVerts, RwMatrix *ltm, RwUInt32 flags)
{
    if (numVerts > IM3D_MAX_VERTICES)
    {
        CORE_ERROR((E_RX_TOOMANYVERTS));
    }
    else
    {
        RxPipeline *pipeline;
        IM3D->curPool.elements = pVerts;
        IM3D->curPool.stride = sizeof(RwIm3DVertex);
        IM3D->curPool.numElements = numVerts;
        IM3D->curPool.stash.ltm = ltm;
        IM3D->curPool.stash.flags = flags | rwIM3D_VERTEXXYZ | rwIM3D_VERTEXRGBA;

        pipeline = RxPipelineExecute(IM3D->im3DTransformPipeline, &IM3D->curPool, TRUE);
        if (pipeline)
            return pVerts;
    }
    return NULL;
}

/* Clear the pool if a transform has supplied vertices. */
RwBool RwIm3DEnd(void)
{
    RwBool success;
    if (IM3D->curPool.elements)
    {
        memset(&IM3D->curPool, 0, sizeof(IM3D->curPool));
        success = TRUE;
    }
    else
        success = FALSE;
    return success;
}

/* Render one line using temporary indices in the pipeline heap. */
RwBool RwIm3DRenderLine(RwInt32 first, RwInt32 second)
{
    RxHeap *heap = RxHeapGetGlobalHeap();

    if (IM3D->curPool.elements)
    {
        rwIm3DPoolStash *stash = &IM3D->curPool.stash;

        stash->pipeline = IM3D->im3DRenderPipelines.lineList;
        stash->primType = rwPRIMTYPELINELIST;
        stash->indices = NULL;
        stash->numIndices = 2;
        stash->indices = RxHeapAlloc(heap, 2 * sizeof(RxVertexIndex));
        stash->indices[0] = first;
        stash->indices[1] = second;
        if (RxPipelineExecute(stash->pipeline, stash, FALSE))
        {
            RxHeapFree(heap, stash->indices);
            return TRUE;
        }
        RxHeapFree(heap, stash->indices);
    }
    else
    {
        CORE_ERROR((E_RX_IM3DNOTACTIVE));
    }
    return FALSE;
}

/* Render one triangle using temporary indices in the pipeline heap. */
RwBool RwIm3DRenderTriangle(RwInt32 first, RwInt32 second, RwInt32 third)
{
    RwBool active = IM3D->curPool.elements != NULL;
    RxHeap *heap = RxHeapGetGlobalHeap();

    if (active)
    {
        rwIm3DPoolStash *stash = &IM3D->curPool.stash;

        stash->pipeline = IM3D->im3DRenderPipelines.triList;
        stash->primType = rwPRIMTYPETRILIST;
        stash->indices = NULL;
        stash->numIndices = 3;
        stash->indices = RxHeapAlloc(heap, 3 * sizeof(RxVertexIndex));
        stash->indices[0] = first;
        stash->indices[1] = second;
        stash->indices[2] = third;
        if (RxPipelineExecute(stash->pipeline, stash, FALSE))
        {
            RxHeapFree(heap, stash->indices);
            return TRUE;
        }
        RxHeapFree(heap, stash->indices);
    }
    else
    {
        CORE_ERROR((E_RX_IM3DNOTACTIVE));
    }
    return FALSE;
}

/* Return the generic transform pipeline. */
RxPipeline *RwIm3DGetGenericTransformPipeline(void)
{
    return IM3D->genericIm3DTransformPipeline;
}

/* Look up the generic render pipeline for a primitive. */
RxPipeline *RwIm3DGetGenericRenderPipeline(RwPrimitiveType primType)
{
    switch (primType)
    {
    case rwPRIMTYPETRILIST:
        return IM3D->genericIm3DRenderPipelines.triList;
    case rwPRIMTYPETRISTRIP:
        return IM3D->genericIm3DRenderPipelines.triStrip;
    case rwPRIMTYPETRIFAN:
        return IM3D->genericIm3DRenderPipelines.triFan;
    case rwPRIMTYPELINELIST:
        return IM3D->genericIm3DRenderPipelines.lineList;
    case rwPRIMTYPEPOLYLINE:
        return IM3D->genericIm3DRenderPipelines.polyLine;
    default:
        CORE_ERROR((E_RX_INVALIDPRIMTYPE, primType));
        return NULL;
    }
}

/* Return the active transform pipeline. */
RxPipeline *RwIm3DGetTransformPipeline(void)
{
    return IM3D->im3DTransformPipeline;
}

/* Look up the active render pipeline for a primitive. */
RxPipeline *RwIm3DGetRenderPipeline(RwPrimitiveType primType)
{
    RxPipeline *pipe = NULL;
    switch (primType)
    {
    case rwPRIMTYPETRILIST:
        pipe = IM3D->im3DRenderPipelines.triList;
        break;
    case rwPRIMTYPETRIFAN:
        pipe = IM3D->im3DRenderPipelines.triFan;
        break;
    case rwPRIMTYPETRISTRIP:
        pipe = IM3D->im3DRenderPipelines.triStrip;
        break;
    case rwPRIMTYPELINELIST:
        pipe = IM3D->im3DRenderPipelines.lineList;
        break;
    case rwPRIMTYPEPOLYLINE:
        pipe = IM3D->im3DRenderPipelines.polyLine;
        break;
    case rwPRIMTYPEPOINTLIST:
        pipe = IM3D->im3DRenderPipelines.pointList;
        break;
    default:
        CORE_ERROR((E_RX_INVALIDPRIMTYPE, primType));
        break;
    }
    return pipe;
}

/* Install a transform pipeline or fall back to the default. */
RxPipeline *RwIm3DSetTransformPipeline(RxPipeline *pipe)
{
    if (pipe)
        IM3D->im3DTransformPipeline = pipe;
    else
    {
        if (IM3D->platformIm3DTransformPipeline)
            IM3D->im3DTransformPipeline = IM3D->platformIm3DTransformPipeline;
        else
            IM3D->im3DTransformPipeline = IM3D->genericIm3DTransformPipeline;
    }
    return IM3D->im3DTransformPipeline;
}
