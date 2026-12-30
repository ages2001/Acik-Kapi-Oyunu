/*
 * job32.c - does a job of a 32-bit program hold what was granted?  And two answers of a token.
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   JOB32 OUT.TXT        each line: what was asked, what came; "WRONG" where a yes does not hold
 *   i686-w64-mingw32-gcc -Os -s -o JOB32.EXE job32.c -ladvapi32
 */
#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static FILE *o; static int bad; static char me[MAX_PATH];
static HANDLE (WINAPI *mk)(LPSECURITY_ATTRIBUTES, LPCSTR); static BOOL (WINAPI *set)(HANDLE, int, void *, DWORD), (WINAPI *get)(HANDLE, int, void *, DWORD, DWORD *), (WINAPI *put)(HANDLE, HANDLE);
static void say(const char *w, int ok) { fprintf(o, "%-66s %s\n", w, ok ? "ok" : "WRONG"); fflush(o); bad += !ok; }
static void info(const char *w, int yes, DWORD e) { fprintf(o, "%-66s %s", w, yes ? "granted\n" : "refused"); if (!yes) fprintf(o, ", error %lu\n", e); fflush(o); }
static HANDLE start(const char *arg, DWORD f, HANDLE *th, DWORD *id) { STARTUPINFOA s; PROCESS_INFORMATION p; char c[600]; memset(&s, 0, sizeof s); s.cb = sizeof s; sprintf(c, "\"%s\" %s", me, arg); if (!CreateProcessA(NULL, c, NULL, NULL, FALSE, f, NULL, NULL, &s, &p)) return NULL; if (th) *th = p.hThread; else CloseHandle(p.hThread); if (id) *id = p.dwProcessId; return p.hProcess; }
static BOOL lim(HANDLE j, DWORD f, DWORD n) { JOBOBJECT_EXTENDED_LIMIT_INFORMATION x; memset(&x, 0, sizeof x); x.BasicLimitInformation.LimitFlags = f; x.BasicLimitInformation.ActiveProcessLimit = n; return set(j, 9, &x, sizeof x); }
static DWORD flags(HANDLE j) { JOBOBJECT_EXTENDED_LIMIT_INFORMATION x; memset(&x, 0, sizeof x); return get(j, 9, &x, sizeof x, NULL) ? x.BasicLimitInformation.LimitFlags : 0xFFFFFFFF; }
static int lives(HANDLE p, DWORD ms) { return WaitForSingleObject(p, ms) == WAIT_TIMEOUT; }
static DWORD code(HANDLE p) { DWORD x = 99; if (WaitForSingleObject(p, 60000)) { TerminateProcess(p, 98); return 98; } GetExitCodeProcess(p, &x); return x; }
int main(int n, char **v)
{
    HANDLE j, d, p, q, t, th; DWORD e, k, id = 0; BOOL ok; HMODULE m = GetModuleHandleA("KERNEL32.DLL"); static BYTE b[8192], c[4096]; DWORD i;
    GetModuleFileNameA(NULL, me, sizeof me); mk = (void *)GetProcAddress(m, "CreateJobObjectA"); set = (void *)GetProcAddress(m, "SetInformationJobObject"); get = (void *)GetProcAddress(m, "QueryInformationJobObject"); put = (void *)GetProcAddress(m, "AssignProcessToJobObject");
    if (n > 1 && !strcmp(v[1], "/w")) { Sleep(120000); return 0; }
    if (n > 1 && !strcmp(v[1], "/n")) return 0;
    if (n > 1 && !strcmp(v[1], "/c")) { if (n > 2) { d = OpenEventA(SYNCHRONIZE, FALSE, v[2]); if (!d) return 97; WaitForSingleObject(d, 60000); } p = start("/n", 0, NULL, NULL); return p ? 1 : 2; }     /* 1: it could start another */
    if (n > 1 && !strcmp(v[1], "/b")) { if (!OpenClipboard(NULL)) return 3; EmptyClipboard(); d = GlobalAlloc(GMEM_MOVEABLE, 4); lstrcpyA(GlobalLock(d), "abc"); GlobalUnlock(d); p = SetClipboardData(CF_TEXT, d); CloseClipboard(); return p ? 1 : 2; }
    if (n > 2 && !strcmp(v[1], "/m")) { char s[20]; j = mk(NULL, NULL); if (!lim(j, 0x2000, 0)) return 5; p = start("/w", CREATE_SUSPENDED, &th, &id); if (!put(j, p)) return 6; ResumeThread(th); d = OpenEventA(EVENT_MODIFY_STATE, FALSE, v[2]); q = CreateFileA("JOB32.PID", GENERIC_WRITE, 7, NULL, CREATE_ALWAYS, 0, NULL); sprintf(s, "%lu", id); WriteFile(q, s, lstrlenA(s) + 1, &k, NULL); CloseHandle(q); SetEvent(d); Sleep(120000); return 0; }
    if (n < 2 || !(o = fopen(v[1], "w"))) return 2;
    fprintf(o, "system: %lu.%lu\n", (DWORD)LOBYTE(LOWORD(GetVersion())), (DWORD)HIBYTE(LOWORD(GetVersion())));
    if (!mk || !set || !get || !put) { fprintf(o, "no jobs\n"); fclose(o); return 1; }
    j = mk(NULL, NULL); ok = lim(j, 0x2000, 0); e = GetLastError(); info("a job that ends with its last handle", ok, e);
    if (ok) {
        say("  it says so when asked", (flags(j) & 0x2000) != 0);
        p = start("/w", CREATE_SUSPENDED, &th, NULL); say("  a process put into it", put(j, p)); ResumeThread(th);
        DuplicateHandle(GetCurrentProcess(), j, GetCurrentProcess(), &d, 0, FALSE, DUPLICATE_SAME_ACCESS);
        CloseHandle(j); say("  one of two handles closed: the process lives", lives(p, 3000)); CloseHandle(d); say("  the last closed: it ends", !lives(p, 5000)); TerminateProcess(p, 0);
        {   /* the number of a closed handle comes again for a second job, while a duplicate keeps the first */
            HANDLE j2, d2, p2; int k2; j = mk(NULL, NULL); lim(j, 0x2000, 0); p = start("/w", 0, NULL, NULL); put(j, p); DuplicateHandle(GetCurrentProcess(), j, GetCurrentProcess(), &d2, 0, FALSE, DUPLICATE_SAME_ACCESS); CloseHandle(j); j2 = mk(NULL, NULL); fprintf(o, "  (a second job: %s number)\n", j2 == j ? "the same" : "another");
            say("  it is not taken for the first", !(flags(j2) & 0x2000)); lim(j2, 0x2000, 0); p2 = start("/w", 0, NULL, NULL); put(j2, p2); CloseHandle(j2); say("  closed: its process ends", !lives(p2, 5000)); k2 = lives(p, 0); say("  that of the first lives", k2); CloseHandle(d2); say("  until that is closed too", !lives(p, 5000)); TerminateProcess(p, 0); TerminateProcess(p2, 0);
        }
        j = mk(NULL, NULL); lim(j, 0x2000, 0); say("  asked for no longer", lim(j, 0, 0) && !(flags(j) & 0x2000)); p = start("/w", 0, NULL, NULL); put(j, p); CloseHandle(j); say("  then the process outlives the job's handle", lives(p, 3000)); TerminateProcess(p, 0);
        d = CreateEventA(NULL, TRUE, FALSE, "job32.m"); q = start("/m job32.m", 0, NULL, NULL); if (WaitForSingleObject(d, 60000)) say("  a program with such a job", 0);
        else { FILE *f = fopen("JOB32.PID", "r"); id = 0; if (f) { if (fgets((char *)b, 20, f)) id = strtoul((char *)b, NULL, 10); fclose(f); } p = OpenProcess(SYNCHRONIZE | PROCESS_TERMINATE, FALSE, id); say("  (its process found)", p != NULL && lives(p, 0)); TerminateProcess(q, 0); say("  the program ended by force: its process ends too", p && !lives(p, 5000)); if (p) TerminateProcess(p, 0); }
        DeleteFileA("JOB32.PID");
    }
    j = mk(NULL, NULL); ok = lim(j, 8, 1); e = GetLastError(); info("a job for one process", ok, e);
    if (ok) { p = start("/c", CREATE_SUSPENDED, &th, NULL); say("  a process put into it", put(j, p)); ResumeThread(th); k = code(p); fprintf(o, "  (exit code %lu)\n", k); say("  it starts no other", k == 2); }
    j = mk(NULL, NULL); d = CreateEventA(NULL, TRUE, FALSE, "job32.g"); p = start("/c job32.g", CREATE_SUSPENDED, &th, NULL); put(j, p); ResumeThread(th); ok = lim(j, 8, 1); info("the same asked for when it runs", ok, GetLastError()); Sleep(2000); SetEvent(d); k = code(p); fprintf(o, "  (exit code %lu)\n", k); if (ok) say("  it starts no other", k == 2);
    j = mk(NULL, NULL); info("no error box, may start outside (0C00h, 1C00h)", lim(j, 0xC00, 0) && lim(j, 0x1C00, 0), GetLastError()); info("memory of a process (100h)", lim(j, 0x100, 0), GetLastError()); info("two processes at most", lim(j, 8, 2), GetLastError());
    j = mk(NULL, NULL); k = 4 /* writing the clipboard */; ok = set(j, 4, &k, 4); info("limits of the user interface: clipboard", ok, GetLastError()); if (ok) { p = start("/b", CREATE_SUSPENDED, &th, NULL); put(j, p); ResumeThread(th); k = code(p); fprintf(o, "  (exit code %lu)\n", k); say("  it cannot write there", k != 1); }
    if (OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &t)) {
        TOKEN_PRIVILEGES a; TOKEN_GROUPS *g = (TOKEN_GROUPS *)c, *a2 = (TOKEN_GROUPS *)b; TOKEN_PRIVILEGES *l = (TOKEN_PRIVILEGES *)b; int there = 0;
        ok = GetTokenInformation(t, (TOKEN_INFORMATION_CLASS)28, c, sizeof c, &k); info("the logon session's SID, class 28", ok, GetLastError());
        if (ok && GetTokenInformation(t, TokenGroups, b, sizeof b, &k)) { for (i = 0; i < a2->GroupCount; i++) if ((a2->Groups[i].Attributes & 0xC0000000) == 0xC0000000 && EqualSid(a2->Groups[i].Sid, g->Groups[0].Sid)) there = 1; say("  it is the one among the groups", there && g->GroupCount == 1); }
        a.PrivilegeCount = 1; a.Privileges[0].Attributes = 4; LookupPrivilegeValueA(NULL, "SeShutdownPrivilege", &a.Privileges[0].Luid); ok = AdjustTokenPrivileges(t, FALSE, &a, 0, NULL, NULL); e = GetLastError(); info("a privilege taken away for good", ok && !e, e);
        if (ok && !e) { for (there = 0, i = 0, GetTokenInformation(t, TokenPrivileges, b, sizeof b, &k); i < l->PrivilegeCount; i++) if (!memcmp(&l->Privileges[i].Luid, &a.Privileges[0].Luid, 8)) there = 1; say("  it is not in the list", !there); a.Privileges[0].Attributes = 2; SetLastError(0); AdjustTokenPrivileges(t, FALSE, &a, 0, NULL, NULL); say("  it cannot be switched on again", GetLastError() == ERROR_NOT_ALL_ASSIGNED); }
        LookupPrivilegeValueA(NULL, "SeDebugPrivilege", &a.Privileges[0].Luid); a.Privileges[0].Attributes = 2; SetLastError(0); AdjustTokenPrivileges(t, FALSE, &a, 0, NULL, NULL); info("another privilege (SeDebug) still switches on", !GetLastError(), GetLastError());
    }
    fprintf(o, "%d wrong\n", bad); fclose(o); return bad;
}
