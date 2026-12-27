/*
 * shimapi214.c - RetroExtender shim, batch 214: time zones, clocks, environment
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   kernel32  SystemTimeToTzSpecificLocalTime(Ex) TzSpecificLocalTimeToSystemTime(Ex)
 *             GetDynamicTimeZoneInformation SetDynamicTimeZoneInformation
 *             EnumDynamicTimeZoneInformation GetTimeZoneInformationForYear
 *             GetDynamicTimeZoneInformationEffectiveYears
 *             GetSystemTimePreciseAsFileTime FileTimeToSystemTime
 *             QueryIdleProcessorCycleTime(Ex)
 *             ExpandEnvironmentStringsA/W SetEnvironmentStringsA/W
 *             GetComputerNameExA/W GetProductInfo
 *   ntdll     RtlQueryDynamicTimeZoneInformation RtlSetDynamicTimeZoneInformation
 *
 * The rules for daylight saving time and the results for buffers that are too
 * small are those of Windows XP and later as Wine's kernel32 tests state them
 * (time, environ); the calculation follows Wine's kernelbase/locale.c (LGPL
 * 2.1 or later).
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif
#define K214(P, n) P f = (P)rexl_proc("KERNEL32.DLL", n)
#define MIN214 600000000                                  /* a minute in 100 ns */

static BOOL no214(DWORD e) { SetLastError(e); return FALSE; }
static int nine214(void) { return (GetVersion() & 0x80000000UL) != 0; }
static int old214(void) { DWORD v = GetVersion(); return (v & 0x80000000UL) || LOBYTE(LOWORD(v)) < 5; }
static LONGLONG li214(const FILETIME *f) { return (LONGLONG)(((ULONGLONG)f->dwHighDateTime << 32) | f->dwLowDateTime); }
static void ft214(LONGLONG v, FILETIME *f) { f->dwLowDateTime = (DWORD)v; f->dwHighDateTime = (DWORD)((ULONGLONG)v >> 32); }
static BOOL fields214(LONGLONG t, SYSTEMTIME *s) { FILETIME f; if (t < 0) return no214(ERROR_INVALID_PARAMETER); ft214(t, &f); return (FileTimeToSystemTime)(&f, s); }

/* ======================================================================== */
/*  Local time of a given zone                                              */
/* ======================================================================== */
/* < 0: before the date the clocks change on; the date is "the n-th weekday of
 * the month" (year 0, 5 = the last one) or a day of one year */
static LONG cmp214(const SYSTEMTIME *t, const SYSTEMTIME *d)
{
    static const BYTE len[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 }; int limit, first, last; LONG a, b;
    if (t->wMonth != d->wMonth) return t->wMonth < d->wMonth ? -1 : 1;
    if (!d->wYear) {
        first = (6 + d->wDayOfWeek - t->wDayOfWeek + t->wDay) % 7 + 1;
        last = len[t->wMonth - 1] + (t->wMonth == 2 && !(t->wYear % 4) && (t->wYear % 100 || !(t->wYear % 400)));
        limit = first + 7 * (d->wDay - 1);
        if (limit > last) limit -= 7;
    } else limit = d->wDay;
    a = (((LONG)t->wDay * 24 + t->wHour) * 60 + t->wMinute) * 60 + t->wSecond;
    b = (((LONG)limit * 24 + d->wHour) * 60 + d->wMinute) * 60;
    return a - b;
}
/* which time it is there: TIME_ZONE_ID_*; t is UTC or (local) the zone's own time */
static DWORD id214(const TIME_ZONE_INFORMATION *z, LONGLONG t, BOOL local)
{
    SYSTEMTIME s; int year, before, after;
    if (!z->DaylightDate.wMonth) return TIME_ZONE_ID_UNKNOWN;
    if (!z->StandardDate.wMonth || (!z->StandardDate.wYear && (z->StandardDate.wDay < 1 || z->StandardDate.wDay > 5 || z->DaylightDate.wDay < 1 || z->DaylightDate.wDay > 5))) {
        SetLastError(ERROR_INVALID_PARAMETER); return 0xFFFFFFFFUL;
    }
    if (!local) t -= (LONGLONG)z->Bias * MIN214;
    if (!fields214(t, &s)) return 0xFFFFFFFFUL;
    year = s.wYear;
    if (!local && !fields214(t - (LONGLONG)z->DaylightBias * MIN214, &s)) return 0xFFFFFFFFUL;
    before = s.wYear == year ? cmp214(&s, &z->StandardDate) < 0 : s.wYear < year;
    if (!local && !fields214(t - (LONGLONG)z->StandardBias * MIN214, &s)) return 0xFFFFFFFFUL;
    after = s.wYear == year ? cmp214(&s, &z->DaylightDate) >= 0 : s.wYear > year;
    if (z->DaylightDate.wMonth < z->StandardDate.wMonth ? before && after : before || after) return TIME_ZONE_ID_DAYLIGHT;
    return TIME_ZONE_ID_STANDARD;
}
static BOOL conv214(const TIME_ZONE_INFORMATION *z, const SYSTEMTIME *in, SYSTEMTIME *out, BOOL local)
{
    TIME_ZONE_INFORMATION cur; FILETIME f; LONGLONG t, b;
    if (!in || !out) return no214(ERROR_INVALID_PARAMETER);
    if (!z) { if (GetTimeZoneInformation(&cur) == 0xFFFFFFFFUL) return FALSE; z = &cur; }
    if (!SystemTimeToFileTime(in, &f)) return no214(ERROR_INVALID_PARAMETER);
    t = li214(&f);
    switch (id214(z, t, local)) {
    case TIME_ZONE_ID_UNKNOWN:  b = z->Bias; break;
    case TIME_ZONE_ID_STANDARD: b = (LONGLONG)z->Bias + z->StandardBias; break;
    case TIME_ZONE_ID_DAYLIGHT: b = (LONGLONG)z->Bias + z->DaylightBias; break;
    default: return FALSE;
    }
    return fields214(local ? t + b * MIN214 : t - b * MIN214, out);
}
REXAPI BOOL WINAPI rex_SystemTimeToTzSpecificLocalTime(const TIME_ZONE_INFORMATION *z, const SYSTEMTIME *u, LPSYSTEMTIME l)
{ typedef BOOL (WINAPI *P)(const TIME_ZONE_INFORMATION *, const SYSTEMTIME *, LPSYSTEMTIME); K214(P, "SystemTimeToTzSpecificLocalTime"); return f && !nine214() ? f(z, u, l) : conv214(z, u, l, FALSE); }
REXAPI BOOL WINAPI rex_TzSpecificLocalTimeToSystemTime(const TIME_ZONE_INFORMATION *z, const SYSTEMTIME *l, LPSYSTEMTIME u)
{ typedef BOOL (WINAPI *P)(const TIME_ZONE_INFORMATION *, const SYSTEMTIME *, LPSYSTEMTIME); K214(P, "TzSpecificLocalTimeToSystemTime"); return f && !nine214() ? f(z, l, u) : conv214(z, l, u, TRUE); }

/* ======================================================================== */
/*  Zones by name (Windows Vista)                                           */
/* ======================================================================== */
typedef struct { LONG Bias; WCHAR StandardName[32]; SYSTEMTIME StandardDate; LONG StandardBias; WCHAR DaylightName[32]; SYSTEMTIME DaylightDate; LONG DaylightBias; WCHAR Key[128]; BOOLEAN NoDaylight; } DTZ214;
typedef struct { LONG bias, stdb, dltb; SYSTEMTIME std, dlt; } TZI214;
/* The registry's list of zones.  Windows NT 3.x and 95 call them "Eastern",
 * later systems "Eastern Standard Time"; that newer name is what programs
 * know zones by (ICU, Java, .NET).  Names that are not only shorter: */
static const char *const ALIAS214[][2] = {
    { "GFT", "GTB Standard Time" }, { "GFT Standard Time", "GTB Standard Time" }, { "Bangkok", "SE Asia Standard Time" }, { "Bangkok Standard Time", "SE Asia Standard Time" },
    { "Mexico", "Central Standard Time (Mexico)" }, { "Mexico Standard Time", "Central Standard Time (Mexico)" }, { "Mexico Standard Time 2", "Mountain Standard Time (Mexico)" },
    { "Saudi Arabia", "Arab Standard Time" }, { "Saudi Arabia Standard Time", "Arab Standard Time" }, { "Sydney", "AUS Eastern Standard Time" }, { "Sydney Standard Time", "AUS Eastern Standard Time" },
    { "Prague Bratislava", "Central Europe Standard Time" }, { "Prague Bratislava Standard Time", "Central Europe Standard Time" },
    { "Warsaw", "Central European Standard Time" }, { "Warsaw Standard Time", "Central European Standard Time" }, { "Lisbon Warsaw", "Central European Standard Time" }, { "Lisbon Warsaw Standard Time", "Central European Standard Time" },
    { "Lisbon", "GMT Standard Time" }, { "Lisbon Standard Time", "GMT Standard Time" }, { "GMT", "GMT Standard Time" }
};
static const char *root214(void) { return nine214() ? "Software\\Microsoft\\Windows\\CurrentVersion\\Time Zones" : "Software\\Microsoft\\Windows NT\\CurrentVersion\\Time Zones"; }
static int ends214(const char *s, const char *e) { int a = lstrlenA(s), b = lstrlenA(e); return a >= b && !lstrcmpiA(s + a - b, e); }
/* the newer name of a zone, from the name of its key or the standard time's */
static void modern214(const char *key, const char *std, char *out, int cap)
{
    int i; const char *n = key && key[0] ? key : std;
    out[0] = 0; if (!n) return;
    for (i = 0; i < (int)(sizeof ALIAS214 / sizeof ALIAS214[0]); i++)
        if (!lstrcmpiA(n, ALIAS214[i][0]) || (std && !lstrcmpiA(std, ALIAS214[i][0]))) { if (lstrlenA(ALIAS214[i][1]) < cap) lstrcpyA(out, ALIAS214[i][1]); return; }
    if (lstrlenA(n) + 16 > cap) return;
    lstrcpyA(out, n);
    if (key && key[0] && !ends214(n, "Time") && !ends214(n, ")") && lstrcmpiA(n, "UTC") && !strstr(n, "UTC")) lstrcatA(out, " Standard Time");
}
/* The zones of today's Windows, for a system whose registry has no list of them
 * (Windows NT 3.1, measured) or not this one ("Turkey Standard Time" before
 * Windows 10).  A number in the place of a key's handle stands for a row. */
#include "shimtz.h"
#define NZ214 ((DWORD)(sizeof ZONES_TZ / sizeof ZONES_TZ[0]))
#define ROW214(i) ((HKEY)(ULONG_PTR)(0x7A000001UL + (i)))
#define ISROW214(k) ((ULONG_PTR)(k) >= 0x7A000001UL && (ULONG_PTR)(k) < 0x7A000001UL + NZ214)
#define ROWOF214(k) ((DWORD)((ULONG_PTR)(k) - 0x7A000001UL))
static void close214(HKEY k) { if (!ISROW214(k)) RegCloseKey(k); }
static HKEY row214(const char *name)
{
    DWORD i;
    for (i = 0; i < NZ214; i++) if (!lstrcmpiA(ZONES_TZ[i].name, name) || (ZONES_TZ[i].std[0] && !lstrcmpiA(ZONES_TZ[i].std, name))) return ROW214(i);
    return NULL;
}
static void date214(const BYTE *r, SYSTEMTIME *s)
{
    memset(s, 0, sizeof *s);
    s->wMonth = r[0]; s->wDayOfWeek = r[1]; s->wDay = r[2]; s->wHour = r[3]; s->wMinute = r[4];
    if (r[3] == 23 && r[4] == 59) { s->wSecond = 59; s->wMilliseconds = 999; }
}
/* a row's rules in a year (0: now) */
static void fill214(DWORD i, DWORD year, TZI214 *t)
{
    int k, n = ZONES_TZ[i].n, at = ZONES_TZ[i].at; const BYTE *r = ZONES_TZ[i].r;
    memset(t, 0, sizeof *t); t->bias = ZONES_TZ[i].bias; t->dltb = ZONES_TZ[i].dlt;
    if (year && n && year <= (DWORD)ZONES_TZ[i].last) {
        for (k = at + n - 1; k > at && (DWORD)YEARS_TZ[k].year > year; k--) ;
        t->bias = YEARS_TZ[k].bias; t->dltb = YEARS_TZ[k].dlt; r = YEARS_TZ[k].r;
    }
    date214(r, &t->std); date214(r + 5, &t->dlt);
}
/* the name of a row's daylight time */
static void dlt214(DWORD i, char *out)                                               /* out: 64 */
{
    const char *n = ZONES_TZ[i].std[0] ? ZONES_TZ[i].std : ZONES_TZ[i].name, *q = strstr(n, "Standard");
    lstrcpyA(out, n); if (q) { lstrcpyA(out + (q - n), "Daylight"); lstrcatA(out, q + 8); }
}
static BOOL text214(HKEY k, const char *name, char *out, DWORD cap) { DWORD n = cap - 1, ty = 0; memset(out, 0, cap); return RegQueryValueExA(k, name, NULL, &ty, (BYTE *)out, &n) == ERROR_SUCCESS && ty == REG_SZ && out[0]; }
/* the i-th key of the list, open; its name and the newer one */
static HKEY nth214(HKEY r, DWORD i, char *key, char *now, DWORD *err)
{
    char std[128]; HKEY k; DWORD e;
    e = (DWORD)RegEnumKeyA(r, i, key, 128); if (e) { *err = e; return NULL; }
    e = (DWORD)RegOpenKeyExA(r, key, 0, KEY_READ, &k); if (e) { *err = e; return NULL; }
    text214(k, "Std", std, sizeof std); modern214(key, std, now, 128);
    *err = 0;
    return k;
}
/* the key of a zone given by its newer name, its key's name or its standard time's */
static HKEY find214(const char *name, char *now)
{
    HKEY r, k = NULL; DWORD i, e; char key[128], m[128], std[128]; int pass;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, root214(), 0, KEY_READ, &r)) r = NULL;
    if (!r) goto table;
    if (name[0] && !RegOpenKeyExA(r, name, 0, KEY_READ, &k)) { text214(k, "Std", std, sizeof std); modern214(name, std, now, 128); RegCloseKey(r); return k; }
    for (pass = 0; pass < 2; pass++)
        for (i = 0; ; i++) {
            k = nth214(r, i, key, m, &e);
            if (!k) { if (e == ERROR_NO_MORE_ITEMS || i > 500) break; continue; }
            if (pass ? text214(k, "Std", std, sizeof std) && !lstrcmpiA(std, name) : !lstrcmpiA(m, name)) { lstrcpyA(now, m); RegCloseKey(r); return k; }
            RegCloseKey(k);
        }
    RegCloseKey(r);
table:
    k = row214(name);
    if (!k) { modern214(NULL, name, m, sizeof m); k = row214(m); }                    /* (an older name: "GFT Standard Time") */
    if (k) lstrcpyA(now, ZONES_TZ[ROWOF214(k)].name);
    return k;
}
static BOOL rules214(HKEY k, DWORD year, BOOL dynamic, TIME_ZONE_INFORMATION *z)
{
    TZI214 t; DWORD n = sizeof t, ty; HKEY d; char y[16], b[64]; LONG r = 1;
    if (ISROW214(k)) {
        ty = ROWOF214(k); fill214(ty, dynamic ? year : 0, &t); memset(z, 0, sizeof *z);
        z->Bias = t.bias; z->StandardBias = t.stdb; z->DaylightBias = t.dltb; z->StandardDate = t.std; z->DaylightDate = t.dlt;
        MultiByteToWideChar(CP_ACP, 0, ZONES_TZ[ty].std[0] ? ZONES_TZ[ty].std : ZONES_TZ[ty].name, -1, z->StandardName, 32);
        dlt214(ty, b); MultiByteToWideChar(CP_ACP, 0, b, -1, z->DaylightName, 32);
        z->StandardName[31] = z->DaylightName[31] = 0;
        return TRUE;
    }
    if (dynamic && !RegOpenKeyExA(k, "Dynamic DST", 0, KEY_READ, &d)) {
        wsprintfA(y, "%lu", year); r = RegQueryValueExA(d, y, NULL, &ty, (BYTE *)&t, &n); RegCloseKey(d);
        if (n != sizeof t) r = 1;
    }
    if (r) { n = sizeof t; r = RegQueryValueExA(k, "TZI", NULL, &ty, (BYTE *)&t, &n); if (!r && n != sizeof t) r = ERROR_INVALID_DATA; }
    if (r) return no214((DWORD)r);
    memset(z, 0, sizeof *z);
    z->Bias = t.bias; z->StandardBias = t.stdb; z->DaylightBias = t.dltb; z->StandardDate = t.std; z->DaylightDate = t.dlt;
    if (text214(k, "Std", b, sizeof b)) MultiByteToWideChar(CP_ACP, 0, b, -1, z->StandardName, 32);
    if (text214(k, "Dlt", b, sizeof b)) MultiByteToWideChar(CP_ACP, 0, b, -1, z->DaylightName, 32);
    z->StandardName[31] = z->DaylightName[31] = 0;
    return TRUE;
}
static const char TZKEY214[] = "SYSTEM\\CurrentControlSet\\Control\\TimeZoneInformation";
/* TIME_ZONE_INFORMATION, the name of the zone's key, "no daylight saving time" */
REXAPI DWORD WINAPI rex_GetDynamicTimeZoneInformation(PVOID out)
{
    typedef DWORD (WINAPI *P)(PVOID); K214(P, "GetDynamicTimeZoneInformation"); DTZ214 *d = (DTZ214 *)out; DWORD r; char std[64], now[128], sv[128]; HKEY k;
    if (f) return f(out);
    if (!d) { SetLastError(ERROR_INVALID_PARAMETER); return 0xFFFFFFFFUL; }
    memset(d, 0, sizeof *d);
    r = GetTimeZoneInformation((LPTIME_ZONE_INFORMATION)d);
    if (r == 0xFFFFFFFFUL) return r;
    if (!WideCharToMultiByte(CP_ACP, 0, d->StandardName, -1, std, sizeof std, NULL, NULL)) std[0] = 0;
    now[0] = 0;
    if (!RegOpenKeyExA(HKEY_LOCAL_MACHINE, TZKEY214, 0, KEY_READ, &k)) {      /* set by name (below): as long as it is still that zone */
        if (text214(k, "TimeZoneKeyName", now, sizeof now) && (!text214(k, "RexStandardName", sv, sizeof sv) || lstrcmpA(sv, std))) now[0] = 0;
        RegCloseKey(k);
    }
    if (!now[0] && std[0]) {
        k = find214(std, now);
        if (k) close214(k); else modern214(NULL, std, now, sizeof now);
    }
    MultiByteToWideChar(CP_ACP, 0, now, -1, d->Key, 128); d->Key[127] = 0;
    return r;
}
REXAPI BOOL WINAPI rex_SetDynamicTimeZoneInformation(const void *in)
{
    typedef BOOL (WINAPI *P)(const void *); K214(P, "SetDynamicTimeZoneInformation"); const DTZ214 *d = (const DTZ214 *)in; HKEY k; char a[128], s[64]; TIME_ZONE_INFORMATION z;
    if (f) return f(in);
    if (!d) return no214(ERROR_INVALID_PARAMETER);
    memcpy(&z, d, sizeof z);
    if (d->NoDaylight) { memset(&z.DaylightDate, 0, sizeof z.DaylightDate); memset(&z.StandardDate, 0, sizeof z.StandardDate); z.DaylightBias = z.StandardBias; }
    if (!SetTimeZoneInformation(&z)) return FALSE;
    if (!WideCharToMultiByte(CP_ACP, 0, d->Key, -1, a, sizeof a, NULL, NULL)) a[0] = 0;
    if (!WideCharToMultiByte(CP_ACP, 0, d->StandardName, -1, s, sizeof s, NULL, NULL)) s[0] = 0;
    if (!RegOpenKeyExA(HKEY_LOCAL_MACHINE, TZKEY214, 0, KEY_SET_VALUE, &k)) {
        RegSetValueExA(k, "TimeZoneKeyName", 0, REG_SZ, (const BYTE *)a, (DWORD)lstrlenA(a) + 1);
        RegSetValueExA(k, "RexStandardName", 0, REG_SZ, (const BYTE *)s, (DWORD)lstrlenA(s) + 1);
        RegCloseKey(k);
    }
    return TRUE;
}
REXAPI DWORD WINAPI rex_EnumDynamicTimeZoneInformation(DWORD i, PVOID out)
{
    typedef DWORD (WINAPI *P)(DWORD, PVOID); P f = (P)rexl_proc("ADVAPI32.DLL", "EnumDynamicTimeZoneInformation"); DTZ214 d; HKEY r, k; char key[128], now[128]; DWORD e;
    if (f) return f(i, out);
    if (!out) return ERROR_INVALID_PARAMETER;
    e = (DWORD)RegOpenKeyExA(HKEY_LOCAL_MACHINE, root214(), 0, KEY_READ, &r);
    if (e) {                                                                         /* no list */
        if (i >= NZ214) return ERROR_NO_MORE_ITEMS;
        k = ROW214(i); lstrcpyA(now, ZONES_TZ[i].name); e = 0;
    } else { k = nth214(r, i, key, now, &e); RegCloseKey(r); if (!k) return e; }
    memset(&d, 0, sizeof d);
    if (!rules214(k, 0, FALSE, (TIME_ZONE_INFORMATION *)&d)) e = GetLastError();
    close214(k); if (e) return e;
    MultiByteToWideChar(CP_ACP, 0, now, -1, d.Key, 128);
    memcpy(out, &d, sizeof d);
    return ERROR_SUCCESS;
}
REXAPI DWORD WINAPI rex_GetDynamicTimeZoneInformationEffectiveYears(const void *in, LPDWORD first, LPDWORD last)
{
    typedef DWORD (WINAPI *P)(const void *, LPDWORD, LPDWORD); P f = (P)rexl_proc("ADVAPI32.DLL", "GetDynamicTimeZoneInformationEffectiveYears"); const DTZ214 *d = (const DTZ214 *)in; char a[128], now[128]; HKEY k, y; DWORD n = 4, m = 4, ty, tz, e = ERROR_FILE_NOT_FOUND, v, w;
    if (f) return f(in, first, last);
    if (!d || !first || !last) return ERROR_INVALID_PARAMETER;
    if (!WideCharToMultiByte(CP_ACP, 0, d->Key, -1, a, sizeof a, NULL, NULL) || (k = find214(a, now)) == NULL) return e;
    if (ISROW214(k)) {
        v = ROWOF214(k); if (!ZONES_TZ[v].n) return e;
        *first = (DWORD)YEARS_TZ[ZONES_TZ[v].at].year; *last = (DWORD)ZONES_TZ[v].last;
        return 0;
    }
    if (!RegOpenKeyExA(k, "Dynamic DST", 0, KEY_READ, &y)) {
        if (!RegQueryValueExA(y, "FirstEntry", NULL, &ty, (BYTE *)&v, &n) && !RegQueryValueExA(y, "LastEntry", NULL, &tz, (BYTE *)&w, &m) && ty == REG_DWORD && tz == REG_DWORD) { *first = v; *last = w; e = 0; }
        RegCloseKey(y);
    }
    RegCloseKey(k);
    return e;
}
REXAPI BOOL WINAPI rex_GetTimeZoneInformationForYear(USHORT year, const void *in, LPTIME_ZONE_INFORMATION z)
{
    typedef BOOL (WINAPI *P)(USHORT, const void *, LPTIME_ZONE_INFORMATION); K214(P, "GetTimeZoneInformationForYear"); DTZ214 cur; const DTZ214 *d = (const DTZ214 *)in; char a[128], now[128]; HKEY k; BOOL ok;
    if (f) return f(year, in, z);
    if (!z) return no214(ERROR_INVALID_PARAMETER);
    if (!d) { if (rex_GetDynamicTimeZoneInformation(&cur) == 0xFFFFFFFFUL) return FALSE; d = &cur; }
    if (!WideCharToMultiByte(CP_ACP, 0, d->Key, -1, a, sizeof a, NULL, NULL)) a[0] = 0;
    k = find214(a, now);
    if (!k) {                                              /* the zone the system has set is in no list: its own rules are the only ones */
        if (d == &cur) { memcpy(z, &cur, sizeof *z); return TRUE; }
        return no214(ERROR_FILE_NOT_FOUND);
    }
    ok = rules214(k, year, !d->NoDaylight, z);
    close214(k);
    if (ok && d->NoDaylight) { memset(&z->DaylightDate, 0, sizeof z->DaylightDate); memset(&z->StandardDate, 0, sizeof z->StandardDate); }
    return ok;
}
/* The list itself, for programs that read it from the registry - Java, .NET, Go,
 * Qt, ICU do.  op 1: every zone that is not there is written down (as today's
 * Windows has it, without the names of TZRES.DLL's texts), op 2: those are
 * taken away again.  The number of keys written or removed, -1: not allowed.
 * REXSETUP and REXUNINS call it; REXCORE does when a program asks for the key
 * and there is none. */
REXAPI int WINAPI rex_RexTimeZones(int op)
{
    HKEY r, k, d; DWORD i, y, v, one = 1; int n = 0, a; char b[64], nm[16]; TZI214 t; LONG e; const char *s;
    e = RegCreateKeyExA(HKEY_LOCAL_MACHINE, root214(), 0, "", 0, KEY_ALL_ACCESS, NULL, &r, &v); if (e) return -1;
    for (i = 0; i < NZ214; i++) {
        if (op == 2) {
            if (RegOpenKeyExA(r, ZONES_TZ[i].name, 0, KEY_ALL_ACCESS, &k)) continue;
            v = 4; e = RegQueryValueExA(k, "RexAdded", NULL, NULL, (BYTE *)&y, &v); if (!e) RegDeleteKeyA(k, "Dynamic DST");
            RegCloseKey(k); if (!e && !RegDeleteKeyA(r, ZONES_TZ[i].name)) n++;
            continue;
        }
        if (!RegOpenKeyExA(r, ZONES_TZ[i].name, 0, KEY_READ, &k)) {                    /* there: NT 3.5 - XP know its rules by themselves */
            RegCloseKey(k); continue;
        }
        if (RegCreateKeyExA(r, ZONES_TZ[i].name, 0, "", 0, KEY_ALL_ACCESS, NULL, &k, &v)) continue;
        s = ZONES_TZ[i].std[0] ? ZONES_TZ[i].std : ZONES_TZ[i].name; RegSetValueExA(k, "Std", 0, REG_SZ, (const BYTE *)s, (DWORD)lstrlenA(s) + 1);
        dlt214(i, b); RegSetValueExA(k, "Dlt", 0, REG_SZ, (const BYTE *)b, (DWORD)lstrlenA(b) + 1);
        s = ZONES_TZ[i].shown; RegSetValueExA(k, "Display", 0, REG_SZ, (const BYTE *)s, (DWORD)lstrlenA(s) + 1);
        fill214(i, 0, &t); RegSetValueExA(k, "TZI", 0, REG_BINARY, (const BYTE *)&t, sizeof t);
        RegSetValueExA(k, "RexAdded", 0, REG_DWORD, (const BYTE *)&one, 4);
        a = ZONES_TZ[i].at;
        if (ZONES_TZ[i].n && !RegCreateKeyExA(k, "Dynamic DST", 0, "", 0, KEY_ALL_ACCESS, NULL, &d, &v)) {
            for (y = (DWORD)YEARS_TZ[a].year; y <= (DWORD)ZONES_TZ[i].last; y++) { fill214(i, y, &t); wsprintfA(nm, "%lu", y); RegSetValueExA(d, nm, 0, REG_BINARY, (const BYTE *)&t, sizeof t); }
            v = (DWORD)YEARS_TZ[a].year; RegSetValueExA(d, "FirstEntry", 0, REG_DWORD, (const BYTE *)&v, 4);
            v = (DWORD)ZONES_TZ[i].last; RegSetValueExA(d, "LastEntry", 0, REG_DWORD, (const BYTE *)&v, 4);
            RegCloseKey(d);
        }
        RegCloseKey(k); n++;
    }
    RegCloseKey(r);
    return n;
}
/* the forms with a named zone: its rules of that year */
static BOOL ex214(const void *in, const SYSTEMTIME *a, SYSTEMTIME *b, BOOL local)
{
    TIME_ZONE_INFORMATION z; const DTZ214 *d = (const DTZ214 *)in;
    if (!a || !b) return no214(ERROR_INVALID_PARAMETER);
    if (d && d->Key[0]) { if (rex_GetTimeZoneInformationForYear(a->wYear, d, &z)) return conv214(&z, a, b, local); }
    if (d) { memcpy(&z, d, sizeof z); return conv214(&z, a, b, local); }
    return conv214(rex_GetTimeZoneInformationForYear(a->wYear, NULL, &z) ? &z : NULL, a, b, local);
}
REXAPI BOOL WINAPI rex_SystemTimeToTzSpecificLocalTimeEx(const void *z, const SYSTEMTIME *u, LPSYSTEMTIME l)
{ typedef BOOL (WINAPI *P)(const void *, const SYSTEMTIME *, LPSYSTEMTIME); K214(P, "SystemTimeToTzSpecificLocalTimeEx"); return f ? f(z, u, l) : ex214(z, u, l, FALSE); }
REXAPI BOOL WINAPI rex_TzSpecificLocalTimeToSystemTimeEx(const void *z, const SYSTEMTIME *l, LPSYSTEMTIME u)
{ typedef BOOL (WINAPI *P)(const void *, const SYSTEMTIME *, LPSYSTEMTIME); K214(P, "TzSpecificLocalTimeToSystemTimeEx"); return f ? f(z, l, u) : ex214(z, l, u, TRUE); }
REXAPI LONG WINAPI rex_RtlQueryDynamicTimeZoneInformation(PVOID d) { return rex_GetDynamicTimeZoneInformation(d) == 0xFFFFFFFFUL ? (LONG)0xC000000DL : 0; }
REXAPI LONG WINAPI rex_RtlSetDynamicTimeZoneInformation(const void *d) { return rex_SetDynamicTimeZoneInformation(d) ? 0 : (LONG)0xC0000022L; }

/* ======================================================================== */
/*  Clocks                                                                  */
/* ======================================================================== */
/* The system's clock goes on in steps of 10 - 55 ms; between two of them the
 * performance counter says how much time went by.  The reading never goes
 * back, and it never leaves the system's clock by more than a few steps (a
 * clock that is set takes this one with it). */
REXAPI void WINAPI rex_GetSystemTimePreciseAsFileTime(LPFILETIME ft)
{
    typedef void (WINAPI *P)(LPFILETIME); K214(P, "GetSystemTimePreciseAsFileTime");
    static CRITICAL_SECTION cs; static LONG init; static LONGLONG base, last; static LARGE_INTEGER q0, fr; LARGE_INTEGER q; FILETIME s; SYSTEMTIME st; LONGLONG now, t;
    if (f) { f(ft); return; }
    rexl_cs_once(&init, &cs);
    EnterCriticalSection(&cs);
    GetSystemTime(&st); SystemTimeToFileTime(&st, &s); now = li214(&s);
    if (!fr.QuadPart && !QueryPerformanceFrequency(&fr)) fr.QuadPart = -1;
    if (fr.QuadPart <= 0 || !QueryPerformanceCounter(&q)) t = now;
    else {
        LONGLONG n = q.QuadPart - q0.QuadPart;
        t = base + n / fr.QuadPart * 10000000 + n % fr.QuadPart * 10000000 / fr.QuadPart;
        if (!base || t < now - 10000 || t > now + 600000) { base = now; q0 = q; t = now; }        /* the clock is ahead of us, or was set back */
    }
    if (t <= last && last - t < 600000) t = last + 1;
    last = t;
    LeaveCriticalSection(&cs);
    ft214(t, ft);
}
/* years after 30827 and negative times are no times (NT 3.1 takes them) */
REXAPI BOOL WINAPI rex_FileTimeToSystemTime(const FILETIME *ft, LPSYSTEMTIME st)
{
    if (!ft || !st) return no214(ERROR_INVALID_PARAMETER);
    if (ft->dwHighDateTime & 0x80000000UL) return no214(ERROR_INVALID_PARAMETER);
    return (FileTimeToSystemTime)(ft, st);
}
/* the cycles each processor had nothing to do: its idle time at its clock rate */
static DWORD mhz214(void)
{
    static DWORD m = 0; HKEY k; DWORD n = 4, v = 0;
    if (m) return m;
    if (!RegOpenKeyExA(HKEY_LOCAL_MACHINE, "HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", 0, KEY_READ, &k)) { if (RegQueryValueExA(k, "~MHz", NULL, NULL, (BYTE *)&v, &n)) v = 0; RegCloseKey(k); }
    return m = v ? v : 100;
}
BOOL WINAPI rex_GetSystemTimes(LPFILETIME idle, LPFILETIME kern, LPFILETIME user);
REXAPI BOOL WINAPI rex_QueryIdleProcessorCycleTime(PULONG cb, PULONGLONG out)
{
    typedef BOOL (WINAPI *P)(PULONG, PULONGLONG); K214(P, "QueryIdleProcessorCycleTime"); SYSTEM_INFO si; FILETIME i; DWORD k, n, e = GetLastError(); ULONGLONG c;
    if (f) return f(cb, out);
    if (!cb) return no214(ERROR_INVALID_PARAMETER);
    GetSystemInfo(&si); n = si.dwNumberOfProcessors; if (!n) n = 1;
    if (!out) { if (!*cb) *cb = n * 8; SetLastError(e); return TRUE; }
    memset(&i, 0, sizeof i);
    if (*cb >= 8 && !rex_GetSystemTimes(&i, NULL, NULL)) return FALSE;
    c = (ULONGLONG)li214(&i) / n * mhz214() / 10;
    for (k = 0; k < n && (k + 1) * 8 <= *cb; k++) out[k] = c;
    *cb = k * 8;
    SetLastError(e);
    return TRUE;
}
REXAPI BOOL WINAPI rex_QueryIdleProcessorCycleTimeEx(USHORT group, PULONG cb, PULONGLONG out) { return group ? no214(ERROR_INVALID_PARAMETER) : rex_QueryIdleProcessorCycleTime(cb, out); }

/* ======================================================================== */
/*  Environment                                                             */
/* ======================================================================== */
/* "%NAME%" in a text.  A system before Windows 2000 counts the bytes of a
 * buffer in 16 bits, so that one of 64 K characters is none (measured on
 * NT 3.1 with Microsoft's self-extracting packages), NT 3.x counts the ANSI
 * form's characters twice, and a buffer that is too small stays as it was.
 * Here: what fits is copied, a variable's value whole or not at all. */
DWORD WINAPI rex_GetEnvironmentVariableW(LPCWSTR name, LPWSTR buf, DWORD n);        /* shimapi221.c */
BOOL WINAPI rex_SetEnvironmentVariableW(LPCWSTR name, LPCWSTR val);
static DWORD expand214(LPCWSTR s, LPWSTR d, DWORD count)
{
    DWORD total = 1, len, copy, i, n; WCHAR nm[256], *val; const WCHAR *v; WCHAR tmp[256];
    n = (DWORD)lstrlenW(s);
    while (n) {
        val = NULL; v = s;
        if (*s != '%') { for (len = 0; len < n && s[len] != '%'; len++) ; copy = len; s += len; n -= len; }
        else {
            for (len = 1; len < n && s[len] != '%'; len++) ;
            if (len >= n) { copy = len; s += len; n = 0; }                       /* no second "%" */
            else {
                DWORD k = 0, e = GetLastError(); BOOL has = FALSE;
                if (len > 1 && len < 256) {
                    for (i = 1; i < len; i++) nm[i - 1] = s[i];
                    nm[len - 1] = 0;
                    k = rex_GetEnvironmentVariableW(nm, tmp, 256);
                    if (!k && rex_GetEnvironmentVariableW(nm, NULL, 0)) { tmp[0] = 0; has = TRUE; v = tmp; }    /* empty, not missing */
                    else if (k && k < 256) { has = TRUE; v = tmp; }
                    else if (k) {
                        val = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, ((SIZE_T)k + 2) * sizeof(WCHAR));
                        if (val) { DWORD k2 = rex_GetEnvironmentVariableW(nm, val, k + 1); if (k2 && k2 <= k) { k = k2; has = TRUE; v = val; } }
                    }
                }
                SetLastError(e);
                if (has) {
                    s += len + 1; n -= len + 1; len = copy = k;
                    if (count <= copy) copy = 0;
                    if (count && d) d[copy] = 0;
                } else { len++; copy = len; s += len; n -= len; }
            }
        }
        total += len;
        if (count && d) {
            if (count < len) len = count;
            if (count <= copy) copy = count - 1;
            memcpy(d, v, copy * sizeof(WCHAR));
            count -= len; d += copy;
        }
        if (val) HeapFree(GetProcessHeap(), 0, val);
    }
    if (count && d) *d = 0;
    return total;
}
REXAPI DWORD WINAPI rex_ExpandEnvironmentStringsW(LPCWSTR s, LPWSTR d, DWORD n)
{
    if (!old214() || nine214()) return (ExpandEnvironmentStringsW)(s, d, n);
    return expand214(s ? s : L"", d, n);
}
REXAPI DWORD WINAPI rex_ExpandEnvironmentStringsA(LPCSTR s, LPSTR d, DWORD n)
{
    WCHAR *w, *x; DWORD k, a = 0; int L;
    if (!old214() || nine214()) return (ExpandEnvironmentStringsA)(s, d, n);
    if (!s) s = "";
    L = MultiByteToWideChar(CP_ACP, 0, s, -1, NULL, 0);
    w = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, ((SIZE_T)L + 1) * sizeof(WCHAR)); if (!w) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return 0; }
    MultiByteToWideChar(CP_ACP, 0, s, -1, w, L);
    k = expand214(w, NULL, 0);
    x = (WCHAR *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, ((SIZE_T)k + 1) * sizeof(WCHAR));
    if (x) {
        k = expand214(w, x, k);
        a = (DWORD)WideCharToMultiByte(CP_ACP, 0, x, (int)k, NULL, 0, NULL, NULL);
        if (n > a) WideCharToMultiByte(CP_ACP, 0, x, (int)k, d, (int)n, NULL, NULL);
        else if (d) *d = 0;                                                      /* (n = 0 too: measured on the later systems, Wine's environ test) */
        HeapFree(GetProcessHeap(), 0, x);
    } else SetLastError(ERROR_NOT_ENOUGH_MEMORY);
    HeapFree(GetProcessHeap(), 0, w);
    return a >= n && a ? a + 1 : a;                                              /* (too small: one more than needed, as the systems do) */
}
/* asked by RexWantsOverride and, for imports, rexh_env in rexhost.h */
int rexsh_env_override(const char *name)
{
    DWORD v = GetVersion();
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) >= 5) return 0;
    return !rexl_ncmp(name, "ExpandEnvironmentStringsA") || !rexl_ncmp(name, "ExpandEnvironmentStringsW");
}
/* a whole new environment: every entry "name=value" (a name may begin with "=") */
LPWCH WINAPI rex_GetEnvironmentStringsW(void); BOOL WINAPI rex_FreeEnvironmentStringsW(LPWCH p);
REXAPI BOOL WINAPI rex_SetEnvironmentStringsW(LPWCH env)
{
    typedef BOOL (WINAPI *P)(LPWCH); K214(P, "SetEnvironmentStringsW"); WCHAR *p, *q, *old, *copy; int n; DWORD total = 0;
    if (f) return f(env);
    if (!env) return no214(ERROR_INVALID_PARAMETER);
    for (p = env; *p; p += n + 1) { n = lstrlenW(p); for (q = p + 1; *q && *q != '='; q++) ; if (!*q) return no214(ERROR_INVALID_PARAMETER); total += (DWORD)n + 1; }
    copy = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, ((SIZE_T)total + 1) * sizeof(WCHAR)); if (!copy) return no214(ERROR_NOT_ENOUGH_MEMORY);
    memcpy(copy, env, total * sizeof(WCHAR)); copy[total] = 0;
    old = rex_GetEnvironmentStringsW();
    if (old) {
        for (p = old; *p; p += n + 1) { n = lstrlenW(p); for (q = p + 1; *q && *q != '='; q++) ; if (*q) { *q = 0; SetEnvironmentVariableW(p, NULL); *q = '='; } }
        rex_FreeEnvironmentStringsW(old);
    }
    for (p = copy; *p; p += n + 1) { n = lstrlenW(p); for (q = p + 1; *q != '='; q++) ; *q = 0; rex_SetEnvironmentVariableW(p, q + 1); }
    HeapFree(GetProcessHeap(), 0, copy);
    return TRUE;
}
REXAPI BOOL WINAPI rex_SetEnvironmentStringsA(LPCH env)
{
    typedef BOOL (WINAPI *P)(LPCH); K214(P, "SetEnvironmentStringsA"); WCHAR *w; int n = 0, k; BOOL r;
    if (f) return f(env);
    if (!env) return no214(ERROR_INVALID_PARAMETER);
    while (env[n]) n += lstrlenA(env + n) + 1;
    n++;
    k = MultiByteToWideChar(CP_ACP, 0, env, n, NULL, 0); w = (WCHAR *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, ((SIZE_T)k + 2) * sizeof(WCHAR)); if (!w) return no214(ERROR_NOT_ENOUGH_MEMORY);
    MultiByteToWideChar(CP_ACP, 0, env, n, w, k);
    r = rex_SetEnvironmentStringsW(w); HeapFree(GetProcessHeap(), 0, w);
    return r;
}

/* ======================================================================== */
/*  The computer's names, the edition                                       */
/* ======================================================================== */
int n43_dnsname(int type, char *out, int cap);              /* shimapi43.c: DNS names, from the TCP/IP settings; -1: a NetBIOS name */
static BOOL comp214(int type, char *nm, DWORD *L)
{
    int k;
    if (type < 0 || type > 7) return no214(ERROR_INVALID_PARAMETER);
    k = n43_dnsname(type, nm, 300);
    if (k >= 0) { *L = (DWORD)k; return TRUE; }
    *L = 300; return GetComputerNameA(nm, L);
}
REXAPI BOOL WINAPI rex_GetComputerNameExA(int type, LPSTR buf, LPDWORD n)
{
    typedef BOOL (WINAPI *P)(int, LPSTR, LPDWORD); K214(P, "GetComputerNameExA"); char nm[304]; DWORD L;
    if (f) return f(type, buf, n);
    if (!n || (!buf && *n)) return no214(ERROR_INVALID_PARAMETER);
    if (!comp214(type, nm, &L)) return FALSE;
    if (!buf || *n <= L) { *n = L + 1; return no214(ERROR_MORE_DATA); }
    memcpy(buf, nm, L); buf[L] = 0; *n = L;
    return TRUE;
}
REXAPI BOOL WINAPI rex_GetComputerNameExW(int type, LPWSTR buf, LPDWORD n)
{
    typedef BOOL (WINAPI *P)(int, LPWSTR, LPDWORD); K214(P, "GetComputerNameExW"); char nm[304]; WCHAR w[304]; DWORD L; int k;
    if (f) return f(type, buf, n);
    if (!n || (!buf && *n)) return no214(ERROR_INVALID_PARAMETER);
    if (!comp214(type, nm, &L)) return FALSE;
    nm[L] = 0; k = MultiByteToWideChar(CP_ACP, 0, nm, -1, w, 304); L = k ? (DWORD)k - 1 : 0;
    if (!buf || *n <= L) { *n = L + 1; return no214(ERROR_MORE_DATA); }
    memcpy(buf, w, L * sizeof(WCHAR)); buf[L] = 0; *n = L;
    return TRUE;
}
/* the edition of the Windows a mode names (shimapi10.c); the question is only
 * for a program that knows Windows Vista and later: older versions have none */
int rexsh_product_info(DWORD *type);
REXAPI BOOL WINAPI rex_GetProductInfo(DWORD a, DWORD b, DWORD c, DWORD d, PDWORD type)
{
    DWORD t = 0; (void)b; (void)c; (void)d;
    if (!type) return FALSE;
    *type = 0;
    if (a < 6) return FALSE;
    rexsh_product_info(&t);
    *type = t;
    return TRUE;
}
