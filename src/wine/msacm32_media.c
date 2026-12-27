/*
 * msacm32_media.c - the codecs that are in MSACM32.DLL itself: MP3, Windows
 *                   Media Audio, AC-3 ... to PCM, by REXMEDIA.DLL
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Windows' ACM has ADPCM (Microsoft's and IMA), G.711, GSM 6.10 and, since 98
 * and 2000, an MP3 decoder; each is a driver file of its own there.  Windows
 * NT 3.1 has no ACM.  Wine's drivers for the first four are part of this DLL
 * (msacm32_*.c), and this one is for everything FFmpeg decodes.  Codecs that
 * are installed ("msacm.xxx" in Drivers32) come before all of them.
 *
 * It does not encode: it says ACMERR_NOTPOSSIBLE and names no formats that a
 * dialog could offer for saving.
 */
#include <stdarg.h>
#include <windef.h>
#include <winbase.h>
#include <wingdi.h>
#include <winuser.h>
#include <winnls.h>
#include <mmsystem.h>
#include <mmreg.h>
#include <msacm.h>
#include <msacmdrv.h>
#include <string.h>
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(msacm);

static BOOL (WINAPI *p_query)(const WAVEFORMATEX *in, char *name, DWORD n);
static void *(WINAPI *p_open)(const WAVEFORMATEX *in, const WAVEFORMATEX *out);
static DWORD (WINAPI *p_convert)(void *h, const void *src, DWORD n, DWORD *used, void *dst, DWORD room, BOOL end);
static void (WINAPI *p_reset)(void *h);
static void (WINAPI *p_close)(void *h);
static BOOL ready(void)
{
    static LONG st;                                     /* 1 it is there, -1 it is not */
    if (!st)
    {
        HMODULE m = LoadLibraryA("rexmedia.dll");
        if (m)
        {
            p_query = (void *)GetProcAddress(m, "RxSoundQuery"); p_open = (void *)GetProcAddress(m, "RxSoundOpen"); p_convert = (void *)GetProcAddress(m, "RxSoundConvert");
            p_reset = (void *)GetProcAddress(m, "RxSoundReset"); p_close = (void *)GetProcAddress(m, "RxSoundClose");
        }
        st = p_query && p_open && p_convert && p_reset && p_close ? 1 : -1;
        if (st < 0) WARN("REXMEDIA.DLL is not here.\n");
    }
    return st > 0;
}

/* tag, bytes of its format, samples of a frame at most, name */
static const struct { WORD tag, size, frame; const WCHAR *name; } g_tags[] =
{
    {WAVE_FORMAT_PCM, sizeof(PCMWAVEFORMAT), 1, L"PCM"},
    {WAVE_FORMAT_MPEGLAYER3, sizeof(MPEGLAYER3WAVEFORMAT), 1152, L"MPEG Layer-3"},
    {WAVE_FORMAT_MPEG, sizeof(MPEG1WAVEFORMAT), 1152, L"MPEG"},
    {0x160, sizeof(WAVEFORMATEX) + 4, 2048, L"Windows Media Audio V1"},
    {0x161, sizeof(WAVEFORMATEX) + 10, 2048, L"Windows Media Audio V2"},
    {0x162, sizeof(WAVEFORMATEX) + 18, 4096, L"Windows Media Audio Professional"},
    {0x163, sizeof(WAVEFORMATEX) + 18, 4096, L"Windows Media Audio Lossless"},
    {0x2000, sizeof(WAVEFORMATEX), 1536, L"AC-3"},
    {0xff, sizeof(WAVEFORMATEX) + 32, 1024, L"AAC"},
};
static int tag_index(DWORD tag) { int i; for (i = 0; i < ARRAY_SIZE(g_tags); i++) if (g_tags[i].tag == tag) return i; return -1; }
static BOOL pcm_ok(const WAVEFORMATEX *w)               /* what comes out: 8 or 16 bits, one or two channels, any rate */
{ return w->wFormatTag == WAVE_FORMAT_PCM && w->nChannels >= 1 && w->nChannels <= 2 && (w->wBitsPerSample == 8 || w->wBitsPerSample == 16) && w->nSamplesPerSec >= 4000 && w->nSamplesPerSec <= 96000; }
static BOOL packed_ok(const WAVEFORMATEX *w) { return tag_index(w->wFormatTag) > 0 && w->nChannels >= 1 && w->nChannels <= 8 && w->nSamplesPerSec >= 4000 && w->nSamplesPerSec <= 96000; }

static LRESULT details(ACMDRIVERDETAILSW *d)
{
    DWORD n = d->cbStruct; ACMDRIVERDETAILSW t = {sizeof t};
    t.fccType = ACMDRIVERDETAILS_FCCTYPE_AUDIOCODEC; t.fccComp = ACMDRIVERDETAILS_FCCCOMP_UNDEFINED; t.wMid = MM_FRAUNHOFER_IIS; t.wPid = MM_FHGIIS_MPEGLAYER3_DECODE;
    t.vdwACM = 0x03320000; t.vdwDriver = 0x01000000; t.fdwSupport = ACMDRIVERDETAILS_SUPPORTF_CODEC; t.cFormatTags = ARRAY_SIZE(g_tags);
    lstrcpyW(t.szShortName, L"RetroExtender media"); lstrcpyW(t.szLongName, L"RetroExtender media decoder (MP3, WMA, AC-3, AAC)");
    lstrcpyW(t.szCopyright, L"FFmpeg developers, ages2001"); lstrcpyW(t.szLicensing, L"LGPL 2.1 or later, GPL 2");
    if (n > sizeof t) n = sizeof t;
    t.cbStruct = n; memcpy(d, &t, n);
    return MMSYSERR_NOERROR;
}
static LRESULT tag_details(ACMFORMATTAGDETAILSW *d, DWORD query)
{
    int i = -1;
    switch (query)
    {
    case ACM_FORMATTAGDETAILSF_INDEX: i = d->dwFormatTagIndex < ARRAY_SIZE(g_tags) ? (int)d->dwFormatTagIndex : -1; break;
    case ACM_FORMATTAGDETAILSF_LARGESTSIZE: if (d->dwFormatTag == WAVE_FORMAT_UNKNOWN) { i = tag_index(0xff); break; }   /* fall through */
    case ACM_FORMATTAGDETAILSF_FORMATTAG: i = tag_index(d->dwFormatTag); break;
    default: return MMSYSERR_NOTSUPPORTED;
    }
    if (i < 0) return ACMERR_NOTPOSSIBLE;
    d->dwFormatTagIndex = i; d->dwFormatTag = g_tags[i].tag; d->cbFormatSize = g_tags[i].size; d->fdwSupport = ACMDRIVERDETAILS_SUPPORTF_CODEC;
    d->cStandardFormats = 0;                            /* (the PCM converter lists the PCM formats) */
    lstrcpyW(d->szFormatTag, g_tags[i].name);
    return MMSYSERR_NOERROR;
}
static LRESULT format_details(ACMFORMATDETAILSW *d, DWORD query)
{
    if (query != ACM_FORMATDETAILSF_FORMAT) return query == ACM_FORMATDETAILSF_INDEX ? ACMERR_NOTPOSSIBLE : MMSYSERR_NOTSUPPORTED;
    if (!pcm_ok(d->pwfx) && !packed_ok(d->pwfx)) return ACMERR_NOTPOSSIBLE;
    d->fdwSupport = ACMDRIVERDETAILS_SUPPORTF_CODEC; d->szFormat[0] = 0;      /* (the ACM writes it) */
    return MMSYSERR_NOERROR;
}
static LRESULT suggest(ACMDRVFORMATSUGGEST *s)
{
    const WAVEFORMATEX *a = s->pwfxSrc; WAVEFORMATEX *b = s->pwfxDst;
    if (s->cbwfxSrc < sizeof(PCMWAVEFORMAT) || s->cbwfxDst < sizeof(PCMWAVEFORMAT) || !packed_ok(a)) return ACMERR_NOTPOSSIBLE;
    if (!(s->fdwSuggest & ACM_FORMATSUGGESTF_WFORMATTAG)) b->wFormatTag = WAVE_FORMAT_PCM;
    if (!(s->fdwSuggest & ACM_FORMATSUGGESTF_NCHANNELS)) b->nChannels = min(a->nChannels, 2);
    if (!(s->fdwSuggest & ACM_FORMATSUGGESTF_NSAMPLESPERSEC)) b->nSamplesPerSec = a->nSamplesPerSec;
    if (!(s->fdwSuggest & ACM_FORMATSUGGESTF_WBITSPERSAMPLE)) b->wBitsPerSample = 16;
    if (!pcm_ok(b)) return ACMERR_NOTPOSSIBLE;
    b->nBlockAlign = b->nChannels * b->wBitsPerSample / 8; b->nAvgBytesPerSec = b->nSamplesPerSec * b->nBlockAlign;
    return MMSYSERR_NOERROR;
}

static LRESULT stream_open(ACMDRVSTREAMINSTANCE *i)
{
    if (!packed_ok(i->pwfxSrc) || !pcm_ok(i->pwfxDst)) return ACMERR_NOTPOSSIBLE;
    if (i->pwfxSrc->wFormatTag == WAVE_FORMAT_MPEGLAYER3 && (i->pwfxSrc->cbSize < MPEGLAYER3_WFX_EXTRA_BYTES || ((MPEGLAYER3WAVEFORMAT *)i->pwfxSrc)->wID != MPEGLAYER3_ID_MPEG)) return ACMERR_NOTPOSSIBLE;    /* (as on Windows) */
    if (!ready() || !p_query(i->pwfxSrc, NULL, 0)) return ACMERR_NOTPOSSIBLE;
    if (i->fdwOpen & ACM_STREAMOPENF_QUERY) return MMSYSERR_NOERROR;
    i->dwDriver = (DWORD_PTR)p_open(i->pwfxSrc, i->pwfxDst);
    TRACE("tag %#x, %lu Hz: decoder %p\n", i->pwfxSrc->wFormatTag, i->pwfxSrc->nSamplesPerSec, (void *)i->dwDriver);
    return i->dwDriver ? MMSYSERR_NOERROR : ACMERR_NOTPOSSIBLE;
}
static LRESULT stream_size(const ACMDRVSTREAMINSTANCE *i, ACMDRVSTREAMSIZE *s)
{
    const WAVEFORMATEX *a = i->pwfxSrc, *b = i->pwfxDst; int k = tag_index(a->wFormatTag);
    /* one packet and the sound of it at most; a rate the header does not tell: the lowest one that is likely */
    DWORD rate = a->nAvgBytesPerSec ? a->nAvgBytesPerSec : 4000, frame = g_tags[k].frame, in = a->nBlockAlign > 1 ? a->nBlockAlign : max(MulDiv(rate, frame, a->nSamplesPerSec), 1);
    DWORD secs = max((DWORD)MulDiv(in, a->nSamplesPerSec, rate), frame), out = (MulDiv(secs, b->nSamplesPerSec, a->nSamplesPerSec) + 1) * b->nBlockAlign, n;
    switch (s->fdwSize)
    {
    case ACM_STREAMSIZEF_SOURCE: n = (s->cbSrcLength + in - 1) / in; if (!n) return ACMERR_NOTPOSSIBLE; s->cbDstLength = (n + 1) * out; return MMSYSERR_NOERROR;     /* (a packet that was cut comes with the next one) */
    case ACM_STREAMSIZEF_DESTINATION: n = s->cbDstLength / out; if (!n) return ACMERR_NOTPOSSIBLE; s->cbSrcLength = max(n - 1, 1) * in; return MMSYSERR_NOERROR;
    }
    return MMSYSERR_NOTSUPPORTED;
}
static LRESULT stream_convert(ACMDRVSTREAMINSTANCE *i, ACMDRVSTREAMHEADER *h)
{
    void *d = (void *)i->dwDriver; DWORD used = 0;
    if (h->fdwConvert & ACM_STREAMCONVERTF_START) p_reset(d);
    h->cbDstLengthUsed = p_convert(d, h->pbSrc, h->cbSrcLength, &used, h->pbDst, h->cbDstLength, (h->fdwConvert & ACM_STREAMCONVERTF_END) != 0);      /* (at the end what the decoder still holds) */
    h->cbSrcLengthUsed = used;
    return MMSYSERR_NOERROR;
}

LRESULT CALLBACK rxa_media_proc(DWORD_PTR id, HDRVR drv, UINT msg, LPARAM a, LPARAM b)
{
    ACMDRVSTREAMINSTANCE *i = (ACMDRVSTREAMINSTANCE *)a;
    switch (msg)
    {
    case DRV_LOAD: case DRV_FREE: case DRV_ENABLE: case DRV_DISABLE: case DRV_OPEN: case DRV_CLOSE: return 1;
    case DRV_QUERYCONFIGURE: return 0;
    case DRV_INSTALL: case DRV_REMOVE: return DRVCNF_OK;
    case ACMDM_DRIVER_NOTIFY: case ACMDM_STREAM_PREPARE: case ACMDM_STREAM_UNPREPARE: return MMSYSERR_NOERROR;
    case ACMDM_DRIVER_DETAILS: return details((ACMDRIVERDETAILSW *)a);
    case ACMDM_FORMATTAG_DETAILS: return tag_details((ACMFORMATTAGDETAILSW *)a, (DWORD)b & ACM_FORMATTAGDETAILSF_QUERYMASK);
    case ACMDM_FORMAT_DETAILS: return format_details((ACMFORMATDETAILSW *)a, (DWORD)b & ACM_FORMATDETAILSF_QUERYMASK);
    case ACMDM_FORMAT_SUGGEST: return suggest((ACMDRVFORMATSUGGEST *)a);
    case ACMDM_STREAM_OPEN: return stream_open(i);
    case ACMDM_STREAM_CLOSE: if (i->dwDriver) p_close((void *)i->dwDriver); i->dwDriver = 0; return MMSYSERR_NOERROR;
    case ACMDM_STREAM_SIZE: return stream_size(i, (ACMDRVSTREAMSIZE *)b);
    case ACMDM_STREAM_CONVERT: return stream_convert(i, (ACMDRVSTREAMHEADER *)b);
    case ACMDM_STREAM_RESET: p_reset((void *)i->dwDriver); return MMSYSERR_NOERROR;
    case ACMDM_HARDWARE_WAVE_CAPS_INPUT: case ACMDM_HARDWARE_WAVE_CAPS_OUTPUT: case ACMDM_FILTERTAG_DETAILS: case ACMDM_FILTER_DETAILS: return MMSYSERR_NOTSUPPORTED;
    }
    return DefDriverProc(id, drv, msg, a, b);
}

/* ---- the codecs of this DLL, in the order in which they are asked ---- */
LRESULT CALLBACK PCM_DriverProc(DWORD_PTR id, HDRVR drv, UINT msg, LPARAM a, LPARAM b);
LRESULT CALLBACK rxa_msadpcm_proc(DWORD_PTR id, HDRVR drv, UINT msg, LPARAM a, LPARAM b);
LRESULT CALLBACK rxa_imaadpcm_proc(DWORD_PTR id, HDRVR drv, UINT msg, LPARAM a, LPARAM b);
LRESULT CALLBACK G711_DriverProc(DWORD_PTR id, HDRVR drv, UINT msg, LPARAM a, LPARAM b);
LRESULT CALLBACK GSM_DriverProc(DWORD_PTR id, HDRVR drv, UINT msg, LPARAM a, LPARAM b);
DRIVERPROC rxa_codec(int n, const WCHAR **alias)
{
    static const struct { const WCHAR *alias; DRIVERPROC proc; } c[] =
    {
        {L"msacm.imaadpcm", rxa_imaadpcm_proc}, {L"msacm.msadpcm", rxa_msadpcm_proc}, {L"msacm.msg711", G711_DriverProc}, {L"msacm.msgsm610", GSM_DriverProc}, {L"msacm.rexmedia", rxa_media_proc}, {L"msacm32.dll", PCM_DriverProc},
    };
    if (n >= ARRAY_SIZE(c)) return NULL;
    *alias = c[n].alias;
    return c[n].proc;
}
