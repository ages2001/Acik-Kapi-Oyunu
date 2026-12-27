/*
 * aptest.c - RetroExtender guest probe: calls queued for a thread, ports, copying with a report,
 *            Restart Manager, access checks, matrices, system classes (batches 215 - 218)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *     APTEST.EXE OUT [REXSHIM.DLL]
 */
#include "rxt.h"
#define F(ret, name, args) typedef ret (WINAPI *P##name) args; P##name name = (P##name)t_fn(#name)
#define ERR() SetLastError(0xDEADBEEF)
#define LE() GetLastError()

typedef void (WINAPI *APCFN)(ULONG_PTR);
static char g_seen[64]; static DWORD g_tid; static HANDLE g_ready, g_go;
static void note(char c) { int n = lstrlenA(g_seen); if (n < 62) { g_seen[n] = c; g_seen[n + 1] = 0; } }
static void WINAPI apc1(ULONG_PTR a) { note((char)a); g_tid = GetCurrentThreadId(); }
static void WINAPI tick(LPVOID a, DWORD lo, DWORD hi) { note(*(char *)a); if (!lo && !hi) note('0'); }
typedef DWORD (WINAPI *PQA)(APCFN, HANDLE, ULONG_PTR); typedef DWORD (WINAPI *PSL)(DWORD, BOOL); typedef DWORD (WINAPI *PWS)(HANDLE, DWORD, BOOL); typedef DWORD (WINAPI *PMW)(DWORD, const HANDLE *, DWORD, DWORD, DWORD);
static PWS g_ws; static DWORD g_res;
static DWORD WINAPI waiter(LPVOID p) { (void)p; SetEvent(g_ready); g_res = g_ws(g_go, 5000, TRUE); return 0; }

static void t_apc(void)
{
    PQA qa = (PQA)t_fn("QueueUserAPC"); PSL sl = (PSL)t_fn("SleepEx"); PMW mw = (PMW)t_fn("MsgWaitForMultipleObjectsEx"); DWORD r, id; HANDLE t, me; static char mark = 't'; LARGE_INTEGER due;
    F(HANDLE, CreateWaitableTimerW, (LPSECURITY_ATTRIBUTES, BOOL, LPCWSTR)); F(BOOL, SetWaitableTimer, (HANDLE, const LARGE_INTEGER *, LONG, PVOID, PVOID, BOOL)); F(DWORD, SignalObjectAndWait, (HANDLE, HANDLE, DWORD, BOOL)); F(BOOL, CloseHandle, (HANDLE));
    g_ws = (PWS)t_fn("WaitForSingleObjectEx");
    if (!qa || !sl || !mw || !g_ws || !CreateWaitableTimerW || !SetWaitableTimer || !SignalObjectAndWait || !CloseHandle) return;
    DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &me, 0, FALSE, DUPLICATE_SAME_ACCESS);
    g_seen[0] = 0; r = qa(apc1, me, 'a'); OK2(r, "queued: %lu", LE()); qa(apc1, me, 'b'); r = sl(1000, TRUE); OK3(r == WAIT_IO_COMPLETION && !strcmp(g_seen, "ab"), "two calls: %lx %s", r, g_seen);
    OK2(g_tid == GetCurrentThreadId(), "in another thread: %lu", g_tid);
    r = sl(20, TRUE); OK2(!r, "none left: %lx", r);
    g_seen[0] = 0; qa(apc1, GetCurrentThread(), 'c'); r = sl(20, FALSE); OK3(!r && !g_seen[0], "not alertable: %lx %s", r, g_seen); r = mw(0, NULL, 1000, 0, 2 /* MWMO_ALERTABLE */); OK3(r == WAIT_IO_COMPLETION && !strcmp(g_seen, "c"), "with messages: %lx %s", r, g_seen);
    g_ready = CreateEventA(NULL, FALSE, FALSE, NULL); g_go = CreateEventA(NULL, FALSE, FALSE, NULL);
    t = CreateThread(NULL, 0, waiter, NULL, 0, &id); WaitForSingleObject(g_ready, 5000); Sleep(100); g_seen[0] = 0; r = qa(apc1, t, 'd'); OK2(r, "for the other thread: %lu", LE());
    r = WaitForSingleObject(t, 6000); OK4(!r && g_res == WAIT_IO_COMPLETION && !strcmp(g_seen, "d") && g_tid == id, "the other thread: %lx %lx %s", r, g_res, g_seen); CloseHandle(t);
    t = CreateWaitableTimerW(NULL, FALSE, NULL); OK2(t != NULL, "timer: %lu", LE()); due.QuadPart = -1000000; g_seen[0] = 0; r = SetWaitableTimer(t, &due, 0, (PVOID)tick, &mark, FALSE); OK2(r, "timer set: %lu", LE());
    r = sl(3000, TRUE); OK3(r == WAIT_IO_COMPLETION && !strcmp(g_seen, "t"), "the timer's routine: %lx %s", r, g_seen); CloseHandle(t);
    ResetEvent(g_ready); r = SignalObjectAndWait(g_go, g_ready, 50, FALSE); OK2(r == WAIT_TIMEOUT, "signal and wait: %lx", r); OK1(!WaitForSingleObject(g_go, 0), "it was not signalled");
    ERR(); r = SignalObjectAndWait((HANDLE)0x1234, g_ready, 50, FALSE); OK3(r == WAIT_FAILED && LE() == ERROR_INVALID_HANDLE, "no object: %lx %lu", r, LE());
    CloseHandle(me);
}
static void t_port(void)
{
    F(HANDLE, CreateIoCompletionPort, (HANDLE, HANDLE, ULONG_PTR, DWORD)); F(BOOL, GetQueuedCompletionStatus, (HANDLE, LPDWORD, ULONG_PTR *, LPOVERLAPPED *, DWORD)); F(BOOL, PostQueuedCompletionStatus, (HANDLE, DWORD, ULONG_PTR, LPOVERLAPPED)); F(BOOL, WriteFile, (HANDLE, LPCVOID, DWORD, LPDWORD, LPOVERLAPPED)); F(BOOL, ReadFile, (HANDLE, LPVOID, DWORD, LPDWORD, LPOVERLAPPED)); F(BOOL, CloseHandle, (HANDLE));
    char p[MAX_PATH], b[16]; HANDLE f, q; OVERLAPPED o, *w; DWORD n, r; ULONG_PTR k;
    if (!CreateIoCompletionPort || !GetQueuedCompletionStatus || !PostQueuedCompletionStatus || !WriteFile || !ReadFile || !CloseHandle) return;
    GetTempPathA(MAX_PATH, p); lstrcatA(p, "APPORT.TMP");
    f = CreateFileA(p, GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_FLAG_OVERLAPPED | FILE_FLAG_DELETE_ON_CLOSE, NULL); q = CreateIoCompletionPort(f, NULL, 77, 0); if (!OK2(q != NULL, "a port made with a file: %lu", LE())) return;
    memset(&o, 0, sizeof o); r = WriteFile(f, "hello", 5, &n, &o); OK2(r || LE() == ERROR_IO_PENDING, "written: %lu", LE());
    n = 0; k = 0; w = NULL; r = GetQueuedCompletionStatus(q, &n, &k, &w, 3000); OK4(r && n == 5 && k == 77 && w == &o, "told: %lu, %lu bytes, key %lu", LE(), n, (DWORD)k);
    memset(&o, 0, sizeof o); b[0] = 0; r = ReadFile(f, b, 10, &n, &o); OK2(r || LE() == ERROR_IO_PENDING, "read: %lu", LE()); n = 0; r = GetQueuedCompletionStatus(q, &n, &k, &w, 3000); OK3(r && n == 5 && !memcmp(b, "hello", 5), "told: %lu, %lu bytes", LE(), n);
    o.Offset = 100; o.OffsetHigh = 0; ERR(); r = ReadFile(f, b, 10, &n, &o); if (!r && LE() == ERROR_IO_PENDING) { r = GetQueuedCompletionStatus(q, &n, &k, &w, 3000); } OK2(!r && LE() == ERROR_HANDLE_EOF, "behind the end: %lu", LE());
    PostQueuedCompletionStatus(q, 9, 8, (LPOVERLAPPED)7); r = GetQueuedCompletionStatus(q, &n, &k, &w, 1000); OK4(r && n == 9 && k == 8 && w == (LPOVERLAPPED)7, "posted: %lu %lu %p", n, (DWORD)k, w);
    ERR(); w = &o; r = GetQueuedCompletionStatus(q, &n, &k, &w, 20); OK3(!r && LE() == WAIT_TIMEOUT && !w, "nothing: %lu %p", LE(), w);
    CloseHandle(f); CloseHandle(q);
}
static DWORD g_calls, g_total, g_stop;
static DWORD WINAPI progress(LARGE_INTEGER total, LARGE_INTEGER done, LARGE_INTEGER st, LARGE_INTEGER sd, DWORD stream, DWORD why, HANDLE a, HANDLE b, LPVOID p)
{ (void)st; (void)sd; (void)stream; (void)why; (void)a; (void)b; g_calls++; g_total = total.LowPart; if (done.LowPart > total.LowPart) g_total = 0; return *(DWORD *)p; }
static void t_copy(void)
{
    F(BOOL, CopyFileExA, (LPCSTR, LPCSTR, PVOID, LPVOID, LPBOOL, DWORD)); char a[MAX_PATH], b[MAX_PATH], buf[4096]; HANDLE f; DWORD n, i, r;
    if (!CopyFileExA) return;
    GetTempPathA(MAX_PATH, a); lstrcpyA(b, a); lstrcatA(a, "APCOPY1.TMP"); lstrcatA(b, "APCOPY2.TMP"); DeleteFileA(b);
    f = CreateFileA(a, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL); memset(buf, 'x', sizeof buf); for (i = 0; i < 50; i++) WriteFile(f, buf, sizeof buf, &n, NULL); CloseHandle(f);
    g_calls = 0; g_stop = 0; r = CopyFileExA(a, b, (PVOID)progress, &g_stop, NULL, 0); OK4(r && g_calls >= 2 && g_total == 204800, "copied: %lu, %lu calls, %lu bytes", LE(), g_calls, g_total);
    f = CreateFileA(b, GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL); OK2(GetFileSize(f, NULL) == 204800, "its size: %lu", GetFileSize(f, NULL)); CloseHandle(f);
    ERR(); r = CopyFileExA(a, b, NULL, NULL, NULL, 1); OK2(!r && LE() == ERROR_FILE_EXISTS, "it is there already: %lu", LE());
    g_stop = 1; ERR(); r = CopyFileExA(a, b, (PVOID)progress, &g_stop, NULL, 0); OK2(!r && LE() == 1235, "cancelled: %lu", LE()); OK1(GetFileAttributesA(b) == 0xFFFFFFFFUL, "the half copy is still there");
    g_stop = 3; g_calls = 0; r = CopyFileExA(a, b, (PVOID)progress, &g_stop, NULL, 0); OK3(r && g_calls == 1, "quiet: %lu, %lu calls", LE(), g_calls);
    DeleteFileA(a); DeleteFileA(b);
}
static void t_rm(void)
{
    F(DWORD, RmStartSession, (DWORD *, DWORD, WCHAR *)); F(DWORD, RmRegisterResources, (DWORD, UINT, LPCWSTR *, UINT, PVOID, UINT, LPCWSTR *)); F(DWORD, RmGetList, (DWORD, UINT *, UINT *, PVOID, DWORD *)); F(DWORD, RmEndSession, (DWORD));
    WCHAR key[40], f[MAX_PATH]; LPCWSTR l[1]; DWORD h = 77, r, why = 5; UINT need = 9, n = 0;
    if (!RmStartSession || !RmRegisterResources || !RmGetList || !RmEndSession) return;
    memset(key, 0, sizeof key); r = RmStartSession(&h, 0, key); OK3(!r && lstrlenW(key) == 32, "session: %lu, a key of %d", r, lstrlenW(key)); if (r) return;
    GetSystemDirectoryW(f, MAX_PATH - 16); lstrcatW(f, L"\\NOTEPAD.EXE"); l[0] = f; r = RmRegisterResources(h, 1, l, 0, NULL, 0, NULL); OK2(!r, "a file: %lu", r);
    r = RmGetList(h, &need, &n, NULL, &why); OK4(!r && !need && !why, "who has it: %lu, %u, reboot %lu", r, need, why);
    r = RmEndSession(h); OK2(!r, "ended: %lu", r); r = RmEndSession(h); OK2(r != 0, "ended twice: %lu", r);
}
static void t_authz(void)
{
    typedef struct { DWORD DesiredAccess; PSID Self; PVOID list; DWORD n; PVOID opt; } REQ; typedef struct { DWORD n; DWORD *granted, *sacl, *err; } REP; typedef struct { DWORD lo, hi; } ID;
    F(BOOL, AuthzInitializeResourceManager, (DWORD, PVOID, PVOID, PVOID, LPCWSTR, HANDLE *)); F(BOOL, AuthzInitializeContextFromToken, (DWORD, HANDLE, HANDLE, LARGE_INTEGER *, ID, PVOID, HANDLE *)); F(BOOL, AuthzAccessCheck, (DWORD, HANDLE, REQ *, PVOID, PSECURITY_DESCRIPTOR, PSECURITY_DESCRIPTOR *, DWORD, REP *, HANDLE *)); F(BOOL, AuthzFreeContext, (HANDLE)); F(BOOL, AuthzFreeResourceManager, (HANDLE));
    HANDLE rm = NULL, cx = NULL, tk; ID id; REQ q; REP p; DWORD g = 0, e = 0, r; SECURITY_DESCRIPTOR sd; union { ACL a; BYTE b[256]; } dacl; static BYTE every[] = { 1, 1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0 };
    if (!AuthzInitializeResourceManager || !AuthzInitializeContextFromToken || !AuthzAccessCheck || !AuthzFreeContext || !AuthzFreeResourceManager) return;
    r = AuthzInitializeResourceManager(1, NULL, NULL, NULL, NULL, &rm); OK2(r, "resource manager: %lu", LE()); if (!r) return;
    OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &tk); memset(&id, 0, sizeof id); r = AuthzInitializeContextFromToken(0, tk, rm, NULL, id, NULL, &cx); OK2(r, "context: %lu", LE()); CloseHandle(tk); if (!r) return;
    InitializeSecurityDescriptor(&sd, SECURITY_DESCRIPTOR_REVISION); InitializeAcl(&dacl.a, sizeof dacl, ACL_REVISION); AddAccessAllowedAce(&dacl.a, ACL_REVISION, 0x1 | READ_CONTROL, every); SetSecurityDescriptorDacl(&sd, TRUE, &dacl.a, FALSE); SetSecurityDescriptorOwner(&sd, every, FALSE); SetSecurityDescriptorGroup(&sd, every, FALSE);
    memset(&q, 0, sizeof q); memset(&p, 0, sizeof p); q.DesiredAccess = 1; p.n = 1; p.granted = &g; p.err = &e; r = AuthzAccessCheck(0, cx, &q, NULL, &sd, NULL, 0, &p, NULL); OK4(r && g == 1 && !e, "allowed: %lu %lx %lu", LE(), g, e);
    q.DesiredAccess = 2; r = AuthzAccessCheck(0, cx, &q, NULL, &sd, NULL, 0, &p, NULL); OK4(r && !(g & 2) && e == ERROR_ACCESS_DENIED, "not allowed: %lu %lx %lu", LE(), g, e);
    q.DesiredAccess = MAXIMUM_ALLOWED; r = AuthzAccessCheck(0, cx, &q, NULL, &sd, NULL, 0, &p, NULL); OK4(r && (g & 0x20001) == 0x20001 && !(g & 2) && !e, "the most: %lu %lx %lu", LE(), g, e);
    OK1(AuthzFreeContext(cx) && AuthzFreeResourceManager(rm), "freed");
}
static int near1(float a, double b) { double d = a - b; return d < 0.0001 && d > -0.0001; }
static void t_matrix(void)
{
    typedef struct { float x, y; } PT; F(void, D2D1MakeRotateMatrix, (float, PT, float *)); F(void, D2D1MakeSkewMatrix, (float, float, PT, float *)); F(BOOL, D2D1InvertMatrix, (float *)); F(BOOL, D2D1IsMatrixInvertible, (const float *)); PT c; float m[6];
    if (!D2D1MakeRotateMatrix || !D2D1MakeSkewMatrix || !D2D1InvertMatrix || !D2D1IsMatrixInvertible) return;
    c.x = 10; c.y = 0; D2D1MakeRotateMatrix(90.0f, c, m); OK4(near1(m[0], 0) && near1(m[1], 1) && near1(m[2], -1) && near1(m[3], 0) && near1(m[4], 10) && near1(m[5], -10), "turned: %d %d %d", (int)(m[1] * 1000), (int)(m[4] * 1000), (int)(m[5] * 1000));
    OK1(D2D1IsMatrixInvertible(m) && D2D1InvertMatrix(m) && near1(m[1], -1) && near1(m[2], 1) && near1(m[4], 10) && near1(m[5], 10), "the other way round");
    c.x = 0; D2D1MakeSkewMatrix(45.0f, 0, c, m); OK3(near1(m[0], 1) && near1(m[2], 1) && near1(m[1], 0), "skewed: %d %d", (int)(m[2] * 1000), (int)(m[1] * 1000));
    m[0] = m[1] = m[2] = m[3] = 0; OK1(!D2D1IsMatrixInvertible(m) && !D2D1InvertMatrix(m), "nothing to turn round");
}
static void t_system(void)
{
    typedef LONG (WINAPI *PQS)(int, PVOID, ULONG, ULONG *); PQS qs = (PQS)t_fn("NtQuerySystemInformation"); union { LARGE_INTEGER x[64]; BYTE b[512]; DWORD d[128]; } u; ULONG n; LONG st; SYSTEM_INFO si;
    F(BOOL, GetCurrentConsoleFontEx, (HANDLE, BOOL, PVOID)); struct { ULONG cb; DWORD n; COORD sz; UINT fam, w; WCHAR face[32]; } fx; HANDLE con;
    GetSystemInfo(&si);
    if (qs) {
        n = 0; memset(&u, 0xCC, sizeof u); st = qs(8, &u, sizeof u, &n); OK4(st >= 0 && n == si.dwNumberOfProcessors * 48, "times of the processors: %lx %lu %lu", st, n, si.dwNumberOfProcessors); if (st >= 0) OK2(u.x[0].QuadPart > 0 && u.x[1].QuadPart > 0, "idle %lu", u.d[0]);
        n = 0; memset(&u, 0xCC, sizeof u); st = qs(35, &u, 2, &n); OK4(st >= 0 && n == 2 && u.b[0] == 0, "kernel debugger: %lx %lu %d", st, n, u.b[0]);
        n = 0; st = qs(73, &u, sizeof u, &n); OK3(st >= 0 && n >= 24, "logical processors: %lx %lu", st, n);
        st = qs(4711, &u, sizeof u, &n); OK2(st == (LONG)0xC0000003UL || st == (LONG)0xC000000DUL, "class 4711: %lx", st);
    }
    if (GetCurrentConsoleFontEx && !(GetVersion() & 0x80000000UL)) {
        con = CreateFileA("CONOUT$", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
        memset(&fx, 0, sizeof fx); fx.cb = sizeof fx; ERR(); st = GetCurrentConsoleFontEx(con, FALSE, &fx); OK4(st && fx.sz.Y > 4 && fx.sz.Y < 40, "console font: %lu, %d x %d", LE(), fx.sz.X, fx.sz.Y);
        fx.cb = 5; ERR(); OK2(!GetCurrentConsoleFontEx(con, FALSE, &fx) && LE() == ERROR_INVALID_PARAMETER, "a wrong size: %lu", LE()); CloseHandle(con);
    }
}
int main(int argc, char **argv)
{
    if (t_begin(argc, argv)) return 2;
    t_say("calls"); t_apc(); t_say("ports"); t_port(); t_say("copies"); t_copy(); t_say("restart manager"); t_rm(); t_say("access"); t_authz(); t_say("matrices"); t_matrix(); t_say("system"); t_system();
    return t_end("APTEST");
}
