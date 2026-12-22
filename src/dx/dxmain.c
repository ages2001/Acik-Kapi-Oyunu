/*
 * dxmain.c - RetroExtender DirectX (REXDX.DLL): memory, trace, load and unload
 * by ages2001
 */
#define INITGUID
#include "rexdx.h"
#include <stdarg.h>
#include <objbase.h>
#include <initguid.h>
#include <d3d9.h>
#include "rexlegacy.h"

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
    if (why == DLL_PROCESS_ATTACH) { rx_inst = inst; rx_tracing = GetEnvironmentVariableA("REX_TRACE", g_file, MAX_PATH) > 0 && g_file[0]; }
    return TRUE;
}
