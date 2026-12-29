/*
 * RetroExtender - REX64: NTDLL.DLL for x64 programs on 32-bit Windows.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 *
 * What has to be 64-bit code: structured exceptions with their unwinding by
 * tables, locks, lists, small memory functions.  Written from Microsoft's
 * public description of the x64 software conventions.
 */
#include "rex.h"

/* ==== memory and strings ==== */
#undef memcpy
#undef memmove
#undef memset
#undef memcmp
EXP void *memmove(void *d, const void *s, size_t n) { u8 *a = d; const u8 *b = s; if (a > b && a < b + n) { a += n - 1; b += n - 1; __asm__ __volatile__("std; rep; movsb; cld" : "+D"(a), "+S"(b), "+c"(n) : : "memory"); } else { size_t q = n >> 3; __asm__ __volatile__("rep; movsq; movq %3,%%rcx; rep; movsb" : "+D"(a), "+S"(b), "+c"(q) : "r"(n & 7) : "memory"); } return d; }
EXP void *memcpy(void *d, const void *s, size_t n) { return memmove(d, s, n); }
EXP void *memset(void *d, int v, size_t n) { void *a = d; __asm__ __volatile__("rep; stosb" : "+D"(a), "+c"(n) : "a"(v) : "memory"); return d; }
EXP int memcmp(const void *a, const void *b, size_t n) { const u8 *x = a, *y = b; for (; n; n--, x++, y++) if (*x != *y) return *x < *y ? -1 : 1; return 0; }
#undef RtlMoveMemory
#undef RtlCopyMemory
#undef RtlFillMemory
#undef RtlZeroMemory
#undef RtlCompareMemory
EXP void WINAPI RtlMoveMemory(void *d, const void *s, SIZE_T n) { memmove(d, s, n); }
EXP void WINAPI RtlCopyMemory(void *d, const void *s, SIZE_T n) { memmove(d, s, n); }
EXP void WINAPI RtlCopyMemoryNonTemporal(void *d, const void *s, SIZE_T n) { memmove(d, s, n); }
EXP void WINAPI RtlFillMemory(void *d, SIZE_T n, UCHAR v) { memset(d, v, n); }
EXP void WINAPI RtlZeroMemory(void *d, SIZE_T n) { memset(d, 0, n); }
EXP SIZE_T WINAPI RtlCompareMemory(const void *a, const void *b, SIZE_T n) { SIZE_T i; for (i = 0; i < n && ((u8*)a)[i] == ((u8*)b)[i]; i++) ; return i; }

/* ==== exceptions ==== */
typedef struct { u8 ver_fl, prolog, ncodes, frame; USHORT code[1]; } UI;
typedef struct { u32 s, e, u; } RF;
typedef EXCEPTION_DISPOSITION (*HND)(EXCEPTION_RECORD*, void*, CONTEXT*, DISPATCHER_CONTEXT*);

/* tables a program registers itself (translators of other languages) */
typedef struct DYN { struct DYN *next; u64 key, base, end; RF *tab; u32 n; PGET_RUNTIME_FUNCTION_CALLBACK cb; void *ctx; } DYN;
static DYN *volatile dyns;
void *WINAPI RexHeapAlloc(HANDLE, DWORD, SIZE_T);
#define HeapAlloc RexHeapAlloc
#define HEAP ((HANDLE)gs64_peb(0x30))
static u64 gs64_peb(u32 o) { return *(u64*)(PEBP + o); }
#include "secdesc.c"
static void dyn_add(DYN *d) { DYN *o; do { o = dyns; d->next = o; } while (InterlockedCompareExchangePointer((void**)&dyns, d, o) != o); }
EXP BOOLEAN WINAPI RtlAddFunctionTable(PRUNTIME_FUNCTION t, DWORD n, DWORD64 base) { DYN *d = HeapAlloc(HEAP, 8, sizeof *d); if (!d) return 0; d->key = (u64)t; d->base = base; d->tab = (RF*)t; d->n = n; dyn_add(d); return 1; }
EXP BOOLEAN WINAPI RtlInstallFunctionTableCallback(DWORD64 id, DWORD64 base, DWORD len, PGET_RUNTIME_FUNCTION_CALLBACK cb, PVOID ctx, PCWSTR dll) { DYN *d = HeapAlloc(HEAP, 8, sizeof *d); (void)dll; if (!d || (id & 3) != 3) return 0; d->key = id; d->base = base; d->end = base + len; d->cb = cb; d->ctx = ctx; dyn_add(d); return 1; }
EXP DWORD WINAPI RtlAddGrowableFunctionTable(void **h, PRUNTIME_FUNCTION t, DWORD n, DWORD max, ULONG_PTR lo, ULONG_PTR hi) { DYN *d = HeapAlloc(HEAP, 8, sizeof *d); (void)max; if (!d) return 0xC0000017; d->key = (u64)d; d->base = lo; d->end = hi; d->tab = (RF*)t; d->n = n; dyn_add(d); *h = d; return 0; }
EXP void WINAPI RtlGrowFunctionTable(void *h, DWORD n) { ((DYN*)h)->n = n; }
EXP void WINAPI RtlDeleteGrowableFunctionTable(void *h) { ((DYN*)h)->n = 0; ((DYN*)h)->key = 0; }
EXP BOOLEAN WINAPI RtlDeleteFunctionTable(PRUNTIME_FUNCTION t) { DYN *d; for (d = dyns; d; d = d->next) if (d->key == (u64)t) { d->key = 0; d->n = 0; d->cb = 0; return 1; } return 0; }
static RF *search(RF *t, u32 n, u32 r)
{
    int lo = 0, hi = (int)n - 1; while (lo <= hi) { int m = (lo + hi) / 2; if (r < t[m].s) hi = m - 1; else if (r >= t[m].e) lo = m + 1; else return &t[m]; } return 0;
}
EXP PRUNTIME_FUNCTION WINAPI RtlLookupFunctionEntry(DWORD64 pc, PDWORD64 base, PUNWIND_HISTORY_TABLE hist)
{
    void *b = 0; RF *f = 0; DYN *d; (void)hist;
    if (RtlPcToFileHeader((void*)pc, &b)) {
        u8 *h = b, *o = h + *(u32*)(h + 0x3C) + 24; u32 rva = *(u32*)(o + 112 + 24), sz = *(u32*)(o + 112 + 28);
        *base = (u64)b; if (rva) f = search((RF*)(h + rva), sz / 12, (u32)(pc - (u64)b));
        if (f && (f->u & 1)) f = (RF*)(h + (f->u & ~1u));
        return (PRUNTIME_FUNCTION)f;
    }
    for (d = dyns; d; d = d->next) if (d->key) {
        if (d->cb) { if (pc >= d->base && pc < d->end) { *base = d->base; return d->cb(pc, d->ctx); } }
        else if (pc >= d->base && pc - d->base < 0x80000000ull && (f = search(d->tab, d->n, (u32)(pc - d->base))) != 0) { *base = d->base; return (PRUNTIME_FUNCTION)f; }
    }
    *base = 0; return 0;
}
static int slots(UI *u, int i) { switch ((u->code[i] >> 8) & 15) { case 1: return (u->code[i] >> 12) ? 3 : 2; case 4: case 8: return 2; case 5: case 9: return 3; default: return 1; } }
#define REG(c, n) (&(c)->Rax)[n]
#define XREG(c, n) (&(c)->Xmm0)[n]
/* is pc in an epilogue?  then finish it by hand */
static int epilog(UI *u, CONTEXT *c, KNONVOLATILE_CONTEXT_POINTERS *cp)
{
    u8 *p = (u8*)c->Rip; u64 sp = c->Rsp; int fr = u->frame & 15, n = 0; struct { int r; u64 a; } pp[16]; int np = 0, i;
    if (p[0] == 0x48 && p[1] == 0x83 && p[2] == 0xC4) { sp += (signed char)p[3]; p += 4; }
    else if (p[0] == 0x48 && p[1] == 0x81 && p[2] == 0xC4) { sp += *(int*)(p + 3); p += 7; }
    else if ((p[0] & 0xFE) == 0x48 && p[1] == 0x8D && fr && (p[2] & 0x38) == 0x20 && ((p[2] & 7) | (p[0] & 1) << 3) == fr && (p[2] >> 6) && (p[2] >> 6) != 3) {
        if (p[2] >> 6 == 1) { sp = REG(c, fr) + (signed char)p[3]; p += 4; } else { sp = REG(c, fr) + *(int*)(p + 3); p += 7; } }
    for (; n < 16; n++) {
        if ((p[0] & 0xF8) == 0x58) { pp[np].r = p[0] & 7; pp[np++].a = sp; sp += 8; p++; }
        else if (p[0] == 0x41 && (p[1] & 0xF8) == 0x58) { pp[np].r = 8 + (p[1] & 7); pp[np++].a = sp; sp += 8; p += 2; }
        else break;
    }
    if (p[0] == 0xF3 && p[1] == 0xC3) p++;
    if (p[0] == 0xC2) { u16 k = *(u16*)(p + 1); for (i = 0; i < np; i++) { REG(c, pp[i].r) = *(u64*)pp[i].a; if (cp) cp->IntegerContext[pp[i].r] = (u64*)pp[i].a; } c->Rip = *(u64*)sp; c->Rsp = sp + 8 + k; return 1; }
    if (p[0] != 0xC3 && !(p[0] == 0xE9 && np) && !(p[0] == 0xEB && np && 0) && !(p[0] == 0x48 && p[1] == 0xFF && (p[2] & 0xF8) == 0xE0)) return 0;
    if (p[0] == 0xE9) return 0;                                  /* a jump out: only sure with the function's end; the codes give the same as long as nothing was popped */
    for (i = 0; i < np; i++) { REG(c, pp[i].r) = *(u64*)pp[i].a; if (cp) cp->IntegerContext[pp[i].r] = (u64*)pp[i].a; }
    c->Rip = *(u64*)sp; c->Rsp = sp + 8; return 1;
}
EXP PEXCEPTION_ROUTINE WINAPI RtlVirtualUnwind(DWORD type, DWORD64 base, DWORD64 pc, PRUNTIME_FUNCTION fe, PCONTEXT c, PVOID *data, PDWORD64 est, PKNONVOLATILE_CONTEXT_POINTERS cp)
{
    RF *f = (RF*)fe; UI *u = (UI*)(base + f->u); u32 off = (u32)(pc - base - f->s), i; u64 fr; int mach = 0, first = 1, inprolog = 0; UI *u0 = u; u64 a;
    c->Rip = pc; *data = 0;
    if (u->frame & 15) {                                        /* the frame register counts once the prologue has set it */
        int set = off >= u->prolog;
        if (!set) for (i = 0; i < u->ncodes; i += slots(u, i)) if (((u->code[i] >> 8) & 15) == 3) { set = off >= (u->code[i] & 0xff); break; }
        if (!set && (u->ver_fl >> 3 & 4)) set = 1;
        fr = set ? REG(c, u->frame & 15) - (u->frame >> 4) * 16 : c->Rsp;
    } else fr = c->Rsp;
    *est = fr;
    if (off >= u->prolog && !(u->ver_fl >> 3 & 4 && 0)) { if (epilog(u, c, cp)) return 0; } else inprolog = 1;
    for (;;) {
        for (i = 0; i < u->ncodes; i += slots(u, i)) {
            u32 cd = u->code[i], at = cd & 0xff, op = (cd >> 8) & 15, info = cd >> 12;
            if (first && off < u->prolog && at > off) continue;
            switch (op) {
            case 0: if (cp) cp->IntegerContext[info] = (u64*)c->Rsp; REG(c, info) = *(u64*)c->Rsp; c->Rsp += 8; break;
            case 1: c->Rsp += info ? *(u32*)&u->code[i + 1] : u->code[i + 1] * 8u; break;
            case 2: c->Rsp += info * 8 + 8; break;
            case 3: c->Rsp = REG(c, u->frame & 15) - (u->frame >> 4) * 16; break;
            case 4: a = fr + u->code[i + 1] * 8u; if (cp) cp->IntegerContext[info] = (u64*)a; REG(c, info) = *(u64*)a; break;
            case 5: a = fr + *(u32*)&u->code[i + 1]; if (cp) cp->IntegerContext[info] = (u64*)a; REG(c, info) = *(u64*)a; break;
            case 8: a = fr + u->code[i + 1] * 16u; if (cp) cp->FloatingContext[info] = (M128A*)a; XREG(c, info) = *(M128A*)a; break;
            case 9: a = fr + *(u32*)&u->code[i + 1]; if (cp) cp->FloatingContext[info] = (M128A*)a; XREG(c, info) = *(M128A*)a; break;
            case 10: if (info) c->Rsp += 8; c->Rip = *(u64*)c->Rsp; c->Rsp = *(u64*)(c->Rsp + 24); mach = 1; break;
            }
        }
        if (!(u->ver_fl >> 3 & 4)) break;
        f = (RF*)&u->code[(u->ncodes + 1) & ~1]; u = (UI*)(base + f->u); first = 0;
    }
    if (!mach) { c->Rip = *(u64*)c->Rsp; c->Rsp += 8; }
    if (!inprolog && (u0->ver_fl >> 3 & type) && !(u0->ver_fl >> 3 & 4)) { u32 *h = (u32*)&u0->code[(u0->ncodes + 1) & ~1]; *data = h + 1; return (PEXCEPTION_ROUTINE)(base + *h); }
    if (!inprolog && (u0->ver_fl >> 3 & 4) && (u->ver_fl >> 3 & type)) { u32 *h = (u32*)&u->code[(u->ncodes + 1) & ~1]; *data = h + 1; return (PEXCEPTION_ROUTINE)(base + *h); }
    return 0;
}
/* the call of a handler: a frame of ours lies below it that notices a second exception or a second unwinding */
EXCEPTION_DISPOSITION rx_call(EXCEPTION_RECORD*, u64, CONTEXT*, DISPATCHER_CONTEXT*, HND);
EXCEPTION_DISPOSITION rx_callu(EXCEPTION_RECORD*, u64, CONTEXT*, DISPATCHER_CONTEXT*, HND);
EXCEPTION_DISPOSITION rx_nested(EXCEPTION_RECORD *r, u64 fr, CONTEXT *c, DISPATCHER_CONTEXT *d)
{
    (void)c; if (r->ExceptionFlags & 6) return ExceptionContinueSearch;
    d->EstablisherFrame = ((DISPATCHER_CONTEXT*)*(u64*)(fr + 0x20))->EstablisherFrame; return ExceptionNestedException;
}
EXCEPTION_DISPOSITION rx_collided(EXCEPTION_RECORD *r, u64 fr, CONTEXT *c, DISPATCHER_CONTEXT *d)
{
    DISPATCHER_CONTEXT *o = (DISPATCHER_CONTEXT*)*(u64*)(fr + 0x20); (void)r; (void)c;
    d->ControlPc = o->ControlPc; d->ImageBase = o->ImageBase; d->FunctionEntry = o->FunctionEntry; d->EstablisherFrame = o->EstablisherFrame; *d->ContextRecord = *o->ContextRecord; d->LanguageHandler = o->LanguageHandler; d->HandlerData = o->HandlerData; d->HistoryTable = o->HistoryTable; d->ScopeIndex = o->ScopeIndex;
    return ExceptionCollidedUnwind;
}
__asm__(".text\n"
    ".globl rx_call\n.def rx_call; .scl 2; .type 32; .endef\n.seh_proc rx_call\nrx_call:\n subq $0x28,%rsp\n .seh_stackalloc 0x28\n .seh_endprologue\n movq %r9,0x20(%rsp)\n movq 0x50(%rsp),%rax\n call *%rax\n nop\n addq $0x28,%rsp\n ret\n .seh_handler rx_nested,@except\n .seh_endproc\n"
    ".globl rx_callu\n.def rx_callu; .scl 2; .type 32; .endef\n.seh_proc rx_callu\nrx_callu:\n subq $0x28,%rsp\n .seh_stackalloc 0x28\n .seh_endprologue\n movq %r9,0x20(%rsp)\n movq 0x50(%rsp),%rax\n call *%rax\n nop\n addq $0x28,%rsp\n ret\n .seh_handler rx_collided,@except,@unwind\n .seh_endproc\n");

typedef struct VEH { struct VEH *next; PVECTORED_EXCEPTION_HANDLER h; int cont; } VEH;
static VEH *veh; static CRITICAL_SECTION veh_cs;
void WINAPI RtlEnterCriticalSection(CRITICAL_SECTION*); void WINAPI RtlLeaveCriticalSection(CRITICAL_SECTION*);
static void *veh_add(ULONG first, PVECTORED_EXCEPTION_HANDLER h, int cont)
{
    VEH *v = HeapAlloc(HEAP, 8, sizeof *v), **p; if (!v) return 0; v->h = h; v->cont = cont;
    RtlEnterCriticalSection(&veh_cs); if (first) { v->next = veh; veh = v; } else { for (p = &veh; *p; p = &(*p)->next) ; *p = v; } RtlLeaveCriticalSection(&veh_cs); return v;
}
static ULONG veh_del(void *h) { VEH **p; ULONG r = 0; RtlEnterCriticalSection(&veh_cs); for (p = &veh; *p; p = &(*p)->next) if (*p == h) { *p = (*p)->next; r = 1; break; } RtlLeaveCriticalSection(&veh_cs); return r; }
EXP PVOID WINAPI RtlAddVectoredExceptionHandler(ULONG f, PVECTORED_EXCEPTION_HANDLER h) { return veh_add(f, h, 0); }
EXP PVOID WINAPI RtlAddVectoredContinueHandler(ULONG f, PVECTORED_EXCEPTION_HANDLER h) { return veh_add(f, h, 1); }
EXP ULONG WINAPI RtlRemoveVectoredExceptionHandler(PVOID h) { return veh_del(h); }
EXP ULONG WINAPI RtlRemoveVectoredContinueHandler(PVOID h) { return veh_del(h); }
static int veh_run(EXCEPTION_RECORD *r, CONTEXT *c, int cont)
{
    VEH *v, *n; EXCEPTION_POINTERS p; p.ExceptionRecord = r; p.ContextRecord = c;
    for (v = veh; v; v = n) { n = v->next; if (v->cont == cont && v->h(&p) == EXCEPTION_CONTINUE_EXECUTION) return 1; } return 0;
}
static int onstack(u64 a) { return a >= gs64(0x10) && a <= gs64(8) && !(a & 7); }
static LPTOP_LEVEL_EXCEPTION_FILTER top;
EXP void WINAPI RtlSetUnhandledExceptionFilter(LPTOP_LEVEL_EXCEPTION_FILTER f) { top = f; }
EXP LPTOP_LEVEL_EXCEPTION_FILTER WINAPI RexTopFilter(LPTOP_LEVEL_EXCEPTION_FILTER f, int set) { LPTOP_LEVEL_EXCEPTION_FILTER o = top; if (set) top = f; return o; }

EXP BOOLEAN WINAPI RtlDispatchException(EXCEPTION_RECORD *r, CONTEXT *c0)
{
    CONTEXT c; DISPATCHER_CONTEXT d; u64 est, nested = 0; HND h; PRUNTIME_FUNCTION f; void *data; int first = 1;
    if (veh_run(r, c0, 0)) { veh_run(r, c0, 1); return 1; }
    c = *c0;
    for (;;) {
        u64 pc = c.Rip, base; f = RtlLookupFunctionEntry(pc, &base, 0); d.ContextRecord = &c; d.ControlPc = pc; d.ImageBase = base; d.FunctionEntry = f; d.HistoryTable = 0; d.ScopeIndex = 0; d.TargetIp = 0;
        if (!f) { if (!onstack(c.Rsp)) break; c.Rip = *(u64*)c.Rsp; c.Rsp += 8; if (!c.Rip) break; first = 0; continue; }
        h = (HND)RtlVirtualUnwind(UNW_FLAG_EHANDLER, base, pc, f, &c, &data, &est, 0); (void)first; first = 0;
        if (!onstack(est)) { r->ExceptionFlags |= EXCEPTION_STACK_INVALID; break; }
        if (h) {
            d.EstablisherFrame = est; d.LanguageHandler = (void*)h; d.HandlerData = data;
            { CONTEXT keep; EXCEPTION_DISPOSITION q; keep = c;
              q = rx_call(r, est, c0, &d, h); c = keep;
              if (nested == est) { r->ExceptionFlags &= ~EXCEPTION_NESTED_CALL; nested = 0; }
              if (q == ExceptionContinueExecution) { if (r->ExceptionFlags & EXCEPTION_NONCONTINUABLE) { EXCEPTION_RECORD n; memset(&n, 0, sizeof n); n.ExceptionCode = EXCEPTION_NONCONTINUABLE_EXCEPTION; n.ExceptionFlags = 1; n.ExceptionRecord = r; RtlRaiseException(&n); } veh_run(r, c0, 1); return 1; }
              if (q == ExceptionNestedException) { r->ExceptionFlags |= EXCEPTION_NESTED_CALL; if (d.EstablisherFrame > nested) nested = d.EstablisherFrame; }
            }
        }
        if (!c.Rip || c.Rsp >= gs64(8)) break;
    }
    return 0;
}
static void unhandled(EXCEPTION_RECORD *r, CONTEXT *c)
{
    EXCEPTION_POINTERS p; LPTOP_LEVEL_EXCEPTION_FILTER f = top; p.ExceptionRecord = r; p.ContextRecord = c;
    if (f) { LONG q; top = 0; q = f(&p); top = f; if (q == EXCEPTION_CONTINUE_EXECUTION) RexContinue(c); }
    RexUnhandled(r, c);
}
/* REX64.EXE has put a CONTEXT, the record and a machine frame on the stack (r64main.c, raise64): the unwinder finds the way
   from here into the function that was interrupted, with all its registers */
void rx_user(EXCEPTION_RECORD *r, CONTEXT *c) { if (!RtlDispatchException(r, c)) unhandled(r, c); RexContinue(c); }

__asm__(".text\n.globl KiUserExceptionDispatcher\n.def KiUserExceptionDispatcher; .scl 2; .type 32; .endef\n.seh_proc KiUserExceptionDispatcher\nKiUserExceptionDispatcher:\n"
    " .seh_pushframe\n .seh_stackalloc 0x590\n .seh_savereg %rbx,0xb0\n .seh_savereg %rbp,0xc0\n .seh_savereg %rsi,0xc8\n .seh_savereg %rdi,0xd0\n .seh_savereg %r12,0xf8\n .seh_savereg %r13,0x100\n .seh_savereg %r14,0x108\n .seh_savereg %r15,0x110\n .seh_savexmm %xmm6,0x220\n .seh_savexmm %xmm7,0x230\n .seh_savexmm %xmm8,0x240\n .seh_savexmm %xmm9,0x250\n .seh_savexmm %xmm10,0x260\n .seh_savexmm %xmm11,0x270\n .seh_savexmm %xmm12,0x280\n .seh_savexmm %xmm13,0x290\n .seh_savexmm %xmm14,0x2a0\n .seh_savexmm %xmm15,0x2b0\n .seh_endprologue\n leaq 0x4F0(%rsp),%rcx\n leaq 0x20(%rsp),%rdx\n call rx_user\n int3\n .seh_endproc\n");
/* RtlCaptureContext: the caller's registers */
__asm__(".text\n.globl RtlCaptureContext\nRtlCaptureContext:\n"
    " pushfq\n popq %rax\n movl %eax,0x44(%rcx)\n movq %rcx,0x80(%rcx)\n movq %rdx,0x88(%rcx)\n movq %rbx,0x90(%rcx)\n leaq 8(%rsp),%rax\n movq %rax,0x98(%rcx)\n"
    " movq %rbp,0xA0(%rcx)\n movq %rsi,0xA8(%rcx)\n movq %rdi,0xB0(%rcx)\n movq %r8,0xB8(%rcx)\n movq %r9,0xC0(%rcx)\n movq %r10,0xC8(%rcx)\n movq %r11,0xD0(%rcx)\n movq %r12,0xD8(%rcx)\n movq %r13,0xE0(%rcx)\n movq %r14,0xE8(%rcx)\n movq %r15,0xF0(%rcx)\n"
    " movq (%rsp),%rax\n movq %rax,0xF8(%rcx)\n movl $0x10000F,0x30(%rcx)\n stmxcsr 0x34(%rcx)\n movl $0x002B0033,0x38(%rcx)\n movl $0x0053002B,0x3C(%rcx)\n movl $0x002B002B,0x40(%rcx)\n fxsave 0x100(%rcx)\n xorl %eax,%eax\n movq %rax,0x78(%rcx)\n ret\n"
    ".globl RtlRaiseException\n.def RtlRaiseException; .scl 2; .type 32; .endef\n.seh_proc RtlRaiseException\nRtlRaiseException:\n"
    " pushq %rcx\n .seh_stackalloc 8\n subq $0x4F0,%rsp\n .seh_stackalloc 0x4F0\n .seh_endprologue\n"
    " leaq 0x20(%rsp),%rcx\n call RtlCaptureContext\n leaq 0x20(%rsp),%rdx\n movq 0x4F0(%rsp),%rcx\n movq %rcx,0x80(%rdx)\n leaq 0x500(%rsp),%rax\n movq %rax,0x98(%rdx)\n movq 0x4F8(%rsp),%rax\n movq %rax,0xF8(%rdx)\n movq %rax,0x10(%rcx)\n call rx_raise\n nop\n addq $0x4F8,%rsp\n ret\n .seh_endproc\n");
void rx_raise(EXCEPTION_RECORD *r, CONTEXT *c) { if (!RtlDispatchException(r, c)) unhandled(r, c); RexContinue(c); }
EXP LONG WINAPI NtRaiseException(EXCEPTION_RECORD *r, CONTEXT *c, BOOLEAN first) { if (!first || !RtlDispatchException(r, c)) unhandled(r, c); RexContinue(c); return 0; }
EXP LONG WINAPI NtContinue(CONTEXT *c, BOOLEAN al) { (void)al; RexContinue(c); return 0; }
EXP void WINAPI RtlRaiseStatus(LONG st) { EXCEPTION_RECORD r; memset(&r, 0, sizeof r); r.ExceptionCode = st; r.ExceptionFlags = 1; RtlRaiseException(&r); }

/* C++: a function of the runtime runs while the frames are "consolidated"; it says where to go on.
   rx_consol(rec, ctx): on the stack below the target frame, with an unwind description that leads into the target */
EXP void WINAPI RtlRestoreContext(CONTEXT *c, EXCEPTION_RECORD *r)
{
    if (r && r->ExceptionCode == 0x80000029 && r->NumberParameters >= 1) {       /* STATUS_UNWIND_CONSOLIDATE */
        extern void rx_cons(CONTEXT*, EXCEPTION_RECORD*); rx_cons(c, r); }
    if (r && r->ExceptionCode == 0x80000026 && r->NumberParameters >= 1) {       /* longjmp: a jump buffer of the C runtime */
        u64 *j = (u64*)r->ExceptionInformation[0]; int i; c->Rbx = j[1]; c->Rsp = j[2]; c->Rbp = j[3]; c->Rsi = j[4]; c->Rdi = j[5]; c->R12 = j[6]; c->R13 = j[7]; c->R14 = j[8]; c->R15 = j[9]; c->Rip = j[10]; c->MxCsr = (u32)j[11]; for (i = 0; i < 10; i++) XREG(c, 6 + i) = ((M128A*)(j + 12))[i]; }
    RexContinue(c);
}
/* rx_cons: builds the machine frame (rip, cs, flags, rsp, ss) and the saved registers under the target's stack pointer, calls the function there */
__asm__(".text\n.globl rx_cons\nrx_cons:\n"
    " movq %rcx,%r12\n movq %rdx,%r13\n movq 0x98(%rcx),%rax\n cmpq %rsp,%rax\n jb 1f\n movq %rsp,%rax\n1: subq $0x40,%rax\n andq $-16,%rax\n subq $0x28,%rax\n"
    " movq 0xF8(%rcx),%r9\n movq %r9,(%rax)\n movq $0x33,8(%rax)\n movq $0x202,16(%rax)\n movq 0x98(%rcx),%r9\n movq %r9,24(%rax)\n movq $0x2B,32(%rax)\n subq $0xE8,%rax\n movq %rax,%rsp\n"
    " movq 0x90(%rcx),%r9\n movq %r9,0x20(%rsp)\n movq 0xA0(%rcx),%r9\n movq %r9,0x28(%rsp)\n movq 0xA8(%rcx),%r9\n movq %r9,0x30(%rsp)\n movq 0xB0(%rcx),%r9\n movq %r9,0x38(%rsp)\n movq 0xD8(%rcx),%r9\n movq %r9,0x40(%rsp)\n movq 0xE0(%rcx),%r9\n movq %r9,0x48(%rsp)\n movq 0xE8(%rcx),%r9\n movq %r9,0x50(%rsp)\n movq 0xF0(%rcx),%r9\n movq %r9,0x58(%rsp)\n"
    " movq %rdx,%rcx\n movq 0x20(%rdx),%r8\n leaq rx_consret(%rip),%r9\n jmp rx_consol3\n"
    ".globl rx_consret\nrx_consret:\n movq %rax,0xF8(%r12)\n movq %r12,%rcx\n subq $0x20,%rsp\n call RexContinue\n int3\n");
__asm__(".text\n.globl rx_consol3\n.def rx_consol3; .scl 2; .type 32; .endef\n.seh_proc rx_consol3\nrx_consol3:\n"
    " .seh_pushframe\n .seh_stackalloc 0xE8\n .seh_savereg %rbx,0x20\n .seh_savereg %rbp,0x28\n .seh_savereg %rsi,0x30\n .seh_savereg %rdi,0x38\n .seh_savereg %r12,0x40\n .seh_savereg %r13,0x48\n .seh_savereg %r14,0x50\n .seh_savereg %r15,0x58\n .seh_endprologue\n"
    " call *%r8\n nop\n leaq rx_consret(%rip),%r9\n jmp *%r9\n .seh_endproc\n");

EXP void WINAPI RtlUnwindEx(PVOID target, PVOID tip, PEXCEPTION_RECORD r, PVOID rv, PCONTEXT c0, PUNWIND_HISTORY_TABLE hist)
{
    EXCEPTION_RECORD own; CONTEXT c, n; DISPATCHER_CONTEXT d; u64 est = 0; HND h; void *data; PRUNTIME_FUNCTION f; (void)hist;
    RtlCaptureContext(&c);
    if (!r) { memset(&own, 0, sizeof own); own.ExceptionCode = 0xC0000027; own.ExceptionAddress = (void*)c.Rip; r = &own; }
    r->ExceptionFlags |= EXCEPTION_UNWINDING | (target ? 0 : EXCEPTION_EXIT_UNWIND);
    /* out of this function first */
    { u64 b; void *dt; u64 e; f = RtlLookupFunctionEntry(c.Rip, &b, 0); if (f) RtlVirtualUnwind(0, b, c.Rip, f, &c, &dt, &e, 0); }
    for (;;) {
        u64 pc = c.Rip, base; f = RtlLookupFunctionEntry(pc, &base, 0); n = c;
        if (!f) { if (!onstack(c.Rsp)) { own = *r; own.ExceptionCode = 0xC0000028; RtlRaiseException(&own); } c.Rip = *(u64*)c.Rsp; c.Rsp += 8; if (!c.Rip || c.Rsp >= gs64(8)) break; continue; }
        h = (HND)RtlVirtualUnwind(UNW_FLAG_UHANDLER, base, pc, f, &n, &data, &est, 0);
        if (!onstack(est) || (target && (u64)target < est)) { EXCEPTION_RECORD b; memset(&b, 0, sizeof b); b.ExceptionCode = 0xC0000028; b.ExceptionFlags = 1; b.ExceptionRecord = r; RtlRaiseException(&b); }
        if (h) {
            d.ControlPc = pc; d.ImageBase = base; d.FunctionEntry = f; d.EstablisherFrame = est; d.TargetIp = (u64)tip; d.ContextRecord = &c; d.LanguageHandler = (void*)h; d.HandlerData = data; d.HistoryTable = 0; d.ScopeIndex = 0;
            for (;;) {
                EXCEPTION_DISPOSITION q; CONTEXT keep;
                if (d.EstablisherFrame == (u64)target) r->ExceptionFlags |= EXCEPTION_TARGET_UNWIND;
                c.Rax = (u64)rv; keep = c;
                q = rx_callu(r, d.EstablisherFrame, &c, &d, (HND)d.LanguageHandler); (void)keep;
                r->ExceptionFlags &= ~(EXCEPTION_TARGET_UNWIND | EXCEPTION_COLLIDED_UNWIND);
                if (q == ExceptionCollidedUnwind) {              /* go on where the earlier unwinding was: c is its context now */
                    u64 e; void *dt; est = d.EstablisherFrame; n = c; RtlVirtualUnwind(0, d.ImageBase, d.ControlPc, d.FunctionEntry, &n, &dt, &e, 0); r->ExceptionFlags |= EXCEPTION_COLLIDED_UNWIND; d.ContextRecord = &c; continue; }
                break;
            }
        }
        if (est == (u64)target) break;
        c = n; if (!c.Rip || c.Rsp >= gs64(8)) break;
    }
    if (est == (u64)target && target) { c.Rax = (u64)rv; if (r->ExceptionCode != 0x80000029) c.Rip = (u64)tip; if (c0) *c0 = c; RtlRestoreContext(&c, r); }
    unhandled(r, &c);
}
EXP void WINAPI RtlUnwind(PVOID fr, PVOID ip, PEXCEPTION_RECORD r, PVOID rv) { CONTEXT c; RtlUnwindEx(fr, ip, r, rv, &c, 0); }

/* __try of C */
typedef struct { u32 b, e, h, t; } SC;
__asm__(".text\n.globl rx_fin\nrx_fin:\n pushq %rbp\n subq $0x20,%rsp\n movq %rdx,%rbp\n call *%r8\n addq $0x20,%rsp\n popq %rbp\n ret\n");
LONG rx_fin(void*, u64, void*);
EXP EXCEPTION_DISPOSITION __C_specific_handler(EXCEPTION_RECORD *r, void *fr, CONTEXT *c, DISPATCHER_CONTEXT *d)
{
    u32 *t = d->HandlerData, n = *t, i, pc = (u32)(d->ControlPc - d->ImageBase); SC *s = (SC*)(t + 1);
    if (r->ExceptionFlags & (EXCEPTION_UNWINDING | EXCEPTION_EXIT_UNWIND)) {
        for (i = d->ScopeIndex; i < n; i++) if (pc >= s[i].b && pc < s[i].e) {
            if (s[i].t) { if (r->ExceptionFlags & EXCEPTION_TARGET_UNWIND) { u32 ti = (u32)(d->TargetIp - d->ImageBase); if (s[i].t == ti) break; } }
            else { u32 k; if (r->ExceptionFlags & EXCEPTION_TARGET_UNWIND) { u32 ti = (u32)(d->TargetIp - d->ImageBase); if (ti >= s[i].b && ti < s[i].e) break; } k = i; d->ScopeIndex = k + 1; ((void(*)(BOOLEAN, void*))(d->ImageBase + s[i].h))(1, fr); }
        }
        return ExceptionContinueSearch;
    }
    for (i = d->ScopeIndex; i < n; i++) if (pc >= s[i].b && pc < s[i].e && s[i].t) {
        LONG q = 1; if (s[i].h != 1) { EXCEPTION_POINTERS p; p.ExceptionRecord = r; p.ContextRecord = c; q = ((LONG(*)(EXCEPTION_POINTERS*, void*))(d->ImageBase + s[i].h))(&p, fr); }
        if (q < 0) return ExceptionContinueExecution;
        if (q > 0) RtlUnwindEx(fr, (void*)(d->ImageBase + s[i].t), r, (void*)(u64)(u32)r->ExceptionCode, d->ContextRecord, 0);
    }
    return ExceptionContinueSearch;
}
EXP USHORT WINAPI RtlCaptureStackBackTrace(ULONG skip, ULONG max, PVOID *out, PULONG hash)
{
    CONTEXT c; ULONG n = 0, i; u64 base, est, sum = 0; void *data; RtlCaptureContext(&c);
    for (i = 0; n < max && c.Rip && c.Rsp < gs64(8); i++) { PRUNTIME_FUNCTION f = RtlLookupFunctionEntry(c.Rip, &base, 0); if (i > skip) { out[n++] = (void*)c.Rip; sum += c.Rip; } if (f) RtlVirtualUnwind(0, base, c.Rip, f, &c, &data, &est, 0); else { if (!onstack(c.Rsp)) break; c.Rip = *(u64*)c.Rsp; c.Rsp += 8; } }
    if (hash) *hash = (u32)sum; return (USHORT)n;
}

/* ==== locks ==== */
HANDLE WINAPI CreateEventW(LPSECURITY_ATTRIBUTES, BOOL, BOOL, LPCWSTR); BOOL WINAPI SetEvent(HANDLE); DWORD WINAPI WaitForSingleObject(HANDLE, DWORD); BOOL WINAPI CloseHandle(HANDLE);
EXP LONG WINAPI RtlInitializeCriticalSectionEx(CRITICAL_SECTION *c, ULONG spin, ULONG fl) { c->DebugInfo = fl & 0x10000000 ? HeapAlloc(HEAP, 8, sizeof(RTL_CRITICAL_SECTION_DEBUG)) : (void*)~0ull; if (!c->DebugInfo) return 0xC0000017; c->LockCount = -1; c->RecursionCount = 0; c->OwningThread = 0; c->LockSemaphore = 0; c->SpinCount = spin & 0xffffff; return 0; }
EXP LONG WINAPI RtlInitializeCriticalSection(CRITICAL_SECTION *c) { return RtlInitializeCriticalSectionEx(c, 0, 0); }
EXP LONG WINAPI RtlInitializeCriticalSectionAndSpinCount(CRITICAL_SECTION *c, ULONG n) { return RtlInitializeCriticalSectionEx(c, n, 0); }
EXP LONG WINAPI RtlDeleteCriticalSection(CRITICAL_SECTION *c) { if (c->LockSemaphore) CloseHandle(c->LockSemaphore); c->LockSemaphore = 0; c->LockCount = -1; c->OwningThread = 0; c->RecursionCount = 0; return 0; }
EXP ULONG WINAPI RtlSetCriticalSectionSpinCount(CRITICAL_SECTION *c, ULONG n) { ULONG o = (ULONG)c->SpinCount; c->SpinCount = n; return o; }
static HANDLE cs_event(CRITICAL_SECTION *c) { HANDLE h = c->LockSemaphore; if (!h) { h = CreateEventW(0, 0, 0, 0); if (InterlockedCompareExchangePointer(&c->LockSemaphore, h, 0)) { CloseHandle(h); h = c->LockSemaphore; } } return h; }
EXP BOOL WINAPI RtlTryEnterCriticalSection(CRITICAL_SECTION *c)
{
    HANDLE me = (HANDLE)(u64)TID; if (InterlockedCompareExchange(&c->LockCount, 0, -1) == -1) { c->OwningThread = me; c->RecursionCount = 1; return 1; }
    if (c->OwningThread == me) { InterlockedIncrement(&c->LockCount); c->RecursionCount++; return 1; } return 0;
}
EXP void WINAPI RtlEnterCriticalSection(CRITICAL_SECTION *c)
{
    HANDLE me = (HANDLE)(u64)TID; if (InterlockedCompareExchange(&c->LockCount, 0, -1) == -1) { c->OwningThread = me; c->RecursionCount = 1; return; }
    if (c->OwningThread == me) { InterlockedIncrement(&c->LockCount); c->RecursionCount++; return; }
    if (InterlockedIncrement(&c->LockCount)) WaitForSingleObject(cs_event(c), INFINITE);
    c->OwningThread = me; c->RecursionCount = 1;
}
EXP void WINAPI RtlLeaveCriticalSection(CRITICAL_SECTION *c)
{
    if (--c->RecursionCount) { InterlockedDecrement(&c->LockCount); return; }
    c->OwningThread = 0; if (InterlockedDecrement(&c->LockCount) >= 0) SetEvent(cs_event(c));
}
EXP BOOL WINAPI RtlIsCriticalSectionLocked(CRITICAL_SECTION *c) { return c->RecursionCount != 0; }
EXP BOOL WINAPI RtlIsCriticalSectionLockedByThread(CRITICAL_SECTION *c) { return c->OwningThread == (HANDLE)(u64)TID && c->RecursionCount; }
EXP LONG WINAPI RtlWaitOnAddress(const void *a, const void *cmp, SIZE_T n, const LARGE_INTEGER *t) { return (LONG)RexWait((void*)a, (void*)cmp, n, t ? (u32)(-t->QuadPart / 10000) : INFINITE); }
EXP void WINAPI RtlWakeAddressAll(const void *a) { RexWake((void*)a, 1); }
EXP void WINAPI RtlWakeAddressSingle(const void *a) { RexWake((void*)a, 0); }
/* SRW lock: 1 taken for writing, 2 somebody waits, 4 one reader */
EXP void WINAPI RtlInitializeSRWLock(RTL_SRWLOCK *l) { l->Ptr = 0; }
EXP BOOLEAN WINAPI RtlTryAcquireSRWLockExclusive(RTL_SRWLOCK *l) { u64 v = (u64)l->Ptr; return !(v & ~2ull) && __sync_bool_compare_and_swap((u64*)l, v, v | 1); }
EXP BOOLEAN WINAPI RtlTryAcquireSRWLockShared(RTL_SRWLOCK *l) { for (;;) { u64 v = *(volatile u64*)l; if (v & 1) return 0; if (__sync_bool_compare_and_swap((u64*)l, v, v + 4)) return 1; } }
EXP void WINAPI RtlAcquireSRWLockExclusive(RTL_SRWLOCK *l) { for (;;) { u64 v = *(volatile u64*)l, w; if (!(v & ~2ull)) { if (__sync_bool_compare_and_swap((u64*)l, v, v | 1)) return; continue; } w = v | 2; if (v == w || __sync_bool_compare_and_swap((u64*)l, v, w)) RexWait(l, &w, 8, INFINITE); } }
EXP void WINAPI RtlAcquireSRWLockShared(RTL_SRWLOCK *l) { for (;;) { u64 v = *(volatile u64*)l, w; if (!(v & 1)) { if (__sync_bool_compare_and_swap((u64*)l, v, v + 4)) return; continue; } w = v | 2; if (v == w || __sync_bool_compare_and_swap((u64*)l, v, w)) RexWait(l, &w, 8, INFINITE); } }
EXP void WINAPI RtlReleaseSRWLockExclusive(RTL_SRWLOCK *l) { u64 v; do v = *(volatile u64*)l; while (!__sync_bool_compare_and_swap((u64*)l, v, 0)); if (v & 2) RexWake(l, 1); }
EXP void WINAPI RtlReleaseSRWLockShared(RTL_SRWLOCK *l) { u64 v, w; do { v = *(volatile u64*)l; w = v - 4; if (w == 2) w = 0; } while (!__sync_bool_compare_and_swap((u64*)l, v, w)); if (!w && (v & 2)) RexWake(l, 1); }
EXP void WINAPI RtlInitializeConditionVariable(RTL_CONDITION_VARIABLE *v) { v->Ptr = 0; }
EXP void WINAPI RtlWakeConditionVariable(RTL_CONDITION_VARIABLE *v) { __sync_fetch_and_add((u32*)v, 1); RexWake(v, 0); }
EXP void WINAPI RtlWakeAllConditionVariable(RTL_CONDITION_VARIABLE *v) { __sync_fetch_and_add((u32*)v, 1); RexWake(v, 1); }
/* ---- meetings by a number (keyed events) ----  One thread waits with a key, another releases the same key, and each goes on when both are there.  Windows XP
 * has them for a handle, Vista for all; done here for the threads of this process.  C runtimes and the locks of Firefox builds for XP rest on them */
typedef struct KN { struct KN *next; u64 key; u32 release; volatile u32 met; } KN;
static struct { RTL_SRWLOCK l; KN *first; } kev[64];
static LONG meet(u64 key, u32 release, const LARGE_INTEGER *t)
{
    u32 b = (u32)(key >> 4 ^ key >> 12) & 63, ms = 0xffffffffu, zero = 0, t0 = GetTickCount(), left, in; KN n, **q; if (key & 1) return 0xC00000EF;
    if (t) { LONGLONG d = t->QuadPart; if (d > 0) { FILETIME f; GetSystemTimeAsFileTime(&f); d = (LONGLONG)((u64)f.dwHighDateTime << 32 | f.dwLowDateTime) - d; if (d > 0) d = 0; } d = (-d + 9999) / 10000; ms = d > 0x7fffffff ? 0x7fffffff : (u32)d; }
    RtlAcquireSRWLockExclusive(&kev[b].l);
    for (q = &kev[b].first; *q; q = &(*q)->next) if ((*q)->key == key && (*q)->release != release) { KN *o = *q; *q = o->next; o->met = 1; RexWake((void*)&o->met, 1); RtlReleaseSRWLockExclusive(&kev[b].l); return 0; }
    n.next = 0; n.key = key; n.release = release; n.met = 0; *q = &n; RtlReleaseSRWLockExclusive(&kev[b].l);
    while (!n.met) {
        in = GetTickCount() - t0; left = ms == 0xffffffffu ? ms : in >= ms ? 0 : ms - in; if (left) { RexWait((void*)&n.met, &zero, 4, left); continue; }
        RtlAcquireSRWLockExclusive(&kev[b].l); if (n.met) { RtlReleaseSRWLockExclusive(&kev[b].l); break; } for (q = &kev[b].first; *q != &n; q = &(*q)->next) ; *q = n.next; RtlReleaseSRWLockExclusive(&kev[b].l); return 0x102; }
    RtlAcquireSRWLockExclusive(&kev[b].l); RtlReleaseSRWLockExclusive(&kev[b].l); return 0;      /* (the other one has done with this thread's stack) */
}
EXP LONG WINAPI NtWaitForKeyedEvent(HANDLE h, void *key, BOOLEAN alert, LARGE_INTEGER *t) { (void)h; (void)alert; return meet((u64)key, 0, t); }
EXP LONG WINAPI NtReleaseKeyedEvent(HANDLE h, void *key, BOOLEAN alert, LARGE_INTEGER *t) { (void)h; (void)alert; return meet((u64)key, 1, t); }
LONG WINAPI NtCreateEvent(HANDLE*, ULONG, void*, ULONG, BOOLEAN);
EXP LONG WINAPI NtCreateKeyedEvent(HANDLE *h, ULONG a, void *oa, ULONG f) { if (f) return 0xC00000F2; if (oa && *(void**)((u8*)oa + 16)) return 0xC00000BB; return NtCreateEvent(h, 0x1F0003, 0, 0, 0); }      /* (with a name: for other processes too - refused) */
EXP ULONGLONG WINAPI VerSetConditionMask(ULONGLONG m, DWORD t, BYTE c) { int i; c &= 7; for (i = 0; i < 8; i++) if (t >> i & 1) return m | (u64)c << (i * 3) | 1ull << 63; return m; }
EXP BOOL WINAPI RexSleepCS(RTL_CONDITION_VARIABLE *v, CRITICAL_SECTION *c, DWORD ms) { u32 s = *(volatile u32*)v; u64 r; RtlLeaveCriticalSection(c); r = RexWait(v, &s, 4, ms); RtlEnterCriticalSection(c); return !r; }
EXP BOOL WINAPI RexSleepSRW(RTL_CONDITION_VARIABLE *v, RTL_SRWLOCK *l, DWORD ms, ULONG fl) { u32 s = *(volatile u32*)v; u64 r; if (fl & 1) RtlReleaseSRWLockShared(l); else RtlReleaseSRWLockExclusive(l); r = RexWait(v, &s, 4, ms); if (fl & 1) RtlAcquireSRWLockShared(l); else RtlAcquireSRWLockExclusive(l); return !r; }
/* once: 0 new, 1 being done, 2 done | context */
EXP void WINAPI RtlRunOnceInitialize(RTL_RUN_ONCE *o) { o->Ptr = 0; }
EXP DWORD WINAPI RtlRunOnceBeginInitialize(RTL_RUN_ONCE *o, DWORD fl, PVOID *ctx)
{
    for (;;) {
        u64 v = *(volatile u64*)o;
        if ((v & 3) == 2) { if (ctx) *ctx = (void*)(v & ~3ull); return 0; }
        if (fl & 1) return 0xC0000001;                           /* only asked */
        if (!v || (fl & 2)) { if (fl & 2) return 0x103; if (__sync_bool_compare_and_swap((u64*)o, 0, 1)) return 0x103; continue; }
        RexWait(o, &v, 8, INFINITE);
    }
}
EXP DWORD WINAPI RtlRunOnceComplete(RTL_RUN_ONCE *o, DWORD fl, PVOID ctx) { if ((u64)ctx & 3) return 0xC000000D; if (fl & 4) { *(volatile u64*)o = 0; } else if (fl & 2) { if (!__sync_bool_compare_and_swap((u64*)o, 0, (u64)ctx | 2)) return 0xC0000001; } else *(volatile u64*)o = (u64)ctx | 2; RexWake(o, 1); return 0; }
EXP DWORD WINAPI RtlRunOnceExecuteOnce(RTL_RUN_ONCE *o, PRTL_RUN_ONCE_INIT_FN f, PVOID p, PVOID *ctx) { void *x = 0; DWORD r = RtlRunOnceBeginInitialize(o, 0, ctx); if (r != 0x103) return r; if (!f(o, p, ctx ? ctx : &x)) { RtlRunOnceComplete(o, 4, 0); return 0xC0000001; } return RtlRunOnceComplete(o, 0, ctx ? *ctx : 0); }

/* ==== singly linked lists ==== */
#undef RtlInitializeSListHead
#undef RtlFirstEntrySList
EXP void WINAPI RtlInitializeSListHead(SLIST_HEADER *h) { h->Alignment = h->Region = 0; }
EXP SLIST_ENTRY *WINAPI RtlFirstEntrySList(const SLIST_HEADER *h) { return (SLIST_ENTRY*)(h->Region & ~15ull); }
EXP USHORT WINAPI RtlQueryDepthSList(SLIST_HEADER *h) { return (USHORT)h->Alignment; }
static int sl_cas(SLIST_HEADER *h, u64 lo, u64 hi, u64 nlo, u64 nhi) { u8 ok; __asm__ __volatile__("lock; cmpxchg16b %1; sete %0" : "=q"(ok), "+m"(*h), "+a"(lo), "+d"(hi) : "b"(nlo), "c"(nhi) : "cc", "memory"); return ok; }
EXP SLIST_ENTRY *WINAPI RtlInterlockedPushListSListEx(SLIST_HEADER *h, SLIST_ENTRY *a, SLIST_ENTRY *b, ULONG n) { u64 lo, hi; do { lo = h->Alignment; hi = h->Region; b->Next = (SLIST_ENTRY*)(hi & ~15ull); } while (!sl_cas(h, lo, hi, ((lo & ~0xffffull) + 0x10000) | ((lo + n) & 0xffff), (u64)a | (hi & 15))); return (SLIST_ENTRY*)(hi & ~15ull); }
EXP SLIST_ENTRY *WINAPI RtlInterlockedPushEntrySList(SLIST_HEADER *h, SLIST_ENTRY *e) { return RtlInterlockedPushListSListEx(h, e, e, 1); }
EXP SLIST_ENTRY *WINAPI RtlInterlockedPopEntrySList(SLIST_HEADER *h) { u64 lo, hi; SLIST_ENTRY *e; do { lo = h->Alignment; hi = h->Region; e = (SLIST_ENTRY*)(hi & ~15ull); if (!e) return 0; } while (!sl_cas(h, lo, hi, ((lo & ~0xffffull) + 0x10000) | ((lo - 1) & 0xffff), (u64)e->Next | (hi & 15))); return e; }
EXP SLIST_ENTRY *WINAPI RtlInterlockedFlushSList(SLIST_HEADER *h) { u64 lo, hi; do { lo = h->Alignment; hi = h->Region; if (!(hi & ~15ull)) return 0; } while (!sl_cas(h, lo, hi, (lo & ~0xffffull) + 0x10000, hi & 15)); return (SLIST_ENTRY*)(hi & ~15ull); }

/* ==== small things ==== */
EXP PVOID WINAPI RtlEncodePointer(PVOID p) { return (PVOID)ROR17((u64)p ^ 0x5A17C39E2D4B8F61ull); }
EXP PVOID WINAPI RtlDecodePointer(PVOID p) { return (PVOID)(ROL17((u64)p) ^ 0x5A17C39E2D4B8F61ull); }
EXP PIMAGE_NT_HEADERS WINAPI RtlImageNtHeader(PVOID b) { u8 *h = b; return h[0] == 'M' && h[1] == 'Z' ? (PIMAGE_NT_HEADERS)(h + *(u32*)(h + 0x3C)) : 0; }
EXP PVOID WINAPI RtlImageDirectoryEntryToData(PVOID b, BOOLEAN img, USHORT n, PULONG sz) { u8 *o = (u8*)RtlImageNtHeader(b); (void)img; if (!o) return 0; o += 24 + 112 + 8 * n; *sz = *(u32*)(o + 4); return *(u32*)o ? (u8*)b + *(u32*)o : 0; }
EXP PIMAGE_SECTION_HEADER WINAPI RtlImageRvaToSection(const IMAGE_NT_HEADERS *n, HMODULE m, DWORD rva) { IMAGE_SECTION_HEADER *s = IMAGE_FIRST_SECTION(n); int i; (void)m; for (i = 0; i < n->FileHeader.NumberOfSections; i++, s++) if (rva >= s->VirtualAddress && rva < s->VirtualAddress + s->SizeOfRawData) return s; return 0; }
EXP LONG WINAPI RtlGetLastNtStatus(void) { return (LONG)gs32(0x1250); }
EXP DWORD WINAPI RtlGetLastWin32Error(void) { return gs32(0x68); }
EXP void WINAPI RtlSetLastWin32Error(DWORD e) { sgs32(0x68, e); }
EXP PPEB WINAPI RtlGetCurrentPeb(void) { return (PPEB)PEBP; }
EXP LONG WINAPI RtlGetVersion(RTL_OSVERSIONINFOW *v) { u8 *p = PEBP; v->dwMajorVersion = *(u32*)(p + 0x118); v->dwMinorVersion = *(u32*)(p + 0x11C); v->dwBuildNumber = *(u16*)(p + 0x120); v->dwPlatformId = 2; v->szCSDVersion[0] = 0; if (v->dwOSVersionInfoSize >= sizeof(RTL_OSVERSIONINFOEXW)) { RTL_OSVERSIONINFOEXW *x = (void*)v; x->wServicePackMajor = x->wServicePackMinor = 0; x->wSuiteMask = 0x100; x->wProductType = 1; x->wReserved = 0; } return 0; }
EXP void WINAPI RtlGetNtVersionNumbers(DWORD *a, DWORD *b, DWORD *c) { u8 *p = PEBP; if (a) *a = *(u32*)(p + 0x118); if (b) *b = *(u32*)(p + 0x11C); if (c) *c = *(u16*)(p + 0x120) | 0xF0000000; }
EXP void WINAPI RtlInitUnicodeString(UNICODE_STRING *u, PCWSTR s) { u32 n = 0; if (s) while (s[n]) n++; u->Buffer = (PWSTR)s; u->Length = (USHORT)(n * 2); u->MaximumLength = s ? (USHORT)(n * 2 + 2) : 0; }
EXP void WINAPI RtlInitAnsiString(ANSI_STRING *u, PCSTR s) { u32 n = 0; if (s) while (s[n]) n++; u->Buffer = (PSTR)s; u->Length = (USHORT)n; u->MaximumLength = s ? (USHORT)(n + 1) : 0; }

__asm__(".text\n.globl __chkstk\n__chkstk:\n pushq %r10\n pushq %r11\n leaq 0x18(%rsp),%r10\n xorl %r11d,%r11d\n subq %rax,%r10\n cmovbq %r11,%r10\n movq %gs:0x10,%r11\n cmpq %r11,%r10\n jae 2f\n andw $0xF000,%r10w\n1: leaq -0x1000(%r11),%r11\n movb $0,(%r11)\n cmpq %r11,%r10\n jne 1b\n2: popq %r11\n popq %r10\n ret\n");
/* ==== what the C runtime wants ==== */
void WINAPI GetSystemTimeAsFileTime(LPFILETIME);
EXP LONG WINAPI NtQuerySystemTime(PLARGE_INTEGER t) { GetSystemTimeAsFileTime((LPFILETIME)t); return 0; }
EXP BOOLEAN WINAPI RtlTimeToSecondsSince1970(LARGE_INTEGER *t, DWORD *s) { u64 v = ((u64)t->QuadPart / 10000000) - 11644473600ull; if (v >> 32) return 0; *s = (u32)v; return 1; }
EXP BOOLEAN WINAPI RtlTimeToSecondsSince1980(LARGE_INTEGER *t, DWORD *s) { u64 v = ((u64)t->QuadPart / 10000000) - 11960006400ull; if (v >> 32) return 0; *s = (u32)v; return 1; }
EXP void WINAPI RtlSecondsSince1970ToTime(DWORD s, LARGE_INTEGER *t) { t->QuadPart = ((u64)s + 11644473600ull) * 10000000; }
typedef struct { ULONG SizeOfBitMap; PULONG Buffer; } BM;
EXP void WINAPI RtlInitializeBitMap(BM *b, PULONG p, ULONG n) { b->SizeOfBitMap = n; b->Buffer = p; }
EXP void WINAPI RtlSetBits(BM *b, ULONG i, ULONG n) { for (; n--; i++) if (i < b->SizeOfBitMap) b->Buffer[i >> 5] |= 1u << (i & 31); }
EXP void WINAPI RtlClearBits(BM *b, ULONG i, ULONG n) { for (; n--; i++) if (i < b->SizeOfBitMap) b->Buffer[i >> 5] &= ~(1u << (i & 31)); }
EXP void WINAPI RtlClearAllBits(BM *b) { RtlClearBits(b, 0, b->SizeOfBitMap); }
EXP void WINAPI RtlSetAllBits(BM *b) { RtlSetBits(b, 0, b->SizeOfBitMap); }
EXP BOOLEAN WINAPI RtlAreBitsSet(BM *b, ULONG i, ULONG n) { if (!n || i + n > b->SizeOfBitMap) return 0; for (; n--; i++) if (!(b->Buffer[i >> 5] >> (i & 31) & 1)) return 0; return 1; }
EXP BOOLEAN WINAPI RtlAreBitsClear(BM *b, ULONG i, ULONG n) { if (!n || i + n > b->SizeOfBitMap) return 0; for (; n--; i++) if (b->Buffer[i >> 5] >> (i & 31) & 1) return 0; return 1; }
/* ==== strings.  Memory: the process heap; RtlFreeHeap is KERNEL32's HeapFree (a forward), which knows these blocks ==== */
BOOL WINAPI RexHeapFree(HANDLE, DWORD, void*);
#undef RtlCompareUnicodeString
int WINAPI MultiByteToWideChar(UINT, DWORD, LPCCH, int, LPWSTR, int); int WINAPI WideCharToMultiByte(UINT, DWORD, LPCWCH, int, LPSTR, int, LPCCH, LPBOOL); LPWSTR WINAPI CharUpperW(LPWSTR);
EXP WCHAR WINAPI RtlUpcaseUnicodeChar(WCHAR c) { return c < 128 ? (c >= 'a' && c <= 'z' ? c - 32 : c) : (WCHAR)(u64)CharUpperW((LPWSTR)(u64)c); }
EXP LONG WINAPI RtlCompareUnicodeString(const UNICODE_STRING *a, const UNICODE_STRING *b, BOOLEAN ci) { u32 i, n = a->Length / 2, m = b->Length / 2; for (i = 0; i < n && i < m; i++) { WCHAR x = a->Buffer[i], y = b->Buffer[i]; if (ci) { x = RtlUpcaseUnicodeChar(x); y = RtlUpcaseUnicodeChar(y); } if (x != y) return (LONG)x - y; } return (LONG)n - (LONG)m; }
EXP BOOLEAN WINAPI RtlEqualUnicodeString(const UNICODE_STRING *a, const UNICODE_STRING *b, BOOLEAN ci) { return a->Length == b->Length && !RtlCompareUnicodeString(a, b, ci); }
EXP BOOLEAN WINAPI RtlPrefixUnicodeString(const UNICODE_STRING *a, const UNICODE_STRING *b, BOOLEAN ci) { UNICODE_STRING t = *b; if (b->Length < a->Length) return 0; t.Length = a->Length; return !RtlCompareUnicodeString(a, &t, ci); }
EXP void WINAPI RtlFreeUnicodeString(UNICODE_STRING *u) { if (u->Buffer) RexHeapFree(HEAP, 0, u->Buffer); u->Buffer = 0; u->Length = u->MaximumLength = 0; }
EXP void WINAPI RtlFreeAnsiString(ANSI_STRING *u) { if (u->Buffer) RexHeapFree(HEAP, 0, u->Buffer); u->Buffer = 0; u->Length = u->MaximumLength = 0; }
EXP LONG WINAPI RtlDuplicateUnicodeString(int f, const UNICODE_STRING *s, UNICODE_STRING *d)       /* 1: a zero at the end, 2: memory for an empty one too */
{
    u32 n; if (!s || !d || s->Length > s->MaximumLength || (!s->Length && s->MaximumLength && !s->Buffer) || f == 2 || (f & ~3)) return 0xC000000D; n = s->Length; d->Length = d->MaximumLength = 0; d->Buffer = 0;
    if (!n && !(f & 2)) return 0; if (n > 0xfffc) return 0xC0000106; d->Buffer = HeapAlloc(HEAP, 0, n + 2); if (!d->Buffer) return 0xC0000017; memmove(d->Buffer, s->Buffer, n); d->Length = (USHORT)n; d->MaximumLength = (USHORT)n; if (f & 1) { d->Buffer[n / 2] = 0; d->MaximumLength += 2; } return 0;
}
EXP BOOLEAN WINAPI RtlCreateUnicodeString(UNICODE_STRING *u, PCWSTR s) { UNICODE_STRING t; RtlInitUnicodeString(&t, s); return !RtlDuplicateUnicodeString(3, &t, u); }
EXP LONG WINAPI RtlAnsiStringToUnicodeString(UNICODE_STRING *d, ANSI_STRING *s, BOOLEAN make)
{
    int n = s->Length ? MultiByteToWideChar(0, 0, s->Buffer, s->Length, 0, 0) : 0; if (n > 0x7ffe) return 0xC00000F0; if (make) { d->Buffer = HeapAlloc(HEAP, 0, 2 * n + 2); if (!d->Buffer) return 0xC0000017; d->MaximumLength = (USHORT)(2 * n + 2); } else if (d->MaximumLength < 2 * n + 2) return 0x80000005;
    if (n) MultiByteToWideChar(0, 0, s->Buffer, s->Length, d->Buffer, n); d->Buffer[n] = 0; d->Length = (USHORT)(2 * n); return 0;
}
EXP LONG WINAPI RtlUnicodeStringToAnsiString(ANSI_STRING *d, const UNICODE_STRING *s, BOOLEAN make)
{
    int n = s->Length ? WideCharToMultiByte(0, 0, s->Buffer, s->Length / 2, 0, 0, 0, 0) : 0; if (n > 0xfffe) return 0xC00000F0; if (make) { d->Buffer = HeapAlloc(HEAP, 0, n + 1); if (!d->Buffer) return 0xC0000017; d->MaximumLength = (USHORT)(n + 1); } else if (d->MaximumLength < n + 1) return 0x80000005;
    if (n) WideCharToMultiByte(0, 0, s->Buffer, s->Length / 2, d->Buffer, n, 0, 0); d->Buffer[n] = 0; d->Length = (USHORT)n; return 0;
}
EXP void WINAPI RtlInitString(ANSI_STRING *u, PCSTR s) { RtlInitAnsiString(u, s); }
EXP WCHAR WINAPI RtlDowncaseUnicodeChar(WCHAR c) { return c < 128 ? (c >= 'A' && c <= 'Z' ? c + 32 : c) : (WCHAR)(u64)CharLowerW((LPWSTR)(u64)c); }
EXP LONG WINAPI RtlCompareString(const ANSI_STRING *a, const ANSI_STRING *b, BOOLEAN ci) { u32 i, n = a->Length < b->Length ? a->Length : b->Length; for (i = 0; i < n; i++) { u8 x = a->Buffer[i], y = b->Buffer[i]; if (ci) { if (x >= 'a' && x <= 'z') x -= 32; if (y >= 'a' && y <= 'z') y -= 32; } if (x != y) return (LONG)x - y; } return (LONG)a->Length - b->Length; }
EXP BOOLEAN WINAPI RtlCreateUnicodeStringFromAsciiz(UNICODE_STRING *d, PCSTR s) { ANSI_STRING a; RtlInitAnsiString(&a, s); return !RtlAnsiStringToUnicodeString(d, &a, 1); }
EXP LONG WINAPI RtlUnicodeToMultiByteSize(PULONG n, PWCH s, ULONG b) { *n = b ? WideCharToMultiByte(0, 0, s, b / 2, 0, 0, 0, 0) : 0; return 0; }
EXP LONG WINAPI RtlUnicodeToMultiByteN(char *d, DWORD max, DWORD *got, const WCHAR *s, DWORD b)      /* what has room, no more */
{
    u32 i = 0, k = 0; b /= 2; while (i < b) { char t[8]; u32 z = b - i > 1 && (s[i] & 0xfc00) == 0xd800 ? 2 : 1; int n = WideCharToMultiByte(0, 0, s + i, z, t, 8, 0, 0), j; if (n <= 0 || k + n > max) break; for (j = 0; j < n; j++) d[k++] = t[j]; i += z; } if (got) *got = k; return 0;
}
static int hexv(WCHAR c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
EXP LONG WINAPI RtlGUIDFromString(const UNICODE_STRING *s, GUID *g)
{
    static const char f[] = "{33221100-5544-7766-8899-aabbccddeeff}"; u32 i; const WCHAR *p = s->Buffer; u8 *o = (u8*)g; if (s->Length < 76) return 0xC000000D;
    for (i = 0; i < 38; i++) { if (f[i] == '{' || f[i] == '}' || f[i] == '-') { if (p[i] != f[i]) return 0xC000000D; } else { int a = hexv(p[i]), b = hexv(p[i + 1]); if (a < 0 || b < 0) return 0xC000000D; o[hexv(f[i])] = (u8)(a << 4 | b); i++; } } return 0;
}
/* addresses of IPv6 as text and back (RFC 5952; the longest row of zeros is ::, IPv4 at the end where it belongs there) */
EXP LONG WINAPI RtlIpv6AddressToStringExW(const u8 *a, ULONG scope, USHORT port, WCHAR *out, ULONG *size)
{
    WCHAR t[80], *p = t; u16 w[8]; int i, at = -1, len = 0, n = 8; if (!a || !size || (!out && *size)) return 0xC000000D; for (i = 0; i < 8; i++) w[i] = (u16)(a[2 * i] << 8 | a[2 * i + 1]);
    for (i = 0; i < 8; ) { int k = i; while (k < 8 && !w[k]) k++; if (k - i > len && k - i > 1) { at = i; len = k - i; } i = k + 1; }
    if (!w[0] && !w[1] && !w[2] && !w[3] && ((!w[4] && w[5] == 0xffff) || (!w[4] && !w[5] && w[6]))) n = 6;
    if (port) *p++ = '['; for (i = 0; i < n; i++) { if (i == at) { *p++ = ':'; if (!i) *p++ = ':'; i += len - 1; if (i >= n) i = n - 1; continue; } { int s, on = 0; for (s = 12; s >= 0; s -= 4) { int d = w[i] >> s & 15; if (d || on || !s) { *p++ = "0123456789abcdef"[d]; on = 1; } } } if (i < 7) *p++ = ':'; }
    if (n == 6) for (i = 12; i < 16; i++) { u32 v = a[i]; if (v >= 100) *p++ = '0' + v / 100; if (v >= 10) *p++ = '0' + v / 10 % 10; *p++ = '0' + v % 10; if (i < 15) *p++ = '.'; }
    { u32 v[2]; WCHAR c[2] = { '%', ':' }; int k; v[0] = scope; v[1] = (u16)(port << 8 | port >> 8); for (k = 0; k < 2; k++) { WCHAR b[12]; int m = 0; u32 x = v[k]; if (!x) continue; if (k) *p++ = ']'; *p++ = c[k]; while (x) { b[m++] = '0' + x % 10; x /= 10; } while (m) *p++ = b[--m]; } }
    *p++ = 0; n = p - t; if (*size < (u32)n) { *size = n; return 0xC000000D; } *size = n; for (i = 0; i < n; i++) out[i] = t[i]; return 0;
}
EXP LONG WINAPI RtlIpv6StringToAddressW(const WCHAR *s, const WCHAR **end, u8 *a)
{
    u16 w[8]; int n = 0, gap = -1, i, k; const WCHAR *p = s; for (i = 0; i < 8; i++) w[i] = 0; if (end) *end = s;
    if (p[0] == ':') { if (p[1] != ':') return 0xC000000D; gap = 0; p += 2; }
    while (n < 8 && hexv(*p) >= 0) {
        const WCHAR *q = p; u32 v = 0; for (k = 0; k < 4 && hexv(*p) >= 0; k++) v = v << 4 | hexv(*p++);
        if (*p == '.' && n <= 6) { u8 b[4]; p = q; for (k = 0; k < 4; k++) { u32 x = 0; int d = 0; while (*p >= '0' && *p <= '9' && d < 3) { x = x * 10 + *p++ - '0'; d++; } if (!d || x > 255 || (k < 3 && *p++ != '.')) return 0xC000000D; b[k] = (u8)x; } w[n++] = (u16)(b[0] << 8 | b[1]); w[n++] = (u16)(b[2] << 8 | b[3]); break; }
        w[n++] = (u16)v; if (*p != ':') break; if (p[1] == ':') { if (gap >= 0) return 0xC000000D; gap = n; p += 2; } else if (n < 8 && hexv(p[1]) >= 0) p++; else break;
    }
    if (gap < 0 && n < 8) return 0xC000000D; if (gap >= 0) { int z = 8 - n; for (i = 7; i >= gap + z; i--) w[i] = w[i - z]; for (i = gap; i < gap + z; i++) w[i] = 0; }
    for (i = 0; i < 8; i++) { a[2 * i] = (u8)(w[i] >> 8); a[2 * i + 1] = (u8)w[i]; } if (end) *end = p; return 0;
}
/* C:\X -> \??\C:\X, \\server\x -> \??\UNC\server\x, \\.\x and \\?\x -> \??\x  (NT 3.x and 4.0 say \DosDevices for \??) */
DWORD WINAPI GetFullPathNameW(LPCWSTR, DWORD, LPWSTR, LPWSTR*);
EXP LONG WINAPI RtlDosPathNameToNtPathName_U_WithStatus(PCWSTR s, UNICODE_STRING *d, PWSTR *part, void *cur)
{
    static const WCHAR pn[] = L"\\??\\", po[] = L"\\DosDevices\\"; const WCHAR *pre = *(u32*)(PEBP + 0x118) >= 5 ? pn : po, *q; WCHAR *b; u32 n, k = 0, i, skip = 0, unc = 0; if (cur) return 0xC00000BB; if (!s || !*s) return 0xC0000033;
    if (s[0] == '\\' && (s[1] == '\\' || s[1] == '?') && s[2] == '?' && s[3] == '\\') { for (n = 0; s[n]; n++) ; b = HeapAlloc(HEAP, 0, 2 * n + 40); if (!b) return 0xC0000017; for (q = pre; *q; q++) b[k++] = *q; for (i = 4; i <= n; i++) b[k++] = s[i]; k--; goto have; }
    {   /* a device by its old name, wherever one is (Windows 9x makes a file name of it) */
        static const char dv[] = "CON\0PRN\0AUX\0NUL\0COM\0LPT"; u32 e, f; for (n = f = 0; s[n]; n++) if (s[n] == '\\' || s[n] == '/' || (s[n] == ':' && n == 1)) f = n + 1; for (e = f; e < f + 3 && s[e]; e++) ;
        if (e == f + 3) for (i = 0; i < 6; i++) if ((s[f] & ~32) == dv[4 * i] && (s[f + 1] & ~32) == dv[4 * i + 1] && (s[f + 2] & ~32) == dv[4 * i + 2]) { if (i > 3 && !(s[e] >= '1' && s[e] <= '9')) break; n = e + (i > 3); if (s[n] && s[n] != '.' && s[n] != ' ' && s[n] != ':') break; if (!(b = HeapAlloc(HEAP, 0, 60))) return 0xC0000017; for (q = pre; *q; q++) b[k++] = *q; for (i = f; i < n; i++) b[k++] = s[i]; b[k] = 0; goto have; } }
    n = GetFullPathNameW(s, 0, 0, 0); if (!n) return 0xC0000033; b = HeapAlloc(HEAP, 0, 2 * n + 60); if (!b) return 0xC0000017;
    { WCHAR *t = HeapAlloc(HEAP, 0, 2 * n + 2); u32 m; if (!t) { RexHeapFree(HEAP, 0, b); return 0xC0000017; } m = GetFullPathNameW(s, n, t, 0); if (!m || m >= n) { RexHeapFree(HEAP, 0, t); RexHeapFree(HEAP, 0, b); return 0xC0000033; }
      if (t[0] == '\\' && t[1] == '\\') { if (t[2] == '.' && t[3] == '\\') skip = 4; else { skip = 2; unc = 1; } }
      for (q = pre; *q; q++) b[k++] = *q; if (unc) for (q = L"UNC\\"; *q; q++) b[k++] = *q; for (i = skip; i <= m; i++) b[k++] = t[i]; k--; RexHeapFree(HEAP, 0, t); }
have:
    if (2 * k > 0xfffc) { RexHeapFree(HEAP, 0, b); return 0xC0000106; } d->Buffer = b; d->Length = (USHORT)(2 * k); d->MaximumLength = (USHORT)(2 * k + 2); if (part) { *part = 0; for (i = k; i && b[i - 1] != '\\'; i--) ; if (i < k) *part = b + i; } return 0;
}
EXP BOOL WINAPI RtlDosPathNameToNtPathName_U(PCWSTR s, UNICODE_STRING *d, PCWSTR *part, void *cur) { return RtlDosPathNameToNtPathName_U_WithStatus(s, d, (PWSTR*)part, cur) >= 0; }
BOOL WINAPI QueryPerformanceCounter(LARGE_INTEGER*); BOOL WINAPI QueryPerformanceFrequency(LARGE_INTEGER*);
EXP BOOL WINAPI RtlQueryPerformanceCounter(LARGE_INTEGER *q) { return QueryPerformanceCounter(q); }
EXP BOOL WINAPI RtlQueryPerformanceFrequency(LARGE_INTEGER *q) { return QueryPerformanceFrequency(q); }
static u32 ms_of(const LARGE_INTEGER *t) { FILETIME f; long long n; if (!t) return INFINITE; if (t->QuadPart <= 0) n = -t->QuadPart / 10000; else { GetSystemTimeAsFileTime(&f); n = (t->QuadPart - *(long long*)&f) / 10000; if (n < 0) n = 0; } return n > 0xfffffffell ? 0xfffffffe : (u32)n; }
EXP LONG WINAPI RtlSleepConditionVariableSRW(RTL_CONDITION_VARIABLE *v, RTL_SRWLOCK *l, const LARGE_INTEGER *t, ULONG f) { return RexSleepSRW(v, l, ms_of(t), f) ? 0 : 0x102; }
EXP LONG WINAPI RtlSleepConditionVariableCS(RTL_CONDITION_VARIABLE *v, CRITICAL_SECTION *l, const LARGE_INTEGER *t) { return RexSleepCS(v, l, ms_of(t)) ? 0 : 0x102; }
EXP LONG WINAPI LdrAddRefDll(ULONG f, HMODULE m) { (void)f; (void)m; return 0; }       /* (modules stay loaded) */
EXP const u32 RexBuild = REX64_BUILD;
BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID r) { (void)h; (void)r; if (why == 1) RtlInitializeCriticalSection(&veh_cs); return 1; }
/* what is written in assembly above */
__asm__(".section .drectve\n .ascii \" -export:RtlCaptureContext -export:RtlRaiseException -export:__chkstk -export:KiUserExceptionDispatcher\"\n .text\n");

/* ==== the loader's lock ==== (the program's side of it: whoever takes it by this function keeps out the others who do) */
static CRITICAL_SECTION ldr_cs; static volatile LONG ldr_ini;
static void ldr_ready(void) { if (ldr_ini == 2) return; if (__sync_val_compare_and_swap(&ldr_ini, 0, 1) == 0) { RtlInitializeCriticalSectionEx(&ldr_cs, 0, 0); ldr_ini = 2; } while (ldr_ini != 2) __asm__ __volatile__("pause"); }
#undef RtlEnterCriticalSection
#undef RtlLeaveCriticalSection
#undef RtlTryEnterCriticalSection
EXP LONG WINAPI LdrLockLoaderLock(ULONG fl, ULONG *how, ULONG_PTR *cookie)
{
    if (how) *how = 0; if (cookie) *cookie = 0; if ((fl & ~3u) || !cookie || ((fl & 2) && !how)) return 0xC000000D; ldr_ready();
    if (fl & 2) { if (!RtlTryEnterCriticalSection(&ldr_cs)) { *how = 2; return 0; } } else RtlEnterCriticalSection(&ldr_cs);
    if (how) *how = 1; *cookie = (ULONG_PTR)(TID & 0xffff) << 16 | 0x5AFE; return 0;
}
EXP LONG WINAPI LdrUnlockLoaderLock(ULONG fl, ULONG_PTR cookie) { if (fl & ~1u) return 0xC000000D; if (!cookie) return 0; if (cookie != ((ULONG_PTR)(TID & 0xffff) << 16 | 0x5AFE)) return 0xC000000D; RtlLeaveCriticalSection(&ldr_cs); return 0; }
