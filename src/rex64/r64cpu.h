/*
 * RetroExtender - REX64: the state of an x64 processor, shared by the
 * interpreter (r64cpu.c), the translator and the driver REX64.SYS.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 */
#ifndef R64CPU_H
#define R64CPU_H
typedef unsigned char u8;  typedef signed char s8;
typedef unsigned short u16; typedef short s16;
typedef unsigned int u32;  typedef int s32;
typedef unsigned long long u64; typedef long long s64;

typedef union { u8 b[16]; u16 w[8]; u32 d[4]; u64 q[2]; s8 sb[16]; s16 sw[8]; s32 sd[4]; s64 sq[2]; float f[4]; double g[2]; } XMM;

enum { RAX, RCX, RDX, RBX, RSP, RBP, RSI, RDI, R8, R9, R10, R11, R12, R13, R14, R15 };

/* why run() came back */
enum { EV_NONE, EV_CALL /* int 2Eh: a call of the 64-bit DLLs, number in eax */, EV_FAULT, EV_TICK /* driver: let Windows look at the thread */ };

/* The first part (up to `mxcsr') is the layout the driver's assembly code
   knows (sys/r64sw.asm): change both together. */
typedef struct CPU {
    u64 r[16];                          /* 000 */
    u64 rip;                            /* 080 */
    u64 rflags;                         /* 088 whole flags (interpreter: valid only outside run()) */
    u64 gsbase, fsbase;                 /* 090 098 */
    u32 ev;                             /* 0A0 */
    u32 code;                           /* 0A4 exception code (NTSTATUS) or processor vector (driver) */
    u64 info[2];                        /* 0A8 access: 0 read 1 write 8 execute ; address */
    u32 err, vec;                       /* 0B8 0BC driver: error code, vector */
    XMM x[16];                          /* 0C0 */
    u32 mxcsr, pad0;                    /* 1C0 */
    u32 fpu[27]; u32 pad1;              /* 1C8 x87 state as FNSAVE writes it */
    /* ---- interpreter only ---- */
    u32 cc_op, cc_f;                    /* lazy flags: see r64cpu.c */
    s64 cc_a, cc_b, cc_r;
    u32 df;                             /* direction flag 0 / 1 */
    const u8 *pc;                       /* first byte of the instruction being done, here */
    u64 delta;                          /* rip = pc + delta */
    u32 xlo, xn, xgen;                  /* memory that was seen to be code (r64_canrun); gen: before the last change of any protection */
    u64 ea; u32 rex; u8 mod, reg, rm, rep; u8 o16, lock, seg, a32;
    void *jb[5];                        /* where a fault goes */
    void *seh[4];
    u8 *stub;                           /* a few executable bytes for x87 instructions */
    u32 budget;
    u32 xprec;                          /* x87 control word in use for SSE arithmetic */
} CPU;

/* memory above 4 GB: windows into the process's own memory */
typedef struct { u64 lo, hi; u32 host; } R64WIN;
#define R64_MAXWIN 2200
extern R64WIN r64_win[R64_MAXWIN]; extern volatile int r64_nwin;

int  cpu_run(CPU *c);                   /* until something happens: EV_* */
void cpu_init(CPU *c, u8 *stub64);
u32  cpu_getflags(CPU *c);
void cpu_setflags(CPU *c, u32 f);
void cpu_cpuid(u32 leaf, u32 sub, u32 *out);
extern volatile u32 r64_xgen; int r64_canrun(u32 at, u32 *lo, u32 *n);      /* r64main.c */
#endif
