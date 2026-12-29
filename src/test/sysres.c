/* sysres.c - RetroExtender test: a DLL of the system folder that looks for its texts beside itself, as ODBCCP32.DLL does.
 * by the Retro Driver Consortium (initial development: ages2001)
 * Three from one source: SYSRES.DLL (-dDLL_), its texts SYSRESR.DLL (-dRES_), both into the system folder, and SYSRESX.EXE [OUT], which imports SYSRES.DLL.
 * Subsystem 4.0 in SYSRES.DLL makes REXLDR prepare a copy of it beside the program on NT 3.x. */
#include <windows.h>
#include <stdio.h>
#ifdef RES_
int WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID x) { (void)h; (void)r; (void)x; return 1; }
#elif defined(DLL_)
static char g_me[MAX_PATH], g_from[MAX_PATH]; static int g_ok;
__declspec(dllexport) int __stdcall SysResAsk(char *me, char *from) { lstrcpyA(me, g_me); lstrcpyA(from, g_from); return g_ok; }
int WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID x)
{
    int n; HMODULE m; (void)x; if (r != DLL_PROCESS_ATTACH) return 1;
    n = GetModuleFileNameA(h, g_me, MAX_PATH); while (n && g_me[n - 1] != '\\') n--;
    memcpy(g_from, g_me, n); lstrcpyA(g_from + n, "SYSRESR.DLL"); m = LoadLibraryA(g_from); g_ok = m != NULL; return 1;
}
#else
__declspec(dllimport) int __stdcall SysResAsk(char *me, char *from);
int main(int c, char **v) { char a[MAX_PATH], b[MAX_PATH]; int r = SysResAsk(a, b); FILE *f = c > 1 ? fopen(v[1], "w") : stdout; fprintf(f, "the DLL says it is %s\nits texts %s: %s\n", a, b, r ? "found" : "NOT FOUND"); fclose(f); return !r; }
#endif
