/* pollt.c - does a thread come back from a fault with everything it had?
 *     POLLT.EXE SECONDS [OUT.TXT]
 * Threads read a page in a loop; another one takes the right to read it away
 * and gives it back, the way a Java machine stops its threads.  The handler
 * waits and lets the instruction run again.  Every register (and, with SSE2,
 * every XMM register) must be the same afterwards, and the address in the
 * exception record must be the page's.
 * by the Retro Driver Consortium (initial development: ages2001) (RetroExtender test) */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
static BYTE *g_page; static volatile LONG g_stop, g_faults, g_odd, g_regs, g_xmm, g_rounds, g_code; static volatile DWORD g_addr[16], g_eip[16]; static int g_sse;
static LONG filter(EXCEPTION_POINTERS *e)
{
    EXCEPTION_RECORD *r = e->ExceptionRecord; LONG n; BYTE junk[64]; int i;
    InterlockedIncrement(&g_faults);
    if (r->ExceptionCode != EXCEPTION_ACCESS_VIOLATION || r->ExceptionInformation[1] - (DWORD)g_page >= 4096) { n = InterlockedIncrement(&g_odd); if (n < 16) { g_addr[n] = r->ExceptionInformation[1]; g_eip[n] = e->ContextRecord->Eip; g_code = r->ExceptionCode; } }
    for (i = 0; i < 64; i++) junk[i] = (BYTE)(i * 7);
    if (g_sse) __asm__ __volatile__ ("movdqu %0, %%xmm0\n movdqu %0, %%xmm3\n movdqu %0, %%xmm7\n" : : "m"(junk));
    Sleep(0);
    return EXCEPTION_CONTINUE_EXECUTION;
}
/* one turn: registers are filled, the page is read a few hundred times, registers are looked at */
static int turn(DWORD seed)
{
    static __thread int dummy; DWORD o[6]; int bad = 0; (void)dummy;
    __asm__ __volatile__ (
        "pushl %%ebp\n movl %2, %%eax\n movl %1, %%edx\n leal 1(%%edx), %%ebx\n leal 2(%%edx), %%ecx\n leal 3(%%edx), %%esi\n leal 4(%%edx), %%edi\n leal 5(%%edx), %%ebp\n"
        "pushl $300\n 1: testl %%eax, (%%eax)\n decl (%%esp)\n jnz 1b\n addl $4, %%esp\n"
        "movl %%ebp, %%eax\n popl %%ebp\n movl %%eax, 20+%0\n movl %%edx, %0\n movl %%ebx, 4+%0\n movl %%ecx, 8+%0\n movl %%esi, 12+%0\n movl %%edi, 16+%0\n"
        : "=m"(o) : "m"(seed), "m"(g_page) : "eax", "ebx", "ecx", "edx", "esi", "edi", "memory", "cc");
    if (o[0] != seed || o[1] != seed + 1 || o[2] != seed + 2 || o[3] != seed + 3 || o[4] != seed + 4 || o[5] != seed + 5) bad = 1;
    return bad;
}
static int turnx(DWORD seed)
{
    DWORD a[4], b[4], c[4], d[4]; a[0] = seed; a[1] = ~seed; a[2] = seed * 3; a[3] = seed ^ 0x55555555;
    __asm__ __volatile__ ("movdqu %3, %%xmm0\n movdqa %%xmm0, %%xmm3\n movdqa %%xmm0, %%xmm7\n movl %4, %%eax\n movl $300, %%ecx\n 1: testl %%eax, (%%eax)\n decl %%ecx\n jnz 1b\n movdqu %%xmm0, %0\n movdqu %%xmm3, %1\n movdqu %%xmm7, %2\n" : "=m"(b), "=m"(c), "=m"(d) : "m"(a), "m"(g_page) : "eax", "ecx", "memory", "cc");
    return memcmp(a, b, 16) || memcmp(a, c, 16) || memcmp(a, d, 16);
}
/* SEH by hand: GCC has no __try for x86 */
typedef struct REG { struct REG *prev; void *handler; } REG;
static EXCEPTION_DISPOSITION __cdecl hnd(EXCEPTION_RECORD *r, void *f, CONTEXT *c, void *d) { EXCEPTION_POINTERS p; (void)f; (void)d; if (r->ExceptionFlags & 6) return ExceptionContinueSearch; p.ExceptionRecord = r; p.ContextRecord = c; return filter(&p) == EXCEPTION_CONTINUE_EXECUTION ? ExceptionContinueExecution : ExceptionContinueSearch; }
static DWORD WINAPI worker(LPVOID p)
{
    DWORD s = (DWORD)p * 0x1010101; REG reg; int x = (DWORD)p & 1;
    __asm__ __volatile__ ("movl %%fs:0, %0" : "=r"(reg.prev)); reg.handler = hnd; __asm__ __volatile__ ("movl %0, %%fs:0" : : "r"(&reg));
    while (!g_stop) { s += 0x9E3779B9; if (g_sse && x) { if (turnx(s)) InterlockedIncrement(&g_xmm); } else if (turn(s)) InterlockedIncrement(&g_regs); InterlockedIncrement(&g_rounds); }
    __asm__ __volatile__ ("movl %0, %%fs:0" : : "r"(reg.prev)); return 0;
}
int main(int ac, char **av)
{
    HANDLE t[4]; DWORD id, old, t0; int i, n = 0; FILE *f = ac > 2 ? fopen(av[2], "w") : stdout; unsigned a, b, c, d; if (!f) return 1;
    __asm__ __volatile__ ("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(1)); g_sse = (d >> 26 & 1) && !(ac > 3 && av[3][0] == 'n');
    g_page = (BYTE *)VirtualAlloc(NULL, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_READONLY); t0 = GetTickCount();
    for (i = 0; i < 4; i++) t[i] = CreateThread(NULL, 0, worker, (LPVOID)(DWORD)(i + 1), 0, &id);
    while (GetTickCount() - t0 < (DWORD)atoi(av[1]) * 1000) { VirtualProtect(g_page, 4096, PAGE_NOACCESS, &old); if (n & 1) Sleep(1); VirtualProtect(g_page, 4096, PAGE_READONLY, &old); Sleep(n & 2 ? 1 : 0); n++; }
    g_stop = 1; VirtualProtect(g_page, 4096, PAGE_READONLY, &old); for (i = 0; i < 4; i++) WaitForSingleObject(t[i], 5000);
    fprintf(f, "%d times taken away, %ld turns, %ld faults\n%s registers changed: %ld\n%s XMM registers changed: %ld (%s)\n%s other faults: %ld (code %lX)\n", n, g_rounds, g_faults, g_regs ? "FAILED" : "ok    ", g_regs, g_xmm ? "FAILED" : "ok    ", g_xmm, g_sse ? "SSE2" : "not tried", g_odd ? "FAILED" : "ok    ", g_odd, g_code);
    for (i = 1; i < 16 && i <= g_odd; i++) fprintf(f, "   at %08lX, address %08lX\n", g_eip[i], g_addr[i]);
    fclose(f); return g_regs || g_xmm || g_odd;
}
