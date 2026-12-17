/*
 * shimapi28.c - RetroExtender shim: layered windows before Windows 2000
 * by ages2001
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
 * snapshot.  If the windows behind change while the popup is open, its
 * transparent and half-transparent parts keep showing the old content until
 * it is shown again.  Mouse clicks on fully transparent parts go to the
 * popup, not through it.  SetLayeredWindowAttributes (one alpha for a whole
 * ordinary window) is not emulated.
 *
 *   user32    UpdateLayeredWindow
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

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
    BYTE mode, calpha; COLORREF key; BYTE peralpha;
} LW28;

#define LW_MAX 24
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

/* a backdrop for the rectangle the window is about to take.  hidden = the
 * window is not on screen, so the screen is the backdrop; else the part the
 * window covers now comes from the backdrop we hold */
static void backdrop28(LW28 *e, int x, int y, int w, int h, int hidden)
{
    BYTE *nb = grab28(x, y, w, h);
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
        SetDIBitsToDevice(dc, 0, 0, (DWORD)w, (DWORD)h, 0, 0, 0, (UINT)h, out, (BITMAPINFO *)&bi, DIB_RGB_COLORS);
        ReleaseDC(e->h, dc);
    }
    HeapFree(GetProcessHeap(), 0, out);
}

static LRESULT CALLBACK proc28(HWND h, UINT m, WPARAM wp, LPARAM lp)
{
    LW28 *e; WNDPROC old = NULL; int wide = 0; LRESULT r;
    lock28();
    e = find28(h, 0);
    if (e) { old = e->old; wide = e->wide; }
    if (e && m == WM_WINDOWPOSCHANGING && lp) {
        WINDOWPOS *p = (WINDOWPOS *)lp; RECT wr; int vis = IsWindowVisible(h);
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
        return wide ? CallWindowProcW(old, h, m, wp, lp) : CallWindowProcA(old, h, m, wp, lp);
    }
    r = wide ? CallWindowProcW(old, h, m, wp, lp) : CallWindowProcA(old, h, m, wp, lp);
    if (m == WM_PAINT || (m == WM_WINDOWPOSCHANGED && lp && (((WINDOWPOS *)lp)->flags & SWP_SHOWWINDOW)) ||
        (m == WM_SHOWWINDOW && wp)) {
        lock28();
        e = find28(h, 0);
        if (e) present28(e);
        unlock28();
    }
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
            bpp = ds.dsBm.bmBitsPixel; st = (DWORD)ds.dsBm.bmWidthBytes; td = ds.dsBmih.biHeight < 0;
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

REXAPI BOOL WINAPI rex_UpdateLayeredWindow(HWND h, HDC d, POINT *p, SIZE *s, HDC sd, POINT *sp, COLORREF k, LPVOID bf, DWORD f)
{
    typedef BOOL (WINAPI *P)(HWND, HDC, POINT *, SIZE *, HDC, POINT *, COLORREF, LPVOID, DWORD);
    P n = (P)GetProcAddress(GetModuleHandleA("USER32.DLL"), "UpdateLayeredWindow");
    RECT wr; int nx, ny, nw, nh; LW28 *e; DWORD *pic; int alpha;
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
    if (e->pic) HeapFree(GetProcessHeap(), 0, e->pic);
    e->pic = pic; e->pw = nw; e->ph = nh;
    e->mode = (BYTE)((f & ULW_COLORKEY28) ? ULW_COLORKEY28 : (f & ULW_ALPHA28) ? ULW_ALPHA28 : ULW_OPAQUE28);
    e->key = k;
    e->calpha = 255; e->peralpha = 0;
    if (e->mode == ULW_ALPHA28 && bf) {
        const BYTE *b = (const BYTE *)bf;             /* BLENDFUNCTION: op, flags, constant alpha, format */
        e->calpha = b[2]; e->peralpha = (BYTE)((b[3] & 1 /* AC_SRC_ALPHA */) && alpha);
    }
    present28(e);
    unlock28();
    return TRUE;
}
