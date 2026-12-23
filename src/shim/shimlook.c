/*
 * shimlook.c - RetroExtender shim: the system's functions are looked up once
 * by ages2001
 *
 * Most functions of REXSHIM ask first whether the system has them:
 * GetModuleHandle and GetProcAddress.  Both take the loader's lock (on Windows
 * NT 3.1 a kernel object, NtWaitForProcessMutant), and a program may call from
 * a place where that must not happen.  Measured on NT 3.1 with Chrome 159: the
 * main thread held the lock of its memory allocator and gave pages back
 * (DiscardVirtualMemory, looked up here at every call); another thread was
 * ending, inside LdrShutdownThread with the loader's lock, and freed memory.
 * Each waited for the other for ever.
 *
 * So the lookups of REXSHIM's own code come here (rex.h turns GetProcAddress
 * and GetModuleHandleA into these, for the sources of src/shim only).  For the
 * DLLs that stay as long as REXSHIM - it is bound to them; and itself, which
 * many functions ask for to tell their own exports from the system's - an answer is kept,
 * "none" as well, and the functions allocators and locks call are asked for
 * when REXSHIM is loaded.  Every other DLL may go and come back: asked each
 * time, as before.
 */
#include <windows.h>
#include "rex.h"
#include "rexlegacy.h"
#undef GetProcAddress
#undef GetModuleHandleA

/* shimmain.c: the modules REXSHIM is linked to, without the loader's lock */
FARPROC rexsh_export(HMODULE m, LPCSTR n, int *known);
int rexsh_own_code(const void *p);
static FARPROC ask(HMODULE m, LPCSTR n)                 /* GetProcAddress */
{
    int known; FARPROC p = rexsh_export(m, n, &known);
    if (!known) return (GetProcAddress)(m, n);
    if (!p) SetLastError(ERROR_PROC_NOT_FOUND);
    return p;
}

static struct { const char *n; int len; HMODULE h; } g_stay[] = { { "KERNEL32.DLL", 12, 0 }, { "NTDLL.DLL", 9, 0 }, { "USER32.DLL", 10, 0 }, { "GDI32.DLL", 9, 0 }, { "ADVAPI32.DLL", 12, 0 },
    { "REXSHIM.DLL", 11, 0 }, { "REXCORE.DLL", 11, 0 }, { "REXUNI.DLL", 10, 0 } };           /* (the last two: once they are there) */
#define STAY (int)(sizeof g_stay / sizeof g_stay[0])
#define LOOKN 4096                                       /* (REXSHIM knows some 900 names) */
static struct { volatile LONG st; DWORD h1, h2; HMODULE m; FARPROC f; } g_look[LOOKN];     /* st: 0 free, 1 being written, 2 valid */

static int same_dll(const char *a, const char *b, int n)  /* b: in capitals, with ".DLL"; a may be without */
{
    int i;
    for (i = 0; i < n && a[i]; i++) if ((a[i] >= 'a' && a[i] <= 'z' ? a[i] - 32 : a[i]) != b[i]) return 0;
    return i == n ? !a[n] : i == n - 4;
}
HMODULE rexsh_gmh(const char *n)
{
    int i;
    if (n) for (i = 0; i < STAY; i++) if (same_dll(n, g_stay[i].n, g_stay[i].len)) return g_stay[i].h ? g_stay[i].h : (g_stay[i].h = GetModuleHandleA(n));
    return GetModuleHandleA(n);
}
#include "rexfix.h"
/* CRYPT32 and WINTRUST from before Internet Explorer 5: nothing of them is used, the whole set is REXSHIM's (rexfix.h).
 * Asked here, where GetProcAddress is the system's. */
int rexsh_oldcrypt(const char *fn) { return rexfix_oldcrypt(fn); }
/* "does the host really have this function?" - the reasons are in shimhost.h */
static FARPROC checked(HMODULE m, LPCSTR n)
{
    DWORD e = GetLastError(); FARPROC p = ask(m, n);
    if (!p) SetLastError(e);             /* a program sees no error of a question it did not ask (Wine's locale and sync tests: 127) */
    if (p && ((ULONG_PTR)n >> 16) != 0 && rexfix_oldcrypt(n) && (m == GetModuleHandleA("CRYPT32.DLL") || m == GetModuleHandleA("WINTRUST.DLL"))) return NULL;
    if ((GetVersion() & 0x80000000UL) && ((ULONG_PTR)n >> 16) != 0) {
        int L = lstrlenA(n), stub = p && (rexl_stub9xn(n, p) || rexl_empty9x(n, p));
        if (L && n[L - 1] != 'W') { if (stub) return NULL; }
        else if (L && (stub || !p)) {                                /* REXUNI's, as in REXSHIM's own import table (rexwide9.h) */
            HMODULE u = GetModuleHandleA("REXUNI.DLL"); FARPROC q = u && u != m ? (GetProcAddress)(u, n) : NULL;
            if (q) return q;
            SetLastError(e);
            if (stub) return NULL;                                   /* it only says "not implemented": REXSHIM does it itself */
        }
    }
    /* SHELL32 of Windows NT 3.5 / 3.51 exports the Windows 95 shell functions
     * as stubs: "push 3 / push 78h / call [SetLastErrorEx]" and a failure
     * value (SHFileOperation, SHGetSpecialFolderLocation, SHGetFileInfo,
     * ShellExecuteEx, Shell_NotifyIcon, ...; measured with SFTEST and by
     * disassembly).  Such an export is not the function. */
    if (p && !(GetVersion() & 0x80000000UL)) {
        const BYTE *c = (const BYTE *)p;
        if (c[0] == 0x6A && c[1] == 0x03 && c[2] == 0x6A && c[3] == 0x78 && c[4] == 0xFF && c[5] == 0x15) return NULL;
    }
    /* REXSHIM's own function: on NT 3.x REXCORE adds REXSHIM's functions to
     * the export tables of the system DLLs (programs that read export tables
     * themselves find them there), so a "does the system have it" lookup can
     * come back to REXSHIM - that is the system not having it */
    return p && rexsh_own_code((const void *)p) ? NULL : p;
}
static FARPROC look(HMODULE m, const char *fn, int how)          /* how 1: checked() decides, and a program's last error stays; 0: the system's answer */
{
    DWORD h1 = 2166136261UL, h2 = how ? 5381 : 52711, i, k, at; const unsigned char *p; FARPROC f; int s;
    if ((ULONG_PTR)fn < 0x10000) return how ? checked(m, fn) : ask(m, fn);        /* by number */
    for (s = 0; s < STAY && g_stay[s].h != m; s++) ;
    if (s == STAY || !m) return how ? checked(m, fn) : ask(m, fn);
    for (p = (const unsigned char *)fn; *p; p++) { h1 = (h1 ^ *p) * 16777619UL; h2 = h2 * 33 + *p; }
    at = h1 + (DWORD)s * 97 + (DWORD)how * 31;
    for (i = 0; i < 64; i++) {
        k = (at + i) & (LOOKN - 1);
        if (g_look[k].st == 2) {
            if (g_look[k].h1 != h1 || g_look[k].h2 != h2 || g_look[k].m != m) continue;
            if (!g_look[k].f && !how) SetLastError(ERROR_PROC_NOT_FOUND);
            return g_look[k].f;
        }
        if (g_look[k].st == 0) break;
    }
    f = how ? checked(m, fn) : ask(m, fn);
    if (how && p[-1] == 'W' && (GetVersion() & 0x80000000UL)) return f;                      /* (REXUNI may still be on its way) */
    for (; i < 64; i++) {
        k = (at + i) & (LOOKN - 1);
        if (g_look[k].st == 0 && rexl_cas((long volatile *)&g_look[k].st, 1, 0) == 0) { g_look[k].h1 = h1; g_look[k].h2 = h2; g_look[k].m = m; g_look[k].f = f; g_look[k].st = 2; break; }
    }
    return f;
}
FARPROC rexsh_gpa(HMODULE m, LPCSTR n) { return look(m, n, 1); }         /* the sources with shimhost.h */
FARPROC rexsh_gpn(HMODULE m, LPCSTR n) { return look(m, n, 0); }         /* the others */
/* DllMain, before anything else: the loader's lock is this thread's here */
void rexsh_look_init(HINSTANCE self)
{
    static const char *const now[] = {
        "DiscardVirtualMemory", "OfferVirtualMemory", "ReclaimVirtualMemory", "PrefetchVirtualMemory", "VirtualAlloc2", "MapViewOfFile3", "UnmapViewOfFile2",
        "GetTickCount64", "QueryUnbiasedInterruptTime", "GetSystemTimePreciseAsFileTime", "GetSystemTimeAsFileTime", "FlsAlloc", "FlsFree", "FlsGetValue", "FlsSetValue",
        "TryEnterCriticalSection", "InitializeCriticalSectionEx", "InitializeCriticalSectionAndSpinCount", "SetCriticalSectionSpinCount", "SwitchToThread", "GetCurrentProcessorNumber",
        "HeapSetInformation", "HeapQueryInformation", "GetProcessMitigationPolicy", "IsProcessorFeaturePresent", "QueryThreadCycleTime", "GetThreadId", "GetProcessId", NULL };
    int i; DWORD e = GetLastError();
    for (i = 0; i < STAY; i++) g_stay[i].h = !lstrcmpA(g_stay[i].n, "REXSHIM.DLL") ? (HMODULE)self : GetModuleHandleA(g_stay[i].n);
    for (i = 0; now[i]; i++) { rexsh_gpa(g_stay[0].h, now[i]); rexsh_gpn(g_stay[0].h, now[i]); }
    SetLastError(e);
}
