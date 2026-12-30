/*
 * shimapi63.c - RetroExtender shim, batch 63: what later systems tell of a process
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   ntdll  NtQueryInformationProcess NtSetInformationProcess
 *          NtCreateDebugObject   debug objects are Windows XP's: not before
 *
 * NT 3.1 knows the classes 0 to 21 or so, each later system a few more.  A class
 * the system refuses as unknown (STATUS_INVALID_INFO_CLASS) is answered here
 * from what can be found out about the process: its program, its command line,
 * its image, its handles, its times.  What does not exist on these systems is
 * told as it is on a later one that does not use it - no WOW64, session 0, no
 * debug object, no protection, the usual priorities for pages and transfers.
 *
 * Setting: a hint is taken (priorities of pages and transfers, power
 * throttling) and told when asked for; what would have to be done is refused
 * with the error of a system that does not have it.
 *
 *   class                         size   where it comes from
 *   18 PriorityClass              2      GetPriorityClass
 *   22 PriorityBoost              4      0: never turned off
 *   23 DeviceMap                  36     the drives and their kinds
 *   24 SessionInformation         4      0
 *   26 Wow64Information           4      0
 *   27 ImageFileName              text   "\Device\...", 43 "C:\..."
 *   28 LUIDDeviceMapsEnabled      4      0: one map for everybody
 *   29 BreakOnTermination         4      0
 *   30 DebugObjectHandle          4      STATUS_PORT_NOT_SET
 *   31 DebugFlags                 4      1; 0 for a program that is debugged
 *   33 IoPriority, 39 PagePriority  4    2 and 5, or what was set
 *   34 ExecuteFlags               4      2: data can be executed
 *   36 Cookie                     4      a number of this process
 *   37 ImageInformation           48     from the image's header
 *   38 CycleTime                  16     its processor time
 *   47 GroupInformation           2      group 0
 *   50 WindowInformation          text   the start-up title and flags
 *   51 HandleInformation, 58 HandleTable    its handles (SystemHandleInformation)
 *   52 MitigationPolicy           8      GetProcessMitigationPolicy
 *   60 CommandLineInformation     text   its parameters
 *   61 ProtectionInformation      1      0
 *   75 SubsystemInformation       4      0: Win32
 *   77 PowerThrottlingState       12     nothing throttled
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#include "rexppid.h"

#ifndef REXAPI
#define REXAPI
#endif
#define S_CLASS63  ((LONG)0xC0000003L)          /* STATUS_INVALID_INFO_CLASS     */
#define S_LEN63    ((LONG)0xC0000004L)          /* STATUS_INFO_LENGTH_MISMATCH   */
#define S_AV63     ((LONG)0xC0000005L)          /* STATUS_ACCESS_VIOLATION       */
#define S_HANDLE63 ((LONG)0xC0000008L)          /* STATUS_INVALID_HANDLE         */
#define S_PARAM63  ((LONG)0xC000000DL)          /* STATUS_INVALID_PARAMETER      */
#define S_ACCESS63 ((LONG)0xC0000022L)          /* STATUS_ACCESS_DENIED          */
#define S_PRIV63   ((LONG)0xC0000061L)          /* STATUS_PRIVILEGE_NOT_HELD     */
#define S_NOT63    ((LONG)0xC00000BBL)          /* STATUS_NOT_SUPPORTED          */
#define S_ENDS63   ((LONG)0xC000010AL)          /* STATUS_PROCESS_IS_TERMINATING */
#define S_NOPORT63 ((LONG)0xC0000353L)          /* STATUS_PORT_NOT_SET           */
typedef LONG (WINAPI *QIP63)(HANDLE, int, PVOID, ULONG, PULONG); typedef LONG (WINAPI *SIP63)(HANDLE, int, PVOID, ULONG);
typedef struct { LONG exitst; BYTE *peb; ULONG_PTR aff; LONG pri; ULONG_PTR pid, ppid; } PB63;                      /* PROCESS_BASIC_INFORMATION */
typedef struct { USHORT len, max; PWSTR s; } US63;
BOOL WINAPI rex_QueryFullProcessImageNameW(HANDLE p, DWORD flags, LPWSTR buf, PDWORD size); BOOL WINAPI rex_GetProcessMitigationPolicy(HANDLE h, int pol, PVOID p, SIZE_T n);
BOOL WINAPI rex_SetProcessMitigationPolicy(int pol, PVOID p, SIZE_T n); BOOL WINAPI rex_QueryProcessCycleTime(HANDLE p, ULONGLONG *c); BOOL WINAPI rex_SetProcessAffinityMask(HANDLE h, DWORD_PTR m);
LONG WINAPI rex_NtQuerySystemInformation(int cls, PVOID buf, ULONG len, PULONG ret);
int rexsh_ppid_override(const char *name);                                                                          /* shimapi10.c */

static LONG g_io63 = 2, g_page63 = 5;                                                                               /* what this process set for itself */
static int me63(HANDLE h, DWORD pid) { return h == GetCurrentProcess() || pid == GetCurrentProcessId(); }
/* memory of the process: 0 = not to be had */
static int rd63(HANDLE h, DWORD pid, const void *a, void *b, SIZE_T n)
{
    SIZE_T got = 0;
    if (me63(h, pid)) { if (IsBadReadPtr((PVOID)a, n)) return 0; memcpy(b, a, n); return 1; }
    return (ReadProcessMemory)(h, (PVOID)a, b, n, &got) && got == n;
}
static BYTE *params63(HANDLE h, const PB63 *b)                                                                      /* RTL_USER_PROCESS_PARAMETERS */
{
    BYTE *pp = NULL;
    if (!b->peb || !rd63(h, (DWORD)b->pid, b->peb + 4 * sizeof(PVOID), &pp, sizeof pp)) return NULL;
    return pp;
}
/* one of the texts there, into memory of the process heap; NULL: none.  Before
 * the process has started the pointers count from the block's beginning. */
static WCHAR *text63(HANDLE h, const PB63 *b, int off, int *len)
{
    BYTE *pp = params63(h, b); US63 u; WCHAR *w; DWORD fl = 0;
    *len = 0;
    if (!pp || !rd63(h, (DWORD)b->pid, pp + off, &u, sizeof u) || !rd63(h, (DWORD)b->pid, pp + 8, &fl, 4)) return NULL;
    w = (WCHAR *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, u.len + sizeof(WCHAR));
    if (!w) return NULL;
    if (u.len && u.s) {
        const BYTE *s = (const BYTE *)u.s; if (!(fl & 1)) s += (ULONG_PTR)pp;
        if (!rd63(h, (DWORD)b->pid, s, w, u.len)) { HeapFree(GetProcessHeap(), 0, w); return NULL; }
        *len = u.len / (int)sizeof(WCHAR);
    }
    return w;
}
/* The programs of the processes this one has started, the last 64: a process that
 * is over still tells its name on later systems, as long as somebody has a
 * handle to it.  Here its memory is gone by then. */
static struct { DWORD pid, lo, hi; WCHAR *name; } g_kids63[64]; static int g_nkids63; static CRITICAL_SECTION g_kcs63; static LONG g_ki63;
REXAPI void WINAPI rex_RexChildNote(HANDLE h)                                                                       /* REXCORE, after CreateProcess */
{
    QIP63 q = GetVersion() & 0x80000000UL ? NULL : (QIP63)rexl_proc("NTDLL.DLL", "NtQueryInformationProcess"); PB63 b; ULONG x; DWORD lo, hi, e = GetLastError(); WCHAR *w; int n, i;
    if (q && q(h, 0, &b, sizeof b, &x) >= 0 && rexpp_born(h, &lo, &hi) && (w = text63(h, &b, sizeof(PVOID) == 8 ? 0x60 : 0x38, &n)) != NULL) {
        rexl_cs_once(&g_ki63, &g_kcs63); EnterCriticalSection(&g_kcs63);
        i = g_nkids63++ & 63; if (g_kids63[i].name) HeapFree(GetProcessHeap(), 0, g_kids63[i].name);
        g_kids63[i].pid = (DWORD)b.pid; g_kids63[i].lo = lo; g_kids63[i].hi = hi; g_kids63[i].name = w;
        LeaveCriticalSection(&g_kcs63);
    }
    SetLastError(e);
}
static int kid63(HANDLE h, DWORD pid, WCHAR *out, int cch)
{
    DWORD lo, hi; int i, n = 0;
    if (!g_nkids63 || !rexpp_born(h, &lo, &hi)) return 0;
    EnterCriticalSection(&g_kcs63);
    for (i = 0; i < 64; i++) if (g_kids63[i].name && g_kids63[i].pid == pid && g_kids63[i].lo == lo && g_kids63[i].hi == hi && lstrlenW(g_kids63[i].name) < cch) { lstrcpyW(out, g_kids63[i].name); n = lstrlenW(out); }
    LeaveCriticalSection(&g_kcs63);
    return n;
}
static LONG str63(BYTE *buf, ULONG len, PULONG need, const WCHAR *w, int n)                                         /* UNICODE_STRING with its text behind it */
{
    US63 *u = (US63 *)buf; ULONG k = (ULONG)(sizeof *u + (n + 1) * sizeof(WCHAR));
    *need = k;
    if (len < k) return S_LEN63;
    if (!buf) return S_AV63;
    u->len = (USHORT)(n * sizeof(WCHAR)); u->max = (USHORT)(u->len + sizeof(WCHAR)); u->s = (PWSTR)(u + 1);
    memcpy(u->s, w, n * sizeof(WCHAR)); u->s[n] = 0;
    return 0;
}
typedef struct { ULONG pid; BYTE type, attr; WORD h; PVOID obj; ULONG access; } SH63;
static LONG handles63(DWORD pid, int full, BYTE *buf, ULONG len, PULONG need)
{
    ULONG size = 0x10000UL, got, i, n, k = 0, one = full ? 3 * (ULONG)sizeof(ULONG_PTR) + 16 : 4, head = full ? 2 * (ULONG)sizeof(ULONG_PTR) : 0; BYTE *b; LONG st; const SH63 *e;
    for (;;) {
        if (!(b = (BYTE *)HeapAlloc(GetProcessHeap(), 0, size))) return (LONG)0xC0000017L;
        got = 0; st = rex_NtQuerySystemInformation(16, b, size, &got); if (st >= 0) break;
        HeapFree(GetProcessHeap(), 0, b); if (st != S_LEN63 || size >= 0x4000000UL) return st; size = got > size ? got + 0x4000UL : size * 2;
    }
    n = *(ULONG *)b; e = (const SH63 *)(b + sizeof(ULONG_PTR));
    for (i = 0; i < n; i++) if (e[i].pid == pid) k++;
    *need = head + k * one;
    if (len < *need) st = S_LEN63;
    else if (!buf) st = S_AV63;
    else {
        st = 0; if (full) { ((ULONG_PTR *)buf)[0] = k; ((ULONG_PTR *)buf)[1] = 0; }
        for (k = i = 0; i < n; i++) if (e[i].pid == pid) {
            BYTE *d = buf + head + k++ * one;
            if (!full) { *(ULONG *)d = e[i].h; continue; }
            ((ULONG_PTR *)d)[0] = e[i].h; ((ULONG_PTR *)d)[1] = 1; ((ULONG_PTR *)d)[2] = 1; d += 3 * sizeof(ULONG_PTR);
            ((ULONG *)d)[0] = e[i].access; ((ULONG *)d)[1] = e[i].type; ((ULONG *)d)[2] = e[i].attr; ((ULONG *)d)[3] = 0;
        }
    }
    HeapFree(GetProcessHeap(), 0, b);
    return st;
}
/* the header of its program as SECTION_IMAGE_INFORMATION */
static LONG image63(HANDLE h, const PB63 *b, BYTE *out)
{
    BYTE *base = NULL; IMAGE_DOS_HEADER d; IMAGE_NT_HEADERS n; int p = sizeof(PVOID); BYTE *q = out;
    if (b->exitst != STILL_ACTIVE) return S_ENDS63;
    if (!rd63(h, (DWORD)b->pid, b->peb + 2 * sizeof(PVOID), &base, sizeof base) || !base || !rd63(h, (DWORD)b->pid, base, &d, sizeof d) || d.e_magic != IMAGE_DOS_SIGNATURE ||
        !rd63(h, (DWORD)b->pid, base + d.e_lfanew, &n, sizeof n) || n.Signature != IMAGE_NT_SIGNATURE) return S_ACCESS63;
    memset(out, 0, p == 8 ? 64 : 48);
    *(ULONG_PTR *)q = (ULONG_PTR)base + n.OptionalHeader.AddressOfEntryPoint; q += p == 8 ? 16 : 8;                  /* (behind the address: ZeroBits) */
    ((SIZE_T *)q)[0] = (SIZE_T)n.OptionalHeader.SizeOfStackReserve; ((SIZE_T *)q)[1] = (SIZE_T)n.OptionalHeader.SizeOfStackCommit; q += 2 * p;
    *(ULONG *)q = n.OptionalHeader.Subsystem;
    ((WORD *)q)[2] = n.OptionalHeader.MinorSubsystemVersion; ((WORD *)q)[3] = n.OptionalHeader.MajorSubsystemVersion;
    ((WORD *)q)[4] = n.OptionalHeader.MajorOperatingSystemVersion; ((WORD *)q)[5] = n.OptionalHeader.MinorOperatingSystemVersion;
    ((WORD *)q)[6] = n.FileHeader.Characteristics; ((WORD *)q)[7] = n.OptionalHeader.DllCharacteristics; ((WORD *)q)[8] = n.FileHeader.Machine;
    q[18] = n.OptionalHeader.SizeOfCode != 0; q[19] = 0;
    ((ULONG *)q)[5] = n.OptionalHeader.LoaderFlags; ((ULONG *)q)[6] = n.OptionalHeader.SizeOfImage; ((ULONG *)q)[7] = n.OptionalHeader.CheckSum;
    return 0;
}
static ULONG cookie63(void)
{
    static LONG c; LARGE_INTEGER t;
    if (!c) { QueryPerformanceCounter(&t); t.LowPart = (t.LowPart ^ GetTickCount() * 0x9E3779B1UL ^ GetCurrentProcessId() * 0x85EBCA6BUL) * 0xC2B2AE35UL; if (!t.LowPart) t.LowPart = 0x2545F491UL; rexl_cas(&c, (LONG)t.LowPart, 0); }
    return (ULONG)c;
}
#define NEED63(n) do { *need = (ULONG)(n); if (len != (ULONG)(n)) return S_LEN63; if (!buf) return S_AV63; } while (0)
#define KNOW63    do { if (st < 0) return st; } while (0)                                                           /* (length and buffer are looked at before the handle) */
static LONG ask63(HANDLE h, const PB63 *b, LONG st, int cls, BYTE *buf, ULONG len, PULONG need)
{
    ULONG v = 0; int n;
    switch (cls) {
    case 18: NEED63(2); KNOW63; n = (int)b->pri; buf[0] = 0;                                                        /* (from the base priority: a process that is over still has one) */
        buf[1] = (BYTE)(n < 6 ? 1 : n < 7 ? 5 : n < 10 ? 2 : n < 12 ? 6 : n < 16 ? 3 : 4); return 0;
    case 23: { DWORD m = GetLogicalDrives(); char r[4]; NEED63(36); KNOW63; memset(buf, 0, 36); *(ULONG *)buf = m; lstrcpyA(r, "A:\\"); for (n = 0; n < 26; n++) if (m & (1UL << n)) { r[0] = (char)('A' + n); buf[4 + n] = (BYTE)GetDriveTypeA(r); } return 0; }
    case 22: case 24: case 28: case 29: case 75: NEED63(4); KNOW63; *(ULONG *)buf = 0; return 0;
    case 26: NEED63(sizeof(ULONG_PTR)); KNOW63; *(ULONG_PTR *)buf = 0; return 0;
    case 27: case 43: {
        WCHAR *w; DWORD k = 1024;
        KNOW63; if (!(w = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, 1024 * sizeof(WCHAR)))) return (LONG)0xC0000017L;
        if (b->exitst != STILL_ACTIVE) {
            WCHAR d[4], t[MAX_PATH]; int m = 0; k = (DWORD)kid63(h, (DWORD)b->pid, w, 512); st = S_ENDS63;
            if (k && cls == 27 && w[1] == ':') { d[0] = w[0]; d[1] = ':'; d[2] = 0; m = QueryDosDeviceW(d, t, MAX_PATH) ? lstrlenW(t) : 0; if (m) { memmove(w + m, w + 2, (k - 1) * sizeof(WCHAR)); memcpy(w, t, m * sizeof(WCHAR)); k += m - 2; } }
            if (k) st = str63(buf, len, need, w, (int)k);
        } else if (!rex_QueryFullProcessImageNameW(h, cls == 27 ? 1 : 0, w, &k)) st = GetLastError() == ERROR_ACCESS_DENIED ? S_ACCESS63 : (LONG)0xC0000001L; else st = str63(buf, len, need, w, (int)k);
        HeapFree(GetProcessHeap(), 0, w); return st; }
    case 30: case 31: {
        QIP63 q = (QIP63)rexl_proc("NTDLL.DLL", "NtQueryInformationProcess"); ULONG_PTR port = 0; ULONG x;
        NEED63(cls == 30 ? sizeof(HANDLE) : 4); KNOW63; if (q) q(h, 7 /* ProcessDebugPort */, &port, sizeof port, &x);
        if (cls == 31) { *(ULONG *)buf = !port; return 0; }
        *(HANDLE *)buf = NULL; return port ? S_NOT63 : S_NOPORT63; }                                                 /* (its debugger sits at a port; there is no object to hand out) */
    case 33: NEED63(4); KNOW63; *(ULONG *)buf = me63(h, (DWORD)b->pid) ? (ULONG)g_io63 : 2; return 0;
    case 39: NEED63(4); KNOW63; *(ULONG *)buf = me63(h, (DWORD)b->pid) ? (ULONG)g_page63 : 5; return 0;
    case 34: NEED63(4); KNOW63; if (!me63(h, (DWORD)b->pid)) return S_PARAM63; *(ULONG *)buf = 2; return 0;
    case 36: if (h != GetCurrentProcess()) return S_PARAM63; NEED63(4); *(ULONG *)buf = cookie63(); return 0;
    case 37: NEED63(sizeof(PVOID) == 8 ? 64 : 48); KNOW63; return image63(h, b, buf);
    case 38: { ULONGLONG t = 0; NEED63(16); KNOW63; rex_QueryProcessCycleTime(h, &t); ((ULONGLONG *)buf)[0] = t; ((ULONGLONG *)buf)[1] = 0; return 0; }
    case 47: *need = 2; if (len < 2) return S_LEN63; if (!buf) return S_AV63; KNOW63; *(WORD *)buf = 0; return 0;
    case 50: case 60: {
        WCHAR *w;
        KNOW63; if (b->exitst != STILL_ACTIVE) return S_ENDS63;
        if (!(w = text63(h, b, sizeof(PVOID) == 8 ? (cls == 60 ? 0x70 : 0xB0) : (cls == 60 ? 0x40 : 0x70), &n))) return S_ACCESS63;
        if (cls == 60) st = str63(buf, len, need, w, n);
        else {
            BYTE *pp = params63(h, b);
            *need = 6 + (ULONG)(n + 1) * sizeof(WCHAR); if (*need < 8) *need = 8;
            if (len < *need) st = S_LEN63; else if (!buf) st = S_AV63;
            else { rd63(h, (DWORD)b->pid, pp + (sizeof(PVOID) == 8 ? 0xA4 : 0x68), buf, 4); *(WORD *)(buf + 4) = (WORD)(n * sizeof(WCHAR)); memcpy(buf + 6, w, (n + 1) * sizeof(WCHAR)); st = 0; }
        }
        HeapFree(GetProcessHeap(), 0, w); return st; }
    case 51: case 58: KNOW63; return handles63((DWORD)b->pid, cls == 51, buf, len, need);
    case 52: NEED63(8); KNOW63; n = *(int *)buf; if (n == 0) { BYTE dep[8]; if (!rex_GetProcessMitigationPolicy(h, 0, dep, 8)) return S_PARAM63; memcpy(buf + 4, dep, 4); return 0; }
        return rex_GetProcessMitigationPolicy(h, n, buf + 4, 4) ? 0 : S_PARAM63;
    case 61: NEED63(1); KNOW63; buf[0] = 0; return 0;
    case 77: NEED63(12); KNOW63; ((ULONG *)buf)[0] = 1; ((ULONG *)buf)[1] = ((ULONG *)buf)[2] = 0; return 0;
    }
    return S_CLASS63;
}
DWORD rexsh_syspid(void);                                                       /* shimapi29.c */
REXAPI LONG WINAPI rex_NtQueryInformationProcess(HANDLE h, int cls, PVOID buf, ULONG len, PULONG ret)
{
    QIP63 q = GetVersion() & 0x80000000UL ? NULL : (QIP63)rexl_proc("NTDLL.DLL", "NtQueryInformationProcess"); PB63 b; LONG st, r; ULONG need = 0; DWORD lo, hi;
    memset(&b, 0, sizeof b);
    if (q) {
        st = q(h, cls, buf, len, ret);
        if (cls == 0 && st >= 0 && sizeof(void *) == 4 && len >= 24 && rexsh_ppid_override("NtQueryInformationProcess"))      /* (what NT 3.1 has there comes from the kernel's stack) */
            ((PB63 *)buf)->ppid = rexpp_born(h, &lo, &hi) ? rexpp_of((DWORD)((PB63 *)buf)->pid, lo, hi) : 0;
        if (cls == 0 && st >= 0 && sizeof(void *) == 4 && len >= 24 && !((PB63 *)buf)->ppid && rexsh_ppid_override("NtQueryInformationProcess") && (DWORD)((PB63 *)buf)->pid != rexsh_syspid())
            ((PB63 *)buf)->ppid = rexsh_syspid();                /* (nobody wrote it down) */
        if (st != S_CLASS63 || cls < 7) return st;
        r = q(h, 0, &b, sizeof b, &need); need = 0;
    } else {                                                                                                        /* Windows 9x: this process only */
        r = me63(h, 0) ? 0 : S_NOT63; b.exitst = STILL_ACTIVE; b.peb = (BYTE *)rexl_proc("REXCORE.DLL", "RexPeb"); b.aff = 1; b.pri = 8; b.pid = GetCurrentProcessId();
        if (cls == 0) { if (ret) *ret = sizeof b; if (len != sizeof b) return S_LEN63; if (!buf) return S_AV63; if (r < 0) return r; memcpy(buf, &b, sizeof b); return 0; }
        if (cls == 7) { if (ret) *ret = sizeof(ULONG_PTR); if (len != sizeof(ULONG_PTR)) return S_LEN63; if (!buf) return S_AV63; if (r < 0) return r; *(ULONG_PTR *)buf = 0; return 0; }
    }
    st = ask63(h, &b, r, cls, (BYTE *)buf, len, &need);
    if (ret && st != S_CLASS63) *ret = need;
    return st;
}
HANDLE rexsh_low_use(HANDLE t, HANDLE *mine); void rexsh_low_done(HANDLE mine);
REXAPI LONG WINAPI rex_NtSetInformationProcess(HANDLE h, int cls, PVOID buf, ULONG len)
{
    SIP63 s = GetVersion() & 0x80000000UL ? NULL : (SIP63)rexl_proc("NTDLL.DLL", "NtSetInformationProcess"); QIP63 q = (QIP63)rexl_proc("NTDLL.DLL", "NtQueryInformationProcess"); PB63 b; LONG st; ULONG v, n;
    memset(&b, 0, sizeof b);
    if (s && q) {
        if (cls == 9 && buf && len == 2 * sizeof(HANDLE)) {                            /* ProcessAccessToken: the token, a thread (shimapi463.c) */
            HANDLE m, u[2]; u[0] = rexsh_low_use(((HANDLE *)buf)[0], &m); u[1] = ((HANDLE *)buf)[1]; if (!u[0] && m) return (LONG)0xC0000022L; st = s(h, cls, u, len); rexsh_low_done(m); return st;
        }
        st = s(h, cls, buf, len); if (st != S_CLASS63 || cls < 7) return st;
        st = q(h, 0, &b, sizeof b, &n); if (st < 0) return st;
    } else { if (!me63(h, 0)) return S_NOT63; b.pid = GetCurrentProcessId(); }
#define SIZE63(k) do { if (len != (ULONG)(k)) return S_LEN63; if (!buf) return S_AV63; } while (0)
    switch (cls) {
    case 18: SIZE63(2); v = ((BYTE *)buf)[1]; if (!v || v > 6) return S_PARAM63;
        if (v == 5 || v == 6) v = v == 5 ? 0x4000UL : 0x8000UL; else v = v == 1 ? IDLE_PRIORITY_CLASS : v == 3 ? HIGH_PRIORITY_CLASS : v == 4 ? REALTIME_PRIORITY_CLASS : NORMAL_PRIORITY_CLASS;
        return SetPriorityClass(h, v) ? 0 : S_ACCESS63;
    case 21: SIZE63(sizeof(ULONG_PTR)); return rex_SetProcessAffinityMask(h, *(ULONG_PTR *)buf) ? 0 : GetLastError() == ERROR_INVALID_PARAMETER ? S_PARAM63 : S_ACCESS63;
    case 22: SIZE63(4); return *(ULONG *)buf ? S_NOT63 : 0;                                                         /* the boost cannot be turned off here */
    case 29: SIZE63(4); return *(ULONG *)buf ? S_PRIV63 : 0;
    case 33: SIZE63(4); v = *(ULONG *)buf; if (v > 4) return S_PARAM63; if (v > 2) return S_PRIV63; if (me63(h, (DWORD)b.pid)) g_io63 = (LONG)v; return 0;
    case 39: SIZE63(4); v = *(ULONG *)buf; if (!v || v > 5) return S_PARAM63; if (me63(h, (DWORD)b.pid)) g_page63 = (LONG)v; return 0;
    case 34: SIZE63(4); if (!me63(h, (DWORD)b.pid)) return S_PARAM63; return *(ULONG *)buf & 1 ? S_NOT63 : 0;       /* MEM_EXECUTE_OPTION_DISABLE: there is no such protection */
    case 52: SIZE63(8); if (!me63(h, (DWORD)b.pid)) return S_ACCESS63; return rex_SetProcessMitigationPolicy(*(int *)buf, (BYTE *)buf + 4, 4) ? 0 : S_NOT63;
    case 77: SIZE63(12); return ((ULONG *)buf)[0] == 1 && !(((ULONG *)buf)[1] & ~5UL) ? 0 : S_PARAM63;
    case 40: return S_NOT63;                                                                                        /* a callback behind every system call */
    }
#undef SIZE63
    return S_CLASS63;
}
/* the machine itself, asked by a program that may run in an emulation of an older one: here it never does */
REXAPI LONG WINAPI rex_RtlGetNativeSystemInformation(int cls, PVOID buf, ULONG len, PULONG ret) { return rex_NtQuerySystemInformation(cls, buf, len, ret); }
REXAPI LONG WINAPI rex_NtCreateDebugObject(PHANDLE h, DWORD access, PVOID oa, ULONG fl)
{
    typedef LONG (WINAPI *P)(PHANDLE, DWORD, PVOID, ULONG); P f = GetVersion() & 0x80000000UL ? NULL : (P)rexl_proc("NTDLL.DLL", "NtCreateDebugObject");
    if (f) return f(h, access, oa, fl);
    if (!h) return S_AV63;
    *h = NULL;
    return (LONG)0xC0000002L;                                                                                       /* STATUS_NOT_IMPLEMENTED */
}
/* the process that started this one, 0: not known (shimapi345.c; Windows NT) */
DWORD rexsh_parent(void)
{
    typedef LONG (WINAPI *Q)(HANDLE, ULONG, PVOID, ULONG, PULONG); Q q = (Q)GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "NtQueryInformationProcess"); PB63 b; DWORD lo, hi; ULONG x = 0;
    memset(&b, 0, sizeof b);
    if (!q || q(GetCurrentProcess(), 0, &b, sizeof b, &x) < 0) return 0;
    if (b.ppid) return (DWORD)b.ppid;
    return rexpp_born(GetCurrentProcess(), &lo, &hi) ? rexpp_of(GetCurrentProcessId(), lo, hi) : 0;
}
