/*
 * shimapi13.c - RetroExtender missing-API implementations, batch 13
 * by ages2001
 *
 * The Windows 8 / 10 surface of current CPython (3.15, python.org's x86
 * embeddable build) and its bundled OpenSSL / sqlite / libffi, for Windows
 * 2000 and the older systems:
 *
 *   kernel32  AddDllDirectory / RemoveDllDirectory (recorded; the folders are
 *             searched through SetDllDirectoryW where the host has it),
 *             CopyFile2, GetCurrentThreadStackLimits (from the TEB and the
 *             stack's allocation), GetActiveProcessorCount, GetErrorMode,
 *             NeedCurrentDirectoryForExePathW, GetComputerNameExW,
 *             PathCchCombineEx / PathCchSkipRoot, CreateWaitableTimerExW /
 *             SetWaitableTimerEx, the fiber calls (the host's where it has
 *             fibers, NT 3.51+ / 98+), volume enumeration and process
 *             snapshots (documented "not supported" results)
 *   rpcrt4    UuidCreateSequential (a random UUID, RPC_S_UUID_LOCAL_ONLY)
 *   ws2_32    WSASend / WSARecv / WSASendTo / WSARecvFrom / WSAConnect /
 *             WSASocketA / WSAStringToAddressW / WSADuplicateSocketW over
 *             Winsock 1.1 (WSOCK32 on NT 3.x / 95), without overlapped I/O
 *   iphlpapi  if_nametoindex / if_indextoname / GetIfTable2Ex /
 *             ConvertInterfaceLuidToNameW (no interface table)
 *   crypt32   the certificate-store enumeration OpenSSL's CAPI engine uses
 *             (no system store: empty results)
 *   ole32 / oleaut32 / propsys / user32: ProgIDFromCLSID, GetErrorInfo,
 *             VariantToString, GetUserObjectInformationW
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#if defined(_WIN64) && !defined(__WATCOMC__)
#include <intrin.h>
#endif
#ifndef HRESULT_FROM_WIN32
#define HRESULT_FROM_WIN32(x) ((HRESULT)(x) <= 0 ? (HRESULT)(x) : (HRESULT)(((x) & 0x0000FFFF) | 0x80070000))
#endif
typedef VOID (WINAPI *RX13_FIBERFN)(LPVOID);
#define LPFIBER_START_ROUTINE RX13_FIBERFN

#define REXAPI
static FARPROC p13(const char *dll, const char *fn)
{
    HMODULE m = GetModuleHandleA(dll);
    if (!m) m = LoadLibraryA(dll);
    return m ? GetProcAddress(m, fn) : NULL;
}
static FARPROC host13(const char *dll, const char *fn)
{
    FARPROC f = p13(dll, fn);
    HMODULE self = GetModuleHandleA("REXSHIM.DLL");
    MEMORY_BASIC_INFORMATION mi;
    if (f && self && VirtualQuery((LPCVOID)f, &mi, sizeof mi) && mi.AllocationBase == (PVOID)self) return NULL;
    return f;
}
#define K13(fn) host13("KERNEL32.DLL", fn)
static int wl13(LPCWSTR s) { int n = 0; if (s) while (s[n]) n++; return n; }

/* ---- DLL directories ---------------------------------------------------- */
typedef struct rx13_dd { struct rx13_dd *next; WCHAR path[MAX_PATH]; } RX13_DD;
static RX13_DD *g_dd;
REXAPI PVOID WINAPI rex_AddDllDirectory(LPCWSTR path)
{
    typedef PVOID (WINAPI *P)(LPCWSTR);
    typedef BOOL (WINAPI *PS)(LPCWSTR);
    P h = (P)K13("AddDllDirectory"); PS sd = (PS)K13("SetDllDirectoryW");
    RX13_DD *d; int n = wl13(path);
    if (h) return h(path);
    if (!path || !n || n >= MAX_PATH) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    d = (RX13_DD *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *d);
    if (!d) return NULL;
    memcpy(d->path, path, (n + 1) * sizeof(WCHAR));
    d->next = g_dd; g_dd = d;
    if (sd) sd(path);                     /* XP SP1+: one extra search folder */
    return (PVOID)d;
}
REXAPI BOOL WINAPI rex_RemoveDllDirectory(PVOID cookie)
{
    typedef BOOL (WINAPI *P)(PVOID);
    P h = (P)K13("RemoveDllDirectory");
    RX13_DD **pp;
    if (h) return h(cookie);
    for (pp = &g_dd; *pp; pp = &(*pp)->next)
        if (*pp == (RX13_DD *)cookie) { RX13_DD *d = *pp; *pp = d->next; HeapFree(GetProcessHeap(), 0, d); return TRUE; }
    SetLastError(ERROR_INVALID_PARAMETER);
    return FALSE;
}

/* SetDefaultDllDirectories (Windows 8, Windows 7 with KB2533623): the flags
 * are checked and kept; LoadLibraryEx's LOAD_LIBRARY_SEARCH_* flags are
 * mapped by REXCORE.  An older loader cannot be restricted to the given
 * folders; what it can do is not search the current folder, which
 * SetDllDirectoryW("") turns off where the host has it (XP SP1+).
 * Programs fail to start when this call fails (Process Explorer 17 exits
 * with its error code, measured on NT 3.51). */
static DWORD g_defdirs13;
REXAPI BOOL WINAPI rex_SetDefaultDllDirectories(DWORD f)
{
    typedef BOOL (WINAPI *P)(DWORD);
    typedef BOOL (WINAPI *PS)(LPCWSTR);
    P h = (P)K13("SetDefaultDllDirectories"); PS sd;
    if (h) return h(f);
    if (!f || (f & ~0x00001F00UL)) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    g_defdirs13 = f;
    sd = (PS)K13("SetDllDirectoryW");
    if (sd) sd(L"");
    return TRUE;
}

/* ---- files, system ------------------------------------------------------ */
/* COPYFILE2_EXTENDED_PARAMETERS: dwSize, dwCopyFlags, pfCancel, pProgressRoutine, pvCallbackContext */
REXAPI HRESULT WINAPI rex_CopyFile2(LPCWSTR src, LPCWSTR dst, const DWORD *params)
{
    typedef HRESULT (WINAPI *P)(LPCWSTR, LPCWSTR, const DWORD *);
    P h = (P)K13("CopyFile2");
    BOOL fail = params && params[0] >= 8 && (params[1] & 1 /* COPY_FILE_FAIL_IF_EXISTS */);
    if (h) return h(src, dst, params);
    if (CopyFileW(src, dst, fail)) return S_OK;
    return HRESULT_FROM_WIN32(GetLastError());
}
static ULONG_PTR teb13(int off)
{
    ULONG_PTR v;
#if defined(__WATCOMC__)
    ULONG_PTR rd4(void);
    ULONG_PTR rd8(void);
#pragma aux rd4 = "mov eax, fs:[4]" value [eax];
#pragma aux rd8 = "mov eax, fs:[8]" value [eax];
    v = off == 4 ? rd4() : rd8();
#elif defined(_WIN64)
    v = (ULONG_PTR)(off == 4 ? __readgsqword(8) : __readgsqword(16));
#else
    if (off == 4) __asm__ volatile ("movl %%fs:4, %0" : "=r"(v));
    else          __asm__ volatile ("movl %%fs:8, %0" : "=r"(v));
#endif
    return v;
}
REXAPI void WINAPI rex_GetCurrentThreadStackLimits(PULONG_PTR low, PULONG_PTR high)
{
    typedef void (WINAPI *P)(PULONG_PTR, PULONG_PTR);
    P h = (P)K13("GetCurrentThreadStackLimits");
    MEMORY_BASIC_INFORMATION mi;
    if (h) { h(low, high); return; }
    *high = teb13(4);                              /* StackBase           */
    *low = teb13(8);                               /* committed limit     */
    if (VirtualQuery((LPCVOID)&mi, &mi, sizeof mi)) *low = (ULONG_PTR)mi.AllocationBase;   /* whole reservation */
}
REXAPI DWORD WINAPI rex_GetActiveProcessorCount(WORD grp)
{
    typedef DWORD (WINAPI *P)(WORD);
    P h = (P)K13("GetActiveProcessorCount");
    SYSTEM_INFO si;
    if (h) return h(grp);
    if (grp != 0 && grp != 0xFFFF) return 0;
    GetSystemInfo(&si);
    return si.dwNumberOfProcessors;
}
REXAPI UINT WINAPI rex_GetErrorMode(void)
{
    typedef UINT (WINAPI *P)(void);
    P h = (P)K13("GetErrorMode");
    UINT m;
    if (h) return h();
    m = SetErrorMode(0);
    SetErrorMode(m);
    return m;
}
REXAPI BOOL WINAPI rex_NeedCurrentDirectoryForExePathW(LPCWSTR name)
{
    typedef BOOL (WINAPI *P)(LPCWSTR);
    P h = (P)K13("NeedCurrentDirectoryForExePathW");
    int i;
    if (h) return h(name);
    for (i = 0; name && name[i]; i++) if (name[i] == '\\' || name[i] == '/') return TRUE;
    return GetEnvironmentVariableA("NoDefaultCurrentDirectoryInExePath", NULL, 0) == 0;
}
int n43_dnsname(int type, char *out, int cap);                 /* shimapi43.c */
REXAPI BOOL WINAPI rex_GetComputerNameExW(int type, LPWSTR buf, LPDWORD n)
{
    typedef BOOL (WINAPI *P)(int, LPWSTR, LPDWORD);
    P h = (P)K13("GetComputerNameExW");
    WCHAR nm[300]; DWORD L = MAX_COMPUTERNAME_LENGTH + 1;
    char dn[300]; int dl;
    if (h) return h(type, buf, n);
    if (!n || type < 0 || type > 7) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    /* the DNS names (1-3, 5-7) from the TCP/IP settings (shimapi43.c), the
     * NetBIOS name (0, 4) from the system */
    dl = n43_dnsname(type, dn, sizeof dn);
    if (dl >= 0) {
        for (L = 0; L < (DWORD)dl; L++) nm[L] = (WCHAR)(BYTE)dn[L];
        nm[L] = 0;
    }
    else if (!GetComputerNameW(nm, &L)) return FALSE;
    if (!buf || *n <= L) { *n = L + 1; SetLastError(ERROR_MORE_DATA); return FALSE; }
    memcpy(buf, nm, (L + 1) * sizeof(WCHAR));
    *n = L;
    return TRUE;
}
/* PathCchSkipRoot: "C:\", "\\server\share\", "\\?\C:\" */
REXAPI HRESULT WINAPI rex_PathCchSkipRoot(LPCWSTR p, LPCWSTR *end)
{
    typedef HRESULT (WINAPI *P)(LPCWSTR, LPCWSTR *);
    P h = (P)host13("API-MS-WIN-CORE-PATH-L1-1-0.DLL", "PathCchSkipRoot");
    LPCWSTR q = p;
    if (h) return h(p, end);
    if (!p || !end) return E_INVALIDARG;
    if (q[0] == '\\' && q[1] == '\\' && q[2] == '?' && q[3] == '\\') q += 4;
    if (((q[0] >= 'A' && q[0] <= 'Z') || (q[0] >= 'a' && q[0] <= 'z')) && q[1] == ':') {
        q += 2;
        if (*q == '\\') q++;
        *end = q;
        return S_OK;
    }
    if (q[0] == '\\' && q[1] == '\\') {
        int parts = 0;
        q += 2;
        while (*q && parts < 2) { if (*q == '\\') parts++; q++; }
        *end = q;
        return S_OK;
    }
    if (q[0] == '\\') { *end = q + 1; return S_OK; }
    return E_INVALIDARG;
}
REXAPI HRESULT WINAPI rex_PathCchCombineEx(LPWSTR out, SIZE_T cch, LPCWSTR a, LPCWSTR b, ULONG fl)
{
    typedef HRESULT (WINAPI *P)(LPWSTR, SIZE_T, LPCWSTR, LPCWSTR, ULONG);
    P h = (P)host13("API-MS-WIN-CORE-PATH-L1-1-0.DLL", "PathCchCombineEx");
    WCHAR tmp[2 * MAX_PATH + 2]; int n = 0, i;
    LPCWSTR root;
    (void)fl;
    if (h) return h(out, cch, a, b, fl);
    if (!out || !cch) return E_INVALIDARG;
    if (b && (b[0] == '\\' || (b[0] && b[1] == ':') || rex_PathCchSkipRoot(b, &root) == S_OK)) a = NULL;  /* b is rooted */
    if (a) for (i = 0; a[i] && n < 2 * MAX_PATH; i++) tmp[n++] = a[i];
    if (n && tmp[n - 1] != '\\' && b && b[0]) tmp[n++] = '\\';
    if (b) for (i = (n && b[0] == '\\') ? 1 : 0; b[i] && n < 2 * MAX_PATH; i++) tmp[n++] = b[i];
    tmp[n] = 0;
    /* fold "." and ".." */
    {
        WCHAR res[2 * MAX_PATH + 2]; int r = 0, k = 0;
        LPCWSTR rt = tmp;
        if (rex_PathCchSkipRoot(tmp, &rt) == S_OK) { for (; tmp + r < rt; r++) res[r] = tmp[r]; k = r; }
        while (tmp[k]) {
            int s = k, len;
            while (tmp[k] && tmp[k] != '\\') k++;
            len = k - s;
            if (len == 1 && tmp[s] == '.') { }
            else if (len == 2 && tmp[s] == '.' && tmp[s + 1] == '.') {
                int lim = (int)(rt - tmp);
                if (r > lim && res[r - 1] == '\\') r--;
                while (r > lim && res[r - 1] != '\\') r--;
            } else {
                if (r && res[r - 1] != '\\') res[r++] = '\\';
                memcpy(res + r, tmp + s, len * sizeof(WCHAR)); r += len;
            }
            if (tmp[k] == '\\') k++;
        }
        res[r] = 0;
        if ((SIZE_T)r + 1 > cch) { out[0] = 0; return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER); }
        memcpy(out, res, (r + 1) * sizeof(WCHAR));
    }
    return S_OK;
}
HANDLE WINAPI rex_CreateWaitableTimerW(LPSECURITY_ATTRIBUTES sa, BOOL manual, LPCWSTR name);                          /* shimapi110.c */
BOOL WINAPI rex_SetWaitableTimer(HANDLE h, const LARGE_INTEGER *due, LONG period, PVOID fn, PVOID arg, BOOL resume);
REXAPI HANDLE WINAPI rex_CreateWaitableTimerExW(LPSECURITY_ATTRIBUTES sa, LPCWSTR name, DWORD fl, DWORD acc)
{
    typedef HANDLE (WINAPI *P)(LPSECURITY_ATTRIBUTES, LPCWSTR, DWORD, DWORD);
    typedef HANDLE (WINAPI *PW)(LPSECURITY_ATTRIBUTES, BOOL, LPCWSTR);
    P h = (P)K13("CreateWaitableTimerExW"); PW w = (PW)K13("CreateWaitableTimerW");
    (void)acc;
    if (h) return h(sa, name, fl, acc);
    if (w) return w(sa, (fl & 1) != 0 /* CREATE_WAITABLE_TIMER_MANUAL_RESET */, name);
    return rex_CreateWaitableTimerW(sa, (fl & 1) != 0, name);       /* waitable timers: NT 4 / 98, else REXSHIM's */
}
REXAPI BOOL WINAPI rex_SetWaitableTimerEx(HANDLE t, const LARGE_INTEGER *due, LONG per, PVOID fn, PVOID arg, PVOID ctx, ULONG tol)
{
    typedef BOOL (WINAPI *P)(HANDLE, const LARGE_INTEGER *, LONG, PVOID, PVOID, PVOID, ULONG);
    typedef BOOL (WINAPI *PS)(HANDLE, const LARGE_INTEGER *, LONG, PVOID, PVOID, BOOL);
    P h = (P)K13("SetWaitableTimerEx"); PS s = (PS)K13("SetWaitableTimer");
    (void)ctx; (void)tol;
    if (h) return h(t, due, per, fn, arg, ctx, tol);
    if (s) return s(t, due, per, fn, arg, FALSE);
    return rex_SetWaitableTimer(t, due, per, fn, arg, FALSE);
}
/* ---- fibers ---------------------------------------------------------------
 * The host's where it has them (NT 3.51 SP3+, Windows 98+).  Windows NT 3.1
 * and 3.5 have none, and Chromium-based programs need them: Electron and
 * Chromium run the browser's main thread on a fiber with a larger stack and
 * CHECK that it is one.  There REXSHIM switches fibers itself, in user mode,
 * the way the system does it:
 *
 *   a fiber is a block whose first field is the fiber data (GetFiberData()
 *   reads it there), and while a fiber runs, its block is in the TIB's
 *   FiberData field, fs:[10h] (GetCurrentFiber() reads it there);
 *   SwitchToFiber saves the callee-saved registers, the stack pointer, the
 *   exception-handler chain (fs:[0]), the stack bounds (fs:[4], fs:[8]) and
 *   the x87 control word of the running fiber and loads the other's;
 *   a new fiber's stack is reserved and committed whole (the system grows a
 *   thread's stack through guard pages it knows of - not a fiber's), and its
 *   first instructions put an exception handler under the start routine
 *   that calls UnhandledExceptionFilter like the system's thread start does;
 *   a start routine that returns ends the thread (ExitThread), as on NT.
 *
 * The switch is a few bytes of machine code made executable at first use, so
 * that every compiler REXSHIM is built with produces the same thing.
 * Windows 95 has no fibers, and its TIB has other things at fs:[10h] (the
 * selector-manager list).  There the running fiber is kept in REXSHIM's TLS
 * slot instead and fs:[10h] is never touched: the switch skips that store,
 * and a new fiber's first instructions find their block on the new stack.
 * GetCurrentFiber() / GetFiberData(), which read fs:[10h] inline, are not
 * served there; the fiber's start routine gets its data as its argument,
 * which is what Chromium (CHECK(IsThreadAFiber()) in the browser process,
 * measured on 95 with Electron 44) uses. */
#define FB_DATA   0x00
#define FB_START  0x04
#define FB_EXIT   0x08
#define FB_SEHFN  0x0C
#define FB_EBX    0x10
#define FB_ESI    0x14
#define FB_EDI    0x18
#define FB_EBP    0x1C
#define FB_ESP    0x20
#define FB_SEH    0x24
#define FB_SBASE  0x28
#define FB_SLIM   0x2C
#define FB_FCW    0x30
#define FB_ALLOC  0x34
#define FB_PREV   0x38           /* a converted thread: what fs:[10h] held before */
#define FB_SIZE   0x40
typedef void (WINAPI *FB_SWITCH)(BYTE *from, BYTE *to);
typedef BYTE *(WINAPI *FB_TIB)(void);
static const BYTE fb_switch_code[] = {
    0x8B,0x44,0x24,0x04, 0x8B,0x54,0x24,0x08,
    0x89,0x58,FB_EBX, 0x89,0x70,FB_ESI, 0x89,0x78,FB_EDI, 0x89,0x68,FB_EBP,
    0x64,0x8B,0x0D,0x00,0x00,0x00,0x00, 0x89,0x48,FB_SEH,
    0x64,0x8B,0x0D,0x04,0x00,0x00,0x00, 0x89,0x48,FB_SBASE,
    0x64,0x8B,0x0D,0x08,0x00,0x00,0x00, 0x89,0x48,FB_SLIM,
    0xD9,0x78,FB_FCW, 0x89,0x60,FB_ESP,
    0x8B,0x5A,FB_EBX, 0x8B,0x72,FB_ESI, 0x8B,0x7A,FB_EDI, 0x8B,0x6A,FB_EBP,
    0x8B,0x4A,FB_SEH, 0x64,0x89,0x0D,0x00,0x00,0x00,0x00,
    0x8B,0x4A,FB_SBASE, 0x64,0x89,0x0D,0x04,0x00,0x00,0x00,
    0x8B,0x4A,FB_SLIM, 0x64,0x89,0x0D,0x08,0x00,0x00,0x00,
    0xD9,0x6A,FB_FCW, 0x64,0x89,0x15,0x10,0x00,0x00,0x00,
    0x8B,0x62,FB_ESP, 0xC2,0x08,0x00 };
static const BYTE fb_start_code[] = {
    0x64,0xA1,0x10,0x00,0x00,0x00,          /* mov eax,fs:[10h]       the fiber          */
    0xFF,0x70,FB_SEHFN, 0x6A,0xFF,          /* push handler; push -1  an SEH frame       */
    0x64,0x89,0x25,0x00,0x00,0x00,0x00,     /* mov fs:[0],esp                            */
    0xFF,0x30, 0xFF,0x50,FB_START,          /* push [eax]; call [eax+start]              */
    0x50, 0x64,0xA1,0x10,0x00,0x00,0x00,    /* push eax; mov eax,fs:[10h]                */
    0xFF,0x50,FB_EXIT, 0xCC };              /* call [eax+exit] (ExitThread)              */
static const BYTE fb_tib_code[] = { 0x64,0xA1,0x18,0x00,0x00,0x00, 0xC3 };   /* mov eax,fs:[18h]; ret */
/* Windows 95: the fiber block is the stack word the first switch leaves on top */
static const BYTE fb_start95_code[] = {
    0x8B,0x04,0x24,                         /* mov eax,[esp]          the fiber          */
    0xFF,0x70,FB_SEHFN, 0x6A,0xFF,          /* push handler; push -1  an SEH frame       */
    0x64,0x89,0x25,0x00,0x00,0x00,0x00,     /* mov fs:[0],esp                            */
    0xFF,0x30, 0xFF,0x50,FB_START,          /* push [eax]; call [eax+start]              */
    0x50, 0x8B,0x44,0x24,0x0C,              /* push eax; mov eax,[esp+0Ch]               */
    0xFF,0x50,FB_EXIT, 0xCC };              /* call [eax+exit] (ExitThread)              */
static int g_fb95;                          /* fibers of REXSHIM's on Windows 95 */
static BYTE *g_fbcode; static DWORD g_fbtls = 0xFFFFFFFFUL;
static CRITICAL_SECTION g_fbcs; static LONG g_fbcsi;
static int fb_init(void)
{
    rexl_cs_once(&g_fbcsi, &g_fbcs);
    EnterCriticalSection(&g_fbcs);
    if (!g_fbcode) {
        BYTE *c = (BYTE *)VirtualAlloc(NULL, 4096, MEM_COMMIT, PAGE_EXECUTE_READWRITE);
        if (c) {
            memcpy(c, fb_switch_code, sizeof fb_switch_code);
            memcpy(c + 0x100, fb_start_code, sizeof fb_start_code);
            if (GetVersion() & 0x80000000UL) {          /* Windows 95: no store to fs:[10h] */
                static const BYTE st10[] = { 0x64,0x89,0x15,0x10,0x00,0x00,0x00 };
                unsigned k;
                for (k = 0; k + sizeof st10 <= sizeof fb_switch_code; k++)
                    if (!memcmp(c + k, st10, sizeof st10)) { memset(c + k, 0x90, sizeof st10); break; }
                memcpy(c + 0x100, fb_start95_code, sizeof fb_start95_code);
                g_fb95 = 1;
            }
            memcpy(c + 0x200, fb_tib_code, sizeof fb_tib_code);
            g_fbtls = TlsAlloc();
            if (g_fbtls == 0xFFFFFFFFUL) VirtualFree(c, 0, MEM_RELEASE);
            else g_fbcode = c;
        }
    }
    LeaveCriticalSection(&g_fbcs);
    return g_fbcode != NULL;
}
static BYTE *fb_tib(void) { return ((FB_TIB)(g_fbcode + 0x200))(); }
#if defined(_WIN64)
static int fb_own(void) { return 0; }                   /* every 64-bit Windows has fibers */
#else
static int fb_own(void) { return !K13("ConvertThreadToFiber"); }   /* NT 3.1 / 3.5, Windows 95 */
#endif
/* the handler under every fiber: what the system's thread start does with an exception nobody handled */
static int __cdecl fb_seh(EXCEPTION_RECORD *er, void *frame, CONTEXT *ctx, void *disp)
{
    EXCEPTION_POINTERS ep; LONG r;
    (void)frame; (void)disp;
    if (er->ExceptionFlags & 6 /* unwinding */) return 1;   /* ExceptionContinueSearch */
    ep.ExceptionRecord = er; ep.ContextRecord = ctx;
    r = UnhandledExceptionFilter(&ep);
    if (r == EXCEPTION_CONTINUE_EXECUTION) return 0;        /* ExceptionContinueExecution */
    if (r == EXCEPTION_EXECUTE_HANDLER) ExitProcess(er->ExceptionCode);
    return 1;
}
static void WINAPI fb_exit(DWORD code) { ExitThread(code); }
static BYTE *fb_cur(void) { return g_fb95 ? (BYTE *)TlsGetValue(g_fbtls) : *(BYTE **)(fb_tib() + 0x10); }
static BYTE *fb_new(void) { return (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, FB_SIZE); }
static void fb_mark(PVOID f) { if (g_fbcode || fb_init()) TlsSetValue(g_fbtls, f); }   /* this thread is a fiber now */

REXAPI PVOID WINAPI rex_ConvertThreadToFiberEx(PVOID p, DWORD fl)
{
    typedef PVOID (WINAPI *P)(PVOID, DWORD);
    typedef PVOID (WINAPI *P0)(PVOID);
    P h = (P)K13("ConvertThreadToFiberEx"); P0 o = (P0)K13("ConvertThreadToFiber");
    BYTE *f, *tib; PVOID r;
    if (h || o) { r = h ? h(p, fl) : o(p); if (r) fb_mark(r); return r; }
    if (!fb_own() || !fb_init()) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return NULL; }
    if (TlsGetValue(g_fbtls)) { SetLastError(1280 /* ERROR_ALREADY_FIBER */); return NULL; }
    f = fb_new();
    if (!f) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return NULL; }
    tib = fb_tib();
    *(PVOID *)(f + FB_DATA) = p;
    *(DWORD *)(f + FB_SBASE) = *(DWORD *)(tib + 4);
    *(DWORD *)(f + FB_SLIM) = *(DWORD *)(tib + 8);
    *(DWORD *)(f + FB_PREV + 4) = 1;                    /* (the thread's own fiber: no stack of ours) */
    if (!g_fb95) { *(DWORD *)(f + FB_PREV) = *(DWORD *)(tib + 0x10); *(BYTE **)(tib + 0x10) = f; }
    TlsSetValue(g_fbtls, f);
    return f;
}
REXAPI PVOID WINAPI rex_ConvertThreadToFiber(PVOID p) { return rex_ConvertThreadToFiberEx(p, 0); }
REXAPI BOOL WINAPI rex_ConvertFiberToThread(void)
{
    typedef BOOL (WINAPI *P)(void);
    P h = (P)K13("ConvertFiberToThread"); BYTE *f, *tib;
    if (h) { BOOL r = h(); if (r && g_fbcode) TlsSetValue(g_fbtls, NULL); return r; }
    if (!g_fbcode || !(f = (BYTE *)TlsGetValue(g_fbtls))) {
        if (K13("ConvertThreadToFiber")) return TRUE;      /* NT 3.51 - 2000 had no such function: nothing to undo */
        SetLastError(1281 /* ERROR_ALREADY_THREAD */); return FALSE;
    }
    tib = fb_tib();
    if (!g_fb95) *(DWORD *)(tib + 0x10) = *(DWORD *)(f + FB_PREV);
    TlsSetValue(g_fbtls, NULL);
    HeapFree(GetProcessHeap(), 0, f);
    return TRUE;
}
REXAPI PVOID WINAPI rex_CreateFiberEx(SIZE_T commit, SIZE_T reserve, DWORD fl, LPFIBER_START_ROUTINE fn, PVOID p)
{
    typedef PVOID (WINAPI *P)(SIZE_T, SIZE_T, DWORD, LPFIBER_START_ROUTINE, PVOID);
    typedef PVOID (WINAPI *P0)(SIZE_T, LPFIBER_START_ROUTINE, PVOID);
    P h = (P)K13("CreateFiberEx"); P0 o = (P0)K13("CreateFiber");
    BYTE *f, *stk; SIZE_T size; DWORD *sp;
    (void)fl;
    if (h) return h(commit, reserve, fl, fn, p);
    if (o) return o(reserve ? reserve : commit, fn, p);
    if (!fb_own() || !fb_init()) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return NULL; }
    if (!fn) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    size = reserve > commit ? reserve : commit;
    if (!size) size = 0x100000;                         /* the default of the linker's /STACK */
    size = (size + 0xFFFF) & ~(SIZE_T)0xFFFF;
    f = fb_new();
    if (!f) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return NULL; }
    stk = (BYTE *)VirtualAlloc(NULL, size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    if (!stk) { DWORD e = GetLastError(); HeapFree(GetProcessHeap(), 0, f); SetLastError(e); return NULL; }
    sp = (DWORD *)(stk + size) - 4;
    sp[0] = (DWORD)(ULONG_PTR)(g_fbcode + 0x100);       /* where the first switch "returns" to */
    sp[1] = sp[2] = 0;                                  /* (ret 8 takes them) */
    sp[3] = (DWORD)(ULONG_PTR)f;                        /* Windows 95: the start code's fiber */
    *(PVOID *)(f + FB_DATA) = p;
    *(PVOID *)(f + FB_START) = (PVOID)fn;
    *(PVOID *)(f + FB_EXIT) = (PVOID)fb_exit;
    *(PVOID *)(f + FB_SEHFN) = (PVOID)fb_seh;
    *(DWORD *)(f + FB_ESP) = (DWORD)(ULONG_PTR)sp;
    *(DWORD *)(f + FB_SEH) = 0xFFFFFFFFUL;
    *(DWORD *)(f + FB_SBASE) = (DWORD)(ULONG_PTR)(stk + size);
    *(DWORD *)(f + FB_SLIM) = (DWORD)(ULONG_PTR)stk;
    *(WORD *)(f + FB_FCW) = 0x027F;                     /* the x87 control word Windows starts threads with */
    *(PVOID *)(f + FB_ALLOC) = stk;
    return f;
}
REXAPI PVOID WINAPI rex_CreateFiber(SIZE_T stack, LPFIBER_START_ROUTINE fn, PVOID p) { return rex_CreateFiberEx(0, stack, 0, fn, p); }
REXAPI void WINAPI rex_SwitchToFiber(PVOID f)
{
    typedef void (WINAPI *P)(PVOID);
    P h = (P)K13("SwitchToFiber"); BYTE *cur;
    if (h) { h(f); return; }
    if (!g_fbcode || !f) return;                        /* no fiber exists that could be switched to */
    cur = fb_cur();
    if (cur == (BYTE *)f || !cur) return;               /* (Windows 95: a thread that is no fiber cannot switch) */
    if (g_fb95) TlsSetValue(g_fbtls, f);
    ((FB_SWITCH)g_fbcode)(cur, (BYTE *)f);
}
REXAPI void WINAPI rex_DeleteFiber(PVOID f)
{
    typedef void (WINAPI *P)(PVOID);
    P h = (P)K13("DeleteFiber");
    if (h) { h(f); return; }
    if (!g_fbcode || !f) return;
    if (fb_cur() == (BYTE *)f) ExitThread(1);   /* the running fiber: its thread ends, as on NT */
    if (*(PVOID *)((BYTE *)f + FB_ALLOC)) VirtualFree(*(PVOID *)((BYTE *)f + FB_ALLOC), 0, MEM_RELEASE);
    HeapFree(GetProcessHeap(), 0, f);
}
REXAPI BOOL WINAPI rex_IsThreadAFiber(void)
{
    typedef BOOL (WINAPI *P)(void);
    P h = (P)K13("IsThreadAFiber"); DWORD v;
    if (h) return h();
    if (g_fbcode && TlsGetValue(g_fbtls)) return TRUE;    /* converted through REXSHIM */
#if defined(_WIN64)
    {   /* XP x64 / Server 2003 x64: the 64-bit TIB's FiberData */
        ULONG_PTR w = *(ULONG_PTR *)((BYTE *)NtCurrentTeb() + 0x20);
        (void)v;
        return w != 0 && w != 0x1E00;
    }
#else
    if ((GetVersion() & 0x80000000UL) || !K13("ConvertThreadToFiber") || !fb_init()) return FALSE;
    v = *(DWORD *)(fb_tib() + 0x10);                    /* NT: 1E00h ("Version") in a thread that is no fiber */
    return v != 0 && v != 0x1E00;
#endif
}
REXAPI HANDLE WINAPI rex_FindFirstVolumeW(LPWSTR n, DWORD c)
{ typedef HANDLE (WINAPI *P)(LPWSTR, DWORD); P h = (P)K13("FindFirstVolumeW");
  if (h) return h(n, c); SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return INVALID_HANDLE_VALUE; }
REXAPI BOOL WINAPI rex_FindNextVolumeW(HANDLE f, LPWSTR n, DWORD c)
{ typedef BOOL (WINAPI *P)(HANDLE, LPWSTR, DWORD); P h = (P)K13("FindNextVolumeW");
  if (h) return h(f, n, c); SetLastError(ERROR_NO_MORE_FILES); return FALSE; }
REXAPI BOOL WINAPI rex_FindVolumeClose(HANDLE f)
{ typedef BOOL (WINAPI *P)(HANDLE); P h = (P)K13("FindVolumeClose"); return h ? h(f) : TRUE; }
REXAPI BOOL WINAPI rex_GetVolumePathNamesForVolumeNameW(LPCWSTR v, LPWSTR n, DWORD c, PDWORD r)
{
    typedef BOOL (WINAPI *P)(LPCWSTR, LPWSTR, DWORD, PDWORD);
    P h = (P)K13("GetVolumePathNamesForVolumeNameW");
    if (h) return h(v, n, c, r);
    if (r) *r = 0;
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}
REXAPI DWORD WINAPI rex_PssCaptureSnapshot(HANDLE p, DWORD f, DWORD c, PVOID *s)
{ typedef DWORD (WINAPI *P)(HANDLE, DWORD, DWORD, PVOID *); P h = (P)K13("PssCaptureSnapshot");
  if (h) return h(p, f, c, s); if (s) *s = NULL; return ERROR_NOT_SUPPORTED; }
REXAPI DWORD WINAPI rex_PssFreeSnapshot(HANDLE p, PVOID s)
{ typedef DWORD (WINAPI *P)(HANDLE, PVOID); P h = (P)K13("PssFreeSnapshot"); return h ? h(p, s) : ERROR_SUCCESS; }
REXAPI DWORD WINAPI rex_PssQuerySnapshot(PVOID s, int c, PVOID b, DWORD n)
{ typedef DWORD (WINAPI *P)(PVOID, int, PVOID, DWORD); P h = (P)K13("PssQuerySnapshot");
  if (h) return h(s, c, b, n); return ERROR_NOT_SUPPORTED; }

BOOLEAN WINAPI rex_SystemFunction036(PVOID buf, ULONG len);     /* shimapi4.c */
/* ---- rpcrt4 ---------------------------------------------------------------- */
REXAPI LONG WINAPI rex_UuidCreateSequential(GUID *u)
{
    typedef LONG (WINAPI *P)(GUID *);
    P h = (P)host13("RPCRT4.DLL", "UuidCreateSequential");
    P c = (P)host13("RPCRT4.DLL", "UuidCreate");
    typedef BOOLEAN (WINAPI *PR)(PVOID, ULONG);
    PR rnd = (PR)rex_SystemFunction036;
    if (h) return h(u);
    if (!u) return 1702;                           /* RPC_S_INVALID_ARG */
    if (c && c(u) == 0) return 1824;               /* RPC_S_UUID_LOCAL_ONLY */
    if (!rnd || !rnd(u, sizeof *u)) {
        LARGE_INTEGER t; QueryPerformanceCounter(&t);
        u->Data1 = t.LowPart ^ GetTickCount(); u->Data2 = (WORD)GetCurrentProcessId();
        u->Data3 = (WORD)GetCurrentThreadId(); memcpy(u->Data4, &t, 8);
    }
    u->Data3 = (WORD)((u->Data3 & 0x0FFF) | 0x4000);   /* version 4 */
    u->Data4[0] = (BYTE)((u->Data4[0] & 0x3F) | 0x80);
    return 1824;
}

/* ---- Winsock 2 over Winsock 1.1 ---------------------------------------- */
typedef struct { ULONG len; char *buf; } RX13_WSABUF;
static FARPROC sk13(const char *fn)
{
    FARPROC f = host13("WS2_32.DLL", fn);
    return f ? f : host13("WSOCK32.DLL", fn);
}
static int wsaerr13(int e) { typedef void (WINAPI *P)(int); P s = (P)sk13("WSASetLastError"); if (s) s(e); return -1; }
REXAPI int WINAPI rex_WSASend(UINT_PTR s, RX13_WSABUF *b, DWORD n, LPDWORD sent, DWORD fl, LPVOID ov, LPVOID cr)
{
    typedef int (WINAPI *P)(UINT_PTR, const char *, int, int);
    P snd = (P)sk13("send"); DWORD i, tot = 0;
    if (ov || cr) return wsaerr13(10045);          /* WSAEOPNOTSUPP: no overlapped sockets */
    if (!snd) return wsaerr13(10045);
    for (i = 0; i < n; i++) {
        int r = snd(s, b[i].buf, (int)b[i].len, (int)fl);
        if (r < 0) return -1;
        tot += (DWORD)r;
        if ((ULONG)r < b[i].len) break;
    }
    if (sent) *sent = tot;
    return 0;
}
REXAPI int WINAPI rex_WSASendTo(UINT_PTR s, RX13_WSABUF *b, DWORD n, LPDWORD sent, DWORD fl, const void *to, int tl, LPVOID ov, LPVOID cr)
{
    typedef int (WINAPI *P)(UINT_PTR, const char *, int, int, const void *, int);
    P st = (P)sk13("sendto");
    int r;
    if (ov || cr || !st || n < 1) return wsaerr13(10045);
    r = st(s, b[0].buf, (int)b[0].len, (int)fl, to, tl);
    if (r < 0) return -1;
    if (sent) *sent = (DWORD)r;
    return 0;
}
REXAPI int WINAPI rex_WSARecv(UINT_PTR s, RX13_WSABUF *b, DWORD n, LPDWORD got, LPDWORD fl, LPVOID ov, LPVOID cr)
{
    typedef int (WINAPI *P)(UINT_PTR, char *, int, int);
    P rcv = (P)sk13("recv");
    int r;
    if (ov || cr || !rcv || n < 1) return wsaerr13(10045);
    r = rcv(s, b[0].buf, (int)b[0].len, fl ? (int)*fl : 0);
    if (r < 0) return -1;
    if (got) *got = (DWORD)r;
    if (fl) *fl = 0;
    return 0;
}
REXAPI int WINAPI rex_WSARecvFrom(UINT_PTR s, RX13_WSABUF *b, DWORD n, LPDWORD got, LPDWORD fl, void *from, int *fl2, LPVOID ov, LPVOID cr)
{
    typedef int (WINAPI *P)(UINT_PTR, char *, int, int, void *, int *);
    P rf = (P)sk13("recvfrom");
    int r;
    if (ov || cr || !rf || n < 1) return wsaerr13(10045);
    r = rf(s, b[0].buf, (int)b[0].len, fl ? (int)*fl : 0, from, fl2);
    if (r < 0) return -1;
    if (got) *got = (DWORD)r;
    if (fl) *fl = 0;
    return 0;
}
REXAPI int WINAPI rex_WSAConnect(UINT_PTR s, const void *a, int l, PVOID cd, PVOID cdr, PVOID sq, PVOID gq)
{
    typedef int (WINAPI *P)(UINT_PTR, const void *, int);
    P c = (P)sk13("connect");
    (void)cd; (void)cdr; (void)sq; (void)gq;
    return c ? c(s, a, l) : wsaerr13(10045);
}
REXAPI UINT_PTR WINAPI rex_WSASocketA(int af, int type, int proto, PVOID info, UINT g, DWORD fl)
{
    typedef UINT_PTR (WINAPI *P)(int, int, int);
    P so = (P)sk13("socket");
    (void)info; (void)g; (void)fl;
    return so ? so(af, type, proto) : (UINT_PTR)~0;
}
REXAPI int WINAPI rex_WSADuplicateSocketW(UINT_PTR s, DWORD pid, PVOID info)
{ (void)s; (void)pid; (void)info; return wsaerr13(10022 /* WSAEINVAL */); }
/* "a.b.c.d" / "a.b.c.d:port" into a sockaddr_in (IPv4 only on Winsock 1.1) */
REXAPI int WINAPI rex_WSAStringToAddressW(LPWSTR str, int fam, PVOID info, BYTE *sa, LPINT len)
{
    unsigned long part[4] = { 0, 0, 0, 0 }; unsigned port = 0; int i = 0, k;
    (void)info;
    if (!str || !sa || !len) return wsaerr13(10014 /* WSAEFAULT */);
    if (fam != 2 /* AF_INET */) return wsaerr13(10047 /* WSAEAFNOSUPPORT */);
    if (*len < 16) { *len = 16; return wsaerr13(10014); }
    for (k = 0; str[k] && i < 4; k++) {
        if (str[k] >= '0' && str[k] <= '9') part[i] = part[i] * 10 + (str[k] - '0');
        else if (str[k] == '.') i++;
        else if (str[k] == ':') { k++; while (str[k] >= '0' && str[k] <= '9') port = port * 10 + (unsigned)(str[k++] - '0'); break; }
        else return wsaerr13(10022);
    }
    if (i != 3 || part[0] > 255 || part[1] > 255 || part[2] > 255 || part[3] > 255) return wsaerr13(10022);
    memset(sa, 0, 16);
    *(USHORT *)sa = 2;
    sa[2] = (BYTE)(port >> 8); sa[3] = (BYTE)port;
    sa[4] = (BYTE)part[0]; sa[5] = (BYTE)part[1]; sa[6] = (BYTE)part[2]; sa[7] = (BYTE)part[3];
    *len = 16;
    return 0;
}

/* ---- iphlpapi / crypt32 / ole32 / oleaut32 / propsys / user32 ----------- */
/* if_nametoindex, if_indextoname, ConvertInterfaceLuidToNameW: shimapi43.c */
REXAPI DWORD WINAPI rex_GetIfTable2Ex(int lvl, PVOID *t)
{ typedef DWORD (WINAPI *P)(int, PVOID *); P h = (P)host13("IPHLPAPI.DLL", "GetIfTable2Ex"); if (h) return h(lvl, t); if (t) *t = NULL; return ERROR_NOT_SUPPORTED; }

#define C13(fn) host13("CRYPT32.DLL", fn)
REXAPI HANDLE WINAPI rex_CertOpenSystemStoreW(ULONG_PTR prov, LPCWSTR name)
{ typedef HANDLE (WINAPI *P)(ULONG_PTR, LPCWSTR); P h = (P)C13("CertOpenSystemStoreW");
  if (h) return h(prov, name); SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return NULL; }
REXAPI PVOID WINAPI rex_CertEnumCertificatesInStore(HANDLE s, PVOID prev)
{ typedef PVOID (WINAPI *P)(HANDLE, PVOID); P h = (P)C13("CertEnumCertificatesInStore");
  if (h) return h(s, prev); SetLastError(0x80092004L /* CRYPT_E_NOT_FOUND */); return NULL; }
REXAPI PVOID WINAPI rex_CertEnumCRLsInStore(HANDLE s, PVOID prev)
{ typedef PVOID (WINAPI *P)(HANDLE, PVOID); P h = (P)C13("CertEnumCRLsInStore");
  if (h) return h(s, prev); SetLastError(0x80092004L); return NULL; }
REXAPI BOOL WINAPI rex_CertFreeCRLContext(PVOID c)
{ typedef BOOL (WINAPI *P)(PVOID); P h = (P)C13("CertFreeCRLContext"); return h ? h(c) : TRUE; }
REXAPI BOOL WINAPI rex_CertAddStoreToCollection(HANDLE c, HANDLE s, DWORD f, DWORD p)
{ typedef BOOL (WINAPI *P)(HANDLE, HANDLE, DWORD, DWORD); P h = (P)C13("CertAddStoreToCollection");
  if (h) return h(c, s, f, p); SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
REXAPI BOOL WINAPI rex_CertGetEnhancedKeyUsage(PVOID c, DWORD f, PVOID u, LPDWORD n)
{ typedef BOOL (WINAPI *P)(PVOID, DWORD, PVOID, LPDWORD); P h = (P)C13("CertGetEnhancedKeyUsage");
  if (h) return h(c, f, u, n); SetLastError(0x80092004L); return FALSE; }

REXAPI HRESULT WINAPI rex_ProgIDFromCLSID(REFCLSID c, LPWSTR *out)
{ typedef HRESULT (WINAPI *P)(REFCLSID, LPWSTR *); P h = (P)host13("OLE32.DLL", "ProgIDFromCLSID");
  if (h) return h(c, out); if (out) *out = NULL; return (HRESULT)0x80040154L; /* REGDB_E_CLASSNOTREG */ }
REXAPI HRESULT WINAPI rex_GetErrorInfo(ULONG r, PVOID *pp)
{ typedef HRESULT (WINAPI *P)(ULONG, PVOID *); P h = (P)host13("OLEAUT32.DLL", "GetErrorInfo");
  if (h) return h(r, pp); if (pp) *pp = NULL; return S_FALSE; }
REXAPI HRESULT WINAPI rex_VariantToString(const void *v, LPWSTR b, UINT n)
{ (void)v; if (b && n) b[0] = 0; return (HRESULT)0x80004001L; }
REXAPI BOOL WINAPI rex_GetUserObjectInformationW(HANDLE o, int idx, PVOID info, DWORD len, LPDWORD need)
{
    typedef BOOL (WINAPI *P)(HANDLE, int, PVOID, DWORD, LPDWORD);
    P h = (P)host13("USER32.DLL", "GetUserObjectInformationW");
    if (h) return h(o, idx, info, len, need);
    if (need) *need = 0;
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);       /* no window stations before NT 3.5 */
    return FALSE;
}
