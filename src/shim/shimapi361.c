/*
 * shimapi361.c - REXSHIM batch 361: the caret's timer message on Windows NT 3.x
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * The blinking caret comes to a program as WM_SYSTIMER (118h), twice a second.
 * Its wParam is FFFFh on Windows 95 and since NT 4.0; Windows NT 3.1 gives
 * FFFFFFFFh (measured).  Programs know the number: Word 2007 takes "118h with
 * FFFFh" for nothing that happened, and any other message for one of the user's.
 * On NT 3.1 its idle time began anew with each blink, so that nothing was done
 * that waits for a pause - what was typed did not appear until another key came.
 *
 * GetMessage and PeekMessage give the later number, DispatchMessage gives the
 * system its own back (NT 3.x: src/common/rexfix.h).  They also put the mouse
 * into the points of a full-screen mode that REXDX plays (shimapi401.c).
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"
#include "../common/rexpeek.h"
#define REXAPI

#define SYSTIMER361 0x0118
void rexsh_view_msg(MSG *m);                                     /* shimapi401.c */
int rexsh_turn_in(UINT msg, DWORD *t); void rexsh_turn_out(DWORD t);     /* shimapi470.c */
void rexsh_layered_tick(void);                                   /* shimapi28.c */
static void later361(LPMSG m) { rexsh_layered_tick(); if (m) rexsh_view_msg(m); if (m && m->message == SYSTIMER361 && m->wParam == (WPARAM)0xFFFFFFFFUL) m->wParam = 0xFFFF; }
/* the kinds of messages in the high word (src/common/rexpeek.h): Windows 98 / 2000 know them */
static BOOL old_361(void) { static int is = -1; if (is < 0) { DWORD v = GetVersion(); int a = LOBYTE(LOWORD(v)), b = HIBYTE(LOWORD(v)); is = (v & 0x80000000UL) ? a == 4 && b < 10 : a < 5; } return is; }
REXAPI BOOL WINAPI rex_PeekMessageW(LPMSG m, HWND h, UINT a, UINT b, UINT f)
{
    BOOL r = m && (f & 0xFFFF0000UL) && old_361() ? rexpeek_qs(PeekMessageW, m, h, a, b, f) : PeekMessageW(m, h, a, b, f);
    if (r) later361(m);
    return r;
}
REXAPI BOOL WINAPI rex_PeekMessageA(LPMSG m, HWND h, UINT a, UINT b, UINT f)
{
    BOOL r = m && (f & 0xFFFF0000UL) && old_361() ? rexpeek_qs(PeekMessageA, m, h, a, b, f) : PeekMessageA(m, h, a, b, f);
    if (r) later361(m);
    return r;
}
REXAPI BOOL WINAPI rex_GetMessageW(LPMSG m, HWND h, UINT a, UINT b) { BOOL r = GetMessageW(m, h, a, b); if (r) later361(m); return r; }
REXAPI BOOL WINAPI rex_GetMessageA(LPMSG m, HWND h, UINT a, UINT b) { BOOL r = GetMessageA(m, h, a, b); if (r) later361(m); return r; }
static int nt3_361(void) { static int is = -1; if (is < 0) { DWORD v = GetVersion(); is = !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3; } return is; }
static const MSG *own361(const MSG *m, MSG *c)
{
    if (!m || m->message != SYSTIMER361 || m->wParam != 0xFFFF || !nt3_361()) return m;
    *c = *m; c->wParam = (WPARAM)0xFFFFFFFFUL;
    return c;
}
void rexsh_ctx_sent(const MSG *m);                               /* shimapi452.c: the right button in Windows' own controls */
REXAPI LRESULT WINAPI rex_DispatchMessageW(const MSG *m) { MSG c; DWORD t; int in = m && rexsh_turn_in(m->message, &t); LRESULT r = DispatchMessageW(own361(m, &c)); if (in) rexsh_turn_out(t); rexsh_ctx_sent(m); return r; }
REXAPI LRESULT WINAPI rex_DispatchMessageA(const MSG *m) { MSG c; DWORD t; int in = m && rexsh_turn_in(m->message, &t); LRESULT r = DispatchMessageA(own361(m, &c)); if (in) rexsh_turn_out(t); rexsh_ctx_sent(m); return r; }
