/*
 * shimapi400.c - RetroExtender shim, batch 400: a question asked hundreds of
 *                times for one picture
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Windows NT 3.x keeps the windows in another process (CSRSS): each
 * GetForegroundWindow sends it a message and waits for the answer, and the
 * two change places on the processor twice.  Later systems read the answer
 * from memory both share.  Emulators ask it for every key of every pad and
 * every picture ("is my window in front?"): Snes9x 1.63 on NT 3.1 spent about
 * half of its time in CSRSS and in going there and back (measured).
 *
 * The system is asked the first FEW times within one tick of the clock (10 to
 * 15 ms).  Who asks more often than that, and got the same answer each time,
 * gets it again until the tick ends.  Whoever changes the window in front
 * and looks at it afterwards does not come here so often.
 */
#include <windows.h>
#include "rex.h"
#include "rexlegacy.h"

#define FEW 6
static DWORD g_tick; static HWND g_front; static int g_same;

HWND WINAPI rex_GetForegroundWindow(void)
{
    DWORD t = GetTickCount(); HWND h;
    if (t == g_tick && g_same >= FEW) return g_front;
    h = GetForegroundWindow();
    if (t == g_tick && h == g_front) g_same++;
    else { g_same = 0; g_front = h; g_tick = t; }
    return h;
}
int rexsh_front_override(const char *name)
{
    DWORD v = GetVersion();
    return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3 && !rexl_ncmp(name, "GetForegroundWindow");
}
