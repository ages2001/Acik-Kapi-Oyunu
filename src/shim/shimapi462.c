/*
 * shimapi462.c - RetroExtender shim, batch 462: names of NTDLL that came with Windows XP to 7
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Programs of today import some of these by name (e3k's Firefox 153 for Windows 7: mozglue.dll and NtSetEventBoostPriority), and
 * an older Windows does not start them.  Where KERNEL32 or ADVAPI32 has the same under another name the export goes to REXSHIM's
 * function of that name (exports.txt); here are those that answer in another way, with a status.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#define REXAPI
typedef LONG ST462; typedef struct { USHORT len, max; void *buf; } US462;
#define OK462 0L
#define BADPAR462 ((ST462)0xC000000DL)
static FARPROC nt462(const char *n) { HMODULE m = GetModuleHandleA("NTDLL.DLL"); return m ? GetProcAddress(m, n) : NULL; }
/* the usual refusals of the functions underneath */
static ST462 stat462(DWORD e)
{
    switch (e) {
    case 0: return (ST462)0xC0000001L;
    case ERROR_INVALID_HANDLE: return (ST462)0xC0000008L; case ERROR_ACCESS_DENIED: return (ST462)0xC0000022L; case ERROR_NOT_ENOUGH_MEMORY: return (ST462)0xC0000017L;
    case ERROR_INVALID_PARAMETER: return BADPAR462; case ERROR_NOT_FOUND: return (ST462)0xC0000225L; case ERROR_INSUFFICIENT_BUFFER: return (ST462)0xC0000023L;
    case ERROR_CALL_NOT_IMPLEMENTED: return (ST462)0xC0000002L; case ERROR_NOT_SUPPORTED: return (ST462)0xC00000BBL;
    }
    return (ST462)0xC0000001L;
}

/* sets the event, and the thread it wakes gets a push in its priority.  The push is all that is lost: the event is set, and who
 * waits comes back (the scheduler of the older Windows raises a thread whose wait is over by itself, by less) */
REXAPI ST462 WINAPI rex_NtSetEventBoostPriority(HANDLE ev)
{
    typedef ST462 (NTAPI *P)(HANDLE, PLONG); P f = (P)nt462("NtSetEvent");
    return f ? f(ev, NULL) : SetEvent(ev) ? OK462 : stat462(GetLastError());
}
BOOL WINAPI rex_IsProcessInJob(HANDLE proc, HANDLE job, PBOOL res);
REXAPI ST462 WINAPI rex_NtIsProcessInJob(HANDLE proc, HANDLE job) { BOOL in = FALSE; if (!rex_IsProcessInJob(proc, job, &in)) return stat462(GetLastError()); return in ? 0x124L : 0x123L; }
BOOL WINAPI rex_CancelSynchronousIo(HANDLE thread);
REXAPI ST462 WINAPI rex_NtCancelSynchronousIoFile(HANDLE thread, void *which, ULONG_PTR *io)
{
    ST462 s; if (which) return (ST462)0xC00000BBL;                    /* one request among several: not told apart here */
    s = rex_CancelSynchronousIo(thread) ? OK462 : stat462(GetLastError()); if (io) { io[0] = (ULONG_PTR)s; io[1] = 0; } return s;
}
BOOL WINAPI rex_CompareObjectHandles(HANDLE a, HANDLE b);
REXAPI ST462 WINAPI rex_NtCompareObjects(HANDLE a, HANDLE b) { return rex_CompareObjectHandles(a, b) ? OK462 : (ST462)0xC00001ACL /* STATUS_NOT_SAME_OBJECT */; }

/* ---- strings ---- */
REXAPI ST462 WINAPI rex_RtlInitUnicodeStringEx(US462 *u, const WCHAR *s)
{
    int n = s ? lstrlenW(s) : 0; if (n > 0x7FFE) return (ST462)0xC0000106L /* STATUS_NAME_TOO_LONG */;
    u->len = (USHORT)(n * 2); u->max = (USHORT)(s ? n * 2 + 2 : 0); u->buf = (void *)s; return OK462;
}
REXAPI ST462 WINAPI rex_RtlInitAnsiStringEx(US462 *u, const char *s)
{
    int n = s ? lstrlenA(s) : 0; if (n > 0xFFFE) return (ST462)0xC0000106L;
    u->len = (USHORT)n; u->max = (USHORT)(s ? n + 1 : 0); u->buf = (void *)s; return OK462;
}
/* UTF-16 to UTF-8 and back; without a buffer: the length.  0x107: something was not right and became U+FFFD; C0000023: it does not fit */
#define SOME462 0x00000107L
#define SMALL462 ((ST462)0xC0000023L)
REXAPI ST462 WINAPI rex_RtlUnicodeToUTF8N(char *o, ULONG cap, ULONG *got, const WCHAR *s, ULONG bytes)
{
    ULONG i, n = bytes / 2, at = 0; ST462 st = OK462; BYTE b[4]; int k, j; DWORD c;
    if (!s) return (ST462)0xC00000F2L /* STATUS_INVALID_PARAMETER_4 */; if (!o && !got) return BADPAR462; if (o && (bytes & 1)) return (ST462)0xC00000F3L;
    for (i = 0; i < n; i++) {
        c = s[i];
        if (c >= 0xD800 && c < 0xE000) { if (c < 0xDC00 && i + 1 < n && s[i + 1] >= 0xDC00 && s[i + 1] < 0xE000) c = 0x10000 + ((c - 0xD800) << 10) + (s[++i] - 0xDC00); else { c = 0xFFFD; st = SOME462; } }
        if (c < 0x80) { b[0] = (BYTE)c; k = 1; } else if (c < 0x800) { b[0] = (BYTE)(0xC0 | c >> 6); b[1] = (BYTE)(0x80 | (c & 63)); k = 2; }
        else if (c < 0x10000) { b[0] = (BYTE)(0xE0 | c >> 12); b[1] = (BYTE)(0x80 | (c >> 6 & 63)); b[2] = (BYTE)(0x80 | (c & 63)); k = 3; }
        else { b[0] = (BYTE)(0xF0 | c >> 18); b[1] = (BYTE)(0x80 | (c >> 12 & 63)); b[2] = (BYTE)(0x80 | (c >> 6 & 63)); b[3] = (BYTE)(0x80 | (c & 63)); k = 4; }
        if (o) { if (at + (ULONG)k > cap) { st = SMALL462; break; } for (j = 0; j < k; j++) o[at + (ULONG)j] = (char)b[j]; }
        at += (ULONG)k;
    }
    if (got) *got = at; return st;
}
REXAPI ST462 WINAPI rex_RtlUTF8ToUnicodeN(WCHAR *o, ULONG cap, ULONG *got, const char *s, ULONG n)
{
    ULONG i = 0, at = 0; ST462 st = OK462; const BYTE *p = (const BYTE *)s;
    if (!s) return (ST462)0xC00000F2L; if (!o && !got) return BADPAR462; cap /= 2;
    while (i < n) {
        DWORD c = p[i++], lo = 0x80, hi = 0xBF; int more, u;
        if (c < 0x80) more = 0; else if (c >= 0xC2 && c < 0xE0) { more = 1; c &= 31; } else if (c >= 0xE0 && c < 0xF0) { more = 2; if (c == 0xE0) lo = 0xA0; if (c == 0xED) hi = 0x9F; c &= 15; }
        else if (c >= 0xF0 && c < 0xF5) { more = 3; if (c == 0xF0) lo = 0x90; if (c == 0xF4) hi = 0x8F; c &= 7; } else { more = 0; c = 0xFFFD; st = SOME462; }
        while (more) { if (i >= n || p[i] < lo || p[i] > hi) { c = 0xFFFD; st = SOME462; break; } c = c << 6 | (p[i++] & 63); lo = 0x80; hi = 0xBF; more--; }
        u = c > 0xFFFF ? 2 : 1;
        if (o) { if (at + (ULONG)u > cap) { st = SMALL462; break; } if (u == 2) { o[at] = (WCHAR)(0xD7C0 + (c >> 10)); o[at + 1] = (WCHAR)(0xDC00 + (c & 1023)); } else o[at] = (WCHAR)c; }
        at += (ULONG)u;
    }
    if (got) *got = at * 2; return st;
}
/* env NULL: the program's own; lengths in letters, without the zero */
REXAPI ST462 WINAPI rex_RtlQueryEnvironmentVariable(const WCHAR *env, const WCHAR *name, SIZE_T nlen, WCHAR *val, SIZE_T vlen, SIZE_T *got)
{
    typedef ST462 (NTAPI *P)(const WCHAR *, US462 *, US462 *); P f = (P)nt462("RtlQueryEnvironmentVariable_U"); US462 n, v; ST462 s;
    if (!f) return (ST462)0xC0000002L; if (nlen > 0x7FFE) return BADPAR462; if (vlen > 0x7FFF) vlen = 0x7FFF;
    n.len = n.max = (USHORT)(nlen * 2); n.buf = (void *)name; v.len = 0; v.max = (USHORT)(vlen * 2); v.buf = val;
    s = f(env, &n, &v); if (got) *got = v.len / 2 + (s < 0 && (DWORD)s == 0xC0000023UL ? 1 : 0); return s;
}

/* ---- the rest of what a run-time library asks for ---- */
DWORD WINAPI rex_FlsAlloc(PVOID cb); BOOL WINAPI rex_FlsFree(DWORD i); PVOID WINAPI rex_FlsGetValue(DWORD i); BOOL WINAPI rex_FlsSetValue(DWORD i, PVOID v);
REXAPI ST462 WINAPI rex_RtlFlsAlloc(PVOID cb, ULONG *i) { DWORD n = rex_FlsAlloc(cb); if (n == 0xFFFFFFFFUL) return (ST462)0xC0000017L; *i = n; return OK462; }
REXAPI ST462 WINAPI rex_RtlFlsFree(ULONG i) { return rex_FlsFree(i) ? OK462 : BADPAR462; }
REXAPI ST462 WINAPI rex_RtlFlsGetValue(ULONG i, PVOID *v) { DWORD e; SetLastError(0); *v = rex_FlsGetValue(i); e = GetLastError(); return e ? BADPAR462 : OK462; }
REXAPI ST462 WINAPI rex_RtlFlsSetValue(ULONG i, PVOID v) { return rex_FlsSetValue(i, v) ? OK462 : BADPAR462; }
BOOL WINAPI rex_IsProcessorFeaturePresent(DWORD n);
REXAPI BOOLEAN WINAPI rex_RtlIsProcessorFeaturePresent(DWORD n) { return (BOOLEAN)(rex_IsProcessorFeaturePresent(n) != 0); }
BOOL WINAPI rex_InitializeCriticalSectionEx(LPCRITICAL_SECTION cs, DWORD spin, DWORD flags);
REXAPI ST462 WINAPI rex_RtlInitializeCriticalSectionEx(LPCRITICAL_SECTION cs, DWORD spin, DWORD flags) { return rex_InitializeCriticalSectionEx(cs, spin, flags) ? OK462 : stat462(GetLastError()); }
REXAPI BOOL WINAPI rex_RtlIsCriticalSectionLocked(LPCRITICAL_SECTION cs) { return cs->RecursionCount != 0; }
REXAPI BOOL WINAPI rex_RtlIsCriticalSectionLockedByThread(LPCRITICAL_SECTION cs) { return cs->OwningThread == (HANDLE)(ULONG_PTR)GetCurrentThreadId() && cs->RecursionCount != 0; }
REXAPI void WINAPI rex_RtlSetUnhandledExceptionFilter(LPTOP_LEVEL_EXCEPTION_FILTER f) { SetUnhandledExceptionFilter(f); }
void WINAPI rex_GetSystemTimePreciseAsFileTime(LPFILETIME t);
REXAPI LONGLONG WINAPI rex_RtlGetSystemTimePrecise(void) { union { FILETIME f; LONGLONG q; } t; rex_GetSystemTimePreciseAsFileTime(&t.f); return t.q; }
REXAPI ULONG WINAPI rex_RtlRandomEx(ULONG *seed)                       /* a number from 0 to 7FFFFFFEh, the next seed in *seed */
{
    typedef ULONG (NTAPI *P)(ULONG *); P f = (P)nt462("RtlRandom");
    if (f) return f(seed);
    *seed = (ULONG)(((ULONGLONG)*seed * 0x7FFFFFEDUL + 0x7FFFFFC3UL) % 0x7FFFFFFFUL); return *seed;
}
REXAPI void WINAPI rex_RtlCopyMemory(void *d, const void *s, SIZE_T n) { memmove(d, s, n); }
BOOL WINAPI rex_HeapSetInformation(HANDLE h, int c, PVOID p, SIZE_T n); BOOL WINAPI rex_HeapQueryInformation(HANDLE h, int c, PVOID p, SIZE_T n, SIZE_T *got);
REXAPI ST462 WINAPI rex_RtlSetHeapInformation(HANDLE h, int c, PVOID p, SIZE_T n) { return rex_HeapSetInformation(h, c, p, n) ? OK462 : stat462(GetLastError()); }
REXAPI ST462 WINAPI rex_RtlQueryHeapInformation(HANDLE h, int c, PVOID p, SIZE_T n, SIZE_T *got) { return rex_HeapQueryInformation(h, c, p, n, got) ? OK462 : stat462(GetLastError()); }
BOOL WINAPI rex_ActivateActCtx(HANDLE h, ULONG_PTR *ck); BOOL WINAPI rex_DeactivateActCtx(DWORD fl, ULONG_PTR ck); BOOL WINAPI rex_GetCurrentActCtx(HANDLE *h);
REXAPI ST462 WINAPI rex_RtlActivateActivationContext(ULONG fl, HANDLE h, ULONG_PTR *ck) { (void)fl; return rex_ActivateActCtx(h, ck) ? OK462 : stat462(GetLastError()); }
REXAPI ST462 WINAPI rex_RtlDeactivateActivationContext(ULONG fl, ULONG_PTR ck) { return rex_DeactivateActCtx(fl, ck) ? OK462 : stat462(GetLastError()); }
REXAPI ST462 WINAPI rex_RtlGetActiveActivationContext(HANDLE *h) { return rex_GetCurrentActCtx(h) ? OK462 : stat462(GetLastError()); }
/* a 32-bit Windows has no second system folder to be led to */
REXAPI ST462 WINAPI rex_RtlWow64EnableFsRedirection(BOOLEAN on) { (void)on; return (ST462)0xC0000002L; }
REXAPI ST462 WINAPI rex_RtlWow64EnableFsRedirectionEx(ULONG off, ULONG *was) { (void)off; if (was) *was = 0; return (ST462)0xC0000002L; }
/* Microsoft's statistics on how programs are used: nobody takes part here, and nothing is written down */
REXAPI BOOL WINAPI rex_WinSqmIsOptedIn(void) { return FALSE; }

/* Windows XP's kernel gives an open key another name.  An older one cannot, and a copy under the new name would leave the caller's
 * handle on a key that is gone: refused (e3k's Firefox 164 imports it by name; ADVAPI32's RegRenameKey, which gets the key's
 * place in words, is done by copying: shimapi211.c) */
REXAPI ST462 WINAPI rex_NtRenameKey(HANDLE key, US462 *name)
{
    typedef ST462 (NTAPI *P)(HANDLE, US462 *); P f = (P)nt462("NtRenameKey");
    return f ? f(key, name) : (ST462)0xC00000BBL;
}
