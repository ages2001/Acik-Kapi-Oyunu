/*
 * msvfw32_media.c - the codecs that are in MSVFW32.DLL itself
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Video for Windows asks the system's driver list for the codec of a film
 * ("vidc.XVID" in Drivers32).  Windows NT 3.1 has one codec there, and later
 * systems none of the many a film may need.  After the ones that are
 * installed come these: pictures not packed at all (msvfw32_dib.c), Cinepak, Microsoft RLE and Video 1 (Wine's,
 * msvfw32_cvid.c, _mrle.c, _cram.c), which need nothing else, and one for everything
 * REXMEDIA.DLL (src/media) can decode.  That one is no compressor.
 */
#include <stdarg.h>
#include <windef.h>
#include <winbase.h>
#include <wingdi.h>
#include <winuser.h>
#include <mmsystem.h>
#include <vfw.h>
#include <stdlib.h>
#include <string.h>
#include "msvfw32_media.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(msvideo);

LRESULT WINAPI ICCVID_DriverProc(DWORD_PTR id, HDRVR drv, UINT msg, LPARAM a, LPARAM b);
LRESULT CALLBACK MSRLE32_DriverProc(DWORD_PTR id, HDRVR drv, UINT msg, LPARAM a, LPARAM b);
LRESULT WINAPI CRAM_DriverProc(DWORD_PTR id, HDRVR drv, UINT msg, LPARAM a, LPARAM b);
static LRESULT CALLBACK media_proc(DWORD_PTR id, HDRVR drv, UINT msg, LPARAM a, LPARAM b);

static const struct { char fcc[5]; DRIVERPROC proc; const WCHAR *name; } g_codecs[] =
{
    {"DIB ", rxv_dib_proc}, {"cvid", ICCVID_DriverProc}, {"mrle", MSRLE32_DriverProc}, {"msvc", CRAM_DriverProc}, {"CRAM", CRAM_DriverProc}, {"WHAM", CRAM_DriverProc},
    {"IV31", media_proc, L"Indeo Video 3"}, {"IV32", media_proc, L"Indeo Video 3"}, {"IV41", media_proc, L"Indeo Video 4"}, {"IV50", media_proc, L"Indeo Video 5"}, {"RT21", media_proc, L"Indeo Video 2"},
    {"XVID", media_proc, L"XviD MPEG-4"}, {"DIVX", media_proc, L"DivX 4 MPEG-4"}, {"DX50", media_proc, L"DivX 5 MPEG-4"}, {"FMP4", media_proc, L"MPEG-4"}, {"MP4V", media_proc, L"MPEG-4"}, {"MP4S", media_proc, L"MPEG-4"}, {"M4S2", media_proc, L"MPEG-4"}, {"3IV2", media_proc, L"3ivx MPEG-4"},
    {"DIV3", media_proc, L"DivX 3 MPEG-4"}, {"DIV4", media_proc, L"DivX 3 MPEG-4"}, {"DIV5", media_proc, L"DivX 3 MPEG-4"}, {"DIV6", media_proc, L"DivX 3 MPEG-4"}, {"AP41", media_proc, L"AngelPotion MPEG-4"}, {"COL1", media_proc, L"MPEG-4"},
    {"MPG4", media_proc, L"Microsoft MPEG-4 V1"}, {"MP42", media_proc, L"Microsoft MPEG-4 V2"}, {"MP43", media_proc, L"Microsoft MPEG-4 V3"}, {"DIV2", media_proc, L"Microsoft MPEG-4 V2"},
    {"WMV1", media_proc, L"Windows Media Video 7"}, {"WMV2", media_proc, L"Windows Media Video 8"}, {"WMV3", media_proc, L"Windows Media Video 9"}, {"WVC1", media_proc, L"VC-1"},
    {"H263", media_proc, L"H.263"}, {"I263", media_proc, L"Intel H.263"}, {"U263", media_proc, L"UB H.263"}, {"FLV1", media_proc, L"Sorenson H.263"}, {"H264", media_proc, L"H.264"}, {"X264", media_proc, L"H.264"}, {"AVC1", media_proc, L"H.264"},
    {"MJPG", media_proc, L"Motion JPEG"}, {"DMB1", media_proc, L"Motion JPEG (Matrox)"}, {"JPGL", media_proc, L"Motion JPEG (Pegasus)"}, {"mpg1", media_proc, L"MPEG-1"}, {"mpg2", media_proc, L"MPEG-2"}, {"dvsd", media_proc, L"DV"},
    {"VP30", media_proc, L"VP3"}, {"VP31", media_proc, L"VP3"}, {"VP50", media_proc, L"VP5"}, {"VP60", media_proc, L"VP6"}, {"VP61", media_proc, L"VP6"}, {"VP62", media_proc, L"VP6"}, {"VP70", media_proc, L"VP7"}, {"VP80", media_proc, L"VP8"}, {"VP90", media_proc, L"VP9"},
    {"HFYU", media_proc, L"HuffYUV"}, {"FFVH", media_proc, L"HuffYUV (FFmpeg)"}, {"LAGS", media_proc, L"Lagarith"}, {"ULRG", media_proc, L"Ut Video RGB"}, {"ULRA", media_proc, L"Ut Video RGBA"}, {"ULY0", media_proc, L"Ut Video YUV420"}, {"ULY2", media_proc, L"Ut Video YUV422"},
    {"FPS1", media_proc, L"Fraps"}, {"tsc2", media_proc, L"TechSmith Screen Codec 2"}, {"MSS1", media_proc, L"Windows Media Screen 7"}, {"MSS2", media_proc, L"Windows Media Screen 9"},
    {"ULTI", media_proc, L"IBM UltiMotion"}, {"DUCK", media_proc, L"TrueMotion 1"}, {"TM20", media_proc, L"TrueMotion 2"}, {"AURA", media_proc, L"Auravision Aura 1"}, {"AUR2", media_proc, L"Auravision Aura 2"}, {"CYUV", media_proc, L"Creative YUV"}, {"CLJR", media_proc, L"Cirrus Logic AccuPak"}, {"ASV1", media_proc, L"ASUS V1"}, {"ASV2", media_proc, L"ASUS V2"},
};
/* the n-th of them and its letters; NULL: there are no more */
DRIVERPROC rxv_codec(DWORD n, DWORD *fcc)
{
    if (n >= ARRAY_SIZE(g_codecs)) return NULL;
    memcpy(fcc, g_codecs[n].fcc, 4);
    return g_codecs[n].proc;
}

/* ---- REXMEDIA.DLL, loaded with the first film that needs it ---------------- */

static BOOL (WINAPI *p_query)(const BITMAPINFOHEADER *in, const BITMAPINFOHEADER *out, char *name, DWORD n);
static void *(WINAPI *p_open)(const BITMAPINFOHEADER *in, DWORD size);
static int (WINAPI *p_decode)(void *h, const void *data, DWORD n, BOOL key, const BITMAPINFOHEADER *out, int w, int hh, void *bits);
static void (WINAPI *p_close)(void *h);
static BOOL ready(void)
{
    static LONG st;                                     /* 1 it is there, -1 it is not */
    if (!st)
    {
        HMODULE m = LoadLibraryA("rexmedia.dll");
        if (m)
        {
            p_query = (void *)GetProcAddress(m, "RxPictureQuery"); p_open = (void *)GetProcAddress(m, "RxPictureOpen");
            p_decode = (void *)GetProcAddress(m, "RxPictureDecode"); p_close = (void *)GetProcAddress(m, "RxPictureClose");
        }
        st = p_query && p_open && p_decode && p_close ? 1 : -1;
        if (st < 0) WARN("REXMEDIA.DLL is not here: no codec for this film.\n");
    }
    return st > 0;
}

struct inst { DWORD fcc; void *h; BYTE *in; DWORD inn; BYTE *tmp; DWORD tmpn; };
/* a stream's header with everything that belongs to it: what a codec has put behind it, the colours */
static DWORD header_size(const BITMAPINFOHEADER *h)
{
    DWORD n = max(h->biSize, sizeof *h);
    if (h->biBitCount && h->biBitCount <= 8) n += 4 * (h->biClrUsed && h->biClrUsed <= 256 ? h->biClrUsed : 1u << h->biBitCount);
    return n;
}
static BOOL same_header(const struct inst *t, const BITMAPINFOHEADER *h)       /* (the length of the packet does not count) */
{
    BITMAPINFOHEADER a, b; DWORD n = header_size(h);
    if (!t->in || n != t->inn) return FALSE;
    a = *(BITMAPINFOHEADER *)t->in; b = *h; a.biSizeImage = b.biSizeImage = 0;
    return !memcmp(&a, &b, sizeof a) && !memcmp(t->in + sizeof a, h + 1, n - sizeof a);
}
static void shut(struct inst *t) { if (t->h) p_close(t->h); t->h = NULL; free(t->in); t->in = NULL; t->inn = 0; }
static BOOL start(struct inst *t, const BITMAPINFOHEADER *in)
{
    if (t->h && same_header(t, in)) return TRUE;
    if (!ready()) return FALSE;
    shut(t);
    t->inn = header_size(in);
    if (!(t->in = malloc(t->inn))) return FALSE;
    memcpy(t->in, in, t->inn);
    t->h = p_open(in, t->inn);
    TRACE("%s, %ldx%ld: decoder %p\n", debugstr_fourcc(in->biCompression), in->biWidth, in->biHeight, t->h);
    return t->h != NULL;
}
static LRESULT query(const BITMAPINFOHEADER *in, const BITMAPINFOHEADER *out, BOOL scale)
{
    char name[80]; unsigned i;
    for (i = 0; in && i < ARRAY_SIZE(g_codecs); i++)            /* (what the codecs for these refuse, Windows refuses) */
        if (g_codecs[i].proc != media_proc && !_strnicmp((const char *)&in->biCompression, g_codecs[i].fcc, 4)) return ICERR_BADFORMAT;
    if (!in || !ready() || !p_query(in, NULL, name, sizeof name)) return ICERR_BADFORMAT;
    if (!out) return ICERR_OK;
    if (!p_query(in, out, NULL, 0)) return ICERR_BADFORMAT;
    return scale || (out->biWidth == in->biWidth && abs(out->biHeight) == abs(in->biHeight)) ? ICERR_OK : ICERR_BADFORMAT;
}
/* the part sx, sy, sw, sh of the picture into the part dx, dy, dw, dh of the DIB */
static LRESULT decode(struct inst *t, DWORD flags, const BITMAPINFOHEADER *in, const void *data, const BITMAPINFOHEADER *out, void *bits, int dx, int dy, int dw, int dh, int sx, int sy, int sw, int sh)
{
    int w = in->biWidth, h = abs(in->biHeight), oh = abs(out->biHeight), fw, fh, r, y, by, st; DWORD n = flags & ICDECOMPRESS_NULLFRAME ? 0 : in->biSizeImage; BITMAPINFOHEADER o; BYTE *to;

    if (!start(t, in)) return ICERR_BADFORMAT;
    if (dw <= 0 || dh <= 0 || sw <= 0 || sh <= 0) return ICERR_BADPARAM;
    if (flags & (ICDECOMPRESS_HURRYUP | ICDECOMPRESS_PREROLL)) { p_decode(t->h, data, n, !(flags & ICDECOMPRESS_NOTKEYFRAME), NULL, 0, 0, NULL); return ICERR_OK; }
    if (!dx && !dy && dw == out->biWidth && dh == oh && !sx && !sy && sw == w && sh == h)
    {
        r = p_decode(t->h, data, n, !(flags & ICDECOMPRESS_NOTKEYFRAME), out, dw, dh, bits);
        return r < 0 ? ICERR_BADIMAGESIZE : ICERR_OK;
    }
    if (out->biCompression != BI_RGB && out->biCompression != BI_BITFIELDS && out->biCompression != mmioFOURCC('Y','U','Y','2') && out->biCompression != mmioFOURCC('U','Y','V','Y')) return ICERR_UNSUPPORTED;
    fw = MulDiv(w, dw, sw); fh = MulDiv(h, dh, sh);     /* the whole picture at that scale, then the part of it */
    by = out->biBitCount / 8; st = (fw * out->biBitCount + 31) / 32 * 4;
    if (t->tmpn < (DWORD)st * fh) { free(t->tmp); t->tmpn = (t->tmp = malloc((SIZE_T)st * fh)) ? (DWORD)st * fh : 0; }
    if (!t->tmp) return ICERR_MEMORY;
    {
        struct { BITMAPINFOHEADER h; DWORD mask[3]; } q;
        q.h = o = *out; if (out->biCompression == BI_BITFIELDS) memcpy(q.mask, out + 1, sizeof q.mask);
        q.h.biSize = sizeof q.h; q.h.biWidth = fw; q.h.biHeight = -fh;
        if ((r = p_decode(t->h, data, n, !(flags & ICDECOMPRESS_NOTKEYFRAME), &q.h, fw, fh, t->tmp)) <= 0) return r < 0 ? ICERR_BADIMAGESIZE : ICERR_OK;
    }
    sx = MulDiv(sx, dw, sw); sy = MulDiv(sy, dh, sh);
    fw = (o.biWidth * o.biBitCount + 31) / 32 * 4;      /* (the DIB's rows now) */
    for (y = 0; y < dh && sy + y < fh; y++)
    {
        if (dy + y < 0 || dy + y >= oh) continue;
        to = (BYTE *)bits + (SIZE_T)fw * (o.biHeight > 0 && (o.biCompression == BI_RGB || o.biCompression == BI_BITFIELDS) ? oh - 1 - dy - y : dy + y) + dx * by;
        memcpy(to, t->tmp + (SIZE_T)st * (sy + y) + sx * by, by * min(dw, o.biWidth - dx));
    }
    return ICERR_OK;
}

static LRESULT CALLBACK media_proc(DWORD_PTR id, HDRVR drv, UINT msg, LPARAM a, LPARAM b)
{
    struct inst *t = (struct inst *)id; unsigned i;

    switch (msg)
    {
    case DRV_LOAD: case DRV_FREE: case DRV_ENABLE: case DRV_DISABLE: case DRV_INSTALL: case DRV_REMOVE: return 1;
    case DRV_OPEN:
    {
        ICOPEN *o = (ICOPEN *)b;
        if (!o) return 0;
        if (o->dwFlags == ICMODE_COMPRESS || o->dwFlags == ICMODE_FASTCOMPRESS || o->dwFlags == ICMODE_DRAW) { o->dwError = ICERR_UNSUPPORTED; return 0; }
        if (!(t = calloc(1, sizeof *t))) { o->dwError = ICERR_MEMORY; return 0; }
        t->fcc = o->fccHandler; o->dwError = ICERR_OK;
        return (LRESULT)t;
    }
    case DRV_CLOSE: if (t) { shut(t); free(t->tmp); free(t); } return 1;
    case DRV_QUERYCONFIGURE: case DRV_CONFIGURE: return 0;
    case ICM_GETINFO:
    {
        ICINFO *f = (ICINFO *)a; DWORD fcc = 0;
        if (!f) return sizeof *f;
        if ((SIZE_T)b < sizeof *f) return 0;
        f->dwSize = sizeof *f; f->fccType = ICTYPE_VIDEO; f->fccHandler = t ? t->fcc : 0; f->dwFlags = VIDCF_TEMPORAL; f->dwVersion = 1; f->dwVersionICM = ICVERSION;
        lstrcpyW(f->szName, L"RXMEDIA"); lstrcpyW(f->szDescription, L"RetroExtender media decoder");
        for (i = 0; t && i < ARRAY_SIZE(g_codecs); i++)
        {
            memcpy(&fcc, g_codecs[i].fcc, 4);
            if (g_codecs[i].name && !_strnicmp((char *)&fcc, (char *)&t->fcc, 4)) { lstrcpyW(f->szDescription, g_codecs[i].name); lstrcatW(f->szDescription, L" (RetroExtender)"); }
        }
        return sizeof *f;
    }
    case ICM_ABOUT: case ICM_CONFIGURE: return ICERR_UNSUPPORTED;
    case ICM_GETSTATE: case ICM_SETSTATE: return 0;
    case ICM_DECOMPRESS_QUERY: return query((BITMAPINFOHEADER *)a, (BITMAPINFOHEADER *)b, FALSE);
    case ICM_DECOMPRESS_GET_FORMAT:
    {
        const BITMAPINFOHEADER *in = (BITMAPINFOHEADER *)a; BITMAPINFOHEADER *o = (BITMAPINFOHEADER *)b;
        if (!in) return ICERR_BADPARAM;
        if (!o) return sizeof *o;
        if (query(in, NULL, FALSE) != ICERR_OK) return ICERR_BADFORMAT;
        memset(o, 0, sizeof *o); o->biSize = sizeof *o; o->biWidth = in->biWidth; o->biHeight = abs(in->biHeight); o->biPlanes = 1; o->biBitCount = 24; o->biCompression = BI_RGB;
        o->biSizeImage = (o->biWidth * 3 + 3 & ~3) * o->biHeight;
        return ICERR_OK;
    }
    case ICM_DECOMPRESS_BEGIN:
        if (query((BITMAPINFOHEADER *)a, (BITMAPINFOHEADER *)b, FALSE) != ICERR_OK) return ICERR_BADFORMAT;
        shut(t);
        return start(t, (BITMAPINFOHEADER *)a) ? ICERR_OK : ICERR_BADFORMAT;
    case ICM_DECOMPRESS:
    {
        ICDECOMPRESS *d = (ICDECOMPRESS *)a;
        int w = d->lpbiInput->biWidth, h = abs(d->lpbiInput->biHeight);
        if (!d->lpbiOutput || !d->lpOutput) return decode(t, d->dwFlags | ICDECOMPRESS_HURRYUP, d->lpbiInput, d->lpInput, d->lpbiInput, NULL, 0, 0, w, h, 0, 0, w, h);
        return decode(t, d->dwFlags, d->lpbiInput, d->lpInput, d->lpbiOutput, d->lpOutput, 0, 0, d->lpbiOutput->biWidth, abs(d->lpbiOutput->biHeight), 0, 0, w, h);
    }
    case ICM_DECOMPRESS_END: case ICM_DECOMPRESSEX_END: shut(t); return ICERR_OK;
    case ICM_DECOMPRESSEX_QUERY: { ICDECOMPRESSEX *d = (ICDECOMPRESSEX *)a; return query(d->lpbiSrc, d->lpbiDst, TRUE); }
    case ICM_DECOMPRESSEX_BEGIN:
    {
        ICDECOMPRESSEX *d = (ICDECOMPRESSEX *)a;
        if (query(d->lpbiSrc, d->lpbiDst, TRUE) != ICERR_OK) return ICERR_BADFORMAT;
        shut(t);
        return start(t, d->lpbiSrc) ? ICERR_OK : ICERR_BADFORMAT;
    }
    case ICM_DECOMPRESSEX: { ICDECOMPRESSEX *d = (ICDECOMPRESSEX *)a; return decode(t, d->dwFlags, d->lpbiSrc, d->lpSrc, d->lpbiDst, d->lpDst, d->xDst, d->yDst, d->dxDst, d->dyDst, d->xSrc, d->ySrc, d->dxSrc, d->dySrc); }
    case ICM_DECOMPRESS_GET_PALETTE: case ICM_DECOMPRESS_SET_PALETTE: return ICERR_UNSUPPORTED;
    }
    if (msg < DRV_USER) return DefDriverProc(id, drv, msg, a, b);
    TRACE("message %#x is not for this codec\n", msg);
    return ICERR_UNSUPPORTED;
}
