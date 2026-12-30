/* job64.c: a job with at most one process, a job that ends with its handle: asked for, then tried    by the Retro Driver Consortium (initial development: ages2001), GPL-2.0 */
#include <windows.h>
#include <shellapi.h>
#include <stdio.h>
#include <string.h>
static int bad; static void t(const char *s, int ok) { printf("%s: %s", s, ok ? "right\n" : "WRONG"); if (!ok) printf(" (error %lu)\n", GetLastError()), bad++; }
static int go(const char *arg, DWORD fl, PROCESS_INFORMATION *pi) { char me[MAX_PATH], c[MAX_PATH + 20]; STARTUPINFOA si = { sizeof si }; GetModuleFileNameA(0, me, MAX_PATH); sprintf(c, "\"%s\" %s", me, arg); return CreateProcessA(me, c, 0, 0, 0, fl, 0, 0, &si, pi); }
int main(int n, char **a)
{
    PROCESS_INFORMATION pi, p2; DWORD x = 0; HANDLE j; JOBOBJECT_EXTENDED_LIMIT_INFORMATION l; int ok;
    if (n > 1 && a[1][0] == 'c') { ok = go("e", 0, &p2); { char me[MAX_PATH]; GetModuleFileNameA(0, me, MAX_PATH); if ((UINT_PTR)ShellExecuteA(0, "open", me, "e", 0, SW_HIDE) > 32 || (ok ? 0 : WinExec(me, SW_HIDE) > 31)) ok |= 2; } return ok ? 2 : 7; }       /* a child of its own: must not come */
    if (n > 1 && a[1][0] == 's') { Sleep(60000); return 3; }
    if (n > 1 && a[1][0] == 'm') { HANDLE f; memset(&l, 0, sizeof l); l.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE; j = CreateJobObjectA(0, 0); SetInformationJobObject(j, JobObjectExtendedLimitInformation, &l, sizeof l); go("s", CREATE_SUSPENDED, &pi); AssignProcessToJobObject(j, pi.hProcess); ResumeThread(pi.hThread);
        f = CreateFileA("JOB64.PID", GENERIC_WRITE, 7, 0, CREATE_ALWAYS, 0, 0); WriteFile(f, &pi.dwProcessId, 4, &x, 0); CloseHandle(f); SetEvent(OpenEventA(EVENT_MODIFY_STATE, 0, "job64.m")); Sleep(60000); return 0; }
    if (n > 1) return 0;
    t("without a job a child has a child", go("c", 0, &pi) && !WaitForSingleObject(pi.hProcess, 60000) && GetExitCodeProcess(pi.hProcess, &x) && x == 2);
    memset(&l, 0, sizeof l); l.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_ACTIVE_PROCESS; l.BasicLimitInformation.ActiveProcessLimit = 1;
    j = CreateJobObjectA(0, 0); ok = j && SetInformationJobObject(j, JobObjectExtendedLimitInformation, &l, sizeof l); t("a job for one process", ok);
    t("a program put into it", go("c", CREATE_SUSPENDED, &pi) && AssignProcessToJobObject(j, pi.hProcess)); ResumeThread(pi.hThread);
    t("it starts no other", !WaitForSingleObject(pi.hProcess, 60000) && GetExitCodeProcess(pi.hProcess, &x) && x == 7);
    memset(&l, 0, sizeof l); l.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    j = CreateJobObjectA(0, 0); ok = j && SetInformationJobObject(j, JobObjectExtendedLimitInformation, &l, sizeof l);
    if (!ok && GetLastError() == ERROR_NOT_SUPPORTED) printf("a job that ends with its handle: refused\n");
    else { t("a job that ends with its handle", ok); t("a program in it", go("s", CREATE_SUSPENDED, &pi) && AssignProcessToJobObject(j, pi.hProcess)); ResumeThread(pi.hThread); t("it runs", WaitForSingleObject(pi.hProcess, 3000) == WAIT_TIMEOUT); { HANDLE d; t("a duplicate", DuplicateHandle(GetCurrentProcess(), j, GetCurrentProcess(), &d, 0, 0, DUPLICATE_SAME_ACCESS)); printf("(this process: %p)\n", GetCurrentProcess()); CloseHandle(j); printf("one of two handles closed: %s\n", WaitForSingleObject(pi.hProcess, 3000) == WAIT_TIMEOUT ? "it lives" : "it ended (too early)"); CloseHandle(d); } t("the last handle closed: it ends", !WaitForSingleObject(pi.hProcess, 15000));
        { HANDLE e = CreateEventA(0, 1, 0, "job64.m"), q, f; DWORD id = 0, k; go("m", 0, &pi); if (WaitForSingleObject(e, 60000)) t("a program with such a job", 0); else { f = CreateFileA("JOB64.PID", GENERIC_READ, 7, 0, OPEN_EXISTING, 0, 0); ReadFile(f, &id, 4, &k, 0); CloseHandle(f); q = OpenProcess(SYNCHRONIZE, 0, id); t("its process runs", q && WaitForSingleObject(q, 500) == WAIT_TIMEOUT); TerminateProcess(pi.hProcess, 0); t("the program ended by force: its process ends", q && !WaitForSingleObject(q, 15000)); } DeleteFileA("JOB64.PID"); } }
    printf("%d wrong\n", bad); return bad;
}
