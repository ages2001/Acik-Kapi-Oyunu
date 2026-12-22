/*
 * vehtest.c - vectored exception handlers (batch 175, src/shim/shimapi175.c)
 * by ages2001
 *
 * Start it through REXLDR: VEHTEST [FILE]   (exit code: number of failures)
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

typedef LONG (WINAPI *VEH)(EXCEPTION_POINTERS *);
typedef PVOID (WINAPI *P_ADD)(ULONG, VEH); typedef ULONG (WINAPI *P_DEL)(PVOID);
static P_ADD add, addc; static P_DEL del, delc;
static FILE *g_f; static int g_n, g_bad; static char g_seq[64]; static BYTE *g_mem; static DWORD g_code; static int g_deep;
static void say(const char *what, int ok) { g_n++; if (!ok) g_bad++; printf("%s %s\n", ok ? "ok    " : "FAILED", what); if (g_f) { fprintf(g_f, "%s %s\n", ok ? "ok    " : "FAILED", what); fflush(g_f); } }
static void note(char c) { int n = strlen(g_seq); if (n < 60) { g_seq[n] = c; g_seq[n + 1] = 0; } }

static LONG WINAPI h_a(EXCEPTION_POINTERS *e) { note('a'); g_code = e->ExceptionRecord->ExceptionCode; return EXCEPTION_CONTINUE_SEARCH; }
static LONG WINAPI h_b(EXCEPTION_POINTERS *e) { (void)e; note('b'); return EXCEPTION_CONTINUE_SEARCH; }
static LONG WINAPI h_mem(EXCEPTION_POINTERS *e)               /* memory made when it is touched */
{
    BYTE *at = (BYTE *)e->ExceptionRecord->ExceptionInformation[1];
    if (e->ExceptionRecord->ExceptionCode != EXCEPTION_ACCESS_VIOLATION || at < g_mem || at >= g_mem + 0x40000) return EXCEPTION_CONTINUE_SEARCH;
    note('m');
    return VirtualAlloc(at, 1, MEM_COMMIT, PAGE_READWRITE) ? EXCEPTION_CONTINUE_EXECUTION : EXCEPTION_CONTINUE_SEARCH;
}
static LONG WINAPI h_skip(EXCEPTION_POINTERS *e)              /* the instruction is left out: UD2 */
{
    if (e->ExceptionRecord->ExceptionCode != EXCEPTION_ILLEGAL_INSTRUCTION) return EXCEPTION_CONTINUE_SEARCH;
    note('s'); e->ContextRecord->Eip += 2; e->ContextRecord->Eax = 0x1234;
    return EXCEPTION_CONTINUE_EXECUTION;
}
static LONG WINAPI h_go(EXCEPTION_POINTERS *e) { (void)e; note('c'); return EXCEPTION_CONTINUE_SEARCH; }
static LONG WINAPI h_nest(EXCEPTION_POINTERS *e)              /* an exception inside a handler */
{
    if (e->ExceptionRecord->ExceptionCode != 0xE0000002UL) return EXCEPTION_CONTINUE_SEARCH;
    note('n'); if (!g_deep) { g_deep = 1; g_mem[0x20000] = 5; }
    return EXCEPTION_CONTINUE_EXECUTION;
}
static DWORD ud2(void);
#pragma aux ud2 = "xor eax,eax" "db 0Fh,0Bh" value [eax] modify [ecx edx];
static int seh(DWORD code)                                    /* 1: the frame's own handler got it */
{
    int r = 0;
    _try { RaiseException(code, 0, 0, NULL); r = 2; } _except (EXCEPTION_EXECUTE_HANDLER) { r = 1; }
    return r;
}
static DWORD WINAPI other(LPVOID p) { (void)p; return ud2() == 0x1234 ? 77 : 1; }
int main(int c, char **v)
{
    HMODULE k = GetModuleHandleA("KERNEL32.DLL"), nt = GetModuleHandleA("NTDLL.DLL"); PVOID a, b, m, s, n, g; DWORD id, x = 0; HANDLE h; int i;
    g_f = fopen(c > 1 ? v[1] : "VEHTEST.TXT", "w");
    add = (P_ADD)GetProcAddress(k, "AddVectoredExceptionHandler"); del = (P_DEL)GetProcAddress(k, "RemoveVectoredExceptionHandler");
    addc = (P_ADD)GetProcAddress(k, "AddVectoredContinueHandler"); delc = (P_DEL)GetProcAddress(k, "RemoveVectoredContinueHandler");
    say("the four functions are there", add && del && addc && delc);
    say("ntdll's names too", nt && GetProcAddress(nt, "RtlAddVectoredExceptionHandler") && GetProcAddress(nt, "RtlRemoveVectoredContinueHandler"));
    if (!add || !del || !addc || !delc) goto end;
    g_mem = (BYTE *)VirtualAlloc(NULL, 0x40000, MEM_RESERVE, PAGE_READWRITE);
    say("no handler: the frame gets the exception", seh(0xE0000001UL) == 1);
    b = add(0, h_b); a = add(1, h_a);
    say("two handlers registered", a && b && a != b);
    g_seq[0] = 0; say("the frame gets it after them", seh(0xE0000001UL) == 1);
    say("the first one comes first", !strcmp(g_seq, "ab"));
    say("the handler sees the code", g_code == 0xE0000001UL);
    m = add(0, h_mem); g_seq[0] = 0;
    g_mem[0x3000] = 9; say("reserved memory committed when touched (write)", g_mem[0x3000] == 9 && !strcmp(g_seq, "abm"));
    g_seq[0] = 0; say("(read)", g_mem[0x8123] == 0 && !strcmp(g_seq, "abm"));
    say("first and second removed", del(a) && del(b));
    say("removing again fails", !del(a));
    s = add(1, h_skip); g_seq[0] = 0;
    say("the context the handler changed is taken", ud2() == 0x1234 && !strcmp(g_seq, "s"));
    g = addc(1, h_go); g_seq[0] = 0;
    say("continue handler after it", ud2() == 0x1234 && !strcmp(g_seq, "sc"));
    say("continue handler removed", delc(g) == 1);
    n = add(1, h_nest); g_seq[0] = 0;
    say("an exception inside a handler", seh(0xE0000002UL) == 2 && g_mem[0x20000] == 5 && !strcmp(g_seq, "nm"));
    for (i = 0; i < 2000; i++) if (ud2() != 0x1234) break;
    g_seq[0] = 0; say("2000 times in a row", i == 2000);
    h = CreateThread(NULL, 0, other, NULL, 0, &id); WaitForSingleObject(h, 10000); GetExitCodeThread(h, &x); CloseHandle(h);
    say("in another thread", x == 77);
    say("IsBadReadPtr as ever", IsBadReadPtr((void *)16, 4) && !IsBadReadPtr(&x, 4));
    say("all removed", del(m) && del(s) && del(n));
    g_seq[0] = 0; say("then none is called", seh(0xE0000001UL) == 1 && !g_seq[0]);
end:
    printf("%d of %d\n", g_n - g_bad, g_n); if (g_f) { fprintf(g_f, "%d of %d\n", g_n - g_bad, g_n); fclose(g_f); }
    return g_bad;
}
