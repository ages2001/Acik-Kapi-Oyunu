/*
 * shimapi212.c - RetroExtender shim, batch 212: atoms as later Windows answers
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   kernel32  AddAtomA/W FindAtomA/W GlobalAddAtomA/W GlobalFindAtomA/W
 *             GetAtomNameA/W GlobalGetAtomNameA/W
 *
 * Measured on Windows NT 3.1 with Wine 11's kernel32:atom (22 failures): a name
 * of more than 255 letters is taken; a buffer too small gives a part of the
 * name and its length as if that were all, where later Windows answer 0 with
 * ERROR_MORE_DATA (the ANSI functions) - a program that makes its buffer larger
 * until the name fits went on with half of one; atom 0 sets no error.
 * Takes over there (rexfix.h).
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif
#define ISNAME(s) (((ULONG_PTR)(s) >> 16) != 0)

static int longa212(LPCSTR s) { if (!ISNAME(s) || lstrlenA(s) <= 255) return 0; SetLastError(ERROR_INVALID_PARAMETER); return 1; }
static int longw212(LPCWSTR s) { if (!ISNAME(s) || lstrlenW(s) <= 255) return 0; SetLastError(ERROR_INVALID_PARAMETER); return 1; }
#define NAME212(fn) \
REXAPI ATOM WINAPI rex_##fn##A(LPCSTR s) { return longa212(s) ? (ATOM)0 : fn##A(s); } \
REXAPI ATOM WINAPI rex_##fn##W(LPCWSTR s) { return longw212(s) ? (ATOM)0 : fn##W(s); }
NAME212(AddAtom)
NAME212(FindAtom)
NAME212(GlobalAddAtom)
NAME212(GlobalFindAtom)

static UINT geta212(ATOM a, LPSTR b, int n, UINT (WINAPI *get)(ATOM, LPSTR, int))
{
    char t[300]; UINT k; int i;
    if (n <= 0) { SetLastError(ERROR_MORE_DATA); return 0; }
    if (!a) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    k = get(a, t, sizeof t); if (!k) return 0;
    for (i = 0; i < n - 1 && i < (int)k; i++) b[i] = t[i];
    b[i] = 0;
    if ((int)k >= n) { SetLastError(ERROR_MORE_DATA); return 0; }
    return k;
}
REXAPI UINT WINAPI rex_GetAtomNameA(ATOM a, LPSTR b, int n) { return geta212(a, b, n, GetAtomNameA); }
REXAPI UINT WINAPI rex_GlobalGetAtomNameA(ATOM a, LPSTR b, int n) { return geta212(a, b, n, GlobalGetAtomNameA); }
/* The wide ones cut the name: a local atom's to n - 1 letters and an end, a
 * global one's to n letters without. */
REXAPI UINT WINAPI rex_GetAtomNameW(ATOM a, LPWSTR b, int n)
{
    WCHAR t[300]; UINT k; int i;
    if (n <= 0) { SetLastError(ERROR_MORE_DATA); return 0; }
    if (!a) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    k = GetAtomNameW(a, t, 300); if (!k) return 0;
    for (i = 0; i < n - 1 && i < (int)k; i++) b[i] = t[i];
    b[i] = 0;
    if ((int)k >= n) SetLastError(ERROR_INSUFFICIENT_BUFFER);
    return (UINT)i;
}
REXAPI UINT WINAPI rex_GlobalGetAtomNameW(ATOM a, LPWSTR b, int n)
{
    WCHAR t[300]; UINT k; int i;
    if (n <= 0) { SetLastError(ERROR_MORE_DATA); return 0; }
    if (!a) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    k = GlobalGetAtomNameW(a, t, 300); if (!k) return 0;
    for (i = 0; i < n && i < (int)k; i++) b[i] = t[i];
    if (i < n) b[i] = 0;
    return (UINT)i;
}
