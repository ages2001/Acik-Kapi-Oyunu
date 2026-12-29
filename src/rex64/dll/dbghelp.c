/* RetroExtender - REX64: DBGHELP.DLL for x64 programs: only the functions about images
   by the Retro Driver Consortium (initial development: ages2001), GPL-2.0 */
#include "rex.h"
PIMAGE_NT_HEADERS WINAPI RtlImageNtHeader(PVOID);
EXP PIMAGE_NT_HEADERS WINAPI ImageNtHeader(PVOID b) { return RtlImageNtHeader(b); }
int WINAPI DllMain(void *h, unsigned why, void *r) { (void)h; (void)why; (void)r; return 1; }
