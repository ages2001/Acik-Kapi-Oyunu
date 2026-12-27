/*
 * shimapi364.c - REXSHIM batch 364: SendMessageTimeout without a place for the
 *                answer on Windows NT 3.x
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * A program that does not want the answer gives NULL.  NT 3.1's USER32 writes
 * it all the same, to address 0 (USER32+1E2CEh, read and seen: PowerPoint
 * 2007 sends WM_SETCURSOR so while a gallery loads, and ended there).
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"
#define REXAPI

REXAPI LRESULT WINAPI rex_SendMessageTimeoutW(HWND h, UINT m, WPARAM w, LPARAM l, UINT fl, UINT ms, DWORD *res) { DWORD r = 0; return SendMessageTimeoutW(h, m, w, l, fl, ms, res ? res : &r); }
REXAPI LRESULT WINAPI rex_SendMessageTimeoutA(HWND h, UINT m, WPARAM w, LPARAM l, UINT fl, UINT ms, DWORD *res) { DWORD r = 0; return SendMessageTimeoutA(h, m, w, l, fl, ms, res ? res : &r); }
