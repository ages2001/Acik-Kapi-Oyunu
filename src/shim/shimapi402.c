/*
 * shimapi402.c - RetroExtender shim, batch 402: a key that is down, as later
 *                systems say it
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Windows NT 3.1's GetKeyState answers 8000h or 8001h for a key that is down
 * (measured).  By the documentation only the highest bit counts, but Qt 5
 * asks for bit 7: the systems it was written for spread the bit over the upper
 * nine (FF80h, FF81h; Wine does the same).  In a Qt 5 program on NT 3.1 Shift,
 * Ctrl and Alt were never down: no Alt+F4, no Alt+letter (MultiMC, 86Box).
 * Bound on NT 3.5 and 3.51 too, where it changes nothing if they do it right.
 */
#include <windows.h>
#include "rex.h"

SHORT WINAPI rex_GetKeyState(int vk)
{
    SHORT r = GetKeyState(vk);
    return r < 0 ? (SHORT)(r | 0xFF80) : r;
}
