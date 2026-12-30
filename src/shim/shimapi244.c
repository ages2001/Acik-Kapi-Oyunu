/*
 * RetroExtender - REXSHIM batch 244: NTDLL on the systems based on DOS
 *
 * Copyright (C) 2026 Retro Driver Consortium; initial development by ages2001
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License version 2 as published
 * by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY
 * or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
 * for more details.
 *
 * Every Windows NT has these functions in its NTDLL.DLL and keeps them;
 * Windows 95, 98 and ME have a small NTDLL.DLL with the heap and a few
 * others.  A program that is bound to one of them does not start there, and a
 * packed one ends without a word: the start code of UPX looks every imported
 * function up and calls ExitProcess when one is missing (measured on
 * Windows 95 with Rufus 4.16: seven of its 34 NTDLL functions).
 *
 * They are made of KERNEL32's here.  What these systems do not have at all -
 * access tokens, privileges, security of files, extended attributes - is
 * answered with STATUS_NOT_SUPPORTED, STATUS_NOT_IMPLEMENTED,
 * STATUS_NO_TOKEN, STATUS_EAS_NOT_SUPPORTED.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "rexlegacy.h"
#include "shimhost.h"

#define REXAPI
typedef struct { USHORT n, max; WCHAR *s; } US244;
typedef struct { USHORT n, max; char *s; } AS244;
typedef struct { ULONG len; HANDLE root; const US244 *name; ULONG attr; PVOID sd, qos; } OA244;
typedef struct { LONG Status; ULONG_PTR Information; } IOSB244;

#define S_OK244        0L
#define S_FAIL244      ((LONG)0xC0000001UL)
#define S_NOTIMPL244   ((LONG)0xC0000002UL)
#define S_CLASS244     ((LONG)0xC0000003UL)
#define S_LENGTH244    ((LONG)0xC0000004UL)
#define S_PARAM244     ((LONG)0xC000000DUL)
#define S_NOMEM244     ((LONG)0xC0000017UL)
#define S_SMALL244     ((LONG)0xC0000023UL)
#define S_BADNAME244   ((LONG)0xC0000033UL)
#define S_NOEAS244     ((LONG)0xC000004FUL)
#define S_NOTOKEN244   ((LONG)0xC000007CUL)
#define S_NOTSUP244    ((LONG)0xC00000BBUL)
#define S_OVER244      ((LONG)0x80000005UL)
#define S_NOMORE244    ((LONG)0x8000001AUL)

static LONG err244(DWORD e)
{
    static const struct { WORD e; DWORD s; } T[] = { { 1, 0xC0000002UL }, { 2, 0xC0000034UL }, { 3, 0xC000003AUL }, { 5, 0xC0000022UL }, { 6, 0xC0000008UL }, { 8, 0xC0000017UL }, { 14, 0xC0000017UL },
        { 32, 0xC0000043UL }, { 33, 0xC0000055UL }, { 50, 0xC00000BBUL }, { 80, 0xC0000035UL }, { 87, 0xC000000DUL }, { 120, 0xC0000002UL }, { 122, 0xC0000023UL }, { 126, 0xC0000135UL }, { 127, 0xC0000139UL },
        { 158, 0xC000007EUL }, { 183, 0xC0000035UL }, { 234, 0x80000005UL }, { 259, 0x8000001AUL }, { 288, 0xC0000046UL }, { 298, 0xC0000047UL }, { 487, 0xC0000018UL } };
    int i;
    for (i = 0; i < (int)(sizeof T / sizeof T[0]); i++) if (T[i].e == e) return (LONG)T[i].s;
    return S_FAIL244;
}
static LONG ok244(BOOL r) { return r ? S_OK244 : err244(GetLastError()); }
static void *mem244(SIZE_T n) { return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n); }
static int self244(HANDLE p) { return p == (HANDLE)(LONG_PTR)-1 || p == GetCurrentProcess(); }
static int ww244(const WCHAR *s) { int n = 0; if (s) while (s[n]) n++; return n; }

/* ---- files --------------------------------------------------------------------------- */
REXAPI LONG WINAPI rex_NtFlushBuffersFile(HANDLE h, IOSB244 *io) { LONG s = ok244(FlushFileBuffers(h)); if (io) { io->Status = s; io->Information = 0; } return s; }
REXAPI LONG WINAPI rex_NtQueryEaFile(HANDLE h, IOSB244 *io, PVOID b, ULONG n, BOOLEAN one, PVOID l, ULONG ln, PULONG ix, BOOLEAN again) { (void)h; (void)b; (void)n; (void)one; (void)l; (void)ln; (void)ix; (void)again; if (io) { io->Status = S_NOEAS244; io->Information = 0; } return S_NOEAS244; }
REXAPI LONG WINAPI rex_NtSetEaFile(HANDLE h, IOSB244 *io, PVOID b, ULONG n) { (void)h; (void)b; (void)n; if (io) { io->Status = S_NOEAS244; io->Information = 0; } return S_NOEAS244; }
REXAPI LONG WINAPI rex_NtQuerySecurityObject(HANDLE h, ULONG what, PVOID sd, ULONG n, PULONG need) { (void)h; (void)what; (void)sd; (void)n; if (need) *need = 0; return S_NOTSUP244; }
REXAPI LONG WINAPI rex_NtSetSecurityObject(HANDLE h, ULONG what, PVOID sd) { (void)h; (void)what; (void)sd; return S_NOTSUP244; }
REXAPI LONG WINAPI rex_NtLockFile(HANDLE h, HANDLE ev, PVOID apc, PVOID ctx, IOSB244 *io, LARGE_INTEGER *off, LARGE_INTEGER *len, ULONG key, BOOLEAN now, BOOLEAN excl)
{
    LONG s; (void)apc; (void)ctx; (void)key; (void)excl;      /* (only exclusive locks here) */
    if (!off || !len) return S_PARAM244;
    while ((s = ok244(LockFile(h, off->LowPart, (DWORD)off->HighPart, len->LowPart, (DWORD)len->HighPart))) == (LONG)0xC0000055UL && !now) Sleep(20);
    if (io) { io->Status = s; io->Information = 0; }
    if (ev && s >= 0) SetEvent(ev);
    return s;
}
REXAPI LONG WINAPI rex_NtUnlockFile(HANDLE h, IOSB244 *io, LARGE_INTEGER *off, LARGE_INTEGER *len, ULONG key)
{ LONG s; (void)key; if (!off || !len) return S_PARAM244; s = ok244(UnlockFile(h, off->LowPart, (DWORD)off->HighPart, len->LowPart, (DWORD)len->HighPart)); if (io) { io->Status = s; io->Information = 0; } return s; }

/* ---- access tokens: none (NtOpenProcessToken, NtOpenThreadToken: shimapi64.c) ------------------------------------------------------------- */
REXAPI LONG WINAPI rex_NtAdjustPrivilegesToken(HANDLE t, BOOLEAN off, PVOID n, ULONG cb, PVOID o, PULONG need) { (void)t; (void)off; (void)n; (void)cb; (void)o; if (need) *need = 0; return S_NOTIMPL244; }
REXAPI LONG WINAPI rex_NtQueryInformationToken(HANDLE t, ULONG c, PVOID b, ULONG n, PULONG need) { (void)t; (void)c; (void)b; (void)n; if (need) *need = 0; return S_NOTIMPL244; }
REXAPI LONG WINAPI rex_NtSetInformationToken(HANDLE t, ULONG c, PVOID b, ULONG n) { (void)t; (void)c; (void)b; (void)n; return S_NOTIMPL244; }
HANDLE rexsh_low_use(HANDLE t, HANDLE *mine); void rexsh_low_done(HANDLE mine);
REXAPI LONG WINAPI rex_NtDuplicateToken(HANDLE t, DWORD acc, const OA244 *oa, BOOLEAN eff, ULONG ty, HANDLE *o)
{   /* NT has it; a sandbox's low token is copied as the one that is held (shimapi463.c) */
    typedef LONG (WINAPI *P)(HANDLE, DWORD, const OA244 *, BOOLEAN, ULONG, HANDLE *); P f = (P)rexl_proc("NTDLL.DLL", "NtDuplicateToken"); HANDLE m, u; LONG st;
    if (!f) { if (o) *o = NULL; return S_NOTIMPL244; }
    u = rexsh_low_use(t, &m); if (!u && m) return (LONG)0xC0000022L; st = f(u, acc, oa, eff, ty, o); rexsh_low_done(m); return st;
}
REXAPI LONG WINAPI rex_NtPrivilegeCheck(HANDLE t, PVOID set, BOOLEAN *r) { (void)t; (void)set; if (r) *r = FALSE; return S_NOTIMPL244; }
REXAPI LONG WINAPI rex_NtAccessCheck(PVOID sd, HANDLE t, DWORD want, PVOID map, PVOID ps, PULONG pn, PULONG got, LONG *st) { (void)sd; (void)t; (void)want; (void)map; (void)ps; (void)pn; if (got) *got = 0; if (st) *st = S_NOTIMPL244; return S_NOTIMPL244; }
REXAPI LONG WINAPI rex_RtlAdjustPrivilege(ULONG p, BOOLEAN on, BOOLEAN th, BOOLEAN *was) { (void)p; (void)on; (void)th; if (was) *was = FALSE; return S_NOTIMPL244; }
REXAPI LONG WINAPI rex_NtAllocateLocallyUniqueId(LUID *l)
{ static LONG c; if (!l) return S_PARAM244; l->LowPart = (GetTickCount() << 8) ^ (GetCurrentProcessId() << 20) ^ (DWORD)(rexl_add(&c, 1) + 1000); l->HighPart = 0; return S_OK244; }

/* ---- events, mutexes, semaphores, sections ------------------------------------------- */
/* 1: a name in out, 0: none, below zero: a status.  \BaseNamedObjects\x, \Sessions\1\BaseNamedObjects\x are x. */
static LONG name244(const OA244 *oa, char *out, int cap)
{
    static const WCHAR B[] = L"\\BaseNamedObjects\\"; const WCHAR *s; int n, i, k;
    out[0] = 0;
    if (!oa || !oa->name || !oa->name->s || !oa->name->n) return 0;
    s = oa->name->s; n = oa->name->n / 2;
    if (s[0] == '\\') {
        for (i = 0; i + 18 <= n; i++) { for (k = 0; k < 18 && (s[i + k] | (s[i + k] < 128 ? 32 : 0)) == (B[k] | 32); k++) ; if (k == 18) break; }
        if (i + 18 > n) return S_BADNAME244;
        s += i + 18; n -= i + 18;
    }
    i = WideCharToMultiByte(CP_ACP, 0, s, n, out, cap - 1, NULL, NULL);
    if (i <= 0) return S_BADNAME244;
    out[i] = 0;
    return 1;
}
static SECURITY_ATTRIBUTES *sa244(const OA244 *oa, SECURITY_ATTRIBUTES *sa) { sa->nLength = sizeof *sa; sa->lpSecurityDescriptor = NULL; sa->bInheritHandle = oa && (oa->attr & 2); return sa; }
#define NAMED244(call) { char nm[MAX_PATH]; SECURITY_ATTRIBUTES sa; LONG k = name244(oa, nm, sizeof nm); HANDLE r; const char *name; (void)acc; if (!h) return S_PARAM244; *h = NULL; if (k < 0) return k; \
    name = k ? nm : NULL; sa244(oa, &sa); SetLastError(0); r = call; if (!r) return err244(GetLastError()); *h = r; return GetLastError() == ERROR_ALREADY_EXISTS ? 0x40000000L /* STATUS_OBJECT_NAME_EXISTS */ : S_OK244; }
REXAPI LONG WINAPI rex_NtCreateEvent(HANDLE *h, DWORD acc, const OA244 *oa, int type, BOOLEAN on) NAMED244(CreateEventA(&sa, type == 0, on, name))
REXAPI LONG WINAPI rex_NtOpenEvent(HANDLE *h, DWORD acc, const OA244 *oa) NAMED244(name ? OpenEventA(EVENT_ALL_ACCESS, sa.bInheritHandle, name) : NULL)
REXAPI LONG WINAPI rex_NtCreateMutant(HANDLE *h, DWORD acc, const OA244 *oa, BOOLEAN own) NAMED244(CreateMutexA(&sa, own, name))
REXAPI LONG WINAPI rex_NtOpenMutant(HANDLE *h, DWORD acc, const OA244 *oa) NAMED244(name ? OpenMutexA(MUTEX_ALL_ACCESS, sa.bInheritHandle, name) : NULL)
REXAPI LONG WINAPI rex_NtCreateSemaphore(HANDLE *h, DWORD acc, const OA244 *oa, LONG n, LONG max) NAMED244(CreateSemaphoreA(&sa, n, max, name))
REXAPI LONG WINAPI rex_NtOpenSemaphore(HANDLE *h, DWORD acc, const OA244 *oa) NAMED244(name ? OpenSemaphoreA(SEMAPHORE_ALL_ACCESS, sa.bInheritHandle, name) : NULL)
REXAPI LONG WINAPI rex_NtOpenSection(HANDLE *h, DWORD acc, const OA244 *oa) NAMED244(name ? OpenFileMappingA((acc & 2) ? FILE_MAP_WRITE : FILE_MAP_READ, sa.bInheritHandle, name) : NULL)
static LONG was244(HANDLE h) { return WaitForSingleObject(h, 0) == WAIT_OBJECT_0; }
REXAPI LONG WINAPI rex_NtSetEvent(HANDLE h, LONG *was) { if (was) *was = was244(h); return ok244(SetEvent(h)); }
REXAPI LONG WINAPI rex_NtResetEvent(HANDLE h, LONG *was) { if (was) *was = was244(h); return ok244(ResetEvent(h)); }
REXAPI LONG WINAPI rex_NtPulseEvent(HANDLE h, LONG *was) { if (was) *was = was244(h); return ok244(PulseEvent(h)); }
REXAPI LONG WINAPI rex_NtReleaseMutant(HANDLE h, LONG *was) { if (was) *was = 0; return ok244(ReleaseMutex(h)); }
REXAPI LONG WINAPI rex_NtReleaseSemaphore(HANDLE h, LONG n, LONG *was) { return ok244(ReleaseSemaphore(h, n, was)); }

/* ---- memory of this process ----------------------------------------------------------- */
REXAPI LONG WINAPI rex_NtAllocateVirtualMemory(HANDLE p, PVOID *base, ULONG_PTR zero, SIZE_T *size, ULONG type, ULONG prot)
{
    typedef LONG (WINAPI *PA)(HANDLE, PVOID *, ULONG_PTR, SIZE_T *, ULONG, ULONG); typedef LONG (WINAPI *PP)(HANDLE, PVOID *, SIZE_T *, ULONG, ULONG *); PA f = (PA)rexl_proc("NTDLL.DLL", "NtAllocateVirtualMemory");
    ULONG_PTR a; void *r;
    if (f && !(GetVersion() & 0x80000000UL)) {
        /* Windows NT 3.1 leaves pages that are committed already the protection they have and says that all is well (probe recommit; 3.51 does
         * as asked).  VirtualAlloc: rexcore.c */
        int again = base && *base && (type & MEM_COMMIT); LONG st = f(p, base, zero, size, type, prot);
        if (st >= 0 && again && LOBYTE(LOWORD(GetVersion())) == 3) { PP v = (PP)rexl_proc("NTDLL.DLL", "NtProtectVirtualMemory"); PVOID b = *base; SIZE_T n = *size; ULONG old = 0; if (v) v(p, &b, &n, prot, &old); }
        return st;
    }
    (void)zero;
    if (!base || !size || !*size) return S_PARAM244;
    if (!self244(p)) return S_NOTIMPL244;
    a = (ULONG_PTR)*base; r = VirtualAlloc(*base, *size, type & (MEM_COMMIT | MEM_RESERVE | MEM_TOP_DOWN), prot);
    if (!r) return err244(GetLastError());
    *size = (SIZE_T)(((a & 0xFFF) + *size + 0xFFF) & ~(SIZE_T)0xFFF); *base = r;
    return S_OK244;
}
REXAPI LONG WINAPI rex_NtFreeVirtualMemory(HANDLE p, PVOID *base, SIZE_T *size, ULONG type)
{ if (!base || !size) return S_PARAM244; if (!self244(p)) return S_NOTIMPL244; return ok244(VirtualFree(*base, (type & MEM_RELEASE) ? 0 : *size, type)); }
REXAPI LONG WINAPI rex_NtProtectVirtualMemory(HANDLE p, PVOID *base, SIZE_T *size, ULONG prot, ULONG *old)
{
    DWORD o = 0; ULONG_PTR a; SIZE_T n;
    if (!base || !size || !*size) return S_PARAM244;
    if (!self244(p)) return S_NOTIMPL244;
    a = (ULONG_PTR)*base & ~(ULONG_PTR)0xFFF; n = (SIZE_T)((((ULONG_PTR)*base + *size + 0xFFF) & ~(ULONG_PTR)0xFFF) - a);
    if (!VirtualProtect((void *)a, n, prot, &o)) return err244(GetLastError());
    *base = (void *)a; *size = n; if (old) *old = o;
    return S_OK244;
}
REXAPI LONG WINAPI rex_NtWriteVirtualMemory(HANDLE p, PVOID a, PVOID b, SIZE_T n, SIZE_T *done) { SIZE_T k = 0; BOOL r = WriteProcessMemory(p, a, b, n, &k); if (done) *done = k; return ok244(r); }
REXAPI LONG WINAPI rex_NtLockVirtualMemory(HANDLE p, PVOID *base, SIZE_T *size, ULONG o) { (void)o; if (!base || !size) return S_PARAM244; return self244(p) ? ok244(VirtualLock(*base, *size)) : S_NOTIMPL244; }
REXAPI LONG WINAPI rex_NtUnlockVirtualMemory(HANDLE p, PVOID *base, SIZE_T *size, ULONG o) { (void)o; if (!base || !size) return S_PARAM244; return self244(p) ? ok244(VirtualUnlock(*base, *size)) : S_NOTIMPL244; }
REXAPI LONG WINAPI rex_NtFlushInstructionCache(HANDLE p, PVOID b, SIZE_T n) { return ok244(FlushInstructionCache(p, b, n)); }

/* ---- processes and threads ------------------------------------------------------------- */
REXAPI LONG WINAPI rex_NtTerminateProcess(HANDLE p, LONG st) { return p ? ok244(TerminateProcess(p, (UINT)st)) : S_OK244; }
REXAPI LONG WINAPI rex_NtTerminateThread(HANDLE t, LONG st) { if (!t) ExitThread((DWORD)st); return ok244(TerminateThread(t, (DWORD)st)); }
REXAPI LONG WINAPI rex_NtGetContextThread(HANDLE t, CONTEXT *c) { return ok244(GetThreadContext(t, c)); }
REXAPI LONG WINAPI rex_NtSetContextThread(HANDLE t, const CONTEXT *c) { return ok244(SetThreadContext(t, c)); }
LONG rexsh_ntsetthread244(HANDLE t, ULONG cls, PVOID b, ULONG n)      /* NtSetInformationThread without the system's (shimapi232.c) */
{
    if (cls == 3) return b && n >= 4 ? ok244(SetThreadPriority(t, *(int *)b)) : S_LENGTH244;      /* ThreadBasePriority */
    if (cls == 4) return b && n >= 4 && (*(DWORD *)b & 1) ? S_OK244 : S_PARAM244;                  /* ThreadAffinityMask: there is one processor */
    if (cls == 5) return S_NOTIMPL244;                                                             /* ThreadImpersonationToken */
    return S_CLASS244;
}
REXAPI LONG WINAPI rex_RtlCreateUserThread(HANDLE p, PVOID sd, BOOLEAN susp, ULONG zero, SIZE_T res, SIZE_T com, PVOID start, PVOID arg, HANDLE *h, ULONG_PTR *cid)
{
    DWORD id = 0; HANDLE t; (void)sd; (void)zero; (void)res;
    if (!self244(p)) return S_NOTIMPL244;
    t = CreateThread(NULL, com, (LPTHREAD_START_ROUTINE)start, arg, susp ? CREATE_SUSPENDED : 0, &id);
    if (!t) return err244(GetLastError());
    if (cid) { cid[0] = GetCurrentProcessId(); cid[1] = id; }
    if (h) *h = t; else CloseHandle(t);
    return S_OK244;
}
REXAPI DWORD WINAPI rex_NtGetTickCount(void) { return GetTickCount(); }

/* ---- the registry ------------------------------------------------------------------------ */
typedef struct { LARGE_INTEGER t; ULONG title, n; WCHAR s[1]; } KB244;                              /* KeyBasicInformation */
REXAPI LONG WINAPI rex_NtEnumerateKey(HANDLE k, ULONG i, ULONG cls, PVOID b, ULONG n, PULONG need)
{
    char a[MAX_PATH + 1]; DWORD c = sizeof a; FILETIME ft; LONG e = RegEnumKeyExA((HKEY)k, i, a, &c, NULL, NULL, NULL, &ft); KB244 *o = (KB244 *)b; WCHAR w[MAX_PATH + 1]; ULONG w2, all;
    if (need) *need = 0;
    if (e) return err244((DWORD)e);
    if (cls != 0) return S_CLASS244;
    w2 = (ULONG)MultiByteToWideChar(CP_ACP, 0, a, (int)c, w, MAX_PATH) * 2; all = 16 + w2;
    if (need) *need = all;
    if (n < 16) return S_SMALL244;
    o->t.LowPart = ft.dwLowDateTime; o->t.HighPart = (LONG)ft.dwHighDateTime; o->title = 0; o->n = w2;
    memcpy(o->s, w, n - 16 < w2 ? n - 16 : w2);
    return n < all ? S_OVER244 : S_OK244;
}
REXAPI LONG WINAPI rex_NtEnumerateValueKey(HANDLE k, ULONG i, ULONG cls, PVOID b, ULONG n, PULONG need)
{   /* basic 0: title, type, name length, name; full 1: title, type, data offset, data length, name length, name, data; partial 2: title, type, data length, data */
    char a[MAX_PATH + 1]; DWORD c = sizeof a, ty = 0, cb = 0; BYTE *d = NULL, *x; LONG e = RegEnumValueA((HKEY)k, i, a, &c, NULL, &ty, NULL, &cb); WCHAR w[MAX_PATH + 1]; ULONG w2, all, off, at; DWORD *o = (DWORD *)b, h[5]; LONG st;
    if (need) *need = 0;
    if (e && e != ERROR_MORE_DATA) return err244((DWORD)e);
    if (cls > 2) return S_CLASS244;
    d = (BYTE *)mem244((SIZE_T)cb * 2 + 4); x = (BYTE *)mem244((SIZE_T)cb + 2); c = sizeof a;
    if (!d || !x) { if (d) HeapFree(GetProcessHeap(), 0, d); if (x) HeapFree(GetProcessHeap(), 0, x); return S_NOMEM244; }
    e = RegEnumValueA((HKEY)k, i, a, &c, NULL, &ty, x, &cb);
    if (!e) {
        if (ty == REG_SZ || ty == REG_EXPAND_SZ || ty == REG_MULTI_SZ) cb = cb ? (DWORD)MultiByteToWideChar(CP_ACP, 0, (char *)x, (int)cb, (WCHAR *)d, (int)cb + 1) * 2 : 0; else memcpy(d, x, cb);
        w2 = (ULONG)MultiByteToWideChar(CP_ACP, 0, a, (int)c, w, MAX_PATH) * 2;
        h[0] = 0; h[1] = ty; off = (20 + w2 + 7) & ~7UL;
        if (cls == 0) { h[2] = w2; at = 12; all = 12 + w2; } else if (cls == 1) { h[2] = off; h[3] = cb; h[4] = w2; at = 20; all = off + cb; } else { h[2] = cb; at = 12; all = 12 + cb; }
        if (need) *need = all;
        if (n < at) st = S_SMALL244;
        else {
            memcpy(o, h, at);
            if (cls == 2) memcpy((BYTE *)b + 12, d, n - 12 < cb ? n - 12 : cb); else memcpy((BYTE *)b + at, w, n - at < w2 ? n - at : w2);
            if (cls == 1 && n > off) memcpy((BYTE *)b + off, d, n - off < cb ? n - off : cb);
            st = n < all ? S_OVER244 : S_OK244;
        }
    } else st = err244((DWORD)e);
    HeapFree(GetProcessHeap(), 0, d); HeapFree(GetProcessHeap(), 0, x);
    return st;
}
REXAPI LONG WINAPI rex_NtDeleteValueKey(HANDLE k, const US244 *v)
{ char a[MAX_PATH + 1]; int n = v && v->n ? WideCharToMultiByte(CP_ACP, 0, v->s, v->n / 2, a, MAX_PATH, NULL, NULL) : 0; LONG e; a[n] = 0; e = RegDeleteValueA((HKEY)k, a); return e ? err244((DWORD)e) : S_OK244; }
REXAPI LONG WINAPI rex_NtFlushKey(HANDLE k) { LONG e = RegFlushKey((HKEY)k); return e ? err244((DWORD)e) : S_OK244; }

/* ---- memory and strings ------------------------------------------------------------------- */
REXAPI void WINAPI rex_RtlMoveMemory(void *d, const void *s, SIZE_T n) { memmove(d, s, n); }
REXAPI void WINAPI rex_RtlFillMemory(void *d, SIZE_T n, BYTE c) { memset(d, c, n); }
REXAPI void WINAPI rex_RtlZeroMemory(void *d, SIZE_T n) { memset(d, 0, n); }
REXAPI void WINAPI rex_RtlFillMemoryUlong(ULONG *d, SIZE_T n, ULONG v) { for (n /= 4; n; n--) *d++ = v; }
REXAPI SIZE_T WINAPI rex_RtlCompareMemoryUlong(const ULONG *d, SIZE_T n, ULONG v) { SIZE_T i; for (i = 0; i < n / 4 && d[i] == v; i++) ; return i * 4; }
static WCHAR up244(WCHAR c)                                 /* upper case: ASCII here, the rest from the system */
{
    char a[4], b[4]; WCHAR w = c; int n;
    if (c < 0x80) return c >= 'a' && c <= 'z' ? (WCHAR)(c - 32) : c;
    n = WideCharToMultiByte(CP_ACP, 0, &c, 1, a, 3, NULL, NULL); if (n < 1 || n > 2) return c;
    a[n] = 0; if (!MultiByteToWideChar(CP_ACP, 0, a, n, &w, 1) || w != c) return c;      /* (no character of the code page) */
    memcpy(b, a, (size_t)n); CharUpperBuffA(b, (DWORD)n);
    if (!MultiByteToWideChar(CP_ACP, 0, b, n, &w, 1)) return c;
    return w;
}
REXAPI WCHAR WINAPI rex_RtlUpcaseUnicodeChar(WCHAR c) { return up244(c); }
REXAPI char WINAPI rex_RtlUpperChar(char c) { return c >= 'a' && c <= 'z' ? (char)(c - 32) : c; }
REXAPI void WINAPI rex_RtlCopyUnicodeString(US244 *d, const US244 *s) { USHORT n; if (!s) { d->n = 0; return; } n = s->n < d->max ? s->n : d->max; memmove(d->s, s->s, n); d->n = n; if ((ULONG)n + 2 <= d->max) d->s[n / 2] = 0; }
REXAPI void WINAPI rex_RtlCopyString(AS244 *d, const AS244 *s) { USHORT n; if (!s) { d->n = 0; return; } n = s->n < d->max ? s->n : d->max; memmove(d->s, s->s, n); d->n = n; }
REXAPI void WINAPI rex_RtlUpperString(AS244 *d, const AS244 *s) { USHORT i, n = s->n < d->max ? s->n : d->max; for (i = 0; i < n; i++) d->s[i] = rex_RtlUpperChar(s->s[i]); d->n = n; }
static LONG app244(US244 *d, const WCHAR *s, ULONG n) { if (!n) return S_OK244; if ((ULONG)d->n + n > d->max) return S_SMALL244; memmove((BYTE *)d->s + d->n, s, n); d->n = (USHORT)(d->n + n); if ((ULONG)d->n + 2 <= d->max) d->s[d->n / 2] = 0; return S_OK244; }
REXAPI LONG WINAPI rex_RtlAppendUnicodeToString(US244 *d, const WCHAR *s) { return app244(d, s, (ULONG)ww244(s) * 2); }
REXAPI LONG WINAPI rex_RtlAppendUnicodeStringToString(US244 *d, const US244 *s) { return app244(d, s->s, s->n); }
REXAPI LONG WINAPI rex_RtlAppendAsciizToString(AS244 *d, const char *s) { ULONG n = s ? (ULONG)lstrlenA(s) : 0; if ((ULONG)d->n + n > d->max) return S_SMALL244; if (n) memmove(d->s + d->n, s, n); d->n = (USHORT)(d->n + n); return S_OK244; }
REXAPI LONG WINAPI rex_RtlAppendStringToString(AS244 *d, const AS244 *s) { if ((ULONG)d->n + s->n > d->max) return S_SMALL244; if (s->n) memmove(d->s + d->n, s->s, s->n); d->n = (USHORT)(d->n + s->n); return S_OK244; }
REXAPI BOOLEAN WINAPI rex_RtlCreateUnicodeString(US244 *d, const WCHAR *s)
{ ULONG n = (ULONG)ww244(s) * 2; if (n > 0xFFFC) return FALSE; d->s = (WCHAR *)mem244(n + 2); if (!d->s) return FALSE; memcpy(d->s, s, n); d->n = (USHORT)n; d->max = (USHORT)(n + 2); return TRUE; }
REXAPI void WINAPI rex_RtlEraseUnicodeString(US244 *s) { if (s->s && s->max) memset(s->s, 0, s->max); s->n = 0; }
REXAPI BOOLEAN WINAPI rex_RtlPrefixUnicodeString(const US244 *p, const US244 *s, BOOLEAN ci)
{ int i, n = p->n / 2; if (p->n > s->n) return FALSE; for (i = 0; i < n; i++) if (p->s[i] != s->s[i] && !(ci && up244(p->s[i]) == up244(s->s[i]))) return FALSE; return TRUE; }
REXAPI BOOLEAN WINAPI rex_RtlPrefixString(const AS244 *p, const AS244 *s, BOOLEAN ci)
{ int i; if (p->n > s->n) return FALSE; for (i = 0; i < p->n; i++) if (p->s[i] != s->s[i] && !(ci && rex_RtlUpperChar(p->s[i]) == rex_RtlUpperChar(s->s[i]))) return FALSE; return TRUE; }
REXAPI LONG WINAPI rex_RtlUpcaseUnicodeString(US244 *d, const US244 *s, BOOLEAN alloc)
{
    int i;
    if (alloc) { d->s = (WCHAR *)mem244((SIZE_T)s->n + 2); if (!d->s) return S_NOMEM244; d->max = s->n; } else if (s->n > d->max) return S_OVER244;
    for (i = 0; i < s->n / 2; i++) d->s[i] = up244(s->s[i]);
    d->n = s->n;
    return S_OK244;
}
REXAPI void WINAPI rex_RtlFreeAnsiString(AS244 *s) { if (s && s->s) { HeapFree(GetProcessHeap(), 0, s->s); s->s = NULL; s->n = s->max = 0; } }
REXAPI void WINAPI rex_RtlFreeOemString(AS244 *s) { rex_RtlFreeAnsiString(s); }
/* between UTF-16 and a code page */
static LONG tomb244(UINT cp, AS244 *d, const US244 *s, BOOLEAN alloc, int up)
{
    US244 u; LONG st = S_OK244; int n;
    u = *s; if (up) { st = rex_RtlUpcaseUnicodeString(&u, s, TRUE); if (st < 0) return st; }
    n = s->n ? WideCharToMultiByte(cp, 0, u.s, s->n / 2, NULL, 0, NULL, NULL) : 0;
    if (n > 0xFFFE) st = (LONG)0xC00000F0UL;
    else if (alloc) { d->s = (char *)mem244((SIZE_T)n + 1); d->max = (USHORT)(n + 1); if (!d->s) st = S_NOMEM244; } else if (n + 1 > d->max) st = S_OVER244;
    if (st >= 0) { if (n) WideCharToMultiByte(cp, 0, u.s, s->n / 2, d->s, n, NULL, NULL); d->s[n] = 0; d->n = (USHORT)n; }
    if (up) HeapFree(GetProcessHeap(), 0, u.s);
    return st;
}
static LONG towc244(UINT cp, US244 *d, const AS244 *s, BOOLEAN alloc)
{
    int n = s->n ? MultiByteToWideChar(cp, 0, s->s, s->n, NULL, 0) * 2 : 0;
    if (n > 0xFFFC) return (LONG)0xC00000F0UL;
    if (alloc) { d->s = (WCHAR *)mem244((SIZE_T)n + 2); if (!d->s) return S_NOMEM244; d->max = (USHORT)(n + 2); } else if (n + 2 > d->max) return S_OVER244;
    if (n) MultiByteToWideChar(cp, 0, s->s, s->n, d->s, n / 2);
    d->s[n / 2] = 0; d->n = (USHORT)n;
    return S_OK244;
}
REXAPI LONG WINAPI rex_RtlUnicodeStringToOemString(AS244 *d, const US244 *s, BOOLEAN a) { return tomb244(CP_OEMCP, d, s, a, 0); }
/* Windows 98's NTDLL has these two in a small form: no length in the answer, no end mark, no memory of its own ("int 3"), letters above 127 cut or stretched */
REXAPI LONG WINAPI rex_RtlAnsiStringToUnicodeString(US244 *d, const AS244 *s, BOOLEAN a) { return towc244(CP_ACP, d, s, a); }
REXAPI LONG WINAPI rex_RtlUnicodeStringToAnsiString(AS244 *d, const US244 *s, BOOLEAN a) { return tomb244(CP_ACP, d, s, a, 0); }
REXAPI LONG WINAPI rex_RtlUpcaseUnicodeStringToAnsiString(AS244 *d, const US244 *s, BOOLEAN a) { return tomb244(CP_ACP, d, s, a, 1); }
REXAPI LONG WINAPI rex_RtlUpcaseUnicodeStringToOemString(AS244 *d, const US244 *s, BOOLEAN a) { return tomb244(CP_OEMCP, d, s, a, 1); }
REXAPI LONG WINAPI rex_RtlOemStringToUnicodeString(US244 *d, const AS244 *s, BOOLEAN a) { return towc244(CP_OEMCP, d, s, a); }
REXAPI ULONG WINAPI rex_RtlUnicodeStringToAnsiSize(const US244 *s) { return (ULONG)(s->n ? WideCharToMultiByte(CP_ACP, 0, s->s, s->n / 2, NULL, 0, NULL, NULL) : 0) + 1; }
REXAPI ULONG WINAPI rex_RtlUnicodeStringToOemSize(const US244 *s) { return (ULONG)(s->n ? WideCharToMultiByte(CP_OEMCP, 0, s->s, s->n / 2, NULL, 0, NULL, NULL) : 0) + 1; }
REXAPI ULONG WINAPI rex_RtlAnsiStringToUnicodeSize(const AS244 *s) { return (ULONG)(s->n ? MultiByteToWideChar(CP_ACP, 0, s->s, s->n, NULL, 0) : 0) * 2 + 2; }
REXAPI ULONG WINAPI rex_RtlOemStringToUnicodeSize(const AS244 *s) { return (ULONG)(s->n ? MultiByteToWideChar(CP_OEMCP, 0, s->s, s->n, NULL, 0) : 0) * 2 + 2; }
static LONG wn244(UINT cp, WCHAR *d, ULONG cb, ULONG *got, const char *s, ULONG n)
{ int k = n && cb >= 2 ? MultiByteToWideChar(cp, 0, s, (int)n, d, (int)(cb / 2)) : 0; ULONG i; if (!k && n && cb >= 2) { for (i = 0; i < cb / 2 && i < n; i++) if (!MultiByteToWideChar(cp, 0, s + i, 1, d + i, 1)) d[i] = '?'; k = (int)i; } if (got) *got = (ULONG)k * 2; return S_OK244; }
static LONG nw244(UINT cp, char *d, ULONG cb, ULONG *got, const WCHAR *s, ULONG n, int up)
{ ULONG i, k = 0; char t[4]; int m, j; WCHAR c; for (i = 0; i < n / 2; i++) { c = up ? up244(s[i]) : s[i]; m = WideCharToMultiByte(cp, 0, &c, 1, t, 4, NULL, NULL); if (m < 1 || k + (ULONG)m > cb) break; for (j = 0; j < m; j++) d[k++] = t[j]; } if (got) *got = k; return S_OK244; }
REXAPI LONG WINAPI rex_RtlOemToUnicodeN(WCHAR *d, ULONG cb, ULONG *got, const char *s, ULONG n) { return wn244(CP_OEMCP, d, cb, got, s, n); }
REXAPI LONG WINAPI rex_RtlUnicodeToOemN(char *d, ULONG cb, ULONG *got, const WCHAR *s, ULONG n) { return nw244(CP_OEMCP, d, cb, got, s, n, 0); }
REXAPI LONG WINAPI rex_RtlUpcaseUnicodeToMultiByteN(char *d, ULONG cb, ULONG *got, const WCHAR *s, ULONG n) { return nw244(CP_ACP, d, cb, got, s, n, 1); }
REXAPI LONG WINAPI rex_RtlUpcaseUnicodeToOemN(char *d, ULONG cb, ULONG *got, const WCHAR *s, ULONG n) { return nw244(CP_OEMCP, d, cb, got, s, n, 1); }
REXAPI LONG WINAPI rex_RtlMultiByteToUnicodeSize(ULONG *r, const char *s, ULONG n) { *r = (ULONG)(n ? MultiByteToWideChar(CP_ACP, 0, s, (int)n, NULL, 0) : 0) * 2; return S_OK244; }
REXAPI LONG WINAPI rex_RtlCharToInteger(const char *s, ULONG base, ULONG *v)
{
    ULONG r = 0; int neg = 0, d;
    while (*s && (BYTE)*s <= ' ') s++;
    if (*s == '-') { neg = 1; s++; } else if (*s == '+') s++;
    if (!base) { base = 10; if (s[0] == '0') { if (s[1] == 'x') { base = 16; s += 2; } else if (s[1] == 'o') { base = 8; s += 2; } else if (s[1] == 'b') { base = 2; s += 2; } } }
    if (base != 2 && base != 8 && base != 10 && base != 16) return S_PARAM244;
    if (!v) return (LONG)0xC0000005UL;
    for (; *s; s++) { d = *s >= '0' && *s <= '9' ? *s - '0' : *s >= 'a' && *s <= 'f' ? *s - 'a' + 10 : *s >= 'A' && *s <= 'F' ? *s - 'A' + 10 : 99; if (d >= (int)base) break; r = r * base + (ULONG)d; }
    *v = neg ? 0 - r : r;
    return S_OK244;
}
REXAPI LONG WINAPI rex_RtlIntegerToChar(ULONG v, ULONG base, ULONG len, char *out)
{ char t[34]; int i = 33, n; if (!base) base = 10; if (base != 2 && base != 8 && base != 10 && base != 16) return S_PARAM244; t[33] = 0; do { t[--i] = "0123456789ABCDEF"[v % base]; v /= base; } while (v); n = 33 - i; if ((ULONG)n > len) return S_OVER244; memcpy(out, t + i, (size_t)n); if ((ULONG)n < len) out[n] = 0; return S_OK244; }

/* ---- security identifiers, lists, descriptors (as data: nothing on these systems reads them) ---- */
typedef struct { BYTE rev, n; BYTE auth[6]; DWORD sub[1]; } SID244;
#define SIDCB244(s) (8 + 4 * (ULONG)((const SID244 *)(s))->n)
REXAPI ULONG WINAPI rex_RtlLengthRequiredSid(ULONG n) { return 8 + 4 * n; }
REXAPI BOOLEAN WINAPI rex_RtlValidSid(const SID244 *s) { return s && s->rev == 1 && s->n <= 15; }
REXAPI LONG WINAPI rex_RtlInitializeSid(SID244 *s, const BYTE *auth, BYTE n) { if (n > 15) return S_PARAM244; s->rev = 1; s->n = n; memcpy(s->auth, auth, 6); return S_OK244; }
REXAPI DWORD *WINAPI rex_RtlSubAuthoritySid(SID244 *s, ULONG i) { return s->sub + i; }
REXAPI BYTE *WINAPI rex_RtlSubAuthorityCountSid(SID244 *s) { return &s->n; }
REXAPI BYTE *WINAPI rex_RtlIdentifierAuthoritySid(SID244 *s) { return s->auth; }
REXAPI BOOLEAN WINAPI rex_RtlEqualSid(const SID244 *a, const SID244 *b) { return a && b && a->n == b->n && !memcmp(a, b, SIDCB244(a)); }
REXAPI BOOLEAN WINAPI rex_RtlEqualPrefixSid(const SID244 *a, const SID244 *b) { return a && b && a->n == b->n && !memcmp(a, b, 8 + (a->n ? 4 * (size_t)(a->n - 1) : 0)); }
REXAPI LONG WINAPI rex_RtlCopySid(ULONG cb, SID244 *d, const SID244 *s) { if (cb < SIDCB244(s)) return S_SMALL244; memmove(d, s, SIDCB244(s)); return S_OK244; }
REXAPI LONG WINAPI rex_RtlAllocateAndInitializeSid(const BYTE *auth, BYTE n, DWORD a, DWORD b, DWORD c, DWORD d, DWORD e, DWORD f, DWORD g, DWORD h, SID244 **out)
{ SID244 *s; DWORD v[8]; if (n > 8 || !out) return (LONG)0xC0000078UL; s = (SID244 *)mem244(8 + 32); if (!s) return S_NOMEM244; v[0] = a; v[1] = b; v[2] = c; v[3] = d; v[4] = e; v[5] = f; v[6] = g; v[7] = h; rex_RtlInitializeSid(s, auth, n); memcpy(s->sub, v, 4 * (size_t)n); *out = s; return S_OK244; }
REXAPI PVOID WINAPI rex_RtlFreeSid(PVOID s) { if (s) HeapFree(GetProcessHeap(), 0, s); return NULL; }
REXAPI LONG WINAPI rex_RtlConvertSidToUnicodeString(US244 *d, const SID244 *s, BOOLEAN alloc)
{
    char t[260]; int k, i; AS244 a; LONG st;
    if (!rex_RtlValidSid(s)) return (LONG)0xC0000078UL;       /* STATUS_INVALID_SID */
    if (s->auth[0] || s->auth[1]) k = wsprintfA(t, "S-1-0x%02x%02x%02x%02x%02x%02x", s->auth[0], s->auth[1], s->auth[2], s->auth[3], s->auth[4], s->auth[5]);
    else k = wsprintfA(t, "S-1-%lu", ((DWORD)s->auth[2] << 24) | ((DWORD)s->auth[3] << 16) | ((DWORD)s->auth[4] << 8) | s->auth[5]);
    for (i = 0; i < s->n; i++) k += wsprintfA(t + k, "-%lu", s->sub[i]);
    a.s = t; a.n = (USHORT)k; a.max = sizeof t; st = towc244(CP_ACP, d, &a, alloc);
    return st;
}
typedef struct { BYTE rev, z; WORD cb, n, z2; } ACL244; typedef struct { BYTE type, fl; WORD cb; DWORD mask; } ACE244;
REXAPI BOOLEAN WINAPI rex_RtlFirstFreeAce(ACL244 *l, BYTE **p) { BYTE *a = (BYTE *)(l + 1), *e = (BYTE *)l + l->cb; int i; *p = NULL; for (i = 0; i < l->n; i++) { if (a >= e) return FALSE; a += ((ACE244 *)a)->cb; } if (a <= e) *p = a; return TRUE; }
REXAPI BOOLEAN WINAPI rex_RtlValidAcl(ACL244 *l) { BYTE *p; return l && l->rev >= 2 && l->rev <= 4 && l->cb >= 8 && rex_RtlFirstFreeAce(l, &p); }
REXAPI LONG WINAPI rex_RtlCreateAcl(ACL244 *l, ULONG cb, ULONG rev) { if (cb < 8) return S_SMALL244; if (rev < 2 || rev > 4 || cb > 0xFFFF) return S_PARAM244; l->rev = (BYTE)rev; l->z = 0; l->cb = (WORD)(cb & ~3UL); l->n = l->z2 = 0; return S_OK244; }
static LONG ace244(ACL244 *l, ULONG rev, int type, DWORD mask, const SID244 *s)
{ BYTE *p; ACE244 *a; WORD cb; if (!rex_RtlValidSid(s)) return (LONG)0xC0000078UL; if (!rex_RtlFirstFreeAce(l, &p)) return (LONG)0xC0000077UL; cb = (WORD)(8 + SIDCB244(s)); if (!p || p + cb > (BYTE *)l + l->cb) return (LONG)0xC0000099UL; /* STATUS_ALLOTTED_SPACE_EXCEEDED */
  a = (ACE244 *)p; a->type = (BYTE)type; a->fl = 0; a->cb = cb; a->mask = mask; memcpy(a + 1, s, SIDCB244(s)); l->n++; if (rev > l->rev) l->rev = (BYTE)rev; return S_OK244; }
REXAPI LONG WINAPI rex_RtlAddAccessAllowedAce(ACL244 *l, ULONG rev, DWORD mask, const SID244 *s) { return ace244(l, rev, 0, mask, s); }
REXAPI LONG WINAPI rex_RtlAddAccessDeniedAce(ACL244 *l, ULONG rev, DWORD mask, const SID244 *s) { return ace244(l, rev, 1, mask, s); }
REXAPI LONG WINAPI rex_RtlGetAce(ACL244 *l, ULONG i, PVOID *p) { BYTE *a = (BYTE *)(l + 1); if (i >= l->n) return S_PARAM244; while (i--) a += ((ACE244 *)a)->cb; *p = a; return S_OK244; }
REXAPI LONG WINAPI rex_RtlDeleteAce(ACL244 *l, ULONG i) { BYTE *f; PVOID a; WORD c; if (rex_RtlGetAce(l, i, &a) < 0 || !rex_RtlFirstFreeAce(l, &f) || !f) return S_PARAM244; c = ((ACE244 *)a)->cb; memmove(a, (BYTE *)a + c, (size_t)(f - (BYTE *)a - c)); l->n--; return S_OK244; }
REXAPI LONG WINAPI rex_RtlQueryInformationAcl(ACL244 *l, PVOID b, ULONG n, int cls)
{ BYTE *f; DWORD *o = (DWORD *)b; if (cls == 1) { if (n < 4) return S_SMALL244; o[0] = l->rev; return S_OK244; } if (cls != 2) return S_CLASS244; if (n < 12) return S_SMALL244; if (!rex_RtlFirstFreeAce(l, &f)) return S_PARAM244; o[0] = l->n; o[1] = f ? (DWORD)(f - (BYTE *)l) : l->cb; o[2] = l->cb - o[1]; return S_OK244; }
typedef struct { BYTE rev, z; WORD ctl; PVOID owner, group; ACL244 *sacl, *dacl; } SD244; typedef struct { BYTE rev, z; WORD ctl; DWORD owner, group, sacl, dacl; } SR244;
#define SELF244 0x8000
static PVOID part244(const SD244 *s, int i) { if (s->ctl & SELF244) { DWORD o = (&((const SR244 *)s)->owner)[i]; return o ? (PVOID)((BYTE *)s + o) : NULL; } return (&((SD244 *)s)->owner)[i]; }     /* 0 owner, 1 group, 2 sacl, 3 dacl */
REXAPI LONG WINAPI rex_RtlCreateSecurityDescriptor(SD244 *s, ULONG rev) { if (rev != 1) return (LONG)0xC0000058UL; memset(s, 0, sizeof *s); s->rev = 1; return S_OK244; }
REXAPI BOOLEAN WINAPI rex_RtlValidSecurityDescriptor(const SD244 *s) { return s && s->rev == 1; }
#define SETSD244(field, b_pres, b_def, val) if (s->rev != 1) return (LONG)0xC0000058UL; if (s->ctl & SELF244) return (LONG)0xC0000079UL;
REXAPI LONG WINAPI rex_RtlSetDaclSecurityDescriptor(SD244 *s, BOOLEAN there, ACL244 *l, BOOLEAN def) { SETSD244(0, 0, 0, 0) s->ctl &= (WORD)~0xCU; s->dacl = NULL; if (there) { s->ctl |= 4; s->dacl = l; if (def) s->ctl |= 8; } return S_OK244; }
REXAPI LONG WINAPI rex_RtlSetSaclSecurityDescriptor(SD244 *s, BOOLEAN there, ACL244 *l, BOOLEAN def) { SETSD244(0, 0, 0, 0) s->ctl &= (WORD)~0x30U; s->sacl = NULL; if (there) { s->ctl |= 0x10; s->sacl = l; if (def) s->ctl |= 0x20; } return S_OK244; }
REXAPI LONG WINAPI rex_RtlSetOwnerSecurityDescriptor(SD244 *s, PVOID o, BOOLEAN def) { SETSD244(0, 0, 0, 0) s->owner = o; s->ctl &= (WORD)~1U; if (def) s->ctl |= 1; return S_OK244; }
REXAPI LONG WINAPI rex_RtlSetGroupSecurityDescriptor(SD244 *s, PVOID g, BOOLEAN def) { SETSD244(0, 0, 0, 0) s->group = g; s->ctl &= (WORD)~2U; if (def) s->ctl |= 2; return S_OK244; }
REXAPI LONG WINAPI rex_RtlGetDaclSecurityDescriptor(const SD244 *s, BOOLEAN *there, PVOID *l, BOOLEAN *def) { if (s->rev != 1) return (LONG)0xC0000058UL; *there = (s->ctl & 4) != 0; if (*there) { *l = part244(s, 3); *def = (s->ctl & 8) != 0; } return S_OK244; }
REXAPI LONG WINAPI rex_RtlGetSaclSecurityDescriptor(const SD244 *s, BOOLEAN *there, PVOID *l, BOOLEAN *def) { if (s->rev != 1) return (LONG)0xC0000058UL; *there = (s->ctl & 0x10) != 0; if (*there) { *l = part244(s, 2); *def = (s->ctl & 0x20) != 0; } return S_OK244; }
REXAPI LONG WINAPI rex_RtlGetOwnerSecurityDescriptor(const SD244 *s, PVOID *o, BOOLEAN *def) { if (s->rev != 1) return (LONG)0xC0000058UL; *o = part244(s, 0); if (*o) *def = (s->ctl & 1) != 0; return S_OK244; }
REXAPI LONG WINAPI rex_RtlGetGroupSecurityDescriptor(const SD244 *s, PVOID *g, BOOLEAN *def) { if (s->rev != 1) return (LONG)0xC0000058UL; *g = part244(s, 1); if (*g) *def = (s->ctl & 2) != 0; return S_OK244; }
REXAPI LONG WINAPI rex_RtlGetControlSecurityDescriptor(const SD244 *s, WORD *ctl, ULONG *rev) { *rev = s->rev; if (s->rev != 1) return (LONG)0xC0000058UL; *ctl = s->ctl; return S_OK244; }
static ULONG psz244(const SD244 *s, int i) { PVOID p = part244(s, i); return !p ? 0 : i < 2 ? (SIDCB244(p) + 3) & ~3UL : (((ACL244 *)p)->cb + 3UL) & ~3UL; }
REXAPI ULONG WINAPI rex_RtlLengthSecurityDescriptor(const SD244 *s) { ULONG n = (s->ctl & SELF244) ? sizeof(SR244) : sizeof(SD244); int i; for (i = 0; i < 4; i++) n += psz244(s, i); return n; }
REXAPI LONG WINAPI rex_RtlAbsoluteToSelfRelativeSD(const SD244 *s, SR244 *d, ULONG *cb)
{
    ULONG n = sizeof(SR244), at; int i;
    if (s->ctl & SELF244) return (LONG)0xC00000E7UL;          /* STATUS_BAD_DESCRIPTOR_FORMAT */
    for (i = 0; i < 4; i++) n += psz244(s, i);
    if (*cb < n || !d) { *cb = n; return S_SMALL244; }
    memset(d, 0, n); d->rev = 1; d->ctl = (WORD)(s->ctl | SELF244); at = sizeof(SR244);
    for (i = 3; i >= 0; i--) { PVOID p = part244(s, i); if (!p) continue; memcpy((BYTE *)d + at, p, i < 2 ? SIDCB244(p) : ((ACL244 *)p)->cb); (&d->owner)[i] = at; at += psz244(s, i); }
    *cb = n;
    return S_OK244;
}
REXAPI LONG WINAPI rex_RtlMakeSelfRelativeSD(const SD244 *s, SR244 *d, ULONG *cb)
{ ULONG n; if (!(s->ctl & SELF244)) return rex_RtlAbsoluteToSelfRelativeSD(s, d, cb); n = rex_RtlLengthSecurityDescriptor(s); if (*cb < n || !d) { *cb = n; return S_SMALL244; } memcpy(d, s, n); return S_OK244; }
REXAPI void WINAPI rex_RtlMapGenericMask(DWORD *m, const DWORD *map) { int i; for (i = 0; i < 4; i++) if (*m & (0x80000000UL >> i)) *m |= map[i]; *m &= 0x0FFFFFFFUL; }
REXAPI BOOLEAN WINAPI rex_RtlAreAllAccessesGranted(DWORD g, DWORD w) { return (g & w) == w; }
REXAPI BOOLEAN WINAPI rex_RtlAreAnyAccessesGranted(DWORD g, DWORD w) { return (g & w) != 0; }
REXAPI void WINAPI rex_RtlCopyLuid(LUID *d, const LUID *s) { *d = *s; }
REXAPI BOOLEAN WINAPI rex_RtlEqualLuid(const LUID *a, const LUID *b) { return a->LowPart == b->LowPart && a->HighPart == b->HighPart; }

/* ---- bit maps ------------------------------------------------------------------------------ */
typedef struct { ULONG n; ULONG *b; } BM244;
#define BIT244(m, i) (((m)->b[(i) >> 5] >> ((i) & 31)) & 1)
static void set244(BM244 *m, ULONG a, ULONG n, int on) { for (; n && a < m->n; a++, n--) if (on) m->b[a >> 5] |= 1UL << (a & 31); else m->b[a >> 5] &= ~(1UL << (a & 31)); }
static ULONG run244(BM244 *m, ULONG want, ULONG hint, int v)      /* the first of so many bits of this value, from hint on, then from the start */
{
    ULONG i, k, pass, end;
    if (!want) return hint & ~7UL;
    if (want > m->n) return 0xFFFFFFFFUL;
    if (hint >= m->n) hint = 0;
    for (pass = 0; pass < 2; pass++) {
        end = pass ? (hint + want < m->n ? hint + want : m->n) : m->n;
        for (i = pass ? 0 : hint, k = 0; i < end; i++) { if ((int)BIT244(m, i) == v) { if (++k == want) return i + 1 - want; } else k = 0; }
        if (!hint) break;
    }
    return 0xFFFFFFFFUL;
}
static ULONG cnt244(BM244 *m, int v) { ULONG i, k = 0; for (i = 0; i < m->n; i++) if ((int)BIT244(m, i) == v) k++; return k; }
REXAPI void WINAPI rex_RtlClearBits(BM244 *m, ULONG a, ULONG n) { set244(m, a, n, 0); }
REXAPI void WINAPI rex_RtlSetAllBits(BM244 *m) { memset(m->b, 0xFF, (size_t)((m->n + 31) / 32) * 4); }
REXAPI void WINAPI rex_RtlClearAllBits(BM244 *m) { memset(m->b, 0, (size_t)((m->n + 31) / 32) * 4); }
REXAPI ULONG WINAPI rex_RtlFindClearBits(BM244 *m, ULONG n, ULONG hint) { return run244(m, n, hint, 0); }
REXAPI ULONG WINAPI rex_RtlFindSetBits(BM244 *m, ULONG n, ULONG hint) { return run244(m, n, hint, 1); }
REXAPI ULONG WINAPI rex_RtlFindClearBitsAndSet(BM244 *m, ULONG n, ULONG hint) { ULONG r = run244(m, n, hint, 0); if (r != 0xFFFFFFFFUL) set244(m, r, n, 1); return r; }
REXAPI ULONG WINAPI rex_RtlFindSetBitsAndClear(BM244 *m, ULONG n, ULONG hint) { ULONG r = run244(m, n, hint, 1); if (r != 0xFFFFFFFFUL) set244(m, r, n, 0); return r; }
REXAPI ULONG WINAPI rex_RtlNumberOfSetBits(BM244 *m) { return cnt244(m, 1); }
REXAPI ULONG WINAPI rex_RtlNumberOfClearBits(BM244 *m) { return cnt244(m, 0); }

/* ---- time ------------------------------------------------------------------------------------- */
REXAPI void WINAPI rex_RtlTimeToTimeFields(const LARGE_INTEGER *t, SHORT *f)
{ FILETIME ft; SYSTEMTIME s; ft.dwLowDateTime = t->LowPart; ft.dwHighDateTime = (DWORD)t->HighPart; memset(&s, 0, sizeof s); FileTimeToSystemTime(&ft, &s); f[0] = (SHORT)s.wYear; f[1] = (SHORT)s.wMonth; f[2] = (SHORT)s.wDay; f[3] = (SHORT)s.wHour; f[4] = (SHORT)s.wMinute; f[5] = (SHORT)s.wSecond; f[6] = (SHORT)s.wMilliseconds; f[7] = (SHORT)s.wDayOfWeek; }
REXAPI BOOLEAN WINAPI rex_RtlTimeFieldsToTime(const SHORT *f, LARGE_INTEGER *t)
{ FILETIME ft; SYSTEMTIME s; memset(&s, 0, sizeof s); s.wYear = (WORD)f[0]; s.wMonth = (WORD)f[1]; s.wDay = (WORD)f[2]; s.wHour = (WORD)f[3]; s.wMinute = (WORD)f[4]; s.wSecond = (WORD)f[5]; s.wMilliseconds = (WORD)f[6]; if (!SystemTimeToFileTime(&s, &ft)) return FALSE; t->LowPart = ft.dwLowDateTime; t->HighPart = (LONG)ft.dwHighDateTime; return TRUE; }
REXAPI LONG WINAPI rex_RtlSystemTimeToLocalTime(const LARGE_INTEGER *a, LARGE_INTEGER *b) { return ok244(FileTimeToLocalFileTime((const FILETIME *)a, (FILETIME *)b)); }
REXAPI LONG WINAPI rex_RtlLocalTimeToSystemTime(const LARGE_INTEGER *a, LARGE_INTEGER *b) { return ok244(LocalFileTimeToFileTime((const FILETIME *)a, (FILETIME *)b)); }

/* ---- paths, the environment, modules ------------------------------------------------------------ */
REXAPI ULONG WINAPI rex_RtlGetFullPathName_U(LPCWSTR p, ULONG cb, LPWSTR b, LPWSTR *part) { DWORD n = GetFullPathNameW(p, cb / 2, b, part); return n < cb / 2 ? n * 2 : n * 2 + 2; }
REXAPI ULONG WINAPI rex_RtlGetCurrentDirectory_U(ULONG cb, LPWSTR b) { DWORD n = GetCurrentDirectoryW(cb / 2, b); return n < cb / 2 ? n * 2 : n * 2 + 2; }
REXAPI LONG WINAPI rex_RtlSetCurrentDirectory_U(const US244 *p) { WCHAR w[MAX_PATH]; if (p->n / 2 >= MAX_PATH) return S_BADNAME244; memcpy(w, p->s, p->n); w[p->n / 2] = 0; return ok244(SetCurrentDirectoryW(w)); }
REXAPI BOOLEAN WINAPI rex_RtlDoesFileExists_U(LPCWSTR p) { return GetFileAttributesW(p) != 0xFFFFFFFFUL; }
REXAPI ULONG WINAPI rex_RtlDetermineDosPathNameType_U(LPCWSTR p)      /* 1 UNC, 2 "C:\", 3 "C:x", 4 "\x", 5 relative, 6 a device path, 7 the root of those */
{
    int a = p[0] == '\\' || p[0] == '/', b = a && (p[1] == '\\' || p[1] == '/');
    if (b) { if (p[2] != '.' && p[2] != '?') return 1; if (p[3] == '\\' || p[3] == '/') return 6; return p[3] ? 1 : 7; }
    if (a) return 4;
    if (!p[0] || p[1] != ':') return 5;
    return p[2] == '\\' || p[2] == '/' ? 2 : 3;
}
LONG WINAPI rex_RtlDosPathNameToNtPathName_U_WithStatus(LPCWSTR p, US244 *nt, LPWSTR *part, PVOID rel);     /* shimapi206.c */
REXAPI BOOLEAN WINAPI rex_RtlDosPathNameToNtPathName_U(LPCWSTR p, US244 *nt, LPWSTR *part, PVOID rel) { return rex_RtlDosPathNameToNtPathName_U_WithStatus(p, nt, part, rel) >= 0; }
REXAPI LONG WINAPI rex_RtlQueryEnvironmentVariable_U(PVOID env, const US244 *name, US244 *val)
{
    WCHAR n[260]; DWORD k; (void)env;                          /* (the process's own block) */
    if (name->n / 2 >= 260) return (LONG)0xC0000100UL;
    memcpy(n, name->s, name->n); n[name->n / 2] = 0; SetLastError(0);
    k = GetEnvironmentVariableW(n, val->s, val->max / 2);
    if (!k && GetLastError() == ERROR_ENVVAR_NOT_FOUND) return (LONG)0xC0000100UL;      /* STATUS_VARIABLE_NOT_FOUND */
    if (k >= (DWORD)val->max / 2 && k) { val->n = (USHORT)((k - 1) * 2); return S_SMALL244; }
    val->n = (USHORT)(k * 2);
    return S_OK244;
}
REXAPI LONG WINAPI rex_RtlSetEnvironmentVariable(PVOID *env, const US244 *name, const US244 *val)
{
    WCHAR n[260], *v = NULL; LONG s;
    if (env) return S_NOTIMPL244;
    if (name->n / 2 >= 260) return S_PARAM244;
    memcpy(n, name->s, name->n); n[name->n / 2] = 0;
    if (val) { v = (WCHAR *)mem244((SIZE_T)val->n + 2); if (!v) return S_NOMEM244; memcpy(v, val->s, val->n); }
    s = ok244(SetEnvironmentVariableW(n, v)); if (v) HeapFree(GetProcessHeap(), 0, v);
    return s;
}
REXAPI LONG WINAPI rex_RtlExpandEnvironmentStrings_U(PVOID env, const US244 *s, US244 *d, ULONG *need)
{
    WCHAR *a = (WCHAR *)mem244((SIZE_T)s->n + 2), *b = (WCHAR *)mem244(65536); DWORD n; LONG st = S_NOMEM244; (void)env;
    if (a && b) { memcpy(a, s->s, s->n); n = ExpandEnvironmentStringsW(a, b, 32767); if (need) *need = n * 2; if (n * 2 > d->max) st = S_SMALL244; else { memcpy(d->s, b, n * 2); d->n = (USHORT)(n ? n * 2 - 2 : 0); st = S_OK244; } }
    if (a) HeapFree(GetProcessHeap(), 0, a);
    if (b) HeapFree(GetProcessHeap(), 0, b);
    return st;
}
REXAPI LONG WINAPI rex_LdrLoadDll(LPCWSTR path, ULONG *fl, const US244 *name, HMODULE *h)
{ WCHAR w[MAX_PATH * 2]; (void)path; if (!name || name->n / 2 >= MAX_PATH * 2) return S_PARAM244; memcpy(w, name->s, name->n); w[name->n / 2] = 0; *h = LoadLibraryExW(w, NULL, fl && (*fl & 2) ? DONT_RESOLVE_DLL_REFERENCES : 0); return *h ? S_OK244 : (LONG)0xC0000135UL; }
REXAPI LONG WINAPI rex_LdrUnloadDll(HMODULE h) { return ok244(FreeLibrary(h)); }
REXAPI LONG WINAPI rex_LdrGetProcedureAddress(HMODULE h, const AS244 *name, ULONG ord, PVOID *fn)
{ char a[260]; FARPROC f; if (name && name->n) { if (name->n >= 260) return S_PARAM244; memcpy(a, name->s, name->n); a[name->n] = 0; f = GetProcAddress(h, a); } else f = GetProcAddress(h, (LPCSTR)(ULONG_PTR)(ord & 0xFFFF)); *fn = (PVOID)f; return f ? S_OK244 : (LONG)(name && name->n ? 0xC0000139UL : 0xC0000138UL); }
REXAPI PVOID WINAPI rex_RtlPcToFileHeader(PVOID pc, PVOID *base) { MEMORY_BASIC_INFORMATION m; PVOID b = NULL; if (VirtualQuery(pc, &m, sizeof m) && m.AllocationBase && !IsBadReadPtr(m.AllocationBase, 64) && *(WORD *)m.AllocationBase == 0x5A4D) b = m.AllocationBase; if (base) *base = b; return b; }
REXAPI void WINAPI rex_RtlRaiseStatus(LONG st) { for (;;) RaiseException((DWORD)st, EXCEPTION_NONCONTINUABLE, 0, NULL); }
REXAPI BOOLEAN WINAPI rex_RtlGetNtProductType(DWORD *t) { if (t) *t = 1; return TRUE; }      /* a workstation */
REXAPI ULONG WINAPI rex_RtlGetNtGlobalFlags(void) { return 0; }
static CRITICAL_SECTION g_peb244; static LONG g_pebi244;
REXAPI void WINAPI rex_RtlAcquirePebLock(void) { if (InterlockedExchange(&g_pebi244, 1) == 0) { InitializeCriticalSection(&g_peb244); g_pebi244 = 2; } while (g_pebi244 != 2) { Sleep(0); if (g_peb244.LockCount == -1 && g_peb244.RecursionCount == 0) g_pebi244 = 2; } EnterCriticalSection(&g_peb244); }
REXAPI void WINAPI rex_RtlReleasePebLock(void) { LeaveCriticalSection(&g_peb244); }
REXAPI ULONG WINAPI rex_RtlUniform(ULONG *seed) { DWORD a = *seed, hi, lo; int i; ULONG r = 0x7FFFFFC3UL; /* (seed * 7FFFFFEDh + 7FFFFFC3h) mod 7FFFFFFFh */ (void)hi; (void)lo; a %= 0x7FFFFFFFUL; for (i = 0; i < 31; i++) { if ((0x7FFFFFEDUL >> i) & 1) { r += a; if (r >= 0x7FFFFFFFUL) r -= 0x7FFFFFFFUL; } a <<= 1; if (a >= 0x7FFFFFFFUL) a -= 0x7FFFFFFFUL; } return *seed = r; }
REXAPI ULONG WINAPI rex_RtlRandom(ULONG *seed) { rex_RtlUniform(seed); return rex_RtlUniform(seed); }
