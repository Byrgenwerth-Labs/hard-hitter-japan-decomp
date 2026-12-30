#include "rwprivate.h"

/* Release the cached resources in reverse order, then free the cache. */
void rpObjectDestroyMeshCache(rxMeshCache *cache)
{
    RwInt32 i = cache->count;
    while (i--) {
        if (cache->entries[i])
            RwResourcesFreeResEntry(cache->entries[i]);
    }
    RWFREE(cache);
}

/* Ensure that the object has one resource slot per mesh. */
rxMeshCache **rpObjectGetMeshCache(rxMeshCache **slot, RwUInt32 count)
{
    if (*slot && (*slot)->count != count) {
        rpObjectDestroyMeshCache(*slot);
        *slot = NULL;
    }
    if (!*slot) {
        *slot = RWMALLOC(sizeof(rxMeshCache) + (count - 1) * sizeof(RwResEntry *));
        if (*slot) {
            (*slot)->count = count;
            memset((*slot)->entries, 0, count * sizeof(RwResEntry *));
        }
    }
    return slot;
}
