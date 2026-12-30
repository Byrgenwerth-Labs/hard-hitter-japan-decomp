#include "rwprivate.h"

static RwModuleInfo errorModule;
#define CURRENT_ERROR MODULE_DATA(RwError, errorModule)

/* Return the error number, ignoring any diagnostic arguments in this build. */
RwInt32 _rwerror(RwInt32 code, ...)
{
    return code;
}

/* Initialize the engine's error slot. */
void *_rwErrorOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    errorModule.globalsOffset = offset;
    ++errorModule.numInstances;
    CURRENT_ERROR->pluginID = 0;
    CURRENT_ERROR->errorCode = E_RW_NOERROR;
    return instance;
}

/* Release one use of the error module. */
void *_rwErrorClose(void *instance, RwInt32 offset, RwInt32 size)
{
    --errorModule.numInstances;
    return instance;
}

/* Retrieve and clear the first outstanding error. */
RwError *RwErrorGet(RwError *error)
{
    *error = *CURRENT_ERROR;
    CURRENT_ERROR->pluginID = 0;
    CURRENT_ERROR->errorCode = E_RW_NOERROR;
    return error;
}

/* Keep the first failure and clear the plugin ID for common errors. */
RwError *RwErrorSet(RwError *error)
{
    if (CURRENT_ERROR->pluginID == 0 && CURRENT_ERROR->errorCode == E_RW_NOERROR) {
        if (error->errorCode < 0)
            CURRENT_ERROR->pluginID = 0;
        else
            CURRENT_ERROR->pluginID = error->pluginID;
        CURRENT_ERROR->errorCode = error->errorCode;
    }
    return error;
}
