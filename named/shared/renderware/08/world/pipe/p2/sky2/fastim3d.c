#include "rwprivate.h"

static RwBool PS2Im3DFastTransformNodeBody(RxPipelineNode *, const RxPipelineNodeParam *);

/* Build the Im3D manager pipeline. */
static RxPipeline *_fastIm3DRenderPipeCreate(void)
{
    RxPipeline *pipe = RxPipelineCreate();
    if (pipe) {
        RxLockedPipe *locked = RxPipelineLock(pipe);
        if (locked) {
            RxNodeDefinition *instance = RxNodeDefinitionGetPS2Manager(rxOBJTYPE_IM3D);
            RxPipelineNode *node;

            locked = RxLockedPipeAddFragment(locked, NULL, instance, NULL);
            node = RxPipelineFindNodeByName(locked, instance->name, NULL, NULL);
            RxPipelineNodePS2ManagerGenerateCluster(node, &RxClPS2xyz, CL_XYZ);
            RxPipelineNodePS2ManagerGenerateCluster(node, &RxClPS2uv, CL_UV);
            RxPipelineNodePS2ManagerGenerateCluster(node, &RxClPS2rgba, CL_RGBA);
            RxPipelineNodePS2ManagerGenerateCluster(node, &RxClPS2normal, CL_NORMAL);
            if (RxLockedPipeUnlock(locked))
                return pipe;
        }
        _rxPipelineDestroy(pipe);
    }
    WORLDERROR((E_RW_DEFAULTPIPELINECREATION));
    return NULL;
}

/* Build the immediate-mode transform stage. */
static RxPipeline *createTransformPipe(void)
{
    static RxNodeDefinition nodePS2Im3DFastTransform = {
        "PS2Im3DFastTransform.csl", {PS2Im3DFastTransformNodeBody},
        {0}, 0, rxNODEDEFCONST, 0
    };
    RxPipeline *pipe = RxPipelineCreate();
    if (pipe) {
        RxLockedPipe *locked = RxPipelineLock(pipe);
        if (locked && (locked = RxLockedPipeAddFragment(locked, NULL,
                         &nodePS2Im3DFastTransform, NULL)) && RxLockedPipeUnlock(locked))
            return pipe;
        _rxPipelineDestroy(pipe);
    }
    WORLDERROR((E_RW_DEFAULTPIPELINECREATION));
    return NULL;
}

/* Install a shared render pipeline for the five line and triangle primitives. */
RwBool _fastIm3DPipesOpen(void)
{
    RxPipeline *transform = createTransformPipe();
    if (transform) {
        RxPipeline *render;
        IMMEDI->platformIm3DTransformPipeline = transform;
        render = _fastIm3DRenderPipeCreate();
        if (render) {
            IMMEDI->platformIm3DRenderPipelines.triList = render;
            IMMEDI->platformIm3DRenderPipelines.triFan = render;
            IMMEDI->platformIm3DRenderPipelines.triStrip = render;
            IMMEDI->platformIm3DRenderPipelines.lineList = render;
            IMMEDI->platformIm3DRenderPipelines.polyLine = render;
            RwIm3DSetTransformPipeline(transform);
            RwIm3DSetRenderPipeline(render, rwPRIMTYPETRILIST);
            RwIm3DSetRenderPipeline(render, rwPRIMTYPETRIFAN);
            RwIm3DSetRenderPipeline(render, rwPRIMTYPETRISTRIP);
            RwIm3DSetRenderPipeline(render, rwPRIMTYPELINELIST);
            RwIm3DSetRenderPipeline(render, rwPRIMTYPEPOLYLINE);
            return TRUE;
        }
    }
    _rxPipelineDestroy(transform);
    return FALSE;
}

/* Point lists have no fast rendering pipeline. */
RxPipeline *RwIm3DSkyGetPS2ManagerRenderPipeline(RwPrimitiveType prim)
{
    return prim == rwPRIMTYPEPOINTLIST ? NULL : IMMEDI->platformIm3DRenderPipelines.triList;
}

/* Return the immediate-mode transform pipeline. */
RxPipeline *RwIm3DSkyGetPS2ManagerTransformPipeline(void)
{
    return IMMEDI->platformIm3DTransformPipeline;
}

/* Drop the render aliases and release each pipeline once. */
void _fastIm3DPipesClose(void)
{
    IMMEDI->platformIm3DRenderPipelines.polyLine = NULL;
    IMMEDI->platformIm3DRenderPipelines.lineList = NULL;
    IMMEDI->platformIm3DRenderPipelines.triFan = NULL;
    IMMEDI->platformIm3DRenderPipelines.triStrip = NULL;
    _rxPipelineDestroy(IMMEDI->platformIm3DRenderPipelines.triList);
    IMMEDI->platformIm3DRenderPipelines.triList = NULL;
    _rxPipelineDestroy(IMMEDI->platformIm3DTransformPipeline);
    IMMEDI->platformIm3DTransformPipeline = NULL;
    RwIm3DSetRenderPipeline(NULL, rwPRIMTYPEPOLYLINE);
    RwIm3DSetRenderPipeline(NULL, rwPRIMTYPELINELIST);
    RwIm3DSetRenderPipeline(NULL, rwPRIMTYPETRISTRIP);
    RwIm3DSetRenderPipeline(NULL, rwPRIMTYPETRIFAN);
    RwIm3DSetRenderPipeline(NULL, rwPRIMTYPETRILIST);
    RwIm3DSetTransformPipeline(NULL);
}

/* Keep the original vertices and disable texturing when UVs are absent. */
static RwBool PS2Im3DFastTransformNodeBody(RxPipelineNode *node, const RxPipelineNodeParam *params)
{
    rwIm3DPool *pool = params->dataParam;
    if (!pool->numElements)
        return FALSE;
    pool->stash.objVerts = pool->elements;
    if (!(pool->stash.flags & rwIM3D_VERTEXUV))
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
    return TRUE;
}
