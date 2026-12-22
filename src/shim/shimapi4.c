/*
 * shimapi4.c - RetroExtender missing-API implementations, batch 4
 * by ages2001
 *
 * The XP-era Win32 surface that Windows 2000 (and older) lacks, as imported
 * by XP-targeted applications such as Firefox 52 ESR, the VC++ 2015-2019
 * runtime (ucrtbase via api-ms-win-*, vcruntime140, msvcp140) and NSS:
 *
 *   kernel32  interlocked SLists, activation contexts, vectored exception
 *             handler registration, RtlCaptureContext/StackBackTrace,
 *             TzSpecificLocalTimeToSystemTime, HeapQueryInformation,
 *             SetDllDirectory, IsWow64Process, GetProcessHandleCount,
 *             geo-location queries, AttachConsole
 *   advapi32  CreateWellKnownSid, SystemFunction036 (RtlGenRandom)
 *   user32    PrintWindow, GetWindowRgnBox, the raw-input family
 *   shell32   SHParseDisplayName, SHOpenFolderAndSelectItems
 *   ole32     CoGetContextToken, CoGetInterceptor(FromTypeInfo)
 *   ws2_32    getaddrinfo, freeaddrinfo, getnameinfo (IPv4)
 *   iphlpapi  GetAdaptersAddresses      wtsapi32  session notifications
 *   dbghelp   SymFromAddr (over SymGetSymFromAddr)
 *
 * Every DLL other than kernel32/user32/advapi32 is resolved at run time, so
 * REXSHIM itself still loads on NT 3.1 and Windows 95.  Where the host has
 * no way to provide a feature, the call reports the documented failure the
 * caller already handles on machines without it.
 */
#define _WIN32_WINNT 0x0600
#define WINVER       0x0600
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#define REXAPI

#ifndef ERROR_NOT_SUPPORTED
#define ERROR_NOT_SUPPORTED 50L
#endif
#ifndef E_NOTIMPL
#define E_NOTIMPL ((LONG)0x80004001L)
#endif
#ifndef S_OK
#define S_OK 0L
#endif

static FARPROC proc(const char *dll, const char *fn)
{
    HMODULE m = GetModuleHandleA(dll);
    if (!m) m = LoadLibraryA(dll);
    return m ? GetProcAddress(m, fn) : NULL;
}

/* ======================================================================== */
/*  Interlocked singly-linked lists (XP)                                    */
/* ======================================================================== */
typedef struct rex_sle { struct rex_sle *Next; } REX_SLE;

#ifndef _WIN64
/* x86 SLIST_HEADER: { Next, Depth:16, Sequence:16 } swapped with cmpxchg8b */
typedef union { ULONGLONG all; struct { REX_SLE *next; WORD depth; WORD seq; } s; } REX_SLH;

#if defined(__WATCOMC__)
ULONGLONG rex_cas64(volatile ULONGLONG *p, ULONG xlo, ULONG xhi, ULONG clo, ULONG chi);
#pragma aux rex_cas64 = "lock cmpxchg8b [esi]" \
    parm [esi] [ebx] [ecx] [eax] [edx] value [edx eax] modify exact [eax edx];
#define CAS64(p, x, c) rex_cas64((p), (ULONG)(ULONGLONG)(x), (ULONG)((ULONGLONG)(x) >> 32), \
                                 (ULONG)(ULONGLONG)(c), (ULONG)((ULONGLONG)(c) >> 32))
#else
#define CAS64(p, x, c) __sync_val_compare_and_swap((p), (ULONGLONG)(c), (ULONGLONG)(x))
#endif

static ULONGLONG slh_read(volatile ULONGLONG *p) { return CAS64(p, 0, 0); }

REXAPI void WINAPI rex_InitializeSListHead(void *h)
{ ((REX_SLH *)h)->all = 0; }

REXAPI void *WINAPI rex_InterlockedPushEntrySList(void *h, void *e)
{
    volatile ULONGLONG *p = &((REX_SLH *)h)->all;
    REX_SLH o, n;
    for (;;) {
        o.all = slh_read(p);
        ((REX_SLE *)e)->Next = o.s.next;
        n.s.next = (REX_SLE *)e;
        n.s.depth = (WORD)(o.s.depth + 1);
        n.s.seq = (WORD)(o.s.seq + 1);
        if (CAS64(p, n.all, o.all) == o.all) return o.s.next;
    }
}

REXAPI void *WINAPI rex_InterlockedPopEntrySList(void *h)
{
    volatile ULONGLONG *p = &((REX_SLH *)h)->all;
    REX_SLH o, n;
    for (;;) {
        o.all = slh_read(p);
        if (!o.s.next) return NULL;
        n.s.next = o.s.next->Next;     /* the sequence number defeats ABA */
        n.s.depth = (WORD)(o.s.depth - 1);
        n.s.seq = (WORD)(o.s.seq + 1);
        if (CAS64(p, n.all, o.all) == o.all) return o.s.next;
    }
}

REXAPI void *WINAPI rex_InterlockedFlushSList(void *h)
{
    volatile ULONGLONG *p = &((REX_SLH *)h)->all;
    REX_SLH o, n;
    for (;;) {
        o.all = slh_read(p);
        if (!o.s.next) return NULL;
        n.s.next = NULL; n.s.depth = 0; n.s.seq = (WORD)(o.s.seq + 1);
        if (CAS64(p, n.all, o.all) == o.all) return o.s.next;
    }
}

REXAPI USHORT WINAPI rex_QueryDepthSList(void *h)
{ REX_SLH o; o.all = slh_read(&((REX_SLH *)h)->all); return o.s.depth; }

#else  /* x64: the 16-byte header needs cmpxchg16b; every x64 Windows has
          these natively, so forward to ntdll for completeness */
#define NT_FWD(ret, name, rtl, params, args) \
    REXAPI ret WINAPI rex_##name params \
    { typedef ret (WINAPI *P) params; P f = (P)proc("ntdll.dll", rtl); return f ? f args : (ret)0; }
NT_FWD(void *, InterlockedPushEntrySList, "RtlInterlockedPushEntrySList", (void *h, void *e), (h, e))
NT_FWD(void *, InterlockedPopEntrySList, "RtlInterlockedPopEntrySList", (void *h), (h))
NT_FWD(void *, InterlockedFlushSList, "RtlInterlockedFlushSList", (void *h), (h))
NT_FWD(USHORT, QueryDepthSList, "RtlQueryDepthSList", (void *h), (h))
REXAPI void WINAPI rex_InitializeSListHead(void *h) { memset(h, 0, 16); }
#endif

/* ======================================================================== */
/*  Activation contexts (XP side-by-side): no SxS store on 2000, so the    */
/*  default (process-wide) context is the only one - which is exactly what */
/*  an application gets on XP when its manifest names nothing new.         */
/* ======================================================================== */
REXAPI HANDLE WINAPI rex_CreateActCtxW(const void *actctx)
{ (void)actctx; SetLastError(ERROR_NOT_SUPPORTED); return INVALID_HANDLE_VALUE; }
REXAPI HANDLE WINAPI rex_CreateActCtxA(const void *actctx)
{ (void)actctx; SetLastError(ERROR_NOT_SUPPORTED); return INVALID_HANDLE_VALUE; }
REXAPI BOOL WINAPI rex_ActivateActCtx(HANDLE h, ULONG_PTR *cookie)
{ (void)h; if (cookie) *cookie = 0; return TRUE; }
REXAPI BOOL WINAPI rex_DeactivateActCtx(DWORD flags, ULONG_PTR cookie)
{ (void)flags; (void)cookie; return TRUE; }
REXAPI void WINAPI rex_ReleaseActCtx(HANDLE h) { (void)h; }
REXAPI void WINAPI rex_AddRefActCtx(HANDLE h) { (void)h; }
REXAPI BOOL WINAPI rex_GetCurrentActCtx(HANDLE *h)
{ if (h) *h = NULL; return TRUE; }

/* ======================================================================== */
/*  Vectored exception handlers (XP).  Registration is kept so the caller  */
/*  gets a valid cookie and can remove it again; the host has no vectored  */
/*  dispatch, so handlers are not invoked and frame-based SEH applies (the */
/*  behaviour these programs already have when no handler claims a fault). */
/* ======================================================================== */
#define REX_MAXVEH 32
static PVOID g_veh[REX_MAXVEH];
static CRITICAL_SECTION g_vehcs; static LONG g_vehinit;

static void veh_lock(void)           /* 0 = new, 2 = initialising, 1 = ready */
{
    if (rexl_cas((long volatile *)&g_vehinit, 2, 0) == 0) {
        InitializeCriticalSection(&g_vehcs);
        g_vehinit = 1;
    }
    while (g_vehinit != 1) Sleep(0);
    EnterCriticalSection(&g_vehcs);
}

REXAPI PVOID WINAPI rex_AddVectoredExceptionHandler(ULONG first, PVOID handler)
{
    int i; PVOID r = NULL;
    (void)first;
    veh_lock();
    for (i = 0; i < REX_MAXVEH; i++) if (!g_veh[i]) { g_veh[i] = handler; r = &g_veh[i]; break; }
    LeaveCriticalSection(&g_vehcs);
    return r;
}

REXAPI ULONG WINAPI rex_RemoveVectoredExceptionHandler(PVOID cookie)
{
    int i; ULONG r = 0;
    veh_lock();
    for (i = 0; i < REX_MAXVEH; i++) if (cookie == &g_veh[i] && g_veh[i]) { g_veh[i] = NULL; r = 1; }
    LeaveCriticalSection(&g_vehcs);
    return r;
}

/* ======================================================================== */
/*  Context / stack capture                                                 */
/* ======================================================================== */
REXAPI void WINAPI rex_RtlCaptureContext(CONTEXT *c)
{
    typedef void (WINAPI *P)(CONTEXT *);
    P f = (P)proc("ntdll.dll", "RtlCaptureContext");
    if (f) { f(c); return; }
    /* the thread's own context as of this call (NT returns its kernel-entry
     * frame for the calling thread: valid registers for unwinding) */
    c->ContextFlags = CONTEXT_FULL;
    if (!GetThreadContext(GetCurrentThread(), c)) memset(c, 0, sizeof *c);
}

/* NT 3.1's ntdll RtlCaptureStackBackTrace adds into *hash without a NULL
 * check (measured: AV at ntdll+0xC099 for Electron's hash==NULL call), so on
 * x86 the EBP chain is walked here, bounded by the thread's (or the running
 * fiber's) TIB stack limits as NT does.  Frame 0 is the return address into
 * the caller, read from the stdcall argument block; the chain continues from
 * the caller's EBP (this function's own frame, if the compiler made one, is
 * recognised by its position just below the arguments and stepped over). */
#if !defined(_WIN64)
#if defined(__WATCOMC__)
static void *rex4_ebp(void);
#pragma aux rex4_ebp = "mov eax, ebp" value [eax];
#define REX4_EBP() rex4_ebp()
static void *rex4_teb(void);
#pragma aux rex4_teb = "mov eax, fs:[18h]" value [eax];
#define REX4_TEB() rex4_teb()
#else
#define REX4_TEB() ((void *)NtCurrentTeb())
#define REX4_EBP() __builtin_frame_address(0)
#endif
#endif
REXAPI USHORT WINAPI rex_RtlCaptureStackBackTrace(ULONG skip, ULONG n, PVOID *frames, PULONG hash)
{
#if !defined(_WIN64)
    PVOID *args = (PVOID *)&skip;
    PVOID *fp = (PVOID *)REX4_EBP();
    NT_TIB *tib = (NT_TIB *)REX4_TEB();
    ULONG_PTR lo = (ULONG_PTR)tib->StackLimit, hi = (ULONG_PTR)tib->StackBase;
    ULONG got = 0, h = 0;
    PVOID ra = args[-1];
    if (fp == args - 2) fp = (PVOID *)fp[0];            /* own frame */
    while (got < n && ra) {
        if (skip) skip--; else { frames[got++] = ra; h += (ULONG)(ULONG_PTR)ra; }
        if ((ULONG_PTR)fp < (ULONG_PTR)args || (ULONG_PTR)fp < lo ||
            (ULONG_PTR)fp + 2 * sizeof(PVOID) > hi || ((ULONG_PTR)fp & 3)) break;
        ra = fp[1];
        if ((PVOID *)fp[0] <= fp) { fp = NULL; if (!ra) break; continue; }
        fp = (PVOID *)fp[0];
    }
    if (hash) *hash = h;
    return (USHORT)got;
#else
    typedef USHORT (WINAPI *P)(ULONG, ULONG, PVOID *, PULONG);
    P f = (P)proc("ntdll.dll", "RtlCaptureStackBackTrace");
    ULONG h = 0; USHORT r;
    if (f) { r = f(skip, n, frames, &h); if (hash) *hash = h; return r; }
    (void)skip; (void)n; (void)frames; if (hash) *hash = 0;
    return 0;
#endif
}

/* ======================================================================== */
/*  Time zones                                                              */
/* ======================================================================== */
static void st_add_minutes(SYSTEMTIME *st, LONG minutes)
{
    FILETIME ft; ULARGE_INTEGER u;
    SystemTimeToFileTime(st, &ft);
    u.LowPart = ft.dwLowDateTime; u.HighPart = ft.dwHighDateTime;
    u.QuadPart += (ULONGLONG)((LONGLONG)minutes * 600000000LL);
    ft.dwLowDateTime = u.LowPart; ft.dwHighDateTime = u.HighPart;
    FileTimeToSystemTime(&ft, st);
}

static LONG st_diff_minutes(const SYSTEMTIME *a, const SYSTEMTIME *b)
{
    FILETIME fa, fb; ULARGE_INTEGER ua, ub;
    SystemTimeToFileTime(a, &fa); SystemTimeToFileTime(b, &fb);
    ua.LowPart = fa.dwLowDateTime; ua.HighPart = fa.dwHighDateTime;
    ub.LowPart = fb.dwLowDateTime; ub.HighPart = fb.dwHighDateTime;
    return (LONG)(((LONGLONG)ua.QuadPart - (LONGLONG)ub.QuadPart) / 600000000LL);
}

REXAPI BOOL WINAPI rex_TzSpecificLocalTimeToSystemTime(TIME_ZONE_INFORMATION *tz,
                                                       const SYSTEMTIME *local, SYSTEMTIME *utc)
{
    typedef BOOL (WINAPI *P)(TIME_ZONE_INFORMATION *, const SYSTEMTIME *, SYSTEMTIME *);
    P toLocal = (P)proc("KERNEL32.DLL", "SystemTimeToTzSpecificLocalTime");
    TIME_ZONE_INFORMATION cur;
    SYSTEMTIME guess, back;
    if (!local || !utc) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (!tz) { GetTimeZoneInformation(&cur); tz = &cur; }
    guess = *local;
    st_add_minutes(&guess, tz->Bias + tz->StandardBias);        /* standard time */
    if (toLocal && toLocal(tz, &guess, &back)) {
        st_add_minutes(&guess, st_diff_minutes(&back, local));  /* DST correction */
        *utc = guess;
        return TRUE;
    }
    if (tz == &cur) {        /* 9x: the host's own zone, via the file-time API */
        FILETIME lf, uf;
        if (SystemTimeToFileTime(local, &lf) && LocalFileTimeToFileTime(&lf, &uf))
            return FileTimeToSystemTime(&uf, utc);
    }
    *utc = guess;
    return TRUE;
}

/* ======================================================================== */
/*  Process / module / heap                                                 */
/* ======================================================================== */
typedef LONG (WINAPI *PFN_NTQIP4)(HANDLE, int, PVOID, ULONG, PULONG);

REXAPI BOOL WINAPI rex_GetProcessHandleCount(HANDLE h, PDWORD count)
{
    PFN_NTQIP4 q = (PFN_NTQIP4)proc("ntdll.dll", "NtQueryInformationProcess");
    ULONG n = 0;
    if (q && q(h, 20 /* ProcessHandleCount */, &n, sizeof n, NULL) >= 0) {
        if (count) *count = n;
        return TRUE;
    }
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

REXAPI BOOL WINAPI rex_IsWow64Process(HANDLE h, PBOOL wow)
{ (void)h; if (wow) *wow = FALSE; return TRUE; }   /* no WOW64 below XP x64 */
/* (Windows 10 1709) the same answer: no emulation, the machine an x86 one.
 * NSIS's RunningX64 asks this first; a stub's FALSE with the machine left
 * at 0 made Notepad++'s installer take NT 3.1 for 64-bit Windows (it ran
 * "C:\WINNT31\SysWOW64\regsvr32.exe") */
REXAPI BOOL WINAPI rex_IsWow64Process2(HANDLE h, USHORT *proc, USHORT *native)
{
    (void)h;
    if (proc) *proc = 0;                             /* IMAGE_FILE_MACHINE_UNKNOWN: not a WOW64 process */
#ifdef _WIN64
    if (native) *native = 0x8664;
#else
    if (native) *native = 0x014C;                    /* IMAGE_FILE_MACHINE_I386 */
#endif
    return TRUE;
}

REXAPI BOOL WINAPI rex_HeapQueryInformation(HANDLE h, int cls, PVOID info, SIZE_T len, PSIZE_T ret)
{
    (void)h;
    if (cls == 0 /* HeapCompatibilityInformation */) {
        if (ret) *ret = sizeof(ULONG);
        if (!info || len < sizeof(ULONG)) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
        *(ULONG *)info = 0;                          /* standard heap */
        return TRUE;
    }
    SetLastError(ERROR_INVALID_PARAMETER);
    return FALSE;
}

/* SetDllDirectory: the hosts below XP SP1 have no per-process extra search
 * directory.  Callers use it to *remove* the current directory from the
 * search path (SetDllDirectory("")) as hardening; accepting it keeps them
 * running with the host's classic search order. */
static WCHAR g_dlldir[MAX_PATH];
/* A folder that is named is searched: it goes to the end of this process's
 * PATH, the last place the loader looks (Winamp's Shared\).  It stays there,
 * as the folders REXCORE adds. */
const char *rexsh_devpath_a(const char *in, char *buf, int cap);              /* shimapi26.c: its short name on NT 3.1's FAT */
static void dllpath4(void)
{
    char a[MAX_PATH * 2], b[MAX_PATH * 2], *p; const char *d; DWORD n, e = GetLastError(); int k, i, j;
    if (!g_dlldir[0] || !WideCharToMultiByte(CP_ACP, 0, g_dlldir, -1, a, sizeof a, NULL, NULL)) return;
    d = rexsh_devpath_a(a, b, sizeof b); if (!d || strchr(d, ';')) d = a;
    k = lstrlenA(d);
    n = GetEnvironmentVariableA("PATH", NULL, 0);
    p = (char *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n + MAX_PATH * 2 + 4);
    if (!p) return;
    if (n) GetEnvironmentVariableA("PATH", p, n + 1);
    for (i = 0; p[i]; i = j + (p[j] != 0)) {                     /* there already? */
        for (j = i; p[j] && p[j] != ';'; j++) ;
        if (j - i == k && !rexl_strnicmp(p + i, d, k)) break;
    }
    if (!p[i]) { if (p[0]) lstrcatA(p, ";"); lstrcatA(p, d); SetEnvironmentVariableA("PATH", p); }
    HeapFree(GetProcessHeap(), 0, p);
    SetLastError(e);
}
REXAPI BOOL WINAPI rex_SetDllDirectoryW(LPCWSTR d)
{
    int i = 0;
    if (d) while (d[i] && i < MAX_PATH - 1) { g_dlldir[i] = d[i]; i++; }
    g_dlldir[i] = 0;
    dllpath4();
    return TRUE;
}
REXAPI BOOL WINAPI rex_SetDllDirectoryA(LPCSTR d)
{
    int i = 0;
    if (d) while (d[i] && i < MAX_PATH - 1) { g_dlldir[i] = (WCHAR)(unsigned char)d[i]; i++; }
    g_dlldir[i] = 0;
    dllpath4();
    return TRUE;
}
REXAPI DWORD WINAPI rex_GetDllDirectoryW(DWORD n, LPWSTR buf)
{
    DWORD l = 0;
    while (g_dlldir[l]) l++;
    if (buf && n > l) { memcpy(buf, g_dlldir, (l + 1) * sizeof(WCHAR)); return l; }
    return l + 1;
}

REXAPI BOOL WINAPI rex_AttachConsole(DWORD pid)
{ (void)pid; SetLastError(ERROR_INVALID_HANDLE); return FALSE; }

/* geo-location (XP): "not available" is a documented answer */
REXAPI LONG WINAPI rex_GetUserGeoID(DWORD cls) { (void)cls; return -1; /* GEOID_NOT_AVAILABLE */ }
REXAPI int WINAPI rex_GetGeoInfoW(LONG id, DWORD type, LPWSTR buf, int n, WORD lang)
{ (void)id;(void)type;(void)buf;(void)n;(void)lang; SetLastError(ERROR_INVALID_PARAMETER); return 0; }
REXAPI int WINAPI rex_GetGeoInfoA(LONG id, DWORD type, LPSTR buf, int n, WORD lang)
{ (void)id;(void)type;(void)buf;(void)n;(void)lang; SetLastError(ERROR_INVALID_PARAMETER); return 0; }

/* ======================================================================== */
/*  advapi32                                                                */
/* ======================================================================== */
/* WELL_KNOWN_SID_TYPE -> authority + sub-authorities (domain-relative
 * types need a domain SID and are reported as unsupported) */
static const struct { int type; BYTE auth; BYTE n; DWORD sub[2]; } g_wks[] = {
    { 0, 0, 1, {0} },   { 1, 1, 1, {0} },   { 2, 2, 1, {0} },
    { 3, 3, 1, {0} },   { 4, 3, 1, {1} },   { 5, 3, 1, {2} },   { 6, 3, 1, {3} },
    { 7, 5, 0, {0} },   { 8, 5, 1, {1} },   { 9, 5, 1, {2} },   {10, 5, 1, {3} },
    {11, 5, 1, {4} },   {12, 5, 1, {6} },   {13, 5, 1, {7} },   {14, 5, 1, {8} },
    {15, 5, 1, {9} },   {16, 5, 1, {10} },  {17, 5, 1, {11} },  {18, 5, 1, {12} },
    {19, 5, 1, {13} },  {20, 5, 1, {14} },  {22, 5, 1, {18} },  {23, 5, 1, {19} },
    {24, 5, 1, {20} },  {25, 5, 1, {32} },  {26, 5, 2, {32, 544} },
    {27, 5, 2, {32, 545} }, {28, 5, 2, {32, 546} }, {29, 5, 2, {32, 547} },
    {30, 5, 2, {32, 548} }, {31, 5, 2, {32, 549} }, {32, 5, 2, {32, 550} },
    {33, 5, 2, {32, 551} }, {34, 5, 2, {32, 552} },
    {65, 16, 1, {0} },  {66, 16, 1, {0x1000} }, {67, 16, 1, {0x2000} },
    {68, 16, 1, {0x3000} }, {69, 16, 1, {0x4000} }      /* integrity labels */
};

REXAPI BOOL WINAPI rex_CreateWellKnownSid(int type, PSID domain, PSID sid, DWORD *cb)
{
    int i;
    (void)domain;
    for (i = 0; i < (int)(sizeof g_wks / sizeof g_wks[0]); i++) {
        if (g_wks[i].type == type) {
            SID_IDENTIFIER_AUTHORITY a = {{0, 0, 0, 0, 0, 0}};
            DWORD need = GetSidLengthRequired(g_wks[i].n);
            int k;
            if (!cb) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
            if (!sid || *cb < need) { *cb = need; SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
            a.Value[5] = g_wks[i].auth;
            InitializeSid(sid, &a, g_wks[i].n);
            for (k = 0; k < g_wks[i].n; k++) *GetSidSubAuthority(sid, k) = g_wks[i].sub[k];
            *cb = need;
            return TRUE;
        }
    }
    SetLastError(ERROR_INVALID_PARAMETER);
    return FALSE;
}

/* RtlGenRandom: CryptoAPI's generator (Windows 2000, NT 4.0, 95 OSR2+),
 * else the software generator in shimapi9.c */
BOOL rexsh_soft_random(BYTE *buf, ULONG n);
REXAPI BOOLEAN WINAPI rex_SystemFunction036(PVOID buf, ULONG len)
{
    typedef BOOL (WINAPI *ACQ)(ULONG_PTR *, LPCSTR, LPCSTR, DWORD, DWORD);
    typedef BOOL (WINAPI *GEN)(ULONG_PTR, DWORD, BYTE *);
    static ULONG_PTR prov;
    static ACQ acq; static GEN gen;
    if (!gen) {
        acq = (ACQ)proc("ADVAPI32.DLL", "CryptAcquireContextA");
        gen = (GEN)proc("ADVAPI32.DLL", "CryptGenRandom");
    }
    if (!prov && acq && !acq(&prov, NULL, NULL, 1 /* PROV_RSA_FULL */,
                             0xF0000000UL /* CRYPT_VERIFYCONTEXT */))
        prov = 0;
    if (prov && gen && gen(prov, len, (BYTE *)buf)) return TRUE;
    /* no CryptoAPI (NT 3.x, 95 before OSR2): REXSHIM's own generator */
    return rexsh_soft_random((BYTE *)buf, len) ? TRUE : FALSE;
}

/* ======================================================================== */
/*  user32                                                                  */
/* ======================================================================== */
REXAPI BOOL WINAPI rex_PrintWindow(HWND h, HDC dc, UINT flags)
{
    (void)flags;
    SendMessageA(h, WM_PRINT, (WPARAM)dc,
                 PRF_CHECKVISIBLE | PRF_NONCLIENT | PRF_CLIENT | PRF_ERASEBKGND | PRF_CHILDREN);
    return TRUE;
}

REXAPI int WINAPI rex_GetWindowRgnBox(HWND h, LPRECT rc)
{
    typedef int (WINAPI *P)(HWND, HRGN);
    P gwr = (P)proc("USER32.DLL", "GetWindowRgn");
    HRGN r = CreateRectRgn(0, 0, 0, 0);
    int t = ERROR;
    if (r && gwr && gwr(h, r) != ERROR) t = GetRgnBox(r, rc);
    if (r) DeleteObject(r);
    return t;
}

/* raw input (XP): no raw-input devices to report; callers fall back to the
 * ordinary WM_MOUSE* / WM_KEY* messages they use on 2000 anyway */
REXAPI BOOL WINAPI rex_RegisterRawInputDevices(const void *d, UINT n, UINT cb)
{ (void)d;(void)n;(void)cb; SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
REXAPI UINT WINAPI rex_GetRawInputData(HANDLE h, UINT cmd, LPVOID d, PUINT cb, UINT hdr)
{ (void)h;(void)cmd;(void)d;(void)hdr; if (cb) *cb = 0; SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return (UINT)-1; }
REXAPI UINT WINAPI rex_GetRawInputDeviceList(void *list, PUINT n, UINT cb)
{ (void)list;(void)cb; if (n) *n = 0; return 0; }
REXAPI UINT WINAPI rex_GetRawInputDeviceInfoW(HANDLE h, UINT cmd, LPVOID d, PUINT cb)
{ (void)h;(void)cmd;(void)d;(void)cb; SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return (UINT)-1; }
REXAPI UINT WINAPI rex_GetRawInputDeviceInfoA(HANDLE h, UINT cmd, LPVOID d, PUINT cb)
{ (void)h;(void)cmd;(void)d;(void)cb; SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return (UINT)-1; }
REXAPI UINT WINAPI rex_GetRegisteredRawInputDevices(void *d, PUINT n, UINT cb)
{ (void)d;(void)cb; if (n) *n = 0; return 0; }

/* ======================================================================== */
/*  shell32 (COM objects called through their vtables, no SDK COM headers)  */
/* ======================================================================== */
typedef LONG (WINAPI *PFN_UNK_REL)(void *);
typedef LONG (WINAPI *PFN_PDN)(void *, HWND, void *, LPWSTR, ULONG *, void **, ULONG *);

void *rexsh_pidl_from_path(const WCHAR *p);   /* shimapi50.c */
REXAPI LONG WINAPI rex_SHParseDisplayName(LPCWSTR name, void *bc, void **pidl,
                                           ULONG in, ULONG *out)
{
    typedef LONG (WINAPI *GDF)(void **);
    GDF gdf = (GDF)proc("SHELL32.DLL", "SHGetDesktopFolder");
    void *sf = NULL; LONG hr; ULONG a = in;
    if (pidl) *pidl = NULL;
    if (out) *out = 0;
    if (!gdf || gdf(&sf) < 0 || !sf) {             /* no shell namespace (NT 3.x): file-system PIDLs */
        if (!name || !pidl) return E_INVALIDARG;
        *pidl = rexsh_pidl_from_path(name);
        if (!*pidl) return (LONG)0x80070002L;      /* HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND) */
        if (out) {
            DWORD at = GetFileAttributesW(name);
            *out = (at != 0xFFFFFFFFUL && (at & FILE_ATTRIBUTE_DIRECTORY)) ? (in & 0x20000000UL) : 0;
        }
        return S_OK;
    }
    hr = ((PFN_PDN)(*(void ***)sf)[3])(sf, NULL, bc, (LPWSTR)name, NULL, pidl, in ? &a : NULL);
    ((PFN_UNK_REL)(*(void ***)sf)[2])(sf);
    if (hr >= 0 && out) *out = a & in;
    return hr;
}

REXAPI LONG WINAPI rex_SHOpenFolderAndSelectItems(const void *folder, UINT n,
                                                  const void **items, DWORD flags)
{
    typedef BOOL (WINAPI *P2P)(const void *, LPSTR);
    typedef void *(WINAPI *COMB)(const void *, const void *);
    typedef void (WINAPI *FREE)(void *);
    typedef HINSTANCE (WINAPI *SHEX)(HWND, LPCSTR, LPCSTR, LPCSTR, LPCSTR, INT);
    P2P p2p = (P2P)proc("SHELL32.DLL", "SHGetPathFromIDListA");
    COMB comb = (COMB)proc("SHELL32.DLL", (LPCSTR)25);    /* ILCombine */
    FREE ilfree = (FREE)proc("SHELL32.DLL", (LPCSTR)155); /* ILFree    */
    SHEX shex = (SHEX)proc("SHELL32.DLL", "ShellExecuteA");
    char path[MAX_PATH], arg[MAX_PATH + 16];
    (void)flags;
    if (!p2p || !shex) return E_NOTIMPL;
    path[0] = 0;
    if (n && items && comb) {
        void *full = comb(folder, items[0]);
        if (full) { p2p(full, path); if (ilfree) ilfree(full); }
    }
    if (path[0]) wsprintfA(arg, "/select,\"%s\"", path);
    else if (p2p(folder, path)) wsprintfA(arg, "\"%s\"", path);
    else return E_NOTIMPL;
    return ((INT_PTR)shex(NULL, "open", "explorer.exe", arg, NULL, SW_SHOWNORMAL) > 32)
           ? S_OK : E_NOTIMPL;
}

/* ======================================================================== */
/*  ole32 (COM+ context/interception: absent below XP)                      */
/* ======================================================================== */
REXAPI LONG WINAPI rex_CoGetContextToken(ULONG_PTR *tok)
{ if (tok) *tok = 0; return E_NOTIMPL; }
REXAPI LONG WINAPI rex_CoGetInterceptor(REFIID i, void *outer, REFIID r, void **ppv)
{ (void)i;(void)outer;(void)r; if (ppv) *ppv = NULL; return E_NOTIMPL; }
REXAPI LONG WINAPI rex_CoGetInterceptorFromTypeInfo(REFIID i, void *outer, void *ti, REFIID r, void **ppv)
{ (void)i;(void)outer;(void)ti;(void)r; if (ppv) *ppv = NULL; return E_NOTIMPL; }

/* ======================================================================== */
/*  Winsock: protocol-independent name resolution (IPv4 on these hosts;     */
/*  IPv6 addresses for the sockets of shimapi260.c)                         */
/* ======================================================================== */
int rexsh_v6_shown(void);                                                                        /* shimapi260.c */
LONG WINAPI rex_RtlIpv6StringToAddressExA(LPCSTR s, BYTE *a, PULONG scope, PWORD port);          /* shimapi181.c */
LONG WINAPI rex_RtlIpv6AddressToStringExA(const BYTE *a, ULONG scope, WORD port, LPSTR s, PULONG len);
typedef struct rex_ai {
    int ai_flags, ai_family, ai_socktype, ai_protocol;
    size_t ai_addrlen;
    char *ai_canonname;
    struct sockaddr *ai_addr;
    struct rex_ai *ai_next;
} REX_AI;

struct rex_hostent { char *h_name; char **h_aliases; short h_addrtype; short h_length; char **h_addr_list; };
struct rex_servent { char *s_name; char **s_aliases; short s_port; char *s_proto; };
typedef struct rex_hostent *(WINAPI *GHBN)(const char *);
typedef struct rex_hostent *(WINAPI *GHBA)(const char *, int, int);
typedef struct rex_servent *(WINAPI *GSBN)(const char *, const char *);
typedef struct rex_servent *(WINAPI *GSBP)(int, const char *);
typedef unsigned long (WINAPI *INADDR)(const char *);
typedef unsigned short (WINAPI *HTONS)(unsigned short);

static FARPROC wsproc(const char *fn)
{
    FARPROC f = proc("WS2_32.DLL", fn);
    return f ? f : proc("WSOCK32.DLL", fn);
}

#define REX_EAI_FAIL    11003   /* WSANO_RECOVERY        */
#define REX_EAI_FAMILY  10047   /* WSAEAFNOSUPPORT       */
#define REX_EAI_MEMORY  8       /* WSA_NOT_ENOUGH_MEMORY */
#define REX_EAI_NONAME  11001   /* WSAHOST_NOT_FOUND     */
#define REX_EAI_SERVICE 10109   /* WSATYPE_NOT_FOUND     */

REXAPI void WINAPI rex_freeaddrinfo(REX_AI *ai)
{
    while (ai) { REX_AI *n = ai->ai_next; LocalFree(ai); ai = n; }
}

REXAPI int WINAPI rex_getaddrinfo(const char *node, const char *service,
                                  const REX_AI *hints, REX_AI **res)
{
    GHBN ghbn = (GHBN)wsproc("gethostbyname");
    GSBN gsbn = (GSBN)wsproc("getservbyname");
    INADDR ia = (INADDR)wsproc("inet_addr");
    HTONS hs = (HTONS)wsproc("htons");
    int family = hints ? hints->ai_family : 0, flags = hints ? hints->ai_flags : 0;
    unsigned short port = 0;
    unsigned long addrs[16]; int na = 0, i;
    char *canon = NULL; BYTE a6[16]; ULONG scope = 0; WORD p6 = 0; int six = 0;       /* six: 1 an IPv6 address, 2 IPv4 addresses in IPv6 form */
    REX_AI *head = NULL, **tail = &head;
    if (!res) return REX_EAI_FAIL;
    *res = NULL;
    if (!ghbn || !ia || !hs) return REX_EAI_FAIL;
    if (family != 0 && family != 2 /* AF_INET */ && !(family == 23 && rexsh_v6_shown())) return REX_EAI_FAMILY;
    if (!node && !service) return REX_EAI_NONAME;
    if (node && strchr(node, ':') && rexsh_v6_shown()) {                                         /* an IPv6 address as text */
        if (family == 2 || rex_RtlIpv6StringToAddressExA(node, a6, &scope, &p6) || p6) return REX_EAI_NONAME;
        six = 1;
    } else if (family == 23) {
        memset(a6, 0, sizeof a6);
        if (!node) { six = 1; a6[15] = (flags & 0x0001) ? 0 : 1; }                               /* :: or ::1 */
        else if (!lstrcmpiA(node, "localhost") && !(flags & 0x0004)) { six = 1; a6[15] = 1; }
        else if (flags & 0x0800 /* AI_V4MAPPED */) six = 2;
        else if (flags & 0x0004) return REX_EAI_NONAME;
        else return 11004;                                                                       /* WSANO_DATA: no IPv6 address for that name */
    }
    if (service) {
        const char *p = service; unsigned long v = 0;
        while (*p >= '0' && *p <= '9') v = v * 10 + (unsigned long)(*p++ - '0');
        if (*p == 0 && p != service) port = hs((unsigned short)v);
        else {
            struct rex_servent *se;
            if (flags & 0x0008 /* AI_NUMERICSERV */) return REX_EAI_NONAME;
            se = gsbn ? gsbn(service, (hints && hints->ai_socktype == 2) ? "udp" : "tcp") : NULL;
            if (!se) return REX_EAI_SERVICE;
            port = (unsigned short)se->s_port;
        }
    }
    if (six == 1) na = 1;
    else if (!node) {
        addrs[na++] = (flags & 0x0001 /* AI_PASSIVE */) ? 0UL : ia("127.0.0.1");
    } else if (ia(node) != 0xFFFFFFFFUL || !strcmp(node, "255.255.255.255")) {
        addrs[na++] = ia(node);
    } else {
        struct rex_hostent *he;
        if (flags & 0x0004 /* AI_NUMERICHOST */) return REX_EAI_NONAME;
        he = ghbn(node);
        if (!he || he->h_addrtype != 2) return REX_EAI_NONAME;
        for (i = 0; he->h_addr_list[i] && na < 16; i++)
            memcpy(&addrs[na++], he->h_addr_list[i], 4);
        canon = he->h_name;
    }
    for (i = 0; i < na; i++) {
        int types[2], nt = 0, t;
        if (hints && hints->ai_socktype) types[nt++] = hints->ai_socktype;
        else { types[nt++] = 1; types[nt++] = 2; }           /* STREAM, DGRAM */
        for (t = 0; t < nt; t++) {
            size_t cn = (canon && (flags & 0x0002) && !head) ? strlen(canon) + 1 : 0;
            REX_AI *a = (REX_AI *)LocalAlloc(LPTR, sizeof(REX_AI) + 28 + cn);
            unsigned char *sin;
            if (!a) { rex_freeaddrinfo(head); return REX_EAI_MEMORY; }
            sin = (unsigned char *)(a + 1);
            sin[0] = 2; sin[1] = 0;                           /* AF_INET (LE) */
            memcpy(sin + 2, &port, 2);
            if (six) {
                sin[0] = 23;
                if (six == 1) { memcpy(sin + 8, a6, 16); memcpy(sin + 24, &scope, 4); }
                else { sin[18] = sin[19] = 0xFF; memcpy(sin + 20, &addrs[i], 4); }
            } else memcpy(sin + 4, &addrs[i], 4);
            a->ai_family = six ? 23 : 2;
            a->ai_socktype = types[t];
            a->ai_protocol = hints && hints->ai_protocol ? hints->ai_protocol
                                                          : (types[t] == 2 ? 17 : 6);
            a->ai_addrlen = six ? 28 : 16;
            a->ai_addr = (struct sockaddr *)sin;
            if (cn) { a->ai_canonname = (char *)sin + 28; memcpy(a->ai_canonname, canon, cn); }
            *tail = a; tail = &a->ai_next;
        }
    }
    *res = head;
    return head ? 0 : REX_EAI_NONAME;
}

REXAPI int WINAPI rex_getnameinfo(const void *sa, int salen, char *host, DWORD hl,
                                  char *serv, DWORD sl, int flags)
{
    GHBA ghba = (GHBA)wsproc("gethostbyaddr");
    GSBP gsbp = (GSBP)wsproc("getservbyport");
    HTONS ns = (HTONS)wsproc("ntohs");
    const unsigned char *s = (const unsigned char *)sa;
    unsigned short port; char six[80]; static const BYTE map[12] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xFF }, lo[4] = { 127, 0, 0, 1 }; const BYTE *v4 = s + 4;
    if (!sa || salen < 16 || !ns) return REX_EAI_FAIL;
    six[0] = 0;
    if (s[0] == 23 && s[1] == 0 && salen >= 24 && rexsh_v6_shown()) {
        ULONG n = sizeof six, sc = 0; int k;
        if (salen >= 28) memcpy(&sc, s + 24, 4);
        if (rex_RtlIpv6AddressToStringExA(s + 8, sc, 0, six, &n)) return REX_EAI_FAIL;
        for (k = 8; k < 23 && !s[k]; k++) ;
        v4 = !memcmp(s + 8, map, 12) ? s + 20 : k == 23 && s[23] == 1 ? lo : NULL;               /* the name of the IPv4 address behind it */
    }
    else if (s[0] != 2 || s[1] != 0) return REX_EAI_FAMILY;
    memcpy(&port, s + 2, 2);
    if (host && hl) {
        struct rex_hostent *he = NULL;
        if (!(flags & 0x02 /* NI_NUMERICHOST */) && ghba && v4) he = ghba((const char *)v4, 4, 2);
        if (he && he->h_name) {
            char *n = he->h_name;
            if (flags & 0x01 /* NI_NOFQDN */) { char *d = strchr(n, '.'); if (d) *d = 0; }
            if (strlen(n) >= hl) return REX_EAI_FAIL;
            strcpy(host, n);
        } else {
            char b[80];
            if (flags & 0x04 /* NI_NAMEREQD */) return REX_EAI_NONAME;
            if (six[0]) lstrcpyA(b, six); else wsprintfA(b, "%u.%u.%u.%u", s[4], s[5], s[6], s[7]);
            if (strlen(b) >= hl) return REX_EAI_FAIL;
            strcpy(host, b);
        }
    }
    if (serv && sl) {
        struct rex_servent *se = NULL;
        char b[8];
        if (!(flags & 0x08 /* NI_NUMERICSERV */) && gsbp)
            se = gsbp((int)port, (flags & 0x10 /* NI_DGRAM */) ? "udp" : "tcp");
        if (se && se->s_name && strlen(se->s_name) < sl) strcpy(serv, se->s_name);
        else { wsprintfA(b, "%u", (unsigned)ns(port)); if (strlen(b) >= sl) return REX_EAI_FAIL; strcpy(serv, b); }
    }
    return 0;
}

/* ======================================================================== */
/*  iphlpapi / wtsapi32 / dbghelp                                           */
/* ======================================================================== */
/* GetAdaptersAddresses: shimapi43.c */

/* there are no fast-user-switching sessions to be notified about */
REXAPI BOOL WINAPI rex_WTSRegisterSessionNotification(HWND h, DWORD f) { (void)h;(void)f; return TRUE; }
REXAPI BOOL WINAPI rex_WTSUnRegisterSessionNotification(HWND h) { (void)h; return TRUE; }

/* SymFromAddr over the older SymGetSymFromAddr (dbghelp 5.0 / imagehlp).
 * SYMBOL_INFO is laid out by offset (8-byte aligned ULONG64 members). */
REXAPI BOOL WINAPI rex_SymFromAddr(HANDLE proc_, ULONGLONG addr, ULONGLONG *disp, void *si)
{
    typedef BOOL (WINAPI *P)(HANDLE, DWORD, PDWORD, void *);
    P g = (P)proc("DBGHELP.DLL", "SymGetSymFromAddr");
    struct { DWORD sz, addr, size, flags, maxlen; char name[256]; } is;
    DWORD d = 0;
    BYTE *o = (BYTE *)si;
    ULONG maxlen;
    if (!g) g = (P)proc("IMAGEHLP.DLL", "SymGetSymFromAddr");
    if (!g || !si) { SetLastError(ERROR_NOT_SUPPORTED); return FALSE; }
    memset(&is, 0, sizeof is);
    is.sz = 20; is.maxlen = sizeof is.name - 1;
    if (!g(proc_, (DWORD)addr, &d, &is)) return FALSE;
    maxlen = *(ULONG *)(o + 80);
    *(ULONG *)(o + 28) = is.size;                             /* Size      */
    *(ULONGLONG *)(o + 56) = is.addr;                         /* Address   */
    *(ULONGLONG *)(o + 48) = is.addr;                         /* Value     */
    if (maxlen) {
        ULONG n = 0;
        while (is.name[n] && n + 1 < maxlen) { o[84 + n] = (BYTE)is.name[n]; n++; }
        o[84 + n] = 0;
        *(ULONG *)(o + 76) = n;                               /* NameLen   */
    }
    if (disp) *disp = d;
    return TRUE;
}
