/*
 * lctest.c - RetroExtender probe: locale and UI-language queries
 * by ages2001
 *
 * LCTEST output-file [DLL ...]
 *
 * Calls GetLocaleInfoW for a set of LCTYPEs on a few LCIDs, from KERNEL32
 * and from every DLL named (e.g. REXSHIM.DLL), and the UI-language family
 * (GetUserDefaultUILanguage, Get*PreferredUILanguages) where exported.
 * Each line shows the return value, the last error and the string.
 */
#include <windows.h>
#include <stdio.h>

typedef int (WINAPI *GLIW)(LCID, LCTYPE, LPWSTR, int);
typedef LANGID (WINAPI *GUIL)(void);
typedef BOOL (WINAPI *GPUL)(DWORD, PULONG, PWSTR, PULONG);
static FILE *out;

static void dumpw(const WCHAR *w, int n)
{
    int i;
    for (i = 0; i < n && i < 120; i++) fputc(w[i] == 0 ? '|' : w[i] < 128 ? (char)w[i] : '?', out);
}
int main(int argc, char **argv)
{
    static const LCTYPE ty[] = { 0x59, 0x5A, 0x5C, 0x67, 0x1001, 0x1002, 0x3, 0x2, 0x20000001UL, 0x1009, 0x100A, 0x0E, 0x0F };
    static const LCID lc[] = { 0x0409, 0x041F, 0x0407, 0x0400, 0x0800 };
    static const char *pul[] = { "GetThreadPreferredUILanguages", "GetProcessPreferredUILanguages",
                                 "GetUserPreferredUILanguages", "GetSystemPreferredUILanguages" };
    static const DWORD fl[] = { 0x08, 0x38, 0x04 };
    int k, i, j, r;
    if (argc < 2) { printf("LCTEST output-file [DLL ...]\n"); return 2; }
    out = fopen(argv[1], "w");
    if (!out) return 2;
    fprintf(out, "LCTEST  host GetVersion=0x%08lx  user LCID %04lx  system LCID %04lx\n",
            (unsigned long)GetVersion(), (unsigned long)GetUserDefaultLCID(), (unsigned long)GetSystemDefaultLCID());
    for (k = 1; k < argc; k++) {
        HMODULE m = k == 1 ? GetModuleHandleA("KERNEL32.DLL") : LoadLibraryA(argv[k]);
        const char *from = k == 1 ? "KERNEL32" : argv[k];
        GLIW g; GUIL u;
        if (!m) { fprintf(out, "%s: not loaded, error %lu\n", from, GetLastError()); continue; }
        g = (GLIW)GetProcAddress(m, "GetLocaleInfoW");
        if (!g) fprintf(out, "%s: no GetLocaleInfoW\n", from);
        else for (j = 0; j < (int)(sizeof lc / sizeof lc[0]); j++)
            for (i = 0; i < (int)(sizeof ty / sizeof ty[0]); i++) {
                WCHAR b[96];
                memset(b, 0, sizeof b);
                SetLastError(0);
                r = g(lc[j], ty[i], b, 96);
                fprintf(out, "%s GetLocaleInfoW(%04lx, %08lx) = %d err %lu \"", from, (unsigned long)lc[j],
                        (unsigned long)ty[i], r, GetLastError());
                if (ty[i] & 0x20000000UL) fprintf(out, "#%lu", *(DWORD *)b); else dumpw(b, r > 0 ? r : 0);
                fprintf(out, "\"\n");
            }
        u = (GUIL)GetProcAddress(m, "GetUserDefaultUILanguage");
        if (u) fprintf(out, "%s GetUserDefaultUILanguage = %04x\n", from, (unsigned)u());
        u = (GUIL)GetProcAddress(m, "GetSystemDefaultUILanguage");
        if (u) fprintf(out, "%s GetSystemDefaultUILanguage = %04x\n", from, (unsigned)u());
        for (i = 0; i < 4; i++) {
            GPUL p = (GPUL)GetProcAddress(m, pul[i]);
            if (!p) { fprintf(out, "%s: no %s\n", from, pul[i]); continue; }
            for (j = 0; j < 3; j++) {
                ULONG num = 0, cch = 0; WCHAR b[128]; BOOL ok;
                SetLastError(0);
                ok = p(fl[j], &num, NULL, &cch);
                fprintf(out, "%s %s(%02lx, NULL) = %d err %lu num %lu cch %lu", from, pul[i], (unsigned long)fl[j], ok, GetLastError(), num, cch);
                if (ok && cch <= 128) {
                    SetLastError(0);
                    ok = p(fl[j], &num, b, &cch);
                    fprintf(out, " ; buf = %d err %lu num %lu cch %lu \"", ok, GetLastError(), num, cch);
                    if (ok) dumpw(b, (int)cch);
                    fprintf(out, "\"");
                }
                fprintf(out, "\n");
            }
        }
        fflush(out);
    }
    fclose(out);
    return 0;
}
