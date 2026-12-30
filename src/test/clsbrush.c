/*
 * RetroExtender - probe: a class's background brush that its program deletes
 *
 * Copyright (C) 2026 Retro Driver Consortium; initial development by ages2001
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License version 2 as published
 * by the Free Software Foundation.
 *
 * Neat Download Manager 1.4 gives its class a brush with SetClassLong and
 * deletes the brush later: is the window still cleared with it?
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM a, LPARAM l) { return DefWindowProcA(w, m, a, l); }
static void look(HWND w, const char *what, HBRUSH b)
{
    HDC dc = GetDC(w); COLORREF c, d; LOGBRUSH g; int ok; RECT r; HBRUSH k = CreateSolidBrush(RGB(255, 0, 255));
    GetClientRect(w, &r); FillRect(dc, &r, k); DeleteObject(k); GdiFlush();
    InvalidateRect(w, NULL, TRUE); UpdateWindow(w); GdiFlush(); c = GetPixel(dc, 20, 20);
    FillRect(dc, &r, (HBRUSH)GetStockObject(BLACK_BRUSH)); SetLastError(0); ok = (int)SendMessageA(w, WM_ERASEBKGND, (WPARAM)dc, 0); GdiFlush(); d = GetPixel(dc, 20, 20);
    memset(&g, 0, sizeof g); printf("%-44s painted %06lX  erased %06lX (%d)", what, c, d, ok);
    if (b) { ok = GetObjectA(b, sizeof g, &g); printf("  the brush: %s %06lX", ok ? "there" : "gone", g.lbColor); }
    printf("  class says %s\n", b && (HBRUSH)GetClassLongA(w, GCL_HBRBACKGROUND) == b ? "the brush" : "another"); fflush(stdout);
    ReleaseDC(w, dc);
}
int main(void)
{
    WNDCLASSA c; HWND w; HBRUSH a = CreateSolidBrush(RGB(0, 0, 255)), b = CreateSolidBrush(RGB(0, 255, 0)), n, o; HGDIOBJ z; HDC dc; int r;
    memset(&c, 0, sizeof c); c.lpfnWndProc = proc; c.hInstance = GetModuleHandleA(NULL); c.lpszClassName = "CLSBRUSH"; c.hbrBackground = a; RegisterClassA(&c);
    w = CreateWindowA("CLSBRUSH", "clsbrush", WS_POPUP | WS_VISIBLE, 20, 20, 200, 100, NULL, NULL, c.hInstance, NULL);
    look(w, "the class's own brush (blue)", a);
    SetLastError(0); r = DeleteObject(a); printf("DeleteObject %d error %lu\n", r, GetLastError()); look(w, "... after DeleteObject", a);
    n = CreateSolidBrush(RGB(0, 255, 255)); printf("a new brush has %s\n", n == a ? "THE SAME handle" : "another handle"); look(w, "... after that", a);
    o = (HBRUSH)SetClassLongA(w, GCL_HBRBACKGROUND, (LONG)b); printf("SetClassLong answers %s\n", o == a ? "the old brush" : "another"); look(w, "a brush by SetClassLong (green)", b);
    SetLastError(0); r = DeleteObject(b); printf("DeleteObject %d error %lu\n", r, GetLastError()); look(w, "... after DeleteObject", b);
    r = DeleteObject(b); printf("DeleteObject again %d\n", r); dc = GetDC(w); z = SelectObject(dc, b); printf("SelectObject of it %s\n", z ? "works" : "fails"); if (z) SelectObject(dc, z); ReleaseDC(w, dc);
    SetClassLongA(w, GCL_HBRBACKGROUND, COLOR_WINDOW + 1); look(w, "a colour's number", NULL); r = DeleteObject(b); printf("the green brush, the class's no more: DeleteObject %d, GetObjectType %lu\n", r, GetObjectType(b));
    r = DeleteObject(a); printf("the blue one: DeleteObject %d, GetObjectType %lu\n", r, GetObjectType(a));
    r = DestroyWindow(w); r = UnregisterClassA("CLSBRUSH", c.hInstance); printf("class gone %d\n", r); return 0;
}
