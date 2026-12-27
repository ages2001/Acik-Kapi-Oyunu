/*
 * dxscreen.c - RetroExtender DirectX: a finished frame to the screen
 * by the Retro Driver Consortium (initial development: ages2001)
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

/* The order in which the 16 places of a 4 x 4 field get the darker colours.  Every beginning of it lies evenly in the
 * field, and evenly on the four grids of every second row and column: with the usual order (0 8 2 10 / 12 4 14 6 ...)
 * the few red and purple dots of a brown or a sky all stood on one of them, and the picture of a virtual machine's
 * window at half size, or a photograph of the screen, was pink.  Measured on two games: 33 and 35 off at half size
 * before, 13 and 18 now; the means and the noise are the same. */
static const BYTE g_bay[16] = { 14, 2, 10, 5, 11, 6, 15, 3, 0, 9, 4, 12, 7, 13, 1, 8 };
struct RXKEY { HWND w; DWORD fmt; int sw, sh, x0, y0; RECT d; };      /* which picture, where */
static struct {
    int ok, bpp; DWORD fmt;                      /* fmt: the layout as a Direct3D format, 0 for 4 and 8 bpp */
    int rs, gs, bs, bytes;                       /* 15 bits and more: where the channels are */
    HDC mdc; HBITMAP bm, old; int bw, bh, rowb; BYTE *buf;
    WORD *lut;                                   /* [3][16][256]: 8, 15, 16 bpp */
    BYTE *pat;                                   /* [4096][16]: 4 bpp */
    HPALETTE hp; DWORD key[256]; int nkey; BYTE map[256]; int mapped;
    BYTE *t4; DWORD lpal[256];                   /* [16][256]: 4 bpp, a palette's colours at the 16 places; that palette */
    struct RXKEY k; BYTE *prev; int prevok; DWORD whole, cost;      /* the picture that buf holds; when all of it was last put on the screen and how long that took */
    UINT_PTR later;                              /* a timer for the rest is running */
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
 * once more - a virtual machine's window - is averaged by the numbers).  Below
 * 160 the curve is a straight line: with the power down to 0 a dark scene came
 * out at half its brightness (a level of GTA 2 at dusk: 45 45 10 became 23 20
 * 17, now 39 38 24) and small parts of a colour were lost (gold became red).  A
 * colour far from the wanted one costs extra, which keeps the patterns quiet.
 * Windows NT 3.1's VGA driver shows other dark colours than it reports (seen in
 * the screen's own palette registers: "808000" is A8A857, "800000" is A80057). */
/* This file is in OPENGL32.DLL too, which is bound like the program's own files: there GetVersion gives the Windows the
 * program is told (Java: 6.1), and Minecraft's earth was mixed for a palette that Windows NT 3.1 does not show - pink and
 * teal instead of brown.  REXCORE knows the real one. */
static int nt31(void)
{
    typedef DWORD (WINAPI *HV)(void); HMODULE core = GetModuleHandleA("REXCORE.DLL"); HV hv = core ? (HV)GetProcAddress(core, "RexHostVersion") : NULL;
    return LOWORD(hv ? hv() : GetVersion()) == 0x0A03;
}
static int curve(int v) { return v <= 0 ? 0 : v < 160 ? curve(160) * v / 160 : rx_f2i(4080.0 * exp(1.6 * log(v / 255.0))); }
static void init_palette16(HDC dc)
{
    PALETTEENTRY pe[16]; int n3 = nt31(), i, k, n, c, lum[16], q[16][3], lv[16], at[16]; long pen[16]; BYTE cell[16][3];
    static const DWORD vga[16] = { 0, 0x800000, 0x008000, 0x808000, 0x000080, 0x800080, 0x008080, 0x808080, 0xC0C0C0, 0xFF0000, 0x00FF00, 0xFFFF00, 0x0000FF, 0xFF00FF, 0x00FFFF, 0xFFFFFF };
    static const DWORD n31[9] = { 0, 0xA80057, 0x00A857, 0xA8A857, 0x0000A8, 0xA857A8, 0x57A8A8, 0x87888F, 0xC0C7C8 };
    S.pat = (BYTE *)rx_alloc(65536); if (!S.pat) return;
    if (GetSystemPaletteEntries(dc, 0, 16, pe) != 16)
        for (i = 0; i < 16; i++) { pe[i].peRed = (BYTE)(vga[i] >> 16); pe[i].peGreen = (BYTE)(vga[i] >> 8); pe[i].peBlue = (BYTE)vga[i]; }
    for (i = 0; i < 16; i++) {
        cell[i][0] = (BYTE)(pe[i].peRed >> 4); cell[i][1] = (BYTE)(pe[i].peGreen >> 4); cell[i][2] = (BYTE)(pe[i].peBlue >> 4);
        if (n3 && i < 9 && (((DWORD)pe[i].peRed << 16) | ((DWORD)pe[i].peGreen << 8) | pe[i].peBlue) == vga[i])
            { pe[i].peRed = (BYTE)(n31[i] >> 16); pe[i].peGreen = (BYTE)(n31[i] >> 8); pe[i].peBlue = (BYTE)n31[i]; }
        q[i][0] = curve(pe[i].peRed); q[i][1] = curve(pe[i].peGreen); q[i][2] = curve(pe[i].peBlue);
        lum[i] = q[i][0] * 77 + q[i][1] * 150 + q[i][2] * 29;
    }
    for (i = 0; i < 16; i++) { at[i] = !i ? 0 : i == 15 ? 255 : i * 16 + 8; lv[i] = curve(at[i]); }      /* (put() cuts the lower bits off: the middle of what falls together) */
    for (c = 0; c < 4096; c++) {
        int r = lv[c >> 8], g = lv[(c >> 4) & 15], b = lv[c & 15], er = 0, eg = 0, eb = 0; BYTE cd[16];
        for (i = 0; i < 16; i++) if (cell[i][0] == c >> 8 && cell[i][1] == ((c >> 4) & 15) && cell[i][2] == (c & 15)) break;
        if (i < 16) { memset(S.pat + c * 16, i, 16); continue; }         /* one of the screen's own colours: pure */
        for (i = 0; i < 16; i++) {
            long dr = at[c >> 8] - pe[i].peRed, dg = at[(c >> 4) & 15] - pe[i].peGreen, db = at[c & 15] - pe[i].peBlue;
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
    if (w == S.k.w && S.prevok && S.bm && (dc = GetDC(w)) != NULL) { BitBlt(dc, S.k.x0, S.k.y0, S.bw, S.bh, S.mdc, 0, 0, SRCCOPY); ReleaseDC(w, dc); S.whole = GetTickCount(); }
    unlock();
}
/* the bytes lo..hi of a that differ from b; 0: none */
static int differs(const BYTE *a, const BYTE *b, int n, int *lo, int *hi)
{
    int i = 0, m = n & ~3, e = n;
    while (i < m && *(const DWORD *)(a + i) == *(const DWORD *)(b + i)) i += 4;
    while (i < n && a[i] == b[i]) i++;
    if (i == n) return 0;
    while (e > m && a[e - 1] == b[e - 1]) e--;
    if (e == m) while (*(const DWORD *)(a + e - 4) == *(const DWORD *)(b + e - 4)) e -= 4;
    *lo = i; *hi = e;
    return 1;
}
/* a row of palette pixels in the screen's layout (4 and 8 bpp) */
static void put8(const BYTE *s, BYTE *d, int n, int y)
{
    int x;
    if (S.bpp == 8) for (x = 0; x < n; x++) d[x] = S.map[s[x]];
    else {
        const BYTE *t = S.t4 + (y & 3) * 1024;
        for (x = 0; x + 1 < n; x += 2) d[x >> 1] = (BYTE)((t[((x & 3) << 8) + s[x]] << 4) | t[(((x + 1) & 3) << 8) + s[x + 1]]);
        if (x < n) d[x >> 1] = (BYTE)(t[((x & 3) << 8) + s[x]] << 4);
    }
}
static DWORD l8(DWORD a, DWORD b, DWORD f)       /* a + (b - a) * f/256, four channels */
{
    DWORD m = 0xFF00FFUL, x = a & m, y = (a >> 8) & m;
    return ((x + ((((b & m) - x) * f) >> 8)) & m) | (((y + (((((b >> 8) & m) - y) * f) >> 8)) & m) << 8);
}
/* The picture im (its part src) into window w (dst, or all of it).  Only the
 * pixels that differ from the last picture are converted, and only that part
 * is copied to the screen - all of it up to four times a second (as often as
 * takes no more than a ninth of the time), by a timer when no
 * more frames come (the window may have been covered).  part: nothing outside
 * of these pixels has changed; NULL: look everywhere.
 * Scaled by whole numbers the picture stays sharp, otherwise it is filtered. */
static HDC g_to;                                 /* not to a window but there (rx_show_dc) */
void rx_show_part(HWND w, const RXIMG *im, const RECT *src, const RECT *dst, DWORD flags, const RECT *part)
{
    RECT s, d, cl; HDC dc; HPALETTE op = NULL; struct RXKEY k; const RXFMT *f = rx_fmt(im->fmt);
    int x, y, dw, dh, sw, sh, n, by, mx, my, p8, x0, x1, y0, y1, cx0 = 0x7FFFFFFF, cx1 = 0, cy0 = 0x7FFFFFFF, cy1 = 0, have = -1, hv0 = -1, hv1 = -1; DWORD now, du = 0, dv = 0;
    int *lo = NULL, *hi; DWORD *r0, *r1, *row; BYTE *ex;
    if (!f || (im->fmt == RXF_P8 && !im->pal)) return;
    lock();
    dc = g_to ? g_to : GetDC(w); if (!dc) { unlock(); return; }
    if (!S.ok) init(dc);
    if (src) s = *src; else SetRect(&s, 0, 0, im->w, im->h);
    if (w) GetClientRect(w, &cl); else SetRect(&cl, 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
    if (dst) d = *dst; else if (flags & RXS_STRETCH) d = cl; else SetRect(&d, 0, 0, s.right - s.left, s.bottom - s.top);
    s.left = RX_MAX(s.left, 0); s.top = RX_MAX(s.top, 0); s.right = RX_MIN(s.right, im->w); s.bottom = RX_MIN(s.bottom, im->h);
    dw = d.right - d.left; dh = d.bottom - d.top; sw = s.right - s.left; sh = s.bottom - s.top;
    x0 = RX_MAX(d.left, cl.left); x1 = RX_MIN(d.right, cl.right); y0 = RX_MAX(d.top, cl.top); y1 = RX_MIN(d.bottom, cl.bottom);
    n = x1 - x0; by = f->bits / 8;
    if (n <= 0 || y1 <= y0 || sw <= 0 || sh <= 0) goto out;
    set_bitmap(dc, n, y1 - y0);
    if (!S.bm || !S.buf) goto out;
    p8 = im->fmt == RXF_P8;
    if (S.bpp == 8) { op = (HPALETTE)SelectPalette(dc, (HPALETTE)GetStockObject(DEFAULT_PALETTE), TRUE); palette8(dc, p8 ? im->pal : NULL); }
    memset(&k, 0, sizeof k); k.w = w; k.fmt = im->fmt; k.sw = sw; k.sh = sh; k.d = d; k.x0 = x0; k.y0 = y0;
    if (memcmp(&k, &S.k, sizeof k)) { rx_free(S.prev); S.prev = NULL; S.k = k; }
    if (!S.prev) { S.prev = (BYTE *)rx_alloc((DWORD)sw * by * sh); S.prevok = 0; if (!S.prev) goto out; }
    if (p8 && memcmp(S.lpal, im->pal, 1024)) {
        S.prevok = 0; memcpy(S.lpal, im->pal, 1024);
        if (S.bpp == 4 && S.pat && !S.t4) S.t4 = (BYTE *)rx_alloc(4096);
        if (S.t4) for (x = 0; x < 256; x++) { DWORD v = im->pal[x]; const BYTE *q = S.pat + ((((v >> 12) & 0xF00) | ((v >> 8) & 0xF0) | ((v >> 4) & 0xF)) << 4); for (y = 0; y < 16; y++) S.t4[(y << 8) + x] = q[y]; }
    }
    lo = (int *)rx_alloc((DWORD)sh * 8 + (DWORD)(sw * 2 + n * 2 + 16) * 4); if (!lo) goto out;
    hi = lo + sh; r0 = (DWORD *)(hi + sh); r1 = r0 + sw; row = r1 + sw; ex = (BYTE *)(row + n + 4);
    /* what has changed, row by row (hi 0: nothing) */
    for (y = 0; y < sh; y++) {
        const BYTE *q = im->bits + (s.top + y) * im->pitch + s.left * by; BYTE *v = S.prev + y * sw * by; int a = 0, e = sw * by;
        if (S.prevok) { if (part && (s.top + y < part->top || s.top + y >= part->bottom)) continue; if (!differs(q, v, e, &a, &e)) continue; }
        memcpy(v + a, q + a, e - a); lo[y] = a / by; hi[y] = (e + by - 1) / by;
    }
    mx = dw % sw == 0 && dh % sh == 0 ? dw / sw : 0; my = mx ? dh / sh : 0;                     /* 0: not by whole numbers */
    if (!mx) { du = (DWORD)(((double)sw * 65536.0) / dw); dv = (DWORD)(((double)sh * 65536.0) / dh); }
    for (y = y0; y < y1; y++) {
        BYTE *o = S.buf + (y - y0) * S.rowb; const DWORD *z; int a, e, sy, j = 0; DWORD fy = 0;
        if (mx) {
            sy = (y - d.top) / my; if (!hi[sy]) continue;
            a = lo[sy] * mx + d.left - x0; e = hi[sy] * mx + d.left - x0; a = RX_MAX(a, 0) & ~7; e = RX_MIN((e + 7) & ~7, n);        /* whole bytes, and the same place in the 4x4 patterns */
            if (a >= e) continue;
        } else {
            int v = (int)(dv * (DWORD)(y - d.top)) + (int)(dv >> 1) - 32768; if (v < 0) v = 0;
            sy = v >> 16; if (sy > sh - 1) sy = sh - 1; j = RX_MIN(sy + 1, sh - 1); fy = (v >> 8) & 0xFF;
            if (!hi[sy] && !hi[j]) continue;
            a = 0; e = n;
        }
        if (a < cx0) cx0 = a; if (e > cx1) cx1 = e; if (y < cy0) cy0 = y; cy1 = y + 1;
        {   const BYTE *q = im->bits + (s.top + sy) * im->pitch + s.left * by;
            if (mx == 1) {
                q += (x0 - d.left + a) * by;
                if (p8 && (S.bpp == 8 || (S.bpp == 4 && S.t4))) { put8(q, o + a * S.bpp / 8, e - a, y); continue; }
                if (by == 4 && !p8) z = (const DWORD *)q; else { rx_to32(im->fmt, q, row, e - a, im->pal); z = row; }
            } else if (mx) {
                if (p8 && (S.bpp == 8 || (S.bpp == 4 && S.t4))) {
                    if (sy != have) { for (x = 0; x < n; x++) ex[x] = q[(x + x0 - d.left) / mx]; have = sy; }
                    put8(ex + a, o + a * S.bpp / 8, e - a, y); continue;
                }
                if (sy != have) { rx_to32(im->fmt, q, r0, sw, im->pal); for (x = 0; x < n; x++) row[x] = r0[(x + x0 - d.left) / mx]; have = sy; }
                z = row + a;
            } else {
                if (hv0 != sy) { if (hv1 == sy) memcpy(r0, r1, sw * 4); else rx_to32(im->fmt, q, r0, sw, im->pal); hv0 = sy; }
                if (hv1 != j) { rx_to32(im->fmt, im->bits + (s.top + j) * im->pitch + s.left * by, r1, sw, im->pal); hv1 = j; }
                for (x = 0; x < n; x++) {
                    int u = (int)(du * (DWORD)(x + x0 - d.left)) + (int)(du >> 1) - 32768, i; DWORD fx, p, q2;
                    if (u < 0) u = 0;
                    i = u >> 16; fx = (u >> 8) & 0xFF; if (i > sw - 2) { i = sw - 1; fx = 0; }
                    p = r0[i]; q2 = r1[i];
                    if (fx) { p = l8(p, r0[i + 1], fx); q2 = l8(q2, r1[i + 1], fx); }
                    row[x] = l8(p, q2, fy);
                }
                z = row;
            }
        }
        put(z, o + (S.bytes ? a * S.bytes : a * S.bpp / 8), e - a, y);
    }
    now = GetTickCount();
    if (cx1 > cx0) SetBitmapBits(S.bm, (DWORD)S.rowb * (cy1 - y0), S.buf);
    if (!S.prevok || g_to || S.bpp == 8 || now - S.whole > 250 + 8 * S.cost) {
        BitBlt(dc, x0, y0, n, y1 - y0, S.mdc, 0, 0, SRCCOPY); GdiFlush(); S.whole = GetTickCount(); S.cost = S.whole - now;
        if ((flags & RXS_STRETCH) && w) {                      /* what the picture leaves of the window: black */
            if (y0 > cl.top) PatBlt(dc, 0, 0, cl.right, y0, BLACKNESS);
            if (y1 < cl.bottom) PatBlt(dc, 0, y1, cl.right, cl.bottom - y1, BLACKNESS);
            if (x0 > cl.left) PatBlt(dc, 0, y0, x0, y1 - y0, BLACKNESS);
            if (x1 < cl.right) PatBlt(dc, x1, y0, cl.right - x1, y1 - y0, BLACKNESS);
        }
    } else {
        if (cx1 > cx0) BitBlt(dc, x0 + cx0, cy0, cx1 - cx0, cy1 - cy0, S.mdc, cx0, cy0 - y0, SRCCOPY);
        if (!S.later && w) S.later = SetTimer(w, 0x5244, 250, (TIMERPROC)whole_later);
    }
    S.prevok = 1;
out:
    rx_free(lo);
    if (op) SelectPalette(dc, op, TRUE);
    if (!g_to) ReleaseDC(w, dc);
    GdiFlush();
    unlock();
}
void rx_show_dc(HDC to, const RXIMG *im, const RECT *src, const RECT *dst) { lock(); g_to = to; rx_show_part(NULL, im, src, dst, 0, NULL); g_to = NULL; unlock(); }          /* (a bitmap of the screen's kind) */
void rx_show(HWND w, const RXIMG *im, const RECT *src, const RECT *dst, DWORD flags) { rx_show_part(w, im, src, dst, flags, NULL); }

/* ---- the window of a full-screen program -------------------------------- */
/* The picture of a full-screen mode that is not the screen's own: which mode,
 * and where on the screen it lies.  REXSHIM asks (batch 401): the program must
 * see the mouse where the picture has it. */
static struct { HWND w; int mw, mh; RECT r; } g_view;
void rx_view(HWND w, int mw, int mh, const RECT *r) { g_view.w = NULL; g_view.mw = mw; g_view.mh = mh; if (r) g_view.r = *r; else GetClientRect(w, &g_view.r); g_view.w = w; }
void rx_view_point(int *x, int *y)                               /* a point of the mode as one of the screen */
{
    if (!g_view.w) return;
    *x = g_view.r.left + MulDiv(*x, g_view.r.right - g_view.r.left, RX_MAX(g_view.mw, 1)); *y = g_view.r.top + MulDiv(*y, g_view.r.bottom - g_view.r.top, RX_MAX(g_view.mh, 1));
}
BOOL WINAPI rxe_RexDxView(HWND *w, DWORD *mode, RECT *r)
{
    if (!g_view.w) return FALSE;
    *w = g_view.w; *mode = (DWORD)g_view.mw | (DWORD)g_view.mh << 16; *r = g_view.r;
    return TRUE;
}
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
        if (g_view.w == w) g_view.w = NULL;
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
