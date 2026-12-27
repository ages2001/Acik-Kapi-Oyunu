/*
 * shimapi216.c - RetroExtender shim, batch 216: questions to the system newer than NT 3.x / 4.0
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   ntdll     NtQuerySystemInformationEx, and for NtQuerySystemInformation
 *             (shimapi29.c) the classes a system does not know: processor
 *             times, kernel debugger, logical processors, firmware tables, the
 *             list of handles in its later form, the kernel's page list
 *             RtlWalkHeap
 *   kernel32  HeapSummary FoldStringA GetCurrentConsoleFontEx
 *             SetCurrentConsoleFontEx
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif
#define K216(P, n) P f = (P)rexl_proc("KERNEL32.DLL", n)
#define CLS_ ((LONG)0xC0000003L)                          /* STATUS_INVALID_INFO_CLASS */
#define LEN_ ((LONG)0xC0000004L)                          /* STATUS_INFO_LENGTH_MISMATCH */
#define SMALL_ ((LONG)0xC0000023L)                        /* STATUS_BUFFER_TOO_SMALL */
static BOOL no216(DWORD e) { SetLastError(e); return FALSE; }

typedef LONG (WINAPI *NQ216)(int, PVOID, ULONG, PULONG);
BOOL WINAPI rex_GetLogicalProcessorInformation(PVOID buf, PDWORD len); BOOL WINAPI rex_GetLogicalProcessorInformationEx(int want, BYTE *buf, PDWORD len);     /* shimapi97.c */
UINT WINAPI rex_EnumSystemFirmwareTables(DWORD prov, PVOID buf, DWORD size); UINT WINAPI rex_GetSystemFirmwareTable(DWORD prov, DWORD id, PVOID buf, DWORD size);   /* shimapi105.c */
static LONG st216(BOOL ok) { DWORD e = GetLastError(); return ok ? 0 : e == ERROR_INSUFFICIENT_BUFFER ? LEN_ : e == ERROR_NOT_SUPPORTED || e == ERROR_CALL_NOT_IMPLEMENTED ? (LONG)0xC0000002L : (LONG)0xC0000001L; }

/* a class the system answered with "invalid information class": 1 = here is the status */
int rexsh_sysclass(int cls, BYTE *b, ULONG len, PULONG ret, LONG *st)
{
    static NQ216 q; ULONG n, need, i, k;
    if (!q) { HMODULE m = GetModuleHandleA("NTDLL.DLL"); q = m ? (NQ216)GetProcAddress(m, "NtQuerySystemInformation") : NULL; }
    if (ret) *ret = 0;
    switch (cls) {
    case 8: {                                             /* SystemProcessorPerformanceInformation: 48 bytes for each processor */
        SYSTEM_INFO si; ULONG p2[80]; ULONG got = 0; ULONGLONG idle, up; LARGE_INTEGER *t = (LARGE_INTEGER *)b;
        GetSystemInfo(&si); n = si.dwNumberOfProcessors ? si.dwNumberOfProcessors : 1; need = n * 48;
        if (ret) *ret = need;
        if (len < 48) { *st = LEN_; return 1; }
        memset(p2, 0, sizeof p2);
        if (!q || (q(2 /* SystemPerformanceInformation: begins with the idle time of all */, p2, sizeof p2, &got) < 0 && !p2[0] && !p2[1])) return 0;
        idle = (((ULONGLONG)p2[1] << 32) | p2[0]) / n; up = (ULONGLONG)GetTickCount() * 10000;
        for (i = 0; i < n && (i + 1) * 48 <= len; i++, t += 6) {     /* (these systems count no times for one processor: what was not idle is given as the kernel's) */
            memset(t, 0, 48); t[0].QuadPart = (LONGLONG)idle; t[1].QuadPart = (LONGLONG)(up > idle ? up : idle);
        }
        *st = 0; return 1; }
    case 35:                                              /* SystemKernelDebuggerInformation: none */
        if (ret) *ret = 2;
        if (len < 2) { *st = LEN_; return 1; }
        b[0] = 0; b[1] = 1; *st = 0; return 1;
    case 64: {                                            /* SystemExtendedHandleInformation, from the older list */
        BYTE *o = NULL; ULONG cap = 0x10000, got = 0; LONG r = LEN_;
        if (!q) return 0;
        while (r == LEN_ && cap <= 0x1000000UL) { if (o) HeapFree(GetProcessHeap(), 0, o); o = (BYTE *)HeapAlloc(GetProcessHeap(), 0, cap); if (!o) { *st = (LONG)0xC0000017L; return 1; } r = q(16, o, cap, &got); if (r == LEN_) cap *= 2; }
        if (r < 0) { HeapFree(GetProcessHeap(), 0, o); *st = r; return 1; }
        n = *(ULONG *)o; k = LOBYTE(LOWORD(GetVersion())) < 4 ? 24 : 16;                     /* NT 3.x: 24 bytes for each (shimapi29.c) */
        need = 8 + n * 28; if (ret) *ret = need;
        if (len < need) *st = LEN_;
        else {
            ((ULONG *)b)[0] = n; ((ULONG *)b)[1] = 0;
            for (i = 0; i < n; i++) {
                const BYTE *e = o + 4 + i * k; ULONG *d = (ULONG *)(b + 8 + i * 28); const BYTE *t = k == 24 ? e + 12 : e + 4;       /* type, attributes, handle, object, access */
                d[0] = *(const ULONG *)(t + 4); d[1] = k == 24 ? *(const ULONG *)e : *(const USHORT *)e; d[2] = *(const USHORT *)(t + 2); d[3] = *(const ULONG *)(t + 8);
                d[4] = (ULONG)t[0] << 16; d[5] = t[1]; d[6] = 0;
            }
            *st = 0;
        }
        HeapFree(GetProcessHeap(), 0, o); return 1; }
    case 73: n = len; *st = st216(rex_GetLogicalProcessorInformation(b, &n)); if (ret) *ret = n; return 1;
    case 76: {                                            /* SystemFirmwareTableInformation: signature, 0 list / 1 table, number, size, bytes */
        ULONG *h = (ULONG *)b; UINT r;
        if (len < 16) { if (ret) *ret = 16; *st = LEN_; return 1; }
        r = h[1] ? rex_GetSystemFirmwareTable(h[0], h[2], b + 16, len - 16) : rex_EnumSystemFirmwareTables(h[0], b + 16, len - 16);
        if (!r) { *st = (LONG)0xC0000034L; return 1; }    /* STATUS_OBJECT_NAME_NOT_FOUND */
        h[3] = r; if (ret) *ret = r + 16;
        *st = r > len - 16 ? SMALL_ : 0; return 1; }
    }
    return 0;
}
BOOL WINAPI rex_GetSystemCpuSetInformation(PVOID b, ULONG n, PULONG ret, HANDLE h, ULONG fl);                      /* shimapi205.c */
/* the form with a question in front (Windows 7) */
REXAPI LONG WINAPI rex_NtQuerySystemInformationEx(int cls, PVOID in, ULONG nin, PVOID b, ULONG len, PULONG ret)
{
    typedef LONG (WINAPI *P)(int, PVOID, ULONG, PVOID, ULONG, PULONG); P f = (P)rexl_proc("NTDLL.DLL", "NtQuerySystemInformationEx"); DWORD n = len; LONG st;
    if (f) return f(cls, in, nin, b, len, ret);
    if (!in || !nin) return (LONG)0xC000000DL;
    switch (cls) {
    case 107:                                             /* SystemLogicalProcessorAndGroupInformation: the relationship */
        if (nin < 4) return (LONG)0xC000000DL;
        st = st216(rex_GetLogicalProcessorInformationEx(*(int *)in, (BYTE *)b, &n)); if (ret) *ret = n; return st;
    case 73: if (nin < 2) return (LONG)0xC000000DL; if (*(USHORT *)in) return (LONG)0xC000000DL; st = st216(rex_GetLogicalProcessorInformation(b, &n)); if (ret) *ret = n; return st;       /* processor group 0 */
    case 175: {                                           /* SystemCpuSetInformation: of the process given */
        ULONG k = 0; if (nin != sizeof(HANDLE)) return (LONG)0xC000000DL;
        if (!rex_GetSystemCpuSetInformation(b, len, &k, *(HANDLE *)in, 0)) { DWORD e = GetLastError(); if (ret) *ret = k; return e == ERROR_INSUFFICIENT_BUFFER ? SMALL_ : e == ERROR_NOACCESS ? (LONG)0xC0000005L : (LONG)0xC0000008L; }
        if (ret) *ret = k; return 0; }
    case 181: case 230:                                   /* SystemSupportedProcessorArchitectures: this one alone; runs in user and system mode, native, the process's */
        if (nin != sizeof(HANDLE)) return (LONG)0xC000000DL;
        if (ret) *ret = 8; if (len < 8) return SMALL_; if (!b) return (LONG)0xC0000005L;
        ((DWORD *)b)[0] = (sizeof(void *) == 8 ? 0x8664UL : 0x014CUL) | 0xF0000UL; ((DWORD *)b)[1] = 0; return 0;
    }
    if (ret) *ret = 0;
    return CLS_;
}

/* ---- heaps -------------------------------------------------------------------------- */
/* What a heap holds, counted block by block (HeapWalk: the system's, on NT 3.1 shimapi67.c's) */
BOOL WINAPI rex_HeapWalk(HANDLE h, PVOID e);
typedef struct { DWORD cb; SIZE_T alloc, commit, reserve, maxres; } HS216;
REXAPI BOOL WINAPI rex_HeapSummary(HANDLE h, DWORD fl, HS216 *s)
{
    typedef BOOL (WINAPI *P)(HANDLE, DWORD, HS216 *); K216(P, "HeapSummary"); typedef BOOL (WINAPI *W)(HANDLE, LPPROCESS_HEAP_ENTRY); W w = (W)rex_HeapWalk; PROCESS_HEAP_ENTRY e; DWORD er;
    if (f) return f(h, fl, s);
    if (!h || !s || s->cb < sizeof *s) return no216(ERROR_INVALID_PARAMETER);
    if (!w) return no216(ERROR_CALL_NOT_IMPLEMENTED);
    s->alloc = s->commit = s->reserve = s->maxres = 0; memset(&e, 0, sizeof e); er = GetLastError();
    while (w(h, &e)) {
        if (e.wFlags & PROCESS_HEAP_REGION) { s->commit += e.Region.dwCommittedSize; s->reserve += e.Region.dwCommittedSize + e.Region.dwUnCommittedSize; }
        else if (e.wFlags & PROCESS_HEAP_ENTRY_BUSY) s->alloc += e.cbData;
    }
    if (GetLastError() != ERROR_NO_MORE_ITEMS) return FALSE;
    SetLastError(er);
    return TRUE;
}
/* RTL_HEAP_WALK_ENTRY: data, size, overhead, segment, flags, then the union */
REXAPI LONG WINAPI rex_RtlWalkHeap(HANDLE h, PVOID e)
{ typedef LONG (WINAPI *P)(HANDLE, PVOID); P f = (P)rexl_proc("NTDLL.DLL", "RtlWalkHeap"); if (f) return f(h, e); if (!h || !e) return (LONG)0xC000000DL; return (LONG)0xC0000002L; }

/* ---- FoldString in the system's code page -------------------------------------------- */
REXAPI int WINAPI rex_FoldStringA(DWORD fl, LPCSTR s, int n, LPSTR out, int cap)
{
    typedef int (WINAPI *P)(DWORD, LPCSTR, int, LPSTR, int); K216(P, "FoldStringA"); WCHAR *w, *x; int k, r = 0, m;
    if (f) return f(fl, s, n, out, cap);
    if (!s || !n || cap < 0 || (cap && !out) || s == out) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    k = MultiByteToWideChar(CP_ACP, fl & MAP_COMPOSITE ? MB_COMPOSITE : 0, s, n, NULL, 0); if (!k) return 0;
    w = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)k * 2); if (!w) { SetLastError(ERROR_OUTOFMEMORY); return 0; }
    MultiByteToWideChar(CP_ACP, fl & MAP_COMPOSITE ? MB_COMPOSITE : 0, s, n, w, k);
    m = FoldStringW(fl, w, k, NULL, 0);
    if (m && (x = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)m * 2)) != NULL) { FoldStringW(fl, w, k, x, m); r = WideCharToMultiByte(CP_ACP, 0, x, m, cap ? out : NULL, cap, NULL, NULL); HeapFree(GetProcessHeap(), 0, x); }
    HeapFree(GetProcessHeap(), 0, w);
    return r;
}

/* ---- the console's font (Windows Vista): size and number are the system's; its name
 * is the one the user's console settings have, or that of the raster font --------------- */
typedef struct { ULONG cb; DWORD n; COORD size; UINT fam, weight; WCHAR face[32]; } CF216;
typedef struct { DWORD n; COORD size; } CI216;
REXAPI BOOL WINAPI rex_GetCurrentConsoleFontEx(HANDLE h, BOOL max, CF216 *c)
{
    typedef BOOL (WINAPI *P)(HANDLE, BOOL, CF216 *); K216(P, "GetCurrentConsoleFontEx"); typedef BOOL (WINAPI *G)(HANDLE, BOOL, CI216 *); G g = (G)rexl_proc("KERNEL32.DLL", "GetCurrentConsoleFont"); CI216 i; HKEY k; char b[40]; DWORD n = sizeof b - 1, ty = 0, v; int j;
    if (f) return f(h, max, c);
    if (!c || c->cb != sizeof *c) return no216(ERROR_INVALID_PARAMETER);
    if (!g) return no216(ERROR_CALL_NOT_IMPLEMENTED);
    memset(&i, 0, sizeof i); if (!g(h, max, &i)) return FALSE;
    c->n = i.n; c->size = i.size; c->fam = 0x30; c->weight = 400; memset(c->face, 0, sizeof c->face); memset(b, 0, sizeof b);
    if (!RegOpenKeyExA(HKEY_CURRENT_USER, "Console", 0, KEY_READ, &k)) {
        if (RegQueryValueExA(k, "FaceName", NULL, &ty, (BYTE *)b, &n) || ty != REG_SZ) b[0] = 0;
        n = 4; if (b[0] && !RegQueryValueExA(k, "FontFamily", NULL, &ty, (BYTE *)&v, &n) && ty == REG_DWORD && v) c->fam = v;
        n = 4; if (!RegQueryValueExA(k, "FontWeight", NULL, &ty, (BYTE *)&v, &n) && ty == REG_DWORD && v) c->weight = v;
        RegCloseKey(k);
    }
    if (!b[0]) lstrcpyA(b, "Terminal");
    for (j = 0; j < 31 && b[j]; j++) c->face[j] = (WCHAR)(BYTE)b[j];
    return TRUE;
}
/* the font of that size, where the console has one */
REXAPI BOOL WINAPI rex_SetCurrentConsoleFontEx(HANDLE h, BOOL max, CF216 *c)
{
    typedef BOOL (WINAPI *P)(HANDLE, BOOL, CF216 *); K216(P, "SetCurrentConsoleFontEx"); typedef DWORD (WINAPI *N)(void); typedef BOOL (WINAPI *I)(HANDLE, BOOL, DWORD, CI216 *); typedef BOOL (WINAPI *S)(HANDLE, DWORD);
    N nf = (N)rexl_proc("KERNEL32.DLL", "GetNumberOfConsoleFonts"); I gi = (I)rexl_proc("KERNEL32.DLL", "GetConsoleFontInfo"); S sf = (S)rexl_proc("KERNEL32.DLL", "SetConsoleFont"); CI216 *l; DWORD n, i, best = 0xFFFFFFFFUL, d, bd = 0xFFFFFFFFUL; BOOL r;
    if (f) return f(h, max, c);
    if (!c || c->cb != sizeof *c) return no216(ERROR_INVALID_PARAMETER);
    if (!nf || !gi || !sf) return no216(ERROR_CALL_NOT_IMPLEMENTED);
    n = nf(); if (!n || n > 500) return no216(ERROR_INVALID_HANDLE);
    l = (CI216 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n * sizeof *l); if (!l) return no216(ERROR_NOT_ENOUGH_MEMORY);
    if (!gi(h, max, n, l)) { HeapFree(GetProcessHeap(), 0, l); return FALSE; }
    for (i = 0; i < n; i++) { int y = l[i].size.Y - c->size.Y, x = c->size.X ? l[i].size.X - c->size.X : 0; d = (DWORD)((y < 0 ? -y : y) * 4 + (x < 0 ? -x : x)); if (l[i].size.Y && d < bd) { bd = d; best = l[i].n; } }
    HeapFree(GetProcessHeap(), 0, l);
    if (best == 0xFFFFFFFFUL || bd > 16) return no216(ERROR_INVALID_PARAMETER);          /* none within four pixels of that height */
    r = sf(h, best);
    return r;
}
