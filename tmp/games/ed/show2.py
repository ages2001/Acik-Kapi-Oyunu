p='/home/claude/wt/games/src/dx/dxscreen.c'
s=open(p).read()
a=s.index('/* the whole picture once more, some time after frames'); b=s.index('void rx_cover(HWND w, int on)')
# keep what stands between the end of rx_show and rx_cover (comment, g_cov)
end=s.index('    unlock();\n}\n', s.index('void rx_show(HWND w'))+len('    unlock();\n}\n')
keep=s[end:b]
new='''/* the whole picture once more, some time after frames of which only a part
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
#define L8(a, b, f) ((((a) & 0xFF00FFUL) + ((((b) & 0xFF00FFUL) - ((a) & 0xFF00FFUL)) * (f) >> 8) & 0xFF00FFUL) | (((((a) >> 8) & 0xFF00FFUL) + ((((b) >> 8) & 0xFF00FFUL) - (((a) >> 8) & 0xFF00FFUL)) * (f) >> 8) & 0xFF00FFUL) << 8)
/* The picture im (its part src) into window w (dst, or all of it).  Only the
 * pixels that differ from the last picture are converted, and only that part
 * is copied to the screen - all of it four times a second, by a timer when no
 * more frames come (the window may have been covered).  part: nothing outside
 * of these pixels has changed; NULL: look everywhere.
 * Scaled by whole numbers the picture stays sharp, otherwise it is filtered. */
void rx_show_part(HWND w, const RXIMG *im, const RECT *src, const RECT *dst, DWORD flags, const RECT *part)
{
    RECT s, d, cl; HDC dc; HPALETTE op = NULL; struct RXKEY k; const RXFMT *f = rx_fmt(im->fmt);
    int x, y, dw, dh, sw, sh, n, by, mx, my, p8, x0, x1, y0, y1, cx0 = 0x7FFFFFFF, cx1 = 0, cy0 = 0x7FFFFFFF, cy1 = 0, have = -1, hv0 = -1, hv1 = -1; DWORD now, du = 0, dv = 0;
    int *lo = NULL, *hi; DWORD *r0, *r1, *row; BYTE *ex;
    if (!f || (im->fmt == RXF_P8 && !im->pal)) return;
    lock();
    dc = GetDC(w); if (!dc) { unlock(); return; }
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
                    if (fx) { p = L8(p, r0[i + 1], fx); q2 = L8(q2, r1[i + 1], fx); }
                    row[x] = L8(p, q2, fy);
                }
                z = row;
            }
        }
        put(z, o + (S.bytes ? a * S.bytes : a * S.bpp / 8), e - a, y);
    }
    now = GetTickCount();
    if (cx1 > cx0) SetBitmapBits(S.bm, (DWORD)S.rowb * (cy1 - y0), S.buf);
    if (!S.prevok || S.bpp == 8 || now - S.whole > 250) {
        BitBlt(dc, x0, y0, n, y1 - y0, S.mdc, 0, 0, SRCCOPY); S.whole = now;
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
    ReleaseDC(w, dc); GdiFlush();
    unlock();
}
void rx_show(HWND w, const RXIMG *im, const RECT *src, const RECT *dst, DWORD flags) { rx_show_part(w, im, src, dst, flags, NULL); }
'''
s=s[:a]+new+keep+s[b:]
def rep(x,y,n=1):
    global s
    assert s.count(x)==n,(s.count(x),x[:70]); s=s.replace(x,y)
rep('''static struct {
    int ok, bpp;''','''struct RXKEY { HWND w; DWORD fmt; int sw, sh, x0, y0; RECT d; };      /* which picture, where */
static struct {
    int ok, bpp;''')
rep('''    DWORD *prev; int prevok; HWND prevw; DWORD whole;         /* the picture that buf holds; when all of it was last put on the screen */
    int px, py; UINT_PTR later;                  /* where; a timer for the rest is running */
} S;''','''    BYTE *t4; DWORD lpal[256];                   /* [16][256]: 4 bpp, a palette's colours at the 16 places; that palette */
    struct RXKEY k; BYTE *prev; int prevok; DWORD whole;      /* the picture that buf holds; when all of it was last put on the screen */
    UINT_PTR later;                              /* a timer for the rest is running */
} S;''')
open(p,'w').write(s)
h='/home/claude/wt/games/src/dx/rexdx.h'
t=open(h).read()
x='''void rx_show(HWND w, const RXIMG *im, const RECT *src, const RECT *dst, DWORD flags);
'''
assert t.count(x)==1
t=t.replace(x,x+'''void rx_show_part(HWND w, const RXIMG *im, const RECT *src, const RECT *dst, DWORD flags, const RECT *part);     /* part: only there something changed */
''')
open(h,'w').write(t)
