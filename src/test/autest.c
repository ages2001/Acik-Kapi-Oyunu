/*
 * autest.c - RetroExtender probe: Core Audio (MMDevAPI / WASAPI)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * AUTEST output-file [DLL] [SECONDS]
 *
 * Creates CLSID_MMDeviceEnumerator through CoCreateInstance of the DLL named
 * (REXSHIM.DLL) or OLE32, lists the render and capture endpoints with their
 * ids and names, and on the default render endpoint: the mix format, the
 * device period, an event-driven shared stream that plays a 440 Hz tone for
 * the seconds given (default 2), with the number of events, the padding and
 * the clock position each half second; then the capture endpoint the same
 * way (frames received).  Writes every HRESULT.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

typedef HRESULT (WINAPI *P_CCI)(REFCLSID, LPUNKNOWN, DWORD, REFIID, LPVOID *);
typedef HRESULT (WINAPI *P_CI)(LPVOID);
static FILE *out;
static void (WINAPI *tmfree)(void *);
static const GUID CLSID_E = { 0xBCDE0395, 0xE52F, 0x467C, { 0x8E,0x3D,0xC4,0x57,0x92,0x91,0x69,0x2E } };
static const GUID IID_E   = { 0xA95664D2, 0x9614, 0x4F35, { 0xA7,0x46,0xDE,0x8D,0xB6,0x36,0x17,0xE6 } };
static const GUID IID_AC  = { 0x1CB9AD4C, 0xDBFA, 0x4C32, { 0xB1,0x78,0xC2,0xF5,0x68,0xA7,0x03,0xB2 } };
static const GUID IID_RC  = { 0xF294ACFC, 0x3146, 0x4483, { 0xA7,0xBF,0xAD,0xDC,0xA7,0xC2,0x60,0xE2 } };
static const GUID IID_CC  = { 0xC8ADBD64, 0xE71E, 0x48A0, { 0xA4,0xDE,0x18,0x5C,0x39,0x5C,0xD3,0x17 } };
static const GUID IID_CK  = { 0xCD63314F, 0x3FBA, 0x4A1B, { 0x81,0x2C,0xEF,0x96,0x35,0x87,0x28,0xE7 } };
static const struct { GUID g; DWORD pid; } PK_NAME = { { 0xA45C254E, 0xDF1C, 0x4EFD, { 0x80,0x20,0x67,0xD1,0x46,0xA8,0x50,0xE0 } }, 14 };

/* a COM call by vtable slot */
#define VT(o) (*(void ***)(o))
typedef HRESULT (WINAPI *M0)(void *);
typedef HRESULT (WINAPI *M1)(void *, void *);
typedef HRESULT (WINAPI *M2)(void *, void *, void *);
typedef HRESULT (WINAPI *M3)(void *, void *, void *, void *);
#define CALL0(o, i) ((M0)VT(o)[i])(o)
#define CALL1(o, i, a) ((M1)VT(o)[i])(o, (void *)(a))
#define CALL2(o, i, a, b) ((M2)VT(o)[i])(o, (void *)(a), (void *)(b))
#define CALL3(o, i, a, b, c) ((M3)VT(o)[i])(o, (void *)(a), (void *)(b), (void *)(c))
typedef HRESULT (WINAPI *P_ENUM)(void *, int, DWORD, void **);
typedef HRESULT (WINAPI *P_DEF)(void *, int, int, void **);
typedef HRESULT (WINAPI *P_ACT)(void *, const GUID *, DWORD, void *, void **);
typedef HRESULT (WINAPI *P_INIT)(void *, int, DWORD, LONGLONG, LONGLONG, const WAVEFORMATEX *, const GUID *);
typedef HRESULT (WINAPI *P_GETB)(void *, UINT32, BYTE **);
typedef HRESULT (WINAPI *P_RELB)(void *, UINT32, DWORD);
typedef HRESULT (WINAPI *P_CGET)(void *, BYTE **, UINT32 *, DWORD *, ULONGLONG *, ULONGLONG *);
typedef HRESULT (WINAPI *P_CREL)(void *, UINT32);
typedef HRESULT (WINAPI *P_GV)(void *, const void *, void *);
typedef HRESULT (WINAPI *P_PER)(void *, LONGLONG *, LONGLONG *);
typedef HRESULT (WINAPI *P_U64)(void *, ULONGLONG *);
typedef HRESULT (WINAPI *P_POS)(void *, ULONGLONG *, ULONGLONG *);

static void ws(const WCHAR *s) { if (!s) { fprintf(out, "(null)"); return; } while (*s) { fputc(*s < 128 ? (char)*s : '?', out); s++; } }

static void list(void *en, int flow)
{
    void *col = NULL; UINT n = 0, i; HRESULT hr;
    hr = ((P_ENUM)VT(en)[3])(en, flow, 1, &col);
    if (hr < 0) { fprintf(out, "EnumAudioEndpoints(%d): 0x%08lx\n", flow, hr); return; }
    CALL1(col, 3, &n);
    fprintf(out, "%s endpoints: %u\n", flow ? "capture" : "render", n);
    for (i = 0; i < n; i++) {
        void *dev = NULL, *ps = NULL; WCHAR *id = NULL; BYTE pv[24];
        if (((HRESULT (WINAPI *)(void *, UINT, void **))VT(col)[4])(col, i, &dev) < 0) continue;
        CALL1(dev, 5, &id);
        fprintf(out, "  [%u] id ", i); ws(id);
        if (CALL2(dev, 4, 0, &ps) >= 0) {
            memset(pv, 0, sizeof pv);
            if (((P_GV)VT(ps)[5])(ps, &PK_NAME, pv) >= 0 && *(WORD *)pv == 31) { fprintf(out, " name \""); ws(*(WCHAR **)(pv + 8)); fprintf(out, "\""); }
            CALL0(ps, 2);
        }
        fprintf(out, "\n");
        CALL0(dev, 2);
    }
    CALL0(col, 2);
}
static void stream(void *en, int flow, int secs)
{
    void *dev = NULL, *ac = NULL, *svc = NULL, *clk = NULL; WAVEFORMATEX *mix = NULL; HRESULT hr;
    LONGLONG def = 0, mn = 0; UINT32 buf = 0, pad = 0; HANDLE ev; int half, events = 0; ULONGLONG freq = 0, pos = 0, qpc = 0;
    double ph = 0.0; UINT32 got = 0;
    hr = ((P_DEF)VT(en)[4])(en, flow, 0, &dev);
    fprintf(out, "-- GetDefaultAudioEndpoint(%s): 0x%08lx\n", flow ? "capture" : "render", hr);
    if (hr < 0) return;
    hr = ((P_ACT)VT(dev)[3])(dev, &IID_AC, 0x17, NULL, &ac);
    fprintf(out, "Activate(IAudioClient): 0x%08lx\n", hr);
    if (hr < 0) { CALL0(dev, 2); return; }
    hr = CALL1(ac, 8, &mix);
    fprintf(out, "GetMixFormat: 0x%08lx", hr);
    if (hr >= 0) fprintf(out, " tag 0x%x ch %u rate %lu bits %u align %u cb %u", mix->wFormatTag, mix->nChannels, mix->nSamplesPerSec, mix->wBitsPerSample, mix->nBlockAlign, mix->cbSize);
    fprintf(out, "\n");
    if (hr < 0) goto done;
    hr = ((P_PER)VT(ac)[9])(ac, &def, &mn);
    fprintf(out, "GetDevicePeriod: 0x%08lx default %lu min %lu (100 ns)\n", hr, (unsigned long)def, (unsigned long)mn);
    hr = ((P_INIT)VT(ac)[3])(ac, 0, 0x40000 /* EVENTCALLBACK */, 0, 0, mix, NULL);
    fprintf(out, "Initialize(shared, event): 0x%08lx\n", hr);
    if (hr < 0) goto done;
    CALL1(ac, 4, &buf);
    fprintf(out, "GetBufferSize: %u frames\n", buf);
    ev = CreateEventA(NULL, FALSE, FALSE, NULL);
    fprintf(out, "SetEventHandle: 0x%08lx\n", CALL1(ac, 13, ev));
    hr = CALL2(ac, 14, flow ? &IID_CC : &IID_RC, &svc);
    fprintf(out, "GetService(%s): 0x%08lx\n", flow ? "capture" : "render", hr);
    CALL2(ac, 14, &IID_CK, &clk);
    if (clk) ((P_U64)VT(clk)[3])(clk, &freq);
    fprintf(out, "clock frequency %lu\n", (unsigned long)freq);
    if (hr < 0) goto done;
    fprintf(out, "Start: 0x%08lx\n", CALL0(ac, 10));
    for (half = 0; half < secs * 2; half++) {
        DWORD t0 = GetTickCount();
        while (GetTickCount() - t0 < 500) {
            if (WaitForSingleObject(ev, 200) != WAIT_OBJECT_0) continue;
            events++;
            if (!flow) {
                UINT32 n, k; BYTE *d = NULL; float *f;
                CALL1(ac, 6, &pad);
                n = buf - pad;
                if (!n || ((P_GETB)VT(svc)[3])(svc, n, &d) < 0) continue;
                f = (float *)d;
                for (k = 0; k < n * mix->nChannels; k += mix->nChannels) {
                    int c; float v = (float)(0.2 * (ph < 0.5 ? 1.0 : -1.0));
                    ph += 440.0 / mix->nSamplesPerSec; if (ph >= 1.0) ph -= 1.0;
                    for (c = 0; c < mix->nChannels; c++) f[k + c] = v;
                }
                ((P_RELB)VT(svc)[4])(svc, n, 0);
            } else {
                BYTE *d; UINT32 n; DWORD fl;
                while (((P_CGET)VT(svc)[3])(svc, &d, &n, &fl, NULL, NULL) == 0 && n) { got += n; ((P_CREL)VT(svc)[4])(svc, n); }
            }
        }
        CALL1(ac, 6, &pad);
        if (clk) ((P_POS)VT(clk)[4])(clk, &pos, &qpc);
        fprintf(out, "  %d.%d s: events %d padding %u position %lu%s\n", half / 2, (half & 1) * 5, events, pad, (unsigned long)pos, flow ? "" : " bytes");
        if (flow) fprintf(out, "  frames captured %u\n", got);
    }
    fprintf(out, "Stop: 0x%08lx\n", CALL0(ac, 11));
    fprintf(out, "Reset: 0x%08lx\n", CALL0(ac, 12));
done:
    if (clk) CALL0(clk, 2);
    if (svc) CALL0(svc, 2);
    if (mix && tmfree) tmfree(mix);
    CALL0(ac, 2);
    CALL0(dev, 2);
}
int main(int argc, char **argv)
{
    HMODULE m; P_CCI cci; P_CI ci; void *en = NULL; HRESULT hr; int secs = argc > 3 ? atoi(argv[3]) : 2;
    if (argc < 2) { printf("AUTEST output-file [DLL] [SECONDS]\n"); return 2; }
    out = fopen(argv[1], "w");
    if (!out) return 2;
    m = LoadLibraryA(argc > 2 ? argv[2] : "OLE32.DLL");
    cci = m ? (P_CCI)GetProcAddress(m, "CoCreateInstance") : NULL;
    ci = m ? (P_CI)GetProcAddress(m, "CoInitialize") : NULL;
    tmfree = m ? (void (WINAPI *)(void *))GetProcAddress(m, "CoTaskMemFree") : NULL;
    fprintf(out, "AUTEST host 0x%08lx from %s: %s\n", (unsigned long)GetVersion(), argc > 2 ? argv[2] : "OLE32", cci ? "found" : "missing");
    if (!cci) { fclose(out); return 1; }
    if (ci) ci(NULL);
    hr = cci(&CLSID_E, NULL, 1, &IID_E, &en);
    fprintf(out, "CoCreateInstance(MMDeviceEnumerator): 0x%08lx\n", hr);
    if (hr >= 0) {
        list(en, 0);
        list(en, 1);
        stream(en, 0, secs);
        stream(en, 1, secs);
        CALL0(en, 2);
    }
    fprintf(out, "done\n");
    fclose(out);
    return 0;
}
