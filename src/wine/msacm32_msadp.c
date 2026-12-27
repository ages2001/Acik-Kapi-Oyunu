/*
 * msacm32_msadp.c - Microsoft ADPCM inside MSACM32.DLL (Wine's MSADP32.ACM),
 *                   with the encoder Wine's driver has not
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * A block has for each channel the number of a pair of prediction
 * coefficients (seven are the format's own), a step size and two samples as
 * they are; every sample after them is 4 bits: how many steps it lies beside
 * what the two before it predict.  The encoder tries all seven pairs on each
 * block and takes the one that comes nearest.
 */
#define NDEBUG
#define ADPCM_DriverProc rxa_wine_msadp
#include "msadp32.acm/msadp32.c"
#undef ADPCM_DriverProc

typedef struct { DWORD magic; int ch, block, samples; } ENC;       /* a stream that encodes */
#define MAGIC 0x434E4552                                            /* 'RENC' */
static const short g_c1[7] = {256, 512, 0, 192, 240, 460, 392}, g_c2[7] = {0, -256, 0, 64, 0, -208, -232};
static const short g_step[16] = {230, 230, 230, 230, 307, 409, 512, 614, 768, 614, 512, 409, 307, 230, 230, 230};
static ENC *own(PACMDRVSTREAMINSTANCE i) { ENC *e = i ? (ENC *)i->dwDriver : NULL; return e && e->magic == MAGIC ? e : NULL; }

/* one channel's n samples with one pair of coefficients: the codes, and the error (squared) */
static double one(const short *s, int ch, int n, int c, int delta, BYTE *code)
{
    int s2 = s[0], s1 = s[ch], i; double sum = 0;
    for (i = 2; i < n; i++)
    {
        int p = (s1 * g_c1[c] + s2 * g_c2[c]) >> 8, e = s[i * ch] - p, q = e >= 0 ? (e + delta / 2) / delta : -((-e + delta / 2) / delta), v; double d;
        q = q > 7 ? 7 : q < -8 ? -8 : q;
        v = p + q * delta; v = v > 32767 ? 32767 : v < -32768 ? -32768 : v;
        code[i] = (BYTE)(q & 15); d = s[i * ch] - v; sum += d * d;
        s2 = s1; s1 = v; delta = delta * g_step[q & 15] >> 8; if (delta < 16) delta = 16;
    }
    return sum;
}
static void block(const ENC *e, const short *s, BYTE *o)
{
    BYTE code[2][4100], t[4100]; int c, k, best, i, d, n = e->samples, delta[2], pair[2]; double b, x;
    for (c = 0; c < e->ch; c++)
    {
        for (best = -1, b = 0, k = 0; k < 7; k++)
        {
            /* the first step: a quarter of how far the first samples are off */
            for (d = 0, i = 2; i < n && i < 7; i++) { int p = (s[(i - 1) * e->ch + c] * g_c1[k] + s[(i - 2) * e->ch + c] * g_c2[k]) >> 8, f = s[i * e->ch + c] - p; d += f < 0 ? -f : f; }
            d = max(d / 20, 16);
            x = one(s + c, e->ch, n, k, d, t);
            if (best < 0 || x < b) { best = k; b = x; delta[c] = d; pair[c] = k; memcpy(code[c], t, n); }
        }
    }
    for (c = 0; c < e->ch; c++) *o++ = (BYTE)pair[c];
    for (c = 0; c < e->ch; c++) { *o++ = (BYTE)delta[c]; *o++ = (BYTE)(delta[c] >> 8); }
    for (c = 0; c < e->ch; c++) { *o++ = (BYTE)s[e->ch + c]; *o++ = (BYTE)(s[e->ch + c] >> 8); }
    for (c = 0; c < e->ch; c++) { *o++ = (BYTE)s[c]; *o++ = (BYTE)(s[c] >> 8); }
    if (e->ch == 2) for (i = 2; i < n; i++) *o++ = (BYTE)(code[0][i] << 4 | code[1][i]);
    else for (i = 2; i + 1 < n; i += 2) *o++ = (BYTE)(code[0][i] << 4 | code[0][i + 1]);
}

LRESULT CALLBACK rxa_msadpcm_proc(DWORD_PTR id, HDRVR drv, UINT msg, LPARAM a, LPARAM b)
{
    PACMDRVSTREAMINSTANCE i = (PACMDRVSTREAMINSTANCE)a; ENC *e;

    if (msg == ACMDM_STREAM_OPEN && i->pwfxSrc->wFormatTag == WAVE_FORMAT_PCM && i->pwfxDst->wFormatTag == WAVE_FORMAT_ADPCM)
    {
        const WAVEFORMATEX *f = i->pwfxSrc, *t = i->pwfxDst; int n;
        if (f->nSamplesPerSec != t->nSamplesPerSec || f->nChannels != t->nChannels || f->wBitsPerSample != 16 || f->nChannels < 1 || f->nChannels > 2 || t->wBitsPerSample != 4) return ACMERR_NOTPOSSIBLE;
        n = (t->nBlockAlign - 7 * t->nChannels) * 2 / t->nChannels + 2;
        if (t->nBlockAlign <= 7 * t->nChannels || n > 4096) return ACMERR_NOTPOSSIBLE;
        if (i->fdwOpen & ACM_STREAMOPENF_QUERY) return MMSYSERR_NOERROR;
        if (!(e = HeapAlloc(GetProcessHeap(), 0, sizeof *e))) return MMSYSERR_NOMEM;
        e->magic = MAGIC; e->ch = f->nChannels; e->block = t->nBlockAlign; e->samples = n;
        i->dwDriver = (DWORD_PTR)e;
        return MMSYSERR_NOERROR;
    }
    if (msg == ACMDM_STREAM_CLOSE && (e = own(i))) { HeapFree(GetProcessHeap(), 0, e); i->dwDriver = 0; return MMSYSERR_NOERROR; }
    if (msg == ACMDM_STREAM_SIZE && (e = own(i)))
    {
        PACMDRVSTREAMSIZE s = (PACMDRVSTREAMSIZE)b; DWORD in = e->samples * e->ch * 2, n;
        if (s->fdwSize == ACM_STREAMSIZEF_SOURCE) { n = (s->cbSrcLength + in - 1) / in; if (!n) return ACMERR_NOTPOSSIBLE; s->cbDstLength = n * e->block; return MMSYSERR_NOERROR; }
        if (s->fdwSize == ACM_STREAMSIZEF_DESTINATION) { n = s->cbDstLength / e->block; if (!n) return ACMERR_NOTPOSSIBLE; s->cbSrcLength = n * in; return MMSYSERR_NOERROR; }
        return MMSYSERR_NOTSUPPORTED;
    }
    if (msg == ACMDM_STREAM_CONVERT && (e = own(i)))
    {
        PACMDRVSTREAMHEADER h = (PACMDRVSTREAMHEADER)b; DWORD in = e->samples * e->ch * 2, u = 0, g = 0; short last[8192];
        while (h->cbSrcLength - u >= in && h->cbDstLength - g >= (DWORD)e->block) { block(e, (const short *)(h->pbSrc + u), h->pbDst + g); u += in; g += e->block; }
        /* (the end of the sound: the block is filled up with silence, unless whole ones are wanted) */
        if (u < h->cbSrcLength && h->cbSrcLength - u < in && !(h->fdwConvert & ACM_STREAMCONVERTF_BLOCKALIGN) && h->cbDstLength - g >= (DWORD)e->block)
        { memset(last, 0, sizeof last); memcpy(last, h->pbSrc + u, h->cbSrcLength - u); block(e, last, h->pbDst + g); u = h->cbSrcLength; g += e->block; }
        h->cbSrcLengthUsed = u; h->cbDstLengthUsed = g;
        return MMSYSERR_NOERROR;
    }
    if (msg == ACMDM_STREAM_RESET && own(i)) return MMSYSERR_NOERROR;
    return rxa_wine_msadp(id, drv, msg, a, b);
}
