#include "rwprivate.h"

/* Get the active device's near depth. */
RwReal RwIm2DGetNearScreenZ(void)
{
    return ENGINE.dOpenDevice.zBufferNear;
}

/* Get the active device's far depth. */
RwReal RwIm2DGetFarScreenZ(void)
{
    return ENGINE.dOpenDevice.zBufferFar;
}

/* Read a render state through the device. */
RwBool RwRenderStateGet(RwRenderState state, void *value)
{
    return ENGINE.dOpenDevice.fpRenderStateGet(state, value);
}

/* Set a render state while a camera is active. */
RwBool RwRenderStateSet(RwRenderState state, void *value)
{
    if (!ENGINE.curCamera) {
        CORE_ERROR((E_RW_NOCAMERA));
        return FALSE;
    }
    return ENGINE.dOpenDevice.fpRenderStateSet(state, value);
}

/* Draw a line between two vertices. */
RwBool RwIm2DRenderLine(RwIm2DVertex *vertices, RwInt32 count,
                        RwInt32 first, RwInt32 second)
{
    return ENGINE.dOpenDevice.fpIm2DRenderLine(vertices, count, first, second);
}

/* Draw a triangle using three vertex indices. */
RwBool RwIm2DRenderTriangle(RwIm2DVertex *vertices, RwInt32 count,
                            RwInt32 first, RwInt32 second, RwInt32 third)
{
    return ENGINE.dOpenDevice.fpIm2DRenderTriangle(vertices, count, first, second, third);
}

/* Submit an unindexed primitive to the device. */
RwBool RwIm2DRenderPrimitive(RwPrimitiveType primType, RwIm2DVertex *vertices,
                             RwInt32 numVertices)
{
    return ENGINE.dOpenDevice.fpIm2DRenderPrimitive(primType, vertices, numVertices);
}

/* Submit an indexed primitive to the device. */
RwBool RwIm2DRenderIndexedPrimitive(RwPrimitiveType primType, RwIm2DVertex *vertices,
                                    RwInt32 numVertices, RwImVertexIndex *indices,
                                    RwInt32 numIndices)
{
    return ENGINE.dOpenDevice.fpIm2DRenderIndexedPrimitive(
        primType, vertices, numVertices, indices, numIndices);
}
