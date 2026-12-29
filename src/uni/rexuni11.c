/*
 * rexuni11.c - REXUNI batch 11: the *W calls Windows 95 / 98 / ME only stub out
 *              while their ANSI form works, found by going through the export
 *              tables of Windows 95 RTM's DLLs (tools/stub9x.py, stubs())
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * kernel32  GetProfileSectionW WriteProfileSectionW WriteProfileStringW
 *           CreateMailslotW SetComputerNameW BuildCommDCBAndTimeoutsW
 *           CommConfigDialogW GetDefaultCommConfigW SetDefaultCommConfigW
 * user32    CharToOemW OemToCharW CharNextExW CharPrevExW DlgDirListW
 *           DlgDirListComboBoxW DlgDirSelectExW DlgDirSelectComboBoxExW
 *           EnumPropsW EnumPropsExW SetWindowsHookW InternalGetWindowText
 * gdi32     GetKerningPairsW CreateColorSpaceW GetLogColorSpaceW
 *           SetICMProfileW EnumICMProfilesW UpdateICMRegKeyW
 * version   VerFindFileW VerInstallFileW
 *
 * What fails, fails with the ANSI function's own error.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "unimsg.h"

#define U
HHOOK WINAPI rexu_SetWindowsHookExW(int id, HOOKPROC fn, HINSTANCE mod, DWORD tid);       /* rexuni7.c */
int WINAPI rexu_GetWindowTextW(HWND h, LPWSTR out, int n);

static FARPROC up11(const char *dll, const char *fn) { HMODULE m = GetModuleHandleA(dll); if (!m) m = LoadLibraryA(dll); return m ? GetProcAddress(m, fn) : NULL; }
#define NOFN(r) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return r; }
static char *mem11(DWORD n) { return (char *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n); }
static void free11(void *p) { if (p) HeapFree(GetProcessHeap(), 0, p); }
static WCHAR wc11(BYTE c) { WCHAR w = c; char b = (char)c; if (c >= 0x80) MultiByteToWideChar(CP_ACP, 0, &b, 1, &w, 1); return w; }
static int put11(LPCSTR a, LPWSTR w, int cch) { int n = w && cch > 0 ? MultiByteToWideChar(CP_ACP, 0, a, -1, w, cch) : 0; if (!n && w && cch > 0) w[cch - 1] = 0; return n; }

/* ---- WIN.INI ---------------------------------------------------------------- */
U BOOL WINAPI rexu_WriteProfileStringW(LPCWSTR app, LPCWSTR key, LPCWSTR val)
{
    UBUFA a, k, v; BOOL r;
    r = WriteProfileStringA(rexu8_a(&a, app, -1), rexu8_a(&k, key, -1), rexu8_a(&v, val, -1));
    rexu8_fa(&a); rexu8_fa(&k); rexu8_fa(&v);
    return r;
}
U DWORD WINAPI rexu_GetProfileSectionW(LPCWSTR app, LPWSTR out, DWORD n)
{
    UBUFA a; char *b; DWORD r, w;
    if (!out || n < 2) return 0;
    b = mem11(n * 2 + 2); if (!b) return 0;
    r = GetProfileSectionA(rexu8_a(&a, app, -1), b, n * 2 > 32767 ? 32767 : n * 2); rexu8_fa(&a);
    w = r ? (DWORD)MultiByteToWideChar(CP_ACP, 0, b, (int)r, out, (int)n - 2) : 0;
    if (r && !w) { w = n - 2; }                                    /* (does not fit: as much as fits, as Windows NT says it) */
    out[w] = 0; out[w + 1 < n ? w + 1 : n - 1] = 0;
    free11(b);
    return w;
}
U BOOL WINAPI rexu_WriteProfileSectionW(LPCWSTR app, LPCWSTR str)     /* a list: "a=1", "b=2", "" */
{
    UBUFA a; char *b; int n = 0, m; BOOL r;
    if (str) while (str[n] || str[n + 1]) n++;
    m = str ? WideCharToMultiByte(CP_ACP, 0, str, n + 2, NULL, 0, NULL, NULL) : 0;
    b = mem11((DWORD)m + 2); if (!b) return FALSE;
    if (str) WideCharToMultiByte(CP_ACP, 0, str, n + 2, b, m, NULL, NULL);
    r = WriteProfileSectionA(rexu8_a(&a, app, -1), b);
    rexu8_fa(&a); free11(b);
    return r;
}

/* ---- names ------------------------------------------------------------------ */
U HANDLE WINAPI rexu_CreateMailslotW(LPCWSTR name, DWORD mx, DWORD to, LPSECURITY_ATTRIBUTES sa)
{ UBUFA a; HANDLE r = CreateMailslotA(rexu8_a(&a, name, -1), mx, to, sa); rexu8_fa(&a); return r; }
U BOOL WINAPI rexu_SetComputerNameW(LPCWSTR name)
{ UBUFA a; BOOL r = SetComputerNameA(rexu8_a(&a, name, -1)); rexu8_fa(&a); return r; }

/* ---- serial ports: COMMCONFIG's own data comes from the driver as it is -------- */
U BOOL WINAPI rexu_BuildCommDCBAndTimeoutsW(LPCWSTR def, LPDCB d, LPCOMMTIMEOUTS t)
{ UBUFA a; BOOL r = BuildCommDCBAndTimeoutsA(rexu8_a(&a, def, -1), d, t); rexu8_fa(&a); return r; }
U BOOL WINAPI rexu_CommConfigDialogW(LPCWSTR n, HWND h, LPCOMMCONFIG c)
{ typedef BOOL (WINAPI *P)(LPCSTR, HWND, LPCOMMCONFIG); P f = (P)up11("KERNEL32.DLL", "CommConfigDialogA"); UBUFA a; BOOL r; if (!f) NOFN(FALSE) r = f(rexu8_a(&a, n, -1), h, c); rexu8_fa(&a); return r; }
U BOOL WINAPI rexu_GetDefaultCommConfigW(LPCWSTR n, LPCOMMCONFIG c, LPDWORD cb)
{ typedef BOOL (WINAPI *P)(LPCSTR, LPCOMMCONFIG, LPDWORD); P f = (P)up11("KERNEL32.DLL", "GetDefaultCommConfigA"); UBUFA a; BOOL r; if (!f) NOFN(FALSE) r = f(rexu8_a(&a, n, -1), c, cb); rexu8_fa(&a); return r; }
U BOOL WINAPI rexu_SetDefaultCommConfigW(LPCWSTR n, LPCOMMCONFIG c, DWORD cb)
{ typedef BOOL (WINAPI *P)(LPCSTR, LPCOMMCONFIG, DWORD); P f = (P)up11("KERNEL32.DLL", "SetDefaultCommConfigA"); UBUFA a; BOOL r; if (!f) NOFN(FALSE) r = f(rexu8_a(&a, n, -1), c, cb); rexu8_fa(&a); return r; }

/* ---- characters --------------------------------------------------------------- */
U BOOL WINAPI rexu_CharToOemW(LPCWSTR s, LPSTR d)
{ if (!s || !d) return FALSE; WideCharToMultiByte(CP_OEMCP, 0, s, -1, d, (lstrlenW(s) + 1) * 2, NULL, NULL); return TRUE; }
U BOOL WINAPI rexu_OemToCharW(LPCSTR s, LPWSTR d)
{ if (!s || !d) return FALSE; MultiByteToWideChar(CP_OEMCP, 0, s, -1, d, lstrlenA(s) + 1); return TRUE; }
U LPWSTR WINAPI rexu_CharNextExW(WORD cp, LPCWSTR s, DWORD fl) { (void)cp; (void)fl; return (LPWSTR)(s && *s ? s + 1 : s); }
U LPWSTR WINAPI rexu_CharPrevExW(WORD cp, LPCWSTR start, LPCWSTR s, DWORD fl) { (void)cp; (void)fl; return (LPWSTR)(s > start ? s - 1 : start); }
/* the window's text without asking its procedure (Windows NT: also that of another process): on 9x the text of a window
 * is with USER, and GetWindowText of another process's window does not send a message there either */
U int WINAPI rexu_InternalGetWindowText(HWND h, LPWSTR out, int n)
{
    DWORD pid = 0; char a[512]; int k;
    GetWindowThreadProcessId(h, &pid);
    if (pid != GetCurrentProcessId()) return rexu_GetWindowTextW(h, out, n);
    /* a window of this process: GetWindowText would send WM_GETTEXT, and a thread that waits for the one that asks (Task
     * Manager's main thread) could not answer.  The system's own procedure reads the text for any thread. */
    if (!out || n <= 0) return 0;
    a[0] = 0; DefWindowProcA(h, WM_GETTEXT, sizeof a, (LPARAM)a); a[sizeof a - 1] = 0;
    k = MultiByteToWideChar(CP_ACP, 0, a, -1, out, n);
    if (!k) { out[n - 1] = 0; return n - 1; }
    return k - 1;
}

/* ---- lists of a folder's files in a dialog --------------------------------------- */
/* the path comes back shortened to what is after the folder */
static int dlist11(HWND d, LPWSTR path, int lb, int st, UINT ty, int combo)
{
    UBUFA a; char b[MAX_PATH + 8]; int r;
    if (!path) return combo ? DlgDirListComboBoxA(d, NULL, lb, st, ty) : DlgDirListA(d, NULL, lb, st, ty);
    { const char *q = rexu8_a(&a, path, -1); int i = 0; while (q[i] && i < (int)sizeof b - 1) { b[i] = q[i]; i++; } b[i] = 0; } rexu8_fa(&a);
    r = combo ? DlgDirListComboBoxA(d, b, lb, st, ty) : DlgDirListA(d, b, lb, st, ty);
    if (r) put11(b, path, lstrlenW(path) + 1 > lstrlenA(b) + 1 ? lstrlenW(path) + 1 : lstrlenA(b) + 1);
    return r;
}
U int WINAPI rexu_DlgDirListW(HWND d, LPWSTR path, int lb, int st, UINT ty) { return dlist11(d, path, lb, st, ty, 0); }
U int WINAPI rexu_DlgDirListComboBoxW(HWND d, LPWSTR path, int cb, int st, UINT ty) { return dlist11(d, path, cb, st, ty, 1); }
U BOOL WINAPI rexu_DlgDirSelectExW(HWND d, LPWSTR out, int n, int lb)
{ char b[MAX_PATH + 8]; BOOL r; b[0] = 0; r = DlgDirSelectExA(d, b, sizeof b, lb); put11(b, out, n); return r; }
U BOOL WINAPI rexu_DlgDirSelectComboBoxExW(HWND d, LPWSTR out, int n, int cb)
{ char b[MAX_PATH + 8]; BOOL r; b[0] = 0; r = DlgDirSelectComboBoxExA(d, b, sizeof b, cb); put11(b, out, n); return r; }

/* ---- a window's properties: a name, or an atom in the low word -------------------- */
typedef struct { BOOL (CALLBACK *f)(HWND, LPWSTR, HANDLE, ULONG_PTR); BOOL (CALLBACK *g)(HWND, LPCWSTR, HANDLE); LPARAM lp; } EP11;
static BOOL CALLBACK prop11(HWND h, LPSTR s, HANDLE d, ULONG_PTR lp)
{
    EP11 *e = (EP11 *)lp; UBUFW w; LPWSTR t; BOOL r;
    if (!((ULONG_PTR)s >> 16)) return e->f ? e->f(h, (LPWSTR)s, d, (ULONG_PTR)e->lp) : e->g(h, (LPCWSTR)s, d);
    t = rexu8_w(&w, s, -1); r = e->f ? e->f(h, t, d, (ULONG_PTR)e->lp) : e->g(h, t, d); rexu8_fw(&w);
    return r;
}
U int WINAPI rexu_EnumPropsExW(HWND h, PROPENUMPROCEXW f, LPARAM lp)
{ EP11 e; e.f = (BOOL (CALLBACK *)(HWND, LPWSTR, HANDLE, ULONG_PTR))f; e.g = NULL; e.lp = lp; return EnumPropsExA(h, (PROPENUMPROCEXA)prop11, (LPARAM)&e); }
U int WINAPI rexu_EnumPropsW(HWND h, PROPENUMPROCW f)
{ EP11 e; e.f = NULL; e.g = (BOOL (CALLBACK *)(HWND, LPCWSTR, HANDLE))f; e.lp = 0; return EnumPropsExA(h, (PROPENUMPROCEXA)prop11, (LPARAM)&e); }
U HHOOK WINAPI rexu_SetWindowsHookW(int id, HOOKPROC fn) { return rexu_SetWindowsHookExW(id, fn, NULL, GetCurrentThreadId()); }

/* ---- fonts and colours -------------------------------------------------------------- */
U DWORD WINAPI rexu_GetKerningPairsW(HDC dc, DWORD n, LPKERNINGPAIR k)
{
    DWORD r = GetKerningPairsA(dc, n, k), i;
    if (k) for (i = 0; i < r && i < n; i++) { k[i].wFirst = wc11((BYTE)k[i].wFirst); k[i].wSecond = wc11((BYTE)k[i].wSecond); }
    return r;
}
U HCOLORSPACE WINAPI rexu_CreateColorSpaceW(LPLOGCOLORSPACEW w)
{
    LOGCOLORSPACEA a;
    if (!w || w->lcsSize != sizeof *w) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    memcpy(&a, w, (size_t)((BYTE *)a.lcsFilename - (BYTE *)&a)); a.lcsSize = sizeof a; a.lcsFilename[0] = 0;
    WideCharToMultiByte(CP_ACP, 0, w->lcsFilename, -1, a.lcsFilename, sizeof a.lcsFilename, NULL, NULL);
    return CreateColorSpaceA(&a);
}
U BOOL WINAPI rexu_GetLogColorSpaceW(HCOLORSPACE h, LPLOGCOLORSPACEW w, DWORD cb)
{
    typedef BOOL (WINAPI *P)(HCOLORSPACE, LPLOGCOLORSPACEA, DWORD); P f = (P)up11("GDI32.DLL", "GetLogColorSpaceA"); LOGCOLORSPACEA a;
    if (!f) NOFN(FALSE)
    if (!w || cb < sizeof *w) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    memset(&a, 0, sizeof a);
    if (!f(h, &a, sizeof a)) return FALSE;
    memcpy(w, &a, (size_t)((BYTE *)a.lcsFilename - (BYTE *)&a)); w->lcsSize = sizeof *w; put11(a.lcsFilename, w->lcsFilename, MAX_PATH);
    return TRUE;
}
U BOOL WINAPI rexu_SetICMProfileW(HDC dc, LPWSTR f) { UBUFA a; BOOL r = SetICMProfileA(dc, rexu8_a(&a, f, -1)); rexu8_fa(&a); return r; }
typedef struct { ICMENUMPROCW f; LPARAM lp; } IP11;
static int CALLBACK icm11(LPSTR s, LPARAM lp) { IP11 *p = (IP11 *)lp; UBUFW w; int r = p->f(rexu8_w(&w, s, -1), p->lp); rexu8_fw(&w); return r; }
U int WINAPI rexu_EnumICMProfilesW(HDC dc, ICMENUMPROCW f, LPARAM lp) { IP11 p; p.f = f; p.lp = lp; return EnumICMProfilesA(dc, (ICMENUMPROCA)icm11, (LPARAM)&p); }
U BOOL WINAPI rexu_UpdateICMRegKeyW(DWORD res, LPWSTR id, LPWSTR file, UINT cmd)
{
    typedef BOOL (WINAPI *P)(DWORD, LPSTR, LPSTR, UINT); P f = (P)up11("GDI32.DLL", "UpdateICMRegKeyA"); UBUFA a, b; BOOL r;
    if (!f) NOFN(FALSE)
    r = f(res, rexu8_a(&a, id, -1), rexu8_a(&b, file, -1), cmd); rexu8_fa(&a); rexu8_fa(&b);
    return r;
}

/* ---- VERSION.DLL: where a file goes, and putting it there (sizes in characters) ------- */
U DWORD WINAPI rexu_VerFindFileW(DWORD fl, LPWSTR file, LPWSTR win, LPWSTR app, LPWSTR cur, PUINT ncur, LPWSTR dst, PUINT ndst)
{
    typedef DWORD (WINAPI *P)(DWORD, LPSTR, LPSTR, LPSTR, LPSTR, PUINT, LPSTR, PUINT); P f = (P)up11("VERSION.DLL", "VerFindFileA");
    UBUFA a, b, c; char bc[MAX_PATH], bd[MAX_PATH]; UINT nc = MAX_PATH, nd = MAX_PATH, wc, wd; DWORD r;
    if (!f) NOFN(0)
    bc[0] = bd[0] = 0;
    r = f(fl, rexu8_a(&a, file, -1), rexu8_a(&b, win, -1), rexu8_a(&c, app, -1), bc, &nc, bd, &nd);
    rexu8_fa(&a); rexu8_fa(&b); rexu8_fa(&c);
    wc = (UINT)MultiByteToWideChar(CP_ACP, 0, bc, -1, NULL, 0); wd = (UINT)MultiByteToWideChar(CP_ACP, 0, bd, -1, NULL, 0);
    if (ncur) { if (cur && *ncur >= wc) put11(bc, cur, (int)*ncur); else r |= 4 /* VFF_BUFFTOOSMALL */; *ncur = wc; }
    if (ndst) { if (dst && *ndst >= wd) put11(bd, dst, (int)*ndst); else r |= 4; *ndst = wd; }
    return r;
}
U DWORD WINAPI rexu_VerInstallFileW(DWORD fl, LPWSTR sf, LPWSTR df, LPWSTR sd, LPWSTR dd, LPWSTR cur, LPWSTR tmp, PUINT ntmp)
{
    typedef DWORD (WINAPI *P)(DWORD, LPSTR, LPSTR, LPSTR, LPSTR, LPSTR, LPSTR, PUINT); HMODULE sm = GetModuleHandleA("REXSHIM.DLL"); P f = sm ? (P)GetProcAddress(sm, "VerInstallFileA") : NULL;      /* (Windows' own files stay) */
    UBUFA a, b, c, d, e; char bt[MAX_PATH]; UINT nt = MAX_PATH, wt; DWORD r;
    if (!f) f = (P)up11("VERSION.DLL", "VerInstallFileA");
    if (!f) NOFN(0)
    bt[0] = 0;
    if ((fl & 2 /* VIFF_DONTDELETEOLD ... the name of an earlier temporary file comes in */) && tmp) WideCharToMultiByte(CP_ACP, 0, tmp, -1, bt, sizeof bt, NULL, NULL);
    r = f(fl, rexu8_a(&a, sf, -1), rexu8_a(&b, df, -1), rexu8_a(&c, sd, -1), rexu8_a(&d, dd, -1), rexu8_a(&e, cur, -1), bt, &nt);
    rexu8_fa(&a); rexu8_fa(&b); rexu8_fa(&c); rexu8_fa(&d); rexu8_fa(&e);
    wt = (UINT)MultiByteToWideChar(CP_ACP, 0, bt, -1, NULL, 0);
    if (ntmp) { if (tmp && *ntmp >= wt) put11(bt, tmp, (int)*ntmp); else if (bt[0]) r |= 0x40000UL /* VIF_BUFFTOOSMALL */; *ntmp = wt; }
    return r;
}
