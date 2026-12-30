#include "rwprivate.h"

#define SCRATCH ((u_long128 *)0x70000000)
#define PACKET_MIN 32
#define PACKET_MAX 1022
#define GROW_LIMIT 2000
#define CHAIN_ENTRIES 128
#define MAX_REF 0xffff
#define FIRST_REF_COUNT 128
#define CHAIN_ALLOC() ourGlobals.memoryAlloc(state_chainBlockFreeList)
#define CHAIN_FREE(p) ourGlobals.memoryFree(state_chainBlockFreeList, p)
#define DMA_ID(t) (((t) >> 28) & 15)
#define DMA_STOP(t) (DMA_ID(t) == 8 || DMA_ID(t) == 15)
#define DMA_TARGET(t) ((RwUInt64 *)((t) >> 32))
#define DMAC_STAT ((RwUInt32 *)0x1000e010)
#define VIF0_ERR ((RwUInt32 *)0x10003820)
#define VIF1_ERR ((RwUInt32 *)0x10003c20)
#define VIF1_CHCR ((RwUInt32 *)0x10009000)
#define GIF_CHCR ((RwUInt32 *)0x1000a000)
#define AUTO_STOP 4
#define AUTO_BOTH 3
#define SYNC() asm("sync" : : : "memory")

RwInt32 sweMaxFlips = 3;
static RwInt32 sweHandlerVIF0Hid = -1, sweHandlerVIF1Hid = -1, sweHandlerGIFHid = -1;
static RwInt32 sweVSYNCHandlerHid = -1;
RwBool sweFlipPending;
RwInt32 sweAutoFlip, sweNumFlipsInQueue;
RwUInt64 sweFrameRenderCount, sweFrameRenderCount2;
static SweRef **swePURefList;
static RwInt32 swePURefMaxSize, swePURefSize;
RwBool sweUseHalfOffset;
RwUInt64 sweCurrentHalfOffset;
RwInt32 sweDebugMark = 0x8000;
RwInt32 swePreAllocSize, swePreAllocCount;
RwBool swePreAllocLimit;
RwInt32 sweLocalPacketState, sweLocalPacketSize;
u_long128 *sweRealLocalPacketBase, *sweLocalPacketHigh, *sweLocalPacket;
SweTag *sweLocalPacketBase;
CircularAllocator *circAllocator;
SweEntry *sweCurrentBase, *sweChainEnd, *sweChainBase, *sweCurrentBlockBase;
RwInt32 sweNumDispatched, sweNumHandler;
void *swePacketToAddFirst;
RwUInt32 swePacketToAddFirstChannel;
static RwBool sweOwnVBON, sweOwnVIF0, sweOwnVIF1, sweOwnGIF, sweDispatching;
static SkyDisplay *sweFlipSt;
static RwInt32 sweFlipId;
static void *sweVU0pkt, *sweVU1pkt, *sweGIFpkt;
static RwFreeList *state_chainBlockFreeList;
static SweChannel *dmaChanFromSPR, *dmaChanGIF, *dmaChanVIF0, *dmaChanVIF1;

/* Reserve the last entry of each chain block for a link to the next. */
static inline RwBool queuePacket(void *packet, RwUInt32 channel)
{
    SweEntry *base = sweCurrentBlockBase, *entry;
    if (sweChainEnd == base + CHAIN_ENTRIES - 1) {
        entry = CHAIN_ALLOC();
        if (!entry)
            return FALSE;
        sweChainEnd->channel = SWE_LINK;
        sweChainEnd->packet = entry;
        base = entry;
    } else
        entry = sweChainEnd;
    entry->channel = channel;
    entry->packet = packet;
    sweCurrentBlockBase = base;
    sweChainEnd = entry + 1;
    return TRUE;
}

/* Poll the EE DMA channel control register for completion of a hardware transfer. */
static inline void waitChannel(SweChannel *channel)
{
    RwUInt32 control;
    do {
        asm("lw %0,%1" : "=r"(control) : "m"(channel->chcr) : "memory");
    } while (control & DMA_RUNNING);
}

/* Finish an outstanding scratchpad transfer before queuing its result. */
static inline void queueTransfer(void)
{
    if (swePacketToAddFirst) {
        waitChannel(dmaChanFromSPR);
        queuePacket(swePacketToAddFirst, swePacketToAddFirstChannel);
        swePacketToAddFirst = NULL;
    }
}

/* Terminate a direct packet with its actual quadword count. */
static inline void finishTag(RwInt32 count)
{
    sweLocalPacketBase->half[0] = DMA_END | (count - 1);
    if (count != 1)
        sweLocalPacketBase->half[1] = (RwUInt64)(VIF_DIRECT | (count - 1)) << 32;
    else
        sweLocalPacketBase->half[1] = 0;
}

/* Reset the local staging area after submission. */
static inline void clearLocal(void)
{
    sweLocalPacketSize = 0;
    sweLocalPacketBase = NULL;
    sweRealLocalPacketBase = NULL;
    sweLocalPacketHigh = NULL;
    sweLocalPacket = NULL;
    sweLocalPacketState = 0;
}

/* Send a finished scratchpad packet to its backing store, or release an empty packet. */
void sweCloseLocalPkt(void)
{
    if (sweLocalPacketState) {
        if (sweLocalPacket != SCRATCH) {
            RwInt32 count = sweLocalPacket - (u_long128 *)sweLocalPacketBase;
            if (sweLocalPacketState >= 0)
                finishTag(count);
            count = sweLocalPacket - SCRATCH;
            if (swePacketToAddFirst) {
                queuePacket(swePacketToAddFirst, swePacketToAddFirstChannel);
                swePacketToAddFirst = NULL;
            }
            dmaChanFromSPR->sadr = SCRATCH;
            sceDmaRecvN(dmaChanFromSPR, sweRealLocalPacketBase, count);
            swePacketToAddFirst = sweRealLocalPacketBase;
            if (sweLocalPacketState >= 0)
                swePacketToAddFirstChannel = SWE_DIRECT;
            else
                swePacketToAddFirstChannel = sweLocalPacketState | SWE_CIRCULAR;
            sweLocalPacketState = 0;
        } else if (sweLocalPacketSize)
            circularFree(circAllocator, sweRealLocalPacketBase);
        clearLocal();
    }
}

/* Submit outstanding reference decrements in batches that fit the count field. */
void sweFlushPURef(void)
{
    if (swePURefSize) {
        while (--swePURefSize != -1) {
            RwInt32 count = swePURefList[swePURefSize]->pending;
            swePURefList[swePURefSize]->pending = 0;
            while (count > 0) {
                RwInt32 n = count > MAX_REF ? MAX_REF : count;
                queuePacket(swePURefList[swePURefSize], SWE_UNREF | (n << 8));
                count -= MAX_REF;
            }
        }
        swePURefSize = 0;
    }
}

/* Reuse an empty end tag when appending to an existing chain. */
static inline void reuseEnd(void)
{
    if (sweLocalPacketState < 0 && ((SweTag *)sweLocalPacket)[-1].word[0] == DMA_END)
        --sweLocalPacket;
}

/* Open a scratchpad packet, growing or closing an existing one as necessary. */
RwBool sweOpenLocalPkt(RwInt32 state, RwInt32 count)
{
    u_long128 *packet;
    if (sweLocalPacketState != state && sweLocalPacketState)
        sweCloseLocalPkt();
    if (sweLocalPacketState) {
        if (count < 0) count = -count;
        if (!count) count = PACKET_MIN;
        if (count && sweLocalPacket + count + 2 > sweLocalPacketHigh) {
            RwUInt32 needed = sweLocalPacket - SCRATCH + count;
            if (needed <= PACKET_MAX) {
                RwUInt32 size = (needed + 2) * sizeof(u_long128);
                packet = circularRealloc(circAllocator, sweRealLocalPacketBase, size);
                if (packet) {
                    sweLocalPacketSize = size;
                    sweLocalPacketHigh = (u_long128 *)((RwUInt8 *)SCRATCH + size) - 2;
                    reuseEnd();
                    sweRealLocalPacketBase = packet;
                    return TRUE;
                }
            }
            sweCloseLocalPkt();
            return sweOpenLocalPkt(state, count);
        } else {
            reuseEnd();
            return TRUE;
        }
    }
    if (count <= 0 && count > -PACKET_MIN)
        count = PACKET_MIN;
    else if (count < 0)
        count = -count;
    if (count > PACKET_MAX)
        count = PACKET_MAX;
    count += 2;
    packet = circularMalloc(circAllocator, count * sizeof(u_long128), SWE_VIF1);
    if (!packet) {
        printf("sweOpenLocalPkt() circularMalloc failed\n");
        return FALSE;
    }
    queueTransfer();
    sweFlushPURef();
    sweRealLocalPacketBase = packet;
    sweLocalPacket = SCRATCH;
    sweLocalPacketHigh = SCRATCH + count - 2;
    sweLocalPacketSize = count * sizeof(u_long128);
    sweLocalPacketBase = (SweTag *)SCRATCH;
    sweLocalPacketState = state;
    if (state >= 0) {
        sweLocalPacketBase->half[0] = DMA_END;
        sweLocalPacketBase->half[1] = 0;
        sweLocalPacket++;
    }
    return TRUE;
}

/* Switch between direct and chained VIF data without losing a partial packet. */
RwBool sweFinaliseOpenLocalPkt(RwUInt32 channel, RwInt32 count)
{
    if (sweLocalPacketState && sweLocalPacketState >= 0 && (channel & SWE_OWNED)) {
        if (channel == SWE_DIRECT) {
            RwInt32 used = sweLocalPacket - (u_long128 *)sweLocalPacketBase;
            finishTag(used);
            if (count < 0) count = -count;
            if (!count) count = PACKET_MIN;
            sweLocalPacketState = channel;
            if (count && sweLocalPacket + count + 2 > sweLocalPacketHigh) {
                RwBool ok = sweOpenLocalPkt(channel, count);
                if (ok && sweLocalPacket != SCRATCH)
                    sweLocalPacketBase->half[0] = DMA_CNT | (used - 1);
                return ok;
            }
            sweLocalPacketBase->half[0] = DMA_CNT | (used - 1);
            return TRUE;
        }
    } else if (sweLocalPacketState && sweLocalPacketState < 0 && !(channel & SWE_OWNED)) {
        if (sweLocalPacketState == SWE_DIRECT) {
            if (count < 0) count = -count;
            if (!count) count = PACKET_MIN;
            if (count && sweLocalPacket + count + 2 > sweLocalPacketHigh) {
                RwBool ok = sweOpenLocalPkt(SWE_DIRECT, count);
                if (ok) {
                    if (sweLocalPacket != SCRATCH)
                        sweLocalPacketBase = (SweTag *)sweLocalPacket;
                    sweLocalPacket = (u_long128 *)(sweLocalPacketBase + 1);
                    sweLocalPacketState = channel;
                }
                return ok;
            }
            sweLocalPacketState = channel;
            sweLocalPacketBase = (SweTag *)(sweLocalPacket - 1);
            return TRUE;
        }
    } else if (!sweLocalPacketState || (sweLocalPacketState < 0 && (channel & SWE_OWNED)))
        return sweOpenLocalPkt(channel, count);
    sweCloseLocalPkt();
    return sweOpenLocalPkt(channel, count);
}

/* Free a packet using the allocator recorded in the chain entry. */
static inline void freePacket(SweEntry *entry, void *packet)
{
    if (entry->channel & SWE_CIRCULAR)
        circularFree(circAllocator, packet);
    else
        RwFree(packet);
}

/* Retire completed entries and their linked DMA allocations with interrupts masked. */
void _sweGarbageCollectChain(void)
{
    SweEntry *entry;
    SWE_DI();
    entry = sweChainBase;
    while (entry != sweChainEnd && (entry->channel & SWE_DONE)) {
        if ((entry->channel & 0xff) == SWE_LINK) {
            if (sweChainBase != sweCurrentBlockBase) {
                entry = entry->packet;
                CHAIN_FREE(sweChainBase);
                sweChainBase = entry;
            } else
                entry = entry->packet;
        } else {
            if ((entry->channel & SWE_OWNED) && entry->packet) {
                if (!(entry->channel & SWE_LIST)) {
                    freePacket(entry, entry->packet);
                    entry->packet = NULL;
                } else {
                    RwUInt64 *base = entry->packet, *tag = base;
                    entry->packet = NULL;
                    while (!DMA_STOP(*tag)) {
                        if ((DMA_ID(*tag) & 7) == 2) {
                            tag = DMA_TARGET(*tag);
                            freePacket(entry, base);
                            base = tag;
                        } else {
                            if (DMA_ID(*tag) == 1 || DMA_ID(*tag) == 5)
                                tag += (*tag & 0xffff) * 2;
                            tag += 2;
                        }
                    }
                    freePacket(entry, base);
                }
            }
            entry++;
        }
    }
    if (sweCurrentBase == sweChainEnd) {
        sweChainEnd = sweChainBase;
        sweCurrentBlockBase = sweChainBase;
        sweCurrentBase = sweChainBase;
    }
    SWE_EI();
}

/* Wait for an idle DMA channel before programming its chain address. */
static inline void sendChain(SweChannel *chan, void *packet, RwUInt32 mode)
{
    waitChannel(chan);
    chan->qwc = 0;
    chan->tadr = packet;
    chan->chcr = (chan->chcr | DMA_CHAIN | mode) & ~DMA_TIE;
}

/* Dispatch a chain entry or consume a software command. The foreground
 * caller masks interrupts while handing a flip to the VBlank handler. */
static inline void dispatchEntry(RwBool interrupt)
{
    SweEntry *entry = sweCurrentBase;
    RwUInt32 count;
    SweRef *ref;
    switch (entry->channel & 0xff) {
    case SWE_VIF0:
        if (!interrupt)
            waitChannel(dmaChanVIF0);
        sweDispatching = TRUE;
        sendChain(dmaChanVIF0, sweCurrentBase->packet,
                  (sweCurrentBase->channel & 0x700) == 0x500 ? DMA_TIE | DMA_TTE : DMA_TIE);
        sweNumDispatched++;
        break;
    case SWE_VIF1:
        if (!interrupt)
            waitChannel(dmaChanVIF1);
        sweDispatching = TRUE;
        sendChain(dmaChanVIF1, sweCurrentBase->packet,
                  (sweCurrentBase->channel & 0x700) == 0x500 ? DMA_TIE | DMA_TTE : DMA_TIE);
        sweNumDispatched++;
        break;
    case SWE_GIF:
        if (interrupt) sweDispatching = TRUE;
        while (sceGsSyncPath(1, 0))
            ;
        if (!interrupt) sweDispatching = TRUE;
        sendChain(dmaChanGIF, sweCurrentBase->packet, DMA_TIE);
        sweNumDispatched++;
        break;
    case SWE_FLIP0:
    case SWE_FLIP1:
        sweDispatching = FALSE;
        entry->channel |= SWE_DONE;
        sweFlipId = entry->channel & 1;
        sweFlipSt = (SkyDisplay *)((RwUInt32)entry->packet & ~1);
        if (!interrupt) SWE_DI();
        sweFlipPending = TRUE;
        sweNumFlipsInQueue--;
        if (!sweAutoFlip)
            sweAutoFlip = ((RwUInt32)sweCurrentBase->packet & 1) * AUTO_BOTH;
        sweCurrentBase++;
        if (!interrupt) SWE_EI();
        break;
    case SWE_UNREF:
        sweDispatching = FALSE;
        entry->channel |= SWE_DONE;
        count = entry->channel & 0xffff00;
        ref = entry->packet;
        if (count)
            ref->refs -= count >> 8;
        else
            ref->refs--;
        sweCurrentBase++;
        break;
    case SWE_RELEASE:
        sweDispatching = FALSE;
        entry->channel |= SWE_DONE;
        sweCurrentBase++;
        break;
    case SWE_LINK:
        entry->channel |= SWE_DONE;
        sweCurrentBase = entry->packet;
        break;
    }
}

/* Verify the transfer mode and end tag before acknowledging the DMA interrupt. */
static inline RwBool completed(RwUInt32 type, RwUInt32 control, RwUInt32 mask)
{
    if ((type & 0x300) == 0 && !(control & 0xc)) {
        *DMAC_STAT = mask;
        SYNC();
        return TRUE;
    }
    if ((type & 0x300) == 0x100 && (control & 0xc) == 4 &&
        ((control & DMA_END) == 0x80000000 || (control & DMA_END) == DMA_END)) {
        *DMAC_STAT = mask;
        SYNC();
        return TRUE;
    }
    return FALSE;
}

/* IRQ entry and exit use the saved driver GP, a synchronization barrier and EI. */
#define ENTER_IRQ(gp) asm("move %0,$gp\n\tla $1,_RwSavedGP\n\tlw $gp,0($1)" : "=r"(gp) : : "memory")
#define LEAVE_IRQ(gp) do { asm("move $gp,%0\n\tsync\n\tei" : : "r"(gp) : "memory"); return 0; } while (0)

/* DMA interrupt handler. Save GP in assembly, retire a transfer and run the next commands. */
static int sweHandler(int channel)
{
    RwUInt32 gp;
    ENTER_IRQ(gp);
    sweNumHandler++;
    if (sweCurrentBase == sweChainEnd)
        LEAVE_IRQ(gp);
    if (sweDispatching && (sweCurrentBase->channel & 15) == channel) {
        switch (channel) {
        case SWE_VIF1:
            if (!completed(sweCurrentBase->channel, *VIF1_CHCR, 1 << SWE_VIF1))
                LEAVE_IRQ(gp);
            break;
        case SWE_GIF:
            if (!completed(sweCurrentBase->channel, *GIF_CHCR, 1 << SWE_GIF))
                LEAVE_IRQ(gp);
            break;
        default:
            LEAVE_IRQ(gp);
        }
        sweCurrentBase->channel |= SWE_DONE;
        sweCurrentBase++;
        sweDispatching = FALSE;
    }
    while (!sweDispatching && sweCurrentBase != sweChainEnd && !sweFlipPending && !sweAutoFlip)
        dispatchEntry(TRUE);
    LEAVE_IRQ(gp);
}

/* Build four field/filter packets, then blit the appropriate field on subsequent calls. */
static void sweFSAA0DoBlit(void)
{
    static RwUInt32 fc;
    static u_long128 dmaData1[18] __attribute__((aligned(64)));
    static u_long128 dmaData2[18] __attribute__((aligned(64)));
    static u_long128 dmaData3[18] __attribute__((aligned(64)));
    static u_long128 dmaData4[18] __attribute__((aligned(64)));
    u_long128 *packet = NULL;
    RwUInt32 field, linear;
    if (fc < 4) {
        if (fc == 0) packet = dmaData1;
        else if (fc == 1) packet = dmaData2;
        else if (fc == 2) packet = dmaData3;
        else if (fc == 3) packet = dmaData4;
        field = fc & 1;
        linear = fc >= 2;
        packet[0] = SKY_QWORD(0x70000000 | 17, 0);
        packet[1] = SKY_QWORD(GIF_TAG(16), GIF_AD);
        packet[2] = SKY_QWORD(((RwUInt32)skyFSAA0VisibleWidth >> 6 << 16) |
                    ((RwUInt32)(db.buffer[1].draw.frame >> 24) & 63) << 24, GS_FRAME_1);
        packet[3] = SKY_QWORD(0, GS_XYOFFSET_1);
        packet[4] = SKY_QWORD(GS_FULL_SCISSOR, GS_SCISSOR_1);
        packet[5] = SKY_QWORD(0x20000, GS_TEST_1);
        packet[6] = SKY_QWORD((db.buffer[1].draw.zbuf & 0x0f0001ff) | GS_ZMASK, GS_ZBUF_1);
        packet[7] = SKY_QWORD(10 | (((RwUInt64)skyFSAA0RenderWidth - 1) << 14) |
                    (((RwUInt64)skyFSAA0RenderHeight - 1) << 34), GS_CLAMP_1);
        packet[8] = SKY_QWORD(0xaa8000000ULL | ((db.buffer[1].draw.frame & 0x1ff) << 5) |
                    (((db.buffer[1].draw.frame >> 24) & 63) << 20) |
                    ((RwUInt32)skyFSAA0RenderWidth >> 6 << 14), GS_TEX0_1);
        packet[9] = SKY_QWORD(1 | (linear << 5) | (linear << 6), GS_TEX1_1);
        packet[10] = SKY_QWORD(0x116, GS_PRIM);
        packet[11] = SKY_QWORD((RwUInt64)field << 20, GS_UV);
        packet[12] = SKY_QWORD(0, GS_XYZ2);
        packet[13] = SKY_QWORD(GS_XY(skyFSAA0RenderWidth, skyFSAA0RenderHeight + field), GS_UV);
        packet[14] = SKY_QWORD(GS_XY(skyFSAA0VisibleWidth, (RwUInt32)skyFSAA0RenderHeight >> 1), GS_XYZ2);
        packet[15] = SKY_QWORD(skyXyoffset_1, GS_XYOFFSET_1);
        packet[16] = SKY_QWORD(db.buffer[0].draw.frame, GS_FRAME_1);
        packet[17] = SKY_QWORD(db.buffer[0].draw.zbuf, GS_ZBUF_1);
        SYNC_RANGE(packet, sizeof(dmaData1));
        fc++;
    } else {
        SweChannel *gif = sceDmaGetChan(SWE_GIF);
        field = GS_FIELD();
        sceDmaSend(gif, field ? dmaData4 : dmaData3);
    }
}

/* Apply the selected half-line offset to both GS contexts. */
#define SET_FIELD(bufferIndex,field) do { \
    sceGsSetHalfOffset(&sweFlipSt->buffer[bufferIndex].draw, GS_CENTER, GS_CENTER, field); \
    sceGsSetHalfOffset2(&sweFlipSt->buffer[bufferIndex].draw2, GS_CENTER, GS_CENTER, field); \
} while (0)

/* VBlank interrupt handler. The GP switch and GS synchronization use EE assembly. */
static int sweVSYNCHandler(int cause)
{
    RwUInt32 gp;
    ENTER_IRQ(gp);
    if (cause == SWE_VBLANK && (sweFlipPending || sweAutoFlip)) {
        if (sweUseHalfOffset && !sweAutoFlip) {
            if (GS_FIELD()) {
                sweCurrentHalfOffset = 0;
                if (sweFlipId) SET_FIELD(1, 0);
                else SET_FIELD(0, 0);
            } else {
                sweCurrentHalfOffset = 1;
                if (sweFlipId) SET_FIELD(1, 1);
                else SET_FIELD(0, 1);
            }
            SYNC();
        }
        if (skyVideoMode->flags & rwVIDEOMODEFSAA0)
            sweFSAA0DoBlit();
        if (skyVideoMode->flags & rwVIDEOMODEFSAA1)
            sweFlipSt->disp[0].pmode |= 1;
        if (sweFlipId & 1) {
            *(tGS_DISPLAY1 *)GS_DISPLAY1 = tcaaDisp.display11;
            *(tGS_DISPFB1 *)GS_DISPFB1 = tcaaDisp.dispfb11;
        } else {
            *(tGS_DISPLAY1 *)GS_DISPLAY1 = tcaaDisp.display10;
            *(tGS_DISPFB1 *)GS_DISPFB1 = tcaaDisp.dispfb10;
        }
        sceGsSwapDBuffDc(sweFlipSt, sweFlipId);
        sweFlipPending = FALSE;
        sweFlipId ^= 1;
        if (sweAutoFlip) {
            sweAutoFlip ^= 1;
            if (sweAutoFlip == (AUTO_STOP | 2))
                sweAutoFlip = 0;
            else
                sweFlipPending = TRUE;
        }
        if (sweCurrentBase != sweChainEnd && !sweAutoFlip)
            sweHandler(0);
    }
    LEAVE_IRQ(gp);
}

#define DISABLE_DMA(channel,own) do { if (own) { own = FALSE; DisableDmac(channel); } } while (0)
#define REMOVE_DMA(channel,id) do { RemoveDmacHandler(channel, id); id = -1; } while (0)

/* Roll back the handlers and channels installed up to a failed open step. */
static inline RwBool failedOpen(int installed, int enabled, RwBool haveVBlank)
{
    if (haveVBlank) {
        if (sweOwnVBON) DisableIntc(SWE_VBLANK);
        sweOwnVBON = FALSE;
        RemoveIntcHandler(SWE_VBLANK, sweVSYNCHandlerHid);
        sweVSYNCHandlerHid = -1;
    }
    if (enabled >= 3) DISABLE_DMA(SWE_GIF, sweOwnGIF);
    if (enabled >= 2) DISABLE_DMA(SWE_VIF1, sweOwnVIF1);
    if (enabled >= 1) DISABLE_DMA(SWE_VIF0, sweOwnVIF0);
    if (installed >= 1) REMOVE_DMA(SWE_VIF0, sweHandlerVIF0Hid);
    if (installed >= 2) REMOVE_DMA(SWE_VIF1, sweHandlerVIF1Hid);
    if (installed >= 3) REMOVE_DMA(SWE_GIF, sweHandlerGIFHid);
    CHAIN_FREE(sweChainBase);
    RwFreeListDestroy(state_chainBlockFreeList);
    circularAllocClose(circAllocator);
    return FALSE;
}

/* Save the EE GP for interrupts, create DMA queues and enable VIF, GIF and VBlank. */
RwBool _sweOpen(void)
{
    SweDmaEnv env;
    asm("la $1,_RwSavedGP\n\tsw $gp,0($1)" : : : "memory");
    circAllocator = circularAllocOpen(sweCircAllocBlockSize);
    if (!circAllocator)
        return FALSE;
    state_chainBlockFreeList = RwFreeListCreate(CHAIN_ENTRIES * sizeof(SweEntry), 10, 0);
    if (!state_chainBlockFreeList) {
        circularAllocClose(circAllocator);
        return FALSE;
    }
    sweChainBase = CHAIN_ALLOC();
    if (!sweChainBase) {
        RwFreeListDestroy(state_chainBlockFreeList);
        circularAllocClose(circAllocator);
        return FALSE;
    }
    sweChainEnd = sweCurrentBlockBase = sweCurrentBase = sweChainBase;
    dmaChanFromSPR = sceDmaGetChan(SWE_SPR);
    dmaChanGIF = sceDmaGetChan(SWE_GIF);
    dmaChanVIF0 = sceDmaGetChan(SWE_VIF0);
    dmaChanVIF1 = sceDmaGetChan(SWE_VIF1);
    sweHandlerVIF0Hid = AddDmacHandler(SWE_VIF0, sweHandler, 0);
    if (sweHandlerVIF0Hid == -1) return failedOpen(0, 0, FALSE);
    sweHandlerVIF1Hid = AddDmacHandler(SWE_VIF1, sweHandler, 0);
    if (sweHandlerVIF1Hid == -1) return failedOpen(1, 0, FALSE);
    sweHandlerGIFHid = AddDmacHandler(SWE_GIF, sweHandler, 0);
    if (sweHandlerGIFHid == -1) return failedOpen(2, 0, FALSE);
    sweOwnVIF0 = EnableDmac(SWE_VIF0);
    if (sweOwnVIF0 == -1) return failedOpen(3, 0, FALSE);
    sweOwnVIF1 = EnableDmac(SWE_VIF1);
    if (sweOwnVIF1 == -1) return failedOpen(3, 1, FALSE);
    sweOwnGIF = EnableDmac(SWE_GIF);
    if (sweOwnGIF == -1) return failedOpen(3, 2, FALSE);
    sweVSYNCHandlerHid = AddIntcHandler(SWE_VBLANK, sweVSYNCHandler, 0);
    if (sweVSYNCHandlerHid == -1) return failedOpen(3, 3, FALSE);
    sweOwnVBON = EnableIntc(SWE_VBLANK);
    if (sweOwnVBON == -1) {
        sweOwnVBON = FALSE;
        return failedOpen(3, 3, TRUE);
    }
    sweVU0pkt = sweVU1pkt = sweGIFpkt = NULL;
    clearLocal();
    swePacketToAddFirst = NULL;
    swePacketToAddFirstChannel = 0;
    sweNumDispatched = sweNumHandler = 0;
    sceDmaGetEnv(&env);
    env.std = 2;
    sceDmaPutEnv(&env);
    swePURefList = RwMalloc(FIRST_REF_COUNT * sizeof(*swePURefList));
    if (!swePURefList)
        return failedOpen(3, 3, TRUE);
    swePURefSize = 0;
    swePURefMaxSize = FIRST_REF_COUNT;
    *VIF0_ERR |= 2;
    *VIF1_ERR |= 2;
    if (swePreAllocSize && !circularAllocPreAlloc(circAllocator, swePreAllocSize))
        scePrintf("circularAllocPreAlloc failed. Pressing on\n");
    if (swePreAllocCount) {
        RwFreeBlock *list = NULL;
        RwInt32 i;
        for (i = 0; i < swePreAllocCount; i++) {
            RwFreeBlock *block = CHAIN_ALLOC();
            if (!block) {
                printf("Dma chain pre alloc failed\n");
                break;
            }
            block->nextBlock = list;
            list = block;
        }
        while (list) {
            RwFreeBlock *next = list->nextBlock;
            CHAIN_FREE(list);
            list = next;
        }
    }
    if (swePreAllocLimit && !circularLimitAlloc(circAllocator, swePreAllocLimit))
        scePrintf("circularLimitAlloc failed. Pressing on\n");
    return TRUE;
}

/* Request the end of automatic flips under the EE interrupt mask. */
static inline void stopAutoFlip(void)
{
    SWE_DI();
    if (sweAutoFlip)
        sweAutoFlip |= AUTO_STOP;
    SWE_EI();
}

/* Flush an idle dispatcher or let the pending frame finish. */
static inline void drainQueue(void)
{
    if (!sweDispatching && !sweFlipPending && !sweAutoFlip)
        _sweFlush();
    else
        stopAutoFlip();
}

/* Drain DMA, remove interrupt handlers and release the packet allocators. */
void _sweClose(void)
{
    while (sweCurrentBase != sweChainEnd || sweFlipPending)
        drainQueue();
    _sweGarbageCollectChain();
    if (swePURefList)
        RwFree(swePURefList);
    swePURefList = NULL;
    swePURefMaxSize = swePURefSize = 0;
    if (sweOwnVBON)
        DisableIntc(SWE_VBLANK);
    RemoveIntcHandler(SWE_VBLANK, sweVSYNCHandlerHid);
    sweVSYNCHandlerHid = -1;
    DISABLE_DMA(SWE_GIF, sweOwnGIF);
    DISABLE_DMA(SWE_VIF1, sweOwnVIF1);
    DISABLE_DMA(SWE_VIF0, sweOwnVIF0);
    REMOVE_DMA(SWE_GIF, sweHandlerGIFHid);
    REMOVE_DMA(SWE_VIF1, sweHandlerVIF1Hid);
    REMOVE_DMA(SWE_VIF0, sweHandlerVIF0Hid);
    if (swePreAllocCount && ourGlobals.memoryAlloc == _rwFreeListAllocReal) {
        RwFreeBlock *block;
        RwInt32 blocks = 0;
        for (block = state_chainBlockFreeList->firstBlock; block; block = block->nextBlock)
            blocks++;
        scePrintf("state_chainBlockFreeList had %d elements\n",
                  blocks * state_chainBlockFreeList->entriesPerBlock);
    }
    CHAIN_FREE(sweChainBase);
    RwFreeListDestroy(state_chainBlockFreeList);
    circularAllocClose(circAllocator);
}

/* Start pending work when the display is available. */
void _sweFlush(void)
{
    if (sweFlipPending || sweAutoFlip)
        return;
    sweCloseLocalPkt();
    queueTransfer();
    sweFlushPURef();
    if (!(*DMAC_STAT & 0x10000)) EnableDmac(SWE_VIF0);
    if (!(*DMAC_STAT & 0x20000)) EnableDmac(SWE_VIF1);
    if (!(*DMAC_STAT & 0x40000)) EnableDmac(SWE_GIF);
    while (!sweDispatching && !sweFlipPending && sweCurrentBase != sweChainEnd)
        dispatchEntry(FALSE);
}

/* Replace a terminal END tag with a NEXT tag targeting the appended chain. */
RwBool _sweAppendToChain(RwUInt64 *tag, void *next)
{
    if (!tag || !next)
        return FALSE;
    while (!DMA_STOP(*tag)) {
        if ((DMA_ID(*tag) & 7) == 2)
            tag = DMA_TARGET(*tag);
        else {
            if (DMA_ID(*tag) == 1 || DMA_ID(*tag) == 5)
                tag += (*tag & 0xffff) * 2;
            tag += 2;
        }
    }
    if (DMA_ID(*tag) == 8)
        return FALSE;
    *tag = (*tag & ~0xf0000000ULL) | DMA_NEXT | ((RwUInt64)(RwUInt32)next << 32);
    SYNC_RANGE(tag, sizeof(*tag));
    return TRUE;
}

/* Continue emitting quadwords in a fresh scratchpad packet. */
static inline void restartPacket(RwInt32 state, RwInt32 count)
{
    sweCloseLocalPkt();
    if (!sweOpenLocalPkt(state, count))
        printf("_sweAddCont() opening a new packet failed\n");
}

/* Reserve space for one more quadword or continue in a new packet. */
static inline void addWord(u_long128 word, RwInt32 state)
{
    if (sweLocalPacketState != state)
        sweOpenLocalPkt(state, 0);
    if (sweLocalPacket < sweLocalPacketHigh)
        *sweLocalPacket++ = word;
    else {
        RwUInt32 used = sweLocalPacket - SCRATCH;
        RwUInt32 extra = GROW_LIMIT;
        if (used < GROW_LIMIT)
            extra = used;
        if (used + extra <= PACKET_MAX) {
            RwUInt32 size = (used + extra + 2) * sizeof(u_long128);
            u_long128 *packet = circularRealloc(circAllocator, sweRealLocalPacketBase, size);
            if (packet) {
                sweRealLocalPacketBase = packet;
                sweLocalPacketSize = size;
                sweLocalPacketHigh = (u_long128 *)((RwUInt8 *)SCRATCH + size) - 2;
            } else
                restartPacket(state, extra);
        } else
            restartPacket(state, extra);
        *sweLocalPacket++ = word;
    }
}

/* Append one control quadword. */
void _sweAddCont(u_long128 word)
{
    addWord(word, SWE_VIF1);
}

/* Append one primitive quadword. */
void _sweAddPrim(u_long128 word)
{
    addWord(word, SWE_GIF);
}

/* Throttle queued frames, then submit the requested buffer and sync bit. */
void _sweReqFlip(SkyDisplay *display, RwInt32 frame, RwInt32 flags)
{
    while (sweNumFlipsInQueue > sweMaxFlips)
        drainQueue();
    frame &= 1;
    flags &= 1;
    stopAutoFlip();
    if (frame)
        _sweAddPkt((void *)((RwUInt32)display | flags), SWE_FLIP1);
    else
        _sweAddPkt((void *)((RwUInt32)display | flags), SWE_FLIP0);
    SWE_DI();
    sweNumFlipsInQueue++;
    SWE_EI();
    _sweFlush();
}

/* Wait until the VBlank handler has swapped the buffers. */
void _sweWaitFlip(void)
{
    while (sweFlipPending)
        ;
}

/* Queue an external packet after any local work and reference operations. */
RwBool _sweAddPkt(void *packet, RwUInt32 channel)
{
    sweCloseLocalPkt();
    queueTransfer();
    sweFlushPURef();
    return queuePacket(packet, channel);
}

/* Save a reference for a later batched decrement. */
void _sweProcrastinatedAddURef(SweRef *ref)
{
    if (swePURefSize == swePURefMaxSize) {
        SweRef **list = ourGlobals.memoryFuncs.rwrealloc(swePURefList,
                              2 * swePURefSize * sizeof(*list));
        if (!list)
            return;
        swePURefList = list;
        swePURefMaxSize *= 2;
    }
    swePURefList[swePURefSize++] = ref;
}

/* Configure packet and chain reservations before DMA startup. */
RwBool _swePreAlloc(RwInt32 size, RwInt32 count, RwBool limit)
{
    if (state_chainBlockFreeList) {
        scePrintf("Too Late. Dma system started\n");
        return FALSE;
    }
    swePreAllocCount = count;
    swePreAllocSize = size;
    swePreAllocLimit = limit;
    if (limit && size == 1) {
        scePrintf("Warning: nonsensical limited memory value chosen. Limit removed\n");
        swePreAllocLimit = FALSE;
    }
    return TRUE;
}

/* Submit a DMA chain to the selected channel. */
void sweDmaSend(SweChannel *channel, void *packet, RwUInt32 mode)
{
    RwUInt32 control;
    waitChannel(channel);
    control = channel->chcr;
    channel->tadr = packet;
    control |= DMA_CHAIN;
    channel->qwc = 0;
    control |= mode;
    channel->chcr = control & ~DMA_TIE;
}

/* Timer collection is disabled in this build. */
RwUInt64 _sweReadTimer(void)
{
    return 0;
}
