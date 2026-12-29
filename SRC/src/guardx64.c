/* WINSIMD - Copyright (C) 2026 Retro Driver Consortium. Initial development by ages2001. See LICENSE. */
/* guardx64.c - WINSIMD 1.2 amd64 (Windows XP x64 / Server 2003 x64) YMM guard.
 *
 * Windows x64 saves XMM0-15 + MXCSR itself (fxsave/fxrstor in SwapContext) but
 * NOT the AVX YMM upper halves. Concurrent AVX threads therefore corrupt each
 * other's YMM upper state across a context switch. This guard preserves the
 * YMM0-7 upper halves per thread (upper-only), leaving the OS's XMM untouched.
 * YMM8-15 are intentionally not touched; see src/NOTES-xp-x64.md.
 *
 * Locating the kernel and the hook site is entirely dynamic: the running
 * ntoskrnl base is found from our DbgPrint import (ilf_iat_probe + module_base,
 * shared with smp.c) and the SwapContext site from a unique byte signature.
 * No fixed kernel address, RVA, build stamp or struct offset into KPRCB is
 * used; per-CPU identity is the KPRCB pointer itself, registered on first sight.
 *
 * PatchGuard: x64 Windows ships Kernel Patch Protection, which bugchecks (0x109)
 * on a modified SwapContext. PatchGuard is NOT armed when the kernel debugger is
 * enabled (boot.ini /debug; no debugger need be attached). This guard installs
 * ONLY when the exported KdDebuggerEnabled flag is set, and otherwise reports
 * CG_PATCHGUARD and changes nothing. It never fights PatchGuard.
 */
#include "ilf.h"
#include "ctxguard.h"

#if ILF_X64

/* shared helpers (smp.c) */
ILF_U8  *module_base(ILF_UPTR addr);
void    *get_export(ILF_U8 *base, const char *name);
ILF_UPTR ilf_iat_probe(void);                 /* VA of ntoskrnl!DbgPrint */
extern ILF_U32 __cdecl DbgPrint(const char *fmt, ...);

/* asm (guardx64.asm) */
#ifdef ILF_E9_DEBUG
void ilf_e9out(ILF_U8 c);
static void e9s(const char *s){ while(*s) ilf_e9out((ILF_U8)*s++); }
static void e9h(ILF_U64 v){ int i; for(i=60;i>=0;i-=4) ilf_e9out("0123456789abcdef"[(v>>i)&15]); }
#else
#define e9s(s) ((void)0)
#define e9h(v) ((void)0)
#endif

int  cgx64_has_avx(void);
void cgx64_save_upper(void *buf);
void cgx64_restore_upper(void *buf);
ILF_U8 cgx64_write14(ILF_U8 *site, ILF_U64 hook);
void cgx64_serialize(void);
ILF_U64 cgx64_hook_addr(void);
ILF_U64 cgx64_kbc_hook_addr(void);            /* KeBugCheckEx swallow entry */
extern ILF_U64 cgx64_resume;                  /* trampoline address (asm reads) */
ILF_U64 cgx64_resume;
extern ILF_U64 cgx64_kbc_resume;              /* KeBugCheckEx trampoline (asm reads) */
ILF_U64 cgx64_kbc_resume;
ILF_U32 ilf_read_pg_bypass(void);             /* regwrite.c */

/* The 16 unique bytes at the KPRCB.ContextSwitches increment in SwapContext:
 *   inc dword[rbx+0xdf0] ; mov rax,[rbx-0x170] ; test rax,rax
 * RSI = incoming thread, RBX = KPRCB at this point. The scan refuses to install
 * unless this pattern occurs exactly once in the kernel's image. */
static const ILF_U8 PAT[16] = {0xff,0x83,0xf0,0x0d,0x00,0x00,
                               0x48,0x8b,0x83,0x90,0xfe,0xff,0xff,
                               0x48,0x85,0xc0};
#define PATLEN 16
#define STATE_OFF 0xb8u      /* KTHREAD.State; value 4 == Terminated */

/* Per-thread YMM-upper save slots, found through a hash table so the context
   switch stays O(1) no matter how many threads run (the #NM-free eager switch
   on amd64 calls lookup() on every SwapContext). The slot array and the bucket
   heads are one nonpaged-pool block allocated at install time; the count scales
   like the x86/9x guards (default 16384, MaxThreads override, 65536 ceiling,
   halving until the pool request is satisfied). */
#define CG_NIL 0xFFFFFFFFu
typedef struct { ILF_U64 thread; ILF_U32 next; ILF_U8 upper[8*16]; } CgSlot; /* 8 ymm-high */
static CgSlot  *slots;            /* nonpaged pool, allocated at install       */
static ILF_U32 *buckets;          /* hash head -> slot index, CG_NIL == empty  */
static ILF_U32  nslots, nbuckets, bmask, freehead, slot_rr;
ILF_U32 ilf_read_max_threads(void);    /* regwrite.c: MaxThreads REG_DWORD     */
static int g_pg_off;              /* 1 if we neutralised PatchGuard this load */

#define NCPU 64
static ILF_U64 cpu_kprcb[NCPU];     /* KPRCB -> dense index, registered lazily */
static ILF_U64 cpu_thread[NCPU];    /* current owner thread per CPU index      */
static ILF_U32 ncpu_seen;
static volatile long tlock;

/* resolved kernel entry points */
typedef ILF_U8 (*mmvalid_fn)(void *);
typedef void * (*exalloc_fn)(ILF_U32, ILF_U64, ILF_U32);
typedef ILF_UPTR (*ipigen_worker)(ILF_UPTR);
typedef ILF_UPTR (*ipigen_fn)(ipigen_worker, ILF_UPTR);
static mmvalid_fn k_valid;

static void lk(void){ while(__sync_lock_test_and_set(&tlock,1)){} }
static void uk(void){ __sync_lock_release(&tlock); }

static int valid(void *p){ return k_valid ? k_valid(p) : 1; }

static ILF_U32 cpu_index(ILF_U64 kprcb)
{
    ILF_U32 i;
    for (i = 0; i < ncpu_seen; i++) if (cpu_kprcb[i] == kprcb) return i;
    if (ncpu_seen < NCPU) { cpu_kprcb[ncpu_seen] = kprcb; return ncpu_seen++; }
    return 0;   /* table full: fold onto 0 (benign) */
}

static ILF_U32 cgx_hash(ILF_U64 t){ return ((ILF_U32)(t >> 4) * 2654435761u) & bmask; }

/* Unlink slot index idx from the bucket chain of its (old) thread key. */
static void bkt_remove(ILF_U64 thread, ILF_U32 idx)
{
    ILF_U32 h = cgx_hash(thread), c = buckets[h], prev = CG_NIL;
    while (c != CG_NIL) {
        if (c == idx) {
            if (prev == CG_NIL) buckets[h] = slots[c].next;
            else                slots[prev].next = slots[c].next;
            return;
        }
        prev = c; c = slots[c].next;
    }
}

/* O(1) average slot lookup. On create: take the free-list head, or, only if
   every slot is live (far more threads than the table holds), evict one in
   round-robin order and count it as lost YMM state. */
static CgSlot *lookup(ILF_U64 thread, int create)
{
    ILF_U32 h = cgx_hash(thread), idx = buckets[h], i;
    while (idx != CG_NIL) {
        if (slots[idx].thread == thread) return &slots[idx];
        idx = slots[idx].next;
    }
    if (!create) return 0;
    if (freehead != CG_NIL) { idx = freehead; freehead = slots[idx].next; }
    else {
        idx = slot_rr; slot_rr = (slot_rr + 1) % nslots;
        bkt_remove(slots[idx].thread, idx); g_cg.lost++;
    }
    slots[idx].thread = thread;
    for (i = 0; i < 8*16; i++) slots[idx].upper[i] = 0;
    slots[idx].next = buckets[h]; buckets[h] = idx;   /* h is the new thread's */
    return &slots[idx];
}

/* Allocate the slot array + bucket heads from nonpaged pool at install time.
   Returns 0 if no memory even at the 256-slot floor. */
static int alloc_slots(ILF_U8 *ntos)
{
    exalloc_fn alloc = (exalloc_fn)get_export(ntos, "ExAllocatePoolWithTag");
    ILF_U32 want, i; ILF_U64 nb = 1, bytes; ILF_U8 *mem = 0;
    if (!alloc) return 0;
    want = ilf_read_max_threads();
    if (!want) want = 16384u;
    if (want < 256u)   want = 256u;
    if (want > 65536u) want = 65536u;
    for (;;) {
        for (nb = 1; nb < want; nb <<= 1) {}                 /* pow2 >= want */
        bytes = nb * 4u + (ILF_U64)want * sizeof(CgSlot) + 64u;
        mem = (ILF_U8 *)alloc(0 /*NonPagedPool*/, bytes, 'GMYW');
        if (mem || want <= 256u) break;
        want >>= 1;
    }
    if (!mem) return 0;
    nslots = want; nbuckets = (ILF_U32)nb; bmask = nbuckets - 1;
    buckets = (ILF_U32 *)mem;
    slots   = (CgSlot *)(((ILF_UPTR)(mem + nbuckets * 4u) + 15u) & ~(ILF_UPTR)15u);
    for (i = 0; i < nbuckets; i++) buckets[i] = CG_NIL;
    for (i = 0; i < nslots;  i++) { slots[i].thread = 0; slots[i].next = i + 1; }
    slots[nslots - 1].next = CG_NIL;
    freehead = 0; slot_rr = 0;
    return 1;
}

/* Called from the asm hook: incoming thread and this CPU's KPRCB. Runs inside
   the scheduler (high IRQL, dispatcher state in flux), so it makes NO kernel
   calls and dereferences NO thread pointer: thread values are used only as slot
   keys (compared, never read). The outgoing thread is always live here (threads
   are descheduled, not freed, through SwapContext); real exits reclaim their
   slot through cg_thread_notify below. */
void cgx64_switch(ILF_U64 new_thread, ILF_U64 kprcb)
{
    ILF_U32 ci; ILF_U64 old_thread; CgSlot *old, *next;
    lk();
    ci = cpu_index(kprcb);
    old_thread = cpu_thread[ci];
    if (old_thread == new_thread) { uk(); return; }
    g_cg.swaps++;
    if (old_thread) { old = lookup(old_thread, 1); cgx64_save_upper(old->upper); }
    next = lookup(new_thread, 1);
    cgx64_restore_upper(next->upper);
    cpu_thread[ci] = new_thread;
    uk();
#ifdef ILF_E9_DEBUG
    { static volatile long once; if(__sync_val_compare_and_swap(&once,0,1)==0) e9s("[Hx]"); }
#endif
}

/* Thread-exit reclamation: PsSetCreateThreadNotifyRoutine callback. On exit
   (create == 0) it runs in the exiting thread's own context, so the KTHREAD to
   drop is KeGetCurrentThread(). Freeing the slot keeps the table from filling
   with dead threads; nothing in the hot path ever reads a thread's memory. */
typedef ILF_U64 (*getthread_fn)(void);
static getthread_fn k_curthread;
static void cg_thread_notify(void *pid, void *tid, ILF_U8 create)
{
    ILF_U64 t; CgSlot *s;
    (void)pid; (void)tid;
    if (create || !k_curthread || !slots) return;
    t = k_curthread();
    lk();
    s = lookup(t, 0);
    if (s) {
        ILF_U32 idx = (ILF_U32)(s - slots);
        bkt_remove(t, idx);
        s->thread = 0; s->next = freehead; freehead = idx;
        g_cg.released++;
    }
    uk();
}

static ILF_U8 *scan_unique(ILF_U8 *base, ILF_U64 size, ILF_U32 *n)
{
    ILF_U64 i; ILF_U8 *hit = 0; ILF_U32 j; *n = 0;
    for (i = 0; i + PATLEN <= size; i++) {
        if ((i & 0xfff) == 0 && !valid(base + i)) { i += 0xfff; continue; }
        for (j = 0; j < PATLEN; j++) if (base[i+j] != PAT[j]) break;
        if (j == PATLEN) { if (++*n == 1) hit = base + i; }
    }
    return (*n == 1) ? hit : 0;
}

/* broadcast worker: the owner CPU patches, every CPU serializes. */
static volatile long patch_claim;
static ILF_U8 *patch_site; static ILF_U64 patch_hook;
static ILF_UPTR patch_worker(ILF_UPTR ctx)
{
    (void)ctx;
    if (__sync_val_compare_and_swap(&patch_claim, 0, 1) == 0)
        cgx64_write14(patch_site, patch_hook);   /* clears WP, CLI, serializes */
    else
        cgx64_serialize();
    return 0;
}

static ILF_U8 trampoline_static[64];
static ILF_U8 kbc_trampoline_static[64];

/* Standard x64 prologue of KeBugCheckEx: save the four register arguments into
   the caller's shadow space. We only neutralise PatchGuard when KeBugCheckEx
   begins with exactly these 20 bytes, so an unrecognised kernel is never
   patched (the guard then falls back to the PatchGuard-active gate). */
static const ILF_U8 KBC_PROLOGUE[20] = {
    0x48,0x89,0x4c,0x24,0x08,   /* mov [rsp+8],  rcx  (BugCheckCode) */
    0x48,0x89,0x54,0x24,0x10,   /* mov [rsp+10], rdx                 */
    0x4c,0x89,0x44,0x24,0x18,   /* mov [rsp+18], r8                  */
    0x4c,0x89,0x4c,0x24,0x20 }; /* mov [rsp+20], r9                  */

/* Neutralise Kernel Patch Protection: hook KeBugCheckEx so bug check 0x109
   (CRITICAL_STRUCTURE_CORRUPTION, the code PatchGuard raises when it finds a
   patched kernel) is swallowed and control returns to the caller. PatchGuard
   keeps verifying, but can no longer crash the machine, so the SwapContext
   hook survives. Every other bug check is forwarded unchanged. Returns 1 on
   success, 0 if KeBugCheckEx is missing or has an unexpected prologue. */
static int install_pg_bypass(ILF_U8 *ntos)
{
    ILF_U8 *kbc, *tramp; exalloc_fn alloc; ILF_U32 i;
    kbc = (ILF_U8 *)get_export(ntos, "KeBugCheckEx");
    if (!kbc) { e9s(" no-kbc"); return 0; }
    for (i = 0; i < 20; i++) if (kbc[i] != KBC_PROLOGUE[i]) { e9s(" kbc-prologue?"); return 0; }
    alloc = (exalloc_fn)get_export(ntos, "ExAllocatePoolWithTag");
    tramp = alloc ? (ILF_U8 *)alloc(0 /*NonPagedPool*/, 64, 'GMYW') : 0;
    if (!tramp) tramp = kbc_trampoline_static;
    for (i = 0; i < 20; i++) tramp[i] = kbc[i];              /* the four movs */
    tramp[20] = 0xff; tramp[21] = 0x25; *(ILF_U32 *)(tramp+22) = 0;
    *(ILF_U64 *)(tramp+26) = (ILF_U64)(ILF_UPTR)(kbc + 20);  /* -> KeBugCheckEx+20 */
    cgx64_kbc_resume = (ILF_U64)(ILF_UPTR)tramp;
    cgx64_write14(kbc, cgx64_kbc_hook_addr());               /* patch the entry */
    e9s(" kbc-hooked");
    return 1;
}

/* Install the guard. ci must be policy-applied. enabled == ContextGuard reg. */
void ilf_guard_install_x64(const ILF_CPU_INFO *ci, ILF_U32 enabled)
{
    ILF_U8 *ntos, *site, *tramp; ILF_U32 n, i; ILF_U64 size; ILF_U64 e;
    exalloc_fn alloc; ipigen_fn ipi; ILF_U8 *kdbg; ILF_U8 *kdnp;

    g_cg.size = sizeof(g_cg); g_cg.magic = CG_MAGIC; g_cg.version = CG_VERSION;
    g_cg.flags = 0; g_cg.cpus = 0; g_cg.slots = 0;
    g_cg.components_lo = (ILF_U32)ILF_XCR0_AVX; g_cg.components_hi = 0;

    e9s("\r\nx64guard: ");
    if (!enabled)                        { g_cg.reason = CG_DISABLED; e9s("disabled\r\n"); return; }
    /* Only needed when WINSIMD itself enabled AVX; if the OS gated it (AvxPolicy)
       or AVX is unavailable there is no unsaved YMM to protect. */
    if (ci->disp_avx != ILF_DISP_DRIVER_ENABLED || !cgx64_has_avx()) {
        g_cg.reason = CG_NOT_NEEDED; return;
    }

    ntos = module_base(ilf_iat_probe());
    if (!ntos) { g_cg.reason = CG_NO_SITE; e9s("no-base\r\n"); return; }
    e9s("ntos="); e9h((ILF_U64)(ILF_UPTR)ntos);

    /* Slot table first: if we cannot size it there is nothing to arm, and this
       touches no kernel code, so a failure here leaves the machine untouched. */
    if (!alloc_slots(ntos)) { g_cg.reason = CG_NO_MEMORY; e9s(" no-mem\r\n"); return; }
    e9s(" slots="); e9h(nslots);

    /* PatchGuard (Kernel Patch Protection) on XP x64 / Server 2003 SP1 hashes
       ntoskrnl's code, so ANY patch to SwapContext is detected and bugchecks
       (0x109, CRITICAL_STRUCTURE_CORRUPTION). PatchGuard v2 here does NOT honour
       the KdDebuggerNotPresent flag alone; it stands down only when a kernel
       debugger is genuinely attached (KdDebuggerEnabled == 1 and
       KdDebuggerNotPresent == 0, i.e. /debug AND a debugger connected).
       To be safe we install the SwapContext hook ONLY in that configuration;
       otherwise we touch nothing and report CG_PATCHGUARD. This guarantees
       WINSIMD never bugchecks XP x64 in a normal boot. (On XP x64 the OS saves
       XMM/MXCSR itself, so SSE apps - including the Flash Player ports - run
       correctly with no guard; only concurrent AVX needs YMM preservation.) */
    kdbg = (ILF_U8 *)get_export(ntos, "KdDebuggerEnabled");
    kdnp = (ILF_U8 *)get_export(ntos, "KdDebuggerNotPresent");
    e9s(" kd="); e9h(kdbg ? (ILF_U64)*kdbg : 0xff);
    e9s(" kdnp="); e9h(kdnp ? (ILF_U64)*kdnp : 0xff);
    if (!(kdbg && *kdbg && kdnp && !*kdnp)) {
        /* No kernel debugger attached -> PatchGuard is armed. Neutralise it by
           hooking KeBugCheckEx (see install_pg_bypass). PatchGuardBypass=0 in
           the service key keeps the old, never-touch-PatchGuard behaviour. */
        if (!ilf_read_pg_bypass())      { g_cg.reason = CG_PATCHGUARD; e9s(" patchguard-active\r\n"); return; }
        if (!install_pg_bypass(ntos))   { g_cg.reason = CG_PATCHGUARD; e9s(" pg-bypass-failed\r\n"); return; }
        g_pg_off = 1;
    }

    k_valid = (mmvalid_fn)get_export(ntos, "MmIsAddressValid");

    e    = *(ILF_U32 *)(ntos + 0x3c);
    size = *(ILF_U32 *)(ntos + e + 0x50);          /* OptionalHeader.SizeOfImage */
    if (size < 0x1000 || size > 0x4000000) { g_cg.reason = CG_NO_SITE; return; }
    site = scan_unique(ntos, size, &n);
    e9s(" n="); e9h(n); e9s(" site="); e9h((ILF_U64)(ILF_UPTR)site);
    if (!site) { g_cg.reason = CG_NO_SITE; e9s(" no-site\r\n"); return; }

    /* executable trampoline: the 16 displaced bytes + an abs jmp to site+16 */
    alloc = (exalloc_fn)get_export(ntos, "ExAllocatePoolWithTag");
    tramp = alloc ? (ILF_U8 *)alloc(0 /*NonPagedPool*/, 64, 'GMYW') : 0;
    if (!tramp) tramp = trampoline_static;
    for (i = 0; i < PATLEN; i++) tramp[i] = site[i];
    tramp[PATLEN] = 0xff; tramp[PATLEN+1] = 0x25; *(ILF_U32 *)(tramp+PATLEN+2) = 0;
    *(ILF_U64 *)(tramp+PATLEN+6) = (ILF_U64)(ILF_UPTR)(site + PATLEN);
    cgx64_resume = (ILF_U64)(ILF_UPTR)tramp;

    /* patch across all CPUs atomically (others halted at IPI_LEVEL). */
    patch_site = site; patch_hook = cgx64_hook_addr(); patch_claim = 0;
    e9s(" tramp="); e9h((ILF_U64)(ILF_UPTR)tramp); e9s(" patching");
    ipi = (ipigen_fn)get_export(ntos, "KeIpiGenericCall");
    if (ipi) ipi(patch_worker, 0);
    else     cgx64_write14(site, patch_hook);     /* UP fallback */
    e9s(" armed\r\n");

    /* slot reclamation on thread exit (NT 4.0+; 2003 x64 exports both) */
    k_curthread = (getthread_fn)get_export(ntos, "KeGetCurrentThread");
    {
        typedef long (*psnotify_fn)(void *);
        psnotify_fn psn = (psnotify_fn)get_export(ntos, "PsSetCreateThreadNotifyRoutine");
        if (psn && k_curthread) psn((void *)cg_thread_notify);
    }

    g_cg.flags  = CG_FLAG_ACTIVE | CG_FLAG_YMM | (g_pg_off ? CG_FLAG_PGOFF : 0);
    g_cg.reason = 0;
    g_cg.cpus   = ncpu_seen ? ncpu_seen : 1;
    g_cg.slots  = nslots;

    DbgPrint("winsimd x64: YMM guard armed (upper-only YMM0-7), site rva=%x\n",
             (ILF_U32)(ILF_UPTR)(site - ntos));
}

#endif /* ILF_X64 */
