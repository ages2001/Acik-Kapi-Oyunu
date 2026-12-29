/*
 * shimapi74.c - RetroExtender shim: bitmaps in static controls on
 *               Windows NT 3.x
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * SS_BITMAP and STM_SETIMAGE / STM_GETIMAGE came with Windows 95 and NT 4.0.
 * The static control of NT 3.x ignores the message and draws nothing for
 * the style (measured: the Firefox 115 installer's welcome page on NT 3.1,
 * where InstallOptions creates a "STATIC" with SS_BITMAP and sends
 * STM_SETIMAGE - the control was there, 191 x 314, and stayed empty).
 *
 * REXSHIM's SendMessage (bound on NT 3.x, shimapi22.c) hands the two
 * messages here.  A static control of this process that is sent a bitmap is
 * subclassed once: from then on it keeps the bitmap handle, paints it (at
 * the top left corner, or centred with SS_CENTERIMAGE), takes the bitmap's
 * size unless SS_CENTERIMAGE or SS_REALSIZECONTROL says otherwise - as the
 * later systems do - and answers STM_GETIMAGE.  The bitmap stays the
 * caller's.  An icon sent with STM_SETIMAGE goes to STM_SETICON, which
 * NT 3.x has.
 *
 * The bitmap is drawn by REXSHIM's own routines: what the program wrote into
 * a DIB section is in memory and not in GDI's bitmap yet (measured: the logo
 * of WinRAR's installer, made by GDI+, was a black box).  A program whose
 * manifest asks for common controls 6 gets their static control, which blends
 * a 32-bit bitmap that has an alpha channel with the dialog behind it, from a
 * copy made when the bitmap is set.  SS_REALSIZECONTROL stretches the bitmap
 * to the control; around a centred one is the colour the parent gives.
 */
#include <windows.h>
HANDLE rexsh_prop_get(HWND h, LPCSTR k);           /* shimapi91.c */
BOOL rexsh_prop_set(HWND h, LPCSTR k, HANDLE v);
HANDLE rexsh_prop_remove(HWND h, LPCSTR k);
#define GetPropA rexsh_prop_get
#define SetPropA rexsh_prop_set
#define RemovePropA rexsh_prop_remove
#include <string.h>
#include "rex.h"
int rexsh_cmpia(LPCSTR a, LPCSTR b);            /* shimhost.h */
#define lstrcmpiA(a, b) rexsh_cmpia(a, b)

#define RX_STM_SETICON   0x0170
#define RX_STM_GETICON   0x0171
#define RX_STM_SETIMAGE  0x0172
#define RX_STM_GETIMAGE  0x0173
#define RX_SS_REALSIZECONTROL 0x0040
#define RX_SS_CENTERIMAGE     0x0200

static const char P_IMG[] = "RexStaticImage", P_OLD[] = "RexStaticProc", P_ALPHA[] = "RexStaticAlpha";

HGDIOBJ WINAPI rex_SelectObject(HDC dc, HGDIOBJ o);                                    /* shimapi17.c */
BOOL WINAPI rex_StretchBlt(HDC dc, int x, int y, int w, int h, HDC src, int sx, int sy, int sw, int sh, DWORD rop);
BOOL WINAPI rex_DeleteObject(HGDIOBJ o);
int WINAPI rex_GetObjectA(HGDIOBJ o, int n, LPVOID p);
int WINAPI rex_GetDIBits(HDC dc, HBITMAP bm, UINT start, UINT lines, LPVOID bits, LPBITMAPINFO bi, UINT use);
HBITMAP WINAPI rex_CreateDIBSection(HDC dc, const BITMAPINFO *bi, UINT use, void **bits, HANDLE sec, DWORD off);
int WINAPI rex_FillRect(HDC dc, const RECT *r, HBRUSH b);
BOOL WINAPI rex_GdiAlphaBlend(HDC d, int dx, int dy, int dw, int dh, HDC s, int sx, int sy, int sw, int sh, DWORD bf);     /* shimapi12.c */

/* Does the program ask for common controls 6?  Its manifest (resource 24 or
 * PROGRAM.EXE.manifest) names them; asked once. */
static int names6(const char *p, DWORD n)
{
    static const char k[] = "Microsoft.Windows.Common-Controls"; DWORD i, j;
    for (i = 0; i + sizeof k - 1 <= n; i++) {
        for (j = 0; j < sizeof k - 1 && p[i + j] == k[j]; j++) ;
        if (j < sizeof k - 1) continue;
        for (j = i; j + 3 < n && j < i + 400 && p[j] != '>'; j++) if (p[j] == '"' && p[j + 1] == '6' && p[j + 2] == '.') return 1;       /* version="6.0.0.0" behind the name */
        for (j = i; j > 0 && i - j < 400 && p[j] != '<'; j--) if (p[j] == '"' && p[j + 1] == '6' && p[j + 2] == '.') return 1;            /* or in front of it */
    }
    return 0;
}
static int g_cc6 = -1;
/* REX64.EXE runs an x64 program: these are that program's resources, not REX64's own */
void WINAPI rex_RexProgramResources(const char *p, DWORD n) { g_cc6 = names6(p, n); }
int rexsh_cc6(void)
{
    static int r = -1; int id, t = 0; HRSRC f; HGLOBAL g; char fn[MAX_PATH + 12], *m; HANDLE h; DWORD n;
    if (g_cc6 >= 0) return g_cc6;
    if (r >= 0) return r;
    for (id = 1; id <= 3 && !t; id++)
        if ((f = FindResourceA(NULL, MAKEINTRESOURCEA(id), MAKEINTRESOURCEA(24))) != NULL && (g = LoadResource(NULL, f)) != NULL && (m = (char *)LockResource(g)) != NULL) t = names6(m, SizeofResource(NULL, f));
    if (!t && (n = GetModuleFileNameA(NULL, fn, MAX_PATH)) != 0 && n < MAX_PATH) {
        lstrcpyA(fn + n, ".manifest"); h = CreateFileA(fn, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
        if (h != INVALID_HANDLE_VALUE) {
            if ((m = (char *)HeapAlloc(GetProcessHeap(), 0, 16384)) != NULL) { if (ReadFile(h, m, 16384, &n, NULL)) t = names6(m, n); HeapFree(GetProcessHeap(), 0, m); }
            CloseHandle(h);
        }
    }
    return r = t;
}
/* common controls 6: a copy of a 32-bit bitmap with alpha, its colours multiplied by it; NULL: draw the bitmap itself */
static HBITMAP alpha74(HBITMAP bm)
{
    BITMAP b; BITMAPINFO bi; HDC dc; HBITMAP a; void *bits = NULL; DWORD i, n; BYTE *p; int any = 0;
    if (!bm || !rexsh_cc6() || !rex_GetObjectA(bm, sizeof b, &b) || b.bmPlanes != 1 || b.bmBitsPixel != 32 || b.bmWidth <= 0 || b.bmHeight <= 0) return NULL;
    memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = b.bmWidth; bi.bmiHeader.biHeight = -b.bmHeight; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    if ((a = rex_CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, &bits, NULL, 0)) == NULL) return NULL;
    dc = GetDC(NULL); n = (DWORD)b.bmWidth * (DWORD)b.bmHeight;
    if (rex_GetDIBits(dc, bm, 0, (UINT)b.bmHeight, bits, &bi, DIB_RGB_COLORS) == b.bmHeight)
        for (i = 0, p = (BYTE *)bits; i < n && !any; i++, p += 4) any = p[3];
    ReleaseDC(NULL, dc);
    if (!any) { rex_DeleteObject(a); return NULL; }
    for (i = 0, p = (BYTE *)bits; i < n; i++, p += 4) if (p[3] != 255) { p[0] = (BYTE)(p[0] * p[3] / 255); p[1] = (BYTE)(p[1] * p[3] / 255); p[2] = (BYTE)(p[2] * p[3] / 255); }
    return a;
}
static void drop74(HWND h) { HBITMAP a = (HBITMAP)RemovePropA(h, P_ALPHA); if (a) rex_DeleteObject(a); }
static void paint74(HWND h, HDC dc, HBITMAP bm)
{
    HBITMAP a = (HBITMAP)GetPropA(h, P_ALPHA); HWND p = GetParent(h); HDC mem; BITMAP b; RECT r, c; HBRUSH br; LOGBRUSH lb; HGDIOBJ prev; LONG st = GetWindowLongA(h, GWL_STYLE);
    if (!GetObjectA(bm, sizeof b, &b) || (mem = CreateCompatibleDC(dc)) == NULL) return;
    GetClientRect(h, &c); r = c;
    br = (HBRUSH)SendMessageA(p ? p : h, WM_CTLCOLORSTATIC, (WPARAM)dc, (LPARAM)h);
    if (br && GetObjectA(br, sizeof lb, &lb) && lb.lbStyle == BS_SOLID) SetBkColor(dc, lb.lbColor);                 /* (the ones of a monochrome bitmap) */
    if (st & RX_SS_CENTERIMAGE) { r.left = (c.right - b.bmWidth) / 2; r.top = (c.bottom - b.bmHeight) / 2; r.right = r.left + b.bmWidth; r.bottom = r.top + b.bmHeight; }
    prev = rex_SelectObject(mem, a ? a : bm);
    if (!a && (st & RX_SS_CENTERIMAGE) && !rexsh_cc6()) {     /* USER32's own fills the rest with the colour of the picture's corner (measured on Windows XP, sbtest.c) */
        HBRUSH cb = CreateSolidBrush(GetPixel(mem, 0, 0)); rex_FillRect(dc, &c, cb); DeleteObject(cb);
    } else if ((a || (st & RX_SS_CENTERIMAGE)) && br) rex_FillRect(dc, &c, br);
    if (a) rex_GdiAlphaBlend(dc, r.left, r.top, r.right - r.left, r.bottom - r.top, mem, 0, 0, b.bmWidth, b.bmHeight, 0x01FF0000UL);
    else { SetStretchBltMode(dc, COLORONCOLOR); rex_StretchBlt(dc, r.left, r.top, r.right - r.left, r.bottom - r.top, mem, 0, 0, b.bmWidth, b.bmHeight, SRCCOPY); }
    rex_SelectObject(mem, prev);
    DeleteDC(mem);
}

static void size74(HWND h, HBITMAP bm)
{
    BITMAP b; LONG st = GetWindowLongA(h, GWL_STYLE);
    if (!bm || (st & (RX_SS_CENTERIMAGE | RX_SS_REALSIZECONTROL))) return;
    if (GetObjectA(bm, sizeof b, &b) && b.bmWidth > 0 && b.bmHeight > 0)
        SetWindowPos(h, NULL, 0, 0, b.bmWidth, b.bmHeight, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
}
/* Common controls 6: a control for a picture that has none is filled with the
 * parent's brush, USER32's own is left as it is (measured on Windows XP,
 * sftest.c: the sides of the boxes on Visual C# 2008's start page are such). */
static int empty74(HWND h) { DWORD t = (DWORD)GetWindowLongA(h, GWL_STYLE) & 0x1F; return (t == 0x0E || t == 0x0F) && rexsh_cc6(); }
static LRESULT CALLBACK proc74(HWND h, UINT m, WPARAM w, LPARAM l)
{
    WNDPROC old = (WNDPROC)GetPropA(h, P_OLD);
    HBITMAP bm = (HBITMAP)GetPropA(h, P_IMG);
    switch (m) {
    case RX_STM_SETIMAGE:
        if (w == IMAGE_BITMAP) {
            HBITMAP al;
            drop74(h);
            if (l) SetPropA(h, P_IMG, (HANDLE)l); else RemovePropA(h, P_IMG);
            if (l && (al = alpha74((HBITMAP)l)) != NULL) SetPropA(h, P_ALPHA, (HANDLE)al);
            size74(h, (HBITMAP)l);
            InvalidateRect(h, NULL, TRUE);
            return (LRESULT)bm;
        }
        break;
    case RX_STM_GETIMAGE:
        if (w == IMAGE_BITMAP) return (LRESULT)bm;
        break;
    case WM_ERASEBKGND:
        if (bm || empty74(h)) return 1;                      /* (all of it is painted below) */
        break;
    case WM_PAINT:
        if (!bm && empty74(h)) {
            PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps); RECT c; HWND p = GetParent(h); HBRUSH br = dc && p ? (HBRUSH)SendMessageA(p, WM_CTLCOLORSTATIC, (WPARAM)dc, (LPARAM)h) : NULL;
            GetClientRect(h, &c); if (dc) rex_FillRect(dc, &c, br ? br : (HBRUSH)(COLOR_BTNFACE + 1));
            EndPaint(h, &ps);
            return 0;
        }
        if (bm) {
            PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps);
            if (dc) paint74(h, dc, bm);
            EndPaint(h, &ps);
            return 0;
        }
        break;
    case WM_NCDESTROY:
        drop74(h); RemovePropA(h, P_IMG); RemovePropA(h, P_OLD);
        if (old) SetWindowLongPtrA(h, -4 /* GWLP_WNDPROC */, (LONG_PTR)old);
        break;
    }
    return old ? CallWindowProcA(old, h, m, w, l) : DefWindowProcA(h, m, w, l);
}
static void take74(HWND h)
{
    LONG_PTR old = GetPropA(h, P_OLD) ? 0 : GetWindowLongPtrA(h, -4 /* GWLP_WNDPROC */);
    if (old && SetPropA(h, P_OLD, (HANDLE)old)) SetWindowLongPtrA(h, -4, (LONG_PTR)proc74);
}
/* a static control has been made (shimapi143.c) */
void rexsh_static_pic(HWND h) { if (empty74(h)) take74(h); }
/* SendMessage(h, m, w, l) on NT 3.x: 1 when the message was changed (an
 * icon through STM_SETIMAGE / STM_GETIMAGE); a static control that is sent
 * a bitmap is prepared here and then gets the message as it is */
int rexsh_static_image(HWND h, UINT *m, WPARAM *w, LPARAM *l)
{
    char cls[16]; DWORD pid = 0, v = GetVersion();
    if (*m != RX_STM_SETIMAGE && *m != RX_STM_GETIMAGE) return 0;
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) >= 4) return 0;
    if (!GetClassNameA(h, cls, sizeof cls) || lstrcmpiA(cls, "Static")) return 0;
    if (*w == IMAGE_ICON) {
        if (*m == RX_STM_SETIMAGE) { *m = RX_STM_SETICON; *w = (WPARAM)*l; *l = 0; }
        else { *m = RX_STM_GETICON; *w = 0; *l = 0; }
        return 1;
    }
    if (*w != IMAGE_BITMAP || *m != RX_STM_SETIMAGE || GetPropA(h, P_OLD)) return 0;
    GetWindowThreadProcessId(h, &pid);
    if (pid != GetCurrentProcessId()) return 0;
    take74(h);
    return 0;
}
