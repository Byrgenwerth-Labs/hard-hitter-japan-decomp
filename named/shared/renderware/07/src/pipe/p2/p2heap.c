#include "rwprivate.h"

#define HEAP_ALIGN 32U
#define SUPER_ALIGN 128U
#define MIN_SPLIT 256
#define FREE_GROW 32
#define ALIGN_UP(n, size) (((n) + (size) - 1) & ~((size) - 1))

/* Allocate a descriptor and its aligned superblock together. */
static inline rxHeapSuperBlockDescriptor *newSuperBlock(RwUInt32 size)
{
    rxHeapSuperBlockDescriptor *desc = RwMalloc(sizeof(*desc) + size + SUPER_ALIGN - 1);
    if (desc) {
        desc->start = (void *)ALIGN_UP((RwUInt32)(desc + 1), SUPER_ALIGN);
        desc->size = size;
        desc->next = NULL;
    }
    return desc;
}

/* Release the descriptor together with its allocation. */
static inline void freeSuperBlock(rxHeapSuperBlockDescriptor *desc)
{
    if (desc)
        RwFree(desc);
}

/* Extend the free table and repair header pointers if it moved. */
static inline rxHeapFreeBlock *newEntry(RxHeap *heap)
{
    RwUInt32 used = heap->entriesUsed;
    rxHeapFreeBlock *entries = heap->freeBlocks;
    if (used >= heap->entriesAlloced) {
        heap->entriesAlloced += FREE_GROW;
        entries = RwRealloc(entries, heap->entriesAlloced * sizeof(rxHeapFreeBlock));
        if (!entries) {
            heap->entriesAlloced -= FREE_GROW;
        } else {
            if (entries != heap->freeBlocks) {
                if (used) {
                    rxHeapFreeBlock *entry = entries;
                    do {
                        entry->ptr->freeEntry = entry;
                        entry++;
                    } while (--used);
                }
            }
            heap->freeBlocks = entries;
        }
    }
    if (entries)
        entries += heap->entriesUsed++;
    return entries;
}

/* Fill a gap in the free table with its last entry. */
static inline void removeEntry(RxHeap *heap, rxHeapFreeBlock *entry)
{
    if (&heap->freeBlocks[heap->entriesUsed - 1] != entry) {
        *entry = heap->freeBlocks[heap->entriesUsed - 1];
        entry->ptr->freeEntry = entry;
    }
    heap->entriesUsed--;
}

/* Put one free block between the two sentinel headers of a superblock. */
static inline RwBool resetSuperBlock(RxHeap *heap, rxHeapSuperBlockDescriptor *desc,
                                     rxHeapSuperBlockDescriptor *previous)
{
    rxHeapFreeBlock *entry = newEntry(heap);
    RwBool success = entry != NULL;
    if (success) {
        rxHeapBlockHeader *head = desc->start;
        rxHeapBlockHeader *tail = (rxHeapBlockHeader *)((RwUInt8 *)desc->start + desc->size) - 1;
        rxHeapBlockHeader *block = head + 1;

        head->prev = head->next = NULL;
        head->size = 0;
        head->freeEntry = NULL;
        *tail = *head;
        head->next = block;
        block->prev = head;
        block->next = tail;
        tail->prev = block;
        block->size = (RwUInt8 *)tail - (RwUInt8 *)(block + 1);
        block->freeEntry = entry;
        entry->ptr = block;
        entry->size = block->size;
        if (previous) {
            rxHeapBlockHeader *last =
                (rxHeapBlockHeader *)((RwUInt8 *)previous->start + previous->size) - 1;
            last->next = head;
            head->prev = last;
        }
    }
    return success;
}

/* Add a superblock large enough for the allocation and its three headers. */
static rxHeapBlockHeader *HeapGrow(RxHeap *heap, RwUInt32 size)
{
    rxHeapSuperBlockDescriptor *desc;
    size += 3 * sizeof(rxHeapBlockHeader);
    if (size < heap->superBlockSize)
        size = heap->superBlockSize;
    desc = newSuperBlock(size);
    if (desc) {
        if (resetSuperBlock(heap, desc, heap->head)) {
            RwUInt32 total = 0;
            rxHeapSuperBlockDescriptor *current;
            RwChar message[256];
            desc->next = heap->head;
            heap->head = desc;
            for (current = heap->head; current; current = current->next)
                total += current->size;
            RWGLOBALS->stringFuncs.vecSprintf(message, "Heap resized from %d to %d bytes",
                                               total - size, total);
            return (rxHeapBlockHeader *)desc->start + 1;
        }
        freeSuperBlock(desc);
    }
    return NULL;
}

/* Grow into the next block when possible, otherwise relocate the data. */
static void *HeapReallocLarger(RxHeap *heap, void *data, RwUInt32 size,
                               rxHeapBlockHeader *block, RwUInt32 growth)
{
    void *newData;
    if (block->next && block->next->freeEntry &&
        block->next->size + sizeof(rxHeapBlockHeader) >= growth) {
        RwUInt32 available = block->next->size;
        rxHeapFreeBlock *entry = block->next->freeEntry;
        RwUInt32 combined = block->size + available + sizeof(rxHeapBlockHeader);
        if (combined - size < MIN_SPLIT) {
            removeEntry(heap, entry);
            block->size = combined;
            block->next = block->next->next;
            if (block->next)
                block->next->prev = block;
        } else {
            rxHeapBlockHeader *rest = (rxHeapBlockHeader *)((RwUInt8 *)(block + 1) + size);
            rest->prev = block;
            rest->freeEntry = entry;
            rest->size = available - growth;
            rest->next = block->next->next;
            if (rest->next)
                rest->next->prev = rest;
            block->size = size;
            block->next = rest;
            rest->freeEntry->ptr = rest;
            rest->freeEntry->size = rest->size;
        }
        return data;
    }
    newData = RxHeapAlloc(heap, size);
    if (newData) {
        memcpy(newData, data, block->size);
        RxHeapFree(heap, data);
        return newData;
    }
    RWERROR((E_RW_NOMEM, size));
    return NULL;
}

/* Coalesce a released block with either or both of its free neighbors. */
void RxHeapFree(RxHeap *heap, void *data)
{
    rxHeapBlockHeader *block = (rxHeapBlockHeader *)data - 1;
    RwBool left = block->prev && block->prev->freeEntry;
    RwBool right = block->next && block->next->freeEntry;
    if (left) {
        if (right) {
            removeEntry(heap, block->next->freeEntry);
            block->prev->size += block->size + block->next->size + 2 * sizeof(*block);
            block->prev->freeEntry->size = block->prev->size;
            block->prev->next = block->next->next;
            if (block->next->next)
                block->next->next->prev = block->prev;
        } else {
            block->prev->size += block->size + sizeof(*block);
            block->prev->freeEntry->size = block->prev->size;
            block->prev->next = block->next;
            if (block->next)
                block->next->prev = block->prev;
        }
    } else if (right) {
        block->freeEntry = block->next->freeEntry;
        block->size += block->next->size + sizeof(*block);
        block->next->freeEntry->ptr = block;
        block->next->freeEntry->size = block->size;
        block->next = block->next->next;
        if (block->next)
            block->next->prev = block;
    } else {
        rxHeapFreeBlock *entry = newEntry(heap);
        if (entry) {
            entry->size = block->size;
            entry->ptr = block;
            block->freeEntry = entry;
        }
    }
}

/* Split off a free tail and update the neighboring links. */
static inline void splitBlock(rxHeapBlockHeader *block, RwUInt32 size,
                              RwUInt32 excess, rxHeapFreeBlock *entry)
{
    rxHeapBlockHeader *rest = (rxHeapBlockHeader *)((RwUInt8 *)(block + 1) + size);
    rest->prev = block;
    rest->size = excess - sizeof(rxHeapBlockHeader);
    rest->next = block->next;
    rest->freeEntry = entry;
    block->next = rest;
    block->size = size;
    if (rest->next)
        rest->next->prev = rest;
    entry->ptr = rest;
    entry->size = rest->size;
}

/* Take the front of a free block, retaining a useful remainder. */
static inline void *takeBlock(RxHeap *heap, rxHeapFreeBlock *entry, RwUInt32 size)
{
    RwUInt32 excess = entry->size - size;
    if (excess < MIN_SPLIT) {
        rxHeapBlockHeader *block = entry->ptr;
        removeEntry(heap, entry);
        block->freeEntry = NULL;
        return block + 1;
    } else {
        rxHeapBlockHeader *block = entry->ptr;
        splitBlock(block, size, excess, entry);
        block->freeEntry = NULL;
        return block + 1;
    }
}

/* Search the free table backwards and grow the heap if necessary. */
void *RxHeapAlloc(RxHeap *heap, RwUInt32 size)
{
    if (heap) {
        RwUInt32 count = heap->entriesUsed;
        size = ALIGN_UP(size, HEAP_ALIGN);
        if (count) {
            rxHeapBlockHeader *block;
            rxHeapFreeBlock *entry = &heap->freeBlocks[count - 1];
            do {
                if (entry->size >= size)
                    return takeBlock(heap, entry, size);
                entry--;
            } while (--count);
            block = HeapGrow(heap, size);
            if (block)
                return takeBlock(heap, block->freeEntry, size);
        }
        RWERROR((E_RW_NOMEM, size));
    }
    RWERROR((E_RW_NULLP));
    return NULL;
}

/* Resize an allocation, keeping small amounts of slack in place. */
void *RxHeapRealloc(RxHeap *heap, void *data, RwUInt32 size, RwBool allowCopy)
{
    rxHeapBlockHeader *block = (rxHeapBlockHeader *)data - 1;
    RwInt32 delta;
    size = ALIGN_UP(size, HEAP_ALIGN);
    delta = size - block->size;
    if (delta > 0) {
        return HeapReallocLarger(heap, data, size, block, delta);
    } else {
        delta = -delta;
        if (delta >= MIN_SPLIT) {
            rxHeapFreeBlock *entry = newEntry(heap);
            if (entry)
                splitBlock(block, size, delta, entry);
        }
    }
    return data;
}

/* Rebuild all free blocks with the current head linked last. */
RwBool RxHeapReset(RxHeap *heap)
{
    rxHeapSuperBlockDescriptor *desc, *previous = NULL;
    heap->entriesUsed = 0;
    for (desc = heap->head->next; desc; desc = desc->next) {
        if (!resetSuperBlock(heap, desc, previous))
            return FALSE;
        if (!previous)
            heap->headBlock = desc->start;
        previous = desc;
    }
    desc = heap->head;
    if (!resetSuperBlock(heap, desc, previous))
        return FALSE;
    if (!previous)
        heap->headBlock = desc->start;
    return TRUE;
}

/* Create a heap and populate its first free entry. */
RxHeap *RxHeapCreate(RwUInt32 size)
{
    RxHeap *heap = RwMalloc(sizeof(RxHeap));
    if (heap) {
        rxHeapSuperBlockDescriptor *desc;
        size = ALIGN_UP(size, HEAP_ALIGN);
        if (size < SUPER_ALIGN)
            size = SUPER_ALIGN;
        desc = newSuperBlock(size);
        if (desc) {
            heap->superBlockSize = size;
            heap->head = desc;
            heap->freeBlocks = NULL;
            heap->entriesAlloced = 0;
            heap->entriesUsed = 0;
            if (RxHeapReset(heap))
                return heap;
            freeSuperBlock(desc);
        }
        RwFree(heap);
    }
    return NULL;
}

/* Free the table and every superblock before releasing the heap. */
void RxHeapDestroy(RxHeap *heap)
{
    if (heap) {
        rxHeapSuperBlockDescriptor *desc;
        if (heap->freeBlocks) {
            RwFree(heap->freeBlocks);
            heap->freeBlocks = NULL;
        }
        desc = heap->head;
        while (desc) {
            rxHeapSuperBlockDescriptor *next = desc->next;
            freeSuperBlock(desc);
            desc = next;
        }
        RwFree(heap);
    }
}
