#include "rwprivate.h"

static RwModuleInfo rasterModule;
static RwPluginRegistry rasterTKList = {sizeof(RwRaster), sizeof(RwRaster)};
#define RASTER MODULE(RasterGlobals, rasterModule)
#define RASTERS_PER_BLOCK 20

/* Check the public format flags for a mip chain. */
static inline RwBool rasterIsMipmapped(const RwRaster *raster)
{
    return RwRasterGetFormat(raster) & rwRASTERFORMATMIPMAP;
}

/* Install an empty context at the base of the raster stack. */
void *_rwRasterOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    rasterModule.globalsOffset = offset;
    memset(&RASTER->dummy, 0, sizeof(RwRaster));
    RASTER->dummy.width = 0;
    RASTER->dummy.height = 0;
    RASTER->dummy.depth = 0;
    RASTER->dummy.cpPixels = NULL;
    RASTER->dummy.palette = NULL;
    RASTER->dummy.cType = rwRASTERTYPENORMAL;
    RASTER->dummy.cFlags = rwRASTERDONTALLOCATE;
    RASTER->top = 0;
    RASTER->stack[0] = &RASTER->dummy;
    RASTER->freeList = RwFreeListCreate(rasterTKList.sizeOfStruct, RASTERS_PER_BLOCK, 0);
    if (!RASTER->freeList)
        return NULL;
    rasterModule.numInstances++;
    return instance;
}

/* Allocate a raster, ask the device to initialize it and construct its plugins. */
RwRaster *RwRasterCreate(RwInt32 width, RwInt32 height, RwInt32 depth, RwInt32 flags)
{
    RwRaster *raster = ALLOC(RASTER->freeList);
    if (raster) {
        RwStandardFunc create = STANDARD(STD_RASTER_CREATE);
        raster->width = width;
        raster->height = height;
        raster->depth = depth;
        raster->privateFlags = 0;
        raster->cFlags = 0;
        raster->nOffsetX = 0;
        raster->nOffsetY = 0;
        raster->parent = raster;
        raster->cpPixels = NULL;
        raster->palette = NULL;
        if (!create(NULL, raster, flags)) {
            FREE(RASTER->freeList, raster);
            return NULL;
        }
        rwPluginRegistryInitObject(&rasterTKList, raster);
        return raster;
    }
    return NULL;
}

/* Release plugin and device resources before freeing the raster. */
RwBool RwRasterDestroy(RwRaster *raster)
{
    rwPluginRegistryDeInitObject(&rasterTKList, raster);
    STANDARD(STD_RASTER_DESTROY)(NULL, raster, 0);
    FREE(RASTER->freeList, raster);
    return TRUE;
}

/* Report an obsolete state query and return a new serial number. */
RwInt32 RwRasterGetState(const RwRaster *raster)
{
    static RwInt32 stateCount = 0;
    CORE_ERROR((E_RW_REDUNDANT_FUNCTION));
    return stateCount++;
}

/* Return the raster width. */
RwInt32 RwRasterGetWidth(const RwRaster *raster)
{
    return raster->width;
}

/* Return the raster height. */
RwInt32 RwRasterGetHeight(const RwRaster *raster)
{
    return raster->height;
}

/* Return the raster stride. */
RwInt32 RwRasterGetStride(const RwRaster *raster)
{
    return raster->stride;
}

/* Return the raster depth. */
RwInt32 RwRasterGetDepth(const RwRaster *raster)
{
    return raster->depth;
}

/* Expand the stored format byte to the public flag positions. */
RwInt32 RwRasterGetFormat(const RwRaster *raster)
{
    return raster->cFormat << 8;
}

/* Retrieve the subraster origin. */
RwRaster *RwRasterGetOffset(RwRaster *raster, RwInt16 *x, RwInt16 *y)
{
    *x = raster->nOffsetX;
    *y = raster->nOffsetY;
    return raster;
}

/* Ask the device for the mip level count on mipmapped rasters. */
RwInt32 RwRasterGetNumLevels(RwRaster *raster)
{
    RwInt32 levels;
    if (!rasterIsMipmapped(raster))
        return 1;
    if (!STANDARD(STD_RASTER_LEVELS)(&levels, raster, 0))
        return -1;
    return levels;
}

/* Bind an unallocated raster to a rectangle of another raster. */
RwRaster *RwRasterSubRaster(RwRaster *subRaster, RwRaster *raster, RwRect *rect)
{
    if (!(subRaster->cFlags & rwRASTERDONTALLOCATE))
        return NULL;
    subRaster->width = rect->w;
    subRaster->height = rect->h;
    subRaster->nOffsetX = raster->nOffsetX + rect->x;
    subRaster->nOffsetY = raster->nOffsetY + rect->y;
    if (STANDARD(STD_RASTER_SUB)(subRaster, raster, 0)) {
        subRaster->parent = raster->parent;
        return subRaster;
    }
    return NULL;
}

/* Return the underlying raster. */
RwRaster *RwRasterGetParent(const RwRaster *raster)
{
    return raster->parent;
}

/* Draw at the specified origin using the fast device operation. */
RwRaster *RwRasterRenderFast(RwRaster *raster, RwInt32 x, RwInt32 y)
{
    RwRect rect;
    rect.x = x;
    rect.y = y;
    STANDARD(STD_RASTER_FAST)(raster, &rect, 0);
    return raster;
}

/* Draw at the specified origin. */
RwRaster *RwRasterRender(RwRaster *raster, RwInt32 x, RwInt32 y)
{
    RwRect rect;
    rect.x = x;
    rect.y = y;
    STANDARD(STD_RASTER_RENDER)(raster, &rect, 0);
    return raster;
}

/* Draw into a scaled destination rectangle. */
RwRaster *RwRasterRenderScaled(RwRaster *raster, RwRect *rect)
{
    STANDARD(STD_RASTER_SCALED)(raster, rect, 0);
    return raster;
}

/* Activate and stack the new raster context. */
RwRaster *RwRasterPushContext(RwRaster *raster)
{
    if (STANDARD(STD_RASTER_CONTEXT)(NULL, raster, 0)) {
        RASTER->stack[++RASTER->top] = raster;
        return raster;
    }
    return NULL;
}

/* Restore the preceding context and return the one removed. */
RwRaster *RwRasterPopContext(void)
{
    RwRaster *raster = RASTER->stack[RASTER->top--];
    if (!STANDARD(STD_RASTER_CONTEXT)(NULL, RASTER->stack[RASTER->top], 0))
        return NULL;
    return raster;
}

/* Read the active context. */
RwRaster *RwRasterGetCurrentContext(void)
{
    return RASTER->stack[RASTER->top];
}

/* Clear the active raster if a context has been pushed. */
RwBool RwRasterClear(RwInt32 pixelValue)
{
    if (RASTER->top > 0) {
        STANDARD(STD_RASTER_CLEAR)(NULL, NULL, pixelValue);
        return TRUE;
    }
    CORE_ERROR((E_RW_RASTERSTACKEMPTY));
    return FALSE;
}

/* Clear only the requested rectangle. */
RwBool RwRasterClearRect(RwRect *rect, RwInt32 pixelValue)
{
    STANDARD(STD_RASTER_CLEAR_RECT)(NULL, rect, pixelValue);
    return TRUE;
}

/* Purge old entries and present the raster. */
RwRaster *RwRasterShowRaster(RwRaster *raster, void *device, RwUInt32 flags)
{
    RwStandardFunc show = STANDARD(STD_RASTER_SHOW);
    rwResourcesPurge();
    if (!show(raster, device, flags))
        return NULL;
    return raster;
}

/* Lock the pixels of a mip level. */
RwUInt8 *RwRasterLock(RwRaster *raster, RwUInt8 level, RwInt32 lockMode)
{
    RwUInt8 *pixels;
    if (!STANDARD(STD_RASTER_LOCK)(&pixels, raster, lockMode + (level << 8)))
        return NULL;
    return pixels;
}

/* Return locked pixels to the device. */
RwRaster *RwRasterUnlock(RwRaster *raster)
{
    STANDARD(STD_RASTER_UNLOCK)(NULL, raster, 0);
    return raster;
}

/* Map the device palette. */
RwUInt8 *RwRasterLockPalette(RwRaster *raster, RwInt32 lockMode)
{
    RwUInt8 *palette;
    if (!STANDARD(STD_PALETTE_LOCK)(&palette, raster, lockMode))
        return NULL;
    return palette;
}

/* Release the palette and reset both lock flags. */
RwRaster *RwRasterUnlockPalette(RwRaster *raster)
{
    STANDARD(STD_PALETTE_UNLOCK)(NULL, raster, 0);
    raster->privateFlags &= ~(rwRASTERPALETTELOCKEDREAD | rwRASTERPALETTELOCKEDWRITE);
    return raster;
}

/* Reserve extension space on each RwRaster object. */
RwInt32 RwRasterRegisterPlugin(RwInt32 size, RwUInt32 id,
    RwPluginObjectConstructor construct, RwPluginObjectDestructor destruct,
    RwPluginObjectCopy copy)
{
    return rwPluginRegistryAddPlugin(&rasterTKList, size, id, construct, destruct, copy);
}

/* Find this plugin's offset in a RwRaster. */
RwInt32 RwRasterGetPluginOffset(RwUInt32 id)
{
    return rwPluginRegistryGetPluginOffset(&rasterTKList, id);
}

/* Plugin validation is disabled in this build. */
RwBool RwRasterValidatePlugins(const RwRaster *object)
{
    return TRUE;
}

/* Dispose of the raster pool on shutdown. */
void *_rwRasterClose(void *instance, RwInt32 offset, RwInt32 size)
{
    if (RASTER->freeList) {
        RwFreeListDestroy(RASTER->freeList);
        RASTER->freeList = NULL;
    }
    rasterModule.numInstances--;
    return instance;
}
