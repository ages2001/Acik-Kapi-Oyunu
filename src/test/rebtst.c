/*
 * rebtst.c - a big DLL gets another address, as RetroExtender's Setup does it (rexpe.c)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * REBTST OUT.TXT FILE.DLL [BASE]: each step is written down before it is done, for a system that does not survive it.
 * Linked with src/core/rexpe.c (not in probes.lst); with -dPE_PIECE=0x7FFFFFFF that reads and writes a section in one request.
 */
#include <windows.h>
#include <stdlib.h>
#include "../core/rexpe.h"
#ifndef PE_PIECE
#define PE_PIECE 0x20000UL
#endif
static const char *g_o;
static void say(const char *s) { HANDLE h = CreateFileA(g_o, GENERIC_WRITE, FILE_SHARE_READ, NULL, OPEN_ALWAYS, FILE_FLAG_WRITE_THROUGH, NULL); DWORD n; if (h == INVALID_HANDLE_VALUE) return; SetFilePointer(h, 0, NULL, FILE_END); WriteFile(h, s, lstrlenA(s), &n, NULL); FlushFileBuffers(h); CloseHandle(h); }
int main(int c, char **v)
{
    char t[200]; int ch = 0, rc; DWORD at;
    if (c < 3) return 2;
    g_o = v[1]; at = GetTickCount(); wsprintfA(t, "pieces of %lu bytes\r\nunbind\r\n", (unsigned long)PE_PIECE); say(t);
    rc = rexpe_unbind(v[2], &ch); wsprintfA(t, "  %d, changed %d, %lu ms\r\nrebase\r\n", rc, ch, GetTickCount() - at); say(t); at = GetTickCount();
    rc = rexpe_rebase(v[2], c > 3 ? strtoul(v[3], NULL, 16) : 0x30000000UL, &ch); wsprintfA(t, "  %d, changed %d, %lu ms\r\n%d wrong\r\n", rc, ch, GetTickCount() - at, rc != 0); say(t);
    return rc != 0;
}
