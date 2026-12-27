/*
 * vztest.c - guest probe: volumes by name, time zones, clocks, environment, registry copies, security descriptors
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *     VZTEST.EXE OUT [REXSHIM.DLL]        (see rxt.h; shimapi211.c, 213.c, 214.c)
 */
#include "rxt.h"
#define W WINAPI
typedef __int64 I64; typedef unsigned __int64 U64;
#define F(ret, name, args) typedef ret (W *P_##name) args; P_##name name = (P_##name)t_fn(#name)
#define ERR() SetLastError(0xDEADBEEF)
#define LE() GetLastError()
static void wide(const char *a, WCHAR *w) { while ((*w++ = (WCHAR)(BYTE)*a++) != 0) ; }
static const char *narrow(const WCHAR *w) { static char b[4][300]; static int i; char *d = b[i++ & 3]; int k; for (k = 0; k < 299 && w[k]; k++) d[k] = w[k] < 128 ? (char)w[k] : '?'; d[k] = 0; return d; }

static void t_volume(void)
{
    F(BOOL, GetVolumeNameForVolumeMountPointA, (LPCSTR, LPSTR, DWORD)); F(BOOL, GetVolumePathNameA, (LPCSTR, LPSTR, DWORD)); F(BOOL, GetVolumePathNamesForVolumeNameA, (LPCSTR, LPSTR, DWORD, LPDWORD));
    F(HANDLE, FindFirstVolumeA, (LPSTR, DWORD)); F(BOOL, FindNextVolumeA, (HANDLE, LPSTR, DWORD)); F(BOOL, FindVolumeClose, (HANDLE)); F(HANDLE, FindFirstVolumeMountPointA, (LPCSTR, LPSTR, DWORD)); F(BOOL, SetVolumeMountPointA, (LPCSTR, LPCSTR)); F(BOOL, DeleteVolumeMountPointA, (LPCSTR));
    F(HANDLE, CreateFileA, (LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE)); F(DWORD, GetFileAttributesA, (LPCSTR)); F(BOOL, GetVolumeInformationA, (LPCSTR, LPSTR, DWORD, LPDWORD, LPDWORD, LPDWORD, LPSTR, DWORD)); F(UINT, GetDriveTypeA, (LPCSTR)); F(DWORD, QueryDosDeviceA, (LPCSTR, LPSTR, DWORD)); F(BOOL, DefineDosDeviceA, (DWORD, LPCSTR, LPCSTR)); F(LONG, GetDiskSpaceInformationA, (LPCSTR, PVOID)); F(BOOL, GetDiskFreeSpaceA, (LPCSTR, LPDWORD, LPDWORD, LPDWORD, LPDWORD));
    char v[MAX_PATH], b[MAX_PATH], c[MAX_PATH], root[4], u[4]; DWORD n, s1 = 0, s2 = 1, a1, a2, a3, a4; HANDLE h; int i, found = 0; BOOL r; struct { U64 t, av, x[9]; DWORD spc, bps; } di;
    GetCurrentDirectoryA(MAX_PATH, b); root[0] = b[0]; root[1] = ':'; root[2] = '\\'; root[3] = 0;
    if (!GetVolumeNameForVolumeMountPointA || !GetVolumePathNameA || !GetVolumePathNamesForVolumeNameA || !FindFirstVolumeA || !FindNextVolumeA || !FindVolumeClose) return;
    r = GetVolumeNameForVolumeMountPointA(root, v, sizeof v); OK2(r, "volume name: error %lu", LE()); t_say("volume of %s: %s", root, v);
    OK2(strlen(v) == 49 && !memcmp(v, "\\\\?\\Volume{", 11) && !strcmp(v + 47, "}\\"), "its form: %s", v);
    ERR(); r = GetVolumeNameForVolumeMountPointA(root, b, 49); OK2(!r && LE() == ERROR_FILENAME_EXCED_RANGE, "49 characters: %lu", LE());
    root[2] = 0; ERR(); r = GetVolumeNameForVolumeMountPointA(root, b, sizeof b); OK2(!r && LE() == ERROR_INVALID_NAME, "no backslash: %lu", LE()); root[2] = '\\';
    GetTempPathA(MAX_PATH, c); ERR(); r = GetVolumeNameForVolumeMountPointA(c, b, sizeof b); OK3(!r && (LE() == 4390 || LE() == ERROR_INVALID_FUNCTION || LE() == ERROR_FILE_NOT_FOUND), "a folder %s: %lu", c, LE());
    n = 0; r = GetVolumePathNamesForVolumeNameA(v, b, sizeof b, &n); OK4(r && n == 5 && !strcmp(b, root) && !b[4], "its paths: %d %lu %s", r, n, b);
    ERR(); n = 0; r = GetVolumePathNamesForVolumeNameA(v, NULL, 0, &n); OK3(!r && LE() == ERROR_MORE_DATA && n == 5, "size asked: %lu %lu", LE(), n);
    ERR(); r = GetVolumePathNamesForVolumeNameA("\\\\?\\Volume{00000000-0000-0000-0000-000000000000}\\", b, sizeof b, &n); OK2(!r && LE() == ERROR_FILE_NOT_FOUND, "no such volume: %lu", LE());
    h = FindFirstVolumeA(b, sizeof b); OK2(h != INVALID_HANDLE_VALUE, "FindFirstVolume: %lu", LE());
    if (h != INVALID_HANDLE_VALUE) { i = 0; do { t_say("  volume %s", b); if (!strcmp(b, v)) found = 1; i++; } while (FindNextVolumeA(h, b, sizeof b)); OK2(LE() == ERROR_NO_MORE_FILES, "at the end: %lu", LE()); OK1(FindVolumeClose(h), "FindVolumeClose"); OK2(found, "ours is among the %d", i); }
    ERR(); h = FindFirstVolumeA(b, 49); OK2(h == INVALID_HANDLE_VALUE && LE() == ERROR_FILENAME_EXCED_RANGE, "FindFirstVolume, 49: %lu", LE());
#define PN(in, len, want, err) b[0] = 0; ERR(); r = GetVolumePathNameA(in, b, len); if (err) OK4(!r && LE() == (DWORD)(err), "path name of %s, %d: %d", in, len, r ? 0 : LE()); else OK4(r && !lstrcmpiA(b, want), "path name of %s, %d: %s", in, len, b)
    PN("C:\\", 260, "C:\\", 0); PN("c:\\", 260, "C:\\", 0); PN("C:\\no such\\folder", 260, "C:\\", 0); PN("C:\\", 3, "C:", 0); PN("C:\\", 2, "", ERROR_FILENAME_EXCED_RANGE); PN("C:/x/y", 260, "C:\\", 0); PN("\\\\?\\C:\\nothing", 260, "\\\\?\\C:\\", 0); PN("\\\\?\\C:\\nothing", 6, "", ERROR_FILENAME_EXCED_RANGE);
    PN("\\\\?\\InvalidDrive:\\x", 260, "", ERROR_INVALID_NAME); PN("some\\file", 260, root, 0); PN("", 260, "", ERROR_INVALID_PARAMETER);
    ERR(); h = FindFirstVolumeMountPointA ? FindFirstVolumeMountPointA(v, b, sizeof b) : INVALID_HANDLE_VALUE; OK2(h == INVALID_HANDLE_VALUE && LE() == ERROR_NO_MORE_FILES, "volumes on folders: %lu", LE());
    /* the name in the file functions */
    if (GetFileAttributesA) { n = GetFileAttributesA(v); OK2(n != 0xFFFFFFFFUL && (n & FILE_ATTRIBUTE_DIRECTORY), "attributes of the volume's root: %lX", n); }
    if (GetVolumeInformationA) { r = GetVolumeInformationA(v, b, sizeof b, &s1, NULL, NULL, c, sizeof c); OK2(r, "information by its name: %lu", LE()); r = GetVolumeInformationA(root, b, sizeof b, &s2, NULL, NULL, c, sizeof c); OK4(r && s1 == s2, "and by the letter: %d %lX %lX", r, s1, s2); strcpy(b, "\\\\?\\"); strcat(b, root); r = GetVolumeInformationA(b, c, sizeof c, &s1, NULL, NULL, NULL, 0); OK3(r && s1 == s2, "and %s: %lu", b, LE()); }
    if (CreateFileA) {
        strcpy(b, v); strcat(b, "VZ.TMP"); h = CreateFileA(b, GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_FLAG_DELETE_ON_CLOSE, NULL); OK3(h != INVALID_HANDLE_VALUE, "a file by the volume's name: %s %lu", b, LE()); if (h != INVALID_HANDLE_VALUE) { strcpy(c, root); strcat(c, "VZ.TMP"); OK2(GetFileAttributesA(c) != 0xFFFFFFFFUL, "it is there as %s", c); CloseHandle(h); }
        strcpy(b, v); b[48] = 0; h = CreateFileA(b, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL); OK3(h != INVALID_HANDLE_VALUE, "the volume itself: %s %lu", b, LE()); if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    }
    if (GetDriveTypeA) { u[0] = root[0]; u[1] = ':'; u[2] = 0; OK3(GetDriveTypeA(u) == GetDriveTypeA(root), "type of %s: %u", u, GetDriveTypeA(u)); u[1] = '?'; OK2(GetDriveTypeA(u) == DRIVE_NO_ROOT_DIR, "type of %s", u); }
    if (GetDiskSpaceInformationA && GetDiskFreeSpaceA) { n = (DWORD)GetDiskSpaceInformationA(root, &di); a1 = a2 = a3 = a4 = 0; GetDiskFreeSpaceA(root, &a1, &a2, &a3, &a4); OK4(!n && di.spc == a1 && di.bps == a2, "disk space %lX: %lu %lu", n, di.spc, di.bps); OK3((DWORD)di.t == a4 || (DWORD)di.t > a4, "clusters %lu, %lu", (DWORD)di.t, a4); OK2(GetDiskSpaceInformationA("Q:\\", &di) == (LONG)0x80070003L, "no such drive: %lX", GetDiskSpaceInformationA("Q:\\", &di)); }
    if (QueryDosDeviceA && DefineDosDeviceA && !(GetVersion() & 0x80000000UL)) {
        for (u[0] = 'P'; u[0] < 'Z'; u[0]++) { u[1] = ':'; u[2] = 0; if (!QueryDosDeviceA(u, b, sizeof b)) break; }
        r = DefineDosDeviceA(0, u, "C:\\"); OK3(r, "a letter for a folder, %s: %lu", u, LE()); n = QueryDosDeviceA(u, b, sizeof b); OK3(n && !memcmp(b, "\\??\\C:", 6), "what it stands for: %lu %s", n, b);
        u[2] = '\\'; u[3] = 0; ERR(); r = GetVolumeNameForVolumeMountPointA(u, b, sizeof b); OK2(!r && LE() == ERROR_INVALID_PARAMETER, "it is no volume: %lu", LE()); u[2] = 0; OK2(DefineDosDeviceA(DDD_REMOVE_DEFINITION, u, NULL), "removed: %lu", LE());
        r = DefineDosDeviceA(DDD_RAW_TARGET_PATH, u, "\\??\\C:\\"); OK2(r, "in the native form: %lu", LE()); n = QueryDosDeviceA(u, b, sizeof b); OK3(n && !memcmp(b, "\\??\\C:", 6), "what it stands for: %lu %s", n, b); strcpy(c, u); strcat(c, "\\BOOT.INI"); n = GetFileAttributesA ? GetFileAttributesA(c) : 0; OK3(n != 0xFFFFFFFFUL || GetFileAttributesA("C:\\BOOT.INI") == 0xFFFFFFFFUL, "a file there: %s %lX", c, n); DefineDosDeviceA(DDD_REMOVE_DEFINITION, u, NULL);
    }
    if (SetVolumeMountPointA && DeleteVolumeMountPointA) { ERR(); GetTempPathA(MAX_PATH, c); r = DeleteVolumeMountPointA(c); OK2(!r && LE() != 0xDEADBEEF, "no mount point: %lu", LE()); }
}

typedef struct { LONG Bias; WCHAR Std[32]; SYSTEMTIME sd; LONG sb; WCHAR Dlt[32]; SYSTEMTIME dd; LONG db; WCHAR Key[128]; BYTE off; } DTZ;
static void t_zone(void)
{
    F(DWORD, GetDynamicTimeZoneInformation, (DTZ *)); F(DWORD, EnumDynamicTimeZoneInformation, (DWORD, DTZ *)); F(BOOL, GetTimeZoneInformationForYear, (USHORT, const DTZ *, LPTIME_ZONE_INFORMATION)); F(DWORD, GetDynamicTimeZoneInformationEffectiveYears, (const DTZ *, LPDWORD, LPDWORD));
    F(BOOL, SystemTimeToTzSpecificLocalTime, (const TIME_ZONE_INFORMATION *, const SYSTEMTIME *, LPSYSTEMTIME)); F(BOOL, TzSpecificLocalTimeToSystemTime, (const TIME_ZONE_INFORMATION *, const SYSTEMTIME *, LPSYSTEMTIME)); F(BOOL, SystemTimeToTzSpecificLocalTimeEx, (const DTZ *, const SYSTEMTIME *, LPSYSTEMTIME));
    DTZ d, e; TIME_ZONE_INFORMATION z, y; DWORD r, i, n = 0, a, b; SYSTEMTIME s, l, t; int k;
    static const struct { short y, m, d, h, mi, wh; } to[] = { { 2004, 3, 27, 15, 59, 1 }, { 2004, 3, 27, 16, 0, 3 }, { 2004, 10, 30, 15, 59, 2 }, { 2004, 10, 30, 16, 0, 2 } }, back[] = { { 2004, 3, 28, 1, 59, 15 }, { 2004, 3, 28, 3, 0, 16 }, { 2004, 10, 31, 1, 0, 14 }, { 2004, 10, 31, 3, 0, 17 } };
    if (!GetDynamicTimeZoneInformation || !EnumDynamicTimeZoneInformation || !GetTimeZoneInformationForYear || !SystemTimeToTzSpecificLocalTime || !TzSpecificLocalTimeToSystemTime) return;
    r = GetDynamicTimeZoneInformation(&d); OK2(r <= 2, "GetDynamicTimeZoneInformation %lu", r); OK2(GetTimeZoneInformation(&z) == r && z.Bias == d.Bias && !lstrcmpW(z.StandardName, d.Std), "as the older one: %ld", z.Bias);
    t_say("zone: %s, key \"%s\", bias %ld", narrow(d.Std), narrow(d.Key), d.Bias); OK1(d.Key[0], "it has a key");
    for (i = 0; i < 400; i++) { r = EnumDynamicTimeZoneInformation(i, &e); if (r == ERROR_NO_MORE_ITEMS) break; OK3(!r, "zone %lu: %lu", i, r); if (!r) { n++; t_say("  %-44s %5ld %5ld  %s | %u.%u.%u.%u %u.%u.%u.%u", narrow(e.Key), e.Bias, e.db, narrow(e.Std), e.sd.wMonth, e.sd.wDayOfWeek, e.sd.wDay, e.sd.wHour, e.dd.wMonth, e.dd.wDayOfWeek, e.dd.wDay, e.dd.wHour); if (!lstrcmpiW(e.Key, d.Key)) { r = GetTimeZoneInformationForYear(1999, &e, &y); OK3(r && y.Bias == e.Bias, "its rules in 1999: %lu, %ld", r, y.Bias); } } }
    OK2(n > 5, "zones: %lu", n); OK1(EnumDynamicTimeZoneInformation(0, NULL) == ERROR_INVALID_PARAMETER, "no place for a zone");
    r = GetTimeZoneInformationForYear(2004, NULL, &y); OK3(r && y.Bias == d.Bias, "this zone in 2004: %lu, %ld", r, y.Bias);
    if (GetDynamicTimeZoneInformationEffectiveYears) { r = GetDynamicTimeZoneInformationEffectiveYears(&d, &a, &b); OK2(r == ERROR_FILE_NOT_FOUND || (!r && a <= b), "years with rules of their own: %lu", r); }
    memset(&z, 0, sizeof z); z.Bias = -600; z.DaylightBias = -60; z.StandardDate.wMonth = 10; z.StandardDate.wDay = 5; z.StandardDate.wHour = 3; z.DaylightDate.wMonth = 3; z.DaylightDate.wDay = 5; z.DaylightDate.wHour = 2;     /* 10 h east, last Sundays */
    for (k = 0; k < 4; k++) { memset(&s, 0, sizeof s); s.wYear = to[k].y; s.wMonth = to[k].m; s.wDay = to[k].d; s.wHour = to[k].h; s.wMinute = to[k].mi; r = SystemTimeToTzSpecificLocalTime(&z, &s, &l); OK4(r && l.wHour == to[k].wh, "local %d: %u:%02u", k, l.wHour, l.wMinute); if (k < 2) { r = TzSpecificLocalTimeToSystemTime(&z, &l, &t); OK4(r && t.wHour == s.wHour && t.wDay == s.wDay, "and back %d: %u.%u", k, t.wDay, t.wHour); } }
    for (k = 0; k < 4; k++) { memset(&s, 0, sizeof s); s.wYear = back[k].y; s.wMonth = back[k].m; s.wDay = back[k].d; s.wHour = back[k].h; s.wMinute = back[k].mi; r = TzSpecificLocalTimeToSystemTime(&z, &s, &l); OK4(r && l.wHour == back[k].wh, "utc %d: %u:%02u", k, l.wHour, l.wMinute); }
    memset(&s, 0, sizeof s); s.wYear = 2004; s.wMonth = 13; s.wDay = 1; ERR(); r = SystemTimeToTzSpecificLocalTime(&z, &s, &l); OK3(!r && LE() == ERROR_INVALID_PARAMETER, "month 13: %lu %lu", r, LE());
    if (SystemTimeToTzSpecificLocalTimeEx) { GetSystemTime(&s); r = SystemTimeToTzSpecificLocalTimeEx(NULL, &s, &l); GetLocalTime(&t); OK4(r && l.wHour == t.wHour, "local time now: %u, %u, error %lu", l.wHour, t.wHour, LE()); }
}
static void t_clock(void)
{
    F(void, GetSystemTimePreciseAsFileTime, (LPFILETIME)); F(BOOL, FileTimeToSystemTime, (const FILETIME *, LPSYSTEMTIME)); F(BOOL, QueryIdleProcessorCycleTime, (PULONG, U64 *)); F(BOOL, QueryUnbiasedInterruptTime, (U64 *));
    FILETIME f; SYSTEMTIME s; I64 a, b, d, big = 0; int i; U64 c[64], u; ULONG n;
#define V(x) (*(I64 *)&(x))
    if (GetSystemTimePreciseAsFileTime) {
        GetSystemTimePreciseAsFileTime(&f); a = V(f); GetSystemTime(&s); SystemTimeToFileTime(&s, &f); d = V(f) - a; OK2(d > -2000000 && d < 2000000, "away from the clock: %ld ms", (LONG)(d / 10000));
        for (i = 0; i < 20000; i++) { GetSystemTimePreciseAsFileTime(&f); b = V(f); if (b <= a && b != a) { OK2(0, "it went back by %ld", (LONG)(a - b)); break; } if (b - a > big && i > 10) big = b - a; a = b; }
        t_say("largest step in 20000 readings: %ld us", (LONG)(big / 10)); Sleep(300); GetSystemTimePreciseAsFileTime(&f); d = V(f) - a; OK2(d > 2500000 && d < 20000000, "after 300 ms: %ld ms", (LONG)(d / 10000)); GetSystemTime(&s); SystemTimeToFileTime(&s, &f); d = V(f) - a - d; OK2(d > -2000000 && d < 2000000, "away from the clock: %ld ms", (LONG)(d / 10000));
    }
    if (FileTimeToSystemTime) { f.dwLowDateTime = f.dwHighDateTime = 0xFFFFFFFFUL; ERR(); OK2(!FileTimeToSystemTime(&f, &s) && LE() == ERROR_INVALID_PARAMETER, "a negative time: %lu", LE()); f.dwLowDateTime = 0xD53E8000UL; f.dwHighDateTime = 0x019DB1DEUL; OK3(FileTimeToSystemTime(&f, &s) && s.wYear == 1970 && s.wDay == 1, "1970: %u.%u", s.wYear, s.wMonth); }
    if (QueryIdleProcessorCycleTime) { n = 0; ERR(); i = QueryIdleProcessorCycleTime(&n, NULL); u = LE(); OK4(i && u == 0xDEADBEEF && n >= 8 && !(n & 7), "how many processors: %d, %lu, %lu", i, n, (DWORD)u); n = sizeof c; memset(c, 0xCC, sizeof c); OK3(QueryIdleProcessorCycleTime(&n, c) && n >= 8 && c[0] != (U64)0xCCCCCCCCCCCCCCCC, "idle cycles: %lu, %lu M", n, (DWORD)(c[0] / 1000000)); }
    if (QueryUnbiasedInterruptTime) { ERR(); OK2(QueryUnbiasedInterruptTime(&u), "error %lu", LE()); ERR(); OK2(!QueryUnbiasedInterruptTime(NULL) && LE() == ERROR_INVALID_PARAMETER, "nowhere: %lu", LE()); }
}
static void t_env(void)
{
    F(DWORD, ExpandEnvironmentStringsA, (LPCSTR, LPSTR, DWORD)); F(DWORD, ExpandEnvironmentStringsW, (LPCWSTR, LPWSTR, DWORD)); F(BOOL, SetEnvironmentStringsW, (LPWCH)); F(LPWCH, GetEnvironmentStringsW, (void)); F(BOOL, FreeEnvironmentStringsW, (LPWCH)); F(BOOL, GetComputerNameExA, (int, LPSTR, LPDWORD)); F(BOOL, GetProductInfo, (DWORD, DWORD, DWORD, DWORD, LPDWORD));
    char b[300]; WCHAR w[64], v[64], *old; DWORD n; int i; static const struct { const char *in, *out; int cap, ret; } t[] = { { "Long long value", "Lbcdefghijklmnopqrstuv", 2, 16 }, { "Long long value", "Long long value", 16, 16 }, { "%TVAR% long long", "", 4, 15 }, { "%TVAR% long long", "WINE", 5, 15 }, { "%TVAR% long long", "WINE long long", 15, 15 }, { "%TVAR%%TVAR% long", "WINEWINE", 9, 14 }, { "%TVAR2% long long", "%TVAR2% long long", 18, 18 }, { "%TVAR long long", "%Tcdefghijklmnopqrstuv", 3, 16 } };
    SetEnvironmentVariableA("TVAR", "WINE");
    if (ExpandEnvironmentStringsW) for (i = 0; i < 8; i++) { WCHAR in[64]; wide(t[i].in, in); wide("abcdefghijklmnopqrstuv", w); wide(t[i].out, v); n = ExpandEnvironmentStringsW(in, w, t[i].cap); OK4(n == (DWORD)t[i].ret && !lstrcmpW(w, v), "expand %d: %lu %s", i, n, narrow(w)); }
    if (ExpandEnvironmentStringsA) { n = ExpandEnvironmentStringsA("%TVAR% x %SystemRoot%", b, sizeof b); OK4(n == strlen(b) + 1 && !memcmp(b, "WINE x ", 7), "expand A: %lu %s, %d", n, b, (int)strlen(b)); n = ExpandEnvironmentStringsA("%TVAR% x", NULL, 0); OK2(n == 8, "its size: %lu", n); n = ExpandEnvironmentStringsA("abc", b, 0x20000); OK3(n == 4 && !strcmp(b, "abc"), "a large buffer: %lu %s", n, b); }
    {   F(DWORD, GetEnvironmentVariableA, (LPCSTR, LPSTR, DWORD)); F(DWORD, GetEnvironmentVariableW, (LPCWSTR, LPWSTR, DWORD)); F(BOOL, SetEnvironmentVariableA, (LPCSTR, LPCSTR));
        if (GetEnvironmentVariableA && GetEnvironmentVariableW && SetEnvironmentVariableA) {
            ERR(); n = GetEnvironmentVariableA("VZ no such", NULL, 0); OK3(!n && LE() == ERROR_ENVVAR_NOT_FOUND, "a missing one's size: %lu, %lu", n, LE()); wide("VZ no such", w); ERR(); n = GetEnvironmentVariableW(w, NULL, 0); OK3(!n && LE() == ERROR_ENVVAR_NOT_FOUND, "W: %lu, %lu", n, LE());
            OK2(SetEnvironmentVariableA("VZE", ""), "an empty one: %lu", LE()); ERR(); n = GetEnvironmentVariableA("vze", NULL, 0); OK3(n == 1 && LE() == 0xDEADBEEF, "its size: %lu, %lu", n, LE()); b[0] = 'x'; n = GetEnvironmentVariableA("VZE", b, 10); OK3(!n && !b[0] && LE() == 0xDEADBEEF, "its value: %lu, %lu", n, LE());
            SetEnvironmentVariableA("VZF", "after"); n = GetEnvironmentVariableA("VZF", b, 10); OK3(n == 5 && !strcmp(b, "after"), "the next one: %lu %s", n, b); SetEnvironmentVariableA("VZE", "now"); n = GetEnvironmentVariableA("VZE", b, 10); OK3(n == 3 && !strcmp(b, "now"), "a value for it: %lu %s", n, b); n = GetEnvironmentVariableA("VZE", b, 3); OK2(n == 4, "3 characters: %lu", n);
            SetEnvironmentVariableA("VZE", NULL); SetEnvironmentVariableA("VZF", NULL); OK1(!GetEnvironmentVariableA("VZE", NULL, 0) && !GetEnvironmentVariableA("VZF", NULL, 0), "both removed");
        } }
    if (SetEnvironmentStringsW && GetEnvironmentStringsW && FreeEnvironmentStringsW) {
        static const char e1[] = "one=two=three four=five\0vztest=1\0"; WCHAR blk[64]; for (i = 0; i < (int)sizeof e1; i++) blk[i] = (WCHAR)(BYTE)e1[i];
        SetEnvironmentVariableA("VZ1", "yes"); old = GetEnvironmentStringsW(); OK1(old != NULL, "GetEnvironmentStringsW"); OK2(SetEnvironmentStringsW(blk), "SetEnvironmentStringsW %lu", LE()); b[0] = 0; n = GetEnvironmentVariableA("one", b, sizeof b); OK3(n == 19 && !strcmp(b, "two=three four=five"), "one: %lu %s", n, b); OK1(!GetEnvironmentVariableA("VZ1", b, sizeof b) && !GetEnvironmentVariableA("PATH", b, sizeof b), "the others are gone");
        OK2(SetEnvironmentStringsW(old), "back: %lu", LE()); OK2(GetEnvironmentVariableA("VZ1", b, sizeof b) == 3 && !strcmp(b, "yes"), "VZ1 again: %s", b); OK1(!GetEnvironmentVariableA("one", b, sizeof b), "one is gone"); FreeEnvironmentStringsW(old); wide("noequal", w); w[8] = 0; ERR(); OK2(!SetEnvironmentStringsW(w) && LE() == ERROR_INVALID_PARAMETER, "no \"=\": %lu", LE());
    }
    SetEnvironmentVariableA("TVAR", NULL);
    if (GetComputerNameExA) for (i = 0; i < 8; i++) { n = 0; ERR(); OK4(!GetComputerNameExA(i, NULL, &n) && LE() == ERROR_MORE_DATA && n > 0, "name %d, its size: %lu, %lu", i, LE(), n); n = sizeof b; OK3(GetComputerNameExA(i, b, &n) && n == strlen(b), "name %d: %s", i, b); }
    if (GetProductInfo) { n = 77; OK2(!GetProductInfo(5, 1, 3, 0, &n) && !n, "edition for 5.1: %lu", n); n = 77; OK2(GetProductInfo(6, 1, 0, 0, &n) && n != 77, "edition for 6.1: %lu", n); }
}
static void t_reg(void)
{
    F(LONG, RegCopyTreeW, (HKEY, LPCWSTR, HKEY)); F(LONG, RegRenameKey, (HKEY, LPCWSTR, LPCWSTR)); F(LONG, RegLoadMUIStringW, (HKEY, LPCWSTR, LPWSTR, DWORD, LPDWORD, DWORD, LPCWSTR)); F(LONG, RegOpenCurrentUser, (REGSAM, PHKEY)); F(BOOL, IsWellKnownSid, (PSID, int)); F(LONG, PackageFamilyNameFromFullName, (LPCWSTR, UINT *, LPWSTR)); F(DWORD, GetConsoleProcessList, (LPDWORD, DWORD)); F(LONG, GetCurrentPackageInfo, (UINT, UINT *, BYTE *, UINT *)); F(LONG, RegDeleteTreeW, (HKEY, LPCWSTR));
    HKEY k, a, b, c; LONG r; DWORD n, ty, v; char s[64]; WCHAR w[100], x[64]; UINT u;
    r = RegCreateKeyExA(HKEY_CURRENT_USER, "Software\\RexVz", 0, NULL, 0, KEY_ALL_ACCESS, NULL, &k, NULL); OK2(!r, "a key: %ld", r); if (r) return;
    RegCreateKeyExA(k, "one", 0, NULL, 0, KEY_ALL_ACCESS, NULL, &a, NULL); RegSetValueExA(a, "text", 0, REG_SZ, (const BYTE *)"hello", 6); v = 77; RegSetValueExA(a, "number", 0, REG_DWORD, (BYTE *)&v, 4); RegCreateKeyExA(a, "below", 0, NULL, 0, KEY_ALL_ACCESS, NULL, &c, NULL); RegSetValueExA(c, "", 0, REG_SZ, (const BYTE *)"deep", 5); RegCloseKey(c); RegCreateKeyExA(k, "two", 0, NULL, 0, KEY_ALL_ACCESS, NULL, &b, NULL);
    if (RegCopyTreeW) { r = RegCopyTreeW(a, NULL, b); OK2(!r, "RegCopyTreeW %ld", r); n = sizeof s; r = RegQueryValueExA(b, "text", NULL, &ty, (BYTE *)s, &n); OK4(!r && !strcmp(s, "hello") && ty == REG_SZ, "the text: %ld %lu %s", r, ty, r ? "" : s); n = 4; v = 0; r = RegQueryValueExA(b, "number", NULL, &ty, (BYTE *)&v, &n); OK3(!r && v == 77, "the number: %ld %lu", r, v); r = RegOpenKeyExA(b, "below", 0, KEY_READ, &c); OK2(!r, "the key below: %ld", r); if (!r) { n = sizeof s; r = RegQueryValueExA(c, "", NULL, &ty, (BYTE *)s, &n); OK2(!r && !strcmp(s, "deep"), "its value: %ld", r); RegCloseKey(c); } }
    RegCloseKey(b); if (RegRenameKey) { wide("two", w); wide("three", x); r = RegRenameKey(k, w, x); OK2(!r, "RegRenameKey %ld", r); r = RegOpenKeyExA(k, "three\\below", 0, KEY_READ, &c); OK2(!r, "its new name: %ld", r); if (!r) RegCloseKey(c); OK1(RegOpenKeyExA(k, "two", 0, KEY_READ, &c) == ERROR_FILE_NOT_FOUND, "the old one is gone"); }
    if (RegLoadMUIStringW) { static const char mu[] = "@kernel32.dll,-99999"; RegSetValueExA(a, "mui", 0, REG_SZ, (const BYTE *)mu, sizeof mu); wide("mui", w); n = 0; r = RegLoadMUIStringW(a, w, x, sizeof x, &n, 0, NULL); OK2(r != 0, "no such text: %ld", r); wide("text", w); r = RegLoadMUIStringW(a, w, x, sizeof x, &n, 0, NULL); OK2(r != 0, "no resource's name: %ld", r); }
    RegCloseKey(a); if (RegDeleteTreeW) { wide("Software\\RexVz", w); RegCloseKey(k); r = RegDeleteTreeW(HKEY_CURRENT_USER, w); OK2(!r, "RegDeleteTreeW %ld", r); } else RegCloseKey(k);
    if (RegOpenCurrentUser) { r = RegOpenCurrentUser(KEY_READ, &c); OK2(!r, "RegOpenCurrentUser %ld", r); if (!r) { r = RegOpenKeyExA(c, "Control Panel", 0, KEY_READ, &a); OK2(!r, "Control Panel there: %ld", r); if (!r) RegCloseKey(a); RegCloseKey(c); } }
    if (IsWellKnownSid) { static BYTE ev[] = { 1, 1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0 }, ad[] = { 1, 2, 0, 0, 0, 0, 0, 5, 32, 0, 0, 0, 0x20, 2, 0, 0 }; OK1(IsWellKnownSid(ev, 1) && !IsWellKnownSid(ev, 26), "everyone"); OK1(IsWellKnownSid(ad, 26) && !IsWellKnownSid(ad, 1), "administrators"); }
    if (PackageFamilyNameFromFullName) { wide("Company.App_1.2.3.4_x86__8wekyb3d8bbwe", w); u = 64; r = PackageFamilyNameFromFullName(w, &u, x); wide("Company.App_8wekyb3d8bbwe", w); OK4(!r && !lstrcmpW(x, w) && u == 26, "a package's family: %ld %u %s", r, u, r ? "" : narrow(x)); }
    if (GetCurrentPackageInfo) { u = 0; r = GetCurrentPackageInfo(0x10, &u, NULL, NULL); OK2(r == 15700, "no package: %ld", r); }
    if (GetConsoleProcessList) { DWORD l[8]; memset(l, 0, sizeof l); n = GetConsoleProcessList(l, 8); OK3(n >= 1 && (l[0] == GetCurrentProcessId() || l[1] == GetCurrentProcessId() || l[2] == GetCurrentProcessId()), "processes of this console: %lu, the first %lu", n, l[0]); }
}
int main(int argc, char **argv)
{
    if (t_begin(argc, argv)) return 2;
    t_say("volumes"); t_volume(); t_say("time zones"); t_zone(); t_say("clocks"); t_clock(); t_say("environment"); t_env(); t_say("registry"); t_reg();
    return t_end("VZTEST");
}
