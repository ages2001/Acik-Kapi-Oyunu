/*
 * RetroExtender - TBTEST: toolbars with the common controls' standard bitmaps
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
 * Row 1: CreateToolbarEx(HINST_COMMCTRL, IDB_VIEW_SMALL_COLOR) with the
 * "parent folder" image, as 7-Zip's address bar makes it.  Row 2: the same
 * with IDB_STD_SMALL_COLOR (cut, copy, paste).  Row 3: TB_LOADIMAGES.
 * Row 4: the bitmap resource loaded by the program and given as HBITMAP.
 */
#define _WIN32_IE 0x0600
#include <windows.h>
#include <commctrl.h>

#ifndef HINST_COMMCTRL
#define HINST_COMMCTRL ((HINSTANCE)-1)
#endif

static char g_log[4][120]; static int g_sv;
static LRESULT CALLBACK cwp(HWND w, UINT m, WPARAM a, LPARAM l)
{
    if (m == WM_ERASEBKGND) {
        POINT pt, po, p2; HWND par = GetParent(w); LRESULT r; int k = (int)GetWindowLongA(w, GWL_ID) - 50, sv = 0; RECT c0, c1;
        pt.x = pt.y = 0; po.x = po.y = p2.x = p2.y = -99;
        MapWindowPoints(w, par, &pt, 1);
        OffsetWindowOrgEx((HDC)a, pt.x, pt.y, &po);
        if (g_sv) sv = SaveDC((HDC)a);
        GetClipBox((HDC)a, &c0);
        r = SendMessageA(par, WM_ERASEBKGND, a, l);
        if (sv) RestoreDC((HDC)a, sv);
        SetWindowOrgEx((HDC)a, po.x, po.y, NULL);
        GetWindowOrgEx((HDC)a, &p2); GetClipBox((HDC)a, &c1);
        if (k >= 0 && k < 4) wsprintfA(g_log[k], "c%d map (%ld,%ld) old (%ld,%ld) aft (%ld,%ld) clip %d,%d-%d,%d -> %d,%d-%d,%d", k, pt.x, pt.y, po.x, po.y, p2.x, p2.y,
                                       c0.left, c0.top, c0.right, c0.bottom, c1.left, c1.top, c1.right, c1.bottom);
        return 1;
    }
    if (m == WM_PAINT) {
        PAINTSTRUCT ps; HDC dc = BeginPaint(w, &ps); RECT r; HBRUSH b = CreateSolidBrush(RGB(255, 0, 0));
        SetRect(&r, 2, 2, 20, 20); FillRect(dc, &r, b); DeleteObject(b);
        EndPaint(w, &ps); return 0;
    }
    return DefWindowProcA(w, m, a, l);
}
static HWND g_t[4]; static HIMAGELIST g_il, g_il32;
/* ReactOS toolbar's TOOLBAR_DrawMasked (disabled button, no disabled list), step by step */
static void masked(HDC hdc, int x, int y)
{
    int cx = 16, cy = 16; HBITMAP hbmMask, hbmImage; HDC hdcMask, hdcImage; HBRUSH b;
    typedef HBRUSH (WINAPI *GSB)(int); GSB gsb = (GSB)GetProcAddress(GetModuleHandleA("USER32.DLL"), "GetSysColorBrush");
    hdcImage = CreateCompatibleDC(hdc); hbmImage = CreateCompatibleBitmap(hdc, cx, cy); SelectObject(hdcImage, hbmImage);
    ImageList_DrawEx(g_il, 8, hdcImage, 0, 0, cx, cy, RGB(255, 255, 255), RGB(0, 0, 0), ILD_TRANSPARENT);
    BitBlt(hdc, x, y, cx, cy, hdcImage, 0, 0, SRCCOPY);                               /* 1: the image on white */
    hdcMask = CreateCompatibleDC(0); hbmMask = CreateBitmap(cx, cy, 1, 1, NULL); SelectObject(hdcMask, hbmMask);
    ImageList_DrawEx(g_il, 8, hdcMask, 0, 0, cx, cy, RGB(255, 255, 255), RGB(0, 0, 0), ILD_MASK);
    BitBlt(hdc, x + 20, y, cx, cy, hdcMask, 0, 0, SRCCOPY);                           /* 2: its mask */
    SetBkColor(hdcImage, RGB(255, 255, 255));
    BitBlt(hdcMask, 0, 0, cx, cy, hdcImage, 0, 0, NOTSRCERASE);
    BitBlt(hdc, x + 40, y, cx, cy, hdcMask, 0, 0, SRCCOPY);                           /* 3: white pixels removed */
    SetBkColor(hdc, RGB(255, 255, 255));
    b = gsb ? gsb(COLOR_3DHILIGHT) : (HBRUSH)GetStockObject(WHITE_BRUSH);
    SelectObject(hdc, b);
    BitBlt(hdc, x + 61, y + 1, cx, cy, hdcMask, 0, 0, 0xE20746);
    b = gsb ? gsb(COLOR_3DSHADOW) : (HBRUSH)GetStockObject(GRAY_BRUSH);
    SelectObject(hdc, b);
    BitBlt(hdc, x + 60, y, cx, cy, hdcMask, 0, 0, 0xE20746);                        /* 4: etched */
    SelectObject(hdc, GetStockObject(WHITE_BRUSH));
    DeleteObject(hbmImage); DeleteDC(hdcImage); DeleteObject(hbmMask); DeleteDC(hdcMask);
} static int g_n[4]; static DWORD g_fl = TBSTYLE_FLAT; static int g_rev, g_er, g_one, g_dis;
static HWND tb(HWND p, int id, HINSTANCE bi, UINT_PTR bid, int i0, int y)
{
    TBBUTTON b[3]; HWND t; int k;
    memset(b, 0, sizeof b);
    for (k = 0; k < 3; k++) { b[k].iBitmap = i0 + k; b[k].idCommand = 100 + k; b[k].fsState = (g_dis && k == 0) ? 0 : TBSTATE_ENABLED; b[k].fsStyle = TBSTYLE_BUTTON; }
    t = CreateToolbarEx(p, WS_CHILD | WS_VISIBLE | CCS_NORESIZE | CCS_NODIVIDER | CCS_NOPARENTALIGN | g_fl,
                        id, 11, bi, bid, b, 3, 0, 0, 0, 0, sizeof(TBBUTTON));
    if (t) MoveWindow(t, 10, y, 120, 26, TRUE);
    return t;
}

static LRESULT CALLBACK wp(HWND w, UINT m, WPARAM a, LPARAM l)
{
    if (m == WM_CREATE) {
        HWND t; TBBUTTON b[3]; int k; HMODULE cc; HBITMAP hb = NULL; TBADDBITMAP ab;
        if (g_one == 2) {
            WNDCLASSA wc; int k;
            memset(&wc, 0, sizeof wc); wc.lpfnWndProc = cwp; wc.hInstance = GetModuleHandleA(NULL); wc.lpszClassName = "TBCHILD";
            wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
            RegisterClassA(&wc);
            SetTimer(w, 1, 3000, NULL);
            for (k = 0; k < 3; k++) CreateWindowA("TBCHILD", NULL, WS_CHILD | WS_VISIBLE, 10, 10 + 30 * k, 60, 24, w, (HMENU)(INT_PTR)(50 + k), wc.hInstance, NULL);
            return 0;
        }
        if (g_one) { g_t[1] = tb(w, 2, HINST_COMMCTRL, IDB_STD_SMALL_COLOR, 0, 70); return 0; }
        if (g_rev) { g_t[1] = tb(w, 2, HINST_COMMCTRL, IDB_STD_SMALL_COLOR, 0, 40); g_t[0] = tb(w, 1, HINST_COMMCTRL, IDB_VIEW_SMALL_COLOR, 8, 10); }
        else { g_t[0] = tb(w, 1, HINST_COMMCTRL, IDB_VIEW_SMALL_COLOR, 8, 10); g_t[1] = tb(w, 2, HINST_COMMCTRL, IDB_STD_SMALL_COLOR, 0, 40); }
        t = CreateWindowExA(0, TOOLBARCLASSNAMEA, NULL, WS_CHILD | WS_VISIBLE | CCS_NORESIZE | CCS_NODIVIDER | CCS_NOPARENTALIGN | g_fl,
                            10, 70, 120, 26, w, (HMENU)3, NULL, NULL);
        g_t[2] = t;
        if (t) {
            SendMessageA(t, TB_BUTTONSTRUCTSIZE, sizeof(TBBUTTON), 0);
            SendMessageA(t, TB_LOADIMAGES, IDB_VIEW_SMALL_COLOR, (LPARAM)HINST_COMMCTRL);
            memset(b, 0, sizeof b);
            for (k = 0; k < 3; k++) { b[k].iBitmap = 8 + k; b[k].idCommand = 200 + k; b[k].fsState = (g_dis && k == 0) ? 0 : TBSTATE_ENABLED; b[k].fsStyle = TBSTYLE_BUTTON; }
            SendMessageA(t, TB_ADDBUTTONSA, 3, (LPARAM)b);
        }
        cc = GetModuleHandleA("RXCOMCTL.DLL");
        if (!cc) cc = GetModuleHandleA("COMCTL32.DLL");
        if (cc) hb = (HBITMAP)LoadImageA(cc, MAKEINTRESOURCEA(124), IMAGE_BITMAP, 0, 0, 0);
        if (hb) {
            t = CreateToolbarEx(w, WS_CHILD | WS_VISIBLE | CCS_NORESIZE | CCS_NODIVIDER | CCS_NOPARENTALIGN | g_fl,
                                4, 12, NULL, (UINT_PTR)hb, NULL, 0, 0, 0, 16, 16, sizeof(TBBUTTON));
            if (t) {
                memset(b, 0, sizeof b);
                for (k = 0; k < 3; k++) { b[k].iBitmap = 8 + k; b[k].idCommand = 300 + k; b[k].fsState = (g_dis && k == 0) ? 0 : TBSTATE_ENABLED; b[k].fsStyle = TBSTYLE_BUTTON; }
                SendMessageA(t, TB_ADDBUTTONSA, 3, (LPARAM)b);
                MoveWindow(t, 10, 100, 120, 26, TRUE);
            }
            g_t[3] = t;
        }
        (void)ab;
        return 0;
    }
    if (m == WM_PAINT) {
        PAINTSTRUCT ps; HDC dc = BeginPaint(w, &ps);
        TextOutA(dc, 150, 15, "HINST_COMMCTRL VIEW", 19);
        TextOutA(dc, 150, 45, "HINST_COMMCTRL STD", 18);
        TextOutA(dc, 150, 75, "TB_LOADIMAGES VIEW", 18);
        TextOutA(dc, 150, 105, "own HBITMAP (res 124)", 21);
        if (g_dis) {
            if (!g_il) {
                HMODULE cc = GetModuleHandleA("RXCOMCTL.DLL"); HBITMAP hb;
                if (!cc) cc = GetModuleHandleA("COMCTL32.DLL");
                g_il = ImageList_Create(16, 16, ILC_COLORDDB | ILC_MASK, 12, 4);
                hb = cc ? (HBITMAP)LoadImageA(cc, MAKEINTRESOURCEA(124), IMAGE_BITMAP, 0, 0, 0) : NULL;
                if (g_il && hb) ImageList_AddMasked(g_il, hb, RGB(192, 192, 192));
            }
            if (g_il) masked(dc, 300, 200);
            if (!g_il32) {                             /* as the ReactOS toolbar makes its list */
                HMODULE cc = GetModuleHandleA("RXCOMCTL.DLL"); HBITMAP hb;
                if (!cc) cc = GetModuleHandleA("COMCTL32.DLL");
                g_il32 = ImageList_Create(16, 16, ILC_COLOR32 | ILC_MASK, 12, 2);
                hb = cc ? (HBITMAP)LoadImageA(cc, MAKEINTRESOURCEA(124), IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION) : NULL;
                if (g_il32 && hb) { ImageList_AddMasked(g_il32, hb, GetSysColor(COLOR_BTNFACE)); DeleteObject(hb); }
            }
            if (g_il32) {
                IMAGELISTDRAWPARAMS p; IMAGEINFO ii; BITMAP bm; char t[80]; int k;
                static const DWORD st[4] = { 0, ILS_ALPHA, ILS_SATURATE, ILS_ALPHA | ILS_SATURATE };
                ImageList_Draw(g_il32, 8, dc, 100, 225, ILD_TRANSPARENT);
                for (k = 1; k < 4; k++) {
                    memset(&p, 0, sizeof p);
                    p.cbSize = sizeof p; p.himl = g_il32; p.i = 8; p.hdcDst = dc; p.x = 100 + 25 * k; p.y = 225;
                    p.rgbBk = CLR_NONE; p.rgbFg = CLR_DEFAULT; p.fStyle = ILD_TRANSPARENT; p.fState = st[k]; p.Frame = 192;
                    ImageList_DrawIndirect(&p);
                }
                {   /* REXSHIM's GdiAlphaBlend from a 32-bit DIB section, premultiplied */
                    typedef BOOL (WINAPI *AB)(HDC, int, int, int, int, HDC, int, int, int, int, DWORD);
                    AB ab = (AB)GetProcAddress(GetModuleHandleA("REXSHIM.DLL"), "GdiAlphaBlend");
                    BITMAPINFO bi; DWORD *px; HBITMAP hb; HDC m = CreateCompatibleDC(NULL); int q;
                    memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = 40; bi.bmiHeader.biWidth = 16; bi.bmiHeader.biHeight = 16;
                    bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
                    hb = CreateDIBSection(m, &bi, DIB_RGB_COLORS, (void **)&px, NULL, 0);
                    if (hb && px && ab) {
                        SelectObject(m, hb);
                        for (q = 0; q < 256; q++) px[q] = ((q % 16) >= 4 && (q % 16) < 12) ? 0xFF00C000UL : 0;
                        ab(dc, 300, 250, 16, 16, m, 0, 0, 16, 16, 0x01FF0000UL);
                        ab(dc, 320, 250, 16, 16, m, 0, 0, 16, 16, 0x01C00000UL);
                        ab(dc, 340, 250, 16, 16, m, 0, 0, 16, 16, 0x00800000UL);
                    }
                    TextOutA(dc, 360, 250, ab ? "AB 255/192/128" : "no AB", ab ? 14 : 5);
                    if (hb && px && ab) {                  /* ReactOS's alpha_blend_image, step by step */
                        HDC t = CreateCompatibleDC(NULL); DWORD *tb = NULL; HBITMAP th; char z[120]; DWORD a0, a1;
                        th = CreateDIBSection(m, &bi, DIB_RGB_COLORS, (void **)&tb, NULL, 0);
                        if (th && tb) {
                            SelectObject(t, th);
                            BitBlt(t, 0, 0, 16, 16, m, 0, 0, SRCCOPY);
                            a0 = tb[0]; a1 = tb[8 * 16 + 8];
                            for (q = 0; q < 256; q++) { DWORD al = tb[q] >> 24;
                                tb[q] = (tb[q] & 0xFF000000UL) | ((((tb[q] & 0xFF0000UL) * al / 255) & 0xFF0000UL)) |
                                        ((((tb[q] & 0xFF00UL) * al / 255) & 0xFF00UL)) | (((tb[q] & 0xFFUL) * al / 255)); }
                            ab(dc, 300, 270, 16, 16, t, 0, 0, 16, 16, 0x01FF0000UL);
                            wsprintfA(z, "copy: %08lx %08lx", a0, a1);
                            TextOutA(dc, 330, 270, z, lstrlenA(z));
                            DeleteDC(t); DeleteObject(th);
                        }
                    }
                    DeleteDC(m); if (hb) DeleteObject(hb);
                }
                memset(&ii, 0, sizeof ii); memset(&bm, 0, sizeof bm);
                ImageList_GetImageInfo(g_il32, 8, &ii); GetObjectA(ii.hbmImage, sizeof bm, &bm);
                wsprintfA(t, "list bpp %d", bm.bmBitsPixel);
                TextOutA(dc, 220, 225, t, lstrlenA(t));
            }
            TextOutA(dc, 10, 200, "steps 1-4:", 10);
        }
        {   int k;
            for (k = 0; k < 3; k++) if (g_log[k][0]) TextOutA(dc, 150, 10 + 30 * k, g_log[k], lstrlenA(g_log[k]));
        }
        {   char t[160]; int k; RECT r;
            for (k = 0; k < 4; k++) {
                SetRectEmpty(&r); if (g_t[k]) GetWindowRect(g_t[k], &r);
                wsprintfA(t, "%d: %08lx n=%d vis=%d %d,%d-%d,%d", k, (DWORD)(DWORD_PTR)g_t[k],
                          g_t[k] ? (int)SendMessageA(g_t[k], TB_BUTTONCOUNT, 0, 0) : -1,
                          g_t[k] ? IsWindowVisible(g_t[k]) : -1, r.left, r.top, r.right, r.bottom);
                TextOutA(dc, 10, 130 + k * 16, t, lstrlenA(t));
            }
        }
        EndPaint(w, &ps);
        return 0;
    }
    if (m == WM_TIMER) { RECT r; KillTimer(w, 1); SetRect(&r, 140, 0, 520, 120); InvalidateRect(w, &r, TRUE); return 0; }
    if (m == WM_ERASEBKGND && g_er) {
        RECT r; GetClientRect(w, &r);
        if (g_er == 1) FillRect((HDC)a, &r, (HBRUSH)(COLOR_BTNFACE + 1));
        return 1;
    }
    if (m == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcA(w, m, a, l);
}

int WINAPI WinMain(HINSTANCE h, HINSTANCE p, LPSTR c, int s)
{
    WNDCLASSA wc; HWND w; MSG msg;
    InitCommonControls();
    for (; c && *c; c++) { if (*c == 'n') g_fl = 0; if (*c == 'r') g_rev = 1; if (*c == 't') g_er = 1; if (*c == 'x') g_er = 2; if (*c == 'o') g_one = 1; if (*c == 'c') g_one = 2; if (*c == 'd') g_sv = 1; if (*c == 'g') g_dis = 1; }
    memset(&wc, 0, sizeof wc);
    wc.lpfnWndProc = wp; wc.hInstance = h; wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1); wc.lpszClassName = "TBTEST";
    RegisterClassA(&wc);
    w = CreateWindowA("TBTEST", g_dis ? (g_fl ? "TBTEST flat, first disabled" : "TBTEST plain, first disabled") : g_one == 2 ? (g_sv ? "TBTEST children SaveDC" : "TBTEST children") : g_one ? "TBTEST flat one at 70" : g_er ? (g_er == 1 ? "TBTEST flat own erase" : "TBTEST flat no erase") : g_fl ? (g_rev ? "TBTEST flat rev" : "TBTEST flat") : (g_rev ? "TBTEST plain rev" : "TBTEST plain"), WS_OVERLAPPEDWINDOW, g_fl ? 0 : 220, g_rev ? 240 : 20, 520, 320, NULL, NULL, h, NULL);
    ShowWindow(w, s);
    while (GetMessageA(&msg, NULL, 0, 0)) { TranslateMessage(&msg); DispatchMessageA(&msg); }
    return 0;
}
