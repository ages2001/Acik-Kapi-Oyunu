/*
 * netcfg.c - RetroExtender: the network configuration (INetCfg, batch 168)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   NETCFG DLL list OUT                    what is installed
 *   NETCFG DLL install INF NAME OUT        copy the INF as setup programs do
 *                                          (SetupCopyOEMInf), install component
 *                                          NAME of the class the INF is of
 *   NETCFG DLL remove NAME OUT             remove it again
 *
 * DLL is REXSHIM.DLL, or "-" for the system's own class and SETUPAPI (Windows
 * 2000 and later).  Nothing is linked but KERNEL32 and ADVAPI32.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

typedef HRESULT (WINAPI *M0)(void *);
typedef HRESULT (WINAPI *M1)(void *, const void *);
typedef HRESULT (WINAPI *M2)(void *, const void *, void *);
typedef HRESULT (WINAPI *M3)(void *, const void *, const void *, void *);
typedef HRESULT (WINAPI *MLOCK)(void *, DWORD, LPCWSTR, LPWSTR *);
typedef HRESULT (WINAPI *MNEXT)(void *, ULONG, void **, ULONG *);
typedef HRESULT (WINAPI *MINST)(void *, LPCWSTR, void *, DWORD, DWORD, LPCWSTR, LPCWSTR, void **);
#define V(o, i) ((*(void ***)(o))[i])

static const GUID CLS = { 0x5b035261, 0x40f9, 0x11d1, { 0xaa, 0xec, 0x00, 0x80, 0x5f, 0xc1, 0x27, 0x0e } };
static GUID iid(DWORD k) { GUID g = { 0xc0e8ae00, 0x306e, 0x11d1, { 0xaa, 0xcf, 0x00, 0x80, 0x5f, 0xc1, 0x27, 0x0e } }; g.Data1 |= k; return g; }
static GUID cls(DWORD k) { GUID g = { 0x4d36e900, 0xe325, 0x11ce, { 0xbf, 0xc1, 0x08, 0x00, 0x2b, 0xe1, 0x03, 0x18 } }; g.Data1 |= k; return g; }
static FILE *out; static int bad;
static void res(const char *what, HRESULT hr, int ok) { fprintf(out, "%-6s %-34s hr=%08lx\n", ok ? "ok" : "FAIL", what, (unsigned long)hr); fflush(out); if (!ok) bad++; }

static void show(void *c)
{
    LPWSTR s[4]; DWORD chr = 0; GUID g, in; int i; HRESULT hr;
    memset(s, 0, sizeof s); memset(&g, 0, sizeof g); memset(&in, 0, sizeof in);
    hr = ((M1)V(c, 6))(c, &s[0]);                                               /* GetId */
    if (hr != S_OK) res("GetId", hr, 0);
    ((M1)V(c, 3))(c, &s[1]); ((M1)V(c, 11))(c, &s[2]); ((M1)V(c, 7))(c, &chr); ((M1)V(c, 10))(c, &g); ((M1)V(c, 8))(c, &in);
    fprintf(out, "       class %02lx  chr %04lx  {%08lx-%04x-%04x-..}", (unsigned long)(g.Data1 & 0xFF), (unsigned long)chr, (unsigned long)in.Data1, in.Data2, in.Data3);
    for (i = 0; i < 3; i++) { char b[200]; b[0] = 0; if (s[i]) WideCharToMultiByte(CP_ACP, 0, s[i], -1, b, sizeof b, NULL, NULL); fprintf(out, "  %s", b); }
    fprintf(out, "\n");
}
static int list(void *cfg)
{
    void *e = NULL, *c; ULONG got; int n = 0; HRESULT hr = ((M2)V(cfg, 7))(cfg, NULL, &e);
    res("EnumComponents(all)", hr, hr == S_OK && e);
    if (hr != S_OK || !e) return 0;
    while (((MNEXT)V(e, 3))(e, 1, &c, &got) == S_OK && got == 1) { show(c); ((M0)V(c, 2))(c); n++; }
    ((M0)V(e, 2))(e);
    fprintf(out, "       %d components\n", n);
    return n;
}

int main(int argc, char **argv)
{
    HMODULE m, sa = NULL, ole; void *cfg = NULL, *lock = NULL, *c = NULL, *su = NULL; HRESULT hr; LPWSTR who = NULL; WCHAR name[200], inf[MAX_PATH], d[MAX_PATH]; GUID g, i93 = iid(0x93), i9f = iid(0x9F), i9d = iid(0x9D);
    typedef HRESULT (WINAPI *P_CCI)(const GUID *, void *, DWORD, const GUID *, void **); typedef HRESULT (WINAPI *P_CI)(void *); typedef HRESULT (WINAPI *P_RCC)(const GUID *, const GUID *, void **);
    P_CCI cci; P_CI ci; P_RCC rcc; int own = argc > 1 && strcmp(argv[1], "-");
    if (argc < 4) { printf("NETCFG DLL|- list OUT | install INF NAME OUT | remove NAME OUT\n"); return 2; }
    out = fopen(argv[argc - 1], "w");
    if (!out) out = stdout;
    m = LoadLibraryA(own ? argv[1] : "OLE32.DLL"); ole = m;
    if (!own) sa = LoadLibraryA("SETUPAPI.DLL");
    fprintf(out, "%s: %s\n", argv[1], m ? "loaded" : "NOT LOADED");
    if (!m) return 1;
    ci = (P_CI)GetProcAddress(ole, "CoInitialize"); cci = (P_CCI)GetProcAddress(ole, "CoCreateInstance");
    if (ci) ci(NULL);
    rcc = own ? (P_RCC)GetProcAddress(m, "RexCoCreateInstance") : NULL;        /* REX's class, whatever the system has registered */
    hr = rcc ? rcc(&CLS, &i93, &cfg) : cci ? cci(&CLS, NULL, 1, &i93, &cfg) : E_FAIL;
    res("CoCreateInstance(CNetCfg)", hr, hr == S_OK && cfg);
    if (hr != S_OK) return 1;
    hr = ((M2)V(cfg, 0))(cfg, &i9f, &lock); res("INetCfgLock", hr, hr == S_OK && lock);
    if (strcmp(argv[2], "list")) {
        hr = ((MLOCK)V(lock, 3))(lock, 5000, L"NETCFG", &who); res("AcquireWriteLock", hr, hr == S_OK);
        who = NULL; hr = ((M1)V(lock, 5))(lock, &who); res("IsWriteLocked", hr, hr == S_OK && who && !lstrcmpW(who, L"NETCFG"));
    }
    hr = ((M1)V(cfg, 3))(cfg, NULL); res("Initialize", hr, hr == S_OK);
    hr = ((M1)V(cfg, 3))(cfg, NULL); res("Initialize again", hr, hr == (HRESULT)0x8004A020L);
    if (!strcmp(argv[2], "list")) list(cfg);
    else if (!strcmp(argv[2], "install") && argc >= 6) {
        typedef BOOL (WINAPI *P_OEM)(LPCWSTR, LPCWSTR, DWORD, DWORD, LPWSTR, DWORD, DWORD *, LPWSTR *);
        P_OEM cp = (P_OEM)GetProcAddress(own ? m : sa, "SetupCopyOEMInfW"); WCHAR loc[MAX_PATH]; int k, n = 0; char a[MAX_PATH]; BOOL r;
        MultiByteToWideChar(CP_ACP, 0, argv[3], -1, inf, MAX_PATH); MultiByteToWideChar(CP_ACP, 0, argv[4], -1, name, 200);
        lstrcpyW(loc, inf); for (k = 0; loc[k]; k++) if (loc[k] == '\\') n = k; loc[n] = 0;
        d[0] = 0; r = cp ? cp(inf, loc, 1, 0, d, MAX_PATH, NULL, NULL) : FALSE;
        WideCharToMultiByte(CP_ACP, 0, d, -1, a, MAX_PATH, NULL, NULL);
        res("SetupCopyOEMInf", (HRESULT)(r ? 0 : GetLastError()), r != 0); fprintf(out, "       %s\n", a);
        g = cls(0x74); hr = ((M3)V(cfg, 9))(cfg, &g, &i9d, &su); res("QueryNetCfgClass(NetService)", hr, hr == S_OK && su);
        if (su) {
            hr = ((MINST)V(su, 4))(su, L"no_such_component", NULL, 0, 0, NULL, NULL, &c); res("Install(unknown) is refused", hr, FAILED(hr) && !c);
            hr = ((MINST)V(su, 4))(su, name, NULL, 1, 0, NULL, NULL, &c); res("Install", hr, SUCCEEDED(hr) && c);
            if (c) { show(c); ((M0)V(c, 2))(c); }
            hr = ((M0)V(cfg, 5))(cfg); res("Apply", hr, SUCCEEDED(hr));
            c = NULL; hr = ((M2)V(cfg, 8))(cfg, name, &c); res("FindComponent", hr, hr == S_OK && c);
            if (c) ((M0)V(c, 2))(c);
            ((M0)V(su, 2))(su);
        }
    } else if (!strcmp(argv[2], "remove")) {
        MultiByteToWideChar(CP_ACP, 0, argv[3], -1, name, 200);
        hr = ((M2)V(cfg, 8))(cfg, name, &c); res("FindComponent", hr, hr == S_OK && c);
        if (c) {
            ((M1)V(c, 10))(c, &g); hr = ((M3)V(cfg, 9))(cfg, &g, &i9d, &su); res("QueryNetCfgClass", hr, hr == S_OK && su);
            hr = ((M3)V(su, 5))(su, c, NULL, NULL); res("DeInstall", hr, SUCCEEDED(hr));
            ((M0)V(c, 2))(c); ((M0)V(su, 2))(su); ((M0)V(cfg, 5))(cfg);
            c = NULL; hr = ((M2)V(cfg, 8))(cfg, name, &c); res("FindComponent after it", hr, hr == S_FALSE && !c);
        }
    }
    hr = ((M0)V(cfg, 4))(cfg); res("Uninitialize", hr, hr == S_OK);
    if (strcmp(argv[2], "list")) { hr = ((M0)V(lock, 4))(lock); res("ReleaseWriteLock", hr, hr == S_OK); }
    ((M0)V(lock, 2))(lock); ((M0)V(cfg, 2))(cfg);
    fprintf(out, "%d failed\n", bad);
    fclose(out);
    return bad ? 1 : 0;
}
