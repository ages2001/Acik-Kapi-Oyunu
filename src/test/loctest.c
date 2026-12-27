/*
 * loctest.c - LOCTEST.EXE: locales, dates, times and searching in text
 *             (src/shim/shimapi166.c), checked against what Windows answers
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   LOCTEST [REXSHIM.DLL]     with REXSHIM.DLL its functions are used, else
 *                             the system's (a function that is not there is
 *                             counted as failed)
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

static HMODULE shim; static int ok, bad;
static FARPROC fn(const char *n)
{
    FARPROC p = shim ? GetProcAddress(shim, n) : NULL;
    if (!p) p = GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), n);
    return p;
}
static void is(const char *what, const char *got, const char *want)
{ if (!strcmp(got, want)) ok++; else { bad++; printf("FAILED %s: \"%s\", not \"%s\"\n", what, got, want); } }
static void num(const char *what, long got, long want)
{ if (got == want) ok++; else { bad++; printf("FAILED %s: %ld, not %ld\n", what, got, want); } }
#define F(r, name, args) r (WINAPI *p##name) args = (r (WINAPI *) args)fn(#name); if (!p##name) { printf("no %s\n", #name); bad++; } else

int main(int c, char **v)
{
    static const SYSTEMTIME t = { 2007, 1, 2, 30, 9, 5, 7, 0 };         /* Tuesday, 30 January 2007, 9:05:07 */
    char b[128]; WCHAR w[128]; int found;
    if (c > 1 && (shim = LoadLibraryA(v[1])) == NULL) { printf("no %s\n", v[1]); return 1; }
    { F(BOOL, IsValidLocale, (LCID, DWORD)) {
        static const LCID l[] = { 0x0409, 0x0809, 0x0407, 0x040C, 0x0C0A, 0x040A, 0x0410, 0x0416, 0x041D, 0x0415 }; int i; char n[40];
        for (i = 0; i < 10; i++) { sprintf(n, "IsValidLocale %04lX", l[i]); num(n, pIsValidLocale(l[i], 1) != 0, 1); num(n, pIsValidLocale(l[i], 2) != 0, 1); }
        num("IsValidLocale 3FFF", pIsValidLocale(0x3FFF, 2), 0);
    } }
    { F(BOOL, IsValidLocaleName, (LPCWSTR)) { num("es-ES", pIsValidLocaleName(L"es-ES") != 0, 1); num("fr-FR", pIsValidLocaleName(L"fr-FR") != 0, 1); num("\"\"", pIsValidLocaleName(L"") != 0, 1); num("zz-ZZ", pIsValidLocaleName(L"zz-ZZ"), 0); } }
    { F(int, GetDateFormatA, (LCID, DWORD, const SYSTEMTIME *, LPCSTR, LPSTR, int)) {
#define D(l, f, p, want) b[0] = 0; pGetDateFormatA(l, f, &t, p, b, sizeof b); is("GetDateFormatA " #l " " #f " " #p, b, want);
        D(0x0409, 0, "yyyy-MM-dd", "2007-01-30")
        D(0x0409, 0, "dddd, MMMM d, yy", "Tuesday, January 30, 07")
        D(0x0409, 0, "'day' d", "day 30")
        D(0x0407, 0, "dddd, d. MMMM yyyy", "Dienstag, 30. Januar 2007")
        D(0x040C, 0, "dddd d MMMM yyyy", "mardi 30 janvier 2007")
        D(0x0409, 8 | LOCALE_NOUSEROVERRIDE, NULL, strchr(b, ',') ? "January, 2007" : "January 2007")         /* (with a comma before Windows Vista) */
        D(0x0409, 0x40000000UL, "M/d", "1/30")
        num("GetDateFormatA, size asked", pGetDateFormatA(0x0409, 0, &t, "yyyy-MM-dd", NULL, 0), 11);
        SetLastError(0); num("GetDateFormatA, too small", pGetDateFormatA(0x0409, 0, &t, "yyyy-MM-dd", b, 5), 0); num("  its error", GetLastError(), ERROR_INSUFFICIENT_BUFFER);
    } }
    { F(int, GetTimeFormatA, (LCID, DWORD, const SYSTEMTIME *, LPCSTR, LPSTR, int)) {
        b[0] = 0; pGetTimeFormatA(0x0409, 0, &t, "HH:mm:ss", b, sizeof b); is("GetTimeFormatA HH:mm:ss", b, "09:05:07");
        b[0] = 0; pGetTimeFormatA(0x0409, LOCALE_NOUSEROVERRIDE, &t, NULL, b, sizeof b); is("GetTimeFormatA", b, "9:05:07 AM");
        b[0] = 0; pGetTimeFormatA(0x0409, 2 | LOCALE_NOUSEROVERRIDE, &t, NULL, b, sizeof b); is("GetTimeFormatA, no seconds", b, "9:05 AM");
        b[0] = 0; pGetTimeFormatA(0x0409, 0, &t, "h.mm tt", b, sizeof b); is("GetTimeFormatA h.mm tt", b, "9.05 AM");
    } }
    { F(int, GetDateFormatW, (LCID, DWORD, const SYSTEMTIME *, LPCWSTR, LPWSTR, int)) { w[0] = 0; pGetDateFormatW(0x0409, 0x10, &t, L"yyyy MMM", w, 128); sprintf(b, "%ls", w); is("GetDateFormatW, left to right", b, "2007 Jan"); } }
    { F(int, FindNLSString, (LCID, DWORD, LPCWSTR, int, LPCWSTR, int, int *)) {
        num("find", pFindNLSString(0x0409, 0x400000, L"The quick brown fox", -1, L"quick", -1, &found), 4); num("  length", found, 5);
        SetLastError(0); num("find, other case", pFindNLSString(0x0409, 0x400000, L"The quick brown fox", -1, L"QUICK", -1, &found), -1); num("  its error", GetLastError(), 0);
        num("find, case ignored", pFindNLSString(0x0409, 0x400000 | NORM_IGNORECASE, L"The quick brown fox", -1, L"QUICK", -1, &found), 4);
        num("find from the end", pFindNLSString(0x0409, 0x800000, L"o one two o", -1, L"o", -1, &found), 10);
        num("starts with", pFindNLSString(0x0409, 0x100000, L"abcabc", -1, L"abc", -1, &found), 0); num("starts with, not", pFindNLSString(0x0409, 0x100000, L"xabc", -1, L"abc", -1, &found), -1);
        num("ends with", pFindNLSString(0x0409, 0x200000, L"abcabc", -1, L"abc", -1, &found), 3); num("ends with, not", pFindNLSString(0x0409, 0x200000, L"abcx", -1, L"abc", -1, &found), -1);
        num("find, part of the text", pFindNLSString(0x0409, 0x400000, L"abcabc", 3, L"cab", 3, &found), -1);
    } }
    { F(DWORD, VerLanguageNameA, (DWORD, LPSTR, DWORD)) { b[0] = 0; pVerLanguageNameA(0x0409, b, sizeof b); num("VerLanguageNameA 0409 begins with English", strstr(b, "English") != NULL || strstr(b, "U.S.") != NULL, 1); } }
    printf("%d right, %d failed\n", ok, bad);
    return bad != 0;
}
