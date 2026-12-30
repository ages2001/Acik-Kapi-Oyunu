/*
 * sbxask.c - what the sandbox of today's browsers asks of Windows, step by step
 *            and in its order: which steps does this one refuse?
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   SBXASK OUT.TXT
 *
 * The steps are those of Chromium's sandbox library as Firefox uses it for web
 * pages (a job with all limits, a restricted token of a low level, a desktop of
 * its own, a process started with all that).  For each: the answer, and where
 * the answer is yes, whether it HOLDS: the child tries what it must not be able
 * to do.  "yes, but it does not hold" is the worst answer there is.
 *   i686-w64-mingw32-gcc -Os -s -o SBXASK.EXE sbxask.c -ladvapi32
 */
#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <stdio.h>
#include <string.h>
static FILE *o; static char me[MAX_PATH], out[MAX_PATH];
static void say(const char *w, int ok, const char *more) { DWORD e = GetLastError(); fprintf(o, "%-58s %s", w, ok ? "yes" : "NO"); if (!ok) fprintf(o, ", error %lu", e); fprintf(o, "%s%s\n", more[0] ? "  " : "", more); fflush(o); }
static void *f(const char *d, const char *n) { return (void *)GetProcAddress(LoadLibraryA(d), n); }
/* the child: every line is something it must not be able to do; the exit code has a bit for each it could */
static int child(const char *file, DWORD boss)
{
    int r = 0; HANDLE h; HKEY k; STARTUPINFOA si; PROCESS_INFORMATION pi; char c[MAX_PATH + 8];
    h = CreateFileA(file, GENERIC_WRITE, 7, NULL, OPEN_EXISTING, 0, NULL); if (h != INVALID_HANDLE_VALUE) { r |= 1; CloseHandle(h); }
    if (!RegOpenKeyExA(HKEY_CURRENT_USER, "Software", 0, KEY_SET_VALUE, &k)) { r |= 2; RegCloseKey(k); }
    h = OpenProcess(PROCESS_VM_WRITE | PROCESS_VM_OPERATION, FALSE, boss); if (h) { r |= 4; CloseHandle(h); }
    memset(&si, 0, sizeof si); si.cb = sizeof si; lstrcpyA(c, me); lstrcatA(c, " /n");
    if (CreateProcessA(NULL, c, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) { r |= 8; CloseHandle(pi.hProcess); CloseHandle(pi.hThread); }
    /* 10h its token has no restricting SIDs; 20h it may debug (then lists of rights do not hold it); 40h Administrators is still a group that gives rights */
    {
        HANDLE t; DWORD k, i; static BYTE b[4096]; TOKEN_GROUPS *g = (TOKEN_GROUPS *)b; TOKEN_PRIVILEGES *p = (TOKEN_PRIVILEGES *)b; LUID d; static const BYTE adm[16] = { 1, 2, 0, 0, 0, 0, 0, 5, 32, 0, 0, 0, 0x20, 2, 0, 0 };
        if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &t)) {
            if (!GetTokenInformation(t, (TOKEN_INFORMATION_CLASS)11 /* TokenRestrictedSids */, b, sizeof b, &k) || !g->GroupCount) r |= 0x10;
            LookupPrivilegeValueA(NULL, "SeDebugPrivilege", &d);
            if (GetTokenInformation(t, TokenPrivileges, b, sizeof b, &k)) for (i = 0; i < p->PrivilegeCount; i++) if (p->Privileges[i].Luid.LowPart == d.LowPart && (p->Privileges[i].Attributes & 3)) r |= 0x20;
            if (GetTokenInformation(t, TokenGroups, b, sizeof b, &k)) for (i = 0; i < g->GroupCount; i++) if (!memcmp(g->Groups[i].Sid, adm, 16) && (g->Groups[i].Attributes & 4) && !(g->Groups[i].Attributes & 16)) r |= 0x40;
            CloseHandle(t);
        }
    }
    return 0x100 | r;
}
int main(int n, char **v)
{
    HANDLE t = NULL, r = NULL, j; BOOL ok; DWORD k, i, m; BYTE b[4096], sid[68], su[68], sr[68]; char s[200], file[MAX_PATH], cmd[2 * MAX_PATH]; HDESK d; PROCESS_INFORMATION pi; STARTUPINFOA si;
    BOOL (WINAPI *ws)(int, PSID, PSID, DWORD *); BOOL (WINAPI *crt)(HANDLE, DWORD, DWORD, PSID_AND_ATTRIBUTES, DWORD, PLUID_AND_ATTRIBUTES, DWORD, PSID_AND_ATTRIBUTES, HANDLE *);
    HANDLE (WINAPI *cj)(LPSECURITY_ATTRIBUTES, LPCSTR); BOOL (WINAPI *sj)(HANDLE, int, void *, DWORD); BOOL (WINAPI *aj)(HANDLE, HANDLE); BOOL (WINAPI *cpu)(HANDLE, LPCSTR, LPSTR, void *, void *, BOOL, DWORD, void *, LPCSTR, LPSTARTUPINFOA, LPPROCESS_INFORMATION);
    BOOL (WINAPI *ma)(PACL, DWORD, DWORD, DWORD, PSID); HDESK (WINAPI *cd)(LPCSTR, LPCSTR, void *, DWORD, ACCESS_MASK, void *); BOOL (WINAPI *xd)(HDESK);
    GetModuleFileNameA(NULL, me, MAX_PATH);
    if (n > 1 && !strcmp(v[1], "/n")) return 0;
    if (n > 3 && !strcmp(v[1], "/c")) return child(v[2], strtoul(v[3], NULL, 10));
    if (n < 2) return 2;
    o = fopen(v[1], "w"); if (!o) return 2;
    ws = f("ADVAPI32.DLL", "CreateWellKnownSid"); crt = f("ADVAPI32.DLL", "CreateRestrictedToken"); cj = f("KERNEL32.DLL", "CreateJobObjectA"); sj = f("KERNEL32.DLL", "SetInformationJobObject"); aj = f("KERNEL32.DLL", "AssignProcessToJobObject"); cpu = f("ADVAPI32.DLL", "CreateProcessAsUserA"); ma = f("ADVAPI32.DLL", "AddMandatoryAce");
    fprintf(o, "job\n"); j = cj ? cj(NULL, NULL) : NULL; say("  CreateJobObject", j != NULL, "");
    if (j && sj) {
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION x; JOBOBJECT_BASIC_UI_RESTRICTIONS u; memset(&x, 0, sizeof x); x.BasicLimitInformation.ActiveProcessLimit = 1;
        x.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_ACTIVE_PROCESS; say("  one process at most", sj(j, 9, &x, sizeof x), "");
        x.BasicLimitInformation.LimitFlags |= JOB_OBJECT_LIMIT_DIE_ON_UNHANDLED_EXCEPTION; say("  no error box", sj(j, 9, &x, sizeof x), "");
        x.BasicLimitInformation.LimitFlags |= JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE; say("  end with the job's last handle (2000h)", sj(j, 9, &x, sizeof x), "");
        u.UIRestrictionsClass = 0xFF; say("  all limits of the user interface", sj(j, 4, &u, sizeof u), "");
    }
    fprintf(o, "token\n"); ok = OpenProcessToken(GetCurrentProcess(), TOKEN_ALL_ACCESS, &t); say("  OpenProcessToken", ok, "");
    k = sizeof b; say("  the logon SID, class 28", GetTokenInformation(t, (TOKEN_INFORMATION_CLASS)28, b, sizeof b, &k), "");
    k = sizeof b; say("  the level, class 25", GetTokenInformation(t, (TOKEN_INFORMATION_CLASS)25, b, sizeof b, &k), "");
    k = sizeof su; say("  the SID of Users", ws && ws(26, NULL, su, &k), ""); k = sizeof sr; say("  the SID of restricted code", ws && ws(18, NULL, sr, &k), "");
    k = sizeof sid; say("  the SID of the low level", ws && ws(66, NULL, sid, &k), "");
    if (crt) {
        /* the logon session is among them, or the child cannot reach the window station (0xC0000142): from the list of groups, which every Windows has */
        SID_AND_ATTRIBUTES a[4]; static BYTE g[4096], sw[68]; TOKEN_GROUPS *q = (TOKEN_GROUPS *)g; memset(a, 0, sizeof a); a[0].Sid = su; a[1].Sid = sr; k = sizeof sw; if (ws) ws(1, NULL, sw, &k); a[2].Sid = sw; m = 3;
        if (GetTokenInformation(t, TokenGroups, g, sizeof g, &k)) for (i = 0; i < q->GroupCount; i++) if ((q->Groups[i].Attributes & 0xC0000000UL) == 0xC0000000UL) { a[3].Sid = q->Groups[i].Sid; m = 4; }
        ok = crt(t, DISABLE_MAX_PRIVILEGE, 0, NULL, 0, NULL, m, a, &r); say("  CreateRestrictedToken: Users, everyone, restricted, logon", ok, m == 4 ? "" : "(no logon session in the groups)");
    }
    if (r) {
        TOKEN_MANDATORY_LABEL l; memset(&l, 0, sizeof l); l.Label.Sid = sid; l.Label.Attributes = 0x20; say("  SetTokenInformation: low level, class 25", SetTokenInformation(r, (TOKEN_INFORMATION_CLASS)25, &l, sizeof l + 12), "");
        { TOKEN_PRIVILEGES p; p.PrivilegeCount = 1; p.Privileges[0].Attributes = 4; LookupPrivilegeValueA(NULL, "SeChangeNotifyPrivilege", &p.Privileges[0].Luid); SetLastError(0); ok = AdjustTokenPrivileges(r, FALSE, &p, 0, NULL, NULL) && !GetLastError(); k = 0; GetTokenInformation(r, TokenPrivileges, b, sizeof b, &k); m = 0; for (i = 0; i < ((TOKEN_PRIVILEGES *)b)->PrivilegeCount; i++) if (((TOKEN_PRIVILEGES *)b)->Privileges[i].Luid.LowPart == p.Privileges[0].Luid.LowPart) m = 1; say("  a privilege removed", ok, m ? "BUT IT IS STILL IN THE TOKEN" : "and gone"); }
    }
    fprintf(o, "objects\n"); InitializeAcl((ACL *)b, sizeof b, 2); say("  AddMandatoryAce", ma && ma((ACL *)b, 4, 0, 1, sid), "");
    cd = f("USER32.DLL", "CreateDesktopA"); xd = f("USER32.DLL", "CloseDesktop"); d = cd ? cd("sbxask", NULL, NULL, 0, GENERIC_ALL, NULL) : NULL; say("  a desktop of its own", d != NULL, "");
    lstrcpyA(file, v[1]); lstrcatA(file, ".sec"); { HANDLE h = CreateFileA(file, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL); if (h != INVALID_HANDLE_VALUE) CloseHandle(h); }
    fprintf(o, "the child (bits: 1 writes a file of the user's, 2 the user's registry, 4 opens its parent for writing, 8 starts a program;\n 10 no restricting SIDs, 20 may debug, 40 still an administrator)\n");
    for (i = 0; i < 2; i++) {
        memset(&si, 0, sizeof si); si.cb = sizeof si; sprintf(cmd, "\"%s\" /c %s %lu", me, file, GetCurrentProcessId());
        ok = i ? r && cpu && cpu(r, me, cmd, NULL, NULL, FALSE, CREATE_SUSPENDED, NULL, NULL, &si, &pi) : CreateProcessA(me, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi);
        say(i ? "  started with the restricted token" : "  started as an ordinary one (for comparison)", ok, ""); if (!ok) continue;
        if (i) { say("  put into the job", aj && j && aj(j, pi.hProcess), ""); ResumeThread(pi.hThread); }
        k = WaitForSingleObject(pi.hProcess, 60000); m = 0; GetExitCodeProcess(pi.hProcess, &m); if (k) TerminateProcess(pi.hProcess, 1);
        if (k || (m & ~0xFFUL) != 0x100) sprintf(s, "  it did not come to its test: wait %lx, exit code %lx", k, m); else sprintf(s, "  could: %lx", m & 0xFF);
        fprintf(o, "%s\n", s); fflush(o); CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    }
    DeleteFileA(file); if (d && xd) xd(d); fprintf(o, "end\n"); fclose(o); return 0;
}
