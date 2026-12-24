#include <windows.h>
#include <stdio.h>
#include "rexinno.h"
int main(int c, char **v) { HANDLE h = CreateFileA(v[1], GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); static BYTE b[65536]; DWORD n = 0, pe, at = 0, end = 0, i; const BYTE *s; int k; (void)c;
 printf("w %d\n", rexinno_wants(h)); SetFilePointer(h, 0, NULL, FILE_BEGIN); ReadFile(h, b, 4096, &n, NULL); pe = RXI_D(b + 0x3C); s = b + pe + 24 + *(WORD *)(b + pe + 20); printf("n %lu pe %lu secs %d\n", n, pe, *(WORD *)(b + pe + 6));
 for (k = *(WORD *)(b + pe + 6); k > 0; k--, s += 40) { printf("%.8s %d %lx %lx\n", s, memcmp(s, ".rsrc", 6), RXI_D(s + 20), RXI_D(s + 16)); if (!memcmp(s, ".rsrc", 6)) { at = RXI_D(s + 20); end = at + RXI_D(s + 16); } }
 for (; at < end; at += 65536 - 64) { SetFilePointer(h, at, NULL, FILE_BEGIN); ReadFile(h, b, 65536, &n, NULL); for (i = 0; i + 60 <= n; i++) if (b[i] == 'r' && b[i+1] == 'D' && b[i+2] == 'l') { printf("%lx: %02x%02x ver %lx o0 %lx hi %lx\n", at + i, b[i+6], b[i+7], RXI_D(b+i+12), RXI_D(b+i+40), RXI_D(b+i+44)); } } return 0; }
