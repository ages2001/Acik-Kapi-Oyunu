/*
 * shimapi219.c - RetroExtender shim, batch 219: long and short path names, the current folder
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   kernel32  GetLongPathNameA/W GetShortPathNameA/W GetCurrentDirectoryA/W
 *
 * A path is gone through name by name: each is looked up (with the long names
 * REXSHIM keeps on NT 3.1's FAT, shimapi90.c) and, as Wine's kernel32 path
 * test states it for the later systems:
 *   - separators, "." and ".." come back as they were given;
 *   - the long form of a name is given only for one that is a legal 8.3 name -
 *     a long name keeps the letters it was written with;
 *   - a name that is not there: ERROR_FILE_NOT_FOUND; "*" or "?" in the path:
 *     ERROR_INVALID_NAME; an empty path: ERROR_PATH_NOT_FOUND / ERROR_BAD_PATHNAME.
 * The root stays as written: "X:", "\\server\share", and each behind "\\?\".
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif
#define CAP219 1024
static DWORD no219(DWORD e) { SetLastError(e); return 0; }
static int nine219(void) { return (GetVersion() & 0x80000000UL) != 0; }
static void *mem219(size_t n) { return HeapAlloc(GetProcessHeap(), 0, n); }
static void free219(void *p) { DWORD e = GetLastError(); if (p) HeapFree(GetProcessHeap(), 0, p); SetLastError(e); }
HANDLE WINAPI rex_FindFirstFileW(LPCWSTR f, LPWIN32_FIND_DATAW d); BOOL WINAPI rex_FindClose(HANDLE h);            /* shimapi26.c / 90.c */

/* one name looked up: its long and its short form (short: empty where it is the same) */
static BOOL look219(const WCHAR *path, WCHAR *lng, WCHAR *sht)
{
    if (!nine219()) {
        WIN32_FIND_DATAW d; HANDLE h = rex_FindFirstFileW(path, &d);
        if (h == INVALID_HANDLE_VALUE) return FALSE;
        rex_FindClose(h); lstrcpyW(lng, d.cFileName); lstrcpyW(sht, d.cAlternateFileName);
    } else {
        char a[CAP219]; WIN32_FIND_DATAA d; HANDLE h;
        if (!WideCharToMultiByte(CP_ACP, 0, path, -1, a, sizeof a, NULL, NULL)) return FALSE;
        h = FindFirstFileA(a, &d); if (h == INVALID_HANDLE_VALUE) return FALSE;
        FindClose(h); MultiByteToWideChar(CP_ACP, 0, d.cFileName, -1, lng, MAX_PATH); MultiByteToWideChar(CP_ACP, 0, d.cAlternateFileName, -1, sht, 14);
    }
    return TRUE;
}
/* a name of eight and three characters DOS could have */
static int dos219(const WCHAR *n, int len)
{
    int i, dot = -1;
    if (len > 12) return 0;
    for (i = 0; i < len; i++) {
        WCHAR c = n[i];
        if (c == '.') { if (dot >= 0 || !i || i == len - 1) return 0; dot = i; continue; }
        if (c <= ' ' || c == '"' || c == '*' || c == '+' || c == ',' || c == ':' || c == ';' || c == '<' || c == '=' || c == '>' || c == '?' || c == '[' || c == ']' || c == '|') return 0;
    }
    return dot < 0 ? len <= 8 : dot <= 8 && len - dot - 1 <= 3;
}
static DWORD path219(LPCWSTR s, LPWSTR out, DWORD n, int sht)
{
    WCHAR *o, *q, *lng, al[16]; int len, i = 0, k = 0, p = 0, st, j, sl; DWORD r = 0;
    if (!s) return no219(ERROR_INVALID_PARAMETER);
    len = lstrlenW(s);
    if (!len) return no219(sht ? ERROR_BAD_PATHNAME : ERROR_PATH_NOT_FOUND);
    if (len >= CAP219 - 16) return no219(ERROR_FILENAME_EXCED_RANGE);
    o = (WCHAR *)mem219(CAP219 * 2 * sizeof(WCHAR) * 2 + 2 * MAX_PATH * sizeof(WCHAR)); if (!o) return no219(ERROR_NOT_ENOUGH_MEMORY);
    q = o + CAP219 * 2; lng = q + CAP219 * 2;                                              /* o: the answer, q: the path as it is looked up */
    /* the root */
    if (len >= 4 && s[0] == '\\' && s[1] == '\\' && (s[2] == '?' || s[2] == '.') && s[3] == '\\') { for (; i < 4; i++) o[k++] = s[i]; }
    if (i == 4 && len >= 8 && (s[4] | 32) == 'u' && (s[5] | 32) == 'n' && (s[6] | 32) == 'c' && s[7] == '\\') {
        for (; i < 8; i++) o[k++] = s[i]; q[p++] = '\\'; q[p++] = '\\';
        for (sl = 0; i < len && !((s[i] == '\\' || s[i] == '/') && ++sl == 2); i++) { o[k++] = s[i]; q[p++] = s[i]; }
    } else if (!i && len >= 2 && (s[0] == '\\' || s[0] == '/') && (s[1] == '\\' || s[1] == '/')) {
        for (sl = 0; i < len && !(i > 1 && (s[i] == '\\' || s[i] == '/') && ++sl == 2); i++) { o[k++] = s[i]; q[p++] = s[i]; }
    } else if (len >= i + 2 && s[i + 1] == ':') { for (j = 0; j < 2; j++, i++) { o[k++] = s[i]; q[p++] = s[i]; } }
    for (j = i; j < len; j++) if (s[j] == '*' || s[j] == '?') { free219(o); return no219(ERROR_INVALID_NAME); }
    while (i < len) {
        if (s[i] == '\\' || s[i] == '/') { o[k++] = s[i]; q[p++] = s[i]; i++; continue; }
        for (st = i; i < len && s[i] != '\\' && s[i] != '/'; i++) ;
        for (j = st; j < i; j++) q[p + j - st] = s[j];
        q[p + i - st] = 0;
        if (s[st] == '.' && (i - st == 1 || (i - st == 2 && s[st + 1] == '.'))) { for (j = st; j < i; j++) o[k++] = s[j]; p += i - st; continue; }
        al[0] = 0;
        if (!look219(q, lng, al)) { free219(o); return no219(ERROR_FILE_NOT_FOUND); }
        if (sht) { const WCHAR *a = al[0] ? al : lng; j = lstrlenW(a); if (k + j >= CAP219 * 2 - 2 || p + j >= CAP219 * 2 - 2) goto large; memcpy(o + k, a, (size_t)j * sizeof(WCHAR)); memcpy(q + p, a, (size_t)j * sizeof(WCHAR)); k += j; p += j; }
        else if (dos219(s + st, i - st)) { j = lstrlenW(lng); if (k + j >= CAP219 * 2 - 2) goto large; memcpy(o + k, lng, (size_t)j * sizeof(WCHAR)); k += j; p += i - st; }
        else { for (j = st; j < i; j++) o[k++] = s[j]; p += i - st; }
    }
    o[k] = 0;
    r = (DWORD)k + 1;
    if (r <= n && out) { memcpy(out, o, r * sizeof(WCHAR)); r--; }
    free219(o);
    return r;
large:
    free219(o);
    return no219(ERROR_FILENAME_EXCED_RANGE);
}
DWORD rexsh_pathname11(LPCWSTR s, LPWSTR l, DWORD n, int sht) { return path219(s, l, n, sht); }
static DWORD ansi219(LPCSTR s, LPSTR out, DWORD n, int sht)
{
    WCHAR *w, *x; DWORD r, k;
    if (!s) return no219(ERROR_INVALID_PARAMETER);
    w = (WCHAR *)mem219(CAP219 * 3 * sizeof(WCHAR)); if (!w) return no219(ERROR_NOT_ENOUGH_MEMORY);
    x = w + CAP219;
    if (!MultiByteToWideChar(CP_ACP, 0, s, -1, w, CAP219)) { free219(w); return no219(ERROR_FILENAME_EXCED_RANGE); }
    r = path219(w, x, CAP219 * 2, sht);
    if (r) {
        k = (DWORD)WideCharToMultiByte(CP_ACP, 0, x, -1, NULL, 0, NULL, NULL);
        if (k <= n && out) { WideCharToMultiByte(CP_ACP, 0, x, -1, out, (int)n, NULL, NULL); r = k - 1; } else r = k;
    }
    free219(w);
    return r;
}
#define K219(P, n) P f = (P)rexl_proc("KERNEL32.DLL", n)
typedef DWORD (WINAPI *PW219)(LPCWSTR, LPWSTR, DWORD); typedef DWORD (WINAPI *PA219)(LPCSTR, LPSTR, DWORD);
REXAPI DWORD WINAPI rex_GetLongPathNameW(LPCWSTR s, LPWSTR l, DWORD n) { K219(PW219, "GetLongPathNameW"); return f && !nine219() ? f(s, l, n) : path219(s, l, n, 0); }
REXAPI DWORD WINAPI rex_GetLongPathNameA(LPCSTR s, LPSTR l, DWORD n) { K219(PA219, "GetLongPathNameA"); return f ? f(s, l, n) : ansi219(s, l, n, 0); }
REXAPI DWORD WINAPI rex_GetShortPathNameW(LPCWSTR l, LPWSTR s, DWORD n) { K219(PW219, "GetShortPathNameW"); return f && !nine219() ? f(l, s, n) : path219(l, s, n, 1); }
REXAPI DWORD WINAPI rex_GetShortPathNameA(LPCSTR l, LPSTR s, DWORD n) { K219(PA219, "GetShortPathNameA"); return f ? f(l, s, n) : ansi219(l, s, n, 1); }

/* a buffer of 32768 characters and more: its bytes do not fit into 16 bits, and
 * the call fails on NT 3.1 (ERROR_MORE_DATA; measured with Wine's path test) */
/* Where RetroExtender keeps the long names (NT 3.1 on FAT, shimapi90.c) the system knows the short ones only, and gives
 * back "C:\\DATA\\VISUAL~1" for the "Visual Studio 2008" the program had set: its documents were there under two names,
 * and opened twice (Visual C# 2008 at a breakpoint).  The answer is the long name, as VFAT keeps it. */
int rexsh_lfn_active(void);
static int tilde219(LPCWSTR s) { for (; *s; s++) if (*s == '~') return 1; return 0; }
static DWORD here219(LPWSTR raw, LPWSTR lng)             /* both of CAP219 characters; the length of lng, 0: nothing to do */
{
    DWORD r;
    if (!rexsh_lfn_active()) return 0;
    r = (GetCurrentDirectoryW)(CAP219 - 1, raw);
    if (!r || r >= CAP219 - 1 || !tilde219(raw)) return 0;
    r = path219(raw, lng, CAP219, 0);
    return r && r < CAP219 ? r : 0;
}
REXAPI DWORD WINAPI rex_GetCurrentDirectoryW(DWORD n, LPWSTR b)
{
    WCHAR *w = rexsh_lfn_active() ? (WCHAR *)mem219(CAP219 * 2 * sizeof(WCHAR)) : NULL; DWORD r;
    if (w) {
        r = here219(w, w + CAP219);
        if (r) { if (r < n && b) memcpy(b, w + CAP219, (r + 1) * sizeof(WCHAR)); else r++; free219(w); return r; }
        free219(w);
    }
    return (GetCurrentDirectoryW)(n > 0x7FFE ? 0x7FFE : n, b);
}
REXAPI DWORD WINAPI rex_GetCurrentDirectoryA(DWORD n, LPSTR b)
{
    WCHAR *w = rexsh_lfn_active() ? (WCHAR *)mem219(CAP219 * 2 * sizeof(WCHAR)) : NULL; DWORD r;
    if (w) {
        r = here219(w, w + CAP219);
        if (r) {
            r = (DWORD)WideCharToMultiByte(CP_ACP, 0, w + CAP219, -1, NULL, 0, NULL, NULL);                    /* (with its zero) */
            if (r <= n && b) { WideCharToMultiByte(CP_ACP, 0, w + CAP219, -1, b, (int)n, NULL, NULL); r--; }
            free219(w); return r;
        }
        free219(w);
    }
    return (GetCurrentDirectoryA)(n > 0x7FFE ? 0x7FFE : n, b);
}
/* the same for a path that was made full with it: full (cap characters) begins with the short name of the directory.
 * The new length, or n as it was. */
DWORD rexsh_full_long(LPCWSTR given, LPWSTR full, DWORD n, DWORD cap)
{
    WCHAR *w; DWORD r, l; int i;
    if (!n || n >= cap || !given || !given[0] || given[0] == '\\' || given[0] == '/' || given[1] == ':' || !rexsh_lfn_active()) return n;
    w = (WCHAR *)mem219(CAP219 * 2 * sizeof(WCHAR)); if (!w) return n;
    r = here219(w, w + CAP219); l = r ? (DWORD)lstrlenW(w) : 0;
    for (i = 0; r && i < (int)l; i++) if (full[i] != w[i]) r = 0;
    if (r && (full[l] == 0 || full[l] == '\\') && n - l + r < cap) {
        memmove(full + r, full + l, (n - l + 1) * sizeof(WCHAR)); memcpy(full, w + CAP219, r * sizeof(WCHAR)); n = n - l + r;
    }
    free219(w);
    return n;
}
