#include "rwprivate.h"

#define SUBTREE_FLAGS (rwFRAMEPRIVATESUBTREESYNCLTM | rwFRAMEPRIVATESUBTREESYNCOBJ)

static RwObject *_rwSyncObject(RwObject *object, void *data);
static void _rwFrameSyncHierarchyRecurse(RwFrame *frame, RwInt32 inherited);
static void _rwFrameSyncHierarchyLTMRecurse(RwFrame *frame, RwInt32 inherited);

/* Combine the inherited changes with this branch's own pending changes. */
static inline void syncBranch(RwFrame *frame, RwInt32 inherited)
{
    if (frame) {
        RwInt32 flags = inherited | (frame->object.privateFlags & SUBTREE_FLAGS);
        if (flags) {
            if (flags & rwFRAMEPRIVATESUBTREESYNCLTM) {
                RwFrame *parent = frame->object.parent;
                RwMatrixMultiply(&frame->ltm, &frame->modelling, &parent->ltm);
            }
            frame->object.privateFlags = 0;
            RwFrameForAllObjects(frame, _rwSyncObject, NULL);
        }
        _rwFrameSyncHierarchyRecurse(frame->child, flags);
        _rwFrameSyncHierarchyRecurse(frame->next, inherited);
    }
}

/* Update matrices alone, preserving pending object updates. */
static inline void syncBranchLTM(RwFrame *frame, RwInt32 inherited)
{
    if (frame) {
        RwInt32 flags = inherited | (frame->object.privateFlags & rwFRAMEPRIVATESUBTREESYNCLTM);
        if (flags) {
            RwFrame *parent = frame->object.parent;
            RwMatrixMultiply(&frame->ltm, &frame->modelling, &parent->ltm);
            frame->object.privateFlags &= ~rwFRAMEPRIVATESUBTREESYNCLTM;
        }
        _rwFrameSyncHierarchyLTMRecurse(frame->child, flags);
        _rwFrameSyncHierarchyLTMRecurse(frame->next, inherited);
    }
}

/* Synchronize dirty roots and descendants, then empty the work list. */
RwBool rwFrameSyncDirty(void)
{
    RwLLLink *link;
    RwLinkList *dirty = &ENGINE->dirtyFrameList;
    for (link = dirty->link.next; link != &dirty->link; link = link->next) {
        RwFrame *root = LINK_OWNER(link, RwFrame, inDirtyListLink);
        RwInt32 flags = root->object.privateFlags & SUBTREE_FLAGS;
        root->object.privateFlags = 0;
        if (flags) {
            if (flags & rwFRAMEPRIVATESUBTREESYNCLTM)
                root->ltm = root->modelling;
            RwFrameForAllObjects(root, _rwSyncObject, NULL);
        }
        syncBranch(root->child, flags);
    }
    INIT_LIST(&ENGINE->dirtyFrameList);
    return TRUE;
}

/* Synchronize local-to-world matrices from a hierarchy root. */
void _rwFrameSyncHierarchyLTM(RwFrame *root)
{
    RwInt32 flags = root->object.privateFlags & rwFRAMEPRIVATESUBTREESYNCLTM;
    root->object.privateFlags &= ~(rwFRAMEPRIVATEHIERARCHYSYNCLTM | rwFRAMEPRIVATESUBTREESYNCLTM);
    if (flags)
        root->ltm = root->modelling;
    syncBranchLTM(root->child, flags);
}

/* Invoke the attached object's synchronization callback. */
static RwObject *_rwSyncObject(RwObject *object, void *data)
{
    RwObjectHasFrame *attached = (RwObjectHasFrame *)object;
    attached->sync(attached);
    return object;
}

/* Continue the full update at a child or sibling. */
static void _rwFrameSyncHierarchyRecurse(RwFrame *frame, RwInt32 inherited)
{
    syncBranch(frame, inherited);
}

/* Continue a matrix-only update at a child or sibling. */
static void _rwFrameSyncHierarchyLTMRecurse(RwFrame *frame, RwInt32 inherited)
{
    syncBranchLTM(frame, inherited);
}
