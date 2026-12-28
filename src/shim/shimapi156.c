/*
 * RetroExtender - REXSHIM batch 156: the Explorer's Open and Save dialogs on
 * Windows NT 3.x
 *
 * Copyright (C) 2026 Retro Driver Consortium; initial development by ages2001
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License version 2 as published
 * by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY
 * or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
 * for more details.
 *
 * GetOpenFileName / GetSaveFileName with OFN_EXPLORER, or without a hook and
 * template of the old kind, show the dialog of Windows 95 and later: "Look
 * in", a tool bar, a list with the files' own small icons, long names.  NT
 * 3.x's COMDLG32 has only the dialog of Windows 3.1.  This one is made of the
 * common controls RetroExtender brings (RXCOMCTL.DLL); where they cannot be
 * loaded the system's dialog is used (shimapi155.c).
 *
 * For the program it is the dialog it knows: the control numbers of dlgs.h,
 * the hook as the procedure of a child dialog (with the program's template or
 * an empty one, placed around stc32 or below), CDN_* notifications, CDM_*
 * messages, the list inside a "SHELLDLL_DefView" window.
 */
#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "../common/rexlegacy.h"

#define REXAPI

/* ---- the common controls' numbers and structures (the compilers' headers differ) ---- */
typedef struct { UINT mask; int iItem, iSubItem; UINT state, stateMask; LPWSTR pszText; int cchTextMax, iImage; LPARAM lParam; int iIndent; } LVI156;
typedef struct { UINT mask; int fmt, cx; LPWSTR pszText; int cchTextMax, iSubItem; } LVC156;
typedef struct { NMHDR hdr; int iItem, iSubItem; UINT uNewState, uOldState, uChanged; POINT ptAction; LPARAM lParam; } NMLV156;
typedef struct { NMHDR hdr; LVI156 item; } NMDI156;
typedef struct { int iBitmap, idCommand; BYTE fsState, fsStyle, pad[2]; DWORD_PTR dwData; INT_PTR iString; } TBB156;
typedef struct { NMHDR hdr; LPWSTR lpszText; WCHAR szText[80]; HINSTANCE hinst; UINT uFlags; } TTT156;
#define LVM_(n) (0x1000 + (n))
#define LVM_SETIL156      LVM_(3)
#define LVM_COUNT156      LVM_(4)
#define LVM_CLEAR156      LVM_(9)
#define LVM_NEXT156       LVM_(12)
#define LVM_SHOW156       LVM_(19)
#define LVM_COLW156       LVM_(30)
#define LVM_STATE156      LVM_(43)
#define LVM_GETSTATE156   LVM_(44)
#define LVM_NSEL156       LVM_(50)
#define LVM_INSERT156     LVM_(77)
#define LVM_INSCOL156     LVM_(97)
#define LVM_SETTEXT156    LVM_(116)
#define LVM_EDIT156       LVM_(118)
#define LVS_LIST156 3
#define LVS_REPORT156 1

/* dlgs.h */
enum { E_NAME = 0x480, C_NAME = 0x47C, C_TYPE = 0x470, C_LOOK = 0x471, L_OLD = 0x460, L_VIEW = 0x461, S_BAR = 0x440, S_TYPE = 0x441, S_NAME = 0x442, S_LOOK = 0x443,
       X_RO = 0x410, B_HELP = 0x40E, T_BAR = 0x4A0, S_AREA = 0x45F };
enum { TB_UP = 0xA001, TB_NEW = 0xA002, TB_LIST = 0xA00B, TB_DETAILS = 0xA00C };
#define CDN_INITDONE_    ((UINT)-601)
#define CDN_SELCHANGE_   ((UINT)-602)
#define CDN_FOLDERCHANGE_ ((UINT)-603)
#define CDN_HELP_        ((UINT)-605)
#define CDN_FILEOK_      ((UINT)-606)
#define CDN_TYPECHANGE_  ((UINT)-607)
#define CDM_FIRST_       (WM_USER + 100)
#define EXPL_   0x00080000UL
#define LISTMAX 4000

typedef struct { WCHAR *name, *show; DWORD attr, size; FILETIME t; int icon; BYTE dir; } E156;
typedef struct { WCHAR path[MAX_PATH], text[96]; int indent, icon; } L156;
typedef struct {
    OPENFILENAMEW *o;                 /* the request in its W form              */
    void *orig; int ansi;             /* the program's own structure            */
    int save, multi, details, col, down, ready, noedit;
    LPWSTR *place; int nplace;        /* folders the program added to the list of "Look in" (IFileDialog::AddPlace) */
    int lent;                         /* height the list gave away (fit156) */
    int around, cw, ch;               /* the child dialog lies around the controls; the client size they are laid out for */
    HWND dlg, view, list, bar, child; HBITMAP barpic;
    HANDLE il;                        /* the system image list                  */
    WCHAR dir[MAX_PATH];              /* "" = My Computer; no '\' at the end but a root's */
    WCHAR spec[MAX_PATH], defext[16];
    E156 *e; int n, cap;
    L156 *look; int nlook;
    struct { WCHAR ext[12], type[48]; int icon; } x[64]; int nx;
    DWORD err;
} FD156;

HBRUSH rexsh_look3d(UINT m, HDC dc, HWND ctl);                                       /* shimapi145.c: the colours of a dialog of Windows 95 */
int rexsh_sys_icon(int res, int sm, HANDLE *il);                                     /* shimapi50.c: a picture of REXSHIM's own in the system image list */
DWORD_PTR WINAPI rex_SHGetFileInfoW(LPCWSTR in, DWORD a, SHFILEINFOW *s, UINT cb, UINT fl);
HRESULT WINAPI rex_SHGetFolderPathW(HWND w, int csidl, HANDLE tok, DWORD fl, LPWSTR out);
HANDLE WINAPI rex_FindFirstFileW(LPCWSTR p, WIN32_FIND_DATAW *d);                   /* shimapi90.c: long names on 8.3 drives */
BOOL WINAPI rex_FindNextFileW(HANDLE h, WIN32_FIND_DATAW *d);
BOOL WINAPI rex_FindClose(HANDLE h);
DWORD WINAPI rex_GetFileAttributesW(LPCWSTR p);
DWORD WINAPI rex_GetFullPathNameW(LPCWSTR f, DWORD cap, LPWSTR out, LPWSTR *part);       /* shimapi26.c */
BOOL WINAPI rex_CreateDirectoryW(LPCWSTR p, LPSECURITY_ATTRIBUTES sa);
BOOL WINAPI rex_MoveFileW(LPCWSTR a, LPCWSTR b);
BOOL WINAPI rex_SetCurrentDirectoryW(LPCWSTR p);
const WCHAR *rexsh_lfn_long(const WCHAR *in, WCHAR *out, int cap);                    /* shimapi90.c */
INT_PTR WINAPI rex_DialogBoxIndirectParamW(HINSTANCE hi, LPCDLGTEMPLATEW t, HWND par, DLGPROC p, LPARAM l);
BOOL WINAPI rex_EndDialog(HWND h, INT_PTR result);      /* (the loop of a dialog shown by it runs in shimapi25.c on NT 3.x: the system's would only hide the dialog) */
HWND WINAPI rex_CreateDialogIndirectParamA(HINSTANCE hi, LPCDLGTEMPLATEA t, HWND par, DLGPROC p, LPARAM l);
HWND WINAPI rex_CreateDialogIndirectParamW(HINSTANCE hi, LPCDLGTEMPLATEW t, HWND par, DLGPROC p, LPARAM l);
LONG WINAPI rex_SetWindowLongA(HWND h, int i, LONG v);
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);

static WCHAR up156(WCHAR c) { return c >= 'a' && c <= 'z' ? (WCHAR)(c - 32) : c >= 0xE0 && c <= 0xFE && c != 0xF7 ? (WCHAR)(c - 32) : c; }
static int cmp156(const WCHAR *a, const WCHAR *b)
{
    while (*a && up156(*a) == up156(*b)) { a++; b++; }
    return (int)up156(*a) - (int)up156(*b);
}
static void cpy156(WCHAR *d, const WCHAR *s, int cap) { int i; for (i = 0; s && s[i] && i < cap - 1; i++) d[i] = s[i]; d[i] = 0; }
static WCHAR *dup156(const WCHAR *s) { WCHAR *d = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)(lstrlenW(s) + 1) * sizeof(WCHAR)); if (d) lstrcpyW(d, s); return d; }
static int isroot156(const WCHAR *p) { return p[0] && p[1] == ':' && (!p[2] || (p[2] == '\\' && !p[3])); }
static void join156(WCHAR *o, const WCHAR *dir, const WCHAR *name)
{
    int n = lstrlenW(dir);
    if (n + lstrlenW(name) + 2 > MAX_PATH) { o[0] = 0; return; }
    lstrcpyW(o, dir);
    if (n && o[n - 1] != '\\') { o[n++] = '\\'; o[n] = 0; }
    lstrcpyW(o + n, name);
}
static void trim156(WCHAR *p) { int n = lstrlenW(p); while (n > 3 && p[n - 1] == '\\') p[--n] = 0; if (n == 2 && p[1] == ':') { p[2] = '\\'; p[3] = 0; } }
static int match1_156(const WCHAR *p, const WCHAR *s)
{
    for (; *p; p++, s++) {
        if (*p == '*') { while (*p == '*') p++; if (!*p) return 1; for (; *s; s++) if (match1_156(p, s)) return 1; return 0; }
        if (!*s || (*p != '?' && up156(*p) != up156(*s))) return 0;
    }
    return !*s;
}
/* a name against "*.bmp;*.gif": "*.*" is every name */
static int match156(const WCHAR *spec, const WCHAR *name)
{
    WCHAR one[MAX_PATH]; int k;
    if (!spec[0]) return 1;
    while (*spec) {
        while (*spec == ' ' || *spec == ';') spec++;
        for (k = 0; *spec && *spec != ';' && k < MAX_PATH - 1; ) one[k++] = *spec++;
        while (k && one[k - 1] == ' ') k--;
        one[k] = 0;
        if (k && (!cmp156(one, L"*.*") || !cmp156(one, L"*") || match1_156(one, name))) return 1;
    }
    return 0;
}

/* ---- the common controls ---- */
static HMODULE g_cc156;
HINSTANCE rexsh_ccinst(const WCHAR *c);              /* shimapi25.c: where the system has a COMCTL32 too, its list would not know our pictures (NT 3.51 with COMCTL32 5.81: a list without icons) */
static LRESULT CALLBACK defview156(HWND h, UINT m, WPARAM w, LPARAM l);
static FARPROC cc156(const char *fn) { return g_cc156 ? GetProcAddress(g_cc156, fn) : NULL; }
static LRESULT CALLBACK nameproc156(HWND h, UINT m, WPARAM w, LPARAM l);
static int nt3_156(void) { DWORD v = GetVersion(); return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3; }
int rexsh_cc_ready(void)
{
    typedef HMODULE (WINAPI *ND)(LPCSTR); typedef BOOL (WINAPI *ICX)(const DWORD *);
    static int st; ICX icx; WNDCLASSW wc; DWORD ic[2];
    if (st) return st > 0;
    g_cc156 = GetModuleHandleA("RXCOMCTL.DLL");
    if (!g_cc156) { HMODULE core = GetModuleHandleA("REXCORE.DLL"); ND nd = core ? (ND)GetProcAddress(core, "RexNeedDll") : NULL; if (nd) g_cc156 = nd("RXCOMCTL.DLL"); }
    icx = (ICX)cc156("InitCommonControlsEx");
    st = icx ? 1 : -1;
    rexsh_trace("dialogs of Windows 95: common controls", NULL, (DWORD)(ULONG_PTR)g_cc156, (DWORD)st);
    if (!icx) return 0;
    ic[0] = 8; ic[1] = 0x0F;                             /* list, tree, bar, tab classes */
    icx(ic);
    if (!nt3_156()) return 1;                            /* (a real shell has a "SHELLDLL_DefView" of its own, its Open dialog needs it) */
    memset(&wc, 0, sizeof wc);
    wc.style = CS_GLOBALCLASS; wc.lpfnWndProc = defview156; wc.hInstance = GetModuleHandleA("REXSHIM.DLL"); wc.hCursor = LoadCursorA(NULL, IDC_ARROW); wc.lpszClassName = L"SHELLDLL_DefView"; wc.cbWndExtra = sizeof(void *);
    RegisterClassW(&wc);
    wc.lpfnWndProc = nameproc156; wc.hCursor = NULL; wc.lpszClassName = L"RexFileName"; wc.cbWndExtra = 0;
    RegisterClassW(&wc);
    return 1;
}
#ifdef _WIN64
#define SETP156(h, v) SetWindowLongPtrW(h, 0, (LONG_PTR)(v))
#define GETP156(h) ((HWND)GetWindowLongPtrW(h, 0))
#define RESULT156(h, v) SetWindowLongPtrW(h, DWLP_MSGRESULT, (LONG_PTR)(v))
#else
#define SETP156(h, v) SetWindowLongA(h, 0, (LONG)(v))
#define GETP156(h) ((HWND)GetWindowLongA(h, 0))
#define RESULT156(h, v) SetWindowLongA(h, DWL_MSGRESULT, (LONG)(v))
#endif
static void view156(HWND list, int style)
{
    LONG s = GetWindowLongA(list, GWL_STYLE);
    if ((s & 3) != style) rex_SetWindowLongA(list, GWL_STYLE, (s & ~3L) | style);      /* (with WM_STYLECHANGED, shimapi80.c) */
}
/* the window Windows shows the files in: its list is the first child, its
 * commands are the shell view's (0x7029 icons ... 0x702C details) */
static LRESULT CALLBACK defview156(HWND h, UINT m, WPARAM w, LPARAM l)
{
    HWND list = GETP156(h);
    switch (m) {
    case WM_SIZE: if (list) MoveWindow(list, 0, 0, LOWORD(l), HIWORD(l), TRUE); return 0;
    case WM_SETFOCUS: if (list) SetFocus(list); return 0;
    case WM_NOTIFY: return SendMessageW(GetParent(h), WM_NOTIFY, L_VIEW, l);
    case WM_COMMAND:
        if (list && LOWORD(w) >= 0x7029 && LOWORD(w) <= 0x702D) { static const BYTE st[] = { 0, 2, 3, 1, 0 }; view156(list, st[LOWORD(w) - 0x7029]); return 0; }
        break;
    }
    return DefWindowProcW(h, m, w, l);
}

/* ---- the folder's contents ---- */
static void clear156(FD156 *d)
{
    int i;
    for (i = 0; i < d->n; i++) { if (d->e[i].show && d->e[i].show != d->e[i].name) HeapFree(GetProcessHeap(), 0, d->e[i].show); if (d->e[i].name) HeapFree(GetProcessHeap(), 0, d->e[i].name); }
    d->n = 0;
}
static E156 *add156(FD156 *d, const WCHAR *name)
{
    E156 *e;
    if (d->n == d->cap) {
        E156 *q = (E156 *)(d->e ? HeapReAlloc(GetProcessHeap(), 0, d->e, (SIZE_T)(d->cap + 128) * sizeof *q) : HeapAlloc(GetProcessHeap(), 0, 128 * sizeof *q));
        if (!q) return NULL;
        d->e = q; d->cap += 128;
    }
    e = &d->e[d->n]; memset(e, 0, sizeof *e);
    e->name = dup156(name); if (!e->name) return NULL;
    e->show = e->name; d->n++;
    return e;
}
static const WCHAR *ext156(const WCHAR *n) { const WCHAR *e = NULL; for (; *n; n++) if (*n == '.') e = n; else if (*n == '\\') e = NULL; return e ? e : n; }
/* icon and type name: asked once for each kind of file; programs, icons and
 * shortcuts have their own */
static int kind156(FD156 *d, const E156 *e, WCHAR *type, int cap)
{
    SHFILEINFOW s; WCHAR p[MAX_PATH]; const WCHAR *x = e->dir ? L"\\" : ext156(e->name); int i, own;
    own = !e->dir && (!cmp156(x, L".exe") || !cmp156(x, L".ico") || !cmp156(x, L".lnk") || !cmp156(x, L".cur"));
    if (!own) for (i = 0; i < d->nx; i++) if (!cmp156(d->x[i].ext, x)) { if (type) cpy156(type, d->x[i].type, cap); return d->x[i].icon; }
    memset(&s, 0, sizeof s); join156(p, d->dir, e->name);
    rex_SHGetFileInfoW(p, e->dir ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL, &s, sizeof s, SHGFI_SYSICONINDEX | SHGFI_SMALLICON | SHGFI_TYPENAME | (own ? 0 : SHGFI_USEFILEATTRIBUTES));
    if (type) cpy156(type, s.szTypeName, cap);
    if (!own && d->nx < 64 && lstrlenW(x) < 12) { lstrcpyW(d->x[d->nx].ext, x); cpy156(d->x[d->nx].type, s.szTypeName, 48); d->x[d->nx].icon = s.iIcon; d->nx++; }
    return s.iIcon;
}
static int g_col156, g_down156; static FD156 *g_sort156;
static int order156(const E156 *a, const E156 *b)
{
    int r = 0;
    if (a->dir != b->dir) return a->dir ? -1 : 1;
    if (g_col156 == 1) r = a->size < b->size ? -1 : a->size > b->size;
    else if (g_col156 == 2) r = cmp156(ext156(a->name), ext156(b->name));
    else if (g_col156 == 3) r = (int)CompareFileTime(&a->t, &b->t);
    if (!r) r = cmp156(a->name, b->name);
    return g_down156 ? -r : r;
}
static void sort156(FD156 *d)                             /* a merge sort in place of qsort: the C library's is not REXSHIM's */
{
    E156 *t; int w, i, j, k, a, b;
    g_col156 = d->col; g_down156 = d->down; g_sort156 = d;
    t = (E156 *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)(d->n + 1) * sizeof *t);
    if (!t) return;
    for (w = 1; w < d->n; w *= 2) {
        for (i = 0; i < d->n; i += 2 * w) {
            a = i; b = i + w < d->n ? i + w : d->n; j = b; k = i;
            while (a < i + w && a < d->n && j < i + 2 * w && j < d->n) if (order156(&d->e[a], &d->e[j]) <= 0) t[k++] = d->e[a++]; else t[k++] = d->e[j++];
            while (a < i + w && a < d->n) t[k++] = d->e[a++];
            while (j < i + 2 * w && j < d->n) t[k++] = d->e[j++];
        }
        memcpy(d->e, t, (SIZE_T)d->n * sizeof *t);
    }
    HeapFree(GetProcessHeap(), 0, t);
}
static void show156(FD156 *d)
{
    int i; LVI156 it; WCHAR t[64];
    SendMessageW(d->list, WM_SETREDRAW, FALSE, 0);
    SendMessageW(d->list, LVM_CLEAR156, 0, 0);
    for (i = 0; i < d->n; i++) {
        E156 *e = &d->e[i];
        memset(&it, 0, sizeof it);
        it.mask = 1 | 2 | 4; it.iItem = i; it.pszText = e->show; it.iImage = e->icon; it.lParam = i;
        SendMessageW(d->list, LVM_INSERT156, 0, (LPARAM)&it);
        if (!d->details || !d->dir[0]) continue;
        it.pszText = t;
        if (!e->dir) { wsprintfW(t, L"%luKB", (e->size + 1023) / 1024); it.iSubItem = 1; SendMessageW(d->list, LVM_SETTEXT156, i, (LPARAM)&it); }
        kind156(d, e, t, 64); it.iSubItem = 2; SendMessageW(d->list, LVM_SETTEXT156, i, (LPARAM)&it);
        {
            FILETIME lt; SYSTEMTIME s; WCHAR a[40], b[20];
            if (FileTimeToLocalFileTime(&e->t, &lt) && FileTimeToSystemTime(&lt, &s)) {
                a[0] = b[0] = 0;
                if (!GetDateFormatW(LOCALE_USER_DEFAULT, DATE_SHORTDATE, &s, NULL, a, 40)) wsprintfW(a, L"%d/%d/%d", s.wMonth, s.wDay, s.wYear);
                if (!GetTimeFormatW(LOCALE_USER_DEFAULT, TIME_NOSECONDS, &s, NULL, b, 20)) wsprintfW(b, L"%d:%02d", s.wHour, s.wMinute);
                wsprintfW(t, L"%s %s", a, b); it.iSubItem = 3; SendMessageW(d->list, LVM_SETTEXT156, i, (LPARAM)&it);
            }
        }
    }
    SendMessageW(d->list, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(d->list, NULL, TRUE);
}
/* "LABEL (C:)" without touching a disk that may not be in its drive */
static int drive156(WCHAR c, WCHAR *text, int cap)
{
    WCHAR r[4], l[40]; UINT k; int res = 5; DWORD sn, ml, ff;
    r[0] = c; r[1] = ':'; r[2] = '\\'; r[3] = 0; l[0] = 0;
    k = GetDriveTypeW(r);
    if (k == DRIVE_REMOVABLE) { cpy156(l, c == 'A' || c == 'B' ? L"3\x00BD Floppy" : L"Removable Disk", 40); res = 8; }
    else if (k == DRIVE_CDROM) { cpy156(l, L"Compact Disc", 40); res = 9; }
    else if (k == DRIVE_REMOTE) { cpy156(l, L"Network Drive", 40); res = 5; }
    else if (!GetVolumeInformationW(r, l, 40, &sn, &ml, &ff, NULL, 0)) l[0] = 0;
    if (cap > 60) wsprintfW(text, l[0] ? L"%s (%c:)" : L"%s(%c:)", l, c);
    return res;
}
static void read156(FD156 *d)
{
    HCURSOR old = SetCursor(LoadCursorA(NULL, IDC_WAIT)); WIN32_FIND_DATAW f; HANDLE h; WCHAR p[MAX_PATH]; E156 *e; HANDLE il;
    clear156(d);
    if (!d->dir[0]) {
        DWORD m = GetLogicalDrives(); int i; WCHAR t[96];
        for (i = 0; i < 26; i++) if (m & (1UL << i)) {
            WCHAR r[4]; int res; r[0] = (WCHAR)('A' + i); r[1] = ':'; r[2] = '\\'; r[3] = 0;
            res = drive156(r[0], t, 96);
            if ((e = add156(d, r)) != NULL) { e->show = dup156(t); if (!e->show) e->show = e->name; e->dir = 1; e->icon = rexsh_sys_icon(res, 1, &il); }
        }
    } else {
        join156(p, d->dir, L"*.*");
        h = rex_FindFirstFileW(p, &f);
        if (h != INVALID_HANDLE_VALUE) {
            do {
                int isdir = (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
                if (f.cFileName[0] == '.' && (!f.cFileName[1] || (f.cFileName[1] == '.' && !f.cFileName[2]))) continue;
                if ((f.dwFileAttributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM)) && !(d->o->Flags & 0x10000000UL /* OFN_FORCESHOWHIDDEN */)) continue;
                if (!cmp156(f.cFileName, L"_REX") || !cmp156(f.cFileName, L"_REXLFN.TXT")) continue;      /* RetroExtender's own */
                if (!isdir && !match156(d->spec, f.cFileName)) continue;
                if ((e = add156(d, f.cFileName)) == NULL) break;
                e->dir = (BYTE)isdir; e->attr = f.dwFileAttributes; e->size = f.nFileSizeHigh ? 0xFFFFFFFFUL : f.nFileSizeLow; e->t = f.ftLastWriteTime;
                e->icon = kind156(d, e, NULL, 0);
            } while (d->n < LISTMAX && rex_FindNextFileW(h, &f));
            rex_FindClose(h);
        }
        sort156(d);
    }
    show156(d);
    SetCursor(old);
}

/* ---- "Look in" ---- */
static void looks156(FD156 *d, const WCHAR *path, const WCHAR *text, int indent, int res)
{
    L156 *k; HANDLE il;
    if (d->nlook >= 64) return;
    k = &d->look[d->nlook++];
    cpy156(k->path, path, MAX_PATH); cpy156(k->text, text, 96); k->indent = indent; k->icon = rexsh_sys_icon(res, 1, &il);
}
static void look156(FD156 *d)
{
    HWND c = GetDlgItem(d->dlg, C_LOOK); int i, sel = 0; WCHAR t[96], p[MAX_PATH]; DWORD m = GetLogicalDrives();
    d->nlook = 0;
    p[0] = 0;
    if (rex_SHGetFolderPathW(NULL, 5 /* CSIDL_PERSONAL */, NULL, 0, p) == 0 && p[0] && rex_GetFileAttributesW(p) != 0xFFFFFFFFUL) looks156(d, p, L"My Documents", 0, 1);
    for (i = 0; i < d->nplace && i < 8; i++) {
        WCHAR q[MAX_PATH]; const WCHAR *leaf = d->place[i], *z; int desk;
        if (!cmp156(d->place[i], p)) continue;             /* "My Documents" is there already */
        q[0] = 0; desk = rex_SHGetFolderPathW(NULL, 0x10 /* CSIDL_DESKTOPDIRECTORY */, NULL, 0, q) == 0 && !cmp156(d->place[i], q);
        for (z = leaf; *z; z++) if (*z == '\\' && z[1]) leaf = z + 1;
        looks156(d, d->place[i], desk ? L"Desktop" : leaf, 0, desk ? 11 : 1);
    }
    if (!d->dir[0]) sel = d->nlook;
    looks156(d, L"", L"My Computer", 0, 10);
    for (i = 0; i < 26; i++) if (m & (1UL << i)) {
        WCHAR r[4]; int res; r[0] = (WCHAR)('A' + i); r[1] = ':'; r[2] = '\\'; r[3] = 0;
        res = drive156(r[0], t, 96);
        looks156(d, r, t, 1, res);
        if (up156(d->dir[0]) == r[0] && d->dir[1] == ':') {
            int k = 3, ind = 2; sel = d->nlook - 1;
            while (d->dir[2] == '\\' && d->dir[k]) {
                int b = k;
                while (d->dir[k] && d->dir[k] != '\\') k++;
                memcpy(p, d->dir, (SIZE_T)k * sizeof(WCHAR)); p[k] = 0;
                looks156(d, p, p + b, ind++, d->dir[k] ? 2 : 2); sel = d->nlook - 1;
                if (d->dir[k]) k++;
            }
        }
    }
    if (d->dir[0] == '\\') { looks156(d, d->dir, d->dir, 0, 13); sel = d->nlook - 1; }
    d->noedit++;
    SendMessageW(c, WM_SETREDRAW, FALSE, 0);
    SendMessageW(c, CB_RESETCONTENT, 0, 0);
    for (i = 0; i < d->nlook; i++) SendMessageW(c, CB_ADDSTRING, 0, (LPARAM)d->look[i].text);
    SendMessageW(c, CB_SETCURSEL, sel, 0);
    SendMessageW(c, WM_SETREDRAW, TRUE, 0); InvalidateRect(c, NULL, TRUE);
    d->noedit--;
}
static void drawlook156(const DRAWITEMSTRUCT *q, const WCHAR *text, int icon, int indent, HANDLE il)
{
    typedef BOOL (WINAPI *ILD)(HANDLE, int, HDC, int, int, UINT); ILD draw = (ILD)cc156("ImageList_Draw");
    RECT r = q->rcItem; int sel = (q->itemState & ODS_SELECTED) != 0, x; HBRUSH b = CreateSolidBrush(GetSysColor(COLOR_WINDOW)), hb; SIZE z;
    FillRect(q->hDC, &r, b); DeleteObject(b);
    if ((int)q->itemID < 0 || !text) return;
    if (q->itemState & 0x1000 /* ODS_COMBOBOXEDIT */) indent = 0;
    else { RECT c; GetClientRect(q->hwndItem, &c); if (q->rcItem.top == c.top + 3 && q->rcItem.bottom - q->rcItem.top <= c.bottom && WindowFromDC(q->hDC) == q->hwndItem) indent = 0; }   /* NT 3.x has no such state: the field's own window */
    x = r.left + 2 + indent * 10;
    if (draw && il && icon >= 0) draw(il, icon, q->hDC, x, (r.top + r.bottom - 16) / 2, sel ? 1 | 4 : 1);
    x += 19;
    GetTextExtentPointW(q->hDC, text, lstrlenW(text), &z);
    r.left = x; r.right = x + z.cx + 4; if (r.right > q->rcItem.right) r.right = q->rcItem.right;
    if (sel) { hb = CreateSolidBrush(GetSysColor(COLOR_HIGHLIGHT)); FillRect(q->hDC, &r, hb); DeleteObject(hb); }
    SetTextColor(q->hDC, GetSysColor(sel ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT)); SetBkMode(q->hDC, TRANSPARENT);
    r.left += 2;
    TextOutW(q->hDC, r.left, (r.top + r.bottom - z.cy) / 2, text, lstrlenW(text));
}

/* ---- the program's side ---- */
typedef struct { NMHDR hdr; void *ofn; void *file; } OFNOT156;
static LRESULT tell156(FD156 *d, UINT code)
{
    OFNOT156 n; LRESULT r;
    if (!d->child) return 0;
    memset(&n, 0, sizeof n);
    n.hdr.hwndFrom = d->dlg; n.hdr.code = code; n.ofn = d->orig;
    RESULT156(d->child, 0);
    r = d->ansi ? SendMessageA(d->child, WM_NOTIFY, 0, (LPARAM)&n) : SendMessageW(d->child, WM_NOTIFY, 0, (LPARAM)&n);
    return r;
}
static void go156(FD156 *d, const WCHAR *dir)
{
    WCHAR f[MAX_PATH], *part; DWORD n = dir[0] ? rex_GetFullPathNameW(dir, MAX_PATH, f, &part) : 0;      /* ("." as the folder to start with - ePSXe - was looked in, and "Look in" said "My Documents") */
    cpy156(d->dir, n && n < MAX_PATH ? f : dir, MAX_PATH); if (d->dir[0]) trim156(d->dir);
    look156(d); read156(d);
    SendMessageW(d->bar, 0x401 /* TB_ENABLEBUTTON */, TB_UP, MAKELONG(d->dir[0] != 0, 0));
    if (d->ready) tell156(d, CDN_FOLDERCHANGE_);
}
static void up1_156(FD156 *d)
{
    WCHAR p[MAX_PATH]; int n;
    if (!d->dir[0]) return;
    if (isroot156(d->dir)) { go156(d, L""); return; }
    lstrcpyW(p, d->dir); n = lstrlenW(p);
    while (n > 0 && p[n - 1] != '\\') n--;
    if (n > 3) n--;
    p[n] = 0;
    if (d->dir[0] == '\\' && n < 3) { go156(d, L""); return; }
    go156(d, p);
}
static int next156(FD156 *d, int from, UINT fl) { return (int)SendMessageW(d->list, LVM_NEXT156, (WPARAM)from, MAKELPARAM(fl, 0)); }
static void picked156(FD156 *d)                             /* the selection into the name field */
{
    int i = -1, n = 0, k = 0; WCHAR *t; DWORD cap = 8192;
    if (d->noedit) return;
    while ((i = next156(d, i, 2 /* LVNI_SELECTED */)) >= 0 && i < d->n) if (!d->e[i].dir) n++;
    if (n) {
        t = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, cap * sizeof(WCHAR)); if (!t) return;
        t[0] = 0; i = -1;
        while ((i = next156(d, i, 2)) >= 0 && i < d->n) {
            const WCHAR *s = d->e[i].name; int m = lstrlenW(s);
            if (d->e[i].dir || (DWORD)(k + m + 4) >= cap) continue;
            if (n > 1) { if (k) t[k++] = ' '; t[k++] = '"'; }
            lstrcpyW(t + k, s); k += m;
            if (n > 1) { t[k++] = '"'; t[k] = 0; }
        }
        SetDlgItemTextW(d->dlg, E_NAME, t);
        HeapFree(GetProcessHeap(), 0, t);
    }
    if (d->ready) tell156(d, CDN_SELCHANGE_);
}
static int ask156(FD156 *d, const WCHAR *name, const WCHAR *text, UINT how)
{
    WCHAR t[MAX_PATH + 200], c[64];
    if (lstrlenW(name) > MAX_PATH - 1) return IDNO;
    lstrcpyW(t, name); lstrcatW(t, text);
    GetWindowTextW(d->dlg, c, 64);
    return MessageBoxW(d->dlg, t, c, how);
}
static const WCHAR *spec156(const OPENFILENAMEW *o, int i)  /* the pattern of filter i (1..); NULL: there is none */
{
    const WCHAR *f = o->lpstrFilter;
    if (i <= 0) return o->lpstrCustomFilter ? o->lpstrCustomFilter + lstrlenW(o->lpstrCustomFilter) + 1 : NULL;
    if (!f) return NULL;
    while (*f) { const WCHAR *s = f + lstrlenW(f) + 1; if (--i == 0) return s; if (!*s) break; f = s + lstrlenW(s) + 1; }
    return NULL;
}
/* the extension to add: the chosen type's, else the program's default */
static const WCHAR *addext156(FD156 *d, WCHAR *b)
{
    const WCHAR *s = d->spec; int k = 0;
    if (!d->defext[0]) return NULL;
    while (*s == ' ' || *s == ';') s++;
    if (s[0] == '*' && s[1] == '.') { for (s += 2; *s && *s != ';' && *s != ' ' && k < 14; s++) { if (*s == '*' || *s == '?') { k = 0; break; } b[k++] = *s; } b[k] = 0; if (k) return b; }
    return d->defext;
}
/* one name of the field to a full path: 0 = refused (a message was shown) */
static int full156(FD156 *d, const WCHAR *name, WCHAR *out)
{
    WCHAR x[16]; const WCHAR *e, *b; DWORD a, fl = d->o->Flags; int n = lstrlenW(name);
    if (!n || n >= MAX_PATH) return 0;
    if ((name[1] == ':' && name[2] == '\\') || (name[0] == '\\' && name[1] == '\\')) lstrcpyW(out, name);
    else if (name[1] == ':') { WCHAR r[4]; r[0] = name[0]; r[1] = ':'; r[2] = '\\'; r[3] = 0; join156(out, up156(name[0]) == up156(d->dir[0]) ? d->dir : r, name + 2); }
    else if (name[0] == '\\') { WCHAR r[4]; r[0] = d->dir[0] ? d->dir[0] : 'C'; r[1] = ':'; r[2] = 0; if (n + 3 > MAX_PATH) return 0; lstrcpyW(out, r); lstrcatW(out, name); }
    else join156(out, d->dir, name);
    if (!out[0]) return 0;
    a = rex_GetFileAttributesW(out);
    if (a != 0xFFFFFFFFUL && (a & FILE_ATTRIBUTE_DIRECTORY)) return 2;
    if (fl & 0x100 /* OFN_NOVALIDATE */) return 1;
    for (b = e = out; *e; e++) if (*e == '\\') b = e + 1;
    for (e = b; *e && *e != '<' && *e != '>' && *e != '|' && *e != '"' && *e != '/' && *e != ':'; e++) ;
    if (*e || !*b) { ask156(d, name, L"\nThe above file name is invalid.", MB_OK | MB_ICONEXCLAMATION); return 0; }
    if (!*ext156(b) && a == 0xFFFFFFFFUL && (e = addext156(d, x)) != NULL && lstrlenW(out) + lstrlenW(e) + 2 < MAX_PATH) {
        n = lstrlenW(out); out[n] = '.'; lstrcpyW(out + n + 1, e); a = rex_GetFileAttributesW(out);
        if (a == 0xFFFFFFFFUL && !d->save && (fl & (OFN_FILEMUSTEXIST | OFN_CREATEPROMPT))) out[n] = 0;       /* as typed, in the message */
    } else if (n && out[lstrlenW(out) - 1] == '.') out[lstrlenW(out) - 1] = 0;                     /* "name." : no extension wanted */
    if (a == 0xFFFFFFFFUL && (fl & (OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST))) {
        WCHAR p[MAX_PATH]; int k; lstrcpyW(p, out); for (k = lstrlenW(p); k > 0 && p[k - 1] != '\\'; k--) ; p[k] = 0; trim156(p);
        if (!isroot156(p) && rex_GetFileAttributesW(p) == 0xFFFFFFFFUL) { ask156(d, out, L"\nPath does not exist.\nPlease verify the correct path was given.", MB_OK | MB_ICONEXCLAMATION); return 0; }
    }
    if (a == 0xFFFFFFFFUL && !d->save) {
        if ((fl & OFN_CREATEPROMPT) && ask156(d, out, L"\nThis file does not exist.\n\nCreate the file?", MB_YESNO | MB_ICONQUESTION) != IDYES) return 0;
        if ((fl & OFN_FILEMUSTEXIST) && !(fl & OFN_CREATEPROMPT)) { ask156(d, out, L"\nFile not found.\nPlease verify the correct file name was given.", MB_OK | MB_ICONEXCLAMATION); return 0; }
    }
    if (a != 0xFFFFFFFFUL && d->save) {
        if ((fl & OFN_OVERWRITEPROMPT) && ask156(d, out, L" already exists.\nDo you want to replace it?", MB_YESNO | MB_ICONEXCLAMATION | MB_DEFBUTTON2) != IDYES) return 0;
        if ((fl & OFN_NOREADONLYRETURN) && (a & FILE_ATTRIBUTE_READONLY)) { ask156(d, out, L"\nThis file exists with Read Only attributes.\nPlease use a different file name.", MB_OK | MB_ICONEXCLAMATION); return 0; }
    }
    return 1;
}
static void parts156(OPENFILENAMEW *o)
{
    const WCHAR *s = o->lpstrFile; int i, e = 0;
    o->nFileOffset = 0;
    for (i = 0; s[i]; i++) if (s[i] == '\\') { o->nFileOffset = (WORD)(i + 1); e = 0; } else if (s[i] == '.') e = i + 1;
    o->nFileExtension = (WORD)e;
}
/* the program's structure as the hook sees it at CDN_FILEOK */
static void give156(FD156 *d)
{
    OPENFILENAMEW *o = d->o; OPENFILENAMEA *a = (OPENFILENAMEA *)d->orig;
    if (d->orig == (void *)o) return;
    if (d->ansi) {
        int n = 0, multi = (o->Flags & OFN_ALLOWMULTISELECT) && o->nFileOffset && !o->lpstrFile[o->nFileOffset - 1];
        if (multi) { while (o->lpstrFile[n] || o->lpstrFile[n + 1]) n++; n += 2; } else n = lstrlenW(o->lpstrFile) + 1;
        if (a->lpstrFile) WideCharToMultiByte(CP_ACP, 0, o->lpstrFile, n, a->lpstrFile, (int)a->nMaxFile, NULL, NULL);
        if (a->lpstrFileTitle && o->lpstrFileTitle) WideCharToMultiByte(CP_ACP, 0, o->lpstrFileTitle, -1, a->lpstrFileTitle, (int)a->nMaxFileTitle, NULL, NULL);
    }
    a->nFileOffset = o->nFileOffset; a->nFileExtension = o->nFileExtension; a->nFilterIndex = o->nFilterIndex; a->Flags = o->Flags;    /* (the same place in both forms) */
}
static void done156(FD156 *d, WCHAR **names, int n)         /* full paths */
{
    OPENFILENAMEW *o = d->o; DWORD need; int i, k; const WCHAR *leaf; WCHAR x[16]; const WCHAR *e;
    o->nFilterIndex = (DWORD)(SendDlgItemMessageW(d->dlg, C_TYPE, CB_GETCURSEL, 0, 0) + 1);
    if (o->lpstrCustomFilter && o->lpstrCustomFilter[0]) { if (o->nFilterIndex) o->nFilterIndex--; }
    o->Flags &= ~(DWORD)(OFN_READONLY | OFN_EXTENSIONDIFFERENT);
    if (IsDlgButtonChecked(d->dlg, X_RO)) o->Flags |= OFN_READONLY;
    if (n == 1) {
        need = (DWORD)lstrlenW(names[0]) + 1;
        if (o->lpstrFile && need + (d->multi ? 1 : 0) <= o->nMaxFile) { lstrcpyW(o->lpstrFile, names[0]); if (d->multi) o->lpstrFile[need] = 0; parts156(o); }
        for (leaf = names[0], i = 0; names[0][i]; i++) if (names[0][i] == '\\') leaf = names[0] + i + 1;
        if (o->lpstrFileTitle && (DWORD)lstrlenW(leaf) < o->nMaxFileTitle) lstrcpyW(o->lpstrFileTitle, leaf);
        e = o->lpstrDefExt ? ext156(leaf) : NULL;
        if (e && *e && d->defext[0] && cmp156(e + 1, d->defext) && cmp156(e + 1, addext156(d, x) ? x : d->defext)) o->Flags |= OFN_EXTENSIONDIFFERENT;
    } else {
        for (need = (DWORD)lstrlenW(d->dir) + 2, i = 0; i < n; i++) { for (leaf = names[i], k = 0; names[i][k]; k++) if (names[i][k] == '\\') leaf = names[i] + k + 1; need += (DWORD)lstrlenW(leaf) + 1; }
        if (o->lpstrFile && need <= o->nMaxFile) {
            WCHAR *p = o->lpstrFile; lstrcpyW(p, d->dir); p += lstrlenW(p) + 1; o->nFileOffset = (WORD)(p - o->lpstrFile); o->nFileExtension = 0;
            for (i = 0; i < n; i++) { for (leaf = names[i], k = 0; names[i][k]; k++) if (names[i][k] == '\\') leaf = names[i] + k + 1; lstrcpyW(p, leaf); p += lstrlenW(p) + 1; }
            *p = 0;
        }
    }
    if (o->lpstrFile && need > o->nMaxFile) {               /* FNERR_BUFFERTOOSMALL, the size needed in the buffer */
        if (o->nMaxFile) o->lpstrFile[0] = (WCHAR)need;
        d->err = 0x3003; rex_EndDialog(d->dlg, IDABORT); return;
    }
    give156(d);
    if (tell156(d, CDN_FILEOK_)) return;                    /* the program wants another one */
    if (!(o->Flags & OFN_NOCHANGEDIR)) { WCHAR p[MAX_PATH]; cpy156(p, names[0], MAX_PATH); for (k = lstrlenW(p); k > 0 && p[k - 1] != '\\'; k--) ; p[k] = 0; trim156(p); rex_SetCurrentDirectoryW(p); }
    rex_EndDialog(d->dlg, IDOK);
}
static void ok156(FD156 *d)
{
    WCHAR *t, *p, *names[256]; int n = 0, r = 1, i, infocus = GetFocus() == d->list;
    if (infocus && (i = next156(d, -1, 2)) >= 0 && i < d->n && d->e[i].dir && (int)SendMessageW(d->list, LVM_NSEL156, 0, 0) == 1) {
        WCHAR q[MAX_PATH]; if (d->dir[0]) join156(q, d->dir, d->e[i].name); else cpy156(q, d->e[i].name, MAX_PATH);
        go156(d, q); return;
    }
    t = (WCHAR *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 16384 * sizeof(WCHAR)); if (!t) return;
    GetDlgItemTextW(d->dlg, E_NAME, t, 16383);
    for (p = t; *p == ' '; p++) ;
    for (i = lstrlenW(p); i > 0 && p[i - 1] == ' '; i--) p[i - 1] = 0;
    if (!*p) goto out;
    for (i = 0; p[i] && p[i] != '*' && p[i] != '?'; i++) ;
    if (p[i]) {                                             /* a pattern: "*.txt", "D:\X\*.*" */
        WCHAR *s = p; int k; for (k = 0; p[k]; k++) if (p[k] == '\\') s = p + k + 1;
        cpy156(d->spec, s, MAX_PATH);
        if (s != p) { WCHAR q[MAX_PATH], b[MAX_PATH]; s[-1] = 0; cpy156(b, s - 1 == p + 2 && p[1] == ':' ? L"" : p, MAX_PATH); if (!b[0]) { b[0] = p[0]; b[1] = ':'; b[2] = '\\'; b[3] = 0; } if (full156(d, b, q) == 2) go156(d, q); else read156(d); }
        else read156(d);
        goto out;
    }
    if (d->multi && *p == '"') {
        while (*p && n < 256 && r == 1) {
            WCHAR one[MAX_PATH]; int k = 0;
            while (*p && *p != '"') p++;
            if (!*p) break;
            for (p++; *p && *p != '"'; p++) if (k < MAX_PATH - 1) one[k++] = *p;
            if (*p) p++;
            one[k] = 0;
            if (!k || !(names[n] = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, MAX_PATH * sizeof(WCHAR)))) continue;
            r = full156(d, one, names[n++]);
        }
    } else {
        if (*p == '"') { int k = lstrlenW(p); p++; if (k > 2 && p[k - 2] == '"') p[k - 2] = 0; }
        names[0] = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, MAX_PATH * sizeof(WCHAR));
        if (names[0]) { n = 1; r = full156(d, p, names[0]); }
        if (r == 2) { SetDlgItemTextW(d->dlg, E_NAME, L""); go156(d, names[0]); }
    }
    if (r == 1 && n) done156(d, names, n);
    else if (!r) { SendDlgItemMessageW(d->dlg, E_NAME, EM_SETSEL, 0, -1); SetFocus(GetDlgItem(d->dlg, E_NAME)); }
    for (i = 0; i < n; i++) HeapFree(GetProcessHeap(), 0, names[i]);
out:
    HeapFree(GetProcessHeap(), 0, t);
}
static void type156(FD156 *d)
{
    int i = (int)SendDlgItemMessageW(d->dlg, C_TYPE, CB_GETCURSEL, 0, 0); const WCHAR *s;
    if (d->o->lpstrCustomFilter && d->o->lpstrCustomFilter[0]) i--;
    s = spec156(d->o, i + 1);
    cpy156(d->spec, s ? s : L"", MAX_PATH);
    d->o->nFilterIndex = (DWORD)(i + 1); if (d->orig != (void *)d->o) ((OPENFILENAMEA *)d->orig)->nFilterIndex = d->o->nFilterIndex;
}
static void newdir156(FD156 *d)
{
    WCHAR p[MAX_PATH], n[40]; int i;
    if (!d->dir[0]) return;
    for (i = 1; i < 100; i++) { if (i == 1) lstrcpyW(n, L"New Folder"); else wsprintfW(n, L"New Folder (%d)", i); join156(p, d->dir, n); if (rex_GetFileAttributesW(p) == 0xFFFFFFFFUL) break; }
    if (!rex_CreateDirectoryW(p, NULL)) { ask156(d, p, L"\nThe folder could not be created.", MB_OK | MB_ICONEXCLAMATION); return; }
    read156(d);
    for (i = 0; i < d->n; i++) if (d->e[i].dir && !cmp156(d->e[i].name, n)) { SetFocus(d->list); SendMessageW(d->list, LVM_SHOW156, i, 0); SendMessageW(d->list, LVM_EDIT156, i, 0); break; }
}

/* ---- cmb13: since Windows 2000 the file name stands in a ComboBoxEx of that
 * number.  Programs made since then give it the focus, read and write it
 * (measured: IrfanView's Save dialog had no focus and took no key).  A window
 * of that number behind the edit field hands everything on to the field. ---- */
static LRESULT CALLBACK nameproc156(HWND h, UINT m, WPARAM w, LPARAM l)
{
    HWND e = GetDlgItem(GetParent(h), E_NAME);
    switch (m) {
    case WM_PAINT: ValidateRect(h, NULL); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_NCHITTEST: return HTTRANSPARENT;
    case WM_SETFOCUS: SetFocus(e); return 0;
    case WM_SETTEXT: case WM_GETTEXT: case WM_GETTEXTLENGTH: case WM_GETFONT: case WM_SETFONT: return SendMessageW(e, m, w, l);
    case WM_ENABLE: EnableWindow(e, w != 0); return 0;
    case WM_SHOWWINDOW: if (!l && !!w != !!(GetWindowLongA(e, GWL_STYLE) & WS_VISIBLE)) ShowWindow(e, w ? SW_SHOWNA : SW_HIDE); break;
    case WM_WINDOWPOSCHANGED: { const WINDOWPOS *p = (const WINDOWPOS *)l; if ((p->flags & (SWP_NOMOVE | SWP_NOSIZE)) != (SWP_NOMOVE | SWP_NOSIZE)) SetWindowPos(e, NULL, p->x, p->y, p->cx, p->cy, (p->flags & (SWP_NOMOVE | SWP_NOSIZE)) | SWP_NOZORDER | SWP_NOACTIVATE); return 0; }
    case 0x406: return (LRESULT)h;                            /* CBEM_GETCOMBOCONTROL */
    case 0x407: return (LRESULT)e;                            /* CBEM_GETEDITCONTROL */
    case CB_GETEDITSEL: return SendMessageW(e, EM_GETSEL, w, l);
    case CB_SETEDITSEL: return SendMessageW(e, EM_SETSEL, (WPARAM)(int)(short)LOWORD(l), (LPARAM)(int)(short)HIWORD(l));
    case CB_LIMITTEXT: return SendMessageW(e, EM_LIMITTEXT, w, 0);
    case CB_GETCOUNT: case CB_GETDROPPEDSTATE: return 0;
    }
    if (m >= EM_GETSEL && m <= 0xD9) return SendMessageW(e, m, w, l);
    if (m >= CB_ADDSTRING && m <= CB_GETDROPPEDSTATE) return CB_ERR;
    return DefWindowProcW(h, m, w, l);
}
static void name156(FD156 *d, int make)
{
    RECT r; HWND e = GetDlgItem(d->dlg, E_NAME), n = GetDlgItem(d->dlg, C_NAME);
    GetWindowRect(e, &r); MapWindowPoints(NULL, d->dlg, (POINT *)&r, 2);
    if (make) n = CreateWindowExW(0, L"RexFileName", NULL, WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS, r.left, r.top, r.right - r.left, r.bottom - r.top, d->dlg, (HMENU)(ULONG_PTR)C_NAME, GetModuleHandleA("REXSHIM.DLL"), NULL);
    if (n) SetWindowPos(n, e, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOACTIVATE);
}

/* ---- the child dialog: the program's hook, its template around or below the controls ---- */
static const char P156[] = "RexFileDialog";
static LRESULT CALLBACK childproc156(HWND h, UINT m, WPARAM w, LPARAM l)
{
    FD156 *d; typedef UINT_PTR (CALLBACK *HK)(HWND, UINT, WPARAM, LPARAM); HK hook;
    if (m == WM_INITDIALOG) { SetPropA(h, P156, (HANDLE)l); d = (FD156 *)l; if (d) l = (LPARAM)d->orig; }
    else d = (FD156 *)GetPropA(h, P156);
    if (!d) return 0;
    hook = (d->o->Flags & OFN_ENABLEHOOK) ? (HK)((OPENFILENAMEA *)d->orig)->lpfnHook : NULL;
    if (m == WM_NCDESTROY) RemovePropA(h, P156);
    return hook ? (LRESULT)hook(h, m, w, l) : 0;
}
static void child156(FD156 *d)
{
    OPENFILENAMEA *a = (OPENFILENAMEA *)d->orig; DWORD fl = d->o->Flags; const void *t = NULL; HINSTANCE hi = a->hInstance; HWND c, area, k; RECT pr, cr, ar; int dx = 0, dy = 0, w, h, ow, oh; WORD empty[16];
    if (!(fl & (OFN_ENABLEHOOK | OFN_ENABLETEMPLATE | OFN_ENABLETEMPLATEHANDLE))) return;
    if (fl & OFN_ENABLETEMPLATEHANDLE) t = LockResource((HGLOBAL)hi);
    else if (fl & OFN_ENABLETEMPLATE) {
        HRSRC r = d->ansi ? FindResourceA(hi, a->lpTemplateName, (LPCSTR)RT_DIALOG) : FindResourceW(hi, (LPCWSTR)a->lpTemplateName, (LPCWSTR)RT_DIALOG);
        if (r) t = LockResource(LoadResource(hi, r));
        if (!t) rexsh_trace("file dialog: the program's template was not found", NULL, (DWORD)(ULONG_PTR)hi, GetLastError());
    }
    if (!t) { memset(empty, 0, sizeof empty); *(DWORD *)empty = WS_CHILD | WS_CLIPSIBLINGS; t = empty; }
    if (fl & OFN_ENABLETEMPLATEHANDLE) hi = GetModuleHandleA(NULL);
    c = d->ansi ? rex_CreateDialogIndirectParamA(hi, (LPCDLGTEMPLATEA)t, d->dlg, (DLGPROC)childproc156, (LPARAM)d) : rex_CreateDialogIndirectParamW(hi, (LPCDLGTEMPLATEW)t, d->dlg, (DLGPROC)childproc156, (LPARAM)d);
    if (!c) { rexsh_trace("file dialog: no child dialog", NULL, GetLastError(), 0); return; }
    d->child = c;
    GetClientRect(d->dlg, &pr); GetClientRect(c, &cr); ow = pr.right; oh = pr.bottom;
    area = GetDlgItem(c, S_AREA);
    if (t == empty) { SetWindowPos(c, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOACTIVATE); ShowWindow(c, SW_SHOWNA); return; }
    if (area) {                                              /* the template says where the standard controls go */
        int gx, gy;
        GetWindowRect(area, &ar); MapWindowPoints(NULL, c, (POINT *)&ar, 2);
        dx = ar.left; dy = ar.top; gx = ow - (ar.right - ar.left); gy = oh - (ar.bottom - ar.top);
        if (gx < 0) gx = 0;
        if (gy < 0) gy = 0;
        for (k = GetWindow(c, GW_CHILD); k; k = GetWindow(k, GW_HWNDNEXT)) {       /* the program's controls right of it and below it make room */
            RECT q; int mx = 0, my = 0;
            if (k == area) continue;
            GetWindowRect(k, &q); MapWindowPoints(NULL, c, (POINT *)&q, 2);
            if (q.left >= ar.right) mx = gx;
            if (q.top >= ar.bottom) my = gy;
            if (mx || my) SetWindowPos(k, NULL, q.left + mx, q.top + my, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        }
        ShowWindow(area, SW_HIDE); d->around = 1;
        w = cr.right + gx; h = cr.bottom + gy; if (w < dx + ow) w = dx + ow; if (h < dy + oh) h = dy + oh;
        if (dx || dy) for (k = GetWindow(d->dlg, GW_CHILD); k; k = GetWindow(k, GW_HWNDNEXT)) {
            RECT q; if (k == c || GetDlgCtrlID(k) == C_NAME) continue;
            GetWindowRect(k, &q); MapWindowPoints(NULL, d->dlg, (POINT *)&q, 2);
            SetWindowPos(k, NULL, q.left + dx, q.top + dy, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        }
        SetWindowPos(c, HWND_BOTTOM, 0, 0, w, h, SWP_NOACTIVATE);
    } else {                                                 /* below them */
        w = cr.right > ow ? cr.right : ow; h = oh + cr.bottom;
        SetWindowPos(c, HWND_BOTTOM, 0, oh, w, cr.bottom, SWP_NOACTIVATE);
    }
    GetWindowRect(d->dlg, &ar);
    SetWindowPos(d->dlg, NULL, 0, 0, ar.right - ar.left + w - ow, ar.bottom - ar.top + h - oh, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    ShowWindow(c, SW_SHOWNA);
}
/* The dialog has another size (OFN_ENABLESIZING, Windows 2000): the list takes
 * what is won or lost, what is below it moves down or up, the buttons right
 * or left.  Programs count on it when they fit the dialog to the screen. */
static void shift156(HWND parent, HWND k, int dx, int dy, int dw, int dh)
{
    RECT q; GetWindowRect(k, &q); MapWindowPoints(NULL, parent, (POINT *)&q, 2);
    SetWindowPos(k, NULL, q.left + dx, q.top + dy, q.right - q.left + dw, q.bottom - q.top + dh, SWP_NOZORDER | SWP_NOACTIVATE);
}
static void sized156(FD156 *d)
{
    RECT c, v; int dx, dy, below; HWND k;
    GetClientRect(d->dlg, &c);
    if (!d->cw || !c.right || !c.bottom) { d->cw = c.right; d->ch = c.bottom; return; }
    dx = c.right - d->cw; dy = c.bottom - d->ch;
    GetWindowRect(d->view, &v); MapWindowPoints(NULL, d->dlg, (POINT *)&v, 2);
    if (v.bottom - v.top + dy < 40) dy = 40 - (v.bottom - v.top);
    if (v.right - v.left + dx < 200) dx = 200 - (v.right - v.left);
    if (!dx && !dy) return;
    d->cw += dx; d->ch += dy; below = v.bottom;
    SendMessageW(d->dlg, WM_SETREDRAW, FALSE, 0);
    for (k = GetWindow(d->dlg, GW_CHILD); k; k = GetWindow(k, GW_HWNDNEXT)) {
        int id = GetDlgCtrlID(k); RECT q;
        if (k == d->child || id == C_NAME) continue;
        if (k == d->view || id == L_OLD) { shift156(d->dlg, k, 0, 0, dx, dy); continue; }
        if (id == C_LOOK) { shift156(d->dlg, k, 0, 0, dx, 0); continue; }
        if (id == T_BAR || id == S_BAR) { shift156(d->dlg, k, dx, 0, 0, 0); continue; }
        GetWindowRect(k, &q); MapWindowPoints(NULL, d->dlg, (POINT *)&q, 2);
        if (q.top < below) continue;
        if (id == IDOK || id == IDCANCEL || id == B_HELP) shift156(d->dlg, k, dx, dy, 0, 0);
        else shift156(d->dlg, k, 0, dy, id == E_NAME || id == C_TYPE ? dx : 0, 0);
    }
    if (d->child) {
        if (!d->around) shift156(d->dlg, d->child, 0, dy, dx, 0);
        else {
            shift156(d->dlg, d->child, 0, 0, dx, dy);
            for (k = GetWindow(d->child, GW_CHILD); k; k = GetWindow(k, GW_HWNDNEXT)) {
                RECT q; GetWindowRect(k, &q); MapWindowPoints(NULL, d->dlg, (POINT *)&q, 2);
                if (q.top >= below) shift156(d->child, k, 0, dy, 0, 0); else if (q.left >= v.right) shift156(d->child, k, dx, 0, 0, 0);
            }
        }
    }
    name156(d, 0);
    SendMessageW(d->dlg, WM_SETREDRAW, TRUE, 0);
    RedrawWindow(d->dlg, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}
/* What is below the standard controls became dy higher (shimapi243.c: the
 * program shows more of its own).  The list keeps its height - unless the
 * dialog would be higher than the screen: then the list lends what is
 * missing and gets it back when there is room again. */
static void fit156(FD156 *d, int dy)
{
    RECT q, v; int h, sy = GetSystemMetrics(SM_CYSCREEN), n;
    GetWindowRect(d->dlg, &q); h = q.bottom - q.top;
    if (dy) { d->ch += dy; h += dy; SetWindowPos(d->dlg, NULL, 0, 0, q.right - q.left, h, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE); }
    GetWindowRect(d->view, &v); n = 0;
    if (h > sy) { n = v.bottom - v.top - 52; if (n > h - sy) n = h - sy; if (n < 0) n = 0; }
    else if (d->lent) { n = sy - h; if (n > d->lent) n = d->lent; n = -n; }
    if (n) { d->lent += n; h -= n; SetWindowPos(d->dlg, NULL, 0, 0, q.right - q.left, h, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE); }
    if (q.top + h > sy) SetWindowPos(d->dlg, NULL, q.left, sy > h ? sy - h : 0, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}
void rexsh_filedlg_places(HWND dlg, LPWSTR *place, int n)      /* (kept by the caller while the dialog is shown) */
{
    FD156 *d = (FD156 *)GetPropA(dlg, P156);
    if (d) { d->place = place; d->nplace = n; }
}
int rexsh_filedlg_grow(HWND dlg, int dy)
{
    FD156 *d = (FD156 *)GetPropA(dlg, P156);
    if (!d || !d->cw) return 0;
    fit156(d, dy);
    return 1;
}
/* CDM_GETSPEC .. CDM_SETDEFEXT; the text in the program's form */
static LRESULT cdm156(FD156 *d, UINT m, WPARAM w, LPARAM l)
{
    WCHAR t[4096], q[MAX_PATH]; int n, id;
    switch (m - CDM_FIRST_) {
    case 0: case 1: case 2:
        t[0] = 0;
        if (m - CDM_FIRST_ != 2) GetDlgItemTextW(d->dlg, E_NAME, t, 4096);
        if (m - CDM_FIRST_ == 1) { if (t[0] && t[1] != ':' && t[0] != '\\' && t[0] != '"' && lstrlenW(t) < MAX_PATH - 1) { cpy156(q, t, MAX_PATH); join156(t, d->dir, q); } else if (!t[0]) lstrcpyW(t, d->dir); }
        if (m - CDM_FIRST_ == 2) lstrcpyW(t, d->dir);
        n = d->ansi ? WideCharToMultiByte(CP_ACP, 0, t, -1, NULL, 0, NULL, NULL) : lstrlenW(t) + 1;
        if (l && w) { if (d->ansi) { if (!WideCharToMultiByte(CP_ACP, 0, t, -1, (char *)l, (int)w, NULL, NULL)) ((char *)l)[w - 1] = 0; } else cpy156((WCHAR *)l, t, (int)w); }
        return n;
    case 3: return -1;                                       /* the folder's item list: not offered */
    case 4: id = (int)w == C_NAME ? E_NAME : (int)w; if (l) { if (d->ansi) SetDlgItemTextA(d->dlg, id, (LPCSTR)l); else SetDlgItemTextW(d->dlg, id, (LPCWSTR)l); } return TRUE;
    case 5: id = (int)w == C_NAME ? E_NAME : (int)w; ShowWindow(GetDlgItem(d->dlg, id), SW_HIDE); return TRUE;
    case 6: if (l) { if (d->ansi) { MultiByteToWideChar(CP_ACP, 0, (LPCSTR)l, -1, q, MAX_PATH); cpy156(d->defext, q, 16); } else cpy156(d->defext, (LPCWSTR)l, 16); } else d->defext[0] = 0; return TRUE;
    }
    return 0;
}

/* ---- the dialog ---- */
static HWND place156(HWND dlg, int id, RECT *r) { HWND w = GetDlgItem(dlg, id); GetWindowRect(w, r); MapWindowPoints(NULL, dlg, (POINT *)r, 2); return w; }
/* The bar's pictures for a display of 16 colours, drawn for RetroExtender in
 * its plain colours: those of the common controls are made for many, and look
 * like switched off buttons in 16. */
static const char *const BAR156[4][15] = {
    { "................", "................", "..oooo..........", ".oyyyyo.........", ".oyyyyyooooooo..", ".oyyyyyyyyyyyo..", ".oyyyykyyyyyyo..", ".oyyykkkyyyyyo..", ".oyykkkkkyyyyo..", ".oyyyykyyyyyyo..", ".oyyyykyyyyyyo..", ".oyyyykkkkkyyo..", ".oyyyyyyyyyyyo..", ".ooooooooooooo..", "................" },
    { "...........y....", "........y..y..y.", ".........y.y.y..", "..oooo....yyy...", ".oyyyyo.yyywyyy.", ".oyyyyyoooyyyo..", ".oyyyyyyyyyyyyo.", ".oyyyyyyyyyyyoo.", ".oyyyyyyyyyyyo..", ".oyyyyyyyyyyyo..", ".oyyyyyyyyyyyo..", ".oyyyyyyyyyyyo..", ".oyyyyyyyyyyyo..", ".ooooooooooooo..", "................" },
    { "................", "................", "..bb.....bb.....", "..bb.kkk.bb.kkk.", "................", "................", "..bb.....bb.....", "..bb.kkk.bb.kkk.", "................", "................", "..bb.....bb.....", "..bb.kkk.bb.kkk.", "................", "................", "................" },
    { "................", ".kkkkkkkkkkkkkk.", ".kwwwwkwwwkwwwk.", ".kkkkkkkkkkkkkk.", "................", ".bb.kkk.kkk.kkk.", "................", ".bb.kkk.kkk.kkk.", "................", ".bb.kkk.kkk.kkk.", "................", ".bb.kkk.kkk.kkk.", "................", "................", "................" },
};
static HBITMAP barpic156(void)
{
    HDC s = GetDC(NULL), m; HBITMAP b = NULL, o; RECT r; int i, x, y; HBRUSH bg; COLORREF c;
    if (GetDeviceCaps(s, BITSPIXEL) * GetDeviceCaps(s, PLANES) <= 4 && (m = CreateCompatibleDC(s)) != NULL) {
        if ((b = CreateCompatibleBitmap(s, 64, 15)) != NULL) {
            o = (HBITMAP)SelectObject(m, b); SetRect(&r, 0, 0, 64, 15);
            bg = CreateSolidBrush(GetSysColor(COLOR_BTNFACE)); FillRect(m, &r, bg); DeleteObject(bg);         /* (the control takes this colour out) */
            for (i = 0; i < 4; i++) for (y = 0; y < 15; y++) for (x = 0; x < 16; x++) {
                switch (BAR156[i][y][x]) { case 'k': c = 0; break; case 'y': c = RGB(255, 255, 0); break; case 'o': c = RGB(128, 128, 0); break; case 'b': c = RGB(0, 0, 128); break; case 'w': c = RGB(255, 255, 255); break; default: continue; }
                SetPixel(m, i * 16 + x, y, c);
            }
            SelectObject(m, o);
        }
        DeleteDC(m);
    }
    ReleaseDC(NULL, s);
    return b;
}
static void init156(FD156 *d)
{
    OPENFILENAMEW *o = d->o; RECT r; HWND w; HFONT f = (HFONT)SendMessageW(d->dlg, WM_GETFONT, 0, 0); LVC156 c; TBB156 b[7]; int i, n = 0; WCHAR dir[MAX_PATH], name[MAX_PATH]; const WCHAR *s; DWORD a; struct { HINSTANCE hi; UINT_PTR id; } bm; HANDLE il;
    static const WCHAR *const cn[4] = { L"Name", L"Size", L"Type", L"Modified" }; static const int cw[4] = { 150, 60, 110, 110 };
    w = place156(d->dlg, L_OLD, &r); ShowWindow(w, SW_HIDE); EnableWindow(w, FALSE);
    d->view = CreateWindowExW(0, L"SHELLDLL_DefView", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_BORDER | WS_CLIPCHILDREN, r.left, r.top, r.right - r.left, r.bottom - r.top, d->dlg, (HMENU)(ULONG_PTR)L_VIEW, GetModuleHandleA("REXSHIM.DLL"), NULL);
    d->list = CreateWindowExW(0, L"SysListView32", L"", WS_CHILD | WS_VISIBLE | 0x0040 /* SHAREIMAGELISTS */ | 0x0008 /* SHOWSELALWAYS */ | 0x0200 /* EDITLABELS */ | (d->multi ? 0 : 4) | LVS_LIST156, 0, 0, r.right - r.left - 2, r.bottom - r.top - 2, d->view, (HMENU)1, rexsh_ccinst(L"SysListView32"), NULL);
    SETP156(d->view, d->list);
    SetWindowPos(d->view, GetDlgItem(d->dlg, S_BAR), 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    SendMessageW(d->list, WM_SETFONT, (WPARAM)f, 0);
    rexsh_sys_icon(1, 1, &il); d->il = il;
    SendMessageW(d->list, LVM_SETIL156, 1 /* LVSIL_SMALL */, (LPARAM)il);
    for (i = 0; i < 4; i++) { memset(&c, 0, sizeof c); c.mask = 1 | 2 | 4 | 8; c.fmt = i == 1 ? 1 : 0; c.cx = cw[i]; c.pszText = (LPWSTR)cn[i]; c.iSubItem = i; SendMessageW(d->list, LVM_INSCOL156, i, (LPARAM)&c); }
    w = place156(d->dlg, S_BAR, &r); ShowWindow(w, SW_HIDE);
    d->bar = CreateWindowExW(0, L"ToolbarWindow32", L"", WS_CHILD | WS_VISIBLE | 0x0004 | 0x0008 | 0x0040 | 0x0100 /* NORESIZE, NOPARENTALIGN, NODIVIDER, TOOLTIPS */ | 0x0800 /* FLAT */, r.left, r.top, r.right - r.left, r.bottom - r.top, d->dlg, (HMENU)(ULONG_PTR)T_BAR, rexsh_ccinst(L"ToolbarWindow32"), NULL);
    SendMessageW(d->bar, 0x41E /* TB_BUTTONSTRUCTSIZE */, sizeof(TBB156), 0);
    bm.hi = (HINSTANCE)(LONG_PTR)-1; bm.id = 4 /* IDB_VIEW_SMALL_COLOR */;
    if ((d->barpic = barpic156()) != NULL) { bm.hi = NULL; bm.id = (UINT_PTR)d->barpic; }
    SendMessageW(d->bar, 0x413 /* TB_ADDBITMAP */, d->barpic ? 4 : 12, (LPARAM)&bm);
    memset(b, 0, sizeof b);
#define BTN156(img, cmd, st) { b[n].iBitmap = img; b[n].idCommand = cmd; b[n].fsState = 4; b[n].fsStyle = st; n++; }
    BTN156(d->barpic ? 0 : 8, TB_UP, 0) BTN156(6, 0, 1) BTN156(d->barpic ? 1 : 11, TB_NEW, 0) BTN156(6, 0, 1) BTN156(2, TB_LIST, 2 | 4) BTN156(3, TB_DETAILS, 2 | 4)
    b[4].fsState = 5;
    SendMessageW(d->bar, 0x444 /* TB_ADDBUTTONSW */, n, (LPARAM)b);
    /* texts and types */
    if (o->lpstrTitle) SetWindowTextW(d->dlg, o->lpstrTitle);
    n = 0;
    if (o->lpstrCustomFilter && o->lpstrCustomFilter[0]) { SendDlgItemMessageW(d->dlg, C_TYPE, CB_ADDSTRING, 0, (LPARAM)o->lpstrCustomFilter); n = 1; }
    for (s = o->lpstrFilter; s && *s; ) { SendDlgItemMessageW(d->dlg, C_TYPE, CB_ADDSTRING, 0, (LPARAM)s); s += lstrlenW(s) + 1; if (*s) s += lstrlenW(s) + 1; else break; }
    i = (int)o->nFilterIndex; if (n) i++; if (i < 1) i = 1;
    if (SendDlgItemMessageW(d->dlg, C_TYPE, CB_SETCURSEL, i - 1, 0) == CB_ERR) SendDlgItemMessageW(d->dlg, C_TYPE, CB_SETCURSEL, 0, 0);
    type156(d);
    if (!o->lpstrFilter && !n) { EnableWindow(GetDlgItem(d->dlg, C_TYPE), FALSE); d->spec[0] = 0; }
    if (o->Flags & OFN_HIDEREADONLY) ShowWindow(GetDlgItem(d->dlg, X_RO), SW_HIDE); else CheckDlgButton(d->dlg, X_RO, (o->Flags & OFN_READONLY) != 0);
    if (!(o->Flags & OFN_SHOWHELP)) ShowWindow(GetDlgItem(d->dlg, B_HELP), SW_HIDE);
    if ((o->Flags & (OFN_HIDEREADONLY | OFN_SHOWHELP)) == OFN_HIDEREADONLY) {      /* nothing in the last row: the dialog ends above it, as on later systems */
        RECT c, h, q;
        GetWindowRect(GetDlgItem(d->dlg, IDCANCEL), &c); GetWindowRect(GetDlgItem(d->dlg, B_HELP), &h); GetWindowRect(d->dlg, &q);
        if (h.bottom > c.bottom) SetWindowPos(d->dlg, NULL, 0, 0, q.right - q.left, q.bottom - q.top - (h.bottom - c.bottom), SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
    if (o->lpstrDefExt) { s = o->lpstrDefExt; while (*s == '.') s++; cpy156(d->defext, s, 16); for (i = 0; d->defext[i]; i++) if (d->defext[i] == ';' || d->defext[i] == ' ') d->defext[i] = 0; }
    /* the folder and the name to start with */
    dir[0] = name[0] = 0;
    if (o->lpstrFile && o->lpstrFile[0]) {
        cpy156(name, o->lpstrFile, MAX_PATH); for (i = lstrlenW(name); i > 0 && name[i - 1] != '\\' && name[i - 1] != ':'; i--) ;
        if (i) { cpy156(dir, name, MAX_PATH); dir[i] = 0; memmove(name, name + i, (SIZE_T)(lstrlenW(name + i) + 1) * sizeof(WCHAR)); }
    }
    if (!dir[0] && o->lpstrInitialDir && o->lpstrInitialDir[0]) { cpy156(dir, o->lpstrInitialDir, MAX_PATH); }
    if (dir[0]) { trim156(dir); a = isroot156(dir) ? FILE_ATTRIBUTE_DIRECTORY : rex_GetFileAttributesW(dir); if (a == 0xFFFFFFFFUL || !(a & FILE_ATTRIBUTE_DIRECTORY)) dir[0] = 0; }
    if (!dir[0]) GetCurrentDirectoryW(MAX_PATH, dir);
    { WCHAR lg[MAX_PATH * 2]; const WCHAR *q = rexsh_lfn_long(dir, lg, MAX_PATH * 2); if (q && q != dir) cpy156(dir, q, MAX_PATH); }
    if (name[0]) { for (i = 0; name[i] && name[i] != '*' && name[i] != '?'; i++) ; if (name[i]) { cpy156(d->spec, name, MAX_PATH); } SetDlgItemTextW(d->dlg, E_NAME, name); }
    name156(d, 1);
    child156(d); name156(d, 0);
    go156(d, dir);
    {   /* in the middle of its owner, or of the screen, and on the screen */
        RECT q, p; int x, y, sx = GetSystemMetrics(SM_CXSCREEN), sy = GetSystemMetrics(SM_CYSCREEN);
        GetWindowRect(d->dlg, &q);
        if (o->hwndOwner && IsWindowVisible(o->hwndOwner) && !IsIconic(o->hwndOwner)) { GetWindowRect(o->hwndOwner, &p); x = p.left + 20; y = p.top + 40; }
        else { x = (sx - (q.right - q.left)) / 2; y = (sy - (q.bottom - q.top)) / 3; }
        if (x + q.right - q.left > sx) x = sx - (q.right - q.left);
        if (y + q.bottom - q.top > sy) y = sy - (q.bottom - q.top);
        SetWindowPos(d->dlg, NULL, x < 0 ? 0 : x, y < 0 ? 0 : y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
    sized156(d);
    d->ready = 1;
    fit156(d, 0);
    tell156(d, CDN_INITDONE_); tell156(d, CDN_FOLDERCHANGE_);
}
static LRESULT note156(FD156 *d, NMHDR *h)
{
    if (h->hwndFrom == d->list) switch ((int)h->code) {
    case -101: { NMLV156 *n = (NMLV156 *)h; if ((n->uChanged & 8) && ((n->uNewState ^ n->uOldState) & 2)) picked156(d); return 0; }     /* LVN_ITEMCHANGED: the selection */
    case -3:  case -114: {                                                                    /* NM_DBLCLK, LVN_ITEMACTIVATE */
        int i = next156(d, -1, 2);
        if (h->code == (UINT)-114) return 0;
        if (i >= 0 && i < d->n) { SetFocus(d->list); PostMessageW(d->dlg, WM_COMMAND, IDOK, 0); }
        return 0; }
    case -108: { NMLV156 *n = (NMLV156 *)h; if (d->col == n->iSubItem) d->down = !d->down; else { d->col = n->iSubItem; d->down = 0; } if (d->dir[0]) { sort156(d); show156(d); } return 0; }
    case -155: {                                                                              /* LVN_KEYDOWN */
        WORD k = *(WORD *)(h + 1);
        if (k == VK_BACK) up1_156(d); else if (k == VK_F5) read156(d); else if (k == VK_F2) { int i = next156(d, -1, 1); if (i >= 0) SendMessageW(d->list, LVM_EDIT156, i, 0); }
        return 0; }
    case -175: case -105: return !d->dir[0];                                                  /* LVN_BEGINLABELEDIT: drives keep their names */
    case -176: {                                                                              /* LVN_ENDLABELEDITW */
        NMDI156 *n = (NMDI156 *)h; WCHAR a[MAX_PATH], b[MAX_PATH]; int i = n->item.iItem;
        if (!n->item.pszText || !n->item.pszText[0] || i < 0 || i >= d->n || !cmp156(n->item.pszText, d->e[i].name)) return 0;
        join156(a, d->dir, d->e[i].name); join156(b, d->dir, n->item.pszText);
        if (!rex_MoveFileW(a, b)) { ask156(d, a, L"\nCannot be renamed.", MB_OK | MB_ICONEXCLAMATION); return 0; }
        PostMessageW(d->dlg, WM_COMMAND, 0xA0F0, 0);
        return 1; }
    }
    if (h->code == (UINT)-530 || h->code == (UINT)-520) {                                     /* TTN_NEEDTEXTW, A: the tool bar's hints */
        const WCHAR *s = NULL; TTT156 *t = (TTT156 *)h;
        switch (h->idFrom) { case TB_UP: s = L"Up One Level"; break; case TB_NEW: s = L"Create New Folder"; break; case TB_LIST: s = L"List"; break; case TB_DETAILS: s = L"Details"; break; }
        if (!s) return 0;
        if (h->code == (UINT)-530) { lstrcpyW(t->szText, s); t->lpszText = t->szText; }
        else { char *a = (char *)t->szText; WideCharToMultiByte(CP_ACP, 0, s, -1, a, 80, NULL, NULL); t->lpszText = (LPWSTR)a; }
    }
    return 0;
}
static BOOL CALLBACK dlg156(HWND h, UINT m, WPARAM w, LPARAM l)
{
    FD156 *d = m == WM_INITDIALOG ? (FD156 *)l : (FD156 *)GetPropA(h, P156);
    if (!d) return FALSE;
    if (m >= CDM_FIRST_ && m <= CDM_FIRST_ + 6) { RESULT156(h, cdm156(d, m, w, l)); return TRUE; }
    if (m >= WM_CTLCOLORMSGBOX && m <= WM_CTLCOLORSTATIC) { HBRUSH b = rexsh_look3d(m, (HDC)w, (HWND)l); return (BOOL)(INT_PTR)b; }
    switch (m) {
    case WM_INITDIALOG:
        SetPropA(h, P156, (HANDLE)d); d->dlg = h;
        init156(d);
        SetFocus(GetDlgItem(h, E_NAME)); SendDlgItemMessageW(h, E_NAME, EM_SETSEL, 0, -1);
        return FALSE;
    case WM_NCDESTROY: RemovePropA(h, P156); if (d && d->barpic) { DeleteObject(d->barpic); d->barpic = NULL; } return FALSE;
    case WM_SIZE: if (d->ready && w != SIZE_MINIMIZED) sized156(d); return FALSE;
    case WM_NOTIFY: RESULT156(h, note156(d, (NMHDR *)l)); return TRUE;
    case WM_MEASUREITEM: { MEASUREITEMSTRUCT *q = (MEASUREITEMSTRUCT *)l; if (q->CtlType != ODT_COMBOBOX) return FALSE; q->itemHeight = 17; return TRUE; }
    case WM_DRAWITEM: { const DRAWITEMSTRUCT *q = (const DRAWITEMSTRUCT *)l; if (q->CtlID != C_LOOK) return FALSE; drawlook156(q, (int)q->itemID >= 0 && (int)q->itemID < d->nlook ? d->look[q->itemID].text : NULL, (int)q->itemID >= 0 && (int)q->itemID < d->nlook ? d->look[q->itemID].icon : -1, (int)q->itemID >= 0 && (int)q->itemID < d->nlook ? d->look[q->itemID].indent : 0, d->il); return TRUE; }
    case WM_COMMAND:
        switch (LOWORD(w)) {
        case IDOK: ok156(d); return TRUE;
        case IDCANCEL: rex_EndDialog(h, IDCANCEL); return TRUE;
        case B_HELP: { static UINT hm; if (!hm) hm = RegisterWindowMessageA("commdlg_help"); if (d->child) tell156(d, CDN_HELP_); else if (d->o->hwndOwner) SendMessageW(d->o->hwndOwner, hm, (WPARAM)h, (LPARAM)d->orig); return TRUE; }
        case TB_UP: up1_156(d); return TRUE;
        case TB_NEW: newdir156(d); return TRUE;
        case TB_LIST: d->details = 0; view156(d->list, LVS_LIST156); return TRUE;
        case TB_DETAILS: d->details = 1; view156(d->list, LVS_REPORT156); show156(d); return TRUE;
        case 0xA0F0: read156(d); return TRUE;
        case C_TYPE: if (HIWORD(w) == CBN_SELCHANGE) { type156(d); read156(d); tell156(d, CDN_TYPECHANGE_); } return TRUE;
        case C_LOOK:
            if (HIWORD(w) == CBN_SELCHANGE && !d->noedit && !SendMessageW((HWND)l, CB_GETDROPPEDSTATE, 0, 0)) goto pick;
            if (HIWORD(w) == CBN_CLOSEUP && !d->noedit) {
                int i; WCHAR p[MAX_PATH];
            pick:
                i = (int)SendDlgItemMessageW(h, C_LOOK, CB_GETCURSEL, 0, 0);
                if (i >= 0 && i < d->nlook) { cpy156(p, d->look[i].path, MAX_PATH); if (cmp156(p, d->dir)) go156(d, p); }
            }
            return TRUE;
        }
        break;
    }
    return FALSE;
}

/* ---- the template: the dialog of Windows 95 and NT 4.0 ---- */
typedef struct { WORD *p; WORD *n; } T156;
static void w156(T156 *t, WORD v) { *t->p++ = v; }
static void s156(T156 *t, const char *s) { do *t->p++ = (WORD)(BYTE)*s; while (*s++); }
static void item156(T156 *t, WORD cls, WORD id, DWORD st, int x, int y, int cx, int cy, const char *text)
{
    if ((ULONG_PTR)t->p & 2) *t->p++ = 0;
    st |= WS_CHILD | WS_VISIBLE;
    w156(t, LOWORD(st)); w156(t, HIWORD(st)); w156(t, 0); w156(t, 0); w156(t, (WORD)x); w156(t, (WORD)y); w156(t, (WORD)cx); w156(t, (WORD)cy); w156(t, id);
    w156(t, 0xFFFF); w156(t, cls); s156(t, text); w156(t, 0); (*t->n)++;
}
static WORD *template156(int save, int sizing)
{
    WORD *b = (WORD *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 4096); T156 t; DWORD st = (sizing ? WS_THICKFRAME : DS_MODALFRAME) | DS_SETFONT | WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN;
    enum { BTN = 0x80, EDT = 0x81, STA = 0x82, LST = 0x83, CMB = 0x85 };
    if (!b) return NULL;
    t.p = b; w156(&t, LOWORD(st)); w156(&t, HIWORD(st)); w156(&t, 0); w156(&t, 0); t.n = t.p; w156(&t, 0);
    w156(&t, 0); w156(&t, 0); w156(&t, 280); w156(&t, 164); w156(&t, 0); w156(&t, 0); s156(&t, save ? "Save As" : "Open"); w156(&t, 8); s156(&t, "MS Sans Serif");
    item156(&t, STA, S_LOOK, SS_LEFT, 7, 6, 28, 8, save ? "Save &in:" : "Look &in:");
    item156(&t, CMB, C_LOOK, CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED | CBS_HASSTRINGS | WS_VSCROLL | WS_TABSTOP, 38, 3, 143, 130, "");
    item156(&t, STA, S_BAR, SS_LEFT, 187, 2, 90, 17, "");
    item156(&t, LST, L_OLD, LBS_NOINTEGRALHEIGHT | WS_BORDER, 4, 20, 272, 85, "");
    item156(&t, STA, S_NAME, SS_LEFT, 5, 112, 40, 8, "File &name:");
    item156(&t, EDT, E_NAME, ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP, 54, 110, 155, 12, "");
    item156(&t, STA, S_TYPE, SS_LEFT, 5, 131, 46, 8, save ? "Save as &type:" : "Files of &type:");
    item156(&t, CMB, C_TYPE, CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 54, 129, 155, 100, "");
    item156(&t, BTN, X_RO, BS_AUTOCHECKBOX | WS_TABSTOP, 54, 147, 90, 10, "Open as &read-only");
    item156(&t, BTN, IDOK, BS_DEFPUSHBUTTON | WS_TABSTOP, 222, 110, 50, 14, save ? "&Save" : "&Open");
    item156(&t, BTN, IDCANCEL, BS_PUSHBUTTON | WS_TABSTOP, 222, 128, 50, 14, "Cancel");
    item156(&t, BTN, B_HELP, BS_PUSHBUTTON | WS_TABSTOP, 222, 146, 50, 14, "&Help");
    return b;
}
static DWORD g_err156; static int g_ours156;
/* -1: this dialog is not for the request, or cannot be shown */
int rexsh_filedlg(OPENFILENAMEW *o, void *orig, int ansi, int save)
{
    FD156 *d; WORD *t; INT_PTR r;
    if (!(o->Flags & EXPL_) && (o->Flags & (OFN_ENABLEHOOK | OFN_ENABLETEMPLATE | OFN_ENABLETEMPLATEHANDLE | OFN_ALLOWMULTISELECT))) return -1;      /* made for the old one */
    if (!rexsh_cc_ready()) return -1;
    d = (FD156 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *d); t = template156(save, (o->Flags & 0x00800000UL /* OFN_ENABLESIZING */) != 0);
    if (d) d->look = (L156 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 64 * sizeof(L156));
    if (!d || !t || !d->look) { if (d) HeapFree(GetProcessHeap(), 0, d); if (t) HeapFree(GetProcessHeap(), 0, t); return -1; }
    d->o = o; d->orig = orig ? orig : (void *)o; d->ansi = ansi; d->save = save; d->multi = (o->Flags & OFN_ALLOWMULTISELECT) != 0;
    r = rex_DialogBoxIndirectParamW(GetModuleHandleA(NULL), (LPCDLGTEMPLATEW)t, o->hwndOwner, (DLGPROC)dlg156, (LPARAM)d);
    rexsh_trace("file dialog of Windows 95", save ? "save" : "open", (DWORD)r, d->err);
    g_ours156 = 1; g_err156 = r == -1 ? 0x0006 /* CDERR_LOADRESFAILURE */ : d->err;
    clear156(d); if (d->e) HeapFree(GetProcessHeap(), 0, d->e);
    HeapFree(GetProcessHeap(), 0, d->look); HeapFree(GetProcessHeap(), 0, d); HeapFree(GetProcessHeap(), 0, t);
    return r == -1 ? -1 : r == IDOK;
}
void rexsh_filedlg_other(void) { g_ours156 = 0; }              /* the next dialog is COMDLG32's */
REXAPI DWORD WINAPI rex_CommDlgExtendedError(void)
{
    typedef DWORD (WINAPI *P)(void); HMODULE m = GetModuleHandleA("COMDLG32.DLL"); P f;
    if (g_ours156) return g_err156;
    if (!m) m = LoadLibraryA("COMDLG32.DLL");
    f = m ? (P)GetProcAddress(m, "CommDlgExtendedError") : NULL;
    return f ? f() : 0;
}
