/*
 * shimapi339.c - RetroExtender shim, batch 339: a toolbar button that is
 *                switched off looks like one
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Every Windows from 95 on draws the picture of a disabled toolbar button
 * engraved: its lines in the shadow colour, one point further down and to the
 * right in white.  The common controls of the runtime (RXCOMCTL.DLL, from
 * ReactOS) draw it in shades of grey and a little transparent instead, which
 * is what 32-bit pictures get since Windows XP.  A black picture stays black
 * that way: every button of Windows 2000's Media Player and the binoculars of
 * WordPad looked as if they could be used (NT 3.1 beside Windows 2000).
 *
 * The call that draws the grey picture is found once by its bytes in
 * RXCOMCTL (one place in the whole DLL) and brought here.  A picture that is
 * either there or not, point by point, in the colours of an old toolbar is
 * engraved; one with true colours or soft edges goes on to the DLL as before.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"

typedef struct { DWORD cb; void *il; int i; HDC dc; int x, y, cx, cy, xb, yb; COLORREF bk, fg; UINT style; DWORD rop, state, frame; COLORREF effect; } ILDP339;      /* IMAGELISTDRAWPARAMS */
typedef BOOL (WINAPI *P_DI)(ILDP339 *);
HBITMAP WINAPI rex_CreateDIBSection(HDC dc, const BITMAPINFO *bi, UINT use, void **bits, HANDLE sec, DWORD off);
int WINAPI rex_FillRect(HDC dc, const RECT *r, HBRUSH b);
HGDIOBJ WINAPI rex_SelectObject(HDC dc, HGDIOBJ o);             /* (REXSHIM's own sections, where the system has none) */
BOOL WINAPI rex_DeleteObject(HGDIOBJ o);
BOOL WINAPI rex_DeleteDC(HDC dc);
BOOL WINAPI rex_GdiFlush(void);
DWORD WINAPI rex_GetSysColor(int i);                             /* the colours of later systems, too */
#ifndef CLR_NONE
#define CLR_NONE 0xFFFFFFFFUL
#endif
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
static P_DI g_di339;

#define BIG339 64
static int part339(DWORD c) { return c == 0 || c == 0x80 || c == 0xC0 || c == 0xFF; }
static HDC sect339(int w, int h, DWORD **px, HBITMAP *b, HGDIOBJ *o)
{
    BITMAPINFO bi; HDC m = CreateCompatibleDC(NULL);
    memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = -h; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    *px = NULL; *b = m ? rex_CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, (void **)px, NULL, 0) : NULL;
    if (!*b || !*px) { if (*b) rex_DeleteObject(*b); if (m) rex_DeleteDC(m); return NULL; }
    *o = rex_SelectObject(m, *b);
    return m;
}
/* the picture's shape without its ground, its white and its light grey, one bit a point; 0: not such a picture */
static int shape339(const ILDP339 *p, int w, int h, BYTE *bits, int row)
{
    DWORD *px[2]; HBITMAP b[2]; HGDIOBJ o[2]; HDC m[2]; int k, x, y, ok = 0, i; ILDP339 q; RECT r;
    m[0] = sect339(w, h, &px[0], &b[0], &o[0]); if (!m[0]) return 0;
    m[1] = sect339(w, h, &px[1], &b[1], &o[1]);
    if (m[1]) {
        SetRect(&r, 0, 0, w, h);
        for (k = 0; k < 2; k++) {                                /* on white and on black: what is the same on both is the picture */
            rex_FillRect(m[k], &r, (HBRUSH)GetStockObject(k ? BLACK_BRUSH : WHITE_BRUSH));
            q = *p; q.dc = m[k]; q.x = q.y = 0; q.cx = w; q.cy = h; q.bk = q.fg = CLR_NONE; q.style = 1 /* ILD_TRANSPARENT */; q.state = 0; q.frame = 0;
            if (!g_di339(&q)) break;
            rex_GdiFlush();
        }
        for (ok = k == 2, y = 0; ok && y < h; y++) for (x = 0; x < w; x++) {
            DWORD a = px[0][y * w + x] & 0xFFFFFF, c = px[1][y * w + x] & 0xFFFFFF;
            if (a != c) { if (a == 0xFFFFFF && c == 0) continue; ok = 0; rexsh_trace("a greyed picture has soft edges", "", a, c); break; }                       /* soft */
            if (!part339(a & 0xFF) || !part339((a >> 8) & 0xFF) || !part339(a >> 16)) { ok = 0; rexsh_trace("a greyed picture has true colours", "", a, c); break; }
            if (a != 0xFFFFFF && a != 0xC0C0C0) bits[y * row + (x >> 3)] |= (BYTE)(0x80 >> (x & 7));
        }
    }
    for (i = 0; i < 2; i++) if (m[i]) { rex_SelectObject(m[i], o[i]); rex_DeleteObject(b[i]); rex_DeleteDC(m[i]); }
    return ok;
}
static BOOL WINAPI off339(ILDP339 *p)
{
    typedef BOOL (WINAPI *PS)(void *, int *, int *); static PS size; BYTE bits[BIG339 * BIG339 / 8]; int w = 0, h = 0, row, k; HBITMAP b; HDC m; HGDIOBJ o, ob; COLORREF tc, bc; HBRUSH br;
    if (!size) size = (PS)GetProcAddress(GetModuleHandleA("RXCOMCTL.DLL"), "ImageList_GetIconSize");
    if (!size || !size(p->il, &w, &h) || w <= 0 || h <= 0 || w > BIG339 || h > BIG339 || p->xb || p->yb) return g_di339(p);
    row = (w + 15) / 16 * 2; memset(bits, 0, sizeof bits);
    if (!shape339(p, w, h, bits, row)) return g_di339(p);
    m = CreateCompatibleDC(NULL); b = CreateBitmap(w, h, 1, 1, bits);
    if (m && b) {
        o = SelectObject(m, b); tc = SetTextColor(p->dc, RGB(0, 0, 0)); bc = SetBkColor(p->dc, RGB(255, 255, 255));
        for (k = 1; k >= 0; k--) {
            br = CreateSolidBrush(rex_GetSysColor(k ? 20 /* COLOR_3DHILIGHT */ : COLOR_BTNSHADOW));
            ob = SelectObject(p->dc, br);
            BitBlt(p->dc, p->x + k, p->y + k, w, h, m, 0, 0, 0x00E20746UL);     /* where the shape is: the brush */
            SelectObject(p->dc, ob); DeleteObject(br);
        }
        SetTextColor(p->dc, tc); SetBkColor(p->dc, bc); SelectObject(m, o);
    }
    if (b) DeleteObject(b);
    if (m) DeleteDC(m);
    return TRUE;
}
/* RXCOMCTL is there (shimapi17.c, when it calls for the first time) */
void rexsh_ros_patch(BYTE *b, DWORD size)
{
#ifndef _WIN64
    DWORD i, old; BYTE *c = NULL; char v[4];
    if (GetEnvironmentVariableA("REX_GREYBUTTONS", v, sizeof v) > 0 && v[0] == '1') return;             /* to compare */
    for (i = 0x1000; i + 40 < size; i++) {
        MEMORY_BASIC_INFORMATION mb;
        if (!(i & 0xFFF)) { if (!VirtualQuery(b + i, &mb, sizeof mb) || mb.State != MEM_COMMIT || !(mb.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY | PAGE_READWRITE | PAGE_WRITECOPY | PAGE_READONLY))) break; }
        if (b[i] != 0xC7 || b[i + 1] != 0x85 || *(DWORD *)(b + i + 6) != 0x0C || b[i + 10] != 0xC7 || b[i + 11] != 0x85 || *(DWORD *)(b + i + 16) != 0xC0) continue;
        if (b[i + 20] == 0x8D && b[i + 21] == 0x85 && b[i + 26] == 0x89 && b[i + 27] == 0x04 && b[i + 28] == 0x24 && b[i + 29] == 0xE8) { c = b + i + 29; break; }
    }
    if (!c || !VirtualProtect(c, 5, PAGE_EXECUTE_READWRITE, &old)) return;
    g_di339 = (P_DI)(c + 5 + *(LONG *)(c + 1));
    *(LONG *)(c + 1) = (LONG)((BYTE *)off339 - (c + 5));
    VirtualProtect(c, 5, old, &old); FlushInstructionCache(GetCurrentProcess(), c, 5);
#else
    (void)b; (void)size;
#endif
}
