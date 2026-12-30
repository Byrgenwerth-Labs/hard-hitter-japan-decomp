#include "rwprivate.h"

#define FRAME_POOL MODULE_DATA(FrameGlobals, frameModule)->frames
#define FRAMES_PER_BLOCK 50
#define DIRTY_HIERARCHY (rwFRAMEPRIVATEHIERARCHYSYNCLTM | rwFRAMEPRIVATEHIERARCHYSYNCOBJ)
#define DIRTY_SUBTREE (rwFRAMEPRIVATESUBTREESYNCLTM | rwFRAMEPRIVATESUBTREESYNCOBJ)
#define PARENT(frame) ((RwFrame *)(frame)->object.parent)

#define INIT_LIST(list) do { \
    (list)->link.next = &(list)->link; \
    (list)->link.prev = &(list)->link; \
} while (0)

static RwModuleInfo frameModule;
RwPluginRegistry frameTKList = { ALIGNED_SIZE(RwFrame), ALIGNED_SIZE(RwFrame) };

static void rwSetHierarchyRoot(RwFrame *frame, RwFrame *root);
static void rwFrameDestroyRecurse(RwFrame *frame);

/* Put a newly dirty hierarchy on the engine list once. */
static inline RwFrame *markDirty(RwFrame *frame)
{
    RwUInt8 flags;
    frame->object.privateFlags |= DIRTY_SUBTREE;
    flags = frame->root->object.privateFlags;
    if (!(flags & DIRTY_HIERARCHY)) {
        RwLinkList *dirty = &GLOBALS->dirtyFrameList;
        frame->root->inDirtyListLink.next = dirty->link.next;
        frame->root->inDirtyListLink.prev = &dirty->link;
        dirty->link.next->prev = &frame->root->inDirtyListLink;
        dirty->link.next = &frame->root->inDirtyListLink;
    }
    frame->root->object.privateFlags = flags | DIRTY_HIERARCHY;
    return frame;
}

#define REMOVE_LINK(link) do { \
    (link)->prev->next = (link)->next; \
    (link)->next->prev = (link)->prev; \
} while (0)

/* Assign a common root to the frame and its descendants. */
static inline void setRoot(RwFrame *frame, RwFrame *root)
{
    frame->root = root;
    for (frame = frame->child; frame; frame = frame->next)
        rwSetHierarchyRoot(frame, root);
}

/* Clone a subtree, temporarily linking each source frame to its copy. */
static RwFrame *rwFrameCloneRecurse(RwFrame *frame, RwFrame *root)
{
    RwFrame *clone = GLOBALS->memoryAlloc(FRAME_POOL);
    RwFrame *child;
    if (!root)
        root = clone;
    if (!clone)
        return NULL;
    clone->object.type = frame->object.type;
    clone->object.subType = frame->object.subType;
    clone->object.flags = frame->object.flags;
    clone->object.privateFlags = frame->object.privateFlags;
    INIT_LIST(&clone->objectList);
    clone->object.parent = NULL;
    COPY_MATRIX(&clone->modelling, &frame->modelling);
    clone->child = NULL;
    clone->next = NULL;
    clone->root = root;
    frame->root = clone;
    for (child = frame->child; child; child = child->next) {
        RwFrame *copy = rwFrameCloneRecurse(child, root);
        if (!copy) {
            RwFrameDestroyHierarchy(clone);
            return NULL;
        }
        copy->object.parent = clone;
        copy->next = clone->child;
        clone->child = copy;
    }
    rwPluginRegistryInitObject(&frameTKList, clone);
    rwPluginRegistryCopyObject(&frameTKList, clone, frame);
    return clone;
}

/* Detach a subtree and schedule updates for both resulting hierarchies. */
RwFrame *RwFrameRemoveChild(RwFrame *child)
{
    RwFrame *oldRoot = child->root;
    RwFrame *sibling;
    setRoot(child, child);
    sibling = PARENT(child)->child;
    markDirty(child);
    if (sibling == child) {
        PARENT(child)->child = child->next;
        child->object.parent = NULL;
        markDirty(oldRoot);
        child->next = NULL;
    } else {
        while (sibling->next != child)
            sibling = sibling->next;
        sibling->next = child->next;
        child->next = NULL;
        child->object.parent = NULL;
        markDirty(oldRoot);
    }
    return child;
}

/* Visit attached objects, retaining the next link across the callback. */
RwFrame *RwFrameForAllObjects(RwFrame *frame, RwObjectCallBack callback, void *data)
{
    RwLLLink *link = frame->objectList.link.next;
    RwLLLink *end = &frame->objectList.link;
    while (link != end) {
        RwLLLink *next = link->next;
        RwObjectHasFrame *object = LINK_OWNER(link, RwObjectHasFrame, lFrame);
        if (!callback(&object->object, data))
            return frame;
        link = next;
    }
    return frame;
}

/* Translate the local matrix and invalidate the subtree. */
RwFrame *RwFrameTranslate(RwFrame *frame, const RwV3d *v, RwOpCombineType combine)
{
    RwMatrixTranslate(&frame->modelling, v, combine);
    return markDirty(frame);
}

/* Rotate the local matrix and invalidate the subtree. */
RwFrame *RwFrameRotate(RwFrame *frame, const RwV3d *axis, RwReal angle, RwOpCombineType combine)
{
    RwMatrixRotate(&frame->modelling, axis, angle, combine);
    return markDirty(frame);
}

/* Scale the local matrix and invalidate the subtree. */
RwFrame *RwFrameScale(RwFrame *frame, const RwV3d *scale, RwOpCombineType combine)
{
    RwMatrixScale(&frame->modelling, scale, combine);
    return markDirty(frame);
}

/* Transform the local matrix and invalidate the subtree. */
RwFrame *RwFrameTransform(RwFrame *frame, const RwMatrix *m, RwOpCombineType combine)
{
    RwMatrixTransform(&frame->modelling, m, combine);
    return markDirty(frame);
}

/* Orthonormalize the local matrix and invalidate the subtree. */
RwFrame *RwFrameOrthoNormalize(RwFrame *frame)
{
    RwMatrixOrthoNormalize(&frame->modelling, &frame->modelling);
    return markDirty(frame);
}

#define SET_MATRIX_TYPE(m, type) do { (m)->flags = (type); } while (0)
#define SET_IDENTITY(m) do { \
    (m)->right.x = (m)->up.y = (m)->at.z = 1.0f; \
    (m)->right.y = (m)->right.z = (m)->up.x = 0.0f; \
    (m)->up.z = (m)->at.x = (m)->at.y = 0.0f; \
    (m)->pos.x = (m)->pos.y = (m)->pos.z = 0.0f; \
    (m)->flags |= rwMATRIXTYPEORTHONORMAL | rwMATRIXINTERNALIDENTITY; \
} while (0)

/* Reset the modelling transform and schedule a hierarchy update. */
RwFrame *RwFrameSetIdentity(RwFrame *frame)
{
    SET_IDENTITY(&frame->modelling);
    return markDirty(frame);
}

/* Initialize the pending update for the copied hierarchy. */
static inline RwFrame *cloneAndLink(RwFrame *frame)
{
    RwFrame *clone = rwFrameCloneRecurse(frame, NULL);
    if (clone) {
        clone->object.privateFlags &= rwFRAMEPRIVATESTATIC;
        RwFrameUpdateObjects(clone);
    }
    return clone;
}

/* Restore the source hierarchy's root links after cloning. */
static inline void purgeClone(RwFrame *frame)
{
    if (PARENT(frame))
        setRoot(frame, PARENT(frame)->root);
    else
        setRoot(frame, frame);
}

/* Clone a whole tree and remove temporary links to the copies. */
RwFrame *RwFrameCloneHierarchy(RwFrame *frame)
{
    RwFrame *clone = cloneAndLink(frame);
    purgeClone(frame);
    return clone;
}

/* Deinitialize and release a frame allocated by the engine. */
static inline RwBool destroyFrame(RwFrame *frame)
{
    rwFrameDeInit(frame);
    if (!(frame->object.privateFlags & rwFRAMEPRIVATESTATIC)) {
        GLOBALS->memoryFree(FRAME_POOL, frame);
        return TRUE;
    }
    CORE_ERROR((E_RW_FRAMEDESTROYSTATIC));
    return FALSE;
}

/* Dispose of children before releasing their parent. */
static inline void destroyTree(RwFrame *frame)
{
    if (frame) {
        RwFrame *child = frame->child;
        while (child) {
            RwFrame *next = child->next;
            rwFrameDestroyRecurse(child);
            child = next;
        }
        if (frame->object.privateFlags & rwFRAMEPRIVATESTATIC) {
            if (frameTKList.staticAlloc)
                rwFrameDeInit(frame);
        } else {
            rwFrameDeInit(frame);
            if (frame->object.privateFlags & rwFRAMEPRIVATESTATIC) {
                CORE_ERROR((E_RW_FRAMEDESTROYSTATIC));
            } else {
                GLOBALS->memoryFree(FRAME_POOL, frame);
            }
        }
    }
}

/* Destroy the entire hierarchy rooted here. */
RwBool RwFrameDestroyHierarchy(RwFrame *frame)
{
    destroyTree(frame);
    return TRUE;
}

/* Visit each immediate child until the callback stops traversal. */
RwFrame *RwFrameForAllChildren(RwFrame *frame, RwFrameCallBack callback, void *data)
{
    RwFrame *child = frame->child;
    while (child) {
        RwFrame *next = child->next;
        if (!callback(child, data))
            return frame;
        child = next;
    }
    return frame;
}

/* Insert a subtree at the head of the child list. */
RwFrame *RwFrameAddChild(RwFrame *parent, RwFrame *child)
{
    if (PARENT(child))
        RwFrameRemoveChild(child);
    child->object.parent = parent;
    child->next = parent->child;
    parent->child = child;
    if (child->object.privateFlags & DIRTY_HIERARCHY) {
        REMOVE_LINK(&child->inDirtyListLink);
        child->object.privateFlags &= rwFRAMEPRIVATESTATIC;
    }
    setRoot(child, parent->root);
    markDirty(child);
    return parent;
}

/* Return the immediate parent. */
RwFrame *RwFrameGetParent(const RwFrame *frame)
{
    return PARENT(frame);
}

/* Return the top frame in this hierarchy. */
RwFrame *RwFrameGetRoot(const RwFrame *frame)
{
    return frame->root;
}

/* Synchronize pending transforms before returning the world matrix. */
RwMatrix *RwFrameGetLTM(RwFrame *frame)
{
    if (frame->root->object.privateFlags & rwFRAMEPRIVATEHIERARCHYSYNCLTM)
        _rwFrameSyncHierarchyLTM(frame->root);
    return &frame->ltm;
}

/* Access the local modelling matrix. */
RwMatrix *RwFrameGetMatrix(RwFrame *frame)
{
    return &frame->modelling;
}

/* Request matrix and object updates for this subtree. */
RwFrame *RwFrameUpdateObjects(RwFrame *frame)
{
    return markDirty(frame);
}

/* Allocate a dynamic frame and initialize its plugin storage. */
RwFrame *RwFrameCreate(void)
{
    RwFrame *frame = GLOBALS->memoryAlloc(FRAME_POOL);
    if (!frame)
        return NULL;
    rwFrameInit(frame);
    frame->object.privateFlags &= ~rwFRAMEPRIVATESTATIC;
    return frame;
}

/* Initialize caller-owned frame storage when static plugins are enabled. */
RwBool RwFrameInit(RwFrame *frame)
{
    if (!frameTKList.staticAlloc)
        return FALSE;
    rwFrameInit(frame);
    frame->object.privateFlags |= rwFRAMEPRIVATESTATIC;
    return TRUE;
}

/* Release the contents of a caller-owned frame. */
RwBool RwFrameDeInit(RwFrame *frame)
{
    if (!frameTKList.staticAlloc)
        return FALSE;
    rwFrameDeInit(frame);
    return TRUE;
}

/* Destroy one dynamically allocated frame. */
RwBool RwFrameDestroy(RwFrame *frame)
{
    return destroyFrame(frame);
}

/* Initialize a detached frame with identity modelling and empty lists. */
void rwFrameInit(RwFrame *frame)
{
    frame->object.type = rwID_NAOBJECT;
    frame->object.subType = 0;
    frame->object.flags = 0;
    frame->object.privateFlags = 0;
    frame->object.parent = NULL;
    INIT_LIST(&frame->objectList);
    frame->modelling.flags = rwMATRIXTYPEORTHONORMAL;
    SET_IDENTITY(&frame->modelling);
    SET_MATRIX_TYPE(&frame->ltm, rwMATRIXTYPEORTHONORMAL);
    frame->child = NULL;
    frame->next = NULL;
    frame->root = frame;
    rwPluginRegistryInitObject(&frameTKList, frame);
}

/* Remove plugin state and detach the frame and its children. */
void rwFrameDeInit(RwFrame *frame)
{
    RwFrame *child;
    rwPluginRegistryDeInitObject(&frameTKList, frame);
    if (!PARENT(frame)) {
        if (frame->object.privateFlags & DIRTY_HIERARCHY)
            REMOVE_LINK(&frame->inDirtyListLink);
    } else {
        RwFrameRemoveChild(frame);
        if (frame->object.privateFlags & DIRTY_HIERARCHY)
            REMOVE_LINK(&frame->inDirtyListLink);
    }
    child = frame->child;
    while (child) {
        RwFrame *next = child->next;
        child->object.parent = NULL;
        child = next;
    }
}

/* Return the hierarchy's outstanding update flags. */
RwBool RwFrameDirty(const RwFrame *frame)
{
    return frame->root->object.privateFlags & DIRTY_HIERARCHY;
}

/* Count the frame and all its descendants. */
RwInt32 RwFrameCount(const RwFrame *frame)
{
    RwInt32 count = 1;
    RwFrame *child;
    for (child = frame->child; child; child = child->next)
        count += RwFrameCount(child);
    return count;
}

/* Report obsolete state queries and return successive serial numbers. */
RwInt32 _rwFrameGetState(void)
{
    static RwInt32 stateCount = 0;
    CORE_ERROR((E_RW_REDUNDANT_FUNCTION));
    return stateCount++;
}

/* Reserve the plugin area of caller-owned frames. */
RwBool RwFrameSetStaticPluginsSize(RwInt32 size)
{
    return rwPluginRegistrySetStaticPluginsSize(&frameTKList, size);
}

/* Register a frame extension and its lifetime callbacks. */
RwInt32 RwFrameRegisterPlugin(RwInt32 size, RwUInt32 id, RwPluginObjectConstructor ctor,
                              RwPluginObjectDestructor dtor, RwPluginObjectCopy copy)
{
    return rwPluginRegistryAddPlugin(&frameTKList, size, id, ctor, dtor, copy);
}

/* Find the extension's byte offset in a frame. */
RwInt32 RwFrameGetPluginOffset(RwUInt32 id)
{
    return rwPluginRegistryGetPluginOffset(&frameTKList, id);
}

/* This build accepts all frame plugin data. */
RwBool RwFrameValidatePlugins(const RwFrame *frame)
{
    return TRUE;
}

/* Clone the hierarchy, leaving the source linked to its copies. */
RwFrame *rwFrameCloneAndLinkClones(RwFrame *frame)
{
    return cloneAndLink(frame);
}

/* Restore source roots once clone links are no longer needed. */
void rwFramePurgeClone(RwFrame *frame)
{
    purgeClone(frame);
}

/* Release the frame pool and decrement the module use count. */
void *_rwFrameClose(void *instance, RwInt32 offset, RwInt32 size)
{
    if (FRAME_POOL) {
        RwFreeListDestroy(FRAME_POOL);
        FRAME_POOL = NULL;
    }
    --frameModule.numInstances;
    return instance;
}

/* Create the frame pool and initialize the dirty list. */
void *_rwFrameOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    RwLLLink *head;
    frameModule.globalsOffset = offset;
    FRAME_POOL = RwFreeListCreate(frameTKList.sizeOfStruct, FRAMES_PER_BLOCK, RW_ALIGNMENT);
    if (!FRAME_POOL)
        return NULL;
    head = &GLOBALS->dirtyFrameList.link;
    head->next = head;
    head->prev = head;
    ++frameModule.numInstances;
    return instance;
}

/* Propagate the hierarchy root through one branch. */
static void rwSetHierarchyRoot(RwFrame *frame, RwFrame *root)
{
    setRoot(frame, root);
}

/* Recursively release a branch during hierarchy destruction. */
static void rwFrameDestroyRecurse(RwFrame *frame)
{
    destroyTree(frame);
}
