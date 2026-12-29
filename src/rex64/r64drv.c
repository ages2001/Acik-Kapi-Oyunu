/*
 * RetroExtender - REX64.EXE: the engine for processors with long mode: the
 * driver REX64.SYS runs the program's code, this part finds its memory.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 *
 * The driver starts with an empty address space.  At each page fault the
 * page is looked up in this process and handed to the driver, 64 KB at a
 * time where the memory goes on that far.  When Windows gives memory back or
 * changes its protection - also inside its own heap functions - the driver
 * has to forget it: functions of the 32-bit NTDLL are watched for that in
 * this process.  The kernel also takes memory away by itself (a picture's
 * bits with DeleteObject, the view of a font): so what gets new memory
 * forgets first what was there before.
 */
#include "r64.h"
#include "sys/r64sys.h"
#include <winsvc.h>
#define memcmp(a, b, n) xcmp(a, b, n)
#include "../common/rexfresh.h"

static HANDLE drv; static u32 bits[1536];                       /* 64 KB pieces the driver has (up to 3 GB: Windows 9x) */
static u32 hostend = 0x7fff0000u;
int r64_direct;

static u32 ctl(u32 code, void *in, u32 n, void *out, u32 on) { DWORD k; return DeviceIoControl(drv, code, in, n, out, on, &k, 0) ? 0 : GetLastError(); }
/* What VirtualQuery has said about large pieces.  Windows finds the end of a piece page by page, with a lock for each: for a library of 182 MB
 * that is 45000 steps for every 64 KB that x64 code touches first.  Measured on 2000 with Firefox 162: three quarters of the time.  Only "yes" is
 * taken from here; every change of memory in this process passes drv_forget */
static struct { u32 lo, hi, p; } big[16]; static volatile LONG biglock; static volatile u32 biggen; static u32 bigat;
static void biglk(void) { while (InterlockedExchange(&biglock, 1)) Sleep(0); }
static int big_ask(u32 h, u32 *lo, u32 *hi, u32 *p) { int i, r = 0; biglk(); for (i = 0; i < 16; i++) if (h >= big[i].lo && h < big[i].hi) { *lo = big[i].lo; *hi = big[i].hi; *p = big[i].p; r = 1; break; } biglock = 0; return r; }
static void big_put(u32 lo, u32 hi, u32 p, u32 gen) { int i; if (hi - lo < 0x100000 || (r64_ver() >> 31)) return; biglk();        /* (Windows 9x: memory goes away without a function that can be watched) */
    if (gen == biggen) { for (i = 0; i < 16; i++) if (big[i].lo >= lo && big[i].hi <= hi) big[i].lo = big[i].hi = 0; i = bigat++ & 15; big[i].lo = lo; big[i].hi = hi; big[i].p = p; } biglock = 0; }
static void big_drop(u32 lo, u32 hi) { int i; biglk(); biggen++; for (i = 0; i < 16; i++) if (big[i].lo < hi && big[i].hi > lo) { if (lo > big[i].lo && lo - big[i].lo >= big[i].hi - (hi < big[i].hi ? hi : big[i].hi)) big[i].hi = lo & ~0xfffu; else if (hi < big[i].hi) big[i].lo = (hi + 0xfff) & ~0xfffu; else big[i].lo = big[i].hi = 0; } biglock = 0; }
void drv_forget(u32 host, u32 n)                                /* [host, host + n) of this process */
{
    u64 r[2]; u32 i, any = 0; int k; DWORD e;
    if (!r64_direct || !n || host >= hostend) return;
    if (n > hostend - host) n = hostend - host; big_drop(host, host + n);
    for (i = host >> 16; i <= (host + n - 1) >> 16; i++) if (bits[i >> 5] >> (i & 31) & 1) { any = 1; break; }
    if (!any) return;
    e = GetLastError();
    r[0] = host & ~0xfffu; r[1] = (u64)host + n; ctl(R64_UNMAP, r, 16, 0, 0);
    for (k = 0; k < r64_nwin; k++) { u32 a = r64_win[k].host, z = (u32)(r64_win[k].hi - r64_win[k].lo); if (host < a + z && host + n > a) { u32 lo = host > a ? host : a, hi = host + n < a + z ? host + n : a + z; r[0] = r64_win[k].lo + (lo - a); r[1] = r64_win[k].lo + (hi - a); ctl(R64_UNMAP, r, 16, 0, 0); } }
    SetLastError(e);
}

/* ---- NtFreeVirtualMemory, NtUnmapViewOfSection, NtProtectVirtualMemory, NtAllocateVirtualMemory, NtMapViewOfSection of this process ---- */
static u32 tramp[7] __attribute__((used)); static u8 *trp;
typedef LONG (__stdcall *F4)(HANDLE, void**, u32*, u32); typedef LONG (__stdcall *F2)(HANDLE, void*); typedef LONG (__stdcall *F5)(HANDLE, void**, u32*, u32, u32*);
static u32 region(u32 a) { MEMORY_BASIC_INFORMATION m; u32 b = a, n = 0; while (VirtualQuery((void*)b, &m, sizeof m) && (u32)m.AllocationBase == a) { n += m.RegionSize; b += m.RegionSize; } return n; }
/* A thread of Windows NT 3.1 to 2000 that ends frees its stack while it stands on some hundred bytes in its TEB: far too few for
 * what is done here (measured on 2000 and NT 3.1: the process was gone without a word, exit code 80h, from CSRSS).  This one then
 * works on a stack of its own, one thread at a time. */
static volatile u32 slock __attribute__((used)), ssave __attribute__((used)); static u8 sstk[0x4000] __attribute__((aligned(16), used));
static void __stdcall free_pre(HANDLE p, void **b, u32 *n, u32 t) __asm__("_r64_free_pre");
static void __attribute__((used)) __stdcall free_pre(HANDLE p, void **b, u32 *n, u32 t) { if (p == (HANDLE)-1) { u32 a = (u32)*b, z = *n; if (!z || (t & MEM_RELEASE)) z = region(a); drv_forget(a, z); } }
void h_free(void) __asm__("_r64_h_free");
__asm__(".text\n.globl _r64_h_free\n_r64_h_free:\n cmpl %fs:4,%esp\n jae 1f\n cmpl %fs:8,%esp\n jb 1f\n"
    " pushl 16(%esp)\n pushl 16(%esp)\n pushl 16(%esp)\n pushl 16(%esp)\n call _r64_free_pre\n jmp *_tramp\n"
    "1: movl $1,%eax\n xchgl %eax,_slock\n testl %eax,%eax\n jz 2f\n pause\n jmp 1b\n"
    "2: movl %esp,_ssave\n movl $_sstk+0x4000,%esp\n movl _ssave,%eax\n pushl 16(%eax)\n pushl 12(%eax)\n pushl 8(%eax)\n pushl 4(%eax)\n call _r64_free_pre\n"
    " movl _ssave,%esp\n movl $0,_slock\n jmp *_tramp\n");
/* XP has the kernel free the stack of a thread that ends: it is forgotten here, before */
static LONG __stdcall h_tthr(HANDLE t, u32 code)
{
    MEMORY_BASIC_INFORMATION m; u32 sp = (u32)&t, lo, hi; __asm__ __volatile__("movl %%fs:4,%0\n movl %%fs:8,%1" : "=r"(hi), "=r"(lo));
    if ((t == (HANDLE)-2 || !t) && sp >= lo && sp < hi && VirtualQuery((void*)sp, &m, sizeof m)) drv_forget((u32)m.AllocationBase, region((u32)m.AllocationBase));
    return ((F2)tramp[4])(t, (void*)code);
}
static LONG __stdcall h_unmap(HANDLE p, void *b) { if (p == (HANDLE)-1) { MEMORY_BASIC_INFORMATION m; if (VirtualQuery(b, &m, sizeof m)) drv_forget((u32)m.AllocationBase, region((u32)m.AllocationBase)); } return ((F2)tramp[1])(p, b); }
static LONG __stdcall h_prot(HANDLE p, void **b, u32 *n, u32 w, u32 *o) { LONG r = ((F5)tramp[2])(p, b, n, w, o); if (p == (HANDLE)-1 && r >= 0) drv_forget((u32)*b, *n); return r; }
static LONG __stdcall h_term(HANDLE p, u32 code)                 /* (REX64_LEVEL=2: who ends the process) */
{
    u32 *sp = (u32*)&p - 1, i, k = 0; char nm[MAX_PATH]; if (p == 0 || p == (HANDLE)-1) { trace("NtTerminateProcess(%x, %x)", p, code);
        for (i = 0; i < 700 && k < 24 && !IsBadReadPtr(sp + i, 4); i++) { MEMORY_BASIC_INFORMATION m; if (sp[i] > 0x10000 && VirtualQuery((void*)sp[i], &m, sizeof m) && m.Type == 0x1000000 && GetModuleFileNameA(m.AllocationBase, nm, MAX_PATH)) { trace("  [%x] %x %s", i * 4, sp[i] - (u32)m.AllocationBase, nm); k++; } } }
    return ((F2)tramp[3])(p, (void*)code);
}
/* New memory: nothing old may be known there.  Measured with Firefox on XP: 0F5000h bytes of a DIB section had gone with DeleteObject (the kernel's
 * work, no call of NTDLL), the allocator got the address, x64 code wrote to the old pages and later found the new ones empty. */
typedef LONG (__stdcall *F6)(HANDLE, void**, u32, u32*, u32, u32); typedef LONG (__stdcall *F10)(HANDLE, HANDLE, void**, u32, u32, void*, u32*, u32, u32, u32);
static LONG __stdcall h_alloc(HANDLE p, void **b, u32 z, u32 *n, u32 t, u32 w) { LONG r = ((F6)tramp[5])(p, b, z, n, t, w); if (p == (HANDLE)-1 && r >= 0) big_drop((u32)*b, (u32)*b + *n); if (p == (HANDLE)-1 && r >= 0 && ((t & MEM_RESERVE) || !(w & (PAGE_READWRITE | PAGE_EXECUTE_READWRITE)))) drv_forget((u32)*b, *n); return r; }
static LONG __stdcall h_map(HANDLE s, HANDLE p, void **b, u32 z, u32 c, void *o, u32 *n, u32 i, u32 t, u32 w) { LONG r = ((F10)tramp[6])(s, p, b, z, c, o, n, i, t, w); if (p == (HANDLE)-1 && r >= 0) drv_forget((u32)*b, *n); return r; }
/* the whole piece an address is in goes or has come without NTDLL (r64usr.c: pictures) */
int drv_marked(u32 a) { return a < hostend && r64_direct ? bits[a >> 21] >> (a >> 16 & 31) & 1 : 0; }
void drv_gone(u32 a) { MEMORY_BASIC_INFORMATION m; if (r64_direct && a && VirtualQuery((void*)a, &m, sizeof m) && m.AllocationBase) drv_forget((u32)m.AllocationBase, region((u32)m.AllocationBase)); }
/* the function in NTDLL itself, from its own table: GetProcAddress may answer with REXSHIM's (NtAllocateVirtualMemory on NT 3.1), which calls this one in its turn */
static u8 *ntcode(const char *name)
{
    u8 *b = (u8*)GetModuleHandleA("NTDLL.DLL"), *d = b + *(u32*)(b + 0x3C) + 24 + 96; u32 *x = (u32*)(b + *(u32*)d), i, r;
    for (i = 0; i < x[6]; i++) if (!lstrcmpA((char*)b + ((u32*)(b + x[8]))[i], name)) { r = ((u32*)(b + x[7]))[((u16*)(b + x[9]))[i]]; return r - *(u32*)d < *(u32*)(d + 4) ? 0 : b + r; }
    return 0;
}
static int hook(int i, const char *name, void *to)
{
    u8 *f = ntcode(name); DWORD o; if (!f || f[0] != 0xB8) { trace("NTDLL!%s at %x begins with %x %x", name, f, f ? *(u32*)f : 0, f ? *(u32*)(f + 4) : 0); return 0; }                  /* mov eax, service number: every NT for x86 */
    xcpy(trp, f, 5); trp[5] = 0xE9; *(u32*)(trp + 6) = (u32)(f + 5) - (u32)(trp + 10); tramp[i] = (u32)trp; trp += 16;
    if (!VirtualProtect(f, 5, PAGE_EXECUTE_READWRITE, &o)) return 0;
    f[0] = 0xE9; *(u32*)(f + 1) = (u32)to - (u32)(f + 5); VirtualProtect(f, 5, o, &o); return 1;
}

/* ---- the service ---- */
/* REX64.SYS goes to SYSTEM32\DRIVERS, where only an administrator writes, and becomes a service that starts when it is asked
 * for; everybody may start it, so x64 programs of a user without rights run on the processor too. */
typedef BOOL (WINAPI *MOVEX)(LPCSTR, LPCSTR, DWORD);
static FARPROC adv(const char *n) { HMODULE a = LoadLibraryA("ADVAPI32.DLL"); return GetProcAddress(a, n); }
static u32 same(const char *a, const char *b)                   /* the same bytes in both files? */
{
    HANDLE f = CreateFileA(a, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0), g = CreateFileA(b, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0); static u8 x[4096], y[4096]; DWORD n, m, i; u32 r = f != INVALID_HANDLE_VALUE && g != INVALID_HANDLE_VALUE;
    while (r) { if (!ReadFile(f, x, sizeof x, &n, 0) || !ReadFile(g, y, sizeof y, &m, 0) || n != m) r = 0; for (i = 0; r && i < n; i++) if (x[i] != y[i]) r = 0; if (r && !n) break; }
    if (f != INVALID_HANDLE_VALUE) CloseHandle(f); if (g != INVALID_HANDLE_VALUE) CloseHandle(g); return r;
}
static void svc_paths(char *src, char *dst) { fmt(src, MAX_PATH, "%sREX64.SYS", r64_dir); GetSystemDirectoryA(dst, MAX_PATH - 20); lstrcatA(dst, "\\drivers\\REX64.SYS"); }
static void everybody(SC_HANDLE s)                              /* the service's rights: all may ask for it and start it, administrators everything */
{
    BOOL (WINAPI *set)(SC_HANDLE, SECURITY_INFORMATION, PSECURITY_DESCRIPTOR) = (void*)adv("SetServiceObjectSecurity"); SECURITY_DESCRIPTOR d; static u32 acl[64]; ACL *l = (ACL*)acl; int i;
    BOOL (WINAPI *sid)(PSID_IDENTIFIER_AUTHORITY, BYTE, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, PSID*) = (void*)adv("AllocateAndInitializeSid"); BOOL (WINAPI *ini)(ACL*, DWORD, DWORD) = (void*)adv("InitializeAcl"); BOOL (WINAPI *add)(ACL*, DWORD, DWORD, PSID) = (void*)adv("AddAccessAllowedAce");
    BOOL (WINAPI *isd)(PSECURITY_DESCRIPTOR, DWORD) = (void*)adv("InitializeSecurityDescriptor"); BOOL (WINAPI *dac)(PSECURITY_DESCRIPTOR, BOOL, ACL*, BOOL) = (void*)adv("SetSecurityDescriptorDacl");
    static const struct { u8 auth; u8 n; u32 a, b, rights; } w[3] = { { 5, 2, 32, 544, SERVICE_ALL_ACCESS }, { 5, 1, 18, 0, SERVICE_ALL_ACCESS }, { 1, 1, 0, 0, SERVICE_START | SERVICE_QUERY_STATUS | SERVICE_QUERY_CONFIG | READ_CONTROL } };
    if (!set || !sid || !ini || !add || !isd || !dac || !ini(l, sizeof acl, ACL_REVISION)) return;
    for (i = 0; i < 3; i++) { SID_IDENTIFIER_AUTHORITY au = { { 0, 0, 0, 0, 0, 0 } }; PSID p; au.Value[5] = w[i].auth; if (!sid(&au, w[i].n, w[i].a, w[i].b, 0, 0, 0, 0, 0, 0, &p) || !add(l, ACL_REVISION, w[i].rights, p)) return; }
    if (isd(&d, SECURITY_DESCRIPTOR_REVISION) && dac(&d, TRUE, l, FALSE) && !set(s, DACL_SECURITY_INFORMATION, &d)) trace("REX64.SYS: the service's rights stay (error %d)", GetLastError());
}
static void svc_stop(SC_HANDLE s)
{
    BOOL (WINAPI *ctls)(SC_HANDLE, DWORD, LPSERVICE_STATUS) = (void*)adv("ControlService"); BOOL (WINAPI *qs)(SC_HANDLE, LPSERVICE_STATUS) = (void*)adv("QueryServiceStatus"); SERVICE_STATUS st; int i;
    if (ctls && qs && ctls(s, SERVICE_CONTROL_STOP, &st)) for (i = 0; i < 50 && qs(s, &st) && st.dwCurrentState != SERVICE_STOPPED; i++) Sleep(100);
}
static BOOL starting(SC_HANDLE s)                               /* another program starts it in this moment: until that is done (the answer to StartService is already "runs") */
{
    BOOL (WINAPI *qs)(SC_HANDLE, LPSERVICE_STATUS) = (void*)adv("QueryServiceStatus"); SERVICE_STATUS st; int i;
    for (i = 0; qs && i < 500 && qs(s, &st) && st.dwCurrentState == SERVICE_START_PENDING; i++) Sleep(20);
    return TRUE;
}
/* what 0: started, put in place first where it is not (a program asks); 1: put in place, a newer file replaces the old one (Setup);
 * 2: taken away (Uninstall).  1 = it runs (2: it is gone) */
int drv_service(int what)
{
    char src[MAX_PATH], dst[MAX_PATH]; SC_HANDLE m, s; int r = 0; DWORD e = 0;
    SC_HANDLE (WINAPI *open)(LPCSTR, LPCSTR, DWORD) = (void*)adv("OpenSCManagerA"); SC_HANDLE (WINAPI *mk)(SC_HANDLE, LPCSTR, LPCSTR, DWORD, DWORD, DWORD, DWORD, LPCSTR, LPCSTR, LPDWORD, LPCSTR, LPCSTR, LPCSTR) = (void*)adv("CreateServiceA");
    SC_HANDLE (WINAPI *os)(SC_HANDLE, LPCSTR, DWORD) = (void*)adv("OpenServiceA"); BOOL (WINAPI *st)(SC_HANDLE, DWORD, LPCSTR*) = (void*)adv("StartServiceA"); BOOL (WINAPI *cl)(SC_HANDLE) = (void*)adv("CloseServiceHandle"); BOOL (WINAPI *del)(SC_HANDLE) = (void*)adv("DeleteService");
    BOOL (WINAPI *cf)(SC_HANDLE, DWORD, DWORD, DWORD, LPCSTR, LPCSTR, LPDWORD, LPCSTR, LPCSTR, LPCSTR, LPCSTR) = (void*)adv("ChangeServiceConfigA");
    if (!open || !mk || !os || !st || !cl || !del) return 0;     /* (Windows 9x) */
    svc_paths(src, dst);
    if (!what && (m = open(0, 0, SC_MANAGER_CONNECT)) != 0) {
        if ((s = os(m, "REX64", SERVICE_START | SERVICE_QUERY_STATUS)) != 0) { r = st(s, 0, 0); if (!r) { e = GetLastError(); r = e == ERROR_SERVICE_ALREADY_RUNNING && starting(s); } cl(s); }
        cl(m); if (r) return 1; if (e) trace("REX64.SYS: not started (error %d)", e);
    }
    m = open(0, 0, SC_MANAGER_CREATE_SERVICE | SC_MANAGER_CONNECT); if (!m) { trace("REX64.SYS: no right to install it (error %d)", GetLastError()); return 0; }
    s = os(m, "REX64", SERVICE_ALL_ACCESS);
    if (what == 2) {
        MOVEX mv = k32("MoveFileExA");
        r = 1; if (s) { svc_stop(s); if (!del(s)) r = 0; cl(s); }
        if (GetFileAttributesA(dst) != 0xffffffff && !DeleteFileA(dst)) { r = 0; if (mv) mv(dst, 0, MOVEFILE_DELAY_UNTIL_REBOOT); }
        cl(m); return r;
    }
    if (GetFileAttributesA(src) == 0xffffffff) { trace("no REX64.SYS beside REX64.EXE"); if (s) cl(s); cl(m); return 0; }
    if (!same(src, dst)) {
        if (s) svc_stop(s);
        if (!CopyFileA(src, dst, FALSE)) {                      /* in use by a program: the new one waits for the next start of Windows */
            char nw[MAX_PATH]; MOVEX mv = k32("MoveFileExA"); e = GetLastError(); lstrcpyA(nw, dst); lstrcpyA(nw + lstrlenA(nw) - 3, "NEW");
            if (GetFileAttributesA(dst) == 0xffffffff || !mv || !CopyFileA(src, nw, FALSE) || !mv(nw, dst, MOVEFILE_REPLACE_EXISTING | MOVEFILE_DELAY_UNTIL_REBOOT)) trace("REX64.SYS: not copied to %s (error %d)", dst, e);
        }
    }
    if ((u8)r64_ver() < 4) { int n = rexfr_to_disk(dst); if (n) trace("REX64.SYS: the disk had something older than the cache (%d)", n); }      /* (NT 3.1 made the driver's image from the disk before the cache was written: STOP 1E in its first instruction, twelve sectors of zeros) */
    if (!s) s = mk(m, "REX64", "RetroExtender: x64 programs", SERVICE_ALL_ACCESS, SERVICE_KERNEL_DRIVER, SERVICE_DEMAND_START, SERVICE_ERROR_NORMAL, dst, 0, 0, 0, 0, 0);      /* (a plain path: the service manager makes the kernel's name of it) */
    else if (cf) cf(s, SERVICE_NO_CHANGE, SERVICE_DEMAND_START, SERVICE_NO_CHANGE, dst, 0, 0, 0, 0, 0, 0);       /* (one of an older REX64, beside REX64.EXE) */
    if (!s && GetLastError() == ERROR_SERVICE_EXISTS) { int i; for (i = 0; !s && i < 50; i++) { s = os(m, "REX64", SERVICE_ALL_ACCESS); if (!s) { if (GetLastError() != ERROR_SERVICE_DOES_NOT_EXIST) break; Sleep(20); } } }       /* a second x64 program, started in the same moment, made it */
    if (!s) trace("REX64.SYS: service not made (error %d)", GetLastError());
    else { everybody(s); r = st(s, 0, 0); if (!r) { e = GetLastError(); r = e == ERROR_SERVICE_ALREADY_RUNNING && starting(s); if (!r) trace("REX64.SYS: not started (error %d)", e); } cl(s); }
    cl(m); return r;
}
int long_mode(void)                                             /* has the processor it? */
{
    u32 a, b, c, d;
    __asm__ __volatile__("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "0"(0x80000000u)); if (a < 0x80000001u) return 0;
    __asm__ __volatile__("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "0"(0x80000001u)); return d >> 29 & 1;
}
static u32 by0[8];
int drv_start(void)                                             /* 1: programs run on the processor itself */
{
    u32 e, most; R64QUERY q; MEMORYSTATUS ms; int i;
    static const char *const why[] = { "", "the processor has no long mode", "too many processors", "no memory for its tables", "no contiguous memory" };
    if (!long_mode()) { trace("the processor has no long mode: interpreter"); return 0; }
    if (r64_ver() >> 31) {                                      /* Windows 9x: REX64.VXD beside this program, loaded by CreateFile, gone with its last handle.  First step: only when REX64_VXD=1 asks for it (docs/REX64.md) */
        char p[MAX_PATH + 8], v[4]; if (!GetEnvironmentVariableA("REX64_VXD", v, 4) || v[0] != '1') { trace("interpreter (REX64_VXD=1: REX64.VXD)"); return 0; }
        fmt(p, sizeof p, "\\\\.\\%sREX64.VXD", r64_dir); drv = CreateFileA(p, 0, 0, 0, OPEN_EXISTING, FILE_FLAG_DELETE_ON_CLOSE, 0); if (drv == INVALID_HANDLE_VALUE) { trace("%s: not loaded (error %d): interpreter", p, GetLastError()); return 0; }
        if ((e = ctl(R64_QUERY, 0, 0, &q, sizeof q)) || q.version != R64_VERSION || !q.longmode) { trace("REX64.VXD cannot work here: %s (error %d): interpreter", e ? "no answer" : q.version != R64_VERSION ? "another version" : why[q.why < 5 ? q.why : 0], e); CloseHandle(drv); return 0; }
        ms.dwLength = sizeof ms; GlobalMemoryStatus(&ms); most = (u32)(ms.dwTotalPhys >> 12) / 3;
        if ((e = ctl(R64_OPEN, &most, 4, 0, 0)) != 0) { trace("REX64.VXD: no address space (error %d): interpreter", e); CloseHandle(drv); return 0; }
        hostend = 0xC0000000u; r64_nx = 0;      /* (Windows 9x does not keep apart what may run) */ r64_seed = q.seed; r64_direct = 1; trace("REX64.VXD: long mode, at most %d pages", most); return 1;
    }
    /* overlapped: with a handle that is not, Windows lets one thread in after the other, and a thread is "in" as long as x64 code runs.  The driver
       ends each request before it returns, so nothing has to be waited for */
    for (i = 0; i < 2; i++) { drv = CreateFileA("\\\\.\\REX64", GENERIC_READ | GENERIC_WRITE, 0, 0, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, 0); if (drv != INVALID_HANDLE_VALUE || i || !drv_service(0)) break; }
    if (drv == INVALID_HANDLE_VALUE) { trace("no driver REX64.SYS (error %d): interpreter", GetLastError()); return 0; }
    if ((e = ctl(R64_QUERY, 0, 0, &q, sizeof q)) || q.version != R64_VERSION || !q.longmode) { trace("REX64.SYS cannot work here: %s (error %d): interpreter", e ? "no answer" : q.version != R64_VERSION ? "another version" : why[q.why < 5 ? q.why : 0], e); CloseHandle(drv); return 0; }
    ms.dwLength = sizeof ms; GlobalMemoryStatus(&ms); most = (u32)(ms.dwTotalPhys >> 12) / 3;
    /* how many pages a process may lock hangs on its largest working set: 1.4 MB if nobody asks for more */
    { BOOL (WINAPI *ws)(HANDLE, SIZE_T, SIZE_T) = k32("SetProcessWorkingSetSize"); LONG (__stdcall *qi)(HANDLE, u32, void*, u32, u32*) = (void*)GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "NtQueryInformationProcess"), (__stdcall *si)(HANDLE, u32, void*, u32) = (void*)GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "NtSetInformationProcess"); u32 l[8], n; LONG r = -1;
      if (!ws || !ws((HANDLE)-1, 50 * 4096, (most + 64) * 4096)) { if (qi && si && qi((HANDLE)-1, 1, l, 32, &n) >= 0) { l[2] = 50 * 4096; l[3] = (most + 64) * 4096; r = si((HANDLE)-1, 1, l, 32); } if (r < 0) trace("working set not raised (%x, error %d)", r, GetLastError()); } }
    if ((e = ctl(R64_OPEN, &most, 4, 0, 0)) != 0) { trace("REX64.SYS: no address space (error %d): interpreter", e); CloseHandle(drv); return 0; }
    trp = VirtualAlloc(0, 4096, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    if (!trp || !hook(0, "NtFreeVirtualMemory", (void*)h_free) || !hook(1, "NtUnmapViewOfSection", (void*)h_unmap) || !hook(2, "NtProtectVirtualMemory", (void*)h_prot) || !hook(4, "NtTerminateThread", (void*)h_tthr) || !hook(5, "NtAllocateVirtualMemory", (void*)h_alloc) || !hook(6, "NtMapViewOfSection", (void*)h_map)) { trace("NTDLL looks different: interpreter"); CloseHandle(drv); return 0; }
    if (r64_trace > 1) hook(3, "NtTerminateProcess", (void*)h_term);
    { u32 k; for (k = 0; k < 8; k++) by0[k] = q.by[k]; } r64_nx = q.nx; r64_seed = q.seed;
    r64_direct = 1; trace("REX64.SYS: long mode, %d processors%s, at most %d pages", q.cpus, q.pae ? ", PAE" : "", most); return 1;
}
void drv_stats(void)
{
    R64QUERY q; u32 i; if (!r64_direct || ctl(R64_QUERY, 0, 0, &q, sizeof q)) return;
    trace("the driver: %d pages held, %d at most, %d switches, given back %d times", q.held, q.most, q.switches, q.squeezed);
    if (q.cpus > 1) for (i = 0; i < q.cpus && i < 8; i++) trace("REX64.SYS: processor %d: %d switches while this program ran", i, q.by[i] - by0[i]);
}

static int flt(CPU *c, u32 code, u64 a, u64 b) { c->code = code; c->info[0] = a; c->info[1] = b; return EV_FAULT; }
/* which pages to hand over for the address of a page fault; 0: the access is wrong */
static u32 want(R64RUN *q, u64 at, u32 err)
{
    MEMORY_BASIC_INFORMATION m; u32 h, lo, hi, p, a, z, g; int i;
    if (!(u32)(at >> 32)) { h = (u32)at; if (h >= hostend || h < 0x10000) return 0xC0000005u; }
    else { h = 0; for (i = 0; i < r64_nwin; i++) if (at >= r64_win[i].lo && at < r64_win[i].hi) h = r64_win[i].host + (u32)(at - r64_win[i].lo); if (!h) return 0xC0000005u; }
    if (big_ask(h, &a, &z, &p) && ((p & 0xCC) || !(err & 2)) && ((p & 0xF0) || !(err & 16) || !r64_nx)) { m.BaseAddress = (void*)a; m.RegionSize = z - a; m.Protect = p; }
    else { g = biggen; if (!VirtualQuery((void*)h, &m, sizeof m) || m.State != MEM_COMMIT) return 0xC0000005u; if (!(m.Protect & (PAGE_GUARD | PAGE_NOACCESS))) big_put((u32)m.BaseAddress, (u32)m.BaseAddress + m.RegionSize, m.Protect, g); }
    p = m.Protect;
    if (p & PAGE_GUARD) { DWORD o; VirtualProtect((void*)(h & ~0xfffu), 0x1000, p & ~PAGE_GUARD, &o); return 0x80000001u; }
    p &= 0xff; if (p == PAGE_READWRITE || p == PAGE_WRITECOPY) { if (shr_runs(h)) p = PAGE_EXECUTE_READWRITE; } if (p == PAGE_NOACCESS) return 0xC0000005u;
    q->write = p == PAGE_READWRITE || p == PAGE_EXECUTE_READWRITE || p == PAGE_WRITECOPY || p == PAGE_EXECUTE_WRITECOPY;
    if ((err & 2) && !q->write) return 0xC0000005u; if ((p & 0xF0) || (r64_ver() >> 31)) q->write |= 2; else if ((err & 16) && r64_nx) return 0xC0000005u;
    lo = h & ~0xffffu; hi = lo + 0x10000; if (lo < (u32)m.BaseAddress) lo = (u32)m.BaseAddress; if (hi > (u32)m.BaseAddress + m.RegionSize) hi = (u32)m.BaseAddress + m.RegionSize;
    q->host = lo; q->guest = at - (h - lo); q->npages = (hi - lo) >> 12; __sync_fetch_and_or(&bits[lo >> 21], 1u << (lo >> 16 & 31)); return 0;
}
int drv_run(CPU *c)
{
    THR *t = thr_cur(); RUNCTX *x = (RUNCTX*)t->ctx; R64RUN q; u32 e, i, v, same = 0; u64 lrip = 0;
    if (!x) { u32 r = (u32)xalloc(sizeof(RUNCTX) + 16); if (!r) die("no memory"); t->ctx = r = (r + 15) & ~15u; x = (RUNCTX*)r; *(u16*)x->fx = 0x27F; }
    xcpy(x->r, c->r, 128); x->rip = c->rip; x->rflags = c->rflags; x->gsbase = c->gsbase; x->fsbase = 0; *(u32*)(x->fx + 24) = c->mxcsr; xcpy(x->fx + 160, c->x, 256);
    q.ctx = (u32)x; q.npages = 0;
    for (;;) {
        q.result = 0; e = ctl(R64_RUN, &q, sizeof q, 0, 0); if (e) die("REX64.SYS: error %d at %I", e, x->rip);
        if (q.npages && q.result) {
            if (q.npages > 1) { big_drop(q.host, q.host + q.npages * 0x1000); u64 a = x->cr2 & ~0xfffull; q.host += (u32)(a - q.guest); q.guest = a; q.npages = 1; continue; }        /* not the whole piece: the one page */
            trace("REX64.SYS: page %I (%x): %x", q.guest, q.host, q.result); v = 14; q.npages = 0; e = q.result == 0xC00000A1u || q.result == 0xC000009Au ? 0xC0000017u : q.result == 0x80000001u ? q.result : 0xC0000005u; goto back;
        }
        q.npages = 0; v = x->vec;
        if (v == R64_TICK) continue;
        if (v == 14) { e = want(&q, x->cr2, x->err); if (!e) { if (x->rip == lrip && ++same > 3000 && same < 3009) { MEMORY_BASIC_INFORMATION m; VirtualQuery((void*)(u32)x->cr2, &m, sizeof m); trace("the same place again and again: %I wants %I (%x): %x pages %x write %x; piece %x + %x of %x, protection %x", x->rip, x->cr2, x->err, q.host, q.npages, q.write, m.BaseAddress, m.RegionSize, m.AllocationBase, m.Protect); } if (x->rip != lrip) { lrip = x->rip; same = 0; } continue; } }
        break;
    }
back:
    xcpy(c->r, x->r, 128); c->rip = x->rip; c->rflags = x->rflags; c->mxcsr = *(u32*)(x->fx + 24); xcpy(c->x, x->fx + 160, 256); c->vec = v; c->err = x->err;
    switch (v) {
    case 0x2E: return EV_CALL;
    case 14: return flt(c, e, x->err & 16 ? 8 : x->err & 2 ? 1 : 0, x->cr2);
    case 0: return flt(c, 0xC0000094u, 0, 0);
    case 1: return flt(c, 0x80000004u, 0, 0);
    case 3: c->rip--; return flt(c, 0x80000003u, 0, 0);
    case 4: return flt(c, 0xC0000095u, 0, 0);
    case 5: return flt(c, 0xC000008Cu, 0, 0);
    case 6: { u32 h = h32(c->rip); if (!IsBadReadPtr((void*)h, 2) && *(u16*)h == 0x050F) { c->rip += 2; return EV_CALL; } }      /* SYSCALL: a function of NTDLL (tools/mk64.py) */
        return flt(c, 0xC000001Du, 0, 0);
    case 13: i = x->err >> 3;
        if (x->err & 2) { if (i == 0x29) return flt(c, 0xC0000409u, c->r[RCX], 0); if (i == 0x2C) return flt(c, 0xC0000420u, 0, 0); if (i == 0x2D) { c->rip += 2; return flt(c, 0x80000003u, 0, 0); } }
        if (!x->err) { u32 h = h32(c->rip); u8 op; if (!IsBadReadPtr((void*)h, 1)) { op = *(u8*)h; if (op == 0xF4 || op == 0xFA || op == 0xFB || (op >= 0xE4 && op <= 0xE7) || (op >= 0xEC && op <= 0xEF) || (op >= 0x6C && op <= 0x6F)) return flt(c, 0xC0000096u, 0, 0); } }
        return flt(c, 0xC0000005u, 0, ~0ull);
    case 12: return flt(c, 0xC0000005u, 0, ~0ull);
    case 16: case 19: i = v == 16 ? *(u16*)(x->fx + 2) & ~*(u16*)x->fx : c->mxcsr & ~(c->mxcsr >> 7); return flt(c, i & 1 ? 0xC0000090u : i & 4 ? 0xC000008Eu : i & 2 ? 0xC000008Du : i & 8 ? 0xC0000091u : i & 16 ? 0xC0000093u : 0xC000008Fu, 0, 0);
    case 17: return flt(c, 0x80000002u, 0, 0);
    }
    die("REX64.SYS: vector %x at %I", v, c->rip); return 0;
}

/* a DLL of ours that Windows will not load, or loads with holes: its image was made before the file was on the disk (rexfresh.h) */
void r64_fresh(const char *f)
{
    char t[MAX_PATH], a[MAX_PATH]; if ((u8)r64_ver() >= 4 || (r64_ver() >> 31)) return;
    if (rexfr_to_disk(f)) { trace("%s: the disk had something older than the cache", f); return; }
    fmt(t, MAX_PATH, "%s", f); lstrcpyA(t + lstrlenA(t) - 3, "$$1"); fmt(a, MAX_PATH, "%s", f); lstrcpyA(a + lstrlenA(a) - 3, "$$2"); trace("%s: a fresh copy takes its place: %d", f, rexfr_renew(f, t, a));
}
