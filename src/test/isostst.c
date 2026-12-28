/* isostst.c - RetroExtender (REX) by the Retro Driver Consortium, GPL-2.0
 * SHLWAPI's IsOS, imported by its number and asked for at run time: answers that fit together (through REXLDR; the lines
 * for a workstation in a workgroup). */
#include <windows.h>
#include <stdio.h>
BOOL WINAPI IsOS(DWORD q);
typedef BOOL (WINAPI *F)(DWORD);
static int bad;
static void is(const char *w, int got, int want) { if (!got != !want) bad++; printf("  %-46s %d  %s\n", w, got, !got == !want ? "right" : "WRONG"); }
int main(void)
{
    HMODULE m = LoadLibraryA("SHLWAPI.DLL"); F f = m ? (F)GetProcAddress(m, (LPCSTR)437) : NULL; int k;
    is("found at run time", f != NULL, 1);
    for (k = 0; k < 2; k++) { F g = k ? f : (F)IsOS; if (!g) break; printf(k ? "at run time\n" : "imported\n"); is("Windows NT", g(1), 1); is("Windows 95", g(2), 0); is("any server", g(29), 0); is("datacenter server", g(21), 0); is("member of a domain", g(28), 0); is("home and professional at once", g(19) && g(20), 0); }
    printf("%d wrong\n", bad); fflush(stdout); return bad;
}
