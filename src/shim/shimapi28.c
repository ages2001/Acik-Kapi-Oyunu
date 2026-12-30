/*
 * shimapi28.c - RetroExtender shim: layered windows before Windows 2000
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * UpdateLayeredWindow (Windows 2000) hands the system a 32-bit picture with
 * an alpha channel; the system keeps it and blends it over whatever is
 * behind the window.  Programs draw their see-through popups that way -
 * every Firefox menu, panel, doorhanger and tooltip is such a window, and
 * without the function they stayed unpainted rectangles.
 *
 * Windows NT 3.x / 4.0 and Windows 95 / 98 / ME have ordinary windows only.
 * On those hosts REXSHIM does what the system would:
 *
 *   - it keeps the picture the program handed over (so the window can be
 *     shown, uncovered or moved without the program drawing again);
 *   - it keeps the *backdrop*: the screen content of the window's rectangle,
 *     taken while the window is not there - just before it is shown, and for
 *     the newly covered part just before it is moved or resized.  The window
 *     is subclassed for that (WM_WINDOWPOSCHANGING / WM_SHOWWINDOW);
 *   - it blends picture over backdrop (premultiplied alpha, constant alpha,
 *     colour key or opaque, as the call says) and draws the result on the
 *     window, again after every WM_PAINT.
 *
 * What an ordinary window cannot do, stated plainly: the backdrop is a
 * snapshot.  What the windows behind draw under the popup later is not to be
 * had.  But most see-through parts are an edge - round corners, a shadow - and
 * what lies next to the window can be looked at: while it is on the screen, the
 * line of pixels around it is compared with the last one (four times a second),
 * and where it has changed the edge of the backdrop is made of the new pixel
 * beside it.  (Chrome 159 shows its first bubble before its window has drawn
 * anything: the edge kept what had been there before Chrome.)  A see-through
 * part further inside than EDGE28 keeps the old content until the popup is shown
 * again.  Mouse clicks on fully transparent parts go to the
 * popup, not through it.
 *
 * SetLayeredWindowAttributes is about an ordinary window that paints itself:
 *   - a colour key: after the window painted, its pixels of that colour are
 *     put back to the backdrop (shaped splash screens and skins; controls in
 *     the window paint on their own and are not looked at);
 *   - one alpha for the whole window: below 16 the window is not drawn at all
 *     and the screen behind stays - programs keep windows at 0 to catch the
 *     mouse, and fade windows in from 0; from 16 up it is drawn solid, as
 *     Windows itself does in display modes that cannot blend.
 *
 * SetWindowRgn (Windows NT 3.51, 95) cuts a window to a shape: round corners,
 * skins, balloons.  Windows NT 3.1 and 3.5 know rectangles only, so the shape
 * is made the same way: after everything that paints the window or its frame,
 * what lies outside of the region gets the backdrop again, and the mouse falls
 * through there to the program's other windows (WM_NCHITTEST: HTTRANSPARENT).
 * A child window has its parent for a backdrop: the parent is asked to erase
 * those parts (WM_ERASEBKGND), as the common controls do for their corners.
 *
 *   user32    UpdateLayeredWindow SetLayeredWindowAttributes
 *             GetLayeredWindowAttributes
 *             SetWindowRgn GetWindowRgn GetWindowRgnBox
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
LRESULT WINAPI rex_CallWindowProcA(WNDPROC, HWND, UINT, WPARAM, LPARAM); LRESULT WINAPI rex_CallWindowProcW(WNDPROC, HWND, UINT, WPARAM, LPARAM);      /* shimapi80.c: a DC goes with the message on NT 3.x */

#ifndef REXAPI
#define REXAPI
#endif

#define ULW_COLORKEY28 1
#define ULW_ALPHA28    2
#define ULW_OPAQUE28   4
#ifndef SWP_NOCOPYBITS
#define SWP_NOCOPYBITS 0x0100
#endif

#ifdef _WIN64
#define SETPROC28(h, wide, fn) ((wide) ? SetWindowLongPtrW(h, GWLP_WNDPROC, (LONG_PTR)(fn)) : SetWindowLongPtrA(h, GWLP_WNDPROC, (LONG_PTR)(fn)))
#else
#define SETPROC28(h, wide, fn) ((LONG_PTR)((wide) ? SetWindowLongW(h, -4 /* GWL_WNDPROC */, (LONG)(fn)) : SetWindowLongA(h, -4, (LONG)(fn))))
#endif

int rexsh_dib_bits(HDC dc, BYTE **bits, int *w, int *h, int *bpp, DWORD *stride, int *topdown);   /* shimapi17.c */

typedef struct {
    HWND h;
    WNDPROC old; int wide;
    int x, y, w, hgt;           /* screen rectangle the buffers are for */
    BYTE *back;                 /* backdrop, 24-bit bottom-up DIB rows, or NULL */
    DWORD *pic; int pw, ph;     /* the program's picture, top-down BGRA, as handed over */
    BYTE mode, calpha; COLORREF key; BYTE peralpha, shade, wanted;     /* shade: a shadow only, kept out of sight; wanted: the program wants it shown */
    BYTE attr, aalpha; COLORREF akey; DWORD aflags;            /* SetLayeredWindowAttributes: set, its values */
    HRGN rgn; int child;                                       /* SetWindowRgn: the shape, from the window's corner */
    DWORD *ring; int rw, rh; int timer;                        /* the pixels around the window: w above, w below, h left, h right */
    int calm; DWORD seen;       /* looks at the edge without a change, and the last one */
} LW28;
#define EDGE28 24
#define TIMER28 0x52584C57UL
int WINAPI rex_SetDIBitsToDevice(HDC dc, int xd, int yd, DWORD w, DWORD h, int xs, int ys, UINT start, UINT lines, const VOID *bits, const BITMAPINFO *bi, UINT use);   /* shimapi17.c: with REX's colours on displays of few */
#define LWA_COLORKEY28 1
#define LWA_ALPHA28    2
#define UNSEEN28(e) ((e)->attr && ((e)->aflags & LWA_ALPHA28) && (e)->aalpha < 16)

#define LW_MAX 128
static LW28 g_lw[LW_MAX];
static CRITICAL_SECTION g_lwcs; static LONG g_lwcsi;
static void lock28(void) { rexl_cs_once(&g_lwcsi, &g_lwcs); EnterCriticalSection(&g_lwcs); }
#define unlock28() LeaveCriticalSection(&g_lwcs)

static DWORD stride24(int w) { return ((DWORD)w * 3 + 3) & ~3UL; }

static LW28 *find28(HWND h, int make)
{
    int i; LW28 *fr = NULL;
    for (i = 0; i < LW_MAX; i++) {
        if (g_lw[i].h == h) return &g_lw[i];
        if (!g_lw[i].h && !fr) fr = &g_lw[i];
    }
    if (!make || !fr) return NULL;
    ZeroMemory(fr, sizeof *fr);
    fr->h = h;
    return fr;
}

static void free28(LW28 *e)
{
    if (e->back) HeapFree(GetProcessHeap(), 0, e->back);
    if (e->pic) HeapFree(GetProcessHeap(), 0, e->pic);
    if (e->rgn) DeleteObject(e->rgn);
    if (e->ring) HeapFree(GetProcessHeap(), 0, e->ring);
    ZeroMemory(e, sizeof *e);
}

static void bih24(BITMAPINFOHEADER *bi, int w, int h)
{
    ZeroMemory(bi, sizeof *bi);
    bi->biSize = sizeof *bi; bi->biWidth = w; bi->biHeight = h; bi->biPlanes = 1;
    bi->biBitCount = 24; bi->biCompression = BI_RGB;
}

/* the screen's content of a rectangle as 24-bit bottom-up rows (caller frees) */
static BYTE *grab28(int x, int y, int w, int h)
{
    HDC sc, mem; HBITMAP bm; HGDIOBJ ob; BITMAPINFOHEADER bi; BYTE *out;
    if (w <= 0 || h <= 0) return NULL;
    out = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, stride24(w) * (DWORD)h);
    if (!out) return NULL;
    sc = GetDC(NULL);
    mem = CreateCompatibleDC(sc);
    bm = CreateCompatibleBitmap(sc, w, h);
    if (mem && bm) {
        ob = SelectObject(mem, bm);
        BitBlt(mem, 0, 0, w, h, sc, x, y, SRCCOPY);
        SelectObject(mem, ob);
        bih24(&bi, w, h);
        GetDIBits(sc, bm, 0, (UINT)h, out, (BITMAPINFO *)&bi, DIB_RGB_COLORS);
    }
    if (bm) DeleteObject(bm);
    if (mem) DeleteDC(mem);
    ReleaseDC(NULL, sc);
    return out;
}

/* the line of pixels around a rectangle of the screen: above, below, left, right; NONE28 where the screen ends */
#define NONE28 0xFFFFFFFFUL
static DWORD *ring28(int x, int y, int w, int h)
{
    int k, i, cx = GetSystemMetrics(SM_CXSCREEN), cy = GetSystemMetrics(SM_CYSCREEN); DWORD *r, *o; BYTE *b; RECT q[4];
    if (w <= 0 || h <= 0 || (r = (DWORD *)HeapAlloc(GetProcessHeap(), 0, (DWORD)(w + h) * 2 * sizeof(DWORD))) == NULL) return NULL;
    SetRect(&q[0], x, y - 1, x + w, y); SetRect(&q[1], x, y + h, x + w, y + h + 1); SetRect(&q[2], x - 1, y, x, y + h); SetRect(&q[3], x + w, y, x + w + 1, y + h);
    for (k = 0, o = r; k < 4; k++) {
        int bw = q[k].right - q[k].left, bh = q[k].bottom - q[k].top, n = k < 2 ? w : h;
        b = (k == 0 && y < 1) || (k == 1 && y + h >= cy) || (k == 2 && x < 1) || (k == 3 && x + w >= cx) ? NULL : grab28(q[k].left, q[k].top, bw, bh);
        for (i = 0; i < n; i++) {
            const BYTE *s = !b ? NULL : k < 2 ? b + i * 3 : b + (DWORD)(bh - 1 - i) * stride24(1);
            int px = k < 2 ? x + i : 0, py = k < 2 ? 0 : y + i;
            *o++ = !s || px < 0 || px >= cx || py < 0 || py >= cy ? NONE28 : s[0] | (DWORD)s[1] << 8 | (DWORD)s[2] << 16;
        }
        if (b) HeapFree(GetProcessHeap(), 0, b);
    }
    return r;
}
/* a pixel of a side of the line around the window, for the edge.  Where writing runs along there (many changes in a few
 * pixels) its background is taken: the letters came out as long strokes */
static DWORD plain28(const DWORD *s, int n, int at)
{
    int a = at < 12 ? 0 : at - 12, b = at + 12 < n ? at + 12 : n - 1, i, k, c = 0, best = 0; DWORD r = s[at];
    for (i = a + 1; i <= b; i++) if (s[i] != s[i - 1]) c++;
    if (c < 5) return r;
    for (i = a; i <= b; i++) { for (k = a, c = 0; k <= b; k++) if (s[k] == s[i]) c++; if (c > best && s[i] != NONE28) { best = c; r = s[i]; } }
    return r;
}
/* what is beside the window has changed: the edge of the backdrop follows, pixel by pixel.  1: something did */
static int edge28(LW28 *e)
{
    DWORD *n; int w = e->w, h = e->hgt, x, y, any = 0; RECT oc; HWND ow = GetWindow(e->h, GW_OWNER);
    /* a pixel over the owner's client area is made of one from there, not of the owner's frame or of what is beyond it */
    SetRectEmpty(&oc);
    if (ow && IsWindowVisible(ow) && GetClientRect(ow, &oc)) { MapWindowPoints(ow, NULL, (POINT *)&oc, 2); OffsetRect(&oc, -e->x, -e->y); }
#define IN28(px, py) ((px) >= oc.left && (px) < oc.right && (py) >= oc.top && (py) < oc.bottom)
    if (!e->back || !(n = ring28(e->x, e->y, w, h))) return 0;
    if (e->ring && e->rw == w && e->rh == h && memcmp(n, e->ring, (DWORD)(w + h) * 2 * sizeof(DWORD))) {
        for (y = 0; y < h; y++) for (x = 0; x < w; x++) {
            int d[4], i[4], q[4], k, m = -1, in = IN28(x, y); BYTE *p;
            if (x >= EDGE28 && x < w - EDGE28 && y >= EDGE28 && y < h - EDGE28) { x = w - EDGE28 - 1; continue; }
            d[0] = y; i[0] = x; d[1] = h - 1 - y; i[1] = w + x; d[2] = x; i[2] = 2 * w + y; d[3] = w - 1 - x; i[3] = 2 * w + h + y;
            q[0] = IN28(x, -1); q[1] = IN28(x, h); q[2] = IN28(-1, y); q[3] = IN28(w, y);
            for (k = 0; k < 4; k++) if (n[i[k]] != NONE28 && q[k] == in && (m < 0 || d[k] < d[m])) m = k;         /* the nearest pixel outside */
            p = e->back + (DWORD)(h - 1 - y) * stride24(w) + (DWORD)x * 3;
            if (m < 0 || d[m] >= EDGE28) {               /* none near: the one in its row or column that had the same colour before */
                DWORD was = p[0] | (DWORD)p[1] << 8 | (DWORD)p[2] << 16;
                for (m = -1, k = 0; k < 4; k++) if (n[i[k]] != NONE28 && q[k] == in && e->ring[i[k]] == was && (m < 0 || d[k] < d[m])) m = k;
            }
            if (m < 0 || n[i[m]] == e->ring[i[m]]) continue;
            { DWORD c = plain28(n + (m < 2 ? m * w : 2 * w + (m - 2) * h), m < 2 ? w : h, m < 2 ? x : y); p[0] = (BYTE)c; p[1] = (BYTE)(c >> 8); p[2] = (BYTE)(c >> 16); any = 1; }
        }
    }
    if (e->ring) HeapFree(GetProcessHeap(), 0, e->ring);
    e->ring = n; e->rw = w; e->rh = h;
    return any;
}
#undef IN28
static LONG g_watch28;                                          /* a window has such a timer */
static void watch28(LW28 *e) { if (!e->timer) { e->timer = SetTimer(e->h, TIMER28, 250, NULL) != 0; g_watch28 = 1; } }

/* a backdrop for the rectangle the window is about to take.  hidden = the
 * window is not on screen, so the screen is the backdrop; else the part the
 * window covers now comes from the backdrop we hold */
static void backdrop28(LW28 *e, int x, int y, int w, int h, int hidden)
{
    /* the line around it first: what is drawn between the two looks is seen as a change then (Chrome's window went from
     * black to white just there, its first bubble kept a black edge) */
    DWORD *ring; BYTE *nb; RECT was;
    if (!hidden && e->back && GetWindowRect(e->h, &was) && was.left == e->x && was.top == e->y && was.right - was.left == e->w && was.bottom - was.top == e->hgt) edge28(e);     /* still at the old place: bring it up to date */
    ring = ring28(x, y, w, h); nb = grab28(x, y, w, h);
    if (nb && !hidden && e->back) {
        int ix0 = x > e->x ? x : e->x, iy0 = y > e->y ? y : e->y;
        int ix1 = (x + w < e->x + e->w) ? x + w : e->x + e->w;
        int iy1 = (y + h < e->y + e->hgt) ? y + h : e->y + e->hgt;
        int yy;
        for (yy = iy0; yy < iy1; yy++) {
            BYTE *d = nb + (DWORD)(h - 1 - (yy - y)) * stride24(w) + (DWORD)(ix0 - x) * 3;
            BYTE *s = e->back + (DWORD)(e->hgt - 1 - (yy - e->y)) * stride24(e->w) + (DWORD)(ix0 - e->x) * 3;
            if (ix1 > ix0) CopyMemory(d, s, (DWORD)(ix1 - ix0) * 3);
        }
    }
    if (e->back) HeapFree(GetProcessHeap(), 0, e->back);
    e->back = nb; e->x = x; e->y = y; e->w = w; e->hgt = h;
    if (e->ring) HeapFree(GetProcessHeap(), 0, e->ring);
    if (!nb && ring) { HeapFree(GetProcessHeap(), 0, ring); ring = NULL; }
    if (ring && !hidden) {
        /* A window that is there already moved or changed its size: what is under it is taken over from before, and may be
         * older than what is beside it (Chrome's bubble grew while its window was painted for the first time, and kept the
         * black edge).  Its own border is what the next look compares with, then. */
        int i;
        for (i = 0; i < (w + h) * 2; i++) {
            int px = i < 2 * w ? i % w : i < 2 * w + h ? 0 : w - 1, py = i < w ? 0 : i < 2 * w ? h - 1 : (i - 2 * w) % h; const BYTE *c = nb + (DWORD)(h - 1 - py) * stride24(w) + (DWORD)px * 3;
            if (ring[i] != NONE28) ring[i] = c[0] | (DWORD)c[1] << 8 | (DWORD)c[2] << 16;
        }
    }
    e->ring = ring; e->rw = w; e->rh = h;
}

/* blend the kept picture over the backdrop and draw it on the window */
static void present28(LW28 *e)
{
    RECT wr; int w, h, x, y; BYTE *out; DWORD st; HDC dc; BITMAPINFOHEADER bi;
    if (!e->pic || !IsWindowVisible(e->h) || !GetWindowRect(e->h, &wr)) return;
    w = wr.right - wr.left; h = wr.bottom - wr.top;
    if (w <= 0 || h <= 0) return;
    if (!e->back || e->x != wr.left || e->y != wr.top || e->w != w || e->hgt != h)
        backdrop28(e, wr.left, wr.top, w, h, e->back == NULL);
    if (!e->back) return;
    st = stride24(w);
    out = (BYTE *)HeapAlloc(GetProcessHeap(), 0, st * (DWORD)h);
    if (!out) return;
    CopyMemory(out, e->back, st * (DWORD)h);
    for (y = 0; y < h && y < e->ph; y++) {
        BYTE *d = out + (DWORD)(h - 1 - y) * st;
        const DWORD *s = e->pic + (DWORD)y * (DWORD)e->pw;
        int n = w < e->pw ? w : e->pw;
        for (x = 0; x < n; x++, d += 3) {
            DWORD p = s[x];
            UINT b = p & 0xFF, g = (p >> 8) & 0xFF, r = (p >> 16) & 0xFF, a = p >> 24;
            if (e->mode == ULW_COLORKEY28) {
                if ((p & 0x00FFFFFFUL) == (((DWORD)GetRValue(e->key) << 16) | ((DWORD)GetGValue(e->key) << 8) | GetBValue(e->key))) continue;
                a = 255;
            } else if (e->mode != ULW_ALPHA28 || !e->peralpha) a = 255;
            else if (b > a || g > a || r > a) { if (b > a) b = a; if (g > a) g = a; if (r > a) r = a; }   /* not premultiplied: clamp */
            if (e->mode == ULW_ALPHA28 && e->calpha != 255) {
                b = b * e->calpha / 255; g = g * e->calpha / 255; r = r * e->calpha / 255; a = a * e->calpha / 255;
            }
            if (a == 255) { d[0] = (BYTE)b; d[1] = (BYTE)g; d[2] = (BYTE)r; }
            else if (a || b || g || r) {
                UINT ia = 255 - a;
                d[0] = (BYTE)(b + d[0] * ia / 255); d[1] = (BYTE)(g + d[1] * ia / 255); d[2] = (BYTE)(r + d[2] * ia / 255);
            }
        }
    }
    dc = GetWindowDC(e->h);
    if (dc) {
        bih24(&bi, w, h);
        rex_SetDIBitsToDevice(dc, 0, 0, (DWORD)w, (DWORD)h, 0, 0, 0, (UINT)h, out, (BITMAPINFO *)&bi, DIB_RGB_COLORS);
        ReleaseDC(e->h, dc);
    }
    HeapFree(GetProcessHeap(), 0, out);
    if (e->mode == ULW_COLORKEY28 || (e->mode == ULW_ALPHA28 && (e->peralpha || e->calpha != 255))) watch28(e);
}

/* the backdrop on the window: all of it, or where the window has its key colour */
static void attr28(LW28 *e, int whole)
{
    RECT wr; int w, h, x, y, any = 0; BYTE *cur; DWORD st; HDC dc; BITMAPINFOHEADER bi; COLORREF k; BYTE kb, kg, kr;
    if (!e->attr || !IsWindowVisible(e->h) || !GetWindowRect(e->h, &wr)) return;
    if (!whole && !(e->aflags & LWA_COLORKEY28)) return;
    w = wr.right - wr.left; h = wr.bottom - wr.top;
    if (w <= 0 || h <= 0 || !e->back || e->x != wr.left || e->y != wr.top || e->w != w || e->hgt != h) return;      /* no backdrop of this place */
    if ((dc = GetWindowDC(e->h)) == NULL) return;
    st = stride24(w); bih24(&bi, w, h);
    if (whole) rex_SetDIBitsToDevice(dc, 0, 0, (DWORD)w, (DWORD)h, 0, 0, 0, (UINT)h, e->back, (BITMAPINFO *)&bi, DIB_RGB_COLORS);
    else if ((cur = grab28(wr.left, wr.top, w, h)) != NULL) {
        k = GetNearestColor(dc, e->akey); if (k == CLR_INVALID) k = e->akey;
        kb = GetBValue(k); kg = GetGValue(k); kr = GetRValue(k);
        for (y = 0; y < h; y++) {
            BYTE *d = cur + (DWORD)y * st; const BYTE *b = e->back + (DWORD)y * st;
            for (x = 0; x < w; x++, d += 3, b += 3) if (d[0] == kb && d[1] == kg && d[2] == kr) { d[0] = b[0]; d[1] = b[1]; d[2] = b[2]; any = 1; }
        }
        if (any) rex_SetDIBitsToDevice(dc, 0, 0, (DWORD)w, (DWORD)h, 0, 0, 0, (UINT)h, cur, (BITMAPINFO *)&bi, DIB_RGB_COLORS);
        HeapFree(GetProcessHeap(), 0, cur);
    }
    ReleaseDC(e->h, dc);
    watch28(e);
}

/* ---- a shape --------------------------------------------------------------- */
/* A parent that paints its background in WM_PAINT does nothing when it is asked to erase (the window of Google's updater
 * had black corners round its buttons).  So each quarter gets the colour the parent has beside that corner first; one
 * that does erase paints over it. */
static void corner28(HDC dc, HRGN out, HWND par, int px, int py, int w, int h)
{
    HDC pd = GetDC(par); int k;
    if (!pd) return;
    for (k = 0; k < 4; k++) {
        int r = k & 1, b = k >> 1; COLORREF c = GetPixel(pd, r ? px + w : px - 1, b ? py + h : py - 1); HRGN q; HBRUSH br;
        if (c == CLR_INVALID) continue;
        q = CreateRectRgn(r ? w / 2 : 0, b ? h / 2 : 0, r ? w : w / 2, b ? h : h / 2); br = CreateSolidBrush(c);
        if (q && br && CombineRgn(q, q, out, RGN_AND) != NULLREGION) FillRgn(dc, q, br);
        if (q) DeleteObject(q);
        if (br) DeleteObject(br);
    }
    ReleaseDC(par, pd);
}
/* What lies outside of the region gets what is behind the window.  The parent
 * of a child is asked with the lock given back: its procedure may do anything. */
static void shape28(HWND h)
{
    LW28 *e; RECT wr; int w, x, k, child = 0; HRGN out; HDC dc; BITMAPINFOHEADER bi; HWND par;
    lock28();
    e = find28(h, 0);
    if (!e || !e->rgn || !IsWindowVisible(h) || !GetWindowRect(h, &wr) || (w = wr.right - wr.left) <= 0 || (x = wr.bottom - wr.top) <= 0) { unlock28(); return; }
    out = CreateRectRgn(0, 0, w, x);
    if (!out || CombineRgn(out, out, e->rgn, RGN_DIFF) <= NULLREGION) {                       /* (ERROR leaves all of the window in it) */ unlock28(); if (out) DeleteObject(out); return; }
    child = e->child;
    dc = GetDCEx(h, NULL, DCX_WINDOW | DCX_CACHE);             /* (its children, too, end at the shape) */
    if (dc && !child && e->back && e->x == wr.left && e->y == wr.top && e->w == w && e->hgt == x) {
        SelectClipRgn(dc, out); bih24(&bi, w, x);
        rex_SetDIBitsToDevice(dc, 0, 0, (DWORD)w, (DWORD)x, 0, 0, 0, (UINT)x, e->back, (BITMAPINFO *)&bi, DIB_RGB_COLORS);
        SelectClipRgn(dc, NULL); watch28(e);
    }
    unlock28();
    if (dc && child && (par = GetParent(h)) != NULL) {
        POINT o; o.x = wr.left; o.y = wr.top; ScreenToClient(par, &o);
        corner28(dc, out, par, o.x, o.y, w, x);
        k = SaveDC(dc);
        if (k) { SelectClipRgn(dc, out); SetWindowOrgEx(dc, o.x, o.y, NULL); SetBrushOrgEx(dc, -o.x & 7, -o.y & 7, NULL); SendMessageA(par, WM_ERASEBKGND, (WPARAM)dc, 0); RestoreDC(dc, k); }
    }
    if (dc) ReleaseDC(h, dc);
    DeleteObject(out);
}
static int hit28(HWND h, LPARAM lp)                            /* 1: the point is on the window, not beside its shape */
{
    LW28 *e; RECT wr; int r = 1;
    lock28(); e = find28(h, 0);
    if (e && e->rgn && GetWindowRect(h, &wr)) r = PtInRegion(e->rgn, (short)LOWORD(lp) - wr.left, (short)HIWORD(lp) - wr.top);
    unlock28();
    return r;
}

static LRESULT CALLBACK proc28(HWND h, UINT m, WPARAM wp, LPARAM lp);
/* A program that always has other messages never comes to WM_TIMER, which is only there when the queue is empty (Chrome
 * while it draws its waiting wheel: the bubble's edge stayed black for minutes).  So the message loop looks after it, too
 * (shimapi361.c, after each message). */
void rexsh_layered_tick(void)
{
    static DWORD last; DWORD t; HWND w[8]; int i, n = 0; DWORD me;
    if (!g_watch28 || (t = GetTickCount()) - last < 400) return;
    last = t; me = GetCurrentThreadId();
    lock28();
    for (i = 0; i < LW_MAX && n < 8; i++) if (g_lw[i].h && g_lw[i].timer && GetWindowThreadProcessId(g_lw[i].h, NULL) == me) w[n++] = g_lw[i].h;
    unlock28();
    for (i = 0; i < n; i++) proc28(w[i], WM_TIMER, TIMER28, 0);
}
static LRESULT CALLBACK proc28(HWND h, UINT m, WPARAM wp, LPARAM lp)
{
    LW28 *e; WNDPROC old = NULL; int wide = 0, shaped = 0; LRESULT r;
    if (m == WM_NCHITTEST && !hit28(h, lp)) return HTTRANSPARENT;
    if (m == WM_TIMER && wp == TIMER28) {
        int sh = 0, any; DWORD now = GetTickCount();
        lock28(); e = find28(h, 0);
        if (e && !IsWindowVisible(h)) { KillTimer(h, TIMER28); e->timer = 0; }
        else if (e && (e->calm < 8 || now - e->seen >= 1600) && (any = edge28(e), e->seen = GetTickCount(), e->calm = any ? 0 : e->calm + (e->calm < 8), any)) {      /* (nothing new eight times: looked at less often) */
            if (e->attr) attr28(e, UNSEEN28(e)); else if (e->pic) present28(e); sh = e->rgn != NULL; }
        unlock28();
        if (sh) shape28(h);
        return 0;
    }
    lock28();
    e = find28(h, 0);
    if (e) { old = e->old; wide = e->wide; shaped = e->rgn != NULL; }
    if (e && m == WM_WINDOWPOSCHANGING && lp) {
        WINDOWPOS *p = (WINDOWPOS *)lp; RECT wr; int vis = IsWindowVisible(h);
        if (e->shade) {                               /* a shadow: the wish is kept, the window stays out of sight */
            if (p->flags & SWP_SHOWWINDOW) { e->wanted = 1; p->flags &= ~SWP_SHOWWINDOW; }
            else if ((p->flags & SWP_HIDEWINDOW) && !vis) e->wanted = 0;
        }
        if (GetWindowRect(h, &wr)) {
            int nx = (p->flags & SWP_NOMOVE) ? wr.left : p->x, ny = (p->flags & SWP_NOMOVE) ? wr.top : p->y;
            int nw = (p->flags & SWP_NOSIZE) ? wr.right - wr.left : p->cx, nh = (p->flags & SWP_NOSIZE) ? wr.bottom - wr.top : p->cy;
            if (!vis && (p->flags & SWP_SHOWWINDOW)) backdrop28(e, nx, ny, nw, nh, 1);
            else if (vis && !(p->flags & SWP_HIDEWINDOW) &&
                     (nx != wr.left || ny != wr.top || nw != wr.right - wr.left || nh != wr.bottom - wr.top)) {
                if (!e->back) backdrop28(e, wr.left, wr.top, wr.right - wr.left, wr.bottom - wr.top, 1);
                backdrop28(e, nx, ny, nw, nh, 0);
                p->flags |= SWP_NOCOPYBITS;          /* the old picture is not the new place's content */
            }
        }
    } else if (e && m == WM_SHOWWINDOW && wp && !IsWindowVisible(h)) {
        RECT wr;
        if (GetWindowRect(h, &wr)) backdrop28(e, wr.left, wr.top, wr.right - wr.left, wr.bottom - wr.top, 1);
    }
    if (e && UNSEEN28(e)) {                           /* alpha 0: nothing of it is drawn */
        if (m == WM_PAINT) { unlock28(); ValidateRect(h, NULL); return 0; }
        if (m == WM_ERASEBKGND) { unlock28(); return 1; }
        if (m == WM_NCPAINT) { unlock28(); return 0; }
        if (m == WM_NCACTIVATE) { unlock28(); return TRUE; }
    }
    unlock28();
    if (!old) return wide ? DefWindowProcW(h, m, wp, lp) : DefWindowProcA(h, m, wp, lp);
    if (m == WM_NCDESTROY) {
        lock28();
        e = find28(h, 0);
        if (e) {
            SETPROC28(h, wide, old);
            free28(e);
        }
        unlock28();
        return wide ? rex_CallWindowProcW(old, h, m, wp, lp) : rex_CallWindowProcA(old, h, m, wp, lp);
    }
    r = wide ? rex_CallWindowProcW(old, h, m, wp, lp) : rex_CallWindowProcA(old, h, m, wp, lp);
    if (m == WM_PAINT || (m == WM_WINDOWPOSCHANGED && lp && (((WINDOWPOS *)lp)->flags & SWP_SHOWWINDOW)) ||
        (m == WM_SHOWWINDOW && wp)) {
        lock28();
        e = find28(h, 0);
        if (e && e->attr) attr28(e, 0);
        else if (e) present28(e);
        unlock28();
    }
    if (shaped && (m == WM_PAINT || m == WM_NCPAINT || m == WM_NCACTIVATE || m == WM_SETTEXT || m == WM_ERASEBKGND || m == WM_WINDOWPOSCHANGED || (m == WM_SHOWWINDOW && wp))) shape28(h);
    return r;
}

/* the window's entry, its procedure ours from now on (in the lock) */
static LW28 *take28(HWND h)
{
    LW28 *e = find28(h, 1);
    if (!e) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return NULL; }
    if (!e->old) {
        e->wide = !(GetVersion() & 0x80000000UL) && IsWindowUnicode(h);
        e->old = (WNDPROC)SETPROC28(h, e->wide, proc28);
        if (!e->old) { free28(e); SetLastError(ERROR_ACCESS_DENIED); return NULL; }
    }
    return e;
}
/* A program asks for its window's procedure or sets another: it is told and
 * changes its own one, behind this layer's.  Delphi frees what GetWindowLong
 * answers when it ends a window (HxD ended with an access violation: it was
 * proc28).  1: *INNER is the program's procedure; with SET, NW took its place. */
int rexsh_layer_proc(HWND h, int wide, int set, ULONG_PTR nw, ULONG_PTR *inner)
{
#ifdef _WIN64
    (void)h; (void)wide; (void)set; (void)nw; (void)inner; return 0;
#else
    LW28 *e; int i, any = 0, r = 0;
    for (i = 0; i < LW_MAX && !any; i++) any = g_lw[i].h == h;
    if (!any || !h) return 0;
    lock28(); e = find28(h, 0);
    if (e && e->old && !e->wide == !wide && (wide ? GetWindowLongW(h, -4) : GetWindowLongA(h, -4)) == (LONG)proc28) {
        r = 1; *inner = (ULONG_PTR)e->old; if (set) e->old = (WNDPROC)nw;
    }
    unlock28();
    return r;
#endif
}
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
static void note28(HWND h, HRGN r)                             /* the trace: the window, its place, the shape's box */
{
    char t[120]; RECT w, b; DWORD e = GetLastError(); int k = 0;
    SetRectEmpty(&w); SetRectEmpty(&b); GetWindowRect(h, &w); if (r) k = GetRgnBox(r, &b);
    wsprintfA(t, "%ld,%ld,%ld,%ld shape %ld,%ld,%ld,%ld", w.left, w.top, w.right, w.bottom, b.left, b.top, b.right, b.bottom); rexsh_trace("SetWindowRgn: window, its shape", t, (DWORD)(ULONG_PTR)h, (DWORD)k); SetLastError(e);
}
REXAPI int WINAPI rex_SetWindowRgn(HWND h, HRGN r, BOOL redraw)
{
    typedef int (WINAPI *P)(HWND, HRGN, BOOL); P n = (P)GetProcAddress(GetModuleHandleA("USER32.DLL"), "SetWindowRgn"); LW28 *e; DWORD pid = 0; HRGN was, own = NULL; RECT wr, in; int vis, need = 0;
    if (n) return n(h, r, redraw);
    if (!IsWindow(h)) { SetLastError(ERROR_INVALID_WINDOW_HANDLE); return 0; }
    note28(h, r);
    if (r && GetObjectType(r) != OBJ_REGION) { SetLastError(ERROR_INVALID_HANDLE); return 0; }
    GetWindowThreadProcessId(h, &pid);
    if (pid != GetCurrentProcessId()) { SetLastError(ERROR_ACCESS_DENIED); return 0; }
    /* The region is the system's from here on and it has a copy of its own: a program may delete its handle right after (MFC's CRgn
     * does), and then everything of the window was taken for "outside" (AOMEI Partition Assistant: the desktop instead of its frame) */
    if (r) {
        if ((own = CreateRectRgn(0, 0, 0, 0)) == NULL) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return 0; }
        if (CombineRgn(own, r, NULL, RGN_COPY) == ERROR) { DeleteObject(own); SetLastError(ERROR_INVALID_HANDLE); return 0; }
    }
    lock28();
    e = find28(h, 0);
    if (!r && (!e || !e->rgn)) { unlock28(); return 1; }                       /* it is a rectangle already */
    e = take28(h);
    if (!e) { unlock28(); if (own) DeleteObject(own); return 0; }
    if (r) DeleteObject(r);
    was = e->rgn; e->rgn = own; e->child = (GetWindowLongA(h, GWL_STYLE) & WS_CHILD) != 0;
    vis = IsWindowVisible(h);
    if (r && vis && !e->child && GetWindowRect(h, &wr) && (!e->back || e->x != wr.left || e->y != wr.top || e->w != wr.right - wr.left || e->hgt != wr.bottom - wr.top)) need = 1;
    if (need && GetRgnBox(own, &in) == SIMPLEREGION && in.left <= 0 && in.top <= 0 && in.right >= wr.right - wr.left && in.bottom >= wr.bottom - wr.top) need = 0;     /* all of it: nothing to see behind */
    unlock28();
    if (was) DeleteObject(was);
    if (need) {   /* it is on the screen and nobody has seen what is behind it: it goes away for a moment */
        SetWindowPos(h, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_HIDEWINDOW);
        Sleep(60);                                                             /* the windows of others paint themselves */
        SetWindowPos(h, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    } else if (redraw && vis) RedrawWindow(h, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN);
    return 1;
}
REXAPI int WINAPI rex_GetWindowRgn(HWND h, HRGN r)
{
    typedef int (WINAPI *P)(HWND, HRGN); P n = (P)GetProcAddress(GetModuleHandleA("USER32.DLL"), "GetWindowRgn"); LW28 *e; int k = ERROR;
    if (n) return n(h, r);
    if (!IsWindow(h)) { SetLastError(ERROR_INVALID_WINDOW_HANDLE); return ERROR; }
    lock28(); e = find28(h, 0); if (e && e->rgn) k = CombineRgn(r, e->rgn, NULL, RGN_COPY); unlock28();
    return k;
}
REXAPI int WINAPI rex_GetWindowRgnBox(HWND h, LPRECT r)
{   /* Windows XP */
    typedef int (WINAPI *P)(HWND, LPRECT); P n = (P)GetProcAddress(GetModuleHandleA("USER32.DLL"), "GetWindowRgnBox"); HRGN t; int k;
    if (n) return n(h, r);
    if (!r) return ERROR;
    t = CreateRectRgn(0, 0, 0, 0); k = rex_GetWindowRgn(h, t); if (k != ERROR) k = GetRgnBox(t, r); DeleteObject(t);
    return k;
}
REXAPI BOOL WINAPI rex_SetLayeredWindowAttributes(HWND h, COLORREF key, BYTE alpha, DWORD fl)
{
    typedef BOOL (WINAPI *P)(HWND, COLORREF, BYTE, DWORD);
    P n = (P)GetProcAddress(GetModuleHandleA("USER32.DLL"), "SetLayeredWindowAttributes");
    LW28 *e; int was, is; DWORD pid = 0;
    if (n) return n(h, key, alpha, fl);
    if (!h || !IsWindow(h)) { SetLastError(ERROR_INVALID_WINDOW_HANDLE); return FALSE; }
    if (fl & ~3UL) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (GetWindowLongA(h, GWL_STYLE) & WS_CHILD) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }     /* (Windows 8 is the first with layered children) */
    GetWindowThreadProcessId(h, &pid);
    if (pid && pid != GetCurrentProcessId()) { SetLastError(ERROR_ACCESS_DENIED); return FALSE; }
    lock28();
    e = take28(h);
    if (!e) { unlock28(); return FALSE; }
    was = UNSEEN28(e);
    e->attr = 1; e->akey = key; e->aflags = fl; if (fl & LWA_ALPHA28) e->aalpha = alpha; else e->aalpha = 255;
    is = UNSEEN28(e);
    if (is && !was) attr28(e, 1);                     /* it was there: the screen behind comes back */
    unlock28();
    if (IsWindowVisible(h) && ((was && !is) || (!is && (fl & LWA_COLORKEY28))))
        RedrawWindow(h, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN);
    return TRUE;
}
REXAPI BOOL WINAPI rex_GetLayeredWindowAttributes(HWND h, COLORREF *key, BYTE *alpha, DWORD *fl)
{
    typedef BOOL (WINAPI *P)(HWND, COLORREF *, BYTE *, DWORD *);
    P n = (P)GetProcAddress(GetModuleHandleA("USER32.DLL"), "GetLayeredWindowAttributes"); LW28 *e; BOOL r = FALSE;
    if (n) return n(h, key, alpha, fl);
    lock28();
    e = find28(h, 0);
    if (e && e->attr) { if (key) *key = e->akey; if (alpha) *alpha = e->aalpha; if (fl) *fl = e->aflags; r = TRUE; }
    unlock28();
    if (!r) SetLastError(ERROR_INVALID_PARAMETER);    /* not set, or UpdateLayeredWindow's window */
    return r;
}

/* Is the section in this DC stored from the top down?  GetObject does not tell: NT 3.51 gives the height without its sign (probe
 * sectdir), and every such picture stood on its head (Chrome 159's bubbles).  So one point is drawn and looked for; both rows are as
 * before afterwards. */
int rexsh_section_down(HDC dc, BYTE *bits, DWORD st, int h, int bpp, LONG sign)
{
    DWORD *a = (DWORD *)bits, *z = (DWORD *)(bits + st * (DWORD)(h - 1)), a0, z0; int s, r;
    if (sign < 0) return 1;
    if (h < 2 || bpp != 32 || (s = SaveDC(dc)) == 0) return 0;
    SetMapMode(dc, MM_TEXT); SetWindowOrgEx(dc, 0, 0, NULL); SetViewportOrgEx(dc, 0, 0, NULL); SelectClipRgn(dc, NULL);
    GdiFlush(); a0 = *a; z0 = *z; *a = *z = 0;
    SetPixel(dc, 0, 0, RGB(255, 255, 255)); GdiFlush();
    r = (*a & 0xFFFFFFUL) != 0; *a = a0; *z = z0;
    RestoreDC(dc, s);
    return r;
}
/* the picture in a source DC as top-down BGRA; 1 when it carries real alpha */
static int picture28(HDC sd, int sx, int sy, int w, int h, DWORD *out)
{
    BYTE *bits = NULL; int bw = 0, bh = 0, bpp = 0, td = 0, y; DWORD st = 0;
    if (!rexsh_dib_bits(sd, &bits, &bw, &bh, &bpp, &st, &td)) {
        typedef HGDIOBJ (WINAPI *P_GCO)(HDC, UINT);
        P_GCO gco = (P_GCO)GetProcAddress(GetModuleHandleA("GDI32.DLL"), "GetCurrentObject");
        HGDIOBJ hb = gco ? gco(sd, 7 /* OBJ_BITMAP */) : NULL;
        DIBSECTION ds;
        bits = NULL;
        if (hb && GetObjectA(hb, sizeof ds, &ds) == sizeof ds && ds.dsBm.bmBits) {
            bits = (BYTE *)ds.dsBm.bmBits; bw = ds.dsBm.bmWidth; bh = ds.dsBm.bmHeight;
            bpp = ds.dsBm.bmBitsPixel; st = (DWORD)ds.dsBm.bmWidthBytes; td = rexsh_section_down(sd, bits, st, bh, bpp, ds.dsBmih.biHeight);
        }
    }
    if (bits && bpp == 32 && sx >= 0 && sy >= 0 && sx + w <= bw && sy + h <= bh) {
        for (y = 0; y < h; y++) {
            int ry = td ? sy + y : bh - 1 - (sy + y);
            CopyMemory(out + (DWORD)y * (DWORD)w, bits + (DWORD)ry * st + (DWORD)sx * 4, (DWORD)w * 4);
        }
        return 1;
    }
    {   /* any other bitmap: its colours, no alpha */
        HDC sc = GetDC(NULL), mem = CreateCompatibleDC(sc); HBITMAP bm = CreateCompatibleBitmap(sc, w, h);
        BITMAPINFOHEADER bi; BYTE *t = (BYTE *)HeapAlloc(GetProcessHeap(), 0, stride24(w) * (DWORD)h);
        if (mem && bm && t) {
            HGDIOBJ ob = SelectObject(mem, bm); int x;
            BitBlt(mem, 0, 0, w, h, sd, sx, sy, SRCCOPY);
            SelectObject(mem, ob);
            bih24(&bi, w, h);
            GetDIBits(sc, bm, 0, (UINT)h, t, (BITMAPINFO *)&bi, DIB_RGB_COLORS);
            for (y = 0; y < h; y++) {
                const BYTE *s = t + (DWORD)(h - 1 - y) * stride24(w);
                for (x = 0; x < w; x++, s += 3)
                    out[(DWORD)y * (DWORD)w + x] = 0xFF000000UL | ((DWORD)s[2] << 16) | ((DWORD)s[1] << 8) | s[0];
            }
        }
        if (t) HeapFree(GetProcessHeap(), 0, t);
        if (bm) DeleteObject(bm);
        if (mem) DeleteDC(mem);
        ReleaseDC(NULL, sc);
    }
    return 0;
}

/* Nothing but a shadow: black, partly transparent, nowhere solid.  (JUCE puts four such windows around its own dialogs and menus,
 * other libraries one below them.)  Here a window's picture is mixed with what was behind it when it came; whatever changes there
 * later stays old in the strip of the shadow, and with few colours its corners are black spots - Pianoteq 6 on NT 3.51, seen in a
 * tester's pictures.  Windows before 2000 has no shadows, so such a window stays out of sight. */
static int shade28(const DWORD *p, DWORD n)
{
    DWORD i, a, any = 0;
    for (i = 0; i < n; i++) {
        a = p[i] >> 24;
        if (a > 0xE0 || (p[i] & 0xFF) * 8 > a + 8 || ((p[i] >> 8) & 0xFF) * 8 > a + 8 || ((p[i] >> 16) & 0xFF) * 8 > a + 8) return 0;
        any |= a;
    }
    return any != 0;
}
REXAPI BOOL WINAPI rex_UpdateLayeredWindow(HWND h, HDC d, POINT *p, SIZE *s, HDC sd, POINT *sp, COLORREF k, LPVOID bf, DWORD f)
{
    typedef BOOL (WINAPI *P)(HWND, HDC, POINT *, SIZE *, HDC, POINT *, COLORREF, LPVOID, DWORD);
    P n = (P)GetProcAddress(GetModuleHandleA("USER32.DLL"), "UpdateLayeredWindow");
    RECT wr; int nx, ny, nw, nh; LW28 *e; DWORD *pic; int alpha, was, is, wanted;
    if (n) return n(h, d, p, s, sd, sp, k, bf, f);
    (void)d;
    if (!h || !IsWindow(h) || !GetWindowRect(h, &wr)) { SetLastError(ERROR_INVALID_WINDOW_HANDLE); return FALSE; }
    nx = p ? p->x : wr.left; ny = p ? p->y : wr.top;
    nw = s ? s->cx : wr.right - wr.left; nh = s ? s->cy : wr.bottom - wr.top;
    if (sd && (!s || !sp || nw <= 0 || nh <= 0)) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }

    lock28();
    e = find28(h, 1);
    if (!e) { unlock28(); SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
    if (!e->old) {                                    /* first call for this window: watch it */
        e->wide = !(GetVersion() & 0x80000000UL) && IsWindowUnicode(h);
        e->old = (WNDPROC)SETPROC28(h, e->wide, proc28);
        if (!e->old) { free28(e); unlock28(); SetLastError(ERROR_ACCESS_DENIED); return FALSE; }
    }
    unlock28();

    if (nx != wr.left || ny != wr.top || nw != wr.right - wr.left || nh != wr.bottom - wr.top)
        SetWindowPos(h, NULL, nx, ny, nw, nh, SWP_NOZORDER | SWP_NOACTIVATE);
    if (!sd) return TRUE;

    pic = (DWORD *)HeapAlloc(GetProcessHeap(), 0, (DWORD)nw * (DWORD)nh * 4);
    if (!pic) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
    alpha = picture28(sd, sp->x, sp->y, nw, nh, pic);

    lock28();
    e = find28(h, 0);
    if (!e) { unlock28(); HeapFree(GetProcessHeap(), 0, pic); return TRUE; }      /* destroyed meanwhile */
    e->attr = 0;
    if (e->pic) HeapFree(GetProcessHeap(), 0, e->pic);
    e->pic = pic; e->pw = nw; e->ph = nh;
    e->mode = (BYTE)((f & ULW_COLORKEY28) ? ULW_COLORKEY28 : (f & ULW_ALPHA28) ? ULW_ALPHA28 : ULW_OPAQUE28);
    e->key = k;
    e->calpha = 255; e->peralpha = 0;
    if (e->mode == ULW_ALPHA28 && bf) {
        const BYTE *b = (const BYTE *)bf;             /* BLENDFUNCTION: op, flags, constant alpha, format */
        e->calpha = b[2]; e->peralpha = (BYTE)((b[3] & 1 /* AC_SRC_ALPHA */) && alpha);
    }
    { static int told; if (told < 60) { char t[60]; told++; wsprintfA(t, "alpha %d%s, %dx%d", (int)e->calpha, e->peralpha ? " and per point" : "", nw, nh); rexsh_trace("UpdateLayeredWindow", t, (DWORD)(ULONG_PTR)h, f); } }
    was = e->shade; e->shade = (BYTE)(e->peralpha && shade28(pic, (DWORD)nw * (DWORD)nh)); is = e->shade;
    if (is && !was) e->wanted = (BYTE)IsWindowVisible(h);
    wanted = e->wanted;
    if (!is) present28(e);
    unlock28();
    if (is && IsWindowVisible(h)) SetWindowPos(h, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_HIDEWINDOW);
    else if (was && !is && wanted) SetWindowPos(h, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    return TRUE;
}
