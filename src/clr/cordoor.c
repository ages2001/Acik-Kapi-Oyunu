/*
 * cordoor.c - CLR\MSCOREE.DLL: what the DLLs of .NET (Core) 5 to 11 want from the older .NET's door
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Those DLLs import _CorDllMain of MSCOREE.DLL and begin with a jump to it, a relic for old Windows: coreclr.dll loads the ones with
 * machine code by LoadLibrary and looks after everything itself.  Since Windows XP the system ignores both for such files.  Older Windows
 * wants MSCOREE.DLL to be there, and with the one of the .NET Framework that would start as well.  REXCORE (core_door) loads this one first
 * in a program that runs on coreclr.dll.
 */
#include <windows.h>
BOOL WINAPI cor_dll_main(HINSTANCE h, DWORD why, LPVOID r) { (void)h; (void)why; (void)r; return TRUE; }
LONG WINAPI cor_exe_main(void) { MessageBoxA(NULL, "This program wants the .NET Framework and runs on .NET (Core).", "MSCOREE.DLL (RetroExtender)", MB_OK | MB_ICONERROR); ExitProcess(1); return 1; }
BOOL WINAPI door_main(HINSTANCE h, DWORD why, LPVOID r) { (void)h; (void)why; (void)r; return TRUE; }
