/*
 * shimapi492.c - RetroExtender shim, batch 492: a volume opened to ask something
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Windows NT 3.1 (measured, probe volopen.c): opening "\\.\D:" with the right to read or write makes the file system write
 * out and throw away all it has in the cache of that volume - each time.  Files there were read fifty times slower while a
 * program asked for its volumes every few seconds, and once (AOMEI Partition Assistant 11, seen in the kernel) the file system
 * waited in that purge for a file being read, and the reader for the purge: everything on the volume stood still.  Opening it
 * without these rights costs nothing.
 *
 * So a program gets a handle without them first.  Questions about the disk are answered with it (shimapi324.c: a partition's
 * place comes from the disk's own table).  The real one is opened when the program reads, writes, flushes, locks or asks for
 * what needs it, and stays with the first one until that is closed.  The position is kept in the handle the program has.
 * If the real one cannot be opened then, the program gets that error from its call.
 *
 * Not for: overlapped handles, removable drives, handles used with the native functions (NtReadFile ...).
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "rexlegacy.h"
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
#define DATA492 (GENERIC_READ | GENERIC_WRITE | GENERIC_EXECUTE | GENERIC_ALL | FILE_READ_DATA | FILE_WRITE_DATA | FILE_APPEND_DATA)
#define N492 64
static struct { HANDLE h, real; char d; DWORD acc, share, fl; } g_v492[N492];
static CRITICAL_SECTION g_cs492; static LONG g_csi492; static volatile LONG g_n492;
static void lock492(void) { rexl_cs_once(&g_csi492, &g_cs492); EnterCriticalSection(&g_cs492); }
#define UNLOCK492 LeaveCriticalSection(&g_cs492)
static int purges492(void) { DWORD v = GetVersion(); return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3 && HIBYTE(LOWORD(v)) < 50; }
static int find492(HANDLE h) { int i; for (i = 0; i < N492; i++) if (g_v492[i].h == h) return i; return -1; }

/* "\\.\X:" : a handle without the rights, or NULL: open it as asked */
HANDLE rexsh_vol_open(char d, DWORD acc, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disp, DWORD fl)
{
    char n[8], r[4]; HANDLE h; int i;
    if (!purges492() || !(acc & DATA492) || disp != OPEN_EXISTING || (fl & FILE_FLAG_OVERLAPPED)) return NULL;
    r[0] = d; r[1] = ':'; r[2] = '\\'; r[3] = 0; if (GetDriveTypeA(r) != DRIVE_FIXED) return NULL;
    lstrcpyA(n, "\\\\.\\X:"); n[4] = d;
    h = CreateFileA(n, 0, share, sa, OPEN_EXISTING, 0, NULL); if (h == INVALID_HANDLE_VALUE) return NULL;
    lock492(); i = find492(NULL);
    if (i >= 0) { g_v492[i].h = h; g_v492[i].real = NULL; g_v492[i].d = d; g_v492[i].acc = acc; g_v492[i].share = share; g_v492[i].fl = fl; InterlockedIncrement((LONG *)&g_n492); }
    UNLOCK492;
    if (i < 0) { CloseHandle(h); return NULL; }
    SetLastError(0);
    return h;
}
int rexsh_vol_lazy(HANDLE h) { int i; if (!g_n492 || !h) return 0; lock492(); i = find492(h); i = i < 0 ? 0 : g_v492[i].real ? 2 : 1; UNLOCK492; return i; }      /* 1: only asked so far, 2: the real one is open */
/* the handle to work with: H itself, or the real one behind it; NULL: it cannot be opened, the error is set */
HANDLE rexsh_vol_real(HANDLE h)
{
    int i; char n[8]; HANDLE r;
    if (!g_n492 || !h) return h;
    lock492(); i = find492(h);
    if (i < 0) { UNLOCK492; return h; }
    r = g_v492[i].real;
    if (!r) {
        lstrcpyA(n, "\\\\.\\X:"); n[4] = g_v492[i].d;
        r = CreateFileA(n, g_v492[i].acc, g_v492[i].share, NULL, OPEN_EXISTING, g_v492[i].fl, NULL);
        if (r == INVALID_HANDLE_VALUE) r = NULL; else g_v492[i].real = r;
        rexsh_trace("volume: opened for data now", n, (DWORD)(ULONG_PTR)h, (DWORD)(ULONG_PTR)r);
    }
    UNLOCK492;
    return r;
}
void rexsh_vol_close(HANDLE h)
{
    int i; HANDLE r = NULL;
    if (!g_n492 || !h) return;
    lock492(); i = find492(h); if (i >= 0) { r = g_v492[i].real; g_v492[i].h = NULL; g_v492[i].real = NULL; InterlockedDecrement((LONG *)&g_n492); } UNLOCK492;
    if (r) CloseHandle(r);
}
/* the position is the program's handle's: over to the real one before (back = 0) a read or write, back after it */
int rexsh_vol_pos(HANDLE h, HANDLE real, int back)
{
    LONG hi = 0; DWORD lo, e = GetLastError(); HANDLE a = back ? real : h, b = back ? h : real; int ok;
    SetLastError(0); lo = SetFilePointer(a, 0, &hi, FILE_CURRENT); ok = lo != 0xFFFFFFFFUL || !GetLastError();
    if (ok) { SetLastError(0); lo = SetFilePointer(b, (LONG)lo, &hi, FILE_BEGIN); ok = lo != 0xFFFFFFFFUL || !GetLastError(); }
    if (ok) SetLastError(e);
    return ok;
}
