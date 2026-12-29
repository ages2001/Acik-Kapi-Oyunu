/*
 * sectdir.c - does the system tell whether a DIB section is stored from the top down?
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   SECTDIR [FILE]     two sections, one of each kind, 32 bits: the height GetObject gives, and which row SetPixel(0, 0) changes; then a layered
 *                      window from each (UpdateLayeredWindow): is its first row above?  (Chrome 159's bubbles stood on their heads on NT 3.51.)
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
typedef struct { BITMAP bm; BITMAPINFOHEADER bi; DWORD m[3]; HANDLE s; DWORD o; } DS;
typedef HBITMAP (WINAPI *CDS)(HDC, const BITMAPINFO *, UINT, void **, HANDLE, DWORD);
typedef BOOL (WINAPI *ULW)(HWND, HDC, POINT *, SIZE *, HDC, POINT *, COLORREF, void *, DWORD);
int main(int argc, char **argv)
{
    FILE *o = argc > 1 ? fopen(argv[1], "w") : stdout; DWORD v = GetVersion(), bf = 0x01FF0000UL; int k, i, bad = 0, w = 64, h = 40; HDC sc = GetDC(NULL), m = CreateCompatibleDC(sc); CDS mk = (CDS)GetProcAddress(GetModuleHandleA("GDI32.DLL"), "CreateDIBSection"); ULW ul = (ULW)GetProcAddress(GetModuleHandleA("USER32.DLL"), "UpdateLayeredWindow"); WNDCLASSA c; MSG q;
    if (!o) return 99; fprintf(o, "Windows %d.%d\n", LOBYTE(LOWORD(v)), HIBYTE(LOWORD(v))); if (!mk) { fprintf(o, "no CreateDIBSection\n"); fclose(o); return 98; }
    memset(&c, 0, sizeof c); c.lpfnWndProc = DefWindowProcA; c.hInstance = GetModuleHandleA(NULL); c.lpszClassName = "RexSectDir"; RegisterClassA(&c);
    for (k = 0; k < 2; k++) {
        BITMAPINFO bi; DWORD *b = NULL; HBITMAP s, was; DS d; POINT z = { 0, 0 }, p; SIZE n; HWND x; COLORREF up, dn; int first;
        memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = 40; bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = k ? h : -h; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
        s = mk(sc, &bi, DIB_RGB_COLORS, (void **)&b, NULL, 0); if (!s || !b) { fprintf(o, "no section\n"); bad++; continue; }
        was = SelectObject(m, s); memset(b, 0, w * h * 4); SetPixel(m, 0, 0, RGB(255, 255, 255)); GdiFlush(); first = (b[0] & 0xFFFFFF) ? 0 : (b[w * (h - 1)] & 0xFFFFFF) ? 1 : -1;
        memset(&d, 0, sizeof d); i = GetObjectA(s, sizeof d, &d);
        fprintf(o, "%s: GetObject %d bytes, height %ld (made with %ld); the point 0,0 is in the %s row of the memory\n", k ? "from the bottom up" : "from the top down", i, (long)d.bi.biHeight, (long)bi.bmiHeader.biHeight, !first ? "first" : first > 0 ? "last" : "NO");
        if (first != k) bad++;
        for (i = 0; i < w * h; i++) { int y = i / w; if (k) y = h - 1 - y; b[i] = 0xFF000000UL | (y < h / 2 ? 0xFF0000UL : 0x0000FFUL); }        /* red above, blue below */
        if (ul) {
            x = CreateWindowExA(0x80000 | WS_EX_TOPMOST, "RexSectDir", "", WS_POPUP, 60, 60, w, h, NULL, NULL, c.hInstance, NULL); p.x = p.y = 60; n.cx = w; n.cy = h; ShowWindow(x, SW_SHOWNOACTIVATE);
            i = ul(x, sc, &p, &n, m, &z, 0, &bf, 2); for (first = 0; first < 10; first++) { while (PeekMessageA(&q, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&q); Sleep(30); }
            up = GetPixel(sc, 60 + w / 2, 60 + h / 4); dn = GetPixel(sc, 60 + w / 2, 60 + h * 3 / 4); i = i && GetRValue(up) > 128 && !GetBValue(up) && GetBValue(dn) > 128 && !GetRValue(dn); if (!i) bad++;
            fprintf(o, "  layered window: above %06lX, below %06lX  %s\n", (unsigned long)up, (unsigned long)dn, i ? "right" : "WRONG"); DestroyWindow(x);
        } else fprintf(o, "  no UpdateLayeredWindow\n");
        SelectObject(m, was); DeleteObject(s);
    }
    fprintf(o, "%d wrong\n", bad); if (o != stdout) fclose(o); return bad;
}
