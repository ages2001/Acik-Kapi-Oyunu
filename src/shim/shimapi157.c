/*
 * RetroExtender - REXSHIM batch 157: "Browse for Folder" with its tree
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
 * SHBrowseForFolder shows a tree since Windows 95: Desktop, My Documents, My
 * Computer, the drives and their folders.  Windows NT 3.x's SHELL32 has no
 * such dialog; shimapi50.c's was a list of one folder's folders.  This one is
 * made of the common controls RetroExtender brings (shimapi156.c) and is used
 * wherever they are there; else the list stays.  On Windows 95 and NT 4.0 it
 * is shown for what their own dialog does not know: UNICODE requests (95) and
 * those for a button for new folders or a box for the name.  The program's callback gets
 * BFFM_INITIALIZED, BFFM_SELCHANGED and BFFM_VALIDATEFAILED and may send
 * BFFM_SETSELECTION, BFFM_ENABLEOK, BFFM_SETSTATUSTEXT, BFFM_SETOKTEXT.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "../common/rexlegacy.h"

#define REXAPI

typedef int (CALLBACK *CB157)(HWND, UINT, LPARAM, LPARAM);
typedef struct { HWND owner; const BYTE *root; LPWSTR name; LPCWSTR title; UINT fl; CB157 fn; LPARAM lp; int image; } BI157;
typedef struct { UINT mask; HANDLE hItem; UINT state, stateMask; LPWSTR pszText; int cchTextMax, iImage, iSelectedImage, cChildren; LPARAM lParam; int iIntegral; } TVI157;
typedef struct { HANDLE hParent, hInsertAfter; TVI157 item; } TVINS157;
typedef struct { UINT mask; HANDLE hItem; UINT state, stateMask; LPWSTR pszText; int cchTextMax, iImage, iSelectedImage, cChildren; LPARAM lParam; } TVIN157;     /* as in notifications: without iIntegral */
typedef struct { NMHDR hdr; UINT action; TVIN157 itemOld, itemNew; POINT pt; } NMTV157;
typedef struct { NMHDR hdr; TVIN157 item; } NMTVDI157;
#define TVM157(n) (0x1100 + (n))
enum { K_FOLDER = 0, K_DESKTOP = 1, K_DOCS = 2, K_COMPUTER = 3, K_ROOT = 4 };              /* else a drive's letter */
enum { ID_TITLE = 0x3742, ID_STATUS = 0x3743, ID_TREE = 0x3741, ID_EDIT = 0x3744, ID_ELAB = 0x3748, ID_NEW = 0x3746 };
typedef struct { BI157 *bi; int ansi, quiet; WCHAR root[MAX_PATH], sel[MAX_PATH]; HWND tree; BYTE *result; } BT157;

HINSTANCE rexsh_ccinst(const WCHAR *cls);                                             /* shimapi25.c */
int rexsh_cc_ready(void);                                                            /* shimapi156.c */
int rexsh_sys_icon(int res, int sm, HANDLE *il);                                      /* shimapi50.c */
BYTE *rexsh_path_pidl(const WCHAR *path);
HRESULT WINAPI rex_SHGetSpecialFolderLocation(HWND w, int csidl, BYTE **out);
int rexsh_pidl_path(const BYTE *p, WCHAR *out, int cap);
void WINAPI rex_CoTaskMemFree(void *p);
HBRUSH rexsh_look3d(UINT m, HDC dc, HWND ctl);
HRESULT WINAPI rex_SHGetFolderPathW(HWND w, int csidl, HANDLE tok, DWORD fl, LPWSTR out);
HANDLE WINAPI rex_FindFirstFileW(LPCWSTR p, WIN32_FIND_DATAW *d);
BOOL WINAPI rex_FindNextFileW(HANDLE h, WIN32_FIND_DATAW *d);
BOOL WINAPI rex_FindClose(HANDLE h);
DWORD WINAPI rex_GetFileAttributesW(LPCWSTR p);
BOOL WINAPI rex_CreateDirectoryW(LPCWSTR p, LPSECURITY_ATTRIBUTES sa);
BOOL WINAPI rex_MoveFileW(LPCWSTR a, LPCWSTR b);
INT_PTR WINAPI rex_DialogBoxIndirectParamW(HINSTANCE hi, LPCDLGTEMPLATEW t, HWND par, DLGPROC p, LPARAM l);
BOOL WINAPI rex_EndDialog(HWND h, INT_PTR result);      /* (the loop of a dialog shown by it runs in shimapi25.c on NT 3.x: the system's would only hide the dialog) */
const WCHAR *rexsh_lfn_long(const WCHAR *in, WCHAR *out, int cap);
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);

static void cpy157(WCHAR *d, const WCHAR *s, int cap) { int i; for (i = 0; s && s[i] && i < cap - 1; i++) d[i] = s[i]; d[i] = 0; }
static WCHAR up157(WCHAR c) { return c >= 'a' && c <= 'z' ? (WCHAR)(c - 32) : c >= 0xE0 && c <= 0xFE && c != 0xF7 ? (WCHAR)(c - 32) : c; }
static int cmp157(const WCHAR *a, const WCHAR *b) { while (*a && up157(*a) == up157(*b)) { a++; b++; } return (int)up157(*a) - (int)up157(*b); }
static void join157(WCHAR *o, const WCHAR *dir, const WCHAR *name)
{
    int n = lstrlenW(dir);
    if (n + lstrlenW(name) + 2 > MAX_PATH) { o[0] = 0; return; }
    if (o != dir) lstrcpyW(o, dir);
    if (n && o[n - 1] != '\\') { o[n++] = '\\'; o[n] = 0; }
    lstrcpyW(o + n, name);
}
static LRESULT tv157(BT157 *t, UINT m, WPARAM w, LPARAM l) { return SendMessageW(t->tree, m, w, l); }
static HANDLE next157(BT157 *t, UINT how, HANDLE i) { return (HANDLE)tv157(t, TVM157(10), how, (LPARAM)i); }       /* TVGN_ROOT 0, NEXT 1, PARENT 3, CHILD 4, CARET 9 */
static LPARAM item157(BT157 *t, HANDLE i, WCHAR *text)
{
    TVI157 v; memset(&v, 0, sizeof v); v.mask = 0x10 | 4 | (text ? 1 : 0); v.hItem = i; v.pszText = text; v.cchTextMax = MAX_PATH;
    if (text) text[0] = 0;
    return tv157(t, TVM157(62), 0, (LPARAM)&v) ? v.lParam : -1;
}
/* the path of an item: 0 = it is none (My Computer) */
static int path157(BT157 *t, HANDLE i, WCHAR *out)
{
    WCHAR n[MAX_PATH], p[MAX_PATH]; LPARAM k; HANDLE up;
    if (!i) return 0;
    k = item157(t, i, n);
    if (k == K_COMPUTER || k == -1) return 0;
    if (k == K_DESKTOP) return rex_SHGetFolderPathW(NULL, 0x10, NULL, 0, out) == 0 && out[0];
    if (k == K_DOCS) return rex_SHGetFolderPathW(NULL, 5, NULL, 0, out) == 0 && out[0];
    if (k == K_ROOT) { cpy157(out, t->root, MAX_PATH); return 1; }
    if (k >= 'A' && k <= 'Z') { out[0] = (WCHAR)k; out[1] = ':'; out[2] = '\\'; out[3] = 0; return 1; }
    up = next157(t, 3, i);
    if (!up || !path157(t, up, p)) return 0;
    join157(out, p, n);
    return out[0] != 0;
}
static int hidden157(const WIN32_FIND_DATAW *f)
{
    if (!(f->dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || (f->dwFileAttributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM))) return 1;
    if (f->cFileName[0] == '.' && (!f->cFileName[1] || (f->cFileName[1] == '.' && !f->cFileName[2]))) return 1;
    return !cmp157(f->cFileName, L"_REX");                /* RetroExtender's own */
}
static int hassub157(const WCHAR *path)
{
    WCHAR p[MAX_PATH]; WIN32_FIND_DATAW f; HANDLE h; int r = 0;
    join157(p, path, L"*.*"); h = rex_FindFirstFileW(p, &f);
    if (h == INVALID_HANDLE_VALUE) return 0;
    do r = !hidden157(&f); while (!r && rex_FindNextFileW(h, &f));
    rex_FindClose(h);
    return r;
}
static HANDLE add157(BT157 *t, HANDLE par, const WCHAR *text, int icon, int open, int kids, LPARAM kind, int sort)
{
    TVINS157 n; HANDLE il;
    memset(&n, 0, sizeof n); n.hParent = par; n.hInsertAfter = (HANDLE)(LONG_PTR)(sort ? -0xFFFD : -0xFFFE);        /* TVI_SORT, TVI_LAST */
    n.item.mask = 1 | 2 | 4 | 0x20 | 0x40; n.item.pszText = (LPWSTR)text; n.item.iImage = rexsh_sys_icon(icon, 1, &il); n.item.iSelectedImage = rexsh_sys_icon(open, 1, &il); n.item.cChildren = kids; n.item.lParam = kind;
    return (HANDLE)tv157(t, TVM157(50), 0, (LPARAM)&n);
}
/* the folders below an item, once */
static void fill157(BT157 *t, HANDLE i)
{
    WCHAR p[MAX_PATH], q[MAX_PATH]; WIN32_FIND_DATAW f; HANDLE h; int n = 0; LPARAM k = item157(t, i, NULL); HCURSOR old; UINT em;
    if (next157(t, 4, i) || k == K_COMPUTER || k == K_DESKTOP || !path157(t, i, p)) return;
    old = SetCursor(LoadCursorA(NULL, IDC_WAIT)); em = SetErrorMode(SEM_FAILCRITICALERRORS);
    join157(q, p, L"*.*"); h = rex_FindFirstFileW(q, &f);
    if (h != INVALID_HANDLE_VALUE) {
        do { if (hidden157(&f)) continue; join157(q, p, f.cFileName); add157(t, i, f.cFileName, 1, 2, hassub157(q), K_FOLDER, 1); n++; } while (rex_FindNextFileW(h, &f));
        rex_FindClose(h);
    }
    SetErrorMode(em);
    if (!n) { TVI157 v; memset(&v, 0, sizeof v); v.mask = 0x40; v.hItem = i; v.cChildren = 0; tv157(t, TVM157(63), 0, (LPARAM)&v); }
    SetCursor(old);
}
static void drives157(BT157 *t, HANDLE par)
{
    DWORD m = GetLogicalDrives(); int i;
    for (i = 0; i < 26; i++) if (m & (1UL << i)) {
        WCHAR r[4], l[40], x[64]; UINT k; int res = 5, kids = 1; DWORD sn, ml, ff;
        r[0] = (WCHAR)('A' + i); r[1] = ':'; r[2] = '\\'; r[3] = 0; l[0] = 0; k = GetDriveTypeW(r);
        if (k == DRIVE_REMOVABLE) { cpy157(l, i < 2 ? L"3\x00BD Floppy" : L"Removable Disk", 40); res = 8; }
        else if (k == DRIVE_CDROM) { cpy157(l, L"Compact Disc", 40); res = 9; }
        else if (k == DRIVE_REMOTE) cpy157(l, L"Network Drive", 40);
        else { if (!GetVolumeInformationW(r, l, 40, &sn, &ml, &ff, NULL, 0)) l[0] = 0; kids = hassub157(r); }
        wsprintfW(x, l[0] ? L"%s (%c:)" : L"%s(%c:)", l, 'A' + i);
        add157(t, par, x, res, res, kids, 'A' + i, 0);
    }
}
/* opens the tree down to a path and selects it */
static int select157(BT157 *t, const WCHAR *path)
{
    HANDLE i = next157(t, 0, NULL), c; WCHAR p[MAX_PATH], lg[MAX_PATH * 2], n[MAX_PATH]; const WCHAR *q, *s; int k, first = 1; DWORD a;
    q = rexsh_lfn_long(path, lg, MAX_PATH * 2); if (!q) q = path;
    cpy157(p, q, MAX_PATH); k = lstrlenW(p); if (k > 3 && p[k - 1] == '\\') p[k - 1] = 0;
    if (k == 2 && p[1] == ':') { p[2] = '\\'; p[3] = 0; }
    a = p[3] || p[0] == '\\' ? rex_GetFileAttributesW(p) : FILE_ATTRIBUTE_DIRECTORY;
    if (!p[0] || a == 0xFFFFFFFFUL || !(a & FILE_ATTRIBUTE_DIRECTORY)) return 0;
    if (t->root[0]) {
        k = lstrlenW(t->root);
        for (s = p, q = t->root; *q && up157(*q) == up157(*s); q++, s++) ;
        if (*q || (*s && *s != '\\' && t->root[k - 1] != '\\')) return 0;
        if (*s == '\\') s++;
    } else {
        if (p[1] != ':') return 0;
        for (c = next157(t, 4, i); c && item157(t, c, NULL) != K_COMPUTER; c = next157(t, 1, c)) ;
        if (!c) return 0;
        for (i = next157(t, 4, c); i && item157(t, i, NULL) != (LPARAM)up157(p[0]); i = next157(t, 1, i)) ;
        if (!i) return 0;
        s = p + 3;
    }
    while (*s) {
        for (k = 0; *s && *s != '\\'; s++) if (k < MAX_PATH - 1) n[k++] = *s;
        n[k] = 0; if (*s) s++;
        fill157(t, i);
        for (c = next157(t, 4, i); c; c = next157(t, 1, c)) { WCHAR x[MAX_PATH]; item157(t, c, x); if (!cmp157(x, n)) break; }
        if (!c) break;
        tv157(t, TVM157(2), 2, (LPARAM)i);                    /* TVE_EXPAND */
        i = c; first = 0;
    }
    (void)first;
    tv157(t, TVM157(11), 9, (LPARAM)i); tv157(t, TVM157(20), 0, (LPARAM)i);
    return 1;
}
static void call157(BT157 *t, HWND d, UINT m, LPARAM l) { if (t->bi->fn) t->bi->fn(d, m, l, t->bi->lp); }
static void picked157(BT157 *t, HWND d)
{
    HANDLE i = next157(t, 9, NULL); BYTE *p = NULL; int ok = path157(t, i, t->sel);
    if (!ok) t->sel[0] = 0;
    EnableWindow(GetDlgItem(d, IDOK), ok || !(t->bi->fl & 1 /* BIF_RETURNONLYFSDIRS */));
    if (t->bi->fl & 0x10) { WCHAR n[MAX_PATH]; item157(t, i, n); SetDlgItemTextW(d, ID_EDIT, n); }
    EnableWindow(GetDlgItem(d, ID_NEW), ok);
    if (t->quiet) return;
    if (ok) p = rexsh_path_pidl(t->sel);
    call157(t, d, 2 /* BFFM_SELCHANGED */, (LPARAM)p);
    if (p) rex_CoTaskMemFree(p);
}
static void new157(BT157 *t, HWND d)
{
    WCHAR p[MAX_PATH], n[40]; int k; HANDLE i = next157(t, 9, NULL), c; TVI157 v;
    if (!path157(t, i, t->sel)) return;
    for (k = 1; k < 100; k++) { if (k == 1) lstrcpyW(n, L"New Folder"); else wsprintfW(n, L"New Folder (%d)", k); join157(p, t->sel, n); if (rex_GetFileAttributesW(p) == 0xFFFFFFFFUL) break; }
    fill157(t, i);
    if (!rex_CreateDirectoryW(p, NULL)) { MessageBoxW(d, L"The folder could not be created.", L"Browse for Folder", MB_OK | MB_ICONEXCLAMATION); return; }
    memset(&v, 0, sizeof v); v.mask = 0x40; v.hItem = i; v.cChildren = 1; tv157(t, TVM157(63), 0, (LPARAM)&v);
    c = add157(t, i, n, 1, 2, 0, K_FOLDER, 1);
    tv157(t, TVM157(2), 2, (LPARAM)i); tv157(t, TVM157(11), 9, (LPARAM)c); SetFocus(t->tree); tv157(t, TVM157(65), 0, (LPARAM)c);       /* TVM_EDITLABELW */
}
static void ok157(BT157 *t, HWND d)
{
    HANDLE i = next157(t, 9, NULL); WCHAR n[MAX_PATH], e[MAX_PATH];
    item157(t, i, n);
    if (t->bi->fl & 0x10 /* BIF_EDITBOX */) {
        GetDlgItemTextW(d, ID_EDIT, e, MAX_PATH);
        if (e[0] && cmp157(e, n)) {                           /* typed: a path, or a name below the selected folder */
            WCHAR p[MAX_PATH]; if (e[1] == ':' || e[0] == '\\') cpy157(p, e, MAX_PATH); else join157(p, t->sel, e);
            if (!select157(t, p)) {
                if (t->bi->fl & 0x20 /* BIF_VALIDATE */) {
                    int stay; char a[MAX_PATH];
                    WideCharToMultiByte(CP_ACP, 0, e, -1, a, MAX_PATH, NULL, NULL);
                    stay = t->bi->fn ? t->bi->fn(d, t->ansi ? 3 : 4 /* BFFM_VALIDATEFAILED */, t->ansi ? (LPARAM)a : (LPARAM)e, t->bi->lp) : 0;
                    if (!stay) rex_EndDialog(d, IDCANCEL);
                } else MessageBeep(MB_ICONEXCLAMATION);
                return;
            }
            i = next157(t, 9, NULL); item157(t, i, n);
        }
    }
    /* My Computer is no folder: its own identifier.  With BIF_RETURNONLYFSDIRS the button is grey then - unless the program
     * wants its OK all the same (InstallShield puts a field for the path into this dialog, and takes the text of that) */
    if (path157(t, i, t->sel)) t->result = rexsh_path_pidl(t->sel);
    else {
        if ((t->bi->fl & 1) && !IsWindowEnabled(GetDlgItem(d, IDOK))) return;
        t->sel[0] = 0; t->result = NULL;
        if (rex_SHGetSpecialFolderLocation(NULL, 0x11 /* CSIDL_DRIVES */, &t->result) != 0) t->result = rexsh_path_pidl(t->sel);
    }
    if (t->bi->name) { if (t->ansi) WideCharToMultiByte(CP_ACP, 0, n, -1, (char *)t->bi->name, MAX_PATH, NULL, NULL); else cpy157(t->bi->name, n, MAX_PATH); }
    t->bi->image = 0;
    rex_EndDialog(d, IDOK);
}
static const char P157[] = "RexFolderDialog";
static void init157(BT157 *t, HWND d)
{
    RECT r, q; HWND w = GetDlgItem(d, ID_TREE), k; HANDLE il, i, c; int dy, edit = (t->bi->fl & 0x10) != 0, sx = GetSystemMetrics(SM_CXSCREEN), sy = GetSystemMetrics(SM_CYSCREEN), stat = (t->bi->fl & 4) != 0;
    if (t->bi->title) { if (t->ansi) SetDlgItemTextA(d, ID_TITLE, (LPCSTR)t->bi->title); else SetDlgItemTextW(d, ID_TITLE, t->bi->title); }
    if (!stat) ShowWindow(GetDlgItem(d, ID_STATUS), SW_HIDE);
    if (!(t->bi->fl & 0x40 /* BIF_NEWDIALOGSTYLE */) || (t->bi->fl & 0x200)) ShowWindow(GetDlgItem(d, ID_NEW), SW_HIDE);
    GetWindowRect(w, &r); MapWindowPoints(NULL, d, (POINT *)&r, 2); GetWindowRect(GetDlgItem(d, ID_EDIT), &q); MapWindowPoints(NULL, d, (POINT *)&q, 2);
    if (!edit) { ShowWindow(GetDlgItem(d, ID_EDIT), SW_HIDE); ShowWindow(GetDlgItem(d, ID_ELAB), SW_HIDE); r.bottom = q.bottom; }
    if (!stat) { GetWindowRect(GetDlgItem(d, ID_STATUS), &q); MapWindowPoints(NULL, d, (POINT *)&q, 2); r.top = q.top; }
    (void)dy; ShowWindow(w, SW_HIDE);
    t->tree = CreateWindowExW(0, L"SysTreeView32", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_BORDER | 1 | 2 | 4 | 0x20 | ((t->bi->fl & 0x40) ? 8 : 0) /* HASBUTTONS, HASLINES, LINESATROOT, SHOWSELALWAYS, EDITLABELS */,
                              r.left, r.top, r.right - r.left, r.bottom - r.top, d, (HMENU)(ULONG_PTR)(ID_TREE + 0x100), rexsh_ccinst(L"SysTreeView32"), NULL);
    SetWindowPos(t->tree, w, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    SendMessageW(t->tree, WM_SETFONT, SendMessageW(d, WM_GETFONT, 0, 0), 0);
    rexsh_sys_icon(1, 1, &il); tv157(t, TVM157(9), 0, (LPARAM)il);
    t->quiet = 1;
    if (t->root[0]) {
        const WCHAR *s = t->root, *n; for (n = s; *s; s++) if (*s == '\\' && s[1]) n = s + 1;
        i = add157(t, (HANDLE)(LONG_PTR)-0x10000, n, 1, 2, 1, K_ROOT, 0); fill157(t, i); tv157(t, TVM157(2), 2, (LPARAM)i);
    } else {
        WCHAR p[MAX_PATH]; p[0] = 0;
        i = add157(t, (HANDLE)(LONG_PTR)-0x10000, L"Desktop", 11, 11, 1, K_DESKTOP, 0);
        if (rex_SHGetFolderPathW(NULL, 5, NULL, 0, p) == 0 && p[0] && rex_GetFileAttributesW(p) != 0xFFFFFFFFUL) add157(t, i, L"My Documents", 1, 2, hassub157(p), K_DOCS, 0);
        c = add157(t, i, L"My Computer", 10, 10, 1, K_COMPUTER, 0); drives157(t, c);
        tv157(t, TVM157(2), 2, (LPARAM)i); tv157(t, TVM157(2), 2, (LPARAM)c);
        i = c;
    }
    tv157(t, TVM157(11), 9, (LPARAM)i);
    t->quiet = 0;
    picked157(t, d);
    GetWindowRect(d, &r); k = t->bi->owner;
    if (k && IsWindowVisible(k) && !IsIconic(k)) GetWindowRect(k, &q); else SetRect(&q, 0, 0, sx, sy);
    q.left += ((q.right - q.left) - (r.right - r.left)) / 2; q.top += ((q.bottom - q.top) - (r.bottom - r.top)) / 2;
    if (q.left + r.right - r.left > sx) q.left = sx - (r.right - r.left);
    if (q.top + r.bottom - r.top > sy) q.top = sy - (r.bottom - r.top);
    SetWindowPos(d, NULL, q.left < 0 ? 0 : q.left, q.top < 0 ? 0 : q.top, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    SetFocus(t->tree);
    call157(t, d, 1 /* BFFM_INITIALIZED */, 0);
}
static BOOL CALLBACK dlg157(HWND d, UINT m, WPARAM w, LPARAM l)
{
    BT157 *t = m == WM_INITDIALOG ? (BT157 *)l : (BT157 *)GetPropA(d, P157); WCHAR p[MAX_PATH];
    if (!t) return FALSE;
    if (m >= WM_CTLCOLORMSGBOX && m <= WM_CTLCOLORSTATIC) { HBRUSH b = rexsh_look3d(m, (HDC)w, (HWND)l); return (BOOL)(INT_PTR)b; }
    switch (m) {
    case WM_INITDIALOG: SetPropA(d, P157, (HANDLE)t); init157(t, d); return FALSE;
    case WM_NCDESTROY: RemovePropA(d, P157); return FALSE;
    case WM_USER + 100: if (l) SetDlgItemTextA(d, ID_STATUS, (LPCSTR)l); return TRUE;
    case WM_USER + 104: if (l) SetDlgItemTextW(d, ID_STATUS, (LPCWSTR)l); return TRUE;
    case WM_USER + 101: EnableWindow(GetDlgItem(d, IDOK), l != 0); return TRUE;
    case WM_USER + 105: if (l) SetDlgItemTextW(d, IDOK, (LPCWSTR)l); return TRUE;
    case WM_USER + 102: case WM_USER + 103:                   /* BFFM_SETSELECTIONA, W: wParam TRUE = a path */
        if (!l) return TRUE;
        if (w) { if (m == WM_USER + 102) { p[0] = 0; MultiByteToWideChar(CP_ACP, 0, (LPCSTR)l, -1, p, MAX_PATH); } else cpy157(p, (LPCWSTR)l, MAX_PATH); }
        else if (!rexsh_pidl_path((const BYTE *)l, p, MAX_PATH)) return TRUE;
        select157(t, p); return TRUE;
    case 0x55:                                               /* WM_NOTIFYFORMAT: the tree's messages in UNICODE, on Windows 95 as well */
        if (l != 3 /* NF_QUERY */) return FALSE;
#ifdef _WIN64
        SetWindowLongPtrW(d, DWLP_MSGRESULT, 2);
#else
        SetWindowLongA(d, DWL_MSGRESULT, 2 /* NFR_UNICODE */);
#endif
        return TRUE;
    case WM_NOTIFY: {
        NMTV157 *n = (NMTV157 *)l;
        if (n->hdr.hwndFrom != t->tree) return FALSE;
        if (n->hdr.code == (UINT)-454 && n->action == 2) fill157(t, n->itemNew.hItem);      /* TVN_ITEMEXPANDINGW */
        else if (n->hdr.code == (UINT)-451) picked157(t, d);                                /* TVN_SELCHANGEDW */
        else if (n->hdr.code == (UINT)-459) { int no = item157(t, ((NMTVDI157 *)l)->item.hItem, NULL) != K_FOLDER;
#ifdef _WIN64
            SetWindowLongPtrW(d, DWLP_MSGRESULT, no);
#else
            SetWindowLongA(d, DWL_MSGRESULT, no);
#endif
        } else if (n->hdr.code == (UINT)-460) {                                             /* TVN_ENDLABELEDITW */
            NMTVDI157 *e = (NMTVDI157 *)l; WCHAR a[MAX_PATH], b[MAX_PATH]; HANDLE up = next157(t, 3, e->item.hItem); int ok = 0;
            if (e->item.pszText && e->item.pszText[0] && path157(t, e->item.hItem, a) && path157(t, up, p)) { join157(b, p, e->item.pszText); ok = b[0] && rex_MoveFileW(a, b); if (!ok) MessageBeep(MB_ICONEXCLAMATION); }
#ifdef _WIN64
            SetWindowLongPtrW(d, DWLP_MSGRESULT, ok);
#else
            SetWindowLongA(d, DWL_MSGRESULT, ok);
#endif
            if (ok) PostMessageW(d, WM_COMMAND, 0x7F01, 0);
        }
        return TRUE; }
    case WM_COMMAND:
        switch (LOWORD(w)) {
        case IDOK: ok157(t, d); return TRUE;
        case IDCANCEL: rex_EndDialog(d, IDCANCEL); return TRUE;
        case ID_NEW: new157(t, d); return TRUE;
        case 0x7F01: picked157(t, d); return TRUE;
        }
        break;
    }
    return FALSE;
}

typedef struct { WORD *p; WORD *n; } T157;
static void w157(T157 *t, WORD v) { *t->p++ = v; }
static void s157(T157 *t, const char *s) { do *t->p++ = (WORD)(BYTE)*s; while (*s++); }
static void ctl157(T157 *t, WORD cls, WORD id, DWORD st, int x, int y, int cx, int cy, const char *text)
{
    if ((ULONG_PTR)t->p & 2) *t->p++ = 0;
    st |= WS_CHILD | WS_VISIBLE;
    w157(t, LOWORD(st)); w157(t, HIWORD(st)); w157(t, 0); w157(t, 0); w157(t, (WORD)x); w157(t, (WORD)y); w157(t, (WORD)cx); w157(t, (WORD)cy); w157(t, id);
    w157(t, 0xFFFF); w157(t, cls); s157(t, text); w157(t, 0); (*t->n)++;
}
/* 0: this dialog cannot be shown here; else *out is SHBrowseForFolder's answer */
int rexsh_browse_tree(void *bi, int ansi, BYTE **out)
{
    BT157 *s; WORD *b; T157 t; DWORD st = DS_MODALFRAME | DS_SETFONT | WS_POPUP | WS_CAPTION | WS_SYSMENU; INT_PTR r;
    if (!rexsh_cc_ready()) return 0;
    s = (BT157 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *s); b = (WORD *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 2048);
    if (!s || !b) { if (s) HeapFree(GetProcessHeap(), 0, s); if (b) HeapFree(GetProcessHeap(), 0, b); return 0; }
    s->bi = (BI157 *)bi; s->ansi = ansi;
    if (s->bi->root && *(const WORD *)s->bi->root) rexsh_pidl_path(s->bi->root, s->root, MAX_PATH);
    t.p = b; w157(&t, LOWORD(st)); w157(&t, HIWORD(st)); w157(&t, 0); w157(&t, 0); t.n = t.p; w157(&t, 0); w157(&t, 0); w157(&t, 0); w157(&t, 218); w157(&t, 194); w157(&t, 0); w157(&t, 0); s157(&t, "Browse for Folder"); w157(&t, 8); s157(&t, "MS Sans Serif");
    ctl157(&t, 0x82, ID_TITLE, SS_LEFT, 10, 6, 198, 18, "");
    ctl157(&t, 0x82, ID_STATUS, SS_LEFT | SS_NOPREFIX, 10, 26, 198, 9, "");
    ctl157(&t, 0x82, ID_TREE, SS_LEFT, 10, 38, 198, 108, "");
    ctl157(&t, 0x82, ID_ELAB, SS_LEFT, 10, 152, 28, 8, "&Folder:");
    ctl157(&t, 0x81, ID_EDIT, ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP, 40, 150, 168, 12, "");
    ctl157(&t, 0x80, ID_NEW, BS_PUSHBUTTON | WS_TABSTOP, 10, 172, 72, 14, "&Make New Folder");
    ctl157(&t, 0x80, IDOK, BS_DEFPUSHBUTTON | WS_TABSTOP, 104, 172, 50, 14, "OK");
    ctl157(&t, 0x80, IDCANCEL, BS_PUSHBUTTON | WS_TABSTOP, 158, 172, 50, 14, "Cancel");
    r = rex_DialogBoxIndirectParamW(GetModuleHandleA(NULL), (LPCDLGTEMPLATEW)b, s->bi->owner, (DLGPROC)dlg157, (LPARAM)s);
    rexsh_trace("folder dialog of Windows 95", NULL, (DWORD)r, s->bi->fl);
    *out = r == IDOK ? s->result : NULL;
    if (r != IDOK && s->result) rex_CoTaskMemFree(s->result);
    HeapFree(GetProcessHeap(), 0, s); HeapFree(GetProcessHeap(), 0, b);
    return r != -1;
}
