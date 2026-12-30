#include "rwprivate.h"

static RwPluginRegistry engineTKList = { sizeof(RwGlobals), sizeof(RwGlobals), GLOBALS_SIZE };
/* Number of significant bits in a byte, with zero mapped to zero. */
RwUInt8 _rwMsbBit[256] = {
    0, 1, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 4, 4, 4, 4,
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
    6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
    7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
    7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
    7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
    7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8
};

RwUInt8 ourGlobals[GLOBALS_SIZE] __attribute__((aligned(RW_ALIGNMENT))) = { 0 };
static RwInt32 engineInstancesOpened = 0;
static void *MallocWrapper(RwFreeList *list);
static RwFreeList *FreeWrapper(RwFreeList *list, void *entry);

/* Register the core modules and detect any negative registration result. */
static RwBool CorePluginAttach(void)
{
    RwInt32 result;
    result = RwEngineRegisterPlugin(sizeof(RwError), MODULE_ERROR,
                                     _rwErrorOpen, _rwErrorClose);
    result |= RwEngineRegisterPlugin(VECTOR_GLOBALS_SIZE, MODULE_VECTOR,
                                     _rwVectorOpen, _rwVectorClose);
    result |= RwEngineRegisterPlugin(0, MODULE_COLOR,
                                     _rwColorOpen, _rwColorClose);
    result |= RwEngineRegisterPlugin(MATRIX_GLOBALS_SIZE, MODULE_MATRIX,
                                     _rwMatrixOpen, _rwMatrixClose);
    result |= RwEngineRegisterPlugin(sizeof(FrameGlobals), MODULE_FRAME,
                                     _rwFrameOpen, _rwFrameClose);
    result |= RwEngineRegisterPlugin(STREAMMODULE_GLOBALS_SIZE, MODULE_STREAMMODULE,
                                     _rwStreamModuleOpen, _rwStreamModuleClose);
    result |= RwEngineRegisterPlugin(sizeof(CameraGlobals), MODULE_CAMERA,
                                     _rwCameraOpen, _rwCameraClose);
    result |= RwEngineRegisterPlugin(IMAGE_GLOBALS_SIZE, MODULE_IMAGE,
                                     _rwImageOpen, _rwImageClose);
    result |= RwEngineRegisterPlugin(RASTER_GLOBALS_SIZE, MODULE_RASTER,
                                     _rwRasterOpen, _rwRasterClose);
    result |= RwEngineRegisterPlugin(TEXTURE_GLOBALS_SIZE, MODULE_TEXTURE,
                                     _rwTextureOpen, _rwTextureClose);
    result |= RwEngineRegisterPlugin(sizeof(rwPipeGlobals), MODULE_RENDERPIPELINE,
                                     _rwRenderPipelineOpen, _rwRenderPipelineClose);
    result |= _rwPipeAttach();
    result |= RwEngineRegisterPlugin(sizeof(rwImmediGlobals), MODULE_IM3D,
                                     _rwIm3DOpen, _rwIm3DClose);
    result |= RwEngineRegisterPlugin(RESOURCES_GLOBALS_SIZE, MODULE_RESOURCES,
                                     _rwResourcesOpen, _rwResourcesClose);
    if (result >= 0)
        return TRUE;
    return FALSE;
}

/* Complete a supported fallback request in the calling function. */
#define DEVICE_DEFAULTS(request, out, value) \
    switch (request) { \
    case rwDEVICESYSTEMGETNUMSUBSYSTEMS: \
        *(RwInt32 *)(out) = 1; \
        return TRUE; \
    case rwDEVICESYSTEMGETSUBSYSTEMINFO: \
        if (value == 0) { \
            GLOBALS->stringFuncs.vecStrcpy(((RwSubSystemInfo *)(out))->name, "Only rendering sub system"); \
            return TRUE; \
        } \
        break; \
    case rwDEVICESYSTEMGETCURRENTSUBSYSTEM: \
        *(RwInt32 *)(out) = 0; \
        return TRUE; \
    case rwDEVICESYSTEMSETSUBSYSTEM: \
        if (value == 0) \
            return TRUE; \
        break; \
    case rwDEVICESYSTEMFINALIZESTART: \
    case rwDEVICESYSTEMINITIATESTOP: \
        return TRUE; \
    }

/* Supply default responses for devices with a single subsystem. */
static inline RwBool defaultRequest(RwInt32 request, void *out, RwInt32 value)
{
    DEVICE_DEFAULTS(request, out, value)
    CORE_ERROR((E_RW_SYSTEMREQUEST, request));
    return FALSE;
}

/* Offer a request to the device before applying the standard fallback. */
static inline RwBool systemRequest(RwDevice *device, RwInt32 request, void *out,
                                   void *in, RwInt32 value)
{
    if (device->fpSystem(request, out, in, value))
        return TRUE;
    return defaultRequest(request, out, value);
}

#define DEVICE (&GLOBALS->dOpenDevice)

/* Return the subsystem count, defaulting to one. */
RwInt32 RwEngineGetNumSubSystems(void)
{
    RwInt32 count = 1;
    systemRequest(DEVICE, rwDEVICESYSTEMGETNUMSUBSYSTEMS, &count, NULL, 0);
    return count;
}

/* Query the active subsystem. */
RwInt32 RwEngineGetCurrentSubSystem(void)
{
    RwInt32 current;
    systemRequest(DEVICE, rwDEVICESYSTEMGETCURRENTSUBSYSTEM, &current, NULL, 0);
    return current;
}

/* Select the rendering subsystem. */
RwBool RwEngineSetSubSystem(RwInt32 index)
{
    return systemRequest(DEVICE, rwDEVICESYSTEMSETSUBSYSTEM, NULL, NULL, index);
}

/* Query the number of video modes. */
RwInt32 RwEngineGetNumVideoModes(void)
{
    RwInt32 result;
    if (!systemRequest(DEVICE, rwDEVICESYSTEMGETNUMMODES, &result, NULL, 0))
        return -1;
    return result;
}

/* Query the current video mode. */
RwInt32 RwEngineGetCurrentVideoMode(void)
{
    RwInt32 result;
    if (!systemRequest(DEVICE, rwDEVICESYSTEMGETMODE, &result, NULL, 0))
        return -1;
    return result;
}

/* Select a device video mode. */
RwBool RwEngineSetVideoMode(RwInt32 modeIndex)
{
    return systemRequest(DEVICE, rwDEVICESYSTEMUSEMODE, NULL, NULL, modeIndex);
}

/* Query the available texture memory. */
RwInt32 RwEngineGetTextureMemorySize(void)
{
    RwInt32 result;
    if (!systemRequest(DEVICE, rwDEVICESYSTEMGETTEXMEMSIZE, &result, NULL, 0))
        return -1;
    return result;
}

/* Query the maximum texture dimension. */
RwInt32 RwEngineGetMaxTextureSize(void)
{
    RwInt32 result;
    if (!systemRequest(DEVICE, rwDEVICESYSTEMGETMAXTEXTURESIZE, &result, NULL, 0))
        return -1;
    return result;
}

/* Notify the device of a change in focus. */
RwBool RwEngineSetFocus(RwBool focus)
{
    return systemRequest(DEVICE, rwDEVICESYSTEMFOCUS, NULL, NULL, focus);
}

/* Release plugin state before stopping the device. */
RwBool RwEngineStop(void)
{
    RwBool success;
    systemRequest(DEVICE, rwDEVICESYSTEMINITIATESTOP, NULL, NULL, 0);
    rwPluginRegistryDeInitObject(&engineTKList, GLOBALS);
    success = systemRequest(DEVICE, rwDEVICESYSTEMSTOP, NULL, NULL, 0);
    if (success)
        GLOBALS->engineStatus = rwENGINESTATUSOPENED;
    return success;
}

/* Start the device and initialize its plugins, stopping on failure. */
RwBool RwEngineStart(void)
{
    if (systemRequest(DEVICE, rwDEVICESYSTEMSTART, NULL, NULL, 0)) {
        if (rwPluginRegistryInitObject(&engineTKList, GLOBALS)) {
            RwImageSetGamma(GLOBALS->dOpenDevice.gammaCorrection);
            systemRequest(DEVICE, rwDEVICESYSTEMFINALIZESTART, NULL, NULL, 0);
            GLOBALS->engineStatus = rwENGINESTATUSSTARTED;
            return TRUE;
        }
        systemRequest(DEVICE, rwDEVICESYSTEMSTOP, NULL, NULL, 0);
    }
    return FALSE;
}

/* Close the active device and update the engine count. */
RwBool RwEngineClose(void)
{
    RwBool success = FALSE;
    if (DEVICE->fpSystem(rwDEVICESYSTEMCLOSE, NULL, NULL, 0))
        success = TRUE;
    else
        success = defaultRequest(rwDEVICESYSTEMCLOSE, NULL, 0);
    if (success) {
        --engineInstancesOpened;
        GLOBALS->engineStatus = rwENGINESTATUSINITED;
    }
    return success;
}

/* Register and open the platform device, then load its standard functions. */
RwBool RwEngineOpen(RwEngineOpenParams *initParams)
{
    RwBool success = GLOBALS->engineStatus == rwENGINESTATUSINITED;
    if (success) {
        success = initParams != NULL;
        if (success) {
            RwDevice *device = _rwDeviceGetHandle();
            success = device != NULL;
            if (success) {
                _rwDeviceSystemRequest(device, rwDEVICESYSTEMREGISTER, DEVICE, &GLOBALS->memoryFuncs, 0);
                if (_rwDeviceSystemRequest(device, rwDEVICESYSTEMOPEN, NULL, initParams, 0)) {
                    _rwDeviceSystemRequest(device, rwDEVICESYSTEMSTANDARDS, GLOBALS->stdFunc, NULL,
                                           sizeof(GLOBALS->stdFunc) / sizeof(GLOBALS->stdFunc[0]));
                    ++engineInstancesOpened;
                    success = TRUE;
                } else {
                    success = FALSE;
                }
                if (success)
                    GLOBALS->engineStatus = rwENGINESTATUSOPENED;
            }
        } else {
            CORE_ERROR((E_RW_NULLP));
        }
    } else {
        CORE_ERROR((E_RW_BADENGINESTATE));
    }
    return success;
}

/* Return the engine's stream format version. */
RwUInt32 RwEngineGetVersion(void)
{
    return RW_VERSION;
}

/* Select allocation hooks and unwind initialized services on failure. */
RwBool RwEngineInit(RwMemoryFunctions *memFuncs, RwUInt32 initFlags)
{
    RwBool success = FALSE;
    if (initFlags & rwENGINEINITNOFREELISTS) {
        GLOBALS->memoryAlloc = MallocWrapper;
        GLOBALS->memoryFree = FreeWrapper;
    } else {
        GLOBALS->memoryAlloc = _rwFreeListAllocReal;
        GLOBALS->memoryFree = _rwFreeListFreeReal;
    }
    if (GLOBALS->engineStatus == rwENGINESTATUSIDLE) {
        success = _rwStringOpen();
        if (success) {
            success = _rwMemoryOpen(memFuncs);
            if (success) {
                success = _rwFileSystemOpen();
                if (success) {
                    success = _rwPluginRegistryOpen();
                    if (success) {
                        success = CorePluginAttach();
                        if (success) {
                            GLOBALS->engineStatus = rwENGINESTATUSINITED;
                            return success;
                        }
                        _rwPluginRegistryClose();
                    }
                    _rwFileSystemClose();
                }
                _rwMemoryClose();
            }
            _rwStringClose();
        }
    }
    return success;
}

/* Reserve plugin data in the engine globals. */
RwInt32 RwEngineRegisterPlugin(RwInt32 size, RwUInt32 id,
                               RwPluginObjectConstructor ctor, RwPluginObjectDestructor dtor)
{
    return rwPluginRegistryAddPlugin(&engineTKList, size, id, ctor, dtor, NULL);
}

/* Look up an engine plugin's storage offset. */
RwInt32 RwEngineGetPluginOffset(RwUInt32 id)
{
    return rwPluginRegistryGetPluginOffset(&engineTKList, id);
}

/* Terminate shared services once all instances are closed. */
RwBool RwEngineTerm(void)
{
    RwBool success = engineInstancesOpened == 0;
    if (success) {
        _rwPluginRegistryClose();
        _rwFileSystemClose();
        _rwMemoryClose();
        GLOBALS->engineStatus = rwENGINESTATUSIDLE;
    }
    return success;
}

/* Retrieve a subsystem description by index. */
RwSubSystemInfo *RwEngineGetSubSystemInfo(RwSubSystemInfo *info, RwInt32 index)
{
    if (!systemRequest(DEVICE, rwDEVICESYSTEMGETSUBSYSTEMINFO, info, NULL, index))
        info = NULL;
    return info;
}

/* Retrieve a video mode description by index. */
RwVideoMode *RwEngineGetVideoModeInfo(RwVideoMode *info, RwInt32 index)
{
    if (!systemRequest(DEVICE, rwDEVICESYSTEMGETMODEINFO, info, NULL, index))
        info = NULL;
    return info;
}

/* Return the engine's metrics block. */
RwMetrics *RwEngineGetMetrics(void)
{
    return GLOBALS->metrics;
}

/* Send an arbitrary system request to a device. */
RwBool _rwDeviceSystemRequest(RwDevice *device, RwInt32 request, void *out, void *in, RwInt32 value)
{
    if (device->fpSystem(request, out, in, value))
        return TRUE;
    DEVICE_DEFAULTS(request, out, value)
    CORE_ERROR((E_RW_SYSTEMREQUEST, request));
    return FALSE;
}

/* Report the number of opened instances. */
RwInt32 rwGetNumEngineInstances(void)
{
    return engineInstancesOpened;
}

/* Allocate a single entry when free lists are disabled. */
static void *MallocWrapper(RwFreeList *list)
{
    return GLOBALS->memoryFuncs.rwmalloc(list->entrySize);
}

/* Return an individual entry to the allocator. */
static RwFreeList *FreeWrapper(RwFreeList *list, void *entry)
{
    GLOBALS->memoryFuncs.rwfree(entry);
    return list;
}
