/*
 * ldbmp.c - a bitmap file loaded with LoadImage in several ways, shown and read back
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * LDBMP OUT.TXT FILE.BMP [SECONDS]: natural size, asked for by its size, larger; as a
 * device bitmap and as a DIB section, A and W.  Each is read back with GetDIBits (24 bits)
 * and compared with the file in squares of 16 pixels; all are drawn side by side.
 */
#include <windows.h>
#include <stdio.h>
#ifndef LR_LOADFROMFILE
#define LR_LOADFROMFILE 0x10
#endif
#ifndef LR_CREATEDIBSECTION
#define LR_CREATEDIBSECTION 0x2000
#endif
typedef HANDLE (WINAPI *LA)(HINSTANCE, LPCSTR, UINT, int, int, UINT); typedef HANDLE (WINAPI *LW)(HINSTANCE, LPCWSTR, UINT, int, int, UINT);
static HBITMAP hb[8]; static FILE *o; static int bad; static BYTE *src; static int sw, sh;
static BYTE *file(const char *n)
{
    HANDLE h = CreateFileA(n, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); DWORD z, g; BYTE *b; if (h == INVALID_HANDLE_VALUE) return NULL;
    z = GetFileSize(h, NULL); b = (BYTE *)GlobalAlloc(GPTR, z + 16); if (b) ReadFile(h, b, z, &g, NULL); CloseHandle(h); return b;
}
static int blk(const BYTE *p, int st, int x, int y, int c) { int i, j, s = 0; for (j = 0; j < 16; j++) for (i = 0; i < 16; i++) s += p[(y + j) * st + (x + i) * 3 + c]; return s / 256; }
static void look(int k, const char *t)
{
    BITMAP m; BITMAPINFO bi; BYTE *q; HDC d; int st, x, y, c, n = 0, off = 0, far_ = 0, v, w, got;
    if (!hb[k]) { fprintf(o, "%-34s NOT loaded, error %lu\n", t, GetLastError()); bad++; return; }
    memset(&m, 0, sizeof m); GetObjectA(hb[k], sizeof m, &m); st = (m.bmWidth * 3 + 3) & ~3; q = (BYTE *)GlobalAlloc(GPTR, st * m.bmHeight + 64);
    memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = 40; bi.bmiHeader.biWidth = m.bmWidth; bi.bmiHeader.biHeight = m.bmHeight; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 24;
    d = GetDC(NULL); got = GetDIBits(d, hb[k], 0, m.bmHeight, q, &bi, DIB_RGB_COLORS); ReleaseDC(NULL, d);
    for (y = 0; y + 16 <= sh; y += 16) for (x = 0; x + 16 <= sw; x += 16) for (c = 0; c < 3; c++) {
        int X = x * m.bmWidth / sw, Y = y * m.bmHeight / sh; if (X + 16 > m.bmWidth || Y + 16 > m.bmHeight) continue;
        v = blk(src, (sw * 3 + 3) & ~3, x, y, c); w = blk(q, st, X, Y, c); v = v > w ? v - w : w - v; n++; off += v; if (v > 90) far_++; }
    fprintf(o, "%-34s %ld x %ld, %u planes %u bits%s, %d lines read; mean difference %d, %d of %d squares far off  %s\n", t, m.bmWidth, m.bmHeight, m.bmPlanes, m.bmBitsPixel, m.bmBits ? ", DIB section" : "", got, n ? off / n : -1, far_, n, far_ * 5 > n ? "WRONG" : "ok");
    bad += far_ * 5 > n; GlobalFree(q);
}
static LRESULT CALLBACK wp(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_PAINT) { PAINTSTRUCT ps; HDC d = BeginPaint(h, &ps), c = CreateCompatibleDC(d); int k, x = 0; for (k = 0; k < 8; k++) if (hb[k]) { BITMAP b; HGDIOBJ s = SelectObject(c, hb[k]); GetObjectA(hb[k], sizeof b, &b); BitBlt(d, x % 640, k < 4 ? 0 : 200, 150, 195, c, 0, 0, SRCCOPY); SelectObject(c, s); x += 156; if (k == 3) x = 0; } DeleteDC(c); EndPaint(h, &ps); return 0; }
    if (m == WM_TIMER || m == WM_KEYDOWN) { PostQuitMessage(0); return 0; }
    return DefWindowProcA(h, m, w, l);
}
int main(int c, char **v)
{
    HMODULE u = GetModuleHandleA("USER32.DLL"); LA a; LW w; WCHAR wn[260]; WNDCLASSA k; HWND h; MSG g; BYTE *f; BITMAPINFOHEADER *bi; HDC d; HBITMAP t;
    if (c < 3 || !(o = fopen(v[1], "w"))) return 2;
    *(FARPROC *)&a = GetProcAddress(u, "LoadImageA"); *(FARPROC *)&w = GetProcAddress(u, "LoadImageW"); f = file(v[2]); if (!f) { fprintf(o, "no file\n"); fclose(o); return 3; }
    bi = (BITMAPINFOHEADER *)(f + 14); sw = bi->biWidth; sh = bi->biHeight; src = f + *(DWORD *)(f + 10); d = GetDC(NULL);
    fprintf(o, "file %d x %d, %u bits; screen %d planes %d bits\n", sw, sh, bi->biBitCount, GetDeviceCaps(d, PLANES), GetDeviceCaps(d, BITSPIXEL)); if (bi->biBitCount != 24 || sh < 0) { fclose(o); return 4; }
    t = CreateDIBitmap(d, bi, CBM_INIT, src, (BITMAPINFO *)bi, DIB_RGB_COLORS); hb[0] = t; look(0, "CreateDIBitmap");
    t = CreateCompatibleBitmap(d, sw, sh); if (t) SetDIBits(d, t, 0, sh, src, (BITMAPINFO *)bi, DIB_RGB_COLORS); hb[1] = t; look(1, "SetDIBits"); ReleaseDC(NULL, d);
    if (a) { hb[2] = (HBITMAP)a(NULL, v[2], IMAGE_BITMAP, 0, 0, LR_LOADFROMFILE); look(2, "LoadImageA 0, 0"); hb[3] = (HBITMAP)a(NULL, v[2], IMAGE_BITMAP, sw, sh, LR_LOADFROMFILE); look(3, "LoadImageA its size");
        hb[4] = (HBITMAP)a(NULL, v[2], IMAGE_BITMAP, sw + 20, sh + 20, LR_LOADFROMFILE); look(4, "LoadImageA larger"); hb[5] = (HBITMAP)a(NULL, v[2], IMAGE_BITMAP, 0, 0, LR_LOADFROMFILE | LR_CREATEDIBSECTION); look(5, "LoadImageA DIB section"); }
    MultiByteToWideChar(CP_ACP, 0, v[2], -1, wn, 260);
    if (w) { hb[6] = (HBITMAP)w(NULL, wn, IMAGE_BITMAP, sw, sh, LR_LOADFROMFILE); look(6, "LoadImageW its size"); hb[7] = (HBITMAP)w(NULL, wn, IMAGE_BITMAP, sw + 20, sh + 20, LR_LOADFROMFILE | LR_CREATEDIBSECTION); look(7, "LoadImageW larger, DIB section"); }
    fprintf(o, "%d wrong\n", bad); fclose(o);
    memset(&k, 0, sizeof k); k.lpfnWndProc = wp; k.hInstance = GetModuleHandleA(NULL); k.lpszClassName = "ldbmp"; k.hbrBackground = (HBRUSH)GetStockObject(WHITE_BRUSH); RegisterClassA(&k);
    h = CreateWindowA("ldbmp", "LDBMP", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, 636, 430, NULL, NULL, k.hInstance, NULL); SetTimer(h, 1, (c > 3 ? atoi(v[3]) : 12) * 1000, NULL); while (GetMessageA(&g, NULL, 0, 0) > 0) DispatchMessageA(&g);
    return bad != 0;
}
