/* limg.c DLL ID... : LoadImage / LoadBitmap of a DLL's bitmaps, and what they are */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static FILE *o;
static void bmp(const char *w, HBITMAP b) { DIBSECTION d; int r; DWORD e = GetLastError(); memset(&d, 0, sizeof d); r = b ? GetObjectA(b, sizeof d, &d) : 0; fprintf(o, "  %-34s: %p err %lu GetObject %d: %ld x %ld %d bpp bits %p\n", w, (void *)b, e, r, d.dsBm.bmWidth, d.dsBm.bmHeight, d.dsBm.bmBitsPixel, d.dsBm.bmBits); fflush(o); }
int main(int c, char **v)
{
    HMODULE m; int i;
    o = fopen("LIMG.TXT", "w");
    m = LoadLibraryExA(v[1], NULL, 0); fprintf(o, "%s: %p err %lu\n", v[1], (void *)m, GetLastError());
    if (!m) { m = LoadLibraryExA(v[1], NULL, LOAD_LIBRARY_AS_DATAFILE); fprintf(o, "as data: %p err %lu\n", (void *)m, GetLastError()); }
    for (i = 2; i < c; i++) {
        int id = atoi(v[i]); HRSRC h = FindResourceA(m, MAKEINTRESOURCEA(id), (LPCSTR)RT_BITMAP); BITMAPINFOHEADER *b = h ? (BITMAPINFOHEADER *)LockResource(LoadResource(m, h)) : NULL;
        fprintf(o, "%d: resource %p size %lu", id, (void *)h, h ? SizeofResource(m, h) : 0); if (b) fprintf(o, ": header %lu, %ld x %ld, %d bpp, comp %lu, clrused %lu sizeimage %lu", b->biSize, b->biWidth, b->biHeight, b->biBitCount, b->biCompression, b->biClrUsed, b->biSizeImage); fprintf(o, "\n");
        SetLastError(0); bmp("LoadBitmapA", LoadBitmapA(m, MAKEINTRESOURCEA(id)));
        SetLastError(0); bmp("LoadImageA 0", LoadImageA(m, MAKEINTRESOURCEA(id), IMAGE_BITMAP, 0, 0, 0));
        SetLastError(0); bmp("LoadImageW 0", LoadImageW(m, MAKEINTRESOURCEW(id), IMAGE_BITMAP, 0, 0, 0));
        SetLastError(0); bmp("LoadImageW LR_CREATEDIBSECTION", LoadImageW(m, MAKEINTRESOURCEW(id), IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION));
        SetLastError(0); bmp("LoadImageW DIB|DEFAULTSIZE", LoadImageW(m, MAKEINTRESOURCEW(id), IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION | LR_DEFAULTSIZE));
    }
    fclose(o); return 0;
}
