/*
 * shimapi33.c - RetroExtender shim: locale names in GetLocaleInfo, and the
 *               preferred UI language lists (Vista)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * GetLocaleInfoW.  NT 3.1 answers ERROR_INVALID_PARAMETER for the LCTYPEs
 * that came later (measured with LCTEST: LOCALE_SISO639LANGNAME 0x59,
 * LOCALE_SISO3166CTRYNAME 0x5A, LOCALE_SNAME 0x5C and the
 * LOCALE_RETURN_NUMBER flag).  Chromium's UI language code
 * (GetUserDefaultUILanguage + GetLocaleInfoW(LOCALE_SISO639LANGNAME)) CHECKs
 * the result.  Where the host refuses such a query REXSHIM answers it from
 * the locale name table REXSHIM already has (shimapi2.c, LCIDToLocaleName):
 *   0x59  the language subtag ("en"),  0x5A  the region subtag ("US"),
 *   0x5C  the whole name ("en-US");
 *   LOCALE_RETURN_NUMBER: the host's string for the base LCTYPE, as a DWORD;
 *   the other later ones (default code pages, first day of the week, paper
 *   size, month and day, display names ...) from rexlocin.h (tools/
 *   mklocinf.py).  Measured on NT 3.1: it knows 0x01-0x57 and 0x1001-0x1003.
 *   Java asks for LOCALE_IDEFAULTANSICODEPAGE (0x1004) and, refused, called
 *   its encoding "Cp" and what the memory held behind that.
 * Everything the host answers itself stays the host's answer.  The binding
 * (src/common/rexhost.h, rexh_nls) is made from the same measurement on the
 * machine itself: only a host whose GetLocaleInfoW refuses 0x59 is routed here.
 *
 * Preferred UI languages.  Get{Thread,Process,User,System}PreferredUILanguages,
 * Set{Thread,Process}PreferredUILanguages, Get/SetThreadUILanguage: the
 * lists are built from GetUserDefaultUILanguage / GetSystemDefaultUILanguage
 * (REXSHIM's on hosts before Windows 2000) and from what the program set,
 * as MUI_LANGUAGE_NAME ("en-US") or MUI_LANGUAGE_ID ("0409") multi-strings.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#include "rexlocin.h"

#define REXAPI

LCID WINAPI rex_LocaleNameToLCID(LPCWSTR name, DWORD flags);                 /* shimapi2.c */
int WINAPI rex_LCIDToLocaleName(LCID lcid, LPWSTR out, int cch, DWORD flags);  /* shimapi2.c */

static FARPROC host33(const char *fn)
{   /* KERNEL32's own export, never REXSHIM's (which would recurse) */
    HMODULE k = GetModuleHandleA("KERNEL32.DLL"), self = GetModuleHandleA("REXSHIM.DLL");
    FARPROC f = k ? GetProcAddress(k, fn) : NULL;
    MEMORY_BASIC_INFORMATION mi;
    if (f && self && VirtualQuery((LPCVOID)f, &mi, sizeof mi) && mi.AllocationBase == (PVOID)self) return NULL;
    return f;
}
typedef int (WINAPI *GLIW33)(LCID, LCTYPE, LPWSTR, int);
typedef int (WINAPI *GLIA33)(LCID, LCTYPE, LPSTR, int);

/* the host refuses LOCALE_SISO639LANGNAME: measured, once */
static int nls_old33(void)
{
    static int r = -1;
    if (r < 0) {
        GLIW33 w = (GLIW33)host33("GetLocaleInfoW"); WCHAR b[16];
        r = !(GetVersion() & 0x80000000UL) && w && w(0x0409, 0x59, b, 16) == 0;
    }
    return r;
}
int rexsh_nls_override(LPCSTR n)
{
    return nls_old33() && (!rexl_ncmp(n, "GetLocaleInfoW") || !rexl_ncmp(n, "GetLocaleInfoA") ||       /* (and shimapi83.c) */
                           !rexl_ncmp(n, "GetDateFormatW") || !rexl_ncmp(n, "GetTimeFormatW"));     /* shimapi166.c */
}

static LCID lcid33(LCID l)
{
    if (l == LOCALE_USER_DEFAULT || l == 0) return GetUserDefaultLCID();
    if (l == LOCALE_SYSTEM_DEFAULT) return GetSystemDefaultLCID();
    return l;
}
static int put33(const WCHAR *s, int n, LPWSTR out, int cch)
{   /* n characters of s and a NUL; the GetLocaleInfo size rules */
    if (cch == 0) return n + 1;
    if (!out || cch < n + 1) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return 0; }
    memcpy(out, s, n * sizeof(WCHAR));
    out[n] = 0;
    return n + 1;
}
/* the later LCTYPEs from the table; -1: not one of them */
#define LI_NL (int)(sizeof LI_LCID / sizeof LI_LCID[0])
#define LI_NT (int)(sizeof LI_TYPE / sizeof LI_TYPE[0])
static int locinf33(LCID lc, LCTYPE base, LPWSTR out, int cch)
{
    WCHAR b[256]; int t, lo = 0, hi = LI_NL - 1, i = -1, n = 0; unsigned v; const unsigned char *p;
    for (t = 0; t < LI_NT && LI_TYPE[t] != base; t++) ;
    if (t == LI_NT) return -1;
    lc = lcid33(lc) & 0xFFFF;                           /* without the sort order */
    if ((lc & 0x3FF) == 0x7F) lc = 0x0409;              /* the invariant locale is English */
    while (lo <= hi) {
        i = (lo + hi) / 2;
        if (LI_LCID[i] == lc) break;
        if (LI_LCID[i] < lc) lo = i + 1; else hi = i - 1;
    }
    if (lo > hi) return -1;
    v = LI_VAL[LI_VALOFS[t] + (t < LI_NSMALL ? LI_B[t * LI_NL + i] : LI_W[(t - LI_NSMALL) * LI_NL + i])];
    if (v == 0xFFFF) return -1;
    for (p = LI_POOL + v; *p && n < 255; ) {
        if (*p < 0x80) b[n++] = *p++;
        else { b[n++] = (WCHAR)((p[0] & 0x3F) << 10 | (p[1] & 31) << 5 | (p[2] & 31)); p += 3; }
    }
    if (base == 0x58) {                                 /* LOCALE_FONTSIGNATURE: words, not a text */
        if (cch == 0) return n;
        if (!out || cch < n) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return 0; }
        memcpy(out, b, n * sizeof(WCHAR));
        return n;
    }
    return put33(b, n, out, cch);
}
static int isalpha33(WCHAR c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
static int isdigit33(WCHAR c) { return c >= '0' && c <= '9'; }

/* 0: no answer of REXSHIM's either (the host's error is restored) */
static int synth33(LCID lc, LCTYPE t, LPWSTR out, int cch)
{
    WCHAR nm[96]; int L, i, s, e, bs = -1, be = -1;
    LCTYPE base = t & ~(0x80000000UL | 0x40000000UL);   /* NOUSEROVERRIDE, USE_CP_ACP */
    if (base & 0x20000000UL) {                          /* LOCALE_RETURN_NUMBER */
        GLIW33 w = (GLIW33)host33("GetLocaleInfoW"); WCHAR b[32]; DWORD v = 0; int n;
        n = w ? w(lc, base & ~0x20000000UL, b, 32) : 0;
        if (n <= 1) n = locinf33(lc, base & ~0x20000000UL, b, 32);
        if (n <= 1) return 0;
        /* LOCALE_ILANGUAGE and LOCALE_IDEFAULTLANGUAGE are hexadecimal, the rest decimal */
        if ((base & 0xFFFF) == 0x01 || (base & 0xFFFF) == 0x09) {
            for (i = 0; i < n - 1; i++) {
                WCHAR c = b[i];
                int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
                if (d < 0) return 0;
                v = v * 16 + (DWORD)d;
            }
        } else
            for (i = 0; i < n - 1; i++) { if (!isdigit33(b[i])) return 0; v = v * 10 + (DWORD)(b[i] - '0'); }
        if (cch == 0) return 2;
        if (!out || cch < 2) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return 0; }
        memcpy(out, &v, sizeof v);
        return 2;                                       /* sizeof(DWORD) / sizeof(WCHAR) */
    }
    if (base != 0x59 && base != 0x5A && base != 0x5C) { L = locinf33(lc, base, out, cch); return L < 0 ? 0 : L; }
    lc = lcid33(lc);
    if ((lc & 0xFFFF) == 0x007F) {                      /* LOCALE_INVARIANT */
        if (base == 0x59) return put33(L"iv", 2, out, cch);
        if (base == 0x5A) return put33(L"IV", 2, out, cch);
        return put33(L"", 0, out, cch);
    }
    L = rex_LCIDToLocaleName(lc, nm, 96, 0);
    if (L <= 1) return 0;
    L--;                                                /* without the NUL */
    if (base == 0x5C) return put33(nm, L, out, cch);
    for (e = 0; e < L && nm[e] != '-' && nm[e] != '_'; e++) ;
    if (base == 0x59) return put33(nm, e, out, cch);
    /* the region: a later subtag of two letters or three digits */
    for (s = e + 1; s < L; s = e + 1) {
        for (e = s; e < L && nm[e] != '-' && nm[e] != '_'; e++) ;
        if ((e - s == 2 && isalpha33(nm[s]) && isalpha33(nm[s + 1])) ||
            (e - s == 3 && isdigit33(nm[s]) && isdigit33(nm[s + 1]) && isdigit33(nm[s + 2]))) { bs = s; be = e; }
    }
    if (bs < 0) return 0;
    {
        WCHAR r[4]; int n = be - bs;
        for (i = 0; i < n; i++) r[i] = (nm[bs + i] >= 'a' && nm[bs + i] <= 'z') ? (WCHAR)(nm[bs + i] - 32) : nm[bs + i];
        return put33(r, n, out, cch);
    }
}

REXAPI int WINAPI rex_GetLocaleInfoW(LCID lc, LCTYPE t, LPWSTR out, int cch)
{
    GLIW33 w = (GLIW33)host33("GetLocaleInfoW");
    DWORD err; int r;
    if (!w) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return 0; }
    r = w(lc, t, out, cch);
    if (r) return r;
    {   /* LOCALE_INVARIANT / custom locales the system does not know (shimapi83.c) */
        extern LCID rexsh_lcid_map(LCID l); LCID m = rexsh_lcid_map(lc);
        LCTYPE base = t & ~(0x80000000UL | 0x40000000UL | 0x20000000UL);
        if (m != lc && base != 0x59 && base != 0x5A && base != 0x5C) { r = w(m, t, out, cch); if (r) return r; }
    }
    err = GetLastError();
    if (err != ERROR_INVALID_PARAMETER && err != ERROR_INVALID_FLAGS) return 0;
    SetLastError(0);
    r = synth33(lc, t, out, cch);
    if (!r && !GetLastError()) SetLastError(err);
    return r;
}

REXAPI int WINAPI rex_GetLocaleInfoA(LCID lc, LCTYPE t, LPSTR out, int cch)
{
    GLIA33 a = (GLIA33)host33("GetLocaleInfoA");
    WCHAR buf[256]; int n, r;
    if (a) {
        extern LCID rexsh_lcid_map(LCID l);
        r = a(lc, t, out, cch);
        if (!r && rexsh_lcid_map(lc) != lc) r = a(rexsh_lcid_map(lc), t, out, cch);
        if (r || (GetLastError() != ERROR_INVALID_PARAMETER && GetLastError() != ERROR_INVALID_FLAGS)) return r;
    }
    if (t & 0x20000000UL) {                             /* LOCALE_RETURN_NUMBER: a DWORD */
        n = rex_GetLocaleInfoW(lc, t, (LPWSTR)out, cch / 2);
        return n * 2;
    }
    n = rex_GetLocaleInfoW(lc, t, buf, 256);
    if (!n) return 0;
    return WideCharToMultiByte(CP_ACP, 0, buf, n, out, cch, NULL, NULL);
}

/* ======================================================================== */
/*  Preferred UI language lists                                             */
/* ======================================================================== */
#define PUL_MAX 16
#define MUI_ID33     0x04
#define MUI_NAME33   0x08
#define MUI_SYS33    0x10   /* MUI_MERGE_SYSTEM_FALLBACK */
#define MUI_USER33   0x20   /* MUI_MERGE_USER_FALLBACK */

static LANGID g_pul_proc[PUL_MAX]; static int g_pul_procn;
static DWORD g_pul_tls = TLS_OUT_OF_INDEXES;
static CRITICAL_SECTION g_pul_cs; static LONG volatile g_pul_init;

static LONG volatile g_pul_tlsst;
static void pul_init(void)
{
    rexl_cs_once(&g_pul_init, &g_pul_cs);
    if (g_pul_tlsst != 2) {
        EnterCriticalSection(&g_pul_cs);
        if (g_pul_tlsst != 2) { g_pul_tls = TlsAlloc(); g_pul_tlsst = 2; }
        LeaveCriticalSection(&g_pul_cs);
    }
}
static LANGID pul_user(void)
{
    typedef LANGID (WINAPI *P)(void);
    DWORD e = GetLastError(); P f = (P)host33("GetUserDefaultUILanguage");
    SetLastError(e);                                    /* the lookup leaves no error behind */
    return f ? f() : LANGIDFROMLCID(GetUserDefaultLCID());
}
static LANGID pul_system(void)
{
    typedef LANGID (WINAPI *P)(void);
    DWORD e = GetLastError(); P f = (P)host33("GetSystemDefaultUILanguage");
    SetLastError(e);
    return f ? f() : LANGIDFROMLCID(GetSystemDefaultLCID());
}
static int pul_add(LANGID *l, int n, LANGID v)
{
    int i;
    if (!v || n >= PUL_MAX) return n;
    for (i = 0; i < n; i++) if (l[i] == v) return n;
    l[n] = v;
    return n + 1;
}
/* the multi-string: names or 4-digit hex ids, a NUL each, a NUL at the end */
static BOOL pul_out(DWORD fl, const LANGID *l, int n, PULONG num, PWSTR buf, PULONG cch)
{
    WCHAR tmp[PUL_MAX * 90]; ULONG pos = 0; int i, k = 0;
    static const char hx[] = "0123456789ABCDEF";
    if (!num || !cch) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if ((fl & MUI_ID33) && (fl & MUI_NAME33)) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    for (i = 0; i < n; i++) {
        if (fl & MUI_ID33) {
            int j;
            for (j = 0; j < 4; j++) tmp[pos + j] = (WCHAR)hx[(l[i] >> (12 - 4 * j)) & 15];
            tmp[pos + 4] = 0; pos += 5; k++;
        } else {
            int L = rex_LCIDToLocaleName(MAKELCID(l[i], SORT_DEFAULT), tmp + pos, 90, 0);
            if (L > 1) { pos += (ULONG)L; k++; }
        }
    }
    if (!k) tmp[pos++] = 0;                             /* the empty list: two NULs */
    tmp[pos++] = 0;
    *num = (ULONG)k;
    if (!buf) { *cch = pos; return TRUE; }
    if (*cch < pos) { *cch = pos; SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    memcpy(buf, tmp, pos * sizeof(WCHAR));
    *cch = pos;
    return TRUE;
}
/* a multi-string the program gives: names or hex ids */
static int pul_parse(DWORD fl, LPCWSTR s, LANGID *l)
{
    int n = 0;
    if (!s) return 0;
    while (*s && n < PUL_MAX) {
        LANGID v = 0;
        if (fl & MUI_ID33) {
            const WCHAR *p = s;
            while (*p) {
                int c = *p++, d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10
                        : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
                if (d < 0) { v = 0; break; }
                v = (LANGID)(v * 16 + d);
            }
        } else v = LANGIDFROMLCID(rex_LocaleNameToLCID(s, 0));
        if (!v) { SetLastError(ERROR_INVALID_PARAMETER); return -1; }
        n = pul_add(l, n, v);
        while (*s) s++;
        s++;
    }
    return n;
}

REXAPI BOOL WINAPI rex_GetUserPreferredUILanguages(DWORD fl, PULONG num, PWSTR buf, PULONG cch)
{
    LANGID l[PUL_MAX]; int n = pul_add(l, 0, pul_user());
    return pul_out(fl, l, n, num, buf, cch);
}
REXAPI BOOL WINAPI rex_GetSystemPreferredUILanguages(DWORD fl, PULONG num, PWSTR buf, PULONG cch)
{
    LANGID l[PUL_MAX]; int n = pul_add(l, 0, pul_system());
    return pul_out(fl, l, n, num, buf, cch);
}
REXAPI BOOL WINAPI rex_GetProcessPreferredUILanguages(DWORD fl, PULONG num, PWSTR buf, PULONG cch)
{
    LANGID l[PUL_MAX]; int n;
    pul_init();
    EnterCriticalSection(&g_pul_cs);
    n = g_pul_procn; memcpy(l, g_pul_proc, sizeof l);
    LeaveCriticalSection(&g_pul_cs);
    return pul_out(fl, l, n, num, buf, cch);
}
REXAPI BOOL WINAPI rex_SetProcessPreferredUILanguages(DWORD fl, LPCWSTR s, PULONG num)
{
    LANGID l[PUL_MAX]; int n;
    if ((fl & MUI_ID33) && (fl & MUI_NAME33)) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    n = pul_parse(fl, s, l);
    if (n < 0) return FALSE;
    pul_init();
    EnterCriticalSection(&g_pul_cs);
    memcpy(g_pul_proc, l, sizeof l); g_pul_procn = n;
    LeaveCriticalSection(&g_pul_cs);
    if (num) *num = (ULONG)n;
    return TRUE;
}
REXAPI BOOL WINAPI rex_GetThreadPreferredUILanguages(DWORD fl, PULONG num, PWSTR buf, PULONG cch)
{
    LANGID l[PUL_MAX]; int n = 0, i; LANGID *t;
    pul_init();
    t = g_pul_tls != TLS_OUT_OF_INDEXES ? (LANGID *)TlsGetValue(g_pul_tls) : NULL;
    if (t) for (i = 1; i <= t[0]; i++) n = pul_add(l, n, t[i]);
    EnterCriticalSection(&g_pul_cs);
    for (i = 0; i < g_pul_procn; i++) n = pul_add(l, n, g_pul_proc[i]);
    LeaveCriticalSection(&g_pul_cs);
    if (fl & MUI_USER33) n = pul_add(l, n, pul_user());
    if (fl & MUI_SYS33) n = pul_add(l, n, pul_system());
    return pul_out(fl, l, n, num, buf, cch);
}
REXAPI BOOL WINAPI rex_SetThreadPreferredUILanguages(DWORD fl, LPCWSTR s, PULONG num)
{
    LANGID l[PUL_MAX]; int n; LANGID *t;
    if ((fl & MUI_ID33) && (fl & MUI_NAME33)) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    n = pul_parse(fl, s, l);
    if (n < 0) return FALSE;
    pul_init();
    if (g_pul_tls == TLS_OUT_OF_INDEXES) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
    t = (LANGID *)TlsGetValue(g_pul_tls);
    if (!t) {
        t = (LANGID *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (PUL_MAX + 1) * sizeof(LANGID));
        if (!t) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
        TlsSetValue(g_pul_tls, t);
    }
    t[0] = (LANGID)n;
    memcpy(t + 1, l, n * sizeof(LANGID));
    if (num) *num = (ULONG)n;
    return TRUE;
}
/* the thread's UI language: the first of its preferred list, else the user's */
REXAPI LANGID WINAPI rex_GetThreadUILanguage(void)
{
    LANGID *t;
    pul_init();
    t = g_pul_tls != TLS_OUT_OF_INDEXES ? (LANGID *)TlsGetValue(g_pul_tls) : NULL;
    if (t && t[0]) return t[1];
    return pul_user();
}
REXAPI LANGID WINAPI rex_SetThreadUILanguage(LANGID lang)
{
    WCHAR one[8]; int j;
    static const char hx[] = "0123456789ABCDEF";
    if (!lang) return rex_GetThreadUILanguage();       /* 0: the system picks; the current one */
    for (j = 0; j < 4; j++) one[j] = (WCHAR)hx[(lang >> (12 - 4 * j)) & 15];
    one[4] = 0; one[5] = 0;
    if (!rex_SetThreadPreferredUILanguages(MUI_ID33, one, NULL)) return 0;
    return lang;
}
