/*
 * wsptest.c - RetroExtender probe: USER32's wsprintf family
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * WSPTEST output-file [s]
 *
 * Prints what wsprintfA and wsprintfW make of formats of later systems (%p,
 * %I64d ...) and of a few old ones.  With "s" the functions come from
 * REXSHIM.DLL in the probe's folder, otherwise from USER32; the two outputs
 * of a system that knows the formats must not differ.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

typedef int (__cdecl *P_WA)(LPSTR, LPCSTR, ...);
typedef int (__cdecl *P_WW)(LPWSTR, LPCWSTR, ...);
static FILE *out; static P_WA fa; static P_WW fw;
static char ab[4096], xb[4096]; static WCHAR wb[4096];

static void showa(const char *f, int r) { fprintf(out, "A  %-22s = %3d [%s]\n", f, r, ab); }
static void showw(const char *f, int r)
{
    int i;
    for (i = 0; wb[i] && i < 4000; i++) xb[i] = wb[i] < 0x80 ? (char)wb[i] : '?';
    xb[i] = 0;
    fprintf(out, "W  %-22s = %3d [%s]\n", f, r, xb);
}
/* a system without a format reads the arguments after it from the wrong place: that may fault */
#define T(f, args) do { memset(ab, 0x7E, 64); ab[64] = 0; __try { showa(f, fa args); } __except (EXCEPTION_EXECUTE_HANDLER) { fprintf(out, "A  %-22s faults\n", f); } fflush(out); } while (0)
#define U(f, args) do { memset(wb, 0, 128); __try { showw(f, fw args); } __except (EXCEPTION_EXECUTE_HANDLER) { fprintf(out, "W  %-22s faults\n", f); } fflush(out); } while (0)

int main(int argc, char **argv)
{
    HMODULE m = NULL; __int64 big = ((__int64)0x12345678 << 32) | 0x9ABCDEF0UL, neg = -5; char *p; static char lng[1100]; int r;
    if (argc < 2 || (out = fopen(argv[1], "w")) == NULL) return 2;
    if (argc > 2 && argv[2][0] == 's') {
        char n[MAX_PATH];
        GetModuleFileNameA(NULL, n, sizeof n); p = strrchr(n, '\\'); if (p) lstrcpyA(p + 1, "REXSHIM.DLL");
        m = LoadLibraryA(n);
        if (!m) { fprintf(out, "REXSHIM.DLL not loaded, error %lu\n", GetLastError()); return 3; }
    } else m = LoadLibraryA("USER32.DLL");
    fa = (P_WA)GetProcAddress(m, "wsprintfA"); fw = (P_WW)GetProcAddress(m, "wsprintfW");
    if (!fa || !fw) { fprintf(out, "not exported\n"); return 4; }
    T("%p", (ab, "%p", (void *)0x12AB));
    T("0x%p|", (ab, "0x%p|", (void *)0xCAFE0001UL));
    T("%-12p|", (ab, "%-12p|", (void *)0x12AB));
    T("%I64d %s", (ab, "%I64d %s", big, "after"));
    T("%I64d %s (-5)", (ab, "%I64d %s", neg, "after"));
    T("%I64u|%I64x|%I64X", (ab, "%I64u|%I64x|%I64X", big, big, big));
    T("%020I64d|%-20I64d|", (ab, "%020I64d|%-20I64d|", neg, neg));
    T("%.6I64d|%#I64x|", (ab, "%.6I64d|%#I64x|", neg, big));
    T("%I32d|%I32u|%Id", (ab, "%I32d|%I32u|%Id", -7, -7, -7));
    T("%s|%S|%p", (ab, "%s|%S|%p", "narrow", L"wide", (void *)1));
    T("%hs|%ls|%ws|%p", (ab, "%hs|%ls|%ws|%p", "narrow", L"wide", L"wide", (void *)1));
    T("%10s|%-10s|%.3s|%p", (ab, "%10s|%-10s|%.3s|%p", "abcde", "abcde", "abcde", (void *)1));
    T("%c%C|%5c|%p", (ab, "%c%C|%5c|%p", 'a', 'b', 'c', (void *)1));
    T("%d|%5d|%05d|%-5d|%p", (ab, "%d|%5d|%05d|%-5d|%p", -42, -42, -42, -42, (void *)1));
    T("%x|%X|%#x|%#X|%08lx|%p", (ab, "%x|%X|%#x|%#X|%08lx|%p", 0xAB, 0xAB, 0xAB, 0xAB, 0xABL, (void *)1));
    T("%hd|%hu|%i|%p", (ab, "%hd|%hu|%i|%p", 0x1FFFF, 0x1FFFF, 7, (void *)1));
    T("%06.4d|%#-8x|%#8x|%p", (ab, "%06.4d|%#-8x|%#8x|%p", -5, 0xAB, 0xAB, (void *)1));
    T("%08s|%-08s|%05c|%p", (ab, "%08s|%-08s|%05c|%p", "abc", "abc", 'a', (void *)1));
    T("100%% %p", (ab, "100%% %p", (void *)1));
    T("%d %s %x (old)", (ab, "%d %s %x", 5, "five", 5));
    /* old formats only: the system's own answer everywhere, the measure for the lines above */
    T("%.6d|%6.4d|%-8.4d|%06.4d", (ab, "%.6d|%6.4d|%-8.4d|%06.4d", -5, -5, -5, -5));
    T("%.6u|%6.4u|%.0u|%.0d", (ab, "%.6u|%6.4u|%.0u|%.0d", 5, 5, 0, 0));
    T("%hd|%hu|%hx", (ab, "%hd|%hu|%hx", 0x1FFFF, 0x1FFFF, 0x1FFFF));
    T("%#8x|%#08x|%#-8x|%#d", (ab, "%#8x|%#08x|%#-8x|%#d", 0xAB, 0xAB, 0xAB, 5));
    T("%08s|%-08s|%.0s|", (ab, "%08s|%-08s|%.0s|", "abc", "abc", "abc"));
    T("%05c|%-5c|%-05c|", (ab, "%05c|%-5c|%-05c|", 'a', 'b', 'c'));
    T("%s (no text)", (ab, "%s", (char *)0));
    T("%y|%5y|%z%", (ab, "%y|%5y|%z%"));
    U("%p", (wb, L"%p", (void *)0x12AB));
    U("0x%p|", (wb, L"0x%p|", (void *)0xCAFE0001UL));
    U("%I64d %s", (wb, L"%I64d %s", big, L"after"));
    U("%I64u|%I64x|%I64X", (wb, L"%I64u|%I64x|%I64X", big, big, big));
    U("%s|%S|%hs|%ls|%p", (wb, L"%s|%S|%hs|%ls|%p", L"wide", "narrow", "narrow", L"wide", (void *)1));
    U("%10s|%-10s|%.3s|%p", (wb, L"%10s|%-10s|%.3s|%p", L"abcde", L"abcde", L"abcde", (void *)1));
    U("%10S|%-10S|%.3S|%p", (wb, L"%10S|%-10S|%.3S|%p", "abcde", "abcde", "abcde", (void *)1));
    U("%c%C|%p", (wb, L"%c%C|%p", 'a', 'b', (void *)1));
    U("%d %s %x (old)", (wb, L"%d %s %x", 5, L"five", 5));
    memset(lng, 'z', 1090); memcpy(lng, "%p", 2); lng[1090] = 0;
    memset(ab, 0, sizeof ab); r = fa(ab, lng, (void *)0x12AB); fprintf(out, "A  long: returns %d, length %d\n", r, lstrlenA(ab));
    memcpy(lng, "%s", 2); memset(ab, 0, sizeof ab); r = fa(ab, lng, "0123456789"); fprintf(out, "A  long, old: returns %d, length %d\n", r, lstrlenA(ab));
    fprintf(out, "done\n"); fclose(out);
    return 0;
}
