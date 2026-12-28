/*
 * sectext.c - lines of text drawn one after the other into a 32-bit DIB section, as cairo does it
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   SECTEXT FILE [x|- [MODE]]          x, or a system without sections: a bitmap of the display instead
 *
 * For each way of drawing (with or without a clip region, a world transform, another colour, SaveDC / RestoreDC around each line, a look at the pixels between the
 * lines): the number of pixels that are not white in the band of each of the six lines.  A 0 is a line that got lost.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
typedef HBITMAP (WINAPI *P_CDS)(HDC, const BITMAPINFO *, UINT, void **, HANDLE, DWORD);
#define W 500
#define H 300
int main(int c, char **v)
{
    FILE *o = c > 1 ? fopen(v[1], "w") : stdout; P_CDS cds = (P_CDS)GetProcAddress(GetModuleHandleA("GDI32.DLL"), "CreateDIBSection"); int mode, i, k; HDC sc = GetDC(NULL);
    if (!o) return 2;
    if (c > 2 && v[2][0] == 'x') cds = NULL;
    fprintf(o, "SECTEXT %lx, display %d bits x %d\n", GetVersion(), GetDeviceCaps(sc, BITSPIXEL), GetDeviceCaps(sc, PLANES)); ReleaseDC(NULL, sc);
    for (mode = c > 3 ? atoi(v[3]) : 0; mode < (c > 3 ? atoi(v[3]) + 1 : 128); mode++) {
        BITMAPINFO bi; DWORD *p = NULL; HDC dc = CreateCompatibleDC(NULL); HBITMAP b, was; HFONT f, wf; LOGFONTA lf; int look = 0;
        memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = W; bi.bmiHeader.biHeight = cds ? -H : H; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
        if (cds) b = cds(dc, &bi, DIB_RGB_COLORS, (void **)&p, NULL, 0); else { sc = GetDC(NULL); b = CreateCompatibleBitmap(sc, W, H); ReleaseDC(NULL, sc); p = (DWORD *)GlobalAlloc(GMEM_FIXED, W * H * 4); }
        if (!b || !p) { fprintf(o, "no section\n"); break; }
        was = (HBITMAP)SelectObject(dc, b); GdiFlush(); if (cds) for (i = 0; i < W * H; i++) p[i] = 0xFFFFFFFFUL; else PatBlt(dc, 0, 0, W, H, WHITENESS);
        memset(&lf, 0, sizeof lf); lf.lfHeight = mode & 2 ? -16 * 20 : -16; lf.lfWeight = 400; lstrcpyA(lf.lfFaceName, "Arial"); f = CreateFontIndirectA(&lf); wf = (HFONT)SelectObject(dc, f);
        if (mode & 2) SetGraphicsMode(dc, 2);
        fprintf(o, "%s%s%s%s%s%s%s:", mode & 32 ? " save" : "", mode & 64 ? " baseline" : "", mode & 1 ? " clip" : "", mode & 2 ? " world" : "", mode & 4 ? " colours" : "", mode & 8 ? " look" : "", mode & 16 ? " write" : "");
        for (i = 0; i < 6; i++) {
            char t[40]; INT dx[40]; int sv = 0; HGDIOBJ of = NULL; int y = 10 + i * 40; WCHAR w[40]; int n;
            wsprintfA(t, "%c needing permission", 'A' + i); n = MultiByteToWideChar(CP_ACP, 0, t, -1, w, 40) - 1;
            if (mode & 1) { HRGN r = CreateRectRgn(0, y - 5, W, y + 30); SelectClipRgn(dc, NULL); ExtSelectClipRgn(dc, r, RGN_AND); DeleteObject(r); }
            if (mode & 32) { SelectObject(dc, wf); sv = SaveDC(dc); of = SelectObject(dc, f); if (mode & 2) SetGraphicsMode(dc, 2); }
            for (k = 0; k < 40; k++) dx[k] = mode & 2 ? 160 : 8;
            if (mode & 64) SetTextAlign(dc, TA_BASELINE);
            if (mode & 2) { XFORM m; m.eM11 = m.eM22 = 0.05f; m.eM12 = m.eM21 = m.eDx = m.eDy = 0; SetWorldTransform(dc, &m); }
            SetTextColor(dc, mode & 4 ? RGB(i * 20, 0, 0) : 0); SetBkMode(dc, TRANSPARENT);
            if (mode & 16) { GdiFlush(); p[y * W] = 0xFFFF0000UL; }
            ExtTextOutW(dc, mode & 2 ? 200 : 10, (mode & 2 ? 20 : 1) * (mode & 64 ? y + 15 : y), 0, NULL, w, (UINT)n, mode & 64 ? dx : NULL);
            if (mode & 32) { RestoreDC(dc, sv); (void)of; }
            else if (mode & 2) { XFORM m; m.eM11 = m.eM22 = 1.0f; m.eM12 = m.eM21 = m.eDx = m.eDy = 0; SetWorldTransform(dc, &m); }
            if (mode & 1) SelectClipRgn(dc, NULL);
            if (mode & 8) { GdiFlush(); look += p[5] != 0; }
        }
        GdiFlush();
        if (!cds) { SelectObject(dc, was); sc = GetDC(NULL); GetDIBits(sc, b, 0, H, p, &bi, DIB_RGB_COLORS); ReleaseDC(NULL, sc); }
        for (i = 0; i < 6; i++) { int y = 10 + i * 40, n = 0, x; for (k = y; k < y + 30; k++) for (x = 5; x < W; x++) if ((p[(cds ? k : H - 1 - k) * W + x] & 0xFFFFFF) != 0xFFFFFF) n++; fprintf(o, " %d", n); }
        fprintf(o, "\n"); SelectObject(dc, was); SelectObject(dc, wf); DeleteObject(b); if (!cds) GlobalFree(p); DeleteObject(f); DeleteDC(dc);
    }
    if (o != stdout) fclose(o);
    return 0;
}
