/*
 * RetroExtender - REX64.EXE: start, threads, the loop around the engine,
 * calls in both directions, faults.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 *
 * The program lives in this process.  Its memory below 4 GB is the
 * process's own at the same addresses, so what it hands to Windows needs no
 * copying; only structures with pointers in them are converted (r64thk.c).
 */
#include "r64.h"
#include "../common/rexpid.h"

CRITICAL_SECTION r64_cs; THR *r64_thrs; int r64_trace; char r64_dir[MAX_PATH], r64_rex[MAX_PATH]; u32 r64_peb, r64_retstub;
static DWORD tls_thr; static HANDLE tr_file; static int opt_flat;
static const WCHAR *prog_cmd; static WCHAR prog_path[MAX_PATH];
void __stdcall r64_yield(void) { Sleep(0); }

/* ---- small helpers: no C runtime (NT 3.1 has none we could use) ---- */
void xcpy(void *d, const void *s, u32 n) { u8 *a = d; const u8 *b = s; if (a > b && a < b + n) while (n--) a[n] = b[n]; else { u32 k = n >> 2; n &= 3; __asm__ __volatile__("rep; movsl; movl %3,%%ecx; rep; movsb" : "+D"(a), "+S"(b), "+c"(k) : "r"(n) : "memory"); } }
void xset(void *d, int v, u32 n) { u8 *a = d; while (n--) *a++ = (u8)v; }
int xcmp(const void *a, const void *b, u32 n) { const u8 *x = a, *y = b; for (; n; n--, x++, y++) if (*x != *y) return *x - *y; return 0; }
void *memcpy(void *d, const void *s, size_t n) { xcpy(d, s, n); return d; }
void *memset(void *d, int v, size_t n) { xset(d, v, n); return d; }
u32 xlen(const char *s) { u32 n = 0; while (s[n]) n++; return n; }
static int lc(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
int xicmp(const char *a, const char *b) { while (*a && lc((u8)*a) == lc((u8)*b)) a++, b++; return lc((u8)*a) - lc((u8)*b); }
u32 wlen(const WCHAR *s) { u32 n = 0; while (s[n]) n++; return n; }
void wcat(WCHAR *d, const WCHAR *s) { d += wlen(d); while ((*d++ = *s++)) ; }
void w2a(char *d, const WCHAR *s, u32 n) { u32 i; for (i = 0; i + 1 < n && s[i]; i++) d[i] = s[i] < 256 ? (char)s[i] : '?'; d[i] = 0; }
void *xalloc(u32 n) { return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n); }
void xfree(void *p) { if (p) HeapFree(GetProcessHeap(), 0, p); }
/* %s %S(wide) %d %x %I (64-bit hex) %c %% */
int xfmt(char *d, u32 n, const char *f, __builtin_va_list v)
{
    char t[24]; u32 k = 0; int i;
#define PUT(ch) do { if (k + 1 < n) d[k] = (ch); k++; } while (0)
    for (; *f; f++) {
        if (*f != '%') { PUT(*f); continue; }
        switch (*++f) {
        case 's': { const char *s = __builtin_va_arg(v, const char*); if (!s) s = "(null)"; while (*s) { PUT(*s); s++; } break; }
        case 'S': { const WCHAR *s = __builtin_va_arg(v, const WCHAR*); if (!s) s = L"(null)"; while (*s) { PUT(*s < 256 ? (char)*s : '?'); s++; } break; }
        case 'c': PUT((char)__builtin_va_arg(v, int)); break;
        case 'd': { s32 x = __builtin_va_arg(v, s32); u32 y = x < 0 ? -(u32)x : (u32)x; i = 0; do t[i++] = '0' + y % 10; while (y /= 10); if (x < 0) PUT('-'); while (i) PUT(t[--i]); break; }
        case 'x': { u32 y = __builtin_va_arg(v, u32); i = 0; do t[i++] = "0123456789abcdef"[y & 15]; while (y >>= 4); while (i) PUT(t[--i]); break; }
        case 'I': { u64 y = __builtin_va_arg(v, u64); i = 0; do t[i++] = "0123456789abcdef"[y & 15]; while (y >>= 4); while (i) PUT(t[--i]); break; }
        default: PUT(*f);
        }
    }
    d[k < n ? k : n - 1] = 0; return k < n ? k : n - 1;
}
int fmt(char *d, u32 n, const char *f, ...) { __builtin_va_list v; int r; __builtin_va_start(v, f); r = xfmt(d, n, f, v); __builtin_va_end(v); return r; }
/* REX64_AFTER=1: all calls of the thread that has just started a program with fewer rights (r64sbx.c), 1500 lines of them */
static u32 loud, loudn; void trace_after(void) { char v[4]; static int done; if (r64_trace == 1 && done < 2 && GetEnvironmentVariableA("REX64_AFTER", v, 4)) { done++; loudn = 1500; loud = GetCurrentThreadId(); r64_trace = 3; } }
void trace(const char *f, ...)
{
    char b[600]; int n; DWORD w, e; __builtin_va_list v;
    if (!r64_trace) return; if (loud) { if (GetCurrentThreadId() != loud) return; if (!--loudn) { loud = 0; r64_trace = 1; } }
    e = GetLastError(); n = fmt(b, 20, "%x ", GetCurrentThreadId());
    __builtin_va_start(v, f); n += xfmt(b + n, sizeof b - n - 2, f, v); __builtin_va_end(v); b[n++] = '\r'; b[n++] = '\n';
    SetFilePointer(tr_file, 0, 0, FILE_END); WriteFile(tr_file, b, n, &w, 0); SetLastError(e);      /* (several processes may write to it: a program and its driver) */
}
/* Is Windows' memory (RAM and paging file) used up?  Then say so once, in one window for all x64 programs: a browser has many processes, and each would end
 * with a box of its own about something else (seen on Windows 2000: "Unhandled exception 80000003", three times "Couldn't load XPCOM").  1: it is, and somebody says it */
int no_memory(const char *what)
{
    static const char ev[] = "RetroExtender x64: memory is used up"; MEMORYSTATUS m; char b[700]; HANDLE one; DWORD w; HANDLE h = GetStdHandle(STD_ERROR_HANDLE); int (WINAPI *mb)(HWND, LPCSTR, LPCSTR, UINT);
    w = GetLastError(); m.dwLength = sizeof m; GlobalMemoryStatus(&m); if (m.dwAvailPageFile > 48u << 20 && !(w == ERROR_COMMITMENT_LIMIT && m.dwAvailPageFile < 512u << 20)) return 0;      /* (others may have ended meanwhile and given some back) */
    fmt(b, sizeof b, "Windows has no memory left: %d MB are in use, and there are %d MB in all (RAM and paging file). %s\r\n\r\nClose other programs or windows, or make the paging file larger: Control Panel, System, performance settings, virtual memory. "
        "For browsers of today 2000 MB or more in all are a good size.", (m.dwTotalPageFile - m.dwAvailPageFile) >> 20, m.dwTotalPageFile >> 20, what);
    trace("%s", b); one = CreateMutexA(0, 1, ev); if (!one || GetLastError() == ERROR_ALREADY_EXISTS) { if (one) CloseHandle(one); return 1; }
    if (h && h != INVALID_HANDLE_VALUE && GetFileType(h) != FILE_TYPE_UNKNOWN) { WriteFile(h, "REX64: ", 7, &w, 0); WriteFile(h, b, xlen(b), &w, 0); WriteFile(h, "\r\n", 2, &w, 0); }
    else if ((mb = (void*)GetProcAddress(LoadLibraryA("USER32.DLL"), "MessageBoxA")) != 0) mb(0, b, "RetroExtender - x64 programs", MB_OK | MB_ICONSTOP | MB_SETFOREGROUND | 0x40000 /* MB_TOPMOST */);
    CloseHandle(one); return 1;
}
void die(const char *f, ...)
{
    char b[600]; int n; DWORD w; __builtin_va_list v; HANDLE h; typedef int (WINAPI *MB)(HWND, LPCSTR, LPCSTR, UINT); MB mb;
    __builtin_va_start(v, f); n = xfmt(b, sizeof b - 2, f, v); __builtin_va_end(v);
    { DWORD e = GetLastError(); trace("END: %s", b); SetLastError(e); } if (no_memory("This program had to end.")) ExitProcess(0xC0000017);
    h = GetStdHandle(STD_ERROR_HANDLE);
    if (h && h != INVALID_HANDLE_VALUE && GetFileType(h) != FILE_TYPE_UNKNOWN) { WriteFile(h, "REX64: ", 7, &w, 0); WriteFile(h, b, n, &w, 0); WriteFile(h, "\r\n", 2, &w, 0); }
    else if ((mb = (MB)GetProcAddress(LoadLibraryA("USER32.DLL"), "MessageBoxA")) != 0) mb(0, b, "RetroExtender - x64 programs", MB_OK | MB_ICONSTOP | MB_SETFOREGROUND | 0x40000 /* MB_TOPMOST */);
    ExitProcess(0xC0000005);
}

/* ---- addresses ---- */
BIG *r64_bigs;
int add_window(u64 lo, u32 size, u32 host)
{
    int ok = 0; EnterCriticalSection(&r64_cs); if (r64_nwin < R64_MAXWIN) { ok = 1;
    r64_win[r64_nwin].lo = lo; r64_win[r64_nwin].hi = lo + size; r64_win[r64_nwin].host = host; r64_nwin++; } LeaveCriticalSection(&r64_cs); return ok;
}
BIG *big_of(u64 v) { BIG *b; for (b = r64_bigs; b; b = b->next) if (v >= b->lo && v < b->hi) return b; return 0; }
u32 h32(u64 v)
{
    int i; if (!(u32)(v >> 32)) return (u32)v;
    for (i = 0; i < r64_nwin; i++) if (v >= r64_win[i].lo && v < r64_win[i].hi) return r64_win[i].host + (u32)(v - r64_win[i].lo);
    if (big_of(v)) return (u32)v | 0x80000000u;                  /* reserved only: an address where nothing of this process can be */
    return (u32)v;
}
/* Memory that stands for addresses above 4 GB lies as high as there is room: a 32-bit value which comes back from Windows in it is taken for an
 * address.  Low down there are many that are none - at 00CE0000h a mouse at y = 206, a colour, a handle, the time since the start. */
void *r64_high(u32 size, u32 type, u32 prot)
{
    void *p = VirtualAlloc(0, size, type | MEM_TOP_DOWN, prot); u32 a;
    if ((u32)p >= 0x10000000) return p; if (p) VirtualFree(p, 0, MEM_RELEASE);      /* (Windows 9x does not know the flag) */
    if (size < 0x60000000) for (a = (0x7E000000 - size) & ~0xffffu; a >= 0x10000000; a -= 0x100000) if ((p = VirtualAlloc((void*)a, size, type, prot)) != 0) return p;
    return VirtualAlloc(0, size, type, prot);
}
u64 g64(u32 p)
{
    int i; for (i = 0; i < r64_nwin; i++) if (p >= r64_win[i].host && p - r64_win[i].host < (u32)(r64_win[i].hi - r64_win[i].lo)) return r64_win[i].lo + (p - r64_win[i].host);
    return p;
}

/* ---- a 32-bit function with n arguments; the stack is put right whatever its convention is ---- */
__asm__(".text\n.globl _call32\n_call32:\n"
    " pushl %ebp\n movl %esp,%ebp\n pushl %esi\n pushl %edi\n pushl %ebx\n"
    " movl 16(%ebp),%ecx\n movl 12(%ebp),%esi\n leal 0(,%ecx,4),%eax\n subl %eax,%esp\n movl %esp,%edi\n cld\n rep; movsl\n"
    " call *8(%ebp)\n leal -12(%ebp),%esp\n popl %ebx\n popl %edi\n popl %esi\n popl %ebp\n ret\n");

/* ---- threads ---- */
THR *thr_cur(void) { return (THR*)TlsGetValue(tls_thr); }
static THR *thr_new(u32 stksize)
{
    static u32 cookie = 0x2B992DDF; THR *t = xalloc(sizeof *t); u8 *m; u32 top;
    if (!t) return 0;
    if (stksize < 0x10000) stksize = 0x100000;
    stksize = (stksize + 0xffff) & ~0xffffu; (void)cookie;
    m = VirtualAlloc(0, sizeof(CPU) + 0x4000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);        /* thread block (2 pages + 1 for TLS), then the processor's state */
    if (!m) { xfree(t); return 0; }
    while (!(t->stk = (u32)VirtualAlloc(0, stksize, MEM_RESERVE, PAGE_READWRITE))) if ((stksize >>= 1) < 0x10000) { VirtualFree(m, 0, MEM_RELEASE); xfree(t); return 0; }
    top = t->stk + stksize; t->stktop = top; t->stklim = top - 0x4000;
    if (!VirtualAlloc((void*)t->stklim, 0x4000, MEM_COMMIT, PAGE_READWRITE)) return 0;
    t->teb = (u32)m; t->c = (CPU*)(m + 0x3040); cpu_init(t->c, m + 0x3000);
    t->event = CreateEventA(0, 0, 0, 0);
    TEB64(t, 0x08, u64) = top; TEB64(t, 0x10, u64) = t->stklim; TEB64(t, 0x30, u64) = t->teb; TEB64(t, 0x60, u64) = r64_peb;
    TEB64(t, 0x1478, u64) = t->stk; t->c->gsbase = t->teb;
    t->c->r[RSP] = top - 0x100;
    return t;
}
static void thr_attach(THR *t)                                  /* in the new thread */
{
    MOD *m;
    TlsSetValue(tls_thr, t); t->tid = GetCurrentThreadId();
    TEB64(t, 0x40, u64) = rexpid_flip(GetCurrentProcessId());      /* (Windows 9x: a small number, as REXSHIM gives and takes it) */ TEB64(t, 0x48, u64) = t->tid;
    EnterCriticalSection(&r64_cs); t->next = r64_thrs; r64_thrs = t;
    for (m = r64_mods; m; m = m->next) if (m->tlsdir) mod_tls(t, m);
    LeaveCriticalSection(&r64_cs);
}
void thr_free(THR *t)                                           /* its own stack is not in use any more: we run on Windows' one */
{
    THR **p; u32 i, *a;
    EnterCriticalSection(&r64_cs); for (p = &r64_thrs; *p; p = &(*p)->next) if (*p == t) { *p = t->next; break; } LeaveCriticalSection(&r64_cs);
    if ((a = (u32*)TEB64(t, 0x58, u32)) != 0) { extern u32 *tls_raw(u32 *arr); u32 *w = tls_raw(a), z = *(u32*)((u8*)a - 16), k; for (k = 0; k < z; k++) if (w[k]) xfree((void*)w[k]); while (a) { u32 *o = *(u32**)((u8*)a - 12); xfree((u8*)a - 16); a = o; } }       /* (r64ldr.c: mod_tls) */
    if (TEB64(t, 0x1780, u32)) xfree((void*)TEB64(t, 0x1780, u32));
    TlsSetValue(tls_thr, 0); CloseHandle(t->event); if (t->stk0 && t->stk0 != t->stk) VirtualFree((void*)t->stk0, 0, MEM_RELEASE); VirtualFree((void*)t->stk, 0, MEM_RELEASE); VirtualFree((void*)t->teb, 0, MEM_RELEASE); xfree(t);
}
/* a thread Windows has made calls the program (timers, console control ...) */
static THR *thr_need(void)
{
    THR *t = thr_cur();
    if (!t) { t = thr_new(0x40000); if (!t) die("no memory for a thread"); t->foreign = 1; thr_attach(t); mod_thread(DLL_THREAD_ATTACH); }
    return t;
}

/* ---- the program's own exceptions: the record and the context on its stack, then NTDLL's dispatcher ---- */
static u64 disp_fn;
void raise64(CPU *c, u32 code, u32 flags, u32 n, u64 i0, u64 i1)
{
    u32 sp; u8 *x; int i; THR *t = thr_cur();
    if (!disp_fn) { MOD *m = mod_find("NTDLL.DLL"); disp_fn = m ? mod_proc(m, "KiUserExceptionDispatcher", 0, 0) : 0; }
    if (!disp_fn) die("fault %x at %I (%I)", code, c->rip, i1);
    sp = (((u32)c->r[RSP] - 0x80 - 0x5B8) & ~15u) + 0x20;       /* the call area, CONTEXT, record, machine frame (NTDLL knows the distances) */
    if (sp < t->stk + 0x2000 || (u32)(c->r[RSP] >> 32) || (u32)c->r[RSP] > t->stktop) die("the program's stack is gone: fault %x at %I (address %I)", code, c->rip, i1);
    while (sp - 0x1000 < t->stklim) { t->stklim -= 0x1000; if (!VirtualAlloc((void*)t->stklim, 0x1000, MEM_COMMIT, PAGE_READWRITE)) die("no memory for the program's stack"); TEB64(t, 0x10, u64) = t->stklim; }
    x = (u8*)sp; xset(x, 0, 0x598);
    { u64 *f = (u64*)(x + 0x570); f[0] = c->rip; f[1] = 0x33; f[2] = c->rflags; f[3] = c->r[RSP]; f[4] = 0x2B; }
    *(u32*)(x + 0x30) = 0x10000F; *(u32*)(x + 0x34) = c->mxcsr; *(u16*)(x + 0x38) = 0x33; *(u16*)(x + 0x3A) = 0x2B; *(u16*)(x + 0x3C) = 0x2B; *(u16*)(x + 0x3E) = 0x53; *(u16*)(x + 0x40) = 0x2B; *(u16*)(x + 0x42) = 0x2B;
    *(u32*)(x + 0x44) = (u32)c->rflags;
    for (i = 0; i < 16; i++) *(u64*)(x + 0x78 + 8 * i) = c->r[i];
    *(u64*)(x + 0xF8) = c->rip;
    *(u16*)(x + 0x100) = (u16)c->fpu[0]; *(u16*)(x + 0x102) = (u16)c->fpu[1]; *(u32*)(x + 0x118) = c->mxcsr; *(u32*)(x + 0x11C) = 0xFFFF;
    xcpy(x + 0x1A0, c->x, 256);
    x += 0x4D0; *(u32*)x = code; *(u32*)(x + 4) = flags; *(u64*)(x + 16) = c->rip; *(u32*)(x + 24) = n; *(u64*)(x + 32) = i0; *(u64*)(x + 40) = i1;
    c->r[RSP] = sp - 0x20; c->rip = disp_fn; c->rflags = 0x202;
}
/* a fibre: the stack this thread stands on from now on (dll/fiber.c); its own one is given back when it ends */
SYS(RexStack)
{
    THR *t = thr_cur(); if (!t->stk0) t->stk0 = t->stk; t->stk = A32(0); t->stklim = A32(1); t->stktop = A32(2); TEB64(t, 0x08, u64) = t->stktop; TEB64(t, 0x10, u64) = t->stklim; TEB64(t, 0x1478, u64) = t->stk; RET(1);
}
/* a CONTEXT of the program becomes the processor's state (RtlRestoreContext, NtContinue) */
SYS(RexContinue)
{
    u8 *x = PA(u8, 0); u32 f = *(u32*)(x + 0x30); int i; THR *t = thr_cur(); FRAME *q;
    for (i = 0; i < 16; i++) c->r[i] = *(u64*)(x + 0x78 + 8 * i);
    c->rip = *(u64*)(x + 0xF8); c->rflags = *(u32*)(x + 0x44);
    if (f & 8) { c->mxcsr = *(u32*)(x + 0x34) & 0xffff; xcpy(c->x, x + 0x1A0, 256); }
    /* out of functions Windows has called: their 32-bit frames are left behind */
    for (q = t->frame; q && q->up && c->r[RSP] > q->rsp + 0x100; q = q->up) ;
    if (q != t->frame) { trace("unwinding %d calls of Windows", t->depth); t->frame = q; __builtin_longjmp(q->jb, 1); }
}

/* ---- the loop ---- */
#define N_RETURN 0                                              /* call number of the return from a callback */
static int fault(THR *t, CPU *c)                                /* 1: repaired, go on */
{
    u32 a = (u32)c->info[1];
    if (c->code == 0xC0000005u && !(u32)(c->info[1] >> 32) && a < t->stklim && a >= t->stk + 0x1000) {        /* the stack grows */
        u32 to = a & ~0xfffu; if (to - 0x3000 > t->stk && to - 0x3000 < to) to -= 0x3000;
        if (to < t->stk + 0x1000) to = t->stk + 0x1000;
        if (VirtualAlloc((void*)to, t->stklim - to, MEM_COMMIT, PAGE_READWRITE)) { t->stklim = to; TEB64(t, 0x10, u64) = to; return 1; }
    }
    if (c->code == 0xC0000005u && !(u32)(c->info[1] >> 32) && a >= t->stk && a < t->stk + 0x1000) c->code = 0xC00000FDu;
    return 0;
}
/* REX64_PROF=1: every 10 seconds the trace names the 30 functions whose calls took most of the time since then */
static struct PROF { u32 n, sum, max; } *prof;                  /* one for each function; time in 1024 counts of the processor's clock */
static u32 clock10(void) { u32 a, d; __asm__ __volatile__("rdtsc" : "=a"(a), "=d"(d)); return a >> 10 | d << 22; }
/* the interpreter asks before it goes on in memory it has not seen: may it run?  (The processor does that by itself, r64sys.c) */
volatile u32 r64_xgen = 1; int r64_nx; u32 r64_seed;
int r64_canrun(u32 at, u32 *lo, u32 *n) { MEMORY_BASIC_INFORMATION m; if (r64_ver() >> 31) { *lo = 0; *n = ~0u; return 1; } if (!VirtualQuery((void*)at, &m, sizeof m) || m.State != MEM_COMMIT || (!(m.Protect & 0xF0) && !shr_runs(at))) return 0; *lo = (u32)m.BaseAddress; *n = m.RegionSize; return 1; }        /* (Windows 9x does not keep the difference) */
static void run(THR *t, u64 *ret)
{
    CPU *c = t->c; u32 n; API *a;
    for (;;) {
        switch (r64_direct ? drv_run(c) : cpu_run(c)) {
        case EV_CALL:
            n = (u32)c->r[RAX];
            if (n == N_RETURN) { *ret = c->r[R10]; return; }
            if (n >= (u32)r64_napi) { trace("call number %x at %I?", n, c->rip); raise64(c, 0xC000001C, 0, 0, 0, 0); break; }
            a = &r64_api[n]; t->api = a; t->calls++;
            { u32 t0 = prof ? clock10() : 0, was = 0, e0 = 0; u64 h0 = c->r[RCX]; int strict = r64_mit_on >> 3 & 1;
            if ((r64_mit_on || *r64_alone) && mit_call(c, a)) goto done;
            if (il_low() && il_before(c, a, &was)) goto done;
            if (strict) { e0 = TEB64(t, 0x68, u32); TEB64(t, 0x68, u32) = 0; }
            if (a->sys) { if (r64_trace > 1) trace("%s(%I, %I, %I, %I)", a->name, c->r[RCX], c->r[RDX], c->r[R8], c->r[R9]); a->sys(c); if (r64_trace > 2) trace("  = %I", c->r[RAX]); }
            else generic(c, a);
            if (was) il_after(c, a, was);
            if (strict) { if (!TEB64(t, 0x68, u32)) TEB64(t, 0x68, u32) = e0; else mit_after(c, a, h0); }
        done:;
            if (prof) { u32 d = clock10() - t0; prof[n].n++; prof[n].sum += d; if (d > prof[n].max) prof[n].max = d; } }
            break;
        case EV_FAULT:
            if (fault(t, c)) break;
            if (r64_host && (c->code == 0xC0000096u || (c->code == 0xC0000005u && c->info[1] == ~0ull)) && priv_fast(c)) break;
            if (c->code == 0x80000003u && r64_trace) { static const char *const rn[] = { "RAX", "RCX", "RDX", "RBX", "RSP", "RBP", "RSI", "RDI", "R8", "R9", "R10", "R11", "R12", "R13", "R14", "R15" }; int i; for (i = 0; i < 16; i++) if (i != 4) {      /* (the reason, in programs of Mozilla) */
                const char *q = (const char*)h32(c->r[i]); u32 k = 0; if ((u32)q < 0x10000 || IsBadReadPtr(q, 4)) continue; while (k < 200 && !IsBadReadPtr(q + k, 1) && q[k] >= 32 && q[k] < 127) k++; if (k > 3 && !q[k]) trace("%s is a text: %s", rn[i], q); } }
            if (!r64_host || c->code != 0xC0000005u || r64_trace > 1) trace("fault %x at %I, %d %I (rsp %I)", c->code, c->rip, (u32)c->info[0], c->info[1], c->r[RSP]);
            if (r64_trace && !r64_host) { trace("  rax %I rbx %I rcx %I rdx %I rsi %I rdi %I rbp %I", c->r[RAX], c->r[RBX], c->r[RCX], c->r[RDX], c->r[RSI], c->r[RDI], c->r[RBP]); trace("  r8 %I r9 %I r10 %I r11 %I r12 %I r13 %I r14 %I r15 %I", c->r[R8], c->r[R9], c->r[R10], c->r[R11], c->r[R12], c->r[R13], c->r[R14], c->r[R15]); }
            if (r64_trace && !r64_host && c->code == 0xC0000005u && c->info[1] != ~0ull) { MEMORY_BASIC_INFORMATION q; u32 h = h32(c->info[1]); if ((c->info[1] >> 32) && h == (u32)c->info[1]) trace("  %I: no window", c->info[1]); else if (h > 0xffff && VirtualQuery((void*)h, &q, sizeof q)) trace("  memory at %x: base %x of %x, %x bytes, state %x protect %x type %x", h, q.BaseAddress, q.AllocationBase, q.RegionSize, q.State, q.Protect, q.Type); }
            if (r64_trace && !r64_host) { MOD *m = mod_byaddr(c->rip); if (m) trace("  in %s + %x", m->name, (u32)(c->rip - m->base)); { u32 i, n = 0, sp = h32(c->r[RSP]); for (i = 0; i < 400 && n < 8 && !IsBadReadPtr((void*)(sp + 8 * i), 8); i++) { u64 v = *(u64*)(sp + 8 * i); if ((m = mod_byaddr(v)) != 0 && v - m->base > 0x1000) { trace("  [%x] %s + %x", 8 * i, m->name, (u32)(v - m->base)); n++; } } } }
            raise64(c, c->code, 0, c->code == 0xC0000005u || c->code == 0xC0000006u ? 2 : c->code == 0x80000003u || c->code == 0xC0000409u ? 1 : 0, c->info[0], c->info[1]);
            break;
        }
    }
}
u64 guest_call(u64 fn, int n, const u64 *a)
{
    THR *t = thr_need(); CPU *c = t->c; u64 rip = c->rip, rsp = c->r[RSP], ret = 0, nv[8]; XMM xs[10]; int i; u32 sp; const API *api = t->api; FRAME f;
    static const u8 nvr[8] = { RBX, RBP, RSI, RDI, R12, R13, R14, R15 };
    for (i = 0; i < 8; i++) nv[i] = c->r[nvr[i]];
    for (i = 0; i < 10; i++) xs[i] = c->x[6 + i];
    sp = ((u32)rsp - 0x20 - 8 * (n < 4 ? 4 : n)) & ~15u;
    for (i = 4; i < n; i++) *(u64*)(sp + 8 * i) = a[i];
    if (n > 0) c->r[RCX] = a[0];
    if (n > 1) c->r[RDX] = a[1];
    if (n > 2) c->r[R8] = a[2];
    if (n > 3) c->r[R9] = a[3];
    sp -= 8; *(u64*)sp = r64_retstub; c->r[RSP] = sp; c->rip = fn; c->rflags = 0x202;
    f.up = t->frame; f.rsp = sp; t->frame = &f; t->depth++;
    __builtin_setjmp(f.jb);
    t = thr_cur(); c = t->c;
    run(t, &ret);
    t->frame = f.up; t->depth--; t->api = api;
    c->rip = rip; c->r[RSP] = rsp;
    for (i = 0; i < 8; i++) c->r[nvr[i]] = nv[i];
    for (i = 0; i < 10; i++) c->x[6 + i] = xs[i];
    return ret;
}
u64 gcall(u64 fn, u64 a, u64 b, u64 c, u64 d) { u64 v[4]; v[0] = a; v[1] = b; v[2] = c; v[3] = d; return guest_call(fn, 4, v); }

/* ---- threads the program makes ---- */
static DWORD WINAPI thr_main(void *p)
{
    THR *t = p; u64 r;
    thr_attach(t); mod_thread(DLL_THREAD_ATTACH);
    r = gcall(t->start, t->param, 0, 0, 0);
    mod_thread(DLL_THREAD_DETACH); thr_free(t); return (u32)r;
}
SYS(CreateThread)
{
    u32 fl = (u32)ARG(c, 4); THR *t; HANDLE h; DWORD id = 0; u32 sz = (u32)ARG(c, 1);
    if (!sz) sz = r64_main ? *(u32*)((u8*)r64_main->host + *(u32*)(r64_main->host + 0x3C) + 24 + 72) : 0;
    t = thr_new(sz); if (!t) { RET(0); TEB64(thr_cur(), 0x68, u32) = ERROR_NOT_ENOUGH_MEMORY; return; }
    t->start = ARG(c, 2); t->param = ARG(c, 3);
    h = CreateThread(0, 0x20000, thr_main, t, fl & CREATE_SUSPENDED, &id);
    if (!h) { lasterr(GetLastError()); RET(0); return; }
    if (ARG(c, 5)) *PA(u32, 5) = id;
    RETS(h);
}
SYS(ExitThread) { THR *t = thr_cur(); u32 code = (u32)ARG(c, 0); mod_thread(DLL_THREAD_DETACH); thr_free(t); ExitThread(code); }
SYS(ExitProcess)
{
    static LONG once; MOD *m; u32 code = (u32)ARG(c, 0);
    if (!InterlockedExchange(&once, 1)) for (m = r64_mods; m; m = m->next) if (m->inited && m->entry && m != r64_main) gcall(m->entry, m->base, DLL_PROCESS_DETACH, 1, 0);
    trace("ExitProcess(%d), %d calls", code, thr_cur()->calls); drv_stats(); mod_gone9(); ExitProcess(code);
}
SYS(RexUnhandled)                                               /* nobody wanted the exception: say it and end */
{
    u32 *r = PA(u32, 0); u8 *x = PA(u8, 1); u64 at = *(u64*)(r + 4); MOD *m = mod_byaddr(at); (void)x;
    if (r[0] == 0xC0000005u) die("Unhandled exception %x at %I (%s + %x): %s %I", r[0], at, m ? m->name : "?", m ? (u32)(at - m->base) : 0, r[8] == 1 ? "writing" : r[8] ? "running" : "reading", *(u64*)(r + 10));
    die("Unhandled exception %x at %I (%s + %x)", r[0], at, m ? m->name : "?", m ? (u32)(at - m->base) : 0);
}

/* ---- the process block and the parameters ---- */
static void ustr(u32 at, const WCHAR *s) { u32 n = wlen(s) * 2; void *p = xalloc(n + 2); xcpy(p, s, n); *(u16*)at = (u16)n; *(u16*)(at + 2) = (u16)(n + 2); *(u64*)(at + 8) = (u32)p; }
static void make_peb(void)
{
    u8 *p = VirtualAlloc(0, 0x3000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE); u32 q; SYSTEM_INFO si; WCHAR dir[MAX_PATH];
    static const u8 rs[] = { 0x49, 0x89, 0xC2, 0x31, 0xC0, 0xCD, 0x2E, 0xCC };        /* mov r10,rax ; xor eax,eax ; int 2Eh */
    if (!p) die("no memory"); r64_peb = (u32)p; q = r64_peb + 0x1000; r64_retstub = r64_peb + 0x2000; xcpy((void*)r64_retstub, rs, sizeof rs);
    GetSystemInfo(&si);
    *(u64*)(p + 0x20) = q; *(u64*)(p + 0x30) = (u32)GetProcessHeap(); *(u32*)(p + 0xB8) = si.dwNumberOfProcessors;
    *(u32*)(p + 0x118) = 10; *(u32*)(p + 0x11C) = 0; *(u16*)(p + 0x120) = 19045; *(u32*)(p + 0x124) = 2; *(u32*)(p + 0x128) = 3; *(u32*)(p + 0x12C) = 10; *(u64*)(p + 0x18) = r64_peb + 0x800;
    *(u32*)(p + 0x800) = 0x58; p[0x804] = 1;                     /* PEB_LDR_DATA */
    *(u32*)q = 0x400; *(u32*)(q + 4) = 0x400; *(u32*)(q + 8) = 1;
    *(u64*)(q + 0x20) = (s64)(s32)GetStdHandle(STD_INPUT_HANDLE); *(u64*)(q + 0x28) = (s64)(s32)GetStdHandle(STD_OUTPUT_HANDLE); *(u64*)(q + 0x30) = (s64)(s32)GetStdHandle(STD_ERROR_HANDLE);
    dir[0] = 0; GetCurrentDirectoryW(MAX_PATH - 2, dir); if (dir[0] && dir[wlen(dir) - 1] != '\\') wcat(dir, L"\\");
    ustr(q + 0x38, dir); ustr(q + 0x50, L""); ustr(q + 0x60, prog_path); ustr(q + 0x70, prog_cmd); ustr(q + 0xB0, prog_path);
    *(u64*)(q + 0x80) = (u32)env_block();
}
SYS(GetCommandLineW) { RET((u32)prog_cmd); }
SYS(GetCommandLineA)
{
    static char *a; if (!a) { int n = WideCharToMultiByte(CP_ACP, 0, prog_cmd, -1, 0, 0, 0, 0); char *p = xalloc(n + 1); WideCharToMultiByte(CP_ACP, 0, prog_cmd, -1, p, n, 0, 0); a = p; }
    RET((u32)a);
}

/* REX64_WATCH=1: every 10 seconds the trace says what each thread is doing (for programs that hang) */
static DWORD WINAPI watch(void *p)
{
    THR *t; (void)p;
    for (;;) { Sleep(10000); EnterCriticalSection(&r64_cs); for (t = r64_thrs; t; t = t->next) { u32 *sp = (u32*)(u32)t->c->r[RSP], i, n = 0; char b[400]; int k = 0; b[0] = 0; for (i = 0; i < 1500 && n < 14 && (u32)(sp + i) < t->stktop; i += 2) { MOD *m = sp[i + 1] ? 0 : mod_byaddr(sp[i]); if (m && sp[i] - (u32)m->base > 0x1000 && sp[i] > 0x10000) { k += fmt(b + k, sizeof b - k, " %s+%x", m->name, sp[i] - (u32)m->base); n++; } } trace("WATCH thread %x: %d calls, in %s(%I, %I, %I), depth %d:%s", t->tid, t->calls, t->api ? t->api->name : "-", t->c->r[RCX], t->c->r[RDX], t->c->r[R8], t->depth, b); } LeaveCriticalSection(&r64_cs); }
}
static DWORD WINAPI prof_say(void *p)
{
    u32 t0 = clock10(), k, i, j, b; (void)p;
    for (;;) {
        Sleep(10000); k = (clock10() - t0) / 10000; t0 = clock10(); if (!k) k = 1;                   /* counts in a millisecond, about */
        trace("the last 10 seconds: calls, ms in all (waiting too), longest ms");
        for (j = 0; j < 30; j++) { for (b = 0, i = 1; i < (u32)r64_napi; i++) if (prof[i].sum > prof[b].sum) b = i; if (!prof[b].n) break; trace("  %s: %d, %d, %d", r64_api[b].name, prof[b].n, prof[b].sum / k, prof[b].max / k); prof[b].n = prof[b].sum = prof[b].max = 0; }
        xset(prof, 0, r64_napi * sizeof *prof);
        { HANDLE (WINAPI *op)(DWORD, BOOL, DWORD) = (void*)k32("OpenThread"); THR *t; EnterCriticalSection(&r64_cs);         /* (Windows 2000) */
          for (t = r64_thrs; t && op; t = t->next) { HANDLE h = op(0x40, 0, t->tid); FILETIME x, y, kt, ut; if (!h) continue; if (GetThreadTimes(h, &x, &y, &kt, &ut)) trace("  thread %x: priority %d, %d ms in Windows, %d ms in programs", t->tid, GetThreadPriority(h), kt.dwLowDateTime / 10000, ut.dwLowDateTime / 10000); CloseHandle(h); }
          LeaveCriticalSection(&r64_cs); }
    }
}
static int cpu_id(void) { u32 a = 0; __asm__ __volatile__("pushfl\n pushfl\n xorl $0x200000,(%%esp)\n popfl\n pushfl\n popl %0\n xorl (%%esp),%0\n popfl" : "=r"(a)); return a >> 21 & 1; }
/* a fault in 32-bit code (Windows', RetroExtender's or this program's own) that nobody handles: the trace says where */
static LONG WINAPI last_chance(EXCEPTION_POINTERS *e)
{
    CONTEXT *c = e->ContextRecord; EXCEPTION_RECORD *r = e->ExceptionRecord; u32 *sp = (u32*)c->Esp, i, k = 0; char nm[MAX_PATH]; MEMORY_BASIC_INFORMATION m; static LONG times;
    if (r->ExceptionCode < 0x80000000u || r->ExceptionCode == 0xC0000139u || r->ExceptionCode == 0xC0000135u || InterlockedIncrement(&times) > 6) return EXCEPTION_CONTINUE_SEARCH;
    trace("32-bit fault (often handled by who caused it) %x at %x (%x %x) eax %x ebx %x ecx %x edx %x esi %x edi %x ebp %x esp %x", r->ExceptionCode, c->Eip, (u32)r->ExceptionInformation[0], (u32)r->ExceptionInformation[1], c->Eax, c->Ebx, c->Ecx, c->Edx, c->Esi, c->Edi, c->Ebp, c->Esp);
    if (VirtualQuery((void*)c->Eip, &m, sizeof m) && m.AllocationBase && GetModuleFileNameA(m.AllocationBase, nm, MAX_PATH)) trace("  in %s + %x", nm, c->Eip - (u32)m.AllocationBase);
    if (r->ExceptionCode == 0xC0000005u && r->NumberParameters > 1 && VirtualQuery((void*)r->ExceptionInformation[1], &m, sizeof m)) { MEMORYSTATUS ms; ms.dwLength = sizeof ms; GlobalMemoryStatus(&ms); trace("  there: piece %x + %x of %x, state %x, protection %x (%x at first), kind %x, driver's mark %d; %d MB may still be committed", m.BaseAddress, m.RegionSize, m.AllocationBase, m.State, m.Protect, m.AllocationProtect, m.Type, drv_marked((u32)r->ExceptionInformation[1]), ms.dwAvailPageFile >> 20); }
    for (i = 0; i < 1500 && k < 40 && !IsBadReadPtr(sp + i, 4); i++) if (sp[i] > 0x10000 && VirtualQuery((void*)sp[i], &m, sizeof m) && m.Type == 0x1000000 && (m.Protect & 0xF0) && GetModuleFileNameA(m.AllocationBase, nm, MAX_PATH)) { trace("  [%x] %s + %x", i * 4, nm, sp[i] - (u32)m.AllocationBase); k++; }
    return EXCEPTION_CONTINUE_SEARCH;
}
/* a fault of REX64.EXE's own code that nobody handles: a box that says so, not Windows' "has generated errors" */
static LPTOP_LEVEL_EXCEPTION_FILTER before;
static LONG WINAPI own_fault(EXCEPTION_POINTERS *e)
{
    CONTEXT *c = e->ContextRecord; EXCEPTION_RECORD *r = e->ExceptionRecord; u32 me = (u32)GetModuleHandleA(0); LONG v = before && before != own_fault ? before(e) : EXCEPTION_CONTINUE_SEARCH; char nm[MAX_PATH]; static LONG once;
    if (v == EXCEPTION_CONTINUE_EXECUTION || c->Eip < me || c->Eip >= me + *(u32*)(me + *(u32*)(me + 0x3C) + 0x50) || InterlockedIncrement(&once) > 1) return v;
    GetModuleFileNameA(0, nm, MAX_PATH);
    die("A fault in RetroExtender itself, not in the program: %x at %s + %x, address %x. To tell us what happened, start the program again from a command prompt after SET REX64_TRACE=C:\\REX64.TXT and send that file.", r->ExceptionCode, nm, c->Eip - me, r->NumberParameters > 1 ? (u32)r->ExceptionInformation[1] : 0); return v;
}
/* ---- command line: REX64 [/T] [/I] PROGRAM.EXE arguments... ---- */
/* The look: a program that asks for the Common Controls of version 6 in its manifest gets USER32's controls drawn by them (Windows XP and
   later; before, there is no CreateActCtx).  Windows reads the manifest of the program it starts, and that is REX64. */
static void look(void)
{
    static const char want[] = "Microsoft.Windows.Common-Controls"; HANDLE (WINAPI *mk)(const ACTCTXW*) = (void*)k32("CreateActCtxW"); BOOL (WINAPI *on)(HANDLE, ULONG_PTR*) = (void*)k32("ActivateActCtx");
    HANDLE f, m, a; const u8 *b, *q, *e; DWORD n, pe, i; int hit = 0; ULONG_PTR ck; ACTCTXW x; WCHAR me[MAX_PATH];
    if ((f = CreateFileW(prog_path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, 0, OPEN_EXISTING, 0, 0)) == INVALID_HANDLE_VALUE) return;
    n = GetFileSize(f, 0); m = CreateFileMappingW(f, 0, PAGE_READONLY, 0, 0, 0); CloseHandle(f); if (!m) return;
    b = MapViewOfFile(m, FILE_MAP_READ, 0, 0, 0); CloseHandle(m); if (!b) return;
    if (n > 0x400 && *(u16*)b == 0x5A4D && (pe = *(u32*)(b + 0x3C)) < n - 0x200) {
        const u8 *s = b + pe + 24 + *(u16*)(b + pe + 20);
        for (i = 0; i < *(u16*)(b + pe + 6) && s + 40 <= b + n && !hit; i++, s += 40) if (*(u32*)s == 0x7273722E) {      /* .rsrc */
            u32 o = *(u32*)(s + 20), z = *(u32*)(s + 16); if (o >= n || z > n - o || z < sizeof want) break;
            { HMODULE sh = GetModuleHandleA("REXSHIM.DLL"); void (WINAPI *tell)(const char*, DWORD) = sh ? (void*)GetProcAddress(sh, "RexProgramResources") : 0; if (tell) tell((const char*)b + o, z); }      /* REXSHIM's repairs for programs with Common Controls 6 */
            for (q = b + o, e = q + z - sizeof want; q < e && !hit; q++) if (*q == 'M') { for (i = 1; want[i] && q[i] == (u8)want[i]; i++) ; hit = !want[i]; }
            break;
        }
    }
    UnmapViewOfFile(b); if (!hit || !mk || !on) return;
    GetModuleFileNameW(0, me, MAX_PATH); xset(&x, 0, sizeof x); x.cbSize = sizeof x; x.dwFlags = ACTCTX_FLAG_RESOURCE_NAME_VALID; x.lpSource = me; x.lpResourceName = (LPCWSTR)64;
    a = mk(&x); if (a == INVALID_HANDLE_VALUE || !on(a, &ck)) trace("no Common Controls 6 (error %d)", GetLastError()); else trace("Common Controls 6");
}

#include "rexwide9.h"
HMODULE r64_uni;                                                /* REXUNI.DLL on Windows 9x */
static int opt_list; int look_list(const WCHAR *path);
static int cpu_586(void)                                        /* CPUID, a coprocessor and CMPXCHG8B: this program's own code needs them */
{
    u32 a, b, d; __asm__ __volatile__("pushfl; popl %0; movl %0,%1; xorl $0x200000,%0; pushl %0; popfl; pushfl; popl %0; pushl %1; popfl" : "=&r"(a), "=&r"(b)); if (!((a ^ b) & 0x200000)) return 0;
    __asm__ __volatile__("cpuid" : "=a"(a) : "0"(0) : "ebx", "ecx", "edx"); if (!a) return 0; __asm__ __volatile__("cpuid" : "=d"(d), "=a"(a) : "1"(1) : "ebx", "ecx"); return (d & 0x101) == 0x101;
}
void hnd_mark(int started);
void __cdecl r64_start(void)
{
    const WCHAR *p = GetCommandLineW(); WCHAR *q; int err = 0, i; u32 pe; THR *t; u64 r; char v[MAX_PATH]; const u8 *h;
    if (!cpu_586()) { MessageBoxA(0, "This is a 64-bit program (x64). To run it, RetroExtender needs a Pentium or a newer processor with a coprocessor; this computer has an older one.", "RetroExtender - x64 programs", MB_ICONERROR); ExitProcess(1); }
    InitializeCriticalSection(&r64_cs); tls_thr = TlsAlloc(); wa_start(); big_start();
    GetModuleFileNameA(0, r64_dir, MAX_PATH); for (i = xlen(r64_dir); i && r64_dir[i - 1] != '\\'; i--) ; r64_dir[i] = 0;
    /* RetroExtender's other files: in the folder above (REX64\ is a folder of it), or here */
    { char k[MAX_PATH]; lstrcpyA(r64_rex, r64_dir); fmt(k, MAX_PATH, "%sREXSHIM.DLL", r64_dir); if (GetFileAttributesA(k) == 0xffffffff && i > 1) { for (i--; i && r64_rex[i - 1] != '\\'; i--) ; r64_rex[i] = 0; } }
    /* Windows 95 / 98 / ME: the W functions of KERNEL32, USER32 ... are empty there: REXUNI's, for this program as well (before the first of them is called) */
    if (r64_ver() & 0x80000000u) { char k[MAX_PATH]; HMODULE u; fmt(k, MAX_PATH, "%sREXUNI.DLL", r64_rex); u = LoadLibraryA(k); if (!u) { MessageBoxA(0, "REXUNI.DLL is not in RetroExtender's folder. Install RetroExtender again.", "RetroExtender - x64 programs", MB_ICONERROR); ExitProcess(1); } rexw9_bind(GetModuleHandleA(0)); r64_uni = u; }
    if (*p == '"') { for (p++; *p && *p != '"'; p++) ; if (*p) p++; } else while (*p && *p != ' ' && *p != '\t') p++;
    if (GetEnvironmentVariableA("REX64_TRACE", v, MAX_PATH)) {
        tr_file = CreateFileA(v, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_ALWAYS, 0, 0); if (tr_file != INVALID_HANDLE_VALUE) { SetFilePointer(tr_file, 0, 0, FILE_END); r64_trace = 1; if (GetEnvironmentVariableA("REX64_LEVEL", v, 20)) r64_trace = v[0] - '0'; }
    }
    for (;;) {
        while (*p == ' ' || *p == '\t') p++;
        if (*p != '/') break;
        if ((p[1] | 32) == 'i') opt_flat = 1;                   /* the interpreter, also where the processor has long mode */
        else if ((p[1] | 32) == 's') ExitProcess(cpu_id() && long_mode() ? drv_service(1) ? 0 : 2 : 1);     /* /SETUP: 0 programs run on the processor, 1 it has no long mode, 2 no driver */
        else if ((p[1] | 32) == 'u') ExitProcess(!drv_service(2));                                          /* /UNSETUP */
        else if ((p[1] | 32) == 'l') opt_list = 1;              /* the list of what it imports (r64look.c) */
        while (*p && *p != ' ') p++;
    }
    if (!*p) die("usage: REX64 [/I] PROGRAM.EXE [arguments] - runs an x64 program on 32-bit Windows; REX64 /L PROGRAM.EXE - lists what it imports");
    prog_cmd = p; q = prog_path;
    if (*p == '"') { for (p++; *p && *p != '"' && q < prog_path + MAX_PATH - 5; ) *q++ = *p++; } else while (*p && *p != ' ' && *p != '\t' && q < prog_path + MAX_PATH - 5) *q++ = *p++;
    *q = 0;
    { WCHAR full[MAX_PATH], *fp; DWORD n = SearchPathW(0, prog_path, L".exe", MAX_PATH, full, &fp); if (n && n < MAX_PATH) { full[n] = 0; xcpy(prog_path, full, 2 * n + 2); } }
    if (GetFileAttributesW(prog_path) == 0xffffffff) { w2a(v, prog_path, MAX_PATH); die("%s: the program was not found", v); }
    if (!cpu_id()) die("this processor has no CPUID instruction (a Pentium or later is needed)");
    /* RetroExtender itself for the 32-bit side: REXCORE replaces this program's own GetProcAddress, so everything the 64-bit
       DLLs ask for comes from REXSHIM / REXUNI where this Windows has it not, or not right */
    hnd_mark(0);
    /* (REXSHIM first: REXCORE asks for it by its name alone, which Windows finds only when it is loaded already or beside this
       program - seen on NT 3.1: without it Notepad++ x64 had no tabs) */
    { char k[MAX_PATH]; fmt(k, MAX_PATH, "%sREXSHIM.DLL", r64_rex); for (i = 0; i < 6 && !LoadLibraryA(k); i++) { trace("REXSHIM.DLL is not loaded (error %d)", GetLastError()); r64_fresh(k); Sleep(50 << i); } if (i == 6) trace("no REXSHIM.DLL"); }       /* (NT 3.1, about one start of 15 directly after its files were copied: error 998.  The driver showed what it is: an image made from the disk before the cache was written) */
    { char k[MAX_PATH]; fmt(k, MAX_PATH, "%sREXCORE.DLL", r64_rex); if (!LoadLibraryA(k)) trace("no REXCORE.DLL (error %d)", GetLastError()); }
    if (opt_list) ExitProcess(look_list(prog_path));
    if (!GetEnvironmentVariableA("GALLIUM_DRIVER", v, 4) && GetLastError() == ERROR_ENVVAR_NOT_FOUND) SetEnvironmentVariableA("GALLIUM_DRIVER", "llvmpipe");       /* SYSTEM64\\OPENGL32.DLL: the driver of Mesa that needs no graphics card */
    if (!opt_flat) drv_start(); if (!r64_direct) r64_nx = !(r64_ver() >> 31);        /* (the interpreter looks itself) */ mit_start();
    make_peb(); if (r64_trace) { void *(WINAPI *ve)(ULONG, LONG (WINAPI*)(EXCEPTION_POINTERS*)) = (void*)k32("AddVectoredExceptionHandler"); if (ve && r64_direct) ve(1, last_chance); else SetUnhandledExceptionFilter(last_chance); }
    before = SetUnhandledExceptionFilter(own_fault); { char v[4]; if (r64_trace && GetEnvironmentVariableA("REX64_FALL", v, 4)) *(volatile u32*)4 = 1; }        /* (to see the box) */
    t = thr_new(0x100000); if (!t) die("no memory for the first thread"); thr_attach(t);
    shr_take();
    if (!mod_load(L"NTDLL.DLL", 0, &err)) die("SYSTEM64\\NTDLL.DLL cannot be loaded (error %d)", err);
    { u64 b = mod_proc(mod_find("NTDLL.DLL"), "RexBuild", 0, 0); if (!b || *(u32*)h32(b) != r64_build) die("SYSTEM64 belongs to another version of REX64.EXE"); }
    r64_main = 0; look();
    { MOD *m = mod_load(prog_path, 0, &err); if (!m) { if (ldr_why[0]) die("The program cannot be started: %s", ldr_why); die("%S cannot be loaded (error %d)", prog_path, err); } r64_main = m; }
    h = (const u8*)r64_main->host; pe = *(u32*)(h + 0x3C); *(u64*)(r64_peb + 0x10) = r64_main->base; *(u32*)(r64_peb + 0x128) = *(u16*)(h + pe + 24 + 68);
    { char w[8]; if (GetEnvironmentVariableA("PROCESSOR_ARCHITECTURE", w, 8)) SetEnvironmentVariableA("PROCESSOR_ARCHITECTURE", "AMD64"); }      /* (Python's platform.machine(), installers) */
    peb_modules();
    /* NT 3.1 asks before a program loads a driver (REXSHIM): it shall name the program, not REX64.EXE */
    if ((r64_ver() & 0xff) < 5) { extern HMODULE r64_shim(void); HMODULE sh = r64_shim(); void (WINAPI *sp)(const char*) = sh ? (void*)GetProcAddress(sh, "RexSetProgram") : 0; char pa[MAX_PATH]; if (sp) { u32 z; w2a(pa, prog_path, MAX_PATH); z = xlen(pa); sp(z > 13 && !xicmp(pa + z - 13, "\\REX64DRV.EXE") ? 0 : pa); } }
    { char v[64], a[1024]; u32 k = GetEnvironmentVariableA("REX64_ONLY", v, 64), n = wlen(prog_cmd), i, j; if (r64_trace && k && k < 64) {       /* all calls of the one process whose command line ends with this */
        i = n > 1000 ? n - 1000 : 0; for (j = 0; prog_cmd[i]; i++) a[j++] = (char)prog_cmd[i]; while (j && a[j - 1] == ' ') j--; a[j] = 0; r64_trace = j >= k && !xicmp(a + j - k, v) ? 3 : 1; } }
    trace("command line: %S", prog_cmd); trace("start %S at %I, entry %I", prog_path, r64_main->base, r64_main->entry);
    if (!r64_main->entry) die("the program has no entry point");
    { char w[4]; DWORD id; if (r64_trace && GetEnvironmentVariableA("REX64_WATCH", w, 4)) CreateThread(0, 0x20000, watch, 0, 0, &id); }
    { char w[4]; DWORD id; if (r64_trace && GetEnvironmentVariableA("REX64_PROF", w, 4) && (prof = VirtualAlloc(0, r64_napi * sizeof *prof, MEM_COMMIT, PAGE_READWRITE)) != 0) CreateThread(0, 0x20000, prof_say, 0, 0, &id); }
    mod_thread(DLL_PROCESS_ATTACH); hnd_mark(1);
    r = gcall(r64_main->entry, r64_peb, 0, 0, 0);
    c_exit: { CPU *c = t->c; c->r[RCX] = r; sys_ExitProcess(c); goto c_exit; }
}
