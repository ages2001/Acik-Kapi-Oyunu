/*
 * d2dctest.c - RetroExtender test: Direct2D 1.1 on a Direct3D 11 texture, and
 *              geometries made into one
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Through REXLDR; one line for each step, "D2DC n of n" at the end.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#define M(p, n) (((void **)*(void **)(p))[n])
#define REL(p) ((ULONG (WINAPI *)(void *))M(p, 2))(p)
__declspec(dllimport) HRESULT WINAPI D2D1CreateFactory(int, const GUID *, void *, void **); __declspec(dllimport) HRESULT WINAPI D3D11CreateDevice(void *, int, HMODULE, UINT, void *, UINT, UINT, void **, DWORD *, void **);          /* (in the import table: as programs have them) */
static int good, all;
static void say(const char *w, int ok, DWORD v) { all++; good += ok != 0; printf("%s %s %08lX\n", ok ? "ok " : "BAD", w, v); fflush(stdout); }
int main(void)
{
    static const GUID F2 = { 0x94F81A73, 0x9212, 0x4376, { 0x9C, 0x58, 0xB1, 0x6A, 0x3A, 0x0D, 0x39, 0x92 } }, XD = { 0x54EC77FA, 0x1377, 0x44E6, { 0x8C, 0x32, 0x88, 0xFD, 0x5F, 0x44, 0xC8, 0x4C } }, XS = { 0xCAFCB56C, 0x6AC3, 0x4889, { 0xBF, 0x47, 0x9E, 0x23, 0xBB, 0xD2, 0x60, 0xEC } };
    HRESULT hr; void *fac = NULL, *dev = NULL, *ctx = NULL, *xd = NULL, *dd = NULL, *dc = NULL, *tx = NULL, *st = NULL, *xs = NULL, *bm = NULL, *br = NULL, *a = NULL, *b = NULL, *p = NULL, *sk = NULL; DWORD lv, td[11], bp[6], *px; struct { void *d; UINT row, dep; } mp;
    HRESULT (WINAPI *cf)(int, const GUID *, void *, void **) = D2D1CreateFactory; HRESULT (WINAPI *cd)(void *, int, HMODULE, UINT, void *, UINT, UINT, void **, DWORD *, void **) = D3D11CreateDevice;
    float r1[4] = { 0, 0, 100, 60 }, r2[4] = { 20, 10, 50, 30 }, c1[4] = { 1, 1, 1, 1 }, c2[4] = { 1, 0, 0, 1 }, ar = 0, r3[6] = { 10, 10, 90, 50, 8, 8 }; int rel = 0; BOOL in = 0;
    hr = cf(0, &F2, NULL, &fac); say("ID2D1Factory2", hr == 0, hr); if (hr) return 1;
    ((HRESULT (WINAPI *)(void *, float *, void **))M(fac, 5))(fac, r1, &a); ((HRESULT (WINAPI *)(void *, float *, void **))M(fac, 5))(fac, r2, &b); ((HRESULT (WINAPI *)(void *, void **))M(fac, 10))(fac, &p); ((HRESULT (WINAPI *)(void *, void **))M(p, 17))(p, &sk);
    hr = ((HRESULT (WINAPI *)(void *, void *, int, void *, float, void *))M(a, 11))(a, b, 3, NULL, 0.25f, sk); say("exclude", hr == 0, hr); ((HRESULT (WINAPI *)(void *))M(sk, 9))(sk);
    ((HRESULT (WINAPI *)(void *, void *, float, float *))M(p, 13))(p, NULL, 0.25f, &ar); say("its bounds' area 6000 - 600", ar > 5399 && ar < 6601, (DWORD)ar);
    ((HRESULT (WINAPI *)(void *, float, float, void *, float, BOOL *))M(p, 7))(p, 30, 20, NULL, 0.25f, &in); say("the hole is empty", !in, in); ((HRESULT (WINAPI *)(void *, float, float, void *, float, BOOL *))M(p, 7))(p, 70, 20, NULL, 0.25f, &in); say("the rest is not", in, in);
    ((HRESULT (WINAPI *)(void *, void *, void *, float, int *))M(a, 8))(a, b, NULL, 0.25f, &rel); say("one holds the other", rel == 3, rel);
    hr = cd(NULL, 5, NULL, 0x20, NULL, 0, 7, &dev, &lv, &ctx); say("D3D11 device", hr == 0, hr); if (hr) goto end;
    hr = ((HRESULT (WINAPI *)(void *, const GUID *, void **))M(dev, 0))(dev, &XD, &xd); say("IDXGIDevice", hr == 0, hr); if (hr) goto end;
    hr = ((HRESULT (WINAPI *)(void *, void *, void **))M(fac, 17))(fac, xd, &dd); say("ID2D1Device", hr == 0, hr); if (hr) goto end;
    hr = ((HRESULT (WINAPI *)(void *, int, void **))M(dd, 4))(dd, 0, &dc); say("ID2D1DeviceContext", hr == 0, hr); if (hr) goto end;
    memset(td, 0, sizeof td); td[0] = 100; td[1] = 60; td[2] = td[3] = 1; td[4] = 87; td[5] = 1; td[8] = 0x28; hr = ((HRESULT (WINAPI *)(void *, void *, void *, void **))M(dev, 5))(dev, td, NULL, &tx); say("texture", hr == 0, hr); if (hr) goto end;
    ((HRESULT (WINAPI *)(void *, const GUID *, void **))M(tx, 0))(tx, &XS, &xs); memset(bp, 0, sizeof bp); bp[0] = 87; bp[1] = 1; bp[4] = 3; hr = xs ? ((HRESULT (WINAPI *)(void *, void *, void *, void **))M(dc, 62))(dc, xs, bp, &bm) : E_FAIL; say("bitmap of the texture", hr == 0, hr); if (hr) goto end;
    ((void (WINAPI *)(void *, void *))M(dc, 74))(dc, bm); ((HRESULT (WINAPI *)(void *, float *, void *, void **))M(dc, 8))(dc, c2, NULL, &br); ((void (WINAPI *)(void *))M(dc, 48))(dc); ((void (WINAPI *)(void *, float *))M(dc, 47))(dc, c1); ((void (WINAPI *)(void *, float *, void *))M(dc, 19))(dc, r3, br); hr = ((HRESULT (WINAPI *)(void *, void *, void *))M(dc, 49))(dc, NULL, NULL); say("drawn", hr == 0, hr);
    td[6] = 0; td[7] = 3; td[8] = 0; td[9] = 0x20000; hr = ((HRESULT (WINAPI *)(void *, void *, void *, void **))M(dev, 5))(dev, td, NULL, &st); if (hr) { say("staging", 0, hr); goto end; } ((void (WINAPI *)(void *, void *, void *))M(ctx, 47))(ctx, st, tx); memset(&mp, 0, sizeof mp); hr = ((HRESULT (WINAPI *)(void *, void *, UINT, int, UINT, void *))M(ctx, 14))(ctx, st, 0, 1, 0, &mp); say("read back", hr == 0 && mp.d, hr); if (hr || !mp.d) goto end;
    px = (DWORD *)((BYTE *)mp.d + 30 * mp.row); say("red inside", px[50] == 0xFFFF0000UL, px[50]); say("white outside", px[2] == 0xFFFFFFFFUL, px[2]); px = (DWORD *)((BYTE *)mp.d + 10 * mp.row); say("the corner is round", px[10] == 0xFFFFFFFFUL && px[50] == 0xFFFF0000UL, px[10]);
end:
    if (bm) { ((void (WINAPI *)(void *, void *))M(dc, 74))(dc, NULL); say("bitmap let go", REL(bm) == 0, 0); } if (br) REL(br); if (dc) say("context let go", REL(dc) == 0, 0); if (dd) say("device let go", REL(dd) == 0, 0);
    printf("D2DC %d of %d\n", good, all); return good != all;
}
