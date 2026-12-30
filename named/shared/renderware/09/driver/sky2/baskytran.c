#include "rwprivate.h"

/* VU0 assembly multiplies the affine matrices, preserving the fourth
 * word of each output row (flags and padding). */
void matrixASMMult(RwMatrix *out, const RwMatrix *a, const RwMatrix *b)
{
    asm(
        "lqc2 $vf1,0(%1)\n\t"
        "lqc2 $vf2,16(%1)\n\t"
        "lqc2 $vf3,32(%1)\n\t"
        "lqc2 $vf4,48(%1)\n\t"
        "lqc2 $vf5,0(%2)\n\t"
        "lqc2 $vf6,16(%2)\n\t"
        "lqc2 $vf7,32(%2)\n\t"
        "lqc2 $vf8,48(%2)\n\t"
        "vmulax.xyz ACC,$vf5,$vf1x\n\t"
        "vmadday.xyz ACC,$vf6,$vf1y\n\t"
        "vmaddz.xyz $vf9,$vf7,$vf1z\n\t"
        "vmulax.xyz ACC,$vf5,$vf2x\n\t"
        "vmadday.xyz ACC,$vf6,$vf2y\n\t"
        "vmaddz.xyz $vf10,$vf7,$vf2z\n\t"
        "vmulax.xyz ACC,$vf5,$vf3x\n\t"
        "vmadday.xyz ACC,$vf6,$vf3y\n\t"
        "vmaddz.xyz $vf11,$vf7,$vf3z\n\t"
        "vmulax.xyz ACC,$vf5,$vf4x\n\t"
        "vmadday.xyz ACC,$vf6,$vf4y\n\t"
        "vmaddaz.xyz ACC,$vf7,$vf4z\n\t"
        "vmaddw.xyz $vf12,$vf8,$vf0w\n\t"
        "qmfc2 $2,$vf9\n\t"
        "qmfc2 $3,$vf10\n\t"
        "qmfc2 $24,$vf11\n\t"
        "qmfc2 $25,$vf12\n\t"
        "sd $2,0(%0)\n\t"
        "sd $3,16(%0)\n\t"
        "sd $24,32(%0)\n\t"
        "sd $25,48(%0)\n\t"
        "pcpyud $2,$2,$2\n\t"
        "pcpyud $3,$3,$3\n\t"
        "pcpyud $24,$24,$24\n\t"
        "pcpyud $25,$25,$25\n\t"
        "sw $2,8(%0)\n\t"
        "sw $3,24(%0)\n\t"
        "sw $24,40(%0)\n\t"
        "sw $25,56(%0)"
        : : "r"(out), "r"(a), "r"(b) : "$2","$3","$24","$25","memory");
}

#define LOAD_AXES \
        ".set push\n\t.set noreorder\n\t" \
        "lqc2 $vf1,0(%3)\n\t" \
        "lqc2 $vf2,16(%3)\n\t" \
        "lqc2 $vf3,32(%3)\n\t"

#define LOAD_XYZ(x,y,z) \
        "lwu " x ",0(%1)\n\t" \
        "lwu " y ",4(%1)\n\t" \
        "lwu " z ",8(%1)\n\t"

#define PACK_XYZ(x,y,z) \
        "dsll32 " y "," y ",0\n\t" \
        "or " y "," y "," x "\n\t" \
        "pcpyld " z "," z "," y "\n\t" \
        "qmtc2 " z ",$vf5\n\t"

#define BEGIN_TRANSFORM \
        "1: blez %2,2f\n\t" \
        "addi %1,%1,12\n\t" \
        "vmulax.xyz ACC,$vf1,$vf5x\n\t" \
        "vmadday.xyz ACC,$vf2,$vf5y\n\t"

#define STORE_AND_ADVANCE \
        "qmfc2 $25,$vf6\n\t" \
        "dsrl32 $2,$25,0\n\t" \
        "pcpyud $3,$25,$25\n\t" \
        "sw $25,0(%0)\n\t" \
        "sw $2,4(%0)\n\t" \
        "sw $3,8(%0)\n\t" \
        "b 1b\n\t" \
        "addi %0,%0,12\n\t" \
        "2: .set pop"

/* VU0 assembly transforms packed points with translation, reading one ahead. */
RwV3d *vectorASMMultPoint(RwV3d *out, const RwV3d *in, RwInt32 count, const RwMatrix *matrix)
{
    asm(LOAD_AXES
        "lqc2 $vf4,48(%3)\n\t"
        LOAD_XYZ("$13","$11","$12")
        PACK_XYZ("$13","$11","$12")
        BEGIN_TRANSFORM
        "vmaddaz.xyz ACC,$vf3,$vf5z\n\t"
        "vmaddw.xyz $vf6,$vf4,$vf0w\n\t"
        LOAD_XYZ("$13","$11","$12")
        "addi %2,%2,-1\n\t"
        PACK_XYZ("$13","$11","$12")
        STORE_AND_ADVANCE
        : "+r"(out), "+r"(in), "+r"(count) : "r"(matrix)
        : "$2","$3","$11","$12","$13","$25","memory");
    return out;
}

/* VU0 assembly transforms directions using only the three basis vectors. */
RwV3d *vectorASMMultVector(RwV3d *out, const RwV3d *in, RwInt32 count, const RwMatrix *matrix)
{
    asm(LOAD_AXES
        LOAD_XYZ("$24","$14","$15")
        PACK_XYZ("$24","$14","$15")
        BEGIN_TRANSFORM
        "vmaddz.xyz $vf6,$vf3,$vf5z\n\t"
        LOAD_XYZ("$24","$14","$15")
        "addi %2,%2,-1\n\t"
        PACK_XYZ("$24","$14","$15")
        STORE_AND_ADVANCE
        : "+r"(out), "+r"(in), "+r"(count) : "r"(matrix)
        : "$2","$3","$14","$15","$24","$25","memory");
    return out;
}
