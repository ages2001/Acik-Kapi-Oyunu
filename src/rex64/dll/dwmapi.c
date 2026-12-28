/* RetroExtender - REX64: DWMAPI.DLL for x64 programs: there is no desktop composition
   by the Retro Driver Consortium (initial development: ages2001), GPL-2.0 */
#include "rex.h"
#define NOCOMP 0x80263001L
EXP HRESULT WINAPI DwmIsCompositionEnabled(BOOL *b) { if (!b) return E_INVALIDARG; *b = 0; return 0; }
EXP HRESULT WINAPI DwmSetWindowAttribute(HWND h, DWORD a, const void *p, DWORD n) { (void)h; (void)a; (void)p; (void)n; return NOCOMP; }
EXP HRESULT WINAPI DwmGetWindowAttribute(HWND h, DWORD a, void *p, DWORD n) { (void)h; (void)a; (void)p; (void)n; return NOCOMP; }
EXP HRESULT WINAPI DwmExtendFrameIntoClientArea(HWND h, const void *m) { (void)h; (void)m; return NOCOMP; }
EXP HRESULT WINAPI DwmEnableBlurBehindWindow(HWND h, const void *m) { (void)h; (void)m; return NOCOMP; }
EXP HRESULT WINAPI DwmFlush(void) { return NOCOMP; }
EXP BOOL WINAPI DwmDefWindowProc(HWND h, UINT m, WPARAM w, LPARAM l, LRESULT *r) { (void)h; (void)m; (void)w; (void)l; (void)r; return 0; }
int WINAPI DllMain(void *h, unsigned why, void *r) { (void)h; (void)why; (void)r; return 1; }
