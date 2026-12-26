// library.h -- what the game uses of other people's libraries, and our own macros
//
// Written by hand. Sony's functions have no recorded prototypes, and no header of theirs was at hand. Theirs are written from general knowledge of the
// libraries, with the types of types.h; most were taken over from the projects of XGIII and XGRA. The calls confirm how many parameters there are and
// which are floats, nothing more. Add a function here when a new one turns up.

#ifndef HH_LIBRARY_H
#define HH_LIBRARY_H

#include "types.h"

#ifndef NULL
#define NULL 0
#endif
#define FALSE 0                                      // for BOOL, which is an int
#define TRUE 1

// C library (newlib)
void __assert(const char *file, int line, const char *failed);
// assert of newlib's assert.h. The line is a number, and not __LINE__, because it is the one in the original's code
#define ASSERT(e, line) ((e) ? (void) 0 : __assert(__FILE__, line, #e))
int printf(const char *format, ...);
int sprintf(char *str, const char *format, ...);
// stdarg.h of the compiler (va-mips.h, for the EABI)
#define va_start(ap, last) \
    ((ap) = ((va_list) __builtin_next_arg(last) \
            - (__builtin_args_info(2) < 8 ? (8 - __builtin_args_info(2)) * 8 : 0)))
#define va_arg(ap, type) (*(type *) (((ap) += 8) - 8))       // each value takes 8 bytes
#define va_end(ap) ((void) 0)
int vsprintf(char *str, const char *format, va_list ap);
#define M_PI 3.14159265358979323846                        // math.h
void *memcpy(void *dst, const void *src, size_t n);
void *memset(void *dst, int c, size_t n);
char *strcpy(char *dst, const char *src);
char *strcat(char *dst, const char *src);
size_t strlen(const char *s);
char *strtok(char *s, const char *delim);
void exit(int status);
int rand(void);
void srand(unsigned int seed);
void *malloc(size_t nbytes);
void free(void *aptr);
double sin(double x);
double pow(double x, double y);
float sinf(float x);
float cosf(float x);
float tanf(float x);
float acosf(float x);
float atan2f(float y, float x);
float sqrtf(float x);
float fabsf(float x);
int abs(int x);

// Sony: kernel, files, serial interface to the I/O processor
void FlushCache(int operation);
void scePrintf(const char *format, ...);
int sceOpen(const char *name, int flags, ...);
int sceClose(int fd);
int sceLseek(int fd, int offset, int whence);
int sceFsReset(void);
void sceSifInitRpc(unsigned int mode);
void sceSifExitCmd(void);
int sceSifBindRpc(sceSifClientData *client, unsigned int id, unsigned int mode);
int sceSifCallRpc(sceSifClientData *client, unsigned int function, unsigned int mode, void *send, int ssize, void *receive, int rsize,
        sceSifEndFunc end, void *end_param);
int sceSifRebootIop(const char *image);
int sceSifSyncIop(void);
int sceSifInitIopHeap(void);
int sceSifLoadFileReset(void);
int sceSifLoadModule(const char *name, int args, const char *argp);
#define DECI2_READ 1                                       // the events that DECI2 tells its handler
#define DECI2_READDONE 2
#define DECI2_WRITE 3
#define DECI2_WRITEDONE 4
#define DECI2_CHSTATUS 5
#define DECI2_ERROR 6
int sceDeci2ExRecv(int s, void *buf, u_short len);
int sceDeci2ExSend(int s, void *buf, u_short len);
int sceDeci2ExReqSend(int s, char dest);

// Sony: demo discs. main() hands over its arguments, and gets back what the disc's menu asks for
void sceDemoStart(int argc, char **argv, unsigned short *language, unsigned short *aspect, unsigned short *play_mode,
        unsigned short *inactive_timeout, unsigned short *gameplay_timeout, unsigned short *directory_offset);
void sceDemoEnd(int reason);

// Sony: disc
#define SCECdCD 1
#define SCECdDVD 2
#define SCECdINIT 0                                        // sceCdInit
#define SCECdStatRead 0x06                                 // sceCdStatus
#define SCECdSpinNom 1                                     // sceCdRMode.spindlctrl
#define SCECdSecS2048 0                                    // sceCdRMode.datapattern
int sceCdInit(int mode);
int sceCdMmode(int media);
int sceCdSearchFile(sceCdlFILE *file, const char *name);
int sceCdRead(unsigned int lbn, unsigned int sectors, void *buf, sceCdRMode *mode);
int sceCdSync(int mode);
int sceCdBreak(void);
int sceCdStatus(void);

// Sony: the numbers of the GS's registers, which follow the value of each in a packet, and the packets themselves (eestruct.h)
#define SCE_GS_PRIM 0x00
#define SCE_GS_RGBAQ 0x01
#define SCE_GS_UV 0x03
#define SCE_GS_XYZF2 0x04
#define SCE_GS_XYZ2 0x05
#define SCE_GS_TEX0_1 0x06
#define SCE_GS_TEX0_2 0x07
#define SCE_GS_CLAMP_1 0x08
#define SCE_GS_CLAMP_2 0x09
#define SCE_GS_TEX1_1 0x14
#define SCE_GS_TEX1_2 0x15
#define SCE_GS_XYOFFSET_1 0x18
#define SCE_GS_PRMODECONT 0x1A
#define SCE_GS_PRMODE 0x1B
#define SCE_GS_MIPTBP1_1 0x34
#define SCE_GS_MIPTBP2_1 0x36
#define SCE_GS_TEXA 0x3B
#define SCE_GS_FOGCOL 0x3D
#define SCE_GS_TEXFLUSH 0x3F
#define SCE_GS_SCISSOR_1 0x40
#define SCE_GS_ALPHA_1 0x42
#define SCE_GS_ALPHA_2 0x43
#define SCE_GS_DIMX 0x44
#define SCE_GS_DTHE 0x45
#define SCE_GS_COLCLAMP 0x46
#define SCE_GS_TEST_1 0x47
#define SCE_GS_TEST_2 0x48
#define SCE_GS_PABE_1 0x49
#define SCE_GS_FBA_1 0x4A
#define SCE_GS_FBA_2 0x4B
#define SCE_GS_FRAME_1 0x4C
#define SCE_GS_FRAME_2 0x4D
#define SCE_GS_ZBUF_1 0x4E
#define SCE_GS_ZBUF_2 0x4F
#define SCE_GS_BITBLTBUF 0x50
#define SCE_GS_TRXPOS 0x51
#define SCE_GS_TRXREG 0x52
#define SCE_GS_TRXDIR 0x53
#define SCE_GS_FINISH 0x61

#define SCE_GS_SET_PRIM(prim, iip, tme, fge, abe, aa1, fst, ctxt, fix) \
    ((u_long) (prim) | ((u_long) (iip) << 3) | ((u_long) (tme) << 4) | ((u_long) (fge) << 5) | ((u_long) (abe) << 6) \
            | ((u_long) (aa1) << 7) | ((u_long) (fst) << 8) | ((u_long) (ctxt) << 9) | ((u_long) (fix) << 10))

#define SCE_GS_SET_TEX0(tbp, tbw, psm, tw, th, tcc, tfx, cbp, cpsm, csm, csa, cld) \
    ((u_long) (tbp) | ((u_long) (tbw) << 14) | ((u_long) (psm) << 20) | ((u_long) (tw) << 26) | ((u_long) (th) << 30) \
            | ((u_long) (tcc) << 34) | ((u_long) (tfx) << 35) | ((u_long) (cbp) << 37) | ((u_long) (cpsm) << 51) \
            | ((u_long) (csm) << 55) | ((u_long) (csa) << 56) | ((u_long) (cld) << 61))

#define SCE_GIF_SET_TAG(nloop, eop, pre, prim, flg, nreg) \
    ((u_long) (nloop) | ((u_long) (eop) << 15) | ((u_long) (pre) << 46) | ((u_long) (prim) << 47) | ((u_long) (flg) << 58) \
            | ((u_long) (nreg) << 60))
#define SCE_GS_SET_RGBAQ(r, g, b, a, q) \
    ((u_long) (r) | ((u_long) (g) << 8) | ((u_long) (b) << 16) | ((u_long) (a) << 24) | ((u_long) (q) << 32))
#define SCE_GS_SET_UV(u, v) ((u_long) (u) | ((u_long) (v) << 16))
#define SCE_GS_SET_XYZ(x, y, z) ((u_long) (x) | ((u_long) (y) << 16) | ((u_long) (z) << 32))
#define SCE_GS_SET_TEX1(lcm, mxl, mmag, mmin, mtba, l, k) \
    ((u_long) (lcm) | ((u_long) (mxl) << 2) | ((u_long) (mmag) << 5) | ((u_long) (mmin) << 6) | ((u_long) (mtba) << 9) \
            | ((u_long) (l) << 19) | ((u_long) (k) << 32))
#define SCE_GS_SET_BITBLTBUF(sbp, sbw, spsm, dbp, dbw, dpsm) \
    ((u_long) (sbp) | ((u_long) (sbw) << 16) | ((u_long) (spsm) << 24) | ((u_long) (dbp) << 32) | ((u_long) (dbw) << 48) \
            | ((u_long) (dpsm) << 56))
#define SCE_GS_SET_TRXPOS(ssax, ssay, dsax, dsay, dir) \
    ((u_long) (ssax) | ((u_long) (ssay) << 16) | ((u_long) (dsax) << 32) | ((u_long) (dsay) << 48) | ((u_long) (dir) << 59))
#define SCE_GS_SET_TRXREG(rrw, rrh) ((u_long) (rrw) | ((u_long) (rrh) << 32))
#define SCE_GS_SET_TRXDIR(xdr) ((u_long) (xdr))
#define SCE_GS_SET_XYOFFSET(ofx, ofy) ((u_long) (ofx) | ((u_long) (ofy) << 32))
#define SCE_GS_SET_TEST(ate, atst, aref, afail, date, datm, zte, ztst) \
    ((u_long) (ate) | ((u_long) (atst) << 1) | ((u_long) (aref) << 4) | ((u_long) (afail) << 12) | ((u_long) (date) << 14) \
            | ((u_long) (datm) << 15) | ((u_long) (zte) << 16) | ((u_long) (ztst) << 17))
#define SCE_GS_SET_CLAMP(wms, wmt, minu, maxu, minv, maxv) \
    ((u_long) (wms) | ((u_long) (wmt) << 2) | ((u_long) (minu) << 4) | ((u_long) (maxu) << 14) | ((u_long) (minv) << 24) \
            | ((u_long) (maxv) << 34))
#define SCE_GS_SET_ZBUF(zbp, psm, zmsk) ((u_long) (zbp) | ((u_long) (psm) << 24) | ((u_long) (zmsk) << 32))
#define SCE_GS_SET_TEXA(ta0, aem, ta1) ((u_long) (ta0) | ((u_long) (aem) << 15) | ((u_long) (ta1) << 32))
#define SCE_GS_SET_FOGCOL(r, g, b) ((u_long) (r) | ((u_long) (g) << 8) | ((u_long) (b) << 16))
#define SCE_GS_SET_ALPHA(a, b, c, d, fix) \
    ((u_long) (a) | ((u_long) (b) << 2) | ((u_long) (c) << 4) | ((u_long) (d) << 6) | ((u_long) (fix) << 32))
#define SCE_GIF_PACKED_AD 0x0E                             // a register's value and its number
// ... and the codes for the VIF, which stand in front of what goes to vector unit 1
#define SCE_VIF1_SET_OFFSET(offset, irq) ((u_int) (offset) | ((u_int) 0x02 << 24) | ((u_int) (irq) << 31))
#define SCE_VIF1_SET_BASE(base, irq) ((u_int) (base) | ((u_int) 0x03 << 24) | ((u_int) (irq) << 31))
#define SCE_VIF1_SET_MSCALF(vuaddr, irq) ((u_int) (vuaddr) | ((u_int) 0x15 << 24) | ((u_int) (irq) << 31))
#define SCE_VIF1_SET_UNPACK(vuaddr, num, cmd, irq) \
    ((u_int) (vuaddr) | ((u_int) (num) << 16) | ((u_int) (0x60 | (cmd)) << 24) | ((u_int) (irq) << 31))
#define UNPACK_V4_32 0xC                                   // our names, from here on. Four words for each quadword
#define UNPACK_TOPS 0x8000                                 // the address counts from the start of the buffer that is free
#define DMA_TAG_CNT 0x10000000                             // the data follow the tag, then the next tag
#define DMA_TAG_NEXT 0x20000000                            // the data follow the tag, which has the address of the next one
#define DMA_TAG_REF 0x30000000                             // the tag has the address of the data, the next tag follows it
#define DMA_TAG_END 0x70000000                             // ... and nothing comes after them

// Sony: the EE's registers, with the names of its eeregs.h, which has them all as volatile. Only those that the game uses
#define T0_COUNT ((volatile u_int *) 0x10000000)
#define T0_MODE ((volatile u_int *) 0x10000010)
#define D0_CHCR ((volatile u_int *) 0x10008000)            // DMA channel 0, to vector unit 0
#define D0_QWC ((volatile u_int *) 0x10008020)
#define D0_TADR ((volatile u_int *) 0x10008030)
#define D1_CHCR ((volatile u_int *) 0x10009000)            // channel 1, to vector unit 1
#define D1_QWC ((volatile u_int *) 0x10009020)
#define D1_TADR ((volatile u_int *) 0x10009030)
#define D2_CHCR ((volatile u_int *) 0x1000A000)            // channel 2, to the graphics interface
#define D2_MADR ((volatile u_int *) 0x1000A010)
#define D2_QWC ((volatile u_int *) 0x1000A020)
#define D2_TADR ((volatile u_int *) 0x1000A030)
#define D9_CHCR ((volatile u_int *) 0x1000D400)            // channel 9, to the scratchpad
#define D9_MADR ((volatile u_int *) 0x1000D410)
#define D9_QWC ((volatile u_int *) 0x1000D420)
#define D9_SADR ((volatile u_int *) 0x1000D480)
#define D_STAT ((volatile u_int *) 0x1000E010)             // a bit for each channel: writing a 1 clears its "finished"
#define D_PCR ((volatile u_int *) 0x1000E020)              // the channels that WAIT_DMA looks at
#define D_SQWC ((volatile u_int *) 0x1000E030)
// What the game writes into them. The names are ours
#define DMA_SPR 0x80000000                                 // MADR, TADR: an address in the scratchpad
#define DMA_FROM_MEMORY 0x001                              // CHCR
#define DMA_CHAIN 0x004
#define DMA_INTERLEAVE 0x008
#define DMA_TAGS 0x040                                     // sends the upper half of each DMA tag, too
#define DMA_START 0x100

// Ours: macros of the game whose names are lost. Each stands on one line of the original (NOTES.md, "Accepted forms").
// config/accepted.csv lists the functions that have them.
// Starts a transfer of qwc quadwords to the graphics interface
#define SEND_GIF(address, qwc) \
    { \
        *D2_MADR = (u_int) (address); \
        *D2_QWC = (qwc); \
        *D_PCR = 1 << SCE_DMA_GIF; \
        *D_STAT = 1 << SCE_DMA_GIF; \
        *D2_CHCR = DMA_START; \
    }
// Starts a chain of DMA tags to vector unit 1, or 0
#define SEND_VIF1(address) \
    { \
        *D1_QWC = 0; \
        *D1_TADR = (u_int) (address); \
        *D_STAT = 1 << SCE_DMA_VIF1; \
        *D1_CHCR = DMA_START | DMA_TAGS | DMA_CHAIN | DMA_FROM_MEMORY; \
    }
#define SEND_VIF0(address) \
    { \
        *D0_QWC = 0; \
        *D0_TADR = (u_int) (address); \
        *D_STAT = 1 << SCE_DMA_VIF0; \
        *D0_CHCR = DMA_START | DMA_TAGS | DMA_CHAIN | DMA_FROM_MEMORY; \
    }
// Waits until everything written has arrived in the registers
#define SYNC_P() __asm__ __volatile__("sync.p")
// Waits until the transfers of the channels in D_PCR are over
#define WAIT_DMA() \
    __asm__ __volatile__( \
            "1:\n" \
            "sync.p\n" \
            "nop\n" \
            "nop\n" \
            "nop\n" \
            "nop\n" \
            "bc0f 1b\n" \
            "nop\n")

// Sony: values that the functions take, with the names of its headers, from general knowledge
#define SCE_RDONLY 0x0001                                  // sceOpen, sceMcOpen
#define SCE_WRONLY 0x0002
#define SCE_RDWR 0x0003
#define SCE_CREAT 0x0200
#define SCE_SEEK_SET 0                                     // sceLseek
#define SCE_SEEK_CUR 1
#define SCE_SEEK_END 2
#define WRITEBACK_DCACHE 0                                 // FlushCache
#define SCE_DMA_VIF0 0                                     // sceDmaGetChan
#define SCE_DMA_VIF1 1
#define SCE_DMA_GIF 2
#define SCE_DMA_fromSPR 8
#define SCE_DMA_toSPR 9
#define SCE_GS_NOINTERLACE 0                               // sceGsResetGraph
#define SCE_GS_INTERLACE 1
#define SCE_GS_NTSC 2
#define SCE_GS_PAL 3
#define SCE_GS_ZGEQUAL 2                                   // sceGsSetDefDBuff: ztest
#define SCE_GS_ZGREATER 3
#define SCE_GS_NOCLEAR 0                                   // ... and clear
#define SCE_GS_CLEAR 1
#define SCE_GS_FIELD 0
#define SCE_GS_FRAME 1
#define SCE_GS_PSMCT32 0                                   // how the GS stores pixels
#define SCE_GS_PSMCT24 1
#define SCE_GS_PSMCT16 2
#define SCE_GS_PSMCT16S 10
#define SCE_GS_PSMT8 19                                    // a number for each pixel, of a colour in a table
#define SCE_GS_PSMT4 20
#define SCE_GS_PSMZ32 48                                   // and depths
#define SCE_GS_PSMZ24 49
#define SCE_GS_PSMZ16 50
#define SCE_GS_PSMZ16S 58
#define sceMcExecIdle (-1)                                 // what sceMcSync returns: nothing was asked for
#define sceMcExecRun 0
#define sceMcExecFinish 1
#define sceMcFuncNoOpen 2                                  // what it gives as the command
#define sceMcFuncNoClose 3
#define sceMcFuncNoRead 5
#define sceMcFuncNoWrite 6
#define sceMcFuncNoMkdir 11
#define sceMcResNoFormat (-2)                              // sceMcSync's result: the card isn't formatted
#define sceMcResNoEntry (-4)                               // there is no such file
#define SCE_PADL2 0x0001                                   // the buttons of the controller, as in SYSTEM_DATA.PadTrig
#define SCE_PADR2 0x0002
#define SCE_PADL1 0x0004
#define SCE_PADR1 0x0008
#define SCE_PADRup 0x0010                                  // the triangle
#define SCE_PADRright 0x0020                               // the circle
#define SCE_PADRdown 0x0040                                // the cross
#define SCE_PADRleft 0x0080                                // the square
#define SCE_PADselect 0x0100
#define SCE_PADstart 0x0800
#define SCE_PADLup 0x1000
#define SCE_PADLright 0x2000
#define SCE_PADLdown 0x4000
#define SCE_PADLleft 0x8000
#define scePadStateDiscon 0                                // scePadGetState
#define scePadStateFindCTP1 2
#define scePadStateExecCmd 5
#define scePadStateStable 6
#define scePadReqStateComplete 0                           // scePadGetReqState
#define scePadReqStateFaild 1                              // Sony's spelling
#define InfoModeCurID 1                                    // scePadInfoMode
#define InfoModeCurExID 2
#define InfoModeIdTable 4

// Sony: graphics and DMA
void sceGsResetGraph(short mode, short inter, short omode, short ffmode);
void sceGsResetPath(void);
int sceGsSyncPath(int mode, unsigned short timeout);
int sceGsSyncV(int mode);
int sceGsSetDefLoadImage(sceGsLoadImage *lp, short dbp, short dbw, short dpsm, short x, short y, short w, short h);
int sceGsExecLoadImage(sceGsLoadImage *lp, u_long128 *srcaddr);
int sceGsSetDefTexEnv(sceGsTexEnv *tex, int flush, short tbp0, short tbw, short psm, short w, short h, short tfx, short cbp, short cpsm, short cld,
        short filter);
int sceGsSetDefTexEnv2(sceGsTexEnv2 *tex, int flush, short tbp0, short tbw, short psm, short w, short h, short tfx, short cbp, short cpsm, short cld,
        short filter);
int sceGsSetDefAlphaEnv(sceGsAlphaEnv *alpha, short pabe);
int sceGsSetDefDrawEnv2(sceGsDrawEnv2 *draw, short psm, short w, short h, short ztest, short zpsm);
void sceGsSetHalfOffset(sceGsDrawEnv1 *draw, short centerx, short centery, short halfoff);
void sceGsSetDefDBuff(sceGsDBuff *dp, short psm, short w, short h, short ztest, short zpsm, short clear);
int sceGsSwapDBuff(sceGsDBuff *db, int id);
sceDmaChan *sceDmaGetChan(int id);
int sceDmaReset(int mode);
void sceDmaSendN(sceDmaChan *d, void *addr, int size);
int sceDmaSync(sceDmaChan *d, int mode, int timeout);

// Sony: vector unit 0
void sceVu0UnitMatrix(sceVu0FMATRIX m);
void sceVu0CopyMatrix(sceVu0FMATRIX m0, sceVu0FMATRIX m1);
void sceVu0MulMatrix(sceVu0FMATRIX m0, sceVu0FMATRIX m1, sceVu0FMATRIX m2);
void sceVu0TransMatrix(sceVu0FMATRIX m0, sceVu0FMATRIX m1, sceVu0FVECTOR tv);
void sceVu0RotMatrix(sceVu0FMATRIX m0, sceVu0FMATRIX m1, sceVu0FVECTOR rot);
void sceVu0RotMatrixX(sceVu0FMATRIX m0, sceVu0FMATRIX m1, float rx);
void sceVu0RotMatrixY(sceVu0FMATRIX m0, sceVu0FMATRIX m1, float ry);
void sceVu0RotMatrixZ(sceVu0FMATRIX m0, sceVu0FMATRIX m1, float rz);
void sceVu0ApplyMatrix(sceVu0FVECTOR v0, sceVu0FMATRIX m, sceVu0FVECTOR v1);
void sceVu0CopyVector(sceVu0FVECTOR v0, sceVu0FVECTOR v1);
void sceVu0AddVector(sceVu0FVECTOR v0, sceVu0FVECTOR v1, sceVu0FVECTOR v2);
void sceVu0SubVector(sceVu0FVECTOR v0, sceVu0FVECTOR v1, sceVu0FVECTOR v2);
void sceVu0ScaleVector(sceVu0FVECTOR v0, sceVu0FVECTOR v1, float t);
void sceVu0DivVector(sceVu0FVECTOR v0, sceVu0FVECTOR v1, float q);
void sceVu0FTOI0Vector(sceVu0IVECTOR v0, sceVu0FVECTOR v1);
void sceVu0FTOI4Vector(sceVu0IVECTOR v0, sceVu0FVECTOR v1);
void sceVu0ITOF0Vector(sceVu0FVECTOR v0, sceVu0IVECTOR v1);
void sceVu0NormalLightMatrix(sceVu0FMATRIX m, sceVu0FVECTOR l0, sceVu0FVECTOR l1, sceVu0FVECTOR l2);
void sceVu0LightColorMatrix(sceVu0FMATRIX m, sceVu0FVECTOR c0, sceVu0FVECTOR c1, sceVu0FVECTOR c2, sceVu0FVECTOR a);
void sceVu0ViewScreenMatrix(sceVu0FMATRIX m, float scrz, float ax, float ay, float cx, float cy, float zmin, float zmax, float nearz, float farz);
void sceVu0DropShadowMatrix(sceVu0FMATRIX m, sceVu0FVECTOR lp, float a, float b, float c, int mode);
void sceVu0RotTransPers(sceVu0IVECTOR v0, sceVu0FMATRIX m, sceVu0FVECTOR v1, int mode);

// Sony: memory card, controllers, sound
int sceMcInit(void);
int sceMcSync(int mode, int *cmd, int *result);
int sceMcOpen(int port, int slot, const char *name, int mode);
int sceMcClose(int fd);
int sceMcRead(int fd, void *buf, int size);
int sceMcWrite(int fd, const void *buf, int size);
int sceMcMkdir(int port, int slot, const char *name);
int sceMcChdir(int port, int slot, const char *name, char *pwd);
int sceMcFormat(int port, int slot);
int sceMcGetInfo(int port, int slot, int *type, int *free, int *format);
int scePadInit(int mode);
int scePadPortOpen(int port, int slot, u_long128 *addr);
int scePadPortClose(int port, int slot);
int scePadRead(int port, int slot, unsigned char *rdata);
int scePadGetState(int port, int slot);
int scePadGetReqState(int port, int slot);
int scePadInfoMode(int port, int slot, int term, int offs);
int scePadSetMainMode(int port, int slot, int offs, int lock);
int scePadInfoPressMode(int port, int slot);
int scePadEnterPressMode(int port, int slot);
int sceSdTransToIOP(void *from, unsigned int to, unsigned int size, int wait);

// The game's own, from kjsys/kj_sys.cc, kj_0.cc and kj_1.cc: C++ without debug info, which isn't counted (README.md). The prototypes are derived from
// the calls. KJ is the system of the actors' feelings: each one is a number from 0 to 21
void KJ_Init(void);
void KJ_Reset(void);
void KJ_SetValue(int index, float value);
void KJ_StepIt(int stop, int move);
int KJ_Call(int event, ...);                               // one to four values
int KJ_GetActive(void);
void KJ_SleepEvent(int type, int minutes);
void KJ_AllOn(int index);
void KJ_AllOff(int index);
void KJ_GetInfo(int index, void *info);
int KJ_GetSendFlag(int index);
int KJ_GetRecvFlag(int index);
void KJ_Event(int index, float value);

// The game's own, from an assembly file (font2424_tex.s): a palette of 16 colours, and the picture of the kanji font behind it
extern u_int font2424_tex[];
extern u_int loadleaf_tex[];                               // palettes of 256 colours, each with its picture behind it (kkMegaDemo)
extern u_int moji_tex[];
extern u_int efe_tex[];                                    // a palette of 256 colours, and a picture of 128 x 256 behind it: the particles
extern u_char map_tex[];                                   // an LHA archive with worldmap.tex, the picture of the map
// ... and from those of the vector units: the DMA chains that load their programs, and the first program's address in vector unit 1
extern u_int vu1_main_code[];
extern u_int vu0_sub_code[];
extern u_int VU1_SET_REG_MAIN[];
extern u_int VU1_SCR_PARTICLE_MAIN[];
extern u_int VU1_PARTICLE_MAIN[];
extern u_int VU1_CONE_MAIN[];
extern u_int VU1_SPOT0_MAIN[];
extern u_int VU1_SPOT1_MAIN[];
extern u_int VU1_RAY_MAIN[];
extern u_int VU1_RAIN_MAIN[];
extern u_int VU1_FIELD_MAIN[];

// Stops the program for a debugger. A macro of ours, for an instruction that C can't give
#define BREAKPOINT() __asm__ volatile("break")

// a = |b|. A macro of ours: the original works it out in front of everything else, which the compiler doesn't do for fabsf (field.c)
#define FABS_S(a, b) __asm__ volatile("abs.s %0, %1" : "=f"(a) : "f"(b))

#endif
