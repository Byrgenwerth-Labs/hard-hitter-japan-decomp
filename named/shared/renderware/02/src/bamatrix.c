#include "rwprivate.h"

static RwModuleInfo matrixModule;

#define MATRICES MODULE_GLOBALS(MatrixGlobals, matrixModule)
#define MATRIX_POOL_SIZE 50
#define MATRIX_ALIGNMENT 16
#define MATRIX_PROPERTIES (rwMATRIXINTERNALIDENTITY | rwMATRIXTYPEORTHONORMAL)
#define IDENTITY_FLAG(m) ((m)->flags & rwMATRIXINTERNALIDENTITY)
#define DEGREES_TO_RADIANS 0.017453292519943295f
#define RADIANS_TO_DEGREES 57.2957764f
#define SMALL_SINE 0.01f

#define DOT(a, b) ((a).x * (b).x + (a).y * (b).y + (a).z * (b).z)
#define COLUMN_PRODUCT(v, m, c) \
    ((v).x * (m)->right.c + (v).y * (m)->up.c + (v).z * (m)->at.c)
#define CROSS(dst, a, b) do { \
    (dst).x = (a).y * (b).z - (a).z * (b).y; \
    (dst).y = (a).z * (b).x - (a).x * (b).z; \
    (dst).z = (a).x * (b).y - (a).y * (b).x; \
} while (0)
#define SCALE(dst, v, s) do { \
    (dst).x = (v).x * (s); \
    (dst).y = (v).y * (s); \
    (dst).z = (v).z * (s); \
} while (0)
#define ADD_SCALED(dst, v, s) do { \
    (dst).x += (v).x * (s); \
    (dst).y += (v).y * (s); \
    (dst).z += (v).z * (s); \
} while (0)
#define NORMALIZE(dst, v, factor) do { \
    (factor) = VectorReciprocalLength(&(v)); \
    SCALE(dst, v, factor); \
} while (0)

/* Return the inverse length, retaining zero for a zero vector. */
static inline RwReal VectorReciprocalLength(const RwV3d *v)
{
    RwReal length = sqrtf(DOT(*v, *v));
    return length > 0.0f ? 1.0f / length : length;
}

/* Multiply affine transforms using row vectors. */
static void MatrixMultiply(RwMatrix *out, const RwMatrix *a, const RwMatrix *b)
{
    out->right.x = COLUMN_PRODUCT(a->right, b, x);
    out->right.y = COLUMN_PRODUCT(a->right, b, y);
    out->right.z = COLUMN_PRODUCT(a->right, b, z);
    out->up.x = COLUMN_PRODUCT(a->up, b, x);
    out->up.y = COLUMN_PRODUCT(a->up, b, y);
    out->up.z = COLUMN_PRODUCT(a->up, b, z);
    out->at.x = COLUMN_PRODUCT(a->at, b, x);
    out->at.y = COLUMN_PRODUCT(a->at, b, y);
    out->at.z = COLUMN_PRODUCT(a->at, b, z);
    out->pos.x = COLUMN_PRODUCT(a->pos, b, x) + b->pos.x;
    out->pos.y = COLUMN_PRODUCT(a->pos, b, y) + b->pos.y;
    out->pos.z = COLUMN_PRODUCT(a->pos, b, z) + b->pos.z;
}

/* Pick a pair of nonzero axes with the smallest absolute dot product
 * and rebuild the other directions by cross products. */
static RwMatrix *MatrixOrthoNormalize(RwMatrix *out, const RwMatrix *in)
{
    RwV3d *first, *second, *third;
    RwReal right, up, at, scale;
    RwV3d error;
    out->right = in->right;
    out->up = in->up;
    out->at = in->at;
    out->pos = in->pos;
    NORMALIZE(out->right, out->right, right);
    NORMALIZE(out->up, out->up, up);
    NORMALIZE(out->at, out->at, at);
    if (right > 0.0f && up > 0.0f && at > 0.0f) {
        error.x = fabsf(DOT(out->up, out->at));
        error.y = fabsf(DOT(out->at, out->right));
        error.z = fabsf(DOT(out->right, out->up));
        if (error.x < error.y) {
            if (error.x < error.z) {
                first = &out->up;
                second = &out->at;
                third = &out->right;
            } else {
                first = &out->right;
                second = &out->up;
                third = &out->at;
            }
        } else if (error.y < error.z) {
            first = &out->at;
            second = &out->right;
            third = &out->up;
        } else {
            first = &out->right;
            second = &out->up;
            third = &out->at;
        }
    } else if (right <= 0.0f) {
        first = &out->up;
        second = &out->at;
        third = &out->right;
    } else if (up <= 0.0f) {
        first = &out->at;
        second = &out->right;
        third = &out->up;
    } else {
        first = &out->right;
        second = &out->up;
        third = &out->at;
    }
    CROSS(*third, *first, *second);
    NORMALIZE(*third, *third, scale);
    CROSS(*second, *third, *first);
    NORMALIZE(*second, *second, scale);
    out->flags |= rwMATRIXTYPEORTHONORMAL;
    out->flags &= ~rwMATRIXINTERNALIDENTITY;
    return out;
}

/* Form the adjugate, scale by the reciprocal determinant when nonsingular,
 * and undo the translation. */
static RwMatrix *MatrixInvertGeneric(RwMatrix *out, const RwMatrix *in)
{
    RwReal det;
    out->right.x = in->up.y * in->at.z - in->up.z * in->at.y;
    out->right.y = in->right.z * in->at.y - in->right.y * in->at.z;
    out->right.z = in->right.y * in->up.z - in->right.z * in->up.y;
    det = out->right.x * in->right.x + out->right.y * in->up.x + out->right.z * in->at.x;
    det = det == 0.0f ? 1.0f : 1.0f / det;
    SCALE(out->right, out->right, det);
    out->up.x = (in->up.z * in->at.x - in->up.x * in->at.z) * det;
    out->up.y = (in->right.x * in->at.z - in->right.z * in->at.x) * det;
    out->up.z = (in->right.z * in->up.x - in->right.x * in->up.z) * det;
    out->at.x = (in->up.x * in->at.y - in->up.y * in->at.x) * det;
    out->at.y = (in->right.y * in->at.x - in->right.x * in->at.y) * det;
    out->at.z = (in->right.x * in->up.y - in->right.y * in->up.x) * det;
    out->pos.x = -COLUMN_PRODUCT(in->pos, out, x);
    out->pos.y = -COLUMN_PRODUCT(in->pos, out, y);
    out->pos.z = -COLUMN_PRODUCT(in->pos, out, z);
    out->flags &= ~rwMATRIXINTERNALIDENTITY;
    return out;
}

/* Recover an axis near a half turn from the largest diagonal element. */
static const RwMatrix *MatrixQueryRotateDegenerateUnitAxis(const RwMatrix *m, RwV3d *axis)
{
    RwV3d v;
    RwReal scale;
    if (m->right.x > m->up.y) {
        if (m->right.x > m->at.z) {
            v.x = (m->right.x + 1.0f) * 2.0f;
            v.y = m->right.y + m->up.x;
            v.z = m->right.z + m->at.x;
        } else {
            v.z = (m->at.z + 1.0f) * 2.0f;
            v.x = m->at.x + m->right.z;
            v.y = m->at.y + m->up.z;
        }
    } else if (m->up.y > m->at.z) {
        v.y = (m->up.y + 1.0f) * 2.0f;
        v.z = m->up.z + m->at.y;
        v.x = m->up.x + m->right.y;
    } else {
        v.z = (m->at.z + 1.0f) * 2.0f;
        v.x = m->at.x + m->right.z;
        v.y = m->at.y + m->up.z;
    }
    NORMALIZE(*axis, v, scale);
    return m;
}

/* Extract the rotation axis, angle in degrees and centre of rotation. */
static const RwMatrix *MatrixQueryRotate(const RwMatrix *m, RwV3d *axis,
                                         RwReal *angle, RwV3d *centre)
{
    RwV3d skew;
    RwMatrix difference, inverse;
    RwReal twiceCos, twiceSin;
    inverse.flags = rwMATRIXTYPENORMAL;
    difference.flags = rwMATRIXTYPENORMAL;
    twiceCos = m->right.x + m->up.y + m->at.z - 1.0f;
    skew.x = m->up.z - m->at.y;
    skew.y = m->at.x - m->right.z;
    skew.z = m->right.y - m->up.x;
    twiceSin = RwV3dLength(&skew);
    if (twiceSin > 0.0f) {
        RwReal scale = 1.0f / twiceSin;
        SCALE(*axis, skew, scale);
    } else {
        axis->x = axis->y = axis->z = 0.0f;
    }
    *angle = atan2f(twiceSin, twiceCos) * RADIANS_TO_DEGREES;
    if (twiceSin <= SMALL_SINE && twiceCos <= 0.0f)
        MatrixQueryRotateDegenerateUnitAxis(m, axis);

    difference.pos.x = difference.pos.y = difference.pos.z = 0.0f;
    difference.right.x = 1.0f - m->right.x;
    difference.right.y = -m->right.y;
    difference.right.z = -m->right.z;
    difference.up.x = -m->up.x;
    difference.up.y = 1.0f - m->up.y;
    difference.up.z = -m->up.z;
    difference.at.x = -m->at.x;
    difference.at.y = -m->at.y;
    difference.at.z = 1.0f - m->at.z;
    difference.flags &= ~rwMATRIXINTERNALIDENTITY;
    inverse.flags &= ~rwMATRIXINTERNALIDENTITY;
    MatrixInvertGeneric(&inverse, &difference);
    *centre = inverse.pos;
    ADD_SCALED(*centre, inverse.right, m->pos.x);
    ADD_SCALED(*centre, inverse.up, m->pos.y);
    ADD_SCALED(*centre, inverse.at, m->pos.z);
    return m;
}

/* Matrices are allocated on 16-byte boundaries. Copy all eight doublewords,
 * including flags and the reserved components. */
static inline void MatrixCopy(RwMatrix *dst, const RwMatrix *src)
{
    MatrixStorage *to = (MatrixStorage *)dst;
    const MatrixStorage *from = (const MatrixStorage *)src;
    to->words[0] = from->words[0];
    to->words[1] = from->words[1];
    to->words[2] = from->words[2];
    to->words[3] = from->words[3];
    to->words[4] = from->words[4];
    to->words[5] = from->words[5];
    to->words[6] = from->words[6];
    to->words[7] = from->words[7];
}

/* Test the identity hint against the active optimization mask. */
static inline RwBool MatrixUsesIdentity(const RwMatrix *matrix)
{
    RwUInt32 identity = IDENTITY_FLAG(matrix);
    return identity & MATRICES->optimizations;
}

/* Compose two transforms, respecting the enabled identity shortcut. */
static inline RwMatrix *MatrixProduct(RwMatrix *out, const RwMatrix *a, const RwMatrix *b)
{
    if (MatrixUsesIdentity(a))
        MatrixCopy(out, b);
    else if (MatrixUsesIdentity(b))
        MatrixCopy(out, a);
    else {
        MATRICES->multiply(out, a, b);
        out->flags &= ~rwMATRIXINTERNALIDENTITY;
        if (!(a->flags & rwMATRIXTYPEMASK) || !(b->flags & rwMATRIXTYPEMASK))
            out->flags &= ~rwMATRIXTYPEMASK;
    }
    return out;
}

/* Construct a rotation from a unit axis, one minus cosine and sine. */
RwMatrix *RwMatrixRotateOneMinusCosineSine(RwMatrix *matrix, const RwV3d *axis,
                                           RwReal oneMinusCos, RwReal sine,
                                           RwOpCombineType combineOp)
{
    RwMatrix rotation, result;
    RwV3d diagonal, skew, products;
    result.flags = rwMATRIXTYPENORMAL;
    diagonal.x = (1.0f - axis->x * axis->x) * oneMinusCos;
    diagonal.y = (1.0f - axis->y * axis->y) * oneMinusCos;
    diagonal.z = (1.0f - axis->z * axis->z) * oneMinusCos;
    products.x = axis->y * axis->z * oneMinusCos;
    products.y = axis->z * axis->x * oneMinusCos;
    products.z = axis->x * axis->y * oneMinusCos;
    SCALE(skew, *axis, sine);
    rotation.right.x = 1.0f - diagonal.x;
    rotation.right.y = products.z + skew.z;
    rotation.right.z = products.y - skew.y;
    rotation.up.x = products.z - skew.z;
    rotation.up.y = 1.0f - diagonal.y;
    rotation.up.z = products.x + skew.x;
    rotation.at.x = products.y + skew.y;
    rotation.at.y = products.x - skew.x;
    rotation.at.z = 1.0f - diagonal.z;
    rotation.pos.x = rotation.pos.y = rotation.pos.z = 0.0f;
    rotation.flags = rwMATRIXTYPEORTHONORMAL;
    switch (combineOp) {
    case rwCOMBINEREPLACE:
        rotation.flags = matrix->flags;
        MatrixCopy(matrix, &rotation);
        matrix->flags &= ~rwMATRIXINTERNALIDENTITY;
        break;
    case rwCOMBINEPRECONCAT:
        MatrixProduct(&result, &rotation, matrix);
        result.flags = matrix->flags;
        MatrixCopy(matrix, &result);
        matrix->flags &= ~rwMATRIXINTERNALIDENTITY;
        break;
    case rwCOMBINEPOSTCONCAT:
        MatrixProduct(&result, matrix, &rotation);
        result.flags = matrix->flags;
        MatrixCopy(matrix, &result);
        matrix->flags &= ~rwMATRIXINTERNALIDENTITY;
        break;
    default:
        CORE_ERROR((E_RW_BADPARAM, "Invalid combination type"));
        matrix = NULL;
        break;
    }
    return matrix;
}

/* Invert identity and orthonormal matrices directly, otherwise use cofactors. */
RwMatrix *RwMatrixInvert(RwMatrix *out, const RwMatrix *in)
{
    RwUInt32 identity = IDENTITY_FLAG(in);
    if (identity & MATRICES->optimizations)
        MatrixCopy(out, in);
    else if ((in->flags & rwMATRIXTYPEMASK) == rwMATRIXTYPEORTHONORMAL) {
        out->right.x = in->right.x;
        out->right.y = in->up.x;
        out->right.z = in->at.x;
        out->up.x = in->right.y;
        out->up.y = in->up.y;
        out->up.z = in->at.y;
        out->at.x = in->right.z;
        out->at.y = in->up.z;
        out->at.z = in->at.z;
        out->pos.x = -DOT(in->pos, in->right);
        out->pos.y = -DOT(in->pos, in->up);
        out->pos.z = -DOT(in->pos, in->at);
        out->flags |= rwMATRIXTYPEORTHONORMAL;
        out->flags &= ~rwMATRIXINTERNALIDENTITY;
    } else
        MatrixInvertGeneric(out, in);
    return out;
}

/* Set the basis and translation to the identity transform. */
static inline void MatrixIdentity(RwMatrix *m)
{
    m->right.x = m->up.y = m->at.z = 1.0f;
    m->right.y = m->right.z = m->up.x = 0.0f;
    m->up.z = m->at.x = m->at.y = 0.0f;
    m->pos.x = m->pos.y = m->pos.z = 0.0f;
    m->flags |= MATRIX_PROPERTIES;
}

/* Scale the local axes or the world components of a transform. */
RwMatrix *RwMatrixScale(RwMatrix *matrix, const RwV3d *scale, RwOpCombineType combineOp)
{
    switch (combineOp) {
    case rwCOMBINEREPLACE:
        MatrixIdentity(matrix);
        matrix->right.x = scale->x;
        matrix->up.y = scale->y;
        matrix->at.z = scale->z;
        break;
    case rwCOMBINEPRECONCAT:
        SCALE(matrix->right, matrix->right, scale->x);
        SCALE(matrix->up, matrix->up, scale->y);
        SCALE(matrix->at, matrix->at, scale->z);
        break;
    case rwCOMBINEPOSTCONCAT:
        matrix->right.x *= scale->x;
        matrix->right.y *= scale->y;
        matrix->right.z *= scale->z;
        matrix->up.x *= scale->x;
        matrix->up.y *= scale->y;
        matrix->up.z *= scale->z;
        matrix->at.x *= scale->x;
        matrix->at.y *= scale->y;
        matrix->at.z *= scale->z;
        matrix->pos.x *= scale->x;
        matrix->pos.y *= scale->y;
        matrix->pos.z *= scale->z;
        break;
    default:
        CORE_ERROR((E_RW_BADPARAM, "Invalid combination type"));
        matrix = NULL;
        break;
    }
    matrix->flags &= ~MATRIX_PROPERTIES;
    return matrix;
}

/* Translate in local or world coordinates, or replace the transform. */
RwMatrix *RwMatrixTranslate(RwMatrix *matrix, const RwV3d *translation, RwOpCombineType combineOp)
{
    switch (combineOp) {
    case rwCOMBINEREPLACE:
        MatrixIdentity(matrix);
        matrix->pos.x = translation->x;
        matrix->pos.y = translation->y;
        matrix->pos.z = translation->z;
        break;
    case rwCOMBINEPRECONCAT:
        matrix->pos.x += COLUMN_PRODUCT(*translation, matrix, x);
        matrix->pos.y += COLUMN_PRODUCT(*translation, matrix, y);
        matrix->pos.z += COLUMN_PRODUCT(*translation, matrix, z);
        break;
    case rwCOMBINEPOSTCONCAT:
        matrix->pos.x += translation->x;
        matrix->pos.y += translation->y;
        matrix->pos.z += translation->z;
        break;
    default:
        CORE_ERROR((E_RW_BADPARAM, "Invalid combination type"));
        matrix = NULL;
        break;
    }
    matrix->flags &= ~rwMATRIXINTERNALIDENTITY;
    return matrix;
}

/* Replace the matrix or compose it on the requested side. */
RwMatrix *RwMatrixTransform(RwMatrix *matrix, const RwMatrix *transform, RwOpCombineType combineOp)
{
    RwMatrix result;
    result.flags = rwMATRIXTYPENORMAL;
    switch (combineOp) {
    case rwCOMBINEREPLACE:
        MatrixCopy(matrix, transform);
        matrix->flags = transform->flags;
        break;
    case rwCOMBINEPRECONCAT:
        MatrixProduct(&result, transform, matrix);
        result.flags = matrix->flags;
        MatrixCopy(matrix, &result);
        matrix->flags &= ~MATRIX_PROPERTIES;
        break;
    case rwCOMBINEPOSTCONCAT:
        MatrixProduct(&result, matrix, transform);
        result.flags = matrix->flags;
        MatrixCopy(matrix, &result);
        matrix->flags &= ~MATRIX_PROPERTIES;
        break;
    default:
        CORE_ERROR((E_RW_BADPARAM, "Invalid combination type"));
        matrix = NULL;
        break;
    }
    return matrix;
}

/* Return a matrix to the module's free list. */
RwBool RwMatrixDestroy(RwMatrix *matrix)
{
    ENGINE.memoryFree(MATRICES->matrices, matrix);
    return TRUE;
}

/* Allocate an identity matrix. */
RwMatrix *RwMatrixCreate(void)
{
    RwMatrix *matrix = ENGINE.memoryAlloc(MATRICES->matrices);
    if (matrix) {
        matrix->flags = 0;
        MatrixIdentity(matrix);
    }
    return matrix;
}

/* Report use of the obsolete state query and advance its counter. */
RwInt32 _rwMatrixGetState(void)
{
    static RwInt32 stateCount;
    CORE_ERROR((E_RW_REDUNDANT_FUNCTION));
    return stateCount++;
}

/* Write the product of two matrices to the output. */
RwMatrix *RwMatrixMultiply(RwMatrix *out, const RwMatrix *a, const RwMatrix *b)
{
    return MatrixProduct(out, a, b);
}

/* Build an orthonormal basis with the input translation. */
RwMatrix *RwMatrixOrthoNormalize(RwMatrix *out, const RwMatrix *in)
{
    return MatrixOrthoNormalize(out, in);
}

/* Normalize the axis and rotate through an angle given in degrees. */
RwMatrix *RwMatrixRotate(RwMatrix *matrix, const RwV3d *axis, RwReal angle,
                         RwOpCombineType combineOp)
{
    RwV3d unit;
    RwReal radians = angle * DEGREES_TO_RADIANS;
    RwReal scale, sine, cosine;
    NORMALIZE(unit, *axis, scale);
    sine = sinf(radians);
    cosine = cosf(radians);
    RwMatrixRotateOneMinusCosineSine(matrix, &unit, 1.0f - cosine, sine, combineOp);
    return matrix;
}

/* Return the rotation parameters of an affine matrix. */
const RwMatrix *RwMatrixQueryRotate(const RwMatrix *m, RwV3d *axis, RwReal *angle, RwV3d *centre)
{
    return MatrixQueryRotate(m, axis, angle, centre);
}

/* Invalidate the cached identity and basis properties after direct edits. */
RwMatrix *RwMatrixUpdate(RwMatrix *matrix)
{
    matrix->flags &= ~MATRIX_PROPERTIES;
    return matrix;
}

/* Compute the scalar triple product of the basis. */
RwReal rwMatrixDeterminant(const RwMatrix *m)
{
    RwV3d cross;
    const RwV3d *up = &m->up, *at = &m->at;
    CROSS(cross, *up, *at);
    return DOT(cross, m->right);
}

/* Sum squared deviations of the squared axis lengths from one. */
RwReal rwMatrixNormalError(const RwMatrix *m)
{
    RwV3d error;
    const RwV3d *right = &m->right, *up = &m->up, *at = &m->at;
    error.x = DOT(*right, *right) - 1.0f;
    error.y = DOT(*up, *up) - 1.0f;
    error.z = DOT(*at, *at) - 1.0f;
    return DOT(error, error);
}

/* Sum the squares of the three pairwise dot products. */
RwReal rwMatrixOrthogonalError(const RwMatrix *m)
{
    RwV3d error;
    const RwV3d *right = &m->right, *up = &m->up, *at = &m->at;
    error.x = DOT(*up, *at);
    error.y = DOT(*at, *right);
    error.z = DOT(*right, *up);
    return DOT(error, error);
}

/* Measure squared distance from the identity, including translation. */
RwReal rwMatrixIdentityError(const RwMatrix *m)
{
    const RwV3d *right = &m->right, *up = &m->up, *at = &m->at, *pos = &m->pos;
    RwReal x = right->x - 1.0f, y = up->y - 1.0f, z = at->z - 1.0f;
    return (x * x + right->y * right->y + right->z * right->z) +
           (up->x * up->x + y * y + up->z * up->z) +
           (at->x * at->x + at->y * at->y + z * z) + DOT(*pos, *pos);
}

/* Select the matrix optimizations used by this instance. */
RwBool rwMatrixSetOptimizations(RwUInt32 flags)
{
    MATRICES->optimizations = flags;
    return TRUE;
}

/* Select the multiplication callback or restore the built-in product. */
RwBool rwMatrixSetMultFn(rwMatrixMultFn multiply)
{
    if (!multiply)
        multiply = MatrixMultiply;
    MATRICES->multiply = multiply;
    return TRUE;
}

/* Allocate the aligned matrix pool and install default operations. */
void *_rwMatrixOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    matrixModule.globalsOffset = offset;
    MATRICES->matrices = RwFreeListCreate(sizeof(RwMatrix), MATRIX_POOL_SIZE, MATRIX_ALIGNMENT);
    if (!MATRICES->matrices)
        instance = NULL;
    else {
        rwMatrixSetOptimizations(rwMATRIXOPTIMIZE_IDENTITY);
        rwMatrixSetMultFn(NULL);
        matrixModule.numInstances++;
    }
    return instance;
}

/* Release the matrix pool when closing an instance. */
void *_rwMatrixClose(void *instance, RwInt32 offset, RwInt32 size)
{
    if (MATRICES->matrices) {
        RwFreeListDestroy(MATRICES->matrices);
        MATRICES->matrices = NULL;
    }
    matrixModule.numInstances--;
    return instance;
}
