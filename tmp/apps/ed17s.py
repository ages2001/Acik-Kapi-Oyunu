p='shimapi17.c'; s=open(p,encoding='latin-1').read()
def rep(a,b,n=1):
    global s
    c=s.count(a)
    if c!=n: raise SystemExit('count %d (want %d) for: %s'%(c,n,a[:110]))
    s=s.replace(a,b)
i=s.index("    /* 32-bit pixels into a 32-bit DIB section, unscaled: the program's\n     * pixels as they are, alpha included (as copy17) */")
j=s.index("    return r;\n}\n",i)
s=s[:i]+"""    /* 32-bit pixels into a 32-bit DIB section, unscaled: the program's pixels
     * as they are, alpha included, where the DC's clipping lets them */
    if (r && d && d->bpp == 32 && bits && rop == SRCCOPY && use == DIB_RGB_COLORS && wd == ws && wd > 0 && hd == hs && hd > 0 &&
        xs >= 0 && ys >= 0 && (H = hdr32_17(bi, &td)) != 0 && xs + wd <= bi->bmiHeader.biWidth && ys + hd <= H) {
        long sst = (long)bi->bmiHeader.biWidth * 4;
        store17(dc, xd, yd, wd, hd, (const BYTE *)bits + sst * (td ? ys : ys + hd - 1) + (long)xs * 4, td ? sst : -sst);
    }
"""+s[j:]
rep(""" * as nothing).  blit17 does it without GDI at all where the DCs are plain
 * ones; copy17 mends the result where they are not. */
""",""" * as nothing).  blit17 does it without GDI at all where the DCs are plain
 * ones, whatever their clip region is. */
""")
# a section onto the screen
rep("""REXAPI BOOL WINAPI rex_BitBlt(HDC dc, int x, int y, int w, int h, HDC src, int sx, int sy, DWORD rop)
{
    RX17_DIB *d; BOOL r;
    REAL17(f, "GDI32.DLL", "BitBlt")
    if (g_n && blit17(dc, x, y, w, h, src, sx, sy, rop)) return TRUE;
""","""/* A part of a section onto the screen.  Bringing the whole section's bitmap
 * up to date for it looks through all its pixels each time, and a skinned
 * program shows its window in dozens of small parts (measured on NT 3.1:
 * Winamp's went there for most of its time).  Only the part's rows are looked
 * at: where the program has written nothing new the bitmap is right as it is
 * (*direct), else the part goes to the screen from the program's pixels.
 * 0: by way of the bitmap. */
static int onto17(HDC dc, int x, int y, int w, int h, HDC src, int sx, int sy, int *direct)
{
    RX17_DIB *s; int k, i, X, Y, ok = 0; PIC17 p; DWORD *o; const BYTE *top = NULL; long step = 0;
    *direct = 0;
    if (!g_n || w <= 0 || h <= 0 || !src || GetObjectType(dc) != OBJ_DC) return 0;
    p.tmp = NULL; p.heap = 0;
    lock17();
    if (!by_dc(dc) && (s = by_dc(src)) != NULL && !s->gdi_drawn && plain17(src, NULL) && (X = sx + s->pdx) >= 0 && (Y = sy + s->pdy) >= 0 && X + w <= s->w && Y + h <= s->h) {
        for (k = 0; k < h; k++) if (memcmp(row17(s, s->bits, Y + k), row17(s, s->shadow, Y + k), s->stride)) break;
        if (k == h) *direct = 1;
        else if (s->bpp == 32) { top = row17(s, s->bits, Y) + (long)X * 4; step = s->topdown ? (long)s->stride : -(long)s->stride; }
        else if (line17(s->w)) {
            p.heap = (DWORD)w * (DWORD)h <= 8192;
            o = p.tmp = (DWORD *)(p.heap ? HeapAlloc(GetProcessHeap(), 0, (SIZE_T)w * h * 4) : VirtualAlloc(NULL, (SIZE_T)w * h * 4, MEM_COMMIT, PAGE_READWRITE));
            for (i = 0; o && i < h; i++, o += w) memcpy(o, row32_17(s, Y + i, g_fline) + X, (size_t)w * 4);
            top = (const BYTE *)p.tmp; step = (long)w * 4;
        }
        if (top) ok = present17(dc, x, y, w, h, top, step);
    }
    unlock17();
    picend17(&p);
    return ok;
}
REXAPI BOOL WINAPI rex_BitBlt(HDC dc, int x, int y, int w, int h, HDC src, int sx, int sy, DWORD rop)
{
    RX17_DIB *d; BOOL r; int direct = 0;
    REAL17(f, "GDI32.DLL", "BitBlt")
    if (g_n && blit17(dc, x, y, w, h, src, sx, sy, rop)) return TRUE;
    if (g_n && rop == SRCCOPY && onto17(dc, x, y, w, h, src, sx, sy, &direct)) return TRUE;
    if (direct) return ((BOOL (WINAPI *)(HDC, int, int, int, int, HDC, int, int, DWORD))f)(dc, x, y, w, h, src, sx, sy, rop);
""")
open(p,'w',encoding='latin-1').write(s)
