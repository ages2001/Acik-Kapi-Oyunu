/*
 * apctest.c - RetroExtender probe: calls queued to another thread
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * APCTEST output-file
 *
 * QueueUserAPC to a thread that waits in each of the ways that let such calls
 * through (SleepEx, WaitForSingleObjectEx, WaitForMultipleObjectsEx,
 * MsgWaitForMultipleObjectsEx, SignalObjectAndWait) and in ways that do not:
 * what the wait answers, whether it came back at once, in which thread and in
 * which order the calls were made.  Calls queued to oneself, before the wait
 * and to a thread that has ended; a waitable timer and ReadFileEx with their
 * routines.  With APCTEST_SHIM in the environment the functions are REXSHIM's
 * (and with REX_TEST_NOAPC=1 as well those of a system without such calls).
 */
#define _WIN32_WINNT 0x0500
#include <windows.h>
#include <stdio.h>

typedef DWORD (WINAPI *P_QU)(void (WINAPI *)(ULONG_PTR), HANDLE, ULONG_PTR);
typedef DWORD (WINAPI *P_MW)(DWORD, const HANDLE *, DWORD, DWORD, DWORD);
typedef DWORD (WINAPI *P_SW)(HANDLE, HANDLE, DWORD, BOOL);
typedef HANDLE (WINAPI *P_CT)(LPSECURITY_ATTRIBUTES, BOOL, LPCSTR);
typedef BOOL (WINAPI *P_ST)(HANDLE, const LARGE_INTEGER *, LONG, void (WINAPI *)(LPVOID, DWORD, DWORD), LPVOID, BOOL);
typedef DWORD (WINAPI *P_SL)(DWORD, BOOL);
typedef DWORD (WINAPI *P_W1)(HANDLE, DWORD, BOOL);
typedef DWORD (WINAPI *P_WN)(DWORD, const HANDLE *, BOOL, DWORD, BOOL);
static P_SL p_sleep; static P_W1 p_wait; static P_WN p_waitn;
static FILE *out; static P_QU qu; static P_MW mw; static P_SW sw; static HANDLE ev, ev2, ready, go; static volatile LONG order[16], count; static DWORD ran_in;
static volatile int kind; static volatile DWORD answer, took, waiter;

static void WINAPI call(ULONG_PTR d) { ran_in = GetCurrentThreadId(); order[InterlockedIncrement((LONG *)&count) - 1] = (LONG)d; }
static void WINAPI timer(LPVOID a, DWORD lo, DWORD hi) { (void)hi; ran_in = GetCurrentThreadId(); order[InterlockedIncrement((LONG *)&count) - 1] = (LONG)(ULONG_PTR)a + (lo != 0); }
static VOID WINAPI rdone(DWORD e, DWORD n, LPOVERLAPPED o) { (void)o; ran_in = GetCurrentThreadId(); order[InterlockedIncrement((LONG *)&count) - 1] = (LONG)(e * 1000 + n); }

static DWORD WINAPI thread(LPVOID p)
{
    HANDLE h[2]; DWORD t; MSG m; (void)p;
    PeekMessageA(&m, NULL, 0, 0, PM_NOREMOVE); waiter = GetCurrentThreadId();
    for (;;) {
        WaitForSingleObject(go, INFINITE);
        if (kind < 0) return 7;
        h[0] = ev; h[1] = ev2; t = GetTickCount(); if (kind != 6) SetEvent(ready);          /* (6 does it itself) */
        switch (kind) {
        case 0: answer = p_sleep(4000, TRUE); break;
        case 1: answer = p_wait(ev, 4000, TRUE); break;
        case 2: answer = p_waitn(2, h, FALSE, 4000, TRUE); break;
        case 3: answer = p_waitn(2, h, TRUE, 4000, TRUE); break;
        case 4: answer = mw(2, h, 4000, QS_ALLINPUT, 2 /* MWMO_ALERTABLE */); break;
        case 5: answer = mw(0, NULL, 4000, 0x4FF, 6 /* and MWMO_INPUTAVAILABLE */); break;
        case 6: answer = sw(ready, ev, 4000, TRUE); break;
        case 7: answer = p_sleep(700, FALSE); break;
        case 8: answer = WaitForSingleObject(ev, 700); break;
        case 9: answer = mw(1, h, 700, QS_ALLINPUT, 0); break;
        }
        took = GetTickCount() - t; SetEvent(ready);
    }
}
static const char *const names[] = { "SleepEx", "WaitForSingleObjectEx", "WaitForMultipleObjectsEx any", "WaitForMultipleObjectsEx all", "MsgWaitForMultipleObjectsEx", "MsgWait.. no handle, 4FF",
                                     "SignalObjectAndWait", "SleepEx, not alertable", "WaitForSingleObject", "MsgWait.., not alertable" };
static void say(const char *w, DWORD a, const char *how, DWORD tid)
{
    int i;
    fprintf(out, "%-30s answers %lx %s, calls", w, a, how);
    for (i = 0; i < count; i++) fprintf(out, " %ld", order[i]);
    fprintf(out, "%s\n", !count ? " none" : ran_in == tid ? " in that thread" : " IN ANOTHER THREAD");
}
int main(int argc, char **argv)
{
    HMODULE k = GetModuleHandleA("KERNEL32.DLL"), u = GetModuleHandleA("USER32.DLL"); HANDLE th, f; DWORD id, r, e; int i; char tmp[MAX_PATH], b[64]; static OVERLAPPED ov; P_CT ct; P_ST st; LARGE_INTEGER due;
    out = argc > 1 ? fopen(argv[1], "w") : stdout;
    if (!out) return 1;
    if (GetEnvironmentVariableA("APCTEST_SHIM", b, sizeof b) > 0) k = u = LoadLibraryA("REXSHIM.DLL");
    qu = (P_QU)GetProcAddress(k, "QueueUserAPC"); mw = (P_MW)GetProcAddress(u, "MsgWaitForMultipleObjectsEx"); sw = (P_SW)GetProcAddress(k, "SignalObjectAndWait");
    p_sleep = (P_SL)GetProcAddress(k, "SleepEx"); p_wait = (P_W1)GetProcAddress(k, "WaitForSingleObjectEx"); p_waitn = (P_WN)GetProcAddress(k, "WaitForMultipleObjectsEx");
    fprintf(out, "QueueUserAPC %s, MsgWaitForMultipleObjectsEx %s, SignalObjectAndWait %s\n", qu ? "there" : "NOT THERE", mw ? "there" : "NOT THERE", sw ? "there" : "NOT THERE");
    if (!qu) { if (argc > 1) fclose(out); return 1; }
    ev = CreateEventA(NULL, FALSE, FALSE, NULL); ev2 = CreateEventA(NULL, FALSE, FALSE, NULL); ready = CreateEventA(NULL, FALSE, FALSE, NULL); go = CreateEventA(NULL, FALSE, FALSE, NULL);
    th = CreateThread(NULL, 0, thread, NULL, 0, &id);
    for (i = 0; i < 10; i++) {
        if ((i == 4 || i == 5 || i == 9) && !mw) continue;
        if (i == 6 && !sw) continue;
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);          /* (all three are queued before the other one runs) */
        kind = i; count = 0; SetEvent(go); WaitForSingleObject(ready, INFINITE); Sleep(300);
        for (e = 1; e <= 3; e++) if (!qu(call, th, e)) fprintf(out, "%s: NOT QUEUED (%lu)\n", names[i], GetLastError());
        WaitForSingleObject(ready, 6000);
        say(names[i], answer, i < 7 ? (took < 2500 ? "at once" : "LATE") : took < 600 ? "EARLY" : "in time", waiter);
    }
    /* what was queued during the waits that let nothing through is made in the next one that does */
    kind = 0; count = 0; SetEvent(go); WaitForSingleObject(ready, INFINITE); WaitForSingleObject(ready, 6000); say("and then in SleepEx", answer, took < 2500 ? "at once" : "LATE", waiter);
    kind = 1; count = 0; SetEvent(ev); SetEvent(go); WaitForSingleObject(ready, INFINITE); WaitForSingleObject(ready, 6000); say("an object, no call", answer, took < 2500 ? "at once" : "LATE", waiter);
    kind = -1; SetEvent(go); WaitForSingleObject(th, INFINITE); SetLastError(0); r = qu(call, th, 9); e = GetLastError(); fprintf(out, "to a thread that has ended: %lu (%lu)\n", r, r ? 0 : e); CloseHandle(th);
    count = 0; for (r = 1; r <= 2; r++) qu(call, GetCurrentThread(), r); r = p_sleep(0, TRUE); say("to oneself, SleepEx(0)", r, "", GetCurrentThreadId());
    count = 0; r = p_sleep(0, TRUE); say("nothing left", r, "", GetCurrentThreadId());
    ct = (P_CT)GetProcAddress(k, "CreateWaitableTimerA"); st = (P_ST)GetProcAddress(k, "SetWaitableTimer");
    if (ct && st && (f = ct(NULL, FALSE, NULL)) != NULL) {
        due.QuadPart = -3000000; count = 0; SetLastError(0); r = st(f, &due, 0, timer, (LPVOID)40, FALSE); e = GetLastError();
        if (!r) fprintf(out, "SetWaitableTimer with a routine: NO (%lu)\n", e); else { r = p_sleep(4000, TRUE); say("a timer's routine", r, "", GetCurrentThreadId()); }
        CloseHandle(f);
    }
    GetTempPathA(MAX_PATH, tmp); lstrcatA(tmp, "APCTEST.TMP"); f = CreateFileA(tmp, GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_FLAG_OVERLAPPED | FILE_FLAG_DELETE_ON_CLOSE, NULL);
    if (f != INVALID_HANDLE_VALUE) {
        ov.hEvent = CreateEventA(NULL, TRUE, FALSE, NULL); r = 0; if (!WriteFile(f, "0123456789", 10, &r, &ov)) GetOverlappedResult(f, &ov, &r, TRUE);
        ov.hEvent = NULL; ov.Offset = 0; count = 0; r = ReadFileEx(f, b, 10, &ov, rdone);
        if (!r) fprintf(out, "ReadFileEx: NO (%lu)\n", GetLastError()); else { r = p_sleep(4000, TRUE); say("ReadFileEx's routine", r, "", GetCurrentThreadId()); }
        CloseHandle(f);
    }
    if (argc > 1) fclose(out);
    return 0;
}
