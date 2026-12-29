/*
 * RetroExtender - REX64: what REX64.SYS and REX64.EXE say to each other.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 */
#ifndef R64SYS_H
#define R64SYS_H
#define R64_VERSION 0x104
#define R64_CTL(n) ((0x8064u << 16) | ((0x800 + (n)) << 2) | 3)           /* METHOD_NEITHER, any access */
#define R64_QUERY  R64_CTL(0)           /* out: R64QUERY */
#define R64_OPEN   R64_CTL(1)           /* in: u32 most pages to hold; this handle becomes an address space */
#define R64_RUN    R64_CTL(2)           /* in: R64RUN */
#define R64_UNMAP  R64_CTL(3)           /* in: u64 from, u64 to: forget what is mapped there */
#define R64_PRIV   R64_CTL(4)           /* in, out: R64PRIV: one privileged step for a driver of an x64 program (docs/REX64.md) */

#pragma pack(push, 4)
typedef struct { unsigned int version, longmode, pae, cpus, why, held, most, switches, squeezed, by[8], nx, seed; } R64QUERY;      /* by: switches on processor 0 to 7 since the driver was loaded; nx: pages that cannot run; seed: a number by chance, one until the driver goes */
/* the program's state; the offsets are known to r64sw.asm */
typedef struct {
    unsigned long long r[16], rip, rflags, gsbase, fsbase;
    unsigned int vec, err; unsigned long long cr2; unsigned int pad[4];
    unsigned char fx[512];              /* 0C0 FXSAVE image, 64-bit form */
} RUNCTX;
typedef struct {
    unsigned int ctx;                   /* RUNCTX, at a multiple of 16 */
    unsigned int npages, host, write;   /* before it runs: map these pages of this process (write: 1 may be written, 2 may run) ... */
    unsigned long long guest;           /* ... at this address of the program */
    unsigned int result;                /* 0, or the status of the mapping (then nothing has run) */
} R64RUN;
#pragma pack(pop)
/* It is done on the processor the caller runs on, for callers with the privilege to load drivers only.  st: 0, or
 * C0000096h the processor refused it, C0000022h REX64.SYS does (docs/REX64.md, "Checks"), C000000Dh it makes no sense */
typedef struct { unsigned int op, a, size, st; unsigned long long v; unsigned int buf, pad; } R64PRIV;
#define PV_RDMSR 1                      /* a: number;  v: value */
#define PV_WRMSR 2
#define PV_IN    3                      /* a: port, size 1 2 4;  v: value */
#define PV_OUT   4
#define PV_PCIR  5                      /* a: what goes to CF8h, bits 0-1: the byte;  size 1 2 4;  v */
#define PV_PCIW  6
#define PV_MEMR  7                      /* v: physical address, size 1 2 4 8: value in v;  or buf: size up to 4096 there, inside one page */
#define PV_MEMW  8                      /* pad:buf the address (low: buf), v the value */
#define PV_RDPMC 9
#define PV_CR    10                     /* a: 0 4;  v */
#define PV_WBINV 11
#define PV_RAM   12                     /* a: highest page as the kernel tells programs (used where the driver cannot find out);  v: end of the RAM below 4 GB as Windows sees it, 0: not known (then no writes to memory) */
/* RUNCTX.vec afterwards: the processor's vector; 100h + n: a fault of the switch itself; FFFFFFFF: only an interrupt, call again */
#define R64_TICK 0xFFFFFFFFu
#endif
