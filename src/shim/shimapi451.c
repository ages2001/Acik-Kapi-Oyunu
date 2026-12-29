/*
 * shimapi451.c - RetroExtender shim, batch 451: file names with two separators in a row on Windows 9x
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * The ANSI file functions of KERNEL32: "C:\\name" is looked for on a server there, Windows NT takes it for
 * "C:\name" (../common/rexsep.h; DBLSEP).  On Windows 9x the name is put right and the system's function
 * called; on Windows NT the call goes on to the function that stood here before.
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"
#include "rexsep.h"
#undef GetProcAddress
#define REXAPI
#define NINE (GetVersion() & 0x80000000UL)
static FARPROC k451(FARPROC *f, const char *n) { if (!*f) *f = GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), n); return *f; }
static const char *s451(const char *n, char *b)     /* b: MAX_PATH * 2 */
{
    int i;
    if (!rexsep_at(n) || (i = lstrlenA(n)) >= MAX_PATH * 2) return n;
    while (i >= 0) { b[i] = n[i]; i--; }
    return rexsep_one(b);
}
/* one name first, the rest as they are; old: the function for Windows NT */
#define ONE(ret, name, old, params, args9, args) \
    ret WINAPI old params; \
    REXAPI ret WINAPI rexs_##name params { static FARPROC f_; typedef ret (WINAPI *P) params; char b[MAX_PATH * 2]; if (!NINE) return old args; return ((P)k451(&f_, #name)) args9; }

ONE(DWORD, GetFileAttributesA, rex_GetFileAttributesA, (LPCSTR n), (s451(n, b)), (n))
ONE(BOOL, SetFileAttributesA, rex_SetFileAttributesA, (LPCSTR n, DWORD a), (s451(n, b), a), (n, a))
ONE(HANDLE, FindFirstFileA, rexd_FindFirstFileA, (LPCSTR n, LPWIN32_FIND_DATAA d), (s451(n, b), d), (n, d))
/* Windows' own files stay (shimapi460.c) */
int WINAPI rex_RexOsFile(int op, const char *s, const char *d, DWORD fl); int rexsh_osf_gone_a(const char *f); int rexsh_osf_new_a(const char *f, char *to); void rexsh_osf_opened_a(HANDLE h, const char *f, const char *prg); void rexsh_osf_ini(HANDLE h, const char *f);
BOOL WINAPI rex_DeleteFileA(LPCSTR n);
REXAPI BOOL WINAPI rexs_DeleteFileA(LPCSTR n)
{
    static FARPROC f_; typedef BOOL (WINAPI *P)(LPCSTR); char b[MAX_PATH * 2];
    if (!NINE) return rex_DeleteFileA(n);
    n = s451(n, b);
    return rex_RexOsFile(3, n, NULL, 0) > 0 ? TRUE : ((P)k451(&f_, "DeleteFileA"))(n);
}
ONE(BOOL, CreateDirectoryA, rex_CreateDirectoryA, (LPCSTR n, LPSECURITY_ATTRIBUTES s), (s451(n, b), s), (n, s))
ONE(BOOL, RemoveDirectoryA, rex_RemoveDirectoryA, (LPCSTR n), (s451(n, b)), (n))
ONE(BOOL, SetCurrentDirectoryA, rex_SetCurrentDirectoryA, (LPCSTR n), (s451(n, b)), (n))
ONE(UINT, GetTempFileNameA, rex_GetTempFileNameA, (LPCSTR n, LPCSTR p, UINT u, LPSTR o), (s451(n, b), p, u, o), (n, p, u, o))
ONE(DWORD, GetShortPathNameA, rex_GetShortPathNameA, (LPCSTR n, LPSTR o, DWORD c), (s451(n, b), o, c), (n, o, c))

HANDLE WINAPI rexd_CreateFileA(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
REXAPI HANDLE WINAPI rexs_CreateFileA(LPCSTR n, DWORD acc, DWORD sh, LPSECURITY_ATTRIBUTES sa, DWORD disp, DWORD fl, HANDLE t)
{
    static FARPROC f_; typedef HANDLE (WINAPI *P)(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE); char b[MAX_PATH * 2];
    if (!NINE) return rexd_CreateFileA(n, acc, sh, sa, disp, fl, t);
    n = s451(n, b);
    if ((n && n[0] == '\\' && n[1] == '\\' && (n[2] == '.' || n[2] == '?')) || (fl & FILE_FLAG_BACKUP_SEMANTICS)) return rexd_CreateFileA(n, acc, sh, sa, disp, fl, t);      /* devices, pipes, folders (shimapi26.c); as REXUNI's CreateFileW */
    if (n && (acc & (GENERIC_WRITE | GENERIC_ALL | FILE_WRITE_DATA))) {
        char to[MAX_PATH]; HANDLE h;
        if ((disp == CREATE_ALWAYS || disp == TRUNCATE_EXISTING || (disp != OPEN_EXISTING && rexsh_osf_gone_a(n))) && rexsh_osf_new_a(n, to)) {
            h = ((P)k451(&f_, "CreateFileA"))(to, acc, sh & ~4UL, sa, CREATE_ALWAYS, fl, t); rexsh_osf_opened_a(h, n, to);
            if (h != INVALID_HANDLE_VALUE) SetLastError(disp == CREATE_ALWAYS ? ERROR_ALREADY_EXISTS : 0);
            return h;
        }
        h = ((P)k451(&f_, "CreateFileA"))(n, acc, sh & ~4UL, sa, disp, fl, t); rexsh_osf_ini(h, n);
        return h;
    }
    return ((P)k451(&f_, "CreateFileA"))(n, acc, sh & ~4UL /* FILE_SHARE_DELETE: error 87 there */, sa, disp, fl, t);
}
BOOL WINAPI rex_CopyFileA(LPCSTR, LPCSTR, BOOL);
REXAPI BOOL WINAPI rexs_CopyFileA(LPCSTR a, LPCSTR c, BOOL no)
{
    static FARPROC f_; typedef BOOL (WINAPI *P)(LPCSTR, LPCSTR, BOOL); char b[MAX_PATH * 2], d[MAX_PATH * 2];
    if (!NINE) return rex_CopyFileA(a, c, no);
    a = s451(a, b); c = s451(c, d);
    if (!no || rexsh_osf_gone_a(c)) { int o = rex_RexOsFile(1, a, c, 0); if (o && c) return o > 0; }
    return ((P)k451(&f_, "CopyFileA"))(a, c, no);
}
BOOL WINAPI rex_MoveFileA(LPCSTR, LPCSTR);
REXAPI BOOL WINAPI rexs_MoveFileA(LPCSTR a, LPCSTR c)
{
    static FARPROC f_; typedef BOOL (WINAPI *P)(LPCSTR, LPCSTR); char b[MAX_PATH * 2], d[MAX_PATH * 2];
    if (!NINE) return rex_MoveFileA(a, c);
    a = s451(a, b); c = s451(c, d);
    if (c) { int o = rex_RexOsFile(2, a, c, 0); if (o) return o > 0; }
    return ((P)k451(&f_, "MoveFileA"))(a, c);
}
BOOL WINAPI rex_MoveFileExA(LPCSTR, LPCSTR, DWORD);
REXAPI BOOL WINAPI rexs_MoveFileExA(LPCSTR a, LPCSTR c, DWORD fl)
{
    char b[MAX_PATH * 2], d[MAX_PATH * 2];
    if (!NINE) return rex_MoveFileExA(a, c, fl);
    return rex_MoveFileExA(s451(a, b), s451(c, d), fl);
}
REXAPI DWORD WINAPI rexs_GetFullPathNameA(LPCSTR n, DWORD c, LPSTR o, LPSTR *part)
{
    static FARPROC f_; typedef DWORD (WINAPI *P)(LPCSTR, DWORD, LPSTR, LPSTR *); char b[MAX_PATH * 2];
    return ((P)k451(&f_, "GetFullPathNameA"))(NINE ? s451(n, b) : n, c, o, part);
}
