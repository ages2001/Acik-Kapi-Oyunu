/* pgradt.c - path gradient brushes of GDI+: what Explorer++ fills its lower pane with (the centre in a corner), a centre in the
 * middle, a focus, blend, preset colours, gamma; the status of every call and some points.  PGRADT OUT.TXT [stay]
 * by the Retro Driver Consortium (initial development: ages2001) */
#include <windows.h>
#include <stdio.h>
#include <string.h>
typedef struct { UINT v; void *cb; BOOL a, b; } GSI; typedef struct { float x, y; } PTF;
static HMODULE g; static FILE *o;
#define F(n) (GetProcAddress(g, #n))
typedef int (WINAPI *P1)(void *); typedef int (WINAPI *P2)(void *, void *); typedef int (WINAPI *P3)(void *, const void *, void *); typedef int (WINAPI *PI)(void *, int); typedef int (WINAPI *PR)(void *, int, int, int, int);
typedef int (WINAPI *PL)(void *, void *, int, int, int, int); typedef int (WINAPI *PF)(HDC, void **); typedef int (WINAPI *PFF)(void *, float, float); typedef int (WINAPI *PB)(void *, const void *, const float *, int); typedef int (WINAPI *PIP)(int, void **);
static void one(const char *t, HDC dc, int kind)
{
    void *gr = NULL, *pa = NULL, *br = NULL; int st[8], n = 1, i, j; DWORD sur = 0xFF005E8AUL; PTF c; RECT all;
    static const float fac[3] = { 0, 1.0f, 0.5f }, pos[3] = { 0, 0.5f, 1.0f }; static const DWORD pre[3] = { 0xFFFF0000UL, 0xFF00FF00UL, 0xFF0000FFUL };
    SetRect(&all, 0, 0, 200, 80); FillRect(dc, &all, (HBRUSH)GetStockObject(GRAY_BRUSH)); memset(st, 0, sizeof st);
    st[0] = ((PF)F(GdipCreateFromHDC))(dc, &gr); st[1] = ((PIP)F(GdipCreatePath))(0, &pa); st[2] = ((PR)F(GdipAddPathRectangleI))(pa, 0, 0, 200, 80); st[3] = ((P2)F(GdipCreatePathGradientFromPath))(pa, &br);
    c.x = kind ? 100.0f : 0; c.y = kind ? 40.0f : 0; st[4] = ((P2)F(GdipSetPathGradientCenterPoint))(br, &c); st[5] = ((P2)F(GdipSetPathGradientCenterColor))(br, (void *)0xFFFFFFFFUL); st[6] = ((P3)F(GdipSetPathGradientSurroundColorsWithCount))(br, &sur, &n);
    if (kind == 2) i = ((PFF)F(GdipSetPathGradientFocusScales))(br, 0.5f, 0.5f); else if (kind == 3) i = ((PB)F(GdipSetPathGradientBlend))(br, fac, pos, 3); else if (kind == 4) i = ((PB)F(GdipSetPathGradientPresetBlend))(br, pre, pos, 3); else if (kind == 5) i = ((PI)F(GdipSetPathGradientGammaCorrection))(br, 1); else i = 0;
    st[7] = ((PL)F(GdipFillRectangleI))(gr, br, 0, 0, 200, 80); ((P1)F(GdipDeleteBrush))(br); ((P1)F(GdipDeletePath))(pa); ((P1)F(GdipDeleteGraphics))(gr); GdiFlush();
    fprintf(o, "%-28s status %d%d%d%d%d%d%d %d %d :", t, st[0], st[1], st[2], st[3], st[4], st[5], st[6], i, st[7]);
    for (j = 5; j < 80; j += 35) { for (i = 5; i < 200; i += 47) fprintf(o, " %06lx", GetPixel(dc, i, j)); fprintf(o, j < 70 ? " |" : "\n"); }
    fflush(o);
}
/* the pane itself: a bitmap for each size, the first ones empty; a line above in a pen of its own */
static void pane(HDC dc, HDC m, int w, int h)
{
    static HBITMAP old; HBITMAP b = CreateCompatibleBitmap(dc, w, h), was; void *gr = NULL, *pa = NULL, *br = NULL, *pen = NULL; int st[9], n = 1, z[2] = { 0, 0 }; DWORD sur = 0xFF005E8AUL; BITMAP bm;
    if (old) DeleteObject(old);
    old = b; was = SelectObject(m, b); memset(&bm, 0, sizeof bm); GetObjectA(b, sizeof bm, &bm);
    st[0] = ((PF)F(GdipCreateFromHDC))(m, &gr); st[1] = ((PIP)F(GdipCreatePath))(0, &pa); st[2] = ((PR)F(GdipAddPathRectangleI))(pa, 0, 0, w, h); st[3] = ((P2)F(GdipCreatePathGradientFromPath))(pa, &br);
    st[4] = ((P2)F(GdipSetPathGradientCenterPointI))(br, z); st[5] = ((P2)F(GdipSetPathGradientCenterColor))(br, (void *)0xFFFFFFFFUL); st[6] = ((P3)F(GdipSetPathGradientSurroundColorsWithCount))(br, &sur, &n);
    st[7] = ((PL)F(GdipFillRectangleI))(gr, br, 0, 0, w, h); ((int (WINAPI *)(DWORD, float, int, void **))F(GdipCreatePen1))(0xFFFF0000UL, 1.0f, 0, &pen); st[8] = ((PL)F(GdipDrawLineI))(gr, pen, 0, 0, w, 0);
    if (pen) ((P1)F(GdipDeletePen))(pen);
    if (br) ((P1)F(GdipDeleteBrush))(br);
    ((P1)F(GdipDeletePath))(pa); ((P1)F(GdipDeleteGraphics))(gr);
    fprintf(o, "pane %4d x %3d: bitmap %p %ldx%ld, %d bits, was %p; status %d%d%d%d%d%d%d %d %d; %06lx %06lx %06lx\n", w, h, b, bm.bmWidth, bm.bmHeight, bm.bmBitsPixel * bm.bmPlanes, was, st[0], st[1], st[2], st[3], st[4], st[5], st[6], st[7], st[8], GetPixel(m, 3, 3), GetPixel(m, w / 2, h / 2), GetPixel(m, w - 3, h - 3));
    SelectObject(m, was); fflush(o);
}
static const char *const nm[6] = { "centre in a corner", "centre in the middle", "focus 0.5", "blend 0 1 0.5", "preset red green blue", "gamma" };
int main(int ac, char **av)
{
    GSI si; ULONG_PTR tok; HWND w; HDC dc, m; HBITMAP b; MSG q; DWORD e; int i;
    o = fopen(ac > 1 ? av[1] : "C:\\PGRADT.TXT", "w"); if (!o) return 99;
    g = LoadLibraryA("GDIPLUS.DLL"); memset(&si, 0, sizeof si); si.v = 1; if (!g || ((int (WINAPI *)(ULONG_PTR *, GSI *, void *))F(GdiplusStartup))(&tok, &si, NULL)) { fprintf(o, "no GDI+\n"); return 1; }
    w = CreateWindowExA(8, "STATIC", "pgradt", WS_POPUP | WS_VISIBLE, 40, 40, 420, 260, NULL, NULL, GetModuleHandleA(NULL), NULL); UpdateWindow(w);
    e = GetTickCount() + 300; while (GetTickCount() < e) { while (PeekMessageA(&q, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&q); Sleep(20); }
    dc = GetDC(w); one("window: centre in a corner", dc, 0); m = CreateCompatibleDC(dc); b = CreateCompatibleBitmap(dc, 200, 80); SelectObject(m, b);
    for (i = 0; i < 6; i++) { one(nm[i], m, i); BitBlt(dc, 5 + (i & 1) * 205, 5 + (i >> 1) * 85, 200, 80, m, 0, 0, SRCCOPY); }
    { HDC p = CreateCompatibleDC(dc); pane(dc, p, 0, 0); pane(dc, p, 0, 88); pane(dc, p, 608, 0); pane(dc, p, 608, 88); pane(dc, p, 608, 90); }
    fprintf(o, "END\n"); fclose(o); Sleep(ac > 2 ? 30000 : 500); return 0;
}
