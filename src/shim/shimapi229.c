/*
 * shimapi229.c - RetroExtender shim, batch 229: vectored exception handlers, and what NTDLL has had since
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   kernel32  AddVectoredExceptionHandler RemoveVectoredExceptionHandler       (Windows XP)
 *             AddVectoredContinueHandler RemoveVectoredContinueHandler         (Windows Vista)
 *             InterlockedPushListSList(Ex) InterlockedCompareExchange64 DebugBreakProcess
 *             GetThreadErrorMode SetThreadErrorMode CheckElevationEnabled IsProcessCritical
 *             SetFileApisToANSI SetFileApisToOEM Get/SetProcessWorkingSetSizeEx
 *             GetSystemFileCacheSize SetSystemFileCacheSize GetCompressedFileSizeA
 *             GetFirmwareEnvironmentVariableA/W
 *   ntdll     the same handlers as Rtl..., NtQueueApcThread(Ex, Ex2), RtlInterlockedPushListSList(Ex)
 *             RtlHashUnicodeString RtlGet/SetThreadErrorMode RtlRestoreLastWin32Error
 *             RtlSetLastWin32ErrorAndNtStatusFromNtStatus RtlExitUserThread RtlExitUserProcess
 *             LdrLockLoaderLock LdrUnlockLoaderLock NtAreMappedFilesTheSame NtFlushBuffersFileEx
 *             NtNotifyChangeMultipleKeys NtClearEvent NtCreateThreadEx CsrGetProcessId
 *             DbgUiGetThreadDebugObject DbgUiSetThreadDebugObject   (RtlGetUnloadEventTrace(Ex): shimapi195.c)
 *             RtlIpv4AddressToString(Ex)A/W RtlIpv4StringToAddress(Ex)A/W
 *             RtlDosPathNameToRelativeNtPathName_U(_WithStatus) RtlReleaseRelativeName
 *
 * Vectored handlers were taken and never called here before.  They are asked
 * before every frame of the program: Go's and Rust's runtimes, emulators and
 * garbage collectors that catch their own page faults, crash reporters.  The
 * place is the same from Windows NT 3.1 to 2000: NTDLL's KiUserException-
 * Dispatcher, where every exception enters a process, begins with
 *     mov ecx,[esp+4] / mov ebx,[esp] / push ecx / push ebx / call <RtlDispatchException>
 * (read from the NTDLL.DLL of 3.1 and 3.51).  In this process's own copy of that
 * page the call goes to dispatch229(), which asks the vectored handlers and then
 * the function that was called before.  The file on the disk is not touched, and a
 * system that begins otherwise is left alone: the functions then say so.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
void rexsh_fls_thread(void);                             /* shimapi208.c */
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif
#define K229(P, n) P f = (P)rexl_proc("KERNEL32.DLL", n)
#define N229(P, n) P f = (P)rexl_proc("NTDLL.DLL", n)
#define ST_PARAM  ((LONG)0xC000000DL)
#define ST_NOTIMP ((LONG)0xC0000002L)
#define ST_HANDLE ((LONG)0xC0000008L)
typedef struct { USHORT n, max; WCHAR *s; } US229;
static BOOL no229(DWORD e) { SetLastError(e); return FALSE; }
static int nine229(void) { return (GetVersion() & 0x80000000UL) != 0; }
DWORD WINAPI rex_RtlNtStatusToDosError(LONG st);                                      /* shimapi11.c */
static BOOL st229(LONG st) { return st >= 0 ? TRUE : no229(rex_RtlNtStatusToDosError(st)); }

/* ==== vectored handlers ==================================================== */
typedef LONG (CALLBACK *VH229)(EXCEPTION_POINTERS *);
typedef struct V229 { struct V229 *next, *prev; int refs, gone; VH229 fn; } V229;
static V229 g_v229[2];                                                                /* [0] exceptions, [1] going on after one: rings */
static CRITICAL_SECTION g_cs229; static LONG g_i229; static int g_on229;               /* 1: the dispatcher asks us, -1: it cannot be made to */
static void lock229(void)
{
    rexl_cs_once(&g_i229, &g_cs229); EnterCriticalSection(&g_cs229);
    if (!g_v229[0].next) { g_v229[0].next = g_v229[0].prev = &g_v229[0]; g_v229[1].next = g_v229[1].prev = &g_v229[1]; }
}
#define unlock229() LeaveCriticalSection(&g_cs229)
/* the handlers in their order.  They run outside the lock: one may add or remove another, or never come back */
static int ask229(int which, EXCEPTION_POINTERS *p)
{
    V229 *v, *n; LONG r = 0;
    lock229();
    v = g_v229[which].next; if (v != &g_v229[which]) v->refs++;
    unlock229();
    while (v != &g_v229[which]) {
        r = v->gone ? 0 : v->fn(p);
        lock229();
        for (n = v->next; n != &g_v229[which] && n->gone; n = n->next) ;
        if (n != &g_v229[which]) n->refs++;
        if (!--v->refs) { v->prev->next = v->next; v->next->prev = v->prev; HeapFree(GetProcessHeap(), 0, v); }
        if (r == EXCEPTION_CONTINUE_EXECUTION && n != &g_v229[which] && !--n->refs) { n->prev->next = n->next; n->next->prev = n->prev; HeapFree(GetProcessHeap(), 0, n); }
        unlock229();
        if (r == EXCEPTION_CONTINUE_EXECUTION) return 1;
        v = n;
    }
    return 0;
}
#if !defined(_WIN64)
typedef BYTE (WINAPI *DP229)(EXCEPTION_RECORD *, CONTEXT *); static DP229 g_dp229;
/* The XMM registers of the program: a later Windows puts them into the CONTEXT
 * and gives them back when a handler says "go on"; that of NT 3.x and 4.0 has no
 * room for them, so a program went on with whatever the handler had left there
 * (POLLT on NT 3.1 with WINSIMD: 261 of 261 times).  A Java machine stops its
 * threads with such faults, garbage collectors and emulators work with them.
 * They are kept here around the search for a handler. */
#if defined(__WATCOMC__)
static void xsave229(void *p);
#pragma aux xsave229 = 0x0F 0x11 0x00 0x0F 0x11 0x48 0x10 0x0F 0x11 0x50 0x20 0x0F 0x11 0x58 0x30 0x0F 0x11 0x60 0x40 0x0F 0x11 0x68 0x50 0x0F 0x11 0x70 0x60 0x0F 0x11 0x78 0x70 0x0F 0xAE 0x98 0x80 0x00 0x00 0x00 parm [eax] modify exact [];
static void xload229(const void *p);
#pragma aux xload229 = 0x0F 0x10 0x00 0x0F 0x10 0x48 0x10 0x0F 0x10 0x50 0x20 0x0F 0x10 0x58 0x30 0x0F 0x10 0x60 0x40 0x0F 0x10 0x68 0x50 0x0F 0x10 0x70 0x60 0x0F 0x10 0x78 0x70 0x0F 0xAE 0x90 0x80 0x00 0x00 0x00 parm [eax] modify exact [];
static DWORD cpu229(void);                                                            /* CPUID 1, EDX; 0 without the instruction */
#pragma aux cpu229 = "pushfd" "pop eax" "mov ecx,eax" "xor eax,200000h" "push eax" "popfd" "pushfd" "pop eax" "xor eax,ecx" "test eax,200000h" "mov edx,0" "jz none" "mov eax,1" "cpuid" "none:" value [edx] modify exact [eax ebx ecx edx];
#else
#define xsave229(p) __asm__ __volatile__ ("movups %%xmm0,(%0)\n movups %%xmm1,16(%0)\n movups %%xmm2,32(%0)\n movups %%xmm3,48(%0)\n movups %%xmm4,64(%0)\n movups %%xmm5,80(%0)\n movups %%xmm6,96(%0)\n movups %%xmm7,112(%0)\n stmxcsr 128(%0)" : : "r"(p) : "memory")
#define xload229(p) __asm__ __volatile__ ("movups (%0),%%xmm0\n movups 16(%0),%%xmm1\n movups 32(%0),%%xmm2\n movups 48(%0),%%xmm3\n movups 64(%0),%%xmm4\n movups 80(%0),%%xmm5\n movups 96(%0),%%xmm6\n movups 112(%0),%%xmm7\n ldmxcsr 128(%0)" : : "r"(p) : "memory")
static DWORD cpu229(void) { DWORD a = 1, b, c, d; __asm__ __volatile__ ("cpuid" : "+a"(a), "=b"(b), "=c"(c), "=d"(d)); return d; }
#endif
typedef BYTE (WINAPI *RD229)(void);
static int g_xmm229;                                                                  /* 1: there are such registers and the system keeps them; -1: not known yet */
static BYTE rest229(EXCEPTION_RECORD *r, CONTEXT *c);
#if defined(__WATCOMC__)
/* A function of its own, left before the exception is handed on: after a caught exception Open Watcom's runtime keeps a function in its _try
 * block until it returns.  When this was a part of dispatch229, it caught the exception it was just handing to NTDLL as well, and again, until
 * the stack was used up: on NT 3.x and 4.0 without WINSIMD every exception, also one that is handled, ended the process (seen on NT 3.51). */
static int xprobe229(BYTE *p) { int ok = 0; _try { xsave229(p); ok = 1; } _except (EXCEPTION_EXECUTE_HANDLER) { ok = 0; } return ok; }
#endif
static BYTE WINAPI dispatch229(EXCEPTION_RECORD *r, CONTEXT *c)
{
    BYTE x[132], ok; BYTE *p = x;
    if (g_xmm229 < 0) {                                                               /* the first exception: does an instruction of theirs run?  (WINSIMD says so in CR4 on NT 3.x) */
#if defined(__WATCOMC__)
        int (*volatile probe)(BYTE *) = xprobe229; g_xmm229 = 0; g_xmm229 = probe(p);  /* (by a pointer: it must not become part of this function) */
#else
        g_xmm229 = 0;
#endif
    } else if (g_xmm229) xsave229(p);
    ok = rest229(r, c);
    if (ok && g_xmm229 > 0) xload229(p);
    return ok;
}
#if defined(_M_IX86) || defined(__i386__)
static int traced229(void) { static int on; char v[4]; if (!on) on = GetEnvironmentVariableA("REX_TRACE", v, sizeof v) ? 1 : -1; return on > 0; }
static int mod229(DWORD a, char *o, DWORD *off)                                       /* "AWT.DLL" and the place in it */
{
    MEMORY_BASIC_INFORMATION m; char f[MAX_PATH]; const char *q; const BYTE *b = (const BYTE *)(ULONG_PTR)a;
    if (a < 0x10000 || !VirtualQuery((LPCVOID)(ULONG_PTR)a, &m, sizeof m) || m.State != MEM_COMMIT || !m.AllocationBase || a - (DWORD)(ULONG_PTR)m.BaseAddress < 7 || (m.Protect & (PAGE_NOACCESS | PAGE_GUARD))) return 0;
    if (b[-5] != 0xE8 && !(b[-2] == 0xFF && (b[-1] & 0x38) == 0x10) && !(b[-3] == 0xFF && (b[-2] & 0x38) == 0x10) && !(b[-6] == 0xFF && (b[-5] & 0x38) == 0x10)) return 0;      /* (no call before it) */
    if (!GetModuleFileNameA((HMODULE)m.AllocationBase, f, sizeof f)) return 0;
    for (q = f + lstrlenA(f); q > f && q[-1] != '\\'; q--) ;
    if (lstrlenA(q) > 40) return 0;
    lstrcpyA(o, q); *off = a - (DWORD)(ULONG_PTR)m.AllocationBase;
    return 1;
}
/* a C++ exception: its type, and who was on the way to it (REX_TRACE only) */
static void cxx229(const EXCEPTION_RECORD *r, const CONTEXT *c)
{
    char b[500], m[60]; const DWORD *t, *a, *s; const char *nm = "?"; DWORD off; int k = 0, i;
    int cxx = r->ExceptionCode == 0xE06D7363UL && r->NumberParameters >= 3;
    if (!traced229() || (!cxx && (r->ExceptionCode != 0xC0000005UL || r->NumberParameters < 2 || r->ExceptionInformation[1] >= 0x10000UL))) return;
    t = cxx ? (const DWORD *)(ULONG_PTR)r->ExceptionInformation[2] : NULL;           /* (and of a null pointer: who called) */
    if (t && !IsBadReadPtr(t, 16) && (a = (const DWORD *)(ULONG_PTR)t[3]) != NULL && !IsBadReadPtr(a, 8) && !IsBadReadPtr((LPCVOID)(ULONG_PTR)a[1], 8)) {
        const char *d = (const char *)(ULONG_PTR)((const DWORD *)(ULONG_PTR)a[1])[1];
        if (d && !IsBadReadPtr(d, 12) && !IsBadStringPtrA(d + 8, 120)) nm = d + 8;
    }
    if (cxx) wsprintfA(b, "C++ exception %.90s, from", nm); else lstrcpyA(b, "null pointer, called from");
    s = (const DWORD *)(ULONG_PTR)c->Esp;
    for (i = 0; i < 700 && k < 14 && !IsBadReadPtr(s + i, 4); i++) if (mod229(s[i], m, &off) && lstrlenA(b) < 250) { wsprintfA(b + lstrlenA(b), " %s+%lx", m, off); k++; }
    rexsh_trace(b, NULL, 0, 0);
}
#else
static void cxx229(const EXCEPTION_RECORD *r, const CONTEXT *c) { (void)r; (void)c; }
#endif
#if defined(_M_IX86) || defined(__i386__)
/* Windows NT 3.1 writes the addresses of the imported functions into a DLL without looking whether the page may be written; NT 3.5 and later
 * make it writable for that moment.  The DLLs of .NET 5 and later (coreclr.dll loads those with machine code by LoadLibrary) have that table
 * in .text, read only: error 1114, "Failed to initialize assembly ... mscorlib.dll".  Here the page becomes writable and NTDLL goes on.
 * And their first code is a jump to MSCOREE.DLL's _CorDllMain, the older .NET: later Windows does not run it for such a DLL. */
static int iat229(const EXCEPTION_RECORD *r, const CONTEXT *c)
{
    MEMORY_BASIC_INFORMATION m, e; BYTE *b, *q; const IMAGE_NT_HEADERS32 *h; DWORD a, va, old, off; const IMAGE_IMPORT_DESCRIPTOR *d; int i; static int is = -1;
    if (r->ExceptionCode != 0xC0000005UL || r->NumberParameters < 2 || r->ExceptionInformation[0] != 1) return 0;
    if (is < 0) is = LOWORD(GetVersion()) == 0x0A03 && !(GetVersion() & 0x80000000UL);
    a = (DWORD)r->ExceptionInformation[1];
    if (!is || a < 0x10000 || !VirtualQuery((LPCVOID)(ULONG_PTR)c->Eip, &e, sizeof e) || (HMODULE)e.AllocationBase != GetModuleHandleA("NTDLL.DLL")) return 0;
    if (!VirtualQuery((LPCVOID)(ULONG_PTR)a, &m, sizeof m) || m.State != MEM_COMMIT || !m.AllocationBase || (m.Protect != PAGE_READONLY && m.Protect != PAGE_EXECUTE && m.Protect != PAGE_EXECUTE_READ)) return 0;
    b = (BYTE *)m.AllocationBase;
    if (IsBadReadPtr(b, 0x400) || b[0] != 'M' || b[1] != 'Z' || *(DWORD *)(b + 0x3C) > 0x300) return 0;
    h = (const IMAGE_NT_HEADERS32 *)(b + *(DWORD *)(b + 0x3C)); off = a - (DWORD)(ULONG_PTR)b;
    if (h->Signature != IMAGE_NT_SIGNATURE || off >= h->OptionalHeader.SizeOfImage || (va = h->OptionalHeader.DataDirectory[1].VirtualAddress) == 0) return 0;
    for (i = 0, d = (const IMAGE_IMPORT_DESCRIPTOR *)(b + va); i < 300 && !IsBadReadPtr(d, sizeof *d) && d->Name; i++, d++) {
        const DWORD *t = (const DWORD *)(b + d->FirstThunk), *l = d->OriginalFirstThunk ? (const DWORD *)(b + d->OriginalFirstThunk) : t; DWORD n = 0;
        if (off < d->FirstThunk || off - d->FirstThunk > 0x40000) continue;
        while (!IsBadReadPtr(l + n, 4) && l[n]) n++;
        if (off - d->FirstThunk >= n * 4) continue;
        if (!VirtualProtect((LPVOID)t, n * 4, PAGE_EXECUTE_WRITECOPY, &old) && !VirtualProtect((LPVOID)t, n * 4, PAGE_WRITECOPY, &old) && !VirtualProtect((LPVOID)t, n * 4, PAGE_READWRITE, &old)) return 0;
        va = h->OptionalHeader.AddressOfEntryPoint;
        if (h->OptionalHeader.NumberOfRvaAndSizes > 14 && h->OptionalHeader.DataDirectory[14].VirtualAddress && (h->FileHeader.Characteristics & IMAGE_FILE_DLL) && va && GetModuleHandleA("CORECLR.DLL")) {
            q = b + va;
            if (!IsBadReadPtr(q, 6) && q[0] == 0xFF && q[1] == 0x25 && (VirtualProtect(q, 6, PAGE_EXECUTE_WRITECOPY, &old) || VirtualProtect(q, 6, PAGE_WRITECOPY, &old))) { static const BYTE yes[] = { 0xB0, 0x01, 0xC2, 0x0C, 0x00, 0x90 }; CopyMemory(q, yes, 6); }      /* mov al,1; ret 12 */
        }
        rexsh_trace("import table on a read-only page: writable now", NULL, a, (DWORD)(ULONG_PTR)b);
        return 1;
    }
    return 0;
}
#endif
static BYTE rest229(EXCEPTION_RECORD *r, CONTEXT *c)
{
#if defined(_M_IX86) || defined(__i386__)
    if (iat229(r, c)) return 1;
#endif
    {
    EXCEPTION_POINTERS p; BYTE ok; static LONG n;
    if (n < 200) { char t[64]; n++; wsprintfA(t, "at %08lx, info %lx %lx", (DWORD)(ULONG_PTR)r->ExceptionAddress, r->NumberParameters ? (DWORD)r->ExceptionInformation[0] : 0, r->NumberParameters > 1 ? (DWORD)r->ExceptionInformation[1] : 0); rexsh_trace("exception", t, r->ExceptionCode, c->Esp); }
    if (n < 200) { static LONG in; if (InterlockedIncrement(&in) == 1) cxx229(r, c); InterlockedDecrement(&in); }      /* (a fault in the look round is not looked round for) */
    p.ExceptionRecord = r; p.ContextRecord = c;
    ok = (BYTE)(ask229(0, &p) || g_dp229(r, c));
    if (ok) ask229(1, &p);
    return ok;
    }
}
static int hook229(void)                                                              /* (inside the lock) */
{
    static const BYTE IS[] = { 0x8B, 0x4C, 0x24, 0x04, 0x8B, 0x1C, 0x24, 0x51, 0x53, 0xE8 }; BYTE *p; DWORD old, x; int i;
    if (g_on229) return g_on229 > 0;
    g_on229 = -1;
    p = nine229() ? NULL : (BYTE *)rexl_proc("NTDLL.DLL", "KiUserExceptionDispatcher");
    if (!p) return 0;
    /* (with REX_TRACE set REXCORE looks on first: fcx_init in rexcore.c has put a jump over the first two instructions and comes back behind them.
     * Not asked for, this made .NET 3.5 end with "CLR error: 80004005" in every trace: it takes a missing AddVectoredContinueHandler, but not one that fails) */
    for (i = p[0] == 0xE9 ? 7 : 0; i < (int)sizeof IS; i++) if (p[i] != IS[i]) return 0;
    if (!VirtualProtect(p, 16, PAGE_EXECUTE_READWRITE, &old) && !VirtualProtect(p, 16, PAGE_EXECUTE_WRITECOPY, &old) && !VirtualProtect(p, 16, PAGE_WRITECOPY, &old)) return 0;
    g_dp229 = (DP229)(p + 14 + *(LONG *)(p + 10));
    *(LONG *)(p + 10) = (LONG)((BYTE *)dispatch229 - (p + 14));
    VirtualProtect(p, 16, old, &x);
    FlushInstructionCache(GetCurrentProcess(), p, 16);
    g_on229 = 1;
    return 1;
}
#else
static int hook229(void) { return 0; }                                                /* (every 64-bit Windows has them) */
#endif
/* REXSHIM's start: on a system whose CONTEXT has no room for the XMM registers, a processor that has them */
void rexsh_xmm_init(void)
{
#if !defined(_WIN64)
    DWORD v = GetVersion();
    if (nine229() || LOBYTE(LOWORD(v)) > 4) return;
    if (!(cpu229() & 0x02000000UL)) { if (LOWORD(v) == 0x0A03) { lock229(); hook229(); unlock229(); } return; }      /* (NT 3.1: for iat229) */
    g_xmm229 = -1; lock229(); if (!hook229()) g_xmm229 = 0; unlock229();
#endif
}
static PVOID add229(int which, ULONG first, PVOID fn)
{
    V229 *v, *h = &g_v229[which]; int ok;
    if (!fn) return NULL;
    v = (V229 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *v); if (!v) return NULL;
    v->fn = (VH229)fn; v->refs = 1;
    lock229();
    ok = hook229();
    if (ok) {
        if (first) { v->next = h->next; v->prev = h; } else { v->next = h; v->prev = h->prev; }
        v->next->prev = v; v->prev->next = v;
    }
    unlock229();
    rexsh_trace(which ? "vectored continue handler" : "vectored exception handler", ok ? "" : "not on this system", (DWORD)(ULONG_PTR)fn, first);
    if (!ok) { HeapFree(GetProcessHeap(), 0, v); SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return NULL; }
    return (PVOID)v;
}
static ULONG drop229(int which, PVOID cookie)
{
    V229 *v; ULONG r = 0;
    lock229();
    for (v = g_v229[which].next; v != &g_v229[which]; v = v->next) if (v == (V229 *)cookie && !v->gone) {
        v->gone = 1; r = 1;                                                           /* (one that runs right now goes when it is done) */
        if (!--v->refs) { v->prev->next = v->next; v->next->prev = v->prev; HeapFree(GetProcessHeap(), 0, v); }
        break;
    }
    unlock229();
    return r;
}
REXAPI PVOID WINAPI rex_AddVectoredExceptionHandler(ULONG first, PVOID fn) { typedef PVOID (WINAPI *P)(ULONG, PVOID); K229(P, "AddVectoredExceptionHandler"); return f ? f(first, fn) : add229(0, first, fn); }
REXAPI ULONG WINAPI rex_RemoveVectoredExceptionHandler(PVOID c) { typedef ULONG (WINAPI *P)(PVOID); K229(P, "RemoveVectoredExceptionHandler"); return f ? f(c) : drop229(0, c); }
/* (XP has the one kind and not the other: ours are asked as well there then) */
REXAPI PVOID WINAPI rex_AddVectoredContinueHandler(ULONG first, PVOID fn) { typedef PVOID (WINAPI *P)(ULONG, PVOID); K229(P, "AddVectoredContinueHandler"); return f ? f(first, fn) : add229(1, first, fn); }
REXAPI ULONG WINAPI rex_RemoveVectoredContinueHandler(PVOID c) { typedef ULONG (WINAPI *P)(PVOID); K229(P, "RemoveVectoredContinueHandler"); return f ? f(c) : drop229(1, c); }

/* ==== calls for a thread ==================================================== */
int rexsh_apc_own(void); int rexsh_apc_put3(DWORD tid, void *fn, ULONG_PTR a, ULONG_PTR b, ULONG_PTR c);          /* shimapi217.c */
typedef struct { LONG st; PVOID teb; ULONG_PTR pid, tid, aff; LONG pri, bpri; } TB229;
REXAPI LONG WINAPI rex_NtQueueApcThread(HANDLE th, PVOID fn, ULONG_PTR a, ULONG_PTR b, ULONG_PTR c)
{
    typedef LONG (WINAPI *P)(HANDLE, PVOID, ULONG_PTR, ULONG_PTR, ULONG_PTR); N229(P, "NtQueueApcThread");
    typedef LONG (WINAPI *Q)(HANDLE, int, PVOID, ULONG, PULONG); Q q = (Q)rexl_proc("NTDLL.DLL", "NtQueryInformationThread"); TB229 t; DWORD x; LONG st;
    if (f) return f(th, fn, a, b, c);
    if (nine229() || !q || !rexsh_apc_own()) return ST_NOTIMP;
    st = q(th, 0, &t, sizeof t, NULL); if (st < 0) return st;
    if (t.pid != GetCurrentProcessId()) return (LONG)0xC00000BBL;                      /* STATUS_NOT_SUPPORTED */
    if (GetExitCodeThread(th, &x) && x != STILL_ACTIVE) return (LONG)0xC0000001L;
    if (!fn) return 0;                                                                 /* (nothing to call: only that the wait ends, which nobody can see) */
    return rexsh_apc_put3((DWORD)t.tid, fn, a, b, c) ? 0 : (LONG)0xC0000017L;
}
REXAPI LONG WINAPI rex_NtQueueApcThreadEx(HANDLE th, HANDLE reserve, PVOID fn, ULONG_PTR a, ULONG_PTR b, ULONG_PTR c)
{
    typedef LONG (WINAPI *P)(HANDLE, HANDLE, PVOID, ULONG_PTR, ULONG_PTR, ULONG_PTR); N229(P, "NtQueueApcThreadEx");
    if (f) return f(th, reserve, fn, a, b, c);
    return reserve ? ST_PARAM : rex_NtQueueApcThread(th, fn, a, b, c);                 /* (1: without waiting for an alertable wait - the kernel's work) */
}
REXAPI LONG WINAPI rex_NtQueueApcThreadEx2(HANDLE th, HANDLE reserve, ULONG fl, PVOID fn, ULONG_PTR a, ULONG_PTR b, ULONG_PTR c)
{
    typedef LONG (WINAPI *P)(HANDLE, HANDLE, ULONG, PVOID, ULONG_PTR, ULONG_PTR, ULONG_PTR); N229(P, "NtQueueApcThreadEx2");
    if (f) return f(th, reserve, fl, fn, a, b, c);
    return reserve || fl ? ST_PARAM : rex_NtQueueApcThread(th, fn, a, b, c);
}

/* ==== single things ========================================================= */
#if !defined(_WIN64)
/* a chain of entries onto a list, all at once: first ... last, count of them */
typedef struct SLE229 { struct SLE229 *Next; } SLE229;
LONGLONG rexsh_cas64(volatile LONGLONG *p, LONGLONG x, LONGLONG c);                    /* shimapi4.c */
REXAPI PVOID WINAPI rex_RtlInterlockedPushListSListEx(PVOID head, PVOID first, PVOID last, ULONG count)
{
    typedef PVOID (WINAPI *P)(PVOID, PVOID, PVOID, ULONG); N229(P, "RtlInterlockedPushListSListEx"); volatile LONGLONG *p = (volatile LONGLONG *)head;
    union { LONGLONG all; struct { SLE229 *next; WORD depth, seq; } s; } o, n;
    if (f) return f(head, first, last, count);
    for (;;) {
        o.all = rexsh_cas64(p, 0, 0);
        ((SLE229 *)last)->Next = o.s.next;
        n.s.next = (SLE229 *)first; n.s.depth = (WORD)(o.s.depth + count); n.s.seq = (WORD)(o.s.seq + 1);
        if (rexsh_cas64(p, n.all, o.all) == o.all) return o.s.next;
    }
}
/* the older form takes its first two arguments in ECX and EDX, the others from the stack */
#ifdef __WATCOMC__
__declspec(naked) void WINAPI rex_RtlInterlockedPushListSList(PVOID last, ULONG count)        /* (head and first come in ECX and EDX) */
{
    __asm {
        push dword ptr [esp + 8]
        push dword ptr [esp + 8]
        push edx
        push ecx
        call rex_RtlInterlockedPushListSListEx
        ret 8
    }
}
#else
__asm__(".globl _rex_RtlInterlockedPushListSList\n_rex_RtlInterlockedPushListSList:\n\tpushl 8(%esp)\n\tpushl 8(%esp)\n\tpushl %edx\n\tpushl %ecx\n\tcall _rex_RtlInterlockedPushListSListEx@16\n\tret $8\n");
#endif
REXAPI LONGLONG WINAPI rex_InterlockedCompareExchange64(volatile LONGLONG *p, LONGLONG x, LONGLONG c) { return rexsh_cas64(p, x, c); }
#else                                                                                 /* XP x64 has them itself */
REXAPI PVOID WINAPI rex_RtlInterlockedPushListSList(PVOID h, PVOID a, PVOID b, ULONG n) { typedef PVOID (WINAPI *P)(PVOID, PVOID, PVOID, ULONG); N229(P, "RtlInterlockedPushListSList"); return f ? f(h, a, b, n) : NULL; }
REXAPI PVOID WINAPI rex_RtlInterlockedPushListSListEx(PVOID h, PVOID a, PVOID b, ULONG n) { return rex_RtlInterlockedPushListSList(h, a, b, n); }
REXAPI LONGLONG WINAPI rex_InterlockedCompareExchange64(volatile LONGLONG *p, LONGLONG x, LONGLONG c) { return __sync_val_compare_and_swap(p, c, x); }
#endif
/* the loader's lock: DllMain of a DLL and the calls below exclude each other */
#if !defined(_WIN64)
#if defined(__WATCOMC__)
void *teb229_(void);
#pragma aux teb229_ = "mov eax, fs:[18h]" value [eax] modify exact [eax];
#define TEB229() teb229_()
#else
#define TEB229() ((void *)NtCurrentTeb())
#endif
static CRITICAL_SECTION *ldr229(void)                                                  /* the PEB names it (+A0h) since NT 3.51; NT 3.1's is not known */
{
    BYTE *peb; CRITICAL_SECTION *c;
    if (nine229() || (LOBYTE(LOWORD(GetVersion())) == 3 && HIBYTE(LOWORD(GetVersion())) < 51)) return NULL;
    peb = *(BYTE **)((BYTE *)TEB229() + 0x30); c = peb ? *(CRITICAL_SECTION **)(peb + 0xA0) : NULL;
    return c && !IsBadWritePtr(c, sizeof *c) ? c : NULL;
}
#else
static CRITICAL_SECTION *ldr229(void) { return NULL; }
#endif
REXAPI LONG WINAPI rex_LdrLockLoaderLock(ULONG fl, ULONG *how, ULONG_PTR *cookie)
{
    typedef LONG (WINAPI *P)(ULONG, ULONG *, ULONG_PTR *); N229(P, "LdrLockLoaderLock"); static CRITICAL_SECTION own; static LONG i; CRITICAL_SECTION *c;
    if (f) return f(fl, how, cookie);
    if (how) *how = 0; if (cookie) *cookie = 0;
    if (fl & ~3UL) return (LONG)0xC00000EFL;                                           /* STATUS_INVALID_PARAMETER_1 */
    if (!how && (fl & 2)) return (LONG)0xC00000F0L;
    if (!cookie) return (LONG)0xC00000F1L;
    c = ldr229(); if (!c) { rexl_cs_once(&i, &own); c = &own; }                        /* (its callers exclude each other at least) */
    if (fl & 2) { typedef BOOL (WINAPI *T)(LPCRITICAL_SECTION); T t = (T)rexl_proc("KERNEL32.DLL", "TryEnterCriticalSection"); if (t) { if (!t(c)) { *how = 2; return 0; } } else EnterCriticalSection(c); *how = 1; }
    else { EnterCriticalSection(c); if (how) *how = 1; }
    *cookie = (ULONG_PTR)c;
    return 0;
}
REXAPI LONG WINAPI rex_LdrUnlockLoaderLock(ULONG fl, ULONG_PTR cookie)
{
    typedef LONG (WINAPI *P)(ULONG, ULONG_PTR); N229(P, "LdrUnlockLoaderLock");
    if (f) return f(fl, cookie);
    if (fl & ~1UL) return (LONG)0xC00000EFL;
    if (cookie) LeaveCriticalSection((CRITICAL_SECTION *)cookie);
    return 0;
}
/* a thread's own error mode (Windows 7) on systems that have the process's only: that is what is set and told */
REXAPI DWORD WINAPI rex_GetThreadErrorMode(void) { typedef DWORD (WINAPI *P)(void); K229(P, "GetThreadErrorMode"); UINT m; if (f) return f(); m = SetErrorMode(SEM_FAILCRITICALERRORS); SetErrorMode(m); return m & 0x8003; }
REXAPI BOOL WINAPI rex_SetThreadErrorMode(DWORD m, LPDWORD old)
{
    typedef BOOL (WINAPI *P)(DWORD, LPDWORD); K229(P, "SetThreadErrorMode"); DWORD o;
    if (f) return f(m, old);
    if (m & ~0x8003UL) return no229(ERROR_INVALID_PARAMETER);
    o = SetErrorMode((UINT)m); if (old) *old = o & 0x8003;
    return TRUE;
}
/* the kernel's bits for the same: 10h critical errors, 20h faults, 40h files */
static DWORD rtl229(DWORD m) { return (m & 1 ? 0x10UL : 0) | (m & 2 ? 0x20UL : 0) | (m & 0x8000 ? 0x40UL : 0); }
REXAPI DWORD WINAPI rex_RtlGetThreadErrorMode(void) { typedef DWORD (WINAPI *P)(void); N229(P, "RtlGetThreadErrorMode"); return f ? f() : rtl229(rex_GetThreadErrorMode()); }
REXAPI LONG WINAPI rex_RtlSetThreadErrorMode(DWORD m, LPDWORD old)
{
    typedef LONG (WINAPI *P)(DWORD, LPDWORD); N229(P, "RtlSetThreadErrorMode"); DWORD o;
    if (f) return f(m, old);
    if (m & ~0x70UL) return ST_PARAM;
    rex_SetThreadErrorMode((m & 0x10 ? 1 : 0) | (m & 0x20 ? 2 : 0) | (m & 0x40 ? 0x8000UL : 0), &o); if (old) *old = rtl229(o);
    return 0;
}
/* algorithm 0 and 1: x65599 */
REXAPI LONG WINAPI rex_RtlHashUnicodeString(const US229 *s, BOOLEAN nocase, ULONG alg, ULONG *hash)
{
    typedef LONG (WINAPI *P)(const US229 *, BOOLEAN, ULONG, ULONG *); N229(P, "RtlHashUnicodeString"); int i; ULONG h = 0;
    if (f) return f(s, nocase, alg, hash);
    if (!s || !hash || alg > 1) return ST_PARAM;
    for (i = 0; i < s->n / 2; i++) h = h * 65599UL + (nocase ? (WCHAR)(ULONG_PTR)CharUpperW((LPWSTR)(ULONG_PTR)s->s[i]) : s->s[i]);
    *hash = h;
    return 0;
}
REXAPI void WINAPI rex_RtlRestoreLastWin32Error(DWORD e) { SetLastError(e); }
REXAPI DWORD WINAPI rex_BaseSetLastNTError(LONG st) { DWORD e = rex_RtlNtStatusToDosError(st); SetLastError(e); return e; }
REXAPI void WINAPI rex_RtlSetLastWin32ErrorAndNtStatusFromNtStatus(LONG st) { SetLastError(rex_RtlNtStatusToDosError(st)); }
REXAPI void WINAPI rex_RtlExitUserThread(ULONG c) { rexsh_fls_thread(); ExitThread(c); }
REXAPI void WINAPI rex_RtlExitUserProcess(ULONG c) { ExitProcess(c); }
/* the same file mapped twice: only an older system's name of a view can tell, and the oldest have none */
REXAPI LONG WINAPI rex_NtAreMappedFilesTheSame(PVOID a, PVOID b)
{
    typedef LONG (WINAPI *P)(PVOID, PVOID); N229(P, "NtAreMappedFilesTheSame"); MEMORY_BASIC_INFORMATION x, y;
    if (f) return f(a, b);
    if (!VirtualQuery(a, &x, sizeof x) || !VirtualQuery(b, &y, sizeof y) || x.State == MEM_FREE || y.State == MEM_FREE) return (LONG)0xC0000141L;      /* STATUS_INVALID_ADDRESS */
    if (x.Type == MEM_PRIVATE || y.Type == MEM_PRIVATE) return (LONG)0xC0000018L;      /* STATUS_CONFLICTING_ADDRESSES */
    return x.AllocationBase == y.AllocationBase ? 0 : ST_NOTIMP;
}
REXAPI LONG WINAPI rex_NtFlushBuffersFileEx(HANDLE h, ULONG fl, PVOID p, ULONG n, PVOID io)
{
    typedef LONG (WINAPI *P)(HANDLE, ULONG, PVOID, ULONG, PVOID); N229(P, "NtFlushBuffersFileEx"); typedef LONG (WINAPI *Q)(HANDLE, PVOID); Q q = (Q)rexl_proc("NTDLL.DLL", "NtFlushBuffersFile");
    if (f) return f(h, fl, p, n, io);
    if (fl & ~7UL) return ST_PARAM;
    if (q) return q(h, io);                                                            /* (everything written, also where less would do) */
    return FlushFileBuffers(h) ? 0 : ST_HANDLE;
}
REXAPI LONG WINAPI rex_NtClearEvent(HANDLE h) { typedef LONG (WINAPI *P)(HANDLE); N229(P, "NtClearEvent"); return f ? f(h) : ResetEvent(h) ? 0 : ST_HANDLE; }
/* several keys: the kernel's work since Windows 2000; for the first one alone it is NtNotifyChangeKey */
REXAPI LONG WINAPI rex_NtNotifyChangeMultipleKeys(HANDLE k, ULONG n, PVOID more, HANDLE ev, PVOID apc, PVOID ctx, PVOID io, ULONG filter, BOOLEAN sub, PVOID buf, ULONG len, BOOLEAN async)
{
    typedef LONG (WINAPI *P)(HANDLE, ULONG, PVOID, HANDLE, PVOID, PVOID, PVOID, ULONG, BOOLEAN, PVOID, ULONG, BOOLEAN); N229(P, "NtNotifyChangeMultipleKeys");
    typedef LONG (WINAPI *Q)(HANDLE, HANDLE, PVOID, PVOID, PVOID, ULONG, BOOLEAN, PVOID, ULONG, BOOLEAN); Q q = (Q)rexl_proc("NTDLL.DLL", "NtNotifyChangeKey");
    if (f) return f(k, n, more, ev, apc, ctx, io, filter, sub, buf, len, async);
    return n || !q ? ST_NOTIMP : q(k, ev, apc, ctx, io, filter, sub, buf, len, async);
}
/* flags: 1 suspended; the others (hidden from a debugger, no DllMain ...) have no counterpart */
REXAPI LONG WINAPI rex_NtCreateThreadEx(HANDLE *out, ACCESS_MASK acc, PVOID oa, HANDLE p, PVOID start, PVOID arg, ULONG fl, SIZE_T zero, SIZE_T commit, SIZE_T reserve, PVOID attr)
{
    typedef LONG (WINAPI *P)(HANDLE *, ACCESS_MASK, PVOID, HANDLE, PVOID, PVOID, ULONG, SIZE_T, SIZE_T, SIZE_T, PVOID); N229(P, "NtCreateThreadEx"); DWORD tid; HANDLE h; struct { SIZE_T cb; struct { ULONG_PTR kind; SIZE_T n; union { ULONG_PTR v; PVOID p; } u; PSIZE_T ret; } a[8]; } *l = attr; SIZE_T i;
    if (f) return f(out, acc, oa, p, start, arg, fl, zero, commit, reserve, attr);
    (void)acc; (void)oa; (void)zero; (void)reserve;
    if (!out || !start || (fl & ~0x7FUL)) return ST_PARAM;
    h = p == GetCurrentProcess() ? CreateThread(NULL, commit, (LPTHREAD_START_ROUTINE)start, arg, fl & 1 ? CREATE_SUSPENDED : 0, &tid) : CreateRemoteThread(p, NULL, commit, (LPTHREAD_START_ROUTINE)start, arg, fl & 1 ? CREATE_SUSPENDED : 0, &tid);
    if (!h) return GetLastError() == ERROR_INVALID_HANDLE ? ST_HANDLE : GetLastError() == ERROR_ACCESS_DENIED ? (LONG)0xC0000022L : (LONG)0xC0000017L;
    *out = h;
    if (l) for (i = 0; i < 8 && (i + 1) * sizeof l->a[0] + sizeof l->cb <= l->cb; i++) if ((l->a[i].kind & 0xFFFF) == 3 && l->a[i].u.p) {             /* PsAttributeClientId */
        ((ULONG_PTR *)l->a[i].u.p)[0] = GetCurrentProcessId(); if (l->a[i].n >= 2 * sizeof(ULONG_PTR)) ((ULONG_PTR *)l->a[i].u.p)[1] = tid;
    }
    return 0;
}
/* the server of the Win32 subsystem */
LONG WINAPI rex_NtQuerySystemInformation(int cls, PVOID buf, ULONG len, PULONG need);
REXAPI HANDLE WINAPI rex_CsrGetProcessId(void)
{
    typedef HANDLE (WINAPI *P)(void); N229(P, "CsrGetProcessId"); static HANDLE pid; BYTE *b, *p; ULONG len = 0x20000, need = 0; LONG st; int i;
    if (f) return f();
    if (pid || nine229()) return pid;
    b = (BYTE *)HeapAlloc(GetProcessHeap(), 0, len); if (!b) return NULL;
    st = rex_NtQuerySystemInformation(5, b, len, &need);
    if (st >= 0) for (p = b; ; p += *(ULONG *)p) {                                      /* next, threads, ..., name at 38h, number behind it (NT 3.1 - 2003 alike as far as this) */
        US229 *n = (US229 *)(p + 0x38); static const WCHAR C[] = L"csrss.exe";
        if (n->s && n->n == 18) { for (i = 0; i < 9 && (n->s[i] | 32) == (C[i] | 32); i++) ; if (i == 9) { pid = *(HANDLE *)(p + 0x38 + sizeof *n + sizeof(LONG_PTR)); break; } }
        if (!*(ULONG *)p) break;
    }
    HeapFree(GetProcessHeap(), 0, b);
    return pid;
}
/* the debug object of this thread (NTDLL keeps it in the TEB; here nobody makes one) */
static DWORD g_dt229 = 0xFFFFFFFFUL;
REXAPI HANDLE WINAPI rex_DbgUiGetThreadDebugObject(void) { typedef HANDLE (WINAPI *P)(void); N229(P, "DbgUiGetThreadDebugObject"); HANDLE h; DWORD e; if (f) return f(); if (g_dt229 == 0xFFFFFFFFUL) return NULL; e = GetLastError(); h = (HANDLE)TlsGetValue(g_dt229); SetLastError(e); return h; }
REXAPI void WINAPI rex_DbgUiSetThreadDebugObject(HANDLE h) { typedef void (WINAPI *P)(HANDLE); N229(P, "DbgUiSetThreadDebugObject"); if (f) { f(h); return; } if (g_dt229 == 0xFFFFFFFFUL) { DWORD t = TlsAlloc(); if (rexl_cas((long volatile *)&g_dt229, (long)t, -1) != -1) TlsFree(t); } if (g_dt229 != 0xFFFFFFFFUL) TlsSetValue(g_dt229, h); }

/* ---- kernel32 -------------------------------------------------------------- */
/* a debugger breaks into the process: a thread there that runs into NTDLL's breakpoint */
REXAPI BOOL WINAPI rex_DebugBreakProcess(HANDLE p)
{
    typedef BOOL (WINAPI *P)(HANDLE); K229(P, "DebugBreakProcess"); PVOID bp = (PVOID)rexl_proc("NTDLL.DLL", "DbgBreakPoint"); HANDLE t; DWORD id;
    if (f) return f(p);
    if (nine229() || !bp) return no229(ERROR_CALL_NOT_IMPLEMENTED);
    t = CreateRemoteThread(p, NULL, 0, (LPTHREAD_START_ROUTINE)bp, NULL, 0, &id);      /* (NTDLL is at the same place in every process) */
    if (!t) return FALSE;
    CloseHandle(t);
    return TRUE;
}
REXAPI DWORD WINAPI rex_CheckElevationEnabled(BOOL *on) { typedef DWORD (WINAPI *P)(BOOL *); K229(P, "CheckElevationEnabled"); if (f) return f(on); if (!on) return ERROR_INVALID_PARAMETER; *on = FALSE; return ERROR_SUCCESS; }        /* no account control before Vista */
REXAPI BOOL WINAPI rex_IsProcessCritical(HANDLE p, PBOOL yes)
{
    typedef BOOL (WINAPI *P)(HANDLE, PBOOL); K229(P, "IsProcessCritical"); typedef LONG (WINAPI *Q)(HANDLE, int, PVOID, ULONG, PULONG); Q q = (Q)rexl_proc("NTDLL.DLL", "NtQueryInformationProcess"); ULONG v = 0; DWORD c;
    if (f) return f(p, yes);
    if (!yes) return no229(ERROR_INVALID_PARAMETER);
    if (q && q(p, 29 /* ProcessBreakOnTermination */, &v, sizeof v, NULL) >= 0) { *yes = v != 0; return TRUE; }
    if (!GetExitCodeProcess(p, &c)) return FALSE;
    *yes = FALSE;                                                                      /* (a system that knows no such mark) */
    return TRUE;
}
BOOL WINAPI rex_GetProcessWorkingSetSize(HANDLE p, PSIZE_T mn, PSIZE_T mx); BOOL WINAPI rex_SetProcessWorkingSetSize(HANDLE p, SIZE_T mn, SIZE_T mx);
/* flags: 1/2 the minimum is hard or not, 4/8 the maximum: before Server 2003 neither is */
REXAPI BOOL WINAPI rex_GetProcessWorkingSetSizeEx(HANDLE p, PSIZE_T mn, PSIZE_T mx, PDWORD fl)
{ typedef BOOL (WINAPI *P)(HANDLE, PSIZE_T, PSIZE_T, PDWORD); K229(P, "GetProcessWorkingSetSizeEx"); if (f) return f(p, mn, mx, fl); if (!fl) return no229(ERROR_INVALID_PARAMETER); *fl = 2 | 8; return rex_GetProcessWorkingSetSize(p, mn, mx); }
REXAPI BOOL WINAPI rex_SetProcessWorkingSetSizeEx(HANDLE p, SIZE_T mn, SIZE_T mx, DWORD fl)
{
    typedef BOOL (WINAPI *P)(HANDLE, SIZE_T, SIZE_T, DWORD); K229(P, "SetProcessWorkingSetSizeEx");
    if (f) return f(p, mn, mx, fl);
    if ((fl & ~15UL) || (fl & 3) == 3 || (fl & 12) == 12) return no229(ERROR_INVALID_PARAMETER);
    if (fl & 5) return no229(ERROR_NOT_SUPPORTED);                                     /* a hard limit is a promise nobody here keeps */
    return rex_SetProcessWorkingSetSize(p, mn, mx);
}
REXAPI BOOL WINAPI rex_GetSystemFileCacheSize(PSIZE_T mn, PSIZE_T mx, PDWORD fl)
{
    typedef BOOL (WINAPI *P)(PSIZE_T, PSIZE_T, PDWORD); K229(P, "GetSystemFileCacheSize"); ULONG c[9]; LONG st;
    if (f) return f(mn, mx, fl);
    if (!mn || !mx || !fl) return no229(ERROR_INVALID_PARAMETER);
    if (nine229()) return no229(ERROR_CALL_NOT_IMPLEMENTED);
    memset(c, 0, sizeof c); st = rex_NtQuerySystemInformation(21, c, sizeof c, NULL);  /* size, peak, faults, smallest and largest working set (pages) */
    if (st < 0) st = rex_NtQuerySystemInformation(21, c, 20, NULL);
    if (st < 0) return st229(st);
    *mn = (SIZE_T)c[3] * 4096; *mx = (SIZE_T)c[4] * 4096; *fl = 0;
    return TRUE;
}
REXAPI BOOL WINAPI rex_SetSystemFileCacheSize(SIZE_T mn, SIZE_T mx, DWORD fl)
{ typedef BOOL (WINAPI *P)(SIZE_T, SIZE_T, DWORD); K229(P, "SetSystemFileCacheSize"); if (f) return f(mn, mx, fl); return no229((fl & ~15UL) ? ERROR_INVALID_PARAMETER : ERROR_NOT_SUPPORTED); }
DWORD WINAPI rex_GetCompressedFileSizeW(LPCWSTR n, LPDWORD hi);
REXAPI DWORD WINAPI rex_GetCompressedFileSizeA(LPCSTR n, LPDWORD hi)
{ typedef DWORD (WINAPI *P)(LPCSTR, LPDWORD); K229(P, "GetCompressedFileSizeA"); WCHAR w[MAX_PATH * 2]; if (f) return f(n, hi); if (!n || !MultiByteToWideChar(CP_ACP, 0, n, -1, w, MAX_PATH * 2)) { SetLastError(ERROR_PATH_NOT_FOUND); return 0xFFFFFFFFUL; } return rex_GetCompressedFileSizeW(w, hi); }
/* a machine that starts from a BIOS: "incorrect function", as Windows says there */
REXAPI DWORD WINAPI rex_GetFirmwareEnvironmentVariableW(LPCWSTR n, LPCWSTR g, PVOID b, DWORD c) { typedef DWORD (WINAPI *P)(LPCWSTR, LPCWSTR, PVOID, DWORD); K229(P, "GetFirmwareEnvironmentVariableW"); if (f) return f(n, g, b, c); SetLastError(ERROR_INVALID_FUNCTION); return 0; }
REXAPI DWORD WINAPI rex_GetFirmwareEnvironmentVariableA(LPCSTR n, LPCSTR g, PVOID b, DWORD c) { typedef DWORD (WINAPI *P)(LPCSTR, LPCSTR, PVOID, DWORD); K229(P, "GetFirmwareEnvironmentVariableA"); if (f) return f(n, g, b, c); SetLastError(ERROR_INVALID_FUNCTION); return 0; }

/* ---- IPv4 addresses as text (NTDLL since Windows XP) ----------------------- */
static int put229(char *o, const BYTE *a) { return wsprintfA(o, "%u.%u.%u.%u", (unsigned)a[0], (unsigned)a[1], (unsigned)a[2], (unsigned)a[3]); }
static void wide229(WCHAR *w, const char *a) { while ((*w++ = (WCHAR)(BYTE)*a++) != 0) ; }
REXAPI LPSTR WINAPI rex_RtlIpv4AddressToStringA(const BYTE *a, LPSTR s) { return s + put229(s, a); }
REXAPI LPWSTR WINAPI rex_RtlIpv4AddressToStringW(const BYTE *a, LPWSTR s) { char b[20]; int n = put229(b, a); wide229(s, b); return s + n; }
/* port: in network order, 0: none; *n: characters with the zero */
static LONG putx229(const BYTE *a, USHORT port, char *b, ULONG *n, int have)
{ ULONG L = (ULONG)put229(b, a); if (port) L += (ULONG)wsprintfA(b + L, ":%u", (unsigned)(USHORT)((port << 8) | (port >> 8))); L++; if (!have || *n < L) { *n = L; return ST_PARAM; } *n = L; return 0; }
REXAPI LONG WINAPI rex_RtlIpv4AddressToStringExA(const BYTE *a, USHORT port, LPSTR s, ULONG *n) { char b[32]; LONG r; if (!a || !n) return ST_PARAM; r = putx229(a, port, b, n, s != NULL); if (!r) lstrcpyA(s, b); return r; }
REXAPI LONG WINAPI rex_RtlIpv4AddressToStringExW(const BYTE *a, USHORT port, LPWSTR s, ULONG *n) { char b[32]; LONG r; if (!a || !n) return ST_PARAM; r = putx229(a, port, b, n, s != NULL); if (!r) wide229(s, b); return r; }
/* one to four numbers, decimal, 0octal or 0xhex; the last fills what is left.  strict: four decimal ones.  *end: where it stops */
static LONG get229(const WCHAR *s, BOOLEAN strict, const WCHAR **end, BYTE *a, USHORT *port)
{
    ULONG v[4]; int k = 0, i; const WCHAR *p = s;
    for (;;) {
        ULONG n = 0; unsigned base = 10, c, d; int any = 0;
        if (*p == '0' && (p[1] | 32) == 'x') { base = 16; p += 2; } else if (*p == '0' && p[1] >= '0' && p[1] <= '9') base = 8;
        if (strict && base != 10) { *end = p; return ST_PARAM; }
        for (;; p++) {
            c = *p; d = c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : 99;
            if (d >= base) break;
            if (n > (0xFFFFFFFFUL - d) / base) { *end = p; return ST_PARAM; }
            n = n * base + d; any = 1;
        }
        if (!any) { *end = p; return ST_PARAM; }
        v[k++] = n;
        if (*p != '.' || k == 4) break;
        p++;
    }
    *end = p;
    if (strict && k != 4) return ST_PARAM;
    for (i = 0; i < k - 1; i++) if (v[i] > 255) return ST_PARAM;
    if (k > 1 && v[k - 1] > (0xFFFFFFFFUL >> (8 * (k - 1)))) return ST_PARAM;
    for (i = 0; i < k - 1; i++) a[i] = (BYTE)v[i];
    for (i = 3; i >= k - 1; i--) { a[i] = (BYTE)v[k - 1]; v[k - 1] >>= 8; }
    if (port) {
        *port = 0;
        if (*p == ':') {
            ULONG n = 0; unsigned base = 10, d; int any = 0; p++;
            if (*p == '0') { p++; if ((*p | 32) == 'x') { base = 16; p++; } else { base = 8; any = 1; } }
            for (;; p++) { d = *p >= '0' && *p <= '9' ? *p - '0' : (*p | 32) >= 'a' && (*p | 32) <= 'f' ? (*p | 32) - 'a' + 10 : 99; if (d >= base) break; n = n * base + d; any = 1; if (n > 65535) return ST_PARAM; }
            if (!any || !n) return ST_PARAM;
            *port = (USHORT)((n << 8) | (n >> 8));
        }
        *end = p; if (*p) return ST_PARAM;
    }
    return 0;
}
static int wtemp229(const char *s, WCHAR *w) { int i; for (i = 0; s[i] && i < 63; i++) w[i] = (WCHAR)(BYTE)s[i]; w[i] = 0; return i; }
REXAPI LONG WINAPI rex_RtlIpv4StringToAddressW(LPCWSTR s, BOOLEAN strict, LPCWSTR *end, BYTE *a) { return get229(s, strict, end, a, NULL); }
REXAPI LONG WINAPI rex_RtlIpv4StringToAddressA(LPCSTR s, BOOLEAN strict, LPCSTR *end, BYTE *a) { WCHAR w[64]; const WCHAR *e; LONG r; wtemp229(s, w); r = get229(w, strict, &e, a, NULL); *end = s + (e - w); return r; }
REXAPI LONG WINAPI rex_RtlIpv4StringToAddressExW(LPCWSTR s, BOOLEAN strict, BYTE *a, USHORT *port) { const WCHAR *e; return !s || !a || !port ? ST_PARAM : get229(s, strict, &e, a, port); }
REXAPI LONG WINAPI rex_RtlIpv4StringToAddressExA(LPCSTR s, BOOLEAN strict, BYTE *a, USHORT *port) { WCHAR w[64]; const WCHAR *e; if (!s || !a || !port) return ST_PARAM; wtemp229(s, w); return get229(w, strict, &e, a, port); }

/* ---- a path for the native functions, relative to the current folder where it can be -------- */
typedef struct { US229 name; HANDLE dir; PVOID ref; } RN229;
typedef BOOLEAN (WINAPI *D2N229)(LPCWSTR, US229 *, LPWSTR *, PVOID);
REXAPI LONG WINAPI rex_RtlDosPathNameToRelativeNtPathName_U_WithStatus(LPCWSTR p, US229 *nt, LPWSTR *part, RN229 *rel)
{
    typedef LONG (WINAPI *P)(LPCWSTR, US229 *, LPWSTR *, RN229 *); N229(P, "RtlDosPathNameToRelativeNtPathName_U_WithStatus"); D2N229 d = (D2N229)rexl_proc("NTDLL.DLL", "RtlDosPathNameToNtPathName_U");
    if (f) return f(p, nt, part, rel);
    if (!d) return ST_NOTIMP;
    if (rel) memset(rel, 0, sizeof *rel);                                              /* never relative: always right */
    return d(p, nt, part, NULL) ? 0 : (LONG)0xC0000033L;
}
REXAPI BOOLEAN WINAPI rex_RtlDosPathNameToRelativeNtPathName_U(LPCWSTR p, US229 *nt, LPWSTR *part, RN229 *rel) { return (BOOLEAN)(rex_RtlDosPathNameToRelativeNtPathName_U_WithStatus(p, nt, part, rel) >= 0); }
REXAPI void WINAPI rex_RtlReleaseRelativeName(RN229 *rel) { typedef void (WINAPI *P)(RN229 *); N229(P, "RtlReleaseRelativeName"); if (f) f(rel); else if (rel) rel->ref = NULL; }
