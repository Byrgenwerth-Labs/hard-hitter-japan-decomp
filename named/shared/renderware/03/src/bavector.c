#include "rwprivate.h"

static RwModuleInfo vectorModule;
#define VEC MODULE(VectorGlobals, vectorModule)

#define TABLE_BITS 12
#define TABLE_SIZE (1 << TABLE_BITS)
#define HALF_TABLE (TABLE_SIZE / 2)
#define MANTISSA_STEP (1 << (24 - TABLE_BITS))
#define EXPONENT_MASK 0x7f800000U
#define HALF_BIAS (127U << 22)
#define HALF_NEXT_EXPONENT (128U << 22)

static RwV3d *VectorMultPoint(RwV3d *dst, const RwV3d *src, RwInt32 count, const RwMatrix *m);
static RwV3d *VectorMultVector(RwV3d *dst, const RwV3d *src, RwInt32 count, const RwMatrix *m);

RwReal sqrtf(RwReal value);

/* Tabulate square roots for odd and even biased exponents. */
static RwBool SqrtTableCreate(void)
{
    RwUInt32 *table = MEM.rwmalloc(TABLE_SIZE * sizeof(RwUInt32));
    RwUInt32 *entry;
    RwSplitBits input, result;
    if (!table) {
        CORE_ERROR((E_RW_NOMEM, TABLE_SIZE * sizeof(RwUInt32)));
        return FALSE;
    }
    input.nReal = 1.0f;
    entry = table + HALF_TABLE;
    do {
        result.nReal = sqrtf(input.nReal);
        result.nUInt -= HALF_BIAS;
        *entry = result.nUInt;
        input.nUInt += MANTISSA_STEP;
    } while (++entry < table + TABLE_SIZE);
    entry = table;
    do {
        result.nReal = sqrtf(input.nReal);
        result.nUInt -= HALF_NEXT_EXPONENT;
        *entry = result.nUInt;
        input.nUInt += MANTISSA_STEP;
    } while (++entry < table + HALF_TABLE);
    VEC->sqrtTable = table;
    return TRUE;
}

/* Tabulate reciprocal square roots for odd and even biased exponents. */
static RwBool InvSqrtTableCreate(void)
{
    RwUInt32 *table = MEM.rwmalloc(TABLE_SIZE * sizeof(RwUInt32));
    RwUInt32 *entry;
    RwSplitBits input, result;
    if (!table) {
        CORE_ERROR((E_RW_NOMEM, TABLE_SIZE * sizeof(RwUInt32)));
        return FALSE;
    }
    input.nReal = 1.0f;
    entry = table + HALF_TABLE;
    do {
        result.nReal = 1.0f / sqrtf(input.nReal);
        result.nUInt -= HALF_NEXT_EXPONENT;
        *entry = result.nUInt;
        input.nUInt += MANTISSA_STEP;
    } while (++entry < table + TABLE_SIZE);
    entry = table;
    do {
        result.nReal = 1.0f / sqrtf(input.nReal);
        result.nUInt -= HALF_BIAS;
        *entry = result.nUInt;
        input.nUInt += MANTISSA_STEP;
    } while (++entry < table + HALF_TABLE);
    VEC->invSqrtTable = table;
    return TRUE;
}

/* Normalize a 3D vector and report its original length. */
RwReal RwV3dNormalize(RwV3d *out, const RwV3d *in)
{
    RwReal length = sqrtf(in->x * in->x + in->y * in->y + in->z * in->z);
    RwReal scale;
    if (length > 0.0f)
        scale = 1.0f / length;
    else
        scale = length;
    out->x = in->x * scale;
    out->y = in->y * scale;
    out->z = in->z * scale;
    if (length == 0.0f)
        CORE_ERROR((E_RW_ZEROLENGTH));
    return length;
}

/* Return the Euclidean length in 3 dimensions. */
RwReal RwV3dLength(const RwV3d *in)
{
    return sqrtf(in->x * in->x + in->y * in->y + in->z * in->z);
}

/* Return the Euclidean length in 2 dimensions. */
RwReal RwV2dLength(const RwV2d *in)
{
    RwReal y = in->y, x = in->x;
    return sqrtf(x * x + y * y);
}

/* Normalize a 2D vector and report its original length. */
RwReal RwV2dNormalize(RwV2d *out, const RwV2d *in)
{
    RwReal length = sqrtf(in->x * in->x + in->y * in->y);
    RwReal scale;
    if (length > 0.0f)
        scale = 1.0f / length;
    else
        scale = length;
    out->x = in->x * scale;
    out->y = in->y * scale;
    if (length == 0.0f)
        CORE_ERROR((E_RW_ZEROLENGTH));
    return length;
}

/* Transform an array of positions with the active point routine. */
RwV3d *RwV3dTransformPoints(RwV3d *pointsOut, const RwV3d *pointsIn,
                             RwInt32 numPoints, const RwMatrix *matrix)
{
    return VEC->point(pointsOut, pointsIn, numPoints, matrix);
}

/* Transform directions without translation. */
RwV3d *RwV3dTransformVectors(RwV3d *vectorsOut, const RwV3d *vectorsIn,
                              RwInt32 numPoints, const RwMatrix *matrix)
{
    return VEC->vector(vectorsOut, vectorsIn, numPoints, matrix);
}

/* Estimate the square root by rounding to the nearest table index. */
RwReal _rwSqrt(RwReal value)
{
    RwSplitBits bits;
    bits.nReal = value;
    if (bits.nUInt) {
        RwUInt32 index;
        bits.nUInt += MANTISSA_STEP / 2;
        index = (bits.nUInt >> (24 - TABLE_BITS)) & (TABLE_SIZE - 1);
        bits.nUInt = VEC->sqrtTable[index] + ((bits.nUInt & EXPONENT_MASK) >> 1);
    }
    return bits.nReal;
}

/* Estimate the reciprocal square root by rounding to the nearest table index. */
RwReal _rwInvSqrt(RwReal value)
{
    RwSplitBits bits;
    bits.nReal = value;
    if (bits.nUInt) {
        RwUInt32 index;
        bits.nUInt += MANTISSA_STEP / 2;
        index = (bits.nUInt >> (24 - TABLE_BITS)) & (TABLE_SIZE - 1);
        bits.nUInt = VEC->invSqrtTable[index] + ((~bits.nUInt & EXPONENT_MASK) >> 1);
    }
    return bits.nReal;
}

/* Normalize without raising an error and return the scale applied. */
RwReal _rwV3dNormalize(RwV3d *out, const RwV3d *in)
{
    RwReal length = RwV3dLength(in);
    RwReal scale;
    if (length > 0.0f)
        scale = 1.0f / length;
    else
        scale = length;
    out->x = in->x * scale;
    out->y = in->y * scale;
    out->z = in->z * scale;
    return scale;
}

/* Install the standard transforms and initialize both lookup tables. */
void *_rwVectorOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    vectorModule.globalsOffset = offset;
    VEC->point = VectorMultPoint;
    VEC->vector = VectorMultVector;
    if (SqrtTableCreate() && InvSqrtTableCreate()) {
        vectorModule.numInstances++;
        return instance;
    }
    return NULL;
}

/* Free both tables and close the vector module. */
void *_rwVectorClose(void *instance, RwInt32 offset, RwInt32 size)
{
    if (VEC->invSqrtTable) {
        MEM.rwfree(VEC->invSqrtTable);
        VEC->invSqrtTable = NULL;
    }
    if (VEC->sqrtTable) {
        MEM.rwfree(VEC->sqrtTable);
        VEC->sqrtTable = NULL;
    }
    vectorModule.numInstances--;
    return instance;
}

/* Override either transform, using the default for a null callback. */
RwBool rwVectorSetMultFn(rwVectorMultFn point, rwVectorMultFn vector)
{
    if (!point)
        point = VectorMultPoint;
    VEC->point = point;
    if (!vector)
        vector = VectorMultVector;
    VEC->vector = vector;
    return TRUE;
}

/* Multiply positions by the matrix, allowing in-place output. */
static RwV3d *VectorMultPoint(RwV3d *dst, const RwV3d *src, RwInt32 count, const RwMatrix *m)
{
    RwV3d *out = dst;
    while (--count >= 0) {
        RwReal x, y, z, component;
        component = src->x;
        x = component * m->right.x;
        y = component * m->right.y;
        z = component * m->right.z;
        component = src->y;
        x += component * m->up.x;
        y += component * m->up.y;
        z += component * m->up.z;
        component = src->z;
        x += component * m->at.x;
        y += component * m->at.y;
        z += component * m->at.z;
        out->x = x + m->pos.x;
        out->y = y + m->pos.y;
        out->z = z + m->pos.z;
        src++;
        out++;
    }
    return dst;
}

/* Multiply directions by the linear part of the matrix, allowing in-place output. */
static RwV3d *VectorMultVector(RwV3d *dst, const RwV3d *src, RwInt32 count, const RwMatrix *m)
{
    RwV3d *out = dst;
    while (--count >= 0) {
        RwReal x, y, z, component;
        component = src->x;
        x = component * m->right.x;
        y = component * m->right.y;
        z = component * m->right.z;
        component = src->y;
        x += component * m->up.x;
        y += component * m->up.y;
        z += component * m->up.z;
        component = src->z;
        out->x = component * m->at.x + x;
        out->y = component * m->at.y + y;
        out->z = component * m->at.z + z;
        src++;
        out++;
    }
    return dst;
}
