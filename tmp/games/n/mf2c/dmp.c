#include <windows.h>
#include <stdio.h>
int main(int c,char**v){ HMODULE m=LoadLibraryA(v[1]); FILE*f; printf("%p\n",m); if(!m) return 1; f=fopen(v[2],"wb"); fwrite(m,1,0x3f000,f); fclose(f); return 0; }
