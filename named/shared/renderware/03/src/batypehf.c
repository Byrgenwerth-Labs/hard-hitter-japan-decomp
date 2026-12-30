#include "rwprivate.h"

/* Transfer the object to a new frame and schedule an update. */
void rwObjectHasFrameSetFrame(RwObjectHasFrame *object, RwFrame *frame)
{
    if (object->object.parent)
        UNLINK(&object->lFrame);
    object->object.parent = frame;
    if (frame) {
        PUSH_LINK(&frame->objectList, &object->lFrame);
        RwFrameUpdateObjects(frame);
    }
}

/* Unlink an attached object before releasing it. */
void rwObjectHasFrameReleaseFrame(RwObjectHasFrame *object)
{
    if (object->object.parent)
        UNLINK(&object->lFrame);
}
