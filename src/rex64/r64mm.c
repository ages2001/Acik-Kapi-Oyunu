/*
 * RetroExtender - REX64.EXE: sound of WINMM.DLL for x64 programs.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 *
 * WAVEHDR and MIDIHDR have pointers in them and belong to the driver between
 * "write" and "done", so each header of the program has a 32-bit one beside
 * it.  Devices are always opened with a function of ours: it brings what the
 * driver has written back into the program's header, before the program hears
 * of it - by message, event or call, whichever it has asked for.
 */
#include "r64.h"

typedef struct WH { u32 h[16]; u32 g; } WH;                     /* the 32-bit header, where the program's is */
typedef struct WO { u32 type; u64 cb, inst; } WO;
static void *mm(const char *n) { static HMODULE h; void *p; if (!h) h = LoadLibraryA("WINMM.DLL"); p = h ? (void*)GetProcAddress(h, n) : 0; if (!p) trace("WINMM!%s: not there on this Windows", n); return p; }
static void CALLBACK heard(u32 h, u32 m, WO *o, u32 a, u32 b)
{
    if (m == 0x3BD || m == 0x3C0 || m == 0x3C9 || m == 0x3C4 || m == 0x3C6) { WH *w = (WH*)a; if (w && !IsBadReadPtr(w, sizeof *w) && w->g) { u8 *g = (u8*)w->g; *(u32*)(g + 12) = w->h[2]; __sync_synchronize(); *(volatile u32*)(g + 24) = w->h[4]; a = w->g; } }
    switch (o->type) {
    case 0x10000: PostMessageA((HWND)(u32)o->cb, m, h, a); break;
    case 0x20000: PostThreadMessageA((u32)o->cb, m, h, a); break;
    case 0x30000: { u64 v[5]; v[0] = h; v[1] = m; v[2] = o->inst; v[3] = a; v[4] = b; guest_call(o->cb, 5, v); break; }
    case 0x50000: SetEvent((HANDLE)(u32)o->cb); break;
    }
    if (m == 0x3BC || m == 0x3BF || m == 0x3C2 || m == 0x3C8) xfree(o);     /* closed: the last message */
}
/* (handle, device, [format,] callback, its data, flags) */
static void opened(CPU *c, const char *n, int wave)
{
    int k = wave ? 3 : 2; u32 fl = (u32)ARG(c, k + 2), h = 0, r; u64 *out = PA(u64, 0); WO *o; void *f = mm(n); if (!f) { RET(6); return; }        /* MMSYSERR_NODRIVER */
    if (wave && (fl & 1)) { RET(((u32 (WINAPI*)(u32*, u32, void*, u32, u32, u32))f)(0, A32(1), PA(void, 2), 0, 0, fl)); return; }               /* only a question */
    if (!out) { RET(11); return; } if (!(o = xalloc(sizeof *o))) { RET(7); return; } o->type = fl & 0x70000; o->cb = ARG(c, k); o->inst = ARG(c, k + 1); fl = (fl & ~0x70000u) | 0x30000;
    r = wave ? ((u32 (WINAPI*)(u32*, u32, void*, void*, void*, u32))f)(&h, A32(1), PA(void, 2), (void*)heard, o, fl) : ((u32 (WINAPI*)(u32*, u32, void*, void*, u32))f)(&h, A32(1), (void*)heard, o, fl);
    if (r) { xfree(o); if (r64_trace) trace("%s: %x", n, r); } else *out = h; RET(r);
}
SYS(waveOutOpen) { opened(c, "waveOutOpen", 1); }
SYS(waveInOpen) { opened(c, "waveInOpen", 1); }
SYS(midiOutOpen) { opened(c, "midiOutOpen", 0); }
SYS(midiInOpen) { opened(c, "midiInOpen", 0); }
/* what: 0 prepare, 1 hand to the driver, 2 done with it */
static void hdr(CPU *c, const char *n, int midi, int what)
{
    u8 *g = PA(u8, 1); u32 r, z = midi ? 64 : 32; WH *w; u32 (WINAPI *f)(u32, void*, u32) = mm(n); if (!f) { RET(6); return; } if (!g || (u32)ARG(c, 2) < (midi ? 48u : 48u)) { RET(11); return; }
    w = (WH*)*(u32*)(g + 40); if (what) { if (*(u32*)(g + 44) != 0x36345257 || !w) { RET(what == 1 ? 34 : 0); return; } }      /* WAVERR_UNPREPARED */
    else if (!(w = xalloc(sizeof *w))) { RET(7); return; }
    xset(w->h, 0, sizeof w->h * (what == 0)); w->g = (u32)g; w->h[0] = h32(*(u64*)g); w->h[1] = *(u32*)(g + 8); w->h[2] = *(u32*)(g + 12); w->h[3] = *(u32*)(g + 16); w->h[4] = *(u32*)(g + 24); if (!midi) w->h[5] = *(u32*)(g + 28);
    r = f(A32(0), w->h, z); if (what != 1 || r) *(u32*)(g + 24) = w->h[4]; else if (!(w->h[4] & 1)) __sync_fetch_and_and((u32*)(g + 24), ~1u);     /* (WHDR_DONE may have come already) */
    if (!what && !r) { *(u32*)(g + 40) = (u32)w; *(u32*)(g + 44) = 0x36345257; } else if ((!what && r) || (what == 2 && !r)) { if (what) *(u64*)(g + 40) = 0; xfree(w); } RET(r);
}
SYS(waveOutPrepareHeader) { hdr(c, "waveOutPrepareHeader", 0, 0); }
SYS(waveOutWrite) { hdr(c, "waveOutWrite", 0, 1); }
SYS(waveOutUnprepareHeader) { hdr(c, "waveOutUnprepareHeader", 0, 2); }
SYS(waveInPrepareHeader) { hdr(c, "waveInPrepareHeader", 0, 0); }
SYS(waveInAddBuffer) { hdr(c, "waveInAddBuffer", 0, 1); }
SYS(waveInUnprepareHeader) { hdr(c, "waveInUnprepareHeader", 0, 2); }
SYS(midiOutPrepareHeader) { hdr(c, "midiOutPrepareHeader", 1, 0); }
SYS(midiOutLongMsg) { hdr(c, "midiOutLongMsg", 1, 1); }
SYS(midiOutUnprepareHeader) { hdr(c, "midiOutUnprepareHeader", 1, 2); }
SYS(midiInPrepareHeader) { hdr(c, "midiInPrepareHeader", 1, 0); }
SYS(midiInAddBuffer) { hdr(c, "midiInAddBuffer", 1, 1); }
SYS(midiInUnprepareHeader) { hdr(c, "midiInUnprepareHeader", 1, 2); }
