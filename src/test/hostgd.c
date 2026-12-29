/* hostgd.c - RetroExtender (REX) by the Retro Driver Consortium (initial development: ages2001), GPL-2.0
 * A program that is not RetroExtender's loads a prepared DLL (a shell
 * extension in Explorer): HOSTGD <DLL> LEAVE lets go of it, WAIT lives 40
 * seconds with it, END ends the hard way as after a fault.  Shows whether the
 * DLL loaded and what is noted afterwards under HKEY_CURRENT_USER\Software\
 * RetroExtender\Hosts.  Start it directly, not through REXLDR: after END
 * twice the third start must do without the DLL. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
static DWORD WINAPI th(void *p) { (void)p; return 0; }
static void show(const char *w)
{
    HKEY k; DWORD i, n, cb, ty, v[5]; char a[600];
    printf("  noted %s:\n", w);
    if (RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\RetroExtender\\Hosts", 0, KEY_READ, &k)) { printf("    nothing\n"); return; }
    for (i = 0; n = sizeof a, cb = sizeof v, !RegEnumValueA(k, i, a, &n, NULL, &ty, (BYTE *)v, &cb); i++) printf("    %s = %lu\n", a, v[0]);
    if (!i) printf("    no value\n");
    RegCloseKey(k);
}
int main(int c, char **v)
{
    HMODULE m; HANDLE t; DWORD id;
    if (c < 3) { printf("HOSTGD <DLL> LEAVE|WAIT|END\n"); return 2; }
    if ((m = LoadLibraryExA(v[1], NULL, 8)) == NULL && GetLastError() == ERROR_INVALID_PARAMETER) m = LoadLibraryA(v[1]);      /* (as COM loads it: its own folder first) */
    printf("%s %s: loaded %s, error %lu\n", v[1], v[2], m ? "yes" : "no", m ? 0 : GetLastError()); show("while it is loaded");
    if (!strcmp(v[2], "WAIT")) { Sleep(40000); t = CreateThread(NULL, 0, th, NULL, 0, &id); if (t) { WaitForSingleObject(t, 5000); CloseHandle(t); } show("after 40 seconds and a thread"); }
    if (!strcmp(v[2], "LEAVE") && m) { FreeLibrary(m); show("after it was let go"); }
    fflush(stdout);
    if (!strcmp(v[2], "END")) TerminateProcess(GetCurrentProcess(), 3);
    return m ? 0 : 1;
}
