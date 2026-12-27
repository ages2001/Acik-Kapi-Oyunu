/*
 * fptest.c - RetroExtender probe: path functions and their buffer rules
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * FPTEST output-file [DLL ...]
 *
 * Calls GetFullPathNameW, GetLongPathNameW, GetShortPathNameW, GetTempPathW,
 * GetCurrentDirectoryW, GetModuleFileNameW, GetSystemDirectoryW,
 * GetWindowsDirectoryW and SearchPathW from KERNEL32 and from every DLL
 * named, with buffers of 0, 1, 4, the exact size and plenty of characters.
 * Each buffer is followed by guard characters: a function that writes past
 * the size it was given shows as "OVERRUN".  Return value, last error and
 * the string are written for every call.
 */
#include <windows.h>
#include <stdio.h>

static FILE *out;
#define GUARD 0xA5A5

typedef DWORD (WINAPI *F_FPN)(LPCWSTR, DWORD, LPWSTR, LPWSTR *);
typedef DWORD (WINAPI *F_LPN)(LPCWSTR, LPWSTR, DWORD);
typedef DWORD (WINAPI *F_N_B)(DWORD, LPWSTR);
typedef UINT  (WINAPI *F_B_N)(LPWSTR, UINT);
typedef DWORD (WINAPI *F_MFN)(HMODULE, LPWSTR, DWORD);
typedef DWORD (WINAPI *F_SP)(LPCWSTR, LPCWSTR, LPCWSTR, DWORD, LPWSTR, LPWSTR *);

static void dumpw(const WCHAR *w, int n)
{
    int i;
    for (i = 0; i < n && w[i] && i < 200; i++) fputc(w[i] < 128 ? (char)w[i] : '?', out);
}
static WCHAR g_buf[1024];
static void prep(DWORD n) { int i; for (i = 0; i < 1024; i++) g_buf[i] = GUARD; (void)n; }
static void report(const char *from, const char *fn, const char *arg, DWORD size, DWORD r)
{
    DWORD e = GetLastError(); int i, over = 0;
    for (i = (int)size; i < (int)size + 16 && i < 1024; i++) if (g_buf[i] != GUARD) over = 1;
    fprintf(out, "%s %s(%s, size %lu) = %lu err %lu%s \"", from, fn, arg, size, r, e, over ? " OVERRUN" : "");
    if (size && g_buf[0] != GUARD) dumpw(g_buf, (int)size);
    fprintf(out, "\"\n");
}
int main(int argc, char **argv)
{
    static const DWORD sizes[] = { 0, 1, 4, 0xFFFF, 600 };     /* 0xFFFF: the exact size */
    static const WCHAR *paths[] = { L"c:\\rext\\r2.txt", L"c:\\rext\\..\\rext\\r2.txt", L"r2.txt", L"c:\\nonexistent\\x.txt", L"\\\\?\\c:\\rext" };
    static const char *pn[] = { "abs", "dotdot", "relative", "missing", "prefix" };
    int k, i, j;
    if (argc < 2) { printf("FPTEST output-file [DLL ...]\n"); return 2; }
    out = fopen(argv[1], "w");
    if (!out) return 2;
    fprintf(out, "FPTEST  host GetVersion=0x%08lx\n", (unsigned long)GetVersion());
    for (k = 1; k < argc; k++) {
        HMODULE m = k == 1 ? GetModuleHandleA("KERNEL32.DLL") : LoadLibraryA(argv[k]);
        const char *from = k == 1 ? "KERNEL32" : argv[k];
        F_FPN fpn; F_LPN lpn, spn; F_N_B tmp, cur; F_B_N sys, win; F_MFN mfn; F_SP sp;
        if (!m) { fprintf(out, "%s: not loaded, error %lu\n", from, GetLastError()); continue; }
        fpn = (F_FPN)GetProcAddress(m, "GetFullPathNameW");
        lpn = (F_LPN)GetProcAddress(m, "GetLongPathNameW");
        spn = (F_LPN)GetProcAddress(m, "GetShortPathNameW");
        tmp = (F_N_B)GetProcAddress(m, "GetTempPathW");
        cur = (F_N_B)GetProcAddress(m, "GetCurrentDirectoryW");
        sys = (F_B_N)GetProcAddress(m, "GetSystemDirectoryW");
        win = (F_B_N)GetProcAddress(m, "GetWindowsDirectoryW");
        mfn = (F_MFN)GetProcAddress(m, "GetModuleFileNameW");
        sp = (F_SP)GetProcAddress(m, "SearchPathW");
        for (j = 0; j < 5; j++) {
            DWORD exact = 0;
            if (fpn) { prep(0); SetLastError(0); exact = fpn(paths[j], 0, NULL, NULL); }
            for (i = 0; i < 5; i++) {
                DWORD s = sizes[i] == 0xFFFF ? exact : sizes[i], r; LPWSTR fp = NULL;
                if (fpn) { prep(s); SetLastError(0); r = fpn(paths[j], s, s ? g_buf : NULL, &fp); report(from, "GetFullPathNameW", pn[j], s, r); }
            }
            if (lpn) {
                DWORD ex; SetLastError(0); ex = lpn(paths[j], NULL, 0);
                for (i = 0; i < 5; i++) {
                    DWORD s = sizes[i] == 0xFFFF ? ex : sizes[i], r;
                    prep(s); SetLastError(0); r = lpn(paths[j], s ? g_buf : NULL, s); report(from, "GetLongPathNameW", pn[j], s, r);
                }
            }
            if (spn) {
                DWORD ex; SetLastError(0); ex = spn(paths[j], NULL, 0);
                for (i = 0; i < 5; i++) {
                    DWORD s = sizes[i] == 0xFFFF ? ex : sizes[i], r;
                    prep(s); SetLastError(0); r = spn(paths[j], s ? g_buf : NULL, s); report(from, "GetShortPathNameW", pn[j], s, r);
                }
            }
        }
        for (i = 0; i < 5; i++) {
            DWORD s = sizes[i], r;
            if (s == 0xFFFF) continue;
            if (tmp) { prep(s); SetLastError(0); r = tmp(s, s ? g_buf : NULL); report(from, "GetTempPathW", "-", s, r); }
            if (cur) { prep(s); SetLastError(0); r = cur(s, s ? g_buf : NULL); report(from, "GetCurrentDirectoryW", "-", s, r); }
            if (sys) { prep(s); SetLastError(0); r = sys(s ? g_buf : NULL, s); report(from, "GetSystemDirectoryW", "-", s, r); }
            if (win) { prep(s); SetLastError(0); r = win(s ? g_buf : NULL, s); report(from, "GetWindowsDirectoryW", "-", s, r); }
            if (mfn) { prep(s); SetLastError(0); r = mfn(NULL, s ? g_buf : NULL, s); report(from, "GetModuleFileNameW", "-", s, r); }
            if (sp) { LPWSTR fp; prep(s); SetLastError(0); r = sp(NULL, L"kernel32.dll", NULL, s, s ? g_buf : NULL, &fp); report(from, "SearchPathW", "kernel32", s, r); }
        }
        fflush(out);
    }
    fclose(out);
    return 0;
}
