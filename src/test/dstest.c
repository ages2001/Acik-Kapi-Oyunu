/*
 * dstest.c - DSTEST.EXE: DirectSound, call by call, with sounds whose
 *            recording can be measured
 * by ages2001
 *
 *   DSTEST OUT.TXT [DLL [3d]]   DLL: REXDX.DLL (default) or DSOUND.DLL
 *
 * Every line of OUT.TXT is one check: what was asked, what came back.  The
 * sounds are, in this order, 600 ms each with 300 ms of silence between:
 *   1  440 Hz both channels      2  the same, pan hard left     3  hard right
 *   4  440 Hz at -12 dB          5  the same buffer at twice its frequency
 *   6  8 bit stereo 11025 Hz: 500 Hz left, 1000 Hz right
 *   7  a 50 ms loop of 1000 Hz   8  440 + 660 Hz: a duplicate at 3/2 the rate
 *   9  a stream: 4 x 60 ms ring filled at its position notifications, a
 *      sweep from 300 to 1200 Hz - a gap or a repeat shows as a jump
 * With 3d: only 3D sounds, 440 Hz at half of full scale, 300 ms each; what
 * each has to be (left, right of full scale, Hz) stands in its line.
 * tools/sndcmp.py measures the recording (QEMU: -audiodev wav).
 */
#include <windows.h>
#include <math.h>
#include <stdio.h>
#include <mmsystem.h>
#include <dsound.h>

static FILE *out;
static IDirectSound8 *ds;
static void say(const char *what, HRESULT h) { fprintf(out, "%-44s %08lX\n", what, (unsigned long)h); fflush(out); }
static void fmt(WAVEFORMATEX *f, int rate, int ch, int bits)
{
    memset(f, 0, sizeof *f); f->wFormatTag = WAVE_FORMAT_PCM; f->nChannels = (WORD)ch; f->nSamplesPerSec = rate; f->wBitsPerSample = (WORD)bits;
    f->nBlockAlign = (WORD)(ch * bits / 8); f->nAvgBytesPerSec = rate * f->nBlockAlign;
}
static IDirectSoundBuffer *make(int rate, int ch, int bits, DWORD bytes, DWORD flags)
{
    DSBUFFERDESC d; WAVEFORMATEX f; IDirectSoundBuffer *b = NULL; HRESULT h;
    fmt(&f, rate, ch, bits); memset(&d, 0, sizeof d); d.dwSize = sizeof(DSBUFFERDESC1); d.dwFlags = flags; d.dwBufferBytes = bytes; d.lpwfxFormat = &f;
    h = IDirectSound_CreateSoundBuffer(ds, &d, &b, NULL);
    if (h != DS_OK) say("CreateSoundBuffer", h);
    return b;
}
#define PI2 6.28318530717958648
/* a tone per channel */
static void tone(IDirectSoundBuffer *b, int rate, int ch, int bits, double hz0, double hz1, double a)
{
    void *p, *q; DWORD n, m, i, fr; int c;
    if (IDirectSoundBuffer_Lock(b, 0, 0, &p, &n, &q, &m, DSBLOCK_ENTIREBUFFER) != DS_OK) { say("Lock", 1); return; }
    fr = n / (ch * bits / 8);
    for (i = 0; i < fr; i++) for (c = 0; c < ch; c++) {
        double v = a * sin(PI2 * (c ? hz1 : hz0) * i / rate);
        if (bits == 8) ((BYTE *)p)[i * ch + c] = (BYTE)(int)(128.5 + v * 127); else ((short *)p)[i * ch + c] = (short)(int)floor(v * 32767 + 0.5);
    }
    IDirectSoundBuffer_Unlock(b, p, n, q, m);
}
static void play(IDirectSoundBuffer *b, const char *what, int ms)
{
    DWORD t = GetTickCount(), s = 0; HRESULT h;
    IDirectSoundBuffer_SetCurrentPosition(b, 0);
    h = IDirectSoundBuffer_Play(b, 0, 0, 0);
    do { Sleep(10); IDirectSoundBuffer_GetStatus(b, &s); } while ((s & DSBSTATUS_PLAYING) && GetTickCount() - t < 5000);
    fprintf(out, "%-44s %08lX, played %lu ms (%d)\n", what, (unsigned long)h, GetTickCount() - t, ms); fflush(out);
    Sleep(300);
}
static BOOL CALLBACK list(LPGUID g, LPCSTR d, LPCSTR m, LPVOID x) { (void)x; fprintf(out, "  device: %s [%s]%s\n", d, m, g ? "" : " (default)"); return TRUE; }

/* a sound in space, and what of it has to arrive */
static void space(void)
{
    DSBUFFERDESC de; IDirectSoundBuffer *p = NULL, *b; IDirectSound3DListener *l = NULL; IDirectSound3DBuffer *q = NULL; HRESULT h;
    memset(&de, 0, sizeof de); de.dwSize = sizeof de; de.dwFlags = DSBCAPS_PRIMARYBUFFER | DSBCAPS_CTRL3D;
    h = IDirectSound_CreateSoundBuffer(ds, &de, &p, NULL); say("primary buffer with CTRL3D", h); if (h != DS_OK) return;
    h = IDirectSoundBuffer_QueryInterface(p, &IID_IDirectSound3DListener, (void **)&l); say("IDirectSound3DListener", h); if (h != DS_OK) return;
    b = make(22050, 1, 16, 22050 * 2 * 3 / 10, DSBCAPS_CTRL3D | DSBCAPS_CTRLVOLUME | DSBCAPS_CTRLFREQUENCY | DSBCAPS_GLOBALFOCUS); if (!b) return;
    h = IDirectSoundBuffer_QueryInterface(b, &IID_IDirectSound3DBuffer, (void **)&q); say("IDirectSound3DBuffer", h); if (h != DS_OK) return;
    tone(b, 22050, 1, 16, 440, 0, 0.5);
    IDirectSound3DBuffer_SetPosition(q, 0, 0, 1, DS3D_IMMEDIATE); play(b, "10: in front            0.500 0.500 440", 300);
    IDirectSound3DBuffer_SetPosition(q, -1, 0, 0, DS3D_IMMEDIATE); play(b, "11: left                0.500 0.000 440", 300);
    IDirectSound3DBuffer_SetPosition(q, 1, 0, 0, DS3D_IMMEDIATE); play(b, "12: right               0.000 0.500 440", 300);
    IDirectSound3DBuffer_SetPosition(q, 0, 0, 2, DS3D_IMMEDIATE); play(b, "13: distance 2          0.250 0.250 440", 300);
    IDirectSound3DBuffer_SetPosition(q, 0, 0, 8, DS3D_IMMEDIATE); play(b, "14: distance 8          0.062 0.062 440", 300);
    IDirectSound3DBuffer_SetMaxDistance(q, 4, DS3D_IMMEDIATE); play(b, "15: 8, but at most 4    0.125 0.125 440", 300);
    IDirectSound3DBuffer_SetMaxDistance(q, 1000, DS3D_IMMEDIATE); IDirectSound3DBuffer_SetPosition(q, 0, 0, 1, DS3D_IMMEDIATE);
    IDirectSound3DListener_SetOrientation(l, 1, 0, 0, 0, 1, 0, DS3D_IMMEDIATE); play(b, "16: listener looks right 0.500 0.000 440", 300);
    IDirectSound3DListener_SetOrientation(l, 0, 0, 1, 0, 1, 0, DS3D_IMMEDIATE);
    IDirectSound3DBuffer_SetConeOrientation(q, 0, 0, 1, DS3D_IMMEDIATE); IDirectSound3DBuffer_SetConeAngles(q, 90, 180, DS3D_IMMEDIATE); IDirectSound3DBuffer_SetConeOutsideVolume(q, -1200, DS3D_IMMEDIATE);
    play(b, "17: behind its cone     0.125 0.125 440", 300);
    IDirectSound3DBuffer_SetConeAngles(q, 360, 360, DS3D_IMMEDIATE); IDirectSound3DBuffer_SetVelocity(q, 0, 0, -34, DS3D_IMMEDIATE); play(b, "18: coming at 34 m/s    0.500 0.500 489", 270);
    IDirectSound3DBuffer_SetVelocity(q, 0, 0, 0, DS3D_IMMEDIATE); IDirectSound3DBuffer_SetPosition(q, -1, 0, 0, DS3D_DEFERRED); play(b, "19: left, not yet said  0.500 0.500 440", 300);
    IDirectSound3DListener_CommitDeferredSettings(l); play(b, "20: now                 0.500 0.000 440", 300);
    IDirectSound3DBuffer_SetMode(q, DS3DMODE_DISABLE, DS3D_IMMEDIATE); play(b, "21: 3D off              0.500 0.500 440", 300);
    say("references: 3D buffer", (HRESULT)IDirectSound3DBuffer_Release(q)); say("references: buffer", (HRESULT)IDirectSoundBuffer_Release(b)); say("references: listener", (HRESULT)IDirectSound3DListener_Release(l)); say("references: primary buffer", (HRESULT)IDirectSoundBuffer_Release(p));
}

int main(int argc, char **argv)
{
    typedef HRESULT (WINAPI *CRE)(LPCGUID, LPDIRECTSOUND8 *, LPUNKNOWN); typedef HRESULT (WINAPI *ENU)(LPDSENUMCALLBACKA, LPVOID);
    HMODULE m; CRE cre; ENU enu; HRESULT h; IDirectSoundBuffer *p = NULL, *a, *b, *c, *d; DSBUFFERDESC de; WAVEFORMATEX f; DSCAPS cp; DWORD x, y, i, fl = DSBCAPS_CTRLVOLUME | DSBCAPS_CTRLPAN | DSBCAPS_CTRLFREQUENCY | DSBCAPS_GLOBALFOCUS;
    LONG v; HWND w; void *q1, *q2; const char *dll = argc > 2 ? argv[2] : "REXDX.DLL";
    if (argc < 2 || !(out = fopen(argv[1], "w"))) return 1;
    m = LoadLibraryA(dll); if (!m) { fprintf(out, "%s: not loaded (%lu)\n", dll, GetLastError()); return 1; }
    cre = (CRE)GetProcAddress(m, "DirectSoundCreate8"); enu = (ENU)GetProcAddress(m, "DirectSoundEnumerateA");
    if (!cre || !enu) { fprintf(out, "%s: no DirectSound\n", dll); return 1; }
    say("DirectSoundEnumerate", enu(list, NULL));
    h = cre(NULL, &ds, NULL); say("DirectSoundCreate8", h); if (h != DS_OK) return 1;
    w = CreateWindowA("STATIC", "DSTEST", WS_POPUP, 0, 0, 10, 10, NULL, NULL, NULL, NULL);
    if (argc > 3) { say("SetCooperativeLevel(PRIORITY)", IDirectSound_SetCooperativeLevel(ds, w, DSSCL_PRIORITY)); space(); say("references: DirectSound", (HRESULT)IDirectSound_Release(ds)); fclose(out); return 0; }
    say("CreateSoundBuffer(NULL)", IDirectSound_CreateSoundBuffer(ds, NULL, &a, NULL));
    say("SetCooperativeLevel(no window)", IDirectSound_SetCooperativeLevel(ds, NULL, DSSCL_PRIORITY));
    say("SetCooperativeLevel(NORMAL)", IDirectSound_SetCooperativeLevel(ds, w, DSSCL_NORMAL));
    memset(&cp, 0, sizeof cp); cp.dwSize = sizeof cp; h = IDirectSound_GetCaps(ds, &cp); say("GetCaps", h); fprintf(out, "  flags %08lX\n", cp.dwFlags);
    memset(&de, 0, sizeof de); de.dwSize = sizeof de; de.dwFlags = DSBCAPS_PRIMARYBUFFER;
    say("primary buffer", IDirectSound_CreateSoundBuffer(ds, &de, &p, NULL));
    fmt(&f, 44100, 2, 16); say("SetFormat at NORMAL", IDirectSoundBuffer_SetFormat(p, &f));
    say("SetCooperativeLevel(PRIORITY)", IDirectSound_SetCooperativeLevel(ds, w, DSSCL_PRIORITY));
    say("SetFormat at PRIORITY", IDirectSoundBuffer_SetFormat(p, &f));
    memset(&f, 0, sizeof f); h = IDirectSoundBuffer_GetFormat(p, &f, sizeof f, &x); say("GetFormat", h); fprintf(out, "  %lu Hz, %d channels, %d bits, size %lu\n", f.nSamplesPerSec, (int)f.nChannels, (int)f.wBitsPerSample, x);
    say("Lock of the primary buffer", IDirectSoundBuffer_Lock(p, 0, 100, &q1, &x, &q2, &y, 0));

    a = make(22050, 1, 16, 22050 * 2 * 6 / 10, fl); if (!a) return 1;
    tone(a, 22050, 1, 16, 440, 0, 0.5);
    IDirectSoundBuffer_GetVolume(a, &v); fprintf(out, "  volume %ld", v); IDirectSoundBuffer_GetPan(a, &v); fprintf(out, " pan %ld", v); IDirectSoundBuffer_GetFrequency(a, &x); fprintf(out, " frequency %lu\n", x);
    say("SetVolume(1)", IDirectSoundBuffer_SetVolume(a, 1)); say("SetVolume(-10001)", IDirectSoundBuffer_SetVolume(a, -10001)); say("SetFrequency(99)", IDirectSoundBuffer_SetFrequency(a, 99));
    say("SetFormat of a secondary buffer", IDirectSoundBuffer_SetFormat(a, &f));
    h = IDirectSoundBuffer_Lock(a, 26000, 1000, &q1, &x, &q2, &y, 0); say("Lock across the end", h); fprintf(out, "  %lu + %lu bytes, second at the start: %d\n", x, y, (BYTE *)q2 == (BYTE *)q1 - 26000);
    say("Lock past the end", IDirectSoundBuffer_Lock(a, 26460, 10, &q1, &x, &q2, &y, 0));
    say("SetCurrentPosition past the end", IDirectSoundBuffer_SetCurrentPosition(a, 26460));

    play(a, "1: 440 Hz", 600);
    IDirectSoundBuffer_SetPan(a, DSBPAN_LEFT); play(a, "2: left", 600);
    IDirectSoundBuffer_SetPan(a, DSBPAN_RIGHT); play(a, "3: right", 600);
    IDirectSoundBuffer_SetPan(a, 0); IDirectSoundBuffer_SetVolume(a, -1200); play(a, "4: -12 dB", 600);
    IDirectSoundBuffer_SetVolume(a, 0); IDirectSoundBuffer_SetFrequency(a, 44100); play(a, "5: twice the frequency", 300);
    IDirectSoundBuffer_SetFrequency(a, DSBFREQUENCY_ORIGINAL);
    b = make(11025, 2, 8, 11025 * 2 * 6 / 10, fl); if (b) { tone(b, 11025, 2, 8, 500, 1000, 0.5); play(b, "6: 8 bit stereo", 600); }
    c = make(22050, 1, 16, 22050 / 20 * 2, fl & ~DSBCAPS_CTRLPAN);
    if (c) {
        DWORD t, last = 0, wraps = 0; tone(c, 22050, 1, 16, 1000, 0, 0.5);
        say("SetPan without the control", IDirectSoundBuffer_SetPan(c, 0));
        IDirectSoundBuffer_Play(c, 0, 0, DSBPLAY_LOOPING); t = GetTickCount();
        while (GetTickCount() - t < 600) { IDirectSoundBuffer_GetCurrentPosition(c, &x, &y); if (x < last) wraps++; last = x; Sleep(5); }
        IDirectSoundBuffer_GetStatus(c, &x); IDirectSoundBuffer_Stop(c); IDirectSoundBuffer_GetStatus(c, &y);
        fprintf(out, "7: loop: status %lX, after Stop %lX, the play cursor went round %lu times (10-12)\n", x, y, wraps); fflush(out);
        Sleep(300);
    }
    h = IDirectSound_DuplicateSoundBuffer(ds, a, &d); say("DuplicateSoundBuffer", h);
    if (h == DS_OK) {
        IDirectSoundBuffer_SetFrequency(d, 33075); IDirectSoundBuffer_SetCurrentPosition(a, 0);
        IDirectSoundBuffer_Play(d, 0, 0, 0); play(a, "8: with a duplicate at 3/2 the rate", 600); IDirectSoundBuffer_Release(d);
    }
    {   /* a stream */
        IDirectSoundBuffer *s; IDirectSoundNotify *n = NULL; DSBPOSITIONNOTIFY pn[5]; HANDLE ev[5]; DWORD part = 22050 * 60 / 1000 * 2, k, got = 0; double ph = 0; int left = 25; DWORD t = GetTickCount();
        s = make(22050, 1, 16, part * 4, fl | DSBCAPS_CTRLPOSITIONNOTIFY | DSBCAPS_GETCURRENTPOSITION2);
        h = s ? IDirectSoundBuffer_QueryInterface(s, &IID_IDirectSoundNotify, (void **)&n) : 1; say("IDirectSoundNotify", h);
        if (h == DS_OK) {
            for (i = 0; i < 5; i++) { ev[i] = CreateEventA(NULL, FALSE, FALSE, NULL); pn[i].hEventNotify = ev[i]; pn[i].dwOffset = i < 4 ? (i + 1) * part - 2 : DSBPN_OFFSETSTOP; }
            say("SetNotificationPositions", IDirectSoundNotify_SetNotificationPositions(n, 5, pn));
            for (k = 0; k < 4; k++) SetEvent(ev[k]);
            for (i = 0; left > 0; ) {
                DWORD r = got < 4 ? WAIT_OBJECT_0 + got : WaitForMultipleObjects(4, ev, FALSE, 1000);
                if (r > WAIT_OBJECT_0 + 3) { fprintf(out, "  no notification within a second\n"); break; }
                if (got < 4) ResetEvent(ev[r]);
                if (IDirectSoundBuffer_Lock(s, (r - WAIT_OBJECT_0) * part, part, &q1, &x, &q2, &y, 0) != DS_OK) break;
                for (k = 0; k < x / 2; k++) { double u = (double)i++ / (22050 * 1.5); ph += PI2 * (300 + 900 * u) / 22050; ((short *)q1)[k] = (short)(int)(sin(ph) * 16000); }
                IDirectSoundBuffer_Unlock(s, q1, x, q2, y); left--; got++;
                if (got == 4) IDirectSoundBuffer_Play(s, 0, 0, DSBPLAY_LOOPING);
            }
            for (k = 0; k < 4; k++) WaitForSingleObject(ev[(got + k) % 4], 200);      /* the filled rest is heard */
            IDirectSoundBuffer_Stop(s);
            fprintf(out, "9: stream: %lu parts in %lu ms (1500 + start), stop event %s\n", got, GetTickCount() - t, WaitForSingleObject(ev[4], 0) == WAIT_OBJECT_0 ? "came" : "did not come");
            IDirectSoundNotify_Release(n);
        }
        if (s) IDirectSoundBuffer_Release(s);
        Sleep(300);
    }
    /* what is not there says so */
    memset(&de, 0, sizeof de); de.dwSize = sizeof de; de.dwFlags = DSBCAPS_CTRL3D; de.dwBufferBytes = 1000; fmt(&f, 22050, 1, 16); de.lpwfxFormat = &f; d = NULL;
    h = IDirectSound_CreateSoundBuffer(ds, &de, &d, NULL); say("a 3D buffer", h); if (h == DS_OK) IDirectSoundBuffer_Release(d);
    f.wFormatTag = 85; de.dwFlags = 0; say("an MP3 buffer", IDirectSound_CreateSoundBuffer(ds, &de, &d, NULL));
    if (c) IDirectSoundBuffer_Release(c); if (b) IDirectSoundBuffer_Release(b);
    fprintf(out, "references left: buffer %lu", IDirectSoundBuffer_Release(a)); fprintf(out, ", primary %lu", IDirectSoundBuffer_Release(p)); fprintf(out, ", device %lu\n", IDirectSound_Release(ds));
    fprintf(out, "done\n"); fclose(out);
    return 0;
}
