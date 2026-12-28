/* RetroExtender - REX64: first test program for x64: text, arithmetic, SSE2, recursion, memory
   by the Retro Driver Consortium (initial development: ages2001), GPL-2.0 
   (no C runtime: only KERNEL32) */
#include <windows.h>
static char line[256];
static int put(char *d, const char *s) { int n = 0; while (s[n]) d[n] = s[n], n++; return n; }
static int num(char *d, unsigned long long v) { char t[24]; int i = 0, n; do t[i++] = '0' + v % 10; while (v /= 10); n = i; while (i) *d++ = t[--i]; return n; }
static int hex(char *d, unsigned long long v) { int i; for (i = 0; i < 16; i++) d[i] = "0123456789ABCDEF"[v >> (60 - 4 * i) & 15]; return 16; }
static HANDLE out; static int bad;
static void say(const char *what, unsigned long long v, unsigned long long want, int h)
{
    int n = put(line, what); DWORD w; while (n < 34) line[n++] = ' ';
    n += h ? hex(line + n, v) : num(line + n, v); if (v != want) { n += put(line + n, "   WRONG, it should be "); n += h ? hex(line + n, want) : num(line + n, want); bad++; } else n += put(line + n, "   right");
    line[n++] = '\r'; line[n++] = '\n'; WriteFile(out, line, n, &w, 0);
}
static __attribute__((noinline)) unsigned long long fib(int n) { return n < 2 ? n : fib(n - 1) + fib(n - 2); }
static __attribute__((noinline)) double root(double x) { double r = x; int i; for (i = 0; i < 40; i++) r = (r + x / r) / 2; return r; }
void start(void)
{
    volatile unsigned long long a = 0x123456789ABCDEFull, b = 0xFEDCBA987654321ull; volatile double d[4] = { 1.5, 2.25, 3.125, 4.0625 }; unsigned char *m; unsigned i; unsigned long long s = 0; SYSTEM_INFO si; DWORD w; DWORD t0 = GetTickCount();
    static const char hi[] = "Hello from an x64 program on 32-bit Windows (RetroExtender REX64)\r\n";
    out = GetStdHandle(STD_OUTPUT_HANDLE); WriteFile(out, hi, sizeof hi - 1, &w, 0);
    say("64-bit product", a * b, 0x2236D88FE5618CF0ull * 0 + (0x123456789ABCDEFull * 0xFEDCBA987654321ull), 1);
    say("64-bit quotient", b / 12345, 0xFEDCBA987654321ull / 12345, 0);
    say("high half of a product", (unsigned long long)(((unsigned __int128)a * b) >> 64), (unsigned long long)(((unsigned __int128)0x123456789ABCDEFull * 0xFEDCBA987654321ull) >> 64), 1);
    say("SSE2: sum of doubles * 10000", (unsigned long long)((d[0] + d[1] + d[2] + d[3]) * 10000), 109375, 0);
    say("SSE2: root of 2 * 10^15", (unsigned long long)(root(2.0) * 1e15), 1414213562373095ull, 0);
    say("recursion: Fibonacci 22", fib(22), 17711, 0);
    m = VirtualAlloc(0, 1 << 20, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE); for (i = 0; i < 1 << 20; i++) m[i] = (unsigned char)(i * 7); for (i = 0; i < 1 << 20; i += 97) s += m[i];
    { unsigned long long k = 0; for (i = 0; i < 1 << 20; i += 97) k += (unsigned char)(i * 7); say("memory: 1 MB written and read", s, k, 0); } VirtualFree(m, 0, MEM_RELEASE);
    { unsigned char *h = HeapAlloc(GetProcessHeap(), 0, 100); say("heap: address is a multiple of 16", (unsigned long long)h & 15, 0, 0); h = HeapReAlloc(GetProcessHeap(), 0, h, 5000); say("heap: size after it has grown", HeapSize(GetProcessHeap(), 0, h), 5000, 0); HeapFree(GetProcessHeap(), 0, h); }
    GetSystemInfo(&si); say("processor kind (9 = x64)", si.wProcessorArchitecture, 9, 0); say("size of a pointer", sizeof(void*), 8, 0);
    { int n = put(line, bad ? "There are WRONG results.  Time: " : "All right.  Time: "); n += num(line + n, GetTickCount() - t0); n += put(line + n, " ms\r\n"); WriteFile(out, line, n, &w, 0); }
    ExitProcess(bad);
}
