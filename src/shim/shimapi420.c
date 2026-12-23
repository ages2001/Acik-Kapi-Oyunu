/*
 * shimapi420.c - RetroExtender shim, batch 420: packaged programs (UWP, MSIX)
 * by ages2001
 *
 * A packaged program knows who it is: GetCurrentPackageFullName and its kin
 * read it here from the AppxManifest.xml the program's EXE lies beside
 * (REXLDR unpacks packages, src/loader/rexpkg.c).  A program without one gets
 * the answers of shimapi56.c and shimapi211.c as before, "no package".
 *
 * The classes a package brings along are not in the registry either: their
 * DLLs are named in the manifests of the package and of the frameworks it was
 * unpacked with (REXDEP0.XML ...).  The system's own classes ("Windows.*")
 * come from REXWRT.DLL (src/winrt) where the system has none.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#define REXSH_NO_DEVPATH
#include "shimhost.h"
#include "rexlegacy.h"
#include "../common/rexappx.h"

#define REXAPI
#define NOPKG420 15700L                                  /* APPMODEL_ERROR_NO_PACKAGE */
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);

static REXAPPX *g_k420; static LONG g_done420;
const REXAPPX *rexsh_package(void)                       /* NULL: the program is not a packaged one */
{
    REXAPPX *a; char exe[MAX_PATH]; DWORD e;
    if (g_done420) return g_k420;
    e = GetLastError(); a = (REXAPPX *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *a);
    if (a && GetModuleFileNameA(NULL, exe, MAX_PATH) && rexa_find(exe, a) && !a->bundle) g_k420 = a; else if (a) HeapFree(GetProcessHeap(), 0, a);
    g_done420 = 1; SetLastError(e);
    return g_k420;
}
static LONG text420(const char *s, UINT32 *len, PWSTR out)       /* the way of all these functions: the length with the zero, 122 when there is too little room */
{
    WCHAR w[600]; UINT32 n = (UINT32)MultiByteToWideChar(CP_ACP, 0, s, -1, w, 600), have = *len;
    *len = n;
    if (have < n || !out) return ERROR_INSUFFICIENT_BUFFER;
    memcpy(out, w, n * sizeof(WCHAR));
    return ERROR_SUCCESS;
}
/* what: 0 full name, 1 family name, 2 the program's own ID, 3 the folder */
LONG rexsh_pkg_text(int what, UINT32 *len, PWSTR out)
{
    const REXAPPX *k = rexsh_package(); char b[300];
    if (!len) return ERROR_INVALID_PARAMETER;
    if (!k) { *len = 0; return NOPKG420; }
    if (what == 2) { wsprintfA(b, "%s!%s", k->family, k->app[0] ? k->app : "App"); return text420(b, len, out); }
    return text420(what == 0 ? k->full : what == 1 ? k->family : k->dir, len, out);
}
typedef struct { UINT32 res, arch; WORD ver[4]; PWSTR name, publisher, resid, pubid; } PID420;      /* PACKAGE_ID; the version: revision, build, minor, major */
typedef struct { UINT32 res, flags; PWSTR path, full, family; PID420 id; } PINF420;                 /* PACKAGE_INFO */
static PWSTR str420(BYTE *base, UINT32 *at, const char *s) { PWSTR p = (PWSTR)(base + *at); int n = MultiByteToWideChar(CP_ACP, 0, s, -1, p, 600); *at += (UINT32)n * sizeof(WCHAR); return p; }
static UINT32 need420(const char *s) { return (UINT32)MultiByteToWideChar(CP_ACP, 0, s, -1, NULL, 0) * sizeof(WCHAR); }
static void id420(const REXAPPX *k, PID420 *p, BYTE *base, UINT32 *at)
{
    p->res = 0; p->arch = !lstrcmpiA(k->arch, "neutral") ? 11 : !lstrcmpiA(k->arch, "x64") ? 9 : 0; p->ver[0] = k->ver[3]; p->ver[1] = k->ver[2]; p->ver[2] = k->ver[1]; p->ver[3] = k->ver[0];
    p->name = str420(base, at, k->name); p->publisher = str420(base, at, k->publisher); p->resid = k->resid[0] ? str420(base, at, k->resid) : NULL; p->pubid = str420(base, at, k->pubid);
}
static UINT32 idneed420(const REXAPPX *k) { return need420(k->name) + need420(k->publisher) + (k->resid[0] ? need420(k->resid) : 0) + need420(k->pubid); }
LONG rexsh_pkg_id(UINT32 *len, BYTE *buf)
{
    const REXAPPX *k = rexsh_package(); UINT32 n, have, at = sizeof(PID420);
    if (!len) return ERROR_INVALID_PARAMETER;
    have = *len; if (!k) { *len = 0; return NOPKG420; }
    n = *len = sizeof(PID420) + idneed420(k); if (have < n || !buf) return ERROR_INSUFFICIENT_BUFFER;
    id420(k, (PID420 *)buf, buf, &at);
    return ERROR_SUCCESS;
}
LONG rexsh_pkg_info(UINT32 fl, UINT32 *len, BYTE *buf, UINT32 *count)
{
    const REXAPPX *k = rexsh_package(); UINT32 n, have, at = sizeof(PINF420); PINF420 *p = (PINF420 *)buf;
    if (!len) return ERROR_INVALID_PARAMETER;
    have = *len; if (!k) { *len = 0; if (count) *count = 0; return NOPKG420; }
    if (fl && !(fl & 0x10)) { *len = 0; if (count) *count = 0; return ERROR_SUCCESS; }       /* (PACKAGE_FILTER_HEAD: itself; its frameworks lie in its own folder here) */
    n = *len = sizeof(PINF420) + idneed420(k) + need420(k->dir) + need420(k->full) + need420(k->family); if (count) *count = 1;
    if (have < n || !buf) return ERROR_INSUFFICIENT_BUFFER;
    p->res = 0; p->flags = 0; id420(k, &p->id, buf, &at); p->path = str420(buf, &at, k->dir); p->full = str420(buf, &at, k->full); p->family = str420(buf, &at, k->family);
    return ERROR_SUCCESS;
}

/* ---- the classes a package brings along ------------------------------------------------- */
static char *read420(const char *f, DWORD *n)
{
    HANDLE h = CreateFileA(f, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); char *b = NULL; DWORD got = 0;
    if (h == INVALID_HANDLE_VALUE) return NULL;
    *n = GetFileSize(h, NULL); if (*n && *n < 0x400000UL && (b = (char *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, *n + 1)) != NULL) { ReadFile(h, b, *n, &got, NULL); *n = got; }
    CloseHandle(h);
    return b;
}
/* the DLL of a class: <InProcessServer><Path>x.dll</Path><ActivatableClass ActivatableClassId="..."/> of the manifests */
int rexsh_pkg_class(LPCWSTR cls, WCHAR *dll)
{
    static struct { char *b; DWORD n; } m[20]; static LONG st; static int nm; const REXAPPX *k = rexsh_package(); char name[300], v[300]; int i, L; static CRITICAL_SECTION cs; static LONG ci;
    if (!k || !WideCharToMultiByte(CP_ACP, 0, cls, -1, name, sizeof name, NULL, NULL)) return 0;
    rexl_cs_once(&ci, &cs); EnterCriticalSection(&cs);
    if (!st) {
        char f[MAX_PATH + 24]; DWORD e = GetLastError();
        wsprintfA(f, "%s\\REXAPPX.XML", k->dir); m[0].b = read420(f, &m[0].n); if (!m[0].b) { wsprintfA(f, "%s\\AppxManifest.xml", k->dir); m[0].b = read420(f, &m[0].n); } nm = 1;
        for (i = 0; i < 19; i++) { wsprintfA(f, "%s\\REXDEP%d.XML", k->dir, i); m[nm].b = read420(f, &m[nm].n); if (!m[nm].b) break; nm++; }
        SetLastError(e); st = 1;
    }
    LeaveCriticalSection(&cs); L = lstrlenA(name);
    for (i = 0; i < nm; i++) if (m[i].b) {
        const char *p, *end = m[i].b + m[i].n, *q;
        for (p = m[i].b; (p = rexa_tag(p, end, "ActivatableClass")) != NULL; p++) {
            if (!rexa_attr(p, end, "ActivatableClassId", v, sizeof v) || lstrlenA(v) != L || lstrcmpA(v, name)) continue;
            for (q = p; q > m[i].b; q--) if (*q == '<' && end - q > 16 && !strncmp(q, "<InProcessServer", 16)) break;
            rexa_text(q, p, "Path", v, sizeof v); if (!v[0]) continue;
            wsprintfA(name, "%s\\%s", k->dir, v); for (L = 0; name[L]; L++) if (name[L] == '/') name[L] = '\\';
            MultiByteToWideChar(CP_ACP, 0, name, -1, dll, MAX_PATH);
            return 1;
        }
    }
    return 0;
}

/* ---- the system's classes --------------------------------------------------------------------- */
HRESULT rexsh_wrt_factory(PVOID name, PVOID *out)        /* REGDB_E_CLASSNOTREG: REXWRT.DLL is not there, or has no such class */
{
    typedef HRESULT (WINAPI *P)(PVOID, PVOID *); static P f; static int tried;
    if (!f && !tried) {
        HMODULE m = LoadLibraryA("REXWRT.DLL");
        if (!m) {
            char own[MAX_PATH]; int k = (int)GetEnvironmentVariableA("REX_LDR", own, MAX_PATH - 16);
            if (k > 0 && k < MAX_PATH - 16) { while (k > 0 && own[k - 1] != '\\') k--; lstrcpyA(own + k, "REXWRT.DLL"); if (k > 0 && GetFileAttributesA(own) != 0xFFFFFFFFUL) m = LoadLibraryA(own); }
        }
        f = m ? (P)GetProcAddress(m, "WrtGetFactory") : NULL; tried = 1;
        if (!f) rexsh_trace("REXWRT.DLL is not there", "", GetLastError(), 0);
    }
    *out = NULL;
    return f ? f(name, out) : (HRESULT)0x80040154L;
}

/* ---- Direct3D 11 -------------------------------------------------------------------------------- */
/* REXDX.DLL has it at feature level 9_3.  Packaged programs get it: they have
 * nothing else.  Others only with REX_D3D11=1: a browser or a game that is
 * told "no Direct3D 11" takes a way of its own that is quicker here. */
FARPROC rexsh_dx11(const char *fn)                       /* NULL: not for this program */
{
    static HMODULE m; static int tried; char b[MAX_PATH]; int k;
    if (!tried) {
        tried = 1;
        if (rexsh_package() || (GetEnvironmentVariableA("REX_D3D11", b, sizeof b) == 1 && b[0] == '1')) {
            m = LoadLibraryA("REXDX.DLL");
            if (!m && (k = (int)GetEnvironmentVariableA("REX_LDR", b, MAX_PATH - 16)) > 0 && k < MAX_PATH - 16) { while (k > 0 && b[k - 1] != '\\') k--; lstrcpyA(b + k, "REXDX.DLL"); if (k > 0 && GetFileAttributesA(b) != 0xFFFFFFFFUL) m = LoadLibraryA(b); }
        }
    }
    return m ? GetProcAddress(m, fn) : NULL;
}
REXAPI HRESULT WINAPI rex_D3D11CreateDeviceAndSwapChain(PVOID a, int t, HMODULE s, UINT f, const void *fl, UINT n, UINT sdk, const void *sd, void **sc, void **dev, void *lvl, void **ctx)
{
    typedef HRESULT (WINAPI *P)(PVOID, int, HMODULE, UINT, const void *, UINT, UINT, const void *, void **, void **, void *, void **); P g = (P)rexsh_dx11("D3D11CreateDeviceAndSwapChain");
    if (g) return g(a, t, s, f, fl, n, sdk, sd, sc, dev, lvl, ctx);
    if (sc) *sc = NULL; if (dev) *dev = NULL; if (ctx) *ctx = NULL;
    return (HRESULT)0x887A0004L;                         /* DXGI_ERROR_UNSUPPORTED */
}
