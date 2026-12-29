/*
 * shimapi218.c - RetroExtender shim, batch 218: copying and moving files with progress
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * CopyFileEx came with Windows NT 4.0 and 98.  Before, REXSHIM copied without
 * calling the program's routine: a progress bar stood still and "Cancel" did
 * nothing.  Here the file is copied piece by piece and the routine (that of
 * CopyFileEx or the messages of CopyFile2) is asked after each: go on, stop,
 * cancel - then the new file is deleted - or keep quiet.
 *
 *   kernel32  CopyFileExA/W CopyFile2 MoveFileWithProgressA/W
 *             CopyFileA/W: a file onto itself is refused (NT 3.1 says it was copied)
 *             GetFileMUIInfo GetFileMUIPath
 *
 * The behaviour is that of Wine's kernel32 file and resource tests.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif
#define K218(P, n) P f = (P)rexl_proc("KERNEL32.DLL", n)
static BOOL no218(DWORD e) { SetLastError(e); return FALSE; }
static WCHAR *wide218(LPCSTR a) { int n; WCHAR *w; if (!a) return NULL; n = MultiByteToWideChar(CP_ACP, 0, a, -1, NULL, 0); w = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, ((SIZE_T)n + 1) * 2); if (w) MultiByteToWideChar(CP_ACP, 0, a, -1, w, n); return w; }
static void free218(void *p) { if (p) HeapFree(GetProcessHeap(), 0, p); }
static int nine218(void) { return (GetVersion() & 0x80000000UL) != 0; }

/* the path functions of REXSHIM (long names, "\\?\" ...): shimapi26.c.  Windows 9x: REXUNI's */
HANDLE WINAPI rex_CreateFileW(LPCWSTR f, DWORD acc, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disp, DWORD fl, HANDLE t); BOOL WINAPI rex_DeleteFileW(LPCWSTR f); DWORD WINAPI rex_GetFileAttributesW(LPCWSTR f); BOOL WINAPI rex_SetFileAttributesW(LPCWSTR f, DWORD a); BOOL WINAPI rex_MoveFileExW(LPCWSTR s, LPCWSTR d, DWORD fl); BOOL WINAPI rex_CopyFileW(LPCWSTR s, LPCWSTR d, BOOL fail); BOOL WINAPI rex_MoveFileW(LPCWSTR s, LPCWSTR d);
static HANDLE open218(LPCWSTR n, DWORD acc, DWORD share, DWORD disp, DWORD fl)
{
    char a[MAX_PATH * 2];
    if (!nine218()) return rex_CreateFileW(n, acc, share, NULL, disp, fl, NULL);
    if (!WideCharToMultiByte(CP_ACP, 0, n, -1, a, sizeof a, NULL, NULL)) { SetLastError(ERROR_PATH_NOT_FOUND); return INVALID_HANDLE_VALUE; }
    return CreateFileA(a[0] == '\\' && a[1] == '\\' && a[2] == '?' && a[3] == '\\' && a[5] == ':' ? a + 4 : a, acc, share, NULL, disp, fl, NULL);
}
static void del218(LPCWSTR n) { char a[MAX_PATH * 2]; if (!nine218()) rex_DeleteFileW(n); else if (WideCharToMultiByte(CP_ACP, 0, n, -1, a, sizeof a, NULL, NULL)) DeleteFileA(a); }
/* the same file by its full name */
int rexsh_same_file(LPCWSTR s, LPCWSTR d)
{
    WCHAR a[MAX_PATH], b[MAX_PATH], *p; int i, j;
    if (!s || !d || nine218()) return 0;
    for (i = lstrlenW(s), j = lstrlenW(d); i > 0 && j > 0 && s[i - 1] != '\\' && s[i - 1] != '/' && s[i - 1] != ':'; i--, j--) { WCHAR x = s[i - 1], y = d[j - 1]; if (x >= 'a' && x <= 'z') x -= 32; if (y >= 'a' && y <= 'z') y -= 32; if (x != y) return 0; }
    if (j > 0 && i > 0 && d[j - 1] != '\\' && d[j - 1] != '/' && d[j - 1] != ':') return 0;
    if (s[0] == '\\' && s[1] == '\\' && s[2] == '?') s += 4; if (d[0] == '\\' && d[1] == '\\' && d[2] == '?') d += 4;
    i = (int)GetFullPathNameW(s, MAX_PATH, a, &p); j = (int)GetFullPathNameW(d, MAX_PATH, b, &p);
    return i > 0 && i < MAX_PATH && j > 0 && j < MAX_PATH && !lstrcmpiW(a, b);
}

/* ---- the copy ------------------------------------------------------------------------- */
typedef DWORD (CALLBACK *PR218)(LARGE_INTEGER, LARGE_INTEGER, LARGE_INTEGER, LARGE_INTEGER, DWORD, DWORD, HANDLE, HANDLE, LPVOID);
typedef struct { int type; DWORD pad; union { ULONGLONG align; BYTE b[72]; } u; } MSG218;                                   /* COPYFILE2_MESSAGE */
typedef int (CALLBACK *P2218)(const MSG218 *, PVOID);
typedef struct { PR218 fn; P2218 fn2; void *arg; BOOL quiet; } CB218;
/* reason: 1 a stream begins, 0 a piece is done, 2 (CopyFile2) the stream is done */
static int tell218(CB218 *c, int reason, ULONGLONG size, ULONGLONG done, DWORD piece, DWORD no, HANDLE a, HANDLE b)
{
    LARGE_INTEGER t, d; MSG218 m;
    if (c->quiet) return 0;
    if (c->fn && reason != 2) { t.QuadPart = (LONGLONG)size; d.QuadPart = (LONGLONG)done; return (int)c->fn(t, d, t, d, 1, (DWORD)reason, a, b, c->arg); }
    if (c->fn2) {
        memset(&m, 0, sizeof m);
        if (reason == 1) { m.type = 3 /* STREAM_STARTED */; *(DWORD *)m.u.b = 1; *(HANDLE *)(m.u.b + 8) = a; *(HANDLE *)(m.u.b + 8 + sizeof(HANDLE)) = b; *(ULONGLONG *)(m.u.b + (8 + 2 * sizeof(HANDLE) + 7) / 8 * 8) = size; *(ULONGLONG *)(m.u.b + (8 + 2 * sizeof(HANDLE) + 7) / 8 * 8 + 8) = size; }
        else if (reason == 0) { ULONGLONG *q; m.type = 2 /* CHUNK_FINISHED */; *(DWORD *)m.u.b = 1; *(HANDLE *)(m.u.b + 8) = a; *(HANDLE *)(m.u.b + 8 + sizeof(HANDLE)) = b; q = (ULONGLONG *)(m.u.b + (8 + 2 * sizeof(HANDLE) + 7) / 8 * 8); q[0] = no; q[1] = piece; q[2] = size; q[3] = done; q[4] = size; if ((BYTE *)&q[5] < m.u.b + sizeof m.u.b) q[5] = done; }
        else { ULONGLONG *q; m.type = 4 /* STREAM_FINISHED */; *(DWORD *)m.u.b = 1; *(HANDLE *)(m.u.b + 8) = a; *(HANDLE *)(m.u.b + 8 + sizeof(HANDLE)) = b; q = (ULONGLONG *)(m.u.b + (8 + 2 * sizeof(HANDLE) + 7) / 8 * 8); q[0] = q[1] = q[2] = q[3] = size; }
        return c->fn2(&m, c->arg);                                                                                         /* continue 0, cancel 1, stop 2, quiet 3: the same numbers */
    }
    return 0;
}
int rexsh_osf_w(int op, const WCHAR *s, const WCHAR *d, DWORD fl); int WINAPI rex_RexOsFile(int op, const char *s, const char *d, DWORD fl); int rexsh_osf_gone_a(const char *f); int rexsh_osf_gone_w(const WCHAR *f);       /* shimapi460.c */
static DWORD copy218(LPCWSTR s, LPCWSTR d, DWORD fl, LPBOOL cancel, CB218 *c)
{
    HANDLE a, b; DWORD e = 0, n, w, hi = 0, no = 0, at; ULONGLONG size, done = 0; BYTE *buf; BY_HANDLE_FILE_INFORMATION bi; int r = 0; BOOL drop = FALSE, known;
    if (!s || !d || !s[0] || !d[0]) return ERROR_PATH_NOT_FOUND;
    a = open218(s, GENERIC_READ | (fl & 4 /* COPY_FILE_OPEN_SOURCE_FOR_WRITE */ ? GENERIC_WRITE : 0), nine218() ? FILE_SHARE_READ | FILE_SHARE_WRITE : 7 /* also from who may delete it */, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN);
    if (a == INVALID_HANDLE_VALUE) return GetLastError();
    known = GetFileInformationByHandle(a, &bi); n = GetFileSize(a, &hi); size = ((ULONGLONG)hi << 32) | n;
    at = known ? bi.dwFileAttributes & (FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM | FILE_ATTRIBUTE_ARCHIVE) : FILE_ATTRIBUTE_NORMAL;
    if (!(fl & 1) && !nine218()) { DWORD o = rex_GetFileAttributesW(d); if (o != 0xFFFFFFFFUL && (o & FILE_ATTRIBUTE_READONLY)) { CloseHandle(a); return ERROR_ACCESS_DENIED; } }
    b = open218(d, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, fl & 1 ? CREATE_NEW : CREATE_ALWAYS, (at & ~(DWORD)FILE_ATTRIBUTE_READONLY) ? at & ~(DWORD)FILE_ATTRIBUTE_READONLY : FILE_ATTRIBUTE_NORMAL);
    if (b == INVALID_HANDLE_VALUE) { e = GetLastError(); CloseHandle(a); return e; }
    buf = (BYTE *)HeapAlloc(GetProcessHeap(), 0, 0x10000);
    if (!buf) e = ERROR_NOT_ENOUGH_MEMORY;
    else {
        r = tell218(c, 1, size, 0, 0, 0, a, b);
        for (;;) {
            if (r == 3) { c->quiet = TRUE; r = 0; }
            if ((cancel && *(volatile BOOL *)cancel) || r == 1) { e = ERROR_REQUEST_ABORTED; drop = TRUE; break; }
            if (r == 2) { e = ERROR_REQUEST_ABORTED; break; }
            if (!ReadFile(a, buf, 0x10000, &n, NULL)) { e = GetLastError(); break; }
            if (!n) break;
            if (!WriteFile(b, buf, n, &w, NULL) || w != n) { e = GetLastError(); if (!e || w != n) e = e ? e : ERROR_DISK_FULL; break; }
            done += n; if (done > size) size = done;
            r = tell218(c, 0, size, done, n, no++, a, b);
        }
        if (!e) tell218(c, 2, size, done, 0, no, a, b);
        free218(buf);
    }
    if (!e && known) SetFileTime(b, NULL, NULL, &bi.ftLastWriteTime);
    if (!CloseHandle(b) && !e) e = ERROR_INVALID_HANDLE;
    CloseHandle(a);
    if (e && (drop || (e != ERROR_REQUEST_ABORTED))) del218(d);
    else if (!e && (at & FILE_ATTRIBUTE_READONLY) && !nine218()) rex_SetFileAttributesW(d, at);
    return e;
}
REXAPI BOOL WINAPI rex_CopyFileExW(LPCWSTR s, LPCWSTR d, PVOID prog, LPVOID data, LPBOOL cancel, DWORD fl)
{
    typedef BOOL (WINAPI *P)(LPCWSTR, LPCWSTR, PVOID, LPVOID, LPBOOL, DWORD); K218(P, "CopyFileExW"); CB218 c; DWORD e; int o;
    if (s && d && (!(fl & 1) || rexsh_osf_gone_w(d)) && (o = rexsh_osf_w(1, s, d, 0)) != 0) return o > 0;
    if (f && !nine218()) return f(s, d, prog, data, cancel, fl);
    memset(&c, 0, sizeof c); c.fn = (PR218)prog; c.arg = data;
    e = copy218(s, d, fl, cancel, &c); SetLastError(e);
    return !e;
}
REXAPI BOOL WINAPI rex_CopyFileExA(LPCSTR s, LPCSTR d, PVOID prog, LPVOID data, LPBOOL cancel, DWORD fl)
{
    typedef BOOL (WINAPI *P)(LPCSTR, LPCSTR, PVOID, LPVOID, LPBOOL, DWORD); K218(P, "CopyFileExA"); WCHAR *a, *b; BOOL r; int o;
    if (s && d && (!(fl & 1) || rexsh_osf_gone_a(d)) && (o = rex_RexOsFile(1, s, d, 0)) != 0) return o > 0;
    if (f) return f(s, d, prog, data, cancel, fl);
    a = wide218(s); b = wide218(d); r = rex_CopyFileExW(a, b, prog, data, cancel, fl);
    { DWORD e = GetLastError(); free218(a); free218(b); SetLastError(e); }
    return r;
}
/* COPYFILE2_EXTENDED_PARAMETERS: size, flags, cancel, routine, its argument */
REXAPI HRESULT WINAPI rex_CopyFile2(LPCWSTR s, LPCWSTR d, const DWORD *p)
{
    typedef struct { DWORD cb, fl; BOOL *cancel; P2218 fn; void *arg; } XP; typedef HRESULT (WINAPI *P)(LPCWSTR, LPCWSTR, const DWORD *); K218(P, "CopyFile2"); const XP *x = (const XP *)p; CB218 c; DWORD e;
    if (f) return f(s, d, p);
    if (!s || !d || (x && x->cb < sizeof *x)) return E_INVALIDARG;
    memset(&c, 0, sizeof c); if (x) { c.fn2 = x->fn; c.arg = x->arg; }
    e = copy218(s, d, x ? x->fl & 0xF : 0, x ? x->cancel : NULL, &c); SetLastError(e);
    return e ? (HRESULT)(0x80070000UL | e) : S_OK;
}
/* a move on one drive is a new name; to another one a copy, and the old file goes */
REXAPI BOOL WINAPI rex_MoveFileWithProgressW(LPCWSTR s, LPCWSTR d, PVOID prog, PVOID data, DWORD fl)
{
    typedef BOOL (WINAPI *P)(LPCWSTR, LPCWSTR, PVOID, PVOID, DWORD); K218(P, "MoveFileWithProgressW"); CB218 c; DWORD e, at;
    { int o = s ? rexsh_osf_w(2, s, d, fl) : 0; if (o) return o > 0; }
    if (f && !nine218()) return f(s, d, prog, data, fl);
    if (nine218()) { typedef BOOL (WINAPI *M)(LPCWSTR, LPCWSTR); HMODULE u = GetModuleHandleA("REXUNI.DLL"); M m; if (!u) u = LoadLibraryA("REXUNI.DLL"); m = u ? (M)GetProcAddress(u, "MoveFileW") : NULL; return m ? m(s, d) : no218(ERROR_CALL_NOT_IMPLEMENTED); }
    if (!prog || !d || (fl & 4 /* MOVEFILE_DELAY_UNTIL_REBOOT */)) return rex_MoveFileExW(s, d, fl & 0x0F);
    if (rex_MoveFileExW(s, d, fl & 0x0F & ~2UL)) return TRUE;
    e = GetLastError(); if (e != ERROR_NOT_SAME_DEVICE || !(fl & 2 /* MOVEFILE_COPY_ALLOWED */)) return FALSE;
    at = rex_GetFileAttributesW(s); if (at == 0xFFFFFFFFUL || (at & FILE_ATTRIBUTE_DIRECTORY)) return no218(e);
    memset(&c, 0, sizeof c); c.fn = (PR218)prog; c.arg = data;
    e = copy218(s, d, fl & 1 ? 0 : 1, NULL, &c); if (e) return no218(e);
    if (at & FILE_ATTRIBUTE_READONLY) rex_SetFileAttributesW(s, at & ~(DWORD)FILE_ATTRIBUTE_READONLY);
    return rex_DeleteFileW(s);
}
REXAPI BOOL WINAPI rex_MoveFileWithProgressA(LPCSTR s, LPCSTR d, PVOID prog, PVOID data, DWORD fl)
{
    typedef BOOL (WINAPI *P)(LPCSTR, LPCSTR, PVOID, PVOID, DWORD); K218(P, "MoveFileWithProgressA"); WCHAR *a, *b; BOOL r; DWORD e;
    { int o = s ? rex_RexOsFile(2, s, d, fl) : 0; if (o) return o > 0; }
    if (f) return f(s, d, prog, data, fl);
    if (nine218()) return MoveFileA(s, d);
    a = wide218(s); b = wide218(d); r = rex_MoveFileWithProgressW(a, b, prog, data, fl); e = GetLastError(); free218(a); free218(b); SetLastError(e);
    return r;
}

/* ---- the languages of a file (MUI, Windows Vista) ------------------------------------------ */
/* The resource "MUI", 1 of a file that has its texts in others.  Layout as in Wine's
 * kernelbase/locale.c: signature FECDFECDh, size, version, path type, file type (11h
 * language-neutral, 12h a language's file), attributes, fallback, two checksums, then
 * offsets and sizes of the lists */
typedef struct { DWORD sig, size, ver, ptype, ftype, attr, fall; BYTE scs[16], cs[16]; DWORD u1[2], poff, pcb, u2[2], tno, tnc, tio, tic, mno, mnc, mio, mic, lo, lc, flo, flc; } MR218;
typedef struct { DWORD cb, ver, ftype; BYTE cs[16], scs[16]; DWORD lang, nid, id, name, nidmui, idmui, namemui; BYTE b[8]; } FI218;       /* FILEMUIINFO */
REXAPI BOOL WINAPI rex_GetFileMUIInfo(DWORD fl, LPCWSTR path, FI218 *out, DWORD *cb)
{
    typedef BOOL (WINAPI *P)(DWORD, LPCWSTR, FI218 *, DWORD *); K218(P, "GetFileMUIInfo"); HMODULE m; HRSRC h; const MR218 *r = NULL; DWORD size = 0, need, off, k; BOOL ok = FALSE; BYTE *b; static const WCHAR MUI[] = { 'M', 'U', 'I', 0 };
#define MUI_TYPE 1
#define MUI_CS 2
#define MUI_LANG 4
#define MUI_TYPES 8
    if (f) return f(fl, path, out, cb);
    if (!path || !cb || (*cb && !out) || (*cb && *cb < sizeof(FI218)) || (out && *cb && (out->cb != *cb || out->ver != 1))) return no218(ERROR_INVALID_PARAMETER);
    if (!fl) fl = MUI_TYPE | MUI_CS;
    m = LoadLibraryExW(path, NULL, LOAD_LIBRARY_AS_DATAFILE); if (!m) return FALSE;
    h = FindResourceW(m, (LPCWSTR)1, MUI);
    if (h) { size = SizeofResource(m, h); r = (const MR218 *)LockResource(LoadResource(m, h)); if (r && (size < sizeof *r || r->sig != 0xFECDFECDUL)) r = NULL; if (!r) { FreeLibrary(m); return no218(15100 /* ERROR_MUI_INVALID_FILE */); } }
    if (!r && (fl & ~(DWORD)MUI_TYPE)) { FreeLibrary(m); return no218(ERROR_RESOURCE_TYPE_NOT_FOUND); }
    need = sizeof(FI218);
    if (r && (fl & MUI_LANG)) need += (r->lc + 7) & ~7UL;
    if (r && (fl & MUI_TYPES)) need += ((r->tic + 7) & ~7UL) + ((r->tnc + 7) & ~7UL) + ((r->mic + 7) & ~7UL) + ((r->mnc + 7) & ~7UL);
    if (*cb < need) { *cb = need; FreeLibrary(m); return no218(ERROR_INSUFFICIENT_BUFFER); }
    if (out) {
        k = out->cb; memset(out, 0, k); out->cb = k; out->ver = 1; b = (BYTE *)out; off = FIELD_OFFSET(FI218, b);
        if (fl & MUI_TYPE) out->ftype = r ? r->ftype >> 4 ? (r->ftype & 0xF0 ? r->ftype & 0xF : r->ftype) : r->ftype : 0x40 /* MUI_FILETYPE_NOT_LANGUAGE_NEUTRAL */;
        if (r && (fl & MUI_CS)) { memcpy(out->cs, r->cs, 16); memcpy(out->scs, r->scs, 16); }
#define PUT218(o, c, field, count) if ((c) && (o) + (c) <= size) { memcpy(b + off, (const BYTE *)r + (o), c); out->field = off; count; off += ((c) + 7) & ~7UL; }
        if (r && (fl & MUI_LANG)) { PUT218(r->lo, r->lc, lang, (void)0) }
        if (r && (fl & MUI_TYPES)) { PUT218(r->tio, r->tic, id, out->nid = r->tic / 4) PUT218(r->tno, r->tnc, name, (void)0) PUT218(r->mio, r->mic, idmui, out->nidmui = r->mic / 4) PUT218(r->mno, r->mnc, namemui, (void)0) }
    }
    ok = TRUE; FreeLibrary(m);
    return ok;
}
