/*
 * RetroExtender - REX64.SYS: x64 code runs on the processor itself under
 * 32-bit Windows (NT 3.1 - XP), on processors with long mode.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 *
 * A thread of REX64.EXE calls R64_RUN.  With interrupts off the processor is
 * switched into long mode (r64sw.asm), the program's code runs in ring 3
 * with interrupts on, and whatever happens - an interrupt, a fault, the
 * call instruction INT 2Eh - switches it back.  An interrupt of the hardware
 * is raised again by the same number, so Windows' own handler does its work
 * and acknowledges it, whatever HAL there is.  Nothing of Windows is patched
 * and no HAL is asked for its name.
 *
 * Memory: the program sees pages of the calling process.  Each page is
 * locked by Windows (MmProbeAndLockPages) before it gets into our tables, so
 * it stays where it is.  No memory above 4 GB is taken by this driver;
 * PSE36NT's range is never touched (see docs/REX64.md).
 */
#include <ntddk.h>
#include "r64sys.h"
#include "r64swb.h"                                             /* r64sw.asm as bytes */

typedef unsigned long long u64; typedef unsigned int u32; typedef unsigned short u16; typedef unsigned char u8;
#define PG 4096u
#define BLK 8u                                                  /* pages for each processor */
#define MAXCPU 32
#define HBASE 0xFFFF900000000000ull
#define HIDX ((u32)(HBASE >> 39) & 511)

/* the exports by their NT 3.1 names */
VOID     NTAPI x_IoCompleteRequest(PIRP, CCHAR) __asm__("_IoCompleteRequest@8");
PVOID    NTAPI x_ExAllocatePool(POOL_TYPE, ULONG) __asm__("_ExAllocatePool@8");
VOID     NTAPI x_ExFreePool(PVOID) __asm__("_ExFreePool@4");
PVOID    NTAPI x_MmAllocateContiguousMemory(ULONG, LARGE_INTEGER) __asm__("_MmAllocateContiguousMemory@12");
VOID     NTAPI x_MmFreeContiguousMemory(PVOID) __asm__("_MmFreeContiguousMemory@4");
LARGE_INTEGER NTAPI x_MmGetPhysicalAddress(PVOID) __asm__("_MmGetPhysicalAddress@4");
VOID     NTAPI x_MmProbeAndLockPages(PMDL, KPROCESSOR_MODE, LOCK_OPERATION) __asm__("_MmProbeAndLockPages@12");
VOID     NTAPI x_MmUnlockPages(PMDL) __asm__("_MmUnlockPages@4");
VOID     NTAPI x_KeInitializeEvent(PRKEVENT, EVENT_TYPE, BOOLEAN) __asm__("_KeInitializeEvent@12");
LONG     NTAPI x_KeSetEvent(PRKEVENT, KPRIORITY, BOOLEAN) __asm__("_KeSetEvent@12");
NTSTATUS NTAPI x_KeWaitForSingleObject(PVOID, KWAIT_REASON, KPROCESSOR_MODE, BOOLEAN, PLARGE_INTEGER) __asm__("_KeWaitForSingleObject@20");
NTSTATUS NTAPI x_KeDelayExecutionThread(KPROCESSOR_MODE, BOOLEAN, PLARGE_INTEGER) __asm__("_KeDelayExecutionThread@12");
NTSTATUS NTAPI x_IoDeleteSymbolicLink(PUNICODE_STRING) __asm__("_IoDeleteSymbolicLink@4");
extern CCHAR *x_KeNumberProcessors __asm__("__imp__KeNumberProcessors");

typedef struct { u32 k, p; void (__cdecl *enter)(void); u32 gdt; } CPUB;
typedef struct CL { struct CL *next; u64 guest; u32 host; u16 n, wr; PMDL mdl; } CL;       /* pages mapped together */
typedef struct TB { u64 *e; struct TB **sub; } TB;              /* one page table and where its lower ones are */
#define NH 256
typedef struct PROC {
    TB top; u32 root; KEVENT lock; u32 held, most, dead, squeezed; PVOID owner; CL *h[NH]; volatile LONG gen;
} PROC;

static CPUB cb[MAXCPU]; static struct TB *low[MAXCPU]; static u32 ncpu, is_pae, why; static volatile LONG nslot; static TB hmap; static u8 *raise_code; static volatile LONG nsw; static u32 nby[MAXCPU];
static PDEVICE_OBJECT dev; static KEVENT gate;
static volatile struct { PROC *p; LONG gen; } inside[MAXCPU];

static void zero(void *p, u32 n) { u8 *d = p; while (n--) *d++ = 0; }
static void copy(void *d, const void *s, u32 n) { n >>= 2; __asm__ __volatile__("cld; rep; movsl" : "+D"(d), "+S"(s), "+c"(n) : : "memory"); }
static void lock(PKEVENT e) { x_KeWaitForSingleObject(e, Executive, KernelMode, FALSE, 0); }
static void unlock(PKEVENT e) { x_KeSetEvent(e, 0, FALSE); }
static void cpuid(u32 l, u32 *o) { __asm__ __volatile__("cpuid" : "=a"(o[0]), "=b"(o[1]), "=c"(o[2]), "=d"(o[3]) : "0"(l), "2"(0)); }

/* ---- a call that may raise an exception: 0 or its code ---- */
u32 __cdecl seh_call(void *fn, u32 a, u32 b, u32 c);
__asm__(".text\n.globl _seh_call\n_seh_call:\n pushl %ebp\n movl %esp,%ebp\n pushl %ebx\n pushl %esi\n pushl %edi\n pushl $0\n pushl $_seh_hand\n pushl %fs:0\n movl %esp,%fs:0\n"
    " pushl 20(%ebp)\n pushl 16(%ebp)\n pushl 12(%ebp)\n call *8(%ebp)\n xorl %eax,%eax\n"
    "_seh_out:\n leal -24(%ebp),%esp\n popl %fs:0\n leal -12(%ebp),%esp\n popl %edi\n popl %esi\n popl %ebx\n popl %ebp\n ret\n"
    "_seh_hand:\n movl 4(%esp),%eax\n testl $6,4(%eax)\n jz 1f\n movl $1,%eax\n ret\n"
    "1: movl 8(%esp),%ecx\n movl (%eax),%edx\n movl %edx,8(%ecx)\n pushl %ecx\n pushl $0\n pushl %eax\n pushl $2f\n pushl %ecx\n call _RtlUnwind@16\n"
    "2: popl %ecx\n leal 24(%ecx),%ebp\n movl 8(%ecx),%eax\n jmp _seh_out\n");
static void __cdecl do_copy(void *d, const void *s, u32 n) { copy(d, s, n); }
static u32 from_user(void *d, u32 s, u32 n) { if (s & 3 || s < 0x10000 || s + n < s || s + n > 0x7FFF0000u) return 0x80000002u; return seh_call(do_copy, (u32)d, s, n); }
static u32 to_user(u32 d, const void *s, u32 n) { if (d & 3 || d < 0x10000 || d + n < d || d + n > 0x7FFF0000u) return 0x80000002u; return seh_call(do_copy, d, (u32)s, n); }
static void __cdecl do_lock(PMDL m, u32 wr, u32 x) { (void)x; x_MmProbeAndLockPages(m, UserMode, wr ? IoWriteAccess : IoReadAccess); }

/* ---- page tables with four levels ---- */
static int tb_new(TB *t, int leaf)
{
    t->e = x_ExAllocatePool(NonPagedPool, PG); t->sub = 0; if (!t->e) return 0; zero(t->e, PG);
    if (!leaf) { t->sub = x_ExAllocatePool(NonPagedPool, 512 * sizeof(TB*)); if (!t->sub) { x_ExFreePool(t->e); t->e = 0; return 0; } zero(t->sub, 512 * sizeof(TB*)); }
    return 1;
}
static u64 phys(void *p) { return (u64)x_MmGetPhysicalAddress(p).QuadPart; }
/* what the driver holds until it goes: a list for unload() */
static void *kept; static void *keep(u32 n) { void **p = x_ExAllocatePool(NonPagedPool, n), **l; if (!p) return 0; l = x_ExAllocatePool(NonPagedPool, 8); if (!l) { x_ExFreePool(p); return 0; } l[0] = kept; l[1] = p; kept = l; return p; }
static void setpte(u64 *e, u64 v) { volatile u32 *w = (volatile u32*)e; if (v & 1) { w[0] = 0; w[1] = (u32)(v >> 32); w[0] = (u32)v; } else { w[0] = 0; w[1] = 0; } }
static u64 *walk(TB *t, u64 va, int make)
{
    int sh; for (sh = 39; sh > 12; sh -= 9) {
        u32 i = (u32)(va >> sh) & 511; TB *s = t->sub[i];
        if (!s) { if (!make) return 0; s = x_ExAllocatePool(NonPagedPool, sizeof *s); if (!s) return 0; if (!tb_new(s, sh == 21)) { x_ExFreePool(s); return 0; } t->sub[i] = s; setpte(&t->e[i], phys(s->e) | 7); }
        t = s;
    }
    return &t->e[(u32)(va >> 12) & 511];
}
static void tb_free(TB *t, int skip) { int i; if (t->sub) { for (i = 0; i < 512; i++) if (t->sub[i] && i != skip) { tb_free(t->sub[i], -1); x_ExFreePool(t->sub[i]); } x_ExFreePool(t->sub); } if (t->e) x_ExFreePool(t->e); }

/* ---- one block for each processor ---- */
static int t32_map(u32 *root, u32 va, u32 pa)                   /* 32-bit tables of the way: root = page directory, or 4 entries for PAE */
{
    if (is_pae) {
        u64 *pd = (u64*)root, *t; static void *vt[4][512], *vd[4]; u32 a = va >> 30, b = (va >> 21) & 511;
        if (!(pd[a] & 1)) { t = keep(PG); if (!t) return 0; zero(t, PG); vd[a] = t; pd[a] = phys(t) | 1; }
        t = vd[a]; if (!(t[b] & 1)) { u64 *q = keep(PG); if (!q) return 0; zero(q, PG); vt[a][b] = q; t[b] = phys(q) | 3; }
        ((u64*)vt[a][b])[(va >> 12) & 511] = pa | 3; return 1;
    } else {
        u32 a = va >> 22, *t; static u32 *vt[1024];
        if (!(root[a] & 1)) { t = keep(PG); if (!t) return 0; zero(t, PG); vt[a] = t; root[a] = (u32)phys(t) | 3; }
        vt[a][(va >> 12) & 1023] = pa | 3; return 1;
    }
}
static int tl_map(u64 *root, TB *own, u32 pa) { u64 *e; own->e = root; e = walk(own, pa, 1); if (!e) return 0; setpte(e, pa | 3); return 1; }
static u64 seg(u32 lim, u32 acc, u32 fl) { return (lim & 0xffff) | (u64)acc << 40 | (u64)((lim >> 16) & 15) << 48 | (u64)fl << 52; }
static void dt(u8 *at, u32 lim, u64 base, int n) { *(u16*)at = (u16)lim; if (n == 4) *(u32*)(at + 2) = (u32)base; else *(u64*)(at + 2) = base; }
static int block(u32 i)
{
    CPUB *b = &cb[i]; u8 *k, *d; u32 p, j; u64 h = HBASE + (u64)i * BLK * PG, *g; const u32 *off; LARGE_INTEGER hi; static TB *own; TB *t;
    hi.QuadPart = 0xFFFFFFFFull; k = x_MmAllocateContiguousMemory(BLK * PG, hi); if (!k) { why = 4; return 0; }
    b->k = (u32)k;                                               /* (unload gives it back, also when the rest fails) */
    zero(k, BLK * PG); p = (u32)phys(k); copy(k, r64sw, PG); off = (const u32*)k; d = k + 2 * PG;
    if (phys(k) >> 32) { why = 4; return 0; }
    /* GDT: the selectors of x64 Windows for ring 3 (33h, 2Bh, 53h) */
    g = (u64*)(d + 0x700);
    g[1] = seg(0xfffff, 0x9B, 0xC); g[2] = seg(0xfffff, 0x9B, 0xA); g[3] = seg(0xfffff, 0x93, 0xC); g[4] = seg(0xfffff, 0xFB, 0xC); g[5] = seg(0xfffff, 0xF3, 0xC); g[6] = seg(0xfffff, 0xFB, 0xA); g[10] = seg(0xfff, 0xF3, 0x4);
    { u64 a = h + 2 * PG + 0x600; g[8] = 103 | (a & 0xffffff) << 16 | 0x89ull << 40 | (a >> 24 & 0xff) << 56; g[9] = a >> 32; }
    *(u64*)(d + 0x604) = h + 4 * PG; *(u64*)(d + 0x600 + 0x24) = h + 3 * PG + 0x400; *(u16*)(d + 0x600 + 0x66) = 104;
    /* IDT of long mode and the 256 entries */
    for (j = 0; j < 256; j++) {
        u8 *s = k + 4 * PG + 16 * j, *q = s; u64 a = h + 4 * PG + 16 * j; u32 *e = (u32*)(k + PG + 16 * j); int err = j == 8 || (j >= 10 && j <= 14) || j == 17 || j == 21 || j == 29 || j == 30;
        if (!err) { *q++ = 0x6A; *q++ = 0; } *q++ = 0x68; *(u32*)q = j; q += 4; *q++ = 0xE9; *(u32*)q = off[4] - ((u32)(q + 4 - k));
        e[0] = 0x100000 | (u32)(a & 0xffff); e[1] = ((u32)a & 0xffff0000u) | (j == 3 || j == 4 || j == 0x2E ? 0xEE00 : 0x8E00) | (j == 2 ? 1 : 0); e[2] = (u32)(a >> 32); e[3] = 0;
    }
    /* the two small tables for the way: 32-bit gate of vector 2 at 16, 64-bit gate of vector 2 at 32 */
    { u32 *e = (u32*)(d + 0x800), a = (u32)k + off[1]; e[4] = 0x80000 | (a & 0xffff); e[5] = (a & 0xffff0000u) | 0x8E00;
      e = (u32*)(d + 0x840); a = p + off[2]; e[4] = 0x80000 | (a & 0xffff); e[5] = (a & 0xffff0000u) | 0x8E00; a = p + off[3]; e[8] = 0x100000 | (a & 0xffff); e[9] = (a & 0xffff0000u) | 0x8E00; e[10] = e[11] = 0; }
    *(u32*)(d + 0x500) = (u32)k; *(u32*)(d + 0x508) = p; *(u64*)(d + 0x510) = h;
    dt(d + 0x570, 0x6F, (u32)k + 2 * PG + 0x700, 4); dt(d + 0x578, 0x3F, (u32)k + 2 * PG + 0x800, 4); dt(d + 0x580, 0x6F, p + 2 * PG + 0x700, 4); dt(d + 0x588, 0x3F, p + 2 * PG + 0x840, 4);
    dt(d + 0x590, 0x6F, h + 2 * PG + 0x700, 8); dt(d + 0x5A0, 0xFFF, h + PG, 8);
    { u32 o[4]; cpuid(1, o); *(u32*)(d + 0x524) = (o[3] >> 11) & 1; }
    /* tables of the way */
    own = keep(sizeof(TB)); if (!own) return 0; own->e = 0; own->sub = 0; low[i] = own; t = own; t->sub = x_ExAllocatePool(NonPagedPool, 2048); if (!t->sub) return 0; zero(t->sub, 2048);
    for (j = 0; j < BLK; j++) {
        u64 *e = walk(&hmap, h + j * PG, 1); if (!e) return 0; setpte(e, (p + j * PG) | 3);
        if (!tl_map((u64*)(k + 5 * PG), t, p + j * PG)) return 0;
        if (!t32_map((u32*)(k + 6 * PG), (u32)k + j * PG, p + j * PG) || !t32_map((u32*)(k + 6 * PG), p + j * PG, p + j * PG)) return 0;
    }
    ((u64*)(k + 5 * PG))[HIDX] = hmap.e[HIDX] & ~4ull; 
    b->k = (u32)k; b->p = p; b->enter = (void (__cdecl*)(void))((u32)k + off[0]); return 1;
}
static u32 here(void)                                           /* which processor: every one has its own GDT.  Interrupts are off */
{
    struct { u16 l; u32 b; } __attribute__((packed)) g; u32 i, n; __asm__ __volatile__("sgdt %0" : "=m"(g));
    n = nslot; for (i = 0; i < n && i < ncpu; i++) if (cb[i].gdt == g.b) return i;
    i = __sync_fetch_and_add(&nslot, 1); if (i >= ncpu) { __sync_fetch_and_add(&nslot, -1); return ~0u; }
    cb[i].gdt = g.b; return i;
}

/* ---- memory of the program ---- */
static CL **hslot(PROC *p, u64 g) { return &p->h[(u32)(g >> 16) & (NH - 1)]; }
static void cl_free(CL *c) { x_MmUnlockPages(c->mdl); x_ExFreePool(c->mdl); x_ExFreePool(c); }
/* other processors may still run threads of this program with the old tables: their next interrupt ends that */
static void settle(PROC *p)
{
    u32 i; LARGE_INTEGER t; t.QuadPart = -10000; if (ncpu < 2) return;
    for (i = 0; i < ncpu; i++) { LONG g = inside[i].gen; while (inside[i].p == p && inside[i].gen == g) x_KeDelayExecutionThread(KernelMode, FALSE, &t); }
}
static void unmap(PROC *p, u64 lo, u64 hi)                      /* lock is held; whole clusters */
{
    u32 b; CL *c, **q, *gone = 0; u32 i; 
    for (b = 0; b < NH; b++) for (q = &p->h[b]; (c = *q) != 0; ) {
        if (c->guest < hi && c->guest + c->n * PG > lo) { for (i = 0; i < c->n; i++) { u64 *e = walk(&p->top, c->guest + i * PG, 0); if (e) setpte(e, 0); } *q = c->next; c->next = gone; gone = c; p->held -= c->n; }
        else q = &c->next;
    }
    if (gone) settle(p);
    while ((c = gone) != 0) { gone = c->next; cl_free(c); }
}
static u32 map(PROC *p, u64 guest, u32 host, u32 n, u32 wr)
{
    CL *c; PMDL m; u32 i, st, *pf; guest &= ~4095ull; host &= ~4095u; wr = !!wr;
    if (!n || n > 256 || host < 0x10000 || host + n * PG > 0x7FFF0000u || (guest >> 47) || !p->root) return 0xC000000Du;
    unmap(p, guest, guest + n * PG);
    if (p->held + n > p->most) unmap(p, 0, ~0ull);
    c = x_ExAllocatePool(NonPagedPool, sizeof *c); m = x_ExAllocatePool(NonPagedPool, sizeof(MDL) + n * 4); if (!c || !m) { if (c) x_ExFreePool(c); if (m) x_ExFreePool(m); return 0xC000009Au; }
    zero(m, sizeof(MDL)); m->Size = (CSHORT)(sizeof(MDL) + n * 4); m->StartVa = (PVOID)host; m->ByteCount = n * PG;
    st = seh_call(do_lock, (u32)m, wr, 0);
    if ((st == 0xC00000A1u || st == 0xC000009Au) && p->held) {   /* more than Windows lets this process lock: give all back, hold less from now on */
        if (p->held + n > 512) p->most = p->held; unmap(p, 0, ~0ull); p->squeezed++; st = seh_call(do_lock, (u32)m, wr, 0); }
    if (st) { x_ExFreePool(c); x_ExFreePool(m); return st; }
    pf = (u32*)(m + 1); c->guest = guest; c->host = host; c->n = (u16)n; c->wr = (u16)wr; c->mdl = m;
    for (i = 0; i < n; i++) { u64 *e = walk(&p->top, guest + i * PG, 1); if (!e) { while (i--) setpte(walk(&p->top, guest + i * PG, 0), 0); cl_free(c); return 0xC000009Au; } setpte(e, (u64)pf[i] << 12 | (wr ? 7 : 5)); }
    c->next = *hslot(p, guest); *hslot(p, guest) = c; p->held += n; return 0;
}
static u32 proc_new(PFILE_OBJECT f, u32 most)
{
    PROC *p; if (f->FsContext) return 0xC0000022u;
    p = x_ExAllocatePool(NonPagedPool, sizeof *p); if (!p) return 0xC000009Au; zero(p, sizeof *p);
    if (!tb_new(&p->top, 0)) { x_ExFreePool(p); return 0xC000009Au; }
    p->root = (u32)phys(p->top.e); if (phys(p->top.e) >> 32) { tb_free(&p->top, -1); x_ExFreePool(p); return 0xC000009Au; }
    p->top.e[HIDX] = hmap.e[HIDX] & ~4ull; p->most = most < 256 ? 256 : most; p->owner = (PVOID)IoGetCurrentProcess(); x_KeInitializeEvent(&p->lock, SynchronizationEvent, TRUE); f->FsContext = p; return 0;
}
static void proc_end(PFILE_OBJECT f) { PROC *p = f->FsContext; if (!p) return; lock(&p->lock); p->dead = 1; unmap(p, 0, ~0ull); unlock(&p->lock); }

/* ---- running ---- */
static u32 run(PROC *p, u32 at)
{
    R64RUN q; u8 raw[sizeof(RUNCTX) + 16]; RUNCTX *c = (RUNCTX*)(((u32)raw + 15) & ~15u); u32 st, i, v, pend; u8 *d;
    if ((st = from_user(&q, at, sizeof q)) != 0 || (st = from_user(c, q.ctx, sizeof *c)) != 0) return st;
    if (p->owner != (PVOID)IoGetCurrentProcess() || p->dead) return 0xC0000022u;
    if (q.npages) { lock(&p->lock); st = map(p, q.guest, q.host, q.npages, q.write); unlock(&p->lock); q.result = st; if (st) return to_user(at, &q, sizeof q); }
    /* nothing the processor would refuse */
    if ((long long)(c->rip << 16) >> 16 != (long long)c->rip || (long long)(c->gsbase << 16) >> 16 != (long long)c->gsbase || (long long)(c->fsbase << 16) >> 16 != (long long)c->fsbase) return 0xC000000Du;
    c->rflags = (c->rflags & 0x240DD5) | 0x202; *(u32*)(c->fx + 24) &= 0xffff;
    __asm__ __volatile__("cli" : : : "memory");
    i = here(); if (i == ~0u) { __asm__ __volatile__("sti" : : : "memory"); return 0xC00000BBu; }
    d = (u8*)cb[i].k + 2 * PG; copy(d, c, sizeof *c); *(u32*)(d + 0x518) = p->root; *(u32*)(d + 0x51C) = 0;
    inside[i].p = p; __sync_synchronize();
    cb[i].enter();
    inside[i].p = 0; inside[i].gen++; nsw++; nby[i]++;
    copy(c, d, sizeof *c); pend = *(u32*)(d + 0x520); *(u32*)(d + 0x520) = 0; v = c->vec;
    if ((v >= 32 && v < 256 && v != 0x2E) || v == 2 || v == 18) {       /* the hardware's: Windows' handler does it now, on this processor */
        void (*f)(void) = (void (*)(void))(raise_code + 4 * v); f(); c->vec = R64_TICK;
    }
    __asm__ __volatile__("sti" : : : "memory");
    if (pend) { void (*f)(void) = (void (*)(void))(raise_code + 8); f(); }
    return to_user(q.ctx, c, sizeof *c);
}

static NTSTATUS NTAPI ioctl(PDEVICE_OBJECT o, PIRP irp)
{
    PIO_STACK_LOCATION s = irp->Tail.Overlay.CurrentStackLocation; u32 st = 0xC0000010u, n = 0, in = (u32)s->Parameters.DeviceIoControl.Type3InputBuffer, il = s->Parameters.DeviceIoControl.InputBufferLength, ol = s->Parameters.DeviceIoControl.OutputBufferLength; PROC *p = s->FileObject->FsContext; (void)o;
    switch (s->Parameters.DeviceIoControl.IoControlCode) {
    case R64_QUERY: { R64QUERY q; if (ol < sizeof q) { st = 0xC0000023u; break; } zero(&q, sizeof q); q.version = R64_VERSION; q.longmode = !why; q.pae = is_pae; q.cpus = ncpu; q.why = why; q.switches = nsw; { u32 k; for (k = 0; k < 8; k++) q.by[k] = nby[k]; } if (p) { q.held = p->held; q.most = p->most; q.squeezed = p->squeezed; } st = to_user((u32)irp->UserBuffer, &q, sizeof q); n = sizeof q; break; }
    case R64_OPEN: { u32 m; if (il < 4) { st = 0xC000000Du; break; } st = why ? 0xC00000BBu : from_user(&m, in, 4); if (!st) st = proc_new(s->FileObject, m); break; }
    case R64_RUN: if (il < sizeof(R64RUN) || !p) { st = 0xC000000Du; break; } st = run(p, in); break;
    case R64_UNMAP: { u64 r[2]; if (il < 16 || !p) { st = 0xC000000Du; break; } st = from_user(r, in, 16); if (!st) { lock(&p->lock); unmap(p, r[0], r[1]); unlock(&p->lock); } break; }
    }
    irp->IoStatus.Status = st; irp->IoStatus.Information = st ? 0 : n; x_IoCompleteRequest(irp, 0); return st;
}
static NTSTATUS NTAPI create(PDEVICE_OBJECT o, PIRP irp)
{
    PIO_STACK_LOCATION s = irp->Tail.Overlay.CurrentStackLocation; (void)o;
    if (s->MajorFunction == IRP_MJ_CLEANUP) proc_end(s->FileObject);
    else if (s->MajorFunction == IRP_MJ_CLOSE && s->FileObject->FsContext) { PROC *p = s->FileObject->FsContext; p->top.e[HIDX] = 0; tb_free(&p->top, -1); x_ExFreePool(p); s->FileObject->FsContext = 0; }
    irp->IoStatus.Status = 0; irp->IoStatus.Information = 0; x_IoCompleteRequest(irp, 0); return 0;
}
/* No handle is open any more when Windows calls this (it waits for the last one), so no processor is on the way.
 * REXSETUP puts a newer driver in place without a restart, and REXUNINS takes it away. */
static void give_back(void)
{
    u32 i;
    for (i = 0; i < MAXCPU; i++) if (low[i]) { low[i]->e = 0; tb_free(low[i], -1); }           /* (its top table is in the block) */
    tb_free(&hmap, -1);
    for (i = 0; i < MAXCPU; i++) if (cb[i].k) x_MmFreeContiguousMemory((PVOID)cb[i].k);
    while (kept) { void **l = kept; kept = l[0]; x_ExFreePool(l[1]); x_ExFreePool(l); }
}
static VOID NTAPI unload(PDRIVER_OBJECT drv) { UNICODE_STRING b; (void)drv; RtlInitUnicodeString(&b, L"\\DosDevices\\REX64"); x_IoDeleteSymbolicLink(&b); IoDeleteDevice(dev); give_back(); }
NTSTATUS NTAPI DriverEntry(PDRIVER_OBJECT drv, PUNICODE_STRING reg)
{
    UNICODE_STRING a, b; NTSTATUS st; u32 o[4], f1, f2, i; (void)reg;
    __asm__ __volatile__("pushfl; popl %0; movl %0,%1; xorl $0x200000,%0; pushl %0; popfl; pushfl; popl %0; pushl %1; popfl" : "=&r"(f1), "=&r"(f2));
    if (!((f1 ^ f2) & 0x200000)) why = 1; else { cpuid(0x80000000u, o); if (o[0] < 0x80000001u) why = 1; else { cpuid(0x80000001u, o); if (!(o[3] >> 29 & 1)) why = 1; } }
    if (!why) {
        u32 cr4; __asm__ __volatile__("movl %%cr4,%0" : "=r"(cr4)); is_pae = (cr4 >> 5) & 1; ncpu = (u32)(u8)*x_KeNumberProcessors; if (!ncpu || ncpu > MAXCPU) why = 2;
        if (!why && !tb_new(&hmap, 0)) why = 3;
        for (i = 0; !why && i < ncpu; i++) if (!block(i) && !why) why = 3;
        if (!why) { raise_code = keep(1024); if (!raise_code) why = 3; else for (i = 0; i < 256; i++) *(u32*)(raise_code + 4 * i) = 0xC300CDFBu | i << 16; }       /* sti ; int n ; ret: the interrupt sees interrupts on */
    }
    x_KeInitializeEvent(&gate, SynchronizationEvent, TRUE);
    RtlInitUnicodeString(&a, L"\\Device\\REX64"); RtlInitUnicodeString(&b, L"\\DosDevices\\REX64");
    st = IoCreateDevice(drv, 0, &a, 0x8064, 0, FALSE, &dev); if (st < 0) { give_back(); return st; }
    st = IoCreateSymbolicLink(&b, &a); if (st < 0) { IoDeleteDevice(dev); give_back(); return st; }
    drv->MajorFunction[IRP_MJ_CREATE] = drv->MajorFunction[IRP_MJ_CLOSE] = drv->MajorFunction[IRP_MJ_CLEANUP] = create; drv->MajorFunction[IRP_MJ_DEVICE_CONTROL] = ioctl; dev->Flags &= ~DO_DEVICE_INITIALIZING;
    drv->DriverUnload = unload; return 0;
}
