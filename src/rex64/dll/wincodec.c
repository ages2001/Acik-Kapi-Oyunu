/*
 * RetroExtender - REX64: WINDOWSCODECS.DLL for x64 programs on 32-bit Windows: the codecs are COM
 * servers, which 32-bit Windows cannot lend to 64-bit code.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 */
#include "rex.h"
EXP HRESULT WINAPI WICConvertBitmapSource(const GUID *f, void *src, void **out) { if (!out) return E_INVALIDARG; *out = 0; return E_NOTIMPL; }
EXP HRESULT WINAPI WICCreateImagingFactory_Proxy(UINT v, void **out) { if (!out) return E_INVALIDARG; *out = 0; return E_NOTIMPL; }
int WINAPI DllMain(void *h, unsigned why, void *r) { return 1; }
