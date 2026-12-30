#include "rwprivate.h"

static RwUInt64 splice[QUANT_SIDE];
static RwInt32 CountLeafs(const QuantNode *node, RwInt32 level);
static RwInt32 GetIndex(const QuantNode *node, RwUInt64 key, RwInt32 level);
static void DeleteOctTree(PalQuant *quant, QuantNode *node, RwInt32 level);

#define COLOR_KEY(c) ((splice[(c)->red >> 3] << 3) | (splice[(c)->green >> 3] << 2) | \
                      (splice[(c)->blue >> 3] << 1) | splice[(c)->alpha >> 3])
#define SQUARE(x) ((x) * (x))
#define LENGTH2(c) (SQUARE((c).red) + SQUARE((c).green) + SQUARE((c).blue) + SQUARE((c).alpha))

/* Clear the child pointers of an internal node. */
static __inline__ void clearChildren(QuantNode *node)
{
    RwInt32 i;
    for (i = QUANT_CHILDREN - 1; i >= 0; i--)
        node->child[i] = NULL;
}

/* Start a new volume without an assigned palette entry. */
static __inline__ void clearVolume(QuantVolume *vol)
{
    vol->index = 255;
    vol->weight = 0.0f;
    vol->sum.red = 0.0f;
    vol->sum.green = 0.0f;
    vol->sum.blue = 0.0f;
    vol->sum.alpha = 0.0f;
    vol->squares = 0.0f;
}

#define ADD_RGBA(dst, src) do {                                          \
    (dst).red += (src).red;                                              \
    (dst).green += (src).green;                                          \
    (dst).blue += (src).blue;                                            \
    (dst).alpha += (src).alpha;                                          \
} while (0)
#define SCALE_RGBA(dst, weight) do {                                     \
    (dst).red *= (weight);                                               \
    (dst).green *= (weight);                                             \
    (dst).blue *= (weight);                                              \
    (dst).alpha *= (weight);                                             \
} while (0)

/* Descend the histogram, allocating missing nodes on the path. */
static __inline__ QuantNode *findLeaf(PalQuant *quant, RwUInt64 key, RwInt32 level)
{
    QuantNode *node = quant->root;
    for (;;) {
        RwInt32 child;
        if (level == 0)
            return node;
        child = key & 15;
        key >>= 4;
        if (!node->child[child]) {
            QuantNode *next = ourGlobals.memoryAlloc(quant->nodes);
            node->child[child] = next;
            if (level == 1)
                clearVolume(&next->leaf);
            else
                clearChildren(next);
        }
        level--;
        node = node->child[child];
    }
}

/* Accumulate one weighted sample in the leaf selected by its five high bits per channel. */
static __inline__ void addColor(PalQuant *quant, const RwRGBA *color, RwReal weight)
{
    QuantNode *node = findLeaf(quant, COLOR_KEY(color), QUANT_BITS);
    RwRGBAReal c;
    c.red = color->red / 255.0f;
    c.green = color->green / 255.0f;
    c.blue = color->blue / 255.0f;
    c.alpha = color->alpha / 255.0f;
    node->leaf.weight += weight;
    SCALE_RGBA(c, weight);
    ADD_RGBA(node->leaf.sum, c);
    node->leaf.squares += weight * LENGTH2(c);
}

/* Insert all the colors in an indexed or RGBA image into the quantizer. */
void rwPalQuantAddImage(PalQuant *quant, const RwImage *image, RwReal weight)
{
    RwInt32 stride = image->stride;
    const RwUInt8 *row = RwImageGetPixels(image);
    const RwRGBA *palette = RwImageGetPalette(image);
    RwUInt32 height = RwImageGetHeight(image);
    switch (RwImageGetDepth(image)) {
    case 4:
    case 8:
        while (height--) {
            const RwUInt8 *pixels = row;
            RwUInt32 width = RwImageGetWidth(image);
            while (width--)
                addColor(quant, &palette[*pixels++], weight);
            row += stride;
        }
        break;
    case 32:
        while (height--) {
            const RwRGBA *pixels = (const RwRGBA *)row;
            RwUInt32 width = RwImageGetWidth(image);
            while (width--)
                addColor(quant, pixels++, weight);
            row += stride;
        }
        break;
    }
}

#define VISIT_BOX(visit, arg, action) {                                  \
    RwInt32 i, size;                                        \
    RwInt32 dr, dg, db, da, lr, lg, lb, la;                              \
    if (!node)                                                           \
        return;                                                          \
    size = 1 << level; \
    dr = origin->red - box->high.red;                                    \
    dg = origin->green - box->high.green;                                \
    db = origin->blue - box->high.blue;                                  \
    da = origin->alpha - box->high.alpha;                                \
    if (dr >= 0 || dg >= 0 || db >= 0 || da >= 0)                        \
        return;                                                          \
    lr = box->low.red - origin->red;                                     \
    lg = box->low.green - origin->green;                                 \
    lb = box->low.blue - origin->blue;                                   \
    la = box->low.alpha - origin->alpha;                                 \
    if (lr >= size || lg >= size || lb >= size || la >= size)            \
        return;                                                          \
    if (dr <= -size && dg <= -size && db <= -size && da <= -size &&      \
        lr <= 0 && lg <= 0 && lb <= 0 && la <= 0 && level == 0) {        \
        action;                                                          \
        return;                                                          \
    }                                                                    \
    level--;                                                             \
    for (i = 0; i < QUANT_CHILDREN; i++) {                               \
        RwRGBA child;                                                    \
        child.red = origin->red + (((i >> 3) & 1) << level);             \
        child.green = origin->green + (((i >> 2) & 1) << level);         \
        child.blue = origin->blue + (((i >> 1) & 1) << level);           \
        child.alpha = origin->alpha + ((i & 1) << level);                \
        visit(node->child[i], &child, level, box, arg);                  \
    }                                                                    \
}

/* Label every occupied leaf in a half-open color box. */
static void assignindex(QuantNode *node, const RwRGBA *origin, RwInt32 level,
                        const QuantBox *box, RwInt32 index)
{
    VISIT_BOX(assignindex, index, node->leaf.index = index);
}

#define SUB_RGBA(dst, a, b) do {                                         \
    (dst).red = (a).red - (b).red;                                       \
    (dst).green = (a).green - (b).green;                                 \
    (dst).blue = (a).blue - (b).blue;                                    \
    (dst).alpha = (a).alpha - (b).alpha;                                 \
} while (0)

/* Sum the weights and moments of leaves inside a color box. */
static void addvolume(const QuantNode *node, const RwRGBA *origin, RwInt32 level,
                      const QuantBox *box, QuantVolume *total)
{
    VISIT_BOX(addvolume, total,
        total->weight += node->leaf.weight;
        ADD_RGBA(total->sum, node->leaf.sum);
        total->squares += node->leaf.squares);
}

/* Measure a box starting at the root of the tree. */
static __inline__ void measure(const QuantNode *root, const QuantBox *box, QuantVolume *out)
{
    RwRGBA origin;
    origin.alpha = origin.blue = origin.green = origin.red = 0;
    clearVolume(out);
    addvolume(root, &origin, QUANT_BITS, box, out);
}

enum { CUT_RED = 1, CUT_GREEN, CUT_BLUE, CUT_ALPHA };
#define SEARCH_AXIS(channel) {                                           \
    for (i = box->low.channel; i < box->high.channel; i++) {             \
        half.high.channel = i;                                           \
        measure(root, &half, &left);                                     \
        SUB_RGBA(right.sum, total->sum, left.sum); \
        right.weight = total->weight - left.weight;                      \
        if (left.weight > 0.0f && right.weight > 0.0f) {                 \
            RwReal score = LENGTH2(left.sum) / left.weight;             \
            score += LENGTH2(right.sum) / right.weight;            \
            if (score > best) {                                          \
                best = score;                                            \
                *cut = i;                                                \
            } else if (score < previous) {                               \
                break;                                                   \
            }                                                            \
            previous = score;                                            \
        }                                                                \
    }                                                                    \
}

/* Find the best split along a channel, stopping when the score falls. */
static RwReal nMaximize(const QuantNode *root, const QuantBox *box, RwInt32 axis,
                        RwInt32 *cut, const QuantVolume *total)
{
    QuantBox half;
    QuantVolume left, right;
    RwInt32 i;
    RwReal best = 0.0f, previous = 0.0f;
    *cut = -1;
    half = *box;
    switch (axis) {
    case CUT_RED:   SEARCH_AXIS(red);   break;
    case CUT_GREEN: SEARCH_AXIS(green); break;
    case CUT_BLUE:  SEARCH_AXIS(blue);  break;
    case CUT_ALPHA: SEARCH_AXIS(alpha); break;
    }
    return best;
}

/* Split a box on the highest scoring channel, preferring earlier channels on ties. */
static RwBool nCut(const QuantNode *root, QuantBox *box, QuantBox *other)
{
    QuantVolume total;
    RwInt32 r, g, b, a;
    RwReal red, green, blue, alpha;
    measure(root, box, &total);
    red = nMaximize(root, box, CUT_RED, &r, &total);
    green = nMaximize(root, box, CUT_GREEN, &g, &total);
    blue = nMaximize(root, box, CUT_BLUE, &b, &total);
    alpha = nMaximize(root, box, CUT_ALPHA, &a, &total);
    if (red == 0 && green == 0 && blue == 0 && alpha == 0)
        return FALSE;
    *other = *box;
    if (red >= green) {
        if (red >= blue) {
            if (red >= alpha)
                box->high.red = other->low.red = r;
            else
                box->high.alpha = other->low.alpha = a;
        } else if (blue >= alpha)
            box->high.blue = other->low.blue = b;
        else
            box->high.alpha = other->low.alpha = a;
    } else if (green >= blue) {
        if (green >= alpha)
            box->high.green = other->low.green = g;
        else
            box->high.alpha = other->low.alpha = a;
    } else if (blue >= alpha)
        box->high.blue = other->low.blue = b;
    else
        box->high.alpha = other->low.alpha = a;
    return TRUE;
}

/* Count occupied color bins below a node. */
static __inline__ RwInt32 countSubtree(const QuantNode *node, RwInt32 level)
{
    RwInt32 count = 0;
    if (node) {
        if (level > 0) {
            RwInt32 i;
            for (i = 0; i < QUANT_CHILDREN; i++)
                count += CountLeafs(node->child[i], level - 1);
        } else {
            count = 1;
        }
    }
    return count;
}

/* Follow one interleaved RGBA key to its palette entry. */
static __inline__ RwInt32 lookupIndex(const QuantNode *node, RwUInt64 key, RwInt32 level)
{
    if (!level)
        return node->leaf.index;
    else
        return GetIndex(node->child[key & 15], key >> 4, level - 1);
}

/* Return a subtree to the node pool in postorder. */
static __inline__ void freeSubtree(PalQuant *quant, QuantNode *node, RwInt32 level)
{
    if (node) {
        if (level > 0) {
            RwInt32 i;
            for (i = 0; i < QUANT_CHILDREN; i++)
                DeleteOctTree(quant, node->child[i], level - 1);
        }
        ourGlobals.memoryFree(quant->nodes, node);
    }
}

/* Compute the residual squared error of one palette box. */
static __inline__ RwReal boxVariance(const QuantNode *root, const QuantBox *box)
{
    QuantVolume total;
    measure(root, box, &total);
    return total.squares - LENGTH2(total.sum) / total.weight;
}

/* Split high-variance boxes and write their average colors to the palette. */
RwInt32 rwPalQuantResolvePalette(RwRGBA *palette, RwInt32 count, PalQuant *quant)
{
    RwInt32 n, i, limit = countSubtree(quant->root, QUANT_BITS);
    if (limit > count)
        limit = count;
    quant->boxes[0].low.red = 0;
    quant->boxes[0].low.green = 0;
    quant->boxes[0].low.blue = 0;
    quant->boxes[0].low.alpha = 0;
    quant->boxes[0].high.red = QUANT_SIDE;
    quant->boxes[0].high.green = QUANT_SIDE;
    quant->boxes[0].high.blue = QUANT_SIDE;
    quant->boxes[0].high.alpha = QUANT_SIDE;
    quant->variance[0] = boxVariance(quant->root, quant->boxes);

    for (n = 1; n < limit; n++) {
        RwInt32 split = -1;
        RwReal max = 0.0f;
        for (i = 0; i < n; i++) {
            if (quant->variance[i] > max) {
                max = quant->variance[i];
                split = i;
            }
        }
        if (split == -1)
            break;
        if (nCut(quant->root, &quant->boxes[split], &quant->boxes[n])) {
            quant->variance[split] = boxVariance(quant->root, &quant->boxes[split]);
            quant->variance[n] = boxVariance(quant->root, &quant->boxes[n]);
        } else {
            quant->variance[split] = 0.0f;
            n--;
        }
    }

    for (i = 0; i < count; i++) {
        if (i < limit) {
            QuantVolume total;
            RwRGBA origin;
            RwReal scale;
            origin.alpha = origin.blue = origin.green = origin.red = 0;
            assignindex(quant->root, &origin, QUANT_BITS, &quant->boxes[i], i);
            measure(quant->root, &quant->boxes[i], &total);
            scale = total.weight > 0.0f ? 255.0f / total.weight : 0.0f;
            palette[i].red = total.sum.red * scale;
            palette[i].green = total.sum.green * scale;
            palette[i].blue = total.sum.blue * scale;
            palette[i].alpha = total.sum.alpha * scale;
        } else {
            palette[i].red = 0;
            palette[i].green = 0;
            palette[i].blue = 0;
            palette[i].alpha = 0;
        }
    }
    return limit;
}

#define MATCH_PACKED(type, sample) {                                     \
    RwUInt32 height = RwImageGetHeight(image);                            \
    while (height--) {                                                   \
        RwUInt32 x, width = RwImageGetWidth(image);                      \
        const type *in = (const type *)row;                              \
        RwUInt8 *out = dst;                                              \
        for (x = 0; x < width; x++) {                                    \
            const RwRGBA *color = sample;                                \
            RwUInt8 index = lookupIndex(quant->root, COLOR_KEY(color), QUANT_BITS);\
            if (x & 1) {                                                 \
                *out = (*out & 15) | ((index & 15) << 4);                \
                out++;                                                   \
            } else {                                                     \
                *out = (*out & 0xf0) | (index & 15);                     \
            }                                                            \
        }                                                                \
        row += srcStride;                                                \
        dst += stride;                                                   \
    }                                                                    \
}
#define MATCH_BYTES(type, sample) {                                      \
    RwUInt32 height = RwImageGetHeight(image);                            \
    while (height--) {                                                   \
        RwUInt32 width = RwImageGetWidth(image);                          \
        const type *in = (const type *)row;                              \
        RwUInt8 *out = dst;                                              \
        while (width--) {                                                \
            const RwRGBA *color = sample;                                \
            *out++ = lookupIndex(quant->root, COLOR_KEY(color), QUANT_BITS);\
        }                                                                \
        row += srcStride;                                                \
        dst += stride;                                                   \
    }                                                                    \
}

/* Look up palette indices, optionally packing pairs of four-bit indices. */
void rwPalQuantMatchImage(RwUInt8 *dst, RwInt32 stride, RwInt32 depth, RwBool packed,
                          PalQuant *quant, const RwImage *image)
{
    RwInt32 srcStride = image->stride;
    const RwUInt8 *row = RwImageGetPixels(image);
    if (depth == 4 && packed) {
        switch (RwImageGetDepth(image)) {
        case 4:
        case 8:
        {
            const RwRGBA *palette = RwImageGetPalette(image);
            MATCH_PACKED(RwUInt8, &palette[*in++]);
            break;
        }
        case 32:
            MATCH_PACKED(RwRGBA, in++);
            break;
        }
    } else {
        switch (RwImageGetDepth(image)) {
        case 4:
        case 8:
        {
            const RwRGBA *palette = RwImageGetPalette(image);
            MATCH_BYTES(RwUInt8, &palette[*in++]);
            break;
        }
        case 32:
            MATCH_BYTES(RwRGBA, in++);
            break;
        }
    }
}

/* Interleave channel bits from most to least significant and allocate the root. */
RwBool rwPalQuantInit(PalQuant *quant)
{
    RwInt32 i, j;
    for (i = 0; i < QUANT_SIDE; i++) {
        RwUInt64 bits = 0;
        for (j = 0; j < QUANT_BITS; j++) {
            if ((i >> j) & 1)
                bits |= 1 << ((QUANT_BITS - 1 - j) * 4);
        }
        splice[i] = bits;
    }
    quant->boxes = ourGlobals.memoryFuncs.rwcalloc(sizeof(QuantBox), MAX_COLORS);
    quant->variance = ourGlobals.memoryFuncs.rwcalloc(sizeof(RwReal), MAX_COLORS);
    quant->nodes = RwFreeListCreate(sizeof(QuantNode), 64, 0);
    quant->root = ourGlobals.memoryAlloc(quant->nodes);
    clearChildren(quant->root);
    return TRUE;
}

/* Release all histogram nodes and palette workspace. */
void rwPalQuantTerm(PalQuant *quant)
{
    freeSubtree(quant, quant->root, QUANT_BITS);
    quant->root = NULL;
    RwFreeListDestroy(quant->nodes);
    ourGlobals.memoryFuncs.rwfree(quant->variance);
    ourGlobals.memoryFuncs.rwfree(quant->boxes);
}

/* Count occupied color bins below a node. */
static RwInt32 CountLeafs(const QuantNode *node, RwInt32 level)
{
    return countSubtree(node, level);
}

/* Follow one interleaved RGBA key to its palette entry. */
static RwInt32 GetIndex(const QuantNode *node, RwUInt64 key, RwInt32 level)
{
    return lookupIndex(node, key, level);
}

/* Return a subtree to the node pool in postorder. */
static void DeleteOctTree(PalQuant *quant, QuantNode *node, RwInt32 level)
{
    freeSubtree(quant, node, level);
}
