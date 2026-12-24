#include <windows.h>
#include <stdio.h>
#include "rexinno.h"
int main(int c, char **v) { int i; for (i = 1; i < c; i++) { HANDLE h = CreateFileA(v[i], GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); DWORD t = GetTickCount(); int r = h == INVALID_HANDLE_VALUE ? -1 : rexinno_wants(h); printf("%5d  %lu ms  %s\n", r, GetTickCount() - t, v[i]); CloseHandle(h); { int j; for (j = 0; j < dn && j < 40; j++) printf(" %lx", dbg[j]); printf("\n"); dn = 0; } } return 0; }
