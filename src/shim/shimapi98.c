/*
 * RetroExtender - REXSHIM: SETUPAPI's INF installation for systems without it.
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
 * Windows NT 3.x has no SETUPAPI.DLL (it came with Windows NT 4.0 / 95 OSR).
 * Driver packages install themselves with
 *     rundll32 setupapi.dll,InstallHinfSection DefaultInstall 128 x.inf
 * (measured: the ImDisk Virtual Disk Driver, through ImDisk Toolkit's
 * config.exe, which also imports SetupPromptReboot).  InstallHinfSection
 * here carries out an INF install section the way SETUPAPI does for the
 * directives such packages use:
 *
 *   CopyFiles / DelFiles      file lists or @file, with [DestinationDirs],
 *                             [SourceDisksFiles(.x86)] subdirectories and
 *                             the directory ids 01, 10, 11, 12, 17, 18, 20,
 *                             24, 16422, 16425, -1
 *   AddReg / DelReg           HKLM / HKCU / HKCR / HKU / HKR rows with the
 *                             FLG_ADDREG_* types and flags
 *   <section>.Services        AddService (service install sections: type,
 *                             start, error control, binary, group,
 *                             dependencies, display name, description,
 *                             AddReg on HKR = the service key) and
 *                             DelService
 *
 * Sections are looked up as <name>.NTx86, <name>.NT, then <name>; strings as
 * %key% from [Strings], %% as %, %<dirid>% as that directory.  Services are
 * made through RetroExtender's CreateServiceW, so a driver is prepared for
 * the system as when a program creates its service itself.  Directives not
 * handled here are written to the REX trace by name.
 */
#include <windows.h>
#include "rex.h"
int rexsh_osf_w(int op, const WCHAR *s, const WCHAR *d, DWORD fl);                  /* shimapi460.c */
#include "shimhost.h"
#include "rexbat.h"
#include "../common/rexlegacy.h"

#define REXAPI

void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
REXAPI SC_HANDLE WINAPI rex_CreateServiceW(SC_HANDLE m, LPCWSTR n, LPCWSTR dn, DWORD acc, DWORD type, DWORD start,
                                           DWORD err, LPCWSTR bin, LPCWSTR grp, LPDWORD tag, LPCWSTR dep,
                                           LPCWSTR user, LPCWSTR pw);          /* shimapi95.c */
REXAPI BOOL WINAPI rex_StartServiceW(SC_HANDLE s, DWORD n, LPCWSTR *a);   /* shimapi95.c */
void rexsh_prepsys_w(const WCHAR *img);                                   /* shimapi95.c */
const WCHAR *rexsh_svcimg_w(const WCHAR *img, WCHAR *nbuf);              /* shimapi95.c */
void rexsh_kimg_w(const WCHAR *img, WCHAR *nb);                            /* shimapi95.c */

/* ---- the INF file in memory ---- */
typedef struct { int sect; WCHAR *key; WCHAR *val; } INF98_LINE;
typedef struct {
    WCHAR *text; INF98_LINE *ln; int nln;
    WCHAR **sect; int nsect;
    WCHAR dir[MAX_PATH];                 /* the INF's own folder (dirid 01) */
    int reboot;
} INF98;

static void *al98(DWORD n) { return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n); }
static void fr98(void *p) { if (p) HeapFree(GetProcessHeap(), 0, p); }
static void tr98(const char *what, const WCHAR *w, DWORD a)
{
    char s[300]; s[0] = 0;
    if (w) WideCharToMultiByte(CP_ACP, 0, w, -1, s, sizeof s - 1, NULL, NULL);
    s[sizeof s - 1] = 0;
    rexsh_trace(what, s, a, 0);
}
static int ws98(WCHAR c) { return c == ' ' || c == '\t'; }
static WCHAR *trim98(WCHAR *s)
{
    int n;
    while (ws98(*s)) s++;
    n = lstrlenW(s);
    while (n > 0 && ws98(s[n - 1])) s[--n] = 0;
    return s;
}
static int ieq98(const WCHAR *a, const WCHAR *b) { return lstrcmpiW(a, b) == 0; }

static int load98(INF98 *f, const WCHAR *path)
{
    HANDLE h; DWORD sz, got = 0, i, n; BYTE *raw; WCHAR *t, *p; int cur = -1, cap = 0, scap = 0;
    h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    sz = GetFileSize(h, NULL);
    raw = (BYTE *)al98(sz + 4);
    if (!raw || !ReadFile(h, raw, sz, &got, NULL)) { CloseHandle(h); fr98(raw); return 0; }
    CloseHandle(h);
    if (got >= 2 && raw[0] == 0xFF && raw[1] == 0xFE) {        /* UTF-16 */
        n = (got - 2) / 2;
        t = (WCHAR *)al98((n + 2) * sizeof(WCHAR));
        if (!t) { fr98(raw); return 0; }
        memcpy(t, raw + 2, n * 2);
    } else {
        DWORD o = (got >= 3 && raw[0] == 0xEF && raw[1] == 0xBB && raw[2] == 0xBF) ? 3 : 0;
        n = got - o;
        t = (WCHAR *)al98((n + 2) * sizeof(WCHAR));
        if (!t) { fr98(raw); return 0; }
        n = (DWORD)MultiByteToWideChar(o ? CP_UTF8 : CP_ACP, 0, (char *)raw + o, (int)n, t, (int)n + 1);
        if (o && !n) n = (DWORD)MultiByteToWideChar(CP_ACP, 0, (char *)raw + o, (int)(got - o), t, (int)(got - o) + 1);
    }
    t[n] = 0;
    fr98(raw);
    f->text = t;
    /* lines: continuation "\" at a line end joins the next line */
    for (p = t; *p; ) {
        WCHAR *ls = p, *e, *s; int q = 0;
        while (*p && *p != '\n') p++;
        if (*p) *p++ = 0;
        e = ls + lstrlenW(ls);
        if (e > ls && e[-1] == '\r') *--e = 0;
        for (s = ls; *s; s++) {                                  /* comments */
            if (*s == '"') q = !q;
            else if (*s == ';' && !q) { *s = 0; break; }
        }
        s = trim98(ls);
        while (lstrlenW(s) > 0 && s[lstrlenW(s) - 1] == '\\' && *p) {  /* continued */
            WCHAR *nx = p, *ne;
            s[lstrlenW(s) - 1] = ' ';
            while (*p && *p != '\n') p++;
            if (*p) *p++ = 0;
            ne = nx + lstrlenW(nx);
            if (ne > nx && ne[-1] == '\r') *--ne = 0;
            /* append in place: move the next line right after this one */
            {
                int l1 = lstrlenW(s); WCHAR *d = s + l1, *c2 = trim98(nx);
                for (i = 0; c2[i]; i++) d[i] = c2[i];
                d[i] = 0;
            }
        }
        if (!*s) continue;
        if (*s == '[') {
            WCHAR *r = s + 1, *c = r;
            while (*c && *c != ']') c++;
            *c = 0;
            if (f->nsect == scap) {
                WCHAR **ns = (WCHAR **)al98((scap = scap ? scap * 2 : 64) * sizeof(WCHAR *));
                if (!ns) return 0;
                if (f->sect) { memcpy(ns, f->sect, f->nsect * sizeof(WCHAR *)); fr98(f->sect); }
                f->sect = ns;
            }
            f->sect[cur = f->nsect++] = trim98(r);
            continue;
        }
        if (cur < 0) continue;
        if (f->nln == cap) {
            INF98_LINE *nl = (INF98_LINE *)al98((cap = cap ? cap * 2 : 256) * sizeof(INF98_LINE));
            if (!nl) return 0;
            if (f->ln) { memcpy(nl, f->ln, f->nln * sizeof(INF98_LINE)); fr98(f->ln); }
            f->ln = nl;
        }
        {
            INF98_LINE *L = &f->ln[f->nln++]; WCHAR *c = s; int qq = 0;
            L->sect = cur; L->key = NULL; L->val = s;
            for (; *c; c++) {
                if (*c == '"') qq = !qq;
                else if (*c == '=' && !qq) { *c = 0; L->key = trim98(s); L->val = trim98(c + 1); break; }
            }
        }
    }
    return 1;
}
static void free98(INF98 *f) { fr98(f->text); fr98(f->ln); fr98(f->sect); }

static int sect98(INF98 *f, const WCHAR *name)
{
    int i;
    for (i = 0; i < f->nsect; i++) if (ieq98(f->sect[i], name)) return i;
    return -1;
}
/* the section NAME as SETUPAPI picks it on x86 NT: NAME.NTx86, NAME.NT, NAME */
static int pick98(INF98 *f, const WCHAR *name, const WCHAR *suffix, WCHAR *out)
{
    static const WCHAR *dec[3] = { L".NTx86", L".NT", L"" };
    int i, k;
    for (i = 0; i < 3; i++) {
        lstrcpyW(out, name); lstrcatW(out, dec[i]); if (suffix) lstrcatW(out, suffix);
        if ((k = sect98(f, out)) >= 0) return k;
    }
    return -1;
}

/* directory of a directory id */
static int dirid98(INF98 *f, long id, WCHAR *out)
{
    WCHAR w[MAX_PATH]; int n;
    GetWindowsDirectoryW(w, MAX_PATH);
    n = lstrlenW(w); if (n && w[n - 1] == '\\') w[n - 1] = 0;
    switch (id) {
    case 1:  lstrcpyW(out, f->dir); return 1;
    case 10: lstrcpyW(out, w); return 1;
    case 11: case 16425: GetSystemDirectoryW(out, MAX_PATH); return 1;
    case 12: GetSystemDirectoryW(out, MAX_PATH); lstrcatW(out, L"\\drivers"); return 1;
    case 17: lstrcpyW(out, w); lstrcatW(out, L"\\inf"); return 1;
    case 18: lstrcpyW(out, w); lstrcatW(out, L"\\help"); return 1;
    case 20: lstrcpyW(out, w); lstrcatW(out, L"\\fonts"); return 1;
    case 24: out[0] = w[0]; out[1] = ':'; out[2] = 0; return 1;
    case 16422: out[0] = w[0]; lstrcpyW(out + 1, L":\\Program Files"); return 1;
    }
    return 0;
}

/* one value with %strings% and %dirid% put in */
static void subst98(INF98 *f, const WCHAR *in, WCHAR *out, int cap)
{
    int o = 0;
    while (*in && o < cap - 1) {
        if (*in == '%') {
            const WCHAR *e = in + 1; WCHAR key[128]; int k = 0;
            if (*e == '%') { out[o++] = '%'; in += 2; continue; }
            while (*e && *e != '%' && k < 127) key[k++] = *e++;
            key[k] = 0;
            if (*e == '%') {
                WCHAR rep[MAX_PATH * 2]; int found = 0, i, s = sect98(f, L"Strings");
                long id;
                rep[0] = 0;
                if (s >= 0)
                    for (i = 0; i < f->nln; i++)
                        if (f->ln[i].sect == s && f->ln[i].key && ieq98(f->ln[i].key, key)) {
                            const WCHAR *v = f->ln[i].val; int r = 0;
                            if (*v == '"') { v++; while (*v && r < MAX_PATH * 2 - 1) { if (*v == '"') { if (v[1] == '"') { rep[r++] = '"'; v += 2; continue; } break; } rep[r++] = *v++; } }
                            else while (*v && r < MAX_PATH * 2 - 1) rep[r++] = *v++;
                            rep[r] = 0; found = 1; break;
                        }
                if (!found) {
                    char a[16]; int j;
                    for (j = 0; j < 15 && key[j]; j++) a[j] = (char)key[j];
                    a[j] = 0;
                    id = strtol(a, NULL, 10);
                    if (key[0] && (key[0] == '-' || (key[0] >= '0' && key[0] <= '9')) && dirid98(f, id, rep)) found = 1;
                }
                if (found) {
                    for (i = 0; rep[i] && o < cap - 1; i++) out[o++] = rep[i];
                    in = e + 1;
                    continue;
                }
            }
        }
        out[o++] = *in++;
    }
    out[o] = 0;
}

/* the comma-separated fields of a value: quotes taken off ("" is one "),
 * then the substitutions; returns the count */
#define F98_MAX 16
#define F98_LEN 1024
static int fields98(INF98 *f, const WCHAR *v, WCHAR fl[F98_MAX][F98_LEN], int *quoted)
{
    int n = 0;
    for (;;) {
        WCHAR raw[F98_LEN]; int r = 0, q = 0, wasq = 0;
        while (ws98(*v)) v++;
        while (*v && (q || *v != ',') && r < F98_LEN - 1) {
            if (*v == '"') {
                if (q && v[1] == '"') { raw[r++] = '"'; v += 2; continue; }
                q = !q; wasq = 1; v++; continue;
            }
            raw[r++] = *v++;
        }
        while (r > 0 && !wasq && ws98(raw[r - 1])) r--;
        raw[r] = 0;
        if (n < F98_MAX) { subst98(f, raw, fl[n], F98_LEN); if (quoted) quoted[n] = wasq; n++; }
        if (*v != ',') break;
        v++;
    }
    return n;
}

/* ---- files ---- */
static void mkdirs98(const WCHAR *d)
{
    WCHAR p[MAX_PATH]; int i;
    lstrcpyW(p, d);
    for (i = 3; p[i]; i++)
        if (p[i] == '\\') { p[i] = 0; CreateDirectoryW(p, NULL); p[i] = '\\'; }
    CreateDirectoryW(p, NULL);
}
static int destdir98(INF98 *f, const WCHAR *list, WCHAR *out)
{
    int s = sect98(f, L"DestinationDirs"), i;
    static WCHAR fl[F98_MAX][F98_LEN];
    if (s < 0) return 0;
    for (i = 0; i < f->nln; i++)
        if (f->ln[i].sect == s && f->ln[i].key && (ieq98(f->ln[i].key, list))) goto have;
    for (i = 0; i < f->nln; i++)
        if (f->ln[i].sect == s && f->ln[i].key && ieq98(f->ln[i].key, L"DefaultDestDir")) goto have;
    /* SETUPAPI's default: the system folder */
    return dirid98(f, 11, out);
have:
    {
        int n = fields98(f, f->ln[i].val, fl, NULL); char a[16]; int j;
        for (j = 0; j < 15 && fl[0][j]; j++) a[j] = (char)fl[0][j];
        a[j] = 0;
        if (!n) return 0;
        if (!dirid98(f, strtol(a, NULL, 10), out)) {
            if (strtol(a, NULL, 10) == -1 && n > 1) { lstrcpyW(out, fl[1]); return 1; }
            tr98("INF: directory id not known here", fl[0], 0);
            return 0;
        }
        if (n > 1 && fl[1][0]) { lstrcatW(out, L"\\"); lstrcatW(out, fl[1]); }
        return 1;
    }
}
static void srcsub98(INF98 *f, const WCHAR *file, WCHAR *sub)
{
    static const WCHAR *names[2] = { L"SourceDisksFiles.x86", L"SourceDisksFiles" };
    static WCHAR fl[F98_MAX][F98_LEN];
    int k, s, i;
    sub[0] = 0;
    for (k = 0; k < 2; k++) {
        if ((s = sect98(f, names[k])) < 0) continue;
        for (i = 0; i < f->nln; i++)
            if (f->ln[i].sect == s && f->ln[i].key && ieq98(f->ln[i].key, file)) {
                int n = fields98(f, f->ln[i].val, fl, NULL);
                if (n > 1) lstrcpyW(sub, fl[1]);
                return;
            }
    }
}
/* a program file the INF put into the Windows folder: RetroExtender
 * prepares a copy of it in its SHADOW folder (REXLDR /SHADOW), which REXCORE
 * loads and starts in its place - the Windows folder is never changed.
 * OUT gets the copy's path; 0 when there is none. */
static int ispe98(const WCHAR *f)
{
    int n = lstrlenW(f);
    if (n < 4) return 0;
    f += n - 4;
    return ieq98(f, L".exe") || ieq98(f, L".dll") || ieq98(f, L".cpl") || ieq98(f, L".ocx") || ieq98(f, L".scr");
}
static int shadow98(const WCHAR *file, WCHAR *out)
{
    char ldr[MAX_PATH], fa[MAX_PATH], cmd[MAX_PATH * 2 + 16], win[MAX_PATH]; STARTUPINFOA si; PROCESS_INFORMATION pi;
    DWORD code = 1; int n;
    if (!ispe98(file) || !GetEnvironmentVariableA("REX_LDR", ldr, MAX_PATH)) return 0;
    WideCharToMultiByte(CP_ACP, 0, file, -1, fa, MAX_PATH, NULL, NULL);
    n = (int)GetWindowsDirectoryA(win, MAX_PATH);
    if (n <= 0 || lstrlenA(fa) <= n) return 0;
    {   /* (no CompareStringA on NT 3.1) */
        char c = fa[n]; int same;
        fa[n] = 0; same = !lstrcmpiA(fa, win); fa[n] = c;
        if (!same || (c != '\\' && win[n - 1] != '\\')) return 0;
    }
    wsprintfA(cmd, "\"%s\" /SHADOW \"%s\"", ldr, fa);
    memset(&si, 0, sizeof si); si.cb = sizeof si;
    if (!CreateProcessA(ldr, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) return 0;
    WaitForSingleObject(pi.hProcess, INFINITE);         /* (as long as it takes, see rexcore.c run_ldr) */
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    tr98("INF: prepared copy in RetroExtender's SHADOW folder", file, code);
    if (code) return 0;
    {
        char *q = ldr + lstrlenA(ldr), *b = fa + lstrlenA(fa);
        while (q > ldr && q[-1] != '\\') q--;
        while (b > fa && b[-1] != '\\') b--;
        *q = 0;
        wsprintfA(cmd, "%sSHADOW\\%s", ldr, b);
        MultiByteToWideChar(CP_ACP, 0, cmd, -1, out, MAX_PATH);
    }
    return 1;
}
static void copyone98(INF98 *f, const WCHAR *dd, const WCHAR *dst, const WCHAR *src, DWORD flags)
{
    WCHAR from[MAX_PATH * 2], to[MAX_PATH * 2], sub[MAX_PATH];
    srcsub98(f, src, sub);
    lstrcpyW(from, f->dir);
    if (sub[0]) { lstrcatW(from, L"\\"); lstrcatW(from, sub); }
    lstrcatW(from, L"\\"); lstrcatW(from, src);
    lstrcpyW(to, dd); lstrcatW(to, L"\\"); lstrcatW(to, dst);
    if (GetFileAttributesW(from) == 0xFFFFFFFFUL) { tr98("INF: source file missing", from, GetLastError()); return; }
    if ((flags & 0x10) && GetFileAttributesW(to) != 0xFFFFFFFFUL) return;     /* COPYFLG_NO_OVERWRITE */
    if (rexsh_osf_w(1, from, to, 0) > 0) { tr98("INF: Windows' own file stays", to, 0); return; }
    SetFileAttributesW(to, FILE_ATTRIBUTE_NORMAL);
    if (CopyFileW(from, to, FALSE)) { WCHAR sh[MAX_PATH]; tr98("INF: copied", to, 0); shadow98(to, sh); return; }
    {   /* in use: put it in place when Windows starts again */
        WCHAR tmp[MAX_PATH * 2]; DWORD e = GetLastError();
        lstrcpyW(tmp, to); lstrcatW(tmp, L".rexnew");
        if (CopyFileW(from, tmp, FALSE) && MoveFileExW(tmp, to, MOVEFILE_DELAY_UNTIL_REBOOT | MOVEFILE_REPLACE_EXISTING)) {
            f->reboot = 1; tr98("INF: in use, replaced at the next start", to, e);
        } else tr98("INF: copy failed", to, e);
    }
}
static void files98(INF98 *f, const WCHAR *lists, int del)
{
    static WCHAR fl[F98_MAX][F98_LEN], one[F98_MAX][F98_LEN];
    int n = fields98(f, lists, fl, NULL), i, j;
    for (i = 0; i < n; i++) {
        WCHAR dd[MAX_PATH * 2];
        if (!fl[i][0]) continue;
        if (fl[i][0] == '@') {                                  /* a single file to the default folder */
            if (!destdir98(f, L"DefaultDestDir", dd)) continue;
            mkdirs98(dd);
            if (del) { WCHAR t[MAX_PATH * 2]; lstrcpyW(t, dd); lstrcatW(t, L"\\"); lstrcatW(t, fl[i] + 1); if (!rexsh_osf_w(3, t, NULL, 0)) DeleteFileW(t); }
            else copyone98(f, dd, fl[i] + 1, fl[i] + 1, 0);
            continue;
        }
        {
            int s = sect98(f, fl[i]);
            if (s < 0) { tr98("INF: file list section missing", fl[i], 0); continue; }
            if (!destdir98(f, fl[i], dd)) continue;
            if (!del) mkdirs98(dd);
            for (j = 0; j < f->nln; j++) {
                INF98_LINE *L = &f->ln[j]; int m; WCHAR raw[F98_LEN];
                if (L->sect != s) continue;
                if (L->key) { lstrcpyW(raw, L->key); lstrcatW(raw, L"="); lstrcatW(raw, L->val); }
                else lstrcpyW(raw, L->val);
                m = fields98(f, L->val, one, NULL);
                if (!m || !one[0][0]) continue;
                if (del) {
                    WCHAR t[MAX_PATH * 2];
                    lstrcpyW(t, dd); lstrcatW(t, L"\\"); lstrcatW(t, one[0]);
                    SetFileAttributesW(t, FILE_ATTRIBUTE_NORMAL);
                    if (!rexsh_osf_w(3, t, NULL, 0) && !DeleteFileW(t) && GetFileAttributesW(t) != 0xFFFFFFFFUL) {
                        MoveFileExW(t, NULL, MOVEFILE_DELAY_UNTIL_REBOOT); f->reboot = 1;
                    }
                } else {
                    DWORD fg = 0;
                    if (m > 3 && one[3][0]) { char a[16]; int k; for (k = 0; k < 15 && one[3][k]; k++) a[k] = (char)one[3][k]; a[k] = 0; fg = (DWORD)strtoul(a, NULL, 0); }
                    copyone98(f, dd, one[0], (m > 1 && one[1][0]) ? one[1] : one[0], fg);
                }
            }
        }
    }
}

/* ---- registry ---- */
static HKEY root98(const WCHAR *r, HKEY hkr)
{
    if (ieq98(r, L"HKLM") || ieq98(r, L"HKEY_LOCAL_MACHINE")) return HKEY_LOCAL_MACHINE;
    if (ieq98(r, L"HKCU") || ieq98(r, L"HKEY_CURRENT_USER")) return HKEY_CURRENT_USER;
    if (ieq98(r, L"HKCR") || ieq98(r, L"HKEY_CLASSES_ROOT")) return HKEY_CLASSES_ROOT;
    if (ieq98(r, L"HKU") || ieq98(r, L"HKEY_USERS")) return HKEY_USERS;
    if (ieq98(r, L"HKR")) return hkr;
    return NULL;
}
static void delkey98(HKEY root, const WCHAR *sub)
{
    HKEY h; WCHAR name[256]; DWORD n;
    if (RegOpenKeyExW(root, sub, 0, KEY_ALL_ACCESS, &h) != ERROR_SUCCESS) return;
    for (;;) {
        n = 256;
        if (RegEnumKeyExW(h, 0, name, &n, NULL, NULL, NULL, NULL) != ERROR_SUCCESS) break;
        delkey98(h, name);
    }
    RegCloseKey(h);
    RegDeleteKeyW(root, sub);
}
static DWORD num98(const WCHAR *w)
{
    char a[40]; int i;
    for (i = 0; i < 39 && w[i]; i++) a[i] = (char)w[i];
    a[i] = 0;
    return (DWORD)strtoul(a, NULL, 0);
}
/* "How it is removed" as a script for CMD.EXE (ImDisk: cmd.exe /c "...\\uninstall_imdisk.cmd").  Control Panel starts that by itself,
 * and what the system's CMD.EXE does not know of it (rexbat.h) is not done: the entry names REXLDR and the script then.
 * 1: OUT (F98_LEN * 2) has the new line. */
static int uninst98(const WCHAR *line, WCHAR *out)
{
    WCHAR x[F98_LEN * 2], *p, *q, *e; char f[MAX_PATH], ldr[MAX_PATH]; DWORD v = GetVersion(); int n = 0;
    if (!(v & 0x80000000UL) && LOBYTE(LOWORD(v)) >= 5) return 0;
    if (!GetEnvironmentVariableA("REX_LDR", ldr, MAX_PATH) || !ExpandEnvironmentStringsW(line, x, F98_LEN * 2)) return 0;
    for (p = x; *p == ' '; p++) ;
    if (*p == '"') { q = ++p; while (*p && *p != '"') p++; e = p; if (*p) p++; } else { q = p; while (*p && *p != ' ') p++; e = p; }
    if (e - q >= 7 && (CharLowerBuffW(e - 7, 7), !memcmp(e - 7, L"cmd.exe", 14))) ; else if (e - q == 3 && (CharLowerBuffW(q, 3), !memcmp(q, L"cmd", 6))) ; else return 0;
    while (*p == ' ') p++;
    if (p[0] != '/' || (p[1] | 32) != 'c') return 0;
    for (p += 2; *p == ' '; p++) ;
    if (*p == '"' && p[1] == '"') p++;
    if (*p == '"') { q = ++p; while (*p && *p != '"') p++; e = p; if (*p) p++; } else { q = p; while (*p && *p != ' ') p++; e = p; }
    n = (int)(e - q); if (n < 5 || n >= MAX_PATH) return 0;
    n = WideCharToMultiByte(CP_ACP, 0, q, n, f, MAX_PATH - 1, NULL, NULL); if (n < 5) return 0;
    f[n] = 0;
    if ((lstrcmpiA(f + n - 4, ".cmd") && lstrcmpiA(f + n - 4, ".bat")) || GetFileAttributesA(f) == 0xFFFFFFFFUL) return 0;
    if (!(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 4 && !bat_newer(f)) return 0;
    if (lstrlenA(ldr) + n + lstrlenW(p) + 8 > F98_LEN * 2) return 0;
    *e = 0; out[0] = '"'; n = 1 + MultiByteToWideChar(CP_ACP, 0, ldr, -1, out + 1, MAX_PATH) - 1; lstrcpyW(out + n, L"\" \""); lstrcatW(out, q); lstrcatW(out, L"\""); lstrcatW(out, p);
    return 1;
}
/* after an INF installation, the system's or this one's */
static void uninst_all98(void)
{
    static WCHAR v[F98_LEN * 2], nv[F98_LEN * 2]; HKEY r, k; WCHAR n[256]; DWORD i, c, ty; LONG e;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall", 0, KEY_READ, &r) != ERROR_SUCCESS) return;
    for (i = 0; c = 256, (e = RegEnumKeyExW(r, i, n, &c, NULL, NULL, NULL, NULL)) == ERROR_SUCCESS || e == ERROR_MORE_DATA; i++) {
        if (e || RegOpenKeyExW(r, n, 0, KEY_READ | KEY_WRITE, &k) != ERROR_SUCCESS) continue;
        c = sizeof v - 2; ty = 0;
        if (RegQueryValueExW(k, L"UninstallString", NULL, &ty, (BYTE *)v, &c) == ERROR_SUCCESS && (ty == REG_SZ || ty == REG_EXPAND_SZ)) {
            v[c / 2] = 0;
            if (uninst98(v, nv)) { RegSetValueExW(k, L"UninstallString", 0, REG_SZ, (const BYTE *)nv, (DWORD)(lstrlenW(nv) + 1) * 2); tr98("INF: the uninstall script goes through REXLDR", nv, 0); }
        }
        RegCloseKey(k);
    }
    RegCloseKey(r);
}
static void addreg98(INF98 *f, int s, HKEY hkr)
{
    static WCHAR fl[F98_MAX][F98_LEN];
    int i;
    for (i = 0; i < f->nln; i++) {
        INF98_LINE *L = &f->ln[i]; int n; HKEY root, h; DWORD flags = 0, disp; WCHAR line[F98_LEN * 2];
        if (L->sect != s) continue;
        if (L->key) { lstrcpyW(line, L->key); lstrcatW(line, L"="); lstrcatW(line, L->val); }
        else lstrcpyW(line, L->val);
        n = fields98(f, line, fl, NULL);
        if (n < 2 || !(root = root98(fl[0], hkr))) { tr98("INF: registry row not understood", line, 0); continue; }
        if (n > 3 && fl[3][0]) flags = num98(fl[3]);
        if (RegCreateKeyExW(root, fl[1], 0, NULL, 0, KEY_ALL_ACCESS, NULL, &h, &disp) != ERROR_SUCCESS) {
            tr98("INF: registry key not made", fl[1], GetLastError()); continue;
        }
        if (flags & 0x4) { if (n > 2) RegDeleteValueW(h, fl[2]); RegCloseKey(h); continue; }   /* DELVAL */
        if ((flags & 0x10) || n < 3) { RegCloseKey(h); continue; }                             /* KEYONLY */
        {
            const WCHAR *vn = fl[2][0] ? fl[2] : NULL; DWORD old = 0, ot;
            int exists = RegQueryValueExW(h, vn, NULL, &ot, NULL, &old) == ERROR_SUCCESS;
            if ((flags & 0x2) && exists) { RegCloseKey(h); continue; }                        /* NOCLOBBER */
            if ((flags & 0x20) && !exists) { RegCloseKey(h); continue; }                      /* OVERWRITEONLY */
            if ((flags & 0xFFFF0001UL) == 0x00010001UL) {                                    /* DWORD */
                DWORD d = n > 4 ? num98(fl[4]) : 0;
                RegSetValueExW(h, vn, 0, REG_DWORD, (BYTE *)&d, 4);
            } else if ((flags & 0xFFFF0001UL) == 0x00010000UL) {                             /* MULTI_SZ */
                WCHAR ms[F98_LEN * 2]; int o = 0, k;
                for (k = 4; k < n; k++) { lstrcpyW(ms + o, fl[k]); o += lstrlenW(fl[k]) + 1; }
                ms[o++] = 0; if (o == 1) ms[o++] = 0;
                RegSetValueExW(h, vn, 0, REG_MULTI_SZ, (BYTE *)ms, (DWORD)o * 2);
            } else if ((flags & 0x1) && !(flags & 0xFFFF0000UL)) {                          /* BINARY */
                BYTE b[F98_MAX]; int k, c = 0;
                for (k = 4; k < n && c < F98_MAX; k++) {
                    char a[8]; int j;
                    for (j = 0; j < 7 && fl[k][j]; j++) a[j] = (char)fl[k][j];
                    a[j] = 0;
                    b[c++] = (BYTE)strtoul(a, NULL, 16);
                }
                RegSetValueExW(h, vn, 0, REG_BINARY, b, (DWORD)c);
            } else if ((flags & 0xFFFF0001UL) == 0x00020001UL) {                             /* NONE */
                RegSetValueExW(h, vn, 0, REG_NONE, NULL, 0);
            } else {
                DWORD type = (flags & 0x00020000UL) ? REG_EXPAND_SZ : REG_SZ;
                const WCHAR *d = n > 4 ? fl[4] : L"";
                RegSetValueExW(h, vn, 0, type, (const BYTE *)d, (DWORD)(lstrlenW(d) + 1) * 2);
            }
        }
        RegCloseKey(h);
    }
}
static void delreg98(INF98 *f, int s, HKEY hkr)
{
    static WCHAR fl[F98_MAX][F98_LEN];
    int i;
    for (i = 0; i < f->nln; i++) {
        INF98_LINE *L = &f->ln[i]; int n; HKEY root; WCHAR line[F98_LEN * 2];
        if (L->sect != s) continue;
        if (L->key) { lstrcpyW(line, L->key); lstrcatW(line, L"="); lstrcatW(line, L->val); }
        else lstrcpyW(line, L->val);
        n = fields98(f, line, fl, NULL);
        if (n < 2 || !(root = root98(fl[0], hkr))) continue;
        if (n > 2 && fl[2][0]) {
            HKEY h;
            if (RegOpenKeyExW(root, fl[1], 0, KEY_SET_VALUE, &h) == ERROR_SUCCESS) { RegDeleteValueW(h, fl[2]); RegCloseKey(h); }
        } else delkey98(root, fl[1]);
    }
}
static void regs98(INF98 *f, const WCHAR *lists, HKEY hkr, int del)
{
    static WCHAR fl[F98_MAX][F98_LEN];
    int n = fields98(f, lists, fl, NULL), i, s;
    for (i = 0; i < n; i++) {
        if (!fl[i][0]) continue;
        if ((s = sect98(f, fl[i])) < 0) { tr98("INF: registry section missing", fl[i], 0); continue; }
        if (del) delreg98(f, s, hkr); else addreg98(f, s, hkr);
    }
}

/* ---- services ---- */
static const WCHAR *sval98(INF98 *f, int s, const WCHAR *key, WCHAR *out)
{
    static WCHAR fl[F98_MAX][F98_LEN];
    int i;
    for (i = 0; i < f->nln; i++)
        if (f->ln[i].sect == s && f->ln[i].key && ieq98(f->ln[i].key, key)) {
            fields98(f, f->ln[i].val, fl, NULL);
            lstrcpyW(out, fl[0]);
            return out;
        }
    return NULL;
}
static void addservice98(INF98 *f, const WCHAR *name, DWORD flags, const WCHAR *inst)
{
    int s = sect98(f, inst);
    WCHAR dn[256], desc[512], bin[MAX_PATH * 2], grp[256], dep[512], v[64], sub[300];
    DWORD type, start, err; SC_HANDLE m, h; HKEY k;
    if (s < 0) { tr98("INF: service install section missing", inst, 0); return; }
    type = sval98(f, s, L"ServiceType", v) ? num98(v) : SERVICE_KERNEL_DRIVER;
    start = sval98(f, s, L"StartType", v) ? num98(v) : SERVICE_DEMAND_START;
    err = sval98(f, s, L"ErrorControl", v) ? num98(v) : SERVICE_ERROR_NORMAL;
    if (!sval98(f, s, L"ServiceBinary", bin)) { tr98("INF: service without ServiceBinary", name, 0); return; }
    if (!(type & 0x0B)) {                                          /* a service program, not a driver */
        WCHAR sh[MAX_PATH];
        if (shadow98(bin, sh)) lstrcpyW(bin, sh);
    }
    if (!sval98(f, s, L"DisplayName", dn)) lstrcpyW(dn, name);
    if (!sval98(f, s, L"LoadOrderGroup", grp)) grp[0] = 0;
    dep[0] = dep[1] = 0;
    if (sval98(f, s, L"Dependencies", v)) { lstrcpyW(dep, v); dep[lstrlenW(dep) + 1] = 0; }
    m = OpenSCManagerW(NULL, NULL, SC_MANAGER_ALL_ACCESS);
    if (!m) { tr98("INF: service controller refused", name, GetLastError()); return; }
    h = OpenServiceW(m, name, SERVICE_ALL_ACCESS);
    if (h && LOBYTE(LOWORD(GetVersion())) < 4) {
        /* NT 3.x: ChangeServiceConfigW stopped the service controller (measured
         * on NT 3.1: the call hung, SCREG.EXE then failed writing address 0,
         * every later service call RPC_S_CALL_FAILED).  The service's key is
         * written instead - the controller reads it when Windows starts - and
         * a driver's image is prepared as for a new service. */
        HKEY k2; WCHAR kp[300], nb[MAX_PATH * 2]; const WCHAR *img;
        rexsh_prepsys_w(bin);
        img = rexsh_svcimg_w(bin, nb);
        if (type & 0x0B) {
            /* a driver: the kernel reads this path itself when the service
             * controller starts it (at boot too) and takes no "C:\\..." path
             * (measured on NT 3.1: ERROR_INVALID_NAME, ImDisk's driver never
             * started); "\\SystemRoot\\..." it opens */
            static WCHAR kb[MAX_PATH * 2];
            rexsh_kimg_w(bin, kb);
            if (kb[0]) img = kb;
        }
        lstrcpyW(kp, L"SYSTEM\\CurrentControlSet\\Services\\"); lstrcatW(kp, name);
        if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, kp, 0, KEY_ALL_ACCESS, &k2) == ERROR_SUCCESS) {
            RegSetValueExW(k2, L"Type", 0, REG_DWORD, (BYTE *)&type, 4);
            RegSetValueExW(k2, L"Start", 0, REG_DWORD, (BYTE *)&start, 4);
            RegSetValueExW(k2, L"ErrorControl", 0, REG_DWORD, (BYTE *)&err, 4);
            RegSetValueExW(k2, L"ImagePath", 0, REG_EXPAND_SZ, (const BYTE *)img, (DWORD)(lstrlenW(img) + 1) * 2);
            if (grp[0]) RegSetValueExW(k2, L"Group", 0, REG_SZ, (const BYTE *)grp, (DWORD)(lstrlenW(grp) + 1) * 2);
            if (dep[0]) RegSetValueExW(k2, L"DependOnService", 0, REG_MULTI_SZ, (const BYTE *)dep, (DWORD)(lstrlenW(dep) + 2) * 2);
            RegSetValueExW(k2, L"DisplayName", 0, REG_SZ, (const BYTE *)dn, (DWORD)(lstrlenW(dn) + 1) * 2);
            RegCloseKey(k2);
            tr98("INF: service key updated", name, 0);
        }
    } else if (h) {
        if (!ChangeServiceConfigW(h, type, start, err, bin, grp[0] ? grp : NULL, NULL, dep[0] ? dep : NULL, NULL, NULL, dn))
            tr98("INF: service not changed", name, GetLastError());
    } else {
        h = rex_CreateServiceW(m, name, dn, SERVICE_ALL_ACCESS, type, start, err, bin, grp[0] ? grp : NULL, NULL,
                               dep[0] ? dep : NULL, NULL, NULL);
        tr98(h ? "INF: service made" : "INF: service not made", name, h ? 0 : GetLastError());
    }
    lstrcpyW(sub, L"SYSTEM\\CurrentControlSet\\Services\\"); lstrcatW(sub, name);
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, sub, 0, KEY_ALL_ACCESS, &k) == ERROR_SUCCESS) {
        if (sval98(f, s, L"Description", desc))                 /* ChangeServiceConfig2 is Windows 2000's */
            RegSetValueExW(k, L"Description", 0, REG_SZ, (const BYTE *)desc, (DWORD)(lstrlenW(desc) + 1) * 2);
        {
            int i;
            for (i = 0; i < f->nln; i++)
                if (f->ln[i].sect == s && f->ln[i].key && ieq98(f->ln[i].key, L"AddReg")) regs98(f, f->ln[i].val, k, 0);
        }
        RegCloseKey(k);
    }
    if (h && (flags & 0x800)) {                                   /* SPSVCINST_STARTSERVICE */
        if (!rex_StartServiceW(h, 0, NULL) && GetLastError() != ERROR_SERVICE_ALREADY_RUNNING)
            tr98("INF: service did not start", name, GetLastError());
    }
    if (h) CloseServiceHandle(h);
    CloseServiceHandle(m);
}
static void delservice98(const WCHAR *name)
{
    SC_HANDLE m = OpenSCManagerW(NULL, NULL, SC_MANAGER_ALL_ACCESS), h; SERVICE_STATUS st;
    if (!m) return;
    if ((h = OpenServiceW(m, name, SERVICE_ALL_ACCESS)) != NULL) {
        ControlService(h, SERVICE_CONTROL_STOP, &st);
        if (!DeleteService(h)) tr98("INF: service not deleted", name, GetLastError());
        CloseServiceHandle(h);
    }
    CloseServiceHandle(m);
}
static void services98(INF98 *f, int s)
{
    static WCHAR fl[F98_MAX][F98_LEN];
    int i, n;
    for (i = 0; i < f->nln; i++) {
        INF98_LINE *L = &f->ln[i];
        if (L->sect != s || !L->key) continue;
        n = fields98(f, L->val, fl, NULL);
        if (ieq98(L->key, L"AddService") && n >= 3) {
            WCHAR nm[256], in[256]; DWORD fg = fl[1][0] ? num98(fl[1]) : 0;
            lstrcpyW(nm, fl[0]); lstrcpyW(in, fl[2]);
            addservice98(f, nm, fg, in);
        } else if (ieq98(L->key, L"DelService") && n >= 1) {
            WCHAR nm[256]; lstrcpyW(nm, fl[0]); delservice98(nm);
        } else tr98("INF: service directive not handled", L->key, 0);
    }
}

/* the install section: files first, then registry, then services */
static void install98(INF98 *f, const WCHAR *name)
{
    WCHAR real[300], svc[300]; int s = pick98(f, name, NULL, real), i, pass;
    if (s < 0) { tr98("INF: install section missing", name, 0); return; }
    tr98("INF: install section", real, 0);
    for (pass = 0; pass < 2; pass++)
        for (i = 0; i < f->nln; i++) {
            INF98_LINE *L = &f->ln[i];
            if (L->sect != s || !L->key) continue;
            if (pass == 0) {
                if (ieq98(L->key, L"CopyFiles")) files98(f, L->val, 0);
                else if (ieq98(L->key, L"DelFiles")) files98(f, L->val, 1);
            } else {
                if (ieq98(L->key, L"AddReg")) regs98(f, L->val, NULL, 0);
                else if (ieq98(L->key, L"DelReg")) regs98(f, L->val, NULL, 1);
                else if (!ieq98(L->key, L"CopyFiles") && !ieq98(L->key, L"DelFiles"))
                    tr98("INF: directive not handled", L->key, 0);
            }
        }
    /* services of the section as picked (NAME.NTx86.Services, ...) */
    lstrcpyW(svc, real); lstrcatW(svc, L".Services");
    if ((s = sect98(f, svc)) >= 0) services98(f, s);
}

static BOOL WINAPI shutpriv98(void)
{
    HANDLE t; TOKEN_PRIVILEGES tp;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &t)) return FALSE;
    LookupPrivilegeValueA(NULL, "SeShutdownPrivilege", &tp.Privileges[0].Luid);
    tp.PrivilegeCount = 1; tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
    AdjustTokenPrivileges(t, FALSE, &tp, 0, NULL, NULL);
    CloseHandle(t);
    return TRUE;
}

/* SetupPromptReboot(file queue, owner, scan only): with no queue the user is
 * asked - SPFILEQ_REBOOT_IN_PROGRESS (4) when Windows restarts, 0 if not */
REXAPI INT WINAPI rex_SetupPromptReboot(PVOID queue, HWND owner, BOOL scanonly)
{
    (void)queue;
    if (scanonly) return 0;
    if (MessageBoxA(owner, "The new settings take effect when Windows is restarted.\n\nRestart Windows now?",
                    "System Settings Change", MB_YESNO | MB_ICONQUESTION) != IDYES) return 0;
    shutpriv98();
    return ExitWindowsEx(EWX_REBOOT, 0) ? 4 : -1;
}

/* a program made for something newer than this Windows? */
static int young98(const WCHAR *f)
{
    BYTE b[1024]; DWORD n = 0, pe; int r = 0; HANDLE h = CreateFileW(f, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    if (ReadFile(h, b, sizeof b, &n, NULL) && n > 0x40 && b[0] == 'M' && b[1] == 'Z' && (pe = *(DWORD *)(b + 0x3C)) < n && pe + sizeof(IMAGE_NT_HEADERS) <= n && *(DWORD *)(b + pe) == IMAGE_NT_SIGNATURE)
        r = rexl_young_image((const IMAGE_NT_HEADERS *)(b + pe));
    CloseHandle(h);
    return r;
}
/* "Section Mode Path" and the INF's folder */
static void args98(LPCWSTR cmd, WCHAR *sec, WCHAR *path, DWORD *mode, INF98 *f)
{
    int i = 0, o = 0;
    *mode = 0;
    while (ws98(*cmd)) cmd++;
    while (cmd[i] && !ws98(cmd[i]) && o < 255) sec[o++] = cmd[i++];
    sec[o] = 0;
    while (ws98(cmd[i])) i++;
    while (cmd[i] >= '0' && cmd[i] <= '9') *mode = *mode * 10 + (cmd[i++] - '0');
    while (ws98(cmd[i])) i++;
    o = 0;
    while (cmd[i] && o < MAX_PATH * 2 - 1) { if (cmd[i] != '"') path[o++] = cmd[i]; i++; }
    while (o > 0 && ws98(path[o - 1])) o--;
    path[o] = 0;
    memset(f, 0, sizeof *f);
    {
        WCHAR full[MAX_PATH * 2], *fp = NULL; int n;
        if (GetFullPathNameW(path, MAX_PATH * 2, full, &fp)) lstrcpyW(path, full);
        lstrcpyW(f->dir, path);
        n = lstrlenW(f->dir);
        while (n > 0 && f->dir[n - 1] != '\\') n--;
        if (n > 0) f->dir[n - 1] = 0;
    }
}
/* Where Windows has an INF installation of its own (NT 4.0 and later; REXRUND
 * runs it): the files are the ones of the package, for a later Windows, and
 * nobody prepared the driver.  Measured on NT 4.0 with ImDisk's own set-up:
 * "drivers or services could not start".  After the system's work the images
 * of the services it made are made ready. */
REXAPI void WINAPI rex_RexInfReady(LPCWSTR cmd)
{
    static WCHAR fl[F98_MAX][F98_LEN]; WCHAR sec[256], path[MAX_PATH * 2], real[300], bin[MAX_PATH * 2], v[64], in[256], nm[256], sh[MAX_PATH]; DWORD mode, type; INF98 f; int s, i, b;
    if (!cmd || (GetVersion() & 0x80000000UL)) return;
    args98(cmd, sec, path, &mode, &f);
    if (!load98(&f, path)) return;
    if (pick98(&f, sec, NULL, real) >= 0) {
        lstrcatW(real, L".Services");
        for (s = sect98(&f, real), i = 0; s >= 0 && i < f.nln; i++) {
            if (f.ln[i].sect != s || !f.ln[i].key || !ieq98(f.ln[i].key, L"AddService") || fields98(&f, f.ln[i].val, fl, NULL) < 3) continue;
            lstrcpyW(nm, fl[0]); lstrcpyW(in, fl[2]);
            if ((b = sect98(&f, in)) < 0 || !sval98(&f, b, L"ServiceBinary", bin)) continue;
            type = sval98(&f, b, L"ServiceType", v) ? num98(v) : SERVICE_KERNEL_DRIVER;
            if (type & 0x0B) { tr98("INF: driver made ready", bin, 0); rexsh_prepsys_w(bin); }
            else if (young98(bin) && shadow98(bin, sh)) {
                HKEY k; WCHAR kp[300]; wsprintfW(kp, L"SYSTEM\\CurrentControlSet\\Services\\%s", nm);
                if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, kp, 0, KEY_SET_VALUE, &k) == ERROR_SUCCESS) {
                    RegSetValueExW(k, L"ImagePath", 0, REG_EXPAND_SZ, (const BYTE *)sh, (DWORD)(lstrlenW(sh) + 1) * 2); RegCloseKey(k); tr98("INF: service program made ready", sh, 0);
                }
            }
        }
    }
    free98(&f);
    uninst_all98();
}

/* InstallHinfSection(hwnd, hinst, "Section Mode Path", show).  Mode: 128 -
 * the INF's folder is the source; +4 asks about a restart when one is due
 * (+2 always). */
REXAPI void WINAPI rex_InstallHinfSectionW(HWND w, HINSTANCE hi, LPCWSTR cmd, INT show)
{
    WCHAR sec[256], path[MAX_PATH * 2]; DWORD mode; INF98 f;
    (void)hi; (void)show;
    if (!cmd) return;
    args98(cmd, sec, path, &mode, &f);
    tr98("INF: InstallHinfSection", path, mode);
    if (!load98(&f, path)) {
        tr98("INF: file not read", path, GetLastError());
        MessageBoxW(w, path, L"Installation failed: the INF file could not be read", MB_OK | MB_ICONSTOP);
        return;
    }
    install98(&f, sec);
    uninst_all98();
    if (((mode & 7) == 2) || ((mode & 4) && f.reboot)) rex_SetupPromptReboot(NULL, w, FALSE);
    free98(&f);
}
REXAPI void WINAPI rex_InstallHinfSectionA(HWND w, HINSTANCE hi, LPCSTR cmd, INT show)
{
    WCHAR c[1024];
    if (!cmd) return;
    MultiByteToWideChar(CP_ACP, 0, cmd, -1, c, 1024);
    c[1023] = 0;
    rex_InstallHinfSectionW(w, hi, c, show);
}
