/* gptabt.c - what SumatraPDF's tabs ask of GDI+: a cross in "source copy" with smooth edges, a text in "source over" with
 * smooth letters, on a window's DC and on a compatible bitmap; counts the points that are not white, all and in the middle row.
 * GPTABT OUT.TXT; by the Retro Driver Consortium (initial development: ages2001) */
#include <windows.h>
#include <stdio.h>
#include <string.h>
typedef struct { UINT v; void *cb; BOOL a, b; } GSI; typedef struct { float x, y, w, h; } RF;
static HMODULE g; static FILE *o;
#define F(n) (GetProcAddress(g, #n))
typedef int (WINAPI *P2)(void *, void *); typedef int (WINAPI *PI)(void *, int); typedef int (WINAPI *PL)(void *, void *, int, int, int, int);
typedef int (WINAPI *PDS)(void *, const WCHAR *, int, void *, const RF *, void *, void *); typedef int (WINAPI *PF)(HDC, void **); typedef int (WINAPI *PB)(DWORD, void **); typedef int (WINAPI *PP)(DWORD, float, int, void **); typedef int (WINAPI *P1)(void *);
typedef int (WINAPI *PPB)(void *, float, int, void **);
static void count(const char *t, HDC dc, int x, int y, int w, int h)
{
    int i, j, n = 0, l = w, r = -1, tp = h, b = -1;
    for (j = 0; j < h; j++) for (i = 0; i < w; i++) if (GetPixel(dc, x + i, y + j) != RGB(255, 255, 255)) { n++; if (i < l) l = i; if (i > r) r = i; if (j < tp) tp = j; if (j > b) b = j; }
    fprintf(o, "%-44s %4d points, %d,%d - %d,%d\n", t, n, l, tp, r, b); fflush(o);
}
static void draw(const char *where, HDC dc)
{
    static const int smooth[2] = { 0, 2 }, hint[3] = { 0, 3, 5 }; int c, s, st[8]; char t[80]; void *gr, *br, *pen, *font, *sf; RF rc; RECT all; HFONT hf = CreateFontA(-12, 0, 0, 0, 400, 0, 0, 0, 0, 0, 0, 0, 0, "Segoe UI");
    SetRect(&all, 0, 0, 200, 40);
    for (s = 0; s < 2; s++) for (c = 0; c < 2; c++) {
        FillRect(dc, &all, (HBRUSH)GetStockObject(WHITE_BRUSH)); memset(st, 0, sizeof st);
        st[0] = ((PF)F(GdipCreateFromHDC))(dc, &gr); ((PI)F(GdipSetSmoothingMode))(gr, smooth[s]); ((PI)F(GdipSetCompositingMode))(gr, c); ((PB)F(GdipCreateSolidFill))(0xFF000000UL, &br);
        st[1] = ((PPB)F(GdipCreatePen2))(br, 1.0f, 0, &pen); st[2] = ((PL)F(GdipDrawLineI))(gr, pen, 10, 10, 18, 18); ((PL)F(GdipDrawLineI))(gr, pen, 18, 10, 10, 18);
        ((P1)F(GdipDeletePen))(pen); ((P1)F(GdipDeleteBrush))(br); ((P1)F(GdipDeleteGraphics))(gr); GdiFlush();
        sprintf(t, "%s: cross, %s, %s: %d", where, s ? "smooth" : "plain", c ? "source copy" : "source over", st[2]); count(t, dc, 0, 0, 40, 40);
    }
    for (s = 0; s < 6; s++) {                                    /* wider pens, and with the "high quality" of compositing */
        static const float wd[3] = { 1.0f, 1.5f, 2.0f };
        FillRect(dc, &all, (HBRUSH)GetStockObject(WHITE_BRUSH));
        ((PF)F(GdipCreateFromHDC))(dc, &gr); ((PI)F(GdipSetCompositingMode))(gr, 1); if (s > 2) ((PI)F(GdipSetCompositingQuality))(gr, 2); ((PI)F(GdipSetSmoothingMode))(gr, 2); ((PI)F(GdipSetPageUnit))(gr, 2); ((PI)F(GdipSetTextRenderingHint))(gr, 5);
        ((PB)F(GdipCreateSolidFill))(0xFFFFFFFFUL, &br); ((PL)F(GdipFillRectangleI))(gr, br, 0, 0, 40, 40); ((P2)F(GdipSetSolidFillColor))(br, (void *)0xFF000000UL);
        ((PPB)F(GdipCreatePen2))(br, wd[s % 3], 0, &pen); ((PL)F(GdipDrawLineI))(gr, pen, 10, 10, 18, 18); ((PL)F(GdipDrawLineI))(gr, pen, 18, 10, 10, 18);
        ((P1)F(GdipDeletePen))(pen); ((P1)F(GdipDeleteBrush))(br); ((P1)F(GdipDeleteGraphics))(gr); GdiFlush();
        sprintf(t, "%s: cross, pen %d/10, quality %d", where, (int)(wd[s % 3] * 10), s > 2 ? 2 : 0); count(t, dc, 0, 0, 40, 40);
    }
    for (s = 0; s < 3; s++) for (c = 0; c < 2; c++) {
        SelectObject(dc, hf); FillRect(dc, &all, (HBRUSH)GetStockObject(WHITE_BRUSH));
        ((PF)F(GdipCreateFromHDC))(dc, &gr); ((PI)F(GdipSetSmoothingMode))(gr, 2); ((PI)F(GdipSetTextRenderingHint))(gr, hint[s]); ((PB)F(GdipCreateSolidFill))(0xFF000000UL, &br); ((PI)F(GdipSetPageUnit))(gr, 2);
        st[0] = ((PF)F(GdipCreateFontFromDC))(dc, &font); st[1] = ((P1)F(GdipStringFormatGetGenericDefault))(&sf); { void *s2; ((P2)F(GdipCloneStringFormat))(sf, &s2); sf = s2; } ((PI)F(GdipSetStringFormatFlags))(sf, 0x1000); ((PI)F(GdipSetStringFormatLineAlign))(sf, 1); ((PI)F(GdipSetStringFormatTrimming))(sf, 3);
        rc.x = 8; rc.y = 0; rc.w = c ? 100.0f : 180.0f; rc.h = 24; st[2] = ((PDS)F(GdipDrawString))(gr, L"TEST.PDF", -1, font, &rc, sf, br); GdiFlush();
        ((P1)F(GdipDeleteFont))(font); ((P1)F(GdipDeleteBrush))(br); ((P1)F(GdipDeleteGraphics))(gr); SelectObject(dc, GetStockObject(SYSTEM_FONT));
        sprintf(t, "%s: text, hint %d, width %d: %d %d", where, hint[s], (int)rc.w, st[0], st[2]); count(t, dc, 0, 0, 200, 40);
    }
}
int main(int ac, char **av)
{
    GSI si; ULONG_PTR tok; HWND w; HDC dc, m; HBITMAP b; MSG q; DWORD e;
    o = fopen(ac > 1 ? av[1] : "C:\\GPTABT.TXT", "w"); if (!o) return 99;
    g = LoadLibraryA("GDIPLUS.DLL"); memset(&si, 0, sizeof si); si.v = 1; if (!g || ((int (WINAPI *)(ULONG_PTR *, GSI *, void *))F(GdiplusStartup))(&tok, &si, NULL)) { fprintf(o, "no GDI+\n"); return 1; }
    w = CreateWindowExA(8, "STATIC", "gptabt", WS_POPUP | WS_VISIBLE, 40, 40, 220, 60, NULL, NULL, GetModuleHandleA(NULL), NULL); UpdateWindow(w);
    e = GetTickCount() + 300; while (GetTickCount() < e) { while (PeekMessageA(&q, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&q); Sleep(20); }
    dc = GetDC(w); draw("window", dc); m = CreateCompatibleDC(dc); b = CreateCompatibleBitmap(dc, 220, 60); SelectObject(m, b); draw("bitmap", m);
    { XFORM x = { 1.0f, 0, 0, 1.0f, -4.0f, -2.0f }; SetGraphicsMode(m, GM_ADVANCED); draw("advanced mode", m); SetWorldTransform(m, &x); draw("moved 4,2", m); ModifyWorldTransform(m, NULL, MWT_IDENTITY); }
    BitBlt(dc, 0, 0, 200, 40, m, 0, 0, SRCCOPY); fclose(o); Sleep(ac > 2 ? 20000 : 500); return 0;
}
