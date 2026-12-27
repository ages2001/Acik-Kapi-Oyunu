/*
 * catest.c - CATEST.DLL: custom actions of a Windows Installer package that end
 *            in an exception, and one that has to run after them
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Built with mingw-w64 (no C runtime):
 *   i686-w64-mingw32-gcc -shared -Os -s -o CATEST.DLL catest.c -Wl,--kill-at
 *       -nostdlib -Wl,-e,_DllMain@12 -lkernel32 -ladvapi32 -fno-builtin
 * Put into a package (msibuild) as binary CATEST with the actions Throws and
 * Aborts (type 3137: deferred, may fail) and After (3073: has to succeed), once
 * more immediate (65 and 1).  "msiexec /i CAT.MSI /qn" has to end with 0, and
 * HKLM\SOFTWARE\RexCaTest names the process each of them ran in.
 */
#include <windows.h>
typedef unsigned long MSIHANDLE;
static void say(const char *n, DWORD v) { HKEY k; DWORD d; if (!RegCreateKeyExA(HKEY_LOCAL_MACHINE, "SOFTWARE\\RexCaTest", 0, NULL, 0, KEY_WRITE, NULL, &k, &d)) { RegSetValueExA(k, n, 0, REG_DWORD, (BYTE *)&v, 4); RegCloseKey(k); } }
UINT WINAPI Throws(MSIHANDLE h) { (void)h; say("Throws", GetCurrentProcessId()); RaiseException(0xE06D7363, EXCEPTION_NONCONTINUABLE, 0, NULL); return 0; }
UINT WINAPI Aborts(MSIHANDLE h) { static EXCEPTION_RECORD r; static CONTEXT c; EXCEPTION_POINTERS p; (void)h; say("Aborts", GetCurrentProcessId()); r.ExceptionCode = 0x40000015; p.ExceptionRecord = &r; p.ContextRecord = &c; SetUnhandledExceptionFilter(NULL); UnhandledExceptionFilter(&p); ExitProcess(3); return 0; }
UINT WINAPI After(MSIHANDLE h) { (void)h; say("After", GetCurrentProcessId()); return 0; }
BOOL WINAPI DllMain(HINSTANCE i, DWORD r, LPVOID p) { (void)i; (void)r; (void)p; return TRUE; }
