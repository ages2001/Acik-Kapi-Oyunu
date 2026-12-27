/*
 * svctest.c - RetroExtender: a program as a service (src/shim/shimapi95.c)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   SVCTEST              (through REXLDR, by an administrator, Windows NT)
 *
 * Copies itself to "<drive>:\Service Test\Service Program.exe" - a name NT
 * 3.1's FAT and its service controller do not know - makes a service of it
 * with a quoted command line, starts it, asks it for its arguments, stops it.
 * Then the same with a service whose key holds the long name, as an older
 * RetroExtender left it.  ChangeServiceConfig, after which the controller must
 * still answer.  Who may use the service, changed as WiX's custom action does it
 * (Office 2007's "ose").  Everything is removed at the end.
 */
#include <windows.h>
#include <winsvc.h>
#include <aclapi.h>
#include <stdio.h>
#include <string.h>

static int ok, bad;
static void is(const char *what, long got, long want)
{ if (got == want) { ok++; printf("ok   %s\n", what); } else { bad++; printf("FAIL %s: %ld, not %ld (error %lu)\n", what, got, want, GetLastError()); } }
#define NAME "RexSvcTest"

/* ---- the service ---- */
static SERVICE_STATUS_HANDLE sh; static SERVICE_STATUS st; static HANDLE stop; static char cl[600];
static void state(DWORD s) { st.dwServiceType = SERVICE_WIN32_OWN_PROCESS; st.dwCurrentState = s; st.dwControlsAccepted = s == SERVICE_RUNNING ? SERVICE_ACCEPT_STOP : 0; st.dwWaitHint = 5000; SetServiceStatus(sh, &st); }
static void WINAPI ctl(DWORD c) { if (c == SERVICE_CONTROL_STOP) { state(SERVICE_STOP_PENDING); SetEvent(stop); } else state(st.dwCurrentState); }
static void WINAPI smain(DWORD c, LPSTR *v)
{
    HKEY k; char t[900]; DWORD d; (void)v;
    sh = RegisterServiceCtrlHandlerA(NAME, ctl); stop = CreateEventA(NULL, TRUE, FALSE, NULL);
    wsprintfA(t, "%lu|%s", c, cl);
    if (!RegCreateKeyExA(HKEY_LOCAL_MACHINE, "SOFTWARE\\RexSvcTest", 0, NULL, 0, KEY_WRITE, NULL, &k, &d)) { RegSetValueExA(k, "Said", 0, REG_SZ, (BYTE *)t, lstrlenA(t) + 1); RegCloseKey(k); }
    state(SERVICE_RUNNING); WaitForSingleObject(stop, 60000); state(SERVICE_STOPPED);
}

/* ---- the test ---- */
static SC_HANDLE m;
static int said(char *t) { HKEY k; DWORD n = 900, ty; int r = 0; t[0] = 0; if (!RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SOFTWARE\\RexSvcTest", 0, KEY_READ, &k)) { r = !RegQueryValueExA(k, "Said", NULL, &ty, (BYTE *)t, &n); RegCloseKey(k); } return r; }
static void unsaid(void) { RegDeleteKeyA(HKEY_LOCAL_MACHINE, "SOFTWARE\\RexSvcTest"); }
static DWORD now(SC_HANDLE s, DWORD want) { SERVICE_STATUS q; int i; memset(&q, 0, sizeof q); for (i = 0; i < 60; i++) { if (!QueryServiceStatus(s, &q)) return 0; if (q.dwCurrentState == want) break; Sleep(500); } return q.dwCurrentState; }
static void run(const char *how)
{
    SC_HANDLE s = OpenServiceA(m, NAME, SERVICE_START | SERVICE_STOP | SERVICE_QUERY_STATUS); SERVICE_STATUS q; char t[900]; DWORD t0 = GetTickCount();
    printf("     %s\n", how); unsaid();
    is("opened", s != NULL, 1); if (!s) return;
    is("started", StartServiceA(s, 0, NULL), 1); is("running", now(s, SERVICE_RUNNING), SERVICE_RUNNING); printf("     after %lu ms\n", GetTickCount() - t0);
    is("it said something", said(t), 1); printf("     \"%s\"\n", t); is("its argument came", strstr(t, "-asservice one two") != NULL, 1);
    is("told to stop", ControlService(s, SERVICE_CONTROL_STOP, &q), 1); is("stopped", now(s, SERVICE_STOPPED), SERVICE_STOPPED);
    CloseServiceHandle(s);
}
static void image(char *t, int n) { HKEY k; DWORD ty, z = n; t[0] = 0; if (!RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Services\\" NAME, 0, KEY_READ, &k)) { RegQueryValueExA(k, "ImagePath", NULL, &ty, (BYTE *)t, &z); RegCloseKey(k); } }

/* INTERACTIVE may do what 413 says: WiX's ExecSecureObjects, call by call */
#define FN(f) FARPROC p_##f = GetProcAddress(LoadLibraryA("ADVAPI32.DLL"), #f)
static int aces(const WCHAR *w, PSID who, DWORD *mask)
{
    PACL a = NULL; PSECURITY_DESCRIPTOR d = NULL; DWORD i, r; int n = 0; FN(GetNamedSecurityInfoW);
    r = ((DWORD (WINAPI *)(const WCHAR *, int, DWORD, void *, void *, PACL *, void *, PSECURITY_DESCRIPTOR *))p_GetNamedSecurityInfoW)(w, SE_SERVICE, DACL_SECURITY_INFORMATION, NULL, NULL, &a, NULL, &d);
    if (r) { printf("     GetNamedSecurityInfoW: %lu\n", r); return -1; }
    for (i = 0; a && i < a->AceCount; i++) { ACCESS_ALLOWED_ACE *e; if (GetAce(a, i, (LPVOID *)&e)) { n++; if (who && e->Header.AceType == ACCESS_ALLOWED_ACE_TYPE && EqualSid((PSID)&e->SidStart, who)) *mask = e->Mask; } }
    LocalFree(d);
    return n;
}
static void rights(void)
{
    static const WCHAR w[] = { 'R','e','x','S','v','c','T','e','s','t',0 }, it[] = { 'I','N','T','E','R','A','C','T','I','V','E',0 };
    BYTE sid[80]; WCHAR dom[80]; DWORD ns = sizeof sid, nd = 80, r, mask = 0; SID_NAME_USE u; EXPLICIT_ACCESSW ea; PACL a = NULL, b = NULL; PSECURITY_DESCRIPTOR d = NULL; int n;
    FN(LookupAccountNameW); FN(BuildTrusteeWithSidW); FN(SetEntriesInAclW); FN(GetNamedSecurityInfoW); FN(SetNamedSecurityInfoW);
    is("INTERACTIVE is known", ((BOOL (WINAPI *)(void *, const WCHAR *, PSID, DWORD *, WCHAR *, DWORD *, SID_NAME_USE *))p_LookupAccountNameW)(NULL, it, sid, &ns, dom, &nd, &u) != 0, 1);
    n = aces(w, sid, &mask); is("the service's list of rights", n > 0, 1); printf("     %d entries, INTERACTIVE %08lx\n", n, mask);
    r = ((DWORD (WINAPI *)(const WCHAR *, int, DWORD, void *, void *, PACL *, void *, PSECURITY_DESCRIPTOR *))p_GetNamedSecurityInfoW)(w, SE_SERVICE, DACL_SECURITY_INFORMATION, NULL, NULL, &a, NULL, &d);
    is("GetNamedSecurityInfo", r, 0); if (r) return;
    memset(&ea, 0, sizeof ea); ea.grfAccessPermissions = 413; ea.grfAccessMode = SET_ACCESS; ea.grfInheritance = SUB_CONTAINERS_AND_OBJECTS_INHERIT;
    ((void (WINAPI *)(void *, PSID))p_BuildTrusteeWithSidW)(&ea.Trustee, sid);
    r = ((DWORD (WINAPI *)(ULONG, void *, PACL, PACL *))p_SetEntriesInAclW)(1, &ea, a, &b); is("SetEntriesInAcl", r, 0);
    r = ((DWORD (WINAPI *)(const WCHAR *, int, DWORD, PSID, PSID, PACL, PACL))p_SetNamedSecurityInfoW)(w, SE_SERVICE, DACL_SECURITY_INFORMATION, NULL, NULL, b, NULL); is("SetNamedSecurityInfo", r, 0);
    mask = 0; n = aces(w, sid, &mask); is("INTERACTIVE has them now", (long)mask, 413); printf("     %d entries\n", n);
    LocalFree(b); LocalFree(d);
}

int main(int c, char **v)
{
    char me[MAX_PATH], dir[MAX_PATH], prg[MAX_PATH], line[700], t[700]; SC_HANDLE s; HKEY k; QUERY_SERVICE_CONFIGA *qc = (QUERY_SERVICE_CONFIGA *)t; DWORD need;
    if (c > 1 && !strcmp(v[1], "-asservice")) {
        SERVICE_TABLE_ENTRYA e[2]; strncpy(cl, GetCommandLineA(), sizeof cl - 1);
        e[0].lpServiceName = NAME; e[0].lpServiceProc = smain; e[1].lpServiceName = NULL; e[1].lpServiceProc = NULL;
        return !StartServiceCtrlDispatcherA(e);
    }
    if (c > 1 && !strcmp(v[1], "-start")) { m = OpenSCManagerA(NULL, NULL, SC_MANAGER_ALL_ACCESS); run("with the long name in its key"); return bad != 0; }
    GetModuleFileNameA(NULL, me, sizeof me); GetWindowsDirectoryA(dir, sizeof dir); lstrcpyA(dir + 3, "Service Test"); wsprintfA(prg, "%s\\Service Program.exe", dir);
    CreateDirectoryA(dir, NULL); is("a copy under a long name", CopyFileA(me, prg, FALSE), 1);
    m = OpenSCManagerA(NULL, NULL, SC_MANAGER_ALL_ACCESS); is("the service controller", m != NULL, 1); if (!m) return 1;
    s = OpenServiceA(m, NAME, SERVICE_ALL_ACCESS); if (s) { DeleteService(s); CloseServiceHandle(s); Sleep(1000); }
    wsprintfA(line, "\"%s\" -asservice one two", prg);
    s = CreateServiceA(m, NAME, "RetroExtender test", SERVICE_ALL_ACCESS, SERVICE_WIN32_OWN_PROCESS, SERVICE_DEMAND_START, SERVICE_ERROR_NORMAL, line, NULL, NULL, NULL, NULL, NULL);
    is("CreateService", s != NULL, 1); if (!s) return 1;
    image(t, sizeof t); printf("     ImagePath: %s\n", t);
    run("made with a quoted long name");
    if (!RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Services\\" NAME, 0, KEY_ALL_ACCESS, &k)) { is("the long name into its key", RegSetValueExA(k, "ImagePath", 0, REG_EXPAND_SZ, (BYTE *)line, lstrlenA(line) + 1), 0); RegCloseKey(k); }
    /* (by another process of this program: each looks at a service once) */
    {
        STARTUPINFOA si; PROCESS_INFORMATION pi; char q[MAX_PATH + 20]; DWORD x = 99; memset(&si, 0, sizeof si); si.cb = sizeof si;
        wsprintfA(q, "%s -start", me);
        if (CreateProcessA(NULL, q, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) { WaitForSingleObject(pi.hProcess, 120000); GetExitCodeProcess(pi.hProcess, &x); CloseHandle(pi.hThread); CloseHandle(pi.hProcess); }
        is("a service with the long name in its key starts, too", x, 0); image(t, sizeof t); printf("     ImagePath: %s\n", t);
    }
    rights();
    is("ChangeServiceConfig", ChangeServiceConfigA(s, SERVICE_NO_CHANGE, SERVICE_DISABLED, SERVICE_NO_CHANGE, NULL, NULL, NULL, NULL, NULL, NULL, "Another name"), 1);
    { SC_HANDLE m2 = OpenSCManagerA(NULL, NULL, SC_MANAGER_CONNECT); is("the controller still answers", m2 != NULL, 1); if (m2) CloseServiceHandle(m2); }
    if (QueryServiceConfigA(s, qc, sizeof t, &need)) printf("     now: start %lu, \"%s\"\n", qc->dwStartType, qc->lpDisplayName);
    is("DeleteService", DeleteService(s), 1); CloseServiceHandle(s); CloseServiceHandle(m); unsaid();
    Sleep(1000); SetFileAttributesA(prg, FILE_ATTRIBUTE_NORMAL); is("the program removed", DeleteFileA(prg), 1); is("its folder", RemoveDirectoryA(dir), 1);
    printf("%d right, %d wrong\n", ok, bad);
    return bad != 0;
}
