/*
 * shimapi189.c - RetroExtender shim: GetClipBox of a window that reaches over
 *                the edge of the screen, before Windows Vista
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Where every window is drawn on a surface of its own (desktop composition,
 * Windows Vista and later), the clip box of a window's DC is the whole client
 * area, also the part beyond the edge of the screen.  Older systems cut it at
 * the edge.  A maximized window has its frame outside the screen, and a program
 * that draws its own title bar has its client area begin there too.
 *
 * Measured on NT 3.1 with Firefox 115 ESR, maximized on 640x480: client area
 * 640x484 from y = -4, clip box (0,4)-(640,484).  cairo takes the box as the
 * size of the window's surface; Firefox compares that size with the size of the
 * area that changed (RenderCompositorSWGL::CommitMappedBuffer) and takes the
 * surface for a part of the window when both are the same: with rows 4 to 483
 * changed the whole picture was drawn 4 rows too high, and the last 4 rows of
 * the screen kept what was there before.
 *
 * So where the box ends at the edge of the screen and the window goes on
 * beyond, the box goes on to the window's end as well.  What is drawn there is
 * cut off by the system as before.  A box cut by another window, or by the
 * program's own clip region, stays as it is.
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"

#define REXAPI

static int old189(void) { static int is = -1; if (is < 0) is = LOBYTE(LOWORD(GetVersion())) < 6; return is; }

/* NT 3.1 says COMPLEXREGION for every box, an empty one included, and leaves
 * that as 0,0-0,0; elsewhere it is the DC's place of the bitmap's 0,0. */
int rexsh_region_kind(HDC dc, int t);                        /* shimapi17.c */
static int box189(HDC dc, LPRECT r)
{
    int t = GetClipBox(dc, r);
    if (t != COMPLEXREGION || !r) return t;
    if (r->right <= r->left || r->bottom <= r->top) { if (r->left == 0 && r->top == 0) DPtoLP(dc, (POINT *)r, 2); return NULLREGION; }
    return GetObjectType(dc) == OBJ_MEMDC ? rexsh_region_kind(dc, t) : t;      /* (of a window's visible part nothing is known) */
}
REXAPI int WINAPI rex_GetClipBox(HDC dc, LPRECT r)
{
    int t = box189(dc, r), sw, sh; HWND w; POINT o, a, b; RECT c, k;
    if (t == ERROR || t == NULLREGION || !r || !old189() || r->right <= r->left || r->bottom <= r->top) return t;
    if (GetObjectType(dc) != OBJ_DC || !(w = WindowFromDC(dc)) || (GetWindowLongA(w, GWL_STYLE) & WS_CHILD)) return t;
    if (GetMapMode(dc) != MM_TEXT || !GetWindowOrgEx(dc, &a) || !GetViewportOrgEx(dc, &b) || a.x != b.x || a.y != b.y) return t;
    if (!GetDCOrgEx(dc, &o) || !GetClientRect(w, &c)) return t;
    a.x = a.y = 0;
    if (!ClientToScreen(w, &a)) return t;
    if (o.x != a.x || o.y != a.y) {                       /* a DC of the whole window (GetWindowDC)? */
        if (!GetWindowRect(w, &k) || o.x != k.left || o.y != k.top) return t;
        c.right = k.right - k.left; c.bottom = k.bottom - k.top;
    }
    sw = GetSystemMetrics(SM_CXSCREEN); sh = GetSystemMetrics(SM_CYSCREEN);
    if (o.x < 0 && r->left == -o.x) r->left = 0;
    if (o.y < 0 && r->top == -o.y) r->top = 0;
    if (r->right < c.right && r->right + o.x == sw) r->right = c.right;
    if (r->bottom < c.bottom && r->bottom + o.y == sh) r->bottom = c.bottom;
    return t;
}

/* rexhost.h's twin */
int rexsh_clipbox_override(const char *n) { return n[0] == 'G' && old189() && !rexl_ncmp(n, "GetClipBox"); }
