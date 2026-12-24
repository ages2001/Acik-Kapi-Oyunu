#include <stdio.h>
#include <string.h>
#include "rexpe.h"
int main(int c, char **v)
{
    static const char *const nm[] = { "CreateFileA", "GetVersionExA", "HeapAlloc", "GetProcAddress", "LoadLibraryA", "CreateWindowExA", "MessageBoxA" };
    int nr = 0, rc, ch = 0; char err[200] = "";
    if (c > 3) rexpe_set_iatrel(1);
    rc = rexpe_patch(v[1], v[2], "REXSHIM.DLL", nm, 7, &nr, err, sizeof err);
    printf("%s rc=%d n=%d %s\n", v[1], rc, nr, err);
    if (!rc) { rc = rexpe_lower_subsystem(v[2], 3, 10, &ch); printf(" lower %d %d", rc, ch); ch = 0; rc = rexpe_rebase(v[2], 0x20000000UL, &ch); printf(" rebase %d %d\n", rc, ch); }
    return 0;
}
