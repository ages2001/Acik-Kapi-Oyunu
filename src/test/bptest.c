/* bptest.c - INT 3, a single step and a thread's context as a debugger inside the process (the CLR) meets them   by the Retro Driver Consortium (initial development: ages2001) */
#include <windows.h>
#include <stdio.h>
static FILE *o; static BYTE *code; static DWORD at, eip, cod, n, fl;
static LONG filt(EXCEPTION_POINTERS *p, int step)
{
    n++; at = (DWORD)p->ExceptionRecord->ExceptionAddress; eip = p->ContextRecord->Eip; cod = p->ExceptionRecord->ExceptionCode; fl = p->ContextRecord->EFlags;
    if (cod == 0x80000003UL) { code[0] = 0x90; p->ContextRecord->Eip = (DWORD)code; if (step) p->ContextRecord->EFlags |= 0x100; FlushInstructionCache(GetCurrentProcess(), code, 1); return EXCEPTION_CONTINUE_EXECUTION; }
    if (cod == 0x80000004UL) { p->ContextRecord->EFlags &= ~0x100UL; return EXCEPTION_CONTINUE_EXECUTION; }
    return EXCEPTION_EXECUTE_HANDLER;
}
static void one(int step)
{
    int r = 0; n = 0; code[0] = 0xCC; code[1] = 0x90; code[2] = 0xB8; *(DWORD *)(code + 3) = 1234; code[7] = 0xC3;
    __try { r = ((int (*)(void))code)(); } __except (filt(GetExceptionInformation(), step)) { r = -1; }
    fprintf(o, "%s: result %d (1234), %lu exceptions (%d), last code %08lx, address +%ld, Eip +%ld\n", step ? "INT 3 and one step" : "INT 3", r, n, step ? 2 : 1, cod, (long)(at - (DWORD)code), (long)(eip - (DWORD)code));
}
static DWORD WINAPI spin(void *p) { volatile LONG *q = p; while (!*q) ; return 7; }
int main(int c, char **v)
{
    HANDLE t; DWORD id; CONTEXT x; LONG stop = 0; BOOL a, b; o = fopen(c > 1 ? v[1] : "BP.TXT", "w"); if (!o) return 1;
    code = VirtualAlloc(NULL, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE); one(0); one(1);
    t = CreateThread(NULL, 0, spin, &stop, 0, &id); Sleep(100); SuspendThread(t); memset(&x, 0, sizeof x); x.ContextFlags = CONTEXT_FULL | CONTEXT_DEBUG_REGISTERS; a = GetThreadContext(t, &x);
    b = SetThreadContext(t, &x); fprintf(o, "GetThreadContext %d Eip %08lx, SetThreadContext %d\n", a, x.Eip, b); ResumeThread(t); stop = 1; WaitForSingleObject(t, 3000);
    fclose(o); return 0;
}
