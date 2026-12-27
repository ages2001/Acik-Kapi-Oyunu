/*
 * cltest.c - RetroExtender probe: CommandLineToArgvW and GetCommandLineW
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * CLTEST output-file [DLL ...]
 *
 * Calls CommandLineToArgvW from SHELL32 and from every DLL named, on this
 * process's command line and on fixed strings, and writes each argument with
 * its address and whether the address lies inside the block the function
 * returned (LocalSize).  GetCommandLineW likewise, from KERNEL32 and the DLLs.
 */
#include <windows.h>
#include <stdio.h>

typedef LPWSTR *(WINAPI *C2A)(LPCWSTR, int *);
typedef LPWSTR (WINAPI *GCLW)(void);
static FILE *out;

static void dumpw(const WCHAR *w)
{
    int i;
    if (IsBadReadPtr(w, 2)) { fprintf(out, "<unreadable>"); return; }
    for (i = 0; w[i] && i < 200; i++) fputc(w[i] < 128 ? (char)w[i] : '?', out);
}
static void one(const char *from, C2A f, const WCHAR *cmd, const char *what)
{
    int n = -1, i; LPWSTR *a; SIZE_T sz;
    SetLastError(0);
    a = f(cmd, &n);
    fprintf(out, "%s on %s: %p argc %d error %lu", from, what, (void *)a, n, GetLastError());
    if (!a) { fprintf(out, "\n"); return; }
    sz = LocalSize((HLOCAL)a);
    fprintf(out, " LocalSize %lu\n", (unsigned long)sz);
    for (i = 0; i < n && i < 16; i++) {
        BYTE *p = (BYTE *)a[i];
        fprintf(out, "   [%d] %p %s \"", i, (void *)p, (sz && p >= (BYTE *)a && p < (BYTE *)a + sz) ? "inside" : "OUTSIDE");
        dumpw(a[i]);
        fprintf(out, "\"\n");
    }
    fprintf(out, "   LocalFree -> %p\n", (void *)LocalFree((HLOCAL)a));
}
int main(int argc, char **argv)
{
    HMODULE sh = LoadLibraryA("SHELL32.DLL"); int k; C2A f; GCLW g;
    if (argc < 2) { printf("CLTEST output-file [DLL ...]\n"); return 2; }
    out = fopen(argv[1], "w");
    if (!out) return 2;
    fprintf(out, "CLTEST  host GetVersion=0x%08lx\n", (unsigned long)GetVersion());
    for (k = 1; k < argc; k++) {
        HMODULE m = k == 1 ? sh : LoadLibraryA(argv[k]);
        const char *from = k == 1 ? "SHELL32" : argv[k];
        if (!m) { fprintf(out, "%s: not loaded, error %lu\n", from, GetLastError()); continue; }
        g = (GCLW)GetProcAddress(k == 1 ? GetModuleHandleA("KERNEL32.DLL") : m, "GetCommandLineW");
        if (g) { LPWSTR c = g(); fprintf(out, "%s GetCommandLineW: %p \"", k == 1 ? "KERNEL32" : from, (void *)c); if (c) dumpw(c); fprintf(out, "\"\n"); }
        f = (C2A)GetProcAddress(m, "CommandLineToArgvW");
        if (!f) { fprintf(out, "%s: no CommandLineToArgvW\n", from); continue; }
        one(from, f, L"c:\\rexapp\\firefox.exe -no-remote about:support", "a fixed line");
        one(from, f, L"\"c:\\program files\\x.exe\" \"a b\" c\\\\\"d\" e", "quotes");
        if (g && g()) one(from, f, g(), "GetCommandLineW()");
        fflush(out);
    }
    fclose(out);
    return 0;
}
