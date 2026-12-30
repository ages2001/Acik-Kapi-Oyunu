/*
 * RetroExtender - REX64.EXE: images that several x64 programs have in common.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 *
 * 32-bit Windows maps no x64 image, so its file is read and relocated by the
 * loader (r64ldr.c).  As private memory that costs its whole size from the
 * paging file for every process: Firefox's XUL.DLL 182 MB, eight times
 * (measured on Windows 2000: 202 MB for each process; with 1.1 GB in all the
 * memory was used up).  Here the image is read into a section instead.  Its
 * read-only parts are mapped from it, 64 KB at a time (the step in which
 * Windows places memory), the pieces with data that is written are private.
 *
 * The section has no name, so no other program can put something into it or
 * find it: a program that starts another x64 program hands it over, with the
 * address at which the image was relocated.  There the new one maps it; if
 * the address is taken, it reads the file as ever.
 *
 * A page of such an image that becomes writable (VirtualProtect, the import
 * table) is copied at once, before anybody writes: Windows would do it at the
 * first write from either side, and the other side (REX64.SYS's tables) would
 * go on reading the old page.
 */
#include "r64.h"

#define W16(p) (*(const u16*)(p))
#define W32(p) (*(const u32*)(p))
typedef struct { u32 sec, base, size, fsize, ftlo, fthi, key; } SHI;     /* one image; sec: this process' handle */
typedef struct { u32 magic, n; SHI e[96]; } DIRY;                /* what a new program is given */
#define MAGIC 0x34365253
/* The program that starts this one writes into it: dir, the images; ready, go: "stop when the image is there" (CreateProcess with CREATE_SUSPENDED);
   parent: end with it (a job that ends with its last handle, on Windows 2000);
   nochild: it may start no other program.  build and peb are this program's own */
typedef struct { u32 magic, build, dir, ready, go, parent, peb, nochild; } SHARE;
volatile u32 r64_held = 0;                                      /* waits at its start (CREATE_SUSPENDED): what is set now is still in time */
volatile u32 r64_aslr = 0;                                     /* how far images are moved (r64mit.c): the same in programs that start each other, or nothing could be in common */
volatile SHARE r64_share = { MAGIC, 0, 0, 0, 0, 0, 0, 0 };
volatile u32 r64_il = IL_MEDIUM, r64_mit[18];                    /* its level and protections: read by others, written by the one that starts it */
static SHI shi[96]; static int nshi; static CRITICAL_SECTION cs; static int have = -1;
static LONG (__stdcall *mk)(HANDLE*, u32, void*, u64*, u32, u32, HANDLE), (__stdcall *mp)(HANDLE, HANDLE, void**, u32, u32, u64*, u32*, u32, u32, u32), (__stdcall *um)(HANDLE, void*);

static int usable(void)
{
    if (have < 0) {
        HMODULE n = GetModuleHandleA("NTDLL.DLL"); char v[4]; InitializeCriticalSection(&cs); have = 0;
        if (r64_ver() >> 31 || (GetEnvironmentVariableA("REX64_SHARE", v, 4) && v[0] == '0')) return 0;          /* Windows 9x; REX64_SHARE=0: to compare */
        mk = (void*)GetProcAddress(n, "NtCreateSection"); mp = (void*)GetProcAddress(n, "NtMapViewOfSection"); um = (void*)GetProcAddress(n, "NtUnmapViewOfSection"); have = mk && mp && um;
    }
    return have;
}
static u32 view(u32 sec, u32 at, u32 off, u32 n, u32 prot) { void *p = (void*)at; u64 o = off; u32 z = n; LONG r = mp((HANDLE)sec, (HANDLE)-1, &p, 0, 0, &o, &z, 2, 0, prot); return r < 0 ? 0 : (u32)p; }
static u32 key_of(const WCHAR *p) { u32 h = 2166136261u; for (; *p; p++) h = (h ^ (*p >= 'a' && *p <= 'z' ? *p - 32 : *p)) * 16777619u; return h; }
/* is something in these 64 KB written to? */
static int written(const u8 *hd, u32 at)
{
    const u8 *s = hd + W32(hd + 0x3C); int n = W16(s + 6); s += 24 + W16(s + 20);
    for (; n--; s += 40) { u32 va = W32(s + 12), v = W32(s + 8); if (v < W32(s + 16)) v = W32(s + 16); if ((W32(s + 36) & 0x80000000u) && va < at + 0x10000 && va + v > at) return 1; }
    return 0;
}
/* the image of the section, in pieces, at its address.  hd: the head of the file */
static int pieces(u32 sec, u32 base, u32 size, const u8 *hd)
{
    u32 a, z, t; int w;
    for (a = 0; a < size; a = z) {
        w = written(hd, a); for (z = a + 0x10000; z < size && written(hd, z) == w; z += 0x10000) ; if (z > size) z = size;
        if (!w) { if (!view(sec, base + a, a, z - a, PAGE_EXECUTE_READ)) break; }
        else { if (!VirtualAlloc((void*)(base + a), z - a, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE)) break;
            if (!(t = view(sec, 0, a, z - a, PAGE_READONLY))) { VirtualFree((void*)(base + a), 0, MEM_RELEASE); break; } xcpy((void*)(base + a), (void*)t, z - a); um((HANDLE)-1, (void*)t); }
    }
    if (a >= size) return 1;
    for (z = 0; z < a; ) { MEMORY_BASIC_INFORMATION m; if (!VirtualQuery((void*)(base + z), &m, sizeof m)) break; if (m.Type == MEM_MAPPED) { u32 e = z; do e += 0x10000; while (e < a && !written(hd, e)); um((HANDLE)-1, (void*)(base + z)); z = e; } else { u32 e = z; do e += 0x10000; while (e < a && written(hd, e)); VirtualFree((void*)(base + z), 0, MEM_RELEASE); z = e; } }
    return 0;
}
static int about(HANDLE f, const WCHAR *path, SHI *e) { FILETIME t; e->fsize = GetFileSize(f, 0); if (!GetFileTime(f, 0, 0, &t)) return 0; e->ftlo = t.dwLowDateTime; e->fthi = t.dwHighDateTime; e->key = key_of(path); return 1; }

/* the program that started this one has it: its address, or 0 */
u32 shr_find(const WCHAR *path, HANDLE f, const u8 *hd, u32 size)
{
    SHI x; int i; u32 r = 0; if (!usable() || !nshi || !about(f, path, &x)) return 0;
    EnterCriticalSection(&cs);
    for (i = 0; i < nshi && !r; i++) if (shi[i].key == x.key && shi[i].fsize == x.fsize && shi[i].ftlo == x.ftlo && shi[i].fthi == x.fthi && shi[i].size == size) { if (pieces(shi[i].sec, shi[i].base, size, hd)) r = shi[i].base; else trace("%S: %x is taken here, it is read from the file", path, shi[i].base); }
    LeaveCriticalSection(&cs); return r;
}
/* a section for an image, mapped for writing where the loader wants it: *at is a reserved place.  0: no, *at is as it was */
u32 shr_new(void **at, u32 size)
{
    HANDLE s = 0; u64 z = size; u32 v; if (!usable() || size < 0x40000 || nshi >= 96) return 0;
    if (mk(&s, SECTION_ALL_ACCESS, 0, &z, PAGE_EXECUTE_READWRITE, SEC_COMMIT, 0) < 0) return 0;
    VirtualFree(*at, 0, MEM_RELEASE); v = view((u32)s, (u32)*at, 0, size, PAGE_EXECUTE_READWRITE); if (v) return (u32)s;
    CloseHandle(s); if (!VirtualAlloc(*at, size, MEM_RESERVE, PAGE_EXECUTE_READWRITE)) *at = r64_high(size, MEM_RESERVE, PAGE_EXECUTE_READWRITE); return 0;
}
/* it is read and relocated: from now on in pieces, and for the programs this one starts */
int shr_done(u32 sec, u32 base, u32 size, const WCHAR *path, HANDLE f, const u8 *hd)
{
    SHI x; int ok; xset(&x, 0, sizeof x); ok = about(f, path, &x); um((HANDLE)-1, (void*)base);
    if (ok && pieces(sec, base, size, hd)) { x.sec = sec; x.base = base; x.size = size; EnterCriticalSection(&cs); if (nshi < 96) shi[nshi++] = x; LeaveCriticalSection(&cs); return 1; }
    if (!view(sec, base, 0, size, PAGE_EXECUTE_READWRITE)) die("no memory for %S", path);        /* (as one piece, for this process alone) */
    return 0;
}
void shr_drop(u32 sec, u32 base) { um((HANDLE)-1, (void*)base); CloseHandle((HANDLE)sec); }

static BOOL protect(void *at, u32 n, u32 pr, DWORD *was);
/* VirtualProtect for all memory of the program.  An image may be several pieces here, and what becomes writable is copied */
BOOL shr_protect(void *at, u32 n, u32 pr, DWORD *was)
{
    BOOL ok = protect(at, n, pr, was); __sync_fetch_and_add(&r64_xgen, 1); return ok;
}
/* "copied when written" is for images and views of files.  An x64 image that lies in private memory here has its own copy already */
static u32 plain(u32 pr) { return (pr & 0xff) == PAGE_WRITECOPY ? (pr & ~0xffu) | PAGE_READWRITE : (pr & 0xff) == PAGE_EXECUTE_WRITECOPY ? (pr & ~0xffu) | PAGE_EXECUTE_READWRITE : pr; }
/* Windows XP refuses "may run and is copied when written" for a view that may run (measured: C000004E; 2000 takes it), but not "is copied when
 * written".  That such a page may run is then kept here: 32-bit Windows never runs it, only REX64.SYS and the interpreter ask */
static struct { u32 lo, hi; } xr[256]; static volatile u32 nxr;
int shr_runs(u32 a) { u32 i, n = nxr; for (i = 0; i < n; i++) if (a >= xr[i].lo && a < xr[i].hi) return 1; return 0; }
static void runs(u32 lo, u32 hi, int yes)
{
    u32 i; EnterCriticalSection(&cs);
    for (i = 0; i < nxr; i++) if (xr[i].lo < hi && xr[i].hi > lo) { u32 a = xr[i].lo, z = xr[i].hi; if (yes && a <= lo && z >= hi) { yes = 0; continue; } if (yes) continue; xr[i].hi = a < lo ? lo : 0; if (a >= lo) xr[i].lo = 0; if (z > hi && nxr < 256) { if (a >= lo) { xr[i].lo = hi; xr[i].hi = z; } else { xr[nxr].lo = hi; xr[nxr].hi = z; nxr++; } } }
    if (yes) { for (i = 0; i < nxr && xr[i].hi; i++) ; if (i < 256) { xr[i].hi = hi; xr[i].lo = lo; if (i == nxr) nxr++; } else trace("%x: too many pages of images that are written and run", lo); }
    LeaveCriticalSection(&cs);
}
static BOOL protect(void *at, u32 n, u32 pr, DWORD *was)
{
    MOD *m; u32 a = (u32)at & ~0xfffu, e = ((u32)at + n + 0xfff) & ~0xfffu, z, k; int first = 1; MEMORY_BASIC_INFORMATION q; DWORD o, p;
    for (m = r64_mods; m && !(m->shared && a >= m->host && a < m->host + m->size); m = m->next) ;
    if (!m) { MEMORY_BASIC_INFORMATION b; if (plain(pr) != pr && VirtualQuery(at, &b, sizeof b) && b.Type == MEM_PRIVATE) pr = plain(pr); return VirtualProtect(at, n, pr, was); }
    pr = plain(pr);
    if (e > ((m->host + m->size + 0xfff) & ~0xfffu)) { SetLastError(ERROR_INVALID_ADDRESS); return 0; }
    for (; a < e; a = z) {
        if (!VirtualQuery((void*)a, &q, sizeof q)) return 0; z = (u32)q.BaseAddress + q.RegionSize; if (z > e) z = e;
        p = pr; if (q.Type == MEM_MAPPED) { if ((pr & 0xff) == PAGE_READWRITE) p = (pr & ~0xffu) | PAGE_WRITECOPY; else if ((pr & 0xff) == PAGE_EXECUTE_READWRITE) p = (pr & ~0xffu) | PAGE_EXECUTE_WRITECOPY; }
        if (!VirtualProtect((void*)a, z - a, p, &o)) {
            if (q.Type != MEM_MAPPED || (p & 0xff) != PAGE_EXECUTE_WRITECOPY || !VirtualProtect((void*)a, z - a, (p & ~0xffu) | PAGE_WRITECOPY, &o)) return 0; runs(a, z, 1); if ((o & 0xff) == PAGE_READWRITE || (o & 0xff) == PAGE_WRITECOPY) o = (o & ~0xffu) | (first && was && shr_runs(a) ? PAGE_EXECUTE_READWRITE : o & 0xff);
        } else if (nxr) runs(a, z, 0);
        if (p != pr && !(p & PAGE_GUARD)) { for (k = a; k < z; k += 0x1000) __asm__ __volatile__("lock; orb $0,(%0)" : : "r"(k) : "memory"); drv_forget(a, z - a); }
        if (first && was) { k = o & 0xff; *was = k == PAGE_WRITECOPY ? (o & ~0xffu) | PAGE_READWRITE : k == PAGE_EXECUTE_WRITECOPY ? (o & ~0xffu) | PAGE_EXECUTE_READWRITE : o; } first = 0;
    }
    return 1;
}
int shr_writable(void *at, u32 n) { MEMORY_BASIC_INFORMATION q; DWORD o; if (n && VirtualQuery(at, &q, sizeof q) && !((q.Protect & 0x44) && (u32)at + n <= (u32)q.BaseAddress + q.RegionSize)) { if (!shr_protect(at, n, PAGE_EXECUTE_READWRITE, &o)) { trace("%x + %x cannot be made writable: error %d (piece %x + %x, protection %x, kind %x)", at, n, GetLastError(), q.BaseAddress, q.RegionSize, q.Protect, q.Type); return 0; } } return 1; }

/* ---- from one program to the next ---- */
void shr_give(HANDLE child)                                     /* it is suspended and has done nothing yet */
{
    HANDLE me = GetCurrentProcess(), s = 0, h; DIRY *d; u64 z = sizeof(DIRY); int i; SHARE r; DWORD k;
    if (!usable() || !nshi || !ReadProcessMemory(child, (void*)&r64_share, &r, sizeof r, &k) || k != sizeof r || r.magic != MAGIC || r.build != 0) return;
    if (mk(&s, SECTION_ALL_ACCESS, 0, &z, PAGE_READWRITE, SEC_COMMIT, 0) < 0) return; d = (DIRY*)view((u32)s, 0, 0, sizeof *d, PAGE_READWRITE); if (!d) { CloseHandle(s); return; }
    EnterCriticalSection(&cs); d->magic = r64_build;
    for (i = 0; i < nshi; i++) if (DuplicateHandle(me, (HANDLE)shi[i].sec, child, &h, SECTION_QUERY | SECTION_MAP_READ | SECTION_MAP_EXECUTE, 0, 0)) { d->e[d->n] = shi[i]; d->e[d->n++].sec = (u32)h; }
    LeaveCriticalSection(&cs); i = d->n; um((HANDLE)-1, d);
    if (DuplicateHandle(me, s, child, &h, SECTION_QUERY | SECTION_MAP_READ, 0, 0)) { r.dir = (u32)h; if (!WriteProcessMemory(child, (void*)&r64_share.dir, &r.dir, 4, &k)) trace("the images are not handed over (error %d)", GetLastError()); else trace("%d images handed over", i); }
    CloseHandle(s);
}
void shr_take(void)                                             /* at the start of this program */
{
    DIRY *d; u32 s = r64_share.dir; int i; if (!s || !usable()) return;
    if ((d = (DIRY*)view(s, 0, 0, sizeof *d, PAGE_READONLY)) != 0) { if (d->magic == r64_build) for (i = 0; i < (int)d->n && i < 96; i++) shi[nshi++] = d->e[i]; um((HANDLE)-1, d); }
    CloseHandle((HANDLE)s); r64_share.dir = 0; trace("%d images from the program that started this one", nshi);
}

/* ---- a suspended x64 program ----
 * On 64-bit Windows a program that was started with CREATE_SUSPENDED has its image, NTDLL and its process block already, and who started it
 * may write into them (the sandbox of Chromium and Firefox puts its data there and changes NTDLL's functions).  Here they come only when
 * REX64.EXE has worked for a while: so it runs until they are there, tells so, and is suspended then. */
static DWORD WINAPI with_parent(void *p) { WaitForSingleObject((HANDLE)p, INFINITE); TerminateProcess(GetCurrentProcess(), 0); return 0; }
void shr_start(u32 peb)                                         /* in the new program: its image is mapped, nothing of it has run */
{
    HANDLE a = (HANDLE)r64_share.ready, b = (HANDLE)r64_share.go; DWORD id; r64_share.peb = peb; r64_share.build = r64_build; if (r64_share.nochild) sbx_nochild();
    if (r64_share.parent) { CloseHandle(CreateThread(0, 0x10000, with_parent, (void*)r64_share.parent, 0, &id)); r64_share.parent = 0; }
    if (!a) return; r64_share.ready = r64_share.go = 0; trace("waiting for the program that started this one"); r64_held = 1; SetEvent(a); WaitForSingleObject(b, INFINITE); r64_held = 0; CloseHandle(a); CloseHandle(b); mit_ui(); trace("goes on");
}
/* in the one that starts it: until then.  tok: what the first thread shall be allowed meanwhile (0: what the process is).  0: it has ended */
int shr_until(HANDLE process, HANDLE thread, HANDLE tok)
{
    HANDLE me = GetCurrentProcess(), w[2], b, x, y; SHARE r; DWORD k; int ok = 0; BOOL (WINAPI *st)(HANDLE*, HANDLE) = (void*)GetProcAddress(LoadLibraryA("ADVAPI32.DLL"), "SetThreadToken");
    w[0] = CreateEventA(0, 1, 0, 0); w[1] = process; b = CreateEventA(0, 1, 0, 0);
    if (w[0] && b && ReadProcessMemory(process, (void*)&r64_share, &r, sizeof r, &k) && r.magic == MAGIC && !r.build && DuplicateHandle(me, w[0], process, &x, 0, 0, DUPLICATE_SAME_ACCESS) && DuplicateHandle(me, b, process, &y, 0, 0, DUPLICATE_SAME_ACCESS)) {
        u32 v[2]; v[0] = (u32)x; v[1] = (u32)y; if (tok && st && !st(&thread, tok)) trace("the first thread keeps the rights of its process (error %d)", GetLastError());
        if (WriteProcessMemory(process, (void*)&r64_share.ready, v, 8, &k)) { ResumeThread(thread); ok = WaitForMultipleObjects(2, w, 0, 120000) == WAIT_OBJECT_0; if (ok) { SuspendThread(thread); SetEvent(b); } }
        if (tok && st) st(&thread, 0);
    }
    if (w[0]) CloseHandle(w[0]); if (b) CloseHandle(b); return ok;
}
/* it may start no other program, from now on: it looks here each time (it may have begun long ago).  0: it is no x64 program, nothing was done */
int shr_nochild(HANDLE process) { u32 v = 1; DWORD k = 0; SHARE r; return ReadProcessMemory(process, (void*)&r64_share, &r, sizeof r, &k) && r.magic == MAGIC && WriteProcessMemory(process, (void*)&r64_share.nochild, &v, 4, &k) && k == 4; }
int shr_alone(void) { return r64_share.nochild != 0; }
volatile u32 *const r64_alone = (volatile u32*)&r64_share.nochild;
void shr_with(HANDLE process) { HANDLE h; DWORD k; SHARE r; if (ReadProcessMemory(process, (void*)&r64_share, &r, sizeof r, &k) && r.magic == MAGIC && !r.build && DuplicateHandle(GetCurrentProcess(), GetCurrentProcess(), process, &h, SYNCHRONIZE, 0, 0)) WriteProcessMemory(process, (void*)&r64_share.parent, &h, 4, &k); }
/* the 64-bit process block of another x64 program, 0: it is none (or its REX64.EXE another one) */
u64 shr_peb(HANDLE process) { SHARE r; DWORD k; return ReadProcessMemory(process, (void*)&r64_share, &r, sizeof r, &k) && k == sizeof r && r.magic == MAGIC && r.build == r64_build ? r.peb : 0; }

/* ---- the memory of another x64 program: its images are views there as well, and to make those writable would change them for everybody ---- */
static BOOL (WINAPI *vpx)(HANDLE, void*, u32, u32, DWORD*); static DWORD (WINAPI *vqx)(HANDLE, void*, MEMORY_BASIC_INFORMATION*, u32);
static int ex(void) { if (!vpx) { vqx = (void*)k32("VirtualQueryEx"); vpx = (void*)k32("VirtualProtectEx"); } return vpx && vqx; }
/* without asking for "run and write" first, as KERNEL32's WriteProcessMemory of XP does: refused there for a view */
static BOOL poke(HANDLE h, u32 at, const void *s, u32 n, DWORD *k)
{
    static LONG (WINAPI *f)(HANDLE, void*, const void*, u32, u32*); u32 d = 0; LONG r; if (!f) f = (void*)GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "NtWriteVirtualMemory");
    if (!f || (r64_ver() >> 31)) return WriteProcessMemory(h, (void*)at, s, n, k); r = f(h, (void*)at, s, n, &d); if (k) *k = d; if (r < 0) SetLastError(ERROR_NOACCESS); return r >= 0;
}
/* the other program's own list of image pages that are written and run (runs()): it waits at its start, or is asked to change by its parent */
static void runs_in(HANDLE h, u32 lo, u32 hi) { u32 i, v[2]; DWORD k; if (!ReadProcessMemory(h, (void*)&nxr, &i, 4, &k) || i >= 256) return; v[0] = lo; v[1] = hi; if (poke(h, (u32)&xr[i], v, 8, &k)) { i++; poke(h, (u32)&nxr, &i, 4, &k); } }
BOOL shr_protect_in(HANDLE h, void *at, u32 n, u32 pr, DWORD *was)
{
    u32 a = (u32)at & ~0xfffu, e = ((u32)at + n + 0xfff) & ~0xfffu, z; MEMORY_BASIC_INFORMATION q; DWORD o, p, k; int first = 1; u8 v; if (!ex()) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return 0; }
    if (!shr_peb(h)) return vpx(h, at, n, pr, was); pr = plain(pr);
    for (; a < e; a = z) {
        if (!vqx(h, (void*)a, &q, sizeof q)) return 0; z = (u32)q.BaseAddress + q.RegionSize; if (z > e) z = e; p = pr;
        if (q.Type == MEM_MAPPED && (q.Protect & 0x32) && (pr & 0x44)) p = pr & 4 ? PAGE_WRITECOPY : PAGE_EXECUTE_WRITECOPY;
        if (!vpx(h, (void*)a, z - a, p, &o)) { if (q.Type != MEM_MAPPED || !(pr & 0x40) || !vpx(h, (void*)a, z - a, PAGE_WRITECOPY, &o)) return 0; p = PAGE_WRITECOPY; runs_in(h, a, z); }
        if (p != pr) for (; a < z; a += 0x1000) if (ReadProcessMemory(h, (void*)a, &v, 1, &k)) poke(h, a, &v, 1, &k);
        if (first && was) *was = o == PAGE_WRITECOPY ? PAGE_READWRITE : o == PAGE_EXECUTE_WRITECOPY ? PAGE_EXECUTE_READWRITE : o; first = 0;
    }
    return 1;
}
BOOL shr_write(HANDLE h, u32 at, const void *s, u32 n, u32 *done)
{
    MEMORY_BASIC_INFORMATION q; DWORD o, x, k = 0; BOOL r; int ro; q.Type = 0; ro = ex() && shr_peb(h) && vqx(h, (void*)at, &q, sizeof q) && q.Type == MEM_MAPPED && (q.Protect & 0x32);
    if (ro && !shr_protect_in(h, (void*)at, n, PAGE_EXECUTE_READWRITE, &o)) return 0; r = ro || (q.Type == MEM_MAPPED && ex() && shr_peb(h)) ? poke(h, at, s, n, &k) : WriteProcessMemory(h, (void*)at, s, n, &k); if (ro) { DWORD e = GetLastError(); shr_protect_in(h, (void*)at, n, o, &x); SetLastError(e); } if (done) *done = k; return r;
}

/* ---- level and protections: of another x64 program, and for a new one ---- */
static int ours(HANDLE h) { SHARE r; DWORD k; return ReadProcessMemory(h, (void*)&r64_share, &r, sizeof r, &k) && r.magic == MAGIC && (r.build == r64_build || !r.build); }      /* (0: it has just been started; its rules are there already) */
int shr_mit_of(HANDLE h, u32 *out) { DWORD k; return ours(h) && ReadProcessMemory(h, (void*)r64_mit, out, sizeof r64_mit, &k) && k == sizeof r64_mit; }
u32 shr_il_of(HANDLE h) { u32 v; DWORD k; return ours(h) && ReadProcessMemory(h, (void*)&r64_il, &v, 4, &k) && k == 4 ? v : IL_MEDIUM; }
volatile u32 r64_ui = 0;                                        /* limits on the user interface, from the program that made the job (rexuilim.h) */
int shr_ui(HANDLE child, u32 f) { SHARE r; DWORD k; u32 o; if (!ReadProcessMemory(child, (void*)&r64_share, &r, sizeof r, &k) || k != sizeof r || r.magic != MAGIC) return 0; if (r.build && (r.build != r64_build || !ReadProcessMemory(child, (void*)&r64_held, &o, 4, &k) || !o)) return 0; if (!ReadProcessMemory(child, (void*)&r64_ui, &o, 4, &k)) return 0; f |= o; return WriteProcessMemory(child, (void*)&r64_ui, &f, 4, &k); }
void shr_rules(HANDLE child, u32 il, const u32 *mit) { SHARE r; DWORD k; if (!ReadProcessMemory(child, (void*)&r64_share, &r, sizeof r, &k) || r.magic != MAGIC || r.build) return; WriteProcessMemory(child, (void*)&r64_il, &il, 4, &k); { u32 a = r64_aslr; WriteProcessMemory(child, (void*)&r64_aslr, &a, 4, &k); } if (mit) WriteProcessMemory(child, (void*)r64_mit, mit, sizeof r64_mit, &k); }
