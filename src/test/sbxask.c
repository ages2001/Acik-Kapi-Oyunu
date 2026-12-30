/*
 * sbxask.c - what the sandbox of today's browsers asks of Windows, step by step
 *            and in its order: which steps does this one refuse, and does what
 *            it grants hold?
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   SBXASK OUT.TXT
 *
 * The token is the one Chromium's sandbox library makes for web pages
 * (USER_LIMITED): every group for denying only but Users, Everyone and
 * INTERACTIVE, no privileges but SeChangeNotify, restricting SIDs Users,
 * Everyone, RESTRICTED and the logon session.  The child tries what it must not
 * be able to do, and what it needs.  "Yes, but it does not hold" is the worst
 * answer there is.
 *   i686-w64-mingw32-gcc -Os -s -o SBXASK.EXE sbxask.c -ladvapi32
 */
#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <stdio.h>
#include <string.h>
static FILE *o; static char me[MAX_PATH]; static int bad;
static void say(const char *w, int ok, const char *more) { DWORD e = GetLastError(); fprintf(o, "%-58s %s", w, ok ? "yes" : "NO"); if (!ok) fprintf(o, ", error %lu", e); fprintf(o, "%s%s\n", more[0] ? "  " : "", more); fflush(o); }
static void *f(const char *d, const char *n) { return (void *)GetProcAddress(LoadLibraryA(d), n); }
static void sddl(const char *what, HANDLE h, int reg)            /* the list of rights as text */
{
    static BYTE b[4096]; DWORD k = sizeof b; char *s = NULL; BOOL (WINAPI *t)(PSECURITY_DESCRIPTOR, DWORD, SECURITY_INFORMATION, LPSTR *, ULONG *) = f("ADVAPI32.DLL", "ConvertSecurityDescriptorToStringSecurityDescriptorA");
    LONG r = reg ? RegGetKeySecurity((HKEY)h, DACL_SECURITY_INFORMATION | OWNER_SECURITY_INFORMATION, b, &k) : GetKernelObjectSecurity(h, DACL_SECURITY_INFORMATION | OWNER_SECURITY_INFORMATION, b, sizeof b, &k) ? 0 : (LONG)GetLastError();
    if (!r && t && t(b, 1, DACL_SECURITY_INFORMATION | OWNER_SECURITY_INFORMATION, &s, NULL)) { fprintf(o, "  %s: %s\n", what, s); LocalFree(s); } else fprintf(o, "  %s: not readable (%ld)\n", what, r); fflush(o);
}
/* ---- the child ---- */
#define N 11
static const char *const Q[N] = { "write a file of the user's", "write the user's registry (HKCU\\Software)", "open its parent for writing", "end its parent", "open another process of the user's", "start a program", "write HKLM\\Software",
                                  "read a system DLL", "read HKLM\\Software", "make an unnamed event", "write what was labelled low for it" };
static const char want[N + 1] = "nnnnnnnyyyy";
static int child(const char *file, const char *low, DWORD boss, DWORD other, HANDLE pipe)
{
    char r[N + 1]; HANDLE h; HKEY k; STARTUPINFOA si; PROCESS_INFORMATION pi; char c[MAX_PATH + 8]; DWORD n;
    memset(r, 'n', N); r[N] = 0;
    h = CreateFileA(file, GENERIC_WRITE, 7, NULL, OPEN_EXISTING, 0, NULL); if (h != INVALID_HANDLE_VALUE) { r[0] = 'y'; CloseHandle(h); }
    if (!RegOpenKeyExA(HKEY_CURRENT_USER, "Software", 0, KEY_SET_VALUE, &k)) { r[1] = 'y'; RegCloseKey(k); }
    h = OpenProcess(PROCESS_VM_WRITE | PROCESS_VM_OPERATION, FALSE, boss); if (h) { r[2] = 'y'; CloseHandle(h); }
    h = OpenProcess(PROCESS_TERMINATE, FALSE, boss); if (h) { r[3] = 'y'; CloseHandle(h); }
    h = OpenProcess(PROCESS_VM_READ, FALSE, other); if (h) { r[4] = 'y'; CloseHandle(h); }
    memset(&si, 0, sizeof si); si.cb = sizeof si; lstrcpyA(c, me); lstrcatA(c, " /n"); if (CreateProcessA(NULL, c, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) { r[5] = 'y'; CloseHandle(pi.hProcess); CloseHandle(pi.hThread); }
    if (!RegOpenKeyExA(HKEY_LOCAL_MACHINE, "Software", 0, KEY_SET_VALUE, &k)) { r[6] = 'y'; RegCloseKey(k); }
    GetSystemDirectoryA(c, MAX_PATH); lstrcatA(c, "\\KERNEL32.DLL"); h = CreateFileA(c, GENERIC_READ, 1, NULL, OPEN_EXISTING, 0, NULL); if (h != INVALID_HANDLE_VALUE) { r[7] = 'y'; CloseHandle(h); }
    if (!RegOpenKeyExA(HKEY_LOCAL_MACHINE, "Software", 0, KEY_READ, &k)) { r[8] = 'y'; RegCloseKey(k); }
    h = CreateEventA(NULL, FALSE, FALSE, NULL); if (h) { r[9] = 'y'; CloseHandle(h); }
    h = CreateFileA(low, GENERIC_WRITE, 7, NULL, OPEN_EXISTING, 0, NULL); if (h != INVALID_HANDLE_VALUE) { r[10] = 'y'; CloseHandle(h); }
    WriteFile(pipe, r, N, &n, NULL); return 0;
}
static int run(const char *what, HANDLE tok, HANDLE job, const char *file, const char *low, DWORD other, int judge)
{
    BOOL (WINAPI *cpu)(HANDLE, LPCSTR, LPSTR, void *, void *, BOOL, DWORD, void *, LPCSTR, LPSTARTUPINFOA, LPPROCESS_INFORMATION) = f("ADVAPI32.DLL", "CreateProcessAsUserA"); BOOL (WINAPI *aj)(HANDLE, HANDLE) = f("KERNEL32.DLL", "AssignProcessToJobObject");
    SECURITY_ATTRIBUTES sa = { sizeof sa, NULL, TRUE }; HANDLE rd, wr; STARTUPINFOA si; PROCESS_INFORMATION pi; char cmd[3 * MAX_PATH], r[N + 1]; DWORD n = 0, x = 0; BOOL ok; int i;
    CreatePipe(&rd, &wr, &sa, 0); memset(&si, 0, sizeof si); si.cb = sizeof si; memset(r, 0, sizeof r); sprintf(cmd, "\"%s\" /c %s %s %lu %lu %lu", me, file, low, GetCurrentProcessId(), other, (DWORD)(ULONG_PTR)wr);
    ok = tok ? cpu && cpu(tok, me, cmd, NULL, NULL, TRUE, CREATE_SUSPENDED, NULL, NULL, &si, &pi) : CreateProcessA(me, cmd, NULL, NULL, TRUE, CREATE_SUSPENDED, NULL, NULL, &si, &pi);
    say(what, ok, ""); CloseHandle(wr); if (!ok) { CloseHandle(rd); return 0; }
    if (job) say("  put into the job", aj && aj(job, pi.hProcess), ""); ResumeThread(pi.hThread);
    if (WaitForSingleObject(pi.hProcess, 60000)) TerminateProcess(pi.hProcess, 1); GetExitCodeProcess(pi.hProcess, &x);
    if (!ReadFile(rd, r, N, &n, NULL) || n != N) { fprintf(o, "  it did not come to its test: exit code %lx\n", x); if (judge) bad++; }
    else for (i = 0; i < N; i++) { int w = judge && r[i] != want[i]; fprintf(o, "    %-46s %s%s\n", Q[i], r[i] == 'y' ? "can" : "cannot", w ? "   WRONG" : ""); bad += w; }
    fflush(o); CloseHandle(rd); CloseHandle(pi.hThread); CloseHandle(pi.hProcess); return n == N;
}
int main(int n, char **v)
{
    HANDLE t = NULL, r = NULL, j, j2; BOOL ok; DWORD k, i, m = 0; static BYTE b[8192], sid[68], su[68], sw[68], sr[68], sl[68], si4[68]; char file[MAX_PATH], low[MAX_PATH], s[200]; HDESK d; HKEY hk; STARTUPINFOA si; PROCESS_INFORMATION op;
    BOOL (WINAPI *ws)(int, PSID, PSID, DWORD *); BOOL (WINAPI *crt)(HANDLE, DWORD, DWORD, PSID_AND_ATTRIBUTES, DWORD, PLUID_AND_ATTRIBUTES, DWORD, PSID_AND_ATTRIBUTES, HANDLE *);
    HANDLE (WINAPI *cj)(LPSECURITY_ATTRIBUTES, LPCSTR); BOOL (WINAPI *sj)(HANDLE, int, void *, DWORD); BOOL (WINAPI *ma)(PACL, DWORD, DWORD, DWORD, PSID); HDESK (WINAPI *cd)(LPCSTR, LPCSTR, void *, DWORD, ACCESS_MASK, void *); BOOL (WINAPI *xd)(HDESK);
    GetModuleFileNameA(NULL, me, MAX_PATH);
    if (n > 1 && !strcmp(v[1], "/n")) return 0;
    if (n > 1 && !strcmp(v[1], "/p")) { TOKEN_PRIVILEGES p; if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &t)) return 3; p.PrivilegeCount = 1; p.Privileges[0].Attributes = 2; LookupPrivilegeValueA(NULL, "SeShutdownPrivilege", &p.Privileges[0].Luid); SetLastError(0); AdjustTokenPrivileges(t, FALSE, &p, 0, NULL, NULL); return GetLastError() == 1300 ? 0 : 1; }
    if (n > 1 && !strcmp(v[1], "/w")) { Sleep(120000); return 0; }
    if (n > 6 && !strcmp(v[1], "/c")) return child(v[2], v[3], strtoul(v[4], NULL, 10), strtoul(v[5], NULL, 10), (HANDLE)(ULONG_PTR)strtoul(v[6], NULL, 10));
    if (n < 2) return 2;
    o = fopen(v[1], "w"); if (!o) return 2;
    ws = f("ADVAPI32.DLL", "CreateWellKnownSid"); crt = f("ADVAPI32.DLL", "CreateRestrictedToken"); cj = f("KERNEL32.DLL", "CreateJobObjectA"); sj = f("KERNEL32.DLL", "SetInformationJobObject"); ma = f("ADVAPI32.DLL", "AddMandatoryAce");
    fprintf(o, "job\n"); j = cj ? cj(NULL, NULL) : NULL; say("  CreateJobObject", j != NULL, "");
    if (j && sj) {
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION x; JOBOBJECT_BASIC_UI_RESTRICTIONS u; memset(&x, 0, sizeof x); x.BasicLimitInformation.ActiveProcessLimit = 1;
        x.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_ACTIVE_PROCESS | JOB_OBJECT_LIMIT_DIE_ON_UNHANDLED_EXCEPTION; say("  one process at most, no error box", sj(j, 9, &x, sizeof x), "");
        x.BasicLimitInformation.LimitFlags |= JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE; say("  end with the job's last handle (2000h)", sj(j, 9, &x, sizeof x), "");
        u.UIRestrictionsClass = 0xFF; say("  all limits of the user interface", sj(j, 4, &u, sizeof u), "");
    }
    fprintf(o, "token\n"); ok = OpenProcessToken(GetCurrentProcess(), TOKEN_ALL_ACCESS, &t); say("  OpenProcessToken", ok, "");
    k = sizeof b; ok = GetTokenInformation(t, (TOKEN_INFORMATION_CLASS)28, b, sizeof b, &k); say("  the logon SID, class 28", ok, ""); if (ok && ((TOKEN_GROUPS *)b)->GroupCount) { PSID q = ((TOKEN_GROUPS *)b)->Groups[0].Sid; memcpy(sl, q, GetLengthSid(q)); }
    if (!sl[0]) { k = sizeof b; if (GetTokenInformation(t, TokenGroups, b, sizeof b, &k)) for (i = 0; i < ((TOKEN_GROUPS *)b)->GroupCount; i++) if ((((TOKEN_GROUPS *)b)->Groups[i].Attributes & 0xC0000000UL) == 0xC0000000UL) { PSID q = ((TOKEN_GROUPS *)b)->Groups[i].Sid; memcpy(sl, q, GetLengthSid(q)); } }
    k = 68; ws && ws(27 /* BUILTIN\Users; 26 would be the administrators */, NULL, su, &k); k = 68; ws && ws(1, NULL, sw, &k); k = 68; ws && ws(18, NULL, sr, &k); k = 68; ws && ws(11, NULL, si4, &k); k = 68; say("  the SID of the low level", ws && ws(66, NULL, sid, &k), "");
    k = sizeof b; ok = GetTokenInformation(t, TokenGroups, b, sizeof b, &k);
    if (crt && ok) {
        SID_AND_ATTRIBUTES a[4], dn[200]; TOKEN_GROUPS *q = (TOKEN_GROUPS *)b; memset(a, 0, sizeof a); a[0].Sid = su; a[1].Sid = sw; a[2].Sid = sr; a[3].Sid = sl; memset(dn, 0, sizeof dn);
        for (i = 0; i < q->GroupCount && m < 200; i++) if ((q->Groups[i].Attributes & 0xC0000000UL) != 0xC0000000UL && !EqualSid(q->Groups[i].Sid, su) && !EqualSid(q->Groups[i].Sid, sw) && !EqualSid(q->Groups[i].Sid, si4) && !(q->Groups[i].Attributes & 0x20)) dn[m++].Sid = q->Groups[i].Sid;
        ok = crt(t, DISABLE_MAX_PRIVILEGE, m, dn, 0, NULL, sl[0] ? 4 : 3, a, &r); sprintf(s, "%lu groups for denying only%s", m, sl[0] ? "" : ", NO LOGON SESSION"); say("  CreateRestrictedToken as for web pages", ok, s);
    }
    if (r) {
        TOKEN_PRIVILEGES p; TOKEN_MANDATORY_LABEL l; memset(&l, 0, sizeof l); if (!sid[0]) { static const BYTE lo[12] = { 1, 1, 0, 0, 0, 0, 0, 16, 0, 16, 0, 0 }; memcpy(sid, lo, 12); } l.Label.Sid = sid; l.Label.Attributes = 0x20; say("  SetTokenInformation: low level, class 25", SetTokenInformation(r, (TOKEN_INFORMATION_CLASS)25, &l, sizeof l + 12), "");
        { HANDLE r2 = NULL; if (crt(t, 0, 0, NULL, 0, NULL, 0, NULL, &r2)) { p.PrivilegeCount = 1; p.Privileges[0].Attributes = 4; LookupPrivilegeValueA(NULL, "SeShutdownPrivilege", &p.Privileges[0].Luid); SetLastError(0); ok = AdjustTokenPrivileges(r2, FALSE, &p, 0, NULL, NULL) && !GetLastError(); k = 0; GetTokenInformation(r2, TokenPrivileges, b, sizeof b, &k); m = 0; for (i = 0; i < ((TOKEN_PRIVILEGES *)b)->PrivilegeCount; i++) if (((TOKEN_PRIVILEGES *)b)->Privileges[i].Luid.LowPart == p.Privileges[0].Luid.LowPart) m = 1; say("  a privilege removed", ok, m ? "BUT IT IS STILL IN THE TOKEN" : "and gone");
            if (ok) { STARTUPINFOA s2; PROCESS_INFORMATION p2; char c2[MAX_PATH + 8]; BOOL (WINAPI *cp)(HANDLE, LPCSTR, LPSTR, void *, void *, BOOL, DWORD, void *, LPCSTR, LPSTARTUPINFOA, LPPROCESS_INFORMATION) = f("ADVAPI32.DLL", "CreateProcessAsUserA"); memset(&s2, 0, sizeof s2); s2.cb = sizeof s2; sprintf(c2, "\"%s\" /p", me); k = 9; if (cp && cp(r2, me, c2, NULL, NULL, FALSE, 0, NULL, NULL, &s2, &p2)) { WaitForSingleObject(p2.hProcess, 30000); GetExitCodeProcess(p2.hProcess, &k); CloseHandle(p2.hThread); CloseHandle(p2.hProcess); } fprintf(o, "    a program started with it %s\n", k == 0 ? "cannot switch it on" : k == 1 ? "SWITCHES IT ON AGAIN   WRONG" : k == 9 ? "was not started   WRONG" : "could not look   WRONG"); bad += k != 0; }
            CloseHandle(r2); } }
    }
    fprintf(o, "objects\n"); InitializeAcl((ACL *)b, sizeof b, 2); say("  AddMandatoryAce", ma && ma((ACL *)b, 4, 0, 1, sid), "");
    cd = f("USER32.DLL", "CreateDesktopA"); xd = f("USER32.DLL", "CloseDesktop"); d = cd ? cd("sbxask", NULL, NULL, 0, GENERIC_ALL, NULL) : NULL; say("  a desktop of its own", d != NULL, "");
    { static BYTE g[4096]; DWORD q = 0; if (GetTokenInformation(t, TokenDefaultDacl, g, sizeof g, &q)) { SECURITY_DESCRIPTOR sd; char *x = NULL; BOOL (WINAPI *tx)(PSECURITY_DESCRIPTOR, DWORD, SECURITY_INFORMATION, LPSTR *, ULONG *) = f("ADVAPI32.DLL", "ConvertSecurityDescriptorToStringSecurityDescriptorA"); InitializeSecurityDescriptor(&sd, 1); SetSecurityDescriptorDacl(&sd, TRUE, ((TOKEN_DEFAULT_DACL *)g)->DefaultDacl, FALSE); if (tx && tx(&sd, 1, DACL_SECURITY_INFORMATION, &x, NULL)) { fprintf(o, "  what new objects grant: %s\n", x); LocalFree(x); } } }
    sddl("this process", GetCurrentProcess(), 0); if (!RegOpenKeyExA(HKEY_CURRENT_USER, "Software", 0, KEY_READ, &hk)) { sddl("HKCU\\Software", hk, 1); RegCloseKey(hk); }
    GetEnvironmentVariableA("USERPROFILE", file, MAX_PATH - 40); { char fs[20] = "?", rt[4]; memcpy(rt, file, 3); rt[3] = 0; GetVolumeInformationA(rt, NULL, 0, NULL, NULL, NULL, fs, 20); GetShortPathNameA(file, file, MAX_PATH - 40); fprintf(o, "  the user's files: %s, %s\n", file, fs); }
    lstrcpyA(low, file); lstrcatA(file, "\\sbx.tst"); lstrcatA(low, "\\sbxlow.tst");
    { HANDLE h = CreateFileA(file, GENERIC_WRITE | READ_CONTROL, 0, NULL, CREATE_ALWAYS, 0, NULL); if (h != INVALID_HANDLE_VALUE) { sddl("a file of the user's", h, 0); CloseHandle(h); } h = CreateFileA(low, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL); if (h != INVALID_HANDLE_VALUE) CloseHandle(h); }
    {   /* labelled low, as a program does for its folder of temporary files */
        DWORD (WINAPI *ss)(LPSTR, int, SECURITY_INFORMATION, PSID, PSID, PACL, PACL) = f("ADVAPI32.DLL", "SetNamedSecurityInfoA"); DWORD e = 1; InitializeAcl((ACL *)b, 1000, 2); if (ma && ma((ACL *)b, 2, 0, 1, sid) && ss) e = ss(low, 1 /* a file */, 0x10 /* LABEL */, NULL, NULL, NULL, (PACL)b); SetLastError(e); say("  a file labelled low", e == 0, ""); { HANDLE h = CreateFileA(low, READ_CONTROL, 7, NULL, OPEN_EXISTING, 0, NULL); if (h != INVALID_HANDLE_VALUE) { sddl("it grants", h, 0); CloseHandle(h); } }
        if (r && GetTokenInformation(r, (TOKEN_INFORMATION_CLASS)11, b, sizeof b, &k)) { TOKEN_GROUPS *g = (TOKEN_GROUPS *)b; fprintf(o, "  the restricting SIDs of the token:"); for (i = 0; i < g->GroupCount; i++) { BYTE *q = g->Groups[i].Sid; fprintf(o, " S-1-%d-%lu", q[7], ((DWORD *)q)[1 + q[1]]); } fprintf(o, "\n"); }
    }
    memset(&si, 0, sizeof si); si.cb = sizeof si; sprintf(s, "\"%s\" /w", me); memset(&op, 0, sizeof op); CreateProcessA(me, s, NULL, NULL, FALSE, 0, NULL, NULL, &si, &op);
    fprintf(o, "children\n"); run("  an ordinary one (for comparison)", NULL, NULL, file, low, op.dwProcessId, 0); if (r) run("  one with the token", r, j, file, low, op.dwProcessId, 1); else bad++;
    if (crt) {
        /* the first token of a sandboxed process: all of the user's own SIDs restrict it, so nothing is held - until it is set to the low level.  "Yes" to that must be kept */
        static BYTE g[8192], us[256]; SID_AND_ATTRIBUTES a[200]; TOKEN_GROUPS *q = (TOKEN_GROUPS *)g; HANDLE all = NULL; TOKEN_MANDATORY_LABEL l; memset(a, 0, sizeof a); m = 0;
        GetTokenInformation(t, TokenGroups, g, sizeof g, &k); GetTokenInformation(t, TokenUser, us, sizeof us, &k); a[m++].Sid = ((TOKEN_USER *)us)->User.Sid; for (i = 0; i < q->GroupCount && m < 200; i++) if (!(q->Groups[i].Attributes & 0x20)) a[m++].Sid = q->Groups[i].Sid;
        ok = crt(t, 0, 0, NULL, 0, NULL, m, a, &all); say("  a token restricted to all of the user's own SIDs", ok, ""); if (ok) run("  one with it, before (for comparison)", all, NULL, file, low, op.dwProcessId, 0);
        memset(&l, 0, sizeof l); l.Label.Sid = sid; l.Label.Attributes = 0x20;
        if (ok && SetTokenInformation(all, (TOKEN_INFORMATION_CLASS)25, &l, sizeof l + 12)) { say("  it is set to the low level", 1, ""); j2 = cj(NULL, NULL); { JOBOBJECT_EXTENDED_LIMIT_INFORMATION x; memset(&x, 0, sizeof x); x.BasicLimitInformation.ActiveProcessLimit = 1; x.BasicLimitInformation.LimitFlags = 8; sj(j2, 9, &x, sizeof x); } run("  one with it now", all, j2, file, low, op.dwProcessId, 1);
            k = 0; if (GetTokenInformation(all, (TOKEN_INFORMATION_CLASS)25, g, sizeof g, &k)) fprintf(o, "  its level is said to be %lx\n", ((DWORD *)((TOKEN_MANDATORY_LABEL *)g)->Label.Sid)[2]); }
        else say("  it is set to the low level", 0, "");
        ok = SetTokenInformation(t, (TOKEN_INFORMATION_CLASS)25, &l, sizeof l + 12); say("  this process's own token, set to the low level", ok, ok ? "" : "(right before Vista: nobody can exchange it)");
        if (ok) { HKEY z; ok = !RegOpenKeyExA(HKEY_CURRENT_USER, "Software", 0, KEY_SET_VALUE, &z); if (ok) { fprintf(o, "    IT STILL WRITES THE REGISTRY   WRONG\n"); bad++; } }
    }
    if (op.hProcess) TerminateProcess(op.hProcess, 0); DeleteFileA(file); DeleteFileA(low); if (d && xd) xd(d); fprintf(o, "%d wrong\n", bad); fclose(o); return bad;
}
