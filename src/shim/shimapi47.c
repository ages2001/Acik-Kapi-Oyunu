/*
 * shimapi47.c - RetroExtender shim: ANSI string, path and registry helpers
 *               of SHLWAPI, and BuildExplicitAccessWithName
 * by ages2001
 *
 * SHLWAPI came with Internet Explorer 4: Windows 95 and Windows NT 3.x / 4.0
 * without it have none, and the copy of Windows 98 (first edition) lacks
 * functions of later versions (SHCopyKeyA, StrToInt64ExA - read from its
 * export table).  BOOTICE asks all of these through GetProcAddress once its
 * packed image is unpacked in memory, so REXCORE finds them here.
 *
 *   shlwapi   PathCombineA PathRemoveFileSpecA StrStrA StrStrIA StrStrW
 *             StrToIntA StrToIntW (StrToInt64Ex: shimapi49.c)
 *             SHDeleteKeyA SHCopyKeyA
 *   advapi32  BuildExplicitAccessWithNameA BuildExplicitAccessWithNameW
 *             (Windows 95 / NT 3.1 have no access-control helpers)
 *
 * The ANSI functions step through double-byte characters with CharNextA,
 * as the system's own do, so a trail byte that looks like a backslash is
 * never taken for one.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#define REXAPI

/* ---- paths ---------------------------------------------------------------- */
REXAPI BOOL WINAPI rex_PathRemoveFileSpecA(LPSTR p)
{
    LPSTR s, last = NULL;
    if (!p || !*p) return FALSE;
    for (s = p; *s; s = CharNextA(s)) if (*s == '\\' || *s == '/') last = s;
    if (!last) { if (p[0] && p[1] == ':') { if (p[2]) { p[2] = 0; return TRUE; } return FALSE; } p[0] = 0; return TRUE; }
    if (last == p) { if (p[1]) { p[1] = 0; return TRUE; } return FALSE; }            /* "\x" -> "\" */
    if (last == p + 2 && p[1] == ':') { if (p[3]) { p[3] = 0; return TRUE; } return FALSE; }   /* "C:\x" */
    if (last == p + 1 && p[0] == '\\') { if (p[2]) { p[2] = 0; return TRUE; } return FALSE; } /* "\\" */
    *last = 0;
    return TRUE;
}

/* PathCombineA: "dir" + "file", "." and ".." taken out; a file that starts
 * at a root ("\x", "C:...") stands alone.  The result fits MAX_PATH or the
 * call fails with an empty buffer. */
REXAPI LPSTR WINAPI rex_PathCombineA(LPSTR d, LPCSTR dir, LPCSTR f)
{
    char t[MAX_PATH], b[MAX_PATH]; int o = 0, i = 0, root, L;
    if (!d) return NULL;
    if (!dir && !f) { d[0] = 0; return NULL; }
    t[0] = 0;
    if (f && (f[0] == '\\' || (f[0] && f[1] == ':'))) {
        if (lstrlenA(f) >= MAX_PATH) { d[0] = 0; return NULL; }
        lstrcpyA(t, f);
    } else {
        if (dir) { if (lstrlenA(dir) >= MAX_PATH) { d[0] = 0; return NULL; } lstrcpyA(t, dir); }
        if (f && *f) {
            while (*f == '\\') f++;
            L = lstrlenA(t);
            if (L && *CharPrevA(t, t + L) != '\\') { if (L + 1 >= MAX_PATH) { d[0] = 0; return NULL; } t[L++] = '\\'; t[L] = 0; }
            if (L + lstrlenA(f) >= MAX_PATH) { d[0] = 0; return NULL; }
            lstrcpyA(t + L, f);
        }
    }
    /* canonicalize */
    if (t[0] == '\\' && t[1] == '\\') { b[o++] = '\\'; b[o++] = '\\'; i = 2; }
    else {
        if (t[0] && t[1] == ':') { b[o++] = t[0]; b[o++] = ':'; i = 2; }
        if (t[i] == '\\') { b[o++] = '\\'; i++; }
    }
    root = o;
    while (t[i]) {
        int st = i, k;
        while (t[i] && t[i] != '\\') i = (int)(CharNextA(t + i) - t);
        k = i - st;
        if (k == 1 && t[st] == '.') { }
        else if (k == 2 && t[st] == '.' && t[st + 1] == '.') {
            if (o > root) { o--; while (o > root && b[o - 1] != '\\') o--; }
        } else {
            if (o + k + 1 >= MAX_PATH) { d[0] = 0; return NULL; }
            memcpy(b + o, t + st, k); o += k;
            if (t[i] == '\\') b[o++] = '\\';
        }
        if (t[i] == '\\') i++;
    }
    L = lstrlenA(t);
    if (o > root && b[o - 1] == '\\' && L && t[L - 1] != '\\') o--;
    if (!o) b[o++] = '\\';
    b[o] = 0;
    lstrcpyA(d, b);
    return d;
}

/* ---- strings ---------------------------------------------------------------- */
static int up50(int c)
{ return (int)(BYTE)(ULONG_PTR)CharUpperA((LPSTR)(ULONG_PTR)(BYTE)c); }

static LPSTR find50(LPCSTR h, LPCSTR n, int ci)
{
    int L;
    if (!h || !n) return NULL;
    L = lstrlenA(n);
    for (; *h; h = CharNextA(h)) {
        int i;
        if (ci) { for (i = 0; i < L && h[i] && up50((BYTE)h[i]) == up50((BYTE)n[i]); i++) ; }
        else    { for (i = 0; i < L && h[i] == n[i]; i++) ; }
        if (i == L) return (LPSTR)h;
    }
    return NULL;
}
REXAPI LPSTR WINAPI rex_StrStrA(LPCSTR h, LPCSTR n)  { return find50(h, n, 0); }
REXAPI LPSTR WINAPI rex_StrStrIA(LPCSTR h, LPCSTR n) { return find50(h, n, 1); }
REXAPI LPWSTR WINAPI rex_StrStrW(LPCWSTR h, LPCWSTR n)
{
    int L = 0;
    if (!h || !n) return NULL;
    while (n[L]) L++;
    for (; *h; h++) {
        int i;
        for (i = 0; i < L && h[i] == n[i]; i++) ;
        if (i == L) return (LPWSTR)h;
    }
    return NULL;
}

/* the number parser (as StrToInt64Ex: leading blanks, a sign, decimal digits - or, with
 * STIF_SUPPORT_HEX, "0x" and hexadecimal digits.  TRUE when a number was
 * there; the value stops at the first other character). */
#define STIF_SUPPORT_HEX_50 1
static BOOL toi64(const void *s, int wide, DWORD flags, LONGLONG *out)
{
    const BYTE *a = (const BYTE *)s; const WCHAR *w = (const WCHAR *)s; int i = 0, neg = 0, got = 0;
    ULONGLONG v = 0;
#define CH(k) (wide ? (unsigned)w[k] : (unsigned)a[k])
    if (out) *out = 0;
    if (!s) return FALSE;
    while (CH(i) == ' ' || CH(i) == '\t' || CH(i) == '\n' || CH(i) == '\r') i++;
    if (CH(i) == '-') { neg = 1; i++; } else if (CH(i) == '+') i++;
    if ((flags & STIF_SUPPORT_HEX_50) && CH(i) == '0' && (CH(i + 1) == 'x' || CH(i + 1) == 'X')) {
        unsigned c; i += 2;
        for (;;) {
            c = CH(i);
            if (c >= '0' && c <= '9') c -= '0';
            else if (c >= 'a' && c <= 'f') c = c - 'a' + 10;
            else if (c >= 'A' && c <= 'F') c = c - 'A' + 10;
            else break;
            v = v * 16 + c; got = 1; i++;
        }
    } else {
        while (CH(i) >= '0' && CH(i) <= '9') { v = v * 10 + (CH(i) - '0'); got = 1; i++; }
    }
#undef CH
    if (!got) return FALSE;
    if (out) *out = neg ? -(LONGLONG)v : (LONGLONG)v;
    return TRUE;
}
/* StrToInt: no blanks skipped, decimal only, 0 when there is no number */
REXAPI int WINAPI rex_StrToIntA(LPCSTR s)
{
    LONGLONG v; if (!s || *s == ' ' || *s == '\t') return 0;
    return toi64(s, 0, 0, &v) ? (int)v : 0;
}
REXAPI int WINAPI rex_StrToIntW(LPCWSTR s)
{
    LONGLONG v; if (!s || *s == ' ' || *s == '\t') return 0;
    return toi64(s, 1, 0, &v) ? (int)v : 0;
}

/* ---- registry ----------------------------------------------------------------
 * SHDeleteKey deletes a key with everything below it (Windows NT's
 * RegDeleteKey refuses a key that has subkeys; Windows 9x's does it all).
 * SHCopyKey copies the values and the subkeys of src\sub into dst. */
REXAPI DWORD WINAPI rex_SHDeleteKeyA(HKEY k, LPCSTR sub)
{
    HKEY h; LONG r; char name[MAX_PATH]; DWORD n;
    r = RegOpenKeyExA(k, sub, 0, KEY_ALL_ACCESS, &h);
    if (r != ERROR_SUCCESS) return (DWORD)r;
    for (;;) {                                  /* always the first: the list shrinks */
        n = sizeof name;
        if (RegEnumKeyExA(h, 0, name, &n, NULL, NULL, NULL, NULL) != ERROR_SUCCESS) break;
        r = (LONG)rex_SHDeleteKeyA(h, name);
        if (r != ERROR_SUCCESS) { RegCloseKey(h); return (DWORD)r; }
    }
    RegCloseKey(h);
    return (DWORD)RegDeleteKeyA(k, sub);
}
static DWORD copy50(HKEY s, HKEY d, int depth)
{
    DWORD i, nn, nd, type, r = ERROR_SUCCESS; char name[MAX_PATH]; BYTE *data; HKEY cs, cd;
    if (depth > 64) return ERROR_BADKEY;
    data = (BYTE *)HeapAlloc(GetProcessHeap(), 0, 0x10000);
    if (!data) return ERROR_NOT_ENOUGH_MEMORY;
    for (i = 0;; i++) {
        nn = sizeof name; nd = 0x10000;
        r = (DWORD)RegEnumValueA(s, i, name, &nn, NULL, &type, data, &nd);
        if (r == ERROR_NO_MORE_ITEMS) { r = ERROR_SUCCESS; break; }
        if (r != ERROR_SUCCESS) break;
        r = (DWORD)RegSetValueExA(d, name, 0, type, data, nd);
        if (r != ERROR_SUCCESS) break;
    }
    HeapFree(GetProcessHeap(), 0, data);
    for (i = 0; r == ERROR_SUCCESS; i++) {
        nn = sizeof name;
        r = (DWORD)RegEnumKeyExA(s, i, name, &nn, NULL, NULL, NULL, NULL);
        if (r == ERROR_NO_MORE_ITEMS) { r = ERROR_SUCCESS; break; }
        if (r != ERROR_SUCCESS) break;
        if ((r = (DWORD)RegOpenKeyExA(s, name, 0, KEY_READ, &cs)) != ERROR_SUCCESS) break;
        r = (DWORD)RegCreateKeyExA(d, name, 0, NULL, 0, KEY_ALL_ACCESS, NULL, &cd, NULL);
        if (r == ERROR_SUCCESS) { r = copy50(cs, cd, depth + 1); RegCloseKey(cd); }
        RegCloseKey(cs);
    }
    return r;
}
REXAPI DWORD WINAPI rex_SHCopyKeyA(HKEY src, LPCSTR sub, HKEY dst, DWORD reserved)
{
    HKEY s = src; DWORD r;
    (void)reserved;
    if (!src || !dst) return ERROR_INVALID_PARAMETER;
    if (sub && *sub && (r = (DWORD)RegOpenKeyExA(src, sub, 0, KEY_READ, &s)) != ERROR_SUCCESS) return r;
    r = copy50(s, dst, 0);
    if (s != src) RegCloseKey(s);
    return r;
}

/* BuildExplicitAccessWithNameA/W: shimapi48.c */
