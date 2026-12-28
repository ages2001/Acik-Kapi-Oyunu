/*
 * shimapi141.c - RetroExtender shim, batch 141: SHELL32's functions known by
 *                number, and its change notifications, for Windows NT 3.x
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Windows 95's SHELL32 exports about 270 functions by number only (2,
 * SHChangeNotifyRegister; 61 ... 75; 182, ShellMessageBox; 680,
 * IsUserAnAdmin; 704).  NT 3.x numbers its own SHELL32 functions 1 ... 80
 * (3.1) or 1 ... 122 (3.51): the same numbers, other functions.  Measured
 * on NT 3.1: Rufus 4.16 asks for number 2 with six arguments and got NT
 * 3.1's CheckEscapesW, which takes two - its stack was 16 bytes off and the
 * security cookie check ended it (int 29h) before its window.
 * include/rexordmap.h gives each of those numbers its name; on NT 3.x
 * REXPE and REXCORE take the function of that name from here (never NT
 * 3.x's function of the same number).
 *
 *   SHChangeNotifyRegister SHChangeNotifyRegisterThread
 *   SHChangeNotifyDeregister SHChangeNotify SHChangeNotifySuspendResume
 *   SHChangeNotification_Lock SHChangeNotification_Unlock
 *      Inside one program: what the program announces with SHChangeNotify
 *      reaches the windows it registered, in either delivery form.  Drives
 *      that appear or go away (a RAM disk, a USB disk's driver) are
 *      announced too, by a watcher thread that runs while a window asks for
 *      drive events.  There is no shell to tell of anything else.
 *   IsUserAnAdmin            CheckTokenMembership for the Administrators
 *   ShellMessageBoxA/W       resource or text, FormatMessage inserts
 *   DriveType RealDriveType InvalidateDriveType IsLFNDriveA/W
 *   Win32CreateDirectory Win32RemoveDirectory Win32DeleteFile
 *   PathIsExe PathQualify PathResolve PathMakeUniqueName
 *   PathYetAnotherMakeUniqueName PathGetShortPath PathBuildRootA/W
 *   PathSetDlgItemPathA/W PathFindOnPathA/W PathParseIconLocationA/W
 *   PathCompactPathA/W DoEnvironmentSubstW
 *   Shell_MergeMenus GUIDFromStringA/W ILGlobalClone ILGlobalFree
 *   ILLoadFromStream ILSaveToStream ILGetDisplayName
 *   SHUpdateImageA/W SHHandleUpdateImage SHFlushSFCache (nothing cached here)
 */
#include <windows.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#define REXAPI
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
LPVOID WINAPI rex_CoTaskMemAlloc(SIZE_T n);
void WINAPI rex_CoTaskMemFree(LPVOID p);
BYTE *WINAPI rex_ILClone(const BYTE *p);
UINT WINAPI rex_ILGetSize(const BYTE *p);
BYTE *WINAPI rex_ILFindLastID(const BYTE *p);
BOOL WINAPI rex_ILIsEqual(const BYTE *a, const BYTE *b);
BOOL WINAPI rex_ILIsParent(const BYTE *par, const BYTE *ch, BOOL immediate);
BYTE *WINAPI rex_SHSimpleIDListFromPath(LPCWSTR p);
BOOL WINAPI rex_SHGetPathFromIDListW(const BYTE *p, LPWSTR out);
BOOL WINAPI rex_CheckTokenMembership(HANDLE t, PVOID sid, PBOOL is);
HRESULT WINAPI rex_CLSIDFromString(LPCWSTR s, GUID *g);
DWORD WINAPI rex_GetShortPathNameW(LPCWSTR, LPWSTR, DWORD);

static FARPROC host141(const char *dll, const char *fn)
{
    HMODULE m = GetModuleHandleA(dll);
    if (!m) m = rexsh_host_lib(dll);
    return m ? GetProcAddress(m, fn) : NULL;
}
#define SH141(fn) host141("SHELL32.DLL", fn)
/* SHELL32 by number: where it has the Windows 95 shell */
static FARPROC shord141(unsigned o)
{
    HMODULE m; DWORD v = GetVersion();
    if (!(v & 0x80000000UL) && LOBYTE(LOWORD(v)) < 4) return NULL;
    m = GetModuleHandleA("SHELL32.DLL");
    if (!m) m = LoadLibraryA("SHELL32.DLL");
    return m ? (GetProcAddress)(m, (LPCSTR)(ULONG_PTR)o) : NULL;
}

/* ---- change notifications --------------------------------------------- */
#define E141_MEDIAINSERTED 0x20
#define E141_MEDIAREMOVED  0x40
#define E141_DRIVEREMOVED  0x80
#define E141_DRIVEADD      0x100
#define E141_DRIVES        (E141_MEDIAINSERTED | E141_MEDIAREMOVED | E141_DRIVEREMOVED | E141_DRIVEADD)
#define SRC141_NEW 0x8000                              /* SHCNRF_NewDelivery */

typedef struct { const BYTE *pidl; BOOL rec; } ENTRY141;     /* SHChangeNotifyEntry */
typedef struct REG141 { struct REG141 *next; ULONG id; HWND w; int src; LONG ev; UINT msg; int n; ENTRY141 *e; } REG141;
static REG141 *g_reg141; static ULONG g_id141; static HANDLE g_watch141;
static CRITICAL_SECTION g_cs141; static LONG volatile g_csi141;
static void lock141(void) { rexl_cs_once((long *)&g_csi141, &g_cs141); EnterCriticalSection(&g_cs141); }
static void unlock141(void) { LeaveCriticalSection(&g_cs141); }

/* a delivery in the new form: SHChangeNotification_Lock's handle */
typedef struct { DWORD magic; LONG ev; BYTE *id[2]; } NOTE141;
#define MAGIC141 0x4E584552UL

static int match141(const REG141 *r, const BYTE *a, const BYTE *b)
{
    int i;
    if (!r->n) return 1;
    for (i = 0; i < r->n; i++) {
        const BYTE *p = r->e[i].pidl;
        if (!p || !*(const WORD *)p) return 1;                 /* the desktop: everything */
        if (a && (rex_ILIsEqual(p, a) || rex_ILIsParent(p, a, !r->e[i].rec))) return 1;
        if (b && (rex_ILIsEqual(p, b) || rex_ILIsParent(p, b, !r->e[i].rec))) return 1;
    }
    return 0;
}
static void send141(LONG ev, BYTE *a, BYTE *b)
{
    struct { HWND w; int src; UINT msg; } t[32]; int n = 0, i; REG141 *r;
    lock141();
    for (r = g_reg141; r && n < 32; r = r->next)
        if ((r->ev & ev) && match141(r, a, b)) { t[n].w = r->w; t[n].src = r->src; t[n].msg = r->msg; n++; }
    unlock141();
    for (i = 0; i < n; i++) {
        if (!IsWindow(t[i].w)) continue;
        if (t[i].src & SRC141_NEW) {
            NOTE141 *q = (NOTE141 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *q);
            if (!q) continue;
            q->magic = MAGIC141; q->ev = ev; q->id[0] = a; q->id[1] = b;
            SendMessageA(t[i].w, t[i].msg, (WPARAM)q, (LPARAM)GetCurrentProcessId());
            q->magic = 0;
            HeapFree(GetProcessHeap(), 0, q);
        } else {
            BYTE *id[2]; id[0] = a; id[1] = b;
            SendMessageA(t[i].w, t[i].msg, (WPARAM)id, (LPARAM)ev);
        }
    }
}
static int drives_wanted141(void)
{
    REG141 *r; int y = 0;
    lock141();
    for (r = g_reg141; r; r = r->next) if (r->ev & E141_DRIVES) y = 1;
    unlock141();
    return y;
}
static DWORD WINAPI watch141(LPVOID p)
{
    DWORD had = GetLogicalDrives(), now, d; int i; WCHAR root[4];
    (void)p;
    while (drives_wanted141()) {
        Sleep(1500);
        now = GetLogicalDrives();
        d = now ^ had;
        for (i = 0; d && i < 26; i++) {
            BYTE *id;
            if (!(d & (1UL << i))) continue;
            root[0] = (WCHAR)('A' + i); root[1] = ':'; root[2] = '\\'; root[3] = 0;
            id = rex_SHSimpleIDListFromPath(root);
            if (now & (1UL << i)) { send141(E141_DRIVEADD, id, NULL); send141(E141_MEDIAINSERTED, id, NULL); }
            else { send141(E141_MEDIAREMOVED, id, NULL); send141(E141_DRIVEREMOVED, id, NULL); }
            if (id) rex_CoTaskMemFree(id);
        }
        had = now;
    }
    lock141(); CloseHandle(g_watch141); g_watch141 = NULL; unlock141();
    return 0;
}
REXAPI ULONG WINAPI rex_SHChangeNotifyRegister(HWND w, int src, LONG ev, UINT msg, int n, const ENTRY141 *e)
{
    typedef ULONG (WINAPI *P)(HWND, int, LONG, UINT, int, const ENTRY141 *);
    P f = (P)shord141(2); REG141 *r; int i; DWORD tid; ULONG id;
    if (f) return f(w, src, ev, msg, n, e);
    if (!w || !IsWindow(w) || n < 0 || n > 1024 || (n && !e)) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    r = (REG141 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *r + (SIZE_T)n * sizeof(ENTRY141));
    if (!r) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return 0; }
    r->w = w; r->src = src; r->ev = ev; r->msg = msg; r->n = n; r->e = (ENTRY141 *)(r + 1);
    for (i = 0; i < n; i++) { r->e[i].pidl = e[i].pidl ? rex_ILClone(e[i].pidl) : NULL; r->e[i].rec = e[i].rec; }
    lock141();
    id = r->id = ++g_id141;
    r->next = g_reg141; g_reg141 = r;
    if ((ev & E141_DRIVES) && !g_watch141) g_watch141 = CreateThread(NULL, 0, watch141, NULL, 0, &tid);
    unlock141();
    return id;
}
REXAPI ULONG WINAPI rex_SHChangeNotifyRegisterThread(int status) { (void)status; return 0; }
REXAPI BOOL WINAPI rex_SHChangeNotifyDeregister(ULONG id)
{
    typedef BOOL (WINAPI *P)(ULONG);
    P f = (P)shord141(4); REG141 **q, *r = NULL; int i;
    if (f) return f(id);
    lock141();
    for (q = &g_reg141; *q; q = &(*q)->next) if ((*q)->id == id) { r = *q; *q = r->next; break; }
    unlock141();
    if (!r) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    for (i = 0; i < r->n; i++) if (r->e[i].pidl) rex_CoTaskMemFree((LPVOID)r->e[i].pidl);
    HeapFree(GetProcessHeap(), 0, r);
    return TRUE;
}
/* an item of SHChangeNotify as an item identifier list (NULL: none) */
static BYTE *item141(UINT f, LPCVOID p, const DWORD *dw)
{
    WCHAR w[MAX_PATH];
    switch (f & 0xFF) {
    case 0: return p ? rex_ILClone((const BYTE *)p) : NULL;                        /* SHCNF_IDLIST */
    case 1: if (!p || !MultiByteToWideChar(CP_ACP, 0, (LPCSTR)p, -1, w, MAX_PATH)) return NULL;
            return rex_SHSimpleIDListFromPath(w);                                 /* SHCNF_PATHA */
    case 5: return p ? rex_SHSimpleIDListFromPath((LPCWSTR)p) : NULL;              /* SHCNF_PATHW */
    case 3: if (dw) {                                                              /* SHCNF_DWORD: SHChangeDWORDAsIDList */
                BYTE *b = (BYTE *)rex_CoTaskMemAlloc(12);
                if (b) { *(WORD *)b = 10; memcpy(b + 2, dw, 8); *(WORD *)(b + 10) = 0; }
                return b;
            }
    }
    return NULL;
}
void rexsh_sys_stale(void);                               /* shimapi50.c */
REXAPI void WINAPI rex_SHChangeNotify(LONG ev, UINT f, LPCVOID a, LPCVOID b)
{
    typedef void (WINAPI *P)(LONG, UINT, LPCVOID, LPCVOID);
    P h = (P)SH141("SHChangeNotify"); BYTE *ia, *ib = NULL; DWORD dw[2];
    if (h) { h(ev, f, a, b); return; }
    if (ev & 0x08000000L /* SHCNE_ASSOCCHANGED */) rexsh_sys_stale();
    if (!g_reg141) return;
    dw[0] = (DWORD)(ULONG_PTR)a; dw[1] = (DWORD)(ULONG_PTR)b;
    ia = item141(f, a, dw);
    if ((f & 0xFF) != 3) ib = item141(f, b, NULL);
    send141(ev, ia, ib);
    if (ia) rex_CoTaskMemFree(ia);
    if (ib) rex_CoTaskMemFree(ib);
}
REXAPI HANDLE WINAPI rex_SHChangeNotification_Lock(HANDLE h, DWORD pid, BYTE ***ids, LONG *ev)
{
    typedef HANDLE (WINAPI *P)(HANDLE, DWORD, BYTE ***, LONG *);
    P f = (P)shord141(644); NOTE141 *q = (NOTE141 *)h;
    if (f) return f(h, pid, ids, ev);
    if (!q || IsBadReadPtr(q, sizeof *q) || q->magic != MAGIC141) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    if (ids) *ids = q->id;
    if (ev) *ev = q->ev;
    return h;
}
REXAPI BOOL WINAPI rex_SHChangeNotification_Unlock(HANDLE h)
{
    typedef BOOL (WINAPI *P)(HANDLE);
    P f = (P)shord141(645);
    if (f) return f(h);
    return h != NULL;
}
REXAPI BOOL WINAPI rex_SHChangeNotifySuspendResume(BOOL s, const BYTE *p, BOOL rec, DWORD r)
{ (void)s; (void)p; (void)rec; (void)r; return TRUE; }

/* ---- IsUserAnAdmin: is the Administrators group in the token? --------- */
REXAPI BOOL WINAPI rex_IsUserAnAdmin(void)
{
    typedef BOOL (WINAPI *P)(void);
    P f = (P)SH141("IsUserAnAdmin"); SID_IDENTIFIER_AUTHORITY nt = { { 0, 0, 0, 0, 0, 5 } }; PSID s; BOOL y = FALSE;
    if (f) return f();
    if (GetVersion() & 0x80000000UL) return TRUE;               /* one user, who may do everything */
    if (!AllocateAndInitializeSid(&nt, 2, 0x20, 0x220, 0, 0, 0, 0, 0, 0, &s)) return FALSE;
    if (!rex_CheckTokenMembership(NULL, s, &y)) y = FALSE;
    FreeSid(s);
    return y;
}

/* ---- ShellMessageBox: text or caption from resources, FormatMessage's inserts ---- */
#define ISRES141(p) (((ULONG_PTR)(p) >> 16) == 0)
REXAPI int __cdecl rex_ShellMessageBoxW(HINSTANCE hi, HWND w, LPCWSTR text, LPCWSTR cap, UINT type, ...)
{
    WCHAR tb[2048], cb[256], *out = NULL; va_list v; int r = 0;
    if (ISRES141(text)) { tb[0] = 0; LoadStringW(hi, (UINT)(ULONG_PTR)text, tb, 2048); text = tb; }
    if (!cap) { cb[0] = 0; if (w) GetWindowTextW(w, cb, 256); cap = cb; }
    else if (ISRES141(cap)) { cb[0] = 0; LoadStringW(hi, (UINT)(ULONG_PTR)cap, cb, 256); cap = cb; }
    va_start(v, type);
    if (FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_STRING, text, 0, 0, (LPWSTR)&out, 0, &v) && out) {
        r = MessageBoxW(w, out, cap, type);
        LocalFree(out);
    } else r = MessageBoxW(w, text, cap, type);
    va_end(v);
    return r;
}
REXAPI int __cdecl rex_ShellMessageBoxA(HINSTANCE hi, HWND w, LPCSTR text, LPCSTR cap, UINT type, ...)
{
    char tb[2048], cb[256], *out = NULL; va_list v; int r = 0;
    if (ISRES141(text)) { tb[0] = 0; LoadStringA(hi, (UINT)(ULONG_PTR)text, tb, 2048); text = tb; }
    if (!cap) { cb[0] = 0; if (w) GetWindowTextA(w, cb, 256); cap = cb; }
    else if (ISRES141(cap)) { cb[0] = 0; LoadStringA(hi, (UINT)(ULONG_PTR)cap, cb, 256); cap = cb; }
    va_start(v, type);
    if (FormatMessageA(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_STRING, text, 0, 0, (LPSTR)&out, 0, &v) && out) {
        r = MessageBoxA(w, out, cap, type);
        LocalFree(out);
    } else r = MessageBoxA(w, text, cap, type);
    va_end(v);
    return r;
}

/* ---- drives and files --------------------------------------------------- */
REXAPI int WINAPI rex_DriveType(int d)
{
    char r[4];
    if (d < 0 || d > 25) return DRIVE_NO_ROOT_DIR;
    r[0] = (char)('A' + d); r[1] = ':'; r[2] = '\\'; r[3] = 0;
    return (int)GetDriveTypeA(r);
}
REXAPI int WINAPI rex_RealDriveType(int d, BOOL net) { (void)net; return rex_DriveType(d); }
REXAPI int WINAPI rex_InvalidateDriveType(int d) { (void)d; return 0; }
REXAPI BOOL WINAPI rex_IsLFNDriveW(LPCWSTR p)
{
    WCHAR r[MAX_PATH]; DWORD mx = 0; int i = 0, n = 0;
    if (p && p[0] && p[1] == ':') { r[0] = p[0]; r[1] = ':'; r[2] = '\\'; r[3] = 0; }
    else if (p && p[0] == '\\' && p[1] == '\\') {
        for (i = 0; p[i] && i < MAX_PATH - 2; i++) { if (p[i] == '\\' && ++n == 4) break; r[i] = p[i]; }
        r[i++] = '\\'; r[i] = 0;
    } else r[0] = 0;
    return GetVolumeInformationW(r[0] ? r : NULL, NULL, 0, NULL, &mx, NULL, NULL, 0) && mx > 12;
}
REXAPI BOOL WINAPI rex_IsLFNDriveA(LPCSTR p)
{
    WCHAR w[MAX_PATH];
    if (!p) return rex_IsLFNDriveW(NULL);
    if (!MultiByteToWideChar(CP_ACP, 0, p, -1, w, MAX_PATH)) return FALSE;
    return rex_IsLFNDriveW(w);
}
REXAPI BOOL WINAPI rex_Win32CreateDirectory(LPCWSTR p, LPSECURITY_ATTRIBUTES sa) { return CreateDirectoryW(p, sa); }
REXAPI BOOL WINAPI rex_Win32RemoveDirectory(LPCWSTR p) { return RemoveDirectoryW(p); }
REXAPI BOOL WINAPI rex_Win32DeleteFile(LPCWSTR p) { return DeleteFileW(p); }
REXAPI BOOL WINAPI rex_PathIsExe(LPCWSTR p)
{
    static const WCHAR *const x[] = { L".exe", L".com", L".bat", L".cmd", L".pif", L".lnk", L".scr" }; int i;
    const WCHAR *d = NULL;
    if (!p) return FALSE;
    for (; *p; p++) { if (*p == '.') d = p; if (*p == '\\' || *p == '/') d = NULL; }
    if (d) for (i = 0; i < (int)(sizeof x / sizeof x[0]); i++) if (!lstrcmpiW(d, x[i])) return TRUE;
    return FALSE;
}
REXAPI void WINAPI rex_PathQualify(LPWSTR p)
{
    WCHAR f[MAX_PATH], *q;
    if (p && GetFullPathNameW(p, MAX_PATH, f, &q)) lstrcpyW(p, f);
}
REXAPI BOOL WINAPI rex_PathGetShortPath(LPWSTR p)
{
    WCHAR s[MAX_PATH]; DWORD n = rex_GetShortPathNameW(p, s, MAX_PATH);
    if (n && n < MAX_PATH) { lstrcpyW(p, s); return TRUE; }
    return FALSE;
}
/* PathResolve: PRF_VERIFYEXISTS 1, PRF_TRYPROGRAMEXTENSIONS 3, PRF_FIRSTDIRDEF 4 */
REXAPI int WINAPI rex_PathResolve(LPWSTR p, LPCWSTR *dirs, UINT fl)
{
    static const WCHAR *const x[] = { L"", L".lnk", L".pif", L".com", L".exe", L".bat", L".cmd" };
    WCHAR f[MAX_PATH], *q; int i, sep = 0, k; const WCHAR *c;
    if (!p) return FALSE;
    for (c = p; *c; c++) if (*c == '\\' || *c == ':') sep = 1;
    for (i = 0; i < ((fl & 2) ? 7 : 1); i++) {
        for (k = 0; !sep && dirs && dirs[k]; k++) {
            if (lstrlenW(dirs[k]) + lstrlenW(p) + 7 >= MAX_PATH) continue;
            lstrcpyW(f, dirs[k]); if (f[0] && f[lstrlenW(f) - 1] != '\\') lstrcatW(f, L"\\"); lstrcatW(f, p); lstrcatW(f, x[i]);
            if (GetFileAttributesW(f) != 0xFFFFFFFFUL) { lstrcpyW(p, f); return TRUE; }
        }
        if (lstrlenW(p) + 5 >= MAX_PATH) return FALSE;
        if (sep) {
            WCHAR t[MAX_PATH]; lstrcpyW(t, p); lstrcatW(t, x[i]);
            if (GetFullPathNameW(t, MAX_PATH, f, &q) && GetFileAttributesW(f) != 0xFFFFFFFFUL) { lstrcpyW(p, f); return TRUE; }
        } else if (SearchPathW(NULL, p, i ? x[i] : NULL, MAX_PATH, f, &q)) { lstrcpyW(p, f); return TRUE; }
    }
    if (!(fl & 1) && sep) { rex_PathQualify(p); return TRUE; }
    return FALSE;
}
REXAPI BOOL WINAPI rex_PathMakeUniqueName(LPWSTR buf, DWORD cap, LPCWSTR shrt, LPCWSTR lng, LPCWSTR dir)
{
    const WCHAR *src = lng ? lng : shrt, *dot = NULL, *q; WCHAR base[MAX_PATH], full[MAX_PATH]; int n, i, k;
    if (!buf || !src) return FALSE;
    if (shrt && dir && !rex_IsLFNDriveW(dir)) src = shrt;
    for (q = src; *q; q++) if (*q == '.') dot = q;
    k = dot ? (int)(dot - src) : lstrlenW(src);
    if (k >= MAX_PATH - 20) return FALSE;
    for (i = 0; i < k; i++) base[i] = src[i];
    base[k] = 0;
    for (n = 1; n < 1000; n++) {
        lstrcpyW(full, dir ? dir : L"");
        if (full[0] && full[lstrlenW(full) - 1] != '\\') lstrcatW(full, L"\\");
        if (lstrlenW(full) + k + lstrlenW(dot ? dot : L"") + 8 >= MAX_PATH) return FALSE;
        if (src == shrt && k > 5) base[5] = 0;                             /* 8.3: five letters and the number */
        wsprintfW(full + lstrlenW(full), L"%s%s%d%s", base, src == shrt ? L"" : L" (", n, src == shrt ? L"" : L")");
        lstrcatW(full, dot ? dot : L"");
        if (GetFileAttributesW(full) == 0xFFFFFFFFUL) {
            if ((DWORD)lstrlenW(full) + 1 > cap) return FALSE;
            lstrcpyW(buf, full);
            return TRUE;
        }
    }
    return FALSE;
}
REXAPI BOOL WINAPI rex_PathYetAnotherMakeUniqueName(LPWSTR buf, LPCWSTR dir, LPCWSTR shrt, LPCWSTR lng)
{
    WCHAR f[MAX_PATH]; const WCHAR *s = lng ? lng : shrt;
    if (!buf || !dir || !s || lstrlenW(dir) + lstrlenW(s) + 2 >= MAX_PATH) return FALSE;
    lstrcpyW(f, dir); if (f[0] && f[lstrlenW(f) - 1] != '\\') lstrcatW(f, L"\\"); lstrcatW(f, s);
    if (GetFileAttributesW(f) == 0xFFFFFFFFUL) { lstrcpyW(buf, f); return TRUE; }
    return rex_PathMakeUniqueName(buf, MAX_PATH, shrt, lng, dir);
}
REXAPI LPWSTR WINAPI rex_PathBuildRootW(LPWSTR r, int d)
{ if (r && d >= 0 && d < 26) { r[0] = (WCHAR)('A' + d); r[1] = ':'; r[2] = '\\'; r[3] = 0; } return r; }
REXAPI LPSTR WINAPI rex_PathBuildRootA(LPSTR r, int d)
{ if (r && d >= 0 && d < 26) { r[0] = (char)('A' + d); r[1] = ':'; r[2] = '\\'; r[3] = 0; } return r; }
/* a path shortened with "..." to dx pixels: "C:\\Program Fi...\\file.txt",
 * "...file.txt" when only the name fits, "...fil..." when not even that does */
static int width141(HDC dc, const WCHAR *s, int n) { SIZE z; z.cx = 0; GetTextExtentPointW(dc, s, n, &z); return (int)z.cx; }
REXAPI BOOL WINAPI rex_PathCompactPathW(HDC dc, LPWSTR p, UINT dx)
{
    HDC own = NULL; WCHAR b[MAX_PATH + 8]; int n, f, k, m; BOOL r = TRUE;
    if (!p) return FALSE;
    n = lstrlenW(p);
    if (n >= MAX_PATH) return FALSE;
    if (!dc) dc = own = CreateCompatibleDC(NULL);
    if (width141(dc, p, n) > (int)dx) {
        for (f = n; f > 0 && p[f - 1] != '\\' && p[f - 1] != '/'; f--) ;
        if (f > 0) f--;                                       /* the name with its backslash */
        for (k = f; k > 0; k--) {
            memcpy(b, p, k * sizeof(WCHAR)); lstrcpyW(b + k, L"..."); lstrcatW(b, p + f);
            if (width141(dc, b, lstrlenW(b)) <= (int)dx) break;
        }
        if (k == 0) {
            if (p[f] == '\\' || p[f] == '/') f++;
            lstrcpyW(b, L"..."); lstrcatW(b, p + f);
            m = lstrlenW(b);
            if (width141(dc, b, m) > (int)dx) {
                while (m > 3) { b[--m] = 0; memcpy(b + m, L"...", 4 * sizeof(WCHAR)); if (width141(dc, b, m + 3) <= (int)dx) break; }
                r = m > 3;
            }
        }
        lstrcpyW(p, b);
    }
    if (own) DeleteDC(own);
    return r;
}
REXAPI BOOL WINAPI rex_PathCompactPathA(HDC dc, LPSTR p, UINT dx)
{
    WCHAR w[MAX_PATH + 8]; BOOL r;
    if (!p || !MultiByteToWideChar(CP_ACP, 0, p, -1, w, MAX_PATH)) return FALSE;
    r = rex_PathCompactPathW(dc, w, dx);
    WideCharToMultiByte(CP_ACP, 0, w, -1, p, MAX_PATH, NULL, NULL);
    return r;
}
/* NT 3.x's SHELL32 has DoEnvironmentSubst, under its name only (the later number is 53) */
REXAPI DWORD WINAPI rex_DoEnvironmentSubstW(LPWSTR s, UINT n)
{
    typedef DWORD (WINAPI *P)(LPWSTR, UINT);
    P f = (P)SH141("DoEnvironmentSubstW");
    if (f) return f(s, n);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return MAKELONG(n, FALSE);
}
/* the path in a control, shortened with "..." to its width */
REXAPI void WINAPI rex_PathSetDlgItemPathW(HWND d, int id, LPCWSTR p)
{
    HWND c = GetDlgItem(d, id); WCHAR b[MAX_PATH]; HDC dc; HFONT f, o = NULL; RECT r; int i;
    if (!c) return;
    for (i = 0; p && p[i] && i < MAX_PATH - 1; i++) b[i] = p[i];
    b[i] = 0;
    dc = GetDC(d);
    if (dc) {
        f = (HFONT)SendMessageA(c, WM_GETFONT, 0, 0);
        if (f) o = (HFONT)SelectObject(dc, f);
        GetClientRect(c, &r);
        rex_PathCompactPathW(dc, b, (UINT)(r.right - r.left));
        if (o) SelectObject(dc, o);
        ReleaseDC(d, dc);
    }
    SetWindowTextW(c, b);
}
REXAPI void WINAPI rex_PathSetDlgItemPathA(HWND d, int id, LPCSTR p)
{ WCHAR w[MAX_PATH]; w[0] = 0; if (p) MultiByteToWideChar(CP_ACP, 0, p, -1, w, MAX_PATH); rex_PathSetDlgItemPathW(d, id, w); }
REXAPI BOOL WINAPI rex_PathFindOnPathW(LPWSTR file, LPCWSTR *dirs)
{ return rex_PathResolve(file, dirs, 1); }
REXAPI BOOL WINAPI rex_PathFindOnPathA(LPSTR file, LPCSTR *dirs)
{
    WCHAR w[MAX_PATH], dw[8][MAX_PATH]; const WCHAR *pd[9]; int i = 0;
    if (!file || !MultiByteToWideChar(CP_ACP, 0, file, -1, w, MAX_PATH)) return FALSE;
    for (; dirs && dirs[i] && i < 8; i++) { MultiByteToWideChar(CP_ACP, 0, dirs[i], -1, dw[i], MAX_PATH); pd[i] = dw[i]; }
    pd[i] = NULL;
    if (!rex_PathResolve(w, pd, 1)) return FALSE;
    return WideCharToMultiByte(CP_ACP, 0, w, -1, file, MAX_PATH, NULL, NULL) != 0;
}
/* "file,index" -> the file name in place, the index returned */
REXAPI int WINAPI rex_PathParseIconLocationW(LPWSTR p)
{
    WCHAR *c; int n = 0, neg = 0, k;
    if (!p) return 0;
    for (c = p; *c && *c != ','; c++) ;
    if (*c) {
        *c++ = 0;
        while (*c == ' ') c++;
        if (*c == '-') { neg = 1; c++; }
        while (*c >= '0' && *c <= '9') n = n * 10 + (*c++ - '0');
        if (neg) n = -n;
    }
    if (p[0] == '"') { for (k = 0; p[k + 1] && p[k + 1] != '"'; k++) p[k] = p[k + 1]; p[k] = 0; }
    for (k = lstrlenW(p); k > 0 && p[k - 1] == ' '; k--) p[k - 1] = 0;
    return n;
}
REXAPI int WINAPI rex_PathParseIconLocationA(LPSTR p)
{
    WCHAR w[MAX_PATH]; int n;
    if (!p || !MultiByteToWideChar(CP_ACP, 0, p, -1, w, MAX_PATH)) return 0;
    n = rex_PathParseIconLocationW(w);
    WideCharToMultiByte(CP_ACP, 0, w, -1, p, MAX_PATH, NULL, NULL);
    return n;
}

/* ---- Shell_MergeMenus --------------------------------------------------- */
#define MM141_ADDSEPARATOR 1
#define MM141_SUBMENUSHAVEIDS 2
REXAPI UINT WINAPI rex_Shell_MergeMenus(HMENU dst, HMENU src, UINT at, UINT adj, UINT adjmax, ULONG fl)
{
    typedef UINT (WINAPI *P)(HMENU, HMENU, UINT, UINT, UINT, ULONG);
    P f = (P)shord141(67); int i, n, added = 0; UINT top = adj;
    if (f) return f(dst, src, at, adj, adjmax, fl);
    if (!dst || !src) return adj;
    n = GetMenuItemCount(dst);
    if ((int)at > n || (int)at < 0) at = (UINT)n;
    for (i = GetMenuItemCount(src) - 1; i >= 0; i--) {
        char t[256]; UINT st = GetMenuState(src, (UINT)i, MF_BYPOSITION), id; HMENU sub = GetSubMenu(src, i);
        t[0] = 0; GetMenuStringA(src, (UINT)i, t, sizeof t, MF_BYPOSITION);
        if (sub) {
            HMENU m = CreatePopupMenu(); UINT r;
            if (!m) continue;
            r = rex_Shell_MergeMenus(m, sub, 0, adj, adjmax, fl & MM141_SUBMENUSHAVEIDS);
            if (r > top) top = r;
            InsertMenuA(dst, at, MF_BYPOSITION | MF_POPUP | MF_STRING | (st & (MF_GRAYED | MF_DISABLED) & 0xFF), (UINT)(ULONG_PTR)m, t);
            added = 1;
        } else if (st & MF_SEPARATOR) {
            if (added) InsertMenuA(dst, at, MF_BYPOSITION | MF_SEPARATOR, 0, NULL);
        } else {
            id = GetMenuItemID(src, i) + adj;
            if (id > adjmax) continue;
            InsertMenuA(dst, at, MF_BYPOSITION | MF_STRING | (st & (MF_GRAYED | MF_DISABLED | MF_CHECKED | MF_MENUBARBREAK | MF_MENUBREAK)), id, t);
            if (id + 1 > top) top = id + 1;
            added = 1;
        }
    }
    if (added && (fl & MM141_ADDSEPARATOR) && at > 0 && !(GetMenuState(dst, at - 1, MF_BYPOSITION) & MF_SEPARATOR))
        InsertMenuA(dst, at, MF_BYPOSITION | MF_SEPARATOR, 0, NULL);
    return top;
}

/* ---- small things ------------------------------------------------------- */
REXAPI BOOL WINAPI rex_GUIDFromStringW(LPCWSTR s, GUID *g) { return s && g && rex_CLSIDFromString(s, g) == 0; }
REXAPI BOOL WINAPI rex_GUIDFromStringA(LPCSTR s, GUID *g)
{ WCHAR w[64]; return s && MultiByteToWideChar(CP_ACP, 0, s, -1, w, 64) && rex_GUIDFromStringW(w, g); }
REXAPI BYTE *WINAPI rex_ILGlobalClone(const BYTE *p)
{
    UINT n = p ? rex_ILGetSize(p) : 0; BYTE *q = n ? (BYTE *)HeapAlloc(GetProcessHeap(), 0, n) : NULL;
    if (q) memcpy(q, p, n);
    return q;
}
REXAPI void WINAPI rex_ILGlobalFree(BYTE *p) { if (p) HeapFree(GetProcessHeap(), 0, p); }
/* an item identifier list in a stream: a USHORT size and the bytes */
typedef struct { HRESULT (WINAPI *q)(void *, const GUID *, void **); ULONG (WINAPI *a)(void *); ULONG (WINAPI *r)(void *);
                 HRESULT (WINAPI *Read)(void *, void *, ULONG, ULONG *); HRESULT (WINAPI *Write)(void *, const void *, ULONG, ULONG *); } STV141;
typedef struct { const STV141 *v; } ST141;
REXAPI HRESULT WINAPI rex_ILLoadFromStream(ST141 *s, BYTE **p)
{
    WORD n = 0; ULONG got = 0; HRESULT hr; BYTE *b;
    if (!s || !p) return E_INVALIDARG;
    if (*p) { rex_CoTaskMemFree(*p); *p = NULL; }
    hr = s->v->Read(s, &n, 2, &got);
    if (hr < 0 || got != 2) return E_FAIL;
    if (!n) return S_OK;
    b = (BYTE *)rex_CoTaskMemAlloc(n);
    if (!b) return E_OUTOFMEMORY;
    hr = s->v->Read(s, b, n, &got);
    if (hr < 0 || got != n) { rex_CoTaskMemFree(b); return E_FAIL; }
    *p = b;
    return S_OK;
}
REXAPI HRESULT WINAPI rex_ILSaveToStream(ST141 *s, const BYTE *p)
{
    WORD n = (WORD)(p ? rex_ILGetSize(p) : 0); ULONG put = 0; HRESULT hr;
    if (!s) return E_INVALIDARG;
    hr = s->v->Write(s, &n, 2, &put);
    if (hr >= 0 && n) hr = s->v->Write(s, p, n, &put);
    return hr;
}
REXAPI BOOL WINAPI rex_ILGetDisplayName(const BYTE *p, LPWSTR out)
{
    WCHAR f[MAX_PATH], *q;
    if (!p || !out || !rex_SHGetPathFromIDListW(p, f)) return FALSE;
    for (q = f + lstrlenW(f); q > f && q[-1] != '\\'; q--) ;
    lstrcpyW(out, *q ? q : f);
    return TRUE;
}
REXAPI void WINAPI rex_SHUpdateImageA(LPCSTR n, int i, UINT f, int k) { (void)n; (void)i; (void)f; (void)k; }
REXAPI void WINAPI rex_SHUpdateImageW(LPCWSTR n, int i, UINT f, int k) { (void)n; (void)i; (void)f; (void)k; }
REXAPI int WINAPI rex_SHHandleUpdateImage(const BYTE *p) { (void)p; return -1; }
REXAPI void WINAPI rex_SHFlushSFCache(void) { }
