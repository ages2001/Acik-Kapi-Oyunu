/*
 * wmtest.c - WMTEST: a Windows Media file read the way a game plays the
 *            player's own music (WMVCORE.DLL)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   WMTEST FILE [/log:FILE] [/out:FILE.WAV] [/play] [/rate:HZ] [/ch:N] [/bits:N]
 *               [/from:MS] [/len:MS] [/async] [/clock] [/pause] [/packed]
 *
 * The program imports WMCreateSyncReader and WMCreateReader, opens the file,
 * finds the output with the sound, asks for PCM in the form wanted, and reads
 * sample after sample:
 *
 *   (nothing)  IWMSyncReader: GetNextSample as fast as it goes
 *   /async     IWMReader with callbacks: samples come at their time
 *   /clock     the same, with the program's own clock (DeliverTime): as fast as it goes
 *   /pause     (/async) after a second a pause of a second
 *   /play      the sound goes to the sound card (waveOut)
 *   /out:      ... and into a WAV file, to be compared with another decoder's
 *   /packed    the samples as they are in the file (no sound then)
 *
 * The log has the results of the calls, what the file says of itself, and the
 * times of the samples.  Exit code: 0 the file came to its end, 1 not.
 */
#include <windows.h>
#include <mmsystem.h>
#include <objbase.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef unsigned __int64 QW;
#define M(ret, name, args) ret (STDMETHODCALLTYPE *name) args
#define UNK M(HRESULT, QueryInterface, (void *, REFIID, void **)); M(ULONG, AddRef, (void *)); M(ULONG, Release, (void *))
#define NOP(n) void *n
typedef struct { GUID majortype, subtype; BOOL fixed, temporal; ULONG size; GUID formattype; IUnknown *unk; ULONG cb; BYTE *fmt; } WMT;
typedef struct { UNK; M(HRESULT, GetType, (void *, GUID *)); M(HRESULT, GetMediaType, (void *, WMT *, DWORD *)); M(HRESULT, SetMediaType, (void *, WMT *)); } PropsV;
typedef struct { const PropsV *v; } Props;
typedef struct { UNK; M(HRESULT, GetLength, (void *, DWORD *)); NOP(SetLength); NOP(GetMaxLength); NOP(GetBuffer); M(HRESULT, GetBufferAndLength, (void *, BYTE **, DWORD *)); } BufV;
typedef struct { const BufV *v; } Buf;
typedef struct { UNK; M(HRESULT, GetAttributeCount, (void *, WORD, WORD *)); M(HRESULT, GetAttributeByIndex, (void *, WORD, WORD *, WCHAR *, WORD *, int *, BYTE *, WORD *));
                 M(HRESULT, GetAttributeByName, (void *, WORD *, const WCHAR *, int *, BYTE *, WORD *)); } InfoV;
typedef struct { const InfoV *v; } Info;
typedef struct
{
    UNK; M(HRESULT, Open, (void *, const WCHAR *)); M(HRESULT, Close, (void *)); M(HRESULT, SetRange, (void *, QW, __int64)); NOP(SetRangeByFrame);
    M(HRESULT, GetNextSample, (void *, WORD, Buf **, QW *, QW *, DWORD *, DWORD *, WORD *)); M(HRESULT, SetStreamsSelected, (void *, WORD, WORD *, int *)); NOP(GetStreamSelected);
    M(HRESULT, SetReadStreamSamples, (void *, WORD, BOOL)); NOP(GetReadStreamSamples); NOP(GetOutputSetting); NOP(SetOutputSetting); M(HRESULT, GetOutputCount, (void *, DWORD *));
    M(HRESULT, GetOutputProps, (void *, DWORD, Props **)); M(HRESULT, SetOutputProps, (void *, DWORD, Props *)); M(HRESULT, GetOutputFormatCount, (void *, DWORD, DWORD *));
    M(HRESULT, GetOutputFormat, (void *, DWORD, DWORD, Props **)); NOP(GetOutputNumberForStream); M(HRESULT, GetStreamNumberForOutput, (void *, DWORD, WORD *)); M(HRESULT, GetMaxOutputSampleSize, (void *, DWORD, DWORD *));
} SyncV;
typedef struct { const SyncV *v; } Sync;
typedef struct
{
    UNK; M(HRESULT, Open, (void *, const WCHAR *, void *, void *)); M(HRESULT, Close, (void *)); M(HRESULT, GetOutputCount, (void *, DWORD *)); M(HRESULT, GetOutputProps, (void *, DWORD, Props **));
    M(HRESULT, SetOutputProps, (void *, DWORD, Props *)); NOP(GetOutputFormatCount); NOP(GetOutputFormat); M(HRESULT, Start, (void *, QW, QW, float, void *)); M(HRESULT, Stop, (void *));
    M(HRESULT, Pause, (void *)); M(HRESULT, Resume, (void *));
} ReaderV;
typedef struct { const ReaderV *v; } Reader;
typedef struct { UNK; M(HRESULT, SetUserProvidedClock, (void *, BOOL)); NOP(GetUserProvidedClock); M(HRESULT, DeliverTime, (void *, QW)); } AdvV;
typedef struct { const AdvV *v; } Adv;
HRESULT WINAPI WMCreateSyncReader(IUnknown *cert, DWORD rights, Sync **out);
HRESULT WINAPI WMCreateReader(IUnknown *cert, DWORD rights, Reader **out);

static const GUID iid_unknown = {0, 0, 0, {0xc0, 0, 0, 0, 0, 0, 0, 0x46}};
static const GUID iid_info = {0x96406bda, 0x2b2b, 0x11d3, {0xb3, 0x6b, 0x00, 0xc0, 0x4f, 0x61, 0x08, 0xff}};
static const GUID iid_callback = {0x96406bd8, 0x2b2b, 0x11d3, {0xb3, 0x6b, 0x00, 0xc0, 0x4f, 0x61, 0x08, 0xff}};
static const GUID iid_status = {0x6d7cdc70, 0x9888, 0x11d3, {0x8e, 0xdc, 0x00, 0xc0, 0x4f, 0x61, 0x09, 0xcf}};
static const GUID iid_adv = {0x96406bea, 0x2b2b, 0x11d3, {0xb3, 0x6b, 0x00, 0xc0, 0x4f, 0x61, 0x08, 0xff}};
static const GUID mt_audio = {0x73647561, 0x0000, 0x0010, {0x80, 0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71}};
static const GUID sub_pcm = {0x00000001, 0x0000, 0x0010, {0x80, 0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71}};
static const GUID fmt_wave = {0x05589f81, 0xc356, 0x11ce, {0xbf, 0x01, 0x00, 0xaa, 0x00, 0x55, 0x59, 0x5a}};

static FILE *g_log, *g_wav; static DWORD g_t0, g_bytes, g_n, g_first = ~0ul, g_last; static WAVEFORMATEX g_f; static HWAVEOUT g_out; static WAVEHDR g_h[8]; static int g_ho; static DWORD g_audio;
static void say(const char *f, ...)
{
    char b[900]; va_list a; int n = sprintf(b, "%7lu ", GetTickCount() - g_t0);
    va_start(a, f); _vsnprintf(b + n, sizeof b - n - 2, f, a); va_end(a); b[sizeof b - 2] = 0;
    printf("%s\n", b); fflush(stdout);
    if (g_log) { fprintf(g_log, "%s\n", b); fflush(g_log); }
}
static HRESULT chk(const char *what, HRESULT hr) { say("%-34s %08lX", what, hr); return hr; }
static const char *opt(int c, char **v, const char *n)
{
    int i, k = strlen(n);
    for (i = 2; i < c; i++) if (v[i][0] == '/' && !_strnicmp(v[i] + 1, n, k) && (!v[i][k + 1] || v[i][k + 1] == ':')) return v[i][k + 1] ? v[i] + k + 2 : "";
    return NULL;
}
static DWORD ms(QW t) { return (DWORD)(t / 10000); }

/* ---- the sound: a WAV file, the sound card */
static void wav_head(void)
{
    DWORD d; WORD w; if (!g_wav) return;
    fseek(g_wav, 0, SEEK_SET); fwrite("RIFF", 4, 1, g_wav); d = g_bytes + 36; fwrite(&d, 4, 1, g_wav); fwrite("WAVEfmt ", 8, 1, g_wav); d = 16; fwrite(&d, 4, 1, g_wav);
    w = 1; fwrite(&w, 2, 1, g_wav); fwrite(&g_f.nChannels, 2, 1, g_wav); fwrite(&g_f.nSamplesPerSec, 4, 1, g_wav); fwrite(&g_f.nAvgBytesPerSec, 4, 1, g_wav);
    fwrite(&g_f.nBlockAlign, 2, 1, g_wav); fwrite(&g_f.wBitsPerSample, 2, 1, g_wav); fwrite("data", 4, 1, g_wav); fwrite(&g_bytes, 4, 1, g_wav);
}
static void sound(const BYTE *b, DWORD n)
{
    WAVEHDR *h = &g_h[g_ho];
    if (g_wav) fwrite(b, n, 1, g_wav);
    g_bytes += n;
    if (!g_out) return;
    while (h->dwFlags && !(h->dwFlags & WHDR_DONE)) Sleep(5);
    if (h->dwFlags) { waveOutUnprepareHeader(g_out, h, sizeof *h); free(h->lpData); }
    memset(h, 0, sizeof *h); h->lpData = malloc(n); memcpy(h->lpData, b, n); h->dwBufferLength = n;
    waveOutPrepareHeader(g_out, h, sizeof *h); waveOutWrite(g_out, h, sizeof *h);
    g_ho = (g_ho + 1) & 7;
}
static void sound_end(void)
{
    int i;
    wav_head(); if (g_wav) fclose(g_wav);
    if (!g_out) return;
    for (i = 0; i < 8; i++) while (g_h[i].dwFlags && !(g_h[i].dwFlags & WHDR_DONE)) Sleep(5);
    waveOutReset(g_out);
    for (i = 0; i < 8; i++) if (g_h[i].dwFlags) { waveOutUnprepareHeader(g_out, &g_h[i], sizeof g_h[i]); free(g_h[i].lpData); }
    waveOutClose(g_out);
}
static void sample(DWORD output, QW t, QW d, DWORD flags, Buf *s)
{
    BYTE *b; DWORD n = 0, l = 0; HRESULT hr = s->v->GetBufferAndLength(s, &b, &n);
    if (FAILED(s->v->GetLength(s, &l)) || l != n) say("GetLength says %lu, GetBufferAndLength %lu", l, n);
    if (FAILED(hr)) { say("GetBufferAndLength %08lX", hr); return; }
    if (g_n < 4 || !(g_n % 100)) say("sample %lu: output %lu, %lu ms + %lu, %lu bytes, flags %lX", g_n, output, ms(t), ms(d), n, flags);
    if (g_first == ~0ul) g_first = ms(t);
    g_last = ms(t + d); g_n++;
    if (output == g_audio) sound(b, n);
}

/* ---- the callback of the asynchronous reader */
static HANDLE g_ev; static Adv *g_adv; static volatile LONG g_state[16];
typedef struct { UNK; M(HRESULT, OnStatus, (void *, int, HRESULT, int, BYTE *, void *)); M(HRESULT, OnSample, (void *, DWORD, QW, QW, DWORD, Buf *, void *)); } CbV;
static HRESULT STDMETHODCALLTYPE cb_qi(void *t, REFIID iid, void **out)
{
    if (!memcmp(iid, &iid_unknown, 16) || !memcmp(iid, &iid_callback, 16) || !memcmp(iid, &iid_status, 16)) { *out = t; return S_OK; }
    *out = NULL; return E_NOINTERFACE;
}
static ULONG STDMETHODCALLTYPE cb_ref(void *t) { t = t; return 2; }
static HRESULT STDMETHODCALLTYPE cb_status(void *t, int st, HRESULT hr, int type, BYTE *v, void *ctx)
{
    static const char *const n[] = {"ERROR", "OPENED", "BUFFERING_START", "BUFFERING_STOP", "EOF", "END_OF_SEGMENT", "END_OF_STREAMING", "LOCATING", "CONNECTING", "NO_RIGHTS", "MISSING_CODEC", "STARTED", "STOPPED", "CLOSED"};
    t = t; type = type; v = v; ctx = ctx;
    say("status %s %08lX", st >= 0 && st < 14 ? n[st] : "?", hr);
    if (st >= 0 && st < 16) g_state[st] = 1;
    if (st == 11 && g_adv && SUCCEEDED(hr)) chk("DeliverTime(all)", g_adv->v->DeliverTime(g_adv, (QW)36000 * 10000000));
    SetEvent(g_ev);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE cb_sample(void *t, DWORD output, QW time, QW d, DWORD flags, Buf *s, void *ctx) { t = t; ctx = ctx; sample(output, time, d, flags, s); return S_OK; }
static const CbV cb_v = {cb_qi, cb_ref, cb_ref, cb_status, cb_sample};
static const CbV *g_cb = &cb_v;
static int wait_state(int st, DWORD limit) { DWORD t = GetTickCount(); while (!g_state[st] && GetTickCount() - t < limit) WaitForSingleObject(g_ev, 100); return g_state[st]; }

static void attributes(Info *in)
{
    WORD n = 0, i, s, nl, vl; WCHAR name[80]; char a[80], v[400]; union { BYTE b[512]; WCHAR w[256]; DWORD d; QW q; } u; int type; HRESULT hr;
    chk("GetAttributeCount", in->v->GetAttributeCount(in, 0, &n)); say("  %u attributes", n);
    for (i = 0; i < n; i++) {
        s = 0; nl = 80; vl = sizeof u; type = -1; memset(&u, 0, sizeof u);
        hr = in->v->GetAttributeByIndex(in, i, &s, name, &nl, &type, u.b, &vl);
        if (FAILED(hr)) { say("  %u: %08lX", i, hr); continue; }
        WideCharToMultiByte(CP_ACP, 0, name, -1, a, sizeof a, NULL, NULL);
        if (type == 1) WideCharToMultiByte(CP_ACP, 0, u.w, -1, v, sizeof v, NULL, NULL); else if (type == 4) sprintf(v, "%lu:%08lX", (DWORD)(u.q >> 32), (DWORD)u.q); else sprintf(v, "%lu", u.d);
        say("  %-20s %s", a, v);
    }
    s = 0; vl = 8; hr = in->v->GetAttributeByName(in, &s, L"Duration", &type, u.b, &vl); say("Duration %08lX: %lu ms", hr, ms(u.q));
}
/* the output with the sound, and what it is to give */
static int choose(int c, char **v, DWORD n, HRESULT (STDMETHODCALLTYPE *get)(void *, DWORD, Props **), HRESULT (STDMETHODCALLTYPE *set)(void *, DWORD, Props *), void *r)
{
    BYTE b[1024]; WMT *mt = (WMT *)b; DWORD i, k; Props *p; WAVEFORMATEX *w; const char *o; HRESULT hr; int found = 0;
    for (i = 0; i < n; i++) {
        if (FAILED(chk("GetOutputProps", get(r, i, &p)))) continue;
        k = sizeof b; hr = p->v->GetMediaType(p, mt, &k);
        if (SUCCEEDED(hr) && !memcmp(&mt->majortype, &mt_audio, 16)) {
            w = (WAVEFORMATEX *)mt->fmt; g_audio = i; found = 1; memcpy(&g_f, w, sizeof g_f - 2); g_f.cbSize = 0;
            say("output %lu: sound, tag %u, %u channels, %lu Hz, %u bits", i, w->wFormatTag, w->nChannels, w->nSamplesPerSec, w->wBitsPerSample);
            if ((o = opt(c, v, "rate")) != NULL) g_f.nSamplesPerSec = atol(o);
            if ((o = opt(c, v, "ch")) != NULL) g_f.nChannels = (WORD)atoi(o);
            if ((o = opt(c, v, "bits")) != NULL) g_f.wBitsPerSample = (WORD)atoi(o);
            g_f.wFormatTag = 1; g_f.nBlockAlign = (WORD)(g_f.nChannels * g_f.wBitsPerSample / 8); g_f.nAvgBytesPerSec = g_f.nSamplesPerSec * g_f.nBlockAlign;
            memset(mt, 0, sizeof *mt); mt->majortype = mt_audio; mt->subtype = sub_pcm; mt->formattype = fmt_wave; mt->fixed = TRUE; mt->size = g_f.nBlockAlign; mt->cb = sizeof g_f; mt->fmt = (BYTE *)&g_f;
            chk("SetMediaType", p->v->SetMediaType(p, mt)); chk("SetOutputProps", set(r, i, p));
            say("  wanted: %u channels, %lu Hz, %u bits", g_f.nChannels, g_f.nSamplesPerSec, g_f.wBitsPerSample);
        } else say("output %lu: not sound (%08lX), %08lX", i, hr, mt->subtype.Data1);
        p->v->Release(p);
    }
    return found;
}

int main(int argc, char **argv)
{
    WCHAR wf[MAX_PATH]; const char *o; HRESULT hr; DWORD n = 0, from = 0, len = 0, t; int ok = 0;
    if (argc < 2) { puts("WMTEST FILE [/log:FILE] [/out:FILE.WAV] [/play] [/rate:HZ] [/ch:N] [/bits:N] [/from:MS] [/len:MS] [/async] [/clock] [/pause] [/packed]"); return 2; }
    g_t0 = GetTickCount(); o = opt(argc, argv, "log"); g_log = fopen(o ? o : "WMTEST.LOG", "w");
    if ((o = opt(argc, argv, "from")) != NULL) from = atol(o);
    if ((o = opt(argc, argv, "len")) != NULL) len = atol(o);
    MultiByteToWideChar(CP_ACP, 0, argv[1], -1, wf, MAX_PATH);
    say("WMTEST %s, Windows %u.%02u%s", argv[1], LOBYTE(LOWORD(GetVersion())), HIBYTE(LOWORD(GetVersion())), GetVersion() & 0x80000000UL ? "" : " NT");
    chk("CoInitialize", CoInitialize(NULL));
    if ((o = opt(argc, argv, "out")) != NULL && (g_wav = fopen(o, "wb")) != NULL) wav_head();
    if (!opt(argc, argv, "async") && !opt(argc, argv, "clock")) {
        Sync *r = NULL; Info *in; Buf *s; QW pts, d; DWORD fl, out, size = 0; WORD st, sts[1]; int off = 0;
        if (FAILED(chk("WMCreateSyncReader", WMCreateSyncReader(NULL, 0, &r)))) return 1;
        if (FAILED(chk("Open", r->v->Open(r, wf)))) return 1;
        if (SUCCEEDED(chk("IWMHeaderInfo", r->v->QueryInterface(r, &iid_info, (void **)&in)))) { attributes(in); in->v->Release(in); }
        chk("GetOutputCount", r->v->GetOutputCount(r, &n));
        if (!choose(argc, argv, n, r->v->GetOutputProps, r->v->SetOutputProps, r)) say("no sound in it");
        chk("GetMaxOutputSampleSize", r->v->GetMaxOutputSampleSize(r, g_audio, &size)); say("  %lu bytes", size);
        chk("GetStreamNumberForOutput", r->v->GetStreamNumberForOutput(r, g_audio, &st)); say("  stream %u", st);
        for (out = 0; out < n; out++) if (out != g_audio && SUCCEEDED(r->v->GetStreamNumberForOutput(r, out, sts))) chk("SetStreamsSelected(the others off)", r->v->SetStreamsSelected(r, 1, sts, &off));
        if (opt(argc, argv, "packed")) chk("SetReadStreamSamples", r->v->SetReadStreamSamples(r, st, TRUE)), g_audio = ~0ul;
        chk("SetRange", r->v->SetRange(r, (QW)from * 10000, (__int64)len * 10000));
        if (opt(argc, argv, "play") && g_audio != ~0ul) say("waveOutOpen %u", waveOutOpen(&g_out, WAVE_MAPPER, &g_f, 0, 0, 0));
        t = GetTickCount();
        while ((hr = r->v->GetNextSample(r, st, &s, &pts, &d, &fl, &out, NULL)) == S_OK) { sample(out, pts, d, fl, s); s->v->Release(s); }
        chk("GetNextSample at the end", hr); ok = hr == (HRESULT)0xC00D0BCFL;        /* NS_E_NO_MORE_SAMPLES */
        say("%lu samples, %lu bytes, from %lu to %lu ms, in %lu ms", g_n, g_bytes, g_first, g_last, GetTickCount() - t);
        sound_end();
        chk("Close", r->v->Close(r)); say("references left: %lu", r->v->Release(r));
    } else {
        Reader *r = NULL; Info *in; int clock = opt(argc, argv, "clock") != NULL;
        g_ev = CreateEvent(NULL, FALSE, FALSE, NULL);
        if (FAILED(chk("WMCreateReader", WMCreateReader(NULL, 0, &r)))) return 1;
        if (FAILED(chk("Open", r->v->Open(r, wf, &g_cb, (void *)1)))) return 1;
        if (!wait_state(1, 10000)) { say("no OPENED"); return 1; }
        if (SUCCEEDED(chk("IWMHeaderInfo", r->v->QueryInterface(r, &iid_info, (void **)&in)))) { attributes(in); in->v->Release(in); }
        chk("GetOutputCount", r->v->GetOutputCount(r, &n));
        if (!choose(argc, argv, n, r->v->GetOutputProps, r->v->SetOutputProps, r)) say("no sound in it");
        if (opt(argc, argv, "play")) say("waveOutOpen %u", waveOutOpen(&g_out, WAVE_MAPPER, &g_f, 0, 0, 0));
        if (clock && SUCCEEDED(chk("IWMReaderAdvanced", r->v->QueryInterface(r, &iid_adv, (void **)&g_adv)))) chk("SetUserProvidedClock", g_adv->v->SetUserProvidedClock(g_adv, TRUE));
        t = GetTickCount();
        chk("Start", r->v->Start(r, (QW)from * 10000, (QW)len * 10000, 1.0f, (void *)2));
        if (opt(argc, argv, "pause")) { DWORD k; Sleep(1000); chk("Pause", r->v->Pause(r)); Sleep(100); k = g_n; Sleep(1000); say("samples in the pause: %lu", g_n - k); chk("Resume", r->v->Resume(r)); }
        ok = wait_state(4, 600000);
        say("%lu samples, %lu bytes, from %lu to %lu ms, in %lu ms", g_n, g_bytes, g_first, g_last, GetTickCount() - t);
        chk("Stop", r->v->Stop(r)); wait_state(12, 5000);
        sound_end();
        if (g_adv) g_adv->v->Release(g_adv);
        chk("Close", r->v->Close(r)); say("references left: %lu", r->v->Release(r));
    }
    say(ok ? "WMTEST OK" : "WMTEST NOT READ");
    if (g_log) fclose(g_log);
    CoUninitialize();
    return !ok;
}
