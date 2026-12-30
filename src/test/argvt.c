/*
 * argvt.c - guest probe: the command line as a wide-character program hears it
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   ARGVT FILE [anything]        a line for each argument, then comparisons that must differ and must match
 */
#include <windows.h>
#include <stdio.h>
static FILE *o; static int bad;
static void w(const char *n, LPCWSTR s) { int i; fprintf(o, "%s [", n); for (i = 0; s && s[i] && i < 200; i++) fputc(s[i] < 127 && s[i] > 31 ? s[i] : '?', o); fprintf(o, "] %d\n", s ? lstrlenW(s) : -1); }
static void is(const char *n, int got, int want) { if (got != want) bad++; fprintf(o, "  %-46s %4d  %s\n", n, got, got == want ? "right" : "WRONG"); }
#define SGN(x) ((x) < 0 ? -1 : (x) > 0)
int main(int argc, char **argv)
{
    typedef LPWSTR *(WINAPI *C)(LPCWSTR, int *); C c; LPWSTR *a; int n = -1, i;
    typedef int (WINAPI *CS)(LPCWSTR, int, LPCWSTR, int, BOOL); CS cs;
    o = fopen(argv[1], "w"); if (!o) return 2;
    w("GetCommandLineW", GetCommandLineW()); fprintf(o, "GetCommandLineA [%s]\n", GetCommandLineA());
    c = (C)GetProcAddress(LoadLibraryA("SHELL32.DLL"), "CommandLineToArgvW"); fprintf(o, "CommandLineToArgvW %s, C runtime's argc %d\n", c ? "there" : "MISSING", argc);
    if (c) {
        a = c(GetCommandLineW(), &n); is("as many as the C runtime's", n, argc); for (i = 0; a && i < n; i++) w("  arg", a[i]);
        a = c(L"\"C:\\GC\\CS.EXE\" ", &n); is("a name and a blank: one", a ? n : -1, 1);
        a = c(L"\"C:\\GC\\CS.EXE\"", &n); is("a name alone: one", a ? n : -1, 1);
        a = c(L"x --system  \"a b\"", &n); is("three", a ? n : -1, 3);
    }
    is("lstrcmpiW differs", SGN(lstrcmpiW(L"--system", L"--uninstall")), -1); is("lstrcmpiW equal", lstrcmpiW(L"--System", L"--system"), 0);
    is("lstrcmpW differs", SGN(lstrcmpW(L"b", L"a")), 1); is("lstrcmpiW with nothing", SGN(lstrcmpiW(L"", L"--x")), -1);
    is("CompareStringW differs", CompareStringW(0x409, 1, L"abc", -1, L"abd", -1), 1); is("CompareStringW equal", CompareStringW(0x409, 1, L"ABC", -1, L"abc", -1), 2);
    cs = (CS)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "CompareStringOrdinal"); if (cs) { is("CompareStringOrdinal equal", cs(L"ABC", -1, L"abc", -1, TRUE), 2); is("CompareStringOrdinal differs", cs(L"abc", -1, L"abd", -1, TRUE), 1); } else fprintf(o, "  no CompareStringOrdinal\n");
    { WCHAR b[40]; DWORD k = GetEnvironmentVariableW(L"GoogleUpdateIsMachine", b, 40); fprintf(o, "  GoogleUpdateIsMachine: %lu, error %lu\n", k, GetLastError()); SetLastError(77); k = GetEnvironmentVariableW(L"windir", b, 40); w("  windir", k ? b : NULL); }
    fprintf(o, "%d wrong\n", bad); fclose(o); return bad != 0;
}
