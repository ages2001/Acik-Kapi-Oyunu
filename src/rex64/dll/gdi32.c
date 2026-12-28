/* RetroExtender - REX64: GDI32.DLL for x64 programs: pixel formats belong to the 64-bit OPENGL32.DLL, as on x64 Windows; all else are calls
   by the Retro Driver Consortium (initial development: ages2001), GPL-2.0 */
#include "rex.h"
static void *gl(const char *n) { static HMODULE m; if (!m) m = LoadLibraryA("OPENGL32.DLL"); if (!m) { SetLastError(ERROR_MOD_NOT_FOUND); return 0; } return (void*)GetProcAddress(m, n); }
EXP int WINAPI ChoosePixelFormat(HDC d, const PIXELFORMATDESCRIPTOR *p) { int (WINAPI *f)(HDC, const PIXELFORMATDESCRIPTOR*) = gl("wglChoosePixelFormat"); return f ? f(d, p) : 0; }
EXP int WINAPI DescribePixelFormat(HDC d, int i, UINT n, LPPIXELFORMATDESCRIPTOR p) { int (WINAPI *f)(HDC, int, UINT, LPPIXELFORMATDESCRIPTOR) = gl("wglDescribePixelFormat"); return f ? f(d, i, n, p) : 0; }
EXP int WINAPI GetPixelFormat(HDC d) { int (WINAPI *f)(HDC) = gl("wglGetPixelFormat"); return f ? f(d) : 0; }
EXP BOOL WINAPI SetPixelFormat(HDC d, int i, const PIXELFORMATDESCRIPTOR *p) { BOOL (WINAPI *f)(HDC, int, const PIXELFORMATDESCRIPTOR*) = gl("wglSetPixelFormat"); return f ? f(d, i, p) : 0; }
EXP BOOL WINAPI SwapBuffers(HDC d) { BOOL (WINAPI *f)(HDC) = gl("wglSwapBuffers"); return f ? f(d) : 0; }
int WINAPI DllMain(void *h, unsigned why, void *r) { (void)h; (void)why; (void)r; return 1; }
