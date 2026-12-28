/*
 * shimapi29.c - REXSHIM batch 29: Toolhelp (process, thread, module and heap lists) and PSAPI
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * CreateToolhelp32Snapshot and the First / Next functions come from Windows
 * 95; Windows 2000 was the first NT to have them.  NT 3.1, 3.5x and 4.0 have
 * none - and programs take them for granted (Firefox's about:support stayed
 * empty: its process list wants Thread32First).
 *
 * Where KERNEL32 has the functions they are used (the *W forms, which
 * Windows 9x lacks, are converted from its ANSI ones).  Where it has not,
 * the lists are made here:
 *
 *   processes, threads   ntdll's NtQuerySystemInformation, class 5.  The
 *       record layout is not documented for the old versions; it was read
 *       with src/test/tltest.c on Windows NT 3.1 (build 528) and is the one
 *       known from NT 4.0: thread count +04h, image name (UNICODE_STRING)
 *       +38h, base priority +40h, process id +44h, parent id +48h, then
 *       +88h one 40h-byte record per thread (owner +20h, thread id +24h,
 *       base priority +2Ch).  Before a list is built the layout is checked
 *       against this process (its id, its calling thread); if that fails,
 *       the snapshot fails with ERROR_CALL_NOT_IMPLEMENTED instead of
 *       returning numbers from the wrong places.
 *       Windows NT 3.1 does not record a process's parent (+48h is 0 there
 *       for every process): th32ParentProcessID comes from RetroExtender's
 *       own list (rexppid.h), and is 0 for a process it did not start.
 *   modules   the image mappings of the process (VirtualQueryEx) with the
 *       size from each PE header.  Names: GetModuleFileName for the calling
 *       process; for another process the loader's module list is read from
 *       its memory, with the entry layout confirmed on this process first -
 *       otherwise the name stored in the image's export directory, or the
 *       process's image name for its program, and no path.
 *   heaps     of the calling process only (another process's heaps cannot
 *       be walked from outside): the default heap and, where the system has
 *       GetProcessHeaps (NT 3.5 and later), the others; blocks with HeapWalk.
 *
 * As on Windows 2000 and later, a snapshot is a section object: its handle
 * is closed with CloseHandle, and the position of each First / Next walk is
 * kept inside it.
 *
 * PSAPI.  PSAPI.DLL is part of Windows 2000 and later (for NT 4.0 it was a
 * separate download; Windows 9x and NT 3.x never had one), and Windows 7's
 * KERNEL32 exports the same functions as K32*.  Firefox's about:support
 * stayed empty on NT 3.1 because K32GetProcessMemoryInfo failed.  Where the
 * system has no PSAPI.DLL the functions are answered here (rexps_*, called
 * by the K32* / PSAPI exports in shimapi6.c and others):
 *   EnumProcesses, EnumProcessModules(Ex), GetModuleFileNameEx,
 *   GetModuleBaseName, GetModuleInformation, GetProcessImageFileName,
 *   GetMappedFileName    from the lists above (the system's own Toolhelp
 *       on Windows 9x);
 *   GetProcessMemoryInfo  Windows NT: the process's VM counters
 *       (NtQueryInformationProcess class 3, else the same numbers from the
 *       process list record, +58h ... +84h as measured on NT 3.1).
 *       Windows 9x keeps no such counters: the committed pages of the
 *       process's address space are counted (VirtualQueryEx) and given as
 *       working set and pagefile usage; fault and pool counts are 0;
 *   EmptyWorkingSet       SetProcessWorkingSetSize(-1, -1) where it exists.
 * NtQuerySystemInformation, class 5 (the process list itself).  Programs
 * for Windows 7 read it in the layout Windows 2000 introduced (B8h-byte
 * process header: six I/O counters were added before the thread records).
 * On NT 3.1 ... 4.0 the system's answer has the 88h-byte header, so such a
 * program finds no thread where it looks (Firefox's process list had none);
 * Windows 9x has no such call at all.  On those systems the import is bound
 * to rex_NtQuerySystemInformation, which gives class 5 in the newer layout:
 * converted from the system's records on NT (the fields NT 3.x / 4.0 do not
 * have are 0), built from the system's Toolhelp lists on Windows 9x (ids,
 * thread counts, parents, base priorities, names; times and memory counters
 * are 0 there).  Every other class goes to the system unchanged.
 *
 * Limits: on Windows 9x a process handle other than the calling process's
 * cannot be turned into a process id here, so the functions fail for it with
 * ERROR_NOT_SUPPORTED.  Device driver lists, page file lists and working-set
 * watches are not implemented (they stay "not available").
 */
#include <windows.h>
#include <string.h>
#include <stddef.h>
#include "rex.h"
#include "shimhost.h"
#include "rexpid.h"
#include "rexppid.h"

#define REXAPI

#define TH_MAGIC      0x54584552UL        /* 'REXT' */
#define TH_PROCESS    0x00000002UL
#define TH_THREAD     0x00000004UL
#define TH_MODULE     0x00000008UL
#define TH_HEAPLIST   0x00000001UL

typedef struct { DWORD dwSize, cntUsage, th32ProcessID; ULONG_PTR th32DefaultHeapID; DWORD th32ModuleID,
                 cntThreads, th32ParentProcessID; LONG pcPriClassBase; DWORD dwFlags; char szExeFile[MAX_PATH]; } RX29_PEA;
typedef struct { DWORD dwSize, cntUsage, th32ProcessID; ULONG_PTR th32DefaultHeapID; DWORD th32ModuleID,
                 cntThreads, th32ParentProcessID; LONG pcPriClassBase; DWORD dwFlags; WCHAR szExeFile[MAX_PATH]; } RX29_PEW;
typedef struct { DWORD dwSize, cntUsage, th32ThreadID, th32OwnerProcessID; LONG tpBasePri, tpDeltaPri; DWORD dwFlags; } RX29_TE;
typedef struct { DWORD dwSize, th32ModuleID, th32ProcessID, GlblcntUsage, ProccntUsage; BYTE *modBaseAddr;
                 DWORD modBaseSize; HMODULE hModule; char szModule[256]; char szExePath[MAX_PATH]; } RX29_MEA;
typedef struct { DWORD dwSize, th32ModuleID, th32ProcessID, GlblcntUsage, ProccntUsage; BYTE *modBaseAddr;
                 DWORD modBaseSize; HMODULE hModule; WCHAR szModule[256]; WCHAR szExePath[MAX_PATH]; } RX29_MEW;
typedef struct { ULONG_PTR dwSize; DWORD th32ProcessID; ULONG_PTR th32HeapID; DWORD dwFlags; } RX29_HL;
typedef struct { ULONG_PTR dwSize; HANDLE hHandle; ULONG_PTR dwAddress, dwBlockSize; DWORD dwFlags, dwLockCount, dwResvd,
                 th32ProcessID; ULONG_PTR th32HeapID; } RX29_HE;

/* the snapshot: this header, then the four tables */
typedef struct { DWORD magic, flags, pid, nproc, nthr, nmod, nheap, oproc, othr, omod, oheap, cproc, cthr, cmod, cheap; } RX29_HDR;

static FARPROC k32_29(const char *name)
{
    HMODULE k = GetModuleHandleA("KERNEL32.DLL");
    FARPROC f;
    /* Windows 9x has none of the *W forms; REXUNI's, which the lookup would give, ask here again and again
     * (Java 8's JAVAWS.EXE on 98: the stack ended) */
    if ((GetVersion() & 0x80000000UL) && name[lstrlenA(name) - 1] == 'W') return NULL;
    f = k ? GetProcAddress(k, name) : NULL;
    if (f && (GetVersion() & 0x80000000UL)) {            /* a "not implemented" stub of the 9x kernel */
        const BYTE *c = (const BYTE *)f;
        if (c[0] == 0x33 && c[1] == 0xC0 && c[2] == 0xB1 && c[4] == 0xE9) f = NULL;
    }
    return f;
}
static FARPROC nt_29(const char *name)
{
    HMODULE n = GetModuleHandleA("NTDLL.DLL");
    return n ? GetProcAddress(n, name) : NULL;
}

/* ---- growing tables while a snapshot is collected ---------------------- */
typedef struct { BYTE *p; DWORD n, cap, size; } RX29_TAB;
static void *tab_add(RX29_TAB *t)
{
    if (t->n == t->cap) {
        DWORD nc = t->cap ? t->cap * 2 : 32; BYTE *q = (BYTE *)HeapAlloc(GetProcessHeap(), 0, nc * t->size);
        if (!q) return NULL;
        if (t->p) { memcpy(q, t->p, t->n * t->size); HeapFree(GetProcessHeap(), 0, t->p); }
        t->p = q; t->cap = nc;
    }
    memset(t->p + t->n * t->size, 0, t->size);
    return t->p + (t->n++) * t->size;
}
static void tab_free(RX29_TAB *t) { if (t->p) HeapFree(GetProcessHeap(), 0, t->p); t->p = NULL; }

/* ---- processes and threads ---------------------------------------------- */
#define SP_NTHREADS 0x04
#define SP_CREATED  0x20
#define SP_NAME     0x38
#define SP_BASEPRI  0x40
#define SP_PID      0x44
#define SP_PARENT   0x48
#define SP_THREADS  0x88
#define ST_SIZE     0x40
#define ST_OWNER    0x20
#define ST_TID      0x24
#define ST_BASEPRI  0x2C
#define RD(p, o)    (*(DWORD *)((BYTE *)(p) + (o)))

static BYTE *sysprocs(DWORD *len)        /* NtQuerySystemInformation(5); HeapFree the result */
{
    typedef LONG (WINAPI *NQSI)(ULONG, PVOID, ULONG, PULONG);
    NQSI q = (NQSI)nt_29("NtQuerySystemInformation");
    ULONG size = 0x8000, ret = 0; BYTE *buf; LONG st;
    if (!q) return NULL;
    for (;;) {
        buf = (BYTE *)HeapAlloc(GetProcessHeap(), 0, size);
        if (!buf) return NULL;
        ret = 0; st = q(5, buf, size, &ret);
        if (st >= 0) break;
        HeapFree(GetProcessHeap(), 0, buf);
        if (st != (LONG)0xC0000004L || size >= 0x1000000UL) return NULL;     /* STATUS_INFO_LENGTH_MISMATCH: larger */
        size *= 2;
    }
    if (!ret || ret > size) ret = size;
    *len = ret;
    return buf;
}
/* one record's length, 0 when the chain is broken */
static DWORD sp_len(const BYTE *buf, DWORD len, DWORD off)
{
    DWORD next;
    if (off + SP_THREADS > len) return 0;
    next = RD(buf + off, 0);
    if (!next) return len - off;
    if (next < SP_THREADS || off + next > len) return 0;
    return next;
}
/* is the layout the measured one?  This process must be in the list under
 * its id, with the calling thread among its thread records. */
static int sp_layout_ok(const BYTE *buf, DWORD len)
{
    DWORD off = 0, self = GetCurrentProcessId(), tid = GetCurrentThreadId();
    for (;;) {
        DWORD l = sp_len(buf, len, off), n, i;
        if (!l) return 0;
        if (RD(buf + off, SP_PID) == self) {
            n = RD(buf + off, SP_NTHREADS);
            if (!n || SP_THREADS + n * ST_SIZE > l) return 0;
            for (i = 0; i < n; i++) {
                const BYTE *t = buf + off + SP_THREADS + i * ST_SIZE;
                if (RD(t, ST_OWNER) != self) return 0;
                if (RD(t, ST_TID) == tid) return 1;
            }
            return 0;
        }
        if (!RD(buf + off, 0)) return 0;
        off += l;
    }
}
/* The number of the process "System" (0: not found).  It is given as the parent
 * where Windows NT 3.1 does not know one (rexppid.h): a service started by the
 * system, a program started by one without RetroExtender.  Later systems never
 * say 0 there, and Google's updater stops itself for it (a CHECK: "The exception
 * Breakpoint"), so its service did not start. */
DWORD rexsh_syspid(void)
{
    static DWORD pid; static int got; DWORD len = 0, off = 0, e0 = GetLastError(); BYTE *buf;
    if (got) return pid;
    buf = sysprocs(&len);
    if (buf && sp_layout_ok(buf, len)) for (;;) {
        DWORD l = sp_len(buf, len, off), next; const BYTE *e = buf + off;
        if (!l) break;
        if (RD(e, SP_PID)) { pid = RD(e, SP_PID); break; }                     /* the first one after the idle process */
        next = RD(e, 0); if (!next) break;
        off += next;
    }
    if (buf) HeapFree(GetProcessHeap(), 0, buf);
    got = 1; SetLastError(e0);
    return pid;
}

static int collect_procs(RX29_TAB *procs, RX29_TAB *thr, DWORD flags)
{
    DWORD len = 0, off = 0; BYTE *buf = sysprocs(&len);
    if (!buf) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return 0; }
    if (!sp_layout_ok(buf, len)) { HeapFree(GetProcessHeap(), 0, buf); SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return 0; }
    for (;;) {
        DWORD l = sp_len(buf, len, off), n, i; const BYTE *e = buf + off;
        if (!l) break;
        n = RD(e, SP_NTHREADS);
        if (SP_THREADS + n * ST_SIZE > l) n = (l - SP_THREADS) / ST_SIZE;
        if (flags & TH_PROCESS) {
            RX29_PEW *pe = (RX29_PEW *)tab_add(procs);
            WORD nl = *(WORD *)(e + SP_NAME); const BYTE *nm = (const BYTE *)(ULONG_PTR)RD(e, SP_NAME + 4);
            if (!pe) break;
            pe->dwSize = sizeof *pe;
            pe->th32ProcessID = RD(e, SP_PID);
            pe->cntThreads = n;
            pe->th32ParentProcessID = RD(e, SP_PARENT);
            if (!pe->th32ParentProcessID) pe->th32ParentProcessID = rexpp_of(pe->th32ProcessID, RD(e, SP_CREATED), RD(e, SP_CREATED + 4));      /* NT 3.1 */
            if (!pe->th32ParentProcessID && pe->th32ProcessID && rexsh_syspid() != pe->th32ProcessID) pe->th32ParentProcessID = rexsh_syspid();
            pe->pcPriClassBase = (LONG)RD(e, SP_BASEPRI);
            if (nl && nm >= buf && nm + nl <= buf + len) {          /* the name lies inside the returned buffer */
                DWORD k = nl / sizeof(WCHAR);
                if (k > MAX_PATH - 1) k = MAX_PATH - 1;
                memcpy(pe->szExeFile, nm, k * sizeof(WCHAR)); pe->szExeFile[k] = 0;
            } else if (!pe->th32ProcessID)
                MultiByteToWideChar(CP_ACP, 0, "[System Process]", -1, pe->szExeFile, MAX_PATH);
        }
        if (flags & TH_THREAD)
            for (i = 0; i < n; i++) {
                const BYTE *t = e + SP_THREADS + i * ST_SIZE; RX29_TE *te = (RX29_TE *)tab_add(thr);
                if (!te) break;
                te->dwSize = sizeof *te;
                te->th32ThreadID = RD(t, ST_TID);
                te->th32OwnerProcessID = RD(t, ST_OWNER);
                te->tpBasePri = (LONG)RD(t, ST_BASEPRI);
            }
        if (!RD(e, 0)) break;
        off += l;
    }
    HeapFree(GetProcessHeap(), 0, buf);
    return 1;
}

/* ---- modules -------------------------------------------------------------- */
static BOOL rd_mem(HANDLE h, const void *addr, void *out, DWORD n)
{
    DWORD got = 0;
    return ReadProcessMemory(h, (LPCVOID)addr, out, n, &got) && got == n;
}
static void base_of(const WCHAR *path, WCHAR *out, int cap)
{
    const WCHAR *b = path, *p; int k = 0;
    for (p = path; *p; p++) if (*p == '\\' || *p == '/') b = p + 1;
    for (; b[k] && k < cap - 1; k++) out[k] = b[k];
    out[k] = 0;
}
/* The loader's module list (PEB -> Ldr -> InLoadOrderModuleList): entry
 * +18h image base, +24h full path (UNICODE_STRING).  Offsets as on NT 4.0;
 * used for another process only after they gave this process's own program
 * as the first entry (ldr_checked: 1 yes, -1 no). */
static int ldr_checked;
static BYTE *peb_of(HANDLE h)
{
    typedef LONG (WINAPI *NQIP)(HANDLE, ULONG, PVOID, ULONG, PULONG);
    NQIP q = (NQIP)nt_29("NtQueryInformationProcess");
    DWORD pbi[6]; ULONG ret = 0;
    if (!q || sizeof(void *) != 4) return NULL;        /* (32-bit layout; 64-bit Windows has Toolhelp of its own) */
    memset(pbi, 0, sizeof pbi);
    if (q(h, 0, pbi, sizeof pbi, &ret) < 0 && q(h, 0, pbi, 20, &ret) < 0) return NULL;   /* (an older, shorter form) */
    return (BYTE *)(ULONG_PTR)pbi[1];
}
static int ldr_path(HANDLE h, const BYTE *base, WCHAR *path, int cap)
{
    BYTE *peb = peb_of(h), *ldr = NULL, *head, *cur = NULL; int guard = 0;
    path[0] = 0;
    if (!peb || !rd_mem(h, peb + 0x0C, &ldr, sizeof ldr) || !ldr) return 0;
    head = ldr + 0x0C;
    if (!rd_mem(h, head, &cur, sizeof cur)) return 0;
    while (cur && cur != head && guard++ < 2048) {
        BYTE ent[0x34]; BYTE *b; WORD l; BYTE *s;
        if (!rd_mem(h, cur, ent, sizeof ent)) return 0;
        b = *(BYTE **)(ent + 0x18); l = *(WORD *)(ent + 0x24); s = *(BYTE **)(ent + 0x28);
        if (b == base) {
            DWORD k = l / sizeof(WCHAR);
            if (!s || !k) return 0;
            if (k > (DWORD)cap - 1) k = (DWORD)cap - 1;
            if (!rd_mem(h, s, path, k * sizeof(WCHAR))) { path[0] = 0; return 0; }
            path[k] = 0;
            return 1;
        }
        cur = *(BYTE **)ent;
    }
    return 0;
}
static void ldr_check(void)
{
    WCHAR p[MAX_PATH], own[MAX_PATH], pb[64], ob[64]; char a[MAX_PATH];
    ldr_checked = -1;
    if (!ldr_path(GetCurrentProcess(), (const BYTE *)GetModuleHandleA(NULL), p, MAX_PATH)) return;
    if (!GetModuleFileNameA(NULL, a, MAX_PATH)) return;
    MultiByteToWideChar(CP_ACP, 0, a, -1, own, MAX_PATH);
    base_of(p, pb, 64); base_of(own, ob, 64);
    WideCharToMultiByte(CP_ACP, 0, pb, -1, a, MAX_PATH, NULL, NULL);
    { char b2[MAX_PATH]; WideCharToMultiByte(CP_ACP, 0, ob, -1, b2, MAX_PATH, NULL, NULL); if (!lstrcmpiA(a, b2)) ldr_checked = 1; }
}
static int collect_mods(RX29_TAB *mods, DWORD pid, const RX29_TAB *procs_unused)
{
    HANDLE h; BYTE *addr = (BYTE *)0x10000; MEMORY_BASIC_INFORMATION mbi; int own = (!pid || pid == GetCurrentProcessId());
    SYSTEM_INFO si; BYTE *top; BYTE *exebase = NULL;
    (void)procs_unused;
    if (own) { h = GetCurrentProcess(); pid = GetCurrentProcessId(); exebase = (BYTE *)GetModuleHandleA(NULL); }
    else {
        h = OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, FALSE, pid);
        if (!h) return 0;                               /* the system's error: access denied, no such process */
        if (!ldr_checked) ldr_check();
        { BYTE *peb = peb_of(h); if (peb) rd_mem(h, peb + 8, &exebase, sizeof exebase); }
    }
    GetSystemInfo(&si);
    top = (BYTE *)si.lpMaximumApplicationAddress;
    while (addr < top && VirtualQueryEx(h, addr, &mbi, sizeof mbi) >= sizeof mbi) {
        BYTE *next = (BYTE *)mbi.BaseAddress + mbi.RegionSize;
        if (mbi.State == MEM_COMMIT && mbi.Type == MEM_IMAGE && mbi.AllocationBase == mbi.BaseAddress) {
            IMAGE_DOS_HEADER dos; IMAGE_NT_HEADERS nt;
            if (rd_mem(h, mbi.BaseAddress, &dos, sizeof dos) && dos.e_magic == IMAGE_DOS_SIGNATURE && dos.e_lfanew > 0 &&
                rd_mem(h, (BYTE *)mbi.BaseAddress + dos.e_lfanew, &nt, sizeof nt) && nt.Signature == IMAGE_NT_SIGNATURE) {
                RX29_MEW *me = (RX29_MEW *)tab_add(mods);
                if (!me) break;
                me->dwSize = sizeof *me; me->th32ModuleID = 1; me->th32ProcessID = pid;
                me->GlblcntUsage = me->ProccntUsage = 0xFFFF;
                me->modBaseAddr = (BYTE *)mbi.BaseAddress; me->hModule = (HMODULE)mbi.BaseAddress;
                me->modBaseSize = nt.OptionalHeader.SizeOfImage;
                if (own) {
                    char a[MAX_PATH];
                    if (GetModuleFileNameA((HMODULE)mbi.BaseAddress, a, MAX_PATH))
                        MultiByteToWideChar(CP_ACP, 0, a, -1, me->szExePath, MAX_PATH);
                } else if (ldr_checked == 1)
                    ldr_path(h, (const BYTE *)mbi.BaseAddress, me->szExePath, MAX_PATH);
                if (!me->szExePath[0]) {                /* the name the image itself carries (a DLL's export directory) */
                    IMAGE_DATA_DIRECTORY *d = &nt.OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
                    IMAGE_EXPORT_DIRECTORY ed; char a[64];
                    if (d->VirtualAddress && d->Size >= sizeof ed && rd_mem(h, (BYTE *)mbi.BaseAddress + d->VirtualAddress, &ed, sizeof ed) &&
                        ed.Name && rd_mem(h, (BYTE *)mbi.BaseAddress + ed.Name, a, sizeof a)) {
                        a[sizeof a - 1] = 0;
                        MultiByteToWideChar(CP_ACP, 0, a, -1, me->szExePath, MAX_PATH);
                    }
                }
                base_of(me->szExePath, me->szModule, 256);
                if ((BYTE *)mbi.BaseAddress == exebase && mods->n > 1) {       /* the program first, as the loader lists it */
                    RX29_MEW tmp, *first = (RX29_MEW *)mods->p;
                    tmp = *me; memmove(first + 1, first, (mods->n - 1) * sizeof *first); *first = tmp;
                }
            }
        }
        if (next <= addr) break;
        addr = next;
    }
    if (!own) CloseHandle(h);
    return 1;
}

/* ---- heaps (of this process) ---------------------------------------------- */
static void collect_heaps(RX29_TAB *heaps, DWORD pid)
{
    typedef DWORD (WINAPI *GPH)(DWORD, PHANDLE);
    GPH gph = (GPH)k32_29("GetProcessHeaps");
    HANDLE list[256]; DWORD n = 0, i; HANDLE def = GetProcessHeap();
    if (pid && pid != GetCurrentProcessId()) return;
    if (gph) { n = gph(256, list); if (n > 256) n = 0; }
    if (!n) { list[0] = def; n = 1; }
    for (i = 0; i < n; i++) {
        RX29_HL *hl = (RX29_HL *)tab_add(heaps);
        if (!hl) break;
        hl->dwSize = sizeof *hl; hl->th32ProcessID = GetCurrentProcessId();
        hl->th32HeapID = (ULONG_PTR)list[i]; hl->dwFlags = list[i] == def ? 1 : 0;      /* HF32_DEFAULT */
    }
}

/* ---- the snapshot ----------------------------------------------------------- */
static HANDLE make_snapshot(DWORD flags, DWORD pid)
{
    RX29_TAB procs, thr, mods, heaps; RX29_HDR hdr, *h; DWORD size; HANDLE sec = NULL;
    memset(&procs, 0, sizeof procs); procs.size = sizeof(RX29_PEW);
    memset(&thr, 0, sizeof thr);     thr.size = sizeof(RX29_TE);
    memset(&mods, 0, sizeof mods);   mods.size = sizeof(RX29_MEW);
    memset(&heaps, 0, sizeof heaps); heaps.size = sizeof(RX29_HL);
    if ((flags & (TH_PROCESS | TH_THREAD)) && !collect_procs(&procs, &thr, flags)) goto fail;
    if ((flags & TH_MODULE) && !collect_mods(&mods, pid, &procs)) goto fail;
    if (flags & TH_HEAPLIST) collect_heaps(&heaps, pid);
    memset(&hdr, 0, sizeof hdr);
    hdr.magic = TH_MAGIC; hdr.flags = flags; hdr.pid = pid ? pid : GetCurrentProcessId();
    hdr.nproc = procs.n; hdr.nthr = thr.n; hdr.nmod = mods.n; hdr.nheap = heaps.n;
    hdr.oproc = sizeof hdr;
    hdr.othr = hdr.oproc + procs.n * procs.size;
    hdr.omod = hdr.othr + thr.n * thr.size;
    hdr.oheap = hdr.omod + mods.n * mods.size;
    size = hdr.oheap + heaps.n * heaps.size;
    sec = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, size, NULL);
    h = sec ? (RX29_HDR *)MapViewOfFile(sec, FILE_MAP_WRITE, 0, 0, 0) : NULL;
    if (!h) { if (sec) CloseHandle(sec); sec = NULL; goto fail; }
    *h = hdr;
    if (procs.n) memcpy((BYTE *)h + hdr.oproc, procs.p, procs.n * procs.size);
    if (thr.n)   memcpy((BYTE *)h + hdr.othr, thr.p, thr.n * thr.size);
    if (mods.n)  memcpy((BYTE *)h + hdr.omod, mods.p, mods.n * mods.size);
    if (heaps.n) memcpy((BYTE *)h + hdr.oheap, heaps.p, heaps.n * heaps.size);
    UnmapViewOfFile(h);
fail:
    tab_free(&procs); tab_free(&thr); tab_free(&mods); tab_free(&heaps);
    return sec ? sec : INVALID_HANDLE_VALUE;
}
static RX29_HDR *snap_open(HANDLE s)
{
    RX29_HDR *h = (s && s != INVALID_HANDLE_VALUE) ? (RX29_HDR *)MapViewOfFile(s, FILE_MAP_WRITE, 0, 0, 0) : NULL;
    if (h && (IsBadReadPtr(h, sizeof *h) || h->magic != TH_MAGIC)) { UnmapViewOfFile(h); h = NULL; }
    if (!h) SetLastError(ERROR_INVALID_HANDLE);
    return h;
}
/* one step of a walk: the record (inside the mapped snapshot) or NULL with the error set */
static void *snap_step(RX29_HDR *h, int first, DWORD *cur, DWORD n, DWORD off, DWORD size)
{
    if (first) *cur = 0; else if (*cur < n) (*cur)++;
    if (*cur >= n) { SetLastError(ERROR_NO_MORE_FILES); return NULL; }
    return (BYTE *)h + off + *cur * size;
}

REXAPI HANDLE WINAPI rex_CreateToolhelp32Snapshot(DWORD flags, DWORD pid)
{
    typedef HANDLE (WINAPI *P)(DWORD, DWORD);
    P f = (P)k32_29("CreateToolhelp32Snapshot");
    if (f) return f(flags, rexpid_flip(pid));
    if (GetVersion() & 0x80000000UL) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return INVALID_HANDLE_VALUE; }
    return make_snapshot(flags, pid);
}

static BOOL proc_w(HANDLE s, RX29_PEW *pe, int first)
{
    RX29_HDR *h; RX29_PEW *r; DWORD want;
    if (!pe || pe->dwSize < sizeof *pe) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    if (!(h = snap_open(s))) return FALSE;
    r = (RX29_PEW *)snap_step(h, first, &h->cproc, h->nproc, h->oproc, sizeof *r);
    if (r) { want = pe->dwSize; *pe = *r; pe->dwSize = want; }
    UnmapViewOfFile(h);
    return r != NULL;
}
static BOOL proc_a(HANDLE s, RX29_PEA *pe, int first)
{
    RX29_PEW w; DWORD size;
    if (!pe || pe->dwSize < sizeof *pe) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    w.dwSize = sizeof w;
    if (!proc_w(s, &w, first)) return FALSE;
    size = pe->dwSize;
    memcpy(pe, &w, sizeof(RX29_PEA) - sizeof pe->szExeFile);
    pe->dwSize = size;
    WideCharToMultiByte(CP_ACP, 0, w.szExeFile, -1, pe->szExeFile, MAX_PATH, NULL, NULL);
    return TRUE;
}
/* Windows 9x: the wide form from the system's ANSI one */
static BOOL proc_w_from_a(HANDLE s, RX29_PEW *pe, const char *fn)
{
    typedef BOOL (WINAPI *P)(HANDLE, RX29_PEA *);
    P f = (P)k32_29(fn); RX29_PEA a;
    if (!f) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
    if (!pe || pe->dwSize < sizeof *pe) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    /* Windows 9x continues a walk from the entry it is handed (measured on
     * Windows 95: a Next with a fresh structure ends the list), so the
     * caller's entry goes in as it came out */
    memcpy(&a, pe, sizeof a - sizeof a.szExeFile);
    WideCharToMultiByte(CP_ACP, 0, pe->szExeFile, -1, a.szExeFile, MAX_PATH, NULL, NULL); a.szExeFile[MAX_PATH - 1] = 0;
    a.dwSize = sizeof a;
    a.th32ProcessID = rexpid_flip(a.th32ProcessID); a.th32ParentProcessID = rexpid_flip(a.th32ParentProcessID);
    if (!f(s, &a)) return FALSE;
    a.th32ProcessID = rexpid_flip(a.th32ProcessID); a.th32ParentProcessID = rexpid_flip(a.th32ParentProcessID);
    memcpy(pe, &a, sizeof a - sizeof a.szExeFile);
    pe->dwSize = sizeof *pe;
    MultiByteToWideChar(CP_ACP, 0, a.szExeFile, -1, pe->szExeFile, MAX_PATH);
    return TRUE;
}
REXAPI BOOL WINAPI rex_Process32FirstW(HANDLE s, PVOID pe)
{
    typedef BOOL (WINAPI *P)(HANDLE, PVOID);
    P f = (P)k32_29("Process32FirstW");
    if (f) return f(s, pe);
    if (k32_29("Process32First")) return proc_w_from_a(s, (RX29_PEW *)pe, "Process32First");
    return proc_w(s, (RX29_PEW *)pe, 1);
}
REXAPI BOOL WINAPI rex_Process32NextW(HANDLE s, PVOID pe)
{
    typedef BOOL (WINAPI *P)(HANDLE, PVOID);
    P f = (P)k32_29("Process32NextW");
    if (f) return f(s, pe);
    if (k32_29("Process32Next")) return proc_w_from_a(s, (RX29_PEW *)pe, "Process32Next");
    return proc_w(s, (RX29_PEW *)pe, 0);
}
/* the system's own walk, with the ids turned for the program before and after (rexpid.h; Windows 9x) */
static BOOL proc_host(BOOL (WINAPI *f)(HANDLE, LPVOID), HANDLE s, RX29_PEA *pe)
{
    BOOL ok;
    if (!rexpid_on() || !pe || IsBadWritePtr(pe, sizeof *pe - sizeof pe->szExeFile)) return f(s, pe);
    pe->th32ProcessID = rexpid_flip(pe->th32ProcessID); pe->th32ParentProcessID = rexpid_flip(pe->th32ParentProcessID);
    ok = f(s, pe);
    pe->th32ProcessID = rexpid_flip(pe->th32ProcessID); pe->th32ParentProcessID = rexpid_flip(pe->th32ParentProcessID);
    return ok;
}
REXAPI BOOL WINAPI rex_Process32First(HANDLE s, LPVOID pe)
{
    typedef BOOL (WINAPI *P)(HANDLE, LPVOID);
    P f = (P)k32_29("Process32First");
    return f ? proc_host(f, s, (RX29_PEA *)pe) : proc_a(s, (RX29_PEA *)pe, 1);
}
REXAPI BOOL WINAPI rex_Process32Next(HANDLE s, LPVOID pe)
{
    typedef BOOL (WINAPI *P)(HANDLE, LPVOID);
    P f = (P)k32_29("Process32Next");
    return f ? proc_host(f, s, (RX29_PEA *)pe) : proc_a(s, (RX29_PEA *)pe, 0);
}

static BOOL thr_step(HANDLE s, RX29_TE *te, int first, const char *fn)
{
    typedef BOOL (WINAPI *P)(HANDLE, RX29_TE *);
    P f = (P)k32_29(fn); RX29_HDR *h; RX29_TE *r;
    if (f) {
        BOOL ok;
        if (!rexpid_on() || !te || IsBadWritePtr(te, sizeof *te)) return f(s, te);
        te->th32OwnerProcessID = rexpid_flip(te->th32OwnerProcessID);
        ok = f(s, te);
        te->th32OwnerProcessID = rexpid_flip(te->th32OwnerProcessID);
        return ok;
    }
    if (!te || te->dwSize < sizeof *te) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    if (!(h = snap_open(s))) return FALSE;
    r = (RX29_TE *)snap_step(h, first, &h->cthr, h->nthr, h->othr, sizeof *r);
    if (r) { DWORD size = te->dwSize; *te = *r; te->dwSize = size; }
    UnmapViewOfFile(h);
    return r != NULL;
}
REXAPI BOOL WINAPI rex_Thread32First(HANDLE s, LPVOID te) { return thr_step(s, (RX29_TE *)te, 1, "Thread32First"); }
REXAPI BOOL WINAPI rex_Thread32Next(HANDLE s, LPVOID te)  { return thr_step(s, (RX29_TE *)te, 0, "Thread32Next"); }

static BOOL mod_w(HANDLE s, RX29_MEW *me, int first)
{
    RX29_HDR *h; RX29_MEW *r;
    if (!me || me->dwSize < sizeof *me) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    if (!(h = snap_open(s))) return FALSE;
    r = (RX29_MEW *)snap_step(h, first, &h->cmod, h->nmod, h->omod, sizeof *r);
    if (r) *me = *r;
    UnmapViewOfFile(h);
    return r != NULL;
}
static BOOL mod_a(HANDLE s, RX29_MEA *me, int first, const char *fn)
{
    typedef BOOL (WINAPI *P)(HANDLE, RX29_MEA *);
    P f = (P)k32_29(fn); RX29_MEW w;
    if (f) {
        BOOL ok;
        if (!rexpid_on() || !me || IsBadWritePtr(me, offsetof(RX29_MEA, szModule))) return f(s, me);
        me->th32ProcessID = rexpid_flip(me->th32ProcessID);
        ok = f(s, me);
        me->th32ProcessID = rexpid_flip(me->th32ProcessID);
        return ok;
    }
    if (!me || me->dwSize < sizeof *me) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    w.dwSize = sizeof w;
    if (!mod_w(s, &w, first)) return FALSE;
    memcpy(me, &w, offsetof(RX29_MEA, szModule));
    me->dwSize = sizeof *me;
    WideCharToMultiByte(CP_ACP, 0, w.szModule, -1, me->szModule, 256, NULL, NULL);
    WideCharToMultiByte(CP_ACP, 0, w.szExePath, -1, me->szExePath, MAX_PATH, NULL, NULL);
    return TRUE;
}
REXAPI BOOL WINAPI rex_Module32First(HANDLE s, LPVOID me) { return mod_a(s, (RX29_MEA *)me, 1, "Module32First"); }
REXAPI BOOL WINAPI rex_Module32Next(HANDLE s, LPVOID me)  { return mod_a(s, (RX29_MEA *)me, 0, "Module32Next"); }
/* the wide forms: the system's; on Windows 9x from its ANSI ones; on old NT from the snapshot made here */
static BOOL mod_w_any(HANDLE s, RX29_MEW *me, int first)
{
    typedef BOOL (WINAPI *PW)(HANDLE, RX29_MEW *); typedef BOOL (WINAPI *PA)(HANDLE, RX29_MEA *);
    PW fw = (PW)k32_29(first ? "Module32FirstW" : "Module32NextW");
    PA fa = (PA)k32_29(first ? "Module32First" : "Module32Next");
    if (fw) return fw(s, me);
    if (fa) {
        RX29_MEA a;
        if (!me || me->dwSize < sizeof *me) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
        memcpy(&a, me, offsetof(RX29_MEA, szModule));       /* the walk continues from the caller's entry (see proc_w_from_a) */
        WideCharToMultiByte(CP_ACP, 0, me->szModule, -1, a.szModule, 256, NULL, NULL); a.szModule[255] = 0;
        WideCharToMultiByte(CP_ACP, 0, me->szExePath, -1, a.szExePath, MAX_PATH, NULL, NULL); a.szExePath[MAX_PATH - 1] = 0;
        a.dwSize = sizeof a;
        a.th32ProcessID = rexpid_flip(a.th32ProcessID);
        if (!fa(s, &a)) return FALSE;
        a.th32ProcessID = rexpid_flip(a.th32ProcessID);
        memcpy(me, &a, offsetof(RX29_MEA, szModule));
        me->dwSize = sizeof *me;
        MultiByteToWideChar(CP_ACP, 0, a.szModule, -1, me->szModule, 256);
        MultiByteToWideChar(CP_ACP, 0, a.szExePath, -1, me->szExePath, MAX_PATH);
        return TRUE;
    }
    return mod_w(s, me, first);
}
REXAPI BOOL WINAPI rex_Module32FirstW(HANDLE s, LPVOID me) { return mod_w_any(s, (RX29_MEW *)me, 1); }
REXAPI BOOL WINAPI rex_Module32NextW(HANDLE s, LPVOID me)  { return mod_w_any(s, (RX29_MEW *)me, 0); }

static BOOL heaplist_step(HANDLE s, RX29_HL *hl, int first, const char *fn)
{
    typedef BOOL (WINAPI *P)(HANDLE, RX29_HL *);
    P f = (P)k32_29(fn); RX29_HDR *h; RX29_HL *r;
    if (f) {
        BOOL ok;
        if (!rexpid_on() || !hl || IsBadWritePtr(hl, sizeof *hl)) return f(s, hl);
        hl->th32ProcessID = rexpid_flip(hl->th32ProcessID);
        ok = f(s, hl);
        hl->th32ProcessID = rexpid_flip(hl->th32ProcessID);
        return ok;
    }
    if (!hl || hl->dwSize < sizeof *hl) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    if (!(h = snap_open(s))) return FALSE;
    r = (RX29_HL *)snap_step(h, first, &h->cheap, h->nheap, h->oheap, sizeof *r);
    if (r) *hl = *r;
    UnmapViewOfFile(h);
    return r != NULL;
}
REXAPI BOOL WINAPI rex_Heap32ListFirst(HANDLE s, LPVOID hl) { return heaplist_step(s, (RX29_HL *)hl, 1, "Heap32ListFirst"); }
REXAPI BOOL WINAPI rex_Heap32ListNext(HANDLE s, LPVOID hl)  { return heaplist_step(s, (RX29_HL *)hl, 0, "Heap32ListNext"); }

/* Heap32First / Next: HeapWalk over one heap of this process.  HeapWalk
 * continues from its own record, so the record of the last block handed out
 * is kept (one walk at a time per thread is the usual use; a Next that does
 * not follow the kept block starts over and walks up to it). */
static CRITICAL_SECTION g_hw_cs; static int g_hw_init;
static struct { HANDLE heap; PROCESS_HEAP_ENTRY e; int valid; } g_hw;
static BOOL heap_fill(RX29_HE *he, HANDLE heap, const PROCESS_HEAP_ENTRY *e)
{
    he->hHandle = (HANDLE)e->lpData;
    he->dwAddress = (ULONG_PTR)e->lpData;
    he->dwBlockSize = e->cbData;
    he->dwFlags = (e->wFlags & PROCESS_HEAP_ENTRY_BUSY) ? ((e->wFlags & PROCESS_HEAP_ENTRY_MOVEABLE) ? 4 : 1) : 2;   /* LF32_MOVEABLE / FIXED / FREE */
    he->dwLockCount = 0; he->dwResvd = 0;
    he->th32ProcessID = GetCurrentProcessId();
    he->th32HeapID = (ULONG_PTR)heap;
    return TRUE;
}
static BOOL heap_walk(RX29_HE *he, DWORD pid, ULONG_PTR heapid, int first)
{
    typedef BOOL (WINAPI *HW)(HANDLE, LPPROCESS_HEAP_ENTRY);
    HW walk = (HW)k32_29("HeapWalk"); HANDLE heap = (HANDLE)heapid; PROCESS_HEAP_ENTRY e; BOOL ok = FALSE;
    if (!he || he->dwSize < sizeof *he) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    if ((pid && pid != GetCurrentProcessId()) || !walk) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
    if (!g_hw_init) { InitializeCriticalSection(&g_hw_cs); g_hw_init = 1; }
    EnterCriticalSection(&g_hw_cs);
    if (first) { memset(&e, 0, sizeof e); e.lpData = NULL; }
    else if (g_hw.valid && g_hw.heap == heap && (ULONG_PTR)g_hw.e.lpData == he->dwAddress) e = g_hw.e;
    else {                                              /* find the block the caller is at */
        memset(&e, 0, sizeof e);
        while ((ok = walk(heap, &e)) != FALSE)
            if (!(e.wFlags & (PROCESS_HEAP_REGION | PROCESS_HEAP_UNCOMMITTED_RANGE)) && (ULONG_PTR)e.lpData == he->dwAddress) break;
        if (!ok) { LeaveCriticalSection(&g_hw_cs); SetLastError(ERROR_NO_MORE_FILES); return FALSE; }
    }
    for (;;) {
        ok = walk(heap, &e);
        if (!ok) break;
        if (e.wFlags & (PROCESS_HEAP_REGION | PROCESS_HEAP_UNCOMMITTED_RANGE)) continue;     /* not blocks */
        break;
    }
    if (ok) { g_hw.heap = heap; g_hw.e = e; g_hw.valid = 1; heap_fill(he, heap, &e); }
    else g_hw.valid = 0;
    LeaveCriticalSection(&g_hw_cs);
    if (!ok) SetLastError(ERROR_NO_MORE_FILES);
    return ok;
}
REXAPI BOOL WINAPI rex_Heap32First(LPVOID he, DWORD pid, ULONG_PTR heapid)
{
    typedef BOOL (WINAPI *P)(LPVOID, DWORD, ULONG_PTR);
    P f = (P)k32_29("Heap32First"); RX29_HE *e = (RX29_HE *)he; BOOL ok;
    if (!f) return heap_walk(e, pid, heapid, 1);
    ok = f(he, rexpid_flip(pid), heapid);
    if (ok && rexpid_on() && e) e->th32ProcessID = rexpid_flip(e->th32ProcessID);
    return ok;
}
REXAPI BOOL WINAPI rex_Heap32Next(LPVOID he)
{
    typedef BOOL (WINAPI *P)(LPVOID);
    P f = (P)k32_29("Heap32Next"); RX29_HE *e = (RX29_HE *)he;
    if (f) {
        BOOL ok;
        if (!rexpid_on() || !e || IsBadWritePtr(e, sizeof *e)) return f(he);
        e->th32ProcessID = rexpid_flip(e->th32ProcessID);
        ok = f(he);
        e->th32ProcessID = rexpid_flip(e->th32ProcessID);
        return ok;
    }
    if (!e) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    return heap_walk(e, e->th32ProcessID, e->th32HeapID, 0);
}

REXAPI BOOL WINAPI rex_Toolhelp32ReadProcessMemory(DWORD pid, LPCVOID base, LPVOID buf, DWORD cb, LPDWORD nread)
{
    typedef BOOL (WINAPI *P)(DWORD, LPCVOID, LPVOID, DWORD, LPDWORD);
    P f = (P)k32_29("Toolhelp32ReadProcessMemory"); HANDLE h; BOOL ok; DWORD got = 0;
    if (f) return f(rexpid_flip(pid), base, buf, cb, nread);
    h = (!pid || pid == GetCurrentProcessId()) ? GetCurrentProcess() : OpenProcess(PROCESS_VM_READ, FALSE, pid);
    if (!h) return FALSE;
    ok = ReadProcessMemory(h, base, buf, cb, &got);
    if (nread) *nread = got;
    if (h != GetCurrentProcess()) CloseHandle(h);
    return ok;
}

/* ======================================================================== */
/*  PSAPI where there is no PSAPI.DLL                                        */
/* ======================================================================== */
DWORD rexsh_real_pid(HANDLE h);                          /* shimapi.c: the system's id of the process behind a handle */

static DWORD pid_of(HANDLE p)
{
    DWORD pid;
    if (p == GetCurrentProcess() || p == (HANDLE)(LONG_PTR)-1) return GetCurrentProcessId();
    pid = rexsh_real_pid(p);
    if (!pid) SetLastError((GetVersion() & 0x80000000UL) ? ERROR_NOT_SUPPORTED : ERROR_INVALID_HANDLE);
    return pid;
}
/* PSAPI lists the program itself first; Windows 9x's Toolhelp does not.
 * The program is the module at GetModuleHandle(NULL) for this process, and
 * for another one the module whose path is the process's image path (which
 * the 9x process list gives in full). */
static void mods_exe_first(RX29_TAB *mods, DWORD pid)
{
    typedef HANDLE (WINAPI *CTS)(DWORD, DWORD); typedef BOOL (WINAPI *PF)(HANDLE, RX29_PEA *);
    RX29_MEW *w = (RX29_MEW *)mods->p, tmp; DWORD i, at = 0xFFFFFFFFUL;
    if (pid == GetCurrentProcessId()) {
        HMODULE exe = GetModuleHandleA(NULL);
        for (i = 0; i < mods->n; i++) if (w[i].hModule == exe) { at = i; break; }
    } else {
        CTS cts = (CTS)k32_29("CreateToolhelp32Snapshot");
        PF pf = (PF)k32_29("Process32First"), pn = (PF)k32_29("Process32Next");
        HANDLE s = (cts && pf && pn) ? cts(TH_PROCESS, 0) : INVALID_HANDLE_VALUE; RX29_PEA pe; BOOL ok; char path[MAX_PATH];
        if (s == INVALID_HANDLE_VALUE) return;
        pe.dwSize = sizeof pe; path[0] = 0;
        for (ok = pf(s, &pe); ok; ok = pn(s, &pe)) { if (pe.th32ProcessID == pid) { lstrcpyA(path, pe.szExeFile); break; } pe.dwSize = sizeof pe; }
        CloseHandle(s);
        for (i = 0; path[0] && i < mods->n; i++) {
            char a[MAX_PATH];
            WideCharToMultiByte(CP_ACP, 0, w[i].szExePath, -1, a, MAX_PATH, NULL, NULL); a[MAX_PATH - 1] = 0;
            if (!lstrcmpiA(a, path)) { at = i; break; }
        }
    }
    if (at == 0xFFFFFFFFUL || at == 0) return;
    tmp = w[at]; memmove(w + 1, w, at * sizeof *w); w[0] = tmp;
}
/* the modules of a process: the system's Toolhelp where it has one, else the list made above */
static int mods_any(DWORD pid, RX29_TAB *mods)
{
    typedef HANDLE (WINAPI *CTS)(DWORD, DWORD); typedef BOOL (WINAPI *MF)(HANDLE, RX29_MEA *);
    CTS cts = (CTS)k32_29("CreateToolhelp32Snapshot");
    MF mf = (MF)k32_29("Module32First"), mn = (MF)k32_29("Module32Next");
    memset(mods, 0, sizeof *mods); mods->size = sizeof(RX29_MEW);
    if (cts && mf && mn) {
        HANDLE s = cts(TH_MODULE, pid); RX29_MEA a; BOOL ok;
        if (s == INVALID_HANDLE_VALUE) return 0;
        a.dwSize = sizeof a;
        for (ok = mf(s, &a); ok; ok = mn(s, &a)) {
            RX29_MEW *w = (RX29_MEW *)tab_add(mods);
            if (!w) break;
            memcpy(w, &a, offsetof(RX29_MEA, szModule)); w->dwSize = sizeof *w;
            MultiByteToWideChar(CP_ACP, 0, a.szModule, -1, w->szModule, 256);
            MultiByteToWideChar(CP_ACP, 0, a.szExePath, -1, w->szExePath, MAX_PATH);
            a.dwSize = sizeof a;
        }
        CloseHandle(s);
        mods_exe_first(mods, pid);
        return 1;
    }
    if (GetVersion() & 0x80000000UL) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return 0; }
    return collect_mods(mods, pid, NULL);
}
static RX29_MEW *mod_find(RX29_TAB *mods, HMODULE m)
{
    DWORD i; RX29_MEW *w = (RX29_MEW *)mods->p;
    if (!mods->n) return NULL;
    if (!m) return w;                                   /* NULL: the program itself, first in the list */
    for (i = 0; i < mods->n; i++) if (w[i].hModule == m) return w + i;
    return NULL;
}

BOOL rexps_enum_processes(DWORD *ids, DWORD cb, DWORD *ret)
{
    typedef HANDLE (WINAPI *CTS)(DWORD, DWORD); typedef BOOL (WINAPI *PF)(HANDLE, RX29_PEA *);
    CTS cts = (CTS)k32_29("CreateToolhelp32Snapshot");
    PF pf = (PF)k32_29("Process32First"), pn = (PF)k32_29("Process32Next");
    DWORD n = 0, max = cb / sizeof(DWORD);
    if (!ids || !ret) { SetLastError(ERROR_NOACCESS); return FALSE; }
    if (cts && pf && pn) {
        HANDLE s = cts(TH_PROCESS, 0); RX29_PEA a; BOOL ok;
        if (s == INVALID_HANDLE_VALUE) return FALSE;
        a.dwSize = sizeof a;
        for (ok = pf(s, &a); ok && n < max; ok = pn(s, &a)) { ids[n++] = rexpid_flip(a.th32ProcessID); a.dwSize = sizeof a; }
        CloseHandle(s);
    } else {
        RX29_TAB procs, thr; DWORD i;
        memset(&procs, 0, sizeof procs); procs.size = sizeof(RX29_PEW);
        memset(&thr, 0, sizeof thr); thr.size = sizeof(RX29_TE);
        if ((GetVersion() & 0x80000000UL) || !collect_procs(&procs, &thr, TH_PROCESS)) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
        for (i = 0; i < procs.n && n < max; i++) ids[n++] = ((RX29_PEW *)procs.p)[i].th32ProcessID;
        tab_free(&procs); tab_free(&thr);
    }
    *ret = n * sizeof(DWORD);
    return TRUE;
}
/* how many processes and threads there are (GetPerformanceInfo); 0 when the lists cannot be made */
void rexps_counts(DWORD *nproc, DWORD *nthr)
{
    HANDLE s = rex_CreateToolhelp32Snapshot(TH_PROCESS | TH_THREAD, 0); RX29_PEA pe; RX29_TE te; BOOL ok;
    *nproc = *nthr = 0;
    if (s == INVALID_HANDLE_VALUE) return;
    pe.dwSize = sizeof pe;
    for (ok = rex_Process32First(s, &pe); ok; ok = rex_Process32Next(s, &pe)) { (*nproc)++; pe.dwSize = sizeof pe; }
    te.dwSize = sizeof te;
    for (ok = rex_Thread32First(s, &te); ok; ok = rex_Thread32Next(s, &te)) { (*nthr)++; te.dwSize = sizeof te; }
    CloseHandle(s);
}
BOOL rexps_enum_modules(HANDLE p, HMODULE *m, DWORD cb, DWORD *need)
{
    RX29_TAB mods; DWORD pid = pid_of(p), i, max = cb / sizeof(HMODULE);
    if (!pid || !mods_any(pid, &mods)) return FALSE;
    for (i = 0; i < mods.n && i < max; i++) if (m) m[i] = ((RX29_MEW *)mods.p)[i].hModule;
    if (need) *need = mods.n * sizeof(HMODULE);
    tab_free(&mods);
    return TRUE;
}
/* full path (base_only = 0) or file name of a module; the characters copied, 0 = failed */
DWORD rexps_module_name(HANDLE p, HMODULE m, WCHAR *buf, DWORD n, int base_only)
{
    RX29_TAB mods; RX29_MEW *w; DWORD pid = pid_of(p), k = 0; const WCHAR *src;
    if (!buf || !n) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return 0; }
    if (!pid || !mods_any(pid, &mods)) return 0;
    w = mod_find(&mods, m);
    if (!w) { tab_free(&mods); SetLastError(ERROR_INVALID_HANDLE); return 0; }
    src = base_only ? w->szModule : w->szExePath;
    for (; src[k] && k < n - 1; k++) buf[k] = src[k];
    buf[k] = 0;
    tab_free(&mods);
    if (!k) SetLastError(ERROR_INVALID_HANDLE);
    return k;
}
BOOL rexps_module_info(HANDLE p, HMODULE m, void *out, DWORD cb)
{
    struct { LPVOID base; DWORD size; LPVOID entry; } *mi = out;
    RX29_TAB mods; RX29_MEW *w; DWORD pid = pid_of(p); IMAGE_DOS_HEADER dos; IMAGE_NT_HEADERS nt;
    if (!mi || cb < 12) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    if (!pid || !mods_any(pid, &mods)) return FALSE;
    w = mod_find(&mods, m);
    if (!w) { tab_free(&mods); SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    mi->base = w->modBaseAddr; mi->size = w->modBaseSize; mi->entry = NULL;
    if (rd_mem(p, w->modBaseAddr, &dos, sizeof dos) && dos.e_magic == IMAGE_DOS_SIGNATURE &&
        rd_mem(p, w->modBaseAddr + dos.e_lfanew, &nt, sizeof nt) && nt.Signature == IMAGE_NT_SIGNATURE && nt.OptionalHeader.AddressOfEntryPoint)
        mi->entry = w->modBaseAddr + nt.OptionalHeader.AddressOfEntryPoint;
    tab_free(&mods);
    return TRUE;
}
/* PROCESS_MEMORY_COUNTERS (40 bytes) or _EX (44: + PrivateUsage) */
BOOL rexps_memory_info(HANDLE p, DWORD *pmc, DWORD cb)
{
    typedef LONG (WINAPI *NQIP)(HANDLE, ULONG, PVOID, ULONG, PULONG);
    DWORD vm[11]; int have = 0;
    if (!pmc || cb < 40) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    memset(vm, 0, sizeof vm);
    if (!(GetVersion() & 0x80000000UL)) {
        NQIP q = (NQIP)nt_29("NtQueryInformationProcess");
        /* VM_COUNTERS: PeakVirtualSize VirtualSize PageFaultCount PeakWorkingSetSize WorkingSetSize
         * QuotaPeakPagedPoolUsage QuotaPagedPoolUsage QuotaPeakNonPagedPoolUsage QuotaNonPagedPoolUsage
         * PagefileUsage PeakPagefileUsage */
        if (q && sizeof(void *) == 4 && q(p, 3, vm, sizeof vm, NULL) >= 0) have = 1;
        if (!have) {                                    /* the same eleven numbers, from the process list */
            DWORD pid = pid_of(p), len = 0, off = 0; BYTE *buf = pid ? sysprocs(&len) : NULL;
            if (buf && sp_layout_ok(buf, len))
                for (;;) {
                    DWORD l = sp_len(buf, len, off);
                    if (!l) break;
                    if (RD(buf + off, SP_PID) == pid) { memcpy(vm, buf + off + 0x58, sizeof vm); have = 1; break; }
                    if (!RD(buf + off, 0)) break;
                    off += l;
                }
            if (buf) HeapFree(GetProcessHeap(), 0, buf);
        }
        if (!have) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
    } else {
        /* Windows 9x: count the committed pages */
        MEMORY_BASIC_INFORMATION mbi; BYTE *a = (BYTE *)0x10000; SYSTEM_INFO si; DWORD total = 0;
        GetSystemInfo(&si);
        while (a < (BYTE *)si.lpMaximumApplicationAddress && VirtualQueryEx(p, a, &mbi, sizeof mbi) >= sizeof mbi) {
            BYTE *next = (BYTE *)mbi.BaseAddress + mbi.RegionSize;
            if (mbi.State == MEM_COMMIT) total += (DWORD)mbi.RegionSize;
            if (next <= a) break;
            a = next;
        }
        if (!total) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
        vm[3] = vm[4] = vm[9] = vm[10] = total;
    }
    memset(pmc, 0, cb < 44 ? 40 : cb < 56 ? 44 : 56);
    pmc[0] = cb < 44 ? 40 : cb < 56 ? 44 : 56;
    pmc[1] = vm[2];
    memcpy(pmc + 2, vm + 3, 8 * sizeof(DWORD));
    if (cb >= 44) pmc[10] = vm[9];                      /* PrivateUsage: what the process has committed */
    if (cb >= 56) pmc[11] = vm[4] < vm[9] ? vm[4] : vm[9];      /* PrivateWorkingSetSize (Windows 10): not counted here - no more than either */
    return TRUE;
}
/* The same from the system's PSAPI, for programs that ask with a structure it
 * does not know: PrivateUsage came with XP SP2 (2000 and XP before that refuse
 * the larger structure - Chromium's way for Windows 2000 asks for the short
 * one there), PrivateWorkingSetSize and SharedCommitUsage with Windows 10. */
BOOL rexps_memory_asked(BOOL (WINAPI *f)(HANDLE, PVOID, DWORD), HANDLE p, DWORD *pmc, DWORD cb)
{
    const DWORD old = 8 + 8 * (DWORD)sizeof(SIZE_T); SIZE_T *v = (SIZE_T *)(pmc + 2);
    if (!pmc || cb <= old) return f(p, pmc, cb);
    memset((BYTE *)pmc + old, 0, cb - old);
    if (!f(p, pmc, cb) && !f(p, pmc, old)) return FALSE;
    if (cb >= old + sizeof(SIZE_T) && !v[8]) v[8] = v[6];                                /* PagefileUsage: the same number */
    if (cb >= old + 2 * sizeof(SIZE_T) && !v[9]) v[9] = v[1] < v[8] ? v[1] : v[8];
    return TRUE;
}
/* "C:\dir\file" as the device path PSAPI gives ("\Device\Harddisk0\Partition1\dir\file");
 * unchanged where the system has no device names (Windows 9x) */
static DWORD dos_to_device(const WCHAR *dos, WCHAR *buf, DWORD n)
{
    typedef DWORD (WINAPI *QDD)(LPCSTR, LPSTR, DWORD);
    QDD q = (QDD)k32_29("QueryDosDeviceA"); char drv[3], dev[MAX_PATH]; DWORD k = 0, i;
    dev[0] = 0;
    if (q && dos[0] && dos[1] == ':') {
        drv[0] = (char)dos[0]; drv[1] = ':'; drv[2] = 0;
        if (q(drv, dev, sizeof dev)) dos += 2; else dev[0] = 0;
    }
    for (i = 0; dev[i] && k < n - 1; i++) buf[k++] = (WCHAR)(unsigned char)dev[i];
    for (i = 0; dos[i] && k < n - 1; i++) buf[k++] = dos[i];
    buf[k] = 0;
    return k;
}
DWORD rexps_image_name(HANDLE p, WCHAR *buf, DWORD n)
{
    WCHAR path[MAX_PATH];
    if (!buf || !n) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return 0; }
    if (!rexps_module_name(p, NULL, path, MAX_PATH, 0)) return 0;
    return dos_to_device(path, buf, n);
}
DWORD rexps_mapped_name(HANDLE p, void *addr, WCHAR *buf, DWORD n)
{
    typedef LONG (WINAPI *NQVM)(HANDLE, PVOID, int, PVOID, ULONG, PULONG);
    NQVM q = (GetVersion() & 0x80000000UL) ? NULL : (NQVM)nt_29("NtQueryVirtualMemory");
    RX29_TAB mods; DWORD pid, i, k = 0;
    if (!buf || !n) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return 0; }
    if (q) {                                            /* MemoryMappedFilenameInformation, where the system knows the class */
        struct { struct { USHORT Length, MaximumLength; WCHAR *Buffer; } us; WCHAR text[MAX_PATH + 32]; } nm; ULONG ret = 0;
        memset(&nm, 0, sizeof nm);
        if (q(p, addr, 2, &nm, sizeof nm - sizeof(WCHAR), &ret) >= 0 && nm.us.Buffer && nm.us.Length) {
            DWORD c = nm.us.Length / sizeof(WCHAR);
            for (; k < c && k < n - 1; k++) buf[k] = nm.us.Buffer[k];
            buf[k] = 0;
            return k;
        }
    }
    pid = pid_of(p);
    if (!pid || !mods_any(pid, &mods)) return 0;
    for (i = 0; i < mods.n; i++) {
        RX29_MEW *w = (RX29_MEW *)mods.p + i;
        if ((BYTE *)addr >= w->modBaseAddr && (BYTE *)addr < w->modBaseAddr + w->modBaseSize) { k = dos_to_device(w->szExePath, buf, n); break; }
    }
    tab_free(&mods);
    if (!k) SetLastError(ERROR_FILE_INVALID);           /* not an image; other mapped files cannot be named here */
    return k;
}
BOOL rexps_empty_ws(HANDLE p)
{
    typedef BOOL (WINAPI *P)(HANDLE, SIZE_T, SIZE_T);
    P f = (P)k32_29("SetProcessWorkingSetSize");
    if (!f) { SetLastError(ERROR_NOT_SUPPORTED); return FALSE; }
    return f(p, (SIZE_T)-1, (SIZE_T)-1);
}

/* ======================================================================== */
/*  NtQuerySystemInformation(SystemProcessInformation) in the Windows 2000+ layout */
/* ======================================================================== */
#define NEW_HDR      0xB8
#define ST_INFO_LEN  ((LONG)0xC0000004L)        /* STATUS_INFO_LENGTH_MISMATCH */
#define ST_NOTIMPL   ((LONG)0xC0000002L)        /* STATUS_NOT_IMPLEMENTED */
#define ST_NOMEM     ((LONG)0xC0000017L)        /* STATUS_NO_MEMORY */
static int old_layout_host(void)                /* Windows NT before 2000 */
{
    DWORD v = GetVersion();
    return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) < 5 && sizeof(void *) == 4;
}
int rexsh_sysinfo_override(const char *name)    /* asked by RexWantsOverride (shimapi17.c) */
{
    return old_layout_host() && !rexl_ncmp(name, "NtQuerySystemInformation");
}
static DWORD name_room(DWORD bytes) { return (bytes + sizeof(WCHAR) + 7) & ~7UL; }
/* the process list of NT 3.1 gives the System process (id 7) no image name
 * - Windows NT 4.0 and later call it "System", and programs show an unnamed
 * one as the idle process (measured: Process Explorer listed "System Idle
 * Process" twice on NT 3.1) */
static const WCHAR g_sysname[] = L"System";
#define SYS_NAME_LEN 12
/* NT 3.x: how many handles each process has, counted in the list of all handles (class 16): the process list has no such
 * number before NT 4.0, and Task Manager showed 0.  NULL: not to be had */
static BYTE *handles3(DWORD *n)
{
    typedef LONG (WINAPI *Q)(int, PVOID, ULONG, PULONG); Q q = (Q)nt_29("NtQuerySystemInformation"); ULONG len = 0x8000, r = 0; BYTE *b; LONG st; int i;
    *n = 0; if (!q) return NULL;
    for (i = 0; i < 6; i++) {
        b = (BYTE *)HeapAlloc(GetProcessHeap(), 0, len); if (!b) return NULL;
        st = q(16, b, len, &r); if (st >= 0) { *n = *(DWORD *)b; if (*n > (len - 4) / 24) *n = (len - 4) / 24; return b; }
        HeapFree(GetProcessHeap(), 0, b); if (st != ST_INFO_LEN) return NULL;
        len = r > len ? r + 0x1000 : len * 2;
    }
    return NULL;
}
static LONG procs_from_nt(BYTE *out, ULONG len, ULONG *ret)
{
    DWORD rlen = 0, off, need = 0, o = 0; BYTE *raw = sysprocs(&rlen); int nt3 = LOBYTE(LOWORD(GetVersion())) < 4; BYTE *hs = NULL; DWORD nh = 0, j, k;
    if (!raw) return ST_NOMEM;
    if (!sp_layout_ok(raw, rlen)) { HeapFree(GetProcessHeap(), 0, raw); return ST_NOTIMPL; }
    for (off = 0; ; ) {                                 /* how much room the converted list takes */
        DWORD l = sp_len(raw, rlen, off), n;
        if (!l) break;
        n = RD(raw + off, SP_NTHREADS);
        if (SP_THREADS + n * ST_SIZE > l) n = (l - SP_THREADS) / ST_SIZE;
        need += NEW_HDR + n * ST_SIZE + name_room(*(WORD *)(raw + off + SP_NAME) ? *(WORD *)(raw + off + SP_NAME) : SYS_NAME_LEN);
        if (!RD(raw + off, 0)) break;
        off += l;
    }
    if (ret) *ret = need;
    if (len < need || !out) { HeapFree(GetProcessHeap(), 0, raw); return ST_INFO_LEN; }
    if (nt3) hs = handles3(&nh);
    for (off = 0; ; ) {
        DWORD l = sp_len(raw, rlen, off), n, size; const BYTE *e = raw + off; BYTE *d = out + o;
        WORD nl; const BYTE *nm; int last;
        if (!l) break;
        n = RD(e, SP_NTHREADS);
        if (SP_THREADS + n * ST_SIZE > l) n = (l - SP_THREADS) / ST_SIZE;
        nl = *(WORD *)(e + SP_NAME); nm = (const BYTE *)(ULONG_PTR)RD(e, SP_NAME + 4);
        if (!(nl && nm >= raw && nm + nl <= raw + rlen)) nl = 0;
        if (!nl && RD(e, SP_PID)) { nm = (const BYTE *)g_sysname; nl = SYS_NAME_LEN; }   /* NT 3.1's System process: no name */
        size = NEW_HDR + n * ST_SIZE + name_room(nl);
        last = !RD(e, 0);
        memset(d, 0, size);
        memcpy(d, e, SP_THREADS);                       /* the header both layouts share */
        RD(d, SP_NTHREADS) = n;
        /* +4Ch handle count (NT 4.0); what NT 3.x keeps at +4Ch ... +57h was not identified: 0 (the count: handles3).
         * +50h session id, +54h process key: not on these systems */
        memset(d + (nt3 ? 0x4C : 0x50), 0, nt3 ? 12 : 8);
        if (hs) { for (j = k = 0; j < nh; j++) if (RD(hs + 4, 24 * j) == RD(e, SP_PID)) k++; RD(d, 0x4C) = k; }
        memcpy(d + NEW_HDR, e + SP_THREADS, n * ST_SIZE);
        *(WORD *)(d + SP_NAME) = nl; *(WORD *)(d + SP_NAME + 2) = nl ? (WORD)(nl + sizeof(WCHAR)) : 0;
        if (nl) { BYTE *t = d + NEW_HDR + n * ST_SIZE; memcpy(t, nm, nl); RD(d, SP_NAME + 4) = (DWORD)(ULONG_PTR)t; }
        else RD(d, SP_NAME + 4) = 0;
        RD(d, 0) = last ? 0 : size;
        o += size;
        if (last) break;
        off += l;
    }
    HeapFree(GetProcessHeap(), 0, raw); if (hs) HeapFree(GetProcessHeap(), 0, hs);
    return 0;
}
/* SystemFileCacheInformation: NT 3.x fills three numbers (measured on 3.1: 12 bytes come back), Windows 2000's Task Manager
 * reads the sixth, the size in pages, and took what lay on its stack for "System Cache" */
static LONG cache_21(BYTE *out, ULONG len, ULONG *ret)
{
    typedef LONG (WINAPI *Q)(int, PVOID, ULONG, PULONG); Q q = (Q)nt_29("NtQuerySystemInformation"); DWORD b[16]; ULONG r = 0, n; LONG st; SYSTEM_INFO si;
    memset(b, 0, sizeof b); st = q(21, b, 36, &r); if (st < 0) st = q(21, b, 20, &r); if (st < 0) return st;
    GetSystemInfo(&si); if (!b[5]) b[5] = b[0] / si.dwPageSize; if (!b[6]) b[6] = b[1] / si.dwPageSize;
    n = len < 36 ? len : 36; if (out) memcpy(out, b, n); if (ret) *ret = n;
    return 0;
}
static LONG procs_from_toolhelp(BYTE *out, ULONG len, ULONG *ret)
{
    typedef HANDLE (WINAPI *CTS)(DWORD, DWORD); typedef BOOL (WINAPI *PF)(HANDLE, RX29_PEA *); typedef BOOL (WINAPI *TF)(HANDLE, RX29_TE *);
    CTS cts = (CTS)k32_29("CreateToolhelp32Snapshot");
    PF pf = (PF)k32_29("Process32First"), pn = (PF)k32_29("Process32Next");
    TF tf = (TF)k32_29("Thread32First"), tn = (TF)k32_29("Thread32Next");
    RX29_TAB procs, thr; HANDLE s; RX29_PEA pe; RX29_TE te; BOOL ok; DWORD i, j, need = 0, o = 0; LONG st = 0;
    if (!cts || !pf || !pn || !tf || !tn) return ST_NOTIMPL;
    memset(&procs, 0, sizeof procs); procs.size = sizeof(RX29_PEA);
    memset(&thr, 0, sizeof thr); thr.size = sizeof(RX29_TE);
    s = cts(TH_PROCESS | TH_THREAD, 0);
    if (s == INVALID_HANDLE_VALUE) return ST_NOTIMPL;
    pe.dwSize = sizeof pe;
    for (ok = pf(s, &pe); ok; ok = pn(s, &pe)) { RX29_PEA *r = (RX29_PEA *)tab_add(&procs); if (!r) break; *r = pe; pe.dwSize = sizeof pe; }
    te.dwSize = sizeof te;
    for (ok = tf(s, &te); ok; ok = tn(s, &te)) { RX29_TE *r = (RX29_TE *)tab_add(&thr); if (!r) break; *r = te; te.dwSize = sizeof te; }
    CloseHandle(s);
    for (i = 0; i < procs.n; i++) {
        RX29_PEA *p = (RX29_PEA *)procs.p + i; const char *b = p->szExeFile, *c; DWORD n = 0;
        for (c = p->szExeFile; *c; c++) if (*c == '\\' || *c == '/') b = c + 1;       /* 9x gives the full path: the file name, as NT has it */
        memmove(p->szExeFile, b, lstrlenA(b) + 1);
        for (j = 0; j < thr.n; j++) if (((RX29_TE *)thr.p)[j].th32OwnerProcessID == p->th32ProcessID) n++;
        p->cntThreads = n;
        need += NEW_HDR + n * ST_SIZE + name_room((DWORD)lstrlenA(p->szExeFile) * sizeof(WCHAR));
    }
    if (ret) *ret = need;
    if (len < need || !out) st = ST_INFO_LEN;
    else
        for (i = 0; i < procs.n; i++) {
            RX29_PEA *p = (RX29_PEA *)procs.p + i; BYTE *d = out + o, *t; DWORD nl = (DWORD)lstrlenA(p->szExeFile) * sizeof(WCHAR);
            DWORD size = NEW_HDR + p->cntThreads * ST_SIZE + name_room(nl), k = 0;
            memset(d, 0, size);
            RD(d, SP_NTHREADS) = p->cntThreads; RD(d, SP_BASEPRI) = (DWORD)p->pcPriClassBase;
            RD(d, SP_PID) = rexpid_flip(p->th32ProcessID); RD(d, SP_PARENT) = rexpid_flip(p->th32ParentProcessID);
            for (j = 0; j < thr.n; j++) {
                RX29_TE *x = (RX29_TE *)thr.p + j;
                if (x->th32OwnerProcessID != p->th32ProcessID) continue;
                t = d + NEW_HDR + (k++) * ST_SIZE;
                RD(t, ST_OWNER) = rexpid_flip(x->th32OwnerProcessID); RD(t, ST_TID) = x->th32ThreadID;
                RD(t, 0x28) = (DWORD)(x->tpBasePri + x->tpDeltaPri); RD(t, ST_BASEPRI) = (DWORD)x->tpBasePri;
            }
            {                                                                       /* the memory it has committed, counted (rexps_memory_info) */
                HANDLE ph = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, p->th32ProcessID); DWORD m[10];
                if (ph) { if (rexps_memory_info(ph, m, sizeof m)) { RD(d, 0x64) = m[2]; RD(d, 0x68) = m[3]; RD(d, 0x7C) = m[8]; RD(d, 0x80) = m[9]; } CloseHandle(ph); }
            }
            t = d + NEW_HDR + p->cntThreads * ST_SIZE;
            if (nl) {
                MultiByteToWideChar(CP_ACP, 0, p->szExeFile, -1, (WCHAR *)t, (int)(nl / sizeof(WCHAR) + 1));
                *(WORD *)(d + SP_NAME) = (WORD)nl; *(WORD *)(d + SP_NAME + 2) = (WORD)(nl + sizeof(WCHAR)); RD(d, SP_NAME + 4) = (DWORD)(ULONG_PTR)t;
            }
            RD(d, 0) = i + 1 < procs.n ? size : 0;
            o += size;
        }
    tab_free(&procs); tab_free(&thr);
    return st;
}
/* NtQuerySystemInformation, class 16 (SystemHandleInformation): NT 3.1's
 * entries are 24 bytes - process id, a second process id (the creator's,
 * 0 for some of the system's), 0, then type, attributes, handle value,
 * object and access as in the 16-byte entry of NT 4.0 and later (measured:
 * 963 entries in 23116 bytes; HNDTEST).  Programs read the 16-byte entry
 * (Process Explorer's handle list stayed empty): the list is given in it. */
static LONG handles_16(LONG (WINAPI *q)(int, PVOID, ULONG, PULONG), BYTE *out, ULONG len, ULONG *ret)
{
    ULONG size = 0x10000, got = 0, n, i; BYTE *raw; LONG st;
    for (;;) {
        raw = (BYTE *)HeapAlloc(GetProcessHeap(), 0, size);
        if (!raw) return ST_NOMEM;
        got = 0; st = q(16, raw, size, &got);
        if (st >= 0) break;
        HeapFree(GetProcessHeap(), 0, raw);
        if (st != ST_INFO_LEN || size >= 0x4000000UL) return st;
        size *= 2;
    }
    n = *(ULONG *)raw;
    if (got < 4 || got > size || n == 0 || (got - 4) / n != 24 || (got - 4) % 24) {
        /* not the 24-byte form: the system's answer as it is */
        HeapFree(GetProcessHeap(), 0, raw);
        return q(16, out, len, ret);
    }
    if (ret) *ret = 4 + n * 16;
    if (!out || len < 4 + n * 16) { HeapFree(GetProcessHeap(), 0, raw); return ST_INFO_LEN; }
    *(ULONG *)out = n;
    for (i = 0; i < n; i++) {
        const BYTE *e = raw + 4 + i * 24; BYTE *d = out + 4 + i * 16;
        *(ULONG *)d = *(const ULONG *)e;                     /* process id */
        memcpy(d + 4, e + 12, 12);                           /* type, attributes, handle, object, access */
    }
    HeapFree(GetProcessHeap(), 0, raw);
    return 0;
}

int rexsh_sysclass(int cls, BYTE *b, ULONG len, PULONG ret, LONG *st);
int rexsh_sys9x(int cls, BYTE *b, ULONG len, PULONG ret, LONG *st);
REXAPI LONG WINAPI rex_NtQuerySystemInformation(int cls, PVOID buf, ULONG len, PULONG ret)
{
    typedef LONG (WINAPI *NQSI)(int, PVOID, ULONG, PULONG);
    NQSI q = (GetVersion() & 0x80000000UL) ? NULL : (NQSI)nt_29("NtQuerySystemInformation");
    if (cls == 5 && sizeof(void *) == 4) {
        if (!q) return procs_from_toolhelp((BYTE *)buf, len, ret);
        if (old_layout_host()) return procs_from_nt((BYTE *)buf, len, ret);
    }
    if (cls == 21 && q && buf && len > 12 && old_layout_host()) return cache_21((BYTE *)buf, len, ret);
    if (cls == 16 && q && sizeof(void *) == 4 && LOBYTE(LOWORD(GetVersion())) < 4)
        return handles_16(q, (BYTE *)buf, len, ret);
    if (q) {
        LONG st = q(cls, buf, len, ret), st2;
        if (st == (LONG)0xC0000003L && buf && rexsh_sysclass(cls, (BYTE *)buf, len, ret, &st2)) return st2;      /* a later class (shimapi216.c) */
        return st;
    }
    { LONG st; if (rexsh_sys9x(cls, (BYTE *)buf, len, ret, &st)) return st; }                 /* Windows 9x (shimapi381.c) */
    if (ret) *ret = 0;
    return ST_NOTIMPL;
}
