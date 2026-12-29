/*
 * RetroExtender - REX64.EXE: drivers of x64 programs, the program's side:
 * services whose driver is an x64 one, devices such a driver has made.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 *
 * The driver runs in SYSTEM64\REX64DRV.EXE (drv/), a process of its own.  An
 * open device is a named pipe to it: a real handle of Windows, which can be
 * closed, copied and waited for like any other.  Everything Windows has
 * itself - its own drivers, x86 drivers - goes to Windows as ever.
 */
#include "r64.h"
#include <winsvc.h>
#include "r64dev.h"
#include "sys/r64sys.h"

/* ---- privileged work for the driver host ---- */
static HANDLE pdrv; extern int r64_host;
SYS(RexPriv)
{
    HANDLE h = pdrv; R64PRIV *q = PA(R64PRIV, 0), t; DWORD n, e = 0;
    if (!h) { int i; for (i = 0; i < 2; i++) { HANDLE x = CreateFileA("\\\\.\\REX64", GENERIC_READ | GENERIC_WRITE, 0, 0, OPEN_EXISTING, 0, 0); if (x != INVALID_HANDLE_VALUE) { h = pdrv = x; r64_host = 1; break; } if (i || !drv_service(0)) { trace("no driver REX64.SYS for privileged work (error %d)", GetLastError()); RET(0xC0000034u); return; } } }
    if (q->op == PV_RAM) { u32 b[11], n2; LONG (__stdcall *f)(u32, void*, u32, u32*) = (void*)GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "NtQuerySystemInformation"); LONG r = f ? f(0, b, sizeof b, &n2) : -1; MEMORYSTATUS ms; if (r >= 0 && b[2] == 4096) q->a = b[5]; else { ms.dwLength = sizeof ms; GlobalMemoryStatus(&ms); q->a = (u32)(ms.dwTotalPhys >> 12) + 0x200; } trace("RexPriv: highest page of memory %x (%x)", q->a, r); }       /* SystemBasicInformation: the highest page of memory */
    xcpy(&t, q, sizeof t); if (!DeviceIoControl(h, R64_PRIV, &t, sizeof t, 0, 0, &n, 0)) e = GetLastError(); else xcpy(q, &t, sizeof t);
    RET(!e ? 0 : e == ERROR_PRIVILEGE_NOT_HELD ? 0xC0000061u : e == ERROR_INVALID_FUNCTION ? 0xC0000010u : 0xC000000Du);
}

/* The usual privileged instructions of a driver (in, out by DX; rdmsr, wrmsr) without the way through its exception handlers: a scan of the PCI
 * bus is ten thousands of them.  What is refused, and all else, goes that way (drv/host.c). */
int r64_host; static u32 cf8;
static u32 priv(R64PRIV *q) { DWORD n; return DeviceIoControl(pdrv, R64_PRIV, q, sizeof *q, 0, 0, &n, 0) ? q->st : 0xC0000001u; }
int priv_fast(CPU *c)                                           /* 1: done, the instruction is behind us */
{
    u8 *p = (u8*)h32(c->rip); u32 n = 0, sz = 4, op, port; R64PRIV q; if ((c->rip >> 32) || !pdrv) return 0; xset(&q, 0, sizeof q); if (*p == 0x66) { sz = 2; n = 1; } op = p[n++];
    if (op == 0x0F && n == 1 && (p[1] == 0x32 || p[1] == 0x30)) { q.op = p[1] == 0x32 ? PV_RDMSR : PV_WRMSR; q.a = (u32)c->r[RCX]; q.v = (u32)c->r[RAX] | c->r[RDX] << 32; if (priv(&q)) return 0; if (p[1] == 0x32) { c->r[RAX] = (u32)q.v; c->r[RDX] = (u32)(q.v >> 32); } c->rip += 2; return 1; }
    if (op < 0xEC || op > 0xEF) return 0; if (!(op & 1)) sz = 1; port = (u16)c->r[RDX]; q.size = sz; q.a = port; q.v = sz == 1 ? (u8)c->r[RAX] : sz == 2 ? (u16)c->r[RAX] : (u32)c->r[RAX];
    /* CF8h is kept and goes out together with the access to CFCh: Windows' own use of the two does not get between */
    if (port == 0xCF8 && sz == 4) { if (op & 2) cf8 = (u32)c->r[RAX]; else c->r[RAX] = cf8; c->rip += n; return 1; }
    if (port >= 0xCFC && port + sz <= 0xD00 && (cf8 & 0x80000000u)) { q.op = op & 2 ? PV_PCIW : PV_PCIR; q.a = (cf8 & ~3u) | (port - 0xCFC); } else q.op = op & 2 ? PV_OUT : PV_IN;
    if (priv(&q)) return 0; if (!(op & 2)) { if (sz == 1) *(u8*)&c->r[RAX] = (u8)q.v; else if (sz == 2) *(u16*)&c->r[RAX] = (u16)q.v; else c->r[RAX] = (u32)q.v; } c->rip += n; return 1;
}

/* ---- open devices ---- */
#define ND 64
static struct { HANDLE h; int pipe; } dv[ND]; static CRITICAL_SECTION pcs[ND], dcs; static int npipe;       /* pipe: handles of the same open device take turns */
static void init(void) { static LONG once, done; int i; if (done) return; if (!InterlockedExchange(&once, 1)) { InitializeCriticalSection(&dcs); for (i = 0; i < ND; i++) InitializeCriticalSection(&pcs[i]); done = 1; } else while (!done) Sleep(1); }
int dev_of(HANDLE h) { int i; if (npipe) for (i = 0; i < ND; i++) if (dv[i].h == h && h) return i; return -1; }
static void put_dev(HANDLE h, int p) { int i; EnterCriticalSection(&dcs); for (i = 0; i < ND; i++) if (!dv[i].h) { dv[i].pipe = p < 0 ? npipe++ % ND : p; dv[i].h = h; break; } LeaveCriticalSection(&dcs); }
static int wr(HANDLE h, const void *p, u32 n) { DWORD k; while (n) { if (!WriteFile(h, p, n > 32768 ? 32768 : n, &k, 0) || !k) return 0; p = (u8*)p + k; n -= k; } return 1; }
static int rd(HANDLE h, void *p, u32 n) { DWORD k; while (n) { if (!ReadFile(h, p, n, &k, 0) || !k) return 0; p = (u8*)p + k; n -= k; } return 1; }
static u32 dos_err(u32 st)                                      /* Windows' own table of errors */
{
    ULONG (WINAPI *f)(LONG) = (void*)GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "RtlNtStatusToDosError"); return !st ? 0 : f ? f(st) : ERROR_GEN_FAILURE;
}
/* one request; the status of the driver, or C0000184h.. when the host is gone */
static u32 talk(HANDLE h, int lock, DVREQ *q, const void *in, void *out, u64 *info)
{
    DVREP r; u32 st = 0xC000009Du; q->magic = DV_MAGIC; q->pid = GetCurrentProcessId(); q->tid = GetCurrentThreadId(); *info = 0; if (q->in > DV_MAX || q->out > DV_MAX) return 0xC000009Au;
    if (lock >= 0) EnterCriticalSection(&pcs[lock]);
{   /* small ones go in one piece each way: a request then costs one change of the process there and one back */
        u8 b[4096 + 16]; u32 n = sizeof *q, k; int ok; DWORD g = 0; xcpy(b, q, n); r.out = 0;
        if (n + q->in + (q->same ? 0 : q->outin) <= 4096) { xcpy(b + n, in, q->in); n += q->in; if (!q->same) { xcpy(b + n, out, q->outin); n += q->outin; } ok = wr(h, b, n); } else ok = wr(h, b, n) && wr(h, in, q->in) && (q->same || wr(h, out, q->outin));
        for (n = 0; ok && n < sizeof r; n += g) ok = ReadFile(h, b + n, 4096 - n, &g, 0) && g;
        if (ok) { xcpy(&r, b, sizeof r); if (r.magic == DV_MAGIC && r.out <= q->out) { k = n - sizeof r; if (k > r.out) k = r.out; xcpy(out, b + sizeof r, k); if (rd(h, (u8*)out + k, r.out - k)) { st = r.status; *info = r.info; } } }
    }
    if (lock >= 0) LeaveCriticalSection(&pcs[lock]); return st;
}
static void up(WCHAR *d, const WCHAR *s, u32 max) { u32 n = wlen(d); for (; *s && n < max - 1; s++) d[n++] = *s >= 'a' && *s <= 'z' ? *s - 32 : *s == '\\' ? '/' : *s; d[n] = 0; }
static HANDLE knock(const WCHAR *pipe, u32 acc) { HANDLE h; int i; for (i = 0; i < 20; i++) { h = CreateFileW(pipe, acc, 0, 0, OPEN_EXISTING, SECURITY_SQOS_PRESENT | SECURITY_IDENTIFICATION, 0); if (h != INVALID_HANDLE_VALUE || GetLastError() != ERROR_PIPE_BUSY) break; WaitNamedPipeW(pipe, 500); } return h; }
/* CreateFile has failed for \\.\NAME: is it a device of a driver host?  0: no */
HANDLE dev_open(const WCHAR *name, u32 acc, u32 share, u32 flags, u32 *err)
{
    WCHAR p[300], dev[130]; const WCHAR *s, *rest; u32 n = 0, st; HANDLE h; DVREQ q; u64 info; if (!((name[0] == '\\' && name[1] == '\\' && (name[2] == '.' || name[2] == '?') && name[3] == '\\') || (name[0] == '\\' && name[1] == '?' && name[2] == '?' && name[3] == '\\'))) return 0;
    init(); s = name + 4; if (!xcmp(s, L"GLOBALROOT\\", 22)) return 0; if (!xcmp(s, L"Global\\", 14)) s += 7;
    for (rest = s; *rest && *rest != '\\' && n < 128; ) dev[n++] = *rest++; dev[n] = 0; if (!n) return 0;
    p[0] = 0; wcat(p, DV_PIPE); up(p, dev, 260); h = knock(p, GENERIC_READ | GENERIC_WRITE); if (h == INVALID_HANDLE_VALUE) { if (GetLastError() == ERROR_ACCESS_DENIED) { *err = ERROR_ACCESS_DENIED; return INVALID_HANDLE_VALUE; } return 0; }
    xset(&q, 0, sizeof q); q.op = DV_CREATE; q.code = acc; q.a = share; q.b = flags; q.in = 2 * wlen(rest); st = talk(h, -1, &q, rest, 0, &info);
    if (st & 0x80000000u) { trace("device %S: its driver says %x", dev, st); CloseHandle(h); *err = dos_err(st); return INVALID_HANDLE_VALUE; }
    put_dev(h, -1); trace("device %S: of an x64 driver, handle %x", dev, h); *err = 0; return h;
}
static void fin(CPU *c, u64 ovat, u32 st, u64 info, u64 at_n, int ov)        /* how it came out, for a call with or without OVERLAPPED (then: done at once) */
{
    THR *t = thr_cur(); u32 e = dos_err(st); if (at_n) *(u32*)h32(at_n) = (u32)info;
    if (ov && ovat) { u8 *p = (u8*)h32(ovat); u64 ev = *(u64*)(p + 24); *(u64*)p = st; *(u64*)(p + 8) = info; if (ev) SetEvent((HANDLE)(h32(ev) & ~1u)); }
    TEB64(t, 0x68, u32) = e; RET(!(st & 0x80000000u) || 0);
}
int dev_ioctl(CPU *c)                                           /* 1: it was one of these devices */
{
    int i = dev_of((HANDLE)A32(0)); DVREQ q; u64 info; u32 st; void *in = PA(void, 2), *out = PA(void, 4); if (i < 0) return 0;
    xset(&q, 0, sizeof q); q.op = DV_IOCTL; q.code = (u32)ARG(c, 1); q.in = in ? (u32)ARG(c, 3) : 0; q.out = out ? (u32)ARG(c, 5) : 0; q.same = in == out && in && (q.code & 3) == 3; q.outin = q.same || !(q.code & 3) ? 0 : q.out;
    if ((q.in && IsBadReadPtr(in, q.in)) || (q.out && IsBadWritePtr(out, q.out))) { fin(c, ARG(c, 7), 0xC0000005u, 0, ARG(c, 6), 1); return 1; }
    st = talk(dv[i].h, dv[i].pipe, &q, in, out, &info); if (r64_trace > 1 || (st >> 30) == 3) trace("DeviceIoControl(%x, %x, in %d, out %d) = %x, %d bytes", dv[i].h, q.code, q.in, q.out, st, (u32)info); fin(c, ARG(c, 7), st, info, ARG(c, 6), 1); return 1;
}
/* Requests to Windows' own disk drivers whose structures hold something of the size of a pointer: ATA_PASS_THROUGH_EX (48 bytes, 40 for the
 * 32-bit driver), SCSI_PASS_THROUGH (56, 44), and both with _DIRECT.  What follows the head in the buffer moves with it. */
int pass_ioctl(CPU *c)
{
    u32 code = (u32)ARG(c, 1), il = (u32)ARG(c, 3), ol = (u32)ARG(c, 5), ata = code == 0x4D02C || code == 0x4D030, dir = code == 0x4D014 || code == 0x4D030, h64 = ata ? 48 : 56, h32_ = ata ? 40 : 44, d = h64 - h32_, n, e, ovat = A32(7); u8 *in = PA(u8, 2), *out = PA(u8, 4), *b; DWORD k = 0; BOOL r; OVERLAPPED o;
    if ((!ata && !dir && code != 0x4D004) || !in || il < h64 || IsBadReadPtr(in, il) || *(u16*)in != h64 || (ol && ol < h64)) return 0;
    n = (il > ol ? il : ol) + 16; b = xalloc(n); if (!b) return 0; xset(b, 0, n);
    xcpy(b, in, 20); *(u16*)b = (u16)h32_; *(u32*)(b + 20) = dir ? h32(*(u64*)(in + 24)) : *(u32*)(in + 24) >= h64 ? *(u32*)(in + 24) - d : *(u32*)(in + 24);
    if (ata) xcpy(b + 24, in + 32, 16); else { *(u32*)(b + 24) = *(u32*)(in + 32) >= h64 ? *(u32*)(in + 32) - d : *(u32*)(in + 32); xcpy(b + 28, in + 36, 16); } xcpy(b + h32_, in + h64, il - h64);
    xset(&o, 0, sizeof o); if (ovat) o.hEvent = CreateEventA(0, 1, 0, 0);
    r = DeviceIoControl((HANDLE)A32(0), code, b, il - d, b, ol ? ol - d : 0, &k, ovat ? &o : 0); e = GetLastError(); if (ovat) { if (!r && e == ERROR_IO_PENDING) { r = GetOverlappedResult((HANDLE)A32(0), &o, &k, TRUE); e = GetLastError(); } CloseHandle(o.hEvent); }
    if (r && out && ol) { xcpy(out, b, 20); *(u16*)out = (u16)h64; *(u64*)(out + 24) = dir ? *(u64*)(in + 24) : *(u32*)(b + 20) >= h32_ ? *(u32*)(b + 20) + d : *(u32*)(b + 20); if (ata) xcpy(out + 32, b + 24, 16); else { *(u32*)(out + 32) = *(u32*)(b + 24) >= h32_ ? *(u32*)(b + 24) + d : *(u32*)(b + 24); xcpy(out + 36, b + 28, 16); } if (k > h32_) xcpy(out + h64, b + h32_, k - h32_ > ol - h64 ? ol - h64 : k - h32_); if (k >= h32_) k += d; }
    xfree(b); if (PA(DWORD, 6)) *PA(DWORD, 6) = k; if (ovat) { u8 *p = (u8*)ovat; *(u64*)p = r ? 0 : 0xC0000001u; *(u64*)(p + 8) = k; if (*(u64*)(p + 24)) SetEvent((HANDLE)(h32(*(u64*)(p + 24)) & ~1u)); } if (r64_trace > 1) trace("pass-through %x: %d (error %d), %d bytes", code, r, r ? 0 : e, k); lasterr(e); RET(r); return 1;
}
int dev_rw(CPU *c, int write)
{
    int i = dev_of((HANDLE)A32(0)); DVREQ q; u64 info; u32 st; void *b = PA(void, 1); u8 *ov = PA(u8, 4); if (i < 0) return 0;
    xset(&q, 0, sizeof q); q.op = write ? DV_WRITE : DV_READ; if (write) q.in = (u32)ARG(c, 2); else q.out = (u32)ARG(c, 2); if (ov) q.off = *(u64*)(ov + 16);
    st = talk(dv[i].h, dv[i].pipe, &q, b, b, &info); fin(c, ARG(c, 4), st, info, ARG(c, 3), 1); return 1;
}
SYS(CloseHandle) { HANDLE h = (HANDLE)A32(0); int i = dev_of(h); BOOL r; THR *t = thr_cur(); static __typeof__(CloseHandle) *f; if (!f) f = r64_io("CloseHandle", CloseHandle); if (i >= 0) dv[i].h = 0; job_closing(h); SetLastError(TEB64(t, 0x68, u32)); r = f(h); TEB64(t, 0x68, u32) = GetLastError(); RET(r); }
void dev_dup(HANDLE from, HANDLE to, u32 opt) { int i = dev_of(from); if (i >= 0) put_dev(to, dv[i].pipe); if (i >= 0 && (opt & 1)) dv[i].h = 0; }

/* ---- the services ---- */
typedef SC_HANDLE (WINAPI *OPENS)(SC_HANDLE, LPCWSTR, DWORD);
static void *adv(const char *n) { return (void*)GetProcAddress(LoadLibraryA("ADVAPI32.DLL"), n); }
typedef struct SV { struct SV *next; SC_HANDLE h; WCHAR name[128]; } SV; static SV *svs;
static void note(SC_HANDLE h, const WCHAR *n) { SV *s; if (!h || wlen(n) > 127) return; init(); EnterCriticalSection(&dcs); for (s = svs; s && s->h; s = s->next) ; if (!s) { s = xalloc(sizeof *s); s->next = svs; svs = s; } xcpy(s->name, n, 2 * wlen(n) + 2); s->h = h; LeaveCriticalSection(&dcs); }
static WCHAR *name_of(SC_HANDLE h) { SV *s; for (s = svs; s; s = s->next) if (s->h == h && h) return s->name; return 0; }
static int x64file(const WCHAR *p) { HANDLE f = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, 0, 0); u8 h[0x400]; DWORD n = 0; u32 pe; if (f == INVALID_HANDLE_VALUE) return 0; ReadFile(f, h, sizeof h, &n, 0); CloseHandle(f); if (n < 0x100 || h[0] != 'M' || h[1] != 'Z') return 0; pe = *(u32*)(h + 0x3C); return pe < 0x3e0 && *(u32*)(h + pe) == 0x4550 && *(u16*)(h + pe + 4) == 0x8664; }
/* the file a driver's service names: \??\C:\X.SYS, \SystemRoot\..., SYSTEM32\DRIVERS\X.SYS, or nothing: SYSTEM32\DRIVERS\service.SYS */
static void image(const WCHAR *svc, const WCHAR *p, WCHAR *out)
{
    WCHAR w[MAX_PATH]; u32 n; GetWindowsDirectoryW(w, MAX_PATH - 1); wcat(w, L"\\"); out[0] = 0; if (p && *p == '"') p++;
    if (!p || !*p) { wcat(out, w); wcat(out, L"SYSTEM32\\DRIVERS\\"); wcat(out, svc); wcat(out, L".SYS"); return; }
    if (wlen(p) > MAX_PATH - 40) return; if (!xcmp(p, L"\\??\\", 8)) p += 4; else if (p[0] == '\\' && (p[1] | 32) == 's' && (p[2] | 32) == 'y' && (p[7] | 32) == 'r') { p += 12; wcat(out, w); } else if (p[0] != '\\' && p[1] != ':') wcat(out, w);
    wcat(out, p); n = wlen(out); if (n && out[n - 1] == '"') out[n - 1] = 0;
}
/* this service's x64 driver: its file; 0: Windows' business */
static int ours(const WCHAR *svc, WCHAR *file)
{
    static u8 b[0x2000]; QUERY_SERVICE_CONFIGW *q = (void*)b; DWORD n; SC_HANDLE m, s; int r = 0; SC_HANDLE (WINAPI *om)(LPCWSTR, LPCWSTR, DWORD) = adv("OpenSCManagerW"); OPENS os = adv("OpenServiceW"); BOOL (WINAPI *qc)(SC_HANDLE, void*, DWORD, DWORD*) = adv("QueryServiceConfigW"); BOOL (WINAPI *cl)(SC_HANDLE) = adv("CloseServiceHandle");
    if (!om || !os || !qc || !cl || !svc) return 0; init(); EnterCriticalSection(&dcs);
    if ((m = om(0, 0, SC_MANAGER_CONNECT)) != 0) { if ((s = os(m, svc, SERVICE_QUERY_CONFIG)) != 0) { if (qc(s, q, sizeof b, &n) && (q->dwServiceType & 3)) { image(svc, q->lpBinaryPathName, file); r = x64file(file); } cl(s); } cl(m); }
    LeaveCriticalSection(&dcs); return r;
}
static u32 control(const WCHAR *svc, u32 op, u64 *info, u32 *pid) /* asks the host of this service; status, or 1: there is none */
{
    WCHAR p[300]; HANDLE h; DVREQ q; DVREP r; u32 st = 1; p[0] = 0; wcat(p, DV_CTRL); up(p, svc, 280); h = knock(p, GENERIC_READ | GENERIC_WRITE); if (h == INVALID_HANDLE_VALUE) return GetLastError() == ERROR_ACCESS_DENIED ? 0xC0000022u : 1;
    xset(&q, 0, sizeof q); q.magic = DV_MAGIC; q.op = op; if (wr(h, &q, sizeof q) && rd(h, &r, sizeof r)) { st = r.status; *info = r.info; *pid = r.pad; } CloseHandle(h); return st;
}
/* NT 3.1 gives administrators no right to load drivers; RetroExtender asks the user once for each program (REXSHIM).  His No holds here too, although
   the host could do without that right.  1: go on */
extern HMODULE r64_shim(void);
static int allowed(void)
{
    BOOL (WINAPI *adj)(HANDLE, BOOL, void*, DWORD, void*, DWORD*); HANDLE t; struct { DWORD n; LUID l; DWORD a; } p; BOOL r; DWORD e; if ((r64_ver() & 0xffff) != 0x0A03 || !r64_shim()) return 1;
    adj = (void*)GetProcAddress(r64_shim(), "AdjustTokenPrivileges"); if (!adj || !OpenProcessToken(GetCurrentProcess(), 0x28, &t)) return 1; p.n = 1; p.l.LowPart = 10; p.l.HighPart = 0; p.a = 2; r = adj(t, FALSE, &p, 0, 0, 0); e = GetLastError(); CloseHandle(t); return r && e == 0;
}
static u32 start_host(const WCHAR *svc, const WCHAR *file)      /* 0: the driver runs; else the error */
{
    WCHAR *line = xalloc(4096), *a, app[MAX_PATH + 16];        /* (the program by its name: NT 3.1 does not find one that stands in quotes) */ char ev[40]; HANDLE h[2]; STARTUPINFOW si; PROCESS_INFORMATION pi; u64 i; u32 pid; DWORD w, e; static LONG no;
    BOOL (WINAPI *create)(const WCHAR*, WCHAR*, void*, void*, BOOL, DWORD, void*, const WCHAR*, STARTUPINFOW*, PROCESS_INFORMATION*) = own_proc(GetModuleHandleA("KERNEL32.DLL"), "CreateProcessW");      /* Windows' own: RetroExtender's looks after the window of the new program, and this one has none */
    if (!create) create = k32("CreateProcessW"); SetEnvironmentVariableA("REX_PAR", 0);
    if (!control(svc, DV_QUERY, &i, &pid)) { xfree(line); return ERROR_SERVICE_ALREADY_RUNNING; }
    if (!allowed()) { trace("DRIVER %S: the user does not allow this program a driver, or the account has no right to", svc); xfree(line); return ERROR_ACCESS_DENIED; }
    fmt(ev, 40, "REX64R%x-%x", GetCurrentProcessId(), InterlockedIncrement(&no)); h[0] = CreateEventA(0, 1, 0, ev); { char d[MAX_PATH + 40]; fmt(d, sizeof d, "\"%sREX64W.EXE\"%s \"%sSYSTEM64\\REX64DRV.EXE\" \"", r64_dir, r64_direct ? "" : " /I", r64_dir); for (a = line, w = 0; d[w]; w++) *a++ = (u8)d[w]; *a = 0; }
    { char d[MAX_PATH + 16]; fmt(d, sizeof d, "%sREX64W.EXE", r64_dir); for (w = 0; d[w]; w++) app[w] = (u8)d[w]; app[w] = 0; }
    wcat(line, svc); wcat(line, L"\" \""); wcat(line, file); wcat(line, L"\" "); a = line + wlen(line); for (w = 0; ev[w]; w++) *a++ = (u8)ev[w]; *a = 0;
    xset(&si, 0, sizeof si); si.cb = sizeof si; si.dwFlags = STARTF_USESHOWWINDOW; if (!create || !create(app, line, 0, 0, FALSE, CREATE_NEW_PROCESS_GROUP | DETACHED_PROCESS, 0, 0, &si, &pi)) { e = GetLastError(); trace("the driver host was not started (error %d)", e); CloseHandle(h[0]); xfree(line); return e; }
    h[1] = pi.hProcess; w = WaitForMultipleObjects(2, h, FALSE, 60000); e = 0;
    if (w == WAIT_OBJECT_0 + 1) { GetExitCodeProcess(h[1], &e); trace("DRIVER %S: the host has ended (%x)", svc, e); e = e ? dos_err(e) : ERROR_GEN_FAILURE; if (e == ERROR_MR_MID_NOT_FOUND) e = ERROR_GEN_FAILURE; } else if (w != WAIT_OBJECT_0) { e = ERROR_SERVICE_REQUEST_TIMEOUT; trace("DRIVER %S: no answer after 60 seconds", svc); TerminateProcess(h[1], 1); }
    CloseHandle(h[0]); CloseHandle(h[1]); CloseHandle(pi.hThread); xfree(line); return e;
}
#define LE_(e) lasterr(e)                                      /* (a function: TlsGetValue in thr_cur clears the error, so it is read first) */
static WCHAR *wide(const char *s, WCHAR *d, u32 n) { if (!s) return 0; MultiByteToWideChar(CP_ACP, 0, s, -1, d, n); return d; }
static void open_svc(CPU *c, int w) { WCHAR b[260], *n = w ? PA(WCHAR, 1) : wide(PA(char, 1), b, 260); SC_HANDLE h = ((OPENS)adv("OpenServiceW"))((SC_HANDLE)A32(0), n, (u32)ARG(c, 2)); LE_(GetLastError()); if (h) note(h, n); RET((u32)h); }
SYS(OpenServiceW) { open_svc(c, 1); }
SYS(OpenServiceA) { open_svc(c, 0); }
static void create_svc(CPU *c, int w)
{
    typedef SC_HANDLE (WINAPI *P)(SC_HANDLE, LPCWSTR, LPCWSTR, DWORD, DWORD, DWORD, DWORD, LPCWSTR, LPCWSTR, LPDWORD, LPCWSTR, LPCWSTR, LPCWSTR); P f = adv("CreateServiceW"); WCHAR b[5][300], file[MAX_PATH]; const WCHAR *s[13]; int i, k = 0; u32 type = (u32)ARG(c, 4), st = (u32)ARG(c, 5); SC_HANDLE h; static const u8 str[7] = { 1, 2, 7, 8, 10, 11, 12 };
    for (i = 0; i < 7; i++) { int a = str[i]; if (w || a == 10) s[a] = PA(WCHAR, a); else if (k < 5) { const char *z = PA(char, a); s[a] = z ? wide(z, b[k++], 300) : 0; } else s[a] = PA(char, a) ? wide(PA(char, a), b[4], 300) : 0; } if (!w && s[10]) s[10] = 0;       /* (a list of services it needs: only in the W form) */
    if ((type & 3) && st < 3) { image(s[1], s[7], file); if (x64file(file)) { trace("service %S: an x64 driver, started on demand only", s[1]); st = SERVICE_DEMAND_START; } }
    h = f((SC_HANDLE)A32(0), s[1], s[2], (u32)ARG(c, 3), type, st, (u32)ARG(c, 6), s[7], s[8], PA(DWORD, 9), s[10], s[11], s[12]); LE_(GetLastError()); trace("CreateService(%S, type %x, %S) = %x (error %d)", s[1], type, s[7] ? s[7] : L"-", h, h ? 0 : GetLastError()); if (h) note(h, s[1]); RET((u32)h);
}
SYS(CreateServiceW) { create_svc(c, 1); }
SYS(CreateServiceA) { create_svc(c, 0); }
SYS(CloseServiceHandle) { SC_HANDLE h = (SC_HANDLE)A32(0); SV *s; BOOL r; for (s = svs; s; s = s->next) if (s->h == h) s->h = 0; r = ((BOOL (WINAPI*)(SC_HANDLE))adv("CloseServiceHandle"))(h); LE_(GetLastError()); RET(r); }
static void start_svc(CPU *c, int w)
{
    WCHAR file[MAX_PATH], *n = name_of((SC_HANDLE)A32(0)); u32 e; BOOL r; if (n && ours(n, file)) { e = start_host(n, file); trace("StartService(%S): x64 driver %S: error %d", n, file, e); if (e) LE_(e); RET(!e); return; }
    r = ((BOOL (WINAPI*)(SC_HANDLE, DWORD, void*))adv(w ? "StartServiceW" : "StartServiceA"))((SC_HANDLE)A32(0), 0, 0); LE_(GetLastError()); if (n) trace("StartService(%S): Windows: %d (error %d)", n, r, r ? 0 : GetLastError()); RET(r);
}
SYS(StartServiceW) { start_svc(c, 1); }
SYS(StartServiceA) { start_svc(c, 0); }
static int state(const WCHAR *n, SERVICE_STATUS *s, u32 *pid)   /* what QueryServiceStatus says of a service with an x64 driver */
{
    WCHAR file[MAX_PATH]; u64 i = 0; u32 r; if (!n || !ours(n, file)) return 0; xset(s, 0, sizeof *s); s->dwServiceType = SERVICE_KERNEL_DRIVER; *pid = 0; r = control(n, DV_QUERY, &i, pid);
    if (r == 1) { s->dwCurrentState = SERVICE_STOPPED; s->dwWin32ExitCode = ERROR_SERVICE_NEVER_STARTED; } else { s->dwCurrentState = SERVICE_RUNNING; s->dwControlsAccepted = i ? SERVICE_ACCEPT_STOP : 0; } return 1;
}
SYS(QueryServiceStatus) { SERVICE_STATUS s; u32 pid; BOOL r = TRUE; if (!state(name_of((SC_HANDLE)A32(0)), &s, &pid)) { r = ((BOOL (WINAPI*)(SC_HANDLE, void*))adv("QueryServiceStatus"))((SC_HANDLE)A32(0), &s); LE_(GetLastError()); } if (r) xcpy(PA(void, 1), &s, sizeof s); RET(r); }
SYS(QueryServiceStatusEx)
{
    SERVICE_STATUS_PROCESS s; u32 pid; BOOL r; BOOL (WINAPI *f)(SC_HANDLE, int, void*, DWORD, DWORD*) = adv("QueryServiceStatusEx"); xset(&s, 0, sizeof s);
    if (PA(DWORD, 4)) *PA(DWORD, 4) = sizeof s; if ((u32)ARG(c, 3) < sizeof s) { LE_(ERROR_INSUFFICIENT_BUFFER); RET(0); return; }
    if (state(name_of((SC_HANDLE)A32(0)), (SERVICE_STATUS*)&s, &pid)) r = TRUE; else { DWORD n; r = f ? f((SC_HANDLE)A32(0), (int)ARG(c, 1), &s, sizeof s, &n) : ((BOOL (WINAPI*)(SC_HANDLE, void*))adv("QueryServiceStatus"))((SC_HANDLE)A32(0), &s); LE_(GetLastError()); }
    if (r) xcpy(PA(void, 2), &s, sizeof s); RET(r);
}
SYS(ControlService)
{
    WCHAR file[MAX_PATH], *n = name_of((SC_HANDLE)A32(0)); u32 code = (u32)ARG(c, 1), pid, st, i; u64 info; SERVICE_STATUS s; BOOL r;
    if (!n || !ours(n, file)) { r = ((BOOL (WINAPI*)(SC_HANDLE, DWORD, void*))adv("ControlService"))((SC_HANDLE)A32(0), code, &s); LE_(GetLastError()); if (r) xcpy(PA(void, 2), &s, sizeof s); RET(r); return; }
    if (code == SERVICE_CONTROL_STOP) {
        st = control(n, DV_STOP, &info, &pid); trace("ControlService(%S, stop): %x", n, st); if (st == 1) { LE_(ERROR_SERVICE_NOT_ACTIVE); RET(0); return; } if (st) { LE_(ERROR_INVALID_SERVICE_CONTROL); RET(0); return; }
        for (i = 0; i < 100 && !(pid & 0x80000000u) && control(n, DV_QUERY, &info, &st) != 1; i++) Sleep(50);
        xset(&s, 0, sizeof s); s.dwServiceType = SERVICE_KERNEL_DRIVER; s.dwCurrentState = pid & 0x80000000u ? SERVICE_STOP_PENDING : SERVICE_STOPPED; if (PA(void, 2)) xcpy(PA(void, 2), &s, sizeof s); RET(1); return;
    }
    if (code == SERVICE_CONTROL_INTERROGATE) { state(n, &s, &pid); if (s.dwCurrentState == SERVICE_STOPPED) { LE_(ERROR_SERVICE_NOT_ACTIVE); RET(0); return; } xcpy(PA(void, 2), &s, sizeof s); RET(1); return; } LE_(ERROR_INVALID_SERVICE_CONTROL); RET(0);
}
/* NtLoadDriver("\Registry\Machine\System\CurrentControlSet\Services\NAME") */
static const WCHAR *last(u64 u, WCHAR *b) { u8 *p = (u8*)h32(u); u32 n = *(u16*)p / 2, i; WCHAR *s = (WCHAR*)h32(*(u64*)(p + 8)); for (i = n; i && s[i - 1] != '\\'; i--) ; n -= i; if (n > 127) n = 127; xcpy(b, s + i, 2 * n); b[n] = 0; return b; }
SYS(NtLoadDriver) { WCHAR n[128], file[MAX_PATH]; u32 e; last(ARG(c, 0), n); if (!ours(n, file)) { typedef LONG (WINAPI *P)(void*); struct { u16 a, b; WCHAR *p; } u; u8 *x = PA(u8, 0); u.a = *(u16*)x; u.b = *(u16*)(x + 2); u.p = (WCHAR*)h32(*(u64*)(x + 8)); RETS(((P)GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "NtLoadDriver"))(&u)); return; } e = start_host(n, file); trace("NtLoadDriver(%S): x64 driver %S: error %d", n, file, e); RETS(!e ? 0 : e == ERROR_SERVICE_ALREADY_RUNNING ? 0xC000010E : e == ERROR_ACCESS_DENIED ? 0xC0000022 : 0xC0000001); }
SYS(NtUnloadDriver) { WCHAR n[128], file[MAX_PATH]; u64 i; u32 pid, st; last(ARG(c, 0), n); if (!ours(n, file)) { typedef LONG (WINAPI *P)(void*); struct { u16 a, b; WCHAR *p; } u; u8 *x = PA(u8, 0); u.a = *(u16*)x; u.b = *(u16*)(x + 2); u.p = (WCHAR*)h32(*(u64*)(x + 8)); RETS(((P)GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "NtUnloadDriver"))(&u)); return; } st = control(n, DV_STOP, &i, &pid); RETS(st == 1 ? 0xC0000034 : st); }
