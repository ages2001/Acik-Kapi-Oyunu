/*
 * shimapi121.c - RetroExtender shim: MPEG audio layer 3 for the Audio
 *                Compression Manager (shimapi54.c)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Windows has an MP3 decoder in its ACM since Windows 98 and 2000; games play
 * their music through it (Multimedia Fusion's MP3FLT.SFT, others).  On
 * Windows NT 3.1, which has no ACM at all, REXSHIM's ACM knew PCM only: such
 * a game had its sounds and no music.
 *
 * The decoder is libmad 0.15.1b, Copyright (C) 2000-2004 Underbit
 * Technologies, Inc., GPL version 2 or later - fixed point only, so it is
 * quick enough without a fast floating point unit.  src/shim/mad holds its
 * files with Debian's two bounds check patches (length-check, md_size);
 * changed for REX: mad_f_mul() comes from here, the requantization table is
 * computed (src/shim/mad/README.TXT).
 */
#include <windows.h>
#include <string.h>
#include <math.h>

/* x * y >> 28 from the full product; the product itself, for sums; a sum shifted down */
#if defined(__WATCOMC__)
typedef __int64 rx_int64;
signed int rx_fmul(signed int x, signed int y);
#pragma aux rx_fmul = "imul edx" "shrd eax,edx,28" parm [eax] [edx] value [eax] modify exact [eax edx];
rx_int64 rx_mul64(signed int x, signed int y);
#pragma aux rx_mul64 = "imul edx" parm [eax] [edx] value [edx eax] modify exact [eax edx];
signed int rx_z28(rx_int64 v);
#pragma aux rx_z28 = "shrd eax,edx,28" parm [edx eax] value [eax] modify exact [eax];
signed int rx_z16(rx_int64 v);
#pragma aux rx_z16 = "shrd eax,edx,16" parm [edx eax] value [eax] modify exact [eax];
#pragma disable_message(202)
#else
typedef long long rx_int64;
static __inline signed int rx_fmul(signed int x, signed int y) { return (signed int)(((long long)x * y) >> 28); }
static __inline rx_int64 rx_mul64(signed int x, signed int y) { return (long long)x * y; }
static __inline signed int rx_z28(rx_int64 v) { return (signed int)(v >> 28); }
static __inline signed int rx_z16(rx_int64 v) { return (signed int)(v >> 16); }
#endif
#define mad_f_mul(x, y) rx_fmul((x), (y))
#define FPM_REX
#define SIZEOF_INT 4
#define SIZEOF_LONG 4
#define SIZEOF_LONG_LONG 8
#define HAVE_LIMITS_H 1
#define NDEBUG 1
#include "mad/bit.c"
#include "mad/fixed.c"
#include "mad/timer.c"
#include "mad/stream.c"
#include "mad/huffman.c"
#include "mad/frame.c"
#include "mad/layer12.c"
#include "mad/layer3.c"
#include "mad/synth.c"

/* rq_table[n] = n^(4/3) as mantissa (28 bits behind the point, 0.25 .. 0.5)
 * and exponent.  The quarter is how libmad's own table was rounded: all 8207
 * values are the same (compared with rq_table.dat when this was written). */
static void rx_rq_init(void)
{
    static long volatile done; int i;
    if (done) return;
    for (i = 1; i < 8207; i++) {
        double x = exp(log((double)i) * 4.0 / 3.0) * 1.0000000000001; int k = 0;
        while (x >= 0.5) { x *= 0.5; k++; }
        rq_table[i].mantissa = (mad_fixed_t)(x * 268435456.0 + 0.25); rq_table[i].exponent = k;
    }
    done = 1;
}

#define INBUF 8192
typedef struct {
    struct mad_stream st; struct mad_frame fr; struct mad_synth sy;
    unsigned char in[INBUF + MAD_BUFFER_GUARD]; int have, fresh; unsigned long skip;
} MP3;

static void start(MP3 *m) { mad_stream_init(&m->st); mad_frame_init(&m->fr); mad_synth_init(&m->sy); m->have = 0; m->fresh = 1; m->skip = 0; }
static void stop(MP3 *m) { mad_synth_finish(&m->sy); mad_frame_finish(&m->fr); mad_stream_finish(&m->st); }
void *rexsh_mp3_open(void)
{
    MP3 *m = (MP3 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *m);
    if (m) { rx_rq_init(); start(m); }
    return m;
}
void rexsh_mp3_reset(void *h) { if (h) { stop((MP3 *)h); start((MP3 *)h); } }
void rexsh_mp3_close(void *h) { if (h) { stop((MP3 *)h); HeapFree(GetProcessHeap(), 0, h); } }
/* compressed bytes for later; how many there was room for */
DWORD rexsh_mp3_feed(void *h, const BYTE *p, DWORD n)
{
    MP3 *m = (MP3 *)h; DWORD t = n, k;
    while (t) {
        if (m->fresh && m->have >= 10) {         /* an ID3v2 tag at the very start (pictures in it can look like frames) */
            m->fresh = 0;
            if (m->in[0] == 'I' && m->in[1] == 'D' && m->in[2] == '3') {
                m->skip = 10 + (((unsigned long)(m->in[6] & 127) << 21) | ((unsigned long)(m->in[7] & 127) << 14) | ((unsigned long)(m->in[8] & 127) << 7) | (m->in[9] & 127));
                if (m->skip >= (unsigned long)m->have) { m->skip -= m->have; m->have = 0; }
                else { memmove(m->in, m->in + m->skip, m->have - m->skip); m->have -= (int)m->skip; m->skip = 0; }
            }
        }
        if (m->skip) { k = t < m->skip ? t : m->skip; m->skip -= k; p += k; t -= k; continue; }
        k = (DWORD)(INBUF - m->have); if (m->fresh && k > (DWORD)(10 - m->have)) k = (DWORD)(10 - m->have);
        if (k > t) k = t;
        if (!k) break;
        memcpy(m->in + m->have, p, k); m->have += (int)k; p += k; t -= k;
    }
    return n - t;
}
/* the next frame as 16 bit samples (out: room for 1152 * 2); samples per
 * channel, 0: more bytes are needed.  A frame waits for the first eight bytes
 * of the next one, which say how much of its data the next one still needs -
 * unless "last" says that there is no next one. */
int rexsh_mp3_frame(void *h, short *out, DWORD *rate, int *ch, int last)
{
    MP3 *m = (MP3 *)h;
    for (;;) {
        int left, i, c, k;
        if (m->have < 4) return 0;
        memset(m->in + m->have, 0, MAD_BUFFER_GUARD);
        mad_stream_buffer(&m->st, m->in, (unsigned long)m->have + (last ? MAD_BUFFER_GUARD : 0));
        k = mad_frame_decode(&m->fr, &m->st);
        /* what comes after this frame moves to the front */
        left = m->st.next_frame ? (int)(m->in + m->have - m->st.next_frame) : m->have;
        if (left < 0) left = 0; else if (left > m->have) left = m->have;
        if (left < m->have) { memmove(m->in, m->in + m->have - left, left); m->have = left; }
        if (k) {
            if (m->st.error == MAD_ERROR_BUFLEN || m->st.error == MAD_ERROR_BUFPTR) {
                if (m->have < INBUF) return 0;
                m->have = 0; return 0;           /* a full buffer without a frame: nothing in it */
            }
            if (!MAD_RECOVERABLE(m->st.error)) { m->have = 0; return 0; }
            if (m->st.error == MAD_ERROR_LOSTSYNC) {   /* on to the next thing that looks like a header */
                for (i = 0; i + 1 < m->have && (m->in[i] != 0xFF || (m->in[i + 1] & 0xE0) != 0xE0); i++) {}
                if (i) { m->have -= i; memmove(m->in, m->in + i, m->have); }
            }
            continue;                            /* lost, or the first frames' reservoir: go on */
        }
        mad_synth_frame(&m->sy, &m->fr);
        *rate = m->sy.pcm.samplerate; *ch = m->sy.pcm.channels;
        for (i = 0; i < m->sy.pcm.length; i++) for (c = 0; c < m->sy.pcm.channels; c++) {
            mad_fixed_t v = m->sy.pcm.samples[c][i] + (1L << (MAD_F_FRACBITS - 16));
            if (v >= MAD_F_ONE) v = MAD_F_ONE - 1; else if (v < -MAD_F_ONE) v = -MAD_F_ONE;
            *out++ = (short)(v >> (MAD_F_FRACBITS + 1 - 16));
        }
        return m->sy.pcm.length;
    }
}
