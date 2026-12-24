/* custom actions that end in an exception, and one that runs after them */
#include <windows.h>
typedef unsigned long MSIHANDLE;
static void say(const char *n, DWORD v) { HKEY k; DWORD d; if (!RegCreateKeyExA(HKEY_LOCAL_MACHINE, "SOFTWARE\\RexCaTest", 0, NULL, 0, KEY_WRITE, NULL, &k, &d)) { RegSetValueExA(k, n, 0, REG_DWORD, (BYTE *)&v, 4); RegCloseKey(k); } }
UINT WINAPI Throws(MSIHANDLE h) { (void)h; say("Throws", GetCurrentProcessId()); RaiseException(0xE06D7363, EXCEPTION_NONCONTINUABLE, 0, NULL); return 0; }
UINT WINAPI Aborts(MSIHANDLE h) { static EXCEPTION_RECORD r; static CONTEXT c; EXCEPTION_POINTERS p; (void)h; say("Aborts", GetCurrentProcessId()); r.ExceptionCode = 0x40000015; p.ExceptionRecord = &r; p.ContextRecord = &c; SetUnhandledExceptionFilter(NULL); UnhandledExceptionFilter(&p); ExitProcess(3); return 0; }
UINT WINAPI After(MSIHANDLE h) { (void)h; say("After", GetCurrentProcessId()); return 0; }
BOOL WINAPI DllMain(HINSTANCE i, DWORD r, LPVOID p) { (void)i; (void)r; (void)p; return TRUE; }
