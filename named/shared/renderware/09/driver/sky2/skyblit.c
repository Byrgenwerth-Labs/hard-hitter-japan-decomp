#include "rwprivate.h"

static RwRaster *skyCurRas, *blitRaster[2];
static RwInt32 rasterNum;
static RwInt64 oldSkyTex1_1;
static RwRect destClipRect;

#define SPRITE_HEIGHT 64
#define SPRITE 6
#define TEXTURED_SPRITE 0x116
#define BLENDED_SPRITE 0x156
#define OPAQUE_WHITE 0x80ffffffULL
#define GS_ALWAYS_PASS 0x30000
#define GS_SPRITE_ALPHA 0x44
#define GS_LINEAR 0x60
#define RGBA(r,g,b,a) ((RwUInt32)(((a) << 24) | ((b) << 16) | ((g) << 8) | (r)))

/* Set write masks and the origin for a sprite targeting the frame or Z buffer. */
static void spriteSetup(RwInt32 type)
{
    RwUInt64 xy;
    if (skyFrameBit & 1)
        skyFrame_1 = db.buffer[0].draw.frame;
    else
        skyFrame_1 = db.buffer[1].draw.frame;
    sweOpenLocalPkt(SWE_VIF1, 0);
    SKY_START_GIF(5);
    if (type == rwRASTERTYPECAMERA) {
        SKY_WRITE(skyFrame_1 & ~GS_FBMASK, GS_FRAME_1);
        SKY_WRITE(skyZbuf_1 | GS_ZMASK, GS_ZBUF_1);
        SKY_WRITE((skyTest_1 & ~0x54001) | GS_ALWAYS_PASS, GS_TEST_1);
    } else {
        SKY_WRITE(skyZbuf_1 & ~GS_ZMASK, GS_ZBUF_1);
        SKY_WRITE(skyFrame_1 | GS_FBMASK, GS_FRAME_1);
        SKY_WRITE((skyTest_1 & ~0x44001) | GS_ALWAYS_PASS, GS_TEST_1);
    }
    SKY_WRITE(GS_SPRITE_ALPHA, GS_ALPHA_1);
    oldSkyTex1_1 = skyTex1_1;
    skyTex1_1 = (skyTex1_1 & ~GS_FILTER_MASK) | GS_LINEAR;
    xy = GS_OFFSET(skyCurRas->nOffsetX, skyCurRas->nOffsetY);
    xy = skyFieldOffset(xy);
    SKY_WRITE(xy, GS_XYOFFSET_1);
}

/* Restore the write masks, blend mode, filtering and both context origins. */
static void spriteUnsetup(void)
{
    RwUInt64 xy;
    sweOpenLocalPkt(SWE_VIF1, 0);
    SKY_GIF(5);
    SKY_WRITE(skyFrame_1, GS_FRAME_1);
    SKY_WRITE(skyZbuf_1, GS_ZBUF_1);
    SKY_WRITE(skyAlpha_1, GS_ALPHA_1);
    skyTex1_1 = (skyTex1_1 & ~GS_FILTER_MASK) | (oldSkyTex1_1 & GS_FILTER_MASK);
    xy = skyFieldOffset(skyXyoffset_1 & ~GS_HALF_Y);
    SKY_WRITE(xy, GS_XYOFFSET_1);
    SKY_WRITE(xy, GS_XYOFFSET_2);
    skyTextureRaster = NULL;
}

/* Emit the two corners of a solid sprite with a constant Z. */
static inline void solidSprite(RwRect *rect, RwUInt32 z, RwUInt32 red,
                               RwUInt32 green, RwUInt32 blue, RwUInt32 alpha)
{
    RwInt32 x = rect->x, y = rect->y;
    RwInt32 right = x + rect->w, bottom = y + rect->h;
    sweOpenLocalPkt(SWE_VIF1, 0);
    SKY_START_GIF(4);
    SKY_WRITE(SPRITE, GS_PRIM);
    SKY_WRITE(GS_XY(x, y) | ((RwUInt64)z << 32), GS_XYZ2);
    SKY_WRITE(RGBA(red, green, blue, alpha), GS_RGBAQ);
    SKY_WRITE(GS_XY(right, bottom) | ((RwUInt64)z << 32), GS_XYZ2);
}

/* Fill memory rows. Both cases in the executable use a two-byte X offset. */
#define CLEAR_ROWS(type) do { \
    type *p = (type *)(skyCurRas->cpPixels + skyCurRas->stride * rect->y + rect->x * 2); \
    RwInt32 skip = skyCurRas->stride / sizeof(type) - rect->w; \
    RwInt32 rows = rect->h; \
    while (rows--) { \
        RwInt32 cols = rect->w; \
        while (cols--) *p++ = pixel; \
        p += skip; \
    } \
} while (0)

/* Clear a rectangle with a GS sprite or by writing the raster in memory. */
RwBool _rwSkyRasterClearRect(void *out, RwRect *rect, RwInt32 pixel)
{
    switch (skyCurRas->cType) {
    case rwRASTERTYPECAMERA:
    case rwRASTERTYPEZBUFFER:
        spriteSetup(skyCurRas->cType);
        if ((RASTER_FORMAT(skyCurRas) & rwRASTERFORMATPIXELFORMATMASK) == rwRASTERFORMAT1555)
            solidSprite(rect, pixel, (pixel & 0x1f) << 3, (pixel & 0x3e0) >> 2,
                        (pixel & 0x7c00) >> 7, (pixel & 0x8000) >> 8);
        else
            solidSprite(rect, pixel, pixel & 0xff, (pixel & 0xff00) >> 8,
                        (pixel >> 16) & 0xff, (RwUInt32)pixel >> 24);
        spriteUnsetup();
        return TRUE;
    case rwRASTERTYPENORMAL:
    case rwRASTERTYPETEXTURE:
        if (skyCurRas->cpPixels) {
            switch (SKY_BPP(skyCurRas)) {
            case 4: CLEAR_ROWS(RwUInt32); break;
            case 2: CLEAR_ROWS(RwUInt16); break;
            }
        }
        break;
    }
    return FALSE;
}

#define RIGHT(r) ((r)->x + (r)->w)
#define BOTTOM(r) ((r)->y + (r)->h)
/* Clip a one-to-one blit and move the source origin by the clipped amount. */
static RwBool unScaledSpriteClip(RwRect *src, RwRect *dst)
{
    if (RIGHT(dst) > destClipRect.x && BOTTOM(dst) > destClipRect.y &&
        dst->x < RIGHT(&destClipRect) && dst->y < BOTTOM(&destClipRect)) {
        if (dst->x < destClipRect.x) {
            RwInt32 dx = destClipRect.x - dst->x;
            dst->w -= dx;
            src->x += dx;
            dst->x = destClipRect.x;
        }
        if (RIGHT(dst) > RIGHT(&destClipRect))
            dst->w = RIGHT(&destClipRect) - dst->x;
        if (dst->y < destClipRect.y) {
            RwInt32 dy = destClipRect.y - dst->y;
            dst->h -= dy;
            src->y += dy;
            dst->y = destClipRect.y;
        }
        if (BOTTOM(dst) > BOTTOM(&destClipRect))
            dst->h = BOTTOM(&destClipRect) - dst->y;
        if (dst->w > 0 && dst->h > 0) {
            src->w = dst->w;
            src->h = dst->h;
            return TRUE;
        }
    }
    return FALSE;
}

/* Scale each clipped margin back into source pixels. */
static RwBool scaledSpriteClip(RwRect *src, RwRect *dst)
{
    if (RIGHT(dst) > destClipRect.x && BOTTOM(dst) > destClipRect.y &&
        dst->x < RIGHT(&destClipRect) && dst->y < BOTTOM(&destClipRect)) {
        if (dst->x < destClipRect.x) {
            RwInt32 dx = destClipRect.x - dst->x;
            RwInt32 sx = dx * src->w / dst->w;
            dst->w -= dx;
            src->w -= sx;
            dst->x = destClipRect.x;
            src->x += sx;
        }
        if (RIGHT(dst) > RIGHT(&destClipRect)) {
            RwInt32 dx = RIGHT(dst) - RIGHT(&destClipRect);
            RwInt32 sx = dx * src->w / dst->w;
            dst->w -= dx;
            src->w -= sx;
        }
        if (dst->y < destClipRect.y) {
            RwInt32 dy = destClipRect.y - dst->y;
            RwInt32 sy = dy * src->h / dst->h;
            dst->h -= dy;
            src->h -= sy;
            dst->y = destClipRect.y;
            src->y += sy;
        }
        if (BOTTOM(dst) > BOTTOM(&destClipRect)) {
            RwInt32 dy = BOTTOM(dst) - BOTTOM(&destClipRect);
            RwInt32 sy = dy * src->h / dst->h;
            dst->h -= dy;
            src->h -= sy;
        }
        if (dst->w > 0 && dst->h > 0 && src->w > 0 && src->h > 0)
            return TRUE;
    }
    return FALSE;
}

/* Rebuild the texture registers and memory sizes for a strip being uploaded. */
static void skyRasterSetupForUpload(RwRaster *raster)
{
    SkyRasterData *ext = SKYRASTER(raster);
    RwUInt32 width = 1 << (_rwSkyFindMSB(raster->width - 1) + 1);
    RwUInt32 height = 1 << (_rwSkyFindMSB(raster->height - 1) + 1);
    RwInt32 bytes = SKY_BPP(raster);
    RwUInt32 i, tbw = width >> 6;
    if (ext->palettePacket) {
        RwFree(ext->palettePacket);
        ext->palettePacket = NULL;
    }
    for (i = 0; i < SKY_MIP_COUNT; i++) {
        if (ext->mipPacket[i]) {
            RwFree(ext->mipPacket[i]);
            ext->mipPacket[i] = NULL;
        }
    }
    ext->tex0Lo = ((tbw ? tbw : 1) << 14) | ((_rwSkyFindMSB(width) & 15) << 26)
                | (_rwSkyFindMSB(height) << 30);
    ext->tex0Hi = (_rwSkyFindMSB(height) & 15) >> 2;
    ext->mipmapKL = 0;
    switch (raster->cFormat & (rwRASTERFORMATPIXELFORMATMASK >> 8)) {
    case rwRASTERFORMAT1555 >> 8:
        ext->tex0Lo |= 0xa << 20;
        ext->tex0Hi |= 0x2c;
        break;
    case rwRASTERFORMAT888 >> 8:
        ext->tex0Lo |= 1 << 20;
        break;
    case rwRASTERFORMAT8888 >> 8:
        ext->tex0Hi |= 0x2c;
        break;
    }
    ext->pixelSize = height * width * bytes;
    if (raster->depth > 16)
        ext->totalSize = ((raster->width + 63) / 64) * ((raster->height + 31) / 32) * SKY_PAGE_WORDS;
    else
        ext->totalSize = ((raster->width + 63) / 64) * (RwUInt64)(RwUInt32)((raster->height + 63) / 64) * SKY_PAGE_WORDS;
    ext->tex1 = 0;
    ext->miptbp1Lo = ext->miptbp2Lo = SKY_MIP_BASE_LO;
    ext->miptbp1Hi = ext->miptbp2Hi = SKY_MIP_BASE_HI;
}

/* Upload overlapping strips and draw each one as a textured sprite. */
static inline void drawStrips(RwRaster *raster, RwRect *src, RwRect *dst,
                              RwBool scaled, RwUInt32 primitive)
{
    RwUInt32 sy = src->y, end = BOTTOM(src);
    RwUInt32 dy = scaled ? dst->y << 16 : dst->y;
    RwUInt32 height = src->h, destHeight = dst->h;
    spriteSetup(rwRASTERTYPECAMERA);
    while (end - sy) {
        RwUInt32 step = end - sy, next, y, bottom;
        RwInt32 u, v, x, right;
        src->y = sy;
        src->h = step > SPRITE_HEIGHT ? SPRITE_HEIGHT : step;
        step = src->h - (step > SPRITE_HEIGHT);
        if (scaled) {
            next = dy + (step << 16) * destHeight / height;
            y = dy >> 16;
            bottom = next >> 16;
        } else {
            next = dy + step;
            y = dy;
            bottom = next;
        }
        skyTexCacheReleaseRaster(blitRaster[rasterNum]);
        RwRasterSubRaster(blitRaster[rasterNum], raster, src);
        skyRasterSetupForUpload(blitRaster[rasterNum]);
        skyTexCacheAccessRaster(blitRaster[rasterNum], FALSE);
        u = (src->w << 4) - 8;
        v = (src->h << 4) - 8;
        x = dst->x;
        right = RIGHT(dst);
        sweOpenLocalPkt(SWE_VIF1, 0);
        SKY_START_GIF(6);
        SKY_WRITE(primitive, GS_PRIM);
        SKY_WRITE(8 | (8 << 16), GS_UV);
        SKY_WRITE(GS_XY(x, y), GS_XYZ2);
        SKY_WRITE(OPAQUE_WHITE, GS_RGBAQ);
        SKY_WRITE(u | (v << 16), GS_UV);
        SKY_WRITE(GS_XY(right, bottom), GS_XYZ2);
        rasterNum ^= 1;
        sy += step;
        dy = next;
    }
    spriteUnsetup();
}

#define BLEND_CHANNEL(shift) (((((pixel >> (shift)) & 255) * alpha + \
    ((background >> (shift)) & 255) * inverse) & 0x7f80) >> 7)

/* Blend all four channels using GS alpha, for which 128 is opaque. */
static inline void blend32(RwUInt32 *out, RwUInt32 pixel)
{
    if ((pixel & 0xff000000) > 0x7f000000)
        *out = pixel;
    else {
        RwUInt32 background = *out, alpha = pixel >> 24, inverse = 128 - alpha;
        *out = (BLEND_CHANNEL(24) << 24) + (BLEND_CHANNEL(16) << 16)
             + (BLEND_CHANNEL(8) << 8) + BLEND_CHANNEL(0);
    }
}

#define BLEND16(out,pixel) do { if ((pixel) & 0x8000) *(out) = (pixel); } while (0)
#define ADDRESS(r,rect,bpp) ((r)->cpPixels + (r)->stride * (rect).y + (bpp) * (rect).x)
#define FORMAT_PAIR(d,s) ((d) * 10 + (s))
#define INIT_BLIT(clip,scaled) do { \
    src.x = src.y = 0; src.w = raster->width; src.h = raster->height; \
    dst.x = rect->x + skyCurRas->nOffsetX; dst.y = rect->y + skyCurRas->nOffsetY; \
    dst.w = (scaled) ? rect->w : src.w; dst.h = (scaled) ? rect->h : src.h; \
    if (!clip(&src, &dst)) return TRUE; \
    if (raster->cType == rwRASTERTYPEZBUFFER || raster->cType == rwRASTERTYPECAMERA) return FALSE; \
} while (0)

/* Blit with alpha using the GS or a matching in-memory pixel format. */
RwBool _rwSkyRasterRender(RwRaster *raster, RwRect *rect, RwInt32 flags)
{
    RwRect dst, src;
    RwUInt32 dbpp, sbpp, dskip, sskip;
    INIT_BLIT(unScaledSpriteClip, FALSE);
    switch (skyCurRas->cType) {
    case rwRASTERTYPECAMERA:
        drawStrips(raster, &src, &dst, FALSE, BLENDED_SPRITE);
        return TRUE;
    case rwRASTERTYPENORMAL:
    case rwRASTERTYPETEXTURE:
        if (!skyCurRas->cpPixels || !raster->cpPixels)
            return FALSE;
        dst.x -= skyCurRas->nOffsetX;
        dst.y -= skyCurRas->nOffsetY;
        dbpp = SKY_BPP(skyCurRas);
        sbpp = SKY_BPP(raster);
        sskip = raster->stride / sbpp - dst.w;
        dskip = skyCurRas->stride / dbpp - dst.w;
        switch (FORMAT_PAIR(dbpp, sbpp)) {
        case FORMAT_PAIR(4, 4): {
            RwUInt32 *d = (RwUInt32 *)ADDRESS(skyCurRas, dst, dbpp);
            RwUInt32 *s = (RwUInt32 *)ADDRESS(raster, src, sbpp);
            while (dst.h--) {
                RwInt32 count = dst.w;
                while (count--) {
                    blend32(d, *s);
                    d++;
                    s++;
                }
                s += sskip;
                d += dskip;
            }
            return TRUE;
        }
        case FORMAT_PAIR(2, 2): {
            RwUInt16 *d = (RwUInt16 *)ADDRESS(skyCurRas, dst, dbpp);
            RwUInt16 *s = (RwUInt16 *)ADDRESS(raster, src, sbpp);
            /* This path uses x and y as the loop counts in the executable. */
            while (dst.y--) {
                RwInt32 count = dst.x;
                while (count--) {
                    BLEND16(d, *s);
                    d++;
                    s++;
                }
                s += sskip;
                d += dskip;
            }
            return TRUE;
        }
        }
    }
    return FALSE;
}

#define SCALE_ROWS(type,blend) do { \
    RwInt32 ey = -height; \
    while (dst.h--) { \
        type *s = (type *)srow, *d = (type *)drow; \
        RwInt32 count = dst.w, ex = -width; \
        while (count--) { \
            blend(d, *s); \
            d++; \
            ex += src.w; \
            while (ex > 0) { ex -= width; s++; } \
        } \
        drow += skyCurRas->stride; \
        ey += src.h; \
        while (ey > 0) { ey -= height; srow += raster->stride; } \
    } \
} while (0)

/* Scale into the target, stepping the memory source by accumulated integer error. */
RwBool _rwSkyRasterRenderScaled(RwRaster *raster, RwRect *rect, RwInt32 flags)
{
    RwRect dst, src;
    RwUInt8 *drow, *srow;
    RwInt32 dbpp, sbpp, width, height;
    INIT_BLIT(scaledSpriteClip, TRUE);
    switch (skyCurRas->cType) {
    case rwRASTERTYPECAMERA:
        drawStrips(raster, &src, &dst, TRUE, BLENDED_SPRITE);
        return TRUE;
    case rwRASTERTYPENORMAL:
    case rwRASTERTYPETEXTURE:
        if (!skyCurRas->cpPixels || !raster->cpPixels)
            return FALSE;
        dst.x -= skyCurRas->nOffsetX;
        dst.y -= skyCurRas->nOffsetY;
        dbpp = SKY_BPP(skyCurRas);
        sbpp = SKY_BPP(raster);
        drow = ADDRESS(skyCurRas, dst, dbpp);
        srow = ADDRESS(raster, src, sbpp);
        width = dst.w;
        height = dst.h;
        switch (FORMAT_PAIR(dbpp, sbpp)) {
        case FORMAT_PAIR(4, 4): SCALE_ROWS(RwUInt32, blend32); return TRUE;
        case FORMAT_PAIR(2, 2): SCALE_ROWS(RwUInt16, BLEND16); return TRUE;
        }
    }
    return FALSE;
}

/* Copy clipped rows or submit unblended GS sprites. */
RwBool _rwSkyRasterRenderFast(RwRaster *raster, RwRect *rect, RwInt32 flags)
{
    RwRect dst, src;
    RwUInt8 *drow, *srow;
    RwInt32 dbpp, sbpp, bytes;
    INIT_BLIT(unScaledSpriteClip, FALSE);
    switch (skyCurRas->cType) {
    case rwRASTERTYPECAMERA:
        drawStrips(raster, &src, &dst, FALSE, TEXTURED_SPRITE);
        return TRUE;
    case rwRASTERTYPENORMAL:
    case rwRASTERTYPETEXTURE:
        if (!skyCurRas->cpPixels || !raster->cpPixels)
            return FALSE;
        dbpp = SKY_BPP(skyCurRas);
        sbpp = SKY_BPP(raster);
        dst.x -= skyCurRas->nOffsetX;
        dst.y -= skyCurRas->nOffsetY;
        switch (FORMAT_PAIR(dbpp, sbpp)) {
        case FORMAT_PAIR(2, 2):
        case FORMAT_PAIR(4, 4):
            drow = ADDRESS(skyCurRas, dst, dbpp);
            srow = ADDRESS(raster, src, sbpp);
            bytes = SKY_BPP(skyCurRas);
            while (dst.h--) {
                memcpy(drow, srow, dst.w * bytes);
                srow += raster->stride;
                drow += skyCurRas->stride;
            }
            return TRUE;
        }
    }
    return FALSE;
}

/* Create the pair of temporary subrasters used for strip uploads. */
RwBool _rwSkyRasterFinaliseStart(void)
{
    skyCurRas = NULL;
    blitRaster[0] = RwRasterCreate(0, 0, 0, rwRASTERDONTALLOCATE);
    if (blitRaster[0]) {
        blitRaster[1] = RwRasterCreate(0, 0, 0, rwRASTERDONTALLOCATE);
        if (blitRaster[1]) {
            rasterNum = 0;
            return TRUE;
        }
        RwRasterDestroy(blitRaster[0]);
        blitRaster[0] = NULL;
    }
    return FALSE;
}

/* Destroy both upload rasters. */
void _rwSkyRasterInitiateStop(void)
{
    if (blitRaster[0]) {
        RwRasterDestroy(blitRaster[0]);
        blitRaster[0] = NULL;
    }
    if (blitRaster[1]) {
        RwRasterDestroy(blitRaster[1]);
        blitRaster[1] = NULL;
    }
}

/* Clear the complete current raster. */
RwBool _rwSkyRasterClear(void *out, void *in, RwInt32 pixel)
{
    RwRect rect;
    RwBool result = FALSE;
    if (skyCurRas) {
        rect.x = rect.y = 0;
        rect.w = skyCurRas->width;
        rect.h = skyCurRas->height;
        result = _rwSkyRasterClearRect(NULL, &rect, pixel);
    }
    return result;
}

/* Track the selected raster and its clipping bounds. */
RwBool _rwSkyRasterSetContext(void *out, RwRaster *raster, RwInt32 flags)
{
    skyCurRas = raster;
    destClipRect.x = raster->nOffsetX;
    destClipRect.y = raster->nOffsetY;
    destClipRect.w = raster->width;
    destClipRect.h = raster->height;
    return TRUE;
}
