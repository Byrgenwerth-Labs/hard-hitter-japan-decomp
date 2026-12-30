#include "rwprivate.h"

enum {
    GROUP_NEW = -1, GROUP_NORMAL = -2, GROUP_LOCKED = -3,
    NORMAL_LIST = 1, LOCKED_LIST = 2, CACHE_TRANSIENT = 1,
    GS_TEX0 = 6, GS_TEX1 = 0x14, GS_MIPTBP1 = 0x34, GS_MIPTBP2 = 0x36,
    GS_TEXFLUSH = 0x3f, GS_BITBLTBUF = 0x50, GS_TRXPOS, GS_TRXREG, GS_TRXDIR,
    GS_BLOCK_MASK = 0x3fff, PAGE_WORDS = 2048,
    QWORD_BYTES = 16, PACKET_ALIGNMENT = 128
};

static SkyTextureState state = { -1, TRUE };
static SkyCache cGCache;
static void _SkyCacheUploadRaster(RwRaster *raster, RwInt32 context);
static void _nullCacheUploadRaster(RwRaster *raster, RwInt32 context);

enum {
    DMA_LIMIT = 0x7fee, LOCAL_LIMIT = 0x3ed, UPLOAD_POOL = 2,
    DMA_CNT = 0x10000000, DMA_REF = 0x30000000, DMA_CALL = 0x50000000,
    DMA_RET = 0x60000000, DMA_END = 0xf0000000U, VIF_DIRECT = 0x50000000,
    CHAIN_PACKET = 0x88000501U, IMAGE_PACKET = 0x88000102U
};
#define GS_IMAGE 0x0800000000000000ULL
#define GS_AD 0x1000000000000000ULL
#define GIF_END 0x8000
#define DIRECT(n) ((RwUInt64)(VIF_DIRECT | (n)) << 32)
#define PACKET_BASE(p) ((RwUInt128 *)(((RwUInt32)(p) + 127) & ~127U))
#define UPLOAD_BYTES(bytes) (176 + 48 * (1 + (((bytes) + 15) / (DMA_LIMIT * 16))))

/* Write an image transfer chain, splitting the source at the DMA count limit. */
static __inline__ void *fillUpload(void *buffer, RwUInt8 *pixels, RwUInt64 bytes,
                                   RwUInt8 persistent)
{
    RwUInt128 direct = skyQword(DIRECT(1), DMA_CNT | 1);
    RwInt32 left = (bytes + 15) >> 4;
    RwInt32 chunks = (left + DMA_LIMIT - 1) / DMA_LIMIT;
    RwUInt128 *out = PACKET_BASE(buffer);
    RwInt32 i;

    for (i = 0; i < chunks; i++) {
        RwUInt32 count = left > DMA_LIMIT ? DMA_LIMIT : left;
        *out++ = direct;
        *out++ = skyQword(0, GS_IMAGE | count);
        *out++ = skyQword(DIRECT(count), ((RwUInt64)(RwUInt32)pixels << 32) |
                          DMA_REF | count);
        pixels += DMA_LIMIT * QWORD_BYTES;
        left -= DMA_LIMIT;
    }
    *out++ = skyQword(DIRECT(2), persistent ? DMA_RET | 2 : DMA_END | 2);
    *out++ = GIF_AD(1);
    *out++ = state.flush;
    SyncDCache(PACKET_BASE(buffer), (RwUInt8 *)out + 127);
    return buffer;
}

/* Allocate the chain in permanent or circular memory and fill it. */
static void *buildPktForUpLoadAlignedContiguousRectangle(
    RwUInt32 width, RwUInt32 height, RwUInt8 *pixels, RwUInt32 depth, RwUInt8 persistent)
{
    RwUInt64 bytes = (width * height * depth) >> 3;
    void *buffer;
    if (persistent)
        buffer = ourGlobals.memoryFuncs.rwmalloc((RwInt32)UPLOAD_BYTES(bytes));
    else
        buffer = circularMalloc(circAllocator, UPLOAD_BYTES(bytes), UPLOAD_POOL);
    return fillUpload(buffer, pixels, bytes, persistent);
}

/* Program the GS transfer registers for a host-to-local rectangle. */
static __inline__ void setupTransfer(RwUInt32 width, RwUInt32 height, RwUInt32 addr,
                                     RwUInt32 pitch, RwUInt32 psm)
{
    RwUInt64 blit = ((RwUInt64)psm << 56) | ((RwUInt64)pitch << 48) |
                    ((RwUInt64)(addr & GS_BLOCK_MASK) << 32) |
                    ((RwUInt64)psm << 24) | (10 << 16);
    SKY_EMIT(state.flush);
    SKY_EMIT(skyQword(GS_BITBLTBUF, blit));
    SKY_EMIT(state.position);
    SKY_EMIT(skyQword(GS_TRXREG, ((RwUInt64)height << 32) | width));
    SKY_EMIT(state.direction);
}

/* Call a retained DMA chain or submit a one-use chain. */
static void dispatchUpLoadAlignedContiguousRectangle(
    RwUInt32 width, RwUInt32 height, RwUInt32 addr, RwUInt32 pitch, RwUInt32 psm,
    void *buffer, RwUInt8 persistent)
{
    if (persistent) {
        sweOpenLocalPkt(1, 0);
        SKY_EMIT(state.setup);
        setupTransfer(width, height, addr, pitch, psm);
        sweFinaliseOpenLocalPkt(CHAIN_PACKET, -4);
        SKY_EMIT(skyQword(0, ((RwUInt64)(RwUInt32)PACKET_BASE(buffer) << 32) | DMA_CALL));
        SKY_EMIT(skyQword(0, DMA_END));
        sweFinaliseOpenLocalPkt(1, 0);
    } else {
        sweCloseLocalPkt();
        sweOpenLocalPkt(1, 0);
        SKY_EMIT(state.setup);
        setupTransfer(width, height, addr, pitch, psm);
        _sweAddPkt(PACKET_BASE(buffer), IMAGE_PACKET);
        _sweFlush();
    }
}

/* Send one DMA reference per aligned scanline, allowing for source padding. */
static void upLoadAlignedRectangle(RwUInt32 width, RwUInt32 height, RwUInt8 *pixels,
                                   RwUInt32 addr, RwUInt32 pitch, RwUInt32 depth,
                                   RwUInt32 psm, RwUInt32 stride)
{
    RwUInt128 direct = skyQword(DIRECT(1), DMA_CNT | 1);
    RwUInt64 count = (((width * depth) >> 3) + 15) >> 4;
    RwUInt32 y;
    RwUInt128 *buffer, *out;

    width = count * 128 / depth;
    sweCloseLocalPkt();
    sweOpenLocalPkt(1, 0);
    buffer = circularMalloc(circAllocator, (height + 1) * 3 * sizeof(*out), UPLOAD_POOL);
    SKY_EMIT(state.setup);
    setupTransfer(width, height, addr, pitch, psm);
    out = buffer;
    for (y = 0; y < height; y++) {
        *out++ = direct;
        *out++ = skyQword(0, GS_IMAGE | count);
        *out++ = skyQword(DIRECT(count), ((RwUInt64)(RwUInt32)pixels << 32) |
                          DMA_REF | count);
        pixels += stride;
    }
    *out++ = skyQword(DIRECT(2), DMA_END | 2);
    *out++ = GIF_AD(1);
    *out++ = state.flush;
    SyncDCache(buffer, (RwUInt8 *)out + 127);
    _sweAddPkt(buffer, IMAGE_PACKET);
    _sweFlush();
}

#define IMAGE_TAG(n) skyQword(0, GS_IMAGE | GIF_END | ((n) > LOCAL_LIMIT ? LOCAL_LIMIT : (n)))
#define COPY_PIXELS(type, readPixel) {                                   \
    const type *in = (const type *)pixels;                               \
    for (y = 0; y < height; y++) {                                       \
        for (x = 0; x < width; x++) {                                    \
            RwUInt64 value = readPixel;                                  \
            if (bit < 64)                                                \
                low |= value << bit;                                     \
            else                                                         \
                high |= value << (bit - 64);                             \
            bit += depth;                                                \
            if (bit >= 128) {                                            \
                SKY_EMIT(skyQword(high, low));                           \
                if (++written >= LOCAL_LIMIT) {                          \
                    remaining -= LOCAL_LIMIT;                            \
                    if (remaining) {                                     \
                        sweCloseLocalPkt();                              \
                        sweOpenLocalPkt(1, remaining + 4);               \
                        SKY_EMIT(IMAGE_TAG(remaining));                  \
                        written = 0;                                     \
                    }                                                    \
                }                                                        \
                bit = 0;                                                 \
                low = high = 0;                                          \
            }                                                            \
        }                                                                \
        in += skip;                                                      \
    }                                                                    \
}

/* Repack pixels into local packet quadwords when the source is unaligned. */
static void upLoadRectangle(RwUInt32 width, RwUInt32 height, RwUInt8 *pixels,
                            RwUInt32 addr, RwUInt32 pitch, RwUInt32 depth,
                            RwUInt32 psm, RwUInt32 stride)
{
    RwUInt64 remaining = (width * height * depth) >> 3;
    RwUInt64 low, high;
    RwUInt32 bit, written, skip, x, y;

    sweCloseLocalPkt();
    remaining = (remaining + 15) >> 4;
    sweOpenLocalPkt(1, remaining + 7);
    SKY_EMIT(skyQword(0xe, GS_AD | 5));
    setupTransfer(width, height, addr, pitch, psm);
    SKY_EMIT(IMAGE_TAG(remaining));
    skip = (stride * 8) / depth - width;
    bit = written = 0;
    low = high = 0;
    switch (depth) {
    case 4:
        COPY_PIXELS(RwUInt8, (bit & 4) ? *in++ >> 4 : *in & 15);
        break;
    case 8:
        COPY_PIXELS(RwUInt8, *in++);
        break;
    case 16:
        COPY_PIXELS(RwUInt16, *in++);
        break;
    default:
        COPY_PIXELS(RwUInt32, *in++);
        break;
    }
    if (bit)
        SKY_EMIT(skyQword(high, low));
    sweCloseLocalPkt();
    sweOpenLocalPkt(1, 3);
    SKY_EMIT(GIF_AD(1));
    SKY_EMIT(state.flush);
    sweCloseLocalPkt();
    _sweFlush();
}

#define NEXT_LEVEL(p, bytes) do {                                        \
    (p) += (bytes);                                                      \
    if ((RwUInt32)(p) & 15)                                             \
        (p) = (RwUInt8 *)(((RwUInt32)(p) + 15) & ~15U);                 \
} while (0)

#define PALETTE_DIMS                                                    \
    static const RwInt32 palWidths[8] = { 8, 8, 8, 8, 16, 16, 16, 16 }; \
    static const RwInt32 palHeights[8] = { 2, 2, 2, 2, 16, 16, 16, 16 }

/* Determine the transfer depth of a GS color lookup table. */
static __inline__ RwUInt32 clutDepth(RwUInt32 psm)
{
    switch (psm) {
    case 0: return 32;
    case 2: return 16;
    default: return 16;
    }
}

/* Construct any missing transfer chains without dispatching them. */
void skyPrepareUploadRaster(RwRaster *raster)
{
    PALETTE_DIMS;
    SkyRasterData *ext = SKY_RASTER(raster);
    RwInt32 depth = raster->depth;
    RwBool contiguous = raster->stride == (raster->width * depth >> 3);
    RwUInt8 *pixels = raster->cpPixels;
    RwInt32 level;

    for (level = 0; level <= (ext->levels >> 2); level++) {
        RwInt32 width = raster->width >> level;
        RwInt32 height = raster->height >> level;
        RwInt32 stride = raster->stride >> level;
        if (!((RwUInt32)pixels & 15) && contiguous) {
            if (!ext->packets[level])
                ext->packets[level] = buildPktForUpLoadAlignedContiguousRectangle(
                    width, height, pixels, depth, ext->persistent);
            if (!ext->persistent)
                ext->packets[level] = NULL;
        }
        NEXT_LEVEL(pixels, stride * height);
    }
    if (ext->paletteSize && raster->depth <= 8) {
        RwInt32 width = palWidths[raster->depth - 1];
        RwInt32 height = palHeights[raster->depth - 1];
        RwUInt32 bits = clutDepth((ext->tex0.hi >> 19) & 15);
        if (!ext->palettePacket)
            ext->palettePacket = buildPktForUpLoadAlignedContiguousRectangle(
                width, height, raster->palette, bits, ext->persistent);
        if (!ext->persistent)
            ext->palettePacket = NULL;
    }
}

#define UNPACK_MIPS(reg, first) {                                        \
    RwUInt64 value = SKY_REGISTER(reg);                                  \
    offsets[first] = value & GS_BLOCK_MASK;                              \
    offsets[first + 1] = (value >> 20) & GS_BLOCK_MASK;                  \
    offsets[first + 2] = (value >> 40) & GS_BLOCK_MASK;                  \
    pitches[first] = (value >> 14) & 63;                                 \
    pitches[first + 1] = (value >> 34) & 63;                             \
    pitches[first + 2] = (value >> 54) & 63;                             \
}

/* Send each mip level and its CLUT. The reference update uses the original
 * EE interrupt instructions and the COP0 status register. */
static void skyUploadRaster(RwRaster *raster, RwUInt32 base)
{
    PALETTE_DIMS;
    SkyRasterData *ext = SKY_RASTER(raster);
    RwInt32 offsets[7], pitches[7], level;
    RwInt32 depth = raster->depth;
    RwUInt32 psm = (ext->tex0.lo >> 20) & 63;
    RwBool contiguous = raster->stride == (raster->width * depth >> 3);
    RwUInt8 *pixels = raster->cpPixels;
    RwInt32 refs;

    switch (ext->levels >> 2) {
    default:
        UNPACK_MIPS(ext->miptbp2, 4);
        /* fall through */
    case 3:
    case 2:
    case 1:
        UNPACK_MIPS(ext->miptbp1, 1);
        /* fall through */
    case 0:
        offsets[0] = 0;
        pitches[0] = (ext->tex0.lo >> 14) & 63;
        break;
    }
    for (level = 0; level <= (ext->levels >> 2); level++) {
        RwInt32 width = raster->width >> level;
        RwInt32 height = raster->height >> level;
        RwInt32 stride = raster->stride >> level;
        RwUInt32 addr = base + offsets[level];

        if (!((RwUInt32)pixels & 15)) {
            if (contiguous) {
                if (!ext->packets[level])
                    ext->packets[level] = buildPktForUpLoadAlignedContiguousRectangle(
                        width, height, pixels, depth, ext->persistent);
                dispatchUpLoadAlignedContiguousRectangle(width, height, addr,
                    pitches[level], psm, ext->packets[level], ext->persistent);
                if (!ext->persistent)
                    ext->packets[level] = NULL;
            } else {
                upLoadAlignedRectangle(width, height, pixels, addr, pitches[level],
                                       depth, psm, stride);
            }
        } else {
            upLoadRectangle(width, height, pixels, addr, pitches[level], depth, psm, stride);
        }
        NEXT_LEVEL(pixels, stride * height);
    }
    if (ext->paletteSize && raster->depth <= 8) {
        RwUInt32 addr = base + ext->paletteOffset;
        RwInt32 width = palWidths[raster->depth - 1];
        RwInt32 height = palHeights[raster->depth - 1];
        RwUInt32 format = (ext->tex0.hi >> 19) & 15;
        RwUInt32 bits = clutDepth(format);
        if (!ext->palettePacket)
            ext->palettePacket = buildPktForUpLoadAlignedContiguousRectangle(
                width, height, raster->palette, bits, ext->persistent);
        dispatchUpLoadAlignedContiguousRectangle(width, height, addr, 1, format,
                                                ext->palettePacket, ext->persistent);
        if (!ext->persistent)
            ext->palettePacket = NULL;
    }
    refs = ext->refs;
    __asm__("1: di\n\tsync.p\n\tmfc0 $2,$12\n\tnop\n\tand $2,$2,%0\n\tbnez $2,1b"
            : : "r"(0x10000) : "$2", "memory");
    ext->refs = refs + 1;
    __asm__("ei" : : : "memory");
    if (++ext->pending == 1)
        _sweProcrastinatedAddURef(ext);
}

#define BLOCK_OF(p, field) ((SkyBlock *)((RwUInt8 *)(p) - (RwUInt32)&((SkyBlock *)0)->field))
#define CLEAR_LINK(p) ((p)->next = (p)->prev = NULL)
#define INIT_LIST(l) do {                                                \
    RwLLLink *head = &(l).link;                                          \
    head->next = head->prev = head;                                      \
} while (0)

#define INSERT_AFTER(at, p) do {                                            \
    (p)->next = (at)->next;                                              \
    (p)->prev = (at);                                                    \
    (at)->next->prev = (p);                                              \
    (at)->next = (p);                                                    \
} while (0)
#define REMOVE_LINK(p) do {                                                 \
    (p)->prev->next = (p)->next;                                         \
    (p)->next->prev = (p)->prev;                                         \
    CLEAR_LINK(p);                                                       \
} while (0)

/* Keep the free list ordered by increasing size. */
static __inline__ void insertFree(SkyMemory *memory, SkyBlock *block)
{
    RwLLLink *at = memory->free.link.next;
    while (at != &memory->free.link && BLOCK_OF(at, link)->size < block->size)
        at = at->next;
    at = at->prev;
    INSERT_AFTER(at, &block->link);
}

/* Take a free block and split off the unused tail if a descriptor is available. */
static __inline__ void takeBlock(SkyMemory *memory, SkyBlock *block, RwInt32 size)
{
    REMOVE_LINK(&block->link);
    block->used = TRUE;
    block->group = GROUP_NEW;
    if (block->size != size && memory->spare.link.next != &memory->spare.link) {
        RwLLLink *link = memory->spare.link.next;
        SkyBlock *tail = BLOCK_OF(link, link);
        link->prev->next = link->next;
        link->next->prev = link->prev;
        tail->used = FALSE;
        tail->prev = block;
        tail->next = block->next;
        tail->address = block->address + size;
        block->next->prev = tail;
        tail->size = block->size - size;
        block->next = tail;
        CLEAR_LINK(&tail->age);
        block->size = size;
        insertFree(memory, tail);
    }
}

/* Allocate the smallest free span that can hold the texture. */
static SkyBlock *_SkyMemoryAlloc(SkyMemory *memory, RwInt32 size)
{
    RwLLLink *link;
    for (link = memory->free.link.next; link != &memory->free.link; link = link->next) {
        SkyBlock *block = BLOCK_OF(link, link);
        if (block->size >= size) {
            takeBlock(memory, block, size);
            return block;
        }
    }
    return NULL;
}

/* Coalesce adjacent free spans, recycling the redundant descriptors. */
static SkyBlock *_SkyMemoryFree(SkyMemory *memory, SkyBlock *block)
{
    SkyBlock *prev = block->prev, *next;
    block->used = FALSE;
    if (!prev->used) {
        REMOVE_LINK(&prev->link);
        prev->size += block->size;
        prev->next = block->next;
        block->next->prev = prev;
        INSERT_AFTER(&memory->spare.link, &block->link);
        block = prev;
    }
    next = block->next;
    if (!next->used) {
        REMOVE_LINK(&next->link);
        next->address -= block->size;
        next->prev = block->prev;
        next->size += block->size;
        block->prev->next = next;
        INSERT_AFTER(&memory->spare.link, &block->link);
        block = next;
    }
    insertFree(memory, block);
    return block;
}

/* Build the descriptor pool and one initial free span with a sentinel. */
static RwBool _SkyMemoryInitialise(SkyMemory *memory, RwInt32 start, RwInt32 size)
{
    RwInt32 i;
    SkyBlock *blocks = ourGlobals.memoryFuncs.rwmalloc(
        (RwInt32)(skyGNumTexMemBlocks * sizeof(SkyBlock)));
    SkyBlock *boundary = &cGCache.memory.boundary;

    memory->blocks = blocks;
    INIT_LIST(memory->spare);
    for (i = 1; i < skyGNumTexMemBlocks; i++)
        INSERT_AFTER(&memory->spare.link, &blocks[i].link);
    INIT_LIST(memory->free);
    boundary->used = TRUE;
    boundary->address = 0;
    boundary->size = 0;
    boundary->prev = blocks;
    boundary->next = blocks;
    blocks->prev = boundary;
    blocks->next = boundary;
    blocks->address = start;
    blocks->size = size;
    blocks->used = FALSE;
    blocks->raster = NULL;
    CLEAR_LINK(&blocks->age);
    INSERT_AFTER(&memory->free.link, &blocks->link);
    return TRUE;
}

/* Remove both cache links and detach the raster before merging the span. */
static __inline__ SkyBlock *releaseBlock(SkyBlock *block)
{
    RwRaster *raster = block->raster;
    block->raster = NULL;
    SKY_RASTER(raster)->cache.block = NULL;
    if (block->link.next) {
        if (block->link.next == block->link.prev && block->group >= 0)
            cGCache.groups[block->group].active = FALSE;
        block->group = GROUP_NEW;
        REMOVE_LINK(&block->link);
    }
    if (block->age.next)
        REMOVE_LINK(&block->age);
    if (cGCache.raster == raster)
        cGCache.raster = NULL;
    return _SkyMemoryFree(&cGCache.memory, block);
}

/* Discard every texture that has aged out of the two frame lists. */
static RwBool _SkyCacheFlushUnused(void)
{
    RwLLLink *link = cGCache.unused.link.next;
    if (link == &cGCache.unused.link)
        return FALSE;
    do {
        SkyBlock *block = BLOCK_OF(link, age);
        link = link->next;
        releaseBlock(block);
    } while (link != &cGCache.unused.link);
    return TRUE;
}

/* Promote a texture in its usage group and refresh its frame link. */
static void _SkyCacheRasterAccess(SkyBlock *block)
{
    SkyCacheGroup *group;
    if (block->link.next)
        REMOVE_LINK(&block->link);
    switch (block->group) {
    case GROUP_NEW:
        block->group = GROUP_NORMAL;
        group = &cGCache.groups[NORMAL_LIST];
        break;
    case GROUP_NORMAL:
        group = &cGCache.groups[NORMAL_LIST];
        break;
    case GROUP_LOCKED:
        group = &cGCache.groups[LOCKED_LIST];
        break;
    default:
        group = &cGCache.groups[block->group];
        break;
    }
    group->hits++;
    INSERT_AFTER(&group->blocks.link, &block->link);
    if (block->age.next)
        REMOVE_LINK(&block->age);
    if (group != &cGCache.groups[LOCKED_LIST]) {
        if (cGCache.flags & CACHE_TRANSIENT) {
            INSERT_AFTER(&cGCache.unused.link, &block->age);
        } else {
            INSERT_AFTER(&cGCache.current.link, &block->age);
        }
    }
}

/* Evict a candidate and alternately free its neighbors until the span fits. */
static SkyBlock *_SkyCacheCreateSpace(RwInt32 size)
{
    SkyCacheGroup *group = &cGCache.groups[NORMAL_LIST];
    SkyBlock *block;
    RwBool forward = FALSE;
    if (group->blocks.link.next != &group->blocks.link) {
        group->evictions++;
        if (group->newestFirst)
            block = BLOCK_OF(group->blocks.link.next, link);
        else
            block = BLOCK_OF(group->blocks.link.prev, link);
    } else {
        RwLLLink *link;
        if (cGCache.previous.link.next != &cGCache.previous.link)
            link = cGCache.previous.link.prev;
        else if (cGCache.current.link.next != &cGCache.current.link)
            link = cGCache.current.link.prev;
        else
            link = cGCache.groups[LOCKED_LIST].blocks.link.prev;
        block = BLOCK_OF(link, age);
    }
    block = releaseBlock(block);
    while (block->size < size) {
        SkyBlock *other = forward ? block->next : block->prev;
        forward ^= 1;
        if (other != &cGCache.memory.boundary)
            block = releaseBlock(other);
    }
    takeBlock(&cGCache.memory, block, size);
    return block;
}

/* Set up cache lists and select the initial upload callback. */
RwBool _SkyCacheInitialise(SkyCache *cache, RwInt32 start, RwInt32 size)
{
    if (state.enabled) {
        if (!_SkyMemoryInitialise(&cache->memory, start, size)) {
            RwError error;
            error.pluginID = 1;
            error.errorCode = _rwerror(2, "Unable to initialiase memory for Cache");
            RwErrorSet(&error);
            return FALSE;
        }
        INIT_LIST(cache->current);
        INIT_LIST(cache->previous);
        INIT_LIST(cache->unused);
        INIT_LIST(cache->groups[NORMAL_LIST].blocks);
        INIT_LIST(cache->groups[LOCKED_LIST].blocks);
    }
    state.start = start;
    cache->flags = 0;
    cache->raster = NULL;
    cache->enabled = state.enabled;
    if (cache->enabled)
        cache->upload = _SkyCacheUploadRaster;
    else
        cache->upload = _nullCacheUploadRaster;
    return TRUE;
}

/* Send the TEX and MIPTBP registers for one GS context. */
static __inline__ void bindRaster(RwRaster *raster, SkyRasterData *ext, RwInt32 context)
{
    RwUInt64 tex0, base;
    sweOpenLocalPkt(1, 0);
    SKY_EMIT(GIF_AD(4));
    tex0 = SKY_REGISTER(ext->tex0);
    if ((raster->cType & rwRASTERTYPEMASK) == rwRASTERTYPECAMERA) {
        RwUInt64 frame = (skyFrameBit & 1) ? db.draw[1].frame : db.draw[0].frame;
        tex0 = (tex0 & ~(RwUInt64)GS_BLOCK_MASK) |
               ((ext->tex0.lo & GS_BLOCK_MASK) + ((frame & 0x1ff) << 5));
    }
    SKY_EMIT(skyQword(context ? GS_TEX0 + 1 : GS_TEX0, tex0));
    skyTex1_1 &= ~0xfff0000021cULL;
    skyTex1_1 |= ext->levels | ((RwUInt64)(ext->lod & 0xfff) << 32) |
                 ((RwUInt64)((ext->lod >> 12) & 3) << 19);
    SKY_EMIT(skyQword(context ? GS_TEX1 + 1 : GS_TEX1, skyTex1_1));
    base = ext->tex0.lo & GS_BLOCK_MASK;
    base = base | (base << 20) | (base << 40);
    if (cGCache.enabled)
        SKY_EMIT(skyQword(context ? GS_MIPTBP1 + 1 : GS_MIPTBP1,
                          SKY_REGISTER(ext->miptbp1) + base));
    else
        SKY_EMIT(skyQword(context ? GS_MIPTBP1 + 1 : GS_MIPTBP1,
                          SKY_REGISTER(ext->miptbp1)));
    SKY_EMIT(skyQword(context ? GS_MIPTBP2 + 1 : GS_MIPTBP2,
                      SKY_REGISTER(ext->miptbp2) + base));
}

/* Restore the last selected texture after another packet changed GS state. */
void skyTexCacheRestore(void)
{
    RwRaster *raster = cGCache.raster;
    if (raster)
        bindRaster(raster, SKY_RASTER(raster), cGCache.context);
}

/* Ensure a texture is resident and make it current. */
void skyTexCacheAccessRaster(RwRaster *raster, RwInt32 context)
{
    SkyRasterData *ext = SKY_RASTER(raster);
    if (cGCache.raster != raster) {
        if (!ext->cache.block && !(raster->cType & rwRASTERDONTALLOCATE))
            cGCache.upload(raster, context);
        bindRaster(raster, ext, context);
        cGCache.context = context;
        cGCache.raster = raster;
    }
    if (cGCache.enabled && ext->cache.block)
        _SkyCacheRasterAccess(ext->cache.block);
}

/* Return a resident raster's storage to the cache. */
void skyTexCacheReleaseRaster(RwRaster *raster)
{
    SkyRasterData *ext = SKY_RASTER(raster);
    if (cGCache.enabled && ext->cache.block)
        releaseBlock(ext->cache.block);
}

/* Walk the spans in address order and free each resident texture. */
void skyTexCacheFlush(void)
{
    SkyBlock *block = cGCache.memory.boundary.next;
    do {
        if (block->used)
            block = releaseBlock(block);
        block = block->next;
    } while (block != &cGCache.memory.boundary);
    cGCache.raster = NULL;
}

/* Age textures by one frame and reset the normal group's statistics. */
void skyTexCacheEndFrame(void)
{
    if (cGCache.enabled) {
        RwLLLink *first = cGCache.previous.link.next;
        if (first != &cGCache.previous.link) {
            first->prev = &cGCache.unused.link;
            cGCache.previous.link.prev->next = cGCache.unused.link.next;
            cGCache.unused.link.next->prev = cGCache.previous.link.prev;
            cGCache.unused.link.next = first;
            INIT_LIST(cGCache.previous);
        }
        if (cGCache.current.link.next != &cGCache.current.link) {
            cGCache.previous.link.next = cGCache.current.link.next;
            cGCache.previous.link.prev = cGCache.current.link.prev;
            cGCache.previous.link.next->prev = &cGCache.previous.link;
            cGCache.previous.link.prev->next = &cGCache.previous.link;
        }
        INIT_LIST(cGCache.current);
    }
    cGCache.groups[NORMAL_LIST].hits = 0;
    cGCache.groups[NORMAL_LIST].evictions = 0;
}

/* Set the flags used when recording texture accesses. */
RwBool RpSkyTextureCacheSetState(RwInt32 flags)
{
    cGCache.flags = flags;
    return TRUE;
}

/* Flush resident textures and release the descriptor pool. */
RwBool skyTexCacheCloseCache(void)
{
    if (cGCache.enabled) {
        skyTexCacheFlush();
        if (cGCache.memory.blocks) {
            ourGlobals.memoryFuncs.rwfree(cGCache.memory.blocks);
            cGCache.memory.blocks = NULL;
        }
    }
    return TRUE;
}

/* Prepare fixed transfer tags and initialize texture memory. */
RwBool skyTexCacheOpenCache(RwInt32 start, RwInt32 size)
{
    state.dma = skyQword(0, 0x10000001);
    state.setup = GIF_AD(5);
    state.flush = skyQword(GS_TEXFLUSH, 0);
    state.position = skyQword(GS_TRXPOS, 0);
    state.direction = skyQword(GS_TRXDIR, 0);
    return _SkyCacheInitialise(&cGCache, start, size) != FALSE;
}

/* Return the raster address encoded in the low 13 bits. */
RwUInt32 skyTexCacheRasterGetAddr(RwRaster *raster)
{
    return SKY_RASTER(raster)->tex0.lo & 0x1fff;
}

/* Move a raster into or out of the locked group. */
void skyTexCacheRasterLock(RwRaster *raster, RwBool lock)
{
    SkyRasterData *ext = SKY_RASTER(raster);
    if (cGCache.enabled) {
        if (lock) {
            if (!ext->locked) {
                if (!ext->cache.block)
                    skyTexCacheAccessRaster(raster, 0);
                ext->locked = TRUE;
                ext->cache.block->group = GROUP_LOCKED;
                _SkyCacheRasterAccess(ext->cache.block);
            }
        } else if (ext->locked == TRUE) {
            ext->locked = FALSE;
            if (ext->cache.block) {
                ext->cache.block->group = GROUP_NEW;
                _SkyCacheRasterAccess(ext->cache.block);
            }
        }
    }
}

/* Store both halves of TEX0 in the raster extension. */
RwRaster *skyTexSetTex0(RwRaster *raster, RwUInt32 high, RwUInt32 low)
{
    SkyRasterData *ext = SKY_RASTER(raster);
    if (ext) {
        ext->tex0.lo = low;
        ext->tex0.hi = high;
    }
    return raster;
}

/* Retrieve both halves of TEX0 from the raster extension. */
RwRaster *skyTexGetTex0(RwRaster *raster, RwUInt32 *high, RwUInt32 *low)
{
    SkyRasterData *ext = SKY_RASTER(raster);
    if (ext) {
        *high = ext->tex0.hi;
        *low = ext->tex0.lo;
    }
    return raster;
}

/* Store both halves of MIPTBP1 in the raster extension. */
RwRaster *skyTexSetMiptbp1(RwRaster *raster, RwUInt32 high, RwUInt32 low)
{
    SkyRasterData *ext = SKY_RASTER(raster);
    if (ext) {
        ext->miptbp1.lo = low;
        ext->miptbp1.hi = high;
    }
    return raster;
}

/* Retrieve both halves of MIPTBP1 from the raster extension. */
RwRaster *skyTexGetMiptbp1(RwRaster *raster, RwUInt32 *high, RwUInt32 *low)
{
    SkyRasterData *ext = SKY_RASTER(raster);
    if (ext) {
        *high = ext->miptbp1.hi;
        *low = ext->miptbp1.lo;
    }
    return raster;
}

/* Return the address at which texture storage begins. */
RwInt32 skyTexGetStartAddress(void)
{
    return state.start;
}

/* Disable automatic caching before the cache opens. */
RwBool skyTexCacheDisable(void)
{
    if (!cacheOpened) {
        state.enabled = FALSE;
        return TRUE;
    }
    return FALSE;
}

/* Choose the pixel transfer path by source alignment. */
RwBool skyUploadPixelData(RwUInt32 width, RwUInt32 height, RwUInt8 *pixels,
                          RwUInt32 addr, RwUInt32 pitch, RwUInt32 depth,
                          RwUInt32 psm, RwUInt32 stride)
{
    if (!((RwUInt32)pixels & 15))
        upLoadAlignedRectangle(width, height, pixels, addr, pitch, depth, psm, stride);
    else
        upLoadRectangle(width, height, pixels, addr, pitch, depth, psm, stride);
    return TRUE;
}

/* Mark externally managed pixel data valid or invalid. */
RwRaster *skyTexCacheValidateRaster(RwRaster *raster, RwBool valid)
{
    if (!state.enabled) {
        SkyRasterData *ext = SKY_RASTER(raster);
        if (ext) {
            ext->cache.valid = valid != FALSE;
            return raster;
        }
    }
    return NULL;
}

/* Register the upload routine for externally managed storage. */
RwBool skyTexCacheSetCallback(SkyUploadFn upload)
{
    if (!cGCache.enabled && upload) {
        cGCache.upload = upload;
        return TRUE;
    }
    return FALSE;
}

/* Leave externally managed texture data in place. */
static void _nullCacheUploadRaster(RwRaster *raster, RwInt32 context)
{
}

/* Populate an existing aligned upload buffer and return its original address. */
void *skyFillInPktForUpLoadAlignedContiguousRectangle(void *buffer, RwUInt8 *pixels,
                                                      RwUInt64 bytes, RwUInt8 persistent)
{
    return fillUpload(buffer, pixels, bytes, persistent);
}

/* Allocate whole GS pages and relocate texture and palette addresses. */
static void _SkyCacheUploadRaster(RwRaster *raster, RwInt32 context)
{
    SkyRasterData *ext = SKY_RASTER(raster);
    RwInt32 size = (ext->size + PAGE_WORDS - 1) & ~(PAGE_WORDS - 1U);
    SkyBlock *block = _SkyMemoryAlloc(&cGCache.memory, size);
    RwUInt32 base;

    if (!block) {
        if (_SkyCacheFlushUnused())
            block = _SkyMemoryAlloc(&cGCache.memory, size);
        if (!block)
            block = _SkyCacheCreateSpace(size);
    }
    base = block->address >> 6;
    ext->tex0.lo = (ext->tex0.lo & ~GS_BLOCK_MASK) | (base & GS_BLOCK_MASK);
    ext->tex0.hi = (ext->tex0.hi & ~(GS_BLOCK_MASK << 5)) |
                   (((base + ext->paletteOffset) & GS_BLOCK_MASK) << 5);
    block->raster = raster;
    ext->cache.block = block;
    skyUploadRaster(raster, ext->tex0.lo & GS_BLOCK_MASK);
}
