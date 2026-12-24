p='shimapi17.c'; s=open(p,encoding='latin-1').read()
def rep(a,b,n=1):
    global s
    c=s.count(a)
    if c!=n: raise SystemExit('count %d (want %d) for: %s'%(c,n,a[:110]))
    s=s.replace(a,b)
rep("""    int pstate, pdx, pdy;       /* 1 = its coordinates are the bitmap's plus pdx, pdy; 2 = clipped to pclip at most */
    RECT pclip;
""","""    int pstate, pdx, pdy;       /* 1 = its coordinates are the bitmap's plus pdx, pdy; 2 = clipped to pclip at most; 3 = to the nrg rectangles of rg */
    RECT pclip;
    RGNDATA *rg; int nrg;
""")
rep("""/* The clip box of a DC whose clip region is no more than a rectangle; 0 = it
 * is more.  Windows NT 3.1's GetClipBox calls every region complex: there the
 * region itself is asked. */
static int clip17(HDC dc, RECT *c)
{
    static HRGN rg; struct { RGNDATAHEADER h; RECT r[2]; } b; int t = GetClipBox(dc, c);
    if (t == NULLREGION) { SetRectEmpty(c); return 1; }
    if (t != COMPLEXREGION) return t == SIMPLEREGION;
    if (!rg && (rg = CreateRectRgn(0, 0, 0, 0)) == NULL) return 0;
    if (GetMetaRgn(dc, rg) > 0) return 0;
    t = GetClipRgn(dc, rg);
    if (!t) return 1;                                   /* the program set none: the whole bitmap */
    b.h.nCount = 9;
    return t > 0 && GetRegionData(rg, sizeof b, (RGNDATA *)&b) > 0 && b.h.nCount <= 1;
}
""","""/* The clip box of a DC whose clip region is no more than a rectangle: 1.  It
 * is more: 2, and g_crg is that region; 0: it cannot be said.  Windows NT
 * 3.1's GetClipBox calls every region complex: there the region itself is
 * asked. */
static HRGN g_crg;
static int clip17(HDC dc, RECT *c)
{
    struct { RGNDATAHEADER h; RECT r[2]; } b; int t = GetClipBox(dc, c);
    if (t == NULLREGION) { SetRectEmpty(c); return 1; }
    if (t != COMPLEXREGION && t != SIMPLEREGION) return 0;
    if (t == SIMPLEREGION) return 1;
    if (!g_crg && (g_crg = CreateRectRgn(0, 0, 0, 0)) == NULL) return 0;
    if (GetMetaRgn(dc, g_crg) > 0) return 0;
    t = GetClipRgn(dc, g_crg);
    if (!t) return 1;                                   /* the program set none: the whole bitmap */
    if (t < 0) return 0;
    b.h.nCount = 9;
    return GetRegionData(g_crg, sizeof b, (RGNDATA *)&b) > 0 && b.h.nCount <= 1 ? 1 : 2;
}
/* the rectangles of g_crg, from the bitmap's coordinates to the DC's */
static int region17(RX17_DIB *d)
{
    DWORD n = GetRegionData(g_crg, 0, NULL), i; RECT *r;
    if (!n || (d->rg = (RGNDATA *)HeapAlloc(GetProcessHeap(), 0, n)) == NULL) return 0;
    if (!GetRegionData(g_crg, n, d->rg)) { HeapFree(GetProcessHeap(), 0, d->rg); d->rg = NULL; return 0; }
    d->nrg = (int)d->rg->rdh.nCount; r = (RECT *)d->rg->Buffer;
    for (i = 0; i < d->rg->rdh.nCount; i++) OffsetRect(&r[i], -d->pdx, -d->pdy);
    return 1;
}
""")
rep(""" * (pdx, pdy), and its clip region no more than a rectangle (*c, in the DC's
 * coordinates; NULL = the DC is only read, clipping does not count).  The
 * caller holds the lock. */
""",""" * (pdx, pdy), and its clip region no more than a rectangle (*c, in the DC's
 * coordinates; NULL = the DC is only read, clipping does not count) - or,
 * for a caller that says RGN17, any: it goes through NCLIP17 / CLIP17.  The
 * caller holds the lock. */
#define RGN17 0x100
#define NCLIP17(d) ((d)->pstate == 3 ? (d)->nrg : 1)
#define CLIP17(d, i) ((d)->pstate == 3 ? (const RECT *)(d)->rg->Buffer + (i) : &(d)->pclip)
""")
rep("""    RX17_DIB *d = by_dc(dc);
    if (!d || d->bpp < least || !d->bits""","""    RX17_DIB *d = by_dc(dc);
    if (!d || d->bpp < (least & 255) || !d->bits""")
rep("""        d->pdc = dc; d->pgen = g_dcgen; d->pstate = 0;
""","""        d->pdc = dc; d->pgen = g_dcgen; d->pstate = 0;
        if (d->rg) { HeapFree(GetProcessHeap(), 0, d->rg); d->rg = NULL; }
""")
rep("""            d->pdx = (int)(v.x - w.x); d->pdy = (int)(v.y - w.y); d->pstate = 1;
            if (clip17(dc, &d->pclip)) {
                RECT b; SetRect(&b, -d->pdx, -d->pdy, d->w - d->pdx, d->h - d->pdy);
                if (!IntersectRect(&d->pclip, &d->pclip, &b)) SetRectEmpty(&d->pclip);
                d->pstate = 2;
            }
""","""            int t = clip17(dc, &d->pclip);
            d->pdx = (int)(v.x - w.x); d->pdy = (int)(v.y - w.y); d->pstate = 1;
            if (t == 2) { if (region17(d)) d->pstate = 3; }
            else if (t) {
                RECT b; SetRect(&b, -d->pdx, -d->pdy, d->w - d->pdx, d->h - d->pdy);
                if (!IntersectRect(&d->pclip, &d->pclip, &b)) SetRectEmpty(&d->pclip);
                d->pstate = 2;
            }
""")
rep("""    if (d->pstate < (c ? 2 : 1)) return NULL;
    if (c) *c = d->pclip;
""","""    if (d->pstate < (c ? 2 : 1) || (c && d->pstate == 3 && !(least & RGN17))) return NULL;
    if (c) *c = d->pclip;                              /* (of a region: its box) */
""")
# cut17 must also respect the bitmap itself: a region may reach over its edges
rep("""/* cut (x, y, w, h) and with it the source's corner to c: 0 = nothing left */
static int cut17(""","""/* clip rectangle i of d, no larger than the bitmap */
static RECT edge17(const RX17_DIB *d, int i)
{
    RECT c = *CLIP17(d, i);
    if (c.left < -d->pdx) c.left = -d->pdx;
    if (c.top < -d->pdy) c.top = -d->pdy;
    if (c.right > d->w - d->pdx) c.right = d->w - d->pdx;
    if (c.bottom > d->h - d->pdy) c.bottom = d->h - d->pdy;
    return c;
}
/* cut (x, y, w, h) and with it the source's corner to c: 0 = nothing left */
static int cut17(""")
# free
rep("""    if (d->few) VirtualFree(d->few, 0, MEM_RELEASE);
""","""    if (d->few) VirtualFree(d->few, 0, MEM_RELEASE);
    if (d->rg) HeapFree(GetProcessHeap(), 0, d->rg);
""")
# store17
rep("""    RX17_DIB *d; RECT c; int k, sx = 0, sy = 0, ok = 0;
    if (!g_n) return 0;
    lock17();
    if ((d = plain17(dc, &c)) != NULL) {
        ok = 1;
        if (cut17(&c, &x, &y, &w, &h, &sx, &sy)) for (k = 0; k < h; k++) {
            const DWORD *q = (const DWORD *)(top + (long)(sy + k) * step) + sx; BYTE *o = LN17(d, y + k); int i;
            if (d->bpp == 32) memcpy(AT17(d, x, y + k), q, (size_t)w * 4); else for (i = 0; i < w; i++) put32_17(o, d->bpp, x + d->pdx + i, q[i]);
        }
    }
""","""    RX17_DIB *d; RECT c; int k, n, ok = 0;
    if (!g_n) return 0;
    lock17();
    if ((d = plainx17(dc, &c, 4 | RGN17)) != NULL) {
        ok = 1;
        for (n = 0; n < NCLIP17(d); n++) {
            int X = x, Y = y, w1 = w, h1 = h, sx = 0, sy = 0;
            c = edge17(d, n);
            if (cut17(&c, &X, &Y, &w1, &h1, &sx, &sy)) for (k = 0; k < h1; k++) {
                const DWORD *q = (const DWORD *)(top + (long)(sy + k) * step) + sx; BYTE *o = LN17(d, Y + k); int i;
                if (d->bpp == 32) memcpy(AT17(d, X, Y + k), q, (size_t)w1 * 4); else for (i = 0; i < w1; i++) put32_17(o, d->bpp, X + d->pdx + i, q[i]);
            }
        }
    }
""")
# fill17
rep("""    RX17_DIB *d; RECT r; int k, i, sx = 0, sy = 0, ok = 0;
    if (!g_n || w <= 0 || h <= 0) return 0;
    lock17();
    if ((d = plain17(dc, &r)) != NULL && d->bpp <= 8) {
""","""    RX17_DIB *d; RECT r; int k, i, ok = 0, z, x0 = x, y0 = y, w0 = w, h0 = h;
    if (!g_n || w <= 0 || h <= 0) return 0;
    lock17();
    if ((d = plainx17(dc, &r, 4 | RGN17)) != NULL && d->bpp <= 8) {
""")
rep("""            ok = 1;
            if (cut17(&r, &x, &y, &w, &h, &sx, &sy)) for (k = 0; k < h; k++) {
                BYTE *o = LN17(d, y + k); int a = x + d->pdx, e = a + w;
""","""            ok = 1;
            for (z = 0; z < NCLIP17(d); z++) if (r = edge17(d, z), x = x0, y = y0, w = w0, h = h0, sect17(&r, &x, &y, &w, &h)) for (k = 0; k < h; k++) {
                BYTE *o = LN17(d, y + k); int a = x + d->pdx, e = a + w;
""")
rep("""        ok = 1; if (c == 0xFF000000UL) c = 0;
        if (cut17(&r, &x, &y, &w, &h, &sx, &sy)) for (k = 0; k < h; k++) {
""","""        ok = 1; if (c == 0xFF000000UL) c = 0;
        for (z = 0; z < NCLIP17(d); z++) if (r = edge17(d, z), x = x0, y = y0, w = w0, h = h0, sect17(&r, &x, &y, &w, &h)) for (k = 0; k < h; k++) {
""")
rep("""/* for AlphaBlend (shimapi12.c): the pixels of a 32-bit section drawn on in place */
""","""static int sect17(const RECT *c, int *x, int *y, int *w, int *h) { int a = 0, b = 0; return cut17(c, x, y, w, h, &a, &b); }
/* for AlphaBlend (shimapi12.c): the pixels of a 32-bit section drawn on in place */
""")
# blit17
rep("""    RX17_DIB *d, *s; RECT c; int k, i, ok = 0;
    if (!g_n || w <= 0 || h <= 0 || (rop != SRCCOPY && rop != SRCAND && rop != SRCPAINT && rop != SRCINVERT)) return 0;
    lock17();
    if ((s = by_dc(src)) != NULL && (d = by_dc(dc)) != NULL && (sametab17(d, s) || (rop == SRCCOPY && line17(s->w))) && plain17(src, NULL) && plain17(dc, &c)) {
        int same = sametab17(d, s);
        ok = 1;
        /* the source's edges, then the target's */
        i = -s->pdx - sx; if (i > 0) { x += i; w -= i; sx += i; }
        i = -s->pdy - sy; if (i > 0) { y += i; h -= i; sy += i; }
        if (sx + w > s->w - s->pdx) w = s->w - s->pdx - sx;
        if (sy + h > s->h - s->pdy) h = s->h - s->pdy - sy;
        if (w > 0 && h > 0 && cut17(&c, &x, &y, &w, &h, &sx, &sy)) {
""","""    RX17_DIB *d, *s; RECT c; int k, i, ok = 0, z, x0, y0, w0, h0, u0, v0;
    if (!g_n || w <= 0 || h <= 0 || (rop != SRCCOPY && rop != SRCAND && rop != SRCPAINT && rop != SRCINVERT)) return 0;
    lock17();
    if ((s = by_dc(src)) != NULL && (d = by_dc(dc)) != NULL && (sametab17(d, s) || (rop == SRCCOPY && line17(s->w))) && plain17(src, NULL) &&
        plainx17(dc, &c, d == s ? 4 : 4 | RGN17)) {              /* (within itself the parts of a region would have an order) */
        int same = sametab17(d, s);
        ok = 1;
        /* the source's edges, then the target's */
        i = -s->pdx - sx; if (i > 0) { x += i; w -= i; sx += i; }
        i = -s->pdy - sy; if (i > 0) { y += i; h -= i; sy += i; }
        if (sx + w > s->w - s->pdx) w = s->w - s->pdx - sx;
        if (sy + h > s->h - s->pdy) h = s->h - s->pdy - sy;
        x0 = x; y0 = y; w0 = w; h0 = h; u0 = sx; v0 = sy;
        if (w > 0 && h > 0) for (z = 0; z < NCLIP17(d); z++) if (c = edge17(d, z), x = x0, y = y0, w = w0, h = h0, sx = u0, sy = v0, cut17(&c, &x, &y, &w, &h, &sx, &sy)) {
""")
# copy17 goes: it copied without looking at the clip region
i=s.index("static void copy17(HDC dc"); j=s.index("REXAPI BOOL WINAPI rex_BitBlt(HDC dc")
s=s[:i]+s[j:]
rep("""    if (r && rop == SRCCOPY && d && src) copy17(dc, x, y, w, h, src, sx, sy);
    return r;
""","""    return r;
""")
open(p,'w',encoding='latin-1').write(s)
