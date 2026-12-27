/* mfrtest.c - Media Foundation's source reader (REXSHIM batch 422, or the system's)
 * by the Retro Driver Consortium (initial development: ages2001) (RetroExtender test):  MFRTEST [-log FILE] FILE...
 * Reads every stream of every file to its end and tells the form, the length, the sum of what came; then jumps to the
 * middle; then the same with a callback.  WAVE files are compared with their own bytes. */
#define COBJMACROS
#define INITGUID
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mferror.h>
#include <stdio.h>
#include <string.h>
DEFINE_GUID(PD_DURATION, 0x6c990d33, 0xbb8e, 0x477a, 0x85, 0x98, 0x0d, 0x5d, 0x96, 0xfc, 0xd8, 0x8a);
DEFINE_GUID(ASYNC_CB, 0x1e3dbeac, 0xbb43, 0x4c35, 0xb5, 0x07, 0xcd, 0x64, 0x44, 0x64, 0xc9, 0x65);
static HRESULT (WINAPI *p_start)(ULONG, DWORD), (WINAPI *p_url)(LPCWSTR, IMFAttributes *, IMFSourceReader **), (WINAPI *p_type)(IMFMediaType **), (WINAPI *p_attr)(IMFAttributes **, UINT32), (WINAPI *p_wfx)(IMFMediaType *, WAVEFORMATEX **, UINT32 *, UINT32), (WINAPI *p_file)(int, int, int, LPCWSTR, IMFByteStream **), (WINAPI *p_bs)(IMFByteStream *, IMFAttributes *, IMFSourceReader **);
static const GUID none; static int bad, good;
static void ck(int ok, const char *w) { if (ok) good++; else { bad++; printf("  FAIL %s\n", w); } }
static FARPROC get(const char *dll, const char *fn) { HMODULE m = LoadLibraryA(getenv("MFR_SHIM") ? "REXSHIM.DLL" : dll); FARPROC p = m ? GetProcAddress(m, fn) : NULL; if (!p) { printf("%s %s: not there\n", dll, fn); exit(1); } return p; }
typedef struct { DWORD n, bytes, sum; LONGLONG first, last; } TOT;
static void add(TOT *t, IMFSample *s, LONGLONG ts, const BYTE *cmp, DWORD ncmp, int *diff) { IMFMediaBuffer *b = NULL; BYTE *p; DWORD n = 0, i; if (FAILED(IMFSample_ConvertToContiguousBuffer(s, &b))) { ck(0, "ConvertToContiguousBuffer"); return; } IMFMediaBuffer_Lock(b, &p, NULL, &n); if (cmp && (t->bytes + n > ncmp || memcmp(cmp + t->bytes, p, n))) (*diff)++; for (i = 0; i < n; i++) t->sum = t->sum * 31 + p[i]; IMFMediaBuffer_Unlock(b); IMFMediaBuffer_Release(b); if (!t->n) t->first = ts; t->last = ts; t->n++; t->bytes += n; }
/* the callback */
typedef struct { IMFSourceReaderCallbackVtbl *v; LONG ref; HANDLE ev; HRESULT hr; DWORD fl; TOT t; } CB;
static HRESULT STDMETHODCALLTYPE cq(IMFSourceReaderCallback *t, REFIID i, void **o) { if (IsEqualGUID(i, &IID_IUnknown) || IsEqualGUID(i, &IID_IMFSourceReaderCallback)) { InterlockedIncrement(&((CB *)t)->ref); *o = t; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static ULONG STDMETHODCALLTYPE ca(IMFSourceReaderCallback *t) { InterlockedIncrement(&((CB *)t)->ref); return 2; }
static ULONG STDMETHODCALLTYPE cr(IMFSourceReaderCallback *t) { InterlockedDecrement(&((CB *)t)->ref); return 1; }
static HRESULT STDMETHODCALLTYPE cs(IMFSourceReaderCallback *t, HRESULT hr, DWORD i, DWORD fl, LONGLONG ts, IMFSample *s) { CB *c = (CB *)t; int d = 0; (void)i; c->hr = hr; c->fl = fl; if (s) add(&c->t, s, ts, NULL, 0, &d); SetEvent(c->ev); return S_OK; }
static HRESULT STDMETHODCALLTYPE cf(IMFSourceReaderCallback *t, DWORD i) { (void)i; SetEvent(((CB *)t)->ev); return S_OK; }
static HRESULT STDMETHODCALLTYPE ce(IMFSourceReaderCallback *t, DWORD i, IMFMediaEvent *e) { (void)t; (void)i; (void)e; return S_OK; }
static IMFSourceReaderCallbackVtbl V = { cq, ca, cr, cs, cf, ce };
static BYTE *data_of(const char *f, DWORD *n)               /* the "data" part of a PCM WAVE file */
{
    HANDLE h = CreateFileA(f, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); DWORD z, got, i; BYTE *b; if (h == INVALID_HANDLE_VALUE) return NULL;
    z = GetFileSize(h, NULL); b = (BYTE *)malloc(z + 1); ReadFile(h, b, z, &got, NULL); CloseHandle(h); if (z < 44 || memcmp(b, "RIFF", 4) || *(WORD *)(b + 20) != 1) { free(b); return NULL; }
    for (i = 12; i + 8 < z; i += 8 + ((*(DWORD *)(b + i + 4) + 1) & ~1u)) if (!memcmp(b + i, "data", 4)) { *n = *(DWORD *)(b + i + 4); if (*n > z - i - 8) *n = z - i - 8; memmove(b, b + i + 8, *n); return b; }
    free(b); return NULL;
}
static HRESULT want(IMFSourceReader *r, DWORD i, const GUID *major, const GUID *sub) { IMFMediaType *t; HRESULT hr; p_type(&t); IMFMediaType_SetGUID(t, &MF_MT_MAJOR_TYPE, major); IMFMediaType_SetGUID(t, &MF_MT_SUBTYPE, sub); hr = IMFSourceReader_SetCurrentMediaType(r, i, NULL, t); IMFMediaType_Release(t); return hr; }
static void test(const char *f)
{
    WCHAR w[MAX_PATH]; IMFSourceReader *r = NULL; HRESULT hr; DWORD i, fl, act, ncmp = 0; LONGLONG ts; IMFSample *s; PROPVARIANT pv; BYTE *cmp; IMFMediaType *t; GUID mj, sb; IMFByteStream *bs; TOT all[4]; int k;
    printf("%s\n", f); MultiByteToWideChar(CP_ACP, 0, f, -1, w, MAX_PATH); hr = p_url(w, NULL, &r); if (FAILED(hr)) { printf("  error %08lX\n", hr); bad++; return; }
    memset(&pv, 0, sizeof pv); hr = IMFSourceReader_GetPresentationAttribute(r, MF_SOURCE_READER_MEDIASOURCE, &PD_DURATION, &pv); printf("  duration %lu ms\n", (ULONG)(pv.uhVal.QuadPart / 10000)); ck(hr == S_OK && pv.vt == VT_UI8, "MF_PD_DURATION"); cmp = data_of(f, &ncmp);
    for (i = 0; i < 4; i++) {
        int au, diff = 0; TOT *q = &all[i]; memset(q, 0, sizeof *q); hr = IMFSourceReader_GetNativeMediaType(r, i, 0, &t); if (hr == MF_E_INVALIDSTREAMNUMBER) break; if (FAILED(hr)) { ck(0, "GetNativeMediaType"); break; }
        IMFMediaType_GetGUID(t, &MF_MT_MAJOR_TYPE, &mj); IMFMediaType_GetGUID(t, &MF_MT_SUBTYPE, &sb); IMFMediaType_Release(t); au = IsEqualGUID(&mj, &MFMediaType_Audio); printf("  stream %lu: %s, kind %08lX", i, au ? "sound" : "pictures", sb.Data1);
        ck(IMFSourceReader_SetStreamSelection(r, MF_SOURCE_READER_ALL_STREAMS, FALSE) == S_OK && IMFSourceReader_SetStreamSelection(r, i, TRUE) == S_OK, "SetStreamSelection");
        hr = want(r, i, au ? &MFMediaType_Audio : &MFMediaType_Video, au ? &MFAudioFormat_PCM : &MFVideoFormat_RGB32); if (FAILED(hr)) { printf("\n"); ck(0, "SetCurrentMediaType"); continue; }
        ck(IMFSourceReader_GetCurrentMediaType(r, i, &t) == S_OK, "GetCurrentMediaType");
        if (au) { WAVEFORMATEX *x = NULL; UINT32 n; ck(p_wfx(t, &x, &n, 0) == S_OK && x && x->nBlockAlign == x->nChannels * x->wBitsPerSample / 8, "MFCreateWaveFormatExFromMFMediaType"); if (x) { printf(", %u channels, %lu Hz, %u bits", x->nChannels, x->nSamplesPerSec, x->wBitsPerSample); CoTaskMemFree(x); } }
        else { UINT64 z = 0; IMFMediaType_GetUINT64(t, &MF_MT_FRAME_SIZE, &z); printf(", %lu x %lu", (ULONG)(z >> 32), (ULONG)z); }
        IMFMediaType_Release(t);
        for (;;) { s = NULL; hr = IMFSourceReader_ReadSample(r, i, 0, &act, &fl, &ts, &s); if (FAILED(hr)) { ck(0, "ReadSample"); break; } if (fl & MF_SOURCE_READERF_ENDOFSTREAM) { ck(!s, "no sample at the end"); break; } if (!s) { ck(0, "a sample"); break; } ck(act == i, "the stream's number"); add(q, s, ts, au ? cmp : NULL, ncmp, &diff); IMFSample_Release(s); }
        printf("; %lu samples, %lu bytes, sum %08lX, times %ld - %ld ms\n", q->n, q->bytes, q->sum, (long)(q->first / 10000), (long)(q->last / 10000));
        if (cmp) { printf("  the file has %lu bytes, %d samples differ\n", ncmp, diff); ck(!diff && q->bytes == ncmp, "the bytes of the WAVE file"); }
        { PROPVARIANT p2; memset(&p2, 0, sizeof p2); p2.vt = VT_I8; p2.hVal.QuadPart = pv.uhVal.QuadPart / 2; ck(IMFSourceReader_SetCurrentPosition(r, &none, &p2) == S_OK, "SetCurrentPosition"); s = NULL; hr = IMFSourceReader_ReadSample(r, i, 0, &act, &fl, &ts, &s); printf("  from the middle: %ld ms\n", (long)(ts / 10000)); ck(hr == S_OK && s && ts >= p2.hVal.QuadPart - 15000000 && ts <= p2.hVal.QuadPart + 3000000, "a jump to the middle"); if (s) IMFSample_Release(s); p2.hVal.QuadPart = 0; IMFSourceReader_SetCurrentPosition(r, &none, &p2); }
    }
    ck(IMFSourceReader_Release(r) == 0, "the last reference");
    /* from a byte stream, with a callback; the first stream with sound, as float, one channel */
    if (FAILED(p_file(1, 0, 0, w, &bs))) { ck(0, "MFCreateFile"); return; }
    { CB c; IMFAttributes *a; memset(&c, 0, sizeof c); c.v = &V; c.ref = 1; c.ev = CreateEventA(NULL, FALSE, FALSE, NULL); p_attr(&a, 1); IMFAttributes_SetUnknown(a, &ASYNC_CB, (IUnknown *)&c); hr = p_bs(bs, a, &r); ck(hr == S_OK, "MFCreateSourceReaderFromByteStream"); IMFAttributes_Release(a); IMFByteStream_Release(bs); if (FAILED(hr)) return;
      IMFSourceReader_SetStreamSelection(r, MF_SOURCE_READER_ALL_STREAMS, FALSE); if (IMFSourceReader_SetStreamSelection(r, MF_SOURCE_READER_FIRST_AUDIO_STREAM, TRUE) == S_OK) {
        p_type(&t); IMFMediaType_SetGUID(t, &MF_MT_MAJOR_TYPE, &MFMediaType_Audio); IMFMediaType_SetGUID(t, &MF_MT_SUBTYPE, &MFAudioFormat_Float); IMFMediaType_SetUINT32(t, &MF_MT_AUDIO_NUM_CHANNELS, 1); ck(IMFSourceReader_SetCurrentMediaType(r, MF_SOURCE_READER_FIRST_AUDIO_STREAM, NULL, t) == S_OK, "float, one channel"); IMFMediaType_Release(t);
        for (k = 0; k < 100000; k++) { hr = IMFSourceReader_ReadSample(r, MF_SOURCE_READER_FIRST_AUDIO_STREAM, 0, NULL, NULL, NULL, NULL); if (FAILED(hr)) { ck(0, "ReadSample with a callback"); break; } if (WaitForSingleObject(c.ev, 20000)) { ck(0, "the callback"); break; } if (FAILED(c.hr) || (c.fl & 3)) break; }
        printf("  callback, float, one channel: %lu samples, %lu bytes, sum %08lX\n", c.t.n, c.t.bytes, c.t.sum); ck(c.hr == S_OK && (c.fl & 2) && c.t.n, "the end by the callback"); }
      IMFSourceReader_Release(r); for (k = 0; k < 100 && c.ref != 1; k++) Sleep(20); ck(c.ref == 1, "the callback is let go of"); }      /* (the reader's thread may still be on its way out) */
}
int main(int c, char **a)
{
    int i = 1; if (c > 2 && !strcmp(a[1], "-log")) { freopen(a[2], "w", stdout); i = 3; }
    *(FARPROC *)&p_start = get("MFPLAT.DLL", "MFStartup"); *(FARPROC *)&p_url = get("MFREADWRITE.DLL", "MFCreateSourceReaderFromURL"); *(FARPROC *)&p_bs = get("MFREADWRITE.DLL", "MFCreateSourceReaderFromByteStream"); *(FARPROC *)&p_type = get("MFPLAT.DLL", "MFCreateMediaType"); *(FARPROC *)&p_attr = get("MFPLAT.DLL", "MFCreateAttributes"); *(FARPROC *)&p_wfx = get("MFPLAT.DLL", "MFCreateWaveFormatExFromMFMediaType"); *(FARPROC *)&p_file = get("MFPLAT.DLL", "MFCreateFile");
    CoInitialize(NULL); ck(p_start(MF_VERSION, 0) == S_OK, "MFStartup"); for (; i < c; i++) test(a[i]); printf("%d right, %d wrong\n", good, bad); return bad;
}
