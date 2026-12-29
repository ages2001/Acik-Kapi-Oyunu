/*
 * RetroExtender - REX64: KERNEL32.DLL for x64 programs on 32-bit Windows:
 * what is done without 32-bit Windows.  All other functions are calls into
 * REX64.EXE (made by tools/mk64.py).
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 */
#include "rex.h"

/* ==== last error, numbers ==== */
EXP DWORD WINAPI GetLastError(void) { return gs32(0x68); }
EXP void WINAPI SetLastError(DWORD e) { sgs32(0x68, e); }
EXP HANDLE WINAPI GetCurrentProcess(void) { return (HANDLE)-1; }
EXP HANDLE WINAPI GetCurrentThread(void) { return (HANDLE)-2; }
EXP DWORD WINAPI GetCurrentProcessId(void) { return gs32(0x40); }
EXP DWORD WINAPI GetCurrentThreadId(void) { return gs32(0x48); }
EXP HANDLE WINAPI GetProcessHeap(void) { return *(HANDLE*)(PEBP + 0x30); }
EXP BOOL WINAPI IsDebuggerPresent(void) { return PEBP[2]; }
EXP BOOL WINAPI IsWow64Process(HANDLE h, PBOOL w) { (void)h; *w = 0; return 1; }
EXP void WINAPI GetCurrentThreadStackLimits(PULONG_PTR a, PULONG_PTR b) { *a = gs64(0x1478); *b = gs64(8); }
EXP PVOID WINAPI EncodePointer(PVOID p) { return (PVOID)ROR17((u64)p ^ 0x5A17C39E2D4B8F61ull); }
EXP PVOID WINAPI DecodePointer(PVOID p) { return (PVOID)(ROL17((u64)p) ^ 0x5A17C39E2D4B8F61ull); }
EXP DWORD WINAPI GetVersion(void) { u8 *p = PEBP; return *(u32*)(p + 0x118) | *(u32*)(p + 0x11C) << 8 | (u32)*(u16*)(p + 0x120) << 16; }
LONG WINAPI RtlGetVersion(RTL_OSVERSIONINFOW*);
EXP BOOL WINAPI GetVersionExW(LPOSVERSIONINFOW v) { if (v->dwOSVersionInfoSize < sizeof(OSVERSIONINFOW)) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return 0; } return !RtlGetVersion((void*)v); }
EXP BOOL WINAPI GetVersionExA(LPOSVERSIONINFOA v)
{
    u8 *p = PEBP; if (v->dwOSVersionInfoSize < sizeof(OSVERSIONINFOA)) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return 0; }
    v->dwMajorVersion = *(u32*)(p + 0x118); v->dwMinorVersion = *(u32*)(p + 0x11C); v->dwBuildNumber = *(u16*)(p + 0x120); v->dwPlatformId = 2; v->szCSDVersion[0] = 0;
    if (v->dwOSVersionInfoSize >= sizeof(OSVERSIONINFOEXA)) { OSVERSIONINFOEXA *x = (void*)v; x->wServicePackMajor = x->wServicePackMinor = 0; x->wSuiteMask = 0x100; x->wProductType = 1; x->wReserved = 0; } return 1;
}
EXP ULONGLONG WINAPI VerSetConditionMask(ULONGLONG m, DWORD t, BYTE c) { int i; c &= 7; for (i = 0; i < 8; i++) if (t >> i & 1) return m | (u64)c << (i * 3) | 1ull << 63; return m; }
EXP BOOL WINAPI VerifyVersionInfoW(LPOSVERSIONINFOEXW w, DWORD t, DWORDLONG m)
{
    OSVERSIONINFOEXW v; int ok = 1, eq = 1, i; v.dwOSVersionInfoSize = sizeof v; RtlGetVersion((void*)&v);
#define CMP(a, b, bit) do { u32 q = (u32)(m >> ((bit) * 3)) & 7; if (q == 6) ok &= ((a) & (b)) == (b); else if (q == 7) ok &= ((a) & (b)) != 0; else if (q) ok &= q == 1 ? (a) == (b) : q == 2 ? (a) > (b) : q == 3 ? (a) >= (b) : q == 4 ? (a) < (b) : (a) <= (b); } while (0)
    if (t & 8) CMP(v.dwPlatformId, w->dwPlatformId, 3);
    if (t & 0x40) CMP(v.wSuiteMask, w->wSuiteMask, 6);
    if (t & 0x80) CMP(v.wProductType, w->wProductType, 7);
    if (t & 4) CMP(v.dwBuildNumber, w->dwBuildNumber, 2);
    { u32 a[4], b[4]; static const u8 bit[4] = { 1, 0, 5, 4 }; u32 q = 0; a[0] = v.dwMajorVersion; a[1] = v.dwMinorVersion; a[2] = v.wServicePackMajor; a[3] = v.wServicePackMinor; b[0] = w->dwMajorVersion; b[1] = w->dwMinorVersion; b[2] = w->wServicePackMajor; b[3] = w->wServicePackMinor;
      for (i = 0; i < 4; i++) if (t >> bit[i] & 1) { if (!q) q = (u32)(m >> (bit[i] * 3)) & 7; if (eq && a[i] != b[i]) { eq = 0; ok &= q == 1 ? 0 : q == 2 || q == 3 ? a[i] > b[i] : a[i] < b[i]; } }
      if (eq && (q == 2 || q == 4)) ok = 0; }
    if (!ok) SetLastError(ERROR_OLD_WIN_VERSION); return ok;
}
/* ==== one place for each thread ==== */
static u32 tls_used[34]; static CRITICAL_SECTION tcs;
static u64 *slot(DWORD i, int make) { u8 *t = TEBP; if (i < 64) return (u64*)(t + 0x1480) + i; if (i >= 1088) return 0; if (!*(u64**)(t + 0x1780)) { if (!make) return 0; *(u64**)(t + 0x1780) = HeapAlloc(GetProcessHeap(), 8, 1024 * 8); } return *(u64**)(t + 0x1780) ? *(u64**)(t + 0x1780) + (i - 64) : 0; }
EXP DWORD WINAPI TlsAlloc(void) { u32 i; EnterCriticalSection(&tcs); for (i = 0; i < 1088; i++) if (!(tls_used[i / 32] >> (i & 31) & 1)) { u64 *p; tls_used[i / 32] |= 1u << (i & 31); LeaveCriticalSection(&tcs); if ((p = slot(i, 1)) != 0) *p = 0; return i; } LeaveCriticalSection(&tcs); SetLastError(ERROR_NO_MORE_ITEMS); return TLS_OUT_OF_INDEXES; }
EXP BOOL WINAPI TlsFree(DWORD i) { if (i >= 1088) { SetLastError(ERROR_INVALID_PARAMETER); return 0; } EnterCriticalSection(&tcs); tls_used[i / 32] &= ~(1u << (i & 31)); LeaveCriticalSection(&tcs); { u64 *p = slot(i, 0); if (p) *p = 0; } return 1; }
EXP LPVOID WINAPI TlsGetValue(DWORD i) { u64 *p = slot(i, 0); SetLastError(i < 1088 ? 0 : ERROR_INVALID_PARAMETER); return p ? (void*)*p : 0; }
EXP LPVOID WINAPI TlsGetValue2(DWORD i) { u64 *p = slot(i, 0); return p ? (void*)*p : 0; }
EXP BOOL WINAPI TlsSetValue(DWORD i, LPVOID v) { u64 *p = slot(i, 1); if (!p) { SetLastError(ERROR_INVALID_PARAMETER); return 0; } *p = (u64)v; return 1; }
static PFLS_CALLBACK_FUNCTION fls_cb[1088]; static u8 fls_is[1088];
EXP DWORD WINAPI FlsAlloc(PFLS_CALLBACK_FUNCTION f) { DWORD i = TlsAlloc(); if (i != TLS_OUT_OF_INDEXES) { fls_cb[i] = f; fls_is[i] = 1; } return i; }
EXP BOOL WINAPI FlsFree(DWORD i) { if (i < 1088) { void *v = TlsGetValue(i); if (fls_cb[i] && v) fls_cb[i](v); fls_cb[i] = 0; fls_is[i] = 0; } return TlsFree(i); }
EXP PVOID WINAPI FlsGetValue(DWORD i) { return TlsGetValue(i); }
EXP PVOID WINAPI FlsGetValue2(DWORD i) { return TlsGetValue2(i); }
EXP BOOL WINAPI FlsSetValue(DWORD i, PVOID v) { return TlsSetValue(i, v); }
static void fls_end(void) { u32 i; for (i = 0; i < 1088; i++) if (fls_cb[i]) { u64 *p = slot(i, 0); if (p && *p) { void *v = (void*)*p; *p = 0; fls_cb[i](v); } } }

/* ==== locks: NTDLL's, with the results of KERNEL32 ==== */
EXP BOOL WINAPI InitializeCriticalSectionAndSpinCount(LPCRITICAL_SECTION c, DWORD n) { RtlInitializeCriticalSectionAndSpinCount(c, n); return 1; }
LONG WINAPI RtlInitializeCriticalSectionEx(CRITICAL_SECTION*, ULONG, ULONG);
EXP BOOL WINAPI InitializeCriticalSectionEx(LPCRITICAL_SECTION c, DWORD n, DWORD f) { RtlInitializeCriticalSectionEx(c, n, f); return 1; }
BOOL WINAPI RexSleepCS(void*, void*, DWORD); BOOL WINAPI RexSleepSRW(void*, void*, DWORD, ULONG);
EXP BOOL WINAPI SleepConditionVariableCS(PCONDITION_VARIABLE v, PCRITICAL_SECTION c, DWORD ms) { if (RexSleepCS(v, c, ms)) return 1; SetLastError(ERROR_TIMEOUT); return 0; }
EXP BOOL WINAPI SleepConditionVariableSRW(PCONDITION_VARIABLE v, PSRWLOCK l, DWORD ms, ULONG f) { if (RexSleepSRW(v, l, ms, f)) return 1; SetLastError(ERROR_TIMEOUT); return 0; }
EXP BOOL WINAPI WaitOnAddress(volatile VOID *a, PVOID c, SIZE_T n, DWORD ms) { if (!RexWait((void*)a, c, n, ms)) return 1; SetLastError(ERROR_TIMEOUT); return 0; }
DWORD WINAPI RtlRunOnceBeginInitialize(RTL_RUN_ONCE*, DWORD, PVOID*); DWORD WINAPI RtlRunOnceComplete(RTL_RUN_ONCE*, DWORD, PVOID); DWORD WINAPI RtlRunOnceExecuteOnce(RTL_RUN_ONCE*, PRTL_RUN_ONCE_INIT_FN, PVOID, PVOID*);
EXP BOOL WINAPI InitOnceBeginInitialize(LPINIT_ONCE o, DWORD f, PBOOL p, LPVOID *c) { DWORD r = RtlRunOnceBeginInitialize(o, f, c); if ((LONG)r < 0) { SetLastError(ERROR_GEN_FAILURE); return 0; } *p = r == 0x103; return 1; }
EXP BOOL WINAPI InitOnceComplete(LPINIT_ONCE o, DWORD f, LPVOID c) { return !RtlRunOnceComplete(o, f, c); }
EXP BOOL WINAPI InitOnceExecuteOnce(PINIT_ONCE o, PINIT_ONCE_FN f, PVOID p, LPVOID *c) { return !RtlRunOnceExecuteOnce(o, (PRTL_RUN_ONCE_INIT_FN)f, p, c); }

/* ==== exceptions ==== */
LPTOP_LEVEL_EXCEPTION_FILTER WINAPI RexTopFilter(LPTOP_LEVEL_EXCEPTION_FILTER, int);
EXP LPTOP_LEVEL_EXCEPTION_FILTER WINAPI SetUnhandledExceptionFilter(LPTOP_LEVEL_EXCEPTION_FILTER f) { return RexTopFilter(f, 1); }
EXP LONG WINAPI UnhandledExceptionFilter(EXCEPTION_POINTERS *p) { LPTOP_LEVEL_EXCEPTION_FILTER f = RexTopFilter(0, 0); if (f) return f(p); RexUnhandled(p->ExceptionRecord, p->ContextRecord); return 1; }
EXP void WINAPI RaiseException(DWORD code, DWORD fl, DWORD n, const ULONG_PTR *a) { EXCEPTION_RECORD r; u32 i; r.ExceptionCode = code; r.ExceptionFlags = fl & 1; r.ExceptionRecord = 0; r.ExceptionAddress = 0; r.NumberParameters = a ? (n > 15 ? 15 : n) : 0; for (i = 0; i < r.NumberParameters; i++) r.ExceptionInformation[i] = a[i]; RtlRaiseException(&r); }
EXP void WINAPI RaiseFailFastException(PEXCEPTION_RECORD r, PCONTEXT c, DWORD f) { EXCEPTION_RECORD x; CONTEXT y; (void)f; if (!r) { x.ExceptionCode = 0xC0000602; x.ExceptionFlags = 1; x.ExceptionAddress = 0; x.NumberParameters = 0; r = &x; } if (!c) { RtlCaptureContext(&y); c = &y; } RexUnhandled(r, c); }

/* ==== environment ==== */
LPWCH WINAPI GetEnvironmentStringsW(void);
/* ==== processors ==== */
void WINAPI GetSystemInfo(LPSYSTEM_INFO);
EXP BOOL WINAPI GetLogicalProcessorInformation(PSYSTEM_LOGICAL_PROCESSOR_INFORMATION p, PDWORD n)
{
    SYSTEM_INFO s; u32 i, need; GetSystemInfo(&s); need = (s.dwNumberOfProcessors + 1) * sizeof *p;
    if (*n < need) { *n = need; SetLastError(ERROR_INSUFFICIENT_BUFFER); return 0; } *n = need; for (i = 0; i < need; i++) ((u8*)p)[i] = 0;
    for (i = 0; i < s.dwNumberOfProcessors; i++) { p[i].ProcessorMask = 1ull << i; p[i].Relationship = RelationProcessorCore; } p[i].ProcessorMask = s.dwActiveProcessorMask; p[i].Relationship = RelationProcessorPackage; return 1;
}
EXP WORD WINAPI GetActiveProcessorGroupCount(void) { return 1; }
EXP DWORD WINAPI GetActiveProcessorCount(WORD g) { SYSTEM_INFO s; if (g && g != 0xffff) return 0; GetSystemInfo(&s); return s.dwNumberOfProcessors; }
EXP DWORD WINAPI GetMaximumProcessorCount(WORD g) { return GetActiveProcessorCount(g); }
EXP ULONGLONG WINAPI GetEnabledXStateFeatures(void) { return 3; }

/* (as exact as the counter of the system's clock is: no Windows this is for has a finer one that stops while it sleeps) */
BOOL WINAPI QueryUnbiasedInterruptTime(PULONGLONG); EXP void WINAPI QueryUnbiasedInterruptTimePrecise(PULONGLONG t) { if (!QueryUnbiasedInterruptTime(t)) *t = GetTickCount64() * 10000; }
/* ==== what a new process gets beside its start information.  Known here: the list of handles it inherits, the jobs it is put
   into, whether it may start others (REX64.EXE, r64sbx.c).  All others - another
   parent, protections, consoles - are refused, as by the systems that do not know them ==== */
u64 WINAPI RexMitigation(const void *w, u64 n);
typedef struct { u64 attr, size; void *p; } PTA; typedef struct { u32 mark, n, max, x; PTA a[1]; } PTL;
#undef InitializeProcThreadAttributeList
#undef UpdateProcThreadAttribute
#undef DeleteProcThreadAttributeList
EXP BOOL WINAPI InitializeProcThreadAttributeList(LPPROC_THREAD_ATTRIBUTE_LIST l, DWORD n, DWORD f, PSIZE_T z) { u64 need = 16 + (u64)n * sizeof(PTA); PTL *p = (PTL*)l; if (!z || f || n > 64) { SetLastError(ERROR_INVALID_PARAMETER); return 0; } if (!p || *z < need) { *z = need; SetLastError(ERROR_INSUFFICIENT_BUFFER); return 0; } p->mark = 0x4C415450; p->n = 0; p->max = n; p->x = 0; return 1; }
EXP BOOL WINAPI UpdateProcThreadAttribute(LPPROC_THREAD_ATTRIBUTE_LIST l, DWORD f, DWORD_PTR a, PVOID v, SIZE_T z, PVOID was, PSIZE_T rz)
{
    PTL *p = (PTL*)l; if (!p || p->mark != 0x4C415450 || f || was) { SetLastError(ERROR_INVALID_PARAMETER); return 0; } if (a == 0x20007) { if (!v || (z != 8 && z != 16)) { SetLastError(ERROR_BAD_LENGTH); return 0; } if (RexMitigation(v, z / 8)) { SetLastError(ERROR_INVALID_PARAMETER); return 0; } }
    if (a == 0x2001A && v && z == 4 && (*(u32*)v & ~1u)) { SetLastError(ERROR_NOT_SUPPORTED); return 0; }      /* parts of the kernel: transactions only */
    if (a != 0x20002 && a != 0x2000D && a != 0x2000E && a != 0x20007 && a != 0x2001A) { RexTrace("UpdateProcThreadAttribute: this one is refused", (u32)a); SetLastError(ERROR_NOT_SUPPORTED); return 0; }
    if (!v || !z || (a == 0x2000E ? z != 4 && z != 8 : a == 0x2001A ? z != 4 : z & 7)) { SetLastError(ERROR_BAD_LENGTH); return 0; } if (p->n == p->max) { SetLastError(ERROR_GEN_FAILURE); return 0; } p->a[p->n].attr = a; p->a[p->n].size = z; p->a[p->n++].p = v; return 1;
}
EXP void WINAPI DeleteProcThreadAttributeList(LPPROC_THREAD_ATTRIBUTE_LIST l) { if (l) ((PTL*)l)->mark = 0; }
/* ==== functions whose structures or arrays differ ==== */
typedef struct { DWORD dwSize, dwFileAttributes, dwFileFlags, dwSecurityQosFlags; LPSECURITY_ATTRIBUTES sa; HANDLE tmpl; } CF2;
HANDLE WINAPI CreateFileW(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE); HANDLE WINAPI CreateFileMappingW(HANDLE, LPSECURITY_ATTRIBUTES, DWORD, DWORD, DWORD, LPCWSTR);
EXP HANDLE WINAPI CreateFile2(LPCWSTR n, DWORD a, DWORD sh, DWORD d, LPCREATEFILE2_EXTENDED_PARAMETERS x) { CF2 *p = (void*)x; if (p && p->dwSize < sizeof *p) { SetLastError(ERROR_INVALID_PARAMETER); return INVALID_HANDLE_VALUE; } return CreateFileW(n, a, sh, p ? p->sa : 0, d, p ? (p->dwFileAttributes | p->dwFileFlags | p->dwSecurityQosFlags) : 0, p ? p->tmpl : 0); }
EXP HANDLE WINAPI CreateFileMappingFromApp(HANDLE f, PSECURITY_ATTRIBUTES s, ULONG pr, ULONG64 z, PCWSTR n) { return CreateFileMappingW(f, s, pr, (DWORD)(z >> 32), (DWORD)z, n); }
EXP HANDLE WINAPI PowerCreateRequest(PREASON_CONTEXT c) { SetLastError(ERROR_NOT_SUPPORTED); return INVALID_HANDLE_VALUE; }
BOOL WINAPI GetOverlappedResult(HANDLE, LPOVERLAPPED, LPDWORD, BOOL); DWORD WINAPI WaitForSingleObjectEx(HANDLE, DWORD, BOOL); BOOL WINAPI GetQueuedCompletionStatus(HANDLE, LPDWORD, PULONG_PTR, LPOVERLAPPED*, DWORD);
EXP BOOL WINAPI GetOverlappedResultEx(HANDLE h, LPOVERLAPPED o, LPDWORD n, DWORD ms, BOOL al)
{
    DWORD r; if (GetOverlappedResult(h, o, n, 0)) return 1; if (GetLastError() != ERROR_IO_INCOMPLETE || !ms) return 0;
    r = WaitForSingleObjectEx(o->hEvent ? o->hEvent : h, ms, al); if (r == WAIT_OBJECT_0) return GetOverlappedResult(h, o, n, 0); if (r != WAIT_FAILED) SetLastError(r); return 0;
}
EXP BOOL WINAPI GetQueuedCompletionStatusEx(HANDLE p, LPOVERLAPPED_ENTRY out, ULONG max, PULONG got, DWORD ms, BOOL al)
{
    struct { u64 key; OVERLAPPED *o; u64 st; DWORD n, x; } *e = (void*)out; ULONG k = 0; if (!out || !max || !got) { SetLastError(ERROR_INVALID_PARAMETER); return 0; } *got = 0;
    if (al && SleepEx(0, 1) == WAIT_IO_COMPLETION) { SetLastError(WAIT_IO_COMPLETION); return 0; }
    while (k < max) { DWORD n = 0; ULONG_PTR key = 0; OVERLAPPED *o = 0; BOOL r = GetQueuedCompletionStatus(p, &n, &key, &o, k ? 0 : ms); if (!r && !o) break; e[k].key = key; e[k].o = o; e[k].st = o ? o->Internal : 0; e[k].n = n; e[k].x = 0; k++; }
    *got = k; return k != 0;
}
LONG WINAPI NtQueryVirtualMemory(HANDLE, const void*, ULONG, void*, SIZE_T, SIZE_T*); ULONG WINAPI RtlNtStatusToDosError(LONG);
EXP SIZE_T WINAPI VirtualQueryEx(HANDLE h, LPCVOID a, PMEMORY_BASIC_INFORMATION b, SIZE_T n) { SIZE_T k = 0; LONG r = NtQueryVirtualMemory(h, a, 0, b, n, &k); if (r < 0) { SetLastError(RtlNtStatusToDosError(r)); return 0; } return k; }
static WCHAR *a2w(LPCSTR s) { WCHAR *w; int n; if (!s) return 0; n = MultiByteToWideChar(CP_ACP, 0, s, -1, 0, 0); w = HeapAlloc(GetProcessHeap(), 0, 2 * n + 2); if (w) MultiByteToWideChar(CP_ACP, 0, s, -1, w, n); return w; }
BOOL WINAPI CreateProcessW(LPCWSTR, LPWSTR, LPSECURITY_ATTRIBUTES, LPSECURITY_ATTRIBUTES, BOOL, DWORD, LPVOID, LPCWSTR, LPSTARTUPINFOW, LPPROCESS_INFORMATION);
EXP BOOL WINAPI CreateProcessA(LPCSTR app, LPSTR cmd, LPSECURITY_ATTRIBUTES a, LPSECURITY_ATTRIBUTES b, BOOL inh, DWORD f, LPVOID env, LPCSTR dir, LPSTARTUPINFOA si, LPPROCESS_INFORMATION pi)
{
    STARTUPINFOEXW x; WCHAR *t[5]; BOOL r; DWORD e; int i; RtlMoveMemory(&x, si, (f & EXTENDED_STARTUPINFO_PRESENT) && si->cb == sizeof x ? sizeof x : sizeof *si);
    t[0] = a2w(app); t[1] = a2w(cmd); t[2] = a2w(dir); t[3] = a2w(si->lpDesktop); t[4] = a2w(si->lpTitle); x.StartupInfo.lpDesktop = t[3]; x.StartupInfo.lpTitle = t[4]; x.StartupInfo.lpReserved = 0; r = CreateProcessW(t[0], t[1], a, b, inh, f, env, t[2], &x.StartupInfo, pi); e = GetLastError();
    for (i = 0; i < 5; i++) if (t[i]) HeapFree(GetProcessHeap(), 0, t[i]); SetLastError(e); return r;
}
#include "heap.c"
#include "files.c"
#include "strings.c"
#include "tpool.c"
#include "fiber.c"
BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID r) { (void)h; (void)r; if (why == 1) { InitializeCriticalSectionAndSpinCount(&tcs, 0); InitializeCriticalSectionAndSpinCount(&hcs, 0); InitializeCriticalSectionAndSpinCount(&tp, 0); } if (why == 3) fls_end(); return 1; }
