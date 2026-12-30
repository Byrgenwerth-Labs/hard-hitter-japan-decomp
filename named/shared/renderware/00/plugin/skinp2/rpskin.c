#include "rwprivate.h"

SkinGlobals RpSkinAtomicGlobals = { 0, NULL, NULL };

#define SKIN_BLOCK_SIZE 20
#define MATRIX_ALIGNMENT 16
#define POSE(s) ((RpSkinFrame *)((s) + 1))
#define PREVIOUS(s) (POSE(s) + (s)->numBones)
#define NEXT(s) (POSE(s) + 2 * (s)->numBones)

static RwStream *SkinWrite(RwStream *, RwInt32, const void *, RwInt32, RwInt32);
static RwInt32 SkinSize(const void *, RwInt32, RwInt32);
static void *SkinDestructor(void *, RwInt32, RwInt32);
static void *SkinCopy(void *, const void *, RwInt32, RwInt32);
static void *SkinConstructor(void *, RwInt32, RwInt32);
static void *SkinClose(void *, RwInt32, RwInt32);
static void *SkinOpen(void *, RwInt32, RwInt32);

#define SKIN_PUSH 2
#define SKIN_POP 1
#define SKIN_STACK_DEPTH 32
#define SLERP_LINEAR_LIMIT 0.999f

/* Initialize the skeleton's pose, bounding keys and animation cursor. */
static inline void startAnimation(RpSkinSkeleton *skeleton, RpSkinAnim *anim)
{
    RwInt32 i;
    RpSkinFrame *frames;
    skeleton->pCurrentAnim = anim;
    skeleton->currentTime = 0.0f;
    frames = anim->pFrames;
    for (i = 0; i < skeleton->numBones; i++) {
        POSE(skeleton)[i] = frames[i];
        PREVIOUS(skeleton)[i] = frames[i];
        NEXT(skeleton)[i] = frames[i + skeleton->numBones];
    }
    skeleton->pNextFrame = frames + 2 * skeleton->numBones;
}

/* The original uses VU0 for both affine matrix products. */
#define SKIN_MULTIPLY(dst, left, right) \
    __asm__( \
        "lqc2 $vf1, 0(%1)\n\t" \
        "lqc2 $vf2, 16(%1)\n\t" \
        "lqc2 $vf3, 32(%1)\n\t" \
        "lqc2 $vf4, 48(%1)\n\t" \
        "lqc2 $vf5, 0(%2)\n\t" \
        "lqc2 $vf6, 16(%2)\n\t" \
        "lqc2 $vf7, 32(%2)\n\t" \
        "lqc2 $vf8, 48(%2)\n\t" \
        "vmulax.xyzw ACC, $vf5, $vf1x\n\t" \
        "vmadday.xyzw ACC, $vf6, $vf1y\n\t" \
        "vmaddz.xyzw $vf9, $vf7, $vf1z\n\t" \
        "vmulax.xyzw ACC, $vf5, $vf2x\n\t" \
        "vmadday.xyzw ACC, $vf6, $vf2y\n\t" \
        "vmaddz.xyzw $vf10, $vf7, $vf2z\n\t" \
        "vmulax.xyzw ACC, $vf5, $vf3x\n\t" \
        "vmadday.xyzw ACC, $vf6, $vf3y\n\t" \
        "vmaddz.xyzw $vf11, $vf7, $vf3z\n\t" \
        "vmulax.xyzw ACC, $vf5, $vf4x\n\t" \
        "vmadday.xyzw ACC, $vf6, $vf4y\n\t" \
        "vmaddaz.xyzw ACC, $vf7, $vf4z\n\t" \
        "vmaddw.xyzw $vf12, $vf8, $vf0w\n\t" \
        "sqc2 $vf9, 0(%0)\n\t" \
        "sqc2 $vf10, 16(%0)\n\t" \
        "sqc2 $vf11, 32(%0)\n\t" \
        "sqc2 $vf12, 48(%0)\n\t" \
        : : "r"(dst), "r"(left), "r"(right) : "memory")

/* The PS2 copy transfers two doublewords for each vector and its flag or pad. */
#define COPY_ROW(dst, src, row) do { \
    const RwUInt64 *in = (const RwUInt64 *)&(src)->row; \
    RwUInt64 *out = (RwUInt64 *)&(dst)->row; \
    out[0] = in[0]; \
    out[1] = in[1]; \
} while (0)

#define COPY_MATRIX(dst, src) do { \
    COPY_ROW(dst, src, right); \
    COPY_ROW(dst, src, up); \
    COPY_ROW(dst, src, at); \
    COPY_ROW(dst, src, pos); \
} while (0)

/* Preserve all four rows when saving and restoring the parent matrix. */
static inline void copyMatrix(RwMatrix *dst, const RwMatrix *src)
{
    COPY_MATRIX(dst, src);
}

/* Allocate the pose and its two key arrays, plus aligned bone matrices. */
static inline RpSkinSkeleton *allocateSkeleton(RwInt32 numBones)
{
    RpSkinSkeleton *skeleton;
    skeleton = RwMalloc(sizeof(RpSkinSkeleton) + 3 * numBones * sizeof(RpSkinFrame));
    skeleton->numBones = numBones;
    skeleton->pCurrentAnim = NULL;
    skeleton->pNextFrame = NULL;
    skeleton->currentTime = 0.0f;
    skeleton->pAnimCallBack = NULL;
    skeleton->pAnimCallBackData = NULL;
    skeleton->pAnimLoopCallBack = NULL;
    skeleton->pAnimLoopCallBackData = NULL;
    skeleton->animCallBackTime = -1.0f;
    skeleton->pMatrixArrayUnaligned = RwMalloc(numBones * sizeof(RwMatrix) + MATRIX_ALIGNMENT - 1);
    skeleton->pMatrixArray = (RwMatrix *)(((RwUInt32)skeleton->pMatrixArrayUnaligned +
                                         MATRIX_ALIGNMENT - 1) & ~(MATRIX_ALIGNMENT - 1));
    return skeleton;
}

/* Release the matrix storage and skeleton, clearing the returned handle. */
static inline RpSkinSkeleton *freeSkeleton(RpSkinSkeleton *skeleton)
{
    if (skeleton) {
        RwFree(skeleton->pMatrixArrayUnaligned);
        skeleton->pMatrixArrayUnaligned = NULL;
        RwFree(skeleton);
        skeleton = NULL;
    }
    return skeleton;
}

/* Approximate acos on both sides of zero, as in the frame blend routine. */
static inline RwReal approximateAngle(RwReal cosine)
{
    if (cosine < 0.0f)
        return RW_PI - sqrtf(cosine + 1.0f);
    return sqrtf(1.0f - cosine) * (RW_PI * 0.5f);
}

/* Build bone records and copy the per-vertex maps into a new skin. */
RpSkin *RpSkinCreate(RpAtomic *atomic, RwInt32 numBones, const RwMatrixWeights *weights,
                     const RwUInt32 *indices, const RwMatrix *matrices, const RwInt32 *flags)
{
    RwInt32 i;
    RpSkin *skin = RwFreeListAlloc(RpSkinAtomicGlobals.skins);
    skin->numBones = numBones;
    skin->pBoneInfo = RwMalloc(numBones * sizeof(RpSkinBoneInfo));
    memset(skin->pBoneInfo, 0, numBones * sizeof(RpSkinBoneInfo));
    if (atomic) {
        skin->pGeometry = atomic->geometry;
        skin->totalVertices = RpGeometryGetNumVertices(skin->pGeometry);
    } else {
        skin->pGeometry = NULL;
        skin->totalVertices = 0;
    }
    skin->pCurrentSkeleton = NULL;
    for (i = 0; i < numBones; i++) {
        if (matrices) {
            RpSkinBoneInfo *bone = skin->pBoneInfo + i;
            const RwMatrix *matrix = matrices + i;
            COPY_MATRIX(&bone->boneToSkinMat, matrix);
        }
        if (flags)
            skin->pBoneInfo[i].flags = flags[i];
        skin->pBoneInfo[i].boneIndex = i;
        skin->pBoneInfo[i].boneTag = i;
        skin->pBoneInfo[i].pFrame = NULL;
    }
    if (skin->totalVertices > 0) {
        skin->pMatrixIndexMap = RwMalloc(skin->totalVertices * sizeof(RwUInt32));
        memcpy(skin->pMatrixIndexMap, indices, skin->totalVertices * sizeof(RwUInt32));
        skin->pMatrixWeightsMap = RwMalloc(skin->totalVertices * sizeof(RwMatrixWeights));
        memcpy(skin->pMatrixWeightsMap, weights, skin->totalVertices * sizeof(RwMatrixWeights));
    }
    if (atomic) {
        ATOMIC_SKIN(atomic) = skin;
        rpSkinMBInitAtomic(atomic);
    }
    return skin;
}

/* Sample translation and the shortest quaternion arc at an absolute time. */
void RpSkinFrameInterpolate(RpSkinFrame *out, RpSkinFrame *in1, RpSkinFrame *in2, RwReal time)
{
    RwReal dot = VEC_DOT(in1->q.imag, in2->q.imag) + in1->q.real * in2->q.real;
    RwReal from;
    RwBool flip, linear;
    RwReal alpha = (time - in1->time) / (in2->time - in1->time);

    out->t.x = in1->t.x + alpha * (in2->t.x - in1->t.x);
    out->t.y = in1->t.y + alpha * (in2->t.y - in1->t.y);
    out->t.z = in1->t.z + alpha * (in2->t.z - in1->t.z);
    out->time = time;

    flip = dot < 0.0f;
    if (flip) {
        dot = dot < -1.0f ? 1.0f : -dot;
        in2->q.imag.x = -in2->q.imag.x;
        in2->q.imag.y = -in2->q.imag.y;
        in2->q.imag.z = -in2->q.imag.z;
        in2->q.real = -in2->q.real;
    } else {
        dot = dot > 1.0f ? 1.0f : dot;
    }
    from = 1.0f - alpha;
    linear = dot >= SLERP_LINEAR_LIMIT;
    if (!linear) {
        RwReal angle = acosf(dot);
        RwReal invSine = 1.0f / sinf(angle);
        from = sinf(angle * from) * invSine;
        alpha = sinf(angle * alpha) * invSine;
    }
    out->q.imag.x = from * in1->q.imag.x + alpha * in2->q.imag.x;
    out->q.imag.y = from * in1->q.imag.y + alpha * in2->q.imag.y;
    out->q.imag.z = from * in1->q.imag.z + alpha * in2->q.imag.z;
    out->q.real = from * in1->q.real + alpha * in2->q.real;
}

/* Advance the key cursor in time order, wrapping and invoking crossed callbacks. */
RwBool RpSkinSkeletonAddAnimTime(RpSkinSkeleton *skeleton, RwReal time)
{
    RpSkinAnim *anim;
    RwReal duration;
    RwBool looped = FALSE, trigger = FALSE, found;
    RwInt32 i, numBones, bone;
    RpSkinFrame *pose, *prev, *next;

    if (time < 0.0f)
        return RpSkinSkeletonSubAnimTime(skeleton, -time);
    if (time == 0.0f)
        return TRUE;
    anim = skeleton->pCurrentAnim;
    if (!skeleton->pNextFrame) {
        time += skeleton->currentTime;
        startAnimation(skeleton, anim);
        return RpSkinSkeletonSetCurrentAnimTime(skeleton, time);
    }
    trigger |= skeleton->currentTime < skeleton->animCallBackTime &&
               skeleton->currentTime + time >= skeleton->animCallBackTime;
    skeleton->currentTime += time;
    duration = anim->duration;
    if (skeleton->currentTime > duration) {
        while (skeleton->currentTime > duration) {
            skeleton->currentTime -= duration;
            trigger |= skeleton->currentTime >= skeleton->animCallBackTime;
            looped = TRUE;
        }
        time = skeleton->currentTime;
        startAnimation(skeleton, anim);
        skeleton->currentTime = time;
    }

    numBones = skeleton->numBones;
    next = NEXT(skeleton);
    bone = 0;
    do {
        RwReal earliest;
        found = FALSE;
        earliest = skeleton->currentTime;
        for (i = 0; i < numBones; i++) {
            if (next[i].time <= skeleton->currentTime && next[i].time < earliest) {
                earliest = next[i].time;
                bone = i;
                found = TRUE;
            }
        }
        if (found) {
            PREVIOUS(skeleton)[bone] = NEXT(skeleton)[bone];
            NEXT(skeleton)[bone] = *skeleton->pNextFrame;
            skeleton->pNextFrame++;
        }
        pose = POSE(skeleton);
        prev = PREVIOUS(skeleton);
        next = NEXT(skeleton);
    } while (found);

    for (i = 0; i < numBones; i++) {
        if (pose->time != skeleton->currentTime)
            RpSkinFrameInterpolate(pose, prev, next, skeleton->currentTime);
        pose++;
        prev++;
        next++;
    }
    if (trigger && skeleton->pAnimCallBack &&
        !skeleton->pAnimCallBack(skeleton, skeleton->pAnimCallBackData))
        skeleton->pAnimCallBack = NULL;
    if (looped && skeleton->pAnimLoopCallBack &&
        !skeleton->pAnimLoopCallBack(skeleton, skeleton->pAnimLoopCallBackData))
        skeleton->pAnimLoopCallBack = NULL;
    return TRUE;
}

/* Follow the previous-key links when playing in reverse. */
RwBool RpSkinSkeletonSubAnimTime(RpSkinSkeleton *skeleton, RwReal time)
{
    RpSkinAnim *anim;
    RwReal duration;
    RwBool looped = FALSE, trigger = FALSE;
    RwInt32 i, numBones;
    RpSkinFrame *prev, *next, *pose;
    if (time < 0.0f)
        return RpSkinSkeletonAddAnimTime(skeleton, -time);
    trigger |= skeleton->currentTime > skeleton->animCallBackTime &&
               skeleton->currentTime - time <= skeleton->animCallBackTime;
    skeleton->currentTime -= time;
    anim = skeleton->pCurrentAnim;
    duration = anim->duration;
    if (skeleton->currentTime < 0.0f) {
        while (skeleton->currentTime < 0.0f)
            skeleton->currentTime += duration;
        time = skeleton->currentTime;
        startAnimation(skeleton, anim);
        RpSkinSkeletonAddAnimTime(skeleton, time);
        trigger |= skeleton->currentTime < skeleton->animCallBackTime;
        looped = TRUE;
    }
    numBones = skeleton->numBones;
    prev = PREVIOUS(skeleton);
    next = NEXT(skeleton);
    pose = POSE(skeleton);
    for (i = 0; i < numBones; i++) {
        while (skeleton->currentTime < prev->time) {
            *next = *prev;
            *prev = *prev->prevFrame;
        }
        if (pose->time != skeleton->currentTime)
            RpSkinFrameInterpolate(pose, prev, next, skeleton->currentTime);
        pose++;
        prev++;
        next++;
    }
    skeleton->pNextFrame = NULL;
    if (trigger && skeleton->pAnimCallBack &&
        !skeleton->pAnimCallBack(skeleton, skeleton->pAnimCallBackData))
        skeleton->pAnimCallBack = NULL;
    if (looped && skeleton->pAnimLoopCallBack &&
        !skeleton->pAnimLoopCallBack(skeleton, skeleton->pAnimLoopCallBackData))
        skeleton->pAnimLoopCallBack = NULL;
    return TRUE;
}

/* Blend poses using a square-root approximation for the rotation angle. */
void RpSkinFrameBlend(RpSkinFrame *out, RpSkinFrame *in1, RpSkinFrame *in2, RwReal alpha)
{
    RwReal dot = VEC_DOT(in1->q.imag, in2->q.imag) + in1->q.real * in2->q.real;
    RwReal from;
    RwBool flip, linear;

    out->t.x = in1->t.x + alpha * (in2->t.x - in1->t.x);
    out->t.y = in1->t.y + alpha * (in2->t.y - in1->t.y);
    out->t.z = in1->t.z + alpha * (in2->t.z - in1->t.z);

    flip = dot < 0.0f;
    if (flip) {
        dot = dot < -1.0f ? 1.0f : -dot;
        in2->q.imag.x = -in2->q.imag.x;
        in2->q.imag.y = -in2->q.imag.y;
        in2->q.imag.z = -in2->q.imag.z;
        in2->q.real = -in2->q.real;
    } else {
        dot = dot > 1.0f ? 1.0f : dot;
    }
    from = 1.0f - alpha;
    linear = dot >= SLERP_LINEAR_LIMIT;
    if (!linear) {
        RwReal angle = approximateAngle(dot);
        RwReal invSine = 1.0f / sinf(angle);
        from = sinf(angle * from) * invSine;
        alpha = sinf(angle * alpha) * invSine;
    }
    out->q.imag.x = from * in1->q.imag.x + alpha * in2->q.imag.x;
    out->q.imag.y = from * in1->q.imag.y + alpha * in2->q.imag.y;
    out->q.imag.z = from * in1->q.imag.z + alpha * in2->q.imag.z;
    out->q.real = from * in1->q.real + alpha * in2->q.real;
}

/* Combine pose rotations by multiplication and translations by addition. */
RwBool RpSkinSkeletonAddTogether(RpSkinSkeleton *out, RpSkinSkeleton *in1, RpSkinSkeleton *in2)
{
    RwInt32 i, count = out->numBones;
    for (i = 0; i < count; i++) {
        RpSkinFrame *a = &POSE(in1)[i], *b = &POSE(in2)[i];
        RpSkinFrame *dst = &POSE(out)[i];
        QUAT_PRODUCT(dst->q, a->q, b->q);
        dst->t.x = a->t.x + b->t.x;
        dst->t.y = a->t.y + b->t.y;
        dst->t.z = a->t.z + b->t.z;
    }
    return TRUE;
}

/* Build the local bone transform from the conjugate rotation and translation. */
static void SkinAnimFrameToMatrix(RwMatrix *matrix, const RpSkinFrame *frame)
{
    RtQuat q;
    RwV3d square, pair, product;
    q.real = frame->q.real;
    q.imag.x = -frame->q.imag.x;
    q.imag.y = -frame->q.imag.y;
    q.imag.z = -frame->q.imag.z;
    square.x = q.imag.x * q.imag.x;
    square.y = q.imag.y * q.imag.y;
    square.z = q.imag.z * q.imag.z;
    pair.x = q.imag.y * q.imag.z;
    pair.y = q.imag.z * q.imag.x;
    pair.z = q.imag.x * q.imag.y;
    product.x = q.real * q.imag.x;
    product.y = q.real * q.imag.y;
    product.z = q.real * q.imag.z;
    matrix->right.x = 1.0f - 2.0f * (square.y + square.z);
    matrix->right.y = 2.0f * (pair.z + product.z);
    matrix->right.z = 2.0f * (pair.y - product.y);
    matrix->up.x = 2.0f * (pair.z - product.z);
    matrix->up.y = 1.0f - 2.0f * (square.x + square.z);
    matrix->up.z = 2.0f * (pair.x + product.x);
    matrix->at.x = 2.0f * (pair.y + product.y);
    matrix->at.y = 2.0f * (pair.x - product.x);
    matrix->at.z = 1.0f - 2.0f * (square.x + square.y);
    matrix->pos.x = matrix->pos.y = matrix->pos.z = 0.0f;
    RwMatrixUpdate(matrix);
    matrix->flags |= rwMATRIXTYPEORTHONORMAL;
    matrix->flags &= ~rwMATRIXINTERNALIDENTITY;
    matrix->pos.x = frame->t.x;
    matrix->pos.y = frame->t.y;
    matrix->pos.z = frame->t.z;
}

/* Walk the bone hierarchy, using the original VU0 affine products. */
RwBool RpSkinUpdateMatrices(RpSkin *skin)
{
    RwMatrix stack[SKIN_STACK_DEPTH] __attribute__((aligned(16)));
    RwMatrix parent __attribute__((aligned(16)));
    RwMatrix local __attribute__((aligned(16)));
    RwMatrix world __attribute__((aligned(16)));
    RwMatrix *top = stack, *matrices;
    RpSkinBoneInfo *bone;
    RpSkinFrame *pose;
    RwInt32 i;

    if (!skin->pCurrentSkeleton)
        return FALSE;
    pose = POSE(skin->pCurrentSkeleton);
    parent.right.x = parent.up.y = parent.at.z = 1.0f;
    parent.up.x = parent.right.z = parent.right.y = 0.0f;
    parent.at.y = parent.at.x = parent.up.z = 0.0f;
    parent.pos.z = parent.pos.y = parent.pos.x = 0.0f;
    parent.flags = rwMATRIXINTERNALIDENTITY | rwMATRIXTYPEORTHONORMAL;
    bone = skin->pBoneInfo;
    matrices = skin->pCurrentSkeleton->pMatrixArray;
    for (i = 0; i < skin->numBones; i++, bone++) {
        if (bone->flags & SKIN_PUSH) {
            copyMatrix(top, &parent);
            top++;
        }
        SkinAnimFrameToMatrix(&local, &pose[i]);
        SKIN_MULTIPLY(&world, &local, &parent);
        if (bone->pFrame) {
            RwMatrix *m = RwFrameGetMatrix(bone->pFrame);
            m->right.x = world.right.x;
            m->right.y = world.right.y;
            m->right.z = world.right.z;
            m->up.x = world.up.x;
            m->up.y = world.up.y;
            m->up.z = world.up.z;
            m->at.x = world.at.x;
            m->at.y = world.at.y;
            m->at.z = world.at.z;
            m->pos.x = world.pos.x;
            m->pos.y = world.pos.y;
            m->pos.z = world.pos.z;
            RwMatrixUpdate(m);
            RwFrameUpdateObjects(bone->pFrame);
        }
        SKIN_MULTIPLY(&matrices[i], &bone->boneToSkinMat, &world);
        if (bone->flags & SKIN_POP) {
            top--;
            copyMatrix(&parent, top);
        } else {
            copyMatrix(&parent, &world);
        }
    }
    return TRUE;
}

/* Read a standalone animation and restore the links between its keys. */
RpSkinAnim *RpSkinAnimRead(const RwChar *filename)
{
    RwInt32 i;
    RpSkinAnim *anim;
    RwStream *stream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMREAD, filename);
    if (!stream)
        return NULL;
    anim = RwFreeListAlloc(RpSkinAtomicGlobals.animations);
    if (!anim)
        return NULL;
    if (!RwStreamReadInt32(stream, &anim->numFrames, sizeof(RwInt32)) ||
        !RwStreamReadInt32(stream, &anim->flags, sizeof(RwInt32)) ||
        !RwStreamReadReal(stream, &anim->duration, sizeof(RwReal)))
        return NULL;
    anim->pFrames = RwMalloc(anim->numFrames * sizeof(RpSkinFrame));
    if (!anim->pFrames)
        return NULL;
    for (i = 0; i < anim->numFrames; i++) {
        RwInt32 offset;
        if (!RwStreamReadReal(stream, (RwReal *)&anim->pFrames[i], 8 * sizeof(RwReal)) ||
            !RwStreamReadInt32(stream, &offset, sizeof(offset)))
            return NULL;
        anim->pFrames[i].prevFrame = &anim->pFrames[offset / sizeof(RpSkinFrame)];
    }
    RwStreamClose(stream, NULL);
    return anim;
}

/* Write a standalone animation with byte offsets for the previous keys. */
RwBool RpSkinAnimWrite(const RpSkinAnim *anim, const RwChar *filename)
{
    RwInt32 i;
    RwStream *stream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMWRITE, filename);
    if (!stream)
        return FALSE;
    if (!RwStreamWriteInt32(stream, &anim->numFrames, sizeof(RwInt32)) ||
        !RwStreamWriteInt32(stream, &anim->flags, sizeof(RwInt32)) ||
        !RwStreamWriteReal(stream, &anim->duration, sizeof(RwReal)))
        return FALSE;
    for (i = 0; i < anim->numFrames; i++) {
        RwInt32 offset;
        if (!RwStreamWriteReal(stream, (const RwReal *)&anim->pFrames[i], 8 * sizeof(RwReal)))
            return FALSE;
        offset = (RwUInt8 *)anim->pFrames[i].prevFrame - (RwUInt8 *)anim->pFrames;
        if (!RwStreamWriteInt32(stream, &offset, sizeof(offset)))
            return FALSE;
    }
    RwStreamClose(stream, NULL);
    return TRUE;
}

/* Load the payload of a skin animation chunk. */
RpSkinAnim *RpSkinAnimStreamRead(RwStream *stream)
{
    RwInt32 i;
    RpSkinAnim *anim;
    anim = RwFreeListAlloc(RpSkinAtomicGlobals.animations);
    if (!anim)
        return NULL;
    if (!RwStreamReadInt32(stream, &anim->numFrames, sizeof(RwInt32)) ||
        !RwStreamReadInt32(stream, &anim->flags, sizeof(RwInt32)) ||
        !RwStreamReadReal(stream, &anim->duration, sizeof(RwReal)))
        return NULL;
    anim->pFrames = RwMalloc(anim->numFrames * sizeof(RpSkinFrame));
    if (!anim->pFrames)
        return NULL;
    for (i = 0; i < anim->numFrames; i++) {
        RwInt32 offset;
        if (!RwStreamReadReal(stream, (RwReal *)&anim->pFrames[i], 8 * sizeof(RwReal)) ||
            !RwStreamReadInt32(stream, &offset, sizeof(offset)))
            return NULL;
        anim->pFrames[i].prevFrame = &anim->pFrames[offset / sizeof(RpSkinFrame)];
    }
    return anim;
}

/* Express every key relative to the pose sampled at the reference time. */
RwBool RpSkinAnimMakeDelta(RpSkinAnim *anim, RwInt32 numBones, RwReal time)
{
    RpSkinSkeleton *skeleton;
    RpSkinFrame *base, *first;
    RtQuat inverse;
    RwInt32 i;

    if (!anim)
        return FALSE;
    skeleton = numBones > 0 ? allocateSkeleton(numBones) : NULL;
    if (!skeleton)
        return FALSE;
    startAnimation(skeleton, anim);
    RpSkinSkeletonAddAnimTime(skeleton, time - skeleton->currentTime);
    base = POSE(skeleton);
    first = anim->pFrames;
    for (i = 0; i < numBones; i++, base++) {
        RpSkinFrame *key = &first[i];
        RwReal norm = base->q.real * base->q.real + VEC_DOT(base->q.imag, base->q.imag);
        if (norm > 0.0f) {
            norm = 1.0f / norm;
            inverse.real = base->q.real * norm;
            VEC_SCALE(inverse.imag, base->q.imag, -norm);
        }
        for (;;) {
            RpSkinFrame *next;
            RtQuat rotation = key->q;
            QUAT_PRODUCT(key->q, inverse, rotation);
            key->t.x -= base->t.x;
            key->t.y -= base->t.y;
            key->t.z -= base->t.z;
            if (key->time == anim->duration)
                break;
            next = key;
            while (next->prevFrame != key)
                next++;
            key = next;
        }
    }
    freeSkeleton(skeleton);
    return TRUE;
}

/* Restore the skin on an atomic and initialize its platform data. */
static RwStream *SkinRead(RwStream *stream, RwInt32 length, void *object,
                          RwInt32 offset, RwInt32 size)
{
    RpAtomic *atomic = object;
    RpSkin *skin = RwFreeListAlloc(RpSkinAtomicGlobals.skins);
    if (skin) {
        RwInt32 i;
        RpSkinBoneInfo *bone;
        if (!RwStreamReadInt32(stream, &skin->numBones, sizeof(RwInt32)))
            return NULL;
        if (!RwStreamReadInt32(stream, &skin->totalVertices, sizeof(RwInt32)))
            return NULL;
        skin->pMatrixIndexMap = RwMalloc(skin->totalVertices * sizeof(RwUInt32));
        if (!RwStreamReadInt32(stream, (RwInt32 *)skin->pMatrixIndexMap,
                               skin->totalVertices * sizeof(RwUInt32)))
            return NULL;
        skin->pMatrixWeightsMap = RwMalloc(skin->totalVertices * sizeof(RwMatrixWeights));
        if (!RwStreamReadReal(stream, (RwReal *)skin->pMatrixWeightsMap,
                              skin->totalVertices * sizeof(RwMatrixWeights)))
            return NULL;
        skin->pBoneInfo = RwMalloc(skin->numBones * sizeof(RpSkinBoneInfo));
        bone = skin->pBoneInfo;
        for (i = 0; i < skin->numBones; i++, bone++) {
            if (!RwStreamReadInt32(stream, &bone->boneTag, sizeof(RwInt32)))
                return NULL;
            if (!RwStreamReadInt32(stream, &bone->boneIndex, sizeof(RwInt32)))
                return NULL;
            if (!RwStreamReadInt32(stream, &bone->flags, sizeof(RwInt32)))
                return NULL;
            if (!RwStreamReadReal(stream, (RwReal *)&bone->boneToSkinMat, sizeof(RwMatrix)))
                return NULL;
            bone->pFrame = NULL;
        }
        skin->pGeometry = atomic->geometry;
    }
    ATOMIC_SKIN(atomic) = skin;
    rpSkinMBInitAtomic(atomic);
    return stream;
}

/* Release a skin and any vertex data no longer shared by its geometry. */
RpSkin *RpSkinDestroy(RpSkin *skin)
{
    if (skin) {
        if (skin->pGeometry && skin->totalVertices > 0 && skin->pGeometry->refCount <= 1) {
            if (skin->pMatrixIndexMap) {
                RwFree(skin->pMatrixIndexMap);
                skin->pMatrixIndexMap = NULL;
            }
            if (skin->pMatrixWeightsMap) {
                RwFree(skin->pMatrixWeightsMap);
                skin->pMatrixWeightsMap = NULL;
            }
            if (skin->pPlatformData) {
                RwFree(skin->pPlatformData);
                skin->pPlatformData = NULL;
            }
        }
        if (skin->pBoneInfo) {
            RwFree(skin->pBoneInfo);
            skin->pBoneInfo = NULL;
        }
        RwFreeListFree(RpSkinAtomicGlobals.skins, skin);
        skin = NULL;
    }
    return skin;
}

/* Look up the skin in the atomic's plugin data. */
RpSkin *RpSkinAtomicGetSkin(RpAtomic *atomic)
{
    return ATOMIC_SKIN(atomic);
}

/* Start playback with the first two sets of bone keys. */
RwBool RpSkinSetCurrentAnim(RpSkin *skin, RpSkinAnim *anim)
{
    RwInt32 i;
    RpSkinFrame *frames;

    if (!skin || !skin->pCurrentSkeleton)
        return FALSE;
    skin->pCurrentSkeleton->pCurrentAnim = anim;
    skin->pCurrentSkeleton->currentTime = 0.0f;
    frames = anim->pFrames;
    for (i = 0; i < skin->numBones; i++) {
        POSE(skin->pCurrentSkeleton)[i] = frames[i];
        PREVIOUS(skin->pCurrentSkeleton)[i] = frames[i];
        NEXT(skin->pCurrentSkeleton)[i] = frames[i + skin->numBones];
    }
    skin->pCurrentSkeleton->pNextFrame = frames + 2 * skin->numBones;
    RpSkinUpdateMatrices(skin);
    return TRUE;
}

/* Seek by the difference from the current time. */
RwBool RpSkinSetCurrentAnimTime(RpSkin *skin, RwReal time)
{
    RpSkinAddAnimTime(skin, time - skin->pCurrentSkeleton->currentTime);
    return TRUE;
}

/* Advance playback and refresh the skin matrices on success. */
RwBool RpSkinAddAnimTime(RpSkin *skin, RwReal time)
{
    RwBool result = RpSkinSkeletonAddAnimTime(skin->pCurrentSkeleton, time);
    if (result)
        RpSkinUpdateMatrices(skin);
    return result;
}

/* Rewind playback and refresh the skin matrices on success. */
RwBool RpSkinSubAnimTime(RpSkin *skin, RwReal time)
{
    RwBool result = RpSkinSkeletonSubAnimTime(skin->pCurrentSkeleton, time);
    if (result)
        RpSkinUpdateMatrices(skin);
    return result;
}

/* Allocate the pose and its two key arrays, plus aligned bone matrices. */
RpSkinSkeleton *RpSkeletonCreate(RwInt32 numBones)
{
    if (numBones <= 0)
        return NULL;
    return allocateSkeleton(numBones);
}

/* Free both allocations and return the cleared handle. */
RwBool RpSkeletonDestroy(RpSkinSkeleton *skeleton)
{
    return (RwBool)freeSkeleton(skeleton);
}

/* Create a skeleton with one matrix for each bone in the skin. */
RpSkinSkeleton *RpSkinSkeletonCreate(RpSkin *skin)
{
    if (!skin)
        return NULL;
    return RpSkeletonCreate(skin->numBones);
}

/* Release the current skeleton. The caller clears the skin's reference. */
RpSkinSkeleton *RpSkinSkeletonDestroy(RpSkin *skin)
{
    if (!skin)
        return NULL;
    return freeSkeleton(RpSkinGetSkeleton(skin));
}

/* Select a skeleton and rebuild the skin matrices. */
RwBool RpSkinSetSkeleton(RpSkin *skin, RpSkinSkeleton *skeleton)
{
    if (!skin)
        return FALSE;
    skin->pCurrentSkeleton = skeleton;
    RpSkinUpdateMatrices(skin);
    return TRUE;
}

/* Return the selected skeleton, if any. */
RpSkinSkeleton *RpSkinGetSkeleton(RpSkin *skin)
{
    return skin ? skin->pCurrentSkeleton : NULL;
}

/* Initialize the skeleton's pose, bounding keys and animation cursor. */
RwBool RpSkinSkeletonSetCurrentAnim(RpSkinSkeleton *skeleton, RpSkinAnim *anim)
{
    startAnimation(skeleton, anim);
    return TRUE;
}

/* Seek the animation relative to the skeleton's present time. */
RwBool RpSkinSkeletonSetCurrentAnimTime(RpSkinSkeleton *skeleton, RwReal time)
{
    RpSkinSkeletonAddAnimTime(skeleton, time - skeleton->currentTime);
    return TRUE;
}

/* Schedule a callback at a particular playback time. */
RpSkinSkeleton *RpSkinSkeletonSetAnimCallBack(RpSkinSkeleton *skeleton,
    RpSkinSkeletonCallBack callback, RwReal time, void *data)
{
    skeleton->pAnimCallBack = callback;
    skeleton->animCallBackTime = time;
    skeleton->pAnimCallBackData = data;
    return skeleton;
}

/* Set the callback for crossing an animation boundary. */
RpSkinSkeleton *RpSkinSkeletonSetAnimLoopCallBack(RpSkinSkeleton *skeleton,
    RpSkinSkeletonCallBack callback, void *data)
{
    skeleton->pAnimLoopCallBack = callback;
    skeleton->pAnimLoopCallBackData = data;
    return skeleton;
}

/* Return the base allocation for the aligned matrix array. */
void *RpSkinSkeletonGetMatrixArrayUnaligned(RpSkinSkeleton *skeleton)
{
    return skeleton ? skeleton->pMatrixArrayUnaligned : NULL;
}

/* Associate a scene frame with the indexed bone. */
RwBool RpSkinAttachFrameToBone(RpSkin *skin, RwInt32 boneIndex, RwFrame *frame)
{
    if (boneIndex >= skin->numBones)
        return FALSE;
    skin->pBoneInfo[boneIndex].pFrame = frame;
    return TRUE;
}

/* Find the first bone with the requested tag. */
RwInt32 RpSkinBoneTagToBoneIndex(RpSkin *skin, RwInt32 tag)
{
    RwInt32 i;
    for (i = 0; i < skin->numBones; i++)
        if (skin->pBoneInfo[i].boneTag == tag)
            return i;
    return -1;
}

/* Allocate the animation header and key frames. */
RpSkinAnim *RpSkinAnimCreate(RwInt32 numFrames, RwInt32 flags, RwReal duration)
{
    RpSkinAnim *anim = RwFreeListAlloc(RpSkinAtomicGlobals.animations);
    anim->duration = duration;
    anim->flags = flags;
    anim->numFrames = numFrames;
    anim->pFrames = RwMalloc(numFrames * sizeof(RpSkinFrame));
    return anim;
}

/* Release the keys and return the animation header to its free list. */
RwBool RpSkinAnimDestroy(RpSkinAnim *anim)
{
    if (anim) {
        if (anim->pFrames) {
            RwFree(anim->pFrames);
            anim->pFrames = NULL;
        }
        RwFreeListFree(RpSkinAtomicGlobals.animations, anim);
        anim = NULL;
    }
    return (RwBool)anim;
}

/* Write a versioned animation chunk and its frame links. */
RwBool RpSkinAnimStreamWrite(const RpSkinAnim *anim, RwStream *stream)
{
    RwInt32 i;
    rwStreamWriteVersionedChunkHeader(stream, rwID_SKINANIMATION,
                                      RpSkinAnimStreamGetSize(anim), SKIN_STREAM_VERSION);
    if (!RwStreamWriteInt32(stream, &anim->numFrames, sizeof(RwInt32)) ||
        !RwStreamWriteInt32(stream, &anim->flags, sizeof(RwInt32)) ||
        !RwStreamWriteReal(stream, &anim->duration, sizeof(RwReal)))
        return FALSE;
    for (i = 0; i < anim->numFrames; i++) {
        RwInt32 offset;
        if (!RwStreamWriteReal(stream, (const RwReal *)&anim->pFrames[i], 8 * sizeof(RwReal)))
            return FALSE;
        offset = (RwUInt8 *)anim->pFrames[i].prevFrame - (RwUInt8 *)anim->pFrames;
        if (!RwStreamWriteInt32(stream, &offset, sizeof(offset)))
            return FALSE;
    }
    return TRUE;
}

/* Count the animation header and serialized keys. */
RwInt32 RpSkinAnimStreamGetSize(const RpSkinAnim *anim)
{
    RwInt32 i, size = 2 * sizeof(RwInt32) + sizeof(RwReal);
    for (i = 0; i < anim->numFrames; i++)
        size += sizeof(RpSkinFrame);
    return size;
}

/* Register engine and atomic callbacks for the skin plugin. */
RwBool RpSkinPluginAttach(void)
{
    RwInt32 streamOffset;
    if (RwEngineRegisterPlugin(0, SKIN_PLUGIN_ID, SkinOpen, SkinClose) < 0)
        return FALSE;
    RpSkinAtomicGlobals.offset = RpAtomicRegisterPlugin(sizeof(RpSkin *), SKIN_PLUGIN_ID,
                                                       SkinConstructor, SkinDestructor, SkinCopy);
    streamOffset = RpAtomicRegisterPluginStream(SKIN_PLUGIN_ID, SkinRead, SkinWrite, SkinSize);
    return streamOffset >= 0 && RpSkinAtomicGlobals.offset >= 0;
}

/* The platform pipeline is created when the engine opens. */
RwBool RpSkinInitPipeline(void)
{
    return TRUE;
}

/* Interpolate corresponding bones into the output pose. */
RwBool RpSkinSkeletonBlend(RpSkinSkeleton *out, RpSkinSkeleton *in1,
                           RpSkinSkeleton *in2, RwReal alpha)
{
    RwInt32 i;
    for (i = 0; i < out->numBones; i++)
        RpSkinFrameBlend(&POSE(out)[i], &POSE(in1)[i], &POSE(in2)[i], alpha);
    return TRUE;
}

/* Copy the current pose without changing the playback state. */
RwBool RpSkinSkeletonCopy(RpSkinSkeleton *out, const RpSkinSkeleton *in)
{
    memcpy(POSE(out), POSE(in), out->numBones * sizeof(RpSkinFrame));
    return TRUE;
}

/* Serialize the vertex maps and bind matrices attached to an atomic. */
static RwStream *SkinWrite(RwStream *stream, RwInt32 length, const void *object,
                           RwInt32 offset, RwInt32 size)
{
    RpSkin *skin = ATOMIC_SKIN(object);
    if (skin) {
        RwInt32 i;
        RpSkinBoneInfo *bone;
        if (!RwStreamWriteInt32(stream, &skin->numBones, sizeof(RwInt32)))
            return NULL;
        if (!RwStreamWriteInt32(stream, &skin->totalVertices, sizeof(RwInt32)))
            return NULL;
        if (!RwStreamWriteInt32(stream, (RwInt32 *)skin->pMatrixIndexMap,
                                skin->totalVertices * sizeof(RwUInt32)))
            return NULL;
        if (!RwStreamWriteReal(stream, (RwReal *)skin->pMatrixWeightsMap,
                               skin->totalVertices * sizeof(RwMatrixWeights)))
            return NULL;
        bone = skin->pBoneInfo;
        for (i = 0; i < skin->numBones; i++, bone++) {
            if (!RwStreamWriteInt32(stream, &bone->boneTag, sizeof(RwInt32)))
                return NULL;
            if (!RwStreamWriteInt32(stream, &bone->boneIndex, sizeof(RwInt32)))
                return NULL;
            if (!RwStreamWriteInt32(stream, &bone->flags, sizeof(RwInt32)))
                return NULL;
            if (!RwStreamWriteReal(stream, (RwReal *)&bone->boneToSkinMat, sizeof(RwMatrix)))
                return NULL;
        }
    }
    return stream;
}

/* Count the stored fields, omitting runtime pointers and padding. */
static RwInt32 SkinSize(const void *object, RwInt32 offset, RwInt32 size)
{
    RpSkin *skin = ATOMIC_SKIN(object);
    RwInt32 bytes = 0;
    if (skin) {
        bytes = 2 * sizeof(RwInt32);
        bytes += skin->totalVertices * sizeof(RwMatrixWeights);
        bytes += skin->totalVertices * sizeof(RwUInt32);
        bytes += skin->numBones * (3 * sizeof(RwInt32) + sizeof(RwMatrix));
    }
    return bytes;
}

/* Remove the atomic's skin when the atomic is destroyed. */
static void *SkinDestructor(void *object, RwInt32 offset, RwInt32 size)
{
    RpSkin *skin = ATOMIC_SKIN(object);
    skin = RpSkinDestroy(skin);
    ATOMIC_SKIN(object) = skin;
    return object;
}

/* Give a cloned atomic separate bone records and the same instance pipeline. */
static void *SkinCopy(void *dst, const void *src, RwInt32 offset, RwInt32 size)
{
    RpSkin *original = ATOMIC_SKIN(src);
    if (original) {
        RwInt32 i;
        RxPipeline *pipeline;
        RpSkin *copy = RwFreeListAlloc(RpSkinAtomicGlobals.skins);
        ATOMIC_SKIN(dst) = copy;
        *copy = *original;
        copy->pBoneInfo = RwMalloc(copy->numBones * sizeof(RpSkinBoneInfo));
        memcpy(copy->pBoneInfo, original->pBoneInfo, copy->numBones * sizeof(RpSkinBoneInfo));
        for (i = 0; i < copy->numBones; i++)
            copy->pBoneInfo[i].pFrame = NULL;
        copy->pCurrentSkeleton = NULL;
        RpAtomicGetInstancePipeline(src, &pipeline);
        RpAtomicSetInstancePipeline(dst, pipeline);
    } else {
        ATOMIC_SKIN(dst) = NULL;
    }
    return dst;
}

/* Start an atomic with no skin. */
static void *SkinConstructor(void *object, RwInt32 offset, RwInt32 size)
{
    ATOMIC_SKIN(object) = NULL;
    return object;
}

/* Release the rendering pipelines and plugin free lists. */
static void *SkinClose(void *instance, RwInt32 offset, RwInt32 size)
{
    rpSkinMBPipelineDestroy();
    if (RpSkinAtomicGlobals.animations) {
        RwFreeListDestroy(RpSkinAtomicGlobals.animations);
        RpSkinAtomicGlobals.animations = NULL;
    }
    if (RpSkinAtomicGlobals.skins) {
        RwFreeListDestroy(RpSkinAtomicGlobals.skins);
        RpSkinAtomicGlobals.skins = NULL;
    }
    return instance;
}

/* Initialize the platform plugin and allocate both header pools. */
static void *SkinOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    if (!rpSkinMBPluginAttach())
        instance = NULL;
    else {
        RpSkinAtomicGlobals.skins = RwFreeListCreate(sizeof(RpSkin), SKIN_BLOCK_SIZE, 0);
        if (!RpSkinAtomicGlobals.skins)
            instance = NULL;
        else {
            RpSkinAtomicGlobals.animations = RwFreeListCreate(sizeof(RpSkinAnim), SKIN_BLOCK_SIZE, 0);
            if (!RpSkinAtomicGlobals.animations) {
                RwFreeListDestroy(RpSkinAtomicGlobals.skins);
                RpSkinAtomicGlobals.skins = NULL;
                instance = NULL;
            }
        }
    }
    return instance;
}
