/*
 * wprog.c - the start of the programs tools/mkwine.sh builds (runtime/cmd: CMD.EXE and what batch files call)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Wine's programs have a wmain(); this gives it the command line through MSVCRT.DLL, and sets up the trace
 * of wdbg.c first.
 */
#include <stdarg.h>
#include <windef.h>
#include <winbase.h>
#include <wchar.h>

int __cdecl wmain(int argc, WCHAR **argv);
void __cdecl __set_app_type(int);
int __cdecl __wgetmainargs(int *, WCHAR ***, WCHAR ***, int, int *);
void __cdecl __declspec(noreturn) exit(int);
BOOL WINAPI wine_entry(HINSTANCE inst, DWORD why, LPVOID r);

BOOL WINAPI DllMain(HINSTANCE inst, DWORD why, LPVOID r) { return TRUE; }
void __cdecl prog_entry(void)
{
    int argc = 0, si = 0; WCHAR **argv = NULL, **env = NULL;
    wine_entry(NULL, DLL_PROCESS_ATTACH, NULL);
    __set_app_type(1);
    __wgetmainargs(&argc, &argv, &env, 0, &si);
    exit(wmain(argc, argv));
}
