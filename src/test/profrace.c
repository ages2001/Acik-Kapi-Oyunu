/*
 * profrace.c - a program that has just been unpacked into a new folder, started at once: is it told the right Windows?
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   PROFRACE [N [LOAD]]   N times (40): a copy of the original of this program in C:\PRF\n\SETUP.EXE is started; it answers
 *                         with the version it is told.  LOAD: so many threads that compute meanwhile.
 *   PROFRACE /N            the same once, the profile taken away before the second start: a program that asks for Windows 10
 *                         (build it with "runtime console=10.0") is told 1000, not this Windows.
 *   PROFRACE /O            profiles with CompatMode=none: one as an older REXLDR wrote it by a fault (made right: 1000), one that a
 *                         person set (Flags= in it) and one a person's choice was inherited by (Format=2): they stay.
 *                         Run it through REXLDR (Chrome's set-up saw Windows NT 3.10 now and then).
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static DWORD WINAPI busy(LPVOID x) { volatile DWORD *p = (volatile DWORD *)x; for (;;) (*p)++; return 0; }
int main(int c, char **v)
{
    char me[MAX_PATH], src[MAX_PATH], d[MAX_PATH], f[MAX_PATH], cl[MAX_PATH * 2 + 16], prof[600]; int n = c > 1 ? atoi(v[1]) : 40, load = c > 2 ? atoi(v[2]) : 0, i, bad = 0, k; static DWORD cnt[16];
    DWORD want, code, w;
    if (c > 1 && !strcmp(v[1], "/V")) { w = GetVersion(); return (int)(LOBYTE(LOWORD(w)) * 100 + HIBYTE(LOWORD(w)) + ((w & 0x80000000UL) ? 10000 : 0)); }
    GetModuleFileNameA(NULL, me, MAX_PATH); lstrcpyA(src, me);
    w = GetVersion(); want = LOBYTE(LOWORD(w)) * 100 + HIBYTE(LOWORD(w)); printf("this program is told %lu\n", want);
    if (c > 1 && !strcmp(v[1], "/N")) {
        STARTUPINFOA si; PROCESS_INFORMATION pi; CreateDirectoryA("C:\\PRF", NULL); CopyFileA(src, "C:\\PRF\\ASKS.EXE", FALSE); SetEnvironmentVariableA("REX_PROFILE", NULL);
        for (i = 0; i < 2; i++) {
            memset(&si, 0, sizeof si); si.cb = sizeof si; code = 0;
            if (i) printf("the profile is taken away: %s\n", DeleteFileA("C:\\PRF\\ASKS.RXP") ? "yes" : "no");
            lstrcpyA(cl, "C:\\PRF\\ASKS.EXE /V"); if (!CreateProcessA(NULL, cl, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) { printf("not started (%lu)\n", GetLastError()); return 1; }
            WaitForSingleObject(pi.hProcess, INFINITE); GetExitCodeProcess(pi.hProcess, &code); printf("%s profile: told %lu %s\n", i ? "without" : "with", code, code == 1000 ? "right" : "WRONG"); if (code != 1000) bad++;
        }
        return bad;
    }
    if (c > 1 && !strcmp(v[1], "/O")) {
        static const char *const t[3] = { "written by the fault", "set by a person", "inherited from a person" }, *const x[3] = { "", "Flags=0x0\r\n", "Format=2\r\n" }; int k2;
        CreateDirectoryA("C:\\PRF", NULL);
        for (i = 0; i < 6; i++) {                           /* 0-2 started by this program, 3-5 by REXLDR.COM as from a prompt; each twice */
            FILE *p; sprintf(f, "C:\\PRF\\OLD%d.EXE", i); DeleteFileA(f); if (!CopyFileA(src, f, FALSE)) { printf("no copy (%lu)\n", GetLastError()); return 1; }
            sprintf(d, "C:\\PRF\\OLD%d.RXP", i); p = fopen(d, "wb"); if (!p) return 1; fprintf(p, "\r\n[RetroExtender]\r\nAutoRedirect=1\r\nForceCore=1\r\nCompatMode=none\r\n%s", x[i % 3]); fclose(p);
            for (k2 = 0; k2 < 2; k2++) {
                STARTUPINFOA si; PROCESS_INFORMATION pi; char ldr[MAX_PATH]; int n2, ok; memset(&si, 0, sizeof si); si.cb = sizeof si; code = 0;
                n2 = (int)GetEnvironmentVariableA("REX_LDR", ldr, MAX_PATH); if (n2 > 4 && i > 2) { lstrcpyA(ldr + n2 - 4, ".COM"); sprintf(cl, "%s %s /V", ldr, f); } else sprintf(cl, "%s /V", f);
                if (!CreateProcessA(NULL, cl, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) { printf("not started (%lu)\n", GetLastError()); bad++; break; }
                WaitForSingleObject(pi.hProcess, INFINITE); GetExitCodeProcess(pi.hProcess, &code); ok = i % 3 == 0 ? code == 1000 : code < 500 && code > 300; if (!ok) bad++;
                printf("  \"none\" %-24s %s, start %d: told %lu  %s\n", t[i % 3], i > 2 ? "by REXLDR " : "as a child", k2 + 1, code, ok ? "right" : "WRONG");
            }
        }
        printf("%d wrong\n", bad); return bad;
    }
    for (i = 0; i < load && i < 16; i++) { DWORD id; CloseHandle(CreateThread(NULL, 0, busy, &cnt[i], 0, &id)); }
    CreateDirectoryA("C:\\PRF", NULL);
    for (i = 0; i < n; i++) {
        STARTUPINFOA si; PROCESS_INFORMATION pi; DWORD t = GetTickCount();
        sprintf(d, "C:\\PRF\\%d", i); CreateDirectoryA(d, NULL); sprintf(f, "%s\\SETUP.EXE", d); DeleteFileA(f);
        if (!CopyFileA(src, f, FALSE)) { printf("%d: no copy (%lu)\n", i, GetLastError()); bad++; continue; }       /* (a copy is the original again: shimapi167) */
        memset(&si, 0, sizeof si); si.cb = sizeof si; sprintf(cl, "%s /V", f); code = 0;
        if (!CreateProcessA(NULL, cl, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) { printf("%d: not started (%lu)\n", i, GetLastError()); bad++; continue; }
        WaitForSingleObject(pi.hProcess, INFINITE); GetExitCodeProcess(pi.hProcess, &code); CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
        if (code != want) {
            FILE *p; bad++; sprintf(f, "%s\\SETUP.RXP", d); printf("%d: told %lu after %lu ms; the profile now: ", i, code, GetTickCount() - t);
            p = fopen(f, "rb"); if (!p) printf("not there\n"); else { k = (int)fread(prof, 1, sizeof prof - 1, p); prof[k > 0 ? k : 0] = 0; fclose(p); printf("%d bytes: %s\n", k, prof); }
        } else { sprintf(cl, "%s\\SETUP.EXE", d); DeleteFileA(cl); RemoveDirectoryA(d); }
    }
    printf("%d of %d wrong\n", bad, n); fflush(stdout); return bad;
}
