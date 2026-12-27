/*
 * rexwatch.c - REXLDR /SVCWATCH <process> <service>: the failure actions of a service
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Windows 2000's service controller starts a service again, restarts the
 * computer or runs a program when the service's program ends without having
 * said that it stopped.  Before it the controller only notes the failure
 * (ERROR_PROCESS_ABORTED as the service's exit code).  REXSHIM starts this
 * beside a service program that has such actions (shimapi118.c); it waits for
 * the program's end and does the action whose turn it is: the first failure's,
 * the second's ..., the last one for all that follow; the count begins anew
 * when the time given for that has passed since the last failure.
 */
#include <windows.h>
#include <winsvc.h>
#include <string.h>
#include "rex.h"
#include "rexlegacy.h"

void rexw_trace(const char *what, const char *detail, DWORD a, DWORD b);        /* rexldr.c */

static FARPROC adv(const char *n) { HMODULE m = GetModuleHandleA("ADVAPI32.DLL"); if (!m) m = LoadLibraryA("ADVAPI32.DLL"); return m ? GetProcAddress(m, n) : NULL; }
static DWORD now_s(void)                                  /* seconds, for differences */
{
    SYSTEMTIME st; FILETIME ft; ULONGLONG t;
    GetSystemTime(&st); SystemTimeToFileTime(&st, &ft); t = ((ULONGLONG)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
    return (DWORD)(t / 10000000);
}
static int text(HKEY k, const char *n, char *o, DWORD cb) { DWORD t; o[0] = 0; cb--; if (RegQueryValueExA(k, n, NULL, &t, (BYTE *)o, &cb) != ERROR_SUCCESS) return 0; o[cb] = 0; return o[0] != 0; }

int rexwatch(DWORD pid, const char *name)
{
    typedef SC_HANDLE (WINAPI *P_OM)(LPCSTR, LPCSTR, DWORD); typedef SC_HANDLE (WINAPI *P_OS)(SC_HANDLE, LPCSTR, DWORD);
    typedef BOOL (WINAPI *P_QS)(SC_HANDLE, LPSERVICE_STATUS); typedef BOOL (WINAPI *P_SS)(SC_HANDLE, DWORD, LPCSTR *);
    typedef BOOL (WINAPI *P_IS)(LPSTR, LPSTR, DWORD, BOOL, BOOL);
    P_OM om = (P_OM)adv("OpenSCManagerA"); P_OS os = (P_OS)adv("OpenServiceA"); P_QS qs = (P_QS)adv("QueryServiceStatus"); P_SS ss = (P_SS)adv("StartServiceA");
    HANDLE p; SC_HANDLE m, s; SERVICE_STATUS st; HKEY k; char key[300], t[512]; DWORD a[205], cb = sizeof a, ty, f[2], w; int i, type;
    if (!om || !os || !qs || !ss || !name[0] || lstrlenA(name) > 200) return 1;
    p = OpenProcess(SYNCHRONIZE, FALSE, pid);
    if (!p) return 2;
    WaitForSingleObject(p, INFINITE);
    CloseHandle(p);
    m = om(NULL, NULL, SC_MANAGER_CONNECT); s = m ? os(m, name, SERVICE_QUERY_STATUS | SERVICE_START) : NULL;
    if (!s) return 3;
    for (i = 0; i < 100; i++) {                            /* the controller notices it a little later */
        memset(&st, 0, sizeof st);
        if (!qs(s, &st)) return 4;
        if (st.dwCurrentState == SERVICE_STOPPED) break;
        Sleep(100);
    }
    if (st.dwCurrentState != SERVICE_STOPPED || st.dwWin32ExitCode != ERROR_PROCESS_ABORTED) return 0;      /* ended as it should, or runs again already */
    lstrcpyA(key, "SYSTEM\\CurrentControlSet\\Services\\"); lstrcatA(key, name);
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, key, 0, KEY_READ | KEY_SET_VALUE, &k) != ERROR_SUCCESS) return 5;
    memset(a, 0, sizeof a);
    if (RegQueryValueExA(k, "FailureActions", NULL, &ty, (BYTE *)a, &cb) != ERROR_SUCCESS || cb < 28 || !a[3]) return 0;
    if (a[3] > (cb - 20) / 8) a[3] = (cb - 20) / 8;
    cb = sizeof f; f[0] = f[1] = 0;
    if (RegQueryValueExA(k, "RexFailures", NULL, &ty, (BYTE *)f, &cb) != ERROR_SUCCESS || cb != sizeof f) f[0] = f[1] = 0;
    if (a[0] != INFINITE && now_s() - f[1] > a[0]) f[0] = 0;               /* (that long without a failure) */
    i = (int)(f[0] < a[3] ? f[0] : a[3] - 1);
    f[0]++; f[1] = now_s();
    RegSetValueExA(k, "RexFailures", 0, REG_BINARY, (const BYTE *)f, sizeof f);
    type = (int)a[5 + 2 * i]; w = a[6 + 2 * i];
    rexw_trace("REXLDR: service failed, its action", name, (DWORD)type, w);
    if (type == 2) {                                         /* restart the computer: the delay is the warning's */
        P_IS is = (P_IS)adv("InitiateSystemShutdownA");
        typedef BOOL (WINAPI *P_PT)(HANDLE, DWORD, PHANDLE); typedef BOOL (WINAPI *P_LP)(LPCSTR, LPCSTR, PLUID); typedef BOOL (WINAPI *P_AP)(HANDLE, BOOL, PTOKEN_PRIVILEGES, DWORD, PTOKEN_PRIVILEGES, PDWORD);
        P_PT pt = (P_PT)adv("OpenProcessToken"); P_LP lp = (P_LP)adv("LookupPrivilegeValueA"); P_AP ap = (P_AP)adv("AdjustTokenPrivileges"); HANDLE tk; TOKEN_PRIVILEGES tp;
        if (pt && lp && ap && pt(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &tk)) {
            tp.PrivilegeCount = 1; tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
            if (lp(NULL, "SeShutdownPrivilege", &tp.Privileges[0].Luid)) ap(tk, FALSE, &tp, 0, NULL, NULL);
            CloseHandle(tk);
        }
        if (!text(k, "RebootMessage", t, sizeof t)) wsprintfA(t, "The service %s failed.", name);
        RegCloseKey(k);
        return is && is(NULL, t, w / 1000, TRUE, TRUE) ? 0 : 6;
    }
    Sleep(w);
    if (type == 1) { RegCloseKey(k); return ss(s, 0, NULL) ? 0 : 7; }
    if (type == 3 && text(k, "FailureCommand", t, sizeof t)) {
        STARTUPINFOA si; PROCESS_INFORMATION pi; char c[2 * MAX_PATH + 512], me[MAX_PATH];
        /* "%1%" stands for the number of failures */
        char *q = strstr(t, "%1%"), n[16];
        wsprintfA(n, "%lu", f[0]);
        GetModuleFileNameA(NULL, me, MAX_PATH); wsprintfA(c, "\"%s\" ", me);
        if (q) { *q = 0; lstrcatA(c, t); lstrcatA(c, n); lstrcatA(c, q + 3); } else lstrcatA(c, t);
        memset(&si, 0, sizeof si); si.cb = sizeof si;
        RegCloseKey(k);
        if (!CreateProcessA(NULL, c, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) return 8;
        CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
        return 0;
    }
    RegCloseKey(k);
    return 0;
}
