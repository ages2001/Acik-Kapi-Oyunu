/*
 * bftest.c - pictures with colour masks (BI_BITFIELDS) and DIB sections of
 *            every such kind: what GDI makes of them
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *     BFTEST [OUT.TXT]            through REXLDR; alone: what the system does
 *
 * Windows NT 3.1 has no BI_BITFIELDS (SetDIBits and SetDIBitsToDevice answer
 * 0, StretchDIBits begins with the masks) and no DIB sections; REXSHIM adds
 * both (shimapi17.c).
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

typedef struct { BITMAPINFOHEADER h; DWORD m[4]; } BF;
typedef struct { const char *n; int bpp; DWORD comp, m[3], px[4]; } FMT;       /* red, green, blue, white */
typedef HBITMAP (WINAPI *P_CDS)(HDC, const BITMAPINFO *, UINT, void **, HANDLE, DWORD);
#define BF_ 3
static const FMT g_f[] = {
    { "32 bits",          32, 0,   { 0, 0, 0 },                            { 0xFF0000, 0x00FF00, 0x0000FF, 0xFFFFFF } },
    { "32 masks RGB",     32, BF_, { 0xFF0000, 0x00FF00, 0x0000FF },       { 0xFF0000, 0x00FF00, 0x0000FF, 0xFFFFFF } },
    { "32 masks BGR",     32, BF_, { 0x0000FF, 0x00FF00, 0xFF0000 },       { 0x0000FF, 0x00FF00, 0xFF0000, 0xFFFFFF } },
    { "32 masks RGBX",    32, BF_, { 0xFF000000UL, 0xFF0000, 0x00FF00 },   { 0xFF000000UL, 0xFF0000, 0x00FF00, 0xFFFFFF00UL } },
    { "32 masks 10-10-10",32, BF_, { 0x3FF00000UL, 0x0FFC00, 0x0003FF },   { 0x3FF00000UL, 0x0FFC00, 0x0003FF, 0x3FFFFFFFUL } },
    { "16 bits",          16, 0,   { 0, 0, 0 },                            { 0x7C00, 0x03E0, 0x001F, 0x7FFF } },
    { "16 masks 5-5-5",   16, BF_, { 0x7C00, 0x03E0, 0x001F },             { 0x7C00, 0x03E0, 0x001F, 0x7FFF } },
    { "16 masks 5-6-5",   16, BF_, { 0xF800, 0x07E0, 0x001F },             { 0xF800, 0x07E0, 0x001F, 0xFFFF } },
    { "16 masks 4-4-4",   16, BF_, { 0x0F00, 0x00F0, 0x000F },             { 0x0F00, 0x00F0, 0x000F, 0x0FFF } }
};
static const COLORREF g_c[4] = { RGB(255, 0, 0), RGB(0, 255, 0), RGB(0, 0, 255), RGB(255, 255, 255) };
static FILE *g_o; static int g_ok, g_bad;

static void hdr(BF *b, const FMT *f, int w, int h)
{
    memset(b, 0, sizeof *b);
    b->h.biSize = sizeof b->h; b->h.biWidth = w; b->h.biHeight = h; b->h.biPlanes = 1; b->h.biBitCount = (WORD)f->bpp; b->h.biCompression = f->comp;
    memcpy(b->m, f->m, 12);
}
static void put(void *p, const FMT *f, int i, DWORD v) { if (f->bpp == 32) ((DWORD *)p)[i] = v; else ((WORD *)p)[i] = (WORD)v; }
#define EQ(a, b) (!(((a) ^ (b)) & (f->m[0] == 0x3FF00000UL ? 0x3FCFF3FCUL : 0xFFFFFFFFUL)))   /* 8 of 10 bits count */
static DWORD get(const void *p, const FMT *f, int i) { return f->bpp == 32 ? ((const DWORD *)p)[i] : ((const WORD *)p)[i]; }
static void chk(const FMT *f, const char *t, int ok, const char *more)
{
    if (ok) g_ok++; else g_bad++;
    fprintf(g_o, "%-6s %-18s %s%s%s\n", ok ? "ok" : "FAILED", f->n, t, !ok && more[0] ? ": " : "", ok ? "" : more);
}
/* a memory DC's picture of 4 x 2 pixels: the four colours above, white, blue, green, red below; f2: every pixel twice as wide and high */
static int same(HDC m, char *t, int z)
{
    int x, y, ok = 1; t[0] = 0;
    for (y = 0; y < 2 * z; y++) for (x = 0; x < 4 * z; x++) {
        COLORREF c = GetPixel(m, x, y), w = g_c[y / z ? 3 - x / z : x / z];
        if (c != w) { if (ok) sprintf(t, "(%d,%d) is %06lX, not %06lX", x, y, c, w); ok = 0; }
    }
    return ok;
}
int main(int argc, char **argv)
{
    HDC dc = GetDC(NULL), m = CreateCompatibleDC(dc), m2 = CreateCompatibleDC(dc); HBITMAP big = CreateCompatibleBitmap(dc, 16, 8), s; HGDIOBJ old = SelectObject(m, big), o2;
    P_CDS cds = (P_CDS)GetProcAddress(GetModuleHandle("GDI32.DLL"), "CreateDIBSection"); int i, k, r; char t[160]; BF b; DWORD px[16];
    g_o = fopen(argc > 1 ? argv[1] : "BFTEST.TXT", "w"); if (!g_o) return 2;
    fprintf(g_o, "display: %d bits, %d planes; CreateDIBSection %s\n", GetDeviceCaps(dc, BITSPIXEL), GetDeviceCaps(dc, PLANES), cds ? "there" : "missing");
    for (i = 0; i < (int)(sizeof g_f / sizeof g_f[0]); i++) {
        const FMT *f = &g_f[i]; HBITMAP c; void *bits = NULL; int td;
        /* bottom-up: the lower row first */
        memset(px, 0, sizeof px);
        for (k = 0; k < 4; k++) { put(px, f, k, f->px[3 - k]); put((char *)px + 4 * f->bpp / 8, f, k, f->px[k]); }
        hdr(&b, f, 4, 2);
        PatBlt(m, 0, 0, 16, 8, BLACKNESS); r = SetDIBitsToDevice(m, 0, 0, 4, 2, 0, 0, 0, 2, px, (BITMAPINFO *)&b, DIB_RGB_COLORS); k = same(m, t, 1); if (r != 2) sprintf(t, "answer %d", r); chk(f, "SetDIBitsToDevice", r == 2 && k, t);
        PatBlt(m, 0, 0, 16, 8, BLACKNESS); r = StretchDIBits(m, 0, 0, 4, 2, 0, 0, 4, 2, px, (BITMAPINFO *)&b, DIB_RGB_COLORS, SRCCOPY); k = same(m, t, 1); if (r <= 0) sprintf(t, "answer %d", r); chk(f, "StretchDIBits", r > 0 && k, t);
        PatBlt(m, 0, 0, 16, 8, BLACKNESS); r = StretchDIBits(m, 0, 0, 8, 4, 0, 0, 4, 2, px, (BITMAPINFO *)&b, DIB_RGB_COLORS, SRCCOPY); k = same(m, t, 2); if (r <= 0) sprintf(t, "answer %d", r); chk(f, "StretchDIBits, double size", r > 0 && k, t);
        c = CreateCompatibleBitmap(dc, 4, 2); r = SetDIBits(dc, c, 0, 2, px, (BITMAPINFO *)&b, DIB_RGB_COLORS); o2 = SelectObject(m2, c); k = same(m2, t, 1); if (r != 2) sprintf(t, "answer %d", r); chk(f, "SetDIBits", r == 2 && k, t); SelectObject(m2, o2); DeleteObject(c);
        c = CreateDIBitmap(dc, &b.h, CBM_INIT, px, (BITMAPINFO *)&b, DIB_RGB_COLORS); k = 0; strcpy(t, "no bitmap"); if (c) { o2 = SelectObject(m2, c); k = same(m2, t, 1); SelectObject(m2, o2); DeleteObject(c); } chk(f, "CreateDIBitmap", k, t);
        if (f->comp && f->bpp == 32) {
            BF q; DWORD d[4]; const FMT *g = f->bpp == 32 ? &g_f[0] : &g_f[5]; HDC sd = m2;
            c = CreateCompatibleBitmap(dc, 4, 2); o2 = SelectObject(sd, c); for (k = 0; k < 4; k++) { SetPixel(sd, k, 0, g_c[k]); SetPixel(sd, k, 1, g_c[3 - k]); } SelectObject(sd, o2);
            memset(d, 0, sizeof d); hdr(&q, f, 4, 2); memset(q.m, 0, sizeof q.m); r = GetDIBits(dc, c, 1, 1, d, (BITMAPINFO *)&q, DIB_RGB_COLORS); (void)g;
            /* red must have the bits of the first mask it names, and so on */
            k = r == 1 && q.m[0] && q.m[1] && q.m[2] && get(d, f, 0) == q.m[0] && get(d, f, 1) == q.m[1] && get(d, f, 2) == q.m[2];
            sprintf(t, "answer %d, masks %lX %lX %lX, pixels %lX %lX %lX", r, q.m[0], q.m[1], q.m[2], get(d, f, 0), get(d, f, 1), get(d, f, 2)); chk(f, "GetDIBits names its masks", k, t); DeleteObject(c);
        }
        if (!cds) continue;
        for (td = 0; td < 2; td++) {
            const char *u = td ? "section, top-down" : "section, bottom-up"; char v[200]; DWORD st = 4 * f->bpp / 8; BYTE *top, *low; DIBSECTION ds; BF q; HBRUSH br; RECT rc;
            hdr(&b, f, 4, td ? -2 : 2); bits = NULL; s = cds(dc, (BITMAPINFO *)&b, DIB_RGB_COLORS, &bits, NULL, 0);
            sprintf(v, "%s: made", u); chk(f, v, s && bits, "no"); if (!s || !bits) continue;
            top = (BYTE *)bits + (td ? 0 : st); low = (BYTE *)bits + (td ? st : 0);
            for (k = 0; k < 4; k++) { put(top, f, k, f->px[k]); put(low, f, k, f->px[3 - k]); }
            o2 = SelectObject(m2, s); PatBlt(m, 0, 0, 16, 8, BLACKNESS); BitBlt(m, 0, 0, 4, 2, m2, 0, 0, SRCCOPY); k = same(m, t, 1); sprintf(v, "%s: written pixels are blitted", u); chk(f, v, k, t);
            /* GDI draws into it: a blue bar over the left half, one green pixel */
            SetRect(&rc, 0, 0, 2, 2); br = CreateSolidBrush(RGB(0, 0, 255)); FillRect(m2, &rc, br); DeleteObject(br); SetPixel(m2, 3, 1, RGB(0, 255, 0)); GdiFlush();
            k = EQ(get(top, f, 0), f->px[2]) && EQ(get(low, f, 1), f->px[2]) && EQ(get(low, f, 3), f->px[1]) && EQ(get(top, f, 2), f->px[2]) && EQ(get(top, f, 3), f->px[3]);
            sprintf(t, "%lX %lX %lX %lX / %lX %lX %lX %lX", get(top, f, 0), get(top, f, 1), get(top, f, 2), get(top, f, 3), get(low, f, 0), get(low, f, 1), get(low, f, 2), get(low, f, 3)); sprintf(v, "%s: GDI's drawing is in the pixels", u); chk(f, v, k, t);
            /* the program changes one of those pixels again */
            put(top, f, 0, f->px[0]); BitBlt(m, 0, 0, 4, 2, m2, 0, 0, SRCCOPY); k = GetPixel(m, 0, 0) == g_c[0] && GetPixel(m, 1, 0) == g_c[2] && GetPixel(m, 3, 1) == g_c[1]; sprintf(v, "%s: and written again", u); chk(f, v, k, "wrong pixel"); SelectObject(m2, o2);
            memset(&ds, 0, sizeof ds); r = GetObject(s, sizeof ds, &ds); k = r == sizeof ds && ds.dsBm.bmBitsPixel == f->bpp && ds.dsBm.bmBits == bits && (ds.dsBmih.biCompression == f->comp || f->bpp == 16) && (!f->comp || !memcmp(ds.dsBitfields, f->m, 12));
            sprintf(t, "size %d, %d bits, compression %ld, masks %lX %lX %lX", r, ds.dsBm.bmBitsPixel, ds.dsBmih.biCompression, ds.dsBitfields[0], ds.dsBitfields[1], ds.dsBitfields[2]); sprintf(v, "%s: GetObject", u); chk(f, v, k, t);
            memset(&q, 0, sizeof q); q.h.biSize = sizeof q.h; r = GetDIBits(dc, s, 0, 0, NULL, (BITMAPINFO *)&q, DIB_RGB_COLORS); sprintf(t, "answer %d, %d bits, %ld x %ld", r, q.h.biBitCount, q.h.biWidth, q.h.biHeight); sprintf(v, "%s: GetDIBits says its format", u); chk(f, v, r && q.h.biBitCount == f->bpp && q.h.biWidth == 4 && (q.h.biHeight == 2 || q.h.biHeight == -2), t);
            DeleteObject(s);
        }
    }
    SelectObject(m, old); DeleteDC(m); DeleteDC(m2); DeleteObject(big); ReleaseDC(NULL, dc);
    fprintf(g_o, "%d ok, %d failed\n", g_ok, g_bad); fclose(g_o);
    return g_bad != 0;
}
