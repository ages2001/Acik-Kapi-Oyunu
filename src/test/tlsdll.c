/*
 * tlsdll.c - RetroExtender probe: the DLL for TLSTEST.EXE
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * A DLL with thread-local storage and a TLS callback, which counts its calls.
 * Not built by build.sh (Open Watcom makes no TLS directory for a DLL):
 *
 *   i686-w64-mingw32-gcc -Os -shared -nostdlib -s -o TLSDLL.DLL tlsdll.c -Wl,--entry,_DllMain@12 \
 *       -Wl,--major-subsystem-version,3,--minor-subsystem-version,10,--file-alignment,512 -Wl,--kill-at
 */
#include <windows.h>

int n_call[4], n_main[4]; int *g_out;           /* calls by reason: 0 end of the process or FreeLibrary, 1 loaded, 2 a thread begins, 3 a thread ends */
ULONG _tls_index;
__attribute__((section(".tls"))) char _tls_start[32] = { 'T', 'E', 'M', 'P', 'L', 'A', 'T', 'E' };
__attribute__((section(".tls$ZZZ"))) char _tls_end[4];
static void NTAPI call(PVOID m, DWORD why, PVOID x) { (void)m; (void)x; if (why < 4) { n_call[why]++; if (g_out) g_out[why]++; } }
static const PIMAGE_TLS_CALLBACK list[2] = { call, 0 };
const IMAGE_TLS_DIRECTORY32 _tls_used __attribute__((used)) = { (DWORD)(ULONG_PTR)_tls_start, (DWORD)(ULONG_PTR)_tls_end, (DWORD)(ULONG_PTR)&_tls_index, (DWORD)(ULONG_PTR)list, 60, 0x00700000 /* 64-byte aligned */ };
BOOL WINAPI DllMain(HINSTANCE m, DWORD why, LPVOID x) { (void)m; (void)x; if (why < 4) { n_main[why]++; if (g_out) g_out[4 + why]++; } return TRUE; }
/* counts so far; from now on into out as well */
__declspec(dllexport) void WINAPI TlsCounts(int *calls, int *mains, int *out) { int i; for (i = 0; i < 4; i++) { calls[i] = n_call[i]; mains[i] = n_main[i]; } g_out = out; }
/* this thread's own block */
__declspec(dllexport) char *WINAPI TlsBlock(ULONG *index) { char **v; __asm__("movl %%fs:0x2c, %0" : "=r"(v)); *index = _tls_index; return v ? v[_tls_index] : 0; }
