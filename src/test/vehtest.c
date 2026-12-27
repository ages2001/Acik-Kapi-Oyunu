/*
 * vehtest.c - RetroExtender guest probe: vectored exception handlers, the base frame of the first
 *             thread, modules, replacing a file, results of overlapped operations (batches 227 - 229)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *     VEHTEST.EXE OUT [REXSHIM.DLL]
 */
#include "rxt.h"
#define F(ret, name, args) typedef ret (WINAPI *P##name) args; P##name name = (P##name)t_fn(#name)
#define ERR() SetLastError(0xDEADBEEF)
#define LE() GetLastError()
static char g_seen[64]; static int g_fix, g_drop; static PVOID g_h1, g_h2;
typedef ULONG (WINAPI *PRV)(PVOID); static PRV g_rem;
static void note(char c) { int n = lstrlenA(g_seen); if (n < 62) { g_seen[n] = c; g_seen[n + 1] = 0; } }
static int g_word; static int *volatile g_p;

static LONG CALLBACK v1(EXCEPTION_POINTERS *p)
{
    note('1');
    if (g_drop == 1) { g_drop = 0; g_rem(g_h1); }
    if (g_fix && p->ExceptionRecord->ExceptionCode == EXCEPTION_ACCESS_VIOLATION) { note('f'); p->ContextRecord->Eax = (DWORD)&g_word; return EXCEPTION_CONTINUE_EXECUTION; }
    return EXCEPTION_CONTINUE_SEARCH;
}
static LONG CALLBACK v2(EXCEPTION_POINTERS *p) { (void)p; note('2'); return EXCEPTION_CONTINUE_SEARCH; }
static LONG CALLBACK vc(EXCEPTION_POINTERS *p) { (void)p; note('c'); return EXCEPTION_CONTINUE_SEARCH; }
/* mov [eax],5 with eax from the parameter: a handler gives it another address */
void store5(int *p);
#pragma aux store5 = "mov dword ptr [eax], 5" parm [eax] modify [];
static DWORD WINAPI other(LPVOID p) { int r = 0; (void)p; _try { RaiseException(0xE0000001UL, 0, 0, NULL); } _except (note('x'), EXCEPTION_EXECUTE_HANDLER) { r = 1; } return (DWORD)r; }
static void t_veh(void)
{
    F(PVOID, AddVectoredExceptionHandler, (ULONG, PVOID)); F(ULONG, RemoveVectoredExceptionHandler, (PVOID)); F(PVOID, AddVectoredContinueHandler, (ULONG, PVOID)); F(ULONG, RemoveVectoredContinueHandler, (PVOID));
    PVOID c; int r; HANDLE t; DWORD id, x;
    if (!AddVectoredExceptionHandler || !RemoveVectoredExceptionHandler) return;
    g_rem = RemoveVectoredExceptionHandler;
    g_h2 = AddVectoredExceptionHandler(0, v2); if (!OK2(g_h2 != NULL, "a handler: %lu", LE())) return;
    g_h1 = AddVectoredExceptionHandler(1, v1); OK2(g_h1 != NULL, "a first one: %lu", LE());
    g_seen[0] = 0; r = 0; _try { RaiseException(0xE0000001UL, 0, 0, NULL); } _except (note('x'), EXCEPTION_EXECUTE_HANDLER) { r = 1; }
    OK3(r && !strcmp(g_seen, "12x"), "both, then the program's: %d %s", r, g_seen);
    g_seen[0] = 0; g_fix = 1; g_word = 0; r = 0; _try { store5((int *)16); } _except (note('x'), EXCEPTION_EXECUTE_HANDLER) { r = 1; }
    OK4(!r && g_word == 5 && !strcmp(g_seen, "1f"), "an access put right: %d %d %s", r, g_word, g_seen); g_fix = 0;
    t = CreateThread(NULL, 0, other, NULL, 0, &id); g_seen[0] = 0; WaitForSingleObject(t, 5000); x = 0; GetExitCodeThread(t, &x); OK3(x == 1 && !strcmp(g_seen, "12x"), "in another thread: %lu %s", x, g_seen); CloseHandle(t);
    if (AddVectoredContinueHandler) {
        c = AddVectoredContinueHandler(1, vc); OK2(c != NULL, "one for going on: %lu", LE());
        g_seen[0] = 0; g_fix = 1; g_word = 0; _try { store5((int *)16); } _except (note('x'), EXCEPTION_EXECUTE_HANDLER) { }
        OK3(g_word == 5 && !strcmp(g_seen, "1fc"), "gone on: %d %s", g_word, g_seen); g_fix = 0;
        g_seen[0] = 0; _try { RaiseException(0xE0000002UL, 0, 0, NULL); note('r'); } _except (note('x'), EXCEPTION_CONTINUE_EXECUTION) { note('!'); }
        OK2(!strcmp(g_seen, "12xcr"), "a frame that lets it go on: %s", g_seen);
        OK1(RemoveVectoredContinueHandler(c) == 1, "taken away");
    }
    g_seen[0] = 0; g_drop = 1; _try { RaiseException(0xE0000001UL, 0, 0, NULL); } _except (note('x'), EXCEPTION_EXECUTE_HANDLER) { }
    OK2(!strcmp(g_seen, "12x"), "one that takes itself away: %s", g_seen);
    g_seen[0] = 0; _try { RaiseException(0xE0000001UL, 0, 0, NULL); } _except (note('x'), EXCEPTION_EXECUTE_HANDLER) { }
    OK2(!strcmp(g_seen, "2x"), "the other one alone: %s", g_seen);
    OK1(!RemoveVectoredExceptionHandler(g_h1), "gone already"); OK1(RemoveVectoredExceptionHandler(g_h2) == 1, "the last one");
    g_seen[0] = 0; _try { RaiseException(0xE0000001UL, 0, 0, NULL); } _except (note('x'), EXCEPTION_EXECUTE_HANDLER) { } OK2(!strcmp(g_seen, "x"), "none: %s", g_seen);
}
static void t_mod(void)
{
    F(BOOL, GetModuleHandleExA, (DWORD, LPCSTR, HMODULE *)); F(DWORD, GetModuleFileNameA, (HMODULE, LPSTR, DWORD)); F(DWORD, GetModuleFileNameW, (HMODULE, LPWSTR, DWORD));
    HMODULE m; char a[MAX_PATH], b[MAX_PATH]; WCHAR w[MAX_PATH]; DWORD n, r; BOOL ok;
    if (GetModuleHandleExA) {
        ERR(); ok = GetModuleHandleExA(0, "kernel32", NULL); OK2(!ok && LE() == ERROR_INVALID_PARAMETER, "nowhere to: %lu", LE());
        m = (HMODULE)1; ERR(); ok = GetModuleHandleExA(2, "nosuchmod", &m); OK3(!ok && LE() == ERROR_MOD_NOT_FOUND && !m, "no such: %lu %p", LE(), m);
        ERR(); ok = GetModuleHandleExA(3, "kernel32", &m); OK2(!ok && LE() == ERROR_INVALID_PARAMETER, "pinned and not counted: %lu", LE());
        ok = GetModuleHandleExA(4 | 2, (LPCSTR)t_mod, &m); OK2(ok && m == GetModuleHandleA(NULL), "by an address: %p", m);
        ok = GetModuleHandleExA(4 | 2, (LPCSTR)&ok, &m); OK2(!ok && LE() == ERROR_MOD_NOT_FOUND, "an address of no module: %lu", LE());
        ok = GetModuleHandleExA(0, "kernel32.dll", &m); OK2(ok && m == GetModuleHandleA("KERNEL32.DLL"), "counted: %p", m); if (ok) FreeLibrary(m);
    }
    if (!GetModuleFileNameA || !GetModuleFileNameW) return;
    n = GetModuleFileNameA(NULL, a, MAX_PATH); OK2(n && n == (DWORD)lstrlenA(a), "own name: %lu", n);
    memset(b, 'x', sizeof b); ERR(); r = GetModuleFileNameA(NULL, b, n); OK4(r == n && LE() == ERROR_INSUFFICIENT_BUFFER && !b[n - 1] && !memcmp(a, b, n - 1), "one too few: %lu of %lu, %lu", r, n, LE());
    ERR(); r = GetModuleFileNameA(NULL, b, n + 1); OK3(r == n && !strcmp(a, b), "exactly: %lu %s", r, b);
    ERR(); r = GetModuleFileNameW(NULL, w, 4); OK4(r == 4 && LE() == ERROR_INSUFFICIENT_BUFFER && !w[3] && w[2] == '\\', "four: %lu, %lu %x", r, LE(), w[3]);
    ERR(); r = GetModuleFileNameA((HMODULE)0x1230000, b, MAX_PATH); OK3(!r && LE() == ERROR_MOD_NOT_FOUND, "no module: %lu, %lu", r, LE());
}
static void put(const char *f, const char *s) { HANDLE h = CreateFileA(f, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL); DWORD n; WriteFile(h, s, (DWORD)lstrlenA(s), &n, NULL); CloseHandle(h); }
static char *get(const char *f) { static char b[64]; HANDLE h = CreateFileA(f, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); DWORD n = 0; if (h == INVALID_HANDLE_VALUE) return "-"; ReadFile(h, b, 60, &n, NULL); b[n] = 0; CloseHandle(h); return b; }
static void t_rep(void)
{
    F(BOOL, ReplaceFileA, (LPCSTR, LPCSTR, LPCSTR, DWORD, PVOID, PVOID)); F(DWORD, GetFinalPathNameByHandleA, (HANDLE, LPSTR, DWORD, DWORD)); F(BOOL, GetOverlappedResultEx, (HANDLE, LPOVERLAPPED, LPDWORD, DWORD, BOOL)); F(BOOL, SetFileCompletionNotificationModes, (HANDLE, UCHAR));
    char d[MAX_PATH], a[MAX_PATH], b[MAX_PATH], c[MAX_PATH], p[MAX_PATH]; BOOL ok; HANDLE h; DWORD n; OVERLAPPED o;
    GetTempPathA(MAX_PATH, d); lstrcpyA(a, d); lstrcatA(a, "VEHA.TMP"); lstrcpyA(b, d); lstrcatA(b, "VEHB.TMP"); lstrcpyA(c, d); lstrcatA(c, "VEHC.TMP"); DeleteFileA(c);
    if (ReplaceFileA) {
        put(a, "old"); put(b, "new"); ok = ReplaceFileA(a, b, c, 0, NULL, NULL); OK2(ok, "with a copy of the old: %lu", LE()); OK2(!strcmp(get(a), "new"), "now: %s", get(a)); OK2(!strcmp(get(c), "old"), "kept: %s", get(c)); OK1(GetFileAttributesA(b) == 0xFFFFFFFFUL, "the new one's name is free");
        put(b, "newer"); ok = ReplaceFileA(a, b, NULL, 0, NULL, NULL); OK2(ok && !strcmp(get(a), "newer"), "without: %s", get(a));
        put(b, "x"); SetFileAttributesA(a, FILE_ATTRIBUTE_READONLY); ERR(); ok = ReplaceFileA(a, b, NULL, 0, NULL, NULL); OK2(!ok && LE() == ERROR_ACCESS_DENIED, "read only: %lu", LE()); SetFileAttributesA(a, FILE_ATTRIBUTE_NORMAL);
        h = CreateFileA(a, GENERIC_READ, FILE_SHARE_READ | 4, NULL, OPEN_EXISTING, 0, NULL); ok = ReplaceFileA(a, b, NULL, 0, NULL, NULL); OK2(ok, "while somebody reads it and allows it: %lu", LE()); CloseHandle(h);
        put(b, "y"); h = CreateFileA(b, GENERIC_READ, FILE_SHARE_READ | 4, NULL, OPEN_EXISTING, 0, NULL); ERR(); ok = ReplaceFileA(a, b, NULL, 0, NULL, NULL); OK2(!ok && LE() == ERROR_SHARING_VIOLATION, "the new one is open: %lu", LE()); CloseHandle(h);
        DeleteFileA(a); ERR(); ok = ReplaceFileA(a, b, NULL, 0, NULL, NULL); OK2(!ok && LE() == ERROR_FILE_NOT_FOUND, "nothing to replace: %lu", LE());
    }
    if (GetFinalPathNameByHandleA) {
        put(a, "z"); h = CreateFileA(a, GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL); n = GetFinalPathNameByHandleA(h, p, MAX_PATH, 0); OK3(n && !strncmp(p, "\\\\?\\", 4) && !lstrcmpiA(p + 4 + lstrlenA(p + 4) - 8, "VEHA.TMP"), "final name: %lu %s", n, p);
        OK2(GetFinalPathNameByHandleA(h, p, 5, 0) == n, "too small: %lu", n); n = GetFinalPathNameByHandleA(h, p, MAX_PATH, 4); OK2(p[0] == '\\' && p[1] != '\\', "without the drive: %s", p); CloseHandle(h);
        ERR(); n = GetFinalPathNameByHandleA(INVALID_HANDLE_VALUE, p, MAX_PATH, 0); OK2(!n && LE() == ERROR_INVALID_HANDLE, "no handle: %lu", LE());
    }
    if (GetOverlappedResultEx) {
        memset(&o, 0, sizeof o); o.hEvent = CreateEventA(NULL, TRUE, FALSE, NULL); o.Internal = 0x103; n = 7; ERR(); ok = GetOverlappedResultEx(NULL, &o, &n, 0, FALSE); OK3(!ok && LE() == ERROR_IO_INCOMPLETE && n == 7, "not yet: %lu %lu", LE(), n);
        ERR(); ok = GetOverlappedResultEx(NULL, &o, &n, 20, FALSE); OK2(!ok && LE() == WAIT_TIMEOUT, "not in time: %lu", LE()); SetEvent(o.hEvent); o.Internal = 0; o.InternalHigh = 12; ok = GetOverlappedResultEx(NULL, &o, &n, 20, FALSE); OK2(ok && n == 12, "done: %lu", n); CloseHandle(o.hEvent);
    }
    if (SetFileCompletionNotificationModes) {
        F(HANDLE, CreateIoCompletionPort, (HANDLE, HANDLE, ULONG_PTR, DWORD)); F(BOOL, GetQueuedCompletionStatus, (HANDLE, LPDWORD, ULONG_PTR *, LPOVERLAPPED *, DWORD)); F(BOOL, WriteFile, (HANDLE, LPCVOID, DWORD, LPDWORD, LPOVERLAPPED)); F(BOOL, CloseHandle, (HANDLE)); ULONG_PTR k; OVERLAPPED *w; HANDLE q;
        ERR(); ok = SetFileCompletionNotificationModes(INVALID_HANDLE_VALUE, 1); OK2(!ok && LE() == ERROR_INVALID_HANDLE, "no handle: %lu", LE());
        h = CreateFileA(b, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_FLAG_OVERLAPPED | FILE_FLAG_DELETE_ON_CLOSE, NULL); q = CreateIoCompletionPort(h, NULL, 5, 0);
        ok = SetFileCompletionNotificationModes(h, 1); if (!ok) { OK2(LE() == ERROR_NOT_SUPPORTED, "not here: %lu", LE()); }
        else { memset(&o, 0, sizeof o); ok = WriteFile(h, "hello", 5, &n, &o); w = NULL; k = 0; if (ok) { ok = GetQueuedCompletionStatus(q, &n, &k, &w, 200); OK2(!ok && !w, "done at once, no packet: %p", w); } else OK2(GetQueuedCompletionStatus(q, &n, &k, &w, 2000) && w == &o, "done later: %p", w); }
        CloseHandle(h); CloseHandle(q);
    }
    DeleteFileA(a); DeleteFileA(b); DeleteFileA(c);
}
int main(int c, char **v)
{
    if (t_begin(c, v)) return 2;
    t_veh(); t_mod(); t_rep();
    return t_end("VEHTEST");
}
