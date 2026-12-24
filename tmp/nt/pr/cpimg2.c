/* cpimg2.c: CopyImage of a section made without a DC, never selected, of the size of a toolbar picture */
#include <windows.h>
#include <stdio.h>
#include <string.h>
static FILE *o; static HDC sc;
static void one(HDC dc, int w, int h, int sel, int img, UINT fl)
{
    BITMAPINFO x; HBITMAP b, r; void *px = NULL; HDC m; HGDIOBJ p; DIBSECTION ds; int g;
    memset(&x, 0, sizeof x); x.bmiHeader.biSize = 40; x.bmiHeader.biWidth = w; x.bmiHeader.biHeight = h; x.bmiHeader.biPlanes = 1; x.bmiHeader.biBitCount = 32; if (img) x.bmiHeader.biSizeImage = w * 4 * (h < 0 ? -h : h);
    b = CreateDIBSection(dc, &x, DIB_RGB_COLORS, &px, NULL, 0);
    if (sel) { m = CreateCompatibleDC(sc); p = SelectObject(m, b); if (sel == 1) { SelectObject(m, p); DeleteDC(m); } }
    memset(&ds, 0, sizeof ds); g = GetObjectA(b, sizeof ds, &ds);
    SetLastError(0); r = (HBITMAP)CopyImage(b, IMAGE_BITMAP, 0, 0, fl);
    fprintf(o, "dc %d, %dx%d, %s, sizeimage %lu, flags %x: %s err %lu (GetObject %d, comp %lu, size %lu)\n", dc != NULL, w, h, sel == 2 ? "selected" : sel ? "was selected" : "never selected", x.bmiHeader.biSizeImage, fl, r ? "copy" : "NULL", GetLastError(), g, ds.dsBmih.biCompression, ds.dsBmih.biSizeImage); fflush(o);
}
int main(void)
{
    int d, s; o = fopen("CPIMG2.TXT", "w"); sc = GetDC(NULL);
    for (d = 0; d < 2; d++) for (s = 0; s < 3; s++) { one(d ? sc : NULL, 48, 36, s, 0, 0); one(d ? sc : NULL, 16, 8, s, 0, 0); one(d ? sc : NULL, 16, 8, s, 1, 0); one(d ? sc : NULL, 48, 36, s, 0, 0x2000); }
    fclose(o); return 0;
}
