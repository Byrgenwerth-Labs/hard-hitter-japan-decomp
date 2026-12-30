#include "rwprivate.h"

static RwModuleInfo resourcesModule;
#define RES MODULE(ResourceGlobals, resourcesModule)
#define DEFAULT_ARENA_SIZE (8 * 1024 * 1024)

/* Notify the owner and charge back only entries linked into the arena. */
static inline void releaseEntry(RwResEntry *entry)
{
    if (entry->destroyNotify)
        entry->destroyNotify(entry);
    if (entry->ownerRef)
        *entry->ownerRef = NULL;
    if (entry->link.next) {
        UNLINK(&entry->link);
        RES->allocated -= entry->size;
        MEM.rwfree(entry);
    } else {
        MEM.rwfree(entry);
    }
}

/* Allocate a resource, evicting the oldest entries first for arena requests. */
RwResEntry *_rwResourcesAllocateResEntry(void *owner, RwResEntry **ownerRef,
    RwInt32 size, rwResEntryMemoryPool pool, RwResEntryDestroyNotify notify)
{
    RwResEntry *entry;
    if (pool == rwMEMORYPOOLDEFAULT) {
        entry = MEM.rwmalloc(sizeof(RwResEntry) + size);
        if (!entry)
            return NULL;
        entry->owner = owner;
        entry->size = size;
        entry->destroyNotify = notify;
        entry->link.next = NULL;
        entry->link.prev = NULL;
        entry->ownerRef = ownerRef;
        if (ownerRef)
            *ownerRef = entry;
        return entry;
    } else {
        RwBool exhausted = FALSE;
        do {
            RwLLLink *last;
            if (RES->allocated + size <= RES->arenaSize) {
                entry = MEM.rwmalloc(sizeof(RwResEntry) + size);
                if (entry) {
                    PUSH_LINK(RES->current, &entry->link);
                    entry->owner = owner;
                    entry->size = size;
                    entry->destroyNotify = notify;
                    entry->ownerRef = ownerRef;
                    RES->allocated += size;
                    if (ownerRef)
                        *ownerRef = entry;
                    return entry;
                }
                CORE_ERROR((E_RW_NOMEM, sizeof(RwResEntry) + size));
            }
            last = RES->old->link.prev;
            if (last != &RES->old->link) {
                releaseEntry(LINK_OWNER(last, RwResEntry, link));
            } else {
                last = RES->current->link.prev;
                if (last != &RES->current->link) {
                    entry = LINK_OWNER(last, RwResEntry, link);
                    RES->evicted += entry->size;
                    releaseEntry(entry);
                } else {
                    exhausted = TRUE;
                }
            }
        } while (!exhausted);
    }
    if (ownerRef)
        *ownerRef = NULL;
    CORE_ERROR((E_RW_INSUFFICIENTRESOURCES, size));
    return NULL;
}

/* Shrink the live set to fit the new arena size. */
RwBool RwResourcesSetArenaSize(RwUInt32 size)
{
    RES->arenaSize = size;
    while (RES->allocated > RES->arenaSize) {
        RwLLLink *last = RES->old->link.prev;
        if (last != &RES->old->link) {
            releaseEntry(LINK_OWNER(last, RwResEntry, link));
        } else {
            last = RES->current->link.prev;
            if (last != &RES->current->link)
                releaseEntry(LINK_OWNER(last, RwResEntry, link));
            else
                return FALSE;
        }
    }
    return TRUE;
}

/* Chain both generations together for a single cleanup pass. */
RwBool RwResourcesEmptyArena(void)
{
    RwLLLink *link;
    RwLLLink *first = &RES->firstList.link;
    RwLLLink *end = &RES->secondList.link;
    first->prev->next = end->next;
    link = first->next;
    while (link != end) {
        RwResEntry *entry = LINK_OWNER(link, RwResEntry, link);
        link = link->next;
        releaseEntry(entry);
    }
    INIT_LIST(&RES->firstList);
    INIT_LIST(&RES->secondList);
    RES->evicted = 0;
    return TRUE;
}

/* Read the configured limit in bytes. */
RwInt32 RwResourcesGetArenaSize(void)
{
    return RES->arenaSize;
}

/* Include bytes already evicted from the current generation. */
RwInt32 RwResourcesGetArenaUsage(void)
{
    RwInt32 used = RES->evicted;
    RwLLLink *link, *end = &RES->current->link;
    for (link = end->next; link != end; link = link->next)
        used += LINK_OWNER(link, RwResEntry, link)->size;
    return used;
}

/* Release a single resource and invalidate its owner reference. */
RwBool RwResourcesFreeResEntry(RwResEntry *entry)
{
    releaseEntry(entry);
    return TRUE;
}

/* Age the current entries and start a fresh list for the next frame. */
void rwResourcesPurge(void)
{
    RwLinkList *old = RES->old;
    RwLinkList *current = RES->current;
    RwLLLink *first = old->link.next;
    if (first != &old->link) {
        RwLLLink *last;
        if (current->link.next == &current->link) {
            current->link.next = first;
            first->prev = &current->link;
            last = old->link.prev;
            current->link.prev = last;
            last->next = &current->link;
        } else {
            last = current->link.prev;
            last->next = first;
            first->prev = last;
            last = old->link.prev;
            last->next = &current->link;
            current->link.prev = last;
        }
        INIT_LIST(old);
    }
    RES->current = old;
    RES->old = current;
    RES->evicted = 0;
}

/* Promote an arena entry to the front of the current generation. */
RwResEntry *RwResourcesUseResEntry(RwResEntry *entry)
{
    if (entry->link.next) {
        UNLINK(&entry->link);
        PUSH_LINK(RES->current, &entry->link);
    }
    return entry;
}

/* Initialize two empty generations and the default memory limit. */
void *_rwResourcesOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    ResourceGlobals *globals;
    resourcesModule.globalsOffset = offset;
    globals = RES;
    INIT_LIST(&globals->firstList);
    INIT_LIST(&globals->secondList);
    globals->current = &globals->firstList;
    globals->old = &globals->secondList;
    globals->allocated = 0;
    globals->evicted = 0;
    globals->arenaSize = DEFAULT_ARENA_SIZE;
    resourcesModule.numInstances++;
    return instance;
}

/* Release remaining entries when the resource module closes. */
void *_rwResourcesClose(void *instance, RwInt32 offset, RwInt32 size)
{
    RwResourcesEmptyArena();
    resourcesModule.numInstances--;
    return instance;
}
