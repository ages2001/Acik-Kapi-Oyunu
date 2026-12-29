/*
 * shimapi429.c - RetroExtender shim, batch 429: a title bar that is part of the
 *                program's own window ("glass")
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Since Windows 8 the desktop is always composed, and programs of Windows 10
 * and 11 rely on it: they take the room of the title bar into their client area
 * (WM_NCCALCSIZE), tell the composition with DwmExtendFrameIntoClientArea that
 * the frame shall be seen there, paint black where it shall be seen, and leave
 * the three buttons and the ground to it (Notepad, Terminal, Explorer).  Where
 * nothing is composed that is a black bar without buttons.
 *
 * For a program that has not asked whether there is composition
 * (DwmIsCompositionEnabled: it is told the truth, and does without then), this
 * file does that part of the work:
 *   - after its WM_PAINT what is black in the extended part gets the ground's
 *     colour (light F3F3F3, dark 202020, or DWMWA_CAPTION_COLOR);
 *   - the buttons are drawn as Windows 11 draws them, light up below the mouse
 *     and work: DwmDefWindowProc answers WM_NCHITTEST and the clicks;
 *   - DwmGetWindowAttribute says where they are (DWMWA_CAPTION_BUTTON_BOUNDS);
 *   - OpenThemeData knows "CompositedWindow::Window", with whose texts such a
 *     program writes its title: smooth, and on the ground instead of on black.
 * The ground's colour is with the window as the property "RXGLASS" (REXWRT.DLL
 * takes it for XAML islands without a ground of their own).
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
int  rexsh_glassoff(void);                                   /* shimapi208.c: the program has asked for composition, and there is none */
int WINAPI rex_GetSystemMetrics(int i); HFONT WINAPI rex_CreateFontIndirectW(const LOGFONTW *l); int WINAPI rex_GetObjectW(HGDIOBJ o, int cb, void *out);
int WINAPI rex_SetDIBitsToDevice(HDC dc, int xd, int yd, DWORD w, DWORD h, int xs, int ys, UINT start, UINT lines, const void *bits, const BITMAPINFO *bi, UINT use);
#ifndef HTCLOSE
#define HTCLOSE 20
#endif
#define REXAPI
#define THEME29 ((HANDLE)(ULONG_PTR)0x52584757UL)            /* the handle of "CompositedWindow::Window" */
#define BW29 46
typedef struct { HWND h; int l, t, r, b; int dark, active, hot, down; DWORD cap, text; int timer; } GL29;        /* the margins; cap, text: colours the program wants, 0xFFFFFFFF none */
#define NGL29 16
static GL29 g_gl[NGL29]; static int g_ngl; static DWORD g_ground = 0xF3F3F3;

static GL29 *of29(HWND h) { int i; for (i = 0; i < g_ngl; i++) if (g_gl[i].h == h) return &g_gl[i]; return NULL; }
static GL29 *make29(HWND h)
{
    int i; GL29 *g = of29(h); if (g) return g;
    for (i = 0; i < g_ngl && IsWindow(g_gl[i].h); i++) ; if (i == NGL29) return NULL; if (i == g_ngl) g_ngl++;
    g = &g_gl[i]; memset(g, 0, sizeof *g); g->h = h; g->active = 1; g->cap = g->text = 0xFFFFFFFFUL; return g;
}
static DWORD ground29(const GL29 *g) { return g->cap < 0xFFFFFFFEUL ? g->cap & 0xFFFFFF : g->dark ? 0x202020UL : 0xF3F3F3UL; }          /* a COLORREF */
static int own29(const GL29 *g)                              /* the title bar's room belongs to the client area */
{
    RECT r; POINT o; LONG st = GetWindowLongA(g->h, GWL_STYLE); if ((st & WS_CAPTION) != WS_CAPTION || (st & (WS_CHILD | WS_MINIMIZE)) || !(g->t || g->l < 0)) return 0; o.x = o.y = 0;
    return GetWindowRect(g->h, &r) && ClientToScreen(g->h, &o) && o.y - r.top < GetSystemMetrics(SM_CYFRAME) + GetSystemMetrics(SM_CYCAPTION) / 2;
}
static int tall29(void) { int n = rex_GetSystemMetrics(4 /* SM_CYCAPTION */) + rex_GetSystemMetrics(33 /* SM_CYSIZEFRAME */) + rex_GetSystemMetrics(92 /* SM_CXPADDEDBORDER */); return n < 24 ? 24 : n > 40 ? 40 : n; }
static int btns29(const GL29 *g, RECT *r)                    /* all buttons, in the client area; how many: 1 or 3 */
{
    LONG st = GetWindowLongA(g->h, GWL_STYLE); int n = (st & (WS_MINIMIZEBOX | WS_MAXIMIZEBOX)) ? 3 : 1; if (!(st & WS_SYSMENU)) n = 0; GetClientRect(g->h, r); r->left = r->right - n * BW29; r->bottom = r->top + tall29(); return n;
}

/* ---- smooth letters: a font of four times the size, counted ------------------------------------------------------------ */
static const BYTE NB29[16] = { 0, 1, 1, 2, 1, 2, 2, 3, 1, 2, 2, 3, 2, 3, 3, 4 };
/* text into PX (cw x ch, from the top, step in pixels) inside R; the letters' own black is 010101: black is the colour of what shows the frame */
static void text29(DWORD *px, long step, int cw, int ch, const RECT *r, const LOGFONTW *f, const WCHAR *s, int n, UINT fl, DWORD rgb)
{
    LOGFONTW l = *f; HDC dc = CreateCompatibleDC(NULL); HFONT hf; HBITMAP bm; HGDIOBJ o, ob; BYTE *b; RECT q; int w = r->right - r->left, h = r->bottom - r->top, W, st, x, y; if (!dc) return;
    if (w <= 0 || h <= 0 || w > 4000 || h > 1000) { DeleteDC(dc); return; } if (n < 0) n = lstrlenW(s);
    l.lfHeight *= 4; l.lfWidth *= 4; hf = rex_CreateFontIndirectW(&l); W = (w * 4 + 31) & ~31; st = W / 8; bm = CreateBitmap(W, h * 4, 1, 1, NULL); b = (BYTE *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)st * h * 4);
    if (hf && bm && b) {
        ob = SelectObject(dc, bm); o = SelectObject(dc, hf); PatBlt(dc, 0, 0, W, h * 4, WHITENESS); SetBkMode(dc, TRANSPARENT); SetTextColor(dc, 0); q.left = q.top = 0; q.right = w * 4; q.bottom = h * 4;
        { RECT m = q; WCHAR t[260]; int k = n > 255 ? 255 : n; memcpy(t, s, k * sizeof(WCHAR)); t[k] = 0; DrawTextW(dc, t, k, &m, DT_CALCRECT | DT_SINGLELINE | DT_NOPREFIX);
          while (k > 1 && m.right - m.left > w * 4 && (fl & 0x48000 /* DT_WORD_ELLIPSIS, DT_END_ELLIPSIS */)) { k--; t[k] = '.'; t[k + 1] = '.'; t[k + 2] = '.'; t[k + 3] = 0; m = q; DrawTextW(dc, t, k + 3, &m, DT_CALCRECT | DT_SINGLELINE | DT_NOPREFIX); }          /* (NT 3.x has no ellipsis) */
          DrawTextW(dc, t, -1, &q, (fl & (DT_CENTER | DT_RIGHT | DT_VCENTER | DT_BOTTOM | DT_NOPREFIX)) | DT_SINGLELINE); }
        SelectObject(dc, o); SelectObject(dc, ob);
        if (GetBitmapBits(bm, (LONG)st * h * 4, b)) for (y = 0; y < h; y++) { DWORD *d = px + step * (r->top + y); if (r->top + y < 0 || r->top + y >= ch) continue; for (x = 0; x < w; x++) {
            int c = 0, k; DWORD v; if (r->left + x < 0 || r->left + x >= cw) continue; for (k = 0; k < 4; k++) c += NB29[(BYTE)~b[(DWORD)(y * 4 + k) * st + x / 2] >> (x & 1 ? 0 : 4) & 15]; if (!c) continue;
            v = d[r->left + x]; { int i; DWORD z = 0; for (i = 0; i < 24; i += 8) { int a = (int)(v >> i & 255), t = (int)(rgb >> i & 255); a += (t - a) * c / 16; z |= (DWORD)a << i; } if (!(z & 0xFFFFFF)) z = 0x010101; d[r->left + x] = z | 0xFF000000UL; } } }
    }
    if (b) HeapFree(GetProcessHeap(), 0, b); if (bm) DeleteObject(bm); if (hf) DeleteObject(hf); DeleteDC(dc);
}

/* ---- the ground and the buttons ---------------------------------------------------------------------------------------- */
static HDC dc29(HWND h) { return GetDCEx(h, NULL, DCX_CACHE | DCX_CLIPCHILDREN | DCX_CLIPSIBLINGS); }
static DWORD swap29(DWORD c) { return (c & 0xFF00) | (c & 255) << 16 | (c >> 16 & 255); }        /* COLORREF <-> a DIB's pixel */
static void light29(HDC dc, const GL29 *g, int x, int y, int w, int h)       /* what is black there gets the ground's colour */
{
    HDC a, m; HBITMAP ca, cm; HGDIOBJ oa, om; if (w <= 0 || h <= 0) return; a = CreateCompatibleDC(dc); m = CreateCompatibleDC(dc); ca = CreateCompatibleBitmap(dc, w, h); cm = CreateBitmap(w, h, 1, 1, NULL);
    if (a && m && ca && cm) {
        oa = SelectObject(a, ca); om = SelectObject(m, cm); BitBlt(a, 0, 0, w, h, dc, x, y, SRCCOPY); SetBkColor(a, 0); BitBlt(m, 0, 0, w, h, a, 0, 0, SRCCOPY);       /* 1: black */
        SetTextColor(dc, 0); SetBkColor(dc, ground29(g)); BitBlt(dc, x, y, w, h, m, 0, 0, SRCPAINT); SelectObject(a, oa); SelectObject(m, om);
    }
    if (ca) DeleteObject(ca); if (cm) DeleteObject(cm); if (a) DeleteDC(a); if (m) DeleteDC(m);
}
static void fill29(DWORD *p, int w, int h, const RECT *r, DWORD c) { int x, y; for (y = r->top; y < r->bottom && y < h; y++) for (x = r->left; x < r->right && x < w; x++) p[y * w + x] = c; }
static void line29(DWORD *p, int w, int x, int y, int n, int v, DWORD c) { while (n-- > 0) { p[y * w + x] = c; if (v) y++; else x++; } }
static void draw29(HDC dc, const GL29 *g)
{
    RECT r, q; int n = btns29(g, &r), i, w = r.right - r.left, h = r.bottom - r.top, zoom = IsZoomed(g->h); DWORD *p, gr = swap29(ground29(g)), ink; BITMAPINFOHEADER bi; LONG st = GetWindowLongA(g->h, GWL_STYLE); LOGFONTW f; static const WCHAR X[] = { 0xE8BB, 0 };
    if (!n || r.left < 0 || !own29(g) || (p = (DWORD *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)w * h * 4)) == NULL) return;
    memset(&f, 0, sizeof f); (void)X;
    for (i = 0; i < n; i++) {
        int id = n == 1 ? HTCLOSE : i == 0 ? HTMINBUTTON : i == 1 ? HTMAXBUTTON : HTCLOSE, cx, cy = (h - 10) / 2, k; int off = (id == HTMINBUTTON && !(st & WS_MINIMIZEBOX)) || (id == HTMAXBUTTON && !(st & WS_MAXIMIZEBOX)); int hot = !off && g->hot == id, dn = hot && g->down == id;
        q.left = i * BW29; q.right = q.left + BW29; q.top = 0; q.bottom = h; ink = g->text < 0xFFFFFFFEUL ? swap29(g->text) : g->dark ? 0xFFFFFFUL : 0x010101UL; if (!g->active && !hot) ink = g->dark ? 0x777777UL : 0x919191UL; if (off) ink = g->dark ? 0x5D5D5DUL : 0xC5C5C5UL;
        fill29(p, w, h, &q, !hot ? gr : id == HTCLOSE ? (dn ? 0xC83C31UL : 0xC42B1CUL) : g->dark ? (dn ? 0x292929UL : 0x2D2D2DUL) : dn ? 0xEDEDEDUL : 0xE9E9E9UL); if (hot && id == HTCLOSE) ink = 0xFFFFFF; cx = q.left + (BW29 - 10) / 2;
        if (id == HTMINBUTTON) line29(p, w, cx, cy + 5, 10, 0, ink);
        else if (id == HTMAXBUTTON && !zoom) { line29(p, w, cx + 1, cy, 8, 0, ink); line29(p, w, cx + 1, cy + 9, 8, 0, ink); line29(p, w, cx, cy + 1, 8, 1, ink); line29(p, w, cx + 9, cy + 1, 8, 1, ink); }
        else if (id == HTMAXBUTTON) { line29(p, w, cx + 1, cy + 2, 6, 0, ink); line29(p, w, cx + 1, cy + 9, 6, 0, ink); line29(p, w, cx, cy + 3, 6, 1, ink); line29(p, w, cx + 7, cy + 3, 6, 1, ink); line29(p, w, cx + 3, cy, 5, 0, ink); line29(p, w, cx + 9, cy + 2, 5, 1, ink); p[(cy + 1) * w + cx + 8] = ink; }
        else {                                               /* the cross: smooth, one pixel and a bit wide */
            DWORD bg = p[cy * w + cx]; int x, y; for (y = 0; y < 10; y++) for (x = 0; x < 10; x++) { int d1 = x - y, d2 = x + y - 9, d = 0; if (d1 < 0) d1 = -d1; if (d2 < 0) d2 = -d2; if (d2 < d1) d1 = d2; d = d1 == 0 ? 208 : d1 == 1 ? 40 : 0; if (d) { DWORD z = 0; for (k = 0; k < 24; k += 8) { int a = (int)(bg >> k & 255), t = (int)(ink >> k & 255); z |= (DWORD)(a + (t - a) * d / 256) << k; } p[(cy + y) * w + cx + x] = z ? z : 0x010101; } }
        }
    }
    memset(&bi, 0, sizeof bi); bi.biSize = sizeof bi; bi.biWidth = w; bi.biHeight = -h; bi.biPlanes = 1; bi.biBitCount = 32;
    { DWORD *t = p; int y, x; for (y = 0; y < h / 2; y++) for (x = 0; x < w; x++) { DWORD z = t[y * w + x]; t[y * w + x] = t[(h - 1 - y) * w + x]; t[(h - 1 - y) * w + x] = z; } bi.biHeight = h; }          /* (from the bottom: every system knows that) */
    rex_SetDIBitsToDevice(dc, r.left, r.top, w, h, 0, 0, 0, h, p, (BITMAPINFO *)&bi, DIB_RGB_COLORS); HeapFree(GetProcessHeap(), 0, p);
}
static void buttons29(const GL29 *g) { HDC dc; if (!IsWindowVisible(g->h) || !own29(g)) return; if ((dc = dc29(g->h)) != NULL) { draw29(dc, g); ReleaseDC(g->h, dc); } }
static void after29(const GL29 *g, const RECT *u)            /* the program has painted u */
{
    HDC dc; RECT c, q, r; int all = g->l < 0 || g->t < 0 || g->r < 0 || g->b < 0; if (!(g->l | g->t | g->r | g->b) || (dc = dc29(g->h)) == NULL) return; GetClientRect(g->h, &c);
    if (all) { if (IntersectRect(&q, u, &c)) light29(dc, g, q.left, q.top, q.right - q.left, q.bottom - q.top); }
    else {
        SetRect(&r, 0, 0, c.right, g->t); if (g->t && IntersectRect(&q, u, &r)) light29(dc, g, q.left, q.top, q.right - q.left, q.bottom - q.top);
        SetRect(&r, 0, c.bottom - g->b, c.right, c.bottom); if (g->b && IntersectRect(&q, u, &r)) light29(dc, g, q.left, q.top, q.right - q.left, q.bottom - q.top);
        SetRect(&r, 0, g->t, g->l, c.bottom - g->b); if (g->l && IntersectRect(&q, u, &r)) light29(dc, g, q.left, q.top, q.right - q.left, q.bottom - q.top);
        SetRect(&r, c.right - g->r, g->t, c.right, c.bottom - g->b); if (g->r && IntersectRect(&q, u, &r)) light29(dc, g, q.left, q.top, q.right - q.left, q.bottom - q.top);
    }
    if (btns29(g, &r) && IntersectRect(&q, u, &r)) draw29(dc, g); ReleaseDC(g->h, dc);
}
/* between the system's own frame and the client area: the program has counted the frame of Windows 11, which nobody sees there */
static void ring29(const GL29 *g)
{
    RECT w, c, r; POINT o; HDC dc; HBRUSH b; int fx = GetSystemMetrics(SM_CXFRAME), fy = GetSystemMetrics(SM_CYFRAME), W, H; if (!own29(g) || IsZoomed(g->h) || !(GetWindowLongA(g->h, GWL_STYLE) & WS_THICKFRAME)) return;
    GetWindowRect(g->h, &w); GetClientRect(g->h, &c); o.x = o.y = 0; ClientToScreen(g->h, &o); OffsetRect(&c, o.x - w.left, o.y - w.top); W = w.right - w.left; H = w.bottom - w.top;
    if (c.left <= fx && c.right >= W - fx && c.bottom >= H - fy) return; if ((dc = GetWindowDC(g->h)) == NULL) return; b = CreateSolidBrush(ground29(g));
    SetRect(&r, fx, fy, c.left, H - fy); if (r.right > r.left) FillRect(dc, &r, b); SetRect(&r, c.right, fy, W - fx, H - fy); if (r.right > r.left) FillRect(dc, &r, b); SetRect(&r, c.left, c.bottom, c.right, H - fy); if (r.bottom > r.top) FillRect(dc, &r, b);
    DeleteObject(b); ReleaseDC(g->h, dc);
}
REXAPI BOOL WINAPI rex_EndPaint(HWND h, const PAINTSTRUCT *ps)
{
    GL29 *g = g_ngl ? of29(h) : NULL; RECT u; BOOL r; if (g && ps) u = ps->rcPaint; r = EndPaint(h, ps); if (g && ps && r) { ring29(g); after29(g, &u); } return r;
}

/* ---- the composition's functions (shimapi208.c asks here first, where there is none) ---------------------------------------- */
static void told29(GL29 *g)                                  /* (the system's SetPropA: here the name means REXSHIM's own table, which REXWRT does not see) */
{
    typedef BOOL (WINAPI *P)(HWND, LPCSTR, HANDLE); static P f; DWORD c = ground29(g); if (!f) f = (P)GetProcAddress(GetModuleHandleA("USER32.DLL"), "SetPropA");
    g_ground = c; if (f) f(g->h, "RXGLASS", (HANDLE)(ULONG_PTR)(0x01000000UL | c));
}
int rexsh_extend29(HWND h, const int *m)                     /* DwmExtendFrameIntoClientArea; 1: done */
{
    GL29 *g; RECT c; if (!h || !m || rexsh_glassoff() || !IsWindow(h)) return 0; if (!(m[0] | m[1] | m[2] | m[3]) && !of29(h)) return 0; if ((g = make29(h)) == NULL) return 0;
    if (g->l == m[0] && g->r == m[1] && g->t == m[2] && g->b == m[3]) return 1; g->l = m[0]; g->r = m[1]; g->t = m[2]; g->b = m[3]; told29(g); rexsh_trace("the frame goes into the client area", "", (DWORD)m[2], (DWORD)m[3]);
    if (IsWindowVisible(h)) { GetClientRect(h, &c); InvalidateRect(h, &c, TRUE); } return 1;
}
int rexsh_setattr29(HWND h, DWORD a, const void *p, DWORD n) /* DwmSetWindowAttribute; 1: done */
{
    GL29 *g; DWORD v; if (!p || n < 4 || rexsh_glassoff() || !(a == 19 || a == 20 || a == 35 || a == 36 || a == 38 || a == 1029) || !IsWindow(h) || (g = make29(h)) == NULL) return 0; v = *(const DWORD *)p;
    if (a == 19 || a == 20) g->dark = v != 0; else if (a == 35) g->cap = v; else if (a == 36) g->text = v;          /* (38 and 1029: what kind of ground; both are one colour here) */
    if (g->l | g->t | g->r | g->b) { told29(g); buttons29(g); } return (g->l | g->t | g->r | g->b) != 0;
}
int rexsh_getattr29(HWND h, DWORD a, void *p, DWORD n)       /* DwmGetWindowAttribute; 1: done */
{
    GL29 *g = of29(h); RECT r, w; POINT o; if (!g || a != 5 /* DWMWA_CAPTION_BUTTON_BOUNDS */ || !p || n < sizeof(RECT) || !own29(g)) return 0;
    btns29(g, &r); GetWindowRect(h, &w); o.x = o.y = 0; ClientToScreen(h, &o); OffsetRect(&r, o.x - w.left, o.y - w.top); *(RECT *)p = r; return 1;
}
static int which29(const GL29 *g, LPARAM l)                  /* the button at a point of the screen; 0 */
{
    RECT r; POINT p; int n = btns29(g, &r), i; p.x = (short)LOWORD(l); p.y = (short)HIWORD(l); ScreenToClient(g->h, &p); if (!n || !PtInRect(&r, p)) return 0; i = (p.x - r.left) / BW29; return n == 1 || i == 2 ? HTCLOSE : i ? HTMAXBUTTON : HTMINBUTTON;
}
static int able29(const GL29 *g, int b) { LONG st = GetWindowLongA(g->h, GWL_STYLE); return b == HTCLOSE || (b == HTMAXBUTTON ? (st & WS_MAXIMIZEBOX) != 0 : (st & WS_MINIMIZEBOX) != 0); }
static void CALLBACK gone29(HWND h, UINT m, UINT_PTR id, DWORD t)            /* is the mouse still on it (WM_NCMOUSELEAVE is Windows 98's) */
{
    GL29 *g = of29(h); POINT p; (void)m; (void)t; if (g && g->down) return; GetCursorPos(&p); if (g && WindowFromPoint(p) == h && which29(g, MAKELONG(p.x, p.y)) == g->hot) return;
    KillTimer(h, id); if (g) { g->timer = 0; g->hot = 0; buttons29(g); }
}
REXAPI BOOL WINAPI rex_DwmDefWindowProc(HWND h, UINT m, WPARAM w, LPARAM l, LRESULT *r)
{
    typedef BOOL (WINAPI *P)(HWND, UINT, WPARAM, LPARAM, LRESULT *); P f = (P)rexl_proc("DWMAPI.DLL", "DwmDefWindowProc"); GL29 *g; int b; MSG q;
    if (f) return f(h, m, w, l, r); if (r) *r = 0; if (!g_ngl || (g = of29(h)) == NULL) return FALSE;
    switch (m) {
    case WM_NCHITTEST: if (!own29(g) || (b = which29(g, l)) == 0) return FALSE; if (r) *r = b; return TRUE;
    case WM_NCMOUSEMOVE: b = own29(g) ? which29(g, l) : 0; if (b != g->hot) { g->hot = b; buttons29(g); if (b && !g->timer) g->timer = SetTimer(h, 0x5247, 100, (TIMERPROC)gone29) != 0; } return b != 0;
    case WM_NCACTIVATE: g->active = w != 0; buttons29(g); return FALSE;
    case WM_NCDESTROY: { typedef HANDLE (WINAPI *PR)(HWND, LPCSTR); PR f2 = (PR)GetProcAddress(GetModuleHandleA("USER32.DLL"), "RemovePropA"); if (f2) f2(h, "RXGLASS"); g->h = NULL; return FALSE; }
    case WM_NCLBUTTONDBLCLK: case WM_NCLBUTTONDOWN:
        if (!own29(g) || (b = which29(g, l)) == 0) return FALSE; if (!able29(g, b)) return TRUE;
        g->hot = g->down = b; buttons29(g); SetCapture(h);
        while (GetCapture() == h && GetMessageA(&q, NULL, 0, 0)) {
            if (q.message == WM_MOUSEMOVE || q.message == WM_LBUTTONUP) { POINT p; int now; p.x = (short)LOWORD(q.lParam); p.y = (short)HIWORD(q.lParam); ClientToScreen(q.hwnd, &p); now = which29(g, MAKELONG(p.x, p.y)) == b ? b : 0; if (now != g->hot) { g->hot = now; buttons29(g); } if (q.message == WM_LBUTTONUP) break; continue; }
            if (q.message == WM_KEYDOWN && q.wParam == VK_ESCAPE) { g->hot = 0; break; } TranslateMessage(&q); DispatchMessageA(&q);
        }
        ReleaseCapture(); if (!IsWindow(h)) return TRUE; g->down = 0; b = g->hot == b ? b : 0; g->hot = 0; buttons29(g);
        if (b) PostMessageA(h, WM_SYSCOMMAND, b == HTCLOSE ? SC_CLOSE : b == HTMINBUTTON ? SC_MINIMIZE : IsZoomed(h) ? SC_RESTORE : SC_MAXIMIZE, l); return TRUE;
    }
    return FALSE;
}

/* ---- the title's text --------------------------------------------------------------------------------------------------- */
HANDLE rexsh_theme29(LPCWSTR cls)                            /* OpenThemeData where the system has nothing of that name */
{ static const char N[] = "CompositedWindow::Window"; int i; if (!cls || !g_ngl) return NULL; for (i = 0; N[i] && (cls[i] | 32) == (N[i] | 32); i++) ; return !N[i] && !cls[i] ? THEME29 : NULL; }
int rexsh_istheme29(HANDLE t) { return t == THEME29; }
int rexsh_font29(int id, LOGFONTW *lf)                       /* GetThemeSysFont(TMT_CAPTIONFONT) */
{ static const char N[] = "Segoe UI"; int i; if (id != 801 || !lf) return 0; memset(lf, 0, sizeof *lf); lf->lfHeight = -12; lf->lfWeight = 400; lf->lfCharSet = DEFAULT_CHARSET; for (i = 0; N[i]; i++) lf->lfFaceName[i] = (WCHAR)N[i]; return 1; }
HRESULT rexsh_text29(HDC dc, LPCWSTR s, int n, DWORD fl, RECT *rc, DWORD k, DWORD color)          /* DrawThemeTextEx with that handle; k: DTTOPTS.dwFlags */
{
    HGDIOBJ b = GetCurrentObject(dc, OBJ_BITMAP), hf = GetCurrentObject(dc, OBJ_FONT); DIBSECTION d; LOGFONTW f; DWORD *top, gr = swap29(g_ground); long step; int x, y, w, h, few = 0; POINT o; if (!s || !rc) return (HRESULT)0x80070057L;
    memset(&d, 0, sizeof d); if (!hf || !rex_GetObjectW(hf, sizeof f, &f)) rexsh_font29(801, &f); if (n < 0) n = lstrlenW(s);
    { HDC sc = GetDC(NULL); int bits = GetDeviceCaps(sc, BITSPIXEL) * GetDeviceCaps(sc, PLANES); LOGFONTW u; ReleaseDC(NULL, sc); if (bits < 15) few = 1; else if (rexsh_font29(801, &u)) lstrcpyW(f.lfFaceName, u.lfFaceName); }          /* (a small Segoe UI has become another font for the sake of few pixels: not needed where letters are smooth) */
    if ((k & 0x200) || (fl & DT_CALCRECT)) { DrawTextW(dc, s, n, rc, fl | DT_CALCRECT); return S_OK; }
    if (!(k & 0x2000 /* DTT_COMPOSITED */) || !b || rex_GetObjectW(b, sizeof d, &d) != sizeof d || d.dsBm.bmBitsPixel != 32 || !d.dsBm.bmBits) {
        COLORREF was = (k & 1) ? SetTextColor(dc, color) : 0; int bk = SetBkMode(dc, TRANSPARENT); DrawTextW(dc, s, n, rc, fl); if (k & 1) SetTextColor(dc, was); SetBkMode(dc, bk); return S_OK; }
    GdiFlush(); w = d.dsBm.bmWidth; h = d.dsBm.bmHeight; if (h < 0) h = -h; step = d.dsBmih.biHeight > 0 ? -(long)w : w; top = (DWORD *)d.dsBm.bmBits + (step < 0 ? (long)w * (h - 1) : 0);
    for (y = 0; y < h; y++) { DWORD *p = top + step * y; for (x = 0; x < w; x++) if (!p[x]) p[x] = gr | 0xFF000000UL; }          /* the picture so far was made for black that means: nothing */
    if (few) { DWORD c = (k & 1) ? color & 0xFFFFFF : 0; COLORREF was = SetTextColor(dc, c ? c : 0x010101); int bk = SetBkMode(dc, TRANSPARENT); DrawTextW(dc, s, n, rc, fl); SetTextColor(dc, was); SetBkMode(dc, bk); return S_OK; }
    o.x = o.y = 0; LPtoDP(dc, &o, 1); OffsetRect(rc, o.x, o.y); text29(top, step, w, h, rc, &f, s, n, fl, (k & 1) ? swap29(color) : 0); OffsetRect(rc, -o.x, -o.y); return S_OK;
}
