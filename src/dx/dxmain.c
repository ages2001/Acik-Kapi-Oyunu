/*
 * dxmain.c - RetroExtender DirectX (REXDX.DLL): memory, trace, load and unload
 * by ages2001
 */
#define INITGUID
#include "rexdx.h"
#include "rexwide9.h"
#include <stdarg.h>
#include <objbase.h>
#include <initguid.h>
#include <d3d9.h>
#include "rexlegacy.h"

/* DirectDraw's: Open Watcom's libraries have none of them */
DEFINE_GUID(CLSID_DirectDraw, 0xD7B70EE0, 0x4340, 0x11CF, 0xB0, 0x63, 0x00, 0x20, 0xAF, 0xC2, 0xCD, 0x35);
DEFINE_GUID(CLSID_DirectDraw7, 0x3C305196, 0x50DB, 0x11D3, 0x9C, 0xFE, 0x00, 0xC0, 0x4F, 0xD9, 0x30, 0xC5);
DEFINE_GUID(CLSID_DirectDrawClipper, 0x593817A0, 0x7DB3, 0x11CF, 0xA2, 0xDE, 0x00, 0xAA, 0x00, 0xB9, 0x33, 0x56);
DEFINE_GUID(IID_IDirectDraw, 0x6C14DB80, 0xA733, 0x11CE, 0xA5, 0x21, 0x00, 0x20, 0xAF, 0x0B, 0xE5, 0x60);
DEFINE_GUID(IID_IDirectDraw2, 0xB3A6F3E0, 0x2B43, 0x11CF, 0xA2, 0xDE, 0x00, 0xAA, 0x00, 0xB9, 0x33, 0x56);
DEFINE_GUID(IID_IDirectDraw4, 0x9C59509A, 0x39BD, 0x11D1, 0x8C, 0x4A, 0x00, 0xC0, 0x4F, 0xD9, 0x30, 0xC5);
DEFINE_GUID(IID_IDirectDraw7, 0x15E65EC0, 0x3B9C, 0x11D2, 0xB9, 0x2F, 0x00, 0x60, 0x97, 0x97, 0xEA, 0x5B);
DEFINE_GUID(IID_IDirectDrawSurface, 0x6C14DB81, 0xA733, 0x11CE, 0xA5, 0x21, 0x00, 0x20, 0xAF, 0x0B, 0xE5, 0x60);
DEFINE_GUID(IID_IDirectDrawSurface2, 0x57805885, 0x6EEC, 0x11CF, 0x94, 0x41, 0xA8, 0x23, 0x03, 0xC1, 0x0E, 0x27);
DEFINE_GUID(IID_IDirectDrawSurface3, 0xDA044E00, 0x69B2, 0x11D0, 0xA1, 0xD5, 0x00, 0xAA, 0x00, 0xB8, 0xDF, 0xBB);
DEFINE_GUID(IID_IDirectDrawSurface4, 0x0B2B8630, 0xAD35, 0x11D0, 0x8E, 0xA6, 0x00, 0x60, 0x97, 0x97, 0xEA, 0x5B);
DEFINE_GUID(IID_IDirectDrawSurface7, 0x06675A80, 0x3B9B, 0x11D2, 0xB9, 0x2F, 0x00, 0x60, 0x97, 0x97, 0xEA, 0x5B);
DEFINE_GUID(IID_IDirectDrawPalette, 0x6C14DB84, 0xA733, 0x11CE, 0xA5, 0x21, 0x00, 0x20, 0xAF, 0x0B, 0xE5, 0x60);
DEFINE_GUID(IID_IDirectDrawClipper, 0x6C14DB85, 0xA733, 0x11CE, 0xA5, 0x21, 0x00, 0x20, 0xAF, 0x0B, 0xE5, 0x60);
DEFINE_GUID(IID_IDirectDrawGammaControl, 0x69C11C3E, 0xB46B, 0x11D1, 0xAD, 0x7A, 0x00, 0xC0, 0x4F, 0xC2, 0x9B, 0x4E);

HINSTANCE rx_inst; int rx_tracing;
static char g_file[MAX_PATH];

void *rx_alloc(DWORD n) { return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n ? n : 1); }
void rx_free(void *p) { if (p) HeapFree(GetProcessHeap(), 0, p); }
#if !defined(__WATCOMC__) && !defined(RX_F2I_INLINE)
int rx_f2i(double v) { int r; __asm__ __volatile__ ("fistpl %0" : "=m"(r) : "t"(v) : "st"); return r; }
#endif

/* REX_TRACE=<file>: lines beside REXCORE's */
void rx_log(const char *fmt, ...)
{
    char b[400]; va_list a; HANDLE h; DWORD w, e = GetLastError(); int n;
    if (!rx_tracing) return;
    n = wsprintfA(b, "[%lu pid %lu] REXDX ", GetTickCount(), GetCurrentProcessId());
    va_start(a, fmt); n += wvsprintfA(b + n, fmt, a); va_end(a);
    lstrcpyA(b + n, "\r\n");
    h = CreateFileA(g_file, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h != INVALID_HANDLE_VALUE) { SetFilePointer(h, 0, NULL, FILE_END); WriteFile(h, b, (DWORD)n + 2, &w, NULL); CloseHandle(h); }
    SetLastError(e);
}
double rx_now(void)
{
    static LARGE_INTEGER f; LARGE_INTEGER c;
    if (!f.QuadPart) QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&c);
    return f.QuadPart ? (double)c.QuadPart * 1000.0 / (double)f.QuadPart : (double)GetTickCount();
}
void rx_once(const char *what)
{
    static const char *seen[64]; static int n; int i;
    if (!rx_tracing) return;
    for (i = 0; i < n; i++) if (seen[i] == what) return;
    if (n < 64) seen[n++] = what;
    rx_log("not available: %s", what);
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD why, LPVOID r)
{
    (void)r;
    if (why == DLL_PROCESS_ATTACH) { rexw9_bind(inst); rx_inst = inst; rx_tracing = GetEnvironmentVariableA("REX_TRACE", g_file, MAX_PATH) > 0 && g_file[0]; if (rx_tracing) { rx_spy(rx_tabs_dd); rx_spy(rx_tabs_d3); rx_spy(rx_tabs_d8); rx_spy(rx_tabs_d9); rx_spy(rx_tabs_ds); rx_spy(rx_tabs_d3s); rx_spy(rx_tabs_di); rx_spy(rx_tabs_dp); } }
    return TRUE;
}
