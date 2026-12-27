/*
 * dsound.c - RetroExtender DirectX: DirectSound over waveOut
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * One mixer for the process: a thread mixes every playing buffer into short
 * blocks and keeps a few of them queued at waveOut.  Buffers are memory, 8 or
 * 16 bits, mono or stereo, any rate from 100 to 200000 Hz (linear
 * interpolation), with volume, pan, frequency, looping, duplicates, position
 * notifications.  A buffer with DSBCAPS_CTRLFX can have effects (dsfx.c): they
 * work on a copy of its sound, just before that is mixed.  The play cursor is what has been heard (the block that
 * waveOut finished last), the write cursor what has been mixed.
 *
 * 3D buffers and the listener: ds3d.c.  Not there, and said so: recording,
 * property sets.
 *
 * The waveOut devices are asked for 44.1 kHz stereo first and for less when
 * they refuse.  (The finished blocks are found by looking, not by a callback:
 * Windows NT 3.1 does not know CALLBACK_EVENT, and a callback function runs
 * in the driver's context there.)
 */
#include "dxsnd.h"

#ifndef DSBNOTIFICATIONS_MAX
#define DSBNOTIFICATIONS_MAX 100000
#endif

static CRITICAL_SECTION g_cs; static long g_cs_st;
static DSBUF *g_bufs; static int g_devs;
static HWAVEOUT g_wo; static HANDLE g_thr, g_stop; static WAVEFORMATEX g_of;
static WAVEHDR g_hdr[NBLK]; static short *g_mem; static int *g_acc; static int g_frames, g_head, g_tail, g_queued, g_nq;
static const IDirectSound8Vtbl g_dsvt; static const IDirectSoundBuffer8Vtbl g_bvt; static const IDirectSoundNotifyVtbl g_nvt;
static void enter(void) { rexl_cs_once(&g_cs_st, &g_cs); EnterCriticalSection(&g_cs); }
#define leave() LeaveCriticalSection(&g_cs)
static int is(REFIID a, const GUID *b) { return !memcmp(a, b, sizeof(GUID)); }

/* ---- the mixer ------------------------------------------------------------------- */
static int amp(LONG v) { return v <= DSBVOLUME_MIN ? 0 : v >= 0 ? 4096 : rx_f2i(4096.0 * exp(v * 0.00115129254649702)); }   /* 1/100 dB */
static void levels(DSBUF *b)
{
    b->lv = amp(b->vol - (b->pan > 0 ? b->pan : 0)); b->rv = amp(b->vol + (b->pan < 0 ? b->pan : 0));
    if (b->flags & DSBCAPS_CTRL3D) { rx_3d_place(b); b->lv = rx_f2i(b->lv * b->gl); b->rv = rx_f2i(b->rv * b->gr); }
}
void rx_snd_in(void) { enter(); }
void rx_snd_out(void) { leave(); }
DSBUF *rx_snd_first(void) { return g_bufs; }
void rx_snd_levels(DSBUF *b) { levels(b); }
#ifdef __WATCOMC__
#pragma disable_message(201)                    /* "unreachable code": the other channel count's branch below */
#endif
#define S8(p, i)  (((int)((const BYTE *)(p))[i] - 128) << 8)
#define S16(p, i) ((int)((const short *)(p))[i])
/* n frames from b->pos on, all inside the buffer */
#define KERNEL(name, S, ch) \
static void name(const void *p, DWORD pos, DWORD frac, DWORD step, DWORD last, DWORD wrap, int lv, int rv, int *o, int n) \
{ \
    if (step == 0x10000 && !frac) for (; n > 0; n--, pos++, o += 2) { \
        int l = S(p, pos * ch), r = ch == 2 ? S(p, pos * ch + 1) : l; \
        o[0] += l * lv >> 12; o[1] += r * rv >> 12; \
    } else for (; n > 0; n--, o += 2) { \
        DWORD q = pos < last ? pos + 1 : wrap; int f = (int)(frac >> 1), l = S(p, pos * ch), r; \
        if (ch == 2) { r = S(p, pos * ch + 1); r += (S(p, q * ch + 1) - r) * f >> 15; } \
        l += (S(p, q * ch) - l) * f >> 15; if (ch != 2) r = l; \
        o[0] += l * lv >> 12; o[1] += r * rv >> 12; \
        frac += step; pos += frac >> 16; frac &= 0xFFFF; \
    } \
}
KERNEL(mix8m, S8, 1) KERNEL(mix8s, S8, 2) KERNEL(mix16m, S16, 1) KERNEL(mix16s, S16, 2)

typedef struct DSFXE { GUID cls; void *mo, *ip; } DSFXE;
HRESULT rx_fx_ask(void *mo, const GUID *id, void **o); void rx_fx_close(void *mo, void *ip); void rx_fx_run(void *ip, BYTE *d, DWORD n);                /* dsfx.c */
HRESULT rx_fx_open(const GUID *cls, WAVEFORMATEX *w, void **mo, void **ip);
/* the next frames (need of them from the present place on) go through the effects */
static void feed(DSBUF *b, DWORD fr, long need)
{
    DWORD a = b->wf.nBlockAlign, at, k; int i;
    if (!b->loop && need > (long)(fr - b->pos)) need = (long)(fr - b->pos);
    while (b->fxahead < need) {
        at = (b->pos + (DWORD)b->fxahead) % fr; k = RX_MIN((DWORD)(need - b->fxahead), fr - at);
        memcpy(b->fxd + at * a, b->mem->d + at * a, k * a);
        for (i = 0; i < b->nfx; i++) rx_fx_run(b->fx[i].ip, b->fxd + at * a, k * a);
        b->fxahead += (long)k;
    }
}
static void mix(DSBUF *b, int *acc, int n, int mute)
{
    DWORD fr = b->size / b->wf.nBlockAlign, step = (DWORD)(((double)b->freq * b->pitch / g_of.nSamplesPerSec) * 65536.0 + 0.5);
    if (!step) step = 1;
    while (n > 0 && b->play) {
        double left = ((double)(fr - b->pos) * 65536.0 - b->frac) / step;          /* output frames to the buffer's end */
        int k = left >= n ? n : (int)left;
        if ((double)k * step + b->frac < (double)(fr - b->pos) * 65536.0 && k < n) k++;
        if (k < 1) k = 1;
        if (b->nfx) feed(b, fr, (long)(((double)b->frac + (double)k * step) / 65536.0) + 2);
        if (!mute && (b->lv || b->rv))
            (b->wf.wBitsPerSample == 8 ? b->wf.nChannels == 2 ? mix8s : mix8m : b->wf.nChannels == 2 ? mix16s : mix16m)
                (b->nfx ? b->fxd : b->mem->d, b->pos, b->frac, step, fr - 1, b->loop ? 0 : fr - 1, b->lv, b->rv, acc, k);
        {   double e = (double)b->pos * 65536.0 + b->frac + (double)k * step; DWORD was = b->pos; b->pos = (DWORD)(e / 65536.0); b->frac = (DWORD)(e - b->pos * 65536.0); b->fxahead -= (long)(b->pos - was); if (b->fxahead < 0) b->fxahead = 0; }
        acc += 2 * k; n -= k;
        if (b->pos >= fr) { if (b->loop) b->pos %= fr; else { b->play = 0; b->pos = 0; b->frac = 0; b->fxahead = 0; b->endq = g_queued + 1; } }
    }
}
static DWORD g_fpid;                             /* whose window is in front */
/* the block that comes after the queued ones */
static void block(int at)
{
    DSBUF *b; int i, n = g_frames; short *o = (short *)g_hdr[at].lpData; DWORD fpid = g_fpid;
    memset(g_acc, 0, (size_t)n * 8);
    for (b = g_bufs; b; b = b->next) {
        /* a program in the background is silent, unless its buffers say otherwise */
        int mute = b->dev && b->dev->wnd && fpid && fpid != GetCurrentProcessId() && !(b->flags & (DSBCAPS_GLOBALFOCUS | DSBCAPS_STICKYFOCUS));
        if (b->flags & DSBCAPS_PRIMARYBUFFER) mute |= !(b->dev && b->dev->level == DSSCL_WRITEPRIMARY);     /* the mixer's own sound has no buffer */
        if (b->play) mix(b, g_acc, n, mute);
        b->at[at] = b->pos;
    }
    for (i = 0; i < 2 * n; i++) { int v = g_acc[i]; if (v > 32767) g_acc[i] = 32767; else if (v < -32768) g_acc[i] = -32768; }
    if (g_of.nChannels == 2) for (i = 0; i < 2 * n; i++) o[i] = (short)g_acc[i];
    else for (i = 0; i < n; i++) o[i] = (short)((g_acc[2 * i] + g_acc[2 * i + 1]) >> 1);
    if (g_of.wBitsPerSample == 8) { BYTE *c = (BYTE *)o; for (i = 0; i < n * g_of.nChannels; i++) c[i] = (BYTE)((o[i] >> 8) + 128); }
}
static void notify(DSBUF *b, DWORD from, DWORD to, int end)
{
    int i; DWORD a = b->wf.nBlockAlign;
    for (i = 0; i < b->nntf; i++) {
        DWORD o = b->ntf[i].dwOffset;
        if (o == DSBPN_OFFSETSTOP ? end : from != to && (o /= a, from < to ? o >= from && o < to : o >= from || o < to)) SetEvent(b->ntf[i].hEventNotify);
    }
}
/* the oldest block has been heard */
static void heard(int at)
{
    DSBUF *b;
    for (b = g_bufs; b; b = b->next) {
        DWORD to = b->at[at];
        if (!b->play && !b->endq && b->heard == to) continue;
        if (b->endq && !--b->endq) { if (b->nntf) notify(b, b->heard, b->size / b->wf.nBlockAlign, 1); b->heard = 0; continue; }
        if (b->nntf) notify(b, b->heard, to, 0);
        b->heard = to;
    }
}
/* The lock is never held across a call that may wait: the Miles library (GTA 2)
 * stops the program's main thread - which may be inside HeapAlloc - and then
 * asks for the play position.  With the lock held around waveOutWrite, whose
 * driver wanted memory from that heap, all three waited for each other
 * (measured on NT 3.1). */
static DWORD WINAPI mixer(LPVOID p)
{
    DWORD seen = 0;
    (void)p;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
    while (WaitForSingleObject(g_stop, 5) == WAIT_TIMEOUT) {
        static int ran; int gap = 0;
        if (GetTickCount() - seen > 100) { HWND fg = GetForegroundWindow(); DWORD id = 0; if (fg) GetWindowThreadProcessId(fg, &id); g_fpid = id; seen = GetTickCount(); }
        enter();
        while (g_queued && (g_hdr[g_tail].dwFlags & WHDR_DONE)) { heard(g_tail); g_tail = (g_tail + 1) % NBLK; g_queued--; }
        if (!g_queued && g_head != g_tail) g_head = g_tail;
        if (!g_queued && ran++ && g_nq < NBLK - 1) { g_nq++; gap = 1; }      /* everything heard before this thread came: a gap; one block more from now on */
        leave();
        for (;;) {
            WAVEHDR *h = NULL;
            enter(); if (g_queued < g_nq) { block(g_head); h = &g_hdr[g_head]; } leave();
            if (!h || waveOutWrite(g_wo, h, sizeof(WAVEHDR)) != MMSYSERR_NOERROR) break;
            enter(); g_head = (g_head + 1) % NBLK; g_queued++; leave();
        }
        if (gap) rx_log("sound: gap, %d blocks of %d frames from now on", g_nq, g_frames);
    }
    return 0;
}
static HRESULT out_open(UINT id)
{
    static const struct { DWORD r; WORD c, b; } F[] = { { 44100, 2, 16 }, { 22050, 2, 16 }, { 22050, 1, 16 }, { 11025, 1, 16 }, { 22050, 2, 8 }, { 22050, 1, 8 }, { 11025, 1, 8 } };
    int i; MMRESULT r = MMSYSERR_NODRIVER; DWORD tid;
    if (!waveOutGetNumDevs()) return DSERR_NODRIVER;
    for (i = 0; i < (int)(sizeof F / sizeof F[0]); i++) {
        g_of.wFormatTag = WAVE_FORMAT_PCM; g_of.nChannels = F[i].c; g_of.nSamplesPerSec = F[i].r; g_of.wBitsPerSample = F[i].b; g_of.cbSize = 0;
        g_of.nBlockAlign = (WORD)(F[i].c * F[i].b / 8); g_of.nAvgBytesPerSec = F[i].r * g_of.nBlockAlign;
        r = waveOutOpen(&g_wo, id, &g_of, 0, 0, CALLBACK_NULL);
        if (r != WAVERR_BADFORMAT && r != MMSYSERR_NOTSUPPORTED && r != MMSYSERR_INVALPARAM) break;
    }
    rx_log("sound: waveOut %d, %lu Hz %d bits %d channels: %u", (int)id, g_of.nSamplesPerSec, (int)g_of.wBitsPerSample, (int)g_of.nChannels, r);
    if (r != MMSYSERR_NOERROR) { g_wo = NULL; return r == MMSYSERR_ALLOCATED ? DSERR_ALLOCATED : r == MMSYSERR_NOMEM ? DSERR_OUTOFMEMORY : DSERR_NODRIVER; }
    g_frames = (int)(g_of.nSamplesPerSec / 11025) * 256;                     /* 23 ms */
    g_nq = 4; g_head = g_tail = g_queued = 0;
    g_acc = (int *)rx_alloc((DWORD)g_frames * 8); g_mem = (short *)rx_alloc((DWORD)g_frames * 4 * NBLK);
    g_stop = CreateEventA(NULL, TRUE, FALSE, NULL);
    for (i = 0; g_mem && i < NBLK; i++) {
        memset(&g_hdr[i], 0, sizeof(WAVEHDR));
        g_hdr[i].lpData = (LPSTR)(g_mem + 2 * g_frames * i); g_hdr[i].dwBufferLength = (DWORD)g_frames * g_of.nBlockAlign;
        if (waveOutPrepareHeader(g_wo, &g_hdr[i], sizeof(WAVEHDR)) != MMSYSERR_NOERROR) break;
    }
    if (!g_acc || i < NBLK || !g_stop || (g_thr = CreateThread(NULL, 0, mixer, NULL, 0, &tid)) == NULL) {
        waveOutClose(g_wo); g_wo = NULL; rx_free(g_acc); rx_free(g_mem); g_acc = NULL; g_mem = NULL;
        if (g_stop) CloseHandle(g_stop);
        return DSERR_OUTOFMEMORY;
    }
    return DS_OK;
}
static void out_close(void)
{
    int i;
    SetEvent(g_stop); WaitForSingleObject(g_thr, 5000); CloseHandle(g_thr); CloseHandle(g_stop); g_thr = g_stop = NULL;
    waveOutReset(g_wo);
    for (i = 0; i < NBLK; i++) waveOutUnprepareHeader(g_wo, &g_hdr[i], sizeof(WAVEHDR));
    waveOutClose(g_wo); g_wo = NULL; rx_free(g_acc); rx_free(g_mem); g_acc = NULL; g_mem = NULL;
}

/* ---- buffers --------------------------------------------------------------------- */
#define B(T) DSBUF *b = (DSBUF *)(T)
#define N(T) DSBUF *b = (DSBUF *)((char *)(T) - offsetof(DSBUF, nvt))
static int fmt_ok(const WAVEFORMATEX *f)
{
    static const GUID pcm = { 1, 0, 0x10, { 0x80, 0, 0, 0xAA, 0, 0x38, 0x9B, 0x71 } };
    if (f->wFormatTag == WAVE_FORMAT_EXTENSIBLE) { if (f->cbSize < 22 || memcmp((const BYTE *)f + 24, &pcm, 16)) return 0; }
    else if (f->wFormatTag != WAVE_FORMAT_PCM) return 0;
    return (f->nChannels == 1 || f->nChannels == 2) && (f->wBitsPerSample == 8 || f->wBitsPerSample == 16) && f->nBlockAlign == f->nChannels * f->wBitsPerSample / 8 && f->nSamplesPerSec >= 100 && f->nSamplesPerSec <= 200000;
}
static DSBUF *buf_new(DSDEV *d, DWORD flags, DWORD size, const WAVEFORMATEX *f, DSMEM *share)
{
    DSBUF *b = (DSBUF *)rx_alloc(sizeof *b);
    if (!b) return NULL;
    b->mem = share ? share : (DSMEM *)rx_alloc(size + sizeof(DSMEM));
    if (!b->mem) { rx_free(b); return NULL; }
    rexl_add(&b->mem->ref, 1);
    b->vt = &g_bvt; b->nvt = &g_nvt; b->rc[0] = b->alive = 1; b->dev = d; b->flags = flags; b->size = size; rx_3d_init(b);
    memcpy(&b->wf, f, 16); b->wf.wFormatTag = WAVE_FORMAT_PCM; b->wf.cbSize = 0; b->wf.nAvgBytesPerSec = f->nSamplesPerSec * f->nBlockAlign;
    b->freq = f->nSamplesPerSec; levels(b);
    if (!share && b->wf.wBitsPerSample == 8) memset(b->mem->d, 0x80, size);
    enter(); b->next = g_bufs; g_bufs = b; leave();
    return b;
}
static void fx_drop(DSFXE *e, int n, BYTE *d) { int i; for (i = 0; i < n; i++) rx_fx_close(e[i].mo, e[i].ip); rx_free(e); rx_free(d); }
static void buf_free(DSBUF *b)
{
    DSBUF **p;
    enter();
    for (p = &g_bufs; *p; p = &(*p)->next) if (*p == b) { *p = b->next; break; }
    if (b->dev && b->dev->prim == b) b->dev->prim = NULL;
    leave();
    if (b->nfx) fx_drop(b->fx, b->nfx, b->fxd);
    if (!rexl_add(&b->mem->ref, -1)) rx_free(b->mem);
    rx_free(b->ntf); rx_free(b);
}
ULONG rx_buf_hold(DSBUF *b, int k) { LONG r = rexl_add(&b->rc[k], 1); if (r == 1) rexl_add(&b->alive, 1); return (ULONG)r; }
ULONG rx_buf_let(DSBUF *b, int k) { LONG r = rexl_add(&b->rc[k], -1); if (!r && !rexl_add(&b->alive, -1)) buf_free(b); return (ULONG)(r < 0 ? 0 : r); }
static ULONG STDMETHODCALLTYPE b_AddRef(IDirectSoundBuffer8 *T) { B(T); return rx_buf_hold(b, 0); }
static ULONG STDMETHODCALLTYPE b_Release(IDirectSoundBuffer8 *T) { B(T); return rx_buf_let(b, 0); }
static DSAPI b_QI(IDirectSoundBuffer8 *T, REFIID r, void **o)
{
    static const GUID kps = { 0x31efac30, 0x515c, 0x11d0, { 0xa9, 0xaa, 0, 0xaa, 0, 0x61, 0xbe, 0x93 } };      /* IID_IKsPropertySet */
    B(T); int k;
    if (!o) return E_POINTER;
    *o = NULL;
    if (is(r, &IID_IUnknown) || is(r, &IID_IDirectSoundBuffer) || (is(r, &IID_IDirectSoundBuffer8) && !(b->flags & DSBCAPS_PRIMARYBUFFER))) { *o = T; k = 0; }
    else if (is(r, &IID_IDirectSoundNotify) && (b->flags & DSBCAPS_CTRLPOSITIONNOTIFY)) { *o = &b->nvt; k = 1; }
    else if (is(r, &IID_IDirectSound3DBuffer) && (b->flags & DSBCAPS_CTRL3D) && !(b->flags & DSBCAPS_PRIMARYBUFFER)) { *o = &b->v3; k = 2; }
    else if (is(r, &IID_IDirectSound3DListener) && (b->flags & DSBCAPS_CTRL3D) && (b->flags & DSBCAPS_PRIMARYBUFFER)) { *o = &b->vl; k = 3; }
    else if (is(r, &kps)) { *o = &b->vk; k = 4; }
    else { rx_once("DirectSound: an interface of a sound buffer"); return E_NOINTERFACE; }
    rx_buf_hold(b, k);
    return S_OK;
}
DSAPI rx_buf_QI(DSBUF *b, REFIID r, void **o) { return b_QI((IDirectSoundBuffer8 *)b, r, o); }
static DSAPI b_GetCaps(IDirectSoundBuffer8 *T, LPDSBCAPS c)
{
    B(T);
    if (!c || c->dwSize < sizeof *c) return DSERR_INVALIDPARAM;
    c->dwFlags = b->flags | DSBCAPS_LOCSOFTWARE; c->dwBufferBytes = b->size; c->dwUnlockTransferRate = 0; c->dwPlayCpuOverhead = 0;
    return DS_OK;
}
static DSAPI b_GetCurrentPosition(IDirectSoundBuffer8 *T, LPDWORD p, LPDWORD w)
{
    B(T); DWORD a = b->wf.nBlockAlign;
    enter();
    if (p) *p = b->heard * a;
    if (w) *w = b->play ? b->pos % (b->size / a) * a : b->heard * a;
    leave();
    return DS_OK;
}
static DSAPI b_GetFormat(IDirectSoundBuffer8 *T, LPWAVEFORMATEX f, DWORD n, LPDWORD w)
{
    B(T);
    if (!f && !w) return DSERR_INVALIDPARAM;
    if (f) { if (n > sizeof b->wf) n = sizeof b->wf; memcpy(f, &b->wf, n); } else n = sizeof b->wf;
    if (w) *w = n;
    return DS_OK;
}
static DSAPI b_GetVolume(IDirectSoundBuffer8 *T, LPLONG v) { B(T); if (!v) return DSERR_INVALIDPARAM; if (!(b->flags & DSBCAPS_CTRLVOLUME)) return DSERR_CONTROLUNAVAIL; *v = b->vol; return DS_OK; }
static DSAPI b_GetPan(IDirectSoundBuffer8 *T, LPLONG v) { B(T); if (!v) return DSERR_INVALIDPARAM; if (!(b->flags & DSBCAPS_CTRLPAN)) return DSERR_CONTROLUNAVAIL; *v = b->pan; return DS_OK; }
static DSAPI b_GetFrequency(IDirectSoundBuffer8 *T, LPDWORD v) { B(T); if (!v) return DSERR_INVALIDPARAM; if (!(b->flags & DSBCAPS_CTRLFREQUENCY)) return DSERR_CONTROLUNAVAIL; *v = b->freq; return DS_OK; }
static DSAPI b_GetStatus(IDirectSoundBuffer8 *T, LPDWORD s)
{
    B(T);
    if (!s) return DSERR_INVALIDPARAM;
    enter(); *s = b->play ? DSBSTATUS_PLAYING | (b->loop ? DSBSTATUS_LOOPING : 0) : b->endq ? DSBSTATUS_PLAYING : 0; leave();
    return DS_OK;
}
static DSAPI b_Initialize(IDirectSoundBuffer8 *T, LPDIRECTSOUND d, LPCDSBUFFERDESC e) { (void)T; (void)d; (void)e; return DSERR_ALREADYINITIALIZED; }
static DSAPI b_Lock(IDirectSoundBuffer8 *T, DWORD at, DWORD n, LPVOID *p1, LPDWORD n1, LPVOID *p2, LPDWORD n2, DWORD fl)
{
    B(T); DWORD k;
    if (!p1 || !n1) return DSERR_INVALIDPARAM;
    if ((b->flags & DSBCAPS_PRIMARYBUFFER) && b->dev && !(b->dev->level == DSSCL_WRITEPRIMARY)) return DSERR_PRIOLEVELNEEDED;
    if (fl & DSBLOCK_FROMWRITECURSOR) b_GetCurrentPosition(T, NULL, &at);
    if (fl & DSBLOCK_ENTIREBUFFER) n = b->size;
    if (at >= b->size || n > b->size || !n) return DSERR_INVALIDPARAM;
    k = RX_MIN(n, b->size - at);
    *p1 = b->mem->d + at; *n1 = k;
    if (p2) *p2 = k < n ? b->mem->d : NULL;
    if (n2) *n2 = k < n && p2 ? n - k : 0;
    b->locked++;
    return DS_OK;
}
static DSAPI b_Unlock(IDirectSoundBuffer8 *T, LPVOID p1, DWORD n1, LPVOID p2, DWORD n2) { B(T); (void)p1; (void)n1; (void)p2; (void)n2; if (b->locked) b->locked--; return DS_OK; }
static void set_pos(DSBUF *b, DWORD frame) { int i; b->pos = b->heard = frame; b->frac = 0; b->fxahead = 0; b->endq = 0; for (i = 0; i < NBLK; i++) b->at[i] = frame; }
static DSAPI b_Play(IDirectSoundBuffer8 *T, DWORD r1, DWORD pr, DWORD fl)
{
    B(T); (void)r1; (void)pr;
    enter();
    if (!b->play) { if (b->endq) set_pos(b, 0); b->play = 1; }
    b->loop = (fl & DSBPLAY_LOOPING) != 0 || (b->flags & DSBCAPS_PRIMARYBUFFER);
    leave();
    return DS_OK;
}
static DSAPI b_Stop(IDirectSoundBuffer8 *T)
{
    B(T);
    enter();
    if (b->play || b->endq) { DWORD p = b->play ? b->pos : 0; b->play = 0; set_pos(b, p); if (b->nntf) notify(b, 0, 0, 1); }
    leave();
    return DS_OK;
}
static DSAPI b_SetCurrentPosition(IDirectSoundBuffer8 *T, DWORD at)
{
    B(T);
    if ((b->flags & DSBCAPS_PRIMARYBUFFER)) return DSERR_INVALIDCALL;
    if (at >= b->size) return DSERR_INVALIDPARAM;
    enter(); set_pos(b, at / b->wf.nBlockAlign); leave();
    return DS_OK;
}
static DSAPI b_SetFormat(IDirectSoundBuffer8 *T, LPCWAVEFORMATEX f)
{
    B(T);
    if (!(b->flags & DSBCAPS_PRIMARYBUFFER)) return DSERR_INVALIDCALL;
    if (!f) return DSERR_INVALIDPARAM;
    if (b->dev && b->dev->level < DSSCL_PRIORITY) return DSERR_PRIOLEVELNEEDED;
    if (!fmt_ok(f)) return DSERR_BADFORMAT;
    enter(); memcpy(&b->wf, f, 16); b->wf.wFormatTag = WAVE_FORMAT_PCM; b->freq = f->nSamplesPerSec; set_pos(b, 0); leave();
    return DS_OK;
}
static DSAPI b_SetVolume(IDirectSoundBuffer8 *T, LONG v)
{
    B(T);
    if (!(b->flags & DSBCAPS_CTRLVOLUME)) return DSERR_CONTROLUNAVAIL;
    if (v > DSBVOLUME_MAX || v < DSBVOLUME_MIN) return DSERR_INVALIDPARAM;
    enter(); b->vol = v; levels(b); leave();
    return DS_OK;
}
static DSAPI b_SetPan(IDirectSoundBuffer8 *T, LONG v)
{
    B(T);
    if (!(b->flags & DSBCAPS_CTRLPAN)) return DSERR_CONTROLUNAVAIL;
    if (v > DSBPAN_RIGHT || v < DSBPAN_LEFT) return DSERR_INVALIDPARAM;
    enter(); b->pan = v; levels(b); leave();
    return DS_OK;
}
static DSAPI b_SetFrequency(IDirectSoundBuffer8 *T, DWORD v)
{
    B(T);
    if (!(b->flags & DSBCAPS_CTRLFREQUENCY)) return DSERR_CONTROLUNAVAIL;
    if (v == DSBFREQUENCY_ORIGINAL) v = b->wf.nSamplesPerSec;
    if (v < 100 || v > 200000) return DSERR_INVALIDPARAM;
    enter(); b->freq = v; leave();
    return DS_OK;
}
static DSAPI b_Restore(IDirectSoundBuffer8 *T) { (void)T; return DS_OK; }
/* the effects in their order (what is answered when: Wine's tests on Windows) */
static DSAPI b_SetFX(IDirectSoundBuffer8 *T, DWORD n, LPDSEFFECTDESC e, LPDWORD r)
{
    B(T); DSFXE *f = NULL, *of; BYTE *d = NULL, *od; DWORD i, k; HRESULT h = DS_OK; int on;
    if (n ? !e : e || r) return DSERR_INVALIDPARAM;
    if (!(b->flags & DSBCAPS_CTRLFX)) return DSERR_CONTROLUNAVAIL;
    if (b->play || b->locked) return DSERR_INVALIDCALL;
    for (i = 0; i < n; i++) if (e[i].dwSize != sizeof *e) return DSERR_INVALIDPARAM;
    if (r) for (i = 0; i < n; i++) r[i] = DSFXR_UNKNOWN;
    if (n && ((f = (DSFXE *)rx_alloc(n * sizeof *f)) == NULL || (d = (BYTE *)rx_alloc(b->size)) == NULL)) { rx_free(f); return DSERR_OUTOFMEMORY; }
    for (i = 0; i < n; i++) {
        f[i].cls = e[i].guidDSFXClass;
        h = (e[i].dwFlags & (DSFX_LOCHARDWARE | DSFX_LOCSOFTWARE)) == DSFX_LOCHARDWARE ? DSERR_FXUNAVAILABLE : rx_fx_open(&f[i].cls, &b->wf, &f[i].mo, &f[i].ip);
        if (h != DS_OK) break;
        if (r) r[i] = DSFXR_PRESENT;
    }
    if (h != DS_OK) { rx_log("sound: effect %08lX: %08lX", e[i].guidDSFXClass.Data1, h); fx_drop(f, (int)i, d); f = NULL; d = NULL; n = 0; }
    else if (r) for (k = 0; k < n; k++) r[k] = DSFXR_LOCSOFTWARE;
    enter(); of = b->fx; od = b->fxd; on = b->nfx; b->fx = f; b->fxd = d; b->nfx = (int)n; b->fxahead = 0; leave();
    if (on) fx_drop(of, on, od);
    return h;
}
static DSAPI b_AcquireResources(IDirectSoundBuffer8 *T, DWORD f, DWORD n, LPDWORD r) { B(T); DWORD i; (void)f; if (n && (!r || n != (DWORD)b->nfx)) return DSERR_INVALIDPARAM; for (i = 0; i < n; i++) r[i] = DSFXR_LOCSOFTWARE; return DS_OK; }
static DSAPI b_GetObjectInPath(IDirectSoundBuffer8 *T, REFGUID a, DWORD i, REFGUID r, LPVOID *o)
{
    static const GUID all = { 0xAA114DE5, 0xC262, 0x4169, { 0xA1, 0xC8, 0x23, 0xD6, 0x98, 0xCC, 0x73, 0xB5 } };
    B(T); int k;
    if (!o) return DSERR_INVALIDPARAM;
    for (k = 0; k < b->nfx; k++) if ((is(a, &all) || is(a, &b->fx[k].cls)) && !i--) return rx_fx_ask(b->fx[k].mo, r, o);
    return DSERR_OBJECTNOTFOUND;
}
static const IDirectSoundBuffer8Vtbl g_bvt = { b_QI, b_AddRef, b_Release, b_GetCaps, b_GetCurrentPosition, b_GetFormat, b_GetVolume, b_GetPan, b_GetFrequency, b_GetStatus, b_Initialize, b_Lock, b_Play,
    b_SetCurrentPosition, b_SetFormat, b_SetVolume, b_SetPan, b_SetFrequency, b_Stop, b_Unlock, b_Restore, b_SetFX, b_AcquireResources, b_GetObjectInPath };

static DSAPI n_QI(IDirectSoundNotify *T, REFIID r, void **o) { N(T); return b_QI((IDirectSoundBuffer8 *)b, r, o); }
static ULONG STDMETHODCALLTYPE n_AddRef(IDirectSoundNotify *T) { N(T); return rx_buf_hold(b, 1); }
static ULONG STDMETHODCALLTYPE n_Release(IDirectSoundNotify *T) { N(T); return rx_buf_let(b, 1); }
static DSAPI n_Set(IDirectSoundNotify *T, DWORD n, LPCDSBPOSITIONNOTIFY p)
{
    N(T); DSBPOSITIONNOTIFY *c = NULL; DWORD i;
    if (n && !p) return DSERR_INVALIDPARAM;
    if (n > DSBNOTIFICATIONS_MAX) return DSERR_INVALIDPARAM;
    if (b->play) return DSERR_INVALIDCALL;
    for (i = 0; i < n; i++) if (p[i].dwOffset != DSBPN_OFFSETSTOP && p[i].dwOffset >= b->size) return DSERR_INVALIDPARAM;
    if (n && (c = (DSBPOSITIONNOTIFY *)rx_alloc(n * sizeof *c)) == NULL) return DSERR_OUTOFMEMORY;
    if (n) memcpy(c, p, n * sizeof *c);
    enter(); rx_free(b->ntf); b->ntf = c; b->nntf = (int)n; leave();
    return DS_OK;
}
static const IDirectSoundNotifyVtbl g_nvt = { n_QI, n_AddRef, n_Release, n_Set };

/* ---- the device ------------------------------------------------------------------ */
#define D(T) DSDEV *d = (DSDEV *)(T)
/* the waveOut devices by GUID: this one, its last byte the number + 1 (0: the default) */
static const GUID g_id = { 0x52455844, 0x5358, 0x4453, { 0x80, 0, 0, 0, 0, 0, 0, 0 } };
static int dev_id(LPCGUID g, UINT *id)
{
    if (!g || is(g, &IID_NULL) || is(g, &DSDEVID_DefaultPlayback) || is(g, &DSDEVID_DefaultVoicePlayback)) { *id = WAVE_MAPPER; return 1; }
    if (memcmp(g, &g_id, 15) || g->Data4[7] < 1 || g->Data4[7] > waveOutGetNumDevs()) return 0;
    *id = g->Data4[7] - 1u;
    return 1;
}
static DSAPI d_Initialize(IDirectSound8 *T, LPCGUID g)
{
    D(T); UINT id; HRESULT r = DS_OK;
    if (d->init) return DSERR_ALREADYINITIALIZED;
    if (!waveOutGetNumDevs()) return DSERR_NODRIVER;
    if (!dev_id(g, &id)) return DSERR_NODRIVER;
    enter();
    if (!g_devs) r = out_open(id);
    if (r == DS_OK) { g_devs++; d->init = 1; }
    leave();
    return r;
}
static ULONG STDMETHODCALLTYPE d_AddRef(IDirectSound8 *T) { return (ULONG)rexl_add(&((DSDEV *)T)->ref, 1); }
static ULONG STDMETHODCALLTYPE d_Release(IDirectSound8 *T)
{
    D(T); LONG r = rexl_add(&d->ref, -1); DSBUF *b; int last = 0;
    if (r) return (ULONG)r;
    enter();
    for (b = g_bufs; b; b = b->next) if (b->dev == d) { b->play = 0; b->endq = 0; b->dev = NULL; }     /* silent; the program may still hold them */
    if (d->init) last = !--g_devs;
    leave();
    if (last) out_close();
    rx_free(d);
    return 0;
}
static DSAPI d_QI(IDirectSound8 *T, REFIID r, void **o)
{
    if (!o) return E_POINTER;
    *o = NULL;
    if (!is(r, &IID_IUnknown) && !is(r, &IID_IDirectSound) && !(((DSDEV *)T)->v8 && is(r, &IID_IDirectSound8))) return E_NOINTERFACE;
    *o = T; d_AddRef(T);
    return S_OK;
}
static DSAPI d_CreateSoundBuffer(IDirectSound8 *T, LPCDSBUFFERDESC e, LPDIRECTSOUNDBUFFER *o, LPUNKNOWN u)
{
    D(T); DSBUF *b; DWORD n;
    if (!o) return DSERR_INVALIDPARAM;
    *o = NULL;
    if (u) return DSERR_NOAGGREGATION;
    if (!d->init) return DSERR_UNINITIALIZED;
    if (!e || (e->dwSize != sizeof(DSBUFFERDESC) && e->dwSize != sizeof(DSBUFFERDESC1))) return DSERR_INVALIDPARAM;
    if (d->v8 && (e->dwFlags & DSBCAPS_CTRL3D) && (e->dwFlags & DSBCAPS_CTRLPAN)) return DSERR_INVALIDPARAM;       /* (up to version 7 both, and stereo, are let through) */
    if (e->dwFlags & DSBCAPS_PRIMARYBUFFER) {
        static const WAVEFORMATEX pf = { WAVE_FORMAT_PCM, 2, 22050, 88200, 4, 16, 0 };
        if (e->lpwfxFormat || e->dwBufferBytes || (e->dwFlags & DSBCAPS_CTRLFX)) return DSERR_INVALIDPARAM;
        if (d->prim) { d->prim->flags |= e->dwFlags; b_AddRef((IDirectSoundBuffer8 *)d->prim); *o = (LPDIRECTSOUNDBUFFER)d->prim; return DS_OK; }
        b = buf_new(d, e->dwFlags, 32768, &pf, NULL);
        if (!b) return DSERR_OUTOFMEMORY;
        d->prim = b; *o = (LPDIRECTSOUNDBUFFER)b;
        return DS_OK;
    }
    if (!e->lpwfxFormat || e->dwBufferBytes < DSBSIZE_MIN || e->dwBufferBytes > DSBSIZE_MAX) return DSERR_INVALIDPARAM;
    if (!fmt_ok(e->lpwfxFormat)) { rx_log("sound: format %u, %u channels, %u bits not done", e->lpwfxFormat->wFormatTag, e->lpwfxFormat->nChannels, e->lpwfxFormat->wBitsPerSample); return DSERR_BADFORMAT; }
    if (d->v8 && (e->dwFlags & DSBCAPS_CTRL3D) && e->lpwfxFormat->nChannels != 1) return DSERR_INVALIDPARAM;
    n = e->dwBufferBytes + e->lpwfxFormat->nBlockAlign - 1; n -= n % e->lpwfxFormat->nBlockAlign;
    b = n ? buf_new(d, e->dwFlags & ~DSBCAPS_LOCHARDWARE, n, e->lpwfxFormat, NULL) : NULL;
    if (!b) return DSERR_OUTOFMEMORY;
    *o = (LPDIRECTSOUNDBUFFER)b;
    if ((e->dwFlags & DSBCAPS_CTRL3D) && e->dwSize == sizeof(DSBUFFERDESC) && (is(&e->guid3DAlgorithm, &DS3DALG_HRTF_FULL) || is(&e->guid3DAlgorithm, &DS3DALG_HRTF_LIGHT))) return DS_NO_VIRTUALIZATION;
    return DS_OK;
}
static DSAPI d_GetCaps(IDirectSound8 *T, LPDSCAPS c)
{
    D(T); DWORD n;
    if (!d->init) return DSERR_UNINITIALIZED;
    if (!c || c->dwSize < sizeof *c) return DSERR_INVALIDPARAM;
    n = c->dwSize; memset(c, 0, sizeof *c); c->dwSize = n;
    c->dwFlags = DSCAPS_PRIMARYMONO | DSCAPS_PRIMARYSTEREO | DSCAPS_PRIMARY8BIT | DSCAPS_PRIMARY16BIT | DSCAPS_SECONDARYMONO | DSCAPS_SECONDARYSTEREO | DSCAPS_SECONDARY8BIT | DSCAPS_SECONDARY16BIT | DSCAPS_CONTINUOUSRATE | DSCAPS_EMULDRIVER;
    c->dwMinSecondarySampleRate = 100; c->dwMaxSecondarySampleRate = 200000; c->dwPrimaryBuffers = 1;
    return DS_OK;
}
static DSAPI d_DuplicateSoundBuffer(IDirectSound8 *T, LPDIRECTSOUNDBUFFER s, LPDIRECTSOUNDBUFFER *o)
{
    D(T); DSBUF *a = (DSBUF *)s, *b;
    if (!a || !o) return DSERR_INVALIDPARAM;
    *o = NULL;
    if (a->flags & DSBCAPS_PRIMARYBUFFER) return DSERR_INVALIDCALL;
    b = buf_new(d, a->flags, a->size, &a->wf, a->mem);
    if (!b) return DSERR_OUTOFMEMORY;
    enter(); b->vol = a->vol; b->pan = a->pan; b->freq = a->freq; b->d3 = a->d3; levels(b); leave();
    *o = (LPDIRECTSOUNDBUFFER)b;
    return DS_OK;
}
static DSAPI d_SetCooperativeLevel(IDirectSound8 *T, HWND w, DWORD l)
{
    D(T);
    if (!d->init) return DSERR_UNINITIALIZED;
    if (l < DSSCL_NORMAL || l > DSSCL_WRITEPRIMARY || !IsWindow(w)) return DSERR_INVALIDPARAM;
    d->wnd = w; d->level = l;
    return DS_OK;
}
static DSAPI d_Compact(IDirectSound8 *T) { D(T); return !d->init ? DSERR_UNINITIALIZED : d->level < DSSCL_PRIORITY ? DSERR_PRIOLEVELNEEDED : DS_OK; }
static DSAPI d_GetSpeakerConfig(IDirectSound8 *T, LPDWORD c) { (void)T; if (!c) return DSERR_INVALIDPARAM; *c = g_of.nChannels == 1 ? DSSPEAKER_MONO : DSSPEAKER_STEREO; return DS_OK; }
static DSAPI d_SetSpeakerConfig(IDirectSound8 *T, DWORD c) { (void)T; return DSSPEAKER_CONFIG(c) == DSSPEAKER_STEREO || DSSPEAKER_CONFIG(c) == DSSPEAKER_HEADPHONE ? DS_OK : DSERR_UNSUPPORTED; }
static DSAPI d_VerifyCertification(IDirectSound8 *T, LPDWORD c) { (void)T; if (!c) return DSERR_INVALIDPARAM; *c = DS_UNCERTIFIED; return DS_OK; }
static const IDirectSound8Vtbl g_dsvt = { d_QI, d_AddRef, d_Release, d_CreateSoundBuffer, d_GetCaps, d_DuplicateSoundBuffer, d_SetCooperativeLevel, d_Compact, d_GetSpeakerConfig, d_SetSpeakerConfig, d_Initialize, d_VerifyCertification };
const RXTAB rx_tabs_ds[] = { RXTAB_OF(g_dsvt, "IDirectSound8"), RXTAB_OF(g_bvt, "IDirectSoundBuffer8"), RXTAB_OF(g_nvt, "IDirectSoundNotify"), { NULL, 0, NULL } };

static HRESULT create(LPCGUID g, LPDIRECTSOUND8 *o, LPUNKNOWN u, int v8)
{
    DSDEV *d; HRESULT r;
    if (!o) return DSERR_INVALIDPARAM;
    *o = NULL;
    if (u) return DSERR_NOAGGREGATION;
    d = (DSDEV *)rx_alloc(sizeof *d);
    if (!d) return DSERR_OUTOFMEMORY;
    d->vt = &g_dsvt; d->ref = 1; d->v8 = v8; rx_3d_listener(d);
    r = d_Initialize((IDirectSound8 *)d, g);
    if (r != DS_OK) { rx_free(d); return r; }
    *o = (LPDIRECTSOUND8)d;
    return DS_OK;
}
HRESULT WINAPI rxe_DirectSoundCreate8(LPCGUID g, LPDIRECTSOUND8 *o, LPUNKNOWN u) { return create(g, o, u, 1); }
HRESULT rx_dsound_com(int v8, const GUID *id, void **o)                      /* CoCreateInstance: Initialize() comes later */
{
    DSDEV *d = (DSDEV *)rx_alloc(sizeof *d); HRESULT h;
    if (!d) return DSERR_OUTOFMEMORY;
    d->vt = &g_dsvt; d->ref = 1; d->v8 = v8; rx_3d_listener(d); h = d_QI((IDirectSound8 *)d, id, o); d_Release((IDirectSound8 *)d); return h;
}
HRESULT WINAPI rxe_DirectSoundCreate(LPCGUID g, LPDIRECTSOUND *o, LPUNKNOWN u) { return create(g, (LPDIRECTSOUND8 *)o, u, 0); }
HRESULT WINAPI rxe_DirectSoundEnumerateA(LPDSENUMCALLBACKA cb, LPVOID x)
{
    UINT i, n = waveOutGetNumDevs(); GUID g = g_id;
    if (!cb) return DSERR_INVALIDPARAM;
    if (!n || !cb(NULL, "Primary Sound Driver", "", x)) return DS_OK;
    for (i = 0; i < n && i < 200; i++) {
        WAVEOUTCAPSA c;
        if (waveOutGetDevCapsA(i, &c, sizeof c) != MMSYSERR_NOERROR) continue;
        g.Data4[7] = (BYTE)(i + 1);
        if (!cb(&g, c.szPname, "waveout", x)) break;
    }
    return DS_OK;
}
typedef struct { LPDSENUMCALLBACKW cb; LPVOID x; } ENUMW;
static BOOL CALLBACK enum_w(LPGUID g, LPCSTR a, LPCSTR m, LPVOID x)
{
    ENUMW *e = (ENUMW *)x; WCHAR wa[80], wm[80];
    if (!MultiByteToWideChar(CP_ACP, 0, a, -1, wa, 80)) wa[0] = 0;
    if (!MultiByteToWideChar(CP_ACP, 0, m, -1, wm, 80)) wm[0] = 0;
    return e->cb(g, wa, wm, e->x);
}
HRESULT WINAPI rxe_DirectSoundEnumerateW(LPDSENUMCALLBACKW cb, LPVOID x)
{
    ENUMW e; e.cb = cb; e.x = x;
    return cb ? rxe_DirectSoundEnumerateA(enum_w, &e) : DSERR_INVALIDPARAM;
}
/* recording: no device, said by the documented answers */
HRESULT WINAPI rxe_DirectSoundCaptureCreate(LPCGUID g, LPVOID *o, LPUNKNOWN u) { (void)g; (void)u; if (!o) return DSERR_INVALIDPARAM; *o = NULL; rx_once("DirectSound: recording"); return DSERR_NODRIVER; }
HRESULT WINAPI rxe_DirectSoundCaptureEnumerateA(LPDSENUMCALLBACKA cb, LPVOID x) { (void)x; return cb ? DS_OK : DSERR_INVALIDPARAM; }
HRESULT WINAPI rxe_DirectSoundFullDuplexCreate(LPCGUID a, LPCGUID b, LPVOID c, LPVOID e, HWND w, DWORD l, LPVOID *f, LPVOID *g, LPVOID *h, LPUNKNOWN u)
{
    (void)a; (void)b; (void)c; (void)e; (void)w; (void)l; (void)u;
    if (f) *f = NULL; if (g) *g = NULL; if (h) *h = NULL;
    rx_once("DirectSound: recording");
    return DSERR_NODRIVER;
}
HRESULT WINAPI rxe_GetDeviceID(LPCGUID s, LPGUID d)
{
    if (!s || !d) return DSERR_INVALIDPARAM;
    if (is(s, &DSDEVID_DefaultPlayback) || is(s, &DSDEVID_DefaultVoicePlayback)) { if (!waveOutGetNumDevs()) return DSERR_NODRIVER; *d = g_id; d->Data4[7] = 1; return DS_OK; }
    if (is(s, &DSDEVID_DefaultCapture) || is(s, &DSDEVID_DefaultVoiceCapture)) return DSERR_NODRIVER;
    *d = *s;
    return DS_OK;
}
