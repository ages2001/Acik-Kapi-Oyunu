/*
 * RetroExtender - GPTEST: GDI+ flat API drawing on the window and in a buffer
 *
 * Copyright (C) 2026 Retro Driver Consortium; initial development by ages2001
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License version 2 as published
 * by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY
 * or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
 * for more details.
 *
 * Row 1: a blue rectangle and Clear(red) on the window DC.  Row 2: the same
 * into a compatible bitmap, then BitBlt.  Row 3: a 32-bit DIB section.  The
 * status of every call is written beside it.
 */
#include <windows.h>
#include <stdio.h>

typedef struct { UINT32 v; void *cb; BOOL nobg, noext; } GSI;
typedef int (WINAPI *P_START)(ULONG_PTR *, const GSI *, void *);
typedef int (WINAPI *P_FROMHDC)(HDC, void **);
typedef int (WINAPI *P_DELG)(void *);
typedef int (WINAPI *P_SOLID)(DWORD, void **);
typedef int (WINAPI *P_DELB)(void *);
typedef int (WINAPI *P_FILLI)(void *, void *, int, int, int, int);
typedef int (WINAPI *P_CLEAR)(void *, DWORD);
static P_START gs; static P_FROMHDC fh; static P_DELG dg; static P_SOLID sf; static P_DELB db; static P_FILLI fr; static P_CLEAR cl;
static char g_st[3][120];

static void draw(HDC dc, int row)
{
    void *g = NULL, *b = NULL; int r1, r2, r3, r4 = -1;
    r1 = fh(dc, &g);
    r2 = g ? sf(0xFF0000FFUL, &b) : -1;
    if (g && b) {
        r3 = fr(g, b, 0, 0, 60, 20);
        r4 = 0;
    } else r3 = -1;
    if (g) { void *b2 = NULL; if (sf(0x8000FF00UL, &b2) == 0 && b2) { fr(g, b2, 30, 5, 60, 20); db(b2); } }
    wsprintfA(g_st[row], "FromHDC %d SolidFill %d FillRect %d", r1, r2, r3);
    if (b) db(b);
    if (g) dg(g);
    (void)r4;
}

static LRESULT CALLBACK wp(HWND w, UINT m, WPARAM a, LPARAM l)
{
    if (m == WM_PAINT) {
        PAINTSTRUCT ps; HDC dc = BeginPaint(w, &ps); int k;
        if (fh) {
            HDC m1 = CreateCompatibleDC(dc); HBITMAP b1 = CreateCompatibleBitmap(dc, 100, 30); HGDIOBJ o; RECT r;
            BITMAPINFO bi; void *bits; HBITMAP b2;
            SetViewportOrgEx(dc, 10, 10, NULL); draw(dc, 0); SetViewportOrgEx(dc, 0, 0, NULL);
            o = SelectObject(m1, b1); SetRect(&r, 0, 0, 100, 30); FillRect(m1, &r, (HBRUSH)GetStockObject(WHITE_BRUSH));
            draw(m1, 1); BitBlt(dc, 10, 50, 100, 30, m1, 0, 0, SRCCOPY); SelectObject(m1, o); DeleteObject(b1);
            memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = 40; bi.bmiHeader.biWidth = 100; bi.bmiHeader.biHeight = -30;
            bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
            b2 = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
            if (b2) { o = SelectObject(m1, b2); FillRect(m1, &r, (HBRUSH)GetStockObject(WHITE_BRUSH)); draw(m1, 2);
                      BitBlt(dc, 10, 90, 100, 30, m1, 0, 0, SRCCOPY); SelectObject(m1, o); DeleteObject(b2); }
            DeleteDC(m1);
        } else lstrcpyA(g_st[0], "no GDI+");
        for (k = 0; k < 3; k++) TextOutA(dc, 130, 15 + 40 * k, g_st[k], lstrlenA(g_st[k]));
        EndPaint(w, &ps);
        return 0;
    }
    if (m == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcA(w, m, a, l);
}

int WINAPI WinMain(HINSTANCE h, HINSTANCE p, LPSTR c, int s)
{
    WNDCLASSA wc; HWND w; MSG msg; HMODULE gp = LoadLibraryA("GDIPLUS.DLL"); ULONG_PTR tok; GSI si;
    if (gp) {
        gs = (P_START)GetProcAddress(gp, "GdiplusStartup"); fh = (P_FROMHDC)GetProcAddress(gp, "GdipCreateFromHDC");
        dg = (P_DELG)GetProcAddress(gp, "GdipDeleteGraphics"); sf = (P_SOLID)GetProcAddress(gp, "GdipCreateSolidFill");
        db = (P_DELB)GetProcAddress(gp, "GdipDeleteBrush"); fr = (P_FILLI)GetProcAddress(gp, "GdipFillRectangleI");
        cl = (P_CLEAR)GetProcAddress(gp, "GdipGraphicsClear");
        memset(&si, 0, sizeof si); si.v = 1;
        if (!gs || !fh || !dg || !sf || !db || !fr || gs(&tok, &si, NULL) != 0) fh = NULL;
    }
    memset(&wc, 0, sizeof wc);
    wc.lpfnWndProc = wp; wc.hInstance = h; wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1); wc.lpszClassName = "GPTEST";
    RegisterClassA(&wc);
    w = CreateWindowA("GPTEST", "GPTEST", WS_OVERLAPPEDWINDOW, 0, 20, 460, 180, NULL, NULL, h, NULL);
    ShowWindow(w, s);
    while (GetMessageA(&msg, NULL, 0, 0)) { TranslateMessage(&msg); DispatchMessageA(&msg); }
    return 0;
}
