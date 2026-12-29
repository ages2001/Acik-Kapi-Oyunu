/*
 * shimapi228.c - RetroExtender shim, batch 228: files - replacing one, its final name, its valid length
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   kernel32  ReplaceFileA/W (Windows 2000)
 *             GetFinalPathNameByHandleA/W (Windows Vista)
 *             SetFileValidData (Windows XP)
 *
 * ReplaceFile is how editors and browsers save: the new text is written beside
 * the old file and takes its place.  What counts: either the old or the new one
 * is there at every moment, the file keeps its creation time and attributes, a
 * read-only file is not replaced, and a file somebody else has open may be when
 * he allows it (FILE_SHARE_DELETE).  After Wine's kernel32 file test.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif
#define K228(P, n) P f = (P)rexl_proc("KERNEL32.DLL", n)
#define PL228 (MAX_PATH * 2)
static BOOL no228(DWORD e) { SetLastError(e); return FALSE; }
static int nine228(void) { return (GetVersion() & 0x80000000UL) != 0; }
static WCHAR *wide228(LPCSTR a)
{
    int n; WCHAR *w;
    if (!a) return NULL;
    n = MultiByteToWideChar(CP_ACP, 0, a, -1, NULL, 0); w = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, ((SIZE_T)n + 1) * sizeof(WCHAR));
    if (w) MultiByteToWideChar(CP_ACP, 0, a, -1, w, n);
    return w;
}
static void free228(void *p) { DWORD e = GetLastError(); if (p) HeapFree(GetProcessHeap(), 0, p); SetLastError(e); }

/* ---- ReplaceFile --------------------------------------------------------- */
/* REXSHIM's own forms: long names, "\\?\" (shimapi26.c, 218.c) */
HANDLE WINAPI rex_CreateFileW(LPCWSTR f, DWORD acc, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disp, DWORD fl, HANDLE t);
DWORD WINAPI rex_GetFileAttributesW(LPCWSTR f); BOOL WINAPI rex_SetFileAttributesW(LPCWSTR f, DWORD a); BOOL WINAPI rex_DeleteFileW(LPCWSTR f);
BOOL WINAPI rex_MoveFileExW(LPCWSTR a, LPCWSTR b, DWORD fl); UINT WINAPI rex_GetTempFileNameW(LPCWSTR p, LPCWSTR pre, UINT u, LPWSTR out);
static BOOL replace9(LPCWSTR to, LPCWSTR from, LPCWSTR keep, DWORD at)               /* Windows 9x: no move over a file, no name for an open one */
{
    char a[MAX_PATH], b[MAX_PATH], c[MAX_PATH];
    if (!WideCharToMultiByte(CP_ACP, 0, to, -1, a, MAX_PATH, NULL, NULL) || !WideCharToMultiByte(CP_ACP, 0, from, -1, b, MAX_PATH, NULL, NULL) ||
        (keep && !WideCharToMultiByte(CP_ACP, 0, keep, -1, c, MAX_PATH, NULL, NULL))) return no228(ERROR_PATH_NOT_FOUND);
    if (keep) { if (!DeleteFileA(c) && GetLastError() != ERROR_FILE_NOT_FOUND) return FALSE; if (!MoveFileA(a, c)) return no228(1175 /* ERROR_UNABLE_TO_REMOVE_REPLACED */); }
    else if (!DeleteFileA(a)) return no228(1175);
    if (!MoveFileA(b, a)) return no228(keep ? 1177 : 1176);
    SetFileAttributesA(a, at);
    return TRUE;
}
int rexsh_osf_replace(const WCHAR *to, const WCHAR *from, const WCHAR *keep);        /* shimapi460.c */
REXAPI BOOL WINAPI rex_ReplaceFileW(LPCWSTR to, LPCWSTR from, LPCWSTR keep, DWORD fl, LPVOID ex, LPVOID res)
{
    typedef BOOL (WINAPI *P)(LPCWSTR, LPCWSTR, LPCWSTR, DWORD, LPVOID, LPVOID); K228(P, "ReplaceFileW");
    HANDLE h; DWORD at; FILETIME made; BOOL timed = FALSE; WCHAR dir[PL228], tmp[PL228], *part;
    if (to && from) { int o = rexsh_osf_replace(to, from, keep); if (o) return o > 0; }
    if (f && !nine228()) return f(to, from, keep, fl, ex, res);
    if (!to || !from) return no228(ERROR_INVALID_PARAMETER);
    if (nine228()) {
        char a[MAX_PATH]; at = WideCharToMultiByte(CP_ACP, 0, to, -1, a, MAX_PATH, NULL, NULL) ? GetFileAttributesA(a) : 0xFFFFFFFFUL;
        if (at == 0xFFFFFFFFUL) return FALSE;
        return at & FILE_ATTRIBUTE_READONLY ? no228(ERROR_ACCESS_DENIED) : replace9(to, from, keep, at);
    }
    at = rex_GetFileAttributesW(to);
    if (at == 0xFFFFFFFFUL) return FALSE;
    if (at & FILE_ATTRIBUTE_READONLY) return no228(ERROR_ACCESS_DENIED);
    /* the new file must be there and nobody else's: it is written, read and moved */
    h = rex_CreateFileW(from, GENERIC_READ | GENERIC_WRITE | DELETE, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return FALSE;
    CloseHandle(h);
    h = rex_CreateFileW(to, FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
    if (h != INVALID_HANDLE_VALUE) { timed = GetFileTime(h, &made, NULL, NULL); CloseHandle(h); }
    if (keep) { if (!rex_MoveFileExW(to, keep, MOVEFILE_REPLACE_EXISTING)) return FALSE; }
    else {
        /* out of the way under another name first: an open file can be renamed, but its name is taken until it is closed */
        DWORD n = GetFullPathNameW(to, PL228 - 16, dir, &part);
        if (!n || n >= PL228 - 16 || !part) return no228(ERROR_PATH_NOT_FOUND);
        *part = 0;
        if (!rex_GetTempFileNameW(dir, L"rf", 0, tmp)) return FALSE;
        if (!rex_MoveFileExW(to, tmp, MOVEFILE_REPLACE_EXISTING)) { DWORD e = GetLastError(); rex_DeleteFileW(tmp); return no228(e); }
        rex_DeleteFileW(tmp);
    }
    if (!rex_MoveFileExW(from, to, 0)) return no228(keep ? 1177 : 1176);             /* ERROR_UNABLE_TO_MOVE_REPLACEMENT(_2) */
    if (timed && (h = rex_CreateFileW(to, FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL)) != INVALID_HANDLE_VALUE) {
        SetFileTime(h, &made, NULL, NULL); CloseHandle(h);
    }
    if (at != rex_GetFileAttributesW(to)) rex_SetFileAttributesW(to, at);
    return TRUE;
}
REXAPI BOOL WINAPI rex_ReplaceFileA(LPCSTR to, LPCSTR from, LPCSTR keep, DWORD fl, LPVOID ex, LPVOID res)
{
    WCHAR *a = wide228(to), *b = wide228(from), *c = wide228(keep); BOOL r = rex_ReplaceFileW(a, b, c, fl, ex, res);
    free228(a); free228(b); free228(c);
    return r;
}

/* ---- the final name of an open file -------------------------------------- */
int rexsh_ntname(HANDLE h, WCHAR *out, int cch);                                     /* shimapi32.c: "\Device\Harddisk0\Partition1\dir\file" */
int rexsh_nt_to_dos(const WCHAR *nt, WCHAR *drive, const WCHAR **rest);
int rexsh_d9_path(HANDLE h, char *out, int cch); DWORD rexsh_final_mapped_a(HANDLE h, LPSTR buf, DWORD cch);
const WCHAR *rexsh_lfn_long(const WCHAR *in, WCHAR *out, int cap);                    /* shimapi90.c */
BOOL WINAPI rex_GetVolumeNameForVolumeMountPointW(LPCWSTR p, LPWSTR out, DWORD n);
/* A program that reads its own file gets the one from before REX prepared it,
 * which lies in the folder _REX beside it (shimapi167.c): to the program it is
 * the file it asked for.  Git's launcher takes the folder it is installed in
 * from this name ("error launching git", NT 3.1). */
static void norex228(WCHAR *p)
{
    int n = lstrlenW(p), k; static const WCHAR R[] = L"\\_REX";
    for (k = n; k > 0 && p[k - 1] != '\\'; k--) ;
    if (k < 7 || !p[k]) return;
    for (n = 0; n < 5; n++) { WCHAR c = p[k - 6 + n]; if (c >= 'a' && c <= 'z') c = (WCHAR)(c - 32); if (c != R[n]) return; }
    memmove(p + k - 5, p + k, (size_t)(lstrlenW(p + k) + 1) * sizeof(WCHAR));
}
/* the name into o (PL228 and some); its length, 0: an error is set */
static int final228(HANDLE h, DWORD fl, WCHAR *o)
{
    WCHAR *nt, *full, drive; const WCHAR *rest, *l; int n = 0, vol = (int)(fl & 7); char a[PL228]; BY_HANDLE_FILE_INFORMATION bi;
    if ((fl & ~15UL) || vol == 3 || vol > 4) return no228(ERROR_INVALID_PARAMETER);
    if (!h || h == INVALID_HANDLE_VALUE) return no228(ERROR_INVALID_HANDLE);
    nt = (WCHAR *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (PL228 * 2 + 64) * 2 * sizeof(WCHAR)); if (!nt) return no228(ERROR_NOT_ENOUGH_MEMORY);
    full = nt + PL228 * 2 + 64;
    if (nine228()) {
        if (!rexsh_d9_path(h, a, sizeof a) && !rexsh_final_mapped_a(h, a, sizeof a)) { free228(nt); return 0; }
        MultiByteToWideChar(CP_ACP, 0, a, -1, full, PL228); norex228(full);
        if (vol == 2) { free228(nt); return no228(ERROR_PATH_NOT_FOUND); }            /* (no device names there) */
    } else {
        if (!rexsh_ntname(h, nt, PL228 * 2)) {
            if (GetFileInformationByHandle(h, &bi)) SetLastError(ERROR_PATH_NOT_FOUND);
            free228(nt); return 0;
        }
        norex228(nt);
        if (!rexsh_nt_to_dos(nt, &drive, &rest)) {                                    /* a server's file, or a device */
            if (vol != 2) { free228(nt); return no228(ERROR_PATH_NOT_FOUND); }
            lstrcpyW(o, nt); n = lstrlenW(o); free228(nt); return n;
        }
        full[0] = drive; full[1] = ':'; lstrcpyW(full + 2, *rest ? rest : L"\\");
        l = rexsh_lfn_long(full, o, PL228);                                           /* (NT 3.1's FAT has the short ones) */
        if (l && l != full) lstrcpyW(full, l);
        if (vol == 2) { n = (int)(rest - nt); nt[n] = 0; lstrcpyW(o, nt); lstrcpyW(o + n, full + 2); n = lstrlenW(o); free228(nt); return n; }
    }
    if (vol == 4) lstrcpyW(o, full + 2);
    else if (vol == 1) {
        WCHAR r[4], g[64]; r[0] = full[0]; r[1] = ':'; r[2] = '\\'; r[3] = 0;
        if (!rex_GetVolumeNameForVolumeMountPointW(r, g, 64)) { free228(nt); return 0; }
        lstrcpyW(o, g); lstrcatW(o, full + 3);                                        /* "\\?\Volume{...}\" + "dir\file" */
    } else { lstrcpyW(o, L"\\\\?\\"); lstrcatW(o, full); }
    n = lstrlenW(o); free228(nt);
    return n;
}
REXAPI DWORD WINAPI rex_GetFinalPathNameByHandleW(HANDLE h, LPWSTR buf, DWORD cch, DWORD fl)
{
    typedef DWORD (WINAPI *P)(HANDLE, LPWSTR, DWORD, DWORD); K228(P, "GetFinalPathNameByHandleW"); WCHAR *o; DWORD n;
    if (f) return f(h, buf, cch, fl);
    o = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (PL228 * 2 + 64) * sizeof(WCHAR)); if (!o) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return 0; }
    n = (DWORD)final228(h, fl, o);
    if (n) {
        if (cch > n && buf) memcpy(buf, o, (n + 1) * sizeof(WCHAR));
        else { n++; SetLastError(ERROR_NOT_ENOUGH_MEMORY); }                          /* too small: with the zero */
    }
    free228(o);
    return n;
}
/* (the ANSI form counts without the zero, whether it fits or not) */
REXAPI DWORD WINAPI rex_GetFinalPathNameByHandleA(HANDLE h, LPSTR buf, DWORD cch, DWORD fl)
{
    typedef DWORD (WINAPI *P)(HANDLE, LPSTR, DWORD, DWORD); K228(P, "GetFinalPathNameByHandleA"); WCHAR *o; char *a; DWORD n;
    if (f) return f(h, buf, cch, fl);
    o = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (PL228 * 2 + 64) * 2 * sizeof(WCHAR)); if (!o) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return 0; }
    a = (char *)(o + PL228 * 2 + 64);
    n = (DWORD)final228(h, fl, o);
    if (n) {
        n = (DWORD)WideCharToMultiByte(CP_ACP, 0, o, -1, a, (PL228 * 2 + 64) * 2, NULL, NULL) - 1;
        if (cch > n && buf) memcpy(buf, a, n + 1); else SetLastError(ERROR_NOT_ENOUGH_MEMORY);
    }
    free228(o);
    return n;
}

/* ---- SetFileValidData ----------------------------------------------------- */
/* Files here are written up to their valid length by the file system itself,
 * and no older Windows can be told to leave old sectors readable.  So: every
 * check the call makes, and the privilege it asks for - which these systems do
 * not know, nobody holds it. */
REXAPI BOOL WINAPI rex_SetFileValidData(HANDLE h, LONGLONG len)
{
    typedef BOOL (WINAPI *P)(HANDLE, LONGLONG); K228(P, "SetFileValidData"); typedef LONG (NTAPI *QF)(HANDLE, PVOID, PVOID, ULONG, ULONG);
    QF q = (QF)rexl_proc("NTDLL.DLL", "NtQueryInformationFile"); struct { ULONG_PTR a, b; } io; ACCESS_MASK acc = 0;
    if (f) return f(h, len);
    (void)len;
    if (!h || h == INVALID_HANDLE_VALUE || GetFileType(h) != FILE_TYPE_DISK) return no228(ERROR_INVALID_HANDLE);
    if (!nine228() && q && q(h, &io, &acc, sizeof acc, 8 /* FileAccessInformation */) >= 0 && !(acc & FILE_WRITE_DATA)) return no228(ERROR_ACCESS_DENIED);
    return no228(ERROR_PRIVILEGE_NOT_HELD);
}
