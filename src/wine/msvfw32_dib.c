/*
 * msvfw32_dib.c - the codec "DIB " of MSVFW32.DLL: pictures that are not
 *                 packed at all, in another number of colours or size
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * AVIStreamGetFrameOpen and ICGetDisplayFormat ask for it when a film has
 * plain pictures and the program wants them in 16, 24 or 32 bits (Windows'
 * MSVFW32 has such a codec; Wine's has not).
 */
#include <stdarg.h>
#include <windef.h>
#include <winbase.h>
#include <wingdi.h>
#include <winuser.h>
#include <mmsystem.h>
#include <vfw.h>
#include <stdlib.h>
#include "../dx/rexdx.h"
#include "msvfw32_media.h"

static int image(RXIMG *m, const BITMAPINFOHEADER *h, const void *bits, DWORD *pal)
{
    const DWORD *q = (const DWORD *)((const BYTE *)h + h->biSize); int i, n;
    if (!h || h->biPlanes != 1 || h->biWidth <= 0 || !h->biHeight || (h->biCompression != BI_RGB && h->biCompression != BI_BITFIELDS)) return 0;
    switch (h->biBitCount)
    {
    case 32: m->fmt = RXF_X8R8G8B8; break;
    case 24: m->fmt = RXF_R8G8B8; break;
    case 16: m->fmt = h->biCompression == BI_BITFIELDS && ((const DWORD *)(h + 1))[1] == 0x7E0 ? RXF_R5G6B5 : RXF_X1R5G5B5; break;
    case 8:
        m->fmt = RXF_P8; n = h->biClrUsed && h->biClrUsed < 256 ? (int)h->biClrUsed : 256; memset(pal, 0, 1024);
        for (i = 0; i < n; i++) pal[i] = q[i] & 0xFFFFFF;
        break;
    default: return 0;
    }
    m->pal = pal; m->w = h->biWidth; m->h = abs(h->biHeight); m->pitch = (m->w * h->biBitCount + 31) / 32 * 4; m->bits = (BYTE *)bits;
    if (h->biHeight > 0) { m->bits += m->pitch * (m->h - 1); m->pitch = -m->pitch; }          /* bottom up */
    return 1;
}
static LRESULT ask(const BITMAPINFOHEADER *in, const BITMAPINFOHEADER *out, int scale)
{
    RXIMG a, b; DWORD p[256];
    if (!in || !image(&a, in, NULL, p)) return ICERR_BADFORMAT;
    if (!out) return ICERR_OK;
    if (!image(&b, out, NULL, p) || (b.fmt == RXF_P8 && a.fmt != RXF_P8)) return ICERR_BADFORMAT;
    return scale || (a.w == b.w && a.h == b.h) ? ICERR_OK : ICERR_BADFORMAT;
}
static LRESULT copy(const BITMAPINFOHEADER *in, const void *data, const BITMAPINFOHEADER *out, void *bits, RECT *d, RECT *s)
{
    RXIMG a, b; DWORD p[256], q[256]; int x, y;
    if (ask(in, out, 1) != ICERR_OK) return ICERR_BADFORMAT;
    image(&a, in, data, p); image(&b, out, bits, q);
    if (b.fmt == RXF_P8)                                /* the same colours: numbers are copied */
    {
        for (y = 0; y < d->bottom - d->top; y++) for (x = 0; x < d->right - d->left; x++)
            b.bits[(d->top + y) * b.pitch + d->left + x] = a.bits[(s->top + y * (s->bottom - s->top) / (d->bottom - d->top)) * a.pitch + s->left + x * (s->right - s->left) / (d->right - d->left)];
        return ICERR_OK;
    }
    return rx_copy(&b, d, &a, s, 0) ? ICERR_OK : ICERR_ERROR;
}
LRESULT CALLBACK rxv_dib_proc(DWORD_PTR id, HDRVR drv, UINT msg, LPARAM a, LPARAM b)
{
    RECT s, d;
    switch (msg)
    {
    case DRV_LOAD: case DRV_FREE: case DRV_ENABLE: case DRV_DISABLE: case DRV_CLOSE: return 1;
    case DRV_OPEN: { ICOPEN *o = (ICOPEN *)b; return o && o->dwFlags != ICMODE_COMPRESS && o->dwFlags != ICMODE_FASTCOMPRESS && o->dwFlags != ICMODE_DRAW; }
    case ICM_GETINFO:
    {
        ICINFO *f = (ICINFO *)a;
        if (!f) return sizeof *f;
        if ((SIZE_T)b < sizeof *f) return 0;
        f->dwSize = sizeof *f; f->fccType = ICTYPE_VIDEO; f->fccHandler = comptypeDIB; f->dwFlags = 0; f->dwVersion = 1; f->dwVersionICM = ICVERSION;
        lstrcpyW(f->szName, L"DIB"); lstrcpyW(f->szDescription, L"Full Frames (Uncompressed)");
        return sizeof *f;
    }
    case ICM_ABOUT: case ICM_CONFIGURE: return ICERR_UNSUPPORTED;
    case ICM_GETSTATE: case ICM_SETSTATE: return 0;
    case ICM_DECOMPRESS_QUERY: case ICM_DECOMPRESS_BEGIN: return ask((BITMAPINFOHEADER *)a, (BITMAPINFOHEADER *)b, 0);
    case ICM_DECOMPRESS_GET_FORMAT:
    {
        const BITMAPINFOHEADER *i = (BITMAPINFOHEADER *)a; DWORD n;
        if (!i || ask(i, NULL, 0) != ICERR_OK) return ICERR_BADFORMAT;
        n = i->biSize + (i->biBitCount == 8 ? 4 * (i->biClrUsed && i->biClrUsed < 256 ? i->biClrUsed : 256) : i->biCompression == BI_BITFIELDS && i->biSize == sizeof *i ? 12 : 0);
        if (!b) return n;
        memcpy((void *)b, i, n);
        return ICERR_OK;
    }
    case ICM_DECOMPRESS_GET_PALETTE:
    {
        const BITMAPINFOHEADER *i = (BITMAPINFOHEADER *)a; BITMAPINFOHEADER *o = (BITMAPINFOHEADER *)b; DWORD n;
        if (!i || !o || i->biBitCount != 8 || o->biBitCount != 8) return ICERR_BADFORMAT;
        n = i->biClrUsed && i->biClrUsed < 256 ? i->biClrUsed : 256; o->biClrUsed = n;
        memcpy((BYTE *)o + o->biSize, (const BYTE *)i + i->biSize, n * 4);
        return ICERR_OK;
    }
    case ICM_DECOMPRESS:
    {
        ICDECOMPRESS *x = (ICDECOMPRESS *)a;
        if (x->dwFlags & (ICDECOMPRESS_HURRYUP | ICDECOMPRESS_PREROLL) || !x->lpbiInput->biSizeImage) return ICERR_OK;
        SetRect(&s, 0, 0, x->lpbiInput->biWidth, abs(x->lpbiInput->biHeight)); SetRect(&d, 0, 0, x->lpbiOutput->biWidth, abs(x->lpbiOutput->biHeight));
        return copy(x->lpbiInput, x->lpInput, x->lpbiOutput, x->lpOutput, &d, &s);
    }
    case ICM_DECOMPRESS_END: case ICM_DECOMPRESSEX_END: return ICERR_OK;
    case ICM_DECOMPRESSEX_QUERY: case ICM_DECOMPRESSEX_BEGIN: { ICDECOMPRESSEX *x = (ICDECOMPRESSEX *)a; return ask(x->lpbiSrc, x->lpbiDst, 1); }
    case ICM_DECOMPRESSEX:
    {
        ICDECOMPRESSEX *x = (ICDECOMPRESSEX *)a;
        if (x->dwFlags & (ICDECOMPRESS_HURRYUP | ICDECOMPRESS_PREROLL)) return ICERR_OK;
        SetRect(&s, x->xSrc, x->ySrc, x->xSrc + x->dxSrc, x->ySrc + x->dySrc); SetRect(&d, x->xDst, x->yDst, x->xDst + x->dxDst, x->yDst + x->dyDst);
        return copy(x->lpbiSrc, x->lpSrc, x->lpbiDst, x->lpDst, &d, &s);
    }
    }
    return msg < DRV_USER ? DefDriverProc(id, drv, msg, a, b) : ICERR_UNSUPPORTED;
}
