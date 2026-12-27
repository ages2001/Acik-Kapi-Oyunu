/*
 * RetroExtender - REX64.EXE: windows: messages and window procedures.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 */
#include "r64.h"
u32 wnd_call(u64 fn, u32 *a) { u64 v[4]; v[0] = a[0]; v[1] = a[1]; v[2] = g64s(a[2]); v[3] = g64s(a[3]); return (u32)guest_call(fn, 4, v); }
