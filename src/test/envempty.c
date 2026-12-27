/* envempty.c - RetroExtender (REX) by the Retro Driver Consortium (initial development: ages2001), GPL-2.0
 * An environment variable that is there and empty ("HOMESHARE=" of every
 * Windows NT log-on) is not one that is missing: 0 characters and no error, by
 * import and by GetProcAddress, with and without room (Node.js could not start
 * a worker thread: "v8::ToLocalChecked Empty MaybeLocal").  Run it through REXLDR. */
#include <windows.h>
#include <stdio.h>
typedef DWORD (WINAPI *GW)(LPCWSTR, LPWSTR, DWORD); typedef DWORD (WINAPI *GA)(LPCSTR, LPSTR, DWORD);
static int bad; static void is(const char *what, int ok, DWORD r, DWORD e) { if (!ok) bad++; printf("  %-52s %3lu, error %6lx  %s\n", what, r, e, ok ? "right" : "WRONG"); fflush(stdout); }
static void ask(const char *how, GW w, GA a)
{
    WCHAR b[64]; char c[64]; DWORD r, e; printf(" %s\n", how);
#define ASK(txt, call, want, werr) SetLastError(0); r = call; e = GetLastError(); is(txt, r == (want) && e == (werr), r, e);
    b[0] = 'x'; ASK("empty, W", w(L"REXEMPTY", b, 64), 0, 0) is("... the buffer holds an empty text", b[0] == 0, b[0], 0); c[0] = 'x'; ASK("empty, A", a("REXEMPTY", c, 64), 0, 0) is("... the buffer holds an empty text", c[0] == 0, (BYTE)c[0], 0);
    ASK("empty, W, no room: 1 wanted", w(L"REXEMPTY", NULL, 0), 1, 0) ASK("empty, A, no room: 1 wanted", a("REXEMPTY", NULL, 0), 1, 0)
    ASK("full, W", w(L"REXFULL", b, 64), 3, 0) ASK("full, A", a("RexFull", c, 64), 3, 0) ASK("full, W, too little room: 4 wanted", w(L"REXFULL", b, 2), 4, 0)
    ASK("missing, W", w(L"REXNONE", b, 64), 0, 203) ASK("missing, A", a("REXNONE", c, 64), 0, 203) ASK("missing, W, no room", w(L"REXNONE", NULL, 0), 0, 203)
}
int main(void)
{
    HMODULE k = GetModuleHandleA("KERNEL32.DLL"); BOOL r; WCHAR b[8];
    r = SetEnvironmentVariableW(L"REXEMPTY", L""); is("an empty one set", r, GetLastError(), 0); r = SetEnvironmentVariableA("REXFULL", "abc"); is("a full one set", r, GetLastError(), 0);
    ask("by import", GetEnvironmentVariableW, GetEnvironmentVariableA); ask("by GetProcAddress", (GW)GetProcAddress(k, "GetEnvironmentVariableW"), (GA)GetProcAddress(k, "GetEnvironmentVariableA"));
    SetLastError(0); { DWORD n = GetEnvironmentVariableW(L"HOMESHARE", b, 8); printf("  HOMESHARE: %lu, error %lu\n", n, GetLastError()); }
    printf("%d wrong\n", bad); fflush(stdout); return bad;
}
