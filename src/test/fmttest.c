/* fmttest.c - FormatMessageW: wide inserts, widths, WININET's texts (src/uni/rexuni3.c, src/shim/shimapi103.c)
 * by the Retro Driver Consortium (initial development: ages2001)
 * FMTTEST [file]: a line for each check, "ok" or what came */
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
static FILE *g_f; static int g_bad;
static void check(const char *what, const WCHAR *got, DWORD n, const WCHAR *want)
{
    char g[300], w[300]; int ok = got && !lstrcmpW(got, want) && n == (DWORD)lstrlenW(want);
    WideCharToMultiByte(CP_ACP, 0, got ? got : L"(null)", -1, g, sizeof g, NULL, NULL); WideCharToMultiByte(CP_ACP, 0, want, -1, w, sizeof w, NULL, NULL);
    fprintf(g_f, "%-28s %s", what, ok ? "ok\n" : "WRONG "); if (!ok) { fprintf(g_f, "'%s' (%lu) for '%s', error %lu\n", g, n, w, GetLastError()); g_bad++; }
}
static DWORD va(WCHAR *b, DWORD cap, DWORD fl, const WCHAR *t, ...) { DWORD n; va_list a; va_start(a, t); b[0] = 0; n = FormatMessageW(fl | FORMAT_MESSAGE_FROM_STRING, t, 0, 0, b, cap, &a); va_end(a); return n; }
int main(int c, char **v)
{
    WCHAR b[300], *p = NULL; DWORD n; DWORD_PTR a[3]; HMODULE wi;
    g_f = c > 1 ? fopen(v[1], "w") : stdout; if (!g_f) return 1;
    n = va(b, 300, 0, L"%1 is not %2.", L"Rufus", L"official"); check("two wide inserts", b, n, L"Rufus is not official.");
    n = va(b, 300, 0, L"[%1!8s!] [%1!-8s!] %2!lu! %2!04X!%%", L"abc", 49152UL); check("widths, numbers, %%", b, n, L"[     abc] [abc     ] 49152 C000%");
    n = va(b, 300, 0, L"%1!*.*s!|", 6, 2, L"abcdef"); check("stars", b, n, L"    ab|");
    n = va(b, 300, 0, L"%1!hs!", "ansi"); check("ANSI insert", b, n, L"ansi");
    a[0] = (DWORD_PTR)L"one"; a[1] = 7; a[2] = (DWORD_PTR)L"three"; b[0] = 0;
    n = FormatMessageW(FORMAT_MESSAGE_FROM_STRING | FORMAT_MESSAGE_ARGUMENT_ARRAY, L"%3-%2!d!-%1%0 rest", 0, 0, b, 300, (va_list *)a); check("array, %0", b, n, L"three-7-one");
    n = FormatMessageW(FORMAT_MESSAGE_FROM_STRING | FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_IGNORE_INSERTS, L"%1 stays", 0, 0, (LPWSTR)&p, 0, NULL); check("allocated, ignored", p, n, L"%1 stays"); if (p) LocalFree(p);
    SetLastError(0); n = va(b, 4, 0, L"%1", L"too long"); fprintf(g_f, "%-28s %s %lu, error %lu\n", "short buffer", !n && GetLastError() == ERROR_INSUFFICIENT_BUFFER ? "ok" : (g_bad++, "WRONG"), n, GetLastError());
    n = FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL, 2, 0, b, 300, NULL); fprintf(g_f, "%-28s %s %lu: %ls\n", "system's text of error 2", n ? "ok" : (g_bad++, "WRONG"), n, b);
    wi = LoadLibraryA("WININET.DLL"); wi = GetModuleHandleA("WININET.DLL"); b[0] = 0;
    n = FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_FROM_HMODULE | FORMAT_MESSAGE_IGNORE_INSERTS, wi, 12163, 0, b, 300, NULL); fprintf(g_f, "%-28s %s module %p, %lu: %ls\n", "WININET's 12163", n ? "ok" : (g_bad++, "WRONG"), (void *)wi, n, b);
    fprintf(g_f, "%d wrong\nend\n", g_bad); if (g_f != stdout) fclose(g_f);
    return g_bad;
}
