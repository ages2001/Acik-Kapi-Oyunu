import re
R='/home/claude/wt/apps/'
p=R+'src/shim/shimapi17.c'; s=open(p).read()
# 1. default colour tables
old='''REXAPI int WINAPI rex_GetDIBits(HDC dc, HBITMAP bm, UINT s, UINT n, void *bits, BITMAPINFO *bi, UINT use)
{
    RX17_DIB *d = NULL; int r, H, td = 0, sel = 0;
    real17();
'''
new='''/* The colours of a DIB of 1, 4 or 8 bits when only the header is asked for:
 * those every later system answers with.  NT 3.1 fills in the two of the
 * bitmap and leaves the others black (CBTEST).  COMCTL32 makes image lists of
 * 4 and 8 bits with that table: every picture in them was black (PeaZip). */
static void stdtab17(RGBQUAD *c, int bpp)
{
    static const DWORD v[20] = { 0x000000, 0x800000, 0x008000, 0x808000, 0x000080, 0x800080, 0x008080, 0xC0C0C0, 0xC0DCC0, 0xA6CAF0,
                                 0xFFFBF0, 0xA0A0A4, 0x808080, 0xFF0000, 0x00FF00, 0xFFFF00, 0x0000FF, 0xFF00FF, 0x00FFFF, 0xFFFFFF };
    int i; DWORD *q = (DWORD *)c;
    if (bpp == 1) { q[0] = 0; q[1] = 0xFFFFFFUL; }
    else if (bpp == 4) for (i = 0; i < 16; i++) q[i] = i < 7 ? v[i] : i == 7 ? 0x808080UL : i == 8 ? 0xC0C0C0UL : v[i + 4];
    else for (i = 0; i < 256; i++) q[i] = i < 10 ? v[i] : i >= 246 ? v[i - 236] : (DWORD)(i & 7) << 21 | (DWORD)(i >> 3 & 7) << 13 | (DWORD)(i >> 6) << 6;
}
REXAPI int WINAPI rex_GetDIBits(HDC dc, HBITMAP bm, UINT s, UINT n, void *bits, BITMAPINFO *bi, UINT use)
{
    RX17_DIB *d = NULL; int r, H, td = 0, sel = 0;
    real17();
    if (!bits && bi && use == DIB_RGB_COLORS && bi->bmiHeader.biSize >= sizeof(BITMAPINFOHEADER) && !host_cds17() && bi->bmiHeader.biBitCount >= 1 && bi->bmiHeader.biBitCount <= 8) {
        int own; DWORD u = bi->bmiHeader.biClrUsed;
        lock17(); d = by_bm(bm); own = d && d->bpp == bi->bmiHeader.biBitCount; unlock17(); d = NULL;
        if (!own && (bi->bmiHeader.biBitCount == 1 || bi->bmiHeader.biBitCount == 4 || bi->bmiHeader.biBitCount == 8) && r_GetDIBits) {
            r = r_GetDIBits(dc, bm, s, n, NULL, bi, use);
            if (r) { stdtab17((RGBQUAD *)((BYTE *)bi + bi->bmiHeader.biSize), bi->bmiHeader.biBitCount); bi->bmiHeader.biClrUsed = u; }
            return r;
        }
    }
'''
assert s.count(old)==1; s=s.replace(old,new)
# 2. compatible with a DC that has a section in it
old='''REXAPI HBITMAP WINAPI rex_CreateCompatibleBitmap(HDC dc, int w, int h)
{
'''
new='''/* A memory DC with a DIB section in it: one of the same format, as every
 * later system makes it.  Lazarus copies a picture with its alpha channel that
 * way (CreateDIBitmap for the DC it is in); of the display's 16 colours it was
 * a black square (PeaZip on NT 3.1, CBTEST).  NULL: no such DC. */
static HBITMAP like17(HDC dc, int w, int h)
{
    struct { BITMAPINFOHEADER h; DWORD c[256]; } b; RX17_DIB *d; void *bits = NULL; int i, n;
    if (w <= 0 || h <= 0 || !g_n || host_cds17() || GetObjectType(dc) != OBJ_MEMDC) return NULL;
    memset(&b, 0, sizeof b);
    lock17();
    if ((d = by_dc(dc)) != NULL && d->bpp > 1) {             /* (a monochrome one: GDI's own is the same) */
        b.h.biSize = sizeof b.h; b.h.biWidth = w; b.h.biHeight = h; b.h.biPlanes = 1; b.h.biBitCount = (WORD)d->bpp; b.h.biCompression = BI_RGB;
        if (d->bpp <= 8) { n = (int)nct17(d); if (n > 256) n = 256; for (i = 0; i < n; i++) b.c[i] = *(const DWORD *)&ct17(d)[i]; }
        else if (d->mk && d->bi) { b.h.biCompression = BI_BITFIELDS; memcpy(b.c, masks17(d->bi), 12); }
    }
    unlock17();
    return b.h.biSize ? rex_CreateDIBSection(dc, (const BITMAPINFO *)&b, DIB_RGB_COLORS, &bits, NULL, 0) : NULL;
}
REXAPI HBITMAP WINAPI rex_CreateCompatibleBitmap(HDC dc, int w, int h)
{
'''
assert s.count(old)==1; s=s.replace(old,new)
old='''    return r ? r(dc, w, h) : NULL;
}

/* Should a program's import of `name` be bound to REXSHIM on this host even
'''
new='''    if (dc && w <= 8192 && h <= 8192) { HBITMAP b = like17(dc, w, h); if (b) return b; }
    return r ? r(dc, w, h) : NULL;
}

/* Should a program's import of `name` be bound to REXSHIM on this host even
'''
assert s.count(old)==1; s=s.replace(old,new)
# 3. CreateDIBitmap for such a DC
old='''    if (init == CBM_INIT && h && h->biSize >= sizeof *h && bits && bi && n >= PICMIN17 && h->biWidth >= PICMIN17 && !host_cds17() && dc && rexsh_few_dc(dc) &&
'''
new='''    if (h && h->biSize >= sizeof *h && dc && (!init || init == CBM_INIT) && h->biWidth > 0 && h->biHeight && (bm = like17(dc, (int)h->biWidth, (int)(h->biHeight < 0 ? -h->biHeight : h->biHeight))) != NULL) {
        if (init == CBM_INIT && bits && bi) rex_SetDIBits(dc, bm, 0, n ? n : (UINT)(h->biHeight < 0 ? -h->biHeight : h->biHeight), bits, bi, use);
        return bm;
    }
    if (init == CBM_INIT && h && h->biSize >= sizeof *h && bits && bi && n >= PICMIN17 && h->biWidth >= PICMIN17 && !host_cds17() && dc && rexsh_few_dc(dc) &&
'''
assert s.count(old)==1; s=s.replace(old,new)
i=s.index("/* a picture into a new bitmap compatible with dc:"); s=s[:i]+"static HBITMAP like17(HDC dc, int w, int h);\n"+s[i:]
# 4. plain colours
old='''    if (!r) r = (P)G17("CreateBrushIndirect");
    if (lb) pattern17(lb, NULL);
    return r ? r(lb) : NULL;
'''
new='''    if (!r) r = (P)G17("CreateBrushIndirect");
    if (lb) pattern17(lb, NULL);
    if (lb && lb->lbStyle == BS_SOLID) { LOGBRUSH l = *lb; l.lbColor = rexsh_plain_colour(l.lbColor); return r ? r(&l) : NULL; }        /* as CreateSolidBrush (shimapi158.c) */
    return r ? r(lb) : NULL;
'''
assert s.count(old)==1; s=s.replace(old,new)
i=s.index("REXAPI HBRUSH WINAPI rex_CreateBrushIndirect("); s=s[:i]+"COLORREF rexsh_plain_colour(COLORREF c);                                     /* shimapi158.c */\n"+s[i:]
open(p,'w').write(s)
p=R+'src/shim/shimapi81.c'; s=open(p).read()
old="n = brush ? (HGDIOBJ)CreateSolidBrush(e->bc) :"; assert s.count(old)==1; s=s.replace(old,"n = brush ? (HGDIOBJ)CreateSolidBrush(rexsh_plain_colour(e->bc)) :")
i=s.index("static HGDIOBJ dcsel81("); j=s.rfind("/*",0,i); s=s[:j]+"COLORREF rexsh_plain_colour(COLORREF c);                                     /* shimapi158.c */\n"+s[j:]
open(p,'w').write(s)
# 5. image lists of the display's depth
p=R+'src/shim/shimapi11.c'; s=open(p).read()
old=[l for l in s.split('\n') if l.startswith('REXAPI PVOID WINAPI rex_ImageList_Create(')][0]
new='''/* An image list "of the display's depth": Lazarus asks GetDeviceCaps and makes
 * lists of 4 bits on a display of 16 colours, then adds pictures with an alpha
 * channel; what is clear in them came out black (PeaZip).  A program with the
 * manifest for common controls 6 gets one of 32 bits there, as on the displays
 * it was made for: COMCTL32 blends the pictures with what is behind them.
 * (NT 3.5's own COMCTL32 has no image lists: NULL without RXCOMCTL.) */
int rexsh_cc6(void);                                             /* shimapi74.c */
REXAPI PVOID WINAPI rex_ImageList_Create(int cx, int cy, UINT f, int n, int g)
{
    typedef PVOID (WINAPI *P)(int, int, UINT, int, int); P r = NULL; HMODULE m = GetModuleHandleA("RXCOMCTL.DLL"); UINT d = f & 0xFE; static int bits;
    if (m) r = (P)GetProcAddress(m, "ImageList_Create");
    if (!r) r = (P)host11("COMCTL32.DLL", "ImageList_Create");
    if (!bits) { HDC dc = GetDC(NULL); bits = GetDeviceCaps(dc, BITSPIXEL) * GetDeviceCaps(dc, PLANES); ReleaseDC(NULL, dc); }
    if (m && (d == 4 || d == 8) && (int)d == bits && rexsh_cc6()) f = (f & ~0xFEU) | 0x20;          /* ILC_COLOR32 */
    return r ? r(cx, cy, f, n, g) : NULL;
}
int rexsh_imglist_override(const char *name)                     /* rexhost.h's twin (rexh_imglist) */
{
    DWORD v = GetVersion();
    return name[0] == 'I' && !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3 && !rexl_ncmp(name, "ImageList_Create");
}'''
s=s.replace(old,new); open(p,'w').write(s)
p=R+'src/common/rexhost.h'; s=open(p).read()
old='''/* lstrlen, lstrcpy, lstrcat of a NULL kill a program on NT 3.1 only (shimapi122.c) */
'''
new='''/* image lists "of the display's depth" on NT 3.x (shimapi11.c) */
static int rexh_imglist(const char *fn)
{
    DWORD v = GetVersion();
    return fn[0] == 'I' && !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3 && !rexl_ncmp(fn, "ImageList_Create");
}
'''+old
assert s.count(old)==1; s=s.replace(old,new)
old="    if (fn[0] != '#' && rexh_wndproc(fn)) return 1;\n"; assert s.count(old)==1; s=s.replace(old,old+"    if (rexh_imglist(fn)) return 1;\n")
open(p,'w').write(s)
print("ok")
