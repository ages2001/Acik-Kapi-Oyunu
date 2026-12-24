#include <windows.h>
#include <stdio.h>
int main(int c,char**v){ int i; for(i=1;i<c;i++){ HMODULE m=LoadLibraryA(v[i]); printf("%s: %p %lu %p\n",v[i],m,GetLastError(),m?GetProcAddress(m,"BASS_Init"):0);} return 0; }
