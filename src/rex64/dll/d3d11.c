/*
 * RetroExtender - REX64: D3D11.DLL for x64 programs on 32-bit Windows: no device, said the
 * way Windows says it, so programs take their other way of drawing.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 */
#include "rex.h"
#define UNSUPPORTED ((HRESULT)0x887A0004L)
EXP HRESULT WINAPI D3D11CreateDevice(void *a, int t, HMODULE m, UINT f, const int *l, UINT n, UINT v, void **d, int *got, void **c) { if (d) *d = 0; if (c) *c = 0; if (got) *got = 0; return UNSUPPORTED; }
EXP HRESULT WINAPI D3D11CreateDeviceAndSwapChain(void *a, int t, HMODULE m, UINT f, const int *l, UINT n, UINT v, const void *sd, void **s, void **d, int *got, void **c) { if (s) *s = 0; return D3D11CreateDevice(a, t, m, f, l, n, v, d, got, c); }
EXP HRESULT WINAPI CreateDirect3D11DeviceFromDXGIDevice(void *d, void **o) { if (o) *o = 0; return UNSUPPORTED; }
EXP HRESULT WINAPI CreateDirect3D11SurfaceFromDXGISurface(void *d, void **o) { if (o) *o = 0; return UNSUPPORTED; }
int WINAPI DllMain(void *h, unsigned why, void *r) { return 1; }
