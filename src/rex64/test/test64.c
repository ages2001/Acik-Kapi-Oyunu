/* RetroExtender - REX64: test program for x64: exceptions, threads, locks, thread-local data, long running under interrupts
   by the Retro Driver Consortium (initial development: ages2001), GPL-2.0
   TEST64 [seconds]     compiled by clang (it has __try), only KERNEL32 */
#include <windows.h>
#include <emmintrin.h>
static char line[300]; static HANDLE out; static int bad, count;
static int put(char *d, const char *s) { int n = 0; while (s[n]) d[n] = s[n], n++; return n; }
static int num(char *d, unsigned long long v) { char t[24]; int i = 0, n; do t[i++] = '0' + v % 10; while (v /= 10); n = i; while (i) *d++ = t[--i]; return n; }
static void say(const char *what, unsigned long long v, unsigned long long want)
{
    int n = put(line, what); DWORD w; while (n < 44) line[n++] = ' '; n += num(line + n, v); count++;
    if (v != want) { n += put(line + n, "   WRONG, it should be "); n += num(line + n, want); bad++; } else n += put(line + n, "   right"); line[n++] = '\r'; line[n++] = '\n'; WriteFile(out, line, n, &w, 0);
}
#pragma clang optimize off
static int filt(EXCEPTION_POINTERS *p, DWORD want, int *code) { *code = p->ExceptionRecord->ExceptionCode == want; return p->ExceptionRecord->ExceptionCode == want ? 1 : 0; }
/* (clang protects calls only) */
static __declspec(noinline) void poke(int *p) { *p = 1; }
static __declspec(noinline) int quot(volatile int z) { return 100 / z; }
static __declspec(noinline) void pokec(char *p) { *p = 7; }
static int av(int *p) { int c = 0, r = 0; __try { poke(p); r = 100; } __except (filt(GetExceptionInformation(), 0xC0000005, &c)) { r = 1; } return r * 10 + c; }
static int dz(volatile int z) { int c = 0, r = 0; __try { r = quot(z); r = 5; } __except (filt(GetExceptionInformation(), 0xC0000094, &c)) { r = 1; } return r * 10 + c; }
static int fin; static void inner(int k) { __try { fin++; if (k) RaiseException(0xE0001234, 0, 0, 0); fin += 100; } __finally { fin += 10; } }
static int nest(void) { int c = 0; fin = 0; __try { inner(1); fin += 1000; } __except (filt(GetExceptionInformation(), 0xE0001234, &c)) { fin += c; } return fin; }
static int cont_done; static LONG cont(EXCEPTION_POINTERS *p, char *page) { DWORD o; if (p->ExceptionRecord->ExceptionCode != 0xC0000005 || cont_done++) return 0; return VirtualProtect(page, 4096, PAGE_READWRITE, &o) ? -1 : 0; }
static int again(void) { char *p = VirtualAlloc(0, 4096, MEM_RESERVE | MEM_COMMIT, PAGE_READONLY); int r = 0; __try { pokec(p); r = *p; } __except (cont(GetExceptionInformation(), p)) { r = 1; } VirtualFree(p, 0, MEM_RELEASE); return r; }
static int deep(int n) { volatile char b[3000]; b[0] = (char)n; b[2999] = 1; return n ? deep(n - 1) + b[2999] : 0; }
static int inx(void) { int r = 0; __try { __try { RaiseException(0xE0000001, 0, 0, 0); } __except (1) { r = 1; RaiseException(0xE0000002, 0, 0, 0); } } __except (GetExceptionCode() == 0xE0000002) { r += 2; } return r; }
#pragma clang optimize on
static LONG WINAPI vh(EXCEPTION_POINTERS *p) { if (p->ExceptionRecord->ExceptionCode == 0xE0005555) { p->ContextRecord->Rax = 0; return -1; } return 0; }
static CRITICAL_SECTION cs; static SRWLOCK sr; static CONDITION_VARIABLE cv; static volatile LONG64 plain, locked, srn; static volatile int go; static DWORD tls; static HANDLE ev;
static DWORD WINAPI worker(void *a)
{
    int i; TlsSetValue(tls, a); EnterCriticalSection(&cs); while (!go) SleepConditionVariableCS(&cv, &cs, INFINITE); LeaveCriticalSection(&cs);
    for (i = 0; i < 20000; i++) { EnterCriticalSection(&cs); plain++; LeaveCriticalSection(&cs); InterlockedIncrement64(&locked); if (!(i & 15)) { AcquireSRWLockExclusive(&sr); srn++; ReleaseSRWLockExclusive(&sr); } }
    return TlsGetValue(tls) == a ? (DWORD)(ULONG_PTR)a : 0;
}
static DWORD WINAPI setter(void *a) { Sleep(50); SetEvent(ev); return 77; }
/* all registers hold known values while interrupts come: any that changes is noticed */
static unsigned long long spin(unsigned long long n)
{
    unsigned long long badr = 0;
    __asm__ __volatile__(
        "movq $0x1111111111111111,%%rax\n movq $0x2222222222222222,%%rdx\n movq $0x3333333333333333,%%rsi\n movq $0x4444444444444444,%%rdi\n movq $0x8888888888888888,%%r8\n movq $0x9999999999999999,%%r9\n"
        "movq $0xAAAAAAAAAAAAAAAA,%%r10\n movq $0xBBBBBBBBBBBBBBBB,%%r11\n movq $0xCCCCCCCCCCCCCCCC,%%r12\n movq $0xDDDDDDDDDDDDDDDD,%%r13\n movq $0xEEEEEEEEEEEEEEEE,%%r14\n movq $0xF0F0F0F0F0F0F0F0,%%r15\n"
        "movq %%rax,%%xmm0\n movq %%rdx,%%xmm7\n movq %%r8,%%xmm8\n movq %%r15,%%xmm15\n fldpi\n"
        "1: subq $1,%%rcx\n jnz 1b\n"
        "xorl %%ecx,%%ecx\n movq %%xmm0,%%rbx\n cmpq %%rbx,%%rax\n setne %%cl\n movq %%xmm7,%%rbx\n cmpq %%rbx,%%rdx\n jne 2f\n movq %%xmm8,%%rbx\n cmpq %%rbx,%%r8\n jne 2f\n movq %%xmm15,%%rbx\n cmpq %%rbx,%%r15\n jne 2f\n"
        "movabsq $0x1111111111111111,%%rbx\n cmpq %%rbx,%%rax\n jne 2f\n movabsq $0x3333333333333333,%%rbx\n cmpq %%rbx,%%rsi\n jne 2f\n movabsq $0x4444444444444444,%%rbx\n cmpq %%rbx,%%rdi\n jne 2f\n movabsq $0x9999999999999999,%%rbx\n cmpq %%rbx,%%r9\n jne 2f\n"
        "movabsq $0xAAAAAAAAAAAAAAAA,%%rbx\n cmpq %%rbx,%%r10\n jne 2f\n movabsq $0xBBBBBBBBBBBBBBBB,%%rbx\n cmpq %%rbx,%%r11\n jne 2f\n movabsq $0xCCCCCCCCCCCCCCCC,%%rbx\n cmpq %%rbx,%%r12\n jne 2f\n movabsq $0xDDDDDDDDDDDDDDDD,%%rbx\n cmpq %%rbx,%%r13\n jne 2f\n movabsq $0xEEEEEEEEEEEEEEEE,%%rbx\n cmpq %%rbx,%%r14\n je 3f\n"
        "2: incl %%ecx\n3: fldpi\n fcomip %%st(1),%%st\n je 4f\n incl %%ecx\n4: fstp %%st(0)\n"
        : "=c"(badr) : "0"(n) : "rax", "rbx", "rdx", "rsi", "rdi", "r8", "r9", "r10", "r11", "r12", "r13", "r14", "r15", "xmm0", "xmm7", "xmm8", "xmm15", "cc", "memory");
    return badr;
}
void start(void)
{
    HANDLE h[8]; DWORD w, id, c, t0; int i, sec = 0; unsigned long long s; char *p = GetCommandLineA(); void *v;
    out = GetStdHandle(STD_OUTPUT_HANDLE); while (*p && *p != ' ') p++; while (*p == ' ') p++; while (*p >= '0' && *p <= '9') sec = sec * 10 + *p++ - '0';
    say("write to address 0: handler", av(0), 11); say("write to 700000000000h: handler", av((int*)0x700000000000ull), 11); say("not canonical address: handler", av((int*)0x7000000000000000ull), 11);
    say("division by zero: handler", dz(0), 11); say("finally and except", nest(), 12); say("exception inside a handler", inx(), 3); say("handler repairs the page, goes on", again(), 7);
    v = AddVectoredExceptionHandler(1, vh); RaiseException(0xE0005555, 0, 0, 0); say("vectored handler goes on", 1, 1); RemoveVectoredExceptionHandler(v);
    say("recursion through 600 KB of stack", deep(200), 200);
    InitializeCriticalSection(&cs); InitializeSRWLock(&sr); InitializeConditionVariable(&cv); tls = TlsAlloc(); ev = CreateEventA(0, 0, 0, 0);
    for (i = 0; i < 8; i++) h[i] = CreateThread(0, 0, worker, (void*)(ULONG_PTR)(i + 1), 0, &id);
    Sleep(30); EnterCriticalSection(&cs); go = 1; LeaveCriticalSection(&cs); WakeAllConditionVariable(&cv);
    say("8 threads: all ended", WaitForMultipleObjects(8, h, TRUE, 120000), 0); for (i = 0, s = 0; i < 8; i++) { GetExitCodeThread(h[i], &c); s += c; CloseHandle(h[i]); }
    say("their results (own TLS values)", s, 36); say("counted in a critical section", plain, 160000); say("counted with LOCK XADD", locked, 160000); say("counted in an SRW lock", srn, 10000);
    h[0] = CreateThread(0, 0, setter, 0, 0, &id); say("event from another thread", WaitForSingleObject(ev, 5000), 0); WaitForSingleObject(h[0], INFINITE); GetExitCodeThread(h[0], &c); say("its exit code", c, 77);
    if (sec) { unsigned long long r = 0, k = 0; t0 = GetTickCount(); while (GetTickCount() - t0 < sec * 1000) { r += spin(20000000); k++; } i = put(line, "rounds of 20 million: "); i += num(line + i, k); i += put(line + i, "\r\n"); WriteFile(out, line, i, &w, 0); say("registers changed under interrupts", r, 0); }
    i = num(line, count); i += put(line + i, " tests, "); i += num(line + i, bad); i += put(line + i, " wrong\r\n"); WriteFile(out, line, i, &w, 0); ExitProcess(bad);
}
