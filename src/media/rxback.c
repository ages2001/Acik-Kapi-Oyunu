/*
 * rxback.c - REXMEDIA.DLL: file formats and codecs behind Wine's DirectShow filters
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Copyright (C) 2026 Retro Driver Consortium; initial development by ages2001.  This program is free software; you can
 * redistribute it and/or modify it under the terms of the GNU General Public
 * License version 2 as published by the Free Software Foundation.
 *
 * Wine's splitters and decoders (dlls/winegstreamer: quartz_parser.c,
 * quartz_transform.c, wm_reader.c) leave the work itself to functions called
 * wg_parser_... and wg_transform_..., which in Wine are GStreamer's.  Here
 * they are written on FFmpeg's libraries.
 *
 *   A parser is a file with its streams.  Nothing runs in the background: the
 *   thread that wants the next buffer of a stream reads the file (one thread
 *   at a time, p->cs), keeps the packets of the other streams for them and
 *   decodes its own (s->cs).  Two kinds: "compressed" gives out the packets as
 *   they are (AVI, MPEG and WAVE splitter), the other pictures and samples.
 *   A transform is one decoder: samples in, samples out.
 *
 * Times are 100 ns units from the beginning of the file.
 */
#include "gst_private.h"
#include "mferror.h"
#include "nserror.h"
#include "amvideo.h"
#include "dvdmedia.h"
#include "mmreg.h"
#include "ks.h"
#include "ksmedia.h"
#include "mpegtype.h"
#include "d3d9types.h"
#include "mfapi.h"

#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libswscale/swscale.h>
#include <libswresample/swresample.h>
#include <libavutil/avstring.h>
#include <libavutil/channel_layout.h>
#include <libavutil/imgutils.h>
#include <libavutil/opt.h>
#include <libavutil/pixdesc.h>

#include "rxmedia.h"

WINE_DEFAULT_DEBUG_CHANNEL(quartz);

#define ROUND(n, a) (((n) + (a) - 1) & ~((a) - 1))
static const AVRational tb100 = {1, 10000000};

/* FFmpeg is built without threads: its tables are made and its decoders are
 * opened and closed by one thread at a time */
static CRITICAL_SECTION g_codecs;

static const char *averr(int e)
{
    char t[AV_ERROR_MAX_STRING_SIZE];
    av_make_error_string(t, sizeof t, e);
    return wine_dbg_sprintf("%d (%s)", e, t);
}
static void av_log_line(void *ctx, int level, const char *fmt, va_list ap)
{
    static char line[512]; static int n; static LONG busy;           /* (a line may come in pieces) */
    if (level > AV_LOG_WARNING || !WARN_ON(quartz) || InterlockedExchange(&busy, 1)) return;
    if (!n && ctx) n = _snprintf(line, 40, "%s: ", (*(AVClass **)ctx)->class_name);
    _vsnprintf(line + n, sizeof line - n - 1, fmt, ap); line[sizeof line - 1] = 0;
    n = strlen(line);
    if (n && (line[n - 1] == '\n' || n > 400)) { line[n - 1] = 0; n = 0; if (level <= AV_LOG_ERROR) ERR("FFmpeg %s\n", line); else WARN("FFmpeg %s\n", line); }
    busy = 0;
}
void rx_backend_init(void)
{
    InitializeCriticalSection(&g_codecs);
    av_log_set_callback(av_log_line);
}

/* ==== pictures and sound in the form a program wants ======================== */

static enum AVPixelFormat av_from_wg(enum wg_video_format f)
{
    switch (f)
    {
    case WG_VIDEO_FORMAT_BGRA: return AV_PIX_FMT_BGRA;
    case WG_VIDEO_FORMAT_BGRx: return AV_PIX_FMT_BGR0;
    case WG_VIDEO_FORMAT_BGR: return AV_PIX_FMT_BGR24;
    case WG_VIDEO_FORMAT_RGB15: return AV_PIX_FMT_RGB555LE;
    case WG_VIDEO_FORMAT_RGB16: return AV_PIX_FMT_RGB565LE;
    case WG_VIDEO_FORMAT_RGBA: return AV_PIX_FMT_RGBA;
    case WG_VIDEO_FORMAT_AYUV: return AV_PIX_FMT_VUYA;
    case WG_VIDEO_FORMAT_I420: case WG_VIDEO_FORMAT_YV12: return AV_PIX_FMT_YUV420P;
    case WG_VIDEO_FORMAT_NV12: return AV_PIX_FMT_NV12;
    case WG_VIDEO_FORMAT_P010_10LE: return AV_PIX_FMT_P010LE;
    case WG_VIDEO_FORMAT_UYVY: return AV_PIX_FMT_UYVY422;
    case WG_VIDEO_FORMAT_YUY2: return AV_PIX_FMT_YUYV422;
    case WG_VIDEO_FORMAT_YVYU: return AV_PIX_FMT_YVYU422;
    default: return AV_PIX_FMT_NONE;
    }
}
/* the form nearest to what a decoder gives */
static enum wg_video_format wg_from_av(enum AVPixelFormat f)
{
    const AVPixFmtDescriptor *d;
    switch (f)
    {
    case AV_PIX_FMT_BGRA: return WG_VIDEO_FORMAT_BGRA;
    case AV_PIX_FMT_BGR0: case AV_PIX_FMT_RGB0: case AV_PIX_FMT_0RGB: case AV_PIX_FMT_0BGR: case AV_PIX_FMT_ARGB: case AV_PIX_FMT_ABGR: case AV_PIX_FMT_RGBA: return WG_VIDEO_FORMAT_BGRx;
    case AV_PIX_FMT_BGR24: case AV_PIX_FMT_RGB24: case AV_PIX_FMT_PAL8: case AV_PIX_FMT_BGR8: case AV_PIX_FMT_RGB8: return WG_VIDEO_FORMAT_BGR;
    case AV_PIX_FMT_RGB555LE: case AV_PIX_FMT_BGR555LE: case AV_PIX_FMT_RGB444LE: return WG_VIDEO_FORMAT_RGB15;
    case AV_PIX_FMT_RGB565LE: case AV_PIX_FMT_BGR565LE: return WG_VIDEO_FORMAT_RGB16;
    case AV_PIX_FMT_YUYV422: case AV_PIX_FMT_YUV422P: case AV_PIX_FMT_YUVJ422P: return WG_VIDEO_FORMAT_YUY2;
    case AV_PIX_FMT_UYVY422: return WG_VIDEO_FORMAT_UYVY;
    case AV_PIX_FMT_YVYU422: return WG_VIDEO_FORMAT_YVYU;
    case AV_PIX_FMT_NV12: return WG_VIDEO_FORMAT_NV12;
    default: break;
    }
    d = av_pix_fmt_desc_get(f);
    if (d && (d->flags & AV_PIX_FMT_FLAG_RGB)) return WG_VIDEO_FORMAT_BGR;
    return WG_VIDEO_FORMAT_I420;
}

/* Media Foundation's pictures: a surface of cw x ch, the picture w x h at x, y
 * in it, rows and planes at multiples of al + 1 */
struct surf { enum wg_video_format f; int cw, ch, x, y, w, h; unsigned al; bool up; };

struct deco                                /* a decoder and what follows it */
{
    AVCodecContext *dec;
    AVCodecParserContext *prs;             /* the data do not come frame by frame */
    AVFrame *frame; bool have;             /* a decoded frame waits */
    AVPacket *out;                         /* (scratch) */
    struct wg_format want;
    struct SwsContext *sws; int key[6], cs, range;
    SwrContext *swr; int in_fmt, in_rate, in_ch; int out_fmt; AVChannelLayout in_cl;
    BYTE *snd; size_t snd_size, snd_cap;   /* converted samples */
    INT64 pts, dur;                        /* of the frame, 100 ns; AV_NOPTS_VALUE */
    INT64 next;                            /* where the one after it begins, for frames without a time */
    INT64 late;                            /* pictures before this time are too late to be seen (notify_qos) */
    int seek_frame;                        /* MPEG sound: look for the first frame, at most in so many packets */
    int skipping; unsigned given, tardy;   /* pictures (for the trace) */
    bool video, key_seen;
    bool mf, timed; struct surf to;        /* Media Foundation: the surface wanted instead of want's; the frame brought its time */
};

static bool is_mpa(enum AVCodecID id) { return id == AV_CODEC_ID_MP1 || id == AV_CODEC_ID_MP2 || id == AV_CODEC_ID_MP3; }
static void deco_close(struct deco *d)
{
    if (d->given | d->tardy) WARN("%s: %u pictures, %u more came too late.\n", d->dec ? avcodec_get_name(d->dec->codec_id) : "?", d->given, d->tardy);
    EnterCriticalSection(&g_codecs);
    avcodec_free_context(&d->dec);
    if (d->prs) av_parser_close(d->prs);
    LeaveCriticalSection(&g_codecs);
    av_frame_free(&d->frame); av_packet_free(&d->out);
    sws_freeContext(d->sws); swr_free(&d->swr); av_channel_layout_uninit(&d->in_cl);
    free(d->snd);
    memset(d, 0, sizeof *d);
}
static bool deco_open(struct deco *d, const AVCodecParameters *par, AVRational tb, bool parse)
{
    const AVCodec *c; int r = AVERROR_DECODER_NOT_FOUND;

    memset(d, 0, sizeof *d);
    d->pts = AV_NOPTS_VALUE; d->next = 0; d->late = INT64_MIN; d->video = par->codec_type == AVMEDIA_TYPE_VIDEO;
    EnterCriticalSection(&g_codecs);
    if ((c = avcodec_find_decoder(par->codec_id)) && (d->dec = avcodec_alloc_context3(c)))
    {
        avcodec_parameters_to_context(d->dec, par);
        d->dec->pkt_timebase = tb;
        d->dec->thread_count = 1;
        d->dec->workaround_bugs = FF_BUG_AUTODETECT;
        if ((r = avcodec_open2(d->dec, c, NULL)) >= 0 && parse) d->prs = av_parser_init(par->codec_id);
        d->seek_frame = is_mpa(par->codec_id) ? 8 : 0;
    }
    LeaveCriticalSection(&g_codecs);
    if (r >= 0 && (d->frame = av_frame_alloc()) && (d->out = av_packet_alloc())) return true;
    WARN("No decoder for %s: %s\n", avcodec_get_name(par->codec_id), averr(r));
    deco_close(d);
    return false;
}
/* next: the time of the first frame when nothing tells it */
static void deco_flush(struct deco *d, INT64 next)
{
    if (!d->dec) return;
    avcodec_flush_buffers(d->dec);
    if (d->prs) { enum AVCodecID id = d->dec->codec_id; EnterCriticalSection(&g_codecs); av_parser_close(d->prs); d->prs = av_parser_init(id); LeaveCriticalSection(&g_codecs); }
    av_frame_unref(d->frame); d->have = false; d->snd_size = 0;
    d->seek_frame = is_mpa(d->dec->codec_id) ? 8 : 0;
    d->next = next; d->late = INT64_MIN; d->dec->skip_frame = AVDISCARD_DEFAULT; d->skipping = 0;
    if (d->swr) swr_close(d->swr), d->in_rate = 0;
}

/* bytes of a picture in the form wanted, and where its rows are (as DirectShow counts them) */
static size_t picture_layout(const struct wg_format *f, BYTE *base, BYTE *data[4], int stride[4])
{
    int w = f->u.video.width, h = abs(f->u.video.height), s, ch = (h + 1) / 2; size_t n;

    memset(data, 0, 4 * sizeof *data); memset(stride, 0, 4 * sizeof *stride);
    switch (f->u.video.format)
    {
    case WG_VIDEO_FORMAT_BGRA: case WG_VIDEO_FORMAT_BGRx: case WG_VIDEO_FORMAT_RGBA: case WG_VIDEO_FORMAT_AYUV: s = w * 4; break;
    case WG_VIDEO_FORMAT_BGR: s = ROUND(w * 3, 4); break;
    case WG_VIDEO_FORMAT_I420: case WG_VIDEO_FORMAT_YV12:
    {
        int a = f->u.video.format == WG_VIDEO_FORMAT_YV12 ? 2 : 1, c = ROUND((w + 1) / 2, 4);
        s = ROUND(w, 4); n = (size_t)s * ROUND(h, 2);
        data[0] = base; stride[0] = s; data[a] = base + n; data[3 - a] = base + n + (size_t)c * ch; stride[1] = stride[2] = c;
        return n + 2 * (size_t)c * ch;
    }
    case WG_VIDEO_FORMAT_NV12:
        s = ROUND(w, 4); n = (size_t)s * ROUND(h, 2);
        data[0] = base; data[1] = base + n; stride[0] = stride[1] = s;
        return n + (size_t)s * ch;
    case WG_VIDEO_FORMAT_P010_10LE:
        s = ROUND(w * 2, 4); n = (size_t)s * ROUND(h, 2);
        data[0] = base; data[1] = base + n; stride[0] = stride[1] = s;
        return n + (size_t)s * ch;
    default: s = ROUND(w * 2, 4); break;
    }
    data[0] = base; stride[0] = s;
    if (f->u.video.height < 0) { data[0] = base + (size_t)s * (h - 1); stride[0] = -s; }      /* bottom up */
    return (size_t)s * h;
}
static size_t picture_size(const struct wg_format *f) { BYTE *d[4]; int s[4]; return picture_layout(f, NULL, d, s); }

static size_t surf_layout(const struct surf *m, BYTE *base, BYTE *data[4], int stride[4])
{
    int s, c, hh = ROUND(m->ch, 2), bpp = 0; size_t n;

    memset(data, 0, 4 * sizeof *data); memset(stride, 0, 4 * sizeof *stride);
    switch (m->f)
    {
    case WG_VIDEO_FORMAT_I420: case WG_VIDEO_FORMAT_YV12:
    {
        int a = m->f == WG_VIDEO_FORMAT_YV12 ? 2 : 1;
        s = ROUND(m->cw, 4); c = m->al ? s / 2 : ROUND((m->cw + 1) / 2, 4); n = (size_t)s * hh;
        data[0] = base + (size_t)m->y * s + m->x; stride[0] = s; stride[1] = stride[2] = c;
        data[a] = base + n + (size_t)(m->y / 2) * c + m->x / 2; data[3 - a] = data[a] + (size_t)c * hh / 2;
        return n + (size_t)c * hh;
    }
    case WG_VIDEO_FORMAT_NV12: case WG_VIDEO_FORMAT_P010_10LE:
        bpp = m->f == WG_VIDEO_FORMAT_NV12 ? 1 : 2;
        s = ROUND(m->cw, 2) * bpp; n = (size_t)s * hh;
        data[0] = base + (size_t)m->y * s + m->x * bpp; data[1] = base + n + (size_t)(m->y / 2) * s + ROUND(m->x, 2) * bpp; stride[0] = stride[1] = s;
        return n + (size_t)s * hh / 2;
    case WG_VIDEO_FORMAT_BGR: bpp = 3; break;
    case WG_VIDEO_FORMAT_BGRA: case WG_VIDEO_FORMAT_BGRx: case WG_VIDEO_FORMAT_RGBA: case WG_VIDEO_FORMAT_AYUV: bpp = 4; break;
    default: bpp = 2; break;
    }
    s = ROUND(m->cw * bpp, 4);
    if (m->up) { data[0] = base + (size_t)s * (m->ch - 1 - m->y) + m->x * bpp; stride[0] = -s; }
    else { data[0] = base + (size_t)s * m->y + m->x * bpp; stride[0] = s; }
    return (size_t)s * m->ch;
}
static size_t deco_size(const struct deco *d) { BYTE *b[4]; int s[4]; return d->mf ? surf_layout(&d->to, NULL, b, s) : picture_layout(&d->want, NULL, b, s); }

static bool deco_picture(struct deco *d, BYTE *dst)
{
    const AVFrame *f = d->frame; BYTE *data[4]; int stride[4], w = d->mf ? d->to.w : d->want.u.video.width, h = d->mf ? d->to.h : abs(d->want.u.video.height), key[6], cs, range;
    enum AVPixelFormat to = av_from_wg(d->mf ? d->to.f : d->want.u.video.format), from = f->format;
    struct SwsContext *s;

    if (to == AV_PIX_FMT_NONE) return false;
    d->given++;
    if (d->mf) surf_layout(&d->to, dst, data, stride); else picture_layout(&d->want, dst, data, stride);
    range = f->color_range == AVCOL_RANGE_JPEG;
    switch (from)                                       /* (names swscale warns about) */
    {
    case AV_PIX_FMT_YUVJ420P: from = AV_PIX_FMT_YUV420P; range = 1; break;
    case AV_PIX_FMT_YUVJ422P: from = AV_PIX_FMT_YUV422P; range = 1; break;
    case AV_PIX_FMT_YUVJ444P: from = AV_PIX_FMT_YUV444P; range = 1; break;
    case AV_PIX_FMT_YUVJ440P: from = AV_PIX_FMT_YUV440P; range = 1; break;
    case AV_PIX_FMT_YUVJ411P: from = AV_PIX_FMT_YUV411P; range = 1; break;
    default: break;
    }
    if (from == to && f->width == w && f->height == h && (!range || (to != AV_PIX_FMT_YUV420P && to != AV_PIX_FMT_YUYV422)))
    {
        av_image_copy(data, stride, (const uint8_t *const *)f->data, f->linesize, to, w, h);
        return true;
    }
    /* (sws_getCachedContext compares flags swscale has changed itself: a new context for every picture) */
    key[0] = f->width; key[1] = f->height; key[2] = from; key[3] = w; key[4] = h; key[5] = to;
    if (!d->sws || memcmp(key, d->key, sizeof key))
    {
        sws_freeContext(d->sws); d->cs = -1; memcpy(d->key, key, sizeof key);
        d->sws = sws_getContext(f->width, f->height, from, w, h, to, f->width == w && f->height == h ? SWS_POINT : SWS_FAST_BILINEAR, NULL, NULL, NULL);
        if (!d->sws) { WARN("No way from %s to %s.\n", av_get_pix_fmt_name(from), av_get_pix_fmt_name(to)); return false; }
    }
    s = d->sws;
    cs = f->colorspace == AVCOL_SPC_UNSPECIFIED ? (f->height >= 720 ? SWS_CS_ITU709 : SWS_CS_DEFAULT) : f->colorspace;
    if (cs != d->cs || range != d->range)
    {
        d->cs = cs; d->range = range;
        sws_setColorspaceDetails(s, sws_getCoefficients(cs), range, sws_getCoefficients(SWS_CS_DEFAULT), 0, 0, 1 << 16, 1 << 16);
    }
    return sws_scale(s, (const uint8_t *const *)f->data, f->linesize, 0, f->height, data, stride) > 0;
}

static bool snd_room(struct deco *d, size_t n)
{
    if (n > d->snd_cap) { BYTE *p = realloc(d->snd, n + 4096); if (!p) return false; d->snd = p; d->snd_cap = n + 4096; }
    return true;
}
/* the samples of the frame in the form wanted -> d->snd */
static bool deco_sound(struct deco *d)
{
    const AVFrame *f = d->frame; int n = f->nb_samples, ch = d->want.u.audio.channels, rate = d->want.u.audio.rate, i, c, of, r; short *o;
    enum wg_audio_format w = d->want.u.audio.format;

    d->snd_size = 0;
    if (ch == f->ch_layout.nb_channels && rate == f->sample_rate && w == WG_AUDIO_FORMAT_S16LE)
    {
        /* what the decoders of MPEG, AAC, AC-3 and PCM sound give: no need for a mixer */
        if (!snd_room(d, (size_t)n * ch * 2)) return false;
        o = (short *)d->snd;
        switch (f->format)
        {
        case AV_SAMPLE_FMT_S16: memcpy(o, f->data[0], (size_t)n * ch * 2); break;
        case AV_SAMPLE_FMT_S16P:
            for (c = 0; c < ch; c++) { const short *s = (const short *)f->extended_data[c]; for (i = 0; i < n; i++) o[i * ch + c] = s[i]; }
            break;
        case AV_SAMPLE_FMT_S32P:
            for (c = 0; c < ch; c++) { const int *s = (const int *)f->extended_data[c]; for (i = 0; i < n; i++) o[i * ch + c] = s[i] >= 0x7fff8000 ? 32767 : (s[i] + 0x8000) >> 16; }
            break;
        case AV_SAMPLE_FMT_S32:
            for (i = 0; i < n * ch; i++) { int v = ((const int *)f->data[0])[i]; o[i] = v >= 0x7fff8000 ? 32767 : (v + 0x8000) >> 16; }
            break;
        default: goto mix;
        }
        d->snd_size = (size_t)n * ch * 2;
        return true;
    }
    if (ch == f->ch_layout.nb_channels && rate == f->sample_rate && w == WG_AUDIO_FORMAT_U8 && f->format == AV_SAMPLE_FMT_U8)
    {
        if (!snd_room(d, (size_t)n * ch)) return false;
        memcpy(d->snd, f->data[0], d->snd_size = (size_t)n * ch);
        return true;
    }
mix:
    of = w == WG_AUDIO_FORMAT_U8 ? AV_SAMPLE_FMT_U8 : w == WG_AUDIO_FORMAT_S16LE ? AV_SAMPLE_FMT_S16 : w == WG_AUDIO_FORMAT_F32LE ? AV_SAMPLE_FMT_FLT : w == WG_AUDIO_FORMAT_F64LE ? AV_SAMPLE_FMT_DBL : AV_SAMPLE_FMT_S32;
    if (!d->swr || d->in_fmt != f->format || d->in_rate != f->sample_rate || av_channel_layout_compare(&d->in_cl, &f->ch_layout) || d->out_fmt != of)
    {
        AVChannelLayout ol = {0};
        if (d->want.u.audio.channel_mask && av_popcount(d->want.u.audio.channel_mask) == ch) av_channel_layout_from_mask(&ol, d->want.u.audio.channel_mask);
        else av_channel_layout_default(&ol, ch);
        swr_free(&d->swr); av_channel_layout_uninit(&d->in_cl);
        if (f->ch_layout.order == AV_CHANNEL_ORDER_UNSPEC) av_channel_layout_default(&d->in_cl, f->ch_layout.nb_channels);
        else av_channel_layout_copy(&d->in_cl, &f->ch_layout);
        r = swr_alloc_set_opts2(&d->swr, &ol, of, rate, &d->in_cl, f->format, f->sample_rate, 0, NULL);
        if (r >= 0) r = swr_init(d->swr);
        av_channel_layout_uninit(&ol);
        if (r < 0) { WARN("No way from %d channels, %d Hz to %d channels, %d Hz: %s\n", f->ch_layout.nb_channels, f->sample_rate, ch, rate, averr(r)); swr_free(&d->swr); return false; }
        d->in_fmt = f->format; d->in_rate = f->sample_rate; d->out_fmt = of;
        if (f->ch_layout.order == AV_CHANNEL_ORDER_UNSPEC) { av_channel_layout_uninit(&d->in_cl); av_channel_layout_copy(&d->in_cl, &f->ch_layout); }
    }
    i = swr_get_out_samples(d->swr, n);
    if (i < 0 || !snd_room(d, (size_t)i * ch * av_get_bytes_per_sample(of))) return false;
    r = swr_convert(d->swr, &d->snd, i, (const uint8_t **)f->extended_data, n);
    if (r < 0) return false;
    d->snd_size = (size_t)r * ch * av_get_bytes_per_sample(of);
    if (w == WG_AUDIO_FORMAT_S24LE)                     /* 32 bits -> 24 */
    {
        BYTE *p = d->snd; const BYTE *q = d->snd; size_t k = d->snd_size / 4;
        for (; k; k--, p += 3, q += 4) { p[0] = q[1]; p[1] = q[2]; p[2] = q[3]; }
        d->snd_size = d->snd_size / 4 * 3;
    }
    return true;
}
static unsigned sample_bytes(enum wg_audio_format f)
{
    switch (f) { case WG_AUDIO_FORMAT_U8: return 1; case WG_AUDIO_FORMAT_S24LE: return 3; case WG_AUDIO_FORMAT_S32LE: case WG_AUDIO_FORMAT_F32LE: return 4; case WG_AUDIO_FORMAT_F64LE: return 8; default: return 2; }
}

/* the next frame the decoder has: 1; 0: it wants more data; -1: the end */
static int deco_frame(struct deco *d, INT64 t0)
{
    int r; AVRational tb = d->dec->pkt_timebase;

    for (;;)
    {
        r = avcodec_receive_frame(d->dec, d->frame);
        if (r == AVERROR(EAGAIN)) return 0;
        if (r == AVERROR_EOF) return -1;
        if (r < 0) { WARN("Decoder: %s\n", averr(r)); return 0; }
        d->pts = d->frame->best_effort_timestamp; d->timed = d->pts != AV_NOPTS_VALUE;
        if (d->pts != AV_NOPTS_VALUE) d->pts = av_rescale_q(d->pts, tb, tb100) - t0; else d->pts = d->next;
        if (d->video)
        {
            d->dur = d->frame->duration > 0 ? av_rescale_q(d->frame->duration, tb, tb100) : 0;
            if (d->frame->repeat_pict > 0 && d->dec->framerate.num > 0 && d->frame->duration <= 0)
                d->dur = av_rescale_q(2 + d->frame->repeat_pict, (AVRational){d->dec->framerate.den, d->dec->framerate.num * 2}, tb100);
            if (!d->dur && d->dec->framerate.num > 0 && d->dec->framerate.den > 0) d->dur = av_rescale_q(1, av_inv_q(d->dec->framerate), tb100);
        }
        else d->dur = d->frame->sample_rate > 0 ? av_rescale(d->frame->nb_samples, 10000000, d->frame->sample_rate) : 0;
        if (d->pts != AV_NOPTS_VALUE) d->next = d->pts + d->dur;
        d->have = true;
        return 1;
    }
}
/* The renderer says how late the last picture was.  Pictures that would come
 * too late as well are not brought into its form; when that is not enough, the
 * ones no other picture needs are not decoded either. */
static void deco_quality(struct deco *d, bool underflow, INT64 diff, INT64 time)
{
    if (!d->dec || !d->video) return;
    if (underflow && diff > 0)
    {
        INT64 late = time + 2 * min(diff, 10000000);
        if (late > d->late) d->late = late;
        if (diff > 1000000 && !d->skipping) { d->skipping = 1; d->dec->skip_frame = AVDISCARD_NONREF; }
    }
    else
    {
        d->late = INT64_MIN;
        if (d->skipping && diff < 200000) { d->skipping = 0; d->dec->skip_frame = AVDISCARD_DEFAULT; }
    }
}
static bool deco_too_late(struct deco *d)
{
    bool r = d->video && d->pts != AV_NOPTS_VALUE && d->late != INT64_MIN && d->pts + d->dur < d->late;
    if (r) d->tardy++;
    return r;
}

/* ==== a file ================================================================ */

struct wg_parser_stream
{
    struct wg_parser *parser; unsigned number; AVStream *st;
    CRITICAL_SECTION cs;                                /* the decoder and the buffer */
    struct wg_format codec, current;                    /* what the file has; what the stream gives when nothing else is wanted */
    bool enabled, raw;                                  /* raw: decoded (or never encoded) */
    struct deco d;
    AVPacket **q; unsigned qn, qcap;                    /* packets read while others were wanted */
    AVPacket *pkt;                                      /* a packet that is given out as it is */
    struct wg_parser_buffer b; bool has, ready;         /* the buffer between get_buffer and release_buffer; ready: d.snd / pic holds it */
    size_t off;                                         /* (sound: the first bytes are before the start) */
    BYTE *pic; size_t pic_cap;
    bool eos, drain, first;                             /* first: after a jump */
};
struct wg_parser
{
    bool compressed;
    rx_read_t read; void *read_ctx; INT64 size, pos;
    AVFormatContext *fc; AVIOContext *io;
    CRITICAL_SECTION cs;                                /* the file and the packets that wait */
    struct wg_parser_stream **s; unsigned n;
    INT64 t0, from, to; double rate;                    /* t0: the first time in the file; from, to (-1: the end) what is to be played */
    bool touched;                                       /* packets have been read since the last jump */
};
static struct wg_parser *prs(wg_parser_t p) { return (struct wg_parser *)(ULONG_PTR)p; }
static struct wg_parser_stream *strm(wg_parser_stream_t s) { return (struct wg_parser_stream *)(ULONG_PTR)s; }

static int io_read(void *ctx, uint8_t *buf, int n)
{
    struct wg_parser *p = ctx; int r;
    if (p->pos >= p->size) return AVERROR_EOF;
    if (n > p->size - p->pos) n = (int)(p->size - p->pos);
    r = p->read(p->read_ctx, p->pos, buf, n);
    if (r <= 0) return r ? AVERROR(EIO) : AVERROR_EOF;
    p->pos += r;
    return r;
}
static int64_t io_seek(void *ctx, int64_t off, int whence)
{
    struct wg_parser *p = ctx;
    switch (whence & ~AVSEEK_FORCE)
    {
    case AVSEEK_SIZE: return p->size;
    case SEEK_CUR: off += p->pos; break;
    case SEEK_END: off += p->size; break;
    }
    if (off < 0) return AVERROR(EINVAL);
    return p->pos = off;
}

wg_parser_t wg_parser_create(bool output_compressed)
{
    struct wg_parser *p = calloc(1, sizeof *p);
    if (!p) return 0;
    p->compressed = output_compressed; p->rate = 1.0; p->to = -1;
    InitializeCriticalSection(&p->cs);
    return (ULONG_PTR)p;
}
void rx_parser_set_reader(wg_parser_t parser, rx_read_t read, void *ctx) { prs(parser)->read = read; prs(parser)->read_ctx = ctx; }

static void drop_queue(struct wg_parser_stream *s) { while (s->qn) av_packet_free(&s->q[--s->qn]); }
static void drop_buffer(struct wg_parser_stream *s)
{
    s->has = s->ready = false; s->off = 0;
    av_packet_free(&s->pkt);
    if (s->d.frame) av_frame_unref(s->d.frame);
    s->d.have = false; s->d.snd_size = 0;
}
void wg_parser_disconnect(wg_parser_t parser)
{
    struct wg_parser *p = prs(parser); unsigned i;
    for (i = 0; i < p->n; i++)
    {
        struct wg_parser_stream *s = p->s[i];
        drop_queue(s); drop_buffer(s); deco_close(&s->d);
        free(s->q); free(s->pic); DeleteCriticalSection(&s->cs); free(s);
    }
    free(p->s); p->s = NULL; p->n = 0;
    if (p->fc) { EnterCriticalSection(&g_codecs); avformat_close_input(&p->fc); LeaveCriticalSection(&g_codecs); }
    if (p->io) { av_freep(&p->io->buffer); avio_context_free(&p->io); }
    p->pos = 0; p->touched = false; p->from = 0; p->to = -1;
}
void wg_parser_destroy(wg_parser_t parser)
{
    struct wg_parser *p = prs(parser);
    wg_parser_disconnect(parser);
    DeleteCriticalSection(&p->cs);
    free(p);
}

/* what the file says about a stream, in Wine's words; major type unknown: it has none for it */
static void codec_format(struct wg_format *f, const AVStream *st, bool timed)       /* timed: the file says how long a picture lasts */
{
    const AVCodecParameters *a = st->codecpar; AVRational r = st->avg_frame_rate.num > 0 ? st->avg_frame_rate : st->r_frame_rate; int n = 0;

    memset(f, 0, sizeof *f);
    if (a->codec_type == AVMEDIA_TYPE_AUDIO)
    {
        f->u.audio.channels = a->ch_layout.nb_channels; f->u.audio.rate = a->sample_rate; f->u.audio.bitrate = a->bit_rate;
        f->u.audio.depth = a->bits_per_coded_sample; f->u.audio.block_align = a->block_align;
        switch (a->codec_id)
        {
        case AV_CODEC_ID_MP1: f->major_type = WG_MAJOR_TYPE_AUDIO_MPEG1; f->u.audio.layer = 1; break;
        case AV_CODEC_ID_MP2: f->major_type = WG_MAJOR_TYPE_AUDIO_MPEG1; f->u.audio.layer = 2; break;
        case AV_CODEC_ID_MP3: f->major_type = WG_MAJOR_TYPE_AUDIO_MPEG1; f->u.audio.layer = 3; break;
        case AV_CODEC_ID_WMAV1: f->major_type = WG_MAJOR_TYPE_AUDIO_WMA; f->u.audio.version = 1; n = 4; break;
        case AV_CODEC_ID_WMAV2: f->major_type = WG_MAJOR_TYPE_AUDIO_WMA; f->u.audio.version = 2; n = 10; break;
        case AV_CODEC_ID_WMAPRO: f->major_type = WG_MAJOR_TYPE_AUDIO_WMA; f->u.audio.version = 3; n = 18; break;
        case AV_CODEC_ID_WMALOSSLESS: f->major_type = WG_MAJOR_TYPE_AUDIO_WMA; f->u.audio.version = 4; n = 18; break;
        default: return;
        }
        if (n && a->extradata_size >= n) { memcpy(f->u.audio.codec_data, a->extradata, n); f->u.audio.codec_data_len = n; }
        if (f->major_type == WG_MAJOR_TYPE_AUDIO_WMA && !f->u.audio.depth) f->u.audio.depth = 16;
        return;
    }
    f->u.video.width = a->width; f->u.video.height = a->height;
    f->u.video.fps_n = r.num > 0 && r.den > 0 ? r.num : 25; f->u.video.fps_d = r.num > 0 && r.den > 0 ? r.den : 1;
    if (!timed) { f->u.video.fps_n = 0; f->u.video.fps_d = 1; }
    switch (a->codec_id)
    {
    case AV_CODEC_ID_MPEG1VIDEO: f->major_type = WG_MAJOR_TYPE_VIDEO_MPEG1; break;
    case AV_CODEC_ID_CINEPAK: f->major_type = WG_MAJOR_TYPE_VIDEO_CINEPAK; break;
    case AV_CODEC_ID_INDEO5: f->major_type = WG_MAJOR_TYPE_VIDEO_INDEO; f->u.video.version = 5; break;
    case AV_CODEC_ID_WMV1: f->major_type = WG_MAJOR_TYPE_VIDEO_WMV; f->u.video.format = WG_VIDEO_FORMAT_WMV1; break;
    case AV_CODEC_ID_WMV2: f->major_type = WG_MAJOR_TYPE_VIDEO_WMV; f->u.video.format = WG_VIDEO_FORMAT_WMV2; break;
    case AV_CODEC_ID_WMV3: f->major_type = WG_MAJOR_TYPE_VIDEO_WMV; f->u.video.format = WG_VIDEO_FORMAT_WMV3; break;
    case AV_CODEC_ID_VC1: f->major_type = WG_MAJOR_TYPE_VIDEO_WMV; f->u.video.format = a->codec_tag == MKTAG('W','M','V','A') ? WG_VIDEO_FORMAT_WMVA : WG_VIDEO_FORMAT_WVC1; break;
    default: return;
    }
    if (f->major_type == WG_MAJOR_TYPE_VIDEO_WMV && a->extradata_size > 0 && a->extradata_size <= (int)sizeof f->u.video.codec_data)
    { memcpy(f->u.video.codec_data, a->extradata, a->extradata_size); f->u.video.codec_data_len = a->extradata_size; }
}
/* ... and what comes out of its decoder */
static void raw_format(struct wg_format *f, const AVStream *st)
{
    const AVCodecParameters *a = st->codecpar; AVRational r = st->avg_frame_rate.num > 0 ? st->avg_frame_rate : st->r_frame_rate;

    memset(f, 0, sizeof *f);
    if (a->codec_type == AVMEDIA_TYPE_AUDIO)
    {
        f->major_type = WG_MAJOR_TYPE_AUDIO;
        f->u.audio.channels = a->ch_layout.nb_channels; f->u.audio.rate = a->sample_rate;
        if (a->ch_layout.order == AV_CHANNEL_ORDER_NATIVE) f->u.audio.channel_mask = (UINT32)a->ch_layout.u.mask;
        else f->u.audio.channel_mask = f->u.audio.channels == 1 ? 4 : f->u.audio.channels == 2 ? 3 : 0;
        switch (a->codec_id)                                          /* PCM as it is, all else in 16 bits */
        {
        case AV_CODEC_ID_PCM_U8: f->u.audio.format = WG_AUDIO_FORMAT_U8; break;
        case AV_CODEC_ID_PCM_S24LE: f->u.audio.format = WG_AUDIO_FORMAT_S24LE; break;
        case AV_CODEC_ID_PCM_S32LE: f->u.audio.format = WG_AUDIO_FORMAT_S32LE; break;
        case AV_CODEC_ID_PCM_F32LE: f->u.audio.format = WG_AUDIO_FORMAT_F32LE; break;
        case AV_CODEC_ID_PCM_F64LE: f->u.audio.format = WG_AUDIO_FORMAT_F64LE; break;
        default: f->u.audio.format = WG_AUDIO_FORMAT_S16LE; break;
        }
        return;
    }
    f->major_type = WG_MAJOR_TYPE_VIDEO;
    f->u.video.format = a->format < 0 ? WG_VIDEO_FORMAT_I420 : wg_from_av(a->format);
    f->u.video.width = a->width; f->u.video.height = a->height;
    f->u.video.fps_n = r.num > 0 && r.den > 0 ? r.num : 25; f->u.video.fps_d = r.num > 0 && r.den > 0 ? r.den : 1;
}
static bool is_pcm(enum AVCodecID id) { return id >= AV_CODEC_ID_FIRST_AUDIO && id < AV_CODEC_ID_ADPCM_IMA_QT; }

HRESULT wg_parser_connect(wg_parser_t parser, uint64_t file_size, const WCHAR *uri)
{
    struct wg_parser *p = prs(parser); unsigned i, timed = ~0u; int r; BYTE *b; DWORD t = GetTickCount();

    p->size = file_size; p->pos = 0; p->from = 0; p->to = -1; p->touched = false;
    if (!(b = av_malloc(32768)) || !(p->io = avio_alloc_context(b, 32768, 0, p, io_read, NULL, io_seek)) || !(p->fc = avformat_alloc_context())) return E_OUTOFMEMORY;
    p->fc->pb = p->io;
    p->fc->flags |= AVFMT_FLAG_CUSTOM_IO | (p->compressed ? AVFMT_FLAG_GENPTS : 0);
    p->fc->probesize = 2 << 20; p->fc->max_analyze_duration = AV_TIME_BASE * 2;
    EnterCriticalSection(&g_codecs);                    /* (it opens decoders) */
    r = avformat_open_input(&p->fc, "", NULL, NULL);
    if (r >= 0 && !strcmp(p->fc->iformat->name, "asf"))          /* (what follows estimates the rate where a Windows Media file has none; Windows says 0 then) */
        for (i = 0; i < min(p->fc->nb_streams, 32); i++) if (p->fc->streams[i]->avg_frame_rate.num <= 0) timed &= ~(1u << i);
    if (r >= 0) r = avformat_find_stream_info(p->fc, NULL);
    LeaveCriticalSection(&g_codecs);
    if (r < 0) { WARN("Not a file FFmpeg knows: %s\n", averr(r)); return E_FAIL; }
    if (av_dict_get(p->fc->metadata, "ASF_Protection_Type", NULL, 0) || av_dict_get(p->fc->metadata, "encryption", NULL, 0))
    {
        ERR("The file is protected (DRM): it plays with a licence and Microsoft's own player only.\n");
        return NS_E_LICENSE_REQUIRED;
    }
    p->t0 = p->fc->start_time != AV_NOPTS_VALUE ? av_rescale_q(p->fc->start_time, AV_TIME_BASE_Q, tb100) : 0;
    if (!(p->s = calloc(p->fc->nb_streams, sizeof *p->s))) return E_OUTOFMEMORY;
    for (i = 0; i < p->fc->nb_streams; i++)
    {
        AVStream *st = p->fc->streams[i]; struct wg_parser_stream *s; const AVCodecParameters *a = st->codecpar;
        st->discard = AVDISCARD_ALL;
        if ((a->codec_type != AVMEDIA_TYPE_VIDEO && a->codec_type != AVMEDIA_TYPE_AUDIO) || (st->disposition & AV_DISPOSITION_ATTACHED_PIC)) continue;
        if (a->codec_type == AVMEDIA_TYPE_VIDEO ? !a->width || !a->height : !a->sample_rate || !a->ch_layout.nb_channels) continue;      /* (announced, but nothing of it in the file) */
        if (!(s = calloc(1, sizeof *s))) return E_OUTOFMEMORY;
        InitializeCriticalSection(&s->cs);
        s->parser = p; s->number = p->n; s->st = st; s->first = true;
        p->s[p->n++] = s;
        codec_format(&s->codec, st, i >= 32 || (timed >> i & 1));
        s->raw = !p->compressed || is_pcm(a->codec_id) || (a->codec_id == AV_CODEC_ID_RAWVIDEO && a->format != AV_PIX_FMT_PAL8 && a->format != AV_PIX_FMT_NONE);
        if (s->raw && deco_open(&s->d, a, st->time_base, false))
        {
            raw_format(&s->current, st);
            if (s->codec.major_type == WG_MAJOR_TYPE_UNKNOWN) s->codec = s->current;
            if (s->d.video && (st->avg_frame_rate.num > 0 || st->r_frame_rate.num > 0)) s->d.dec->framerate = st->avg_frame_rate.num > 0 ? st->avg_frame_rate : st->r_frame_rate;
        }
        else if (!s->raw) s->current = s->codec;        /* (a stream without a decoder keeps its place, and cannot be connected) */
        /* (32 bits in an AVI file: the fourth byte says nothing) */
        if (p->compressed && s->current.major_type == WG_MAJOR_TYPE_VIDEO && s->current.u.video.format == WG_VIDEO_FORMAT_BGRA) s->current.u.video.format = WG_VIDEO_FORMAT_BGRx;
        s->d.want = s->current;
        WARN("%s: stream %u is %s%s, wg type %u, start %s\n", p->fc->iformat->name, s->number, avcodec_get_name(a->codec_id), s->raw ? ", decoded" : "", (unsigned)s->current.major_type, debugstr_time(p->t0));
    }
    WARN("%u streams in %lu ms\n", p->n, GetTickCount() - t);
    return p->n ? S_OK : E_FAIL;
}

uint32_t wg_parser_get_stream_count(wg_parser_t parser) { return prs(parser)->n; }
wg_parser_stream_t wg_parser_get_stream(wg_parser_t parser, uint32_t index) { return (ULONG_PTR)prs(parser)->s[index]; }
/* (0: the stream of a reader that was closed) */
void wg_parser_stream_get_current_format(wg_parser_stream_t stream, struct wg_format *format) { if (stream) *format = strm(stream)->current; else memset(format, 0, sizeof *format); }
void wg_parser_stream_get_codec_format(wg_parser_stream_t stream, struct wg_format *format) { if (stream) *format = strm(stream)->codec; else memset(format, 0, sizeof *format); }
void wg_parser_stream_enable(wg_parser_stream_t stream, const struct wg_format *format)
{
    struct wg_parser_stream *s = strm(stream);
    EnterCriticalSection(&s->cs);
    if (s->raw && format && (format->major_type == WG_MAJOR_TYPE_VIDEO || format->major_type == WG_MAJOR_TYPE_AUDIO)) { s->d.want = *format; s->has = s->ready = false; }     /* (a frame that waits comes again, in the new form) */
    s->enabled = true; s->st->discard = AVDISCARD_DEFAULT;
    LeaveCriticalSection(&s->cs);
}
void wg_parser_stream_disable(wg_parser_stream_t stream)
{
    struct wg_parser_stream *s = strm(stream);
    EnterCriticalSection(&s->cs); EnterCriticalSection(&s->parser->cs);
    s->enabled = false; s->st->discard = AVDISCARD_ALL;
    drop_queue(s); drop_buffer(s);
    LeaveCriticalSection(&s->parser->cs); LeaveCriticalSection(&s->cs);
}

/* the stream's next packet, NULL at the end of the file */
static AVPacket *next_packet(struct wg_parser_stream *s)
{
    struct wg_parser *p = s->parser; AVPacket *k = NULL; unsigned i; int r;

    EnterCriticalSection(&p->cs);
    if (s->qn) { k = s->q[0]; memmove(s->q, s->q + 1, --s->qn * sizeof *s->q); }
    else while ((k = av_packet_alloc()))
    {
        p->touched = true;
        r = av_read_frame(p->fc, k);
        if (r < 0) { if (r != AVERROR_EOF) WARN("Reading: %s\n", averr(r)); av_packet_free(&k); break; }
        if (k->stream_index == s->st->index) break;
        for (i = 0; i < p->n; i++)
        {
            struct wg_parser_stream *o = p->s[i];
            if (o->st->index != k->stream_index || !o->enabled) continue;
            if (o->qn == o->qcap) { AVPacket **q = realloc(o->q, (o->qcap + 64) * sizeof *q); if (!q) break; o->q = q; o->qcap += 64; }
            o->q[o->qn++] = k; k = NULL;
            break;
        }
        av_packet_free(&k);
    }
    LeaveCriticalSection(&p->cs);
    return k;
}
static INT64 stream_time(const struct wg_parser_stream *s, INT64 t) { return t == AV_NOPTS_VALUE ? t : av_rescale_q(t, s->st->time_base, tb100) - s->parser->t0; }

/* a buffer for the stream; false: the end.  (s->cs is held) */
static bool fill(struct wg_parser_stream *s)
{
    struct wg_parser *p = s->parser; struct wg_parser_buffer *b = &s->b; struct deco *d = &s->d; AVPacket *k; INT64 t, e;

    if (s->has) return true;
    if (!s->enabled || s->eos) return false;
    if (!s->raw)                                        /* packets as they are */
    {
        while ((k = next_packet(s)))
        {
            t = stream_time(s, k->pts != AV_NOPTS_VALUE ? k->pts : k->dts);
            if (p->to >= 0 && t != AV_NOPTS_VALUE && t >= p->to) { av_packet_free(&k); break; }
            if (!k->size) { av_packet_free(&k); continue; }
            memset(b, 0, sizeof *b);
            s->pkt = k; b->size = k->size; b->stream = s->number;
            if ((b->has_pts = t != AV_NOPTS_VALUE)) b->pts = t;
            if ((b->has_duration = k->duration > 0)) b->duration = av_rescale_q(k->duration, s->st->time_base, tb100);
            b->delta = !(k->flags & AV_PKT_FLAG_KEY); b->discontinuity = s->first; s->first = false;
            b->preroll = b->has_pts && t + (INT64)(b->has_duration ? b->duration : 1) <= p->from;
            return s->has = true;
        }
        s->eos = true;
        return false;
    }
    if (!d->dec) { s->eos = true; return false; }
    for (;;)
    {
        if (!d->have)
        {
            int r = deco_frame(d, p->t0);
            if (r < 0) break;
            if (!r)
            {
                if (s->drain) break;
                k = next_packet(s);
                if (!k) s->drain = true;
                r = avcodec_send_packet(d->dec, k);
                if (r < 0 && r != AVERROR_EOF) WARN("Decoder refuses a packet: %s\n", averr(r));
                av_packet_free(&k);
                continue;
            }
        }
        t = d->pts; e = t == AV_NOPTS_VALUE ? t : t + d->dur;
        if (t != AV_NOPTS_VALUE && p->to >= 0 && t >= p->to) break;
        if (t != AV_NOPTS_VALUE && p->from && e <= p->from) { d->have = false; continue; }       /* before the place that was asked for */
        if (deco_too_late(d)) { TRACE("Picture at %s left out.\n", debugstr_time(t)); d->have = false; continue; }
        memset(b, 0, sizeof *b);
        s->off = 0; s->ready = false;
        if (d->video) b->size = picture_size(&d->want);
        else
        {
            if (!deco_sound(d) || !d->snd_size) { d->have = false; continue; }
            s->ready = true; b->size = d->snd_size;
            if (t != AV_NOPTS_VALUE && t < p->from)     /* begins before that place: cut */
            {
                unsigned al = sample_bytes(d->want.u.audio.format) * d->want.u.audio.channels;
                s->off = min((size_t)av_rescale(p->from - t, d->want.u.audio.rate, 10000000) * al, d->snd_size - al);
                b->size -= s->off; t = p->from;
            }
        }
        b->stream = s->number;
        if ((b->has_pts = t != AV_NOPTS_VALUE)) b->pts = max(t, 0);
        if ((b->has_duration = d->dur > 0 && t != AV_NOPTS_VALUE)) b->duration = e - t;
        b->discontinuity = s->first; s->first = false;
        return s->has = true;
    }
    s->eos = true;
    return false;
}
bool wg_parser_stream_get_buffer(wg_parser_t parser, wg_parser_stream_t stream, struct wg_parser_buffer *buffer)
{
    struct wg_parser *p = prs(parser); struct wg_parser_stream *s = strm(stream), *o; unsigned i; bool ok = false;

    if (s)
    {
        EnterCriticalSection(&s->cs);
        if ((ok = fill(s))) *buffer = s->b;
        LeaveCriticalSection(&s->cs);
        return ok;
    }
    for (i = 0; i < p->n; i++)                          /* any stream: the one whose time comes first */
    {
        o = p->s[i];
        EnterCriticalSection(&o->cs);
        if (fill(o) && (!ok || (o->b.has_pts && (!buffer->has_pts || o->b.pts < buffer->pts)))) { *buffer = o->b; ok = true; }
        LeaveCriticalSection(&o->cs);
    }
    return ok;
}
bool wg_parser_stream_copy_buffer(wg_parser_stream_t stream, void *data, uint32_t offset, uint32_t size)
{
    struct wg_parser_stream *s = strm(stream); bool ok = true;

    EnterCriticalSection(&s->cs);
    if (!s->has || offset + size > s->b.size) ok = false;
    else if (s->pkt) memcpy(data, s->pkt->data + offset, size);
    else if (!s->d.video) memcpy(data, s->d.snd + s->off + offset, size);
    else if (!offset && size == s->b.size && !s->ready) { if (!deco_picture(&s->d, data)) memset(data, 0, size); }      /* straight to where it is wanted */
    else
    {
        if (!s->ready)
        {
            if (s->pic_cap < s->b.size) { free(s->pic); s->pic_cap = (s->pic = malloc(s->b.size)) ? s->b.size : 0; }
            if (!s->pic || !deco_picture(&s->d, s->pic)) ok = false; else s->ready = true;
        }
        if (ok) memcpy(data, s->pic + offset, size);
    }
    LeaveCriticalSection(&s->cs);
    return ok;
}
void wg_parser_stream_release_buffer(wg_parser_stream_t stream)
{
    struct wg_parser_stream *s = strm(stream);
    EnterCriticalSection(&s->cs);
    if (s->has) drop_buffer(s);
    LeaveCriticalSection(&s->cs);
}
void wg_parser_stream_notify_qos(wg_parser_stream_t stream, bool underflow, double proportion, int64_t diff, uint64_t timestamp)
{
    struct wg_parser_stream *s = strm(stream);
    EnterCriticalSection(&s->cs);
    if (s->raw) deco_quality(&s->d, underflow, diff, (INT64)timestamp + s->parser->from);      /* (the renderer counts from the last jump) */
    LeaveCriticalSection(&s->cs);
}
uint64_t wg_parser_stream_get_duration(wg_parser_stream_t stream)
{
    const struct wg_parser_stream *s = strm(stream); const AVFormatContext *fc; INT64 d = 0; unsigned i;
    if (!s) return 0;
    fc = s->parser->fc;
    if (!strcmp(fc->iformat->name, "asf"))              /* what the file's header says; the streams need not begin together */
    {
        for (i = 0; i < fc->nb_streams; i++) if (fc->streams[i]->duration != AV_NOPTS_VALUE) d = max(d, av_rescale_q(fc->streams[i]->duration, fc->streams[i]->time_base, tb100));
        if (d) return d;
    }
    if (fc->duration != AV_NOPTS_VALUE && fc->duration > 0) return av_rescale_q(fc->duration, AV_TIME_BASE_Q, tb100);
    if (s->st->duration != AV_NOPTS_VALUE) return av_rescale_q(s->st->duration, s->st->time_base, tb100);
    return 0;
}
char *wg_parser_stream_get_tag(wg_parser_stream_t stream, enum wg_parser_tag tag)
{
    const AVDictionaryEntry *e = av_dict_get(strm(stream)->st->metadata, tag == WG_PARSER_TAG_LANGUAGE ? "language" : "title", NULL, 0);
    return e ? strdup(e->value) : NULL;
}

/* What the file says of itself.  FFmpeg's demuxers have one name for a thing
 * in all formats, programs that use Windows Media Format ask for Microsoft's. */
static const struct { const char *ff, *wm; } g_tags[] =
{
    {"title", "Title"}, {"artist", "Author"}, {"author", "Author"}, {"copyright", "Copyright"}, {"comment", "Description"}, {"album", "WM/AlbumTitle"}, {"album_artist", "WM/AlbumArtist"},
    {"genre", "WM/Genre"}, {"track", "WM/TrackNumber"}, {"date", "WM/Year"}, {"composer", "WM/Composer"}, {"encoded_by", "WM/EncodedBy"}, {"encoder", "WM/EncodingSettings"},
    {"publisher", "WM/Publisher"}, {"language", "WM/Language"}, {"disc", "WM/PartOfSet"}, {"filename", "WM/OriginalFilename"}, {"lyrics", "WM/Lyrics"},
    {"service_provider", "WM/MediaStationCallSign"}, {"service_name", "WM/MediaStationName"},
};
static WCHAR *wide(const char *s, WCHAR *to, unsigned n)       /* UTF-8; to NULL: a new string */
{
    unsigned c, k = 0;
    if (!to && !(to = malloc((n = (unsigned)strlen(s) + 1) * sizeof *to))) return NULL;
    while (*s && k + 2 < n + 1)
    {
        GET_UTF8(c, (BYTE)*s++, c = '?';)
        if (c >= 0x10000 && k + 2 < n) { to[k++] = 0xd800 + ((c - 0x10000) >> 10); to[k++] = 0xdc00 + ((c - 0x10000) & 0x3ff); }
        else if (k + 1 < n) to[k++] = c < 0x10000 ? c : '?';
        else break;
    }
    to[k] = 0;
    return to;
}
bool rx_parser_tag(wg_parser_t parser, unsigned i, WCHAR *name, WCHAR **value)
{
    const AVDictionaryEntry *e = NULL; const char *n; unsigned k;

    while ((e = av_dict_iterate(prs(parser)->fc->metadata, e)) && i) i--;
    if (!e) return false;
    for (k = 0, n = e->key; k < ARRAY_SIZE(g_tags); k++) if (!av_strcasecmp(n, g_tags[k].ff)) { n = g_tags[k].wm; break; }
    wide(n, name, 80);
    return (*value = wide(e->value, NULL, 0)) != NULL;
}
void rx_parser_info(wg_parser_t parser, struct rx_info *info)
{
    const AVFormatContext *fc = prs(parser)->fc; unsigned i;

    memset(info, 0, sizeof *info);
    info->bitrate = fc->bit_rate; info->asf = !strcmp(fc->iformat->name, "asf"); info->packet = info->asf ? fc->packet_size : 0;
    info->guarded = av_dict_get(fc->metadata, "ASF_Protection_Type", NULL, 0) || av_dict_get(fc->metadata, "encryption", NULL, 0);
    for (i = 0; i < fc->nb_streams; i++) if (fc->streams[i]->disposition & AV_DISPOSITION_ATTACHED_PIC) info->pictures = true;
}
DWORD rx_stream_bitrate(wg_parser_stream_t stream)
{
    const AVCodecParameters *a = stream ? strm(stream)->st->codecpar : NULL;
    return !a ? 0 : a->bit_rate > 0 ? (DWORD)a->bit_rate : a->codec_type == AVMEDIA_TYPE_AUDIO && is_pcm(a->codec_id) ? a->sample_rate * a->ch_layout.nb_channels * a->bits_per_coded_sample : 0;
}

/* Jumps.  A MPEG stream has no list of the pictures one can begin with; the
 * file is entered a second earlier and what lies before the place is decoded
 * but not given out. */
static void jump(struct wg_parser *p)
{
    int r; INT64 t = av_rescale_q(p->from + p->t0, tb100, AV_TIME_BASE_Q); const char *n = p->fc->iformat->name;

    if (!p->from && !p->touched) return;
    if (!strcmp(n, "mpeg") || !strcmp(n, "mpegts") || !strcmp(n, "mpegvideo")) t = max(t - AV_TIME_BASE, p->fc->start_time == AV_NOPTS_VALUE ? 0 : p->fc->start_time);
    r = avformat_seek_file(p->fc, -1, INT64_MIN, t, t, 0);
    if (r < 0) r = av_seek_frame(p->fc, -1, t, AVSEEK_FLAG_BACKWARD);
    if (r < 0 && p->size && p->fc->duration > 0)        /* no way by time: by the share of the file */
        r = av_seek_frame(p->fc, -1, av_rescale(p->size, p->from / 10, p->fc->duration), AVSEEK_FLAG_BYTE);
    if (r < 0) ERR("Cannot go to %s: %s\n", debugstr_time(p->from), averr(r));
    p->touched = false;
}
void wg_parser_stream_seek(wg_parser_stream_t stream, double rate, uint64_t start_pos, uint64_t stop_pos, DWORD start_flags, DWORD stop_flags)
{
    struct wg_parser *p = strm(stream)->parser; unsigned i; bool start = (start_flags & AM_SEEKING_PositioningBitsMask) != AM_SEEKING_NoPositioning;

    for (i = 0; i < p->n; i++) EnterCriticalSection(&p->s[i]->cs);
    EnterCriticalSection(&p->cs);
    p->rate = rate;
    if ((stop_flags & AM_SEEKING_PositioningBitsMask) != AM_SEEKING_NoPositioning)
        p->to = !stop_pos || stop_pos >= wg_parser_stream_get_duration(stream) ? -1 : (INT64)stop_pos;
    if (start)
    {
        p->from = start_pos;
        for (i = 0; i < p->n; i++)
        {
            struct wg_parser_stream *s = p->s[i];
            drop_queue(s); drop_buffer(s); deco_flush(&s->d, AV_NOPTS_VALUE);
            s->eos = s->drain = false; s->first = true;
        }
        jump(p);
    }
    LeaveCriticalSection(&p->cs);
    for (i = p->n; i; i--) LeaveCriticalSection(&p->s[i - 1]->cs);
}

/* ==== one decoder =========================================================== */

struct wg_transform
{
    struct deco d; struct wg_transform_attrs attrs; CRITICAL_SECTION cs;
    AVPacket **q; unsigned qn, qcap;                    /* what was pushed */
    bool drain, sent_end; size_t off;                   /* off: so much of the sound has been read */
    AVPacket *part; size_t part_off;                    /* (parser) this packet is being taken apart */
    BYTE pal[AVPALETTE_SIZE]; bool pal_new;             /* the colours of a picture of 8 bits: they go with the next packet */
    struct surf from; bool raw;                         /* (Media Foundation) what comes in are pictures, not a codec's data */
    int unit;                                           /* (WMA) the decoder takes blocks of this size, one at a time */
    bool told; int fw, fh; GUID sub; AVRational fps;    /* the size of the pictures the program has been told; the type it wanted */
};
static DWORD bmi_clean(DWORD fcc);
static struct wg_transform *trf(wg_transform_t t) { return (struct wg_transform *)(ULONG_PTR)t; }

/* media type -> what a decoder has to know; the picture or sound format wanted */
static const struct { const GUID *sub; enum AVCodecID id; } ids[] =
{
    {&MEDIASUBTYPE_MPEG1Payload, AV_CODEC_ID_MPEG1VIDEO}, {&MEDIASUBTYPE_MPEG1Packet, AV_CODEC_ID_MPEG1VIDEO}, {&MEDIASUBTYPE_MPEG2_VIDEO, AV_CODEC_ID_MPEG2VIDEO},
    {&MEDIASUBTYPE_MPEG1AudioPayload, AV_CODEC_ID_MP2},
};
void rx_params_from_wave(AVCodecParameters *a, const WAVEFORMATEX *w, size_t size)
{
    int x = size >= sizeof *w ? min((int)w->cbSize, (int)(size - sizeof *w)) : 0;
    a->codec_type = AVMEDIA_TYPE_AUDIO; a->codec_tag = w->wFormatTag;
    a->codec_id = av_codec_get_id((const struct AVCodecTag *const[]){avformat_get_riff_audio_tags(), 0}, w->wFormatTag);
    a->sample_rate = w->nSamplesPerSec; av_channel_layout_default(&a->ch_layout, w->nChannels);
    a->bit_rate = w->nAvgBytesPerSec * 8LL; a->block_align = w->nBlockAlign; a->bits_per_coded_sample = w->wBitsPerSample;
    if (w->wFormatTag == WAVE_FORMAT_MPEG && x >= (int)(sizeof(MPEG1WAVEFORMAT) - sizeof *w))
        a->codec_id = ((const MPEG1WAVEFORMAT *)w)->fwHeadLayer == ACM_MPEG_LAYER1 ? AV_CODEC_ID_MP1 : ((const MPEG1WAVEFORMAT *)w)->fwHeadLayer == ACM_MPEG_LAYER3 ? AV_CODEC_ID_MP3 : AV_CODEC_ID_MP2;
    else if (w->wFormatTag == WAVE_FORMAT_MPEGLAYER3) a->codec_id = AV_CODEC_ID_MP3;
    else if (w->wFormatTag == WAVE_FORMAT_PCM) a->codec_id = w->wBitsPerSample == 8 ? AV_CODEC_ID_PCM_U8 : w->wBitsPerSample == 24 ? AV_CODEC_ID_PCM_S24LE : w->wBitsPerSample == 32 ? AV_CODEC_ID_PCM_S32LE : AV_CODEC_ID_PCM_S16LE;
    else if (x > 0 && (a->extradata = av_mallocz(x + AV_INPUT_BUFFER_PADDING_SIZE))) { memcpy(a->extradata, w + 1, x); a->extradata_size = x; }
}
static bool params_from_type(AVCodecParameters *a, const AM_MEDIA_TYPE *mt)
{
    const BITMAPINFOHEADER *h = NULL; const BYTE *x = NULL; int xn = 0; unsigned i;

    if (!mt->pbFormat) return false;
    if (IsEqualGUID(&mt->formattype, &FORMAT_WaveFormatEx) && mt->cbFormat >= sizeof(PCMWAVEFORMAT)) { rx_params_from_wave(a, (const WAVEFORMATEX *)mt->pbFormat, mt->cbFormat); goto done; }
    if (IsEqualGUID(&mt->formattype, &FORMAT_VideoInfo) && mt->cbFormat >= sizeof(VIDEOINFOHEADER))
    { h = &((const VIDEOINFOHEADER *)mt->pbFormat)->bmiHeader; x = (const BYTE *)(h + 1); xn = mt->pbFormat + mt->cbFormat - x; }
    else if (IsEqualGUID(&mt->formattype, &FORMAT_VideoInfo2) && mt->cbFormat >= sizeof(VIDEOINFOHEADER2))
    { h = &((const VIDEOINFOHEADER2 *)mt->pbFormat)->bmiHeader; x = (const BYTE *)(h + 1); xn = mt->pbFormat + mt->cbFormat - x; }
    else if (IsEqualGUID(&mt->formattype, &FORMAT_MPEGVideo) && mt->cbFormat >= offsetof(MPEG1VIDEOINFO, bSequenceHeader))
    { const MPEG1VIDEOINFO *m = (const MPEG1VIDEOINFO *)mt->pbFormat; h = &m->hdr.bmiHeader; x = m->bSequenceHeader; xn = min((int)m->cbSequenceHeader, (int)(mt->pbFormat + mt->cbFormat - x)); }
    else if (IsEqualGUID(&mt->formattype, &FORMAT_MPEG2Video) && mt->cbFormat >= offsetof(MPEG2VIDEOINFO, dwSequenceHeader))
    { const MPEG2VIDEOINFO *m = (const MPEG2VIDEOINFO *)mt->pbFormat; h = &m->hdr.bmiHeader; x = (const BYTE *)m->dwSequenceHeader; xn = min((int)m->cbSequenceHeader, (int)(mt->pbFormat + mt->cbFormat - x)); }
    else return false;
    a->codec_type = AVMEDIA_TYPE_VIDEO; a->width = h->biWidth; a->height = abs(h->biHeight); a->bits_per_coded_sample = h->biBitCount;
    a->codec_tag = h->biCompression;
    a->codec_id = av_codec_get_id((const struct AVCodecTag *const[]){avformat_get_riff_video_tags(), 0}, h->biCompression);
    if (xn > 0 && (a->extradata = av_mallocz(xn + AV_INPUT_BUFFER_PADDING_SIZE))) { memcpy(a->extradata, x, xn); a->extradata_size = xn; }
done:
    for (i = 0; i < ARRAY_SIZE(ids); i++) if (IsEqualGUID(&mt->subtype, ids[i].sub) && (a->codec_id == AV_CODEC_ID_NONE || a->codec_type == AVMEDIA_TYPE_VIDEO)) a->codec_id = ids[i].id;
    return a->codec_id != AV_CODEC_ID_NONE;
}

static HRESULT transform_new(const AVCodecParameters *a, const struct wg_format *want, const struct wg_transform_attrs *attrs, bool parse, wg_transform_t *out)
{
    struct wg_transform *t = calloc(1, sizeof *t); int i;
    if (!t) return E_OUTOFMEMORY;
    if (!deco_open(&t->d, a, tb100, parse)) { free(t); return MF_E_INVALIDMEDIATYPE; }
    InitializeCriticalSection(&t->cs);
    t->attrs = *attrs; t->d.want = *want;
    if (t->d.video && a->bits_per_coded_sample > 0 && a->bits_per_coded_sample <= 8 && a->extradata_size >= 4)
    {
        for (i = 0; i < 256; i++) { BYTE *p = t->pal + 4 * i; if (4 * i + 3 < a->extradata_size) memcpy(p, a->extradata + 4 * i, 3); p[3] = 0xff; }
        t->pal_new = true;
    }
    if (want->major_type == WG_MAJOR_TYPE_VIDEO && want->u.video.fps_d) av_reduce(&t->d.dec->framerate.num, &t->d.dec->framerate.den, want->u.video.fps_n, want->u.video.fps_d, INT_MAX);
    *out = (ULONG_PTR)t;
    return S_OK;
}
HRESULT rx_transform_create(const AM_MEDIA_TYPE *in, const AM_MEDIA_TYPE *to, const struct wg_transform_attrs *attrs, bool whole, wg_transform_t *transform)
{
    AVCodecParameters *a = avcodec_parameters_alloc(); struct wg_format want; HRESULT hr = MF_E_INVALIDMEDIATYPE;

    *transform = 0;
    if (!a) return E_OUTOFMEMORY;
    if (params_from_type(a, in) && amt_to_wg_format(to, &want)) hr = transform_new(a, &want, attrs, !whole, transform);
    avcodec_parameters_free(&a);
    return hr;
}
HRESULT wg_transform_create_quartz(const AM_MEDIA_TYPE *in, const AM_MEDIA_TYPE *to, const struct wg_transform_attrs *attrs, wg_transform_t *transform)
{ return rx_transform_create(in, to, attrs, false, transform); }

HRESULT rx_transform_set_output(wg_transform_t transform, const AM_MEDIA_TYPE *to)
{
    struct wg_transform *t = trf(transform); struct wg_format want;
    if (!t || !amt_to_wg_format(to, &want)) return MF_E_INVALIDMEDIATYPE;
    EnterCriticalSection(&t->cs); t->d.want = want; t->off = 0; LeaveCriticalSection(&t->cs);
    return S_OK;
}

static void trf_clear(struct wg_transform *t)
{
    while (t->qn) av_packet_free(&t->q[--t->qn]);
    av_packet_free(&t->part); t->part_off = 0; t->off = 0; t->drain = t->sent_end = false;
}
void wg_transform_destroy(wg_transform_t transform)
{
    struct wg_transform *t = trf(transform);
    if (!t) return;
    trf_clear(t); deco_close(&t->d); free(t->q); DeleteCriticalSection(&t->cs); free(t);
}
HRESULT wg_transform_flush(wg_transform_t transform)
{
    struct wg_transform *t = trf(transform);
    if (!t) return S_OK;
    EnterCriticalSection(&t->cs);
    trf_clear(t); deco_flush(&t->d, 0);
    t->pal_new = t->d.video && t->pal[3];
    LeaveCriticalSection(&t->cs);
    return S_OK;
}
HRESULT wg_transform_drain(wg_transform_t transform)
{
    struct wg_transform *t = trf(transform);
    if (!t) return S_OK;
    EnterCriticalSection(&t->cs); t->drain = true; LeaveCriticalSection(&t->cs);
    return S_OK;
}
bool wg_transform_get_status(wg_transform_t transform, bool *accepts_input) { struct wg_transform *t = trf(transform); *accepts_input = t->qn < t->attrs.input_queue_length + 1; return true; }
void wg_transform_notify_qos(wg_transform_t transform, bool underflow, double proportion, int64_t diff, uint64_t timestamp)
{
    struct wg_transform *t = trf(transform);
    if (!t) return;
    EnterCriticalSection(&t->cs); deco_quality(&t->d, underflow, diff, timestamp); LeaveCriticalSection(&t->cs);
}
HRESULT wg_transform_push_data(wg_transform_t transform, struct wg_sample *sample)
{
    struct wg_transform *t = trf(transform); AVPacket *k; HRESULT hr = S_OK;

    if (!t) return E_UNEXPECTED;
    EnterCriticalSection(&t->cs);
    if (t->drain || t->qn >= t->attrs.input_queue_length + 1) hr = MF_E_NOTACCEPTING;
    else
    {
        if (t->qn == t->qcap) { AVPacket **q = realloc(t->q, (t->qcap + 8) * sizeof *q); if (q) { t->q = q; t->qcap += 8; } }
        if (t->qn == t->qcap || !(k = av_packet_alloc()) || av_new_packet(k, sample->size) < 0) hr = E_OUTOFMEMORY;
        else
        {
            memcpy(k->data, (void *)(ULONG_PTR)sample->data, sample->size);
            if (sample->flags & WG_SAMPLE_FLAG_HAS_PTS) k->pts = sample->pts;
            if (sample->flags & WG_SAMPLE_FLAG_HAS_DURATION) k->duration = sample->duration;
            if (sample->flags & WG_SAMPLE_FLAG_SYNC_POINT) k->flags |= AV_PKT_FLAG_KEY;
            t->q[t->qn++] = k;
        }
    }
    LeaveCriticalSection(&t->cs);
    return hr;
}
/* MPEG sound after a jump: the data begin in the middle of a frame, and the
 * time they bring belongs to the first frame that begins in them (the parser
 * gave it to the rest of the frame before, and everything after that counted
 * from 0: 1.5 s of sound from before the place of the jump were heard) */
static int mpa_len(const BYTE *h)                       /* bytes of the frame with this header, 0: it is none */
{
    static const WORD kbit[2][3][15] = {
        {{0, 32, 64, 96, 128, 160, 192, 224, 256, 288, 320, 352, 384, 416, 448}, {0, 32, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 384}, {0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320}},
        {{0, 32, 48, 56, 64, 80, 96, 112, 128, 144, 160, 176, 192, 224, 256}, {0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160}, {0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160}}};
    static const int hz[3] = {44100, 48000, 32000};
    int ver = (h[1] >> 3) & 3, layer = 4 - ((h[1] >> 1) & 3), b = h[2] >> 4, r = (h[2] >> 2) & 3, pad = (h[2] >> 1) & 1, k;
    if (h[0] != 0xff || (h[1] & 0xe0) != 0xe0 || ver == 1 || layer == 4 || !b || b == 15 || r == 3) return 0;
    r = hz[r] >> (ver == 3 ? 0 : ver == 2 ? 1 : 2); k = kbit[ver != 3][layer - 1][b] * 1000;
    return layer == 1 ? (12 * k / r + pad) * 4 : (layer == 3 && ver != 3 ? 72 : 144) * k / r + pad;
}
static int mpa_start(const BYTE *p, int n)              /* where the first frame begins; n: nowhere */
{
    int i, l;
    for (i = 0; i + 4 <= n; i++)
        if ((l = mpa_len(p + i)) && (i + l + 4 > n || mpa_len(p + i + l))) return i;
    return n;
}
/* data for the decoder; false: there are none */
static bool trf_feed(struct wg_transform *t)
{
    struct deco *d = &t->d; AVPacket *k, *o; uint8_t *p; int r, n = 0; bool first = false;

    for (;;)
    {
        if (!t->part)
        {
            if (t->qn) { t->part = t->q[0]; t->part_off = 0; memmove(t->q, t->q + 1, --t->qn * sizeof *t->q); }
            else if (!t->drain || t->sent_end) return false;
            else
            {
                if (d->prs)                                              /* what the parser still holds */
                {
                    av_parser_parse2(d->prs, d->dec, &p, &n, NULL, 0, AV_NOPTS_VALUE, AV_NOPTS_VALUE, 0);
                    if (n > 0) { d->out->data = p; d->out->size = n; d->out->pts = d->prs->pts; avcodec_send_packet(d->dec, d->out); av_packet_unref(d->out); return true; }
                }
                t->sent_end = true; avcodec_send_packet(d->dec, NULL);
                return true;
            }
        }
        k = t->part;
        if (d->prs && d->seek_frame)
        {
            t->part_off = mpa_start(k->data, k->size);
            if ((int)t->part_off == k->size && --d->seek_frame) { av_packet_free(&t->part); continue; }
            if ((int)t->part_off == k->size) t->part_off = 0;           /* (bit rates nobody can know: the decoder shall see) */
            d->seek_frame = 0; first = true;
        }
        if (t->pal_new)
        {
            uint8_t *q = av_packet_new_side_data(k, AV_PKT_DATA_PALETTE, AVPALETTE_SIZE);
            if (q) memcpy(q, t->pal, AVPALETTE_SIZE);
            t->pal_new = false;
        }
        if (t->raw)                                                     /* the packet is the picture */
        {
            AVFrame *f = d->frame; BYTE *b[4]; int st[4], i;
            if (surf_layout(&t->from, k->data, b, st) > (size_t)k->size) { WARN("A picture of %d bytes is too small.\n", k->size); av_packet_free(&t->part); return true; }
            av_frame_unref(f); f->format = av_from_wg(t->from.f); f->width = t->from.w; f->height = t->from.h;
            for (i = 0; i < 4; i++) { f->data[i] = b[i]; f->linesize[i] = st[i]; }
            f->buf[0] = av_buffer_ref(k->buf);
            d->timed = k->pts != AV_NOPTS_VALUE; d->pts = d->timed ? k->pts : d->next; d->dur = k->duration; d->next = d->pts + d->dur; d->have = f->buf[0] != NULL;
            av_packet_free(&t->part);
            return true;
        }
        if (!d->prs && t->unit && k->size > t->unit)
        {
            AVPacket *o = av_packet_alloc(); int m = min(t->unit, k->size - (int)t->part_off);
            if (o && av_new_packet(o, m) >= 0)
            {
                memcpy(o->data, k->data + t->part_off, m); if (!t->part_off) o->pts = k->pts;
                if ((r = avcodec_send_packet(d->dec, o)) < 0) WARN("Decoder refuses a block: %s\n", averr(r));
            }
            av_packet_free(&o);
            if ((t->part_off += m) >= (size_t)k->size) av_packet_free(&t->part);
            return true;
        }
        if (!d->prs) { r = avcodec_send_packet(d->dec, k); av_packet_free(&t->part); if (r < 0) WARN("Decoder refuses a packet: %s\n", averr(r)); return true; }
        r = av_parser_parse2(d->prs, d->dec, &p, &n, k->data + t->part_off, k->size - (int)t->part_off, t->part_off && !first ? AV_NOPTS_VALUE : k->pts, AV_NOPTS_VALUE, 0);
        first = false;
        t->part_off += max(r, 0);
        if (n > 0)
        {
            if ((o = av_packet_alloc()) && av_new_packet(o, n) >= 0)
            { memcpy(o->data, p, n); o->pts = d->prs->pts; r = avcodec_send_packet(d->dec, o); if (r < 0) WARN("Decoder refuses a packet: %s\n", averr(r)); }
            av_packet_free(&o);
        }
        if ((int)t->part_off >= k->size) av_packet_free(&t->part);
        if (n > 0) return true;
    }
}
HRESULT wg_transform_read_data(wg_transform_t transform, struct wg_sample *sample)
{
    struct wg_transform *t = trf(transform); struct deco *d; HRESULT hr = S_OK; size_t n; int r; INT64 pts;

    if (!t) return E_UNEXPECTED;
    d = &t->d;
    EnterCriticalSection(&t->cs);
    for (;;)
    {
        if (!d->have)
        {
            r = deco_frame(d, 0);
            if (r < 0) { t->drain = t->sent_end = false; deco_flush(d, 0); r = 0; }          /* (the end of a stream; what comes now is another one) */
            if (!r) { if (trf_feed(t)) continue; sample->size = 0; hr = MF_E_TRANSFORM_NEED_MORE_INPUT; break; }
        }
        pts = d->pts;
        if (d->video)
        {
            if (deco_too_late(d) || (!d->mf && pts != AV_NOPTS_VALUE && d->dur && pts + d->dur <= 0)) { d->have = false; continue; }       /* (before the beginning: only needed for the pictures behind it) */
            if (d->mf && t->attrs.allow_format_change && (!t->told || t->fw != d->frame->width || t->fh != d->frame->height))
            {
                /* the program hears of the real size first, chooses its type anew and comes back for the picture */
                t->told = true; t->fw = d->to.w = d->frame->width; t->fh = d->to.h = d->frame->height; d->to.x = d->to.y = 0;
                d->to.cw = (d->to.w + d->to.al) & ~d->to.al; d->to.ch = (d->to.h + d->to.al) & ~d->to.al;
                sample->size = 0; hr = MF_E_TRANSFORM_STREAM_CHANGE; break;
            }
            n = deco_size(d);
            if (n > sample->max_size) { ERR("A picture of %u bytes, a buffer of %u.\n", (unsigned)n, sample->max_size); d->have = false; hr = E_FAIL; break; }
            if (!deco_picture(d, (BYTE *)(ULONG_PTR)sample->data)) { d->have = false; continue; }
            sample->size = n; d->have = false;
            if (pts != AV_NOPTS_VALUE) { sample->flags |= WG_SAMPLE_FLAG_HAS_PTS; sample->pts = pts; if (d->dur > 0) { sample->flags |= WG_SAMPLE_FLAG_HAS_DURATION; sample->duration = d->dur; } }
            sample->flags |= WG_SAMPLE_FLAG_SYNC_POINT;
            if (t->attrs.preserve_timestamps && d->timed) sample->flags |= WG_SAMPLE_FLAG_PRESERVE_TIMESTAMPS;
        }
        else
        {
            unsigned al = sample_bytes(d->want.u.audio.format) * d->want.u.audio.channels;
            if (!t->off)
            {
                if (!deco_sound(d) || !d->snd_size) { d->have = false; continue; }
                if (!d->mf && pts != AV_NOPTS_VALUE && pts < 0) /* the sound before the place of a jump: only what comes after it is heard */
                {
                    size_t skip = (size_t)min(av_rescale(-pts, d->want.u.audio.rate, 10000000), (int64_t)(d->snd_size / al)) * al;
                    if (skip == d->snd_size) { d->have = false; continue; }
                    t->off = skip;
                }
            }
            n = min(d->snd_size - t->off, sample->max_size - sample->max_size % al);
            memcpy((void *)(ULONG_PTR)sample->data, d->snd + t->off, n);
            sample->size = n;
            if (pts != AV_NOPTS_VALUE)
            {
                sample->flags |= WG_SAMPLE_FLAG_HAS_PTS | WG_SAMPLE_FLAG_HAS_DURATION;
                sample->pts = pts + av_rescale(t->off / al, 10000000, d->want.u.audio.rate);
                sample->duration = av_rescale(n / al, 10000000, d->want.u.audio.rate);
            }
            sample->flags |= WG_SAMPLE_FLAG_SYNC_POINT;
            if ((t->off += n) < d->snd_size) sample->flags |= WG_SAMPLE_FLAG_INCOMPLETE; else { t->off = 0; d->have = false; }
        }
        break;
    }
    LeaveCriticalSection(&t->cs);
    return hr;
}

/* ---- Media Foundation's types (REXMF.DLL): sound is a WAVEFORMATEX, pictures are an MFVIDEOFORMAT */
static enum wg_video_format raw_from_guid(const GUID *g)
{
    static const struct { DWORD id; enum wg_video_format f; } t[] = {
        {D3DFMT_A8R8G8B8, WG_VIDEO_FORMAT_BGRA}, {D3DFMT_X8R8G8B8, WG_VIDEO_FORMAT_BGRx}, {D3DFMT_R8G8B8, WG_VIDEO_FORMAT_BGR}, {D3DFMT_A8B8G8R8, WG_VIDEO_FORMAT_RGBA},
        {D3DFMT_X1R5G5B5, WG_VIDEO_FORMAT_RGB15}, {D3DFMT_R5G6B5, WG_VIDEO_FORMAT_RGB16}, {MAKEFOURCC('A','Y','U','V'), WG_VIDEO_FORMAT_AYUV},
        {MAKEFOURCC('I','Y','U','V'), WG_VIDEO_FORMAT_I420}, {MAKEFOURCC('I','4','2','0'), WG_VIDEO_FORMAT_I420}, {MAKEFOURCC('N','V','1','2'), WG_VIDEO_FORMAT_NV12},
        {MAKEFOURCC('P','0','1','0'), WG_VIDEO_FORMAT_P010_10LE}, {MAKEFOURCC('U','Y','V','Y'), WG_VIDEO_FORMAT_UYVY}, {MAKEFOURCC('Y','U','Y','2'), WG_VIDEO_FORMAT_YUY2},
        {MAKEFOURCC('Y','V','1','2'), WG_VIDEO_FORMAT_YV12}, {MAKEFOURCC('Y','V','Y','U'), WG_VIDEO_FORMAT_YVYU}};
    static const struct { const GUID *g; enum wg_video_format f; } ds[] = {
        {&MEDIASUBTYPE_ARGB32, WG_VIDEO_FORMAT_BGRA}, {&MEDIASUBTYPE_RGB32, WG_VIDEO_FORMAT_BGRx}, {&MEDIASUBTYPE_RGB24, WG_VIDEO_FORMAT_BGR},
        {&MEDIASUBTYPE_RGB555, WG_VIDEO_FORMAT_RGB15}, {&MEDIASUBTYPE_RGB565, WG_VIDEO_FORMAT_RGB16}};
    unsigned i;
    if (g->Data2 == 0 && g->Data3 == 0x10 && !memcmp(g->Data4, "\x80\x00\x00\xaa\x00\x38\x9b\x71", 8))
        for (i = 0; i < ARRAY_SIZE(t); i++) if (t[i].id == g->Data1) return t[i].f;
    for (i = 0; i < ARRAY_SIZE(ds); i++) if (IsEqualGUID(g, ds[i].g)) return ds[i].f;
    return WG_VIDEO_FORMAT_UNKNOWN;
}
static bool surf_from_mf(struct surf *m, const MFVIDEOFORMAT *v, UINT32 al)
{
    const MFVideoArea *a = &v->videoInfo.MinimumDisplayAperture;
    memset(m, 0, sizeof *m);
    if ((m->f = raw_from_guid(&v->guidFormat)) == WG_VIDEO_FORMAT_UNKNOWN) return false;
    m->al = al; m->cw = (v->videoInfo.dwWidth + al) & ~al; m->ch = (v->videoInfo.dwHeight + al) & ~al; m->w = v->videoInfo.dwWidth; m->h = v->videoInfo.dwHeight;
    if (a->Area.cx > 0 && a->Area.cy > 0 && a->OffsetX.value >= 0 && a->OffsetY.value >= 0 && a->OffsetX.value + a->Area.cx <= m->cw && a->OffsetY.value + a->Area.cy <= m->ch)
    { m->x = a->OffsetX.value; m->y = a->OffsetY.value; m->w = a->Area.cx; m->h = a->Area.cy; }
    m->up = (v->videoInfo.VideoFlags & MFVideoFlag_BottomUpLinearRep) != 0;
    return true;
}
static bool want_from_wave(struct wg_format *f, const WAVEFORMATEX *w, UINT32 size)
{
    WORD tag = w->wFormatTag; const WAVEFORMATEXTENSIBLE *x = (const WAVEFORMATEXTENSIBLE *)w;
    memset(f, 0, sizeof *f); f->major_type = WG_MAJOR_TYPE_AUDIO; f->u.audio.channels = w->nChannels; f->u.audio.rate = w->nSamplesPerSec;
    if (tag == WAVE_FORMAT_EXTENSIBLE && size >= sizeof *x) { tag = (WORD)x->SubFormat.Data1; f->u.audio.channel_mask = x->dwChannelMask; }
    if (tag == WAVE_FORMAT_PCM) f->u.audio.format = w->wBitsPerSample == 8 ? WG_AUDIO_FORMAT_U8 : w->wBitsPerSample == 24 ? WG_AUDIO_FORMAT_S24LE : w->wBitsPerSample == 32 ? WG_AUDIO_FORMAT_S32LE : WG_AUDIO_FORMAT_S16LE;
    else if (tag == WAVE_FORMAT_IEEE_FLOAT) f->u.audio.format = w->wBitsPerSample == 64 ? WG_AUDIO_FORMAT_F64LE : WG_AUDIO_FORMAT_F32LE;
    else return false;
    return w->nChannels && w->nSamplesPerSec;
}
/* an AAC type has 12 bytes about the stream before the configuration the decoder wants; *adts: the frames bring headers of their own */
static bool params_from_wave_mf(AVCodecParameters *a, const WAVEFORMATEX *w, UINT32 size, bool *adts)
{
    WAVEFORMATEX *c = NULL; const BYTE *x = (const BYTE *)(w + 1); int n = size > sizeof *w ? min((int)w->cbSize, (int)(size - sizeof *w)) : 0; WORD tag = w->wFormatTag; bool ok;
    *adts = false;
    if (tag == WAVE_FORMAT_EXTENSIBLE && n >= 22) { tag = (WORD)((const WAVEFORMATEXTENSIBLE *)w)->SubFormat.Data1; x += 22; n -= 22; }
    if (tag == WAVE_FORMAT_MPEG_HEAAC || tag == WAVE_FORMAT_RAW_AAC1)
    {
        if (tag == WAVE_FORMAT_MPEG_HEAAC && n >= 12) { *adts = x[0] == 1; x += 12; n -= 12; }
        a->codec_type = AVMEDIA_TYPE_AUDIO; a->codec_id = AV_CODEC_ID_AAC; a->sample_rate = w->nSamplesPerSec; av_channel_layout_default(&a->ch_layout, w->nChannels);
        if (n > 0 && !*adts && (a->extradata = av_mallocz(n + AV_INPUT_BUFFER_PADDING_SIZE))) { memcpy(a->extradata, x, n); a->extradata_size = n; }
        return true;
    }
    if (!(c = malloc(sizeof *c + n))) return false;
    *c = *w; c->wFormatTag = tag; c->cbSize = n; memcpy(c + 1, x, n);
    rx_params_from_wave(a, c, sizeof *c + n);
    if (tag == WAVE_FORMAT_IEEE_FLOAT) a->codec_id = w->wBitsPerSample == 64 ? AV_CODEC_ID_PCM_F64LE : AV_CODEC_ID_PCM_F32LE;
    ok = a->codec_id != AV_CODEC_ID_NONE;
    free(c);
    return ok;
}
HRESULT rx_mf_create(const struct wg_media_type *in, const struct wg_media_type *out, const struct wg_transform_attrs *attrs, wg_transform_t *transform)
{
    AVCodecParameters *a = avcodec_parameters_alloc(); struct wg_format want; struct surf to = {0}, from = {0}; HRESULT hr = MF_E_INVALIDMEDIATYPE; bool raw = false, parse = false, ok = false; int unit = 0;
    const bool pic = IsEqualGUID(&out->major, &MFMediaType_Video); AVRational fps = {0, 1};

    *transform = 0;
    if (!a) return E_OUTOFMEMORY;
    memset(&want, 0, sizeof want);
    if (!IsEqualGUID(&in->major, &out->major)) goto done;
    if (pic)
    {
        const MFVIDEOFORMAT *v = in->u.video; const BYTE *x = (const BYTE *)(v + 1); int n = in->format_size > sizeof *v ? (int)(in->format_size - sizeof *v) : 0; unsigned i;
        if (!surf_from_mf(&to, out->u.video, attrs->output_plane_align)) goto done;
        want.major_type = WG_MAJOR_TYPE_VIDEO; want.u.video.format = to.f; want.u.video.width = to.w; want.u.video.height = to.h;
        want.u.video.fps_n = v->videoInfo.FramesPerSecond.Numerator; want.u.video.fps_d = v->videoInfo.FramesPerSecond.Denominator;
        fps = (AVRational){want.u.video.fps_n, want.u.video.fps_d ? want.u.video.fps_d : 1};
        a->codec_type = AVMEDIA_TYPE_VIDEO; a->width = v->videoInfo.dwWidth; a->height = v->videoInfo.dwHeight; a->bits_per_coded_sample = 24;
        if (surf_from_mf(&from, v, 0)) { raw = true; a->codec_id = AV_CODEC_ID_RAWVIDEO; a->format = av_from_wg(from.f); }
        else
        {
            a->codec_tag = v->guidFormat.Data1; a->codec_id = av_codec_get_id((const struct AVCodecTag *const[]){avformat_get_riff_video_tags(), 0}, bmi_clean(v->guidFormat.Data1));
            for (i = 0; i < ARRAY_SIZE(ids); i++) if (IsEqualGUID(&v->guidFormat, ids[i].sub))
            {
                const struct mpeg_video_format *m = (const struct mpeg_video_format *)v;
                a->codec_id = ids[i].id; x = m->sequence_header; n = in->format_size > offsetof(struct mpeg_video_format, sequence_header) ? min((int)m->sequence_header_count, (int)(in->format_size - offsetof(struct mpeg_video_format, sequence_header))) : 0;
            }
            if (n > 0 && (a->extradata = av_mallocz(n + AV_INPUT_BUFFER_PADDING_SIZE))) { memcpy(a->extradata, x, n); a->extradata_size = n; }
            parse = !attrs->low_latency && (a->codec_id == AV_CODEC_ID_H264 || a->codec_id == AV_CODEC_ID_MPEG1VIDEO || a->codec_id == AV_CODEC_ID_MPEG2VIDEO || a->codec_id == AV_CODEC_ID_HEVC);
        }
        ok = a->codec_id != AV_CODEC_ID_NONE;
    }
    else if (IsEqualGUID(&out->major, &MFMediaType_Audio) && want_from_wave(&want, out->u.audio, out->format_size) && params_from_wave_mf(a, in->u.audio, in->format_size, &parse))
    {
        parse |= is_mpa(a->codec_id); ok = true;
        if (a->codec_id == AV_CODEC_ID_WMAV1 || a->codec_id == AV_CODEC_ID_WMAV2 || a->codec_id == AV_CODEC_ID_WMAPRO || a->codec_id == AV_CODEC_ID_WMALOSSLESS || a->codec_id == AV_CODEC_ID_WMAVOICE) unit = a->block_align;
    }
    if (ok && SUCCEEDED(hr = transform_new(a, &want, attrs, parse, transform)))
    {
        struct wg_transform *t = trf(*transform);
        t->d.mf = true; t->d.to = to; t->from = from; t->raw = raw; t->unit = unit; t->fps = fps;
        if (pic) t->sub = out->u.video->guidFormat;
    }
done:
    if (FAILED(hr)) WARN("No transform: %s, hr %#lx.\n", avcodec_get_name(a->codec_id), hr);
    avcodec_parameters_free(&a);
    return hr;
}
/* the type of what comes out now; the format is CoTaskMemFree's */
HRESULT rx_mf_output(wg_transform_t transform, struct wg_media_type *type)
{
    struct wg_transform *t = trf(transform); MFVIDEOFORMAT *v; AVRational r;
    memset(type, 0, sizeof *type);
    if (!t || !t->d.video) return E_NOTIMPL;
    if (!(v = CoTaskMemAlloc(sizeof *v))) return E_OUTOFMEMORY;
    memset(v, 0, sizeof *v); v->dwSize = sizeof *v;
    EnterCriticalSection(&t->cs);
    v->guidFormat = t->sub; v->videoInfo.dwWidth = t->d.to.cw; v->videoInfo.dwHeight = t->d.to.ch;
    if (t->d.to.w != t->d.to.cw || t->d.to.h != t->d.to.ch)
    {
        MFVideoArea *a = &v->videoInfo.MinimumDisplayAperture;
        a->OffsetX.value = t->d.to.x; a->OffsetY.value = t->d.to.y; a->Area.cx = t->d.to.w; a->Area.cy = t->d.to.h;
        v->videoInfo.GeometricAperture = v->videoInfo.PanScanAperture = *a;
    }
    r = t->d.frame ? t->d.frame->sample_aspect_ratio : (AVRational){1, 1};
    if (r.num <= 0 || r.den <= 0) r = (AVRational){1, 1};
    v->videoInfo.PixelAspectRatio.Numerator = r.num; v->videoInfo.PixelAspectRatio.Denominator = r.den;
    r = t->d.dec->framerate.num > 0 && t->d.dec->framerate.den > 0 ? t->d.dec->framerate : t->fps;
    if (r.num > 0) { v->videoInfo.FramesPerSecond.Numerator = r.num; v->videoInfo.FramesPerSecond.Denominator = r.den; }
    LeaveCriticalSection(&t->cs);
    type->major = MFMediaType_Video; type->format_size = sizeof *v; type->u.video = v;
    return S_OK;
}
HRESULT rx_mf_set_output(wg_transform_t transform, const struct wg_media_type *type)
{
    struct wg_transform *t = trf(transform); struct surf to; struct wg_format want;
    if (!t) return E_UNEXPECTED;
    if (t->d.video)
    {
        if (!IsEqualGUID(&type->major, &MFMediaType_Video) || !surf_from_mf(&to, type->u.video, t->attrs.output_plane_align)) return MF_E_INVALIDMEDIATYPE;
        EnterCriticalSection(&t->cs); t->d.to = to; t->sub = type->u.video->guidFormat; LeaveCriticalSection(&t->cs);
        return S_OK;
    }
    if (!IsEqualGUID(&type->major, &MFMediaType_Audio) || !want_from_wave(&want, type->u.audio, type->format_size)) return MF_E_INVALIDMEDIATYPE;
    EnterCriticalSection(&t->cs); t->d.want = want; t->off = 0; LeaveCriticalSection(&t->cs);
    return S_OK;
}

/* is there a decoder?  (asked when a filter is made) */
static HRESULT have_decoder(enum AVCodecID id) { return avcodec_find_decoder(id) ? S_OK : MF_E_INVALIDMEDIATYPE; }
HRESULT check_audio_transform_support(const WAVEFORMATEX *input, const WAVEFORMATEX *output)
{
    AVCodecParameters *a = avcodec_parameters_alloc(); HRESULT hr;
    if (!a) return E_OUTOFMEMORY;
    rx_params_from_wave(a, input, sizeof *input + input->cbSize);
    hr = have_decoder(a->codec_id);
    avcodec_parameters_free(&a);
    return hr;
}
HRESULT check_video_transform_support(const MFVIDEOFORMAT *input, const MFVIDEOFORMAT *output)
{
    enum AVCodecID id = av_codec_get_id((const struct AVCodecTag *const[]){avformat_get_riff_video_tags(), 0}, input->guidFormat.Data1); unsigned i;
    for (i = 0; i < ARRAY_SIZE(ids); i++) if (IsEqualGUID(&input->guidFormat, ids[i].sub)) id = ids[i].id;
    return have_decoder(id);
}

/* a stream of a file as DirectShow describes it, whatever codec it is: the
 * header an AVI file has, or one made from what is known */
bool rx_stream_media_type(wg_parser_stream_t stream, AM_MEDIA_TYPE *mt)
{
    const struct wg_parser_stream *s = strm(stream); const AVCodecParameters *a = s->st->codecpar;
    GUID g = {0, 0, 0x0010, {0x80, 0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71}}; int x = a->extradata_size;

    memset(mt, 0, sizeof *mt);
    if (a->codec_type == AVMEDIA_TYPE_AUDIO)
    {
        unsigned tag = a->codec_tag && a->codec_tag < 0x10000 ? a->codec_tag : av_codec_get_tag((const struct AVCodecTag *const[]){avformat_get_riff_audio_tags(), 0}, a->codec_id); WAVEFORMATEX *w;
        if (!tag || !(w = CoTaskMemAlloc(sizeof *w + x))) return false;
        w->wFormatTag = tag; w->nChannels = a->ch_layout.nb_channels; w->nSamplesPerSec = a->sample_rate; w->nAvgBytesPerSec = (DWORD)(a->bit_rate / 8);
        w->nBlockAlign = a->block_align ? a->block_align : 1; w->wBitsPerSample = a->bits_per_coded_sample; w->cbSize = x;
        if (x) memcpy(w + 1, a->extradata, x);
        g.Data1 = tag; mt->majortype = MEDIATYPE_Audio; mt->formattype = FORMAT_WaveFormatEx; mt->pbFormat = (BYTE *)w; mt->cbFormat = sizeof *w + x;
        mt->bFixedSizeSamples = a->block_align > 0; mt->lSampleSize = a->block_align;
    }
    else
    {
        unsigned tag = a->codec_tag ? a->codec_tag : av_codec_get_tag((const struct AVCodecTag *const[]){avformat_get_riff_video_tags(), 0}, a->codec_id); VIDEOINFOHEADER *v;
        AVRational r = s->st->avg_frame_rate.num > 0 ? s->st->avg_frame_rate : s->st->r_frame_rate;
        if (!tag || !(v = CoTaskMemAlloc(sizeof *v + x))) return false;
        memset(v, 0, sizeof *v);
        SetRect(&v->rcSource, 0, 0, a->width, a->height); v->rcTarget = v->rcSource;
        v->dwBitRate = (DWORD)a->bit_rate; v->AvgTimePerFrame = r.num > 0 && r.den > 0 ? av_rescale(10000000, r.den, r.num) : 0;
        v->bmiHeader.biSize = sizeof v->bmiHeader + x; v->bmiHeader.biWidth = a->width; v->bmiHeader.biHeight = a->height; v->bmiHeader.biPlanes = 1;
        v->bmiHeader.biBitCount = a->bits_per_coded_sample ? a->bits_per_coded_sample : 24; v->bmiHeader.biCompression = tag; v->bmiHeader.biSizeImage = a->width * a->height * 3;
        if (x) memcpy(v + 1, a->extradata, x);
        g.Data1 = tag; mt->majortype = MEDIATYPE_Video; mt->formattype = FORMAT_VideoInfo; mt->pbFormat = (BYTE *)v; mt->cbFormat = sizeof *v + x;
        mt->bTemporalCompression = TRUE;
    }
    mt->subtype = g;
    return true;
}

/* ==== decoders for MSVFW32.DLL and MSACM32.DLL ==============================
 *
 * Video for Windows and the ACM have codecs that turn one packet into one
 * picture, or a run of bytes into sound.  src/wine/msvfw32_media.c and
 * msacm32_media.c are such codecs; the work is done here.  (A codec of a
 * program or of Windows itself comes before them.)
 */
static DWORD bmi_clean(DWORD fcc)                       /* some files have the letters small */
{
    char *c = (char *)&fcc; int i;
    for (i = 0; i < 4; i++) if (c[i] >= 'a' && c[i] <= 'z') c[i] -= 32;
    return fcc;
}
static enum AVCodecID bmi_codec(const BITMAPINFOHEADER *in)
{
    enum AVCodecID id = av_codec_get_id((const struct AVCodecTag *const[]){avformat_get_riff_video_tags(), 0}, in->biCompression);
    if (id == AV_CODEC_ID_NONE) id = av_codec_get_id((const struct AVCodecTag *const[]){avformat_get_riff_video_tags(), 0}, bmi_clean(in->biCompression));
    if (in->biCompression == BI_RLE8) id = AV_CODEC_ID_MSRLE;
    return id == AV_CODEC_ID_RAWVIDEO ? AV_CODEC_ID_NONE : id;
}
static bool want_from_bmi(struct wg_format *f, const BITMAPINFOHEADER *o, int w, int h)
{
    memset(f, 0, sizeof *f);
    f->major_type = WG_MAJOR_TYPE_VIDEO; f->u.video.width = w; f->u.video.fps_n = f->u.video.fps_d = 1;
    f->u.video.height = o->biHeight > 0 ? -h : h;       /* (rows from the bottom up) */
    switch (o->biCompression)
    {
    case BI_RGB: f->u.video.format = o->biBitCount == 32 ? WG_VIDEO_FORMAT_BGRx : o->biBitCount == 24 ? WG_VIDEO_FORMAT_BGR : o->biBitCount == 16 ? WG_VIDEO_FORMAT_RGB15 : WG_VIDEO_FORMAT_UNKNOWN; break;
    case BI_BITFIELDS:
    {
        const DWORD *m = (const DWORD *)(o + 1);        /* (behind the header, or in it: the same place) */
        f->u.video.format = o->biBitCount == 32 && m[0] == 0xff0000 ? WG_VIDEO_FORMAT_BGRx : o->biBitCount != 16 ? WG_VIDEO_FORMAT_UNKNOWN : m[0] == 0xf800 ? WG_VIDEO_FORMAT_RGB16 : m[0] == 0x7c00 ? WG_VIDEO_FORMAT_RGB15 : WG_VIDEO_FORMAT_UNKNOWN;
        break;
    }
    case MAKEFOURCC('Y','U','Y','2'): f->u.video.format = WG_VIDEO_FORMAT_YUY2; f->u.video.height = h; break;
    case MAKEFOURCC('U','Y','V','Y'): f->u.video.format = WG_VIDEO_FORMAT_UYVY; f->u.video.height = h; break;
    case MAKEFOURCC('Y','V','1','2'): f->u.video.format = WG_VIDEO_FORMAT_YV12; f->u.video.height = h; break;
    case MAKEFOURCC('I','4','2','0'): case MAKEFOURCC('I','Y','U','V'): f->u.video.format = WG_VIDEO_FORMAT_I420; f->u.video.height = h; break;
    default: f->u.video.format = WG_VIDEO_FORMAT_UNKNOWN; break;
    }
    return f->u.video.format != WG_VIDEO_FORMAT_UNKNOWN;
}
/* can the pictures of a stream with this header be decoded (and, with out, given in that form)?  *name: the codec's */
BOOL WINAPI RxPictureQuery(const BITMAPINFOHEADER *in, const BITMAPINFOHEADER *out, char *name, DWORD n)
{
    enum AVCodecID id = bmi_codec(in); const AVCodec *c; struct wg_format f;
    if (id == AV_CODEC_ID_NONE || !(c = avcodec_find_decoder(id))) return FALSE;
    if (name) { lstrcpynA(name, c->long_name ? c->long_name : c->name, n); }
    return !out || want_from_bmi(&f, out, out->biWidth, abs(out->biHeight));
}
void *WINAPI RxPictureOpen(const BITMAPINFOHEADER *in, DWORD size)
{
    static const struct wg_transform_attrs attrs = {.input_queue_length = 4}; struct wg_format want; wg_transform_t t = 0;
    AVCodecParameters *a = avcodec_parameters_alloc(); BITMAPINFOHEADER o = {sizeof o, in->biWidth, abs(in->biHeight), 1, 24, BI_RGB}; int x = (int)size - (int)sizeof *in;

    if (!a) return NULL;
    want_from_bmi(&want, &o, o.biWidth, o.biHeight);
    a->codec_type = AVMEDIA_TYPE_VIDEO; a->width = in->biWidth; a->height = abs(in->biHeight); a->bits_per_coded_sample = in->biBitCount; a->codec_tag = in->biCompression; a->codec_id = bmi_codec(in);
    if (x > 0 && (a->extradata = av_mallocz(x + AV_INPUT_BUFFER_PADDING_SIZE))) { memcpy(a->extradata, in + 1, x); a->extradata_size = x; }
    if (a->codec_id != AV_CODEC_ID_NONE) transform_new(a, &want, &attrs, false, &t);
    avcodec_parameters_free(&a);
    return (void *)(ULONG_PTR)t;
}
/* one packet -> the picture in out's form, w x h large, into bits: 1; there is none to be drawn: 0; the data are wrong: -1.
 * bits NULL: only decoded (the pictures behind it need it) */
int WINAPI RxPictureDecode(void *h, const void *data, DWORD n, BOOL key, const BITMAPINFOHEADER *out, int w, int hh, void *bits)
{
    struct wg_transform *t = h; struct wg_sample s = {0}; struct wg_format want; int r = 0;

    if (!t) return -1;
    if (out && !want_from_bmi(&want, out, w, hh)) return -1;
    s.data = (ULONG_PTR)data; s.size = s.max_size = n; s.flags = key ? WG_SAMPLE_FLAG_SYNC_POINT : 0;
    EnterCriticalSection(&t->cs);
    if (n) wg_transform_push_data((ULONG_PTR)t, &s);
    if (out) t->d.want = want;
    for (;;)                                            /* (the newest one; a second frame in a packet belongs to a later time) */
    {
        if (!t->d.have)
        {
            r = deco_frame(&t->d, 0);
            if (r < 0) { deco_flush(&t->d, 0); r = 0; break; }
            if (!r) { if (t->qn && trf_feed(t)) continue; break; }
        }
        r = !bits || deco_picture(&t->d, bits) ? 1 : -1;
        t->d.have = false;
        break;
    }
    LeaveCriticalSection(&t->cs);
    return r;
}
void WINAPI RxPictureReset(void *h) { wg_transform_flush((ULONG_PTR)h); }
void WINAPI RxPictureClose(void *h) { wg_transform_destroy((ULONG_PTR)h); }

BOOL WINAPI RxSoundQuery(const WAVEFORMATEX *in, char *name, DWORD n)
{
    enum AVCodecID id = av_codec_get_id((const struct AVCodecTag *const[]){avformat_get_riff_audio_tags(), 0}, in->wFormatTag); const AVCodec *c;
    if (id == AV_CODEC_ID_NONE || is_pcm(id) || !(c = avcodec_find_decoder(id))) return FALSE;
    if (name) lstrcpynA(name, c->long_name ? c->long_name : c->name, n);
    return TRUE;
}
void *WINAPI RxSoundOpen(const WAVEFORMATEX *in, const WAVEFORMATEX *out)
{
    static const struct wg_transform_attrs attrs = {.input_queue_length = 4}; struct wg_format want; wg_transform_t t = 0;
    AVCodecParameters *a = avcodec_parameters_alloc();

    if (!a) return NULL;
    memset(&want, 0, sizeof want);
    want.major_type = WG_MAJOR_TYPE_AUDIO; want.u.audio.channels = out->nChannels; want.u.audio.rate = out->nSamplesPerSec;
    want.u.audio.format = out->wBitsPerSample == 8 ? WG_AUDIO_FORMAT_U8 : out->wBitsPerSample == 24 ? WG_AUDIO_FORMAT_S24LE : out->wBitsPerSample == 32 ? (out->wFormatTag == WAVE_FORMAT_IEEE_FLOAT ? WG_AUDIO_FORMAT_F32LE : WG_AUDIO_FORMAT_S32LE) : WG_AUDIO_FORMAT_S16LE;
    rx_params_from_wave(a, in, sizeof *in + in->cbSize);
    if (a->codec_id != AV_CODEC_ID_NONE) transform_new(a, &want, &attrs, true, &t);
    avcodec_parameters_free(&a);
    return (void *)(ULONG_PTR)t;
}
/* src: n bytes, all are taken (*used says so; 0 when the last ones wait for room) -> how many bytes of sound came into dst */
DWORD WINAPI RxSoundConvert(void *h, const void *src, DWORD n, DWORD *used, void *dst, DWORD room, BOOL end)
{
    struct wg_transform *t = h; struct wg_sample s = {0}; DWORD got = 0;

    if (used) *used = 0;
    if (!t) return 0;
    if (n)
    {
        s.data = (ULONG_PTR)src; s.size = s.max_size = n;
        if (wg_transform_push_data((ULONG_PTR)t, &s) == S_OK && used) *used = n;
    }
    if (end) wg_transform_drain((ULONG_PTR)t);
    for (;;)
    {
        memset(&s, 0, sizeof s); s.data = (ULONG_PTR)dst + got; s.max_size = room - got;
        if (room - got < sample_bytes(t->d.want.u.audio.format) * t->d.want.u.audio.channels || wg_transform_read_data((ULONG_PTR)t, &s) != S_OK) break;
        got += s.size;
    }
    return got;
}
void WINAPI RxSoundReset(void *h) { wg_transform_flush((ULONG_PTR)h); }
void WINAPI RxSoundClose(void *h) { wg_transform_destroy((ULONG_PTR)h); }
