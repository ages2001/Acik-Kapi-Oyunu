/*
 * shimapi184.c - RetroExtender shim: section names and structures of
 *                profile (.INI) files
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * GetPrivateProfileSectionNames and Get / WritePrivateProfileStruct came with
 * Windows 95 / NT 4.0 (measured on NT 3.1: not exported; Notepad++'s
 * converter plug-in reads the sections of its converter.ini with the first).
 *
 * GetPrivateProfileSectionNames: the names as a double-NUL list; a buffer
 *   that is too small is filled and the result is its size - 2.
 * The structures are a line of hexadecimal digits: the bytes and then the
 *   low byte of their sum.  Reading fails with ERROR_BAD_LENGTH when the line
 *   holds another number of bytes and with ERROR_INVALID_DATA when the sum is
 *   wrong; writing without data removes the key.
 *
 * They go through REXSHIM's profile functions (shimapi72.c), so UTF-16 files
 * and long names on FAT are read as there.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"

#define REXAPI

DWORD WINAPI rex_GetPrivateProfileStringW(LPCWSTR sec, LPCWSTR key, LPCWSTR def, LPWSTR out, DWORD size, LPCWSTR file);
DWORD WINAPI rex_GetPrivateProfileStringA(LPCSTR sec, LPCSTR key, LPCSTR def, LPSTR out, DWORD size, LPCSTR file);
BOOL  WINAPI rex_WritePrivateProfileStringW(LPCWSTR sec, LPCWSTR key, LPCWSTR val, LPCWSTR file);
BOOL  WINAPI rex_WritePrivateProfileStringA(LPCSTR sec, LPCSTR key, LPCSTR val, LPCSTR file);

/* a double-NUL list that does not fit ends in two NULs and answers size - 2 */
REXAPI DWORD WINAPI rex_GetPrivateProfileSectionNamesW(LPWSTR out, DWORD size, LPCWSTR file)
{
    DWORD r;
    if (!out || !size) return 0;
    if (size == 1) { out[0] = 0; return 0; }
    out[0] = out[1] = 0;
    r = rex_GetPrivateProfileStringW(NULL, NULL, L"", out, size, file);
    if (r >= size - 2) { r = size - 2; out[size - 2] = out[size - 1] = 0; }
    else out[r + (r && out[r - 1] ? 1 : 0)] = 0;
    return r;
}
REXAPI DWORD WINAPI rex_GetPrivateProfileSectionNamesA(LPSTR out, DWORD size, LPCSTR file)
{
    DWORD r;
    if (!out || !size) return 0;
    if (size == 1) { out[0] = 0; return 0; }
    out[0] = out[1] = 0;
    r = rex_GetPrivateProfileStringA(NULL, NULL, "", out, size, file);
    if (r >= size - 2) { r = size - 2; out[size - 2] = out[size - 1] = 0; }
    else out[r + (r && out[r - 1] ? 1 : 0)] = 0;
    return r;
}

static int hex184(int c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; }
/* the digits of a line (narrow or wide, st = 1 or 2 bytes each) as len bytes and their sum */
static BOOL parse184(const void *line, int st, DWORD n, void *buf, UINT len)
{
    const BYTE *p = (const BYTE *)line; BYTE *b = (BYTE *)buf, sum = 0; DWORD i;
    if (n != ((DWORD)len + 1) * 2) { SetLastError(ERROR_BAD_LENGTH); return FALSE; }
    for (i = 0; i <= len; i++) {
        int h = hex184(st == 2 ? *(const WCHAR *)(p + 4 * i) : p[2 * i]), l = hex184(st == 2 ? *(const WCHAR *)(p + 4 * i + 2) : p[2 * i + 1]);
        if (h < 0 || l < 0) { SetLastError(ERROR_INVALID_DATA); return FALSE; }
        if (i < len) { b[i] = (BYTE)(h * 16 + l); sum = (BYTE)(sum + b[i]); }
        else if ((BYTE)(h * 16 + l) != sum) { SetLastError(ERROR_INVALID_DATA); return FALSE; }
    }
    return TRUE;
}
static char *line184(const void *buf, UINT len)
{
    static const char D[] = "0123456789ABCDEF"; const BYTE *b = (const BYTE *)buf; BYTE sum = 0; UINT i;
    char *s = (char *)HeapAlloc(GetProcessHeap(), 0, (len + 1) * 2 + 1);
    if (!s) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return NULL; }
    for (i = 0; i < len; i++) { sum = (BYTE)(sum + b[i]); s[2 * i] = D[b[i] >> 4]; s[2 * i + 1] = D[b[i] & 15]; }
    s[2 * len] = D[sum >> 4]; s[2 * len + 1] = D[sum & 15]; s[2 * len + 2] = 0;
    return s;
}
REXAPI BOOL WINAPI rex_GetPrivateProfileStructW(LPCWSTR sec, LPCWSTR key, LPVOID buf, UINT len, LPCWSTR file)
{
    DWORD cap = (len + 1) * 2 + 4, n; WCHAR *w; BOOL ok;
    if (!sec || !key || !buf) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    w = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, cap * sizeof(WCHAR));
    if (!w) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
    n = rex_GetPrivateProfileStringW(sec, key, L"", w, cap, file);
    ok = parse184(w, 2, n, buf, len);
    HeapFree(GetProcessHeap(), 0, w);
    return ok;
}
REXAPI BOOL WINAPI rex_GetPrivateProfileStructA(LPCSTR sec, LPCSTR key, LPVOID buf, UINT len, LPCSTR file)
{
    DWORD cap = (len + 1) * 2 + 4, n; char *a; BOOL ok;
    if (!sec || !key || !buf) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    a = (char *)HeapAlloc(GetProcessHeap(), 0, cap);
    if (!a) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
    n = rex_GetPrivateProfileStringA(sec, key, "", a, cap, file);
    ok = parse184(a, 1, n, buf, len);
    HeapFree(GetProcessHeap(), 0, a);
    return ok;
}
REXAPI BOOL WINAPI rex_WritePrivateProfileStructW(LPCWSTR sec, LPCWSTR key, LPVOID buf, UINT len, LPCWSTR file)
{
    char *s; WCHAR *w; UINT i; BOOL ok;
    if (!sec || !key || !buf) return rex_WritePrivateProfileStringW(sec, key, NULL, file);
    s = line184(buf, len);
    if (!s) return FALSE;
    w = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, ((len + 1) * 2 + 1) * sizeof(WCHAR));
    if (!w) { HeapFree(GetProcessHeap(), 0, s); SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
    for (i = 0; i <= (len + 1) * 2; i++) w[i] = (WCHAR)(BYTE)s[i];
    ok = rex_WritePrivateProfileStringW(sec, key, w, file);
    HeapFree(GetProcessHeap(), 0, w); HeapFree(GetProcessHeap(), 0, s);
    return ok;
}
REXAPI BOOL WINAPI rex_WritePrivateProfileStructA(LPCSTR sec, LPCSTR key, LPVOID buf, UINT len, LPCSTR file)
{
    char *s; BOOL ok;
    if (!sec || !key || !buf) return rex_WritePrivateProfileStringA(sec, key, NULL, file);
    s = line184(buf, len);
    if (!s) return FALSE;
    ok = rex_WritePrivateProfileStringA(sec, key, s, file);
    HeapFree(GetProcessHeap(), 0, s);
    return ok;
}
