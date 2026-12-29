/*
 * RetroExtender - REXSHIM batch 243: the file dialog of Windows Vista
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
 * Programs made for Windows Vista and later open and save files with an
 * object (CLSID_FileOpenDialog, CLSID_FileSaveDialog) instead of
 * GetOpenFileName.  It is made here of the dialog the system has: that of
 * COMDLG32 on Windows 95, NT 4.0 and later, shimapi156.c's on NT 3.x.
 *
 *   IFileOpenDialog, IFileSaveDialog   the dialog, its file types, folders,
 *        names and results.  File types keep their patterns behind the name,
 *        a typed name gets the extension of the chosen type.
 *   IFileDialogCustomize   the program's own controls: below the standard
 *        ones, in a child dialog (hook and template of the classic dialog).
 *   IFileDialogEvents, IFileDialogControlEvents   what the program is told
 *        (Advise): from the CDN_* notifications of the classic dialog.
 *   IOleWindow   the dialog's window while it is shown.
 *   FOS_PICKFOLDERS   the folder tree (SHBrowseForFolder), with the
 *        program's controls below it.
 *
 * Seen missing on Windows 95: Notepad++ 8.9.9.1 asks the dialog for
 * IFileDialogCustomize first; without it File > Open did nothing at all.
 *
 * What the classic dialog has no place for: the drop-down of the Open button
 * (EnableOpenDropDown) and the places a program adds (AddPlace) are lists
 * below the standard controls here (on NT 3.x the places are in the list of
 * "Look in", with the names of the folders).  The return values for wrong requests are
 * those Windows gives (Wine's tests of this dialog record them).
 */
#include <windows.h>
#include <commdlg.h>
#include <string.h>
#include <stddef.h>
#include "rex.h"
#include "shimhost.h"

void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);         /* shimapi25.c */
LPVOID WINAPI rex_CoTaskMemAlloc(SIZE_T n);                                        /* shimapi11.c */
void WINAPI rex_CoTaskMemFree(LPVOID p);
void *rexsh_item(LPCWSTR path);                                                    /* shimapi16.c: an IShellItem of this path */
LPWSTR rexsh_item_path(void *item);                                                /* the path of any IShellItem (process heap) */
void *rexsh_items(LPCWSTR list, int multi);                                        /* an IShellItemArray of what the classic dialog gives */
void *rexsh_items_at(void *arr, DWORD i);                                          /* one of them, not counted; NULL past the end */
DWORD WINAPI rex_GetFileAttributesW(LPCWSTR p);                                    /* shimapi90.c: long names on 8.3 drives */
BOOL WINAPI rex_GetOpenFileNameW(OPENFILENAMEW *o);                                /* shimapi155.c, 156.c: NT 3.x */
BOOL WINAPI rex_GetSaveFileNameW(OPENFILENAMEW *o);
HBRUSH rexsh_look3d(UINT m, HDC dc, HWND ctl);                                     /* shimapi145.c */
int rexsh_filedlg_grow(HWND dlg, int dy);                                          /* shimapi156.c: NT 3.x */
void rexsh_filedlg_places(HWND dlg, LPWSTR *place, int n);                         /* the same: in the list of "Look in" */
int rexsh_pidl_path(const BYTE *p, WCHAR *out, int cap);                           /* shimapi50.c */

#define H_NOIFACE    ((HRESULT)0x80004002L)
#define H_NOTIMPL    ((HRESULT)0x80004001L)
#define H_POINTER    ((HRESULT)0x80004003L)
#define H_FAIL       ((HRESULT)0x80004005L)
#define H_UNEXPECTED ((HRESULT)0x8000FFFFL)
#define H_INVALID    ((HRESULT)0x80070057L)
#define H_OOM        ((HRESULT)0x8007000EL)
#define H_NOCLASS    ((HRESULT)0x80040154L)
#define H_CANCELLED  ((HRESULT)0x800704C7L)          /* HRESULT_FROM_WIN32(ERROR_CANCELLED) */

static const GUID C_OPEN = { 0xdc1c5a9c, 0xe88a, 0x4dde, { 0xa5,0xa1,0x60,0xf8,0x2a,0x20,0xae,0xf7 } };
static const GUID C_SAVE = { 0xc0b4e2f3, 0xba21, 0x4773, { 0x8d,0xba,0x33,0x5e,0xc9,0x46,0xeb,0x8b } };
static const GUID I_UNKNOWN = { 0x00000000, 0x0000, 0x0000, { 0xc0,0,0,0,0,0,0,0x46 } };
static const GUID I_OLEWINDOW = { 0x00000114, 0x0000, 0x0000, { 0xc0,0,0,0,0,0,0,0x46 } };
static const GUID I_MODAL = { 0xb4db1657, 0x70d7, 0x485e, { 0x8e,0x3e,0x6f,0xcb,0x5a,0x5c,0x18,0x02 } };
static const GUID I_DIALOG = { 0x42f85136, 0xdb7e, 0x439c, { 0x85,0xf1,0xe4,0x07,0x5d,0x13,0x5f,0xc8 } };
static const GUID I_OPEN = { 0xd57c7288, 0xd4ad, 0x4768, { 0xbe,0x02,0x9d,0x96,0x95,0x32,0xd9,0x60 } };
static const GUID I_SAVE = { 0x84bccd23, 0x5fde, 0x4cdb, { 0xae,0xa4,0xaf,0x64,0xb8,0x3d,0x78,0xab } };
static const GUID I_CUSTOMIZE = { 0xe6fdd21a, 0x163f, 0x4975, { 0x9c,0x8c,0xa6,0x9f,0x1b,0xa3,0x70,0x34 } };
static const GUID I_CTLEVENTS = { 0x36116642, 0xd713, 0x4b97, { 0x9b,0x83,0x74,0x84,0xa9,0xd0,0x04,0x33 } };
static int eq243(const GUID *a, const GUID *b) { return memcmp(a, b, sizeof(GUID)) == 0; }

/* FILEOPENDIALOGOPTIONS; most have the number of the classic dialog's flag */
#define O_OVERWRITE   0x00000002UL
#define O_NOCHDIR     0x00000008UL
#define O_FOLDERS     0x00000020UL
#define O_MULTI       0x00000200UL
#define O_PATHEXIST   0x00000800UL
#define O_FILEEXIST   0x00001000UL
#define O_NOREADONLY  0x00008000UL
#define O_SAME        0x1211E908UL                   /* handed on: NOCHANGEDIR, NOVALIDATE, PATHMUSTEXIST, CREATEPROMPT .. NOTESTFILECREATE, NODEREFERENCELINKS, DONTADDTORECENT, FORCESHOWHIDDEN */
#define O_WRONG       0x0DC80411UL

/* OPENFILENAME, the same in both forms, as long as Windows 2000's */
typedef struct {
    DWORD lStructSize; HWND hwndOwner; HINSTANCE hInstance; const void *lpstrFilter; void *lpstrCustomFilter; DWORD nMaxCustFilter, nFilterIndex;
    void *lpstrFile; DWORD nMaxFile; void *lpstrFileTitle; DWORD nMaxFileTitle; const void *lpstrInitialDir, *lpstrTitle; DWORD Flags; WORD nFileOffset, nFileExtension;
    const void *lpstrDefExt; LPARAM lCustData; void *lpfnHook; const void *lpTemplateName; void *pvReserved; DWORD dwReserved, FlagsEx;
} OFN243;
#define OLDSIZE243 offsetof(OFN243, pvReserved)       /* up to Windows 98 and NT 4.0 */

enum { K_OPEN = 1, K_MENU, K_PUSH, K_COMBO, K_RADIO, K_CHECK, K_EDIT, K_SEP, K_TEXT, K_GROUP, K_PLACES };
typedef struct { DWORD id, st; LPWSTR text; } IT243;
typedef struct {
    int kind, ix, group, prom, checked, has, n;       /* has: 'sel' is the chosen item */
    DWORD id, st, sel; LPWSTR text; IT243 *it;
    int left, y, h, side; HWND w, lab;                /* left 1: in the column of the labels, 2: the whole width, 3: in that of the buttons; side: a button is beside it */
} CT243;
typedef struct FD243 {
    void *const *v; void *const *vc; void *const *vw; /* IFileOpenDialog / IFileSaveDialog, IFileDialogCustomize, IOleWindow */
    LONG ref; int save; DWORD opts; UINT typeidx, types; LPWSTR filter; int filterlen;
    LPWSTR folder, deffolder, name, title, defext, okl, namel, typed;
    void *res; void *ev[8]; CT243 *c[64]; int nc, group; LPWSTR place[8]; int nplace;
    /* while it is shown */
    int up, ansi, first, closing, going, badname, tree, typed_ok; HRESULT closehr; HWND dlg, child; HFONT font; int bx, by, cy; LPWSTR want; WCHAR cur[MAX_PATH];
} FD243;
#define FROM_C(p) ((FD243 *)((char *)(p) - offsetof(FD243, vc)))
#define FROM_W(p) ((FD243 *)((char *)(p) - offsetof(FD243, vw)))
#define SLOT243(p, n) ((*(void ***)(p))[n])
#define ID243(i, k) (0x2000 + (i) * 256 + (k))
#define M_GO    (WM_USER + 0x5243)
#define M_FIRST (WM_USER + 0x5244)

static int is9x243(void) { return (GetVersion() & 0x80000000UL) != 0; }
static int nt3_243(void) { DWORD v = GetVersion(); return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3; }
static int new243(void)                               /* the structure of Windows 2000 and ME: the bar of places */
{
    DWORD v = GetVersion();
    return LOBYTE(LOWORD(v)) > 4 || ((v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 4 && HIBYTE(LOWORD(v)) >= 90);
}
static int wl243(LPCWSTR s) { int n = 0; if (s) while (s[n]) n++; return n; }
static void *mem243(SIZE_T n) { return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n); }
static void free243(void *p) { if (p) HeapFree(GetProcessHeap(), 0, p); }
static LPWSTR dup243(LPCWSTR s) { SIZE_T n = (SIZE_T)(wl243(s) + 1) * sizeof(WCHAR); LPWSTR d = (LPWSTR)mem243(n); if (d && s) memcpy(d, s, n); return d; }
static LPWSTR cdup243(LPCWSTR s) { SIZE_T n = (SIZE_T)(wl243(s) + 1) * sizeof(WCHAR); LPWSTR d = (LPWSTR)rex_CoTaskMemAlloc(n); if (d) { if (s) memcpy(d, s, n); else d[0] = 0; } return d; }
static void set243(LPWSTR *d, LPCWSTR s) { LPWSTR n = s ? dup243(s) : NULL; free243(*d); *d = n; }
static void cpy243(WCHAR *d, LPCWSTR s, int cap) { int i; for (i = 0; s && s[i] && i < cap - 1; i++) d[i] = s[i]; d[i] = 0; }
static WCHAR up243(WCHAR c) { return c >= 'a' && c <= 'z' ? (WCHAR)(c - 32) : c >= 0xE0 && c <= 0xFE && c != 0xF7 ? (WCHAR)(c - 32) : c; }
static int same243(LPCWSTR a, LPCWSTR b) { while (*a && up243(*a) == up243(*b)) { a++; b++; } return up243(*a) == up243(*b); }
static LPCWSTR leaf243(LPCWSTR p) { LPCWSTR l = p; for (; p && *p; p++) if ((*p == '\\' || *p == '/' || (*p == ':' && p[1] != '\\')) && p[1]) l = p + 1; return l; }
static char *narrow243(LPCWSTR s, int n)              /* n characters with their NULs, or up to the first */
{
    char *a; int cb; if (!s) return NULL;
    if (n < 0) n = wl243(s) + 1;
    cb = n * 2 + 2; a = (char *)mem243((SIZE_T)cb);
    if (a) WideCharToMultiByte(CP_ACP, 0, s, n, a, cb - 1, NULL, NULL);
    return a;
}
static void release243(void *p) { if (p) ((ULONG (WINAPI *)(void *))SLOT243(p, 2))(p); }

/* ---- what the program is told ---- */
/* OnFileOk 3, OnFolderChange 5, OnSelectionChange 6, OnTypeChange 8: S_OK, or what the first one that objects says */
static HRESULT tell243(FD243 *t, int slot)
{
    HRESULT r = S_OK, h; int i;
    for (i = 0; i < 8; i++) if (t->ev[i]) { h = ((HRESULT (WINAPI *)(void *, void *))SLOT243(t->ev[i], slot))(t->ev[i], t); if (h != S_OK && h != H_NOTIMPL && r == S_OK) r = h; }
    return r;
}
/* OnFolderChanging 4; with an answer: OnShareViolation 7, OnOverwrite 9 */
static HRESULT tellitem243(FD243 *t, int slot, LPCWSTR path, int *resp)
{
    HRESULT r = S_OK, h; int i, any = 0; void *it;
    for (i = 0; i < 8; i++) if (t->ev[i]) any = 1;
    if (!any || (it = rexsh_item(path)) == NULL) return r;
    for (i = 0; i < 8; i++) if (t->ev[i]) {
        if (resp) h = ((HRESULT (WINAPI *)(void *, void *, void *, int *))SLOT243(t->ev[i], slot))(t->ev[i], t, it, resp);
        else h = ((HRESULT (WINAPI *)(void *, void *, void *))SLOT243(t->ev[i], slot))(t->ev[i], t, it);
        if (h != S_OK && h != H_NOTIMPL && r == S_OK) r = h;
    }
    release243(it);
    return r;
}
/* IFileDialogControlEvents: OnItemSelected 3, OnButtonClicked 4, OnCheckButtonToggled 5, OnControlActivating 6 */
static void tellctl243(FD243 *t, int slot, DWORD id, DWORD v)
{
    int i; void *ce;
    for (i = 0; i < 8; i++) if (t->ev[i]) {
        ce = NULL;
        if (((HRESULT (WINAPI *)(void *, const GUID *, void **))SLOT243(t->ev[i], 0))(t->ev[i], &I_CTLEVENTS, &ce) != S_OK || !ce) continue;
        if (slot == 3 || slot == 5) ((HRESULT (WINAPI *)(void *, void *, DWORD, DWORD))SLOT243(ce, slot))(ce, &t->vc, id, v);
        else ((HRESULT (WINAPI *)(void *, void *, DWORD))SLOT243(ce, slot))(ce, &t->vc, id);
        release243(ce);
    }
}

/* ---- the classic dialog while it is shown ---- */
#define CDM243 (WM_USER + 100)
static int ask243(FD243 *t, UINT m, WCHAR *out, int cap)   /* CDM_GETSPEC 0, GETFILEPATH 1, GETFOLDERPATH 2 */
{
    out[0] = 0;
    if (!t->dlg || t->tree) return 0;
    if (t->ansi) {
        char *a = (char *)mem243((SIZE_T)cap + 1);
        if (a) { if ((int)SendMessageA(t->dlg, CDM243 + m, (WPARAM)cap, (LPARAM)a) > 0) MultiByteToWideChar(CP_ACP, 0, a, -1, out, cap); out[cap - 1] = 0; free243(a); }
    } else SendMessageW(t->dlg, CDM243 + m, (WPARAM)cap, (LPARAM)out);
    return out[0] != 0;
}
static void put243(FD243 *t, int id, LPCWSTR s)            /* CDM_SETCONTROLTEXT; the file name is edt1 */
{
    if (!t->dlg || !s) return;
    if (t->tree) { if (id == IDOK) SetDlgItemTextW(t->dlg, id, s); return; }
    if (t->ansi) { char *a = narrow243(s, -1); if (a) SendMessageA(t->dlg, CDM243 + 4, (WPARAM)id, (LPARAM)a); free243(a); }
    else SendMessageW(t->dlg, CDM243 + 4, (WPARAM)id, (LPARAM)s);
}
/* Another folder in a dialog that is shown: its path in the place of the file
 * name and OK, the way a user would do it. */
static void go243(FD243 *t)
{
    WCHAR old[MAX_PATH * 2]; LPWSTR p = t->want;
    t->want = NULL;
    if (!p) return;
    if (t->dlg && t->tree) {
        if (t->ansi) { char *a = narrow243(p, -1); if (a) SendMessageA(t->dlg, WM_USER + 102, TRUE, (LPARAM)a); free243(a); }
        else SendMessageW(t->dlg, WM_USER + 103, TRUE, (LPARAM)p);
    } else if (t->dlg) {
        ask243(t, 0, old, MAX_PATH * 2);
        t->going = 1;
        put243(t, 0x480, p);
        SendMessageA(t->dlg, WM_COMMAND, MAKEWPARAM(IDOK, BN_CLICKED), (LPARAM)GetDlgItem(t->dlg, IDOK));
        put243(t, 0x480, old);
        t->going = 0;
    }
    free243(p);
}
static void want243(FD243 *t, LPCWSTR p) { set243(&t->want, p); if (t->child) PostMessageA(t->child, M_GO, 0, 0); else go243(t); }

/* A question or a message of the system's own COMDLG32, in its language */
static int say243(FD243 *t, UINT id, LPCWSTR name, LPCWSTR own, UINT fl)
{
    WCHAR f[512], cap[128]; LPWSTR b = (LPWSTR)mem243((SIZE_T)(wl243(name) + 1024) * sizeof(WCHAR)); int i, k = 0, r, got = 0; HMODULE m = GetModuleHandleA("COMDLG32.DLL");
    f[0] = 0;
    if (m) LoadStringW(m, id, f, 512);
    for (i = 0; f[i]; i++) if (f[i] == '%') got++;
    if (got != 1) cpy243(f, own, 512);
    if (!b) return IDNO;
    for (i = 0; f[i]; i++) {
        if (f[i] == '%') { cpy243(b + k, name, wl243(name) + 1); k += wl243(name); if (f[i + 1] == 'w' || f[i + 1] == 'l') i++; if (f[i + 1]) i++; continue; }
        b[k++] = f[i];
    }
    b[k] = 0; cap[0] = 0;
    GetWindowTextW(t->dlg, cap, 128);
    r = MessageBoxW(t->dlg, b, cap, fl);
    free243(b);
    return r;
}

/* ---- file types and extensions ---- */
static LPCWSTR spec243(FD243 *t)                           /* the patterns of the chosen type */
{
    LPCWSTR p = t->filter; UINT i = 1, k = t->typeidx ? t->typeidx : 1;
    if (!p || !t->types) return NULL;
    for (; *p; i++) { p += wl243(p) + 1; if (i == k) return p; p += wl243(p) + 1; }
    return NULL;
}
static int ends243(LPCWSTR s, LPCWSTR ext, int n)          /* does s end in "." and these n characters? */
{
    int l = wl243(s), i;
    if (n <= 0 || l < n + 1 || s[l - n - 1] != '.') return 0;
    for (i = 0; i < n; i++) if (up243(s[l - n + i]) != up243(ext[i])) return 0;
    return 1;
}
/* the extension a typed name gets: that of the type's first pattern, else the program's */
static int ext243(FD243 *t, WCHAR *out, int cap)
{
    LPCWSTR s = spec243(t); int i;
    out[0] = 0;
    if (!t->defext) return 0;
    while (s && *s == ' ') s++;
    if (s && s[0] == '*' && s[1] == '.') {
        for (i = 0, s += 2; s[i] && s[i] != ';' && s[i] != ' ' && i < cap - 1; i++) { if (s[i] == '*' || s[i] == '?') { i = 0; break; } out[i] = s[i]; }
        out[i] = 0;
    }
    if (!out[0]) { LPCWSTR d = t->defext; while (*d == '.') d++; cpy243(out, d, cap); }
    return out[0] != 0;
}
static void addext243(FD243 *t, WCHAR *path, int cap)      /* a name to save under */
{
    WCHAR e[64]; LPCWSTR l = leaf243(path), s = spec243(t), d; int n = wl243(path), i;
    if (!ext243(t, e, 64) || !*l || (t->typed && t->typed[0] == '"')) return;       /* (a name in quotes is meant as it is) */
    for (d = t->defext; *d == '.'; d++) ;
    if (ends243(l, d, wl243(d)) || ends243(l, e, wl243(e))) return;
    for (; s && *s; s += *s ? 1 : 0) {                     /* one of the type's own */
        while (*s == ' ' || *s == ';') s++;
        for (i = 0; s[i] && s[i] != ';'; i++) ;
        if (s[0] == '*' && s[1] == '.') { if (s[2] == '*') { LPCWSTR q; for (q = l; *q; q++) if (*q == '.' && q[1]) return; } else if (ends243(l, s + 2, i - 2)) return; }
        s += i;
    }
    for (d = NULL, i = 0; l[i]; i++) if (l[i] == '.') d = l + i;
    if (d && d[1]) {                                       /* an extension Windows knows is meant, too */
        char a[64]; HKEY k; for (i = 0; d[i] && i < 63; i++) a[i] = d[i] < 0x80 ? (char)d[i] : '?'; a[i] = 0;
        if (RegOpenKeyExA(HKEY_CLASSES_ROOT, a, 0, KEY_READ, &k) == ERROR_SUCCESS) { RegCloseKey(k); return; }
    }
    if (n + wl243(e) + 2 > cap) return;
    path[n++] = '.'; cpy243(path + n, e, cap - n);
}
static int mayreplace243(FD243 *t, LPCWSTR path)
{
    DWORD a = rex_GetFileAttributesW(path); int resp = 0;
    if (a == 0xFFFFFFFFUL || (a & FILE_ATTRIBUTE_DIRECTORY)) return 1;
    if ((t->opts & O_NOREADONLY) && (a & FILE_ATTRIBUTE_READONLY)) { say243(t, 396, path, L"%s\nThis file exists and is read-only.\nTo save your changes, use a different filename.", MB_OK | MB_ICONEXCLAMATION); return 0; }
    if (!(t->opts & O_OVERWRITE)) return 1;
    tellitem243(t, 9, path, &resp);
    if (resp == 1) return 1;                               /* FDEOR_ACCEPT */
    if (resp == 2) return 0;                               /* FDEOR_REFUSE */
    return say243(t, 257, path, L"%s already exists.\nDo you want to replace it?", MB_YESNO | MB_ICONEXCLAMATION | MB_DEFBUTTON2) == IDYES;
}
#define FBUF243 32000
/* what the classic dialog wants to close with: 1 = the program does not */
static int accept243(FD243 *t, const OFN243 *o)
{
    WCHAR *b, spec[MAX_PATH * 2]; int multi = (t->opts & O_MULTI) && !t->save, n = 0; void *r;
    if (t->going) return 1;                                /* (go243: a path that is no folder) */
    if (!o || !o->lpstrFile || (b = (WCHAR *)mem243((FBUF243 + 2) * sizeof(WCHAR))) == NULL) return 1;
    if (t->ansi) {
        const char *a = (const char *)o->lpstrFile;
        if (multi) { while (n < FBUF243 - 2 && (a[n] || a[n + 1])) n++; n += 2; } else n = lstrlenA(a) + 1;
        MultiByteToWideChar(CP_ACP, 0, a, n, b, FBUF243);
    } else {
        const WCHAR *w = (const WCHAR *)o->lpstrFile;
        if (multi) { while (n < FBUF243 - 2 && (w[n] || w[n + 1])) n++; n += 2; } else n = wl243(w) + 1;
        memcpy(b, w, (SIZE_T)(n < FBUF243 ? n : FBUF243) * sizeof(WCHAR));
    }
    ask243(t, 0, spec, MAX_PATH * 2); set243(&t->typed, spec);
    if (t->types && o->nFilterIndex) t->typeidx = o->nFilterIndex;
    if (t->save) { addext243(t, b, FBUF243); if (!mayreplace243(t, b)) { free243(b); return 1; } }
    r = rexsh_items(b, multi);
    free243(b);
    release243(t->res); t->res = r;
    if (tell243(t, 3) != S_OK) { release243(t->res); t->res = NULL; return 1; }
    return 0;
}

/* ---- the program's controls ---- */
/*
 * They go below the standard controls, in the columns of those: what names a
 * group or a control under "File name:", the control under the name's box.
 * First everything gets its place in dialog units (the classic dialog wants
 * the height of the child dialog before it is made), then the columns are
 * taken from the dialog as it is on the screen.
 *
 * On NT 3.x (pack243) a control that is not shown takes no room, the dialog
 * grows and shrinks when that changes, and a single button or menu made
 * prominent goes under "Cancel": Office 2007 has twelve controls of which it
 * shows two or three, its "Save As" was higher than a screen of 480 lines
 * with a hole in the middle.
 */
enum { X0_243 = 5, X1_243 = 54, W0_243 = 47, W1_243 = 155, XR_243 = 272 };
static int pack243(FD243 *t) { return !t->tree && nt3_243(); }
static DWORD state243(FD243 *t, CT243 *c) { return c->group >= 0 ? c->st & t->c[c->group]->st : c->st; }
static int seen243(FD243 *t, CT243 *c)                     /* does it have a place? (a list of buttons: how many of them) */
{
    int i, n = 0;
    if (!pack243(t)) return c->kind == K_RADIO ? c->n : 1;
    if (!(state243(t, c) & 2)) return 0;
    if (c->kind != K_RADIO) return 1;
    for (i = 0; i < c->n; i++) n += (c->it[i].st & 2) != 0;
    return n;
}
static const char *face243(void) { DWORD v = GetVersion(); return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) >= 5 ? "MS Shell Dlg" : "MS Sans Serif"; }
static int high243(FD243 *t, HDC dc, LPCWSTR s, int w)
{
    RECT r; r.left = r.top = r.bottom = 0; r.right = w * t->bx / 4;
    DrawTextW(dc, s && *s ? s : L" ", -1, &r, DT_CALCRECT | DT_WORDBREAK);
    return ((int)r.bottom * 8 + t->by - 1) / t->by;
}
static int prom243(FD243 *t, CT243 *c)                     /* MakeProminent: these come first, a group as a whole */
{
    int i, g = c->kind == K_GROUP ? c->ix : c->group;
    if (g < 0) return c->prom;
    if (t->c[g]->prom) return 1;
    for (i = 0; i < t->nc; i++) if (t->c[i]->group == g && t->c[i]->prom) return 1;
    return 0;
}
static int lay243(FD243 *t)
{
    HDC dc = GetDC(NULL); HFONT f; HGDIOBJ old; TEXTMETRICA tm; SIZE z; int i, k, pass, y = 3, grp = -1, low = 0, lab = 0, h, side = 3, pk = pack243(t);
    f = CreateFontA(-MulDiv(8, GetDeviceCaps(dc, LOGPIXELSY), 72), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, 0, 0, face243());
    old = SelectObject(dc, f ? (HGDIOBJ)f : GetStockObject(ANSI_VAR_FONT));
    tm.tmHeight = 13; z.cx = 6 * 52;
    GetTextMetricsA(dc, &tm); GetTextExtentPointA(dc, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz", 52, &z);
    t->bx = ((int)z.cx / 26 + 1) / 2; t->by = (int)tm.tmHeight;
    if (t->bx < 1) t->bx = 6;
    if (t->by < 1) t->by = 13;
    for (pass = 1; pass >= 0; pass--) for (i = 0; i < t->nc; i++) {
        CT243 *c = t->c[i], *n = NULL;
        if (prom243(t, c) != pass) continue;
        if (pk && !seen243(t, c)) { c->left = 0; c->y = y; c->h = 0; continue; }
        for (k = i + 1; k < t->nc && !n; k++) if (seen243(t, t->c[k]) || !pk) n = t->c[k];
        if (pk && c->prom && c->group < 0 && (c->kind == K_PUSH || c->kind == K_MENU)) { c->left = 3; c->y = side; c->h = 14; side += 18; continue; }
        if (grp >= 0 && c->group != grp) { if (y < low) y = low; grp = -1; }
        c->left = 0; c->y = y; c->side = y < side && side > 3;
        switch (c->kind) {
        case K_GROUP: c->left = 1; c->y = y + 2; c->h = high243(t, dc, c->text, W0_243); grp = i; low = y + c->h + 5; continue;
        case K_TEXT:
            if (c->group < 0 && n && n->group < 0 && prom243(t, n) == pass && (n->kind == K_COMBO || n->kind == K_EDIT || n->kind == K_RADIO || n->kind == K_PUSH || n->kind == K_MENU) && (h = high243(t, dc, c->text, W0_243)) <= 17) {
                c->left = 1; c->y = y + 2; c->h = h; low = y + h + 5; lab = 1; continue;      /* the name of the next control */
            }
            c->left = c->group < 0 ? 2 : 0; c->y = y + 1;
            c->h = high243(t, dc, c->text, c->left ? XR_243 - X0_243 : XR_243 - X1_243); y += c->h + 4; break;
        case K_CHECK: c->h = high243(t, dc, c->text, XR_243 - X1_243 - 12) + 2; if (c->h < 10) c->h = 10; y += c->h + 3; break;
        case K_RADIO: k = seen243(t, c); c->h = 11 * (k ? k : 1); y += c->h + 3; break;
        case K_PUSH: case K_MENU: c->h = 14; y += 18; break;
        case K_SEP: c->left = c->group < 0 ? 2 : 0; c->y = y + 2; c->h = 1; y += 7; break;
        default: c->h = 12; y += 17; break;                /* a list, an edit box */
        }
        if (lab) { if (y < low) y = low; lab = 0; }
    }
    if (grp >= 0 && y < low) y = low;
    if (side > 3 && y < side) y = side;
    SelectObject(dc, old); if (f) DeleteObject(f);
    ReleaseDC(NULL, dc);
    return y + 2;
}
static void vis243(HWND w, DWORD s) { if (w) { ShowWindow(w, s & 2 ? SW_SHOWNA : SW_HIDE); EnableWindow(w, (s & 1) != 0); } }
static void apply243(FD243 *t, CT243 *c)                   /* CDCS_ENABLED 1, CDCS_VISIBLE 2 */
{
    DWORD s = state243(t, c); int i;
    if (!t->child) return;
    if (c->kind == K_RADIO) { for (i = 0; i < c->n; i++) vis243(GetDlgItem(t->child, ID243(c->ix, i)), s & c->it[i].st); }
    else { vis243(c->w, s); vis243(c->lab, s); }
    if (c->kind == K_GROUP) for (i = 0; i < t->nc; i++) if (t->c[i]->group == c->ix) apply243(t, t->c[i]);
}
static void fill243(FD243 *t, CT243 *c)                    /* the items of a list */
{
    int i, k;
    if (!t->child || !c->w) return;
    SendMessageW(c->w, CB_RESETCONTENT, 0, 0);
    for (i = 0; i < c->n; i++) {
        if (!(c->it[i].st & 2)) continue;
        if (c->kind == K_OPEN && c->it[i].text) {          /* (words of a menu: "&Open", "Open &Read-Only") */
            WCHAR b[128]; int j, n = 0;
            for (j = 0; c->it[i].text[j] && n < 126; j++) if (c->it[i].text[j] != '&' || c->it[i].text[j + 1] == '&') { b[n++] = c->it[i].text[j]; if (c->it[i].text[j] == '&') j++; }
            b[n] = 0; k = (int)SendMessageW(c->w, CB_ADDSTRING, 0, (LPARAM)b);
        } else k = (int)SendMessageW(c->w, CB_ADDSTRING, 0, (LPARAM)(c->it[i].text ? c->it[i].text : L""));
        if (k < 0) continue;
        SendMessageW(c->w, CB_SETITEMDATA, (WPARAM)k, (LPARAM)i);
        if (c->has && c->it[i].id == c->sel) SendMessageW(c->w, CB_SETCURSEL, (WPARAM)k, 0);
    }
    if (c->kind == K_OPEN && !c->has) SendMessageW(c->w, CB_SETCURSEL, 0, 0);
}
static HWND win243(FD243 *t, LPCWSTR cls, LPCWSTR text, DWORD st, DWORD ex, int id)
{
    HWND w = CreateWindowExW(ex, cls, text ? text : L"", WS_CHILD | st, 0, 0, 10, 10, t->child, (HMENU)(ULONG_PTR)id, GetModuleHandleA("REXSHIM.DLL"), NULL);
    if (w) SendMessageA(w, WM_SETFONT, (WPARAM)t->font, 0);
    return w;
}
static void make243(FD243 *t)
{
    int i, k, n, nt3 = nt3_243(); WCHAR ok[64]; LPCWSTR lab;
    t->font = (HFONT)SendMessageA(t->dlg, WM_GETFONT, 0, 0);
    if (!t->font) t->font = (HFONT)SendMessageA(t->child, WM_GETFONT, 0, 0);
    for (i = 0; i < t->nc; i++) {
        CT243 *c = t->c[i]; int id = ID243(i, 0);
        c->w = c->lab = NULL;
        switch (c->kind) {
        case K_GROUP: case K_TEXT: c->w = win243(t, L"STATIC", c->text, SS_LEFT | WS_GROUP, 0, id); break;
        case K_SEP: c->w = win243(t, L"STATIC", NULL, nt3 ? SS_GRAYRECT : 0x10 /* SS_ETCHEDHORZ */, 0, id); break;
        case K_PUSH: case K_MENU: c->w = win243(t, L"BUTTON", c->text, BS_PUSHBUTTON | WS_TABSTOP | WS_GROUP, 0, id); break;
        case K_CHECK:
            c->w = win243(t, L"BUTTON", c->text, BS_AUTOCHECKBOX | WS_TABSTOP | WS_GROUP | (c->h > 12 && !nt3 ? 0x2400 /* BS_MULTILINE | BS_TOP */ : 0), 0, id);
            SendMessageA(c->w, BM_SETCHECK, (WPARAM)(c->checked != 0), 0); break;
        case K_EDIT: c->w = win243(t, L"EDIT", c->text, ES_AUTOHSCROLL | WS_TABSTOP | WS_GROUP | (nt3 ? WS_BORDER : 0), nt3 ? 0 : 0x200 /* WS_EX_CLIENTEDGE */, id); break;
        case K_OPEN: case K_PLACES:
            lab = L"&Places:"; ok[0] = 0;
            if (c->kind == K_OPEN) { if (t->okl) cpy243(ok, t->okl, 60); else GetDlgItemTextW(t->dlg, IDOK, ok, 60); for (k = n = 0; ok[k]; k++) if (ok[k] != '&') ok[n++] = ok[k]; ok[n++] = ':'; ok[n] = 0; lab = ok; }
            c->lab = win243(t, L"STATIC", lab, SS_LEFT | WS_GROUP, 0, ID243(i, 1));
            /* fall through */
        case K_COMBO: c->w = win243(t, L"COMBOBOX", NULL, CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP | WS_GROUP, 0, id); fill243(t, c); break;
        case K_RADIO:
            for (k = 0; k < c->n; k++) {
                HWND w = win243(t, L"BUTTON", c->it[k].text, BS_AUTORADIOBUTTON | (k ? 0 : WS_GROUP | WS_TABSTOP), 0, ID243(i, k));
                if (c->has && c->it[k].id == c->sel) SendMessageA(w, BM_SETCHECK, 1, 0);
            }
            break;
        }
    }
    for (i = 0; i < t->nc; i++) apply243(t, t->c[i]);
}
static int col243(FD243 *t, int id, RECT *r)               /* a standard control, seen from the child dialog */
{
    HWND k = GetDlgItem(t->dlg, id);
    if (!k) return 0;
    GetWindowRect(k, r); MapWindowPoints(NULL, t->child, (POINT *)r, 2);
    return r->right > r->left;
}
static void place243(FD243 *t)
{
    RECT q, cl; int x0, x1, w1, xr, xb, y0, i, k, j;
    if (!t->child || !t->nc) return;
#define DX(n) ((int)((n) * q.right / 400))
#define DY(n) ((int)((n) * q.bottom / 800))
    q.left = q.top = 0; q.right = 400; q.bottom = 800; MapDialogRect(t->child, &q);
    x0 = DX(X0_243); x1 = DX(X1_243); w1 = DX(W1_243); xr = DX(XR_243); xb = 0;
    GetClientRect(t->child, &cl);
    /* the area for them: the whole child dialog (shimapi156.c), or its lowest
     * part - COMDLG32's child lies behind the standard controls as well, it
     * has moved what was in it down by their height (measured on Windows 95) */
    y0 = (int)cl.bottom - DY(t->cy); if (y0 < DY(8)) y0 = 0;
    if (!t->tree) {
        RECT r;
        if (col243(t, 0x442, &r)) x0 = r.left;             /* stc3, "File name:" */
        if (col243(t, 0x470, &r)) { x1 = r.left; w1 = r.right - r.left; }      /* cmb1, the types */
        if (col243(t, IDCANCEL, &r)) { xr = r.right; xb = r.left; }
        if (xr < x1 + w1) xr = x1 + w1;
    } else if (cl.right > 60) { xr = cl.right - x0; if (x1 + w1 > xr) w1 = xr - x1; }
    for (i = 0; i < t->nc; i++) {
        CT243 *c = t->c[i]; int x = c->left ? x0 : x1, w = c->left == 1 ? x1 - x0 - DX(2) : xr - x, y = y0 + DY(c->y), h = DY(c->h);
        if (!seen243(t, c)) continue;
        if (c->side && c->left != 1 && x + w > x1 + w1) w = x1 + w1 - x;
        switch (c->kind) {
        case K_PUSH: case K_MENU: {
            HDC dc = GetDC(c->w); HGDIOBJ of = SelectObject(dc, t->font ? (HGDIOBJ)t->font : GetStockObject(SYSTEM_FONT)); RECT m; m.left = m.top = m.right = m.bottom = 0;
            DrawTextW(dc, c->text ? c->text : L"", -1, &m, DT_CALCRECT | DT_SINGLELINE);
            SelectObject(dc, of); ReleaseDC(c->w, dc);
            k = m.right + DX(12); if (k < DX(50) && c->left != 3) k = DX(50); if (k < w) w = k;
            if (c->left == 3) { if (xb && w < xr - xb) w = xr - xb; x = xr - w; }
            break; }
        case K_COMBO: case K_OPEN: case K_PLACES:
            w = w1; if (c->lab) SetWindowPos(c->lab, NULL, x0, y + DY(2), x1 - x0 - DX(2), DY(8), SWP_NOZORDER | SWP_NOACTIVATE);
            k = c->n < 12 ? c->n : 12; h = DY(14) + (k + 1) * DY(9); break;
        case K_EDIT: w = w1; break;
        case K_SEP: h = nt3_243() ? 1 : 2; break;
        case K_RADIO:
            for (k = j = 0; k < c->n; k++) if (!pack243(t) || (c->it[k].st & 2)) SetWindowPos(GetDlgItem(t->child, ID243(i, k)), NULL, x, y + DY(11 * j++), w, DY(10), SWP_NOZORDER | SWP_NOACTIVATE);
            continue;
        }
        if (c->w) SetWindowPos(c->w, NULL, x, y, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
    }
}
static void again243(FD243 *t)                             /* something is shown now, or no longer: the dialog as high as it needs to be */
{
    RECT q, c; int d, cy;
    if (!t->child || !t->dlg || !pack243(t)) return;
    cy = lay243(t);
    if (cy != t->cy) {
        q.left = q.top = 0; q.right = 400; q.bottom = 800; MapDialogRect(t->child, &q);
        d = DY(cy) - DY(t->cy); t->cy = cy;
        GetWindowRect(t->child, &c);
        SetWindowPos(t->child, NULL, 0, 0, c.right - c.left, c.bottom - c.top + d, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
        rexsh_filedlg_grow(t->dlg, d);
    }
    place243(t);
    InvalidateRect(t->child, NULL, TRUE);
}
static void popup243(FD243 *t, CT243 *c)                   /* AddMenu: a button with a menu */
{
    HMENU m; RECT r; int k;
    tellctl243(t, 6, c->id, 0);
    m = CreatePopupMenu(); if (!m) return;
    for (k = 0; k < c->n; k++) if (c->it[k].st & 2) AppendMenuW(m, MF_STRING | (c->it[k].st & 1 ? 0 : MF_GRAYED), (UINT)ID243(c->ix, k + 1), c->it[k].text ? c->it[k].text : L"");
    GetWindowRect(c->w, &r);
    TrackPopupMenu(m, TPM_LEFTALIGN, r.left, r.bottom, 0, t->child, NULL);
    DestroyMenu(m);
}
static void command243(FD243 *t, int id, int code)
{
    int i = (id - 0x2000) >> 8, k = (id - 0x2000) & 255; CT243 *c; WCHAR *b; int n;
    if (id < 0x2000 || i >= t->nc) return;
    c = t->c[i];
    switch (c->kind) {
    case K_PUSH: if (code == BN_CLICKED) tellctl243(t, 4, c->id, 0); break;
    case K_CHECK: if (code == BN_CLICKED) { c->checked = SendMessageA(c->w, BM_GETCHECK, 0, 0) == 1; tellctl243(t, 5, c->id, (DWORD)c->checked); } break;
    case K_RADIO: if (code == BN_CLICKED && k < c->n && !(c->has && c->sel == c->it[k].id)) { c->has = 1; c->sel = c->it[k].id; tellctl243(t, 3, c->id, c->sel); } break;
    case K_EDIT:
        if (code != EN_CHANGE || !c->w) break;
        n = GetWindowTextLengthW(c->w); b = (WCHAR *)mem243((SIZE_T)(n + 2) * sizeof(WCHAR));
        if (b) { GetWindowTextW(c->w, b, n + 1); free243(c->text); c->text = b; }
        break;
    case K_COMBO: case K_OPEN: case K_PLACES:
        if (code != CBN_SELCHANGE || k) break;
        n = (int)SendMessageA(c->w, CB_GETCURSEL, 0, 0); if (n < 0) break;
        n = (int)SendMessageA(c->w, CB_GETITEMDATA, (WPARAM)n, 0); if (n < 0 || n >= c->n) break;
        c->has = 1; c->sel = c->it[n].id;
        if (c->kind == K_COMBO) tellctl243(t, 3, c->id, c->sel);
        else if (c->kind == K_PLACES) want243(t, c->it[n].text);
        break;
    case K_MENU:
        if (!k) { if (code == BN_CLICKED) popup243(t, c); }
        else if (k <= c->n) tellctl243(t, 3, c->id, c->it[k - 1].id);
        break;
    }
}
static const char P243[] = "RexFileDialogObject";
typedef struct { NMHDR hdr; OFN243 *o; void *file; } NOTE243;
static LRESULT note243(FD243 *t, NOTE243 *n)
{
    WCHAR p[MAX_PATH * 2], e[64]; int resp = 0;
    switch ((int)n->hdr.code) {
    case -601:                                             /* CDN_INITDONE */
        place243(t);
        if (t->okl) put243(t, IDOK, t->okl);
        if (t->namel) put243(t, 0x442, t->namel);
        if (t->badname) put243(t, 0x480, t->name);
        if (t->types) tell243(t, 8);
        return 0;
    case -602:                                             /* CDN_SELCHANGE */
        if (t->okl) put243(t, IDOK, t->okl);
        if (t->first) tell243(t, 6);
        return 0;
    case -603:                                             /* CDN_FOLDERCHANGE: it is there already */
        if (!ask243(t, 2, p, MAX_PATH * 2) || (t->cur[0] && same243(p, t->cur))) return 0;
        if (tellitem243(t, 4, p, NULL) < 0 && t->cur[0]) { want243(t, t->cur); return 0; }        /* the program does not want it: back */
        cpy243(t->cur, p, MAX_PATH);
        tell243(t, 5);
        if (!t->first) { t->first = 1; PostMessageA(t->child, M_FIRST, 0, 0); }
        return 0;
    case -604:                                             /* CDN_SHAREVIOLATION */
        if (!n->file) return 0;
        if (t->ansi) MultiByteToWideChar(CP_ACP, 0, (const char *)n->file, -1, p, MAX_PATH * 2); else cpy243(p, (const WCHAR *)n->file, MAX_PATH * 2);
        p[MAX_PATH * 2 - 1] = 0;
        tellitem243(t, 7, p, &resp);
        return resp == 1 ? 2 /* OFN_SHAREFALLTHROUGH */ : resp == 2 ? 1 /* OFN_SHARENOWARN */ : 0;
    case -606: return accept243(t, n->o);                  /* CDN_FILEOK */
    case -607:                                             /* CDN_TYPECHANGE */
        if (n->o && n->o->nFilterIndex) t->typeidx = n->o->nFilterIndex;
        t->typed_ok = 1;
        if (!t->save && ext243(t, e, 64)) {
            if (t->ansi) { char *a = narrow243(e, -1); if (a) SendMessageA(t->dlg, CDM243 + 6, 0, (LPARAM)a); free243(a); }
            else SendMessageW(t->dlg, CDM243 + 6, 0, (LPARAM)e);
        }
        tell243(t, 8);
        return 0;
    }
    return 0;
}
/* the hook of the classic dialog: the procedure of the child dialog */
static UINT_PTR CALLBACK hook243(HWND h, UINT m, WPARAM w, LPARAM l)
{
    FD243 *t; LRESULT r;
    if (m == WM_INITDIALOG) {
        const OFN243 *o = (const OFN243 *)l;
        if (!o || (t = (FD243 *)o->lCustData) == NULL) return 0;
        SetPropA(h, P243, (HANDLE)t); t->child = h; t->dlg = GetParent(h);
        make243(t); place243(t);
        if (nt3_243() && t->nplace) rexsh_filedlg_places(t->dlg, t->place, t->nplace);
        return 0;
    }
    t = (FD243 *)GetPropA(h, P243);
    if (!t) return 0;
    switch (m) {
    case WM_NOTIFY:
        r = note243(t, (NOTE243 *)l);
        SetWindowLongA(h, 0 /* DWL_MSGRESULT */, (LONG)r);
        return (UINT_PTR)r;
    case WM_COMMAND: command243(t, LOWORD(w), HIWORD(w)); return 0;
    case M_GO: go243(t); return 1;
    case M_FIRST: tell243(t, 6); return 1;
    case WM_NCDESTROY: RemovePropA(h, P243); if (t->child == h) { int i; t->child = NULL; for (i = 0; i < t->nc; i++) t->c[i]->w = t->c[i]->lab = NULL; } return 0;
    }
    if (m >= WM_CTLCOLORMSGBOX && m <= WM_CTLCOLORSTATIC && nt3_243()) return (UINT_PTR)rexsh_look3d(m, (HDC)w, (HWND)l);
    return 0;
}
static WORD *tpl243(FD243 *t)                              /* the child dialog: empty, as high as the controls need it */
{
    WORD *b = (WORD *)GlobalAlloc(GMEM_FIXED | GMEM_ZEROINIT, 256), *p = b; const char *f = face243(); DWORD st = WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | DS_SETFONT | 0x0404 /* DS_3DLOOK | DS_CONTROL */; int cy = t->cy = lay243(t);
    if (!b) return NULL;
    *p++ = LOWORD(st); *p++ = HIWORD(st); *p++ = 0; *p++ = 0; *p++ = 0; *p++ = 0; *p++ = 0; *p++ = (WORD)280; *p++ = (WORD)cy; *p++ = 0; *p++ = 0; *p++ = 0; *p++ = 8;
    do *p++ = (WORD)(BYTE)*f; while (*f++);
    return b;
}

/* ---- the dialog for files ---- */
static HRESULT files243(FD243 *t, HWND owner)
{
    typedef BOOL (WINAPI *PF)(void *);
    HMODULE cd = GetModuleHandleA("COMDLG32.DLL"); PF f; OFN243 o; void *buf, *d[4]; WORD *tpl = NULL; BOOL ok = FALSE; DWORD e = 0; int i, cb, nt3 = nt3_243(), again = 0; WCHAR ext[64]; HRESULT hr;
    if (!cd) cd = LoadLibraryA("COMDLG32.DLL");
    if (!cd) return H_FAIL;
    t->ansi = is9x243(); cb = t->ansi ? 1 : (int)sizeof(WCHAR);
    if (nt3) f = t->save ? (PF)rex_GetSaveFileNameW : (PF)rex_GetOpenFileNameW;
    else f = (PF)GetProcAddress(cd, t->ansi ? (t->save ? "GetSaveFileNameA" : "GetOpenFileNameA") : t->save ? "GetSaveFileNameW" : "GetOpenFileNameW");
    buf = mem243((SIZE_T)(FBUF243 + 2) * cb);
    if (!f || !buf) { free243(buf); return f ? H_OOM : H_FAIL; }
    for (i = 0; i < 4; i++) d[i] = NULL;
    memset(&o, 0, sizeof o);
    o.lStructSize = new243() ? (DWORD)sizeof o : (DWORD)OLDSIZE243;
    o.hwndOwner = owner; o.lpstrFile = buf; o.nMaxFile = FBUF243; o.lCustData = (LPARAM)t; o.lpfnHook = (void *)hook243;
    o.Flags = 0x00080000UL /* OFN_EXPLORER */ | OFN_HIDEREADONLY | OFN_ENABLEHOOK | (t->opts & O_SAME) | (t->save ? 0 : t->opts & (O_MULTI | O_FILEEXIST));
    if (new243() || (is9x243() && HIBYTE(LOWORD(GetVersion())) >= 10)) o.Flags |= 0x00800000UL;          /* OFN_ENABLESIZING: with a hook only when asked for */
    if (t->nc || (nt3 && t->nplace)) { tpl = tpl243(t); if (tpl) { o.Flags |= OFN_ENABLETEMPLATEHANDLE; o.hInstance = (HINSTANCE)tpl; } }
    if (t->types) o.nFilterIndex = t->typeidx ? t->typeidx : 1;
    ext243(t, ext, 64);
    if (t->ansi) {
        d[0] = narrow243(t->types ? t->filter : NULL, t->filterlen); d[1] = narrow243(t->folder ? t->folder : t->deffolder, -1); d[2] = narrow243(t->title, -1); d[3] = narrow243(ext, -1);
        o.lpstrFilter = d[0]; o.lpstrInitialDir = d[1]; o.lpstrTitle = d[2]; o.lpstrDefExt = d[3];
    } else { o.lpstrFilter = t->types ? t->filter : NULL; o.lpstrInitialDir = t->folder ? t->folder : t->deffolder; o.lpstrTitle = t->title; o.lpstrDefExt = ext; }
    if (t->save || !ext[0]) o.lpstrDefExt = NULL;          /* (a name to save under: addext243) */
    for (;;) {
        t->badname = again;
        if (!again && t->name && wl243(t->name) < FBUF243 - 1) { if (t->ansi) { char *a = narrow243(t->name, -1); if (a) lstrcpyA((char *)buf, a); free243(a); } else cpy243((WCHAR *)buf, t->name, FBUF243); }
        else memset(buf, 0, 4);
        SetLastError(0);
        ok = f(&o);
        if (!ok) { typedef DWORD (WINAPI *PE)(void); PE er = (PE)GetProcAddress(cd, "CommDlgExtendedError"); e = er && !nt3 ? er() : 0; }
        if (ok || e != 0x3002 || again || !t->name) break;
        again = 1;                                         /* FNERR_INVALIDFILENAME: a name with characters no file can have; the user sees it all the same */
    }
    if (ok) {
        t->going = 0;
        if (!t->res) {                                     /* the dialog of Windows 3.1 (no common controls on NT 3.x): nobody has asked yet */
            t->dlg = owner;
            if (accept243(t, &o)) ok = FALSE;
        }
        hr = ok && t->res ? S_OK : H_CANCELLED;
    } else {
        if (e) rexsh_trace("the file dialog did not come up (CommDlgExtendedError)", "", e, GetLastError());
        release243(t->res); t->res = NULL;
        hr = t->closing ? t->closehr : e ? H_FAIL : H_CANCELLED;
    }
    for (i = 0; i < 4; i++) free243(d[i]);
    if (tpl) GlobalFree((HGLOBAL)tpl);
    free243(buf);
    return hr;
}

/* ---- the dialog for folders ---- */
typedef struct { HWND hwndOwner; const void *pidlRoot; void *pszDisplayName; const void *lpszTitle; UINT ulFlags; void *lpfn; LPARAM lParam; int iImage; } BI243;
void *WINAPI rex_SHBrowseForFolderW(void *bi);             /* shimapi50.c: the system's, or REXSHIM's own */
void *WINAPI rex_SHBrowseForFolderA(void *bi);
static void path243(FD243 *t, const void *pidl, WCHAR *out, int cap)
{
    typedef BOOL (WINAPI *PW)(const void *, WCHAR *); typedef BOOL (WINAPI *PA)(const void *, char *);
    HMODULE sh = GetModuleHandleA("SHELL32.DLL"); PW w = sh && !t->ansi ? (PW)GetProcAddress(sh, "SHGetPathFromIDListW") : NULL; PA a = sh && t->ansi ? (PA)GetProcAddress(sh, "SHGetPathFromIDListA") : NULL;
    out[0] = 0;
    if (!pidl || rexsh_pidl_path((const BYTE *)pidl, out, cap)) return;
    out[0] = 0;
    if (a) { char p[MAX_PATH]; p[0] = 0; if (a(pidl, p)) MultiByteToWideChar(CP_ACP, 0, p, -1, out, cap); }
    else if (w) { WCHAR p[MAX_PATH]; p[0] = 0; if (w(pidl, p)) cpy243(out, p, cap); }
}
static BOOL CALLBACK area243(HWND h, UINT m, WPARAM w, LPARAM l)  /* the child dialog below the tree */
{
    if (m == WM_INITDIALOG) { OFN243 o; memset(&o, 0, sizeof o); o.lCustData = l; hook243(h, m, 0, (LPARAM)&o); return FALSE; }
    if (m == WM_NOTIFY) return FALSE;
    return (BOOL)hook243(h, m, w, l);
}
static int CALLBACK tree243(HWND h, UINT m, LPARAM l, LPARAM d)
{
    FD243 *t = (FD243 *)d; WCHAR p[MAX_PATH]; int i;
    if (!t) return 0;
    if (m == 1) {                                          /* BFFM_INITIALIZED */
        LPCWSTR s = t->cur[0] ? t->cur : t->folder ? t->folder : t->deffolder;
        t->dlg = h;
        if (t->okl) put243(t, IDOK, t->okl);
        if (t->nc) {
            WORD *tpl = tpl243(t); RECT r, w, c; HWND k;
            k = tpl ? CreateDialogIndirectParamW(GetModuleHandleA("REXSHIM.DLL"), (LPCDLGTEMPLATEW)tpl, h, (DLGPROC)area243, (LPARAM)t) : NULL;
            if (tpl) GlobalFree((HGLOBAL)tpl);
            if (k) {
                GetClientRect(h, &r); GetWindowRect(h, &w); GetClientRect(k, &c);
                SetWindowPos(k, NULL, 0, r.bottom, r.right, c.bottom, SWP_NOZORDER | SWP_NOACTIVATE);
                SetWindowPos(h, NULL, 0, 0, w.right - w.left, w.bottom - w.top + c.bottom, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
                place243(t); ShowWindow(k, SW_SHOWNA);
            }
        }
        if (s && *s) { set243(&t->want, s); go243(t); }
    } else if (m == 2) {                                   /* BFFM_SELCHANGED */
        path243(t, (const void *)l, p, MAX_PATH);
        i = t->cur[0] && same243(p, t->cur);
        if (!p[0] || i) return 0;
        cpy243(t->cur, p, MAX_PATH);
        tell243(t, 6);
    }
    return 0;
}
static HRESULT folder243(FD243 *t, HWND owner)
{
    BI243 b; WCHAR p[MAX_PATH], shown[MAX_PATH]; void *id; char *ti = NULL; HRESULT hr = H_CANCELLED; HMODULE sh;
    t->ansi = is9x243(); t->tree = 1;
    if (t->ansi) ti = narrow243(t->title, -1);
    for (;;) {
        memset(&b, 0, sizeof b); memset(shown, 0, sizeof shown);
        b.hwndOwner = owner; b.pszDisplayName = shown; b.lpszTitle = t->ansi ? (const void *)ti : (const void *)t->title; b.lpfn = (void *)tree243; b.lParam = (LPARAM)t;
        b.ulFlags = 0x0001 | 0x0040;                          /* BIF_RETURNONLYFSDIRS, BIF_NEWDIALOGSTYLE: with a button for a new folder (before Windows 2000 shimapi157.c's dialog) */
        id = t->ansi ? rex_SHBrowseForFolderA(&b) : rex_SHBrowseForFolderW(&b);
        t->dlg = t->child = NULL;
        if (!id) { hr = t->closing ? t->closehr : H_CANCELLED; break; }
        path243(t, id, p, MAX_PATH);
        sh = GetModuleHandleA("SHELL32.DLL");
        {   typedef HRESULT (WINAPI *PM)(void **); PM g = sh ? (PM)GetProcAddress(sh, "SHGetMalloc") : NULL; void *m = NULL;
            if (g && g(&m) == S_OK && m) { ((void (WINAPI *)(void *, void *))SLOT243(m, 5))(m, id); release243(m); } else rex_CoTaskMemFree(id); }
        if (!p[0]) continue;
        cpy243(t->cur, p, MAX_PATH); set243(&t->typed, leaf243(p));
        t->res = rexsh_items(p, 0);
        if (tell243(t, 3) == S_OK) { hr = t->res ? S_OK : H_OOM; break; }
        release243(t->res); t->res = NULL;                 /* not this one: again, with it chosen */
    }
    free243(ti); t->tree = 0;
    return hr;
}

/* ---- IFileOpenDialog / IFileSaveDialog ---- */
static HRESULT WINAPI fd_QI(FD243 *t, const GUID *iid, void **out)
{
    if (!out) return H_POINTER;
    *out = NULL;
    if (!iid) return H_INVALID;
    if (eq243(iid, &I_UNKNOWN) || eq243(iid, &I_MODAL) || eq243(iid, &I_DIALOG) || eq243(iid, t->save ? &I_SAVE : &I_OPEN)) *out = t;
    else if (eq243(iid, &I_CUSTOMIZE)) *out = &t->vc;
    else if (eq243(iid, &I_OLEWINDOW)) *out = &t->vw;
    else { rexsh_trace("the file dialog is asked for something it has not", "", iid->Data1, *(const DWORD *)&iid->Data2); return H_NOIFACE; }
    InterlockedIncrement(&t->ref);
    return S_OK;
}
static ULONG WINAPI fd_AddRef(FD243 *t) { return (ULONG)InterlockedIncrement(&t->ref); }
static ULONG WINAPI fd_Release(FD243 *t)
{
    LONG r = InterlockedDecrement(&t->ref); int i, k;
    if (r) return (ULONG)r;
    release243(t->res);
    for (i = 0; i < 8; i++) release243(t->ev[i]);
    for (i = 0; i < t->nc; i++) { for (k = 0; k < t->c[i]->n; k++) free243(t->c[i]->it[k].text); free243(t->c[i]->it); free243(t->c[i]->text); free243(t->c[i]); }
    for (i = 0; i < t->nplace; i++) free243(t->place[i]);
    free243(t->filter); free243(t->folder); free243(t->deffolder); free243(t->name); free243(t->title); free243(t->defext); free243(t->okl); free243(t->namel); free243(t->typed); free243(t->want);
    free243(t);
    return 0;
}
static CT243 *add243(FD243 *t, int kind, DWORD id, LPCWSTR text)
{
    CT243 *c = t->nc < 64 ? (CT243 *)mem243(sizeof *c) : NULL;
    if (!c) return NULL;
    c->kind = kind; c->id = id; c->st = 3; c->ix = t->nc; c->group = kind == K_GROUP || kind == K_PLACES ? -1 : t->group; c->text = text ? dup243(text) : NULL;
    t->c[t->nc++] = c;
    return c;
}
static int additem243(CT243 *c, DWORD id, LPCWSTR text)
{
    IT243 *n = (IT243 *)mem243((SIZE_T)(c->n + 1) * sizeof *n);
    if (!n) return 0;
    if (c->n) memcpy(n, c->it, (SIZE_T)c->n * sizeof *n);
    n[c->n].id = id; n[c->n].st = 3; n[c->n].text = dup243(text);
    free243(c->it); c->it = n; c->n++;
    return 1;
}
static HRESULT WINAPI fd_Show(FD243 *t, HWND owner)
{
    HRESULT hr; int i, g = t->group; CT243 *p = NULL;
    if (t->up) return H_UNEXPECTED;
    InterlockedIncrement(&t->ref);
    release243(t->res); t->res = NULL; set243(&t->typed, NULL); set243(&t->want, NULL);
    t->up = 1; t->first = t->closing = t->going = t->tree = 0; t->cur[0] = 0; t->dlg = t->child = NULL; t->group = -1;
    for (i = 0; i < t->nc; i++) if (t->c[i]->kind == K_PLACES) p = t->c[i];
    if (t->nplace && !p && (!nt3_243() || (t->opts & O_FOLDERS))) p = add243(t, K_PLACES, 0, NULL);
    if (p) for (i = p->n; i < t->nplace; i++) additem243(p, (DWORD)i, t->place[i]);
    rexsh_trace("a file dialog of Vista's kind", t->save ? "(save)" : "(open)", (DWORD)t->opts, (DWORD)(ULONG_PTR)owner);
    hr = t->opts & O_FOLDERS ? folder243(t, owner) : files243(t, owner);
    rexsh_trace("the file dialog has ended", "", (DWORD)hr, 0);
    if (t->types && !t->typeidx) t->typeidx = 1;
    t->up = 0; t->dlg = t->child = NULL; t->group = g; set243(&t->want, NULL);
    fd_Release(t);
    return hr;
}
typedef struct { LPCWSTR name, spec; } SPEC243;
/* REX_TRACE: what a program asks of the dialog and gets "no" for */
static HRESULT no243(const char *what, HRESULT hr, DWORD a) { if (hr < 0) rexsh_trace("the file dialog says no to", what, (DWORD)hr, a); return hr; }
static HRESULT WINAPI fd_SetFileTypes(FD243 *t, UINT n, const SPEC243 *fs)
{
    UINT i; int len = 1, k, a, c, pat; LPWSTR b, p;
    if (!fs) return H_INVALID;
    if (t->types) return no243("SetFileTypes", H_UNEXPECTED, n);
    if (!n) return S_OK;
    for (i = 0; i < n; i++) len += wl243(fs[i].name) + 2 * wl243(fs[i].spec) + 6;
    b = (LPWSTR)mem243((SIZE_T)(len + 1) * sizeof(WCHAR));
    if (!b) return H_OOM;
    for (p = b, i = 0; i < n; i++) {
        a = wl243(fs[i].name); c = wl243(fs[i].spec);
        for (pat = k = 0; k < a; k++) if (fs[i].name[k] == '*') pat = 1;
        if (a) memcpy(p, fs[i].name, (SIZE_T)a * sizeof(WCHAR));
        p += a;
        if (!pat && c && c <= 60) { if (a) *p++ = ' '; *p++ = '('; memcpy(p, fs[i].spec, (SIZE_T)c * sizeof(WCHAR)); p += c; *p++ = ')'; }        /* as Vista's dialog shows them */
        if (p == b || !p[-1]) *p++ = ' ';                  /* (an empty name would end the list) */
        p++;
        if (c) memcpy(p, fs[i].spec, (SIZE_T)c * sizeof(WCHAR));
        p += c + 1;
    }
    free243(t->filter); t->filter = b; t->filterlen = (int)(p - b) + 1; t->types = n;
    return S_OK;
}
static HRESULT WINAPI fd_SetFileTypeIndex(FD243 *t, UINT i)
{
    if (!t->types) return H_FAIL;
    if (i < 1) i = 1;
    if (i > t->types) i = t->types;
    t->typeidx = i;
    if (t->up && t->dlg && !t->tree) {                     /* the list of the dialog, as if it was chosen there */
        HWND c = GetDlgItem(t->dlg, 0x470); int k; static const WORD code[] = { CBN_SELCHANGE, 9 /* CBN_SELENDOK */, CBN_CLOSEUP };
        if (!c || (int)SendMessageA(c, CB_GETCURSEL, 0, 0) == (int)i - 1) return S_OK;
        SendMessageA(c, CB_SETCURSEL, i - 1, 0);
        for (k = 0, t->typed_ok = 0; k < 3 && !t->typed_ok; k++) SendMessageA(t->dlg, WM_COMMAND, MAKEWPARAM(0x470, code[k]), (LPARAM)c);
        t->typeidx = i;
    }
    return S_OK;
}
static HRESULT WINAPI fd_GetFileTypeIndex(FD243 *t, UINT *i) { if (!i) return H_INVALID; *i = t->typeidx; return S_OK; }
static HRESULT WINAPI fd_Advise(FD243 *t, void *ev, DWORD *cookie)
{
    int i;
    if (!ev || !cookie) return H_INVALID;
    for (i = 0; i < 8; i++) if (!t->ev[i]) { ((ULONG (WINAPI *)(void *))SLOT243(ev, 1))(ev); t->ev[i] = ev; *cookie = (DWORD)(i + 1); return S_OK; }
    return H_OOM;
}
static HRESULT WINAPI fd_Unadvise(FD243 *t, DWORD c)
{
    void *e;
    if (c < 1 || c > 8 || !t->ev[c - 1]) return H_INVALID;
    e = t->ev[c - 1]; t->ev[c - 1] = NULL; release243(e);
    return S_OK;
}
static HRESULT WINAPI fd_SetOptions(FD243 *t, DWORD o) { if (o & O_WRONG) return no243("SetOptions", H_INVALID, o); t->opts = o; return S_OK; }
static HRESULT WINAPI fd_GetOptions(FD243 *t, DWORD *o) { if (!o) return H_INVALID; *o = t->opts; return S_OK; }
static HRESULT WINAPI fd_SetFolder(FD243 *t, void *item)
{
    LPWSTR p;
    if (!item) { set243(&t->folder, NULL); return S_OK; }
    p = rexsh_item_path(item);
    if (!p) return no243("SetFolder", H_INVALID, 0);
    free243(t->folder); t->folder = p;
    if (t->up && t->dlg) want243(t, p);
    return S_OK;
}
static HRESULT WINAPI fd_SetDefaultFolder(FD243 *t, void *item)
{
    LPWSTR p = item ? rexsh_item_path(item) : NULL;
    if (item && !p) return no243("SetDefaultFolder", H_INVALID, 0);
    free243(t->deffolder); t->deffolder = p;
    return S_OK;
}
static HRESULT WINAPI fd_GetFolder(FD243 *t, void **out)
{
    WCHAR cur[MAX_PATH]; LPCWSTR p;
    if (!out) return H_INVALID;
    cur[0] = 0; p = t->up && t->cur[0] ? t->cur : t->folder ? t->folder : t->deffolder;
    if (!p) { GetCurrentDirectoryW(MAX_PATH, cur); p = cur; }
    *out = rexsh_item(p);
    return *out ? S_OK : H_OOM;
}
/* what is chosen in the dialog now, in the form of its results: a path, or folder NUL name NUL name NUL NUL */
static int chosen243(FD243 *t, WCHAR *b, int cap, int *multi)
{
    WCHAR *s = (WCHAR *)mem243((SIZE_T)cap * sizeof(WCHAR)); int k = 0, n = 0, i;
    *multi = 0; b[0] = 0;
    if (!s) return 0;
    if (t->tree) { cpy243(b, t->cur, cap); free243(s); return b[0] != 0; }
    if (!ask243(t, 0, s, cap)) { free243(s); return 0; }
    if (s[0] != '"' && (s[1] == ':' || s[0] == '\\')) { cpy243(b, s, cap); free243(s); return 1; }
    ask243(t, 2, b, cap); k = wl243(b);
    for (i = 0; s[i] == '"'; ) { n++; for (i++; s[i] && s[i] != '"'; i++) ; if (s[i]) i++; while (s[i] == ' ') i++; }
    if (n > 1) {
        *multi = 1; b[++k] = 0;
        for (i = 0; s[i] == '"' && k < cap - 2; ) { for (i++; s[i] && s[i] != '"' && k < cap - 3; i++) b[k++] = s[i]; b[k++] = 0; if (s[i]) i++; while (s[i] == ' ') i++; }
        b[k] = 0;
    } else {
        if (k && b[k - 1] != '\\' && k < cap - 1) b[k++] = '\\';
        for (i = n ? 1 : 0; s[i] && s[i] != '"' && k < cap - 1; i++) b[k++] = s[i];
        b[k] = 0;
    }
    free243(s);
    return 1;
}
static HRESULT WINAPI fd_GetCurrentSelection(FD243 *t, void **out)
{
    WCHAR *b; int multi; void *a, *it; HRESULT hr = H_FAIL;
    if (!out) return H_INVALID;
    if (t->up && t->dlg && (b = (WCHAR *)mem243((FBUF243 + 2) * sizeof(WCHAR))) != NULL) {
        if (chosen243(t, b, FBUF243, &multi) && (a = rexsh_items(b, multi)) != NULL) {
            it = rexsh_items_at(a, 0);
            if (it) { ((ULONG (WINAPI *)(void *))SLOT243(it, 1))(it); *out = it; hr = S_OK; }
            release243(a);
        }
        free243(b);
    } else if (t->res && (it = rexsh_items_at(t->res, 0)) != NULL) { ((ULONG (WINAPI *)(void *))SLOT243(it, 1))(it); *out = it; hr = S_OK; }
    return hr;
}
static HRESULT WINAPI fd_SetFileName(FD243 *t, LPCWSTR s)
{
    set243(&t->name, s);
    if (t->up) { put243(t, 0x480, s ? s : L""); set243(&t->typed, s); }
    return S_OK;
}
static HRESULT WINAPI fd_GetFileName(FD243 *t, LPWSTR *out)
{
    WCHAR b[MAX_PATH * 2]; LPCWSTR s;
    if (!out) return H_INVALID;
    *out = NULL;
    if (t->up && t->dlg && !t->tree) { ask243(t, 0, b, MAX_PATH * 2); s = b; } else s = t->typed ? t->typed : t->name;
    if (!s) return H_FAIL;
    *out = cdup243(s);
    return *out ? S_OK : H_OOM;
}
static HRESULT WINAPI fd_SetTitle(FD243 *t, LPCWSTR s) { set243(&t->title, s && *s ? s : NULL); if (t->up && t->dlg && t->title) SetWindowTextW(t->dlg, t->title); return S_OK; }
static HRESULT WINAPI fd_SetOkButtonLabel(FD243 *t, LPCWSTR s) { set243(&t->okl, s && *s ? s : NULL); if (t->up && t->okl) put243(t, IDOK, t->okl); return S_OK; }
static HRESULT WINAPI fd_SetFileNameLabel(FD243 *t, LPCWSTR s) { set243(&t->namel, s && *s ? s : NULL); if (t->up && t->namel) put243(t, 0x442, t->namel); return S_OK; }
static HRESULT WINAPI fd_GetResult(FD243 *t, void **out)
{
    void *it;
    if (!out) return H_INVALID;
    if (!t->res || (it = rexsh_items_at(t->res, 0)) == NULL) return H_UNEXPECTED;
    ((ULONG (WINAPI *)(void *))SLOT243(it, 1))(it); *out = it;
    return S_OK;
}
static HRESULT WINAPI fd_AddPlace(FD243 *t, void *item, UINT where)
{
    LPWSTR p; int i;
    if (where > 1 || !item) return H_INVALID;
    if (t->up) return H_UNEXPECTED;
    p = rexsh_item_path(item);
    if (!p) return H_INVALID;
    for (i = 0; i < t->nplace; i++) if (same243(t->place[i], p)) { free243(p); return S_OK; }
    if (t->nplace == 8) { free243(p); return H_OOM; }
    if (where) { for (i = t->nplace; i > 0; i--) t->place[i] = t->place[i - 1]; t->place[0] = p; } else t->place[t->nplace] = p;      /* FDAP_TOP 1, FDAP_BOTTOM 0 */
    t->nplace++;
    return S_OK;
}
static HRESULT WINAPI fd_SetDefaultExtension(FD243 *t, LPCWSTR s) { set243(&t->defext, s && *s ? s : NULL); return S_OK; }
static HRESULT WINAPI fd_Close(FD243 *t, HRESULT hr)
{
    if (!t->up || !t->dlg) return H_FAIL;
    t->closing = 1; t->closehr = hr;
    PostMessageA(t->dlg, WM_COMMAND, IDCANCEL, 0);
    return S_OK;
}
static HRESULT WINAPI fd_SetClientGuid(FD243 *t, const GUID *g) { (void)t; return g ? S_OK : H_INVALID; }     /* (a name for what Windows remembers of the dialog: the classic one remembers nothing) */
static HRESULT WINAPI fd_ClearClientData(FD243 *t) { (void)t; return H_FAIL; }                                /* (nothing remembered: as Windows answers then) */
static HRESULT WINAPI fd_SetFilter(FD243 *t, void *f) { (void)t; return f ? no243("SetFilter", H_NOTIMPL, 0) : S_OK; }
static HRESULT WINAPI fd_GetResults(FD243 *t, void **out)
{
    if (!out) return H_INVALID;
    if (!t->res) return H_FAIL;
    ((ULONG (WINAPI *)(void *))SLOT243(t->res, 1))(t->res); *out = t->res;
    return S_OK;
}
static HRESULT WINAPI fd_GetSelectedItems(FD243 *t, void **out)
{
    WCHAR *b; int multi; HRESULT hr = H_FAIL;
    if (!out) return H_INVALID;
    if (!t->up || !t->dlg) return fd_GetResults(t, out);
    b = (WCHAR *)mem243((FBUF243 + 2) * sizeof(WCHAR));
    if (!b) return H_OOM;
    if (chosen243(t, b, FBUF243, &multi) && (*out = rexsh_items(b, multi)) != NULL) hr = S_OK;
    free243(b);
    return hr;
}
static HRESULT WINAPI fd_SetSaveAsItem(FD243 *t, void *item)
{
    LPWSTR p = item ? rexsh_item_path(item) : NULL; int n;
    if (!p) return H_INVALID;
    fd_SetFileName(t, leaf243(p));
    n = (int)(leaf243(p) - p);
    if (n > 3) n--;
    if (n > 0) { p[n] = 0; set243(&t->folder, p); if (t->up && t->dlg) want243(t, p); }
    free243(p);
    return S_OK;
}
static HRESULT WINAPI fd_SetProperties(FD243 *t, void *store) { (void)t; (void)store; return S_OK; }
static HRESULT WINAPI fd_SetCollectedProperties(FD243 *t, void *list, BOOL more) { (void)t; (void)list; (void)more; return S_OK; }
static HRESULT WINAPI fd_GetProperties(FD243 *t, void **store) { (void)t; if (store) *store = NULL; return H_NOTIMPL; }
static HRESULT WINAPI fd_ApplyProperties(FD243 *t, void *item, void *store, HWND w, void *sink) { (void)t; (void)item; (void)store; (void)w; (void)sink; return H_NOTIMPL; }

/* ---- IFileDialogCustomize ---- */
static HRESULT WINAPI cu_QI(void *p, const GUID *iid, void **out) { return fd_QI(FROM_C(p), iid, out); }
static ULONG WINAPI cu_AddRef(void *p) { return fd_AddRef(FROM_C(p)); }
static ULONG WINAPI cu_Release(void *p) { return fd_Release(FROM_C(p)); }
static CT243 *find243(FD243 *t, DWORD id) { int i; for (i = 0; i < t->nc; i++) if (t->c[i]->kind != K_PLACES && t->c[i]->id == id) return t->c[i]; return NULL; }
static IT243 *item243(CT243 *c, DWORD id) { int i; for (i = 0; c && i < c->n; i++) if (c->it[i].id == id) return &c->it[i]; return NULL; }
static HRESULT make1_243(void *p, int kind, DWORD id, LPCWSTR text, CT243 **out)
{
    FD243 *t = FROM_C(p); CT243 *c; int i;
    if (t->up || find243(t, id)) return H_UNEXPECTED;
    for (i = 0; kind == K_OPEN && i < t->nc; i++) if (t->c[i]->kind == K_OPEN) return H_UNEXPECTED;
    c = add243(t, kind, id, text);
    if (!c) return H_OOM;
    if (out) *out = c;
    return S_OK;
}
static HRESULT WINAPI cu_EnableOpenDropDown(void *p, DWORD id) { return make1_243(p, K_OPEN, id, NULL, NULL); }
static HRESULT WINAPI cu_AddMenu(void *p, DWORD id, LPCWSTR s) { return make1_243(p, K_MENU, id, s, NULL); }
static HRESULT WINAPI cu_AddPushButton(void *p, DWORD id, LPCWSTR s) { return make1_243(p, K_PUSH, id, s, NULL); }
static HRESULT WINAPI cu_AddComboBox(void *p, DWORD id) { return make1_243(p, K_COMBO, id, NULL, NULL); }
static HRESULT WINAPI cu_AddRadioButtonList(void *p, DWORD id) { return make1_243(p, K_RADIO, id, NULL, NULL); }
static HRESULT WINAPI cu_AddCheckButton(void *p, DWORD id, LPCWSTR s, BOOL on) { CT243 *c; HRESULT h = make1_243(p, K_CHECK, id, s, &c); if (h == S_OK) c->checked = on != 0; return h; }
static HRESULT WINAPI cu_AddEditBox(void *p, DWORD id, LPCWSTR s) { return make1_243(p, K_EDIT, id, s, NULL); }
static HRESULT WINAPI cu_AddSeparator(void *p, DWORD id) { return make1_243(p, K_SEP, id, NULL, NULL); }
static HRESULT WINAPI cu_AddText(void *p, DWORD id, LPCWSTR s) { return make1_243(p, K_TEXT, id, s, NULL); }
static HRESULT WINAPI cu_SetControlLabel(void *p, DWORD id, LPCWSTR s)
{
    FD243 *t = FROM_C(p); CT243 *c = find243(t, id);
    if (!c) return H_INVALID;
    if (c->kind == K_OPEN) return H_NOTIMPL;
    if (c->kind == K_MENU || c->kind == K_PUSH || c->kind == K_CHECK || c->kind == K_TEXT || c->kind == K_GROUP) { set243(&c->text, s ? s : L""); if (c->w) { SetWindowTextW(c->w, c->text); if (c->kind == K_MENU || c->kind == K_PUSH) place243(t); } }
    return S_OK;
}
static HRESULT WINAPI cu_GetControlState(void *p, DWORD id, DWORD *st)
{
    CT243 *c = find243(FROM_C(p), id);
    if (!c || !st) return H_INVALID;
    if (c->kind == K_OPEN) return H_NOTIMPL;
    *st = c->st;
    return S_OK;
}
static HRESULT WINAPI cu_SetControlState(void *p, DWORD id, DWORD st)
{
    FD243 *t = FROM_C(p); CT243 *c = find243(t, id);
    if (!c) return H_INVALID;
    if (c->kind == K_OPEN) return H_NOTIMPL;
    if (c->st == (st & 3)) return S_OK;
    c->st = st & 3; again243(t); apply243(t, c);
    return S_OK;
}
static HRESULT WINAPI cu_GetEditBoxText(void *p, DWORD id, LPWSTR *out)
{
    CT243 *c = find243(FROM_C(p), id);
    if (!out) return H_POINTER;
    *out = NULL;
    if (!c || c->kind != K_EDIT) return H_FAIL;
    *out = cdup243(c->text);
    return *out ? S_OK : H_OOM;
}
static HRESULT WINAPI cu_SetEditBoxText(void *p, DWORD id, LPCWSTR s)
{
    CT243 *c = find243(FROM_C(p), id); LPWSTR n;
    if (!c || c->kind != K_EDIT) return H_FAIL;
    n = dup243(s); if (!n) return H_OOM;
    free243(c->text); c->text = n;
    if (c->w) { n = dup243(s); SetWindowTextW(c->w, n ? n : L""); free243(n); }      /* (EN_CHANGE takes it back into c->text) */
    return S_OK;
}
static HRESULT WINAPI cu_GetCheckButtonState(void *p, DWORD id, BOOL *on) { CT243 *c = find243(FROM_C(p), id); if (!on) return H_POINTER; if (!c || c->kind != K_CHECK) return H_FAIL; *on = c->checked; return S_OK; }
static HRESULT WINAPI cu_SetCheckButtonState(void *p, DWORD id, BOOL on)
{
    CT243 *c = find243(FROM_C(p), id);
    if (!c || c->kind != K_CHECK) return H_FAIL;
    c->checked = on != 0; if (c->w) SendMessageA(c->w, BM_SETCHECK, (WPARAM)c->checked, 0);
    return S_OK;
}
static int holds243(CT243 *c) { return c->kind == K_OPEN || c->kind == K_MENU || c->kind == K_COMBO || c->kind == K_RADIO; }
static int list243(CT243 *c) { return c->kind == K_OPEN || c->kind == K_COMBO; }
static HRESULT WINAPI cu_AddControlItem(void *p, DWORD id, DWORD item, LPCWSTR s)
{
    FD243 *t = FROM_C(p); CT243 *c = find243(t, id);
    if (!c) return H_INVALID;
    if (!holds243(c)) return H_NOIFACE;
    if (item243(c, item)) return H_INVALID;
    if (t->up && c->kind == K_RADIO) return H_UNEXPECTED;                /* (its buttons are made with the dialog) */
    if (!list243(c) && c->n >= 254) return H_OOM;
    if (!additem243(c, item, s)) return H_OOM;
    if (list243(c)) fill243(t, c);
    return S_OK;
}
static HRESULT WINAPI cu_RemoveControlItem(void *p, DWORD id, DWORD item)
{
    FD243 *t = FROM_C(p); CT243 *c = find243(t, id); IT243 *q; int i;
    if (!c) return H_INVALID;
    if (!holds243(c)) return H_NOIFACE;
    q = item243(c, item); if (!q) return H_UNEXPECTED;
    if (t->up && c->kind == K_RADIO) return H_UNEXPECTED;
    free243(q->text); i = (int)(q - c->it);
    for (; i < c->n - 1; i++) c->it[i] = c->it[i + 1];
    c->n--;
    if (c->has && c->sel == item) c->has = 0;
    if (list243(c)) fill243(t, c);
    return S_OK;
}
static HRESULT WINAPI cu_RemoveAllControlItems(void *p, DWORD id) { (void)p; (void)id; return H_NOTIMPL; }          /* (as in every version of Windows) */
static HRESULT WINAPI cu_GetControlItemState(void *p, DWORD id, DWORD item, DWORD *st) { CT243 *c = find243(FROM_C(p), id); IT243 *q = item243(c, item); if (!q || !st) return H_INVALID; *st = q->st; return S_OK; }
static HRESULT WINAPI cu_SetControlItemState(void *p, DWORD id, DWORD item, DWORD st)
{
    FD243 *t = FROM_C(p); CT243 *c = find243(t, id); IT243 *q = item243(c, item);
    if (!q) return H_INVALID;
    q->st = st & 3; if (list243(c)) fill243(t, c); else { if (c->kind == K_RADIO) again243(t); apply243(t, c); }
    return S_OK;
}
static HRESULT WINAPI cu_GetSelectedControlItem(void *p, DWORD id, DWORD *item)
{
    CT243 *c = find243(FROM_C(p), id);
    if (!c || !item) return H_INVALID;
    if (c->kind != K_COMBO && c->kind != K_RADIO && c->kind != K_OPEN) return H_NOTIMPL;
    if (c->has) { *item = c->sel; return S_OK; }
    if (c->kind == K_OPEN && c->n) { *item = c->it[0].id; return S_OK; }
    return H_FAIL;
}
static HRESULT WINAPI cu_SetSelectedControlItem(void *p, DWORD id, DWORD item)
{
    FD243 *t = FROM_C(p); CT243 *c = find243(t, id); int i;
    if (!c) return H_INVALID;
    if (c->kind != K_COMBO && c->kind != K_RADIO) return H_NOTIMPL;
    if (!item243(c, item)) return H_INVALID;
    c->has = 1; c->sel = item;
    if (c->kind == K_COMBO) fill243(t, c);
    else if (t->child) for (i = 0; i < c->n; i++) SendDlgItemMessageA(t->child, ID243(c->ix, i), BM_SETCHECK, (WPARAM)(c->it[i].id == item), 0);
    return S_OK;
}
static HRESULT WINAPI cu_StartVisualGroup(void *p, DWORD id, LPCWSTR s)
{
    FD243 *t = FROM_C(p); CT243 *c; HRESULT h;
    if (t->group >= 0) return H_UNEXPECTED;
    h = make1_243(p, K_GROUP, id, s, &c);
    if (h == S_OK) t->group = c->ix;
    return h;
}
static HRESULT WINAPI cu_EndVisualGroup(void *p) { FROM_C(p)->group = -1; return S_OK; }
static HRESULT WINAPI cu_MakeProminent(void *p, DWORD id) { CT243 *c = find243(FROM_C(p), id); if (!c) return H_INVALID; c->prom = 1; return S_OK; }
static HRESULT WINAPI cu_SetControlItemText(void *p, DWORD id, DWORD item, LPCWSTR s)
{
    FD243 *t = FROM_C(p); CT243 *c = find243(t, id); IT243 *q = item243(c, item);
    if (!q) return H_INVALID;
    set243(&q->text, s ? s : L"");
    if (list243(c)) fill243(t, c); else if (c->kind == K_RADIO && t->child) SetDlgItemTextW(t->child, ID243(c->ix, (int)(q - c->it)), q->text);
    return S_OK;
}

/* ---- IOleWindow ---- */
static HRESULT WINAPI ow_QI(void *p, const GUID *iid, void **out) { return fd_QI(FROM_W(p), iid, out); }
static ULONG WINAPI ow_AddRef(void *p) { return fd_AddRef(FROM_W(p)); }
static ULONG WINAPI ow_Release(void *p) { return fd_Release(FROM_W(p)); }
static HRESULT WINAPI ow_GetWindow(void *p, HWND *w) { if (!w) return H_INVALID; *w = FROM_W(p)->dlg; return S_OK; }
static HRESULT WINAPI ow_ContextSensitiveHelp(void *p, BOOL on) { (void)p; (void)on; return H_NOTIMPL; }

#define COMMON243 \
    (void *)fd_QI, (void *)fd_AddRef, (void *)fd_Release, (void *)fd_Show, (void *)fd_SetFileTypes, (void *)fd_SetFileTypeIndex, (void *)fd_GetFileTypeIndex, \
    (void *)fd_Advise, (void *)fd_Unadvise, (void *)fd_SetOptions, (void *)fd_GetOptions, (void *)fd_SetDefaultFolder, (void *)fd_SetFolder, (void *)fd_GetFolder, \
    (void *)fd_GetCurrentSelection, (void *)fd_SetFileName, (void *)fd_GetFileName, (void *)fd_SetTitle, (void *)fd_SetOkButtonLabel, (void *)fd_SetFileNameLabel, \
    (void *)fd_GetResult, (void *)fd_AddPlace, (void *)fd_SetDefaultExtension, (void *)fd_Close, (void *)fd_SetClientGuid, (void *)fd_ClearClientData, (void *)fd_SetFilter
static void *const g_open243[] = { COMMON243, (void *)fd_GetResults, (void *)fd_GetSelectedItems };
static void *const g_save243[] = { COMMON243, (void *)fd_SetSaveAsItem, (void *)fd_SetProperties, (void *)fd_SetCollectedProperties, (void *)fd_GetProperties, (void *)fd_ApplyProperties };
static void *const g_cust243[] = {
    (void *)cu_QI, (void *)cu_AddRef, (void *)cu_Release, (void *)cu_EnableOpenDropDown, (void *)cu_AddMenu, (void *)cu_AddPushButton, (void *)cu_AddComboBox,
    (void *)cu_AddRadioButtonList, (void *)cu_AddCheckButton, (void *)cu_AddEditBox, (void *)cu_AddSeparator, (void *)cu_AddText, (void *)cu_SetControlLabel,
    (void *)cu_GetControlState, (void *)cu_SetControlState, (void *)cu_GetEditBoxText, (void *)cu_SetEditBoxText, (void *)cu_GetCheckButtonState, (void *)cu_SetCheckButtonState,
    (void *)cu_AddControlItem, (void *)cu_RemoveControlItem, (void *)cu_RemoveAllControlItems, (void *)cu_GetControlItemState, (void *)cu_SetControlItemState,
    (void *)cu_GetSelectedControlItem, (void *)cu_SetSelectedControlItem, (void *)cu_StartVisualGroup, (void *)cu_EndVisualGroup, (void *)cu_MakeProminent, (void *)cu_SetControlItemText
};
static void *const g_wind243[] = { (void *)ow_QI, (void *)ow_AddRef, (void *)ow_Release, (void *)ow_GetWindow, (void *)ow_ContextSensitiveHelp };

#if defined(_M_IX86) || defined(__i386__)
/* REX_TRACE: each method that is called, by its place in the table */
static void __cdecl said243(int slot) { DWORD e = GetLastError(); rexsh_trace("the file dialog: method", "", (DWORD)slot, 0); SetLastError(e); }
static void *const *told243(void *const *v, int n)
{
    static void **made[2]; static int k; void **t; BYTE *c; int i; char x[4]; DWORD old;
    if (!GetEnvironmentVariableA("REX_TRACE", x, sizeof x) && GetLastError() == ERROR_ENVVAR_NOT_FOUND) return v;
    for (i = 0; i < k; i++) if (made[i][-1] == (void *)v) return made[i];
    if (k == 2 || (t = (void **)VirtualAlloc(NULL, 4096, MEM_COMMIT, PAGE_EXECUTE_READWRITE)) == NULL) return v;
    c = (BYTE *)(t + n + 1); *t++ = (void *)v;
    for (i = 0; i < n; i++, c += 20) {             /* pushad; push i; call said243; add esp, 4; popad; jmp the method */
        t[i] = i < 3 ? v[i] : (void *)c; c[0] = 0x60; c[1] = 0x6A; c[2] = (BYTE)i; c[3] = 0xE8; *(DWORD *)(c + 4) = (DWORD)(ULONG_PTR)said243 - (DWORD)(ULONG_PTR)(c + 8);
        c[8] = 0x83; c[9] = 0xC4; c[10] = 4; c[11] = 0x61; c[12] = 0xE9; *(DWORD *)(c + 13) = (DWORD)(ULONG_PTR)v[i] - (DWORD)(ULONG_PTR)(c + 17);
    }
    VirtualProtect(t - 1, 4096, PAGE_EXECUTE_READWRITE, &old); made[k++] = t; return t;
}
#else
#define told243(v, n) (v)
#endif
HRESULT rexsh_filedlg_create(const GUID *clsid, const GUID *iid, void **out)       /* shimapi16.c's list of classes */
{
    FD243 *t; HRESULT hr; int save;
    if (eq243(clsid, &C_OPEN)) save = 0;
    else if (eq243(clsid, &C_SAVE)) save = 1;
    else return H_NOCLASS;
    t = (FD243 *)mem243(sizeof *t);
    if (!t) return H_OOM;
    t->v = save ? told243(g_save243, (int)(sizeof g_save243 / sizeof g_save243[0])) : told243(g_open243, (int)(sizeof g_open243 / sizeof g_open243[0])); t->vc = g_cust243; t->vw = g_wind243; t->ref = 1; t->save = save; t->group = -1;
    t->opts = save ? O_OVERWRITE | O_NOREADONLY | O_PATHEXIST | O_NOCHDIR : O_PATHEXIST | O_FILEEXIST | O_NOCHDIR;                /* the documented defaults */
    hr = fd_QI(t, iid, out);
    rexsh_trace("a file dialog of Vista's kind is made", save ? "(save)" : "(open)", (DWORD)hr, iid->Data1);
    fd_Release(t);
    return hr;
}
