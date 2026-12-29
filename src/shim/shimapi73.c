/*
 * shimapi73.c - RetroExtender shim: comparing strings without regard to
 *               case on Windows NT 3.1
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * On Windows NT 3.1 a comparison that ignores case also ignores the
 * difference between a space, a tab, a carriage return and a line feed
 * (measured with SCTEST: lstrcmpiW(" ", "\r") = 0, CompareStringW with
 * NORM_IGNORECASE = CSTR_EQUAL, while the case-sensitive comparison tells
 * them apart).  Later systems do not.  Installer scripts walk a text one
 * character at a time with such a comparison (NSIS StrCmp is lstrcmpi;
 * InstallOptions.nsh's Nsis2Io turns "\r", "\n" and "\t" into escapes that
 * way): on NT 3.1 every blank of the Firefox 115 installer's welcome text
 * became "\r" and the page showed one word per line.
 *
 * lstrcmpiW / lstrcmpiA / CompareStringW (CompareStringA in shimapi12.c)
 * ask the system first.  Only when it calls two strings equal while
 * ignoring case are both put in lower case and compared again with case -
 * the comparison NT 3.1 gets right.  Strings that differ in case alone stay
 * equal; everything the system tells apart keeps the system's answer.
 * Bound only on hosts that fail the test (src/common/rexhost.h, rexh_cmp).
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
int rexsh_cmpia(LPCSTR a, LPCSTR b);            /* shimhost.h */
#define lstrcmpiA(a, b) rexsh_cmpia(a, b)

#define REXAPI

/* both strings in lower case, compared with the flags given (case counts);
 * CSTR_* as CompareStringW, 0 on failure */
int rexsh_cmp_fold_w(LCID lc, DWORD f, const WCHAR *a, int na, const WCHAR *b, int nb)
{
    WCHAR sa[128], sb[128], *pa = sa, *pb = sb; int r = 0;
    if (na < 0) na = lstrlenW(a);
    if (nb < 0) nb = lstrlenW(b);
    if (na > 127) pa = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (na + 1) * sizeof(WCHAR));
    if (nb > 127) pb = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (nb + 1) * sizeof(WCHAR));
    if (pa && pb) {
        memcpy(pa, a, na * sizeof(WCHAR)); pa[na] = 0;
        memcpy(pb, b, nb * sizeof(WCHAR)); pb[nb] = 0;
        if (na) CharLowerBuffW(pa, (DWORD)na);
        if (nb) CharLowerBuffW(pb, (DWORD)nb);
        r = CompareStringW(lc, f & ~(DWORD)NORM_IGNORECASE, pa, na, pb, nb);
    }
    if (pa && pa != sa) HeapFree(GetProcessHeap(), 0, pa);
    if (pb && pb != sb) HeapFree(GetProcessHeap(), 0, pb);
    return r;
}

LCID rexsh_lcid_map(LCID lc);           /* shimapi83.c: LOCALE_INVARIANT on older systems */
DWORD rexsh_cmpflags_map(DWORD f);
int rexsh_cmp65(LCID l, DWORD fl, LPCWSTR a, int na, LPCWSTR b, int nb);      /* shimapi65.c */
REXAPI int WINAPI rex_CompareStringW(LCID lc, DWORD f, LPCWSTR a, int na, LPCWSTR b, int nb)
{
    int r; LCID l0 = lc; DWORD f0 = f;
    lc = rexsh_lcid_map(lc); f = rexsh_cmpflags_map(f);
    r = CompareStringW(lc, f, a, na, b, nb);
    if (!r) return rexsh_cmp65(l0, f0, a, na, b, nb);
    if (r == 2 /* CSTR_EQUAL */ && (f & NORM_IGNORECASE) && a && b) {
        int c = rexsh_cmp_fold_w(lc, f, a, na, b, nb);
        if (c) r = c;
    }
    return r;
}
REXAPI int WINAPI rex_lstrcmpiW(LPCWSTR a, LPCWSTR b)
{
    int r = lstrcmpiW(a, b);
    if (r == 0 && a && b) {
        int c = rexsh_cmp_fold_w(GetUserDefaultLCID(), 0, a, -1, b, -1);
        if (c) r = c - 2;
    }
    return r;
}
REXAPI int WINAPI rex_lstrcmpiA(LPCSTR a, LPCSTR b)
{
    int r = (lstrcmpiA)(a, b);
    if (r == 0 && a && b && !(GetVersion() & 0x80000000UL)) {
        char sa[128], sb[128], *pa = sa, *pb = sb; int na = lstrlenA(a), nb = lstrlenA(b);
        if (na > 127) pa = (char *)HeapAlloc(GetProcessHeap(), 0, na + 1);
        if (nb > 127) pb = (char *)HeapAlloc(GetProcessHeap(), 0, nb + 1);
        if (pa && pb) {
            lstrcpyA(pa, a); lstrcpyA(pb, b);
            if (na) CharLowerBuffA(pa, (DWORD)na);
            if (nb) CharLowerBuffA(pb, (DWORD)nb);
            r = lstrcmpA(pa, pb);
        }
        if (pa && pa != sa) HeapFree(GetProcessHeap(), 0, pa);
        if (pb && pb != sb) HeapFree(GetProcessHeap(), 0, pb);
    }
    return r;
}

/* (rexh_cmp() in rexhost.h is the same test at install time) */
int rexsh_cmp_override(const char *name)
{
    static int old = -1;
    if (rexl_ncmp(name, "lstrcmpiW") && rexl_ncmp(name, "lstrcmpiA") && rexl_ncmp(name, "CompareStringW") && rexl_ncmp(name, "CompareStringA")) return 0;
    if (old < 0) old = !(GetVersion() & 0x80000000UL) && lstrcmpiA(" ", "\r") == 0;
    return old;
}
