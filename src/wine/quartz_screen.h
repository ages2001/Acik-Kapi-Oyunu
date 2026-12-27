/* quartz_screen.h - pictures to the screen for QUARTZ.DLL (quartz_screen.c)
 * by the Retro Driver Consortium (initial development: ages2001) */
int rxq_show(HWND w, const BITMAPINFOHEADER *h, const BYTE *bits, const RECT *src, const RECT *dst);
int rxq_repaint(HWND w);
int rxq_draw(HWND w, HDC dc, const RECT *d);
void rxq_forget(HWND w);
