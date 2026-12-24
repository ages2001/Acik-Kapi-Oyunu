#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include "rexinno.h"
int main(int c, char **v) { HANDLE h = CreateFileA(v[1], GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); DWORD at = strtoul(v[2], NULL, 16), n = 0, i, d = 0, m = 0, g, size = 0; static BYTE in[65536], raw[65536], out[131072];
 SetFilePointer(h, at, NULL, FILE_BEGIN); ReadFile(h, in, 65536, &n, NULL); printf("read %lu %.30s\n", n, in);
 for (i = 64; i < 300 && !d; i++) { if (RXI_D(in + i) == rxi_crc(in + i + 4, 5)) { size = RXI_D(in + i + 4); d = i + 9; } else if (!RXI_D(in + i + 8) && RXI_D(in + i) == rxi_crc(in + i + 4, 9)) { size = RXI_D(in + i + 4); d = i + 13; } }
 printf("d %lu size %lu comp %d\n", d, size, in[d - 1]);
 for (i = d; i + 4 < n && i - d < size; i += 4100) { DWORD l = n - i - 4 < 4096 ? n - i - 4 : 4096; if (i - d + 4 + l > size) l = size - (i - d) - 4; memcpy(raw + m, in + i + 4, l); m += l; }
 g = rxi_lzma(raw, m, out, 131072); printf("raw %lu out %lu find %d\n", m, g, rexinno_find(out, g)); return 0; }
