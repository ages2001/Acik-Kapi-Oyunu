/*
 * cptest.c - RetroExtender probe: what this system's CreateProcessW accepts
 * by ages2001
 *
 * CPTEST output-file
 *
 * Programs for newer Windows start their helper processes with a quoted
 * program path in the command line, creation flags and STARTUPINFO bits
 * that came with later versions.  The probe starts itself as a child (which
 * exits at once with a number) in each of those ways and reports what
 * CreateProcessW said: the child's exit code, or the error.
 * REXCORE's CreateProcess wrapper is written from this list for each system.
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static FILE *out;
static WCHAR selfw[MAX_PATH];

static void run(const char *what, const WCHAR *app, const WCHAR *cmdfmt_quoted, int n, DWORD flags, LPVOID env,
                DWORD siflags, int cb)
{
    WCHAR cmd[2 * MAX_PATH + 32]; char num[16]; WCHAR numw[16];
    struct { STARTUPINFOW si; PVOID attr; } s; PROCESS_INFORMATION pi; DWORD code = 0, e;
    BOOL ok; int i;
    wsprintfA(num, "%d", n);
    for (i = 0; num[i]; i++) numw[i] = (WCHAR)num[i];
    numw[i] = 0;
    lstrcpyW(cmd, cmdfmt_quoted);            /* the program part, as given */
    lstrcatW(cmd, L" /child ");
    lstrcatW(cmd, numw);
    memset(&s, 0, sizeof s);
    s.si.cb = cb ? (DWORD)cb : (DWORD)sizeof s.si;
    s.si.dwFlags = siflags;
    if (siflags & 0x100) { s.si.hStdInput = INVALID_HANDLE_VALUE; s.si.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE); s.si.hStdError = GetStdHandle(STD_ERROR_HANDLE); }
    memset(&pi, 0, sizeof pi);
    SetLastError(0);
    ok = CreateProcessW(app, cmd, NULL, NULL, FALSE, flags, env, NULL, &s.si, &pi);
    e = GetLastError();
    if (ok) {
        if (flags & 4) ResumeThread(pi.hThread);
        WaitForSingleObject(pi.hProcess, 15000);
        GetExitCodeProcess(pi.hProcess, &code);
        CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
        fprintf(out, "%-58s ok, child exit code %lu%s\n", what, (unsigned long)code, code == (DWORD)(40 + n) ? "" : "  (expected another)");
    } else
        fprintf(out, "%-58s FAILED, error %lu\n", what, (unsigned long)e);
    fflush(out);
}

int main(int argc, char **argv)
{
    char self[MAX_PATH]; WCHAR quoted[MAX_PATH + 4], plain[MAX_PATH]; LPWSTR envw; LPSTR enva; int n = 0;
    if (argc >= 3 && !strcmp(argv[1], "/child")) return 40 + atoi(argv[2]);
    if (argc < 2) { printf("CPTEST output-file\n"); return 2; }
    out = fopen(argv[1], "w");
    if (!out) return 2;
    fprintf(out, "CPTEST  host GetVersion=0x%08lx\n", (unsigned long)GetVersion());
    GetModuleFileNameA(NULL, self, sizeof self);
    MultiByteToWideChar(CP_ACP, 0, self, -1, selfw, MAX_PATH);
    lstrcpyW(plain, selfw);
    quoted[0] = '"'; lstrcpyW(quoted + 1, selfw); lstrcatW(quoted, L"\"");
    envw = NULL;
    {   /* the ANSI block: "GetEnvironmentStrings" on NT 3.1, which has no ...A / ...W names */
        typedef LPSTR (WINAPI *GES)(void);
        HMODULE k = GetModuleHandleA("KERNEL32.DLL");
        GES g = (GES)GetProcAddress(k, "GetEnvironmentStringsA");
        if (!g) g = (GES)GetProcAddress(k, "GetEnvironmentStrings");
        enva = g ? g() : NULL;
        if (enva) {                                 /* the same block as UTF-16 */
            static WCHAR wblock[16384]; int len = 0;
            while (enva[len] || enva[len + 1]) len++;
            len += 2;
            if (len < 16384) { MultiByteToWideChar(CP_ACP, 0, enva, len, wblock, 16384); envw = wblock; }
        }
    }

    fprintf(out, "--- the program name ---\n");
    run("no application name, quoted path in the command line", NULL, quoted, ++n, 0, NULL, 0, 0);
    run("no application name, plain path in the command line", NULL, plain, ++n, 0, NULL, 0, 0);
    run("application name and quoted path in the command line", selfw, quoted, ++n, 0, NULL, 0, 0);
    fprintf(out, "--- creation flags (application name given) ---\n");
    run("CREATE_SUSPENDED 0x00000004", selfw, quoted, ++n, 0x00000004, NULL, 0, 0);
    run("CREATE_UNICODE_ENVIRONMENT 0x00000400, no block", selfw, quoted, ++n, 0x00000400, NULL, 0, 0);
    run("CREATE_UNICODE_ENVIRONMENT 0x00000400, UTF-16 block", selfw, quoted, ++n, 0x00000400, envw, 0, 0);
    run("no flag, ANSI block", selfw, quoted, ++n, 0, enva, 0, 0);
    run("CREATE_SEPARATE_WOW_VDM 0x00000800", selfw, quoted, ++n, 0x00000800, NULL, 0, 0);
    run("CREATE_SHARED_WOW_VDM 0x00001000", selfw, quoted, ++n, 0x00001000, NULL, 0, 0);
    run("CREATE_PROTECTED_PROCESS 0x00040000", selfw, quoted, ++n, 0x00040000, NULL, 0, 0);
    run("EXTENDED_STARTUPINFO_PRESENT 0x00080000, plain cb", selfw, quoted, ++n, 0x00080000, NULL, 0, 0);
    run("EXTENDED_STARTUPINFO_PRESENT 0x00080000, cb + 4", selfw, quoted, ++n, 0x00080000, NULL, 0, (int)sizeof(STARTUPINFOW) + 4);
    run("no flag, cb + 4 (STARTUPINFOEX size)", selfw, quoted, ++n, 0, NULL, 0, (int)sizeof(STARTUPINFOW) + 4);
    run("CREATE_BREAKAWAY_FROM_JOB 0x01000000", selfw, quoted, ++n, 0x01000000, NULL, 0, 0);
    run("CREATE_PRESERVE_CODE_AUTHZ_LEVEL 0x02000000", selfw, quoted, ++n, 0x02000000, NULL, 0, 0);
    run("CREATE_DEFAULT_ERROR_MODE 0x04000000", selfw, quoted, ++n, 0x04000000, NULL, 0, 0);
    run("CREATE_NO_WINDOW 0x08000000", selfw, quoted, ++n, 0x08000000, NULL, 0, 0);
    run("DETACHED_PROCESS 0x00000008", selfw, quoted, ++n, 0x00000008, NULL, 0, 0);
    run("BELOW_NORMAL_PRIORITY_CLASS 0x00004000", selfw, quoted, ++n, 0x00004000, NULL, 0, 0);
    run("ABOVE_NORMAL_PRIORITY_CLASS 0x00008000", selfw, quoted, ++n, 0x00008000, NULL, 0, 0);
    run("PROCESS_MODE_BACKGROUND_BEGIN 0x00100000", selfw, quoted, ++n, 0x00100000, NULL, 0, 0);
    run("INHERIT_PARENT_AFFINITY 0x00010000", selfw, quoted, ++n, 0x00010000, NULL, 0, 0);
    fprintf(out, "--- STARTUPINFO flags (application name given) ---\n");
    run("STARTF_USESHOWWINDOW 0x001", selfw, quoted, ++n, 0, NULL, 0x001, 0);
    run("STARTF_FORCEONFEEDBACK 0x040", selfw, quoted, ++n, 0, NULL, 0x040, 0);
    run("STARTF_FORCEOFFFEEDBACK 0x080", selfw, quoted, ++n, 0, NULL, 0x080, 0);
    run("STARTF_USESTDHANDLES 0x100", selfw, quoted, ++n, 0, NULL, 0x100, 0);
    run("STARTF_USEHOTKEY 0x200", selfw, quoted, ++n, 0, NULL, 0x200, 0);
    run("STARTF_TITLEISLINKNAME 0x800", selfw, quoted, ++n, 0, NULL, 0x800, 0);
    run("STARTF_PREVENTPINNING 0x2000", selfw, quoted, ++n, 0, NULL, 0x2000, 0);
    run("what Firefox passes: 0x01000400, UTF-16 block, 0x081", selfw, quoted, ++n, 0x01000400, envw, 0x081, 0);
    fclose(out);
    return 0;
}
