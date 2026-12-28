/*
 * RetroExtender - REX64: WSOCK32.DLL for x64 programs on 32-bit Windows: Winsock 1 on WS2_32 of ours
 * (the forwards are in api/WSOCK32.lst).
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 */
#include "rex.h"
/* the numbers of the options of IPPROTO_IP are others in Winsock 1 */
static int opt(int lv, int o) { if (lv) return o; switch (o) { case 2: return 9; case 3: return 10; case 4: return 11; case 5: return 12; case 6: return 13; case 7: return 4; case 8: return 3; case 9: return 14; default: return o; } }
static FARPROC w2(const char *n) { static HMODULE m; if (!m) m = LoadLibraryA("WS2_32.DLL"); return GetProcAddress(m, n); }
EXP int WINAPI setsockopt(u64 s, int lv, int o, const char *v, int n) { return ((int (WINAPI*)(u64, int, int, const char*, int))w2("setsockopt"))(s, lv, opt(lv, o), v, n); }
EXP int WINAPI getsockopt(u64 s, int lv, int o, char *v, int *n) { return ((int (WINAPI*)(u64, int, int, char*, int*))w2("getsockopt"))(s, lv, opt(lv, o), v, n); }
int WINAPI DllMain(void *h, unsigned why, void *r) { return 1; }
