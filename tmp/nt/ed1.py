def sub(p, pairs):
    s=open(p,encoding='latin-1',newline='').read()
    for a,b,n in pairs:
        assert s.count(a)==n, (p, s.count(a), a[:90])
        s=s.replace(a,b)
    open(p,'w',encoding='latin-1',newline='').write(s)
sub('src/shim/shimapi17.c', [
('#include "rexlegacy.h"\n#include "rexmem.h"','#include "rexlegacy.h"\n#include "rexdibh.h"\n#include "rexmem.h"',1),
("""typedef struct { BITMAPINFO bi; void *tmp; int bad; } BF17;
static const BITMAPINFO *plain_bf17(const BITMAPINFO *bi, const void **bits, UINT lines, BF17 *b)
{
    MASK17 k; int t; DWORD w, st, y;
    b->tmp = NULL; b->bad = 0;
    if (!bi || !*bits || host_cds17() || (t = mask17(bi, &k)) == 0) return NULL;
""","""typedef struct { BITMAPINFO bi; RGBQUAD more[255]; void *tmp; int bad; } BF17;       /* (more: the rest of a colour table) */
/* A header longer than BITMAPINFOHEADER as that one, with its masks or its
 * colours behind it, for a GDI that does not know longer ones (rexdibh.h).
 * NULL: it may stay as it is. */
static const BITMAPINFO *short17(const BITMAPINFO *bi, UINT use, BF17 *b)
{
    const BITMAPINFOHEADER *h = &bi->bmiHeader; DWORD n;
    if (h->biSize <= sizeof *h || h->biSize > 0x1000 || (host_cds17() && !rexl_short_headers())) return NULL;
    memcpy(&b->bi.bmiHeader, h, sizeof *h); b->bi.bmiHeader.biSize = sizeof *h;
    if (h->biCompression == BI_BITFIELDS) memcpy(b->bi.bmiColors, (const BYTE *)bi + sizeof *h, 12);
    else if (h->biBitCount && h->biBitCount <= 8) {
        n = 1UL << h->biBitCount;
        if (h->biClrUsed && h->biClrUsed < n) n = h->biClrUsed;
        memcpy(b->bi.bmiColors, (const BYTE *)bi + h->biSize, n * (use == DIB_PAL_COLORS ? sizeof(WORD) : sizeof(RGBQUAD)));
    }
    return &b->bi;
}
static const BITMAPINFO *plain_bf17(const BITMAPINFO *bi, const void **bits, UINT lines, UINT use, BF17 *b)
{
    MASK17 k; int t; DWORD w, st, y;
    b->tmp = NULL; b->bad = 0;
    if (!bi || !*bits) return NULL;
    if (host_cds17() || (t = mask17(bi, &k)) == 0) return short17(bi, use, b);
""",1),
("""    if (n) return n(dc, bi, use, bits, sec, off);
    if (bits) *bits = NULL;
""","""    if (n) { BF17 b; const BITMAPINFO *q = bi ? short17(bi, use, &b) : NULL; return n(dc, q ? q : bi, use, bits, sec, off); }
    if (bits) *bits = NULL;
""",1),
("""    RX17_DIB *d = NULL; int r, H, td = 0, sel = 0;
    real17();
    if (bi && bi->bmiHeader.biSize >= sizeof(BITMAPINFOHEADER) && !host_cds17()) {
""","""    RX17_DIB *d = NULL; int r, H, td = 0, sel = 0; BF17 b;
    real17();
    if (bi && r_GetDIBits && host_cds17() && short17(bi, use, &b)) {
        /* the caller's header keeps its length, and what GDI writes behind
         * the short one goes to its place: behind the long one, the masks in it */
        DWORD sz = bi->bmiHeader.biSize; WORD bpp = bi->bmiHeader.biBitCount;
        r = r_GetDIBits(dc, bm, s, n, bits, &b.bi, use);
        memcpy(&bi->bmiHeader.biWidth, &b.bi.bmiHeader.biWidth, sizeof(BITMAPINFOHEADER) - sizeof(DWORD));
        if (b.bi.bmiHeader.biCompression == BI_BITFIELDS) memcpy((BYTE *)bi + sizeof(BITMAPINFOHEADER), b.bi.bmiColors, 12);
        else if (r && bpp && bpp <= 8) memcpy((BYTE *)bi + sz, b.bi.bmiColors, (1UL << bpp) * (use == DIB_PAL_COLORS ? sizeof(WORD) : sizeof(RGBQUAD)));
        return r;
    }
    if (bi && bi->bmiHeader.biSize >= sizeof(BITMAPINFOHEADER) && !host_cds17()) {
""",1),
("    if ((q = plain_bf17(bi, &bits, n, &b)) != NULL) {\n        r = rex_SetDIBits","    if ((q = plain_bf17(bi, &bits, n, use, &b)) != NULL) {\n        r = rex_SetDIBits",1),
("        if ((q = plain_bf17(bi, &bits, n, &b)) != NULL) {\n            BITMAPINFOHEADER o;\n            if (h && h->biSize >= sizeof *h && h->biCompression == BI_BITFIELDS) {","        if ((q = plain_bf17(bi, &bits, n, use, &b)) != NULL) {\n            BITMAPINFOHEADER o;\n            if (h && h->biSize >= sizeof *h && (h->biSize > sizeof *h || h->biCompression == BI_BITFIELDS)) {",1),
(": bi ? bi->bmiHeader.biHeight : 0), &b)) != NULL) {",": bi ? bi->bmiHeader.biHeight : 0), use, &b)) != NULL) {",1),
("    if ((q = plain_bf17(bi, &bits, lines, &b)) != NULL) {","    if ((q = plain_bf17(bi, &bits, lines, use, &b)) != NULL) {",1),
("""    return r(dc, h, init, bits, bi, use);
}
""","""    if (h && h->biSize > sizeof *h && h->biSize <= 0x1000 && host_cds17() && rexl_short_headers()) {
        BITMAPINFOHEADER o; memcpy(&o, h, sizeof o); o.biSize = sizeof o; if (o.biCompression == BI_BITFIELDS) o.biCompression = BI_RGB;
        return r(dc, &o, init, bits, bi, use);
    }
    return r(dc, h, init, bits, bi, use);
}
""",1),
("""REXAPI HBITMAP WINAPI rex_CreateCompatibleBitmap(HDC dc, int w, int h)
{
    typedef HBITMAP (WINAPI *P)(HDC, int, int);
    static P r;
    const void *ra = ((void *const *)&dc)[-1];         /* the caller (stdcall: just below the first argument) */
    if (!r) r = (P)G17("CreateCompatibleBitmap");
""","""/* A bitmap like the DIB section in a memory DC.  Windows NT 4.0 SP1 makes it
 * from what GetObject says about the section, and that calls every one of 32
 * bits BI_BITFIELDS, with masks of zero where it was made as BI_RGB: the call
 * answers NULL without an error (measured; 24, 16, 8, 4 and 1 bits work).
 * Programs copy 32-bit sections that way before they blend them: SumatraPDF's
 * pictures and those of the common controls were not there. */
HBITMAP rexsh_compat_bitmap(HDC dc, int w, int h)
{
    typedef HBITMAP (WINAPI *P)(HDC, int, int); static P r;
    typedef HBITMAP (WINAPI *P_CDS)(HDC, const BITMAPINFO *, UINT, void **, HANDLE, DWORD); P_CDS cds;
    HBITMAP b; DIBSECTION ds; BITMAPINFO bi; void *bits = NULL; HGDIOBJ s;
    if (!r) r = (P)G17("CreateCompatibleBitmap");
    b = r ? r(dc, w, h) : NULL;
    if (b || w <= 0 || h <= 0 || GetObjectType(dc) != OBJ_MEMDC || (cds = (P_CDS)host_cds17()) == NULL) return b;
    s = GetCurrentObject(dc, OBJ_BITMAP); memset(&ds, 0, sizeof ds);
    if (!s || GetObjectA(s, sizeof ds, &ds) != sizeof ds || ds.dsBmih.biBitCount != 32) return NULL;
    memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = h; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    return cds(dc, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
}
REXAPI HBITMAP WINAPI rex_CreateCompatibleBitmap(HDC dc, int w, int h)
{
    const void *ra = ((void *const *)&dc)[-1];         /* the caller (stdcall: just below the first argument) */
""",1),
("""        HBITMAP b = rexsh_ros_bitmap(w, h);
        if (b) return b;
    }
    return r ? r(dc, w, h) : NULL;
}
""","""        HBITMAP b = rexsh_ros_bitmap(w, h);
        if (b) return b;
    }
    return rexsh_compat_bitmap(dc, w, h);
}
/* (rexh_dibhdr) */
int rexsh_dibhdr_override(const char *name)
{
    static const char *const f[] = { "CreateDIBSection", "CreateDIBitmap", "SetDIBits", "GetDIBits", "SetDIBitsToDevice", "StretchDIBits", "CreateCompatibleBitmap" };
    int i;
    for (i = 0; i < (int)(sizeof f / sizeof f[0]); i++) if (!rexl_ncmp(name, f[i])) return rexl_short_headers();
    return 0;
}
""",1),
])
sub('src/shim/shimapi12.c', [
("""int rexsh_dib_emul(void);                                /* DIB sections are""","""HBITMAP rexsh_compat_bitmap(HDC dc, int w, int h);        /* CreateCompatibleBitmap, also like a section of 32 bits (NT 4.0) */
int rexsh_dib_emul(void);                                /* DIB sections are""",1),
("    *mbm = CreateCompatibleBitmap(dc, w, h);","    *mbm = rexsh_compat_bitmap(dc, w, h);",1),
("    *mbm = CreateCompatibleBitmap(src, w, h);","    *mbm = rexsh_compat_bitmap(src, w, h);",1),
("(b2 = CreateCompatibleBitmap(dc, w, h)) != NULL) put12","(b2 = rexsh_compat_bitmap(dc, w, h)) != NULL) put12",1),
("m1 = CreateCompatibleDC(d); b1 = CreateCompatibleBitmap(d, w, h);","m1 = CreateCompatibleDC(d); b1 = rexsh_compat_bitmap(d, w, h);",1),
("m1 = CreateCompatibleDC(dc); b1 = CreateCompatibleBitmap(dc, ax, ay);","m1 = CreateCompatibleDC(dc); b1 = rexsh_compat_bitmap(dc, ax, ay);",1),
("t = CreateCompatibleDC(dc); tb = CreateCompatibleBitmap(dc, cx, cy);","t = CreateCompatibleDC(dc); tb = rexsh_compat_bitmap(dc, cx, cy);",1),
("""/* the source's alpha needs its real 32-bpp bits: only a DIB section has them */
static int src_alpha12(HDC src, int sx, int sy, int sw, int sh, int w, int h, DWORD *out)
{
    HBITMAP b = (HBITMAP)GetCurrentObject(src, OBJ_BITMAP);
    BITMAP bm; BITMAPINFO bi; DWORD *all; int x, y, H;
    if (!b || !GetObjectA(b, sizeof bm, &bm) || bm.bmBitsPixel != 32) return 0;
    H = bm.bmHeight;
    memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER); bi.bmiHeader.biWidth = bm.bmWidth;
    bi.bmiHeader.biHeight = -H; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    all = (DWORD *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)bm.bmWidth * H * 4);
    if (!all) return 0;
    if (!GetDIBits(src, b, 0, (UINT)H, all, &bi, DIB_RGB_COLORS)) { free12(all); return 0; }
    rexsh_dib_lp(src, &sx, &sy, &sw, &sh);
    for (y = 0; y < h; y++) for (x = 0; x < w; x++) {
        int ix = sx + x * sw / w, iy = sy + y * sh / h;
        out[y * w + x] = (ix >= 0 && iy >= 0 && ix < bm.bmWidth && iy < H) ? all[iy * bm.bmWidth + ix] : 0;
    }
    free12(all);
    return 1;
}""","""/* the source's alpha needs its real 32-bpp bits: only a DIB section has them
 * (GetDIBits of Windows NT 4.0 gives them, the bitmap selected or not).  Only
 * the rows that are asked for are read. */
static int src_alpha12(HDC src, int sx, int sy, int sw, int sh, int w, int h, DWORD *out)
{
    HBITMAP b = (HBITMAP)GetCurrentObject(src, OBJ_BITMAP);
    BITMAP bm; BITMAPINFO bi; DWORD *all; int x, y, H, t, e;
    if (!b || !GetObjectA(b, sizeof bm, &bm) || bm.bmBitsPixel != 32) return 0;
    H = bm.bmHeight;
    rexsh_dib_lp(src, &sx, &sy, &sw, &sh);
    t = sy < 0 ? 0 : sy; e = sy + sh > H ? H : sy + sh;
    if (sw <= 0 || t >= e) return 0;
    memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER); bi.bmiHeader.biWidth = bm.bmWidth;
    bi.bmiHeader.biHeight = H; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    all = (DWORD *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)bm.bmWidth * (e - t) * 4);
    if (!all) return 0;
    if (!GetDIBits(src, b, (UINT)(H - e), (UINT)(e - t), all, &bi, DIB_RGB_COLORS)) { free12(all); return 0; }     /* the bottom row first */
    for (y = 0; y < h; y++) for (x = 0; x < w; x++) {
        int ix = sx + x * sw / w, iy = sy + y * sh / h;
        out[y * w + x] = (ix >= 0 && iy >= t && ix < bm.bmWidth && iy < e) ? all[(e - 1 - iy) * bm.bmWidth + ix] : 0;
    }
    free12(all);
    return 1;
}""",1),
("""    if (!x) {
        free12(sp); sp = grab_scaled12(s, sx, sy, sw, sh, dw, dh, &m2, &b2, &i2);
        if (sp && (fmt & 1)) src_alpha12(s, sx, sy, sw, sh, dw, dh, sp);   /* AC_SRC_ALPHA: keep alpha */
""","""    if (!x && !src_alpha12(s, sx, sy, sw, sh, dw, dh, sp)) {               /* (32 bits: the pixels themselves, with their alpha) */
        free12(sp); sp = grab_scaled12(s, sx, sy, sw, sh, dw, dh, &m2, &b2, &i2);
""",1),
])
sub('src/shim/shimapi150.c', [("CreateCompatibleBitmap(d->hDC, w0, h0)","rexsh_compat_bitmap(d->hDC, w0, h0)",1)])
sub('src/shim/shimapi154.c', [("CreateCompatibleBitmap(d->hDC, cx, cy)","rexsh_compat_bitmap(d->hDC, cx, cy)",1)])
sub('src/shim/shimapi41.c', [
("""        if (!r && prevista41() && (t == IMAGE_ICON || t == IMAGE_CURSOR || (GetVersion() & 0x80000000UL)) && (hi || (fl & 0x10))) r = load41(hi, n, t, cx, cy, fl);
""","""        if (!r && prevista41() && (hi || (fl & 0x10))) { DWORD e = GetLastError(); r = load41(hi, n, t, cx, cy, fl); if (!r) SetLastError(e); }
""",1),
("""        if (r || !prevista41() || (t != IMAGE_ICON && t != IMAGE_CURSOR && !(GetVersion() & 0x80000000UL)) || (!hi && !(fl & 0x10))) return r;
""","""        if (r || !prevista41() || (!hi && !(fl & 0x10))) return r;
""",1),
("""        if (!r && hi && ((fl & 0x3021) || cx || cy)) {      /* what LoadBitmap does not know */
            HRSRC rs = FindResourceA(hi, nm, (LPCSTR)(ULONG_PTR)2); HGLOBAL g = rs ? LoadResource(hi, rs) : NULL; const BYTE *p = g ? (const BYTE *)LockResource(g) : NULL;
            if (p) r""","""        if (!r && hi) {                                     /* what LoadBitmap does not know: flags, a size, a long header */
            HRSRC rs = find41(hi, nm, 2); HGLOBAL g = rs ? LoadResource(hi, rs) : NULL; const BYTE *p = g ? (const BYTE *)LockResource(g) : NULL;
            if (p && ((fl & 0x3021) || cx || cy || *(const DWORD *)p > sizeof(BITMAPINFOHEADER))) r""",1),
("""REXAPI HBITMAP WINAPI rex_LoadBitmapA(HINSTANCE hi, LPCSTR nm)
{
    HBITMAP b = hi ? large41(hi, nm) : NULL;
    return b ? b : LoadBitmapA(hi, nm);
}
""","""/* Windows NT 4.0 answers NULL, without an error, for a bitmap resource with a
 * BITMAPV4HEADER or BITMAPV5HEADER (measured on SP1, LoadBitmap and
 * LoadImage: the common controls' standard toolbar pictures) */
static HBITMAP loadbm41(HINSTANCE hi, LPCSTR nm, HBITMAP b)
{
    DWORD e;
    if (b || !hi || nt3x41() || !prevista41()) return b;
    e = GetLastError(); b = (HBITMAP)load41(hi, nm, IMAGE_BITMAP, 0, 0, 0);
    if (!b) SetLastError(e);
    return b;
}
REXAPI HBITMAP WINAPI rex_LoadBitmapA(HINSTANCE hi, LPCSTR nm)
{
    HBITMAP b = hi ? large41(hi, nm) : NULL;
    return b ? b : loadbm41(hi, nm, LoadBitmapA(hi, nm));
}
""",1),
("""    f = (P)host41("USER32.DLL", "LoadBitmapW");
    if (f) return f(hi, nm);
""","""    f = (P)host41("USER32.DLL", "LoadBitmapW");
    if (f) { b = f(hi, nm); return b || ((ULONG_PTR)nm >> 16) ? b : loadbm41(hi, (LPCSTR)nm, b); }
""",1),
("""static HBITMAP large41(HINSTANCE hi, LPCSTR nm)
{
""","""int rexsh_dib_emul(void);                                /* shimapi17.c */
static HBITMAP large41(HINSTANCE hi, LPCSTR nm)
{
""",1),
("""    if (!h || SizeofResource(hi, rs) < sizeof *h || h->biSize < sizeof *h || h->biBitCount < 8""","""    if (!rexsh_dib_emul() || !h || SizeofResource(hi, rs) < sizeof *h || h->biSize < sizeof *h || h->biBitCount < 8""",1),
("""                        !rexl_ncmp(name, "DrawIcon") || !rexl_ncmp(name, "DrawIconEx") || !rexl_ncmp(name, "CopyImage") ||
""","""                        !rexl_ncmp(name, "DrawIcon") || !rexl_ncmp(name, "DrawIconEx") || !rexl_ncmp(name, "CopyImage") ||
                        (LOBYTE(LOWORD(GetVersion())) == 4 && !(GetVersion() & 0x80000000UL) && (!rexl_ncmp(name, "LoadBitmapA") || !rexl_ncmp(name, "LoadBitmapW"))) ||
""",1),
])
print('ok')
