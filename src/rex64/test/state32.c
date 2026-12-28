/* RetroExtender - REX64: is the 32-bit side as it was?  A 32-bit program that keeps known values in everything the processor has,
   while x64 programs run beside it (REX64.SYS switches the processor to long mode and back in between), and looks whether they stay.
   by the Retro Driver Consortium (initial development: ages2001), GPL-2.0

       STATE32 SECONDS [CHILD...]     each CHILD: a command line that is started again and again and has to end with 0 (or the code in front of it: 85:CMD; ' stands for ")

   One thread each for: general registers and flags, x87 (registers, control and status word), MMX, XMM + MXCSR (Windows 2000 and
   later), segment registers, FS: and TLS, descriptor tables, hardware breakpoints (they must hit every time), heap, memory that comes and goes, children. */
#include <windows.h>
typedef unsigned int u32; typedef unsigned char u8;
void *memset(void *d, int v, size_t n) { u8 *p = d; while (n--) *p++ = (u8)v; return d; }
static volatile LONG stop; static int nt5;
static struct { const char *name; volatile LONG n, bad; char why[160]; } T[16];
static void say(const char *t) { DWORD n; WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), t, lstrlenA(t), &n, 0); }
static void bad(int t, const char *f, u32 a, u32 b, u32 c) { if (InterlockedIncrement((LONG*)&T[t].bad) == 1) wsprintfA(T[t].why, f, a, b, c); }
static void spin(void) { volatile int i; for (i = 0; i < 20000; i++) ; }

/* 0: general registers, flags */
static DWORD WINAPI t_gpr(void *p)
{
    static u32 out[9]; (void)p;
    while (!stop) {
        u32 ok = 0;
        __asm__ __volatile__("pushl %%ebp\n movl $0x11111111,%%eax\n movl $0x22222222,%%ebx\n movl $0x44444444,%%edx\n movl $0x55555555,%%esi\n movl $0x66666666,%%edi\n movl $0x77777777,%%ebp\n movl $300000,%%ecx\n"
            " pushl $0xAD7\n popfl\n"                                 /* CF PF AF ZF SF DF? no: D7h | OF */
            "1: leal -1(%%ecx),%%ecx\n jecxz 2f\n jmp 1b\n"
            "2: pushfl\n movl %%eax,%0\n movl %%ebx,%0+4\n movl %%edx,%0+8\n movl %%esi,%0+12\n movl %%edi,%0+16\n movl %%ebp,%0+20\n popl %0+24\n cld\n popl %%ebp" : "=m"(out) : : "eax", "ebx", "ecx", "edx", "esi", "edi", "memory", "cc");
        if (out[0] != 0x11111111 || out[1] != 0x22222222 || out[2] != 0x44444444 || out[3] != 0x55555555 || out[4] != 0x66666666 || out[5] != 0x77777777) bad(0, "registers %x %x %x", out[0], out[1], out[2]);
        if ((out[6] & 0xCD5) != 0x8D5) bad(0, "flags %x", out[6], 0, 0);
        (void)ok; InterlockedIncrement((LONG*)&T[0].n);
    }
    return 0;
}
/* 1: x87 */
static DWORD WINAPI t_x87(void *p)
{
    static const unsigned short cws[3] = { 0x0F7F, 0x027F, 0x067F }; int k = 0; (void)p;
    while (!stop) {
        unsigned short cw = cws[k++ % 3], cw2, sw; double v[8]; int i;
        __asm__ __volatile__("fninit\n fldcw %0\n fld1\n fldpi\n fldl2e\n fldln2\n fldlg2\n fldl2t\n fldz\n fld1" : : "m"(cw));
        spin(); spin();
        __asm__ __volatile__("fnstcw %0\n fnstsw %1\n fstpl %2\n fstpl %3\n fstpl %4\n fstpl %5\n fstpl %6\n fstpl %7\n fstpl %8\n fstpl %9" : "=m"(cw2), "=m"(sw), "=m"(v[7]), "=m"(v[6]), "=m"(v[5]), "=m"(v[4]), "=m"(v[3]), "=m"(v[2]), "=m"(v[1]), "=m"(v[0]));
        if (cw2 != cw) bad(1, "control word %x, it was %x", cw2, cw, 0);
        if (sw & 0x38DF) bad(1, "status word %x", sw, 0, 0);
        for (i = 0; i < 8; i++) { static const u32 hi[8] = { 0x3FF00000, 0x400921FB, 0x3FF71547, 0x3FE62E42, 0x3FD34413, 0x400A934F, 0, 0x3FF00000 }; if (((u32*)&v[i])[1] != hi[i]) bad(1, "st(%d) %x, it was %x", 7 - i, ((u32*)&v[i])[1], hi[i]); }
        InterlockedIncrement((LONG*)&T[1].n);
    }
    return 0;
}
/* 2: MMX */
static DWORD WINAPI t_mmx(void *p)
{
    (void)p;
    while (!stop) {
        u32 a[16], b[16]; int i; for (i = 0; i < 16; i++) a[i] = 0x01010101u * (i + 1) + T[2].n;
        __asm__ __volatile__("fninit\n movq %0,%%mm0\n movq 8+%0,%%mm1\n movq 16+%0,%%mm2\n movq 24+%0,%%mm3\n movq 32+%0,%%mm4\n movq 40+%0,%%mm5\n movq 48+%0,%%mm6\n movq 56+%0,%%mm7" : : "m"(a));
        spin(); spin();
        __asm__ __volatile__("movq %%mm0,%0\n movq %%mm1,8+%0\n movq %%mm2,16+%0\n movq %%mm3,24+%0\n movq %%mm4,32+%0\n movq %%mm5,40+%0\n movq %%mm6,48+%0\n movq %%mm7,56+%0\n emms" : "=m"(b));
        for (i = 0; i < 16; i++) if (a[i] != b[i]) { bad(2, "mm%d %x, it was %x", i / 2, b[i], a[i]); break; }
        InterlockedIncrement((LONG*)&T[2].n);
    }
    return 0;
}
/* 3: XMM, MXCSR */
static DWORD WINAPI t_xmm(void *p)
{
    (void)p; if (!nt5) { T[3].name = "XMM (not on this Windows)"; return 0; }
    while (!stop) {
        u32 a[32], b[32], m = 0x1F80 | (T[3].n & 3) << 13 | (T[3].n & 1) << 15, m2; int i; for (i = 0; i < 32; i++) a[i] = 0x03010501u * (i + 1) + T[3].n;
        __asm__ __volatile__("ldmxcsr %1\n movups %0,%%xmm0\n movups 16+%0,%%xmm1\n movups 32+%0,%%xmm2\n movups 48+%0,%%xmm3\n movups 64+%0,%%xmm4\n movups 80+%0,%%xmm5\n movups 96+%0,%%xmm6\n movups 112+%0,%%xmm7" : : "m"(a), "m"(m));
        spin(); spin();
        __asm__ __volatile__("stmxcsr %1\n movups %%xmm0,%0\n movups %%xmm1,16+%0\n movups %%xmm2,32+%0\n movups %%xmm3,48+%0\n movups %%xmm4,64+%0\n movups %%xmm5,80+%0\n movups %%xmm6,96+%0\n movups %%xmm7,112+%0" : "=m"(b), "=m"(m2));
        if (m != m2) bad(3, "MXCSR %x, it was %x", m2, m, 0);
        for (i = 0; i < 32; i++) if (a[i] != b[i]) { bad(3, "xmm%d %x, it was %x", i / 4, b[i], a[i]); break; }
        InterlockedIncrement((LONG*)&T[3].n);
    }
    return 0;
}
/* 4: segment registers, FS:, TLS, descriptor tables (one set for each processor) */
static u32 seen[32][8]; static int nseen;
static DWORD WINAPI t_seg(void *p)
{
    u32 s0[6], s[6], self0, self, lim; DWORD tls = TlsAlloc(); (void)p; TlsSetValue(tls, (void*)0x5A5A1234);
#define SEGS(x) __asm__ __volatile__("movl %%cs,%%eax\n movl %%eax,%0\n movl %%ds,%%eax\n movl %%eax,4+%0\n movl %%es,%%eax\n movl %%eax,8+%0\n movl %%fs,%%eax\n movl %%eax,12+%0\n movl %%gs,%%eax\n movl %%eax,16+%0\n movl %%ss,%%eax\n movl %%eax,20+%0" : "=m"(x) : : "eax")
    SEGS(s0); __asm__ __volatile__("movl %%fs:0x18,%0" : "=r"(self0));
    while (!stop) {
        int i; u32 d[8]; struct { unsigned short l; u32 b; } __attribute__((packed)) g, t; unsigned short ld = 0, tr = 0;
        for (i = 0; i < 2000; i++) { __asm__ __volatile__("movl %%fs:0x18,%0" : "=r"(self)); if (self != self0) { bad(4, "FS:18h %x, it was %x", self, self0, 0); break; } }
        SEGS(s); for (i = 0; i < 6; i++) if ((s[i] & 0xffff) != (s0[i] & 0xffff)) bad(4, "segment register %d is %x, it was %x", i, s[i], s0[i]);
        __asm__ __volatile__("lsl %1,%0" : "=r"(lim) : "r"(s0[1])); if (lim != 0xffffffffu) bad(4, "limit of DS %x", lim, 0, 0);
        if (TlsGetValue(tls) != (void*)0x5A5A1234) bad(4, "TLS %x", (u32)TlsGetValue(tls), 0, 0);
        __asm__ __volatile__("sgdt %0\n sidt %1\n sldt %2\n str %3" : "=m"(g), "=m"(t), "=m"(ld), "=m"(tr));
        d[0] = g.b; d[1] = g.l; d[2] = t.b; d[3] = t.l; d[4] = ld; d[5] = tr;
        for (i = 0; i < nseen; i++) if (seen[i][0] == d[0]) break;
        if (i == nseen && nseen < 32) { int k; for (k = 0; k < 6; k++) seen[i][k] = d[k]; nseen++; }
        else if (i < 32) { if (seen[i][1] != d[1] || seen[i][2] != d[2] || seen[i][3] != d[3]) bad(4, "GDT/IDT %x %x %x", d[1], d[2], d[3]); if (seen[i][5] != d[5]) bad(4, "TR %x, it was %x", d[5], seen[i][5], 0); }
        InterlockedIncrement((LONG*)&T[4].n);
    }
    return 0;
}
/* 5: hardware breakpoints: a write to `watch' must be told every time */
static volatile u32 watch; static volatile LONG hits; static LONG mytid;
static EXCEPTION_DISPOSITION __cdecl db_hand(EXCEPTION_RECORD *r, void *f, CONTEXT *c, void *d) { (void)f; (void)d; if (r->ExceptionCode == EXCEPTION_SINGLE_STEP) { hits++; c->Dr6 = 0; return ExceptionContinueExecution; } return ExceptionContinueSearch; }
static DWORD WINAPI t_dbg(void *p)
{
    u32 fr[2]; (void)p; mytid = 1; while (mytid == 1) Sleep(10);
    __asm__ __volatile__("movl %%fs:0,%0" : "=r"(fr[0])); fr[1] = (u32)db_hand; __asm__ __volatile__("movl %0,%%fs:0" : : "r"(fr));
    while (!stop) { LONG h = hits; int i; for (i = 0; i < 50; i++) watch = i; if (hits != h + 50) bad(5, "%d of 50 breakpoints came", hits - h, 0, 0); InterlockedIncrement((LONG*)&T[5].n); }
    __asm__ __volatile__("movl %0,%%fs:0" : : "r"(fr[0])); return 0;
}
/* 6: heap ; 7: memory that comes and goes */
static DWORD WINAPI t_heap(void *p)
{
    static u32 *b[200], n[200]; u32 r = 12345, i, k; HANDLE h = HeapCreate(0, 0, 0); (void)p;
    while (!stop) {
        for (k = 0; k < 200 && !stop; k++) {
            r = r * 1103515245 + 12345; i = (r >> 16) % 200;
            if (b[i]) { u32 q; for (q = 0; q < n[i]; q++) if (b[i][q] != (i * 65537 ^ q)) { bad(6, "block %d, word %d is %x", i, q, b[i][q]); break; } HeapFree(h, 0, b[i]); b[i] = 0; }
            else { u32 q; n[i] = 1 + (r >> 8) % 3000; b[i] = HeapAlloc(h, 0, n[i] * 4); if (b[i]) for (q = 0; q < n[i]; q++) b[i][q] = i * 65537 ^ q; }
        }
        { BOOL (WINAPI *val)(HANDLE, DWORD, LPCVOID) = (void*)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "HeapValidate"); if (val && !val(h, 0, 0)) bad(6, "HeapValidate says no", 0, 0, 0); }
        InterlockedIncrement((LONG*)&T[6].n);
    }
    return 0;
}
static DWORD WINAPI t_mem(void *p)
{
    (void)p;
    while (!stop) {
        u32 i, sz = 0x40000, v = T[7].n * 77777 + 1, *m = VirtualAlloc(0, sz, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE); if (!m) { Sleep(50); continue; }
        for (i = 0; i < sz / 4; i += 256) if (m[i]) { bad(7, "new memory is not empty: %x at %x", m[i], (u32)(m + i), 0); break; }
        for (i = 0; i < sz / 4; i++) m[i] = i ^ v; Sleep(0); for (i = 0; i < sz / 4; i++) if (m[i] != (i ^ v)) { bad(7, "%x at %x, it was %x", m[i], (u32)(m + i), i ^ v); break; }
        VirtualFree(m, 0, MEM_RELEASE); InterlockedIncrement((LONG*)&T[7].n);
    }
    return 0;
}
/* 8 ...: children */
static char *kids[8];
static DWORD WINAPI t_kid(void *p)
{
    int k = (int)p; u32 want = 0; char *c = kids[k], line[600]; char *q = c; u32 v = 0; while (*q >= '0' && *q <= '9') v = v * 10 + *q++ - '0'; if (q > c && *q == ':') { want = v; c = q + 1; }
    while (!stop) {
        STARTUPINFOA s; PROCESS_INFORMATION i; DWORD code = 0, w; HANDLE nul; SECURITY_ATTRIBUTES sa; ZeroMemory(&s, sizeof s); s.cb = sizeof s; sa.nLength = sizeof sa; sa.lpSecurityDescriptor = 0; sa.bInheritHandle = TRUE;
        nul = CreateFileA("NUL", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, 0); s.dwFlags = STARTF_USESTDHANDLES; s.hStdInput = s.hStdOutput = s.hStdError = nul;
        lstrcpyA(line, c); if (!CreateProcessA(0, line, 0, 0, TRUE, 0, 0, 0, &s, &i)) { bad(8 + k, "not started, error %d", GetLastError(), 0, 0); CloseHandle(nul); Sleep(500); continue; }
        w = WaitForSingleObject(i.hProcess, 90000); if (w) { bad(8 + k, "does not end", 0, 0, 0); TerminateProcess(i.hProcess, 99); } else { GetExitCodeProcess(i.hProcess, &code); if (code != want) bad(8 + k, "ends with %x, not %x", code, want, 0); }
        CloseHandle(i.hThread); CloseHandle(i.hProcess); CloseHandle(nul); InterlockedIncrement((LONG*)&T[8 + k].n);
    }
    return 0;
}
static int num(const char *c) { int v = 0; while (*c >= '0' && *c <= '9') v = v * 10 + *c++ - '0'; return v; }
#define atoi num
#define ExitWith(x) ExitProcess(x)
static int run(int ac, char **av)
{
    static LPTHREAD_START_ROUTINE f[8] = { t_gpr, t_x87, t_mmx, t_xmm, t_seg, t_dbg, t_heap, t_mem }; static const char *const nm[8] = { "registers, flags", "x87", "MMX", "XMM, MXCSR", "segments, FS, TLS, tables", "hardware breakpoints", "heap", "memory" };
    HANDLE h[16]; DWORD id, n = 0, i, v = GetVersion(); char b[400]; int wrong = 0, secs = ac > 1 ? atoi(av[1]) : 10; CONTEXT c;
    if (ac > 1 && av[1][0] == '/') { volatile double x = 1; for (i = 0; i < 200000; i++) x = x * 1.0000001; return x > 1.02 && x < 1.0203 ? 85 : 1; }      /* /C: a child that computes something */
    nt5 = LOBYTE(LOWORD(v)) >= 5; SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    for (i = 0; i < 8; i++) { T[i].name = nm[i]; h[n++] = CreateThread(0, 0, f[i], 0, 0, &id); }
    ZeroMemory(&c, sizeof c); while (!mytid) Sleep(10); SuspendThread(h[5]); c.ContextFlags = CONTEXT_DEBUG_REGISTERS; c.Dr0 = (DWORD)&watch; c.Dr7 = 0x000D0001; if (!SetThreadContext(h[5], &c)) bad(5, "SetThreadContext: error %d", GetLastError(), 0, 0); mytid = 2; ResumeThread(h[5]);
    for (i = 0; (int)i < ac - 2 && i < 8; i++) { char *q; for (q = av[i + 2]; *q; q++) if (*q == '\'') *q = '"'; kids[i] = av[i + 2]; T[8 + i].name = kids[i]; h[n++] = CreateThread(0, 0, t_kid, (void*)i, 0, &id); }
    Sleep(secs * 1000); stop = 1; for (i = 0; i < n; i++) if (WaitForSingleObject(h[i], 100000)) say("a thread does not end\r\n");
    for (i = 0; i < n; i++) { wsprintfA(b, "%-44s %7ld rounds, %ld wrong  %s\r\n", T[i].name, T[i].n, T[i].bad, T[i].why); say(b); wrong += T[i].bad != 0; }
    wsprintfA(b, "%d processors' tables seen, %d kinds wrong\r\n", nseen, wrong); say(b); return wrong;
}
/* (no C runtime: NT 3.1 has no MSVCRT.DLL) */
void start(void)
{
    static char *av[16]; char *p = GetCommandLineA(); int ac = 0;
    while (*p && ac < 15) { while (*p == ' ') p++; if (!*p) break; if (*p == '"') { av[ac++] = ++p; while (*p && *p != '"') p++; } else { av[ac++] = p; while (*p && *p != ' ') p++; } if (*p) *p++ = 0; }
    ExitProcess(run(ac, av));
}
