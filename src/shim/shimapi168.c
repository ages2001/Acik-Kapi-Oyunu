/*
 * shimapi168.c - RetroExtender shim, batch 168: the network configuration
 *                (INetCfg) of Windows 2000
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Setup programs of network components - Virtual PC's network driver, packet
 * filters, VPN clients, virtual machines - install them through the COM class
 * CLSID_CNetCfg: SetupCopyOEMInf puts the INF into %windir%\inf, then
 * INetCfgClassSetup::Install finds the component's name in one of the INFs
 * there and installs it.  Windows NT before 2000 and Windows 95 - ME have no
 * such class.
 *
 * What this one does with a component:
 *   its key          HKLM\SYSTEM\CurrentControlSet\Control\Network\{class}\
 *                    {instance} with ComponentId, Description, InfPath,
 *                    InfSection, Characteristics, as Windows writes them
 *   its section      files, registry entries (HKR is that key) and the
 *                    services of <section>.Services, by SETUPAPI (RXSETUP.DLL
 *                    where the system has none) - the driver is prepared for
 *                    this system by CreateService as every other one
 *   its removal      <section>.Remove and <section>.Remove.Services, the key
 * What it does not do, because the older systems have no Plug and Play and no
 * binding engine: the component's notify object (Ndi\ClsID) is not called,
 * and nothing is bound to an adapter.  Whether the driver then starts is the
 * driver's own answer to StartService; it is not started here, as Windows
 * does not start it either.
 *
 * Found besides: the system's own adapters (NetworkCards), protocols and
 * services under the names of Windows 2000 (ms_tcpip, ms_server ...), so that
 * a program that asks "is TCP/IP installed" gets the answer.
 *
 * SetupCopyOEMInfA/W: where an INF came from is written down
 * (HKLM\SOFTWARE\RetroExtender\OemInf) - the files it names are taken from
 * there later; Windows keeps that in its own .PNF file.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"

#ifndef REXAPI
#define REXAPI
#endif
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
FARPROC rexsh_ros(int i, const char *name);                 /* SETUPAPI's: the system's or RXSETUP.DLL's (shimapi113.c) */
LPVOID WINAPI rex_CoTaskMemAlloc(SIZE_T n);
HRESULT WINAPI rex_CoCreateGuid(GUID *g);
HRESULT WINAPI rex_CLSIDFromString(LPCWSTR s, GUID *g);
LONG WINAPI rex_RegDeleteTreeW(HKEY key, LPCWSTR sub);

#define E168_ALREADY  ((HRESULT)0x8004A020L)                /* NETCFG_E_ALREADY_INITIALIZED */
#define E168_NOINIT   ((HRESULT)0x8004A021L)                /* NETCFG_E_NOT_INITIALIZED */
#define E168_NOLOCK   ((HRESULT)0x8004A024L)                /* NETCFG_E_NO_WRITE_LOCK */
#define HR168(e)      ((HRESULT)((e) ? (((e) & 0xFFFF) | 0x80070000UL) : 0x8000FFFFUL))
#define NET168        L"SYSTEM\\CurrentControlSet\\Control\\Network"
#define SVC168        L"SYSTEM\\CurrentControlSet\\Services"
#define CARDS168      L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\NetworkCards"
#define OEM168        L"SOFTWARE\\RetroExtender\\OemInf"

static const GUID CLSID168 = { 0x5b035261, 0x40f9, 0x11d1, { 0xaa, 0xec, 0x00, 0x80, 0x5f, 0xc1, 0x27, 0x0e } };
/* the interfaces: C0E8AE9x-306E-11D1-AACF-00805FC1270E, told apart by the last byte of the first part */
static const GUID IID168 = { 0xc0e8ae00, 0x306e, 0x11d1, { 0xaa, 0xcf, 0x00, 0x80, 0x5f, 0xc1, 0x27, 0x0e } };
static const GUID IUNK168 = { 0, 0, 0, { 0xc0, 0, 0, 0, 0, 0, 0, 0x46 } };
/* the classes of components: 4D36E97x-E325-11CE-BFC1-08002BE10318 */
static const GUID CNET168 = { 0x4d36e972, 0xe325, 0x11ce, { 0xbf, 0xc1, 0x08, 0x00, 0x2b, 0xe1, 0x03, 0x18 } };
#define CL_NET 0x72
#define CL_CLIENT 0x73
#define CL_SERVICE 0x74
#define CL_TRANS 0x75

static int iid168(const GUID *g)                            /* 0: IUnknown, 0x90 ...: INetCfg's, -1: another */
{
    GUID a;
    if (!g) return -1;
    if (!memcmp(g, &IUNK168, sizeof *g)) return 0;
    a = *g; a.Data1 &= 0xFFFFFF00UL;
    return memcmp(&a, &IID168, sizeof a) ? -1 : (int)(g->Data1 & 0xFF);
}
static int class168(const GUID *g)
{
    GUID a;
    if (!g) return 0;
    a = *g; a.Data1 = CNET168.Data1;
    return memcmp(&a, &CNET168, sizeof a) ? -1 : (int)(g->Data1 & 0xFF);
}
static void *al168(SIZE_T n) { return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n); }
static void fr168(void *p) { if (p) HeapFree(GetProcessHeap(), 0, p); }
static void cp168(WCHAR *d, const WCHAR *s, int cap) { int i; for (i = 0; s && s[i] && i < cap - 1; i++) d[i] = s[i]; d[i] = 0; }
static void ct168(WCHAR *d, const WCHAR *s, int cap) { int n = lstrlenW(d); if (n < cap) cp168(d + n, s, cap - n); }
static int eq168(const WCHAR *a, const WCHAR *b)
{
    for (;; a++, b++) {
        WCHAR x = *a, y = *b;
        if (x >= 'A' && x <= 'Z') x += 32;
        if (y >= 'A' && y <= 'Z') y += 32;
        if (x != y) return 0;
        if (!x) return 1;
    }
}
static HRESULT str168(LPWSTR *o, const WCHAR *s)
{
    int n = (lstrlenW(s) + 1) * (int)sizeof(WCHAR);
    if (!o) return E_POINTER;
    *o = (LPWSTR)rex_CoTaskMemAlloc((SIZE_T)n);
    if (!*o) return E_OUTOFMEMORY;
    memcpy(*o, s, (size_t)n);
    return S_OK;
}
static void gs168(const GUID *g, WCHAR *o)                  /* {xxxxxxxx-...}, 39 characters */
{
    static const char hex[] = "0123456789ABCDEF"; const BYTE *b = (const BYTE *)g; int i, k = 0;
    static const signed char at[] = { 3, 2, 1, 0, -1, 5, 4, -1, 7, 6, -1, 8, 9, -1, 10, 11, 12, 13, 14, 15 };
    o[k++] = '{';
    for (i = 0; i < (int)sizeof at; i++) if (at[i] < 0) o[k++] = '-'; else { o[k++] = (WCHAR)hex[b[at[i]] >> 4]; o[k++] = (WCHAR)hex[b[at[i]] & 15]; }
    o[k++] = '}'; o[k] = 0;
}
static void tr168(const char *what, const WCHAR *w, DWORD a, DWORD b)
{ char s[200]; DWORD e = GetLastError(); s[0] = 0; WideCharToMultiByte(CP_ACP, 0, w, -1, s, sizeof s, NULL, NULL); s[sizeof s - 1] = 0; rexsh_trace(what, s, a, b); SetLastError(e); }

/* ---- registry ---- */
static LONG rs168(HKEY k, const WCHAR *n, WCHAR *o, int cap)
{
    DWORD ty = 0, cb = (DWORD)(cap - 2) * sizeof(WCHAR); LONG r;
    memset(o, 0, (size_t)cap * sizeof(WCHAR));
    r = RegQueryValueExW(k, n, NULL, &ty, (BYTE *)o, &cb);
    if (r != ERROR_SUCCESS) o[0] = 0;
    return r;
}
static LONG ws168(HKEY k, const WCHAR *n, const WCHAR *v) { return RegSetValueExW(k, n, 0, REG_SZ, (const BYTE *)v, (DWORD)(lstrlenW(v) + 1) * sizeof(WCHAR)); }

/* ---- SETUPAPI ---- */
typedef struct { PVOID a, b; UINT c, d; } ICX168;           /* INFCONTEXT */
typedef HANDLE (WINAPI *P_OPEN)(LPCWSTR, LPCWSTR, DWORD, UINT *);
typedef void (WINAPI *P_CLOSE)(HANDLE);
typedef BOOL (WINAPI *P_FIRST)(HANDLE, LPCWSTR, LPCWSTR, ICX168 *);
typedef BOOL (WINAPI *P_NEXT)(ICX168 *, ICX168 *);
typedef BOOL (WINAPI *P_FIELD)(ICX168 *, DWORD, LPWSTR, DWORD, DWORD *);
typedef BOOL (WINAPI *P_INT)(ICX168 *, DWORD, INT *);
typedef BOOL (WINAPI *P_ACT)(HANDLE, LPCWSTR, LPWSTR, DWORD, DWORD *, LPWSTR *);
typedef BOOL (WINAPI *P_INST)(HWND, HANDLE, LPCWSTR, UINT, HKEY, LPCWSTR, UINT, PVOID, PVOID, HANDLE, PVOID);
typedef BOOL (WINAPI *P_SVC)(HANDLE, LPCWSTR, DWORD);
typedef PVOID (WINAPI *P_CTX)(HWND, HWND, UINT, DWORD, PVOID);
typedef void (WINAPI *P_TERM)(PVOID);
typedef BOOL (WINAPI *P_OEMW)(LPCWSTR, LPCWSTR, DWORD, DWORD, LPWSTR, DWORD, DWORD *, LPWSTR *);
typedef BOOL (WINAPI *P_OEMA)(LPCSTR, LPCSTR, DWORD, DWORD, LPSTR, DWORD, DWORD *, LPSTR *);
typedef struct { P_OPEN open; P_CLOSE close; P_FIRST first; P_NEXT next; P_FIELD field; P_INT num; P_ACT act; P_INST inst; P_SVC svc; P_CTX ctx; P_TERM term; PVOID cb; } SA168;
static SA168 *sa168(void)
{
    static SA168 s; static int st;
    if (!st) {
        s.open = (P_OPEN)rexsh_ros(-1, "SetupOpenInfFileW"); s.close = (P_CLOSE)rexsh_ros(-1, "SetupCloseInfFile");
        s.first = (P_FIRST)rexsh_ros(-1, "SetupFindFirstLineW"); s.next = (P_NEXT)rexsh_ros(-1, "SetupFindNextLine");
        s.field = (P_FIELD)rexsh_ros(-1, "SetupGetStringFieldW"); s.num = (P_INT)rexsh_ros(-1, "SetupGetIntField");
        s.act = (P_ACT)rexsh_ros(-1, "SetupDiGetActualSectionToInstallW"); s.inst = (P_INST)rexsh_ros(-1, "SetupInstallFromInfSectionW");
        s.svc = (P_SVC)rexsh_ros(-1, "SetupInstallServicesFromInfSectionW"); s.ctx = (P_CTX)rexsh_ros(-1, "SetupInitDefaultQueueCallbackEx");
        s.term = (P_TERM)rexsh_ros(-1, "SetupTermDefaultQueueCallback"); s.cb = (PVOID)rexsh_ros(-1, "SetupDefaultQueueCallbackW");
        st = s.open && s.close && s.first && s.next && s.field && s.num && s.inst && s.svc ? 1 : 2;
    }
    if (st == 1) return &s;
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return NULL;
}

/* ---- SetupCopyOEMInf: where the INF came from ---- */
static void origin168(const WCHAR *dest, const WCHAR *src, const WCHAR *loc, DWORD mt)
{
    WCHAR d[MAX_PATH]; const WCHAR *b = dest; int i, k = -1; HKEY h; DWORD disp, e = GetLastError();
    for (i = 0; dest[i]; i++) if (dest[i] == '\\' || dest[i] == '/') b = dest + i + 1;
    if (mt == 1 /* SPOST_PATH */ && loc && loc[0]) cp168(d, loc, MAX_PATH);
    else { cp168(d, src, MAX_PATH); for (i = 0; d[i]; i++) if (d[i] == '\\' || d[i] == '/') k = i; d[k < 0 ? 0 : k] = 0; }
    if (d[0] && b[0] && RegCreateKeyExW(HKEY_LOCAL_MACHINE, OEM168, 0, NULL, 0, KEY_WRITE, NULL, &h, &disp) == ERROR_SUCCESS) { ws168(h, b, d); RegCloseKey(h); }
    SetLastError(e);
}
REXAPI BOOL WINAPI rex_SetupCopyOEMInfW(LPCWSTR src, LPCWSTR loc, DWORD mt, DWORD style, LPWSTR dest, DWORD n, DWORD *req, LPWSTR *comp)
{
    P_OEMW f = (P_OEMW)rexsh_ros(-1, "SetupCopyOEMInfW"); WCHAR d[MAX_PATH]; DWORD rq = 0, e; BOOL r;
    if (!f) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
    d[0] = 0;
    r = f(src, loc, mt, style, d, MAX_PATH, &rq, NULL);
    e = GetLastError();
    if (src && d[0] && (r || e == ERROR_FILE_EXISTS)) origin168(d, src, loc, mt);
    if (req) *req = (DWORD)lstrlenW(d) + 1;
    if (dest && d[0] && (r || e == ERROR_FILE_EXISTS)) {
        if (n < (DWORD)lstrlenW(d) + 1) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
        lstrcpyW(dest, d);
        if (comp) { WCHAR *p; for (*comp = p = dest; *p; p++) if (*p == '\\') *comp = p + 1; }
    }
    tr168(r ? "SetupCopyOEMInf" : "SetupCopyOEMInf failed", r ? d : src ? src : L"", mt, e);
    SetLastError(e);
    return r;
}
REXAPI BOOL WINAPI rex_SetupCopyOEMInfA(LPCSTR src, LPCSTR loc, DWORD mt, DWORD style, LPSTR dest, DWORD n, DWORD *req, LPSTR *comp)
{
    WCHAR s[MAX_PATH], l[MAX_PATH], d[MAX_PATH]; char a[MAX_PATH * 2]; BOOL r; DWORD e;
    s[0] = l[0] = d[0] = 0; a[0] = 0;
    if (src) MultiByteToWideChar(CP_ACP, 0, src, -1, s, MAX_PATH);
    if (loc) MultiByteToWideChar(CP_ACP, 0, loc, -1, l, MAX_PATH);
    s[MAX_PATH - 1] = l[MAX_PATH - 1] = 0;
    r = rex_SetupCopyOEMInfW(src ? s : NULL, loc ? l : NULL, mt, style, d, MAX_PATH, NULL, NULL);
    e = GetLastError();
    WideCharToMultiByte(CP_ACP, 0, d, -1, a, sizeof a, NULL, NULL);
    if (req) *req = (DWORD)lstrlenA(a) + 1;
    if (dest && a[0]) {
        if (n < (DWORD)lstrlenA(a) + 1) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
        lstrcpyA(dest, a);
        if (comp) { char *p; for (*comp = p = dest; *p; p++) if (*p == '\\') *comp = p + 1; }
    }
    SetLastError(e);
    return r;
}
/* CMP_WaitNoPendingInstallEvents: no Plug and Play, so no installation of a device goes on */
REXAPI DWORD WINAPI rex_CMP_WaitNoPendingInstallEvents(DWORD ms)
{
    typedef DWORD (WINAPI *P)(DWORD); P f = (P)rexsh_ros(-1, "CMP_WaitNoPendingInstallEvents");
    return (GetVersion() & 0x80000000UL) == 0 && LOBYTE(LOWORD(GetVersion())) >= 5 && f ? f(ms) : WAIT_OBJECT_0;
}

/* ---- a component ---- */
typedef struct {
    const void *const *v, *const *bind;                     /* INetCfgComponent, INetCfgComponentBindings */
    LONG ref; GUID cls, inst; DWORD chr;
    int built;                                              /* one of the system's own */
    WCHAR id[128], name[200], help[256], svc[100], inf[MAX_PATH], sect[128];
} CMP168;
extern const void *const V168C[], *const V168B[];
#define NEWCMP() ((CMP168 *)al168(sizeof(CMP168)))
static CMP168 *cmp168(const GUID *cls)
{ CMP168 *c = NEWCMP(); if (c) { c->v = V168C; c->bind = V168B; c->ref = 1; c->cls = *cls; } return c; }
#define OF_BIND(p) ((CMP168 *)((BYTE *)(p) - offsetof168(CMP168, bind)))
#define offsetof168(t, m) ((size_t)&((t *)0)->m)

static HRESULT WINAPI c_qi(CMP168 *c, const GUID *iid, void **o)
{
    int k = iid168(iid);
    if (!o) return E_POINTER;
    *o = k == 0 || k == 0x99 ? (void *)c : k == 0x9E ? (void *)&c->bind : NULL;
    if (!*o) return E_NOINTERFACE;
    InterlockedIncrement(&c->ref);
    return S_OK;
}
static ULONG WINAPI c_add(CMP168 *c) { return (ULONG)InterlockedIncrement(&c->ref); }
static ULONG WINAPI c_rel(CMP168 *c) { LONG r = InterlockedDecrement(&c->ref); if (!r) fr168(c); return (ULONG)r; }
static HRESULT WINAPI c_name(CMP168 *c, LPWSTR *o) { return str168(o, c->name); }
static HRESULT WINAPI c_setname(CMP168 *c, LPCWSTR n) { (void)c; (void)n; return E_NOTIMPL; }
static HRESULT WINAPI c_help(CMP168 *c, LPWSTR *o) { return str168(o, c->help); }
static HRESULT WINAPI c_id(CMP168 *c, LPWSTR *o) { return str168(o, c->id); }
static HRESULT WINAPI c_chr(CMP168 *c, DWORD *o) { if (!o) return E_POINTER; *o = c->chr; return S_OK; }
static HRESULT WINAPI c_inst(CMP168 *c, GUID *o) { if (!o) return E_POINTER; *o = c->inst; return S_OK; }
static HRESULT WINAPI c_node(CMP168 *c, LPWSTR *o) { (void)c; if (o) *o = NULL; return E_NOTIMPL; }        /* no Plug and Play, no device node */
static HRESULT WINAPI c_cls(CMP168 *c, GUID *o) { if (!o) return E_POINTER; *o = c->cls; return S_OK; }
static HRESULT WINAPI c_bindname(CMP168 *c, LPWSTR *o) { return str168(o, c->svc); }
static HRESULT WINAPI c_status(CMP168 *c, ULONG *o) { if (!o) return E_POINTER; *o = 0; return class168(&c->cls) == CL_NET ? S_OK : E_NOTIMPL; }
static HRESULT WINAPI c_params(CMP168 *c, HKEY *o)
{
    WCHAR k[MAX_PATH]; DWORD disp; LONG r;
    if (!o) return E_POINTER;
    *o = NULL;
    if (!c->svc[0]) return HR168(ERROR_FILE_NOT_FOUND);
    cp168(k, SVC168 L"\\", MAX_PATH); ct168(k, c->svc, MAX_PATH); ct168(k, L"\\Parameters", MAX_PATH);
    r = RegCreateKeyExW(HKEY_LOCAL_MACHINE, k, 0, NULL, 0, KEY_READ | KEY_WRITE, NULL, o, &disp);
    return r == ERROR_SUCCESS ? S_OK : HR168((DWORD)r);
}
static HRESULT WINAPI c_ui(CMP168 *c, HWND w, DWORD fl, void *ctx) { (void)c; (void)w; (void)fl; (void)ctx; return S_FALSE; }   /* no property pages */
const void *const V168C[] = { c_qi, c_add, c_rel, c_name, c_setname, c_help, c_id, c_chr, c_inst, c_node, c_cls, c_bindname, c_status, c_params, c_ui };

/* ---- lists (IEnumNetCfgComponent, IEnumNetCfgBindingPath) ---- */
typedef struct { const void *const *v; LONG ref; int kind, n, pos; CMP168 *c[1]; } ENU168;
extern const void *const V168E[];
static ENU168 *enu168(int kind, CMP168 **c, int n)          /* (takes the references) */
{
    ENU168 *e = (ENU168 *)al168(sizeof *e + (size_t)n * sizeof c[0]); int i;
    if (!e) { for (i = 0; i < n; i++) c_rel(c[i]); return NULL; }
    e->v = V168E; e->ref = 1; e->kind = kind; e->n = n;
    for (i = 0; i < n; i++) e->c[i] = c[i];
    return e;
}
static HRESULT WINAPI e_qi(ENU168 *e, const GUID *iid, void **o)
{
    int k = iid168(iid);
    if (!o) return E_POINTER;
    *o = k == 0 || k == e->kind ? (void *)e : NULL;
    if (!*o) return E_NOINTERFACE;
    InterlockedIncrement(&e->ref);
    return S_OK;
}
static ULONG WINAPI e_add(ENU168 *e) { return (ULONG)InterlockedIncrement(&e->ref); }
static ULONG WINAPI e_rel(ENU168 *e) { LONG r = InterlockedDecrement(&e->ref); int i; if (!r) { for (i = 0; i < e->n; i++) c_rel(e->c[i]); fr168(e); } return (ULONG)r; }
static HRESULT WINAPI e_next(ENU168 *e, ULONG n, void **o, ULONG *got)
{
    ULONG k = 0;
    if (!o || (n > 1 && !got)) return E_POINTER;
    while (k < n && e->pos < e->n) { c_add(e->c[e->pos]); o[k++] = e->c[e->pos++]; }
    if (got) *got = k;
    if (k < n) o[k] = NULL;
    return k == n ? S_OK : S_FALSE;
}
static HRESULT WINAPI e_skip(ENU168 *e, ULONG n) { ULONG l = (ULONG)(e->n - e->pos); e->pos += (int)(n < l ? n : l); return n <= l ? S_OK : S_FALSE; }
static HRESULT WINAPI e_reset(ENU168 *e) { e->pos = 0; return S_OK; }
static HRESULT WINAPI e_clone(ENU168 *e, void **o)
{
    ENU168 *f; int i;
    if (!o) return E_POINTER;
    for (i = 0; i < e->n; i++) c_add(e->c[i]);
    f = enu168(e->kind, e->c, e->n); *o = f;
    if (!f) return E_OUTOFMEMORY;
    f->pos = e->pos;
    return S_OK;
}
const void *const V168E[] = { e_qi, e_add, e_rel, e_next, e_skip, e_reset, e_clone };

/* ---- bindings: none are made here; the system's own can be asked for ---- */
static HRESULT WINAPI b_qi(void *p, const GUID *iid, void **o) { return c_qi(OF_BIND(p), iid, o); }
static ULONG WINAPI b_add(void *p) { return c_add(OF_BIND(p)); }
static ULONG WINAPI b_rel(void *p) { return c_rel(OF_BIND(p)); }
static HRESULT WINAPI b_bind(void *p, CMP168 *c) { (void)p; (void)c; return E_NOTIMPL; }
static HRESULT WINAPI b_iface(void *p, DWORD fl, LPCWSTR n) { (void)p; (void)fl; (void)n; return S_FALSE; }
static HRESULT WINAPI b_bound(void *p, CMP168 *o)
{
    CMP168 *c = OF_BIND(p); WCHAR k[MAX_PATH], m[1024], *q; HKEY h; HRESULT hr = S_FALSE;
    if (!o) return E_POINTER;
    cp168(k, SVC168 L"\\", MAX_PATH); ct168(k, c->svc, MAX_PATH); ct168(k, L"\\Linkage", MAX_PATH);
    if (!c->svc[0] || !o->svc[0] || RegOpenKeyExW(HKEY_LOCAL_MACHINE, k, 0, KEY_READ, &h) != ERROR_SUCCESS) return S_FALSE;
    if (rs168(h, L"Bind", m, 1024) == ERROR_SUCCESS)
        for (q = m; *q; q += lstrlenW(q) + 1) { WCHAR *b = q, *r; for (r = q; *r; r++) if (*r == '\\') b = r + 1; if (eq168(b, o->svc)) hr = S_OK; }
    RegCloseKey(h);
    return hr;
}
static HRESULT WINAPI b_paths(void *p, DWORD fl, void **o)
{ (void)p; (void)fl; if (!o) return E_POINTER; *o = enu168(0x91, NULL, 0); return *o ? S_OK : E_OUTOFMEMORY; }
static HRESULT WINAPI b_move(void *p, void *a, void *b) { (void)p; (void)a; (void)b; return E_NOTIMPL; }
const void *const V168B[] = { b_qi, b_add, b_rel, b_bind, b_bind, b_iface, b_bound, b_bound /* IsBindableTo: what is bound */, b_paths, b_move, b_move };

/* ---- what is installed ---- */
static void byname168(const WCHAR *n, GUID *g)              /* the system's own parts have no GUID: always the same one from the name */
{
    DWORD h[4]; int i, k;
    for (k = 0; k < 4; k++) { h[k] = 2166136261UL + (DWORD)k * 0x9E3779B9UL; for (i = 0; n[i]; i++) { WCHAR c = n[i]; if (c >= 'A' && c <= 'Z') c += 32; h[k] = (h[k] ^ c) * 16777619UL; } }
    memcpy(g, h, 16);
    g->Data3 = (WORD)((g->Data3 & 0x0FFF) | 0x8000);        /* version 8: "made by an own rule" */
    g->Data4[0] = (BYTE)((g->Data4[0] & 0x3F) | 0x80);
}
static int hassvc168(const WCHAR *n)
{
    WCHAR k[MAX_PATH]; HKEY h;
    cp168(k, SVC168 L"\\", MAX_PATH); ct168(k, n, MAX_PATH);
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, k, 0, KEY_READ, &h) != ERROR_SUCCESS) return 0;
    RegCloseKey(h);
    return 1;
}
static const struct { int cls; const WCHAR *id, *svc, *name; DWORD chr; } OWN168[] = {
    { CL_TRANS, L"ms_tcpip", L"Tcpip", L"Internet Protocol (TCP/IP)", 0xA0 },
    { CL_TRANS, L"ms_netbeui", L"Nbf", L"NetBEUI Protocol", 0x80 },
    { CL_TRANS, L"ms_nwipx", L"NwlnkIpx", L"NWLink IPX/SPX/NetBIOS Compatible Transport Protocol", 0x80 },
    { CL_CLIENT, L"ms_msclient", L"LanmanWorkstation", L"Client for Microsoft Networks", 0x80 },
    { CL_SERVICE, L"ms_server", L"LanmanServer", L"File and Printer Sharing for Microsoft Networks", 0x80 },
};
#define MAX168 96
static int list168(const GUID *cls, CMP168 **o)             /* cls NULL: all */
{
    int want = class168(cls), n = 0, i, k; HKEY h, s, t; WCHAR nm[80], ks[MAX_PATH]; DWORD cb; CMP168 *c; GUID g; FILETIME ft;
    /* what INFs installed */
    for (k = CL_NET; k <= CL_TRANS; k++) {
        if (want && want != k) continue;
        g = CNET168; g.Data1 = (g.Data1 & 0xFFFFFF00UL) | (DWORD)k;
        cp168(ks, NET168 L"\\", MAX_PATH); gs168(&g, ks + lstrlenW(ks));
        if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, ks, 0, KEY_READ, &h) != ERROR_SUCCESS) continue;
        for (i = 0; n < MAX168; i++) {
            cb = 80;
            if (RegEnumKeyExW(h, (DWORD)i, nm, &cb, NULL, NULL, NULL, &ft) != ERROR_SUCCESS) break;
            if (nm[0] != '{' || RegOpenKeyExW(h, nm, 0, KEY_READ, &s) != ERROR_SUCCESS) continue;
            c = cmp168(&g);
            if (c) {
                rs168(s, L"ComponentId", c->id, 128); rs168(s, L"Description", c->name, 200); rs168(s, L"InfPath", c->inf, MAX_PATH); rs168(s, L"InfSection", c->sect, 128);
                cb = 4; RegQueryValueExW(s, L"Characteristics", NULL, NULL, (BYTE *)&c->chr, &cb);
                rex_CLSIDFromString(nm, &c->inst);
                if (RegOpenKeyExW(s, L"Ndi", 0, KEY_READ, &t) == ERROR_SUCCESS) { rs168(t, L"Service", c->svc, 100); rs168(t, L"HelpText", c->help, 256); RegCloseKey(t); }
                if (c->id[0]) o[n++] = c; else c_rel(c);
            }
            RegCloseKey(s);
        }
        RegCloseKey(h);
    }
    /* the system's own (Windows NT before 2000) */
    for (i = 0; i < (int)(sizeof OWN168 / sizeof OWN168[0]) && n < MAX168; i++) {
        if ((want && want != OWN168[i].cls) || !hassvc168(OWN168[i].svc)) continue;
        g = CNET168; g.Data1 = (g.Data1 & 0xFFFFFF00UL) | (DWORD)OWN168[i].cls;
        c = cmp168(&g); if (!c) break;
        cp168(c->id, OWN168[i].id, 128); cp168(c->svc, OWN168[i].svc, 100); cp168(c->name, OWN168[i].name, 200); c->chr = OWN168[i].chr; c->built = 1; byname168(c->svc, &c->inst);
        o[n++] = c;
    }
    if ((!want || want == CL_NET) && RegOpenKeyExW(HKEY_LOCAL_MACHINE, CARDS168, 0, KEY_READ, &h) == ERROR_SUCCESS) {
        for (i = 0; n < MAX168; i++) {
            cb = 80;
            if (RegEnumKeyExW(h, (DWORD)i, nm, &cb, NULL, NULL, NULL, &ft) != ERROR_SUCCESS) break;
            if (RegOpenKeyExW(h, nm, 0, KEY_READ, &s) != ERROR_SUCCESS) continue;
            g = CNET168; c = cmp168(&g);
            if (c) {
                rs168(s, L"ServiceName", c->svc, 100); rs168(s, L"ProductName", c->id, 128);
                if (rs168(s, L"Title", c->name, 200) != ERROR_SUCCESS) rs168(s, L"Description", c->name, 200);
                if (!c->id[0]) cp168(c->id, c->svc, 128);
                c->chr = 0x84 /* NCF_PHYSICAL | NCF_HAS_UI */; c->built = 1; byname168(c->svc, &c->inst);
                if (c->svc[0]) o[n++] = c; else c_rel(c);
            }
            RegCloseKey(s);
        }
        RegCloseKey(h);
    }
    return n;
}
static HRESULT find168(const GUID *cls, LPCWSTR id, CMP168 **o)
{
    CMP168 *c[MAX168]; int n, i; HRESULT hr = S_FALSE;
    if (o) *o = NULL;
    if (!id) return E_POINTER;
    n = list168(cls, c);
    for (i = 0; i < n; i++) {
        if (hr == S_FALSE && eq168(c[i]->id, id)) { hr = S_OK; if (o) { *o = c[i]; continue; } }
        c_rel(c[i]);
    }
    return hr;
}

/* ---- INetCfg, INetCfgLock ---- */
typedef struct { const void *const *v, *const *lock; LONG ref; int init; HANDLE mx; } CFG168;
extern const void *const V168N[], *const V168L[];
#define OF_LOCK(p) ((CFG168 *)((BYTE *)(p) - offsetof168(CFG168, lock)))
static HRESULT cls168(CFG168 *t, const GUID *g, int k, void **o);

static HRESULT WINAPI n_qi(CFG168 *t, const GUID *iid, void **o)
{
    int k = iid168(iid);
    if (!o) return E_POINTER;
    *o = k == 0 || k == 0x93 ? (void *)t : k == 0x9F ? (void *)&t->lock : NULL;
    if (!*o) return E_NOINTERFACE;
    InterlockedIncrement(&t->ref);
    return S_OK;
}
static ULONG WINAPI n_add(CFG168 *t) { return (ULONG)InterlockedIncrement(&t->ref); }
static ULONG WINAPI n_rel(CFG168 *t)
{
    LONG r = InterlockedDecrement(&t->ref);
    if (!r) { if (t->mx) { ReleaseMutex(t->mx); CloseHandle(t->mx); } fr168(t); }
    return (ULONG)r;
}
static HRESULT WINAPI n_init(CFG168 *t, void *r) { (void)r; if (t->init) return E168_ALREADY; t->init = 1; return S_OK; }
static HRESULT WINAPI n_uninit(CFG168 *t) { if (!t->init) return E168_NOINIT; t->init = 0; return S_OK; }
static HRESULT WINAPI n_apply(CFG168 *t) { return !t->init ? E168_NOINIT : !t->mx ? E168_NOLOCK : S_OK; }                    /* everything is done at once */
static HRESULT WINAPI n_cancel(CFG168 *t) { return t->init ? S_OK : E168_NOINIT; }
static HRESULT WINAPI n_enum(CFG168 *t, const GUID *cls, void **o)
{
    CMP168 *c[MAX168]; int n;
    if (!o) return E_POINTER;
    *o = NULL;
    if (!t->init) return E168_NOINIT;
    n = list168(cls, c);
    *o = enu168(0x92, c, n);
    return *o ? S_OK : E_OUTOFMEMORY;
}
static HRESULT WINAPI n_find(CFG168 *t, LPCWSTR id, CMP168 **o) { if (o) *o = NULL; return t->init ? find168(NULL, id, o) : E168_NOINIT; }
static HRESULT WINAPI n_class(CFG168 *t, const GUID *g, const GUID *iid, void **o)
{
    if (!o || !g) return E_POINTER;
    *o = NULL;
    return t->init ? cls168(t, g, iid168(iid), o) : E168_NOINIT;
}
const void *const V168N[] = { n_qi, n_add, n_rel, n_init, n_uninit, n_apply, n_cancel, n_enum, n_find, n_class };

/* the write lock: a mutex for all processes, the description of who holds it beside it */
static void who168(const WCHAR *set, LPWSTR *get)
{
    static HANDLE map; WCHAR *p;
    if (!map) map = CreateFileMappingA((HANDLE)-1, NULL, PAGE_READWRITE, 0, 512, "RexNetCfgLockOwner");
    p = map ? (WCHAR *)MapViewOfFile(map, FILE_MAP_WRITE, 0, 0, 0) : NULL;
    if (p && set) cp168(p, set, 200);
    if (get) { *get = NULL; str168(get, p && p[0] ? p : L"another program"); }
    if (p) UnmapViewOfFile(p);
}
static HRESULT WINAPI l_qi(void *p, const GUID *iid, void **o) { return n_qi(OF_LOCK(p), iid, o); }
static ULONG WINAPI l_add(void *p) { return n_add(OF_LOCK(p)); }
static ULONG WINAPI l_rel(void *p) { return n_rel(OF_LOCK(p)); }
static HRESULT WINAPI l_get(void *p, DWORD ms, LPCWSTR who, LPWSTR *holder)
{
    CFG168 *t = OF_LOCK(p); DWORD w; HANDLE m;
    if (holder) *holder = NULL;
    if (t->init) return E168_ALREADY;
    if (t->mx) return S_OK;
    m = CreateMutexA(NULL, FALSE, "RexNetCfgWriteLock");
    if (!m) return HR168(GetLastError());
    w = WaitForSingleObject(m, ms);
    if (w != WAIT_OBJECT_0 && w != WAIT_ABANDONED) { CloseHandle(m); if (holder) who168(NULL, holder); return S_FALSE; }
    t->mx = m; who168(who ? who : L"", NULL);
    return S_OK;
}
static HRESULT WINAPI l_release(void *p)
{
    CFG168 *t = OF_LOCK(p);
    if (t->init) return E168_ALREADY;
    if (!t->mx) return S_FALSE;
    who168(L"", NULL); ReleaseMutex(t->mx); CloseHandle(t->mx); t->mx = NULL;
    return S_OK;
}
static HRESULT WINAPI l_is(void *p, LPWSTR *holder)
{
    CFG168 *t = OF_LOCK(p); HANDLE m; DWORD w;
    if (holder) *holder = NULL;
    if (!t->mx) {
        m = CreateMutexA(NULL, FALSE, "RexNetCfgWriteLock");
        if (!m) return HR168(GetLastError());
        w = WaitForSingleObject(m, 0);
        if (w == WAIT_OBJECT_0 || w == WAIT_ABANDONED) ReleaseMutex(m);
        CloseHandle(m);
        if (w == WAIT_OBJECT_0 || w == WAIT_ABANDONED) return S_FALSE;
    }
    if (holder) who168(NULL, holder);
    return S_OK;
}
const void *const V168L[] = { l_qi, l_add, l_rel, l_get, l_release, l_is };

/* ---- INetCfgClass, INetCfgClassSetup ---- */
typedef struct { const void *const *v, *const *setup; LONG ref; CFG168 *cfg; GUID g; } CLS168;
extern const void *const V168K[], *const V168S[];
#define OF_SETUP(p) ((CLS168 *)((BYTE *)(p) - offsetof168(CLS168, setup)))
static HRESULT WINAPI k_qi(CLS168 *t, const GUID *iid, void **o)
{
    int k = iid168(iid);
    if (!o) return E_POINTER;
    *o = k == 0 || k == 0x97 ? (void *)t : k == 0x9D ? (void *)&t->setup : NULL;
    if (!*o) return E_NOINTERFACE;
    InterlockedIncrement(&t->ref);
    return S_OK;
}
static ULONG WINAPI k_add(CLS168 *t) { return (ULONG)InterlockedIncrement(&t->ref); }
static ULONG WINAPI k_rel(CLS168 *t) { LONG r = InterlockedDecrement(&t->ref); if (!r) { n_rel(t->cfg); fr168(t); } return (ULONG)r; }
static HRESULT WINAPI k_find(CLS168 *t, LPCWSTR id, CMP168 **o) { return find168(&t->g, id, o); }
static HRESULT WINAPI k_enum(CLS168 *t, void **o) { return n_enum(t->cfg, &t->g, o); }
const void *const V168K[] = { k_qi, k_add, k_rel, k_find, k_enum };
static HRESULT cls168(CFG168 *t, const GUID *g, int k, void **o)
{
    CLS168 *c;
    if (class168(g) <= 0) return HR168(ERROR_INVALID_PARAMETER);
    if (k != 0 && k != 0x97 && k != 0x9D) return E_NOINTERFACE;
    c = (CLS168 *)al168(sizeof *c);
    if (!c) return E_OUTOFMEMORY;
    c->v = V168K; c->setup = V168S; c->ref = 1; c->cfg = t; c->g = *g; n_add(t);
    *o = k == 0x9D ? (void *)&c->setup : (void *)c;
    return S_OK;
}

/* the INF of %windir%\inf that has this component: its models are the lines
 * of the sections [Manufacturer] names, "description = section, name, ..." */
static int models168(SA168 *a, HANDLE inf, const WCHAR *models, const WCHAR *id, WCHAR *sect, WCHAR *desc)
{
    ICX168 l; WCHAR f[200]; DWORD k; BOOL ok;
    for (ok = a->first(inf, models, NULL, &l); ok; ok = a->next(&l, &l))
        for (k = 2; a->field(&l, k, f, 200, NULL); k++)
            if (eq168(f, id)) { sect[0] = desc[0] = 0; a->field(&l, 1, sect, 128, NULL); a->field(&l, 0, desc, 200, NULL); return sect[0] != 0; }
    return 0;
}
static int inffor168(SA168 *a, const GUID *cls, const WCHAR *id, WCHAR *path, WCHAR *sect, WCHAR *desc)
{
    static const WCHAR *const deco[] = { L"", L".NTx86", L".NT" };
    WCHAR dir[MAX_PATH], pat[MAX_PATH], g[64], m[128], want[40], ms[160]; WIN32_FIND_DATAW fd; HANDLE f, inf; ICX168 l; int hit = 0, i; BOOL ok; UINT n, k;
    n = GetWindowsDirectoryW(dir, MAX_PATH - 8);
    if (!n || n > MAX_PATH - 8) return 0;
    ct168(dir, L"\\inf\\", MAX_PATH); cp168(pat, dir, MAX_PATH); ct168(pat, L"*.inf", MAX_PATH);
    gs168(cls, want);
    f = FindFirstFileW(pat, &fd);
    if (f == INVALID_HANDLE_VALUE) return 0;
    do {
        cp168(path, dir, MAX_PATH); ct168(path, fd.cFileName, MAX_PATH);
        inf = a->open(path, NULL, 2 /* INF_STYLE_WIN4 */, &k);
        if (inf == INVALID_HANDLE_VALUE) continue;
        g[0] = 0;
        if (a->first(inf, L"Version", L"ClassGUID", &l)) a->field(&l, 1, g, 64, NULL);
        if (eq168(g, want))
            for (ok = a->first(inf, L"Manufacturer", NULL, &l); ok && !hit; ok = a->next(&l, &l)) {
                if (!a->field(&l, 1, m, 128, NULL) && !a->field(&l, 0, m, 128, NULL)) continue;
                for (i = 0; i < 3 && !hit; i++) { cp168(ms, m, 160); ct168(ms, deco[i], 160); hit = models168(a, inf, ms, id, sect, desc); }
            }
        a->close(inf);
    } while (!hit && FindNextFileW(f, &fd));
    FindClose(f);
    return hit;
}
static const WCHAR *base168(const WCHAR *p) { const WCHAR *b = p; for (; *p; p++) if (*p == '\\' || *p == '/') b = p + 1; return b; }
/* one install section and its services; 0 or the error */
static DWORD section168(SA168 *a, HANDLE inf, const WCHAR *sect, HKEY key, const WCHAR *src)
{
    WCHAR s[200]; PVOID cx = a->ctx ? a->ctx(NULL, (HWND)INVALID_HANDLE_VALUE, 0, 0, NULL) : NULL; DWORD e = 0; ICX168 l;
    if (!a->inst(NULL, inf, sect, 0x3E /* files, registry, .INI files */, key, src && src[0] ? src : NULL, 0,
                 cx ? a->cb : NULL, cx, NULL, NULL)) e = GetLastError() ? GetLastError() : ERROR_INSTALL_FAILURE;
    tr168("INetCfg: section", sect, e, 0);
    if (cx && a->term) a->term(cx);
    cp168(s, sect, 200); ct168(s, L".Services", 200);
    if (!e && a->first(inf, s, NULL, &l) && !a->svc(inf, s, 0)) { e = GetLastError() ? GetLastError() : ERROR_INSTALL_FAILURE; tr168("INetCfg: services", s, e, 0); }
    return e;
}
static HRESULT WINAPI s_qi(void *p, const GUID *iid, void **o) { return k_qi(OF_SETUP(p), iid, o); }
static ULONG WINAPI s_add(void *p) { return k_add(OF_SETUP(p)); }
static ULONG WINAPI s_rel(void *p) { return k_rel(OF_SETUP(p)); }
static HRESULT WINAPI s_select(void *p, HWND w, void *obo, void **o) { (void)p; (void)w; (void)obo; if (o) *o = NULL; return E_NOTIMPL; }      /* a dialog of components to choose from */
static HRESULT WINAPI s_install(void *p, LPCWSTR id, void *obo, DWORD fl, DWORD from, LPCWSTR ans, LPCWSTR asec, CMP168 **o)
{
    CLS168 *t = OF_SETUP(p); SA168 *a = sa168(); WCHAR inf[MAX_PATH], sect[128], act[160], desc[200], src[MAX_PATH], ks[MAX_PATH], gs[40]; UINT ln;
    HANDLE h; HKEY k, d; DWORD disp, e, chr = 0; GUID g; ICX168 l; INT v; HRESULT hr; SYSTEMTIME st;
    (void)obo; (void)fl; (void)from; (void)ans; (void)asec;
    if (o) *o = NULL;
    if (!id) return E_POINTER;
    if (!t->cfg->init) return E168_NOINIT;
    if (!t->cfg->mx) return E168_NOLOCK;
    if (find168(&t->g, id, o) == S_OK) return S_OK;         /* it is there */
    if (!a) return HR168(GetLastError());
    if (!inffor168(a, &t->g, id, inf, sect, desc)) { tr168("INetCfg: no INF has the component", id, 0, 0); return HR168(ERROR_FILE_NOT_FOUND); }
    h = a->open(inf, NULL, 2, &ln);
    if (h == INVALID_HANDLE_VALUE) return HR168(GetLastError());
    if (!a->act || !a->act(h, sect, act, 160, NULL, NULL)) cp168(act, sect, 160);
    if (a->first(h, act, L"Characteristics", &l) && a->num(&l, 1, &v)) chr = (DWORD)v;
    src[0] = 0;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, OEM168, 0, KEY_READ, &k) == ERROR_SUCCESS) { rs168(k, base168(inf), src, MAX_PATH); RegCloseKey(k); }
    hr = rex_CoCreateGuid(&g);
    if (hr < 0) { a->close(h); return hr; }
    cp168(ks, NET168 L"\\", MAX_PATH); gs168(&t->g, gs); ct168(ks, gs, MAX_PATH); ct168(ks, L"\\", MAX_PATH); gs168(&g, gs); ct168(ks, gs, MAX_PATH);
    e = (DWORD)RegCreateKeyExW(HKEY_LOCAL_MACHINE, ks, 0, NULL, 0, KEY_READ | KEY_WRITE, NULL, &k, &disp);
    if (e) { a->close(h); return HR168(e); }
    e = section168(a, h, act, k, src);
    a->close(h);
    if (!e) {
        ws168(k, L"ComponentId", id); ws168(k, L"Description", desc); ws168(k, L"InfPath", base168(inf)); ws168(k, L"InfSection", sect);
        RegSetValueExW(k, L"Characteristics", 0, REG_DWORD, (const BYTE *)&chr, 4);
        GetLocalTime(&st); RegSetValueExW(k, L"InstallTimeStamp", 0, REG_BINARY, (const BYTE *)&st, sizeof st);
        if (RegOpenKeyExW(k, L"Ndi", 0, KEY_READ, &d) == ERROR_SUCCESS) {
            if (rs168(d, L"ClsID", gs, 40) == ERROR_SUCCESS) tr168("INetCfg: installed without calling its notify object (no binding engine on this system)", id, chr, 0);
            RegCloseKey(d);
        }
    }
    RegCloseKey(k);
    if (e) { rex_RegDeleteTreeW(HKEY_LOCAL_MACHINE, ks); tr168("INetCfg: not installed", id, e, 0); return HR168(e); }
    tr168("INetCfg: installed", id, chr, 0);
    find168(&t->g, id, o);
    return S_OK;
}
static HRESULT WINAPI s_deinstall(void *p, CMP168 *c, void *obo, LPWSTR *refs)
{
    CLS168 *t = OF_SETUP(p); SA168 *a = sa168(); WCHAR path[MAX_PATH], act[160], ks[MAX_PATH], gs[40]; UINT ln; HANDLE h; HKEY k; DWORD e = 0; ICX168 l;
    (void)obo;
    if (refs) *refs = NULL;
    if (!c) return E_POINTER;
    if (!t->cfg->init) return E168_NOINIT;
    if (!t->cfg->mx) return E168_NOLOCK;
    if (c->built) return E_ACCESSDENIED;                    /* the system's own: Control Panel, Network */
    if (!a) return HR168(GetLastError());
    cp168(ks, NET168 L"\\", MAX_PATH); gs168(&c->cls, gs); ct168(ks, gs, MAX_PATH); ct168(ks, L"\\", MAX_PATH); gs168(&c->inst, gs); ct168(ks, gs, MAX_PATH);
    GetWindowsDirectoryW(path, MAX_PATH - 8); ct168(path, L"\\inf\\", MAX_PATH); ct168(path, c->inf, MAX_PATH);
    h = a->open(path, NULL, 2, &ln);
    if (h != INVALID_HANDLE_VALUE) {
        if (!a->act || !a->act(h, c->sect, act, 150, NULL, NULL)) cp168(act, c->sect, 150);
        ct168(act, L".Remove", 160);
        if (a->first(h, act, NULL, &l) && RegOpenKeyExW(HKEY_LOCAL_MACHINE, ks, 0, KEY_READ | KEY_WRITE, &k) == ERROR_SUCCESS) { e = section168(a, h, act, k, NULL); RegCloseKey(k); }
        a->close(h);
    }
    rex_RegDeleteTreeW(HKEY_LOCAL_MACHINE, ks);
    tr168("INetCfg: removed", c->id, e, 0);
    return S_OK;
}
const void *const V168S[] = { s_qi, s_add, s_rel, s_select, s_install, s_deinstall };

/* called by REXSHIM's class table (shimapi16.c) */
HRESULT rexsh_netcfg_create(const GUID *clsid, const GUID *iid, void **out)
{
    CFG168 *t; HRESULT hr;
    if (memcmp(clsid, &CLSID168, sizeof *clsid)) return (HRESULT)0x80040154L;                 /* REGDB_E_CLASSNOTREG: not this one */
    t = (CFG168 *)al168(sizeof *t);
    if (!t) return E_OUTOFMEMORY;
    t->v = V168N; t->lock = V168L; t->ref = 1;
    hr = n_qi(t, iid, out);
    n_rel(t);
    return hr;
}
