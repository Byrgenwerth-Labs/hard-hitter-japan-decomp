#include "rwprivate.h"

static RwLinkList llGAllFreeLists;
static void *FakeCalloc(size_t count, size_t size);
static int FreeListPurgeSort(const void *left, const void *right);

#define REMOVE_LINK(link) do { \
    (link)->prev->next = (link)->next; \
    (link)->next->prev = (link)->prev; \
} while (0)
#define MEMORY ENGINE.memoryFuncs
#define LIST_FROM_LINK(link) \
    ((RwFreeList *)((RwUInt8 *)(link) - (size_t)&((RwFreeList *)0)->lFreeList))

/* Remove blocks whose entire range occurs on the sorted free stack. */
static RwInt32 FreeContiguous(RwFreeList *list)
{
    RwInt32 freed = 0;
    RwFreeBlock *previous = NULL;
    RwFreeBlock *block = list->firstBlock;
    void **entry = list->freeListStack;
    while (block) {
        RwUInt8 *start = (RwUInt8 *)(block + 1);
        RwBool advance = TRUE;
        while (entry <= list->freeListStackTop && *entry < (void *)start)
            entry++;
        if (entry > list->freeListStackTop)
            block = NULL;
        else if (*entry == start) {
            RwInt32 count = list->entriesPerBlock;
            RwUInt8 *last = start + (count - 1) * list->entrySize;
            if (entry + (count - 1) <= list->freeListStackTop && entry[count - 1] == last) {
                RwFreeBlock *next = block->nextBlock;
                void **slot;
                MEMORY.rwfree(block);
                if (!previous)
                    list->firstBlock = next;
                else
                    previous->nextBlock = next;
                block = next;
                freed += list->blockSize;
                advance = FALSE;
                for (slot = entry; slot + list->entriesPerBlock <= list->freeListStackTop; slot++)
                    *slot = slot[list->entriesPerBlock];
                list->freeListStackTop -= list->entriesPerBlock;
                list->entriesAllocated -= list->entriesPerBlock;
            }
        }
        if (block && advance) {
            previous = block;
            block = block->nextBlock;
        }
    }
    return freed;
}

/* Create an empty pool with aligned entries and link it into the global list. */
RwFreeList *RwFreeListCreate(RwInt32 size, RwInt32 count, RwInt32 alignment)
{
    RwFreeList *list = MEMORY.rwmalloc(sizeof(RwFreeList));
    if (!list) {
        CORE_ERROR((E_RW_NOMEM, sizeof(RwFreeList)));
        return NULL;
    }
    if (alignment <= 0)
        alignment = 1;
    list->entriesPerBlock = count;
    list->alignmentMinusOne = alignment - 1;
    size += list->alignmentMinusOne;
    size &= ~list->alignmentMinusOne;
    list->entrySize = size;
    list->blockSize = size * count + sizeof(RwFreeBlock);
    list->blockSize += list->alignmentMinusOne;
    list->freeListStack = MEMORY.rwmalloc(sizeof(void *));
    if (!list->freeListStack) {
        CORE_ERROR((E_RW_NOMEM, sizeof(void *)));
        MEMORY.rwfree(list);
        return NULL;
    }
    list->freeListStackTop = list->freeListStack - 1;
    list->entriesAllocated = 0;
    list->firstBlock = NULL;
    list->lFreeList.next = llGAllFreeLists.link.next;
    list->lFreeList.prev = &llGAllFreeLists.link;
    llGAllFreeLists.link.next->prev = &list->lFreeList;
    llGAllFreeLists.link.next = &list->lFreeList;
    return list;
}

/* Refill an empty stack with a new block, then pop a free entry. */
void *_rwFreeListAllocReal(RwFreeList *list)
{
    if (list->freeListStackTop < list->freeListStack) {
        RwFreeBlock *block = MEMORY.rwmalloc(list->blockSize);
        void **stack;
        RwInt32 size, count;
        void **slot;
        RwUInt8 *entry;
        if (!block) {
            CORE_ERROR((E_RW_NOMEM, list->blockSize));
            return NULL;
        }
        size = (list->entriesAllocated + list->entriesPerBlock) * sizeof(void *);
        stack = MEMORY.rwmalloc(size);
        if (!stack) {
            CORE_ERROR((E_RW_NOMEM, size));
            MEMORY.rwfree(block);
            return NULL;
        }
        MEMORY.rwfree(list->freeListStack);
        list->entriesAllocated += list->entriesPerBlock;
        list->freeListStack = stack;
        block->nextBlock = list->firstBlock;
        list->firstBlock = block;
        entry = (RwUInt8 *)block + (list->blockSize - list->entrySize);
        entry = (RwUInt8 *)((RwUInt32)entry & ~list->alignmentMinusOne);
        count = list->entriesPerBlock;
        slot = list->freeListStack;
        while (count--) {
            *slot++ = entry;
            entry -= list->entrySize;
        }
        list->freeListStackTop = list->freeListStack + (list->entriesPerBlock - 1);
    }
    return *list->freeListStackTop--;
}

/* Return the installed allocation callbacks. */
RwMemoryFunctions *RwOsGetMemoryInterface(void)
{
    return &MEMORY;
}

/* Dispose of all blocks and unlink the pool. */
RwBool RwFreeListDestroy(RwFreeList *list)
{
    RwFreeBlock *block;
    if (list->freeListStack)
        MEMORY.rwfree(list->freeListStack);
    block = list->firstBlock;
    while (block) {
        RwFreeBlock *next = block->nextBlock;
        MEMORY.rwfree(block);
        block = next;
    }
    REMOVE_LINK(&list->lFreeList);
    MEMORY.rwfree(list);
    return TRUE;
}

/* Push a returned entry onto the pool's free stack. */
RwFreeList *_rwFreeListFreeReal(RwFreeList *list, void *entry)
{
    *++list->freeListStackTop = entry;
    return list;
}

/* Sort free entries and blocks by address before releasing complete blocks. */
RwInt32 RwFreeListPurge(RwFreeList *list)
{
    RwInt32 freed = 0;
    if (list->freeListStackTop >= list->freeListStack) {
        RwBool changed;
        qsort(list->freeListStack, ((RwUInt32)list->freeListStackTop -
              (RwUInt32)list->freeListStack) / sizeof(void *) + 1,
              sizeof(void *), FreeListPurgeSort);
        do {
            RwFreeBlock **link = &list->firstBlock;
            RwFreeBlock *block = list->firstBlock;
            RwFreeBlock *next;
            changed = FALSE;
            while ((next = block->nextBlock) != NULL) {
                if (next < block) {
                    *link = next;
                    block->nextBlock = next->nextBlock;
                    next->nextBlock = block;
                    link = &next->nextBlock;
                    changed = TRUE;
                } else {
                    link = &block->nextBlock;
                    block = next;
                }
            }
        } while (changed);
        freed = FreeContiguous(list);
    }
    return freed;
}

/* Visit each entry that is absent from the free stack. */
RwFreeList *RwFreeListForAllUsed(RwFreeList *list, RwFreeListCallBack callback, void *data)
{
    RwFreeBlock *block;
    for (block = list->firstBlock; block; block = block->nextBlock) {
        RwUInt8 *entry = (RwUInt8 *)(block + 1);
        RwInt32 count = list->entriesPerBlock;
        while (count--) {
            void **slot = list->freeListStack;
            for (; slot <= list->freeListStackTop; slot++) {
                if (*slot == entry)
                    break;
            }
            if (slot > list->freeListStackTop)
                callback(entry, data);
            entry += list->entrySize;
        }
    }
    return list;
}

/* Purge every registered pool and sum the positive byte counts. */
RwInt32 RwFreeListPurgeAllFreeLists(void)
{
    RwInt32 total = 0;
    RwLLLink *link;
    for (link = llGAllFreeLists.link.next; link != &llGAllFreeLists.link; link = link->next) {
        RwInt32 freed = RwFreeListPurge(LIST_FROM_LINK(link));
        if (freed > 0)
            total += freed;
    }
    return total;
}

/* Memory shutdown has no work in this build. */
void _rwMemoryClose(void)
{
}

/* Start the pool list and install the caller's or default allocator. */
RwBool _rwMemoryOpen(const RwMemoryFunctions *functions)
{
    llGAllFreeLists.link.next = &llGAllFreeLists.link;
    llGAllFreeLists.link.prev = &llGAllFreeLists.link;
    if (functions)
        MEMORY = *functions;
    else {
        MEMORY.rwmalloc = malloc;
        MEMORY.rwfree = free;
        MEMORY.rwrealloc = realloc;
        MEMORY.rwcalloc = FakeCalloc;
    }
    return TRUE;
}

/* Allocate and zero a contiguous array using the default allocator. */
static void *FakeCalloc(size_t count, size_t size)
{
    size_t bytes = count * size;
    void *buffer = malloc(bytes);
    if (buffer)
        memset(buffer, 0, bytes);
    return buffer;
}

/* Compare two free entry addresses for qsort. */
static int FreeListPurgeSort(const void *left, const void *right)
{
    return *(const RwUInt8 *const *)left - *(const RwUInt8 *const *)right;
}
