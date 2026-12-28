/* proptst.c - RetroExtender (REX) by the Retro Driver Consortium (initial development: ages2001), GPL-2.0
 * Window properties seen from another process: the parent sets some on a window
 * of its own, by name and by global atom, and starts itself as a child that
 * reads them.  Later systems keep the names in the global atom table, NT 3.1
 * in the one of each program (Chrome 159 asks for "Chrome.WindowTranslucent"
 * from its GPU process and drew black frames).  Run it through REXLDR. */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
static int bad;
static void is(const char *what, HANDLE got, DWORD want) { int ok = (DWORD)got == want; if (!ok) bad++; printf("  %-44s %lx  %s\n", what, (DWORD)got, ok ? "right" : "WRONG"); }
static int seen, odd;
static BOOL CALLBACK each(HWND h, LPCSTR n, HANDLE v) { (void)h; seen++; if (HIWORD(n)) { printf("    \"%s\" = %lx\n", n, (DWORD)v); if (n[0] == '#') odd++; } else printf("    atom %04lx = %lx\n", (DWORD)n, (DWORD)v); return TRUE; }
static void child(HWND h, int round)
{
    ATOM a = GlobalFindAtomA("RexPropAtom");
    if (round == 1) {
        is("child: by name, wide", GetPropW(h, L"RexPropWide"), 0x1234); is("child: by name, ANSI, set wide", GetPropA(h, "RexPropWide"), 0x1234);
        is("child: by name, set as ANSI", GetPropW(h, L"RexPropAnsi"), 0x5678); is("child: by global atom", GetPropA(h, (LPCSTR)(ULONG_PTR)a), 0x9ABC);
        is("child: one that was never set", GetPropW(h, L"RexPropNone"), 0); is("child: a small number", GetPropA(h, (LPCSTR)77), 0x77);
    } else { is("child: changed", GetPropW(h, L"RexPropWide"), 0x4321); is("child: taken away", GetPropW(h, L"RexPropAnsi"), 0); }
}
static void start(HWND h, int round)
{
    char me[MAX_PATH], c[MAX_PATH + 40]; STARTUPINFOA si; PROCESS_INFORMATION pi; DWORD e = 0; MSG m;
    memset(&si, 0, sizeof si); si.cb = sizeof si; si.dwFlags = STARTF_USESTDHANDLES; si.hStdOutput = si.hStdError = GetStdHandle(STD_OUTPUT_HANDLE); si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    GetModuleFileNameA(NULL, me, sizeof me); sprintf(c, "\"%s\" %lu %d", me, (DWORD)h, round); fflush(stdout);
    if (!CreateProcessA(me, c, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi)) { printf("no child: %lu\n", GetLastError()); bad++; return; }
    while (MsgWaitForMultipleObjects(1, &pi.hProcess, FALSE, 60000, QS_ALLINPUT) == 1) while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&m);
    GetExitCodeProcess(pi.hProcess, &e); bad += (int)e; CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
}
int main(int argc, char **argv)
{
    HWND h; ATOM a;
    if (argc > 2) { child((HWND)strtoul(argv[1], NULL, 10), atoi(argv[2])); return bad; }
    h = CreateWindowA("STATIC", "proptst", WS_POPUP, 0, 0, 10, 10, NULL, NULL, GetModuleHandleA(NULL), NULL); a = GlobalAddAtomA("RexPropAtom");
    SetPropW(h, L"RexPropWide", (HANDLE)0x1234); SetPropA(h, "RexPropAnsi", (HANDLE)0x5678); SetPropA(h, (LPCSTR)(ULONG_PTR)a, (HANDLE)0x9ABC); SetPropA(h, (LPCSTR)77, (HANDLE)0x77);
    is("own: by name", GetPropW(h, L"RexPropWide"), 0x1234); is("own: by atom", GetPropA(h, (LPCSTR)(ULONG_PTR)a), 0x9ABC);
    is("own: set by name, got by its global atom", GetPropW(h, (LPCWSTR)(ULONG_PTR)GlobalFindAtomA("RexPropWide")), 0x1234); is("own: set by atom, got by name", GetPropW(h, L"RexPropAtom"), 0x9ABC);
    start(h, 1);
    SetPropW(h, L"RexPropWide", (HANDLE)0x4321); is("own: RemoveProp", RemovePropA(h, "RexPropAnsi"), 0x5678); start(h, 2);
    printf("  what EnumProps shows:\n"); EnumPropsA(h, each); is("own: three properties are left", (HANDLE)seen, 3); is("own: none with a name of REX's", (HANDLE)odd, 0);
    printf("%d wrong\n", bad); return bad;
}
