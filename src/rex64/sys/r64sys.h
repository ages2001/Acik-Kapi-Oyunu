/*
 * RetroExtender - REX64: what REX64.SYS and REX64.EXE say to each other.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 */
#ifndef R64SYS_H
#define R64SYS_H
#define R64_VERSION 0x102
#define R64_CTL(n) ((0x8064u << 16) | ((0x800 + (n)) << 2) | 3)           /* METHOD_NEITHER, any access */
#define R64_QUERY  R64_CTL(0)           /* out: R64QUERY */
#define R64_OPEN   R64_CTL(1)           /* in: u32 most pages to hold; this handle becomes an address space */
#define R64_RUN    R64_CTL(2)           /* in: R64RUN */
#define R64_UNMAP  R64_CTL(3)           /* in: u64 from, u64 to: forget what is mapped there */

#pragma pack(push, 4)
typedef struct { unsigned int version, longmode, pae, cpus, why, held, most, switches, squeezed, by[8]; } R64QUERY;      /* by: switches on processor 0 to 7 since the driver was loaded */
/* the program's state; the offsets are known to r64sw.asm */
typedef struct {
    unsigned long long r[16], rip, rflags, gsbase, fsbase;
    unsigned int vec, err; unsigned long long cr2; unsigned int pad[4];
    unsigned char fx[512];              /* 0C0 FXSAVE image, 64-bit form */
} RUNCTX;
typedef struct {
    unsigned int ctx;                   /* RUNCTX, at a multiple of 16 */
    unsigned int npages, host, write;   /* before it runs: map these pages of this process ... */
    unsigned long long guest;           /* ... at this address of the program */
    unsigned int result;                /* 0, or the status of the mapping (then nothing has run) */
} R64RUN;
#pragma pack(pop)
/* RUNCTX.vec afterwards: the processor's vector; 100h + n: a fault of the switch itself; FFFFFFFF: only an interrupt, call again */
#define R64_TICK 0xFFFFFFFFu
#endif
