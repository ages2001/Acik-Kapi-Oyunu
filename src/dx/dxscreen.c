/*
 * dxscreen.c - RetroExtender DirectX: a finished frame to the screen
 * by ages2001
 *
 * GDI is the only way to the screen on Windows NT 3.1, and its DIB calls
 * convert pixel by pixel in CSRSS.  Measured there with DXBENCH.EXE for a
 * 640x480 frame:
 *                                          16 colours   256 colours
 *    SetDIBitsToDevice 24 / 32 bpp           214-273 ms     2600 ms
 *    SetDIBitsToDevice 8 bpp                   39-67 ms        9 ms
 *    SetDIBitsToDevice in the screen's depth   23-28 ms        3 ms
 *    SetBitmapBits (raw rows) + BitBlt          7-10 ms      3.7 ms
 * So the frame is brought into the screen's own pixel layout here, written
 * raw into a compatible bitmap and copied with BitBlt - on every Windows and
 * at every depth the same way.
 *
 *    4 bpp   the driver's 16 colours: a 4x4 pattern for each of 4096 colours,
 *            mixed so that its light is the colour's (error kept over the 16
 *            places, then ordered by brightness)
 *    8 bpp   a 6x6x6 colour cube in a palette of our own, ordered dither;
 *            palette pictures (8-bit games) with their own palette
 *    15, 16  ordered dither to the screen's 5 or 6 bits
 *    24, 32  as they are
 */
#include <math.h>
#include "rexdx.h"
#include "rexlegacy.h"

static const BYTE g_bay[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };
static struct {
    int ok, bpp; DWORD fmt;                      /* fmt: the layout as a Direct3D format, 0 for 4 and 8 bpp */
    int rs, gs, bs, bytes;                       /* 15 bits and more: where the channels are */
    HDC mdc; HBITMAP bm, old; int bw, bh, rowb; BYTE *buf;
    WORD *lut;                                   /* [3][16][256]: 8, 15, 16 bpp */
    BYTE *pat;                                   /* [4096][16]: 4 bpp */
    HPALETTE hp; DWORD key[256]; int nkey; BYTE map[256]; int mapped;
    DWORD *prev; int prevok; HWND prevw; DWORD whole;         /* the picture that buf holds; when all of it was last put on the screen */
    int px, py; UINT_PTR later;                  /* where; a timer for the rest is running */
} S;
static CRITICAL_SECTION g_cs; static LONG g_csi;
static void lock(void) { rexl_cs_once(&g_csi, &g_cs); EnterCriticalSection(&g_cs); }
#define unlock() LeaveCriticalSection(&g_cs)

static void set_bitmap(HDC dc, int w, int h)
{
    BITMAP b;
    if (S.bm && S.bw == w && S.bh == h) return;
    if (!S.mdc) S.mdc = CreateCompatibleDC(dc);
    if (S.bm) { SelectObject(S.mdc, S.old); DeleteObject(S.bm); S.bm = NULL; }
    rx_free(S.buf); S.buf = NULL; rx_free(S.prev); S.prev = NULL; S.prevok = 0;
    S.bm = CreateCompatibleBitmap(dc, w, h);
    if (!S.bm) return;
    S.old = (HBITMAP)SelectObject(S.mdc, S.bm); S.bw = w; S.bh = h;
    GetObjectA(S.bm, sizeof b, &b); S.rowb = b.bmWidthBytes;
    S.buf = (BYTE *)rx_alloc((DWORD)S.rowb * h + 16);
}
static int top(DWORD m) { int i = 0; if (!m) return 0; while (!(m & 1)) { m >>= 1; i++; } return i; }
static int width(DWORD m) { int i = 0; while (m) { i += (int)(m & 1); m >>= 1; } return i; }
static void lut_channel(WORD *l, int levels, int mul)      /* l[16][256]: level * mul, dithered between two levels */
{
    int b, c;
    for (b = 0; b < 16; b++) for (c = 0; c < 256; c++) {
        int q = c * (levels - 1), f = q / 255, r = q - f * 255;
        if (r * 32 > (g_bay[b] * 2 + 1) * 255) f++;
        l[b * 256 + c] = (WORD)(f * mul);
    }
}
/* The 16 colours, mixed.  What the eye gets from a pattern is the average of
 * the light, not of the numbers, so the mixing is done on a curve (1.6: half
 * way between the numbers and a monitor's 2.2, because a picture that is scaled
 * once more - a virtual machine's window - is averaged by the numbers).  A
 * colour far from the wanted one costs extra, which keeps the patterns quiet.
 * Windows NT 3.1's VGA driver shows other dark colours than it reports (seen in
 * the screen's own palette registers: "808000" is A8A857, "800000" is A80057). */
static int curve(int v) { return v <= 0 ? 0 : rx_f2i(4080.0 * exp(1.6 * log(v / 255.0))); }
static void init_palette16(HDC dc)
{
    PALETTEENTRY pe[16]; int i, k, n, c, lum[16], q[16][3], lv[16]; long pen[16]; BYTE cell[16][3];
    static const DWORD vga[16] = { 0, 0x800000, 0x008000, 0x808000, 0x000080, 0x800080, 0x008080, 0x808080, 0xC0C0C0, 0xFF0000, 0x00FF00, 0xFFFF00, 0x0000FF, 0xFF00FF, 0x00FFFF, 0xFFFFFF };
    static const DWORD n31[9] = { 0, 0xA80057, 0x00A857, 0xA8A857, 0x0000A8, 0xA857A8, 0x57A8A8, 0x87888F, 0xC0C7C8 };
    S.pat = (BYTE *)rx_alloc(65536); if (!S.pat) return;
    if (GetSystemPaletteEntries(dc, 0, 16, pe) != 16)
        for (i = 0; i < 16; i++) { pe[i].peRed = (BYTE)(vga[i] >> 16); pe[i].peGreen = (BYTE)(vga[i] >> 8); pe[i].peBlue = (BYTE)vga[i]; }
    for (i = 0; i < 16; i++) {
        cell[i][0] = (BYTE)(pe[i].peRed >> 4); cell[i][1] = (BYTE)(pe[i].peGreen >> 4); cell[i][2] = (BYTE)(pe[i].peBlue >> 4);
        if (LOWORD(GetVersion()) == 0x0A03 && i < 9 && (((DWORD)pe[i].peRed << 16) | ((DWORD)pe[i].peGreen << 8) | pe[i].peBlue) == vga[i])
            { pe[i].peRed = (BYTE)(n31[i] >> 16); pe[i].peGreen = (BYTE)(n31[i] >> 8); pe[i].peBlue = (BYTE)n31[i]; }
        q[i][0] = curve(pe[i].peRed); q[i][1] = curve(pe[i].peGreen); q[i][2] = curve(pe[i].peBlue); lv[i] = curve(i * 17);
        lum[i] = q[i][0] * 77 + q[i][1] * 150 + q[i][2] * 29;
    }
    for (c = 0; c < 4096; c++) {
        int r = lv[c >> 8], g = lv[(c >> 4) & 15], b = lv[c & 15], er = 0, eg = 0, eb = 0; BYTE cd[16];
        for (i = 0; i < 16; i++) if (cell[i][0] == c >> 8 && cell[i][1] == ((c >> 4) & 15) && cell[i][2] == (c & 15)) break;
        if (i < 16) { memset(S.pat + c * 16, i, 16); continue; }         /* one of the screen's own colours: pure */
        for (i = 0; i < 16; i++) {
            long dr = (c >> 8) * 17 - pe[i].peRed, dg = ((c >> 4) & 15) * 17 - pe[i].peGreen, db = (c & 15) * 17 - pe[i].peBlue;
            pen[i] = (dr * dr * 3 + dg * dg * 4 + db * db * 2) * 77;
        }
        for (n = 0; n < 16; n++) {
            int best = 0; long bd = 0x7FFFFFFF;
            for (i = 0; i < 16; i++) {
                long dr = r + er - q[i][0], dg = g + eg - q[i][1], db = b + eb - q[i][2], dd = dr * dr * 3 + dg * dg * 4 + db * db * 2 + pen[i];
                if (dd < bd) { bd = dd; best = i; }
            }
            cd[n] = (BYTE)best; er += r - q[best][0]; eg += g - q[best][1]; eb += b - q[best][2];
        }
        for (i = 1; i < 16; i++) { BYTE t = cd[i]; for (k = i; k > 0 && lum[cd[k - 1]] > lum[t]; k--) cd[k] = cd[k - 1]; cd[k] = t; }
        for (i = 0; i < 16; i++) S.pat[c * 16 + i] = cd[g_bay[i]];
    }
}
static void init(HDC dc)
{
    DWORD m[3]; int i;
    S.ok = 1; S.bpp = GetDeviceCaps(dc, BITSPIXEL) * GetDeviceCaps(dc, PLANES);
    if (S.bpp == 4) { init_palette16(dc); return; }
    if (S.bpp < 4) return;
    S.lut = (WORD *)rx_alloc(3 * 16 * 256 * 2);
    if (S.bpp == 8) { if (S.lut) { lut_channel(S.lut, 6, 1); lut_channel(S.lut + 4096, 6, 6); lut_channel(S.lut + 8192, 6, 36); } return; }
    /* where red, green and blue are: asked of a bitmap (a 16-bit screen may be 5-5-5 or 5-6-5) */
    set_bitmap(dc, 4, 1); m[0] = m[1] = m[2] = 0;
    S.bytes = S.bpp == 15 ? 2 : S.bpp / 8;
    if (S.bm && S.buf) {
        SetPixel(S.mdc, 0, 0, RGB(255, 0, 0)); SetPixel(S.mdc, 1, 0, RGB(0, 255, 0)); SetPixel(S.mdc, 2, 0, RGB(0, 0, 255)); GdiFlush();
        GetBitmapBits(S.bm, S.rowb, S.buf);
        for (i = 0; i < 3; i++) memcpy(&m[i], S.buf + i * S.bytes, S.bytes);
    }
    if (S.bytes >= 3) for (i = 0; i < 3; i++) m[i] &= 0xFFFFFF;
    if (!m[0] || !m[1] || !m[2]) { m[0] = S.bytes == 2 ? 0xF800 : 0xFF0000UL; m[1] = S.bytes == 2 ? 0x7E0 : 0xFF00; m[2] = S.bytes == 2 ? 0x1F : 0xFF; }
    S.rs = top(m[0]); S.gs = top(m[1]); S.bs = top(m[2]);
    if (S.bytes == 2) {
        if (S.lut) { lut_channel(S.lut, 1 << width(m[0]), 1 << S.rs); lut_channel(S.lut + 4096, 1 << width(m[1]), 1 << S.gs); lut_channel(S.lut + 8192, 1 << width(m[2]), 1 << S.bs); }
        S.fmt = width(m[1]) == 6 ? RXF_R5G6B5 : RXF_X1R5G5B5;
    } else if (S.rs == 16) S.fmt = S.bytes == 4 ? RXF_X8R8G8B8 : RXF_R8G8B8;
}
static void ready(void) { HDC dc; if (S.ok) return; dc = GetDC(NULL); init(dc); ReleaseDC(NULL, dc); }
int rx_screen_bpp(void) { lock(); ready(); unlock(); return S.bpp; }
DWORD rx_screen_fmt(void) { lock(); ready(); unlock(); return S.bpp == 16 || S.bpp == 15 ? S.fmt : RXF_X8R8G8B8; }

/* 8 bpp: our palette (the colour cube, or the picture's own) and the value
 * each of its entries has in the bitmap - the system places them where it can */
static void palette8(HDC dc, const DWORD *pal)
{
    struct { WORD v, n; PALETTEENTRY e[256]; } lp; int i, fresh = 0, n = pal ? 256 : 216; HPALETTE o1, o2;
    if (!S.hp || S.nkey != n || (pal && memcmp(S.key, pal, 1024))) {
        lp.v = 0x300; lp.n = (WORD)n;
        for (i = 0; i < n; i++) {
            if (pal) { lp.e[i].peRed = (BYTE)(pal[i] >> 16); lp.e[i].peGreen = (BYTE)(pal[i] >> 8); lp.e[i].peBlue = (BYTE)pal[i]; }
            else { lp.e[i].peRed = (BYTE)(i % 6 * 51); lp.e[i].peGreen = (BYTE)(i / 6 % 6 * 51); lp.e[i].peBlue = (BYTE)(i / 36 * 51); }
            lp.e[i].peFlags = PC_NOCOLLAPSE;
        }
        if (S.hp) DeleteObject(S.hp);
        S.hp = CreatePalette((LOGPALETTE *)&lp); S.nkey = n; if (pal) memcpy(S.key, pal, 1024); fresh = 1;
    }
    o1 = SelectPalette(dc, S.hp, FALSE);
    if (RealizePalette(dc) > 0) fresh = 1;
    if (fresh || !S.mapped) {
        struct { BITMAPINFOHEADER h; WORD ix[256]; } bi; BYTE row[256]; HBITMAP t; HDC d2 = CreateCompatibleDC(dc);
        S.prevok = 0;
        memset(&bi.h, 0, sizeof bi.h); bi.h.biSize = sizeof bi.h; bi.h.biWidth = 256; bi.h.biHeight = 1; bi.h.biPlanes = 1; bi.h.biBitCount = 8;
        for (i = 0; i < 256; i++) { bi.ix[i] = (WORD)(i < n ? i : 0); row[i] = (BYTE)i; }
        t = CreateCompatibleBitmap(dc, 256, 1); o2 = SelectPalette(d2, S.hp, FALSE); RealizePalette(d2);
        if (t && SetDIBits(d2, t, 0, 1, row, (BITMAPINFO *)&bi, DIB_PAL_COLORS)) { GdiFlush(); GetBitmapBits(t, 256, S.map); S.mapped = 1; }
        else for (i = 0; i < 256; i++) S.map[i] = (BYTE)i;
        SelectPalette(d2, o2, FALSE); DeleteDC(d2); if (t) DeleteObject(t);
    }
    SelectPalette(dc, o1, TRUE);
    SelectPalette(dc, S.hp, FALSE); RealizePalette(dc);           /* (stays selected for the BitBlt) */
}

/* one row in the screen's layout */
static void put(const DWORD *s, BYTE *d, int n, int y)
{
    int x, b = (y & 3) * 4;
    if (S.bpp == 4 && S.pat) {
        const BYTE *p = S.pat + b;
        for (x = 0; x + 1 < n; x += 2) {
            DWORD v = s[x], w = s[x + 1];
            d[x >> 1] = (BYTE)((p[((((v >> 12) & 0xF00) | ((v >> 8) & 0xF0) | ((v >> 4) & 0xF)) << 4) + (x & 3)] << 4) |
                                p[((((w >> 12) & 0xF00) | ((w >> 8) & 0xF0) | ((w >> 4) & 0xF)) << 4) + ((x + 1) & 3)]);
        }
        if (x < n) { DWORD v = s[x]; d[x >> 1] = (BYTE)(p[((((v >> 12) & 0xF00) | ((v >> 8) & 0xF0) | ((v >> 4) & 0xF)) << 4) + (x & 3)] << 4); }
    } else if (S.bpp == 8 && S.lut) {
        for (x = 0; x < n; x++) { DWORD v = s[x]; const WORD *l = S.lut + (b + (x & 3)) * 256; d[x] = S.map[l[(v >> 16) & 0xFF] + l[4096 + ((v >> 8) & 0xFF)] + l[8192 + (v & 0xFF)]]; }
    } else if (S.bytes == 2 && S.lut) {
        WORD *w = (WORD *)d;
        for (x = 0; x < n; x++) { DWORD v = s[x]; const WORD *l = S.lut + (b + (x & 3)) * 256; w[x] = (WORD)(l[(v >> 16) & 0xFF] | l[4096 + ((v >> 8) & 0xFF)] | l[8192 + (v & 0xFF)]); }
    } else if (S.bytes == 4) {
        DWORD *q = (DWORD *)d;
        if (S.rs == 16) memcpy(d, s, n * 4);
        else for (x = 0; x < n; x++) { DWORD v = s[x]; q[x] = (((v >> 16) & 0xFF) << S.rs) | (((v >> 8) & 0xFF) << S.gs) | ((v & 0xFF) << S.bs); }
    } else if (S.bytes == 3) {
        for (x = 0; x < n; x++, d += 3) { DWORD v = s[x]; d[S.rs >> 3] = (BYTE)(v >> 16); d[S.gs >> 3] = (BYTE)(v >> 8); d[S.bs >> 3] = (BYTE)v; }
    } else if (S.bpp == 1) {
        memset(d, 0, (n + 7) / 8);
        for (x = 0; x < n; x++) { DWORD v = s[x]; if ((((v >> 16) & 0xFF) * 77 + ((v >> 8) & 0xFF) * 150 + (v & 0xFF) * 29) >> 4 > (DWORD)(g_bay[b + (x & 3)] * 256 + 128)) d[x >> 3] |= (BYTE)(0x80 >> (x & 7)); }
    }
}
/* source rows src of im into dst (client pixels) of the window, scaled when the sizes differ */
/* the whole picture once more, some time after frames of which only a part
 * went to the screen: the window may have been covered meanwhile */
static void CALLBACK whole_later(HWND w, UINT m, UINT_PTR id, DWORD t)
{
    HDC dc; (void)m; (void)t;
    KillTimer(w, id);
    lock();
    S.later = 0;
    if (w == S.prevw && S.prevok && S.bm && (dc = GetDC(w)) != NULL) { BitBlt(dc, S.px, S.py, S.bw, S.bh, S.mdc, 0, 0, SRCCOPY); ReleaseDC(w, dc); S.whole = GetTickCount(); }
    unlock();
}
void rx_show(HWND w, const RXIMG *im, const RECT *src, const RECT *dst, DWORD flags)
{
    RECT s, d, cl; HDC dc; int x0, x1, y0, y1, n, y, dw, dh, sw, sh, plain, raw8, whole; DWORD *row, *r2, *big = NULL; int have = -1;
    HPALETTE op = NULL; int cx0 = 0x7FFFFFFF, cx1 = 0, cy0 = 0x7FFFFFFF, cy1 = 0, cmp; DWORD now;       /* what has changed */
    lock();
    dc = GetDC(w); if (!dc) { unlock(); return; }
    if (!S.ok) init(dc);
    if (src) s = *src; else SetRect(&s, 0, 0, im->w, im->h);
    if (w) GetClientRect(w, &cl); else SetRect(&cl, 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
    if (dst) d = *dst; else if (flags & RXS_STRETCH) d = cl; else SetRect(&d, 0, 0, s.right - s.left, s.bottom - s.top);
    s.left = RX_MAX(s.left, 0); s.top = RX_MAX(s.top, 0); s.right = RX_MIN(s.right, im->w); s.bottom = RX_MIN(s.bottom, im->h);
    dw = d.right - d.left; dh = d.bottom - d.top; sw = s.right - s.left; sh = s.bottom - s.top;
    x0 = RX_MAX(d.left, cl.left); x1 = RX_MIN(d.right, cl.right); y0 = RX_MAX(d.top, cl.top); y1 = RX_MIN(d.bottom, cl.bottom);
    n = x1 - x0;
    if (n <= 0 || y1 <= y0 || sw <= 0 || sh <= 0) goto out;
    set_bitmap(dc, n, y1 - y0);
    if (!S.bm || !S.buf) goto out;
    raw8 = S.bpp == 8 && im->fmt == RXF_P8 && im->pal;
    if (S.bpp == 8) { op = (HPALETTE)SelectPalette(dc, (HPALETTE)GetStockObject(DEFAULT_PALETTE), TRUE); palette8(dc, raw8 ? im->pal : NULL); }
    plain = dw == sw && dh == sh; whole = dw % sw == 0 && dh % sh == 0;
    row = (DWORD *)rx_alloc((RX_MAX(im->w, n) * 2 + 8) * 4); if (!row) goto out;
    r2 = row + RX_MAX(im->w, n) + 4;
    /* only the pixels that differ from the last picture are converted, and only
     * that part is copied to the screen - all of it four times a second, by a
     * timer when no more frames come (the window may have been covered) */
    cmp = plain && !raw8 && S.bytes < 3 && (im->fmt == RXF_X8R8G8B8 || im->fmt == RXF_A8R8G8B8);
    if (cmp && !S.prev) S.prev = (DWORD *)rx_alloc((DWORD)n * (y1 - y0) * 4);
    if (!S.prev) cmp = 0;
    if (!cmp || S.prevw != w) S.prevok = 0;
    S.prevw = w;
    for (y = y0; y < y1; y++) {
        BYTE *o = S.buf + (y - y0) * S.rowb; int x;
        if (cmp) {
            const DWORD *q = (const DWORD *)(im->bits + (s.top + y - d.top) * im->pitch) + s.left + x0 - d.left; DWORD *v = S.prev + (y - y0) * n; int e = n;
            x = 0;
            if (S.prevok) { while (x < n && !((q[x] ^ v[x]) & 0xFFFFFF)) x++; if (x == n) continue; while (!((q[e - 1] ^ v[e - 1]) & 0xFFFFFF)) e--; }
            x &= ~7; e = RX_MIN((e + 7) & ~7, n);          /* whole bytes, and the same place in the 4x4 patterns */
            memcpy(v + x, q + x, (e - x) * 4); put(q + x, o + (S.bytes ? x * S.bytes : x * S.bpp / 8), e - x, y);
            if (x < cx0) cx0 = x; if (e > cx1) cx1 = e; if (y < cy0) cy0 = y; cy1 = y + 1;
            continue;
        }
        if (raw8) {
            const BYTE *q = im->bits + (s.top + (plain ? y - d.top : (int)((double)(y - d.top) * sh / dh))) * im->pitch + s.left;
            if (plain) for (q += x0 - d.left, x = 0; x < n; x++) o[x] = S.map[q[x]];
            else { DWORD du = ((DWORD)sw << 16) / dw, u = du * (x0 - d.left); for (x = 0; x < n; x++, u += du) o[x] = S.map[q[u >> 16]]; }
            continue;
        }
        if (plain) {
            const BYTE *q = im->bits + (s.top + y - d.top) * im->pitch;
            if (im->fmt == RXF_X8R8G8B8 || im->fmt == RXF_A8R8G8B8) put((const DWORD *)q + s.left + x0 - d.left, o, n, y);
            else { rx_to32(im->fmt, q, row, im->w, im->pal); put(row + s.left + x0 - d.left, o, n, y); }
        } else {
            /* scaled: whole multiples stay sharp, everything else is filtered */
            if (whole) {
                int iy = s.top + (y - d.top) / (dh / sh), k = dw / sw, u = x0 - d.left;
                if (iy != have) {
                    rx_to32(im->fmt, im->bits + iy * im->pitch, r2, im->w, im->pal);
                    for (x = 0; x < n; x++, u++) row[x] = r2[s.left + u / k];
                    have = iy;
                }
            } else {
                if (y == y0) {
                    RXIMG t; RECT a;
                    t.bits = (BYTE *)rx_alloc((DWORD)n * (y1 - y0) * 4); t.pitch = n * 4; t.w = n; t.h = y1 - y0; t.fmt = RXF_X8R8G8B8; t.pal = NULL;
                    big = (DWORD *)t.bits; if (!big) break;
                    SetRect(&a, d.left - x0, d.top - y0, d.right - x0, d.bottom - y0);
                    rx_copy(&t, &a, im, &s, RX_FLT_LINEAR);
                }
                put(big + (y - y0) * n, o, n, y);
                continue;
            }
            put(row, o, n, y);
        }
    }
    rx_free(row); rx_free(big);
    now = GetTickCount();
    if (!cmp) SetBitmapBits(S.bm, (DWORD)S.rowb * (y1 - y0), S.buf);
    else if (cx1 > cx0) SetBitmapBits(S.bm, (DWORD)S.rowb * (cy1 - y0), S.buf);
    if (!cmp || !S.prevok || S.bpp == 8 || now - S.whole > 250 || S.px != x0 || S.py != y0) { BitBlt(dc, x0, y0, n, y1 - y0, S.mdc, 0, 0, SRCCOPY); S.whole = now; }
    else {
        if (cx1 > cx0) BitBlt(dc, x0 + cx0, cy0, cx1 - cx0, cy1 - cy0, S.mdc, cx0, cy0 - y0, SRCCOPY);
        if (!S.later && w) S.later = SetTimer(w, 0x5244, 250, (TIMERPROC)whole_later);
    }
    S.px = x0; S.py = y0;
    S.prevok = cmp;
    if ((flags & RXS_STRETCH) && w) {                          /* what the picture leaves of the window: black */
        if (y0 > cl.top) PatBlt(dc, 0, 0, cl.right, y0, BLACKNESS);
        if (y1 < cl.bottom) PatBlt(dc, 0, y1, cl.right, cl.bottom - y1, BLACKNESS);
        if (x0 > cl.left) PatBlt(dc, 0, y0, x0, y1 - y0, BLACKNESS);
        if (x1 < cl.right) PatBlt(dc, x1, y0, cl.right - x1, y1 - y0, BLACKNESS);
    }
out:
    if (op) SelectPalette(dc, op, TRUE);
    ReleaseDC(w, dc); GdiFlush();
    unlock();
}

/* ---- the window of a full-screen program -------------------------------- */
static struct { HWND w; LONG st, ex; RECT r; } g_cov[8];
void rx_cover(HWND w, int on)
{
    int i, k = -1;
    if (!w || !IsWindow(w)) return;
    for (i = 0; i < 8; i++) if (g_cov[i].w == w) k = i;
    if (on) {
        if (k < 0) {
            for (i = 0; i < 8 && k < 0; i++) if (!g_cov[i].w || !IsWindow(g_cov[i].w)) k = i;
            if (k < 0) return;
            g_cov[k].w = w; g_cov[k].st = GetWindowLongA(w, GWL_STYLE); g_cov[k].ex = GetWindowLongA(w, GWL_EXSTYLE); GetWindowRect(w, &g_cov[k].r);
        }
        SetWindowLongA(w, GWL_STYLE, (g_cov[k].st & ~(WS_CAPTION | WS_THICKFRAME | WS_MINIMIZE | WS_MAXIMIZE)) | WS_POPUP | WS_VISIBLE);
        SetWindowPos(w, HWND_TOP, 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), 0x0020 /* SWP_FRAMECHANGED */ | SWP_SHOWWINDOW);
        SetForegroundWindow(w);
    } else if (k >= 0) {
        SetWindowLongA(w, GWL_STYLE, (g_cov[k].st & ~WS_VISIBLE) | (GetWindowLongA(w, GWL_STYLE) & WS_VISIBLE));
        SetWindowPos(w, NULL, g_cov[k].r.left, g_cov[k].r.top, g_cov[k].r.right - g_cov[k].r.left, g_cov[k].r.bottom - g_cov[k].r.top, SWP_NOZORDER | SWP_NOACTIVATE | 0x0020);
        g_cov[k].w = NULL;
    }
}

/* ---- GDI on a surface --------------------------------------------------- */
/* DIB sections from the system or, where it has none (NT 3.1), from REXSHIM -
 * then with REXSHIM's own SelectObject / GdiFlush / Delete*, which keep the
 * bitmap and its memory in step */
static FARPROC gx(const char *n)
{
    static HMODULE m;
    if (!m) { m = GetModuleHandleA("GDI32.DLL"); if (!m || !GetProcAddress(m, "CreateDIBSection")) { m = GetModuleHandleA("REXSHIM.DLL"); if (!m) m = LoadLibraryA("REXSHIM.DLL"); } }
    return m ? GetProcAddress(m, n) : NULL;
}
static FARPROC gy(const char *n) { FARPROC f = gx(n); return f ? f : GetProcAddress(GetModuleHandleA("GDI32.DLL"), n); }
HDC rx_dc_open(const RXIMG *im, HBITMAP *bm, void **bits)
{
    typedef HBITMAP (WINAPI *P_CDS)(HDC, const BITMAPINFO *, UINT, void **, HANDLE, DWORD); typedef HGDIOBJ (WINAPI *P_SEL)(HDC, HGDIOBJ);
    struct { BITMAPINFOHEADER h; DWORD c[256]; } bi; HDC sc, dc; P_CDS cds = (P_CDS)gx("CreateDIBSection"); P_SEL sel = (P_SEL)gy("SelectObject");
    int p8 = im->fmt == RXF_P8, y;
    *bm = NULL; *bits = NULL;
    if (!cds || !sel) return NULL;
    memset(&bi.h, 0, sizeof bi.h); bi.h.biSize = sizeof bi.h; bi.h.biWidth = im->w; bi.h.biHeight = -im->h; bi.h.biPlanes = 1; bi.h.biBitCount = (WORD)(p8 ? 8 : 32);
    if (p8) for (y = 0; y < 256; y++) bi.c[y] = im->pal ? im->pal[y] & 0xFFFFFF : y * 0x10101UL;
    sc = GetDC(NULL); dc = CreateCompatibleDC(sc);
    *bm = cds(sc, (BITMAPINFO *)&bi, DIB_RGB_COLORS, bits, NULL, 0);
    ReleaseDC(NULL, sc);
    if (!*bm || !*bits || !dc) { if (dc) DeleteDC(dc); return NULL; }
    for (y = 0; y < im->h; y++) {
        const BYTE *s = im->bits + y * im->pitch;
        if (p8) memcpy((BYTE *)*bits + y * ((im->w + 3) & ~3), s, im->w); else rx_to32(im->fmt, s, (DWORD *)*bits + y * im->w, im->w, im->pal);
    }
    sel(dc, *bm);
    return dc;
}
void rx_dc_close(HDC dc, HBITMAP bm, void *bits, const RXIMG *im, int back)
{
    typedef BOOL (WINAPI *P_F)(void); typedef BOOL (WINAPI *P_D)(HANDLE); P_F fl = (P_F)gy("GdiFlush"); P_D deld = (P_D)gy("DeleteDC"), delo = (P_D)gy("DeleteObject");
    int y;
    if (fl) fl();
    if (back) for (y = 0; y < im->h; y++) {
        BYTE *d = im->bits + y * im->pitch;
        if (im->fmt == RXF_P8) memcpy(d, (BYTE *)bits + y * ((im->w + 3) & ~3), im->w); else rx_from32(im->fmt, (DWORD *)bits + y * im->w, d, im->w);
    }
    if (deld) deld(dc);
    if (delo) delo(bm);
}
