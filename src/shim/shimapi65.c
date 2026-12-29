/*
 * shimapi65.c - RetroExtender shim, batch 65: languages and countries (REXNLS.DLL)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * The functions of Windows Vista and later that ask for a language by its name,
 * compare and map text by today's rules, tell of countries, bring Unicode text
 * into its composed form.  They used to be made from the older ones of the
 * system, which know 40 languages (NT 3.1) and the questions of 1993: whatever
 * they did not know failed or was approximated, NormalizeString and
 * IsNormalizedString only failed.  ROSRT\REXNLS.DLL (Wine 11.0's language
 * module, src/wine/rexnls.c) has all of it.
 *
 * Who answers:
 *   comparing, mapping, searching, normalization, names of languages, lists of
 *   languages, countries                      REXNLS
 *   what a language looks like (dates, numbers, money ...)
 *       the user's own and the system's       the system, with the user's settings
 *                                             as it understands them; REXNLS for
 *                                             what the system does not know
 *       another one, asked for by name        REXNLS (the systems of the nineties
 *                                             pay in marks and francs)
 *       another one, asked for by number      the system if it knows it, as before
 *       "no language", "Turkish" without a country      REXNLS
 *   Windows 95/98: their wide functions only fail, so REXNLS answers
 * Without the DLL everything is as it was: the functions of shimapi2.c,
 * shimapi9.c, shimapi162.c, shimapi166.c, shimapi181.c stay behind these.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif
int rexsh_home(char *out);                                              /* shimapi140.c: RetroExtender's folder */
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);

static int nt65(void) { return !(GetVersion() & 0x80000000UL); }
static HMODULE dll65(void)
{
    static HMODULE m; static LONG volatile done; char p[MAX_PATH + 20]; DWORD e;
    if (done) return m;
    e = GetLastError();
    if (!m) {
        HMODULE x = GetModuleHandleA("REXNLS.DLL");
        if (!x && rexsh_home(p)) { lstrcatA(p, "ROSRT\\REXNLS.DLL"); if (GetFileAttributesA(p) != 0xFFFFFFFFUL) x = LoadLibraryA(p); }
        if (!x) { char *q; if (GetModuleFileNameA(NULL, p, MAX_PATH)) { for (q = p + lstrlenA(p); q > p && q[-1] != '\\'; q--) ; lstrcpyA(q, "REXNLS.DLL"); if (GetFileAttributesA(p) != 0xFFFFFFFFUL) x = LoadLibraryA(p); } }
        if (!x) rexsh_trace("REXNLS.DLL cannot be loaded", NULL, GetLastError(), 0);
        m = x;
    }
    done = 1; SetLastError(e);
    return m;
}
static FARPROC fn65(const char *n) { HMODULE m = dll65(); return m ? GetProcAddress(m, n) : NULL; }
static BOOL no65(void) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return 0; }
#define GET65(T, n) static T f; static int asked; if (!asked) { f = (T)fn65(n); asked = 1; }

/* ---- REXNLS first, the older way without it ---- */
#define N65(ret, name, decl, args) \
    ret WINAPI rex_##name decl; \
    REXAPI ret WINAPI rexn_##name decl { typedef ret (WINAPI *P) decl; GET65(P, #name) return f ? f args : rex_##name args; }
/* ---- only there ---- */
#define O65(ret, name, decl, args) \
    REXAPI ret WINAPI rexn_##name decl { typedef ret (WINAPI *P) decl; GET65(P, #name) return f ? f args : (ret)no65(); }

N65(int, CompareStringEx, (LPCWSTR l, DWORD fl, LPCWSTR a, int na, LPCWSTR b, int nb, void *v, void *r, LPARAM p), (l, fl, a, na, b, nb, v, r, p))
N65(int, LCMapStringEx, (LPCWSTR l, DWORD fl, LPCWSTR s, int n, LPWSTR d, int dn, void *v, void *r, LPARAM p), (l, fl, s, n, d, dn, v, r, p))
N65(int, FindNLSString, (LCID l, DWORD fl, LPCWSTR s, int n, LPCWSTR v, int vn, LPINT found), (l, fl, s, n, v, vn, found))
N65(int, FindNLSStringEx, (LPCWSTR l, DWORD fl, LPCWSTR s, int n, LPCWSTR v, int vn, LPINT found, void *ver, void *r, LPARAM p), (l, fl, s, n, v, vn, found, ver, r, p))
N65(BOOL, GetStringTypeExW, (LCID l, DWORD t, LPCWSTR s, int n, LPWORD w), (l, t, s, n, w))
N65(BOOL, EnumCalendarInfoExEx, (void *cb, LPCWSTR l, DWORD cal, LPCWSTR r, DWORD t, LPARAM p), (cb, l, cal, r, t, p))
N65(BOOL, EnumTimeFormatsEx, (void *cb, LPCWSTR l, DWORD fl, LPARAM p), (cb, l, fl, p))
N65(BOOL, EnumSystemLocalesEx, (void *cb, DWORD fl, LPARAM p, void *r), (cb, fl, p, r))
N65(BOOL, EnumLanguageGroupLocalesW, (void *cb, DWORD g, DWORD fl, LONG_PTR p), (cb, g, fl, p))
N65(BOOL, EnumSystemLanguageGroupsW, (void *cb, DWORD fl, LONG_PTR p), (cb, fl, p))
N65(BOOL, IsValidLanguageGroup, (DWORD g, DWORD fl), (g, fl))
N65(BOOL, GetNLSVersion, (DWORD fn, LCID l, void *v), (fn, l, v))
N65(BOOL, GetNLSVersionEx, (DWORD fn, LPCWSTR l, void *v), (fn, l, v))
N65(int, GetSystemDefaultLocaleName, (LPWSTR o, int n), (o, n))
N65(int, GetUserDefaultLocaleName, (LPWSTR o, int n), (o, n))
N65(BOOL, IsValidLocaleName, (LPCWSTR l), (l))
N65(int, LCIDToLocaleName, (LCID l, LPWSTR o, int n, DWORD fl), (l, o, n, fl))
N65(LCID, LocaleNameToLCID, (LPCWSTR l, DWORD fl), (l, fl))
N65(int, ResolveLocaleName, (LPCWSTR l, LPWSTR o, int n), (l, o, n))
N65(int, IdnToAscii, (DWORD fl, LPCWSTR s, int n, LPWSTR d, int dn), (fl, s, n, d, dn))
N65(int, IdnToNameprepUnicode, (DWORD fl, LPCWSTR s, int n, LPWSTR d, int dn), (fl, s, n, d, dn))
N65(int, IdnToUnicode, (DWORD fl, LPCWSTR s, int n, LPWSTR d, int dn), (fl, s, n, d, dn))
N65(int, GetGeoInfoW, (LONG id, DWORD t, LPWSTR o, int n, LANGID l), (id, t, o, n, l))
N65(LONG, GetUserGeoID, (DWORD cls), (cls))
N65(BOOL, EnumDateFormatsExW, (void *cb, LCID l, DWORD fl), (cb, l, fl))
N65(BOOL, EnumCalendarInfoExW, (void *cb, LCID l, DWORD cal, DWORD t), (cb, l, cal, t))
/* CompareString and LCMapString with what the system refuses (error 87): a language that is not installed, and on NT 3.1 the
 * flags for kana and for the width of letters.  Measured on NT 3.1 (src/test/cmpflg.c): Visual Basic 6 compares texts with
 * language 1 and flags 30001h; every program with "Option Compare Text" ended with "Out of memory". */
static int refused65(LCID l, LPWSTR name)
{
    typedef int (WINAPI *PN)(LCID, LPWSTR, int, DWORD); static PN g; DWORD e = GetLastError();
    if (e != ERROR_INVALID_PARAMETER && e != ERROR_INVALID_FLAGS) return 0;
    if (!g) g = (PN)fn65("LCIDToLocaleName");
    if (g && g(l, name, 85, 0)) return 1;
    SetLastError(e); return 0;
}
int rexsh_cmp65(LCID l, DWORD fl, LPCWSTR a, int na, LPCWSTR b, int nb)
{
    typedef int (WINAPI *P)(LPCWSTR, DWORD, LPCWSTR, int, LPCWSTR, int, void *, void *, LPARAM); WCHAR n[85]; GET65(P, "CompareStringEx")
    return f && a && b && na >= -1 && nb >= -1 && refused65(l, n) ? f(n, fl, a, na, b, nb, NULL, NULL, 0) : 0;
}
int rexsh_map65(LCID l, DWORD fl, LPCWSTR s, int ns, LPWSTR d, int nd)
{
    typedef int (WINAPI *P)(LPCWSTR, DWORD, LPCWSTR, int, LPWSTR, int, void *, void *, LPARAM); WCHAR n[85]; GET65(P, "LCMapStringEx")
    return f && s && ns && nd >= 0 && refused65(l, n) ? f(n, fl, s, ns, d, nd, NULL, NULL, 0) : 0;
}
O65(int, FindStringOrdinal, (DWORD fl, LPCWSTR s, int n, LPCWSTR v, int vn, BOOL ic), (fl, s, n, v, vn, ic))
O65(BOOL, EnumDateFormatsExEx, (void *cb, LPCWSTR l, DWORD fl, LPARAM p), (cb, l, fl, p))
O65(BOOL, EnumSystemGeoID, (DWORD cls, LONG parent, void *cb), (cls, parent, cb))
O65(int, GetGeoInfoEx, (LPWSTR l, DWORD t, LPWSTR o, int n), (l, t, o, n))
O65(BOOL, SetUserGeoID, (LONG id), (id))
O65(int, GetUserDefaultGeoName, (LPWSTR o, int n), (o, n))
O65(BOOL, SetUserGeoName, (LPWSTR n), (n))
O65(BOOL, IsNLSDefinedString, (DWORD fn, DWORD fl, void *v, LPCWSTR s, int n), (fn, fl, v, s, n))
O65(DWORD, IsValidNLSVersion, (DWORD fn, LPCWSTR l, void *v), (fn, l, v))
O65(int, NormalizeString, (int form, LPCWSTR s, int n, LPWSTR d, int dn), (form, s, n, d, dn))
O65(BOOL, IsNormalizedString, (int form, LPCWSTR s, int n), (form, s, n))
O65(int, FoldStringW, (DWORD fl, LPCWSTR s, int n, LPWSTR d, int dn), (fl, s, n, d, dn))        /* (Windows 95/98: the system's own only fails) */

/* ---- the same in NTDLL (Windows Vista) ---- */
#define T65(name, decl, args) \
    REXAPI LONG WINAPI rexn_##name decl { typedef LONG (WINAPI *P) decl; GET65(P, #name) return f ? f args : (LONG)0xC0000002L /* STATUS_NOT_IMPLEMENTED */; }
T65(RtlNormalizeString, (ULONG form, LPCWSTR s, int n, LPWSTR d, PINT dn), (form, s, n, d, dn))
T65(RtlIsNormalizedString, (ULONG form, LPCWSTR s, int n, BOOLEAN *r), (form, s, n, r))
T65(RtlIdnToAscii, (DWORD fl, LPCWSTR s, int n, LPWSTR d, PINT dn), (fl, s, n, d, dn))
T65(RtlIdnToUnicode, (DWORD fl, LPCWSTR s, int n, LPWSTR d, PINT dn), (fl, s, n, d, dn))
T65(RtlIdnToNameprepUnicode, (DWORD fl, LPCWSTR s, int n, LPWSTR d, PINT dn), (fl, s, n, d, dn))
T65(RtlLocaleNameToLcid, (LPCWSTR l, LCID *id, ULONG fl), (l, id, fl))
T65(RtlLcidToLocaleName, (LCID l, PVOID name, ULONG fl, BOOLEAN make), (l, name, fl, make))
REXAPI BOOLEAN WINAPI rexn_RtlIsValidLocaleName(LPCWSTR l, ULONG fl) { typedef BOOLEAN (WINAPI *P)(LPCWSTR, ULONG); GET65(P, "RtlIsValidLocaleName") return f ? f(l, fl) : FALSE; }

/* ---- what a language looks like: the system's word first, where it has one ---- */
BOOL WINAPI rex_IsValidLocale(LCID l, DWORD fl);                                                      /* shimapi166.c: (NT 3.1 has none) */
static int asks65(LCID l, int byname)                                                              /* is the system asked first? */
{
    if (!nt65()) return 0;
    if (byname) return l == GetUserDefaultLCID() || l == GetSystemDefaultLCID();
    if (l == 0 || l == 0x400 || l == 0x800) return 1;                                              /* the user's, the system's */
    if ((l & 0xFFFF) == 0x7F || !((l >> 10) & 0x3F)) return 0;                                     /* none; one without a country */
    return rex_IsValidLocale(l, 1 /* LCID_INSTALLED */) != 0;
}
#define L65(name, decl, args, lcid, byname) \
    int WINAPI rex_##name decl; \
    REXAPI int WINAPI rexn_##name decl \
    { \
        typedef int (WINAPI *P) decl; DWORD e0 = GetLastError(), e; int r, ask = asks65(lcid, byname); GET65(P, #name) \
        if (ask || !f) { r = rex_##name args; if (r || !f) return r; e = GetLastError(); if (e == ERROR_INSUFFICIENT_BUFFER) return 0; SetLastError(e0); } \
        return f args; \
    }
L65(GetLocaleInfoEx, (LPCWSTR l, DWORD t, LPWSTR o, int n), (l, t, o, n), rexn_LocaleNameToLCID(l, 0), 1)
L65(GetLocaleInfoW, (LCID l, DWORD t, LPWSTR o, int n), (l, t, o, n), l, 0)
L65(GetCalendarInfoEx, (LPCWSTR l, DWORD cal, LPCWSTR r0, DWORD t, LPWSTR o, int n, LPDWORD v), (l, cal, r0, t, o, n, v), rexn_LocaleNameToLCID(l, 0), 1)
L65(GetCalendarInfoW, (LCID l, DWORD cal, DWORD t, LPWSTR o, int n, LPDWORD v), (l, cal, t, o, n, v), l, 0)
L65(GetDateFormatEx, (LPCWSTR l, DWORD fl, const SYSTEMTIME *t, LPCWSTR fmt, LPWSTR o, int n, LPCWSTR cal), (l, fl, t, fmt, o, n, cal), rexn_LocaleNameToLCID(l, 0), 1)
L65(GetDateFormatW, (LCID l, DWORD fl, const SYSTEMTIME *t, LPCWSTR fmt, LPWSTR o, int n), (l, fl, t, fmt, o, n), l, 0)
L65(GetTimeFormatEx, (LPCWSTR l, DWORD fl, const SYSTEMTIME *t, LPCWSTR fmt, LPWSTR o, int n), (l, fl, t, fmt, o, n), rexn_LocaleNameToLCID(l, 0), 1)
L65(GetTimeFormatW, (LCID l, DWORD fl, const SYSTEMTIME *t, LPCWSTR fmt, LPWSTR o, int n), (l, fl, t, fmt, o, n), l, 0)
L65(GetNumberFormatEx, (LPCWSTR l, DWORD fl, LPCWSTR v, const void *fmt, LPWSTR o, int n), (l, fl, v, fmt, o, n), rexn_LocaleNameToLCID(l, 0), 1)
L65(GetNumberFormatW, (LCID l, DWORD fl, LPCWSTR v, const void *fmt, LPWSTR o, int n), (l, fl, v, fmt, o, n), l, 0)
L65(GetCurrencyFormatEx, (LPCWSTR l, DWORD fl, LPCWSTR v, const void *fmt, LPWSTR o, int n), (l, fl, v, fmt, o, n), rexn_LocaleNameToLCID(l, 0), 1)
L65(GetCurrencyFormatW, (LCID l, DWORD fl, LPCWSTR v, const void *fmt, LPWSTR o, int n), (l, fl, v, fmt, o, n), l, 0)

/* the narrow form of a country's data */
REXAPI int WINAPI rexn_GetGeoInfoA(LONG id, DWORD t, LPSTR o, int n, LANGID l)
{
    WCHAR w[128]; int k = rexn_GetGeoInfoW(id, t, w, 128, l), m;
    if (!k) return 0;
    m = WideCharToMultiByte(CP_ACP, 0, w, k, NULL, 0, NULL, NULL);
    if (!o || !n) return m;
    if (n < m) { SetLastError(ERROR_INSUFFICIENT_BUFFER); WideCharToMultiByte(CP_ACP, 0, w, k, o, n, NULL, NULL); return 0; }
    return WideCharToMultiByte(CP_ACP, 0, w, k, o, n, NULL, NULL);
}
