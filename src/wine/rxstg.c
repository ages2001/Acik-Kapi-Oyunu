/* rxstg.c - what the storage part of Wine's OLE32 wants when it stands alone
 * RetroExtender - a project of the Retro Driver Consortium
 * Initial development by ages2001.  GNU GPL version 2. */
#include <windows.h>
BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID r) { (void)r; if (why == DLL_PROCESS_ATTACH) DisableThreadLibraryCalls(h); return TRUE; }
