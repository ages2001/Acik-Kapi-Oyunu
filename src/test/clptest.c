/*
 * clptest.c - guest probe: clip regions of a memory DC, step by step
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   CLPTEST            one line a step; the same lines on every Windows
 *
 * What a drawing library does when it draws nested elements: move the origin,
 * keep the clip region, make it smaller, put the kept one back - and that the
 * smaller one may be empty.  (Office 2007's ribbon on Windows NT 3.1.)
 */
#include <windows.h>
#include <stdio.h>
static HDC d; static int n;
static void say(const char *what, int ret)
{
    RECT r, c; HRGN g = CreateRectRgn(1, 2, 3, 4); int b, k, t; POINT v, w;
    SetRect(&r, -9, -9, -9, -9); SetRect(&c, -9, -9, -9, -9);
    b = GetClipBox(d, &r); k = GetClipRgn(d, g); t = GetRgnBox(g, &c); GetViewportOrgEx(d, &v); GetWindowOrgEx(d, &w);
    printf("%2d %-34s %d | box %d %ld,%ld-%ld,%ld | rgn %d type %d %ld,%ld-%ld,%ld | vp %ld,%ld wo %ld,%ld\n", ++n, what, ret, b == 3 ? 2 : b, r.left, r.top, r.right, r.bottom,
        k, t, c.left, c.top, c.right, c.bottom, v.x, v.y, w.x, w.y);
    DeleteObject(g);
}
#define S(x) say(#x, (int)(x))
int main(void)
{
    HDC s = GetDC(NULL); HBITMAP b = CreateCompatibleBitmap(s, 640, 164); HRGN r, k, e; int i;
    d = CreateCompatibleDC(s); SelectObject(d, b);
    S(1);
    r = CreateRectRgn(0, 0, 52, 52); k = CreateRectRgn(0, 0, 0, 0); e = CreateRectRgn(0, 0, 0, 0);
    S(SelectClipRgn(d, r)); S(SetWindowOrgEx(d, 0, 4, NULL)); S(SaveDC(d)); S(SetWindowOrgEx(d, 0, -57, NULL));
    S(GetClipRgn(d, k)); S(IntersectClipRect(d, 0, 0, 640, 103)); S(GetClipRgn(d, e)); S(SelectClipRgn(d, k)); S(IntersectClipRect(d, 0, 0, 640, 103));
    S(ExtSelectClipRgn(d, k, RGN_COPY)); S(IntersectClipRect(d, 0, 0, 640, 103)); S(SaveDC(d)); S(IntersectClipRect(d, 0, 0, 10, 10)); S(RestoreDC(d, -1));
    S(ExtSelectClipRgn(d, r, RGN_OR)); S(ExtSelectClipRgn(d, NULL, RGN_COPY)); S(SelectClipRgn(d, r)); S(IntersectClipRect(d, 0, 0, 640, 103)); S(SelectClipRgn(d, NULL)); S(SelectClipRgn(d, r));
    S(RestoreDC(d, -1)); S(RestoreDC(d, -1));
    SetRectRgn(e, 0, 0, 0, 0); S(SelectClipRgn(d, r)); S(SelectClipRgn(d, e)); S(SelectClipRgn(d, r)); S(ExtSelectClipRgn(d, e, RGN_AND)); S(ExtSelectClipRgn(d, r, RGN_COPY));
    S(SaveDC(d)); S(ExtSelectClipRgn(d, e, RGN_AND)); S(RestoreDC(d, -1)); S(OffsetClipRgn(d, 5, 5)); S(ExcludeClipRect(d, -100, -100, 700, 700)); S(ExtSelectClipRgn(d, r, RGN_COPY));
    S(SetViewportOrgEx(d, 10, 20, NULL)); S(SetWindowOrgEx(d, 0, 0, NULL)); S(IntersectClipRect(d, 0, 0, 10, 10)); S(OffsetViewportOrgEx(d, 3, 3, NULL)); S(OffsetWindowOrgEx(d, 3, 3, NULL)); S(SelectClipRgn(d, NULL));
    S(ExtSelectClipRgn(d, r, RGN_DIFF)); S(ExtSelectClipRgn(d, r, RGN_XOR)); S(ExtSelectClipRgn(d, r, RGN_AND)); S(PtVisible(d, 0, 0));
    for (i = 0; i < 1; i++) { S(CombineRgn(k, r, e, RGN_AND)); S(SelectClipRgn(d, k)); S(GetClipRgn(d, k)); S(IntersectClipRect(d, 0, 0, 100, 100)); }
    return 0;
}
