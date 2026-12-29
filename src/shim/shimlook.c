/*
 * shimlook.c - RetroExtender shim: the system's functions are looked up once
 * by the Retro Driver Consortium (initial development: ages2001)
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
 * when REXSHIM is loaded.  Every other DLL may go and come back: looked for
 * each time, in the loader's list (listed, below).
 */
#include <windows.h>
#include "rex.h"
#include "rexlegacy.h"
/* names compared without a look at capital letters: the reasons are in shimhost.h */
int rexsh_cmpia(LPCSTR a, LPCSTR b)
{
    LPCSTR p = a, q = b; int x, y;
    if (!a || !b) return (lstrcmpiA)(a, b);
    for (;; p++, q++) {
        x = (unsigned char)*p; y = (unsigned char)*q;
        if ((x | y) & 0x80) return (lstrcmpiA)(a, b);
        if (x >= 'A' && x <= 'Z') x += 32;
        if (y >= 'A' && y <= 'Z') y += 32;
        if (x != y) return x < y ? -1 : 1;
        if (!x) return 0;
    }
}
#define lstrcmpiA(a, b) rexsh_cmpia(a, b)
#undef GetProcAddress
#undef GetModuleHandleA
#undef GetModuleFileNameA
#undef GetModuleFileNameW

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
/* Every other DLL: read in the loader's list, without its lock.  A thread that fetches a message asks "is REXDX.DLL
 * there?"; another one held the lock - in FreeLibrary, whose DLL let go of a COM object of the first thread - and
 * waited for that very message to be answered (InstallShield 6's engine at the end of a set-up, on NT 3.1).
 * An entry may go while it is read: every address is tried first, and a list that ends nowhere means the system is
 * asked - as for a DLL that is just coming or going.  *known 0: nothing is known. */
#if !defined(_WIN64)
#if defined(__WATCOMC__)
BYTE *peblook(void);
#pragma aux peblook = "mov eax,fs:[30h]" value [eax] modify [eax];
#else
static BYTE *peblook(void) { BYTE *p; __asm__("movl %%fs:0x30,%0" : "=r"(p)); return p; }
#endif
static BYTE *ldrlook(void)                                /* the list's head; NULL: none to be read */
{
    static int st; BYTE *p;
    if (!st) st = GetVersion() & 0x80000000UL ? 2 : 1;                       /* (Windows 9x: another loader, another process block) */
    if (st == 2) return NULL;
    p = peblook();
    if (!p || IsBadReadPtr(p, 0x10) || !(p = *(BYTE **)(p + 0x0C)) || IsBadReadPtr(p, 0x14)) return NULL;
    return p + 0x0C;
}
static HMODULE listed(const char *n, int *known)
{
    BYTE *head, *e; int L, dot = 0, i, k; const WCHAR *w;
    *known = 0;
    for (L = 0; n[L]; L++) { if (n[L] == '\\' || n[L] == '/' || n[L] == ':' || (BYTE)n[L] >= 0x80 || L >= 60) return NULL; if (n[L] == '.') dot = 1; }
    if (!L) return NULL;
    if ((head = ldrlook()) == NULL) return NULL;
    for (e = *(BYTE **)head, k = 0; e != head; e = *(BYTE **)e, k++) {
        if (k >= 1024 || !e || ((ULONG_PTR)e & 3) || IsBadReadPtr(e, 0x3C)) return NULL;
        if (*(WORD *)(e + 0x2C) != (L + (dot ? 0 : 4)) * 2) continue;
        w = *(const WCHAR **)(e + 0x30);
        if (!w || IsBadReadPtr(w, *(WORD *)(e + 0x2C))) return NULL;
        for (i = 0; i < L; i++) if ((w[i] >= 'a' && w[i] <= 'z' ? w[i] - 32 : w[i]) != (n[i] >= 'a' && n[i] <= 'z' ? n[i] - 32 : n[i])) break;
        if (i < L || (!dot && (w[L] != '.' || (w[L + 1] | 32) != 'd' || (w[L + 2] | 32) != 'l' || (w[L + 3] | 32) != 'l'))) continue;
        if ((*(DWORD *)(e + 0x34) & 0x7000) != 0x4000) return NULL;          /* being loaded or let go (1000h, 2000h), start code not run (4000h): the lock says when */
        *known = 1;
        return *(HMODULE *)(e + 0x18);
    }
    *known = 1;
    return NULL;
}
/* the module's file, as the list has it (NULL: the program's); its length in letters, 0: ask the system */
static int pathlook(HMODULE m, const WCHAR **w)
{
    BYTE *head = ldrlook(), *e; int k, n;
    if (!head) return 0;
    for (e = *(BYTE **)head, k = 0; e != head; e = *(BYTE **)e, k++) {
        if (k >= 1024 || !e || ((ULONG_PTR)e & 3) || IsBadReadPtr(e, 0x3C)) return 0;
        if (m ? *(HMODULE *)(e + 0x18) != m : (*(DWORD *)(e + 0x34) & 4 /* LDRP_IMAGE_DLL */) != 0) continue;
        n = *(WORD *)(e + 0x24) / 2; *w = *(const WCHAR **)(e + 0x28);
        return n > 3 && *w && !IsBadReadPtr(*w, n * 2) && (*w)[1] == ':' ? n : 0;
    }
    return 0;
}
#endif
DWORD rexsh_gmfw(HMODULE m, LPWSTR f, DWORD cch)
{
#if !defined(_WIN64)
    const WCHAR *w; int n = pathlook(m, &w), i;
    if (n && f && (DWORD)n < cch) { for (i = 0; i < n; i++) f[i] = w[i]; f[n] = 0; return (DWORD)n; }
#endif
    return GetModuleFileNameW(m, f, cch);
}
DWORD rexsh_gmfa(HMODULE m, LPSTR f, DWORD cb)
{
#if !defined(_WIN64)
    const WCHAR *w; int n = pathlook(m, &w), i;
    if (n && f && (DWORD)n < cb) {
        for (i = 0; i < n && w[i] < 0x80; i++) f[i] = (char)w[i];
        if (i == n) { f[n] = 0; return (DWORD)n; }               /* (other letters: the system knows which code page) */
    }
#endif
    return GetModuleFileNameA(m, f, cb);
}
/* OLE32, OLEAUT32 and RPCRT4 that REXLDR put beside the program because the system's own are too old for it (RXOLE32.DLL ...) are
 * the ones the program works with, so "the program's OLE32" is that one for all of REXSHIM (LoadLibraryA in shimhost.h does the
 * same).  Measured on NT 3.51 with Chrome's updater: CoInitializeEx went to the copy, CoCreateInstance to NT 3.51's OLE32,
 * which had not been told of the thread and does not know CLSID_GlobalOptions - the updater ended itself. */
/* Not when it was only brought along: a server of REX's COM\ folder (VBSCRIPT.DLL, JSCRIPT.DLL ...) has its RXOLE32.DLL from there, while
 * the program works with the system's, on which it called CoInitialize.  Measured on NT 3.51 (src/test/scrtst.c): the first script
 * engine worked, every class after it was refused with CO_E_NOTINITIALIZED - Windows Installer's script actions, Java 21's set-up
 * (there REXNET.DLL had brought it, from REX's own folder).
 * sys: the system's DLL; where that is not in the process (Windows NT 3.1 has none) the copy is the one there is */
static HMODULE last[4]; static char is[4]; static int at;
static int brought(HMODULE m, const char *sys)
{
    char p[MAX_PATH]; DWORD e; int i, n, k;
    if (!m || !GetModuleHandleA(sys)) return 0;
    for (i = 0; i < 4; i++) if (last[i] == m) return is[i];
    e = GetLastError(); k = 0; n = (int)GetModuleFileNameA(m, p, MAX_PATH - 12);
    if (n > 0 && n < MAX_PATH - 12) {
        while (n > 0 && p[n - 1] != '\\') n--;
        if (n > 5 && p[n - 5] == '\\' && (p[n - 4] | 32) == 'c' && (p[n - 3] | 32) == 'o' && (p[n - 2] | 32) == 'm') n -= 4;
        lstrcpyA(p + n, "REXLDR.EXE"); k = GetFileAttributesA(p) != 0xFFFFFFFFUL;           /* COM\, or REX's folder itself (REXNET.DLL's); those of RT\ are given to the program */
    }
    i = at; at = (at + 1) & 3; last[i] = NULL; is[i] = (char)k; last[i] = m;
    { char w[MAX_PATH]; void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b); w[0] = 0; GetModuleFileNameA(m, w, MAX_PATH); rexsh_trace(k ? "brought along by one of REX's own DLLs, the program keeps the system's:" : "the program works with REX's:", w, (DWORD)(ULONG_PTR)m, 0); }
    SetLastError(e);
    return k;
}
static HMODULE gmh(const char *n);
/* A copy from RT\ can be either: given to the program, or loaded for a DLL of REX's (Java 21's set-up: for REXNET.DLL).  The system's
 * OLE32 is asked whether this thread called CoInitialize on it; once it did, that one is the program's.  Before a class is made (shimapi11.c, shimapi49.c) */
void rexsh_ole_whose(void)
{
    typedef HRESULT (WINAPI *P)(const GUID *, DWORD, void *, const GUID *, void **);
    static const GUID none = { 0 }, fac = { 1, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }; static int done; HMODULE m, o; P f; void *u = NULL; int i; DWORD v = GetVersion();
    if (done || (v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3 || HIBYTE(LOWORD(v)) < 50 || (m = gmh("RXOLE32.DLL")) == NULL || (o = GetModuleHandleA("OLE32.DLL")) == NULL) return;
    if (brought(m, "OLE32.DLL")) { done = 1; return; }
    f = (P)GetProcAddress(o, "CoGetClassObject");
    if (!f || f(&none, 1 /* CLSCTX_INPROC_SERVER */, NULL, &fac, &u) == (HRESULT)0x800401F0L) return;       /* (not on the system's: nothing changes, asked again next time) */
    for (i = 0; i < 4; i++) if (last[i] == m) is[i] = 1;
    done = 1;
    { void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b); rexsh_trace("CoInitialize was called on the system's OLE32: the program keeps that one", NULL, (DWORD)(ULONG_PTR)m, (DWORD)(ULONG_PTR)o); }
}
static HMODULE beside(const char *n)
{
    static const char *const own[3] = { "OLE32.DLL", "OLEAUT32.DLL", "RPCRT4.DLL" }, *const al[3] = { "RXOLE32.DLL", "RXOLEAUT.DLL", "RXRPCRT4.DLL" }; int i;
    if (n[0] != 'O' && n[0] != 'o' && n[0] != 'R' && n[0] != 'r') return NULL;
    for (i = 0; i < 3; i++) if (!lstrcmpiA(n, own[i])) { HMODULE m = gmh(al[i]); return m && brought(m, own[i]) ? NULL : m; }
    return NULL;
}
HMODULE rexsh_gmh(const char *n)
{
    HMODULE b;
    if (n && (b = beside(n)) != NULL) return b;
    b = gmh(n);
    return b && n && (n[0] == 'R' || n[0] == 'r') && !lstrcmpiA(n, "RXOLE32.DLL") && brought(b, "OLE32.DLL") ? NULL : b;
}
static HMODULE gmh(const char *n)
{
    int i;
    if (n) for (i = 0; i < STAY; i++) if (same_dll(n, g_stay[i].n, g_stay[i].len)) return g_stay[i].h ? g_stay[i].h : (g_stay[i].h = GetModuleHandleA(n));
#if !defined(_WIN64)
    if (n) {
        int known; HMODULE m = listed(n, &known);
        if (known) { if (!m) SetLastError(ERROR_MOD_NOT_FOUND); return m; }
    }
#endif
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
    /* a function Windows NT 3.5 / 3.51 has in name only (rexlegacy.h) is not the function */
    if (p && rexl_stub35(((ULONG_PTR)n >> 16) != 0 ? n : NULL, (const void *)p)) return NULL;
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
