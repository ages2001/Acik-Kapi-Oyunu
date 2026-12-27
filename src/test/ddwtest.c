/*
 * ddwtest.c - DDWTEST.EXE: DirectDraw from any DLL, call by call
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   DDWTEST OUTDIR [DLL [part...]]     DLL: REXDX.DLL (default) or DDRAW.DLL
 *
 * OUTDIR\DDW.TXT gets a line for every call whose answer matters, and
 * OUTDIR\DWnn.BMP the surface a group of blits has drawn; run it with two
 * libraries and compare (diff, tools/dxcmp.py).  Parts: 1 the object, 2
 * surfaces and error codes, 3 blits in 8, 16, 24 and 32 bits, 4 flipping, 5 a
 * window, 6 full screen modes (needs a system that can play them), 7 speed
 * (OUTDIR\DDWSPEED.TXT).  Without parts: 1 to 5.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#define DIRECTDRAW_VERSION 0x0700
#include <ddraw.h>

static FILE *f; static HWND g_w; static const char *g_dir; static int g_bmp;
static HRESULT (WINAPI *pCreate)(GUID *, IDirectDraw **, IUnknown *);
static HRESULT (WINAPI *pCreateEx)(GUID *, void **, const GUID *, IUnknown *);
static HRESULT (WINAPI *pEnum)(BOOL (WINAPI *)(GUID *, LPSTR, LPSTR, void *), void *);
static const GUID i_dd2 = { 0xB3A6F3E0, 0x2B43, 0x11CF, { 0xA2, 0xDE, 0, 0xAA, 0, 0xB9, 0x33, 0x56 } }, i_dd4 = { 0x9C59509A, 0x39BD, 0x11D1, { 0x8C, 0x4A, 0, 0xC0, 0x4F, 0xD9, 0x30, 0xC5 } },
    i_dd7 = { 0x15E65EC0, 0x3B9C, 0x11D2, { 0xB9, 0x2F, 0, 0x60, 0x97, 0x97, 0xEA, 0x5B } }, i_s3 = { 0xDA044E00, 0x69B2, 0x11D0, { 0xA1, 0xD5, 0, 0xAA, 0, 0xB8, 0xDF, 0xBB } },
    i_s7 = { 0x06675A80, 0x3B9B, 0x11D2, { 0xB9, 0x2F, 0, 0x60, 0x97, 0x97, 0xEA, 0x5B } }, i_gamma = { 0x69C11C3E, 0xB46B, 0x11D1, { 0xAD, 0x7A, 0, 0xC0, 0x4F, 0xC2, 0x9B, 0x4E } }, i_none = { 1, 2, 3, { 4, 5, 6, 7, 8, 9, 10, 11 } };
#define SAY(what, h) say(what, (unsigned long)(h))
static void say(const char *what, unsigned long h) { fprintf(f, "%-58s %08lX\n", what, h); fflush(f); }
static void pump(void) { MSG m; while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&m); }
static LRESULT CALLBACK wproc(HWND w, UINT m, WPARAM a, LPARAM b) { return DefWindowProcA(w, m, a, b); }

/* ---- helpers ---------------------------------------------------------------- */
static void pf(DDPIXELFORMAT *p, int bits)
{
    memset(p, 0, sizeof *p); p->dwSize = sizeof *p; p->dwRGBBitCount = bits; p->dwFlags = DDPF_RGB;
    if (bits == 8) p->dwFlags |= DDPF_PALETTEINDEXED8;
    else if (bits == 16) { p->dwRBitMask = 0xF800; p->dwGBitMask = 0x7E0; p->dwBBitMask = 0x1F; }
    else { p->dwRBitMask = 0xFF0000; p->dwGBitMask = 0xFF00; p->dwBBitMask = 0xFF; }
}
static IDirectDrawSurface7 *offs(IDirectDraw7 *d, int w, int h, int bits, DWORD caps)
{
    DDSURFACEDESC2 s; IDirectDrawSurface7 *o = NULL; HRESULT r;
    memset(&s, 0, sizeof s); s.dwSize = sizeof s; s.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | (bits ? DDSD_PIXELFORMAT : 0); s.dwWidth = w; s.dwHeight = h; s.ddsCaps.dwCaps = caps; if (bits) pf(&s.ddpfPixelFormat, bits);
    r = d->lpVtbl->CreateSurface(d, &s, &o, NULL); if (r) say("CreateSurface(offscreen)", r);
    return o;
}
static DWORD color(int bits, int r, int g, int b) { return bits == 8 ? (DWORD)((r >> 5) | ((g >> 5) << 3) | ((b >> 6) << 6)) : bits == 16 ? (DWORD)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)) : ((DWORD)r << 16) | ((DWORD)g << 8) | b; }
static void put(BYTE *p, int bits, DWORD v) { if (bits == 8) *p = (BYTE)v; else if (bits == 16) *(WORD *)p = (WORD)v; else if (bits == 24) { p[0] = (BYTE)v; p[1] = (BYTE)(v >> 8); p[2] = (BYTE)(v >> 16); } else *(DWORD *)p = v; }
/* a picture without symmetry: a ramp, a diagonal, blocks, and holes in the colour 0 */
static void paint(IDirectDrawSurface7 *s, int bits, int kind)
{
    DDSURFACEDESC2 d; int x, y; HRESULT h;
    memset(&d, 0, sizeof d); d.dwSize = sizeof d; h = s->lpVtbl->Lock(s, NULL, &d, DDLOCK_WAIT, NULL); if (h) { say("Lock(paint)", h); return; }
    for (y = 0; y < (int)d.dwHeight; y++) for (x = 0; x < (int)d.dwWidth; x++) {
        DWORD v = kind == 0 ? color(bits, x * 255 / d.dwWidth, y * 255 / d.dwHeight, (x + y) & 255) : ((x / 5 + y / 7) & 1) ? color(bits, 255 - x * 200 / d.dwWidth, 60 + y * 190 / d.dwHeight, (x * 3) & 255) : 0;
        if (kind == 1 && x < 6 && y < 9) v = color(bits, 255, 255, 255);
        put((BYTE *)d.lpSurface + y * d.lPitch + x * bits / 8, bits, v);
    }
    s->lpVtbl->Unlock(s, NULL);
}
static void bmp(const char *name, const BYTE *p, int pitch, int w, int h, int bits)       /* any depth as 24 bits */
{
    char b[300]; FILE *o; BITMAPFILEHEADER bf; BITMAPINFOHEADER bi; int x, y, row = (w * 3 + 3) & ~3; BYTE *r = (BYTE *)calloc(1, row);
    sprintf(b, "%s\\%s", g_dir, name); o = fopen(b, "wb"); if (!o) return;
    memset(&bf, 0, sizeof bf); bf.bfType = 0x4D42; bf.bfOffBits = sizeof bf + sizeof bi; bf.bfSize = bf.bfOffBits + row * h; fwrite(&bf, 1, sizeof bf, o);
    memset(&bi, 0, sizeof bi); bi.biSize = sizeof bi; bi.biWidth = w; bi.biHeight = h; bi.biPlanes = 1; bi.biBitCount = 24; fwrite(&bi, 1, sizeof bi, o);
    for (y = h - 1; y >= 0; y--) {
        const BYTE *q = p + y * pitch;
        for (x = 0; x < w; x++) {
            DWORD v; int R, G, B;
            if (bits == 8) { v = q[x]; R = (v & 7) * 255 / 7; G = ((v >> 3) & 7) * 255 / 7; B = (v >> 6) * 85; }
            else if (bits == 16) { v = ((const WORD *)q)[x]; R = (v >> 11) * 255 / 31; G = ((v >> 5) & 63) * 255 / 63; B = (v & 31) * 255 / 31; }
            else { const BYTE *z = q + x * bits / 8; B = z[0]; G = z[1]; R = z[2]; }
            r[x * 3] = (BYTE)B; r[x * 3 + 1] = (BYTE)G; r[x * 3 + 2] = (BYTE)R;
        }
        fwrite(r, 1, row, o);
    }
    fclose(o); free(r);
}
static void save(IDirectDrawSurface7 *s, int bits)
{
    DDSURFACEDESC2 d; char n[20]; HRESULT h;
    memset(&d, 0, sizeof d); d.dwSize = sizeof d; h = s->lpVtbl->Lock(s, NULL, &d, DDLOCK_WAIT | DDLOCK_READONLY, NULL); if (h) { say("Lock(save)", h); return; }
    sprintf(n, "DW%02d.BMP", g_bmp++); bmp(n, (BYTE *)d.lpSurface, d.lPitch, d.dwWidth, d.dwHeight, bits); s->lpVtbl->Unlock(s, NULL);
}
static HRESULT fill(IDirectDrawSurface7 *s, RECT *r, DWORD v) { DDBLTFX fx; memset(&fx, 0, sizeof fx); fx.dwSize = sizeof fx; fx.dwFillColor = v; return s->lpVtbl->Blt(s, r, NULL, NULL, DDBLT_COLORFILL | DDBLT_WAIT, &fx); }
static RECT *rc(int l, int t, int r, int b) { static RECT q[8]; static int k; RECT *p = &q[k++ & 7]; SetRect(p, l, t, r, b); return p; }
static DWORD at(IDirectDrawSurface7 *s, int x, int y)
{
    DDSURFACEDESC2 d; DWORD v; memset(&d, 0, sizeof d); d.dwSize = sizeof d;
    if (s->lpVtbl->Lock(s, NULL, &d, DDLOCK_WAIT | DDLOCK_READONLY, NULL)) return 0xDEAD;
    v = d.ddpfPixelFormat.dwRGBBitCount == 8 ? ((BYTE *)d.lpSurface)[y * d.lPitch + x] : d.ddpfPixelFormat.dwRGBBitCount == 16 ? ((WORD *)((BYTE *)d.lpSurface + y * d.lPitch))[x] : ((DWORD *)((BYTE *)d.lpSurface + y * d.lPitch))[x] & 0xFFFFFF;
    s->lpVtbl->Unlock(s, NULL); return v;
}

/* ---- 1: the object ------------------------------------------------------------- */
static BOOL WINAPI dev(GUID *g, LPSTR a, LPSTR b, void *c) { fprintf(f, "device: %s, \"%s\", \"%s\"\n", g ? "GUID" : "NULL", c ? "" : a, c ? "" : b); return TRUE; }
static int n640[4], nmode;
static HRESULT WINAPI mode7(DDSURFACEDESC2 *d, void *c) { (void)c; nmode++; if (d->dwWidth == 640 && d->dwHeight == 480) { DWORD b = d->ddpfPixelFormat.dwRGBBitCount; if (b == 8) n640[0]++; if (b == 16) n640[1]++; if (b == 32) n640[3]++; } return DDENUMRET_OK; }
static HRESULT WINAPI mode1(DDSURFACEDESC *d, void *c) { (void)c; if (d->dwSize == sizeof *d) nmode++; return DDENUMRET_OK; }
static void part1(void)
{
    IDirectDraw *d1 = NULL; IDirectDraw2 *d2 = NULL; IDirectDraw4 *d4 = NULL; IDirectDraw7 *d7 = NULL; void *x; DDCAPS_DX7 a, b; HRESULT h; DDSURFACEDESC s; DDSURFACEDESC2 s2; DWORD t, u; BOOL v; DDSCAPS2 c2; IUnknown *k1 = NULL, *k2 = NULL; static const GUID unk = { 0, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
    SAY("DirectDrawEnumerate", pEnum(dev, (void *)1));
    SAY("DirectDrawCreate(NULL)", pCreate(NULL, &d1, NULL)); if (!d1) return;
    SAY("DirectDrawCreate, wrong GUID", pCreate((GUID *)&i_none, (IDirectDraw **)&x, NULL));
    SAY("DirectDrawCreateEx, IID_IDirectDraw4", pCreateEx(NULL, &x, &i_dd4, NULL));
    SAY("QueryInterface 2", d1->lpVtbl->QueryInterface(d1, &i_dd2, (void **)&d2)); SAY("QueryInterface 4", d1->lpVtbl->QueryInterface(d1, &i_dd4, (void **)&d4)); SAY("QueryInterface 7", d1->lpVtbl->QueryInterface(d1, &i_dd7, (void **)&d7));
    SAY("QueryInterface unknown", d1->lpVtbl->QueryInterface(d1, &i_none, &x)); SAY("... pointer", x);
    d1->lpVtbl->QueryInterface(d1, &unk, (void **)&k1); d7->lpVtbl->QueryInterface(d7, &unk, (void **)&k2); SAY("one IUnknown for all versions", k1 == k2); k1->lpVtbl->Release(k1); k2->lpVtbl->Release(k2);
    SAY("Initialize", d1->lpVtbl->Initialize(d1, NULL));
    memset(&s, 0, sizeof s); s.dwSize = sizeof s; s.dwFlags = DDSD_CAPS; s.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE;
    { IDirectDrawSurface *p = NULL; SAY("CreateSurface without a cooperative level", d1->lpVtbl->CreateSurface(d1, &s, &p, NULL)); if (p) p->lpVtbl->Release(p); }
    SAY("SetCooperativeLevel(NULL, 0)", d1->lpVtbl->SetCooperativeLevel(d1, NULL, 0));
    SAY("SetCooperativeLevel(EXCLUSIVE)", d1->lpVtbl->SetCooperativeLevel(d1, g_w, DDSCL_EXCLUSIVE));
    SAY("SetCooperativeLevel(NORMAL)", d1->lpVtbl->SetCooperativeLevel(d1, g_w, DDSCL_NORMAL));
    memset(&a, 0, sizeof a); memset(&b, 0, sizeof b); a.dwSize = sizeof(DDCAPS_DX5); b.dwSize = sizeof b; SAY("GetCaps", d7->lpVtbl->GetCaps(d7, (DDCAPS *)&a, (DDCAPS *)&b)); SAY("... size kept", a.dwSize); SAY("... BLT COLORFILL STRETCH COLORKEY", b.dwCaps & (DDCAPS_BLT | DDCAPS_BLTCOLORFILL | DDCAPS_BLTSTRETCH | DDCAPS_COLORKEY));
    a.dwSize = 7; SAY("GetCaps, wrong size", d7->lpVtbl->GetCaps(d7, (DDCAPS *)&a, NULL));
    s.dwSize = sizeof s; SAY("GetDisplayMode 1", d1->lpVtbl->GetDisplayMode(d1, &s)); SAY("... width is the screen's", s.dwWidth == (DWORD)GetSystemMetrics(SM_CXSCREEN)); memset(&s2, 0, sizeof s2); s2.dwSize = sizeof s2; SAY("GetDisplayMode 7", d7->lpVtbl->GetDisplayMode(d7, &s2)); SAY("... flags", s2.dwFlags & (DDSD_WIDTH | DDSD_HEIGHT | DDSD_PIXELFORMAT | DDSD_PITCH));
    SAY("... with the size of version 1's", (s2.dwSize = sizeof s, d7->lpVtbl->GetDisplayMode(d7, &s2)));
    h = d1->lpVtbl->EnumDisplayModes(d1, 0, NULL, NULL, mode1); SAY("EnumDisplayModes 1", h); SAY("... some", nmode > 0); nmode = 0; h = d7->lpVtbl->EnumDisplayModes(d7, 0, NULL, NULL, mode7); SAY("EnumDisplayModes 7", h); SAY("... some", nmode > 0);
    t = 1; SAY("GetFourCCCodes", d1->lpVtbl->GetFourCCCodes(d1, &t, NULL)); SAY("GetMonitorFrequency", d1->lpVtbl->GetMonitorFrequency(d1, &t)); SAY("GetVerticalBlankStatus", d1->lpVtbl->GetVerticalBlankStatus(d1, &v)); SAY("WaitForVerticalBlank(BEGIN)", d1->lpVtbl->WaitForVerticalBlank(d1, DDWAITVB_BLOCKBEGIN, NULL));
    memset(&c2, 0, sizeof c2); c2.dwCaps = DDSCAPS_VIDEOMEMORY; SAY("GetAvailableVidMem", d7->lpVtbl->GetAvailableVidMem(d7, &c2, &t, &u)); SAY("... free <= total, not 0", u <= t && u);
    SAY("TestCooperativeLevel", d7->lpVtbl->TestCooperativeLevel(d7)); SAY("RestoreDisplayMode", d1->lpVtbl->RestoreDisplayMode(d1)); SAY("Compact", d1->lpVtbl->Compact(d1));
    d2->lpVtbl->Release(d2); d4->lpVtbl->Release(d4); d7->lpVtbl->Release(d7); SAY("last Release", d1->lpVtbl->Release(d1));
}

/* ---- 2: surfaces and what they answer ----------------------------------------------- */
static void part2(IDirectDraw7 *d)
{
    DDSURFACEDESC2 s; IDirectDrawSurface7 *a, *b, *p = NULL, *q; IDirectDrawSurface *s1 = NULL; IDirectDraw *d1; void *x; DDSCAPS2 c; DDCOLORKEY k; HRESULT h; RECT r; HDC dc, dc2; IDirectDrawClipper *cl = NULL, *cl2; IDirectDrawPalette *pl = NULL, *pl2; PALETTEENTRY pe[256], pg[256]; DWORD n, v; DDPIXELFORMAT f1; int i; BYTE own[64 * 32]; DDBLTFX fx;
    static const GUID tag = { 5, 6, 7, { 8 } }; char priv[16];
    a = offs(d, 64, 32, 16, DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY); b = offs(d, 40, 40, 16, DDSCAPS_SYSTEMMEMORY); if (!a || !b) return;
    memset(&s, 0, sizeof s); s.dwSize = sizeof s; SAY("GetSurfaceDesc", a->lpVtbl->GetSurfaceDesc(a, &s)); SAY("... flags", s.dwFlags); SAY("... caps", s.ddsCaps.dwCaps); fprintf(f, "... %lux%lu, pitch >= 128: %d\n", s.dwWidth, s.dwHeight, s.lPitch >= 128);
    b->lpVtbl->GetCaps(b, &c); SAY("caps of a surface made without OFFSCREENPLAIN", c.dwCaps);
    s.dwSize = 10; SAY("GetSurfaceDesc, wrong size", a->lpVtbl->GetSurfaceDesc(a, &s)); f1.dwSize = sizeof f1; SAY("GetPixelFormat", a->lpVtbl->GetPixelFormat(a, &f1)); SAY("... flags", f1.dwFlags); SAY("... red", f1.dwRBitMask);
    SAY("surface: QueryInterface unknown", a->lpVtbl->QueryInterface(a, &i_none, &x)); SAY("gamma control of an off-screen surface", a->lpVtbl->QueryInterface(a, &i_gamma, &x));
    SAY("QueryInterface 3", h = a->lpVtbl->QueryInterface(a, &i_s3, &x)); if (!h) ((IUnknown *)x)->lpVtbl->Release((IUnknown *)x);
    memset(&s, 0, sizeof s); s.dwSize = sizeof s;
    SAY("Lock", a->lpVtbl->Lock(a, NULL, &s, 0, NULL)); SAY("... LPSURFACE", s.dwFlags & DDSD_LPSURFACE); SAY("Lock again", a->lpVtbl->Lock(a, NULL, &s, 0, NULL)); SAY("GetDC while locked", a->lpVtbl->GetDC(a, &dc)); SAY("Blt while locked", fill(a, NULL, 0)); SAY("Unlock", a->lpVtbl->Unlock(a, NULL)); SAY("Unlock again", a->lpVtbl->Unlock(a, NULL));
    SetRect(&r, 60, 0, 70, 10); SAY("Lock outside", a->lpVtbl->Lock(a, &r, &s, 0, NULL)); s.dwSize = 5; SAY("Lock, wrong size", a->lpVtbl->Lock(a, NULL, &s, 0, NULL)); s.dwSize = sizeof s;
    SetRect(&r, 10, 5, 20, 10); { BYTE *base; a->lpVtbl->Lock(a, NULL, &s, 0, NULL); base = (BYTE *)s.lpSurface; a->lpVtbl->Unlock(a, NULL); SAY("Lock of a rectangle", a->lpVtbl->Lock(a, &r, &s, 0, NULL)); SAY("... offset", (BYTE *)s.lpSurface - base - 5 * s.lPitch); a->lpVtbl->Unlock(a, NULL); }
    SAY("GetDC", a->lpVtbl->GetDC(a, &dc)); SAY("GetDC again", a->lpVtbl->GetDC(a, &dc2)); SAY("GetSurfaceFromDC", h = d->lpVtbl->GetSurfaceFromDC(d, dc, &q)); if (!h) { SAY("... the same", q == a); q->lpVtbl->Release(q); } SetPixel(dc, 3, 4, RGB(255, 0, 0)); SAY("ReleaseDC, wrong one", a->lpVtbl->ReleaseDC(a, (HDC)(ULONG_PTR)0x1234)); SAY("ReleaseDC", a->lpVtbl->ReleaseDC(a, dc)); SAY("the pixel GDI set", at(a, 3, 4));
    SAY("IsLost", a->lpVtbl->IsLost(a)); SAY("Restore", a->lpVtbl->Restore(a)); SAY("Flip", a->lpVtbl->Flip(a, NULL, 0)); SAY("GetBltStatus", a->lpVtbl->GetBltStatus(a, DDGBS_CANBLT)); SAY("GetFlipStatus", a->lpVtbl->GetFlipStatus(a, DDGFS_CANFLIP));
    memset(&c, 0, sizeof c); c.dwCaps = DDSCAPS_BACKBUFFER; SAY("GetAttachedSurface", a->lpVtbl->GetAttachedSurface(a, &c, &q)); SAY("GetPalette", a->lpVtbl->GetPalette(a, &pl)); SAY("GetClipper", a->lpVtbl->GetClipper(a, &cl)); SAY("SetClipper(NULL)", a->lpVtbl->SetClipper(a, NULL));
    SAY("GetColorKey", a->lpVtbl->GetColorKey(a, DDCKEY_SRCBLT, &k)); k.dwColorSpaceLowValue = 5; k.dwColorSpaceHighValue = 9; SAY("SetColorKey", a->lpVtbl->SetColorKey(a, DDCKEY_SRCBLT, &k)); k.dwColorSpaceHighValue = k.dwColorSpaceLowValue = 0; SAY("GetColorKey", a->lpVtbl->GetColorKey(a, DDCKEY_SRCBLT, &k)); SAY("... low", k.dwColorSpaceLowValue); SAY("... high", k.dwColorSpaceHighValue); SAY("SetColorKey(0)", a->lpVtbl->SetColorKey(a, 0, &k)); SAY("SetColorKey(NULL)", a->lpVtbl->SetColorKey(a, DDCKEY_SRCBLT, NULL)); SAY("GetColorKey", a->lpVtbl->GetColorKey(a, DDCKEY_SRCBLT, &k));
    SAY("BltFast, off the right edge", b->lpVtbl->BltFast(b, 10, 0, a, NULL, 0)); SAY("BltFast, source key not set", b->lpVtbl->BltFast(b, 0, 0, a, rc(0, 0, 8, 8), DDBLTFAST_SRCCOLORKEY)); SAY("BltFast", b->lpVtbl->BltFast(b, 0, 0, a, rc(0, 0, 8, 8), 0));
    SAY("Blt, off the edge", b->lpVtbl->Blt(b, rc(20, 20, 50, 50), a, NULL, 0, NULL)); SAY("Blt, empty rectangle", b->lpVtbl->Blt(b, rc(20, 20, 20, 30), a, NULL, 0, NULL)); SAY("Blt, source off the edge", b->lpVtbl->Blt(b, NULL, a, rc(0, 0, 65, 10), 0, NULL)); SAY("Blt, key not set", b->lpVtbl->Blt(b, NULL, a, NULL, DDBLT_KEYSRC, NULL)); SAY("Blt, COLORFILL without DDBLTFX", b->lpVtbl->Blt(b, NULL, NULL, NULL, DDBLT_COLORFILL, NULL));
    memset(&fx, 0, sizeof fx); fx.dwSize = sizeof fx; fx.dwROP = 0x00F00021; SAY("Blt, PATCOPY", b->lpVtbl->Blt(b, NULL, a, NULL, DDBLT_ROP, &fx)); SAY("Blt, no source", b->lpVtbl->Blt(b, NULL, NULL, NULL, 0, NULL));
    SAY("CreateClipper", d->lpVtbl->CreateClipper(d, 0, &cl, NULL)); n = 0; SAY("GetClipList, none", cl->lpVtbl->GetClipList(cl, NULL, NULL, &n)); SAY("SetHWnd", cl->lpVtbl->SetHWnd(cl, 0, g_w)); { HWND w2; cl->lpVtbl->GetHWnd(cl, &w2); SAY("... GetHWnd", w2 == g_w); }
    n = 0; SAY("GetClipList, size", cl->lpVtbl->GetClipList(cl, NULL, NULL, &n)); SAY("... one rectangle", n == sizeof(RGNDATAHEADER) + 16); SAY("SetClipList with a window", cl->lpVtbl->SetClipList(cl, (RGNDATA *)own, 0)); SAY("SetClipper", b->lpVtbl->SetClipper(b, cl)); SAY("BltFast with a clipper", b->lpVtbl->BltFast(b, 0, 0, a, rc(0, 0, 8, 8), 0)); SAY("GetClipper", b->lpVtbl->GetClipper(b, &cl2)); SAY("... the same", cl == cl2); cl2->lpVtbl->Release(cl2); b->lpVtbl->SetClipper(b, NULL); SAY("clipper: last Release", cl->lpVtbl->Release(cl));
    for (i = 0; i < 256; i++) { pe[i].peRed = (BYTE)i; pe[i].peGreen = (BYTE)(255 - i); pe[i].peBlue = 7; pe[i].peFlags = 0; }
    SAY("CreatePalette(0)", d->lpVtbl->CreatePalette(d, 0, pe, &pl, NULL)); SAY("CreatePalette(8BIT)", d->lpVtbl->CreatePalette(d, DDPCAPS_8BIT, pe, &pl, NULL)); SAY("SetPalette on 16 bits", a->lpVtbl->SetPalette(a, pl)); pl->lpVtbl->GetCaps(pl, &v); SAY("palette caps", v);
    q = offs(d, 32, 32, 8, DDSCAPS_SYSTEMMEMORY); SAY("SetPalette on 8 bits", q->lpVtbl->SetPalette(q, pl)); SAY("GetPalette", q->lpVtbl->GetPalette(q, &pl2)); SAY("... the same", pl == pl2); pl2->lpVtbl->Release(pl2);
    SAY("GetEntries", pl->lpVtbl->GetEntries(pl, 0, 0, 256, pg)); fprintf(f, "... [1] %d %d %d, [254] %d %d %d\n", pg[1].peRed, pg[1].peGreen, pg[1].peBlue, pg[254].peRed, pg[254].peGreen, pg[254].peBlue); SAY("GetEntries beyond the end", pl->lpVtbl->GetEntries(pl, 0, 250, 10, pg)); SAY("SetEntries", pl->lpVtbl->SetEntries(pl, 0, 10, 2, pe)); pl->lpVtbl->GetEntries(pl, 0, 10, 2, pg); fprintf(f, "... [11] %d %d\n", pg[1].peRed, pg[1].peGreen); SAY("palette: Release", pl->lpVtbl->Release(pl)); SAY("SetPalette(NULL)", q->lpVtbl->SetPalette(q, NULL)); SAY("GetPalette", q->lpVtbl->GetPalette(q, &pl2)); q->lpVtbl->Release(q);
    n = 16; SAY("GetPrivateData, none", a->lpVtbl->GetPrivateData(a, &tag, priv, &n)); SAY("SetPrivateData", a->lpVtbl->SetPrivateData(a, &tag, "hello", 6, 0)); n = 3; SAY("GetPrivateData, too small", a->lpVtbl->GetPrivateData(a, &tag, priv, &n)); SAY("... size", n); SAY("GetPrivateData", a->lpVtbl->GetPrivateData(a, &tag, priv, &n)); fprintf(f, "... %s\n", priv); SAY("FreePrivateData", a->lpVtbl->FreePrivateData(a, &tag)); SAY("FreePrivateData again", a->lpVtbl->FreePrivateData(a, &tag));
    /* what cannot be made */
    memset(&s, 0, sizeof s); s.dwSize = sizeof s; s.dwFlags = DDSD_CAPS; s.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN; SAY("CreateSurface without a size", d->lpVtbl->CreateSurface(d, &s, &p, NULL));
    s.dwFlags |= DDSD_WIDTH | DDSD_HEIGHT; s.dwWidth = 10; s.dwHeight = 0; SAY("CreateSurface, height 0", d->lpVtbl->CreateSurface(d, &s, &p, NULL)); s.dwHeight = 10; s.ddsCaps.dwCaps = DDSCAPS_FLIP; SAY("CreateSurface(FLIP) alone", d->lpVtbl->CreateSurface(d, &s, &p, NULL)); s.ddsCaps.dwCaps = DDSCAPS_SYSTEMMEMORY | DDSCAPS_VIDEOMEMORY; SAY("CreateSurface(SYSTEM and VIDEO)", d->lpVtbl->CreateSurface(d, &s, &p, NULL));
    s.dwSize = 100; SAY("CreateSurface, wrong size", d->lpVtbl->CreateSurface(d, &s, &p, NULL));
    /* memory of our own, a duplicate, the primary surface */
    memset(&s, 0, sizeof s); s.dwSize = sizeof s; s.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | DDSD_PIXELFORMAT | DDSD_LPSURFACE | DDSD_PITCH; s.dwWidth = 64; s.dwHeight = 32; s.lPitch = 64; pf(&s.ddpfPixelFormat, 8); s.lpSurface = own; s.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY; memset(own, 1, sizeof own);
    SAY("CreateSurface on our memory", h = d->lpVtbl->CreateSurface(d, &s, &p, NULL)); if (!h) { SAY("fill", fill(p, rc(2, 3, 5, 6), 0x44)); fprintf(f, "... %02X %02X %02X\n", own[3 * 64 + 1], own[3 * 64 + 2], own[5 * 64 + 4]); p->lpVtbl->Release(p); }
    p = NULL; SAY("DuplicateSurface", h = d->lpVtbl->DuplicateSurface(d, a, &p)); if (!h) { fill(a, NULL, 0x1234); SAY("... shares the memory", at(p, 9, 9)); p->lpVtbl->Release(p); }
    memset(&s, 0, sizeof s); s.dwSize = sizeof s; s.dwFlags = DDSD_CAPS; s.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE; p = NULL; SAY("CreateSurface(PRIMARY)", d->lpVtbl->CreateSurface(d, &s, &p, NULL)); q = NULL; SAY("CreateSurface(PRIMARY) again", d->lpVtbl->CreateSurface(d, &s, &q, NULL));
    if (p) { SAY("gamma control", h = p->lpVtbl->QueryInterface(p, &i_gamma, &x)); if (!h) ((IUnknown *)x)->lpVtbl->Release((IUnknown *)x); p->lpVtbl->GetCaps(p, &c); SAY("primary: PRIMARY VISIBLE VIDEOMEMORY FLIP", c.dwCaps & (DDSCAPS_PRIMARYSURFACE | DDSCAPS_VISIBLE | DDSCAPS_VIDEOMEMORY | DDSCAPS_FLIP)); SAY("primary: Flip", p->lpVtbl->Flip(p, NULL, 0)); SAY("GetGDISurface", h = d->lpVtbl->GetGDISurface(d, &q)); if (!h) { SAY("... the primary", q == p); q->lpVtbl->Release(q); } SAY("primary: last Release", p->lpVtbl->Release(p)); }
    s.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE | DDSCAPS_FLIP | DDSCAPS_COMPLEX; s.dwFlags |= DDSD_BACKBUFFERCOUNT; s.dwBackBufferCount = 1; SAY("CreateSurface(PRIMARY FLIP), not exclusive", d->lpVtbl->CreateSurface(d, &s, &p, NULL));
    /* version 1 */
    if (!pCreate(NULL, &d1, NULL)) {
        DDSURFACEDESC o; IDirectDrawSurface7 *z = NULL; d1->lpVtbl->SetCooperativeLevel(d1, g_w, DDSCL_NORMAL); memset(&o, 0, sizeof o); o.dwSize = sizeof o; o.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT; o.dwWidth = 33; o.dwHeight = 22; o.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY;
        SAY("version 1: CreateSurface", d1->lpVtbl->CreateSurface(d1, &o, &s1, NULL)); memset(&o, 0xCC, sizeof o); o.dwSize = sizeof o; SAY("version 1: GetSurfaceDesc", s1->lpVtbl->GetSurfaceDesc(s1, &o)); fprintf(f, "... %lux%lu caps %lX\n", o.dwWidth, o.dwHeight, o.ddsCaps.dwCaps); SAY("version 1 to 7", s1->lpVtbl->QueryInterface(s1, &i_s7, (void **)&z)); if (z) z->lpVtbl->Release(z); SAY("version 1: Release", s1->lpVtbl->Release(s1)); d1->lpVtbl->Release(d1);
    }
    SAY("surface: last Release", a->lpVtbl->Release(a)); b->lpVtbl->Release(b);
}

/* ---- 3: blits ------------------------------------------------------------------------- */
static void part3(IDirectDraw7 *d, int bits)
{
    IDirectDrawSurface7 *t = offs(d, 320, 240, bits, DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY), *a = offs(d, 60, 50, bits, DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY), *g = offs(d, 97, 71, bits, DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY); DDCOLORKEY k; DDBLTFX fx; HRESULT h; int i; HDC dc; IDirectDrawClipper *c = NULL; char n[60];
    static const DWORD rop[] = { SRCCOPY, SRCAND, SRCPAINT, SRCINVERT, NOTSRCCOPY, SRCERASE, MERGEPAINT, DSTINVERT, NOTSRCERASE };
    if (!t || !a || !g) return;
    fprintf(f, "-- %d bits\n", bits);
    paint(a, bits, 1); paint(g, bits, 0); memset(&fx, 0, sizeof fx); fx.dwSize = sizeof fx;
    /* fills, copies, keys */
    fill(t, NULL, color(bits, 40, 80, 120)); SAY("fill", fill(t, rc(5, 5, 100, 60), color(bits, 200, 30, 30))); fill(t, rc(319, 0, 320, 240), color(bits, 255, 255, 0)); fill(t, rc(0, 239, 320, 240), color(bits, 0, 255, 255));
    SAY("BltFast", t->lpVtbl->BltFast(t, 110, 7, g, NULL, 0)); k.dwColorSpaceLowValue = k.dwColorSpaceHighValue = 0; a->lpVtbl->SetColorKey(a, DDCKEY_SRCBLT, &k); SAY("BltFast, source key", t->lpVtbl->BltFast(t, 20, 20, a, NULL, DDBLTFAST_SRCCOLORKEY)); SAY("BltFast, part, key", t->lpVtbl->BltFast(t, 101, 61, a, rc(7, 9, 38, 44), DDBLTFAST_SRCCOLORKEY | DDBLTFAST_WAIT));
    SAY("Blt, same size", t->lpVtbl->Blt(t, rc(210, 5, 270, 55), a, NULL, DDBLT_WAIT, NULL)); SAY("Blt, same size, key", t->lpVtbl->Blt(t, rc(225, 40, 285, 90), a, NULL, DDBLT_KEYSRC, NULL));
    k.dwColorSpaceLowValue = color(bits, 40, 80, 120); k.dwColorSpaceHighValue = k.dwColorSpaceLowValue; t->lpVtbl->SetColorKey(t, DDCKEY_DESTBLT, &k); SAY("Blt, destination key", t->lpVtbl->Blt(t, rc(10, 100, 107, 171), g, NULL, DDBLT_KEYDEST, NULL)); fx.ddckSrcColorkey.dwColorSpaceLowValue = fx.ddckSrcColorkey.dwColorSpaceHighValue = color(bits, 255, 255, 255); SAY("Blt, key override", t->lpVtbl->Blt(t, rc(120, 100, 180, 150), a, NULL, DDBLT_KEYSRCOVERRIDE, &fx));
    save(t, bits);
    /* scaled, mirrored */
    fill(t, NULL, color(bits, 40, 80, 120)); SAY("Blt, enlarged", t->lpVtbl->Blt(t, rc(3, 4, 150, 111), a, NULL, DDBLT_WAIT, NULL)); SAY("Blt, enlarged, key", t->lpVtbl->Blt(t, rc(160, 4, 307, 111), a, NULL, DDBLT_KEYSRC, NULL)); SAY("Blt, reduced", t->lpVtbl->Blt(t, rc(10, 120, 41, 143), g, NULL, 0, NULL)); SAY("Blt, part, wider and lower", t->lpVtbl->Blt(t, rc(50, 120, 200, 140), g, rc(11, 13, 80, 64), 0, NULL));
    fx.dwDDFX = DDBLTFX_MIRRORLEFTRIGHT; SAY("Blt, left-right", t->lpVtbl->Blt(t, rc(10, 150, 70, 200), a, NULL, DDBLT_DDFX, &fx)); fx.dwDDFX = DDBLTFX_MIRRORUPDOWN; SAY("Blt, up-down", t->lpVtbl->Blt(t, rc(80, 150, 140, 200), a, NULL, DDBLT_DDFX | DDBLT_KEYSRC, &fx)); fx.dwDDFX = DDBLTFX_MIRRORUPDOWN | DDBLTFX_MIRRORLEFTRIGHT; SAY("Blt, both, enlarged", t->lpVtbl->Blt(t, rc(150, 145, 260, 235), a, NULL, DDBLT_DDFX, &fx));
    save(t, bits);
    /* onto itself: scrolling in all directions */
    fill(t, NULL, color(bits, 40, 80, 120)); for (i = 0; i < 6; i++) t->lpVtbl->BltFast(t, (i % 3) * 105, (i / 3) * 110, g, NULL, 0);
    SAY("scroll down", t->lpVtbl->Blt(t, rc(0, 10, 97, 71), t, rc(0, 0, 97, 61), 0, NULL)); SAY("scroll up", t->lpVtbl->Blt(t, rc(105, 0, 202, 61), t, rc(105, 10, 202, 71), 0, NULL)); SAY("scroll right", t->lpVtbl->BltFast(t, 217, 0, t, rc(210, 0, 300, 71), 0)); SAY("scroll left", t->lpVtbl->BltFast(t, 0, 110, t, rc(9, 110, 97, 181), 0)); SAY("scroll down right", t->lpVtbl->Blt(t, rc(110, 116, 202, 181), t, rc(105, 110, 197, 175), 0, NULL)); SAY("scroll up left", t->lpVtbl->Blt(t, rc(210, 110, 300, 170), t, rc(217, 121, 307, 181), 0, NULL));
    save(t, bits);
    /* raster operations */
    fill(t, NULL, color(bits, 40, 80, 120));
    for (i = 0; i < sizeof rop / sizeof rop[0]; i++) { int x = (i % 4) * 78 + 2, y = (i / 4) * 78 + 2; fill(t, rc(x + 10, y + 10, x + 40, y + 60), color(bits, 200, 120, 40)); fx.dwROP = rop[i]; h = t->lpVtbl->Blt(t, rc(x, y, x + 60, y + 50), a, NULL, DDBLT_ROP, &fx); sprintf(n, "Blt, operation %08lX", rop[i]); if (i == 0) SAY(n, h); else fprintf(f, "%s\n", h ? (h == DDERR_NORASTEROPHW ? "(operation not there)" : "FAILED") : "(operation done)"); }
    fx.dwROP = WHITENESS; SAY("Blt, WHITENESS", t->lpVtbl->Blt(t, rc(250, 170, 270, 200), NULL, NULL, DDBLT_ROP, &fx)); fx.dwROP = BLACKNESS; SAY("Blt, BLACKNESS", t->lpVtbl->Blt(t, rc(275, 170, 295, 200), NULL, NULL, DDBLT_ROP, &fx));
    save(t, bits);
    /* a clip list */
    if (!d->lpVtbl->CreateClipper(d, 0, &c, NULL)) {
        struct { RGNDATAHEADER h; RECT r[3]; } l; memset(&l, 0, sizeof l); l.h.dwSize = sizeof l.h; l.h.iType = RDH_RECTANGLES; l.h.nCount = 3; l.h.nRgnSize = 48; SetRect(&l.h.rcBound, 10, 10, 300, 200); SetRect(&l.r[0], 10, 10, 90, 60); SetRect(&l.r[1], 100, 10, 300, 40); SetRect(&l.r[2], 40, 70, 250, 200);
        SAY("SetClipList", c->lpVtbl->SetClipList(c, (RGNDATA *)&l, 0)); t->lpVtbl->SetClipper(t, c); fill(t, NULL, color(bits, 90, 90, 90)); SAY("Blt, clipped", t->lpVtbl->Blt(t, rc(-20, -10, 220, 210), g, NULL, 0, NULL)); SAY("Blt, clipped, key", t->lpVtbl->Blt(t, rc(230, 5, 350, 105), a, NULL, DDBLT_KEYSRC, NULL)); t->lpVtbl->SetClipper(t, NULL); c->lpVtbl->Release(c);
    }
    save(t, bits);
    /* GDI on a surface */
    paint(t, bits, 0); h = t->lpVtbl->GetDC(t, &dc); SAY("GetDC", h);
    if (!h) { HBRUSH b = CreateSolidBrush(RGB(255, 0, 0)); RECT r; SetRect(&r, 20, 20, 120, 70); if (bits != 8) FillRect(dc, &r, b); DeleteObject(b); PatBlt(dc, 130, 20, 40, 40, BLACKNESS); PatBlt(dc, 180, 20, 40, 40, WHITENESS); PatBlt(dc, 20, 100, 80, 40, DSTINVERT); BitBlt(dc, 150, 100, 60, 50, dc, 10, 10, SRCCOPY); SAY("ReleaseDC", t->lpVtbl->ReleaseDC(t, dc)); }
    save(t, bits);
    t->lpVtbl->Release(t); a->lpVtbl->Release(a); g->lpVtbl->Release(g);
}

/* ---- 4: flipping -------------------------------------------------------------------------- */
static void ring(IDirectDrawSurface7 *p, IDirectDrawSurface7 *b1, IDirectDrawSurface7 *b2, const char *what) { fprintf(f, "%-58s %lX %lX %lX\n", what, at(p, 5, 5), at(b1, 5, 5), at(b2, 5, 5)); fflush(f); }
static HRESULT WINAPI seen(IDirectDrawSurface7 *s, DDSURFACEDESC2 *d, void *c) { ++*(int *)c; fprintf(f, "  attached: caps %lX\n", d->ddsCaps.dwCaps & (DDSCAPS_BACKBUFFER | DDSCAPS_FLIP | DDSCAPS_FRONTBUFFER | DDSCAPS_COMPLEX | DDSCAPS_PRIMARYSURFACE)); s->lpVtbl->Release(s); return DDENUMRET_OK; }
static void part4(IDirectDraw7 *d)
{
    DDSURFACEDESC2 s; IDirectDrawSurface7 *p = NULL, *b1 = NULL, *b2 = NULL, *x = NULL, *o; DDSCAPS2 c; int n = 0; HRESULT h; RECT a, b;
    GetWindowRect(g_w, &a);
    SAY("SetCooperativeLevel(EXCLUSIVE FULLSCREEN)", d->lpVtbl->SetCooperativeLevel(d, g_w, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN)); pump();
    GetWindowRect(g_w, &b); SAY("... the window covers the screen", b.left <= 0 && b.top <= 0 && b.right >= GetSystemMetrics(SM_CXSCREEN) && b.bottom >= GetSystemMetrics(SM_CYSCREEN));
    memset(&s, 0, sizeof s); s.dwSize = sizeof s; s.dwFlags = DDSD_CAPS | DDSD_BACKBUFFERCOUNT; s.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE | DDSCAPS_FLIP | DDSCAPS_COMPLEX; s.dwBackBufferCount = 0; SAY("CreateSurface, 0 back buffers", d->lpVtbl->CreateSurface(d, &s, &p, NULL)); if (p) { p->lpVtbl->Release(p); p = NULL; }
    s.dwBackBufferCount = 2; SAY("CreateSurface, 2 back buffers", d->lpVtbl->CreateSurface(d, &s, &p, NULL)); if (!p) return;
    memset(&s, 0, sizeof s); s.dwSize = sizeof s; p->lpVtbl->GetSurfaceDesc(p, &s); SAY("primary: flags", s.dwFlags); SAY("... back buffers", s.dwBackBufferCount); SAY("... caps", s.ddsCaps.dwCaps);
    memset(&c, 0, sizeof c); c.dwCaps = DDSCAPS_BACKBUFFER; SAY("GetAttachedSurface(BACKBUFFER)", p->lpVtbl->GetAttachedSurface(p, &c, &b1)); if (!b1) return;
    b1->lpVtbl->GetCaps(b1, &c); SAY("... caps", c.dwCaps); memset(&c, 0, sizeof c); c.dwCaps = DDSCAPS_FLIP; SAY("GetAttachedSurface(FLIP) of it", b1->lpVtbl->GetAttachedSurface(b1, &c, &b2)); if (!b2) return; b2->lpVtbl->GetCaps(b2, &c); SAY("... caps", c.dwCaps); memset(&c, 0, sizeof c); c.dwCaps = DDSCAPS_FLIP; SAY("... and the next is the primary", (b2->lpVtbl->GetAttachedSurface(b2, &c, &x), x == p)); if (x) x->lpVtbl->Release(x);
    SAY("EnumAttachedSurfaces", p->lpVtbl->EnumAttachedSurfaces(p, &n, seen)); SAY("... how many", n);
    fill(p, NULL, 0x111111); fill(b1, NULL, 0x222222); fill(b2, NULL, 0x333333); ring(p, b1, b2, "filled 1 2 3");
    SAY("Flip", p->lpVtbl->Flip(p, NULL, DDFLIP_WAIT)); ring(p, b1, b2, "after one flip"); p->lpVtbl->Flip(p, NULL, DDFLIP_WAIT); ring(p, b1, b2, "after two"); SAY("Flip to the second", p->lpVtbl->Flip(p, b2, DDFLIP_WAIT)); ring(p, b1, b2, "after it");
    SAY("Flip a back buffer", b1->lpVtbl->Flip(b1, NULL, DDFLIP_WAIT)); o = offs(d, 50, 50, 0, DDSCAPS_OFFSCREENPLAIN); if (o) { SAY("Flip to a foreign surface", p->lpVtbl->Flip(p, o, DDFLIP_WAIT)); o->lpVtbl->Release(o); }
    memset(&s, 0, sizeof s); s.dwSize = sizeof s; b1->lpVtbl->Lock(b1, NULL, &s, 0, NULL); SAY("Flip while a back buffer is locked", p->lpVtbl->Flip(p, NULL, DDFLIP_WAIT)); b1->lpVtbl->Unlock(b1, NULL);
    SAY("back buffer: Release", b1->lpVtbl->Release(b1)); b2->lpVtbl->Release(b2); SAY("primary: Release", p->lpVtbl->Release(p));
    SAY("SetCooperativeLevel(NORMAL)", h = d->lpVtbl->SetCooperativeLevel(d, g_w, DDSCL_NORMAL)); pump(); (void)h; Sleep(300); pump(); GetWindowRect(g_w, &b); SAY("... the window is back", !memcmp(&a, &b, sizeof a)); SetWindowPos(g_w, NULL, a.left, a.top, a.right - a.left, a.bottom - a.top, SWP_NOZORDER); pump();
}

/* ---- 5: a window ------------------------------------------------------------------------------ */
static void grab(int bitsof)
{
    BITMAPINFOHEADER bi; HDC dc = GetDC(g_w), m = CreateCompatibleDC(dc); HBITMAP b; RECT r; BYTE *p; int row; HGDIOBJ o; char n[20]; (void)bitsof;
    GetClientRect(g_w, &r); b = CreateCompatibleBitmap(dc, r.right, r.bottom); o = SelectObject(m, b); BitBlt(m, 0, 0, r.right, r.bottom, dc, 0, 0, SRCCOPY); SelectObject(m, o); row = (r.right * 3 + 3) & ~3; p = (BYTE *)calloc(1, row * r.bottom);
    memset(&bi, 0, sizeof bi); bi.biSize = sizeof bi; bi.biWidth = r.right; bi.biHeight = r.bottom; bi.biPlanes = 1; bi.biBitCount = 24; GetDIBits(m, b, 0, r.bottom, p, (BITMAPINFO *)&bi, DIB_RGB_COLORS); sprintf(n, "DW%02d.BMP", g_bmp++); bmp(n, p + row * (r.bottom - 1), -row, r.right, r.bottom, 24); free(p); DeleteObject(b); DeleteDC(m); ReleaseDC(g_w, dc);
}
static void part5(IDirectDraw7 *d)
{
    DDSURFACEDESC2 s; IDirectDrawSurface7 *p = NULL, *a, *g; IDirectDrawClipper *c = NULL; POINT o; RECT r; DDCOLORKEY k; DDBLTFX fx; int bits;
    memset(&s, 0, sizeof s); s.dwSize = sizeof s; s.dwFlags = DDSD_CAPS; s.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE; SAY("window: CreateSurface(PRIMARY)", d->lpVtbl->CreateSurface(d, &s, &p, NULL)); if (!p) return;
    p->lpVtbl->GetSurfaceDesc(p, &s); bits = (int)s.ddpfPixelFormat.dwRGBBitCount; a = offs(d, 60, 50, 0, DDSCAPS_OFFSCREENPLAIN); g = offs(d, 97, 71, 0, DDSCAPS_OFFSCREENPLAIN); paint(a, bits, 1); paint(g, bits, 0);
    d->lpVtbl->CreateClipper(d, 0, &c, NULL); c->lpVtbl->SetHWnd(c, 0, g_w); SAY("window: SetClipper", p->lpVtbl->SetClipper(p, c)); o.x = o.y = 0; ClientToScreen(g_w, &o); InvalidateRect(g_w, NULL, TRUE); UpdateWindow(g_w); pump();
    memset(&fx, 0, sizeof fx); fx.dwSize = sizeof fx; fx.dwFillColor = color(bits, 40, 80, 120); GetClientRect(g_w, &r); OffsetRect(&r, o.x, o.y); SAY("window: fill", p->lpVtbl->Blt(p, &r, NULL, NULL, DDBLT_COLORFILL | DDBLT_WAIT, &fx));
    SAY("window: Blt", p->lpVtbl->Blt(p, rc(o.x + 5, o.y + 5, o.x + 102, o.y + 76), g, NULL, DDBLT_WAIT, NULL)); SAY("window: Blt, enlarged", p->lpVtbl->Blt(p, rc(o.x + 110, o.y + 5, o.x + 230, o.y + 105), a, NULL, DDBLT_WAIT, NULL)); k.dwColorSpaceLowValue = k.dwColorSpaceHighValue = 0; a->lpVtbl->SetColorKey(a, DDCKEY_SRCBLT, &k); SAY("window: Blt, key", p->lpVtbl->Blt(p, rc(o.x + 20, o.y + 100, o.x + 80, o.y + 150), a, NULL, DDBLT_KEYSRC | DDBLT_WAIT, NULL)); SAY("window: Blt over the edge", p->lpVtbl->Blt(p, rc(o.x + 250, o.y + 180, o.x + 350, o.y + 260), g, NULL, DDBLT_WAIT, NULL));
    Sleep(100); pump(); grab(bits); SAY("window: a pixel read from the primary surface", at(p, o.x + 12, o.y + 170));
    a->lpVtbl->Release(a); g->lpVtbl->Release(g); c->lpVtbl->Release(c); SAY("window: Release", p->lpVtbl->Release(p));
}

/* ---- 6: modes ------------------------------------------------------------------------------------- */
static void part6(IDirectDraw7 *d)
{
    static const int m[][3] = { { 320, 200, 8 }, { 320, 240, 8 }, { 640, 480, 8 }, { 640, 480, 16 }, { 640, 480, 32 }, { 800, 600, 16 } }; int i; DDSURFACEDESC2 s; char n[60];
    SAY("SetDisplayMode, not exclusive, a size the screen has not", d->lpVtbl->SetDisplayMode(d, 320, 200, 8, 0, 0)); d->lpVtbl->SetCooperativeLevel(d, g_w, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN); pump(); SAY("SetDisplayMode(123, 45, 8)", d->lpVtbl->SetDisplayMode(d, 123, 45, 8, 0, 0));
    for (i = 0; i < 6; i++) {
        IDirectDrawSurface7 *p = NULL, *b = NULL, *a; DDSCAPS2 c; IDirectDrawPalette *pl = NULL; PALETTEENTRY e[256]; int k, bits = m[i][2]; HRESULT h;
        sprintf(n, "SetDisplayMode(%d, %d, %d)", m[i][0], m[i][1], bits); SAY(n, h = d->lpVtbl->SetDisplayMode(d, m[i][0], m[i][1], bits, 0, 0)); if (h) continue;
        memset(&s, 0, sizeof s); s.dwSize = sizeof s; d->lpVtbl->GetDisplayMode(d, &s); fprintf(f, "... %lux%lu, %lu bits\n", s.dwWidth, s.dwHeight, s.ddpfPixelFormat.dwRGBBitCount);
        memset(&s, 0, sizeof s); s.dwSize = sizeof s; s.dwFlags = DDSD_CAPS | DDSD_BACKBUFFERCOUNT; s.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE | DDSCAPS_FLIP | DDSCAPS_COMPLEX; s.dwBackBufferCount = 1; SAY("... CreateSurface", d->lpVtbl->CreateSurface(d, &s, &p, NULL)); if (!p) continue;
        memset(&c, 0, sizeof c); c.dwCaps = DDSCAPS_BACKBUFFER; p->lpVtbl->GetAttachedSurface(p, &c, &b);
        if (bits == 8) { for (k = 0; k < 256; k++) { e[k].peRed = (BYTE)((k & 7) * 255 / 7); e[k].peGreen = (BYTE)(((k >> 3) & 7) * 255 / 7); e[k].peBlue = (BYTE)((k >> 6) * 85); e[k].peFlags = 0; } d->lpVtbl->CreatePalette(d, DDPCAPS_8BIT | DDPCAPS_ALLOW256, e, &pl, NULL); SAY("... SetPalette", p->lpVtbl->SetPalette(p, pl)); }
        paint(b, bits, 0); a = offs(d, 60, 50, 0, DDSCAPS_OFFSCREENPLAIN); paint(a, bits, 1); { DDCOLORKEY ck; ck.dwColorSpaceLowValue = ck.dwColorSpaceHighValue = 0; a->lpVtbl->SetColorKey(a, DDCKEY_SRCBLT, &ck); } b->lpVtbl->BltFast(b, 30, 30, a, NULL, DDBLTFAST_SRCCOLORKEY); b->lpVtbl->Blt(b, rc(120, 40, 240, 140), a, NULL, 0, NULL);
        SAY("... Flip", p->lpVtbl->Flip(p, NULL, DDFLIP_WAIT)); pump(); Sleep(150); grab(0);
        SAY("... BltFast to the front", p->lpVtbl->BltFast(p, 200, 130, a, NULL, 0)); Sleep(150); grab(0);
        if (pl) { for (k = 0; k < 256; k++) { BYTE t = e[k].peRed; e[k].peRed = e[k].peBlue; e[k].peBlue = t; } SAY("... SetEntries: red and blue exchanged", pl->lpVtbl->SetEntries(pl, 0, 0, 256, e)); Sleep(150); grab(0); pl->lpVtbl->Release(pl); }
        a->lpVtbl->Release(a); b->lpVtbl->Release(b); if (i == 3) { SAY("... mode changed with the surface there", d->lpVtbl->SetDisplayMode(d, 320, 240, 16, 0, 0)); SAY("... IsLost", p->lpVtbl->IsLost(p)); SAY("... fill", fill(p, NULL, 0)); SAY("... Restore", p->lpVtbl->Restore(p)); memset(&s, 0, sizeof s); s.dwSize = sizeof s; p->lpVtbl->GetSurfaceDesc(p, &s); fprintf(f, "... %lux%lu now\n", s.dwWidth, s.dwHeight); }
        p->lpVtbl->Release(p);
    }
    SAY("RestoreDisplayMode", d->lpVtbl->RestoreDisplayMode(d)); d->lpVtbl->SetCooperativeLevel(d, g_w, DDSCL_NORMAL); pump();
}

/* ---- 7: speed ---------------------------------------------------------------------------------------- */
static void part7(IDirectDraw7 *d)
{
    FILE *o; char b[300]; int bits, k; sprintf(b, "%s\\DDWSPEED.TXT", g_dir); o = fopen(b, "w"); if (!o) return;
    for (bits = 8; bits <= 32; bits *= 2) {
        IDirectDrawSurface7 *t = offs(d, 640, 480, bits, DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY), *s = offs(d, 640, 480, bits, DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY); DDCOLORKEY ck; ck.dwColorSpaceLowValue = ck.dwColorSpaceHighValue = 0; paint(s, bits, 1); s->lpVtbl->SetColorKey(s, DDCKEY_SRCBLT, &ck);
        for (k = 0; k < 5; k++) {
            static const char *const what[5] = { "fill 640x480", "copy 640x480", "copy 640x480, key", "40 sprites 64x64, key", "stretch 320x240 to 640x480" }; DWORD t0 = GetTickCount(), n = 0, i;
            do { switch (k) { case 0: fill(t, NULL, n); break; case 1: t->lpVtbl->BltFast(t, 0, 0, s, NULL, 0); break; case 2: t->lpVtbl->BltFast(t, 0, 0, s, NULL, DDBLTFAST_SRCCOLORKEY); break; case 3: for (i = 0; i < 40; i++) t->lpVtbl->BltFast(t, i * 13, i * 9, s, rc(i, i, i + 64, i + 64), DDBLTFAST_SRCCOLORKEY); break; default: t->lpVtbl->Blt(t, NULL, s, rc(0, 0, 320, 240), 0, NULL); } n++; } while (GetTickCount() - t0 < 1000);
            fprintf(o, "%2d bits, %-28s %7.2f ms\n", bits, what[k], (double)(GetTickCount() - t0) / n); fflush(o);
        }
        t->lpVtbl->Release(t); s->lpVtbl->Release(s);
    }
    fclose(o);
}

int main(int c, char **v)
{
    HMODULE m; char b[300]; WNDCLASSA wc; IDirectDraw7 *d = NULL; const char *dll = c > 2 ? v[2] : "REXDX.DLL"; int i, on[8];
    if (c < 2) { printf("DDWTEST OUTDIR [DLL [part...]]\n"); return 2; }
    g_dir = v[1]; sprintf(b, "%s\\DDW.TXT", v[1]); f = fopen(b, "w"); if (!f) { printf("cannot write %s\n", b); return 1; }
    memset(on, 0, sizeof on); for (i = 3; i < c; i++) on[atoi(v[i]) & 7] = 1; if (c < 4) for (i = 1; i <= 5; i++) on[i] = 1;
    m = LoadLibraryA(dll); if (!m) { fprintf(f, "no %s (%lu)\n", dll, GetLastError()); return 1; }
    pCreate = (void *)GetProcAddress(m, "DirectDrawCreate"); pCreateEx = (void *)GetProcAddress(m, "DirectDrawCreateEx"); pEnum = (void *)GetProcAddress(m, "DirectDrawEnumerateA"); if (!pCreate || !pCreateEx || !pEnum) { fprintf(f, "functions missing\n"); return 1; }
    memset(&wc, 0, sizeof wc); wc.lpfnWndProc = wproc; wc.hInstance = GetModuleHandleA(NULL); wc.lpszClassName = "DdwTest"; wc.hbrBackground = (HBRUSH)GetStockObject(WHITE_BRUSH); wc.hCursor = LoadCursorA(NULL, (LPCSTR)IDC_ARROW); RegisterClassA(&wc);
    g_w = CreateWindowA("DdwTest", "DDWTEST", WS_OVERLAPPEDWINDOW, 40, 40, 328, 260, NULL, NULL, wc.hInstance, NULL); ShowWindow(g_w, SW_SHOWNORMAL); UpdateWindow(g_w); pump(); Sleep(200); pump();
    if (on[1]) { fprintf(f, "== 1\n"); part1(); }
    SAY("DirectDrawCreateEx(7)", pCreateEx(NULL, (void **)&d, &i_dd7, NULL)); if (!d) return 1;
    SAY("SetCooperativeLevel(NORMAL)", d->lpVtbl->SetCooperativeLevel(d, g_w, DDSCL_NORMAL));
    if (on[2]) { fprintf(f, "== 2\n"); part2(d); }
    if (on[3]) { fprintf(f, "== 3\n"); part3(d, 8); part3(d, 16); part3(d, 24); part3(d, 32); }
    if (on[4]) { fprintf(f, "== 4\n"); part4(d); }
    if (on[5]) { fprintf(f, "== 5\n"); part5(d); }
    if (on[6]) { fprintf(f, "== 6\n"); part6(d); }
    if (on[7]) part7(d);
    SAY("last Release", d->lpVtbl->Release(d)); DestroyWindow(g_w); fprintf(f, "done\n"); fclose(f);
    return 0;
}
