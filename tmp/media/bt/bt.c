#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include "prof.h"
typedef void *(WINAPI *O)(const BITMAPINFOHEADER *, DWORD); typedef int (WINAPI *D)(void *, const void *, DWORD, BOOL, const BITMAPINFOHEADER *, int, int, void *);
int main(int c, char **v)
{
    FILE *f = fopen(v[1], "rb"); BYTE *b; DWORD n, i, k = 0; HMODULE m = LoadLibraryA("rexmedia.dll"); O op = (O)GetProcAddress(m, "RxPictureOpen"); D de = (D)GetProcAddress(m, "RxPictureDecode"); BITMAPINFOHEADER *h = 0, o; void *x = 0; BYTE *bits; int conv = c > 2 ? atoi(v[2]) : 24, max = c > 3 ? atoi(v[3]) : 50; LARGE_INTEGER q, t0, t1; double conv_t = 0;
    fseek(f, 0, 2); n = ftell(f); rewind(f); b = malloc(n); fread(b, n, 1, f); QueryPerformanceFrequency(&q);
    for (i = 0; i + 8 < n; i++) if (!memcmp(b + i, "strf", 4)) { h = (BITMAPINFOHEADER *)(b + i + 8); x = op(h, *(DWORD *)(b + i + 4)); break; }
    printf("%ldx%ld %.4s decoder %p\n", h->biWidth, h->biHeight, (char *)&h->biCompression, x);
    memset(&o, 0, sizeof o); o.biSize = 40; o.biWidth = h->biWidth; o.biHeight = h->biHeight; o.biPlanes = 1; o.biBitCount = abs(conv); bits = malloc(h->biWidth * abs(h->biHeight) * 4 + 100);
    prof_start(); QueryPerformanceCounter(&t0);
    for (i = 0; i + 8 < n && k < max; i++) if (!memcmp(b + i, "movi", 4)) { i += 4; while (i + 8 < n && k < max) { DWORD s = *(DWORD *)(b + i + 4); if (!memcmp(b + i, "00dc", 4) || !memcmp(b + i, "00db", 4)) { k++; de(x, b + i + 8, s, 1, conv ? &o : NULL, o.biWidth, o.biHeight, conv ? bits : NULL); } i += 8 + s + (s & 1); } break; }
    QueryPerformanceCounter(&t1); prof_end("PROF.TXT", "rexmedia.dll"); printf("%lu pictures, %.1f ms a picture\n", k, (t1.QuadPart - t0.QuadPart) * 1000.0 / q.QuadPart / k);
    if (c > 4) { FILE *g = fopen(v[4], "wb"); fwrite(bits, o.biWidth * o.biHeight * conv / 8, 1, g); fclose(g); }
    return 0;
}
