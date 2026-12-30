/*
 * shimapi35.c - RetroExtender shim: POWRPROF and the WinHTTP proxy functions
 * by the Retro Driver Consortium (initial development: ages2001)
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
 *   WinHttpCrackUrl;
 *   sessions, connections and requests: shimapi53.c, over WinINet.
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
    if (!m) m = rexsh_host_lib(dll);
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
static void cpuid35(unsigned long f, unsigned long *r);         /* eax, ebx, ecx, edx */
#pragma aux cpuid35 = "push ebx" "push edi" 0x0f 0xa2 "pop edi" "mov [edi], eax" "mov [edi+4], ebx" "mov [edi+8], ecx" "mov [edi+12], edx" "pop ebx" parm [eax] [edi] modify [eax ecx edx];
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
static void cpuid35(unsigned long f, unsigned long *r)
{
    __asm__ __volatile__("pushl %%ebx\n\tcpuid\n\tmovl %%ebx, %%esi\n\tpopl %%ebx" : "=a"(r[0]), "=S"(r[1]), "=c"(r[2]), "=d"(r[3]) : "0"(f), "2"(0));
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

/* a leaf of the processor's extended functions (80000001h ...): EDX, 0 where there is none (shimapi530.c) */
DWORD rexsh_cpu_ext(DWORD leaf)
{
#if !defined(_WIN64)
    unsigned long r[4]; if (!cpuid_ok35()) return 0;
    cpuid35(0x80000000UL, r); if (r[0] < leaf || r[0] > 0x8000FFFFUL) return 0; cpuid35(leaf, r); return (DWORD)r[3];
#else
    (void)leaf; return 0;
#endif
}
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

/* What a program looks for in HKLM\\HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0 and the system does not write there: "~MHz" (NT 4.0
 * was the first, VMware 1.0 ends without it), "ProcessorNameString" (Windows XP), "VendorIdentifier" (NT 4.0).  REXCORE asks (cpu_value).
 * 0: not known, 1: text in s (64 characters), 2: number in v */
REXAPI int WINAPI rex_RexCpuValue(const char *n, char *s, DWORD *v)
{
#if !defined(_WIN64)
    static int busy; unsigned long r[5]; int i;
    if (busy) return 0;
    if (!lstrcmpiA(n, "~MHz")) { busy = 1; *v = mhz35(); busy = 0; return *v ? 2 : 0; }
    if (!cpuid_ok35()) return 0;
    memset(s, 0, 64);
    if (!lstrcmpiA(n, "VendorIdentifier")) { cpuid35(0, r); memcpy(s, &r[1], 4); memcpy(s + 4, &r[3], 4); memcpy(s + 8, &r[2], 4); return 1; }
    if (lstrcmpiA(n, "ProcessorNameString")) return 0;
    cpuid35(0x80000000UL, r); if (r[0] < 0x80000004UL || r[0] > 0x8000FFFFUL) return 0;
    for (i = 0; i < 3; i++) { cpuid35(0x80000002UL + (DWORD)i, r); memcpy(s + 16 * i, r, 16); }
    for (i = 0; s[i] == ' '; i++) ;
    if (i) memmove(s, s + i, (size_t)(64 - i));
    return s[0] != 0;
#else
    (void)n; (void)s; (void)v; return 0;
#endif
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

/* session handles: shimapi53.c (the WinHTTP transport over WinINet) */
void *rexsh_wh_valid(HANDLE h);
#define wh35(h) rexsh_wh_valid(h)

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

/* WinHttpOpen, WinHttpConnect, the request functions, options: shimapi53.c */
