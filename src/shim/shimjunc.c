/*
 * shimjunc.c - RetroExtender shim: junctions where the file system has none
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Copyright (C) 2026 Retro Driver Consortium; initial development by ages2001
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License version 2 as published
 * by the Free Software Foundation.
 *
 * A folder that is another one's second name (a mount point reparse point)
 * came with Windows 2000's NTFS.  Java 8's set-up makes two of them
 * ("Java\latest\jre-1.8", "Common Files\Oracle\Java\java8path") and takes the
 * whole installation back when it cannot: "cannot set reparse point".
 *
 * On Windows NT 3.x, whose path names all go through REXSHIM (shimapi26.c), and
 * on NT 4.0 (the functions named in rexfix.h do there),
 * FSCTL_SET_REPARSE_POINT for an empty folder is kept in the registry:
 *
 *     HKLM\Software\RetroExtender\Links   "C:\dir\link" = "C:\dir\target"
 *
 * and a path below such a folder is one below its target, in every program
 * RetroExtender runs.  The folder itself stays what it is for the calls that
 * are about the link (attributes: a reparse point, RemoveDirectory: the link
 * goes, MoveFile: it gets another name).  Programs that do not run with
 * RetroExtender see an empty folder.  A link whose folder is gone is none.
 *
 *   rexsh_junc_w       a path with its links taken out
 *   rexsh_junc_is      is this folder a link?
 *   rexsh_junc_ctl     FSCTL_SET / GET / DELETE_REPARSE_POINT
 *   rexsh_junc_gone, rexsh_junc_moved
 *   rexsh_junc_first, _next, _closed   searches show the attribute
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "rexlegacy.h"

void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
DWORD WINAPI rex_GetFinalPathNameByHandleW(HANDLE h, LPWSTR p, DWORD n, DWORD fl);
DWORD WINAPI rex_GetFileAttributesW(LPCWSTR p); HANDLE WINAPI rex_FindFirstFileW(LPCWSTR f, LPWIN32_FIND_DATAW fd); BOOL WINAPI rex_FindNextFileW(HANDLE h, LPWIN32_FIND_DATAW fd); BOOL WINAPI rex_FindClose(HANDLE h);

#define KEYJ "Software\\RetroExtender\\Links"
#define MAXJ 64
#define TAGJ 0xA0000003UL                                  /* IO_REPARSE_TAG_MOUNT_POINT */
typedef struct { WCHAR *at, *to; int n; } JUNC;
static JUNC g_j[MAXJ]; static volatile LONG g_nj;
static CRITICAL_SECTION g_csj; static LONG volatile g_cij;
static HKEY g_kj; static FILETIME g_tj; static DWORD g_askedj; static int g_firstj = 1;

static int onj(void) { static int on = -1; if (on < 0) { DWORD v = GetVersion(); on = !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) < 5; } return on; }
static WCHAR up(WCHAR c) { return c >= 'a' && c <= 'z' ? (WCHAR)(c - 32) : c == '/' ? (WCHAR)'\\' : c < 128 ? c : (WCHAR)(ULONG_PTR)CharUpperW((LPWSTR)(ULONG_PTR)c); }
static int same(const WCHAR *a, const WCHAR *b, int n) { int i; for (i = 0; i < n; i++) if (up(a[i]) != up(b[i])) return 0; return 1; }
static WCHAR *dupj(const WCHAR *s) { WCHAR *r = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)(lstrlenW(s) + 1) * sizeof(WCHAR)); if (r) lstrcpyW(r, s); return r; }
static void dropj(void) { int i, n = (int)g_nj; g_nj = 0; for (i = 0; i < n; i++) { HeapFree(GetProcessHeap(), 0, g_j[i].at); HeapFree(GetProcessHeap(), 0, g_j[i].to); } }
/* the list as the registry has it (the caller holds the lock) */
static void readj(void)
{
    DWORD i, cn, cv, ty; WCHAR n[MAX_PATH], v[MAX_PATH]; int k = 0;
    dropj();
    for (i = 0; k < MAXJ; i++) {
        LONG r; DWORD at;
        cn = MAX_PATH; cv = sizeof v; ty = 0; r = RegEnumValueW(g_kj, i, n, &cn, NULL, &ty, (LPBYTE)v, &cv);
        if (r == ERROR_MORE_DATA) continue;
        if (r != ERROR_SUCCESS) break;
        if (ty != REG_SZ || cv < 8 || cn < 4 || n[1] != ':') continue;
        v[cv / sizeof(WCHAR) < MAX_PATH ? cv / sizeof(WCHAR) : MAX_PATH - 1] = 0;
        at = rex_GetFileAttributesW(n); if (at == 0xFFFFFFFFUL || !(at & FILE_ATTRIBUTE_DIRECTORY)) continue;
        g_j[k].at = dupj(n); g_j[k].to = dupj(v); g_j[k].n = lstrlenW(n);
        if (g_j[k].at && g_j[k].to) k++;
    }
    g_nj = k;
}
/* what other programs did is seen after a second at the latest */
static int anyj(void)
{
    DWORD now, e; FILETIME t;
    if (!onj()) return 0;
    now = GetTickCount();
    if (!g_firstj && now - g_askedj < 1000) return g_nj > 0;
    e = GetLastError();
    rexl_cs_once(&g_cij, &g_csj); EnterCriticalSection(&g_csj);
    if (g_firstj || now - g_askedj >= 1000) {
        g_firstj = 0; g_askedj = now;
        if (!g_kj && RegOpenKeyExA(HKEY_LOCAL_MACHINE, KEYJ, 0, KEY_READ, &g_kj) != ERROR_SUCCESS) g_kj = NULL;
        if (g_kj) {
            if (RegQueryInfoKeyA(g_kj, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, &t) != ERROR_SUCCESS) { RegCloseKey(g_kj); g_kj = NULL; dropj(); }
            else if (CompareFileTime(&t, &g_tj)) { g_tj = t; readj(); }
        }
    }
    LeaveCriticalSection(&g_csj); SetLastError(e);
    return g_nj > 0;
}
/* a full path without the prefix; 0: it is none of a drive */
static int fullj(const WCHAR *in, WCHAR *out, int cap)
{
    WCHAR *fp; DWORD n; int l;
    if (!in || !*in) return 0;
    if (in[0] == '\\' && in[1] == '\\') { if (in[2] != '?' || in[3] != '\\' || in[5] != ':') return 0; in += 4; }
    n = (GetFullPathNameW)(in, (DWORD)cap, out, &fp); if (!n || n >= (DWORD)cap || out[1] != ':') return 0;
    l = (int)n; while (l > 3 && out[l - 1] == '\\') out[--l] = 0;
    return l;
}
/* 1: out is the path with the links taken out; 0: there was none in it.  self: also when the path is a link's itself */
int rexsh_junc_w(const WCHAR *in, WCHAR *out, int cap, int self)
{
    WCHAR a[MAX_PATH * 2], b[MAX_PATH * 2]; int l, i, k, did = 0, tail;
    if (!in || !anyj()) return 0;
    if (!(l = fullj(in, a, MAX_PATH * 2))) return 0;
    k = lstrlenW(in); tail = k && (in[k - 1] == '\\' || in[k - 1] == '/');
    EnterCriticalSection(&g_csj);
    for (k = 0; k < 16; k++) {
        for (i = 0; i < g_nj; i++) if (l >= g_j[i].n && (a[g_j[i].n] == '\\' || (self && !a[g_j[i].n])) && same(a, g_j[i].at, g_j[i].n)) break;
        if (i == g_nj) break;
        if (lstrlenW(g_j[i].to) + l - g_j[i].n + 2 >= MAX_PATH * 2) break;
        lstrcpyW(b, g_j[i].to); lstrcatW(b, a + g_j[i].n); lstrcpyW(a, b); l = lstrlenW(a); did = 1;
    }
    LeaveCriticalSection(&g_csj);
    if (!did || l + 2 > cap) return 0;
    lstrcpyW(out, a); if (tail && out[l - 1] != '\\') { out[l] = '\\'; out[l + 1] = 0; }
    return 1;
}
int rexsh_junc_a(const char *in, char *out, int cap, int self)
{
    WCHAR w[MAX_PATH * 2], o[MAX_PATH * 2];
    if (!in || !anyj() || !MultiByteToWideChar(CP_ACP, 0, in, -1, w, MAX_PATH * 2) || !rexsh_junc_w(w, o, MAX_PATH * 2, self)) return 0;
    return WideCharToMultiByte(CP_ACP, 0, o, -1, out, cap, NULL, NULL) != 0;
}
/* the link this folder is: -1 none (the path to it may go through others) */
static int findj(const WCHAR *in, WCHAR *full)
{
    WCHAR a[MAX_PATH * 2], b[MAX_PATH * 2]; int l, i, r = -1;
    if (!anyj()) return -1;
    if (rexsh_junc_w(in, b, MAX_PATH * 2, 0)) in = b;
    if (!(l = fullj(in, a, MAX_PATH * 2))) return -1;
    if (full) lstrcpyW(full, a);
    EnterCriticalSection(&g_csj);
    for (i = 0; i < g_nj && r < 0; i++) if (g_j[i].n == l && same(a, g_j[i].at, l)) r = i;
    LeaveCriticalSection(&g_csj);
    return r;
}
int rexsh_junc_is(const WCHAR *in) { return findj(in, NULL) >= 0; }
int rexsh_junc_is_a(const char *in) { WCHAR w[MAX_PATH * 2]; return in && anyj() && MultiByteToWideChar(CP_ACP, 0, in, -1, w, MAX_PATH * 2) && findj(w, NULL) >= 0; }
static LONG putj(const WCHAR *at, const WCHAR *to)                                    /* to NULL: away with it */
{
    HKEY k; DWORD disp; LONG r = RegCreateKeyExA(HKEY_LOCAL_MACHINE, KEYJ, 0, NULL, 0, KEY_READ | KEY_WRITE, NULL, &k, &disp);
    if (r == ERROR_SUCCESS) {
        r = to ? RegSetValueExW(k, at, 0, REG_SZ, (const BYTE *)to, (DWORD)(lstrlenW(to) + 1) * sizeof(WCHAR)) : RegDeleteValueW(k, at);
        RegCloseKey(k);
    }
    rexl_cs_once(&g_cij, &g_csj); EnterCriticalSection(&g_csj); g_firstj = 1; memset(&g_tj, 0, sizeof g_tj); LeaveCriticalSection(&g_csj);
    return r;
}
static LONG awayj(const WCHAR *p)                                                    /* by the name the registry has */
{
    int i = findj(p, NULL); WCHAR n[MAX_PATH * 2];
    if (i < 0) return ERROR_FILE_NOT_FOUND;
    EnterCriticalSection(&g_csj); n[0] = 0; if (i < g_nj) lstrcpyW(n, g_j[i].at); LeaveCriticalSection(&g_csj);
    return putj(n, NULL);
}
/* RemoveDirectory took the folder away: 1 when the link is to go (asked before the call, done after it) */
void rexsh_junc_gone(const WCHAR *p) { DWORD e = GetLastError(); awayj(p); SetLastError(e); }
void rexsh_junc_moved(const WCHAR *from, const WCHAR *to)
{
    DWORD e = GetLastError(); WCHAR t[MAX_PATH * 2], f[MAX_PATH * 2]; int i = findj(from, NULL);
    if (i >= 0 && fullj(to, f, MAX_PATH * 2)) {
        EnterCriticalSection(&g_csj); t[0] = 0; if (i < g_nj) lstrcpyW(t, g_j[i].to); LeaveCriticalSection(&g_csj);
        if (t[0]) { awayj(from); putj(f, t); }
    }
    SetLastError(e);
}
static int emptyj(const WCHAR *d)
{
    WCHAR p[MAX_PATH * 2]; WIN32_FIND_DATAW fd; HANDLE h; int r = 1;
    if (lstrlenW(d) + 3 > MAX_PATH * 2) return 0;
    lstrcpyW(p, d); lstrcatW(p, L"\\*");
    h = rex_FindFirstFileW(p, &fd); if (h == INVALID_HANDLE_VALUE) return 1;
    do if (lstrcmpW(fd.cFileName, L".") && lstrcmpW(fd.cFileName, L"..")) r = 0; while (r && rex_FindNextFileW(h, &fd));
    rex_FindClose(h);
    return r;
}
/* 1: done, 0: not a call for this file, -1: refused (the last error says why) */
int rexsh_junc_ctl(HANDLE h, DWORD code, const void *in, DWORD ni, void *out, DWORD no, DWORD *ret)
{
    WCHAR p[MAX_PATH * 2], t[MAX_PATH * 2], *q; const BYTE *b = (const BYTE *)in; DWORD n, i; LONG r;
    if (code != 0x000900A4UL && code != 0x000900A8UL && code != 0x000900ACUL) return 0;
    if (!onj()) return 0;
    n = rex_GetFinalPathNameByHandleW(h, p, MAX_PATH * 2, 0); if (!n || n >= MAX_PATH * 2) return 0;
    q = p; if (n > 6 && p[0] == '\\' && p[2] == '?' && p[5] == ':') q = p + 4;
    if (q[1] != ':') return 0;
    if (ret) *ret = 0;
    i = rex_GetFileAttributesW(q); if (i == 0xFFFFFFFFUL) return 0;
    if (code == 0x000900A8UL) {                                                      /* FSCTL_GET_REPARSE_POINT */
        BYTE *o = (BYTE *)out; WORD lt; DWORD need; int k = findj(q, NULL);
        if (k < 0) { SetLastError(4390 /* ERROR_NOT_A_REPARSE_POINT */); return -1; }
        EnterCriticalSection(&g_csj); t[0] = 0; if (k < g_nj) lstrcpyW(t, g_j[k].to); LeaveCriticalSection(&g_csj);
        lt = (WORD)(lstrlenW(t) * sizeof(WCHAR)); need = 8 + 8 + (8 + lt + 2) + (lt + 2);        /* "\??\target" and "target" */
        if (!o || no < 24) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return -1; }
        if (no < need) { SetLastError(ERROR_MORE_DATA); return -1; }
        memset(o, 0, need); *(DWORD *)o = TAGJ; *(WORD *)(o + 4) = (WORD)(need - 8);
        *(WORD *)(o + 10) = (WORD)(lt + 8); *(WORD *)(o + 12) = (WORD)(lt + 10); *(WORD *)(o + 14) = lt;
        memcpy(o + 16, L"\\??\\", 8); memcpy(o + 24, t, lt); memcpy(o + 16 + lt + 10, t, lt);
        if (ret) *ret = need;
        return 1;
    }
    if (!b || ni < 8) { SetLastError(4392 /* ERROR_INVALID_REPARSE_DATA */); return -1; }
    if (code == 0x000900ACUL) {                                                      /* FSCTL_DELETE_REPARSE_POINT */
        if (findj(q, NULL) < 0) { SetLastError(4390); return -1; }
        if (*(const DWORD *)b != TAGJ) { SetLastError(4394 /* ERROR_REPARSE_TAG_MISMATCH */); return -1; }
        r = awayj(q); if (r != ERROR_SUCCESS) { SetLastError((DWORD)r); return -1; }
        return 1;
    }
    /* FSCTL_SET_REPARSE_POINT: mount points only (symbolic links came with Vista, other tags belong to drivers) */
    if (*(const DWORD *)b != TAGJ) return 0;
    if (!(i & FILE_ATTRIBUTE_DIRECTORY)) { SetLastError(ERROR_DIRECTORY); return -1; }
    {   WORD len = *(const WORD *)(b + 4), so, sl;
        if (ni < 16 || (DWORD)len + 8 != ni) { SetLastError(4392); return -1; }
        so = *(const WORD *)(b + 8); sl = *(const WORD *)(b + 10);
        if ((DWORD)16 + so + sl > ni || (sl & 1) || sl < 10 || sl / 2 >= MAX_PATH) { SetLastError(4392); return -1; }
        memcpy(t, b + 16 + so, sl); t[sl / 2] = 0;
    }
    q = t; if (t[0] == '\\' && t[1] == '?' && t[2] == '?' && t[3] == '\\') q = t + 4;
    if (q[1] != ':' || q[2] != '\\') return 0;                                      /* (a volume by its name: these systems have none) */
    for (n = (DWORD)lstrlenW(q); n > 3 && q[n - 1] == '\\'; n--) q[n - 1] = 0;
    {   WCHAR at[MAX_PATH * 2]; const WCHAR *f = p + (p[0] == '\\' ? 4 : 0);
        if (findj(f, at) < 0) { if (!emptyj(f)) { SetLastError(ERROR_DIR_NOT_EMPTY); return -1; } if (!fullj(f, at, MAX_PATH * 2)) return 0; }
        r = putj(at, q);
        { char a[300]; a[0] = 0; WideCharToMultiByte(CP_ACP, 0, at, -1, a, sizeof a, NULL, NULL); rexsh_trace("a junction, kept in the registry", a, (DWORD)r, 0); }
    }
    if (r != ERROR_SUCCESS) { SetLastError((DWORD)r); return -1; }
    return 1;
}

/* ---- searches: the attribute of the links among what is found ---- */
#define MAXS 32
static struct { HANDLE h; int n; WCHAR dir[MAX_PATH]; } g_sj[MAXS]; static volatile LONG g_nsj;
static int markj(const WCHAR *dir, int n, const WCHAR *name, const char *an, DWORD *at, DWORD *res)
{
    int i, k; WCHAR w[MAX_PATH];
    if (!(*at & FILE_ATTRIBUTE_DIRECTORY)) return 0;
    if (!name) { if (!MultiByteToWideChar(CP_ACP, 0, an, -1, w, MAX_PATH)) return 0; name = w; }
    k = lstrlenW(name); EnterCriticalSection(&g_csj);
    for (i = 0; i < g_nj; i++) if (g_j[i].n == n + k && same(g_j[i].at, dir, n) && same(g_j[i].at + n, name, k)) { *at |= 0x400 /* FILE_ATTRIBUTE_REPARSE_POINT */; *res = TAGJ; break; }
    LeaveCriticalSection(&g_csj);
    return 0;
}
/* pat: the pattern as the system got it; exactly one of name, an */
void rexsh_junc_first(HANDLE h, const WCHAR *pat, const WCHAR *name, const char *an, DWORD *at, DWORD *res)
{
    WCHAR d[MAX_PATH * 2], *fp; DWORD n, e; int i, k, some = 0;
    if (h == INVALID_HANDLE_VALUE || !pat || !anyj()) return;
    e = GetLastError(); n = (GetFullPathNameW)(pat, MAX_PATH * 2, d, &fp);
    if (n && n < MAX_PATH * 2 && fp && d[1] == ':') {
        *fp = 0; n = (DWORD)lstrlenW(d);
        EnterCriticalSection(&g_csj);
        for (i = 0; i < g_nj; i++) if (g_j[i].n > (int)n && same(g_j[i].at, d, (int)n)) { for (k = (int)n; g_j[i].at[k] && g_j[i].at[k] != '\\'; k++) ; if (!g_j[i].at[k]) some = 1; }
        if (some && n < MAX_PATH) for (i = 0; i < MAXS; i++) if (!g_sj[i].h) { g_sj[i].h = h; g_sj[i].n = (int)n; lstrcpyW(g_sj[i].dir, d); g_nsj++; break; }
        LeaveCriticalSection(&g_csj);
        if (some) markj(d, (int)n, name, an, at, res);
    }
    SetLastError(e);
}
void rexsh_junc_next(HANDLE h, const WCHAR *name, const char *an, DWORD *at, DWORD *res)
{
    int i; if (g_nsj <= 0) return;
    for (i = 0; i < MAXS; i++) if (g_sj[i].h == h) { DWORD e = GetLastError(); markj(g_sj[i].dir, g_sj[i].n, name, an, at, res); SetLastError(e); return; }
}
void rexsh_junc_closed(HANDLE h)
{
    int i; if (g_nsj <= 0) return;
    EnterCriticalSection(&g_csj); for (i = 0; i < MAXS; i++) if (g_sj[i].h == h) { g_sj[i].h = NULL; g_nsj--; } LeaveCriticalSection(&g_csj);
}
