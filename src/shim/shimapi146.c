/*
 * shimapi146.c - RetroExtender shim, batch 146: icons as they are: their own
 *                size and their alpha channel, on systems before Windows XP
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Windows NT 3.1 has icons of one size only.  Measured there (a program that
 * calls CreateIconIndirect and GetIconInfo): an image of 16 x 16 or 24 x 24
 * comes back as 32 x 32 (SM_CXICON), pixels doubled, one of 48 x 48 as its
 * upper left 32 x 32.  Toolbars, lists and trees full of small icons, and
 * large icons in dialogs, are the usual thing in later programs.
 *
 * And since Windows XP an icon image can have 32 bits per pixel, eight of
 * them the opacity; systems before know a colour bitmap and a mask of one
 * bit.  REXSHIM's icon loader (shimapi41.c) made the mask from the alpha -
 *   - an image list with 32-bit images and no mask (ILC_COLOR32, the usual
 *     way with common controls 6) keeps an icon's alpha, or, when the icon
 *     has none, draws it on a white square: Rufus's toolbars showed white
 *     boxes on the grey dialog;
 *   - thin lines are half transparent: the "i" of Rufus's info button (alpha
 *     127) was not there.
 *
 * So the icons REXSHIM makes keep their image in a table beside the system's
 * handle (on NT 3.1 all of them, elsewhere the ones with alpha):
 *   DrawIconEx / DrawIcon   draw that one; with alpha it is blended
 *                           (shimapi12.c);
 *   CopyImage / CopyIcon    copy or scale it (areas averaged when it has
 *                           alpha, the nearest pixel otherwise);
 *   GetIconInfo             gives bitmaps of its size, ReactOS's image lists
 *                           a 32-bit one with alpha;
 *   CreateIconIndirect      keeps the image, and the alpha of a 32-bit DIB
 *                           section;
 *   DestroyIcon             forgets it.
 * The system's own icon stays complete - colour and mask, on NT 3.1 the image
 * scaled to 32 x 32 - so whatever the system draws itself (minimized windows)
 * shows the whole icon.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#define REXSH_NO_ICONS
#include "shimhost.h"
#include "rexlegacy.h"

#define REXAPI
HBITMAP rexsh_ros_bitmap(int w, int h);                                        /* shimapi17.c */
int rexsh_ros_caller(const void *ra);
int WINAPI rex_GetObjectA(HGDIOBJ o, int cb, void *out);
HBITMAP WINAPI rex_CreateDIBSection(HDC dc, const BITMAPINFO *bi, UINT use, void **bits, HANDLE sec, DWORD off);
int WINAPI rex_GetDIBits(HDC dc, HBITMAP bm, UINT s, UINT n, void *bits, BITMAPINFO *bi, UINT use);
BOOL WINAPI rex_DeleteObject(HGDIOBJ o);
static int xp146(void)
{ DWORD v = GetVersion(); return !(v & 0x80000000UL) && (LOBYTE(LOWORD(v)) > 5 || (LOBYTE(LOWORD(v)) == 5 && HIBYTE(LOWORD(v)) >= 1)); }

typedef struct AI146 { struct AI146 *next; HICON h; int w, hgt, alpha; BOOL icon; int hx, hy; DWORD px[1]; } AI146;   /* BGRA, top-down, not premultiplied */
typedef struct { BITMAP bm; BITMAPINFOHEADER bh; DWORD f[3]; HANDLE sec; DWORD off; } DS146;                         /* DIBSECTION */
#define NH146 64
static AI146 *g_ai146[NH146];
static CRITICAL_SECTION g_cs146; static LONG volatile g_csi146; static int g_any146;
static void lock146(void) { rexl_cs_once((long *)&g_csi146, &g_cs146); EnterCriticalSection(&g_cs146); }
static AI146 **slot146(HICON h) { return &g_ai146[((ULONG_PTR)h >> 2) % NH146]; }
static void *mem146(SIZE_T n) { return HeapAlloc(GetProcessHeap(), 0, n); }

/* where the icon functions of a program reach REXSHIM (rexhost.h rexh_img), and there is no alpha */
static int tab146(void) { return LOBYTE(LOWORD(GetVersion())) < 6 && !xp146(); }
/* does the system give every icon the size SM_CXICON? */
static int forced146(void)
{
    static int is = -1;
    if (is < 0) {
        static const BYTE z[64] = { 0 }; ICONINFO ii; HICON h; BITMAP b; HBITMAP m, c; HDC dc; int r = 0; DWORD v = GetVersion();
        if (!(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3) {
            dc = GetDC(NULL); m = CreateBitmap(16, 16, 1, 1, z); c = CreateCompatibleBitmap(dc, 16, 16); ReleaseDC(NULL, dc);
            ii.fIcon = TRUE; ii.xHotspot = ii.yHotspot = 0; ii.hbmMask = m; ii.hbmColor = c;
            h = m && c ? CreateIconIndirect(&ii) : NULL;
            if (m) DeleteObject(m);
            if (c) DeleteObject(c);
            if (h && GetIconInfo(h, &ii)) {
                if (ii.hbmMask) { if (GetObjectA(ii.hbmMask, sizeof b, &b)) r = b.bmWidth != 16; DeleteObject(ii.hbmMask); }
                if (ii.hbmColor) DeleteObject(ii.hbmColor);
            }
            if (h) DestroyIcon(h);
        }
        is = r;
    }
    return is;
}
int rexsh_icon_table(void) { return tab146() && forced146(); }          /* every icon image goes through here (shimapi41.c, shimapi143.c) */

/* alpha in these pixels: some transparent or half transparent, not all of them */
int rexsh_has_alpha(const DWORD *px, int n)
{
    int i, some = 0, not = 0;
    for (i = 0; i < n; i++) { if (px[i] >> 24) some = 1; if ((px[i] >> 24) != 255) not = 1; if (some && not) return 1; }
    return 0;
}
/* a real alpha channel: values between "not there" and "opaque" */
static int soft146(const DWORD *px, int n) { int i; for (i = 0; i < n; i++) if ((px[i] >> 24) != 0 && (px[i] >> 24) != 255) return 1; return 0; }
/* w x h pixels as cx x cy: with soft, areas averaged when it gets smaller
 * (weighted by the alpha); else the nearest pixel.  HeapFree the result. */
static DWORD *scale146(const DWORD *s, int w, int h, int cx, int cy, int soft)
{
    DWORD *o = (DWORD *)mem146((SIZE_T)cx * cy * 4); int x, y;
    if (!o) return NULL;
    if (cx == w && cy == h) { memcpy(o, s, (SIZE_T)w * h * 4); return o; }
    if (!soft) {
        for (y = 0; y < cy; y++) for (x = 0; x < cx; x++) o[y * cx + x] = s[(int)((long)y * h / cy) * w + (int)((long)x * w / cx)];
        return o;
    }
    for (y = 0; y < cy; y++) {
        int y0 = (int)((long)y * h / cy), y1 = (int)((long)(y + 1) * h / cy);
        if (y1 <= y0) y1 = y0 + 1;
        for (x = 0; x < cx; x++) {
            int x0 = (int)((long)x * w / cx), x1 = (int)((long)(x + 1) * w / cx), i, k; DWORD a = 0, r = 0, g = 0, b = 0, n;
            if (x1 <= x0) x1 = x0 + 1;
            for (k = y0; k < y1; k++) for (i = x0; i < x1; i++) {
                DWORD p = s[k * w + i], pa = p >> 24;
                a += pa; b += (p & 255) * pa; g += ((p >> 8) & 255) * pa; r += ((p >> 16) & 255) * pa;
            }
            n = (DWORD)(x1 - x0) * (DWORD)(y1 - y0);
            o[y * cx + x] = a ? ((a / n) << 24) | ((r / a) << 16) | ((g / a) << 8) | (b / a) : 0;
        }
    }
    return o;
}

static void drop146(HICON h)
{
    AI146 **pp, *a = NULL;
    if (!g_any146 || !h) return;
    lock146();
    for (pp = slot146(h); *pp; pp = &(*pp)->next) if ((*pp)->h == h) { a = *pp; *pp = a->next; break; }
    LeaveCriticalSection(&g_cs146);
    if (a) HeapFree(GetProcessHeap(), 0, a);
}
static void keep146(HICON h, const DWORD *px, int w, int hgt, BOOL icon, int hx, int hy)
{
    AI146 *a = (AI146 *)mem146(sizeof *a + (SIZE_T)w * hgt * 4), **s;
    if (!a) return;
    drop146(h);
    a->h = h; a->w = w; a->hgt = hgt; a->icon = icon; a->hx = hx; a->hy = hy; a->alpha = soft146(px, w * hgt);
    memcpy(a->px, px, (SIZE_T)w * hgt * 4);
    lock146(); s = slot146(h); a->next = *s; *s = a; g_any146 = 1; LeaveCriticalSection(&g_cs146);
}
int rexsh_icon_kept(HICON h)
{
    AI146 *a;
    if (!g_any146 || !h) return 0;
    lock146();
    for (a = *slot146(h); a && a->h != h; a = a->next) ;
    LeaveCriticalSection(&g_cs146);
    return a != NULL;
}
/* its size, for the static control (shimapi143.c): 0, not in the table */
int rexsh_icon_size(HICON h, int *w, int *hgt)
{
    AI146 *a;
    if (!g_any146 || !h) return 0;
    lock146();
    for (a = *slot146(h); a && a->h != h; a = a->next) ;
    if (a) { *w = a->w; *hgt = a->hgt; }
    LeaveCriticalSection(&g_cs146);
    return a != NULL;
}
/* the pixels of an icon that has alpha, as cx x cy (0: its own size, returned) - HeapFree - or NULL */
DWORD *rexsh_icon_alpha(HICON h, int *cx, int *cy)
{
    AI146 *a; DWORD *r = NULL;
    if (!g_any146 || !h) return NULL;
    lock146();
    for (a = *slot146(h); a && a->h != h; a = a->next) ;
    if (a && a->alpha) {
        if (*cx <= 0) *cx = a->w;
        if (*cy <= 0) *cy = a->hgt;
        r = scale146(a->px, a->w, a->hgt, *cx, *cy, 1);
    }
    LeaveCriticalSection(&g_cs146);
    return r;
}

/* the two bitmaps of such an image: the mask (1: less than half there), the colours */
static int bmps146(const DWORD *s, int cx, int cy, HBITMAP *bm, HBITMAP *bc)
{
    BYTE *col, *msk; int cst = ((cx * 24 + 31) / 32) * 4, mst = ((cx + 15) / 16) * 2, x, y; BITMAPINFOHEADER bh; HDC dc;
    *bm = *bc = NULL;
    col = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (SIZE_T)cst * cy); msk = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (SIZE_T)mst * cy);
    if (col && msk) {
        for (y = 0; y < cy; y++) {
            BYTE *c = col + (SIZE_T)(cy - 1 - y) * cst, *m = msk + (SIZE_T)y * mst;
            for (x = 0; x < cx; x++) {
                DWORD p = s[y * cx + x];
                if ((p >> 24) < 0x70) m[x / 8] |= (BYTE)(0x80 >> (x & 7));
                else { c[x * 3] = (BYTE)p; c[x * 3 + 1] = (BYTE)(p >> 8); c[x * 3 + 2] = (BYTE)(p >> 16); }
            }
        }
        memset(&bh, 0, sizeof bh);
        bh.biSize = sizeof bh; bh.biWidth = cx; bh.biHeight = cy; bh.biPlanes = 1; bh.biBitCount = 24;
        if (xp146()) {                                                              /* Windows XP: its own icons have alpha */
            void *bits = NULL; bh.biBitCount = 32;
            *bc = rex_CreateDIBSection(NULL, (const BITMAPINFO *)&bh, DIB_RGB_COLORS, &bits, NULL, 0);
            if (*bc && bits) for (y = 0; y < cy; y++) memcpy((BYTE *)bits + (SIZE_T)(cy - 1 - y) * cx * 4, s + (SIZE_T)y * cx, (SIZE_T)cx * 4);
        } else {
            dc = GetDC(NULL);
            *bc = CreateDIBitmap(dc, &bh, CBM_INIT, col, (const BITMAPINFO *)&bh, DIB_RGB_COLORS);
            ReleaseDC(NULL, dc);
        }
        *bm = CreateBitmap(cx, cy, 1, 1, msk);
    }
    if (col) HeapFree(GetProcessHeap(), 0, col);
    if (msk) HeapFree(GetProcessHeap(), 0, msk);
    if (*bc && *bm) return 1;
    if (*bc) DeleteObject(*bc);
    if (*bm) DeleteObject(*bm);
    return 0;
}
/* an icon of cx x cy from w x h pixels: the system's with a mask, the image kept */
HICON rexsh_icon_argb(const DWORD *px, int w, int h, int cx, int cy, BOOL icon, int hx, int hy)
{
    DWORD *s, *z = NULL; const DWORD *u; int soft = soft146(px, w * h), sx, sy; HBITMAP bc, bm; ICONINFO ii; HICON r = NULL;
    if (cx <= 0) cx = w;
    if (cy <= 0) cy = h;
    s = scale146(px, w, h, cx, cy, soft);
    if (!s) return NULL;
    sx = cx; sy = cy; u = s;
    if (forced146() && (cx != GetSystemMetrics(SM_CXICON) || cy != GetSystemMetrics(SM_CYICON))) {      /* the system's copy: whole, in its size */
        sx = GetSystemMetrics(SM_CXICON); sy = GetSystemMetrics(SM_CYICON);
        z = scale146(px, w, h, sx, sy, soft);
        if (z) u = z; else { sx = cx; sy = cy; }
    }
    if (bmps146(u, sx, sy, &bm, &bc)) {
        ii.fIcon = icon; ii.xHotspot = (DWORD)(hx * sx / w); ii.yHotspot = (DWORD)(hy * sy / h); ii.hbmMask = bm; ii.hbmColor = bc;
        r = CreateIconIndirect(&ii);
        if (r && tab146() && (soft || forced146())) keep146(r, s, cx, cy, icon, hx * cx / w, hy * cy / h);
        DeleteObject(bc); DeleteObject(bm);
    }
    if (z) HeapFree(GetProcessHeap(), 0, z);
    HeapFree(GetProcessHeap(), 0, s);
    return r;
}
/* a copy of an icon that has alpha, as cx x cy (0: its size); NULL: it has none */
HICON rexsh_icon_copy(HICON h, int cx, int cy)
{
    AI146 *a, *c = NULL; HICON r = NULL;
    if (!g_any146 || !h) return NULL;
    lock146();
    for (a = *slot146(h); a && a->h != h; a = a->next) ;
    if (a) { SIZE_T n = sizeof *a + (SIZE_T)a->w * a->hgt * 4; c = (AI146 *)mem146(n); if (c) memcpy(c, a, n - sizeof(DWORD)); }
    LeaveCriticalSection(&g_cs146);
    if (c) { r = rexsh_icon_argb(c->px, c->w, c->hgt, cx, cy, c->icon, c->hx, c->hy); HeapFree(GetProcessHeap(), 0, c); }
    return r;
}

REXAPI BOOL WINAPI rex_DestroyIcon(HICON h) { drop146(h); return DestroyIcon(h); }
REXAPI HICON WINAPI rex_CopyIcon(HICON h) { HICON r = rexsh_icon_copy(h, 0, 0); return r ? r : CopyIcon(h); }

/* CreateIconIndirect: with a 32-bit DIB section that has alpha (programs that
 * paint their icons, ReactOS's ImageList_GetIcon); on NT 3.1 every colour icon
 * that is not of the system's size */
REXAPI HICON WINAPI rex_CreateIconIndirect(PICONINFO ii)
{
    DS146 ds; HICON r = NULL; int w, h, x, y, n; DWORD *px;
    memset(&ds, 0, sizeof ds);
    if (!tab146() || !ii || !ii->hbmColor || !ii->fIcon || (n = rex_GetObjectA(ii->hbmColor, sizeof ds, &ds)) < (int)sizeof(BITMAP) ||
        ds.bm.bmWidth <= 0 || ds.bm.bmWidth > 256 || ds.bm.bmHeight <= 0 || ds.bm.bmHeight > 256) return CreateIconIndirect(ii);
    w = ds.bm.bmWidth; h = ds.bm.bmHeight;
    px = (DWORD *)mem146((SIZE_T)w * h * 4);
    if (!px) return CreateIconIndirect(ii);
    if (n == (int)sizeof ds && ds.bm.bmBits && ds.bm.bmBitsPixel == 32 && ds.bh.biHeight) {
        for (y = 0; y < h; y++) memcpy(px + (SIZE_T)y * w, (const BYTE *)ds.bm.bmBits + (SIZE_T)(ds.bh.biHeight > 0 ? h - 1 - y : y) * w * 4, (SIZE_T)w * 4);
        if (rexsh_has_alpha(px, w * h)) r = rexsh_icon_argb(px, w, h, w, h, TRUE, (int)ii->xHotspot, (int)ii->yHotspot);
    }
    if (!r && forced146() && (w != GetSystemMetrics(SM_CXICON) || h != GetSystemMetrics(SM_CYICON)) && ii->hbmMask) {
        BITMAP m; BITMAPINFO bi; HDC dc; BYTE *mb = NULL; int ok = 0;
        memset(&bi, 0, sizeof bi);
        bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = -h; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
        dc = GetDC(NULL);
        if (GetObjectA(ii->hbmMask, sizeof m, &m) && m.bmWidth >= w && m.bmHeight >= h && m.bmBitsPixel * m.bmPlanes == 1 &&
            rex_GetDIBits(dc, ii->hbmColor, 0, (UINT)h, px, &bi, DIB_RGB_COLORS) > 0 &&
            (mb = (BYTE *)mem146((SIZE_T)m.bmWidthBytes * m.bmHeight)) != NULL && GetBitmapBits(ii->hbmMask, (LONG)m.bmWidthBytes * m.bmHeight, mb)) {
            ok = 1;
            for (y = 0; y < h; y++) for (x = 0; x < w; x++) {
                DWORD c = px[y * w + x] & 0xFFFFFFUL;
                if ((mb[y * m.bmWidthBytes + x / 8] >> (7 - (x & 7))) & 1) { if (c) ok = 0; px[y * w + x] = 0; }      /* (a pixel that inverts the screen: the system's way) */
                else px[y * w + x] = c | 0xFF000000UL;
            }
        }
        ReleaseDC(NULL, dc);
        if (mb) HeapFree(GetProcessHeap(), 0, mb);
        if (ok) r = rexsh_icon_argb(px, w, h, w, h, TRUE, (int)ii->xHotspot, (int)ii->yHotspot);
    }
    HeapFree(GetProcessHeap(), 0, px);
    return r ? r : CreateIconIndirect(ii);
}
/* An icon that has only a mask, for ReactOS's image lists: its colours as a 32-bit bitmap with that mask for the alpha.
 * They note such an image as one without alpha, and a list of 32 bits made without a mask (ILC_COLOR32, today's usual way)
 * then draws it with nothing left out: the two arrows of Rufus 4.16 were black squares on Windows 95 (its other icons have
 * alpha).  Not for an icon that inverts what is below it, and not when the colours have an alpha channel already. */
static void solid146(PICONINFO ii)
{
    BITMAP b, m; struct { BITMAPINFOHEADER h; DWORD c[2]; } bi; DWORD *px = NULL; BYTE *mb = NULL; HDC dc; int w, hh, x, y, ok = 0; DWORD st; HBITMAP n; DS146 ds;
    if (!tab146() || !ii->hbmColor || !ii->hbmMask || !rex_GetObjectA(ii->hbmColor, sizeof b, &b) || !GetObjectA(ii->hbmMask, sizeof m, &m)) return;
    w = b.bmWidth; hh = b.bmHeight; st = ((DWORD)w + 31) / 32 * 4;
    if (w <= 0 || hh <= 0 || w > 256 || hh > 256 || m.bmWidth != w || m.bmHeight != hh || m.bmPlanes * m.bmBitsPixel != 1) return;
    px = (DWORD *)mem146((SIZE_T)w * hh * 4); mb = (BYTE *)mem146((SIZE_T)st * hh);
    if (px && mb) {
        memset(&bi, 0, sizeof bi); bi.h.biSize = sizeof bi.h; bi.h.biWidth = w; bi.h.biHeight = hh; bi.h.biPlanes = 1; bi.h.biBitCount = 32;      /* bottom-up, both */
        dc = GetDC(NULL);
        ok = rex_GetDIBits(dc, ii->hbmColor, 0, (UINT)hh, px, (BITMAPINFO *)&bi, DIB_RGB_COLORS) == hh;
        bi.h.biBitCount = 1; bi.h.biSizeImage = 0;
        ok = ok && rex_GetDIBits(dc, ii->hbmMask, 0, (UINT)hh, mb, (BITMAPINFO *)&bi, DIB_RGB_COLORS) == hh;
        ReleaseDC(NULL, dc);
        for (y = 0; ok && y < hh; y++) for (x = 0; x < w; x++) {
            DWORD c = px[y * w + x];
            if (c >> 24) { ok = 0; break; }
            if ((mb[(DWORD)y * st + x / 8] >> (7 - (x & 7))) & 1) { if (c) { ok = 0; break; } } else px[y * w + x] = c | 0xFF000000UL;
        }
    }
    if (ok && (n = rexsh_ros_bitmap(w, hh)) != NULL) {
        memset(&ds, 0, sizeof ds);
        if (rex_GetObjectA(n, sizeof ds, &ds) == (int)sizeof ds && ds.bm.bmBits) { memcpy(ds.bm.bmBits, px, (SIZE_T)w * hh * 4); DeleteObject(ii->hbmColor); ii->hbmColor = n; }
        else rex_DeleteObject(n);
    }
    if (px) HeapFree(GetProcessHeap(), 0, px);
    if (mb) HeapFree(GetProcessHeap(), 0, mb);
}
int rexsh_deep_view(void);                                                         /* shimapi261.c */
REXAPI BOOL WINAPI rex_GetIconInfo(HICON h, PICONINFO ii)
{
    const void *ra = ((void *const *)&h)[-1];                                     /* the caller */
    AI146 *a, *c = NULL; int y;
    if (!h || !ii) return GetIconInfo(h, ii);
    lock146();
    for (a = *slot146(h); a && a->h != h; a = a->next) ;
    if (a) { SIZE_T n = sizeof *a + (SIZE_T)a->w * a->hgt * 4; c = (AI146 *)mem146(n); if (c) memcpy(c, a, n - sizeof(DWORD)); }
    LeaveCriticalSection(&g_cs146);
    if (!c) { BOOL r = GetIconInfo(h, ii); if (r && (rexsh_ros_caller(ra) || rexsh_deep_view())) solid146(ii); return r; }
    ii->fIcon = c->icon; ii->xHotspot = (DWORD)c->hx; ii->yHotspot = (DWORD)c->hy;
    if (!bmps146(c->px, c->w, c->hgt, &ii->hbmMask, &ii->hbmColor)) { HeapFree(GetProcessHeap(), 0, c); return FALSE; }
    /* a program that is shown a display of 32 bits (shimapi261.c) reads the colours as such: a bitmap of 4 bits, whose points are
     * numbers of colours, gave Double Commander black drives */
    if (rexsh_ros_caller(ra) || rexsh_deep_view()) {
        /* ReactOS's image lists: the 32-bit bitmap - also when the alpha is only
         * the mask, or a list without a mask puts the icon on a white square */
        HBITMAP b = rexsh_ros_bitmap(c->w, c->hgt); DS146 ds;
        memset(&ds, 0, sizeof ds);
        if (b && rex_GetObjectA(b, sizeof ds, &ds) == (int)sizeof ds && ds.bm.bmBits) {
            for (y = 0; y < c->hgt; y++) memcpy((BYTE *)ds.bm.bmBits + (SIZE_T)(c->hgt - 1 - y) * c->w * 4, c->px + (SIZE_T)y * c->w, (SIZE_T)c->w * 4);
            DeleteObject(ii->hbmColor); ii->hbmColor = b;
        } else if (b) rex_DeleteObject(b);
    }
    HeapFree(GetProcessHeap(), 0, c);
    return TRUE;
}

/* ---- icons of a file ---------------------------------------------------------
 * NT 3.x's SHELL32 makes them in the system's one size and depth and knows
 * neither 32-bit nor PNG images; the file's icons through REXSHIM's loader
 * (PrivateExtractIcons, shimapi142.c) first, then the system (16-bit files). */
UINT WINAPI rex_PrivateExtractIconsW(LPCWSTR file, int idx, int cx, int cy, HICON *out, UINT *ids, UINT n, UINT fl);
HICON rexsh_extract_icon(LPCWSTR file, int idx, int cx, int cy)
{
    HICON h = NULL; UINT g;
    if (!rexsh_icon_table() || !file) return NULL;
    g = rex_PrivateExtractIconsW(file, idx, cx, cy, &h, NULL, 1, 0);
    return g && g != 0xFFFFFFFFUL ? h : NULL;
}
static FARPROC shell146(const char *fn)
{
    HMODULE m = GetModuleHandleA("SHELL32.DLL");
    if (!m) m = LoadLibraryA("SHELL32.DLL");
    return m ? GetProcAddress(m, fn) : NULL;
}
const WCHAR *rexsh_lfn(const WCHAR *in, WCHAR *out, int cap, int create);     /* shimapi90.c: a long name on an 8.3 drive */
const char *rexsh_lfn_a(const char *in, char *out, int cap, int create);
REXAPI HICON WINAPI rex_ExtractIconW(HINSTANCE hi, LPCWSTR file, UINT idx)
{
    typedef HICON (WINAPI *P)(HINSTANCE, LPCWSTR, UINT); P f = (P)shell146("ExtractIconW"); HICON h; WCHAR b[MAX_PATH * 2];
    if (file) file = rexsh_lfn(file, b, MAX_PATH * 2, 0);
    if (idx != (UINT)-1 && (h = rexsh_extract_icon(file, (int)idx, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON))) != NULL) return h;
    return f ? f(hi, file, idx) : NULL;
}
REXAPI HICON WINAPI rex_ExtractIconA(HINSTANCE hi, LPCSTR file, UINT idx)
{
    typedef HICON (WINAPI *P)(HINSTANCE, LPCSTR, UINT); P f = (P)shell146("ExtractIconA"); HICON h; WCHAR w[MAX_PATH]; char b[MAX_PATH * 2];
    if (file) file = rexsh_lfn_a(file, b, MAX_PATH * 2, 0);
    if (idx != (UINT)-1 && file && MultiByteToWideChar(CP_ACP, 0, file, -1, w, MAX_PATH) &&
        (h = rexsh_extract_icon(w, (int)idx, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON))) != NULL) return h;
    return f ? f(hi, file, idx) : NULL;
}
