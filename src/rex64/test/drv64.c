/* RetroExtender - REX64: DRV64.EXE, an x64 program that brings the driver TDRV64.SYS (beside it)   by the Retro Driver Consortium (initial development: ages2001), GPL-2.0
   DRV64        all tests, then stop and delete      DRV64 KEEP   leaves the driver running      DRV64 USE   only opens the device (a second process)      DRV64 CRASH   the driver's fault, then: is all as before? */
#include <windows.h>
#include <winsvc.h>
#define IOC(n, m) CTL_CODE(0x8123, 0x900 + (n), m, FILE_ANY_ACCESS)
typedef unsigned long long u64; static HANDLE o; static char b[600]; static int bad, all;
static void say(const char *f, ...) { va_list v; DWORD w; va_start(v, f); wvsprintfA(b, f, v); va_end(v); WriteFile(o, b, lstrlenA(b), &w, 0); }
static void ck(const char *n, int ok, u64 v) { DWORD e = GetLastError(); all++; if (!ok) bad++; say("%-44s %s  %08x%08x (error %d)\r\n", n, ok ? "right" : "WRONG", (DWORD)(v >> 32), (DWORD)v, e); SetLastError(0); }
static u64 ask(HANDLE h, int n) { u64 r = ~0ull; DWORD k = 0; SetLastError(0); if (!DeviceIoControl(h, IOC(n, METHOD_BUFFERED), 0, 0, &r, 8, &k, 0) || k != 8) return ~0ull; return r; }
static HANDLE dev(void) { SetLastError(0); return CreateFileA("\\\\.\\TDrv64", GENERIC_READ | GENERIC_WRITE, 0, 0, OPEN_EXISTING, 0, 0); }
static UCHAR x[600], y[600];
void start(void)
{
    SC_HANDLE m, s = 0; HANDLE h; SERVICE_STATUS st; char p[MAX_PATH], *q; const char *c = GetCommandLineA(); DWORD k, i; u64 r, t; int keep = 0, use = 0, crash = 0; SYSTEM_INFO si; o = GetStdHandle(STD_OUTPUT_HANDLE); GetSystemInfo(&si);
    for (; *c; c++) if (c[0] == ' ') { if (c[1] == 'K') keep = 1; if (c[1] == 'U') use = 1; if (c[1] == 'C') crash = 1; }
    if (!use) {
        GetModuleFileNameA(0, p, MAX_PATH); for (q = p + lstrlenA(p); q[-1] != '\\'; q--) ; lstrcpyA(q, "TDRV64.SYS");
        m = OpenSCManagerA(0, 0, SC_MANAGER_ALL_ACCESS); ck("OpenSCManager", m != 0, (u64)m); if (!m) ExitProcess(2);
        s = CreateServiceA(m, "TDRV64", "Test driver x64", SERVICE_ALL_ACCESS, SERVICE_KERNEL_DRIVER, SERVICE_DEMAND_START, SERVICE_ERROR_NORMAL, p, 0, 0, 0, 0, 0); if (!s && GetLastError() == ERROR_SERVICE_EXISTS) s = OpenServiceA(m, "TDRV64", SERVICE_ALL_ACCESS); ck("CreateService", s != 0, (u64)s);
        h = dev(); if (crash && h != INVALID_HANDLE_VALUE) CloseHandle(h); else ck("before the start there is no device", h == INVALID_HANDLE_VALUE && GetLastError() == ERROR_FILE_NOT_FOUND, (u64)h);
        i = StartServiceA(s, 0, 0); if (!i && crash && GetLastError() == ERROR_SERVICE_ALREADY_RUNNING) i = 1; ck("StartService", i, i); i = QueryServiceStatus(s, &st); ck("QueryServiceStatus: running", i && st.dwCurrentState == SERVICE_RUNNING, st.dwCurrentState); i = StartServiceA(s, 0, 0); ck("StartService again: refused (1056)", !i && GetLastError() == ERROR_SERVICE_ALREADY_RUNNING, i);
    }
    if (s) { for (k = i = 0; i < 200; i++) { QueryServiceStatus(s, &st); k += st.dwCurrentState == SERVICE_RUNNING; } ck("asked 200 times: always running", k == 200, k); }
    h = dev(); ck("CreateFile(\\\\.\\TDrv64)", h != INVALID_HANDLE_VALUE, (u64)h); if (h == INVALID_HANDLE_VALUE) ExitProcess(1);
    if (crash) { r = ask(h, 16); ck("the driver faults: the call fails", r == ~0ull && GetLastError(), r); Sleep(1000); QueryServiceStatus(s, &st); ck("the service has stopped", st.dwCurrentState == SERVICE_STOPPED, st.dwCurrentState); CloseHandle(h); i = StartServiceA(s, 0, 0); ck("it can be started again", i, i); h = dev(); r = ask(h, 14); ck("and answers", r == 1, r); goto end; }
    for (i = 0; i < 600; i++) x[i] = (UCHAR)(i * 7);
    DeviceIoControl(h, IOC(0, METHOD_BUFFERED), x, 600, y, 600, &k, 0); for (i = 0; i < 600 && y[i] == (UCHAR)(x[i] ^ 0x5A); i++) ; ck("METHOD_BUFFERED", i == 600 && k == 600, k);
    DeviceIoControl(h, IOC(1, METHOD_OUT_DIRECT), x + 1, 1, y, 600, &k, 0); for (i = 0; i < 600 && y[i] == (UCHAR)(i + 7); i++) ; ck("METHOD_OUT_DIRECT", i == 600 && k == 600, k);
    for (r = i = 0; i < 600; i++) r += y[i]; DeviceIoControl(h, IOC(1, METHOD_IN_DIRECT), 0, 0, y, 600, &k, 0); ck("METHOD_IN_DIRECT", *(DWORD*)y == (DWORD)r && k == 4, *(DWORD*)y);
    DeviceIoControl(h, IOC(1, METHOD_NEITHER), x, 600, y, 600, &k, 0); for (i = 0; i < 600 && y[i] == x[599 - i]; i++) ; ck("METHOD_NEITHER", i == 600 && k == 600, k);
    r = ask(h, 2); ck("rdmsr 1Bh: where the APIC is", (r & 0xFFFFF000) == 0xFEE00000 && (r & 0x800), r);
    r = ask(h, 3); ck("wrmsr LSTAR: refused, the driver sees it", r == 0xC0000096u, r);
    r = ask(h, 4); ck("PCI 0:0.0 by CF8h/CFCh", r != ~0ull && (WORD)r != 0xffff, r); t = ask(h, 5); ck("the same by HalGetBusDataByOffset", r == t, t);
    r = ask(h, 6); ck("MmMapIoSpace F0000h (BIOS)", r != ~0ull && r, r); r = ask(h, 7); ck("MmMapIoSpace FEE00000h (APIC version)", r >= 0x10 && r < 0x20, r); r = ask(h, 8); ck("writing to RAM: refused, the driver sees it", r == 0xC0000005u, r);
    r = ask(h, 9); ck("DPC, KeSetEvent, KeWaitForSingleObject", r == 0x1002, r); r = ask(h, 10); ck("KeRaiseIrql, KeLowerIrql", r == 0x200, r); r = ask(h, 11); ck("KeSetSystemAffinityThread: APIC numbers", (r >> 32) == (si.dwNumberOfProcessors > 1 ? 2 : 1) && ((r >> 32) == 1 || (BYTE)r != (BYTE)(r >> 8)), r);
    t = GetTickCount(); r = ask(h, 12); t = GetTickCount() - t; ck("a request that waits 200 ms for a timer", r == 0x7E57 && t >= 150, t); { FILETIME f; GetSystemTimeAsFileTime(&f); t = (u64)f.dwHighDateTime << 32 | f.dwLowDateTime; r = ask(h, 13); ck("time in the page FFFFF78000000000h", r + 50000000 > t && r < t + 100000000, r); }
    {   UCHAR *a = VirtualAlloc(0, 40000, MEM_COMMIT, PAGE_READWRITE), *b = VirtualAlloc(0, 40000, MEM_COMMIT, PAGE_READWRITE); u64 q[3]; int bad = 0;
        for (i = 0; i < 40000; i++) a[i] = (UCHAR)(i * 7 + i / 256); q[0] = (u64)(a + 3); q[1] = (u64)(b + 77); q[2] = 39000; r = 0; DeviceIoControl(h, IOC(17, METHOD_BUFFERED), q, 24, &r, 8, &k, 0);
        for (i = 0; i < 39000; i++) { UCHAR w = a[i + 3]; if (i < 64) w ^= 0x33; if (i >= 64 && i < 68) w = (UCHAR)((*(DWORD*)(a + 67) + 5) >> 8 * (i - 64)); if (i >= 100 && i < 104) w = (UCHAR)(0x11223344u >> 8 * (i - 100)); if (b[i + 77] != w) bad++; }
        ck("addresses inside a request", !bad && r == (1 | (u64)*(DWORD*)(a + 107) << 32), r); ck("... bytes that differ", !bad, bad);
        q[0] = (u64)a; q[1] = 0x20000000 + 0x1234; DeviceIoControl(h, IOC(17, METHOD_BUFFERED), q, 24, &r, 8, &k, 0); ck("... one that is not there", (DWORD)r == 0xC0000005, r); VirtualFree(a, 0, MEM_RELEASE); VirtualFree(b, 0, MEM_RELEASE); }
    r = ask(h, 18); ck("timer: counter 2 free, counter 0 not", r == (1 | 0xC0000096ull << 32), r);
    r = ask(h, 15); ck("CR8, CR0", r == 0x100, r); r = ask(h, 14); ck("handles the driver counts", use ? r == 2 || r == 1 : r == 1, r); SetLastError(0); i = DeviceIoControl(h, IOC(99, 0), 0, 0, &r, 8, &k, 0); ck("an unknown request: error 1", !i && GetLastError() == ERROR_INVALID_FUNCTION, i);
    t = GetTickCount(); for (i = 0; i < 1000; i++) ask(h, 14); t = GetTickCount() - t; say("1000 requests: %d ms\r\n", (DWORD)t);
    { HANDLE d = 0; DuplicateHandle(GetCurrentProcess(), h, GetCurrentProcess(), &d, 0, FALSE, DUPLICATE_SAME_ACCESS); CloseHandle(h); r = ask(d, 14); ck("through a duplicated handle", use ? r != ~0ull : r == 1, r); h = d; }
end: if (s && !keep && !crash) { i = ControlService(s, SERVICE_CONTROL_STOP, &st); ck("stop with an open handle: pending", i && st.dwCurrentState == SERVICE_STOP_PENDING, st.dwCurrentState); r = ask(h, 14); ck("the handle still works", r == 1, r); i = QueryServiceStatus(s, &st); ck("and the service answers", i && st.dwCurrentState != SERVICE_STOPPED, st.dwCurrentState); }
    CloseHandle(h); if (s && !keep && !crash) { for (i = 0; i < 60; i++) { QueryServiceStatus(s, &st); if (st.dwCurrentState == SERVICE_STOPPED) break; Sleep(100); } ck("the last handle closed: it is stopped", st.dwCurrentState == SERVICE_STOPPED, i); i = StartServiceA(s, 0, 0); ck("started again", i, i); }
    if (s && !keep) { i = ControlService(s, SERVICE_CONTROL_STOP, &st); ck("ControlService(stop)", i && st.dwCurrentState == SERVICE_STOPPED, st.dwCurrentState); i = DeleteService(s); ck("DeleteService", i, i); CloseServiceHandle(s); h = dev(); ck("the device is gone", h == INVALID_HANDLE_VALUE, (u64)h); }
    say("%d tests, %d wrong\r\n", all, bad); ExitProcess(bad);
}
