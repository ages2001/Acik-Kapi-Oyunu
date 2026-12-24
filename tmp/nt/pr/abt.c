/* abt.c: REXSHIM's GdiAlphaBlend called directly, results read with GetPixel */
#include <windows.h>
#include <stdio.h>
#include <string.h>
static FILE *o;
typedef BOOL (WINAPI *AB)(HDC, int, int, int, int, HDC, int, int, int, int, DWORD);
static void px4(const char *w, HDC d, int x, int y) { fprintf(o, "%-50s: %06lx %06lx %06lx %06lx\n", w, GetPixel(d, x, y), GetPixel(d, x + 1, y), GetPixel(d, x + 5, y), GetPixel(d, x + 8, y)); fflush(o); }
int main(int c, char **v)
{
    HMODULE s; AB ab; BITMAPINFO bi; DWORD *px; HBITMAP h, dd; HDC sc = GetDC(NULL), m = CreateCompatibleDC(NULL), t = CreateCompatibleDC(sc); int q; BOOL r; RECT rc;
    o = fopen("ABT.TXT", "w");
    s = LoadLibraryA(c > 1 ? v[1] : "C:\\REXAPPS\\REX\\REXSHIM.DLL"); ab = (AB)GetProcAddress(s, "GdiAlphaBlend");
    fprintf(o, "shim %p ab %p gdi32's own %p err %lu\n", (void *)s, (void *)ab, (void *)GetProcAddress(GetModuleHandleA("GDI32.DLL"), "GdiAlphaBlend"), GetLastError()); fflush(o);
    memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = 40; bi.bmiHeader.biWidth = 16; bi.bmiHeader.biHeight = 16; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    h = CreateDIBSection(m, &bi, DIB_RGB_COLORS, (void **)&px, NULL, 0); SelectObject(m, h);
    for (q = 0; q < 256; q++) px[q] = ((q % 16) >= 4 && (q % 16) < 12) ? 0xFF00C000UL : 0;
    dd = CreateCompatibleBitmap(sc, 64, 64); SelectObject(t, dd); SetRect(&rc, 0, 0, 64, 64); FillRect(t, &rc, (HBRUSH)GetStockObject(WHITE_BRUSH));
    px4("target before", t, 0, 0);
    SetLastError(0); r = ab(t, 0, 0, 16, 16, m, 0, 0, 16, 16, 0x01FF0000UL); fprintf(o, "AlphaBlend to memory: %d err %lu\n", r, GetLastError()); px4("  memory after 255", t, 0, 0);
    SetLastError(0); r = ab(t, 0, 20, 16, 16, m, 0, 0, 16, 16, 0x01800000UL); fprintf(o, "AlphaBlend 128: %d err %lu\n", r, GetLastError()); px4("  memory after 128", t, 0, 20);
    SetLastError(0); r = ab(t, 0, 40, 16, 16, m, 0, 0, 16, 16, 0x00FF0000UL); fprintf(o, "AlphaBlend no alpha: %d err %lu\n", r, GetLastError()); px4("  memory after 255, no source alpha", t, 0, 40);
    { RECT b; int k = GetClipBox(t, &b); fprintf(o, "GetClipBox(memory) %d: %ld,%ld-%ld,%ld\n", k, b.left, b.top, b.right, b.bottom); k = GetClipBox(sc, &b); fprintf(o, "GetClipBox(screen) %d: %ld,%ld-%ld,%ld\n", k, b.left, b.top, b.right, b.bottom); }
    px4("screen before", sc, 300, 300);
    r = ab(sc, 300, 300, 16, 16, m, 0, 0, 16, 16, 0x01FF0000UL); fprintf(o, "AlphaBlend to screen: %d err %lu\n", r, GetLastError()); px4("  screen after", sc, 300, 300);
    fclose(o); return 0;
}
