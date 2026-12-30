/*
 * shimapi17.c - REXSHIM batch 17: DIB sections for Windows NT 3.1
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * CreateDIBSection (NT 3.5 / Windows 95) gives a program a bitmap whose
 * pixels it can read and write directly while GDI draws into the very same
 * memory.  Everything modern is built on it: Qt's backing store, cairo's and
 * Skia's Windows surfaces, Firefox's native-theme drawing and its final blit
 * to the window.  Windows NT 3.1's GDI lives in another process (CSRSS) and
 * has no way to share a bitmap's memory with a program.
 *
 * REXSHIM therefore keeps every "DIB section" there as a pair - the pixel
 * buffer the program sees and a real GDI bitmap - plus a shadow copy of the
 * buffer as it was when the two last agreed, and brings them back in step
 * whenever GDI is about to use the bitmap or the program may look at the
 * buffer (a three-way merge, row by row):
 *
 *    rows the program changed (buffer != shadow)  ->  sent to the bitmap
 *    pixels GDI changed (bitmap != shadow)        ->  copied to the buffer,
 *        with the alpha byte of a 32-bit pixel cleared, as GDI does on a
 *        real DIB section
 *
 * The points of synchronisation are the GDI / USER drawing calls themselves.
 * On a host without CreateDIBSection REXSETUP / REXLDR bind a program's
 * imports of the functions exported below (BitBlt, TextOut, FillRect,
 * SelectObject, GdiFlush, GetObject, ...) to REXSHIM (rexh_dibsync() in
 * src/common/rexhost.h); each wrapper synchronises the DIB sections selected
 * into the DCs it is given and calls the real function.  A DC with no DIB
 * section costs one table scan.  On every other host these exports are never
 * bound to (the system has all of them and its own CreateDIBSection).
 *
 * Limits, stated plainly: a program that writes pixels and then expects them
 * on screen without any GDI call, or reads GDI output from the buffer without
 * a GDI call or GdiFlush in between, does not get them (small bitmaps are
 * synchronised eagerly after every drawing call, which covers the usual
 * "draw a control, read it back" pattern).  Every synchronisation costs time
 * proportional to the bitmap, so large surfaces are slower than on a system
 * with real DIB sections.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#include "rexdibh.h"
#include "rexmem.h"                   /* memcmp for the whole of REXSHIM */
#include "rexgtr.h"

#define REXAPI
int rexsh_deep_view(void); int rexsh_dx_mode(int *w, int *h); int rexsh_screen_dc(HDC dc); int rexsh_knows_planes(const void *ra);         /* shimapi261.c */

HBITMAP WINAPI rex_CreateCompatibleBitmap(HDC dc, int w, int h);

static FARPROC p17(const char *dll, const char *fn)
{
    HMODULE m = GetModuleHandleA(dll);
    if (!m) m = rexsh_host_lib(dll);
    return m ? GetProcAddress(m, fn) : NULL;
}
#define G17(fn) p17("GDI32.DLL", fn)
#define U17(fn) p17("USER32.DLL", fn)

/* Is this a host without CreateDIBSection?  REX_TEST_NODIBSEC=1 in the
 * environment makes any host behave like one (tools/tests: the emulation is
 * exercised under Wine and on NT 4.0 before it meets NT 3.1). */
static FARPROC host_cds17(void)
{
    static int forced = -1; char v[8];
    if (forced < 0) forced = GetEnvironmentVariableA("REX_TEST_NODIBSEC", v, sizeof v) > 0 && v[0] == '1';
    return forced ? NULL : G17("CreateDIBSection");
}

/* ------------------------------------------------------------------------ */
/*  the table                                                               */
/* ------------------------------------------------------------------------ */
typedef struct { DWORD m[3]; int s[3], n[3]; } MASK17;                /* colour masks: the lowest bit of each, its width */
typedef struct {
    HBITMAP bm;                 /* the GDI bitmap (0 = free slot)             */
    HDC dc;                     /* the DC it is selected into, or NULL        */
    BYTE *bits, *shadow;        /* the program's buffer; last agreed content  */
    BITMAPINFO *bi;             /* the program's header + colour table        */
    DWORD bisz, stride, size;
    int w, h, bpp, topdown;
    int gdi_drawn;              /* GDI drew on it since the last sync         */
    int mapped;                 /* bits is a view of the caller's section     */
    BYTE *mapbase;
    BYTE *gshadow;              /* what GetDIBits gave after the last sync:   */
    int gvalid;                 /* the bitmap's own (quantized) form of shadow */
    int raw;                    /* the bitmap stores this very pixel format:   */
    DWORD rawstride;            /* rows go in and out with Set/GetBitmapBits   */
    int lazy;                   /* deleted by the program while in dc         */
    BYTE *few; DWORD fstride;   /* 16 or 256 colours: the bitmap's stored bytes, top row first (syncfew17) */
    BYTE *map;                  /* a section of 16 or 256 colours: its indices as stored bytes, stored bytes as its indices (maptab17) */
    BYTE *pics;                 /* 16 or 256 colours: where in it pictures are (pics17) */
    BYTE whole;                 /* a loaded picture: all of it is mixed (1 = its colours are not counted yet) */
    HDC pdc; LONG pgen;         /* plain17: the DC looked at, and when (g_dcgen) */
    int pstate, pdx, pdy;       /* 1 = its coordinates are the bitmap's plus pdx, pdy; 2 = clipped to pclip at most; 3 = to the nrg rectangles of rg */
    RECT pclip;
    RGNDATA *rg; int nrg;
    int mk; MASK17 k;           /* made with BI_BITFIELDS: 1 = the masks BI_RGB has anyway (bi says BI_RGB then), 2 = others */
} RX17_DIB;

#define RX17_MAX 1024
static RX17_DIB g_d[RX17_MAX];
static int g_hi;                /* slots g_hi.. were never used               */
static volatile LONG g_n;       /* slots in use (fast "nothing to do" test)   */
static HBRUSH g_brh; static DWORD g_brc;               /* solid17: the brush asked last, its colour */
static CRITICAL_SECTION g_cs; static LONG g_csi;
static void lock17(void)
{
    rexl_cs_once(&g_csi, &g_cs);
    EnterCriticalSection(&g_cs);
}
#define unlock17() LeaveCriticalSection(&g_cs)

static RX17_DIB *by_bm(HGDIOBJ b)
{
    int i;
    if (!g_n || !b) return NULL;
    for (i = 0; i < g_hi; i++) if (g_d[i].bm == (HBITMAP)b) return &g_d[i];
    return NULL;
}
static RX17_DIB *by_dc(HDC dc)
{
    int i;
    if (!g_n || !dc) return NULL;
    for (i = 0; i < g_hi; i++) if (g_d[i].bm && g_d[i].dc == dc) return &g_d[i];
    return NULL;
}

/* ------------------------------------------------------------------------ */
/*  synchronisation                                                         */
/* ------------------------------------------------------------------------ */
typedef int (WINAPI *P_SDB)(HDC, HBITMAP, UINT, UINT, const void *, const BITMAPINFO *, UINT);
typedef int (WINAPI *P_GDB)(HDC, HBITMAP, UINT, UINT, void *, BITMAPINFO *, UINT);
typedef HGDIOBJ (WINAPI *P_SEL)(HDC, HGDIOBJ);
static P_SDB r_SetDIBits; static P_GDB r_GetDIBits; static P_SEL r_SelectObject;
static HBITMAP g_spare;          /* 1x1 bitmap parked in a DC while we sync   */
int rexsh_ros_caller(const void *ra);
static void real17(void)
{
    if (!r_SetDIBits)    r_SetDIBits = (P_SDB)G17("SetDIBits");
    if (!r_GetDIBits)    r_GetDIBits = (P_GDB)G17("GetDIBits");
    if (!r_SelectObject) r_SelectObject = (P_SEL)G17("SelectObject");
}

/* ---- colour masks ----------------------------------------------------------
 * A picture of 16 or 32 bits may say itself where in a pixel its colours are
 * (BI_BITFIELDS).  Windows NT 3.1's GDI knows that in no call: SetDIBits,
 * SetDIBitsToDevice and GetDIBits answer 0, StretchDIBits takes the masks for
 * the first pixels (measured with 16 colours, src/test/bftest.c).  A picture
 * whose masks are those BI_RGB has anyway only needs another header, any
 * other is turned into 32-bit pixels on its way.  Java's AWT makes all its
 * sections with masks. */
static const DWORD *masks17(const BITMAPINFO *bi) { return (const DWORD *)((const BYTE *)bi + sizeof(BITMAPINFOHEADER)); }   /* (V4, V5: the same place, in the header) */
static int mask17(const BITMAPINFO *bi, MASK17 *k)      /* 0 = no masks, 1 = those of BI_RGB, 2 = others, -1 = not possible */
{
    const BITMAPINFOHEADER *h = &bi->bmiHeader; const DWORD *m; int i;
    if (h->biSize < sizeof(BITMAPINFOHEADER) || h->biCompression != BI_BITFIELDS) return 0;
    if (h->biBitCount != 16 && h->biBitCount != 32) return -1;
    m = masks17(bi);
    if (h->biBitCount == 32 ? m[0] == 0xFF0000UL && m[1] == 0x00FF00UL && m[2] == 0x0000FFUL : m[0] == 0x7C00 && m[1] == 0x03E0 && m[2] == 0x001F) return 1;
    for (i = 0; i < 3; i++) {
        DWORD v = k->m[i] = h->biBitCount == 16 ? m[i] & 0xFFFF : m[i];
        if (!v) return -1;
        for (k->s[i] = 0; !(v & 1); v >>= 1) k->s[i]++;
        for (k->n[i] = 0; v & 1; v >>= 1) k->n[i]++;
        if (v) return -1;                              /* a mask is one run of bits */
    }
    return 2;
}
static DWORD unmask1_17(const MASK17 *k, DWORD p)       /* a pixel -> 0x00RRGGBB */
{
    DWORD o = 0, v; int i, n;
    for (i = 0; i < 3; i++) {
        v = (p & k->m[i]) >> k->s[i]; n = k->n[i];
        if (n > 8) v >>= n - 8; else if (n < 8) for (v <<= 8 - n; n < 8; n *= 2) v |= v >> n;
        o = o << 8 | v;
    }
    return o;
}
static DWORD domask1_17(const MASK17 *k, DWORD c)       /* and back */
{
    DWORD o = 0, v; int i, n;
    for (i = 0; i < 3; i++) { v = c >> (16 - 8 * i) & 255; n = k->n[i]; o |= (n > 8 ? (v << (n - 8) | v >> (16 - n)) : v >> (8 - n)) << k->s[i]; }
    return o;
}
static void unmask17(const MASK17 *k, int bpp, const BYTE *p, DWORD *o, int w)
{
    int x;
    if (bpp == 32) { const DWORD *q = (const DWORD *)p; for (x = 0; x < w; x++) o[x] = unmask1_17(k, q[x]); return; }
    { const WORD *q = (const WORD *)p; DWORD last = ~(DWORD)q[0], v = 0; for (x = 0; x < w; x++) { if (q[x] != last) v = unmask1_17(k, last = q[x]); o[x] = v; } }
}
/* A picture for a call of GDI: its header without masks, and where they are
 * not those of BI_RGB its `lines` rows as 32-bit pixels in b->tmp.  Returns
 * NULL where there are none (the caller goes on with its own), or no way. */
typedef struct { BITMAPINFO bi; RGBQUAD more[255]; void *tmp; int bad; } BF17;       /* (more: the rest of a colour table) */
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
    if (t < 0 || bi->bmiHeader.biWidth <= 0) { b->bad = 1; return NULL; }
    memcpy(&b->bi.bmiHeader, &bi->bmiHeader, sizeof(BITMAPINFOHEADER));
    b->bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER); b->bi.bmiHeader.biCompression = BI_RGB; b->bi.bmiHeader.biClrUsed = b->bi.bmiHeader.biClrImportant = 0;
    if (t == 1) return &b->bi;
    w = (DWORD)bi->bmiHeader.biWidth; st = (w * bi->bmiHeader.biBitCount + 31) / 32 * 4;
    if (w > 32767 || lines > 32767 || (b->tmp = VirtualAlloc(NULL, (SIZE_T)w * (lines ? lines : 1) * 4, MEM_COMMIT, PAGE_READWRITE)) == NULL) { b->bad = 1; return NULL; }
    for (y = 0; y < lines; y++) unmask17(&k, bi->bmiHeader.biBitCount, (const BYTE *)*bits + y * st, (DWORD *)b->tmp + y * w, (int)w);
    b->bi.bmiHeader.biBitCount = 32; b->bi.bmiHeader.biSizeImage = 0; *bits = b->tmp;
    return &b->bi;
}

/* a bottom-up copy of the header: the transfer is done row range by row
 * range, so the direction is handled here and never left to the host */
static void hdr17(const RX17_DIB *d, BITMAPINFO *o)
{
    memcpy(o, d->bi, d->bisz);
    o->bmiHeader.biHeight = d->h;
    o->bmiHeader.biSizeImage = 0;
}
/* buffer row y (top = 0) <-> DIB scan line number (bottom = 0) */
#define SCAN(d, y) ((UINT)((d)->h - 1 - (y)))
static BYTE *row17(const RX17_DIB *d, BYTE *base, int y)
{
    return base + (DWORD)(d->topdown ? y : d->h - 1 - y) * d->stride;
}

/* ---- raw transfers ---------------------------------------------------------
 * NT 3.1 converts every DIB transfer pixel by pixel inside CSRSS: measured on
 * a 640x400 area of a 16-bit screen, SetDIBits / GetDIBits / StretchDIBits /
 * SetDIBitsToDevice take 38 - 56 ms whatever the DIB's format (a 16-bit
 * BI_BITFIELDS DIB in the screen's own layout included), while SetBitmapBits
 * and GetBitmapBits - the bitmap's stored bytes, no conversion - take 1 ms
 * and a BitBlt between device bitmaps less than that (tools: DIBBENCH.EXE,
 * docs/NT31-NOTES.md).  Where the stored format is known, pixels therefore
 * travel as raw bitmap bytes and are converted, if at all, in the program. */
typedef LONG (WINAPI *P_BMB)(HBITMAP, LONG, void *);
typedef LONG (WINAPI *P_SBB)(HBITMAP, DWORD, const void *);
typedef BOOL (WINAPI *P_BLT)(HDC, int, int, int, int, HDC, int, int, DWORD);
static P_BMB r_GetBitmapBits; static P_SBB r_SetBitmapBits; static P_BLT r_BitBlt;
static void realraw17(void)
{
    real17();
    if (!r_GetBitmapBits) r_GetBitmapBits = (P_BMB)G17("GetBitmapBits");
    if (!r_SetBitmapBits) r_SetBitmapBits = (P_SBB)G17("SetBitmapBits");
    if (!r_BitBlt)        r_BitBlt = (P_BLT)G17("BitBlt");
}

/* Does this 32-bit bitmap store its pixels exactly as a 32-bit BI_RGB DIB
 * has them?  Asked of the bitmap itself: one pixel written raw must come
 * back unchanged through GetDIBits, and one sent with SetDIBits unchanged
 * through GetBitmapBits. */
static int rawprobe17(HBITMAP bm, int w, int h)
{
    typedef int (WINAPI *P_GO)(HGDIOBJ, int, void *);
    P_GO go = (P_GO)G17("GetObjectA");
    BITMAP b; BITMAPINFO bi; DWORD *row, px = 0x00A1B2C3UL, back = 0; HDC sc; int ok = 0; DWORD n;
    realraw17();
    if (!go || !r_GetBitmapBits || !r_SetBitmapBits || !r_GetDIBits || !r_SetDIBits) return 0;
    memset(&b, 0, sizeof b);
    if (!go(bm, sizeof b, &b) || b.bmPlanes != 1 || b.bmBitsPixel != 32 || b.bmWidthBytes != w * 4) return 0;
    n = (DWORD)w * 4;
    row = (DWORD *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n);
    if (!row) return 0;
    memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = h;
    bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    sc = GetDC(NULL);
    row[0] = px;
    if (r_SetBitmapBits(bm, n, row) == (LONG)n) {
        row[0] = 0;                                   /* top row = scan line h-1 */
        if (r_GetDIBits(sc, bm, (UINT)(h - 1), 1, row, &bi, DIB_RGB_COLORS) > 0) back = row[0] & 0x00FFFFFFUL;
        if (back == px) {
            row[0] = 0x00102030UL;
            if (r_SetDIBits(sc, bm, (UINT)(h - 1), 1, row, &bi, DIB_RGB_COLORS) > 0) {
                row[0] = 0;
                if (r_GetBitmapBits(bm, (LONG)n, row) == (LONG)n && (row[0] & 0x00FFFFFFUL) == 0x00102030UL) ok = 1;
            }
        }
    }
    ReleaseDC(NULL, sc);
    HeapFree(GetProcessHeap(), 0, row);
    return ok;
}

/* sync17 for a bitmap that stores the program's own format (32 bits): the
 * same three-way merge, on rows read and written as raw bitmap bytes */
static void syncraw17(RX17_DIB *d)
{
    BYTE *tmp = NULL; int y, sel = 0, ylast = -1;
    if (d->dc && r_SelectObject) {
        if (!g_spare) g_spare = CreateBitmap(1, 1, 1, 1, NULL);
        if (g_spare && r_SelectObject(d->dc, g_spare)) sel = 1;
    }
    if (d->gdi_drawn) {
        tmp = (BYTE *)VirtualAlloc(NULL, d->size ? d->size : 4, MEM_COMMIT, PAGE_READWRITE);
        if (tmp && r_GetBitmapBits(d->bm, (LONG)d->size, tmp) == (LONG)d->size) {
            for (y = 0; y < d->h; y++) {
                DWORD *bp = (DWORD *)row17(d, d->bits, y), *sp = (DWORD *)row17(d, d->shadow, y);
                DWORD *gp = (DWORD *)(tmp + (DWORD)y * d->stride); int x;
                if (!memcmp(gp, sp, d->stride)) continue;            /* GDI left the row alone */
                for (x = 0; x < d->w; x++) {
                    if (bp[x] != sp[x]) continue;                     /* the program's pixel wins */
                    if ((gp[x] ^ sp[x]) & 0x00FFFFFFUL) { bp[x] = gp[x] & 0x00FFFFFFUL; sp[x] = bp[x]; }
                }
            }
        }
        d->gdi_drawn = 0;
    }
    for (y = 0; y < d->h; y++)
        if (memcmp(row17(d, d->bits, y), row17(d, d->shadow, y), d->stride)) ylast = y;
    if (ylast >= 0) {
        /* SetBitmapBits writes from the top row on: rows 0 .. ylast */
        DWORD n = (DWORD)(ylast + 1) * d->stride; const BYTE *src = NULL;
        if (d->topdown) src = d->bits;
        else {
            if (!tmp) tmp = (BYTE *)VirtualAlloc(NULL, d->size ? d->size : 4, MEM_COMMIT, PAGE_READWRITE);
            if (tmp) { for (y = 0; y <= ylast; y++) memcpy(tmp + (DWORD)y * d->stride, row17(d, d->bits, y), d->stride); src = tmp; }
        }
        if (src && r_SetBitmapBits(d->bm, n, src) == (LONG)n)
            for (y = 0; y <= ylast; y++) memcpy(row17(d, d->shadow, y), row17(d, d->bits, y), d->stride);
    }
    if (sel) r_SelectObject(d->dc, d->bm);
    if (tmp) VirtualFree(tmp, 0, MEM_RELEASE);
}

/* ---- displays of 16 and 256 colours -------------------------------------
 * There every DIB transfer looks for the nearest colour of each pixel inside
 * CSRSS (measured on NT 3.1 with 16 colours: Office 2007's Setup spent half of
 * its time with a moving highlight of 600 x 40 pixels).  The stored form is
 * asked of the display once - each stored value written raw, its colour read
 * with GetPixel - and then the colours are found here, from a table, and the
 * bytes travel raw.  With 256 colours only the fixed ones count, as for GDI in
 * a DC with the default palette; a DC with another palette is GDI's. */
#define ISKEY17(v) (((v) & 0xFFFFFFUL) == 0x0C0B0DUL || ((v) & 0xFFFFFFUL) == 0x0D0B0CUL)      /* see below, haskey17 */
#define STANDCOL17 0x00800080UL
static struct { int state, bpp, n; BYTE val[20]; DWORD rgb[20], pal[256]; BYTE lut[32768]; } g_few;
/* Which of the few colours stands for a colour: the one that looks most like it,
 * measured in Oklab (B. Ottosson 2020: lightness and two axes of colour), the
 * colour counting three times.  By the plain distance of red, green and blue
 * the blue of Google's logo (3186FF) was light cyan and its green teal, and
 * Wikipedia's blue links were teal (seen on NT 3.1 with 16 colours in Firefox
 * 115); now they are blue and green.  What is nearly grey stays grey: a grey of
 * 64 is about as far from black as from dark red, olive, green ..., and its
 * slightest tint decided - red and yellow dots at the edges of smoothed text. */
static int span17(DWORD c)
{
    int r = (int)((c >> 16) & 255), g = (int)((c >> 8) & 255), b = (int)(c & 255), hi = r > g ? r : g, lo = r < g ? r : g;
    return (hi > b ? hi : b) - (lo < b ? lo : b);
}
static double cbrt17(double x)                         /* 0 .. 1 */
{
    double y = 0.3 + 0.7 * x; int i;
    if (x <= 0) return 0;
    for (i = 0; i < 9; i++) y -= (y * y * y - x) / (3 * y * y);
    return y;
}
static void lab17(DWORD c, double *o)
{
    static const float L[32] = {                       /* the light of 4, 12, 20 ... 252 */
        0.001214, 0.003677, 0.006995, 0.011612, 0.017642, 0.025187, 0.034340, 0.045186,
        0.057805, 0.072272, 0.088656, 0.107023, 0.127438, 0.149960, 0.174647, 0.201556,
        0.230740, 0.262251, 0.296138, 0.332452, 0.371238, 0.412543, 0.456411, 0.502886,
        0.552011, 0.603827, 0.658375, 0.715694, 0.775822, 0.838799, 0.904661, 0.973445 };
    double r = L[(c >> 19) & 31], g = L[(c >> 11) & 31], b = L[(c >> 3) & 31];
    double l = cbrt17(0.4122214708 * r + 0.5363325363 * g + 0.0514459929 * b), m = cbrt17(0.2119034982 * r + 0.6806995451 * g + 0.1073969566 * b),
           s = cbrt17(0.0883024619 * r + 0.2817188376 * g + 0.6299787005 * b);
    o[0] = 0.2104542553 * l + 0.7936177850 * m - 0.0040720468 * s;
    o[1] = 1.9779984951 * l - 2.4285922050 * m + 0.4505937099 * s;
    o[2] = 0.0259040371 * l + 0.7827717662 * m - 0.8086757660 * s;
}
static int look17(DWORD c, const DWORD *rgb, int n)
{
    int i, b = 0, grey = span17(c) < 32; double p[3], q[3], d, best = 1e9;
    lab17(c, p);
    for (i = 0; i < n; i++) {
        if (grey && span17(rgb[i]) > 8) continue;
        lab17(rgb[i], q);
        d = (p[0] - q[0]) * (p[0] - q[0]) + 3 * ((p[1] - q[1]) * (p[1] - q[1]) + (p[2] - q[2]) * (p[2] - q[2]));
        if (d < best) { best = d; b = i; }
    }
    return b;
}
static BYTE near17(DWORD c) { return g_few.val[look17(c, g_few.rgb, g_few.n)]; }
#define NONE17 0x5A                                    /* (no stored value of a fixed colour) */
static BYTE few1_17(DWORD c)
{
    DWORD i = ((c >> 9) & 0x7C00) | ((c >> 6) & 0x03E0) | ((c >> 3) & 0x001F);
    if (g_few.lut[i] == NONE17) g_few.lut[i] = near17((c & 0x00F8F8F8UL) | 0x00040404UL);
    return g_few.lut[i];
}
static void fewto17(const DWORD *s, BYTE *o, int w)    /* 32-bit pixels -> stored bytes */
{
    DWORD last = ~s[0]; BYTE v = 0; int x;
    if (g_few.bpp == 8) { for (x = 0; x < w; x++) { if (s[x] != last) { last = s[x]; v = few1_17(ISKEY17(last) ? STANDCOL17 : last); } o[x] = v; } return; }
    for (x = 0; x < w; x++) {
        if (s[x] != last) { last = s[x]; v = few1_17(ISKEY17(last) ? STANDCOL17 : last); }
        if (x & 1) o[x >> 1] |= v; else o[x >> 1] = (BYTE)(v << 4);
    }
}
#define FEWAT17(p, x) (g_few.bpp == 8 ? (p)[x] : (BYTE)((x) & 1 ? (p)[(x) >> 1] & 15 : (p)[(x) >> 1] >> 4))
static void fewfrom17(const BYTE *p, DWORD *o, int w) { int x; for (x = 0; x < w; x++) o[x] = g_few.pal[FEWAT17(p, x)]; }
/* (caller holds the lock) */
static int fewfmt17(void)
{
    typedef int (WINAPI *P_GO)(HGDIOBJ, int, void *); typedef COLORREF (WINAPI *P_GP)(HDC, int, int);
    P_GO go = (P_GO)G17("GetObjectA"); P_GP gp = (P_GP)G17("GetPixel"); HDC dc, m; HBITMAP cb = NULL; HGDIOBJ o; BITMAP b; BYTE raw[256]; int i, w, ok = 0;
    if (g_few.state) return g_few.state > 0;
    g_few.state = -1; realraw17();
    if (!go || !gp || !r_GetBitmapBits || !r_SetBitmapBits || !r_BitBlt || !r_SelectObject) return 0;
    dc = GetDC(NULL); i = GetDeviceCaps(dc, BITSPIXEL) * GetDeviceCaps(dc, PLANES);
    if (i != 4 && i != 8) { ReleaseDC(NULL, dc); return 0; }
    g_few.bpp = i; w = 1 << i; m = CreateCompatibleDC(dc);
    if (m) cb = CreateCompatibleBitmap(dc, w, 1);
    ReleaseDC(NULL, dc);
    memset(&b, 0, sizeof b);
    if (cb && go(cb, sizeof b, &b) && b.bmPlanes == 1 && b.bmBitsPixel == i && b.bmWidthBytes == w * i / 8) {
        for (i = 0; i < w; i++) if (g_few.bpp == 8) raw[i] = (BYTE)i; else if (i & 1) raw[i >> 1] |= (BYTE)i; else raw[i >> 1] = (BYTE)(i << 4);
        if (r_SetBitmapBits(cb, (DWORD)b.bmWidthBytes, raw) == b.bmWidthBytes && (o = r_SelectObject(m, cb)) != NULL) {
            for (i = ok = 0; i < w; i++) {
                COLORREF c = gp(m, i, 0);
                if (c == CLR_INVALID) break;
                g_few.pal[i] = ((c & 255) << 16) | (c & 0xFF00) | ((c >> 16) & 255);
                if (w == 16 || i < 10 || i >= 246) { g_few.val[ok] = (BYTE)i; g_few.rgb[ok++] = g_few.pal[i]; }
            }
            r_SelectObject(m, o);
            /* sixteen different colours with black and white among them: else it is not what it is taken for */
            if (i == w && ok) {
                int k, j, bw = 0;
                g_few.n = ok;
                for (k = 0; k < 16 && ok; k++) { if (!g_few.rgb[k] || g_few.rgb[k] == 0xFFFFFFUL) bw++; for (j = 0; j < k && w == 16; j++) if (g_few.rgb[j] == g_few.rgb[k]) ok = 0; }
                if (w == 16 && bw != 2) ok = 0;
            } else ok = 0;
        }
    }
    if (m) DeleteDC(m);
    if (cb) DeleteObject(cb);
    memset(g_few.lut, NONE17, sizeof g_few.lut);
    if (ok) g_few.state = 1;
    rexsh_trace(ok ? "GDI: pixels go raw to a display of few colours" : "GDI: few colours, not raw", NULL, (DWORD)g_few.bpp, (DWORD)g_few.n);
    return ok;
}
static int defpal17(HDC dc) { return g_few.bpp == 4 || !dc || GetCurrentObject(dc, OBJ_PAL) == GetStockObject(DEFAULT_PALETTE); }

/* ---- pictures among the pixels ---- (fewpic.h: how they are found and mixed) */
#define FP_KEEP(c) ISKEY17(c)
#include "fewpic.h"
#define PICMIN17 48                                    /* smaller surfaces have none */
/* (caller holds the lock; g_few is known) */
static int mixok17(void)
{
    if (!g_mix.ok) {
        char v[4];
        if (GetEnvironmentVariableA("REX_NOMIX", v, sizeof v) > 0 || GetEnvironmentVariableA("REX_TEST_NODIBSEC", v, sizeof v) > 0) g_mix.ok = -1;      /* (a test compares with GDI's colours) */
        else fp_init(g_few.rgb, g_few.val, g_few.n, g_few.bpp == 4 && LOWORD(GetVersion()) == 0x0A03);
    }
    return g_mix.ok > 0;
}
/* fewto17 for a row that has pictures in it; t: w bytes */
static void mixto17(const DWORD *s, const DWORD *up, const DWORD *dn, BYTE *o, int w, int ax, int ay, const BYTE *f, int bw, BYTE *t)
{
    DWORD last = ~s[0]; BYTE v = 0; int x;
    for (x = 0; x < w; x++) { if (s[x] != last) { last = s[x]; v = few1_17(ISKEY17(last) ? STANDCOL17 : last); } t[x] = v; }
    fp_row(s, up, dn, t, w, ax, ay, f, bw);
    if (g_few.bpp == 8) { memcpy(o, t, (size_t)w); return; }
    for (x = 0; x + 1 < w; x += 2) o[x >> 1] = (BYTE)((t[x] << 4) | t[x + 1]);
    if (x < w) o[x >> 1] = (BYTE)(t[x] << 4);
}
static int anypic17(const BYTE *f, int n) { int i; for (i = 0; i < n; i++) if (f[i] & FP_PIC) return 1; return 0; }
/* A bitmap loaded from a file or a resource (shimapi41.c) is a picture of its own,
 * not a surface with one somewhere on it.  When it has many colours - an installer's
 * or a wizard's, one soft shade beside the other, in 256 colours - all of it is
 * mixed; its even parts where they lie between others.  (The set-up of the .NET
 * Framework 4: patches of grey and cyan instead of a blue that fades to white.) */
static DWORD g_loading17;                              /* the thread that loads one */
void rexsh_loading_picture(int on) { g_loading17 = on ? GetCurrentThreadId() : 0; }
static int many17(const DWORD *seen) { int i, n = 0; for (i = 0; i < 8; i++) n += fp_bits(seen[i]); return n >= 48; }
static void whole17(BYTE *f, int bw, int bh)
{
    int i, x, y, more = 3;
    for (i = 0; i < bw * bh; i++) if (!(f[i] & FP_EVEN)) f[i] |= FP_PIC;
    while (more--) for (y = 0; y < bh; y++) for (x = 0; x < bw; x++) {
        BYTE *p = f + y * bw + x;
        if (!(*p & FP_PIC) && (x && (p[-1] & FP_PIC)) + (x + 1 < bw && (p[1] & FP_PIC)) + (y && (p[-bw] & FP_PIC)) + (y + 1 < bh && (p[bw] & FP_PIC)) >= 2) *p |= FP_PIC;
    }
}
/* h rows of w 32-bit pixels, the first at top, as stored bytes at o (ost bytes a row); ax, ay: their place on the
 * screen.  0 = there is no picture in them and nothing was done */
static int mixall17(const BYTE *top, long step, int w, int h, BYTE *o, DWORD ost, int ax, int ay)
{
    int bw = FP_BLOCKS(w), bh = FP_BLOCKS(h), b, x, y, any = 0, load = g_loading17 && g_loading17 == GetCurrentThreadId(); FPSTAT *st; BYTE *f, *t; DWORD seen[8];
    if (w < PICMIN17 || h < PICMIN17 || !mixok17()) return 0;
    memset(seen, 0, sizeof seen);
    st = (FPSTAT *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)bw * sizeof(FPSTAT) + (SIZE_T)bw * bh * 2 + (SIZE_T)w + 8);
    if (!st) return 0;
    f = (BYTE *)(st + bw); t = f + bw * bh;
#define ROW17(k) ((const DWORD *)(top + (long)(k) * step))
    for (b = 0; b < bh; b++) {
        memset(st, 0, (size_t)bw * sizeof(FPSTAT));
        for (y = b << 4; y < (b << 4) + 16 && y < h; y++) fp_look(ROW17(y), w, st);
        for (x = 0; x < bw; x++) { f[b * bw + x] = fp_kind(st + x); if (load) for (y = 0; y < 8; y++) seen[y] |= st[x].set[y]; }
    }
    fp_spread(f, t, bw, bh); t += bw * bh;
    if (load && many17(seen)) whole17(f, bw, bh);
    if (anypic17(f, bw * bh)) for (any = 1, y = 0; y < h; y++, o += ost) {
        const BYTE *g = f + (y >> 4) * bw; b = y >> 4;
        if (!anypic17(g, bw)) fewto17(ROW17(y), o, w);
        else mixto17(ROW17(y), b ? ROW17((b << 4) - 1) : NULL, b + 1 < bh ? ROW17((b << 4) + 16) : NULL, o, w, ax, ay + y, g, bw, t);
    }
#undef ROW17
    HeapFree(GetProcessHeap(), 0, st);
    return any;
}

/* For Windows 95 / 98 / ME (shimapi333.c), whose GDI has sections of its own: h rows of w 32-bit pixels as a 4-bit
 * picture with the colours *rgb, by the same rules */
void rexsh_few9(const BYTE *top, long step, int w, int h, BYTE *o, DWORD ost, int ax, int ay, const DWORD **rgb)
{
    static const DWORD C[16] = { 0, 0x800000UL, 0x008000UL, 0x808000UL, 0x000080UL, 0x800080UL, 0x008080UL, 0x808080UL, 0xC0C0C0UL, 0xFF0000UL, 0x00FF00UL, 0xFFFF00UL, 0x0000FFUL, 0xFF00FFUL, 0x00FFFFUL, 0xFFFFFFUL }; int i;
    lock17();
    if (g_few.state <= 0) {
        g_few.bpp = 4; g_few.n = 16; for (i = 0; i < 16; i++) { g_few.pal[i] = g_few.rgb[i] = C[i]; g_few.val[i] = (BYTE)i; }
        memset(g_few.lut, NONE17, sizeof g_few.lut); g_few.state = 1;
    }
    if (!mixall17(top, step, w, h, o, ost, ax, ay)) for (i = 0; i < h; i++) fewto17((const DWORD *)(top + (long)i * step), o + (DWORD)i * ost, w);
    unlock17();
    *rgb = C;
}
int rexsh_blit9(HDC dc, int x, int y, int w, int h, HDC src, int sx, int sy, DWORD rop);             /* shimapi333.c */

/* ---- sections of 16 and 256 colours ----
 * On such a display a program's back buffer is usually one: a section in the
 * display's own format with the display's colours (MSDN's "compatible DIB",
 * which Office 2007's windows are drawn with).  They are drawn on in place as
 * the deeper ones are; a colour becomes the nearest of the section's, the first
 * where several are as near - or, for one of 16 colours on a display of 16, the
 * one that looks most alike, as everywhere on such a display (look17). */
static const RGBQUAD *ct17(const RX17_DIB *d) { return (const RGBQUAD *)((const BYTE *)d->bi + d->bi->bmiHeader.biSize); }
static int nct17(const RX17_DIB *d) { int n = (int)((d->bisz - d->bi->bmiHeader.biSize) / sizeof(RGBQUAD)); return n > 256 ? 256 : n; }
#define NIB17(p, x) ((x) & 1 ? (p)[(x) >> 1] & 15 : (p)[(x) >> 1] >> 4)
#define IDX17(p, bpp, x) ((BYTE)((bpp) == 8 ? (p)[x] : (bpp) == 4 ? NIB17(p, x) : (p)[(x) >> 3] >> (7 - ((x) & 7)) & 1))
static void setidx17(BYTE *p, int bpp, int x, BYTE v)
{
    if (bpp == 8) p[x] = v;
    else if (bpp == 1) { BYTE m = (BYTE)(0x80 >> (x & 7)); p[x >> 3] = (BYTE)(v & 1 ? p[x >> 3] | m : p[x >> 3] & ~m); }
    else if (x & 1) p[x >> 1] = (BYTE)((p[x >> 1] & 0xF0) | (v & 15));
    else p[x >> 1] = (BYTE)((p[x >> 1] & 0x0F) | (v << 4));
}
static struct { RGBQUAD q[256]; int n, look; DWORD key[2048], rgb[16]; BYTE v[2048]; } g_tab;       /* the colours neari17 looks among, and what it found */
static void tab17(const RX17_DIB *d)
{
    int n = nct17(d), i;
    if (n == g_tab.n && !memcmp(g_tab.q, ct17(d), (size_t)n * sizeof(RGBQUAD))) return;
    memcpy(g_tab.q, ct17(d), (size_t)n * sizeof(RGBQUAD)); g_tab.n = n; memset(g_tab.key, 0xFF, sizeof g_tab.key);
    g_tab.look = d->bpp == 4 && n == 16 && g_few.state > 0 && g_few.bpp == 4 && !GetEnvironmentVariableA("REX_TEST_NODIBSEC", NULL, 0);     /* (a test compares with GDI's colours) */
    for (i = 0; i < 16 && i < n; i++) g_tab.rgb[i] = ((DWORD)g_tab.q[i].rgbRed << 16) | ((DWORD)g_tab.q[i].rgbGreen << 8) | g_tab.q[i].rgbBlue;
}
static BYTE neari17(DWORD c)
{
    DWORD h = (c ^ (c >> 5) ^ (c >> 13)) & 2047; int i, b = 0; long t, best = 0x7FFFFFFFL, r, g, l;
    c &= 0xFFFFFFUL;
    if (g_tab.key[h] == c) return g_tab.v[h];
    if (g_tab.look) { g_tab.key[h] = c; return g_tab.v[h] = (BYTE)look17((c & 0x00F8F8F8UL) | 0x00040404UL, g_tab.rgb, 16); }
    r = (long)(c >> 16); g = (long)((c >> 8) & 255); l = (long)(c & 255);
    for (i = 0; i < g_tab.n && best; i++) {
        long x = r - g_tab.q[i].rgbRed, y = g - g_tab.q[i].rgbGreen, z = l - g_tab.q[i].rgbBlue;
        t = x * x + y * y + z * z;
        if (t < best) { best = t; b = i; }
    }
    g_tab.key[h] = c; g_tab.v[h] = (BYTE)b;
    return (BYTE)b;
}
static int sametab17(const RX17_DIB *a, const RX17_DIB *b) { return a->bpp == b->bpp && (a == b || a->bpp > 8 || (nct17(a) == nct17(b) && !memcmp(ct17(a), ct17(b), (size_t)nct17(a) * sizeof(RGBQUAD)))); }

/* a row of the program's pixels as 32-bit ones, and one pixel back (into a
 * section of few colours: after tab17) */
static const DWORD *row32_17(const RX17_DIB *d, int y, DWORD *line)
{
    const BYTE *p = row17(d, d->bits, y); int x;
    if (d->bpp == 32) return (const DWORD *)p;
    if (d->bpp <= 8) {
        const RGBQUAD *q = ct17(d); int n = nct17(d), k, last = -1; DWORD c = 0;
        for (x = 0; x < d->w; x++) { k = IDX17(p, d->bpp, x); if (k != last) { last = k; c = k < n ? ((DWORD)q[k].rgbRed << 16) | ((DWORD)q[k].rgbGreen << 8) | q[k].rgbBlue : 0; } line[x] = c; }
        return line;
    }
    if (d->bpp == 24) for (x = 0; x < d->w; x++, p += 3) line[x] = p[0] | ((DWORD)p[1] << 8) | ((DWORD)p[2] << 16);
    else { const WORD *q = (const WORD *)p; for (x = 0; x < d->w; x++) { DWORD v = q[x]; line[x] = ((v & 0x7C00) << 9) | ((v & 0x7000) << 4) | ((v & 0x03E0) << 6) | ((v & 0x0380) << 1) | ((v & 0x1F) << 3) | ((v & 0x1C) >> 2); } }
    return line;
}
static void put32_17(BYTE *p, int bpp, int x, DWORD c)
{
    if (bpp == 32) ((DWORD *)p)[x] = c;
    else if (bpp == 24) { p += x * 3; p[0] = (BYTE)c; p[1] = (BYTE)(c >> 8); p[2] = (BYTE)(c >> 16); }
    else if (bpp <= 8) setidx17(p, bpp, x, neari17(c));
    else ((WORD *)p)[x] = (WORD)(((c >> 9) & 0x7C00) | ((c >> 6) & 0x03E0) | ((c >> 3) & 0x1F));
}
/* sync17 on such a display: the same merge; few holds the bitmap's bytes */
static BYTE *g_ftmp; static DWORD g_ftmpn; static DWORD *g_fline; static int g_flinen;
static int line17(int w)                               /* g_fline: w 32-bit pixels and as many bytes behind them */
{
    if (g_flinen < w + 8) { if (g_fline) HeapFree(GetProcessHeap(), 0, g_fline); g_flinen = w + 64; g_fline = (DWORD *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)g_flinen * 5 + 16); if (!g_fline) g_flinen = 0; }
    return g_flinen != 0;
}
/* Which rows did the program change (g_chg: one byte a row; NULL = no memory), and
 * where are pictures?  d->pics: the flags of the section's blocks, as they were before,
 * and a byte for each band whose rows are to be made anew because the answer changed.
 * 0 = there are none, or the section is too small for any */
static BYTE *g_chg; static int g_chgn; static DWORD *g_near; static int g_nearn;    /* (g_near: two rows and a row of bytes) */
static int pics17(RX17_DIB *d, int *changed)
{
    int bw = FP_BLOCKS(d->w), bh = FP_BLOCKS(d->h), n = bw * bh, b, x, y, any = 0; BYTE *f, *old, *redo; FPSTAT *st; DWORD seen[8];
    *changed = 0; memset(seen, 0, sizeof seen);
    if (g_chgn < d->h) { if (g_chg) HeapFree(GetProcessHeap(), 0, g_chg); g_chgn = d->h + 64; g_chg = (BYTE *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)g_chgn); if (!g_chg) g_chgn = 0; }
    if (g_chg) for (y = 0; y < d->h; y++) if ((g_chg[y] = (BYTE)(memcmp(row17(d, d->bits, y), row17(d, d->shadow, y), d->stride) != 0)) != 0) *changed = 1;
    if (!g_chg || d->w < PICMIN17 || d->h < PICMIN17 || !mixok17()) return 0;
    if (!d->pics && (!*changed || (d->pics = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (SIZE_T)n * 3 + bh)) == NULL)) return 0;
    f = d->pics; old = f + n; redo = old + n * 2;                /* (the third part: fp_spread's) */
    if (!*changed) return 0;
    if (g_nearn < d->w) { if (g_near) HeapFree(GetProcessHeap(), 0, g_near); g_nearn = d->w + 16; g_near = (DWORD *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)g_nearn * 9 + 16); if (!g_near) { g_nearn = 0; return 0; } }
    st = (FPSTAT *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)bw * sizeof(FPSTAT));
    if (!st) return 0;
    memcpy(old, f, (size_t)n); memset(redo, 0, (size_t)bh);
    for (b = 0; b < bh; b++) {
        int e = (b << 4) + 16 < d->h ? (b << 4) + 16 : d->h;
        for (y = b << 4; y < e && !g_chg[y]; y++) ;
        if (y == e) continue;
        memset(st, 0, (size_t)bw * sizeof(FPSTAT));
        for (y = b << 4; y < e; y++) fp_look(row32_17(d, y, g_fline), d->w, st);
        for (x = 0; x < bw; x++) { f[b * bw + x] = (BYTE)((f[b * bw + x] & FP_PIC) | fp_kind(st + x)); if (d->whole == 1) for (y = 0; y < 8; y++) seen[y] |= st[x].set[y]; }
    }
    HeapFree(GetProcessHeap(), 0, st);
    fp_spread(f, old + n, bw, bh);
    if (d->whole == 1) d->whole = (BYTE)(many17(seen) ? 2 : 0);          /* a loaded picture (rex_CreateDIBitmap) */
    if (d->whole) whole17(f, bw, bh);
    for (b = 0; b < bh; b++) for (x = 0; x < bw && !redo[b]; x++) redo[b] = (BYTE)((f[b * bw + x] ^ old[b * bw + x]) & FP_PIC);
    for (b = 0; b < bh; b++) if (redo[b]) for (y = b << 4; y < (b << 4) + 16 && y < d->h; y++) g_chg[y] = 1;
    return anypic17(f, n);
}
static void syncfew17(RX17_DIB *d)
{
    int y, x, sel = 0, ylast = -1, bpb = d->bpp / 8, pic, chg, band = -1; const DWORD *up = NULL, *dn = NULL; DWORD n = d->fstride * (DWORD)d->h, used = ((DWORD)d->w * g_few.bpp + 7) / 8;
    if (!line17(d->w)) return;
    if (d->dc && r_SelectObject) {
        if (!g_spare) g_spare = CreateBitmap(1, 1, 1, 1, NULL);
        if (g_spare && r_SelectObject(d->dc, g_spare)) sel = 1;
    }
    if (d->gdi_drawn) {
        if (g_ftmpn < n) { if (g_ftmp) VirtualFree(g_ftmp, 0, MEM_RELEASE); g_ftmp = (BYTE *)VirtualAlloc(NULL, n, MEM_COMMIT, PAGE_READWRITE); g_ftmpn = g_ftmp ? n : 0; }
        if (g_ftmp && r_GetBitmapBits(d->bm, (LONG)n, g_ftmp) == (LONG)n) {
            for (y = 0; y < d->h; y++) {
                BYTE *g = g_ftmp + (DWORD)y * d->fstride, *q = d->few + (DWORD)y * d->fstride, *b, *s;
                if (!memcmp(g, q, used)) continue;                     /* GDI left the row alone */
                b = row17(d, d->bits, y); s = row17(d, d->shadow, y);
                for (x = 0; x < d->w; x++) {
                    BYTE v = FEWAT17(g, x);
                    if (v == FEWAT17(q, x)) continue;
                    if (memcmp(b + x * bpb, s + x * bpb, bpb)) continue; /* the program's pixel wins */
                    put32_17(b, d->bpp, x, g_few.pal[v]); put32_17(s, d->bpp, x, g_few.pal[v]);
                }
                memcpy(q, g, d->fstride);
            }
        }
        d->gdi_drawn = 0;
    }
    pic = pics17(d, &chg);
    for (y = 0; y < d->h && chg; y++) {
        BYTE *b = row17(d, d->bits, y), *s = row17(d, d->shadow, y), *q = d->few + (DWORD)y * d->fstride, *o = (BYTE *)(g_fline + d->w + 1); int k = y >> 4, bw = FP_BLOCKS(d->w);
        if (!g_chg[y]) continue;
        if (!pic || !anypic17(d->pics + k * bw, bw)) fewto17(row32_17(d, y, g_fline), o, d->w);
        else {
            if (band != k) {                            /* the rows around this band */
                band = k; up = k ? row32_17(d, (k << 4) - 1, g_near) : NULL; dn = (k << 4) + 16 < d->h ? row32_17(d, (k << 4) + 16, g_near + g_nearn) : NULL;
            }
            mixto17(row32_17(d, y, g_fline), up, dn, o, d->w, 0, y, d->pics + k * bw, bw, (BYTE *)(g_near + 2 * g_nearn));
        }
        if (memcmp(o, q, used)) { memcpy(q, o, used); ylast = y; }
        memcpy(s, b, d->stride);
    }
    if (ylast >= 0) r_SetBitmapBits(d->bm, (DWORD)(ylast + 1) * d->fstride, d->few);      /* (it writes from the top row on) */
    if (sel) r_SelectObject(d->dc, d->bm);
}
/* the same for a section of 16 or 256 colours: from byte to byte */
static void maptab17(const RX17_DIB *d)
{
    const RGBQUAD *q = ct17(d); int i, n = nct17(d);
    for (i = 0; i < 256; i++) d->map[i] = i < n ? near17(((DWORD)q[i].rgbRed << 16) | ((DWORD)q[i].rgbGreen << 8) | q[i].rgbBlue) : d->map[0];
    tab17(d);
    for (i = 0; i < 256; i++) d->map[256 + i] = g_few.bpp == 8 || i < 16 ? neari17(g_few.pal[i]) : 0;
}
static void syncidx17(RX17_DIB *d)
{
    int y, x, sel = 0, ylast = -1, pic, chg, band = -1; const DWORD *up = NULL, *dn = NULL; DWORD n = d->fstride * (DWORD)d->h, used = ((DWORD)d->w * g_few.bpp + 7) / 8;
    if (!line17(d->w)) return;
    if (d->dc && r_SelectObject) {
        if (!g_spare) g_spare = CreateBitmap(1, 1, 1, 1, NULL);
        if (g_spare && r_SelectObject(d->dc, g_spare)) sel = 1;
    }
    if (d->gdi_drawn) {
        if (g_ftmpn < n) { if (g_ftmp) VirtualFree(g_ftmp, 0, MEM_RELEASE); g_ftmp = (BYTE *)VirtualAlloc(NULL, n, MEM_COMMIT, PAGE_READWRITE); g_ftmpn = g_ftmp ? n : 0; }
        if (g_ftmp && r_GetBitmapBits(d->bm, (LONG)n, g_ftmp) == (LONG)n) {
            for (y = 0; y < d->h; y++) {
                BYTE *g = g_ftmp + (DWORD)y * d->fstride, *q = d->few + (DWORD)y * d->fstride, *b, *s;
                if (!memcmp(g, q, used)) continue;                     /* GDI left the row alone */
                b = row17(d, d->bits, y); s = row17(d, d->shadow, y);
                for (x = 0; x < d->w; x++) {
                    BYTE v = FEWAT17(g, x), i;
                    if (v == FEWAT17(q, x) || IDX17(b, d->bpp, x) != IDX17(s, d->bpp, x)) continue;      /* (the program's pixel wins) */
                    i = d->map[256 + v]; setidx17(b, d->bpp, x, i); setidx17(s, d->bpp, x, i);
                }
                memcpy(q, g, d->fstride);
            }
        }
        d->gdi_drawn = 0;
    }
    pic = pics17(d, &chg);                                 /* (a picture of 256 colours is one, too) */
    for (y = 0; y < d->h && chg; y++) {
        BYTE *b = row17(d, d->bits, y), *s = row17(d, d->shadow, y), *q = d->few + (DWORD)y * d->fstride, *o = (BYTE *)(g_fline + d->w + 1); int k = y >> 4, bw = FP_BLOCKS(d->w);
        if (!g_chg[y]) continue;
        if (pic && anypic17(d->pics + k * bw, bw)) {
            if (band != k) { band = k; up = k ? row32_17(d, (k << 4) - 1, g_near) : NULL; dn = (k << 4) + 16 < d->h ? row32_17(d, (k << 4) + 16, g_near + g_nearn) : NULL; }
            mixto17(row32_17(d, y, g_fline), up, dn, o, d->w, 0, y, d->pics + k * bw, bw, (BYTE *)(g_near + 2 * g_nearn));
        } else if (g_few.bpp == 8) for (x = 0; x < d->w; x++) o[x] = d->map[IDX17(b, d->bpp, x)];
        else for (x = 0; x < d->w; x++) { BYTE v = d->map[IDX17(b, d->bpp, x)]; if (x & 1) o[x >> 1] |= v; else o[x >> 1] = (BYTE)(v << 4); }
        if (memcmp(o, q, used)) { memcpy(q, o, used); ylast = y; }
        memcpy(s, b, d->stride);
    }
    if (ylast >= 0) r_SetBitmapBits(d->bm, (DWORD)(ylast + 1) * d->fstride, d->few);      /* (it writes from the top row on) */
    if (sel) r_SelectObject(d->dc, d->bm);
}
/* can this bitmap, made for this DIB, be kept in step that way? */
static void fewinit17(RX17_DIB *d, HBITMAP bm)
{
    typedef int (WINAPI *P_GO)(HGDIOBJ, int, void *); P_GO go = (P_GO)G17("GetObjectA"); BITMAP b; const BITMAPINFOHEADER *h = &d->bi->bmiHeader;
    if (h->biCompression != BI_RGB || !go || !fewfmt17()) return;
    memset(&b, 0, sizeof b);
    if (!go(bm, sizeof b, &b) || b.bmPlanes != 1 || b.bmBitsPixel != g_few.bpp || b.bmWidth != d->w || b.bmHeight != d->h || (DWORD)b.bmWidthBytes < ((DWORD)d->w * g_few.bpp + 7) / 8) return;
    d->fstride = (DWORD)b.bmWidthBytes;
    d->few = (BYTE *)VirtualAlloc(NULL, d->fstride * (DWORD)d->h, MEM_COMMIT, PAGE_READWRITE);
    if (d->few && r_GetBitmapBits(bm, (LONG)(d->fstride * (DWORD)d->h), d->few) != (LONG)(d->fstride * (DWORD)d->h)) { VirtualFree(d->few, 0, MEM_RELEASE); d->few = NULL; }
    if (d->few && d->bpp <= 8) {
        if ((d->map = (BYTE *)HeapAlloc(GetProcessHeap(), 0, 512)) != NULL) maptab17(d);
        else { VirtualFree(d->few, 0, MEM_RELEASE); d->few = NULL; }
    }
}
/* the same for REXSHIM's own work: all pixels of a bitmap compatible with the
 * screen, not selected into a DC, as 32-bit ones, the top row first.  0: not
 * a bitmap this is known for (GetDIBits / SetDIBits then) */
static BYTE *bmraw17(HBITMAP bm, int w, int h, DWORD *st)
{
    typedef int (WINAPI *P_GO)(HGDIOBJ, int, void *); P_GO go = (P_GO)G17("GetObjectA"); BITMAP b; DWORD n;
    if (host_cds17() || !go || !fewfmt17()) return NULL;
    memset(&b, 0, sizeof b);
    if (!go(bm, sizeof b, &b) || b.bmPlanes != 1 || b.bmBitsPixel != g_few.bpp || b.bmWidth != w || b.bmHeight < h) return NULL;
    *st = (DWORD)b.bmWidthBytes; n = *st * (DWORD)h;
    if (g_ftmpn < n) { if (g_ftmp) VirtualFree(g_ftmp, 0, MEM_RELEASE); g_ftmp = (BYTE *)VirtualAlloc(NULL, n, MEM_COMMIT, PAGE_READWRITE); g_ftmpn = g_ftmp ? n : 0; }
    return g_ftmp;
}
int rexsh_bm_get32(HBITMAP bm, int w, int h, DWORD *px)
{
    DWORD st, n; BYTE *t; int y, ok = 0;
    lock17();
    if ((t = bmraw17(bm, w, h, &st)) != NULL) {
        n = st * (DWORD)h;
        if (r_GetBitmapBits(bm, (LONG)n, t) == (LONG)n) { for (y = 0; y < h; y++) fewfrom17(t + (DWORD)y * st, px + (DWORD)y * (DWORD)w, w); ok = 1; }
    }
    unlock17();
    return ok;
}
int rexsh_bm_put32(HBITMAP bm, int w, int h, const DWORD *px)
{
    DWORD st, n; BYTE *t; int y, ok = 0;
    lock17();
    if ((t = bmraw17(bm, w, h, &st)) != NULL) {
        if (!mixall17((const BYTE *)px, (long)w * 4, w, h, t, st, 0, 0)) for (y = 0; y < h; y++) fewto17(px + (DWORD)y * (DWORD)w, t + (DWORD)y * st, w);
        n = st * (DWORD)h; ok = r_SetBitmapBits(bm, n, t) == (LONG)n;
    }
    unlock17();
    return ok;
}
int rexsh_dib_emul(void) { return host_cds17() == NULL; }
int rexsh_few_dc(HDC dc) { int r; if (host_cds17()) return 0; lock17(); r = fewfmt17() && defpal17(dc); unlock17(); return r; }

/* GDI+ fills the memory DC it hands out for a bitmap with an alpha channel
 * (GdipGetDC) with the colour 0x0C0B0D - Wine's from 11.0 on 0x0D0B0C - and
 * takes every pixel that still has it afterwards for "not drawn on".  A display of 256 colours or less makes
 * black of it, and black drawn over black cannot be told from nothing drawn
 * (measured on NT 3.1 with 16 colours: Windows Forms' check marks, radio
 * buttons and arrows, all drawn in black with DrawFrameControl, were not
 * there).  In the bitmap such a pixel is therefore dark magenta, a colour
 * controls are not drawn in; the program's own pixel keeps its value until
 * something else is drawn there. */
#define STAND17 STANDCOL17
static int fewcolours17(void)
{
    static int r = -1;
    if (r < 0) { HDC dc = GetDC(NULL); r = dc && GetDeviceCaps(dc, BITSPIXEL) * GetDeviceCaps(dc, PLANES) <= 8; ReleaseDC(NULL, dc); }
    return r;
}
static int haskey17(const RX17_DIB *d, int y)
{
    const DWORD *p = (const DWORD *)row17(d, d->bits, y); int x;
    for (x = 0; x < d->w; x++) if (ISKEY17(p[x])) return 1;
    return 0;
}

/* The program's pixels on their way to the bitmap.  SetDIBits writes into a bitmap that is selected in a DC only where that DC's
 * clip region lets it, and a bitmap taken out of the DC is still selected in the levels SaveDC has put away (measured natively on
 * NT 3.1: 4000 of 20000 pixels came with a region of 20 of 100 rows).  cairo draws every line of text between SaveDC and RestoreDC,
 * with a clip region: the white ground of a page never got into the bitmap, black text was drawn on black, and all but the first
 * line of it was missing (Lun3r; probe SECTEXT).  SetBitmapBits is not clipped: with saved levels the pixels go through a second
 * bitmap that is selected nowhere. */
typedef struct { HBITMAP to; BYTE *b; LONG n; } PUSH17;
static void pushto17(RX17_DIB *d, HDC sc, PUSH17 *p)
{
    BITMAP i, j; int lvl; HBITMAP t;
    p->to = d->bm; p->b = NULL;
    if (!d->dc || (lvl = SaveDC(d->dc)) == 0) return;
    RestoreDC(d->dc, -1);
    if (lvl < 2 || !GetObjectA(d->bm, sizeof i, &i)) return;
    t = i.bmPlanes * i.bmBitsPixel == 1 ? CreateBitmap(i.bmWidth, i.bmHeight, 1, 1, NULL) : CreateCompatibleBitmap(sc, i.bmWidth, i.bmHeight);
    if (!t) return;
    p->n = (LONG)i.bmWidthBytes * i.bmHeight * i.bmPlanes; p->b = (BYTE *)VirtualAlloc(NULL, (DWORD)p->n, MEM_COMMIT, PAGE_READWRITE);
    if (p->b && GetObjectA(t, sizeof j, &j) && j.bmWidthBytes == i.bmWidthBytes && j.bmPlanes == i.bmPlanes && j.bmBitsPixel == i.bmBitsPixel &&
        GetBitmapBits(d->bm, p->n, p->b) == p->n && SetBitmapBits(t, (DWORD)p->n, p->b)) p->to = t;
    else DeleteObject(t);
}
static void pushed17(RX17_DIB *d, PUSH17 *p)
{
    if (p->to != d->bm) { if (GetBitmapBits(p->to, p->n, p->b) == p->n) SetBitmapBits(d->bm, (DWORD)p->n, p->b); DeleteObject(p->to); }
    if (p->b) VirtualFree(p->b, 0, MEM_RELEASE);
}
/* sync17 for a section with masks of its own: the same merge by way of
 * 32-bit rows; gshadow holds the bitmap's form in those (w * h * 4 bytes) */
static void syncmask17(RX17_DIB *d)
{
    BITMAPINFO bh; DWORD *tmp, n = (DWORD)d->w * (DWORD)d->h * 4; HDC sc; int x, y, sel = 0, bpb = d->bpp / 8, first = d->h, last = -1;
    if (!d->gshadow && (d->gshadow = (BYTE *)VirtualAlloc(NULL, n, MEM_COMMIT, PAGE_READWRITE)) == NULL) return;
    tmp = (DWORD *)VirtualAlloc(NULL, n, MEM_COMMIT, PAGE_READWRITE);
    if (!tmp) return;
    memset(&bh, 0, sizeof bh);
    bh.bmiHeader.biSize = sizeof bh.bmiHeader; bh.bmiHeader.biWidth = d->w; bh.bmiHeader.biHeight = d->h; bh.bmiHeader.biPlanes = 1; bh.bmiHeader.biBitCount = 32;
    if (d->dc && r_SelectObject) {
        if (!g_spare) g_spare = CreateBitmap(1, 1, 1, 1, NULL);
        if (g_spare && r_SelectObject(d->dc, g_spare)) sel = 1;
    }
    sc = GetDC(NULL);
    if (d->gdi_drawn && d->gvalid && r_GetDIBits(sc, d->bm, 0, (UINT)d->h, tmp, &bh, DIB_RGB_COLORS) > 0) {
        for (y = 0; y < d->h; y++) {
            DWORD *g = tmp + (DWORD)(d->h - 1 - y) * d->w, *q = (DWORD *)d->gshadow + (DWORD)(d->h - 1 - y) * d->w; BYTE *b = row17(d, d->bits, y), *s = row17(d, d->shadow, y);
            if (!memcmp(g, q, (size_t)d->w * 4)) continue;
            for (x = 0; x < d->w; x++) {
                DWORD v;
                if (!((g[x] ^ q[x]) & 0xFFFFFFUL) || memcmp(b + x * bpb, s + x * bpb, bpb)) continue;   /* not drawn on, or the program's pixel wins */
                v = domask1_17(&d->k, g[x]);
                if (bpb == 4) ((DWORD *)b)[x] = ((DWORD *)s)[x] = v; else ((WORD *)b)[x] = ((WORD *)s)[x] = (WORD)v;
            }
            memcpy(q, g, (size_t)d->w * 4);
        }
    }
    d->gdi_drawn = 0;
    for (y = 0; y < d->h; y++) if (memcmp(row17(d, d->bits, y), row17(d, d->shadow, y), d->stride)) { if (y < first) first = y; last = y; }
    if (last >= first) {                                /* the rows first .. last: scan lines SCAN(last) .. SCAN(first) */
        for (y = first; y <= last; y++) {
            unmask17(&d->k, d->bpp, row17(d, d->bits, y), tmp + (DWORD)(last - y) * d->w, d->w);
            memcpy(row17(d, d->shadow, y), row17(d, d->bits, y), d->stride);
        }
        { PUSH17 pu; pushto17(d, sc, &pu); r_SetDIBits(sc, pu.to, SCAN(d, last), (UINT)(last - first + 1), tmp, &bh, DIB_RGB_COLORS); pushed17(d, &pu); }
        d->gvalid = r_GetDIBits(sc, d->bm, 0, (UINT)d->h, d->gshadow, &bh, DIB_RGB_COLORS) > 0;
    }
    ReleaseDC(NULL, sc);
    if (sel) r_SelectObject(d->dc, d->bm);
    VirtualFree(tmp, 0, MEM_RELEASE);
}

/* Bring buffer, shadow and bitmap into agreement.  Caller holds the lock. */
static void sync17(RX17_DIB *d)
{
    HDC sc; BITMAPINFO *bh, i32, *gh; BYTE *tmp = NULL, *line = NULL; int y, sel = 0, y0, pushed = 0, pal; DWORD gst, gsz; PUSH17 pu;
    if (!d || !d->bm || !d->bits) return;
    real17();
    if (!r_SetDIBits || !r_GetDIBits) return;
    if (d->raw) { syncraw17(d); return; }
    if (d->few) { if (d->map) syncidx17(d); else syncfew17(d); return; }
    if (d->mk == 2) { syncmask17(d); return; }
    bh = (BITMAPINFO *)HeapAlloc(GetProcessHeap(), 0, d->bisz + 16);
    if (!bh) return;
    hdr17(d, bh);
    /* What GDI has is read in the program's own format - or, where that has a
     * colour table, in 32 bits (gh; rows of gst bytes) and looked up in the
     * program's.  GetDIBits for 1 to 8 bits gives numbers in a table of its
     * own, and writes all of it after the header, on NT 3.1 256 entries
     * however few the header has (measured: Winamp's visualisation names 24;
     * the rest went over the end of the block, and the next HeapAlloc of the
     * program faulted for ever). */
    pal = d->bpp <= 8; gh = bh; gst = d->stride;
    if (pal) {
        memset(&i32, 0, sizeof i32); gh = &i32; gst = (DWORD)d->w * 4; tab17(d);
        i32.bmiHeader.biSize = sizeof(BITMAPINFOHEADER); i32.bmiHeader.biWidth = d->w; i32.bmiHeader.biHeight = d->h; i32.bmiHeader.biPlanes = 1; i32.bmiHeader.biBitCount = 32;
    }
    gsz = gst * (DWORD)d->h;
    /* GetDIBits / SetDIBits want the bitmap out of any DC */
    if (d->dc && r_SelectObject) {
        if (!g_spare) g_spare = CreateBitmap(1, 1, 1, 1, NULL);
        if (g_spare && r_SelectObject(d->dc, g_spare)) sel = 1;
    }
    sc = GetDC(NULL);
    if (d->gdi_drawn) {
        /* what GDI has now, bottom-up, in the program's format */
        tmp = (BYTE *)VirtualAlloc(NULL, gsz ? gsz : 4, MEM_COMMIT, PAGE_READWRITE);
        if (tmp && r_GetDIBits(sc, d->bm, 0, (UINT)d->h, tmp, gh, DIB_RGB_COLORS) > 0) {
            for (y = 0; y < d->h; y++) {
                BYTE *b = row17(d, d->bits, y), *s = row17(d, d->shadow, y);
                BYTE *g = tmp + (DWORD)(d->h - 1 - y) * gst;
                /* what GDI drew is what differs from the bitmap's own last
                 * form (gshadow): a bitmap of fewer colours than the program's
                 * holds every pixel a little differently, and against shadow
                 * each pixel looked drawn on - its alpha and true colour were
                 * lost at the first GDI call (measured on NT 3.1 with 16
                 * colours: ReactOS's 32-bit toolbar images, alpha gone) */
                BYTE *gs = d->gvalid ? d->gshadow + (DWORD)(d->h - 1 - y) * gst : pal ? NULL : s;
                if (gs && !memcmp(g, gs, gst)) continue;           /* GDI left the row alone */
                if (pal) {
                    const DWORD *gp = (const DWORD *)g, *gq = (const DWORD *)gs; int x; BYTE v;
                    for (x = 0; x < d->w; x++) {
                        if ((gq && !((gp[x] ^ gq[x]) & 0x00FFFFFFUL)) || (v = IDX17(b, d->bpp, x)) != IDX17(s, d->bpp, x)) continue;      /* (the program's pixel wins) */
                        if (!gq && v < nct17(d) && ((DWORD)ct17(d)[v].rgbRed << 16 | (DWORD)ct17(d)[v].rgbGreen << 8 | ct17(d)[v].rgbBlue) == (gp[x] & 0x00FFFFFFUL)) continue;
                        v = neari17(gp[x]); setidx17(b, d->bpp, x, v); setidx17(s, d->bpp, x, v);
                    }
                } else if (d->bpp == 32) {
                    DWORD *bp = (DWORD *)b, *sp = (DWORD *)s, *gp = (DWORD *)g, *gq = (DWORD *)gs; int x;
                    for (x = 0; x < d->w; x++) {
                        if (bp[x] != sp[x]) continue;               /* the program's pixel wins */
                        if ((gp[x] ^ gq[x]) & 0x00FFFFFFUL) { bp[x] = gp[x] & 0x00FFFFFFUL; sp[x] = bp[x]; }
                    }
                } else if (!memcmp(b, s, d->stride)) {
                    memcpy(b, g, d->stride); memcpy(s, g, d->stride);
                }
            }
        }
        if (tmp) {
            if (!d->gshadow) d->gshadow = (BYTE *)VirtualAlloc(NULL, gsz ? gsz : 4, MEM_COMMIT, PAGE_READWRITE);
            if (d->gshadow) { memcpy(d->gshadow, tmp, gsz); d->gvalid = 1; }
        }
        d->gdi_drawn = 0;
    }
    /* rows the program changed: to the bitmap, in runs */
    y0 = -1; pushed = 0;
    for (y = 0; y <= d->h; y++) {
        int diff = y < d->h && memcmp(row17(d, d->bits, y), row17(d, d->shadow, y), d->stride) != 0;
        if (diff && y0 < 0) y0 = y;
        if (!diff && y0 >= 0) {
            int n = y - y0, k, key = 0;
            if (!pushed) pushto17(d, sc, &pu);
            if (d->bpp == 32 && fewcolours17()) for (k = y0; k < y && !key; k++) key = haskey17(d, k);
            /* the run y0 .. y-1 (top to bottom) is scan lines SCAN(y-1) .. SCAN(y0) */
            if (d->topdown || key) {
                if (!line) line = (BYTE *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)d->stride * 64);
                if (line) {
                    int done = 0;
                    while (done < n) {
                        int c = n - done > 64 ? 64 : n - done;
                        /* bottom-up chunk: last buffer rows first */
                        for (k = 0; k < c; k++) {
                            DWORD *q = (DWORD *)(line + (DWORD)k * d->stride); int x;
                            memcpy(q, row17(d, d->bits, y - 1 - done - k), d->stride);
                            if (key) for (x = 0; x < d->w; x++) if (ISKEY17(q[x])) q[x] = STAND17;
                        }
                        r_SetDIBits(sc, pu.to, SCAN(d, y - 1 - done), (UINT)c, line, bh, DIB_RGB_COLORS);
                        done += c;
                    }
                }
            } else {
                r_SetDIBits(sc, pu.to, SCAN(d, y - 1), (UINT)n, row17(d, d->bits, y - 1), bh, DIB_RGB_COLORS);
            }
            for (k = y0; k < y; k++) memcpy(row17(d, d->shadow, k), row17(d, d->bits, k), d->stride);
            y0 = -1; pushed = 1;
        }
    }
    if (pushed) pushed17(d, &pu);
    if (pushed) {                                      /* the bitmap's own form of what it now holds */
        if (!d->gshadow) d->gshadow = (BYTE *)VirtualAlloc(NULL, gsz ? gsz : 4, MEM_COMMIT, PAGE_READWRITE);
        d->gvalid = d->gshadow && r_GetDIBits(sc, d->bm, 0, (UINT)d->h, d->gshadow, gh, DIB_RGB_COLORS) > 0;
    }
    ReleaseDC(NULL, sc);
    if (sel) r_SelectObject(d->dc, d->bm);
    if (tmp) VirtualFree(tmp, 0, MEM_RELEASE);
    if (line) HeapFree(GetProcessHeap(), 0, line);
    HeapFree(GetProcessHeap(), 0, bh);
}

/* before a call that draws on dc (and maybe reads from src) */
static RX17_DIB *pre17(HDC dc, HDC src)
{
    RX17_DIB *d, *s;
    if (!g_n) return NULL;
    lock17();
    d = by_dc(dc); s = src ? by_dc(src) : NULL;
    if (s && s != d) sync17(s);
    if (d) sync17(d);
    unlock17();
    return d;
}
/* after it: GDI output is pending; small bitmaps are read back at once */
static void post17(RX17_DIB *d)
{
    if (!d) return;
    lock17();
    if (d->bm) {
        d->gdi_drawn = 1;
        if ((DWORD)d->w * (DWORD)d->h <= 128UL * 128UL) sync17(d);
    }
    unlock17();
}
/* is the DC's bitmap (or bm) one of these sections?  GDI's own GetObject says of it what stands behind it, a bitmap of the display's
 * format: a picture given to a 32-bit section was brought to 16 colours there and went past the section (NT 3.1: every
 * toolbar with the standard pictures of the common controls was empty; probe ALFTST) */
int rexsh_is_section(HDC dc, HBITMAP bm) { int r; if (!g_n) return 0; lock17(); r = dc ? by_dc(dc) != NULL : by_bm(bm) != NULL; unlock17(); return r; }
/* for REXSHIM's own drawing shims (DrawEdge, DrawFrameControl, ...) */
void *rexsh_dib_pre(HDC dc) { return pre17(dc, NULL); }
void rexsh_dib_post(void *d) { post17((RX17_DIB *)d); }

/* The clip box of a DC whose clip region is no more than a rectangle: 1.  It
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
/* Every change of a DC's coordinates or clipping counts here (the C*
 * wrappers below); what plain17 found out about a DC holds until the next. */
static volatile LONG g_dcgen = 1;
void rexsh_dc_changed(void) { InterlockedIncrement(&g_dcgen); }      /* (SetWorldTransform, ModifyWorldTransform: shimapi27.c) */
/* Can a call that draws whole pixels on this DC be done in the program's own
 * pixels, without GDI?  Its coordinates must be the bitmap's, moved at most
 * (pdx, pdy), and its clip region no more than a rectangle (*c, in the DC's
 * coordinates; NULL = the DC is only read, clipping does not count) - or,
 * for a caller that says RGN17, any: it goes through NCLIP17 / CLIP17.  The
 * caller holds the lock. */
#define RGN17 0x100
#define NCLIP17(d) ((d)->pstate == 3 ? (d)->nrg : 1)
#define CLIP17(d, i) ((d)->pstate == 3 ? (const RECT *)(d)->rg->Buffer + (i) : &(d)->pclip)
#define plain17(dc, c) plainx17(dc, c, 4)              /* (of two colours: only where that is enough, a DC's text and background colour count there) */
static RX17_DIB *plainx17(HDC dc, RECT *c, int least)
{
    RX17_DIB *d = by_dc(dc);
    if (!d || d->bpp < (least & 255) || !d->bits || (d->bpp != 24 && d->bi->bmiHeader.biCompression != BI_RGB)) return NULL;
    if (d->pdc != dc || d->pgen != g_dcgen) {
        POINT w, v; XFORM m;
        d->pdc = dc; d->pgen = g_dcgen; d->pstate = 0;
        if (d->rg) { HeapFree(GetProcessHeap(), 0, d->rg); d->rg = NULL; }
        if (GetMapMode(dc) == MM_TEXT && GetWindowOrgEx(dc, &w) && GetViewportOrgEx(dc, &v) &&
            (!GetWorldTransform(dc, &m) || (m.eM11 == 1.0f && m.eM22 == 1.0f && m.eM12 == 0.0f && m.eM21 == 0.0f && m.eDx == 0.0f && m.eDy == 0.0f))) {
            int t = clip17(dc, &d->pclip);
            d->pdx = (int)(v.x - w.x); d->pdy = (int)(v.y - w.y); d->pstate = 1;
            if (t == 2) { if (region17(d)) d->pstate = 3; }
            else if (t) {
                RECT b; SetRect(&b, -d->pdx, -d->pdy, d->w - d->pdx, d->h - d->pdy);
                if (!IntersectRect(&d->pclip, &d->pclip, &b)) SetRectEmpty(&d->pclip);
                d->pstate = 2;
            }
        }
    }
    if (d->pstate < (c ? 2 : 1) || (c && d->pstate == 3 && !(least & RGN17))) return NULL;
    if (c) *c = d->pclip;                              /* (of a region: its box) */
    if (d->gdi_drawn) sync17(d);                       /* what GDI drew there before */
    if (d->bpp <= 8 && c) tab17(d);                    /* (it is drawn on: put32_17 looks among its colours) */
    return d;
}
/* the pixel at (x, y) of the DC's coordinates; the row it is in (of 16
 * colours two are in a byte: pixel x + pdx of that) */
#define AT17(d, x, y) (row17(d, (d)->bits, (y) + (d)->pdy) + ((x) + (d)->pdx) * ((d)->bpp / 8))
#define LN17(d, y) row17(d, (d)->bits, (y) + (d)->pdy)
/* clip rectangle i of d, no larger than the bitmap */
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
static int cut17(const RECT *c, int *x, int *y, int *w, int *h, int *sx, int *sy)
{
    if (*x < c->left) { *sx += c->left - *x; *w -= c->left - *x; *x = c->left; }
    if (*y < c->top) { *sy += c->top - *y; *h -= c->top - *y; *y = c->top; }
    if (*x + *w > c->right) *w = c->right - *x;
    if (*y + *h > c->bottom) *h = c->bottom - *y;
    return *w > 0 && *h > 0;
}
static int sect17(const RECT *c, int *x, int *y, int *w, int *h) { int a = 0, b = 0; return cut17(c, x, y, w, h, &a, &b); }
/* for AlphaBlend (shimapi12.c): the pixels of a 32-bit section drawn on in place */
int rexsh_dib_direct(HDC dc, RECT *c, BYTE **bits, int *h, DWORD *stride, int *topdown)
{
    RX17_DIB *d; int ok = 0;
    if (!g_n) return 0;
    lock17();
    d = plain17(dc, c);
    if (d && d->bpp == 32) {                           /* so that the caller can count in the DC's coordinates */
        *bits = d->bits + d->pdx * 4 + (d->topdown ? (long)d->stride : -(long)d->stride) * d->pdy; *h = d->h; *stride = d->stride; *topdown = d->topdown; ok = 1;
    }
    unlock17();
    return ok;
}

/* A rectangle of a section, in dc's coordinates, as 32-bit pixels, the top row
 * first (0 where there is no bitmap), or such pixels back into it, clipped as
 * dc says - also to a region of many rectangles (GDI+ clips to the outline of
 * what it fills: every filled shape in a 32-bit buffer was lost, GPTEST row 3).
 * 0 = not a section, or one GDI has to draw on */
int rexsh_dib_rows(HDC dc, int x, int y, int w, int h, DWORD *px, int put)
{
    RX17_DIB *d; RECT c; int k, i, n, ow = w, ok = 0;
    if (!g_n || w <= 0 || h <= 0) return 0;
    lock17();
    if ((d = plainx17(dc, put ? &c : NULL, 4 | RGN17)) != NULL && line17(d->w)) {
        ok = 1;
        if (!put) { SetRect(&c, -d->pdx, -d->pdy, d->w - d->pdx, d->h - d->pdy); if (x < c.left || y < c.top || x + w > c.right || y + h > c.bottom) memset(px, 0, (size_t)w * h * 4); }
        for (n = put ? NCLIP17(d) : 1; n-- > 0; ) {
            int X = x, Y = y, W = w, H = h, sx = 0, sy = 0;
            if (put) c = edge17(d, n);
            if (cut17(&c, &X, &Y, &W, &H, &sx, &sy)) for (k = 0; k < H; k++) {
                DWORD *q = px + (long)(sy + k) * ow + sx;
                if (!put) memcpy(q, row32_17(d, Y + k + d->pdy, g_fline) + X + d->pdx, (size_t)W * 4);
                else if (d->bpp == 32) memcpy(AT17(d, X, Y + k), q, (size_t)W * 4);
                else { BYTE *o = LN17(d, Y + k); for (i = 0; i < W; i++) put32_17(o, d->bpp, X + d->pdx + i, q[i]); }
            }
        }
    }
    unlock17();
    return ok;
}
/* a rectangle from a memory DC's coordinates to its bitmap's (reading only) */
void rexsh_dib_lp(HDC dc, int *x, int *y, int *w, int *h)
{
    RX17_DIB *d; POINT p[2];
    if (g_n) {
        lock17();
        d = plain17(dc, NULL);
        if (d) { *x += d->pdx; *y += d->pdy; }
        unlock17();
        if (d) return;
    }
    p[0].x = *x; p[0].y = *y; p[1].x = *x + *w; p[1].y = *y + *h;
    if (LPtoDP(dc, p, 2) && p[1].x > p[0].x && p[1].y > p[0].y) { *x = (int)p[0].x; *y = (int)p[0].y; *w = (int)(p[1].x - p[0].x); *h = (int)(p[1].y - p[0].y); }
}
/* for the layered-window emulation (shimapi28.c): the program's pixels of
 * the DIB section selected into dc, brought up to date; 0 = none kept here */
int rexsh_dib_bits(HDC dc, BYTE **bits, int *w, int *h, int *bpp, DWORD *stride, int *topdown)
{
    RX17_DIB *d; int ok = 0;
    if (!g_n) return 0;
    lock17();
    d = by_dc(dc);
    if (d) {
        sync17(d);
        *bits = d->bits; *w = d->w; *h = d->h; *bpp = d->bpp; *stride = d->stride; *topdown = d->topdown;
        ok = 1;
    }
    unlock17();
    return ok;
}

/* ------------------------------------------------------------------------ */
/*  CreateDIBSection and the object functions                               */
/* ------------------------------------------------------------------------ */
/* A new section on 95, 98 and ME: Windows NT gives it cleared memory; 9x takes
 * small ones from a heap as they are (measured on 98 with src/test/dibzero.c: 200 of
 * 200 up to 48x48 pixels of 32 bits, none from 64x64 on).  Libraries count on
 * cleared ones (cairo draws a small picture with an alpha channel straight into
 * it): coloured dots around the close button of Pale Moon's tabs. */
static void clear9x17(const BITMAPINFO *bi, void *bits)
{
    const BITMAPCOREHEADER *c = (const BITMAPCOREHEADER *)bi; LONG w, h, n; WORD bc;
    if (bi->bmiHeader.biSize == sizeof *c) w = c->bcWidth, h = c->bcHeight, bc = c->bcBitCount;
    else w = bi->bmiHeader.biWidth, h = bi->bmiHeader.biHeight, bc = bi->bmiHeader.biBitCount;
    if (h < 0) h = -h;
    if (w <= 0 || h <= 0 || w > 0x80000 || h > 0x10000) return;
    n = (w * bc + 31) / 32 * 4;
    if (n > 0 && n <= 0x10000 / h) memset(bits, 0, (size_t)(n * h));      /* (larger ones are pages of their own) */
}
REXAPI HBITMAP WINAPI rex_CreateDIBSection(HDC dc, const BITMAPINFO *bi, UINT use, void **bits, HANDLE sec, DWORD off)
{
    typedef HBITMAP (WINAPI *P)(HDC, const BITMAPINFO *, UINT, void **, HANDLE, DWORD);
    P n = (P)host_cds17();
    const BITMAPINFOHEADER *h; DWORD stride, size, ncol, bisz, full; BYTE *mem, *base = NULL; HBITMAP bm = NULL;
    HDC sc; int i, hh, mapped = 0, mk; RX17_DIB *d = NULL; MASK17 k;
    if (n) { BF17 b; const BITMAPINFO *q = bi ? short17(bi, use, &b) : NULL;
        bm = n(dc, q ? q : bi, use, bits, sec, off);
        if (bm && !sec && bits && *bits && (GetVersion() & 0x80000000UL)) clear9x17(bi, *bits);
        return bm;
    }
    GTR("CreateDIBSection", NULL, NULL, 3, dc);
    if (bits) *bits = NULL;
    if (!bi || bi->bmiHeader.biSize < sizeof(BITMAPINFOHEADER) || use != DIB_RGB_COLORS ||
        bi->bmiHeader.biWidth <= 0 || bi->bmiHeader.biHeight == 0 ||
        (bi->bmiHeader.biCompression != BI_RGB && bi->bmiHeader.biCompression != BI_BITFIELDS) || (mk = mask17(bi, &k)) < 0) {
        SetLastError(ERROR_INVALID_PARAMETER); return NULL;
    }
    h = &bi->bmiHeader;
    hh = h->biHeight < 0 ? -h->biHeight : h->biHeight;
    stride = ((DWORD)h->biWidth * h->biBitCount + 31) / 32 * 4;
    size = stride * (DWORD)hh;
    /* (colours used: at most what the depth can have, and nothing above 256
     * colours, where Windows does not look at it - measured: GDI+ leaves the
     * field of its 32-bit hatch patterns unset, and the header was copied
     * together with a megabyte of the stack behind it) */
    ncol = h->biBitCount <= 8 ? (h->biClrUsed && h->biClrUsed < (1UL << h->biBitCount) ? h->biClrUsed : 1UL << h->biBitCount) : 0;
    if (h->biCompression == BI_BITFIELDS && ncol < 3) ncol = 3;
    bisz = h->biSize + ncol * 4;
    full = h->biBitCount <= 8 ? h->biSize + (4UL << h->biBitCount) : bisz;     /* (a colour table is whole: the colours not given are black) */
    if (sec) {
        /* the caller's file mapping: its view is the pixel buffer */
        DWORD al = off & 0xFFFFUL;
        base = (BYTE *)MapViewOfFile(sec, FILE_MAP_WRITE, 0, off - al, size + al);
        if (!base) return NULL;
        mem = base + al; mapped = 1;
    } else {
        mem = (BYTE *)VirtualAlloc(NULL, size ? size : 4, MEM_COMMIT, PAGE_READWRITE);
        if (!mem) return NULL;
    }
    /* a bitmap in the program's own depth where the system can draw on one
     * (no colour loss going back and forth), else one in the screen's.
     * "The screen's" is asked of the screen, never of the caller's DC: that
     * is usually a memory DC made a moment ago for this very bitmap (cairo,
     * Qt), it still holds its 1 x 1 monochrome bitmap, and a bitmap
     * compatible with it is monochrome - native widgets then came out in
     * black and white, and on NT 3.1 a coloured brush on such a bitmap can
     * end the program (docs/NT31-NOTES.md). */
    (void)dc;
    sc = GetDC(NULL);
    if (h->biBitCount >= 16) bm = CreateBitmap(h->biWidth, hh, 1, h->biBitCount == 16 ? 16 : (h->biBitCount == 24 ? 24 : 32), NULL);
    if (bm) {
        HDC m = CreateCompatibleDC(sc); HGDIOBJ o = NULL;
        real17();
        if (m && r_SelectObject) o = r_SelectObject(m, bm);
        if (o && r_SelectObject) r_SelectObject(m, o);
        if (m) DeleteDC(m);
        if (!o) { DeleteObject(bm); bm = NULL; }
    }
    if (!bm) bm = CreateCompatibleBitmap(sc, h->biWidth, hh);
    ReleaseDC(NULL, sc);
    if (bm) {
        lock17();
        for (i = 0; i < RX17_MAX; i++) if (!g_d[i].bm) { d = &g_d[i]; if (i >= g_hi) g_hi = i + 1; break; }
        if (d) {
            memset(d, 0, sizeof *d);
            d->bi = (BITMAPINFO *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, full + 16);
            d->shadow = (BYTE *)VirtualAlloc(NULL, size ? size : 4, MEM_COMMIT, PAGE_READWRITE);
            if (d->bi && d->shadow) {
                memcpy(d->bi, bi, bisz);
                d->bi->bmiHeader.biClrUsed = h->biBitCount > 8 ? 0 : 1UL << h->biBitCount;
                d->bits = mem; d->bisz = full; d->stride = stride; d->size = size;
                d->w = h->biWidth; d->h = hh; d->bpp = h->biBitCount; d->topdown = h->biHeight < 0;
                d->mapped = mapped; d->mapbase = base; d->mk = mk;
                if (mk == 1) d->bi->bmiHeader.biCompression = BI_RGB; else if (mk == 2) d->k = k;
                if (d->bpp == 32 && mk != 2) d->raw = rawprobe17(bm, d->w, d->h);
                /* make every row of the shadow differ once: the first
                 * synchronisation sends the whole buffer to the bitmap */
                if (!d->raw) fewinit17(d, bm);
                memcpy(d->shadow, mem, size);
                { int y; for (y = 0; y < d->h; y++) row17(d, d->shadow, y)[0] = (BYTE)~row17(d, d->bits, y)[0]; }
                d->bm = bm;
                InterlockedIncrement((LONG *)&g_n);
                sync17(d);
            } else {
                if (d->bi) HeapFree(GetProcessHeap(), 0, d->bi);
                if (d->shadow) VirtualFree(d->shadow, 0, MEM_RELEASE);
                memset(d, 0, sizeof *d); d = NULL;
            }
        }
        unlock17();
    }
    if (!bm || !d) {
        if (bm) DeleteObject(bm);
        if (mapped) UnmapViewOfFile(base); else VirtualFree(mem, 0, MEM_RELEASE);
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return NULL;
    }
    if (bits) *bits = mem;
    return bm;
}

static void free17(RX17_DIB *d)
{
    if (d->mapped) UnmapViewOfFile(d->mapbase);
    else if (d->bits) VirtualFree(d->bits, 0, MEM_RELEASE);
    if (d->shadow) VirtualFree(d->shadow, 0, MEM_RELEASE);
    if (d->gshadow) VirtualFree(d->gshadow, 0, MEM_RELEASE);
    if (d->few) VirtualFree(d->few, 0, MEM_RELEASE);
    if (d->rg) HeapFree(GetProcessHeap(), 0, d->rg);
    if (d->map) HeapFree(GetProcessHeap(), 0, d->map);
    if (d->pics) HeapFree(GetProcessHeap(), 0, d->pics);
    if (d->bi) HeapFree(GetProcessHeap(), 0, d->bi);
    memset(d, 0, sizeof *d);
    InterlockedDecrement((LONG *)&g_n);
}

HGDIOBJ rexsh_dcobj_pre(HDC dc, HGDIOBJ o, int *done);     /* shimapi81.c: DC_BRUSH / DC_PEN */
HGDIOBJ rexsh_dcobj_post(HDC dc, HGDIOBJ old);
static BOOL (WINAPI *r_DeleteObject)(HGDIOBJ);
/* the DC is gone from a DIB section the program had deleted */
static void lazy17(RX17_DIB *d)
{
    HBITMAP b = d->bm;
    free17(d);
    if (r_DeleteObject) r_DeleteObject(b);
}
REXAPI HGDIOBJ WINAPI rex_SelectObject(HDC dc, HGDIOBJ o)
{
    HGDIOBJ prev; RX17_DIB *in, *out; int done;
    real17();
    if (!r_SelectObject) return NULL;
    prev = rexsh_dcobj_pre(dc, o, &done);
    if (done) return prev;
    if (!g_n) return rexsh_dcobj_post(dc, r_SelectObject(dc, o));
    lock17();
    in = by_bm(o);
    out = by_dc(dc);
    prev = r_SelectObject(dc, o);
    if (prev && in) {                                /* a DIB section went into dc */
        if (out && out != in) out->dc = NULL;
        in->dc = dc;
    } else if (prev && out && prev == (HGDIOBJ)out->bm && o != (HGDIOBJ)out->bm) {
        out->dc = NULL;                              /* another bitmap replaced it */
    }
    if (out && !out->dc && out->lazy) lazy17(out);
    unlock17();
    return rexsh_dcobj_post(dc, prev);
}
void rexsh_font_gone(HGDIOBJ o);                         /* shimapi18.c */
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
static int asked17(HGDIOBJ b, COLORREF *c, int drop);
int rexsh_is_stock(HGDIOBJ o);                            /* shimapi81.c */
void rexsh_brush_goes(HGDIOBJ o);                                    /* shimapi474.c */
REXAPI BOOL WINAPI rex_DeleteObject(HGDIOBJ o)
{
    typedef BOOL (WINAPI *P)(HGDIOBJ);
    BOOL ok; RX17_DIB *d;
    if (!r_DeleteObject) r_DeleteObject = (P)G17("DeleteObject");
    if (!r_DeleteObject) return FALSE;
    if (rexsh_is_stock(o)) return TRUE;                       /* nobody deletes a stock object */
    {   /* REX_TRACE_FONT=1: who deletes a font (a program whose texts turn into the System font) */
        static int tr = -1; char v[4]; if (tr < 0) tr = GetEnvironmentVariableA("REX_TRACE_FONT", v, sizeof v) > 0;
        if (tr && GetObjectType(o) == OBJ_FONT) {
            const void *ra = ((void *const *)&o)[-1]; MEMORY_BASIC_INFORMATION mb; char w[MAX_PATH + 60]; LOGFONTA l; w[0] = 0;
            memset(&l, 0, sizeof l); GetObjectA(o, sizeof l, &l);
            if (VirtualQuery(ra, &mb, sizeof mb) && mb.AllocationBase) GetModuleFileNameA((HMODULE)mb.AllocationBase, w, MAX_PATH);
            wsprintfA(w + lstrlenA(w), " %s %ld weight %ld", l.lfFaceName, l.lfHeight, l.lfWeight);
            rexsh_trace("font deleted by", w, (DWORD)(ULONG_PTR)o, (DWORD)(ULONG_PTR)ra);
        }
    }
    asked17(o, NULL, 1);
    rexsh_brush_goes(o);                                 /* (a window class had it) */
    if (o == (HGDIOBJ)g_brh) g_brh = NULL;               /* (solid17: its number may come back with another colour) */
    rexsh_font_gone(o);
    /* a bitmap still selected into a DC: DeleteObject answers TRUE, the DC
     * keeps drawing from it, and it goes with the DC or when another bitmap
     * takes its place (measured on NT 3.1 with its own bitmaps; the same up
     * to XP).  The stand-in takes its bitmap out of the DC now and then, so
     * the system must not know yet (ReactOS's image list draws a disabled
     * toolbar image from a DIB section it has deleted that way: refusing it
     * left one behind for every drawing, until none could be made) */
    if (g_n) {
        int sel;
        lock17();
        d = by_bm(o);
        sel = d && d->dc;
        if (sel) d->lazy = 1;
        unlock17();
        if (sel) return TRUE;
    }
    ok = r_DeleteObject(o);
    if (ok && g_n) {
        lock17();
        d = by_bm(o);
        if (d) free17(d);
        unlock17();
    }
    return ok;
}
void rexsh_dc_gone(HDC dc);                                          /* shimapi81.c */
REXAPI BOOL WINAPI rex_DeleteDC(HDC dc)
{
    typedef BOOL (WINAPI *P)(HDC);
    static P r; RX17_DIB *d = NULL; BOOL ok;
    if (!r) r = (P)G17("DeleteDC");
    if (!r) return FALSE;
    if (g_n) {
        lock17();
        d = by_dc(dc);
        if (d) { if (!d->lazy) sync17(d); d->dc = NULL; }
        if (d && !d->lazy) d = NULL;
        unlock17();
    }
    InterlockedIncrement(&g_dcgen);
    ok = r(dc);
    if (ok) rexsh_dc_gone(dc);
    if (d) { lock17(); lazy17(d); unlock17(); }
    return ok;
}
REXAPI BOOL WINAPI rex_GdiFlush(void)
{
    typedef BOOL (WINAPI *P)(void);
    static P r; BOOL ok; int i;
    if (!r) r = (P)G17("GdiFlush");
    ok = r ? r() : TRUE;
    if (g_n) {
        lock17();
        for (i = 0; i < g_hi; i++) if (g_d[i].bm && g_d[i].gdi_drawn) sync17(&g_d[i]);
        unlock17();
    }
    return ok;
}
/* GetObject: a DIB section answers with its own format and bits pointer */
static int asked17(HGDIOBJ b, COLORREF *c, int drop);
static int getobj17(HGDIOBJ o, int cb, void *out, int wide)
{
    typedef int (WINAPI *P)(HGDIOBJ, int, void *);
    static P ra, rw; RX17_DIB *d; int n;
    if (!ra) ra = (P)G17("GetObjectA");
    if (!rw) rw = (P)G17("GetObjectW");
    if (g_n && (d = by_bm(o)) != NULL) {
        DIBSECTION ds;
        if (!out) return sizeof(DIBSECTION);
        lock17(); sync17(d); unlock17();
        memset(&ds, 0, sizeof ds);
        ds.dsBm.bmWidth = d->w; ds.dsBm.bmHeight = d->h; ds.dsBm.bmWidthBytes = (LONG)d->stride;
        ds.dsBm.bmPlanes = 1; ds.dsBm.bmBitsPixel = (WORD)d->bpp; ds.dsBm.bmBits = d->bits;
        memcpy(&ds.dsBmih, &d->bi->bmiHeader, sizeof(BITMAPINFOHEADER));
        ds.dsBmih.biSize = sizeof(BITMAPINFOHEADER); ds.dsBmih.biSizeImage = d->size;
        if (d->mk) ds.dsBmih.biCompression = BI_BITFIELDS;
        if (d->mk == 2) memcpy(ds.dsBitfields, masks17(d->bi), 12);
        else if (d->bpp == 16) { ds.dsBitfields[0] = 0x7C00; ds.dsBitfields[1] = 0x03E0; ds.dsBitfields[2] = 0x001F; }
        else if (d->bpp >= 24) { ds.dsBitfields[0] = 0xFF0000; ds.dsBitfields[1] = 0x00FF00; ds.dsBitfields[2] = 0x0000FF; }
        n = cb >= (int)sizeof(DIBSECTION) ? (int)sizeof(DIBSECTION) : (cb >= (int)sizeof(BITMAP) ? (int)sizeof(BITMAP) : 0);
        if (n) memcpy(out, &ds, n);
        return n;
    }
    n = wide ? rw ? rw(o, cb, out) : 0 : ra ? ra(o, cb, out) : 0;
    if (n == sizeof(DIBSECTION) && out && ((DIBSECTION *)out)->dsBmih.biCompression == BI_BITFIELDS) {
        /* NT 3.51 says "with masks" of each section of 16 and 32 bits, and masks of 0 where there are none (GOBTST).
         * Delphi's TBitmap takes such a one for another format, makes it again in each WM_PAINT and asks for the next:
         * Inno Setup 6.7's pages never got to paint their buttons and texts. */
        DIBSECTION *s = (DIBSECTION *)out; DWORD *m = s->dsBitfields;
        if (!(m[0] | m[1] | m[2])) { s->dsBmih.biCompression = BI_RGB; if (s->dsBmih.biBitCount == 16) { m[0] = 0x7C00; m[1] = 0x03E0; m[2] = 0x001F; } else { m[0] = 0xFF0000; m[1] = 0x00FF00; m[2] = 0x0000FF; } }
    }
    if (n == sizeof(LOGBRUSH) && out && ((LOGBRUSH *)out)->lbStyle == BS_SOLID) asked17(o, &((LOGBRUSH *)out)->lbColor, 0);      /* (a brush: the colour it was made with) */
    return n;
}
REXAPI int WINAPI rex_GetObjectA(HGDIOBJ o, int cb, void *out) { return getobj17(o, cb, out, 0); }
/* ReactOS's image list (RXCOMCTL.DLL) makes the alpha channel of a 32-bit
 * list from the mask only for images that come in 32 bits - what a bitmap
 * compatible with the screen is today.  Images from one of fewer colours, or
 * from a 24-bit DIB section, had alpha 0, and a disabled toolbar button is
 * drawn with that alpha: nothing (measured on NT 3.1 with 16 colours:
 * BOOTICE's sector editor; on NT 4.0 the same).  Its GetDIBits asks for 32 bits anyway, so the
 * depth it asks for here is 32.  The question is known by the code behind the
 * call: cmp word [bm.bmBitsPixel], 32 / jz. */
static int asks32_17(const BYTE *ra)
{
    int i;
    if (!rexsh_ros_caller(ra)) return 0;
    for (i = 0; i < 56; i++)
        if (ra[i] == 0x66 && ra[i + 1] == 0x83 && ra[i + 2] == 0x7D && ra[i + 4] == 0x20 && ra[i + 5] == 0x74) return 1;
    return 0;
}
REXAPI int WINAPI rex_GetObjectW(HGDIOBJ o, int cb, void *out)
{
    const void *ra = ((void *const *)&o)[-1];          /* the caller (stdcall: just below the first argument) */
    int n = getobj17(o, cb, out, 1);
    if (n == (int)sizeof(BITMAP) && cb == n && out) {
        BITMAP *b = (BITMAP *)out;
        if (b->bmPlanes * b->bmBitsPixel > 1 && b->bmPlanes * b->bmBitsPixel < 32 && asks32_17((const BYTE *)ra)) {
            b->bmPlanes = 1; b->bmBitsPixel = 32; b->bmWidthBytes = b->bmWidth * 4;
        }
    }
    return n;
}

static int hdr32_17(const BITMAPINFO *bi, int *topdown);
/* a whole bitmap of the screen's few colours to or from 32-bit pixels */
static int few32_17(HDC dc, HBITMAP bm, int w, int h, void *bits, int td, int put)
{
    DWORD *px = (DWORD *)bits, *t; int y, ok;
    if (w <= 0 || h <= 0 || w > 16384 || h > 16384 || !rexsh_few_dc(dc)) return 0;
    if (td) return (put ? rexsh_bm_put32(bm, w, h, px) : rexsh_bm_get32(bm, w, h, px)) ? h : 0;
    t = (DWORD *)VirtualAlloc(NULL, (SIZE_T)w * h * 4, MEM_COMMIT, PAGE_READWRITE);
    if (!t) return 0;
    if (put) for (y = 0; y < h; y++) memcpy(t + (SIZE_T)y * w, px + (SIZE_T)(h - 1 - y) * w, (size_t)w * 4);
    ok = put ? rexsh_bm_put32(bm, w, h, t) : rexsh_bm_get32(bm, w, h, t);
    if (ok && !put) for (y = 0; y < h; y++) memcpy(px + (SIZE_T)(h - 1 - y) * w, t + (SIZE_T)y * w, (size_t)w * 4);
    VirtualFree(t, 0, MEM_RELEASE);
    return ok ? h : 0;
}
/* GetDIBits of a DIB section in its own format or in 16 to 32 bits: the
 * program's pixels as they are, alpha included, and its own colour table (the
 * system's bitmap behind has no alpha and, on a display of few colours, not
 * the colours - ReactOS's image lists read the images they are given this
 * way, Winamp its pictures of 256 colours).  -1 = GDI's work.  The caller
 * holds the lock. */
static int own17(RX17_DIB *d, UINT s, UINT n, void *bits, BITMAPINFO *bi)
{
    BITMAPINFOHEADER *h = &bi->bmiHeader; int bpp, y, x, iy, td, H; DWORD st;
    if (!bi || h->biSize < sizeof(BITMAPINFOHEADER) || !d->bits || d->mk == 2) return -1;
    bpp = h->biBitCount; td = h->biHeight < 0; H = td ? -h->biHeight : h->biHeight;
    if (h->biPlanes != 1 || h->biCompression != BI_RGB || h->biWidth != d->w || H != d->h || s >= (UINT)H || (td && (s || n < (UINT)H))) return -1;
    if ((bpp <= 8 ? bpp != d->bpp : bpp != 16 && bpp != 24 && bpp != 32) || !line17(d->w)) return -1;
    if (d->gdi_drawn) sync17(d);
    if (n > (UINT)H - s) n = (UINT)H - s;
    st = ((DWORD)d->w * bpp + 31) / 32 * 4;
    for (y = 0; bits && y < (int)n; y++) {
        BYTE *o = (BYTE *)bits + (DWORD)y * st;
        iy = td ? y : H - 1 - (int)s - y;
        if (bpp == d->bpp) memcpy(o, row17(d, d->bits, iy), st);
        else { const DWORD *q = row32_17(d, iy, g_fline); for (x = 0; x < d->w; x++) put32_17(o, bpp, x, q[x]); }
    }
    if (bpp <= 8) {
        RGBQUAD *c = (RGBQUAD *)((BYTE *)bi + h->biSize); int k, m = nct17(d);
        for (k = 0; k < 1 << bpp; k++) if (k < m) c[k] = ct17(d)[k]; else *(DWORD *)&c[k] = 0;      /* (Windows fills all of them, too) */
    }
    h->biSizeImage = st * (DWORD)H;
    return (int)n;
}
typedef struct { const BYTE *top; long step; DWORD *tmp; int heap; } PIC17;
static int picsize17(const BITMAPINFO *bi, UINT use, int *w, int *h, int *td);
static int pic17(PIC17 *p, const BITMAPINFO *bi, int bpp, int width, const void *bits, long first, int dir, int xs, int w, int h);
static void picend17(PIC17 *p) { if (p->tmp && p->heap) HeapFree(GetProcessHeap(), 0, p->tmp); else if (p->tmp) VirtualFree(p->tmp, 0, MEM_RELEASE); p->tmp = NULL; }
/* SetDIBits into a section: any plain picture of its size goes into the
 * program's pixels, not through the display's colours.  -1 = GDI's work */
static int into17(RX17_DIB *d, UINT s, UINT n, const void *bits, const BITMAPINFO *bi, UINT use)
{
    PIC17 p; int bpp, W, H, td, y, x, iy;
    if (d->mk == 2 || (bpp = picsize17(bi, use, &W, &H, &td)) == 0 || W != d->w || H != d->h || s >= (UINT)H || (td && (s || n < (UINT)H)) || !d->bits) return -1;
    if (n > (UINT)H - s) n = (UINT)H - s;
    if (!n) return 0;
    /* (the buffer's first row is scan line s: the lowest of the part unless the picture is top-down) */
    if (!pic17(&p, bi, bpp, W, bits, td ? 0 : (long)n - 1, td ? 1 : -1, 0, W, (int)n)) return -1;
    if (d->gdi_drawn) sync17(d);
    if (d->bpp <= 8) tab17(d);
    for (y = 0; y < (int)n; y++) {
        const DWORD *q = (const DWORD *)(p.top + (long)y * p.step); BYTE *o;
        iy = td ? y : H - (int)s - (int)n + y; o = row17(d, d->bits, iy);
        if (d->bpp == 32) memcpy(o, q, (size_t)d->w * 4);
        else for (x = 0; x < d->w; x++) put32_17(o, d->bpp, x, q[x]);
    }
    picend17(&p);
    sync17(d);
    return (int)n;
}
/* The colours of a DIB of 1, 4 or 8 bits when only the header is asked for:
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
/* The colour table alone (no bits, a depth of 1, 4 or 8): Windows 95 / 98 / ME refuse that (error 87, measured on 98), and leave
 * the table as it was.  The image lists of COMCTL32 ask that way for the colours of a new list - every icon of Windows XP's
 * Registry Editor was black.  One line is fetched with the table; a bitmap that belongs to no display has Windows NT's. */
static int table9_17(HDC dc, HBITMAP bm, BITMAPINFO *bi)
{
    static const BYTE L[6] = { 0, 51, 102, 153, 204, 255 }; int bpp = bi->bmiHeader.biBitCount, i, k, n = 1 << bpp, r; DWORD *q = (DWORD *)((BYTE *)bi + bi->bmiHeader.biSize); BITMAP b; void *t;
    static const DWORD V[20] = { 0, 0x800000UL, 0x008000UL, 0x808000UL, 0x000080UL, 0x800080UL, 0x008080UL, 0xC0C0C0UL, 0xC0DCC0UL, 0xA6CAF0UL,
        0xFFFBF0UL, 0xA0A0A4UL, 0x808080UL, 0xFF0000UL, 0x00FF00UL, 0xFFFF00UL, 0x0000FFUL, 0xFF00FFUL, 0x00FFFFUL, 0xFFFFFFUL };
    if (!GetObjectA(bm, sizeof b, &b)) return 0;
    if ((t = HeapAlloc(GetProcessHeap(), 0, ((DWORD)(bi->bmiHeader.biWidth > 0 ? bi->bmiHeader.biWidth : 1) * bpp + 31) / 32 * 4 + 64)) != NULL) {
        LONG w = bi->bmiHeader.biWidth, h = bi->bmiHeader.biHeight;
        bi->bmiHeader.biHeight = b.bmHeight; r = r_GetDIBits(dc, bm, 0, 1, t, bi, DIB_RGB_COLORS); bi->bmiHeader.biWidth = w; bi->bmiHeader.biHeight = h;
        HeapFree(GetProcessHeap(), 0, t);
        if (r > 0) for (i = 0; i < n; i++) if (q[i] & 0xFFFFFFUL) return b.bmHeight;
    }
    if (bpp == 1) { q[0] = 0; q[1] = 0xFFFFFFUL; }
    else if (bpp == 4) for (i = 0; i < 16; i++) q[i] = i < 7 ? V[i] : i == 7 ? 0x808080UL : i == 8 ? 0xC0C0C0UL : V[i + 4];
    else {
        for (i = 0; i < 10; i++) { q[i] = V[i]; q[246 + i] = V[10 + i]; }
        for (k = 0; k < 216; k++) q[10 + k] = ((DWORD)L[k / 36] << 16) | ((DWORD)L[k / 6 % 6] << 8) | L[k % 6];
        for (k = 0; k < 20; k++) q[226 + k] = (DWORD)(k * 12 + 8) * 0x010101UL;
    }
    return b.bmHeight;
}
/* The same question for 16 and 32 bits: the first call (biBitCount 0) answers "BI_BITFIELDS" as Windows NT does, but the second,
 * which has to give the masks, answers 0 and writes rubbish into them (PICDIB, measured on 98).  StretchDIBits then draws
 * nothing: Mozilla's set-ups, which draw a section's memory with that header, showed what the new bitmap's memory held. */
static int okmasks17(const DWORD *m, int bpp)
{
    DWORD a = m[0] | m[1] | m[2]; int i;
    if (!m[0] || !m[1] || !m[2] || (m[0] & m[1]) || (m[1] & m[2]) || (m[0] & m[2]) || (bpp == 16 && (a >> 16))) return 0;
    for (i = 0; i < 3; i++) { DWORD v = m[i]; while (!(v & 1)) v >>= 1; if (v & (v + 1)) return 0; }      /* (one run of bits each) */
    return 1;
}
static int masks9_17(HDC dc, HBITMAP bm, BITMAPINFO *bi)
{
    DIBSECTION ds; DWORD *q = (DWORD *)((BYTE *)bi + sizeof(BITMAPINFOHEADER)), m[3]; int bpp = bi->bmiHeader.biBitCount, got, sec; BF17 b; void *t; LONG w = bi->bmiHeader.biWidth > 0 ? bi->bmiHeader.biWidth : 1, h;
    memset(&ds, 0, sizeof ds); got = GetObjectA(bm, sizeof ds, &ds);
    if (!got && !GetObjectA(bm, sizeof ds.dsBm, &ds.dsBm)) return 0;
    sec = got == (int)sizeof ds && ds.dsBm.bmBits;
    if (bpp == 32) { m[0] = 0xFF0000UL; m[1] = 0x00FF00UL; m[2] = 0x0000FFUL; } else { m[0] = 0x7C00; m[1] = 0x03E0; m[2] = 0x001F; }
    if (bi->bmiHeader.biCompression == BI_BITFIELDS) {
        if (sec && ds.dsBm.bmBitsPixel == bpp) { if (okmasks17(ds.dsBitfields, bpp)) memcpy(m, ds.dsBitfields, sizeof m); }
        else if (!sec && (t = HeapAlloc(GetProcessHeap(), 0, ((DWORD)w * bpp + 31) / 32 * 4 + 64)) != NULL) {
            memset(&b, 0, sizeof b); b.bi.bmiHeader = bi->bmiHeader; b.bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER); b.bi.bmiHeader.biHeight = ds.dsBm.bmHeight; b.bi.bmiHeader.biClrUsed = 0;
            if (r_GetDIBits(dc, bm, 0, 1, t, &b.bi, DIB_RGB_COLORS) > 0 && okmasks17((DWORD *)b.bi.bmiColors, bpp)) memcpy(m, b.bi.bmiColors, sizeof m);
            HeapFree(GetProcessHeap(), 0, t);
        }
        memcpy(q, m, sizeof m);
    }
    h = bi->bmiHeader.biHeight < 0 ? -bi->bmiHeader.biHeight : bi->bmiHeader.biHeight; bi->bmiHeader.biSizeImage = ((DWORD)w * bpp + 31) / 32 * 4 * (DWORD)h;
    return ds.dsBm.bmHeight;
}
/* Eight bits out of a bitmap of one or four: Windows gives the numbers of its standard colours, 0 for black and 255 for white, and
 * programs take the numbers for shades of grey (Total Commander scales the masks of icons so).  NT 3.1 has a table of its own,
 * with 255 for black and 1 for white (measured, src/test/maskdib.c): such icons were black squares.  The points and the table
 * are put in the usual order. */
static void std8_17(HBITMAP bm, int rows, BYTE *bits, BITMAPINFO *bi)
{
    BITMAP o; RGBQUAD t[256], *c = (RGBQUAD *)((BYTE *)bi + bi->bmiHeader.biSize); BYTE to[256], used[256]; DWORD st = ((DWORD)bi->bmiHeader.biWidth + 3) & ~3UL, k; int i, j, y; LONG w = bi->bmiHeader.biWidth;
    if (!GetObjectA(bm, sizeof o, &o) || o.bmPlanes * o.bmBitsPixel > 4 || w <= 0 || (bi->bmiHeader.biClrUsed && bi->bmiHeader.biClrUsed != 256)) return;
    stdtab17(t, 8); memset(used, 0, sizeof used);
    for (y = 0; y < rows; y++) for (k = 0; k < (DWORD)w; k++) used[bits[(DWORD)y * st + k]] = 1;
    for (i = 0; i < 256; i++) if (used[i]) {
        for (j = 255; j >= 0 && (t[j].rgbRed != c[i].rgbRed || t[j].rgbGreen != c[i].rgbGreen || t[j].rgbBlue != c[i].rgbBlue); j--) ;
        if (j < 0) return;                                              /* a colour the table does not have: as it is */
        if (!t[j].rgbRed && !t[j].rgbGreen && !t[j].rgbBlue) j = 0;
        to[i] = (BYTE)j;
    }
    for (y = 0; y < rows; y++) for (k = 0; k < (DWORD)w; k++) bits[(DWORD)y * st + k] = to[bits[(DWORD)y * st + k]];
    memcpy(c, t, sizeof t);
}
REXAPI int WINAPI rex_GetDIBits(HDC dc, HBITMAP bm, UINT s, UINT n, void *bits, BITMAPINFO *bi, UINT use)
{
    RX17_DIB *d = NULL; int r, H, td = 0, sel = 0; BF17 b;
    real17();
    if (bi && !bits && r_GetDIBits && (GetVersion() & 0x80000000UL) && use == DIB_RGB_COLORS && bi->bmiHeader.biSize == sizeof(BITMAPINFOHEADER) &&
        (bi->bmiHeader.biBitCount == 1 || bi->bmiHeader.biBitCount == 4 || bi->bmiHeader.biBitCount == 8)) return table9_17(dc, bm, bi);
    if (bi && !bits && r_GetDIBits && (GetVersion() & 0x80000000UL) && use == DIB_RGB_COLORS && bi->bmiHeader.biSize >= sizeof(BITMAPINFOHEADER) &&
        (bi->bmiHeader.biBitCount == 16 || bi->bmiHeader.biBitCount == 32) && (bi->bmiHeader.biCompression == BI_RGB || bi->bmiHeader.biCompression == BI_BITFIELDS)) return masks9_17(dc, bm, bi);
    /* Windows 95 gives a top-down DIB of 8 bits and less the colour table of whatever call came before, and fits the pixels
     * to that; bottom-up ones are right (ALPTEST, measured on 95 RTM with the VGA driver).  The image lists of COMCTL32
     * read an icon's mask top-down: it came out inverted or empty, WinRAR's toolbar and file list had stripes for pictures.
     * Asked bottom-up, the rows turned round afterwards. */
    if (bi && bits && r_GetDIBits && (GetVersion() & 0x80000000UL) && bi->bmiHeader.biSize >= sizeof(BITMAPINFOHEADER) && bi->bmiHeader.biHeight < 0 &&
        bi->bmiHeader.biBitCount >= 1 && bi->bmiHeader.biBitCount <= 8 && bi->bmiHeader.biCompression == BI_RGB) {
        BYTE *lo, *hi, c; DWORD st = ((DWORD)bi->bmiHeader.biWidth * bi->bmiHeader.biBitCount + 31) / 32 * 4, k;
        bi->bmiHeader.biHeight = -bi->bmiHeader.biHeight;
        r = rex_GetDIBits(dc, bm, s, n, bits, bi, use);
        bi->bmiHeader.biHeight = -bi->bmiHeader.biHeight;
        if (r > 1) for (lo = (BYTE *)bits, hi = lo + (DWORD)(r - 1) * st; lo < hi; lo += st, hi -= st) for (k = 0; k < st; k++) { c = lo[k]; lo[k] = hi[k]; hi[k] = c; }
        return r;
    }
    /* ... and leaves in the fourth byte of a 32-bit pixel what lay there when the bitmap is one of fewer colours (ALPTEST:
     * 255 for every fourth pixel).  Windows NT writes 0, and whoever looks for an alpha channel believes it. */
    if (bi && bits && r_GetDIBits && (GetVersion() & 0x80000000UL) && bi->bmiHeader.biSize == sizeof(BITMAPINFOHEADER) &&
        bi->bmiHeader.biBitCount == 32 && bi->bmiHeader.biCompression == BI_RGB) {
        BITMAP o; DWORD *p = (DWORD *)bits, k;
        r = r_GetDIBits(dc, bm, s, n, bits, bi, use);
        if (r > 0 && GetObjectA(bm, sizeof o, &o) && o.bmPlanes * o.bmBitsPixel != 32) for (k = (DWORD)r * (DWORD)bi->bmiHeader.biWidth; k; k--) *p++ &= 0x00FFFFFFUL;
        return r;
    }
    /* (NT 3.1 as well: DeSmuME writes sizeof(BITMAPINFO), 44, into the header, got nothing, and its toolbar was black) */
    if (bi && r_GetDIBits && short17(bi, use, &b)) {
        /* the caller's header keeps its length, and what GDI writes behind
         * the short one goes to its place: behind the long one, the masks in it */
        DWORD sz = bi->bmiHeader.biSize; WORD bpp = bi->bmiHeader.biBitCount;
        r = host_cds17() ? r_GetDIBits(dc, bm, s, n, bits, &b.bi, use) : rex_GetDIBits(dc, bm, s, n, bits, &b.bi, use);
        memcpy(&bi->bmiHeader.biWidth, &b.bi.bmiHeader.biWidth, sizeof(BITMAPINFOHEADER) - sizeof(DWORD));
        if (b.bi.bmiHeader.biCompression == BI_BITFIELDS) memcpy((BYTE *)bi + sizeof(BITMAPINFOHEADER), b.bi.bmiColors, 12);
        else if (r && bpp && bpp <= 8) memcpy((BYTE *)bi + sz, b.bi.bmiColors, (1UL << bpp) * (use == DIB_PAL_COLORS ? sizeof(WORD) : sizeof(RGBQUAD)));
        return r;
    }
    if (!bits && bi && use == DIB_RGB_COLORS && bi->bmiHeader.biSize >= sizeof(BITMAPINFOHEADER) && !host_cds17() && bi->bmiHeader.biBitCount >= 1 && bi->bmiHeader.biBitCount <= 8) {
        int own; DWORD u = bi->bmiHeader.biClrUsed;
        lock17(); d = by_bm(bm); own = d && d->bpp == bi->bmiHeader.biBitCount; unlock17(); d = NULL;
        if (!own && (bi->bmiHeader.biBitCount == 1 || bi->bmiHeader.biBitCount == 4 || bi->bmiHeader.biBitCount == 8) && r_GetDIBits) {
            r = r_GetDIBits(dc, bm, s, n, NULL, bi, use);
            if (r) { stdtab17((RGBQUAD *)((BYTE *)bi + bi->bmiHeader.biSize), bi->bmiHeader.biBitCount); bi->bmiHeader.biClrUsed = u; }
            return r;
        }
    }
    if (bi && bi->bmiHeader.biSize >= sizeof(BITMAPINFOHEADER) && !host_cds17()) {
        BITMAPINFOHEADER *q = &bi->bmiHeader;
        if (!bits && !q->biBitCount && g_n) {
            /* which format has it? - a section's own, not that of the bitmap behind it */
            lock17();
            if ((d = by_bm(bm)) != NULL) {
                q->biWidth = d->w; q->biHeight = d->h; q->biPlanes = 1; q->biBitCount = (WORD)d->bpp;
                q->biCompression = d->mk || d->bpp == 16 || d->bpp == 32 ? BI_BITFIELDS : BI_RGB; q->biSizeImage = d->size;      /* (as Windows NT answers for every bitmap of 16 and 32 bits: SDL 2 asks a compatible bitmap for the display's format and takes nothing else) */
                q->biXPelsPerMeter = q->biYPelsPerMeter = 0; q->biClrUsed = q->biClrImportant = 0;
            }
            unlock17();
            if (d) return (int)q->biHeight;
        } else if (q->biCompression == BI_BITFIELDS && (q->biBitCount == 16 || q->biBitCount == 32)) {
            /* the caller wants to hear the masks: they are those of BI_RGB */
            DWORD *m = (DWORD *)masks17(bi);
            q->biCompression = BI_RGB;
            r = rex_GetDIBits(dc, bm, s, n, bits, bi, use);
            q->biCompression = BI_BITFIELDS;
            if (r > 0) { if (q->biBitCount == 32) { m[0] = 0xFF0000UL; m[1] = 0x00FF00UL; m[2] = 0x0000FFUL; } else { m[0] = 0x7C00; m[1] = 0x03E0; m[2] = 0x001F; } }
            return r;
        }
    }
    if (g_n) {
        lock17(); d = by_bm(bm);
        if (d && use == DIB_RGB_COLORS && (r = own17(d, s, n, bits, bi)) >= 0) { unlock17(); return r; }     /* (GDI is not needed) */
        if (d) {
            sync17(d);
            /* the system reads no bitmap selected into a DC (NT 3.1: GetDIBits
             * failed - ReactOS's image lists read a DIB section that way) */
            if (d->dc && r_SelectObject) {
                if (!g_spare) g_spare = CreateBitmap(1, 1, 1, 1, NULL);
                if (g_spare && r_SelectObject(d->dc, g_spare)) sel = 1;
            }
        }
        unlock17();
    }
    if (!d && bits && use == DIB_RGB_COLORS && s == 0 && (H = hdr32_17(bi, &td)) != 0 && n >= (UINT)H && (r = few32_17(dc, bm, bi->bmiHeader.biWidth, H, bits, td, 0)) != 0) return r;
    if (r_GetDIBits && bits && bi && bi->bmiHeader.biSize >= sizeof(BITMAPINFOHEADER) && bi->bmiHeader.biHeight < 0 && !(GetVersion() & 0x80000000UL) && LOBYTE(LOWORD(GetVersion())) < 4) {
        /* More than 64 KB come in bands, and NT 3.1 puts the bands of a top-down picture in the wrong order
         * (measured: 400 x 300 pixels of 32 bits began with row 260).  So: the bottom row first, then turned over. */
        BYTE *a = (BYTE *)bits, *b; DWORD st = (((DWORD)bi->bmiHeader.biWidth * bi->bmiHeader.biBitCount + 31) / 32) * 4, k;
        bi->bmiHeader.biHeight = -bi->bmiHeader.biHeight;
        r = r_GetDIBits(dc, bm, s, n, bits, bi, use);
        bi->bmiHeader.biHeight = -bi->bmiHeader.biHeight;
        for (b = a + (long)(r - 1) * (long)st; r > 1 && a < b; a += st, b -= st) for (k = 0; k < st; k += 4) { DWORD v = *(DWORD *)(a + k); *(DWORD *)(a + k) = *(DWORD *)(b + k); *(DWORD *)(b + k) = v; }
    } else r = r_GetDIBits ? r_GetDIBits(dc, bm, s, n, bits, bi, use) : 0;
    if (r > 0 && !d && bits && bi && use == DIB_RGB_COLORS && !host_cds17() && bi->bmiHeader.biSize >= sizeof(BITMAPINFOHEADER) && bi->bmiHeader.biBitCount == 8 && bi->bmiHeader.biCompression == BI_RGB) std8_17(bm, r, (BYTE *)bits, bi);
    if (sel) { lock17(); if (d->dc) r_SelectObject(d->dc, d->bm); unlock17(); }
    if (d && bits && use == DIB_RGB_COLORS && s == 0 && (H = hdr32_17(bi, &td)) != 0) {
        lock17();
        if (r <= 0 && d->bm == bm && d->bpp == 32 && d->bits && bi->bmiHeader.biWidth == d->w && H == d->h && n >= (UINT)H) r = H;
        if (d->bm == bm && d->bpp == 32 && d->bits && bi->bmiHeader.biWidth == d->w && H == d->h && n >= (UINT)H) {
            int y;
            for (y = 0; y < H; y++)                    /* output row y: image row y top-down, H-1-y bottom-up */
                memcpy((BYTE *)bits + (DWORD)y * (DWORD)d->w * 4, row17(d, d->bits, td ? y : H - 1 - y), (size_t)d->w * 4);
        }
        unlock17();
    }
    return r;
}
/* The raw bytes of a DIB section are the program's rows, the top one first,
 * each padded to 16 bits.  -1: not a section */
static LONG raw17(HBITMAP bm, LONG n, BYTE *p, int put)
{
    RX17_DIB *d; LONG done = -1;
    if (!g_n) return -1;
    lock17();
    if ((d = by_bm(bm)) != NULL && d->bits) {
        LONG wb = (LONG)(((DWORD)d->w * d->bpp + 15) / 16 * 2), y;
        if (d->gdi_drawn) sync17(d);
        if (!p || n > wb * d->h) n = wb * d->h;
        for (y = 0, done = 0; p && done < n; y++) { LONG c = n - done < wb ? n - done : wb; BYTE *q = row17(d, d->bits, (int)y); if (put) memcpy(q, p + done, (size_t)c); else memcpy(p + done, q, (size_t)c); done += c; }
        if (!p) done = put ? 0 : n;
    }
    unlock17();
    return done;
}
REXAPI LONG WINAPI rex_GetBitmapBits(HBITMAP bm, LONG n, void *p) { LONG r = raw17(bm, n, (BYTE *)p, 0); realraw17(); return r >= 0 ? r : r_GetBitmapBits ? r_GetBitmapBits(bm, n, p) : 0; }
REXAPI LONG WINAPI rex_SetBitmapBits(HBITMAP bm, DWORD n, const void *p) { LONG r = raw17(bm, (LONG)n, (BYTE *)p, 1); realraw17(); return r >= 0 ? r : r_SetBitmapBits ? r_SetBitmapBits(bm, n, p) : 0; }
/* a bitmap about to become the pattern of a brush or pen: what the program
 * wrote into its pixel buffer first (GDI+ makes its hatch brushes that way,
 * through CreateBrushIndirect and ExtCreatePen: they came out black) */
static void pattern17(const LOGBRUSH *lb, HBITMAP bm)
{
    RX17_DIB *d;
    if (lb) { if (lb->lbStyle != BS_PATTERN && lb->lbStyle != 7 /* BS_PATTERN8X8 */) return; bm = (HBITMAP)(ULONG_PTR)lb->lbHatch; }
    if (g_n) { lock17(); d = by_bm(bm); if (d) sync17(d); unlock17(); }
}
static int nine17(void) { return (GetVersion() & 0x80000000UL) != 0; }
void rexsh_nofourth9(HDC dc, HBITMAP bm, int x, int y, int w, int h); int rexsh_src32_9(HDC src); int rexsh_mono95(HDC dc, int x, int y, int w, int h, HDC src, int sx, int sy, DWORD rop);                                 /* shimapi333.c */
typedef struct { BITMAPINFOHEADER h; DWORD c[16]; void *mem; } FEW333;
const BITMAPINFO *rexsh_few9dib(HDC dc, HBITMAP bm, const BITMAPINFO *bi, const void **bits, UINT rows, UINT use, FEW333 *f);       /* shimapi333.c: Windows 9x, 16 colours */
void rexsh_editbrush(HBITMAP bm); HBRUSH rexsh_brush95(HBITMAP bm);            /* shimapi331.c */
REXAPI HBRUSH WINAPI rex_CreatePatternBrush(HBITMAP bm)
{
    typedef HBRUSH (WINAPI *P)(HBITMAP); static P r;
    if (!r) r = (P)G17("CreatePatternBrush");
    pattern17(NULL, bm);
    if (bm) { HBRUSH b; rexsh_editbrush(bm); if ((b = rexsh_brush95(bm)) != NULL) return b; }
    return r ? r(bm) : NULL;
}
COLORREF rexsh_plain_colour(COLORREF c);                                     /* shimapi158.c */
void rexsh_brush_note(HBRUSH b, COLORREF c);
REXAPI HBRUSH WINAPI rex_CreateBrushIndirect(const LOGBRUSH *lb)
{
    typedef HBRUSH (WINAPI *P)(const LOGBRUSH *); static P r;
    if (!r) r = (P)G17("CreateBrushIndirect");
    if (lb) pattern17(lb, NULL);
    if (lb && lb->lbStyle == BS_SOLID) { LOGBRUSH l = *lb; HBRUSH b; l.lbColor = rexsh_plain_colour(l.lbColor); b = r ? r(&l) : NULL; if (l.lbColor != lb->lbColor) rexsh_brush_note(b, lb->lbColor); return b; }        /* as CreateSolidBrush (shimapi158.c) */
    return r ? r(lb) : NULL;
}
REXAPI HPEN WINAPI rex_ExtCreatePen(DWORD style, DWORD w, const LOGBRUSH *lb, DWORD n, const DWORD *st)
{
    typedef HPEN (WINAPI *P)(DWORD, DWORD, const LOGBRUSH *, DWORD, const DWORD *); static P r;
    if (!r) r = (P)G17("ExtCreatePen");
    if (!r) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return NULL; }
    if (lb) pattern17(lb, NULL);
    return r(style, w, lb, n, st);
}
REXAPI int WINAPI rex_SetDIBits(HDC dc, HBITMAP bm, UINT s, UINT n, const void *bits, const BITMAPINFO *bi, UINT use)
{
    RX17_DIB *d = NULL; int r, sel = 0, H, W, bpp, td = 0; BF17 b; const BITMAPINFO *q; FEW333 f9;
    real17();
    if (!r_SetDIBits) return 0;
    if (bm && (q = rexsh_few9dib(dc, bm, bi, &bits, n, use, &f9)) != NULL) { r = r_SetDIBits(dc, bm, s, n, bits, q, use); VirtualFree(f9.mem, 0, MEM_RELEASE); return r; }
    if (nine17()) {
        r = r_SetDIBits(dc, bm, s, n, bits, bi, use);
        if (r > 0 && bm && bi && bi->bmiHeader.biSize >= sizeof(BITMAPINFOHEADER) && bi->bmiHeader.biBitCount != 32) rexsh_nofourth9(NULL, bm, 0, 0, 32767, 32767);
        return r;
    }
    if ((q = plain_bf17(bi, &bits, n, use, &b)) != NULL) {
        r = rex_SetDIBits(dc, bm, s, n, bits, q, use);
        if (b.tmp) VirtualFree(b.tmp, 0, MEM_RELEASE);
        return r;
    } else if (b.bad) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    H = bits && use == DIB_RGB_COLORS && s == 0 ? hdr32_17(bi, &td) : 0;
    if (g_n) {
        lock17(); d = by_bm(bm);
        if (d && bits && (r = into17(d, s, n, bits, bi, use)) >= 0) { unlock17(); return r; }      /* (the pixels as they are, alpha included) */
        if (d) {
            sync17(d);
            if (d->dc && r_SelectObject) {             /* as rex_GetDIBits */
                if (!g_spare) g_spare = CreateBitmap(1, 1, 1, 1, NULL);
                if (g_spare && r_SelectObject(d->dc, g_spare)) sel = 1;
            }
        }
        unlock17();
    }
    if (!d && H && n >= (UINT)H && (r = few32_17(dc, bm, bi->bmiHeader.biWidth, H, (void *)bits, td, 1)) != 0) return r;
    if (!d && !H && bits && !s && bi && !host_cds17() && (bpp = picsize17(bi, use, &W, &H, &td)) >= 8 && n >= (UINT)H && W >= PICMIN17 && H >= PICMIN17 && rexsh_few_dc(dc)) {
        PIC17 p; int ok = 0;                            /* (24 bits and so on: a picture is mixed, as one of 32 bits is) */
        if (pic17(&p, bi, bpp, W, bits, td ? 0 : H - 1, td ? 1 : -1, 0, W, H) && p.step == (long)W * 4) ok = rexsh_bm_put32(bm, W, H, (const DWORD *)p.top);
        picend17(&p);
        if (ok) return H;
    }
    r = r_SetDIBits(dc, bm, s, n, bits, bi, use);
    if (sel) { lock17(); if (d->dc) r_SelectObject(d->dc, d->bm); unlock17(); }
    if (d) { lock17(); if (d->bm) { d->gdi_drawn = 1; sync17(d); } unlock17(); }
    return r;
}
static HBITMAP like17(HDC dc, int w, int h);
/* a picture into a new bitmap compatible with dc: colour masks as above, and
 * where the process is shown a screen of 32 bits (shimapi261.c), one of those */
REXAPI HBITMAP WINAPI rex_CreateDIBitmap(HDC dc, const BITMAPINFOHEADER *h, DWORD init, const void *bits, const BITMAPINFO *bi, UINT use)
{
    typedef HBITMAP (WINAPI *P)(HDC, const BITMAPINFOHEADER *, DWORD, const void *, const BITMAPINFO *, UINT);
    static P r; BF17 b; const BITMAPINFO *q; HBITMAP bm; UINT n;
    if (!r) r = (P)G17("CreateDIBitmap");
    if (!r) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return NULL; }
    n = !bi || bi->bmiHeader.biSize < sizeof(BITMAPINFOHEADER) ? 0 : (UINT)(bi->bmiHeader.biHeight < 0 ? -bi->bmiHeader.biHeight : bi->bmiHeader.biHeight);
    if (h && h->biSize >= sizeof *h && h->biWidth > 0 && h->biHeight && dc && (!init || init == CBM_INIT) && (rexsh_deep_view() || rexsh_dx_mode(NULL, NULL)) && rexsh_screen_dc(dc) &&
        (bm = rex_CreateCompatibleBitmap(dc, (int)h->biWidth, (int)(h->biHeight < 0 ? -h->biHeight : h->biHeight))) != NULL) {
        if (g_loading17 == GetCurrentThreadId()) { RX17_DIB *d; lock17(); d = by_bm(bm); if (d) d->whole = 1; unlock17(); }
        if (init == CBM_INIT && bits && bi) rex_SetDIBits(dc, bm, 0, n ? n : (UINT)(h->biHeight < 0 ? -h->biHeight : h->biHeight), bits, bi, use);
        return bm;
    }
    if (init == CBM_INIT && h && h->biSize >= sizeof *h && dc) {
        FEW333 f9; const BITMAPINFO *q9 = rexsh_few9dib(dc, NULL, bi, &bits, n, use, &f9); BITMAPINFOHEADER h9;
        if (q9) { memcpy(&h9, h, sizeof h9); h9.biSize = sizeof h9; h9.biBitCount = 4; h9.biCompression = BI_RGB; h9.biClrUsed = h9.biSizeImage = 0; bm = r(dc, &h9, init, bits, q9, use); VirtualFree(f9.mem, 0, MEM_RELEASE); return bm; }
    }
    if (h && h->biSize >= sizeof *h && dc && (!init || init == CBM_INIT) && h->biWidth > 0 && h->biHeight && (bm = like17(dc, (int)h->biWidth, (int)(h->biHeight < 0 ? -h->biHeight : h->biHeight))) != NULL) {
        if (g_loading17 == GetCurrentThreadId()) { RX17_DIB *d; lock17(); d = by_bm(bm); if (d) d->whole = 1; unlock17(); }
        if (init == CBM_INIT && bits && bi) rex_SetDIBits(dc, bm, 0, n ? n : (UINT)(h->biHeight < 0 ? -h->biHeight : h->biHeight), bits, bi, use);
        return bm;
    }
    if (init == CBM_INIT && h && h->biSize >= sizeof *h && bits && bi && n >= PICMIN17 && h->biWidth >= PICMIN17 && !host_cds17() && dc && rexsh_few_dc(dc) &&
        bi->bmiHeader.biWidth == h->biWidth && bi->bmiHeader.biHeight == h->biHeight && bi->bmiHeader.biBitCount >= 8 && bi->bmiHeader.biCompression == BI_RGB) {
        if ((bm = rex_CreateCompatibleBitmap(dc, (int)h->biWidth, (int)n)) != NULL) {          /* a large one: rex_SetDIBits looks for pictures in it */
            if (rex_SetDIBits(dc, bm, 0, n, bits, bi, use)) return bm;
            DeleteObject(bm);
        }
    }
    if (init == CBM_INIT) {
        if ((q = plain_bf17(bi, &bits, n, use, &b)) != NULL) {
            BITMAPINFOHEADER o;
            if (h && h->biSize >= sizeof *h && (h->biSize > sizeof *h || h->biCompression == BI_BITFIELDS)) { memcpy(&o, h, sizeof o); o.biSize = sizeof o; o.biCompression = BI_RGB; h = &o; }
            bm = r(dc, h, init, bits, q, use);
            if (b.tmp) VirtualFree(b.tmp, 0, MEM_RELEASE);
            return bm;
        } else if (b.bad) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    }
    if (h && h->biSize > sizeof *h && h->biSize <= 0x1000 && host_cds17() && rexl_short_headers()) {
        BITMAPINFOHEADER o; memcpy(&o, h, sizeof o); o.biSize = sizeof o; if (o.biCompression == BI_BITFIELDS) o.biCompression = BI_RGB;
        return r(dc, &o, init, bits, bi, use);
    }
    return r(dc, h, init, bits, bi, use);
}
REXAPI UINT WINAPI rex_GetDIBColorTable(HDC dc, UINT s, UINT n, RGBQUAD *c)
{
    typedef UINT (WINAPI *P)(HDC, UINT, UINT, RGBQUAD *);
    P h = (P)G17("GetDIBColorTable");
    RX17_DIB *d; UINT cnt, i = 0;
    if (h && host_cds17()) return h(dc, s, n, c);
    lock17(); d = by_dc(dc);
    if (d && d->bpp <= 8 && c) {
        cnt = d->bi->bmiHeader.biClrUsed ? d->bi->bmiHeader.biClrUsed : 1U << d->bpp;
        for (i = 0; i < n && s + i < cnt && s + i < (UINT)nct17(d); i++) c[i] = ct17(d)[s + i];
    }
    unlock17();
    return i;
}
REXAPI UINT WINAPI rex_SetDIBColorTable(HDC dc, UINT s, UINT n, const RGBQUAD *c)
{
    typedef UINT (WINAPI *P)(HDC, UINT, UINT, const RGBQUAD *);
    P h = (P)G17("SetDIBColorTable");
    RX17_DIB *d; UINT cnt, i = 0;
    if (h && host_cds17()) return h(dc, s, n, c);
    lock17(); d = by_dc(dc);
    if (d && d->bpp <= 8 && c) {
        cnt = d->bi->bmiHeader.biClrUsed ? d->bi->bmiHeader.biClrUsed : 1U << d->bpp;
        sync17(d);                                     /* (what GDI drew: in the old colours) */
        for (i = 0; i < n && s + i < cnt && s + i < (UINT)nct17(d); i++) ((RGBQUAD *)ct17(d))[s + i] = c[i];
        if (i && d->size) {                            /* new colours: every row is sent again (each differs from what was agreed) */
            int y; if (d->map) maptab17(d);
            for (y = 0; y < d->h; y++) row17(d, d->shadow, y)[0] = (BYTE)~row17(d, d->bits, y)[0];
            sync17(d);
        }
    }
    unlock17();
    return i;
}

/* ------------------------------------------------------------------------ */
/*  the drawing calls                                                       */
/*                                                                          */
/*  Every parameter of these functions is one 32-bit stack slot, so one     */
/*  wrapper shape per parameter count serves them all (32-bit builds; the   */
/*  64-bit REXSHIM never runs on a system without CreateDIBSection and      */
/*  forwards directly).                                                     */
/* ------------------------------------------------------------------------ */
typedef ULONG_PTR A;
#define REAL17(var, dll, name) static FARPROC var; if (!var) var = p17(dll, name); if (!var) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return 0; }

#define W1(dll, name) REXAPI A WINAPI rex_##name(HDC dc) \
{ RX17_DIB *d; A r; REAL17(f, dll, #name) GTR(#name, dc, NULL, 0, dc); d = pre17(dc, NULL); r = ((A (WINAPI *)(HDC))f)(dc); post17(d); return r; }
#define W2(dll, name) REXAPI A WINAPI rex_##name(HDC dc, A a) \
{ RX17_DIB *d; A r; REAL17(f, dll, #name) GTR(#name, dc, NULL, 1, a); d = pre17(dc, NULL); r = ((A (WINAPI *)(HDC, A))f)(dc, a); post17(d); return r; }
#define W3(dll, name) REXAPI A WINAPI rex_##name(HDC dc, A a, A b) \
{ RX17_DIB *d; A r; REAL17(f, dll, #name) GTR(#name, dc, NULL, 2, a); d = pre17(dc, NULL); r = ((A (WINAPI *)(HDC, A, A))f)(dc, a, b); post17(d); return r; }
#define W4(dll, name) REXAPI A WINAPI rex_##name(HDC dc, A a, A b, A c) \
{ RX17_DIB *d; A r; REAL17(f, dll, #name) GTR(#name, dc, NULL, 3, a); d = pre17(dc, NULL); r = ((A (WINAPI *)(HDC, A, A, A))f)(dc, a, b, c); post17(d); return r; }
#define W5(dll, name) REXAPI A WINAPI rex_##name(HDC dc, A a, A b, A c, A e) \
{ RX17_DIB *d; A r; REAL17(f, dll, #name) GTR(#name, dc, NULL, 4, a); d = pre17(dc, NULL); r = ((A (WINAPI *)(HDC, A, A, A, A))f)(dc, a, b, c, e); post17(d); return r; }
#define W6(dll, name) REXAPI A WINAPI rex_##name(HDC dc, A a, A b, A c, A e, A g) \
{ RX17_DIB *d; A r; REAL17(f, dll, #name) GTR(#name, dc, NULL, 5, a); d = pre17(dc, NULL); r = ((A (WINAPI *)(HDC, A, A, A, A, A))f)(dc, a, b, c, e, g); post17(d); return r; }
#define W7(dll, name) REXAPI A WINAPI rex_##name(HDC dc, A a, A b, A c, A e, A g, A h) \
{ RX17_DIB *d; A r; REAL17(f, dll, #name) GTR(#name, dc, NULL, 6, a); d = pre17(dc, NULL); r = ((A (WINAPI *)(HDC, A, A, A, A, A, A))f)(dc, a, b, c, e, g, h); post17(d); return r; }
#define W8(dll, name) REXAPI A WINAPI rex_##name(HDC dc, A a, A b, A c, A e, A g, A h, A i) \
{ RX17_DIB *d; A r; REAL17(f, dll, #name) GTR(#name, dc, NULL, 7, a); d = pre17(dc, NULL); r = ((A (WINAPI *)(HDC, A, A, A, A, A, A, A))f)(dc, a, b, c, e, g, h, i); post17(d); return r; }
#define W9(dll, name) REXAPI A WINAPI rex_##name(HDC dc, A a, A b, A c, A e, A g, A h, A i, A j) \
{ RX17_DIB *d; A r; REAL17(f, dll, #name) GTR(#name, dc, NULL, 8, a); d = pre17(dc, NULL); r = ((A (WINAPI *)(HDC, A, A, A, A, A, A, A, A))f)(dc, a, b, c, e, g, h, i, j); post17(d); return r; }
#define W12(dll, name) REXAPI A WINAPI rex_##name(HDC dc, A a, A b, A c, A e, A g, A h, A i, A j, A k, A l, A m) \
{ RX17_DIB *d; A r; REAL17(f, dll, #name) GTR(#name, dc, NULL, 11, a); d = pre17(dc, NULL); r = ((A (WINAPI *)(HDC, A, A, A, A, A, A, A, A, A, A, A))f)(dc, a, b, c, e, g, h, i, j, k, l, m); post17(d); return r; }
#define W13(dll, name) REXAPI A WINAPI rex_##name(HDC dc, A a, A b, A c, A e, A g, A h, A i, A j, A k, A l, A m, A n) \
{ RX17_DIB *d; A r; REAL17(f, dll, #name) GTR(#name, dc, NULL, 12, a); d = pre17(dc, NULL); r = ((A (WINAPI *)(HDC, A, A, A, A, A, A, A, A, A, A, A, A))f)(dc, a, b, c, e, g, h, i, j, k, l, m, n); post17(d); return r; }

/* ---- a 32-bit image straight to the screen ---------------------------------
 * Programs that keep their own frame buffer (cairo's image surfaces, so every
 * frame Firefox shows; Qt's raster windows; SDL) put it on the screen with
 * StretchDIBits / SetDIBitsToDevice from 32-bit pixels.  On NT 3.1 that is
 * the slow conversion described above for every frame - and the idiom cairo
 * uses for a part of a top-down DIB (destination and source heights both
 * negative) comes out two rows off there.  For an unscaled SRCCOPY of 32-bit
 * BI_RGB pixels to a display DC the rows are converted here to the screen's
 * format, written raw into a device bitmap and BitBlt'ed (5 ms instead of 47
 * for 640x400 at 16 bits, rows where the program wants them).  Anything else
 * goes to the system unchanged. */
static struct { int state, bpp, g6, caps, bmbits; } g_scr;   /* state: 0 = not asked, 1 = usable, -1 = not */
/* the bitmaps the pixels go through: one of the width asked for last, and for
 * parts up to 512 pixels wide one for each 32, 64 ... 512 - a window shown in
 * parts of all widths made and deleted one for each part */
typedef struct { HBITMAP bm; int w, h; DWORD rowbytes; } PR17;
static struct { HDC mdc; PR17 b[6]; BYTE *buf; DWORD bufsz; } g_pr;

static void conv17(const DWORD *s, BYTE *o, int w)
{
    int x;
    if (g_scr.bpp <= 8) { fewto17(s, o, w); return; }
    if (g_scr.bpp == 32) memcpy(o, s, (size_t)w * 4);
    else if (g_scr.bpp == 24) for (x = 0; x < w; x++) { DWORD c = s[x]; o[0] = (BYTE)c; o[1] = (BYTE)(c >> 8); o[2] = (BYTE)(c >> 16); o += 3; }
    else if (g_scr.g6) { unsigned short *q = (unsigned short *)o;
        for (x = 0; x < w; x++) { DWORD c = s[x]; q[x] = (unsigned short)(((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F)); } }
    else { unsigned short *q = (unsigned short *)o;
        for (x = 0; x < w; x++) { DWORD c = s[x]; q[x] = (unsigned short)(((c >> 9) & 0x7C00) | ((c >> 6) & 0x03E0) | ((c >> 3) & 0x001F)); } }
}

/* The screen's stored pixel format, found by trial on a real device bitmap:
 * a known colour converted here and written raw must read back as that
 * colour with GetPixel (one pixel through the system's own conversion,
 * without the DIB machinery). */
static int scrtry17(HDC mdc, HBITMAP cb, LONG wb)
{
    typedef COLORREF (WINAPI *P_GP)(HDC, int, int);
    static P_GP gp; DWORD px[8]; BYTE raw[64]; int i, dr, dg, db; HGDIOBJ old; COLORREF c;
    if (!gp) gp = (P_GP)G17("GetPixel");
    if (!gp || wb <= 0 || wb > (LONG)sizeof raw) return 0;
    for (i = 0; i < 8; i++) px[i] = 0x00C86432UL;                                 /* R 200, G 100, B 50 */
    memset(raw, 0, sizeof raw);
    conv17(px, raw, 8);
    if (r_SetBitmapBits(cb, (DWORD)wb, raw) != wb) return 0;
    old = r_SelectObject(mdc, cb);
    if (!old) return 0;
    c = gp(mdc, 3, 0);
    r_SelectObject(mdc, old);
    if (c == CLR_INVALID) return 0;
    dr = (int)GetRValue(c) - 200; dg = (int)GetGValue(c) - 100; db = (int)GetBValue(c) - 50;
    if (dr < 0) dr = -dr; if (dg < 0) dg = -dg; if (db < 0) db = -db;
    return dr <= 8 && dg <= 8 && db <= 8;
}

static void scrfmt17(HDC dc)
{
    typedef int (WINAPI *P_GO)(HGDIOBJ, int, void *);
    P_GO go = (P_GO)G17("GetObjectA");
    BITMAP b; HBITMAP cb; HDC mdc; int bpp;
    g_scr.state = -1;
    realraw17();
    if (!go || !r_GetBitmapBits || !r_SetBitmapBits || !r_BitBlt || !r_SelectObject) return;
    bpp = GetDeviceCaps(dc, BITSPIXEL) * GetDeviceCaps(dc, PLANES);
    if ((bpp == 4 || bpp == 8) && fewfmt17()) { g_scr.bpp = g_scr.caps = g_scr.bmbits = bpp; g_scr.state = 1; return; }
    if (bpp != 15 && bpp != 16 && bpp != 24 && bpp != 32) return;
    cb = CreateCompatibleBitmap(dc, 8, 1);
    mdc = CreateCompatibleDC(dc);
    memset(&b, 0, sizeof b);
    if (cb && mdc && go(cb, sizeof b, &b) && b.bmPlanes == 1) {
        g_scr.bpp = b.bmBitsPixel == 15 ? 16 : b.bmBitsPixel; g_scr.caps = bpp; g_scr.bmbits = b.bmBitsPixel;
        if (g_scr.bpp == 16) {
            g_scr.g6 = 1;                                    /* 5-6-5 ... */
            if (scrtry17(mdc, cb, b.bmWidthBytes)) g_scr.state = 1;
            else { g_scr.g6 = 0; if (scrtry17(mdc, cb, b.bmWidthBytes)) g_scr.state = 1; }   /* ... or 5-5-5 */
        } else if (g_scr.bpp == 24 || g_scr.bpp == 32) {
            g_scr.g6 = 0;
            if (scrtry17(mdc, cb, b.bmWidthBytes)) g_scr.state = 1;
        }
    }
    if (mdc) DeleteDC(mdc);
    if (cb) DeleteObject(cb);
}

/* h rows of w pixels, the first at `top`, the next `step` bytes on, to
 * (dx, dy) of a display DC.  0 = not done (the caller uses the system). */
static int g_nomix17;                   /* (under the lock: the nearest colours only, as GDI does it) */
static int present17(HDC dc, int dx, int dy, int w, int h, const BYTE *top, long step)
{
    typedef int (WINAPI *P_GO)(HGDIOBJ, int, void *);
    typedef DWORD (WINAPI *P_GOT)(HGDIOBJ);
    static P_GOT got; BITMAP b; int y, ok = 0, bw = w; DWORD need; HGDIOBJ old; PR17 *p = &g_pr.b[5];
    if (w <= 0 || h <= 0 || w > 16384 || h > 16384) return 0;
    if (!got) got = (P_GOT)G17("GetObjectType");
    if (!got || got(dc) != 3 /* OBJ_DC */) return 0;
    lock17();
    if (!g_scr.state) scrfmt17(dc);
    if (g_scr.state != 1 || GetDeviceCaps(dc, BITSPIXEL) * GetDeviceCaps(dc, PLANES) != g_scr.caps || (g_scr.bpp <= 8 && !defpal17(dc))) { unlock17(); return 0; }
    if (!g_pr.mdc) g_pr.mdc = CreateCompatibleDC(dc);
    if (w <= 512) for (p = g_pr.b, bw = 32; bw < w; bw *= 2) p++;
    if (g_pr.mdc && (!p->bm || p->w != bw || p->h < h)) {
        P_GO go = (P_GO)G17("GetObjectA");
        if (p->bm) DeleteObject(p->bm);
        p->h = h > 32 ? h : 32; p->bm = CreateCompatibleBitmap(dc, bw, p->h); p->w = bw; p->rowbytes = 0;
        memset(&b, 0, sizeof b);
        if (p->bm && go && go(p->bm, sizeof b, &b) && b.bmPlanes == 1 && b.bmBitsPixel == g_scr.bmbits)
            p->rowbytes = (DWORD)b.bmWidthBytes;
    }
    need = p->rowbytes * (DWORD)h;
    if (g_pr.mdc && p->bm && p->rowbytes >= ((DWORD)w * (DWORD)g_scr.bpp + 7) / 8) {
        if (g_pr.bufsz < need) {
            if (g_pr.buf) VirtualFree(g_pr.buf, 0, MEM_RELEASE);
            g_pr.buf = (BYTE *)VirtualAlloc(NULL, need, MEM_COMMIT, PAGE_READWRITE);
            g_pr.bufsz = g_pr.buf ? need : 0;
        }
        if (g_pr.buf) {
            if (g_scr.bpp > 8 || g_nomix17 || !mixall17(top, step, w, h, g_pr.buf, p->rowbytes, dx, dy))
                for (y = 0; y < h; y++) conv17((const DWORD *)(top + (long)y * step), g_pr.buf + (DWORD)y * p->rowbytes, w);
            if (r_SetBitmapBits(p->bm, need, g_pr.buf) == (LONG)need) {
                old = r_SelectObject(g_pr.mdc, p->bm);
                if (old) {
                    ok = r_BitBlt(dc, dx, dy, w, h, g_pr.mdc, 0, 0, SRCCOPY) != 0;
                    r_SelectObject(g_pr.mdc, old);
                }
            }
        }
    }
    unlock17();
    return ok;
}

/* the same onto a DIB section: its pixels are the picture's.  0 = not done */
static int store17(HDC dc, int x, int y, int w, int h, const BYTE *top, long step)
{
    RX17_DIB *d; RECT c; int k, n, ok = 0;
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
    unlock17();
    return ok;
}

/* a plain 32-bit BI_RGB header? returns the height (always > 0), sets *topdown */
static int hdr32_17(const BITMAPINFO *bi, int *topdown)
{
    const BITMAPINFOHEADER *h = bi ? &bi->bmiHeader : NULL;
    if (!h || h->biSize < sizeof(BITMAPINFOHEADER) || h->biPlanes != 1 || h->biBitCount != 32 ||
        h->biCompression != BI_RGB || h->biWidth <= 0 || h->biHeight == 0) return 0;
    *topdown = h->biHeight < 0;
    return h->biHeight < 0 ? -h->biHeight : h->biHeight;
}

/* An unscaled part of a picture as 32-bit rows for present17 and store17: of
 * a 32-bit one its own rows, of any other plain format (1 to 24 bits, no
 * compression, a colour table of RGB) a converted copy.  Rows and columns
 * count from the picture's top left corner. */
static int picsize17(const BITMAPINFO *bi, UINT use, int *w, int *h, int *td)   /* the format's bits, 0 = GDI's work */
{
    const BITMAPINFOHEADER *b = bi ? &bi->bmiHeader : NULL; int bpp;
    if (!b) return 0;
    if (b->biSize == sizeof(BITMAPCOREHEADER)) {
        const BITMAPCOREHEADER *c = (const BITMAPCOREHEADER *)bi;
        *w = c->bcWidth; *h = c->bcHeight; *td = 0; bpp = c->bcPlanes == 1 ? c->bcBitCount : 0;
    } else {
        if (b->biSize < sizeof(BITMAPINFOHEADER) || b->biPlanes != 1 || b->biCompression != BI_RGB) return 0;
        *w = b->biWidth; *h = b->biHeight < 0 ? -b->biHeight : b->biHeight; *td = b->biHeight < 0; bpp = b->biBitCount;
    }
    if (*w <= 0 || *h <= 0 || (bpp <= 8 && use != DIB_RGB_COLORS)) return 0;
    return bpp == 1 || bpp == 4 || bpp == 8 || bpp == 16 || bpp == 24 || bpp == 32 ? bpp : 0;
}
/* first: the memory row of the part's top row; dir: +1 or -1 to the next one down */
static int pic17(PIC17 *p, const BITMAPINFO *bi, int bpp, int width, const void *bits, long first, int dir, int xs, int w, int h)
{
    long st = ((long)width * bpp + 31) / 32 * 4; const BYTE *r = (const BYTE *)bits + first * st; DWORD pal[256], *o; int x, y;
    p->tmp = NULL;
    if (bpp == 32) { p->top = r + (long)xs * 4; p->step = dir * st; return 1; }
    if (bpp <= 8) {
        const BYTE *q = (const BYTE *)bi + bi->bmiHeader.biSize; int core = bi->bmiHeader.biSize == sizeof(BITMAPCOREHEADER), n = 1 << bpp, k;
        if (!core && bi->bmiHeader.biClrUsed && bi->bmiHeader.biClrUsed < (DWORD)n) n = (int)bi->bmiHeader.biClrUsed;
        memset(pal, 0, sizeof pal);
        for (k = 0; k < n; k++, q += core ? 3 : 4) pal[k] = q[0] | ((DWORD)q[1] << 8) | ((DWORD)q[2] << 16);
    }
    p->heap = (DWORD)w * (DWORD)h <= 8192;
    o = p->tmp = (DWORD *)(p->heap ? HeapAlloc(GetProcessHeap(), 0, (SIZE_T)w * h * 4) : VirtualAlloc(NULL, (SIZE_T)w * h * 4, MEM_COMMIT, PAGE_READWRITE));
    if (!o) return 0;
    for (y = 0; y < h; y++, r += dir * st) {
        if (bpp == 24) { const BYTE *q = r + (long)xs * 3; for (x = 0; x < w; x++, q += 3) *o++ = q[0] | ((DWORD)q[1] << 8) | ((DWORD)q[2] << 16); }
        else if (bpp == 16) { const WORD *q = (const WORD *)r + xs; for (x = 0; x < w; x++) { DWORD v = q[x]; *o++ = ((v & 0x7C00) << 9) | ((v & 0x7000) << 4) | ((v & 0x03E0) << 6) | ((v & 0x0380) << 1) | ((v & 0x1F) << 3) | ((v & 0x1C) >> 2); } }
        else if (bpp == 8) { const BYTE *q = r + xs; for (x = 0; x < w; x++) *o++ = pal[q[x]]; }
        else if (bpp == 4) for (x = xs; x < xs + w; x++) *o++ = pal[x & 1 ? r[x >> 1] & 15 : r[x >> 1] >> 4];
        else for (x = xs; x < xs + w; x++) *o++ = pal[r[x >> 3] >> (7 - (x & 7)) & 1];
    }
    p->top = (const BYTE *)p->tmp; p->step = (long)w * 4;
    return 1;
}
/* the part goes where dc draws: into a section or onto the screen.  0 = GDI's work */
static int show17(HDC dc, int xd, int yd, const BITMAPINFO *bi, int bpp, int width, const void *bits, long first, int dir, int xs, int w, int h)
{
    PIC17 p; int ok = 0, sec = by_dc(dc) != NULL;
    if (!sec && bpp != 32 && host_cds17()) return 0;             /* (a system with sections converts by itself) */
    if (pic17(&p, bi, bpp, width, bits, first, dir, xs, w, h)) ok = sec ? store17(dc, xd, yd, w, h, p.top, p.step) : present17(dc, xd, yd, w, h, p.top, p.step);
    picend17(&p);
    return ok;
}

/* sw x sh pixels (the first row at top, step bytes to the next) drawn wd x hd large at
 * (xd, yd), a negative size mirrored: made here from the true colours, for a section and
 * for a display of few colours.  GDI would scale what its bitmap holds, the few colours,
 * pattern and all.  In the mode HALFTONE a smaller picture is the average of what falls
 * together.  0 = GDI's work */
static int scale17(HDC dc, int xd, int yd, int wd, int hd, const BYTE *top, long step, int sw, int sh)
{
    int mx = wd < 0, my = hd < 0, w = mx ? -wd : wd, h = my ? -hd : hd, half = GetStretchBltMode(dc) == 4 /* HALFTONE */ && w <= sw && h <= sh && (w < sw || h < sh), x, y, i, j, k, ok = 0, vw, vh, *cx;
    RECT c; DWORD *o, *q; XFORM m;
    if (!w || !h || w > 0x7FFF || h > 0x7FFF || sw <= 0 || sh <= 0 || GetMapMode(dc) != MM_TEXT) return 0;
    if (!by_dc(dc) && !rexsh_few_dc(dc)) return 0;
    if (GetWorldTransform(dc, &m) && (m.eM11 != 1.0f || m.eM22 != 1.0f || m.eM12 != 0.0f || m.eM21 != 0.0f)) return 0;
    if (mx) xd -= w - 1;
    if (my) yd -= h - 1;
    if (GetClipBox(dc, &c) == ERROR) return 0;                 /* only what can be seen */
    if (c.left < xd) c.left = xd;
    if (c.top < yd) c.top = yd;
    if (c.right > xd + w) c.right = xd + w;
    if (c.bottom > yd + h) c.bottom = yd + h;
    vw = (int)(c.right - c.left); vh = (int)(c.bottom - c.top);
    if (vw <= 0 || vh <= 0) return 1;
    o = (DWORD *)VirtualAlloc(NULL, (SIZE_T)vw * vh * 4 + (SIZE_T)(vw + 1) * 8 + (half ? (SIZE_T)vw * 16 : 0), MEM_COMMIT, PAGE_READWRITE);
    if (!o) return 0;
    cx = (int *)(o + (SIZE_T)vw * vh);                         /* the source columns of each column: first, end */
    for (x = 0; x < vw; x++) {
        i = (int)c.left - xd + x; if (mx) i = w - 1 - i;
        if (half) { j = MulDiv(i + 1, sw, w); k = (int)((double)i * sw / w); if (j > sw) j = sw; if (k >= sw) k = sw - 1; if (j <= k) j = k + 1; }
        else { k = (int)(((double)i + 0.5) * sw / w); if (k >= sw) k = sw - 1; j = k + 1; }
        cx[x * 2] = k; cx[x * 2 + 1] = j;
    }
    for (q = o, y = 0; y < vh; y++, q += vw) {
        i = (int)c.top - yd + y; if (my) i = h - 1 - i;
        if (!half) {
            const DWORD *s; k = (int)(((double)i + 0.5) * sh / h); if (k >= sh) k = sh - 1;
            s = (const DWORD *)(top + (long)k * step);
            for (x = 0; x < vw; x++) q[x] = s[cx[x * 2]];
        } else {
            DWORD *a = (DWORD *)(cx + (vw + 1) * 2), *t; int n;       /* sums of blue, green, red; the pixels' number */
            j = MulDiv(i + 1, sh, h); k = (int)((double)i * sh / h);
            if (j > sh) j = sh;
            if (k >= sh) k = sh - 1;
            if (j <= k) j = k + 1;
            memset(a, 0, (size_t)vw * 16);
            for (; k < j; k++) {
                const DWORD *s = (const DWORD *)(top + (long)k * step);
                for (t = a, x = 0; x < vw; x++, t += 4) for (n = cx[x * 2]; n < cx[x * 2 + 1]; n++) { DWORD v = s[n]; t[0] += v & 255; t[1] += (v >> 8) & 255; t[2] += (v >> 16) & 255; t[3]++; }
            }
            for (t = a, x = 0; x < vw; x++, t += 4) q[x] = t[0] / t[3] | (t[1] / t[3] << 8) | (t[2] / t[3] << 16);
        }
    }
    ok = by_dc(dc) ? store17(dc, (int)c.left, (int)c.top, vw, vh, (const BYTE *)o, (long)vw * 4) : present17(dc, (int)c.left, (int)c.top, vw, vh, (const BYTE *)o, (long)vw * 4);
    VirtualFree(o, 0, MEM_RELEASE);
    return ok;
}

REXAPI int WINAPI rex_StretchDIBits(HDC dc, int xd, int yd, int wd, int hd, int xs, int ys, int ws, int hs,
                                    const void *bits, const BITMAPINFO *bi, UINT use, DWORD rop)
{
    typedef int (WINAPI *P)(HDC, int, int, int, int, int, int, int, int, const void *, const BITMAPINFO *, UINT, DWORD);
    RX17_DIB *d; int r, W, H, bpp, td = 0; BF17 b; const BITMAPINFO *q; FEW333 f9;
    REAL17(f, "GDI32.DLL", "StretchDIBits")
    GTR("StretchDIBits", dc, NULL, 12, xd);
    if ((q = rexsh_few9dib(dc, NULL, bi, &bits, (UINT)(bi && bi->bmiHeader.biHeight < 0 ? -bi->bmiHeader.biHeight : bi ? bi->bmiHeader.biHeight : 0), use, &f9)) != NULL) {
        r = f(dc, xd, yd, wd, hd, xs, ys, ws, hs, bits, q, use, rop); VirtualFree(f9.mem, 0, MEM_RELEASE); return r;
    }
    if (nine17()) {                                                                             /* what follows is for Windows NT 3.x */
        r = f(dc, xd, yd, wd, hd, xs, ys, ws, hs, bits, bi, use, rop);
        if (r > 0 && rop == SRCCOPY && bi && bi->bmiHeader.biSize >= sizeof(BITMAPINFOHEADER) && bi->bmiHeader.biBitCount != 32) rexsh_nofourth9(dc, NULL, xd, yd, wd, hd);
        return r;
    }
    if ((q = plain_bf17(bi, &bits, (UINT)(bi && bi->bmiHeader.biHeight < 0 ? -bi->bmiHeader.biHeight : bi ? bi->bmiHeader.biHeight : 0), use, &b)) != NULL) {
        r = rex_StretchDIBits(dc, xd, yd, wd, hd, xs, ys, ws, hs, bits, q, use, rop);
        if (b.tmp) VirtualFree(b.tmp, 0, MEM_RELEASE);
        return r;
    } else if (b.bad) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    if (bits && rop == SRCCOPY && wd == ws && wd > 0 && hd == hs && hd != 0 && xs >= 0 && (bpp = picsize17(bi, use, &W, &H, &td)) != 0 && xs + wd <= W) {
        if (hd > 0 && !td && ys >= 0 && ys + hd <= H) {
            /* bottom-up, ys counted from its bottom row: the rectangle's top row is scan line ys+hd-1 */
            if (show17(dc, xd, yd, bi, bpp, W, bits, ys + hd - 1, -1, xs, wd, hd)) return hd;
        } else if (hd > 0 && td && ys == 0 && hd == H) {
            if (show17(dc, xd, yd, bi, bpp, W, bits, 0, 1, xs, wd, hd)) return hd;               /* the whole top-down image */
        } else if (hd < 0 && td && bpp == 32 && !by_dc(dc)) {
            /* cairo's upload_box: StretchDIBits(dc, x, y+h-1, w, -h, sx, H-(sy-1), w, -h): rows
             * sy .. sy+h-1 of the top-down image go to rows y .. y+h-1 */
            int h = -hd, y0 = yd - h + 1, t0 = H - ys + 1;
            if (t0 >= 0 && t0 + h <= H && show17(dc, xd, y0, bi, bpp, W, bits, t0, 1, xs, wd, h)) return h;
        }
    } else if (bits && rop == SRCCOPY && ws > 0 && hs > 0 && wd && hd && xs >= 0 && ys >= 0 && !host_cds17() && (by_dc(dc) || rexsh_few_dc(dc)) &&
               (bpp = picsize17(bi, use, &W, &H, &td)) != 0 && xs + ws <= W && ys + hs <= H && (!td || (ys == 0 && hs == H))) {
        PIC17 p; int ok = 0;
        if (pic17(&p, bi, bpp, W, bits, td ? 0 : ys + hs - 1, td ? 1 : -1, xs, ws, hs)) ok = scale17(dc, xd, yd, wd, hd, p.top, p.step, ws, hs);
        picend17(&p);
        if (ok) return hs;
    }
    d = pre17(dc, NULL);
    r = ((P)f)(dc, xd, yd, wd, hd, xs, ys, ws, hs, bits, bi, use, rop);
    post17(d);
    /* 32-bit pixels into a 32-bit DIB section, unscaled: the program's pixels
     * as they are, alpha included, where the DC's clipping lets them */
    if (r && d && d->bpp == 32 && bits && rop == SRCCOPY && use == DIB_RGB_COLORS && wd == ws && wd > 0 && hd == hs && hd > 0 &&
        xs >= 0 && ys >= 0 && (H = hdr32_17(bi, &td)) != 0 && xs + wd <= bi->bmiHeader.biWidth && ys + hd <= H) {
        long sst = (long)bi->bmiHeader.biWidth * 4;
        store17(dc, xd, yd, wd, hd, (const BYTE *)bits + sst * (td ? ys : ys + hd - 1) + (long)xs * 4, td ? sst : -sst);
    }
    return r;
}

REXAPI int WINAPI rex_SetDIBitsToDevice(HDC dc, int xd, int yd, DWORD w, DWORD h, int xs, int ys, UINT start, UINT lines,
                                        const void *bits, const BITMAPINFO *bi, UINT use)
{
    typedef int (WINAPI *P)(HDC, int, int, DWORD, DWORD, int, int, UINT, UINT, const void *, const BITMAPINFO *, UINT);
    RX17_DIB *d; int r, W, H, bpp, td = 0; BF17 b; const BITMAPINFO *q; FEW333 f9;
    REAL17(f, "GDI32.DLL", "SetDIBitsToDevice")
    GTR("SetDIBitsToDevice", dc, NULL, 11, xd);
    if ((q = rexsh_few9dib(dc, NULL, bi, &bits, lines, use, &f9)) != NULL) { r = f(dc, xd, yd, w, h, xs, ys, start, lines, bits, q, use); VirtualFree(f9.mem, 0, MEM_RELEASE); return r; }
    if (nine17()) return f(dc, xd, yd, w, h, xs, ys, start, lines, bits, bi, use);
    if ((q = plain_bf17(bi, &bits, lines, use, &b)) != NULL) {
        r = rex_SetDIBitsToDevice(dc, xd, yd, w, h, xs, ys, start, lines, bits, q, use);
        if (b.tmp) VirtualFree(b.tmp, 0, MEM_RELEASE);
        return r;
    } else if (b.bad) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    if (bits && (int)w > 0 && (int)h > 0 && xs >= 0 && ys >= 0 && lines && lines <= 0x7FFF && start <= 0x7FFF && (bpp = picsize17(bi, use, &W, &H, &td)) != 0 && xs + (int)w <= W && ys + (int)h <= H) {
        if (!td) {
            /* bottom-up, in bands: scan lines start .. start+lines-1 are at bits; those of ys .. ys+h-1 are wanted */
            int lo = ys > (int)start ? ys : (int)start, hi = ys + (int)h < (int)(start + lines) ? ys + (int)h : (int)(start + lines);
            if (hi <= lo) return (int)lines;
            if (show17(dc, xd, yd + ys + (int)h - hi, bi, bpp, W, bits, hi - 1 - (long)start, -1, xs, (int)w, hi - lo)) return (int)lines;
        } else if (ys == 0 && (int)h == H && !start && lines == (UINT)H) { if (show17(dc, xd, yd, bi, bpp, W, bits, 0, 1, xs, (int)w, (int)h)) return (int)lines; }
    }
    d = pre17(dc, NULL);
    r = ((P)f)(dc, xd, yd, w, h, xs, ys, start, lines, bits, bi, use);
    post17(d);
    return r;
}

/* gdi32: one destination DC */
/* A solid colour into a section, as it is: GDI's bitmap behind it would mix
 * the colour from those the display has, and where the old pixel is stored as
 * the same one the comparison (sync17) sees nothing drawn.  c: 0x00RRGGBB;
 * inv: the bits are turned round instead.  0 = not done here. */
#define BGR17(c) (((DWORD)(c) & 0xFF) << 16 | ((DWORD)(c) & 0xFF00) | ((DWORD)(c) >> 16 & 0xFF))
COLORREF rexsh_plain_colour(COLORREF c);                                     /* shimapi158.c */
static int fill17(HDC dc, int x, int y, int w, int h, DWORD c, int inv)
{
    RX17_DIB *d; RECT r; int k, i, ok = 0, z, x0 = x, y0 = y, w0 = w, h0 = h;
    if (!g_n || w <= 0 || h <= 0) return 0;
    lock17();
    if ((d = plainx17(dc, &r, 4 | RGN17)) != NULL && d->bpp <= 8) {
        /* a colour the section does not have is mixed by GDI; black and white as
         * raster operations are the first and the last index, whatever colour
         * those are */
        BYTE v = c == 0xFFFFFFFFUL ? 255 : c == 0xFF000000UL ? 0 : neari17(c);
        if (!inv && c <= 0xFFFFFFUL && !(g_tab.n > v && (((DWORD)g_tab.q[v].rgbRed << 16) | ((DWORD)g_tab.q[v].rgbGreen << 8) | g_tab.q[v].rgbBlue) == c)) { c = BGR17(rexsh_plain_colour(BGR17(c))); v = neari17(c); }      /* (the plain one next to it) */
        if (inv || c > 0xFFFFFFUL || (g_tab.n > v && (((DWORD)g_tab.q[v].rgbRed << 16) | ((DWORD)g_tab.q[v].rgbGreen << 8) | g_tab.q[v].rgbBlue) == c)) {
            ok = 1;
            for (z = 0; z < NCLIP17(d); z++) if (r = edge17(d, z), x = x0, y = y0, w = w0, h = h0, sect17(&r, &x, &y, &w, &h)) for (k = 0; k < h; k++) {
                BYTE *o = LN17(d, y + k); int a = x + d->pdx, e = a + w;
                if (d->bpp == 8 && !inv) { memset(o + a, v, (size_t)w); continue; }
                for (; a < e; a++) {
                    if (d->bpp == 4 && !inv && !(a & 1) && e - a >= 2) { memset(o + a / 2, (v & 15) * 17, (size_t)((e - a) / 2)); a += (e - a) / 2 * 2 - 1; continue; }
                    setidx17(o, d->bpp, a, inv ? (BYTE)~IDX17(o, d->bpp, a) : v);
                }
            }
        }
    } else if (d) {
        ok = 1; if (c == 0xFF000000UL) c = 0;
        for (z = 0; z < NCLIP17(d); z++) if (r = edge17(d, z), x = x0, y = y0, w = w0, h = h0, sect17(&r, &x, &y, &w, &h)) for (k = 0; k < h; k++) {
            BYTE *o = AT17(d, x, y + k);
            if (inv) for (i = 0; i < w * (d->bpp / 8); i++) o[i] = (BYTE)~o[i];
            else if (d->bpp == 32) { DWORD *q = (DWORD *)o; for (i = 0; i < w; i++) q[i] = c; }
            else if (k) memcpy(o, AT17(d, x, y), (size_t)w * (d->bpp / 8));
            else for (i = 0; i < w; i++) put32_17(o, d->bpp, i, c);
        }
    }
    unlock17();
    return ok;
}
#define RGBREF17(c) (((c) & 0xFD000000UL) == 0)         /* a colour, not a palette index */
int rexsh_dib_fill(HDC dc, const RECT *rc, COLORREF c)  /* for ExtTextOut's opaque rectangle (shimapi18.c) */
{ return g_n && rc && RGBREF17(c) && fill17(dc, rc->left, rc->top, rc->right - rc->left, rc->bottom - rc->top, BGR17(c), 0); }
/* The colour a brush was asked for with, where the brush itself has the plain
 * one of the display next to it (CreateSolidBrush, shimapi158.c).  A picture of
 * 24 or 32 bits gets the asked one: Eclipse fills one with 7D0000h, draws on it
 * and looks for the points that are 7D0000h still - they had become 800000h,
 * and its trim had dark red corners (seen on NT 3.1). */
static struct { HGDIOBJ b; COLORREF c; } g_ask[512];
#define ASK17(b) ((((DWORD)(ULONG_PTR)(b)) ^ ((DWORD)(ULONG_PTR)(b) >> 9)) & 511)
void rexsh_brush_note(HBRUSH b, COLORREF c)
{
    int i, k = (int)ASK17(b), at = k;
    if (!b) return;
    lock17();
    for (i = 0; i < 8; i++) { int j = (k + i) & 511; if (g_ask[j].b == (HGDIOBJ)b || !g_ask[j].b) { at = j; break; } }
    g_ask[at].b = (HGDIOBJ)b; g_ask[at].c = c; if (g_brh == b) g_brh = NULL;
    unlock17();
}
static int asked17(HGDIOBJ b, COLORREF *c, int drop)        /* 1 = noted; drop: the brush is gone */
{
    int i, k = (int)ASK17(b), r = 0;
    if (!b) return 0;
    lock17();
    for (i = 0; i < 8; i++) { int j = (k + i) & 511; if (g_ask[j].b == b) { if (c) *c = g_ask[j].c; if (drop) g_ask[j].b = NULL; r = 1; if (!drop) break; } }
    unlock17();
    return r;
}
/* the colour of a solid brush; asked once as long as it is the same brush */
static int solid17(HBRUSH b, DWORD *c)
{
    typedef int (WINAPI *P_GO)(HGDIOBJ, int, void *); static P_GO go; LOGBRUSH l; int hit;
    lock17(); hit = b && b == g_brh; if (hit) *c = g_brc; unlock17();
    if (hit) return 1;
    if (!go) go = (P_GO)G17("GetObjectA");
    if (!b || !go || !go(b, sizeof l, &l) || l.lbStyle != BS_SOLID || !RGBREF17(l.lbColor)) return 0;
    asked17((HGDIOBJ)b, &l.lbColor, 0);
    *c = BGR17(l.lbColor);
    lock17(); g_brc = *c; g_brh = b; unlock17();
    return 1;
}
REXAPI BOOL WINAPI rex_PatBlt(HDC dc, int x, int y, int w, int h, DWORD rop)
{
    RX17_DIB *d; BOOL r; DWORD c;
    REAL17(f, "GDI32.DLL", "PatBlt")
    GTR("PatBlt", dc, NULL, 5, x);
    if (g_n && w > 0 && h > 0 && by_dc(dc)) {
        if (rop == BLACKNESS || rop == WHITENESS) { if (fill17(dc, x, y, w, h, rop == WHITENESS ? 0xFFFFFFFFUL : 0xFF000000UL, 0)) return TRUE; }
        else if (rop == DSTINVERT) { if (fill17(dc, x, y, w, h, 0, 1)) return TRUE; }
        else if (rop == PATCOPY && solid17((HBRUSH)GetCurrentObject(dc, OBJ_BRUSH), &c) && fill17(dc, x, y, w, h, c, 0)) return TRUE;
    }
    d = pre17(dc, NULL);
    r = ((BOOL (WINAPI *)(HDC, int, int, int, int, DWORD))f)(dc, x, y, w, h, rop);
    post17(d);
    return r;
}
/* one pixel: 1 = done (*c: the colour that is there, CLR_INVALID outside) */
static int pixel17(HDC dc, int x, int y, COLORREF *c, int put)
{
    RX17_DIB *d; RECT r; int ok = 0; const BYTE *p; DWORD v;
    if (!g_n) return 0;
    lock17();
    if ((d = plainx17(dc, &r, 1)) != NULL) {
        ok = 1;
        if (x < r.left || y < r.top || x >= r.right || y >= r.bottom) *c = CLR_INVALID;
        else {
            if (put) put32_17(LN17(d, y), d->bpp, x + d->pdx, BGR17(*c)); /* (the answer: the colour as it is stored) */

            p = AT17(d, x, y);
            if (d->bpp == 32) v = *(const DWORD *)p; else if (d->bpp == 24) v = p[0] | ((DWORD)p[1] << 8) | ((DWORD)p[2] << 16);
            else if (d->bpp <= 8) { p = LN17(d, y); v = IDX17(p, d->bpp, x + d->pdx); v = (int)v < nct17(d) ? ((DWORD)ct17(d)[v].rgbRed << 16) | ((DWORD)ct17(d)[v].rgbGreen << 8) | ct17(d)[v].rgbBlue : 0; }
            else { v = *(const WORD *)p; v = ((v & 0x7C00) << 9) | ((v & 0x7000) << 4) | ((v & 0x03E0) << 6) | ((v & 0x0380) << 1) | ((v & 0x1F) << 3) | ((v & 0x1C) >> 2); }
            *c = BGR17(v);
        }
    }
    unlock17();
    return ok;
}
REXAPI COLORREF WINAPI rex_SetPixel(HDC dc, int x, int y, COLORREF c)
{
    RX17_DIB *d; COLORREF r = c;
    REAL17(f, "GDI32.DLL", "SetPixel")
    if (g_n && RGBREF17(c) && pixel17(dc, x, y, &r, 1)) return r;
    d = pre17(dc, NULL);
    r = ((COLORREF (WINAPI *)(HDC, int, int, COLORREF))f)(dc, x, y, c);
    post17(d);
    return r;
}
REXAPI BOOL WINAPI rex_SetPixelV(HDC dc, int x, int y, COLORREF c)
{
    RX17_DIB *d; COLORREF k = c; BOOL r;
    REAL17(f, "GDI32.DLL", "SetPixelV")
    if (g_n && RGBREF17(c) && pixel17(dc, x, y, &k, 1)) return k != CLR_INVALID;
    d = pre17(dc, NULL);
    r = ((BOOL (WINAPI *)(HDC, int, int, COLORREF))f)(dc, x, y, c);
    post17(d);
    return r;
}
/* TextOut: characters the font lacks come from another one (shimapi148.c) */
int rexsh_fb_needed(HDC dc, const WCHAR *s, int n);
int rexsh_fb_ansi(HDC dc, LPCSTR s, int n, WCHAR **w, int *wn);
BOOL rexsh_fb_out(HDC dc, int x, int y, UINT opt, const RECT *rc, const WCHAR *s, UINT n, const INT *dx);
REXAPI BOOL WINAPI rex_TextOutW(HDC dc, int x, int y, LPCWSTR s, int n)
{
    static FARPROC f; RX17_DIB *d; BOOL r;
    if (!f) f = p17("GDI32.DLL", "TextOutW");
    if (!f) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
    d = pre17(dc, NULL);
    if (n > 0 && rexsh_fb_needed(dc, s, n)) r = rexsh_fb_out(dc, x, y, 0, NULL, s, (UINT)n, NULL);
    else r = ((BOOL (WINAPI *)(HDC, int, int, LPCWSTR, int))f)(dc, x, y, s, n);
    post17(d);
    return r;
}
REXAPI BOOL WINAPI rex_TextOutA(HDC dc, int x, int y, LPCSTR s, int n)
{
    static FARPROC f; RX17_DIB *d; BOOL r; WCHAR *w; int wn;
    if (!f) f = p17("GDI32.DLL", "TextOutA");
    if (!f) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
    d = pre17(dc, NULL);
    if (rexsh_fb_ansi(dc, s, n, &w, &wn)) { r = rexsh_fb_out(dc, x, y, 0, NULL, w, (UINT)wn, NULL); HeapFree(GetProcessHeap(), 0, w); }
    else r = ((BOOL (WINAPI *)(HDC, int, int, LPCSTR, int))f)(dc, x, y, s, n);
    post17(d);
    return r;
}
/* ExtTextOutA / ExtTextOutW: shimapi18.c (they also translate glyph indices) */
W3("GDI32.DLL", LineTo)
W3("GDI32.DLL", Polyline)
W3("GDI32.DLL", PolylineTo)
W3("GDI32.DLL", Polygon)
W4("GDI32.DLL", PolyPolygon)
W4("GDI32.DLL", PolyPolyline)
W3("GDI32.DLL", PolyBezier)
W3("GDI32.DLL", PolyBezierTo)
W5("GDI32.DLL", Rectangle)
W5("GDI32.DLL", Ellipse)
W7("GDI32.DLL", RoundRect)
W9("GDI32.DLL", Arc)
W9("GDI32.DLL", Pie)
W9("GDI32.DLL", Chord)
W3("GDI32.DLL", FillRgn)
W5("GDI32.DLL", FrameRgn)
W2("GDI32.DLL", PaintRgn)
W2("GDI32.DLL", InvertRgn)
W5("GDI32.DLL", ExtFloodFill)
W4("GDI32.DLL", FloodFill)
W1("GDI32.DLL", FillPath)
W1("GDI32.DLL", StrokePath)
W1("GDI32.DLL", StrokeAndFillPath)
W4("GDI32.DLL", PolyDraw)
/* PolyTextOut: Windows 9x has the name only (error 120).  One text after the other there: that is what it does */
BOOL WINAPI rex_ExtTextOutA(HDC, int, int, UINT, const RECT *, LPCSTR, UINT, const INT *); BOOL WINAPI rex_ExtTextOutW(HDC, int, int, UINT, const RECT *, LPCWSTR, UINT, const INT *);      /* shimapi18.c */
#define PTO(name, one, ch) REXAPI BOOL WINAPI rex_##name(HDC dc, const POLYTEXT##ch *t, int n) \
{ int i; BOOL r = TRUE; \
  if (GetVersion() & 0x80000000UL) { for (i = 0; i < n && r; i++) r = rex_##one(dc, t[i].x, t[i].y, t[i].uiFlags, &t[i].rcl, t[i].lpstr, t[i].n, t[i].pdx); return r; } \
  { RX17_DIB *d; REAL17(f, "GDI32.DLL", #name) GTR(#name, dc, NULL, 2, n); d = pre17(dc, NULL); r = ((BOOL (WINAPI *)(HDC, const POLYTEXT##ch *, int))f)(dc, t, n); post17(d); return r; } }
PTO(PolyTextOutA, ExtTextOutA, A)
PTO(PolyTextOutW, ExtTextOutW, W)
W9("GDI32.DLL", ArcTo)
W6("GDI32.DLL", AngleArc)
W2("GDI32.DLL", PlayMetaFile)
W3("GDI32.DLL", PlayEnhMetaFile)
W4("GDI32.DLL", PlayMetaFileRecord)
W4("GDI32.DLL", PlayEnhMetaFileRecord)
/* what changes a DC's coordinates or its clipping (plain17 looks again) */
/* Windows NT 3.1 answers COMPLEXREGION for every region it makes of a DC's
 * clip region, an empty one and a plain rectangle included (CLPTEST: 7, 12,
 * 32, 33, 37).  Office 2007 does not draw what NULLREGION says is empty. */
int rexsh_region_kind(HDC dc, int t)
{
    static int flat = -1; HRGN r; RECT c;
    if (t != COMPLEXREGION) return t;
    if (flat < 0) {
        HDC m = CreateCompatibleDC(NULL); int (WINAPI *f)(HDC, int, int, int, int) = (int (WINAPI *)(HDC, int, int, int, int))G17("IntersectClipRect");
        if (!m || !f) { if (m) DeleteDC(m); return t; }
        flat = f(m, 0, 0, 0, 0) == COMPLEXREGION; DeleteDC(m);
    }
    if (!flat || (r = CreateRectRgn(0, 0, 0, 0)) == NULL) return t;
    if (GetClipRgn(dc, r) == 1) t = GetRgnBox(r, &c);
    DeleteObject(r);
    return t ? t : COMPLEXREGION;
}
#define KIND17(dc, r) ((A)rexsh_region_kind(dc, (int)(r)))
#define C1(name) REXAPI A WINAPI rex_##name(HDC dc) { A r; REAL17(f, "GDI32.DLL", #name) r = ((A (WINAPI *)(HDC))f)(dc); InterlockedIncrement(&g_dcgen); return r; }
#define C2(name) REXAPI A WINAPI rex_##name(HDC dc, A a) { A r; REAL17(f, "GDI32.DLL", #name) r = ((A (WINAPI *)(HDC, A))f)(dc, a); InterlockedIncrement(&g_dcgen); return r; }
#define C3(name) REXAPI A WINAPI rex_##name(HDC dc, A a, A b) { A r; REAL17(f, "GDI32.DLL", #name) r = ((A (WINAPI *)(HDC, A, A))f)(dc, a, b); InterlockedIncrement(&g_dcgen); return r; }
#define C4(name) REXAPI A WINAPI rex_##name(HDC dc, A a, A b, A c) { A r; REAL17(f, "GDI32.DLL", #name) r = ((A (WINAPI *)(HDC, A, A, A))f)(dc, a, b, c); InterlockedIncrement(&g_dcgen); return r; }
#define C5(name) REXAPI A WINAPI rex_##name(HDC dc, A a, A b, A c, A e) { A r; REAL17(f, "GDI32.DLL", #name) r = ((A (WINAPI *)(HDC, A, A, A, A))f)(dc, a, b, c, e); InterlockedIncrement(&g_dcgen); return KIND17(dc, r); }
int rexsh_mapmode9x(HDC dc, int mode, int *old);                    /* shimapi27.c: beside a world transform */
REXAPI int WINAPI rex_SetMapMode(HDC dc, int mode)
{ int r, old; if (rexsh_mapmode9x(dc, mode, &old)) return old; r = (SetMapMode)(dc, mode); InterlockedIncrement(&g_dcgen); return r; }
C4(SetWindowOrgEx)
C4(SetViewportOrgEx)
C4(OffsetWindowOrgEx)
C4(OffsetViewportOrgEx)
C2(SelectClipRgn)
C3(ExtSelectClipRgn)
C5(IntersectClipRect)
C5(ExcludeClipRect)
REXAPI int WINAPI rex_OffsetClipRgn(HDC dc, int x, int y)
{
    int r;
    REAL17(f, "GDI32.DLL", "OffsetClipRgn")
    r = ((int (WINAPI *)(HDC, int, int))f)(dc, x, y); InterlockedIncrement(&g_dcgen);
    return rexsh_region_kind(dc, r);
}
C2(SelectClipPath)
C1(SetMetaRgn)
/* a DC's earlier state, the bitmap that was selected then included */
REXAPI BOOL WINAPI rex_RestoreDC(HDC dc, int n)
{
    typedef BOOL (WINAPI *P)(HDC, int); static P r; BOOL ok; RX17_DIB *d, *q; HBITMAP cur;
    if (!r) r = (P)G17("RestoreDC");
    if (!r) return FALSE;
    if (!g_n) { ok = r(dc, n); InterlockedIncrement(&g_dcgen); return ok; }
    lock17();
    d = by_dc(dc);
    if (d && d->gdi_drawn) sync17(d);
    ok = r(dc, n); InterlockedIncrement(&g_dcgen);
    if (ok && GetObjectType(dc) == OBJ_MEMDC) {
        cur = (HBITMAP)GetCurrentObject(dc, OBJ_BITMAP); q = by_bm(cur);
        if (d && d != q) d->dc = NULL;
        if (q) q->dc = dc;
    }
    unlock17();
    return ok;
}
/* user32 */
/* FillRect: a "brush" from 1 to 31 is a system colour index + 1.  Windows NT
 * 3.1's FillRect (read from its USER32: SelectObject, PatBlt, SelectObject)
 * selects that number as a brush handle, fails and fills with whatever brush
 * the DC holds - white in a fresh DC, so Firefox's classic title bar came out
 * white with its white caption text on it.  NT 3.51 and later translate the
 * value themselves (cmp eax,19h in 3.51, 1Ch in 2000); here it is translated
 * for every host, including the colours a host does not have. */
HBRUSH WINAPI rex_GetSysColorBrush(int i);                           /* shimapi11.c */
/* Is that small number a colour?  The handles of Windows NT 3.5x's own brushes are small as well, just above the colours it knows: WHITE_BRUSH is
 * 27, and was taken for COLOR_HOTLIGHT + 1 - Firefox 10 filled the ground for its text with dark blue instead of white, a black bar came out */
int rexsh_colour_brush(HBRUSH b)
{
    static const int S[6] = { WHITE_BRUSH, LTGRAY_BRUSH, GRAY_BRUSH, DKGRAY_BRUSH, BLACK_BRUSH, NULL_BRUSH }; int i;
    if ((ULONG_PTR)b < 1 || (ULONG_PTR)b > 31) return 0;
    if ((ULONG_PTR)b > 25) for (i = 0; i < 6; i++) if ((HBRUSH)GetStockObject(S[i]) == b) return 0;
    return 1;
}
HBRUSH rexsh_dcbrush(HDC dc, HBRUSH b);                              /* shimapi81.c: DC_BRUSH in the DC's colour */
REXAPI int WINAPI rex_FillRect(HDC dc, const RECT *rc, HBRUSH br)
{
    typedef int (WINAPI *P)(HDC, const RECT *, HBRUSH);
    static FARPROC f; RX17_DIB *d; int r;
    if (!f) f = U17("FillRect");
    if (!f) return 0;
    GTR("FillRect", dc, NULL, 2, rc);
    if (rexsh_colour_brush(br)) {
        HBRUSH sb = rex_GetSysColorBrush((int)(ULONG_PTR)br - 1);
        if (sb) br = sb;
    } else br = rexsh_dcbrush(dc, br);
    { DWORD c; if (g_n && rc && by_dc(dc) && solid17(br, &c) && fill17(dc, rc->left, rc->top, rc->right - rc->left, rc->bottom - rc->top, c, 0)) return 1; }
    d = pre17(dc, NULL);
    r = ((P)f)(dc, rc, br);
    post17(d);
    return r;
}
REXAPI A WINAPI rex_FrameRect(HDC dc, A a, A b)
{
    RX17_DIB *d; A r; REAL17(f, "USER32.DLL", "FrameRect") GTR("FrameRect", dc, NULL, 2, a);
    if (rexsh_colour_brush((HBRUSH)b)) { HBRUSH sb = rex_GetSysColorBrush((int)(ULONG_PTR)b - 1); if (sb) b = (A)sb; }
    else b = (A)rexsh_dcbrush(dc, (HBRUSH)b);
    d = pre17(dc, NULL); r = ((A (WINAPI *)(HDC, A, A))f)(dc, a, b); post17(d);
    return r;
}
W2("USER32.DLL", InvertRect)
W2("USER32.DLL", DrawFocusRect)
/* DrawIcon: an icon with alpha is blended (shimapi146.c, shimapi12.c) */
BOOL WINAPI rex_DrawIconEx(HDC dc, int x, int y, HICON ic, int cx, int cy, UINT step, HBRUSH bg, UINT fl);
int rexsh_icon_kept(HICON h);
REXAPI BOOL WINAPI rex_DrawIcon(HDC dc, int x, int y, HICON h)
{
    static FARPROC f; RX17_DIB *d; BOOL r;
    if (rexsh_icon_kept(h)) return rex_DrawIconEx(dc, x, y, h, 0, 0, 0, NULL, 3 | 8 /* DI_NORMAL | DI_DEFAULTSIZE */);
    if (!f) f = U17("DrawIcon");
    if (!f) return FALSE;
    d = pre17(dc, NULL);
    r = ((BOOL (WINAPI *)(HDC, int, int, HICON))f)(dc, x, y, h);
    post17(d);
    return r;
}
/* DrawTextA / DrawTextW: shimapi22.c (they also lay out the Windows 95 format bits) */
W8("USER32.DLL", TabbedTextOutA)
W8("USER32.DLL", TabbedTextOutW)
W9("USER32.DLL", GrayStringA)
W9("USER32.DLL", GrayStringW)
W7("USER32.DLL", ScrollDC)

/* reads from the DC only */
REXAPI COLORREF WINAPI rex_GetPixel(HDC dc, int x, int y)
{
    COLORREF c;
    REAL17(f, "GDI32.DLL", "GetPixel")
    if (g_n && pixel17(dc, x, y, &c, 0)) return c;
    pre17(dc, NULL);
    return ((COLORREF (WINAPI *)(HDC, int, int))f)(dc, x, y);
}
/* a destination and a source DC */
/* SRCCOPY from one DIB section to another of the same depth: the program's
 * pixels are copied as they are.  Through the system's bitmaps behind them
 * a 32-bit image loses its alpha and, on a 16-colour display, its colours
 * (measured on NT 3.1: ReactOS's image lists copy an image out of the list
 * this way before AlphaBlend - toolbar images with alpha came out black or
 * as nothing).  blit17 does it without GDI at all where the DCs are plain
 * ones, whatever their clip region is. */
static int blit17(HDC dc, int x, int y, int w, int h, HDC src, int sx, int sy, DWORD rop)
{
    RX17_DIB *d, *s; RECT c; int k, i, ok = 0, z, x0, y0, w0, h0, u0, v0;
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
            size_t n = (size_t)w * (d->bpp / 8), b;
            for (k = 0; k < h; k++) {
                int r = d == s && y + d->pdy > sy + s->pdy ? h - 1 - k : k; BYTE *o = AT17(d, x, y + r); const BYTE *q = AT17(s, sx, sy + r);
                if (same && d->bpp == 4) {              /* two pixels in a byte */
                    int a = x + d->pdx, e = sx + s->pdx, back = d == s && r + y + d->pdy == r + sy + s->pdy && a > e, j;
                    o = LN17(d, y + r); q = LN17(s, sy + r);
                    if (rop == SRCCOPY && !((a | e) & 1) && !back) { memmove(o + a / 2, q + e / 2, (size_t)(w / 2)); i = w & ~1; } else i = 0;
                    for (; i < w; i++) {
                        BYTE v; j = back ? w - 1 - i : i; v = (BYTE)NIB17(q, e + j);
                        if (rop != SRCCOPY) { BYTE u = (BYTE)NIB17(o, a + j); v = rop == SRCAND ? (BYTE)(u & v) : rop == SRCPAINT ? (BYTE)(u | v) : (BYTE)(u ^ v); }
                        setidx17(o, 4, a + j, v);
                    }
                }
                else if (rop == SRCCOPY && same) memmove(o, q, n);
                else if (rop == SRCCOPY) { const DWORD *l = row32_17(s, sy + r + s->pdy, g_fline) + sx + s->pdx; o = LN17(d, y + r); for (i = 0; i < w; i++) put32_17(o, d->bpp, x + d->pdx + i, s->bpp == 32 && d->bpp != 32 ? l[i] & 0xFFFFFFUL : l[i]); }
                else if (rop == SRCAND) for (b = 0; b < n; b++) o[b] &= q[b];
                else if (rop == SRCPAINT) for (b = 0; b < n; b++) o[b] |= q[b];
                else for (b = 0; b < n; b++) o[b] ^= q[b];
            }
        }
    }
    unlock17();
    return ok;
}
/* A part of a section onto the screen.  Bringing the whole section's bitmap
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
/* A section of the system's own (Windows NT 3.5 and later) with 32 bits, unscaled, straight onto a display of 16 or 256 colours: GDI looks
 * for the nearest colour of each point there.  Google Chrome 159 shows its whole window like that for each step of its waiting wheel -
 * 612 x 447 points, a third of the processor's time on NT 3.51, and its threads for the network came too late for the server
 * (probe sectblt).  The rows go by way of the table of colours here, as those of SetDIBitsToDevice do. */
int rexsh_section_down(HDC dc, BYTE *bits, DWORD st, int h, int bpp, LONG sign);          /* shimapi28.c */
static int section17(HDC dc, int x, int y, int w, int h, HDC src, int sx, int sy)
{
    static int few = -1; DIBSECTION ds; HGDIOBJ b; POINT v, o; int X, Y, down; BYTE *bits; long st;
    if (few < 0) { HDC sc = GetDC(NULL); few = GetDeviceCaps(sc, BITSPIXEL) * GetDeviceCaps(sc, PLANES) <= 8; ReleaseDC(NULL, sc); }
    if (!few || w < 16 || h < 1 || w * h < 1024 || !src || GetObjectType(dc) != OBJ_DC || GetObjectType(src) != OBJ_MEMDC) return 0;
    if (!(b = GetCurrentObject(src, OBJ_BITMAP)) || GetObjectA(b, sizeof ds, &ds) != sizeof ds || !ds.dsBm.bmBits || ds.dsBm.bmBitsPixel != 32) return 0;
    if (ds.dsBmih.biCompression != BI_RGB && !(ds.dsBmih.biCompression == BI_BITFIELDS && ((!ds.dsBitfields[0] && !ds.dsBitfields[1] && !ds.dsBitfields[2]) || (ds.dsBitfields[0] == 0xFF0000UL && ds.dsBitfields[1] == 0xFF00UL && ds.dsBitfields[2] == 0xFFUL)))) return 0;      /* (NT 3.51 says so of every section of 32 bits, with masks of 0 where the program gave none) */
    if (GetMapMode(dc) != MM_TEXT || GetMapMode(src) != MM_TEXT || !GetViewportOrgEx(src, &v) || !GetWindowOrgEx(src, &o)) return 0;
    X = sx + v.x - o.x; Y = sy + v.y - o.y; if (X < 0 || Y < 0 || X + w > ds.dsBm.bmWidth || Y + h > ds.dsBm.bmHeight) return 0;
    GdiFlush();                                                 /* (what GDI has still to draw into it) */
    bits = (BYTE *)ds.dsBm.bmBits; st = ds.dsBm.bmWidthBytes; down = rexsh_section_down(src, bits, (DWORD)st, ds.dsBm.bmHeight, 32, ds.dsBmih.biHeight);
    lock17(); g_nomix17 = 1;                                     /* (a search for pictures in every frame costs more than GDI's own way) */
    down = present17(dc, x, y, w, h, bits + st * (long)(down ? Y : ds.dsBm.bmHeight - 1 - Y) + (long)X * 4, down ? st : -st);
    g_nomix17 = 0; unlock17();
    return down;
}
/* From a section with a colour table to a monochrome bitmap: Windows looks for the background colour's nearest entry in the
 * section's own table, and the pixels with that number become 1.  The bitmap that stands for the section has the display's colours;
 * GDI compared those with the colour itself.  COMCTL32 of Windows 2000 gives a section a table of black and white for a moment, white
 * for the transparent colour, and copies it with that colour (magenta) as the background: no pixel was magenta, the images of
 * Explorer's toolbar had no mask (NT 3.1). */
static int mono17(HDC dc, int x, int y, int w, int h, HDC src, int sx, int sy)
{
    RX17_DIB *s; HBITMAP b; BITMAP bm; BYTE *m = NULL; const RGBQUAD *q; DWORD st; int i, k, best = 0; long off = 0x7FFFFFFF; COLORREF c; HDC t; HGDIOBJ o;
    if (w <= 0 || h <= 0 || w > 8192 || h > 8192 || !by_dc(src) || by_dc(dc) || GetObjectType(dc) != OBJ_MEMDC) return 0;
    if (!(b = (HBITMAP)GetCurrentObject(dc, OBJ_BITMAP)) || !GetObjectA(b, sizeof bm, &bm) || bm.bmPlanes * bm.bmBitsPixel != 1) return 0;
    c = GetBkColor(src); st = (((DWORD)w + 15) >> 4) << 1;
    lock17(); s = by_dc(src);
    if (s && s->bpp <= 8 && s->bpp > 1 && plain17(src, NULL) && sx + s->pdx >= 0 && sy + s->pdy >= 0 && sx + s->pdx + w <= s->w && sy + s->pdy + h <= s->h && (m = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, st * (DWORD)h)) != NULL) {
        if (s->gdi_drawn) sync17(s);
        q = ct17(s); for (i = 0; i < nct17(s); i++) { long r = (long)q[i].rgbRed - GetRValue(c), g = (long)q[i].rgbGreen - GetGValue(c), v = (long)q[i].rgbBlue - GetBValue(c); r = r * r + g * g + v * v; if (r < off) { off = r; best = i; } }
        for (k = 0; k < h; k++) { const BYTE *l = row17(s, s->bits, sy + s->pdy + k); BYTE *z = m + st * (DWORD)k; for (i = 0; i < w; i++) if (IDX17(l, s->bpp, sx + s->pdx + i) == best) z[i >> 3] |= (BYTE)(0x80 >> (i & 7)); }
    }
    unlock17();
    if (!m) return 0;
    b = CreateBitmap(w, h, 1, 1, m); HeapFree(GetProcessHeap(), 0, m); t = b ? CreateCompatibleDC(NULL) : NULL; k = 0;
    if (t) { o = SelectObject(t, b); k = BitBlt(dc, x, y, w, h, t, 0, 0, SRCCOPY); SelectObject(t, o); DeleteDC(t); }
    if (b) DeleteObject(b);
    return k;
}
static BOOL blt17(HDC dc, int x, int y, int w, int h, HDC src, int sx, int sy, DWORD rop)
{
    RX17_DIB *d; BOOL r; int direct = 0;
    REAL17(f, "GDI32.DLL", "BitBlt")
    GTR("BitBlt", dc, src, 8, x);
    if (rop == SRCCOPY && !g_n && !nine17() && section17(dc, x, y, w, h, src, sx, sy)) return TRUE;
    if (src && nine17() && (rexsh_blit9(dc, x, y, w, h, src, sx, sy, rop) || rexsh_mono95(dc, x, y, w, h, src, sx, sy, rop))) return TRUE;
    if (g_n && blit17(dc, x, y, w, h, src, sx, sy, rop)) return TRUE;
    if (g_n && rop == SRCCOPY && src && mono17(dc, x, y, w, h, src, sx, sy)) return TRUE;
    if (g_n && rop == SRCCOPY && onto17(dc, x, y, w, h, src, sx, sy, &direct)) return TRUE;
    if (direct) return ((BOOL (WINAPI *)(HDC, int, int, int, int, HDC, int, int, DWORD))f)(dc, x, y, w, h, src, sx, sy, rop);
    d = pre17(dc, src);
    r = ((BOOL (WINAPI *)(HDC, int, int, int, int, HDC, int, int, DWORD))f)(dc, x, y, w, h, src, sx, sy, rop);
    post17(d);
    if (r && rop == SRCCOPY && src && nine17() && !rexsh_src32_9(src)) rexsh_nofourth9(dc, NULL, x, y, w, h);
    return r;
}
/* Windows NT 3.5 and 3.51 keep blits together and do them later (measured, probe blitlate.c: 100 of 100); NT 4.0 and later do them before the
 * call returns, and programs rely on it when they draw in a section's memory themselves.  cairo in Firefox 10 copies a piece of the window into one,
 * draws a picture over it and copies it back: the first copy came last, and no picture was ever seen, neither its buttons'. */
static BOOL now17(BOOL r)
{
    static int late = -1; if (late < 0) { DWORD v = GetVersion(); late = !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3 && HIBYTE(LOWORD(v)) >= 50; }
    if (late) { DWORD e = GetLastError(); GdiFlush(); SetLastError(e); }
    return r;
}
void rexsh_text_now(HDC dc) { if (GetObjectType(dc) == OBJ_MEMDC) now17(TRUE); }                 /* text into memory, which the program reads next (shimapi18.c) */
int rexsh_show_in(int w, int h, DWORD *t); void rexsh_show_out(DWORD t);            /* shimapi470.c: who draws all the time leaves some to others */
REXAPI BOOL WINAPI rex_BitBlt(HDC dc, int x, int y, int w, int h, HDC src, int sx, int sy, DWORD rop)
{
    DWORD t; int in = src != NULL && rexsh_show_in(w, h, &t) && GetObjectType(dc) == OBJ_DC; BOOL r = blt17(dc, x, y, w, h, src, sx, sy, rop);
    if (src) now17(r);
    if (in) rexsh_show_out(t);
    return r;
}
/* a section's true colours, drawn larger or smaller (scale17) */
static int grow17(HDC dc, int x, int y, int w, int h, HDC src, int sx, int sy, int sw, int sh)
{
    RX17_DIB *s; DWORD *t = NULL; int k, ok = 0;
    if (!by_dc(src) || (!by_dc(dc) && !rexsh_few_dc(dc))) return 0;
    lock17();
    s = by_dc(src);
    if (s && s->bpp >= 8 && plain17(src, NULL) && sx + s->pdx >= 0 && sy + s->pdy >= 0 && sx + s->pdx + sw <= s->w && sy + s->pdy + sh <= s->h && line17(s->w) &&
        (t = (DWORD *)VirtualAlloc(NULL, (SIZE_T)sw * sh * 4, MEM_COMMIT, PAGE_READWRITE)) != NULL)
        for (k = 0; k < sh; k++) memcpy(t + (SIZE_T)k * sw, row32_17(s, sy + s->pdy + k, g_fline) + sx + s->pdx, (size_t)sw * 4);
    unlock17();
    if (t) { ok = scale17(dc, x, y, w, h, (const BYTE *)t, (long)sw * 4, sw, sh); VirtualFree(t, 0, MEM_RELEASE); }
    return ok;
}
REXAPI BOOL WINAPI rex_StretchBlt(HDC dc, int x, int y, int w, int h, HDC src, int sx, int sy, int sw, int sh, DWORD rop)
{
    RX17_DIB *d; BOOL r;
    REAL17(f, "GDI32.DLL", "StretchBlt")
    GTR("StretchBlt", dc, src, 10, x);
    if (src && w == sw && h == sh && nine17() && (rexsh_blit9(dc, x, y, w, h, src, sx, sy, rop) || rexsh_mono95(dc, x, y, w, h, src, sx, sy, rop))) return TRUE;
    if (g_n && src && rop == SRCCOPY && sw > 0 && sh > 0 && w && h) {
        if (w == sw && h == sh) return rex_BitBlt(dc, x, y, w, h, src, sx, sy, rop);
        if (grow17(dc, x, y, w, h, src, sx, sy, sw, sh)) return TRUE;
    }
    d = pre17(dc, src);
    r = ((BOOL (WINAPI *)(HDC, int, int, int, int, HDC, int, int, int, int, DWORD))f)(dc, x, y, w, h, src, sx, sy, sw, sh, rop);
    post17(d);
    if (r && rop == SRCCOPY && src && nine17() && !rexsh_src32_9(src)) rexsh_nofourth9(dc, NULL, x, y, w, h);
    return now17(r);
}
REXAPI BOOL WINAPI rex_MaskBlt(HDC dc, int x, int y, int w, int h, HDC src, int sx, int sy, HBITMAP mask, int mx, int my, DWORD rop)
{
    RX17_DIB *d; BOOL r;
    REAL17(f, "GDI32.DLL", "MaskBlt")
    GTR("MaskBlt", dc, src, 11, x);
    d = pre17(dc, src);
    r = ((BOOL (WINAPI *)(HDC, int, int, int, int, HDC, int, int, HBITMAP, int, int, DWORD))f)(dc, x, y, w, h, src, sx, sy, mask, mx, my, rop);
    post17(d);
    return now17(r);
}
REXAPI BOOL WINAPI rex_PlgBlt(HDC dc, const POINT *p, HDC src, int sx, int sy, int sw, int sh, HBITMAP mask, int mx, int my)
{
    RX17_DIB *d; BOOL r;
    REAL17(f, "GDI32.DLL", "PlgBlt")
    d = pre17(dc, src);
    r = ((BOOL (WINAPI *)(HDC, const POINT *, HDC, int, int, int, int, HBITMAP, int, int))f)(dc, p, src, sx, sy, sw, sh, mask, mx, my);
    post17(d);
    return now17(r);
}

/* ------------------------------------------------------------------------ */
/*  The common controls' bitmaps as on a 32-bit display                     */
/* ------------------------------------------------------------------------ */
/* ReactOS's COMCTL32 (RXCOMCTL.DLL, given to NT 3.x) takes a bitmap
 * compatible with the screen to be 32-bit, as on today's displays: a toolbar
 * image from such a bitmap gets an alpha channel from its mask, and a disabled
 * button is drawn from it greyed.  On a display of fewer colours the image
 * had no alpha and the greyed button was drawn as nothing (measured on NT 3.1
 * with 16 colours: Notepad++'s disabled toolbar buttons were empty).  Small
 * screen-compatible bitmaps RXCOMCTL makes are 32-bit DIB sections here. */
static BYTE *g_rosb, *g_rose;
void rexsh_ros_patch(BYTE *b, DWORD size);              /* shimapi339.c */
static int ros_made17(const BYTE *b, const BYTE *e)           /* ReactOS's own words for its source stand in it */
{
    static const char w[] = "dll/win32/comctl32"; const BYTE *p;
    for (p = b; p + sizeof w < e; p++) { if (!((ULONG_PTR)p & 4095) && IsBadReadPtr(p, 4096)) { p += 4095; continue; } if (*p == 'd' && !memcmp(p, w, sizeof w - 1)) return 1; }
    return 0;
}
int rexsh_ros_caller(const void *ra)
{
    if (!g_rosb) {
        HMODULE m = GetModuleHandleA("RXCOMCTL.DLL");
        const IMAGE_DOS_HEADER *dh = (const IMAGE_DOS_HEADER *)m;
        if (!m) return 0;
        g_rose = (BYTE *)m + ((const IMAGE_NT_HEADERS *)((const BYTE *)m + dh->e_lfanew))->OptionalHeader.SizeOfImage;
        g_rosb = (BYTE *)m;
        if (!ros_made17(g_rosb, g_rose)) { g_rose = g_rosb; return 0; }        /* (PROGRAM.LOC: Microsoft's own, from the program's folder) */
        rexsh_ros_patch(g_rosb, (DWORD)(g_rose - g_rosb));
    }
    return (const BYTE *)ra >= g_rosb && (const BYTE *)ra < g_rose;
}
int rexsh_ros_here(void) { rexsh_ros_caller(NULL); return !g_rosb || g_rose > g_rosb; }
HBITMAP rexsh_ros_bitmap(int w, int h)
{
    BITMAPINFO bi; void *bits = NULL; HBITMAP b;
    memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = h;
    bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
    b = rex_CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (b && bits) memset(bits, 0, (size_t)w * (size_t)h * 4);
    return b;
}
/* ... of the mode a game has set (16 bits: 5, 6 and 5 for red, green and blue, as REXDX.DLL says of it) */
static HBITMAP mode_bitmap17(int w, int h, int bpp)
{
    struct { BITMAPINFOHEADER h; DWORD c[3]; } b; void *bits = NULL; HBITMAP bm;
    if (bpp != 16) return rexsh_ros_bitmap(w, h);
    memset(&b, 0, sizeof b); b.h.biSize = sizeof b.h; b.h.biWidth = w; b.h.biHeight = h; b.h.biPlanes = 1; b.h.biBitCount = 16; b.h.biCompression = BI_BITFIELDS; b.c[0] = 0xF800; b.c[1] = 0x7E0; b.c[2] = 0x1F;
    bm = rex_CreateDIBSection(NULL, (const BITMAPINFO *)&b, DIB_RGB_COLORS, &bits, NULL, 0);
    if (bm && bits) memset(bits, 0, ((size_t)w * 2 + 3 & ~(size_t)3) * (size_t)h);
    return bm;
}
/* A bitmap like the DIB section in a memory DC.  Windows NT 4.0 SP1 makes it
 * from what GetObject says about the section, and that calls every one of 32
 * bits BI_BITFIELDS, with masks of zero where it was made as BI_RGB: the call
 * answers NULL without an error (measured; 24, 16, 8, 4 and 1 bits work).
 * Programs copy 32-bit sections that way before they blend them: SumatraPDF's
 * pictures and those of the common controls were not there.  Windows NT 3.51
 * fails with 16 bits, too: image lists of 16 bits stayed empty (ILGROW). */
HBITMAP rexsh_compat_bitmap(HDC dc, int w, int h)
{
    typedef HBITMAP (WINAPI *P)(HDC, int, int); static P r;
    typedef HBITMAP (WINAPI *P_CDS)(HDC, const BITMAPINFO *, UINT, void **, HANDLE, DWORD); P_CDS cds;
    HBITMAP b; DIBSECTION ds; BITMAPINFO bi; void *bits = NULL; HGDIOBJ s;
    if (!r) r = (P)G17("CreateCompatibleBitmap");
    b = r ? r(dc, w, h) : NULL;
    if (b || w <= 0 || h <= 0 || GetObjectType(dc) != OBJ_MEMDC || (cds = (P_CDS)host_cds17()) == NULL) return b;
    s = GetCurrentObject(dc, OBJ_BITMAP); memset(&ds, 0, sizeof ds);
    if (!s || GetObjectA(s, sizeof ds, &ds) != sizeof ds || (ds.dsBmih.biBitCount != 32 && ds.dsBmih.biBitCount != 16)) return NULL;
    memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = h; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = ds.dsBmih.biBitCount;
    return cds(dc, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
}
/* A memory DC with a DIB section in it: one of the same format, as every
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
    const void *ra = ((void *const *)&dc)[-1]; int mb;  /* the caller (stdcall: just below the first argument) */
    if (w > 0 && h > 0 && w <= 8192 && h <= 8192 && (mb = rexsh_dx_mode(NULL, NULL)) != 0 && rexsh_screen_dc(dc) && !rexsh_knows_planes(ra) && !host_cds17()) {
        RX17_DIB *d = NULL; int deep = 1;
        if (GetObjectType(dc) == OBJ_MEMDC) { lock17(); d = by_dc(dc); deep = d && d->bpp >= 16; unlock17(); }
        if (deep) { HBITMAP b = mode_bitmap17(w, h, mb); if (b) return b; }
    }
    if (w > 0 && h > 0 && w <= 8192 && h <= 8192 && rexsh_deep_view() && rexsh_screen_dc(dc) && !rexsh_knows_planes(ra)) {
        /* the process is shown a screen of 32 bits (shimapi261.c); a memory DC
         * passes on the format of the picture in it, a fresh one is monochrome */
        RX17_DIB *d = NULL; int deep;
        if (GetObjectType(dc) != OBJ_MEMDC) deep = 1;
        else if (host_cds17()) { DIBSECTION s; deep = GetObjectA(GetCurrentObject(dc, OBJ_BITMAP), sizeof s, &s) == sizeof s && s.dsBm.bmBitsPixel == 32; }      /* (the system's own sections) */
        else { lock17(); d = by_dc(dc); deep = d && d->bpp == 32; unlock17(); }
        if (deep) { HBITMAP b = rexsh_ros_bitmap(w, h); if (b) return b; }
    }
    if (w > 0 && h > 0 && h <= 64 && (DWORD)w * (DWORD)h <= 65536UL && !host_cds17() && rexsh_ros_caller(ra) &&
        GetObjectType(dc) == OBJ_DC && GetDeviceCaps(dc, TECHNOLOGY) == DT_RASDISPLAY &&
        GetDeviceCaps(dc, BITSPIXEL) * GetDeviceCaps(dc, PLANES) < 32) {
        HBITMAP b = rexsh_ros_bitmap(w, h);
        if (b) return b;
    }
    if (dc && w <= 8192 && h <= 8192) { HBITMAP b = like17(dc, w, h); if (b) return b; }
    return rexsh_compat_bitmap(dc, w, h);
}
/* (rexh_dibhdr) */
int rexsh_dibhdr_override(const char *name)
{
    static const char *const f[] = { "CreateDIBSection", "CreateDIBitmap", "SetDIBits", "GetDIBits", "SetDIBitsToDevice", "StretchDIBits", "CreateCompatibleBitmap", "GetObjectW" };
    int i;
    for (i = 0; i < (int)(sizeof f / sizeof f[0]); i++) if (!rexl_ncmp(name, f[i])) return rexl_short_headers();
    return 0;
}

/* Should a program's import of `name` be bound to REXSHIM on this host even
 * though the system exports it?  (REXCORE asks for run-time lookups.) */
static const char *const g_dibsync[] = {
    "SelectObject", "DeleteObject", "DeleteDC", "GdiFlush", "GetObjectA", "GetObjectW", "GetDIBits", "SetDIBits",
    "BitBlt", "StretchBlt", "MaskBlt", "PlgBlt", "PatBlt", "SetDIBitsToDevice", "StretchDIBits",
    "TextOutA", "TextOutW", "ExtTextOutA", "ExtTextOutW", "LineTo", "Polyline", "PolylineTo", "Polygon",
    "PolyPolygon", "PolyPolyline", "PolyBezier", "PolyBezierTo", "Rectangle", "Ellipse", "RoundRect", "Arc",
    "Pie", "Chord", "FillRgn", "FrameRgn", "PaintRgn", "InvertRgn", "SetPixel", "GetPixel", "ExtFloodFill",
    "FloodFill", "FillPath", "StrokePath", "StrokeAndFillPath",
    "FillRect", "FrameRect", "InvertRect", "DrawFocusRect", "DrawIcon", "DrawTextA", "DrawTextW",
    "TabbedTextOutA", "TabbedTextOutW", "GrayStringA", "GrayStringW", "ScrollDC", "CreateCompatibleBitmap", "CreateDIBitmap",
    "SetPixelV", "PolyDraw", "PolyTextOutA", "PolyTextOutW", "ArcTo", "AngleArc", "PlayMetaFile",
    "PlayEnhMetaFile", "PlayMetaFileRecord", "PlayEnhMetaFileRecord", "GetBitmapBits", "SetBitmapBits",
    "CreatePatternBrush", "CreateBrushIndirect", "ExtCreatePen", "SetMapMode", "SetWindowOrgEx", "SetViewportOrgEx", "OffsetWindowOrgEx",
    "OffsetViewportOrgEx", "SetWorldTransform", "ModifyWorldTransform", "SelectClipRgn", "ExtSelectClipRgn",
    "IntersectClipRect", "ExcludeClipRect", "OffsetClipRgn", "SelectClipPath", "SetMetaRgn", "RestoreDC"
};
/* FillRect with a system colour index + 1 as brush: does the host translate
 * it?  Asked with a monochrome memory DC (its brush is white): filling with
 * "window text + 1" must give a black pixel where window text is dark.
 * (rexh_sysbrush() in rexhost.h is the same test at install time.) */
static int sysbrush17(const char *name)
{
    static int need = -1;
    if (rexl_ncmp(name, "FillRect")) return 0;
    if (need < 0) {
        typedef int (WINAPI *P)(HDC, const RECT *, HBRUSH);
        P f = (P)U17("FillRect"); HDC dc = CreateCompatibleDC(NULL); RECT rc; COLORREF c = GetSysColor(COLOR_WINDOWTEXT);
        need = 0;
        if (f && dc && GetRValue(c) + GetGValue(c) + GetBValue(c) < 3 * 128) {
            SetRect(&rc, 0, 0, 1, 1);
            f(dc, &rc, (HBRUSH)GetStockObject(WHITE_BRUSH));
            f(dc, &rc, (HBRUSH)(ULONG_PTR)(COLOR_WINDOWTEXT + 1));
            need = GetPixel(dc, 0, 0) != RGB(0, 0, 0);
        }
        if (dc) DeleteDC(dc);
    }
    return need;
}
#include "rexovr.h"
REXAPI BOOL WINAPI rex_RexWantsOverride(LPCSTR name)
{
    static int no_dibsec = -1; int i;
    if (no_dibsec < 0) no_dibsec = host_cds17() == NULL;
    if (!name) return FALSE;
    if (rexsh_any_override(name)) return TRUE;            /* all of them: rexovr.h, made by tools/mkovr.py */
    if (!(GetVersion() & 0x80000000UL) && LOBYTE(LOWORD(GetVersion())) < 6 && !rexl_ncmp(name, "CreateProcessAsUserW")) return TRUE;   /* shimapi11.c */
    if (!(GetVersion() & 0x80000000UL) && LOBYTE(LOWORD(GetVersion())) < 4 && (!rexl_ncmp(name, "WaitNamedPipeA") || !rexl_ncmp(name, "WaitNamedPipeW"))) return TRUE;   /* shimapi161.c */
    if (sysbrush17(name)) return TRUE;
    /* Windows 9x has no I/O completion ports: REXSHIM's user-mode ports (shimapi11.c) */
    if ((GetVersion() & 0x80000000UL) && (!rexl_ncmp(name, "CreateIoCompletionPort") ||
        !rexl_ncmp(name, "GetQueuedCompletionStatus") || !rexl_ncmp(name, "PostQueuedCompletionStatus"))) return TRUE;
    if (!no_dibsec) return FALSE;
    for (i = 0; i < (int)(sizeof g_dibsync / sizeof g_dibsync[0]); i++)
        if (!rexl_ncmp(name, g_dibsync[i])) return TRUE;
    return FALSE;
}

/* ------------------------------------------------------------------------ */
/*  REX_GDITRACE (rexgtr.h)                                                 */
/* ------------------------------------------------------------------------ */
int rexsh_gtr = 1;
static char *gtrdc17(HDC dc, char *o)
{
    typedef HWND (WINAPI *P_WD)(HDC); static P_WD wd; static int asked; HWND w; RECT r; POINT v, g, q; HRGN rg;
    int t = GetObjectType(dc);
    if (!asked) { wd = (P_WD)U17("WindowFromDC"); asked = 1; }
    o += wsprintfA(o, " {%lx", (DWORD)(ULONG_PTR)dc);
    v.x = v.y = g.x = g.y = q.x = q.y = 0;
    GetViewportOrgEx(dc, &v); GetWindowOrgEx(dc, &g);
    if (t == OBJ_MEMDC) {
        BITMAP b; HBITMAP h = (HBITMAP)GetCurrentObject(dc, OBJ_BITMAP); RX17_DIB *d; memset(&b, 0, sizeof b);
        lock17(); d = by_bm(h); if (d) { o += wsprintfA(o, " dib %dx%dx%d%s", d->w, d->h, d->bpp, d->topdown ? " td" : ""); if (d->bpp == 32 && d->bits && d->shadow) { int y = d->h / 2, x = d->w / 5; const DWORD *b1 = (const DWORD *)row17(d, d->bits, y), *s1 = (const DWORD *)row17(d, d->shadow, y); o += wsprintfA(o, " #%d%s%s px %lx/%lx %lx/%lx", (int)(d - g_d), d->few ? "f" : "", d->gdi_drawn ? "g" : "", b1[x], s1[x], b1[d->w - 1 - x], s1[d->w - 1 - x]); } if (d->bpp <= 8) { tab17(d); if (g_tab.n > 1) o += wsprintfA(o, " table %d: %06lx .. %06lx", (int)g_tab.n, *(DWORD *)&g_tab.q[0] & 0xFFFFFF, *(DWORD *)&g_tab.q[g_tab.n - 1] & 0xFFFFFF); } } unlock17();
        if (!d) { GetObjectA(h, sizeof b, &b); o += wsprintfA(o, " bmp %dx%dx%d", (int)b.bmWidth, (int)b.bmHeight, b.bmPlanes * b.bmBitsPixel);
            if (b.bmBits && b.bmBitsPixel == 32) { int i, n = 0, N = b.bmWidth * b.bmHeight; const DWORD *q = (const DWORD *)b.bmBits; GdiFlush(); for (i = 0; i < N; i++) if (q[i]) n++; o += wsprintfA(o, " bits %lx, %d of %d not 0, %08lx in the middle", (DWORD)(ULONG_PTR)q, n, N, q[N / 2 + b.bmWidth / 2 < N ? N / 2 + b.bmWidth / 2 : 0]); } }
    } else {
        char c[40]; c[0] = 0; w = wd ? wd(dc) : NULL; GetDCOrgEx(dc, &q);
        if (w) { GetClassNameA(w, c, sizeof c); GetWindowRect(w, &r); o += wsprintfA(o, " wnd %lx [%s] at %d,%d-%d,%d org %d,%d", (DWORD)(ULONG_PTR)w, c, (int)r.left, (int)r.top, (int)r.right, (int)r.bottom, (int)q.x, (int)q.y); }
        else o += wsprintfA(o, " type %d org %d,%d", t, (int)q.x, (int)q.y);
    }
    if (v.x | v.y | g.x | g.y) o += wsprintfA(o, " vp %d,%d wo %d,%d", (int)v.x, (int)v.y, (int)g.x, (int)g.y);
    if (GetMapMode(dc) != MM_TEXT) o += wsprintfA(o, " mm %d", GetMapMode(dc));
    if (GetClipBox(dc, &r) != ERROR) o += wsprintfA(o, " box %d,%d-%d,%d", (int)r.left, (int)r.top, (int)r.right, (int)r.bottom);
    if ((rg = CreateRectRgn(0, 0, 0, 0)) != NULL) { if (GetClipRgn(dc, rg) == 1 && GetRgnBox(rg, &r)) o += wsprintfA(o, " clip %d,%d-%d,%d", (int)r.left, (int)r.top, (int)r.right, (int)r.bottom); DeleteObject(rg); }
    return o + wsprintfA(o, "}");
}
void rexsh_gdi_trace(const char *fn, HDC dc, HDC src, int n, const void *first)
{
    static HANDLE f; static int st, all; static LONG in; char p[MAX_PATH], b[2400], *o = b; const LONG *a = (const LONG *)first; int i; DWORD k, e = GetLastError();
    if (!st) {
        st = GetEnvironmentVariableA("REX_GDITRACE", p, sizeof p) > 0 ? 1 : -1;
        if (st > 0) { all = p[0] == '*'; f = CreateFileA(p + all, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS, 0, NULL); if (f == INVALID_HANDLE_VALUE) st = -1; }
    }
    if (st < 0) { rexsh_gtr = 0; SetLastError(e); return; }
    if ((dc && !all && !(GetKeyState(VK_SCROLL) & 1)) || rexl_cas((long volatile *)&in, 1, 0) != 0) { SetLastError(e); return; }
    o += wsprintfA(o, "%lu %lu %s(", GetTickCount(), GetCurrentThreadId(), fn);
    for (i = 0; i < n; i++) o += wsprintfA(o, a[i] > -100000 && a[i] < 100000 ? "%s%ld" : "%s%lxh", i ? "," : "", a[i]);
    *o++ = ')';
#ifndef _WIN64
    if (!dc) {                                                    /* a section is made: its header, its colours, who asks */
        const BITMAPINFOHEADER *h = (const BITMAPINFOHEADER *)(ULONG_PTR)a[1]; const DWORD *q; DWORD fr = 0, lo, hi; MEMORY_BASIC_INFORMATION m;
        if (h) { o += wsprintfA(o, " %ldx%ldx%d used %lu:", h->biWidth, h->biHeight, h->biBitCount, h->biClrUsed); q = (const DWORD *)((const BYTE *)h + h->biSize); if (h->biBitCount <= 8) for (i = 0; i < (1 << h->biBitCount) && i < 40; i++) o += wsprintfA(o, " %lx", q[i]); }
        fr = (DWORD)(ULONG_PTR)&dc - 8;                              /* (the frame of this function: compiled with a frame pointer in its callers, not here) */
        if (VirtualQuery(&fr, &m, sizeof m)) for (lo = (DWORD)(ULONG_PTR)first & ~3UL, hi = (DWORD)(ULONG_PTR)m.BaseAddress + m.RegionSize, i = 0; lo < hi && i < 14; lo += 4) {
            DWORD v = *(DWORD *)(ULONG_PTR)lo; MEMORY_BASIC_INFORMATION c;
            if (v < 0x10000 || (v & 0xFFF) < 6 || VirtualQuery((void *)(ULONG_PTR)v, &c, sizeof c) != sizeof c || c.State != MEM_COMMIT || !(c.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY))) continue;
            if (((BYTE *)(ULONG_PTR)v)[-5] != 0xE8 && ((BYTE *)(ULONG_PTR)v)[-6] != 0xFF && ((BYTE *)(ULONG_PTR)v)[-2] != 0xFF && ((BYTE *)(ULONG_PTR)v)[-3] != 0xFF) continue;
            o += wsprintfA(o, " <%lx", v); i++;
        }
    } else
#endif
    if (!lstrcmpA(fn, "FillRect") && a[0]) { const RECT *r = (const RECT *)(ULONG_PTR)a[0]; LOGBRUSH l; memset(&l, 0, sizeof l); GetObjectA((HGDIOBJ)(ULONG_PTR)a[1], sizeof l, &l);
        o += wsprintfA(o, " rect %d,%d-%d,%d brush %d %06lx", (int)r->left, (int)r->top, (int)r->right, (int)r->bottom, (int)l.lbStyle, l.lbColor); }
    { o = gtrdc17(dc, o); if (src) o = gtrdc17(src, o); }
    if (fn[0] == 'E' && fn[1] == 'x' && fn[3] == 'T') {
        const RECT *r = (const RECT *)(ULONG_PTR)a[3];
        if (r) o += wsprintfA(o, " rect %d,%d-%d,%d", (int)r->left, (int)r->top, (int)r->right, (int)r->bottom);
        if (a[4] && !(a[2] & 0x10) && fn[10] == 'W') { *o++ = ' '; *o++ = '"'; for (i = 0; i < a[5] && i < 40; i++) { WCHAR w = ((const WCHAR *)(ULONG_PTR)a[4])[i]; *o++ = w > 31 && w < 127 ? (char)w : '?'; } *o++ = '"'; }
    }
    if (dc && (fn[0] == 'E' || fn[0] == 'T')) o += wsprintfA(o, " text %06lx on %06lx mode %d", GetTextColor(dc), GetBkColor(dc), GetBkMode(dc));
    *o++ = '\r'; *o++ = '\n';
    SetFilePointer(f, 0, NULL, FILE_END); WriteFile(f, b, (DWORD)(o - b), &k, NULL);
    in = 0; SetLastError(e);
}
