/*
 * vfwtest.c - VFWTEST: films and sounds by the older interfaces: Video for
 *             Windows (AVIFile, DrawDib), MCI, the ACM
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   VFWTEST FILE.AVI [/log:FILE] [/snap:N,N...] [/size:WxH] [/best]
 *        AVIFileOpen, AVIStreamGetFrame and DrawDibDraw, at the film's own
 *        speed; the pictures N as <log>_1.BMP ...
 *   VFWTEST FILE /mci [/type:avivideo] [/seek:MS] [/pause] [/door:DRIVER.DLL]
 *        mciSendString: open, window handle, put, play, status, close
 *   VFWTEST FILE /wnd        an MCIWnd window
 *   VFWTEST FILE /acm [/out:FILE.WAV] [/rate:HZ]
 *        a WAV file of any kind (or an MP3 file) to PCM by acmStreamConvert
 *   VFWTEST FILE.WAV /enc:TAG [/out:FILE.WAV]
 *        PCM into the first format of that tag (2 ADPCM, 6 A-law, 7 u-law, 17 IMA, 49 GSM)
 *   VFWTEST /list            the ACM's drivers and formats, the video codecs
 *
 * Exit code: 0 it went well, 1 not (the log says why).
 */
#include <windows.h>
#include <mmsystem.h>
#include <mmreg.h>
#include <msacm.h>
#include <vfw.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static FILE *g_log; static DWORD g_t0; static HWND g_w; static int g_closed, g_notify;
static void say(const char *f, ...)
{
    char b[900]; va_list a; int n = sprintf(b, "%7lu ", GetTickCount() - g_t0);
    va_start(a, f); _vsnprintf(b + n, sizeof b - n - 2, f, a); va_end(a); b[sizeof b - 2] = 0;
    printf("%s\n", b); fflush(stdout);
    if (g_log) { fprintf(g_log, "%s\n", b); fflush(g_log); }
}
static long chk(const char *what, long hr) { say("%-34s %08lX", what, hr); return hr; }
static const char *opt(int c, char **v, const char *n)
{
    int i, k = strlen(n);
    for (i = 1; i < c; i++) if (v[i][0] == '/' && !_strnicmp(v[i] + 1, n, k) && (!v[i][k + 1] || v[i][k + 1] == ':')) return v[i][k + 1] ? v[i] + k + 2 : "";
    return NULL;
}
static LRESULT CALLBACK wproc(HWND w, UINT m, WPARAM a, LPARAM b)
{
    if (m == WM_CLOSE) { g_closed = 1; return 0; }
    if (m == MM_MCINOTIFY) { say("MM_MCINOTIFY %lu", (DWORD)a); g_notify = (int)a; return 0; }
    return DefWindowProcA(w, m, a, b);
}
static void window(int w, int h)
{
    WNDCLASSA wc; RECT rc;
    memset(&wc, 0, sizeof wc); wc.lpfnWndProc = wproc; wc.hInstance = GetModuleHandleA(NULL); wc.lpszClassName = "VFWTEST"; wc.hbrBackground = GetStockObject(BLACK_BRUSH); wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClassA(&wc);
    rc.left = rc.top = 0; rc.right = w; rc.bottom = h; AdjustWindowRect(&rc, WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, FALSE);
    g_w = CreateWindowA("VFWTEST", "VFWTEST", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, 60, 40, rc.right - rc.left, rc.bottom - rc.top, NULL, NULL, wc.hInstance, NULL);
    ShowWindow(g_w, SW_SHOWNORMAL); UpdateWindow(g_w); SetForegroundWindow(g_w);
}
static void pump(void) { MSG m; while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageA(&m); } }
static void bmp(const char *file, const BITMAPINFOHEADER *i)
{
    BITMAPFILEHEADER h; FILE *f = fopen(file, "wb"); DWORD c = i->biBitCount <= 8 ? (i->biClrUsed ? i->biClrUsed : 1u << i->biBitCount) * 4 : i->biCompression == BI_BITFIELDS ? 12 : 0, n = ((i->biWidth * i->biBitCount + 31) / 32) * 4 * labs(i->biHeight);
    if (!f) return;
    h.bfType = 0x4D42; h.bfOffBits = sizeof h + i->biSize + c; h.bfSize = h.bfOffBits + n; h.bfReserved1 = h.bfReserved2 = 0;
    fwrite(&h, sizeof h, 1, f); fwrite(i, i->biSize + c + n, 1, f); fclose(f);
    say("%s: %ldx%ld %u bits", file, i->biWidth, i->biHeight, i->biBitCount);
}
static void fcc(DWORD c, char *o) { int i; memcpy(o, &c, 4); o[4] = 0; for (i = 0; i < 4; i++) if ((BYTE)o[i] < 32 || (BYTE)o[i] > 126) o[i] = '.'; }

/* ---- AVIFile and DrawDib */
static int film(int argc, char **argv)
{
    PAVIFILE f = NULL; PAVISTREAM v = NULL, a = NULL; AVISTREAMINFOA si; PGETFRAME gf; HDRAWDIB dd; HRESULT hr; BYTE fmt[1200]; BITMAPINFOHEADER *bi = (BITMAPINFOHEADER *)fmt, *p; WAVEFORMATEX *wf = (WAVEFORMATEX *)fmt; char c1[8], c2[8], name[260]; const char *o;
    LONG n, len, i, shown = 0, late = 0; DWORD t, due; int w = 0, h = 0, k = 0, ok = 0; HDC dc;
    AVIFileInit();
    hr = AVIFileOpenA(&f, argv[1], OF_READ | OF_SHARE_DENY_WRITE, NULL); chk("AVIFileOpen", hr); if (FAILED(hr)) return 0;
    hr = AVIFileGetStream(f, &v, streamtypeVIDEO, 0); chk("AVIFileGetStream(video)", hr);
    if (SUCCEEDED(AVIFileGetStream(f, &a, streamtypeAUDIO, 0))) {
        n = sizeof fmt; chk("AVIStreamReadFormat(sound)", AVIStreamReadFormat(a, AVIStreamStart(a), fmt, &n)); say("  sound: tag %u, %u channels, %lu Hz, %u bits, %ld samples", wf->wFormatTag, wf->nChannels, wf->nSamplesPerSec, wf->wBitsPerSample, AVIStreamLength(a));
        n = 0; hr = AVIStreamRead(a, AVIStreamStart(a), 1000, NULL, 0, &n, &len); say("  AVIStreamRead(size)              %08lX: %ld bytes, %ld samples", hr, n, len);
    }
    if (!v) return 0;
    chk("AVIStreamInfo", AVIStreamInfoA(v, &si, sizeof si)); fcc(si.fccType, c1); fcc(si.fccHandler, c2);
    len = AVIStreamLength(v); say("  %s.%s, %lu/%lu, %ld pictures, %ld ms, biggest %lu", c1, c2, si.dwRate, si.dwScale, len, AVIStreamLengthTime(v), si.dwSuggestedBufferSize);
    n = sizeof fmt; chk("AVIStreamReadFormat", AVIStreamReadFormat(v, AVIStreamStart(v), fmt, &n)); fcc(bi->biCompression, c1); say("  %ldx%ld, %u bits, %s, header %ld", bi->biWidth, bi->biHeight, bi->biBitCount, c1, n);
    w = bi->biWidth; h = labs(bi->biHeight); if ((o = opt(argc, argv, "size")) != NULL) sscanf(o, "%dx%d", &w, &h);
    window(w, h);
    gf = AVIStreamGetFrameOpen(v, opt(argc, argv, "best") ? (LPBITMAPINFOHEADER)AVIGETFRAMEF_BESTDISPLAYFMT : NULL); say("%-34s %s", "AVIStreamGetFrameOpen", gf ? "ok" : "NONE"); if (!gf) return 0;
    if ((o = opt(argc, argv, "snap")) != NULL) for (;;) {
        i = atol(o); p = (BITMAPINFOHEADER *)AVIStreamGetFrame(gf, i); k++;
        if (p) { char *q; strcpy(name, opt(argc, argv, "log") ? opt(argc, argv, "log") : "VFWTEST"); if ((q = strrchr(name, '.')) != NULL) *q = 0; sprintf(name + strlen(name), "_%d.BMP", k); bmp(name, p); } else say("no picture %ld", i);
        if ((o = strchr(o, ',')) == NULL) break; o++;
    }
    dd = DrawDibOpen(); say("%-34s %s", "DrawDibOpen", dd ? "ok" : "NONE");
    dc = GetDC(g_w); t = GetTickCount();
    for (i = AVIStreamStart(v); i < AVIStreamStart(v) + len && !g_closed; i++) {
        due = t + AVIStreamSampleToTime(v, i) - AVIStreamSampleToTime(v, AVIStreamStart(v));
        if ((long)(GetTickCount() - due) > 200) { late++; if (late % 5) continue; }
        p = (BITMAPINFOHEADER *)AVIStreamGetFrame(gf, i); if (!p) { say("no picture %ld", i); break; }
        if (!shown) { fcc(p->biCompression, c1); say("  pictures: %ldx%ld, %u bits, %s", p->biWidth, p->biHeight, p->biBitCount, p->biCompression ? c1 : "RGB"); }
        while ((long)(due - GetTickCount()) > 0) { pump(); Sleep(5); }
        if (!DrawDibDraw(dd, dc, 0, 0, w, h, p, NULL, 0, 0, p->biWidth, labs(p->biHeight), shown ? DDF_SAME_HDC : 0)) { say("DrawDibDraw FAILED at %ld", i); break; }
        shown++; pump();
    }
    ok = i == AVIStreamStart(v) + len; say("%ld pictures shown, %ld late, %lu ms", shown, late, GetTickCount() - t);
    ReleaseDC(g_w, dc); DrawDibClose(dd); chk("AVIStreamGetFrameClose", AVIStreamGetFrameClose(gf));
    AVIStreamRelease(v); if (a) AVIStreamRelease(a); say("%-34s %lu", "AVIFileRelease", AVIFileRelease(f)); AVIFileExit();
    return ok;
}

/* ---- MCI */
static int mci(const char *f, ...)
{
    char c[500], r[300], e[200]; va_list a; MCIERROR x;
    va_start(a, f); vsprintf(c, f, a); va_end(a); r[0] = 0;
    x = mciSendStringA(c, r, sizeof r, g_w); e[0] = 0; if (x) mciGetErrorStringA(x, e, sizeof e);
    say("mci \"%s\": %lu %s%s%s", c, x, r[0] ? "= " : "", r, e);
    return !x;
}
static int by_mci(int argc, char **argv)
{
    const char *o = opt(argc, argv, "type"); DWORD t; int w = 320, h = 240, seek = opt(argc, argv, "seek") ? atoi(opt(argc, argv, "seek")) : 0, pause = opt(argc, argv, "pause") != NULL, last = 0;
    if (opt(argc, argv, "size")) sscanf(opt(argc, argv, "size"), "%dx%d", &w, &h);
    if (opt(argc, argv, "door")) {        /* a device of that file, as an installer would register it */
        HKEY k; char v[300]; long r = RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\MCI32", 0, KEY_ALL_ACCESS, &k);
        strcpy(v, opt(argc, argv, "door")); if (!r) { r = RegSetValueExA(k, "MPEGVideo", 0, REG_SZ, (BYTE *)v, strlen(v) + 1); RegCloseKey(k); } say("MCI32 MPEGVideo = %s: %ld", v, r);
    }
    window(w, h);
    if (!(o && *o ? mci("open %s type %s alias film", argv[1], o) : mci("open %s alias film", argv[1]))) return 0;
    mci("info film product"); mci("capability film device type"); mci("capability film has video"); mci("set film time format milliseconds"); mci("status film length");
    if (mci("window film handle %lu", (DWORD)g_w)) { mci("where film source"); mci("put film destination at 0 0 %d %d", w, h); }
    if (!mci("play film notify")) { mci("close film"); return 0; }
    for (t = GetTickCount(); !g_closed && !g_notify && GetTickCount() - t < 120000;) {
        pump(); Sleep(20);
        if ((int)(GetTickCount() - t) / 2000 > last) { last = (int)(GetTickCount() - t) / 2000; mci("status film position"); mci("status film mode"); }
        if (seek && GetTickCount() - t > 2500) { mci("play film from %d notify", seek); g_notify = 0; seek = 0; pump(); g_notify = 0; }
        if (pause && GetTickCount() - t > 3500) { pause = 0; mci("pause film"); mci("status film mode"); mci("status film position"); Sleep(1500); mci("status film position"); mci("resume film"); }
    }
    mci("status film position"); mci("status film mode"); mci("close film");
    return g_notify == MCI_NOTIFY_SUCCESSFUL;
}
static int by_wnd(int argc, char **argv)
{
    HWND m; DWORD t; LONG l; char b[100]; RECT r;
    window(400, 330);
    m = MCIWndCreateA(g_w, GetModuleHandleA(NULL), WS_CHILD | WS_VISIBLE | MCIWNDF_SHOWALL, argv[1]); say("MCIWndCreate %s", m ? "ok" : "NONE"); if (!m) return 0;
    l = MCIWndGetLength(m); say("length %ld", l); GetWindowRect(m, &r); say("window %ldx%ld", r.right - r.left, r.bottom - r.top);
    chk("MCIWndPlay", MCIWndPlay(m));
    for (t = GetTickCount(); !g_closed && GetTickCount() - t < 60000;) { pump(); Sleep(50); b[0] = 0; if (MCIWndGetMode(m, b, sizeof b) == MCI_MODE_STOP) break; }
    say("position %ld, mode %s, after %lu ms", MCIWndGetPosition(m), b, GetTickCount() - t);
    MCIWndDestroy(m); pump();
    return l > 0;
}

/* ---- the ACM */
static BOOL CALLBACK fmts(HACMDRIVERID id, LPACMFORMATDETAILSA d, DWORD_PTR u, DWORD sup) { (*(int *)u)++; if (*(int *)u <= 3) say("      %s", d->szFormat); return TRUE; }
static BOOL CALLBACK tags(HACMDRIVERID id, LPACMFORMATTAGDETAILSA d, DWORD_PTR u, DWORD sup)
{
    ACMFORMATDETAILSA fd; BYTE f[600]; int n = 0; MMRESULT r;
    say("    tag %04lX \"%s\", %lu standard formats", d->dwFormatTag, d->szFormatTag, d->cStandardFormats);
    memset(&fd, 0, sizeof fd); memset(f, 0, sizeof f); fd.cbStruct = sizeof fd; fd.pwfx = (WAVEFORMATEX *)f; fd.cbwfx = sizeof f; fd.dwFormatTag = d->dwFormatTag; fd.pwfx->wFormatTag = (WORD)d->dwFormatTag;
    if (d->cStandardFormats && (r = acmFormatEnumA((HACMDRIVER)u, &fd, fmts, (DWORD)&n, 0)) != 0) say("      acmFormatEnum %u", r);
    return TRUE;
}
static BOOL CALLBACK drvs(HACMDRIVERID id, DWORD_PTR u, DWORD sup)
{
    ACMDRIVERDETAILSA d; HACMDRIVER h; ACMFORMATTAGDETAILSA t; MMRESULT r;
    memset(&d, 0, sizeof d); d.cbStruct = sizeof d; r = acmDriverDetailsA(id, &d, 0); say("  driver \"%s\" (%s), %lu tags, support %lX, %u", d.szShortName, d.szLongName, d.cFormatTags, sup, r);
    (*(int *)u)++;
    if (acmDriverOpen(&h, id, 0) == 0) { memset(&t, 0, sizeof t); t.cbStruct = sizeof t; acmFormatTagEnumA(h, &t, tags, (DWORD)h, 0); acmDriverClose(h, 0); } else say("    cannot be opened");
    return TRUE;
}
static int list(void)
{
    int n = 0; ICINFO i; DWORD k; char c1[8], c2[8], d[130]; HIC h;
    say("ACM version %08lX", acmGetVersion()); chk("acmDriverEnum", acmDriverEnum(drvs, (DWORD)&n, 0)); say("%d drivers", n);
    for (k = 0; k < 200; k++) {
        memset(&i, 0, sizeof i); i.dwSize = sizeof i; if (!ICInfo(ICTYPE_VIDEO, k, &i)) break;
        fcc(i.fccType, c1); fcc(i.fccHandler, c2); h = ICOpen(i.fccType, i.fccHandler, ICMODE_QUERY); d[0] = 0;
        if (h) { ICINFO j; memset(&j, 0, sizeof j); j.dwSize = sizeof j; ICGetInfo(h, &j, sizeof j); WideCharToMultiByte(CP_ACP, 0, j.szDescription, -1, d, sizeof d, NULL, NULL); ICClose(h); }
        say("  codec %s.%s %s", c1, c2, h ? d : "cannot be opened");
    }
    say("%lu video codecs", k);
    return n > 0;
}
static BYTE *load(const char *n, DWORD *len) { FILE *f = fopen(n, "rb"); BYTE *b; if (!f) return NULL; fseek(f, 0, SEEK_END); *len = ftell(f); fseek(f, 0, SEEK_SET); b = malloc(*len + 16); if (b) fread(b, *len, 1, f); fclose(f); return b; }
static void save(const char *n, const WAVEFORMATEX *w, const BYTE *b, DWORD len)
{
    FILE *f = fopen(n, "wb"); DWORD d, c = w->wFormatTag == WAVE_FORMAT_PCM ? 16 : sizeof *w + w->cbSize; if (!f) { say("cannot write %s", n); return; }
    fwrite("RIFF", 4, 1, f); d = 4 + 8 + c + 8 + len; fwrite(&d, 4, 1, f); fwrite("WAVEfmt ", 8, 1, f); fwrite(&c, 4, 1, f); fwrite(w, c, 1, f); fwrite("data", 4, 1, f); fwrite(&len, 4, 1, f); fwrite(b, len, 1, f); fclose(f);
    say("%s: %lu bytes", n, len);
}
static int convert(int argc, char **argv)
{
    DWORD len, i, n, used = 0, got = 0, room = 0, chunk, k = 0, t; BYTE *b = load(argv[1], &len), *data = NULL, *out = NULL; MPEGLAYER3WAVEFORMAT mp3; BYTE dst[600]; WAVEFORMATEX *w = NULL, *d = (WAVEFORMATEX *)dst; HACMSTREAM s; ACMSTREAMHEADER h; MMRESULT r; const char *o, *enc = opt(argc, argv, "enc");
    if (!b) { say("cannot read %s", argv[1]); return 0; }
    n = len;
    if (!memcmp(b, "RIFF", 4)) for (i = 12; i + 8 <= len;) {
        DWORD c = *(DWORD *)(b + i + 4);
        if (!memcmp(b + i, "fmt ", 4)) { w = calloc(1, c + sizeof *w); memcpy(w, b + i + 8, c); if (c < sizeof *w) w->cbSize = 0; }
        if (!memcmp(b + i, "data", 4)) { data = b + i + 8; n = min(c, len - i - 8); break; }
        i += 8 + c + (c & 1);
    } else {        /* an MP3 file: its first header */
        static const int hz[4] = {44100, 48000, 32000, 0};
        for (i = 0; i + 4 < len && !(b[i] == 0xFF && (b[i + 1] & 0xFE) == 0xFA && (b[i + 2] >> 4) != 15 && (b[i + 2] & 12) != 12); i++) ;
        data = b + i; n = len - i; memset(&mp3, 0, sizeof mp3); w = &mp3.wfx; w->wFormatTag = WAVE_FORMAT_MPEGLAYER3; w->nChannels = (WORD)((b[i + 3] >> 6) == 3 ? 1 : 2); w->nSamplesPerSec = hz[(b[i + 2] >> 2) & 3]; w->nAvgBytesPerSec = 16000; w->nBlockAlign = 1; w->cbSize = MPEGLAYER3_WFX_EXTRA_BYTES;
        mp3.wID = MPEGLAYER3_ID_MPEG; mp3.fdwFlags = 2; mp3.nBlockSize = 417; mp3.nFramesPerBlock = 1; mp3.nCodecDelay = 1393;
    }
    if (!w || !data) { say("not a sound file"); return 0; }
    say("from: tag %04X, %u channels, %lu Hz, %u bits, block %u, %lu bytes a second, %lu bytes", w->wFormatTag, w->nChannels, w->nSamplesPerSec, w->wBitsPerSample, w->nBlockAlign, w->nAvgBytesPerSec, n);
    memset(dst, 0, sizeof dst); d->wFormatTag = enc ? (WORD)atoi(enc) : WAVE_FORMAT_PCM; i = ACM_FORMATSUGGESTF_WFORMATTAG;
    if ((o = opt(argc, argv, "rate")) != NULL) { d->nSamplesPerSec = atol(o); i |= ACM_FORMATSUGGESTF_NSAMPLESPERSEC; }
    if (chk("acmFormatSuggest", acmFormatSuggest(NULL, w, d, sizeof dst, i))) return 0;
    say("to: tag %04X, %u channels, %lu Hz, %u bits, block %u", d->wFormatTag, d->nChannels, d->nSamplesPerSec, d->wBitsPerSample, d->nBlockAlign);
    if (chk("acmStreamOpen", acmStreamOpen(&s, NULL, w, d, NULL, 0, 0, 0))) return 0;
    chunk = w->nBlockAlign > 1 ? (4096 + w->nBlockAlign - 1) / w->nBlockAlign * w->nBlockAlign : 4096;
    if (enc) chk("acmStreamSize", acmStreamSize(s, d->nBlockAlign * 8, &chunk, ACM_STREAMSIZEF_DESTINATION));
    chk("acmStreamSize", acmStreamSize(s, chunk, &room, ACM_STREAMSIZEF_SOURCE)); say("  %lu bytes give %lu at most", chunk, room);
    memset(&h, 0, sizeof h); h.cbStruct = sizeof h; h.pbSrc = malloc(chunk); h.cbSrcLength = chunk; h.pbDst = malloc(room + 4); h.cbDstLength = room;
    if (chk("acmStreamPrepareHeader", acmStreamPrepareHeader(s, &h, 0))) return 0;
    out = malloc(1); t = GetTickCount();
    while (used < n) {
        DWORD c = min(chunk, n - used); memcpy(h.pbSrc, data + used, c); h.cbSrcLength = c;
        r = acmStreamConvert(s, &h, (used ? 0 : ACM_STREAMCONVERTF_START) | (used + c < n ? ACM_STREAMCONVERTF_BLOCKALIGN : ACM_STREAMCONVERTF_END));
        if (r) { say("acmStreamConvert at %lu: %u", used, r); break; }
        out = realloc(out, got + h.cbDstLengthUsed + 1); memcpy(out + got, h.pbDst, h.cbDstLengthUsed); got += h.cbDstLengthUsed; used += h.cbSrcLengthUsed;
        if (k++ < 3) say("  %lu -> %lu", h.cbSrcLengthUsed, h.cbDstLengthUsed);
        if (!h.cbSrcLengthUsed && !h.cbDstLengthUsed) break;
    }
    say("%lu of %lu bytes -> %lu, in %lu ms", used, n, got, GetTickCount() - t);
    h.cbSrcLength = chunk; chk("acmStreamUnprepareHeader", acmStreamUnprepareHeader(s, &h, 0)); chk("acmStreamClose", acmStreamClose(s, 0));
    if ((o = opt(argc, argv, "out")) != NULL) save(o, d, out, got);
    return got > 0 && n - used < (enc ? chunk : (DWORD)max(w->nBlockAlign, 1));       /* (an encoder may leave what does not fill a block) */
}

int main(int argc, char **argv)
{
    const char *o; int ok;
    if (argc < 2) { puts("VFWTEST FILE [/log:FILE] [/snap:N,N] [/size:WxH] [/best] | FILE /mci [/type:T] [/seek:MS] [/pause] | FILE /wnd | FILE /acm [/out:F] [/rate:HZ] | FILE /enc:TAG [/out:F] | /list"); return 2; }
    g_t0 = GetTickCount(); o = opt(argc, argv, "log"); g_log = fopen(o ? o : "VFWTEST.LOG", "w");
    say("VFWTEST %s, Windows %u.%02u%s, Video for Windows %08lX", argv[1], LOBYTE(LOWORD(GetVersion())), HIBYTE(LOWORD(GetVersion())), GetVersion() & 0x80000000UL ? "" : " NT", VideoForWindowsVersion());
    ok = opt(argc, argv, "list") ? list() : opt(argc, argv, "mci") ? by_mci(argc, argv) : opt(argc, argv, "wnd") ? by_wnd(argc, argv) : opt(argc, argv, "acm") || opt(argc, argv, "enc") ? convert(argc, argv) : film(argc, argv);
    say(ok ? "VFWTEST OK" : "VFWTEST NOT PLAYED");
    if (g_log) fclose(g_log);
    return !ok;
}
