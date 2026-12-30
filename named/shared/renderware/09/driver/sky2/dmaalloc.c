#include "rwprivate.h"

RwUInt32 sweCircAllocBlockSize = 65536;

/* Allocate a block with room to align its first quadword to a cache line. */
static inline CircularBlock *newBlock(CircularAllocator *allocator)
{
    CircularBlock *block = RwMalloc(sizeof(CircularBlock));
    if (allocator->preallocated)
        scePrintf("~~~~~~ New DMA alloc block in allocator %x~~~~~~\n", allocator);
    if (block) {
        block->allocation = RwMalloc(allocator->blockSize + CACHE_LINE - 16);
        if (block->allocation) {
            block->used = 0;
            block->refs = 0;
            block->data = (RwUInt8 *)ALIGN_UP((RwUInt32)block->allocation, CACHE_LINE - 1);
            SYNC_RANGE(block->data, allocator->blockSize);
            return block;
        }
        RwFree(block);
    }
    return NULL;
}

/* Insert another block in the ring after the current one. */
static inline RwBool extendRing(CircularAllocator *allocator)
{
    CircularBlock *block = newBlock(allocator);
    if (block) {
        block->next = allocator->current->next;
        allocator->current->next = block;
        allocator->current = block;
        return TRUE;
    }
    return FALSE;
}

/* Reserve quadwords, separating allocations for different channels by a cache boundary. */
static void *circularMallocInternal(CircularAllocator *allocator, RwInt32 size, RwInt32 channel)
{
    CircularBlock *block = allocator->current;
    RwUInt8 *result;
    size = ALIGN_UP(size, 15);
    if (block->used + size <= allocator->blockSize && allocator->channel == channel) {
        result = block->data + block->used;
        block->used += size;
        block->refs++;
    } else {
        RwUInt32 mask;
        if (size > allocator->blockSize)
            return NULL;
        mask = channel == allocator->channel ? 0 : CACHE_LINE - 1;
        block->used = ALIGN_UP(block->used, mask);
        allocator->channel = channel;
        if (block->used + size > allocator->blockSize) {
            if (block->next->refs) {
                if (allocator->limited || !extendRing(allocator))
                    return NULL;
            } else {
                allocator->current = block->next;
            }
            block = allocator->current;
        }
        result = block->data + block->used;
        block->used += size;
        block->refs++;
    }
    allocator->lastSize = size;
    allocator->last = result;
    return result;
}

/* Start a circular allocator with one block. */
CircularAllocator *circularAllocOpen(RwUInt32 blockSize)
{
    CircularAllocator *allocator = RwMalloc(sizeof(CircularAllocator));
    CircularBlock *block;
    if (!allocator)
        return NULL;
    allocator->blockSize = blockSize;
    sweCircAllocBlockSize = blockSize;
    allocator->preallocated = FALSE;
    allocator->limited = FALSE;
    block = newBlock(allocator);
    block->next = block;
    allocator->oldest = allocator->current = allocator->first = block;
    allocator->last = NULL;
    allocator->lastSize = 0;
    allocator->channel = 0;
    return allocator;
}

/* Release one reference, rewinding the block when the last user leaves. */
static inline void releaseAllocation(CircularAllocator *allocator, void *ptr)
{
    CircularBlock *block = allocator->oldest;
    RwBool found = FALSE;
    do {
        if ((RwUInt8 *)ptr >= block->data && (RwUInt8 *)ptr < block->data + allocator->blockSize)
            found = TRUE;
        else
            block = block->next;
    } while (!found && block != allocator->oldest);
    if (found && --block->refs == 0)
        block->used = 0;
    if (!allocator->oldest->refs)
        allocator->oldest = allocator->oldest->next;
}

/* Return all the temporary reservations to the ring. */
static inline void releaseList(CircularAllocator *allocator, RwFreeBlock *list)
{
    while (list) {
        RwFreeBlock *next = list->nextBlock;
        releaseAllocation(allocator, list);
        list = next;
    }
}

/* Grow the ring to cover the requested size plus a spare block. */
RwBool circularAllocPreAlloc(CircularAllocator *allocator, RwInt32 size)
{
    RwFreeBlock *list = NULL;
    RwInt32 i;
    allocator->preallocated = FALSE;
    for (i = -1; i < size / (RwInt32)allocator->blockSize; i++) {
        RwFreeBlock *link = circularMalloc(allocator, allocator->blockSize, SWE_GIF);
        if (link) {
            link->nextBlock = list;
            list = link;
        } else {
            printf("circularAllocPreAlloc failed\n");
            releaseList(allocator, list);
            return FALSE;
        }
    }
    releaseList(allocator, list);
    allocator->preallocated = TRUE;
    FlushCache(0);
    return TRUE;
}

/* In limited mode, retire completed DMA chains until there is space. */
void *circularMalloc(CircularAllocator *allocator, RwUInt32 size, RwInt32 channel)
{
    void *result;
    while (!(result = circularMallocInternal(allocator, size, channel)) && allocator->limited) {
        _sweFlush();
        _sweGarbageCollectChain();
    }
    return result;
}

/* Resize the most recent allocation in place if possible, otherwise move it. */
void *circularRealloc(CircularAllocator *allocator, void *ptr, RwUInt32 size)
{
    RwUInt8 *result;
    size = ALIGN_UP(size, 15);
    if (size <= allocator->blockSize) {
        CircularBlock *block = allocator->current;
        if (allocator->last == ptr) {
            RwInt32 delta = size - allocator->lastSize;
            if (block->used + delta < allocator->blockSize) {
                block->used += delta;
                allocator->lastSize += delta;
                return ptr;
            }
        }
        result = circularMallocInternal(allocator, size, ~allocator->channel);
        if (result) {
            memcpy(result, ptr, size);
            circularFree(allocator, ptr);
            SYNC_RANGE(result, size);
            return result;
        }
    }
    return NULL;
}

/* Return a reservation to its owning block. */
void circularFree(CircularAllocator *allocator, void *ptr)
{
    releaseAllocation(allocator, ptr);
}

/* Unlink and free every block, then release the allocator. */
RwBool circularAllocClose(CircularAllocator *allocator)
{
    RwInt32 total = 0;
    while (allocator->first) {
        CircularBlock *block = allocator->first->next;
        if (block != allocator->first) {
            allocator->first->next = block->next;
            RwFree(block->allocation);
            RwFree(block);
        } else {
            RwFree(block->allocation);
            RwFree(allocator->first);
            allocator->first = NULL;
        }
        total += allocator->blockSize;
    }
    if (allocator->preallocated)
        scePrintf("Circular Allocator %x used %d\n", allocator, total);
    RwFree(allocator);
    return TRUE;
}

/* Allow a size limit only after the initial reservations were made. */
RwBool circularLimitAlloc(CircularAllocator *allocator, RwBool limit)
{
    RwBool ready = allocator->preallocated;
    if (ready)
        allocator->limited = limit != 0;
    else
        printf("circularAllocPreAlloc hasn't been called for %x yet\n", allocator);
    return ready;
}
