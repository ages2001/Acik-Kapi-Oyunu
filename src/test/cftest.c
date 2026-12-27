/*
 * cftest.c - guest probe: the C functions of MSVCRT.DLL and NTDLL.DLL that came after Visual C++ 6
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *     CFTEST.EXE OUT [REXSHIM.DLL]        (see rxt.h; shimapi209.c, shimapi210.c)
 */
#include "rxt.h"
#include <time.h>
#define C __cdecl
typedef __int64 I64; typedef unsigned __int64 U64;
typedef struct { int sec, min, hour, mday, mon, year, wday, yday, isdst; } TM;
typedef struct { unsigned dev; unsigned short ino, mode; short nlink, uid, gid; unsigned rdev; I64 size, atime, mtime, ctime; } ST;
static void wide(const char *a, WCHAR *w) { while ((*w++ = (WCHAR)(BYTE)*a++) != 0) ; }
#define F(ret, name, args) typedef ret (C *P_##name) args; P_##name name = (P_##name)t_fn(#name)
#define TRUNC ((size_t)-1)

static void t_str(void)
{
    F(int, strcpy_s, (char *, size_t, const char *)); F(int, strcat_s, (char *, size_t, const char *)); F(int, strncpy_s, (char *, size_t, const char *, size_t)); F(int, strncat_s, (char *, size_t, const char *, size_t)); F(size_t, strnlen, (const char *, size_t)); F(char *, strtok_s, (char *, const char *, char **));
    F(int, wcscpy_s, (WCHAR *, size_t, const WCHAR *)); F(int, wcscat_s, (WCHAR *, size_t, const WCHAR *)); F(int, memcpy_s, (void *, size_t, const void *, size_t)); F(int, _strupr_s, (char *, size_t)); F(int, _itoa_s, (int, char *, size_t, int)); F(int, _ui64toa_s, (U64, char *, size_t, int)); F(int, _i64tow_s, (I64, WCHAR *, size_t, int)); F(I64, _strtoi64, (const char *, char **, int)); F(U64, _strtoui64, (const char *, char **, int));
    char b[16], *c, *e; WCHAR w[16], v[16]; char big[40];
    if (strcpy_s) { OK1(strcpy_s(b, 16, "hello") == 0 && !strcmp(b, "hello"), "strcpy_s"); OK1(strcpy_s(b, 3, "hello") == 34 && !b[0], "no room"); OK1(strcpy_s(NULL, 3, "x") == 22, "NULL"); b[0] = 'x'; OK1(strcpy_s(b, 16, NULL) == 22 && !b[0], "from NULL"); }
    if (strcat_s) { strcpy(b, "ab"); OK1(strcat_s(b, 16, "cd") == 0 && !strcmp(b, "abcd"), "strcat_s"); OK1(strcat_s(b, 6, "ef") == 34 && !b[0], "no room"); }
    if (strncpy_s) { OK1(strncpy_s(b, 16, "hello", 3) == 0 && !strcmp(b, "hel"), "strncpy_s"); OK1(strncpy_s(b, 4, "hello", TRUNC) == 80 && !strcmp(b, "hel"), "cut"); OK1(strncpy_s(b, 4, "hello", 4) == 34 && !b[0], "no room"); }
    if (strncat_s) { strcpy(b, "ab"); OK1(strncat_s(b, 16, "cdef", 2) == 0 && !strcmp(b, "abcd"), "strncat_s"); OK1(strncat_s(b, 6, "xyz", TRUNC) == 80 && !strcmp(b, "abcdx"), "cut"); }
    if (strnlen) OK1(strnlen("hello", 3) == 3 && strnlen("hello", 9) == 5, "strnlen"); if (strtok_s) { strcpy(b, ",a,,bc"); c = strtok_s(b, ",", &e); OK1(c && !strcmp(c, "a"), "first word"); c = strtok_s(NULL, ",", &e); OK1(c && !strcmp(c, "bc"), "second"); OK1(!strtok_s(NULL, ",", &e), "no more"); }
    if (wcscpy_s && wcscat_s) { wide("hello", v); OK1(wcscpy_s(w, 16, v) == 0 && !lstrcmpW(w, v), "wcscpy_s"); OK1(wcscpy_s(w, 5, v) == 34 && !w[0], "no room"); OK1(wcscat_s(w, 16, v) == 0 && !lstrcmpW(w, v), "wcscat_s"); }
    if (memcpy_s) { memset(b, 'x', 16); OK1(memcpy_s(b, 16, "abc", 3) == 0 && !memcmp(b, "abcx", 4), "memcpy_s"); OK1(memcpy_s(b, 2, "abc", 3) == 34 && !b[0] && !b[1] && b[2] == 'c', "no room: cleared"); }
    if (_strupr_s) { strcpy(b, "aBc1"); OK1(_strupr_s(b, 16) == 0 && !strcmp(b, "ABC1"), "_strupr_s"); }
    if (_itoa_s) { OK1(_itoa_s(-123, b, 16, 10) == 0 && !strcmp(b, "-123"), "_itoa_s"); OK1(_itoa_s(-1, b, 16, 16) == 0 && !strcmp(b, "ffffffff"), "hexadecimal"); OK1(_itoa_s(12345, b, 5, 10) == 34 && !b[0], "no room"); OK1(_itoa_s(5, b, 16, 1) == 22, "base 1"); }
    if (_ui64toa_s) OK1(_ui64toa_s(~(U64)0, big, 40, 10) == 0 && !strcmp(big, "18446744073709551615"), "_ui64toa_s"); if (_i64tow_s) { OK1(_i64tow_s((I64)-5000000000, w, 16, 10) == 0, "_i64tow_s"); wide("-5000000000", v); OK1(!lstrcmpW(w, v), "its letters"); }
    if (_strtoi64) { I64 x = _strtoi64("  -9223372036854775808z", &e, 10); OK2(x == (I64)1 << 63 && *e == 'z', "smallest, then %s", e); x = _strtoi64("9223372036854775808", &e, 10); OK1(x == ~((I64)1 << 63), "too large"); OK1(_strtoi64("0x1Fg", &e, 0) == 31 && *e == 'g', "hexadecimal"); OK1(_strtoi64("0755", &e, 0) == 493, "octal"); OK1(_strtoi64("xyz", &e, 10) == 0 && *e == 'x', "no number"); }
    if (_strtoui64) OK1(_strtoui64("18446744073709551615", &e, 10) == ~(U64)0 && !*e, "_strtoui64");
}
static void t_print(void)
{
    F(int, sprintf_s, (char *, size_t, const char *, ...)); F(int, _snprintf_s, (char *, size_t, size_t, const char *, ...)); F(int, swprintf_s, (WCHAR *, size_t, const WCHAR *, ...)); F(int, _scprintf, (const char *, ...)); F(int, sscanf_s, (const char *, const char *, ...)); F(int, swscanf_s, (const WCHAR *, const WCHAR *, ...)); F(int, _snwprintf_s, (WCHAR *, size_t, size_t, const WCHAR *, ...));
    char b[32], d[32], q[4]; WCHAR w[32], f[32], v[32]; int r, x = 0, y = 0; char ch = 0;
    if (sprintf_s) { r = sprintf_s(b, 32, "%d-%s", 42, "ab"); OK3(r == 5 && !strcmp(b, "42-ab"), "sprintf_s %d %s", r, b); r = sprintf_s(b, 4, "%s", "hello"); OK2(r == -1 && !b[0], "no room: %d", r); r = sprintf_s(b, 6, "%s", "hello"); OK2(r == 5 && !strcmp(b, "hello"), "just fits: %d", r); }
    if (_snprintf_s) { r = _snprintf_s(b, 4, TRUNC, "%s", "hello"); OK3(r == -1 && !strcmp(b, "hel"), "cut: %d %s", r, b); r = _snprintf_s(b, 32, 2, "%s", "hello"); OK3(r == -1 && !strcmp(b, "he"), "two letters: %d %s", r, b); r = _snprintf_s(b, 32, 10, "%s", "hello"); OK3(r == 5 && !strcmp(b, "hello"), "all: %d %s", r, b); }
    if (swprintf_s) { wide("%d %s", f); wide("abc", v); r = swprintf_s(w, 32, f, 7, v); wide("7 abc", v); OK2(r == 5 && !lstrcmpW(w, v), "swprintf_s %d", r); r = swprintf_s(w, 3, f, 7, v); OK2(r == -1 && !w[0], "no room: %d", r); if (_snwprintf_s) { r = _snwprintf_s(w, 4, TRUNC, f, 12, v); OK2(r == -1 && w[2] == ' ' && !w[3], "cut: %d", r); } }
    if (_scprintf) { r = _scprintf("%s %05d", "hello", 3); OK2(r == 11, "_scprintf %d", r); }
    if (sscanf_s) {
        r = sscanf_s("12 abc 0x1f", "%d %s %x", &x, d, 32, &y); OK4(r == 3 && x == 12 && y == 31, "sscanf_s %d: %d %d", r, x, y); OK2(!strcmp(d, "abc"), "word %s", d); q[0] = 'x'; r = sscanf_s("hello 5", "%s %d", q, 4, &x); OK3(r == 0 && !q[0], "a word too long: %d, %d", r, q[0]); r = sscanf_s("hello", "%3s%c", q, 4, &ch, 1); OK4(r == 2 && !strcmp(q, "hel") && ch == 'l', "width 3: %d %s %c", r, q, ch);
        r = sscanf_s("abc:def", "%[^:]:%s", d, 32, b, 32); OK4(r == 2 && !strcmp(d, "abc") && !strcmp(b, "def"), "a set: %d %s %s", r, d, b); r = sscanf_s("5%", "%d%%", &x); OK3(r == 1 && x == 5, "per cent: %d %d", r, x); r = sscanf_s("a b", "%*s %c", &ch, 1); OK3(r == 1 && ch == 'b', "one left out: %d %c", r, ch);
    }
    if (swscanf_s) { wide("77 xyz", w); wide("%d %s", f); r = swscanf_s(w, f, &x, v, 32); wide("xyz", f); OK4(r == 2 && x == 77 && !lstrcmpW(v, f), "swscanf_s %d %d %x", r, x, v[0]); }
}
static void t_path(void)
{
    F(int, _splitpath_s, (const char *, char *, size_t, char *, size_t, char *, size_t, char *, size_t)); F(int, _makepath_s, (char *, size_t, const char *, const char *, const char *, const char *)); F(int, _dupenv_s, (char **, size_t *, const char *)); F(int, getenv_s, (size_t *, char *, size_t, const char *)); F(int, wcstombs_s, (size_t *, char *, size_t, const WCHAR *, size_t)); F(int, mbstowcs_s, (size_t *, WCHAR *, size_t, const char *, size_t));
    F(void *, _aligned_malloc, (size_t, size_t)); F(void, _aligned_free, (void *)); F(void *, _aligned_realloc, (void *, size_t, size_t)); F(void *, _aligned_offset_malloc, (size_t, size_t, size_t)); F(int, _initterm_e, (int (C **)(void), int (C **)(void)));
    char d[8], p[64], n[64], x[16], b[80]; size_t k; WCHAR w[16]; int r; BYTE *m; int i;
    if (_splitpath_s) { r = _splitpath_s("C:\\dir.x\\sub\\name.tar.gz", d, 8, p, 64, n, 64, x, 16); OK2(r == 0, "_splitpath_s %d", r); OK4(!strcmp(d, "C:") && !strcmp(p, "\\dir.x\\sub\\") && !strcmp(n, "name.tar") && !strcmp(x, ".gz"), "%s %s %s", d, p, n); r = _splitpath_s("C:\\dir\\name", d, 8, p, 3, n, 64, x, 16); OK2(r == 34 && !d[0] && !n[0], "no room: %d", r); }
    if (_makepath_s) { r = _makepath_s(b, 80, "C", "\\dir", "name", "txt"); OK3(r == 0 && !strcmp(b, "C:\\dir\\name.txt"), "_makepath_s %d %s", r, b); r = _makepath_s(b, 6, "C", "\\dir", "name", "txt"); OK2(r == 34 && !b[0], "no room: %d", r); }
    if (getenv_s) { k = 0; r = getenv_s(&k, b, 80, "COMSPEC"); OK3(r == 0 && k == strlen(b) + 1 && k > 3, "getenv_s %d, %lu letters", r, (DWORD)k); r = getenv_s(&k, b, 80, "NO_SUCH_THING"); OK3(r == 0 && !k && !b[0], "none: %d, %lu", r, (DWORD)k); }
    if (wcstombs_s) { wide("hello", w); r = wcstombs_s(&k, b, 80, w, TRUNC); OK4(r == 0 && k == 6 && !strcmp(b, "hello"), "wcstombs_s %d, %lu: %s", r, (DWORD)k, b); r = wcstombs_s(&k, b, 3, w, TRUNC); OK4(r == 80 && k == 3 && !strcmp(b, "he"), "cut %d, %lu: %s", r, (DWORD)k, b); r = wcstombs_s(&k, NULL, 0, w, 0); OK3(r == 0 && k == 6, "how many: %d, %lu", r, (DWORD)k); r = wcstombs_s(&k, b, 80, w, 2); OK3(r == 0 && !strcmp(b, "he"), "two: %d %s", r, b); }
    if (mbstowcs_s) { r = mbstowcs_s(&k, w, 16, "abc", TRUNC); OK3(r == 0 && k == 4 && w[2] == 'c' && !w[3], "mbstowcs_s %d, %lu", r, (DWORD)k); }
    if (_aligned_malloc && _aligned_free && _aligned_realloc) for (i = 4; i <= 4096; i *= 2) { m = (BYTE *)_aligned_malloc(100, i); OK3(m && !((ULONG_PTR)m & (i - 1)), "aligned to %d: %p", i, m); if (!m) continue; memset(m, 0x5A, 100); m = (BYTE *)_aligned_realloc(m, 5000, i); OK3(m && !((ULONG_PTR)m & (i - 1)) && m[0] == 0x5A && m[99] == 0x5A, "larger, aligned to %d: %p", i, m); _aligned_free(m); }
    if (_aligned_offset_malloc) { m = (BYTE *)_aligned_offset_malloc(100, 64, 12); OK2(m && !((ULONG_PTR)(m + 12) & 63), "12 bytes in: %p", m); if (m && _aligned_free) _aligned_free(m); }
}
static void t_time(void)
{
    F(I64, _time64, (I64 *)); F(TM *, _gmtime64, (const I64 *)); F(TM *, _localtime64, (const I64 *)); F(I64, _mktime64, (TM *)); F(int, _stat64, (const char *, ST *)); F(int, _wstat64, (const WCHAR *, ST *));
    I64 a, b; TM *t, u; ST s; HANDLE h; DWORD k; WCHAR w[40]; static const struct { DWORD hi, lo; TM t; } G[] = { { 0, 0, { 0, 0, 0, 1, 0, 70, 4, 0, 0 } }, { 0, 951782400, { 0, 0, 0, 29, 1, 100, 2, 59, 0 } }, { 0, 1766404805, { 5, 0, 12, 22, 11, 125, 1, 355, 0 } }, { 1, 0, { 16, 28, 6, 7, 1, 206, 0, 37, 0 } } }; int i;
    if (_time64) { a = _time64(&b); OK2(a == b && a > 1500000000, "_time64 %lu", (DWORD)a); }
    if (_gmtime64) for (i = 0; i < 4; i++) { a = (I64)G[i].hi << 32 | G[i].lo; t = _gmtime64(&a); OK4(t && !memcmp(t, &G[i].t, sizeof *t), "time %d: year %d, day %d", i, t ? t->year : 0, t ? t->yday : 0); }
    if (_localtime64 && _mktime64) for (i = 1; i < 4; i++) { a = ((I64)G[i].hi << 32 | G[i].lo); t = _localtime64(&a); if (!OK2(t != NULL, "local time %d", i)) continue; u = *t; b = _mktime64(&u); OK4(b == a, "there and back %d: %lu instead of %lu", i, (DWORD)b, (DWORD)a); }
    if (_gmtime64) { a = -1; OK1(_gmtime64(&a) == NULL, "before 1970"); }
    h = CreateFileA("CFTEST.TMP", GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL); WriteFile(h, "12345", 5, &k, NULL); CloseHandle(h);
    if (_stat64) { memset(&s, 0xEE, sizeof s); i = _stat64("CFTEST.TMP", &s); OK4(i == 0 && s.size == 5 && (s.mode & 0xF000) == 0x8000, "_stat64 %d: %lu bytes, mode %x", i, (DWORD)s.size, s.mode); if (_time64) { a = _time64(NULL) - s.mtime; OK2(a > -5 && a < 100, "written %ld seconds ago", (long)a); } i = _stat64(".", &s); OK3(i == 0 && (s.mode & 0xF000) == 0x4000, "the folder: %d, mode %x", i, s.mode); i = _stat64("C:\\", &s); OK3(i == 0 && (s.mode & 0xF000) == 0x4000, "the drive: %d, mode %x", i, s.mode); OK1(_stat64("NOTHING.HER", &s) == -1, "nothing there"); }
    if (_wstat64) { wide("CFTEST.TMP", w); i = _wstat64(w, &s); OK3(i == 0 && s.size == 5, "_wstat64 %d: %lu bytes", i, (DWORD)s.size); } DeleteFileA("CFTEST.TMP");
}
static int C cmp(void *c, const void *a, const void *b) { (*(int *)c)++; return *(const int *)a - *(const int *)b; }
static int g_i; static int C i1(void) { g_i++; return 0; } static int C i2(void) { g_i++; return 7; }
static void t_misc(void)
{
    F(void, qsort_s, (void *, size_t, size_t, int (C *)(void *, const void *, const void *), void *)); F(void *, bsearch_s, (const void *, const void *, size_t, size_t, int (C *)(void *, const void *, const void *), void *)); F(int, _initterm_e, (int (C **)(void), int (C **)(void))); F(int, rand_s, (unsigned *)); F(int, atoi, (const char *)); F(int, _wcsicmp, (const WCHAR *, const WCHAR *)); F(size_t, strlen, (const char *)); F(int, _snprintf, (char *, size_t, const char *, ...)); F(double, sqrt, (double)); F(int *, _errno, (void)); F(double, floor, (double));
    int a[100], i, n = 0; int (C *v[3])(void); unsigned x = 0, y = 0; WCHAR p[8], q[8]; char b[16]; int *f;
    for (i = 0; i < 100; i++) a[i] = (i * 37) % 101; if (qsort_s) { qsort_s(a, 100, sizeof(int), cmp, &n); for (i = 1; i < 100 && a[i - 1] <= a[i]; i++) ; OK3(i == 100 && n > 100, "sorted up to %d with %d comparisons", i, n); if (bsearch_s) { i = 42; f = (int *)bsearch_s(&i, a, 100, sizeof(int), cmp, &n); OK1(f && *f == 42, "found"); i = 1000; OK1(!bsearch_s(&i, a, 100, sizeof(int), cmp, &n), "not found"); } }
    if (_initterm_e) { v[0] = i1; v[1] = NULL; v[2] = i1; OK1(_initterm_e(v, v + 3) == 0 && g_i == 2, "both called"); v[0] = i2; OK1(_initterm_e(v, v + 3) == 7 && g_i == 3, "ends at the first error"); } if (rand_s) OK1(!rand_s(&x) && !rand_s(&y) && x != y, "rand_s");
    if (atoi) OK1(atoi("42x") == 42, "atoi"); if (_wcsicmp) { wide("AbC", p); wide("aBc", q); OK1(!_wcsicmp(p, q), "_wcsicmp"); } if (strlen) OK1(strlen("hello") == 5, "strlen"); if (_snprintf) OK1(_snprintf(b, 16, "%d", 5) == 1 && b[0] == '5', "_snprintf"); if (sqrt) OK1(sqrt(9.0) == 3.0, "sqrt"); if (floor) OK1(floor(2.7) == 2.0, "floor"); if (_errno) OK1(_errno() != NULL, "_errno");
}
int main(int argc, char **argv)
{
    int r = t_begin(argc, argv); if (r) return r;
    t_say("strings, numbers"); t_str(); t_say("printing, reading"); t_print(); t_say("paths, environment, memory"); t_path(); t_say("times, files"); t_time(); t_say("the rest"); t_misc();
    return t_end("CFTEST");
}
