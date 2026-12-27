/*
 * mixtest.c - WINMM's mixer and MIDI streams
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   MIXTEST [/log:FILE] [/midi]
 *
 * Lists every mixer with its lines, controls and values, sets volumes and
 * mutes through the mixer and reads them back from the device (and the other
 * way round), counts the messages a window gets; /midi plays a scale of eight
 * notes with a change of tempo and position callbacks as a MIDI stream.
 */
#include <windows.h>
#include <mmsystem.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>

static FILE *g_log; static DWORD g_t0; static int g_bad, g_msgs;
static void say(const char *f, ...)
{
    char b[600]; va_list a; va_start(a, f); vsprintf(b, f, a); va_end(a);
    printf("%7lu %s\n", GetTickCount() - g_t0, b); if (g_log) { fprintf(g_log, "%7lu %s\n", GetTickCount() - g_t0, b); fflush(g_log); }
}
static void want(const char *what, DWORD got, DWORD lo, DWORD hi) { int ok = got >= lo && got <= hi; say("%-46s %08lX%s", what, got, ok ? "" : "  *** WRONG"); if (!ok) g_bad++; }
static LRESULT CALLBACK wp(HWND w, UINT m, WPARAM a, LPARAM b) { if (m == MM_MIXM_CONTROL_CHANGE) { g_msgs++; say("  MM_MIXM_CONTROL_CHANGE control %lu", (DWORD)b); return 0; } return DefWindowProcA(w, m, a, b); }
static void pump(void) { MSG m; Sleep(50); while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&m); }

static MMRESULT ctl(HMIXER h, DWORD comp, DWORD type, int set, DWORD *l, DWORD *r)
{
    MIXERLINEA li; MIXERLINECONTROLSA lc; MIXERCONTROLA c; MIXERCONTROLDETAILS d; DWORD v[2]; MMRESULT e;
    memset(&li, 0, sizeof li); li.cbStruct = sizeof li; li.dwComponentType = comp;
    if ((e = mixerGetLineInfoA((HMIXEROBJ)h, &li, MIXER_OBJECTF_HMIXER | MIXER_GETLINEINFOF_COMPONENTTYPE)) != 0) return e;
    memset(&lc, 0, sizeof lc); lc.cbStruct = sizeof lc; lc.dwLineID = li.dwLineID; lc.dwControlType = type; lc.cControls = 1; lc.cbmxctrl = sizeof c; lc.pamxctrl = &c;
    if ((e = mixerGetLineControlsA((HMIXEROBJ)h, &lc, MIXER_OBJECTF_HMIXER | MIXER_GETLINECONTROLSF_ONEBYTYPE)) != 0) return e;
    memset(&d, 0, sizeof d); d.cbStruct = sizeof d; d.dwControlID = c.dwControlID; d.cChannels = type == MIXERCONTROL_CONTROLTYPE_VOLUME ? li.cChannels : 1; d.cbDetails = sizeof(DWORD); d.paDetails = v;
    v[0] = *l; v[1] = *r;
    e = set ? mixerSetControlDetails((HMIXEROBJ)h, &d, MIXER_OBJECTF_HMIXER) : mixerGetControlDetailsA((HMIXEROBJ)h, &d, MIXER_OBJECTF_HMIXER);
    if (!set) { *l = v[0]; *r = d.cChannels == 2 ? v[1] : v[0]; }
    return e;
}
static DWORD wave(void) { DWORD v = 0; if (waveOutGetVolume((HWAVEOUT)0, &v)) say("waveOutGetVolume failed"); return v; }

static void mixers(void)
{
    UINT n = mixerGetNumDevs(), i; HMIXER h; HWND w; WNDCLASSA wc; DWORD l, r, v, old = 0; MMRESULT e;
    say("mixers: %u", n);
    for (i = 0; i < n; i++) {
        MIXERCAPSA c; UINT s; MIXERLINEA li; int k;
        e = mixerGetDevCapsA(i, &c, sizeof c); say("%u: \"%s\", %lu destination(s): %u", i, c.szPname, c.cDestinations, e);
        for (k = -1, s = 1; k < (int)s; k++) {
            MIXERCONTROLA mc[8]; MIXERLINECONTROLSA lc; UINT q;
            memset(&li, 0, sizeof li); li.cbStruct = sizeof li; li.dwSource = (DWORD)k;
            e = mixerGetLineInfoA((HMIXEROBJ)i, &li, MIXER_OBJECTF_MIXER | (k < 0 ? MIXER_GETLINEINFOF_DESTINATION : MIXER_GETLINEINFOF_SOURCE)); if (e) { say("  line %d: error %u", k, e); g_bad++; break; }
            if (k < 0) s = li.cConnections;
            say("  %s \"%s\" id %08lX type %08lX, %lu channel(s), %lu control(s), of \"%s\"", k < 0 ? "destination" : "source", li.szName, li.dwLineID, li.dwComponentType, li.cChannels, li.cControls, li.Target.szPname);
            memset(&lc, 0, sizeof lc); lc.cbStruct = sizeof lc; lc.dwLineID = li.dwLineID; lc.cControls = li.cControls > 8 ? 8 : li.cControls; lc.cbmxctrl = sizeof mc[0]; lc.pamxctrl = mc;
            if (li.cControls && (e = mixerGetLineControlsA((HMIXEROBJ)i, &lc, MIXER_GETLINECONTROLSF_ALL)) != 0) { say("    controls: error %u", e); g_bad++; continue; }
            for (q = 0; q < lc.cControls; q++) {
                MIXERCONTROLDETAILS d; DWORD x[8]; memset(&d, 0, sizeof d); d.cbStruct = sizeof d; d.dwControlID = mc[q].dwControlID; d.cbDetails = 4; d.paDetails = x; x[0] = x[1] = 0;
                d.cChannels = (mc[q].fdwControl & MIXERCONTROL_CONTROLF_UNIFORM) ? 1 : li.cChannels;
                e = mixerGetControlDetailsA((HMIXEROBJ)i, &d, 0); say("    control %lu \"%s\" type %08lX, %ld ... %ld: %lu %lu (%u)", mc[q].dwControlID, mc[q].szName, mc[q].dwControlType, mc[q].Bounds.lMinimum, mc[q].Bounds.lMaximum, x[0], x[1], e);
            }
        }
    }
    if (!n) return;
    memset(&wc, 0, sizeof wc); wc.lpfnWndProc = wp; wc.hInstance = GetModuleHandleA(NULL); wc.lpszClassName = "MIXTEST"; RegisterClassA(&wc);
    w = CreateWindowA("MIXTEST", "", WS_POPUP, 0, 0, 1, 1, NULL, NULL, wc.hInstance, NULL);
    want("mixerOpen", mixerOpen(&h, 0, (DWORD_PTR)w, 0, CALLBACK_WINDOW), 0, 0);
    old = wave(); say("the device's volume before: %08lX", old);
#define WAVE MIXERLINE_COMPONENTTYPE_SRC_WAVEOUT
#define SPK  MIXERLINE_COMPONENTTYPE_DST_SPEAKERS
#define VOL  MIXERCONTROL_CONTROLTYPE_VOLUME
#define MUTE MIXERCONTROL_CONTROLTYPE_MUTE
    l = r = 0xFFFF; want("speakers full", ctl(h, SPK, VOL, 1, &l, &r), 0, 0);
    l = 0x8000; r = 0xC000; want("wave 8000 C000", ctl(h, WAVE, VOL, 1, &l, &r), 0, 0);
    v = wave(); want("  the device: left", LOWORD(v), 0x7800, 0x8800); want("  the device: right", HIWORD(v), 0xB800, 0xC800);
    l = r = 0x8000; want("speakers half", ctl(h, SPK, VOL, 1, &l, &r), 0, 0);
    v = wave(); want("  the device: left", LOWORD(v), 0x3800, 0x4800); want("  the device: right", HIWORD(v), 0x5800, 0x6800);
    l = r = 0; want("wave's value", ctl(h, WAVE, VOL, 0, &l, &r), 0, 0); want("  left", l, 0x7800, 0x8800); want("  right", r, 0xB800, 0xC800);
    l = 1; r = 0; want("mute", ctl(h, SPK, MUTE, 1, &l, &r), 0, 0); want("  the device", wave(), 0, 0);
    l = 0; want("not mute", ctl(h, SPK, MUTE, 1, &l, &r), 0, 0); v = wave(); want("  the device: left", LOWORD(v), 0x3800, 0x4800);
    waveOutSetVolume((HWAVEOUT)0, 0x20002000UL); say("waveOutSetVolume 2000 2000");
    want("wave's value", ctl(h, WAVE, VOL, 0, &l, &r), 0, 0); want("  left", l, 0x3800, 0x4800);
    l = r = 0; want("speakers' value", ctl(h, SPK, VOL, 0, &l, &r), 0, 0); want("  left", l, 0x7800, 0x8800);
    pump(); want("messages", g_msgs, 5, 5);
    l = r = 0xFFFF; ctl(h, SPK, VOL, 1, &l, &r); waveOutSetVolume((HWAVEOUT)0, old);
    want("mixerClose", mixerClose(h), 0, 0); want("closed twice", mixerClose(h), MMSYSERR_INVALHANDLE, MMSYSERR_INVALHANDLE);
    want("a mixer that is not there", mixerOpen(&h, 99, 0, 0, 0), MMSYSERR_BADDEVICEID, MMSYSERR_BADDEVICEID);
    DestroyWindow(w);
}

static volatile LONG g_done, g_pos; static DWORD g_at[16];
static void CALLBACK mcb(HMIDIOUT h, UINT m, DWORD_PTR i, DWORD_PTR a, DWORD_PTR b)
{ (void)h; (void)i; (void)a; (void)b; if (m == MM_MOM_DONE) InterlockedIncrement(&g_done); else if (m == 0x3CA) { LONG k = InterlockedIncrement(&g_pos); if (k <= 16) g_at[k - 1] = GetTickCount(); } }
static void stream(void)
{
    static const BYTE note[8] = { 60, 62, 64, 65, 67, 69, 71, 72 }; DWORD ev[200], n = 0, t; int i, k; HMIDISTRM h; UINT dev = (UINT)MIDI_MAPPER; MIDIHDR b; MIDIPROPTIMEDIV td; MMTIME mt; MMRESULT e;
    say("MIDI devices: %u", midiOutGetNumDevs());
    if (!midiOutGetNumDevs()) return;
    for (k = 0; k < (int)midiOutGetNumDevs(); k++) { MIDIOUTCAPSA c; if (!midiOutGetDevCapsA(k, &c, sizeof c)) say("  %d: \"%s\" technology %u support %lX", k, c.szPname, c.wTechnology, c.dwSupport); }
    e = midiStreamOpen(&h, &dev, 1, (DWORD_PTR)mcb, 0, CALLBACK_FUNCTION); say("midiStreamOpen: %u", e); if (e) { dev = 0; e = midiStreamOpen(&h, &dev, 1, (DWORD_PTR)mcb, 0, CALLBACK_FUNCTION); say("midiStreamOpen device 0: %u", e); } if (e) { g_bad++; return; }
    td.cbStruct = sizeof td; td.dwTimeDiv = 120; want("time division", midiStreamProperty(h, (LPBYTE)&td, 0x80000001UL), 0, 0);
    ev[n++] = 0; ev[n++] = 0; ev[n++] = 0x01000000UL | 500000UL;                      /* 120 quarter notes a minute */
    for (i = 0; i < 8; i++) {
        if (i == 4) { ev[n++] = 0; ev[n++] = 0; ev[n++] = 0x01000000UL | 250000UL; }     /* the second half twice as fast */
        ev[n++] = 0; ev[n++] = 0; ev[n++] = 0x40000000UL | 0x640090UL | ((DWORD)note[i] << 8);
        ev[n++] = 120; ev[n++] = 0; ev[n++] = 0x000080UL | ((DWORD)note[i] << 8);
    }
    memset(&b, 0, sizeof b); b.lpData = (LPSTR)ev; b.dwBufferLength = b.dwBytesRecorded = n * 4;
    want("prepare", midiOutPrepareHeader((HMIDIOUT)h, &b, sizeof b), 0, 0); want("midiStreamOut", midiStreamOut(h, &b, sizeof b), 0, 0); want("again", midiStreamOut(h, &b, sizeof b), MIDIERR_STILLPLAYING, MIDIERR_STILLPLAYING);
    Sleep(300); want("nothing sent before the start", g_pos, 0, 0);
    t = GetTickCount(); want("midiStreamRestart", midiStreamRestart(h), 0, 0);
    Sleep(1000); mt.wType = TIME_TICKS; midiStreamPosition(h, &mt, sizeof mt); want("position after a second (ticks)", mt.u.ticks, 225, 260);
    for (i = 0; i < 60 && !g_done; i++) Sleep(100);
    say("buffer back after %lu ms", GetTickCount() - t); want("MOM_DONE", g_done, 1, 1); want("position callbacks", g_pos, 8, 8);
    for (i = 0; i < 8 && i < g_pos; i++) { DWORD at = g_at[i] - t, should = i <= 4 ? 500UL * i : 2000 + 250UL * (i - 4); say("  note %d at %lu ms (%lu)", i + 1, at, should); if (at + 40 < should || at > should + 60) { say("    *** WRONG"); g_bad++; } }
    want("unprepare", midiOutUnprepareHeader((HMIDIOUT)h, &b, sizeof b), 0, 0); want("midiStreamClose", midiStreamClose(h), 0, 0);
}
int main(int argc, char **argv)
{
    int i, midi = 0; g_t0 = GetTickCount();
    for (i = 1; i < argc; i++) if (!strncmp(argv[i], "/log:", 5)) g_log = fopen(argv[i] + 5, "w"); else if (!strcmp(argv[i], "/midi")) midi = 1;
    mixers(); if (midi) stream();
    say(g_bad ? "MIXTEST %d WRONG" : "MIXTEST OK", g_bad);
    return g_bad != 0;
}
