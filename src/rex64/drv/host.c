/*
 * RetroExtender - REX64DRV.EXE: the driver host: loads the driver, answers
 * the programs that have opened its devices, does its privileged instructions.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 *
 *   REX64 SYSTEM64\REX64DRV.EXE SERVICE DRIVER.SYS READY-EVENT
 *
 * It ends when the driver is stopped (exit code: the status of DriverEntry when that failed).
 */
#include "host.h"

u32 ncpus = 1, img_size; u8 *img; WCHAR svc[128]; DRIVER_OBJECT *drv; volatile LONG stopping; MMW *mmws;
static DRIVER_EXTENSION dext; static HANDLE proc_heap; static WCHAR path[300]; static u32 tls; static HT *hts; static u8 hcs[40]; static HANDLE over; static u32 cf8[64];

void *memset(void *d, int v, size_t n) { void *a = d; __asm__ __volatile__("rep; stosb" : "+D"(a), "+c"(n) : "a"(v) : "memory"); return d; }
void *memcpy(void *d, const void *s, size_t n) { void *a = d; __asm__ __volatile__("rep; movsb" : "+D"(a), "+S"(s), "+c"(n) : : "memory"); return d; }
void *zalloc(u64 n) { return HeapAlloc(proc_heap, 8, n ? n : 1); }
void zfree(void *p) { if (p) HeapFree(proc_heap, 0, p); }
u32 wl(const WCHAR *s) { u32 n = 0; while (s[n]) n++; return n; }
static u32 up(u32 c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }
int wieq(const WCHAR *a, const WCHAR *b, u32 n) { while (n && up(*a) == up(*b)) { if (!*a) return 1; a++; b++; n--; } return !n; }
u64 g64(u32 o) { u64 v; __asm__ __volatile__("movq %%gs:(%1),%0" : "=r"(v) : "r"((u64)o)); return v; }
void sg32(u32 o, u32 v) { __asm__ __volatile__("movl %1,%%gs:(%0)" : : "r"((u64)o), "r"(v)); }
void sg64(u32 o, u64 v) { __asm__ __volatile__("movq %1,%%gs:(%0)" : : "r"((u64)o), "r"(v)); }
void say(const char *f, ...) { char b[400]; va_list v; va_start(v, f); kfmt(b, sizeof b, 0, f, 0, v); va_end(v); RexTrace(b, 0); }

HT *ht(void)
{
    HT *t = TlsGetValue(tls); if (t) return t;
    t = zalloc(sizeof *t); t->tid = GetCurrentThreadId(); t->pid = GetCurrentProcessId(); t->ctid = t->tid; t->aff = (1ull << ncpus) - 1; TlsSetValue(tls, t);
    /* what 64-bit code of a driver reads by GS: itself, the thread, the number of the processor (these places are not used in a TEB) */
    sg64(0x188, (u64)t->kthread); sg32(0x184, 0); EnterCriticalSection(hcs); t->next = hts; hts = t; LeaveCriticalSection(hcs); return t;
}
void setcpu(u32 n) { HT *t = ht(); SetThreadAffinityMask(GetCurrentThread(), n < ncpus ? 1ull << n : t->aff); sg32(0x184, n < ncpus ? n : 0); }
u32 pv(R64PRIV *q) { return (u32)RexPriv(q); }

/* the end: a driver that faults takes this process with it, nothing else */
void rundown(u32 st, const char *why) { say("DRIVER %S: %s (%x): the driver host ends", svc, why, st); ExitProcess(st ? st : 0xC0000001u); }

/* ---- names ---- */
extern const KSYM k_first[] __asm__("k_first"), k_last[] __asm__("k_last");
__asm__(".section .ktab$a,\"dr\"\n.globl k_first\n.p2align 3\nk_first:\n.section .ktab$z,\"dr\"\n.globl k_last\n.p2align 3\nk_last:\n.text\n");
static int seq(const char *a, const char *b) { while (*a && *a == *b) a++, b++; return *a == *b; }
void *ksym(const char *n) { const KSYM *k; for (k = k_first; k < k_last; k++) if (k->n && seq(k->n, n)) return k->f; return 0; }
static void missing(const char *n) __asm__("k_missing");
static void missing(const char *n) { say("DRIVER %S calls %s, which the driver host does not have", svc, n); ExitProcess(0xC0000139u); }

/* ---- the driver's image ---- */
static u32 W(u32 o) { return *(u32*)(img + o); }
static NTSTATUS load(void)
{
    HANDLE f = CreateFileW(path, 0x80000000u, 1, 0, 3, 0, 0); u8 *b, *h; u32 n, k, pe, i, ns, want; u8 *s; long long by;
    if (f == INVALID) { say("DRIVER %S: %S cannot be opened (error %d)", svc, path, GetLastError()); return STATUS_OBJECT_NAME_NOT_FOUND; }
    n = GetFileSize(f, 0); b = zalloc(n + 16); if (!b || !ReadFile(f, b, n, &k, 0) || k != n) { CloseHandle(f); return STATUS_IN_PAGE_ERROR; } CloseHandle(f);
    if (n < 0x200 || *(u16*)b != 0x5A4D || (pe = *(u32*)(b + 60)) > n - 0x188 || *(u32*)(b + pe) != 0x4550 || *(u16*)(b + pe + 4) != 0x8664) return STATUS_INVALID_IMAGE_FORMAT;
    h = b + pe; img_size = *(u32*)(h + 24 + 56); ns = *(u16*)(h + 6); if (*(u16*)(h + 22) & 1 && *(u64*)(h + 24 + 24) >> 31) return STATUS_INVALID_IMAGE_FORMAT;       /* (fixed above 2 GB) */
    img = VirtualAlloc(0, img_size, 0x3000, 0x40); if (!img) return STATUS_NO_MEMORY; memcpy(img, b, *(u32*)(h + 24 + 60)); s = h + 24 + *(u16*)(h + 20);
    for (i = 0; i < ns; i++, s += 40) { u32 va = *(u32*)(s + 12), rs = *(u32*)(s + 16), ro = *(u32*)(s + 20), vs = *(u32*)(s + 8); if (vs && rs > vs) rs = (vs + 511) & ~511u; if (va >= img_size || rs > img_size - va || ro > n || rs > n - ro) return STATUS_INVALID_IMAGE_FORMAT; memcpy(img + va, b + ro, rs); }
    by = (long long)((u64)img - *(u64*)(h + 24 + 24)); h = img + pe;
    if (by && W(pe + 24 + 112 + 5 * 8)) { u32 r = W(pe + 24 + 112 + 40), e = r + W(pe + 24 + 112 + 44); while (r + 8 <= e && W(r + 4) >= 8) { u32 pg = W(r), z = W(r + 4), j; for (j = 8; j < z; j += 2) { u16 v = *(u16*)(img + r + j); if (v >> 12 == 10) *(u64*)(img + pg + (v & 4095)) += by; else if (v >> 12 == 3) *(u32*)(img + pg + (v & 4095)) += (u32)by; } r += z; } }
    if (W(pe + 24 + 112 + 8)) for (i = W(pe + 24 + 112 + 8), want = 0; W(i + 12); i += 20) {
        const char *dn = (char*)img + W(i + 12); u64 *in = (u64*)(img + (W(i) ? W(i) : W(i + 16))), *at = (u64*)(img + W(i + 16));
        for (; *in; in++, at++) {
            const char *fn = (*in >> 63) ? "a number" : (char*)img + (u32)*in + 2; void *p = (*in >> 63) ? 0 : ksym(fn);
            if (!p) { u8 *q = VirtualAlloc(0, 32, 0x3000, 0x40); say("DRIVER %S wants %s!%s: not there", svc, dn, fn); want++; q[0] = 0x48; q[1] = 0xB9; *(u64*)(q + 2) = (u64)fn; q[10] = 0x48; q[11] = 0xB8; *(u64*)(q + 12) = (u64)missing; q[20] = 0x48; q[21] = 0x83; q[22] = 0xEC; q[23] = 0x28; q[24] = 0xFF; q[25] = 0xD0; p = q; }
            *at = (u64)p;
        }
    }
    if (W(pe + 24 + 112 + 24)) RtlAddFunctionTable(img + W(pe + 24 + 112 + 24), W(pe + 24 + 112 + 28) / 12, (u64)img);
    if (W(pe + 24 + 112 + 80)) { u32 lc = W(pe + 24 + 112 + 80); if (W(lc) > 0x60) { u64 *ck = *(u64**)(img + lc + 0x58); if (ck && (u8*)ck > img && (u8*)ck < img + img_size && (*ck == 0x2B992DDFA232ull || !*ck)) { LARGE_INTEGER t; GetSystemTimeAsFileTime(&t); *ck = ((u64)t.QuadPart * 0x9E3779B97F4A7C15ull >> 16) | 1; ck[1] = ~ck[0]; } } }
    zfree(b); return STATUS_SUCCESS;
}

/* ---- the memory of the program that asks ----
 * In Windows a driver is called in the context of the program: addresses that stand inside a request, and those of METHOD_NEITHER
 * and of its own MDLs, are the program's.  Here such an address faults (this process keeps the low addresses empty, start()), and
 * the access is done in the program's memory. */
int caller(u64 a, void *b, u64 n, int w)                        /* 1: done */
{
    HT *t = ht(); u64 k = 0; if (a < 0x10000 || (a + n) >> 32 || !t->pid || t->pid == GetCurrentProcessId()) return 0;
    if (t->cp != t->pid) { if (t->hclient) CloseHandle(t->hclient); t->hclient = OpenProcess(0x38, 0, t->pid); t->cp = t->pid; if (!t->hclient) say("DRIVER %S: the program %x cannot be opened (error %d)", svc, t->pid, GetLastError()); }
    if (!t->hclient) return 0; return (w ? WriteProcessMemory(t->hclient, (void*)a, b, n, &k) : ReadProcessMemory(t->hclient, (void*)a, b, n, &k)) && k == n;
}
/* Pages of the program at the same address here, for the time the driver works on its request: the first access to a page fetches it,
 * what the driver has changed goes back when the driver returns or waits.  All pages belong to one program (cpid): while threads of
 * two programs are in the driver each access goes the slow way, caller(). */
#define NCP 1024
static u8 ccs[40]; static u32 cpid; static int ncp; static struct { u8 *va, *was; int fixed; } cpg[NCP];
static int others(HT *t) { HT *o; int r = 0; EnterCriticalSection(hcs); for (o = hts; o; o = o->next) if (o != t && o->inreq && !o->done) r |= o->pid == t->pid ? 1 : 2; LeaveCriticalSection(hcs); return r; }
static void pages_sync(int fresh)
{
    static u8 now[4096]; int i, k, e; for (i = 0; i < ncp; i++) { u8 *p = cpg[i].va, *w = cpg[i].was;
        if (!cpg[i].fixed) { memcpy(now, p, 4096); for (k = 0; k < 4096; k = e) { if (!((u64)(w + k) & 7) && *(u64*)(now + k) == *(u64*)(w + k)) { e = k + 8; continue; } if (now[k] == w[k]) { e = k + 1; continue; } for (e = k + 1; e < 4096 && now[e] != w[e]; e++) ; caller((u64)p + k, now + k, e - k, 1); memcpy(w + k, now + k, e - k); } }
        if (fresh && caller((u64)p, now, 4096, 0)) { u32 o; if (cpg[i].fixed) VirtualProtect(p, 4096, 4, &o); for (k = 0; k < 4096; k++) if (now[k] != w[k]) { if (p[k] == w[k]) p[k] = now[k]; w[k] = now[k]; } if (cpg[i].fixed) VirtualProtect(p, 4096, 2, &o); } }
}
static int page_in(u64 a)                                       /* 1: the page is here now */
{
    HT *t = ht(); u8 *p = (u8*)(a & ~4095ull), *w; int r = 0, i; u32 o, mi[12]; if (!t->inreq || others(t) & 2) return 0;
    EnterCriticalSection(ccs); for (i = 0; i < ncp; i++) if (cpg[i].va == p) { r = !cpg[i].fixed; goto end; } if ((ncp && cpid != t->pid) || ncp >= NCP) goto end;
    w = zalloc(4096); if (!w || !caller((u64)p, w, 4096, 0)) { zfree(w); goto end; }
    if (!VirtualAlloc(p, 4096, 0x1000, 4)) { if (!VirtualAlloc((void*)(a & ~0xFFFFull), 0x10000, 0x2000, 1) || !VirtualAlloc(p, 4096, 0x1000, 4)) { zfree(w); goto end; } }
    memcpy(p, w, 4096); memset(mi, 0, sizeof mi); cpg[ncp].fixed = VirtualQueryEx(t->hclient, p, mi, 48) && !(mi[9] & 0xCC); if (cpg[ncp].fixed) VirtualProtect(p, 4096, 2, &o);
    cpg[ncp].va = p; cpg[ncp++].was = w; cpid = t->pid; r = 1;
end: LeaveCriticalSection(ccs); return r;
}
void call_in(u32 pid) { HT *t = ht(); t->pid = pid; for (;;) { EnterCriticalSection(ccs); if (!ncp || cpid == pid) break; LeaveCriticalSection(ccs); Sleep(1); } if (ncp) pages_sync(1); t->inreq = 1; LeaveCriticalSection(ccs); }
void call_out(void) { HT *t = ht(); if (!t->inreq) return; EnterCriticalSection(ccs); t->inreq = 0; if (ncp && cpid == t->pid) { pages_sync(0); if (!(others(t) & 1)) while (ncp) { ncp--; VirtualFree(cpg[ncp].va, 4096, 0x4000); zfree(cpg[ncp].was); } } LeaveCriticalSection(ccs); }
int call_pause(void) { if (!ht()->inreq) return 0; call_out(); return 1; }       /* before a wait; 1: call_in(pid) after it */
int readable(const void *p, u64 n) { u64 a = (u64)p, e = a + n; u8 b; if (!n || !IsBadReadPtr(p, n)) return 1; for (; a < e; a = (a & ~4095ull) + 4096) if (IsBadReadPtr((void*)a, 1) && !caller(a, &b, 1, 0)) return 0; return 1; }

/* ---- instructions the processor does not do for a program ---- */
MMW *mm_find(u64 va) { MMW *m; for (m = mmws; m; m = m->next) if (va - m->va < m->size) return m; return 0; }
static u64 *REG(CONTEXT *c, int n) { return (u64*)((u8*)c + 0x78) + n; }
static int privop(CONTEXT *c, u8 *p, u32 *used, u32 *st)        /* 1: done */
{
    R64PRIV q; u32 o16 = 0, rep = 0, rex = 0, n = 0, op, sz; u64 *ax = REG(c, 0), *cx = REG(c, 1), *dx = REG(c, 2); memset(&q, 0, sizeof q);
    for (;; n++) { if (p[n] == 0x66) o16 = 1; else if (p[n] == 0xF2 || p[n] == 0xF3) rep = 1; else if ((p[n] & 0xF0) == 0x40) { rex = p[n++]; break; } else if (p[n] != 0x2E && p[n] != 0x3E && p[n] != 0x67) break; if (n > 10) return 0; }
    op = p[n++]; sz = o16 ? 2 : 4;
    if (op == 0x0F) {
        op = p[n++];
        if (op == 0x32 || op == 0x30 || op == 0x33) {
            q.op = op == 0x32 ? PV_RDMSR : op == 0x30 ? PV_WRMSR : PV_RDPMC; q.a = (u32)*cx; q.v = (u32)*ax | *dx << 32;
            if ((*st = pv(&q)) != 0 || (*st = q.st) != 0) { say("DRIVER %S: %s %x refused (%x)", svc, op == 0x30 ? "wrmsr" : op == 0x32 ? "rdmsr" : "rdpmc", q.a, *st); return 0; }
            if (op != 0x30) { *ax = (u32)q.v; *dx = (u32)(q.v >> 32); } *used = n; return 1;
        }
        if (op == 0x20 || op == 0x22) {
            u32 m = p[n++], cr = (m >> 3 & 7) | (rex & 4) << 1; u64 *r = REG(c, (m & 7) | (rex & 1) << 3); HT *t = ht(); *used = n;
            if (cr == 8) { if (op == 0x20) *r = t->irql; else t->irql = (u32)*r & 15; return 1; }
            if (op == 0x22) { if (cr == 0 || cr == 4) { q.op = PV_CR; q.a = cr; if (!pv(&q) && (u32)q.v == (u32)*r) return 1; } say("DRIVER %S: writing CR%d is refused", svc, cr); return 0; }
            if (cr == 2) { *r = 0; return 1; }
            if (cr == 3) { say("DRIVER %S: CR3 is not told", svc); return 0; }
            q.op = PV_CR; q.a = cr; if ((*st = pv(&q)) != 0) return 0; *r = cr == 0 ? q.v | 0x80000001u : q.v | 0x20; return 1;
        }
        if (op == 0x21) { u32 m = p[n++], d = m >> 3 & 7; *REG(c, (m & 7) | (rex & 1) << 3) = d == 6 ? 0xFFFF0FF0u : d == 7 ? 0x400 : 0; *used = n; return 1; }       /* no hardware breakpoints */
        if (op == 0x09) { q.op = PV_WBINV; *st = pv(&q); *used = n; return !*st; }
        if (op == 0x01 && (p[n] & 0xC0) != 0xC0 && (p[n] >> 3 & 7) == 7) { u32 m = p[n++]; if ((m & 7) == 4 && (m >> 6) != 3) n++; if ((m >> 6) == 1) n++; else if ((m >> 6) == 2 || (m & 0xC7) == 5) n += 4; *used = n; return 1; }       /* invlpg: no table of pages here to be old */
        say("DRIVER %S: instruction 0F %x is not done for drivers", svc, op); return 0;
    }
    if (op == 0xFA || op == 0xFB) { ht()->noirq = op == 0xFA; *used = n; return 1; }       /* cli, sti: this thread cannot stop the interrupts of Windows */
    if (op == 0xF4) { Sleep(1); *used = n; return 1; }
    if ((op >= 0xE4 && op <= 0xE7) || (op >= 0xEC && op <= 0xEF)) {
        u32 port = op < 0xEC ? p[n++] : (u16)*dx, w = op & 2; if (!(op & 1)) sz = 1; *used = n;
        q.a = port; q.size = sz; q.v = sz == 1 ? (u8)*ax : sz == 2 ? (u16)*ax : (u32)*ax;
        /* CF8h is kept here and goes out together with the access to CFCh, so Windows' own use of the two does not get between */
        if (port == 0xCF8 && sz == 4) { u32 cpu = 0; if (w) cf8[cpu] = (u32)*ax; else *ax = cf8[cpu]; return 1; }
        if (port >= 0xCFC && port + sz <= 0xD00 && cf8[0] & 0x80000000u) { q.op = w ? PV_PCIW : PV_PCIR; q.a = (cf8[0] & ~3u) | (port - 0xCFC); } else q.op = w ? PV_OUT : PV_IN;
        *st = pv(&q); if (!*st) *st = q.st; if (*st) { say("DRIVER %S: port %x, %s %x: refused (%x)", svc, port, w ? "write" : "read", w ? (u32)*ax : 0, *st); return 0; }
        if (!w) { if (sz == 1) *(u8*)ax = (u8)q.v; else if (sz == 2) *(u16*)ax = (u16)q.v; else *ax = (u32)q.v; } return 1;
    }
    if (op >= 0x6C && op <= 0x6F) {
        u64 *di = REG(c, op < 0x6E ? 7 : 6), k = rep ? *cx : 1; int w = op >= 0x6E, d; if (!(op & 1)) sz = 1; d = c->EFlags & 0x400 ? -(int)sz : (int)sz;
        for (; k; k--) { q.op = w ? PV_OUT : PV_IN; q.a = (u16)*dx; q.size = sz; if (w) { q.v = 0; memcpy(&q.v, (void*)*di, sz); } *st = pv(&q); if (!*st) *st = q.st; if (*st) return 0; if (!w) memcpy((void*)*di, &q.v, sz); *di += d; if (rep) --*cx; }
        *used = n; return 1;
    }
    return 0;
}
/* where a memory operand is, its length in the code */
static u64 ea(CONTEXT *c, u8 *p, u32 rex, u32 *n, u32 imm)
{
    u32 m = p[*n], md = m >> 6, rm = m & 7; u64 a = 0; ++*n;
    if (rm == 4) { u32 s = p[(*n)++], b = (s & 7) | (rex & 1) << 3, x = (s >> 3 & 7) | (rex & 2) << 2; if (x != 4) a = *REG(c, x) << (s >> 6); if ((s & 7) == 5 && !md) { a += (u64)(long long)*(int*)(p + *n); *n += 4; } else a += *REG(c, b); }
    else if (rm == 5 && !md) { a = (u64)(long long)*(int*)(p + *n); *n += 4; a += (u64)p + *n + imm; return a; }
    else a = *REG(c, rm | (rex & 1) << 3);
    if (md == 1) a += (u64)(long long)(signed char)p[(*n)++]; else if (md == 2) { a += (u64)(long long)*(int*)(p + *n); *n += 4; } return a;
}
static LARGE_INTEGER t0; static u32 tick0;
static int shared(u32 o, u32 n, u64 *v)                         /* the page at FFFFF780'00000000 that Windows keeps for all: made at the moment it is read */
{
    static u8 pg[0x400]; LARGE_INTEGER t; u64 k = GetTickCount(), it; GetSystemTimeAsFileTime(&t); if (o + n > sizeof pg) return 0;
    it = k * 10000; *(u32*)pg = 0; *(u32*)(pg + 4) = 0x0FA00000; memcpy(pg + 8, &it, 8); *(u32*)(pg + 0x10) = (u32)(it >> 32); memcpy(pg + 0x14, &t, 8); *(u32*)(pg + 0x1C) = t.HighPart;
    *(u64*)(pg + 0x320) = k * 10000 / 156250; *(u32*)(pg + 0x26C) = 10; *(u32*)(pg + 0x270) = 0; *(u32*)(pg + 0x264) = 1; pg[0x268] = 1; *(u32*)(pg + 0x260) = 19045; GetWindowsDirectoryW((WCHAR*)(pg + 0x30), 260);
    *v = 0; memcpy(v, pg + o, n); return 1;
}
static int mem1(u64 a, u32 n, u64 *v, int w, u32 *st)           /* 1: done */
{
    MMW *m; R64PRIV q; if (a - 0xFFFFF78000000000ull < 0x1000) { if (w) return 0; return shared((u32)(a & 4095), n, v); }
    if (!(m = mm_find(a)) && IsBadReadPtr((void*)a, n)) { if (!w) *v = 0; return caller(a, v, n, w); }
    if (!m) { if (w) memcpy((void*)a, v, n); else { *v = 0; memcpy(v, (void*)a, n); } return 1; }       /* (the other operand of a string instruction) */
    if (m->copy) { if (w) { *st = 0xC0000022u; say("DRIVER %S: writing to memory at %I is refused", svc, m->phys + (a - m->va)); return 0; } *v = 0; memcpy(v, (void*)a, n); return 1; }
    memset(&q, 0, sizeof q); q.size = n; q.op = w ? PV_MEMW : PV_MEMR; if (w) { u64 x = m->phys + (a - m->va); q.v = *v; q.buf = (u32)x; q.pad = (u32)(x >> 32); } else q.v = m->phys + (a - m->va);
    if ((*st = pv(&q)) != 0 || (*st = q.st) != 0) { say("DRIVER %S: device memory %I, %s: refused (%x)", svc, m->phys + (a - m->va), w ? "write" : "read", *st); return 0; }
    if (!w) *v = q.v; return 1;
}
static u64 sx(u64 v, u32 n) { return n == 1 ? (u64)(long long)(signed char)v : n == 2 ? (u64)(long long)(short)v : n == 4 ? (u64)(long long)(int)v : v; }
static void putreg(CONTEXT *c, u32 r, u32 n, u64 v, u32 rex) { if (n == 1) { if (!rex && r >= 4) ((u8*)REG(c, r - 4))[1] = (u8)v; else *(u8*)REG(c, r) = (u8)v; } else if (n == 2) *(u16*)REG(c, r) = (u16)v; else *REG(c, r) = n == 4 ? (u32)v : v; }
static u64 getreg(CONTEXT *c, u32 r, u32 n, u32 rex) { u64 v = n == 1 && !rex && r >= 4 ? ((u8*)REG(c, r - 4))[1] : *REG(c, r); return n == 1 ? (u8)v : n == 2 ? (u16)v : n == 4 ? (u32)v : v; }
static u64 alu(CONTEXT *c, u32 op, u64 a, u64 b, u32 n)         /* add or adc sbb and sub xor cmp (8: test); the processor makes the flags */
{
    u64 f = c->EFlags & 0x8D5, r = a; u32 s = 64 - 8 * n; a <<= s; b <<= s;
#define ALU(k, ins) case k: __asm__ __volatile__(ins " %2,%0\n pushfq\n popq %1" : "+r"(a), "=r"(f) : "r"(b) : "cc"); break;
    if ((op == 2 || op == 3) && (c->EFlags & 1)) b += 1ull << s;
    switch (op) { ALU(0, "addq") ALU(1, "orq") ALU(2, "addq") ALU(3, "subq") ALU(4, "andq") ALU(5, "subq") ALU(6, "xorq") ALU(7, "cmpq") ALU(8, "testq") }
    c->EFlags = (c->EFlags & ~0x8D5u) | ((u32)f & 0x8D5); r = a >> s; return r;
}
static int memop(CONTEXT *c, u8 *p, u32 *used, u32 *st)         /* an instruction that has touched device memory */
{
    u32 o16 = 0, rep = 0, rex = 0, n = 0, op, sz, r, two = 0; u64 a, v = 0;
    for (;; n++) { if (p[n] == 0x66) o16 = 1; else if (p[n] == 0xF2 || p[n] == 0xF3) rep = p[n]; else if ((p[n] & 0xF0) == 0x40) { rex = p[n++]; break; } else if (p[n] != 0x2E && p[n] != 0x3E && p[n] != 0xF0) break; if (n > 10) return 0; }
    op = p[n++]; if (op == 0x0F) { two = 1; op = p[n++]; } sz = rex & 8 ? 8 : o16 ? 2 : 4; r = (p[n] >> 3 & 7) | (rex & 4) << 1;
    if (two) {
        if (op == 0xB6 || op == 0xB7 || op == 0xBE || op == 0xBF) { u32 k = op & 1 ? 2 : 1; a = ea(c, p, rex, &n, 0); if (!mem1(a, k, &v, 0, st)) return 0; putreg(c, r, sz, op & 8 ? sx(v, k) : v, 1); *used = n; return 1; }
        if (op == 0x18 || op == 0x1F || op == 0x0D) { ea(c, p, rex, &n, 0); *used = n; return 1; }
        if (op == 0xC3) { a = ea(c, p, rex, &n, 0); v = getreg(c, r, sz, 1); if (!mem1(a, sz, &v, 1, st)) return 0; *used = n; return 1; }
        if (op == 0x10 || op == 0x11 || op == 0x28 || op == 0x29 || op == 0x6F || op == 0x7F || op == 0xE7 || op == 0x2B) {      /* 16 bytes between an XMM register and memory */
            u32 w = op == 0x11 || op == 0x29 || op == 0x7F || op == 0xE7 || op == 0x2B, k = (op & 0xFE) == 0x10 && rep ? rep == 0xF3 ? 4 : 8 : 16, i; u64 *x = (u64*)((u8*)c + 0x1A0 + 16 * r); a = ea(c, p, rex, &n, 0);
            if (k < 16) { if (w) v = k == 4 ? (u32)x[0] : x[0]; if (!mem1(a, k, &v, w, st)) return 0; if (!w) { x[0] = v; x[1] = 0; } }
            else for (i = 0; i < 2; i++) { v = x[i]; if (!mem1(a + 8 * i, 8, &v, w, st)) return 0; if (!w) x[i] = v; }
            *used = n; return 1; }
        return 0;
    }
    switch (op) {
    case 0x8A: sz = 1; /* fall through */ case 0x8B: a = ea(c, p, rex, &n, 0); if (!mem1(a, sz, &v, 0, st)) return 0; putreg(c, r, sz, v, rex); break;
    case 0x88: sz = 1; /* fall through */ case 0x89: a = ea(c, p, rex, &n, 0); v = getreg(c, r, sz, rex); if (!mem1(a, sz, &v, 1, st)) return 0; break;
    case 0x86: sz = 1; /* fall through */ case 0x87: { u64 o = getreg(c, r, sz, rex); a = ea(c, p, rex, &n, 0); if (!mem1(a, sz, &v, 0, st) || !mem1(a, sz, &o, 1, st)) return 0; putreg(c, r, sz, v, rex); break; }
    case 0x63: a = ea(c, p, rex, &n, 0); if (!mem1(a, 4, &v, 0, st)) return 0; putreg(c, r, sz, sx(v, 4), 1); break;
    case 0xC6: a = ea(c, p, rex, &n, 1); v = p[n++]; if (!mem1(a, 1, &v, 1, st)) return 0; break;
    case 0xC7: a = ea(c, p, rex, &n, sz == 2 ? 2 : 4); v = sz == 2 ? *(u16*)(p + n) : sx(*(u32*)(p + n), 4); n += sz == 2 ? 2 : 4; if (!mem1(a, sz, &v, 1, st)) return 0; break;
    case 0x80: case 0x81: case 0x83: { u32 k = op == 0x81 ? sz == 2 ? 2 : 4 : 1; u64 b, w; if (op == 0x80) sz = 1; a = ea(c, p, rex, &n, k); b = k == 1 ? sx(p[n], 1) : k == 2 ? sx(*(u16*)(p + n), 2) : sx(*(u32*)(p + n), 4); n += k; if (!mem1(a, sz, &v, 0, st)) return 0; w = alu(c, r & 7, v, b, sz); if ((r & 7) != 7 && !mem1(a, sz, &w, 1, st)) return 0; break; }
    case 0x84: sz = 1; /* fall through */ case 0x85: a = ea(c, p, rex, &n, 0); if (!mem1(a, sz, &v, 0, st)) return 0; alu(c, 8, v, getreg(c, r, sz, rex), sz); break;
    case 0xF6: case 0xF7: { u32 k = op == 0xF6 ? 1 : sz == 2 ? 2 : 4; u64 b; if ((r & 7) > 1) return 0; if (op == 0xF6) sz = 1; a = ea(c, p, rex, &n, k); b = k == 1 ? p[n] : k == 2 ? *(u16*)(p + n) : sx(*(u32*)(p + n), 4); n += k; if (!mem1(a, sz, &v, 0, st)) return 0; alu(c, 8, v, b, sz); break; }
    case 0xA4: case 0xA5: case 0xAA: case 0xAB: case 0xAC: case 0xAD: {
        u64 *si = REG(c, 6), *di = REG(c, 7), *cx = REG(c, 1), k = rep ? *cx : 1; long long d; if (!(op & 1)) sz = 1; d = c->EFlags & 0x400 ? -(long long)sz : (long long)sz;
        while (rep && op < 0xA6 && d > 0 && k * sz >= 64) {      /* a block to or from the program */
            u8 b[4096]; u64 z = 4096 - (*si & 4095), y = 4096 - (*di & 4095); int sl, dl; if (z > y) z = y; if (z > k * sz) z = k * sz; z -= z % sz; if (!z) break;
            sl = !IsBadReadPtr((void*)*si, z); dl = !IsBadReadPtr((void*)*di, z); { MMW *m = mm_find(*si); if (mm_find(*di) || (m && !m->copy)) break; if (m) sl = 1; } if (sl && dl) break;
            if (sl) memcpy(b, (void*)*si, z); else if (!caller(*si, b, z, 0)) break; if (dl) memcpy((void*)*di, b, z); else if (!caller(*di, b, z, 1)) break;
            *si += z; *di += z; k -= z / sz; *cx = k;
        }
        for (; k; k--) {
            if (op < 0xA8 || op >= 0xAC) { if (!mem1(*si, sz, &v, 0, st)) return 0; *si += d; } else v = getreg(c, 0, sz, 1);
            if (op < 0xAC) { if (!mem1(*di, sz, &v, 1, st)) return 0; *di += d; } else putreg(c, 0, sz, v, 1);
            if (rep) --*cx;
        } break; }
    default:
        if (op < 0x40 && (op & 7) < 4) { u32 k = op >> 3, dir = op & 2; u64 b, w; if (!(op & 1)) sz = 1; a = ea(c, p, rex, &n, 0); if (!mem1(a, sz, &v, 0, st)) return 0; b = getreg(c, r, sz, rex); w = dir ? alu(c, k, b, v, sz) : alu(c, k, v, b, sz); if (k != 7) { if (dir) putreg(c, r, sz, w, rex); else if (!mem1(a, sz, &w, 1, st)) return 0; } break; }
        return 0;
    }
    *used = n; return 1;
}
LONG NTAPI trap(EXCEPTION_POINTERS *e)
{
    EXCEPTION_RECORD *r = e->ExceptionRecord; CONTEXT *c = e->ContextRecord; u32 used = 0, st = 0; u8 *p = (u8*)c->Rip, b1; u64 a = r->ExceptionInformation[1];
    if ((u64)p < 0x10000 || (u64)p >> 32) return 0;
    if (r->ExceptionCode == STATUS_PRIVILEGED_INSTRUCTION || (r->ExceptionCode == STATUS_ACCESS_VIOLATION && a == ~0ull)) {
        if (privop(c, p, &used, &st)) { c->Rip += used; return -1; }
        r->ExceptionCode = STATUS_PRIVILEGED_INSTRUCTION; r->NumberParameters = 0; return 0;
    }
    if (r->ExceptionCode == STATUS_ACCESS_VIOLATION && r->ExceptionInformation[0] < 2 && a >= 0x10000 && !(a >> 32) && !mm_find(a) && page_in(a)) return -1;
    if (r->ExceptionCode == STATUS_ACCESS_VIOLATION && r->ExceptionInformation[0] < 2 && (a - 0xFFFFF78000000000ull < 0x1000 || mm_find(a) || caller(a, &b1, 1, 0))) {
        if (memop(c, p, &used, &st)) { c->Rip += used; return -1; }
        if (!st) say("DRIVER %S: the instruction %x %x %x %x %x at %I touches device memory or the program's and is not known here", svc, p[0], p[1], p[2], p[3], p[4], (u64)(p - img));
    }
    return 0;
}

static LONG NTAPI last(EXCEPTION_POINTERS *e)                   /* nobody wants the exception: where Windows would stop with a blue screen, this process ends */
{
    EXCEPTION_RECORD *r = e->ExceptionRecord; u64 at = (u64)r->ExceptionAddress; int in = at - (u64)img < img_size;
    say("DRIVER %S: exception %x at %s + %I (%I %I)", svc, r->ExceptionCode, in ? "the driver" : "", in ? at - (u64)img : at, r->ExceptionInformation[0], r->ExceptionInformation[1]); rundown(r->ExceptionCode, "a fault the driver does not handle"); return 1;
}

/* ---- requests of the programs ---- */
typedef struct LINK { struct LINK *next; WCHAR name[128]; DEVICE_OBJECT *dev; volatile LONG gone; HANDLE th; } LINK;
static LINK *links; static u32 *sd;
static u32 *security(void)                                      /* who may open the pipes: administrators, the system, the user who has started the driver */
{
    static u32 b[64], t[64]; HANDLE tok; u32 n, *a = b + 5, i, at = 0; static const u32 adm[4] = { 0x201, 0x05000000, 32, 544 }, sys[3] = { 0x101, 0x05000000, 18 }; const u32 *s[3]; u32 l[3], k = 2;
    s[0] = adm; l[0] = 16; s[1] = sys; l[1] = 12; if (OpenProcessToken(GetCurrentProcess(), 8, &tok)) { if (GetTokenInformation(tok, 1, t, sizeof t, &n)) { u32 *u = *(u32**)t; s[2] = u; l[2] = 8 + 4 * ((u8*)u)[1]; k = 3; } CloseHandle(tok); }
    b[0] = 0x80040001; b[1] = b[2] = b[3] = 0; b[4] = 20;           /* self-relative, a DACL */
    for (i = 0; i < k; i++) { u32 *e = a + 2 + at / 4; e[0] = (8 + l[i]) << 16; e[1] = 0x001F01FF; memcpy(e + 2, s[i], l[i]); at += 8 + l[i]; }
    a[0] = 2 | (8 + at) << 16; a[1] = k; return b;
}
static HANDLE pipe(const WCHAR *pre, const WCHAR *name)
{
    WCHAR w[260]; SECATTR sa; u32 n = wl(pre), i; HANDLE h; memcpy(w, pre, 2 * n); for (i = 0; name[i] && n < 250; i++) w[n++] = name[i] == '\\' ? '/' : (WCHAR)up(name[i]); w[n] = 0;
    if (!sd) sd = security(); sa.n = 24; sa.sd = sd; sa.inherit = 0; h = CreateNamedPipeW(w, 3, 0, 255, 4096, 4096, 3000, &sa); if (h == INVALID) say("DRIVER %S: no pipe %S (error %d)", svc, w, GetLastError()); return h;
}
static int get(HANDLE h, void *p, u32 n) { u32 k; while (n) { if (!ReadFile(h, p, n, &k, 0) || !k) return 0; p = (u8*)p + k; n -= k; } return 1; }
static int put(HANDLE h, const void *p, u32 n) { u32 k; while (n) { if (!WriteFile(h, p, n > 32768 ? 32768 : n, &k, 0) || !k) return 0; p = (u8*)p + k; n -= k; } return 1; }
/* a small request comes in one piece, a small answer goes in one */
typedef struct { u8 b[4096]; u32 n, at; } PRE;
static int first(HANDLE h, DVREQ *q, PRE *p) { u32 k; p->n = p->at = 0; while (p->n < sizeof *q) { if (!ReadFile(h, p->b + p->n, sizeof p->b - p->n, &k, 0) || !k) return 0; p->n += k; } memcpy(q, p->b, sizeof *q); p->at = sizeof *q; return 1; }
static int more(HANDLE h, PRE *p, u8 *d, u32 n) { u32 k = p->n - p->at; if (k > n) k = n; memcpy(d, p->b + p->at, k); p->at += k; return get(h, d + k, n - k); }
static int answer(HANDLE h, DVREP *r, u8 *out) { u8 b[2048]; if (sizeof *r + r->out > sizeof b) return put(h, r, sizeof *r) && put(h, out, r->out); memcpy(b, r, sizeof *r); memcpy(b + sizeof *r, out, r->out); return put(h, b, sizeof *r + r->out); }
typedef struct { IRP irp; IO_STACK_LOCATION st[9]; HANDLE ev; volatile LONG done; } RIRP;
extern IRP *irp_new(CCHAR n); extern void irp_free(IRP *i); extern NTSTATUS irp_run(DEVICE_OBJECT *d, IRP *i, HANDLE pipe);
static NTSTATUS major(DEVICE_OBJECT *d, FILE_OBJECT *f, u32 mj, HANDLE h, DVREQ *q, u8 *in, u8 *out, u64 *info)
{
    IRP *i = irp_new((CCHAR)(d->StackSize + 1)); IO_STACK_LOCATION *s; NTSTATUS st; u8 *sys = 0; MDL *m = 0; u32 meth = 0, len; if (!i) return STATUS_INSUFFICIENT_RESOURCES;
    s = i->Tail.Overlay.CurrentStackLocation - 1; s->MajorFunction = (UCHAR)mj; s->DeviceObject = d; s->FileObject = f; i->Tail.Overlay.OriginalFileObject = f; i->RequestorMode = UserMode; i->UserBuffer = 0;
    if (mj == IRP_MJ_CREATE) { s->Parameters.Create.SecurityContext = zalloc(64); s->Parameters.Create.SecurityContext->DesiredAccess = q->code; s->Parameters.Create.Options = 1u << 24; s->Parameters.Create.ShareAccess = (USHORT)q->a; }
    else if (mj == IRP_MJ_DEVICE_CONTROL) {
        meth = q->code & 3; s->Parameters.DeviceIoControl.IoControlCode = q->code; s->Parameters.DeviceIoControl.InputBufferLength = q->in; s->Parameters.DeviceIoControl.OutputBufferLength = q->out;
        if (meth == METHOD_BUFFERED) { len = q->in > q->out ? q->in : q->out; if (len) { sys = zalloc(len + 16); memcpy(sys, in, q->in); } i->AssociatedIrp.SystemBuffer = sys; i->UserBuffer = out; }
        else if (meth == METHOD_NEITHER) { s->Parameters.DeviceIoControl.Type3InputBuffer = q->in ? in : 0; i->UserBuffer = q->out ? out : 0; }
        else { if (q->in) { sys = zalloc(q->in + 16); memcpy(sys, in, q->in); } i->AssociatedIrp.SystemBuffer = sys; if (q->out) { m = ((MDL*(*)(void*, ULONG, BOOLEAN, BOOLEAN, IRP*))ksym("IoAllocateMdl"))(out, q->out, 0, 0, 0); m->MdlFlags |= MDL_PAGES_LOCKED | MDL_MAPPED_TO_SYSTEM_VA; m->MappedSystemVa = out; } i->MdlAddress = m; i->UserBuffer = out; }
    } else if (mj == IRP_MJ_READ || mj == IRP_MJ_WRITE) {
        u32 n = mj == IRP_MJ_READ ? q->out : q->in; u8 *b = mj == IRP_MJ_READ ? out : in; s->Parameters.Read.Length = n; s->Parameters.Read.ByteOffset.QuadPart = q->off; i->UserBuffer = b;
        if (d->Flags & DO_BUFFERED_IO) { sys = zalloc(n + 16); if (mj == IRP_MJ_WRITE) memcpy(sys, in, n); i->AssociatedIrp.SystemBuffer = sys; } else if (d->Flags & DO_DIRECT_IO && n) { m = ((MDL*(*)(void*, ULONG, BOOLEAN, BOOLEAN, IRP*))ksym("IoAllocateMdl"))(b, n, 0, 0, 0); m->MdlFlags |= MDL_PAGES_LOCKED | MDL_MAPPED_TO_SYSTEM_VA; m->MappedSystemVa = b; i->MdlAddress = m; }
    }
    ht()->irql = 0; st = irp_run(d, i, h); *info = i->IoStatus.Information;
    if (sys && out && (mj == IRP_MJ_READ || (mj == IRP_MJ_DEVICE_CONTROL && meth == METHOD_BUFFERED)) && (st >= 0 || (st & 0xC0000000) == 0x80000000)) { u64 n = *info; if (n > q->out) n = q->out; memcpy(out, sys, n); }
    if (mj == IRP_MJ_CREATE) zfree(s->Parameters.Create.SecurityContext);
    zfree(sys); if (m) zfree(m); irp_free(i); return st;
}
static u32 __stdcall serve(void *x)                             /* one open device */
{
    void **a = x; HANDLE h = a[0]; LINK *l = a[1]; DVREQ q; DVREP r; FILE_OBJECT *f = zalloc(sizeof *f + 64); HT *t = ht(); int opened = 0; DEVICE_OBJECT *d = l->dev; PRE pre; zfree(a);
    f->Type = 5; f->Size = sizeof *f; f->DeviceObject = d;
    while (first(h, &q, &pre) && q.magic == DV_MAGIC && q.in <= DV_MAX && q.out <= DV_MAX && q.outin <= q.out) {
        u8 *in, *out; u32 n = q.in > q.out ? q.in : q.out; memset(&r, 0, sizeof r); r.magic = DV_MAGIC; t->pid = q.pid; t->ctid = q.tid;
        in = zalloc((q.same ? n : q.in) + 32); out = q.same ? in : zalloc(q.out + 32); if (!in || !out) break;
        if (!more(h, &pre, in, q.in) || !more(h, &pre, out, q.same ? 0 : q.outin)) break;
        if (l->gone || stopping) r.status = STATUS_DELETE_PENDING;
        else switch (q.op) {
        case DV_CREATE: if (q.in) { f->FileName.Buffer = zalloc(q.in + 2); memcpy(f->FileName.Buffer, in, q.in); f->FileName.Length = f->FileName.MaximumLength = (USHORT)q.in; }
            f->ReadAccess = !!(q.code & 0x80000001); f->WriteAccess = !!(q.code & 0x40000002); InterlockedIncrement(&d->ReferenceCount); r.status = major(d, f, IRP_MJ_CREATE, h, &q, in, out, &r.info); opened = (NTSTATUS)r.status >= 0; if (!opened) InterlockedDecrement(&d->ReferenceCount); break;
        case DV_IOCTL: r.status = major(d, f, IRP_MJ_DEVICE_CONTROL, h, &q, in, out, &r.info); r.out = (q.code & 3) == METHOD_BUFFERED ? (u32)(r.info > q.out ? q.out : r.info) : q.out; if (((r.status & 0xC0000000) == 0xC0000000) && (q.code & 3) == METHOD_BUFFERED) r.out = 0; break;
        case DV_READ: r.status = major(d, f, IRP_MJ_READ, h, &q, in, out, &r.info); r.out = (u32)(r.info > q.out ? q.out : r.info); break;
        case DV_WRITE: r.status = major(d, f, IRP_MJ_WRITE, h, &q, in, out, &r.info); break;
        case DV_FLUSH: r.status = major(d, f, IRP_MJ_FLUSH_BUFFERS, h, &q, in, out, &r.info); break;
        default: r.status = STATUS_INVALID_DEVICE_REQUEST;
        }
        if (!answer(h, &r, out)) { zfree(in); if (!q.same) zfree(out); break; }
        zfree(in); if (!q.same) zfree(out); if (q.op == DV_CREATE && !opened) break;
    }
    if (opened) { u64 i; memset(&q, 0, sizeof q); major(d, f, IRP_MJ_CLEANUP, 0, &q, 0, 0, &i); major(d, f, IRP_MJ_CLOSE, 0, &q, 0, 0, &i); InterlockedDecrement(&d->ReferenceCount); }
    FlushFileBuffers(h); DisconnectNamedPipe(h); CloseHandle(h); t->done = 1; return 0;
}
static u32 __stdcall listen(void *x)
{
    LINK *l = x; HANDLE h, t; for (;;) {
        h = pipe(DV_PIPE, l->name); if (h == INVALID) return 1; if (!ConnectNamedPipe(h, 0) && GetLastError() != 535) { CloseHandle(h); if (l->gone) return 0; Sleep(10); continue; }
        if (l->gone) { CloseHandle(h); return 0; }
        { void **a = zalloc(16); a[0] = h; a[1] = l; t = CreateThread(0, 0x40000, serve, a, 0, 0); if (t) CloseHandle(t); else CloseHandle(h); }
    }
}
int links_add(const WCHAR *name, u32 n, DEVICE_OBJECT *d)       /* name without \DosDevices\ */
{
    LINK *l; EnterCriticalSection(hcs); for (l = links; l; l = l->next) if (!l->gone && wl(l->name) == n && wieq(l->name, name, n)) { LeaveCriticalSection(hcs); return 0; }
    l = zalloc(sizeof *l); if (n > 120) n = 120; memcpy(l->name, name, 2 * n); l->dev = d; l->next = links; links = l; LeaveCriticalSection(hcs);
    l->th = CreateThread(0, 0x20000, listen, l, 0, 0); say("DRIVER %S: device %S", svc, l->name); return 1;
}
static void poke(const WCHAR *pre, const WCHAR *name) { WCHAR w[260]; u32 n = wl(pre), i; HANDLE h; memcpy(w, pre, 2 * n); for (i = 0; name[i] && n < 250; i++) w[n++] = name[i] == '\\' ? '/' : (WCHAR)up(name[i]); w[n] = 0; h = CreateFileW(w, 0xC0000000u, 0, 0, 3, 0, 0); if (h != INVALID) CloseHandle(h); }
void links_del(const WCHAR *name, u32 n) { LINK *l; for (l = links; l; l = l->next) if (!l->gone && wl(l->name) == n && wieq(l->name, name, n)) { l->gone = 1; poke(DV_PIPE, l->name); WaitForSingleObject(l->th, 3000); } }

static u32 __stdcall unload(void *x) { (void)x; ht(); drv->DriverUnload(drv); return 0; }
static u32 refs(void) { DEVICE_OBJECT *d; u32 i = 0; for (d = drv->DeviceObject; d; d = d->NextDevice) i += d->ReferenceCount; return i; }
static u32 __stdcall ending(void *x)                            /* as Windows does it: the driver goes when the last handle is closed; meanwhile the control pipe answers */
{
    HANDLE h; (void)x; while (refs()) Sleep(50);
    stopping = 1; h = CreateThread(0, 0x40000, unload, 0, 0, 0); if (h) WaitForSingleObject(h, 30000); say("DRIVER %S: unloaded", svc); ExitProcess(0); return 0;
}
static void control(void)                                       /* stop and query, from whoever may open the pipe */
{
    DVREQ q; DVREP r; HANDLE h, next = pipe(DV_CTRL, svc); for (;;) {       /* the next pipe is there before this one goes: a moment without any would look like "the driver does not run" */
        h = next; if (h == INVALID) rundown(STATUS_UNSUCCESSFUL, "no control pipe"); if (over) { SetEvent(over); CloseHandle(over); over = 0; }
        if (!ConnectNamedPipe(h, 0) && GetLastError() != 535) { next = pipe(DV_CTRL, svc); CloseHandle(h); Sleep(10); continue; }
        next = pipe(DV_CTRL, svc);
        if (get(h, &q, sizeof q) && q.magic == DV_MAGIC) {
            memset(&r, 0, sizeof r); r.magic = DV_MAGIC; r.info = drv->DriverUnload ? 1 : 0; r.pad = GetCurrentProcessId();
            if (q.op == DV_STOP) { static int once; if (!drv->DriverUnload) r.status = STATUS_INVALID_DEVICE_REQUEST; else { u32 i = refs(); if (i) r.pad = 0x80000000u | i; if (!once++) CloseHandle(CreateThread(0, 0x40000, ending, 0, 0, 0)); } }
            put(h, &r, sizeof r); FlushFileBuffers(h);
        }
        DisconnectNamedPipe(h); CloseHandle(h); }
}
static WCHAR *word(WCHAR *p, WCHAR *d, u32 max) { u32 n = 0, q = 0; while (*p == ' ') p++; if (*p == '"') { q = 1; p++; } while (*p && (q ? *p != '"' : *p != ' ')) { if (n < max - 1) d[n++] = *p; p++; } d[n] = 0; return *p == '"' ? p + 1 : p; }
void start(void)
{
    WCHAR w[300], ev[64], *p = GetCommandLineW(), *reg; NTSTATUS st; HANDLE tok; u32 pe, sys[12]; static UNICODE_STRING rs; u32 i;
    /* the addresses programs use most stay empty here, so that one of theirs is seen to be theirs: caller() */
    { u64 z = 0x4000000; void *b; while (z >= 0x10000) { b = VirtualAlloc(0, z, 0x2000, 1); if (b && (u64)b + z <= 0x50000000) continue; if (b) VirtualFree(b, 0, 0x8000); z >>= 2; } }
    proc_heap = HeapCreate(0, 0x10000, 0); if (!proc_heap) proc_heap = GetProcessHeap(); InitializeCriticalSection(hcs); InitializeCriticalSection(ccs); tls = TlsAlloc();
    p = word(p, w, 300); p = word(p, svc, 128); p = word(p, path, 300); word(p, ev, 64); if (!svc[0] || !path[0]) { say("usage: REX64DRV SERVICE DRIVER.SYS (REX64.EXE starts it)"); ExitProcess(1); }
    { W32(void, GetSystemInfo, void*); GetSystemInfo(sys); ncpus = sys[8]; if (!ncpus || ncpus > 32) ncpus = 1; }
    if (OpenProcessToken(GetCurrentProcess(), 0x28, &tok)) { struct { u32 n; LUID l; u32 a; } tp; static const WCHAR *const pr[] = { L"SeLoadDriverPrivilege", L"SeDebugPrivilege" }; for (i = 0; i < 2; i++) { tp.n = 1; tp.a = 2; SetLastError(0); if (!LookupPrivilegeValueW(0, pr[i], &tp.l) || !AdjustTokenPrivileges(tok, 0, &tp, 0, 0, 0) || GetLastError()) say("DRIVER %S: %S is not to be had (error %d, number %d)", svc, pr[i], GetLastError(), tp.l.LowPart); } CloseHandle(tok); } else say("DRIVER %S: its own token is not to be had (error %d)", svc, GetLastError());
    { R64PRIV q; memset(&q, 0, sizeof q); q.op = PV_RAM; st = pv(&q); if (st) { say("DRIVER %S: REX64.SYS does no privileged work for this user or is not there (%x)", svc, st); ExitProcess(st); } }
    if (ev[0]) { over = CreateEventW(0, 1, 0, ev); }
    { extern void kern_init(void); kern_init(); }
    ht(); RtlAddVectoredExceptionHandler(1, trap); { W32(void*, SetUnhandledExceptionFilter, void*); SetUnhandledExceptionFilter(last); }
    st = load(); if (st < 0) { say("DRIVER %S: not loaded (%x)", svc, st); ExitProcess(st); }
    drv = zalloc(sizeof *drv + 64); drv->Type = 4; drv->Size = sizeof *drv; drv->DriverStart = img; drv->DriverSize = img_size; drv->DriverSection = zalloc(0x200); drv->DriverExtension = &dext; dext.DriverObject = drv; pe = W(60); drv->DriverInit = (void*)(img + W(pe + 40));
    { void *bad = ksym("+invalid"); for (i = 0; i < 28; i++) drv->MajorFunction[i] = bad; }
    { static const WCHAR a[] = L"\\Driver\\", b[] = L"\\Registry\\Machine\\System\\CurrentControlSet\\Services\\"; WCHAR *n = zalloc(300); memcpy(n, a, 16); memcpy(n + 8, svc, 2 * wl(svc)); drv->DriverName.Buffer = n; drv->DriverName.Length = drv->DriverName.MaximumLength = (USHORT)(2 * wl(n)); reg = zalloc(600); memcpy(reg, b, sizeof b); memcpy(reg + sizeof b / 2 - 1, svc, 2 * wl(svc)); rs.Buffer = reg; rs.Length = (USHORT)(2 * wl(reg)); rs.MaximumLength = rs.Length + 2; dext.ServiceKeyName.Buffer = n + 8; dext.ServiceKeyName.Length = dext.ServiceKeyName.MaximumLength = (USHORT)(2 * wl(svc)); }
    say("DRIVER %S: %S at %I, %d processors: x64 driver in the driver host", svc, path, (u64)img, ncpus);
    st = drv->DriverInit(drv, &rs); say("DRIVER %S: DriverEntry = %x", svc, st);
    if (st < 0) ExitProcess(st);
    control();
}
