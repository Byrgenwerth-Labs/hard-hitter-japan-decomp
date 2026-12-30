#include "rwprivate.h"

/* Leave the generic transform pipeline in place. */
RwBool rwIm3DCreatePlatformTransformPipeline(RxPipeline **pipe)
{
    return TRUE;
}

/* Leave the generic rendering pipelines in place. */
RwBool rwIm3DCreatePlatformRenderPipelines(rwIm3DRenderPipelines *pipes)
{
    return TRUE;
}

/* No platform transform pipeline was allocated. */
void rwIm3DDestroyPlatformTransformPipeline(RxPipeline **pipe)
{
}

/* No platform rendering pipelines were allocated. */
void rwIm3DDestroyPlatformRenderPipelines(rwIm3DRenderPipelines *pipes)
{
}
