/*
 * RetroExtender - REXSHIM batch 155: the Open and Save dialogs on Windows NT 3.x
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
 * GetOpenFileName / GetSaveFileName of NT 3.x know the structure of 76 bytes
 * (Windows 2000's has 88: refused, no dialog at all - measured on NT 3.1 with
 * IrfanView 4.76) and the flags of the old dialog: a hook or a template made
 * for the Explorer dialog (OFN_EXPLORER) means something else to them.  The
 * request is brought into that form, long names go in and come back (NT 3.1's
 * FAT drives, shimapi90.c), and several chosen files come back as the
 * Explorer dialog gives them: folder, NUL, name, NUL, ..., NUL.
 * Programs made for the Explorer dialog get that one first (shimapi156.c);
 * this is for the others, and where it cannot be shown.
 */
#include <windows.h>
#include <commdlg.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"

#define REXAPI
#define SIZE155 76                                       /* OPENFILENAME up to NT 4.0 */
#define EXPLORER155 0x00080000UL
#define OLDFLAGS155 0x0001FF1FUL                          /* what the old dialog knows, without hooks and templates (0xE0) */
const WCHAR *rexsh_lfn(const WCHAR *in, WCHAR *out, int cap, int create);     /* shimapi90.c */
const char *rexsh_lfn_a(const char *in, char *out, int cap, int create);
const WCHAR *rexsh_lfn_long(const WCHAR *in, WCHAR *out, int cap);
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);

static int nt3_155(void) { DWORD v = GetVersion(); return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3; }
static FARPROC cdlg155(const char *fn)
{
    HMODULE m = GetModuleHandleA("COMDLG32.DLL");
    if (!m) m = LoadLibraryA("COMDLG32.DLL");
    return m ? GetProcAddress(m, fn) : NULL;
}
typedef BOOL (WINAPI *OFW155)(OPENFILENAMEW *);
typedef BOOL (WINAPI *OFA155)(OPENFILENAMEA *);

static void parts155(OPENFILENAMEW *o)                    /* nFileOffset, nFileExtension of what lpstrFile holds */
{
    int i, e = 0; const WCHAR *s = o->lpstrFile;
    o->nFileOffset = 0;
    for (i = 0; s[i]; i++) if (s[i] == '\\' || s[i] == '/' || s[i] == ':') { o->nFileOffset = (WORD)(i + 1); e = 0; } else if (s[i] == '.') e = i + 1;
    o->nFileExtension = (WORD)e;
}
/* "C:\DIR A.TXT B.TXT" -> "C:\DIR" NUL "A.TXT" NUL "B.TXT" NUL NUL, the names long again */
static void multi155(OPENFILENAMEW *o)
{
    WCHAR *s = o->lpstrFile, *q, *t, dir[MAX_PATH], full[MAX_PATH * 2], lg[MAX_PATH * 2]; DWORD n = 0, cap = o->nMaxFile; int k, d, first = 1;
    for (k = 0; s[k] && s[k] != ' '; k++) ;
    if (!s[k]) return;                                    /* one file: a full path */
    t = (WCHAR *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (SIZE_T)(cap + 2) * sizeof(WCHAR));
    if (!t) return;
    for (d = 0; d < k && d < MAX_PATH - 1; d++) dir[d] = s[d];
    dir[d] = 0;
    for (q = s; *q; ) {
        WCHAR name[MAX_PATH]; const WCHAR *r; int m = 0;
        while (*q == ' ') q++;
        if (!*q) break;
        while (*q && *q != ' ' && m < MAX_PATH - 1) name[m++] = *q++;
        name[m] = 0;
        if (first) { r = rexsh_lfn_long(name, lg, MAX_PATH * 2); if (!r) r = name; first = 0; o->nFileOffset = (WORD)(lstrlenW(r) + 1); o->nFileExtension = 0; }
        else {
            const WCHAR *p; lstrcpyW(full, dir); if (d && full[d - 1] != '\\') lstrcatW(full, L"\\"); lstrcatW(full, name);
            r = rexsh_lfn_long(full, lg, MAX_PATH * 2); if (!r) r = full;
            for (p = r; *p; p++) if (*p == '\\') r = p + 1;
        }
        if (n + (DWORD)lstrlenW(r) + 2 > cap) break;
        lstrcpyW(t + n, r); n += (DWORD)lstrlenW(r) + 1;
    }
    t[n] = 0;
    memcpy(s, t, (SIZE_T)(n + 1) * sizeof(WCHAR));
    HeapFree(GetProcessHeap(), 0, t);
}
/* Windows NT 4.0, 95 and 98 know the structure of 76 bytes only and refuse the one of Windows 2000 (88): the dialog never came,
 * without a word (CDERR_STRUCTSIZE; GoldWave 5.70 on NT 4.0, which asks for the version before it chooses the size) */
static int four155(void) { DWORD v = GetVersion(); return LOBYTE(LOWORD(v)) == 4 && (!(v & 0x80000000UL) || HIBYTE(LOWORD(v)) < 90); }
static BOOL clip155(BOOL (WINAPI *f)(void *), void *o)
{
    BYTE c[SIZE155]; BOOL r;
    if (!o || !four155() || *(DWORD *)o <= SIZE155) return f(o);
    memcpy(c, o, SIZE155); *(DWORD *)c = SIZE155;
    r = f(c);
    memcpy((BYTE *)o + sizeof(DWORD), c + sizeof(DWORD), SIZE155 - sizeof(DWORD));
    return r;
}
int rexsh_filedlg(OPENFILENAMEW *o, void *orig, int ansi, int save);        /* shimapi156.c: the dialog of Windows 95; -1 = not for this request */
void rexsh_filedlg_other(void);
static BOOL ofw155(OPENFILENAMEW *o, const char *fn, void *orig, int ansi)
{
    OFW155 f = (OFW155)cdlg155(fn); OPENFILENAMEW c; BOOL r; WCHAR dir[MAX_PATH * 2], file[MAX_PATH * 2]; const WCHAR *p; int ex;
    if (o && nt3_155() && o->lStructSize >= SIZE155 && o->lpstrFile && o->nMaxFile) { int k = rexsh_filedlg(o, orig, ansi, fn[3] == 'S'); if (k >= 0) return k; }
    rexsh_filedlg_other();
    if (!f) return FALSE;
    if (!o || !nt3_155() || o->lStructSize < SIZE155) return clip155((BOOL (WINAPI *)(void *))f, o);
    memset(&c, 0, sizeof c); memcpy(&c, o, SIZE155);
    ex = (o->Flags & EXPLORER155) != 0;
    c.lStructSize = SIZE155;
    if (ex) c.Flags &= OLDFLAGS155;
    if (c.lpstrInitialDir && c.lpstrInitialDir[0]) c.lpstrInitialDir = rexsh_lfn(c.lpstrInitialDir, dir, MAX_PATH * 2, 0);
    if (c.lpstrFile && c.lpstrFile[0] && (p = rexsh_lfn(c.lpstrFile, file, MAX_PATH * 2, 1)) != c.lpstrFile && (DWORD)lstrlenW(p) < c.nMaxFile) lstrcpyW(c.lpstrFile, p);
    rexsh_trace("file dialog: size, flags", fn, o->lStructSize, o->Flags);
    r = f(&c);
    if (r) {
        WCHAR lg[MAX_PATH * 2]; const WCHAR *q;
        if (!(o->Flags & OFN_NOCHANGEDIR) && c.lpstrFile) {
            /* the folder of the file becomes the current one, also when its
             * path was typed: there NT 3.1's dialog leaves the old one, and
             * IrfanView looked for the next picture in it */
            WCHAR cd[MAX_PATH]; int i, k = 0;
            for (i = 0; c.lpstrFile[i] && c.lpstrFile[i] != ' ' && i < MAX_PATH - 1; i++) { cd[i] = c.lpstrFile[i]; if (cd[i] == '\\') k = i; }
            if (k) { if (k == 2) k = 3; cd[k] = 0; SetCurrentDirectoryW(cd); }
        }
        if (ex && (o->Flags & OFN_ALLOWMULTISELECT)) multi155(&c);
        if (c.lpstrFile && !(ex && (o->Flags & OFN_ALLOWMULTISELECT) && c.nFileOffset && !c.lpstrFile[c.nFileOffset - 1]) &&
            (q = rexsh_lfn_long(c.lpstrFile, lg, MAX_PATH * 2)) != NULL && q != c.lpstrFile && (DWORD)lstrlenW(q) < c.nMaxFile) { lstrcpyW(c.lpstrFile, q); parts155(&c); }
        o->nFileOffset = c.nFileOffset; o->nFileExtension = c.nFileExtension; o->nFilterIndex = c.nFilterIndex;
        o->Flags = (o->Flags & ~(DWORD)(OFN_READONLY | OFN_EXTENSIONDIFFERENT)) | (c.Flags & (OFN_READONLY | OFN_EXTENSIONDIFFERENT));
    }
    return r;
}
REXAPI BOOL WINAPI rex_GetOpenFileNameW(OPENFILENAMEW *o) { return ofw155(o, "GetOpenFileNameW", o, 0); }
REXAPI BOOL WINAPI rex_GetSaveFileNameW(OPENFILENAMEW *o) { return ofw155(o, "GetSaveFileNameW", o, 0); }

static WCHAR *wide155(const char *s, int list)             /* list: a filter, ended by two NULs */
{
    int n = 0; WCHAR *w;
    if (!s) return NULL;
    if (list) { while (s[n] || s[n + 1]) n++; n += 2; } else n = lstrlenA(s) + 1;
    w = (WCHAR *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (SIZE_T)(n + 2) * sizeof(WCHAR));
    if (w) MultiByteToWideChar(CP_ACP, 0, s, n, w, n);
    return w;
}
static void free155(const void *p) { if (p) HeapFree(GetProcessHeap(), 0, (void *)p); }
static BOOL ofa155(OPENFILENAMEA *o, int save)
{
    OPENFILENAMEW c; BOOL r; WCHAR *file, *title = NULL; int n;
    OFA155 f = (OFA155)cdlg155(save ? "GetSaveFileNameA" : "GetOpenFileNameA");
    if (!o || !nt3_155() || o->lStructSize < SIZE155 || !o->lpstrFile || !o->nMaxFile) return f ? clip155((BOOL (WINAPI *)(void *))f, o) : FALSE;
    if (!(o->Flags & EXPLORER155) && (o->Flags & (OFN_ENABLEHOOK | OFN_ENABLETEMPLATE | OFN_ENABLETEMPLATEHANDLE))) return f ? f(o) : FALSE;     /* made for the old dialog, its hook is an ANSI one */
    memset(&c, 0, sizeof c); memcpy(&c, o, SIZE155);
    c.lStructSize = SIZE155;
    file = (WCHAR *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (SIZE_T)(o->nMaxFile + 2) * sizeof(WCHAR));
    if (!file) return FALSE;
    MultiByteToWideChar(CP_ACP, 0, o->lpstrFile, -1, file, (int)o->nMaxFile);
    c.lpstrFile = file; c.lpstrCustomFilter = NULL; c.nMaxCustFilter = 0;
    c.lpstrFilter = wide155(o->lpstrFilter, 1); c.lpstrInitialDir = wide155(o->lpstrInitialDir, 0); c.lpstrTitle = wide155(o->lpstrTitle, 0); c.lpstrDefExt = wide155(o->lpstrDefExt, 0);
    if (o->lpstrFileTitle && o->nMaxFileTitle) { title = (WCHAR *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (SIZE_T)(o->nMaxFileTitle + 2) * sizeof(WCHAR)); c.lpstrFileTitle = title; if (!title) c.nMaxFileTitle = 0; }
    r = ofw155(&c, save ? "GetSaveFileNameW" : "GetOpenFileNameW", o, 1);
    if (r) {
        for (n = 0; file[n] || ((o->Flags & OFN_ALLOWMULTISELECT) && (o->Flags & EXPLORER155) && file[n + 1]); n++) ;
        n += ((o->Flags & OFN_ALLOWMULTISELECT) && (o->Flags & EXPLORER155)) ? 2 : 1;
        if (!WideCharToMultiByte(CP_ACP, 0, file, n, o->lpstrFile, (int)o->nMaxFile, NULL, NULL)) { r = FALSE; o->lpstrFile[0] = 0; }
        if (title) WideCharToMultiByte(CP_ACP, 0, title, -1, o->lpstrFileTitle, (int)o->nMaxFileTitle, NULL, NULL);
        o->nFileOffset = c.nFileOffset; o->nFileExtension = c.nFileExtension; o->nFilterIndex = c.nFilterIndex; o->Flags = c.Flags;
    }
    free155(file); free155(title); free155(c.lpstrFilter); free155(c.lpstrInitialDir); free155(c.lpstrTitle); free155(c.lpstrDefExt);
    return r;
}
REXAPI BOOL WINAPI rex_GetOpenFileNameA(OPENFILENAMEA *o) { return ofa155(o, 0); }
REXAPI BOOL WINAPI rex_GetSaveFileNameA(OPENFILENAMEA *o) { return ofa155(o, 1); }

int rexsh_filedlg_override(const char *name)
{
    if (four155()) return !rexl_ncmp(name, "GetOpenFileNameA") || !rexl_ncmp(name, "GetSaveFileNameA") ||
                          (!(GetVersion() & 0x80000000UL) && (!rexl_ncmp(name, "GetOpenFileNameW") || !rexl_ncmp(name, "GetSaveFileNameW")));      /* (9x: the wide ones are REXUNI's) */
    return nt3_155() && (!rexl_ncmp(name, "CommDlgExtendedError") || !rexl_ncmp(name, "GetOpenFileNameW") || !rexl_ncmp(name, "GetOpenFileNameA") || !rexl_ncmp(name, "GetSaveFileNameW") || !rexl_ncmp(name, "GetSaveFileNameA"));
}
