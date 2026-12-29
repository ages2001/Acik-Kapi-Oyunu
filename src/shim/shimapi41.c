/*
 * shimapi41.c - RetroExtender shim: LoadImage where USER32 has none (NT 3.1),
 *               icons of every colour depth, LookupIconIdFromDirectoryEx
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * LoadImage came with Windows 95 / NT 3.51.  Programs load their window and
 * tray icons from .ico files with it (LR_LOADFROMFILE: Electron's
 * nativeImage, "Failed to load image from path ...\icon.ico" on NT 3.1) and
 * ask for a size.  Here:
 *
 *   IMAGE_ICON / IMAGE_CURSOR  from a file (.ico / .cur) or from the
 *       module's RT_GROUP_ICON / RT_GROUP_CURSOR resource: the entry closest
 *       to the size asked (cx / cy, LR_DEFAULTSIZE = the system metric, 0 =
 *       the image for that metric in its own size) and to the display's colour depth; 1, 4, 8,
 *       16, 24 and 32 bits per pixel (the alpha is kept beside the icon,
 *       shimapi146.c, and becomes the mask the system draws with); scaled to the size asked
 *       (nearest pixel); made with CreateIconIndirect, so the same on every
 *       system.  PNG-compressed entries (Vista's 256x256, and the small
 *       images of some programs) are decoded (shimapi86.c); at the same
 *       size another entry is preferred;
 *   IMAGE_BITMAP  from a .bmp file or a resource; LR_CREATEDIBSECTION gives
 *       a DIB section; LR_LOADTRANSPARENT, LR_LOADMAP3DCOLORS, LR_MONOCHROME
 *       and a size other than the image's (plain41);
 *   LookupIconIdFromDirectoryEx  the same choice, for a resource directory.
 * Other flags (LR_SHARED, LR_DEFAULTCOLOR ...) change nothing here.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
HBITMAP WINAPI rex_CreateDIBitmap(HDC dc, const BITMAPINFOHEADER *h, DWORD init, const void *bits, const BITMAPINFO *bi, UINT use);       /* shimapi17.c: pictures are mixed on a display of few colours */

#define REXAPI

static FARPROC host41(const char *dll, const char *fn)
{
    HMODULE m = GetModuleHandleA(dll), self = GetModuleHandleA("REXSHIM.DLL");
    FARPROC f; MEMORY_BASIC_INFORMATION mi; DWORD e = GetLastError();
    if (!m) m = rexsh_host_lib(dll);
    f = m ? GetProcAddress(m, fn) : NULL;
    SetLastError(e);
    if (f && self && VirtualQuery((LPCVOID)f, &mi, sizeof mi) && mi.AllocationBase == (PVOID)self) return NULL;
    return f;
}

/* one directory entry, from a file (16 bytes) or a resource (14 bytes) */
typedef struct { int w, h, bpp, png; DWORD size; const BYTE *bits; WORD hx, hy; WORD id; } RX_ICE;

static int screen_bpp41(void)
{
    HDC dc = GetDC(NULL); int b = GetDeviceCaps(dc, BITSPIXEL) * GetDeviceCaps(dc, PLANES);
    ReleaseDC(NULL, dc);
    return b;
}
/* the entry closest in size, then in depth (not above the display's) */
static int pick41(const RX_ICE *e, int n, int cx, int cy)
{
    int i, best = -1; long bs = 0x7FFFFFFF; int sb = screen_bpp41();
    for (i = 0; i < n; i++) {
        long d; int bpp = e[i].bpp ? e[i].bpp : 8;
        if (e[i].png > 1) continue;                    /* unusable */
        d = (long)(e[i].w - cx) * (e[i].w - cx) + (long)(e[i].h - cy) * (e[i].h - cy);
        d *= 64;
        if (e[i].png) d += 48;                         /* a PNG image: after the others of its size */
        d += bpp > sb ? 32 + bpp - sb : sb - bpp;     /* deeper than the screen: last choice at this size */
        if (d < bs) { bs = d; best = i; }
    }
    return best;
}

int rexsh_has_alpha(const DWORD *px, int n);                                     /* shimapi146.c: icons with alpha */
HICON rexsh_icon_argb(const DWORD *px, int w, int h, int cx, int cy, BOOL icon, int hx, int hy);
int rexsh_icon_table(void);
/* one pixel of a row, BGRA (alpha: what a 32-bit image has there, else 0) */
static DWORD pixel41(const BYTE *r, int x, int bpp, const BYTE *pal, int ncol)
{
    int i; WORD v;
    switch (bpp) {
    case 32: return *(const DWORD *)(r + (SIZE_T)x * 4);
    case 24: return r[x * 3] | ((DWORD)r[x * 3 + 1] << 8) | ((DWORD)r[x * 3 + 2] << 16);
    case 16: v = (WORD)(r[x * 2] | (r[x * 2 + 1] << 8)); return ((DWORD)(v & 31) << 3) | ((DWORD)((v >> 5) & 31) << 11) | ((DWORD)((v >> 10) & 31) << 19);
    }
    i = bpp == 8 ? r[x] : bpp == 4 ? (r[x / 2] >> (x & 1 ? 0 : 4)) & 15 : (r[x / 8] >> (7 - (x & 7))) & 1;
    return i < ncol ? *(const DWORD *)(pal + i * 4) & 0xFFFFFFUL : 0;
}
/* a DIB (BITMAPINFOHEADER + colours + XOR + AND) into an icon of cx x cy */
static HICON build41(const BYTE *dib, DWORD size, BOOL icon, int hx, int hy, int cx, int cy)
{
    const BITMAPINFOHEADER *bh = (const BITMAPINFOHEADER *)dib;
    int w, h, bpp, ncol, xstride, astride, x, y; const BYTE *pal, *xor_, *and_;
    BYTE *col, *msk; int cstride, mstride; HDC dc; HBITMAP bc, bm; ICONINFO ii; HICON r; BITMAPINFOHEADER out;
    if (size < sizeof *bh || bh->biSize < sizeof *bh) { SetLastError(ERROR_INVALID_DATA); return NULL; }
    w = bh->biWidth; h = bh->biHeight / 2; bpp = bh->biBitCount;
    if (w <= 0 || h <= 0 || w > 1024 || h > 1024) { SetLastError(ERROR_INVALID_DATA); return NULL; }
    if (bpp != 1 && bpp != 4 && bpp != 8 && bpp != 16 && bpp != 24 && bpp != 32) { SetLastError(ERROR_NOT_SUPPORTED); return NULL; }
    ncol = bpp <= 8 ? (bh->biClrUsed ? (int)bh->biClrUsed : 1 << bpp) : 0;
    pal = dib + bh->biSize;
    xor_ = pal + ncol * 4;
    if (bh->biCompression == 3) xor_ += 12;            /* BI_BITFIELDS masks */
    xstride = ((w * bpp + 31) / 32) * 4;
    astride = ((w + 31) / 32) * 4;
    and_ = xor_ + xstride * h;
    if ((DWORD)(and_ - dib) + (DWORD)(astride * h) > size) {
        if ((DWORD)(and_ - dib) > size) { SetLastError(ERROR_INVALID_DATA); return NULL; }
        and_ = NULL;                                    /* some 32-bit icons leave the mask out */
    }
    if (bpp == 32 || (icon && rexsh_icon_table())) {    /* with an alpha channel, and on NT 3.1 every icon: the image is kept (shimapi146.c) */
        DWORD *px = (DWORD *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)w * h * 4); HICON r32; int alpha = 0;
        if (!px) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return NULL; }
        for (y = 0; y < h; y++) for (x = 0; x < w; x++) px[y * w + x] = pixel41(xor_ + (SIZE_T)(h - 1 - y) * xstride, x, bpp, pal, ncol);
        if (bpp == 32) alpha = rexsh_has_alpha(px, w * h);
        if (!alpha) for (y = 0; y < h; y++) {           /* the mask: there or not (32 bits without alpha too) */
            const BYTE *ar = and_ ? and_ + (SIZE_T)(h - 1 - y) * astride : NULL;
            for (x = 0; x < w; x++) px[y * w + x] = ar && ((ar[x / 8] >> (7 - (x & 7))) & 1) ? 0 : (px[y * w + x] & 0xFFFFFFUL) | 0xFF000000UL;
        }
        if (alpha || (icon && rexsh_icon_table())) {
            r32 = rexsh_icon_argb(px, w, h, cx, cy, icon, hx, hy);
            HeapFree(GetProcessHeap(), 0, px);
            return r32;
        }
        HeapFree(GetProcessHeap(), 0, px);
    }
    if (cx <= 0) cx = w;
    if (cy <= 0) cy = h;
    cstride = ((cx * 24 + 31) / 32) * 4;
    mstride = ((cx + 15) / 16) * 2;                     /* CreateBitmap rows: WORD-aligned, top-down */
    col = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, cstride * cy);
    msk = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, mstride * cy);
    if (!col || !msk) { if (col) HeapFree(GetProcessHeap(), 0, col); if (msk) HeapFree(GetProcessHeap(), 0, msk); SetLastError(ERROR_NOT_ENOUGH_MEMORY); return NULL; }
    for (y = 0; y < cy; y++) {
        int sy = y * h / cy, srow = h - 1 - sy;         /* source rows are bottom-up */
        const BYTE *xr = xor_ + srow * xstride, *ar = and_ ? and_ + srow * astride : NULL;
        BYTE *cr = col + (cy - 1 - y) * cstride, *mr = msk + y * mstride;   /* the colour DIB bottom-up, the mask top-down */
        for (x = 0; x < cx; x++) {
            int sx = x * w / cx, transp = 0; BYTE b = 0, g = 0, rr = 0;
            switch (bpp) {
            case 1: case 4: case 8: {
                int idx = bpp == 8 ? xr[sx] : bpp == 4 ? (xr[sx / 2] >> (sx & 1 ? 0 : 4)) & 15 : (xr[sx / 8] >> (7 - (sx & 7))) & 1;
                if (idx < ncol) { b = pal[idx * 4]; g = pal[idx * 4 + 1]; rr = pal[idx * 4 + 2]; }
                break;
            }
            case 16: { WORD v = (WORD)(xr[sx * 2] | (xr[sx * 2 + 1] << 8));
                b = (BYTE)((v & 31) << 3); g = (BYTE)(((v >> 5) & 31) << 3); rr = (BYTE)(((v >> 10) & 31) << 3); break; }
            case 24: b = xr[sx * 3]; g = xr[sx * 3 + 1]; rr = xr[sx * 3 + 2]; break;
            case 32: b = xr[sx * 4]; g = xr[sx * 4 + 1]; rr = xr[sx * 4 + 2]; break;
            }
            if (ar && ((ar[sx / 8] >> (7 - (sx & 7))) & 1)) transp = 1;
            if (transp) { mr[x / 8] |= (BYTE)(0x80 >> (x & 7)); b = g = rr = 0; }   /* transparent: black colour, mask 1 */
            cr[x * 3] = b; cr[x * 3 + 1] = g; cr[x * 3 + 2] = rr;
        }
    }
    memset(&out, 0, sizeof out);
    out.biSize = sizeof out; out.biWidth = cx; out.biHeight = cy; out.biPlanes = 1; out.biBitCount = 24;
    dc = GetDC(NULL);
    bc = rex_CreateDIBitmap(dc, &out, CBM_INIT, col, (const BITMAPINFO *)&out, DIB_RGB_COLORS);
    ReleaseDC(NULL, dc);
    bm = CreateBitmap(cx, cy, 1, 1, msk);
    HeapFree(GetProcessHeap(), 0, col); HeapFree(GetProcessHeap(), 0, msk);
    if (!bc || !bm) { if (bc) DeleteObject(bc); if (bm) DeleteObject(bm); return NULL; }
    ii.fIcon = icon; ii.xHotspot = (DWORD)(hx * cx / w); ii.yHotspot = (DWORD)(hy * cy / h);
    ii.hbmMask = bm; ii.hbmColor = bc;
    r = CreateIconIndirect(&ii);
    DeleteObject(bc); DeleteObject(bm);
    return r;
}

BYTE *rexsh_png_dib(const BYTE *p, DWORD n, DWORD *outsz);   /* shimapi86.c */
/* build41 for an image that may be a PNG file */
static HICON buildany41(const BYTE *b, DWORD sz, BOOL icon, int hx, int hy, int cx, int cy)
{
    if (sz >= 8 && !memcmp(b, "\x89PNG", 4)) {
        DWORD n = 0; BYTE *d = rexsh_png_dib(b, sz, &n); HICON r;
        if (!d) { SetLastError(ERROR_INVALID_DATA); return NULL; }
        r = build41(d, n, icon, hx, hy, cx, cy);
        HeapFree(GetProcessHeap(), 0, d);
        return r;
    }
    return build41(b, sz, icon, hx, hy, cx, cy);
}

static void size41(UINT type, UINT fl, int *cx, int *cy)
{
    if (type == IMAGE_BITMAP) return;                   /* (its own size) */
    if (*cx == 0 && (fl & 0x40)) *cx = GetSystemMetrics(type == IMAGE_CURSOR ? SM_CXCURSOR : SM_CXICON);   /* LR_DEFAULTSIZE */
    if (*cy == 0 && (fl & 0x40)) *cy = GetSystemMetrics(type == IMAGE_CURSOR ? SM_CYCURSOR : SM_CYICON);
}

/* No size given and no LR_DEFAULTSIZE: the image that suits the system's icon
 * size, in its own size (LookupIconIdFromDirectoryEx, which LoadImage chooses
 * with, takes SM_CXICON for 0) - the 64 x 64 one of Winamp's error reporter
 * hung out of its window */
static int own41(int c, UINT type, int y) { return c > 0 ? c : GetSystemMetrics(type == IMAGE_CURSOR ? (y ? SM_CYCURSOR : SM_CXCURSOR) : (y ? SM_CYICON : SM_CXICON)); }
static HANDLE icofile41(const BYTE *d, DWORD n, UINT type, int cx, int cy)
{
    RX_ICE e[64]; int cnt, i, k; WORD t;
    if (n < 6) { SetLastError(ERROR_INVALID_DATA); return NULL; }
    memcpy(&t, d + 2, 2); cnt = d[4] | (d[5] << 8);
    if ((t != 1 && t != 2) || cnt <= 0 || 6 + 16 * cnt > (int)n) { SetLastError(ERROR_INVALID_DATA); return NULL; }
    if (cnt > 64) cnt = 64;
    for (i = 0; i < cnt; i++) {
        const BYTE *p = d + 6 + 16 * i; DWORD sz, off;
        memcpy(&sz, p + 8, 4); memcpy(&off, p + 12, 4);
        e[i].w = p[0] ? p[0] : 256; e[i].h = p[1] ? p[1] : 256;
        e[i].hx = (WORD)(p[4] | (p[5] << 8)); e[i].hy = (WORD)(p[6] | (p[7] << 8));
        e[i].bpp = t == 1 ? e[i].hy : 0;
        e[i].size = sz; e[i].bits = (off < n && sz <= n - off) ? d + off : NULL;
        e[i].png = e[i].bits && sz >= 8 && !memcmp(e[i].bits, "\x89PNG", 4);
        if (e[i].bits && !e[i].png && sz >= 16) { WORD b; memcpy(&b, e[i].bits + 14, 2); e[i].bpp = b; }
        if (!e[i].bits) e[i].png = 2;                   /* unusable */
    }
    k = pick41(e, cnt, own41(cx, type, 0), own41(cy, type, 1));
    if (k < 0) { SetLastError(ERROR_INVALID_DATA); return NULL; }
    if (cx <= 0) cx = e[k].w;
    if (cy <= 0) cy = e[k].h;
    return (HANDLE)buildany41(e[k].bits, e[k].size, type == IMAGE_ICON, t == 2 ? e[k].hx : 0, t == 2 ? e[k].hy : 0, cx, cy);
}

static BYTE *readfile41(LPCSTR path, DWORD *n)
{
    HANDLE f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    DWORD sz, got = 0; BYTE *b;
    if (f == INVALID_HANDLE_VALUE) return NULL;
    sz = GetFileSize(f, NULL);
    if (sz == 0xFFFFFFFF || sz > 64 * 1024 * 1024) { CloseHandle(f); SetLastError(ERROR_INVALID_DATA); return NULL; }
    b = (BYTE *)HeapAlloc(GetProcessHeap(), 0, sz ? sz : 1);
    if (b && !ReadFile(f, b, sz, &got, NULL)) { HeapFree(GetProcessHeap(), 0, b); b = NULL; }
    CloseHandle(f);
    *n = got;
    return b;
}

static HANDLE bmpfile41(const BYTE *d, DWORD n, UINT fl)
{
    const BITMAPINFOHEADER *bh; DWORD off; HDC dc; HBITMAP r = NULL;
    if (n < 14 + 40 || d[0] != 'B' || d[1] != 'M') { SetLastError(ERROR_INVALID_DATA); return NULL; }
    memcpy(&off, d + 10, 4);
    bh = (const BITMAPINFOHEADER *)(d + 14);
    if (off >= n) { SetLastError(ERROR_INVALID_DATA); return NULL; }
    if (fl & 0x2000) {                                  /* LR_CREATEDIBSECTION */
        typedef HBITMAP (WINAPI *P)(HDC, const BITMAPINFO *, UINT, void **, HANDLE, DWORD);
        P cds = (P)host41("GDI32.DLL", "CreateDIBSection");
        void *bits = NULL;
        if (cds && (r = cds(NULL, (const BITMAPINFO *)bh, DIB_RGB_COLORS, &bits, NULL, 0)) != NULL && bits) {
            int stride = ((bh->biWidth * bh->biBitCount + 31) / 32) * 4;
            DWORD len = (DWORD)stride * (DWORD)(bh->biHeight < 0 ? -bh->biHeight : bh->biHeight);
            if (len > n - off) len = n - off;
            memcpy(bits, d + off, len);
            return r;
        }
    }
    dc = GetDC(NULL);
    r = rex_CreateDIBitmap(dc, bh, CBM_INIT, d + off, (const BITMAPINFO *)bh, DIB_RGB_COLORS);
    ReleaseDC(NULL, dc);
    return r;
}

/* a bitmap resource on NT 3.x: its USER32 reads no 32-bit BI_BITFIELDS image
 * nor a BITMAPV4/V5 header (measured on NT 3.1: the ReactOS common controls'
 * standard toolbar bitmaps, 32-bit with alpha, did not load - every toolbar
 * button from them was empty).  The image is made a 32-bit BI_RGB one (alpha
 * kept) for a DIB section, a 24-bit one for a device bitmap; other images go
 * to the system as before. */
HBITMAP WINAPI rex_CreateDIBSection(HDC dc, const BITMAPINFO *bi, UINT use, void **bits, HANDLE sec, DWORD off);
static unsigned shift41(DWORD m) { unsigned k = 0; if (!m) return 0; while (!(m & 1)) { m >>= 1; k++; } return k; }
static unsigned bits41(DWORD m) { unsigned k = 0; while (m) { k += m & 1; m >>= 1; } return k; }
static BYTE chan41(DWORD px, DWORD m)
{
    unsigned sh = shift41(m), nb = bits41(m); DWORD v;
    if (!m) return 0;
    v = (px & m) >> sh;
    if (nb >= 8) return (BYTE)(v >> (nb - 8));
    return (BYTE)(v * 255 / ((1UL << nb) - 1));
}
/* a resource by its name; on Windows 9x a number of 8000h or more is looked
 * up under the number REXSETUP / REXLDR gave it (rexpe_low_resids) */
static HRSRC find41(HINSTANCE hi, LPCSTR nm, UINT type)
{
    HRSRC r = FindResourceA(hi, nm, (LPCSTR)(ULONG_PTR)type); ULONG_PTR v = (ULONG_PTR)nm;
    if (!r && hi && (GetVersion() & 0x80000000UL) && !(v >> 16) && v >= 0x8000) r = FindResourceA(hi, (LPCSTR)(v & 0x7FFF), (LPCSTR)(ULONG_PTR)type);
    return r;
}
static HANDLE bmpres41(HINSTANCE hi, LPCSTR nm, UINT fl)
{
    HRSRC rs = find41(hi, nm, 2);                         /* RT_BITMAP */
    HGLOBAL g; const BYTE *d; const BITMAPINFOHEADER *bh; DWORD n, rm, gm, bm, am, sst, dst, len;
    int w, h, ah, y, x, dib = (fl & 0x2000) != 0, obpp; BITMAPINFOHEADER nh; BYTE *out; const BYTE *src;
    HBITMAP r = NULL; void *bits = NULL;
    if (!rs) return NULL;
    g = LoadResource(hi, rs); d = g ? (const BYTE *)LockResource(g) : NULL; n = SizeofResource(hi, rs);
    if (!d || n < 40) return NULL;
    bh = (const BITMAPINFOHEADER *)d;
    if (bh->biSize < 40 || bh->biPlanes != 1) return NULL;
    if (!((bh->biBitCount == 32 || bh->biBitCount == 16) && (bh->biCompression == BI_BITFIELDS || bh->biCompression == BI_RGB)) &&
        bh->biSize == 40) return NULL;                 /* the system reads it */
    if (bh->biBitCount != 32 && bh->biBitCount != 16 && bh->biBitCount != 24) return NULL;
    if (bh->biCompression != BI_RGB && bh->biCompression != BI_BITFIELDS) return NULL;
    w = bh->biWidth; h = bh->biHeight; ah = h < 0 ? -h : h;
    if (w <= 0 || ah <= 0 || w > 16384 || ah > 16384) return NULL;
    if (bh->biCompression == BI_BITFIELDS) {
        const DWORD *mk = (const DWORD *)(d + 40);     /* in a V4/V5 header, or after a plain one */
        if (n < 52) return NULL;
        rm = mk[0]; gm = mk[1]; bm = mk[2];
        am = bh->biSize >= 56 ? mk[3] : 0;
    } else if (bh->biBitCount == 16) { rm = 0x7C00; gm = 0x03E0; bm = 0x001F; am = 0; }
    else { rm = 0xFF0000; gm = 0xFF00; bm = 0xFF; am = bh->biBitCount == 32 ? 0xFF000000UL : 0; }
    src = d + bh->biSize + (bh->biSize == 40 && bh->biCompression == BI_BITFIELDS ? 12 : 0) + bh->biClrUsed * 4;
    sst = ((DWORD)w * bh->biBitCount + 31) / 32 * 4;
    if ((DWORD)(src - d) + sst * (DWORD)ah > n) return NULL;
    obpp = dib ? 32 : 24;
    dst = ((DWORD)w * obpp + 31) / 32 * 4; len = dst * (DWORD)ah;
    out = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, len);
    if (!out) return NULL;
    for (y = 0; y < ah; y++) {
        const BYTE *sp = src + sst * (DWORD)y; BYTE *dp = out + dst * (DWORD)y;
        for (x = 0; x < w; x++) {
            DWORD px;
            if (bh->biBitCount == 32) px = (DWORD)sp[4 * x] | ((DWORD)sp[4 * x + 1] << 8) | ((DWORD)sp[4 * x + 2] << 16) | ((DWORD)sp[4 * x + 3] << 24);
            else if (bh->biBitCount == 24) px = (DWORD)sp[3 * x] | ((DWORD)sp[3 * x + 1] << 8) | ((DWORD)sp[3 * x + 2] << 16);
            else px = (DWORD)sp[2 * x] | ((DWORD)sp[2 * x + 1] << 8);
            dp[0] = chan41(px, bm); dp[1] = chan41(px, gm); dp[2] = chan41(px, rm);
            if (obpp == 32) { dp[3] = am ? chan41(px, am) : 0; dp += 4; } else dp += 3;
        }
    }
    memset(&nh, 0, sizeof nh);
    nh.biSize = 40; nh.biWidth = w; nh.biHeight = h; nh.biPlanes = 1; nh.biBitCount = (WORD)obpp; nh.biCompression = BI_RGB;
    nh.biSizeImage = len;
    if (dib) {
        r = rex_CreateDIBSection(NULL, (const BITMAPINFO *)&nh, DIB_RGB_COLORS, &bits, NULL, 0);
        if (r && bits) memcpy(bits, out, len);
        else if (r) { DeleteObject(r); r = NULL; }
    }
    if (!r) {
        HDC dc = GetDC(NULL);
        nh.biBitCount = 24;
        if (obpp == 32) {                              /* the DIB section failed: a device bitmap from 24 bits */
            DWORD s3 = ((DWORD)w * 24 + 31) / 32 * 4;
            for (y = 0; y < ah; y++) for (x = 0; x < w; x++) memmove(out + s3 * y + 3 * x, out + dst * y + 4 * x, 3);
            nh.biSizeImage = s3 * (DWORD)ah;
        }
        r = rex_CreateDIBitmap(dc, &nh, CBM_INIT, out, (const BITMAPINFO *)&nh, DIB_RGB_COLORS);
        ReleaseDC(NULL, dc);
    }
    HeapFree(GetProcessHeap(), 0, out);
    return r;
}

/* Any other image: up to 8 bits per pixel, 24 bits, run-length coded, with the
 * header of OS/2 1.x.  Its colours are changed as asked (LR_LOADTRANSPARENT:
 * the one of the first pixel becomes the window's; LR_LOADMAP3DCOLORS: three
 * greys become those of the buttons) - Winamp loads the check marks of its
 * lists that way, they stood in pink squares - and it is a DIB section when
 * one is asked for.  d: header and colours; bits: the pixels, or NULL behind
 * the colours. */
static HBITMAP size1_41(HBITMAP r, int w, int h, int cx, int cy, const BITMAPINFO *bi, UINT fl)
{
    HDC s, t, dc; HBITMAP q; HGDIOBJ a, b; void *pv = NULL; BITMAPINFO *n;
    if (!cx) cx = w;
    if (!cy) cy = h;
    if (!r || (cx == w && cy == h) || cx < 0 || cy < 0) return r;
    dc = GetDC(NULL); s = CreateCompatibleDC(dc); t = CreateCompatibleDC(dc);
    if (fl & 1) q = CreateBitmap(cx, cy, 1, 1, NULL);
    else if ((fl & 0x2000) && (n = (BITMAPINFO *)HeapAlloc(GetProcessHeap(), 0, 40 + 1024)) != NULL) {
        memcpy(n, bi, 40 + 1024); n->bmiHeader.biWidth = cx; n->bmiHeader.biHeight = cy; n->bmiHeader.biSizeImage = 0; n->bmiHeader.biCompression = BI_RGB;
        q = rex_CreateDIBSection(NULL, n, DIB_RGB_COLORS, &pv, NULL, 0); HeapFree(GetProcessHeap(), 0, n);
    } else q = CreateCompatibleBitmap(dc, cx, cy);
    if (q && s && t) {
        a = SelectObject(s, r); b = SelectObject(t, q);
        SetStretchBltMode(t, COLORONCOLOR); StretchBlt(t, 0, 0, cx, cy, s, 0, 0, w, h, SRCCOPY);
        SelectObject(s, a); SelectObject(t, b); DeleteObject(r); r = q;
    }
    if (s) DeleteDC(s);
    if (t) DeleteDC(t);
    ReleaseDC(NULL, dc);
    return r;
}
void rexsh_loading_picture(int on);                      /* shimapi17.c */
/* BI_RLE4 / BI_RLE8 unpacked, bottom row first */
static BYTE *rle41(const BYTE *s, DWORD n, int w, int h, int bpp)
{
    DWORD st = ((DWORD)w * bpp + 31) / 32 * 4, i = 0; int x = 0, y = 0, c, v, k; BYTE *o = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, st * h);
    if (!o) return NULL;
    while (i + 2 <= n && y < h) {
        c = s[i]; v = s[i + 1]; i += 2;
        if (!c && v == 0) { x = 0; y++; continue; }
        if (!c && v == 1) break;
        if (!c && v == 2) { if (i + 2 > n) break; x += s[i]; y += s[i + 1]; i += 2; continue; }
        for (k = 0; k < (c ? c : v); k++, x++) {
            int b = c ? v : i + (DWORD)(bpp == 8 ? k : k / 2) < n ? s[i + (bpp == 8 ? k : k / 2)] : 0;
            if (x >= w) continue;
            if (bpp == 8) o[st * y + x] = (BYTE)b;
            else { b = k & 1 ? b & 15 : b >> 4; o[st * y + x / 2] |= (BYTE)(x & 1 ? b : b << 4); }
        }
        if (!c) i += bpp == 8 ? (v + 1) & ~1 : ((v + 3) / 4) * 2;
    }
    return o;
}
static HBITMAP plain41(const BYTE *d, DWORD n, const BYTE *bits, int cx, int cy, UINT fl)
{
    struct { BITMAPINFOHEADER h; RGBQUAD c[256]; } x; BITMAPINFO *bi = (BITMAPINFO *)&x; DWORD hs, off, len; int w, h, ah, bpp, nc = 0, i; HDC dc; HBITMAP r = NULL; void *pv = NULL; BYTE *q = NULL;
    if (n < 12) return NULL;
    hs = *(const DWORD *)d; memset(&x, 0, sizeof x); x.h.biSize = 40; x.h.biPlanes = 1; x.h.biCompression = BI_RGB;
    if (hs == 12) {
        const BITMAPCOREHEADER *c = (const BITMAPCOREHEADER *)d;
        w = c->bcWidth; h = (short)c->bcHeight; bpp = c->bcBitCount; nc = bpp <= 8 ? 1 << bpp : 0; off = 12 + 3 * nc;
        if (off > n) return NULL;
        for (i = 0; i < nc; i++) { x.c[i].rgbBlue = d[12 + 3 * i]; x.c[i].rgbGreen = d[13 + 3 * i]; x.c[i].rgbRed = d[14 + 3 * i]; }
    } else {
        const BITMAPINFOHEADER *c = (const BITMAPINFOHEADER *)d; int k;
        if (hs < 40 || n < 40) return NULL;
        w = c->biWidth; h = c->biHeight; bpp = c->biBitCount; x.h.biCompression = c->biCompression; x.h.biSizeImage = c->biSizeImage;
        k = c->biClrUsed ? (int)c->biClrUsed : bpp <= 8 ? 1 << bpp : 0; nc = bpp <= 8 ? (k < (1 << bpp) ? k : 1 << bpp) : 0; off = hs + 4 * k;
        if (off > n || k < 0) return NULL;
        memcpy(x.c, d + hs, nc * 4);
        if (c->biCompression == BI_BITFIELDS) return NULL;
    }
    ah = h < 0 ? -h : h;
    if (w <= 0 || ah <= 0 || w > 32767 || ah > 32767 || (bpp != 1 && bpp != 4 && bpp != 8 && bpp != 24)) return NULL;
    if (!bits) bits = d + off;
    if (bits >= d + n) return NULL;
    if ((bpp == 4 || bpp == 8) && x.h.biCompression == (bpp == 4 ? BI_RLE4 : BI_RLE8) && h > 0) {      /* (the pictures of Microsoft's common controls) */
        q = rle41(bits, n - (DWORD)(bits - d), w, h, bpp);
        if (!q) return NULL;
        d = bits = (const BYTE *)q; n = (((DWORD)w * bpp + 31) / 32 * 4) * (DWORD)h; x.h.biCompression = BI_RGB; x.h.biSizeImage = 0;
    }
    x.h.biWidth = w; x.h.biHeight = h; x.h.biBitCount = (WORD)bpp; x.h.biClrUsed = nc;
    if (bpp <= 8) {
        COLORREF to; int k = x.h.biCompression == BI_RGB ? bits[0] >> (8 - bpp) : nc;
        if ((fl & 0x20 /* LR_LOADTRANSPARENT */) && k < nc) { to = GetSysColor(fl & 0x1000 ? COLOR_BTNFACE : COLOR_WINDOW); x.c[k].rgbRed = GetRValue(to); x.c[k].rgbGreen = GetGValue(to); x.c[k].rgbBlue = GetBValue(to); }
        if (fl & 0x1000 /* LR_LOADMAP3DCOLORS */) for (i = 0; i < nc; i++) {
            BYTE g = x.c[i].rgbRed; int c = g == 128 ? COLOR_BTNSHADOW : g == 192 ? COLOR_BTNFACE : g == 223 ? COLOR_BTNFACE /* (COLOR_3DLIGHT: NT 3.x has none) */ : -1;
            if (c < 0 || x.c[i].rgbGreen != g || x.c[i].rgbBlue != g) continue;
            to = GetSysColor(c); x.c[i].rgbRed = GetRValue(to); x.c[i].rgbGreen = GetGValue(to); x.c[i].rgbBlue = GetBValue(to);
        }
    }
    len = (((DWORD)w * bpp + 31) / 32 * 4) * (DWORD)ah;
    dc = GetDC(NULL);
    if (fl & 0x2000) {
        DWORD comp = x.h.biCompression, sz = x.h.biSizeImage;
        x.h.biCompression = BI_RGB; x.h.biSizeImage = 0;
        r = rex_CreateDIBSection(NULL, bi, DIB_RGB_COLORS, &pv, NULL, 0);
        x.h.biCompression = comp; x.h.biSizeImage = sz;
        if (r && pv && comp == BI_RGB) memcpy(pv, bits, len < n - (DWORD)(bits - d) ? len : n - (DWORD)(bits - d));
        else if (r) SetDIBits(dc, r, 0, ah, bits, bi, DIB_RGB_COLORS);
    } else if (fl & 1 /* LR_MONOCHROME */) { r = CreateBitmap(w, ah, 1, 1, NULL); if (r) SetDIBits(dc, r, 0, ah, bits, bi, DIB_RGB_COLORS); }
    if (!r) { rexsh_loading_picture(1); r = rex_CreateDIBitmap(dc, &x.h, CBM_INIT, bits, bi, DIB_RGB_COLORS); rexsh_loading_picture(0); }
    ReleaseDC(NULL, dc);
    if (q) HeapFree(GetProcessHeap(), 0, q);
    return size1_41(r, w, ah, cx, cy, bi, fl);
}

HBITMAP rexsh_dib_bitmap(const BYTE *d, DWORD n, UINT fl) { return plain41(d, n, NULL, 0, 0, fl); }
HBITMAP rexsh_orig_picture(HINSTANCE hi, UINT id, UINT fl);              /* shimapi443.c */
/* a resource icon group: GRPICONDIR entries of 14 bytes, the image by id */
static HANDLE icores41(HINSTANCE hi, LPCSTR name, UINT type, int cx, int cy)
{
    HRSRC rs = find41(hi, name, type == IMAGE_ICON ? 14 : 12);                                /* RT_GROUP_ICON / RT_GROUP_CURSOR */
    HGLOBAL g; const BYTE *d; RX_ICE e[64]; int cnt, i, k; DWORD n;
    if (!rs) return NULL;
    g = LoadResource(hi, rs); d = g ? (const BYTE *)LockResource(g) : NULL; n = SizeofResource(hi, rs);
    if (!d || n < 6) return NULL;
    cnt = d[4] | (d[5] << 8);
    if (cnt > 64) cnt = 64;
    if (6 + 14 * cnt > (int)n) { SetLastError(ERROR_INVALID_DATA); return NULL; }
    for (i = 0; i < cnt; i++) {
        const BYTE *p = d + 6 + 14 * i;
        e[i].w = p[0] ? p[0] : 256; e[i].h = p[1] ? p[1] : 256;
        if (type == IMAGE_CURSOR) { e[i].w = p[0] | (p[1] << 8); e[i].h = (p[2] | (p[3] << 8)) / 2; }
        e[i].bpp = p[6] | (p[7] << 8);
        e[i].id = (WORD)(p[12] | (p[13] << 8));
        e[i].png = 0;
    }
    for (;;) {
        HRSRC ri; HGLOBAL gi; const BYTE *b; DWORD sz; WORD hx = 0, hy = 0;
        k = pick41(e, cnt, own41(cx, type, 0), own41(cy, type, 1));
        if (k < 0) { SetLastError(ERROR_INVALID_DATA); return NULL; }
        ri = find41(hi, (LPCSTR)(ULONG_PTR)e[k].id, type == IMAGE_ICON ? 3 : 1);
        gi = ri ? LoadResource(hi, ri) : NULL; b = gi ? (const BYTE *)LockResource(gi) : NULL; sz = ri ? SizeofResource(hi, ri) : 0;
        if (!b) return NULL;
        if (type == IMAGE_CURSOR) { hx = (WORD)(b[0] | (b[1] << 8)); hy = (WORD)(b[2] | (b[3] << 8)); b += 4; sz -= 4; }
        if (sz >= 8 && !memcmp(b, "\x89PNG", 4) && !e[k].png) { e[k].png = 1; continue; }   /* a PNG: another of its size first */
        {
            HANDLE r = (HANDLE)buildany41(b, sz, type == IMAGE_ICON, hx, hy, cx > 0 ? cx : e[k].w, cy > 0 ? cy : e[k].h);
            if (r) return r;
            e[k].png = 2;                                  /* unreadable: the next best */
        }
    }
}

/* Icons programs take out of a later Windows' system DLLs by number: the
 * "show more" / "show less" arrows of COMDLG32 (Windows 8: 577, 578; 579 and
 * 580 for the dark mode) and SHELL32 (16749 up, 16750 down).  Where the
 * system's DLL has no such icon REXSHIM's own (res/rexshim.rc) is given
 * (measured on NT 3.1: Rufus's expanders had no arrows). */
static const struct { const char *dll; WORD id, own; } SYSICO41[] = {
    { "COMDLG32.DLL", 577, 6 }, { "COMDLG32.DLL", 578, 7 }, { "COMDLG32.DLL", 579, 6 }, { "COMDLG32.DLL", 580, 7 },
    { "SHELL32.DLL", 16749, 7 }, { "SHELL32.DLL", 16750, 6 }
};
static HANDLE sysico41(HINSTANCE hi, LPCSTR nm, int cx, int cy)
{
    char f[MAX_PATH]; const char *b; int i, n;
    if (((ULONG_PTR)nm >> 16) || !hi) return NULL;
    for (i = 0; i < (int)(sizeof SYSICO41 / sizeof SYSICO41[0]) && SYSICO41[i].id != (WORD)(ULONG_PTR)nm; i++) ;
    if (i == (int)(sizeof SYSICO41 / sizeof SYSICO41[0])) return NULL;
    n = (int)GetModuleFileNameA(hi, f, MAX_PATH);
    if (n <= 0 || n >= MAX_PATH) return NULL;
    for (b = f + n; b > f && b[-1] != '\\'; b--) ;
    if (lstrcmpiA(b, SYSICO41[i].dll)) return NULL;
    return icores41(GetModuleHandleA("REXSHIM.DLL"), (LPCSTR)(ULONG_PTR)SYSICO41[i].own, IMAGE_ICON, cx, cy);
}
static HANDLE load41(HINSTANCE hi, LPCSTR nm, UINT type, int cx, int cy, UINT fl)
{
    size41(type, fl, &cx, &cy);
    if (fl & 0x10) {                                    /* LR_LOADFROMFILE */
        DWORD n = 0; BYTE *d; HANDLE r;
        if (!((ULONG_PTR)nm >> 16)) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }   /* OEM images: no file */
        d = readfile41(nm, &n);
        if (!d) return NULL;
        r = NULL;
        if (type == IMAGE_BITMAP) { DWORD off; if (n > 26 && d[0] == 'B' && d[1] == 'M') { memcpy(&off, d + 10, 4); if (off > 26 && off < n) r = (HANDLE)plain41(d + 14, n - 14, d + off, cx, cy, fl); } if (!r) r = bmpfile41(d, n, fl); }
        else r = icofile41(d, n, type, cx, cy);
        HeapFree(GetProcessHeap(), 0, d);
        return r;
    }
    if (type == IMAGE_BITMAP) {
        HANDLE r = hi ? bmpres41(hi, nm, fl) : NULL;
        if (!r && hi) {                                     /* what LoadBitmap does not know: flags, a size, a long header */
            HRSRC rs = find41(hi, nm, 2); HGLOBAL g = rs ? LoadResource(hi, rs) : NULL; const BYTE *p = g ? (const BYTE *)LockResource(g) : NULL;
            if (p && ((fl & 0x3021) || cx || cy || *(const DWORD *)p > sizeof(BITMAPINFOHEADER))) r = (HANDLE)plain41(p, SizeofResource(hi, rs), NULL, cx, cy, fl);
        }
        return r ? r : LoadBitmapA(hi, nm);
    }
    if (hi && (type == IMAGE_ICON || type == IMAGE_CURSOR)) {
        HANDLE r = icores41(hi, nm, type, cx, cy);
        if (r) return r;
        if (type == IMAGE_ICON && (r = sysico41(hi, nm, cx, cy)) != NULL) return r;
    }
    if (type == IMAGE_ICON) return LoadIconA(hi, nm);   /* the system's own (OIC_ / IDI_) */
    if (type == IMAGE_CURSOR) { HCURSOR WINAPI rex_LoadCursorA(HINSTANCE m, LPCSTR n); return rex_LoadCursorA(hi, nm); }          /* (shimapi341.c) */
    SetLastError(ERROR_INVALID_PARAMETER);
    return NULL;
}
/* Windows NT 3.x (3.51 has a LoadImage of its own): its USER32 takes the
 * first image of an icon whatever its depth and draws a 32-bit one as
 * nothing, and reads no .bmp / .ico file (LR_LOADFROMFILE): NSIS installers
 * (Notepad++'s) showed no welcome picture and no icons on NT 3.51.
 * REXSHIM's own loading is used there (rexsh_img_override). */
static int nt3x41(void)
{
    DWORD v = GetVersion();
    return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) < 4;
}
/* Windows NT 4.0 - XP read no PNG image of an icon (Vista): their
 * LoadImage / LoadIcon fail for an icon with PNG images only, and REXSHIM's
 * reading is tried then.  Windows 9x reads no 32-bit image either (measured
 * on Windows 95: Notepad++ 8.9.9.1, "LoadIcon() function return null"), nor
 * a bitmap resource with a V4 / V5 header (the common controls' standard
 * toolbar pictures: 7-Zip's parent folder button was empty). */
static int prevista41(void)
{
    DWORD v = GetVersion();
    return LOBYTE(LOWORD(v)) >= 4 && LOBYTE(LOWORD(v)) < 6;
}
/* Before Windows XP no system reads the alpha channel of an icon, but some
 * load it all the same: the picture without its transparency.  Measured on
 * Windows 95: the pin on Notepad++'s tab (16 x 16, 32 bits, no mask) was a
 * black square, while the cross beside it, a PNG image the system refuses,
 * was right.  1: the image that would be taken has one - REXSHIM loads it. */
int rexsh_fewscreen9(void); static HBITMAP few41(HINSTANCE hi, LPCSTR nm, int cx, int cy, UINT fl);
static int alpha41(HINSTANCE hi, LPCSTR nm, UINT type, int cx, int cy)
{
    DWORD v = GetVersion(); HRSRC rs; HGLOBAL g; const BYTE *d, *b; RX_ICE e[64]; int cnt, i, k; DWORD n, sz; const BITMAPINFOHEADER *bh;
    if (type != IMAGE_ICON || !hi || (!(v & 0x80000000UL) && (LOBYTE(LOWORD(v)) > 5 || (LOBYTE(LOWORD(v)) == 5 && HIBYTE(LOWORD(v)) > 0)))) return 0;
    rs = find41(hi, nm, 14); g = rs ? LoadResource(hi, rs) : NULL; d = g ? (const BYTE *)LockResource(g) : NULL; n = rs ? SizeofResource(hi, rs) : 0;
    if (!d || n < 6) return 0;
    cnt = d[4] | (d[5] << 8);
    if (cnt > 64) cnt = 64;
    if (6 + 14 * cnt > (int)n) return 0;
    for (i = 0; i < cnt; i++) {
        const BYTE *p = d + 6 + 14 * i;
        e[i].w = p[0] ? p[0] : 256; e[i].h = p[1] ? p[1] : 256; e[i].bpp = p[6] | (p[7] << 8); e[i].id = (WORD)(p[12] | (p[13] << 8)); e[i].png = 0;
    }
    size41(type, 0x40, &cx, &cy);
    k = pick41(e, cnt, cx, cy);
    if (k < 0) return 0;
    rs = find41(hi, (LPCSTR)(ULONG_PTR)e[k].id, 3); g = rs ? LoadResource(hi, rs) : NULL; b = g ? (const BYTE *)LockResource(g) : NULL; sz = rs ? SizeofResource(hi, rs) : 0;
    if (!b || sz < sizeof *bh) return 0;
    if (!memcmp(b, "\x89PNG", 4)) return 1;
    bh = (const BITMAPINFOHEADER *)b;
    if (bh->biBitCount >= 8 && (v & 0x80000000UL) && rexsh_fewscreen9()) return 1;        /* 9x at 16 colours: REXSHIM chooses them (shimapi333.c) */
    if (bh->biBitCount != 32 || bh->biWidth <= 0 || bh->biWidth > 256 || bh->biHeight <= 0 || bh->biHeight > 512 || bh->biSize < 40) return 0;
    i = (int)(bh->biWidth * (bh->biHeight / 2));
    return sz >= bh->biSize + (DWORD)i * 4 && rexsh_has_alpha((const DWORD *)(b + bh->biSize), i);
}
/* an icon of SHELL32 by its Windows 95 number (shimapi142.c) */
UINT rexsh_shell_icon(int idx);
/* LoadIcon / LoadImage(NULL, ..) on NT 3.x: USER32's own numbers 100 to 105 (Windows NT 4.0's Explorer: 105) and IDI_WINLOGO, which
 * came with Windows 95 / NT 4.0.  The Windows sign is the one of this very system: icon 8 of its PROGMAN.EXE */
HICON rexsh_extract_icon(LPCWSTR file, int idx, int cx, int cy);          /* shimapi146.c */
static HICON std41(HINSTANCE hi, LPCSTR *n, int cx, int cy)
{
    static const WORD id[6] = { 32512, 32515, 32514, 32513, 32516, 32517 }; WCHAR f[MAX_PATH]; UINT k = (UINT)(ULONG_PTR)*n, l;
    if (hi || ((ULONG_PTR)*n >> 16) || !nt3x41()) return NULL;
    if (k >= 100 && k <= 105) { k = id[k - 100]; *n = (LPCSTR)(ULONG_PTR)k; }
    if (k != 32517) return NULL;
    l = GetSystemDirectoryW(f, MAX_PATH - 16); if (!l || l > MAX_PATH - 16) return NULL;
    lstrcpyW(f + l, L"\\PROGMAN.EXE");
    return rexsh_extract_icon(f, 8, cx ? cx : GetSystemMetrics(SM_CXICON), cy ? cy : GetSystemMetrics(SM_CYICON));
}
static int shellico41(HINSTANCE *hi, LPCSTR *n)
{
    UINT id;
    if (!*hi || ((ULONG_PTR)*n >> 16) || !*n || *hi != (HINSTANCE)GetModuleHandleA("SHELL32.DLL")) return 0;
    id = rexsh_shell_icon(-(int)(ULONG_PTR)*n);
    if (!id) return 0;
    *hi = (HINSTANCE)GetModuleHandleA("REXSHIM.DLL"); *n = (LPCSTR)(ULONG_PTR)id;
    return 1;
}
/* LoadBitmap, where REXSHIM keeps the sections (rexh_dibsync): a large picture of 256
 * colours or more - an installer's, a program's first window - by way of
 * rex_CreateDIBitmap, which mixes its colours on a display of few */
int rexsh_dib_emul(void);                                /* shimapi17.c */
static HBITMAP large41(HINSTANCE hi, LPCSTR nm)
{
    HRSRC rs = FindResourceA(hi, nm, (LPCSTR)(ULONG_PTR)2); HGLOBAL g = rs ? LoadResource(hi, rs) : NULL; const BITMAPINFOHEADER *h = g ? (const BITMAPINFOHEADER *)LockResource(g) : NULL;
    if (!rexsh_dib_emul() || !h || SizeofResource(hi, rs) < sizeof *h || h->biSize < sizeof *h || h->biBitCount < 8 || h->biCompression != BI_RGB || h->biWidth < 48 || (h->biHeight < 48 && h->biHeight > -48)) return NULL;
    return plain41((const BYTE *)h, SizeofResource(hi, rs), NULL, 0, 0, 0);
}
/* Windows NT 4.0 answers NULL, without an error, for a bitmap resource with a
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
/* Windows 9x at 16 colours: a bitmap of 256 colours or more (NT 3.5 - 4.0: of 24 bits or more) gets REXSHIM's choice of them (shimapi333.c) */
static HBITMAP few41(HINSTANCE hi, LPCSTR nm, int cx, int cy, UINT fl)
{
    HRSRC rs; HGLOBAL g; const BITMAPINFOHEADER *h; HBITMAP b; DWORD e;
    if (!hi || (fl & 0x2010) /* a section, from a file */ || !rexsh_fewscreen9()) return NULL;
    e = GetLastError(); rs = find41(hi, nm, 2); g = rs ? LoadResource(hi, rs) : NULL; h = g ? (const BITMAPINFOHEADER *)LockResource(g) : NULL;
    b = h && SizeofResource(hi, rs) > sizeof *h && h->biSize >= sizeof *h && h->biBitCount >= (GetVersion() & 0x80000000UL ? 8 : 24) && h->biCompression == BI_RGB ? (HBITMAP)load41(hi, nm, IMAGE_BITMAP, cx, cy, fl) : NULL;
    SetLastError(e);
    return b;
}
REXAPI HBITMAP WINAPI rex_LoadBitmapA(HINSTANCE hi, LPCSTR nm)
{
    HBITMAP b = hi ? large41(hi, nm) : NULL;
    if (!b) b = few41(hi, nm, 0, 0, 0);
    return b ? b : loadbm41(hi, nm, LoadBitmapA(hi, nm));
}
REXAPI HBITMAP WINAPI rex_LoadBitmapW(HINSTANCE hi, LPCWSTR nm)
{
    typedef HBITMAP (WINAPI *P)(HINSTANCE, LPCWSTR); P f; char a[256]; HBITMAP b = NULL;
    if (hi && !((ULONG_PTR)nm >> 16)) b = large41(hi, (LPCSTR)nm);
    else if (hi && WideCharToMultiByte(CP_ACP, 0, nm, -1, a, sizeof a, NULL, NULL)) b = large41(hi, a);
    if (!b && hi) b = few41(hi, (ULONG_PTR)nm >> 16 ? a : (LPCSTR)nm, 0, 0, 0);
    if (b) return b;
    f = (P)host41("USER32.DLL", "LoadBitmapW");
    if (f) { b = f(hi, nm); return b || ((ULONG_PTR)nm >> 16) ? b : loadbm41(hi, (LPCSTR)nm, b); }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return NULL;
}
REXAPI HANDLE WINAPI rex_LoadImageA(HINSTANCE hi, LPCSTR n, UINT t, int cx, int cy, UINT fl)
{
    typedef HANDLE (WINAPI *P)(HINSTANCE, LPCSTR, UINT, int, int, UINT);
    P f = (P)host41("USER32.DLL", "LoadImageA");
    if (t == IMAGE_BITMAP && hi && !((ULONG_PTR)n >> 16) && !(fl & 0x10)) { HANDLE o = (HANDLE)rexsh_orig_picture(hi, (UINT)(ULONG_PTR)n, fl); if (o) return o; }
    if (f && !nt3x41()) {
        HANDLE r = !(fl & 0x10) && alpha41(hi, n, t, cx, cy) ? load41(hi, n, t, cx, cy, fl) : t == IMAGE_BITMAP ? (HANDLE)few41(hi, n, cx, cy, fl) : NULL;
        if (r) return r;
        r = f(hi, n, t, cx, cy, fl);
        if (!r && prevista41() && (hi || (fl & 0x10))) { DWORD e = GetLastError(); r = load41(hi, n, t, cx, cy, fl); if (!r) SetLastError(e); }
        if (!r && t == IMAGE_ICON && !(fl & 0x10)) r = sysico41(hi, n, cx, cy);
        return r;
    }
    if (t == IMAGE_ICON && !(fl & 0x10)) { HICON g; shellico41(&hi, &n); if ((g = std41(hi, &n, cx, cy)) != NULL) return g; }
    {
        HANDLE r = load41(hi, n, t, cx, cy, fl);
        if (!r && f && !(fl & 0x10)) r = f(hi, n, t, cx, cy, fl);   /* OEM images, anything REXSHIM does not read */
        return r;
    }
}
REXAPI HANDLE WINAPI rex_LoadImageW(HINSTANCE hi, LPCWSTR n, UINT t, int cx, int cy, UINT fl)
{
    typedef HANDLE (WINAPI *P)(HINSTANCE, LPCWSTR, UINT, int, int, UINT);
    P f = (GetVersion() & 0x80000000UL) ? (P)rexsh_gpa(GetModuleHandleA("USER32.DLL"), "LoadImageW") : (P)host41("USER32.DLL", "LoadImageW");      /* (9x: REXUNI's) */
    char a[MAX_PATH * 2];
    if (t == IMAGE_BITMAP && hi && !((ULONG_PTR)n >> 16) && !(fl & 0x10)) { HANDLE o = (HANDLE)rexsh_orig_picture(hi, (UINT)(ULONG_PTR)n, fl); if (o) return o; }
    if (f && !nt3x41() && !((ULONG_PTR)n >> 16) && !(fl & 0x10) && alpha41(hi, (LPCSTR)n, t, cx, cy)) {
        HANDLE r = load41(hi, (LPCSTR)n, t, cx, cy, fl);
        if (r) return r;
    }
    if (t == IMAGE_BITMAP && !((ULONG_PTR)n >> 16)) { HANDLE r = (HANDLE)few41(hi, (LPCSTR)n, cx, cy, fl); if (r) return r; }
    if (f && !nt3x41()) {
        HANDLE r = f(hi, n, t, cx, cy, fl);
        if (r || !prevista41() || (!hi && !(fl & 0x10))) return r;
    }
    if ((ULONG_PTR)n >> 16) {
        if (!WideCharToMultiByte(CP_ACP, 0, n, -1, a, sizeof a, NULL, NULL)) a[0] = 0;
        return rex_LoadImageA(hi, a, t, cx, cy, fl);
    }
    return rex_LoadImageA(hi, (LPCSTR)n, t, cx, cy, fl);
}
/* GRPICONDIR in memory (from LoadResource): the id of the best entry */
REXAPI int WINAPI rex_LookupIconIdFromDirectoryEx(PBYTE dir, BOOL icon, int cx, int cy, UINT fl)
{
    typedef int (WINAPI *P)(PBYTE, BOOL, int, int, UINT);
    P f = (P)host41("USER32.DLL", "LookupIconIdFromDirectoryEx");
    RX_ICE e[64]; int cnt, i, k;
    if (f) return f(dir, icon, cx, cy, fl);
    if (!dir) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    size41(icon ? IMAGE_ICON : IMAGE_CURSOR, fl | 0x40, &cx, &cy);
    cnt = dir[4] | (dir[5] << 8);
    if (cnt <= 0) return 0;
    if (cnt > 64) cnt = 64;
    for (i = 0; i < cnt; i++) {
        const BYTE *p = dir + 6 + 14 * i;
        e[i].w = p[0] ? p[0] : 256; e[i].h = p[1] ? p[1] : 256;
        if (!icon) { e[i].w = p[0] | (p[1] << 8); e[i].h = (p[2] | (p[3] << 8)) / 2; }
        e[i].bpp = p[6] | (p[7] << 8); e[i].id = (WORD)(p[12] | (p[13] << 8)); e[i].png = 0;
    }
    k = pick41(e, cnt, cx, cy);
    return k < 0 ? 0 : e[k].id;
}

/* LoadIcon on NT 3.x: the image of the icon resource that suits the display
 * (shimapi41.c's choice), not the first one - a program's own 32-bit icon
 * images otherwise draw as nothing.  The system's icons (hInstance NULL)
 * stay the system's. */
REXAPI HICON WINAPI rex_LoadIconA(HINSTANCE hi, LPCSTR n)
{
    HICON r;
    shellico41(&hi, &n); if ((r = std41(hi, &n, 0, 0)) != NULL) return r;
    if (hi && nt3x41()) { HANDLE r3 = icores41(hi, n, IMAGE_ICON, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON)); if (r3) return (HICON)r3; }
    r = hi && !nt3x41() && alpha41(hi, n, IMAGE_ICON, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON)) ? (HICON)icores41(hi, n, IMAGE_ICON, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON)) : NULL;
    if (!r) r = LoadIconA(hi, n);
    if (!r && hi && prevista41()) r = (HICON)icores41(hi, n, IMAGE_ICON, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON));
    return r;
}
REXAPI HICON WINAPI rex_LoadIconW(HINSTANCE hi, LPCWSTR n)
{
    shellico41(&hi, (LPCSTR *)&n);
    if (hi && nt3x41()) {
        char a[MAX_PATH]; HANDLE r;
        if ((ULONG_PTR)n >> 16) { if (!WideCharToMultiByte(CP_ACP, 0, n, -1, a, sizeof a, NULL, NULL)) a[0] = 0; r = icores41(hi, a, IMAGE_ICON, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON)); }
        else r = icores41(hi, (LPCSTR)n, IMAGE_ICON, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON));
        if (r) return (HICON)r;
    }
    {
        HICON r = hi && !nt3x41() && !((ULONG_PTR)n >> 16) && alpha41(hi, (LPCSTR)n, IMAGE_ICON, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON)) ? (HICON)icores41(hi, (LPCSTR)n, IMAGE_ICON, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON)) : NULL;
        if (!r) r = LoadIconW(hi, n);
        if (!r && hi && prevista41()) {
            char a[MAX_PATH];
            if ((ULONG_PTR)n >> 16) { if (!WideCharToMultiByte(CP_ACP, 0, n, -1, a, sizeof a, NULL, NULL)) a[0] = 0; r = (HICON)icores41(hi, a, IMAGE_ICON, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON)); }
            else r = (HICON)icores41(hi, (LPCSTR)n, IMAGE_ICON, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON));
        }
        return r;
    }
}

int rexsh_img_override(const char *name)
{
    return (nt3x41() || prevista41()) && (!rexl_ncmp(name, "LoadImageA") || !rexl_ncmp(name, "LoadImageW") ||
                        !rexl_ncmp(name, "LoadIconA") || !rexl_ncmp(name, "LoadIconW") || !rexl_ncmp(name, "CreateIconFromResourceEx") || !rexl_ncmp(name, "CreateIconFromResource") ||
                        /* shimapi146.c, as rexh_img */
                        !rexl_ncmp(name, "GetIconInfo") || !rexl_ncmp(name, "DestroyIcon") || !rexl_ncmp(name, "CopyIcon") || !rexl_ncmp(name, "CreateIconIndirect") ||
                        !rexl_ncmp(name, "DrawIcon") || !rexl_ncmp(name, "DrawIconEx") || !rexl_ncmp(name, "CopyImage") ||
                        (LOBYTE(LOWORD(GetVersion())) == 4 && !(GetVersion() & 0x80000000UL) && (!rexl_ncmp(name, "LoadBitmapA") || !rexl_ncmp(name, "LoadBitmapW"))) ||
                        (nt3x41() && (!rexl_ncmp(name, "ExtractIconA") || !rexl_ncmp(name, "ExtractIconW"))));
}

/* CreateIconFromResourceEx of a PNG image (shimapi19.c) */
/* ... and of any other image where the system would give it its one size (NT 3.1) */
HICON rexsh_png_icon(const BYTE *b, DWORD n, BOOL icon, int cx, int cy)
{
    return buildany41(b, n, icon, 0, 0, cx, cy);
}
