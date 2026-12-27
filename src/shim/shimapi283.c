/*
 * shimapi283.c - REXSHIM batch 283: the mixer functions of WINMM on Windows NT 3.1
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Windows NT 3.1's WINMM has the volumes of the devices (waveOutSetVolume,
 * midiOutSetVolume, auxSetVolume) and no mixer (it came with NT 3.5 and 95).
 * Media players and games of later years set their volume with mixerOpen,
 * mixerGetLineInfo, mixerGetLineControls and mixerSetControlDetails.
 *
 * What is made here is a mixer upon those volumes, one for each wave output
 * device that has one:
 *
 *     destination "Speakers"          volume, mute    of all the sources
 *         source "Wave"               volume, mute    waveOutSetVolume
 *         source "MIDI Synth"         volume, mute    midiOutSetVolume (first mixer, if a device has a volume)
 *         source "CD Audio", ...      volume, mute    auxSetVolume (first mixer, one for each such device)
 *
 * The device gets source times speakers, or nothing while one of the two is
 * mute.  If another program sets the device's own volume, that is the source's
 * new value.  The values are in memory shared by all programs, and every window
 * that opened the mixer with CALLBACK_WINDOW is told of a change
 * (MM_MIXM_CONTROL_CHANGE), whichever program made it.
 */
#include <windows.h>
#include <mmsystem.h>
#include "rex.h"
#include "shimhost.h"
#define REXAPI

#ifndef MIXER_OBJECTF_HANDLE
#define MIXER_OBJECTF_HANDLE   0x80000000L
#endif
#define SRC283  10                              /* sources of one mixer at most */
#define DEV283  8
#define CB283   32
#define HND283  0x4D580000UL                    /* the handles: "MX" and a number */
#define DST283  0xFFFF0000UL                    /* line of the destination, as Windows' drivers number it */

enum { K_WAVE, K_MIDI, K_AUX };
typedef struct { BYTE kind, stereo; WORD id; DWORD type; WCHAR name[MIXER_LONG_NAME_CHARS]; } S283;
typedef struct { UINT wave; int n; WAVEOUTCAPSW caps; S283 s[SRC283]; } M283;
static M283 g_m[DEV283]; static int g_n = -1;

typedef struct { DWORD master[2], part[SRC283][2], last[SRC283]; BYTE mute, pmute[SRC283], known[SRC283]; } V283;
typedef struct { V283 v[DEV283]; struct { DWORD w, h; } cb[CB283]; } SH283;
static SH283 *g_sh; static HANDLE g_mx;
static struct { BYTE used, dev; } g_open[CB283];

static FARPROC wm283(const char *n) { static HMODULE m; if (!m) m = LoadLibraryA("WINMM.DLL"); return m ? GetProcAddress(m, n) : NULL; }
typedef UINT (WINAPI *PN)(void); typedef MMRESULT (WINAPI *PC)(UINT, void *, UINT); typedef MMRESULT (WINAPI *PG)(UINT, DWORD *); typedef MMRESULT (WINAPI *PS)(UINT, DWORD);
static UINT num283(const char *n) { PN p = (PN)wm283(n); return p ? p() : 0; }

static void copy283(WCHAR *d, const WCHAR *s, int cap) { int i; for (i = 0; i < cap - 1 && s[i]; i++) d[i] = s[i]; d[i] = 0; }
static void name283(char *d, const WCHAR *s, int cap) { d[0] = 0; if (!WideCharToMultiByte(CP_ACP, 0, s, -1, d, cap, NULL, NULL)) d[cap - 1] = 0; }
static void add283(M283 *m, int kind, UINT id, DWORD type, int stereo, const WCHAR *name)
{
    S283 *s; if (m->n >= SRC283) return;
    s = &m->s[m->n++]; s->kind = (BYTE)kind; s->id = (WORD)id; s->type = type; s->stereo = (BYTE)(stereo != 0); copy283(s->name, name, MIXER_LONG_NAME_CHARS);
}
static void lock283(void) { if (g_mx) WaitForSingleObject(g_mx, 5000); }
static void unlock283(void) { if (g_mx) ReleaseMutex(g_mx); }

/* the devices, once per process; the values, once per system */
static void init283(void)
{
    static LONG once; UINT i, n; int k; PC wc, xc, mc; HANDLE f; SH283 *sh; M283 *m;
    if (g_n >= 0) return;
    if (InterlockedExchange(&once, 1)) { for (k = 0; k < 500 && g_n < 0; k++) Sleep(10); return; }
    wc = (PC)wm283("waveOutGetDevCapsW"); mc = (PC)wm283("midiOutGetDevCapsW"); xc = (PC)wm283("auxGetDevCapsW");
    n = num283("waveOutGetNumDevs");
    for (i = 0, k = 0; wc && i < n && k < DEV283; i++) {
        m = &g_m[k];
        if (wc(i, &m->caps, sizeof m->caps) || !(m->caps.dwSupport & WAVECAPS_VOLUME)) continue;
        m->wave = i; m->n = 0;
        add283(m, K_WAVE, i, MIXERLINE_COMPONENTTYPE_SRC_WAVEOUT, (m->caps.dwSupport & WAVECAPS_LRVOLUME) != 0, L"Wave");
        k++;
    }
    if (k) {
        UINT c; m = &g_m[0];
        for (c = num283("midiOutGetNumDevs"), i = 0; mc && i < c; i++) {
            MIDIOUTCAPSW a; if (mc(i, &a, sizeof a) || !(a.dwSupport & MIDICAPS_VOLUME)) continue;
            add283(m, K_MIDI, i, MIXERLINE_COMPONENTTYPE_SRC_SYNTHESIZER, (a.dwSupport & MIDICAPS_LRVOLUME) != 0, L"MIDI Synth"); break;
        }
        for (c = num283("auxGetNumDevs"), i = 0; xc && i < c; i++) {
            AUXCAPSW a; if (xc(i, &a, sizeof a) || !(a.dwSupport & AUXCAPS_VOLUME)) continue;
            if (a.wTechnology == AUXCAPS_CDAUDIO) add283(m, K_AUX, i, MIXERLINE_COMPONENTTYPE_SRC_COMPACTDISC, (a.dwSupport & AUXCAPS_LRVOLUME) != 0, L"CD Audio");
            else add283(m, K_AUX, i, MIXERLINE_COMPONENTTYPE_SRC_AUXILIARY, (a.dwSupport & AUXCAPS_LRVOLUME) != 0, a.szPname[0] ? a.szPname : L"Auxiliary");
        }
    }
    g_mx = CreateMutexA(NULL, FALSE, "RetroExtenderMixerLock"); lock283();
    f = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, sizeof(SH283), "RetroExtenderMixer");
    n = GetLastError() == ERROR_ALREADY_EXISTS;
    sh = f ? (SH283 *)MapViewOfFile(f, FILE_MAP_WRITE, 0, 0, 0) : NULL;
    if (!sh) { sh = (SH283 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *sh); n = 0; }
    if (sh && !n) for (i = 0; i < DEV283; i++) sh->v[i].master[0] = sh->v[i].master[1] = 0xFFFF;
    g_sh = sh; unlock283();
    g_n = sh ? k : 0;
}

static int hwget283(const S283 *s, DWORD *v)
{
    PG p = (PG)wm283(s->kind == K_WAVE ? "waveOutGetVolume" : s->kind == K_MIDI ? "midiOutGetVolume" : "auxGetVolume");
    if (!p || p(s->id, v)) return 0;
    if (!s->stereo) *v = MAKELONG(LOWORD(*v), LOWORD(*v));
    return 1;
}
static DWORD mul283(DWORD a, DWORD b) { return (a * b + 0x7FFF) / 0xFFFF; }
/* a source's volume, if somebody has set the device's in the meantime */
static void read283(int d, int k)
{
    V283 *v = &g_sh->v[d]; DWORD h; int c;
    if (!hwget283(&g_m[d].s[k], &h) || (v->known[k] && h == v->last[k])) return;
    if (!(v->known[k] && (v->mute || v->pmute[k]) && !h)) for (c = 0; c < 2; c++) {
        DWORD x = c ? HIWORD(h) : LOWORD(h), m = v->master[c];
        if (v->known[k] && x == (c ? HIWORD(v->last[k]) : LOWORD(v->last[k]))) continue;
        if (x >= m) { v->master[c] = v->known[k] ? x : m; v->part[k][c] = 0xFFFF; if (!v->known[k]) v->part[k][c] = m ? 0xFFFF : 0; }
        else v->part[k][c] = (x * 0xFFFF) / m;
        if (x) v->pmute[k] = v->mute = 0;
    }
    v->last[k] = h; v->known[k] = 1;
}
static void write283(int d, int k)
{
    V283 *v = &g_sh->v[d]; const S283 *s = &g_m[d].s[k]; DWORD l = 0, r = 0;
    PS p = (PS)wm283(s->kind == K_WAVE ? "waveOutSetVolume" : s->kind == K_MIDI ? "midiOutSetVolume" : "auxSetVolume");
    if (!v->mute && !v->pmute[k]) { l = mul283(v->part[k][0], v->master[0]); r = mul283(v->part[k][1], v->master[1]); }
    if (p) p(s->id, MAKELONG(l, r));
    if (hwget283(s, &l)) { v->last[k] = l; v->known[k] = 1; }                      /* (the driver may round) */
}

/* what the caller means: a number, a handle of ours, a wave handle, ... -> a mixer */
static MMRESULT dev283(HMIXEROBJ o, DWORD fl, int *d)
{
    UINT id = (UINT)(UINT_PTR)o; int i; DWORD kind = fl & 0xF0000000UL;
    init283();
    if (!g_n) return MMSYSERR_NODRIVER;
    if ((id & 0xFFFF0000UL) == HND283 && (kind == 0 || kind == MIXER_OBJECTF_HANDLE)) {      /* (a handle is taken without its flag, too: Windows does) */
        id &= 0xFFFF; if (id >= CB283 || !g_open[id].used) return MMSYSERR_INVALHANDLE;
        *d = g_open[id].dev; return MMSYSERR_NOERROR;
    }
    switch (kind) {
    case MIXER_OBJECTF_MIXER: if (id >= (UINT)g_n) return MMSYSERR_BADDEVICEID; *d = (int)id; return MMSYSERR_NOERROR;
    case MIXER_OBJECTF_HANDLE: return MMSYSERR_INVALHANDLE;
    case MIXER_OBJECTF_HWAVEOUT: {
        MMRESULT (WINAPI *p)(HWAVEOUT, UINT *) = (MMRESULT (WINAPI *)(HWAVEOUT, UINT *))wm283("waveOutGetID");
        if (!p || p((HWAVEOUT)(UINT_PTR)o, &id)) return MMSYSERR_INVALHANDLE; }
        /* fall through */
    case MIXER_OBJECTF_WAVEOUT:
        if (id == WAVE_MAPPER) { *d = 0; return MMSYSERR_NOERROR; }
        for (i = 0; i < g_n; i++) if (g_m[i].wave == id) { *d = i; return MMSYSERR_NOERROR; }
        return id < num283("waveOutGetNumDevs") ? MMSYSERR_NODRIVER : MMSYSERR_BADDEVICEID;
    case MIXER_OBJECTF_WAVEIN: case MIXER_OBJECTF_HWAVEIN: case MIXER_OBJECTF_MIDIOUT: case MIXER_OBJECTF_HMIDIOUT: case MIXER_OBJECTF_MIDIIN: case MIXER_OBJECTF_HMIDIIN: case MIXER_OBJECTF_AUX:
        *d = 0; return MMSYSERR_NOERROR;
    }
    return MMSYSERR_INVALFLAG;
}

REXAPI UINT WINAPI rex_mixerGetNumDevs(void) { init283(); return (UINT)g_n; }
static MMRESULT caps283(UINT_PTR id, MIXERCAPSW *c)
{
    int d; MMRESULT r = dev283((HMIXEROBJ)id, 0, &d); if (r) return r == MMSYSERR_NODRIVER ? MMSYSERR_BADDEVICEID : r;
    memset(c, 0, sizeof *c); c->wMid = g_m[d].caps.wMid; c->wPid = g_m[d].caps.wPid; c->vDriverVersion = g_m[d].caps.vDriverVersion;
    copy283(c->szPname, g_m[d].caps.szPname, MAXPNAMELEN); c->cDestinations = 1;
    return MMSYSERR_NOERROR;
}
REXAPI MMRESULT WINAPI rex_mixerGetDevCapsW(UINT_PTR id, LPMIXERCAPSW out, UINT cb)
{
    MIXERCAPSW c; MMRESULT r; if (!out) return MMSYSERR_INVALPARAM;
    r = caps283(id, &c); if (!r) memcpy(out, &c, cb < sizeof c ? cb : sizeof c);
    return r;
}
REXAPI MMRESULT WINAPI rex_mixerGetDevCapsA(UINT_PTR id, LPMIXERCAPSA out, UINT cb)
{
    MIXERCAPSW c; MIXERCAPSA a; MMRESULT r; if (!out) return MMSYSERR_INVALPARAM;
    r = caps283(id, &c); if (r) return r;
    memset(&a, 0, sizeof a); a.wMid = c.wMid; a.wPid = c.wPid; a.vDriverVersion = c.vDriverVersion; a.cDestinations = 1; name283(a.szPname, c.szPname, MAXPNAMELEN);
    memcpy(out, &a, cb < sizeof a ? cb : sizeof a);
    return r;
}

REXAPI MMRESULT WINAPI rex_mixerOpen(LPHMIXER out, UINT id, DWORD_PTR cb, DWORD_PTR inst, DWORD fl)
{
    int d, i, k; MMRESULT r = dev283((HMIXEROBJ)(UINT_PTR)id, fl & 0xF0000000UL, &d);
    (void)inst;
    if (r) return r == MMSYSERR_NODRIVER ? MMSYSERR_BADDEVICEID : r;
    if ((fl & CALLBACK_TYPEMASK) != CALLBACK_NULL && (fl & CALLBACK_TYPEMASK) != CALLBACK_WINDOW) return MMSYSERR_INVALFLAG;
    if ((fl & CALLBACK_TYPEMASK) == CALLBACK_WINDOW && cb && !IsWindow((HWND)cb)) return MMSYSERR_INVALPARAM;
    if (!out) return MMSYSERR_INVALPARAM;
    lock283();
    for (i = 0; i < CB283 && g_open[i].used; i++) {}
    if (i < CB283) {
        g_open[i].used = 1; g_open[i].dev = (BYTE)d; *out = (HMIXER)(UINT_PTR)(HND283 | (DWORD)i);
        if ((fl & CALLBACK_TYPEMASK) == CALLBACK_WINDOW && cb) for (k = 0; k < CB283; k++)
            if (!g_sh->cb[k].w || !IsWindow((HWND)(UINT_PTR)g_sh->cb[k].w)) { g_sh->cb[k].w = (DWORD)cb; g_sh->cb[k].h = HND283 | (DWORD)i; break; }
    }
    unlock283();
    return i < CB283 ? MMSYSERR_NOERROR : MMSYSERR_ALLOCATED;
}
REXAPI MMRESULT WINAPI rex_mixerClose(HMIXER h)
{
    DWORD v = (DWORD)(UINT_PTR)h, i = v & 0xFFFF, pid; int k;
    if ((v & 0xFFFF0000UL) != HND283 || i >= CB283 || !g_open[i].used) return MMSYSERR_INVALHANDLE;
    lock283(); g_open[i].used = 0;
    for (k = 0; k < CB283; k++) if (g_sh->cb[k].w && g_sh->cb[k].h == v) {
        pid = 0; GetWindowThreadProcessId((HWND)(UINT_PTR)g_sh->cb[k].w, &pid);
        if (!pid || pid == GetCurrentProcessId()) g_sh->cb[k].w = 0;
    }
    unlock283();
    return MMSYSERR_NOERROR;
}
REXAPI MMRESULT WINAPI rex_mixerGetID(HMIXEROBJ o, UINT *id, DWORD fl)
{
    int d; MMRESULT r; if (!id) return MMSYSERR_INVALPARAM;
    r = dev283(o, fl, &d); if (!r) *id = (UINT)d; else *id = (UINT)-1;
    return r;
}
REXAPI DWORD WINAPI rex_mixerMessage(HMIXER h, UINT msg, DWORD_PTR a, DWORD_PTR b) { (void)h; (void)msg; (void)a; (void)b; return MMSYSERR_NOTSUPPORTED; }

/* lines: k = -1 the speakers, else a source */
static void line283(int d, int k, MIXERLINEW *l)
{
    const M283 *m = &g_m[d]; DWORD user = l->dwUser;
    memset(l, 0, sizeof *l); l->cbStruct = sizeof *l; l->dwUser = user;
    l->fdwLine = MIXERLINE_LINEF_ACTIVE | (k >= 0 ? MIXERLINE_LINEF_SOURCE : 0);
    l->dwLineID = k < 0 ? DST283 : (DWORD)MAKELONG(0, k); l->dwSource = k < 0 ? 0 : (DWORD)k;
    l->dwComponentType = k < 0 ? MIXERLINE_COMPONENTTYPE_DST_SPEAKERS : m->s[k].type;
    l->cChannels = m->s[k < 0 ? 0 : k].stereo ? 2 : 1; l->cConnections = k < 0 ? (DWORD)m->n : 0; l->cControls = 2;
    copy283(l->szName, k < 0 ? L"Speakers" : m->s[k].name, MIXER_LONG_NAME_CHARS); copy283(l->szShortName, l->szName, MIXER_SHORT_NAME_CHARS);
    l->Target.dwType = k < 0 || m->s[k].kind == K_WAVE ? MIXERLINE_TARGETTYPE_WAVEOUT : m->s[k].kind == K_MIDI ? MIXERLINE_TARGETTYPE_MIDIOUT : MIXERLINE_TARGETTYPE_AUX;
    l->Target.dwDeviceID = k < 0 ? m->wave : m->s[k].id;
    l->Target.wMid = m->caps.wMid; l->Target.wPid = m->caps.wPid; l->Target.vDriverVersion = m->caps.vDriverVersion; copy283(l->Target.szPname, m->caps.szPname, MAXPNAMELEN);
}
static MMRESULT find283(HMIXEROBJ o, DWORD fl, DWORD dst, DWORD src, DWORD id, DWORD comp, DWORD target, int *d, int *k)
{
    MMRESULT r = dev283(o, fl, d); int i; const M283 *m; if (r) return r;
    m = &g_m[*d]; *k = -1;
    switch (fl & 0x0F) {
    case MIXER_GETLINEINFOF_DESTINATION: return dst ? MIXERR_INVALLINE : MMSYSERR_NOERROR;
    case MIXER_GETLINEINFOF_SOURCE: if (dst || src >= (DWORD)m->n) return MIXERR_INVALLINE; *k = (int)src; return MMSYSERR_NOERROR;
    case MIXER_GETLINEINFOF_LINEID: if (id == DST283) return MMSYSERR_NOERROR; if (LOWORD(id) || HIWORD(id) >= (WORD)m->n) return MIXERR_INVALLINE; *k = HIWORD(id); return MMSYSERR_NOERROR;
    case MIXER_GETLINEINFOF_COMPONENTTYPE:
        if (comp == MIXERLINE_COMPONENTTYPE_DST_SPEAKERS) return MMSYSERR_NOERROR;
        for (i = 0; i < m->n; i++) if (m->s[i].type == comp) { *k = i; return MMSYSERR_NOERROR; }
        return MIXERR_INVALLINE;
    case MIXER_GETLINEINFOF_TARGETTYPE:
        if (target < MIXERLINE_TARGETTYPE_WAVEOUT || target > MIXERLINE_TARGETTYPE_AUX) return MMSYSERR_INVALPARAM;
        for (i = 0; i < m->n; i++) if ((m->s[i].kind == K_WAVE ? MIXERLINE_TARGETTYPE_WAVEOUT : m->s[i].kind == K_MIDI ? MIXERLINE_TARGETTYPE_MIDIOUT : MIXERLINE_TARGETTYPE_AUX) == target) { *k = i; return MMSYSERR_NOERROR; }
        return MIXERR_INVALLINE;
    }
    return MMSYSERR_INVALFLAG;
}
REXAPI MMRESULT WINAPI rex_mixerGetLineInfoW(HMIXEROBJ o, LPMIXERLINEW l, DWORD fl)
{
    int d, k; MMRESULT r;
    if (!l || l->cbStruct < sizeof *l) return MMSYSERR_INVALPARAM;
    r = find283(o, fl, l->dwDestination, l->dwSource, l->dwLineID, l->dwComponentType, l->Target.dwType, &d, &k);
    if (!r) line283(d, k, l);
    return r;
}
REXAPI MMRESULT WINAPI rex_mixerGetLineInfoA(HMIXEROBJ o, LPMIXERLINEA l, DWORD fl)
{
    int d, k; MMRESULT r; MIXERLINEW w;
    if (!l || l->cbStruct < sizeof *l) return MMSYSERR_INVALPARAM;
    r = find283(o, fl, l->dwDestination, l->dwSource, l->dwLineID, l->dwComponentType, l->Target.dwType, &d, &k); if (r) return r;
    w.dwUser = l->dwUser; line283(d, k, &w);
    l->dwDestination = w.dwDestination; l->dwSource = w.dwSource; l->dwLineID = w.dwLineID; l->fdwLine = w.fdwLine; l->dwUser = w.dwUser; l->dwComponentType = w.dwComponentType;
    l->cChannels = w.cChannels; l->cConnections = w.cConnections; l->cControls = w.cControls;
    name283(l->szShortName, w.szShortName, MIXER_SHORT_NAME_CHARS); name283(l->szName, w.szName, MIXER_LONG_NAME_CHARS);
    l->Target.dwType = w.Target.dwType; l->Target.dwDeviceID = w.Target.dwDeviceID; l->Target.wMid = w.Target.wMid; l->Target.wPid = w.Target.wPid; l->Target.vDriverVersion = w.Target.vDriverVersion;
    name283(l->Target.szPname, w.Target.szPname, MAXPNAMELEN);
    return r;
}

/* controls: (source + 2) * 16 + 0 volume / + 1 mute; the speakers' 16 and 17 */
#define ID283(k, mute) ((DWORD)(((k) + 2) * 16 + ((mute) ? 1 : 0)))
static void ctl283(int k, int mute, MIXERCONTROLW *c)
{
    memset(c, 0, sizeof *c); c->cbStruct = sizeof *c; c->dwControlID = ID283(k, mute);
    c->dwControlType = mute ? MIXERCONTROL_CONTROLTYPE_MUTE : MIXERCONTROL_CONTROLTYPE_VOLUME; c->fdwControl = mute ? MIXERCONTROL_CONTROLF_UNIFORM : 0;
    copy283(c->szShortName, mute ? L"Mute" : L"Volume", MIXER_SHORT_NAME_CHARS); copy283(c->szName, mute ? L"Mute" : L"Volume", MIXER_LONG_NAME_CHARS);
    c->Bounds.dwMaximum = mute ? 1 : 0xFFFF; c->Metrics.cSteps = mute ? 0 : 192;
}
static MMRESULT ctls283(HMIXEROBJ o, DWORD *line, DWORD want, DWORD n, DWORD fl, int *k, int *first, int *last)
{
    int d; MMRESULT r; DWORD q = fl & 0x0F;
    if (q == MIXER_GETLINECONTROLSF_ONEBYID) {
        r = dev283(o, fl, &d); if (r) return r;
        *k = (int)(want / 16) - 2; if (want < 16 || *k >= g_m[d].n || (want & 15) > 1) return MIXERR_INVALCONTROL;
        *first = *last = (int)(want & 15); *line = *k < 0 ? DST283 : (DWORD)MAKELONG(0, *k); return MMSYSERR_NOERROR;
    }
    if (q != MIXER_GETLINECONTROLSF_ALL && q != MIXER_GETLINECONTROLSF_ONEBYTYPE) return MMSYSERR_INVALFLAG;
    r = find283(o, (fl & 0xF0000000UL) | MIXER_GETLINEINFOF_LINEID, 0, 0, *line, 0, 0, &d, k); if (r) return r;
    if (q == MIXER_GETLINECONTROLSF_ALL) { if (n != 2) return MMSYSERR_INVALPARAM; *first = 0; *last = 1; return MMSYSERR_NOERROR; }
    if (want == MIXERCONTROL_CONTROLTYPE_VOLUME) *first = *last = 0; else if (want == MIXERCONTROL_CONTROLTYPE_MUTE) *first = *last = 1; else return MIXERR_INVALCONTROL;
    return MMSYSERR_NOERROR;
}
REXAPI MMRESULT WINAPI rex_mixerGetLineControlsW(HMIXEROBJ o, LPMIXERLINECONTROLSW c, DWORD fl)
{
    int k, a, b, i; MMRESULT r;
    if (!c || c->cbStruct < sizeof *c || !c->pamxctrl || c->cbmxctrl < sizeof(MIXERCONTROLW)) return MMSYSERR_INVALPARAM;
    r = ctls283(o, &c->dwLineID, c->dwControlID, c->cControls, fl, &k, &a, &b); if (r) return r;
    for (i = a; i <= b; i++) ctl283(k, i, (MIXERCONTROLW *)((BYTE *)c->pamxctrl + (i - a) * c->cbmxctrl));
    if (a == b) c->cControls = 1;
    return r;
}
REXAPI MMRESULT WINAPI rex_mixerGetLineControlsA(HMIXEROBJ o, LPMIXERLINECONTROLSA c, DWORD fl)
{
    int k, a, b, i; MMRESULT r; MIXERCONTROLW w;
    if (!c || c->cbStruct < sizeof *c || !c->pamxctrl || c->cbmxctrl < sizeof(MIXERCONTROLA)) return MMSYSERR_INVALPARAM;
    r = ctls283(o, &c->dwLineID, c->dwControlID, c->cControls, fl, &k, &a, &b); if (r) return r;
    for (i = a; i <= b; i++) {
        MIXERCONTROLA *x = (MIXERCONTROLA *)((BYTE *)c->pamxctrl + (i - a) * c->cbmxctrl);
        ctl283(k, i, &w); memset(x, 0, sizeof *x); x->cbStruct = sizeof *x; x->dwControlID = w.dwControlID; x->dwControlType = w.dwControlType; x->fdwControl = w.fdwControl;
        name283(x->szShortName, w.szShortName, MIXER_SHORT_NAME_CHARS); name283(x->szName, w.szName, MIXER_LONG_NAME_CHARS);
        x->Bounds.dwMaximum = w.Bounds.dwMaximum; x->Metrics.cSteps = w.Metrics.cSteps;
    }
    if (a == b) c->cControls = 1;
    return r;
}

/* the values */
static MMRESULT det283(HMIXEROBJ o, LPMIXERCONTROLDETAILS c, DWORD fl, int *d, int *k, int *mute, int *ch)
{
    MMRESULT r; int st;
    if (!c || c->cbStruct < sizeof *c || !c->paDetails) return MMSYSERR_INVALPARAM;
    r = dev283(o, fl, d); if (r) return r;
    if (fl & 0x0F) return MMSYSERR_NOTSUPPORTED;                                   /* (lists of names: none of these has one) */
    *k = (int)(c->dwControlID / 16) - 2; *mute = (int)(c->dwControlID & 15);
    if (c->dwControlID < 16 || *k >= g_m[*d].n || *mute > 1) return MIXERR_INVALCONTROL;
    st = g_m[*d].s[*k < 0 ? 0 : *k].stereo ? 2 : 1;
    if (c->cbDetails < sizeof(DWORD) || c->cMultipleItems || c->cChannels < 1 || c->cChannels > (DWORD)(*mute ? 1 : st)) return MMSYSERR_INVALPARAM;
    *ch = (int)c->cChannels;
    return MMSYSERR_NOERROR;
}
static MMRESULT get283(HMIXEROBJ o, LPMIXERCONTROLDETAILS c, DWORD fl)
{
    int d, k, mute, ch; V283 *v; DWORD *x; MMRESULT r = det283(o, c, fl, &d, &k, &mute, &ch); if (r) return r;
    v = &g_sh->v[d]; x = (DWORD *)c->paDetails;
    lock283(); read283(d, k < 0 ? 0 : k);
    if (mute) x[0] = k < 0 ? v->mute : v->pmute[k];
    else {
        const DWORD *s = k < 0 ? v->master : v->part[k];
        if (ch == 1) x[0] = s[0] > s[1] ? s[0] : s[1];
        else { x[0] = s[0]; *(DWORD *)((BYTE *)x + c->cbDetails) = s[1]; }
    }
    unlock283();
    return r;
}
REXAPI MMRESULT WINAPI rex_mixerGetControlDetailsW(HMIXEROBJ o, LPMIXERCONTROLDETAILS c, DWORD fl) { return get283(o, c, fl); }
REXAPI MMRESULT WINAPI rex_mixerGetControlDetailsA(HMIXEROBJ o, LPMIXERCONTROLDETAILS c, DWORD fl) { return get283(o, c, fl); }
REXAPI MMRESULT WINAPI rex_mixerSetControlDetails(HMIXEROBJ o, LPMIXERCONTROLDETAILS c, DWORD fl)
{
    int d, k, mute, ch, i; V283 *v; const DWORD *x; DWORD a, b; MMRESULT r = det283(o, c, fl, &d, &k, &mute, &ch); if (r) return r;
    v = &g_sh->v[d]; x = (const DWORD *)c->paDetails; a = x[0]; b = ch == 2 ? *(const DWORD *)((const BYTE *)x + c->cbDetails) : a;
    if (!mute && (a > 0xFFFF || b > 0xFFFF)) return MMSYSERR_INVALPARAM;
    lock283();
    for (i = 0; i < g_m[d].n; i++) if (k < 0 || k == i) read283(d, i);
    if (mute) { if (k < 0) v->mute = (BYTE)(a != 0); else v->pmute[k] = (BYTE)(a != 0); }
    else { DWORD *s = k < 0 ? v->master : v->part[k]; s[0] = a; s[1] = b; }
    for (i = 0; i < g_m[d].n; i++) if (k < 0 || k == i) write283(d, i);
    for (i = 0; i < CB283; i++) if (g_sh->cb[i].w) {
        if (IsWindow((HWND)(UINT_PTR)g_sh->cb[i].w)) PostMessageA((HWND)(UINT_PTR)g_sh->cb[i].w, MM_MIXM_CONTROL_CHANGE, (WPARAM)g_sh->cb[i].h, (LPARAM)c->dwControlID);
        else g_sh->cb[i].w = 0;
    }
    unlock283();
    return r;
}
