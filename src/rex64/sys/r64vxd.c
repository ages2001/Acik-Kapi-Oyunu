/*
 * RetroExtender - REX64.VXD: x64 code runs on the processor itself under
 * Windows 95, 98 and ME, on processors with long mode.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 *
 * The same source as REX64.SYS (r64sys.c); here is what differs: a dynamic
 * VxD, opened by CreateFile("\\.\...REX64.VXD") and asked by
 * DeviceIoControl.  VMM uses one processor and paging without PAE.
 *
 * Between Windows 9x and a program there is no border that a driver could
 * defend: every program can write into the system.  An address REX64.EXE gives
 * is looked at for its range only; a page that is not there stops the program.
 */
#define R64_VXD
#define R64VXD_SERVICES
#include "r64vxd.h"
typedef unsigned int x32;
static x32 __cdecl do_lock(PMDL m, x32 wr, x32 x);
/* Windows' entry for a page: VMM shows its tables from FF800000h on, the directory among them at FFBFE000h (compared with _CopyPageTable
 * when the driver is loaded; plain = 0: the service is asked) */
#define PTBITS 0xFFFFF007u                                      /* where it is, there, writable, for programs */
static int plain;
static inline x32 entry(x32 va)
{
    x32 e = 0; if (!plain) { v_CopyPageTable(va >> 12, 1, &e, 0); return e & PTBITS; }
    return ((x32*)0xFFBFE000u)[va >> 22] & 1 ? ((x32*)0xFF800000u)[va >> 12] & PTBITS : 0;
}
static void x_MmUnlockPages(PMDL m)                             /* a page that is another one now was given back with its lock */
{
    x32 a = (x32)m->StartVa, n = m->ByteCount >> 12, *was = (x32*)(m + 1) + n, i; for (i = 0; i < n; i++) if (entry(a + i * 4096) == was[i]) v_LinPageUnLock((a >> 12) + i, 1, m->wr ? PGDIRTY : 0);
}
#define x_MmFreeContiguousMemory(p) v_PageFree(p, 0)
#define NCPU 1
#define SynchronizationEvent 0
#define TRUE 1
#define FALSE 0
static PVOID now;                                               /* who asks: tagProcess of the request (set before every call; a VxD is not interrupted by other threads unless it waits) */
#define OWNER(f) (((HND*)(f))->tag)
typedef struct { FILE_OBJECT f; x32 h; PVOID tag; int used; } HND;       /* an open handle (h may be 0: seen on 98) */
static x32 __cdecl seh_call(x32 (__cdecl *fn)(PMDL, x32, x32), x32 a, x32 b, x32 c) { return fn((PMDL)a, b, c); }
static inline void v_copy(void *d, const void *s, x32 n) { n >>= 2; __asm__ __volatile__("cld; rep; movsl" : "+D"(d), "+S"(s), "+c"(n) : : "memory"); }
static x32 from_user(void *d, x32 s, x32 n) { if (s & 3 || s < 0x10000 || s + n < s || s + n > 0xC0000000u) return 0x80000002u; v_copy(d, (void*)s, n); return 0; }
static x32 to_user(x32 d, const void *s, x32 n) { if (d & 3 || d < 0x10000 || d + n < d || d + n > 0xC0000000u) return 0x80000002u; v_copy((void*)d, s, n); return 0; }
#include "r64sys.c"

/* lock the pages and find out where they are.  0C0000005h: one is not there, or nobody may write to it */
static u32 __cdecl do_lock(PMDL m, u32 wr, u32 x)
{
    u32 pg = (u32)m->StartVa >> 12, n = m->ByteCount >> 12, *pf = (u32*)(m + 1), i, fl = wr ? PGDIRTY : 0; (void)x; m->wr = (short)wr;
    if (!v_LinPageLock(pg, n, fl)) return 0xC0000005u;
    v_CopyPageTable(pg, n, pf, 0);
    for (i = 0; i < n; i++) { if (!(pf[i] & 1) || !(pf[i] & 4) || (wr && !(pf[i] & 2))) { v_LinPageUnLock(pg, n, fl); return 0xC0000005u; } pf[n + i] = pf[i] & PTBITS; pf[i] >>= 12; }
    return 0;
}

/* No function of Windows 9x can be watched for memory that goes away or changes (NTDLL's are on NT): KERNEL32 frees the stacks of threads,
 * its heaps give single pages back, GDI its bitmaps.  So before x64 code goes on, the entry of each page the program has here is compared
 * with Windows' own.  All of it with interrupts off up to the switch: nobody can change one in between. */
static void fresh(PROC *p)
{
    u32 b, i; CL *c; u64 g; u32 n;
again: __asm__ __volatile__("cli" : : : "memory");
    for (b = 0; b < NH; b++) for (c = p->h[b]; c; c = c->next) {
        const u32 *was = (u32*)(c->mdl + 1) + c->n; n = c->n;
        for (i = 0; i < n; i++) if (entry(c->host + i * PG) != was[i]) {
            g = c->guest; __asm__ __volatile__("sti" : : : "memory"); lock(&p->lock); unmap(p, g, g + n * PG); unlock(&p->lock); goto again; }
    }
}

typedef struct { u32 i1, vm, i2, code, in, il, out, ol, ret, ov, h; PVOID tag; } DIOC;
#define NHND 32
static HND hnd[NHND];
static HND *find(u32 h, PVOID tag, int make)
{
    int i; for (i = 0; i < NHND; i++) if (hnd[i].used && hnd[i].h == h && hnd[i].tag == tag) return &hnd[i];
    if (make) for (i = 0; i < NHND; i++) if (!hnd[i].used) { hnd[i].used = 1; hnd[i].h = h; hnd[i].tag = tag; hnd[i].f.FsContext = 0; return &hnd[i]; }
    return 0;
}
static void gone(HND *f)
{
    PROC *p = f->f.FsContext; if (!p) return;
    lock(&p->lock); p->dead = 1; unmap(p, 0, ~0ull); unlock(&p->lock); v_KeGone(&p->lock);
    p->top.e[HIDX] = 0; tb_free(&p->top, -1); x_ExFreePool(p); f->f.FsContext = 0;
}
static u32 dioc(DIOC *d)                                        /* 0, or the number that GetLastError gives */
{
    HND *f; PROC *p; u32 st = 1, n = 0; now = d->tag;
    if (d->code == 0) return 0;                                 /* CreateFile */
    if (d->code == 0xFFFFFFFFu) { f = find(d->h, d->tag, 0); if (f) { gone(f); f->used = 0; } return 0; }          /* the handle is closed, or its process has ended */
    f = find(d->h, d->tag, d->code == R64_OPEN); p = f ? f->f.FsContext : 0;
    switch (d->code) {
    case R64_QUERY: { R64QUERY q; if (d->ol < sizeof q) return 122; zero(&q, sizeof q); q.version = R64_VERSION; q.longmode = !why; q.pae = is_pae; q.cpus = ncpu; q.why = why; q.switches = nsw; q.nx = has_nx; q.seed = seed; q.by[0] = nby[0]; if (p) { q.held = p->held; q.most = p->most; q.squeezed = p->squeezed; } st = to_user(d->out, &q, sizeof q); n = sizeof q; break; }
    case R64_OPEN: { u32 m; if (!f) return 8; if (d->il < 4) return 87; st = why ? 0xC00000BBu : from_user(&m, d->in, 4); if (!st) st = proc_new(&f->f, m); break; }
    case R64_RUN: if (d->il < sizeof(R64RUN) || !p) return 87; st = run(&f->f, d->in); break;
    case R64_UNMAP: { u64 r[2]; if (d->il < 16 || !p) return 87; st = from_user(r, d->in, 16); if (!st) { lock(&p->lock); unmap(p, r[0], r[1]); unlock(&p->lock); } break; }
    }
    if (!st && d->ret) *(u32*)d->ret = n;
    return !st ? 0 : st == 1 ? 1 : st == 0xC000009Au ? 8 : st == 0xC0000005u ? 998 : st == 0xC00000BBu ? 50 : st == 0xC0000022u ? 5 : 87;
}
/* what VMM says: 1Bh loaded, 1Ch to be unloaded, 23h DeviceIoControl */
u32 __cdecl v_control(u32 what, u32 esi)
{
    int i;
    switch (what) {
    case 0x1B: { u32 e = 0, a = (u32)&plain; v_CopyPageTable(a >> 12, 1, &e, 0); plain = (((u32*)0xFFBFE000u)[a >> 22] & 1) && ((u32*)0xFF800000u)[a >> 12] >> 12 == e >> 12 && (e & 1); } begin(); return 1;                               /* (stays also when the processor cannot do it: R64_QUERY says why) */
    case 0x1C: for (i = 0; i < NHND; i++) if (hnd[i].used) { gone(&hnd[i]); hnd[i].used = 0; } give_back(); return 1;
    case 0x23: return dioc((DIOC*)esi);
    }
    return 1;
}
__asm__(".text\n.globl _v_ctl\n_v_ctl:\n cld\n cmpl $0x23,%eax\n je 1f\n cmpl $0x1B,%eax\n je 1f\n cmpl $0x1C,%eax\n je 1f\n clc\n ret\n"
    "1: pushl %esi\n pushl %eax\n call _v_control\n addl $8,%esp\n clc\n ret\n");
extern void v_ctl(void);
/* the device's description: exported by the number 1.  95 wants the end of it as it is here */
struct DDB { u32 next; u16 sdk, dev; u8 major, minor; u16 flags; char name[8]; u32 order; void (*ctl)(void); u32 v86, pm, v86at, pmat, ref, svc, nsvc, w32, prev, size, r1, r2, r3; }
REX64_DDB __attribute__((section(".data"))) = { 0, 0x400, 0, 1, 3, 0, { 'R','E','X','6','4',' ',' ',' ' }, 0x80000000u, v_ctl, 0, 0, 0, 0, 0, 0, 0, 0, 0x50726576, 0x50, 0x52737631, 0x52737632, 0x52737633 };
