#include <stdio.h>
#include "rexpe.h"
int main(int c, char **v){ static const char *const nm[] = { "CreateFileA", "GetVersionExA", "HeapAlloc", "GetProcAddress", "LoadLibraryA", "CreateWindowExA", "MessageBoxA" }; int nr=0; char e[200]; return rexpe_patch(v[1],v[2],"REXSHIM.DLL",nm,7,&nr,e,200); }
