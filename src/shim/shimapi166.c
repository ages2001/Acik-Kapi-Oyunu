/*
 * shimapi166.c - RetroExtender shim, batch 166: dates, times, locales and
 *                language names where a system has only part of the functions
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   kernel32  IsValidLocale IsValidLocaleName
 *             GetDateFormatA / W GetTimeFormatA / W
 *             EnumTimeFormatsEx GetCalendarInfoEx EnumCalendarInfoExEx
 *             GetNLSVersion(Ex) FindNLSString(Ex)
 *             VerLanguageNameA / W (before Vista they are VERSION.DLL's)
 *
 * Windows NT 3.1's KERNEL32 has GetLocaleInfoW, GetDateFormatW and
 * GetTimeFormatW but not the A forms.  Asked for those, every locale except
 * US English looked as if it were missing (Office 2007's Spanish and French
 * packages were refused, ERROR_INSTALL_LANGUAGE_UNSUPPORTED), and dates came
 * out as MM/DD/YYYY whatever format was asked for.  The W forms of NT 3.x do
 * not know the later flags (year and month, reading order, the ANSI code
 * page's use): what they say is done here, the rest is the system's.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#define REXAPI
static FARPROC sys166(const char *dll, const char *fn)
{
    HMODULE m = GetModuleHandleA(dll);
    if (!m) m = rexsh_host_lib(dll);
    return m ? GetProcAddress(m, fn) : NULL;
}
LCID rexsh_lcid_map(LCID l);                                         /* shimapi83.c */
LCID WINAPI rex_LocaleNameToLCID(LPCWSTR name, DWORD flags);         /* shimapi2.c */
int WINAPI rex_GetLocaleInfoW(LCID lc, LCTYPE t, LPWSTR out, int cch);  /* shimapi33.c */
int WINAPI rex_GetLocaleInfoA(LCID lc, LCTYPE t, LPSTR out, int cch);
int WINAPI rex_GetCalendarInfoW(LCID l, DWORD cal, DWORD type, LPWSTR out, int n, DWORD *v);   /* shimapi162.c */
static LCID lcid166(LPCWSTR name) { LCID l = name ? rex_LocaleNameToLCID(name, 0) : 0; return l ? l : LOCALE_USER_DEFAULT; }

/* ---- locales ---------------------------------------------------------------- */
/* (a locale the system has the data of counts as installed) */
REXAPI BOOL WINAPI rex_IsValidLocale(LCID l, DWORD f)
{
    typedef BOOL (WINAPI *P)(LCID, DWORD); P s = (P)sys166("KERNEL32.DLL", "IsValidLocale");
    WCHAR w[16]; DWORD e = GetLastError(); BOOL r;
    if (s) return s(l, f);
    r = rex_GetLocaleInfoW(l, LOCALE_ILANGUAGE, w, 16) > 0;
    SetLastError(e);
    return r;
}
REXAPI BOOL WINAPI rex_IsValidLocaleName(LPCWSTR n)
{
    typedef BOOL (WINAPI *P)(LPCWSTR); P s = (P)sys166("KERNEL32.DLL", "IsValidLocaleName"); LCID l;
    if (s) return s(n);
    if (!n) return FALSE;
    if (!*n) return TRUE;                               /* the invariant locale */
    l = rex_LocaleNameToLCID(n, 0);
    return l && rex_IsValidLocale(l, 2 /* LCID_SUPPORTED */);
}

/* ---- dates and times -------------------------------------------------------- */
#define ALTCAL_  0x4UL
#define YEARMON_ 0x8UL
#define LTR_     0x10UL
#define RTL_     0x20UL
#define AUTOL_   0x40UL
#define MONDAY_  0x80UL
#define CPACP_   0x40000000UL
typedef int (WINAPI *DTW166)(LCID, DWORD, const SYSTEMTIME *, LPCWSTR, LPWSTR, int);
typedef int (WINAPI *DTA166)(LCID, DWORD, const SYSTEMTIME *, LPCSTR, LPSTR, int);
/* a picture with quoted text ("HH':'mm"): NT 3.1 stops at the first quote.  The text is taken over, each part between goes to the system */
static int quoted166(LPCWSTR fmt) { for (; fmt && *fmt; fmt++) if (*fmt == '\'') return sys166("KERNEL32.DLL", "GetTimeFormatA") == NULL; return 0; }
static int parts166(DTW166 s, LCID l, DWORD f, const SYSTEMTIME *t, LPCWSTR fmt, LPWSTR out, int n)
{
    WCHAR o[512], seg[128]; int k = 0, i, r; SYSTEMTIME now;
    if (!t) { GetLocalTime(&now); t = &now; }
    while (*fmt && k < 500) {
        if (*fmt == '\'') {
            for (fmt++; *fmt && k < 500; fmt++) if (*fmt != '\'') o[k++] = *fmt; else if (fmt[1] == '\'') o[k++] = *fmt++; else break;
            if (*fmt) fmt++;
            continue;
        }
        for (i = 0; *fmt && *fmt != '\'' && i < 127; ) seg[i++] = *fmt++;
        seg[i] = 0;
        r = s(l, f, t, seg, o + k, 511 - k);
        if (!r) return 0;
        k += r - 1;                                      /* (the end counts) */
    }
    o[k++] = 0;
    if (!n) return k;
    if (n < k || !out) { SetLastError(n < k ? ERROR_INSUFFICIENT_BUFFER : ERROR_INVALID_PARAMETER); return 0; }
    memcpy(out, o, k * sizeof(WCHAR));
    return k;
}
static int fmtw166(int time, LCID l, DWORD f, const SYSTEMTIME *t, LPCWSTR fmt, LPWSTR out, int n)
{
    DTW166 s = (DTW166)sys166("KERNEL32.DLL", time ? "GetTimeFormatW" : "GetDateFormatW"); WCHAR pic[80]; int r; DWORD e, f2; LCID l2;
    if (!s) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return 0; }
    if (quoted166(fmt)) return parts166(s, rexsh_lcid_map(l), f & ~(CPACP_ | (time ? 0 : ALTCAL_ | LTR_ | RTL_ | AUTOL_)), t, fmt, out, n);
    r = s(l, f, t, fmt, out, n);
    if (r || ((e = GetLastError()) != ERROR_INVALID_FLAGS && e != ERROR_INVALID_PARAMETER)) return r;
    /* a flag or a locale newer than the system? */
    l2 = rexsh_lcid_map(l); f2 = f & ~CPACP_;
    if (!time) {
        f2 &= ~(ALTCAL_ | LTR_ | RTL_ | AUTOL_);
        if (!fmt && (f2 & (YEARMON_ | MONDAY_))) {
            if (!rex_GetLocaleInfoW(l2, (f2 & YEARMON_ ? 0x1006 : 0x78 /* LOCALE_SYEARMONTH, LOCALE_SMONTHDAY */) | (f2 & LOCALE_NOUSEROVERRIDE), pic, 80)) lstrcpyW(pic, f2 & YEARMON_ ? L"MMMM yyyy" : L"MMMM d");
            f2 &= ~(YEARMON_ | MONDAY_ | LOCALE_NOUSEROVERRIDE); fmt = pic;                      /* (with a format given that flag is an error) */
        }
    }
    if (l2 == l && f2 == f) { SetLastError(e); return 0; }
    return s(l2, f2, t, fmt, out, n);
}
static int fmta166(int time, LCID l, DWORD f, const SYSTEMTIME *t, LPCSTR fmt, LPSTR out, int n)
{
    DTA166 s = (DTA166)sys166("KERNEL32.DLL", time ? "GetTimeFormatA" : "GetDateFormatA"); WCHAR wf[256], wo[256]; int r;
    if (s) return s(l, f, t, fmt, out, n);
    if (fmt && !MultiByteToWideChar(CP_ACP, 0, fmt, -1, wf, 256)) return 0;
    r = fmtw166(time, l, f, t, fmt ? wf : NULL, wo, 256);
    return r ? WideCharToMultiByte(CP_ACP, 0, wo, -1, n ? out : NULL, n, NULL, NULL) : 0;
}
REXAPI int WINAPI rex_GetDateFormatW(LCID l, DWORD f, const SYSTEMTIME *t, LPCWSTR fmt, LPWSTR out, int n) { return fmtw166(0, l, f, t, fmt, out, n); }
REXAPI int WINAPI rex_GetTimeFormatW(LCID l, DWORD f, const SYSTEMTIME *t, LPCWSTR fmt, LPWSTR out, int n) { return fmtw166(1, l, f, t, fmt, out, n); }
REXAPI int WINAPI rex_GetDateFormatA(LCID l, DWORD f, const SYSTEMTIME *t, LPCSTR fmt, LPSTR out, int n) { return fmta166(0, l, f, t, fmt, out, n); }
REXAPI int WINAPI rex_GetTimeFormatA(LCID l, DWORD f, const SYSTEMTIME *t, LPCSTR fmt, LPSTR out, int n) { return fmta166(1, l, f, t, fmt, out, n); }
REXAPI int WINAPI rex_GetDateFormatEx(LPCWSTR loc, DWORD f, const SYSTEMTIME *t, LPCWSTR fmt, LPWSTR out, int n, LPCWSTR cal) { (void)cal; return fmtw166(0, lcid166(loc), f, t, fmt, out, n); }
REXAPI int WINAPI rex_GetTimeFormatEx(LPCWSTR loc, DWORD f, const SYSTEMTIME *t, LPCWSTR fmt, LPWSTR out, int n) { return fmtw166(1, lcid166(loc), f, t, fmt, out, n); }

/* the locale's own format (a system has no other list before Windows 95 / NT 3.5) */
REXAPI BOOL WINAPI rex_EnumTimeFormatsEx(BOOL (CALLBACK *fn)(LPWSTR, LPARAM), LPCWSTR loc, DWORD f, LPARAM lp)
{
    typedef BOOL (WINAPI *P)(BOOL (CALLBACK *)(LPWSTR, LPARAM), LPCWSTR, DWORD, LPARAM); P s = (P)sys166("KERNEL32.DLL", "EnumTimeFormatsEx"); WCHAR b[80];
    if (s) return s(fn, loc, f, lp);
    if (!fn) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (!rex_GetLocaleInfoW(lcid166(loc), (f & 2) ? 0x79 /* LOCALE_SSHORTTIME */ : LOCALE_STIMEFORMAT, b, 80) && !rex_GetLocaleInfoW(lcid166(loc), LOCALE_STIMEFORMAT, b, 80)) return FALSE;
    fn(b, lp);
    return TRUE;
}
REXAPI int WINAPI rex_GetCalendarInfoEx(LPCWSTR loc, DWORD cal, LPCWSTR res, DWORD type, LPWSTR out, int n, DWORD *v)
{ (void)res; return rex_GetCalendarInfoW(lcid166(loc), cal, type, out, n, v); }
REXAPI BOOL WINAPI rex_EnumCalendarInfoExEx(BOOL (CALLBACK *fn)(LPWSTR, DWORD, LPWSTR, LPARAM), LPCWSTR loc, DWORD cal, LPCWSTR res, DWORD type, LPARAM lp)
{
    WCHAR b[128]; (void)res;
    if (!fn) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (cal == 0xFFFFFFFFUL) cal = 1;                   /* all calendars: Gregorian */
    if (!rex_GetCalendarInfoW(lcid166(loc), cal, type, b, 128, NULL)) return FALSE;
    fn(b, cal, NULL, lp);
    return TRUE;
}

/* ---- comparing -------------------------------------------------------------- */
/* the version of the sorting tables: they are the system's, so its version is theirs */
REXAPI BOOL WINAPI rex_GetNLSVersion(DWORD func, LCID l, DWORD *vi)
{
    typedef BOOL (WINAPI *P)(DWORD, LCID, DWORD *); P s = (P)sys166("KERNEL32.DLL", "GetNLSVersion"); DWORD v = GetVersion();
    if (s) return s(func, l, vi);
    if (!vi || vi[0] < 12 || func != 1 /* COMPARE_STRING */) { SetLastError(vi && vi[0] < 12 ? ERROR_INSUFFICIENT_BUFFER : func != 1 ? ERROR_INVALID_FLAGS : ERROR_INVALID_PARAMETER); return FALSE; }
    vi[1] = vi[2] = ((DWORD)LOBYTE(LOWORD(v)) << 16) | ((DWORD)HIBYTE(LOWORD(v)) << 8);
    if (vi[0] >= 32) { vi[3] = l; memset(vi + 4, 0, 16); }
    return TRUE;
}
REXAPI BOOL WINAPI rex_GetNLSVersionEx(DWORD func, LPCWSTR loc, DWORD *vi)
{
    typedef BOOL (WINAPI *P)(DWORD, LPCWSTR, DWORD *); P s = (P)sys166("KERNEL32.DLL", "GetNLSVersionEx");
    return s ? s(func, loc, vi) : rex_GetNLSVersion(func, lcid166(loc), vi);
}
#define FSTART_ 0x100000UL
#define FEND_   0x200000UL
#define FFIRST_ 0x400000UL
#define FLAST_  0x800000UL
int WINAPI rex_CompareStringW(LCID l, DWORD f, LPCWSTR a, int na, LPCWSTR b, int nb);          /* shimapi12.c / shimapi83.c */
static int len166(LPCWSTR s, int n) { return n < 0 ? lstrlenW(s) : n; }
/* does the value stand at s?  The length it has there is the value's own, unless signs are ignored or written differently */
static int at166(LCID l, DWORD f, LPCWSTR s, int rest, LPCWSTR v, int nv, int whole)
{
    int k, lim = rest < nv * 3 ? rest : nv * 3;
    if (whole) return rest && rex_CompareStringW(l, f, s, rest, v, nv) == 2 ? rest : -1;
    if (rest >= nv && rex_CompareStringW(l, f, s, nv, v, nv) == 2) return nv;
    if (!(f & (NORM_IGNORENONSPACE | NORM_IGNORESYMBOLS | 0x20UL))) return -1;
    for (k = lim; k > 0; k--) if (k != nv && rex_CompareStringW(l, f, s, k, v, nv) == 2) return k;
    return -1;
}
REXAPI int WINAPI rex_FindNLSString(LCID l, DWORD f, LPCWSTR s, int ns, LPCWSTR v, int nv, int *found)
{
    typedef int (WINAPI *P)(LCID, DWORD, LPCWSTR, int, LPCWSTR, int, int *); P sy = (P)sys166("KERNEL32.DLL", "FindNLSString"); DWORD how = f & 0xF00000UL; int i, k;
    if (sy) return sy(l, f, s, ns, v, nv, found);
    if (!s || !v || ns < -1 || nv < -1) { SetLastError(ERROR_INVALID_PARAMETER); return -1; }
    if (how != FSTART_ && how != FEND_ && how != FFIRST_ && how != FLAST_) { SetLastError(ERROR_INVALID_FLAGS); return -1; }
    ns = len166(s, ns); nv = len166(v, nv); f &= ~0xF00000UL; SetLastError(0);
    if (!nv) { if (found) *found = 0; return how == FEND_ || how == FLAST_ ? ns : 0; }
    if (how == FFIRST_ || how == FSTART_) {
        for (i = 0; i < (how == FSTART_ ? (ns > 0) : ns); i++) if ((k = at166(l, f, s + i, ns - i, v, nv, 0)) >= 0) { if (found) *found = k; return i; }
    } else for (i = ns - 1; i >= 0; i--) {
        if (how == FEND_ && ns - i > nv * 3) break;
        if ((k = at166(l, f, s + i, ns - i, v, nv, how == FEND_)) >= 0) { if (found) *found = k; return i; }
    }
    SetLastError(0);
    return -1;
}
REXAPI int WINAPI rex_FindNLSStringEx(LPCWSTR loc, DWORD f, LPCWSTR s, int ns, LPCWSTR v, int nv, int *found, void *vi, void *res, LPARAM sort)
{ (void)vi; (void)res; (void)sort; return rex_FindNLSString(loc && !*loc ? 0x007F : lcid166(loc), f, s, ns, v, nv, found); }

/* ---- names of languages ----------------------------------------------------- */
REXAPI DWORD WINAPI rex_VerLanguageNameA(DWORD l, LPSTR out, DWORD n)
{
    typedef DWORD (WINAPI *P)(DWORD, LPSTR, DWORD); P s = (P)sys166("KERNEL32.DLL", "VerLanguageNameA"); int r;
    if (!s) s = (P)sys166("VERSION.DLL", "VerLanguageNameA");
    if (s) return s(l, out, n);
    r = rex_GetLocaleInfoA(l & 0xFFFF, LOCALE_SLANGUAGE, out, (int)n);
    return r > 0 ? (DWORD)r - 1 : 0;
}
REXAPI DWORD WINAPI rex_VerLanguageNameW(DWORD l, LPWSTR out, DWORD n)
{
    typedef DWORD (WINAPI *P)(DWORD, LPWSTR, DWORD); P s = (P)sys166("KERNEL32.DLL", "VerLanguageNameW"); int r;
    if (!s) s = (P)sys166("VERSION.DLL", "VerLanguageNameW");
    if (s) return s(l, out, n);
    r = rex_GetLocaleInfoW(l & 0xFFFF, LOCALE_SLANGUAGE, out, (int)n);
    return r > 0 ? (DWORD)r - 1 : 0;
}
