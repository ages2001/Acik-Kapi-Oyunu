/*
 * d2dfxt.c - RetroExtender test: Direct2D's effects, command lists and image
 *            brushes, looked at by their pixels
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Through REXLDR (REX_D3D11=1); one line for each step, "D2FX n of n" at the end.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#define M(p, n) (((void **)*(void **)(p))[n])
#define REL(p) ((ULONG (WINAPI *)(void *))M(p, 2))(p)
__declspec(dllimport) HRESULT WINAPI D2D1CreateFactory(int, const GUID *, void *, void **); __declspec(dllimport) HRESULT WINAPI D3D11CreateDevice(void *, int, HMODULE, UINT, void *, UINT, UINT, void **, DWORD *, void **);
static int good, all; static void *dc, *tgt, *rd; static DWORD out[64 * 64];
static void say(const char *w, int ok, DWORD v) { all++; good += ok != 0; printf("%s %s %08lX\n", ok ? "ok " : "BAD", w, v); fflush(stdout); }
static void *fx(const GUID *g) { void *e = NULL; HRESULT hr = ((HRESULT (WINAPI *)(void *, const GUID *, void **))M(dc, 63))(dc, g, &e); if (hr) say("CreateEffect", 0, hr); return e; }
static void val(void *e, UINT i, const void *v, UINT n) { HRESULT hr = ((HRESULT (WINAPI *)(void *, UINT, int, const void *, UINT))M(e, 9))(e, i, 0, v, n); if (hr) say("SetValue", 0, hr); }
static void in(void *e, UINT i, void *img) { ((void (WINAPI *)(void *, UINT, void *, BOOL))M(e, 14))(e, i, img, 1); }
static void *of(void *e) { void *o = NULL; ((void (WINAPI *)(void *, void **))M(e, 18))(e, &o); return o; }          /* (never let go: a test) */
static void begin(float r, float g, float b, float a) { float c[4]; c[0] = r; c[1] = g; c[2] = b; c[3] = a; ((void (WINAPI *)(void *, void *))M(dc, 74))(dc, tgt); ((void (WINAPI *)(void *))M(dc, 48))(dc); ((void (WINAPI *)(void *, float *))M(dc, 47))(dc, c); }
static HRESULT end(void)
{ HRESULT hr = ((HRESULT (WINAPI *)(void *, void *, void *))M(dc, 49))(dc, NULL, NULL); struct { UINT p; BYTE *b; } m; int y; ((HRESULT (WINAPI *)(void *, void *, void *, void *))M(rd, 8))(rd, NULL, tgt, NULL); if (((HRESULT (WINAPI *)(void *, int, void *))M(rd, 14))(rd, 1, &m)) return E_FAIL; for (y = 0; y < 64; y++) memcpy(out + y * 64, m.b + y * m.p, 256); ((HRESULT (WINAPI *)(void *))M(rd, 15))(rd); return hr; }
static void draw(void *img, const float *at, int mode) { ((void (WINAPI *)(void *, void *, const float *, const float *, int, int))M(dc, 83))(dc, img, at, NULL, 1, mode); }
#define P(x, y) out[(y) * 64 + (x)]
#define A(x, y) (P(x, y) >> 24)
int main(void)
{
    static const GUID F2 = { 0x94F81A73, 0x9212, 0x4376, { 0x9C, 0x58, 0xB1, 0x6A, 0x3A, 0x0D, 0x39, 0x92 } }, XD = { 0x54EC77FA, 0x1377, 0x44E6, { 0x8C, 0x32, 0x88, 0xFD, 0x5F, 0x44, 0xC8, 0x4C } }, FLOOD = { 0x61C23C20, 0xAE69, 0x4D8E, { 0x94, 0xCF, 0x50, 0x07, 0x8D, 0xF6, 0x38, 0xF2 } }, CROP = { 0xE23F7110, 0x0E9A, 0x4324, { 0xAF, 0x47, 0x6A, 0x2C, 0x0C, 0x46, 0xF3, 0x5B } },
        BLUR = { 0x1FEB6D69, 0x2FE6, 0x4AC9, { 0x8C, 0x58, 0x1D, 0x7F, 0x93, 0xE7, 0xA6, 0xA5 } }, DIRB = { 0x174319A6, 0x58E9, 0x49B2, { 0xBB, 0x63, 0xCA, 0xF2, 0xC8, 0x11, 0xA3, 0xDB } }, COMP = { 0x48FC9F51, 0xF6AC, 0x48F1, { 0x8B, 0x58, 0x3B, 0x28, 0xAC, 0x46, 0xF7, 0x6D } }, CMAT = { 0x921F03D6, 0x641C, 0x47DF, { 0x85, 0x2D, 0xB4, 0xBB, 0x61, 0x53, 0xAE, 0x11 } }, AFF = { 0x6AA97485, 0x6354, 0x4CFC, { 0x90, 0x8C, 0xE4, 0xA7, 0x4F, 0x62, 0xC9, 0x6C } },
        BLND = { 0x81C5B77B, 0x13F8, 0x4CDD, { 0xAD, 0x20, 0xC8, 0x90, 0x54, 0x7A, 0xC6, 0x5D } }, NONE = { 1, 2, 3, { 4 } };
    void *fac = NULL, *dev = NULL, *ctx = NULL, *xd = NULL, *dd = NULL, *flood, *crop, *e, *f, *cmd = NULL, *br = NULL, *ib = NULL, *z = NULL; DWORD lv, bp[6]; HRESULT hr; UINT sz[2]; float b4[4], red[4] = { 1, 0, 0, 1 }, blue[4] = { 0, 0, 1, 1 }, rc[4] = { 20, 20, 40, 40 }, s3 = 3, ang = 0, at[2] = { 5, 0 }, m[6] = { 2, 0, 0, 1, -20, 0 }, r2[4] = { 2, 2, 6, 6 }; int two = 2, i; DWORD sum = 0;
    static const float SW[20] = { 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0 };
    hr = D2D1CreateFactory(0, &F2, NULL, &fac); if (!hr) hr = D3D11CreateDevice(NULL, 5, NULL, 0x20, NULL, 0, 7, &dev, &lv, &ctx); if (!hr) hr = ((HRESULT (WINAPI *)(void *, const GUID *, void **))M(dev, 0))(dev, &XD, &xd); if (!hr) hr = ((HRESULT (WINAPI *)(void *, void *, void **))M(fac, 17))(fac, xd, &dd); if (!hr) hr = ((HRESULT (WINAPI *)(void *, int, void **))M(dd, 4))(dd, 0, &dc); say("a device context", hr == 0, hr); if (hr) return 1;
    memset(bp, 0, sizeof bp); bp[0] = 87; bp[1] = 1; bp[4] = 1; sz[0] = sz[1] = 64; hr = ((HRESULT (WINAPI *)(void *, UINT, UINT, void *, UINT, void *, void **))M(dc, 57))(dc, 64, 64, NULL, 0, bp, &tgt); bp[4] = 6; if (!hr) hr = ((HRESULT (WINAPI *)(void *, UINT, UINT, void *, UINT, void *, void **))M(dc, 57))(dc, 64, 64, NULL, 0, bp, &rd); say("two bitmaps", hr == 0, hr); if (hr) return 1;
    hr = ((HRESULT (WINAPI *)(void *, const GUID *, void **))M(dc, 63))(dc, &NONE, &z); say("an effect nobody knows", hr == (HRESULT)0x88990028L, hr);
    flood = fx(&FLOOD); val(flood, 0, red, 16); crop = fx(&CROP); in(crop, 0, of(flood)); val(crop, 0, rc, 16);
    begin(0, 0, 0, 0); draw(of(crop), at, 0); hr = end(); say("flood and crop at 5, 0", !hr && P(25, 20) == 0xFFFF0000UL && P(44, 39) == 0xFFFF0000UL && !P(24, 20) && !P(45, 20) && !P(30, 40), P(25, 20));
    ((HRESULT (WINAPI *)(void *, void *, float *))M(dc, 70))(dc, of(crop), b4); say("its bounds", b4[0] == 20 && b4[3] == 40, (DWORD)b4[0]);
    e = fx(&BLUR); in(e, 0, of(crop)); val(e, 0, &s3, 4); begin(0, 0, 0, 0); draw(of(e), NULL, 0); end(); for (i = 0; i < 4096; i++) sum += out[i] >> 24; say("a blur: half at the edge", A(20, 30) > 128 && A(19, 30) < 128 && A(30, 30) == 255 && A(15, 30) == A(44, 30) && A(30, 15) == A(15, 30), P(20, 30)); say("nothing gets lost", sum > 400 * 253 && sum < 400 * 257, sum / 400);
    e = fx(&DIRB); in(e, 0, of(crop)); val(e, 0, &s3, 4); val(e, 1, &ang, 4); begin(0, 0, 0, 0); draw(of(e), NULL, 0); end(); say("a blur only sideways", A(18, 30) > 20 && !A(30, 18) && A(30, 20) == 255, P(18, 30));
    e = fx(&CMAT); in(e, 0, of(crop)); val(e, 0, SW, 80); begin(0, 0, 0, 0); draw(of(e), NULL, 0); end(); say("red becomes blue", P(30, 30) == 0xFF0000FFUL, P(30, 30));
    e = fx(&AFF); in(e, 0, of(crop)); val(e, 2, m, 24); begin(0, 0, 0, 0); draw(of(e), NULL, 0); end(); say("twice as wide", P(21, 30) == 0xFFFF0000UL && P(58, 30) == 0xFFFF0000UL && !P(18, 30) && !P(62, 30), P(58, 30));
    f = fx(&FLOOD); val(f, 0, blue, 16); e = fx(&COMP); i = 2; val(e, 0, &i, 4); in(e, 0, of(crop)); in(e, 1, of(f)); begin(1, 1, 1, 1); draw(of(e), NULL, 0); end(); say("blue only where red was", P(30, 30) == 0xFF0000FFUL && P(10, 10) == 0xFFFFFFFFUL, P(30, 30));
    e = fx(&BLND); i = 1; val(e, 0, &i, 4); in(e, 0, of(crop)); in(e, 1, of(f)); begin(1, 1, 1, 1); draw(of(e), NULL, 0); end(); say("screen: red and blue", P(30, 30) == 0xFFFF00FFUL, P(30, 30));
    begin(1, 1, 1, 1); draw(of(crop), NULL, 5); end(); say("drawn as destination out", !P(30, 30) && P(10, 10) == 0xFFFFFFFFUL, P(30, 30));
    hr = ((HRESULT (WINAPI *)(void *, void **))M(dc, 67))(dc, &cmd); ((HRESULT (WINAPI *)(void *, float *, void *, void **))M(dc, 8))(dc, blue, NULL, &br); ((void (WINAPI *)(void *, void *))M(dc, 74))(dc, cmd); ((void (WINAPI *)(void *))M(dc, 48))(dc); ((void (WINAPI *)(void *, float *, void *))M(dc, 17))(dc, r2, br); ((void (WINAPI *)(void *, float *))M(br, 8))(br, red); hr |= ((HRESULT (WINAPI *)(void *, void *, void *))M(dc, 49))(dc, NULL, NULL); hr |= ((HRESULT (WINAPI *)(void *))M(cmd, 5))(cmd);
    begin(0, 0, 0, 0); draw(cmd, rc, 0); end(); say("a command list, its brush as it was", !hr && P(23, 23) == 0xFF0000FFUL && !P(21, 21) && !P(26, 26), P(23, 23)); ((HRESULT (WINAPI *)(void *, void *, float *))M(dc, 70))(dc, cmd, b4); say("its bounds", b4[0] == 2 && b4[2] == 6, (DWORD)b4[2]);
    { DWORD ibp[7]; float w[4] = { 0, 0, 8, 8 }, all4[4] = { 0, 0, 64, 64 }; memcpy(ibp, w, 16); ibp[4] = ibp[5] = 1; ibp[6] = 0; hr = ((HRESULT (WINAPI *)(void *, void *, void *, void *, void **))M(dc, 65))(dc, cmd, ibp, NULL, &ib); begin(0, 0, 0, 0); if (ib) ((void (WINAPI *)(void *, float *, void *))M(dc, 17))(dc, all4, ib); end(); say("an image brush goes on and on", !hr && P(3, 3) == 0xFF0000FFUL && P(43, 51) == 0xFF0000FFUL && !P(40, 48), P(43, 51)); }
    (void)two; printf("D2FX %d of %d\n", good, all); return good != all;
}
