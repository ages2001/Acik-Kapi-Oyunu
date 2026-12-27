/*
 * rexdibh.h - does GDI32 take a bitmap header longer than BITMAPINFOHEADER?
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Asked of the running system with a BITMAPV5HEADER of 32 bits and colour
 * masks, the way programs of today make every picture with alpha.  Measured
 * on Windows NT 4.0 SP1: CreateDIBSection and CreateDIBitmap answer NULL,
 * SetDIBitsToDevice and StretchDIBits 0 for any header with BI_BITFIELDS that
 * is not 40 bytes long (GDI looks for the masks behind the header), SetDIBits
 * answers 0 for every header that is not 40 bytes long, and GetDIBits makes
 * the caller's header a BITMAPINFOHEADER and writes the colour table behind
 * that one.  No error code is set by any of them.
 *
 * 1: such a system (REXSHIM gives its GDI the short header, shimapi17.c); 0:
 * a later one, or Windows NT 3.1, which has no DIB sections at all
 * (rexh_dibsync).
 */
#ifndef REXDIBH_H
#define REXDIBH_H
static int rexl_short_headers(void)
{
    typedef HBITMAP (WINAPI *P)(HDC, const BITMAPINFO *, UINT, void **, HANDLE, DWORD);
    static int r = -1; HMODULE g; P f; DWORD h[31]; int i; void *bits = NULL; HBITMAP b; HDC dc;
    if (r >= 0) return r;
    g = GetModuleHandleA("GDI32.DLL");
    if (!g) g = LoadLibraryA("GDI32.DLL");
    f = g ? (P)GetProcAddress(g, "CreateDIBSection") : NULL;
    if (!f) return r = 0;
    for (i = 0; i < 31; i++) h[i] = 0;
    h[0] = 124; h[1] = h[2] = 1; h[3] = 1 | (32UL << 16); h[4] = 3 /* BI_BITFIELDS */;
    h[10] = 0xFF0000UL; h[11] = 0xFF00UL; h[12] = 0xFFUL; h[13] = 0xFF000000UL; h[14] = 0x73524742UL /* LCS_sRGB */;
    dc = GetDC(NULL); b = f(dc, (const BITMAPINFO *)h, DIB_RGB_COLORS, &bits, NULL, 0); ReleaseDC(NULL, dc);
    if (b) DeleteObject(b);
    return r = b == NULL;
}
#endif
