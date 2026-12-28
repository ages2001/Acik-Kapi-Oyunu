/*
 * RetroExtender - REX64: D3D9.DLL for x64 programs on 32-bit Windows: Direct3D's objects are
 * COM servers of 32-bit code, which 64-bit code cannot call; there is none, and the program hears it.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 */
#include "rex.h"
EXP void *WINAPI Direct3DCreate9(UINT v) { return 0; }
EXP HRESULT WINAPI Direct3DCreate9Ex(UINT v, void **o) { if (o) *o = 0; return (HRESULT)0x8876086AL; }      /* D3DERR_NOTAVAILABLE */
EXP int WINAPI D3DPERF_BeginEvent(DWORD c, const WCHAR *n) { return -1; }
EXP int WINAPI D3DPERF_EndEvent(void) { return -1; }
EXP DWORD WINAPI D3DPERF_GetStatus(void) { return 0; }
EXP void WINAPI D3DPERF_SetMarker(DWORD c, const WCHAR *n) { }
EXP void WINAPI D3DPERF_SetOptions(DWORD o) { }
int WINAPI DllMain(void *h, unsigned why, void *r) { return 1; }
