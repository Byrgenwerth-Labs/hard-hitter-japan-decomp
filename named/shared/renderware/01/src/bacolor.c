#include "rwprivate.h"

static RwModuleInfo colorModule;

/* Count a new user of the color module. */
void *_rwColorOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    ++colorModule.numInstances;
    return instance;
}

/* Release a use of the color module. */
void *_rwColorClose(void *instance, RwInt32 offset, RwInt32 size)
{
    --colorModule.numInstances;
    return instance;
}
