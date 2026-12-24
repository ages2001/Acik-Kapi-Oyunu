/* pb.c: is a solid colour exact in a DIB section?  PatBlt, FillRect, ExtTextOut, Rectangle, with one and with several rectangles of clipping */
#include <windows.h>
#include <stdio.h>
int main(int c, char **v)
{
    int order, td;
    for (order = 0; order < 2; order++) for (td = 0; td < 2; td++) {
        BITMAPINFO bi; DWORD *p; HDC s = GetDC(NULL), d = CreateCompatibleDC(s); HBITMAP b; HBRUSH br; LOGBRUSH lb; RECT r; HGDIOBJ o; ReleaseDC(NULL, s);
        memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = 40; bi.bmiHeader.biWidth = 26; bi.bmiHeader.biHeight = td ? -11 : 11; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
        b = CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, (void **)&p, NULL, 0); printf("section %p bits %p\n", b, p); if (!p) return 1;
        if (!order) SelectObject(d, b);
        br = CreateSolidBrush(RGB(0x7d, 0, 0)); GetObject(br, sizeof lb, &lb); printf(" brush style %u colour %06lX\n", lb.lbStyle, lb.lbColor);
        o = SelectObject(d, br); if (order) SelectObject(d, b); lb.lbColor = 0; GetObject(GetCurrentObject(d, OBJ_BRUSH), sizeof lb, &lb); printf(" current brush %06lX same %d\n", lb.lbColor, GetCurrentObject(d, OBJ_BRUSH) == br);
        PatBlt(d, 0, 0, 26, 11, PATCOPY); GdiFlush(); printf(" PatBlt   %08lX %08lX\n", p[0], p[30]);
        memset(p, 0, 26 * 11 * 4); SetRect(&r, 0, 0, 26, 11); FillRect(d, &r, br); GdiFlush(); printf(" FillRect %08lX %08lX\n", p[0], p[30]);
        memset(p, 0, 26 * 11 * 4); SetBkColor(d, RGB(0x7d, 0, 0)); ExtTextOut(d, 0, 0, ETO_OPAQUE, &r, "", 0, NULL); GdiFlush(); printf(" ExtText  %08lX %08lX\n", p[0], p[30]);
        memset(p, 0, 26 * 11 * 4); SelectObject(d, GetStockObject(NULL_PEN)); Rectangle(d, 0, 0, 27, 12); GdiFlush(); printf(" Rectangle %08lX %08lX\n", p[0], p[30]);
        { DWORD q[2] = { 0, 0 }; BITMAPINFO b2 = bi; DWORD *all = calloc(26 * 11, 4); PatBlt(d, 0, 0, 26, 11, PATCOPY); SelectObject(d, o); { HBITMAP z = CreateBitmap(1, 1, 1, 1, NULL); SelectObject(d, z); } GetDIBits(d, b, 0, 11, all, &b2, DIB_RGB_COLORS); printf(" GetDIBits %08lX %08lX\n", all[0], all[30]); (void)q; }
        DeleteDC(d); DeleteObject(b); DeleteObject(br);
    }
    return 0;
}
