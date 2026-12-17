/*
 * shimapi35.c - RetroExtender shim: POWRPROF and the WinHTTP proxy functions
 * by ages2001
 *
 * POWRPROF.DLL (Windows 2000).  Chromium's power monitor loads it (a delay
 * import: the delay helper ends the program when the DLL is missing - seen
 * on NT 3.1 as exit code C000001Dh, Chromium's ud2).  On a system without
 * power management:
 *   CallNtPowerInformation  SystemBatteryState / SystemPowerCapabilities from
 *       GetSystemPowerStatus (no battery: on mains), ProcessorInformation one
 *       record per processor with the clock (the registry's ~MHz, else
 *       measured with the time-stamp counter against QueryPerformanceCounter),
 *       SystemExecutionState, LastWakeTime / LastSleepTime (0: never slept),
 *       other levels STATUS_INVALID_PARAMETER as on Windows 2000;
 *   PowerDeterminePlatformRole(Ex)  PlatformRoleDesktop (no battery) or
 *       PlatformRoleMobile;
 *   GetPwrCapabilities, IsPwrSuspendAllowed / IsPwrHibernateAllowed /
 *       IsPwrShutdownAllowed;
 *   PowerRegisterSuspendResumeNotification / PowerSettingRegisterNotification
 *       and the Unregister pair: registered (a handle of their own); these
 *       systems never suspend under a program's feet, so nothing is sent.
 *
 * WINHTTP.DLL (Windows 2000 SP3 / XP).  Chromium reads the system proxy
 * settings with it.  Here:
 *   WinHttpGetIEProxyConfigForCurrentUser  the user's Internet Settings
 *       (ProxyEnable, ProxyServer, ProxyOverride, AutoConfigURL; automatic
 *       detection off unless the settings ask for it);
 *   WinHttpGetDefaultProxyConfiguration  WINHTTP_ACCESS_TYPE_NO_PROXY;
 *   WinHttpGetProxyForUrl  automatic configuration needs a PAC script engine,
 *       which these systems lack: ERROR_WINHTTP_AUTODETECTION_FAILED for
 *       detection, ERROR_WINHTTP_UNABLE_TO_DOWNLOAD_SCRIPT for a script URL;
 *   WinHttpOpen / WinHttpCloseHandle / WinHttpSetTimeouts / WinHttpSetOption
 *       / WinHttpQueryOption (timeouts, context value) on session handles,
 *       WinHttpCrackUrl, WinHttpCheckPlatform (FALSE: no WinHTTP transport);
 *   WinHttpConnect and the request functions: ERROR_WINHTTP_... no transport
 *       here - WinHttpConnect fails with ERROR_NOT_SUPPORTED.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#define REXAPI

/* ======================================================================== */
/*  POWRPROF                                                                */
/* ======================================================================== */
static FARPROC host35(const char *dll, const char *fn)
{   /* the system's export, never REXSHIM's own */
    HMODULE m = GetModuleHandleA(dll), self = GetModuleHandleA("REXSHIM.DLL");
    FARPROC f; MEMORY_BASIC_INFORMATION mi;
    if (!m) m = LoadLibraryA(dll);
    f = m ? GetProcAddress(m, fn) : NULL;
    if (f && self && VirtualQuery((LPCVOID)f, &mi, sizeof mi) && mi.AllocationBase == (PVOID)self) return NULL;
    return f;
}

#if !defined(_WIN64)
#if defined(__WATCOMC__)
static unsigned long long rdtsc35(void);
#pragma aux rdtsc35 = 0x0f 0x31 value [edx eax];   /* rdtsc */
static int cpuid_ok35(void);   /* EFLAGS.ID can be toggled: CPUID exists */
#pragma aux cpuid_ok35 = "pushfd" "pop eax" "mov ecx, eax" "xor eax, 200000h" "push eax" "popfd" \
    "pushfd" "pop eax" "push ecx" "popfd" "xor eax, ecx" "shr eax, 21" "and eax, 1" value [eax] modify [ecx];
static unsigned long cpuid1_edx35(void);
#pragma aux cpuid1_edx35 = "push ebx" "mov eax, 1" 0x0f 0xa2 "pop ebx" value [edx] modify [eax ecx];   /* cpuid */
#else
static unsigned long long rdtsc35(void) { unsigned long lo, hi; __asm__ __volatile__("rdtsc" : "=a"(lo), "=d"(hi)); return ((unsigned long long)hi << 32) | lo; }
static int cpuid_ok35(void)
{
    unsigned long a, b;
    __asm__ __volatile__("pushfl; popl %0; movl %0, %1; xorl $0x200000, %0; pushl %0; popfl; pushfl; popl %0; pushl %1; popfl"
                         : "=&r"(a), "=&r"(b));
    return ((a ^ b) >> 21) & 1;
}
static unsigned long cpuid1_edx35(void)
{
    unsigned long a = 1, b, c = 0, d;
    __asm__ __volatile__("pushl %%ebx\n\tcpuid\n\tmovl %%ebx, %%esi\n\tpopl %%ebx" : "+a"(a), "=S"(b), "+c"(c), "=d"(d));
    (void)b;
    return d;
}
#endif
#endif

/* the processor clock in MHz: the registry (NT 4.0 and later), else measured */
static DWORD mhz35(void)
{
    static DWORD mhz;
    HKEY k; DWORD v = 0, t, n = sizeof v;
    if (mhz) return mhz;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", 0, KEY_READ, &k) == ERROR_SUCCESS) {
        if (RegQueryValueExA(k, "~MHz", NULL, &t, (LPBYTE)&v, &n) == ERROR_SUCCESS && t == REG_DWORD && v) mhz = v;
        RegCloseKey(k);
    }
#if !defined(_WIN64)
    if (!mhz && cpuid_ok35() && (cpuid1_edx35() & 0x10)) {     /* a time-stamp counter */
        LARGE_INTEGER f, a, b; unsigned long long ta, tb;
        if (QueryPerformanceFrequency(&f) && f.QuadPart) {
            QueryPerformanceCounter(&a); ta = rdtsc35();
            Sleep(50);
            QueryPerformanceCounter(&b); tb = rdtsc35();
            if (b.QuadPart > a.QuadPart)
                mhz = (DWORD)((double)(tb - ta) * (double)f.QuadPart / (double)(b.QuadPart - a.QuadPart) / 1e6 + 0.5);
        }
    }
#endif
    return mhz;
}

#define STATUS_SUCCESS_            0x00000000L
#define STATUS_INVALID_PARAMETER_  0xC000000DL
#define STATUS_BUFFER_TOO_SMALL_   0xC0000023L

/* SYSTEM_BATTERY_STATE: 4 BOOLEANs, 4 spare bytes, MaxCapacity,
 * RemainingCapacity, Rate (LONG), EstimatedTime, DefaultAlert1, DefaultAlert2 */
typedef struct { BOOLEAN ac, present, charging, discharging, spare[4]; DWORD maxcap, remcap; LONG rate; DWORD est, al1, al2; } RX_SBS;

static void power35(SYSTEM_POWER_STATUS *s)
{
    typedef BOOL (WINAPI *P)(LPSYSTEM_POWER_STATUS);
    P f = (P)host35("KERNEL32.DLL", "GetSystemPowerStatus");
    if (!f || !f(s)) {
        memset(s, 0, sizeof *s);
        s->ACLineStatus = 1; s->BatteryFlag = 128; s->BatteryLifePercent = 255;
        s->BatteryLifeTime = s->BatteryFullLifeTime = 0xFFFFFFFF;
    }
}
static int battery35(void)
{
    SYSTEM_POWER_STATUS s; power35(&s);
    return !(s.BatteryFlag & 128) && s.BatteryFlag != 255;
}

REXAPI LONG WINAPI rex_CallNtPowerInformation(int level, PVOID in, ULONG inlen, PVOID out, ULONG outlen)
{
    typedef LONG (WINAPI *P)(int, PVOID, ULONG, PVOID, ULONG);
    P f = (P)host35("POWRPROF.DLL", "CallNtPowerInformation");
    if (f) return f(level, in, inlen, out, outlen);
    switch (level) {
    case 5: {                                           /* SystemBatteryState */
        RX_SBS *b = (RX_SBS *)out; SYSTEM_POWER_STATUS s;
        if (!out || outlen < sizeof *b) return (LONG)STATUS_BUFFER_TOO_SMALL_;
        memset(b, 0, sizeof *b);
        power35(&s);
        b->ac = s.ACLineStatus == 1;
        b->present = battery35();
        b->charging = b->present && (s.BatteryFlag & 8);
        b->discharging = b->present && !b->ac;
        b->est = s.BatteryLifeTime;
        if (b->present && s.BatteryLifePercent <= 100) { b->maxcap = 100; b->remcap = s.BatteryLifePercent; }
        return STATUS_SUCCESS_;
    }
    case 4: {                                           /* SystemPowerCapabilities (76 bytes) */
        BYTE *c = (BYTE *)out;
        if (!out || outlen < 76) return (LONG)STATUS_BUFFER_TOO_SMALL_;
        memset(c, 0, 76);
        c[0] = 1;                                       /* PowerButtonPresent */
        c[14] = (BYTE)battery35();                      /* SystemBatteriesPresent */
        return STATUS_SUCCESS_;
    }
    case 11: {                                          /* ProcessorInformation */
        SYSTEM_INFO si; DWORD i, n, *r = (DWORD *)out, m = mhz35();
        GetSystemInfo(&si);
        n = si.dwNumberOfProcessors ? si.dwNumberOfProcessors : 1;
        if (!out || outlen < n * 24) return (LONG)STATUS_BUFFER_TOO_SMALL_;
        for (i = 0; i < n; i++, r += 6) {
            r[0] = i; r[1] = m; r[2] = m; r[3] = m; r[4] = 0; r[5] = 0;
        }
        return STATUS_SUCCESS_;
    }
    case 16:                                            /* SystemExecutionState */
        if (!out || outlen < sizeof(ULONG)) return (LONG)STATUS_BUFFER_TOO_SMALL_;
        *(ULONG *)out = 0;
        return STATUS_SUCCESS_;
    case 14: case 15:                                   /* LastWakeTime, LastSleepTime */
        if (!out || outlen < 8) return (LONG)STATUS_BUFFER_TOO_SMALL_;
        memset(out, 0, 8);
        return STATUS_SUCCESS_;
    }
    return (LONG)STATUS_INVALID_PARAMETER_;
}

REXAPI int WINAPI rex_PowerDeterminePlatformRole(void)
{
    typedef int (WINAPI *P)(void);
    P f = (P)host35("POWRPROF.DLL", "PowerDeterminePlatformRole");
    if (f) return f();
    return battery35() ? 2 /* PlatformRoleMobile */ : 1 /* PlatformRoleDesktop */;
}
REXAPI int WINAPI rex_PowerDeterminePlatformRoleEx(ULONG version)
{
    typedef int (WINAPI *P)(ULONG);
    P f = (P)host35("POWRPROF.DLL", "PowerDeterminePlatformRoleEx");
    if (f) return f(version);
    if (version != 1 && version != 2) return 0;         /* PlatformRoleUnspecified */
    return rex_PowerDeterminePlatformRole();
}
REXAPI BOOLEAN WINAPI rex_GetPwrCapabilities(PVOID caps)
{
    typedef BOOLEAN (WINAPI *P)(PVOID);
    P f = (P)host35("POWRPROF.DLL", "GetPwrCapabilities");
    if (f) return f(caps);
    if (!caps) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    return rex_CallNtPowerInformation(4, NULL, 0, caps, 76) == STATUS_SUCCESS_;
}
REXAPI BOOLEAN WINAPI rex_IsPwrSuspendAllowed(void)   { return FALSE; }
REXAPI BOOLEAN WINAPI rex_IsPwrHibernateAllowed(void) { return FALSE; }
REXAPI BOOLEAN WINAPI rex_IsPwrShutdownAllowed(void)  { return TRUE; }

static LONG g_pwrnext;
REXAPI DWORD WINAPI rex_PowerRegisterSuspendResumeNotification(DWORD flags, HANDLE recipient, PVOID *reg)
{
    typedef DWORD (WINAPI *P)(DWORD, HANDLE, PVOID *);
    P f = (P)host35("POWRPROF.DLL", "PowerRegisterSuspendResumeNotification");
    if (f) return f(flags, recipient, reg);
    if (!recipient || !reg) return ERROR_INVALID_PARAMETER;
    *reg = (PVOID)(ULONG_PTR)(0x50570000UL + (ULONG)InterlockedIncrement(&g_pwrnext));
    return ERROR_SUCCESS;
}
REXAPI DWORD WINAPI rex_PowerUnregisterSuspendResumeNotification(PVOID reg)
{
    typedef DWORD (WINAPI *P)(PVOID);
    P f = (P)host35("POWRPROF.DLL", "PowerUnregisterSuspendResumeNotification");
    if (f) return f(reg);
    return reg ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}
REXAPI DWORD WINAPI rex_PowerSettingRegisterNotification(const GUID *setting, DWORD flags, HANDLE recipient, PVOID *reg)
{
    typedef DWORD (WINAPI *P)(const GUID *, DWORD, HANDLE, PVOID *);
    P f = (P)host35("POWRPROF.DLL", "PowerSettingRegisterNotification");
    if (f) return f(setting, flags, recipient, reg);
    if (!setting || !recipient || !reg) return ERROR_INVALID_PARAMETER;
    *reg = (PVOID)(ULONG_PTR)(0x50570000UL + (ULONG)InterlockedIncrement(&g_pwrnext));
    return ERROR_SUCCESS;
}
REXAPI DWORD WINAPI rex_PowerSettingUnregisterNotification(PVOID reg)
{
    typedef DWORD (WINAPI *P)(PVOID);
    P f = (P)host35("POWRPROF.DLL", "PowerSettingUnregisterNotification");
    if (f) return f(reg);
    return reg ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

/* ======================================================================== */
/*  WINHTTP: proxy settings, URL cracking, sessions                         */
/* ======================================================================== */
#define ERROR_WINHTTP_INVALID_URL_            12005
#define ERROR_WINHTTP_UNRECOGNIZED_SCHEME_    12006
#define ERROR_WINHTTP_INCORRECT_HANDLE_TYPE_  12018
#define ERROR_WINHTTP_UNABLE_TO_DOWNLOAD_SCRIPT_ 12167
#define ERROR_WINHTTP_AUTODETECTION_FAILED_   12180
#define ERROR_WINHTTP_INVALID_OPTION_         12009

typedef struct { BOOL autodetect; LPWSTR autoconfig, proxy, bypass; } RX_IEPC;
typedef struct { DWORD access; LPWSTR proxy, bypass; } RX_WPI;

static LPWSTR gdup35(const char *a)
{
    int n; LPWSTR w;
    if (!a || !*a) return NULL;
    n = MultiByteToWideChar(CP_ACP, 0, a, -1, NULL, 0);
    w = (LPWSTR)GlobalAlloc(GMEM_FIXED, n * sizeof(WCHAR));    /* the caller frees with GlobalFree */
    if (w) MultiByteToWideChar(CP_ACP, 0, a, -1, w, n);
    return w;
}
REXAPI BOOL WINAPI rex_WinHttpGetIEProxyConfigForCurrentUser(RX_IEPC *c)
{
    typedef BOOL (WINAPI *P)(RX_IEPC *);
    P f = (P)host35("WINHTTP.DLL", "WinHttpGetIEProxyConfigForCurrentUser");
    HKEY k; DWORD en = 0, t, n; char buf[2048];
    if (f) return f(c);
    if (!c) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    memset(c, 0, sizeof *c);
    if (RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\Microsoft\\Windows\\CurrentVersion\\Internet Settings",
                      0, KEY_READ, &k) != ERROR_SUCCESS) return TRUE;   /* no settings: direct connections */
    n = sizeof en;
    if (RegQueryValueExA(k, "ProxyEnable", NULL, &t, (LPBYTE)&en, &n) != ERROR_SUCCESS || t != REG_DWORD) en = 0;
    if (en) {
        n = sizeof buf;
        if (RegQueryValueExA(k, "ProxyServer", NULL, &t, (LPBYTE)buf, &n) == ERROR_SUCCESS && t == REG_SZ) c->proxy = gdup35(buf);
        n = sizeof buf;
        if (RegQueryValueExA(k, "ProxyOverride", NULL, &t, (LPBYTE)buf, &n) == ERROR_SUCCESS && t == REG_SZ) c->bypass = gdup35(buf);
    }
    n = sizeof buf;
    if (RegQueryValueExA(k, "AutoConfigURL", NULL, &t, (LPBYTE)buf, &n) == ERROR_SUCCESS && t == REG_SZ) c->autoconfig = gdup35(buf);
    RegCloseKey(k);
    return TRUE;
}
REXAPI BOOL WINAPI rex_WinHttpGetDefaultProxyConfiguration(RX_WPI *p)
{
    typedef BOOL (WINAPI *P)(RX_WPI *);
    P f = (P)host35("WINHTTP.DLL", "WinHttpGetDefaultProxyConfiguration");
    if (f) return f(p);
    if (!p) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    p->access = 1;                                      /* WINHTTP_ACCESS_TYPE_NO_PROXY */
    p->proxy = p->bypass = NULL;
    return TRUE;
}

/* session handles: a small block marked with a magic number */
typedef struct { DWORD magic, kind; DWORD tresolve, tconnect, tsend, treceive; DWORD_PTR ctx; } RX_WH;
#define WH_MAGIC 0x52584854UL   /* 'RXHT' */
static RX_WH *wh35(HANDLE h)
{
    RX_WH *w = (RX_WH *)h;
    if (!w || IsBadReadPtr(w, sizeof *w) || w->magic != WH_MAGIC) return NULL;
    return w;
}
REXAPI HANDLE WINAPI rex_WinHttpOpen(LPCWSTR agent, DWORD access, LPCWSTR proxy, LPCWSTR bypass, DWORD flags)
{
    typedef HANDLE (WINAPI *P)(LPCWSTR, DWORD, LPCWSTR, LPCWSTR, DWORD);
    P f = (P)host35("WINHTTP.DLL", "WinHttpOpen");
    RX_WH *w;
    if (f) return f(agent, access, proxy, bypass, flags);
    (void)agent; (void)proxy; (void)bypass; (void)flags;
    w = (RX_WH *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *w);
    if (!w) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return NULL; }
    w->magic = WH_MAGIC; w->kind = 1;                   /* WINHTTP_HANDLE_TYPE_SESSION */
    w->tresolve = 0; w->tconnect = 60000; w->tsend = 30000; w->treceive = 30000;
    (void)access;
    return (HANDLE)w;
}
REXAPI BOOL WINAPI rex_WinHttpCloseHandle(HANDLE h)
{
    typedef BOOL (WINAPI *P)(HANDLE);
    P f = (P)host35("WINHTTP.DLL", "WinHttpCloseHandle");
    RX_WH *w;
    if (f) return f(h);
    w = wh35(h);
    if (!w) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    w->magic = 0;
    HeapFree(GetProcessHeap(), 0, w);
    return TRUE;
}
REXAPI BOOL WINAPI rex_WinHttpSetTimeouts(HANDLE h, int res, int con, int snd, int rcv)
{
    typedef BOOL (WINAPI *P)(HANDLE, int, int, int, int);
    P f = (P)host35("WINHTTP.DLL", "WinHttpSetTimeouts");
    RX_WH *w;
    if (f) return f(h, res, con, snd, rcv);
    w = wh35(h);
    if (!w) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    if (res < -1 || con < -1 || snd < -1 || rcv < -1) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    w->tresolve = (DWORD)res; w->tconnect = (DWORD)con; w->tsend = (DWORD)snd; w->treceive = (DWORD)rcv;
    return TRUE;
}
REXAPI BOOL WINAPI rex_WinHttpSetOption(HANDLE h, DWORD opt, LPVOID buf, DWORD len)
{
    typedef BOOL (WINAPI *P)(HANDLE, DWORD, LPVOID, DWORD);
    P f = (P)host35("WINHTTP.DLL", "WinHttpSetOption");
    RX_WH *w;
    if (f) return f(h, opt, buf, len);
    w = wh35(h);
    if (!w) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    if (opt == 45 /* WINHTTP_OPTION_CONTEXT_VALUE */ && buf && len >= sizeof(DWORD_PTR)) { w->ctx = *(DWORD_PTR *)buf; return TRUE; }
    if ((opt == 2 || opt == 3 || opt == 5 || opt == 6 || opt == 7) && buf && len >= sizeof(DWORD)) {
        DWORD v = *(DWORD *)buf;                        /* RESOLVE, CONNECT, SEND, RECEIVE, RECEIVE_RESPONSE timeouts */
        if (opt == 2) w->tresolve = v; else if (opt == 3) w->tconnect = v; else if (opt == 5) w->tsend = v;
        else w->treceive = v;
        return TRUE;
    }
    SetLastError(ERROR_WINHTTP_INVALID_OPTION_);
    return FALSE;
}
REXAPI BOOL WINAPI rex_WinHttpQueryOption(HANDLE h, DWORD opt, LPVOID buf, LPDWORD len)
{
    typedef BOOL (WINAPI *P)(HANDLE, DWORD, LPVOID, LPDWORD);
    P f = (P)host35("WINHTTP.DLL", "WinHttpQueryOption");
    RX_WH *w; DWORD v;
    if (f) return f(h, opt, buf, len);
    w = wh35(h);
    if (!w) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    if (!len) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (opt == 45) {
        if (!buf || *len < sizeof(DWORD_PTR)) { *len = sizeof(DWORD_PTR); SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
        *(DWORD_PTR *)buf = w->ctx; *len = sizeof(DWORD_PTR); return TRUE;
    }
    if (opt == 9) v = w->kind;                          /* WINHTTP_OPTION_HANDLE_TYPE */
    else if (opt == 2) v = w->tresolve;
    else if (opt == 3) v = w->tconnect;
    else if (opt == 5) v = w->tsend;
    else if (opt == 6 || opt == 7) v = w->treceive;
    else { SetLastError(ERROR_WINHTTP_INVALID_OPTION_); return FALSE; }
    if (!buf || *len < sizeof v) { *len = sizeof v; SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    *(DWORD *)buf = v; *len = sizeof v;
    return TRUE;
}
REXAPI BOOL WINAPI rex_WinHttpCheckPlatform(void)
{
    typedef BOOL (WINAPI *P)(void);
    P f = (P)host35("WINHTTP.DLL", "WinHttpCheckPlatform");
    return f ? f() : FALSE;
}
/* WinHttpGetProxyForUrl: automatic proxy configuration runs a PAC script */
REXAPI BOOL WINAPI rex_WinHttpGetProxyForUrl(HANDLE s, LPCWSTR url, PVOID opts, RX_WPI *info)
{
    typedef BOOL (WINAPI *P)(HANDLE, LPCWSTR, PVOID, RX_WPI *);
    P f = (P)host35("WINHTTP.DLL", "WinHttpGetProxyForUrl");
    DWORD fl;
    if (f) return f(s, url, opts, info);
    if (!wh35(s)) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    if (!url || !opts || !info) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    fl = *(DWORD *)opts;                                 /* WINHTTP_AUTOPROXY_OPTIONS.dwFlags */
    SetLastError((fl & 2) ? ERROR_WINHTTP_UNABLE_TO_DOWNLOAD_SCRIPT_ : ERROR_WINHTTP_AUTODETECTION_FAILED_);
    return FALSE;
}
REXAPI HANDLE WINAPI rex_WinHttpConnect(HANDLE s, LPCWSTR server, WORD port, DWORD res)
{
    typedef HANDLE (WINAPI *P)(HANDLE, LPCWSTR, WORD, DWORD);
    P f = (P)host35("WINHTTP.DLL", "WinHttpConnect");
    if (f) return f(s, server, port, res);
    if (!wh35(s)) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    SetLastError(ERROR_NOT_SUPPORTED);                  /* no WinHTTP transport on this system */
    return NULL;
}

/* URL_COMPONENTS: the structure size, then pointer/length pairs and numbers */
typedef struct {
    DWORD size; LPWSTR scheme; DWORD schemelen; int nscheme; LPWSTR host; DWORD hostlen; WORD port;
    LPWSTR user; DWORD userlen; LPWSTR pass; DWORD passlen; LPWSTR path; DWORD pathlen; LPWSTR extra; DWORD extralen;
} RX_UC;
static BOOL part35(LPCWSTR s, int n, LPWSTR *p, DWORD *len, DWORD flags)
{
    if (!*p && !*len) return TRUE;                      /* not asked for */
    if (!*p) { *p = (LPWSTR)s; *len = (DWORD)n; return TRUE; }   /* pointer into the URL */
    if (*len <= (DWORD)n) { *len = (DWORD)n + 1; SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    memcpy(*p, s, n * sizeof(WCHAR)); (*p)[n] = 0; *len = (DWORD)n;
    (void)flags;
    return TRUE;
}
REXAPI BOOL WINAPI rex_WinHttpCrackUrl(LPCWSTR url, DWORD urllen, DWORD flags, RX_UC *uc)
{
    typedef BOOL (WINAPI *P)(LPCWSTR, DWORD, DWORD, RX_UC *);
    P f = (P)host35("WINHTTP.DLL", "WinHttpCrackUrl");
    int n, i, se, hs, he, ps, pe, us, ue, ws, we, as, ae, port = 0, hasport = 0, xs;
    if (f) return f(url, urllen, flags, uc);
    if (!url || !uc || uc->size != sizeof *uc) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    n = urllen ? (int)urllen : lstrlenW(url);
    for (se = 0; se < n && url[se] != ':'; se++) ;
    if (se >= n || se + 2 >= n || url[se + 1] != '/' || url[se + 2] != '/') { SetLastError(ERROR_WINHTTP_INVALID_URL_); return FALSE; }
    if (se == 4 && (url[0] | 32) == 'h' && (url[1] | 32) == 't' && (url[2] | 32) == 't' && (url[3] | 32) == 'p') { uc->nscheme = 1; port = 80; }
    else if (se == 5 && (url[0] | 32) == 'h' && (url[1] | 32) == 't' && (url[2] | 32) == 't' && (url[3] | 32) == 'p' && (url[4] | 32) == 's') { uc->nscheme = 2; port = 443; }
    else { SetLastError(ERROR_WINHTTP_UNRECOGNIZED_SCHEME_); return FALSE; }
    as = se + 3;                                        /* authority */
    for (ae = as; ae < n && url[ae] != '/' && url[ae] != '?' && url[ae] != '#'; ae++) ;
    us = ue = ws = we = -1;
    for (i = ae - 1; i >= as && url[i] != '@'; i--) ;
    hs = as;
    if (i >= as) {                                      /* user[:password]@ */
        int c;
        for (c = as; c < i && url[c] != ':'; c++) ;
        us = as; ue = c;
        if (c < i) { ws = c + 1; we = i; }
        hs = i + 1;
    }
    he = ae;
    if (hs < ae && url[hs] == '[') { for (he = hs; he < ae && url[he] != ']'; he++) ; if (he < ae) he++; }
    else for (he = hs; he < ae && url[he] != ':'; he++) ;
    if (he < ae && url[he] == ':') {
        int v = 0;
        for (i = he + 1; i < ae; i++) { if (url[i] < '0' || url[i] > '9') { SetLastError(ERROR_WINHTTP_INVALID_URL_); return FALSE; } v = v * 10 + (url[i] - '0'); }
        if (v > 65535) { SetLastError(ERROR_WINHTTP_INVALID_URL_); return FALSE; }
        port = v; hasport = 1;
    }
    (void)hasport;
    if (he == hs) { SetLastError(ERROR_WINHTTP_INVALID_URL_); return FALSE; }
    ps = ae;
    for (xs = ps; xs < n && url[xs] != '?' && url[xs] != '#'; xs++) ;
    pe = xs;
    if (!part35(url, se, &uc->scheme, &uc->schemelen, flags)) return FALSE;
    if (!part35(url + hs, he - hs, &uc->host, &uc->hostlen, flags)) return FALSE;
    if (!part35(us >= 0 ? url + us : url + hs, us >= 0 ? ue - us : 0, &uc->user, &uc->userlen, flags)) return FALSE;
    if (!part35(ws >= 0 ? url + ws : url + hs, ws >= 0 ? we - ws : 0, &uc->pass, &uc->passlen, flags)) return FALSE;
    if (!part35(url + ps, pe - ps, &uc->path, &uc->pathlen, flags)) return FALSE;
    if (!part35(url + xs, n - xs, &uc->extra, &uc->extralen, flags)) return FALSE;
    uc->port = (WORD)port;
    return TRUE;
}

/* request handles come only from WinHttpConnect / WinHttpOpenRequest, which
 * cannot make one here: every request function sees an invalid handle */
REXAPI HANDLE WINAPI rex_WinHttpOpenRequest(HANDLE c, LPCWSTR verb, LPCWSTR obj, LPCWSTR ver, LPCWSTR ref, LPCWSTR *types, DWORD fl)
{
    typedef HANDLE (WINAPI *P)(HANDLE, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR *, DWORD);
    P f = (P)host35("WINHTTP.DLL", "WinHttpOpenRequest");
    if (f) return f(c, verb, obj, ver, ref, types, fl);
    SetLastError(wh35(c) ? ERROR_WINHTTP_INCORRECT_HANDLE_TYPE_ : ERROR_INVALID_HANDLE);
    return NULL;
}
#define RQ35(name, decl, args) \
REXAPI BOOL WINAPI rex_##name decl \
{ \
    typedef BOOL (WINAPI *P) decl; \
    P f = (P)host35("WINHTTP.DLL", #name); \
    if (f) return f args; \
    SetLastError(wh35(h) ? ERROR_WINHTTP_INCORRECT_HANDLE_TYPE_ : ERROR_INVALID_HANDLE); \
    return FALSE; \
}
RQ35(WinHttpAddRequestHeaders, (HANDLE h, LPCWSTR hd, DWORD n, DWORD m), (h, hd, n, m))
RQ35(WinHttpSendRequest, (HANDLE h, LPCWSTR hd, DWORD n, LPVOID o, DWORD ol, DWORD tl, DWORD_PTR ctx), (h, hd, n, o, ol, tl, ctx))
RQ35(WinHttpReceiveResponse, (HANDLE h, LPVOID r), (h, r))
RQ35(WinHttpQueryHeaders, (HANDLE h, DWORD lvl, LPCWSTR nm, LPVOID b, LPDWORD bl, LPDWORD idx), (h, lvl, nm, b, bl, idx))
RQ35(WinHttpReadData, (HANDLE h, LPVOID b, DWORD n, LPDWORD rd), (h, b, n, rd))
RQ35(WinHttpWriteData, (HANDLE h, LPCVOID b, DWORD n, LPDWORD wr), (h, b, n, wr))
RQ35(WinHttpQueryDataAvailable, (HANDLE h, LPDWORD n), (h, n))
