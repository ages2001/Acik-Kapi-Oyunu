/*
 * shimapi124.c - REXSHIM batch 124: joyGetPosEx, and joyGetDevCaps with the larger structure of Windows 95, on Windows NT 3.x
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Windows NT 3.x knows a joystick with three axes and four buttons: a JOYCAPS
 * of 72 bytes and joyGetPos (joyGetPosEx came with NT 3.51).  Programs since
 * Windows 95 give joyGetDevCaps a structure of 404 bytes.  Read in the code of
 * NT 3.1 (WINMM 7688d490) and NT 3.51 (77fea7b9): the ANSI function copies as
 * many bytes as it is told, and behind the 72 lies whatever is on its stack -
 * whether there is a hat, a rudder or a throttle was chance.  Here the system
 * gets the structure it knows, and the rest says what such a stick has.
 */
#include <windows.h>
#include <mmsystem.h>
#include "rex.h"
#define REXAPI

static FARPROC wm124(const char *fn) { HMODULE m = GetModuleHandleA("WINMM.DLL"); if (!m) m = LoadLibraryA("WINMM.DLL"); return m ? GetProcAddress(m, fn) : NULL; }

#define CAPS124(NAME, T, OLD) \
REXAPI MMRESULT WINAPI rex_##NAME(UINT id, T *c, UINT cb) \
{ \
    typedef MMRESULT (WINAPI *P)(UINT, T *, UINT); static P p; T a; MMRESULT r; UINT i; \
    if (!c) return MMSYSERR_INVALPARAM; \
    if (!p && (p = (P)wm124(#NAME)) == NULL) return MMSYSERR_NODRIVER; \
    for (i = 0; i < sizeof a; i++) ((BYTE *)&a)[i] = 0; \
    r = p(id, &a, OLD); if (r) return r; \
    if (a.wZmax > a.wZmin) a.wCaps = JOYCAPS_HASZ; \
    a.wMaxAxes = 3; a.wNumAxes = a.wCaps ? 3 : 2; a.wMaxButtons = 4; \
    for (i = 0; i < cb; i++) ((BYTE *)c)[i] = i < sizeof a ? ((BYTE *)&a)[i] : 0; \
    return r; \
}
CAPS124(joyGetDevCapsA, JOYCAPSA, 72)
CAPS124(joyGetDevCapsW, JOYCAPSW, 104)

REXAPI MMRESULT WINAPI rex_joyGetPosEx(UINT id, JOYINFOEX *p)
{
    typedef MMRESULT (WINAPI *P)(UINT, JOYINFO *); static P pos; JOYINFO i; MMRESULT r; DWORD f, b;
    if (!p) return MMSYSERR_INVALPARAM;
    if (p->dwSize < sizeof *p) return JOYERR_PARMS;
    if (!pos && (pos = (P)wm124("joyGetPos")) == NULL) return MMSYSERR_NODRIVER;
    r = pos(id, &i); if (r) return r;
    f = p->dwFlags;
    if (f & JOY_RETURNX) p->dwXpos = i.wXpos;
    if (f & JOY_RETURNY) p->dwYpos = i.wYpos;
    if (f & JOY_RETURNZ) p->dwZpos = i.wZpos;
    if (f & JOY_RETURNR) p->dwRpos = 0;
    if (f & JOY_RETURNU) p->dwUpos = 0;
    if (f & JOY_RETURNV) p->dwVpos = 0;
    if (f & (JOY_RETURNPOV | JOY_RETURNPOVCTS)) p->dwPOV = 0xFFFF;                 /* no hat: its middle position */
    if (f & JOY_RETURNBUTTONS) { p->dwButtons = i.wButtons; p->dwButtonNumber = 0; for (b = i.wButtons; b; b &= b - 1) p->dwButtonNumber++; }
    return r;
}

/* (rexh_joy() in rexhost.h is the same test at install time) */
int rexsh_joy_override(const char *name)
{
    DWORD v = GetVersion();
    if (name[0] != 'j' || name[3] != 'G' || (v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3) return 0;
    return !rexl_ncmp(name, "joyGetDevCapsA") || !rexl_ncmp(name, "joyGetDevCapsW");
}
