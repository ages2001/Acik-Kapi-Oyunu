/*
 * shimapi161.c - RetroExtender shim, batch 161: named pipes of Windows NT 3.1
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * WaitNamedPipe answers "file not found" at once for a pipe nobody serves.
 * NT 3.1 does so too while no such pipe exists, but not when the server has
 * gone and a client still holds its end open: the name stays, and the wait
 * lasts its full time - with NMPWAIT_WAIT_FOREVER for ever.  Measured
 * (npdead): CreateFile 2, WaitNamedPipe(700) 121 after 705 ms.  A client
 * with pooled connections meets it when it connects again: ReactOS's
 * RPCRT4 in Office 2007's setup, whose "source engine" process had ended -
 * the setup waited for ever in its rollback.
 *
 * Here the wait is cut into pieces.  After each one that found no instance
 * listening an open says whether the pipe has a server at all: 2 none,
 * 231 all of its instances busy.
 *
 * And a name with further parts (\\.\pipe\lrpc\OLE_1) is not found by
 * WaitNamedPipe although it is there and busy: error 2 at once, where an open
 * says 231 (measured with comsrv /L: of four COM calls at the same time every
 * other one failed with "the server is too busy").  Then the open alone tells.
 */
#define REXAPI
#include <windows.h>
#include "rex.h"

static int nt3_161(void) { DWORD v = GetVersion(); return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) < 4; }
/* 1 a server is there (busy), 0 none, 2 an instance listened just now */
static int served161(LPCSTR a, LPCWSTR w)
{
    HANDLE h; DWORD e;
    h = w ? (CreateFileW)(w, GENERIC_READ, 0, NULL, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, NULL)
          : (CreateFileA)(a, GENERIC_READ, 0, NULL, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, NULL);
    e = GetLastError();
    if (h != INVALID_HANDLE_VALUE) { CloseHandle(h); return 2; }
    return e != ERROR_FILE_NOT_FOUND && e != ERROR_PATH_NOT_FOUND;
}
static BOOL one161(LPCSTR a, LPCWSTR w, DWORD ms) { return w ? (WaitNamedPipeW)(w, ms) : (WaitNamedPipeA)(a, ms); }
/* Its waiters are not woken by a new instance, nor by one that listens again
 * (Wine's pipe test: 100 ms were not enough): so it is asked anew every 30 ms,
 * and every half second whether there is a server at all. */
static BOOL wait161(LPCSTR a, LPCWSTR w, DWORD tmo)
{
    DWORD t0 = GetTickCount(), seen = 0, gone, step;
    if (!nt3_161()) return one161(a, w, tmo);
    for (;;) {
        if (one161(a, w, 1)) return TRUE;
        if (GetLastError() == ERROR_FILE_NOT_FOUND && served161(a, w)) {        /* (it is there: a name NT does not wait for) */
            DWORD end = tmo == NMPWAIT_USE_DEFAULT_WAIT ? 5000 : tmo; int s;
            while ((s = served161(a, w)) == 1 && (tmo == NMPWAIT_WAIT_FOREVER || GetTickCount() - t0 < end)) Sleep(10);
            if (s != 2) SetLastError(s ? ERROR_SEM_TIMEOUT : ERROR_FILE_NOT_FOUND);
            return s == 2;
        }
        if (GetLastError() != ERROR_SEM_TIMEOUT) return FALSE;
        gone = GetTickCount() - t0;
        if (!seen || gone - seen >= 500) {
            int s = served161(a, w); if (s == 2) return TRUE;
            if (!s) { SetLastError(ERROR_FILE_NOT_FOUND); return FALSE; }
            if (tmo == NMPWAIT_USE_DEFAULT_WAIT) return one161(a, w, tmo);                    /* a server is there: its own time */
            seen = gone ? gone : 1;
        }
        if (tmo == NMPWAIT_WAIT_FOREVER) step = 30;
        else { if (gone >= tmo) { SetLastError(ERROR_SEM_TIMEOUT); return FALSE; } step = tmo - gone < 30 ? tmo - gone : 30; }
        if (one161(a, w, step)) return TRUE;
        if (GetLastError() != ERROR_SEM_TIMEOUT) return FALSE;
    }
}
const WCHAR *rexsh_pipename_w(const WCHAR *n, WCHAR *buf); const char *rexsh_pipename_a(const char *n, char *buf);        /* shimapi194.c: "\\\\?\\pipe\\..." */
BOOL rexsh_pipe_wait(LPCSTR name, DWORD tmo) { char pb[MAX_PATH]; return wait161(rexsh_pipename_a(name, pb), NULL, tmo); }        /* shimapi30.c */
REXAPI BOOL WINAPI rex_WaitNamedPipeW(LPCWSTR name, DWORD tmo)
{
    WCHAR pb[MAX_PATH];
    if (!name) { SetLastError(ERROR_INVALID_NAME); return FALSE; }
    return wait161(NULL, rexsh_pipename_w(name, pb), tmo);
}
