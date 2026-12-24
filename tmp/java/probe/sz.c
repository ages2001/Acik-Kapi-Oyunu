#include <windows.h>
#include <d3d9.h>
#include <stdio.h>
int main(void) { printf("%u %u %u\n", (unsigned)sizeof(D3DADAPTER_IDENTIFIER9), (unsigned)sizeof(D3DCAPS9), (unsigned)sizeof(D3DPRESENT_PARAMETERS)); return 0; }
