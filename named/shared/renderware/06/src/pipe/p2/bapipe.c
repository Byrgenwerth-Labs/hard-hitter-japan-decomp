#include "rwprivate.h"

RwInt32 rxPipelineGlobalsOffset = 0;

/* Record the pipeline plugin offset and start the execution system. */
void *_rwRenderPipelineOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    rxPipelineGlobalsOffset = offset;
    if (!_rxPipelineOpen())
        return NULL;
    return instance;
}

/* Shut down the execution system. */
void *_rwRenderPipelineClose(void *instance, RwInt32 offset, RwInt32 size)
{
    _rxPipelineClose();
    return instance;
}

/* This build needs no additional pipeline attachment. */
RwBool _rwPipeAttach(void)
{
    return TRUE;
}

/* This build needs no per-camera pipeline setup. */
void _rwPipeInitForCamera(RwCamera *camera)
{
}
