/*
 * RetroExtender - REX64: BCRYPTPRIMITIVES.DLL for x64 programs on 32-bit Windows.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 */
#include "rex.h"
BOOLEAN WINAPI SystemFunction036(PVOID p, ULONG n);              /* ADVAPI32's RtlGenRandom: Windows' (XP), or RetroExtender's way to the system's CryptGenRandom */
/* There is no way to say no here.  A program must not go on with memory that is not random: it ends, as on the systems that have the function. */
EXP BOOL WINAPI ProcessPrng(PBYTE p, SIZE_T n) { while (n) { ULONG k = n > 0x10000 ? 0x10000 : (ULONG)n; if (!SystemFunction036(p, k)) { RexTrace("ProcessPrng: this Windows gives no random numbers", k); RaiseException(0xC0000409, 1, 0, 0); ExitProcess(0xC0000409); } p += k; n -= k; } return 1; }
int WINAPI DllMain(void *h, unsigned why, void *r) { return 1; }
