#include "rwprivate.h"

#define PLUGINS_PER_BLOCK 20

static RwFreeList *toolkitRegEntries;
static void rwDestroyEntry(void *object, void *data);
static void *PluginDefaultConstructor(void *object, RwInt32 offset, RwInt32 size);
static void *PluginDefaultDestructor(void *object, RwInt32 offset, RwInt32 size);
static void *PluginDefaultCopy(void *dst, const void *src, RwInt32 offset, RwInt32 size);

/* Create the pool shared by all plugin registries. */
RwBool _rwPluginRegistryOpen(void)
{
    toolkitRegEntries = RwFreeListCreate(sizeof(RwPluginRegEntry), PLUGINS_PER_BLOCK, 0);
    return toolkitRegEntries != NULL;
}

/* Remove all registered extensions and release the pool. */
RwBool _rwPluginRegistryClose(void)
{
    if (toolkitRegEntries) {
        RwFreeListForAllUsed(toolkitRegEntries, rwDestroyEntry, toolkitRegEntries);
        RwFreeListDestroy(toolkitRegEntries);
        toolkitRegEntries = NULL;
    }
    return TRUE;
}

/* Set a static allocation limit before any extensions are present. */
RwBool rwPluginRegistrySetStaticPluginsSize(RwPluginRegistry *reg, RwInt32 size)
{
    if (reg->sizeOfStruct == reg->origSizeOfStruct) {
        if (reg->maxSizeOfStruct <= 0 || size < reg->maxSizeOfStruct)
            reg->maxSizeOfStruct = reg->sizeOfStruct + size;
        reg->staticAlloc = TRUE;
        return TRUE;
    }
    return FALSE;
}

/* Append a word-aligned extension, reusing the offset for duplicate IDs. */
RwInt32 rwPluginRegistryAddPlugin(RwPluginRegistry *reg, RwInt32 size, RwUInt32 id,
    RwPluginObjectConstructor construct, RwPluginObjectDestructor destruct,
    RwPluginObjectCopy copy)
{
    RwPluginRegEntry *entry;
    RwInt32 newSize;
    if (toolkitRegEntries) {
        if (rwGetNumEngineInstances()) {
            CORE_ERROR((E_RW_PLUGININIT));
            return -1;
        }
        for (entry = reg->firstRegEntry; entry; entry = entry->nextRegEntry)
            if (entry->pluginID == id)
                return entry->offset;
        newSize = reg->sizeOfStruct + ((size + 3) & ~3);
        if (reg->maxSizeOfStruct && newSize > reg->maxSizeOfStruct)
            return -1;
        entry = ALLOC(toolkitRegEntries);
        if (entry) {
            entry->offset = reg->sizeOfStruct;
            reg->sizeOfStruct = newSize;
            entry->size = size;
            entry->pluginID = id;
            entry->readCB = NULL;
            entry->writeCB = NULL;
            entry->getSizeCB = NULL;
            entry->alwaysCB = NULL;
            entry->constructCB = construct ? construct : PluginDefaultConstructor;
            entry->destructCB = destruct ? destruct : PluginDefaultDestructor;
            entry->copyCB = copy ? copy : PluginDefaultCopy;
            entry->errStrCB = NULL;
            entry->nextRegEntry = NULL;
            entry->prevRegEntry = NULL;
            entry->parentRegistry = reg;
            if (!reg->firstRegEntry) {
                reg->firstRegEntry = entry;
                reg->lastRegEntry = entry;
            } else {
                reg->lastRegEntry->nextRegEntry = entry;
                entry->prevRegEntry = reg->lastRegEntry;
                reg->lastRegEntry = entry;
            }
            return entry->offset;
        }
    }
    return -1;
}

/* Find an extension by its ID. */
RwInt32 rwPluginRegistryGetPluginOffset(const RwPluginRegistry *reg, RwUInt32 id)
{
    RwPluginRegEntry *entry;
    for (entry = reg->firstRegEntry; entry; entry = entry->nextRegEntry)
        if (entry->pluginID == id)
            return entry->offset;
    return -1;
}

/* Construct each extension and unwind earlier ones if a constructor fails. */
const RwPluginRegistry *rwPluginRegistryInitObject(const RwPluginRegistry *reg, void *object)
{
    RwPluginRegEntry *entry;
    for (entry = reg->firstRegEntry; entry; entry = entry->nextRegEntry) {
        if (!entry->constructCB(object, entry->offset, entry->size)) {
            for (entry = entry->prevRegEntry; entry; entry = entry->prevRegEntry)
                entry->destructCB(object, entry->offset, entry->size);
            return NULL;
        }
    }
    return reg;
}

/* Destroy extensions in reverse registration order. */
const RwPluginRegistry *rwPluginRegistryDeInitObject(const RwPluginRegistry *reg, void *object)
{
    RwPluginRegEntry *entry;
    for (entry = reg->lastRegEntry; entry; entry = entry->prevRegEntry)
        entry->destructCB(object, entry->offset, entry->size);
    return reg;
}

/* Copy the registered extensions of an object. */
const RwPluginRegistry *rwPluginRegistryCopyObject(const RwPluginRegistry *reg,
                                                   void *dst, const void *src)
{
    RwPluginRegEntry *entry;
    for (entry = reg->firstRegEntry; entry; entry = entry->nextRegEntry)
        entry->copyCB(dst, src, entry->offset, entry->size);
    return reg;
}

/* Reset the owning registry once and return this entry to the pool. */
static void rwDestroyEntry(void *object, void *data)
{
    RwPluginRegEntry *entry = object;
    RwPluginRegistry *reg = entry->parentRegistry;
    if (reg->firstRegEntry) {
        reg->sizeOfStruct = reg->origSizeOfStruct;
        reg->firstRegEntry = NULL;
        reg->lastRegEntry = NULL;
    }
    FREE(data, entry);
}

/* Leave an extension without a constructor untouched. */
static void *PluginDefaultConstructor(void *object, RwInt32 offset, RwInt32 size)
{
    return object;
}

/* Leave an extension without a destructor untouched. */
static void *PluginDefaultDestructor(void *object, RwInt32 offset, RwInt32 size)
{
    return object;
}

/* Preserve the destination when no copy callback was supplied. */
static void *PluginDefaultCopy(void *dst, const void *src, RwInt32 offset, RwInt32 size)
{
    return dst;
}
