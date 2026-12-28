/*
 * shimapi383.c - RetroExtender shim, batch 383: multimedia timers that set an event
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * timeSetEvent(..., TIME_CALLBACK_EVENT_SET or _PULSE): the timer sets the
 * event whose handle stands in place of the procedure.  WINMM of Windows
 * NT 3.1 does not know the two flags and calls the handle: GoldWave 5.70 ended
 * with an access violation at address 214h, the number of its event (seen;
 * called from WINMM's timer thread).  Here a procedure of REXSHIM's is called,
 * which does what the flag says.
 *
 *   winmm     timeSetEvent (Windows NT 3.x)
 */
#include <windows.h>
#include <mmsystem.h>
#include "rex.h"
#include "shimhost.h"
#define REXAPI

#define EVENT_SET383   0x0010U
#define EVENT_PULSE383 0x0020U
#define KILL_SYNC383   0x0100U                     /* TIME_KILL_SYNCHRONOUS, Windows XP: timeKillEvent waits for the last call */

static void CALLBACK set383(UINT id, UINT msg, DWORD_PTR user, DWORD_PTR a, DWORD_PTR b) { (void)id; (void)msg; (void)a; (void)b; SetEvent((HANDLE)user); }
static void CALLBACK pulse383(UINT id, UINT msg, DWORD_PTR user, DWORD_PTR a, DWORD_PTR b) { (void)id; (void)msg; (void)a; (void)b; PulseEvent((HANDLE)user); }

REXAPI UINT WINAPI rex_timeSetEvent(UINT delay, UINT res, LPTIMECALLBACK proc, DWORD_PTR user, UINT fl)
{
    typedef UINT (WINAPI *P)(UINT, UINT, LPTIMECALLBACK, DWORD_PTR, UINT); static P f; DWORD v = GetVersion();
    if (!f) { HMODULE m = LoadLibraryA("WINMM.DLL"); f = m ? (P)GetProcAddress(m, "timeSetEvent") : NULL; if (!f) return 0; }
    if (!(v & 0x80000000UL) && LOBYTE(LOWORD(v)) < 4) {
        fl &= ~KILL_SYNC383;
        if (fl & (EVENT_SET383 | EVENT_PULSE383)) {
            user = (DWORD_PTR)proc; proc = (LPTIMECALLBACK)((fl & EVENT_SET383) ? set383 : pulse383);
            fl &= ~(EVENT_SET383 | EVENT_PULSE383);
        }
    }
    return f(delay, res, proc, user, fl);
}
