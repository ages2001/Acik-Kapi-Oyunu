/* RetroExtender - REX64: WIC64.EXE FILE: a picture through WINDOWSCODECS.DLL of x64 programs, and COM within the process   by the Retro Driver Consortium (initial development: ages2001), GPL-2.0 */
#define COBJMACROS
#include <windows.h>
#include <initguid.h>
#include <wincodec.h>
#include <propvarutil.h>
static HANDLE o; static int bad, all; static char b[400];
static void ck(const char *n, int ok, HRESULT r) { DWORD k; int i = wsprintfA(b, "%-48s %s  %08x\r\n", n, ok ? "right" : "WRONG", r); all++; if (!ok) bad++; WriteFile(o, b, i, &k, 0); }
/* a class of our own */
static LONG refs; static HRESULT WINAPI qi(IClassFactory *t, REFIID i, void **p) { *p = t; refs++; return S_OK; } static ULONG WINAPI ad(IClassFactory *t) { return ++refs; } static ULONG WINAPI re(IClassFactory *t) { return --refs; }
static HRESULT WINAPI ci(IClassFactory *t, IUnknown *u, REFIID i, void **p) { *p = t; refs++; return S_OK; } static HRESULT WINAPI lo(IClassFactory *t, BOOL x) { return S_OK; }
static IClassFactoryVtbl v = { qi, ad, re, ci, lo }; static IClassFactory cf = { &v }; static const GUID mine = { 0x12345678, 1, 2, { 3 } }, none = { 0x12345679, 1, 2, { 3 } };
void start(void)
{
    IWICImagingFactory *f = 0; IWICBitmapEncoder *e = 0; IWICBitmapFrameEncode *fe = 0; IWICStream *s = 0; IWICBitmapDecoder *d = 0; IWICBitmapFrameDecode *fd = 0; IWICFormatConverter *c = 0; IStream *m = 0; HRESULT r; UINT w = 0, h = 0, i, wrong; static DWORD px[64 * 48], back[64 * 48];
    const GUID *kind[] = { &GUID_ContainerFormatPng, &GUID_ContainerFormatBmp, &GUID_ContainerFormatTiff, &GUID_ContainerFormatJpeg }; static const char *kn[] = { "PNG", "BMP", "TIFF", "JPEG" }; int k; DWORD id; void *p;
    o = GetStdHandle(STD_OUTPUT_HANDLE); CoInitialize(0);
    r = CoRegisterClassObject(&mine, (IUnknown*)&cf, CLSCTX_INPROC_SERVER, REGCLS_MULTIPLEUSE, &id); ck("CoRegisterClassObject in the process", !r, r); r = CoCreateInstance(&mine, 0, CLSCTX_INPROC_SERVER, &IID_IUnknown, &p); ck("CoCreateInstance of it", !r && p == &cf, r); if (!r) refs--;
    r = CoRevokeClassObject(id); ck("CoRevokeClassObject", !r && !refs, r); r = CoCreateInstance(&mine, 0, CLSCTX_INPROC_SERVER, &IID_IUnknown, &p); ck("... then it is gone", r == REGDB_E_CLASSNOTREG && !p, r);
    r = CoCreateInstance(&none, 0, CLSCTX_ALL, &IID_IUnknown, &p); ck("a class that nobody has", r == REGDB_E_CLASSNOTREG, r);
    r = CoCreateInstance(&CLSID_WICImagingFactory, 0, CLSCTX_INPROC_SERVER, &IID_IWICImagingFactory, (void**)&f); ck("WICImagingFactory", !r && f, r); if (!f) goto end;
    for (i = 0; i < 64 * 48; i++) px[i] = 0xFF000000u | (i % 64) * 4 << 16 | (i / 64) * 5 << 8 | 0x40;
    for (k = 0; k < 4; k++) {
        WICPixelFormatGUID pf = GUID_WICPixelFormat32bppBGRA; LARGE_INTEGER z; z.QuadPart = 0; CreateStreamOnHGlobal(0, TRUE, &m); r = IWICImagingFactory_CreateEncoder(f, kind[k], 0, &e); if (r) { ck(kn[k], 0, r); continue; }
        r = IWICBitmapEncoder_Initialize(e, m, WICBitmapEncoderNoCache); if (!r) r = IWICBitmapEncoder_CreateNewFrame(e, &fe, 0); if (!r) r = IWICBitmapFrameEncode_Initialize(fe, 0); if (!r) r = IWICBitmapFrameEncode_SetSize(fe, 64, 48); if (!r) r = IWICBitmapFrameEncode_SetPixelFormat(fe, &pf);
        if (!r) { IWICBitmap *bm = 0; r = IWICImagingFactory_CreateBitmapFromMemory(f, 64, 48, &GUID_WICPixelFormat32bppBGRA, 256, sizeof px, (BYTE*)px, &bm); if (!r) { IWICBitmapSource *cs = 0; r = WICConvertBitmapSource(&pf, (IWICBitmapSource*)bm, &cs); if (!r) r = IWICBitmapFrameEncode_WriteSource(fe, cs, 0); if (cs) IWICBitmapSource_Release(cs); IWICBitmap_Release(bm); } }
        if (!r) r = IWICBitmapFrameEncode_Commit(fe); if (!r) r = IWICBitmapEncoder_Commit(e); wsprintfA(b + 200, "%s written", kn[k]); ck(b + 200, !r, r); IWICBitmapEncoder_Release(e); if (r) continue;
        IStream_Seek(m, z, 0, 0); r = IWICImagingFactory_CreateDecoderFromStream(f, m, 0, WICDecodeMetadataCacheOnDemand, &d); if (!r) r = IWICBitmapDecoder_GetFrame(d, 0, &fd); if (!r) r = IWICBitmapFrameDecode_GetSize(fd, &w, &h);
        if (!r) r = IWICImagingFactory_CreateFormatConverter(f, &c); if (!r) r = IWICFormatConverter_Initialize(c, (IWICBitmapSource*)fd, &GUID_WICPixelFormat32bppBGRA, 0, 0, 0, 0); for (i = 0; i < 64 * 48; i++) back[i] = 0; if (!r) r = IWICFormatConverter_CopyPixels(c, 0, 256, sizeof back, (BYTE*)back);
        for (i = wrong = 0; i < 64 * 48; i++) { int j; for (j = 0; j < 24; j += 8) { int q = (int)(px[i] >> j & 255) - (int)(back[i] >> j & 255); if (q > (k == 3 ? 24 : 0) || q < (k == 3 ? -24 : 0)) { wrong++; break; } } }
        wsprintfA(b + 200, "%s read: %u x %u, %u points differ", kn[k], w, h, wrong); ck(b + 200, !r && w == 64 && h == 48 && !wrong, r);
    }
end: ck("all", !bad, all); ExitProcess(bad);
}
