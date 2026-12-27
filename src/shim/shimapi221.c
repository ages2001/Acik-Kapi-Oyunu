/*
 * shimapi221.c - RetroExtender shim, batch 221: environment variables that are missing, and ones that are empty
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   kernel32  GetEnvironmentVariableA/W SetEnvironmentVariableA/W
 *
 * Measured on Windows NT 3.1 (Wine's environ test, src/test/vztest.c, and a
 * program without RetroExtender):
 *   - GetEnvironmentVariable of a variable that is not there gives 0 and leaves
 *     the last error as it was, where later systems have ERROR_ENVVAR_NOT_FOUND
 *     (since when was not measured; NT 3.5 and 3.51 get the same functions).
 *     Programs tell a missing variable from an empty one that way (.NET's,
 *     Go's and Qt's getenv: "0 and the error is not ERROR_ENVVAR_NOT_FOUND"
 *     means empty) and took every one for set and empty;
 *   - SetEnvironmentVariable(name, "") removes the variable; later systems keep
 *     it with an empty value, for the process and for those it starts.
 *
 * Both are read from and written into the process's own block (process
 * parameters + 48h, the same from NT 3.1 to today), under the loader's lock for
 * it.  NT 3.1 keeps the block in the ANSI code page (measured), NT 3.5 and later
 * in Unicode.  Where the block is not what it should be the system's functions
 * answer.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif

#if defined(__WATCOMC__) && !defined(_WIN64)
void *teb221_(void);
#pragma aux teb221_ = "mov eax, fs:[18h]" value [eax] modify exact [eax];
#define TEB221() teb221_()
#else
#define TEB221() ((void *)NtCurrentTeb())
#endif

typedef void (WINAPI *PLK221)(void);
static PLK221 g_lk221, g_ul221; static int g_ok221 = -1;
static WCHAR **slot221(void)
{
#if defined(_WIN64)
    return NULL;
#else
    BYTE *p = *(BYTE **)((BYTE *)TEB221() + 0x30);
    if (!p || (p = *(BYTE **)(p + 0x10)) == NULL) return NULL;
    return (WCHAR **)(p + 0x48);
#endif
}
/* Windows NT before 4.0, and the block begins like the ANSI one the system
 * hands out.  1: in Unicode; 2: it is that one (NT 3.1); 0: leave it alone */
static int on221(void)
{
    if (g_ok221 < 0) {
        DWORD v = GetVersion(), e = GetLastError(); int ok = 0;
        if (!(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3) {
            typedef LPCH (WINAPI *P)(void); P g = (P)rexl_proc("KERNEL32.DLL", "GetEnvironmentStrings"); WCHAR **s = slot221(); char *a = g ? g() : NULL; int i;
            g_lk221 = (PLK221)rexl_proc("NTDLL.DLL", "RtlAcquirePebLock"); g_ul221 = (PLK221)rexl_proc("NTDLL.DLL", "RtlReleasePebLock");
            ok = g_lk221 && g_ul221 && a && s && !IsBadReadPtr(s, 4) && *s && !IsBadReadPtr(*s, 16);
            if (ok && (char *)*s == a) ok = 2;
            for (i = 0; ok == 1 && i < 8 && a[i] && (BYTE)a[i] < 128; i++) if ((*s)[i] != (WCHAR)a[i]) ok = 0;
        }
        g_ok221 = ok; SetLastError(e);
    }
    return g_ok221;
}
static WCHAR up221(WCHAR c) { return (WCHAR)(c >= 'a' && c <= 'z' ? c - 32 : c < 128 ? c : (WCHAR)(ULONG_PTR)CharUpperW((LPWSTR)(ULONG_PTR)c)); }
/* the value of a name in the block; NULL: not there.  Inside the lock. */
static WCHAR *find221(const WCHAR *name)
{
    WCHAR *p = *slot221(); int i;
    for (; *p; p += lstrlenW(p) + 1) {
        for (i = 0; name[i] && up221(p[i]) == up221(name[i]); i++) ;
        if (!name[i] && i && p[i] == '=') return p + i + 1;
    }
    return NULL;
}
/* the same in NT 3.1's block */
static char up221a(char c) { return (char)(c >= 'a' && c <= 'z' ? c - 32 : (BYTE)c < 128 ? c : (char)(ULONG_PTR)CharUpperA((LPSTR)(ULONG_PTR)(BYTE)c)); }
static char *find221a(const char *name)
{
    char *p = *(char **)slot221(); int i;
    for (; *p; p += lstrlenA(p) + 1) {
        for (i = 0; name[i] && up221a(p[i]) == up221a(name[i]); i++) ;
        if (!name[i] && i && p[i] == '=') return p + i + 1;
    }
    return NULL;
}
static char *ansi221(const WCHAR *w)
{
    int n = WideCharToMultiByte(CP_ACP, 0, w, -1, NULL, 0, NULL, NULL); char *a = n > 0 ? (char *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)n) : NULL;
    if (a) WideCharToMultiByte(CP_ACP, 0, w, -1, a, n, NULL, NULL);
    return a;
}
static DWORD none221(void) { SetLastError(ERROR_ENVVAR_NOT_FOUND); return 0; }
REXAPI DWORD WINAPI rex_GetEnvironmentVariableW(LPCWSTR name, LPWSTR buf, DWORD n)
{
    WCHAR *v; DWORD r = 0;
    if (!on221()) return (GetEnvironmentVariableW)(name, buf, n);
    if (name && on221() == 2) {
        char *a = ansi221(name), *q; int L;
        if (!a) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return 0; }
        g_lk221();
        if ((q = find221a(a)) != NULL) {
            L = lstrlenA(q); r = L ? (DWORD)MultiByteToWideChar(CP_ACP, 0, q, L, NULL, 0) : 0;
            if (n > r && buf) { if (L) MultiByteToWideChar(CP_ACP, 0, q, L, buf, (int)r); buf[r] = 0; }
            else r++;
        }
        g_ul221(); HeapFree(GetProcessHeap(), 0, a);
        return q ? r : none221();
    }
    if (name) {
        g_lk221();
        if ((v = find221(name)) != NULL) { r = (DWORD)lstrlenW(v); if (n > r && buf) memcpy(buf, v, (r + 1) * sizeof(WCHAR)); else r++; }
        g_ul221();
        if (v) return r;
    }
    SetLastError(ERROR_ENVVAR_NOT_FOUND);
    return 0;
}
REXAPI DWORD WINAPI rex_GetEnvironmentVariableA(LPCSTR name, LPSTR buf, DWORD n)
{
    WCHAR w[256], *q = w, *v; DWORD r = 0; int L; char c;
    if (!on221()) return (GetEnvironmentVariableA)(name, buf, n);
    if (name && on221() == 2) {
        char *a;
        g_lk221();
        if ((a = find221a(name)) != NULL) { r = (DWORD)lstrlenA(a); if (n > r && buf) memcpy(buf, a, r + 1); else r++; }
        g_ul221();
        return a ? r : none221();
    }
    if (name) {
        L = MultiByteToWideChar(CP_ACP, 0, name, -1, NULL, 0);
        if (L > 256 && (q = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)L * sizeof(WCHAR))) == NULL) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return 0; }
        q[0] = 0; MultiByteToWideChar(CP_ACP, 0, name, -1, q, L);
        g_lk221();
        if ((v = find221(q)) != NULL) {
            L = lstrlenW(v); r = L ? (DWORD)WideCharToMultiByte(CP_ACP, 0, v, L, NULL, 0, NULL, NULL) : 0;
            if (n > r && buf) { if (L) WideCharToMultiByte(CP_ACP, 0, v, L, buf, (int)r, NULL, NULL); buf[r] = 0; }
            else r++;
        }
        g_ul221(); c = v != NULL;
        if (q != w) HeapFree(GetProcessHeap(), 0, q);
        if (c) return r;
    }
    SetLastError(ERROR_ENVVAR_NOT_FOUND);
    return 0;
}
BOOL WINAPI rex_SetEnvironmentVariableA(LPCSTR name, LPCSTR val);
/* an empty value: the system makes room for one character, which is then taken out again */
REXAPI BOOL WINAPI rex_SetEnvironmentVariableW(LPCWSTR name, LPCWSTR val)
{
    WCHAR *v, *p; BOOL r;
    if (!on221() || !name || !*name || !val || *val) return (SetEnvironmentVariableW)(name, val);
    if (on221() == 2) {
        char *a = ansi221(name);
        if (!a) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
        r = rex_SetEnvironmentVariableA(a, ""); HeapFree(GetProcessHeap(), 0, a);
        return r;
    }
    g_lk221();                                                                       /* (a thread that has the lock may take it again) */
    r = (SetEnvironmentVariableW)(name, L"x");
    if (r && (v = find221(name)) != NULL && v[0] == 'x' && !v[1]) {
        for (p = v + 1; *p || p[1]; p++) ;                                           /* p: the end of the last entry; behind it the block's end */
        memmove(v, v + 1, (size_t)(p + 2 - (v + 1)) * sizeof(WCHAR));
    }
    g_ul221();
    return r;
}
REXAPI BOOL WINAPI rex_SetEnvironmentVariableA(LPCSTR name, LPCSTR val)
{
    WCHAR w[256], *q = w; int L; BOOL r;
    if (!on221() || !name || !*name || !val || *val) return (SetEnvironmentVariableA)(name, val);
    if (on221() == 2) {
        char *v, *p;
        g_lk221();
        r = (SetEnvironmentVariableA)(name, "x");
        if (r && (v = find221a(name)) != NULL && v[0] == 'x' && !v[1]) {
            for (p = v + 1; *p || p[1]; p++) ;
            memmove(v, v + 1, (size_t)(p + 2 - (v + 1)));
        }
        g_ul221();
        return r;
    }
    L = MultiByteToWideChar(CP_ACP, 0, name, -1, NULL, 0);
    if (L > 256 && (q = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)L * sizeof(WCHAR))) == NULL) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
    q[0] = 0; MultiByteToWideChar(CP_ACP, 0, name, -1, q, L);
    r = rex_SetEnvironmentVariableW(q, L"");
    if (q != w) HeapFree(GetProcessHeap(), 0, q);
    return r;
}
