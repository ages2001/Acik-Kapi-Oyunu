/*
 * oaload.c - a DLL that came in with another one, and is then loaded by its name on another thread
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Firefox 115's background task on Windows 98 ended in the start code of OLEAUT32.DLL, run for the second time.
 * That was not the cause: natively nothing goes wrong here.  The process was ending (REXCORE, ending9x).
 * OALOAD OUT.TXT [CARRIER.DLL [DLL]]: each step, the handles, and whether the second load ends in a fault.
 */
#include <windows.h>
#include <stdio.h>
static FILE *o; static const char *dll = "OLEAUT32.DLL"; static int bad;
static void say(const char *t, HMODULE m) { fprintf(o, "  %-34s %08lx  error %lu, %s %08lx\n", t, (DWORD)(ULONG_PTR)m, GetLastError(), dll, (DWORD)(ULONG_PTR)GetModuleHandleA(dll)); fflush(o); }
static LONG WINAPI flt(EXCEPTION_POINTERS *e) { fprintf(o, "  FAULT %08lx at %08lx\n1 wrong\n", e->ExceptionRecord->ExceptionCode, (DWORD)(ULONG_PTR)e->ExceptionRecord->ExceptionAddress); fclose(o); ExitProcess(1); return 1; }
static DWORD WINAPI second(LPVOID p) { HMODULE m; (void)p; SetLastError(0); m = LoadLibraryA(dll); say("by its name, second thread", m); if (!m) bad++; return 0; }
static void thr(void) { DWORD id; HANDLE t = CreateThread(NULL, 0, second, NULL, 0, &id); if (t) { WaitForSingleObject(t, 20000); CloseHandle(t); } }
int main(int c, char **v)
{
    HMODULE a; const char *car = c > 2 ? v[2] : "IPHLPAPI.DLL";
    if (c < 2 || !(o = fopen(v[1], "w"))) return 2;
    if (c > 3) dll = v[3];
    SetUnhandledExceptionFilter(flt); SetErrorMode(SEM_FAILCRITICALERRORS); fprintf(o, "%s, then %s\n", car, dll);
    say("at the start", NULL); SetLastError(0); a = LoadLibraryA(car); say(car, a); thr(); SetLastError(0);
    if (a) { FreeLibrary(a); say("the first one released", NULL); }
    thr(); SetLastError(0); a = LoadLibraryA(car); say("again", a); thr();
    fprintf(o, "%d wrong\n", bad); fclose(o);
    return bad != 0;
}
