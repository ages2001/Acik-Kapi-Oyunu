/*
 * acctest.c - RetroExtender probe: access rights for processes and threads
 * that came with Windows Vista
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * ACCTEST output-file [raw]
 *
 * With REXSHIM.DLL of the probe's folder; "raw" asks KERNEL32 itself, to see
 * what the system does.  Handles are opened and duplicated with
 * PROCESS_QUERY_LIMITED_INFORMATION, THREAD_QUERY_LIMITED_INFORMATION,
 * THREAD_SET_LIMITED_INFORMATION and the *_ALL_ACCESS of today's headers, and
 * used for what these rights are for.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

static HMODULE sh; static FILE *out; static int bad;
static LONG (WINAPI *qo)(HANDLE, ULONG, PVOID, ULONG, PULONG);
static DWORD rights(HANDLE h) { DWORD b[14], n = 0; memset(b, 0, sizeof b); return qo && qo(h, 0, b, sizeof b, &n) >= 0 ? b[1] : 0xFFFFFFFFUL; }
static void ok(const char *t, HANDLE h, int r)
{
    DWORD e = GetLastError();
    fprintf(out, "%-58s %s  handle %s, rights %08lx, error %lu\n", t, r ? "right" : "WRONG", h ? "yes" : "no", h ? rights(h) : 0, e);
    if (!r) bad++;
    fflush(out);
}
static int ptimes(HANDLE h) { FILETIME a, b, c, d; return h && GetProcessTimes(h, &a, &b, &c, &d); }
static int pcode(HANDLE h) { DWORD x = 0; return h && GetExitCodeProcess(h, &x) && x == STILL_ACTIVE; }
static int ttimes(HANDLE h) { FILETIME a, b, c, d; return h && GetThreadTimes(h, &a, &b, &c, &d); }
int main(int c, char **v)
{
    HANDLE (WINAPI *op)(DWORD, BOOL, DWORD), (WINAPI *ot)(DWORD, BOOL, DWORD); BOOL (WINAPI *dh)(HANDLE, HANDLE, HANDLE, LPHANDLE, DWORD, BOOL, DWORD);
    HANDLE me = GetCurrentProcess(), h, r, f; DWORD pid = GetCurrentProcessId(), tid = GetCurrentThreadId(), n; char b[8]; int raw = c > 2;
    if (c < 2 || (out = fopen(v[1], "w")) == NULL) return 1;
    sh = raw ? GetModuleHandleA("KERNEL32.DLL") : LoadLibraryA("REXSHIM.DLL");
    if (!sh) { fprintf(out, "no REXSHIM.DLL\n"); return 1; }
    *(FARPROC *)&qo = GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "NtQueryObject");
    *(FARPROC *)&op = GetProcAddress(sh, "OpenProcess"); *(FARPROC *)&ot = GetProcAddress(sh, "OpenThread"); *(FARPROC *)&dh = GetProcAddress(sh, "DuplicateHandle");
    if (!op || !dh) { fprintf(out, "OpenProcess or DuplicateHandle not there\n"); return 1; }
    SetLastError(0); h = op(0x1000, FALSE, pid); ok("OpenProcess, query limited: times", h, ptimes(h)); ok("  its exit code", h, pcode(h));
    SetLastError(0); h = op(0x1000 | SYNCHRONIZE, FALSE, pid); ok("OpenProcess, query limited and wait: exit code", h, pcode(h)); ok("  wait", h, h && WaitForSingleObject(h, 0) == WAIT_TIMEOUT);
    SetLastError(0); h = op(0x1FFFFF, FALSE, pid); ok("OpenProcess, today's PROCESS_ALL_ACCESS: times", h, ptimes(h));
    SetLastError(0); h = NULL; dh(me, me, me, &h, 0x1000, FALSE, 0); ok("DuplicateHandle of itself, query limited: times", h, ptimes(h));
    SetLastError(0); r = op(PROCESS_ALL_ACCESS, FALSE, pid); h = NULL; dh(me, r, me, &h, 0x1000, FALSE, 0); ok("DuplicateHandle of a real handle, query limited: times", h, ptimes(h));
    SetLastError(0); h = NULL; dh(me, r, me, &h, 0, FALSE, DUPLICATE_SAME_ACCESS); ok("DuplicateHandle, the same rights: times", h, ptimes(h));
    SetLastError(0); h = NULL; dh(me, GetCurrentThread(), me, &h, 0x0800, FALSE, 0); ok("DuplicateHandle of the thread, query limited: times", h, ttimes(h));
    SetLastError(0); h = NULL; dh(me, GetCurrentThread(), me, &h, 0x0400, FALSE, 0); ok("DuplicateHandle of the thread, set limited: priority", h, h && SetThreadPriority(h, 0));
    if (ot) {
        SetLastError(0); h = ot(0x0800, FALSE, tid); ok("OpenThread, query limited: times", h, ttimes(h));
        SetLastError(0); h = ot(0x1FFFFF, FALSE, tid); ok("OpenThread, today's THREAD_ALL_ACCESS: times", h, ttimes(h));
    } else fprintf(out, "OpenThread not there\n");
    f = CreateFileA(v[0], GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    SetLastError(0); h = NULL; dh(me, f, me, &h, GENERIC_READ, FALSE, 0); ok("DuplicateHandle of a file, to read: reads", h, h && ReadFile(h, b, 2, &n, NULL) && n == 2 && b[0] == 'M');
    f = CreateEventA(NULL, TRUE, FALSE, NULL);
    SetLastError(0); h = NULL; dh(me, f, me, &h, EVENT_MODIFY_STATE | SYNCHRONIZE, FALSE, 0); ok("DuplicateHandle of an event: set, seen", h, h && SetEvent(h) && WaitForSingleObject(f, 0) == WAIT_OBJECT_0);
    fprintf(out, "%d wrong\n", bad); fclose(out);
    return bad;
}
