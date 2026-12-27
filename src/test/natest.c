/*
 * natest.c - guest probe: information classes of processes and threads, native files, keys, pipes
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *     NATEST.EXE OUT [REXSHIM.DLL]        (see rxt.h)
 *
 * shimapi205.c, shimapi206.c.  The pipe part does what Rust's standard library
 * does before it starts a program (library/std/src/sys/pal/windows/pipe.rs).
 */
#include "rxt.h"

typedef struct { USHORT n, max; WCHAR *s; } US; typedef struct { ULONG len; HANDLE root; US *name; ULONG attr; PVOID sd, sqos; } OA; typedef struct { LONG st; ULONG_PTR info; } IOSB;
typedef struct { WORD Group; BYTE Number, Reserved; } PN; typedef struct { ULONG v, ctl, state; } THR;
typedef LONG (WINAPI *PCF)(HANDLE *, DWORD, OA *, IOSB *, PLARGE_INTEGER, ULONG, ULONG, ULONG, ULONG, PVOID, ULONG);
typedef LONG (WINAPI *POF)(HANDLE *, DWORD, OA *, IOSB *, ULONG, ULONG); typedef LONG (WINAPI *PDF)(OA *); typedef LONG (WINAPI *PQA)(OA *, PVOID); typedef LONG (WINAPI *PCL)(HANDLE);
typedef LONG (WINAPI *PNP)(HANDLE *, DWORD, OA *, IOSB *, ULONG, ULONG, ULONG, ULONG, ULONG, ULONG, ULONG, ULONG, ULONG, PLARGE_INTEGER);
typedef LONG (WINAPI *PRW)(HANDLE, HANDLE, PVOID, PVOID, IOSB *, PVOID, ULONG, PLARGE_INTEGER, PULONG);
typedef BOOL (WINAPI *PINF)(HANDLE, int, LPVOID, DWORD);
static int g_nine;

static US *us(US *u, const WCHAR *s) { u->s = (WCHAR *)s; u->n = (USHORT)(lstrlenW(s) * 2); u->max = (USHORT)(u->n + 2); return u; }
static OA *oa(OA *o, US *u, HANDLE root) { memset(o, 0, sizeof *o); o->len = sizeof *o; o->name = u; o->root = root; o->attr = 0x40; return o; }
static void wide(const char *a, WCHAR *w) { while ((*w++ = (WCHAR)(BYTE)*a++) != 0) ; }

static void t_proc(void)
{
    typedef void (WINAPI *P1)(PN *); typedef BOOL (WINAPI *P2)(HANDLE, PUSHORT, PUSHORT); typedef BOOL (WINAPI *P3)(HANDLE, PN *); typedef BOOL (WINAPI *P4)(HANDLE, PN *, PN *);
    typedef BOOL (WINAPI *PB)(HANDLE, PBOOL); typedef BOOL (WINAPI *PS)(HANDLE, BOOL); typedef BOOL (WINAPI *PM)(HANDLE, int, PVOID, SIZE_T); typedef BOOL (WINAPI *PMS)(int, PVOID, SIZE_T); typedef BOOL (WINAPI *PF)(int *);
    P1 f1 = (P1)t_fn("GetCurrentProcessorNumberEx"); P2 f2 = (P2)t_fn("GetProcessGroupAffinity"); P3 f3 = (P3)t_fn("GetThreadIdealProcessorEx"); P4 f4 = (P4)t_fn("SetThreadIdealProcessorEx");
    PINF st = (PINF)t_fn("SetThreadInformation"), gt = (PINF)t_fn("GetThreadInformation"), sp = (PINF)t_fn("SetProcessInformation"), gp = (PINF)t_fn("GetProcessInformation");
    PB gb = (PB)t_fn("GetProcessPriorityBoost"), gtb = (PB)t_fn("GetThreadPriorityBoost"); PS sb = (PS)t_fn("SetProcessPriorityBoost"), stb = (PS)t_fn("SetThreadPriorityBoost");
    PM gm = (PM)t_fn("GetProcessMitigationPolicy"); PMS sm = (PMS)t_fn("SetProcessMitigationPolicy"); PF fw = (PF)t_fn("GetFirmwareType");
    PN n, o; USHORT c, g[4]; ULONG v; THR t; BOOL b; DWORD m[4]; int k; HANDLE bad = (HANDLE)(ULONG_PTR)0xDEAD0;
    if (f1) { memset(&n, 0xEE, sizeof n); f1(&n); OK3(!n.Group && n.Number < 64 && !n.Reserved, "processor %u of group %u", n.Number, n.Group); }
    if (f2) {
        c = 0; SetLastError(0); OK1(!f2(GetCurrentProcess(), &c, g), "no room must fail"); OK3(GetLastError() == ERROR_INSUFFICIENT_BUFFER && c == 1, "error %lu, needs %u", GetLastError(), c);
        c = 4; g[0] = 9; OK2(f2(GetCurrentProcess(), &c, g), "GetProcessGroupAffinity: %lu", GetLastError()); OK3(c == 1 && !g[0], "%u groups, first %u", c, g[0]);
        SetLastError(0); OK1(!f2(bad, &c, g), "no process"); OK2(GetLastError() == ERROR_INVALID_HANDLE, "error %lu", GetLastError());
    }
    if (f3 && f4) {
        memset(&n, 0xEE, sizeof n); OK2(f3(GetCurrentThread(), &n), "ideal processor: %lu", GetLastError()); OK3(!n.Group && n.Number < 64, "%u of group %u", n.Number, n.Group);
        n.Group = 0; n.Number = 0; n.Reserved = 0; OK2(f4(GetCurrentThread(), &n, &o), "set: %lu", GetLastError()); OK2(o.Number < 64, "before: %u", o.Number);
        OK1(f3(GetCurrentThread(), &n) && !n.Number, "still 0"); n.Group = 7; SetLastError(0); OK1(!f4(GetCurrentThread(), &n, NULL), "group 7 must fail"); OK2(GetLastError() == ERROR_INVALID_PARAMETER, "error %lu", GetLastError());
    }
    {   typedef DWORD_PTR (WINAPI *PA)(HANDLE, DWORD_PTR); PA sa = (PA)t_fn("SetThreadAffinityMask"); DWORD_PTR w; SYSTEM_INFO si;
        if (sa) { GetSystemInfo(&si); w = sa(GetCurrentThread(), 1); OK2(w == si.dwActiveProcessorMask, "affinity before: %lx", (DWORD)w); w = sa(GetCurrentThread(), si.dwActiveProcessorMask); OK2(w == 1, "then: %lx", (DWORD)w);
            SetLastError(0); OK1(!sa(GetCurrentThread(), 0), "no processor must fail"); OK2(GetLastError() == ERROR_INVALID_PARAMETER, "error %lu", GetLastError()); SetLastError(0); OK1(!sa(bad, 1), "no thread"); OK2(GetLastError() == ERROR_INVALID_HANDLE, "error %lu", GetLastError()); } }
    if (st && gt) {
        v = 0; OK2(gt(GetCurrentThread(), 0, &v, 4), "memory priority: %lu", GetLastError()); OK2(v == 5, "is %lu", v);
        SetLastError(0); OK1(!gt(GetCurrentThread(), 0, &v, 8), "8 bytes must fail"); OK2(GetLastError() == ERROR_BAD_LENGTH, "error %lu", GetLastError()); v = 5; OK2(st(GetCurrentThread(), 0, &v, 4), "set to normal: %lu", GetLastError());
        v = 99; SetLastError(0); OK1(!st(GetCurrentThread(), 0, &v, 4), "priority 99 must fail"); OK2(GetLastError() == ERROR_INVALID_PARAMETER, "error %lu", GetLastError());
        t.v = 1; t.ctl = 1; t.state = 0; OK2(st(GetCurrentThread(), 3, &t, sizeof t), "never throttle: %lu", GetLastError()); t.ctl = 0; OK2(st(GetCurrentThread(), 3, &t, sizeof t), "as the system likes: %lu", GetLastError());
        t.v = 9; SetLastError(0); OK1(!st(GetCurrentThread(), 3, &t, sizeof t), "version 9 must fail"); OK2(GetLastError() == ERROR_INVALID_PARAMETER, "error %lu", GetLastError());
        SetLastError(0); OK1(!st(GetCurrentThread(), 77, &v, 4), "class 77 must fail"); OK2(GetLastError() == ERROR_INVALID_PARAMETER, "error %lu", GetLastError()); SetLastError(0); OK1(!gt(bad, 0, &v, 4), "no thread"); OK2(GetLastError() == ERROR_INVALID_HANDLE, "error %lu", GetLastError());
    }
    if (sp && gp) {
        v = 0; OK2(gp(GetCurrentProcess(), 0, &v, 4), "memory priority: %lu", GetLastError()); OK2(v == 5, "is %lu", v); t.v = 1; t.ctl = 1; t.state = 0; OK2(sp(GetCurrentProcess(), 4, &t, sizeof t), "never throttle: %lu", GetLastError());
        t.v = 1; t.ctl = 0x100; SetLastError(0); OK1(!sp(GetCurrentProcess(), 4, &t, sizeof t), "unknown bit must fail"); OK2(GetLastError() == ERROR_INVALID_PARAMETER, "error %lu", GetLastError());
        t.v = 1; t.ctl = t.state = 7; if (gp(GetCurrentProcess(), 4, &t, sizeof t)) OK2(t.v == 1, "version %lu", t.v);
    }
    if (gb && sb) { b = 7; OK2(gb(GetCurrentProcess(), &b), "boost of the process: %lu", GetLastError()); OK2(b == 0, "off: %d", b); OK2(sb(GetCurrentProcess(), FALSE), "boost on: %lu", GetLastError()); }
    if (gtb && stb) { b = 7; OK2(gtb(GetCurrentThread(), &b), "boost of the thread: %lu", GetLastError()); OK2(b == 0, "off: %d", b); OK2(stb(GetCurrentThread(), FALSE), "boost on: %lu", GetLastError()); }
    if (gm) {
        memset(m, 0xEE, sizeof m); OK2(gm(GetCurrentProcess(), 0, m, 8), "DEP policy: %lu", GetLastError()); OK2(m[0] < 4, "flags %lx", m[0]); m[0] = 0xEEEE; OK2(gm(GetCurrentProcess(), 6, m, 4), "extension points: %lu", GetLastError()); OK2(!m[0], "flags %lx", m[0]);
        SetLastError(0); OK1(!gm(GetCurrentProcess(), 6, m, 2), "2 bytes must fail"); OK2(GetLastError() == ERROR_INVALID_PARAMETER, "error %lu", GetLastError());
    }
    if (sm) { m[0] = 0; OK2(sm(6, m, 4) || GetLastError() == ERROR_INVALID_PARAMETER, "nothing switched on: %lu", GetLastError()); SetLastError(0); OK1(!sm(99, m, 4), "policy 99 must fail"); OK2(GetLastError() == ERROR_INVALID_PARAMETER, "error %lu", GetLastError()); }
    if (fw) { k = 0; OK2(fw(&k), "firmware: %lu", GetLastError()); OK2(k == 1 || k == 2, "type %d", k); }
}

static DWORD WINAPI thr(LPVOID p) { *(DWORD *)p = 77; return 5; }
static void t_mem(void)
{
    typedef LPVOID (WINAPI *PV)(HANDLE, LPVOID, SIZE_T, DWORD, DWORD, DWORD); typedef BOOL (WINAPI *PP)(HANDLE, ULONG_PTR, PVOID, ULONG); typedef SIZE_T (WINAPI *PL)(void); typedef DWORD (WINAPI *PT)(DWORD, LPSTR); typedef DWORD (WINAPI *PTW)(DWORD, LPWSTR);
    typedef HANDLE (WINAPI *PC)(HANDLE, LPVOID, SIZE_T, LPTHREAD_START_ROUTINE, LPVOID, DWORD, LPVOID, LPDWORD); typedef BOOL (WINAPI *PR)(PBYTE, SIZE_T); typedef BOOL (WINAPI *PI)(LPVOID, DWORD, DWORD, SIZE_T *); typedef BOOL (WINAPI *PU)(LPVOID, DWORD, DWORD_PTR, PVOID, SIZE_T, PVOID, SIZE_T *);
    PV va = (PV)t_fn("VirtualAllocExNuma"); PP pf = (PP)t_fn("PrefetchVirtualMemory"); PL lp = (PL)t_fn("GetLargePageMinimum"); PT ta = (PT)t_fn("GetTempPath2A"); PTW tw = (PTW)t_fn("GetTempPath2W"); PC ct = (PC)t_fn("CreateRemoteThreadEx"); PR rnd = (PR)t_fn("ProcessPrng");
    PI il = (PI)t_fn("InitializeProcThreadAttributeList"); PU ul = (PU)t_fn("UpdateProcThreadAttribute");
    struct { PVOID a; SIZE_T n; } r[2]; BYTE *p, b[64], z[64]; char s[MAX_PATH], s2[MAX_PATH]; WCHAR w[MAX_PATH]; DWORD id, x = 0, k, l; HANDLE t; SIZE_T cb = 0; char list[256]; PN ideal;
    if (va) {
        p = (BYTE *)va(GetCurrentProcess(), NULL, 0x20000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE, 0); OK2(p != NULL, "node 0: %lu", GetLastError());
        SetLastError(0); OK1(!va(GetCurrentProcess(), NULL, 0x1000, MEM_COMMIT, PAGE_READWRITE, 77), "node 77 must fail"); OK2(GetLastError() == ERROR_INVALID_PARAMETER, "error %lu", GetLastError());
        if (p && pf) {
            p[5] = 9; r[0].a = p; r[0].n = 0x20000; r[1].a = (PVOID)t_mem; r[1].n = 100; OK2(pf(GetCurrentProcess(), 2, r, 0), "prefetch: %lu", GetLastError()); OK1(p[5] == 9, "memory unchanged");
            SetLastError(0); OK1(!pf(GetCurrentProcess(), 1, r, 5), "flags must fail"); OK2(GetLastError() == ERROR_INVALID_PARAMETER, "error %lu", GetLastError()); SetLastError(0); OK1(!pf(GetCurrentProcess(), 0, r, 0), "no range must fail"); OK2(GetLastError() == ERROR_INVALID_PARAMETER, "error %lu", GetLastError());
        }
    }
    if (lp) { cb = lp(); OK2(cb == 0 || (cb & (cb - 1)) == 0, "large pages %lu", (DWORD)cb); }
    if (ta && tw) { k = ta(sizeof s, s); l = GetTempPathA(sizeof s2, s2); OK3(k == l && !strcmp(s, s2), "GetTempPath2A %s, GetTempPathA %s", s, s2); k = tw(MAX_PATH, w); OK3(k == l && w[0] == (WCHAR)(BYTE)s[0] && !w[k], "GetTempPath2W %lu letters, not %lu", k, l); k = tw(2, w); OK2(k == l + 1, "needs %lu", k); }
    if (ct) {
        t = ct(GetCurrentProcess(), NULL, 0, thr, &x, 0, NULL, &id); OK2(t != NULL, "CreateRemoteThreadEx: %lu", GetLastError()); if (t) { WaitForSingleObject(t, 5000); GetExitCodeThread(t, &k); OK3(x == 77 && k == 5, "ran: %lu, code %lu", x, k); CloseHandle(t); }
        if (il && ul) {
            cb = 0; il(NULL, 1, 0, &cb); OK2(cb && cb < sizeof list, "list of %lu bytes", (DWORD)cb); cb = sizeof list; OK2(il(list, 1, 0, &cb), "list: %lu", GetLastError()); memset(&ideal, 0, sizeof ideal);
            OK2(ul(list, 0, 0x30005, &ideal, sizeof ideal, NULL, NULL), "ideal processor: %lu", GetLastError()); x = 0; t = ct(GetCurrentProcess(), NULL, 0, thr, &x, 0, list, &id); OK2(t != NULL, "with a list: %lu", GetLastError()); if (t) { WaitForSingleObject(t, 5000); OK2(x == 77, "ran: %lu", x); CloseHandle(t); }
        }
    }
    if (rnd) { memset(b, 0, sizeof b); memset(z, 0, sizeof z); OK1(rnd(b, sizeof b) && memcmp(b, z, sizeof b), "ProcessPrng"); OK1(rnd(z, sizeof z) && memcmp(b, z, sizeof b), "another one"); OK1(rnd(b, 0), "none"); }
}
static void t_ctx(void)
{
    typedef BOOL (WINAPI *PI)(PVOID, DWORD, PVOID *, PDWORD); typedef BOOL (WINAPI *PC)(PVOID, DWORD, PVOID); typedef ULONGLONG (WINAPI *PE)(void); typedef BOOL (WINAPI *PG)(PVOID, ULONGLONG *);
    PI in = (PI)t_fn("InitializeContext"); PC cp = (PC)t_fn("CopyContext"); PE en = (PE)t_fn("GetEnabledXStateFeatures"); PG gm = (PG)t_fn("GetXStateFeaturesMask");
    DWORD n = 0, m; BYTE a[4096], b[4096]; CONTEXT *x = NULL, *y = NULL; ULONGLONG k;
    if (en) { k = en(); OK2(k == 0 || (k & 3) == 3, "features %lx", (DWORD)k); }
    if (!in || !cp) return;
    SetLastError(0); OK1(!in(NULL, CONTEXT_FULL, NULL, &n), "no room must fail"); OK3(GetLastError() == ERROR_INSUFFICIENT_BUFFER && n >= sizeof(CONTEXT) && n < sizeof a, "error %lu, needs %lu", GetLastError(), n);
    m = n; OK2(in(a, CONTEXT_FULL, (PVOID *)&x, &m), "InitializeContext: %lu", GetLastError()); m = n; OK1(in(b + 1, CONTEXT_FULL, (PVOID *)&y, &m), "a second one"); if (!x || !y) return;
    OK2(x->ContextFlags == CONTEXT_FULL, "flags %lx", x->ContextFlags); OK1(!((ULONG_PTR)y & 3), "aligned");
    x->Eax = 0x1111; x->Eip = 0x2222; x->SegDs = 0x33; y->Eax = y->Eip = y->SegDs = 0; OK2(cp(y, CONTEXT_CONTROL | CONTEXT_INTEGER, x), "CopyContext: %lu", GetLastError()); OK3(y->Eax == 0x1111 && y->Eip == 0x2222, "%lx %lx", y->Eax, y->Eip); OK2(!y->SegDs, "segments left alone: %lx", y->SegDs);
    SetLastError(0); OK1(!in(a, 0, (PVOID *)&x, &m), "no machine flag must fail"); OK2(GetLastError() == ERROR_INVALID_PARAMETER, "error %lu", GetLastError()); (void)gm;
}
static void t_misc(void)
{
    typedef LONG (WINAPI *PA)(HANDLE, int *); typedef BOOL (WINAPI *PS)(PVOID, ULONG, PULONG, HANDLE, ULONG); typedef BOOL (WINAPI *PG)(HANDLE, PULONG, ULONG, PULONG); typedef BOOL (WINAPI *PST)(HANDLE, const ULONG *, ULONG); typedef int (WINAPI *PAW)(HANDLE);
    typedef LONG (WINAPI *PM)(HANDLE, int, UINT *, UINT *); typedef LONG (WINAPI *PSF)(HANDLE, int *); typedef LONG (WINAPI *PSA)(int); typedef HANDLE (WINAPI *PMP)(POINT, DWORD); typedef BOOL (WINAPI *PAP)(LPCSTR);
    static const struct { const char *n; int v; } P[] = { { "AppPolicyGetProcessTerminationMethod", 0 }, { "AppPolicyGetThreadInitializationType", 0 }, { "AppPolicyGetShowDeveloperDiagnostic", 1 }, { "AppPolicyGetWindowingModel", 2 } };
    PS cs = (PS)t_fn("GetSystemCpuSetInformation"); PG gd = (PG)t_fn("GetProcessDefaultCpuSets"); PST sd = (PST)t_fn("SetProcessDefaultCpuSets"); PAW aw = (PAW)t_fn("GetAwarenessFromDpiAwarenessContext");
    PM dm = (PM)t_fn("GetDpiForMonitor"); PSF sf = (PSF)t_fn("GetScaleFactorForMonitor"); PSA sa = (PSA)t_fn("SetProcessDpiAwareness"); PSF ga = (PSF)t_fn("GetProcessDpiAwareness"); PMP mp = (PMP)t_fn("MonitorFromPoint"); PAP api = (PAP)t_fn("IsApiSetImplemented");
    int i, v; ULONG n = 0, got = 0; BYTE b[2048]; HANDLE m; POINT z; UINT x, y; LONG hr; HDC dc;
    for (i = 0; i < 4; i++) { PA f = (PA)t_fn(P[i].n); if (f) { v = 99; OK1(f((HANDLE)(LONG_PTR)-6, &v) == 0, P[i].n); OK2(v == P[i].v, "is %d", v); } }
    if (cs) { SetLastError(0); OK1(!cs(NULL, 0, &n, GetCurrentProcess(), 0), "no room must fail"); OK3(GetLastError() == ERROR_INSUFFICIENT_BUFFER && n >= 32 && n % 32 == 0, "error %lu, needs %lu", GetLastError(), n); if (n <= sizeof b) { OK2(cs(b, sizeof b, &n, GetCurrentProcess(), 0), "CPU sets: %lu", GetLastError()); OK3(*(DWORD *)b == 32 && *(DWORD *)(b + 8) >= 0x100, "size %lu, id %lx", *(DWORD *)b, *(DWORD *)(b + 8)); } }
    if (gd && sd) { got = 9; OK2(gd(GetCurrentProcess(), NULL, 0, &got), "default sets: %lu", GetLastError()); OK2(!got, "%lu of them", got); OK2(sd(GetCurrentProcess(), NULL, 0), "none again: %lu", GetLastError()); n = 5; SetLastError(0); OK1(!sd(GetCurrentProcess(), &n, 1), "set 5 must fail"); OK2(GetLastError() == ERROR_INVALID_PARAMETER, "error %lu", GetLastError()); }
    if (aw) { OK1(aw((HANDLE)(LONG_PTR)-1) == 0 && aw((HANDLE)(LONG_PTR)-2) == 1 && aw((HANDLE)(LONG_PTR)-4) == 2, "awareness of the contexts"); OK1(aw((HANDLE)(LONG_PTR)-77) == -1, "no context"); }
    if (dm && mp) {
        z.x = z.y = 0; m = mp(z, 1); x = y = 0; hr = dm(m, 0, &x, &y); dc = GetDC(NULL); v = GetDeviceCaps(dc, LOGPIXELSX); ReleaseDC(NULL, dc); OK2(hr == 0, "GetDpiForMonitor %lx", hr); OK4((int)x == v && x == y, "%u x %u, screen %d", x, y, v); OK1(dm(m, 7, &x, &y) == (LONG)0x80070057UL, "type 7"); OK1(dm(m, 0, NULL, &y) == (LONG)0x80070057UL, "NULL");
        if (sf) { v = 0; hr = sf(m, &v); OK3(hr == 0 && v >= 100 && v <= 500, "scale %lx %d", hr, v); }
    }
    if (ga && sa) { v = 9; hr = ga(NULL, &v); OK3(hr == 0 && v >= 0 && v <= 2, "awareness %lx %d", hr, v); OK1(sa(7) == (LONG)0x80070057UL, "awareness 7"); hr = sa(1); OK2(hr == 0 || hr == (LONG)0x80070005UL, "set %lx", hr); OK1(sa(2) == (LONG)0x80070005UL, "a second time must fail"); }
    if (api) { OK1(api("api-ms-win-core-file-l1-1-0"), "a set that is there"); OK1(!api("api-ms-win-nothing-l1-1-0"), "one that is not"); OK1(!api("kernel32"), "a DLL is no set"); }
}

static void t_files(void)
{
    PCF cf = (PCF)t_fn("NtCreateFile"); POF of = (POF)t_fn("NtOpenFile"); PDF df = (PDF)t_fn("NtDeleteFile"); PQA qa = (PQA)t_fn("NtQueryAttributesFile"), qf = (PQA)t_fn("NtQueryFullAttributesFile"); PCL cl = (PCL)t_fn("NtClose"); PRW rd = (PRW)t_fn("NtReadFile"), wr = (PRW)t_fn("NtWriteFile");
    char d[MAX_PATH], a[MAX_PATH]; WCHAR w[MAX_PATH + 8], w2[MAX_PATH + 8]; US u; OA o; IOSB io; HANDLE h = NULL, r = NULL; LONG st; LARGE_INTEGER at, q[8]; char b[32]; static const char *const pre[] = { "\\??\\", "\\DosDevices\\" }; int i;
    if (!cf || !of || !cl || !rd || !wr) return;
    GetCurrentDirectoryA(sizeof d, d); if (d[strlen(d) - 1] == '\\') d[strlen(d) - 1] = 0;
    for (i = 0; i < 2; i++) {
        sprintf(a, "%s%s\\NATEST.TMP", pre[i], d); wide(a, w); oa(&o, us(&u, w), NULL); memset(&io, 0xEE, sizeof io);
        st = cf(&h, GENERIC_READ | GENERIC_WRITE | DELETE | SYNCHRONIZE, &o, &io, NULL, FILE_ATTRIBUTE_NORMAL, 7, 5, 0x20 | 0x40 | (i ? 0 : 0x200000), NULL, 0); OK3(st >= 0, "create %s: %lx", a, st); if (st < 0) continue;
        at.QuadPart = 0; memset(&io, 0xEE, sizeof io); st = wr(h, NULL, NULL, NULL, &io, "0123456789", 10, &at, NULL); OK3(st == 0 && io.info == 10, "write %lx, %lu bytes", st, (DWORD)io.info);
        at.QuadPart = 4; memset(b, 0, sizeof b); st = rd(h, NULL, NULL, NULL, &io, b, 3, &at, NULL); OK4(st == 0 && io.info == 3 && !strcmp(b, "456"), "read %lx, %lu bytes: %s", st, (DWORD)io.info, b);
        at.QuadPart = 100; st = rd(h, NULL, NULL, NULL, &io, b, 3, &at, NULL); OK2(st == (LONG)0xC0000011UL, "behind the end: %lx", st); st = cl(h); OK2(st == 0, "NtClose %lx", st);
        if (qa) { memset(q, 0xEE, sizeof q); st = qa(&o, q); OK3(st == 0 && !(q[4].LowPart & FILE_ATTRIBUTE_DIRECTORY), "attributes %lx: %lx", st, q[4].LowPart); }
        if (qf) { memset(q, 0xEE, sizeof q); st = qf(&o, q); OK3(st == 0 && q[5].QuadPart == 10, "full attributes %lx: %lu bytes", st, q[5].LowPart); }
        st = of(&h, GENERIC_READ | SYNCHRONIZE, &o, &io, 7, 0x20 | 0x40 | 0x400000); OK2(st == 0, "open %lx", st); if (st == 0) cl(h);
        st = of(&h, GENERIC_READ | SYNCHRONIZE, &o, &io, 7, 0x20 | 1); OK2(st == (LONG)0xC0000103UL, "as a folder: %lx", st);
        if (df) { st = df(&o); OK2(st == 0, "delete %lx", st); st = of(&h, GENERIC_READ | SYNCHRONIZE, &o, &io, 7, 0x20); OK2(st == (LONG)0xC0000034UL, "gone: %lx", st); if (qa) { st = qa(&o, q); OK2(st == (LONG)0xC0000034UL, "attributes of nothing: %lx", st); } }
    }
    /* relative to a folder's handle (Rust's remove_dir_all, Go's os.Root) */
    sprintf(a, "\\??\\%s", d); wide(a, w); oa(&o, us(&u, w), NULL); st = of(&r, 0x100001 /* list, synchronize */ | 0x80, &o, &io, 7, 0x20 | 1); OK3(st == 0, "folder %s: %lx", a, st);
    if (st == 0) {
        wide("NATEST2.TMP", w2); oa(&o, us(&u, w2), r); st = cf(&h, GENERIC_WRITE | SYNCHRONIZE | DELETE, &o, &io, NULL, FILE_ATTRIBUTE_NORMAL, 7, 2, 0x20 | 0x40 | 0x1000, NULL, 0); OK2(st == 0, "create in it: %lx", st); if (st == 0) cl(h);
        if (qa) { st = qa(&o, q); OK2(st == (LONG)0xC0000034UL, "deleted when closed: %lx", st); } cl(r);
    }
    st = cl((HANDLE)(ULONG_PTR)0xDEAD0); OK2(st == (LONG)0xC0000008UL, "no handle: %lx", st);
}
static void t_pipe(void)
{
    PNP np = (PNP)t_fn("NtCreateNamedPipeFile"); POF of = (POF)t_fn("NtOpenFile"); OA o; US u, e; IOSB io; HANDLE fs = NULL, s = NULL, c = NULL, s2 = NULL, c2 = NULL; WCHAR w[32]; LONG st; LARGE_INTEGER t; DWORD n; char b[32]; OVERLAPPED ov;
    if (!np || !of || g_nine) return;
    wide("\\??\\PIPE\\", w); oa(&o, us(&u, w), NULL); o.attr = 0;
    st = of(&fs, SYNCHRONIZE | GENERIC_READ, &o, &io, 3, 0x20); OK2(st == 0, "the pipes' file system: %lx", st); if (st) return;
    e.n = e.max = 0; e.s = NULL; t.QuadPart = -500000;
    oa(&o, &e, fs); st = np(&s, GENERIC_READ | SYNCHRONIZE | FILE_WRITE_ATTRIBUTES, &o, &io, FILE_SHARE_WRITE, 2, 0, 0, 0, 0, 1, 65536, 65536, &t); OK2(st == 0, "a pipe without a name: %lx", st); if (st) return;
    oa(&o, &e, s); o.attr = 2; st = of(&c, GENERIC_WRITE | SYNCHRONIZE | FILE_READ_ATTRIBUTES, &o, &io, 0, 0x20 | 0x40); OK2(st == 0, "its other end: %lx", st); if (st) return;
    oa(&o, &e, fs); st = np(&s2, GENERIC_READ | SYNCHRONIZE, &o, &io, FILE_SHARE_WRITE, 2, 0, 0, 0, 0, 1, 4096, 4096, NULL); OK2(st == 0, "a second pipe: %lx", st); oa(&o, &e, s2); st = of(&c2, GENERIC_WRITE | SYNCHRONIZE, &o, &io, 0, 0x20 | 0x40); OK2(st == 0, "its other end: %lx", st);
    memset(&ov, 0, sizeof ov); ov.hEvent = CreateEventA(NULL, TRUE, FALSE, NULL); OK2(WriteFile(c2, "two", 3, &n, NULL), "write 2: %lu", GetLastError()); OK2(WriteFile(c, "hello", 5, &n, NULL), "write: %lu", GetLastError());
    memset(b, 0, sizeof b); if (!ReadFile(s, b, sizeof b, &n, &ov)) { OK2(GetLastError() == ERROR_IO_PENDING, "read: %lu", GetLastError()); GetOverlappedResult(s, &ov, &n, TRUE); } OK3(n == 5 && !strcmp(b, "hello"), "%lu bytes: %s", n, b);
    memset(b, 0, sizeof b); ResetEvent(ov.hEvent); if (!ReadFile(s2, b, sizeof b, &n, &ov)) GetOverlappedResult(s2, &ov, &n, TRUE); OK3(n == 3 && !strcmp(b, "two"), "%lu bytes: %s", n, b);
    CloseHandle(c); ResetEvent(ov.hEvent); SetLastError(0); st = ReadFile(s, b, sizeof b, &n, &ov) || (GetLastError() == ERROR_IO_PENDING && GetOverlappedResult(s, &ov, &n, TRUE)); OK3(!st && GetLastError() == ERROR_BROKEN_PIPE, "the writer is gone: %ld, error %lu", st, GetLastError());
    CloseHandle(s); CloseHandle(s2); CloseHandle(c2); CloseHandle(fs);
}
static void t_key(void)
{
    typedef LONG (WINAPI *PO)(HANDLE *, DWORD, OA *, ULONG); typedef LONG (WINAPI *PF)(US *); typedef LONG (WINAPI *PQ)(HANDLE, US *, int, PVOID, ULONG, PULONG); typedef LONG (WINAPI *PS)(HANDLE, US *, ULONG, ULONG, PVOID, ULONG); typedef LONG (WINAPI *PK)(HANDLE, int, PVOID, ULONG, PULONG);
    typedef LONG (WINAPI *PT)(HANDLE, DWORD, ULONG, HANDLE *);
    PO op = (PO)t_fn("NtOpenKeyEx"); PF fk = (PF)t_fn("RtlFormatCurrentUserKeyPath"); PQ qv = (PQ)t_fn("NtQueryValueKey"); PS sv = (PS)t_fn("NtSetValueKey"); PK qk = (PK)t_fn("NtQueryKey"); PCL cl = (PCL)t_fn("NtClose"); PT pt = (PT)t_fn("NtOpenProcessTokenEx");
    OA o; US u; WCHAR w[300], v[8]; HANDLE h = NULL; HKEY k; LONG st; DWORD b[64], n, f; DWORD disp;
    if (!qv || !sv || !cl) return;
    if (!g_nine && op) { wide("\\Registry\\Machine\\Software", w); oa(&o, us(&u, w), NULL); st = op(&h, KEY_READ, &o, 0); OK2(st == 0, "NtOpenKeyEx %lx", st); if (!st) cl(h); st = op(&h, KEY_READ, &o, 0x1000); OK2(st == (LONG)0xC000000DUL, "unknown option: %lx", st); }
    if (!g_nine && fk && op) { st = fk(&u); OK2(st == 0, "the user's key: %lx", st); if (!st) { OK2(u.s[0] == '\\' && u.s[15] == 'S' && u.s[16] == '-', "%u bytes", u.n); oa(&o, &u, NULL); st = op(&h, KEY_READ, &o, 0); OK2(st == 0, "opened: %lx", st); if (!st) cl(h); } }
    RegCreateKeyExA(HKEY_CURRENT_USER, "Software\\RexNaTest", 0, NULL, 0, KEY_ALL_ACCESS, NULL, &k, &disp);
    wide("val", v); us(&u, v); wide("text", w); st = sv(k, &u, 0, REG_SZ, w, 10); OK2(st == 0, "NtSetValueKey %lx", st);
    n = 0; st = qv(k, &u, 2, b, sizeof b, &n); OK4(st == 0 && b[1] == REG_SZ && b[2] == 10, "partial %lx: type %lu, %lu bytes", st, b[1], b[2]); OK2(n == 22, "needs %lu", n); OK1(!memcmp(b + 3, w, 10), "the text");
    st = qv(k, &u, 1, b, sizeof b, &n); OK4(st == 0 && b[3] == 10 && b[4] == 6, "full %lx: data %lu, name %lu", st, b[3], b[4]); if (!st) OK2(!memcmp((BYTE *)b + b[2], w, 10), "the text at %lu", b[2]);
    st = qv(k, &u, 2, b, 14, &n); OK3(st == (LONG)0x80000005UL && n == 22, "short buffer: %lx, needs %lu", st, n); st = qv(k, &u, 2, b, 4, &n); OK3(st == (LONG)0xC0000023UL && n == 22, "no buffer: %lx, needs %lu", st, n);
    wide("none", v); us(&u, v); st = qv(k, &u, 2, b, sizeof b, &n); OK2(st == (LONG)0xC0000034UL, "no such value: %lx", st);
    if (qk) { st = qk(k, 2, b, sizeof b, &n); OK4(st == 0 && b[8] == 1 && b[5] == 0, "key %lx: %lu values, %lu keys", st, b[8], b[5]); }
    RegCloseKey(k); RegDeleteKeyA(HKEY_CURRENT_USER, "Software\\RexNaTest");
    if (!g_nine && pt) { typedef BOOL (WINAPI *PG)(HANDLE, PDWORD); PG gi = (PG)t_fn("GetHandleInformation"); h = NULL; st = pt(GetCurrentProcess(), TOKEN_QUERY, 2, &h); OK2(st == 0 && h, "token: %lx", st); if (h && gi && gi(h, &f)) OK2(f & 1, "inherited: %lx", f); if (h) cl(h); }
}
static void t_rtl(void)
{
    typedef LONG (WINAPI *PD)(US *, US *, BOOLEAN); typedef void (WINAPI *PV)(DWORD *, DWORD *, DWORD *); typedef LONG (WINAPI *PT)(PULONG, PULONG, PULONG); typedef LONG (WINAPI *PC)(PVOID, CRITICAL_SECTION *, PLARGE_INTEGER); typedef void (WINAPI *PI)(PVOID); typedef LONG (WINAPI *PN2)(WCHAR *, US *, WCHAR **, PVOID);
    typedef LONG (WINAPI *PDE)(BOOLEAN, PLARGE_INTEGER); typedef LONG (WINAPI *PSR)(ULONG, BOOLEAN, PULONG);
    PD dn = (PD)t_fn("RtlDowncaseUnicodeString"); PV vn = (PV)t_fn("RtlGetNtVersionNumbers"); PT tr = (PT)t_fn("NtQueryTimerResolution"); PSR sr = (PSR)t_fn("NtSetTimerResolution"); PC sl = (PC)t_fn("RtlSleepConditionVariableCS"); PI ci = (PI)t_fn("RtlInitializeConditionVariable"); PN2 pn = (PN2)t_fn("RtlDosPathNameToNtPathName_U_WithStatus"); PDE de = (PDE)t_fn("NtDelayExecution");
    US a, b; WCHAR w[64], x[64]; DWORD m = 0, n = 0, c = 0, t0; LARGE_INTEGER t; CRITICAL_SECTION cs; PVOID cv; LONG st;
    if (dn) { wide("ABC xYz", w); w[7] = 0xC7; w[8] = 0; us(&a, w); b.s = x; b.max = sizeof x; b.n = 0; st = dn(&b, &a, FALSE); OK4(st == 0 && b.n == 16 && x[0] == 'a' && x[5] == 'y' && x[7] == 0xE7, "%lx, %u bytes, %x", st, b.n, x[7]); b.max = 6; st = dn(&b, &a, FALSE); OK2(st == (LONG)0x80000005UL, "too short: %lx", st); }
    if (vn) { vn(&m, &n, &c); OK4(m >= 3 && (c & 0xFFFF) > 300 && (c >> 28), "version %lu.%lu build %lx", m, n, c); }
    if (tr) { st = tr(&m, &n, &c); OK4(st == 0 && m >= n && m >= c && c, "resolution %lx: %lu %lu", st, m, c); t_say("  clock tick %lu (100 ns), finest %lu, now %lu", m, n, c); if (sr) { st = sr(10000, TRUE, &c); OK3(st == 0 && c, "set %lx: %lu", st, c); st = sr(10000, FALSE, &c); OK2(st == 0, "back: %lx", st); st = sr(10000, FALSE, &c); OK2(st == (LONG)0xC0000245UL, "once more: %lx", st); } }
    if (sl && ci) { InitializeCriticalSection(&cs); ci(&cv); EnterCriticalSection(&cs); t.QuadPart = -2000000; t0 = GetTickCount(); st = sl(&cv, &cs, &t); t0 = GetTickCount() - t0; OK3(st == 0x102 && t0 >= 150 && t0 < 1000, "condition variable: %lx after %lu ms", st, t0); LeaveCriticalSection(&cs); }
    if (pn && !g_nine) { wide("C:\\AUTOEXEC.BAT", w); st = pn(w, &a, NULL, NULL); OK2(st == 0, "path %lx", st); if (!st) OK3(a.s[0] == '\\' && a.n >= 38, "%u bytes, begins %c", a.n, (char)a.s[0]); wide("", w); st = pn(w, &a, NULL, NULL); OK2(st < 0, "an empty one: %lx", st); }
    if (de) { t.QuadPart = -1000000; t0 = GetTickCount(); st = de(FALSE, &t); t0 = GetTickCount() - t0; OK3(st == 0 && t0 >= 60 && t0 < 800, "100 ms: %lx, %lu ms", st, t0); }
}
int main(int argc, char **argv)
{
    int r = t_begin(argc, argv); if (r) return r;
    g_nine = (GetVersion() & 0x80000000UL) != 0;
    t_say("processes and threads"); t_proc(); t_say("memory"); t_mem(); t_say("contexts"); t_ctx(); t_say("policies, sets, monitors"); t_misc(); t_say("files"); t_files(); t_say("pipes"); t_pipe(); t_say("keys"); t_key(); t_say("runtime library"); t_rtl();
    return t_end("NATEST");
}
