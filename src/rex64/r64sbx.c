/*
 * RetroExtender - REX64.EXE: restricted tokens and jobs for x64 programs:
 * what the sandboxes of browsers are made of (Windows 2000 and later).
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 *
 * Only what this Windows really does is answered with yes.
 */
#include "r64.h"
#include "../common/rexuilim.h"
#include "../common/rexpid.h"
#define RJB_OWNER
#include "../common/rexjob.h"
#define LE(e) lasterr(e)
static void *adv(const char *n) { static HMODULE h; if (!h) h = LoadLibraryA("ADVAPI32.DLL"); return h ? own_proc(h, n) : 0; }
static void no(CPU *c, const char *n) { trace("%s: not there on this Windows", n); LE(ERROR_CALL_NOT_IMPLEMENTED); RET(0); }

/* { SID*, attributes }: 16 bytes there, 8 here */
static u32 *sids(u32 at, u32 n) { u32 *d = xalloc(8 * n + 8), i; if (d) for (i = 0; i < n; i++) { d[2 * i] = h32(*(u64*)(at + 16 * i)); d[2 * i + 1] = *(u32*)(at + 16 * i + 8); } return d; }
SYS(CreateRestrictedToken)
{
    BOOL (WINAPI *f)(HANDLE, u32, u32, void*, u32, void*, u32, void*, HANDLE*) = adv("CreateRestrictedToken"); u32 nd = (u32)ARG(c, 2), nr = (u32)ARG(c, 6), *d, *r; HANDLE h = 0; BOOL ok; DWORD e;
    if (!f) { no(c, "CreateRestrictedToken"); return; } if (nd > 4096 || nr > 4096 || !ARG(c, 8)) { LE(ERROR_INVALID_PARAMETER); RET(0); return; }
    d = nd ? sids(A32(3), nd) : 0; r = nr ? sids(A32(7), nr) : 0; if ((nd && !d) || (nr && !r)) { LE(ERROR_NOT_ENOUGH_MEMORY); RET(0); return; }
    ok = f((HANDLE)A32(0), (u32)ARG(c, 1), nd, d, (u32)ARG(c, 4), PA(void, 5), nr, r, &h); e = GetLastError(); if (d) xfree(d); if (r) xfree(r);
    trace("CreateRestrictedToken(flags %x, %d without use, %d privileges, %d restricting) = %d, error %d", (u32)ARG(c, 1), nd, (u32)ARG(c, 4), nr, ok, ok ? 0 : e);
    if (ok) { *PA(u64, 8) = (u32)h; il_made((HANDLE)A32(0), h); } else LE(e); RET(ok);
}
/* a token made of another one has its level */
SYS(DuplicateToken) { BOOL (WINAPI *f)(HANDLE, u32, HANDLE*) = adv("DuplicateToken"); HANDLE h = 0; if (!f) { no(c, "DuplicateToken"); return; } if (!f((HANDLE)A32(0), (u32)ARG(c, 1), &h)) { LE(GetLastError()); RET(0); return; } il_made((HANDLE)A32(0), h); *PA(u64, 2) = (u32)h; RET(1); }
SYS(DuplicateTokenEx)
{
    BOOL (WINAPI *f)(HANDLE, u32, void*, u32, u32, HANDLE*) = adv("DuplicateTokenEx"); HANDLE h = 0; u32 sa[3], *q = 0; u8 *s = PA(u8, 2); if (!f) f = (void*)GetProcAddress(LoadLibraryA("ADVAPI32.DLL"), "DuplicateTokenEx"); if (!f) { no(c, "DuplicateTokenEx"); return; }
    if (s) { sa[0] = 12; sa[1] = sd32(*(u64*)(s + 8)); sa[2] = *(u32*)(s + 16); q = sa; } if (!f((HANDLE)A32(0), (u32)ARG(c, 1), q, (u32)ARG(c, 3), (u32)ARG(c, 4), &h)) { LE(GetLastError()); RET(0); return; } il_made((HANDLE)A32(0), h); *PA(u64, 5) = (u32)h; RET(1);
}
/* SE_PRIVILEGE_REMOVED came with XP SP2.  Older systems say yes and leave the privilege as it was (measured on 2000).  There it is switched off, and a
 * process that is started with such a token cannot switch it on again (il_token's list, r64_mit) */
SYS(AdjustTokenPrivileges)
{
    BOOL (WINAPI *f)(HANDLE, BOOL, void*, u32, void*, DWORD*) = adv("AdjustTokenPrivileges"), r; u32 *p = PA(u32, 2), *q = 0, i, gone = 0, up = 0, n; DWORD e; if (!f) f = (void*)GetProcAddress(LoadLibraryA("ADVAPI32.DLL"), "AdjustTokenPrivileges"); if (!f) { no(c, "AdjustTokenPrivileges"); return; }
    n = p && !(u32)ARG(c, 1) ? p[0] : 0; if (n > 256) { LE(ERROR_INVALID_PARAMETER); RET(0); return; } for (i = 0; i < n; i++) { if (p[3 + 3 * i] & 4) gone++; else if (p[3 + 3 * i] & 2) up++; }
    if (up && (r64_mit[17] & 8) && tok_mine((HANDLE)A32(0))) { trace("privileges that were taken away stay away"); LE(ERROR_NOT_ALL_ASSIGNED); RET(1); return; }
    if (gone && (q = xalloc(4 + 12 * n)) != 0) { xcpy(q, p, 4 + 12 * n); for (i = 0; i < n; i++) if (q[3 + 3 * i] & 4) q[3 + 3 * i] = LOWORD(r64_ver()) >= 0x0105 && (u8)r64_ver() == 5 ? 4 : 0; }
    r = f((HANDLE)A32(0), (BOOL)ARG(c, 1), q ? q : p, (u32)ARG(c, 3), PA(void, 4), PA(DWORD, 5)); e = GetLastError(); if (r && gone) tok_gone((HANDLE)A32(0)); if (q) xfree(q); LE(e); RET(r);
}
SYS(SetTokenInformation)
{
    BOOL (WINAPI *f)(HANDLE, u32, void*, u32) = adv("SetTokenInformation"); u32 cl = (u32)ARG(c, 1), n = (u32)ARG(c, 3), v[4]; u8 *p = PA(u8, 2); BOOL ok; if (!f) { no(c, "SetTokenInformation"); return; }
    if (cl >= 4 && cl <= 6 && n >= 8) { v[0] = h32(*(u64*)p); ok = f((HANDLE)A32(0), cl, v, 4); }                /* owner, group, standard access: one pointer */
    else if (cl == 12 || cl == 15 || cl == 16) ok = f((HANDLE)A32(0), cl, p, n);                                 /* session, ... : numbers */
    else if (cl == 25 && LOBYTE(LOWORD(r64_ver())) < 6) { ok = n >= 16 && il_set((HANDLE)A32(0), (u8*)h32(*(u64*)p)); }       /* the level (r64il.c) */
    else { trace("SetTokenInformation: class %d refused", cl); LE(ERROR_INVALID_PARAMETER); RET(0); return; }
    if (!ok) LE(GetLastError()); RET(ok);
}

/* ---- jobs ---- */
/* Windows 2000 does not know "end the processes with the last handle of the job" (XP).  A helper of ours sees to it (src/common/rexjob.h: REXLDR /JOBEND).  Without REXLDR two things do nearly the same: the program that has the job ends its processes when it closes the handle; and
 * a program started into such a job ends with the one that started it (r64shr.c). */
#define KILL 0x2000
static struct { HANDLE h; } kills[64]; static int nkills;
static BOOL guard(HANDLE h)
{
    char p[MAX_PATH + 16]; BOOL r; fmt(p, MAX_PATH, "%sREXLDR.EXE", r64_rex); if (GetFileAttributesA(p) == 0xffffffffu) return 0;
    EnterCriticalSection(&r64_cs); r = rjb_guard(h, p, NULL); LeaveCriticalSection(&r64_cs); return r;
}
static int guarded(HANDLE h) { int r; EnterCriticalSection(&r64_cs); r = rjb_find(h) >= 0; LeaveCriticalSection(&r64_cs); return r; }
int job_kills(HANDLE h) { int i; for (i = 0; i < nkills; i++) if (kills[i].h == h) return 1; return 0; }
/* limits on the user interface that the kernel does not get (rexuilim.h): kept with the job's handle, given to every x64 program that is put into it */
static struct { HANDLE h; u32 f; } uis[64]; static int nuis;
/* Windows before 2000 has no jobs: REXSHIM keeps them (src/shim/shimapi40.c), and nothing but this program stands behind their limits */
static int nojobs(void) { static int t; if (!t) t = own_proc(GetModuleHandleA("KERNEL32.DLL"), "CreateJobObjectA") ? 1 : 2; return t == 2; }
static u32 job_ui(HANDLE h) { int i; for (i = 0; i < nuis; i++) if (uis[i].h == h) return uis[i].f; return 0; }
static int job_setui(HANDLE h, u32 f) { int i, r = 1; EnterCriticalSection(&r64_cs); for (i = 0; i < nuis && uis[i].h != h; i++) ; if (i == nuis) for (i = 0; i < nuis && uis[i].h; i++) ; if (i < 64) { uis[i].h = f ? h : 0; uis[i].f = f; if (i == nuis) nuis++; } else r = 0; LeaveCriticalSection(&r64_cs); return r; }
/* a process comes into the job.  One that is not an x64 program at its start gets the kernel's limits, windows and all: better too strict than none */
static BOOL job_into(HANDLE j, HANDLE p)
{
    BOOL (WINAPI *as)(HANDLE, HANDLE) = k32("AssignProcessToJobObject"), (WINAPI *si)(HANDLE, u32, void*, u32) = k32("SetInformationJobObject"); u32 f = job_ui(j) | UIL_INJOB, lim[12]; BOOL (WINAPI *qi)(HANDLE, u32, void*, u32, DWORD*) = k32("QueryInformationJobObject"); if (!as) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return 0; }
    if (!shr_ui(p, f) && (f &= ~UIL_INJOB)) { if (nojobs()) { trace("the job %x: its limits cannot be given to a program that runs or is not x64: refused", j); SetLastError(ERROR_ACCESS_DENIED); return 0; } if (!si || !si(j, 4, &f, 4)) return 0; job_setui(j, 0); trace("the job %x: limits %x by the kernel", j, f); }
    if (nojobs() && qi && qi(j, 2, lim, 48, 0) && (lim[4] & 8) && lim[7] <= 1 && !shr_nochild(p)) { trace("the job %x: a program that is not x64 cannot be kept from starting others: refused", j); SetLastError(ERROR_ACCESS_DENIED); return 0; }        /* (at most one process) */
    if (nojobs() && qi && qi(j, 2, lim, 48, 0) && (lim[4] & KILL)) shr_with(p);
    return as(j, p);
}
SYS(AssignProcessToJobObject) { BOOL r = job_into((HANDLE)A32(0), (HANDLE)A32(1)); if (!r) LE(GetLastError()); RET(r); }
void job_closing(HANDLE h) { int i; if (nuis && h) job_setui(h, 0); if (!nkills || !h) return; for (i = 0; i < nkills; i++) if (kills[i].h == h) { BOOL (WINAPI *t)(HANDLE, UINT) = k32("TerminateJobObject"); kills[i].h = 0; if (t) t(h, 0); return; } }
static void lim32(const u8 *s, u8 *d) { xcpy(d, s, 20); *(u32*)(d + 20) = *(u32*)(s + 24); *(u32*)(d + 24) = *(u32*)(s + 32); *(u32*)(d + 28) = *(u32*)(s + 40); *(u32*)(d + 32) = *(u32*)(s + 48); *(u32*)(d + 36) = *(u32*)(s + 56); *(u32*)(d + 40) = *(u32*)(s + 60); *(u32*)(d + 44) = 0; }
static void lim64(const u8 *s, u8 *d) { xset(d, 0, 64); xcpy(d, s, 20); *(u32*)(d + 24) = *(u32*)(s + 20); *(u32*)(d + 32) = *(u32*)(s + 24); *(u32*)(d + 40) = *(u32*)(s + 28); *(u32*)(d + 48) = *(u32*)(s + 32); *(u32*)(d + 56) = *(u32*)(s + 36); *(u32*)(d + 60) = *(u32*)(s + 40); }
static u32 cut(u64 v) { return v >> 32 ? 0xffffffffu : (u32)v; }        /* (a process here never has 4 GB) */
SYS(SetInformationJobObject)
{
    BOOL (WINAPI *f)(HANDLE, u32, void*, u32) = k32("SetInformationJobObject"); u32 cl = (u32)ARG(c, 1), n = (u32)ARG(c, 3); u8 *p = PA(u8, 2), b[112]; BOOL r = 0; HANDLE h = (HANDLE)A32(0); int kill = 0;
    if (!f) { no(c, "SetInformationJobObject"); return; } if (!p) { LE(ERROR_NOACCESS); RET(0); return; } xset(b, 0, sizeof b);
    switch (cl) {
    case 2: case 9:
        if (n != (cl == 2 ? 64u : 144u)) { LE(ERROR_BAD_LENGTH); RET(0); return; }
        /* without jobs in the kernel nobody counts time, memory or more than one process: only "one process", "end with the job" and what allows something */
        if (nojobs() && ((*(u32*)(p + 16) & ~0x3C08u) || ((*(u32*)(p + 16) & 8) && *(u32*)(p + 40) > 1))) { trace("job limits %x: this Windows has no jobs, not enforced here, refused", *(u32*)(p + 16)); LE(ERROR_NOT_SUPPORTED); RET(0); return; } lim32(p, b); if (cl == 9) { u64 *q = (u64*)(p + 112); xcpy(b + 48, p + 64, 48); *(u32*)(b + 96) = cut(q[0]); *(u32*)(b + 100) = cut(q[1]); *(u32*)(b + 104) = cut(q[2]); *(u32*)(b + 108) = cut(q[3]); }
        r = f(h, cl, b, cl == 2 ? 48 : 112); kill = (*(u32*)(b + 16) & KILL) != 0;
        if (!r && kill && GetLastError() == ERROR_INVALID_PARAMETER && LOWORD(r64_ver()) == 5) { *(u32*)(b + 16) &= ~KILL; if ((r = f(h, cl, b, cl == 2 ? 48 : 112)) != 0 && !job_kills(h) && !guard(h)) { int i; EnterCriticalSection(&r64_cs); for (i = 0; i < nkills && kills[i].h; i++) ; if (i < 64) { kills[i].h = h; if (i == nkills) nkills++; } else r = 0; LeaveCriticalSection(&r64_cs); if (!r) SetLastError(ERROR_NOT_ENOUGH_MEMORY); trace("a job that ends with its last handle: by REX64"); } }
        else if (r && !kill && LOWORD(r64_ver()) == 5) { int i; EnterCriticalSection(&r64_cs); rjb_free(h); for (i = 0; i < nkills; i++) if (kills[i].h == h) kills[i].h = 0; LeaveCriticalSection(&r64_cs); }      /* asked for no longer */
        break;
    case 4: if (n == 4 && *(u32*)p && (r64_ver() >> 31)) { trace("limits %x on the user interface: Windows 9x has nothing to enforce them with, refused", *(u32*)p); LE(ERROR_NOT_SUPPORTED); RET(0); return; } if (n == 4 && *(u32*)p && (nojobs() ? !(*(u32*)p & ~0xffu) : uil_ours(*(u32*)p)) && !(r64_ver() >> 31)) { u32 zero = 0; r = f(h, cl, &zero, 4) && job_setui(h, *(u32*)p); } else { r = f(h, cl, p, n); if (r) job_setui(h, 0); } break;     /* the user interface: flags */
    case 6: r = f(h, cl, p, n); break;                          /* what happens at the end of its time */
    case 7: if (n != 16) { LE(ERROR_BAD_LENGTH); RET(0); return; } *(u32*)b = pkey(*(u64*)p); *(u32*)(b + 4) = h32(*(u64*)(p + 8)); r = f(h, cl, b, 8); break;      /* key and port */
    default: trace("SetInformationJobObject: class %d refused", cl); LE(ERROR_INVALID_PARAMETER); RET(0); return;
    }
    if (!r) { DWORD e = GetLastError(); trace("SetInformationJobObject(%x, class %d): error %d", h, cl, e); LE(e); } RET(r);
}
SYS(QueryInformationJobObject)
{
    BOOL (WINAPI *f)(HANDLE, u32, void*, u32, DWORD*) = k32("QueryInformationJobObject"); u32 cl = (u32)ARG(c, 1), n = (u32)ARG(c, 3), z = 0, i; u8 *p = PA(u8, 2), b[112]; BOOL r; DWORD k = 0; HANDLE h = (HANDLE)A32(0);
    if (!f) { no(c, "QueryInformationJobObject"); return; } if (!p) { LE(ERROR_NOACCESS); RET(0); return; }
    switch (cl) {
    case 1: case 4: case 6: case 8: r = f(h, cl, p, n, &k); z = k; if (!r && cl == 4 && !h && n >= 4 && (r64_ui & UIL_INJOB)) { r = 1; z = 4; *(u32*)p = 0; } if (r && cl == 4) *(u32*)p |= h ? job_ui(h) : r64_ui & 0xff; break;       /* times and numbers */
    case 2: case 9: z = cl == 2 ? 64 : 144; if (n < z) { LE(ERROR_BAD_LENGTH); RET(0); return; } r = f(h, cl, b, cl == 2 ? 48 : 112, &k); if (!r) break; lim64(b, p); if (job_kills(h) || guarded(h)) *(u32*)(p + 16) |= KILL;
        if (cl == 9) { xcpy(p + 64, b + 48, 48); for (i = 0; i < 4; i++) *(u64*)(p + 112 + 8 * i) = *(u32*)(b + 96 + 4 * i); } break;
    case 3: { u32 m = n < 16 ? 0 : (n - 8) / 8, *t; DWORD e; if (!m || m > 65536 || !(t = xalloc(8 + 4 * m))) { LE(ERROR_BAD_LENGTH); RET(0); return; } r = f(h, cl, t, 8 + 4 * m, &k); e = GetLastError();
        if (r || e == ERROR_MORE_DATA) { *(u32*)p = t[0]; *(u32*)(p + 4) = t[1]; for (i = 0; i < t[1] && i < m; i++) *(u64*)(p + 8 + 8 * i) = t[2 + i]; z = 8 + 8 * t[1]; } xfree(t); SetLastError(e); break; }
    default: trace("QueryInformationJobObject: class %d refused", cl); LE(ERROR_INVALID_PARAMETER); RET(0); return;
    }
    if (!r) LE(GetLastError()); else if (ARG(c, 4)) *PA(u32, 4) = z; RET(r);
}

/* ---- the memory of another process ---- */
static int self(CPU *c) { return A32(0) == 0xffffffffu; }
static void shift(CPU *c, int n) { u64 s[4]; int i; for (i = 0; i < n; i++) s[i] = ARG(c, i + 1); c->r[RCX] = s[0]; c->r[RDX] = s[1]; c->r[R8] = s[2]; if (n > 3) c->r[R9] = s[3]; }
SYS(VirtualProtectEx)
{
    DWORD o = 0; BOOL r; u32 n = (u32)ARG(c, 2); if (ARG(c, 2) >> 32 || !ARG(c, 4)) { LE(ERROR_INVALID_PARAMETER); RET(0); return; }
    r = self(c) ? shr_protect(PA(void, 1), n, (u32)ARG(c, 3), &o) : shr_protect_in((HANDLE)A32(0), PA(void, 1), n, (u32)ARG(c, 3), &o); if (r) *PA(u32, 4) = o; else LE(GetLastError()); RET(r);
}
SYS(WriteProcessMemory)
{
    u32 k = 0; BOOL r; if (ARG(c, 3) >> 32 || (ARG(c, 1) >> 32 && !self(c))) { LE(ERROR_NOACCESS); RET(0); return; }
    r = self(c) ? WriteProcessMemory((HANDLE)-1, PA(void, 1), PA(void, 2), (u32)ARG(c, 3), (void*)&k) : shr_write((HANDLE)A32(0), A32(1), PA(void, 2), (u32)ARG(c, 3), &k); if (!r) LE(GetLastError()); if (ARG(c, 4)) *PA(u64, 4) = k; RET(r);
}
SYS(VirtualFreeEx)
{
    BOOL (WINAPI *f)(HANDLE, void*, u32, u32), r; if (self(c)) { shift(c, 3); sys_VirtualFree(c); return; }
    if (!(f = k32("VirtualFreeEx"))) { no(c, "VirtualFreeEx"); return; } if (ARG(c, 1) >> 32 || ARG(c, 2) >> 32) { LE(ERROR_INVALID_ADDRESS); RET(0); return; } r = f((HANDLE)A32(0), PA(void, 1), (u32)ARG(c, 2), (u32)ARG(c, 3)); if (!r) LE(GetLastError()); RET(r);
}
SYS(VirtualAllocEx)
{
    void *(WINAPI *f)(HANDLE, void*, u32, u32, u32), *p; u32 ty = (u32)ARG(c, 3) & (MEM_COMMIT | MEM_RESERVE); if (self(c)) { shift(c, 4); sys_VirtualAlloc(c); return; }
    if (!(f = k32("VirtualAllocEx"))) { no(c, "VirtualAllocEx"); return; } if (ARG(c, 1) >> 32 || ARG(c, 2) >> 32) { LE(ERROR_NOT_ENOUGH_MEMORY); RET(0); return; } if (ty == MEM_COMMIT && !ARG(c, 1)) ty |= MEM_RESERVE;
    p = f((HANDLE)A32(0), PA(void, 1), (u32)ARG(c, 2), ty, (u32)ARG(c, 4)); if (!p) LE(GetLastError()); RET((u32)p);
}

/* ---- a new program ----
 * at 0: CreateProcessW; 1: CreateProcessAsUserW, whose first argument is the token.  An x64 program is started through REX64.EXE again; one that shall
 * wait (CREATE_SUSPENDED), or that has fewer rights than are needed to load it, is brought to the point where 64-bit Windows would have it (r64shr.c) */
int is64(const WCHAR *p); WCHAR *env_x86(const WCHAR *given); static int nochild;
void sbx_nochild(void) { nochild = 1; }
/* this process's rights, for the first steps of the other one.  Windows (2000 SP4, XP SP2) lets a thread of a restricted process take only a token that is
 * restricted itself, else it is good for questions only: measured, the new program ended with "failed to initialize" (C0000022).  So one that is
 * restricted to everything it has: the user and all his groups */
/* is it this process's own token in all but its number?  (the same logon, groups, privileges; not restricted) */
static int same_rights(HANDLE t)
{
    BOOL (WINAPI *op)(HANDLE, DWORD, HANDLE*) = adv("OpenProcessToken"), (WINAPI *gi)(HANDLE, u32, void*, DWORD, DWORD*) = adv("GetTokenInformation"), (WINAPI *rt)(HANDLE) = adv("IsTokenRestricted"); HANDLE m; u32 a[14], b[14], *x, *y, i, ok = 0; DWORD n, k; static const u8 cl[2] = { 2, 3 };
    if (!op || !gi || (rt && rt(t)) || !op(GetCurrentProcess(), TOKEN_QUERY, &m)) return 0; x = xalloc(0x8000); y = xalloc(0x8000);
    if (x && y && gi(m, 10, a, 56, &n) && gi(t, 10, b, 56, &n) && a[2] == b[2] && a[3] == b[3]) { ok = 1; if (!gi(m, 3, x, 0x8000, &n) || !gi(t, 3, y, 0x8000, &k) || n != k || xcmp(x, y, n)) ok = 0;
        if (!gi(m, 2, x, 0x8000, &n) || !gi(t, 2, y, 0x8000, &k) || n != k || x[0] != y[0]) ok = 0; for (i = 0; ok && i < x[0]; i++) if (x[2 + 2 * i] != y[2 + 2 * i]) ok = 0; }
    if (x) xfree(x); if (y) xfree(y); CloseHandle(m); return ok;
}
static HANDLE mine(HANDLE child)
{
    BOOL (WINAPI *op)(HANDLE, DWORD, HANDLE*) = adv("OpenProcessToken"), (WINAPI *du)(HANDLE, u32, HANDLE*) = adv("DuplicateToken"), (WINAPI *rt)(HANDLE) = adv("IsTokenRestricted"), (WINAPI *gi)(HANDLE, u32, void*, DWORD, DWORD*) = adv("GetTokenInformation");
    BOOL (WINAPI *cr)(HANDLE, u32, u32, void*, u32, void*, u32, void*, HANDLE*) = adv("CreateRestrictedToken"); HANDLE t, d = 0, x = 0; u32 *u, *g, i, n; DWORD k;
    if (!op || !du || !op(GetCurrentProcess(), TOKEN_DUPLICATE | TOKEN_QUERY | TOKEN_IMPERSONATE | TOKEN_ASSIGN_PRIMARY, &t)) return 0;
    if (rt && gi && cr && rt(child) && !rt(t) && (u = xalloc(0x8000)) != 0) {
        g = u + 0x400; if (gi(t, 1, u, 0x1000, &k) && gi(t, 2, g, 0x7000, &k)) { n = g[0];      /* { count, { SID, attributes } ... } */
            { u32 *a = xalloc(8 * n + 8); if (a) { a[0] = u[0]; a[1] = 0; for (i = 0; i < n; i++) { a[2 + 2 * i] = g[1 + 2 * i]; a[3 + 2 * i] = 0; } if (!cr(t, 0, 0, 0, 0, 0, n + 1, a, &x)) trace("no restricted token for the start (error %d)", GetLastError()); xfree(a); } } }
        xfree(u);
    }
    if (!du(x ? x : t, 2, &d)) { trace("no token for the start (error %d)", GetLastError()); d = 0; } if (x) CloseHandle(x); CloseHandle(t); return d;
}
static void create(CPU *c, int at)
{
#define AR(i) ARG(c, (i) + at)
#define P_(t, i) ((t*)h32(AR(i)))
    BOOL (WINAPI *asu)(HANDLE, const WCHAR*, WCHAR*, void*, void*, BOOL, DWORD, void*, const WCHAR*, STARTUPINFOW*, PROCESS_INFORMATION*) = 0;
    BOOL (WINAPI *cp)(const WCHAR*, WCHAR*, void*, void*, BOOL, DWORD, void*, const WCHAR*, STARTUPINFOW*, PROCESS_INFORMATION*) = k32("CreateProcessW");        /* (RetroExtender's: a 32-bit program is prepared first) */
    WCHAR *app = P_(WCHAR, 0), *cmd = P_(WCHAR, 1), *line = cmd, *exe, *full, *me, *fp, *own = 0; STARTUPINFOW si; PROCESS_INFORMATION pi; BOOL r; u64 *o = P_(u64, 9), *jl = 0; u8 *s = P_(u8, 8); void *env = P_(void, 6); DWORD e = 0;
    u32 i = 0, k, w64 = 0, single = 0, jobs = 0, rules[18], fl = (u32)AR(5) & ~0x80000u, asked = fl;
    if (!o || !s || (!app && !cmd)) { LE(ERROR_INVALID_PARAMETER); RET(0); return; } if (nochild || shr_alone()) { trace("this program may start no other"); LE(ERROR_ACCESS_DENIED); RET(0); return; }
    if (at && !(asu = (void*)GetProcAddress(LoadLibraryA("ADVAPI32.DLL"), "CreateProcessAsUserW"))) { no(c, "CreateProcessAsUserW"); return; }
    xset(rules, 0, sizeof rules); xset(&si, 0, sizeof si); str_to32("cpppddddddddwwpppp", s, (u8*)&si); si.cb = sizeof si;
    if (((u32)AR(5) & 0x80000u) && *(u32*)s == 112 && *(u64*)(s + 104)) {       /* the list of attributes (KERNEL32's PTL) */
        u32 *l = (u32*)h32(*(u64*)(s + 104)), q; if (l[0] != 0x4C415450) { LE(ERROR_INVALID_PARAMETER); RET(0); return; }
        for (q = 0; q < l[1]; q++) {
            u32 *a = l + 4 + 6 * q, z = a[2] / 8, bad = 0; u64 *hs = (u64*)h32(*(u64*)(a + 4));
            if (a[0] == 0x20002) {                              /* handles.  Windows before Vista cannot choose: every handle marked for it is inherited, those of the list among them */
                DWORD hf; BOOL (WINAPI *info)(HANDLE, DWORD*) = k32("GetHandleInformation"); for (k = 0; k < z; k++) if (info && info((HANDLE)h32(hs[k]), &hf) && !(hf & HANDLE_FLAG_INHERIT)) bad++;
                trace("a list of %d handles to inherit (%d not marked): all marked ones are inherited", z, bad); if (bad) { LE(ERROR_INVALID_PARAMETER); RET(0); return; } }
            else if (a[0] == 0x2000D) { jobs = z; jl = hs; }
            else if (a[0] == 0x2000E) { single = *(u32*)hs & 1; rules[13] = single; }
            else if (a[0] == 0x20007) { if (mit_words(hs, z, rules)) { LE(ERROR_INVALID_PARAMETER); RET(0); return; } }     /* protections (r64mit.c) */
            else if (a[0] == 0x2001A) rules[17] |= *(u32*)hs & 1 ? 4 : 0;
        }
    }
    exe = xalloc(6 * MAX_PATH); if (!exe) { LE(ERROR_NOT_ENOUGH_MEMORY); RET(0); return; } full = exe + MAX_PATH; me = full + MAX_PATH; exe[0] = 0;
    if (app) { if (wlen(app) < MAX_PATH) xcpy(exe, app, 2 * wlen(app) + 2); }
    else { WCHAR *p = cmd; if (*p == '"') { for (p++; *p && *p != '"' && i < MAX_PATH - 5; ) exe[i++] = *p++; } else while (*p && *p != ' ' && *p != '\t' && i < MAX_PATH - 5) exe[i++] = *p++; exe[i] = 0; }
    if (!SearchPathW(0, exe, L".exe", MAX_PATH, full, &fp)) full[0] = 0;
    if (full[0] && (k = is64(full)) != 0) {
        u32 n = wlen(cmd ? cmd : full); w64 = 1; line = xalloc(2 * (n + 2 * MAX_PATH + 20)); if (!line) { xfree(exe); LE(ERROR_NOT_ENOUGH_MEMORY); RET(0); return; }
        MultiByteToWideChar(CP_ACP, 0, r64_dir, -1, me, MAX_PATH - 14); wcat(me, k == 3 ? L"REX64.EXE" : L"REX64W.EXE"); wcat(line, L"\""); wcat(line, me); wcat(line, L"\" ");
        if (cmd && !app) wcat(line, cmd); else { WCHAR *p = cmd; wcat(line, L"\""); wcat(line, full); wcat(line, L"\""); if (p) { if (*p == '"') { for (p++; *p && *p != '"'; p++) ; if (*p) p++; } else while (*p && *p != ' ') p++; wcat(line, p); } }
        app = 0; fl |= CREATE_SUSPENDED;
    } else own = !env || (fl & CREATE_UNICODE_ENVIRONMENT) ? env_x86(env) : 0;
    if (!w64 && (r64_ui & 0xff)) { trace("a 32-bit program would not have the limits of this job: refused"); if (own) xfree(own); xfree(exe); LE(ERROR_ACCESS_DENIED); RET(0); return; }
    if (own) { env = own; fl |= CREATE_UNICODE_ENVIRONMENT; } if (jobs) fl |= CREATE_SUSPENDED;
    if (at) { if (w64) { void *q = adv("CreateProcessAsUserW"); if (q) asu = q; } r = asu((HANDLE)A32(0), app, line, 0, 0, (u32)AR(4), fl, env, P_(WCHAR, 7), &si, &pi);
        /* a copy of the own token with a lower level: Windows Vista and later take it, before them it needs a right that nobody has.  The kernel sees no difference to the own one */
        if (!r && GetLastError() == ERROR_PRIVILEGE_NOT_HELD && same_rights((HANDLE)A32(0))) r = cp(app, line, 0, 0, (u32)AR(4), fl, env, P_(WCHAR, 7), &si, &pi); }
    else r = cp(app, line, 0, 0, (u32)AR(4), fl, env, P_(WCHAR, 7), &si, &pi);
    if (!r) e = GetLastError(); trace("CreateProcess%s(%S) = %d, error %d", at ? "AsUser" : "", line ? line : app, r, e);
    if (r && w64 && (r64_ui & 0xff)) shr_ui(pi.hProcess, r64_ui);        /* (in the same job) */
    if (r && w64) { shr_give(pi.hProcess); if (at && tok_isgone((HANDLE)A32(0))) rules[17] |= 8; shr_rules(pi.hProcess, at ? il_token((HANDLE)A32(0)) : il_self(), rules); if (single) shr_nochild(pi.hProcess); }
    for (k = 0; r && k < jobs; k++) {                           /* before it does anything */
        HANDLE j = (HANDLE)h32(jl[k]); if (w64 && job_kills(j)) shr_with(pi.hProcess);
        if (!job_into(j, pi.hProcess)) { e = GetLastError(); trace("not put into its job (error %d)", e); TerminateProcess(pi.hProcess, 1); CloseHandle(pi.hProcess); CloseHandle(pi.hThread); r = 0; } }
    if (r && w64 && (at || (asked & CREATE_SUSPENDED))) {
        HANDLE t = at ? mine((HANDLE)A32(0)) : 0; int ok = shr_until(pi.hProcess, pi.hThread, t); if (t) CloseHandle(t);
        if (!ok) { DWORD x = 0; GetExitCodeProcess(pi.hProcess, &x); trace("the program did not come to its start (exit code %x)", x); TerminateProcess(pi.hProcess, 1); CloseHandle(pi.hProcess); CloseHandle(pi.hThread); r = 0; e = ERROR_ACCESS_DENIED; } }
    if (r && (fl & CREATE_SUSPENDED) && !(asked & CREATE_SUSPENDED)) ResumeThread(pi.hThread);
    if (r) { o[0] = (u32)pi.hProcess; o[1] = (u32)pi.hThread; ((u32*)o)[4] = (r64_ver() >> 31) && (pi.dwProcessId >> 31) ? rexpid_flip(pi.dwProcessId) : pi.dwProcessId; ((u32*)o)[5] = pi.dwThreadId; } else LE(e);
    if (own) xfree(own); if (line != cmd) xfree(line); xfree(exe); RET(r); if (r && at) trace_after();
}
SYS(CreateProcessW) { create(c, 0); }
SYS(CreateProcessAsUserW) { create(c, 1); }
