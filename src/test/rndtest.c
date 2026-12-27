/* rndtest.c - RetroExtender (REX) by the Retro Driver Consortium (initial development: ages2001), GPL-2.0
 * GetRandomRgn(dc, rgn, 4), the visible region (GDI+ clips to it), and the
 * clip box: a window alone, covered in part by another window, uncovered. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
typedef int (WINAPI *RR)(HDC, HRGN, INT); static RR rr; static HINSTANCE hi;
static void look(const char *t, HWND h, HDC dc)
{
    HRGN g = CreateRectRgn(1, 2, 3, 4); RECT b, c, w; int r, k, n, i; static union { RGNDATA d; char x[4000]; } u;
    SetLastError(0); r = rr(dc, g, 4); GetRgnBox(g, &b); k = GetClipBox(dc, &c); GetWindowRect(h, &w); n = GetRegionData(g, sizeof u, &u.d);
    printf("%-26s r %d box %ld,%ld-%ld,%ld rects %ld | clip %d %ld,%ld-%ld,%ld | window %ld,%ld", t, r, b.left, b.top, b.right, b.bottom, n ? u.d.rdh.nCount : -1L, k, c.left, c.top, c.right, c.bottom, w.left, w.top);
    if (n) for (i = 0; i < (int)u.d.rdh.nCount && i < 4; i++) { RECT *q = (RECT *)u.d.Buffer + i; printf(" [%ld,%ld-%ld,%ld]", q->left, q->top, q->right, q->bottom); }
    r = GetClipRgn(dc, g); printf(" cliprgn %d\n", r);
    DeleteObject(g);
}
static void run(const char *cls, UINT style)
{
    WNDCLASSA c; HWND h, o, k; HDC dc, d2; PAINTSTRUCT p; HRGN g;
    ZeroMemory(&c, sizeof c); c.style = style; c.lpfnWndProc = DefWindowProcA; c.hInstance = hi; c.lpszClassName = cls; c.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1); RegisterClassA(&c);
    printf("== class style %x\n", style);
    h = CreateWindowExA(8, cls, "", WS_POPUP | WS_VISIBLE | WS_CLIPCHILDREN, 100, 60, 200, 150, 0, 0, hi, 0);
    k = CreateWindowExA(0, cls, "", WS_CHILD | WS_VISIBLE, 20, 30, 150, 100, h, 0, hi, 0);
    dc = GetDC(k); look("child, GetDC", k, dc);
    o = CreateWindowExA(8, "STATIC", "", WS_POPUP | WS_VISIBLE, 150, 80, 60, 40, 0, 0, hi, 0);
    look("covered, same DC", k, dc); d2 = GetDC(k); look("covered, new DC", k, d2); ReleaseDC(k, d2);
    ShowWindow(o, SW_HIDE); look("uncovered, same DC", k, dc); d2 = GetDC(k); look("uncovered, new DC", k, d2); ReleaseDC(k, d2);
    BeginPaint(k, &p); look("BeginPaint", k, p.hdc); EndPaint(k, &p);
    g = CreateRectRgn(30, 30, 90, 90); SelectClipRgn(dc, g); look("clip region 30,30-90,90", k, dc); SelectClipRgn(dc, 0); look("clip region gone", k, dc);
    SetViewportOrgEx(dc, 5, 7, 0); look("viewport 5,7", k, dc); SetViewportOrgEx(dc, 0, 0, 0); DeleteObject(g);
    ReleaseDC(k, dc); DestroyWindow(o); DestroyWindow(h);
}
int main(void)
{
    HDC m = CreateCompatibleDC(0); HBITMAP b = CreateBitmap(50, 40, 1, 1, 0); HRGN g; RECT r; int n;
    hi = GetModuleHandleA(0); rr = (RR)GetProcAddress(GetModuleHandleA("GDI32"), "GetRandomRgn");
    if (!rr) { printf("no GetRandomRgn\n"); return 0; }
    run("RexRnd1", 0); run("RexRnd2", CS_OWNDC); run("RexRnd3", CS_HREDRAW | CS_VREDRAW | CS_CLASSDC);
    SelectObject(m, b); g = CreateRectRgn(1, 2, 3, 4); n = rr(m, g, 4); GetRgnBox(g, &r); printf("memory DC 50x40: r %d box %ld,%ld-%ld,%ld\n", n, r.left, r.top, r.right, r.bottom);
    return 0;
}
