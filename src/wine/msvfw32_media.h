/* msvfw32_media.h - what RetroExtender adds to Wine's MSVFW32.DLL
 * by the Retro Driver Consortium (initial development: ages2001) */
DRIVERPROC rxv_codec(DWORD n, DWORD *fcc);                                /* msvfw32_media.c */
BOOL rxv_draw(HDC dc, int x, int y, int w, int h, const BITMAPINFO *bi, const void *bits, int sx, int sy, int sw, int sh);       /* msvfw32_screen.c */
LRESULT CALLBACK rxv_dib_proc(DWORD_PTR id, HDRVR drv, UINT msg, LPARAM a, LPARAM b);        /* msvfw32_dib.c */
