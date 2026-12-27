/*
 * shimapi285.c - REXSHIM batch 285: MIDI streams (midiStreamOpen ...) on Windows NT 3.1 and 3.5
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Since Windows 95 / NT 3.51 WINMM plays buffers of MIDI events with their times by
 * itself: midiStreamOpen, midiStreamOut, midiStreamRestart - the usual way for the
 * music of games.  NT 3.1 and 3.5 only send single messages (midiOutShortMsg).
 *
 * Here a thread of the stream sends them: it waits for the time of the next event
 * (ticks by the time division and tempo, midiStreamProperty and the tempo events in
 * the stream) and gives it to the device.  The stream's handle is the device's own
 * HMIDIOUT, so midiOutPrepareHeader, midiOutShortMsg, midiOutSetVolume and
 * midiOutGetErrorText work with it; midiOutReset and midiOutClose (rexfix.h) come
 * through here first for the buffers' sake.  The caller's callback gets MOM_OPEN,
 * MOM_DONE, MOM_POSITIONCB and MOM_CLOSE; the device's own messages (long ones we
 * send for the stream) stay here.
 */
#include <windows.h>
#include <mmsystem.h>
#include "rex.h"
#include "shimhost.h"
#define REXAPI

#ifndef MEVT_F_CALLBACK
#define MEVT_F_CALLBACK 0x40000000L
#endif
#ifndef MHDR_ISSTRM
#define MHDR_ISSTRM 0x00000008L
#endif
#define N285 8
typedef struct S285 {
    BYTE used, paused, quit; HMIDIOUT h; DWORD_PTR cb, inst; DWORD how;
    DWORD div, tempo;                                   /* ticks of a quarter note (or SMPTE); microseconds of one */
    LPMIDIHDR first, last;
    DWORD ticks;                                        /* since the start, up to the last event sent */
    double due, base; DWORD t0;                         /* microseconds of the last event; stream time and clock when it was started */
    HANDLE wake, thread; CRITICAL_SECTION cs; HANDLE sent;
} S285;
static S285 g_s[N285]; static LONG g_lock;

static FARPROC wm285(const char *n) { static HMODULE m; if (!m) m = LoadLibraryA("WINMM.DLL"); return m ? GetProcAddress(m, n) : NULL; }
static DWORD ms285(void) { static DWORD (WINAPI *p)(void); if (!p) p = (DWORD (WINAPI *)(void))wm285("timeGetTime"); return p ? p() : GetTickCount(); }
static void fine285(const char *n) { MMRESULT (WINAPI *p)(UINT) = (MMRESULT (WINAPI *)(UINT))wm285(n); if (p) p(1); }
static S285 *of285(HMIDIOUT h) { int i; for (i = 0; i < N285; i++) if (g_s[i].used && g_s[i].h == h && h) return &g_s[i]; return NULL; }

static void tell285(S285 *s, UINT msg, DWORD_PTR p1, DWORD_PTR p2)
{
    switch (s->how & CALLBACK_TYPEMASK) {
    case CALLBACK_WINDOW: PostMessageA((HWND)s->cb, msg, (WPARAM)s->h, (LPARAM)p1); break;
    case CALLBACK_THREAD: PostThreadMessageA((DWORD)s->cb, msg, (WPARAM)s->h, (LPARAM)p1); break;
    case CALLBACK_FUNCTION: ((void (CALLBACK *)(HMIDIOUT, UINT, DWORD_PTR, DWORD_PTR, DWORD_PTR))s->cb)(s->h, msg, s->inst, p1, p2); break;
    case 0x00050000L: SetEvent((HANDLE)s->cb); break;             /* CALLBACK_EVENT */
    }
}
static void CALLBACK dev285(HMIDIOUT h, UINT msg, DWORD_PTR inst, DWORD_PTR p1, DWORD_PTR p2)
{
    S285 *s = (S285 *)inst; (void)h; (void)p2;
    if (msg != MM_MOM_DONE || !s) return;
    if (((LPMIDIHDR)p1)->dwUser == (DWORD_PTR)s) SetEvent(s->sent);              /* a long message of the stream */
    else tell285(s, msg, p1, 0);                                                    /* the program's own midiOutLongMsg */
}
static double tick285(const S285 *s)                    /* microseconds of one tick */
{
    if (s->div & 0x8000) { int f = -(signed char)HIBYTE(LOWORD(s->div)), t = LOBYTE(LOWORD(s->div)); double r = f == 29 ? 29.97 : (double)f; return r > 0 && t ? 1000000.0 / (r * t) : 1000.0; }
    return s->div ? (double)s->tempo / (double)s->div : 1000.0;
}
static double now285(const S285 *s) { return s->paused ? s->base : s->base + (double)(ms285() - s->t0) * 1000.0; }

/* takes the first buffer out of the queue and gives it back (without MHDR_ISSTRM: NT 3.1's midiOutUnprepareHeader refuses a flag it does not know) */
static void done285(S285 *s)
{
    LPMIDIHDR b; EnterCriticalSection(&s->cs);
    b = s->first; if (b) { s->first = b->lpNext; if (!s->first) s->last = NULL; b->lpNext = NULL; b->dwFlags = (b->dwFlags & ~(MHDR_INQUEUE | MHDR_ISSTRM)) | MHDR_DONE; }
    LeaveCriticalSection(&s->cs);
    if (b) tell285(s, MM_MOM_DONE, (DWORD_PTR)b, 0);
}
static void long285(S285 *s, const BYTE *d, DWORD n)
{
    typedef MMRESULT (WINAPI *P)(HMIDIOUT, LPMIDIHDR, UINT); P pre = (P)wm285("midiOutPrepareHeader"), out = (P)wm285("midiOutLongMsg"), un = (P)wm285("midiOutUnprepareHeader");
    MIDIHDR h; memset(&h, 0, sizeof h); h.lpData = (LPSTR)d; h.dwBufferLength = h.dwBytesRecorded = n; h.dwUser = (DWORD_PTR)s;
    if (!pre || !out || !un || pre(s->h, &h, sizeof h)) return;
    ResetEvent(s->sent);
    if (!out(s->h, &h, sizeof h)) WaitForSingleObject(s->sent, 3000);
    un(s->h, &h, sizeof h);
}
static DWORD WINAPI run285(LPVOID p)
{
    S285 *s = (S285 *)p; MMRESULT (WINAPI *msg)(HMIDIOUT, DWORD) = (MMRESULT (WINAPI *)(HMIDIOUT, DWORD))wm285("midiOutShortMsg");
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
    while (!s->quit) {
        DWORD ev[3], *e, len, kind; LPMIDIHDR b; double at, left; BYTE *data;
        EnterCriticalSection(&s->cs); b = s->paused ? NULL : s->first;
        if (b && b->dwOffset + 12 > b->dwBytesRecorded) { LeaveCriticalSection(&s->cs); done285(s); continue; }
        if (b) { e = (DWORD *)(b->lpData + b->dwOffset); ev[0] = e[0]; ev[1] = e[1]; ev[2] = e[2]; at = s->due + (double)ev[0] * tick285(s); } else at = 0;
        left = b ? at - now285(s) : 0;
        LeaveCriticalSection(&s->cs);
        if (!b) { WaitForSingleObject(s->wake, INFINITE); continue; }
        if (left > 900.0) { WaitForSingleObject(s->wake, (DWORD)(left / 1000.0) > 200 ? 200 : (DWORD)(left / 1000.0 + 0.1)); continue; }     /* (looks again: it may have been stopped) */
        EnterCriticalSection(&s->cs);
        if (s->first != b || s->paused) { LeaveCriticalSection(&s->cs); continue; }
        kind = ev[2] >> 24; len = (kind & 0x80) ? ev[2] & 0xFFFFFFUL : 0; data = (BYTE *)b->lpData + b->dwOffset + 12;
        if (b->dwOffset + 12 + len > b->dwBytesRecorded) len = b->dwBytesRecorded - b->dwOffset - 12;
        s->due = at; s->ticks += ev[0];
        if ((kind & 0x3F) == 1 && !(kind & 0x80)) s->tempo = ev[2] & 0xFFFFFFUL;        /* MEVT_TEMPO */
        LeaveCriticalSection(&s->cs);
        if (kind & 0x40) tell285(s, MM_MOM_POSITIONCB, (DWORD_PTR)b, 0);               /* (dwOffset: this event) */
        if (!(kind & 0xBF) && msg) msg(s->h, ev[2] & 0xFFFFFFUL);                        /* MEVT_SHORTMSG */
        else if ((kind & 0xBF) == 0x80 && len) long285(s, data, len);                    /* MEVT_LONGMSG */
        EnterCriticalSection(&s->cs);
        if (s->first == b) b->dwOffset += 12 + ((len + 3) & ~3UL);
        LeaveCriticalSection(&s->cs);
    }
    return 0;
}

static void hush285(S285 *s)                            /* no note goes on */
{
    MMRESULT (WINAPI *msg)(HMIDIOUT, DWORD) = (MMRESULT (WINAPI *)(HMIDIOUT, DWORD))wm285("midiOutShortMsg"); DWORD c;
    for (c = 0; msg && c < 16; c++) { msg(s->h, 0x7BB0UL | c); msg(s->h, 0x40B0UL | c); }     /* all notes off, pedal up */
}
static void stop285(S285 *s)
{
    int n = 0; LPMIDIHDR b;
    EnterCriticalSection(&s->cs); s->paused = 1; s->base = s->due = 0; s->ticks = 0;
    for (b = s->first; b; b = b->lpNext) n++;
    LeaveCriticalSection(&s->cs);
    hush285(s); while (n--) done285(s);
}

REXAPI MMRESULT WINAPI rex_midiStreamOpen(HMIDISTRM *out, LPUINT dev, DWORD one, DWORD_PTR cb, DWORD_PTR inst, DWORD how)
{
    typedef MMRESULT (WINAPI *P)(LPHMIDIOUT, UINT, DWORD_PTR, DWORD_PTR, DWORD); P open = (P)wm285("midiOutOpen"); S285 *s = NULL; int i; MMRESULT r; DWORD id;
    if (!out || !dev || one != 1) return MMSYSERR_INVALPARAM;
    if (!open) return MMSYSERR_NODRIVER;
    if ((how & CALLBACK_TYPEMASK) == CALLBACK_WINDOW && !IsWindow((HWND)cb)) return MMSYSERR_INVALPARAM;
    while (InterlockedExchange(&g_lock, 1)) Sleep(1);
    for (i = 0; i < N285; i++) if (!g_s[i].used) { s = &g_s[i]; memset(s, 0, sizeof *s); s->used = 1; break; }
    InterlockedExchange(&g_lock, 0);
    if (!s) return MMSYSERR_ALLOCATED;
    s->cb = cb; s->inst = inst; s->how = how; s->div = 96; s->tempo = 500000; s->paused = 1;
    r = open(&s->h, *dev, (DWORD_PTR)dev285, (DWORD_PTR)s, CALLBACK_FUNCTION);
    if (r) { s->used = 0; return r; }
    InitializeCriticalSection(&s->cs); s->wake = CreateEventA(NULL, FALSE, FALSE, NULL); s->sent = CreateEventA(NULL, FALSE, FALSE, NULL);
    fine285("timeBeginPeriod");
    s->thread = CreateThread(NULL, 0, run285, s, 0, &id);
    *out = (HMIDISTRM)s->h; tell285(s, MM_MOM_OPEN, 0, 0);
    return MMSYSERR_NOERROR;
}
static MMRESULT close285(S285 *s)
{
    MMRESULT (WINAPI *cl)(HMIDIOUT) = (MMRESULT (WINAPI *)(HMIDIOUT))wm285("midiOutClose"); MMRESULT r;
    stop285(s); s->quit = 1; SetEvent(s->wake);
    if (s->thread) { WaitForSingleObject(s->thread, 5000); CloseHandle(s->thread); }
    fine285("timeEndPeriod");
    r = cl ? cl(s->h) : MMSYSERR_NODRIVER;
    tell285(s, MM_MOM_CLOSE, 0, 0);
    CloseHandle(s->wake); CloseHandle(s->sent); DeleteCriticalSection(&s->cs); s->h = NULL; s->used = 0;
    return r;
}
REXAPI MMRESULT WINAPI rex_midiStreamClose(HMIDISTRM h) { S285 *s = of285((HMIDIOUT)h); return s ? close285(s) : MMSYSERR_INVALHANDLE; }
REXAPI MMRESULT WINAPI rex_midiStreamOut(HMIDISTRM h, LPMIDIHDR b, UINT cb)
{
    S285 *s = of285((HMIDIOUT)h); MMRESULT r = MMSYSERR_NOERROR;
    if (!s) return MMSYSERR_INVALHANDLE;
    if (!b || !b->lpData || cb < 32 || b->dwBytesRecorded > b->dwBufferLength || (b->dwBytesRecorded & 3)) return MMSYSERR_INVALPARAM;
    if (!(b->dwFlags & MHDR_PREPARED)) return MIDIERR_UNPREPARED;
    EnterCriticalSection(&s->cs);
    if (b->dwFlags & MHDR_INQUEUE) r = MIDIERR_STILLPLAYING;
    else {
        b->dwFlags = (b->dwFlags & ~MHDR_DONE) | MHDR_INQUEUE | MHDR_ISSTRM; b->lpNext = NULL; b->dwOffset = 0;
        if (s->last) s->last->lpNext = b;
        else { s->first = b; if (!s->paused && now285(s) > s->due) s->due = now285(s); }       /* (after a pause for want of buffers: from now) */
        s->last = b;
    }
    LeaveCriticalSection(&s->cs); SetEvent(s->wake);
    return r;
}
REXAPI MMRESULT WINAPI rex_midiStreamRestart(HMIDISTRM h)
{
    S285 *s = of285((HMIDIOUT)h); if (!s) return MMSYSERR_INVALHANDLE;
    EnterCriticalSection(&s->cs); if (s->paused) { s->t0 = ms285(); s->paused = 0; } LeaveCriticalSection(&s->cs);
    SetEvent(s->wake);
    return MMSYSERR_NOERROR;
}
REXAPI MMRESULT WINAPI rex_midiStreamPause(HMIDISTRM h)
{
    S285 *s = of285((HMIDIOUT)h); if (!s) return MMSYSERR_INVALHANDLE;
    EnterCriticalSection(&s->cs); if (!s->paused) { s->base = now285(s); s->paused = 1; } LeaveCriticalSection(&s->cs);
    hush285(s);
    return MMSYSERR_NOERROR;
}
REXAPI MMRESULT WINAPI rex_midiStreamStop(HMIDISTRM h)
{
    S285 *s = of285((HMIDIOUT)h); if (!s) return MMSYSERR_INVALHANDLE;
    stop285(s); return MMSYSERR_NOERROR;
}
REXAPI MMRESULT WINAPI rex_midiStreamPosition(HMIDISTRM h, LPMMTIME t, UINT cb)
{
    S285 *s = of285((HMIDIOUT)h); double now, k; if (!s) return MMSYSERR_INVALHANDLE;
    if (!t || cb < 12) return MMSYSERR_INVALPARAM;
    EnterCriticalSection(&s->cs); now = now285(s); k = tick285(s);
    if (t->wType == TIME_MS) t->u.ms = (DWORD)(now / 1000.0);
    else if (t->wType == TIME_MIDI && !(s->div & 0x8000)) { DWORD x = s->ticks + (now > s->due ? (DWORD)((now - s->due) / k) : 0); t->u.midi.songptrpos = s->div ? x / (s->div / 4 ? s->div / 4 : 1) : 0; }
    else { t->wType = TIME_TICKS; t->u.ticks = s->ticks + (s->first && now > s->due ? (DWORD)((now - s->due) / k) : 0); }
    LeaveCriticalSection(&s->cs);
    return MMSYSERR_NOERROR;
}
REXAPI MMRESULT WINAPI rex_midiStreamProperty(HMIDISTRM h, LPBYTE p, DWORD f)
{
    S285 *s = of285((HMIDIOUT)h); DWORD *v = (DWORD *)p; if (!s) return MMSYSERR_INVALHANDLE;
    if (!p || v[0] < 8 || !(f & 0xC0000000UL) || (f & 0xC0000000UL) == 0xC0000000UL) return MMSYSERR_INVALPARAM;
    switch (f & 0x3FFFFFFFUL) {
    case 1: if (f & 0x80000000UL) { if (!s->paused) return MMSYSERR_INVALPARAM; s->div = v[1]; } else v[1] = s->div; return MMSYSERR_NOERROR;       /* MIDIPROP_TIMEDIV */
    case 2: if (f & 0x80000000UL) s->tempo = v[1]; else v[1] = s->tempo; return MMSYSERR_NOERROR;                                                                /* MIDIPROP_TEMPO */
    }
    return MMSYSERR_INVALPARAM;
}
/* the device's own calls, for a stream (rexfix.h) */
REXAPI MMRESULT WINAPI rex285_midiOutReset(HMIDIOUT h)
{
    MMRESULT (WINAPI *p)(HMIDIOUT) = (MMRESULT (WINAPI *)(HMIDIOUT))wm285("midiOutReset"); S285 *s = of285(h);
    if (s) stop285(s);
    return p ? p(h) : MMSYSERR_NODRIVER;
}
REXAPI MMRESULT WINAPI rex285_midiOutClose(HMIDIOUT h)
{
    MMRESULT (WINAPI *p)(HMIDIOUT) = (MMRESULT (WINAPI *)(HMIDIOUT))wm285("midiOutClose"); S285 *s = of285(h);
    if (s) return close285(s);
    return p ? p(h) : MMSYSERR_NODRIVER;
}
