/*
 * altest.c - RetroExtender guest probe: programs started with an attribute list (batch 62)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *     ALTEST.EXE OUT [REXSHIM.DLL]
 *     ALTEST.EXE child <what> <handles, hexadecimal>     (started by the first form)
 *
 * What a child has is told by the objects themselves: it sets the events it can
 * reach, it writes into the pipes; a handle of the same value may be another one.
 */
#include "rxt.h"
#include <stdlib.h>
#define F(ret, name, args) typedef ret (WINAPI *P##name) args; static P##name p##name
#define G(name) p##name = (P##name)t_fn(#name)
#define ERR() SetLastError(0xDEADBEEF)
#define LE() GetLastError()
F(BOOL, InitializeProcThreadAttributeList, (void *, DWORD, DWORD, SIZE_T *)); F(BOOL, UpdateProcThreadAttribute, (void *, DWORD, DWORD_PTR, PVOID, SIZE_T, PVOID, SIZE_T *)); F(void, DeleteProcThreadAttributeList, (void *));
F(BOOL, CreateProcessAsUserW, (HANDLE, LPCWSTR, LPWSTR, LPSECURITY_ATTRIBUTES, LPSECURITY_ATTRIBUTES, BOOL, DWORD, LPVOID, LPCWSTR, LPSTARTUPINFOW, LPPROCESS_INFORMATION));
F(HANDLE, CreateJobObjectA, (LPSECURITY_ATTRIBUTES, LPCSTR)); F(BOOL, IsProcessInJob, (HANDLE, HANDLE, PBOOL)); F(BOOL, TerminateJobObject, (HANDLE, UINT)); F(DWORD, GetProcessId, (HANDLE));
#define PARENT_ 0x20000UL
#define LIST_   0x20002UL
#define JOBS_   0x2000DUL
#define GROUP_  0x30003UL
#define IDEAL_  0x30005UL
static char g_me[MAX_PATH];
typedef struct { STARTUPINFOW si; void *list; } SIX;
static BYTE g_list[512]; static SIX g_x; static PROCESS_INFORMATION g_pi;
static void fresh(int n) { SIZE_T z = sizeof g_list; memset(&g_x, 0, sizeof g_x); g_x.si.cb = sizeof g_x; g_x.list = g_list; pInitializeProcThreadAttributeList(g_list, n, 0, &z); }
static BOOL go(const char *what, BOOL inh, DWORD fl)
{
    char c[600]; WCHAR w[600], a[MAX_PATH]; BOOL ok;
    wsprintfA(c, "\"%s\" child %s", g_me, what); MultiByteToWideChar(CP_ACP, 0, c, -1, w, 600); MultiByteToWideChar(CP_ACP, 0, g_me, -1, a, MAX_PATH); memset(&g_pi, 0, sizeof g_pi);
    ERR(); ok = pCreateProcessAsUserW(NULL, a, w, NULL, NULL, inh, fl | 0x80000UL, NULL, NULL, &g_x.si, &g_pi);
    return ok;
}
static DWORD ended(void) { DWORD c = 999, e = LE(); if (!g_pi.hProcess) return 998; WaitForSingleObject(g_pi.hProcess, 60000); GetExitCodeProcess(g_pi.hProcess, &c); CloseHandle(g_pi.hThread); CloseHandle(g_pi.hProcess); SetLastError(e); return c; }
/* set <ev>...: set these events; write <pipe>...: one byte each; wait <ev> <ev>...: set the first, wait for the second, at most 60 s */
static int child(int n, char **a)
{
    int i, r = 0; DWORD w;
    for (i = 1; i < n; i++) {
        HANDLE h = (HANDLE)strtoul(a[i], NULL, 16);
        if (a[0][0] == 's') r |= SetEvent(h) ? 1 << (i - 1) : 0;
        else if (a[0][0] == 'w') r |= WriteFile(h, "x", 1, &w, NULL) ? 1 << (i - 1) : 0;
        else if (i == 1) SetEvent(h); else WaitForSingleObject(h, 60000);
    }
    return r;
}
static void t_list(void)
{
    SIZE_T n = 0; BOOL r; HANDLE h[3]; DWORD *d = (DWORD *)g_list;
    ERR(); r = pInitializeProcThreadAttributeList(NULL, 2, 0, &n); OK3(!r && LE() == ERROR_INSUFFICIENT_BUFFER, "the size: %d, %lu", r, LE()); OK2(n == 44, "of two: %lu", (DWORD)n);
    ERR(); r = pInitializeProcThreadAttributeList(g_list, 2, 0, &n); OK3(r, "a list of two: %d, %lu", r, LE()); OK4(!d[0] && d[1] == 2 && !d[2], "its head: %lx %lx %lx", d[0], d[1], d[2]);
    h[0] = h[1] = h[2] = NULL;
    ERR(); r = pUpdateProcThreadAttribute(g_list, 0, 0xCAFE, h, 4, NULL, NULL); OK3(!r && LE() == ERROR_NOT_SUPPORTED, "no such attribute: %d, %lu", r, LE()); ERR(); r = pUpdateProcThreadAttribute(g_list, 0, PARENT_, h, 2, NULL, NULL); OK3(!r && LE() == ERROR_BAD_LENGTH, "a wrong size: %d, %lu", r, LE()); ERR(); r = pUpdateProcThreadAttribute(g_list, 0, LIST_, h, 7, NULL, NULL); OK3(!r && LE() == ERROR_BAD_LENGTH, "of the list: %d, %lu", r, LE());
    r = pUpdateProcThreadAttribute(g_list, 0, LIST_, h, 12, NULL, NULL); OK3(r, "three handles: %d, %lu", r, LE()); ERR(); r = pUpdateProcThreadAttribute(g_list, 0, LIST_, h, 12, NULL, NULL); OK3(!r && LE() == 698, "twice: %d, %lu", r, LE()); r = pUpdateProcThreadAttribute(g_list, 0, PARENT_, h, 4, NULL, NULL); OK3(r, "a second one: %d, %lu", r, LE()); ERR(); r = pUpdateProcThreadAttribute(g_list, 0, JOBS_, h, 4, NULL, NULL); OK3(!r && LE() == ERROR_GEN_FAILURE, "a third one: %d, %lu", r, LE());
    pDeleteProcThreadAttributeList(g_list);
}
int main(int argc, char **argv)
{
    SECURITY_ATTRIBUTES sa; HANDLE a, b, c, d, rd, wr, rd2, wr2, job, go1, l[4], hold, holdt; char s[120], x[4]; DWORD r, n, t; BOOL in; struct { DWORD_PTR m; WORD g, z[3]; } ga; BYTE ip[4];
    if (argc > 2 && !strcmp(argv[1], "child")) return child(argc - 2, argv + 2);
    if (t_begin(argc, argv)) return 2;
    G(InitializeProcThreadAttributeList); G(UpdateProcThreadAttribute); G(DeleteProcThreadAttributeList); G(CreateProcessAsUserW); G(CreateJobObjectA); G(IsProcessInJob); G(TerminateJobObject); G(GetProcessId);
    if (t_missing) return t_end("ALTEST");
    GetModuleFileNameA(NULL, g_me, MAX_PATH); t_list();
    sa.nLength = sizeof sa; sa.lpSecurityDescriptor = NULL; sa.bInheritHandle = TRUE;
    a = CreateEventA(&sa, TRUE, FALSE, NULL); b = CreateEventA(&sa, TRUE, FALSE, NULL); c = CreateEventA(NULL, TRUE, FALSE, NULL); d = CreateEventA(&sa, TRUE, FALSE, NULL); go1 = CreateEventA(&sa, TRUE, FALSE, NULL);
    CreatePipe(&rd, &wr, &sa, 0); CreatePipe(&rd2, &wr2, &sa, 0);
    /* all of them, as without a list */
    fresh(1); wsprintfA(s, "set %x %x %x", a, b, c); t = GetTickCount(); in = go(s, TRUE, 0); r = ended(); t_say("one child: %lu ms", GetTickCount() - t); OK3(in && !WaitForSingleObject(a, 0) && !WaitForSingleObject(b, 0), "an empty list, both events: %d, %lu", in, r); OK2(WaitForSingleObject(c, 0) == WAIT_TIMEOUT, "not the one that is not inheritable: %lu", r); ResetEvent(a); ResetEvent(b);
    /* one of the two */
    fresh(1); l[0] = a; pUpdateProcThreadAttribute(g_list, 0, LIST_, l, 4, NULL, NULL); t = GetTickCount(); in = go(s, TRUE, 0); r = ended(); t_say("one child with a list: %lu ms", GetTickCount() - t); OK3(in && !WaitForSingleObject(a, 0), "the first is on the list: %d, %lu", in, r); OK2(WaitForSingleObject(b, 0) == WAIT_TIMEOUT, "the second one is not: %lu", r); ResetEvent(a);
    OK2(SetEvent(b), "this process still has it: %lu", LE()); ResetEvent(b);
    in = go(s, FALSE, 0); r = ended(); OK3(in && WaitForSingleObject(a, 0) == WAIT_TIMEOUT, "none without bInheritHandles: %d, %lu", in, r);
    /* pipes: the end comes although another child runs */
    fresh(1); l[0] = d; l[1] = go1; pUpdateProcThreadAttribute(g_list, 0, LIST_, l, 8, NULL, NULL); wsprintfA(s, "hold %x %x", d, go1); in = go(s, TRUE, 0); hold = g_pi.hProcess; holdt = g_pi.hThread; OK3(in && WaitForSingleObject(d, 30000) == 0, "a child that stays: %d, %lu", in, LE());
    fresh(1); l[0] = wr; pUpdateProcThreadAttribute(g_list, 0, LIST_, l, 4, NULL, NULL); wsprintfA(s, "write %x %x", wr, wr2); in = go(s, TRUE, 0); r = ended(); OK3(in && (r & 1), "one that writes: %d, %lu", in, r); CloseHandle(wr); CloseHandle(wr2); x[0] = 0; in = ReadFile(rd, x, 1, &n, NULL); OK4(in && n == 1 && x[0] == 'x', "its byte: %d, %lu, %x", in, n, x[0]);
    if (WaitForSingleObject(hold, 0) == WAIT_TIMEOUT) { t = GetTickCount(); ERR(); in = ReadFile(rd, x, 1, &n, NULL); r = LE(); t = GetTickCount() - t; OK4(!in && r == ERROR_BROKEN_PIPE && t < 5000, "the end of it while the other child runs: %d, %lu, after %lu ms", in, r, t); in = ReadFile(rd2, x, 1, &n, NULL); r = LE(); OK3(!in && r == ERROR_BROKEN_PIPE, "nothing came out of the other: %d, %lu", in, r); }
    else OK1(0, "the child that stays is gone");
    /* another parent: its handles, not ours */
    fresh(2); pUpdateProcThreadAttribute(g_list, 0, PARENT_, &hold, 4, NULL, NULL); ResetEvent(d); wsprintfA(s, "set %x %x", d, a); in = go(s, TRUE, 0); r = ended(); OK4(in && WaitForSingleObject(d, 0) == 0, "a child of that child has its event: %d, %lu, %lu", in, LE(), r); OK2(WaitForSingleObject(a, 0) == WAIT_TIMEOUT, "and none of ours: %lu", r);
    fresh(1); l[3] = (HANDLE)0xDEADBEE4; pUpdateProcThreadAttribute(g_list, 0, PARENT_, &l[3], 4, NULL, NULL); in = go("set", TRUE, 0); OK3(!in && LE() == ERROR_INVALID_HANDLE, "no such parent: %d, %lu", in, LE());
    SetEvent(go1); WaitForSingleObject(hold, 30000); CloseHandle(hold); CloseHandle(holdt);
    /* a job, suspended as asked */
    job = pCreateJobObjectA(NULL, NULL); fresh(2); pUpdateProcThreadAttribute(g_list, 0, JOBS_, &job, 4, NULL, NULL); in = go("set", FALSE, CREATE_SUSPENDED); OK3(in, "a child in a job: %d, %lu", in, LE()); { BOOL y = FALSE; pIsProcessInJob(g_pi.hProcess, job, &y); OK2(y, "it is in it: %lu", LE()); } OK2(WaitForSingleObject(g_pi.hProcess, 300) == WAIT_TIMEOUT, "and suspended: %d", 0); r = ResumeThread(g_pi.hThread); OK2(r == 1, "once: %lu", r); r = ended(); OK2(!r, "it ends: %lu", r); CloseHandle(job);
    fresh(1); l[3] = c; pUpdateProcThreadAttribute(g_list, 0, JOBS_, &l[3], 4, NULL, NULL); in = go("set", FALSE, 0); OK3(!in && LE() == ERROR_INVALID_HANDLE, "an event is not a job: %d, %lu", in, LE());
    /* what cannot be */
    fresh(1); l[0] = c; pUpdateProcThreadAttribute(g_list, 0, LIST_, l, 4, NULL, NULL); in = go("set", TRUE, 0); OK3(!in && LE() == ERROR_INVALID_PARAMETER, "a handle that is not inheritable: %d, %lu", in, LE()); fresh(1); l[0] = (HANDLE)0xDEADBEE4; pUpdateProcThreadAttribute(g_list, 0, LIST_, l, 4, NULL, NULL); in = go("set", TRUE, 0); OK3(!in && LE() == ERROR_INVALID_PARAMETER, "none at all: %d, %lu", in, LE());
    /* the first thread's processor */
    memset(&ga, 0, sizeof ga); ga.m = 1; memset(ip, 0, sizeof ip); fresh(2); pUpdateProcThreadAttribute(g_list, 0, GROUP_, &ga, sizeof ga, NULL, NULL); in = pUpdateProcThreadAttribute(g_list, 0, IDEAL_, ip, 4, NULL, NULL); OK3(in, "a processor: %d, %lu", in, LE()); in = go("set", FALSE, 0); r = ended(); OK4(in && !r, "a child on it: %d, %lu, %lu", in, LE(), r); ga.g = 1; in = go("set", FALSE, 0); OK3(!in && LE() == ERROR_INVALID_PARAMETER, "of a second group: %d, %lu", in, LE());
    return t_end("ALTEST");
}
