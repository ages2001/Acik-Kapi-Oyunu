/*
 * sctest.c - RetroExtender probe: how the system's string comparison orders
 *            blanks and control characters
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * SCTEST output-file [s]
 *
 * lstrcmpW, lstrcmpiW, lstrcmpA, lstrcmpiA and CompareStringW for pairs of
 * one-character strings: a space, tab, carriage return, line feed, a letter
 * in both cases, the empty string.  With "s" the functions come from
 * REXSHIM.DLL in the probe's folder, otherwise from KERNEL32.  Scripts of
 * NSIS installers walk a text one character at a time with StrCmp
 * (lstrcmpi): a system that calls a space and a carriage return equal
 * turns every blank of that text into "\r".
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

static HMODULE dll;
static FARPROC fn(const char *name)
{
    FARPROC f = dll ? GetProcAddress(dll, name) : NULL;
    if (!f) f = GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), name);
    return f;
}
typedef int (WINAPI *P_W)(LPCWSTR, LPCWSTR);
typedef int (WINAPI *P_A)(LPCSTR, LPCSTR);
typedef int (WINAPI *P_CS)(LCID, DWORD, LPCWSTR, int, LPCWSTR, int);

int main(int argc, char **argv)
{
    static const char *const nm[] = { "space", "tab", "CR", "LF", "a", "A", "empty", "b", "0x01", "-", "'" };
    static const WCHAR ch[] = { ' ', '\t', '\r', '\n', 'a', 'A', 0, 'b', 1, '-', '\'' };
    static const int pair[][2] = { {0,2}, {3,2}, {1,0}, {1,2}, {0,3}, {6,2}, {6,0}, {4,5}, {4,7}, {8,6}, {8,0}, {9,6}, {10,6}, {0,4} };
    FILE *out; int i; char *p;
    P_W cw, ciw; P_A ca, cia; P_CS cs;
    if (argc < 2 || (out = fopen(argv[1], "w")) == NULL) return 2;
    if (argc > 2 && argv[2][0] == 's') {
        char m[MAX_PATH];
        GetModuleFileNameA(NULL, m, sizeof m); p = strrchr(m, '\\'); if (p) lstrcpyA(p + 1, "REXSHIM.DLL");
        dll = LoadLibraryA(m);
    }
    cw = (P_W)fn("lstrcmpW"); ciw = (P_W)fn("lstrcmpiW"); ca = (P_A)fn("lstrcmpA"); cia = (P_A)fn("lstrcmpiA");
    cs = (P_CS)fn("CompareStringW");
    fprintf(out, "SCTEST version %08lx %s  ACP=%u LCID=%04lx\n", GetVersion(), dll ? "REXSHIM loaded" : "host KERNEL32",
            GetACP(), (DWORD)GetUserDefaultLCID());
    fprintf(out, "%-14s lstrcmpW lstrcmpiW lstrcmpA lstrcmpiA CompareStringW(0) (IGNORECASE)\n", "pair");
    for (i = 0; i < (int)(sizeof pair / sizeof pair[0]); i++) {
        WCHAR a[2], b[2]; char aa[2], ab[2]; char label[32];
        a[0] = ch[pair[i][0]]; a[1] = 0; b[0] = ch[pair[i][1]]; b[1] = 0;
        aa[0] = (char)a[0]; aa[1] = 0; ab[0] = (char)b[0]; ab[1] = 0;
        wsprintfA(label, "%s : %s", nm[pair[i][0]], nm[pair[i][1]]);
        fprintf(out, "%-14s %8d %9d %8d %9d %17d %12d\n", label, cw(a, b), ciw(a, b), ca(aa, ab), cia(aa, ab),
                cs(GetUserDefaultLCID(), 0, a, -1, b, -1), cs(GetUserDefaultLCID(), NORM_IGNORECASE, a, -1, b, -1));
    }
    fprintf(out, "done\n");
    fclose(out);
    return 0;
}
