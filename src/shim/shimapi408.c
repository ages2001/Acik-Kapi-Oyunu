/*
 * shimapi408.c - RetroExtender shim, batch 408: long names in VERSION.DLL's installer functions and for registry files (Windows NT 3.1)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   version   VerInstallFileA/W VerFindFileA/W
 *   advapi32  RegLoadKeyA/W RegSaveKeyA/W
 *
 * Set-up programs put their files in place with VerInstallFile, into
 * "C:\Program Files\Common Files\...".  Windows NT 3.1 knows 8.3 names only on
 * a FAT drive; the long ones are REXSHIM's (shimapi90.c), and VERSION.DLL opens
 * the files itself.  Measured with InstallShield 6 (Java 1.3.1's set-up):
 * "The InstallShield Engine (iKernel.exe) could not be installed. (0x800)" -
 * VIF_CANNOTCREATE.
 *
 * Folder and name are looked up together (the map of names is the folder's),
 * and what comes back is what the caller gave in where it means the same.
 * On every other system the calls go through as they are.
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#define REXAPI

const WCHAR *rexsh_lfn(const WCHAR *in, WCHAR *out, int cap, int create);
void rexsh_lfn_gone(const WCHAR *p, int check);
int rexsh_lfn_active(void);
#define P408 (MAX_PATH * 2)

static FARPROC ver408(const char *n)
{
    HMODULE m = GetModuleHandleA("VERSION.DLL"); FARPROC f;
    if (!m) m = LoadLibraryA("VERSION.DLL");
    f = m ? GetProcAddress(m, n) : NULL;
    if (!f) SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return f;
}
static void wide408(const char *a, WCHAR *w) { w[0] = 0; if (a) MultiByteToWideChar(CP_ACP, 0, a, -1, w, P408); w[P408 - 1] = 0; }
/* folder + name -> each in its 8.3 form (d, n: P408); create: a new long name is written down */
static void both408(const WCHAR *dir, const WCHAR *name, int create, WCHAR *d, WCHAR *n)
{
    WCHAR *f, *o; const WCHAR *r; int k, i;
    d[0] = n[0] = 0;
    f = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, 2 * P408 * sizeof(WCHAR));
    if (dir && lstrlenW(dir) < P408) lstrcpyW(d, dir);
    if (name && lstrlenW(name) < P408) lstrcpyW(n, name);
    if (!f) return;
    o = f + P408; k = lstrlenW(d);
    if (k && k + 2 + lstrlenW(n) < P408) {
        lstrcpyW(f, d);
        if (n[0]) { if (f[k - 1] != '\\' && f[k - 1] != '/' && f[k - 1] != ':') { f[k] = '\\'; f[k + 1] = 0; } lstrcatW(f, n); }
        r = rexsh_lfn(f, o, P408, create);
        if (r != f && n[0]) {
            for (i = lstrlenW(r); i && r[i - 1] != '\\'; i--) ;
            lstrcpyW(n, r + i);
            if (i > 3) i--;                                              /* ("C:\" keeps its backslash) */
            memcpy(d, r, i * sizeof(WCHAR)); d[i] = 0;
        } else if (r != f) lstrcpyW(d, r);
    }
    HeapFree(GetProcessHeap(), 0, f);
}
typedef struct { WCHAR sd[P408], sn[P408], dd[P408], dn[P408], cd[P408], cn[P408], a[P408], b[P408]; } V408;
/* the arguments in 8.3; the full name of the new file in v->a for rexsh_lfn_gone */
static void args408(V408 *v, const WCHAR *sn, const WCHAR *dn, const WCHAR *sd, const WCHAR *dd, const WCHAR *cd)
{
    both408(sd, sn, 0, v->sd, v->sn); both408(dd, dn, 1, v->dd, v->dn); both408(cd, dn, 0, v->cd, v->cn);
    if (lstrlenW(v->dd) + lstrlenW(v->dn) + 2 < P408) { int k; lstrcpyW(v->a, v->dd); k = lstrlenW(v->a); if (k && v->a[k - 1] != '\\') lstrcatW(v->a, L"\\"); lstrcatW(v->a, v->dn); } else v->a[0] = 0;
}
int rexsh_osf_ver(const char *s, const char *sd, const char *d, const char *dd);        /* shimapi460.c: Windows' own file stays */
REXAPI DWORD WINAPI rex_VerInstallFileW(DWORD fl, LPCWSTR sn, LPCWSTR dn, LPCWSTR sd, LPCWSTR dd, LPCWSTR cd, LPWSTR tmp, PUINT ntmp)
{
    typedef DWORD (WINAPI *P)(DWORD, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR, LPWSTR, PUINT); P f = (P)ver408("VerInstallFileW"); V408 *v; DWORD r;
    if (!f) return 0x10000UL;                                             /* VIF_CANNOTREADSRC: nothing was done */
    if (sn && dn && sd && dd) { char x[4][MAX_PATH];
        if (WideCharToMultiByte(CP_ACP, 0, sn, -1, x[0], MAX_PATH, NULL, NULL) && WideCharToMultiByte(CP_ACP, 0, sd, -1, x[1], MAX_PATH, NULL, NULL) && WideCharToMultiByte(CP_ACP, 0, dn, -1, x[2], MAX_PATH, NULL, NULL) &&
            WideCharToMultiByte(CP_ACP, 0, dd, -1, x[3], MAX_PATH, NULL, NULL) && rexsh_osf_ver(x[0], x[1], x[2], x[3])) { if (ntmp) *ntmp = 0; return 0; } }
    if (!rexsh_lfn_active() || !sn || !dn || (v = (V408 *)HeapAlloc(GetProcessHeap(), 0, sizeof *v)) == NULL) return f(fl, sn, dn, sd, dd, cd, tmp, ntmp);
    args408(v, sn, dn, sd, dd, cd);
    r = f(fl, v->sn, v->dn, v->sd, v->dd, cd ? v->cd : NULL, tmp, ntmp);
    if (r && v->a[0]) rexsh_lfn_gone(v->a, 1);
    HeapFree(GetProcessHeap(), 0, v);
    return r;
}
REXAPI DWORD WINAPI rex_VerInstallFileA(DWORD fl, LPCSTR sn, LPCSTR dn, LPCSTR sd, LPCSTR dd, LPCSTR cd, LPSTR tmp, PUINT ntmp)
{
    typedef DWORD (WINAPI *P)(DWORD, LPCSTR, LPCSTR, LPCSTR, LPCSTR, LPCSTR, LPSTR, PUINT); P f = (P)ver408("VerInstallFileA"); V408 *v, *w; DWORD r; char *a;
    if (!f) return 0x10000UL;
    if (rexsh_osf_ver(sn, sd, dn, dd)) { if (ntmp) *ntmp = 0; return 0; }
    if (!rexsh_lfn_active() || !sn || !dn) return f(fl, sn, dn, sd, dd, cd, tmp, ntmp);
    v = (V408 *)HeapAlloc(GetProcessHeap(), 0, 2 * sizeof *v + 5 * P408);
    if (!v) return f(fl, sn, dn, sd, dd, cd, tmp, ntmp);
    w = v + 1; a = (char *)(w + 1);
    wide408(sn, w->sn); wide408(dn, w->dn); wide408(sd, w->sd); wide408(dd, w->dd); wide408(cd, w->cd);
    args408(v, w->sn, w->dn, w->sd, w->dd, w->cd);
    WideCharToMultiByte(CP_ACP, 0, v->sn, -1, a, P408, NULL, NULL); WideCharToMultiByte(CP_ACP, 0, v->dn, -1, a + P408, P408, NULL, NULL);
    WideCharToMultiByte(CP_ACP, 0, v->sd, -1, a + 2 * P408, P408, NULL, NULL); WideCharToMultiByte(CP_ACP, 0, v->dd, -1, a + 3 * P408, P408, NULL, NULL);
    WideCharToMultiByte(CP_ACP, 0, v->cd, -1, a + 4 * P408, P408, NULL, NULL);
    r = f(fl, a, a + P408, a + 2 * P408, a + 3 * P408, cd ? a + 4 * P408 : NULL, tmp, ntmp);
    if (r && v->a[0]) rexsh_lfn_gone(v->a, 1);
    HeapFree(GetProcessHeap(), 0, v);
    return r;
}
/* a path that came back in 8.3 form: the caller's own, where it is that one */
static void back408(const WCHAR *mine, const WCHAR *sh, LPWSTR out, PUINT n, UINT cap)
{
    if (!mine || !out || !n || !sh[0] || lstrcmpiW(out, sh) || !lstrcmpW(mine, sh)) return;
    if ((UINT)lstrlenW(mine) + 1 > cap) return;                              /* (the short one is right as well) */
    lstrcpyW(out, mine); *n = (UINT)lstrlenW(mine) + 1;
}
REXAPI DWORD WINAPI rex_VerFindFileW(DWORD fl, LPCWSTR file, LPCWSTR win, LPCWSTR app, LPWSTR cur, PUINT ncur, LPWSTR dst, PUINT ndst)
{
    typedef DWORD (WINAPI *P)(DWORD, LPCWSTR, LPCWSTR, LPCWSTR, LPWSTR, PUINT, LPWSTR, PUINT); P f = (P)ver408("VerFindFileW"); V408 *v; DWORD r; UINT c1 = ncur ? *ncur : 0, c2 = ndst ? *ndst : 0;
    if (!f) return 0;
    if (!rexsh_lfn_active() || !app || !app[0] || (v = (V408 *)HeapAlloc(GetProcessHeap(), 0, sizeof *v)) == NULL) return f(fl, file, win, app, cur, ncur, dst, ndst);
    both408(app, file, 0, v->dd, v->dn);
    r = f(fl, file ? v->dn : NULL, win, v->dd, cur, ncur, dst, ndst);
    back408(app, v->dd, cur, ncur, c1); back408(app, v->dd, dst, ndst, c2);
    HeapFree(GetProcessHeap(), 0, v);
    return r;
}
REXAPI DWORD WINAPI rex_VerFindFileA(DWORD fl, LPCSTR file, LPCSTR win, LPCSTR app, LPSTR cur, PUINT ncur, LPSTR dst, PUINT ndst)
{
    typedef DWORD (WINAPI *P)(DWORD, LPCSTR, LPCSTR, LPCSTR, LPSTR, PUINT, LPSTR, PUINT); P f = (P)ver408("VerFindFileA"); V408 *v; DWORD r; UINT c[2]; int i; char *a, *o; PUINT n;
    if (!f) return 0;
    if (!rexsh_lfn_active() || !app || !app[0] || (v = (V408 *)HeapAlloc(GetProcessHeap(), 0, sizeof *v)) == NULL) return f(fl, file, win, app, cur, ncur, dst, ndst);
    c[0] = ncur ? *ncur : 0; c[1] = ndst ? *ndst : 0; a = (char *)v->cd;
    wide408(app, v->a); wide408(file, v->b); both408(v->a, v->b, 0, v->dd, v->dn);
    WideCharToMultiByte(CP_ACP, 0, v->dd, -1, a, P408, NULL, NULL); WideCharToMultiByte(CP_ACP, 0, v->dn, -1, a + P408, P408, NULL, NULL);
    r = f(fl, file ? a + P408 : NULL, win, a, cur, ncur, dst, ndst);
    for (i = 0; i < 2; i++) {
        o = i ? dst : cur; n = i ? ndst : ncur;
        if (o && n && a[0] && !lstrcmpiA(o, a) && lstrcmpA(a, app) && (UINT)lstrlenA(app) + 1 <= c[i]) { lstrcpyA(o, app); *n = (UINT)lstrlenA(app) + 1; }
    }
    HeapFree(GetProcessHeap(), 0, v);
    return r;
}

/* ---- registry files: ADVAPI32 hands the name to the server, which knows 8.3 names only ---- */
static FARPROC adv408(const char *n) { FARPROC f = GetProcAddress(GetModuleHandleA("ADVAPI32.DLL") ? GetModuleHandleA("ADVAPI32.DLL") : LoadLibraryA("ADVAPI32.DLL"), n); return f; }
static const WCHAR *file408(LPCWSTR p, WCHAR *o, int create) { return p ? rexsh_lfn(p, o, P408, create) : NULL; }
REXAPI LONG WINAPI rex_RegLoadKeyW(HKEY k, LPCWSTR sub, LPCWSTR file)
{
    typedef LONG (WINAPI *P)(HKEY, LPCWSTR, LPCWSTR); P f = (P)adv408("RegLoadKeyW"); WCHAR o[P408];
    return f ? f(k, sub, file408(file, o, 0)) : ERROR_CALL_NOT_IMPLEMENTED;
}
REXAPI LONG WINAPI rex_RegLoadKeyA(HKEY k, LPCSTR sub, LPCSTR file)
{
    typedef LONG (WINAPI *P)(HKEY, LPCSTR, LPCSTR); P f = (P)adv408("RegLoadKeyA"); WCHAR w[P408], o[P408]; char a[P408];
    if (!f) return ERROR_CALL_NOT_IMPLEMENTED;
    if (!file || !rexsh_lfn_active()) return f(k, sub, file);
    wide408(file, w); WideCharToMultiByte(CP_ACP, 0, file408(w, o, 0), -1, a, P408, NULL, NULL);
    return f(k, sub, a);
}
REXAPI LONG WINAPI rex_RegSaveKeyW(HKEY k, LPCWSTR file, LPSECURITY_ATTRIBUTES sa)
{
    typedef LONG (WINAPI *P)(HKEY, LPCWSTR, LPSECURITY_ATTRIBUTES); P f = (P)adv408("RegSaveKeyW"); WCHAR o[P408]; const WCHAR *n; LONG r;
    if (!f) return ERROR_CALL_NOT_IMPLEMENTED;
    n = file408(file, o, 1); r = f(k, n, sa);
    if (r && n) rexsh_lfn_gone(n, 1);
    return r;
}
REXAPI LONG WINAPI rex_RegSaveKeyA(HKEY k, LPCSTR file, LPSECURITY_ATTRIBUTES sa)
{
    typedef LONG (WINAPI *P)(HKEY, LPCSTR, LPSECURITY_ATTRIBUTES); P f = (P)adv408("RegSaveKeyA"); WCHAR w[P408], o[P408]; const WCHAR *n; char a[P408]; LONG r;
    if (!f) return ERROR_CALL_NOT_IMPLEMENTED;
    if (!file || !rexsh_lfn_active()) return f(k, file, sa);
    wide408(file, w); n = file408(w, o, 1); WideCharToMultiByte(CP_ACP, 0, n, -1, a, P408, NULL, NULL);
    r = f(k, a, sa);
    if (r) rexsh_lfn_gone(n, 1);
    return r;
}
