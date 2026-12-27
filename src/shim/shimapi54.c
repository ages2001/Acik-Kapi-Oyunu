/*
 * shimapi54.c - RetroExtender shim: the Audio Compression Manager (MSACM32)
 *               for Windows NT 3.1, with its PCM converter
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * MSACM32.DLL came with Windows NT 3.5 and Windows 95.  On NT 3.1 a program
 * that imports or delay-loads it (Winamp's playback and its disk writer,
 * players, games converting their sounds to what the card plays) found no
 * DLL, or REXSHIM's "not supported" stubs.  Windows' own ACM always has one
 * driver, the PCM converter (sample rate, bits per sample, channels); this
 * batch is that ACM:
 *
 *   streams: acmStreamOpen (QUERY, ASYNC with CALLBACK_FUNCTION / WINDOW /
 *     EVENT and MM_ACM_OPEN / DONE / CLOSE), acmStreamSize (source and
 *     destination), acmStreamPrepareHeader / UnprepareHeader,
 *     acmStreamConvert (BLOCKALIGN, START, END), acmStreamReset,
 *     acmStreamClose, acmStreamMessage;
 *     PCM 8 / 16 / 24 / 32 bit and IEEE float 32 bit (WAVE_FORMAT_PCM,
 *     WAVE_FORMAT_IEEE_FLOAT, and WAVE_FORMAT_EXTENSIBLE with either), 1 to 8
 *     channels (mono <-> stereo mixed, others mapped), any sample rate
 *     (linear interpolation that keeps its position across buffers);
 *   formats: acmFormatSuggest, acmFormatTagDetails / acmFormatTagEnum,
 *     acmFormatDetails / acmFormatEnum (the standard PCM formats, with the
 *     WFORMATTAG / NCHANNELS / NSAMPLESPERSEC / WBITSPERSAMPLE / CONVERT /
 *     SUGGEST filters), acmFormatChoose (a dialog listing them);
 *   drivers: acmDriverEnum / Details / Open / Close / ID / Priority /
 *     Message, acmMetrics, acmGetVersion - the one PCM converter;
 *     acmDriverAdd / Remove: MMSYSERR_NOTSUPPORTED (no third-party codecs);
 *   filters: none (counts of 0, ACMERR_NOTPOSSIBLE for details).
 *
 * The second driver decodes MPEG audio layer 3 (shimapi121.c), which Windows
 * has in its ACM since 98 and 2000: tag WAVE_FORMAT_MPEGLAYER3 to PCM of any
 * rate.  It cannot encode (ACMERR_NOTPOSSIBLE), so it names no standard
 * formats a dialog could offer for saving.
 *
 * Every function uses the system's MSACM32 where there is one; the MP3
 * driver is added to it when it has none for that tag (NT 3.5 - 4.0, 95).
 */
#include <windows.h>
#include <mmsystem.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#define REXAPI
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);   /* shimapi25.c */

static FARPROC host54(const char *fn)
{
    static int none, own = -1;
    HMODULE m = GetModuleHandleA("MSACM32.DLL"), self = GetModuleHandleA("REXSHIM.DLL");
    FARPROC f; MEMORY_BASIC_INFORMATION mi; DWORD e = GetLastError();
    if (own < 0) { char v[4]; own = GetEnvironmentVariableA("REX_TEST_OWNACM", v, sizeof v) > 0 && v[0] == '1'; }   /* for MP3TEST under Wine */
    if (own) { SetLastError(e); return NULL; }
    if (!m && !none) { m = LoadLibraryA("MSACM32.DLL"); none = !m; }   /* looked for along the PATH once, not with every buffer */
    f = m ? GetProcAddress(m, fn) : NULL;
    SetLastError(e);
    if (f && self && VirtualQuery((LPCVOID)f, &mi, sizeof mi) && mi.AllocationBase == (PVOID)self) return NULL;
    return f;
}
#define HOST54(ret, args, name) typedef ret (WINAPI *P54_) args; P54_ h = (P54_)host54(name)

#define A54_NOTPOSSIBLE 512
#define A54_UNPREPARED  514
#define A54_CANCELED    515
#define A54_DONE   0x00010000UL                        /* ACMSTREAMHEADER_STATUSF_DONE */
#define A54_PREP   0x00020000UL                        /* ..._PREPARED */
#define A54_MAGIC  0x52584143UL                        /* 'CAXR' */
#define A54_DRIVER ((HANDLE)(ULONG_PTR)0x52584131UL)   /* the PCM converter's driver id and handle */
#define A54_MP3    ((HANDLE)(ULONG_PTR)0x52584132UL)   /* the MP3 decoder's */
#define TAGMP3     0x55
void *rexsh_mp3_open(void);                            /* shimapi121.c */
void rexsh_mp3_reset(void *m);
void rexsh_mp3_close(void *m);
DWORD rexsh_mp3_feed(void *m, const BYTE *p, DWORD n);
int rexsh_mp3_frame(void *m, short *out, DWORD *rate, int *ch, int last);

typedef struct { WORD tag, ch; DWORD rate, bps; WORD align, bits, cb; } W54;   /* WAVEFORMATEX */

typedef struct {
    DWORD cbStruct, fdwStatus; DWORD_PTR dwUser; LPBYTE pbSrc; DWORD cbSrcLength, cbSrcLengthUsed; DWORD_PTR dwSrcUser;
    LPBYTE pbDst; DWORD cbDstLength, cbDstLengthUsed; DWORD_PTR dwDstUser; DWORD_PTR reserved[10];
} H54;

typedef struct { DWORD cbStruct, dwFormatTagIndex, dwFormatTag, cbFormatSize, fdwSupport, cStandardFormats; char szFormatTag[48]; } FT54A;
typedef struct { DWORD cbStruct, dwFormatTagIndex, dwFormatTag, cbFormatSize, fdwSupport, cStandardFormats; WCHAR szFormatTag[48]; } FT54W;
typedef struct { DWORD cbStruct, dwFormatIndex, dwFormatTag, fdwSupport; W54 *pwfx; DWORD cbwfx; char szFormat[128]; } FD54A;
typedef struct { DWORD cbStruct, dwFormatIndex, dwFormatTag, fdwSupport; W54 *pwfx; DWORD cbwfx; WCHAR szFormat[128]; } FD54W;

/* a format REX converts: what it is, in plain numbers */
typedef struct { int fl, bits, ch; DWORD rate; int align; } F54;   /* fl: 0 integer, 1 float */
static int fmt54(const W54 *w, F54 *f)
{
    WORD tag, bits;
    if (!w) return 0;
    tag = w->tag; bits = w->bits;
    if (tag == 0xFFFE && w->cb >= 22) {                /* WAVEFORMATEXTENSIBLE: the sub-format's first word */
        const BYTE *x = (const BYTE *)w + 18;
        WORD sub = (WORD)(x[6] | (x[7] << 8));
        WORD valid = (WORD)(x[0] | (x[1] << 8));
        if (sub != 1 && sub != 3) return 0;
        tag = sub; (void)valid;
    }
    if (tag == 1) { if (bits != 8 && bits != 16 && bits != 24 && bits != 32) return 0; f->fl = 0; }
    else if (tag == 3) { if (bits != 32) return 0; f->fl = 1; }
    else return 0;
    if (w->ch < 1 || w->ch > 8 || w->rate < 1000 || w->rate > 384000) return 0;
    f->bits = bits; f->ch = w->ch; f->rate = w->rate;
    f->align = w->ch * bits / 8;
    if (w->align && w->align != f->align) return 0;
    return 1;
}

typedef struct {
    DWORD magic; F54 s, d; DWORD open;
    DWORD_PTR cb, inst; DWORD cbtype;                  /* 0 none, 1 window, 3 function, 5 event */
    double pos;                                        /* position between the last source frame and the next */
    float last[8]; int havelast;
    void *mp3; DWORD block; int npcm, ppcm;            /* the decoder, bytes per frame as announced, samples it made and how many were taken */
    short pcm[1152 * 2];
} S54;

static S54 *sv54(HANDLE h)
{
    S54 *s = (S54 *)h;
    if (!s || IsBadReadPtr(s, sizeof *s) || s->magic != A54_MAGIC) return NULL;
    return s;
}
/* an MPEGLAYER3WAVEFORMAT: 1 or 2 channels, the rates of MPEG 1, 2 and 2.5; bytes per frame */
static DWORD ismp354(const W54 *w)
{
    DWORD b;
    if (!w || w->tag != TAGMP3 || w->ch < 1 || w->ch > 2 || w->rate < 8000 || w->rate > 48000) return 0;
    b = (w->cb >= 12 && ((const WORD *)w)[13]) ? ((const WORD *)w)[12] / ((const WORD *)w)[13] : 0;   /* nBlockSize / nFramesPerBlock */
    if (b < 24 || b > 1441) b = w->bps ? w->bps * (w->rate < 32000 ? 576 : 1152) / w->rate : 0;
    return b < 24 ? 24 : b > 1441 ? 1441 : b;
}
/* the system's ACM has no MP3 driver (asked once), so REX's stands in */
static int nomp354(void)
{
    static int known; FT54A t;
    MMRESULT (WINAPI *h)(HANDLE, FT54A *, DWORD);
    if (!known) {
        h = (MMRESULT (WINAPI *)(HANDLE, FT54A *, DWORD))host54("acmFormatTagDetailsA");
        memset(&t, 0, sizeof t); t.cbStruct = sizeof t; t.dwFormatTag = TAGMP3;
        known = h && h(NULL, &t, 1) == MMSYSERR_NOERROR ? 1 : 2;
    }
    return known == 2;
}
/* a driver id or handle, or a stream, of REX */
static int own54(HANDLE x) { return x == A54_DRIVER || x == A54_MP3 || sv54(x) != NULL; }
static void cbk54(S54 *s, UINT msg, LPARAM p1)
{
    typedef void (CALLBACK *CB)(HANDLE, UINT, DWORD_PTR, LPARAM, LPARAM);
    switch (s->cbtype) {
    case 1: PostMessageA((HWND)s->cb, msg, (WPARAM)s, p1); break;
    case 3: ((CB)s->cb)((HANDLE)s, msg, s->inst, p1, 0); break;
    case 5: SetEvent((HANDLE)s->cb); break;
    }
}

/* ---- samples ------------------------------------------------------------- */
static float get54(const BYTE *p, const F54 *f)
{
    switch (f->bits) {
    case 8: return ((int)p[0] - 128) / 128.0f;
    case 16: return (short)(p[0] | (p[1] << 8)) / 32768.0f;
    case 24: { long v = (long)(p[0] | (p[1] << 8) | ((DWORD)p[2] << 16)); if (v & 0x800000L) v -= 0x1000000L; return v / 8388608.0f; }
    default:
        if (f->fl) { float v; memcpy(&v, p, 4); return v; }
        { long v = (long)((DWORD)p[0] | ((DWORD)p[1] << 8) | ((DWORD)p[2] << 16) | ((DWORD)p[3] << 24)); return (float)(v / 2147483648.0); }
    }
}
static void put54(BYTE *p, const F54 *f, float v)
{
    if (!f->fl) { if (v > 1.0f) v = 1.0f; else if (v < -1.0f) v = -1.0f; }
    switch (f->bits) {
    case 8: { int x = (int)(v * 127.0f + (v >= 0 ? 0.5f : -0.5f)) + 128; if (x > 255) x = 255; if (x < 0) x = 0; p[0] = (BYTE)x; break; }
    case 16: { long x = (long)(v * 32767.0f + (v >= 0 ? 0.5f : -0.5f)); p[0] = (BYTE)x; p[1] = (BYTE)(x >> 8); break; }
    case 24: { long x = (long)(v * 8388607.0f + (v >= 0 ? 0.5f : -0.5f)); p[0] = (BYTE)x; p[1] = (BYTE)(x >> 8); p[2] = (BYTE)(x >> 16); break; }
    default:
        if (f->fl) memcpy(p, &v, 4);
        else { double d = v * 2147483647.0; long x = (long)(d + (d >= 0 ? 0.5 : -0.5)); p[0] = (BYTE)x; p[1] = (BYTE)(x >> 8); p[2] = (BYTE)(x >> 16); p[3] = (BYTE)(x >> 24); }
    }
}
/* one source frame in the destination's channels */
static void frame54(const BYTE *p, const S54 *s, float *out)
{
    float in[8]; int c, bs = s->s.bits / 8;
    for (c = 0; c < s->s.ch; c++) in[c] = get54(p + c * bs, &s->s);
    if (s->s.ch == s->d.ch) { for (c = 0; c < s->d.ch; c++) out[c] = in[c]; return; }
    if (s->d.ch == 1) {                                /* down to mono: the average */
        float sum = 0; for (c = 0; c < s->s.ch; c++) sum += in[c]; out[0] = sum / s->s.ch; return;
    }
    if (s->s.ch == 1) { for (c = 0; c < s->d.ch; c++) out[c] = in[0]; return; }
    for (c = 0; c < s->d.ch; c++) out[c] = in[c % s->s.ch];
}
/* frames the destination gets for n source frames (an upper bound) */
static DWORD outframes54(const S54 *s, DWORD n)
{
    double r = (double)s->d.rate / (double)s->s.rate;
    return (DWORD)(n * r) + 2;
}
static void convert54(S54 *s, const BYTE *src, DWORD nsrc, BYTE *dst, DWORD maxout, DWORD *used, DWORD *made)
{
    DWORD i = 0, o = 0; float cur[8], prev[8]; int c;
    double step = (double)s->s.rate / (double)s->d.rate;
    if (s->s.rate == s->d.rate) {                      /* no rate change: frame by frame */
        DWORD n = nsrc < maxout ? nsrc : maxout;
        if (s->s.ch == s->d.ch && s->s.bits == s->d.bits && s->s.fl == s->d.fl) { memcpy(dst, src, n * s->s.align); *used = n; *made = n; return; }
        for (i = 0; i < n; i++) {
            frame54(src + i * s->s.align, s, cur);
            for (c = 0; c < s->d.ch; c++) put54(dst + i * s->d.align + c * (s->d.bits / 8), &s->d, cur[c]);
        }
        *used = n; *made = n; return;
    }
    /* linear interpolation between "prev" (the frame before i) and frame i */
    if (!s->havelast && nsrc) { frame54(src, s, s->last); s->havelast = 1; s->pos = 0; }
    memcpy(prev, s->last, sizeof prev);
    while (i < nsrc && o < maxout) {
        frame54(src + i * s->s.align, s, cur);
        while (s->pos <= 1.0 && o < maxout) {
            float t = (float)s->pos;
            for (c = 0; c < s->d.ch; c++) put54(dst + o * s->d.align + c * (s->d.bits / 8), &s->d, prev[c] + (cur[c] - prev[c]) * t);
            o++;
            s->pos += step;
        }
        if (s->pos <= 1.0) break;                      /* the destination is full */
        s->pos -= 1.0;
        memcpy(prev, cur, sizeof prev);
        i++;
    }
    memcpy(s->last, prev, sizeof prev);
    *used = i; *made = o;
}

/* MP3 to PCM: what is left of the last frame, then frame by frame until the
 * destination is full or the source is used up.  The rest of the source stays
 * in the decoder as far as it has room (8 KB): programs written for a constant
 * bit rate do not look at cbSrcLengthUsed.  In the last call, which says so
 * (ACM_STREAMCONVERTF_END), a byte is not used before all the others are
 * played, so that a program that does look comes back for what is left. */
static void mp3conv54(S54 *s, const BYTE *src, DWORD nsrc, BYTE *dst, DWORD maxout, DWORD *used, DWORD *made, int last)
{
    DWORD in = 0, o = 0, u, m, back = last && nsrc;
    for (;;) {
        DWORD rate; int ch;
        if (s->ppcm < s->npcm) {
            convert54(s, (BYTE *)(s->pcm + s->ppcm * s->s.ch), (DWORD)(s->npcm - s->ppcm), dst + o * s->d.align, maxout - o, &u, &m);
            s->ppcm += (int)u; o += m;
        }
        in += rexsh_mp3_feed(s->mp3, src + in, nsrc - in - back);
        if (s->ppcm < s->npcm || o >= maxout) break;   /* full */
        s->ppcm = 0; s->npcm = rexsh_mp3_frame(s->mp3, s->pcm, &rate, &ch, last && in == nsrc);
        if (!s->npcm) {
            if (in + back < nsrc) continue;
            if (!back) break;
            back = 0; continue;
        }
        if (rate != s->s.rate || ch != s->s.ch) { s->s.rate = rate; s->s.ch = ch; s->s.align = ch * 2; s->havelast = 0; s->pos = 0; }
    }
    *used = in; *made = o;
}

/* ---- streams ----------------------------------------------------------------- */
REXAPI MMRESULT WINAPI rex_acmStreamOpen(HANDLE *out, HANDLE drv, W54 *src, W54 *dst, void *filter, DWORD_PTR cb, DWORD_PTR inst, DWORD fl)
{
    HOST54(MMRESULT, (HANDLE *, HANDLE, W54 *, W54 *, void *, DWORD_PTR, DWORD_PTR, DWORD), "acmStreamOpen");
    F54 fs, fd; S54 *s; DWORD block;
    if (h && !own54(drv)) {
        MMRESULT r = h(out, drv, src, dst, filter, cb, inst, fl);
        if (r != A54_NOTPOSSIBLE || drv || filter || !dst || !ismp354(src) || !nomp354()) return r;
    }
    if (out) *out = NULL;
    if (!src || !dst) return MMSYSERR_INVALPARAM;
    if (filter) return A54_NOTPOSSIBLE;                /* no filters */
    block = drv == A54_DRIVER ? 0 : ismp354(src);
    if (block) { fs.fl = 0; fs.bits = 16; fs.ch = src->ch; fs.rate = src->rate; fs.align = src->ch * 2; }
    else if (drv == A54_MP3 || !fmt54(src, &fs)) return A54_NOTPOSSIBLE;
    if (!fmt54(dst, &fd)) return A54_NOTPOSSIBLE;
    if (fl & 1) return MMSYSERR_NOERROR;               /* ACM_STREAMOPENF_QUERY */
    if (!out) return MMSYSERR_INVALPARAM;
    s = (S54 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *s);
    if (!s) return MMSYSERR_NOMEM;
    s->magic = A54_MAGIC; s->s = fs; s->d = fd; s->open = fl;
    s->cb = cb; s->inst = inst; s->cbtype = (fl >> 16) & 7;
    s->block = block;
    if (block && (s->mp3 = rexsh_mp3_open()) == NULL) { HeapFree(GetProcessHeap(), 0, s); return MMSYSERR_NOMEM; }
    *out = (HANDLE)s;
    if (fl & 2) cbk54(s, 0x3D4 /* MM_ACM_OPEN */, 0);  /* ACM_STREAMOPENF_ASYNC */
    return MMSYSERR_NOERROR;
}
REXAPI MMRESULT WINAPI rex_acmStreamClose(HANDLE hs, DWORD fl)
{
    HOST54(MMRESULT, (HANDLE, DWORD), "acmStreamClose");
    S54 *s;
    if (h && !own54(hs)) return h(hs, fl);
    s = sv54(hs);
    if (!s) return MMSYSERR_INVALHANDLE;
    if (s->open & 2) cbk54(s, 0x3D5 /* MM_ACM_CLOSE */, 0);
    s->magic = 0;
    rexsh_mp3_close(s->mp3);
    HeapFree(GetProcessHeap(), 0, s);
    return MMSYSERR_NOERROR;
}
REXAPI MMRESULT WINAPI rex_acmStreamSize(HANDLE hs, DWORD in, LPDWORD outb, DWORD fl)
{
    HOST54(MMRESULT, (HANDLE, DWORD, LPDWORD, DWORD), "acmStreamSize");
    S54 *s;
    if (h && !own54(hs)) return h(hs, in, outb, fl);
    s = sv54(hs);
    if (!s) return MMSYSERR_INVALHANDLE;
    if (!outb) return MMSYSERR_INVALPARAM;
    if (s->mp3) {                                      /* two frames more than the bytes make (the rest of the buffer before), and half the announced frame size: variable bit rate */
        DWORD spf = s->s.rate < 32000 ? 576 : 1152;
        if (!in) { *outb = 0; return A54_NOTPOSSIBLE; }
        if ((fl & 0xF) == 0) *outb = outframes54(s, (in * 2 / s->block + 2) * spf) * s->d.align;
        else {
            double n = (double)(in / s->d.align) * s->s.rate / s->d.rate / spf;
            *outb = n < 3.0 ? s->block : (DWORD)(n - 2.0) * s->block;
        }
        return MMSYSERR_NOERROR;
    }
    if ((fl & 0xF) == 0) {                             /* ACM_STREAMSIZEF_SOURCE: room the destination needs */
        DWORD n = in / s->s.align;
        if (!n) { *outb = 0; return A54_NOTPOSSIBLE; }
        *outb = outframes54(s, n) * s->d.align;
    } else {                                           /* DESTINATION: source that fills it */
        DWORD n = in / s->d.align;
        double r = (double)s->s.rate / (double)s->d.rate;
        if (!n) { *outb = 0; return A54_NOTPOSSIBLE; }
        *outb = ((DWORD)(n * r)) * s->s.align;
        if (!*outb) *outb = s->s.align;
    }
    return MMSYSERR_NOERROR;
}
REXAPI MMRESULT WINAPI rex_acmStreamPrepareHeader(HANDLE hs, H54 *hd, DWORD fl)
{
    HOST54(MMRESULT, (HANDLE, H54 *, DWORD), "acmStreamPrepareHeader");
    if (h && !own54(hs)) return h(hs, hd, fl);
    if (!sv54(hs)) return MMSYSERR_INVALHANDLE;
    if (!hd || hd->cbStruct < (DWORD)((BYTE *)&hd->reserved - (BYTE *)hd) || !hd->pbSrc || !hd->pbDst) return MMSYSERR_INVALPARAM;
    hd->fdwStatus = (hd->fdwStatus & ~A54_DONE) | A54_PREP;
    return MMSYSERR_NOERROR;
}
REXAPI MMRESULT WINAPI rex_acmStreamUnprepareHeader(HANDLE hs, H54 *hd, DWORD fl)
{
    HOST54(MMRESULT, (HANDLE, H54 *, DWORD), "acmStreamUnprepareHeader");
    if (h && !own54(hs)) return h(hs, hd, fl);
    if (!sv54(hs)) return MMSYSERR_INVALHANDLE;
    if (!hd) return MMSYSERR_INVALPARAM;
    if (!(hd->fdwStatus & A54_PREP)) return A54_UNPREPARED;
    hd->fdwStatus &= ~A54_PREP;
    return MMSYSERR_NOERROR;
}
static void restart54(S54 *s) { s->havelast = 0; s->pos = 0; s->npcm = s->ppcm = 0; rexsh_mp3_reset(s->mp3); }
REXAPI MMRESULT WINAPI rex_acmStreamConvert(HANDLE hs, H54 *hd, DWORD fl)
{
    HOST54(MMRESULT, (HANDLE, H54 *, DWORD), "acmStreamConvert");
    S54 *s; DWORD used = 0, made = 0, nsrc, maxout;
    if (h && !own54(hs)) return h(hs, hd, fl);
    s = sv54(hs);
    if (!s) return MMSYSERR_INVALHANDLE;
    if (!hd) return MMSYSERR_INVALPARAM;
    if (!(hd->fdwStatus & A54_PREP)) return A54_UNPREPARED;
    if (fl & 0x10) restart54(s);                       /* ACM_STREAMCONVERTF_START */
    if (s->mp3) {
        mp3conv54(s, hd->pbSrc, hd->cbSrcLength, hd->pbDst, hd->cbDstLength / s->d.align, &used, &made, (fl & 0x20) != 0);   /* ACM_STREAMCONVERTF_END */
        hd->cbSrcLengthUsed = used; hd->cbDstLengthUsed = made * s->d.align;
        hd->fdwStatus |= A54_DONE;
        if (s->open & 2) cbk54(s, 0x3D3 /* MM_ACM_DONE */, (LPARAM)hd);
        return MMSYSERR_NOERROR;
    }
    nsrc = hd->cbSrcLength / s->s.align;
    maxout = hd->cbDstLength / s->d.align;
    convert54(s, hd->pbSrc, nsrc, hd->pbDst, maxout, &used, &made);
    hd->cbSrcLengthUsed = used * s->s.align;
    hd->cbDstLengthUsed = made * s->d.align;
    if (fl & 0x20) { s->havelast = 0; s->pos = 0; }    /* ACM_STREAMCONVERTF_END */
    hd->fdwStatus |= A54_DONE;
    if (s->open & 2) cbk54(s, 0x3D3 /* MM_ACM_DONE */, (LPARAM)hd);
    return MMSYSERR_NOERROR;
}
REXAPI MMRESULT WINAPI rex_acmStreamReset(HANDLE hs, DWORD fl)
{
    HOST54(MMRESULT, (HANDLE, DWORD), "acmStreamReset");
    S54 *s;
    if (h && !own54(hs)) return h(hs, fl);
    s = sv54(hs);
    if (!s) return MMSYSERR_INVALHANDLE;
    restart54(s);                                      /* conversions are synchronous: nothing queued */
    return MMSYSERR_NOERROR;
}
REXAPI MMRESULT WINAPI rex_acmStreamMessage(HANDLE hs, UINT m, LPARAM a, LPARAM b)
{
    HOST54(MMRESULT, (HANDLE, UINT, LPARAM, LPARAM), "acmStreamMessage");
    (void)a; (void)b;
    if (h && !own54(hs)) return h(hs, m, a, b);
    return sv54(hs) ? MMSYSERR_NOTSUPPORTED : MMSYSERR_INVALHANDLE;
}

/* ---- formats ------------------------------------------------------------------ */
static const DWORD rates54[] = { 8000, 11025, 16000, 22050, 32000, 44100, 48000 };
#define NFMT54 (7 * 2 * 2)                             /* rates x {8,16} bits x {mono, stereo} */
static void stdfmt54(int k, W54 *w)
{
    w->tag = 1; w->rate = rates54[k / 4]; w->bits = (WORD)((k & 2) ? 16 : 8); w->ch = (WORD)((k & 1) ? 2 : 1);
    w->align = (WORD)(w->ch * w->bits / 8); w->bps = w->rate * w->align; w->cb = 0;
}
static void fmtname54(const W54 *w, char *out)
{
    if (w->tag == TAGMP3) {
        wsprintfA(out, "%lu kBit/s, %lu Hz, %s", (unsigned long)(w->bps / 125), (unsigned long)w->rate, w->ch == 1 ? "Mono" : "Stereo");
        return;
    }
    wsprintfA(out, "%lu.%03lu kHz, %u Bit, %s", (unsigned long)(w->rate / 1000), (unsigned long)(w->rate % 1000),
              w->bits, w->ch == 1 ? "Mono" : w->ch == 2 ? "Stereo" : "Multichannel");
}

REXAPI MMRESULT WINAPI rex_acmFormatSuggest(HANDLE drv, W54 *src, W54 *dst, DWORD cb, DWORD fl)
{
    HOST54(MMRESULT, (HANDLE, W54 *, W54 *, DWORD, DWORD), "acmFormatSuggest");
    F54 f; W54 r;
    if (h && !own54(drv)) {
        MMRESULT e = h(drv, src, dst, cb, fl);
        if (e != A54_NOTPOSSIBLE || drv || !dst || !ismp354(src) || !nomp354()) return e;
    }
    if (!src || !dst || cb < 16) return MMSYSERR_INVALPARAM;
    if (drv != A54_DRIVER && ismp354(src)) { f.fl = 0; f.bits = 16; f.ch = src->ch; f.rate = src->rate; }
    else if (drv == A54_MP3 || !fmt54(src, &f)) return A54_NOTPOSSIBLE;
    if ((fl & 0x10000) && dst->tag != 1) return A54_NOTPOSSIBLE;   /* only PCM out */
    r.tag = 1;
    r.ch = (fl & 0x20000) ? dst->ch : (WORD)f.ch;
    r.rate = (fl & 0x40000) ? dst->rate : f.rate;
    r.bits = (fl & 0x80000) ? dst->bits : (WORD)(f.bits > 16 || f.fl ? 16 : f.bits);
    if (r.bits != 8 && r.bits != 16 && r.bits != 24 && r.bits != 32) return A54_NOTPOSSIBLE;
    if (r.ch < 1 || r.ch > 8) return A54_NOTPOSSIBLE;
    r.align = (WORD)(r.ch * r.bits / 8); r.bps = r.rate * r.align; r.cb = 0;
    memcpy(dst, &r, cb >= 18 ? 18 : 16);
    return MMSYSERR_NOERROR;
}

#define SUP54 0x00000003UL                             /* ACMDRIVERDETAILS_SUPPORTF_CODEC | CONVERTER */

/* a driver's format tags in its own order (NULL: of all drivers); 0 behind the last */
static DWORD tag54(HANDLE drv, DWORD i)
{
    if (drv == A54_DRIVER) return i == 0 ? 1 : 0;
    if (drv == A54_MP3) return i == 0 ? TAGMP3 : i == 1 ? 1 : 0;
    return i == 0 ? 1 : i == 1 ? TAGMP3 : 0;
}
static MMRESULT tagdet54(HANDLE drv, void *d, DWORD fl, int wide)
{
    FT54A *a = (FT54A *)d; DWORD i, tag; const char *nm;
    if (!d || a->cbStruct < 24) return MMSYSERR_INVALPARAM;
    switch (fl & 0xF) {
    case 0: i = a->dwFormatTagIndex; if (i > 1) return A54_NOTPOSSIBLE; break;             /* INDEX */
    case 2: if (a->dwFormatTag == 0 || a->dwFormatTag == 0xFFFFFFFFUL) { i = tag54(drv, 0) == TAGMP3 ? 0 : tag54(drv, 1) == TAGMP3 ? 1 : 0; break; }   /* LARGESTSIZE; one tag of it: */
        /* fall through */
    case 1: for (i = 0; tag54(drv, i) && tag54(drv, i) != a->dwFormatTag; i++) {} break;   /* FORMATTAG */
    default: return MMSYSERR_INVALFLAG;
    }
    if ((tag = tag54(drv, i)) == 0) return A54_NOTPOSSIBLE;
    a->dwFormatTagIndex = i; a->dwFormatTag = tag;
    if (tag == 1) { a->cbFormatSize = 16; a->fdwSupport = drv == A54_MP3 ? 1 : SUP54; a->cStandardFormats = NFMT54; nm = "PCM"; }
    else { a->cbFormatSize = 30; a->fdwSupport = 1; a->cStandardFormats = 0; nm = "MPEG Layer-3"; }   /* ACMDRIVERDETAILS_SUPPORTF_CODEC */
    if (wide) { if (a->cbStruct >= sizeof(FT54W)) MultiByteToWideChar(CP_ACP, 0, nm, -1, ((FT54W *)d)->szFormatTag, 48); }
    else if (a->cbStruct >= sizeof(FT54A)) strcpy(a->szFormatTag, nm);
    return MMSYSERR_NOERROR;
}
/* the system's own answer first; MP3 from here when it has none */
#define TAGDET54(T, name, wide) \
REXAPI MMRESULT WINAPI rex_##name(HANDLE drv, T *d, DWORD fl) \
{ \
    HOST54(MMRESULT, (HANDLE, T *, DWORD), #name); DWORD was = d ? d->dwFormatTag : 0; MMRESULT r; \
    if (h && !own54(drv)) { \
        r = h(drv, d, fl); \
        if (r != A54_NOTPOSSIBLE || drv || !d || (fl & 0xF) != 1 || was != TAGMP3) return r; \
        d->dwFormatTag = was; \
    } \
    return tagdet54(drv, d, fl, wide); \
}
TAGDET54(FT54A, acmFormatTagDetailsA, 0)
TAGDET54(FT54W, acmFormatTagDetailsW, 1)

typedef BOOL (CALLBACK *TAGCB54)(HANDLE, void *, DWORD_PTR, DWORD);
static MMRESULT tagenum54(HANDLE drv, void *d, TAGCB54 cb, DWORD_PTR inst, int wide, DWORD first)
{
    FT54A *a = (FT54A *)d; DWORD i, n = a ? a->cbStruct : 0;
    if (!d || !cb || a->cbStruct < 24) return MMSYSERR_INVALPARAM;
    for (i = first; tag54(drv, i); i++) {
        a->cbStruct = n; a->dwFormatTagIndex = i;
        if (tagdet54(drv, d, 0, wide) == MMSYSERR_NOERROR && !cb(a->dwFormatTag == TAGMP3 || drv == A54_MP3 ? A54_MP3 : A54_DRIVER, d, inst, a->fdwSupport)) break;
    }
    return MMSYSERR_NOERROR;
}
/* the program's callback over the system's enumeration: did it ask to stop? */
typedef struct { FARPROC cb; DWORD_PTR inst; int stop; } EN54;
static BOOL CALLBACK tagnext54(HANDLE id, void *d, DWORD_PTR inst, DWORD sup)
{ EN54 *e = (EN54 *)inst; BOOL r = ((TAGCB54)e->cb)(id, d, e->inst, sup); if (!r) e->stop = 1; return r; }
#define TAGENUM54(T, name, wide) \
REXAPI MMRESULT WINAPI rex_##name(HANDLE drv, T *d, TAGCB54 cb, DWORD_PTR inst, DWORD fl) \
{ \
    HOST54(MMRESULT, (HANDLE, T *, TAGCB54, DWORD_PTR, DWORD), #name); MMRESULT r; EN54 e; \
    if (!h || own54(drv)) return tagenum54(drv, d, cb, inst, wide, 0); \
    if (!cb || drv || !nomp354()) return h(drv, d, cb, inst, fl); \
    e.cb = (FARPROC)cb; e.inst = inst; e.stop = 0; \
    r = h(drv, d, tagnext54, (DWORD_PTR)&e, fl); \
    return (r != MMSYSERR_NOERROR || e.stop) ? r : tagenum54(NULL, d, cb, inst, wide, 1); \
}
TAGENUM54(FT54A, acmFormatTagEnumA, 0)
TAGENUM54(FT54W, acmFormatTagEnumW, 1)

static void fdname54(void *d, const W54 *w, int wide)
{
    char nm[128]; FD54A *a = (FD54A *)d;
    fmtname54(w, nm);
    if (wide) { if (a->cbStruct >= sizeof(FD54W)) MultiByteToWideChar(CP_ACP, 0, nm, -1, ((FD54W *)d)->szFormat, 128); }
    else if (a->cbStruct >= sizeof(FD54A)) strcpy(a->szFormat, nm);
}
static MMRESULT fmtdet54(HANDLE drv, void *d, DWORD fl, int wide)
{
    FD54A *a = (FD54A *)d; W54 w;
    if (!d || a->cbStruct < 24 || !a->pwfx || a->cbwfx < 16) return MMSYSERR_INVALPARAM;
    if ((fl & 0xF) == 0) {                             /* ACM_FORMATDETAILSF_INDEX */
        if (a->dwFormatTag != 1 || a->dwFormatIndex >= NFMT54) return A54_NOTPOSSIBLE;
        stdfmt54((int)a->dwFormatIndex, &w);
        memcpy(a->pwfx, &w, a->cbwfx >= 18 ? 18 : 16);
    } else if ((fl & 0xF) == 1) {                      /* FORMAT: describe the one given */
        F54 f;
        if (!fmt54(a->pwfx, &f) && (drv == A54_DRIVER || a->cbwfx < 18 || !ismp354(a->pwfx))) return A54_NOTPOSSIBLE;
        memcpy(&w, a->pwfx, 16); w.cb = 0;
    } else return MMSYSERR_INVALFLAG;
    a->dwFormatTag = a->pwfx->tag; a->fdwSupport = a->dwFormatTag == TAGMP3 || drv == A54_MP3 ? 1 : SUP54;
    fdname54(d, &w, wide);
    return MMSYSERR_NOERROR;
}
#define FMTDET54(T, name, wide) \
REXAPI MMRESULT WINAPI rex_##name(HANDLE drv, T *d, DWORD fl) \
{ \
    HOST54(MMRESULT, (HANDLE, T *, DWORD), #name); \
    if (h && !own54(drv)) { \
        MMRESULT r = h(drv, d, fl); \
        if (r != A54_NOTPOSSIBLE || drv || !d || (fl & 0xF) != 1 || !d->pwfx || d->pwfx->tag != TAGMP3) return r; \
    } \
    return fmtdet54(drv, d, fl, wide); \
}
FMTDET54(FD54A, acmFormatDetailsA, 0)
FMTDET54(FD54W, acmFormatDetailsW, 1)

typedef BOOL (CALLBACK *FMTCB54)(HANDLE, void *, DWORD_PTR, DWORD);
/* does standard format k pass the enumeration filter fl (with the format in want)? */
static int pass54(int k, DWORD fl, const W54 *want)
{
    W54 w; F54 f;
    stdfmt54(k, &w);
    if (!(fl & 0x00FF0000UL)) return 1;
    if (!want) return 0;
    if ((fl & 0x10000) && want->tag != 1 && want->tag != 3 && want->tag != 0xFFFE) return 0;
    if ((fl & 0x20000) && w.ch != want->ch) return 0;
    if ((fl & 0x40000) && w.rate != want->rate) return 0;
    if ((fl & 0x80000) && w.bits != want->bits) return 0;
    if ((fl & 0x300000) && !fmt54(want, &f)) return 0;  /* CONVERT / SUGGEST: from a format REX converts */
    return 1;
}
static MMRESULT fmtenum54(HANDLE drv, void *d, FMTCB54 cb, DWORD_PTR inst, DWORD fl, int wide)
{
    FD54A *a = (FD54A *)d; W54 want; int k, have, mp3 = 0;
    if (!d || !cb || a->cbStruct < 24 || !a->pwfx || a->cbwfx < 16) return MMSYSERR_INVALPARAM;
    if (fl & 0x00400000UL) return MMSYSERR_NOERROR;    /* HARDWARE: none */
    have = fl & 0x00FF0000UL;
    if (have) memcpy(&want, a->pwfx, 16);
    if ((fl & 0x300000) && drv != A54_DRIVER && a->cbwfx >= 18 && ismp354(a->pwfx)) { fl &= ~0x310000UL; mp3 = 1; }   /* what an MP3 can become: the PCM formats */
    if (drv == A54_MP3 && (fl & 0x300000)) return MMSYSERR_NOERROR;
    for (k = 0; k < NFMT54; k++) {
        W54 w;
        if (!pass54(k, fl, have ? &want : NULL)) continue;
        stdfmt54(k, &w);
        memcpy(a->pwfx, &w, a->cbwfx >= 18 ? 18 : 16);
        a->dwFormatIndex = (DWORD)k; a->dwFormatTag = 1; a->fdwSupport = drv == A54_MP3 || mp3 ? 1 : SUP54;
        fdname54(d, &w, wide);
        if (!cb(drv == A54_MP3 || mp3 ? A54_MP3 : A54_DRIVER, d, inst, a->fdwSupport)) break;
    }
    return MMSYSERR_NOERROR;
}
REXAPI MMRESULT WINAPI rex_acmFormatEnumA(HANDLE drv, FD54A *d, FMTCB54 cb, DWORD_PTR inst, DWORD fl)
{ HOST54(MMRESULT, (HANDLE, FD54A *, FMTCB54, DWORD_PTR, DWORD), "acmFormatEnumA"); if (h && !own54(drv)) return h(drv, d, cb, inst, fl); return fmtenum54(drv, d, cb, inst, fl, 0); }
REXAPI MMRESULT WINAPI rex_acmFormatEnumW(HANDLE drv, FD54W *d, FMTCB54 cb, DWORD_PTR inst, DWORD fl)
{ HOST54(MMRESULT, (HANDLE, FD54W *, FMTCB54, DWORD_PTR, DWORD), "acmFormatEnumW"); if (h && !own54(drv)) return h(drv, d, cb, inst, fl); return fmtenum54(drv, d, cb, inst, fl, 1); }

/* acmFormatChoose: a list of the PCM formats */
typedef struct {
    DWORD cbStruct, fdwStyle; HWND hwndOwner; W54 *pwfx; DWORD cbwfx; LPCSTR pszTitle;
    char szFormatTag[48]; char szFormat[128]; LPSTR pszName; DWORD cchName; DWORD fdwEnum; W54 *pwfxEnum;
    HINSTANCE hInstance; LPCSTR pszTemplateName; LPARAM lCustData; void *pfnHook;
} FC54A;
typedef struct {
    DWORD cbStruct, fdwStyle; HWND hwndOwner; W54 *pwfx; DWORD cbwfx; LPCWSTR pszTitle;
    WCHAR szFormatTag[48]; WCHAR szFormat[128]; LPWSTR pszName; DWORD cchName; DWORD fdwEnum; W54 *pwfxEnum;
    HINSTANCE hInstance; LPCWSTR pszTemplateName; LPARAM lCustData; void *pfnHook;
} FC54W;
typedef struct { DWORD fl; W54 want; int have; int chosen; W54 init; int hasinit; const char *title; } C54;

static BOOL CALLBACK choose54(HWND d, UINT m, WPARAM wp, LPARAM lp)
{
    C54 *c = (C54 *)GetPropA(d, "RexAcm");
    switch (m) {
    case WM_INITDIALOG: {
        int k, sel = -1;
        c = (C54 *)lp; SetPropA(d, "RexAcm", (HANDLE)c);
        if (c->title) SetWindowTextA(d, c->title);
        SendDlgItemMessageA(d, 101, CB_ADDSTRING, 0, (LPARAM)"PCM");
        SendDlgItemMessageA(d, 101, CB_SETCURSEL, 0, 0);
        for (k = 0; k < NFMT54; k++) {
            W54 w; char nm[128]; LRESULT i;
            if (!pass54(k, c->fl, c->have ? &c->want : NULL)) continue;
            stdfmt54(k, &w); fmtname54(&w, nm);
            i = SendDlgItemMessageA(d, 102, LB_ADDSTRING, 0, (LPARAM)nm);
            SendDlgItemMessageA(d, 102, LB_SETITEMDATA, (WPARAM)i, (LPARAM)k);
            if (c->hasinit && w.rate == c->init.rate && w.bits == c->init.bits && w.ch == c->init.ch) sel = (int)i;
        }
        SendDlgItemMessageA(d, 102, LB_SETCURSEL, (WPARAM)(sel >= 0 ? sel : 0), 0);
        return TRUE; }
    case WM_COMMAND:
        if (LOWORD(wp) == IDOK || (LOWORD(wp) == 102 && HIWORD(wp) == LBN_DBLCLK)) {
            LRESULT i = SendDlgItemMessageA(d, 102, LB_GETCURSEL, 0, 0);
            if (i < 0) { MessageBeep(MB_ICONEXCLAMATION); return TRUE; }
            c->chosen = (int)SendDlgItemMessageA(d, 102, LB_GETITEMDATA, (WPARAM)i, 0);
            RemovePropA(d, "RexAcm"); EndDialog(d, IDOK); return TRUE;
        }
        if (LOWORD(wp) == IDCANCEL) { RemovePropA(d, "RexAcm"); EndDialog(d, IDCANCEL); return TRUE; }
        break;
    case WM_CLOSE: RemovePropA(d, "RexAcm"); EndDialog(d, IDCANCEL); return TRUE;
    }
    return FALSE;
}
typedef struct { WORD *p; } T54;
static void tw54(T54 *t, WORD w) { *t->p++ = w; }
static void ts54(T54 *t, const char *s) { do *t->p++ = (WORD)(unsigned char)*s; while (*s++); }
static void item54(T54 *t, DWORD st, int x, int y, int cx, int cy, WORD id, WORD cls, const char *txt)
{
    if (((ULONG_PTR)t->p) & 2) *t->p++ = 0;
    tw54(t, LOWORD(st)); tw54(t, HIWORD(st)); tw54(t, 0); tw54(t, 0);
    tw54(t, (WORD)x); tw54(t, (WORD)y); tw54(t, (WORD)cx); tw54(t, (WORD)cy); tw54(t, id);
    tw54(t, 0xFFFF); tw54(t, cls); ts54(t, txt); tw54(t, 0);
}
static MMRESULT choose54run(HWND owner, C54 *c, W54 *out, DWORD cbout, char *fmtname)
{
    WORD *buf = (WORD *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 1024);
    T54 t; DWORD ds = DS_MODALFRAME | DS_SETFONT | WS_POPUP | WS_CAPTION | WS_SYSMENU; INT_PTR r;
    if (!buf) return MMSYSERR_NOMEM;
    t.p = buf;
    tw54(&t, LOWORD(ds)); tw54(&t, HIWORD(ds)); tw54(&t, 0); tw54(&t, 0); tw54(&t, 6);
    tw54(&t, 0); tw54(&t, 0); tw54(&t, 200); tw54(&t, 150); tw54(&t, 0); tw54(&t, 0);
    ts54(&t, "Sound Selection"); tw54(&t, 8); ts54(&t, "MS Sans Serif");
    item54(&t, WS_CHILD | WS_VISIBLE | SS_LEFT, 7, 9, 40, 10, 0xFFFF, 0x0082, "&Format:");
    item54(&t, WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST, 50, 7, 143, 60, 101, 0x0085, "");
    item54(&t, WS_CHILD | WS_VISIBLE | SS_LEFT, 7, 25, 60, 10, 0xFFFF, 0x0082, "&Attributes:");
    item54(&t, WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_BORDER | WS_VSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT, 7, 37, 186, 86, 102, 0x0083, "");
    item54(&t, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON, 87, 129, 50, 14, IDOK, 0x0080, "OK");
    item54(&t, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, 143, 129, 50, 14, IDCANCEL, 0x0080, "Cancel");
    c->chosen = -1;
    r = DialogBoxIndirectParamA(GetModuleHandleA(NULL), (LPCDLGTEMPLATEA)buf, owner, (DLGPROC)choose54, (LPARAM)c);
    HeapFree(GetProcessHeap(), 0, buf);
    if (r != IDOK || c->chosen < 0) return A54_CANCELED;
    {
        W54 w; stdfmt54(c->chosen, &w);
        if (cbout < 16) return MMSYSERR_INVALPARAM;
        memcpy(out, &w, cbout >= 18 ? 18 : 16);
        if (fmtname) fmtname54(&w, fmtname);
    }
    return MMSYSERR_NOERROR;
}
REXAPI MMRESULT WINAPI rex_acmFormatChooseA(FC54A *fc)
{
    HOST54(MMRESULT, (FC54A *), "acmFormatChooseA");
    C54 c; MMRESULT r;
    if (h) return h(fc);
    if (!fc || fc->cbStruct < sizeof *fc || !fc->pwfx) return MMSYSERR_INVALPARAM;
    memset(&c, 0, sizeof c);
    c.fl = fc->fdwEnum; c.title = fc->pszTitle;
    if (fc->pwfxEnum) { memcpy(&c.want, fc->pwfxEnum, 16); c.have = 1; }
    if ((fc->fdwStyle & 0x40) && fc->cbwfx >= 16) { memcpy(&c.init, fc->pwfx, 16); c.hasinit = 1; }   /* INITTOWFXSTRUCT */
    r = choose54run(fc->hwndOwner, &c, fc->pwfx, fc->cbwfx, fc->szFormat);
    if (r == MMSYSERR_NOERROR) strcpy(fc->szFormatTag, "PCM");
    return r;
}
REXAPI MMRESULT WINAPI rex_acmFormatChooseW(FC54W *fc)
{
    HOST54(MMRESULT, (FC54W *), "acmFormatChooseW");
    C54 c; MMRESULT r; char nm[128], title[256];
    if (h) return h(fc);
    if (!fc || fc->cbStruct < sizeof *fc || !fc->pwfx) return MMSYSERR_INVALPARAM;
    memset(&c, 0, sizeof c);
    c.fl = fc->fdwEnum;
    if (fc->pszTitle) { WideCharToMultiByte(CP_ACP, 0, fc->pszTitle, -1, title, sizeof title, NULL, NULL); c.title = title; }
    if (fc->pwfxEnum) { memcpy(&c.want, fc->pwfxEnum, 16); c.have = 1; }
    if ((fc->fdwStyle & 0x40) && fc->cbwfx >= 16) { memcpy(&c.init, fc->pwfx, 16); c.hasinit = 1; }
    r = choose54run(fc->hwndOwner, &c, fc->pwfx, fc->cbwfx, nm);
    if (r == MMSYSERR_NOERROR) {
        MultiByteToWideChar(CP_ACP, 0, nm, -1, fc->szFormat, 128);
        MultiByteToWideChar(CP_ACP, 0, "PCM", -1, fc->szFormatTag, 48);
    }
    return r;
}

/* ---- the drivers ------------------------------------------------------------ */
typedef BOOL (CALLBACK *DRVCB54)(HANDLE, DWORD_PTR, DWORD);
static BOOL CALLBACK drvnext54(HANDLE id, DWORD_PTR inst, DWORD sup)
{ EN54 *e = (EN54 *)inst; BOOL r = ((DRVCB54)e->cb)(id, e->inst, sup); if (!r) e->stop = 1; return r; }
REXAPI MMRESULT WINAPI rex_acmDriverEnum(DRVCB54 cb, DWORD_PTR inst, DWORD fl)
{
    HOST54(MMRESULT, (DRVCB54, DWORD_PTR, DWORD), "acmDriverEnum");
    if (h) {
        EN54 e; MMRESULT r;
        if (!cb || !nomp354()) return h(cb, inst, fl);
        e.cb = (FARPROC)cb; e.inst = inst; e.stop = 0;
        r = h(drvnext54, (DWORD_PTR)&e, fl);
        if (r == MMSYSERR_NOERROR && !e.stop) cb(A54_MP3, inst, 1);
        return r;
    }
    if (!cb) return MMSYSERR_INVALPARAM;
    if (cb(A54_DRIVER, inst, SUP54)) cb(A54_MP3, inst, 1);
    return MMSYSERR_NOERROR;
}
typedef struct {
    DWORD cbStruct, fccType, fccComp; WORD wMid, wPid; DWORD vdwACM, vdwDriver, fdwSupport, cFormatTags, cFilterTags; HICON hicon;
    char szShortName[32], szLongName[128], szCopyright[80], szLicensing[128], szFeatures[512];
} DD54A;
typedef struct {
    DWORD cbStruct, fccType, fccComp; WORD wMid, wPid; DWORD vdwACM, vdwDriver, fdwSupport, cFormatTags, cFilterTags; HICON hicon;
    WCHAR szShortName[32], szLongName[128], szCopyright[80], szLicensing[128], szFeatures[512];
} DD54W;
static MMRESULT drvdet54(HANDLE id, void *d, int wide)
{
    DD54A *a = (DD54A *)d;
    static const char *const names[2][5] = {
        { "PCM Converter", "Microsoft PCM Converter (RetroExtender)", "", "", "Converts PCM: sample rate, bits per sample, channels" },
        { "MPEG Layer-3", "MPEG Layer-3 decoder (RetroExtender)", "Copyright (C) 2000-2004 Underbit Technologies, Inc.", "GNU General Public License, version 2", "Decodes MPEG audio layer 3 to PCM (libmad)" } };
    const char *const *s = names[id == A54_MP3];
    if (id != A54_DRIVER && id != A54_MP3) return MMSYSERR_INVALHANDLE;
    if (!d || a->cbStruct < 44) return MMSYSERR_INVALPARAM;
    a->fccType = 0x63647561UL; a->fccComp = 0;          /* 'audc' */
    a->wMid = 1; a->wPid = (WORD)(id == A54_MP3 ? 0xFFFF : 13); a->vdwACM = 0x04000000UL; a->vdwDriver = 0x04000000UL;   /* MM_MICROSOFT, MM_MSFT_ACM_PCM / PID_UNMAPPED */
    a->fdwSupport = id == A54_MP3 ? 1 : SUP54; a->cFormatTags = id == A54_MP3 ? 2 : 1; a->cFilterTags = 0; a->hicon = NULL;
    if (wide && a->cbStruct >= sizeof(DD54W)) {
        DD54W *w = (DD54W *)d;
        MultiByteToWideChar(CP_ACP, 0, s[0], -1, w->szShortName, 32); MultiByteToWideChar(CP_ACP, 0, s[1], -1, w->szLongName, 128);
        MultiByteToWideChar(CP_ACP, 0, s[2], -1, w->szCopyright, 80); MultiByteToWideChar(CP_ACP, 0, s[3], -1, w->szLicensing, 128);
        MultiByteToWideChar(CP_ACP, 0, s[4], -1, w->szFeatures, 512);
    } else if (!wide && a->cbStruct >= sizeof(DD54A)) {
        strcpy(a->szShortName, s[0]); strcpy(a->szLongName, s[1]); strcpy(a->szCopyright, s[2]); strcpy(a->szLicensing, s[3]); strcpy(a->szFeatures, s[4]);
    }
    return MMSYSERR_NOERROR;
}
REXAPI MMRESULT WINAPI rex_acmDriverDetailsA(HANDLE id, DD54A *d, DWORD fl)
{ HOST54(MMRESULT, (HANDLE, DD54A *, DWORD), "acmDriverDetailsA"); if (h && !own54(id)) return h(id, d, fl); return drvdet54(id, d, 0); }
REXAPI MMRESULT WINAPI rex_acmDriverDetailsW(HANDLE id, DD54W *d, DWORD fl)
{ HOST54(MMRESULT, (HANDLE, DD54W *, DWORD), "acmDriverDetailsW"); if (h && !own54(id)) return h(id, d, fl); return drvdet54(id, d, 1); }
REXAPI MMRESULT WINAPI rex_acmDriverOpen(HANDLE *out, HANDLE id, DWORD fl)
{
    HOST54(MMRESULT, (HANDLE *, HANDLE, DWORD), "acmDriverOpen");
    if (h && !own54(id)) return h(out, id, fl);
    if (!out) return MMSYSERR_INVALPARAM;
    if (id != A54_DRIVER && id != A54_MP3) { *out = NULL; return MMSYSERR_INVALHANDLE; }
    *out = id;
    return MMSYSERR_NOERROR;
}
REXAPI MMRESULT WINAPI rex_acmDriverClose(HANDLE d, DWORD fl)
{ HOST54(MMRESULT, (HANDLE, DWORD), "acmDriverClose"); if (h && !own54(d)) return h(d, fl); return d == A54_DRIVER || d == A54_MP3 ? MMSYSERR_NOERROR : MMSYSERR_INVALHANDLE; }
REXAPI MMRESULT WINAPI rex_acmDriverID(HANDLE obj, HANDLE *id, DWORD fl)
{
    HOST54(MMRESULT, (HANDLE, HANDLE *, DWORD), "acmDriverID");
    if (h && !own54(obj)) return h(obj, id, fl);
    if (!id) return MMSYSERR_INVALPARAM;
    if (!own54(obj)) return MMSYSERR_INVALHANDLE;
    *id = obj == A54_MP3 || (sv54(obj) && sv54(obj)->mp3) ? A54_MP3 : A54_DRIVER;
    return MMSYSERR_NOERROR;
}
REXAPI MMRESULT WINAPI rex_acmDriverPriority(HANDLE id, DWORD pri, DWORD fl)
{ HOST54(MMRESULT, (HANDLE, DWORD, DWORD), "acmDriverPriority"); (void)pri; (void)fl; if (h && !own54(id)) return h(id, pri, fl); return (own54(id) || !id) ? MMSYSERR_NOERROR : MMSYSERR_INVALHANDLE; }
REXAPI LRESULT WINAPI rex_acmDriverMessage(HANDLE d, UINT m, LPARAM a, LPARAM b)
{ HOST54(LRESULT, (HANDLE, UINT, LPARAM, LPARAM), "acmDriverMessage"); (void)a; (void)b; if (h && !own54(d)) return h(d, m, a, b); return own54(d) ? MMSYSERR_NOTSUPPORTED : MMSYSERR_INVALHANDLE; }
REXAPI MMRESULT WINAPI rex_acmDriverAddA(HANDLE *out, HINSTANCE hi, LPARAM lp, DWORD pri, DWORD fl)
{ HOST54(MMRESULT, (HANDLE *, HINSTANCE, LPARAM, DWORD, DWORD), "acmDriverAddA"); if (h) return h(out, hi, lp, pri, fl); if (out) *out = NULL; return MMSYSERR_NOTSUPPORTED; }
REXAPI MMRESULT WINAPI rex_acmDriverAddW(HANDLE *out, HINSTANCE hi, LPARAM lp, DWORD pri, DWORD fl)
{ HOST54(MMRESULT, (HANDLE *, HINSTANCE, LPARAM, DWORD, DWORD), "acmDriverAddW"); if (h) return h(out, hi, lp, pri, fl); if (out) *out = NULL; return MMSYSERR_NOTSUPPORTED; }
REXAPI MMRESULT WINAPI rex_acmDriverRemove(HANDLE id, DWORD fl)
{ HOST54(MMRESULT, (HANDLE, DWORD), "acmDriverRemove"); if (h) return h(id, fl); return MMSYSERR_NOTSUPPORTED; }
REXAPI MMRESULT WINAPI rex_acmMetrics(HANDLE obj, UINT metric, LPVOID out)
{
    HOST54(MMRESULT, (HANDLE, UINT, LPVOID), "acmMetrics");
    DWORD v;
    if (h && !own54(obj)) {
        MMRESULT r = h(obj, metric, out);
        if (r == MMSYSERR_NOERROR && !obj && out && nomp354()) {
            if (metric == 1 || metric == 2) ++*(DWORD *)out;
            if (metric == 50 && *(DWORD *)out < 30) *(DWORD *)out = 30;
        }
        return r;
    }
    if (!out) return MMSYSERR_INVALPARAM;
    switch (metric) {
    case 1: case 2: v = 2; break;                      /* COUNT_DRIVERS / CODECS */
    case 3: v = 1; break;                              /* COUNT_CONVERTERS */
    case 4: case 5: case 6: v = 0; break;              /* FILTERS / DISABLED / HARDWARE */
    case 20: case 21: case 22: case 23: case 24: case 25: v = 0; break;   /* the local counts */
    case 30: v = 0; break;                             /* COUNT_LOCAL_DISABLED */
    case 40: v = 0; break;                             /* HARDWARE_WAVE_INPUT / OUTPUT */
    case 41: v = 0; break;
    case 50: v = 40; break;                            /* MAX_SIZE_FORMAT (WAVEFORMATEXTENSIBLE) */
    case 51: v = 0; break;                             /* MAX_SIZE_FILTER */
    case 100: v = obj == A54_MP3 ? 1 : SUP54; break;   /* DRIVER_SUPPORT */
    case 101: v = 1; break;                            /* DRIVER_PRIORITY */
    default: return MMSYSERR_NOTSUPPORTED;
    }
    *(DWORD *)out = v;
    return MMSYSERR_NOERROR;
}
REXAPI DWORD WINAPI rex_acmGetVersion(void)
{ HOST54(DWORD, (void), "acmGetVersion"); if (h) return h(); return 0x04000000UL; }

/* ---- filters: none --------------------------------------------------------- */
REXAPI MMRESULT WINAPI rex_acmFilterTagDetailsA(HANDLE d, void *x, DWORD fl) { HOST54(MMRESULT, (HANDLE, void *, DWORD), "acmFilterTagDetailsA"); if (h) return h(d, x, fl); return A54_NOTPOSSIBLE; }
REXAPI MMRESULT WINAPI rex_acmFilterTagDetailsW(HANDLE d, void *x, DWORD fl) { HOST54(MMRESULT, (HANDLE, void *, DWORD), "acmFilterTagDetailsW"); if (h) return h(d, x, fl); return A54_NOTPOSSIBLE; }
REXAPI MMRESULT WINAPI rex_acmFilterDetailsA(HANDLE d, void *x, DWORD fl) { HOST54(MMRESULT, (HANDLE, void *, DWORD), "acmFilterDetailsA"); if (h) return h(d, x, fl); return A54_NOTPOSSIBLE; }
REXAPI MMRESULT WINAPI rex_acmFilterDetailsW(HANDLE d, void *x, DWORD fl) { HOST54(MMRESULT, (HANDLE, void *, DWORD), "acmFilterDetailsW"); if (h) return h(d, x, fl); return A54_NOTPOSSIBLE; }
REXAPI MMRESULT WINAPI rex_acmFilterTagEnumA(HANDLE d, void *x, void *cb, DWORD_PTR i, DWORD fl) { HOST54(MMRESULT, (HANDLE, void *, void *, DWORD_PTR, DWORD), "acmFilterTagEnumA"); if (h) return h(d, x, cb, i, fl); return MMSYSERR_NOERROR; }
REXAPI MMRESULT WINAPI rex_acmFilterTagEnumW(HANDLE d, void *x, void *cb, DWORD_PTR i, DWORD fl) { HOST54(MMRESULT, (HANDLE, void *, void *, DWORD_PTR, DWORD), "acmFilterTagEnumW"); if (h) return h(d, x, cb, i, fl); return MMSYSERR_NOERROR; }
REXAPI MMRESULT WINAPI rex_acmFilterEnumA(HANDLE d, void *x, void *cb, DWORD_PTR i, DWORD fl) { HOST54(MMRESULT, (HANDLE, void *, void *, DWORD_PTR, DWORD), "acmFilterEnumA"); if (h) return h(d, x, cb, i, fl); return MMSYSERR_NOERROR; }
REXAPI MMRESULT WINAPI rex_acmFilterEnumW(HANDLE d, void *x, void *cb, DWORD_PTR i, DWORD fl) { HOST54(MMRESULT, (HANDLE, void *, void *, DWORD_PTR, DWORD), "acmFilterEnumW"); if (h) return h(d, x, cb, i, fl); return MMSYSERR_NOERROR; }
REXAPI MMRESULT WINAPI rex_acmFilterChooseA(void *x) { HOST54(MMRESULT, (void *), "acmFilterChooseA"); if (h) return h(x); return A54_NOTPOSSIBLE; }
REXAPI MMRESULT WINAPI rex_acmFilterChooseW(void *x) { HOST54(MMRESULT, (void *), "acmFilterChooseW"); if (h) return h(x); return A54_NOTPOSSIBLE; }

/* ---- AVIFile: NT 3.1 has no AVIFIL32 either.  The library calls a program
 * makes around the files: AVIFileOpen and the stream functions are the
 * generated "not available" ones (AVIERR_UNSUPPORTED), so no stream ever
 * exists for these to act on. */
REXAPI void WINAPI rex_AVIFileInit(void)
{
    typedef void (WINAPI *P)(void);
    P h = (P)GetProcAddress(GetModuleHandleA("AVIFIL32.DLL"), "AVIFileInit");
    if (h && h != (P)rex_AVIFileInit) h();
}
REXAPI void WINAPI rex_AVIFileExit(void)
{
    typedef void (WINAPI *P)(void);
    P h = (P)GetProcAddress(GetModuleHandleA("AVIFIL32.DLL"), "AVIFileExit");
    if (h && h != (P)rex_AVIFileExit) h();
}
REXAPI LONG WINAPI rex_AVIStreamLength(void *s) { (void)s; return -1; }
REXAPI ULONG WINAPI rex_AVIStreamRelease(void *s) { (void)s; return 0; }
REXAPI ULONG WINAPI rex_AVIFileRelease(void *f) { (void)f; return 0; }

/* ---- WMVCORE: the Windows Media Format runtime (Windows Media Player 9 and
 * later) is not on Windows NT 3.x / 4.0, 95 or 2000 without WMP 9.  A plug-in
 * that imports it (Winamp's WMA reader and encoder) is loaded, so no loader
 * message box about a missing DLL appears; its objects cannot be made:
 * E_NOTIMPL, the out pointer NULL. */
#define WMV54(name) \
REXAPI HRESULT WINAPI rex_##name(void **out) \
{ \
    typedef HRESULT (WINAPI *P)(void **); \
    P h = (P)GetProcAddress(GetModuleHandleA("WMVCORE.DLL"), #name); \
    if (h && h != (P)rex_##name) return h(out); \
    if (out) *out = NULL; \
    return E_NOTIMPL; \
}
WMV54(WMCreateEditor)
WMV54(WMCreateIndexer)
WMV54(WMCreateProfileManager)
WMV54(WMCreateWriterFileSink)
WMV54(WMCreateWriterNetworkSink)
WMV54(WMCreateWriterPushSink)
REXAPI HRESULT WINAPI rex_WMCreateReader(void *cert, DWORD rights, void **out)
{
    typedef HRESULT (WINAPI *P)(void *, DWORD, void **);
    P h = (P)GetProcAddress(GetModuleHandleA("WMVCORE.DLL"), "WMCreateReader");
    if (h && h != (P)rex_WMCreateReader) return h(cert, rights, out);
    if (out) *out = NULL;
    return E_NOTIMPL;
}
REXAPI HRESULT WINAPI rex_WMCreateSyncReader(void *cert, DWORD rights, void **out)
{
    typedef HRESULT (WINAPI *P)(void *, DWORD, void **);
    P h = (P)GetProcAddress(GetModuleHandleA("WMVCORE.DLL"), "WMCreateSyncReader");
    if (h && h != (P)rex_WMCreateSyncReader) return h(cert, rights, out);
    if (out) *out = NULL;
    return E_NOTIMPL;
}
REXAPI HRESULT WINAPI rex_WMCreateWriter(void *cert, void **out)
{
    typedef HRESULT (WINAPI *P)(void *, void **);
    P h = (P)GetProcAddress(GetModuleHandleA("WMVCORE.DLL"), "WMCreateWriter");
    if (h && h != (P)rex_WMCreateWriter) return h(cert, out);
    if (out) *out = NULL;
    return E_NOTIMPL;
}
REXAPI HRESULT WINAPI rex_WMIsContentProtected(LPCWSTR file, BOOL *prot)
{
    typedef HRESULT (WINAPI *P)(LPCWSTR, BOOL *);
    P h = (P)GetProcAddress(GetModuleHandleA("WMVCORE.DLL"), "WMIsContentProtected");
    if (h && h != (P)rex_WMIsContentProtected) return h(file, prot);
    if (prot) *prot = FALSE;
    return E_NOTIMPL;
}
