/*
 * shimapi491.c - RetroExtender shim, batch 491: RtlExpandEnvironmentStrings
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * NTDLL of Windows Vista and later: the text and the buffer by their lengths in characters, no UNICODE_STRING, and any
 * environment block (NULL: the program's own).  A name between two % signs that is not there stays as it is.  A buffer that is too
 * small: STATUS_BUFFER_TOO_SMALL and the length that is needed, with the zero at the end.
 */
#include <windows.h>
#include "rex.h"
#ifndef REXAPI
#define REXAPI
#endif
LPWSTR WINAPI rex_GetEnvironmentStringsW(void); BOOL WINAPI rex_FreeEnvironmentStringsW(LPWSTR);      /* (NT 3.1 has neither) */
static WCHAR up491(WCHAR c) { return c >= 'a' && c <= 'z' ? (WCHAR)(c - 32) : c < 128 ? c : (WCHAR)(ULONG_PTR)CharUpperW((LPWSTR)(ULONG_PTR)c); }
/* the value of NAME (n characters) in a block of "name=value" */
static const WCHAR *find491(const WCHAR *e, const WCHAR *name, SIZE_T n)
{
    for (; *e; e += lstrlenW(e) + 1) {
        SIZE_T i; for (i = 0; i < n && e[i] && up491(e[i]) == up491(name[i]); i++) ;
        if (i == n && n && e[n] == '=') return e + n + 1;
    }
    return NULL;
}
REXAPI LONG WINAPI rex_RtlExpandEnvironmentStrings(PVOID env, const WCHAR *s, SIZE_T n, WCHAR *d, SIZE_T cap, SIZE_T *need)
{
    WCHAR *own = NULL; const WCHAR *e = (const WCHAR *)env, *v; SIZE_T i, j, k = 0;
    if (!e) e = own = rex_GetEnvironmentStringsW();
#define PUT491(c) { if (k < cap && d) d[k] = (c); k++; }
    for (i = 0; i < n; ) {
        if (s[i] == '%') {
            for (j = i + 1; j < n && s[j] != '%'; j++) ;
            if (j < n && e && (v = find491(e, s + i + 1, j - i - 1)) != NULL) { while (*v) { PUT491(*v) v++; } i = j + 1; continue; }
        }
        PUT491(s[i]) i++;
    }
    PUT491(0)
    if (own) rex_FreeEnvironmentStringsW(own);
    if (need) *need = k;
    return k > cap || !d ? (LONG)0xC0000023L /* STATUS_BUFFER_TOO_SMALL */ : 0;
}
