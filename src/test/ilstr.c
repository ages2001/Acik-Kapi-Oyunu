/* ilstr.c - a strip of pictures in 24 bits, made smaller and put into a 32-bit image list with a mask colour, as HWMonitor does
 * by the Retro Driver Consortium (initial development: ages2001) (RetroExtender test):  ILSTR [FILE] */
#include <windows.h>
#include <commctrl.h>
#include <stdio.h>
int main(int c, char **a)
{
    BITMAPINFO bi; BYTE *bits, *p; HDC s = GetDC(NULL), m1 = CreateCompatibleDC(s), m2 = CreateCompatibleDC(s), m3 = CreateCompatibleDC(s); HBITMAP src, half, out, o1, o2, o3; int x, y, i, how, mode; HIMAGELIST l; BITMAP bm;
    if (c > 1) freopen(a[1], "w", stdout);
    InitCommonControls(); printf("screen %d bits\n", GetDeviceCaps(s, BITSPIXEL) * GetDeviceCaps(s, PLANES));
    memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = 40; bi.bmiHeader.biWidth = 128; bi.bmiHeader.biHeight = 32; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 24;
    bits = (BYTE *)malloc(128 * 3 * 32); for (y = 0; y < 32; y++) for (x = 0; x < 128; x++) { p = bits + y * 384 + x * 3; i = (x & 31) >= 8 && (x & 31) < 24 && y >= 8 && y < 24; p[0] = i ? 0x20 : 255; p[1] = i ? 0x80 : 255; p[2] = i ? 0xC0 : 255; }
    for (how = 0; how < 3; how++) for (mode = 1; mode <= 4; mode += how == 2 ? 3 : 1) {            /* 2: the strip stays selected into the DC */
        if (how == 1) { void *v; src = CreateDIBSection(s, &bi, DIB_RGB_COLORS, &v, NULL, 0); if (src) memcpy(v, bits, 384 * 32); } else src = CreateDIBitmap(s, &bi.bmiHeader, CBM_INIT, bits, &bi, DIB_RGB_COLORS);
        half = CreateCompatibleBitmap(s, 64, 16); o1 = SelectObject(m1, src); o2 = SelectObject(m2, half); SetStretchBltMode(m2, mode); i = StretchBlt(m2, 0, 0, 64, 16, m1, 0, 0, 128, 32, SRCCOPY);
        printf("%s mode %d: stretched %d  middle %06lX edge %06lX", how == 2 ? "in a DC" : how ? "section" : "bitmap ", mode, i, GetPixel(m2, 8, 8), GetPixel(m2, 1, 1));
        SelectObject(m1, o1); if (how != 2) SelectObject(m2, o2); GetObject(half, sizeof bm, &bm); printf("  bitmap %d bits", bm.bmBitsPixel);
        l = ImageList_Create(16, 16, ILC_COLOR32 | ILC_MASK, 1, 0); i = ImageList_AddMasked(l, half, RGB(255, 255, 255)); printf("  added %d of %d", i, ImageList_GetImageCount(l)); SelectObject(m2, o2);
        out = CreateCompatibleBitmap(s, 16, 16); o3 = SelectObject(m3, out); PatBlt(m3, 0, 0, 16, 16, BLACKNESS); SetPixel(m3, 1, 1, RGB(0, 255, 0)); SetPixel(m3, 8, 8, RGB(0, 255, 0));
        ImageList_Draw(l, 1, m3, 0, 0, ILD_NORMAL); printf("  drawn: middle %06lX edge %06lX\n", GetPixel(m3, 8, 8), GetPixel(m3, 1, 1));
        SelectObject(m3, o3); DeleteObject(out); DeleteObject(half); DeleteObject(src); ImageList_Destroy(l);
    }
    return 0;
}
