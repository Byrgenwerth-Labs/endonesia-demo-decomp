// A function for vector unit 0 which the compiler puts into the code of its callers. The debug info has its lines, but not its name

#ifndef SRC_UTIL_H
#define SRC_UTIL_H

/*
================
GetVectorDistance

v = the distance of v0 and v1, in its first number
================
*/
static inline void GetVectorDistance(float *v, sceVu0FVECTOR v0, sceVu0FVECTOR v1)    // our name, and v is, too
{
    __asm__(
            "lqc2 $vf4, 0(%1)\n"
            "lqc2 $vf5, 0(%2)\n"
            "vsub.xyzw $vf6, $vf4, $vf5\n"
            "vmul.xyzw $vf4, $vf6, $vf6\n"
            "vmove.xyzw $vf5, $vf0\n"
            "vaddx.xyzw $vf5, $vf5, $vf4x\n"
            "vaddy.xyzw $vf5, $vf5, $vf4y\n"
            "vaddz.xyzw $vf5, $vf5, $vf4z\n"
            "vsqrt Q, $vf5x\n"
            "vwaitq\n"
            "vaddq.xyzw $vf6, $vf0, Q\n"
            "sqc2 $vf6, 0(%0)\n"
            : : "r"(v), "r"(v0), "r"(v1));
}

#endif
