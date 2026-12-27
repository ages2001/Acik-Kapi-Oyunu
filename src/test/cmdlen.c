/* cmdlen.c - RetroExtender (REX) by the Retro Driver Consortium (initial development: ages2001), GPL-2.0
 * Command lines of 100 to 30000 characters for a program in a folder with a
 * long name ("C:\PRB\A folder with a long name\Its long program name.exe"),
 * quoted, without an application name, as Chromium starts its helper
 * processes; ANSI and Unicode, and from two threads at the same time.  The
 * child answers with the length and a sum of what it got.  Run it through
 * REXLDR. */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static LONG bad; static char dir[MAX_PATH], exe[MAX_PATH];
static DWORD sum(const char *s) { DWORD v = 7; while (*s) v = v * 31 + (BYTE)*s++; return (v & 0x3FFFFFFF) | 0x40000000; }
static const char *args(const char *c) { const char *p = strstr(c, " --x="); return p ? p : ""; }
static void one(int len, int wide, int tag)
{
    char *c = malloc(len + 600); WCHAR *w = NULL; PROCESS_INFORMATION pi; DWORD e = 0, want; BOOL ok; int i, n;
    sprintf(c, "\"%s\" --x=%d,", exe, tag); n = strlen(c); for (i = n; i < len; i++) c[i] = (char)('a' + (i * 7 + tag) % 26); if (len > n) c[len] = 0;
    want = sum(args(c));
    if (wide) {
        STARTUPINFOW si; memset(&si, 0, sizeof si); si.cb = sizeof si; w = malloc((strlen(c) + 1) * 2); MultiByteToWideChar(CP_ACP, 0, c, -1, w, strlen(c) + 1);
        ok = CreateProcessW(NULL, w, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi);
    } else { STARTUPINFOA si; memset(&si, 0, sizeof si); si.cb = sizeof si; ok = CreateProcessA(NULL, c, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi); }
    if (!ok) { InterlockedIncrement(&bad); printf("  %5d characters, %s, %d: not started, error %lu  WRONG\n", len, wide ? "wide" : "ANSI", tag, GetLastError()); }
    else {
        WaitForSingleObject(pi.hProcess, 60000); GetExitCodeProcess(pi.hProcess, &e); CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
        if (e != want) InterlockedIncrement(&bad);
        printf("  %5d characters, %s, %d: %08lx  %s\n", len, wide ? "wide" : "ANSI", tag, e, e == want ? "right" : "WRONG");
    }
    fflush(stdout); free(c); if (w) free(w);
}
static DWORD WINAPI many(LPVOID p) { int i; for (i = 0; i < 4; i++) one(700 + 900 * i + (int)p, i & 1, (int)p * 10 + i); return 0; }
int main(int argc, char **argv)
{
    static const int L[] = { 100, 519, 521, 1100, 2047, 2049, 5000, 30000, 0 }; char me[MAX_PATH]; int i; HANDLE t[2]; DWORD id; char *s;
    (void)argc; (void)argv;
    if (*(s = (char *)args(GetCommandLineA()))) ExitProcess(sum(s));
    GetModuleFileNameA(NULL, me, sizeof me); strcpy(dir, me); *strrchr(dir, '\\') = 0; strcat(dir, "\\A folder with a long name"); CreateDirectoryA(dir, NULL);
    sprintf(exe, "%s\\Its long program name.exe", dir); if (!CopyFileA(me, exe, FALSE)) printf("CopyFile: error %lu\n", GetLastError());
    for (i = 0; L[i]; i++) { one(L[i], 1, 1); one(L[i], 0, 2); }
    printf(" two threads:\n"); for (i = 0; i < 2; i++) t[i] = CreateThread(NULL, 0, many, (LPVOID)(i + 3), 0, &id); WaitForMultipleObjects(2, t, TRUE, 300000);
    printf("%ld wrong\n", bad); return bad;
}
