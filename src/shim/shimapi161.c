/*
 * shimapi161.c - RetroExtender shim, batch 161: named pipes of Windows NT 3.1
 * by ages2001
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
static BOOL wait161(LPCSTR a, LPCWSTR w, DWORD tmo)
{
    DWORD t0 = GetTickCount(), step = 1;
    if (!nt3_161()) return one161(a, w, tmo);
    for (;;) {
        DWORD gone = GetTickCount() - t0; BOOL last = 0;
        if (tmo == NMPWAIT_USE_DEFAULT_WAIT && step > 1) return one161(a, w, tmo);      /* a server is there: its own time */
        if (tmo != NMPWAIT_WAIT_FOREVER && tmo != NMPWAIT_USE_DEFAULT_WAIT) {
            if (gone >= tmo) { SetLastError(ERROR_SEM_TIMEOUT); return FALSE; }
            if (tmo - gone <= step) { step = tmo - gone; last = 1; }
        }
        if (one161(a, w, step)) return TRUE;
        if (GetLastError() != ERROR_SEM_TIMEOUT) return FALSE;
        if (!served161(a, w)) { SetLastError(ERROR_FILE_NOT_FOUND); return FALSE; }
        if (last) { SetLastError(ERROR_SEM_TIMEOUT); return FALSE; }
        step = 500;
    }
}
BOOL rexsh_pipe_wait(LPCSTR name, DWORD tmo) { return wait161(name, NULL, tmo); }        /* shimapi30.c */
REXAPI BOOL WINAPI rex_WaitNamedPipeW(LPCWSTR name, DWORD tmo)
{
    if (!name) { SetLastError(ERROR_INVALID_NAME); return FALSE; }
    return wait161(NULL, name, tmo);
}
