/*
 * grtest.c - GRTEST: a film played the way a game plays it (DirectShow)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   GRTEST FILE [/log:FILE] [/seek:MS] [/full] [/vol:N] [/own] [/loop:N] [/pause]
 *               [/rate:N] [/snap:MS,MS...] [/end:MS] [/stay] [/novideo] [/size:WxH]
 *
 * The calls are those of a game that shows its logo films: a filter graph,
 * RenderFile, the picture in the game's own window (put_Owner, put_WindowStyle,
 * SetWindowPosition, put_MessageDrain), SetNotifyWindow, Run, and the message
 * loop until EC_COMPLETE.  Every call's result and time goes to the log
 * (GRTEST.LOG in the current folder), with the filters the graph has got, how
 * they are connected, and the position five times a second.
 *
 *   /own      the video renderer's own window, not one in ours
 *   /seek:MS  two seconds after the start: go on from there
 *   /pause    three seconds after the start: a pause of two seconds
 *   /full     two seconds after the start: full screen for three seconds
 *   /loop:N   N times from the beginning
 *   /snap:MS,MS...  the pictures at these times (paused there) into <log>_1.BMP, _2.BMP ... (GetCurrentImage)
 *   /end:MS   stopped after this time
 *   /stay     the window stays when it is over (until it is closed)
 *
 * Exit code: 0 the film came to its end, 1 not (the log says why).
 */
#define COBJMACROS
#define INITGUID
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dshow.h>

#ifndef OATRUE
#define OATRUE  (-1)
#define OAFALSE 0
#endif
#define WM_GRAPH (WM_APP + 1)
static FILE *g_log; static DWORD g_t0; static HWND g_w; static int g_closed;
static IGraphBuilder *gb; static IMediaControl *mc; static IMediaEventEx *me; static IMediaSeeking *ms; static IVideoWindow *vw; static IBasicVideo *bv; static IBasicAudio *ba;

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
static LRESULT CALLBACK wproc(HWND w, UINT m, WPARAM a, LPARAM b)
{
    if (m == WM_CLOSE) { g_closed = 1; return 0; }
    if (m == WM_LBUTTONDOWN || m == WM_KEYDOWN) say("message %04X %08lX (drained from the video window or our own)", m, (DWORD)a);
    return DefWindowProcA(w, m, a, b);
}
static void guid(const GUID *g, char *o)
{
    if (g->Data2 == 0 && g->Data3 == 0x10 && g->Data4[0] == 0x80 && g->Data4[7] == 0x71) {
        const char *c = (const char *)&g->Data1; int i, t = 1;
        for (i = 0; i < 4; i++) if (c[i] < 32) t = 0;
        if (t) sprintf(o, "'%.4s'", c); else sprintf(o, "%04lX", g->Data1);
    } else sprintf(o, "%08lX", g->Data1);
}
static void filters(void)
{
    IEnumFilters *e; IBaseFilter *f; FILTER_INFO fi; char n[128], a[24], b[24];
    if (FAILED(chk("EnumFilters", IGraphBuilder_EnumFilters(gb, &e)))) return;
    while (IEnumFilters_Next(e, 1, &f, NULL) == S_OK) {
        IEnumPins *ep; IPin *p, *q; CLSID id; memset(&id, 0, sizeof id); memset(&fi, 0, sizeof fi);
        IBaseFilter_GetClassID(f, &id); IBaseFilter_QueryFilterInfo(f, &fi);
        WideCharToMultiByte(CP_ACP, 0, fi.achName, -1, n, sizeof n, NULL, NULL);
        say("  filter \"%s\" {%08lX}", n, id.Data1);
        if (fi.pGraph) IFilterGraph_Release(fi.pGraph);
        if (SUCCEEDED(IBaseFilter_EnumPins(f, &ep))) {
            while (IEnumPins_Next(ep, 1, &p, NULL) == S_OK) {
                PIN_INFO pi; AM_MEDIA_TYPE mt; memset(&pi, 0, sizeof pi); memset(&mt, 0, sizeof mt);
                IPin_QueryPinInfo(p, &pi); if (pi.pFilter) IBaseFilter_Release(pi.pFilter);
                WideCharToMultiByte(CP_ACP, 0, pi.achName, -1, n, sizeof n, NULL, NULL);
                if (IPin_ConnectedTo(p, &q) == S_OK) {
                    IPin_Release(q); IPin_ConnectionMediaType(p, &mt); guid(&mt.majortype, a); guid(&mt.subtype, b);
                    say("    pin %s \"%s\" %s %s", pi.dir == PINDIR_INPUT ? "in " : "out", n, a, b);
                    if (mt.cbFormat >= sizeof(WAVEFORMATEX) - 2 && IsEqualGUID(&mt.formattype, &FORMAT_WaveFormatEx)) {
                        WAVEFORMATEX *w = (WAVEFORMATEX *)mt.pbFormat;
                        say("      sound: tag %u, %u channels, %lu Hz, %u bits, block %u", w->wFormatTag, w->nChannels, w->nSamplesPerSec, w->wBitsPerSample, w->nBlockAlign);
                    } else if (IsEqualGUID(&mt.formattype, &FORMAT_VideoInfo) && mt.cbFormat >= sizeof(VIDEOINFOHEADER)) {
                        VIDEOINFOHEADER *v = (VIDEOINFOHEADER *)mt.pbFormat;
                        say("      picture: %ldx%ld, %u bits, %lu ns a frame", v->bmiHeader.biWidth, v->bmiHeader.biHeight, v->bmiHeader.biBitCount, (DWORD)v->AvgTimePerFrame * 100);
                    }
                    if (mt.cbFormat) CoTaskMemFree(mt.pbFormat);
                } else say("    pin %s \"%s\" not connected", pi.dir == PINDIR_INPUT ? "in " : "out", n);
                IPin_Release(p);
            }
            IEnumPins_Release(ep);
        }
        IBaseFilter_Release(f);
    }
    IEnumFilters_Release(e);
}
static void snap(const char *file)
{
    long n = 0; BYTE *b; HRESULT hr = IBasicVideo_GetCurrentImage(bv, &n, NULL); FILE *f; BITMAPFILEHEADER h; BITMAPINFOHEADER *i;
    say("GetCurrentImage: %ld bytes           %08lX", n, hr);
    if (FAILED(hr) || n <= 0 || !(b = malloc(n))) return;
    hr = chk("GetCurrentImage", IBasicVideo_GetCurrentImage(bv, &n, (long *)b)); i = (BITMAPINFOHEADER *)b;
    if (SUCCEEDED(hr) && (f = fopen(file, "wb")) != NULL) {
        h.bfType = 0x4D42; h.bfOffBits = sizeof h + i->biSize + (i->biBitCount <= 8 ? 4 << i->biBitCount : i->biCompression == BI_BITFIELDS ? 12 : 0);
        h.bfSize = sizeof h + n; h.bfReserved1 = h.bfReserved2 = 0;
        fwrite(&h, sizeof h, 1, f); fwrite(b, n, 1, f); fclose(f);
        say("%s: %ldx%ld %u bits", file, i->biWidth, i->biHeight, i->biBitCount);
    }
    free(b);
}
static LONGLONG pos(void) { LONGLONG p = -1; if (ms) IMediaSeeking_GetCurrentPosition(ms, &p); return p; }
static long millis(LONGLONG t) { return (long)(t / 10000); }

int main(int argc, char **argv)
{
    WNDCLASSA wc; WCHAR wf[MAX_PATH]; RECT rc; HRESULT hr; MSG m; const char *o, *seek, *snp; int w = 400, h = 300, own, done = 0, full = 0, paused = 0, loops, stay, ok = 0; long vol;
    DWORD run = 0, last = 0, fullat = 0, pauseat = 0; LONGLONG dur = 0, p; OAFilterState st;
    if (argc < 2) { puts("GRTEST FILE [/log:FILE] [/seek:MS] [/full] [/vol:N] [/own] [/loop:N] [/pause] [/snap:MS,MS...] [/end:MS] [/stay] [/novideo] [/size:WxH]"); return 2; }
    g_t0 = GetTickCount(); o = opt(argc, argv, "log"); g_log = fopen(o ? o : "GRTEST.LOG", "w");
    own = opt(argc, argv, "own") != NULL; stay = opt(argc, argv, "stay") != NULL; seek = opt(argc, argv, "seek"); snp = opt(argc, argv, "snap");
    loops = (o = opt(argc, argv, "loop")) != NULL ? atoi(o) : 0;
    if ((o = opt(argc, argv, "size")) != NULL) sscanf(o, "%dx%d", &w, &h);
    say("GRTEST %s, Windows %u.%02u%s", argv[1], LOBYTE(LOWORD(GetVersion())), HIBYTE(LOWORD(GetVersion())), GetVersion() & 0x80000000UL ? "" : " NT");
    memset(&wc, 0, sizeof wc); wc.lpfnWndProc = wproc; wc.hInstance = GetModuleHandleA(NULL); wc.lpszClassName = "GRTEST"; wc.hbrBackground = GetStockObject(BLACK_BRUSH); wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClassA(&wc);
    rc.left = rc.top = 0; rc.right = w; rc.bottom = h; AdjustWindowRect(&rc, WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, FALSE);
    g_w = CreateWindowA("GRTEST", "GRTEST", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, 60, 40, rc.right - rc.left, rc.bottom - rc.top, NULL, NULL, wc.hInstance, NULL);
    ShowWindow(g_w, SW_SHOWNORMAL); UpdateWindow(g_w); SetForegroundWindow(g_w);

    if (FAILED(chk("CoInitialize", CoInitialize(NULL)))) return 1;
    if (FAILED(chk("CoCreateInstance(FilterGraph)", CoCreateInstance(&CLSID_FilterGraph, NULL, CLSCTX_INPROC_SERVER, &IID_IGraphBuilder, (void **)&gb)))) return 1;
    chk("IMediaControl", IGraphBuilder_QueryInterface(gb, &IID_IMediaControl, (void **)&mc)); chk("IMediaEventEx", IGraphBuilder_QueryInterface(gb, &IID_IMediaEventEx, (void **)&me));
    chk("IMediaSeeking", IGraphBuilder_QueryInterface(gb, &IID_IMediaSeeking, (void **)&ms)); chk("IVideoWindow", IGraphBuilder_QueryInterface(gb, &IID_IVideoWindow, (void **)&vw));
    chk("IBasicVideo", IGraphBuilder_QueryInterface(gb, &IID_IBasicVideo, (void **)&bv)); chk("IBasicAudio", IGraphBuilder_QueryInterface(gb, &IID_IBasicAudio, (void **)&ba));
    MultiByteToWideChar(CP_ACP, 0, argv[1], -1, wf, MAX_PATH);
    hr = chk("RenderFile", IGraphBuilder_RenderFile(gb, wf, NULL));
    filters();
    if (FAILED(hr)) goto out;
    if (!own && !opt(argc, argv, "novideo")) {
        long vwid = 0, vhei = 0;
        hr = chk("get_VideoWidth", IBasicVideo_get_VideoWidth(bv, &vwid)); IBasicVideo_get_VideoHeight(bv, &vhei); say("  picture of the film: %ldx%ld", vwid, vhei);
        chk("put_Owner", IVideoWindow_put_Owner(vw, (OAHWND)g_w)); chk("put_WindowStyle", IVideoWindow_put_WindowStyle(vw, WS_CHILD | WS_CLIPSIBLINGS | WS_CLIPCHILDREN));
        GetClientRect(g_w, &rc); chk("SetWindowPosition", IVideoWindow_SetWindowPosition(vw, 0, 0, rc.right, rc.bottom)); chk("put_MessageDrain", IVideoWindow_put_MessageDrain(vw, (OAHWND)g_w));
        chk("SetWindowForeground", IVideoWindow_SetWindowForeground(vw, OATRUE));
    }
    chk("SetNotifyWindow", IMediaEventEx_SetNotifyWindow(me, (OAHWND)g_w, WM_GRAPH, 0));
    chk("GetDuration", IMediaSeeking_GetDuration(ms, &dur)); say("  duration %ld ms", millis(dur));
    if ((o = opt(argc, argv, "vol")) != NULL) chk("put_Volume", IBasicAudio_put_Volume(ba, atol(o)));
    if (SUCCEEDED(IBasicAudio_get_Volume(ba, &vol))) say("  volume %ld", vol);
    if ((o = opt(argc, argv, "rate")) != NULL) chk("SetRate", IMediaSeeking_SetRate(ms, atof(o)));
    if (snp) {                                                   /* the pictures at some times, for a comparison with another decoder's */
        char nm[MAX_PATH]; int k = 1; const char *q; ok = 1;
        chk("Pause", IMediaControl_Pause(mc));
        for (q = snp; q; q = strchr(q, ','), q = q ? q + 1 : NULL, k++) {
            LONGLONG t = (LONGLONG)atol(q) * 10000; DWORD t1 = GetTickCount();
            chk("SetPositions", IMediaSeeking_SetPositions(ms, &t, AM_SEEKING_AbsolutePositioning, NULL, AM_SEEKING_NoPositioning));
            hr = chk("GetState", IMediaControl_GetState(mc, 20000, &st)); say("  %ld ms: state %ld after %lu ms, position %ld ms", atol(q), st, GetTickCount() - t1, millis(pos()));
            o = opt(argc, argv, "log"); strcpy(nm, o ? o : "GRTEST.LOG"); if (strrchr(nm, '.')) *strrchr(nm, '.') = 0;
            sprintf(nm + strlen(nm), "_%d.BMP", k); snap(nm); if (hr != S_OK) ok = 0;
            while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageA(&m); }
        }
        goto stop;
    }
    if (FAILED(chk("Run", IMediaControl_Run(mc)))) goto stop;
    run = GetTickCount();
    while (!done) {
        while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) {
            if (m.message == WM_GRAPH) {
                long ev, a, b;
                while (SUCCEEDED(IMediaEventEx_GetEvent(me, &ev, (LONG_PTR *)&a, (LONG_PTR *)&b, 0))) {
                    say("event %02lX (%08lX %08lX)%s", ev, a, b, ev == EC_COMPLETE ? "  EC_COMPLETE" : ev == EC_ERRORABORT ? "  EC_ERRORABORT" : ev == EC_USERABORT ? "  EC_USERABORT" : "");
                    IMediaEventEx_FreeEventParams(me, ev, a, b);
                    if (ev == EC_COMPLETE && loops-- > 0) {
                        LONGLONG z = 0; chk("SetPositions(0)", IMediaSeeking_SetPositions(ms, &z, AM_SEEKING_AbsolutePositioning, NULL, AM_SEEKING_NoPositioning)); chk("Run", IMediaControl_Run(mc));
                    } else if (ev == EC_COMPLETE) { ok = 1; done = 1; }
                    if (ev == EC_ERRORABORT || ev == EC_USERABORT) done = 1;
                }
                continue;
            }
            TranslateMessage(&m); DispatchMessageA(&m);
        }
        if (g_closed) { say("closed"); break; }
        if (GetTickCount() - last >= 200) { last = GetTickCount(); p = pos(); say("position %ld ms (clock %lu ms)", millis(p), last - run); }
        if (seek && GetTickCount() - run > 2000) {
            LONGLONG t = (LONGLONG)atol(seek) * 10000; seek = NULL;
            chk("SetPositions", IMediaSeeking_SetPositions(ms, &t, AM_SEEKING_AbsolutePositioning, NULL, AM_SEEKING_NoPositioning)); say("position %ld ms after it", millis(pos()));
        }
        if (opt(argc, argv, "pause") && !paused && GetTickCount() - run > 3000) { paused = 1; pauseat = GetTickCount(); chk("Pause", IMediaControl_Pause(mc)); }
        if (paused == 1 && GetTickCount() - pauseat > 2000) { paused = 2; chk("Run", IMediaControl_Run(mc)); }
        if (opt(argc, argv, "full") && !full && GetTickCount() - run > 2000) { full = 1; fullat = GetTickCount(); chk("put_FullScreenMode(TRUE)", IVideoWindow_put_FullScreenMode(vw, OATRUE)); }
        if (full == 1 && GetTickCount() - fullat > 3000) { full = 2; chk("put_FullScreenMode(FALSE)", IVideoWindow_put_FullScreenMode(vw, OAFALSE)); }
        if ((o = opt(argc, argv, "end")) != NULL && GetTickCount() - run > (DWORD)atol(o)) { say("/end"); ok = 1; break; }
        if (!done) MsgWaitForMultipleObjects(0, NULL, FALSE, 50, QS_ALLINPUT);
    }
    say("position at the end %ld ms, %lu ms after Run", millis(pos()), GetTickCount() - run);
stop:
    while (stay && !g_closed && GetMessageA(&m, NULL, 0, 0) > 0) { TranslateMessage(&m); DispatchMessageA(&m); }
    chk("Stop", IMediaControl_Stop(mc));
    if (!own) { chk("put_Visible(FALSE)", IVideoWindow_put_Visible(vw, OAFALSE)); chk("put_MessageDrain(NULL)", IVideoWindow_put_MessageDrain(vw, 0)); chk("put_Owner(NULL)", IVideoWindow_put_Owner(vw, 0)); }
    chk("SetNotifyWindow(NULL)", IMediaEventEx_SetNotifyWindow(me, 0, 0, 0));
out:
    if (ba) IBasicAudio_Release(ba); if (bv) IBasicVideo_Release(bv); if (vw) IVideoWindow_Release(vw); if (ms) IMediaSeeking_Release(ms); if (me) IMediaEventEx_Release(me); if (mc) IMediaControl_Release(mc);
    say("last reference of the graph: %lu", IGraphBuilder_Release(gb));
    CoUninitialize();
    DestroyWindow(g_w);
    say(ok ? "OK" : "NOT PLAYED");
    if (g_log) fclose(g_log);
    return ok ? 0 : 1;
}
