/*
 * gdxtest.c - RetroExtender probe: what GDI does with a bitmap deleted while a DC still has it, and with font names it does not know
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   GDXTEST OUT.TXT
 *
 * 1. A device bitmap and a 32-bit DIB section are selected into a memory DC,
 *    filled, deleted while selected, then copied from: results and pixels.
 *    (ReactOS's ImageList_DrawIndirect draws disabled pictures that way.)
 * 2. For a list of face names, sizes and family bits: the face GDI takes
 *    (GetTextFace), its height and weight.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

static FILE *f;
static HBITMAP dib(HDC dc, int w, int h, DWORD **bits)
{
    BITMAPINFO bi; memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = h; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    return CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void **)bits, NULL, 0);
}
static void del(int section)
{
    HDC scr = GetDC(NULL), a = CreateCompatibleDC(scr), b = CreateCompatibleDC(scr); HBITMAP x, y, o1, o2; DWORD *bx = NULL, *by = NULL; BITMAP bm; int i, r; HGDIOBJ cur;
    y = dib(scr, 8, 8, &by); o2 = SelectObject(b, y);
    x = section ? dib(scr, 8, 8, &bx) : CreateCompatibleBitmap(scr, 8, 8);
    o1 = SelectObject(a, x);
    PatBlt(a, 0, 0, 8, 8, WHITENESS);
    if (section) for (i = 0; i < 64; i++) bx[i] = 0x80FF0000UL + i;
    fprintf(f, "%s: handle %p\n", section ? "DIB section" : "device bitmap", (void *)x);
    SetLastError(0);
    r = DeleteObject(x); fprintf(f, "  DeleteObject while selected -> %d (error %lu)\n", r, GetLastError());
    memset(&bm, 0, sizeof bm);
    r = GetObjectA(x, sizeof bm, &bm); fprintf(f, "  GetObject -> %d, %ld x %ld\n", r, bm.bmWidth, bm.bmHeight);
    cur = GetCurrentObject(a, OBJ_BITMAP); fprintf(f, "  GetCurrentObject -> %p\n", (void *)cur);
    if (section) fprintf(f, "  its bits %s\n", IsBadReadPtr(bx, 256) ? "are gone" : "can be read");
    memset(by, 0x11, 256);
    r = BitBlt(b, 0, 0, 8, 8, a, 0, 0, SRCCOPY); GdiFlush();
    fprintf(f, "  BitBlt from it -> %d, pixels %08lX %08lX\n", r, by[0], by[63]);
    r = SelectObject(a, o1) != NULL; fprintf(f, "  taken out again -> %d\n", r);
    r = GetObjectA(x, sizeof bm, &bm); fprintf(f, "  GetObject after that -> %d\n", r);
    r = DeleteObject(x); fprintf(f, "  DeleteObject after that -> %d\n", r);
    SelectObject(b, o2); DeleteObject(y); DeleteDC(a); DeleteDC(b); ReleaseDC(NULL, scr);
}
static void face(const char *n, int h, int w, int pf, int cs)
{
    HDC dc = GetDC(NULL); HFONT t = CreateFontA(h, 0, 0, 0, w, 0, 0, 0, cs, 0, 0, 0, pf, n); HGDIOBJ o = SelectObject(dc, t); char g[64]; TEXTMETRICA m;
    g[0] = 0; GetTextFaceA(dc, 64, g); GetTextMetricsA(dc, &m);
    fprintf(f, "  %-22s h %4d w %d pf %02X cs %3d -> %-22s height %ld weight %ld %s cs %d\n", n, h, w, pf, cs, g, m.tmHeight, m.tmWeight, (m.tmPitchAndFamily & 4) ? "TrueType" : "raster", m.tmCharSet);
    SelectObject(dc, o); DeleteObject(t); ReleaseDC(NULL, dc);
}
int main(int c, char **v)
{
    static const char *const names[] = { "MS Shell Dlg", "MS Shell Dlg 2", "Segoe UI", "Tahoma", "Verdana", "Microsoft Sans Serif", "Calibri", "Trebuchet MS", "Consolas", "Lucida Console", "Cambria", "Georgia", "Helv", "Tms Rmn", "Roboto", "Arial", "MS Sans Serif", "Marlett", "Segoe UI Symbol", "" };
    static const int hs[] = { -11, -12, -13, -16, -20, -27, 0 }; int i, k;
    f = fopen(c > 1 ? v[1] : "GDXTEST.TXT", "w"); if (!f) return 1;
    fprintf(f, "GetVersion %08lX\n", GetVersion());
    del(0); del(1);
    fprintf(f, "faces\n");
    for (i = 0; i < (int)(sizeof names / sizeof names[0]); i++) for (k = 0; k < (i < 4 ? 7 : 2); k++) face(names[i], hs[k], 400, 0, 1);
    for (i = 1; i < 4; i++) { face(names[i], -12, 400, FF_SWISS | VARIABLE_PITCH, 0); face(names[i], -12, 700, 0, 1); face(names[i], -12, 400, FF_SWISS | VARIABLE_PITCH, 162); }
    fclose(f);
    return 0;
}
