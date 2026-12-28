/*
 * RetroExtender - REX64: DXGI.DLL for x64 programs on 32-bit Windows: every Windows
 * since Vista has it, so programs of today ask for it again and again (Firefox at every picture); here it says that there is no such adapter.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 */
#include "rex.h"
#define UNSUPPORTED ((HRESULT)0x887A0004L)                       /* DXGI_ERROR_UNSUPPORTED */
EXP HRESULT WINAPI CreateDXGIFactory(const GUID *g, void **o) { if (!o) return (HRESULT)0x887A0001L; *o = 0; return UNSUPPORTED; }
EXP HRESULT WINAPI CreateDXGIFactory1(const GUID *g, void **o) { return CreateDXGIFactory(g, o); }
EXP HRESULT WINAPI CreateDXGIFactory2(UINT f, const GUID *g, void **o) { return CreateDXGIFactory(g, o); }
EXP HRESULT WINAPI DXGIGetDebugInterface1(UINT f, const GUID *g, void **o) { if (o) *o = 0; return E_NOINTERFACE; }
EXP HRESULT WINAPI DXGIDeclareAdapterRemovalSupport(void) { return UNSUPPORTED; }
int WINAPI DllMain(void *h, unsigned why, void *r) { return 1; }
