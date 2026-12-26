// The game's own functions for vector unit 0, which the compiler puts into the code of their callers
//
// The debug info has their lines and parameters, but not their names: the names are ours. tools/inline_asm.py compares each of them with every place where
// the original has it. The programs that vcallms starts are in .vutext of the executable (NOTES.md, "Vector units").

#ifndef DISP_INLINE_H
#define DISP_INLINE_H

/*
================
kkInitVector

v0 = (0, 0, 0, 1)
================
*/
static inline void kkInitVector(sceVu0FVECTOR v0)    // our name
{
    __asm__(
            "sqc2 $vf0, 0(%0)\n"
            : : "r"(v0));
}

/*
================
kkCopyVector

v0 = v1
================
*/
static inline void kkCopyVector(sceVu0FVECTOR v0, sceVu0FVECTOR v1)    // our name
{
    __asm__(
            "lq $6, 0(%1)\n"
            "sq $6, 0(%0)\n"
            : : "r"(v0), "r"(v1) : "$6");
}

/*
================
kkAddVector

v0 += v1
================
*/
static inline void kkAddVector(sceVu0FVECTOR v0, sceVu0FVECTOR v1)    // our name
{
    __asm__(
            "lqc2 $vf4, 0(%0)\n"
            "lqc2 $vf5, 0(%1)\n"
            "vadd.xyzw $vf6, $vf4, $vf5\n"
            "sqc2 $vf6, 0(%0)\n"
            : : "r"(v0), "r"(v1));
}

/*
================
kkNormalVector

v0 = the normal, of length 1, of the triangle v1, v2, v3
================
*/
static inline void kkNormalVector(sceVu0FVECTOR v0, sceVu0FVECTOR v1, sceVu0FVECTOR v2, sceVu0FVECTOR v3)    // our name
{
    __asm__(
            "lqc2 $vf3, 0(%1)\n"
            "lqc2 $vf4, 0(%2)\n"
            "lqc2 $vf5, 0(%3)\n"
            "vsub.xyzw $vf6, $vf3, $vf4\n"
            "vsub.xyzw $vf7, $vf5, $vf3\n"
            "vopmula.xyz ACC, $vf6, $vf7\n"
            "vopmsub.xyz $vf8, $vf7, $vf6\n"
            "vmr32.xyzw $vf2, $vf8\n"
            "vmr32.xyzw $vf3, $vf2\n"
            "vmula.x ACC, $vf8, $vf8\n"
            "vmadda.x ACC, $vf2, $vf2\n"
            "vmadd.x $vf4, $vf3, $vf3\n"
            "vrsqrt Q, $vf0w, $vf4x\n"
            "vwaitq\n"
            "vmulq.xyz $vf8, $vf8, Q\n"
            "sqc2 $vf8, 0(%0)\n"
            : : "r"(v0), "r"(v1), "r"(v2), "r"(v3));
}

/*
================
kkNormalize

Give v0 the length 1
================
*/
static inline void kkNormalize(sceVu0FVECTOR v0)    // our name
{
    __asm__(
            "lqc2 $vf4, 0(%0)\n"
            "vmul.xyz $vf5, $vf4, $vf4\n"
            "vaddy.x $vf5, $vf5, $vf5y\n"
            "vaddz.x $vf5, $vf5, $vf5z\n"
            "vrsqrt Q, $vf0w, $vf5x\n"
            "vwaitq\n"
            "vmulq.xyz $vf4, $vf4, Q\n"
            "sqc2 $vf4, 0(%0)\n"
            : : "r"(v0));
}

/*
================
kkCopyMatrix

m0 = m1
================
*/
static inline void kkCopyMatrix(sceVu0FMATRIX m0, sceVu0FMATRIX m1)    // our name
{
    __asm__(
            "lq $6, 0(%1)\n"
            "sq $6, 0(%0)\n"
            "lq $6, 0x10(%1)\n"
            "sq $6, 0x10(%0)\n"
            "lq $6, 0x20(%1)\n"
            "sq $6, 0x20(%0)\n"
            "lq $6, 0x30(%1)\n"
            "sq $6, 0x30(%0)\n"
            : : "r"(m0), "r"(m1) : "$6");
}

/*
================
kkFillMatrix

Each row of m0 = v0
================
*/
static inline void kkFillMatrix(sceVu0FMATRIX m0, sceVu0FVECTOR v0)    // our name
{
    __asm__(
            "lq $6, 0(%1)\n"
            "sq $6, 0(%0)\n"
            "sq $6, 0x10(%0)\n"
            "sq $6, 0x20(%0)\n"
            "sq $6, 0x30(%0)\n"
            : : "r"(m0), "r"(v0) : "$6");
}

/*
================
kkScaleMatrixVector

m0 = the matrix that scales by v0
================
*/
static inline void kkScaleMatrixVector(sceVu0FMATRIX m0, sceVu0FVECTOR v0)    // our name
{
    __asm__(
            "lqc2 $vf1, 0(%1)\n"
            "vmove.xyzw $vf8, $vf0\n"
            "vsub.xyzw $vf5, $vf0, $vf0\n"
            "vsub.xyzw $vf6, $vf0, $vf0\n"
            "vsub.xyzw $vf7, $vf0, $vf0\n"
            "vmove.x $vf5, $vf1\n"
            "vmove.y $vf6, $vf1\n"
            "vmove.z $vf7, $vf1\n"
            "sqc2 $vf5, 0(%0)\n"
            "sqc2 $vf6, 0x10(%0)\n"
            "sqc2 $vf7, 0x20(%0)\n"
            "sqc2 $vf8, 0x30(%0)\n"
            : : "r"(m0), "r"(v0));
}

/*
================
kkScaleMatrix

m0 = the matrix that scales by f
================
*/
static inline void kkScaleMatrix(sceVu0FMATRIX m0, float f)    // our name
{
    __asm__(
            "mfc1 $2, %1\n"
            "qmtc2 $2, $vf1\n"
            "vmove.xyzw $vf8, $vf0\n"
            "vsub.xyzw $vf5, $vf0, $vf0\n"
            "vsub.xyzw $vf6, $vf0, $vf0\n"
            "vsub.xyzw $vf7, $vf0, $vf0\n"
            "vaddx.x $vf5, $vf0, $vf1x\n"
            "vaddx.y $vf6, $vf0, $vf1x\n"
            "vaddx.z $vf7, $vf0, $vf1x\n"
            "sqc2 $vf5, 0(%0)\n"
            "sqc2 $vf6, 0x10(%0)\n"
            "sqc2 $vf7, 0x20(%0)\n"
            "sqc2 $vf8, 0x30(%0)\n"
            : : "r"(m0), "f"(f) : "$2");
}

/*
================
kkMulMatrix

m0 = m1 * m2
================
*/
static inline void kkMulMatrix(sceVu0FMATRIX m0, sceVu0FMATRIX m1, sceVu0FMATRIX m2)    // our name
{
    __asm__(
            "lqc2 $vf1, 0(%1)\n"
            "lqc2 $vf2, 0x10(%1)\n"
            "lqc2 $vf3, 0x20(%1)\n"
            "lqc2 $vf4, 0x30(%1)\n"
            "lqc2 $vf5, 0(%2)\n"
            "lqc2 $vf6, 0x10(%2)\n"
            "lqc2 $vf7, 0x20(%2)\n"
            "lqc2 $vf8, 0x30(%2)\n"
            "vmulax.xyzw ACC, $vf1, $vf5x\n"
            "vmadday.xyzw ACC, $vf2, $vf5y\n"
            "vmaddaz.xyzw ACC, $vf3, $vf5z\n"
            "vmaddw.xyzw $vf9, $vf4, $vf5w\n"
            "vmulax.xyzw ACC, $vf1, $vf6x\n"
            "vmadday.xyzw ACC, $vf2, $vf6y\n"
            "vmaddaz.xyzw ACC, $vf3, $vf6z\n"
            "vmaddw.xyzw $vf10, $vf4, $vf6w\n"
            "vmulax.xyzw ACC, $vf1, $vf7x\n"
            "vmadday.xyzw ACC, $vf2, $vf7y\n"
            "vmaddaz.xyzw ACC, $vf3, $vf7z\n"
            "vmaddw.xyzw $vf11, $vf4, $vf7w\n"
            "vmulax.xyzw ACC, $vf1, $vf8x\n"
            "vmadday.xyzw ACC, $vf2, $vf8y\n"
            "vmaddaz.xyzw ACC, $vf3, $vf8z\n"
            "vmaddw.xyzw $vf12, $vf4, $vf8w\n"
            "sqc2 $vf9, 0(%0)\n"
            "sqc2 $vf10, 0x10(%0)\n"
            "sqc2 $vf11, 0x20(%0)\n"
            "sqc2 $vf12, 0x30(%0)\n"
            : : "r"(m0), "r"(m1), "r"(m2));
}

/*
================
kkVu0MulMatrix

m0 = m1 * m2, by the program of vector unit 0
================
*/
static inline void kkVu0MulMatrix(sceVu0FMATRIX m0, sceVu0FMATRIX m1, sceVu0FMATRIX m2)    // our name
{
    __asm__(
            "lqc2 $vf1, 0(%1)\n"
            "lqc2 $vf2, 0x10(%1)\n"
            "lqc2 $vf3, 0x20(%1)\n"
            "lqc2 $vf4, 0x30(%1)\n"
            "lqc2 $vf5, 0(%2)\n"
            "lqc2 $vf6, 0x10(%2)\n"
            "lqc2 $vf7, 0x20(%2)\n"
            "lqc2 $vf8, 0x30(%2)\n"
            "vcallms 0x478\n"
            "vnop\n"
            "sqc2 $vf9, 0(%0)\n"
            "sqc2 $vf10, 0x10(%0)\n"
            "sqc2 $vf11, 0x20(%0)\n"
            "sqc2 $vf12, 0x30(%0)\n"
            : : "r"(m0), "r"(m1), "r"(m2));
}

/*
================
kkVu0MulMatrix3

m0 = m1 * m2 * m3, by the program of vector unit 0
================
*/
static inline void kkVu0MulMatrix3(sceVu0FMATRIX m0, sceVu0FMATRIX m1, sceVu0FMATRIX m2, sceVu0FMATRIX m3)    // our name
{
    __asm__(
            "lqc2 $vf1, 0(%1)\n"
            "lqc2 $vf2, 0x10(%1)\n"
            "lqc2 $vf3, 0x20(%1)\n"
            "lqc2 $vf4, 0x30(%1)\n"
            "lqc2 $vf5, 0(%2)\n"
            "lqc2 $vf6, 0x10(%2)\n"
            "lqc2 $vf7, 0x20(%2)\n"
            "lqc2 $vf8, 0x30(%2)\n"
            "lqc2 $vf9, 0(%3)\n"
            "lqc2 $vf10, 0x10(%3)\n"
            "lqc2 $vf11, 0x20(%3)\n"
            "lqc2 $vf12, 0x30(%3)\n"
            "vcallms 0x508\n"
            "vnop\n"
            "sqc2 $vf17, 0(%0)\n"
            "sqc2 $vf18, 0x10(%0)\n"
            "sqc2 $vf19, 0x20(%0)\n"
            "sqc2 $vf20, 0x30(%0)\n"
            : : "r"(m0), "r"(m1), "r"(m2), "r"(m3));
}

/*
================
kkMulTransMatrix

m0 = m1 * m2, moved by v0
================
*/
static inline void kkMulTransMatrix(sceVu0FMATRIX m0, sceVu0FMATRIX m1, sceVu0FMATRIX m2, sceVu0FVECTOR v0)    // our name
{
    __asm__(
            "lqc2 $vf1, 0(%1)\n"
            "lqc2 $vf2, 0x10(%1)\n"
            "lqc2 $vf3, 0x20(%1)\n"
            "lqc2 $vf4, 0x30(%1)\n"
            "lqc2 $vf5, 0(%2)\n"
            "lqc2 $vf6, 0x10(%2)\n"
            "lqc2 $vf7, 0x20(%2)\n"
            "lqc2 $vf8, 0x30(%2)\n"
            "vmulax.xyzw ACC, $vf1, $vf5x\n"
            "vmadday.xyzw ACC, $vf2, $vf5y\n"
            "vmaddaz.xyzw ACC, $vf3, $vf5z\n"
            "vmaddw.xyzw $vf9, $vf4, $vf5w\n"
            "vmulax.xyzw ACC, $vf1, $vf6x\n"
            "vmadday.xyzw ACC, $vf2, $vf6y\n"
            "vmaddaz.xyzw ACC, $vf3, $vf6z\n"
            "vmaddw.xyzw $vf10, $vf4, $vf6w\n"
            "vmulax.xyzw ACC, $vf1, $vf7x\n"
            "vmadday.xyzw ACC, $vf2, $vf7y\n"
            "vmaddaz.xyzw ACC, $vf3, $vf7z\n"
            "vmaddw.xyzw $vf11, $vf4, $vf7w\n"
            "vmulax.xyzw ACC, $vf1, $vf8x\n"
            "vmadday.xyzw ACC, $vf2, $vf8y\n"
            "vmaddaz.xyzw ACC, $vf3, $vf8z\n"
            "vmaddw.xyzw $vf12, $vf4, $vf8w\n"
            "lqc2 $vf13, 0(%3)\n"
            "vadd.xyz $vf12, $vf12, $vf13\n"
            "sqc2 $vf9, 0(%0)\n"
            "sqc2 $vf10, 0x10(%0)\n"
            "sqc2 $vf11, 0x20(%0)\n"
            "sqc2 $vf12, 0x30(%0)\n"
            : : "r"(m0), "r"(m1), "r"(m2), "r"(v0));
}

/*
================
kkTransMatrix

Move m0 by v0
================
*/
static inline void kkTransMatrix(sceVu0FMATRIX m0, sceVu0FVECTOR v0)    // our name
{
    __asm__(
            "lqc2 $vf1, 0x30(%0)\n"
            "lqc2 $vf2, 0(%1)\n"
            "vadd.xyz $vf1, $vf1, $vf2\n"
            "sqc2 $vf1, 0x30(%0)\n"
            : : "r"(m0), "r"(v0));
}

/*
================
kkApplyMatrix

v0 = m0 * v1
================
*/
static inline void kkApplyMatrix(sceVu0FVECTOR v0, sceVu0FMATRIX m0, sceVu0FVECTOR v1)    // our name
{
    __asm__(
            "lqc2 $vf1, 0(%1)\n"
            "lqc2 $vf2, 0x10(%1)\n"
            "lqc2 $vf3, 0x20(%1)\n"
            "lqc2 $vf4, 0x30(%1)\n"
            "lqc2 $vf5, 0(%2)\n"
            "vmulax.xyzw ACC, $vf1, $vf5x\n"
            "vmadday.xyzw ACC, $vf2, $vf5y\n"
            "vmaddaz.xyzw ACC, $vf3, $vf5z\n"
            "vmaddw.xyzw $vf6, $vf4, $vf5w\n"
            "sqc2 $vf6, 0(%0)\n"
            : : "r"(v0), "r"(m0), "r"(v1));
}

/*
================
kkScaleVector

v0 *= t
================
*/
static inline void kkScaleVector(sceVu0FVECTOR v0, float t)    // our name
{
    __asm__(
            "lqc2 $vf4, 0(%0)\n"
            "mfc1 $2, %1\n"
            "qmtc2 $2, $vf5\n"
            "vmulx.xyzw $vf6, $vf4, $vf5x\n"
            "sqc2 $vf6, 0(%0)\n"
            : : "r"(v0), "f"(t) : "$2");
}

/*
================
kkInterVector

v0 = v1 * t0 + v2 * t1
================
*/
static inline void kkInterVector(sceVu0FVECTOR v0, sceVu0FVECTOR v1, float t0, sceVu0FVECTOR v2, float t1)    // our name
{
    __asm__(
            "lqc2 $vf1, 0(%1)\n"
            "mfc1 $2, %2\n"
            "qmtc2 $2, $vf2\n"
            "vmulx.xyzw $vf2, $vf1, $vf2x\n"
            "lqc2 $vf3, 0(%3)\n"
            "mfc1 $2, %4\n"
            "qmtc2 $2, $vf4\n"
            "vmulx.xyzw $vf4, $vf3, $vf4x\n"
            "vadd.xyzw $vf5, $vf2, $vf4\n"
            "sqc2 $vf5, 0(%0)\n"
            : : "r"(v0), "r"(v1), "f"(t0), "r"(v2), "f"(t1) : "$2");
}

/*
================
kkFTOI4Vector

v0 = v1 with 4 bits behind the point
================
*/
static inline void kkFTOI4Vector(sceVu0IVECTOR v0, sceVu0FVECTOR v1)    // our name
{
    __asm__(
            "lqc2 $vf5, 0(%1)\n"
            "vftoi4.xyzw $vf6, $vf5\n"
            "sqc2 $vf6, 0(%0)\n"
            : : "r"(v0), "r"(v1));
}

/*
================
kkFTOI0Vector

v0 = v1 without its fractions
================
*/
static inline void kkFTOI0Vector(sceVu0IVECTOR v0, sceVu0FVECTOR v1)    // our name
{
    __asm__(
            "lqc2 $vf5, 0(%1)\n"
            "vftoi0.xyzw $vf6, $vf5\n"
            "sqc2 $vf6, 0(%0)\n"
            : : "r"(v0), "r"(v1));
}

/*
================
kkUnitMatrix

m0 = the matrix that changes nothing
================
*/
static inline void kkUnitMatrix(sceVu0FMATRIX m0)    // our name
{
    __asm__(
            "vsub.xyzw $vf4, $vf0, $vf0\n"
            "vadd.w $vf4, $vf4, $vf0\n"
            "vmr32.xyzw $vf5, $vf4\n"
            "vmr32.xyzw $vf6, $vf5\n"
            "vmr32.xyzw $vf7, $vf6\n"
            "sqc2 $vf4, 0x30(%0)\n"
            "sqc2 $vf5, 0x20(%0)\n"
            "sqc2 $vf6, 0x10(%0)\n"
            "sqc2 $vf7, 0(%0)\n"
            : : "r"(m0));
}

/*
================
kkNormalCorner

n0 to n3 = the normal, of length 1, where the four squares meet whose first corners are v0 to v3
================
*/
static inline void kkNormalCorner(sceVu0FVECTOR v0, sceVu0FVECTOR v1, sceVu0FVECTOR v2, sceVu0FVECTOR v3, sceVu0FVECTOR n0, sceVu0FVECTOR n1,
        sceVu0FVECTOR n2, sceVu0FVECTOR n3)    // our name
{
    __asm__(
            "vmove.xyzw $vf1, $vf0\n"
            "lqc2 $vf3, 0x20(%0)\n"
            "lqc2 $vf4, 0x10(%0)\n"
            "lqc2 $vf5, 0(%0)\n"
            "vsub.xyzw $vf6, $vf3, $vf4\n"
            "vsub.xyzw $vf7, $vf5, $vf3\n"
            "vopmula.xyz ACC, $vf6, $vf7\n"
            "vopmsub.xyz $vf8, $vf7, $vf6\n"
            "vadd.xyzw $vf1, $vf1, $vf8\n"
            "lqc2 $vf3, 0x20(%1)\n"
            "lqc2 $vf4, 0x10(%1)\n"
            "lqc2 $vf5, 0(%1)\n"
            "vsub.xyzw $vf6, $vf3, $vf4\n"
            "vsub.xyzw $vf7, $vf5, $vf3\n"
            "vopmula.xyz ACC, $vf6, $vf7\n"
            "vopmsub.xyz $vf8, $vf7, $vf6\n"
            "vadd.xyzw $vf1, $vf1, $vf8\n"
            "lqc2 $vf3, 0x10(%1)\n"
            "lqc2 $vf4, 0x20(%1)\n"
            "lqc2 $vf5, 0x30(%1)\n"
            "vsub.xyzw $vf6, $vf3, $vf4\n"
            "vsub.xyzw $vf7, $vf5, $vf3\n"
            "vopmula.xyz ACC, $vf6, $vf7\n"
            "vopmsub.xyz $vf8, $vf7, $vf6\n"
            "vadd.xyzw $vf1, $vf1, $vf8\n"
            "lqc2 $vf3, 0x10(%2)\n"
            "lqc2 $vf4, 0x20(%2)\n"
            "lqc2 $vf5, 0x30(%2)\n"
            "vsub.xyzw $vf6, $vf3, $vf4\n"
            "vsub.xyzw $vf7, $vf5, $vf3\n"
            "vopmula.xyz ACC, $vf6, $vf7\n"
            "vopmsub.xyz $vf8, $vf7, $vf6\n"
            "vadd.xyzw $vf1, $vf1, $vf8\n"
            "lqc2 $vf3, 0x20(%2)\n"
            "lqc2 $vf4, 0x10(%2)\n"
            "lqc2 $vf5, 0(%2)\n"
            "vsub.xyzw $vf6, $vf3, $vf4\n"
            "vsub.xyzw $vf7, $vf5, $vf3\n"
            "vopmula.xyz ACC, $vf6, $vf7\n"
            "vopmsub.xyz $vf8, $vf7, $vf6\n"
            "vadd.xyzw $vf1, $vf1, $vf8\n"
            "lqc2 $vf3, 0x10(%3)\n"
            "lqc2 $vf4, 0x20(%3)\n"
            "lqc2 $vf5, 0x30(%3)\n"
            "vsub.xyzw $vf6, $vf3, $vf4\n"
            "vsub.xyzw $vf7, $vf5, $vf3\n"
            "vopmula.xyz ACC, $vf6, $vf7\n"
            "vopmsub.xyz $vf8, $vf7, $vf6\n"
            "vadd.xyzw $vf1, $vf1, $vf8\n"
            "vmr32.xyzw $vf2, $vf1\n"
            "vmr32.xyzw $vf3, $vf2\n"
            "vmula.x ACC, $vf1, $vf1\n"
            "vmadda.x ACC, $vf2, $vf2\n"
            "vmadd.x $vf4, $vf3, $vf3\n"
            "vrsqrt Q, $vf0w, $vf4x\n"
            "vwaitq\n"
            "vmulq.xyz $vf1, $vf1, Q\n"
            "sqc2 $vf1, 0(%4)\n"
            "sqc2 $vf1, 0(%5)\n"
            "sqc2 $vf1, 0(%6)\n"
            "sqc2 $vf1, 0(%7)\n"
            : : "r"(v0), "r"(v1), "r"(v2), "r"(v3), "r"(n0), "r"(n1), "r"(n2), "r"(n3));
}

/*
================
kkNormalSquare

n0 = the normal, of length 1, of the square whose first corner is v0
================
*/
static inline void kkNormalSquare(sceVu0FVECTOR v0, sceVu0FVECTOR n0)    // our name
{
    __asm__(
            "vmove.xyzw $vf1, $vf0\n"
            "lqc2 $vf3, 0x20(%0)\n"
            "lqc2 $vf4, 0x10(%0)\n"
            "lqc2 $vf5, 0(%0)\n"
            "vsub.xyzw $vf6, $vf3, $vf4\n"
            "vsub.xyzw $vf7, $vf5, $vf3\n"
            "vopmula.xyz ACC, $vf6, $vf7\n"
            "vopmsub.xyz $vf8, $vf7, $vf6\n"
            "vadd.xyzw $vf1, $vf1, $vf8\n"
            "lqc2 $vf5, 0x30(%0)\n"
            "vsub.xyzw $vf6, $vf4, $vf3\n"
            "vsub.xyzw $vf7, $vf5, $vf4\n"
            "vopmula.xyz ACC, $vf6, $vf7\n"
            "vopmsub.xyz $vf8, $vf7, $vf6\n"
            "vadd.xyzw $vf1, $vf1, $vf8\n"
            "vmr32.xyzw $vf2, $vf1\n"
            "vmr32.xyzw $vf3, $vf2\n"
            "vmula.x ACC, $vf1, $vf1\n"
            "vmadda.x ACC, $vf2, $vf2\n"
            "vmadd.x $vf4, $vf3, $vf3\n"
            "vrsqrt Q, $vf0w, $vf4x\n"
            "vwaitq\n"
            "vmulq.xyz $vf1, $vf1, Q\n"
            "sqc2 $vf1, 0(%1)\n"
            : : "r"(v0), "r"(n0));
}

#endif
