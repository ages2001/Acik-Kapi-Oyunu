/*
 * rmtest.c - RMTEST.EXE: the Restart Manager (src/shim/shimapi173.c)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   RMTEST [DLL]       DLL: where the functions are (default RSTRTMGR.DLL)
 *
 * Starts a copy of itself under a long name, asks who uses that file, has it
 * closed: once when it agrees, once when it refuses (closed by force then).
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

typedef struct { DWORD pid; FILETIME start; } UP;
typedef struct { UP p; WCHAR app[256], svc[64]; int type; ULONG status; DWORD session; BOOL restartable; } PI;
static int ok, bad;
static void is(const char *what, long got, long want) { if (got == want) { ok++; printf("ok   %s\n", what); } else { bad++; printf("FAIL %s: %ld, not %ld (error %lu)\n", what, got, want, GetLastError()); } }

static int refuse;
static LRESULT CALLBACK wp(HWND w, UINT m, WPARAM a, LPARAM b)
{
    if (m == WM_QUERYENDSESSION) return !refuse;
    if (m == WM_DESTROY) PostQuitMessage(0);
    return DefWindowProcA(w, m, a, b);
}
static int child(void)
{
    WNDCLASSA c; MSG m; HANDLE e; memset(&c, 0, sizeof c); c.lpfnWndProc = wp; c.lpszClassName = "RexRmTest"; c.hInstance = GetModuleHandleA(NULL); RegisterClassA(&c);
    CreateWindowA("RexRmTest", "Restart Manager test", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 20, 20, 300, 80, NULL, NULL, c.hInstance, NULL);
    e = OpenEventA(EVENT_MODIFY_STATE, FALSE, "RexRmTestUp"); if (e) SetEvent(e);
    while (GetMessageA(&m, NULL, 0, 0)) DispatchMessageA(&m);
    return 7;
}
static HANDLE start(const char *prg, const char *how, DWORD *pid)
{
    STARTUPINFOA si; PROCESS_INFORMATION pi; char l[600]; HANDLE e = CreateEventA(NULL, TRUE, FALSE, "RexRmTestUp"); memset(&si, 0, sizeof si); si.cb = sizeof si; ResetEvent(e);
    wsprintfA(l, "\"%s\" %s", prg, how);
    if (!CreateProcessA(prg, l, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) { printf("CreateProcess %lu\n", GetLastError()); return NULL; }
    WaitForSingleObject(e, 60000); CloseHandle(e); CloseHandle(pi.hThread); *pid = pi.dwProcessId; Sleep(300);
    return pi.hProcess;
}
static void WINAPI step(UINT n) { printf("     %u %%\n", n); }
#define F(ret, name, args) typedef ret (WINAPI *P_##name) args; static P_##name name;
F(DWORD, RmStartSession, (DWORD *, DWORD, WCHAR *)) F(DWORD, RmEndSession, (DWORD)) F(DWORD, RmRegisterResources, (DWORD, UINT, LPCWSTR *, UINT, UP *, UINT, LPCWSTR *))
F(DWORD, RmGetList, (DWORD, UINT *, UINT *, PI *, DWORD *)) F(DWORD, RmShutdown, (DWORD, ULONG, void (WINAPI *)(UINT))) F(DWORD, RmRestart, (DWORD, DWORD, void (WINAPI *)(UINT)))
F(DWORD, RmJoinSession, (DWORD *, const WCHAR *)) F(DWORD, RmAddFilter, (DWORD, LPCWSTR, UP *, LPCWSTR, int)) F(DWORD, RmGetFilterList, (DWORD, BYTE *, DWORD, DWORD *)) F(DWORD, RmRemoveFilter, (DWORD, LPCWSTR, UP *, LPCWSTR))
static void one(DWORD h, const char *prg, int no)
{
    static PI pi[8]; UINT need = 99, n = 0; DWORD why = 99, r, pid = 0, x = 0; HANDLE p; FILETIME c, e, k, u; WCHAR w[MAX_PATH]; LPCWSTR f = w;
    printf("  a program that %s\n", no ? "refuses" : "agrees"); p = start(prg, no ? "-child no" : "-child", &pid); is("it runs", p != NULL, 1); if (!p) return;
    MultiByteToWideChar(CP_ACP, 0, prg, -1, w, MAX_PATH); is("its file named", RmRegisterResources(h, 1, &f, 0, NULL, 0, NULL), 0);
    r = RmGetList(h, &need, &n, NULL, &why); is("more to tell", r, ERROR_MORE_DATA); is("one program", need, 1); is("no reason to restart Windows", why, 0);
    n = 8; r = RmGetList(h, &need, &n, pi, &why); is("the list", r, 0); is("one entry", n, 1); is("the program", pi[0].p.pid == pid, 1);
    GetProcessTimes(p, &c, &e, &k, &u); is("its start", CompareFileTime(&c, &pi[0].p.start), 0); is("with a window", pi[0].type, 1); is("it runs", pi[0].status, 1); printf("     \"%ls\"\n", pi[0].app);
    r = RmShutdown(h, 0, step); is("asked to end", r, no ? 351 : 0); is("it ended", WaitForSingleObject(p, 0) == WAIT_OBJECT_0, !no);
    if (no) { r = RmShutdown(h, 1, step); is("ended by force", r, 0); is("it ended", WaitForSingleObject(p, 5000) == WAIT_OBJECT_0, 1); }
    else { GetExitCodeProcess(p, &x); is("by itself", x, 7); }
    is("started again: nobody asked for it", RmRestart(h, 0, NULL), 0); n = 8; r = RmGetList(h, &need, &n, pi, &why); is("nobody uses it now", r == 0 && need == 0 && n == 0, 1);
    CloseHandle(p);
}
int main(int c, char **v)
{
    HMODULE m; DWORD h = 77, h2 = 78, r, need = 0; WCHAR key[40], ev[] = { 'E','v','e','n','t','L','o','g',0 }; LPCWSTR s = ev; char me[MAX_PATH], dir[MAX_PATH], prg[MAX_PATH]; static PI pi[4]; UINT a = 0, n = 4; BYTE b[600];
    if (c > 1 && !strcmp(v[1], "-child")) { refuse = c > 2; return child(); }
    m = LoadLibraryA(c > 1 ? v[1] : "RSTRTMGR.DLL"); is("the library", m != NULL, 1); if (!m) return 1;
#define G(n) if ((n = (P_##n)GetProcAddress(m, #n)) == NULL) { printf("no %s\n", #n); return 1; }
    G(RmStartSession) G(RmEndSession) G(RmRegisterResources) G(RmGetList) G(RmShutdown) G(RmRestart) G(RmJoinSession) G(RmAddFilter) G(RmGetFilterList) G(RmRemoveFilter)
    GetModuleFileNameA(NULL, me, sizeof me); GetWindowsDirectoryA(dir, sizeof dir); lstrcpyA(dir + 3, "Restart Test"); wsprintfA(prg, "%s\\Program in use.exe", dir); CreateDirectoryA(dir, NULL); is("a copy of this program", CopyFileA(me, prg, FALSE), 1);
    memset(key, 0, sizeof key); r = RmStartSession(&h, 0, key); is("a session", r, 0); is("its key", lstrlenW(key), 32); is("joined by its key", RmJoinSession(&h2, key), 0); is("the same", h2 == h, 1);
    one(h, prg, 0); one(h, prg, 1);
    if (!(GetVersion() & 0x80000000UL)) {
        r = RmRegisterResources(h, 0, NULL, 0, NULL, 1, &s); is("a service named", r, 0); r = RmGetList(h, &a, &n, pi, NULL); printf("     %lu: %u entries, \"%ls\" (%ls), type %d, process %lu\n", r, n, pi[0].app, pi[0].svc, pi[0].type, pi[0].p.pid);
        is("a filter", RmAddFilter(h, NULL, NULL, s, 2), 0); r = RmGetFilterList(h, NULL, 0, &need); is("its size", r == ERROR_MORE_DATA && need > 0, 1); is("the filters", RmGetFilterList(h, b, sizeof b, &need), 0); is("not to be stopped", ((int *)b)[0] == 2 && ((int *)b)[1] == 3, 1);
        r = RmShutdown(h, 0, NULL); is("left alone", r, 0); is("filter removed", RmRemoveFilter(h, NULL, NULL, s), 0);
    }
    is("end", RmEndSession(h), 0); is("it is gone", RmEndSession(h), ERROR_INVALID_HANDLE);
    is("the copy removed", DeleteFileA(prg), 1); is("its folder", RemoveDirectoryA(dir), 1);
    printf("%d right, %d wrong\n", ok, bad);
    return bad != 0;
}
