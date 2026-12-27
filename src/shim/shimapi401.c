/*
 * shimapi401.c - RetroExtender shim, batch 401: the mouse in a full-screen
 *                mode that is not the screen's own
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * REXDX.DLL never changes the display mode: it shows the picture of the mode a
 * program has set enlarged or shrunk on the screen there is.  The mouse stayed
 * in the points of the screen: Plants vs. Zombies (800 x 600) on NT 3.1's VGA
 * display (640 x 480) held the plant a hand's breadth beside the pointer, and
 * the lower right part of the picture could not be reached at all (seen).
 *
 * While such a mode is played the program gets
 *   its mouse messages, GetMessagePos, GetCursorPos   in the points of its mode,
 *   SetCursorPos, ClipCursor, WindowFromPoint         take them,
 *   GetSystemMetrics (SM_CXSCREEN, SM_CYSCREEN), GetClientRect and
 *   GetWindowRect of the window that covers the screen   say the mode's size,
 * as after a real change of the mode.  A place the program has given the
 * pointer comes back exactly, or a game that puts it back to the middle for
 * every picture would turn on and on.  REX's own DLLs get the screen's.
 */
#include <windows.h>
#include "rex.h"
#include "rexlegacy.h"

int rexsh_knows_planes(const void *ra);                          /* shimapi261.c: is the caller one of REX's DLLs that draw? */

typedef struct { HWND w; int mw, mh; RECT r; } VIEW401;
static struct { int on; POINT real, mode; } g_put;                /* where the program put the pointer last */

/* 1: a mode of another size than its picture on the screen is played */
static int view401(VIEW401 *v)
{
    typedef BOOL (WINAPI *P)(HWND *, DWORD *, RECT *); static P f; DWORD m;
    if (!f) { HMODULE d = GetModuleHandleA("REXDX.DLL"); f = d ? (P)GetProcAddress(d, "RexDxView") : NULL; if (!f) return 0; }
    if (!f(&v->w, &m, &v->r)) return 0;
    v->mw = (int)LOWORD(m); v->mh = (int)HIWORD(m);
    if (v->mw <= 0 || v->mh <= 0 || v->r.right <= v->r.left || v->r.bottom <= v->r.top) return 0;
    return v->r.left || v->r.top || v->r.right != v->mw || v->r.bottom != v->mh;
}
static int scale401(int x, int from, int to) { int n = MulDiv(2 * x + 1, to, 2 * from); if ((double)n * 2 * from > (double)(2 * x + 1) * to) n--; return n; }      /* the middle of the point, rounded down */
static int within401(int x, int n) { return x < 0 ? 0 : x >= n ? n - 1 : x; }
static void in401(const VIEW401 *v, POINT *p)                     /* a point of the screen as one of the mode */
{
    if (g_put.on && p->x == g_put.real.x && p->y == g_put.real.y) { *p = g_put.mode; return; }
    p->x = within401(scale401(p->x - v->r.left, v->r.right - v->r.left, v->mw), v->mw);
    p->y = within401(scale401(p->y - v->r.top, v->r.bottom - v->r.top, v->mh), v->mh);
}
static void out401(const VIEW401 *v, POINT *p)                    /* ... and back */
{
    p->x = v->r.left + scale401(p->x, v->mw, v->r.right - v->r.left);
    p->y = v->r.top + scale401(p->y, v->mh, v->r.bottom - v->r.top);
}
/* for the other batches: 0 = nothing to do */
int rexsh_view_out(POINT *p) { VIEW401 v; POINT m = *p; if (!view401(&v)) { g_put.on = 0; return 0; } out401(&v, p); g_put.mode = m; g_put.real = *p; g_put.on = 1; return 1; }
int rexsh_view_rect(RECT *r) { VIEW401 v; POINT a, b; if (!view401(&v)) return 0; a.x = r->left; a.y = r->top; b.x = r->right; b.y = r->bottom; out401(&v, &a); out401(&v, &b); SetRect(r, a.x, a.y, b.x > a.x ? b.x : a.x + 1, b.y > a.y ? b.y : a.y + 1); return 1; }
/* a message the program has taken from its queue */
void rexsh_view_msg(MSG *m)
{
    VIEW401 v; POINT p, o; UINT k = m->message; int mouse = k >= 0x0200 && k <= 0x020E, nc = k >= 0x00A0 && k <= 0x00AD;
    if (!view401(&v)) return;
    if (mouse || nc) {
        p.x = (short)LOWORD(m->lParam); p.y = (short)HIWORD(m->lParam); o.x = o.y = 0;
        if (m->hwnd && (m->hwnd == v.w || IsChild(v.w, m->hwnd))) {
            if (mouse && k != 0x020A && k != 0x020E) { ClientToScreen(m->hwnd, &o); p.x += o.x; p.y += o.y; }      /* (the wheel's place and those of a frame are the screen's) */
            in401(&v, &p); p.x -= o.x; p.y -= o.y;
            m->lParam = MAKELPARAM((WORD)(short)p.x, (WORD)(short)p.y);
        }
    }
    in401(&v, &m->pt);
}
BOOL WINAPI rex_GetCursorPos(POINT *p)
{
    const void *ra = ((void *const *)&p)[-1]; BOOL r = GetCursorPos(p); VIEW401 v;
    if (r && p && view401(&v) && !rexsh_knows_planes(ra)) in401(&v, p);
    return r;
}
DWORD WINAPI rex_GetMessagePos(void)
{
    DWORD d = GetMessagePos(); VIEW401 v; POINT p;
    if (!view401(&v)) return d;
    p.x = (short)LOWORD(d); p.y = (short)HIWORD(d); in401(&v, &p);
    return (DWORD)MAKELONG((WORD)(short)p.x, (WORD)(short)p.y);
}
HWND WINAPI rex_WindowFromPoint(POINT p) { VIEW401 v; if (view401(&v)) out401(&v, &p); return WindowFromPoint(p); }
static BOOL size401(HWND w, RECT *r, BOOL ok, const void *ra)
{
    VIEW401 v;
    if (ok && r && w && view401(&v) && w == v.w && !rexsh_knows_planes(ra) && !IsIconic(w)) SetRect(r, 0, 0, v.mw, v.mh);
    return ok;
}
BOOL WINAPI rex_GetClientRect(HWND w, RECT *r) { const void *ra = ((void *const *)&w)[-1]; return size401(w, r, GetClientRect(w, r), ra); }
BOOL WINAPI rex_GetWindowRect(HWND w, RECT *r) { const void *ra = ((void *const *)&w)[-1]; return size401(w, r, GetWindowRect(w, r), ra); }
/* GetSystemMetrics (shimapi19.c): the size of the screen; 0 = the system's */
int rexsh_view_metric(int i, const void *ra)
{
    VIEW401 v;
    if ((i != SM_CXSCREEN && i != SM_CYSCREEN && i != SM_CXFULLSCREEN && i != SM_CYFULLSCREEN) || !view401(&v) || rexsh_knows_planes(ra)) return 0;
    return i == SM_CXSCREEN || i == SM_CXFULLSCREEN ? v.mw : v.mh;
}
