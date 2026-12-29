/*
 * wrtmain.c - RetroExtender's Windows Runtime: entry points, trace, tables, strings
 * by the Retro Driver Consortium (initial development: ages2001)
 */
#include "wrt.h"
#include "../common/rexlegacy.h"
#include <stdarg.h>

HINSTANCE wrt_inst; int wrt_tracing;
void wrt_awake_end(void);                                   /* wrtgame.c */
static char g_file[MAX_PATH]; static CRITICAL_SECTION g_cs; static LONG g_csi;

void *wrt_alloc(DWORD n) { return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n ? n : 1); }
void wrt_free(void *p) { if (p) HeapFree(GetProcessHeap(), 0, p); }
void wrt_lock(void) { rexl_cs_once(&g_csi, &g_cs); EnterCriticalSection(&g_cs); }
void wrt_unlock(void) { LeaveCriticalSection(&g_cs); }

/* ---- trace: REX_TRACE's file ------------------------------------------------------ */
void wrt_log(const char *fmt, ...)
{
    char b[1500]; va_list a; HANDLE h; DWORD w, e = GetLastError(); int n;
    if (!wrt_tracing) return;
    n = wsprintfA(b, "[%lu pid %lu tid %lu] REXWRT ", GetTickCount(), GetCurrentProcessId(), GetCurrentThreadId());
    va_start(a, fmt); n += wvsprintfA(b + n, fmt, a); va_end(a);
    lstrcpyA(b + n, "\r\n");
    wrt_lock();
    h = CreateFileA(g_file, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h != INVALID_HANDLE_VALUE) { SetFilePointer(h, 0, NULL, FILE_END); WriteFile(h, b, (DWORD)n + 2, &w, NULL); CloseHandle(h); }
    wrt_unlock();
    SetLastError(e);
}
void wrt_once(const char *what, const char *detail)
{
    static DWORD seen[512]; static int n; DWORD h; int i;
    if (!wrt_tracing) return;
    h = wrt_hash(what) * 31 ^ wrt_hash(detail);
    for (i = 0; i < n; i++) if (seen[i] == h) return;
    if (n < 512) seen[n++] = h;
    wrt_log("%s %s", what, detail);
}

/* ---- functions of REXSHIM and the system --------------------------------------------- */
FARPROC wrt_shim(const char *fn)
{
    static HMODULE m; FARPROC p;
    if (!m) m = GetModuleHandleA("REXSHIM.DLL");
    if (!m) m = LoadLibraryA("REXSHIM.DLL");
    p = m ? GetProcAddress(m, fn) : NULL;
    if (!p && wrt_tracing) wrt_log("REXSHIM.DLL has no %s", fn);
    return p;
}
void *wrt_com(DWORD n)
{
    typedef void *(WINAPI *P)(DWORD); static P f; HMODULE m;
    if (!f) { m = GetModuleHandleA("RXOLE32.DLL"); if (!m) m = GetModuleHandleA("OLE32.DLL"); f = m ? (P)GetProcAddress(m, "CoTaskMemAlloc") : NULL; if (!f) f = (P)wrt_shim("CoTaskMemAlloc"); }
    return f ? f(n) : NULL;
}

/* ---- strings --------------------------------------------------------------------------------- */
typedef HRESULT (WINAPI *P_NEW)(const WCHAR *, UINT, HS *); typedef HRESULT (WINAPI *P_DEL)(HS); typedef HRESULT (WINAPI *P_DUP)(HS, HS *); typedef const WCHAR *(WINAPI *P_RAW)(HS, UINT *);
static P_NEW s_new; static P_DEL s_del; static P_DUP s_dup; static P_RAW s_raw;
static int strs(void)
{
    if (!s_raw) { s_new = (P_NEW)wrt_shim("WindowsCreateString"); s_del = (P_DEL)wrt_shim("WindowsDeleteString"); s_dup = (P_DUP)wrt_shim("WindowsDuplicateString"); s_raw = (P_RAW)wrt_shim("WindowsGetStringRawBuffer"); }
    return s_new && s_del && s_dup && s_raw;
}
HS hs_new(const WCHAR *s, int n) { HS h = NULL; if (!s || !strs()) return NULL; if (n < 0) n = lstrlenW(s); s_new(s, (UINT)n, &h); return h; }
HS hs_a(const char *s)
{
    int n; WCHAR b[260], *w = b; HS h;
    if (!s || !*s) return NULL;
    n = MultiByteToWideChar(CP_ACP, 0, s, -1, NULL, 0); if (n > 260 && (w = (WCHAR *)wrt_alloc(n * 2)) == NULL) return NULL;
    MultiByteToWideChar(CP_ACP, 0, s, -1, w, n); h = hs_new(w, n - 1);
    if (w != b) wrt_free(w);
    return h;
}
HS hs_dup(HS h) { HS r = NULL; if (h && strs()) s_dup(h, &r); return r; }
void hs_del(HS h) { if (h && strs()) s_del(h); }
const WCHAR *hs_raw(HS h, UINT *n) { static const WCHAR z[1]; if (!strs()) { if (n) *n = 0; return z; } return s_raw(h, n); }
int hs_isa(HS h, const char *s) { UINT n, i; const WCHAR *w = hs_raw(h, &n); for (i = 0; i < n; i++) if (!s[i] || w[i] != (BYTE)s[i]) return 0; return !s[n]; }
int hs_same(HS a, HS b) { UINT n, m; const WCHAR *p = hs_raw(a, &n), *q = hs_raw(b, &m); return n == m && !memcmp(p, q, n * sizeof(WCHAR)); }
int hs_to_a(HS h, char *b, int cb)
{
    UINT n; const WCHAR *w = hs_raw(h, &n); int r = n ? WideCharToMultiByte(CP_ACP, 0, w, (int)n, b, cb - 1, NULL, NULL) : 0;
    if (!r && n) { UINT i; for (i = 0; i < n && (int)i < cb - 1; i++) b[i] = w[i] < 256 ? (char)w[i] : '?'; r = (int)i; }
    b[r] = 0;
    return r;
}
void wrt_ncpy(char *d, const char *s, int n) { if (n <= 0) return; while (--n > 0 && *s) *d++ = *s++; *d = 0; }
HRESULT wrt_error(HRESULT hr, const char *text)
{
    typedef BOOL (WINAPI *P)(HRESULT, HS); P f = (P)wrt_shim("RoOriginateError"); HS s = hs_a(text);
    if (f) f(hr, s);
    hs_del(s);
    if (wrt_tracing) wrt_log("error %08lX: %s", hr, text);
    return hr;
}

/* ---- the tables ---------------------------------------------------------------------------------- */
const BYTE *wm_base; const MIF *wm_if; const MME *wm_me; const BYTE *wm_sig; const MTY *wm_ty; const MCL *wm_cl; const BYTE *wm_ls; const char *wm_nm; static const WORD *wm_byn; static int wm_nbyn;
int wm_nif, wm_ncl, wm_nty;
static int tables(void)
{
    HRSRC r; HGLOBAL g; const BYTE *b; const DWORD *h;
    if (wm_base) return 1;
    r = FindResourceA(wrt_inst, "WRTMETA", RT_RCDATA); g = r ? LoadResource(wrt_inst, r) : NULL; b = g ? (const BYTE *)LockResource(g) : NULL;
    if (!b || memcmp(b, "WRT2", 4)) return 0;
    h = (const DWORD *)(b + 4);
    wm_nif = (int)h[0]; wm_if = (const MIF *)(b + h[1]); wm_me = (const MME *)(b + h[3]); wm_sig = b + h[5]; wm_nty = (int)h[6]; wm_ty = (const MTY *)(b + h[7]); wm_ncl = (int)h[8]; wm_cl = (const MCL *)(b + h[9]);
    wm_ls = b + h[11]; wm_nm = (const char *)(b + h[13]); wm_nbyn = (int)h[14]; wm_byn = (const WORD *)(b + h[15]); wm_base = b;
    return 1;
}
static int gcmp(const GUID *a, const GUID *b)
{
    if (a->Data1 != b->Data1) return a->Data1 < b->Data1 ? -1 : 1;
    if (a->Data2 != b->Data2) return a->Data2 < b->Data2 ? -1 : 1;
    if (a->Data3 != b->Data3) return a->Data3 < b->Data3 ? -1 : 1;
    return memcmp(a->Data4, b->Data4, 8);
}
const MIF *wm_iid(const GUID *g)
{
    int a = 0, b = wm_nif - 1, m, c;
    while (a <= b) { m = (a + b) / 2; c = gcmp(g, &wm_if[m].iid); if (!c) return wm_if + m; if (c < 0) b = m - 1; else a = m + 1; }
    return NULL;
}
const MIF *wm_iface(const char *n)
{
    int a = 0, b = wm_nbyn - 1, m, c;
    while (a <= b) { m = (a + b) / 2; c = strcmp(n, NM(wm_if[wm_byn[m]].name)); if (!c) return wm_if + wm_byn[m]; if (c < 0) b = m - 1; else a = m + 1; }
    return NULL;
}
const MCL *wm_class(const char *n)
{
    int a = 0, b = wm_ncl - 1, m, c;
    while (a <= b) { m = (a + b) / 2; c = strcmp(n, NM(wm_cl[m].name)); if (!c) return wm_cl + m; if (c < 0) b = m - 1; else a = m + 1; }
    return NULL;
}
static const char *codename(BYTE t)                         /* a Windows.Foundation.PropertyType */
{ static const char *const n[] = { "", "UInt8", "Int16", "UInt16", "Int32", "UInt32", "Int64", "UInt64", "Single", "Double", "Char16", "Boolean", "String", "Object", "DateTime", "TimeSpan", "Guid" }; return t < 17 ? n[t] : ""; }
const char *wm_argname(const MIF *i, int k)
{
    const BYTE *a; WORD t;
    if (i->kind != 3 || k >= i->na) return "";
    a = wm_ls + i->arg * 4 + 4 * k;
    if (a[0] != 'o' && a[0] != 'v' && a[0] != 'e') return codename(a[1]);
    t = *(const WORD *)(a + (a[0] == 'v' ? 2 : 1));
    return NM(wm_ty[t].name);                                /* ("" for a generic one) */
}
void wm_ifname(const MIF *i, char *b, int cb)
{
    int k, n; const char *d;
    if (i->kind != 3) { n = lstrlenA(NM(i->name)); if (n > cb - 1) n = cb - 1; memcpy(b, NM(i->name), n); b[n] = 0; return; }
    d = NM(wm_if[i->def].name); for (n = 0; d[n] && d[n] != '`' && n < cb - 1; n++) b[n] = d[n];
    for (k = 0; k < i->na && n < cb - 8; k++) { const char *a = wm_argname(i, k); b[n++] = k ? ',' : '<'; if (!*a) a = "(...)"; while (*a && n < cb - 4) b[n++] = *a++; }
    if (n < cb - 1) b[n++] = '>';
    b[n] = 0;
}
/* the same as IInspectable::GetRuntimeClassName has it: "Windows.Foundation.IReference`1<Int32>",
 * "...IMap`2<String, Windows.Foundation.Collections.IVector`1<Object>>".  .NET knows by it what is in a box. */
void wm_rtname(const MIF *i, char *b, int cb)
{
    int k, n; const char *a;
    if (i->kind != 3) { wm_ifname(i, b, cb); return; }
    wrt_ncpy(b, NM(wm_if[i->def].name), cb); n = lstrlenA(b);
    for (k = 0; k < i->na && n < cb - 8; k++) {
        lstrcpyA(b + n, k ? ", " : "<"); n += k ? 2 : 1; a = wm_argname(i, k);
        if (*a) wrt_ncpy(b + n, a, cb - n - 1); else { WT t = wm_argtype(i, k); if (wm_ty[t.type].num < wm_nif) wm_rtname(wm_if + wm_ty[t.type].num, b + n, cb - n - 1); else b[n] = 0; }
        n += lstrlenA(b + n);
    }
    lstrcpyA(b + n, ">");
}
const MIF *wm_gen2(const char *def, const char *a, const char *b)
{
    const MIF *d = wm_iface(def); int i, n;
    if (!d) return NULL;
    n = (int)(d - wm_if);
    for (i = 0; i < wm_nif; i++) if (wm_if[i].kind == 3 && wm_if[i].def == n && !strcmp(wm_argname(wm_if + i, 0), a) && (!b || !strcmp(wm_argname(wm_if + i, 1), b))) return wm_if + i;
    if (wrt_tracing) wrt_log("no %s of %s %s in the tables", def, a, b ? b : "");
    return NULL;
}
/* the generic interface def with the n types of i from its k-th on */
const MIF *wm_sib(const MIF *i, const char *def, int k, int n)
{
    const MIF *d = wm_iface(def); int q, dn;
    if (!d || i->kind != 3) return NULL;
    dn = (int)(d - wm_if);
    for (q = 0; q < wm_nif; q++) if (wm_if[q].kind == 3 && wm_if[q].def == dn && wm_if[q].na == n && !memcmp(wm_ls + wm_if[q].arg * 4, wm_ls + (i->arg + k) * 4, 4 * n)) return wm_if + q;
    return NULL;
}
/* the generic interface def with i itself as its type: IIterable<IKeyValuePair<K, V>> */
const MIF *wm_over(const MIF *i, const char *def)
{
    const MIF *d = wm_iface(def); int q, dn, ty, me = (int)(i - wm_if); BYTE c[4];
    if (!d) return NULL;
    dn = (int)(d - wm_if);
    for (ty = 0; ty < wm_nty; ty++) if (wm_ty[ty].kind == 0 && wm_ty[ty].num == me) break;
    if (ty == wm_nty) return NULL;
    c[0] = 'o'; *(WORD *)(c + 1) = (WORD)ty; c[3] = 0;
    for (q = 0; q < wm_nif; q++) if (wm_if[q].kind == 3 && wm_if[q].def == dn && wm_if[q].na == 1 && !memcmp(wm_ls + wm_if[q].arg * 4, c, 4)) return wm_if + q;
    return NULL;
}
WT wm_argtype(const MIF *i, int k)                           /* code, bytes and type of the k-th type */
{
    const BYTE *a = wm_ls + (i->arg + k) * 4; WT t; memset(&t, 0, sizeof t); t.code = a[0];
    if (a[0] == 'v') { t.size = a[1]; t.type = *(const WORD *)(a + 2); return t; }
    t.type = *(const WORD *)(a + 1);
    switch (a[0]) { case 'b': t.size = 1; break; case 'h': t.size = 2; break; case 'l': case 'd': t.size = 8; break; case 'g': t.size = 16; break; default: t.size = 4; }
    return t;
}
const MIF *wm_gen(const char *def, const char *arg) { return wm_gen2(def, arg, NULL); }

/* ---- entry points ------------------------------------------------------------------------------------- */
/* a system class by its name: 80040154h, REGDB_E_CLASSNOTREG, when there is none */
HRESULT WINAPI wrte_WrtGetFactory(HS name, void **out)
{
    char b[260]; const MCL *c;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!tables()) return E_FAIL;
    hs_to_a(name, b, sizeof b); c = wm_class(b);
    if (c && c->flags >> 8 == 255) { wrt_once("a class only telephones have:", b); return 0x80040154L; }                /* REGDB_E_CLASSNOTREG, as on every other Windows 10 */
    if (!c || (!c->nfac && !(c->flags & 1))) { if (wrt_tracing) wrt_log("no class %s", b); return REGDB_E_CLASSNOTREG; }
    if (wrt_tracing) wrt_log("class %s", b);
    return wrt_factory(c, out);
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD why, LPVOID r)
{
    (void)r;
    if (why == DLL_PROCESS_DETACH) { extern void sy_end(void), tx_end(void); wrt_flush(); wrt_awake_end(); tx_end(); sy_end(); }
    if (why == DLL_PROCESS_ATTACH) { wrt_inst = inst; wrt_tracing = GetEnvironmentVariableA("REX_TRACE", g_file, MAX_PATH) > 0 && g_file[0]; }
    return TRUE;
}

/* ---- what the parts give ------------------------------------------------------------------------------- */
extern const WI wrt_i_xaml[], wrt_i_thr[], wrt_i_http[], wrt_i_svc[], wrt_i_game[], wrt_i_pri[], wrt_i_xml[], wrt_i_comp[], wrt_i_xtpl[], wrt_i_num[], wrt_i_xlay[], wrt_i_item[], wrt_i_xtxt[], wrt_i_date[], wrt_i_xhlp[], wrt_i_vis[], wrt_i_log[]; extern const WC wrt_c_xaml[], wrt_c_thr[], wrt_c_http[], wrt_c_svc[], wrt_c_game[], wrt_c_pri[], wrt_c_xml[], wrt_c_num[], wrt_c_date[], wrt_c_vis[], wrt_c_log[]; extern const WX wrt_x_xaml[];
extern const WI wrt_i_isle[]; extern const WC wrt_c_isle[]; extern const WX wrt_x_isle[]; extern const WI wrt_i_coll[], wrt_i_core[], wrt_i_disp[], wrt_i_sys[], wrt_i_stor[]; extern const WC wrt_c_coll[], wrt_c_core[], wrt_c_disp[], wrt_c_sys[], wrt_c_stor[]; extern const WX wrt_x_core[], wrt_x_stor[], wrt_x_surf[];
const WI *const wrt_ifs[] = { wrt_i_isle, wrt_i_xhlp, wrt_i_vis, wrt_i_log, wrt_i_item, wrt_i_xtxt, wrt_i_coll, wrt_i_core, wrt_i_disp, wrt_i_sys, wrt_i_stor, wrt_i_http, wrt_i_xml, wrt_i_comp, wrt_i_num, wrt_i_date, wrt_i_svc, wrt_i_game, wrt_i_pri, wrt_i_thr, wrt_i_xtpl, wrt_i_xlay, wrt_i_xaml, NULL };      /* (XAML last: it has a word to say for every interface of its own) */
const WC *const wrt_cls[] = { wrt_c_isle, wrt_c_coll, wrt_c_core, wrt_c_disp, wrt_c_sys, wrt_c_stor, wrt_c_http, wrt_c_xml, wrt_c_num, wrt_c_date, wrt_c_vis, wrt_c_log, wrt_c_svc, wrt_c_game, wrt_c_pri, wrt_c_thr, wrt_c_xaml, NULL };
const WX *const wrt_xis[] = { wrt_x_isle, wrt_x_core, wrt_x_stor, wrt_x_xaml, wrt_x_surf, NULL };
