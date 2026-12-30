/*
 * rexcore.c - REXCORE.DLL runtime compatibility layer
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * REXCORE is force-loaded into a patched application (REXPATCH adds it as an
 * import dependency).  On load it:
 *
 *   - reads the per-application profile  <exe>.RXP  (or %REX_PROFILE%),
 *   - spoofs GetVersion / GetVersionExA / GetVersionExW when the profile asks
 *     the app to believe it is running on a newer Windows, and
 *   - wraps GetProcAddress so dynamically-resolved modern APIs that the host
 *     lacks are served from REXSHIM.DLL instead of returning NULL.
 *
 * All hooking is import-address-table patching on the main module, which works
 * identically from NT 3.1 to XP x64 without cross-process injection.
 */
#include <windows.h>
#include <stdlib.h>
#include <string.h>
#include "rex.h"
#include "rexwide9.h"
#include "rexpid.h"
#include "rexppid.h"
#include "rexlegacy.h"
/* names compared without a look at capital letters, without the heap: the reasons are in src/shim/shimhost.h */
static int rexc_cmpia(LPCSTR a, LPCSTR b)
{
    LPCSTR p = a, q = b; int x, y;
    if (!a || !b) return (lstrcmpiA)(a, b);
    for (;; p++, q++) {
        x = (unsigned char)*p; y = (unsigned char)*q;
        if ((x | y) & 0x80) return (lstrcmpiA)(a, b);
        if (x >= 'A' && x <= 'Z') x += 32;
        if (y >= 'A' && y <= 'Z') y += 32;
        if (x != y) return x < y ? -1 : 1;
        if (!x) return 0;
    }
}
#define lstrcmpiA(a, b) rexc_cmpia(a, b)
#include "rexcd.h"
#include "rexclass.h"
#include "rexwdir.h"
#include "rexexst.h"
#include "rexini.h"
#include "rexstr.h"
#include "rexdlls.h"
#include "rexordmap.h"
#include "rexosver.h"
#include "rexbat.h"
#include "rexsep.h"

static int  follow_on(void);                                   /* REX_LDR: see below */
static int  child_exe_a(LPCSTR app, LPCSTR cmd, char *out);
static int own_child(const char *f);
static void add_args(const char *args);
static DWORD first_flags(const char *f, DWORD flags);
static void first_init(void);
static int has_rex_sec(const char *path);
static int fresh_again(const char *file);
static void follow_prep_a(const char *file);
static const char *cd_twin(const char *file);
static const char *winshadow_a(const char *name, char *out);

/* Fallbacks for older SDK headers (e.g. Open Watcom's) that omit these. */
#ifndef IMAGE_ORDINAL_FLAG
#  ifdef _WIN64
#    define IMAGE_ORDINAL_FLAG 0x8000000000000000ULL
#  else
#    define IMAGE_ORDINAL_FLAG 0x80000000UL
#  endif
#endif
#ifndef IMAGE_DOS_SIGNATURE
#  define IMAGE_DOS_SIGNATURE 0x5A4D
#endif
#ifndef IMAGE_NT_SIGNATURE
#  define IMAGE_NT_SIGNATURE 0x00004550UL
#endif
#ifndef IMAGE_DIRECTORY_ENTRY_IMPORT
#  define IMAGE_DIRECTORY_ENTRY_IMPORT 1
#endif

/* ---- spoof configuration (filled from the profile) ---------------------- */
/* The compatibility mode: g_os is the Windows version reported to the program
 * while g_spoof_on is set (see rexosver.h for where it comes from). */
static REX_OSVER g_os;
static int   g_spoof_on = 0;
/* ChildArgs: switches added to the command line of every child process that
 * runs this same program (profile [RetroExtender] ChildArgs=) */
static WCHAR g_childargs[256];
static HMODULE g_shim = NULL;
static HMODULE g_uni = NULL;

/* saved originals */
static DWORD (WINAPI *p_GetVersion)(void)                        = NULL;
static BOOL  (WINAPI *p_GetVersionExA)(LPOSVERSIONINFOA)         = NULL;
static BOOL  (WINAPI *p_GetVersionExW)(LPOSVERSIONINFOW)         = NULL;
static FARPROC (WINAPI *p_GetProcAddress)(HMODULE, LPCSTR)       = NULL;

/* ---- IAT patch helper --------------------------------------------------- */
/* A slot that a later descriptor fills as well: rexpe.c gave that import to
 * another DLL, and the name in this descriptor is only the keeper's.  (On
 * NT 4.0 Process Explorer's keeper was CreateFileW: every import REXSHIM and
 * REXCORE had taken over was called as CreateFileW, LoadLibraryExW first.) */
static int slot_taken(unsigned char *base, IMAGE_IMPORT_DESCRIPTOR *imp, void **slot)
{
    for (imp++; imp->Name; imp++) {
        IMAGE_THUNK_DATA *oft, *ft;
        if (!imp->FirstThunk || !imp->OriginalFirstThunk) continue;
        ft  = (IMAGE_THUNK_DATA *)(base + imp->FirstThunk);
        oft = (IMAGE_THUNK_DATA *)(base + imp->OriginalFirstThunk);
        for (; oft->u1.Function && (void **)&ft->u1.Function <= slot; oft++, ft++)
            if ((void **)&ft->u1.Function == slot) return 1;
    }
    return 0;
}

static void *patch_iat(HMODULE mod, const char *dllhint,
                       const char *func, void *newfn)
{
    unsigned char *base = (unsigned char *)mod;
    IMAGE_DOS_HEADER *dos = (IMAGE_DOS_HEADER *)base;
    IMAGE_NT_HEADERS *nt;
    IMAGE_IMPORT_DESCRIPTOR *imp;
    DWORD imprva;
    void *original = NULL;
    (void)dllhint;

    if (!mod || dos->e_magic != IMAGE_DOS_SIGNATURE) return NULL;
    nt = (IMAGE_NT_HEADERS *)(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return NULL;
    imprva = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress;
    if (!imprva) return NULL;
    imp = (IMAGE_IMPORT_DESCRIPTOR *)(base + imprva);

    for (; imp->Name; imp++) {
        IMAGE_THUNK_DATA *oft, *ft;
        if (!imp->FirstThunk) continue;
        ft  = (IMAGE_THUNK_DATA *)(base + imp->FirstThunk);
        if (!imp->OriginalFirstThunk) {
            /* no name table (UPX and other packers, some old linkers): the
             * loader has already overwritten FirstThunk with addresses, so
             * the names are gone - find the slots by the address instead */
            HMODULE dm = GetModuleHandleA((const char *)(base + imp->Name));
            FARPROC target = dm ? GetProcAddress(dm, func) : NULL;
            if (!target) continue;
            for (; ft->u1.Function; ft++) {
                DWORD old;
                void **slot = (void **)&ft->u1.Function;
                if (*slot != (void *)target) continue;
                if (VirtualProtect(slot, sizeof(void *), PAGE_READWRITE, &old)) {
                    original = *slot;
                    *slot = newfn;
                    VirtualProtect(slot, sizeof(void *), old, &old);
                }
            }
            continue;
        }
        oft = (IMAGE_THUNK_DATA *)(base + imp->OriginalFirstThunk);
        for (; oft->u1.Function; oft++, ft++) {
            IMAGE_IMPORT_BY_NAME *ibn;
            if (oft->u1.Ordinal & IMAGE_ORDINAL_FLAG) continue;
            ibn = (IMAGE_IMPORT_BY_NAME *)(base + oft->u1.AddressOfData);
            if (lstrcmpiA((const char *)ibn->Name, func) == 0) {
                DWORD old;
                void **slot = (void **)&ft->u1.Function;
                if (slot_taken(base, imp, slot)) continue;
                if (ft->u1.Function == oft->u1.Function) continue;      /* the loader has not been here yet and reads it as a name of the file (NT 3.1, see early_open) */
                if (VirtualProtect(slot, sizeof(void *), PAGE_READWRITE, &old)) {
                    original = *slot;
                    *slot = newfn;
                    VirtualProtect(slot, sizeof(void *), old, &old);
                }
            }
        }
    }
    return original;
}

/* ---- spoof implementations --------------------------------------------- */
static DWORD WINAPI my_GetVersion(void)
{
    if (g_spoof_on) {
        /* NT: build number in the high word; DOS-based: 0xC000 there (95: 0xC0000004) */
        DWORD v = (g_os.major & 0xFF) | ((DWORD)(g_os.minor & 0xFF) << 8);
        if (g_os.plat == 2) v |= (g_os.build & 0x7FFF) << 16;
        else                v |= 0xC0000000UL;
        return v;
    }
    return p_GetVersion ? p_GetVersion() : 0;
}
/* dwBuildNumber as GetVersionEx gives it: the DOS-based systems put the
 * version into the high word (98 SE: 0x040A08AE) */
static DWORD spoof_build(void)
{
    if (g_os.plat == 1) return (g_os.build & 0xFFFF) | ((DWORD)g_os.major << 24) | ((DWORD)g_os.minor << 16);
    return g_os.build;
}
/* the OSVERSIONINFOEX tail behind szCSDVersion: service pack, suite, product type */
static void spoof_tail(BYTE *vi, DWORD want, DWORD base)
{
    if (want <= base) return;
    memset(vi + base, 0, want - base);
    if (want >= base + 2) *(WORD *)(vi + base) = g_os.sp;
    if (want >= base + 6 && g_os.plat == 2 && (g_os.major > 5 || (g_os.major == 5 && g_os.minor >= 1)) && g_os.product == 1)
        *(WORD *)(vi + base + 4) = 0x0100;                  /* VER_SUITE_SINGLEUSERTS */
    if (want >= base + 7 && g_os.plat == 2) vi[base + 6] = g_os.product;
}
static void apply_spoof_osviA(LPOSVERSIONINFOA vi)
{
    DWORD want = vi->dwOSVersionInfoSize;
    vi->dwMajorVersion = g_os.major;
    vi->dwMinorVersion = g_os.minor;
    vi->dwBuildNumber  = spoof_build();
    vi->dwPlatformId   = g_os.plat;
    { const char *c = g_os.csd ? g_os.csd : ""; int i;      /* no lstrcpyn on NT 3.1 */
      for (i = 0; i < 127 && c[i]; i++) vi->szCSDVersion[i] = c[i];
      vi->szCSDVersion[i] = 0; }
    spoof_tail((BYTE *)vi, want, sizeof(OSVERSIONINFOA));
}
/* GetVersionEx on every host:
 *  - Windows NT 3.1 has no GetVersionEx at all (it arrived with NT 3.5): the
 *    answer is built from GetVersion();
 *  - before NT 4.0 SP6 / Windows 2000 only the plain OSVERSIONINFO size is
 *    accepted: an OSVERSIONINFOEX request is answered from the plain call,
 *    with the service pack parsed from szCSDVersion and wProductType =
 *    VER_NT_WORKSTATION;
 *  - Windows 9x: GetVersionExW is a stub, the wide form is filled from A. */
static int sp_of_a(const char *csd)
{
    const char *p = csd; int n = 0;
    while (*p && (*p < '0' || *p > '9')) p++;
    while (*p >= '0' && *p <= '9') n = n * 10 + (*p++ - '0');
    return n;
}
static BOOL base_osvi_a(OSVERSIONINFOA *a)
{
    DWORD v;
    a->dwOSVersionInfoSize = sizeof *a;
    if (p_GetVersionExA && p_GetVersionExA(a)) return TRUE;
    v = p_GetVersion ? p_GetVersion() : GetVersion();
    memset(a, 0, sizeof *a);
    a->dwOSVersionInfoSize = sizeof *a;
    a->dwMajorVersion = LOBYTE(LOWORD(v)); a->dwMinorVersion = HIBYTE(LOWORD(v));
    if (v & 0x80000000UL) { a->dwPlatformId = 1; a->dwBuildNumber = 0; }
    else { a->dwPlatformId = 2; a->dwBuildNumber = HIWORD(v) & 0x7FFF; }
    return TRUE;
}
static void ex_tail(BYTE *vi, DWORD want, DWORD base, int sp, int is9x)
{
    /* wServicePackMajor, wServicePackMinor, wSuiteMask, wProductType, wReserved */
    if (want <= base) return;
    memset(vi + base, 0, want - base);
    if (want >= base + 2) *(WORD *)(vi + base) = (WORD)sp;
    if (want >= base + 7 && !is9x) vi[base + 6] = 1;      /* VER_NT_WORKSTATION */
}
static BOOL WINAPI my_GetVersionExA(LPOSVERSIONINFOA vi)
{
    BOOL r = FALSE; DWORD want;
    if (!vi) return FALSE;
    want = vi->dwOSVersionInfoSize;
    if (want != sizeof(OSVERSIONINFOA) && want != sizeof(OSVERSIONINFOA) + 8) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }   /* (no other size, as later systems have it) */
    if (p_GetVersionExA) r = p_GetVersionExA(vi);
    if (!r) {
        OSVERSIONINFOA a;
        if (!base_osvi_a(&a)) return FALSE;
        memcpy(vi, &a, sizeof a);
        vi->dwOSVersionInfoSize = want;
        ex_tail((BYTE *)vi, want, sizeof(OSVERSIONINFOA), sp_of_a(a.szCSDVersion), a.dwPlatformId != 2);
        r = TRUE;
    }
    if (r && g_spoof_on) apply_spoof_osviA(vi);
    return r;
}
static BOOL WINAPI my_GetVersionExW(LPOSVERSIONINFOW vi)
{
    BOOL r = FALSE; DWORD want;
    if (!vi) return FALSE;
    want = vi->dwOSVersionInfoSize;
    if (want != sizeof(OSVERSIONINFOW) && want != sizeof(OSVERSIONINFOW) + 8) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    if (!(GetVersion() & 0x80000000UL) && p_GetVersionExW) r = p_GetVersionExW(vi);
    if (!r) {
        OSVERSIONINFOA a; int i;
        if (!base_osvi_a(&a)) return FALSE;
        vi->dwMajorVersion = a.dwMajorVersion; vi->dwMinorVersion = a.dwMinorVersion;
        vi->dwBuildNumber = a.dwBuildNumber; vi->dwPlatformId = a.dwPlatformId;
        for (i = 0; i < 127 && a.szCSDVersion[i]; i++)
            vi->szCSDVersion[i] = (WCHAR)(unsigned char)a.szCSDVersion[i];
        vi->szCSDVersion[i] = 0;
        ex_tail((BYTE *)vi, want, sizeof(OSVERSIONINFOW), sp_of_a(a.szCSDVersion), a.dwPlatformId != 2);
        r = TRUE;
    }
    if (r && g_spoof_on) {
        const char *c = g_os.csd ? g_os.csd : ""; int i;
        vi->dwMajorVersion = g_os.major;
        vi->dwMinorVersion = g_os.minor;
        vi->dwBuildNumber  = spoof_build();
        vi->dwPlatformId   = g_os.plat;
        for (i = 0; i < 127 && c[i]; i++) vi->szCSDVersion[i] = (WCHAR)(unsigned char)c[i];
        vi->szCSDVersion[i] = 0;
        spoof_tail((BYTE *)vi, want, sizeof(OSVERSIONINFOW));
    }
    return r;
}
static FARPROC override_of(LPCSTR name);
/* An export that is a forwarder ("KERNEL32.InitializeCriticalSectionEx" -
 * what the api-ms-win-* contract DLLs a program ships consist of): Windows
 * NT 3.1's GetProcAddress does not follow forwarders and returns a bogus
 * value.  REXCORE reads the export table itself and resolves the forwarder
 * through itself (so a missing target still reaches REXSHIM). */
static FARPROC WINAPI my_GetProcAddress(HMODULE mod, LPCSTR name);
static DWORD exp_rva(HMODULE mod, LPCSTR name, IMAGE_DATA_DIRECTORY **dir)      /* a named export's place in the module, read from its table; 0: none */
{
    BYTE *b = (BYTE *)mod; IMAGE_NT_HEADERS *nt; IMAGE_DATA_DIRECTORY *d;
    IMAGE_EXPORT_DIRECTORY *ed; DWORD *names; DWORD i, lo = 0, hi; int c;
    if (!b || IsBadReadPtr(b, 0x40) || *(WORD *)b != 0x5A4D) return 0;
    nt = (IMAGE_NT_HEADERS *)(b + *(LONG *)(b + 0x3C));
    if (IsBadReadPtr(nt, sizeof *nt) || nt->Signature != 0x4550) return 0;
    *dir = d = &nt->OptionalHeader.DataDirectory[0];
    if (!d->VirtualAddress || !d->Size) return 0;
    ed = (IMAGE_EXPORT_DIRECTORY *)(b + d->VirtualAddress);
    names = (DWORD *)(b + ed->AddressOfNames);
    for (hi = ed->NumberOfNames; lo < hi; ) {      /* (the names are sorted, as the system's own search needs them) */
        i = (lo + hi) / 2; c = rexl_ncmp(name, (const char *)(b + names[i]));
        if (!c) return ((DWORD *)(b + ed->AddressOfFunctions))[((WORD *)(b + ed->AddressOfNameOrdinals))[i]];
        if (c < 0) hi = i; else lo = i + 1;
    }
    return 0;
}
static int fwd_of(HMODULE mod, LPCSTR name, char *dll, int dn, char *fn, int fnn)
{
    IMAGE_DATA_DIRECTORY *d; DWORD rva = exp_rva(mod, name, &d);
    const char *f, *dot; int k;
    if (!rva || rva < d->VirtualAddress || rva >= d->VirtualAddress + d->Size) return 0;   /* real code */
    f = (const char *)mod + rva;
    dot = f; while (*dot && *dot != '.') dot++;
    if (!*dot || dot - f + 5 >= dn) return 0;
    for (k = 0; f + k < dot; k++) dll[k] = f[k];
    lstrcpyA(dll + k, ".DLL");
    for (k = 0; dot[1 + k] && k < fnn - 1; k++) fn[k] = dot[1 + k];
    fn[k] = 0;
    return 1;
}

/* A DLL the host lacks that LoadLibrary gave REXSHIM for (ll_standin): the
 * name asked for last.  An import by ordinal of it then means that DLL's
 * function with that number, not REXSHIM's export with the number (REXSHIM's
 * ordinals mean nothing).  Measured: Mozilla's Firefox installer (a UPX-packed
 * 7-Zip SFX, so its imports are resolved at run time) delay-loads OLEAUT32 by
 * ordinal 4, SysAllocStringLen - on NT 3.1 REXSHIM's ordinal 4 is another
 * function, and the SFX wrote through what it returned (access violation). */
static char g_standin_last[64];
#ifdef __WATCOMC__
#define REX_CALLER NULL                 /* Open Watcom: no return-address builtin; the program's own table and the last name */
#else
#define REX_CALLER __builtin_return_address(0)
#endif
static void rexc_trace(const char *what, const char *detail, DWORD a, DWORD b);
#include "rexcalls.h"
static void dlst_go(void); static int modof(DWORD a, char *name, int cb, DWORD *off);
static void home_init(void);
static FARPROC my_GetProcAddress0(HMODULE mod, LPCSTR name);
static HMODULE shadow_real(HMODULE h);
static HMODULE shadow_of(HMODULE m);
static const char *standin_dll_in(HMODULE img, HMODULE shim, unsigned ord)
{
    BYTE *b = (BYTE *)img; IMAGE_NT_HEADERS *nt; IMAGE_DATA_DIRECTORY *d; DWORD k, ib;
    const char *hit = NULL;
    if (!b || IsBadReadPtr(b, 0x40) || *(WORD *)b != 0x5A4D) return NULL;
    nt = (IMAGE_NT_HEADERS *)(b + *(LONG *)(b + 0x3C));
    if (IsBadReadPtr(nt, sizeof *nt) || nt->Signature != 0x4550) return NULL;
    if (nt->OptionalHeader.NumberOfRvaAndSizes <= 13) return NULL;
    d = &nt->OptionalHeader.DataDirectory[13];
    if (!d->VirtualAddress) return NULL;
    ib = nt->OptionalHeader.ImageBase;
    for (k = 0; k < 64; k++) {
        DWORD *dd = (DWORD *)(b + d->VirtualAddress + k * 32), adj, *ints, j;
        const char *dn; HMODULE *hm;
        if (IsBadReadPtr(dd, 32) || (!dd[1] && !dd[3])) break;
        adj = (dd[0] & 1) ? 0 : ib;                     /* VC6 descriptors hold addresses */
        dn = (const char *)(b + (dd[1] - adj));
        hm = (HMODULE *)(b + (dd[2] - adj));
        ints = (DWORD *)(b + (dd[4] - adj));
        if (IsBadReadPtr(hm, sizeof *hm) || *hm != shim || IsBadReadPtr(dn, 2)) continue;
        for (j = 0; j < 4096 && !IsBadReadPtr(ints + j, 4) && ints[j]; j++)
            if ((ints[j] & 0x80000000UL) && (ints[j] & 0xFFFF) == ord) {
                if (hit && lstrcmpiA(hit, dn)) return NULL;   /* two such DLLs import it: ambiguous */
                hit = dn; break;
            }
    }
    return hit;
}
static FARPROC standin_ord(HMODULE mod, unsigned ord, void *caller)
{
    const char *dll = NULL; char b[64]; int i, n;
    MEMORY_BASIC_INFORMATION mi;
    if (caller && VirtualQuery(caller, &mi, sizeof mi)) dll = standin_dll_in((HMODULE)mi.AllocationBase, mod, ord);
    if (!dll) dll = standin_dll_in(GetModuleHandleA(NULL), mod, ord);
    if (!dll && g_standin_last[0]) dll = g_standin_last;
    if (!dll) return NULL;
    for (n = 0; dll[n] && n < 59; n++) b[n] = dll[n];
    b[n] = 0;
    for (i = 0; i < n; i++) if (b[i] == '.') break;
    if (i == n) lstrcpyA(b + n, ".DLL");
    for (i = 0; i < REX_ORDMAP_COUNT; i++)
        if (g_ordmap[i].ord == ord && !lstrcmpiA(b, g_ordmap[i].dll))
            return p_GetProcAddress(mod, g_ordmap[i].name);
    rexc_trace("ordinal of a stand-in DLL with no known name", b, ord, 0);
    return NULL;                                       /* never REXSHIM's export of that number */
}
/* What GetProcAddress gave for a name before.  Only for the modules that were
 * there when the process started: they are never unloaded, so the answer
 * stays right.  (Every C runtime since Visual C++ 2005 asks KERNEL32 for the
 * same four fiber-storage functions again and again, in every DLL it is
 * linked into, for every thread that starts or ends.) */
#define GPC_N   1024                                   /* a power of two */
#define GPC_LEN 36
typedef struct { volatile HMODULE mod; volatile FARPROC r; volatile char name[GPC_LEN]; } GPC;
static GPC g_gpc[GPC_N]; static LONG g_gpcw;
static HMODULE g_perm[256]; static int g_nperm = -1;
static void perm_modules(void)                         /* called once, when the process starts */
{
    MEMORY_BASIC_INFORMATION mi; BYTE *p = (BYTE *)0x10000; int n = 0;
    while ((ULONG_PTR)p < 0x7FFE0000UL && n < 256 && VirtualQuery(p, &mi, sizeof mi) == sizeof mi && mi.RegionSize) {
        if (mi.State == MEM_COMMIT && mi.AllocationBase == mi.BaseAddress && !IsBadReadPtr(mi.BaseAddress, 0x40) &&
            *(WORD *)mi.BaseAddress == IMAGE_DOS_SIGNATURE) g_perm[n++] = (HMODULE)mi.BaseAddress;
        p = (BYTE *)mi.BaseAddress + mi.RegionSize;
    }
    g_nperm = n;
}
#ifndef _WIN64
/* The files a program opens through the C library of the system (CRTDLL.DLL: fopen, _stat, _findfirst ...) on Windows NT 3.1:
 * that DLL calls KERNEL32 itself and knows nothing of the long names RetroExtender keeps for the FAT drives there (measured:
 * Aura, a browser bound to CRTDLL, found none of its fonts - assets\\fonts\\liberation\\AuraSans-Regular.ttf - and showed pages
 * without a letter).  In this process its imports go where the program's own calls go. */
static FARPROC WINAPI my_GetProcAddress(HMODULE mod, LPCSTR name);
static void crt31_files(void)
{
    static const char *const F[] = { "CreateFileA", "GetFileAttributesA", "SetFileAttributesA", "DeleteFileA", "MoveFileA", "CreateDirectoryA", "RemoveDirectoryA",
        "FindFirstFileA", "FindNextFileA", "FindClose", "SetCurrentDirectoryA", "GetCurrentDirectoryA", "GetFullPathNameA", "CreateProcessA", "LoadLibraryA" };
    DWORD v = GetVersion(); HMODULE k, c; int i, n = 0;
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3 || HIBYTE(LOWORD(v)) >= 50 || !(c = GetModuleHandleA("CRTDLL.DLL")) || !(k = GetModuleHandleA("KERNEL32.DLL"))) return;
    for (i = 0; i < (int)(sizeof F / sizeof F[0]); i++) {
        FARPROC f = my_GetProcAddress(k, F[i]);
        if (f && f != p_GetProcAddress(k, F[i]) && patch_iat(c, "kernel32.dll", F[i], (void *)f)) n++;
    }
    rexc_trace("CRTDLL: its file functions go through RetroExtender", "", (DWORD)n, 0);
}
#endif
#ifndef _WIN64
/* Windows NT 3.1: a prepared file gets its imports from its own start code (rexpe.c, build_iatrel).  A system fills all
 * of them before the first start code runs, and programs rely on it: SDL2.DLL (QEMU 7.2) asks libgcc for a function in
 * its start code, without importing it, libgcc calls libwinpthread, and neither has been started: CreateEvent went to
 * EnterCriticalSection, the name that keeps the place.  So the copying is done here for every file there is when the
 * process starts - REXCORE is the first to be started, the others import it - and for one loaded later when it is asked
 * for a function before its start, with the files it needs.  Each does it once (the flag). */
#define EARLY_MARK 0x50435852UL
static int early_pending(HMODULE m)
{
    BYTE *b = (BYTE *)m; IMAGE_NT_HEADERS *nt;
    if (!b || ((ULONG_PTR)b & 0xFFFF) || IsBadReadPtr(b, 0x40) || *(WORD *)b != IMAGE_DOS_SIGNATURE || *(DWORD *)(b + 0x28) != EARLY_MARK) return 0;
    nt = (IMAGE_NT_HEADERS *)(b + *(LONG *)(b + 0x3C));
    if (*(DWORD *)(b + 0x3C) > 0x1000 || IsBadReadPtr(nt, sizeof *nt) || nt->Signature != IMAGE_NT_SIGNATURE) return 0;
    if (*(DWORD *)(b + 0x2C) >= nt->OptionalHeader.SizeOfImage || *(DWORD *)(b + 0x30) >= nt->OptionalHeader.SizeOfImage - 3) return 0;
    return !IsBadReadPtr(b + *(DWORD *)(b + 0x30), 4) && !*(DWORD *)(b + *(DWORD *)(b + 0x30));
}
/* The loader is still at the imports of m: some of its lists hold what the file has.  An import that is a forwarded export makes NT 3.1's
 * loader load the other DLL and run every start code there is, in the middle of that work (UsbTray.exe, OLEPRO32 #253 -> OLEAUT32); what
 * is written into the lists then it takes for names of the file afterwards (c0000005 in NTDLL).  m's own start code does it later. */
static int early_open(HMODULE m)
{
    BYTE *b = (BYTE *)m; DWORD at = ((IMAGE_NT_HEADERS *)(b + *(LONG *)(b + 0x3C)))->OptionalHeader.DataDirectory[1].VirtualAddress; IMAGE_IMPORT_DESCRIPTOR *d;
    if (at) for (d = (IMAGE_IMPORT_DESCRIPTOR *)(b + at); d->Name; d++)
        if (d->OriginalFirstThunk && d->FirstThunk && *(DWORD *)(b + d->OriginalFirstThunk) && *(DWORD *)(b + d->OriginalFirstThunk) == *(DWORD *)(b + d->FirstThunk)) return 1;
    return 0;
}
static void early_one(HMODULE m) { ((void (*)(void))((BYTE *)m + *(DWORD *)((BYTE *)m + 0x2C)))(); }
static void early_needed(HMODULE m, int deep)
{
    BYTE *b = (BYTE *)m; IMAGE_IMPORT_DESCRIPTOR *d; DWORD at;
    if (!early_pending(m) || early_open(m)) return;
    early_one(m);
    at = ((IMAGE_NT_HEADERS *)(b + *(LONG *)(b + 0x3C)))->OptionalHeader.DataDirectory[1].VirtualAddress;
    if (at && deep < 32) for (d = (IMAGE_IMPORT_DESCRIPTOR *)(b + at); d->Name; d++) early_needed(GetModuleHandleA((const char *)(b + d->Name)), deep + 1);
}
static void early_imports(void)
{
    int i, n = 0;
    for (i = 0; i < g_nperm; i++) if (early_pending(g_perm[i]) && !early_open(g_perm[i])) { early_one(g_perm[i]); n++; }
    if (n) rexc_trace("imports filled in before the first start code", "", (DWORD)n, (DWORD)g_nperm);
}
#endif
static GPC *gpc_slot(HMODULE mod, LPCSTR name, int *hit)
{
    DWORD h = (DWORD)(ULONG_PTR)mod >> 16; int i, n, k; GPC *e;
    for (i = 0; i < g_nperm; i++) if (g_perm[i] == mod) break;
    *hit = 0;
    if (i >= g_nperm) return NULL;
    for (n = 0; name[n]; n++) { if (n >= GPC_LEN - 1) return NULL; h = h * 33 + (BYTE)name[n]; }
    h ^= h >> 15;
    for (k = 0; k < 4; k++) {
        e = &g_gpc[(h + (DWORD)k) & (GPC_N - 1)];
        if (!e->mod) return e;
        if (e->mod != mod) continue;
        for (i = 0; i <= n && e->name[i] == name[i]; i++) ;
        if (i > n) { *hit = 1; return e; }
    }
    return NULL;                                       /* no room here: asked anew each time */
}
/* WaitOnAddress and its two wakers: KERNELBASE's, reached by the API set api-ms-win-core-synch-l1-2-0; KERNEL32 has never
 * exported them.  VLC 3 asks KERNEL32, takes an answer for Windows 8 and prepares none of what it needs elsewhere: a call to
 * address 0 in its start (measured on NT 3.1).  So the API set has a handle of its own here - REXSHIM's - and KERNEL32 has
 * them not. */
static int synch_set(LPCSTR n)
{
    LPCSTR b; if (!n) return 0;
    for (b = n; *n; n++) if (*n == '\\' || *n == '/' || *n == ':') b = n + 1;
    return !rexl_strnicmp(b, "api-ms-win-core-synch-l1-2-", 27);
}
static int synch_name(LPCSTR n) { return *n == 'W' && (!rexl_ncmp(n, "WaitOnAddress") || !rexl_ncmp(n, "WakeByAddressSingle") || !rexl_ncmp(n, "WakeByAddressAll")); }
static int g_synch;                                    /* a program has that set's handle */
static HMODULE synch_mod(int ref) { HMODULE m = GetModuleHandleA("REXSHIM.DLL"); if (ref || !m) m = LoadLibraryA("REXSHIM.DLL"); if (m) g_synch = 1; return m ? m : GetModuleHandleA("kernel32.dll"); }
static FARPROC WINAPI my_GetProcAddress(HMODULE mod, LPCSTR name)
{
    GPC *c = NULL; int hit = 0; DWORD e0 = GetLastError();
    mod = shadow_real(mod);
    if (((ULONG_PTR)name >> 16) != 0 && mod) {
        static HMODULE k32; if (!k32) k32 = GetModuleHandleA("kernel32.dll");
        if (mod == k32 && synch_name(name) && !(p_GetProcAddress && p_GetProcAddress(mod, name))) { SetLastError(ERROR_PROC_NOT_FOUND); return NULL; }
    }
    if (((ULONG_PTR)name >> 16) != 0 && mod && (c = gpc_slot(mod, name, &hit)) != NULL && hit) return c->r;
#ifndef _WIN64
    { static int n3 = -1; if (n3 < 0) n3 = LOWORD(GetVersion()) == 0x0A03; if (n3 && early_pending(mod)) { early_needed(mod, 0); SetLastError(e0); } }
#endif
    if (((ULONG_PTR)name >> 16) == 0 && mod) {
        if (g_shim == NULL) g_shim = GetModuleHandleA("REXSHIM.DLL");
        if (mod == g_shim) {
            DWORD e = GetLastError(); FARPROC f = standin_ord(mod, (unsigned)(ULONG_PTR)name, REX_CALLER);
            SetLastError(f ? e : ERROR_PROC_NOT_FOUND);
            return f;
        }
    }
    {
        FARPROC r = my_GetProcAddress0(mod, name);
        if (!r && g_synch && ((ULONG_PTR)name >> 16) != 0 && mod && mod == g_shim) r = my_GetProcAddress0(GetModuleHandleA("kernel32.dll"), name);      /* (the set's others are KERNEL32's) */
        if (!r && ((ULONG_PTR)name >> 16) != 0) {      /* REX_TRACE: what a program looked for and did not get */
            char m[MAX_PATH]; DWORD e = GetLastError();
            m[0] = 0; if (mod) GetModuleFileNameA(mod, m, sizeof m);
            rexc_trace("GetProcAddress: none", name, (DWORD)(ULONG_PTR)mod, 0);
            SetLastError(mod && !m[0] ? ERROR_MOD_NOT_FOUND : e);
        }
        if (r) SetLastError(e0);                       /* (NT 3.1 leaves 31 behind) */
        if (r && c && InterlockedExchange(&g_gpcw, 1) == 0) {      /* (one writer at a time; a second one leaves it) */
            if (!c->mod) {
                int i; for (i = 0; name[i]; i++) c->name[i] = name[i];
                c->name[i] = 0; c->r = r; c->mod = mod;            /* the module last: the entry counts from here */
            }
            g_gpcw = 0;
        }
        return r;
    }
}
/* Winsock 2 on a system with Winsock 1.1 only (shimapi183.c): WSOCK32 stands
 * for WS2_32, and the calls both have go through REXSHIM's layer - only for
 * that DLL's handle, other DLLs may well export a "connect".  By number the
 * two differ in 10-12; a program that asked for WS2_32 means its numbers. */
static int g_ws2asked;                                 /* standin_a() answered WS2_32 with WSOCK32 */
static FARPROC sock11_proc(HMODULE mod, LPCSTR name)
{
    typedef BOOL (WINAPI *PW)(LPCSTR);
    static const char *const ord[24] = { 0, "accept", "bind", "closesocket", "connect", "getpeername", "getsockname", "getsockopt",
        "htonl", "htons", "ioctlsocket", "inet_addr", "inet_ntoa", "listen", "ntohl", "ntohs", "recv", "recvfrom", "select",
        "send", "sendto", "setsockopt", "shutdown", "socket" };
    static const char *const nam[7] = { "gethostbyaddr", "gethostbyname", "getprotobyname", "getprotobynumber", "getservbyname", "getservbyport", "gethostname" };
    static PW is; static int asked; const char *n = name; unsigned o = 0;
    if (!mod || mod != GetModuleHandleA("WSOCK32.DLL")) return NULL;
    if (!asked) {
        if (g_shim == NULL) g_shim = LoadLibraryA("REXSHIM.DLL");
        if (g_shim) is = (PW)p_GetProcAddress(g_shim, "RexSock11");
        asked = 1;
    }
    if (!is) return NULL;
    if (((ULONG_PTR)name >> 16) == 0) {
        o = (unsigned)(ULONG_PTR)name;
        n = o == 101 ? "WSAAsyncSelect" : o == 115 ? "WSAStartup" : o < 24 ? ord[o] : o >= 51 && o <= 57 ? nam[o - 51] : NULL;
        if (!g_ws2asked && o >= 10 && o <= 12) n = o == 12 ? ord[10] : ord[o + 1];
        if (!n) return NULL;
    }
    if (is(n)) return p_GetProcAddress(g_shim, n);
    return o >= 10 && o <= 12 ? p_GetProcAddress(mod, n) : NULL;
}
/* functions of the ReactOS COMCTL32 that REXSHIM wraps, as REXLDR binds them
 * for imports (rexldr.c, ros_over); its DllGetVersion too (shimapi153.c) */
static FARPROC rxcc_proc(HMODULE mod, LPCSTR name)
{
    const char *n; DWORD v;
    /* SHLWAPI's IsOS: REXSHIM's, where the DLL is not the system's, and for "a 64-bit Windows?" (rexhost.h, rexh_isos; by number: NSIS) */
    if ((((ULONG_PTR)name >> 16) == 0 ? (unsigned)(ULONG_PTR)name == 437 : !rexl_ncmp(name, "IsOS")) && mod && mod == GetModuleHandleA("SHLWAPI.DLL") &&
        (((v = GetVersion()) & 0x80000000UL) || LOBYTE(LOWORD(v)) < (sizeof(void *) == 8 ? 5 : 6))) {
        if (g_shim == NULL) g_shim = LoadLibraryA("REXSHIM.DLL");
        return g_shim ? p_GetProcAddress(g_shim, "IsOS") : NULL;
    }
    if (((ULONG_PTR)name >> 16) == 0) n = (unsigned)(ULONG_PTR)name == 411 ? "GetWindowSubclass" : NULL;
    else n = !rexl_ncmp(name, "GetWindowSubclass") || !rexl_ncmp(name, "ImageList_ReplaceIcon") || !rexl_ncmp(name, "ImageList_Create") || !rexl_ncmp(name, "ImageList_Add") || !rexl_ncmp(name, "ImageList_AddMasked") ? name :
             !rexl_ncmp(name, "DllGetVersion") ? "RexCcVersion" : NULL;
    if (!n || !mod || mod != GetModuleHandleA("RXCOMCTL.DLL")) return NULL;
    if (g_shim == NULL) g_shim = LoadLibraryA("REXSHIM.DLL");
    return g_shim ? p_GetProcAddress(g_shim, n) : NULL;
}
static int nt3x(void);
/* The system's GetProcAddress.  NT 3.1's has room for 61 characters.  A name
 * of 62 ends in the lowest byte of the caller's exception list: fs:[0] points
 * elsewhere from then on, and the program is gone at its next exception; a
 * longer one is refused with error 87 (both measured).  Such a name is looked
 * up here in the module's own table.  Java's native methods are exports like
 * that (_Java_java_net_DualStackPlainDatagramSocketImpl_socketClose@12). */
static FARPROC sys_gpa(HMODULE mod, LPCSTR name)
{
    if (mod && ((ULONG_PTR)name >> 16) != 0 && nt3x() && lstrlenA(name) > 60) {
        IMAGE_DATA_DIRECTORY *d; DWORD rva = exp_rva(mod, name, &d);
        if (rva) return (FARPROC)((BYTE *)mod + rva);
        SetLastError(ERROR_PROC_NOT_FOUND);
        return NULL;
    }
    return p_GetProcAddress ? p_GetProcAddress(mod, name) : NULL;
}
/* A C function (strlen, log ...) REXSHIM has for the programs bound to NTDLL,
 * MSVCRT or CRTDLL: is the one asked for in a DLL of that kind?  Any other DLL
 * that lacks it - a plug-in with an optional "log" - says so. */
static int c_name(LPCSTR name)
{
    typedef BOOL (WINAPI *P)(LPCSTR); static P f; static int asked;
    if (!asked) { asked = 1; if (g_shim) f = (P)p_GetProcAddress(g_shim, "RexCName"); }
    return f && f(name);
}
static int c_home(HMODULE mod)
{
    static const char *const D[] = { "NTDLL.", "MSVC", "RXMSVCRT.", "CRTDLL.", "UCRTBASE.", "REXSHIM.", "KERNEL" };
    char f[MAX_PATH]; const char *b = f, *q; int i;
    if (!mod || !GetModuleFileNameA(mod, f, sizeof f)) return 1;
    for (q = f; *q; q++) if (*q == '\\' || *q == '/' || *q == ':') b = q + 1;
    for (i = 0; i < (int)(sizeof D / sizeof D[0]); i++) if (!rexl_strnicmp(b, D[i], lstrlenA(D[i]))) return 1;
    return 0;
}
static FARPROC my_GetProcAddress0(HMODULE mod, LPCSTR name)
{
    FARPROC r = sock11_proc(mod, name);
    if (!r) r = rxcc_proc(mod, name);
    if (r) return r;
    if (((ULONG_PTR)name >> 16) != 0) {
        char fdll[MAX_PATH], ffn[256];
        static int depth = 0;
        if (depth < 4 && fwd_of(mod, name, fdll, sizeof fdll, ffn, sizeof ffn) && ffn[0] != '#') {
            HMODULE t = GetModuleHandleA(fdll);
            if (!t) t = LoadLibraryA(fdll);
            depth++;
            r = t ? my_GetProcAddress(t, ffn) : NULL;
            depth--;
            if (!r) {                                   /* target absent: REXSHIM */
                if (g_shim == NULL) g_shim = LoadLibraryA("REXSHIM.DLL");
                if (g_shim) r = p_GetProcAddress(g_shim, ffn);
            }
            return r;
        }
    }
    if (((ULONG_PTR)name >> 16) != 0) {
        FARPROC ov = override_of(name);
        DWORD gv = GetVersion();
        if (ov) return ov;
        /* the systems based on DOS have no place where a vectored handler could be
         * called (shimapi229.c): a program that looks for the ones of Windows Vista
         * (the CLR of .NET 2.0 SP2 does, and ends when they fail) has to find none */
        if ((gv & 0x80000000UL) && (!rexl_ncmp(name, "AddVectoredContinueHandler") || !rexl_ncmp(name, "RemoveVectoredContinueHandler"))) { SetLastError(ERROR_PROC_NOT_FOUND); return NULL; }
        /* NT 3.x exports EnumDisplayDevices with an older, callback-based
         * signature: a program asking for it gets REXSHIM's */
        if (!(gv & 0x80000000UL) && LOBYTE(LOWORD(gv)) == 3 &&
            (!rexl_ncmp(name, "EnumDisplayDevicesW") || !rexl_ncmp(name, "EnumDisplayDevicesA"))) {
            if (g_shim == NULL) g_shim = LoadLibraryA("REXSHIM.DLL");
            if (g_shim) { FARPROC s2 = p_GetProcAddress(g_shim, name); if (s2) return s2; }
            return NULL;
        }
        /* functions REXSHIM takes over on this host although the system has
         * them (DIB section synchronisation on NT 3.1, shimapi17.c) */
        {
            typedef BOOL (WINAPI *PW)(LPCSTR);
            static PW wants; static int asked;
            if (!asked) {
                asked = 1;
                if (g_shim == NULL) g_shim = LoadLibraryA("REXSHIM.DLL");
                if (g_shim) wants = (PW)p_GetProcAddress(g_shim, "RexWantsOverride");
            }
            if (wants && wants(name)) { FARPROC s3 = p_GetProcAddress(g_shim, name); if (s3) return s3; }
        }
        /* the version queries a program resolves dynamically are spoofed too */
        if (g_spoof_on && !rexl_ncmp(name, "GetVersion"))    return (FARPROC)my_GetVersion;
        if (g_spoof_on && !rexl_ncmp(name, "GetVersionExA")) return (FARPROC)my_GetVersionExA;
        if (!rexl_ncmp(name, "GetVersionExW"))               return (FARPROC)my_GetVersionExW;
        /* 9x: the kernel's *W exports are stubs - prefer REXUNI's working ones */
        if ((GetVersion() & 0x80000000UL) && name[0] && (name[lstrlenA(name) - 1] == 'W' || name[lstrlenA(name) - 1] == 'A')) {      /* (a few A ones too: menu items) */
            if (g_uni == NULL) g_uni = LoadLibraryA("REXUNI.DLL");
            if (g_uni) { FARPROC u = p_GetProcAddress(g_uni, name); if (u) return u; }
        }
    }
    r = sys_gpa(mod, name);
    /* a function Windows NT 3.5 / 3.51 has in name only (rexlegacy.h) is not the function either */
    if (r && ((ULONG_PTR)name >> 16) != 0 && rexl_stub35(name, (const void *)r)) {
        if (g_shim == NULL) g_shim = LoadLibraryA("REXSHIM.DLL");
        if (g_shim) { FARPROC s5 = p_GetProcAddress(g_shim, name); if (s5) return s5; }
    }
    /* a stub of the 9x kernel ("xor eax,eax / mov cl,n / jmp": not implemented) is not the function (REXUNI's *W were asked above) */
    if (r && ((ULONG_PTR)name >> 16) != 0 && (GetVersion() & 0x80000000UL)) {
        if (name[0] && rexl_stub9xn(name, r)) {
            if (g_shim == NULL) g_shim = LoadLibraryA("REXSHIM.DLL");
            if (g_shim) { FARPROC s4 = p_GetProcAddress(g_shim, name); if (s4) return s4; }
        }
        if (rexl_empty9x(name, r)) {                                         /* NTDLL's "ret": REXSHIM's (shimapi248.c), or there is none */
            if (g_shim == NULL) g_shim = LoadLibraryA("REXSHIM.DLL");
            r = g_shim ? p_GetProcAddress(g_shim, name) : NULL;
            if (!r) SetLastError(ERROR_PROC_NOT_FOUND); else return r;
        }
    }
    /* activation contexts (Windows XP): the runtime of Visual C++ 2005 / 2008
     * asks for FindActCtxSectionStringW and, when there is one, looks for the
     * manifest it was loaded by; REXSHIM's only says "not available" (it is
     * for imports) and the runtime refused to start (measured on NT 3.1:
     * "Initialization of MSVCR80.dll failed").  The queries are therefore
     * missing, as on Windows 2000.  CreateActCtx and its companions are there
     * and fail, which their callers allow for: System.Windows.Forms calls
     * CreateActCtx once it has a UXTHEME.DLL and ended with an
     * EntryPointNotFoundException without it. */
    if (r == NULL && ((ULONG_PTR)name >> 16) != 0 &&
        (!rexl_strnicmp(name, "FindActCtxSection", 17) || !rexl_strnicmp(name, "QueryActCtx", 11))) { SetLastError(ERROR_PROC_NOT_FOUND); return NULL; }
    /* SetFileCompletionNotificationModes (Windows Vista): on a system with completion ports of its own, before Vista,
     * REXSHIM's can only say no (shimapi11.c), and who looks for it asks whether it is there, not what it says.  Steam's
     * client goes over to the ways of Windows Vista when it finds it, and then its connections never came about (measured
     * on XP: not one packet left the machine, "Could not connect to the Steam network").  So it is missing there, as it is. */
    if (r == NULL && ((ULONG_PTR)name >> 16) != 0 && name[0] == 'S' && name[3] == 'F' && !rexl_ncmp(name, "SetFileCompletionNotificationModes") &&
        !(GetVersion() & 0x80000000UL) && p_GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "NtSetIoCompletion")) { SetLastError(ERROR_PROC_NOT_FOUND); return NULL; }
    if (r == NULL && ((ULONG_PTR)name >> 16) != 0) {   /* by name, not ordinal */
        if (g_shim == NULL) g_shim = LoadLibraryA("REXSHIM.DLL");
        if (g_shim) {
            FARPROC s = sys_gpa(g_shim, name);
            if (s && c_name(name) && !c_home(mod)) { SetLastError(ERROR_PROC_NOT_FOUND); return NULL; }
            if (s && name[0] == 'C' && name[6] == 'S' && !rexl_ncmp(name, "CancelSynchronousIo")) { FARPROC u = p_GetProcAddress(g_shim, "RexSyncCancelUsed"); if (u) ((void (WINAPI *)(void))u)(); }      /* its reads of pipes are to be such that they can be ended (shimapi367.c) */
            if (s) return s;
        }
    }
    /* UNICOWS.DLL (ll_standin: REXUNI) has the functions of many DLLs, those that need no help as well */
    if (r == NULL && ((ULONG_PTR)name >> 16) != 0 && mod && mod == g_uni && (GetVersion() & 0x80000000UL)) {
        static const char *const D[] = { "KERNEL32.DLL", "USER32.DLL", "GDI32.DLL", "ADVAPI32.DLL", "SHELL32.DLL", "COMDLG32.DLL", "WINMM.DLL", "VERSION.DLL", "MPR.DLL", "WINSPOOL.DRV", "OLE32.DLL", "OLEDLG.DLL", "RASAPI32.DLL", "SECUR32.DLL", "AVICAP32.DLL", "MSVFW32.DLL", "IMM32.DLL" }; int i;
        for (i = 0; i < (int)(sizeof D / sizeof D[0]) && !r; i++) { HMODULE h = GetModuleHandleA(D[i]); if (h) r = sys_gpa(h, name); }
        if (!r) SetLastError(ERROR_PROC_NOT_FOUND);
    }
    /* by ordinal, from a DLL whose copy here lacks it (COMCTL32 345 is
     * TaskDialogIndirect, which NT 3.1's COMCTL32 does not have): the
     * function under its name in REXSHIM */
    if (((ULONG_PTR)name >> 16) == 0 && mod) {
        char full[MAX_PATH]; const char *b, *q; int i; DWORD e = GetLastError();
        if (GetModuleFileNameA(mod, full, sizeof full)) {
            for (b = q = full; *q; q++) if (*q == '\\' || *q == '/' || *q == ':') b = q + 1;
            /* a number of NT 3.x's own SHELL32 is another function than the
             * program means: with no name known for it there is none */
            if (r && !lstrcmpiA(b, "SHELL32.DLL") && !(GetVersion() & 0x80000000UL) && LOBYTE(LOWORD(GetVersion())) < 4) {
                for (i = 0; i < REX_ORDMAP_COUNT; i++)
                    if (g_ordmap[i].ord == (unsigned long)(ULONG_PTR)name && !lstrcmpiA(b, g_ordmap[i].dll)) break;
                if (i == REX_ORDMAP_COUNT) {
                    rexc_trace("SHELL32 by a number with no known name", "", (DWORD)(ULONG_PTR)name, 0);
                    SetLastError(ERROR_PROC_NOT_FOUND);
                    return NULL;
                }
            }
            for (i = 0; i < REX_ORDMAP_COUNT; i++)
                if (g_ordmap[i].ord == (unsigned long)(ULONG_PTR)name && !lstrcmpiA(b, g_ordmap[i].dll)) {
                    /* NT 3.x SHELL32 numbers its own functions (1-80 on 3.1,
                     * 1-122 on 3.51): an item identifier list ordinal there is
                     * another function (NSIS installers call 89,
                     * SHCloneSpecialIDList - NT 3.51's 89 is ShellExecuteW).
                     * The ordinal stands only when the system's function of
                     * that name is the same one. */
                    if (r && rexl_own_subclass(b, g_ordmap[i].ord)) r = NULL;
                    if (r && !lstrcmpiA(b, "SHELL32.DLL")) {
                        DWORD v = GetVersion();
                        if (!(v & 0x80000000UL) && LOBYTE(LOWORD(v)) < 4 && p_GetProcAddress(mod, g_ordmap[i].name) != r) r = NULL;
                        if (r && g_ordmap[i].ord == 680 && rexl_shell680(mod)) r = NULL;
                    }
                    if (r && !(rexl_ord_dll(b, g_ordmap[i].dll) && rexl_ord_other(mod, g_ordmap[i].ord, g_ordmap[i].name))) break;     /* another function under this number */
                    if (g_shim == NULL) g_shim = LoadLibraryA("REXSHIM.DLL");
                    if (g_shim) { FARPROC s5 = p_GetProcAddress(g_shim, g_ordmap[i].name); if (s5) return s5; }
                    break;
                }
        }
        SetLastError(e);
    }
    return r;
}

/* ---- profile loading ---------------------------------------------------- */
/* SpoofVersion=maj.min[.build] (the form older profiles use): the table entry
 * of that version supplies service pack and product type, the build given
 * in the profile wins */
static void parse_spoof(const char *val, int plat)
{
    int a = 0, b = 0, c = 0;
    const char *p = val; const REX_OSVER *o;
    a = (int)strtol(p, (char **)&p, 10); if (*p=='.') p++;
    b = (int)strtol(p, (char **)&p, 10); if (*p=='.') p++;
    c = (int)strtol(p, (char **)&p, 10);
    if (!a) return;
    o = rexos_by_version(a, b, plat);
    if (!o && !plat) o = rexos_by_version(a, b, 0);
    if (o) g_os = *o;
    else {
        memset(&g_os, 0, sizeof g_os);
        g_os.key = "CUSTOM"; g_os.label = "custom"; g_os.csd = ""; g_os.product = 1;
        g_os.plat = (BYTE)(plat ? plat : 2); g_os.major = (WORD)a; g_os.minor = (WORD)b;
    }
    if (c) g_os.build = (DWORD)c;
    if (plat) g_os.plat = (BYTE)plat;
    g_spoof_on = 1;
}
/* CompatMode=<key>; returns 1 when the value settled the question */
static int parse_mode(const char *val)
{
    const REX_OSVER *o;
    while (*val == ' ') val++;
    if (!*val || !lstrcmpiA(val, "default")) return 0;
    if (!lstrcmpiA(val, "none") || !lstrcmpiA(val, "host")) { g_spoof_on = 0; return 1; }
    o = rexos_find(val);
    if (!o) return 0;
    g_os = *o; g_spoof_on = 1;
    return 1;
}
static void global_mode(void)
{
    char key[40];
    rexos_global_get(key, sizeof key);
    if (key[0]) parse_mode(key);
}

/* No profile at all (taken away, or not to be read): it would be told this Windows.  No Windows starts a
 * program that asks for a newer one, so it is told of the one its file asks for (the original in _REX\, the prepared
 * file asks for this Windows). */
static void asked_self(const char *exe)
{
    char o[MAX_PATH]; BYTE b[1024]; DWORD n = 0, pe; int k = lstrlenA(exe), v = 0; HANDLE h;
    while (k > 0 && exe[k - 1] != '\\') k--;
    if (lstrlenA(exe) + 6 >= MAX_PATH) return;
    memcpy(o, exe, (size_t)k); lstrcpyA(o + k, "_REX\\"); lstrcatA(o, exe + k);
    h = CreateFileA(o, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (h != INVALID_HANDLE_VALUE) {
        if (ReadFile(h, b, sizeof b, &n, NULL) && n > 0x40 && b[0] == 'M' && (pe = *(DWORD *)(b + 0x3C)) < n && pe + 76 < n && *(DWORD *)(b + pe) == 0x4550) v = *(WORD *)(b + pe + 72) * 100 + *(WORD *)(b + pe + 74);
        CloseHandle(h);
    }
    if (v >= 600) parse_mode(v >= 1000 ? "WIN10" : v >= 603 ? "WIN81" : v >= 602 ? "WIN8" : "WIN7");
    rexc_trace("no profile for this program; the Windows its file asks for", exe, (DWORD)v, (DWORD)g_spoof_on);
}
static int in_rexldr(void);
/* A program that is not RetroExtender's, with a prepared DLL in it: a shell extension in Explorer.  Only what the DLL asks comes
 * here, so the DLL is told what its own programs are told (REXLDR's mode for a program without a description), not this Windows.
 * Measured with Office 2007 on Windows 2000: made loadable by RetroExtender, Groove's DLL heard "5.0" in Explorer, gave an
 * error for it and went round in its own error path until the stack was used up - no desktop any more. */
static void host_mode(const char *exe)
{
    char key[40]; DWORD v = GetVersion();
    if (in_rexldr() || has_rex_sec(exe) != 0) return;
    if (!(v & 0x80000000UL) && LOBYTE(LOWORD(v)) * 100 + HIBYTE(LOWORD(v)) >= 601) return;
    rexos_global_get(key, sizeof key); if (!lstrcmpiA(key, "none") || !lstrcmpiA(key, "host")) return;
    parse_mode("WIN7");
    rexc_trace("another program with a prepared DLL in it: the DLL is told Windows 7", exe, 0, 0);
}
/* Is this process REXLDR?  It loads a DLL now and then (to look at it, or the system's own DLLs do) that brings REXCORE along.
 * Nothing is prepared from here: REXLDR does that itself, and a second one started from it waits for the lock
 * RetroExtenderPrepare that the first one holds - ten minutes, with the first one waiting for it (REXLDR.COM on NT 3.51: the
 * prepared copy of COMCTL32.DLL). */
static int in_rexldr(void)
{
    static int is = -1; char f[MAX_PATH];
    if (is < 0) { f[0] = 0; GetModuleFileNameA(NULL, f, MAX_PATH); is = !lstrcmpiA(rex_basename(f), "REXLDR.EXE") || !lstrcmpiA(rex_basename(f), "REXLDR.COM"); }
    return is;
}
static int g_exptab;          /* profile ExportTables=1: augment_exports() */
/* Env=NAME=@file,section,key : the value stands in an .INI of the program's folder.  Firefox takes
 * MOZ_FORCE_DISABLE_E10S only with its own version in it, and that is another one after each update
 * (measured on 98: 115.47.0 with "115.45.0" started content processes there) */
static void env_from_ini(const char *name, const char *what, const char *exe)
{
    char f[MAX_PATH], sec[64]; const char *a, *b, *v; int n, i; rex_ini *ini;
    a = strchr(what, ','); b = a ? strchr(a + 1, ',') : NULL;
    if (!b || b - a > (int)sizeof sec) return;
    rex_strlcpy(f, exe, MAX_PATH);
    for (n = lstrlenA(f); n && f[n - 1] != '\\' && f[n - 1] != ':'; n--) ;
    if (n + (int)(a - what) >= MAX_PATH) return;
    memcpy(f + n, what, (size_t)(a - what)); f[n + (int)(a - what)] = 0;
    for (i = 0, a++; a < b; a++) sec[i++] = *a;
    sec[i] = 0; ini = rex_ini_load(f); v = ini ? rex_ini_get(ini, sec, b + 1, NULL) : NULL;
    if (v && *v) SetEnvironmentVariableA(name, v);
    rexc_trace(v && *v ? "environment from the program's own file" : "environment: nothing in the program's own file", f, 0, 0);
    if (ini) rex_ini_free(ini);
}
static void load_profile(HINSTANCE self)
{
    char exe[MAX_PATH], prof[MAX_PATH];
    rex_ini *ini;
    const char *v;
    char envp[MAX_PATH];

    (void)self;
    /* the program's own profile (<program>.RXP beside it); a program without
     * one runs with the profile of the program that started it (REX_PROFILE:
     * an installer's unpacked setup, a twin in _REX\).  The own profile comes
     * first: an application that its installer starts has its own settings
     * (a browser's sandbox switches), not the installer's. */
    GetModuleFileNameA(NULL, exe, MAX_PATH);
    rex_replace_ext(exe, ".RXP", prof, MAX_PATH);
    /* InstallShield's engine (Common Files\InstallShield\Engine\6\Intel 32\
     * IKERNEL.EXE, Driver\N\IDRIVER.EXE) is one program for all packages: the
     * profile the first of them left there is not the next one's (measured: a
     * set-up for Windows NT 4.0 only was refused, its engine saw Windows 7).
     * The set-up starts it twice: itself, to have it registered, and through
     * COM, whose service has nothing of the set-up's environment - the first
     * leaves the set-up's answer in the profile for the second. */
    for (v = exe; *v && rexl_strnicmp(v, "\\InstallShield\\", 15); v++) ;
    /* ... and the engine of version 5, TEMP\_ISTMPn.DIR\_INS5576._MP: the set-up's profile said Windows NT 4.0, the engine asked NT 3.1
     * itself for its Service Pack ("Service Pack 3 or higher should be installed") */
    if (!*v) {
        const char *b = exe + lstrlenA(exe); int L;
        while (b > exe && b[-1] != '\\') b--;
        L = lstrlenA(b);
        if (L > 8 && !rexl_strnicmp(b, "_INS", 4) && !lstrcmpiA(b + L - 4, "._MP")) v = b;
    }
    if (*v && GetFileAttributesA(prof) != 0xFFFFFFFFUL && GetEnvironmentVariableA("REX_PROFILE", envp, MAX_PATH) > 0 && lstrcmpiA(envp, prof) && (ini = rex_ini_load(envp)) != NULL) {
        const char *m = rex_ini_get(ini, REX_PROFILE_SECTION, "CompatMode", NULL);
        if (m && *m) WritePrivateProfileStringA(REX_PROFILE_SECTION, "CompatMode", m, prof);
        rex_ini_free(ini);
    }
    if (GetFileAttributesA(prof) == 0xFFFFFFFFUL || *v) { if (GetEnvironmentVariableA("REX_PROFILE", envp, MAX_PATH) > 0 && GetFileAttributesA(envp) != 0xFFFFFFFFUL) rex_strlcpy(prof, envp, MAX_PATH); }
    else if (!in_rexldr()) SetEnvironmentVariableA("REX_PROFILE", prof);      /* what this program starts goes by it, not by the one before (the setup of the .NET
                                                             * Framework 3.5 SP1 is shown Windows XP, its packages saw Windows 7 and refused) */
    ini = rex_ini_load(prof);
    {   /* it is there but cannot be read, or says nothing yet: somebody has it open at this moment - looked at again, 3 seconds at most */
        int i; DWORD at = GetFileAttributesA(prof);
        for (i = 0; at != 0xFFFFFFFFUL && i < 60 && (!ini || !rex_ini_count(ini)); i++) { if (ini) rex_ini_free(ini); Sleep(50); ini = rex_ini_load(prof); }
        if (i) rexc_trace(rex_ini_count(ini) ? "the program's profile could be read later" : "the program's profile cannot be read", prof, (DWORD)i, at);
    }
    if (!ini || !rex_ini_count(ini)) { if (ini) rex_ini_free(ini); global_mode(); if (!g_spoof_on) asked_self(exe); if (!g_spoof_on) host_mode(exe); return; }

    /* compatibility mode: profile CompatMode, else the older SpoofVersion,
     * else the system-wide default */
    v = rex_ini_get(ini, REX_PROFILE_SECTION, "CompatMode", NULL);
    if (!v || !parse_mode(v)) {
        v = rex_ini_get(ini, REX_PROFILE_SECTION, "SpoofVersion", NULL);
        if (v && *v) parse_spoof(v, (int)rex_ini_get_long(ini, REX_PROFILE_SECTION, "SpoofPlatform", 0));
        else global_mode();
    }
    if (rex_ini_get_bool(ini, REX_PROFILE_SECTION, "SpoofVersionOff", 0))
        g_spoof_on = 0;
    g_exptab = rex_ini_get_bool(ini, REX_PROFILE_SECTION, "ExportTables", 0);
    /* Env=NAME=VALUE;NAME2=VALUE2 - set before the program's own code runs
     * (and inherited by every process it starts) */
    /* ChildArgs=--switch ... : given to the helper processes this program
     * starts from its own executable (Chromium/Electron children read some
     * switches only from their own command line) */
    v = rex_ini_get(ini, REX_PROFILE_SECTION, "ChildArgs", NULL);
    if (v && *v) {
        int i;
        for (i = 0; v[i] && i < (int)(sizeof g_childargs / sizeof g_childargs[0]) - 1; i++)
            g_childargs[i] = (WCHAR)(BYTE)v[i];
        g_childargs[i] = 0;
    }
    v = rex_ini_get(ini, REX_PROFILE_SECTION, "Args", NULL);
    if (v && *v) add_args(v);
    v = rex_ini_get(ini, REX_PROFILE_SECTION, "Env", NULL);
    if (v) {
        char item[512]; const char *p = v;
        while (*p) {
            int L = 0; char *eq; static char own[] = "=@application.ini,App,Version";
            while (*p == ';' || *p == ' ') p++;
            while (*p && *p != ';' && L < (int)sizeof item - 1) item[L++] = *p++;
            item[L] = 0;
            eq = strchr(item, '=');
            if (eq && eq != item) {
                *eq = 0;
                /* the data and temporary folders REXLDR chose: only while they are
                 * there (a drive that is gone - a RAM disk that was not made again -
                 * leaves the system's TEMP; measured: GPU-Z "Could not create
                 * driver file" with TEMP on a missing R:) */
                if ((!lstrcmpiA(item, "TEMP") || !lstrcmpiA(item, "TMP") || !lstrcmpiA(item, "REX_DATADIR")) &&
                    GetFileAttributesA(eq + 1) == 0xFFFFFFFF && !CreateDirectoryA(eq + 1, NULL)) continue;
                if (!lstrcmpiA(item, "MOZ_FORCE_DISABLE_E10S") && strchr(eq + 1, '.')) eq = "=@application.ini,App,Version";      /* (a profile of an older RetroExtender names one version) */
                if (eq[1] == '@') { env_from_ini(item, eq + 2, exe); continue; }
                SetEnvironmentVariableA(item, eq + 1);
            }
        }
    }
    rex_ini_free(ini);
}

/* Args=--switch ... : switches the program needs on this system (an Electron
 * program's --no-sandbox) and does not get from the shortcut its own installer
 * made.  They go into its command line before its code runs, after its name -
 * before any "--" - and only those that are not there.  Not for its helper
 * processes (--type=..., they have ChildArgs) and not where Electron runs as
 * plain Node.js, which refuses switches it does not know.
 * KERNEL32's GetCommandLineA / W are "mov eax, [pointer]; ret" from NT 3.1 to
 * XP (looked up in NT 3.1's): the pointer is set to the longer line, so every
 * DLL of the process sees it.  Elsewhere the line stays as it is. */
static void add_args(const char *args)
{
    HMODULE k = GetModuleHandleA("KERNEL32.DLL"); const BYTE *fa = (const BYTE *)GetProcAddress(k, "GetCommandLineA"), *fw = (const BYTE *)GetProcAddress(k, "GetCommandLineW");
    const char *a; char *na; WCHAR *nw; const WCHAR *w; int i, n, end, q, la, lx = 0, k2; char add[1024], v[8];
#ifndef _WIN64
    if (!fa || !fw || fa[0] != 0xA1 || fa[5] != 0xC3 || fw[0] != 0xA1 || fw[5] != 0xC3) return;
#else
    return;
#endif
    if (GetEnvironmentVariableA("ELECTRON_RUN_AS_NODE", v, sizeof v) > 0) return;
    a = GetCommandLineA(); w = GetCommandLineW();
    if (!a || !w || strstr(a, " --type=")) return;
    add[0] = 0;
    while (*args) {                                    /* which are missing? */
        while (*args == ' ') args++;
        for (n = 0; args[n] && args[n] != ' '; n++) ;
        if (!n) break;
        for (i = 0; a[i]; i++) if ((i == 0 || a[i - 1] == ' ') && !rexl_strnicmp(a + i, args, n) && (!a[i + n] || a[i + n] == ' ' || a[i + n] == '=')) break;
        if (!a[i] && lx + n + 2 < (int)sizeof add) { add[lx++] = ' '; for (i = 0; i < n; i++) add[lx++] = args[i]; add[lx] = 0; }
        args += n;
    }
    if (!lx) return;
    la = lstrlenA(a);
    for (end = 0, q = 0; a[end] && (q || (a[end] != ' ' && a[end] != '\t')); end++) if (a[end] == '"') q = !q;       /* the program's name */
    na = (char *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)(la + lx + 1));
    nw = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)(lstrlenW(w) + lx + 1) * sizeof(WCHAR));
    if (!na || !nw) return;
    memcpy(na, a, (size_t)end); memcpy(na + end, add, (size_t)lx); lstrcpyA(na + end + lx, a + end);
    for (k2 = 0, q = 0; w[k2] && (q || (w[k2] != ' ' && w[k2] != '\t')); k2++) { nw[k2] = w[k2]; if (w[k2] == '"') q = !q; }
    for (i = 0; i < lx; i++) nw[k2 + i] = (WCHAR)(BYTE)add[i];
    lstrcpyW(nw + k2 + lx, w + k2);
#ifndef _WIN64
    if (!IsBadWritePtr(*(void **)(fa + 1), 4) && !IsBadWritePtr(*(void **)(fw + 1), 4)) { **(char ***)(fa + 1) = na; **(WCHAR ***)(fw + 1) = nw; }
#endif
}

/* ---- environment variables of Windows 2000 and later -------------------
 * %ProgramFiles%, %APPDATA%, %ALLUSERSPROFILE% ... are set by Windows 2000 and
 * later for every program; the systems before have none of them (measured on
 * NT 3.1: Office 2007's setup offered "%PROGRAMFILES%\\Microsoft Office").
 * What is missing is set here, to the folders REXSHIM's SHGetFolderPath
 * answers (shimapi10.c, rexsh_folder_fallback) - before the program's own code
 * runs, and inherited by the programs it starts. */
static void env_def(const char *name, const char *val, int dir)
{
    char t[4];
    if (GetEnvironmentVariableA(name, t, sizeof t) > 0 || !val[0]) return;
    if (dir && GetFileAttributesA(val) == 0xFFFFFFFFUL) CreateDirectoryA(val, NULL);
    SetEnvironmentVariableA(name, val);
}
static int reg_str(HKEY root, const char *key, const char *val, char *out)
{
    HKEY k; DWORD ty = 0, cb = MAX_PATH - 1; int ok;
    out[0] = 0;
    if (RegOpenKeyExA(root, key, 0, KEY_READ, &k) != ERROR_SUCCESS) return 0;
    ok = RegQueryValueExA(k, val, NULL, &ty, (BYTE *)out, &cb) == ERROR_SUCCESS && ty == REG_SZ && out[0];
    RegCloseKey(k);
    if (ok) out[MAX_PATH - 1] = 0; else out[0] = 0;
    return ok;
}
/* What names one of these variables had to wait for it: a set-up puts GOPATH = "%USERPROFILE%\\go" into the registry (Go 1.27),
 * and Windows NT 3.x, which has no USERPROFILE, hands it on as it stands ("GOPATH entry is relative"). */
static void env_resolve(void)
{
    static const char *const nm[] = { "%USERPROFILE%", "%APPDATA%", "%LOCALAPPDATA%", "%ALLUSERSPROFILE%", "%PROGRAMDATA%", "%PROGRAMFILES%", "%COMMONPROGRAMFILES%", "%SYSTEMDRIVE%", "%WINDIR%" };
    HMODULE k32 = GetModuleHandleA("KERNEL32.DLL"); LPSTR (WINAPI *get)(void) = (LPSTR (WINAPI *)(void))GetProcAddress(k32, "GetEnvironmentStrings");     /* (NT 3.1 has this one alone) */
    BOOL (WINAPI *fr)(LPSTR) = (BOOL (WINAPI *)(LPSTR))GetProcAddress(k32, "FreeEnvironmentStringsA"); LPSTR all = get ? get() : NULL; const char *e; char *b = (char *)HeapAlloc(GetProcessHeap(), 0, 40 * 64 + 3 * 8192), *v, *x; int n = 0, i, k, j;
    if (!all || !b) { if (b) HeapFree(GetProcessHeap(), 0, b); return; }
    v = b + 40 * 64; x = v + 8192;
    for (e = all; *e && n < 40; e += lstrlenA(e) + 1) {          /* first the names: setting one may move the block */
        for (k = 1; e[k] && e[k] != '='; k++) ;
        if (*e == '=' || !e[k] || k >= 64) continue;
        for (i = k + 1; e[i]; i++) {
            if (e[i] != '%') continue;
            for (j = 0; j < (int)(sizeof nm / sizeof nm[0]); j++) if (!rexl_strnicmp(e + i, nm[j], lstrlenA(nm[j]))) break;
            if (j < (int)(sizeof nm / sizeof nm[0])) break;
        }
        if (!e[i]) continue;
        for (j = 0; j < k; j++) b[n * 64 + j] = e[j];
        b[n++ * 64 + k] = 0;
    }
    if (fr) fr(all);
    for (i = 0; i < n; i++) {
        DWORD c = GetEnvironmentVariableA(b + i * 64, v, 8192);
        if (!c || c >= 8192 || !(c = ExpandEnvironmentStringsA(v, x, 2 * 8192)) || c > 2 * 8192) continue;
        SetEnvironmentVariableA(b + i * 64, x);
    }
    HeapFree(GetProcessHeap(), 0, b);
}
static void later_env(void)
{
    static const char CV[] = "Software\\Microsoft\\Windows\\CurrentVersion";
    static const char SF[] = "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Shell Folders";
    char win[MAX_PATH], v[MAX_PATH], root[MAX_PATH]; DWORD ver = GetVersion(); int n, nt3; SYSTEM_INFO si;
    if (!(ver & 0x80000000UL) && LOBYTE(LOWORD(ver)) >= 5) return;
    /* neither TMP nor TEMP: a program the COM service or the service controller started.  Before Windows 2000 GetTempPath
     * answers with the current folder then, the system folder (measured on NT 3.51: InstallShield's engine unpacked a
     * set-up into C:\\WINNT351\\system32\\pft1E~tmp, where every file counts as Windows' own) */
    if (!(ver & 0x80000000UL) && GetEnvironmentVariableA("TMP", v, 4) == 0 && GetEnvironmentVariableA("TEMP", v, 4) == 0 && GetWindowsDirectoryA(win, MAX_PATH) && win[1] == ':') {
        v[0] = win[0]; v[1] = ':'; lstrcpyA(v + 2, "\\TEMP"); env_def("TEMP", v, 1); env_def("TMP", v, 1);
    }
    if (GetEnvironmentVariableA("ProgramFiles", v, 4) > 0 && GetEnvironmentVariableA("APPDATA", v, 4) > 0) return;
    if (!GetWindowsDirectoryA(win, MAX_PATH) || win[1] != ':') return;
    nt3 = !(ver & 0x80000000UL) && LOBYTE(LOWORD(ver)) == 3;
    env_def("windir", win, 0);
    v[0] = win[0]; v[1] = ':'; v[2] = 0; env_def("SystemDrive", v, 0);
    if (!reg_str(HKEY_LOCAL_MACHINE, CV, "ProgramFilesDir", v)) { v[0] = win[0]; v[1] = ':'; lstrcpyA(v + 2, "\\Program Files"); }
    env_def("ProgramFiles", v, 0);
    if (!reg_str(HKEY_LOCAL_MACHINE, CV, "CommonFilesDir", v)) { v[0] = win[0]; v[1] = ':'; lstrcpyA(v + 2, "\\Program Files\\Common Files"); }
    env_def("CommonProgramFiles", v, 0);
    /* the per-user root: as rexsh_folder_fallback() chooses it */
    n = (int)GetEnvironmentVariableA("REX_DATADIR", root, MAX_PATH - 16);
    if (n <= 0 || n >= MAX_PATH - 16) n = (int)GetEnvironmentVariableA("USERPROFILE", root, MAX_PATH - 16);
    if (n <= 0 || n >= MAX_PATH - 16) { root[0] = win[0]; root[1] = ':'; lstrcpyA(root + 2, "\\REXDATA"); }
    if (nt3) {
        env_def("USERPROFILE", root, 1);
        lstrcpyA(v, root); lstrcatA(v, "\\APPDATA");  env_def("APPDATA", v, 1);
        lstrcpyA(v, root); lstrcatA(v, "\\LOCALAPP"); env_def("LOCALAPPDATA", v, 1);
        lstrcpyA(v, root); lstrcatA(v, "\\COMAPP");   env_def("ALLUSERSPROFILE", v, 1); env_def("ProgramData", v, 1);
    } else {                                          /* 95, 98, ME, NT 4.0: the shell's own folders, else where shimapi10.c (folder4x10) has them */
        int k;
        if (reg_str(HKEY_CURRENT_USER, SF, "Desktop", root)) { for (k = lstrlenA(root); k > 3 && root[k - 1] != '\\'; k--) ; if (k > 3) root[k - 1] = 0; else lstrcpyA(root, win); }
        else lstrcpyA(root, win);
        if ((ver & 0x80000000UL)) env_def("USERPROFILE", root, 0);
        if (!reg_str(HKEY_CURRENT_USER, SF, "AppData", v)) { lstrcpyA(v, root); lstrcatA(v, "\\Application Data"); }
        env_def("APPDATA", v, 1);
        lstrcpyA(v, root); lstrcatA(v, "\\Local Settings"); CreateDirectoryA(v, NULL); lstrcatA(v, "\\Application Data"); env_def("LOCALAPPDATA", v, 1);
        if (!reg_str(HKEY_LOCAL_MACHINE, SF, "Common AppData", v)) {
            lstrcpyA(v, win); lstrcatA(v, (ver & 0x80000000UL) ? "\\All Users" : "\\Profiles\\All Users"); CreateDirectoryA(v, NULL); lstrcatA(v, "\\Application Data");
        }
        env_def("ALLUSERSPROFILE", v, 1); env_def("ProgramData", v, 1);
    }
    if (!(ver & 0x80000000UL)) env_def("OS", "Windows_NT", 0);
    GetSystemInfo(&si);
    wsprintfA(v, "%lu", si.dwNumberOfProcessors); env_def("NUMBER_OF_PROCESSORS", v, 0);
    env_def("PROCESSOR_ARCHITECTURE", "x86", 0);
    env_resolve();
}

/* ---- NT-layout PEB for Windows 9x --------------------------------------
 * Code built for NT reads the PEB straight from fs:[30h].  On 9x that slot
 * is the process database; REXPE's PEB fix-up (REXSETUP, 9x targets) points
 * such reads at this structure instead.  Offsets are those of the NT 5.x
 * PEB / RTL_USER_PROCESS_PARAMETERS / PEB_LDR_DATA (32-bit). */
typedef struct { USHORT Length, MaximumLength; PWSTR Buffer; } REX_USTR;
typedef struct { BYTE raw[0x2A0]; } REX_PEB;
REX_PEB RexPeb;
/* Windows NT: this process's PEB as it is after REXCORE's start, with the version the
 * program is told (rexpe.c, scan_peb: a place that reads a version field and nothing else) */
REX_PEB RexPebV;
static BYTE g_params[0x2A0];
static BYTE g_ldr[0x30];
static WCHAR g_imgpath[MAX_PATH], g_cmdline[2048], g_curdir[MAX_PATH];

static void ustr_set(BYTE *at, WCHAR *buf)
{
    REX_USTR *u = (REX_USTR *)at;
    u->Length = (USHORT)(lstrlenW(buf) * 2);
    u->MaximumLength = (USHORT)(u->Length + 2);
    u->Buffer = buf;
}

static void fill_peb(void)
{
    BYTE *p = RexPeb.raw, *l = g_ldr;
    char a[MAX_PATH]; const char *cl; DWORD v = GetVersion();
    /* PEB_LDR_DATA: Length, Initialized, SsHandle, three empty list heads */
    *(ULONG *)l = sizeof g_ldr; l[4] = 1;
    { int k; for (k = 0; k < 3; k++) {
        LIST_ENTRY *e = (LIST_ENTRY *)(l + 0x0C + 8 * k); e->Flink = e->Blink = e; } }
    /* RTL_USER_PROCESS_PARAMETERS (normalized) */
    *(ULONG *)(g_params + 0x00) = sizeof g_params;
    *(ULONG *)(g_params + 0x04) = sizeof g_params;
    *(ULONG *)(g_params + 0x08) = 1;                     /* NORMALIZED */
    GetModuleFileNameA(NULL, a, MAX_PATH);
    MultiByteToWideChar(CP_ACP, 0, a, -1, g_imgpath, MAX_PATH);
    cl = GetCommandLineA();
    MultiByteToWideChar(CP_ACP, 0, cl ? cl : "", -1, g_cmdline, 2048);
    GetCurrentDirectoryA(MAX_PATH, a);
    MultiByteToWideChar(CP_ACP, 0, a, -1, g_curdir, MAX_PATH);
    ustr_set(g_params + 0x24, g_curdir);                 /* CurrentDirectory.DosPath */
    ustr_set(g_params + 0x38, g_curdir);                 /* DllPath (approximation) */
    ustr_set(g_params + 0x40, g_imgpath);                /* ImagePathName */
    ustr_set(g_params + 0x48, g_cmdline);                /* CommandLine */
    *(HANDLE *)(g_params + 0x18) = GetStdHandle(STD_INPUT_HANDLE);
    *(HANDLE *)(g_params + 0x1C) = GetStdHandle(STD_OUTPUT_HANDLE);
    *(HANDLE *)(g_params + 0x20) = GetStdHandle(STD_ERROR_HANDLE);
    /* PEB */
    p[0x02] = 0;                                           /* BeingDebugged */
    *(HMODULE *)(p + 0x08) = GetModuleHandleA(NULL);       /* ImageBaseAddress */
    *(void **)(p + 0x0C) = g_ldr;                          /* Ldr */
    *(void **)(p + 0x10) = g_params;                       /* ProcessParameters */
    *(HANDLE *)(p + 0x18) = GetProcessHeap();              /* ProcessHeap */
    *(ULONG *)(p + 0x64) = 1;                              /* NumberOfProcessors */
    *(ULONG *)(p + 0x68) = 0;                              /* NtGlobalFlag */
    *(ULONG *)(p + 0xA4) = LOBYTE(LOWORD(v));              /* OSMajorVersion */
    *(ULONG *)(p + 0xA8) = HIBYTE(LOWORD(v));              /* OSMinorVersion */
    *(USHORT *)(p + 0xAC) = (USHORT)(HIWORD(v) & 0x7FFF);  /* OSBuildNumber */
    *(ULONG *)(p + 0xB0) = 1;                              /* OSPlatformId (9x) */
    if (g_spoof_on) {                                      /* compatibility mode */
        *(ULONG *)(p + 0xA4) = g_os.major; *(ULONG *)(p + 0xA8) = g_os.minor;
        *(USHORT *)(p + 0xAC) = (USHORT)g_os.build; *(ULONG *)(p + 0xB0) = g_os.plat;
    }
    { SYSTEM_INFO si; GetSystemInfo(&si);
      *(ULONG *)(p + 0x64) = si.dwNumberOfProcessors ? si.dwNumberOfProcessors : 1; }
}

#ifndef _WIN64
#if defined(__WATCOMC__)
BYTE *rexc_peb(void);
#pragma aux rexc_peb = "mov eax, fs:[30h]" value [eax] modify exact [eax];
#endif
/* Windows NT 3.1 ends its PEB before 80h; the page goes on with zeros.  What
 * newer programs read there without asking whether it exists is filled in -
 * only where the system left it empty (NT 3.5 and later have their own values):
 *   64h NumberOfProcessors
 *   A0h LoaderLock.  NT 3.1's loader is locked by a mutant in the kernel
 *       (NtWaitForProcessMutant), so there is no such section; this one is
 *       never owned.  Measured: Chrome 159's crashpad asks "does this thread
 *       hold the loader lock?" (LoaderLock->OwningThread) at its start and
 *       ended in an access violation.
 *   A4h OS version, build, platform: as the compatibility mode says */
static void nt31_peb(void)
{
    static CRITICAL_SECTION none; BYTE *p; SYSTEM_INFO si; DWORD v = GetVersion();
    if (v & 0x80000000UL) return;
#if defined(__WATCOMC__)
    p = rexc_peb();
#else
    __asm__("movl %%fs:0x30,%0" : "=r"(p));
#endif
    if (!p) return;
    if (!*(ULONG *)(p + 0x64)) { GetSystemInfo(&si); *(ULONG *)(p + 0x64) = si.dwNumberOfProcessors ? si.dwNumberOfProcessors : 1; }
    if (!*(void **)(p + 0xA0)) { InitializeCriticalSection(&none); *(void **)(p + 0xA0) = &none; }
    if (!*(ULONG *)(p + 0xA4)) {
        *(ULONG *)(p + 0xA4) = g_spoof_on ? g_os.major : LOBYTE(LOWORD(v)); *(ULONG *)(p + 0xA8) = g_spoof_on ? g_os.minor : HIBYTE(LOWORD(v));
        *(USHORT *)(p + 0xAC) = (USHORT)(g_spoof_on ? g_os.build : HIWORD(v)); *(ULONG *)(p + 0xB0) = 2;
    }
}
static void peb_told(void)
{
    BYTE *p, *q = RexPebV.raw; DWORD v = GetVersion(); int i;
    if (v & 0x80000000UL) { memcpy(q, RexPeb.raw, sizeof RexPebV.raw); return; }
#if defined(__WATCOMC__)
    p = rexc_peb();
#else
    __asm__("movl %%fs:0x30,%0" : "=r"(p));
#endif
    if (p) for (i = 0; i < (int)sizeof RexPebV.raw && !IsBadReadPtr(p + i, 16); i += 16) memcpy(q + i, p + i, 16);
    if (g_spoof_on) {
        *(ULONG *)(q + 0xA4) = g_os.major; *(ULONG *)(q + 0xA8) = g_os.minor;
        *(USHORT *)(q + 0xAC) = (USHORT)g_os.build; *(ULONG *)(q + 0xB0) = g_os.plat;
    }
}
/* Windows NT 3.1 counts the users of each DLL of a program, those the program was started with too.  Every later NT
 * marks these "for good" (the count FFFFh, which its loader leaves alone); NT 3.1 does it for NTDLL alone.  And its count
 * for KERNEL32 is wrong when a DLL with needs of its own comes and goes: 22 more at LoadLibrary, 27 fewer at FreeLibrary
 * (.NET 4.8's NetFXCA.DLL; probe src/test/lctest.c).  After ten times KERNEL32.DLL itself was gone, and the program with
 * it, without a word - the Windows Installer's server of .NET 4.8 between two of its steps ("HRESULT 0x80070643"); any
 * program that loads its plug-ins again and again could go like that.  So the mark is set here. */
static void nt31_pin(int all)
{
    static const char *const own[] = { "KERNEL32.DLL", "USER32.DLL", "GDI32.DLL", "ADVAPI32.DLL", "RPCRT4.DLL", "REXCORE.DLL", "REXSHIM.DLL" };
    BYTE *p, *head, *e; DWORD v = GetVersion(); HMODULE m[7]; int i, n = 0, k = 0;
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3 || HIBYTE(LOWORD(v)) >= 50) return;
#if defined(__WATCOMC__)
    p = rexc_peb();
#else
    __asm__("movl %%fs:0x30,%0" : "=r"(p));
#endif
    if (!p || !(p = *(BYTE **)(p + 0x0C))) return;
    for (i = 0; i < 7; i++) m[i] = GetModuleHandleA(own[i]);
    head = p + 0x0C;
    for (e = *(BYTE **)head; e && e != head && n < 1024; e = *(BYTE **)e, n++) {
        for (i = 0; i < 7; i++) if (m[i] && m[i] == *(HMODULE *)(e + 0x18)) break;
        if ((all || i < 7) && *(WORD *)(e + 0x38) != 0xFFFF) { *(WORD *)(e + 0x38) = 0xFFFF; k++; }
    }
    rexc_trace("DLLs marked as loaded for good (NT 3.1)", "", (DWORD)k, (DWORD)n);
}
#endif

/* RetroExtender's own programs never get the program-side hooks: REXLDR,
 * checking what a file it prepares needs, loads that file's dependencies -
 * a ReactOS runtime DLL it has just prepared imports REXCORE, so REXCORE came
 * into REXLDR, which then saw the version of the installer's profile and
 * REXSHIM's fallback through GetProcAddress (measured on NT 3.1 under REX_TRACE:
 * from the third DLL on, REXLDR read 6.1 for its GetVersion, left setup.exe's
 * subsystem version at 4.0 and its SHELL32 imports on SHELL32). */
static int rex_is_rex64(void)          /* what runs x64 programs: it wants our functions, but the true version (seen on 98: started by a prepared program it took 98 for Windows 7) */
{
    char f[MAX_PATH]; int n = (int)GetModuleFileNameA(NULL, f, MAX_PATH);
    return (n > 10 && !lstrcmpiA(f + n - 10, "\\REX64.EXE")) || (n > 11 && !lstrcmpiA(f + n - 11, "\\REX64W.EXE"));
}
static int rex_own_tool(void)
{
    char f[MAX_PATH];
    return GetModuleFileNameA(NULL, f, MAX_PATH) && rexl_own_exe(f);
}
/* A program REX prepared reads its own file: the original's bytes.
 * Installers check or unpack themselves - NSIS computes a CRC over its whole
 * .exe ("Installer integrity check has failed" for Mozilla's setup.exe on
 * NT 3.1, which REXLDR /PREP had patched in place).  Opening the program's own
 * path for reading only opens the original REX keeps: <dir>\_REX\<name> for a
 * file prepared in place, <dir>\..\<name> for REXLDR's twin in _REX\. */
static char g_self[MAX_PATH], g_selforig[MAX_PATH];
typedef HANDLE (WINAPI *REX_CFW)(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
typedef HANDLE (WINAPI *REX_CFA)(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
static REX_CFW p_selfCFW; static REX_CFA p_selfCFA;
static int has_rex_sec(const char *path)
{
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    unsigned char b[2048]; DWORD got = 0; int r = -1;
    if (h == INVALID_HANDLE_VALUE) return -1;
    if (ReadFile(h, b, sizeof b, &got, NULL) && got >= 0x40 && b[0] == 'M' && b[1] == 'Z') {
        DWORD pe = *(DWORD *)(b + 0x3C);
        r = 0;
        if (pe + 24 < got && !memcmp(b + pe, "PE\0\0", 4)) {
            unsigned ns = *(unsigned short *)(b + pe + 6), oh = *(unsigned short *)(b + pe + 20), i;
            for (i = 0; i < ns && pe + 24 + oh + 40 * (i + 1) <= got; i++)
                if (!memcmp(b + pe + 24 + oh + 40 * i, ".rex\0", 5)) r = 1;
        }
    }
    CloseHandle(h);
    return r;
}
static int self_init(void)
{
    char dir[MAX_PATH]; const char *b, *q; int n;
    if (!GetModuleFileNameA(NULL, g_self, MAX_PATH)) return 0;
    for (b = q = g_self; *q; q++) if (*q == '\\') b = q + 1;
    n = (int)(b - g_self);
    if (n < 2 || n + 6 + lstrlenA(b) >= MAX_PATH) return 0;
    memcpy(dir, g_self, (size_t)n); dir[n] = 0;                 /* "...\" */
    if (n > 5 && !lstrcmpiA(dir + n - 5, "_REX\\")) {           /* REXLDR's twin */
        memcpy(g_selforig, dir, (size_t)(n - 5)); g_selforig[n - 5] = 0;
    } else {
        lstrcpyA(g_selforig, dir); lstrcatA(g_selforig, "_REX\\");
    }
    lstrcatA(g_selforig, b);
    if (has_rex_sec(g_self) != 1 || has_rex_sec(g_selforig) != 0) { g_selforig[0] = 0; return 0; }
    return 1;
}
static int self_read(LPCSTR name, DWORD acc)
{
    char full[MAX_PATH]; LPSTR fp;
    if (!g_selforig[0] || !name) return 0;
    if (acc & (GENERIC_WRITE | GENERIC_ALL | FILE_WRITE_DATA | FILE_APPEND_DATA | DELETE | WRITE_DAC | WRITE_OWNER)) return 0;
    if (!GetFullPathNameA(name, MAX_PATH, full, &fp)) return 0;
    return !lstrcmpiA(full, g_self);
}
HANDLE WINAPI rexc_selfCreateFileW(LPCWSTR n, DWORD a, DWORD sh, LPSECURITY_ATTRIBUTES sa, DWORD c, DWORD f, HANDLE t)
{
    char an[MAX_PATH];
    if (n && WideCharToMultiByte(CP_ACP, 0, n, -1, an, MAX_PATH, NULL, NULL) && self_read(an, a)) {
        WCHAR wo[MAX_PATH];
        if (MultiByteToWideChar(CP_ACP, 0, g_selforig, -1, wo, MAX_PATH)) {
            HANDLE h = p_selfCFW(wo, a, sh, sa, c, f, t);
            if (h != INVALID_HANDLE_VALUE) { rexc_trace("own file read from the original", g_selforig, 0, 0); return h; }
        }
    }
    return p_selfCFW(n, a, sh, sa, c, f, t);
}
HANDLE WINAPI rexc_selfCreateFileA(LPCSTR n, DWORD a, DWORD sh, LPSECURITY_ATTRIBUTES sa, DWORD c, DWORD f, HANDLE t)
{
    if (self_read(n, a)) {
        HANDLE h = p_selfCFA(g_selforig, a, sh, sa, c, f, t);
        if (h != INVALID_HANDLE_VALUE) { rexc_trace("own file read from the original", g_selforig, 0, 0); return h; }
    }
    return p_selfCFA(n, a, sh, sa, c, f, t);
}

static void install_hooks(void)
{
    HMODULE k32 = GetModuleHandleA("kernel32.dll");
    HMODULE main = GetModuleHandleA(NULL);
    if (rex_own_tool()) { g_spoof_on = 0; main = NULL; }
    else if (rex_is_rex64()) g_spoof_on = 0;
    if (k32) {
        p_GetVersion    = (DWORD (WINAPI*)(void))GetProcAddress(k32, "GetVersion");
        p_GetVersionExA = (BOOL (WINAPI*)(LPOSVERSIONINFOA))GetProcAddress(k32, "GetVersionExA");
        p_GetVersionExW = (BOOL (WINAPI*)(LPOSVERSIONINFOW))GetProcAddress(k32, "GetVersionExW");
        p_GetProcAddress= (FARPROC (WINAPI*)(HMODULE,LPCSTR))GetProcAddress(k32, "GetProcAddress");
    }
    if (g_spoof_on) {
        patch_iat(main, "kernel32.dll", "GetVersion",    (void *)my_GetVersion);
        patch_iat(main, "kernel32.dll", "GetVersionExA", (void *)my_GetVersionExA);
        patch_iat(main, "kernel32.dll", "GetVersionExW", (void *)my_GetVersionExW);
    }
    patch_iat(main, "kernel32.dll", "GetProcAddress", (void *)my_GetProcAddress);
    if (main && self_init()) {
        p_selfCFW = (REX_CFW)patch_iat(main, "kernel32.dll", "CreateFileW", (void *)rexc_selfCreateFileW);
        p_selfCFA = (REX_CFA)patch_iat(main, "kernel32.dll", "CreateFileA", (void *)rexc_selfCreateFileA);
    }
}

/* ---- thread-local storage of DLLs loaded at run time ---------------------
 *
 * A DLL with __declspec(thread) / thread_local data gets its TLS index from
 * the loader.  Before Windows Vista the loader does that only for modules
 * present when the process starts: a DLL loaded later keeps index 0, uses
 * the block of whatever module really has index 0 and corrupts it (measured:
 * Firefox 115 installed by Mozilla's own installer on NT 3.1 - xul.dll is
 * loaded with LoadLibrary and died in its first thread-local access).
 *
 * REXCORE gives such DLLs what the later loaders give them.  Their entry
 * point calls RexTlsEntry first (a stub put there when the DLL is prepared,
 * rexpe_tls_entry):
 *   Windows NT   every thread's TLS vector (TEB + 2Ch) is replaced, when the
 *                thread starts, by one with room for 64 more modules; a new
 *                module gets the next index and a block (template + zero
 *                fill, aligned as the linker noted) in every thread, existing and
 *                future ones.
 *   Windows 9x   that vector is the thread's TlsAlloc array: the index is a
 *                TlsAlloc slot and the block its value, written for every
 *                thread REXCORE was told of.  Windows 95 refuses a DLL with
 *                a TLS directory in LoadLibrary, so REXLDR has put the
 *                directory's address where its loader does not look
 *                (rexpe_tls_hide) - also for DLLs that come with the
 *                process; those are REXCORE's too, then.
 * The module's TLS callbacks are called as a loader with TLS support does.
 * Modules that were there when the process started are the loader's own and
 * are left alone.  On Windows NT 3.x REXCORE calls the callbacks of every
 * prepared DLL: its loader finds an empty list (rexpe_tls_entry says why).
 * x86 only.
 */
#ifndef _WIN64
#ifdef __WATCOMC__
extern void **tls_vec(void);
#pragma aux tls_vec = "mov eax, fs:[2Ch]" value [eax] modify exact [eax];
extern void *rexc_tib(void);
#pragma aux rexc_tib = "mov eax, fs:[18h]" value [eax] modify exact [eax];
extern void tls_setvec(void **v);
#pragma aux tls_setvec = "mov fs:[2Ch], eax" parm [eax] modify exact [];
#else
static void *rexc_tib(void) { void *p; __asm__ __volatile__("movl %%fs:0x18, %0" : "=r"(p)); return p; }
static void **tls_vec(void) { void **p; __asm__ __volatile__("movl %%fs:0x2c, %0" : "=r"(p)); return p; }
static void tls_setvec(void **v) { __asm__ __volatile__("movl %0, %%fs:0x2c" : : "r"(v)); }
#endif
#define TLS_DYN 64
typedef struct { DWORD start, end, pindex, callbacks, zerofill, chars; } RX_TLSDIR;     /* IMAGE_TLS_DIRECTORY32 */
typedef void (WINAPI *RX_TLSCB)(void *, DWORD, void *);
typedef struct { HMODULE mod; DWORD index; int live; } RX_TLSMOD;
typedef struct RX_TLSTHR { struct RX_TLSTHR *next; DWORD tid, dead; void **vec; void *blk[TLS_DYN]; BYTE *teb; } RX_TLSTHR;
static CRITICAL_SECTION g_tls_cs;
static int g_tls_ready, g_tls_9x;
static DWORD g_tls_static;                  /* modules with TLS when the process started */
static DWORD g_tls_copy;                    /* entries of the loader's vector to carry over */
static HMODULE g_tls_start[256]; static int g_tls_nstart;
static RX_TLSMOD g_tls_mod[TLS_DYN];
static RX_TLSTHR *g_tls_thr, *g_tls_dead;
static DWORD g_tls_slot = 0xFFFFFFFFUL;      /* TlsAlloc: this thread's RX_TLSTHR */

/* *kind: 0 the loader sees it, 1 hidden from it, 2 hidden and nobody uses the storage (callbacks only) */
static const RX_TLSDIR *tls_dir2(HMODULE m, int *kind)
{
    BYTE *b = (BYTE *)m; IMAGE_NT_HEADERS *nt; DWORD rva;
    *kind = 0;
    if (!b || IsBadReadPtr(b, 0x40) || *(WORD *)b != IMAGE_DOS_SIGNATURE) return NULL;
    nt = (IMAGE_NT_HEADERS *)(b + *(LONG *)(b + 0x3C));
    if (IsBadReadPtr(nt, sizeof *nt) || nt->Signature != IMAGE_NT_SIGNATURE || nt->OptionalHeader.NumberOfRvaAndSizes <= 9) return NULL;
    rva = nt->OptionalHeader.DataDirectory[9].VirtualAddress;
    if (!rva && (rva = nt->OptionalHeader.DataDirectory[9].Size) != 0) { *kind = (rva & 0x80000000UL) ? 2 : 1; rva &= 0x7FFFFFFFUL; }
    return rva ? (const RX_TLSDIR *)(b + rva) : NULL;
}
static const RX_TLSDIR *tls_dir(HMODULE m) { int k; return tls_dir2(m, &k); }
/* the module's list of callbacks; *own: the loader was given an empty one, the address of the real one stands before that */
static RX_TLSCB *tls_calls(HMODULE m, const RX_TLSDIR *d, int *own)
{
    const DWORD *c = (const DWORD *)(ULONG_PTR)d->callbacks;
    *own = c && !IsBadReadPtr(c - 2, 12) && c[-2] == 0x54584552UL /* "REXT" */ && !c[0];
    return *own ? (RX_TLSCB *)((BYTE *)m + c[-1]) : (RX_TLSCB *)c;
}
static void tls_free_block(void *al) { if (al) HeapFree(GetProcessHeap(), 0, ((void **)al)[-1]); }
/* thread t's block for module slot i (g_tls_cs held) */
static void tls_block(RX_TLSTHR *t, int i)
{
    const RX_TLSDIR *d = tls_dir(g_tls_mod[i].mod); DWORD sz, a; BYTE *raw, *al;
    if (!d || t->blk[i]) return;
    sz = (d->end - d->start) + d->zerofill;
    a = (d->chars >> 20) & 15; a = a > 5 ? 1UL << (a - 1) : 16;          /* what the linker noted (Chrome: 32), 16 at least */
    raw = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sz + a + 16);
    if (!raw) return;
    al = (BYTE *)(((DWORD)(ULONG_PTR)raw + 4 + a - 1) & ~(a - 1));
    ((void **)al)[-1] = raw;
    if (d->end > d->start) memcpy(al, (const void *)(ULONG_PTR)d->start, d->end - d->start);
    t->blk[i] = al;
    if (g_tls_9x && t->tid == GetCurrentThreadId()) TlsSetValue(g_tls_mod[i].index, al);
    else if (t->vec) t->vec[g_tls_mod[i].index] = al;
}
static void tls_thread_attach(void)
{
    RX_TLSTHR *t; int i;
    if (!g_tls_ready || TlsGetValue(g_tls_slot)) return;
    t = (RX_TLSTHR *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *t);
    if (!t) return;
    t->tid = GetCurrentThreadId();
    if (!g_tls_9x) {
        /* the loader's vector has one entry per module it knows; it frees the
         * vector in the TEB when the thread ends, from the process heap */
        void **old = tls_vec();
        void **nv = (void **)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (g_tls_static + TLS_DYN) * sizeof(void *));
        if (nv) {
            if (old && g_tls_copy) memcpy(nv, old, g_tls_copy * sizeof(void *));
            tls_setvec(nv);
            t->vec = nv;
        }
    } else t->vec = tls_vec();
    EnterCriticalSection(&g_tls_cs);
    for (i = 0; i < TLS_DYN; i++) if (g_tls_mod[i].live) tls_block(t, i);
    t->next = g_tls_thr; g_tls_thr = t;
    LeaveCriticalSection(&g_tls_cs);
    TlsSetValue(g_tls_slot, t);
}
/* a thread ends: its blocks are freed a little later - DLLs that are told of
 * the end after REXCORE may still use them */
static void tls_thread_detach(void)
{
    RX_TLSTHR *t, **pp; DWORD now = GetTickCount(); int i;
    if (!g_tls_ready) return;
    t = (RX_TLSTHR *)TlsGetValue(g_tls_slot);
    EnterCriticalSection(&g_tls_cs);
    for (pp = &g_tls_dead; *pp; ) {
        RX_TLSTHR *d = *pp;
        if (now - d->dead > 5000) {
            *pp = d->next;
            for (i = 0; i < TLS_DYN; i++) tls_free_block(d->blk[i]);
            if (d->teb) HeapFree(GetProcessHeap(), 0, d->teb);
            HeapFree(GetProcessHeap(), 0, d);
        } else pp = &d->next;
    }
    if (t) {
        for (pp = &g_tls_thr; *pp; pp = &(*pp)->next) if (*pp == t) { *pp = t->next; break; }
        t->dead = now; t->vec = NULL;
        t->next = g_tls_dead; g_tls_dead = t;
    }
    LeaveCriticalSection(&g_tls_cs);
    if (t) TlsSetValue(g_tls_slot, NULL);
}
/* ---- NT-layout thread block for Windows 9x -------------------------------
 * REXPE's thread block fix-up (rexpe.c scan_teb) leads code that keeps data in
 * fields only Windows NT's TEB has - OLE32's and RPCRT4's of ReactOS - to RexTeb:
 * EAX = a page of this thread's own.  All other registers and the flags are kept,
 * the call stands where one MOV was. */
static DWORD g_teb_slot = 0xFFFFFFFFUL;
static BYTE *__cdecl teb_make(void)
{
    static BYTE lone[0x1000]; DWORD le = GetLastError(); MEMORY_BASIC_INFORMATION mi; NT_TIB *tib = (NT_TIB *)rexc_tib(); RX_TLSTHR *t;
    BYTE *b = g_teb_slot != 0xFFFFFFFFUL ? (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 0x1000) : NULL;
    if (!b) return lone;
    *(DWORD *)b = 0xFFFFFFFFUL; *(void **)(b + 4) = tib->StackBase; *(void **)(b + 8) = tib->StackLimit; *(void **)(b + 0x18) = b;
    *(DWORD *)(b + 0x20) = GetCurrentProcessId(); *(DWORD *)(b + 0x24) = GetCurrentThreadId(); *(void **)(b + 0x2C) = tls_vec();
    *(void **)(b + 0x30) = RexPeb.raw; *(DWORD *)(b + 0xC4) = GetUserDefaultLCID();
    if (VirtualQuery(&le, &mi, sizeof mi) == sizeof mi) *(void **)(b + 0xE0C) = mi.AllocationBase;
    TlsSetValue(g_teb_slot, b);
    if (g_tls_ready && (t = (RX_TLSTHR *)TlsGetValue(g_tls_slot)) != NULL) t->teb = b;
    SetLastError(le);
    return b;
}
#ifdef __WATCOMC__
__declspec(naked) void __cdecl RexTeb(void)
{
    __asm {
        pushfd
        mov     eax, g_teb_slot
        cmp     eax, -1
        je      make
        shl     eax, 2
        add     eax, fs:[2Ch]
        mov     eax, [eax]
        test    eax, eax
        jz      make
        popfd
        ret
    make:
        push    ecx
        push    edx
        cld
        call    teb_make
        pop     edx
        pop     ecx
        popfd
        ret
    }
}
#endif
static void tls_startup(void)
{
    MEMORY_BASIC_INFORMATION mi; BYTE *p = (BYTE *)0x10000; DWORD n = 0;
    InitializeCriticalSection(&g_tls_cs);
    g_tls_9x = (GetVersion() & 0x80000000UL) != 0;
    while ((DWORD)(ULONG_PTR)p < 0x7FFE0000UL && VirtualQuery(p, &mi, sizeof mi) == sizeof mi) {
        if (!mi.RegionSize) break;
        if (mi.State == MEM_COMMIT && mi.AllocationBase == mi.BaseAddress && !IsBadReadPtr(mi.BaseAddress, 0x40) &&
            *(WORD *)mi.BaseAddress == IMAGE_DOS_SIGNATURE) {
            if (g_tls_nstart < 256) g_tls_start[g_tls_nstart++] = (HMODULE)mi.BaseAddress;
            { int k; if (tls_dir2((HMODULE)mi.BaseAddress, &k) && !k) n++; }
        }
        p = (BYTE *)mi.BaseAddress + mi.RegionSize;
    }
    g_tls_static = n;
    if (!g_tls_9x) {
        /* the loader's vector of this thread says how many indexes it gave
         * out (a block of the process heap, one pointer per module) */
        void **vec = tls_vec(); DWORD hs = vec ? (DWORD)HeapSize(GetProcessHeap(), 0, vec) : 0;
        if (vec && hs != 0xFFFFFFFFUL && hs >= 4 && hs < 4096) { g_tls_copy = hs / 4; if (g_tls_copy > g_tls_static) g_tls_static = g_tls_copy; }
        else g_tls_copy = vec ? n : 0;
        rexc_trace("TLS: modules with thread-local storage at process start (found, in the loader's vector)", "", n, vec ? hs / 4 : 0);
    }
    if (g_tls_9x) g_teb_slot = TlsAlloc();
    g_tls_slot = TlsAlloc();
    if (g_tls_slot == 0xFFFFFFFFUL) return;
    g_tls_ready = 1;
    tls_thread_attach();                    /* the thread the process starts with */
}
#endif /* !_WIN64 */

/* called by the entry stub of a packed DLL (rexpe_hdr_entry): it runs with the
 * header it came with, and gets the prepared one back afterwards */
typedef struct { char id[4]; DWORD n, entry, old; BYTE hdr[1]; } RX_HDR;
__declspec(dllexport) BOOL WINAPI RexHdrEntry(RX_HDR *r, HINSTANCE m, DWORD why, LPVOID resv)
{
    BOOL (WINAPI *f)(HINSTANCE, DWORD, LPVOID) = (BOOL (WINAPI *)(HINSTANCE, DWORD, LPVOID))((BYTE *)m + r->entry); BYTE *k; BOOL ok; DWORD p, q;
    if (why != DLL_PROCESS_ATTACH) return f(m, why, resv);
    k = (BYTE *)HeapAlloc(GetProcessHeap(), 0, r->n);
    if (!k || !VirtualProtect(m, r->n, PAGE_READWRITE, &p)) { if (k) HeapFree(GetProcessHeap(), 0, k); return f(m, why, resv); }
    memcpy(k, m, r->n); memcpy(m, r->hdr, r->n);
    rexc_trace("a packed DLL starts with the header it came with", "", (DWORD)(ULONG_PTR)m, r->n);
    ok = f(m, why, resv);
    if (VirtualProtect(m, r->n, PAGE_READWRITE, &q)) memcpy(m, k, r->n);         /* (the unpacker may have changed the page) */
    VirtualProtect(m, r->n, p, &q); HeapFree(GetProcessHeap(), 0, k);
    return ok;
}

/* A thread ends: Windows calls what is registered with FlsAlloc before any DLL
 * is told.  REXSHIM's own DllMain comes last (it was loaded first), so the
 * first DLL with an entry stub asks for it here.  .NET Native's runtime ends
 * the whole program when its DllMain sees a thread it has not been called for. */
static void fls_first(void)
{
    static void (WINAPI *f)(void); static int tried;
    if (!tried) { HMODULE m = GetModuleHandleA("REXSHIM.DLL"); f = m && p_GetProcAddress ? (void (WINAPI *)(void))p_GetProcAddress(m, "RexFlsThreadEnd") : NULL; tried = 1; }
    if (f) f();
}
/* called by the entry stub of a prepared DLL that has thread-local storage,
 * before the DLL's own entry point (see above) */
__declspec(dllexport) void WINAPI RexTlsEntry(HMODULE m, DWORD reason, LPVOID resv)
{
#ifndef _WIN64
    const RX_TLSDIR *d; int i, slot = -1, kind, own; RX_TLSTHR *t; RX_TLSCB *cb;
    if (reason == DLL_THREAD_DETACH) fls_first();
    if (!g_tls_ready) return;
    d = tls_dir2(m, &kind);
    if (!d) return;
    cb = tls_calls(m, d, &own);
    if (!kind) for (i = 0; i < g_tls_nstart; i++) if (g_tls_start[i] == m) { if (own) goto calls; return; }          /* the loader's own */
    if (kind == 2) goto calls;
    EnterCriticalSection(&g_tls_cs);
    for (i = 0; i < TLS_DYN; i++) if (g_tls_mod[i].live && g_tls_mod[i].mod == m) { slot = i; break; }
    if (reason == DLL_PROCESS_ATTACH) {
        if (slot >= 0) {
            /* another DLL at the address of one that was unloaded: its blocks go */
            for (t = g_tls_thr; t; t = t->next) { tls_free_block(t->blk[slot]); t->blk[slot] = NULL; }
        } else {
            for (i = 0; i < TLS_DYN; i++) if (!g_tls_mod[i].live) break;
            if (i < TLS_DYN) {
                DWORD idx = g_tls_9x ? TlsAlloc() : g_tls_static + (DWORD)i;
                if (idx != 0xFFFFFFFFUL) { slot = i; g_tls_mod[i].mod = m; g_tls_mod[i].index = idx; g_tls_mod[i].live = 1; }
            }
        }
        if (slot >= 0) {
            *(DWORD *)(ULONG_PTR)d->pindex = g_tls_mod[slot].index;
            for (t = g_tls_thr; t; t = t->next) tls_block(t, slot);
        }
    }
    LeaveCriticalSection(&g_tls_cs);
    if (slot < 0) return;
    if (reason == DLL_PROCESS_ATTACH) {
        char f[MAX_PATH]; f[0] = 0; GetModuleFileNameA(m, f, MAX_PATH);
        rexc_trace("TLS index for a DLL loaded at run time", f, g_tls_mod[slot].index, (d->end - d->start) + d->zerofill);
    }
    if (reason == DLL_THREAD_ATTACH || reason == DLL_PROCESS_ATTACH) {
        t = (RX_TLSTHR *)TlsGetValue(g_tls_slot);
        if (!t) tls_thread_attach();                      /* a thread REXCORE was not told of */
        else if (!t->blk[slot]) { EnterCriticalSection(&g_tls_cs); tls_block(t, slot); LeaveCriticalSection(&g_tls_cs); }
    }
calls:
    i = 0; if (cb) while (!IsBadReadPtr(cb, sizeof *cb) && *cb) { (*cb)(m, reason, resv); cb++; i++; }
    if (reason == DLL_PROCESS_ATTACH && !resv) { char f[MAX_PATH]; f[0] = 0; GetModuleFileNameA(m, f, MAX_PATH); rexc_trace("thread-local start functions done, now its DllMain", f, (DWORD)(ULONG_PTR)m, (DWORD)i); }
#else
    (void)m; (void)reason; (void)resv;
#endif
}

static void crash_init(void);   /* below: the crash report of REX_TRACE */
static void front_self(void);   /* below: the first window of a program that another one started */
static void hang_init(void);    /* below: the hang report of REX_HANGDUMP */
static void hang_note_thread(void);
static DWORD g_hangsec;         /* REX_HANGDUMP seconds (0: off) */
/* REX_LDR names RetroExtender's loader: REXLDR sets it for the programs it
 * starts, and REXCORE prepares DLLs on demand, finds DirectWrite and the
 * fonts through it.  A prepared program started from its own icon has no
 * REX_LDR; the loader recorded under HKLM\Software\RetroExtender (Loader,
 * written by REXLDR) is used then, and set for its children too.  (Measured:
 * Firefox started from the icon its installer made on NT 3.51 had no
 * DirectWrite.) */
static void update_start(const char *ldr);
/* A prepared DLL can be loaded by a program that is not RetroExtender's: a shell
 * extension in Explorer.  REX_LDR is needed there too, but what that program starts
 * takes it over, and REXLDR then believed a program of RetroExtender waited for it:
 * no word about WINSIMD, no COM servers, and a prepared program started from its icon
 * was not brought up to date (measured on NT 4.0 with IrfanView's and WinRAR's in
 * Explorer).  REX_HOST beside it says so; REXLDR and a prepared program drop both. */
static void ldr_from_registry(void)
{
    char v[MAX_PATH]; HKEY k; DWORD cb = sizeof v, ty = 0; int mine = GetModuleFileNameA(NULL, v, MAX_PATH) == 0 || has_rex_sec(v) != 0 || in_rexldr();
    if (mine && GetEnvironmentVariableA("REX_HOST", v, 8) > 0) { SetEnvironmentVariableA("REX_HOST", NULL); SetEnvironmentVariableA("REX_LDR", NULL); }
    if (GetEnvironmentVariableA("REX_LDR", v, 8) > 0) return;
    if (!mine) SetEnvironmentVariableA("REX_HOST", "1");
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "Software\\RetroExtender", 0, KEY_READ, &k) != ERROR_SUCCESS) return;
    if (RegQueryValueExA(k, "Loader", NULL, &ty, (BYTE *)v, &cb) == ERROR_SUCCESS && ty == REG_SZ && cb > 1 && cb <= sizeof v &&
        GetFileAttributesA(v) != 0xFFFFFFFFUL) {
        SetEnvironmentVariableA("REX_LDR", v);
        update_start(v);
    }
    RegCloseKey(k);
}
/* A prepared program started from its own icon after RetroExtender was
 * updated has the older REXSHIM.DLL beside it, while REXLDR prepares every DLL
 * it loads for the new one.  Measured on NT 3.1 with Notepad++: "The procedure
 * entry point SearchPathA could not be located in REXSHIM.DLL", then "An
 * exception occurred due to plugin: NppExport.dll".  So such a start goes
 * through REXLDR, which brings the program up to date and starts it with the
 * same arguments; this process ends before any code of the program has run.
 * A console program keeps its console and its files: it is prepared here
 * (REXLDR /PREP) and started from this process, which waits for it and passes
 * its exit code on.  Services are left alone (their manager waits for the very
 * process it started), and so are console programs on Windows 9x: a DLL in use cannot be moved aside there (REXLDR keeps
 * their files as they are then, kept_dir).  Measured on 98: without this Firefox 13 ended in "illegal operation" at every
 * start from its icon after an update. */
static int older_rex(const char *f);
static DWORD run_ldr(const char *verb, const char *arg);
static int home_path(const char *f, char *out);
static int own_msi(void);
static int service_exe(const char *base)
{
    HKEY k, s; char name[128], img[2 * MAX_PATH]; DWORD i, cb, ty; FILETIME ft; int r = 0, a, n = lstrlenA(base);
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Services", 0, KEY_READ, &k) != ERROR_SUCCESS) return 0;
    for (i = 0; !r; i++) {
        cb = sizeof name;
        if (RegEnumKeyExA(k, i, name, &cb, NULL, NULL, NULL, &ft) != ERROR_SUCCESS) break;
        if (RegOpenKeyExA(k, name, 0, KEY_READ, &s) != ERROR_SUCCESS) continue;
        cb = sizeof img - 1; ty = 0; img[0] = 0;
        if (RegQueryValueExA(s, "ImagePath", NULL, &ty, (BYTE *)img, &cb) == ERROR_SUCCESS && (ty == REG_SZ || ty == REG_EXPAND_SZ)) {
            img[cb < sizeof img ? cb : sizeof img - 1] = 0;
            for (a = 0; img[a] && !r; a++) if (!rexl_strnicmp(img + a, base, n)) r = 1;
        }
        RegCloseKey(s);
    }
    RegCloseKey(k);
    return r;
}
static void update_start(const char *ldr)
{
    typedef BOOL (WINAPI *CPA)(LPCSTR, LPSTR, LPSECURITY_ATTRIBUTES, LPSECURITY_ATTRIBUTES, BOOL, DWORD,
                               LPVOID, LPCSTR, LPSTARTUPINFOA, LPPROCESS_INFORMATION);
    char exe[MAX_PATH], sh[MAX_PATH], *c; const char *a = GetCommandLineA(); const BYTE *b = (const BYTE *)GetModuleHandleA(NULL);
    STARTUPINFOA si; PROCESS_INFORMATION pi; int k; DWORD code = 0;
    CPA cpa = (CPA)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "CreateProcessA");
    int is9x = (GetVersion() & 0x80000000UL) != 0, newer = 0;
    if (!cpa || !a || !b) return;
    if (is9x && *(const WORD *)(b + *(const DWORD *)(b + 0x3C) + 24 + 68) == IMAGE_SUBSYSTEM_WINDOWS_CUI) return;
    k = (int)GetModuleFileNameA(NULL, exe, MAX_PATH);
    if (k <= 0 || k >= MAX_PATH - 14) return;
    lstrcpyA(sh, exe);
    while (k > 0 && sh[k - 1] != '\\') k--;
    lstrcpyA(sh + k, "REXSHIM.DLL");
    if (GetFileAttributesA(sh) == 0xFFFFFFFFUL) return;
    {   /* the very file of RetroExtender's folder is as new as it can be, whatever REXPREP.TXT says (it is written by the first
         * REXLDR after an update, later than any file of RetroExtender was built: every start from an icon went round
         * through REXLDR, and Node.js, started by Visual Studio Code's debugger, came a second time in a console window) */
        WIN32_FIND_DATAA x, y; HANDLE h; char src[MAX_PATH]; int n = lstrlenA(ldr);
        lstrcpyA(src, ldr); while (n > 0 && src[n - 1] != '\\') n--;
        lstrcpyA(src + n, "REXSHIM.DLL"); h = n + 12 < MAX_PATH ? FindFirstFileA(src, &x) : INVALID_HANDLE_VALUE;
        if (h != INVALID_HANDLE_VALUE) {
            FindClose(h); h = FindFirstFileA(sh, &y);
            if (h != INVALID_HANDLE_VALUE) { FindClose(h); if (x.nFileSizeLow == y.nFileSizeLow && !CompareFileTime(&x.ftLastWriteTime, &y.ftLastWriteTime)) return;
                newer = CompareFileTime(&x.ftLastWriteTime, &y.ftLastWriteTime) > 0; }         /* (the first start after an update: REXPREP.TXT is not written yet) */
        }
    }
    if (!newer && !older_rex(sh)) return;
    if (!is9x && service_exe(exe + k)) return;
    rexc_trace("RetroExtender is newer than the one beside this program: brought up to date first", exe, 0, 0);
    memset(&si, 0, sizeof si); memset(&pi, 0, sizeof pi);
    GetStartupInfoA(&si); si.cb = sizeof si;
    if (*(const WORD *)(b + *(const DWORD *)(b + 0x3C) + 24 + 68) == IMAGE_SUBSYSTEM_WINDOWS_CUI) {
        c = (char *)HeapAlloc(GetProcessHeap(), 0, (DWORD)lstrlenA(a) + 1);
        if (!c) return;
        lstrcpyA(c, a);
        run_ldr("/PREP", exe);
        {   /* (without a console, as this one was started: DETACHED_PROCESS - else it would get one of its own, with a window) */
            HANDLE con = CreateFileA("CONOUT$", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
            if (con != INVALID_HANDLE_VALUE) CloseHandle(con);
            if (!cpa(exe, c, NULL, NULL, TRUE, con == INVALID_HANDLE_VALUE ? DETACHED_PROCESS : 0, NULL, NULL, &si, &pi)) { HeapFree(GetProcessHeap(), 0, c); return; }
        }
        SetConsoleCtrlHandler(NULL, TRUE);                    /* Ctrl+C is the program's */
        WaitForSingleObject(pi.hProcess, INFINITE);
        if (!GetExitCodeProcess(pi.hProcess, &code)) code = 0;
    } else {
        if (*a == '"') { a++; while (*a && *a != '"') a++; if (*a) a++; } else while (*a && *a != ' ' && *a != '\t') a++;
        while (*a == ' ' || *a == '\t') a++;
        c = (char *)HeapAlloc(GetProcessHeap(), 0, (DWORD)(lstrlenA(ldr) + lstrlenA(exe) + lstrlenA(a)) + 16);
        if (!c) return;
        lstrcpyA(c, "\""); lstrcatA(c, ldr); lstrcatA(c, "\" \""); lstrcatA(c, exe); lstrcatA(c, "\" "); lstrcatA(c, a);
        SetEnvironmentVariableA("REX_LDR", NULL);             /* (REXLDR would wait for the program's end) */
        SetEnvironmentVariableA("REX_UPD", "1");              /* (it waits until this process is gone and its runtime can be replaced) */
        k = cpa(ldr, c, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi);
        if (!k) { SetEnvironmentVariableA("REX_UPD", NULL); SetEnvironmentVariableA("REX_LDR", ldr); HeapFree(GetProcessHeap(), 0, c); return; }
    }
    TerminateProcess(GetCurrentProcess(), code);
}

/* Shadow export images (profile ExportTables=1).  Some programs read the
 * export tables of the system's DLLs themselves instead of calling
 * GetProcAddress - the MSLU loader ("unicows" thunks): Everything 1.4 looks
 * up some 120 functions of KERNEL32, USER32, GDI32, ADVAPI32, SHELL32 and
 * COMDLG32 so.  On NT 3.1 that found no RegisterClassExW ("failed to
 * register class ... 120") and, for everything it did find, the system's
 * function instead of the one REX gives the program (window procedures,
 * long names, menus all bypassed).  For such a program GetModuleHandle and
 * LoadLibrary of these DLLs give a shadow image: headers and an export
 * table whose every name leads where this module's GetProcAddress leads,
 * REXSHIM's names included.  GetProcAddress takes the shadow for the DLL.
 * (Adding REXSHIM's names to the real tables instead, as before, left the
 * other names on the system's functions and the program faulted later.) */
#define SHADOWS 8
static struct { HMODULE real, fake; } g_sh[SHADOWS];
static int g_nsh;
static CRITICAL_SECTION g_shcs;
static int g_shcs_ok;
static HMODULE shadow_real(HMODULE h)
{
    int i;
    for (i = 0; i < g_nsh; i++) if (g_sh[i].fake == h) return g_sh[i].real;
    return h;
}
static int shadow_name(HMODULE m)
{
    static const char *const dlls[] = { "USER32.DLL", "GDI32.DLL", "KERNEL32.DLL", "ADVAPI32.DLL", "SHELL32.DLL", "COMDLG32.DLL" };
    char f[MAX_PATH]; const char *b; int i;
    if (!GetModuleFileNameA(m, f, MAX_PATH)) return 0;
    for (b = f + lstrlenA(f); b > f && b[-1] != '\\' && b[-1] != '/'; b--) ;
    for (i = 0; i < (int)(sizeof dlls / sizeof dlls[0]); i++) if (!lstrcmpiA(b, dlls[i])) return 1;
    return 0;
}
static const IMAGE_EXPORT_DIRECTORY *expdir(const BYTE *b)
{
    const IMAGE_NT_HEADERS *nt = (const IMAGE_NT_HEADERS *)(b + *(const LONG *)(b + 0x3C));
    if (!nt->OptionalHeader.DataDirectory[0].VirtualAddress) return NULL;
    return (const IMAGE_EXPORT_DIRECTORY *)(b + nt->OptionalHeader.DataDirectory[0].VirtualAddress);
}
static int acmp(const char *a, const char *b)
{
    while (*a && *a == *b) { a++; b++; }
    return (int)(unsigned char)*a - (int)(unsigned char)*b;
}
static HMODULE shadow_build(HMODULE m)
{
    const BYTE *mb = (const BYTE *)m, *sb = (const BYTE *)GetModuleHandleA("REXSHIM.DLL");
    const IMAGE_EXPORT_DIRECTORY *me = expdir(mb), *se = sb ? expdir(sb) : NULL;
    const DWORD *mn, *sn; DWORD i, j, cap, n = 0, total; BYTE *f; IMAGE_NT_HEADERS *nt;
    IMAGE_EXPORT_DIRECTORY *d; DWORD *fn, *nm; WORD *od;
    if (!me) return NULL;
    mn = (const DWORD *)(mb + me->AddressOfNames);
    sn = se ? (const DWORD *)(sb + se->AddressOfNames) : NULL;
    cap = me->NumberOfNames + (se ? se->NumberOfNames : 0);
    total = 0x200 + sizeof *d + cap * 10 + 16;
    f = (BYTE *)VirtualAlloc(NULL, total, MEM_COMMIT, PAGE_READWRITE);
    if (!f) return NULL;
    f[0] = 'M'; f[1] = 'Z'; *(LONG *)(f + 0x3C) = 0x40;
    nt = (IMAGE_NT_HEADERS *)(f + 0x40);
    nt->Signature = IMAGE_NT_SIGNATURE;
    nt->FileHeader.Machine = IMAGE_FILE_MACHINE_I386;
    nt->FileHeader.SizeOfOptionalHeader = sizeof nt->OptionalHeader;
    nt->FileHeader.Characteristics = IMAGE_FILE_DLL | IMAGE_FILE_EXECUTABLE_IMAGE;
    nt->OptionalHeader.Magic = IMAGE_NT_OPTIONAL_HDR_MAGIC;
    nt->OptionalHeader.ImageBase = (DWORD)(ULONG_PTR)f;
    nt->OptionalHeader.SizeOfImage = total;
    nt->OptionalHeader.SizeOfHeaders = 0x200;
    nt->OptionalHeader.NumberOfRvaAndSizes = IMAGE_NUMBEROF_DIRECTORY_ENTRIES;
    d = (IMAGE_EXPORT_DIRECTORY *)(f + 0x200);
    fn = (DWORD *)(d + 1); nm = fn + cap; od = (WORD *)(nm + cap);
    for (i = 0, j = 0; i < me->NumberOfNames || (sn && j < se->NumberOfNames); ) {
        const char *a = i < me->NumberOfNames ? (const char *)(mb + mn[i]) : NULL;
        const char *b = sn && j < se->NumberOfNames ? (const char *)(sb + sn[j]) : NULL;
        const char *name; FARPROC p; int c;
        if (b && b[0] == 'R' && b[1] == 'e' && b[2] == 'x') { j++; continue; }
        c = !a ? 1 : !b ? -1 : acmp(a, b);
        if (c <= 0) { name = a; i++; if (c == 0) j++; p = my_GetProcAddress0(m, name); }
        else {                                     /* REXSHIM's alone: straight from its table */
            const WORD *so = (const WORD *)(sb + se->AddressOfNameOrdinals);
            const DWORD *sf = (const DWORD *)(sb + se->AddressOfFunctions);
            name = b;
            p = override_of(name);
            if (!p) p = (FARPROC)(sb + sf[so[j]]);
            j++;
        }
        if (!p) continue;
        fn[n] = (DWORD)((ULONG_PTR)p - (ULONG_PTR)f);       /* modulo 2^32 */
        nm[n] = (DWORD)((ULONG_PTR)name - (ULONG_PTR)f);
        od[n] = (WORD)n;
        n++;
        if (n >= 0xFFFF) break;
    }
    d->Name = me->Name ? (DWORD)((ULONG_PTR)(mb + me->Name) - (ULONG_PTR)f) : 0;
    d->Base = 1;
    d->NumberOfFunctions = n; d->NumberOfNames = n;
    d->AddressOfFunctions = (DWORD)((BYTE *)fn - f);
    d->AddressOfNames = (DWORD)((BYTE *)nm - f);
    d->AddressOfNameOrdinals = (DWORD)((BYTE *)od - f);
    nt->OptionalHeader.DataDirectory[0].VirtualAddress = 0x200;
    nt->OptionalHeader.DataDirectory[0].Size = sizeof *d;
    {   DWORD old; VirtualProtect(f, total, PAGE_READONLY, &old); }
    rexc_trace("exports: shadow image", (const char *)(mb + me->Name), (DWORD)(ULONG_PTR)f, n);
    return (HMODULE)f;
}
/* the shadow a program with ExportTables=1 gets for a system DLL, or m */
static HMODULE shadow_of(HMODULE m)
{
    int i; HMODULE f = NULL;
    if (!g_exptab || !m || !g_shcs_ok) return m;
    for (i = 0; i < g_nsh; i++) if (g_sh[i].real == m) return g_sh[i].fake;
    if (!shadow_name(m)) return m;
    EnterCriticalSection(&g_shcs);
    for (i = 0; i < g_nsh; i++) if (g_sh[i].real == m) { f = g_sh[i].fake; break; }
    if (!f && g_nsh < SHADOWS && (f = shadow_build(m)) != NULL) { g_sh[g_nsh].real = m; g_sh[g_nsh].fake = f; g_nsh++; }
    LeaveCriticalSection(&g_shcs);
    return f ? f : m;
}
/* Is the program linked with the Microsoft Layer for Unicode?  Its loader finds
 * every function, GetProcAddress itself included, in the export tables, and it
 * leaves its DLL's name among the program's constants.  Plants vs. Zombies on
 * NT 3.1 got no SHGetFolderPath that way and jumped to address 0.  (Only
 * Visual C++ 6 to 2008 made such programs; the others are not searched.) */
static int is_mslu(void)
{
#ifdef _WIN64
    return 0;
#else
    static const char name[] = "unicows.dll"; const BYTE *b = (const BYTE *)GetModuleHandleA(NULL), *p, *e; const IMAGE_NT_HEADERS *n; const IMAGE_SECTION_HEADER *s; int i, k; DWORD v = GetVersion();
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) >= 5 || !b || *(const WORD *)b != IMAGE_DOS_SIGNATURE) return 0;
    n = (const IMAGE_NT_HEADERS *)(b + ((const IMAGE_DOS_HEADER *)b)->e_lfanew);
    if (n->OptionalHeader.MajorLinkerVersion < 6 || n->OptionalHeader.MajorLinkerVersion > 9) return 0;
    s = (const IMAGE_SECTION_HEADER *)((const BYTE *)&n->OptionalHeader + n->FileHeader.SizeOfOptionalHeader);
    for (i = 0; i < n->FileHeader.NumberOfSections; i++, s++) {
        DWORD c = s->Misc.VirtualSize && s->Misc.VirtualSize < s->SizeOfRawData ? s->Misc.VirtualSize : s->SizeOfRawData;
        if (!(s->Characteristics & IMAGE_SCN_MEM_READ) || c < sizeof name || c > 0x2000000UL || !memcmp(s->Name, ".rsrc", 6) ||
            s->VirtualAddress > n->OptionalHeader.SizeOfImage || c > n->OptionalHeader.SizeOfImage - s->VirtualAddress) continue;
        for (p = b + s->VirtualAddress, e = p + c - sizeof name; p <= e; p += 4) {      /* (the linker puts such constants on addresses that divide by 4) */
            if (*(const DWORD *)p != 0x63696E75UL) continue;                            /* "unic" */
            for (k = 4; k < (int)sizeof name && p[k] == (BYTE)name[k]; k++) ;
            if (k == (int)sizeof name) return 1;
        }
    }
    return 0;
#endif
}
static void augment_exports(void)
{
    if (!g_exptab && is_mslu()) { g_exptab = 1; rexc_trace("exports: a program with the Microsoft Layer for Unicode", NULL, 0, 0); }
    if (!g_exptab) return;
    InitializeCriticalSection(&g_shcs); g_shcs_ok = 1;
}

/* TLS index 0.  REXCORE starts before anything else in a prepared process,
 * so its C runtime's TlsAlloc gets index 0 - on Windows a system DLL's.
 * Programs write there by mistake: measured, Process Explorer 17 on NT 3.1
 * runs "idx = TlsAlloc(); TlsSetValue(0, idx)" in a worker thread, and the
 * runtime then took 0x0E for its thread data when the thread ended (access
 * violation in REXCORE, Dr. Watson).  The runtime moves to another index;
 * index 0 stays allocated and unused, as harmless to write as on Windows. */
#ifdef __WATCOMC__
extern unsigned long __TlsIndex;            /* the Open Watcom runtime's thread data slot */
static void tls_off_zero(void)
{
    DWORD n;
    if (__TlsIndex != 0) return;
    n = TlsAlloc();
    if (n == 0xFFFFFFFFUL) return;
    TlsSetValue(n, TlsGetValue(0));
    __TlsIndex = n;
    TlsSetValue(0, NULL);
}
#else
static void tls_off_zero(void) { }
#endif

/* A console program REXCORE started with a hidden console (no_window): the
 * system hides the first window such a program shows as well, which is not
 * meant - a Java program run by NetBeans had no window at all on NT 3.1.  A
 * window of ours is the first one. */
#define NOWIN_MARK 0x52584E57UL
static void shown_first(HINSTANCE inst)
{
    STARTUPINFOA si; HWND w; DWORD e = GetLastError();
    memset(&si, 0, sizeof si); si.cb = sizeof si; GetStartupInfoA(&si);
    if ((si.dwFlags & (STARTF_USESHOWWINDOW | STARTF_USEFILLATTRIBUTE)) == STARTF_USESHOWWINDOW && si.wShowWindow == SW_HIDE && si.dwFillAttribute == NOWIN_MARK) {
        w = CreateWindowExA(0, "STATIC", "", WS_OVERLAPPEDWINDOW, -300, -300, 20, 20, NULL, NULL, inst, NULL);
        if (w) { ShowWindow(w, SW_SHOW); DestroyWindow(w); }
        rexc_trace("started with a hidden console: its windows are shown", "", (DWORD)(ULONG_PTR)w, 0);
    }
    SetLastError(e);
}

#include "rexstart.h"
/* A prepared DLL in a program that is not RetroExtender's (a shell extension in Explorer, an add-on of Internet Explorer, a part of
 * a common dialog in any program): on this Windows the DLL would often not load at all, and the program would go on without it.  It
 * must not be worse off with RetroExtender.  Whatever goes wrong in such a DLL ends that program, Explorer starts again and ends
 * again, and there is no desktop to remove anything from.  So a mark is left while it is loaded and taken away when the program has
 * lived for half a minute or lets go of the DLL in good order.  If two starts one after the other ended without that, the third
 * does without the DLL: REXCORE refuses to start, and with it the DLL that needs it.  It is tried again after a day, and at once
 * with another REXCORE.
 * HKEY_CURRENT_USER\Software\RetroExtender\Hosts, "<program>|<folder of the DLL>" = starts, time of the last, date of REXCORE */
#define HOSTKEY "Software\\RetroExtender\\Hosts"
#define HOSTLIFE 30000UL
typedef struct { DWORD n; FILETIME at, core; } HOSTMARK;
static char g_hostval[2 * MAX_PATH]; static DWORD g_hostat; static int volatile g_hostmark;
static void host_done(void)
{
    HKEY k; if (!g_hostmark) return;
    g_hostmark = 0;
    if (!RegOpenKeyExA(HKEY_CURRENT_USER, HOSTKEY, 0, KEY_SET_VALUE, &k)) { RegDeleteValueA(k, g_hostval); RegCloseKey(k); }
}
static int host_guard(HINSTANCE inst)                /* 0: not again */
{
    char exe[MAX_PATH], f[MAX_PATH]; HOSTMARK m; HKEY k; DWORD cb = sizeof m, ty = 0; FILETIME now, core; SYSTEMTIME st; WIN32_FIND_DATAA d; HANDLE h; int n;
    if (!GetModuleFileNameA(NULL, exe, MAX_PATH) || !GetModuleFileNameA(inst, f, MAX_PATH) || in_rexldr() || has_rex_sec(exe) != 0) return 1;
    h = FindFirstFileA(f, &d); if (h == INVALID_HANDLE_VALUE) return 1;
    FindClose(h); core = d.ftLastWriteTime; GetSystemTime(&st); SystemTimeToFileTime(&st, &now);
    for (n = lstrlenA(f); n > 0 && f[n - 1] != '\\'; n--) ;
    f[n] = 0; lstrcpyA(g_hostval, rex_basename(exe)); lstrcatA(g_hostval, "|"); lstrcatA(g_hostval, f);
    if (RegCreateKeyA(HKEY_CURRENT_USER, HOSTKEY, &k)) return 1;
    if (RegQueryValueExA(k, g_hostval, NULL, &ty, (BYTE *)&m, &cb) || ty != REG_BINARY || cb != sizeof m || CompareFileTime(&m.core, &core)) memset(&m, 0, sizeof m);
    if (m.n >= 2) {
        /* a day is C9h in units of 2^32 * 100 ns */
        if (now.dwHighDateTime >= m.at.dwHighDateTime && now.dwHighDateTime - m.at.dwHighDateTime < 0xC9) {
            RegCloseKey(k); rexc_trace("this program ended twice with a prepared DLL in it: it does without", g_hostval, m.n, 0);
            return 0;
        }
        m.n = 0;
    }
    m.n++; m.at = now; m.core = core; RegSetValueExA(k, g_hostval, 0, REG_BINARY, (const BYTE *)&m, sizeof m); RegFlushKey(k); RegCloseKey(k);
    g_hostat = GetTickCount(); g_hostmark = 1;
    return 1;
}
/* Did this program write entries for Add/Remove Programs?  (0: at its start, 1: at its end)  Windows NT notes when a key was
 * written; Windows 95 to Me do not, there it is their number.  Only in programs of RetroExtender's. */
static FILETIME g_born;
static int uninst_new(int end)
{
    static DWORD had[2]; static int mine; HKEY k; DWORD i, n, cb; FILETIME t; char a[260]; int h, r = 0, nt = !(GetVersion() & 0x80000000UL);
    if (!end) {
        FILETIME x, y, z; mine = GetEnvironmentVariableA("REX_LDR", a, sizeof a) > 0 && !GetEnvironmentVariableA("REX_HOST", a, sizeof a) && !in_rexldr();
        if (nt && !GetProcessTimes(GetCurrentProcess(), &g_born, &x, &y, &z)) mine = 0;
    }
    if (!mine || (nt && !end)) return 0;
    for (h = 0; h < 2 && !r; h++) {
        if (RegOpenKeyExA(h ? HKEY_CURRENT_USER : HKEY_LOCAL_MACHINE, "Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall", 0, KEY_READ, &k)) continue;
        if (!nt) { n = 0; RegQueryInfoKeyA(k, NULL, NULL, NULL, &n, NULL, NULL, NULL, NULL, NULL, NULL, NULL); if (end) r = n > had[h]; else had[h] = n; }
        else for (i = 0; !r && (cb = sizeof a, !RegEnumKeyExA(k, i, a, &cb, NULL, NULL, NULL, &t)); i++) r = CompareFileTime(&t, &g_born) >= 0;
        RegCloseKey(k);
    }
    return r;
}
BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID reserved)
{
    (void)reserved;
    if (g_hostmark && reason != DLL_PROCESS_ATTACH && (reason == DLL_PROCESS_DETACH || GetTickCount() - g_hostat > HOSTLIFE)) host_done();
    if (reason == DLL_PROCESS_ATTACH) {
        if (!reserved && !host_guard(inst)) return FALSE;
        tls_off_zero();
#ifndef _WIN64
        rexw9_bind(inst);       /* Windows 9x: working *W functions for REXCORE's own calls */
#endif
        load_profile(inst);
        perm_modules();
#ifndef _WIN64
        early_imports();
#endif
        later_env();
        ldr_from_registry();
        fill_peb();
#ifndef _WIN64
        nt31_peb();
        peb_told();
        nt31_pin(reserved != NULL);
#endif
        install_hooks();
        augment_exports();
        crash_init();
        hang_init();
        first_init();
        home_init();
#ifndef _WIN64
        crt31_files();
#endif
        front_self();
        shown_first(inst);
        uninst_new(0);
        { char f[MAX_PATH]; if (GetModuleFileNameA(NULL, f, MAX_PATH)) rexc_trace("process start", f, g_spoof_on ? (DWORD)((g_os.major << 8) | g_os.minor) : 0, GetCurrentProcessId()); dlst_go(); calls_go(); }
#ifndef _WIN64
        tls_startup();          /* thread notifications stay on: TLS of DLLs loaded at run time */
        first_thread(reserved);
#else
        if (!g_hangsec || !(GetVersion() & 0x80000000UL)) rexl_disable_thread_calls(inst);
#endif
    } else if (reason == DLL_THREAD_ATTACH) {
#ifndef _WIN64
        tls_thread_attach();
#endif
        if (g_hangsec && (GetVersion() & 0x80000000UL)) hang_note_thread();     /* Windows 9x, REX_HANGDUMP */
    } else if (reason == DLL_THREAD_DETACH) {
#ifndef _WIN64
        tls_thread_detach();
#endif
    } else if (reason == DLL_PROCESS_DETACH) {
        rexc_trace("process end", reserved ? "ExitProcess" : "FreeLibrary", GetCurrentProcessId(), 0);
        if (own_msi() || uninst_new(1)) {             /* what it installed is removed by RetroExtender's MSIEXEC, and by programs that are prepared (REXLDR msi_uninst_fix, uninst_prep) */
            char c[MAX_PATH + 40]; STARTUPINFOA si; PROCESS_INFORMATION pi; int n = (int)GetEnvironmentVariableA("REX_LDR", c + 1, MAX_PATH);
            if (n > 0 && n < MAX_PATH) {
                c[0] = '"'; wsprintfA(c + n + 1, "\" /MSIFIX %08lX%08lX", g_born.dwHighDateTime, g_born.dwLowDateTime); rexc_trace("removal entries were written: REXLDR looks at them", c, 0, 0); memset(&si, 0, sizeof si); si.cb = sizeof si;
                if ((CreateProcessA)(NULL, c, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) { CloseHandle(pi.hThread); CloseHandle(pi.hProcess); }
            }
        }
        if (reserved && !(GetVersion() & 0x80000000UL) && LOBYTE(LOWORD(GetVersion())) < 4) {
            /* NT 3.x: REXK tells drivers' process-notify routines, here, in this
             * process (PsSetCreateProcessNotifyRoutine, rexkx.c) */
            HANDLE k = CreateFileA("\\\\.\\RexK", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
            if (k != INVALID_HANDLE_VALUE) {
                DWORD got;
                DeviceIoControl(k, 0x0022240CUL /* IOCTL_REXK_PROCEXIT */, NULL, 0, NULL, 0, &got, NULL);
                CloseHandle(k);
            }
        }
    }
    return TRUE;
}

/* Exported so REXPATCH can force-load this DLL as an import dependency.
 * Stdcall + dllexport so --kill-at (mingw) and the wdis EXPORT list (Watcom)
 * both yield the exact names. */
__declspec(dllexport) int  WINAPI RexCoreInit(void)    { return 1; }

/* Import targets: with ForceCore=1, REXSETUP / REXLDR redirect a program's
 * (and with PatchAll every module's) GetVersion, GetVersionExA/W and
 * GetProcAddress imports here, so the profile's version and the dynamic
 * REXSHIM/REXUNI fallback apply wherever they are called from. */
DWORD   WINAPI rexc_GetVersion(void) { return my_GetVersion(); }
BOOL    WINAPI rexc_GetVersionExA(LPOSVERSIONINFOA v) { return my_GetVersionExA(v); }
BOOL    WINAPI rexc_GetVersionExW(LPOSVERSIONINFOW v) { return my_GetVersionExW(v); }

/* The compatibility mode for the other parts of RetroExtender (REXSHIM's
 * RtlGetVersion / VerifyVersionInfo / GetProductInfo ask here): 1 and *out
 * filled while a mode is active, 0 while the real version is reported. */
__declspec(dllexport) int WINAPI RexCompatInfo(REX_OSVER *out)
{
    if (!g_spoof_on) return 0;
    if (out) *out = g_os;
    return 1;
}
/* The real Windows version (GetVersion's value), whatever mode is active -
 * for RetroExtender's own parts that are bound like a program's files and
 * therefore see the mode's version through GetVersion (REXDW.DLL: which
 * fonts exist depends on the host, not on what the program is told). */
__declspec(dllexport) DWORD WINAPI RexHostVersion(void) { return GetVersion(); }
/* VerifyVersionInfo, RtlGetVersion and GetProductInfo: the system's own
 * function while no mode is active and the system has a working one,
 * REXSHIM's (which answers from the mode) otherwise. */
static FARPROC ver_fn(const char *dll, const char *name, FARPROC *sys, FARPROC *shim)
{
    if (!g_spoof_on) {
        if (!*sys) {
            HMODULE m = GetModuleHandleA(dll);
            FARPROC f = (m && p_GetProcAddress) ? p_GetProcAddress(m, name) : NULL;
            if (f && (GetVersion() & 0x80000000UL)) {       /* a "not implemented" stub of the 9x kernel */
                const BYTE *c = (const BYTE *)f;
                if (c[0] == 0x33 && c[1] == 0xC0 && c[2] == 0xB1 && c[4] == 0xE9) f = NULL;
            }
            *sys = f;
        }
        if (*sys) return *sys;
    }
    if (!*shim) {
        if (g_shim == NULL) g_shim = LoadLibraryA("REXSHIM.DLL");
        if (g_shim && p_GetProcAddress) *shim = p_GetProcAddress(g_shim, name);
    }
    return *shim;
}
BOOL WINAPI rexc_VerifyVersionInfoW(void *vi, DWORD type, ULONGLONG mask)
{
    static FARPROC sys, shim;
    typedef BOOL (WINAPI *P)(void *, DWORD, ULONGLONG);
    P f = (P)ver_fn("KERNEL32.DLL", "VerifyVersionInfoW", &sys, &shim);
    if (!f) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
    return f(vi, type, mask);
}
BOOL WINAPI rexc_VerifyVersionInfoA(void *vi, DWORD type, ULONGLONG mask)
{
    static FARPROC sys, shim;
    typedef BOOL (WINAPI *P)(void *, DWORD, ULONGLONG);
    P f = (P)ver_fn("KERNEL32.DLL", "VerifyVersionInfoA", &sys, &shim);
    if (!f) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
    return f(vi, type, mask);
}
LONG WINAPI rexc_RtlGetVersion(void *vi)
{
    static FARPROC sys, shim;
    typedef LONG (WINAPI *P)(void *);
    P f = (P)ver_fn("NTDLL.DLL", "RtlGetVersion", &sys, &shim);
    return f ? f(vi) : (LONG)0xC0000002L;
}
BOOL WINAPI rexc_GetProductInfo(DWORD a, DWORD b, DWORD c, DWORD d, PDWORD type)
{
    static FARPROC sys, shim;
    typedef BOOL (WINAPI *P)(DWORD, DWORD, DWORD, DWORD, PDWORD);
    P f = (P)ver_fn("KERNEL32.DLL", "GetProductInfo", &sys, &shim);
    if (!f) { if (type) *type = 0; return FALSE; }
    return f(a, b, c, d, type);
}
FARPROC WINAPI rexc_GetProcAddress(HMODULE m, LPCSTR n) { DWORD e = GetLastError(); FARPROC p = my_GetProcAddress(m, n); if (p) SetLastError(e); return p; }
/* CreateProcess with a STARTUPINFOEX (EXTENDED_STARTUPINFO_PRESENT, Vista+):
 * older kernels get a plain STARTUPINFO, and REXSHIM does what the attribute
 * list asks for - which handles the child may have, its parent, its jobs -
 * while the child is still suspended (shimapi62.c).  On 9x the call goes to
 * REXUNI's working CreateProcessW. */
typedef BOOL (WINAPI *REX_CPW)(LPCWSTR, LPWSTR, LPSECURITY_ATTRIBUTES, LPSECURITY_ATTRIBUTES,
                               BOOL, DWORD, LPVOID, LPCWSTR, LPSTARTUPINFOW, LPPROCESS_INFORMATION);
typedef BOOL (WINAPI *REX_CPA)(LPCSTR, LPSTR, LPSECURITY_ATTRIBUTES, LPSECURITY_ATTRIBUTES,
                               BOOL, DWORD, LPVOID, LPCSTR, LPSTARTUPINFOA, LPPROCESS_INFORMATION);
/* Windows NT 3.x: with no application name, CreateProcess does not take a
 * quoted program path from the command line - "error 2" (measured on NT 3.1
 * with src/test/cptest.c; the same path unquoted, or given as the
 * application name, starts).  Programs quote the path as a matter of course
 * (Firefox starts its helper processes that way).  There the quoted program
 * is located the way CreateProcess would (SearchPath, ".exe" by default)
 * and passed as the application name; the command line stays as it is.
 * The creation and STARTUPINFO flags of later versions need nothing: NT 3.1
 * ignores the ones it does not know (same probe). */
static int nt3x(void) { DWORD v = GetVersion(); return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3; }
static int quoted_app_w(LPCWSTR cmd, WCHAR *app, int cap)
{
    WCHAR name[MAX_PATH]; int i; LPWSTR part;
    if (!cmd || cmd[0] != '"') return 0;
    for (i = 0; cmd[1 + i] && cmd[1 + i] != '"' && i < MAX_PATH - 1; i++) name[i] = cmd[1 + i];
    if (cmd[1 + i] != '"' || !i) return 0;
    name[i] = 0;
    i = (int)SearchPathW(NULL, name, L".exe", (DWORD)cap, app, &part);
    return i > 0 && i < cap;
}
static int quoted_app_a(LPCSTR cmd, char *app, int cap)
{
    char name[MAX_PATH]; int i; LPSTR part;
    if (!cmd || cmd[0] != '"') return 0;
    for (i = 0; cmd[1 + i] && cmd[1 + i] != '"' && i < MAX_PATH - 1; i++) name[i] = cmd[1 + i];
    if (cmd[1 + i] != '"' || !i) return 0;
    name[i] = 0;
    i = (int)SearchPathA(NULL, name, ".exe", (DWORD)cap, app, &part);
    return i > 0 && i < cap;
}
/* A quoted 16-bit program on Windows NT 3.1: its WOW looks for a file whose name has the quotation marks and all that follows
 * ("Cannot find file "C:\\TEMP\\...\\SETUP.EXE" /SMS /s" - an InstallShield 3 set-up started by the one of Inside Out Networks' drivers;
 * NT 3.51 takes them).  out: the line without them.  1: there is one. */
static int cmd16(LPCSTR app, LPCSTR cmd, char *out, int cap)
{
    DWORD v = GetVersion(), got = 0, pe; BYTE h[64], s2[2]; HANDLE f; int n, r = 0, q; char one[MAX_PATH];
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3 || HIBYTE(LOWORD(v)) >= 51 || !cmd || !cmd[0]) return 0;
    q = cmd[0] == '"';
    if (q) { for (n = 1; cmd[n] && cmd[n] != '"'; n++) ; if (!cmd[n]) return 0; }
    else {
        for (n = 0; cmd[n] && cmd[n] != ' '; n++) ;
        if (n < 5 || n >= MAX_PATH || cmd[1] != ':') return 0;
        if (!app) { memcpy(one, cmd, (size_t)n); one[n] = 0; app = one; }
        n--;
    }
    if (!app || strchr(app, ' ') || lstrlenA(app) + lstrlenA(cmd + n) >= cap) return 0;
    f = CreateFileA(app, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); if (f == INVALID_HANDLE_VALUE) return 0;
    if (ReadFile(f, h, 64, &got, NULL) && got == 64 && h[0] == 'M' && h[1] == 'Z') {
        pe = *(DWORD *)(h + 60);
        r = SetFilePointer(f, (LONG)pe, NULL, FILE_BEGIN) != pe || !ReadFile(f, s2, 2, &got, NULL) || got != 2 || s2[0] != 'P' || s2[1] != 'E';
    }
    CloseHandle(f);
    if (r) {                                                   /* one of InstallShield 5 beside its packed 32-bit engine: by REXLDR (rexis5.c) */
        char e[MAX_PATH], ldr[MAX_PATH]; int k = lstrlenA(app);
        while (k && app[k - 1] != '\\') k--;
        memcpy(e, app, (size_t)k); lstrcpyA(e + k, "_INST32I.EX_");
        if (k < MAX_PATH - 14 && GetFileAttributesA(e) != 0xFFFFFFFFUL && GetEnvironmentVariableA("REX_LDR", ldr, MAX_PATH) && lstrlenA(ldr) + lstrlenA(cmd) + 4 < cap) {
            wsprintfA(out, "%s %s", ldr, cmd); rexc_trace("16-bit InstallShield 5 set-up: by REXLDR", out, 0, 0);
            return 2;
        }
    }
    if (!q || HIBYTE(LOWORD(v)) >= 50) return 0;
    if (r) { lstrcpyA(out, app); lstrcatA(out, cmd + n + 1); rexc_trace("16-bit program: command line without quotation marks", out, 0, 0); }
    return r;
}
/* CREATE_UNICODE_ENVIRONMENT on Windows NT 3.1: the flag is not known
 * there.  CreateProcess starts the child and reads the UTF-16 block as ANSI,
 * so the child has none of the variables (measured with ENVTEST,
 * docs/img/envtest-nt31.txt).  A browser that builds its helper processes'
 * environment that way (Firefox) started them without TEMP, without the
 * parent's settings - and without REX_LDR and REX_TRACE.  The block is
 * converted and the flag taken away.  NULL: nothing to do. */
static char *env_nt31(LPVOID env, DWORD *flags)
{
    DWORD v = GetVersion(); const WCHAR *w = (const WCHAR *)env; char *a; int n = 0, k;
    if (!env || !(*flags & 0x400) || (v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3 || HIBYTE(LOWORD(v)) >= 50) return NULL;
    while (w[n] || w[n + 1]) n++;
    n += 2;
    k = WideCharToMultiByte(CP_ACP, 0, w, n, NULL, 0, NULL, NULL);
    a = k > 0 ? (char *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)k + 2) : NULL;
    if (!a) return NULL;
    WideCharToMultiByte(CP_ACP, 0, w, n, a, k, NULL, NULL);
    a[k] = a[k + 1] = 0;
    *flags &= ~0x400UL;
    return a;
}

/* "explorer.exe <file>" where the system has no Explorer (Windows NT 3.x) or
 * one that opens folders only (NT 4.0, Windows 95: "The path ... does not
 * exist or is not a directory"; Internet Explorer 4's opens files):
 * installers start the program they installed that way, to run it without
 * their own rights (Notepad++'s "Run Notepad++" on the last page did
 * nothing on NT 3.51).  The file is started as Explorer would: a program
 * directly (the new command line in out, 1), anything else through
 * ShellExecute (2).  0: not such a call. */
static FARPROC shell_real(const char *name);
static int lfn_a(const char *in, char *out);
static void lfn_w(WCHAR *f, int cap)            /* a long name of NT 3.1's FAT in its short form, in place */
{
    char a[MAX_PATH * 2], o[2048];
    if (WideCharToMultiByte(CP_ACP, 0, f, -1, a, sizeof a, NULL, NULL) && lfn_a(a, o)) MultiByteToWideChar(CP_ACP, 0, o, -1, f, cap);
}
static int explorer_w(LPCWSTR app, LPCWSTR cmd, WCHAR *out, int cap)
{
    const WCHAR *p, *t; int n = 0, q, folders = 0; WCHAR name[MAX_PATH]; WCHAR *fp; char probe[MAX_PATH], *fpa; DWORD v = GetVersion();
    if (!cmd || (!nt3x() && LOBYTE(LOWORD(v)) != 4)) return 0;
    p = cmd;
    while (*p == ' ' || *p == '\t') p++;
    if (*p == '"') { p++; while (*p && *p != '"' && n < MAX_PATH - 1) name[n++] = *p++; if (*p == '"') p++; }
    else while (*p && *p != ' ' && *p != '\t' && n < MAX_PATH - 1) name[n++] = *p++;
    name[n] = 0;
    if (app && app[0]) { for (n = 0; app[n] && n < MAX_PATH - 1; n++) name[n] = app[n]; name[n] = 0; }
    for (t = name + n; t > name && t[-1] != '\\' && t[-1] != '/'; t--) ;
    if (lstrcmpiW(t, L"explorer.exe") && lstrcmpiW(t, L"explorer")) return 0;
    if (SearchPathA(NULL, "explorer.exe", NULL, MAX_PATH, probe, &fpa)) { if (nt3x()) return 0; folders = 1; }    /* the system has one */
    while (*p == ' ' || *p == '\t') p++;
    if (!*p) return 0;
    q = (*p == '"');
    n = 0;
    if (q) { p++; while (*p && *p != '"' && n < MAX_PATH - 1) name[n++] = *p++; }
    else while (*p && n < MAX_PATH - 1) name[n++] = *p++;
    name[n] = 0;
    while (n > 0 && name[n - 1] == ' ') name[--n] = 0;
    if (!n) return 0;
    if (folders) {                                                          /* an existing file goes past it; folders and /switches are its own */
        char a[MAX_PATH * 2]; DWORD at;
        if (name[0] == '/' || !WideCharToMultiByte(CP_ACP, 0, name, -1, a, sizeof a, NULL, NULL)) return 0;
        at = GetFileAttributesA(a);
        if (at == 0xFFFFFFFFUL || (at & FILE_ATTRIBUTE_DIRECTORY)) return 0;
    }
    if (n > 4 && (!lstrcmpiW(name + n - 4, L".exe") || !lstrcmpiW(name + n - 4, L".com"))) {
        WCHAR full[MAX_PATH];
        if (!GetFullPathNameW(name, MAX_PATH, full, &fp)) return 0;
        lfn_w(full, MAX_PATH);
        if (lstrlenW(full) + 3 > cap) return 0;
        out[0] = '"'; lstrcpyW(out + 1, full); lstrcatW(out, L"\"");
        return 1;
    }
    {
        typedef HINSTANCE (WINAPI *P)(HWND, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR, INT);
        P f = (P)shell_real("ShellExecuteW");
        if (!f) return 0;
        lfn_w(name, MAX_PATH);
        f(NULL, L"open", name, NULL, NULL, SW_SHOWNORMAL);
        return 2;
    }
}

/* System tools a Windows before 2000 does not have, run as RetroExtender's
 * own through REXLDR, with the same arguments:
 *  - "rundll32[.exe] dll,entry args" -> REXRUND.EXE (measured: ImDisk
 *    Toolkit's installer runs "rundll32 setupapi.dll,InstallHinfSection
 *    ..."; NT 3.1 has neither);
 *  - "msiexec[.exe] /i package.msi ..." -> MSI\MSIEXEC.EXE, ReactOS's
 *    Windows Installer (measured on NT 3.1: a Visual C++ runtime package
 *    installed with it; setup programs start msiexec to install theirs).
 * Only where the system has no such tool on its path, or the DLL is a
 * program's own.  REXLDR is found as
 * REX_LDR names it, else beside REXCORE, and the tool beside REXLDR.
 * 1: OUT has the new command line. */
static const struct { const WCHAR *name; const char *tool; int none; } g_tools[] = {
    { L"rundll32", "REXRUND.EXE", 0 }, { L"msiexec", "MSI\\MSIEXEC.EXE", 0 },
    /* a tool of Windows 7 that programs take for granted: not here, and
     * whoever starts it is told so (src/shim/shimapi140.c, rexnone.c) */
    { L"bcdboot", "REXNONE.EXE", 1 },
    { L"regsvr32", "REXRUND.EXE", 2 },               /* its /REGSVR32 mode */
    /* what scripts call (runtime/cmd: Wine's); CMD itself: shell_line */
    { L"findstr", "CMD\\FINDSTR.EXE", 0 }, { L"taskkill", "CMD\\TASKKILL.EXE", 0 }, { L"tasklist", "CMD\\TASKLIST.EXE", 0 },
    { L"timeout", "CMD\\TIMEOUT.EXE", 0 }, { L"where", "CMD\\WHERE.EXE", 0 }, { L"reg", "CMD\\REG.EXE", 0 },
    { L"hh", "HH\\HH.EXE", 0 },                                      /* compiled HTML help files (7-Zip's F1) */
    { L"lodctr", "REXRUND.EXE", 3 }, { L"unlodctr", "REXRUND.EXE", 4 }       /* counter names (shimapi115.c): .NET's installer runs it */
};
/* do the arguments of RUNDLL32 / REGSVR32 name a DLL of a program, not of Windows? */
static int program_dll(const WCHAR *p)
{
    WCHAR n[MAX_PATH]; char a[MAX_PATH], full[MAX_PATH], *fp; int i;
    for (;;) {
        while (*p == ' ' || *p == '\t') p++;
        if (*p != '/' && *p != '-') break;                                  /* REGSVR32 /s ... */
        while (*p && *p != ' ' && *p != '\t') p++;
    }
    i = 0;
    if (*p == '"') { p++; while (*p && *p != '"' && i < MAX_PATH - 1) n[i++] = *p++; }
    else while (*p && *p != ',' && *p != ' ' && *p != '\t' && i < MAX_PATH - 1) n[i++] = *p++;
    n[i] = 0;
    if (!i || !WideCharToMultiByte(CP_ACP, 0, n, -1, a, MAX_PATH, NULL, NULL)) return 0;
    if (!SearchPathA(NULL, a, ".dll", MAX_PATH, full, &fp)) return 0;
    return !rexl_windows_file(full);
}
/* RUNDLL32 is to install a driver package (setupapi.dll,InstallHinfSection): the system does it, and REXRUND makes the drivers
 * ready after it (shimapi98.c RexInfReady) */
static int inf_args(const WCHAR *p)
{
    static const char w[] = "InstallHinfSection"; int i;
    for (; *p; p++) {
        if (*p != ',') continue;
        for (p++; *p == ' '; p++) ;
        for (i = 0; w[i] && p[i] == (WCHAR)w[i]; i++) ;
        return !w[i];
    }
    return 0;
}
/* is RetroExtender's Windows Installer in this process - beside the program, not the system's MSI.DLL? */
static int own_msi(void)
{
    char f[MAX_PATH]; HMODULE m = GetModuleHandleA("RXMSI.DLL");       /* (its name where the system has an older one) */
    if (!m) m = GetModuleHandleA("MSI.DLL");
    return m && GetModuleFileNameA(m, f, MAX_PATH) && !rexl_windows_file(f);
}
/* MSIEXEC on Windows 9x.  Neither 95 nor 98 has one, and where a set-up brought it, it goes with the system's MSI.DLL: a program
 * with RetroExtender's Windows Installer gets RetroExtender's, for custom actions ("-Embedding <pid>": started directly, whoever
 * starts it works with its process) and for packages.  (Measured on 98: Java 8's set-up, "failed to start the custom action
 * server: 2".)  1: out has the command line.  The Unicode functions of KERNEL32 do nothing here: none is used. */
static int msi9(const char *app, const char *cmd, char *out, int cap)
{
    char ldr[MAX_PATH], dir[MAX_PATH], *f; const char *p = cmd, *b, *e, *q; int n, k;
    if (!(GetVersion() & 0x80000000UL) || !cmd) return 0;
    while (*p == ' ' || *p == '\t') p++;
    b = p;
    if (*p == '"') { b = ++p; while (*p && *p != '"') p++; e = p; if (*p) p++; }
    else { while (*p && *p != ' ' && *p != '\t') p++; e = p; }
    if (app && app[0]) { b = app; e = app + lstrlenA(app); }
    for (q = b; q < e; q++) if (*q == '\\' || *q == '/') b = q + 1;
    n = (int)(e - b);
    if ((n != 7 && n != 11) || rexl_strnicmp(b, "msiexec.exe", n)) return 0;
    if (!own_msi() && SearchPathA(NULL, "msiexec.exe", NULL, MAX_PATH, dir, &f)) return 0;
    k = (int)GetEnvironmentVariableA("REX_LDR", ldr, MAX_PATH); if (k <= 0 || k >= MAX_PATH - 20) return 0;
    lstrcpyA(dir, ldr); while (k > 0 && dir[k - 1] != '\\') k--;
    lstrcpyA(dir + k, "MSI\\MSIEXEC.EXE"); if (GetFileAttributesA(dir) == 0xFFFFFFFFUL) return 0;
    while (*p == ' ' || *p == '\t') p++;
    if (lstrlenA(ldr) + lstrlenA(dir) + lstrlenA(p) + 12 > cap) return 0;
    if ((*p == '-' || *p == '/') && !rexl_strnicmp(p + 1, "embedding", 9)) wsprintfA(out, "\"%s\" ", dir); else wsprintfA(out, "\"%s\" \"%s\" ", ldr, dir);
    lstrcatA(out, p);
    rexc_trace("CreateProcess: Windows Installer -> RetroExtender's", dir, 0, 0);
    return 1;
}
static int msi9_w(LPCWSTR app, LPCWSTR cmd, WCHAR *out, int cap)
{
    char a[MAX_PATH], *c; int n, r = 0;
    if (!(GetVersion() & 0x80000000UL) || !cmd) return 0;
    a[0] = 0; if (app && !WideCharToMultiByte(CP_ACP, 0, app, -1, a, MAX_PATH, NULL, NULL)) return 0;
    n = WideCharToMultiByte(CP_ACP, 0, cmd, -1, NULL, 0, NULL, NULL); if (n <= 0 || (c = (char *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)n + 2048)) == NULL) return 0;
    if (WideCharToMultiByte(CP_ACP, 0, cmd, -1, c, n, NULL, NULL) && msi9(app ? a : NULL, c, c + n, 2048)) r = MultiByteToWideChar(CP_ACP, 0, c + n, -1, out, cap) > 0;
    HeapFree(GetProcessHeap(), 0, c);
    return r;
}
static int rundll_w(LPCWSTR app, LPCWSTR cmd, WCHAR *out, int cap)
{
    const WCHAR *p, *t; WCHAR name[MAX_PATH], base[MAX_PATH]; int n = 0, k; char probe[MAX_PATH], *fpa, ldr[MAX_PATH], rund[MAX_PATH];
    DWORD v = GetVersion();
    if ((v & 0x80000000UL) || !cmd) return 0;
    p = cmd;
    while (*p == ' ' || *p == '\t') p++;
    if (*p == '"') { p++; while (*p && *p != '"' && n < MAX_PATH - 1) name[n++] = *p++; if (*p == '"') p++; }
    else while (*p && *p != ' ' && *p != '\t' && n < MAX_PATH - 1) name[n++] = *p++;
    name[n] = 0;
    if (app && app[0]) { for (n = 0; app[n] && n < MAX_PATH - 1; n++) name[n] = app[n]; name[n] = 0; }
    for (t = name + lstrlenW(name); t > name && t[-1] != '\\' && t[-1] != '/'; t--) ;
    for (n = 0; t[n] && n < MAX_PATH - 1; n++) base[n] = t[n];
    base[n] = 0;
    if (n > 4 && !lstrcmpiW(base + n - 4, L".exe")) base[n - 4] = 0;
    for (k = 0; k < (int)(sizeof g_tools / sizeof g_tools[0]) && lstrcmpiW(base, g_tools[k].name); k++) ;
    if (k == (int)(sizeof g_tools / sizeof g_tools[0])) return 0;
    if (!GetEnvironmentVariableA("REX_LDR", ldr, MAX_PATH)) {
        MEMORY_BASIC_INFORMATION mbi; char *q;
        if (!VirtualQuery((LPCVOID)rundll_w, &mbi, sizeof mbi) || !GetModuleFileNameA((HMODULE)mbi.AllocationBase, ldr, MAX_PATH - 12)) return 0;
        for (q = ldr + lstrlenA(ldr); q > ldr && q[-1] != '\\'; q--) ;
        lstrcpyA(q, "REXLDR.EXE");
    }
    lstrcpyA(rund, ldr);
    { char *q; for (q = rund + lstrlenA(rund); q > rund && q[-1] != '\\'; q--) ; n = (int)(q - rund); lstrcpyA(q, g_tools[k].tool); }
    {
        char a[MAX_PATH + 4];
        WideCharToMultiByte(CP_ACP, 0, g_tools[k].name, -1, a, MAX_PATH, NULL, NULL);
        lstrcatA(a, ".exe");
        /* the system has one.  (Not RetroExtender's own: the search begins in the
         * program's folder, and MSIEXEC.EXE found itself - a package started with
         * it had no server for its custom actions and waited for ever, measured
         * on NT 3.1).  It serves the system's DLLs: one that a program brings
         * runs with RetroExtender (measured on NT 4.0 SP1: Winamp's setup,
         * "RUNDLL: Error loading ...\\ShellDispatch.dll") */
        if (SearchPathA(NULL, a, NULL, MAX_PATH, probe, &fpa) && rexl_strnicmp(probe, rund, n) &&
            !((k == 0 || g_tools[k].none == 2) && program_dll(p)) && !(k == 0 && inf_args(p)) && !(k == 1 && own_msi())) return 0;      /* (MSIEXEC goes with the MSI.DLL that asks for it) */
    }
    if (GetFileAttributesA(ldr) == 0xFFFFFFFFUL || GetFileAttributesA(rund) == 0xFFFFFFFFUL) {
        rexc_trace("CreateProcess: system tool asked for, RetroExtender's not found", rund, 0, 0);
        return 0;
    }
    while (*p == ' ' || *p == '\t') p++;
    if (lstrlenA(ldr) + lstrlenA(rund) + lstrlenW(p) + 24 > cap) return 0;
    if (k == 1 && (*p == '-' || *p == '/') && (p[1] == 'E' || p[1] == 'e') && (p[2] == 'm' || p[2] == 'M')) {
        /* "msiexec -Embedding <pid>": the server msi.dll runs its custom
         * actions in.  Whoever starts it takes thread handles out of the
         * process it gets back, so that must be the server itself, not
         * REXLDR waiting for it (measured on NT 3.1: DuplicateHandle, error
         * 6, the first custom action of Office 2007 failed).  Prepared like
         * any child program (follow_child_w) and started directly. */
        WCHAR wr[MAX_PATH];
        MultiByteToWideChar(CP_ACP, 0, rund, -1, wr, MAX_PATH);
        out[0] = '"'; lstrcpyW(out + 1, wr); lstrcatW(out, L"\" "); lstrcatW(out, p);
        rexc_trace("CreateProcess: Windows Installer server -> RetroExtender's", rund, 0, 0);
        return 1;
    }
    if (g_tools[k].none == 1) {                      /* started as it is: "<REX>\REXNONE.EXE" tool arguments */
        WCHAR wr[MAX_PATH];
        MultiByteToWideChar(CP_ACP, 0, rund, -1, wr, MAX_PATH);
        out[0] = '"'; lstrcpyW(out + 1, wr); lstrcatW(out, L"\" "); lstrcatW(out, g_tools[k].name); lstrcatW(out, L" ");
        lstrcatW(out, p);
        rexc_trace("CreateProcess: a program this system does not have", rund, 0, 0);
        return 1;
    }
    {
        WCHAR wl[MAX_PATH], wr[MAX_PATH];
        MultiByteToWideChar(CP_ACP, 0, ldr, -1, wl, MAX_PATH);
        MultiByteToWideChar(CP_ACP, 0, rund, -1, wr, MAX_PATH);
        out[0] = '"'; lstrcpyW(out + 1, wl); lstrcatW(out, L"\" \""); lstrcatW(out, wr); lstrcatW(out, L"\" ");
        if (g_tools[k].none > 1) lstrcatW(out, g_tools[k].none == 2 ? L"/REGSVR32 " : g_tools[k].none == 3 ? L"/LODCTR " : L"/UNLODCTR ");
        lstrcatW(out, p);
    }
    rexc_trace("CreateProcess: system tool -> RetroExtender's", rund, 0, 0);
    return 1;
}

/* FORMAT on NT 3.x knows no /Y (answer "yes" without asking) nor /C
 * (compression) - it stops with "Invalid parameter" (measured on NT 3.1 with
 * ImDisk's RAM disk tool: "format.com R: /fs:NTFS /q /y" -> "the volume cannot
 * be formatted").  The switches are taken off here and the answers /Y stands
 * for are given on FORMAT's standard input: "Y" to go on, an empty volume
 * label.  NT 4.0's knows /C, but not /Y either (measured the same way).
 * 1: OUT holds the new command line. */
static int fmt31_w(LPCWSTR app, LPCWSTR cmd, WCHAR *out, int cap)
{
    const WCHAR *p, *t; WCHAR name[MAX_PATH]; int n = 0, o = 0, changed = 0;
    DWORD v = GetVersion(); int nt4 = !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 4;
    if ((!nt3x() && !nt4) || !cmd) return 0;
    p = cmd;
    while (*p == ' ' || *p == '\t') p++;
    if (*p == '"') { p++; while (*p && *p != '"' && n < MAX_PATH - 1) name[n++] = *p++; if (*p == '"') p++; }
    else while (*p && *p != ' ' && *p != '\t' && n < MAX_PATH - 1) name[n++] = *p++;
    name[n] = 0;
    if (app && app[0]) { for (n = 0; app[n] && n < MAX_PATH - 1; n++) name[n] = app[n]; name[n] = 0; }
    for (t = name + lstrlenW(name); t > name && t[-1] != '\\' && t[-1] != '/'; t--) ;
    if (lstrcmpiW(t, L"format.com") && lstrcmpiW(t, L"format") && lstrcmpiW(t, L"format.exe")) return 0;
    if ((int)(p - cmd) >= cap) return 0;
    for (o = 0; cmd + o < p; o++) out[o] = cmd[o];
    while (*p && o < cap - 2) {
        if ((*p == '/' || *p == '-') && (p[1] == 'y' || p[1] == 'Y' || (!nt4 && (p[1] == 'c' || p[1] == 'C'))) &&
            (p[2] == 0 || p[2] == ' ' || p[2] == '\t') && (p == cmd || p[-1] == ' ' || p[-1] == '\t')) {
            p += 2; changed = 1; continue;
        }
        out[o++] = *p++;
    }
    out[o] = 0;
    return changed;
}
/* Long names on NT 3.1's FAT drives (REXSHIM's shimapi90.c keeps a short
 * name for each): the program, its directory and the program token of the
 * command line in their short form.  0: nothing changed. */
static int lfn_a(const char *in, char *out)
{
    typedef BOOL (WINAPI *P)(const char *, char *, int);
    static P f; static int asked;
    DWORD v = GetVersion();
    if (!in || !in[0] || (v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3 || HIBYTE(LOWORD(v)) >= 50) return 0;
    if (!asked) {
        asked = 1;
        if (g_shim == NULL) g_shim = LoadLibraryA("REXSHIM.DLL");
        if (g_shim && p_GetProcAddress) f = (P)p_GetProcAddress(g_shim, "RexLfnPathA");
    }
    return f && f(in, out, MAX_PATH * 2);
}
/* A DLL asked for by its bare name, when that is no 8.3 name ("webengine.dll"
 * of ASP.NET, "vcruntime140.dll"): on NT 3.1's FAT drives the file has a
 * short name the system's search knows nothing of.  The folders are gone
 * through in the system's order; 1: out is the file's short path. */
static int has_dir_a(const char *s);
static int name83(const char *n)
{
    int b = 0, e = 0;
    while (n[b] && n[b] != '.') b++;
    if (n[b]) while (n[b + 1 + e] && n[b + 1 + e] != '.') e++;
    return b <= 8 && e <= 3 && !(n[b] && n[b + 1 + e]);
}
/* REXSHIM answers a system file the system lacks with RetroExtender's own
 * (shimapi90.c vsys90) - for reading it, its version and its attributes.
 * A DLL to be loaded is the prepared one with what it imports: RT\ (rt_dll). */
static int in_rosrt(const char *f)
{
    char own[MAX_PATH]; int k = (int)GetEnvironmentVariableA("REX_LDR", own, MAX_PATH - 16);
    if (k <= 0 || k >= MAX_PATH - 16) return 0;
    while (k > 0 && own[k - 1] != '\\') k--;
    lstrcpyA(own + k, "ROSRT\\");
    return !rexl_strnicmp(f, own, lstrlenA(own));
}
static int lfn_dll_a(const char *in, char *out) { return lfn_a(in, out) && !in_rosrt(out); }
static int lfn_search_a(const char *name, char *out)
{
    static char path[4096]; char d[MAX_PATH], f[MAX_PATH * 2]; int k, n; const char *p = NULL; DWORD v = GetVersion();
    if (!name || !name[0] || (v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3 || HIBYTE(LOWORD(v)) >= 50 || lstrlenA(name) > 120) return 0;
    for (k = 0; name[k]; k++) if (name[k] == '\\' || name[k] == '/' || name[k] == ':') return 0;
    lstrcpyA(f, name);
    { int dot = 0; for (k = 0; f[k]; k++) if (f[k] == '.') dot = 1; if (!dot) lstrcpyA(f + k, ".DLL"); name = lstrcpyA(d, f); }
    if (name83(name)) return 0;
    {
        char nm[132]; lstrcpyA(nm, name);
        for (k = 0; k < 200; k++) {
            if (k == 0) { if (!GetModuleFileNameA(NULL, d, MAX_PATH)) continue; for (n = lstrlenA(d); n > 0 && d[n - 1] != '\\'; n--) ; d[n] = 0; }
            else if (k == 1) { if (!GetCurrentDirectoryA(MAX_PATH, d)) continue; }
            else if (k == 2) { if (!GetSystemDirectoryA(d, MAX_PATH)) continue; }
            else if (k == 3) { if (!GetWindowsDirectoryA(d, MAX_PATH)) continue; }
            else {
                if (k == 4) { DWORD g = GetEnvironmentVariableA("PATH", path, sizeof path); if (!g || g >= sizeof path) return 0; p = path; }
                while (*p == ';') p++;
                if (!*p) return 0;
                for (n = 0; p[n] && p[n] != ';'; n++) if (n < MAX_PATH - 1) d[n] = p[n];
                d[n < MAX_PATH - 1 ? n : MAX_PATH - 1] = 0; p += n;
            }
            n = lstrlenA(d);
            if (!n || n + lstrlenA(nm) + 2 > MAX_PATH) continue;
            if (d[n - 1] != '\\') { d[n++] = '\\'; d[n] = 0; }
            lstrcpyA(f, d); lstrcatA(f, nm);
            if (GetFileAttributesA(f) != 0xFFFFFFFFUL) return 0;              /* a drive with long names: the system finds it */
            if (lfn_dll_a(f, out) && GetFileAttributesA(out) != 0xFFFFFFFFUL) return 1;
        }
    }
    return 0;
}
/* DLLs loaded by a path with a long name (NT 3.1's FAT: under the short one).
 * Loaded, a DLL answers to its bare name wherever its file is: WPF loads
 * "...\v3.0\WPF\wpfgfx_v0300.dll" and then calls into "wpfgfx_v0300.dll",
 * which was looked for in vain (System.DllNotFoundException). */
static struct { char *name, *file; HMODULE m; } g_long[64]; static int g_nlong;
static const char *base_a(const char *n) { const char *b = n; for (; *n; n++) if (*n == '\\' || *n == '/' || *n == ':') b = n + 1; return b; }
static void long_note(const char *asked, HMODULE m)       /* a load by path has worked */
{
    char f[MAX_PATH]; const char *b = base_a(asked), *fb; int i, k, dot = 0; char *p;
    if (!m || b == asked || !*b || !GetModuleFileNameA(m, f, MAX_PATH)) return;
    for (fb = base_a(f), i = 0; fb[i] && fb[i] != '~'; i++) ;
    if (!fb[i] || !lstrcmpiA(fb, b)) return;                 /* not under a short name */
    for (i = 0; b[i]; i++) if (b[i] == '.') dot = 1;
    if (i > 200) return;
    for (k = 0; k < g_nlong; k++) if (g_long[k].m == m && !rexl_strnicmp(g_long[k].name, b, i)) return;
    for (k = 0; k < g_nlong; k++) { char t[MAX_PATH]; if (!GetModuleFileNameA(g_long[k].m, t, MAX_PATH) || lstrcmpiA(t, g_long[k].file)) break; }     /* one that has gone */
    if (k == 64) return;
    p = (char *)HeapAlloc(GetProcessHeap(), 0, (DWORD)(i + 5 + lstrlenA(f) + 1)); if (!p) return;
    lstrcpyA(p, b); if (!dot) lstrcatA(p, ".dll");
    g_long[k].name = p; p += lstrlenA(p) + 1; lstrcpyA(p, f); g_long[k].file = p; g_long[k].m = m;
    if (k == g_nlong) g_nlong++;
}
static HMODULE long_loaded(const char *n)                 /* by its bare name, with or without ".dll" */
{
    int i, k, dot = 0; for (i = 0; n[i]; i++) if (n[i] == '.') dot = 1;
    for (k = 0; k < g_nlong; k++) {
        const char *l = g_long[k].name; char t[MAX_PATH];
        if (rexl_strnicmp(l, n, i) || (dot ? l[i] != 0 : lstrcmpiA(l + i, ".dll") != 0)) continue;
        if (GetModuleFileNameA(g_long[k].m, t, MAX_PATH) && !lstrcmpiA(t, g_long[k].file)) return g_long[k].m;
    }
    return NULL;
}
/* the module a long name means: loaded from the file with its short name */
static HMODULE lfn_module(const char *n)
{
    char sp[MAX_PATH * 2], f[MAX_PATH]; const char *b; HMODULE m;
    if (!has_dir_a(n) && (m = long_loaded(n)) != NULL) return m;
    if (has_dir_a(n) ? !lfn_a(n, sp) : !lfn_search_a(n, sp)) return NULL;
    for (b = sp + lstrlenA(sp); b > sp && b[-1] != '\\'; b--) ;
    m = GetModuleHandleA(b);
    return m && GetModuleFileNameA(m, f, MAX_PATH) && !lstrcmpiA(f, sp) ? m : NULL;
}
/* the command line with its program token in short form (in out), and the
 * long names among the arguments of a system program */
static int lfn_args_a(const char *prog, const char *args, char *out, int cap);
/* The program a command line without quotation marks begins with, where its path
 * has blanks: what stands before the first blank is tried, then before the next,
 * until there is a file - CreateProcess does so, but NT 3.1 does not know the long
 * names on its FAT, and REXCORE looked at the first piece alone (measured: the
 * setup of the .NET Framework 3.0 starts C:\\WINNT31\\Microsoft.NET\\Framework\\v3.0\\
 * Windows Communication Foundation\\ServiceModelReg.exe /r ... that way).
 * file: its name for the system; the number of characters of cmd it takes, 0 = no
 * blank in it, or no such file */
static int bare_prog_a(const char *cmd, char *file)
{
    char t[MAX_PATH * 2 + 8]; int i, k, dir = 0, blank = 0; DWORD a;
    for (i = 0; i < MAX_PATH * 2; i++) {
        if (cmd[i] && cmd[i] != ' ' && cmd[i] != '\t') { if (cmd[i] == '\\' || cmd[i] == '/' || cmd[i] == ':') dir = 1; t[i] = cmd[i]; continue; }
        if (!dir) return 0;                            /* (a name alone is searched for by the system) */
        for (k = 0; k < 2 && i && t[i - 1] != ' ' && t[i - 1] != '\t'; k++) {
            lstrcpyA(t + i, k ? ".exe" : "");
            if (!lfn_a(t, file)) lstrcpyA(file, t);
            a = GetFileAttributesA(file);
            if (a != 0xFFFFFFFFUL && !(a & FILE_ATTRIBUTE_DIRECTORY)) return blank ? i : 0;
        }
        if (!cmd[i]) return 0;
        t[i] = cmd[i]; blank = 1;
    }
    return 0;
}
static int lfn_cmd_a(const char *cmd, char *out, int cap)
{
    char tok[MAX_PATH * 2], sh[MAX_PATH * 2]; const char *p = cmd, *rest; int n = 0, q = 0;
    if (!cmd) return 0;
    while (*p == ' ' || *p == '\t') p++;
    if (*p == '"') { q = 1; p++; while (*p && *p != '"' && n < MAX_PATH * 2 - 1) tok[n++] = *p++; rest = *p == '"' ? p + 1 : p; }
    else if ((n = bare_prog_a(p, sh)) != 0) {
        rest = p + n; q = strchr(sh, ' ') != NULL;
        if (lstrlenA(sh) + lstrlenA(rest) + 3 >= cap) return 0;
        lstrcpyA(out, q ? "\"" : ""); lstrcatA(out, sh); if (q) lstrcatA(out, "\""); lstrcatA(out, rest);
        return 1;
    } else { while (*p && *p != ' ' && *p != '\t' && n < MAX_PATH * 2 - 1) tok[n++] = *p++; rest = p; }
    tok[n] = 0;
    if (!n) return 0;
    n = lfn_a(tok, sh);
    if (n && GetFileAttributesA(sh) == 0xFFFFFFFFUL && lstrlenA(sh) + 5 < (int)sizeof sh) {
        /* no program: the line's first argument, the program is given apart (measured: InstallShield 6 starts its copy
         * with -clone_of"C:\Program Files\...\" -uninst; that became C:\users\default\-CLONE~1\Program Files\..., and
         * the uninstaller said "The InstallShield Engine (iKernel.exe) could not be installed") */
        char x[MAX_PATH * 2]; lstrcpyA(x, sh); lstrcatA(x, ".exe"); if (GetFileAttributesA(x) == 0xFFFFFFFFUL) n = 0;
    }
    if (!n) {
        n = (int)(rest - cmd);
        if (n + 1 >= cap || !lfn_args_a(tok, rest, out + n, cap - n)) return 0;
        memcpy(out, cmd, (size_t)n);
        return 1;
    }
    if (lstrlenA(sh) + lstrlenA(rest) + 3 >= cap) return 0;
    if (q) { out[0] = '"'; lstrcpyA(out + 1, sh); lstrcatA(out, "\""); } else lstrcpyA(out, sh);
    lstrcatA(out, rest);
    return 1;
}

/* The arguments of one of the system's own programs (NOTEPAD, WRITE, ...)
 * with the long names among them in short form: such a program does not run
 * under RetroExtender and knows no long name (NT 3.1's FAT drives). */
static int child_exe_a(LPCSTR app, LPCSTR cmd, char *out);
static int lfn_args_a(const char *prog, const char *args, char *out, int cap)
{
    char exe[MAX_PATH], win[MAX_PATH], tok[MAX_PATH * 2], sh[MAX_PATH * 2]; int n, o = 0, changed = 0; const char *p = args, *k0; DWORD v = GetVersion();
    if (!args || !args[0] || !prog || (v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3 || HIBYTE(LOWORD(v)) >= 50) return 0;
    n = (int)GetWindowsDirectoryA(win, MAX_PATH);
    if (!child_exe_a(prog, NULL, exe) || n <= 0 || rexl_strnicmp(exe, win, n) || exe[n] != '\\') return 0;
    k0 = exe + n + 1; if (!rexl_strnicmp(k0, "SYSTEM32\\", 9)) k0 += 9;
    if (strchr(k0, '\\')) return 0;                          /* (what lies deeper came with a product: .NET's compilers are prepared and know long names) */
    while (*p) {
        int q = *p == '"', k = 0; const char *b;
        if (*p == ' ' || *p == '\t') { if (o >= cap - 1) return 0; out[o++] = *p++; continue; }
        b = p; if (q) p++;
        while (*p && (q ? *p != '"' : (*p != ' ' && *p != '\t'))) { if (k < MAX_PATH * 2 - 1) tok[k++] = *p; p++; }
        if (q && *p == '"') p++;
        tok[k] = 0;
        if (tok[0] != '/' && has_dir_a(tok) && lfn_a(tok, sh)) {          /* ("/MACHINE:X86" is an option, no file) */
            if (o + lstrlenA(sh) + 1 >= cap) return 0;
            lstrcpyA(out + o, sh); o += lstrlenA(sh); changed = 1;
        } else { if (o + (int)(p - b) + 1 >= cap) return 0; memcpy(out + o, b, (size_t)(p - b)); o += (int)(p - b); }
    }
    out[o] = 0;
    /* one long name with blanks, not quoted ("notepad C:\Program Files\X\readme.txt") */
    if (!changed && args[0] != '"' && lfn_a(args, sh) && GetFileAttributesA(sh) != 0xFFFFFFFFUL && lstrlenA(sh) < cap) { lstrcpyA(out, sh); changed = 1; }
    return changed;
}

/* A window of a program started from this one comes to the front on
 * Windows NT 3.x: there a new process's first window stayed behind the
 * window that started it (7-Zip File Manager's "Add to Archive" - 7zG.exe -
 * opened behind it on NT 3.1).  REXLDR does the same for what it starts. */
typedef struct { HANDLE proc, par; DWORD pid; HWND found; } FRONT1;
static BOOL CALLBACK front_enum1(HWND w, LPARAM l)
{
    FRONT1 *f = (FRONT1 *)l; DWORD pid = 0;
    pid = rexl_window_pid(w);
    if (pid == f->pid && IsWindowVisible(w) && !GetParent(w)) { f->found = w; return FALSE; }
    return TRUE;
}
static int front_ours(const FRONT1 *f) { HWND w = GetForegroundWindow(); return w && rexl_window_pid(w) == f->pid; }
/* 1: the program is over or the user has gone on to something else */
static int front_first(FRONT1 *f)
{
    typedef BOOL (WINAPI *SFW)(HWND);
    DWORD t0 = GetTickCount(); HWND was = GetForegroundWindow();
    SFW sfw = (SFW)GetProcAddress(GetModuleHandleA("USER32.DLL"), "SetForegroundWindow");
    DWORD pause = 200, t, e;                   /* less and less often: a twentieth of the time waited, ten times what a look takes, 3 seconds at most.
        * Every child of a program is waited for like this, also the many that never have a window: on NT 3.51 two thirds of all calls
        * to the window manager were these looks, five a second for each process of Chrome 159, and its threads for the network came
        * too late for the server's patience (measured) */
    f->found = NULL;
    while (GetTickCount() - t0 < 600000) {       /* (preparing its files can take a program two minutes on NT 3.1, a WPF window as long again) */
        if (GetTickCount() - t0 > 120000 && IsWindow(was) && GetForegroundWindow() != was) break;      /* the user has gone on to something else */
        if (!f->proc) Sleep(pause);
        else if (WaitForSingleObject(f->proc, pause) == WAIT_OBJECT_0) break;
        t = GetTickCount(); EnumWindows(front_enum1, (LPARAM)f); t = (GetTickCount() - t) * 10; e = (GetTickCount() - t0) / 20;
        pause = e > t ? e : t; if (pause < 200) pause = 200; if (pause > 3000) pause = 3000;
        if (f->found) {                          /* (see bring_front() in rexldr.c) */
            if (sfw) { sfw(f->found); Sleep(100); }
            if (!sfw || GetForegroundWindow() != f->found) BringWindowToTop(f->found);
            return 0;
        }
    }
    return 1;
}
/* The first window may be a picture shown while the program starts; when it
 * goes, NT 3.x gives the foreground to another program's window, and the one
 * it was shown for lay behind (the set-up of the .NET Framework 4).  So the
 * next one is brought to the front as well, as long as this program was in
 * front until then and its window lived for less than two minutes. */
static DWORD WINAPI front_thread(LPVOID p)
{
    FRONT1 *f = (FRONT1 *)p; int again = 5;
    while (again-- && !front_first(f) && (GetWindowLongA(f->found, GWL_STYLE) & WS_CAPTION) != WS_CAPTION) {     /* (a window with a title is no such picture) */
        DWORD t0 = GetTickCount(); int ours = 1, now;
        while (GetTickCount() - t0 < 120000 && IsWindow(f->found) && IsWindowVisible(f->found)) {
            if (!f->proc) Sleep(200);
            else if (WaitForSingleObject(f->proc, 200) == WAIT_OBJECT_0) break;
            if ((now = front_ours(f)) != 0 || IsWindow(f->found)) ours = now;
        }
        if (!ours || front_ours(f) || (IsWindow(f->found) && IsWindowVisible(f->found))) break;
    }
    if (f->proc) CloseHandle(f->proc);
    HeapFree(GetProcessHeap(), 0, f);
    return 0;
}
/* The program that started this one may be gone before the first window is
 * there: an InstallShield 5 SETUP.EXE shows its picture, starts the engine
 * (_INS5576._MP) and ends; the engine's window then lay behind Program Manager
 * (the GTA 2 demo's set-up on NT 3.1).  A prepared program leaves its number in
 * REX_PAR for those it starts; when it ends and this one, a program with
 * windows, has none yet, this one looks after its first window itself. */
static DWORD WINAPI front_orphan(LPVOID p)
{
    FRONT1 *f = (FRONT1 *)p;
    if (f->par) {
        DWORD w = WaitForSingleObject(f->par, 120000);
        CloseHandle(f->par);
        EnumWindows(front_enum1, (LPARAM)f);
        if (w != WAIT_OBJECT_0 || f->found) { HeapFree(GetProcessHeap(), 0, f); return 0; }
    }
    return front_thread(f);
}
static void front_self(void)
{
    BYTE *b = (BYTE *)GetModuleHandleA(NULL); char v[12], me[12]; const char *q; FRONT1 *f; DWORD n, tid, par = 0; HANDLE t;
    if (!nt3x()) return;
    n = GetEnvironmentVariableA("REX_PAR", v, sizeof v);
    wsprintfA(me, "%lu", GetCurrentProcessId()); SetEnvironmentVariableA("REX_PAR", me);
    if (!n || n >= sizeof v || !b) return;
    if (((IMAGE_NT_HEADERS *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew))->OptionalHeader.Subsystem != IMAGE_SUBSYSTEM_WINDOWS_GUI) return;
    f = (FRONT1 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *f);
    if (!f) return;
    for (q = v; *q >= '0' && *q <= '9'; q++) par = par * 10 + (DWORD)(*q - '0');
    f->pid = GetCurrentProcessId(); f->par = OpenProcess(SYNCHRONIZE, FALSE, par);
    t = CreateThread(NULL, 0, front_orphan, f, 0, &tid);
    if (t) CloseHandle(t); else { if (f->par) CloseHandle(f->par); HeapFree(GetProcessHeap(), 0, f); }
}
static void front_child(const PROCESS_INFORMATION *pi)
{
    FRONT1 *f; DWORD tid; HANDLE t;
    if (!pi || !pi->hProcess || !nt3x()) return;
    f = (FRONT1 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *f);
    if (!f) return;
    if (!DuplicateHandle(GetCurrentProcess(), pi->hProcess, GetCurrentProcess(), &f->proc, SYNCHRONIZE, FALSE, 0)) {
        HeapFree(GetProcessHeap(), 0, f); return;
    }
    f->pid = pi->dwProcessId;
    t = CreateThread(NULL, 0, front_thread, f, 0, &tid);
    if (t) CloseHandle(t); else { CloseHandle(f->proc); HeapFree(GetProcessHeap(), 0, f); }
}
BOOL WINAPI rexc_CreateProcessW(LPCWSTR, LPWSTR, LPSECURITY_ATTRIBUTES, LPSECURITY_ATTRIBUTES, BOOL, DWORD, LPVOID,
                                LPCWSTR, LPSTARTUPINFOW, LPPROCESS_INFORMATION);
/* A command line that names no program - empty, a blank first, quotation marks
 * around blanks: later systems say ERROR_INVALID_PARAMETER, NT 3.x looks for a
 * file without a name and says "not found" (Wine's process test). */
static int noprog(const WCHAR *w, const char *a)
{
    int i = 0;
#define C_(k) (w ? w[k] : (WCHAR)(BYTE)a[k])
    if (GetVersion() & 0x80000000UL) return 0;
    if (!C_(0) || C_(0) == ' ' || C_(0) == '\t') return 1;
    if (C_(0) != '"') return 0;
    do i++; while (C_(i) == ' ');                              /* (a tab between them is a name that is not found) */
    return !C_(i) || C_(i) == '"';
#undef C_
}
static void child_note(LPPROCESS_INFORMATION pi)                       /* its program's name, for when it is over (shimapi63.c) */
{
    typedef void (WINAPI *P)(HANDLE); static P f; static int asked;
    if (!asked && g_shim) { f = (P)p_GetProcAddress(g_shim, "RexChildNote"); asked = 1; }
    if (f && pi && pi->hProcess) f(pi->hProcess);
}
static BOOL attr_before(const void *si, BOOL *inh, void **st)
{
    typedef BOOL (WINAPI *P)(const void *, BOOL *, void **); P f;
    if (g_shim == NULL) g_shim = LoadLibraryA("REXSHIM.DLL");
    f = g_shim ? (P)p_GetProcAddress(g_shim, "RexAttrBefore") : NULL;
    *st = NULL;
    return f ? f(si, inh, st) : TRUE;
}
/* A program that is to run in a pseudo console (shimapi369.c): everything is
 * made ready here as for any other, only the last step - the system's
 * CreateProcess - is the host's of that console.  Which one it is, is kept for
 * the thread while its CreateProcess goes on. */
static LONG g_ptytls = -1, g_ptybusy;
static void *pty_of(const void *si)
{
    typedef void *(WINAPI *P)(const void *); P f;
    if (g_shim == NULL) g_shim = LoadLibraryA("REXSHIM.DLL");
    f = g_shim ? (P)p_GetProcAddress(g_shim, "RexPtyOf") : NULL;
    return f ? f(si) : NULL;
}
static void pty_set(void *p)
{
    if (g_ptytls == -1 && p) { while (InterlockedExchange(&g_ptybusy, 1)) Sleep(0); if (g_ptytls == -1) g_ptytls = (LONG)TlsAlloc(); InterlockedExchange(&g_ptybusy, 0); }
    if (g_ptytls != -1) { DWORD e = GetLastError(); TlsSetValue((DWORD)g_ptytls, p); SetLastError(e); }
}
static void *pty_now(void) { void *p; DWORD e; if (g_ptytls == -1) return NULL; e = GetLastError(); p = TlsGetValue((DWORD)g_ptytls); SetLastError(e); return p; }
static BOOL pty_run(void *pty, const void *app, const void *cmd, int wide, DWORD flags, const void *env, const void *dir, const void *si, LPPROCESS_INFORMATION pi)
{
    typedef BOOL (WINAPI *P)(void *, const void *, const void *, int, DWORD, const void *, const void *, const void *, LPPROCESS_INFORMATION);
    P f = (P)p_GetProcAddress(g_shim, "RexPtyRun");
    if (!f) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
    return f(pty, app, cmd, wide, flags, env, dir, si, pi);
}
static BOOL attr_after(void *st, BOOL ok, LPPROCESS_INFORMATION pi, DWORD flags)
{
    typedef BOOL (WINAPI *P)(void *, BOOL, LPPROCESS_INFORMATION, DWORD, DWORD *);
    P f = st && g_shim ? (P)p_GetProcAddress(g_shim, "RexAttrAfter") : NULL; DWORD pp = 0;
    if (!f) return ok;
    ok = f(st, ok, pi, flags, &pp);
    if (ok && pp) rexpp_note(pi, pp);                             /* NT 3.1: the parent it asked for */
    return ok;
}
/* CREATE_NO_WINDOW is Windows NT 4.0's.  Older systems do not look at it, and
 * the console programs a window program starts to read their output came up in
 * console windows on top of it (measured on NT 3.1: git.exe over Visual Studio
 * Code; Windows 9x do not have the flag either).  They get a console of their
 * own there, as with the flag, whose window is hidden.  A window program does
 * not have it changed: "hidden" would be its own first window. */
static int no_window(LPCSTR app, LPCSTR cmd, DWORD *flags)
{
    char f[MAX_PATH]; BYTE b[0x100]; DWORD n = 0; LONG o; HANDLE h; int gui = 0;
    if (!(*flags & 0x08000000UL) || !(nt3x() || (GetVersion() & 0x80000000UL))) return 0;
    *flags &= ~0x08000000UL;
    if (*flags & (CREATE_NEW_CONSOLE | DETACHED_PROCESS)) return 0;           /* (goes before it, as documented) */
    if (child_exe_a(app, cmd, f) && (h = CreateFileA(f, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL)) != INVALID_HANDLE_VALUE) {
        if (ReadFile(h, b, 0x40, &n, NULL) && n == 0x40 && *(WORD *)b == 0x5A4D && (o = *(LONG *)(b + 0x3C)) > 0 && SetFilePointer(h, o, NULL, FILE_BEGIN) == (DWORD)o &&
            ReadFile(h, b, 0x60, &n, NULL) && n == 0x60) gui = *(WORD *)b == 0x454E || (*(DWORD *)b == 0x4550 && *(WORD *)(b + 24 + 68) == IMAGE_SUBSYSTEM_WINDOWS_GUI);
        CloseHandle(h);
    }
    if (gui) return 0;
    *flags |= CREATE_NEW_CONSOLE;
    return 1;
}
/* The standard handles of a console program that is started without handing
 * down handles (bInheritHandles FALSE, no STARTF_USESTDHANDLES): from Windows
 * NT 4.0 on CreateProcess copies the caller's for it.  NT 3.x only gives it
 * their numbers, which mean nothing there (src/test/stdinh.c on NT 3.51:
 * WriteFile fails with error 6) - what Python's subprocess starts wrote
 * nothing when the output of Python itself went to a file.  The program is
 * made suspended, gets its copies, and goes on. */
static int std_wanted(BOOL inh, DWORD flags, DWORD sif)
{
    HANDLE o = GetStdHandle(STD_OUTPUT_HANDLE), i = GetStdHandle(STD_INPUT_HANDLE), e = GetStdHandle(STD_ERROR_HANDLE);
    if (!nt3x() || inh || (sif & STARTF_USESTDHANDLES) || (flags & (CREATE_NEW_CONSOLE | DETACHED_PROCESS | 0x08000000UL /* CREATE_NO_WINDOW */))) return 0;
#define REAL_STD(h) ((h) && (h) != INVALID_HANDLE_VALUE && !((ULONG_PTR)(h) & 3))        /* (a console's handles end in 3) */
    return REAL_STD(o) || REAL_STD(i) || REAL_STD(e);
}
static void std_child(const PROCESS_INFORMATION *pi)
{
#ifndef _WIN64
    typedef LONG (WINAPI *QIP)(HANDLE, ULONG, PVOID, ULONG, PULONG); QIP q = (QIP)GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "NtQueryInformationProcess");
    static const DWORD id[3] = { STD_INPUT_HANDLE, STD_OUTPUT_HANDLE, STD_ERROR_HANDLE };
    DWORD b[6], peb[5], n, hs[3], x, le = GetLastError(); IMAGE_DOS_HEADER d; IMAGE_NT_HEADERS nt; HANDLE h, c; int i;
    if (pi && q && q(pi->hProcess, 0, b, sizeof b, &n) >= 0 && b[1] && ReadProcessMemory(pi->hProcess, (LPVOID)b[1], peb, sizeof peb, &n) &&
        ReadProcessMemory(pi->hProcess, (LPVOID)peb[2], &d, sizeof d, &n) && ReadProcessMemory(pi->hProcess, (LPVOID)(peb[2] + d.e_lfanew), &nt, sizeof nt, &n) &&
        nt.OptionalHeader.Subsystem == IMAGE_SUBSYSTEM_WINDOWS_CUI && ReadProcessMemory(pi->hProcess, (LPVOID)(peb[4] + 0x18), hs, sizeof hs, &n))
        for (i = 0; i < 3; i++) {
            h = GetStdHandle(id[i]);
            if (!REAL_STD(h) || hs[i] != (DWORD)h || !DuplicateHandle(GetCurrentProcess(), h, pi->hProcess, &c, 0, TRUE, DUPLICATE_SAME_ACCESS)) continue;
            x = (DWORD)c; WriteProcessMemory(pi->hProcess, (LPVOID)(peb[4] + 0x18 + 4 * i), &x, 4, &n);
        }
    SetLastError(le);
#else
    (void)pi;
#endif
}
static void std_go(int wanted, const PROCESS_INFORMATION *pi, DWORD flags)
{
    if (!wanted || !pi) return;
    std_child(pi);
    if (!rexpp_tab(1) && !(flags & CREATE_SUSPENDED)) { DWORD le = GetLastError(); ResumeThread(pi->hThread); SetLastError(le); }        /* (NT 3.1: rexpp_go does it) */
}
static BOOL cp_a(LPCSTR app, LPSTR cmd, LPSECURITY_ATTRIBUTES pa, LPSECURITY_ATTRIBUTES ta, BOOL inh, DWORD flags, LPVOID env,
                 LPCSTR dir, LPSTARTUPINFOA si, LPPROCESS_INFORMATION pi);
BOOL WINAPI rexc_CreateProcessA(LPCSTR app, LPSTR cmd, LPSECURITY_ATTRIBUTES pa,
                                LPSECURITY_ATTRIBUTES ta, BOOL inh, DWORD flags, LPVOID env,
                                LPCSTR dir, LPSTARTUPINFOA si, LPPROCESS_INFORMATION pi)
{
    STARTUPINFOA plain; void *st, *pty; BOOL ok;
    if (!(flags & 0x00080000UL) || LOBYTE(LOWORD(GetVersion())) >= 6 || !si) return cp_a(app, cmd, pa, ta, inh, flags, env, dir, si, pi);
    if (!attr_before(si, &inh, &st)) return FALSE;
    memcpy(&plain, si, sizeof plain); plain.cb = sizeof plain;
    pty = pty_of(si); if (pty) pty_set(pty);
    ok = cp_a(app, cmd, pa, ta, inh, (flags & ~0x00080000UL) | (st ? CREATE_SUSPENDED : 0), env, dir, &plain, pi);
    if (pty) pty_set(NULL);
    return st ? attr_after(st, ok, pi, flags) : ok;
}
static LPWSTR x64_line(LPCWSTR app, LPCWSTR cmd), shell_line(LPCWSTR app, LPCWSTR cmd);
/* A batch file that a program under RetroExtender starts (Windows NT): the system's command interpreter runs it, and what the
 * script starts would be on its own again - ImDisk's set-up is a script, with "rundll32 setupapi.dll,InstallHinfSection" and
 * its service program in it (measured on NT 4.0: the driver was copied and did not start).  A prepared copy of CMD.EXE in
 * SHADOW\ runs it instead, so all of that comes through REXCORE.  NULL: no batch file; else the command line (process heap) */
static void cmd_head(LPCWSTR cmd, char *c, int cap);
static const char *winshadow2_a(const char *name, char *out, int force);
static LPWSTR script_line(LPCWSTR app, LPCWSTR cmd)
{
    char ca[MAX_PATH], cc[1024], f[MAX_PATH], sys[MAX_PATH], sh[MAX_PATH]; const char *x; LPWSTR r; LPCWSTR p; int n, q = 0; DWORD v = GetVersion();
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) < 4 || !follow_on()) return NULL;         /* (NT 3.x: shell_line) */
    ca[0] = cc[0] = 0;
    if (app) WideCharToMultiByte(CP_ACP, 0, app, -1, ca, MAX_PATH, NULL, NULL);
    if (cmd) cmd_head(cmd, cc, sizeof cc);
    if (!child_exe_a(app ? ca : NULL, cc, f)) return NULL;
    n = lstrlenA(f);
    if (n < 5 || (lstrcmpiA(f + n - 4, ".cmd") && lstrcmpiA(f + n - 4, ".bat")) || rexl_windows_file(f)) return NULL;
    n = (int)GetSystemDirectoryA(sys, MAX_PATH - 10); if (n <= 0 || n >= MAX_PATH - 10) return NULL;
    lstrcatA(sys, "\\CMD.EXE");
    x = winshadow2_a(sys, sh, 2);
    if (x != sh || GetFileAttributesA(sh) == 0xFFFFFFFFUL) return NULL;
    n = lstrlenA(sh) + (cmd ? lstrlenW(cmd) : lstrlenW(app)) + 16;
    r = (LPWSTR)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)n * sizeof(WCHAR)); if (!r) return NULL;
    r[0] = '"'; MultiByteToWideChar(CP_ACP, 0, sh, -1, r + 1, n - 1); lstrcatW(r, L"\" /c ");
    if (cmd) { for (p = cmd; *p; p++) if (*p == '"') q = 1; q = q && LOBYTE(LOWORD(v)) >= 4; }      /* (CMD takes the outer pair away, from NT 4.0 on) */
    if (q) lstrcatW(r, L"\"");
    lstrcatW(r, cmd ? cmd : app);
    if (q) lstrcatW(r, L"\"");
    rexc_trace("batch file: by the prepared copy of CMD.EXE", f, 0, 0);
    return r;
}
static BOOL cp2_a(LPCSTR app, LPSTR cmd, LPSECURITY_ATTRIBUTES pa, LPSECURITY_ATTRIBUTES ta, BOOL inh, DWORD flags, LPVOID env,
                  LPCSTR dir, LPSTARTUPINFOA si, LPPROCESS_INFORMATION pi);
static BOOL cp_a(LPCSTR app, LPSTR cmd, LPSECURITY_ATTRIBUTES pa, LPSECURITY_ATTRIBUTES ta, BOOL inh, DWORD flags, LPVOID env,
                 LPCSTR dir, LPSTARTUPINFOA si, LPPROCESS_INFORMATION pi)
{   /* NT 3.1 FAT: long names in their short form, a command line of any length (as in the W form below) */
    int cap = cmd ? lstrlenA(cmd) + 4096 : 1; char *b, *x = NULL; BOOL ok; DWORD e;
    if (!app && cmd && noprog(NULL, cmd)) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (follow_on()) {                               /* CMD.EXE, .CMD, .BAT (shell_line) */
        WCHAR wa[MAX_PATH]; int n = cmd ? lstrlenA(cmd) + 1 : 1; LPWSTR wc = (LPWSTR)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)n * sizeof(WCHAR)), l = NULL;
        if (wc && (!app || MultiByteToWideChar(CP_ACP, 0, app, -1, wa, MAX_PATH)) && (!cmd || MultiByteToWideChar(CP_ACP, 0, cmd, -1, wc, n))) l = shell_line(app ? wa : NULL, cmd ? wc : NULL);
        if (l) { n = WideCharToMultiByte(CP_ACP, 0, l, -1, NULL, 0, NULL, NULL); x = (char *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)n + 1); if (x && !WideCharToMultiByte(CP_ACP, 0, l, -1, x, n, NULL, NULL)) { HeapFree(GetProcessHeap(), 0, x); x = NULL; } HeapFree(GetProcessHeap(), 0, l); }
        if (wc) HeapFree(GetProcessHeap(), 0, wc);
    }
    b = (char *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)(cap + 4096));
    if (b) {
        if (app && !x && lfn_a(app, b)) app = b;
        if (dir && lfn_a(dir, b + 2048)) dir = b + 2048;
        if (cmd && !x && lfn_cmd_a(cmd, b + 4096, cap)) cmd = b + 4096;
    }
    if (x) { app = NULL; cmd = x; }
    else if (follow_on()) {                              /* an x64 program: by REX64.EXE */
        WCHAR wa[MAX_PATH]; int n = cmd ? lstrlenA(cmd) + 1 : 1; LPWSTR wc = (LPWSTR)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)n * sizeof(WCHAR)), l = NULL;
        if (wc && (!app || MultiByteToWideChar(CP_ACP, 0, app, -1, wa, MAX_PATH)) && (!cmd || MultiByteToWideChar(CP_ACP, 0, cmd, -1, wc, n))) l = x64_line(app ? wa : NULL, cmd ? wc : NULL);
        if (!l && wc) l = script_line(app ? wa : NULL, cmd ? wc : NULL);
        if (l) { n = WideCharToMultiByte(CP_ACP, 0, l, -1, NULL, 0, NULL, NULL); x = (char *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)n + 1); if (x && WideCharToMultiByte(CP_ACP, 0, l, -1, x, n, NULL, NULL)) { app = NULL; cmd = x; } HeapFree(GetProcessHeap(), 0, l); }
        if (wc) HeapFree(GetProcessHeap(), 0, wc);
    }
    ok = cp2_a(app, cmd, pa, ta, inh, flags, env, dir, si, pi);
    if (x) { e = GetLastError(); HeapFree(GetProcessHeap(), 0, x); SetLastError(e); }
    e = GetLastError(); if (b) HeapFree(GetProcessHeap(), 0, b); SetLastError(e);
    return ok;
}
static BOOL cp2_a(LPCSTR app, LPSTR cmd, LPSECURITY_ATTRIBUTES pa, LPSECURITY_ATTRIBUTES ta, BOOL inh, DWORD flags, LPVOID env,
                  LPCSTR dir, LPSTARTUPINFOA si, LPPROCESS_INFORMATION pi)
{
    static REX_CPA real = NULL; int std = 0;
    char found[MAX_PATH];
    if (!real) real = (REX_CPA)GetProcAddress(GetModuleHandleA("kernel32.dll"), "CreateProcessA");
    if (!real) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
    if (nt3x() && cmd) {
        WCHAR wa[MAX_PATH], wc[1024], ex[MAX_PATH + 4]; static char ea[2 * MAX_PATH + 8]; int k;
        wa[0] = 0;
        if (app) MultiByteToWideChar(CP_ACP, 0, app, -1, wa, MAX_PATH);
        if (MultiByteToWideChar(CP_ACP, 0, cmd, -1, wc, 1024)) {
            k = explorer_w(app ? wa : NULL, wc, ex, MAX_PATH + 4);
            if (k == 2) { if (pi) memset(pi, 0, sizeof *pi); return TRUE; }
            if (k == 1 && WideCharToMultiByte(CP_ACP, 0, ex, -1, ea, sizeof ea, NULL, NULL)) { app = NULL; cmd = ea; }
        }
    }
    if (cmd && (GetVersion() & 0x80000000UL)) { static char m9[2048]; if (msi9(app, cmd, m9, sizeof m9)) { app = NULL; cmd = m9; } }
    if (cmd && !(GetVersion() & 0x80000000UL)) {     /* system tools, as in the W form below */
        static WCHAR ac[2048], ax[2048]; static char at[2048]; WCHAR wa[MAX_PATH];
        wa[0] = 0;
        if (app) MultiByteToWideChar(CP_ACP, 0, app, -1, wa, MAX_PATH);
        if (MultiByteToWideChar(CP_ACP, 0, cmd, -1, ac, 2048)) {
            if (rundll_w(app ? wa : NULL, ac, ax, 2048)) {
                if (WideCharToMultiByte(CP_ACP, 0, ax, -1, at, sizeof at, NULL, NULL)) { app = NULL; cmd = at; }
            } else if (si && fmt31_w(app ? wa : NULL, ac, ax, 2048)) {
                STARTUPINFOW w; WCHAR wd[MAX_PATH];
                memcpy(&w, si, sizeof w);
                w.cb = sizeof w; w.lpReserved = NULL; w.lpDesktop = NULL; w.lpTitle = NULL;
                if (dir) MultiByteToWideChar(CP_ACP, 0, dir, -1, wd, MAX_PATH);
                return rexc_CreateProcessW(app ? wa : NULL, ac, pa, ta, inh, flags, env, dir ? wd : NULL, &w, pi);
            }
        }
    }
    if (follow_on()) { char f[MAX_PATH]; if (child_exe_a(app, cmd, f)) { const char *t; if (!own_child(f)) follow_prep_a(f); flags = first_flags(f, flags); t = cd_twin(f); if (t) { lstrcpyA(found, t); app = found; } } }
    {   /* the prepared copy of a program of the Windows folder, as in the W form below (measured on NT 3.51: InstallShield 5
         * runs SYSTEM32\\IONUSB.EXE, which makes a service of itself - "CancelIo could not be located in KERNEL32.dll") */
        char f[MAX_PATH], sb[MAX_PATH];
        if (app != found && child_exe_a(app, cmd, f) && winshadow_a(f, sb) == sb) { lstrcpyA(found, sb); app = found; }
    }
    if (!app && nt3x() && quoted_app_a(cmd, found, MAX_PATH)) app = found;
    { static char c16[1024]; int k = cmd16(app, cmd, c16, sizeof c16); if (k) cmd = c16; if (k == 2) app = NULL; }
    {
        STARTUPINFOA nsi; void *pty = pty_now(); int nw = no_window(app, cmd, &flags); char *ea = env_nt31(env, &flags); BOOL ok; std = !pty && std_wanted(inh, flags, si ? si->dwFlags : 0);
        if (nw && !pty) { memset(&nsi, 0, sizeof nsi); if (si) memcpy(&nsi, si, sizeof nsi); nsi.cb = sizeof nsi; nsi.dwFlags |= STARTF_USESHOWWINDOW; nsi.wShowWindow = SW_HIDE; if (!(nsi.dwFlags & STARTF_USEFILLATTRIBUTE)) nsi.dwFillAttribute = NOWIN_MARK; /* (shown_first) */ si = &nsi; }
        ok = pty ? pty_run(pty, app, cmd, 0, rexpp_flags(flags), ea ? (LPVOID)ea : env, dir, si, pi) : real(app, cmd, pa, ta, inh, rexpp_flags(flags) | (std ? CREATE_SUSPENDED : 0), ea ? (LPVOID)ea : env, dir, si, pi);
        if (!ok && !pty) { char ce[MAX_PATH]; DWORD e = GetLastError(); int again = e == ERROR_BAD_EXE_FORMAT && child_exe_a(app, cmd, ce); SetLastError(e); if (again && fresh_again(ce)) ok = real(app, cmd, pa, ta, inh, rexpp_flags(flags) | (std ? CREATE_SUSPENDED : 0), ea ? (LPVOID)ea : env, dir, si, pi); }
        if (ea) { DWORD e = GetLastError(); HeapFree(GetProcessHeap(), 0, ea); SetLastError(e); }
        if (!ok) return FALSE;
    }
    rexpp_note(pi, GetCurrentProcessId()); child_note(pi); std_go(std, pi, flags); rexpp_go(pi, flags);   /* NT 3.1: rexppid.h */
    front_child(pi);
    if (pi) pi->dwProcessId = rexpid_flip(pi->dwProcessId);       /* Windows 9x: rexpid.h */
    return TRUE;
}

/* WinExec: the way older 32-bit programs start another one.  By CreateProcess
 * here, so that the other program is prepared like any child.  Measured on
 * NT 3.1: InstallShield 5's SETUP.EXE (the GTA 2 demo's) starts its engine
 * _INS5576._MP with it, NT refused the file - made for Windows 4.0 - and the
 * set-up said "unable to run a program needed ... Error 105". */
UINT WINAPI rexc_WinExec(LPCSTR cmd, UINT show)
{
    typedef DWORD (WINAPI *WII)(HANDLE, DWORD);
    STARTUPINFOA si; PROCESS_INFORMATION pi; char *c; DWORD e; BOOL ok; WII wii;
    if (!cmd || (c = (char *)HeapAlloc(GetProcessHeap(), 0, lstrlenA(cmd) + 1)) == NULL) return 0;
    lstrcpyA(c, cmd);                            /* (CreateProcess may write into it) */
    memset(&si, 0, sizeof si); si.cb = sizeof si; si.dwFlags = STARTF_USESHOWWINDOW; si.wShowWindow = (WORD)show; memset(&pi, 0, sizeof pi);
    ok = rexc_CreateProcessA(NULL, c, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi);
    e = GetLastError(); HeapFree(GetProcessHeap(), 0, c);
    if (!ok) { rexc_trace("WinExec", cmd, e, 0); return e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND ? (UINT)e : e == ERROR_BAD_EXE_FORMAT || e == ERROR_BAD_FORMAT ? ERROR_BAD_FORMAT : 0; }
    if (pi.hProcess) {                           /* as Windows does it: until the new program waits for input, ten seconds at most */
        wii = (WII)GetProcAddress(GetModuleHandleA("USER32.DLL"), "WaitForInputIdle");
        if (wii) wii(pi.hProcess, 10000);
        CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    }
    return 33;
}

/* ---- following child programs and run-time DLLs (REX_LDR) ----------------
 * When REXLDR started this program it put its own path into REX_LDR.  A
 * program this one starts, or a DLL it loads at run time, is then prepared
 * by "REXLDR /PREP <file>" first (src/loader/rexldr.c: patched in place, the
 * original kept in _REX\, the REX runtime beside it; files that need
 * nothing and files in the Windows folder are left alone).  That is how an
 * installer's own setup program (a self-extractor that runs setup.exe from
 * a temporary folder), its plug-in DLLs and the program it installs run on
 * the old system.  REXLDR runs to completion before the child is started,
 * so the caller's process handle and id are the child's own. */
static int follow_on(void)
{
    static int on = -1;
    char v[8];
    if (on < 0) on = GetEnvironmentVariableA("REX_LDR", v, sizeof v) > 0 && !in_rexldr();
    return on;
}
static void rexc_trace(const char *what, const char *detail, DWORD a, DWORD b);
/* Windows 9x has one lock for the 16-bit half of USER and GDI.  A thread that
 * waits for another process while it has it (it is inside a callback of USER or
 * GDI) stops every window of the system, that process's too: the lock is given
 * up for the wait, as USER32 itself does before it calls a window procedure.
 * KERNEL32 has the functions by number only and its GetProcAddress refuses
 * numbers, so they come from its export table (48 ReleaseThunkLock,
 * 49 RestoreThunkLock, 96 _ConfirmWin16Lock). */
static FARPROC k32_ord(DWORD n)
{
    BYTE *b = (BYTE *)GetModuleHandleA("KERNEL32.DLL"); DWORD *d, a; IMAGE_EXPORT_DIRECTORY *x;
    if (!b) return NULL;
    d = &((IMAGE_NT_HEADERS *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew))->OptionalHeader.DataDirectory[0].VirtualAddress;
    if (!d[0]) return NULL;
    x = (IMAGE_EXPORT_DIRECTORY *)(b + d[0]);
    if (n < x->Base || n - x->Base >= x->NumberOfFunctions) return NULL;
    a = ((DWORD *)(b + (DWORD)(ULONG_PTR)x->AddressOfFunctions))[n - x->Base];
    return a ? (FARPROC)(b + a) : NULL;
}
static int win16_leave(DWORD *st)
{
    typedef DWORD (WINAPI *CONF)(void); typedef void (WINAPI *REL)(DWORD *);
    CONF c; REL r; DWORD v = GetVersion(), n;
    if (!(v & 0x80000000UL) || LOBYTE(LOWORD(v)) < 4) return 0;
    c = (CONF)k32_ord(96); r = (REL)k32_ord(48);
    if (!c || !r || !k32_ord(49) || (n = c()) == 0) return 0;
    r(st);
    rexc_trace("the 16-bit lock is given up for a wait", "", n, *st);
    return 1;
}
static void win16_back(DWORD st)
{
    typedef void (WINAPI *RES)(DWORD);
    ((RES)k32_ord(49))(st);
}
/* REXLDR <verb> "<arg>", run to its end; its exit code */
static DWORD run_ldr(const char *verb, const char *arg)
{
    typedef BOOL (WINAPI *CPA)(LPCSTR, LPSTR, LPSECURITY_ATTRIBUTES, LPSECURITY_ATTRIBUTES, BOOL, DWORD,
                               LPVOID, LPCSTR, LPSTARTUPINFOA, LPPROCESS_INFORMATION);
    static CPA cpa = NULL;
    char ldr[MAX_PATH], cmd[2 * MAX_PATH + 32];
    STARTUPINFOA si; PROCESS_INFORMATION pi; DWORD code = 0xFFFFFFFFUL;
    if (in_rexldr() || !GetEnvironmentVariableA("REX_LDR", ldr, MAX_PATH)) return code;
    {   /* a DLL prepared for a process that has RetroExtender's Windows Installer gets the same one (custom actions) */
        static int msi; int now = own_msi();
        if (now != msi) { msi = now; SetEnvironmentVariableA("REX_MSI", now ? "1" : NULL); } }
    {   /* the folder of this program: a DLL of another folder finds what it imports there */
        static int said; int k;
        if (!said) {
            said = 1; k = (int)GetModuleFileNameA(NULL, cmd, MAX_PATH);
            /* running as a prepared copy (a CD, or a file that was in use): the folder of the product itself. In the copy's folder lie
             * runtime files that only the copy finds; a DLL prepared on their strength fails in every later process */
            { char o[MAX_PATH]; if (k > 0 && k < MAX_PATH && home_path(cmd, o)) { lstrcpyA(cmd, o); k = lstrlenA(cmd); } }
            if (k > 0 && k < MAX_PATH) SetEnvironmentVariableA("REX_EXE", cmd);      /* (its manifest counts for the DLLs, too: REXLDR wants6) */
            while (k > 0 && cmd[k - 1] != '\\') k--;
            if (k > 3) k--;                                    /* (a drive's root keeps its backslash) */
            cmd[k > 0 ? k : 0] = 0;
            if (k > 0) SetEnvironmentVariableA("REX_PROGDIR", cmd);
        }
    }
    if (!cpa) cpa = (CPA)GetProcAddress(GetModuleHandleA("kernel32.dll"), "CreateProcessA");
    if (!cpa) return code;
    wsprintfA(cmd, "\"%s\" %s \"%s\"", ldr, verb, arg);
    memset(&si, 0, sizeof si); si.cb = sizeof si;
    if (cpa(ldr, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
        /* as long as it takes: Firefox's 117 MB XUL.DLL takes six minutes on
         * NT 3.1 in the emulator, and going on without it means loading a file
         * this system cannot (measured: "ktmw32.dll could not be found") */
        DWORD st = 0; int w16 = win16_leave(&st);
        /* A program that computes in other threads meanwhile starves it on NT
         * 3.x: the program in front runs at 9, this one at 7 (see first_flags;
         * Minecraft 1.16 with SUNEC.DLL, 143 KB: over five minutes instead of
         * seconds).  Two more make them equal; a higher class would stop
         * everything else on the desktop for as long as it takes. */
        if (nt3x()) SetThreadPriority(pi.hThread, THREAD_PRIORITY_HIGHEST);
        WaitForSingleObject(pi.hProcess, INFINITE);
        if (w16) win16_back(st);
        GetExitCodeProcess(pi.hProcess, &code);
        CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    }
    return code;
}
static char g_inuse[8][MAX_PATH]; static int g_ninuse;
/* the file whose time says since when programs are prepared as they are now:
 * REXPREP.TXT beside REXLDR (see there), or REXLDR itself */
static void prep_file(const char *ldr, char *out)
{
    int n = lstrlenA(ldr);
    lstrcpyA(out, ldr);
    while (n > 0 && ldr[n - 1] != '\\') n--;
    if (n + 12 < MAX_PATH) lstrcpyA(out + n, "REXPREP.TXT");
    if (GetFileAttributesA(out) == 0xFFFFFFFFUL) lstrcpyA(out, ldr);
}
/* A file a program (an installer) has just written and now starts or loads:
 * to the disk with it first, see to_disk in src/loader/rexldr.c.  Only NT 3.x,
 * only what was written in the last two minutes, once for each file. */
#include "../common/rexfresh.h"
static void fresh_to_disk(const char *file)
{
    static int nt3 = -1; static char seen[8][MAX_PATH]; static int ns; WIN32_FIND_DATAA a; HANDLE h; SYSTEMTIME st; FILETIME ft; int i; DWORD hi;
    if (nt3 < 0) { DWORD v = GetVersion(); nt3 = !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) < 4; }
    if (!nt3) return;
    for (i = 0; i < 8; i++) if (!lstrcmpiA(seen[i], file)) return;
    h = FindFirstFileA(file, &a); if (h == INVALID_HANDLE_VALUE) return;
    FindClose(h);
    GetSystemTime(&st); if (!SystemTimeToFileTime(&st, &ft)) return;
    hi = ft.dwHighDateTime - a.ftLastWriteTime.dwHighDateTime;                        /* (one step: 429 seconds) */
    if (hi > 1 || (hi == 1 && ft.dwLowDateTime >= a.ftLastWriteTime.dwLowDateTime) || ft.dwLowDateTime - a.ftLastWriteTime.dwLowDateTime > 1200000000UL) return;
    if (lstrlenA(file) < MAX_PATH) { lstrcpyA(seen[ns & 7], file); ns++; }
    i = rexfr_to_disk(file);
    if (i) rexc_trace("the disk had something older than the cache", file, (DWORD)i, 0);
}
/* refused with error 193: a prepared file is right, NT's image of it may not
 * be (rexfresh.h).  Once for each file; 1: worth another try */
static int fresh_again(const char *file)
{
    static char seen[8][MAX_PATH]; static int ns; int i, r; DWORD e = GetLastError();
    if (e != ERROR_BAD_EXE_FORMAT || !file || !file[0] || lstrlenA(file) >= MAX_PATH || !follow_on() || (GetVersion() & 0x80000000UL)) return 0;
    for (i = 0; i < 8; i++) if (!lstrcmpiA(seen[i], file)) return 0;
    r = has_rex_sec(file) == 1;
    if (r) { lstrcpyA(seen[ns & 7], file); ns++; r = run_ldr("/FRESH", file) == 0; rexc_trace("REXLDR /FRESH", file, (DWORD)r, 0); }
    SetLastError(e);
    return r;
}
/* files of a folder that cannot be written, and their prepared copies (rexcd.h) */
static struct { char file[MAX_PATH], twin[MAX_PATH]; } g_cdt[16]; static int g_ncdt;
static void cd_note(const char *file, const char *ldr)
{
    char d[MAX_PATH], t[MAX_PATH]; int i, n;
    lstrcpyA(d, ldr); for (n = lstrlenA(d); n > 0 && d[n - 1] != '\\'; n--) ;
    d[n] = 0;
    if (!rexcd_dir(file, d, t)) return;
    lstrcatA(t, "\\"); lstrcatA(t, rex_basename(file));
    if (GetFileAttributesA(t) == 0xFFFFFFFFUL) return;
    for (i = 0; i < g_ncdt; i++) if (!lstrcmpiA(g_cdt[i].file, file)) break;
    if (i == 16) i = 15;
    lstrcpyA(g_cdt[i].file, file); lstrcpyA(g_cdt[i].twin, t); if (i == g_ncdt) g_ncdt++;
    rexc_trace("the prepared copy of a file on a CD", t, 0, 0);
}
static const char *cd_twin(const char *file)              /* NULL: it has none */
{
    int i; for (i = 0; i < g_ncdt; i++) if (!lstrcmpiA(g_cdt[i].file, file)) return g_cdt[i].twin;
    return NULL;
}
static void follow_prep_a(const char *file)
{
    char ldr[MAX_PATH], win[MAX_PATH];
    DWORD code, e = GetLastError();
    int n;
    if (!file || !file[0] || !follow_on()) return;
    if (!GetEnvironmentVariableA("REX_LDR", ldr, MAX_PATH)) return;
    {   /* RetroExtender's own files are never prepared (REXLDR: rex_runtime) */
        const char *bn = rex_basename(file);
        if (!lstrcmpiA(bn, "REX64.EXE") || !lstrcmpiA(bn, "REX64W.EXE") || rexl_own_exe(bn) || !lstrcmpiA(bn, "REXSHIM.DLL") || !lstrcmpiA(bn, "REXCORE.DLL") || !lstrcmpiA(bn, "REXUNI.DLL") || !lstrcmpiA(bn, "REXDX.DLL") || !lstrcmpiA(bn, "REXWRT.DLL")) return;
    }
    if (GetFileAttributesA(file) == 0xFFFFFFFFUL) return;
    fresh_to_disk(file); SetLastError(e);
    if (rexl_windows_file(file)) return;
    {   /* REXLDR found nothing to prepare in it before (<dir>\_REX\<name>.NOP,
         * newer than REXLDR itself): no need to start it again */
        char mark[MAX_PATH]; int k = lstrlenA(file);
        while (k > 0 && file[k - 1] != '\\') k--;
        if (k > 0 && lstrlenA(file) + 10 < MAX_PATH) {
            char b2[MAX_PATH]; WIN32_FIND_DATAA a; HANDLE h; static FILETIME lt; static int got;
            memcpy(b2, file, (size_t)k); lstrcpyA(b2 + k, "_REX\\"); lstrcatA(b2, file + k);
            rexl_mark83(b2, "NP", mark, MAX_PATH);
            /* (GetFileAttributesEx came with NT 4.0: asked for, it was never
             * there on NT 3.x and the marks were not looked at) */
            if (!got) { char rf[MAX_PATH]; prep_file(ldr, rf); h = FindFirstFileA(rf, &a); if (h != INVALID_HANDLE_VALUE) { FindClose(h); lt = a.ftLastWriteTime; got = 1; } }
            if (got && mark[0] && (h = FindFirstFileA(mark, &a)) != INVALID_HANDLE_VALUE) {
                FindClose(h);
                if (CompareFileTime(&a.ftLastWriteTime, &lt) >= 0) { SetLastError(e); return; }
            }
        }
    }
    code = run_ldr("/PREP", file);
    rexc_trace("REXLDR /PREP", file, code, 0);
    if (code == 5) cd_note(file, ldr);                    /* on a CD: its prepared copy is RetroExtender's (rexcd.h) */
    if (code == 4 && lstrlenA(file) + 14 < MAX_PATH) {    /* open elsewhere: its prepared copy is <dir>\_REX\INUSE\<name> */
        int i;
        for (i = 0; i < g_ninuse; i++) if (!lstrcmpiA(g_inuse[i], file)) break;
        if (i == g_ninuse && i < 8) { lstrcpyA(g_inuse[i], file); g_ninuse = i + 1; }
    }
    SetLastError(e);
}
/* A mixed .NET assembly (C++/CLI: IL and machine code in one file).  The
 * runtime opens it for its metadata, keeps it open and only then loads it -
 * too late to replace it, and a copy under another path is another assembly
 * to it (measured on NT 3.1: System.EnterpriseServices, System.Data - "DLL
 * initialization routine failed").  REXSHIM's CreateFile calls this when the
 * runtime opens one: it is prepared first, and the runtime reads the original
 * (same metadata, and the signature is still right).  1: out is its path. */
__declspec(dllexport) int WINAPI RexMixedImage(const char *file, int prepared, char *out)
{
    int k = lstrlenA(file);
    if (k + 6 >= MAX_PATH) return 0;
    if (prepared) {                                      /* by this RetroExtender, or by an older one? */
        char ld[MAX_PATH], sh[MAX_PATH]; WIN32_FIND_DATAA a, b; HANDLE h1, h2;
        ld[0] = 0; GetEnvironmentVariableA("REX_LDR", ld, MAX_PATH); prep_file(ld, sh);
        h1 = FindFirstFileA(file, &a); h2 = FindFirstFileA(sh, &b);
        if (h1 != INVALID_HANDLE_VALUE && h2 != INVALID_HANDLE_VALUE && CompareFileTime(&a.ftLastWriteTime, &b.ftLastWriteTime) < 0) prepared = 0;
        if (h1 != INVALID_HANDLE_VALUE) FindClose(h1);
        if (h2 != INVALID_HANDLE_VALUE) FindClose(h2);
    }
    if (!prepared) follow_prep_a(file);
    while (k > 0 && file[k - 1] != '\\') k--;
    memcpy(out, file, (size_t)k); lstrcpyA(out + k, "_REX\\"); lstrcatA(out, file + k);
    return GetFileAttributesA(out) != 0xFFFFFFFFUL;
}
/* the prepared copy of a DLL that could not be replaced (above); NULL: none */
static void path_add(const char *file);
static void alt_path(const char *dll);
static const char *inuse_of(const char *name, char *out)
{
    char f[MAX_PATH], *fp; int i, k;
    if ((!g_ninuse && !g_ncdt) || !name || !SearchPathA(NULL, name, ".dll", MAX_PATH, f, &fp)) return NULL;
    { const char *t = cd_twin(f); if (t) { lstrcpyA(out, t); path_add(f); alt_path(out); return out; } }
    for (i = 0; i < g_ninuse; i++) if (!lstrcmpiA(g_inuse[i], f)) break;
    if (i == g_ninuse) return NULL;
    for (k = lstrlenA(f); k > 0 && f[k - 1] != '\\'; k--) ;
    memcpy(out, f, (size_t)k); lstrcpyA(out + k, "_REX\\INUSE\\"); lstrcatA(out, f + k);
    if (GetFileAttributesA(out) == 0xFFFFFFFFUL) return NULL;
    path_add(f);                                         /* the DLLs beside the file itself */
    rexc_trace("the prepared copy of a file that is open", out, 0, 0);
    return out;
}
/* A DLL of RetroExtender's runtime (OLE32, RPCRT4, SHLWAPI, ...) lies beside
 * each program that needs it, where Windows has one in its system folder.  In
 * a process that begins in one folder and goes on in another - a program of
 * Visual C# 2008 being debugged finds the IDE's copy through PATH, the .NET
 * runtime loads the one beside itself - there were two, and COM in one knew
 * nothing of the apartments of the other.  The one that is loaded is meant.
 * PATH: a file; the answer is the loaded one's file, NULL: none. */
static int rt_name(const char *b)
{
    static char seen[64][16]; static signed char is[64]; static int n; char d[MAX_PATH], v[40]; int k, i;
    if (lstrlenA(b) > 15) return 0;
    for (i = 0; i < n; i++) if (!lstrcmpiA(seen[i], b)) return is[i];
    k = (int)GetEnvironmentVariableA("REX_LDR", d, MAX_PATH - 40); i = 0;
    if (k > 0 && k < MAX_PATH - 40) {
        while (k > 0 && d[k - 1] != '\\') k--;
        lstrcpyA(d + k, "ROSRT\\"); lstrcpyA(d + k + 6, b);
        i = GetFileAttributesA(d) != 0xFFFFFFFFUL;
        if (!i && (b[0] == 'R' || b[0] == 'r') && (b[1] == 'X' || b[1] == 'x')) {      /* RXCOMCTL.DLL, RXRPCRT4.DLL: where the system has one of the name */
            static const char *const f[] = { "COMCTL32.DLL", "RPCRT4.DLL", "OLE32.DLL", "OLEAUT32.DLL", "SHLWAPI.DLL", "MSVFW32.DLL", "OPENGL32.DLL", "GLU32.DLL", "AVIFIL32.DLL", "MSACM32.DLL", "MSVCRT.DLL", "RICHED20.DLL", "RICHED32.DLL", "IMAGEHLP.DLL", "OLEPRO32.DLL" };
            const char *c = b + 2; int j, l = 0;
            while (c[l] && c[l] != '.') l++;
            for (j = 0; j < (int)(sizeof f / sizeof f[0]) && !i; j++) i = l > 2 && !rexl_strnicmp(c, f[j], l);
        } else if (!i) { lstrcpyA(d + k + 6, "ROSRT.INI"); i = GetPrivateProfileStringA("file", b, "", v, sizeof v, d) > 0 || GetPrivateProfileStringA("from", b, "", v, sizeof v, d) > 0; }
    }
    if (n < 64) { lstrcpyA(seen[n], b); is[n] = (signed char)i; n++; }
    return i;
}
static int same_image(const char *path, HMODULE m)          /* the file is the module's: time stamp and size of the code */
{
    const BYTE *q = (const BYTE *)m + *(const DWORD *)((const BYTE *)m + 0x3C); BYTE d[1024]; DWORD got = 0, k; int r = 0;
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL); if (h == INVALID_HANDLE_VALUE) return 0;
    if (ReadFile(h, d, sizeof d, &got, NULL) && got > 0x40 && d[0] == 'M' && d[1] == 'Z' && (k = *(DWORD *)(d + 0x3C)) + 64 < got && !memcmp(d + k, "PE\0\0", 4))
        r = *(DWORD *)(d + k + 8) == *(const DWORD *)(q + 8) && *(DWORD *)(d + k + 28) == *(const DWORD *)(q + 28);
    CloseHandle(h); return r;
}
static const char *loaded_twin(const char *path, char *out)
{
    const char *b = rex_basename(path); HMODULE m; DWORD e = GetLastError(), k; const char *res = NULL;
    /* a DLL that lies beside the program under RX + six letters, because the system has one of its name (REXLDR's own_names): the
     * program's imports went to that one.  Asked for by its path (a COM server's, say), it would be there twice (measured: SHELL32.DLL
     * of Windows 2000's Explorer on NT 3.1). */
    if (!has_dir_a(path) || (b[0] == 'R' && b[1] == 'X')) m = NULL;
    else {
        char al[16]; int i; lstrcpyA(al, "RX"); for (i = 0; b[i] && b[i] != '.' && i < 6; i++) { al[2 + i] = b[i]; al[3 + i] = 0; } lstrcatA(al, ".DLL"); m = GetModuleHandleA(al);
        if (m && (k = GetModuleFileNameA(m, out, MAX_PATH)) > 0 && k < MAX_PATH && (int)(rex_basename(out) - out) == (int)(b - path) && !rexl_strnicmp(out, path, (int)(b - path)) && same_image(path, m)) { SetLastError(e); return out; }
    }
    if (!has_dir_a(path) || (m = GetModuleHandleA(b)) == NULL || !rt_name(b)) { SetLastError(e); return NULL; }
    k = GetModuleFileNameA(m, out, MAX_PATH);
    if (k && k < MAX_PATH && lstrcmpiA(out, path)) {
        if (same_image(path, m)) res = out;
        if (res) rexc_trace("RetroExtender's own, loaded already from another folder", out, 0, 0);
    }
    SetLastError(e);
    return res;
}
/* the program file a CreateProcess call will run: lpApplicationName, else
 * the first token of the command line, searched as CreateProcess does */
static int child_exe_a(LPCSTR app, LPCSTR cmd, char *out)
{
    char tok[MAX_PATH], lt[MAX_PATH * 2 + 8], *fp; int n = 0;
    if (app && app[0]) rex_strlcpy(tok, app, MAX_PATH);
    else if (cmd) {
        const char *p = cmd;
        while (*p == ' ' || *p == '\t') p++;
        if (*p == '"') { p++; while (*p && *p != '"' && n < MAX_PATH - 1) tok[n++] = *p++; }
        else if (bare_prog_a(p, lt) && lstrlenA(lt) < MAX_PATH) { lstrcpyA(tok, lt); n = lstrlenA(tok); }
        else while (*p && *p != ' ' && *p != '\t' && n < MAX_PATH - 1) tok[n++] = *p++;
        tok[n] = 0;
    } else return 0;
    if (!tok[0]) return 0;
    if (SearchPathA(NULL, tok, ".exe", MAX_PATH, out, &fp)) return 1;
    if (GetFullPathNameA(tok, MAX_PATH, out, &fp) != 0 && GetFileAttributesA(out) != 0xFFFFFFFFUL) return 1;
    {   /* a long name on NT 3.1's FAT drives (measured: WinRAR's installer starts
         * "uninstall.exe" in the current folder: nine letters) */
        char s[2048]; int k = lstrlenA(tok);
        for (n = k; n > 0 && tok[n - 1] != '\\' && tok[n - 1] != '/' && tok[n - 1] != '.'; n--) ;
        if ((n == 0 || tok[n - 1] != '.') && k + 5 < MAX_PATH) lstrcpyA(tok + k, ".exe");
        if (!lfn_a(tok, s) || lstrlenA(s) >= MAX_PATH || GetFileAttributesA(s) == 0xFFFFFFFFUL) return 0;
        lstrcpyA(out, s);
        return 1;
    }
}
/* a child that is this very program (a browser's processes): running, so
 * prepared; and up to date, or REXCORE would have sent the start through
 * REXLDR - no need to ask it for each of them */
static int own_child(const char *f)
{
    static char own[MAX_PATH];
    if (!own[0] && !GetModuleFileNameA(NULL, own, MAX_PATH)) return 0;
    return !lstrcmpiA(own, f) && has_rex_sec(f) == 1 && !older_rex(f);
}
/* ---- a child of the same program comes first while it starts --------------
 * Measured on NT 3.1 with Firefox 115 ESR: a content process was created while
 * the browser process kept the only processor busy with threads of its own; the
 * child's first instruction ran 8.4 s later.  Firefox gives a new process 10 s
 * to connect to its pipe (ProcessConnection in ipc_channel_win.cc), then closes
 * the pipe: "Your tab just crashed", or no add-ons.  NT 3.x runs the program in
 * front at a higher base priority (9 against 7, measured); newer systems give
 * it a longer time slice only, so a child is never left out there.
 * On NT 3.x such a child is therefore created in the high priority class.  It
 * goes back to the normal one as soon as it has opened a named pipe (REXSHIM
 * calls RexStarted), after 10 s at the latest.  An event named after the
 * program tells the child that the class was set here and not by a user. */
static LONG g_first;
static int first_name(char *o)
{
    char own[MAX_PATH]; DWORD h = 5381; int i;
    if (!GetModuleFileNameA(NULL, own, MAX_PATH)) return 0;
    for (i = 0; own[i]; i++) h = h * 33 + (BYTE)(own[i] >= 'a' && own[i] <= 'z' ? own[i] - 32 : own[i]);
    wsprintfA(o, "REXFIRST%08lX", h);
    return 1;
}
static DWORD first_flags(const char *f, DWORD flags)
{
    static HANDLE ev; char n[24];
    if (!nt3x() || (flags & (NORMAL_PRIORITY_CLASS | IDLE_PRIORITY_CLASS | HIGH_PRIORITY_CLASS | REALTIME_PRIORITY_CLASS |
                             0x4000 /* below normal */ | 0x8000 /* above normal */)) || !own_child(f)) return flags;
    if (!ev && first_name(n)) ev = CreateEventA(NULL, TRUE, FALSE, n);        /* there as long as this process is */
    return ev ? flags | HIGH_PRIORITY_CLASS : flags;
}
void WINAPI RexStarted(void)
{
    if (!g_first || !InterlockedExchange(&g_first, 0)) return;
    if (GetPriorityClass(GetCurrentProcess()) == HIGH_PRIORITY_CLASS)         /* else: the program has chosen one itself */
        SetPriorityClass(GetCurrentProcess(), NORMAL_PRIORITY_CLASS);
    rexc_trace("started: normal priority again", "", 0, 0);
}
static DWORD WINAPI first_limit(LPVOID p) { (void)p; Sleep(10000); RexStarted(); return 0; }
static void first_init(void)
{
    char n[24]; HANDLE e; DWORD id;
    if (!nt3x() || GetPriorityClass(GetCurrentProcess()) != HIGH_PRIORITY_CLASS || !first_name(n)) return;
    if (!(e = OpenEventA(SYNCHRONIZE, FALSE, n))) return;
    CloseHandle(e);
    g_first = 1;
    if ((e = CreateThread(NULL, 0, first_limit, NULL, 0, &id)) != NULL) CloseHandle(e);
    else RexStarted();
}
/* the beginning of a command line of any length: enough to find the program in it */
static void cmd_head(LPCWSTR cmd, char *c, int cap)
{
    int n = lstrlenW(cmd); if (n > (cap - 1) / 2) n = (cap - 1) / 2;
    n = n ? WideCharToMultiByte(CP_ACP, 0, cmd, n, c, cap - 1, NULL, NULL) : 0;
    c[n > 0 ? n : 0] = 0;
}
static DWORD follow_child_w(LPCWSTR app, LPCWSTR cmd, DWORD flags)
{
    char a[MAX_PATH], c[1024], f[MAX_PATH];
    if (!follow_on()) return flags;
    a[0] = c[0] = 0;
    if (app) WideCharToMultiByte(CP_ACP, 0, app, -1, a, MAX_PATH, NULL, NULL);
    if (cmd) cmd_head(cmd, c, sizeof c);
    if (!child_exe_a(app ? a : NULL, c, f)) return flags;
    if (!own_child(f)) follow_prep_a(f);
    return first_flags(f, flags);
}
/* a DLL that did not load: prepare it and say whether to try again */
static int follow_dll_a(LPCSTR name)
{
    char f[MAX_PATH], *fp; DWORD e = GetLastError();
    if (!follow_on() || !name) return 0;
    if (e != ERROR_PROC_NOT_FOUND && e != ERROR_MOD_NOT_FOUND && e != ERROR_DLL_INIT_FAILED &&
        e != ERROR_GEN_FAILURE /* a missing import, on Windows 95 (measured) */ &&
        e != ERROR_BAD_EXE_FORMAT && e != 1157 /* ERROR_DLL_NOT_FOUND */ && e != ERROR_INVALID_ORDINAL) return 0;
    if (!SearchPathA(NULL, name, ".dll", MAX_PATH, f, &fp)) return 0;
    follow_prep_a(f);
    SetLastError(e);
    return 1;
}
/* ChildArgs: when the child runs this same executable (the application name,
 * or the first token of the command line, names our own module file), a new
 * command line is built with the switches inserted right after the program
 * token - before any "--" that ends Chromium's switch list.  NULL = unchanged. */
static int same_path_w(LPCWSTR a, int na, LPCWSTR b)
{
    int i, nb = lstrlenW(b);
    WCHAR x, y;
    if (na != nb) {
        /* a bare or relative name: compare the file name part only when the
         * given token has no directory */
        for (i = 0; i < na; i++) if (a[i] == '\\' || a[i] == '/' || a[i] == ':') return 0;
        while (nb > 0 && b[nb - 1] != '\\') nb--;
        b += nb; nb = lstrlenW(b);
        if (na != nb && !(na + 4 == nb)) return 0;
        if (na + 4 == nb) nb = na;            /* "electron" vs "electron.exe" */
    }
    for (i = 0; i < na; i++) {
        x = a[i]; y = b[i];
        if (x >= 'a' && x <= 'z') x = (WCHAR)(x - 32);
        if (y >= 'a' && y <= 'z') y = (WCHAR)(y - 32);
        if (x == '/') x = '\\';
        if (x != y) return 0;
    }
    return 1;
}
/* Electron as Node.js: ELECTRON_RUN_AS_NODE in the environment the child gets.  Node.js ends itself for a switch it does
 * not know (measured: the Python language server of Visual Studio Code, "bad option: --ipc-connection-timeout=600"). */
static int run_as_node(DWORD flags, const void *env)
{
    static const char nm[] = "ELECTRON_RUN_AS_NODE="; char v[4]; int i;
    if (!env) return GetEnvironmentVariableA("ELECTRON_RUN_AS_NODE", v, sizeof v) != 0;
    if (flags & 0x400UL /* CREATE_UNICODE_ENVIRONMENT */) {
        const WCHAR *w = (const WCHAR *)env;
        for (; *w; w += lstrlenW(w) + 1) { for (i = 0; nm[i] && (w[i] == (BYTE)nm[i] || w[i] == (BYTE)(nm[i] + 32)); i++) ; if (!nm[i]) return w[i] != 0; }
    } else {
        const char *a = (const char *)env;
        for (; *a; a += lstrlenA(a) + 1) { for (i = 0; nm[i] && (a[i] == nm[i] || a[i] == (char)(nm[i] + 32)); i++) ; if (!nm[i]) return a[i] != 0; }
    }
    return 0;
}
static LPWSTR child_args_w(LPCWSTR app, LPCWSTR cmd, DWORD flags, const void *env)
{
    WCHAR self[MAX_PATH]; LPCWSTR t; int n, end, la, lc; LPWSTR out;
    if (!g_childargs[0] || !cmd || run_as_node(flags, env)) return NULL;
    {   /* crashpad's handler takes no switch it does not know and ends itself (Chrome 159: "invalid option") */
        static const WCHAR ch[] = L"--type=crashpad-handler"; int i, k;
        for (i = 0; cmd[i]; i++) { for (k = 0; ch[k] && cmd[i + k] == ch[k]; k++) ; if (!ch[k]) return NULL; }
    }
    if (!GetModuleFileNameW(NULL, self, MAX_PATH)) return NULL;
    if (cmd[0] == '"') { t = cmd + 1; for (n = 0; t[n] && t[n] != '"'; n++) ; end = n + 1 + (t[n] == '"'); }
    else { t = cmd; for (n = 0; t[n] && t[n] != ' ' && t[n] != '\t'; n++) ; end = n; }
    if (app ? !same_path_w(app, lstrlenW(app), self) : !same_path_w(t, n, self)) return NULL;
    la = lstrlenW(g_childargs); lc = lstrlenW(cmd);
    out = (LPWSTR)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)(lc + la + 2) * sizeof(WCHAR));
    if (!out) return NULL;
    memcpy(out, cmd, (SIZE_T)end * sizeof(WCHAR));
    out[end] = ' ';
    memcpy(out + end + 1, g_childargs, (SIZE_T)la * sizeof(WCHAR));
    memcpy(out + end + 1 + la, cmd + end, (SIZE_T)(lc - end + 1) * sizeof(WCHAR));
    return out;
}
/* ShellExecute(Ex) of a program: the program is prepared like a CreateProcess
 * child.  Measured: Mozilla's 7-Zip installer stub starts the setup.exe it
 * unpacked with ShellExecuteExW; on NT 3.1 that is REXSHIM's, whose
 * CreateProcess REXCORE does not see ("setup.exe is not a valid Windows NT
 * application").  The call itself then goes to the system's SHELL32, or to
 * REXSHIM where SHELL32 lacks it. */
typedef struct { DWORD cb, mask; HWND hwnd; LPCWSTR verb, file, params, dir; } REX_SEIW;
typedef struct { DWORD cb, mask; HWND hwnd; LPCSTR verb, file, params, dir; } REX_SEIA;
typedef struct { REX_SEIW w; int show; HINSTANCE inst; void *idl; LPCWSTR cls; HKEY key; DWORD hot; HANDLE icon, proc; } REX_SEIWX;       /* SHELLEXECUTEINFO */
typedef struct { REX_SEIA a; int show; HINSTANCE inst; void *idl; LPCSTR cls; HKEY key; DWORD hot; HANDLE icon, proc; } REX_SEIAX;
static int has_dir_a(LPCSTR p);
/* ---- x64 programs on a 32-bit Windows (REX64\\, docs/REX64.md) ----------
 * A program here starts one: the system would say "not a valid Windows NT
 * application".  REX64.EXE (REX64W.EXE for a program with windows) runs it. */
static int is_x64(const char *f)                         /* its subsystem, 0: no x64 program, or this system needs no help with it */
{
#ifdef _WIN64
    (void)f; return 0;
#else
    BYTE b[0x400]; DWORD n = 0, o; int r = 0; HANDLE h; static int wow = -1;
    h = CreateFileA(f, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    if (ReadFile(h, b, 0x40, &n, NULL) && n == 0x40 && *(WORD *)b == 0x5A4D && (o = *(DWORD *)(b + 0x3C)) < 0x10000000UL && SetFilePointer(h, (LONG)o, NULL, FILE_BEGIN) == o &&
        ReadFile(h, b, 0x60, &n, NULL) && n == 0x60 && *(DWORD *)b == 0x4550 && *(WORD *)(b + 4) == 0x8664 && !(*(WORD *)(b + 22) & 0x2000)) r = *(WORD *)(b + 24 + 68);
    CloseHandle(h);
    if (r && wow < 0) {
        typedef BOOL (WINAPI *W)(HANDLE, BOOL *); BOOL on = FALSE; W w = (W)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "IsWow64Process");
        wow = w && w(GetCurrentProcess(), &on) && on;
    }
    return wow > 0 ? 0 : r;
#endif
}
static int rex64_exe(int sub, char *out)                 /* what runs it; out: MAX_PATH */
{
    int k = (int)GetEnvironmentVariableA("REX_LDR", out, MAX_PATH - 20);
    if (k <= 0 || k >= MAX_PATH - 20) return 0;
    while (k > 0 && out[k - 1] != '\\') k--;
    lstrcpyA(out + k, sub == 3 ? "REX64\\REX64.EXE" : "REX64\\REX64W.EXE");
    return GetFileAttributesA(out) != 0xFFFFFFFFUL;
}
/* the arguments of a command line, behind the program's name */
static LPCWSTR behind_name(LPCWSTR p)
{
    char c[1024], f[MAX_PATH * 2 + 8]; int k;
    while (*p == ' ' || *p == '\t') p++;
    if (*p == '"') { p++; while (*p && *p != '"') p++; return *p ? p + 1 : p; }
    cmd_head(p, c, sizeof c);
    if ((k = bare_prog_a(c, f)) > 0) {                   /* (a path with blanks and no quotation marks: K bytes of the code page) */
        c[k] = 0; k = MultiByteToWideChar(CP_ACP, 0, c, -1, NULL, 0) - 1; return p + (k > 0 ? k : 0);
    }
    while (*p && *p != ' ' && *p != '\t') p++;
    return p;
}
static LPWSTR x64_line(LPCWSTR app, LPCWSTR cmd)          /* the command line that runs it (process heap), NULL: something else */
{
    char a[MAX_PATH], c[1024], f[MAX_PATH], x[MAX_PATH]; int sub; LPWSTR r; LPCWSTR rest; DWORD e = GetLastError();
    if (!follow_on()) return NULL;
    a[0] = c[0] = 0;
    if (app) WideCharToMultiByte(CP_ACP, 0, app, -1, a, MAX_PATH, NULL, NULL);
    if (cmd) cmd_head(cmd, c, sizeof c);
    r = NULL;
    if (child_exe_a(app ? a : NULL, c, f) && (sub = is_x64(f)) != 0 && rex64_exe(sub, x)) {
        rest = cmd ? behind_name(cmd) : L"";
        r = (LPWSTR)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)(lstrlenW(rest) + 2 * MAX_PATH + 16) * sizeof(WCHAR));
        if (r) {
            int n; r[0] = '"'; n = 1 + MultiByteToWideChar(CP_ACP, 0, x, -1, r + 1, MAX_PATH) - 1;
            lstrcpyW(r + n, L"\" \""); n += 3; n += MultiByteToWideChar(CP_ACP, 0, f, -1, r + n, MAX_PATH) - 1;
            lstrcpyW(r + n, L"\""); lstrcatW(r, rest);
            rexc_trace("CreateProcess: an x64 program, by REX64", f, (DWORD)sub, 0);
        }
    }
    SetLastError(e);
    return r;
}
/* CMD.EXE of Windows NT 3.x knows no FOR /L, IF ... NEQ, RMDIR /S, %~dp0 or CALL :label: scripts of
 * today do nothing there or worse (the updater of Google Chrome removes itself with one, npm starts everything through
 * them); 95, 98 and ME have no CMD.EXE at all.  A program that starts it gets RetroExtender's instead, CMD\RXCMD.EXE
 * (Wine's, tools/mkwine.sh prog_cmd), and so does one that starts a .CMD or .BAT file by itself.  It knows the long names,
 * so the command line stays as it is.  CMD.EXE of NT 4.0 lacks less: only a script with something it does not know goes that
 * way there (newer_script).  REX_CMD=0: the system's.  NULL: something else; else from the process heap */
/* Windows NT 4.0: is it a batch file, by itself or behind CMD /C, that its CMD.EXE does not know all of (rexbat.h)? */
static int newer_script(LPCWSTR app, LPCWSTR cmd)
{
    char a[MAX_PATH], c[1024], f[MAX_PATH]; int n, i; LPCWSTR p; DWORD e = GetLastError(); int r = 0;
    a[0] = c[0] = 0;
    if (app) WideCharToMultiByte(CP_ACP, 0, app, -1, a, MAX_PATH, NULL, NULL);
    if (cmd) cmd_head(cmd, c, sizeof c);
    if (child_exe_a(app ? a : NULL, c, f) && (n = lstrlenA(f)) > 4) {
        if (!lstrcmpiA(f + n - 4, ".cmd") || !lstrcmpiA(f + n - 4, ".bat")) r = bat_newer(f);
        else if (cmd && n > 8 && !lstrcmpiA(f + n - 8, "\\cmd.exe")) {
            for (p = behind_name(cmd); *p == ' ' || *p == '\t'; p++) ;
            while (*p == '/' && p[1] && (p[1] | 32) != 'c' && (p[1] | 32) != 'k') { p += 2; while (*p && *p != ' ' && *p != '\t' && *p != '/') p++; while (*p == ' ' || *p == '\t') p++; }
            if (*p == '/' && p[1]) {
                p += 2; while (*p == ' ' || *p == '\t') p++;
                while (*p == '"' && p[1] == '"') p++;                 /* cmd /c ""file" arguments" */
                i = WideCharToMultiByte(CP_ACP, 0, p, -1, c, sizeof c, NULL, NULL); if (!i) c[0] = 0;
                if (c[0] && child_exe_a(NULL, c, f) && (n = lstrlenA(f)) > 4 && (!lstrcmpiA(f + n - 4, ".cmd") || !lstrcmpiA(f + n - 4, ".bat"))) r = bat_newer(f);
            }
        }
    }
    SetLastError(e);
    return r;
}
static LPWSTR shell_line(LPCWSTR app, LPCWSTR cmd)
{
    DWORD v = GetVersion(), e = GetLastError(); WCHAR n[MAX_PATH], w[MAX_PATH]; char x[MAX_PATH], o[8]; LPCWSTR p, rest; LPWSTR r; int i = 0, k, kind = 0, w9 = (v & 0x80000000UL) != 0;
    if ((!w9 && LOBYTE(LOWORD(v)) > 4) || !follow_on()) return NULL;
    if (!w9 && LOBYTE(LOWORD(v)) == 4 && !newer_script(app, cmd)) return NULL;       /* NT 4.0: only what its own does not know */
    p = app ? app : cmd; if (!p) return NULL;
    if (app) while (*p && i < MAX_PATH - 1) n[i++] = *p++;
    else {
        while (*p == ' ' || *p == '\t') p++;
        if (*p == '"') { p++; while (*p && *p != '"' && i < MAX_PATH - 1) n[i++] = *p++; }
        else while (*p && *p != ' ' && *p != '\t' && i < MAX_PATH - 1) n[i++] = *p++;
    }
    n[i] = 0;
    for (k = i; k > 0 && n[k - 1] != '\\' && n[k - 1] != '/' && n[k - 1] != ':'; k--) ;
    if (!lstrcmpiW(n + k, L"cmd") || !lstrcmpiW(n + k, L"cmd.exe")) {
        UINT d;
        n[k] = 0; kind = 1;
        if (k > 1) {                                       /* the system's only: a program may bring one of its own */
            d = w9 ? 0 : GetSystemDirectoryW(w, MAX_PATH);
            if (!w9 && (!d || (int)d != k - 1 || (n[k - 1] = 0, lstrcmpiW(w, n)))) return NULL;
            if (w9) { WideCharToMultiByte(CP_ACP, 0, app ? app : n, -1, x, MAX_PATH, NULL, NULL); if (app && GetFileAttributesA(x) != 0xFFFFFFFFUL) return NULL; }
        }
    } else if (i > 4 && (!lstrcmpiW(n + i - 4, L".cmd") || (!w9 && !lstrcmpiW(n + i - 4, L".bat")))) kind = 2;
    if (!kind) return NULL;
    if (GetEnvironmentVariableA("REX_CMD", o, sizeof o) == 1 && o[0] == '0') { SetLastError(e); return NULL; }
    k = (int)GetEnvironmentVariableA("REX_LDR", x, MAX_PATH - 20);
    if (k <= 0 || k >= MAX_PATH - 20) return NULL;
    while (k > 0 && x[k - 1] != '\\') k--;
    lstrcpyA(x + k, "CMD\\RXCMD.EXE");
    if (GetFileAttributesA(x) == 0xFFFFFFFFUL) { SetLastError(e); return NULL; }
    rest = kind == 2 && !app ? cmd : cmd ? behind_name(cmd) : L"";
    r = (LPWSTR)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)(lstrlenW(rest) + (app ? lstrlenW(app) : 0) + MAX_PATH + 24) * sizeof(WCHAR));
    if (r) {
        r[0] = '"'; k = MultiByteToWideChar(CP_ACP, 0, x, -1, r + 1, MAX_PATH); lstrcpyW(r + k, kind == 2 ? L"\" /c \"" : L"\"");
        if (kind == 2 && app) { lstrcatW(r, L"\""); lstrcatW(r, app); lstrcatW(r, L"\""); }       /* (the first word of the line is only what it is called) */
        lstrcatW(r, rest); if (kind == 2) lstrcatW(r, L"\"");
        rexc_trace("CreateProcess: a command interpreter that knows today's scripts", x, (DWORD)kind, 0);
    }
    SetLastError(e);
    return r;
}
static int verb_runs_a(LPCSTR v) { return !v || !v[0] || !lstrcmpiA(v, "open") || !lstrcmpiA(v, "runas"); }
static int verb_runs_w(LPCWSTR v) { return !v || !v[0] || !lstrcmpiW(v, L"open") || !lstrcmpiW(v, L"runas"); }
static char g_sh64[MAX_PATH], g_sh64x[MAX_PATH];         /* the x64 program that ShellExecute is to start, and what runs it */
static char g_shcd[MAX_PATH];                             /* the copy of the program on a CD that ShellExecute is to start (shl_a, shl_w) */
/* an address ("https://...", "mailto:..."), no file: a scheme of more than one letter.  (On NT 3.1's FAT it was made a
 * short file name, and no program was found for that.) */
static int address_a(LPCSTR s)
{
    int i;
    if (!s || !((s[0] | 32) >= 'a' && (s[0] | 32) <= 'z')) return 0;
    for (i = 1; (s[i] >= '0' && s[i] <= '9') || ((s[i] | 32) >= 'a' && (s[i] | 32) <= 'z') || s[i] == '+' || s[i] == '-' || s[i] == '.'; i++) ;
    return s[i] == ':' && i > 1 && i < 40;
}
static void follow_shell_a(LPCSTR verb, LPCSTR file, LPCSTR dir)
{
    char full[MAX_PATH], f[MAX_PATH]; int n;
    g_shcd[0] = g_sh64[0] = 0;
    if (!follow_on() || !file || !file[0] || !verb_runs_a(verb) || address_a(file)) return;
    if (dir && dir[0] && !has_dir_a(file) && (n = lstrlenA(dir)) + lstrlenA(file) + 2 < MAX_PATH) {
        lstrcpyA(full, dir);
        if (full[n - 1] != '\\') lstrcatA(full, "\\");
        lstrcatA(full, file);
        if (GetFileAttributesA(full) != 0xFFFFFFFFUL || child_exe_a(full, NULL, f)) file = full;
    }
    if (child_exe_a(file, NULL, f)) {
        if ((n = is_x64(f)) != 0 && rex64_exe(n, g_sh64x)) { lstrcpyA(g_sh64, f); return; }
        n = lstrlenA(f);
        if (n > 4 && (!lstrcmpiA(f + n - 4, ".exe") || !lstrcmpiA(f + n - 4, ".com"))) { const char *t; follow_prep_a(f); t = cd_twin(f); if (t) lstrcpyA(g_shcd, t); }
    }
}
static void follow_shell_w(LPCWSTR verb, LPCWSTR file, LPCWSTR dir)
{
    char v[32], fl[MAX_PATH], d[MAX_PATH];
    if (!follow_on() || !file) return;
    v[0] = fl[0] = d[0] = 0;
    if (verb) WideCharToMultiByte(CP_ACP, 0, verb, -1, v, sizeof v, NULL, NULL);
    WideCharToMultiByte(CP_ACP, 0, file, -1, fl, MAX_PATH, NULL, NULL);
    if (dir) WideCharToMultiByte(CP_ACP, 0, dir, -1, d, MAX_PATH, NULL, NULL);
    v[sizeof v - 1] = 0;
    follow_shell_a(verb ? v : NULL, fl, d);
}
static FARPROC shell_real(const char *name)
{
    HMODULE s = GetModuleHandleA("SHELL32.DLL"); FARPROC f; int n = lstrlenA(name);
    if (!s) s = LoadLibraryA("SHELL32.DLL");
    if ((GetVersion() & 0x80000000UL) && n && name[n - 1] == 'W' && p_GetProcAddress) {
        /* Windows 9x: a stub that gives 0 (measured on Windows 95:
         * ShellExecuteW - no web address and no document opened), or missing */
        if (g_uni == NULL) g_uni = LoadLibraryA("REXUNI.DLL");
        if (g_uni && (f = p_GetProcAddress(g_uni, name)) != NULL) return f;
    }
    f = (s && p_GetProcAddress) ? p_GetProcAddress(s, name) : NULL;
    if (f && !(GetVersion() & 0x80000000UL)) {          /* NT 3.5x: SHELL32's stub of the function */
        const BYTE *c = (const BYTE *)f;
        if (c[0] == 0x6A && c[1] == 0x03 && c[2] == 0x6A && c[3] == 0x78 && c[4] == 0xFF && c[5] == 0x15) f = NULL;
    }
    if (!f) {
        if (g_shim == NULL) g_shim = LoadLibraryA("REXSHIM.DLL");
        if (g_shim) f = p_GetProcAddress(g_shim, name);
    }
    return f;
}
/* "runas" (Vista's UAC elevation; Windows 2000's Run As dialog) on a system
 * that has neither: the program is opened with the user's own rights.
 * Measured: ImDisk Toolkit's RamDiskUI, told Windows 7 by the compatibility
 * mode, restarts itself with ShellExecute "runas" and quits - on NT 3.1
 * nothing came up at all. */
static int norunas(void)
{
    DWORD v = GetVersion();
    return (v & 0x80000000UL) || LOBYTE(LOWORD(v)) < 5;
}
/* the file, its folder and what a system program gets, in short form on NT
 * 3.1's FAT drives: SHELL32 knows no long names (measured: IrfanView's setup
 * could not start "C:\Program Files\IrfanView\i_view32.exe", error 123) */
typedef struct { char f[MAX_PATH * 2], d[MAX_PATH * 2], p[2048]; } SHL_A;
typedef struct { WCHAR f[MAX_PATH * 2], d[MAX_PATH * 2], p[2048]; } SHL_W;
static void shl_a(SHL_A *b, LPCSTR *file, LPCSTR *dir, LPCSTR *params)
{
    LPCSTR prog = *file;
    if (g_sh64[0] && *params && lstrlenA(*params) >= 1700) g_sh64[0] = 0;      /* (longer than this has room for: the system says it cannot) */
    if (g_sh64[0]) {                                     /* "<REX>\\REX64\\REX64W.EXE" "program" arguments */
        lstrcpyA(b->f, g_sh64x); wsprintfA(b->p, "\"%s\"", g_sh64); if (*params) { lstrcatA(b->p, " "); lstrcatA(b->p, *params); }
        *file = b->f; *params = b->p; g_sh64[0] = 0; if (*dir && lfn_a(*dir, b->d)) *dir = b->d;
        return;
    }
    if (g_shcd[0]) { lstrcpyA(b->f, g_shcd); *file = b->f; g_shcd[0] = 0; if (*params && lfn_args_a(prog, *params, b->p, sizeof b->p)) *params = b->p; return; }
    if (*params && lfn_args_a(prog, *params, b->p, sizeof b->p)) *params = b->p;
    if (*file && !address_a(*file) && lfn_a(*file, b->f)) *file = b->f;
    if (*dir && lfn_a(*dir, b->d)) *dir = b->d;
}
static void shl_w(SHL_W *b, LPCWSTR *file, LPCWSTR *dir, LPCWSTR *params)
{
    SHL_A *a; char f[MAX_PATH * 2], d[MAX_PATH * 2], *p; LPCSTR pf = NULL, pd = NULL, pp = NULL; DWORD v = GetVersion();
    if (g_shcd[0] && MultiByteToWideChar(CP_ACP, 0, g_shcd, -1, b->f, MAX_PATH * 2)) { *file = b->f; g_shcd[0] = 0; return; }
    if (!g_sh64[0] && ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3 || HIBYTE(LOWORD(v)) >= 50)) return;
    a = (SHL_A *)HeapAlloc(GetProcessHeap(), 0, sizeof *a); p = (char *)HeapAlloc(GetProcessHeap(), 0, 4096);
    if (a && p) {
        if (*file && WideCharToMultiByte(CP_ACP, 0, *file, -1, f, sizeof f, NULL, NULL)) pf = f;
        if (*dir && WideCharToMultiByte(CP_ACP, 0, *dir, -1, d, sizeof d, NULL, NULL)) pd = d;
        if (*params && WideCharToMultiByte(CP_ACP, 0, *params, -1, p, 4096, NULL, NULL)) pp = p;
        shl_a(a, &pf, &pd, &pp);
        if (pf == a->f && MultiByteToWideChar(CP_ACP, 0, a->f, -1, b->f, MAX_PATH * 2)) *file = b->f;
        if (pd == a->d && MultiByteToWideChar(CP_ACP, 0, a->d, -1, b->d, MAX_PATH * 2)) *dir = b->d;
        if (pp == a->p && MultiByteToWideChar(CP_ACP, 0, a->p, -1, b->p, 2048)) *params = b->p;
    }
    if (a) HeapFree(GetProcessHeap(), 0, a);
    if (p) HeapFree(GetProcessHeap(), 0, p);
}
/* An address ("https://...") or a file the system's SHELL32 has no program for:
 * NT 3.x's knows no addresses, and nothing of the user's own classes and
 * default programs.  REXSHIM names the command (shimapi192.c); it is started
 * here, so the program is prepared like every other. */
/* cls: the class that the caller names (SEE_MASK_CLASSNAME), or NULL */
static int open_class(LPCSTR cls, LPCSTR verb, LPCSTR file, LPCSTR dir, INT show, HANDLE *proc)
{
    typedef int (WINAPI *P)(LPCSTR, LPSTR, int); typedef int (WINAPI *PC)(LPCSTR, LPCSTR, LPSTR, int);
    static P cmdof; static PC clsof; char *c; STARTUPINFOA si; PROCESS_INFORMATION pi; int r = 0;
    if (!file || !file[0] || !verb_runs_a(verb) || !rexl_pre2k()) return 0;
    if (!cmdof) { if (g_shim == NULL) g_shim = LoadLibraryA("REXSHIM.DLL"); if (g_shim) { cmdof = (P)p_GetProcAddress(g_shim, "RexOpenCommand"); clsof = (PC)p_GetProcAddress(g_shim, "RexClassCommand"); } }
    if (!cmdof || !(c = (char *)HeapAlloc(GetProcessHeap(), 0, 4096))) return 0;
    if (cls ? clsof && clsof(cls, file, c, 4096) : cmdof(file, c, 4096)) {
        memset(&si, 0, sizeof si); si.cb = sizeof si; si.dwFlags = STARTF_USESHOWWINDOW; si.wShowWindow = (WORD)show;
        if (rexc_CreateProcessA(NULL, c, NULL, NULL, FALSE, 0, NULL, dir && dir[0] ? dir : NULL, &si, &pi)) {
            r = 1; CloseHandle(pi.hThread);
            if (proc) *proc = pi.hProcess; else CloseHandle(pi.hProcess);
        }
    }
    HeapFree(GetProcessHeap(), 0, c);
    return r;
}
static int open_class_w(LPCWSTR cls, LPCWSTR verb, LPCWSTR file, LPCWSTR dir, INT show, HANDLE *proc)
{
    char v[32], d[MAX_PATH], n[300], *f; int r = 0;
    if (!file || !file[0]) return 0;
    v[0] = d[0] = 0;
    if (verb) { WideCharToMultiByte(CP_ACP, 0, verb, -1, v, sizeof v, NULL, NULL); v[sizeof v - 1] = 0; }
    if (dir) { WideCharToMultiByte(CP_ACP, 0, dir, -1, d, sizeof d, NULL, NULL); d[sizeof d - 1] = 0; }
    f = (char *)HeapAlloc(GetProcessHeap(), 0, 2600);
    if (cls && !WideCharToMultiByte(CP_ACP, 0, cls, -1, n, sizeof n, NULL, NULL)) n[0] = 0;
    if (f && WideCharToMultiByte(CP_ACP, 0, file, -1, f, 2600, NULL, NULL)) r = open_class(cls ? n : NULL, v, f, d, show, proc);
    if (f) HeapFree(GetProcessHeap(), 0, f);
    return r;
}
/* ShellExecuteEx failed: the same for its structure */
static BOOL open_ex(LPCSTR ca, LPCWSTR cw, DWORD mask, INT show, HINSTANCE *inst, HANDLE *proc, LPCSTR va, LPCSTR fa, LPCSTR da, LPCWSTR vw, LPCWSTR fw, LPCWSTR dw)
{
    DWORD le = GetLastError(); HANDLE p = NULL;
    if (!(fw ? open_class_w(cw, vw, fw, dw, show, mask & 0x40 ? &p : NULL) : open_class(ca, va, fa, da, show, mask & 0x40 ? &p : NULL))) { SetLastError(le); return FALSE; }
    *inst = (HINSTANCE)(ULONG_PTR)42;
    if (mask & 0x40) *proc = p;
    return TRUE;
}
/* SEE_MASK_CLASSNAME: NT 3.x has no ShellExecuteEx, and REXSHIM's asks ShellExecute, which takes no class */
#define NAMED(m, x) (((m) & 3) == 1 && (x)->cls && (x)->cls[0])
/* A document that is not there.  Windows 95 and later look for the file before they start the program registered for it, and answer 2 or 3;
 * NT 3.x starts it with the name of nothing and says all went well (probe shexerr.c: Notepad for "NOTHERE.TXT").  Programs (.exe ...) are looked
 * for by the system itself; addresses, class names and item lists are no files.  0: it is there, or that cannot be said */
static DWORD gone_a(LPCSTR file, LPCSTR dir)
{
    char f[MAX_PATH], t[MAX_PATH * 2 + 2], l[MAX_PATH * 2]; const char *x = NULL, *q; char *w; int n, i, slash = 0; DWORD e;
    static const char *const run[] = { ".exe", ".com", ".bat", ".cmd", ".pif" };
    if (!nt3x() || !file || address_a(file)) return 0;
    if (*file == '"') file++;
    n = lstrlenA(file); if (n >= MAX_PATH) return 0;
    lstrcpyA(f, file); while (n && (f[n - 1] == ' ' || f[n - 1] == '"')) f[--n] = 0;
    for (q = f; *q; q++) { if (*q == '\\' || *q == '/') { x = NULL; slash = 1; } else if (*q == '.') x = q; else if (*q == '"' || *q == '*' || *q == '?' || *q == '%' || (*q == '@' && !slash)) return 0; }
    if (!x || !x[1] || f[0] == ':' || !_strnicmp(f, "www.", 4) || !_strnicmp(f, "shell:", 6)) return 0;
    for (i = 0; i < 5; i++) if (!lstrcmpiA(x, run[i])) return 0;
    if (GetFileAttributesA(lfn_a(f, l) ? l : f) != 0xFFFFFFFFUL) return 0;
    if ((e = GetLastError()) != ERROR_FILE_NOT_FOUND && e != ERROR_PATH_NOT_FOUND) return 0;
    if (f[1] != ':' && f[0] != '\\' && f[0] != '/') {
        if (dir && *dir && lstrlenA(dir) < MAX_PATH - 1) {
            lstrcpyA(t, dir); i = lstrlenA(t); if (t[i - 1] != '\\' && t[i - 1] != '/') lstrcatA(t, "\\"); lstrcatA(t, f);
            if (GetFileAttributesA(lfn_a(t, l) ? l : t) != 0xFFFFFFFFUL) return 0;
        }
        if (SearchPathA(NULL, f, NULL, sizeof t, t, &w)) return 0;
    }
    rexc_trace("ShellExecute: the document is not there", f, e, 0);
    return e;
}
static DWORD gone_w(LPCWSTR file, LPCWSTR dir)
{
    char f[MAX_PATH], d[MAX_PATH]; BOOL u = FALSE; d[0] = 0;
    if (!nt3x() || !file || lstrlenW(file) >= MAX_PATH / 2 || !WideCharToMultiByte(CP_ACP, 0, file, -1, f, MAX_PATH, NULL, &u) || u) return 0;      /* (letters the code page has not: not said) */
    if (dir && !WideCharToMultiByte(CP_ACP, 0, dir, -1, d, MAX_PATH, NULL, NULL)) d[0] = 0;
    return gone_a(f, d);
}
BOOL WINAPI rexc_ShellExecuteExW(REX_SEIW *e)
{
    typedef BOOL (WINAPI *P)(REX_SEIW *);
    static P real; if (!real) real = (P)shell_real("ShellExecuteExW");
    if (e && e->cb >= sizeof *e && e->verb && !lstrcmpiW(e->verb, L"runas") && norunas()) e->verb = NULL;
    if (e && e->cb >= sizeof *e) follow_shell_w(e->verb, e->file, e->dir);
    if (!real) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
    if (e && e->cb >= sizeof *e) {
        SHL_W *b = (SHL_W *)HeapAlloc(GetProcessHeap(), 0, sizeof *b);
        if (b) {
            LPCWSTR f = e->file, d = e->dir, p = e->params; BOOL r;
            shl_w(b, &e->file, &e->dir, &e->params);
            {   REX_SEIWX *x = e->cb >= sizeof(REX_SEIWX) ? (REX_SEIWX *)e : NULL; int named = x && NAMED(e->mask, x); DWORD no = e->mask & 4 /* SEE_MASK_IDLIST */ || named ? 0 : gone_w(f, d);
                if (no) { SetLastError(no); if (x) x->inst = (HINSTANCE)(ULONG_PTR)no; r = FALSE; x = NULL; }
                else if (named && nt3x() && verb_runs_w(e->verb)) { SetLastError(ERROR_NO_ASSOCIATION); x->inst = (HINSTANCE)(ULONG_PTR)31; r = FALSE; } else r = real(e);
                if (!r && x) r = open_ex(NULL, named ? x->cls : NULL, e->mask, x->show, &x->inst, &x->proc, NULL, NULL, NULL, e->verb, e->file, e->dir);
            }
            e->file = f; e->dir = d; e->params = p;
            { DWORD le = GetLastError(); HeapFree(GetProcessHeap(), 0, b); SetLastError(le); }
            return r;
        }
    }
    return real(e);
}
BOOL WINAPI rexc_ShellExecuteExA(REX_SEIA *e)
{
    typedef BOOL (WINAPI *P)(REX_SEIA *);
    static P real; if (!real) real = (P)shell_real("ShellExecuteExA");
    if (e && e->cb >= sizeof *e && e->verb && !lstrcmpiA(e->verb, "runas") && norunas()) e->verb = NULL;
    if (e && e->cb >= sizeof *e) follow_shell_a(e->verb, e->file, e->dir);
    if (!real) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
    if (e && e->cb >= sizeof *e) {
        SHL_A *b = (SHL_A *)HeapAlloc(GetProcessHeap(), 0, sizeof *b);
        if (b) {
            LPCSTR f = e->file, d = e->dir, p = e->params; BOOL r;
            shl_a(b, &e->file, &e->dir, &e->params);
            {   REX_SEIAX *x = e->cb >= sizeof(REX_SEIAX) ? (REX_SEIAX *)e : NULL; int named = x && NAMED(e->mask, x); DWORD no = e->mask & 4 /* SEE_MASK_IDLIST */ || named ? 0 : gone_a(f, d);
                if (no) { SetLastError(no); if (x) x->inst = (HINSTANCE)(ULONG_PTR)no; r = FALSE; x = NULL; }
                else if (named && nt3x() && verb_runs_a(e->verb)) { SetLastError(ERROR_NO_ASSOCIATION); x->inst = (HINSTANCE)(ULONG_PTR)31; r = FALSE; } else r = real(e);
                if (!r && x) r = open_ex(named ? x->cls : NULL, NULL, e->mask, x->show, &x->inst, &x->proc, e->verb, e->file, e->dir, NULL, NULL, NULL);
            }
            e->file = f; e->dir = d; e->params = p;
            { DWORD le = GetLastError(); HeapFree(GetProcessHeap(), 0, b); SetLastError(le); }
            return r;
        }
    }
    return real(e);
}
HINSTANCE WINAPI rexc_ShellExecuteW(HWND h, LPCWSTR verb, LPCWSTR file, LPCWSTR params, LPCWSTR dir, INT show)
{
    typedef HINSTANCE (WINAPI *P)(HWND, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR, INT);
    static P real; if (!real) real = (P)shell_real("ShellExecuteW");
    if (verb && !lstrcmpiW(verb, L"runas") && norunas()) verb = NULL;
    follow_shell_w(verb, file, dir);
    if (!real) return (HINSTANCE)(ULONG_PTR)31 /* SE_ERR_NOASSOC */;
    {
        SHL_W *b = (SHL_W *)HeapAlloc(GetProcessHeap(), 0, sizeof *b); LPCWSTR f0 = file; HINSTANCE r;
        { DWORD no = gone_w(file, dir); if (no) { if (b) HeapFree(GetProcessHeap(), 0, b); SetLastError(no); return (HINSTANCE)(ULONG_PTR)no; } }
        if (b) shl_w(b, &file, &dir, &params);
        r = real(h, verb, file, params, dir, show);
        if ((INT_PTR)r <= 32) { DWORD le = GetLastError(); if (open_class_w(NULL, verb, file, dir, show, NULL)) r = (HINSTANCE)(ULONG_PTR)42; else SetLastError(le); }
        file = f0;
        if (b) { DWORD le = GetLastError(); HeapFree(GetProcessHeap(), 0, b); SetLastError(le); }
        if ((INT_PTR)r <= 32) {
            char a[MAX_PATH]; a[0] = 0;
            if (file) WideCharToMultiByte(CP_ACP, 0, file, -1, a, MAX_PATH, NULL, NULL);
            rexc_trace("ShellExecuteW failed", a, (DWORD)(INT_PTR)r, GetLastError());
        }
        return r;
    }
}
HINSTANCE WINAPI rexc_ShellExecuteA(HWND h, LPCSTR verb, LPCSTR file, LPCSTR params, LPCSTR dir, INT show)
{
    typedef HINSTANCE (WINAPI *P)(HWND, LPCSTR, LPCSTR, LPCSTR, LPCSTR, INT);
    static P real; if (!real) real = (P)shell_real("ShellExecuteA");
    if (verb && !lstrcmpiA(verb, "runas") && norunas()) verb = NULL;
    follow_shell_a(verb, file, dir);
    if (!real) return (HINSTANCE)(ULONG_PTR)31 /* SE_ERR_NOASSOC */;
    {
        SHL_A *b = (SHL_A *)HeapAlloc(GetProcessHeap(), 0, sizeof *b); HINSTANCE r;
        { DWORD no = gone_a(file, dir); if (no) { if (b) HeapFree(GetProcessHeap(), 0, b); SetLastError(no); return (HINSTANCE)(ULONG_PTR)no; } }
        if (b) shl_a(b, &file, &dir, &params);
        r = real(h, verb, file, params, dir, show);
        if ((INT_PTR)r <= 32) { DWORD le = GetLastError(); if (open_class(NULL, verb, file, dir, show, NULL)) r = (HINSTANCE)(ULONG_PTR)42; else SetLastError(le); }
        if (b) { DWORD le = GetLastError(); HeapFree(GetProcessHeap(), 0, b); SetLastError(le); }
        return r;
    }
}
static BOOL cp_w(LPCWSTR app, LPWSTR cmd, LPSECURITY_ATTRIBUTES pa, LPSECURITY_ATTRIBUTES ta, BOOL inh, DWORD flags, LPVOID env,
                 LPCWSTR dir, LPSTARTUPINFOW si, LPPROCESS_INFORMATION pi);
/* a Gecko program's child gets its pipe on the way (shimapi461.c) */
static void *line_before(LPCWSTR cmd)
{
    typedef void *(WINAPI *P)(LPCWSTR); P f; const WCHAR *p;
    for (p = cmd; p && *p && !(p[0] == '-' && p[1] == 'c' && p[2] == 'o' && p[3] == 'n' && p[4] == 't' && p[5] == 'e' && p[6] == 'n' && p[7] == 't' && p[8] == 'p'); p++) ;
    if (!p || !*p) return NULL;
    if (g_shim == NULL) g_shim = LoadLibraryA("REXSHIM.DLL");
    f = g_shim ? (P)p_GetProcAddress(g_shim, "RexLineBefore") : NULL;
    return f ? f(cmd) : NULL;
}
static void line_after(void *st, BOOL ok, LPPROCESS_INFORMATION pi)
{ typedef void (WINAPI *P)(void *, BOOL, HANDLE); P f = (P)p_GetProcAddress(g_shim, "RexLineAfter"); if (f) f(st, ok && pi, pi ? pi->hProcess : NULL); }
static BOOL cp3_w(LPCWSTR app, LPWSTR cmd, LPSECURITY_ATTRIBUTES pa, LPSECURITY_ATTRIBUTES ta, BOOL inh, DWORD flags, LPVOID env,
                  LPCWSTR dir, LPSTARTUPINFOW si, LPPROCESS_INFORMATION pi);
BOOL WINAPI rexc_CreateProcessW(LPCWSTR app, LPWSTR cmd, LPSECURITY_ATTRIBUTES pa,
                                LPSECURITY_ATTRIBUTES ta, BOOL inh, DWORD flags, LPVOID env,
                                LPCWSTR dir, LPSTARTUPINFOW si, LPPROCESS_INFORMATION pi)
{
    void *ln = line_before(cmd); BOOL ok;
    if (ln) { ok = cp3_w(app, cmd, pa, ta, inh, flags, env, dir, si, pi); line_after(ln, ok, pi); return ok; }
    return cp3_w(app, cmd, pa, ta, inh, flags, env, dir, si, pi);
}
static BOOL cp3_w(LPCWSTR app, LPWSTR cmd, LPSECURITY_ATTRIBUTES pa, LPSECURITY_ATTRIBUTES ta, BOOL inh, DWORD flags, LPVOID env,
                  LPCWSTR dir, LPSTARTUPINFOW si, LPPROCESS_INFORMATION pi)
{
    STARTUPINFOW plain; void *st, *pty; BOOL ok;
    if (!(flags & 0x00080000UL) || LOBYTE(LOWORD(GetVersion())) >= 6 || !si) return cp_w(app, cmd, pa, ta, inh, flags, env, dir, si, pi);
    if (!attr_before(si, &inh, &st)) return FALSE;
    memcpy(&plain, si, sizeof plain); plain.cb = sizeof plain;
    pty = pty_of(si); if (pty) pty_set(pty);
    ok = cp_w(app, cmd, pa, ta, inh, (flags & ~0x00080000UL) | (st ? CREATE_SUSPENDED : 0), env, dir, &plain, pi);
    if (pty) pty_set(NULL);
    return st ? attr_after(st, ok, pi, flags) : ok;
}
/* NT 3.1's FAT: the long names in their short form (through the ANSI form).  A
 * command line may be 32767 characters long (measured: VS Code's helper
 * processes, more than 520 - with the buffers of a fixed size that were here
 * "C:\\Program Files\\Microsoft VS Code\\Code.exe" stayed as it was and was
 * not found), and two threads may start programs at the same time. */
typedef struct { WCHAR app[MAX_PATH * 2], dir[MAX_PATH * 2]; char a[MAX_PATH * 2], o[2048]; } CPLFN;
static BOOL cp2_w(LPCWSTR app, LPWSTR cmd, LPSECURITY_ATTRIBUTES pa, LPSECURITY_ATTRIBUTES ta, BOOL inh, DWORD flags, LPVOID env,
                  LPCWSTR dir, LPSTARTUPINFOW si, LPPROCESS_INFORMATION pi);
static LPWSTR lfn_cmd_w(LPCWSTR cmd)                       /* NULL: as it is; else from the process heap */
{
    int n = WideCharToMultiByte(CP_ACP, 0, cmd, -1, NULL, 0, NULL, NULL), cap = n + 4096; char *a; LPWSTR w = NULL;
    if (n <= 0 || (a = (char *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)(n + cap))) == NULL) return NULL;
    if (WideCharToMultiByte(CP_ACP, 0, cmd, -1, a, n, NULL, NULL) && lfn_cmd_a(a, a + n, cap) && (w = (LPWSTR)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)cap * sizeof(WCHAR))) != NULL &&
        !MultiByteToWideChar(CP_ACP, 0, a + n, -1, w, cap)) { HeapFree(GetProcessHeap(), 0, w); w = NULL; }
    HeapFree(GetProcessHeap(), 0, a);
    return w;
}
static BOOL cp_w(LPCWSTR app, LPWSTR cmd, LPSECURITY_ATTRIBUTES pa, LPSECURITY_ATTRIBUTES ta, BOOL inh, DWORD flags, LPVOID env,
                 LPCWSTR dir, LPSTARTUPINFOW si, LPPROCESS_INFORMATION pi)
{
    CPLFN *b; LPWSTR hc = NULL, x; BOOL ok; DWORD e;
    if (!app && cmd && noprog(cmd, NULL)) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    x = shell_line(app, cmd); if (x) { app = NULL; cmd = NULL; }
    b = (CPLFN *)HeapAlloc(GetProcessHeap(), 0, sizeof *b);
    if (b) {
        if (app && WideCharToMultiByte(CP_ACP, 0, app, -1, b->a, sizeof b->a, NULL, NULL) && lfn_a(b->a, b->o) && MultiByteToWideChar(CP_ACP, 0, b->o, -1, b->app, MAX_PATH * 2)) app = b->app;
        if (dir && WideCharToMultiByte(CP_ACP, 0, dir, -1, b->a, sizeof b->a, NULL, NULL) && lfn_a(b->a, b->o) && MultiByteToWideChar(CP_ACP, 0, b->o, -1, b->dir, MAX_PATH * 2)) dir = b->dir;
        if (cmd && (hc = lfn_cmd_w(cmd)) != NULL) cmd = hc;
    }
    if (x || (x = x64_line(app, cmd)) != NULL || (x = script_line(app, cmd)) != NULL) { app = NULL; cmd = x; }      /* by RXCMD.EXE; by REX64.EXE; by CMD.EXE */
    ok = cp2_w(app, cmd, pa, ta, inh, flags, env, dir, si, pi);
    if (x) { e = GetLastError(); HeapFree(GetProcessHeap(), 0, x); SetLastError(e); }
    e = GetLastError(); if (hc) HeapFree(GetProcessHeap(), 0, hc); if (b) HeapFree(GetProcessHeap(), 0, b); SetLastError(e);
    return ok;
}
static BOOL cp2_w(LPCWSTR app, LPWSTR cmd, LPSECURITY_ATTRIBUTES pa, LPSECURITY_ATTRIBUTES ta, BOOL inh, DWORD flags, LPVOID env,
                  LPCWSTR dir, LPSTARTUPINFOW si, LPPROCESS_INFORMATION pi)
{
    static REX_CPW real = NULL; int std = 0;
    DWORD v = GetVersion();
    if (!real) {
        if (v & 0x80000000UL) {
            if (g_uni == NULL) g_uni = LoadLibraryA("REXUNI.DLL");
            if (g_uni) real = (REX_CPW)GetProcAddress(g_uni, "CreateProcessW");
        }
        if (!real) real = (REX_CPW)GetProcAddress(GetModuleHandleA("kernel32.dll"), "CreateProcessW");
        if (!real) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
    }
    {
        WCHAR found[MAX_PATH]; BOOL ok; LPWSTR cmd2 = child_args_w(app, cmd, flags, env);
        WCHAR expl[MAX_PATH + 4]; int ex;
        if (cmd2) cmd = cmd2;
        ex = explorer_w(app, cmd, expl, MAX_PATH + 4);
        if (ex == 2) {
            if (cmd2) HeapFree(GetProcessHeap(), 0, cmd2);
            if (pi) memset(pi, 0, sizeof *pi);
            rexc_trace("CreateProcess: explorer.exe <file> opened", "", 0, 0);
            return TRUE;
        }
        if (ex == 1) { app = NULL; cmd = expl; }
        else {
            static WCHAR rcmd[2048];
            if (rundll_w(app, cmd, rcmd, 2048) || msi9_w(app, cmd, rcmd, 2048)) { app = NULL; cmd = rcmd; }
        }
        {   /* the prepared copy of a program of the Windows folder */
            char ca[MAX_PATH], cc[1024], ce[MAX_PATH], shb[MAX_PATH]; static WCHAR wsh[MAX_PATH];
            ca[0] = cc[0] = 0;
            if (app) WideCharToMultiByte(CP_ACP, 0, app, -1, ca, MAX_PATH, NULL, NULL);
            if (cmd) cmd_head(cmd, cc, sizeof cc);
            if (child_exe_a(app ? ca : NULL, cc, ce) && winshadow_a(ce, shb) == shb &&
                MultiByteToWideChar(CP_ACP, 0, shb, -1, wsh, MAX_PATH)) app = wsh;
        }
        flags = follow_child_w(app, cmd, flags);
        if (g_ncdt) {                                    /* a program on a CD: its prepared copy (rexcd.h) */
            char ca[MAX_PATH], cc[1024], ce[MAX_PATH]; const char *t; static WCHAR wcd[MAX_PATH];
            ca[0] = cc[0] = 0;
            if (app) WideCharToMultiByte(CP_ACP, 0, app, -1, ca, MAX_PATH, NULL, NULL);
            if (cmd) cmd_head(cmd, cc, sizeof cc);
            if (child_exe_a(app ? ca : NULL, cc, ce) && (t = cd_twin(ce)) != NULL && MultiByteToWideChar(CP_ACP, 0, t, -1, wcd, MAX_PATH)) app = wcd;
        }
        if (!app && nt3x() && quoted_app_w(cmd, found, MAX_PATH)) app = found;
        if (cmd && nt3x()) {
            char a16[MAX_PATH], q16[1024], o16[1024]; static WCHAR w16[1024]; int k = 0;
            a16[0] = 0; if (app) WideCharToMultiByte(CP_ACP, 0, app, -1, a16, MAX_PATH, NULL, NULL);
            if (WideCharToMultiByte(CP_ACP, 0, cmd, -1, q16, sizeof q16, NULL, NULL) &&
                (k = cmd16(a16[0] ? a16 : NULL, q16, o16, sizeof o16)) != 0 && MultiByteToWideChar(CP_ACP, 0, o16, -1, w16, 1024)) { cmd = w16; if (k == 2) app = NULL; }
        }
        {
            static WCHAR fcmd[2048]; HANDLE rd = NULL, nul = NULL; STARTUPINFOW fsi;
            if (fmt31_w(app, cmd, fcmd, 2048)) {
                /* FORMAT's questions answered on its standard input */
                SECURITY_ATTRIBUTES sa; HANDLE wr; DWORD w;
                sa.nLength = sizeof sa; sa.lpSecurityDescriptor = NULL; sa.bInheritHandle = TRUE;
                if (CreatePipe(&rd, &wr, &sa, 0)) {
                    WriteFile(wr, "Y\r\n\r\n", 6, &w, NULL);
                    CloseHandle(wr);
                    memset(&fsi, 0, sizeof fsi);
                    if (si) memcpy(&fsi, si, si->cb < sizeof fsi ? si->cb : sizeof fsi);
                    fsi.cb = sizeof fsi;
                    if (!(fsi.dwFlags & STARTF_USESTDHANDLES)) {
                        fsi.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
                        fsi.hStdError = GetStdHandle(STD_ERROR_HANDLE);
                    }
                    /* a GUI program has no output handles to pass on: FORMAT's
                     * ULIB then has no output stream and faults (measured on
                     * NT 3.1, ULIB.DLL+0xC634) - its output goes to NUL */
                    if (!fsi.hStdOutput || fsi.hStdOutput == INVALID_HANDLE_VALUE ||
                        !fsi.hStdError || fsi.hStdError == INVALID_HANDLE_VALUE) {
                        nul = CreateFileA("NUL", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                          &sa, OPEN_EXISTING, 0, NULL);
                        if (nul == INVALID_HANDLE_VALUE) nul = NULL;
                        if (!fsi.hStdOutput || fsi.hStdOutput == INVALID_HANDLE_VALUE) fsi.hStdOutput = nul;
                        if (!fsi.hStdError || fsi.hStdError == INVALID_HANDLE_VALUE) fsi.hStdError = nul;
                    }
                    fsi.dwFlags |= STARTF_USESTDHANDLES;
                    fsi.hStdInput = rd;
                    si = &fsi; inh = TRUE; cmd = fcmd;
                    rexc_trace("CreateProcess: FORMAT for NT 3.x (no /Y, /C; answers on its input)", "", 0, 0);
                }
            }
            {
                void *pty = pty_now(); char *ea; STARTUPINFOW nsi; int nw = 0;
                if (flags & 0x08000000UL) {
                    char ca[MAX_PATH], cc[1024]; ca[0] = cc[0] = 0;
                    if (app) WideCharToMultiByte(CP_ACP, 0, app, -1, ca, MAX_PATH, NULL, NULL);
                    if (cmd) cmd_head(cmd, cc, sizeof cc);
                    nw = no_window(app ? ca : NULL, cc, &flags);
                }
                if (nw && !pty) { memset(&nsi, 0, sizeof nsi); if (si) memcpy(&nsi, si, sizeof nsi); nsi.cb = sizeof nsi; nsi.dwFlags |= STARTF_USESHOWWINDOW; nsi.wShowWindow = SW_HIDE; if (!(nsi.dwFlags & STARTF_USEFILLATTRIBUTE)) nsi.dwFillAttribute = NOWIN_MARK; /* (shown_first) */ si = &nsi; }
                ea = env_nt31(env, &flags);
                std = !pty && std_wanted(inh, flags, si ? si->dwFlags : 0);
                ok = pty ? pty_run(pty, app, cmd, 1, rexpp_flags(flags), ea ? (LPVOID)ea : env, dir, si, pi) : real(app, cmd, pa, ta, inh, rexpp_flags(flags) | (std ? CREATE_SUSPENDED : 0), ea ? (LPVOID)ea : env, dir, si, pi);
                if (!ok && !pty && GetLastError() == ERROR_BAD_EXE_FORMAT) {
                    char ca[MAX_PATH], cc[1024], ce[MAX_PATH]; int again; ca[0] = cc[0] = 0;
                    if (app) WideCharToMultiByte(CP_ACP, 0, app, -1, ca, MAX_PATH, NULL, NULL);
                    if (cmd) cmd_head(cmd, cc, sizeof cc);
                    again = child_exe_a(app ? ca : NULL, cc, ce); SetLastError(ERROR_BAD_EXE_FORMAT);
                    if (again && fresh_again(ce)) ok = real(app, cmd, pa, ta, inh, rexpp_flags(flags) | (std ? CREATE_SUSPENDED : 0), ea ? (LPVOID)ea : env, dir, si, pi);
                }
                if (ea) { DWORD e = GetLastError(); HeapFree(GetProcessHeap(), 0, ea); SetLastError(e); }
            }
            if (rd) { DWORD e = GetLastError(); CloseHandle(rd); SetLastError(e); }
            if (nul) { DWORD e = GetLastError(); CloseHandle(nul); SetLastError(e); }
        }
        if (cmd2) { DWORD e = GetLastError(); HeapFree(GetProcessHeap(), 0, cmd2); SetLastError(e); }
        {   /* REX_TRACE: every child process started, and every refusal */
            char c[200]; int i; DWORD e = GetLastError();
            for (i = 0; cmd && cmd[i] && i < 199; i++) c[i] = (char)(cmd[i] < 128 ? cmd[i] : '?');
            c[i] = 0;
            rexc_trace(ok ? "CreateProcess" : "CreateProcess failed", c, flags, ok && pi ? pi->dwProcessId : 0);
            SetLastError(e);
        }
        if (ok) { rexpp_note(pi, GetCurrentProcessId()); child_note(pi); std_go(std, pi, flags); rexpp_go(pi, flags); front_child(pi); }         /* NT 3.1: rexppid.h */
        if (ok && pi) pi->dwProcessId = rexpid_flip(pi->dwProcessId);     /* Windows 9x: rexpid.h */
        return ok;
    }
}

/* Security descriptors: LABEL_SECURITY_INFORMATION (0x10, integrity
 * labels) is Vista+.  Older systems ignore the bit and hand back a
 * descriptor without SACL, which callers then dereference; a request for
 * the label alone fails as it would for any unsupported information class,
 * and the bit is dropped from mixed requests. */
#define REX_LABEL_SI 0x00000010UL
static int old_nt(void) { DWORD v = GetVersion(); return LOBYTE(LOWORD(v)) < 6; }

typedef BOOL (WINAPI *REX_GKOS)(HANDLE, DWORD, PSECURITY_DESCRIPTOR, DWORD, LPDWORD);
BOOL WINAPI rexc_GetKernelObjectSecurity(HANDLE h, DWORD si, PSECURITY_DESCRIPTOR sd, DWORD n, LPDWORD need)
{
    static REX_GKOS real = NULL;
    if (!real) real = (REX_GKOS)GetProcAddress(LoadLibraryA("ADVAPI32.DLL"), "GetKernelObjectSecurity");
    if (!real) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
    if ((si & REX_LABEL_SI) && old_nt()) {
        si &= ~REX_LABEL_SI;
        if (!si) { if (need) *need = 0; SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    }
    return real(h, si, sd, n, need);
}

/* the system's function, or REXSHIM's where the system has none (NT 3.1's
 * ADVAPI32 ends before ACLAPI: an installer action asked for the rights of a
 * service and heard "not implemented", although REXSHIM has the function) */
static FARPROC own_or_shim(const char *dll, const char *fn)
{
    HMODULE m = LoadLibraryA(dll); FARPROC r = m ? GetProcAddress(m, fn) : NULL;
    if (r) return r;
    if (g_shim == NULL) g_shim = LoadLibraryA("REXSHIM.DLL");
    return g_shim ? GetProcAddress(g_shim, fn) : NULL;
}
typedef DWORD (WINAPI *REX_GSI)(HANDLE, int, DWORD, PSID *, PSID *, PACL *, PACL *, PSECURITY_DESCRIPTOR *);
DWORD WINAPI rexc_GetSecurityInfo(HANDLE h, int type, DWORD si, PSID *o, PSID *g, PACL *d, PACL *sa,
                                  PSECURITY_DESCRIPTOR *sd)
{
    static REX_GSI real = NULL;
    if (!real) real = (REX_GSI)own_or_shim("ADVAPI32.DLL", "GetSecurityInfo");
    if (!real) return ERROR_CALL_NOT_IMPLEMENTED;
    if ((si & REX_LABEL_SI) && old_nt()) {
        si &= ~REX_LABEL_SI;
        if (!si) return ERROR_INVALID_PARAMETER;
    }
    return real(h, type, si, o, g, d, sa, sd);
}

typedef DWORD (WINAPI *REX_GNSI)(LPCWSTR, int, DWORD, PSID *, PSID *, PACL *, PACL *, PSECURITY_DESCRIPTOR *);
DWORD WINAPI rexc_GetNamedSecurityInfoW(LPCWSTR nm, int type, DWORD si, PSID *o, PSID *g, PACL *d, PACL *sa,
                                        PSECURITY_DESCRIPTOR *sd)
{
    static REX_GNSI real = NULL;
    if (!real) real = (REX_GNSI)own_or_shim("ADVAPI32.DLL", "GetNamedSecurityInfoW");
    if (!real) return ERROR_CALL_NOT_IMPLEMENTED;
    if ((si & REX_LABEL_SI) && old_nt()) {
        si &= ~REX_LABEL_SI;
        if (!si) return ERROR_INVALID_PARAMETER;
    }
    return real(nm, type, si, o, g, d, sa, sd);
}

/* LoadLibraryEx: the LOAD_LIBRARY_SEARCH_* flags (0x100-0x1000, Windows 7 /
 * KB2533623) and the Vista resource flags make older systems fail the call
 * with ERROR_INVALID_PARAMETER.  Before Windows 7 they are mapped to what the
 * host understands: a path with a directory gets LOAD_WITH_ALTERED_SEARCH_PATH
 * (its own folder is searched for its dependencies - the meaning of
 * LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR), SEARCH_SYSTEM32 alone loads from the
 * system folder, the image-resource flags become LOAD_LIBRARY_AS_DATAFILE. */
#define REX_LL_SEARCH 0x00003F00UL
static int has_dir_w(LPCWSTR p) { for (; p && *p; p++) if (*p == '\\' || *p == '/' || *p == ':') return 1; return 0; }
static int has_dir_a(LPCSTR p)  { for (; p && *p; p++) if (*p == '\\' || *p == '/' || *p == ':') return 1; return 0; }
static DWORD ll_flags(DWORD f, int hasdir)
{
    DWORD v = GetVersion();
    int win7 = !(v & 0x80000000UL) && (LOBYTE(LOWORD(v)) > 6 || (LOBYTE(LOWORD(v)) == 6 && HIBYTE(LOWORD(v)) >= 1));
    if (win7) return f;
    if (f & (0x20 | 0x40)) f = (f & ~(0x20UL | 0x40UL)) | 0x2;    /* *_AS_IMAGE_RESOURCE / EXCLUSIVE -> DATAFILE */
    if (f & REX_LL_SEARCH) { f &= ~REX_LL_SEARCH; if (hasdir) f |= 0x8; }   /* LOAD_WITH_ALTERED_SEARCH_PATH */
    return f;
}
typedef HMODULE (WINAPI *REX_LLW)(LPCWSTR, HANDLE, DWORD);
typedef HMODULE (WINAPI *REX_LLA)(LPCSTR, HANDLE, DWORD);

/* A DLL the host does not have, asked for at run time: the same stand-in
 * the installer gives a static import of it (include/rexdlls.h).  Delay-load
 * helpers that are not in the PE delay-import directory (ReactOS's comctl32
 * loads uxtheme.dll that way), and programs that try a newer DLL and look up
 * its functions one by one, then get REXSHIM - whose GetProcAddress answers
 * with what it has and NULL for the rest - instead of a failure.  Only bare
 * names (or names in the system folder) of the listed DLLs; never for a load
 * as a data file. */
static void rexc_trace(const char *what, const char *detail, DWORD a, DWORD b);
LPTOP_LEVEL_EXCEPTION_FILTER WINAPI rexc_SetUnhandledExceptionFilter(LPTOP_LEVEL_EXCEPTION_FILTER f);
static int ll_same(const char *a, const char *b)
{
    for (; *a && *b; a++, b++) {
        char x = *a, y = *b;
        if (x >= 'A' && x <= 'Z') x = (char)(x + 32);
        if (y >= 'A' && y <= 'Z') y = (char)(y + 32);
        if (x != y) return 0;
    }
    return *a == *b;
}
static void follow_pre_dll_a(LPCSTR name, DWORD flags);
static int older_rex(const char *f); static int younger(const char *a, const char *b);
static void alt_path(const char *dll);
typedef struct { HMODULE h[32]; int n; } PRE;            /* DLLs loaded before the one that imports them */
static void pre_deps(const char *file, PRE *p, int depth);
static void pre_free(PRE *p);
/* A DLL of RetroExtender's runtime folder (ROSRT\) the program has not and
 * the system has not, asked for at run time: REXLDR puts it into RT\ on
 * first use, prepared for this system (rexldr.c runtime_dll), and it loads
 * from there.  A COM server among them is registered once, for its classes
 * are found through the registry (GDI+ loads windowscodecs.dll itself, but
 * finds the picture decoders inside it through CLSID\...\Instance). */
static HMODULE rt_dll(const char *base)
{
    char src[MAX_PATH], own[MAX_PATH], ini[MAX_PATH], key[160], fn[40]; int k; HMODULE m; DWORD e; PRE pre;
    /* where the system has a COMCTL32 of its own (NT 3.x) the runtime's goes by this name (rexldr.c) */
    const char *file = !lstrcmpiA(base, "RXCOMCTL.DLL") ? "COMCTL32.DLL" : base;
    k = (int)GetEnvironmentVariableA("REX_LDR", own, MAX_PATH - 80);
    if (k <= 0 || k >= MAX_PATH - 80) return NULL;
    while (k > 0 && own[k - 1] != '\\') k--;
    own[k] = 0;
    lstrcpyA(ini, own); lstrcatA(ini, "ROSRT\\ROSRT.INI");
    if (GetFileAttributesA(ini) == 0xFFFFFFFFUL) return NULL;
    GetPrivateProfileStringA("file", base, base, fn, sizeof fn, ini);        /* (windowscodecs.dll is WINCODEC.DLL) */
    lstrcpyA(src, own); lstrcatA(src, "ROSRT\\"); lstrcatA(src, file == base ? fn : file);
    if (GetFileAttributesA(src) == 0xFFFFFFFFUL && !GetPrivateProfileStringA("from", base, "", key, sizeof key, ini)) return NULL;      /* ([from]: one file for many versions) */
    lstrcatA(own, "RT\\"); k = lstrlenA(own); lstrcatA(own, fn);
    {   /* where the system has an old DLL of that name the runtime's is RX + six letters of it (RXCOMCTL.DLL) */
        char al[MAX_PATH]; int i, n = k + 2;
        lstrcpyA(al, own); lstrcpyA(al + k, "RX");
        for (i = 0; i < 6 && base[i] && base[i] != '.'; i++) al[n++] = (char)(base[i] >= 'a' && base[i] <= 'z' ? base[i] - 32 : base[i]);
        lstrcpyA(al + n, ".DLL");
        if (GetFileAttributesA(own) == 0xFFFFFFFFUL && GetFileAttributesA(al) != 0xFFFFFFFFUL) lstrcpyA(own, al);
        if (GetFileAttributesA(own) == 0xFFFFFFFFUL || older_rex(own) || younger(src, own)) { DWORD c = run_ldr("/RT", file); rexc_trace("REXLDR /RT", base, c, 0); }
        if (GetFileAttributesA(own) == 0xFFFFFFFFUL) { if (GetFileAttributesA(al) == 0xFFFFFFFFUL) return NULL; lstrcpyA(own, al); }
    }
    { char tb[MAX_PATH]; if (loaded_twin(own, tb)) lstrcpyA(own, tb); }
    alt_path(own); pre.n = 0; pre_deps(own, &pre, 0);
    m = LoadLibraryExA(own, NULL, 8 /* LOAD_WITH_ALTERED_SEARCH_PATH */);
    if (!m) m = LoadLibraryA(own);
    e = GetLastError(); pre_free(&pre);
    rexc_trace("runtime DLL", own, (DWORD)(ULONG_PTR)m, m ? 0 : e);
    if (m && GetPrivateProfileStringA("register", base, "", key, sizeof key, ini) > 0) {
        HKEY h; static int busy;
        if (!busy && RegOpenKeyExA(HKEY_CLASSES_ROOT, key, 0, KEY_READ, &h) != ERROR_SUCCESS) {
            HRESULT (WINAPI *reg)(void) = (HRESULT (WINAPI *)(void))GetProcAddress(m, "DllRegisterServer");
            HRESULT hr = E_FAIL;
            busy = 1;
            if (reg) hr = reg();
            busy = 0;
            rexc_trace("runtime DLL registered", base, (DWORD)hr, 0);
        } else if (!busy) RegCloseKey(h);
    }
    return m;
}
/* A .NET program imports nothing itself, so no runtime DLL lies beside it.
 * What the .NET runtime loads by its bare name was then the system's own old
 * DLL (NT 3.1's COMCTL32: no tab control, no tree view - every control of
 * Windows Forms failed).  It comes from RT\ instead, under the name it has there. */
static HMODULE net_rt(const char *name, DWORD f)
{
    static int net; char base[40], sd[MAX_PATH], ini[MAX_PATH], v[8]; int n, k;
    if (!name || (f & 0x62)) return NULL;
    k = (int)GetSystemDirectoryA(sd, MAX_PATH - 40);                    /* ("C:\WINNT\SYSTEM32\opengl32.dll" means the system's as well) */
    if (k > 0 && k < MAX_PATH - 40 && !rexl_strnicmp(name, sd, k) && name[k] == '\\' && !rexl_strnicmp(name + k + 1, "opengl32", 8)) name += k + 1;
    for (n = 0; name[n]; n++) if (n >= 32 || name[n] == '\\' || name[n] == '/' || name[n] == ':') return NULL;
    lstrcpyA(base, name);
    for (k = 0; base[k] && base[k] != '.'; k++) ;
    if (!base[k]) lstrcpyA(base + k, ".DLL");
    if (rexl_soft_gl(base)) {                                          /* OpenGL of Windows NT 3.x (rexlegacy.h); one that is loaded, or lies beside the program, stays */
        if (GetModuleHandleA(base)) return NULL;
        n = (int)GetModuleFileNameA(NULL, sd, MAX_PATH - 40);
        while (n > 0 && sd[n - 1] != '\\') n--;
        lstrcpyA(sd + n, base);
        return GetFileAttributesA(sd) != 0xFFFFFFFFUL ? NULL : rt_dll(base);
    }
    if (!net) { if (!GetModuleHandleA("MSCOREE.DLL")) return NULL; net = 1; }
    k = (int)GetSystemDirectoryA(sd, MAX_PATH - 40);
    if (k <= 0 || k >= MAX_PATH - 40) return NULL;
    sd[k] = '\\'; lstrcpyA(sd + k + 1, base);
    if (GetFileAttributesA(sd) == 0xFFFFFFFFUL) return NULL;           /* (one the system has not: ll_standin) */
    k = (int)GetEnvironmentVariableA("REX_LDR", ini, MAX_PATH - 24);
    if (k <= 0 || k >= MAX_PATH - 24) return NULL;
    while (k > 0 && ini[k - 1] != '\\') k--;
    lstrcpyA(ini + k, "ROSRT\\ROSRT.INI");
    GetPrivateProfileStringA("copy", base, "\001", v, sizeof v, ini);
    return v[0] == 1 ? NULL : rt_dll(base);
}
HMODULE WINAPI rexc_LoadLibraryA(LPCSTR name);
/* for REXSHIM (its CryptoAPI and RSAENH.DLL): the runtime DLL, loaded */
HMODULE WINAPI rexc_NeedDll(LPCSTR name)
{
    HMODULE m = GetModuleHandleA(name);
    if (!m) m = rexc_LoadLibraryA(name);
    return m;
}
static int lls_there(const char *p);                       /* rexdirs.h */
static HMODULE g_standin_got[REX_MISSING_DLL_COUNT];
static HMODULE ll_standin(LPCSTR name, DWORD flags)
{
    static BYTE kept[(REX_ALT_DLL_COUNT + 7) / 8];
    char base[64], sys[MAX_PATH]; const char *p, *b; int i, n; UINT sl;
    HMODULE (WINAPI *ll)(LPCSTR) = LoadLibraryA;
    if (!name || (flags & (0x2 | 0x20 | 0x40))) return NULL;
    for (b = p = name; *p; p++) if (*p == '\\' || *p == '/' || *p == ':') b = p + 1;
    n = lstrlenA(b);
    if (n <= 0 || n > (int)sizeof base - 5) return NULL;
    lstrcpyA(base, b);
    for (i = 0; i < n; i++) if (base[i] == '.') break;
    if (i == n) lstrcpyA(base + n, ".dll");        /* LoadLibrary("uxtheme") */
    /* API-set contracts are names for other DLLs' functions, wherever the
     * file is asked for (Firefox loads the app-local forwarder files of its
     * dependentlibs.list by full path; Windows 95 cannot load those files -
     * ERROR_BAD_FORMAT): the C runtime's are ucrtbase, the rest kernel32 and
     * its neighbours - the module itself, GetProcAddress falling back to
     * REXSHIM */
    { char pre[16]; for (i = 0; i < 15 && base[i]; i++) pre[i] = base[i]; pre[i] = 0;      /* (NT 3.1 has no lstrcpyn) */
      if (b != name && (!rexl_strnicmp(base, "api-ms-win-", 11) || !rexl_strnicmp(base, "ext-ms-win-", 11)) && !lls_there(name)) return NULL;      /* by a path: only a file that is there */
      if (i >= 15) {
          pre[15] = 0;
          if (ll_same(pre, "api-ms-win-crt-")) {
              HMODULE u = GetModuleHandleA("ucrtbase.dll"), v;
              if (!u) return ll("ucrtbase.dll");
              if (GetModuleFileNameA(u, sys, MAX_PATH) && (v = ll(sys)) != NULL && v != u) FreeLibrary(v);     /* one more reference: the caller may free it */
              return u;
          }
      }
      /* The Windows Runtime came with Windows 8: a program told an older version finds none, as there.  (.NET 4.8's CLR
       * takes COMBASE.DLL with RoInitialize for the whole of it and asks for more: "Failed to get entry point
       * RoGetParameterizedTypeInstanceIID") */
      if (g_spoof_on && g_os.plat == 2 && (g_os.major < 6 || (g_os.major == 6 && g_os.minor < 2)) && (ll_same(base, "combase.dll") || !rexl_strnicmp(base, "api-ms-win-core-winrt-", 22))) { SetLastError(ERROR_MOD_NOT_FOUND); return NULL; }
      {   const char *h = rex_set_host(base);                  /* ... or another DLL's (rexdlls.h) */
          /* loaded like any other, also when it is there already: the use counts, for the caller may free it.  (Chrome 159 on NT 3.51:
           * CommandLineToArgvW through "api-ms-win-downlevel-shell32-l1-1-0"; SHELL32 was there for VERSION.DLL alone, got no second
           * use, went with Chrome's FreeLibrary, and the next question for a file's version called what had gone.) */
          if (h && h[0] != 'K') { HMODULE u = rexc_LoadLibraryA(h); if (u) return u; }
          if (h && ll_same(base, "kernelbase.dll")) return GetModuleHandleA("kernel32.dll"); }
      pre[11] = 0;
      if (ll_same(pre, "ext-ms-win-") && !rex_set_host(base)) { SetLastError(ERROR_MOD_NOT_FOUND); return NULL; }      /* KERNEL32 for "...-ntuser-dialogbox-..." told today's C runtime that there are no message boxes: a failed assertion ended Rufus without a word */
      if (synch_set(base)) return synch_mod(1);
      if (ll_same(pre, "api-ms-win-") || ll_same(pre, "ext-ms-win-")) return GetModuleHandleA("kernel32.dll"); }
    if (b != name) {                               /* a path: only the system folder's */
        sl = GetSystemDirectoryA(sys, sizeof sys);
        if (!sl || (UINT)(b - name) != sl + 1) return NULL;
        for (i = 0; i < (int)sl; i++) {
            char x = name[i], y = sys[i];
            if (x >= 'A' && x <= 'Z') x = (char)(x + 32);
            if (y >= 'A' && y <= 'Z') y = (char)(y + 32);
            if (x != y) return NULL;
        }
    }
    /* The Microsoft Layer for Unicode: a program linked with it asks for
     * UNICOWS.DLL on the systems based on DOS and calls every *W function
     * through it; without the DLL each of them answers "not implemented"
     * (measured on Windows 95: Everything 1.4, "failed to register class ...
     * 120").  REXUNI has the same functions. */
    if ((GetVersion() & 0x80000000UL) && ll_same(base, "unicows.dll")) {
        if (g_uni == NULL) g_uni = LoadLibraryA("REXUNI.DLL");
        rexc_trace("UNICOWS.DLL: RetroExtender's UNICODE layer", "", (DWORD)(ULONG_PTR)g_uni, 0);
        return g_uni ? ll("REXUNI.DLL") : NULL;            /* (one more reference: the caller may free it) */
    }
    { HMODULE m = rt_dll(base); if (m) return m; }
    for (i = 0; i < REX_ALT_DLL_COUNT; i++)
        if (ll_same(base, REX_ALT_DLLS[i][0])) {
            HMODULE m = ll(REX_ALT_DLLS[i][1]);
            if (m && i == 0) g_ws2asked = 1;           /* WS2_32 by WSOCK32 */
            /* not beside the program (a package brings its own): the one of
             * RetroExtender's own folder, for programs started through REXLDR */
            if (!m && !has_dir_a(REX_ALT_DLLS[i][1])) {
                char own[MAX_PATH]; int k = (int)GetEnvironmentVariableA("REX_LDR", own, MAX_PATH - 16);
                if (k > 0 && k < MAX_PATH - 16) {
                    while (k > 0 && own[k - 1] != '\\') k--;
                    lstrcpyA(own + k, REX_ALT_DLLS[i][1]);
                    if (k > 0 && GetFileAttributesA(own) != 0xFFFFFFFFUL) {
                        if (!ll_same(REX_ALT_DLLS[i][1], "REXDX.DLL")) follow_pre_dll_a(own, 0);      /* bound for this system on first use (REXDX needs nothing) */
                        m = ll(own);
                        rexc_trace("stand-in from RetroExtender's folder", own, (DWORD)(ULONG_PTR)m, 0);
                    }
                }
            }
            /* It stays for good: REXSHIM keeps addresses of it (the functions
             * that look at a DirectX window at every message), and a program
             * that tries what is there loads and frees it over and over
             * (.NET 4.8's WPF, the thread that draws: the next GetMessage
             * called what had gone). */
            if (m && !(kept[i >> 3] & (1 << (i & 7)))) {
                char f[MAX_PATH]; DWORD e = GetLastError();
                if (GetModuleFileNameA(m, f, MAX_PATH) && ll(f) == m) kept[i >> 3] |= (BYTE)(1 << (i & 7));
                SetLastError(e);
            }
            return m;
        }
    for (i = 0; i < REX_MISSING_DLL_COUNT; i++)
        if (ll_same(base, REX_MISSING_DLLS[i][0])) {
            HMODULE m = ll(REX_MISSING_DLLS[i][1]);
            if (m && ll_same(REX_MISSING_DLLS[i][1], "REXSHIM.DLL")) lstrcpyA(g_standin_last, base);   /* for imports by ordinal */
            if (m) g_standin_got[i] = m;               /* GetModuleHandle knows it from now on */
            return m;
        }
    return NULL;
}
/* A DLL loaded at run time from outside the Windows folder is prepared
 * before it loads, not only after a failed load: Windows NT 3.1's loader
 * maps a DLL whose import it cannot find, raises STATUS_ENTRYPOINT_NOT_FOUND
 * and leaves the import slot unbound - the first call jumps to the slot's
 * name offset (measured: NSIS's System.dll, which imports lstrcpynW, under
 * Mozilla's setup.exe - access violation at 00004154, setup gone without a
 * word).  Each file is checked once per process. */
static int has_rex_sec(const char *path);
/* prepared by an older RetroExtender than the one this process runs with?
 * REXLDR renews what is in the program's own folder when it starts the
 * program, but not a shared folder the program loads from (measured: the
 * .NET Framework's, whose GDIPLUS.DLL still went to the old REXSHIM). */
static int older_rex(const char *f)
{
    static FILETIME t; static int got;
    WIN32_FIND_DATAA d; HANDLE h;
    if (!got) {
        char ldr[MAX_PATH], rf[MAX_PATH]; int k = (int)GetEnvironmentVariableA("REX_LDR", ldr, MAX_PATH - 14);
        got = -1;
        if (k > 0 && k < MAX_PATH - 14) {
            prep_file(ldr, rf);
            h = FindFirstFileA(rf, &d);
            if (h != INVALID_HANDLE_VALUE) { FindClose(h); t = d.ftLastWriteTime; got = 1; }
        }
    }
    if (got < 0) return 0;
    h = FindFirstFileA(f, &d);
    if (h == INVALID_HANDLE_VALUE) return 0;
    FindClose(h);
    return CompareFileTime(&d.ftLastWriteTime, &t) < 0;
}
/* is A a younger file than B? (a runtime DLL of a later RetroExtender than the one prepared from it) */
static int younger(const char *a, const char *b)
{
    WIN32_FIND_DATAA fa, fb; HANDLE h = FindFirstFileA(a, &fa);
    if (h == INVALID_HANDLE_VALUE) return 0;
    FindClose(h); h = FindFirstFileA(b, &fb);
    if (h == INVALID_HANDLE_VALUE) return 0;
    FindClose(h);
    return CompareFileTime(&fa.ftLastWriteTime, &fb.ftLastWriteTime) > 0;
}
/* A program on coreclr.dll, .NET 5 and later: the older Windows wants MSCOREE.DLL for its DLLs, and must not get the .NET Framework's (src/clr/cordoor.c) */
static void core_door(void)
{
    static int done; char f[MAX_PATH]; int n; DWORD v = GetVersion(), e = GetLastError(); HMODULE m;
    if (done || !GetModuleHandleA("CORECLR.DLL")) return;
    done = 1;
    if ((!(v & 0x80000000UL) && (LOBYTE(LOWORD(v)) > 5 || (LOBYTE(LOWORD(v)) == 5 && HIBYTE(LOWORD(v))))) || GetModuleHandleA("MSCOREE.DLL") || !GetEnvironmentVariableA("REX_LDR", f, MAX_PATH - 20)) { SetLastError(e); return; }
    for (n = lstrlenA(f); n > 0 && f[n - 1] != '\\'; n--) ;
    lstrcpyA(f + n, "CLR\\MSCOREE.DLL");
    m = (LoadLibraryA)(f);
    rexc_trace("the door of .NET's own DLLs", f, (DWORD)(ULONG_PTR)m, m ? 0 : GetLastError());
    SetLastError(e);
}
static void follow_pre_dll_a(LPCSTR name, DWORD flags)
{
    static char seen[48][MAX_PATH]; static int nseen;
    static CRITICAL_SECTION cs; static long cs_st;
    char f[MAX_PATH], *fp; int i;
    if (!name || !name[0] || (flags & (0x2 | 0x20 | 0x40)) || !follow_on()) return;
    core_door();
    if (GetModuleHandleA(name)) return;
    if (!SearchPathA(NULL, name, ".dll", MAX_PATH, f, &fp)) return;
    /* one thread at a time, and the others wait for it: a second thread
     * that went on and loaded the file while the first was still preparing
     * it got the unprepared file - on NT 3.1 that load fails and leaves the
     * DLL in the process, unbound, for the first thread's LoadLibrary to
     * find (measured: two threads of Firefox loading dwrite.dll at once) */
    rexl_cs_once(&cs_st, &cs);
    EnterCriticalSection(&cs);
    for (i = 0; i < nseen; i++) if (!lstrcmpiA(seen[i], f)) break;
    if (i == nseen) {
        if (nseen < 48) lstrcpyA(seen[nseen++], f);
        i = has_rex_sec(f);
        if (i == 0 || (i == 1 && older_rex(f))) follow_prep_a(f);     /* (not prepared already, and a PE file) */
    }
    LeaveCriticalSection(&cs);
}
/* A ReactOS runtime DLL REX put beside the program under its alias name
 * (RX + six letters of the name: the system has an older DLL of the real
 * name, rexldr.c deploy_rosrt) - asked for by its real bare name at run
 * time (Inno Setup's LoadLibrary("riched20.dll") on NT 3.51, whose RichEdit
 * 2.0 has no SF_USECODEPAGE): the alias in the program's folder, full path. */
/* A Visual C++ runtime DLL with a long name lies beside the program under its short one (REXLDR deploy_vcrt: VCRUN140.DLL is
 * vcruntime140.dll) and the imports point there.  A program asks for it by its own name too: PHP 8.6 wants the handle of
 * "vcruntime140.dll", compares its linker version with its own and ends without it.  b: the name alone; al: the short one */
static int vcrt_short(const char *b, char *al)
{
    char w[40], v[MAX_PATH]; int i, k;
    for (i = 0; b[i] && b[i] != '.' && i < 32; i++) w[i] = b[i];
    if (i < 9 || i > 31 || (b[i] && lstrcmpiA(b + i, ".dll"))) return 0;
    for (k = 0; k < i && !(w[k] >= '1' && w[k] <= '9'); k++) ;
    if (k == i) return 0;                                                       /* (each has its version in the name) */
    lstrcpyA(w + i, ".dll");
    k = (int)GetEnvironmentVariableA("REX_LDR", v, MAX_PATH);
    if (k <= 0 || k >= MAX_PATH - 16) return 0;
    while (k > 0 && v[k - 1] != '\\') k--;
    lstrcpyA(v + k, "VCRT\\VCRT.INI");
    k = (int)GetPrivateProfileStringA("copy", w, "", al, 16, v);
    return k > 4 && k < 13 && lstrcmpiA(al, w) != 0;
}
static const char *ros_alias_a(const char *name, DWORD f, char *out)
{
    char dir[MAX_PATH], al[16]; const char *q, *b = name, *dll; int i, n, k;
    if (!name || (f & (0x2 | 0x20 | 0x40))) return name;
    if (has_dir_a(name)) {
        /* the system folder's copy asked for by its full path (PuTTY loads
         * "<system32>\comctl32.dll" so): the alias beside the program too -
         * NT 3.1's own COMCTL32 has no tree view */
        char sd[MAX_PATH]; int sl = (int)GetSystemDirectoryA(sd, MAX_PATH);
        if (sl <= 0 || sl >= MAX_PATH || rexl_strnicmp(name, sd, sl) || name[sl] != '\\' || has_dir_a(name + sl + 1)) return name;
        b = name + sl + 1;
        /* (LoadLibrary adds ".dll" to a name without a dot: Rufus loads
         * "Riched20" from the system folder) */
        for (n = 0; b[n] && b[n] != '.'; n++) ;
        dll = b[n] ? "" : ".dll";
        if (sl + 1 + lstrlenA(b) + 5 < MAX_PATH) { sd[sl] = '\\'; lstrcpyA(sd + sl + 1, b); lstrcatA(sd, dll); }
        if (GetFileAttributesA(sd) == 0xFFFFFFFF) {
            /* the system has no such DLL, RetroExtender put one beside the
             * program under its own name (RICHED20.DLL on NT 3.1: Inno Setup
             * loads "<system32>\riched20.dll" and showed an empty license) */
            k = (int)GetModuleFileNameA(NULL, dir, MAX_PATH);
            if (k > 0 && k < MAX_PATH) {
                for (q = dir + k; q > dir && q[-1] != '\\' && q[-1] != '/'; q--) ;
                if ((q - dir) + lstrlenA(b) + 5 < MAX_PATH) {
                    lstrcpyA(dir + (q - dir), b); lstrcatA(dir, dll);
                    if (GetFileAttributesA(dir) != 0xFFFFFFFF) { lstrcpyA(out, dir); return out; }
                }
            }
        }
    }
    for (n = 0; b[n] && b[n] != '.'; n++) ;
    if (n < 1 || n > 32) return name;
    if (b[n] && lstrcmpiA(b + n, ".dll")) return name;
    if ((b[0] == 'r' || b[0] == 'R') && (b[1] == 'x' || b[1] == 'X')) return name;
    al[0] = 'R'; al[1] = 'X';
    for (i = 0; i < n && i < 6; i++) { char c = b[i]; al[2 + i] = (char)(c >= 'a' && c <= 'z' ? c - 32 : c); }
    lstrcpyA(al + 2 + i, ".DLL");
    k = (int)GetModuleFileNameA(NULL, dir, MAX_PATH);
    if (k <= 0 || k >= MAX_PATH) return name;
    for (q = dir + k; q > dir && q[-1] != '\\' && q[-1] != '/'; q--) ;
    if ((q - dir) + lstrlenA(al) >= MAX_PATH) return name;
    lstrcpyA(dir + (q - dir), al);
    if (GetFileAttributesA(dir) == 0xFFFFFFFF) {
        /* a DLL in another folder brought it (Office's MSO.DLL and RXMSI.DLL lie in Common Files): what is loaded is what a bare
         * name means */
        HMODULE m = GetModuleHandleA(al);
        if (m && (k = (int)GetModuleFileNameA(m, dir, MAX_PATH)) > 0 && k < MAX_PATH) { lstrcpyA(out, dir); return out; }
        k = (int)GetModuleFileNameA(NULL, dir, MAX_PATH);
        if (!vcrt_short(b, al) || (q - dir) + lstrlenA(al) >= MAX_PATH) return name;
        lstrcpyA(dir + (q - dir), al);
        if (GetFileAttributesA(dir) == 0xFFFFFFFF) return name;
    }
    lstrcpyA(out, dir);
    return out;
}
/* A DLL some product put into the Windows folder: built for a later system
 * than this one (its subsystem version says so - Windows' own never have a
 * higher one than the system's).  Looked at once for each file. */
/* a Control Panel stand-in (REXLDR cpl_standins): the applet itself is meant */
static int cpl_standin(const char *full)
{
    HANDLE h; DWORD t[2], n = 0; int k = lstrlenA(full), r = 0;
    if (k < 5 || lstrcmpiA(full + k - 4, ".cpl")) return 0;
    h = CreateFileA(full, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    SetFilePointer(h, -8, NULL, FILE_END);
    if (ReadFile(h, t, 8, &n, NULL) && n == 8 && t[0] == 0x31504352UL /* REXCPL_MAGIC, src/cpl/rexcpl.h */) r = 1;
    CloseHandle(h);
    return r;
}
static int foreign_sys(const char *full)
{
    static char seen[96][64]; static signed char is[96]; static int n;
    const char *b = rex_basename(full); int i, r = 0; HANDLE h; BYTE d[1024]; DWORD got = 0, pe, v = GetVersion();
    if (lstrlenA(b) >= 64) return 0;
    for (i = 0; i < n; i++) if (!lstrcmpiA(seen[i], b)) return is[i];
    h = CreateFileA(full, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (h != INVALID_HANDLE_VALUE) {
        if (ReadFile(h, d, sizeof d, &got, NULL) && got > 0x40 && d[0] == 'M' && d[1] == 'Z' && (pe = *(DWORD *)(d + 0x3C)) + 96 < got && !memcmp(d + pe, "PE\0\0", 4)) {
            unsigned ma = *(WORD *)(d + pe + 72), mi = *(WORD *)(d + pe + 74), hm = LOBYTE(LOWORD(v)), hn = HIBYTE(LOWORD(v));
            r = ma > hm || (ma == hm && mi > hn);
        }
        CloseHandle(h);
    }
    if (n < 96) { lstrcpyA(seen[n], b); is[n] = (signed char)r; n++; }
    return r;
}
/* The file of the Windows folder is another one now than the one SHADOW's copy
 * was made from (SHADOW\_REX\ keeps that): an update of the product (measured:
 * Edgeport 3.60 over the USB stack 4.06 went on with IONUSB.EXE of 4.06). */
static int other_orig(const char *full, const char *sd)
{
    char bk[MAX_PATH]; WIN32_FIND_DATAA a, b; HANDLE h;
    if (lstrlenA(sd) + lstrlenA(rex_basename(full)) + 7 >= MAX_PATH) return 0;
    wsprintfA(bk, "%s\\_REX\\%s", sd, rex_basename(full));
    h = FindFirstFileA(bk, &b); if (h == INVALID_HANDLE_VALUE) return 0;
    FindClose(h);
    h = FindFirstFileA(full, &a); if (h == INVALID_HANDLE_VALUE) return 0;
    FindClose(h);
    return !rexl_same_file(&a, &b);
}
/* A file of the Windows folder that RetroExtender has a prepared copy of in
 * its SHADOW folder (REXLDR /SHADOW - files of the Windows folder are never
 * prepared in place): that copy is the one loaded or started.  The files an
 * INF installed there through REXSHIM have one; a DLL of another product gets
 * it when it is first asked for (NT 3.x) or when the system could not load it
 * (force; any system).  Measured on NT 3.1: MSCOREE.DLL, which the .NET
 * Framework puts into the system folder and ReactOS's msi.dll loads - "The
 * procedure entry point InterlockedCompareExchange could not be located in
 * KERNEL32.dll", a message box in the middle of an installation.  NAME as
 * given when there is none. */
static const char *winshadow2_a(const char *name, char *out, int force)
{
    static int have = -1; static char sd[MAX_PATH];
    char full[MAX_PATH], win[MAX_PATH], *fp; int n, miss; DWORD v = GetVersion(), e = GetLastError();
    if (!name || !name[0]) return name;
    if (have < 0) {
        char ldr[MAX_PATH];
        have = 0;
        if (GetEnvironmentVariableA("REX_LDR", ldr, MAX_PATH)) {
            char *q = ldr + lstrlenA(ldr);
            while (q > ldr && q[-1] != '\\') q--;
            *q = 0;
            if (lstrlenA(ldr) + 8 < MAX_PATH) { lstrcpyA(sd, ldr); lstrcatA(sd, "SHADOW"); have = 1; }
        }
    }
    if (!have) return name;
    if (has_dir_a(name)) { if (!GetFullPathNameA(name, MAX_PATH, full, &fp)) return name; }
    else if (!SearchPathA(NULL, name, ".dll", MAX_PATH, full, &fp)) { SetLastError(e); return name; }
    n = lstrlenA(sd);
    if (!rexl_strnicmp(full, sd, n) && full[n] == '\\' && !strchr(full + n + 1, '\\')) {
        /* a program that runs from SHADOW finds the copy itself: still made from the file the Windows folder has now?
         * (USBTRAY.EXE of Edgeport 3.60 got the USBSHARE.DLL of 4.06) */
        char b[MAX_PATH]; int k;
        lstrcpyA(b, full + n + 1);
        for (k = 0; k < 2; k++) {
            int l = (int)(k ? GetWindowsDirectoryA(win, MAX_PATH) : GetSystemDirectoryA(win, MAX_PATH));
            if (l <= 0 || l + lstrlenA(b) + 2 >= MAX_PATH) continue;
            if (win[l - 1] != '\\') lstrcatA(win, "\\");
            lstrcatA(win, b);
            if (GetFileAttributesA(win) != 0xFFFFFFFFUL) break;
        }
        if (k == 2 || GetModuleHandleA(b) || !other_orig(win, sd)) { SetLastError(e); return name; }
        lstrcpyA(full, win);
    }
    if (!rexl_windows_file(full)) return name;            /* a program's: prepared in place */
    if (lstrlenA(sd) + lstrlenA(rex_basename(full)) + 2 >= MAX_PATH) return name;
    lstrcpyA(out, sd); lstrcatA(out, "\\"); lstrcatA(out, rex_basename(full));
    miss = GetFileAttributesA(out) == 0xFFFFFFFFUL;
    if (miss || older_rex(out) || (!cpl_standin(full) && other_orig(full, sd))) {
        static char tried[8][16], again[8][16]; static int nt, na; int i; const char *b = rex_basename(full);
        if (!miss) {                                          /* (once in a process: REXLDR may not get it done) */
            for (i = 0; i < na && i < 8; i++) if (!lstrcmpiA(again[i], b)) break;
            if (i < na && i < 8) goto have_it;
            if (lstrlenA(b) < 16) lstrcpyA(again[na++ & 7], b);
        }
        if (miss) {
            if (!force && ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3)) { SetLastError(e); return name; }
            if (!follow_on() || GetModuleHandleA(b) || lstrlenA(b) > 15 || (force != 2 && !foreign_sys(full) && !cpl_standin(full))) { SetLastError(e); return name; }
            for (i = 0; i < nt; i++) if (!lstrcmpiA(tried[i], b)) { SetLastError(e); return name; }
            if (nt < 8) lstrcpyA(tried[nt++], b);
        }
        if (GetFileAttributesA(full) == 0xFFFFFFFFUL) { SetLastError(e); return name; }
        n = (int)run_ldr("/SHADOW", full);
        rexc_trace("REXLDR /SHADOW", full, (DWORD)n, 0);
        if (GetFileAttributesA(out) == 0xFFFFFFFFUL) { SetLastError(e); return name; }
    }
have_it:
    alt_path(out);
    rexc_trace("the prepared copy of a Windows folder file", out, 0, 0);
    SetLastError(e);
    return out;
}
static const char *winshadow_a(const char *name, char *out) { return winshadow2_a(name, out, 0); }
/* LOAD_WITH_ALTERED_SEARCH_PATH on Windows NT 3.1, which does not know it: the
 * DLLs a DLL loaded by its path imports are looked for in the program's
 * folder, not in the DLL's (measured: MSCOREE loads the CLR's MSCORWKS.DLL
 * that way - "MSVCR80.dll could not be found").  The DLL's folder is added to
 * the end of PATH, the last place the loader looks, once for each folder.
 * It stays there: taking it out again would race with other threads. */
static void alt_path(const char *file)
{
    DWORD v = GetVersion();
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3 || HIBYTE(LOWORD(v)) >= 50 || !file) return;
    path_add(file);
}
static void path_add(const char *file)
{
    static char seen[24][MAX_PATH]; static int n;
    char dir[MAX_PATH], *p; int i, k; DWORD cb, e = GetLastError();
    k = lstrlenA(file);
    if (k >= MAX_PATH || k < 4 || file[1] != ':') return;
    lstrcpyA(dir, file);
    while (k > 0 && dir[k - 1] != '\\') k--;
    if (k < 4) return;
    dir[k - 1] = 0;
    for (i = 0; i < n && i < 24; i++) if (!lstrcmpiA(seen[i], dir)) return;
    if (n >= 24) return;
    lstrcpyA(seen[n++], dir);
    cb = GetEnvironmentVariableA("PATH", NULL, 0);
    p = (char *)HeapAlloc(GetProcessHeap(), 0, cb + MAX_PATH + 4);
    if (p) {
        p[0] = 0;
        if (cb) { GetEnvironmentVariableA("PATH", p, cb + 1); if (p[0]) lstrcatA(p, ";"); }
        lstrcatA(p, dir);
        SetEnvironmentVariableA("PATH", p);
        rexc_trace("PATH: folder of a DLL loaded by its path", dir, 0, 0);
        HeapFree(GetProcessHeap(), 0, p);
    }
    SetLastError(e);
}
/* PATH comes last, after the system folder - and a product may have put a DLL
 * of the same name there, built for a later system (measured on NT 3.1: the
 * .NET Framework 2.0 SP1 setup installs MSVCR80.DLL into it; FUSION.DLL then
 * got that one instead of the prepared copy beside it, "entry point not
 * found", and everything after it crashed).  So on that system the DLLs FILE
 * imports that lie beside it are loaded first, by their paths; what is loaded
 * is taken by its name.  PRE holds them until FILE itself is loaded. */
static void pre_deps(const char *file, PRE *p, int depth)
{
    DWORD v = GetVersion(), e = GetLastError(), sz; HANDLE f, m = NULL; const BYTE *b = NULL; char dir[MAX_PATH], own[MAX_PATH]; int k, i;
    REX_LLA real;
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3 || HIBYTE(LOWORD(v)) >= 50 || !file || file[1] != ':' || depth > 6) return;
    k = lstrlenA(file);
    if (k >= MAX_PATH) return;
    lstrcpyA(dir, file);
    while (k > 0 && dir[k - 1] != '\\') k--;
    if (k < 3) return;
    dir[k] = 0;
    if (GetModuleFileNameA(NULL, own, MAX_PATH) && !rexl_strnicmp(own, dir, k)) {      /* the program's own folder is searched first anyway */
        for (i = k; own[i] && own[i] != '\\'; i++) ;
        if (!own[i]) return;
    }
    real = (REX_LLA)GetProcAddress(GetModuleHandleA("kernel32.dll"), "LoadLibraryExA");
    f = CreateFileA(file, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) { SetLastError(e); return; }
    sz = GetFileSize(f, NULL);
    if (sz != 0xFFFFFFFFUL && sz > 0x200) m = CreateFileMappingA(f, NULL, PAGE_READONLY, 0, 0, NULL);
    if (m) b = (const BYTE *)MapViewOfFile(m, FILE_MAP_READ, 0, 0, 0);
    if (b && real) {
        DWORD pe = *(const DWORD *)(b + 0x3C), va, o, ns, q; const BYTE *sec;
#define OFF_PRE(rva, res) do { DWORD r_ = (rva); (res) = 0; for (q = 0; q < ns; q++) { const BYTE *s_ = sec + 40 * q; DWORD a_ = *(const DWORD *)(s_ + 12), l_ = *(const DWORD *)(s_ + 16); \
        if (r_ >= a_ && r_ - a_ < l_) { (res) = r_ - a_ + *(const DWORD *)(s_ + 20); break; } } if ((res) >= sz) (res) = 0; } while (0)
        if (b[0] == 'M' && b[1] == 'Z' && pe < sz - 0x180 && !memcmp(b + pe, "PE\0\0", 4)) {
            ns = *(const WORD *)(b + pe + 6); sec = b + pe + 24 + *(const WORD *)(b + pe + 20); va = *(const DWORD *)(b + pe + 24 + (*(const WORD *)(b + pe + 24) == 0x20B ? 112 : 96) + 8);
            if (ns > 96 || (DWORD)(sec - b) + 40 * ns > sz) ns = 0;
            OFF_PRE(va, o);
            for (i = 0; va && o && i < 200 && o + 20 * (DWORD)(i + 1) <= sz; i++) {
                const DWORD *d = (const DWORD *)(b + o + 20 * i); DWORD no; const char *nm; char full[MAX_PATH];
                if (!d[3]) break;
                OFF_PRE(d[3], no);
                if (!no) continue;
                nm = (const char *)b + no;
                for (q = 0; no + q < sz && nm[q] && q < 64; q++) ;
                if (no + q >= sz || nm[q] || k + (int)q >= MAX_PATH || GetModuleHandleA(nm)) continue;
                lstrcpyA(full, dir); lstrcatA(full, nm);
                if (GetFileAttributesA(full) == 0xFFFFFFFFUL) continue;
                pre_deps(full, p, depth + 1);
                if (p->n < 32 && !GetModuleHandleA(nm)) {
                    HMODULE h = real(full, NULL, 0);
                    rexc_trace("loaded first, for the DLL that imports it", full, (DWORD)(ULONG_PTR)h, h ? 0 : GetLastError());
                    if (h) p->h[p->n++] = h;
                }
            }
        }
    }
    if (b) UnmapViewOfFile((LPVOID)b);
    if (m) CloseHandle(m);
    CloseHandle(f);
    SetLastError(e);
}
/* does RetroExtender's OPENGL32.DLL lie beside FILE, a DLL loaded by its path?
 * It has the name of one a display driver may have put into NT 3.1's system
 * folder, which comes first: the load does not fail, it gets the wrong one
 * (measured: Minecraft 1.8.9's lwjgl.dll). */
static int gl_beside(const char *file)
{
    char d[MAX_PATH]; int k = file ? lstrlenA(file) : 0; DWORD v = GetVersion();
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3 || HIBYTE(LOWORD(v)) >= 50 || k < 4 || k >= MAX_PATH - 14 || file[1] != ':' || !rexl_soft_gl("OPENGL32.DLL") || GetModuleHandleA("OPENGL32.DLL")) return 0;
    lstrcpyA(d, file);
    while (k > 0 && d[k - 1] != '\\') k--;
    lstrcpyA(d + k, "OPENGL32.DLL");
    return GetFileAttributesA(d) != 0xFFFFFFFFUL && lstrcmpiA(d, file);
}
static void pre_free(PRE *p) { DWORD e = GetLastError(); while (p->n > 0) FreeLibrary(p->h[--p->n]); SetLastError(e); }
/* A DLL loaded by its path without LOAD_WITH_ALTERED_SEARCH_PATH: Windows
 * looks for the DLLs it imports in the program's folder and the system's.
 * What RetroExtender put beside the DLL for this system (a ReactOS or Visual
 * C++ runtime DLL the program itself does not import) is in neither: when the
 * load ends with "module not found" it is tried once more with the DLL's own
 * folder searched too (measured on NT 3.1: Office 2007's OSETUP.DLL imports
 * HLINK.DLL, its setup.exe in the folder above does not). */
static int dll_dir_retry(DWORD f2, int hasdir)
{
    return hasdir && !(f2 & 0xA) && GetLastError() == ERROR_MOD_NOT_FOUND;
}
/* A DLL loaded at run time that is not there, or one it needs: the program
 * is told by the return value.  Windows up to XP put a message box on the
 * screen first ("The dynamic link library x could not be found"), Vista and
 * later do not, and today's programs try DLLs in the knowledge of that. */
static UINT em_on(void) { UINT o = SetErrorMode(SEM_FAILCRITICALERRORS); SetErrorMode(o | SEM_FAILCRITICALERRORS); return o; }
static void em_off(UINT o)
{
    DWORD e = GetLastError(); UINT n = SetErrorMode(o);
    if (n != (o | SEM_FAILCRITICALERRORS)) SetErrorMode(n);       /* the DLL has set its own */
    SetLastError(e);
}
#include "rexdata.h"
/* (error 193 for a prepared DLL: fresh_again, once) */
static int dll_again(LPCSTR name)
{
    char p[MAX_PATH], *fp; int r;
    if (GetLastError() != ERROR_BAD_EXE_FORMAT || !name) return 0;
    r = SearchPathA(NULL, name, ".dll", MAX_PATH, p, &fp) != 0; SetLastError(ERROR_BAD_EXE_FORMAT);
    return r && fresh_again(p);
}
/* Windows NT's LoadLibraryExA turns the name into the one static buffer the thread
 * has (TEB, StaticUnicodeString) and gives ntdll that.  A program that has put a hook
 * on ntdll!LdrLoadDll calls other functions there first (Mozilla's DLL blocklist:
 * SearchPathW, GetModuleHandleW ...); on systems before Windows 7 REXSHIM answers some
 * of them with functions of the "A" kind, which use the same buffer: "USER32.dll" had
 * become "RXUSER32.D" when the loader read it (measured on NT 4.0 SP1: Firefox 115
 * ended with c06d007e, no window).  The "W" function takes the caller's own buffer. */
static HMODULE real_a(REX_LLA real, LPCSTR name, HANDLE h, DWORD f)
{
    static REX_LLW rw; static BOOL (WINAPI *ansi)(void); static int nt = -1; WCHAR w[MAX_PATH * 2];
    if (nt < 0) { rw = (REX_LLW)GetProcAddress(GetModuleHandleA("kernel32.dll"), "LoadLibraryExW"); *(FARPROC *)&ansi = GetProcAddress(GetModuleHandleA("kernel32.dll"), "AreFileApisANSI"); nt = rw && !(GetVersion() & 0x80000000UL); }
    if (nt && name && (!ansi || ansi()) && MultiByteToWideChar(CP_ACP, 0, name, -1, w, MAX_PATH * 2) > 0) return rw(w, h, f);
    return real(name, h, f);
}
/* REX_TRACE: a line before a DLL's own start code runs and one after it, so that a trace that ends in between tells where.  (A tester's
 * ended after XUL.DLL's "TLS index" line: hung or fallen over in there, nobody could say which.)  dlst_watch(), started with the
 * process while tracing, looks after 15, 60 and 180 seconds where such a thread is. */
#define NDLST 16
static struct { char name[MAX_PATH]; volatile LONG used; DWORD since; HANDLE thr; int said; } g_dlst[NDLST];
static int g_dlst_on;
static int dlst_in(const char *name, DWORD f)
{
    int i; DWORD e; const char *b, *q;
    if (!g_dlst_on || !name || (f & 0x62)) return -1;
    e = GetLastError(); for (b = q = name; *q; q++) if (*q == '\\' || *q == '/' || *q == ':') b = q + 1;
    if (GetModuleHandleA(b) || lstrlenA(name) >= MAX_PATH) { SetLastError(e); return -1; }                        /* there already */
    for (i = 0; i < NDLST; i++) if (rexl_cas((long volatile *)&g_dlst[i].used, 1, 0) == 0) break;
    if (i < NDLST) {
        lstrcpyA(g_dlst[i].name, name); g_dlst[i].since = GetTickCount(); g_dlst[i].said = 0; g_dlst[i].thr = NULL;
        DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &g_dlst[i].thr, 0, FALSE, DUPLICATE_SAME_ACCESS);
        InterlockedExchange((LONG *)&g_dlst[i].used, 2); rexc_trace("DLL start in", name, f, 0);
    } else i = -1;
    SetLastError(e); return i;
}
static void dlst_out(int i, HMODULE m)
{
    DWORD e; HANDLE t;
    if (i < 0) return;
    e = GetLastError(); while (rexl_cas((long volatile *)&g_dlst[i].used, 3, 2) != 2) Sleep(1);                    /* (the watcher looks at it) */
    rexc_trace(m ? "DLL start out" : "DLL start out, not loaded", g_dlst[i].name, (DWORD)(ULONG_PTR)m, m ? GetTickCount() - g_dlst[i].since : e);
    t = g_dlst[i].thr; g_dlst[i].thr = NULL; if (t) CloseHandle(t);
    InterlockedExchange((LONG *)&g_dlst[i].used, 0); SetLastError(e);
}
#if !defined(_WIN64)
/* the module an address is in, without the loader's lock, which the thread looked at has */
static int dlst_mod(DWORD a, char *o)
{
    MEMORY_BASIC_INFORMATION mi; const BYTE *peb, *l, *head, *q; DWORD base, off; int i = 0, k, n;
    if (GetVersion() & 0x80000000UL) { char m[64]; if (!modof(a, m, sizeof m, &off)) return 0; wsprintfA(o, "%s+%lx", m, off); return 1; }
    if (!VirtualQuery((LPCVOID)(ULONG_PTR)a, &mi, sizeof mi) || mi.State != MEM_COMMIT || mi.Type != MEM_IMAGE || !(mi.Protect & 0xF0)) return 0;
    base = (DWORD)(ULONG_PTR)mi.AllocationBase; off = a - base; wsprintfA(o, "%08lx+%lx", base, off);
    peb = *(const BYTE **)((const BYTE *)rexc_tib() + 0x30);
    if (IsBadReadPtr(peb, 0x10) || IsBadReadPtr(l = *(const BYTE **)(peb + 0x0C), 0x14)) return 1;
    head = l + 0x0C;
    for (q = *(const BYTE **)head; q != head && i++ < 512 && !IsBadReadPtr(q, 0x34); q = *(const BYTE **)q) if (*(const DWORD *)(q + 0x18) == base) {
        const WCHAR *w = *(const WCHAR **)(q + 0x30); n = *(const USHORT *)(q + 0x2C) / 2; if (n > 40) n = 40;
        if (n > 0 && !IsBadReadPtr(w, (UINT)n * 2)) { for (k = 0; k < n; k++) o[k] = w[k] < 0x80 ? (char)w[k] : '?'; wsprintfA(o + n, "+%lx", off); }
        break;
    }
    return 1;
}
static DWORD WINAPI dlst_watch(LPVOID x)
{
    static const DWORD at[] = { 15000, 60000, 180000 }; static DWORD st[1024]; static char line[MAX_PATH + 100]; char m[120]; int i, k, n; DWORD got, sp; CONTEXT c;
    (void)x;
    for (;;) {
        Sleep(3000);
        for (i = 0; i < NDLST; i++) if (rexl_cas((long volatile *)&g_dlst[i].used, 4, 2) == 2) {
            if (g_dlst[i].thr && g_dlst[i].said < 3 && GetTickCount() - g_dlst[i].since > at[g_dlst[i].said]) {
                g_dlst[i].said++; got = sp = 0;
                if (SuspendThread(g_dlst[i].thr) != 0xFFFFFFFFUL) {
                    memset(&c, 0, sizeof c); c.ContextFlags = CONTEXT_CONTROL;
                    if (GetThreadContext(g_dlst[i].thr, &c)) for (sp = c.Esp, got = 1024; got && IsBadReadPtr((LPCVOID)(ULONG_PTR)sp, got * 4); ) got /= 2;
                    if (got) memcpy(st, (LPCVOID)(ULONG_PTR)sp, got * 4);
                    ResumeThread(g_dlst[i].thr);
                }
                rexc_trace("DLL start still going on", g_dlst[i].name, GetTickCount() - g_dlst[i].since, sp ? c.Eip : 0);
                if (sp && dlst_mod(c.Eip, m)) { wsprintfA(line, "... its thread is at %s", m); rexc_trace(line, NULL, 0, 0); }
                for (k = n = 0; k < (int)got && n < 14; k++) if (dlst_mod(st[k], m)) { wsprintfA(line, "... stack esp+%lx: %s", (DWORD)k * 4, m); rexc_trace(line, NULL, 0, 0); n++; }
            }
            InterlockedExchange((LONG *)&g_dlst[i].used, 2);
        }
    }
}
#endif
static void dlst_go(void)                                       /* the process starts */
{
    char p[4]; DWORD e = GetLastError(), t; HANDLE h;
    if (GetEnvironmentVariableA("REX_TRACE", p, sizeof p) > 0) {
        g_dlst_on = 1;
#if !defined(_WIN64)
        h = CreateThread(NULL, 0, dlst_watch, NULL, 0, &t); if (h) CloseHandle(h);
#else
        (void)h; (void)t;
#endif
    }
    SetLastError(e);
}
/* A DLL asked for at run time that lacks a part: Windows up to XP shows a box ("The dynamic link library ... could not be found"),
 * Windows since Vista says it to the program alone, and the programs of today try for one without fear of it.  What the program or
 * the DLL sets meanwhile stays. */
static UINT box_off(void) { UINT m = SetErrorMode(SEM_FAILCRITICALERRORS); SetErrorMode(m | SEM_FAILCRITICALERRORS); return m; }
static void box_back(UINT m) { UINT n = SetErrorMode(m); if (n != (m | SEM_FAILCRITICALERRORS)) SetErrorMode(n); }
static HMODULE try_a(REX_LLA real, LPCSTR name, HANDLE h, DWORD f)
{
    UINT em = box_off(); int s = dlst_in(name, f); void *mk = ldr_mark(); HMODULE m = real_a(real, name, h, f);
    if (!m) { ldr_sweep(mk); if (dll_again(name)) { mk = ldr_mark(); m = real_a(real, name, h, f); if (!m) ldr_sweep(mk); } }
    dlst_out(s, m); { DWORD e = GetLastError(); box_back(em); SetLastError(e); } return m;
}
static HMODULE try_w(REX_LLW real, LPCWSTR name, HANDLE h, DWORD f)
{
    void *mk; HMODULE m; char dn[MAX_PATH]; int s; UINT em = box_off();
    if (!name || !WideCharToMultiByte(CP_ACP, 0, name, -1, dn, MAX_PATH, NULL, NULL)) dn[0] = 0;
    s = dn[0] ? dlst_in(dn, f) : -1; mk = ldr_mark(); m = real(name, h, f);
    if (!m) {
        ldr_sweep(mk);
        if (GetLastError() == ERROR_BAD_EXE_FORMAT && name) {
            char a[MAX_PATH]; int n = WideCharToMultiByte(CP_ACP, 0, name, -1, a, MAX_PATH, NULL, NULL);
            SetLastError(ERROR_BAD_EXE_FORMAT);
            if (n && dll_again(a)) { mk = ldr_mark(); m = real(name, h, f); if (!m) ldr_sweep(mk); }
        }
    }
    dlst_out(s, m);
    { DWORD e = GetLastError(); box_back(em); SetLastError(e); }
    return m;
}
static LONG fcx_now(void);        /* below: the exception a DLL's start ended in (REX_TRACE) */
static void fcx_tell(LONG since);
static HMODULE load_ex_a(LPCSTR name, HANDLE h, DWORD f);
static HMODULE load_ex_w(LPCWSTR name, HANDLE h, DWORD f);
/* A DLL of RetroExtender's RT\ folder asked for by its path: that is how a COM
 * server among them is registered (DirectShow's, windowscodecs.dll).  After an
 * update of RetroExtender the copy there is still the old one; asked for by
 * name (rt_dll) it is made again, by its path the old one went on for good
 * (measured with REXMEDIA.DLL on NT 3.1). */
static void rt_fresh(const char *name)
{
    char own[MAX_PATH], ini[MAX_PATH], keys[1024], v[40]; const char *q; int k, n;
    if (!name || name[0] == 0 || name[1] != ':') return;
    k = (int)GetEnvironmentVariableA("REX_LDR", own, MAX_PATH - 24);
    if (k <= 0 || k >= MAX_PATH - 24) return;
    while (k > 0 && own[k - 1] != '\\') k--;
    lstrcpyA(own + k, "RT\\"); n = k + 3;
    if (lstrlenA(name) <= n || rexl_strnicmp(name, own, n)) return;
    for (q = name + n; *q; q++) if (*q == '\\' || *q == '/') return;
    if (q - (name + n) >= 40 || GetModuleHandleA(name + n) || (GetFileAttributesA(name) != 0xFFFFFFFFUL && !older_rex(name))) return;
    lstrcpyA(ini, own); lstrcpyA(ini + k, "ROSRT\\ROSRT.INI");
    keys[0] = keys[1] = 0; GetPrivateProfileStringA("file", NULL, "", keys, sizeof keys - 1, ini);      /* WINCODEC.DLL is windowscodecs.dll */
    for (q = keys; *q; q += lstrlenA(q) + 1)
        if (GetPrivateProfileStringA("file", q, "", v, sizeof v, ini) && !lstrcmpiA(v, name + n)) break;
    k = (int)run_ldr("/RT", *q ? q : name + n);
    rexc_trace("REXLDR /RT (loaded by its path)", name, (DWORD)k, 0);
}
static void rt_fresh_w(LPCWSTR name)
{
    char a[MAX_PATH]; int i;
    if (!name || !name[0] || name[1] != ':') return;
    for (i = 0; name[i] && i < MAX_PATH - 1 && name[i] < 0x80; i++) a[i] = (char)name[i];
    a[i] = 0;
    if (!name[i]) rt_fresh(a);
}
#include "rexdirs.h"
static int api_set_a(LPCSTR n);
/* A packaged program (MSIX) finds the DLLs of its package before those of the
 * system, wherever in the package its EXE lies (Notepad\Notepad.exe and the
 * riched20.dll beside the manifest).  Windows does that from the package's
 * identity; here the folder is looked for once. */
static int pkg_dll(const char *name, char *buf)
{
    static char dir[MAX_PATH]; static int known; int i, k, up, dot = 0; char p[MAX_PATH], lb[MAX_PATH * 2]; DWORD e = GetLastError();
    if (!known) {
        i = (int)GetModuleFileNameA(NULL, p, MAX_PATH - 16); if (i >= MAX_PATH - 16) i = 0; p[i] = 0;
        for (up = 0; up < 4 && i > 3; up++) {
            while (i > 0 && p[i - 1] != '\\') i--;
            if (i < 3) break;
            lstrcpyA(p + i, "REXAPPX.XML"); k = GetFileAttributesA(p) != 0xFFFFFFFFUL; p[i] = 0;
            if (k) { if (up) lstrcpyA(dir, p); break; }           /* (beside the EXE: every system looks there first) */
            p[--i] = 0;
        }
        known = 1;
    }
    if (!dir[0] || !name) { SetLastError(e); return 0; }
    for (i = 0; name[i]; i++) if (name[i] == '\\' || name[i] == '/' || name[i] == ':') break; else if (name[i] == '.') dot = 1;
    k = !name[i] && lstrlenA(dir) + i + 5 < MAX_PATH && !GetModuleHandleA(name);
    if (k) { lstrcpyA(buf, dir); lstrcatA(buf, name); if (!dot) lstrcatA(buf, ".dll"); if (GetFileAttributesA(buf) == 0xFFFFFFFFUL) { k = lfn_dll_a(buf, lb) && lstrlenA(lb) < MAX_PATH; if (k) lstrcpyA(buf, lb); } }
    SetLastError(e); return k;
}
/* the file the search flags mean; 1: *m is the answer already */
static int lls_go(LPCSTR *name, DWORD *f, char *buf, HMODULE *m)                          /* buf: MAX_PATH */
{
    DWORD asked = *f, eff = *f; char al[MAX_PATH]; const char *r;
    if (!(*f & 0x1F62) && pkg_dll(*name, buf)) { *name = buf; return 0; }
    switch (lls_find(*name, f, buf, &eff)) {
    case 1: *name = buf; return 0;
    case 2:                                          /* RetroExtender's DLL for one this system has not is one of the system's */
        if ((eff & (LLS_SYS | LLS_DEF)) || api_set_a(*name)) {      /* ... and an API set is found from everywhere */
            if ((*m = net_rt(*name, *f)) != NULL) return 1;
            r = (*f & 0x62) ? *name : ros_alias_a(*name, *f, al);
            if (r == al) { lstrcpyA(buf, al); *name = buf; return 0; }
            if ((*m = ll_standin(*name, *f)) != NULL) return 1;
        }
        rexc_trace("LoadLibrary: in none of the folders asked for", *name, ERROR_MOD_NOT_FOUND, asked);
        SetLastError(ERROR_MOD_NOT_FOUND);
        return 1;
    case 3: SetLastError(ERROR_INVALID_PARAMETER); *m = NULL; return 1;
    }
    return 0;
}
/* the end of every load.  It worked: the caller sees no error of ours, and who
 * wants to know of new DLLs is told.  NT 3.1 has "device not functioning" (31)
 * for a file another program keeps for itself: what opening it says instead. */
static HMODULE ll_done(HMODULE m, DWORD e, UINT o, const char *name)
{
    if (!m && name && GetLastError() == ERROR_GEN_FAILURE) {
        char lb[MAX_PATH * 2]; HANDLE t = CreateFileA(lfn_a(name, lb) ? lb : name, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
        if (t != INVALID_HANDLE_VALUE) { CloseHandle(t); SetLastError(ERROR_GEN_FAILURE); } else if (GetLastError() == ERROR_FILE_NOT_FOUND) SetLastError(ERROR_GEN_FAILURE);
    }
    em_off(o);
    if (m) { dlls_changed(); calls_go(); SetLastError(e); }
    return m;
}
/* "\\\\?\\C:\\..." and "\\\\?\\UNC\\server\\...": the path without what only says
 * "take it as it is".  Node.js loads every module of native code (.node) by
 * such a name; the loaders of the older systems and the long names of NT 3.1's
 * FAT know the plain one (measured: VS Code 1.83, error 126 for the first of
 * them, and no window).  buf: MAX_PATH */
static LPCSTR noprefix_a(LPCSTR n, char *buf)
{
    if ((GetVersion() & 0x80000000UL) && rexsep_at(n) && lstrlenA(n) < MAX_PATH) { lstrcpyA(buf, n); return rexsep_one(buf); }      /* "C:\\\\dir\\x.dll" (rexsep.h) */
    if (!n || n[0] != '\\' || n[1] != '\\' || n[2] != '?' || n[3] != '\\') return n;
    if (n[4] && n[5] == ':' && n[6] == '\\') return n + 4;
    if (rexl_strnicmp(n + 4, "UNC\\", 4) || lstrlenA(n) >= MAX_PATH) return n;
    buf[0] = buf[1] = '\\'; lstrcpyA(buf + 2, n + 8);
    return buf;
}
static LPCWSTR noprefix_w(LPCWSTR n, WCHAR *buf)
{
    if (!n || n[0] != '\\' || n[1] != '\\' || n[2] != '?' || n[3] != '\\') return n;
    if (n[4] && n[5] == ':' && n[6] == '\\') return n + 4;
    if ((n[4] | 32) != 'u' || (n[5] | 32) != 'n' || (n[6] | 32) != 'c' || n[7] != '\\' || lstrlenW(n) >= MAX_PATH) return n;
    buf[0] = buf[1] = '\\'; memcpy(buf + 2, n + 8, (SIZE_T)(lstrlenW(n + 8) + 1) * sizeof(WCHAR));
    return buf;
}
/* What LoadLibrary gave for a name when that is another file than the one asked
 * for (a stand-in, a runtime DLL from RT\\, RXCOMCTL): GetModuleHandle finds it
 * under the same name from then on, with or without the path.  Chromium loads
 * <system folder>\\uxtheme.dll and pins it with GetModuleHandleEx and that
 * path; there was none, and GetProcAddress(NULL, 135) is function 135 of the
 * program itself (measured: VS Code 1.83 on NT 3.1, access violation at once). */
typedef struct { HMODULE m; char *n, *file; } ASKED;
static ASKED g_asked[96]; static LONG g_askedn, g_askedb;
static int asked_name(const char *n, char *o)            /* as it is compared: with its extension; 0: too long */
{
    int i, dot = 0;
    for (i = 0; n[i]; i++) { if (i >= MAX_PATH - 5) return 0; o[i] = n[i] == '/' ? '\\' : n[i]; if (n[i] == '.') dot = 1; else if (n[i] == '\\' || n[i] == '/' || n[i] == ':') dot = 0; }
    o[i] = 0; if (!dot) lstrcpyA(o + i, ".dll");
    return i;
}
static void asked_note(const char *n, HMODULE m, DWORD f)
{
    char a[MAX_PATH], file[MAX_PATH]; const char *b, *q, *fb; int i, k; DWORD e = GetLastError(); char *z;
    if (!m || !n || (f & 0x62) || !asked_name(n, a) || !(k = (int)GetModuleFileNameA(m, file, MAX_PATH)) || k >= MAX_PATH) { SetLastError(e); return; }
    for (b = q = a; *q; q++) if (*q == '\\' || *q == ':') b = q + 1;
    for (fb = q = file; *q; q++) if (*q == '\\' || *q == ':') fb = q + 1;
    if (b == a ? ll_same(b, fb) : ll_same(a, file)) { SetLastError(e); return; }                 /* the file itself: the loader knows it */
    for (i = 0; i < 96 && i < g_askedn; i++) if (g_asked[i].n && ll_same(g_asked[i].n, a)) { if (g_asked[i].m == m && ll_same(g_asked[i].file, file)) { SetLastError(e); return; } break; }
    k = lstrlenA(a) + 1; z = (char *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)(k + lstrlenA(file) + 1));
    if (z) {
        lstrcpyA(z, a); lstrcpyA(z + k, file);
        while (InterlockedExchange(&g_askedb, 1)) Sleep(0);                                      /* (InterlockedIncrement tells only the sign on NT 3.x) */
        if (i >= g_askedn) i = (int)g_askedn;                                                    /* (a name given something else now keeps its place) */
        if (i < 96) { g_asked[i].m = NULL; g_asked[i].file = z + k; g_asked[i].n = z; g_asked[i].m = m; if (i == g_askedn) g_askedn = i + 1; z = NULL; }
        InterlockedExchange(&g_askedb, 0); if (z) HeapFree(GetProcessHeap(), 0, z);
    }
    SetLastError(e);
}
static HMODULE asked_module(const char *n)
{
    char a[MAX_PATH], file[MAX_PATH]; int i, k; HMODULE m; DWORD e;
    if (!g_askedn || !n || !asked_name(n, a)) return NULL;
    e = GetLastError();
    for (i = 0; i < 96 && i < g_askedn; i++)
        if ((m = g_asked[i].m) != NULL && ll_same(g_asked[i].n, a)) {
            k = (int)GetModuleFileNameA(m, file, MAX_PATH);                                      /* still there? */
            SetLastError(e);
            return k && k < MAX_PATH && ll_same(file, g_asked[i].file) ? m : NULL;
        }
    SetLastError(e);
    return NULL;
}
/* "sub\\x.dll", ".\\x.dll": Windows takes such a name from the current folder,
 * then from the program's.  The loader of NT 3.x puts it behind every folder it
 * searches, the program's first - and there REXCORE had not prepared it (the
 * set-up of Visual C# 2008: ".\\HtmlLite.dll", in its own folder and in the
 * one it was started from).  1: out is the file, with its whole path. */
static int rel_name(const char *n, char *out)
{
    char t[MAX_PATH + 8], *fp; int i, k, dot = 0, L; DWORD a;
    if (!n || !n[0] || n[0] == '\\' || n[0] == '/' || n[1] == ':' || !has_dir_a(n) || (L = lstrlenA(n)) >= MAX_PATH - 8) return 0;
    for (i = L; i > 0 && n[i - 1] != '\\' && n[i - 1] != '/'; i--) if (n[i - 1] == '.') dot = 1;
    for (k = 0; k < 2; k++) {
        if (k) { i = (int)GetModuleFileNameA(NULL, t, MAX_PATH); while (i > 0 && t[i - 1] != '\\') i--; if (i <= 0 || i + L > MAX_PATH) return 0; } else i = 0;
        lstrcpyA(t + i, n); if (!dot) lstrcatA(t, ".dll");
        a = GetFullPathNameA(t, MAX_PATH, out, &fp);
        if (a && a < MAX_PATH && (a = GetFileAttributesA(out)) != 0xFFFFFFFFUL && !(a & FILE_ATTRIBUTE_DIRECTORY)) return 1;
    }
    return 0;
}
/* A module that is only data has no name before Windows 2000: REXSHIM is told where it came from (shimapi390.c: large
 * resources, which are read from the original file) */
static void datamod(HMODULE m, LPCWSTR w, LPCSTR a, DWORD f)
{
    typedef void (WINAPI *P)(HMODULE, LPCWSTR); P p; WCHAR b[MAX_PATH]; DWORD v = GetVersion(), e = GetLastError();
    if (!m || !(f & 0x62) || (v & 0x80000000UL) || LOBYTE(LOWORD(v)) > 5) return;
    if (!w) { if (!a || !MultiByteToWideChar(CP_ACP, 0, a, -1, b, MAX_PATH)) return; w = b; }
    p = g_shim || (g_shim = LoadLibraryA("REXSHIM.DLL")) != NULL ? (P)GetProcAddress(g_shim, "RexDataModule") : NULL;
    if (p) p(m, w);
    SetLastError(e);
}
/* While a process ends, NT's LoadLibrary hands out the DLLs that are still there and its FreeLibrary does nothing.  Windows
 * 98 has run a DLL's "the process ends" code and starts the DLL once more when somebody asks for it by its name after
 * that, with what it left behind (OLEAUT32.DLL, asked for by a C++ destructor in Firefox's XUL.DLL: "This program has
 * performed an illegal operation" after its set-up; probe oaload.c).  The exit code says that the end has begun. */
static int ending9x(void)
{
    DWORD c = STILL_ACTIVE;
    return (GetVersion() & 0x80000000UL) && GetExitCodeProcess(GetCurrentProcess(), &c) && c != STILL_ACTIVE;
}
HMODULE WINAPI rexc_GetModuleHandleA(LPCSTR n);
HMODULE WINAPI rexc_GetModuleHandleW(LPCWSTR n);
HMODULE WINAPI rexc_LoadLibraryExA(LPCSTR name, HANDLE h, DWORD f)
{
    DWORD e = GetLastError(), f0 = f; UINT o; HMODULE m = NULL; char nb[MAX_PATH], fb[MAX_PATH], rn[MAX_PATH]; int n; LPCSTR want; char pb[MAX_PATH];
    name = noprefix_a(name, pb); n = name ? lstrlenA(name) : 0;
    while (n > 0 && name[n - 1] == ' ') n--;         /* "kernel32  " */
    if (!n) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    if (name[n] && n < MAX_PATH) { memcpy(nb, name, (size_t)n); nb[n] = 0; name = nb; }
    if (!(f & 0x62) && ending9x() && (m = rexc_GetModuleHandleA(name)) != NULL) { SetLastError(e); return m; }
    o = em_on(); want = name;
    if (rel_name(name, rn)) name = rn;
    if (!lls_go(&name, &f, fb, &m)) { rt_fresh(name); m = load_ex_a(name, h, f); }
    asked_note(want, m, f0); datamod(m, NULL, name, f0);
    return ll_done(m, e, o, name);
}
HMODULE WINAPI rexc_LoadLibraryExW(LPCWSTR name, HANDLE h, DWORD f)
{
    DWORD e = GetLastError(), f0 = f; UINT o; HMODULE m = NULL; WCHAR nb[MAX_PATH]; char an[MAX_PATH], fb[MAX_PATH], rn[MAX_PATH]; LPCSTR a = an; int n, i; WCHAR pb[MAX_PATH];
    name = noprefix_w(name, pb); n = name ? lstrlenW(name) : 0;
    while (n > 0 && name[n - 1] == ' ') n--;
    if (!n) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    if (name[n] && n < MAX_PATH) { memcpy(nb, name, (size_t)n * sizeof(WCHAR)); nb[n] = 0; name = nb; }
    if (!(f & 0x62) && ending9x() && (m = rexc_GetModuleHandleW(name)) != NULL) { SetLastError(e); return m; }
    for (i = 0; name[i] && i < MAX_PATH - 1 && name[i] < 0x80; i++) an[i] = (char)name[i];
    an[i] = 0; i = !name[i];                         /* (the search is done with ANSI names: a name with other letters goes on as it is) */
    o = em_on();
    if (i && rel_name(an, rn)) a = rn;
    if (!i || !lls_go(&a, &f, fb, &m)) {
        if (i && a != an && MultiByteToWideChar(CP_ACP, 0, a, -1, nb, MAX_PATH)) name = nb;
        rt_fresh_w(name); m = load_ex_w(name, h, f);
    }
    if (i) asked_note(an, m, f0);
    datamod(m, name, NULL, f0);
    return ll_done(m, e, o, i ? a : NULL);
}
/* The file of an API set (api-ms-win-crt-runtime-l1-1-0.dll beside a program):
 * forwarders only, no code.  NT 3.1 does not load such a file (ERROR_BAD_EXE_
 * FORMAT, measured with Firefox 115's) - there the DLL it stands for is given
 * at once, elsewhere when the file did not load.  Asked by the name the program
 * used: on NT 3.1's FAT the file itself is called API-M~17.DLL. */
static int api_set_a(LPCSTR n)
{
    LPCSTR b;
    if (!n) return 0;
    for (b = n; *n; n++) if (*n == '\\' || *n == '/' || *n == ':') b = n + 1;
    return !rexl_strnicmp(b, "api-ms-win-", 11) || !rexl_strnicmp(b, "ext-ms-win-", 11);
}
static HMODULE api_set_31(LPCSTR asked, DWORD f)
{
    DWORD v = GetVersion();
    return !(f & 0x62) && !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3 && HIBYTE(LOWORD(v)) < 50 && api_set_a(asked) ? ll_standin(asked, f) : NULL;
}
/* the file of a DLL that is loaded and known by this bare long name (long_note) */
static int lfn_loaded_a(const char *n, char *out)
{
    DWORD e = GetLastError(), k; HMODULE m = g_nlong ? long_loaded(n) : NULL;
    k = m ? GetModuleFileNameA(m, out, MAX_PATH) : 0;
    SetLastError(e);
    return k && k < MAX_PATH;
}
/* A system DLL of later Windows versions that a set-up has put on this older one
 * under a name of its own: a program shown Windows 7 asks for the later name (WPF's
 * 3D rasteriser: RGB9RAST.DLL belongs to Windows Vista, RGB9RAST_2.DLL is what the
 * .NET Framework 3.0 installs before it). */
static const char *older_name(const char *n) { return n && (!lstrcmpiA(n, "RGB9Rast.dll") || !lstrcmpiA(n, "RGB9Rast")) ? "RGB9Rast_2.dll" : NULL; }
/* ... and where neither is there (the .NET Framework 4.5 and later bring none: Windows Vista
 * has it) and Direct3D is REXDX: that one rasterises itself and takes any (d3d9.c). */
static HMODULE own_rast(const char *n)
{
    char f[MAX_PATH]; HMODULE m = older_name(n) ? GetModuleHandleA("REXDX.DLL") : NULL;
    return m && GetModuleFileNameA(m, f, MAX_PATH) ? LoadLibraryA(f) : NULL;
}
static HMODULE load_ex_a(LPCSTR name, HANDLE h, DWORD f)
{
    static REX_LLA real = NULL;
    char sys[MAX_PATH], nbuf[MAX_PATH]; PRE pre; LPCSTR asked = name; HMODULE as = api_set_31(name, f); LONG fx = fcx_now();
    if (as) return as;
    if (!real) real = (REX_LLA)GetProcAddress(GetModuleHandleA("kernel32.dll"), "LoadLibraryExA");
    if (!real) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return NULL; }
    if (name && (f & 0x62) && data_own()) {                 /* as a data file, on a system that loads it for good (rexdata.h) */
        WCHAR wn[MAX_PATH]; HMODULE d; int i = MultiByteToWideChar(CP_ACP, 0, name, -1, wn, MAX_PATH);
        if (i) { d = data_load_w(wn); if (!d) { DWORD e = GetLastError(); rexc_trace("LoadLibrary failed", name, e, f); SetLastError(e); } return d; }
    }
    { HMODULE n = net_rt(name, f); if (n) return n; }
    /* NT 3.1's LoadLibrary writes into the name it is given: a name in a
     * read-only section (a delay-load descriptor's "USER32.dll") failed with
     * ERROR_NOACCESS (measured: Firefox 115's mozglue on NT 3.1) */
    if (name && lstrlenA(name) < MAX_PATH) { lstrcpyA(nbuf, name); name = nbuf; }
    pre.n = 0;
    if (!(f & 0x62)) { char shb[MAX_PATH]; const char *s2 = ros_alias_a(name, f, shb) == shb ? name : winshadow_a(name, shb); if (s2 == shb) { lstrcpyA(nbuf, shb); name = nbuf; pre_deps(name, &pre, 0); } }
    {
        DWORD f2; HMODULE r; char abuf[MAX_PATH], lb[MAX_PATH * 2];
        if ((f & 0x800) && !(f & 0x1100) && name && !has_dir_a(name) && ll_flags(f, 0) != f) {
            UINT n = GetSystemDirectoryA(sys, MAX_PATH - 2);
            if (n && n + lstrlenA(name) + 2 < MAX_PATH) { sys[n] = '\\'; lstrcpyA(sys + n + 1, name); name = sys; }
            f2 = ll_flags(f, 0);              /* a full system path: nothing else needed */
        } else f2 = ll_flags(f, has_dir_a(name));
        /* the ReactOS DLL beside the program, also for a system folder path
         * the system has no file for (after LOAD_LIBRARY_SEARCH_SYSTEM32 above) */
        name = ros_alias_a(name, f, abuf);
        if (name && !has_dir_a(name) && !(f & 0x62) && lfn_loaded_a(name, lb)) name = lb;     /* one that is loaded already, by its long name */
        else if (name && (has_dir_a(name) ? lfn_dll_a(name, lb) : lfn_search_a(name, lb)) && lstrlenA(lb) < MAX_PATH) name = lb;    /* NT 3.1 FAT long names */
        if (name == abuf) f2 = ll_flags(f, 1);
        follow_pre_dll_a(name, f2);
        if (!(f & 0x62)) { char ub[MAX_PATH]; const char *u = inuse_of(name, ub); if (u) { lstrcpyA(nbuf, u); name = nbuf; } }
        { char tb[MAX_PATH]; if (name && !(f & 0x62) && loaded_twin(name, tb)) { lstrcpyA(nbuf, tb); name = nbuf; } }
        if ((f2 & 8) && !(f2 & 2) && name && has_dir_a(name)) { alt_path(name); pre_deps(name, &pre, 0); }
        else if (!(f & 0x62) && gl_beside(name)) pre_deps(name, &pre, 0);
        r = try_a(real, name, h, f2);
        /* the oldest systems know only some flags (NT 3.1: no ALTERED_SEARCH_PATH) */
        if (!r && f2 > 3) r = try_a(real, name, h, f2 & 3);
        if (!r && name && dll_dir_retry(f2, has_dir_a(name))) {
            alt_path(name); pre_deps(name, &pre, 0);
            r = try_a(real, name, h, f2 | 8);
            if (!r) r = try_a(real, name, h, f2 & 3);
        }
        if (!r && follow_dll_a(name)) { r = try_a(real, name, h, f2); if (!r && f2 > 3) r = try_a(real, name, h, f2 & 3); }
        if (!r && !(f & 0x62)) { DWORD e = GetLastError(); char fb[MAX_PATH]; if (winshadow2_a(name, fb, 1) == fb) { pre_deps(fb, &pre, 0); r = try_a(real, fb, h, f2 & 3); if (!r && dll_dir_retry(f2, 1)) { alt_path(fb); r = try_a(real, fb, h, f2 & 3); } } if (!r) SetLastError(e); }
        pre_free(&pre);
        if (!r && older_name(asked)) r = load_ex_a(older_name(asked), h, f);
        if (!r) r = own_rast(asked);
        if (!r) { DWORD e = GetLastError(); r = ll_standin(api_set_a(asked) ? asked : name, f2); if (!r) { rexc_trace("LoadLibrary failed", name, e, f); fcx_tell(fx); SetLastError(e); } }
        if (r && asked && !(f & 0x62)) long_note(asked, r);
        return (f & 0x22) ? r : shadow_of(r);          /* not for data / image-resource loads */
    }
}
/* Petite's unpacker (BASS.DLL, many games) calls this with a stack that is
 * not at a multiple of 4 - it has pushed the flags as 16 bits.  The kernel of
 * Windows NT 3.1 refuses structures at such an address, so that no file could
 * be opened: every DLL not loaded yet was "not found" (measured). */
#if defined(__WATCOMC__) && !defined(_WIN64)
extern HMODULE al_call(void *f, const void *a);
#pragma aux al_call = "mov ebx, esp" "and esp, -4" "push edx" "call eax" "mov esp, ebx" parm [eax] [edx] value [eax] modify [ebx ecx edx];
static HMODULE WINAPI loadlib_a(LPCSTR name) { return rexc_LoadLibraryExA(name, NULL, 0); }
HMODULE WINAPI rexc_LoadLibraryA(LPCSTR name) { return ((ULONG_PTR)&name & 3) ? al_call((void *)loadlib_a, name) : rexc_LoadLibraryExA(name, NULL, 0); }
#else
HMODULE WINAPI rexc_LoadLibraryA(LPCSTR name) { return rexc_LoadLibraryExA(name, NULL, 0); }
#endif
/* GetModuleHandle of a DLL the program has as a ReactOS alias (RXCOMCTL.DLL
 * for COMCTL32.DLL): the alias.  Delphi's CommCtrl takes TaskDialogIndirect
 * from GetModuleHandle("comctl32.dll") - none on NT 3.1, so HxD's language
 * choice (a task dialog) never came up and HxD started it again for ever. */
static HMODULE alias_module(const char *n)
{
    char al[MAX_PATH]; const char *r, *b;
    if (!n || has_dir_a(n)) return NULL;
    r = ros_alias_a(n, 0, al);
    if (r != al) return vcrt_short(n, al) ? GetModuleHandleA(al) : NULL;       /* (beside a DLL in another folder) */
    for (b = al + lstrlenA(al); b > al && b[-1] != '\\'; b--) ;
    return GetModuleHandleA(b);
}
/* GetModuleHandle of an API set: the DLL it stands for, once that is loaded.
 * Programs built with today's Visual C++ ask for api-ms-win-core-synch-l1-2-0
 * and take what they find there; a set nobody knows is not there. */
static HMODULE standin_module(const char *n);
/* The program's COMCTL32 is RXCOMCTL.DLL, also where the system's own one is in
 * the process as well (NT 4.0, Windows 95: SHELL32 and COMDLG32 bring it) -
 * LoadLibrary gives the program that one too.  HxD looked for the flat scroll
 * bars in the system's. */
static HMODULE alias_loaded(const char *n)
{
    char al[16]; int i, k;
    for (i = 0; n[i] && n[i] != '.'; i++) if (n[i] == '\\' || n[i] == '/' || n[i] == ':') return NULL;
    /* (three letters are enough: Office 2007 asks for "msi" and, told that it is not loaded, never asks the installer where its
     * parts are - "There is not enough memory or disk space to run Word" on Windows 2000) */
    if (i < 3 || i > 32 || (n[i] && lstrcmpiA(n + i, ".dll"))) return NULL;
    al[0] = 'R'; al[1] = 'X';
    for (k = 0; k < i && k < 6; k++) al[2 + k] = n[k];
    lstrcpyA(al + 2 + k, ".DLL");
    return GetModuleHandleA(al);
}
static HMODULE api_set_module(const char *n)
{
    char b[80]; const char *h; int i, k = lstrlenA(n); HMODULE m;
    if (has_dir_a(n) || k > 74) return NULL;
    if (!api_set_a(n)) return standin_module(n);
    lstrcpyA(b, n); for (i = 0; b[i] && b[i] != '.'; i++) ;
    if (!b[i]) lstrcpyA(b + i, ".dll");
    if (!rexl_strnicmp(b, "api-ms-win-crt-", 15)) return GetModuleHandleA("ucrtbase.dll");
    if (synch_set(b)) return synch_mod(0);
    h = rex_set_host(b);
    if (!h) return NULL;
    if (h[0] == 'K' || h[0] == 'k') return GetModuleHandleA("kernel32.dll");
    m = GetModuleHandleA(h);
    if (!m) m = alias_module(h);
    return m ? m : standin_module(h);
}
/* ... and of a DLL this system lacks, once the program has loaded it: what it got */
static HMODULE standin_module(const char *n)
{
    char b[80]; int i, k = lstrlenA(n);
    if (k > 74) return NULL;
    lstrcpyA(b, n); for (i = 0; b[i] && b[i] != '.'; i++) ;
    if (!b[i]) lstrcpyA(b + i, ".dll");
    for (i = 0; i < REX_MISSING_DLL_COUNT; i++) if (g_standin_got[i] && ll_same(b, REX_MISSING_DLLS[i][0])) return g_standin_got[i];
    return NULL;
}
/* ---- a program on a CD: where it is ----------------------------------------
 * Its prepared copy runs from RetroExtender's folder (rexcd.h).  To the
 * program it is still the file on the CD: GetModuleFileName gives that path,
 * for the program and for DLLs of its folder, a path asked for in
 * GetModuleHandle is looked up both ways, and the command line names it. */
static char g_home[MAX_PATH], g_twin[MAX_PATH]; static int g_homen, g_twinn;
static void cmd_home(void)                               /* a command line that begins with the copy's path (ShellExecute's) */
{
    char *a = GetCommandLineA(); int q = a && *a == '"', n = q, k, l, m;
    char f[MAX_PATH]; LPWSTR w;
    if (!a || rexl_strnicmp(a + q, g_twin, g_twinn)) return;
    for (k = n + g_twinn; a[k] && (q ? a[k] != '"' : a[k] != ' '); k++) ;
    l = k - n - g_twinn; if (l <= 0 || g_homen > g_twinn || g_homen + l >= MAX_PATH) return;
    memcpy(f, g_home, (size_t)g_homen); memcpy(f + g_homen, a + n + g_twinn, (size_t)l);
    m = lstrlenA(a + k) + 1; memcpy(a + n, f, (size_t)(g_homen + l)); memmove(a + n + g_homen + l, a + k, (size_t)m);
    if (GetVersion() & 0x80000000UL) return;               /* (REXUNI makes its own from this one) */
    w = GetCommandLineW(); m = lstrlenW(w); if (!w || !MultiByteToWideChar(CP_ACP, 0, a, -1, w, m + 1)) return;
}
static void home_init(void)
{
    char f[MAX_PATH + 12]; int n; HANDLE h; DWORD got = 0;
    n = (int)GetModuleFileNameA(NULL, f, MAX_PATH); if (n <= 0 || n >= MAX_PATH) return;
    while (n > 0 && f[n - 1] != '\\') n--;
    if (n < 14 || rexl_strnicmp(f + n - 13, "\\CD\\", 4)) return;
    f[n] = 0; lstrcpyA(g_twin, f); lstrcpyA(f + n, "HOME.TXT");
    h = CreateFileA(f, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return;
    if (!ReadFile(h, g_home, MAX_PATH - 1, &got, NULL)) got = 0;
    CloseHandle(h);
    while (got && (g_home[got - 1] == '\r' || g_home[got - 1] == '\n')) got--;
    g_home[got] = 0;
    if (got < 3 || g_home[got - 1] != '\\') { g_home[0] = 0; return; }
    g_homen = (int)got; g_twinn = n; cmd_home();
    rexc_trace("a program on a CD: its folder", g_home, 0, 0);
}
/* the path of a file of the copy's folder as the program is to see it; 0: as it is */
/* f with the folder of file "from" in place of that of file "to"; 0: it is in another folder, or there is no such file */
static int cd_swap(const char *f, const char *from, const char *to, int there, char *out)
{
    int a = (int)(rex_basename(from) - from), b = (int)(rex_basename(to) - to); const char *q;
    if (!a || !b || rexl_strnicmp(f, from, a)) return 0;
    for (q = f + a; *q; q++) if (*q == '\\') return 0;
    if (b + (int)(q - f) - a >= MAX_PATH) return 0;
    memcpy(out, to, (size_t)b); lstrcpyA(out + b, f + a);
    return !there || GetFileAttributesA(out) != 0xFFFFFFFFUL;
}
/* A DLL the program loaded from another folder of the CD (cd_note): it is told that path, too.  Office 2007's set-up looks for its
 * files beside the DLL it loaded from Enterprise.WW ("a required file is either corrupted or not available", Windows 2000). */
static int cddll_path(const char *f, char *out, int back)
{
    int i; for (i = 0; i < g_ncdt; i++) if (back ? cd_swap(f, g_cdt[i].file, g_cdt[i].twin, 0, out) : cd_swap(f, g_cdt[i].twin, g_cdt[i].file, 1, out)) return 1;
    return 0;
}
static int home_path(const char *f, char *out)
{
    const char *q; if (!g_homen || rexl_strnicmp(f, g_twin, g_twinn)) return g_ncdt ? cddll_path(f, out, 0) : 0;
    for (q = f + g_twinn; *q; q++) if (*q == '\\') return 0;
    if (g_homen + (int)(q - f) - g_twinn >= MAX_PATH) return 0;
    lstrcpyA(out, g_home); lstrcpyA(out + g_homen, f + g_twinn);
    return GetFileAttributesA(out) != 0xFFFFFFFFUL;         /* (not the runtime beside the copy) */
}
static int twin_path(const char *f, char *out)             /* the other way */
{
    const char *q; if (!g_homen || rexl_strnicmp(f, g_home, g_homen)) return g_ncdt ? cddll_path(f, out, 1) : 0;
    for (q = f + g_homen; *q; q++) if (*q == '\\') return 0;
    if (g_twinn + (int)(q - f) - g_homen >= MAX_PATH) return 0;
    lstrcpyA(out, g_twin); lstrcpyA(out + g_twinn, f + g_homen);
    return 1;
}
/* everywhere else REXSHIM's answer (shimapi227.c): the long name on NT 3.1's
 * FAT drives, the error of later systems for a buffer that is too small */
static FARPROC shim_modname(const char *n)
{
    if (g_shim == NULL) g_shim = LoadLibraryA("REXSHIM.DLL");
    return g_shim && p_GetProcAddress ? p_GetProcAddress(g_shim, n) : NULL;
}
DWORD WINAPI rexc_GetModuleFileNameA(HMODULE m, LPSTR b, DWORD n)
{
    typedef DWORD (WINAPI *P)(HMODULE, LPSTR, DWORD); static P real; char t[MAX_PATH], o[MAX_PATH]; DWORD r, k;
    if (!real) { real = (P)shim_modname("GetModuleFileNameA"); if (!real) real = GetModuleFileNameA; }
    if (!(g_homen || g_ncdt) || !b || !n || (r = GetModuleFileNameA(m, t, MAX_PATH)) == 0 || r >= MAX_PATH || !home_path(t, o)) return real(m, b, n);
    k = (DWORD)lstrlenA(o);
    if (k >= n) { memcpy(b, o, n); b[n - 1] = 0; SetLastError(ERROR_INSUFFICIENT_BUFFER); return n; }
    memcpy(b, o, k + 1); SetLastError(0);
    return k;
}
DWORD WINAPI rexc_GetModuleFileNameW(HMODULE m, LPWSTR b, DWORD n)
{
    typedef DWORD (WINAPI *P)(HMODULE, LPWSTR, DWORD); static P real; char t[MAX_PATH], o[MAX_PATH]; WCHAR w[MAX_PATH]; DWORD r, k;
    if (!real && (GetVersion() & 0x80000000UL)) { if (g_uni == NULL) g_uni = LoadLibraryA("REXUNI.DLL"); if (g_uni) real = (P)p_GetProcAddress(g_uni, "GetModuleFileNameW"); }
    if (!real) real = (P)shim_modname("GetModuleFileNameW");
    if (!real) real = GetModuleFileNameW;
    if (!(g_homen || g_ncdt) || !b || !n || (r = GetModuleFileNameA(m, t, MAX_PATH)) == 0 || r >= MAX_PATH || !home_path(t, o) || !MultiByteToWideChar(CP_ACP, 0, o, -1, w, MAX_PATH)) return real(m, b, n);
    k = (DWORD)lstrlenW(w);
    if (k >= n) { memcpy(b, w, n * sizeof(WCHAR)); b[n - 1] = 0; SetLastError(ERROR_INSUFFICIENT_BUFFER); return n; }
    memcpy(b, w, (k + 1) * sizeof(WCHAR)); SetLastError(0);
    return k;
}
/* a DLL this system has not, asked for by its path in the system folder and in
 * the process under another path (imported, or loaded by its name); WS2_32 is
 * there with WSOCK32, as on every system that has both, REXDW is DWRITE */
static HMODULE absent_module(const char *n)
{
    char sys[MAX_PATH]; const char *b = n; HMODULE m; int i; UINT sl;
    if (has_dir_a(n)) {
        sl = GetSystemDirectoryA(sys, sizeof sys);
        if (!sl || sl >= sizeof sys || rexl_strnicmp(n, sys, (int)sl) || (n[sl] != '\\' && n[sl] != '/') || has_dir_a(n + sl + 1) || GetFileAttributesA(n) != 0xFFFFFFFFUL) return NULL;
        b = n + sl + 1;
        if ((m = asked_module(b)) != NULL || (m = GetModuleHandleA(b)) != NULL || (m = alias_module(b)) != NULL || (m = standin_module(b)) != NULL) return m;
    }
    for (i = 0; i < REX_ALT_DLL_COUNT; i++) {
        const char *w = REX_ALT_DLLS[i][0], *t = REX_ALT_DLLS[i][1]; char x[64]; int k = lstrlenA(b);
        if (k > 58) return NULL;
        lstrcpyA(x, b); if (k < 4 || lstrcmpiA(x + k - 4, ".dll")) lstrcpyA(x + k, ".dll");
        if (ll_same(x, w)) return i == 0 || !rexl_strnicmp(t, "REXDW", 5) ? GetModuleHandleA(t) : NULL;
    }
    return NULL;
}
HMODULE WINAPI rexc_GetModuleHandleA(LPCSTR n)
{
    char pb[MAX_PATH]; HMODULE m; n = noprefix_a(n, pb); m = n ? alias_loaded(n) : NULL;
    if (!m && n && has_dir_a(n)) m = asked_module(n);
    if (m) return shadow_of(m);
    m = GetModuleHandleA(n);
    if (!m && n && (g_homen || g_ncdt)) { char t[MAX_PATH]; if (twin_path(n, t)) m = GetModuleHandleA(t); }
    if (!m && n) { DWORD e = GetLastError(); m = alias_module(n); if (!m) m = lfn_module(n); if (!m) m = api_set_module(n); if (!m) m = asked_module(n); if (!m) m = absent_module(n); if (!m) SetLastError(e); }
    return n ? shadow_of(m) : m;
}
HMODULE WINAPI rexc_GetModuleHandleW(LPCWSTR n)
{
    HMODULE m; WCHAR pb[MAX_PATH]; n = noprefix_w(n, pb);
    if (n) {
        char b[MAX_PATH]; int k;
        for (k = 0; n[k] && k < MAX_PATH - 1 && n[k] < 0x80; k++) b[k] = (char)n[k];
        b[k] = 0;
        if (!n[k] && ((k < 40 && (m = alias_loaded(b)) != NULL) || (has_dir_a(b) && (m = asked_module(b)) != NULL))) return shadow_of(m);
    }
    m = GetModuleHandleW(n);
    if (!m && n) {
        char a[MAX_PATH]; int i; DWORD e = GetLastError();
        for (i = 0; n[i] && i < MAX_PATH - 1; i++) a[i] = (char)(n[i] < 0x80 ? n[i] : '_');
        a[i] = 0;
        if (g_homen || g_ncdt) { char t[MAX_PATH]; if (twin_path(a, t) && (m = GetModuleHandleA(t)) != NULL) return m; }
        m = alias_module(a);
        if (!m && !n[i]) m = lfn_module(a);
        if (!m && !n[i]) m = api_set_module(a);
        if (!m && !n[i]) m = asked_module(a);
        if (!m && !n[i]) m = absent_module(a);
        if (!m) SetLastError(e);
    }
    return n ? shadow_of(m) : m;
}
/* FreeLibrary of a shadow export image (ExportTables=1) frees the DLL it
 * stands for: NT 3.1's loader, given an address that is no module, faulted */
/* Windows NT 3.1: the start code of a DLL that goes now hears of it here, not in the system's FreeLibrary.  There it runs with
 * the loader's lock, a kernel object that NT 3.1 also takes for every critical section that is made or deleted and for each
 * question for a module or a function (later systems have locks of their own for these).  InstallShield's script engine lets go
 * of ISRT.DLL, that one of a COM object of the window thread, and the window thread, with the call in hand, deleted a critical
 * section: both waited for ever, and no set-up of InstallShield 6 came to its end.  If another thread has loaded the DLL again
 * in the meantime, it is started again. */
static void detach_first(HMODULE m)
{
#if !defined(_WIN64)
    typedef BOOL (WINAPI *EP)(HINSTANCE, DWORD, LPVOID); BYTE *p, *head, *e; DWORD v = GetVersion(), n = 0; EP ep;
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3 || HIBYTE(LOWORD(v)) >= 50 || !m) return;
#if defined(__WATCOMC__)
    p = rexc_peb();
#else
    __asm__("movl %%fs:0x30,%0" : "=r"(p));
#endif
    if (!p || !(p = *(BYTE **)(p + 0x0C))) return;
    head = p + 0x0C;
    for (e = *(BYTE **)head; e != head && n < 1024; e = *(BYTE **)e, n++) {
        if (!e || IsBadReadPtr(e, 0x3C)) return;
        if (*(HMODULE *)(e + 0x18) != m) continue;
        ep = *(EP *)(e + 0x1C);
        if (*(WORD *)(e + 0x38) != 1 || !ep || (*(DWORD *)(e + 0x34) & 0x7004) != 0x4004) return;      /* others use it, or it is coming or going */
        *(EP *)(e + 0x1C) = NULL;
        ep((HINSTANCE)m, DLL_PROCESS_DETACH, NULL);
        if (*(WORD *)(e + 0x38) > 1) { ep((HINSTANCE)m, DLL_PROCESS_ATTACH, NULL); *(EP *)(e + 0x1C) = ep; }
        return;
    }
#else
    (void)m;
#endif
}
BOOL WINAPI rexc_FreeLibrary(HMODULE m) { BOOL r = TRUE; if (!data_free(m) && !ending9x()) { m = shadow_real(m); detach_first(m); r = FreeLibrary(m); } if (r) dlls_changed(); return r; }
static HMODULE load_ex_w(LPCWSTR name, HANDLE h, DWORD f)
{
    static REX_LLW real = NULL;
    WCHAR sys[MAX_PATH], nbuf[MAX_PATH]; PRE pre; char asked[MAX_PATH]; HMODULE as; int an0 = 0; LONG fx = fcx_now();
    while (name && name[an0] && name[an0] < 128 && an0 < MAX_PATH - 1) { asked[an0] = (char)name[an0]; an0++; }     /* (see the A form) */
    asked[name && !name[an0] ? an0 : 0] = 0;
    if ((as = api_set_31(asked, f)) != NULL) return as;
    pre.n = 0;
    if (!real) {
        if (GetVersion() & 0x80000000UL) {
            if (g_uni == NULL) g_uni = LoadLibraryA("REXUNI.DLL");
            if (g_uni) real = (REX_LLW)GetProcAddress(g_uni, "LoadLibraryExW");
        }
        if (!real) real = (REX_LLW)GetProcAddress(GetModuleHandleA("kernel32.dll"), "LoadLibraryExW");
        if (!real) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return NULL; }
    }
    if (name && (f & 0x62) && data_own()) {                 /* as a data file (see the A form) */
        HMODULE d = data_load_w(name);
        if (!d) { DWORD e = GetLastError(); char a8[MAX_PATH]; a8[0] = 0; WideCharToMultiByte(CP_ACP, 0, name, -1, a8, MAX_PATH, NULL, NULL); a8[MAX_PATH - 1] = 0; rexc_trace("LoadLibrary failed", a8, e, f); SetLastError(e); }
        return d;
    }
    if (name && !(f & 0x62)) {
        char an[40]; int i; HMODULE n;
        for (i = 0; name[i] && i < 39 && name[i] < 0x80; i++) an[i] = (char)name[i];
        an[i] = 0;
        if (!name[i] && (n = net_rt(an, f)) != NULL) return n;
    }
    if (name && lstrlenW(name) < MAX_PATH) { lstrcpyW(nbuf, name); name = nbuf; }   /* see the A form */
    if (name && !(f & 0x62)) {   /* the prepared copy of a Windows folder file (see the A form) */
        char an[MAX_PATH], shb[MAX_PATH]; int i;
        for (i = 0; name[i] && i < MAX_PATH - 1 && name[i] < 0x80; i++) an[i] = (char)name[i];
        an[i] = 0;
        /* (first RetroExtender's own beside the program: its MSFTEDIT.DLL asked for "riched20.dll", got NT 3.51's 2.0 and had no class RICHEDIT50W - Inno Setup's licence was empty) */
        if (!name[i] && ros_alias_a(an, f, shb) != shb && winshadow_a(an, shb) == shb) { for (i = 0; shb[i] && i < MAX_PATH - 1; i++) nbuf[i] = (WCHAR)(BYTE)shb[i]; nbuf[i] = 0; name = nbuf; pre_deps(shb, &pre, 0); }
    }
    if (name && !has_dir_w(name) && lstrlenW(name) < 40) {   /* the ReactOS alias (see ros_alias_a) */
        char an[48], ab[MAX_PATH]; const char *r2; int i;
        for (i = 0; name[i] && i < 47; i++) an[i] = (char)(name[i] < 0x80 ? name[i] : '_');
        an[i] = 0;
        r2 = ros_alias_a(an, f, ab);
        if (r2 == ab) { for (i = 0; ab[i] && i < MAX_PATH - 1; i++) nbuf[i] = (WCHAR)(BYTE)ab[i]; nbuf[i] = 0; name = nbuf; }
    }
    {
        DWORD f2; HMODULE r;
        if ((f & 0x800) && !(f & 0x1100) && name && !has_dir_w(name) && ll_flags(f, 0) != f) {
            UINT n = GetSystemDirectoryW(sys, MAX_PATH - 2);
            int L = 0; while (name[L]) L++;
            if (n && n + (UINT)L + 2 < MAX_PATH) { sys[n] = '\\'; memcpy(sys + n + 1, name, (L + 1) * sizeof(WCHAR)); name = sys; }
            f2 = ll_flags(f, 0);
        } else f2 = ll_flags(f, has_dir_w(name));
        if (name && has_dir_w(name)) {         /* a system folder path: the ReactOS DLL beside the program (see the A form) */
            char an[MAX_PATH], ab[MAX_PATH]; const char *r2; int i;
            for (i = 0; name[i] && i < MAX_PATH - 1 && name[i] < 0x80; i++) an[i] = (char)name[i];
            an[i] = 0;
            if (!name[i]) {
                r2 = ros_alias_a(an, f, ab);
                if (r2 == ab) { for (i = 0; ab[i] && i < MAX_PATH - 1; i++) nbuf[i] = (WCHAR)(BYTE)ab[i]; nbuf[i] = 0; name = nbuf; f2 = ll_flags(f, 1); }
            }
        }
        if (name) {                            /* NT 3.1 FAT long names (as the A form): an NSIS plug-in "nsDialogs.dll" */
            char an[MAX_PATH], lb[MAX_PATH * 2]; int i;
            for (i = 0; name[i] && i < MAX_PATH - 1 && name[i] < 0x80; i++) an[i] = (char)name[i];
            an[i] = 0;
            if (!name[i] && ((!has_dir_a(an) && !(f & 0x62) && lfn_loaded_a(an, lb)) || (has_dir_a(an) ? lfn_dll_a(an, lb) : lfn_search_a(an, lb))) && lstrlenA(lb) < MAX_PATH) {
                for (i = 0; lb[i]; i++) nbuf[i] = (WCHAR)(BYTE)lb[i];
                nbuf[i] = 0; name = nbuf;
            }
        }
        if (name && follow_on()) {
            char a8[MAX_PATH]; int k = 0;
            while (name[k] && k < MAX_PATH - 1 && name[k] < 128) { a8[k] = (char)name[k]; k++; }
            a8[k] = 0;
            if (!name[k]) {
                char ub[MAX_PATH]; const char *u;
                follow_pre_dll_a(a8, f2);
                if (!(f & 0x62) && (u = inuse_of(a8, ub)) != NULL) { for (k = 0; u[k]; k++) nbuf[k] = (WCHAR)(BYTE)u[k]; nbuf[k] = 0; name = nbuf; }
            }
        }
        if (name && !(f & 0x62) && has_dir_w(name)) {
            char a8[MAX_PATH], tb[MAX_PATH]; int k = 0;
            while (name[k] && k < MAX_PATH - 1 && name[k] < 128) { a8[k] = (char)name[k]; k++; }
            a8[k] = 0;
            if (!name[k] && loaded_twin(a8, tb)) { for (k = 0; tb[k]; k++) nbuf[k] = (WCHAR)(BYTE)tb[k]; nbuf[k] = 0; name = nbuf; }
        }
        if ((f2 & 8) && !(f2 & 2) && name && has_dir_w(name)) {
            char a8[MAX_PATH]; int k = 0;
            while (name[k] && k < MAX_PATH - 1 && name[k] < 128) { a8[k] = (char)name[k]; k++; }
            a8[k] = 0;
            if (!name[k]) { alt_path(a8); pre_deps(a8, &pre, 0); }
        } else if (name && !(f & 0x62) && has_dir_w(name)) {
            char a8[MAX_PATH]; int k = 0;
            while (name[k] && k < MAX_PATH - 1 && name[k] < 128) { a8[k] = (char)name[k]; k++; }
            a8[k] = 0;
            if (!name[k] && gl_beside(a8)) pre_deps(a8, &pre, 0);
        }
        r = try_w(real, name, h, f2);
        if (!r && f2 > 3) r = try_w(real, name, h, f2 & 3);
        if (!r && name && dll_dir_retry(f2, has_dir_w(name))) {
            char a8[MAX_PATH]; int k = 0;
            while (name[k] && k < MAX_PATH - 1 && name[k] < 128) { a8[k] = (char)name[k]; k++; }
            a8[k] = 0;
            if (!name[k]) { alt_path(a8); pre_deps(a8, &pre, 0); }
            r = try_w(real, name, h, f2 | 8);
            if (!r) r = try_w(real, name, h, f2 & 3);
        }
        if (!r && name) {
            DWORD e = GetLastError(); char a8[MAX_PATH]; int k = 0;
            while (name[k] && k < MAX_PATH - 1 && name[k] < 128) { a8[k] = (char)name[k]; k++; }
            a8[k] = 0;
            if (!name[k] && follow_dll_a(a8)) { r = try_w(real, name, h, f2); if (!r && f2 > 3) r = try_w(real, name, h, f2 & 3); if (!r) e = GetLastError(); }
            if (!r && !name[k] && !(f & 0x62)) {        /* a Windows folder file the system cannot load (see the A form) */
                char fb[MAX_PATH];
                if (winshadow2_a(a8, fb, 1) == fb) {
                    HMODULE (WINAPI *lla)(LPCSTR, HANDLE, DWORD) = (HMODULE (WINAPI *)(LPCSTR, HANDLE, DWORD))GetProcAddress(GetModuleHandleA("kernel32.dll"), "LoadLibraryExA");
                    pre_deps(fb, &pre, 0);
                    r = lla ? try_a(lla, fb, h, f2 & 3) : NULL;
                    if (!r && lla && dll_dir_retry(f2, 1)) { alt_path(fb); r = try_a(lla, fb, h, f2 & 3); }
                }
            }
            pre_free(&pre);
            if (!r && older_name(asked)) r = load_ex_a(older_name(asked), h, f);
        if (!r) r = own_rast(asked);
            if (!r && !name[k]) r = ll_standin(api_set_a(asked) ? asked : a8, f2);
            if (!r) { rexc_trace("LoadLibrary failed", a8, e, f); fcx_tell(fx); SetLastError(e); }
        }
        pre_free(&pre);
        if (r && asked[0] && !(f & 0x62)) long_note(asked, r);
        return (f & 0x22) ? r : shadow_of(r);
    }
}
HMODULE WINAPI rexc_LoadLibraryW(LPCWSTR name) { return rexc_LoadLibraryExW(name, NULL, 0); }

/* UTF-8 (CP_UTF8, 65001): Windows NT 3.1 / 3.5 code-page conversion knows
 * only the ANSI / OEM / installed code pages.  When the host refuses
 * CP_UTF8 the conversion is done here (UTF-16 surrogate pairs included,
 * MB_ERR_INVALID_CHARS honoured); every other code page goes to the host. */
typedef int (WINAPI *REX_MB2W)(UINT, DWORD, LPCSTR, int, LPWSTR, int);
typedef int (WINAPI *REX_W2MB)(UINT, DWORD, LPCWSTR, int, LPSTR, int, LPCSTR, LPBOOL);
static REX_MB2W g_mb2w; static REX_W2MB g_w2mb; static int g_utf8_host = -1, g_utf7_host = 1, g_cp3_host = 1, g_cp42_host = 1;
static void conv_init(void)
{
    HMODULE k = GetModuleHandleA("kernel32.dll");
    if (!g_mb2w) g_mb2w = (REX_MB2W)GetProcAddress(k, "MultiByteToWideChar");
    if (!g_w2mb) g_w2mb = (REX_W2MB)GetProcAddress(k, "WideCharToMultiByte");
    if (g_utf8_host < 0) {
        WCHAR w[2];
        g_cp3_host = g_mb2w && g_mb2w(3, 0, "a", 1, w, 2) == 1;
        g_cp42_host = g_mb2w && g_mb2w(42, 0, "a", 1, w, 2) == 1;
        g_utf7_host = g_mb2w && g_mb2w(65000, 0, "a", 1, w, 2) == 1;
        g_utf8_host = g_mb2w && g_mb2w(65001, 0, "a", 1, w, 2) == 1;
    }
}
/* CP_THREAD_ACP (3, Windows 2000): the ANSI code page of the thread's locale.
 * ATL 7 and later convert every string with it; without it CComBSTR(char *)
 * throws (measured on NT 3.1: the .NET Framework 2.0 SP1 setup). */
static UINT thread_cp(void)
{
    typedef int (WINAPI *PA)(LCID, LCTYPE, LPSTR, int); typedef int (WINAPI *PW)(LCID, LCTYPE, LPWSTR, int); typedef LCID (WINAPI *PL)(void); typedef BOOL (WINAPI *PV)(UINT);
    HMODULE k = GetModuleHandleA("kernel32.dll");
    PA la = (PA)GetProcAddress(k, "GetLocaleInfoA"); PW lw = (PW)GetProcAddress(k, "GetLocaleInfoW");      /* (NT 3.1 has the W one only) */
    PL tl = (PL)GetProcAddress(k, "GetThreadLocale"); PV vc = (PV)GetProcAddress(k, "IsValidCodePage");
    char b[8]; WCHAR w[8]; UINT cp = 0; int i; LCID l = tl ? tl() : GetUserDefaultLCID();
    b[0] = 0;
    if (!la || la(l, 0x1004 /* LOCALE_IDEFAULTANSICODEPAGE */, b, sizeof b) <= 0) {
        b[0] = 0;
        if (lw && lw(l, 0x1004, w, 8) > 0) for (i = 0; i < 8 && (b[i] = (char)w[i]) != 0; i++) ;
        b[7] = 0;
    }
    for (i = 0; b[i] >= '0' && b[i] <= '9'; i++) cp = cp * 10 + (UINT)(b[i] - '0');
    return cp && vc && vc(cp) ? cp : CP_ACP;
}
/* CP_SYMBOL (42, Windows 2000): 20h - FFh are U+F020 - U+F0FF */
static int sym_to_w(const unsigned char *s, int n, LPWSTR d, int cap)
{
    int i;
    if (n < 0) { n = 0; while (s[n]) n++; n++; }
    if (!cap) return n;
    if (n > cap) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return 0; }
    for (i = 0; i < n; i++) d[i] = (WCHAR)(s[i] < 0x20 ? s[i] : 0xF000 + s[i]);
    return n;
}
static int w_to_sym(LPCWSTR s, int n, LPSTR d, int cap)
{
    int i;
    if (n < 0) { n = 0; while (s[n]) n++; n++; }
    for (i = 0; i < n; i++) if (s[i] >= 0x20 && (s[i] < 0xF020 || s[i] > 0xF0FF)) { SetLastError(1113 /* ERROR_NO_UNICODE_TRANSLATION */); return 0; }
    if (!cap) return n;
    if (n > cap) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return 0; }
    for (i = 0; i < n; i++) d[i] = (char)(s[i] & 0xFF);
    return n;
}
/* A sequence that is no character - a wrong first byte, an overlong form
 * (C0 80), half of a surrogate pair (ED A0 80), more than 10FFFF - gives U+FFFD
 * for each byte that cannot be the beginning of one, as since Windows Vista. */
static int utf8_to_w(DWORD fl, const unsigned char *s, int n, LPWSTR d, int cap)
{
    int i = 0, o = 0;
    if (n < 0) { n = 0; while (s[n]) n++; n++; }
    while (i < n) {
        unsigned c = s[i], cp, need, k, lo = 0x80, hi = 0xBF; int bad = 0;
        if (c < 0x80) { cp = c; need = 0; }
        else if (c >= 0xC2 && c <= 0xDF) { cp = c & 0x1F; need = 1; }
        else if (c >= 0xE0 && c <= 0xEF) { cp = c & 0x0F; need = 2; if (c == 0xE0) lo = 0xA0; else if (c == 0xED) hi = 0x9F; }
        else if (c >= 0xF0 && c <= 0xF4) { cp = c & 0x07; need = 3; if (c == 0xF0) lo = 0x90; else if (c == 0xF4) hi = 0x8F; }
        else { cp = 0; need = 0; bad = 1; }
        for (k = 1; k <= need; k++) {
            if (i + (int)k >= n || s[i + k] < lo || s[i + k] > hi) { bad = 1; need = k - 1; break; }
            cp = (cp << 6) | (s[i + k] & 0x3F); lo = 0x80; hi = 0xBF;
        }
        if (bad) { if (fl & 8) { SetLastError(1113 /* ERROR_NO_UNICODE_TRANSLATION */); return 0; } cp = 0xFFFD; }
        i += (int)need + 1;
        if (cp >= 0x10000) {
            if (d) { if (o + 2 > cap) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return 0; }
                     cp -= 0x10000; d[o] = (WCHAR)(0xD800 + (cp >> 10)); d[o + 1] = (WCHAR)(0xDC00 + (cp & 0x3FF)); }
            o += 2;
        } else {
            if (d) { if (o + 1 > cap) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return 0; } d[o] = (WCHAR)cp; }
            o++;
        }
    }
    return o;
}
static int w_to_utf8(DWORD fl, LPCWSTR s, int n, unsigned char *d, int cap)
{
    int i = 0, o = 0;
    if (n < 0) { n = 0; while (s[n]) n++; n++; }
    while (i < n) {
        unsigned cp = s[i++], len, k;
        unsigned char b[4];
        if (cp >= 0xD800 && cp < 0xDC00 && i < n && s[i] >= 0xDC00 && s[i] < 0xE000)
            cp = 0x10000 + ((cp - 0xD800) << 10) + (s[i++] - 0xDC00);
        else if (cp >= 0xD800 && cp < 0xE000) { if (fl & 0x80) { SetLastError(1113); return 0; } cp = 0xFFFD; }      /* WC_ERR_INVALID_CHARS */
        if (cp < 0x80) { b[0] = (unsigned char)cp; len = 1; }
        else if (cp < 0x800) { b[0] = (unsigned char)(0xC0 | (cp >> 6)); b[1] = (unsigned char)(0x80 | (cp & 0x3F)); len = 2; }
        else if (cp < 0x10000) { b[0] = (unsigned char)(0xE0 | (cp >> 12)); b[1] = (unsigned char)(0x80 | ((cp >> 6) & 0x3F)); b[2] = (unsigned char)(0x80 | (cp & 0x3F)); len = 3; }
        else { b[0] = (unsigned char)(0xF0 | (cp >> 18)); b[1] = (unsigned char)(0x80 | ((cp >> 12) & 0x3F)); b[2] = (unsigned char)(0x80 | ((cp >> 6) & 0x3F)); b[3] = (unsigned char)(0x80 | (cp & 0x3F)); len = 4; }
        if (d) { if (o + (int)len > cap) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return 0; } for (k = 0; k < len; k++) d[o + k] = b[k]; }
        o += (int)len;
    }
    return o;
}
/* UTF-7 (CP_UTF7, 65000; Windows NT 4.0 and 98): letters as they are, the rest
 * as UTF-16 in base 64 between "+" and "-".  After Wine 11.0's
 * dlls/kernelbase/locale.c (LGPL 2.1 or later), its answers to broken text
 * included. */
static int b64_of(int c)
{
    return c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52 : c == '+' ? 62 : c == '/' ? 63 : -1;
}
static int utf7_to_w(const unsigned char *s, int n, LPWSTR d, int cap)
{
    int i = 0, o = 0, off = 0; DWORD pair = 0; WCHAR w; int have;
    if (n < 0) { n = 0; while (s[n]) n++; n++; }
    while (i < n) {
        if (s[i] != '+') { w = s[i++]; have = 1; }
        else {
            if (++i >= n) break;
            if (s[i] == '-') { w = '+'; i++; have = 1; }                              /* a plus sign: "+-" */
            else {
                have = 0;
                do {
                    int v;
                    if (s[i] == '-') { i++; off = 0; break; }
                    if (s[i] >= 0x80) break;                                          /* (what was begun is kept then, as Windows does it) */
                    v = b64_of(s[i]);
                    if (v < 0) { off = 0; break; }
                    pair = (pair << 6) | (DWORD)v; off += 6;
                    if (off >= 16) {
                        if (cap) { if (o >= cap) goto full; d[o] = (WCHAR)(pair >> (off - 16)); }
                        o++; off -= 16;
                    }
                    i++;
                } while (i < n);
            }
        }
        if (have) { if (cap) { if (o >= cap) goto full; d[o] = w; } o++; }
    }
    return o;
full:
    SetLastError(ERROR_INSUFFICIENT_BUFFER);
    return 0;
}
static int plain7(WCHAR c)                                      /* written as it is */
{
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == 0 || c == 9 || c == 10 || c == 13 || c == ' ' ||
           c == '\'' || c == '(' || c == ')' || c == ',' || c == '-' || c == '.' || c == '/' || c == ':' || c == '?';
}
static int w_to_utf7(LPCWSTR s, int n, LPSTR d, int cap)
{
    static const char B[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    int i = 0, o = 0;
#define OUT7(c) do { if (cap) { if (o >= cap) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return 0; } d[o] = (char)(c); } o++; } while (0)
    if (n < 0) { n = 0; while (s[n]) n++; n++; }
    while (i < n) {
        if (s[i] == '+') { OUT7('+'); OUT7('-'); i++; }
        else if (plain7(s[i])) { OUT7(s[i]); i++; }
        else {
            unsigned off = 0; DWORD pair = 0;
            OUT7('+');
            while (i < n && !plain7(s[i]) && s[i] != '+') {                        /* (a "+" ends it: "+-" outside) */
                pair = (pair << 16) | s[i]; off += 16; i++;
                while (off >= 6) { off -= 6; OUT7(B[(pair >> off) & 0x3F]); }
            }
            if (off) { if (cap && o + 1 >= cap) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return 0; } OUT7(B[(pair << (6 - off)) & 0x3F]); }     /* (not without room for the "-") */
            OUT7('-');
        }
    }
    return o;
#undef OUT7
}
/* The other one-byte code pages (rexsbcs.h): a Windows NT 3.1, 3.5x or 95 has
 * only those of its own language, and a program that reads a Turkish or
 * Russian text got nothing.  Only a page the system refuses is done here. */
#include "../common/rexsbcs.h"
static int own_page(UINT cp)
{
    static char known[sizeof rexsb_cp / sizeof *rexsb_cp]; typedef BOOL (WINAPI *PV)(UINT); PV vc; int i;      /* 1 the system's, 2 ours */
    if (cp < 400 || (i = rexsb_find(cp)) < 0) return -1;
    if (!known[i]) { vc = (PV)GetProcAddress(GetModuleHandleA("kernel32.dll"), "IsValidCodePage"); known[i] = (char)(!vc || vc(cp) ? 1 : 2); }
    return known[i] == 2 ? i : -1;
}
static int page_to_w(int p, DWORD fl, const unsigned char *s, int n, LPWSTR d, int cap)
{
    int i; WCHAR w;
    if (n < 0) { n = 0; while (s[n]) n++; n++; }
    if (fl & 8) for (i = 0; i < n; i++) if (s[i] && !rexsb_to(p, s[i])) { SetLastError(1113 /* ERROR_NO_UNICODE_TRANSLATION */); return 0; }
    if (!cap) return n;
    for (i = 0; i < n && i < cap; i++) { w = rexsb_to(p, s[i]); d[i] = (WCHAR)(w || !s[i] ? w : 0xFFFD); }
    if (n > cap) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return 0; }
    return n;
}
static int w_to_page(int p, DWORD fl, LPCWSTR s, int n, LPSTR d, int cap, LPCSTR def, LPBOOL used)
{
    int i, c; char x = def && *def ? *def : '?';
    if (used) *used = FALSE;
    if (n < 0) { n = 0; while (s[n]) n++; n++; }
    if (cap && n > cap) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return 0; }
    for (i = 0; i < n; i++) {
        if ((c = rexsb_from(p, s[i])) < 0) { if (fl & 0x80) { SetLastError(1113); return 0; } if (used) *used = TRUE; c = (unsigned char)x; }
        if (cap) d[i] = (char)c;
    }
    return n;
}
/* The two-byte code pages (rexdbcs.h: Japanese, Chinese, Korean).  Their tables are in ROSRT\REXDBCS.DAT, mapped when
 * a program first asks for one the system refuses.  Measured: AOMEI's set-up converts the names of its script functions
 * with page 936; on Windows NT 3.1 all of them were empty ("Cannot Import EXPANDCONSTANT"). */
#include "../common/rexdbcs.h"
#define DBPAGES ((int)(sizeof rexdb_cp / sizeof *rexdb_cp) - 1)
static const BYTE *g_dbf; static WORD *g_dbr[DBPAGES];
static const BYTE *db_file(void)
{
    static int said; char f[MAX_PATH]; int k; HANDLE h, m; DWORD z; const BYTE *p;
    if (g_dbf || said) return g_dbf;
    k = (int)GetEnvironmentVariableA("REX_LDR", f, MAX_PATH - 20);
    if (k <= 0 || k >= MAX_PATH - 20) return NULL;
    while (k > 0 && f[k - 1] != '\\') k--;
    lstrcpyA(f + k, "ROSRT\\REXDBCS.DAT");
    h = CreateFileA(f, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) { said = 1; rexc_trace("two-byte code pages: no file", f, GetLastError(), 0); return NULL; }
    z = GetFileSize(h, NULL); m = CreateFileMappingA(h, NULL, PAGE_READONLY, 0, 0, NULL); CloseHandle(h);
    p = m ? (const BYTE *)MapViewOfFile(m, FILE_MAP_READ, 0, 0, 0) : NULL; if (m) CloseHandle(m);
    if (p && (z < 12 + 40 * DBPAGES || memcmp(p, "REXDBCS1", 8) || *(const DWORD *)(p + 8) != DBPAGES)) { UnmapViewOfFile((LPVOID)p); p = NULL; }
    if (!p) { said = 1; return NULL; }
    g_dbf = p;
    return p;
}
typedef struct { WORD cp, tabs, dfl, udfl, tdfl, tudfl; BYTE lead[12]; DWORD sb, ix, tab, nex; } DBHEAD;
#define DBH(p) ((const DBHEAD *)(g_dbf + 12) + (p))
static int own_dbcs(UINT cp)
{
    static char known[DBPAGES]; typedef BOOL (WINAPI *PV)(UINT); PV vc; int i; DWORD e;
    if (cp < 932 || (i = rexdb_find(cp)) < 0) return -1;
    if (!known[i]) {
        e = GetLastError(); vc = (PV)GetProcAddress(GetModuleHandleA("kernel32.dll"), "IsValidCodePage");
        if (vc && !vc(cp) && !db_file()) { SetLastError(e); return -1; }
        known[i] = (char)(!vc || vc(cp) ? 1 : 2); SetLastError(e);
    }
    return known[i] == 2 ? i : -1;
}
static int db_to_w(int p, DWORD fl, const unsigned char *s, int n, LPWSTR d, int cap)
{
    const DBHEAD *h = DBH(p); const WORD *sb = (const WORD *)(g_dbf + h->sb), *t = (const WORD *)(g_dbf + h->tab); const BYTE *ix = g_dbf + h->ix;
    int i, o = 0; WCHAR w; unsigned c;
    if (n < 0) { n = 0; while (s[n]) n++; n++; }
    for (i = 0; i < n; i++) {
        c = s[i];
        if (!ix[c]) w = sb[c];
        else if (i + 1 < n && s[i + 1]) { w = t[(ix[c] - 1) * 256 + s[i + 1]]; c = c << 8 | s[++i]; }
        else { w = h->udfl; c = 0x10000; }                                       /* half a character */
        if ((fl & 8) && w == h->udfl && c != h->tudfl) { SetLastError(1113 /* ERROR_NO_UNICODE_TRANSLATION */); return 0; }
        if (cap) { if (o >= cap) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return 0; } d[o] = w; }
        o++;
    }
    return o;
}
static const WORD *db_back(int p)
{
    const DBHEAD *h = DBH(p); const WORD *sb = (const WORD *)(g_dbf + h->sb), *t = (const WORD *)(g_dbf + h->tab), *x; const BYTE *ix = g_dbf + h->ix; WORD *r; int i, l; WCHAR w;
    if (g_dbr[p]) return g_dbr[p];
    r = (WORD *)VirtualAlloc(NULL, 65536 * sizeof(WORD), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); if (!r) return NULL;
    /* from the last to the first: the lowest character that gives a letter stays */
    for (i = 0; i < 65536; i++) r[i] = h->dfl;
    for (l = 255; l >= 0; l--) if (ix[l]) for (i = 255; i > 0; i--) if ((w = t[(ix[l] - 1) * 256 + i]) != h->udfl) r[w] = (WORD)(l << 8 | i);
    for (i = 255; i >= 0; i--) if (!ix[i]) r[sb[i]] = (WORD)i;
    x = t + h->tabs * 256; for (i = 0; i < (int)h->nex; i++) r[x[2 * i]] = x[2 * i + 1];
    if (rexl_casp((void *volatile *)&g_dbr[p], r, NULL)) VirtualFree(r, 0, MEM_RELEASE);
    return g_dbr[p];
}
static int w_to_db(int p, DWORD fl, LPCWSTR s, int n, LPSTR d, int cap, LPCSTR def, LPBOOL used)
{
    const DBHEAD *h = DBH(p); const WORD *r = db_back(p), *t = (const WORD *)(g_dbf + h->tab), *sb = (const WORD *)(g_dbf + h->sb); const BYTE *ix = g_dbf + h->ix;
    int i, o = 0, k; WORD x = h->dfl, c; WCHAR w;
    if (used) *used = FALSE;
    if (!r) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return 0; }
    if (def) x = (WORD)(def[1] && ix[(BYTE)def[0]] ? (BYTE)def[0] << 8 | (BYTE)def[1] : (BYTE)def[0]);
    if (n < 0) { n = 0; while (s[n]) n++; n++; }
    for (i = 0; i < n; i++) {
        w = s[i]; c = r[w];
        if (fl & 0x400 /* WC_NO_BEST_FIT_CHARS */) k = (c > 255 ? t[(ix[c >> 8] - 1) * 256 + (c & 255)] : sb[c]) != w;
        else k = c == h->dfl && w != h->tdfl;
        if (k) { if (fl & 0x80) { SetLastError(1113); return 0; } if (used) *used = TRUE; c = x; }
        k = c > 255 ? 2 : 1;
        if (cap) { if (o + k > cap) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return 0; } if (k == 2) d[o] = (char)(c >> 8); d[o + k - 1] = (char)c; }
        o += k;
    }
    return o;
}
int WINAPI rexc_MultiByteToWideChar(UINT cp, DWORD fl, LPCSTR s, int n, LPWSTR d, int cap)
{
    int own;
    conv_init();
    if (!cap) d = NULL;          /* only the length is asked: where to is not looked at (Snes9x passes a pointer it has not set yet: by chance the source's) */
    if ((cp == 65001 && !g_utf8_host) || (cp == 65000 && !g_utf7_host)) {
        if (!s || n == 0 || cap < 0 || (cap && !d) || (LPCSTR)d == s) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
        if (cp == 65000 ? fl != 0 : (fl & ~8UL) != 0) { SetLastError(ERROR_INVALID_FLAGS); return 0; }
        return cp == 65000 ? utf7_to_w((const unsigned char *)s, n, d, cap) : utf8_to_w(fl, (const unsigned char *)s, n, cap ? d : NULL, cap);
    }
    if (cp == 42 && !g_cp42_host) {
        if (!s || n == 0 || cap < 0) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
        return sym_to_w((const unsigned char *)s, n, d, cap);
    }
    if (cp == 3 && !g_cp3_host) cp = thread_cp();
    if (!g_mb2w) return 0;
    if ((own = own_page(cp)) >= 0) {
        if (!s || n == 0 || cap < 0 || (cap && !d) || (LPCSTR)d == s) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
        if (fl & ~0xFUL) { SetLastError(ERROR_INVALID_FLAGS); return 0; }
        return page_to_w(own, fl, (const unsigned char *)s, n, d, cap);
    }
    if ((own = own_dbcs(cp)) >= 0) {
        if (!s || n == 0 || cap < 0 || (cap && !d) || (LPCSTR)d == s) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
        if (fl & ~0xFUL) { SetLastError(ERROR_INVALID_FLAGS); return 0; }
        return db_to_w(own, fl, (const unsigned char *)s, n, d, cap);
    }
    if (fl & ~0xFUL) {                                                          /* (NT 3.1: ERROR_INVALID_PARAMETER) */
        SetLastError(!s || !n || cap < 0 || (cap && !d) || !g_mb2w(cp, 0, "a", 1, NULL, 0) ? ERROR_INVALID_PARAMETER : ERROR_INVALID_FLAGS);
        return 0;
    }
    {
        /* MB_ERR_INVALID_CHARS (8) arrived with NT 3.5 / 95: Windows NT 3.1
         * rejects any flag above 7 with ERROR_INVALID_PARAMETER, which the
         * UCRT (setlocale, mbstowcs) cannot survive.  Retry without it. */
        int r = g_mb2w(cp, fl, s, n, d, cap);
        if (!r && (fl & ~7UL)) {
            DWORD e = GetLastError();
            if (e == ERROR_INVALID_PARAMETER || e == ERROR_INVALID_FLAGS) {
                r = g_mb2w(cp, fl & 7UL, s, n, d, cap);
                if (!r) SetLastError(e);
            }
        }
        return r;
    }
}
int WINAPI rexc_WideCharToMultiByte(UINT cp, DWORD fl, LPCWSTR s, int n, LPSTR d, int cap, LPCSTR def, LPBOOL used)
{
    int own;
    conv_init();
    if (!cap) d = NULL;
    if ((cp == 65001 && !g_utf8_host) || (cp == 65000 && !g_utf7_host)) {
        /* (every character can be written: a program must not ask which could not) */
        if (!s || n == 0 || cap < 0 || (cap && !d) || (LPCSTR)s == d || def || used) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
        if (cp == 65000 ? fl != 0 : (fl & ~0x80UL) != 0) { SetLastError(ERROR_INVALID_FLAGS); return 0; }
        return cp == 65000 ? w_to_utf7(s, n, d, cap) : w_to_utf8(fl, s, n, cap ? (unsigned char *)d : NULL, cap);
    }
    if (cp == 42 && !g_cp42_host) {
        if (!s || n == 0 || cap < 0 || fl || def || used) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
        return w_to_sym(s, n, d, cap);
    }
    if (cp == 3 && !g_cp3_host) cp = thread_cp();
    if (!g_w2mb) return 0;
    if ((own = own_page(cp)) >= 0) {
        if (!s || n == 0 || cap < 0 || (cap && !d) || (LPCSTR)s == d) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
        if (fl & ~0x6F0UL) { SetLastError(ERROR_INVALID_FLAGS); return 0; }
        return w_to_page(own, fl, s, n, d, cap, def, used);
    }
    if ((own = own_dbcs(cp)) >= 0) {
        if (!s || n == 0 || cap < 0 || (cap && !d) || (LPCSTR)s == d) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
        if (fl & ~0x6F0UL) { SetLastError(ERROR_INVALID_FLAGS); return 0; }
        return w_to_db(own, fl, s, n, d, cap, def, used);
    }
    if (fl & ~0x6F0UL) {                                                        /* WC_COMPOSITECHECK, DISCARDNS, SEPCHARS, DEFAULTCHAR, ERR_INVALID_CHARS, NO_BEST_FIT_CHARS */
        SetLastError(!s || !n || cap < 0 || (cap && !d) || !g_w2mb(cp, 0, L"a", 1, NULL, 0, NULL, NULL) ? ERROR_INVALID_PARAMETER : ERROR_INVALID_FLAGS);
        return 0;
    }
    {
        /* WC_NO_BEST_FIT_CHARS (0x400, 98 / 2000) and WC_ERR_INVALID_CHARS
         * (0x80, Vista) are refused by older hosts: retry without them. */
        int r = g_w2mb(cp, fl, s, n, d, cap, def, used);
        if (!r && (fl & 0x480UL)) {
            DWORD e = GetLastError();
            if (e == ERROR_INVALID_PARAMETER || e == ERROR_INVALID_FLAGS) {
                r = g_w2mb(cp, fl & ~0x480UL, s, n, d, cap, def, used);
                if (!r) SetLastError(e);
            }
        }
        return r;
    }
}

/* CreateThread / CreateRemoteThread: a NULL lpThreadId is allowed from
 * NT 3.5 on; Windows NT 3.1 and 95 write the thread id unconditionally. */
typedef HANDLE (WINAPI *REX_CT)(LPSECURITY_ATTRIBUTES, SIZE_T, LPTHREAD_START_ROUTINE, LPVOID, DWORD, LPDWORD);
typedef HANDLE (WINAPI *REX_CRT)(HANDLE, LPSECURITY_ATTRIBUTES, SIZE_T, LPTHREAD_START_ROUTINE, LPVOID, DWORD, LPDWORD);
/* STACK_SIZE_PARAM_IS_A_RESERVATION (0x10000) is Windows XP's: older kernels
 * reject the unknown flag and take the size as what is to have memory at once.
 * A stack no larger than what the program's header reserves for every thread
 * anyway asks for nothing then - a megabyte for each thread was lost, and its
 * guard page lay at the lower end (.NET 4) -; a larger one gets its size so. */
static void stack_res(SIZE_T *st, DWORD *fl)
{
    BYTE *b; IMAGE_NT_HEADERS *nt;
    if (!(*fl & 0x10000UL) || LOBYTE(LOWORD(GetVersion())) >= 5) return;
    *fl &= ~0x10000UL;
    b = (BYTE *)GetModuleHandleA(NULL); if (!b) return;
    nt = (IMAGE_NT_HEADERS *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew);
    if (*st <= nt->OptionalHeader.SizeOfStackReserve) *st = 0;
    else if (!(GetVersion() & 0x80000000UL)) *st = ((*st + 0xFFFFFUL) & ~0xFFFFFUL) - 0x20000UL;    /* (what is reserved is rounded up to a megabyte; 128 KB less leave the guard page and what SetThreadStackGuarantee keeps back:
                                                                                                         * four pages were too few for the five of Rust's threads, Firefox 115 ended with 80000003 in XUL.DLL on NT 3.51) */
}
HANDLE WINAPI rexc_CreateThread(LPSECURITY_ATTRIBUTES sa, SIZE_T st, LPTHREAD_START_ROUTINE fn, LPVOID p, DWORD fl, LPDWORD id)
{
    static REX_CT real = NULL;
    DWORD tid;
    if (!real) real = (REX_CT)GetProcAddress(GetModuleHandleA("kernel32.dll"), "CreateThread");
    if (!real) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return NULL; }
    stack_res(&st, &fl);
    /* Windows 9x: enough of the stack from the start (rexpe_stack_commit); the size is what is committed there */
    if ((GetVersion() & 0x80000000UL) && st < 0x20000UL) st = 0x20000UL;
    {   /* what is kept for the thread (FlsAlloc) goes to its callbacks before the loader hears of its end (shimapi208.c) */
        static LPTHREAD_START_ROUTINE (WINAPI *w)(LPTHREAD_START_ROUTINE, LPVOID *); static int tried; LPVOID was = p; HANDLE t; DWORD e;
        if (!tried) { HMODULE m = GetModuleHandleA("REXSHIM.DLL"); if (m && p_GetProcAddress) w = (LPTHREAD_START_ROUTINE (WINAPI *)(LPTHREAD_START_ROUTINE, LPVOID *))p_GetProcAddress(m, "RexThreadWrap"); tried = m != NULL; }
        if (w) fn = w(fn, &p);
        t = real(sa, st, fn, p, fl, id ? id : &tid);
        if (!t && p != was) { e = GetLastError(); HeapFree(GetProcessHeap(), 0, p); SetLastError(e); }
        return t;
    }
}
HANDLE WINAPI rexc_CreateRemoteThread(HANDLE h, LPSECURITY_ATTRIBUTES sa, SIZE_T st, LPTHREAD_START_ROUTINE fn, LPVOID p, DWORD fl, LPDWORD id)
{
    static REX_CRT real = NULL;
    DWORD tid;
    if (!real) real = (REX_CRT)GetProcAddress(GetModuleHandleA("kernel32.dll"), "CreateRemoteThread");
    if (!real) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return NULL; }
    stack_res(&st, &fl);
    return real(h, sa, st, fn, p, fl, id ? id : &tid);
}

/* VirtualAlloc(MEM_COMMIT) over pages that are already committed: later
 * Windows give them the new protection, NT 3.x keeps the old one (and still
 * reports success).  Firefox's JIT commits its code pages PAGE_EXECUTE_READ
 * and re-commits them PAGE_READWRITE before writing - an access violation
 * on NT 3.1.  On NT 3.x the protection is set explicitly afterwards. */
/* PAGE_TARGETS_INVALID / PAGE_TARGETS_NO_UPDATE (40000000h, Windows 8.1): what
 * Control Flow Guard is to think of new executable pages.  A system without it
 * has nobody who asks, and refuses the whole call for the unknown flag - V8
 * uses it when it is told Windows 10 (Node.js 18 on NT 3.1: "Fatal javascript
 * OOM").  Only with executable memory, as there. */
static DWORD ti_prot(DWORD p) { DWORD v = GetVersion(); return (p & 0x40000000UL) && (p & 0xF0) && ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) < 6 || (LOBYTE(LOWORD(v)) == 6 && HIBYTE(LOWORD(v)) < 3)) ? p & ~0x40000000UL : p; }
BOOL WINAPI rexc_VirtualProtect(LPVOID a, SIZE_T n, DWORD prot, LPDWORD old) { return VirtualProtect(a, n, ti_prot(prot), old); }
BOOL WINAPI rexc_VirtualProtectEx(HANDLE h, LPVOID a, SIZE_T n, DWORD prot, LPDWORD old) { return VirtualProtectEx(h, a, n, ti_prot(prot), old); }
typedef LPVOID (WINAPI *REX_VA)(LPVOID, SIZE_T, DWORD, DWORD);
static void rexc_trace(const char *what, const char *name, DWORD a, DWORD b);
#define PG_CORE
#define PG_LOG rexc_trace
#include "rexpage.h"
LPVOID WINAPI rexc_VirtualAlloc(LPVOID a, SIZE_T n, DWORD type, DWORD prot)
{
    static REX_VA real = NULL;
    LPVOID r;
    DWORD v = GetVersion();
    if (!real) real = (REX_VA)GetProcAddress(GetModuleHandleA("kernel32.dll"), "VirtualAlloc");
    if (!real) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return NULL; }
    prot = ti_prot(prot);
    r = real(a, n, type, prot);
    /* MEM_WRITE_WATCH ("which pages were written", Windows XP) and
     * MEM_TOP_DOWN: a system that does not know such a flag refuses the
     * whole call (GetWriteWatch then names every page, shimapi170.c) */
    if (!r && (type & 0x00300000UL) && GetLastError() == ERROR_INVALID_PARAMETER) r = real(a, n, type & ~0x00300000UL, prot);
    if (!r && pg_more(real, a, n, type)) r = real(a, n, type & ~0x00300000UL, prot);
    if (!r && n >= 0x10000 && !(type & 0x00080000UL)) { DWORD e = GetLastError(); static LONG told; if (told < 40) { MEMORYSTATUS m; told++; m.dwLength = sizeof m; GlobalMemoryStatus(&m); rexc_trace("VirtualAlloc refused: bytes, how", "", (DWORD)n, type); rexc_trace("  MB free: paging file and memory, address space", "", (DWORD)(m.dwAvailPageFile >> 20), (DWORD)(m.dwAvailVirtual >> 20)); } SetLastError(e); }
    /* MEM_RESET (the contents may go, the pages stay committed) on a system
     * that refuses it: private pages are decommitted and committed again with
     * the protection each had - zero-filled, which a reset allows.  Pages only
     * reserved and pages of a mapped file keep what they have; the whole range
     * has to be one allocation (Wine's virtual memory test) */
    if (!r && a && n && (type & 0x00080000UL) && !(type & ~0x00080000UL)) {
        BYTE *p = (BYTE *)a, *end = (BYTE *)a + n; MEMORY_BASIC_INFORMATION mi; PVOID all = NULL;
        SYSTEM_INFO si;
        GetSystemInfo(&si);
        p = (BYTE *)((ULONG_PTR)p & ~(ULONG_PTR)(si.dwPageSize - 1)); a = p;
        while (p < end && VirtualQuery(p, &mi, sizeof mi) && mi.State != MEM_FREE && (!all || mi.AllocationBase == all)) {
            BYTE *re = (BYTE *)mi.BaseAddress + mi.RegionSize;
            SIZE_T len = (SIZE_T)((re < end ? re : end) - p);
            all = mi.AllocationBase;
            len = (len + si.dwPageSize - 1) & ~(SIZE_T)(si.dwPageSize - 1);
            if (mi.State == MEM_COMMIT && mi.Type == MEM_PRIVATE && (!VirtualFree(p, len, MEM_DECOMMIT) || !real(p, len, MEM_COMMIT, mi.Protect))) break;
            p += len;
        }
        if (p >= end) r = a; else SetLastError(ERROR_INVALID_ADDRESS);
        return r;
    }
    if (r && a && (type & MEM_COMMIT) && !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3) {
        DWORD old, e = GetLastError();
        VirtualProtect(r, n, prot, &old);
        SetLastError(e);
    }
    return r;
}

/* Message-only windows (parent HWND_MESSAGE = -3) are Windows 2000+.  Older
 * systems refuse the window, and programs that need one for their event
 * loop stop there (Firefox's nsAppShell::Init -> NS_ERROR_UNEXPECTED).  There
 * the window becomes a hidden, unowned tool window: it receives posted and
 * sent messages the same way and is never shown. */
#define RX_HWND_MESSAGE ((HWND)(LONG_PTR)-3)
static int no_msgonly(void)
{
    DWORD v = GetVersion();
    if (v & 0x80000000UL) return 1;                        /* 95 / 98 / ME */
    return LOBYTE(LOWORD(v)) < 5;                         /* NT 3.x / 4.0 */
}
/* REX_TRACE=file in the environment: REXCORE appends one line for every call
 * it had to refuse or saw fail (a diagnostic aid; nothing is written without
 * the variable). */
static void rexc_trace(const char *what, const char *detail, DWORD a, DWORD b)
{
    static int on = -1; static char path[MAX_PATH];
    char line[400]; DWORD err = GetLastError();
    if (on < 0) on = GetEnvironmentVariableA("REX_TRACE", path, sizeof path) > 0;
    if (on) {
        wsprintfA(line, "[%lu pid %lu tid %lu] %s %.200s a=%08lx b=%08lx err=%lu\r\n", GetTickCount(),
                  GetCurrentProcessId(), GetCurrentThreadId(), what, detail ? detail : "", a, b, err);
        rexl_append(path, line);
    }
    SetLastError(err);
}
/* ---- crash report (REX_TRACE=file) -----------------------------------------
 * A program that dies in an unhandled exception leaves the system's dialog
 * with one address in it.  With REX_TRACE set, REXCORE writes what is needed
 * to find the cause to the trace file: the exception, the module and offset
 * of the faulting address, the registers, and every value on the stack that
 * points into a module's image (the return addresses among them), each as
 * module+offset - offsets that can be looked up in the module's map or
 * disassembly.  The program's own filter, if it has one, still runs after. */
static LPTOP_LEVEL_EXCEPTION_FILTER g_prevfilt;
static int g_crashon;
static int modof(DWORD a, char *name, int cb, DWORD *off)
{
    MEMORY_BASIC_INFORMATION mi; char full[MAX_PATH]; const char *b; int i;
    /* (Windows 95 reports no MEM_IMAGE type: a module is an allocation that starts with "MZ" and has a file name) */
    if (!VirtualQuery((LPCVOID)(ULONG_PTR)a, &mi, sizeof mi) || mi.State != MEM_COMMIT || !mi.AllocationBase) return 0;
    if (mi.Type != MEM_IMAGE && (IsBadReadPtr(mi.AllocationBase, 2) || *(const WORD *)mi.AllocationBase != 0x5A4D)) return 0;
    if (!GetModuleFileNameA((HMODULE)mi.AllocationBase, full, sizeof full)) return 0;
    for (b = full + lstrlenA(full); b > full && b[-1] != '\\' && b[-1] != '/'; b--) ;
    for (i = 0; b[i] && i < cb - 1; i++) name[i] = b[i];
    name[i] = 0;
    *off = a - (DWORD)(ULONG_PTR)mi.AllocationBase;
    return 1;
}
/* ReactOS's Windows Installer runs the custom actions of a package in one
 * process, "msiexec -Embedding", each in a thread it waits for.  An exception an
 * action did not handle ended that process with the system's message, and the
 * next action found nobody at the other end of the pipe (error 232): the whole
 * installation was given up, although the package allowed the first action to
 * fail (measured on NT 3.1: the custom action for OneNote's printer in Office
 * 2007's last package).  Windows' own installer starts another process then;
 * here the action ends alone, as one that failed. */
static DWORD g_firsttid;
static int action_server(void)
{
    static int r = -1; char f[MAX_PATH]; const char *b, *c; int n;
    if (r >= 0) return r;
    r = 0;
    if (!GetModuleFileNameA(NULL, f, sizeof f)) return 0;
    for (b = f + lstrlenA(f); b > f && b[-1] != '\\' && b[-1] != '/'; b--) ;
    if (lstrlenA(b) != 11 || rexl_strnicmp(b, "MSIEXEC.EXE", 11)) return 0;
    for (c = GetCommandLineA(), n = lstrlenA("-Embedding"); *c; c++) if (!rexl_strnicmp(c, "-Embedding", n)) { r = 1; break; }
    return r;
}
#include "rexsimd.h"
/* Windows NT 3.1 - 4.0 leave SSE off.  Without WINSIMD a program of today ends at its
 * first such instruction, many without a word (measured: the set-up of Firefox 115 on
 * NT 4.0, its own start code ends the process).  Then the user is told why. */
/* WINSIMD here: 0 not installed, 1 installed and not running, 2 running, -1 this Windows has SSE switched on itself */
static int simd_state(void)
{
    HKEY k; DWORD v = GetVersion(), t; HANDLE h; int r;
    if (!(v & 0x80000000UL)) {
        if (LOBYTE(LOWORD(v)) >= 5) return -1;
        if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Services\\winsimd", 0, KEY_READ, &k) != ERROR_SUCCESS) return 0;
        RegCloseKey(k); r = rex_simd_start(); if (r == 1) { t = 1; rexc_trace("WINSIMD was not running: started", NULL, t, 0); }
        return r ? 1 : 2;
    }
    if (LOBYTE(LOWORD(v)) == 4 && (HIBYTE(LOWORD(v)) > 10 || (HIBYTE(LOWORD(v)) == 10 && (HIWORD(v) & 0x7FFF) >= 2222))) return -1;       /* 98 Second Edition, ME */
    h = CreateFileA("\\\\.\\WINSIMD", 0, 0, NULL, 0, FILE_FLAG_DELETE_ON_CLOSE, NULL); if (h != INVALID_HANDLE_VALUE) { CloseHandle(h); return 2; }
    { char f[MAX_PATH]; UINT n = GetSystemDirectoryA(f, MAX_PATH - 16); if (!n || n > MAX_PATH - 16) return 0; lstrcatA(f, "\\WINSIMD.VXD"); return GetFileAttributesA(f) != 0xFFFFFFFFUL; }
}
/* the short question at the start of every program: may an SSE instruction end it? */
static int no_simd(void)
{
    HKEY k; DWORD v = GetVersion(); HANDLE h;
    if (v & 0x80000000UL) {
        if (LOBYTE(LOWORD(v)) != 4 || HIBYTE(LOWORD(v)) > 10 || (HIBYTE(LOWORD(v)) == 10 && (HIWORD(v) & 0x7FFF) >= 2222)) return 0;
        h = CreateFileA("\\\\.\\WINSIMD", 0, 0, NULL, 0, FILE_FLAG_DELETE_ON_CLOSE, NULL); if (h == INVALID_HANDLE_VALUE) return 1;
        CloseHandle(h); return 0;
    }
    if (LOBYTE(LOWORD(v)) >= 5) return 0;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Services\\winsimd\\Runtime", 0, KEY_READ, &k) != ERROR_SUCCESS) return 1;
    RegCloseKey(k); return 0;
}
static int sse_at(const BYTE *p)                                /* an instruction with XMM registers or MXCSR */
{
    int i; BYTE b, pre = 0;
    for (i = 0; i < 4 && !IsBadReadPtr(p + i, 4) && (p[i] == 0x66 || p[i] == 0xF2 || p[i] == 0xF3 || p[i] == 0x64 || p[i] == 0x2E || p[i] == 0x3E); i++) if (p[i] == 0x66 || p[i] >= 0xF2) pre = p[i];
    if (IsBadReadPtr(p + i, 3) || p[i] != 0x0F) return 0;
    b = p[i + 1];
    return (b >= 0x10 && b <= 0x17) || (b >= 0x28 && b <= 0x2F) || (b >= 0x50 && b <= 0x5F) || b == 0xC2 || b == 0xC6 || (b == 0xAE && (p[i + 2] & 0x38) >= 0x10 && (p[i + 2] & 0x38) <= 0x18) ||
           (pre && ((b >= 0x60 && b <= 0x7F) || (b >= 0xC4 && b <= 0xC5) || b >= 0xD0 || b == 0x38 || b == 0x3A));
}
static void sse_word(const EXCEPTION_RECORD *er)
{
    typedef HWINSTA (WINAPI *P_WS)(void); typedef BOOL (WINAPI *P_UI)(HANDLE, int, PVOID, DWORD, LPDWORD); typedef int (WINAPI *P_MB)(HWND, LPCSTR, LPCSTR, UINT);
    char f[MAX_PATH], t[MAX_PATH + 400]; const char *b; HMODULE u; P_WS ws; P_UI ui; P_MB mb; DWORD fl[3], n;
    if (er->ExceptionCode != EXCEPTION_ILLEGAL_INSTRUCTION || !sse_at((const BYTE *)er->ExceptionAddress) || (u = LoadLibraryA("USER32.DLL")) == NULL) return;
    ws = (P_WS)p_GetProcAddress(u, "GetProcessWindowStation"); ui = (P_UI)p_GetProcAddress(u, "GetUserObjectInformationA"); mb = (P_MB)p_GetProcAddress(u, "MessageBoxA");
    fl[2] = 1; if (ws && ui && ui(ws(), 1 /* UOI_FLAGS */, fl, sizeof fl, &n) && !(fl[2] & 1)) return;       /* a service: nobody would see it */
    if (!mb || !GetModuleFileNameA(NULL, f, MAX_PATH)) return;
    for (b = f + lstrlenA(f); b > f && b[-1] != '\\'; b--) ;
    {   /* the driver is in RetroExtender's folder: it can be installed now (Firefox 10 on NT 3.51: its crash reporter came, and nobody knew why) */
        char e[MAX_PATH + 40], d[MAX_PATH]; int k, r, was, st = simd_state(), dos = (GetVersion() & 0x80000000UL) != 0; STARTUPINFOA si; PROCESS_INFORMATION pi; DWORD x = 1; UINT how = MB_ICONSTOP | MB_OK | MB_SETFOREGROUND;
        static const char *const off = "%s uses SSE instructions of the processor, and this Windows has them switched off. It cannot go on.\n\n";
        if (st == -1 || st == 2) {
            wsprintfA(t, "%s uses SSE instructions that this processor does not have. It cannot run on this computer.", b); mb(NULL, t, "RetroExtender", how); return;
        }
        k = wsprintfA(t, off, b);
        if (st == 1) {                                                                  /* (simd_state has just tried to start it) */
            r = !dos && rex_simd_start() == 0;
            lstrcpyA(t + k, r ? "WINSIMD, the driver that switches them on, was not running. It is running now: start the program again."
                              : "WINSIMD, the driver that switches them on, is installed but not running. Restart Windows, then start the program again.");
            mb(NULL, t, "RetroExtender", how); return;
        }
        k = (int)GetEnvironmentVariableA("REX_LDR", d, sizeof d); if (k >= MAX_PATH - 24) k = 0; e[0] = 0;
        while (k > 0 && d[k - 1] != '\\') k--;
        if (k > 0) { lstrcpyA(d + k, "WINSIMD"); wsprintfA(e, "%s\\WINSIMD.EXE", d); }
        if (!e[0] || GetFileAttributesA(e) == 0xFFFFFFFFUL) { lstrcpyA(t + lstrlenA(t), "Install WINSIMD (RetroExtender's Setup has it) and start the program again."); mb(NULL, t, "RetroExtender", how); return; }
        lstrcpyA(t + lstrlenA(t), "WINSIMD, a driver of the Retro Driver Consortium, switches them on. Do you want to install it now?");
        if (mb(NULL, t, "RetroExtender", MB_ICONSTOP | MB_YESNO | MB_DEFBUTTON2 | MB_SETFOREGROUND) != IDYES) return;
        wsprintfA(t, strchr(e, ' ') ? "\"%s\" /silent" : "%s /silent", e); memset(&si, 0, sizeof si); si.cb = sizeof si; SetEnvironmentVariableA("REX_LDR", NULL);
        was = CreateProcessA(NULL, t, NULL, NULL, FALSE, 0, NULL, d, &si, &pi);
        if (was) { WaitForSingleObject(pi.hProcess, 60000); GetExitCodeProcess(pi.hProcess, &x); CloseHandle(pi.hThread); CloseHandle(pi.hProcess); }
        st = simd_state(); r = st && !dos && rex_simd_start() == 0; rexc_trace("WINSIMD installed at the user's wish (its exit code, state)", e, x, (DWORD)st);
        mb(NULL, r ? "WINSIMD is installed and running. Start the program again." : st ? "WINSIMD is installed. Restart Windows, then start the program again."
            : "WINSIMD could not be installed. This needs an administrator.", "RetroExtender", (st ? MB_ICONINFORMATION : MB_ICONSTOP) | MB_OK | MB_SETFOREGROUND);
    }
}
static LONG WINAPI rexc_crashfilter(EXCEPTION_POINTERS *ep)
{
    static LONG once; char line[300], mod[64]; DWORD off, *sp, *sp0, *end, n = 0; MEMORY_BASIC_INFORMATION mi;
    EXCEPTION_RECORD *er = ep->ExceptionRecord; CONTEXT *c = ep->ContextRecord;
    if (rexl_cas((long volatile *)&once, 1, 0) == 0) {      /* (not InterlockedIncrement() == 1: NT 3.x and 95 return only the sign) */
        if (!modof((DWORD)(ULONG_PTR)er->ExceptionAddress, mod, sizeof mod, &off)) { lstrcpyA(mod, "?"); off = (DWORD)(ULONG_PTR)er->ExceptionAddress; }
        wsprintfA(line, "CRASH code %08lx at %s+%lx, info %08lx %08lx", er->ExceptionCode, mod, off,
                  er->NumberParameters > 0 ? (DWORD)er->ExceptionInformation[0] : 0, er->NumberParameters > 1 ? (DWORD)er->ExceptionInformation[1] : 0);
        rexc_trace(line, NULL, 0, 0);
#if defined(__i386__) || defined(_M_IX86)
        wsprintfA(line, "CRASH eax=%08lx ebx=%08lx ecx=%08lx edx=%08lx esi=%08lx edi=%08lx ebp=%08lx esp=%08lx", c->Eax, c->Ebx, c->Ecx, c->Edx, c->Esi, c->Edi, c->Ebp, c->Esp);
        rexc_trace(line, NULL, 0, 0);
        sp = (DWORD *)(ULONG_PTR)c->Esp;
#else
        (void)c;
        sp = NULL;          /* x64: the exception and its module only (the stack holds 64-bit values) */
#endif
        sp0 = sp;
        if (sp && VirtualQuery(sp, &mi, sizeof mi) && mi.State == MEM_COMMIT) {
            end = (DWORD *)((BYTE *)mi.BaseAddress + mi.RegionSize);
            if (end > sp + 4096) end = sp + 4096;
            for (; sp < end && n < 48; sp++)
                if (modof(*sp, mod, sizeof mod, &off)) {
                    wsprintfA(line, "CRASH stack esp+%lx: %s+%lx", (DWORD)(sp - sp0) * 4, mod, off);
                    rexc_trace(line, NULL, 0, 0);
                    n++;
                }
        }
    }
    if (!action_server()) { static LONG told; if (rexl_cas((long volatile *)&told, 1, 0) == 0) sse_word(er); }
    if (action_server() && GetCurrentThreadId() != g_firsttid) {
        static DWORD ending; DWORD me = GetCurrentThreadId();
        if (ending != me) {
            ending = me;
            rexc_trace("custom action ended by an exception", NULL, er->ExceptionCode, 1603);
            ExitThread(1603 /* ERROR_INSTALL_FAILURE */);
        }
        /* the end of the thread is told to the DLLs, and one of them crashed in turn: ExitThread again would go round for ever
         * (measured, 1,150 times until the stack was full, and the process with it).  NT 3.1's loader lock is a mutant the end
         * of its owner releases; elsewhere it would stay locked, so there the process ends as before */
        rexc_trace("custom action ended by an exception, and one more while its thread ended", NULL, er->ExceptionCode, 1603);
        if (LOWORD(GetVersion()) == 0x0A03 /* 3.10 */) TerminateThread(GetCurrentThread(), 1603);
    }
    return g_prevfilt ? g_prevfilt(ep) : EXCEPTION_CONTINUE_SEARCH;
}
/* ---- the exception a DLL's start ended in (REX_TRACE=file) -----------------
 * The loader catches an exception in a DLL's start code itself, and all
 * LoadLibrary says is ERROR_NOACCESS.  With REX_TRACE set, REXCORE looks at the
 * place where NTDLL hands an exception to the program (KiUserExceptionDispatcher,
 * in this process only), keeps the last ones in raw form, and a LoadLibrary that
 * failed writes the one of its thread to the trace file.  NT, x86, and only where
 * the first instructions are the ones known. */
#if defined(__i386__) || defined(_M_IX86)
typedef struct { DWORD tid, code, at, info[2], reg[8], n, w[192]; } FCX;
static FCX g_fcx[8]; static LONG g_fcxn; static DWORD g_fcxbad; static BYTE g_fcxcode[40]; static int g_fcxon;
#if defined(__WATCOMC__)
static DWORD fcx_top(void);
#pragma aux fcx_top = "mov eax, fs:[4]" value [eax];
#else
static DWORD fcx_top(void) { DWORD r; __asm__("movl %%fs:4, %0" : "=r"(r)); return r; }
#endif
static void __cdecl fcx_note(const EXCEPTION_RECORD *r, const CONTEXT *c)       /* (nothing is called here: any code may have been interrupted) */
{
    FCX *x; DWORD at = (DWORD)(ULONG_PTR)r->ExceptionAddress, i, top = fcx_top(); const DWORD *sp = (const DWORD *)(ULONG_PTR)c->Esp;
    if (at - g_fcxbad < 0x300 || r->ExceptionCode == 0x406D1388UL) return;       /* IsBadReadPtr and its neighbours; a thread's name for a debugger */
    x = &g_fcx[(DWORD)rexl_add((long volatile *)&g_fcxn, 1) & 7];
    x->tid = GetCurrentThreadId(); x->code = r->ExceptionCode; x->at = at;
    for (i = 0; i < 2; i++) x->info[i] = i < r->NumberParameters ? (DWORD)r->ExceptionInformation[i] : 0;
    x->reg[0] = c->Eax; x->reg[1] = c->Ebx; x->reg[2] = c->Ecx; x->reg[3] = c->Edx; x->reg[4] = c->Esi; x->reg[5] = c->Edi; x->reg[6] = c->Ebp; x->reg[7] = c->Esp;
    for (i = 0; i < 192 && (DWORD)(ULONG_PTR)(sp + i) < top; i++) x->w[i] = sp[i];
    x->n = i;
}
static void fcx_init(void)
{
    static const BYTE known[7] = { 0x8B, 0x4C, 0x24, 0x04, 0x8B, 0x1C, 0x24 };       /* mov ecx,[esp+4]; mov ebx,[esp]: NT 3.1 ... Windows XP */
    static const BYTE call[9] = { 0x60, 0xFF, 0x74, 0x24, 36, 0xFF, 0x74, 0x24, 36 };       /* pushad; push the context; push the record */
    HMODULE nt = GetModuleHandleA("NTDLL.DLL"); BYTE *p = nt ? (BYTE *)GetProcAddress(nt, "KiUserExceptionDispatcher") : NULL, *g = g_fcxcode; DWORD old, i;
    if (g_fcxon || !p || (GetVersion() & 0x80000000UL) || IsBadReadPtr(p, 7)) return;
    for (i = 0; i < 7; i++) if (p[i] != known[i]) return;
    g_fcxbad = (DWORD)(ULONG_PTR)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "IsBadReadPtr");
    for (i = 0; i < 9; i++) *g++ = call[i];
    *g++ = 0xE8; *(DWORD *)g = (DWORD)(ULONG_PTR)fcx_note - (DWORD)(ULONG_PTR)(g + 4); g += 4;
    *g++ = 0x83; *g++ = 0xC4; *g++ = 8; *g++ = 0x61;                                        /* add esp,8; popad */
    for (i = 0; i < 7; i++) *g++ = known[i];
    *g++ = 0xE9; *(DWORD *)g = (DWORD)(ULONG_PTR)(p + 7) - (DWORD)(ULONG_PTR)(g + 4);
    if (!VirtualProtect(g_fcxcode, sizeof g_fcxcode, PAGE_EXECUTE_READWRITE, &old) || !VirtualProtect(p, 7, PAGE_EXECUTE_READWRITE, &old)) return;
    *(DWORD *)(p + 1) = (DWORD)(ULONG_PTR)g_fcxcode - (DWORD)(ULONG_PTR)(p + 5); p[0] = 0xE9;       /* (the process has one thread yet) */
    VirtualProtect(p, 7, old, &old); FlushInstructionCache(GetCurrentProcess(), p, 7);
    g_fcxon = 1;
}
static void fcx_tell(LONG since)                        /* the last exception of this thread since then */
{
    LONG k; DWORD i, off, me = GetCurrentThreadId(), n = 0, err = GetLastError(); char line[300], mod[64]; FCX *x = NULL;
    if (!g_fcxon) return;
    for (k = g_fcxn; k > since && k > g_fcxn - 8; k--) if (g_fcx[k & 7].tid == me) { x = &g_fcx[k & 7]; break; }
    if (!x) return;
    if (!modof(x->at, mod, sizeof mod, &off)) { lstrcpyA(mod, "?"); off = x->at; }
    wsprintfA(line, "  exception in it: %08lx at %s+%lx, info %08lx %08lx eax=%08lx ebx=%08lx ecx=%08lx edx=%08lx esi=%08lx edi=%08lx ebp=%08lx esp=%08lx", x->code, mod, off, x->info[0], x->info[1],
              x->reg[0], x->reg[1], x->reg[2], x->reg[3], x->reg[4], x->reg[5], x->reg[6], x->reg[7]);
    rexc_trace(line, NULL, 0, 0);
    for (i = 0; i < x->n && n < 40; i++) if (x->w[i] >= 0x10000 && modof(x->w[i], mod, sizeof mod, &off)) { wsprintfA(line, "  esp+%lx: %s+%lx", i * 4, mod, off); rexc_trace(line, NULL, 0, 0); n++; }
    SetLastError(err);
}
static LONG fcx_now(void) { return g_fcxn; }
#else
static void fcx_init(void) { }
static void fcx_tell(LONG since) { (void)since; }
static LONG fcx_now(void) { return 0; }
#endif
static void crash_init(void)
{
    char v[8]; int tr = GetEnvironmentVariableA("REX_TRACE", v, sizeof v) > 0;
    g_firsttid = GetCurrentThreadId();
    if (tr || action_server() || no_simd()) { g_crashon = 1; g_prevfilt = SetUnhandledExceptionFilter(rexc_crashfilter); }
    if (tr) fcx_init();
}
/* ---- hang report (REX_HANGDUMP=seconds, with REX_TRACE=file) --------------
 * A program that stops without a crash leaves nothing to look at.  With
 * REX_HANGDUMP set, a watchdog thread waits that many seconds and then, three
 * times at that interval, suspends every other thread of the process for a
 * moment and writes each one's eip, esp and ebp and its EBP frame chain to the
 * trace file as module+offset.  Windows NT only (x86): the threads are found
 * in the process list (NtQuerySystemInformation class 5; the 88h-byte process
 * header of NT 3.1 ... 4.0 or the B8h-byte one of Windows 2000 and later,
 * whichever puts this very thread in this process) and opened with
 * NtOpenThread.  Windows 9x: the threads that started after REXCORE was
 * loaded, from handles they left as they started (hang_note_thread). */
#if defined(__i386__) || defined(_M_IX86)
typedef LONG (WINAPI *HD_QSI)(ULONG, PVOID, ULONG, PULONG);
typedef LONG (WINAPI *HD_OT)(PHANDLE, ACCESS_MASK, PVOID, PVOID);
static void hang_dump(HANDLE h, DWORD tid);
static void hang_one(HD_OT ot, DWORD tid)
{
    struct { ULONG len; HANDLE root; PVOID name; ULONG attr; PVOID sd, sqos; } oa;
    struct { HANDLE pid, tid; } cid;
    HANDLE h = NULL; char line[300];
    memset(&oa, 0, sizeof oa); oa.len = sizeof oa;
    cid.pid = (HANDLE)(ULONG_PTR)GetCurrentProcessId(); cid.tid = (HANDLE)(ULONG_PTR)tid;
    if (ot(&h, THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, &oa, &cid) < 0 || !h) {
        wsprintfA(line, "HANG thread %lu: not opened", tid); rexc_trace(line, NULL, 0, 0); return;
    }
    hang_dump(h, tid);
    CloseHandle(h);
}
/* Windows 9x has no NtQuerySystemInformation / NtOpenThread: each thread puts a
 * handle to itself here as it starts (DLL_THREAD_ATTACH; the threads that ran
 * before REXCORE was loaded are not in it, except the one that loaded it) */
static struct { HANDLE h; DWORD tid; } g_hthr[512]; static LONG g_nhthr;
static void hang_note_thread(void)
{
    HANDLE h = NULL; LONG i;
    if (!g_hangsec || g_nhthr >= 512) return;
    if (!DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &h,
                         THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, 0)) return;
    i = rexl_add((long volatile *)&g_nhthr, 1) - 1;
    if (i >= 512) { CloseHandle(h); return; }
    g_hthr[i].tid = GetCurrentThreadId(); g_hthr[i].h = h;
}
static void hang_dump(HANDLE h, DWORD tid)
{
    CONTEXT c; char line[300], mod[64]; DWORD off, fp, i, ex;
    if (GetExitCodeThread(h, &ex) && ex != STILL_ACTIVE) {
        wsprintfA(line, "HANG thread %lu ended, code %lx", tid, ex); rexc_trace(line, NULL, 0, 0); return;
    }
    if (SuspendThread(h) == (DWORD)-1) return;
    memset(&c, 0, sizeof c); c.ContextFlags = CONTEXT_FULL;
    if (GetThreadContext(h, &c)) {
        if (!modof(c.Eip, mod, sizeof mod, &off)) { lstrcpyA(mod, "?"); off = c.Eip; }
        wsprintfA(line, "HANG thread %lu eip %s+%lx esp=%08lx ebp=%08lx eax=%08lx ecx=%08lx edx=%08lx", tid, mod, off, c.Esp, c.Ebp, c.Eax, c.Ecx, c.Edx);
        rexc_trace(line, NULL, 0, 0);
        /* the return address on top of the stack: the caller of a system call */
        if (!IsBadReadPtr((void *)(ULONG_PTR)c.Esp, 4) && modof(*(DWORD *)(ULONG_PTR)c.Esp, mod, sizeof mod, &off)) {
            wsprintfA(line, "HANG thread %lu  [esp] %s+%lx", tid, mod, off); rexc_trace(line, NULL, 0, 0);
        }
        for (fp = c.Ebp, i = 0; i < 32 && fp && !IsBadReadPtr((void *)(ULONG_PTR)fp, 8); i++) {
            DWORD ra = ((DWORD *)(ULONG_PTR)fp)[1], nfp = ((DWORD *)(ULONG_PTR)fp)[0];
            if (!modof(ra, mod, sizeof mod, &off)) { lstrcpyA(mod, "?"); off = ra; }
            wsprintfA(line, "HANG thread %lu  frame %lu %s+%lx", tid, i, mod, off); rexc_trace(line, NULL, 0, 0);
            if (nfp <= fp) break;
            fp = nfp;
        }
        {   /* code that keeps no EBP frames (9x system DLLs, NT system calls with ebp=0, packed programs): the words on the stack that point into modules */
            DWORD k, nw = 0;
            for (k = 0; k < 0x800 && nw < 32 && !IsBadReadPtr((void *)(ULONG_PTR)(c.Esp + k), 4); k += 4) {
                DWORD w = *(DWORD *)(ULONG_PTR)(c.Esp + k);
                if (w < 0x10000 || !modof(w, mod, sizeof mod, &off)) continue;
                wsprintfA(line, "HANG thread %lu  esp+%lx %s+%lx", tid, k, mod, off); rexc_trace(line, NULL, 0, 0); nw++;
            }
        }
    }
    ResumeThread(h);
}
static DWORD WINAPI hang_thread9x(LPVOID p)
{
    int round; LONG t, n; DWORD self = GetCurrentThreadId();
    (void)p;
    for (round = 0; round < 3; round++) {
        char line[80];
        Sleep(g_hangsec * 1000);
        n = g_nhthr; if (n > 512) n = 512;
        wsprintfA(line, "HANG round %d: %ld threads noted", round + 1, n); rexc_trace(line, NULL, 0, 0);
        for (t = 0; t < n; t++) if (g_hthr[t].h && g_hthr[t].tid != self) hang_dump(g_hthr[t].h, g_hthr[t].tid);
    }
    return 0;
}
static DWORD WINAPI hang_thread(LPVOID p)
{
    HMODULE nt = GetModuleHandleA("NTDLL.DLL");
    HD_QSI qsi = nt ? (HD_QSI)GetProcAddress(nt, "NtQuerySystemInformation") : NULL;
    HD_OT ot = nt ? (HD_OT)GetProcAddress(nt, "NtOpenThread") : NULL;
    ULONG cb = 256 * 1024, got; BYTE *buf; int round;
    (void)p;
    if (!qsi || !ot) { rexc_trace("HANG no NtQuerySystemInformation / NtOpenThread", NULL, 0, 0); return 0; }
    buf = (BYTE *)VirtualAlloc(NULL, cb, MEM_COMMIT, PAGE_READWRITE);
    if (!buf) return 0;
    for (round = 0; round < 3; round++) {
        BYTE *e; DWORD me = GetCurrentProcessId(), self = GetCurrentThreadId(); int hdr = 0, k;
        static const int hdrs[2] = { 0x88, 0xB8 };
        Sleep(g_hangsec * 1000);
        if (qsi(5, buf, cb, &got) < 0) { rexc_trace("HANG process list failed", NULL, 0, 0); continue; }
        for (e = buf; ; e += *(ULONG *)e) {
            if (*(DWORD *)(e + 0x44) == me) {
                for (k = 0; k < 2 && !hdr; k++) {
                    ULONG n = *(ULONG *)(e + 4), t;
                    for (t = 0; t < n && t < 4096; t++)
                        if (*(DWORD *)(e + hdrs[k] + t * 0x40 + 0x24) == self) { hdr = hdrs[k]; break; }
                }
                break;
            }
            if (!*(ULONG *)e || e + *(ULONG *)e >= buf + cb) { e = NULL; break; }
        }
        if (!e || !hdr) { rexc_trace("HANG this process not found in the list", NULL, 0, 0); continue; }
        {
            ULONG n = *(ULONG *)(e + 4), t;
            char line[80]; wsprintfA(line, "HANG round %d: %lu threads", round + 1, n); rexc_trace(line, NULL, 0, 0);
            for (t = 0; t < n && t < 4096; t++) {
                DWORD tid = *(DWORD *)(e + hdr + t * 0x40 + 0x24);
                if (tid != self) hang_one(ot, tid);
            }
        }
    }
    VirtualFree(buf, 0, MEM_RELEASE);
    return 0;
}
static void hang_init(void)
{
    char v[16]; DWORD tid; int i;
    if (GetEnvironmentVariableA("REX_HANGDUMP", v, sizeof v) <= 0) return;
    for (i = 0, g_hangsec = 0; v[i] >= '0' && v[i] <= '9'; i++) g_hangsec = g_hangsec * 10 + (DWORD)(v[i] - '0');
    if (!g_hangsec) return;
    if (GetVersion() & 0x80000000UL) hang_note_thread();     /* the thread loading REXCORE (the main one, mostly) */
    { HANDLE h = CreateThread(NULL, 0, (GetVersion() & 0x80000000UL) ? hang_thread9x : hang_thread, NULL, 0, &tid); if (h) CloseHandle(h); }
}
#else
static void hang_init(void) { }
static void hang_note_thread(void) { }
#endif
/* the program sets its own filter: ours stays in front of it */
LPTOP_LEVEL_EXCEPTION_FILTER WINAPI rexc_SetUnhandledExceptionFilter(LPTOP_LEVEL_EXCEPTION_FILTER f)
{
    LPTOP_LEVEL_EXCEPTION_FILTER old;
    if (!g_crashon) return SetUnhandledExceptionFilter(f);      /* no report asked for: as the system does it */
    old = g_prevfilt;
    g_prevfilt = f;
    SetUnhandledExceptionFilter(rexc_crashfilter);
    return old;
}

static const char *rexc_wname(LPCWSTR w, char *o, int cb)
{
    int i = 0;
    if (!((ULONG_PTR)w >> 16)) { wsprintfA(o, "#%lu", (DWORD)(ULONG_PTR)w); return o; }
    for (; w[i] && i < cb - 1; i++) o[i] = (char)(w[i] < 128 ? w[i] : '?');
    o[i] = 0;
    return o;
}

typedef HWND (WINAPI *REX_CWW)(DWORD, LPCWSTR, LPCWSTR, DWORD, int, int, int, int, HWND, HMENU, HINSTANCE, LPVOID);
typedef HWND (WINAPI *REX_CWA)(DWORD, LPCSTR, LPCSTR, DWORD, int, int, int, int, HWND, HMENU, HINSTANCE, LPVOID);
static FARPROC user32_fn(const char *n, int wide)
{
    HMODULE u;
    if (wide && (GetVersion() & 0x80000000UL)) {      /* 9x: REXUNI's working *W */
        if (g_uni == NULL) g_uni = LoadLibraryA("REXUNI.DLL");
        if (g_uni) { FARPROC f = GetProcAddress(g_uni, n); if (f) return f; }
    }
    u = GetModuleHandleA("USER32.DLL");
    if (!u) u = LoadLibraryA("USER32.DLL");
    return u ? GetProcAddress(u, n) : NULL;
}
/* NT 3.x cannot load a MENUEX resource, also not the one a window class names: REXSHIM builds it */
static HMENU class_menu(HINSTANCE inst, const void *cls, BOOL wide)
{
    typedef HMENU (WINAPI *P)(HINSTANCE, const void *, BOOL);
    static P f; static int asked;
    DWORD v = GetVersion();
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) >= 4) return NULL;
    if (!asked) {
        asked = 1;
        if (g_shim == NULL) g_shim = LoadLibraryA("REXSHIM.DLL");
        if (g_shim && p_GetProcAddress) f = (P)p_GetProcAddress(g_shim, "RexClassMenu");
    }
    return f ? f(inst, cls, wide) : NULL;
}
/* 3D edges (WS_EX_CLIENTEDGE, WS_EX_STATICEDGE) are Windows 95 / NT 4.0
 * styles; Windows NT 3.x ignores them, and an edit or list box that has only
 * such an edge has no frame at all there - white on a white dialog
 * (measured: PuTTY's configuration dialog on NT 3.51 showed no host name
 * field and no saved-sessions list).  A child window gets WS_BORDER instead. */
/* BS_MULTILINE, BS_PUSHLIKE, BS_BITMAP, BS_ICON are Windows 95's (REXSHIM's RexMultiLineButton, shimapi85.c) */
static void ml_button(HWND w, DWORD st, const void *cls, int wide)
{
    typedef BOOL (WINAPI *P)(HWND);
    static P f; static int asked;
    DWORD v = GetVersion();
    if (!w || !(st & 0x3CC0) || !(st & WS_CHILD) || (v & 0x80000000UL) || LOBYTE(LOWORD(v)) >= 4) return;
    if ((ULONG_PTR)cls >= 0x10000UL && ((wide ? *(const WCHAR *)cls : *(const char *)cls) | 0x20) != 'b') return;      /* the bits mean other things to other classes */
    if (!asked) {
        asked = 1;
        if (g_shim == NULL) g_shim = LoadLibraryA("REXSHIM.DLL");
        if (g_shim && p_GetProcAddress) f = (P)p_GetProcAddress(g_shim, "RexMultiLineButton");
    }
    if (f) f(w);
}
/* a control on NT 3.x: REXSHIM paints the strip beside a tab control's tabs
 * (shimapi94.c) and gives static controls what Windows 95's have (RexCtlFix,
 * shimapi143.c; title: the resource an SS_ICON / SS_BITMAP names), and the
 * texts it and its title bars cannot show are written with others */
static int is_class(const void *cls, BOOL wide, const char *b);
static void tab_fix(HWND w, DWORD st, HINSTANCE inst, const void *title, BOOL wide, const void *cls)
{
    typedef BOOL (WINAPI *P)(HWND, HINSTANCE, const void *, BOOL);
    static P f; static int asked;
    DWORD v = GetVersion();
    if (!w || (!(st & WS_CHILD) && (st & WS_CAPTION) != WS_CAPTION)) return;
    if (((v & 0x80000000UL) || LOBYTE(LOWORD(v)) >= 4) && !((st & WS_CHILD) && LOBYTE(LOWORD(v)) < 6 && (is_class(cls, wide, "button") || is_class(cls, wide, "edit") || (LOWORD(v) == 4 && is_class(cls, wide, "static"))))) return;      /* (later ones: shimapi337.c, 338.c; NT 4.0: 187.c) */
    if (!asked) {
        asked = 1;
        if (g_shim == NULL) g_shim = LoadLibraryA("REXSHIM.DLL");
        if (g_shim && p_GetProcAddress) f = (P)p_GetProcAddress(g_shim, "RexCtlFix");
    }
    if (f) f(w, inst, title, wide);
}
/* the menu USER32 gave a window from its class: REXSHIM's fix-up on NT 3.x (RexMenuFix) */
static void class_menu_fix(HWND w, HINSTANCE inst, const void *cls, BOOL wide)
{
    typedef void (WINAPI *P)(HWND, HINSTANCE, const void *, BOOL);
    static P f; static int asked;
    DWORD v = GetVersion();
    if (!w || (v & 0x80000000UL) || LOBYTE(LOWORD(v)) >= 4) return;
    if (!asked) {
        asked = 1;
        if (g_shim == NULL) g_shim = LoadLibraryA("REXSHIM.DLL");
        if (g_shim && p_GetProcAddress) f = (P)p_GetProcAddress(g_shim, "RexMenuFix");
    }
    if (f) f(w, inst, cls, wide);
}
static int is_class(const void *cls, BOOL wide, const char *b)        /* b: small letters */
{
    int i;
    if (!cls || ((ULONG_PTR)cls >> 16) == 0) return 0;
    for (i = 0; b[i]; i++) if (((wide ? ((const WCHAR *)cls)[i] : ((const char *)cls)[i]) | 0x20) != b[i]) return 0;
    return wide ? !((const WCHAR *)cls)[i] : !((const char *)cls)[i];
}
/* a centred or right-aligned edit field of one line is one of several lines before Windows 98 / 2000 (REXSHIM, shimapi338.c) */
static DWORD align_style(DWORD st, const void *cls, BOOL wide)
{
    DWORD v = GetVersion();
    if (!(st & 3) || (st & (ES_MULTILINE | ES_PASSWORD)) || !(st & WS_CHILD) || !is_class(cls, wide, "edit")) return st;
    if (v & 0x80000000UL ? LOBYTE(LOWORD(v)) != 4 || HIBYTE(LOWORD(v)) != 0 : LOBYTE(LOWORD(v)) >= 5) return st;
    return st | ES_MULTILINE | 0x8000;
}
static DWORD edge_style(DWORD ex, DWORD st, const void *cls, BOOL wide)
{
    DWORD v = GetVersion();
    if (is_class(cls, wide, "button")) return st;       /* it has its own frame */
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) >= 4) return st;
    /* a size grip (SBS_SIZEGRIP, Windows 95): to NT 3.x a scroll bar of 17
     * points with two tiny arrows; its size box is what that is */
    if ((st & 0x0018) == 0x0010 && is_class(cls, wide, "scrollbar")) st ^= 0x0018;       /* SBS_SIZEGRIP -> SBS_SIZEBOX */
    if ((st & WS_CHILD) && (ex & (0x00000200UL | 0x00020000UL)) && !(st & (WS_BORDER | WS_DLGFRAME))) st |= WS_BORDER;
    return st;
}
/* ... and what it asked for is kept: GetWindowLong(GWL_EXSTYLE) answers it
 * (REXSHIM, shimapi80.c), and AdjustWindowRectEx counts with it - programs
 * work out how high an edit field has to be from these two (Eclipse's were
 * four pixels too low for their text on NT 3.1) */
static void edge_note(HWND w, DWORD ex)
{
    DWORD v = GetVersion();
    if (!w || !(ex & 0x00020200UL) || (v & 0x80000000UL) || LOBYTE(LOWORD(v)) >= 4 || !IsWindow(w)) return;
    if (RemovePropA(w, "RexEdgeOwn")) return;                                 /* (the window has changed them itself in the meantime) */
    SetPropA(w, "RexEdge", (HANDLE)(ULONG_PTR)(ex & 0x00020200UL));
}
/* a toolbar that keeps its width (REXSHIM, shimapi158.c) */
static DWORD bar_style(DWORD st, const void *cls, BOOL wide)
{
    typedef DWORD (WINAPI *P)(DWORD); static P f; static int asked;
    if ((st & 0x0C) != 0x08 || !is_class(cls, wide, "toolbarwindow32")) return st;
    if (!asked) { asked = 1; if (g_shim == NULL) g_shim = LoadLibraryA("REXSHIM.DLL"); if (g_shim && p_GetProcAddress) f = (P)p_GetProcAddress(g_shim, "RexBarStyle"); }
    return f ? f(st) : st;
}
/* CW_USEDEFAULT on Windows NT 3.x: a window without a size of its own gets a
 * quarter of the screen (measured on NT 3.1 at 640x480: 320x240) and HxD's
 * panels did not fit into it.  Windows 95 / NT 4.0 and later give three
 * quarters of the width and of the height, one title bar further right and
 * down for each window - the size programs of that time are laid out for.
 * A size or place given at the program's start (STARTUPINFO) stands. */
typedef struct { int x, y, hit; } RX_CASC;
static BOOL CALLBACK casc_enum(HWND w, LPARAM lp)
{
    RX_CASC *c = (RX_CASC *)lp; RECT r;
    if (IsWindowVisible(w) && !IsIconic(w) && GetWindowRect(w, &r) && r.left == c->x && r.top == c->y) { c->hit = 1; return FALSE; }
    return TRUE;
}
static void default_place(DWORD st, int *x, int *y, int *w, int *h)
{
    STARTUPINFOA si; int sw, sh, step, k, n;
    if (!nt3x() || (st & (WS_POPUP | WS_CHILD)) || *w != CW_USEDEFAULT) return;
    if (*x == CW_USEDEFAULT && (st & WS_VISIBLE) && *y != CW_USEDEFAULT) return;   /* y: a show command */
    memset(&si, 0, sizeof si); si.cb = sizeof si;
    GetStartupInfoA(&si);
    if (si.dwFlags & (STARTF_USESIZE | STARTF_USEPOSITION)) return;
    sw = GetSystemMetrics(SM_CXSCREEN); sh = GetSystemMetrics(SM_CYSCREEN);
    if (sw <= 0 || sh <= 0) return;
    *w = sw * 3 / 4; *h = sh * 3 / 4;
    if (*x != CW_USEDEFAULT) return;
    step = GetSystemMetrics(SM_CYCAPTION) + GetSystemMetrics(SM_CYFRAME);
    n = step > 0 ? (sh - *h) / step : 0;
    *x = *y = 0;
    for (k = 0; k <= n; k++) {                       /* the first place no window starts at */
        RX_CASC c; c.x = c.y = k * step; c.hit = 0;
        EnumWindows((WNDENUMPROC)casc_enum, (LPARAM)&c);
        if (!c.hit) { *x = *y = k * step; break; }
    }
}
/* ---- Two sets of common controls ------------------------------------------
 * Windows 95 and NT 4.0 have a COMCTL32.DLL that is too old for today's
 * programs; they get ReactOS's as RXCOMCTL.DLL.  Both register the same
 * window classes ("SysListView32", "ToolbarWindow32" ...) for the whole
 * process, and the first one wins: the system's own dialogs then ran on
 * RetroExtender's controls and gave them image lists of the system's
 * COMCTL32, which are something else to them.  Measured on Windows 95: the
 * Open dialog ended in a blue screen (exception 06 at 0000:001B), or did not
 * come up at all (Notepad++, PuTTY).
 * So the classes RXCOMCTL.DLL registers are made local to its module, and are
 * registered again for a module of the program when it first needs one: when
 * it makes such a window, asks for the class, or names it in a dialog
 * template (REXSHIM, shimapi25.c).  A window class of the program's module
 * goes before a global one, so the program's windows are RetroExtender's
 * controls and the system's windows are the system's. */
typedef struct { WCHAR n[40]; WNDCLASSW c; } RX_CCLS;
static RX_CCLS g_ccls[48]; static int g_nccls;
static HMODULE g_ccm; static HINSTANCE g_cci2[64]; static int g_ncci2;
static HMODULE cc_module(void) { return GetModuleHandleA("RXCOMCTL.DLL"); }
static int cc_from(const void *ret)                       /* does the call come from RXCOMCTL.DLL? */
{
    HMODULE m = cc_module(); const BYTE *b = (const BYTE *)m;
    if (!m) return 0;
    return (const BYTE *)ret >= b && (const BYTE *)ret < b + ((const IMAGE_NT_HEADERS *)(b + ((const IMAGE_DOS_HEADER *)b)->e_lfanew))->OptionalHeader.SizeOfImage;
}
/* what the name would be bound to without this: REXUNI's on 9x, REXSHIM's where it takes over, else the system's */
static FARPROC cc_next(const char *n)
{
    typedef int (WINAPI *PW)(const char *); HMODULE u = GetModuleHandleA("USER32.DLL"); FARPROC f; PW w; int k = lstrlenA(n);
    if ((GetVersion() & 0x80000000UL) && n[k - 1] == 'W') {
        if (g_uni == NULL) g_uni = LoadLibraryA("REXUNI.DLL");
        if (g_uni && (f = GetProcAddress(g_uni, n)) != NULL) return f;
    }
    if (g_shim == NULL) g_shim = LoadLibraryA("REXSHIM.DLL");
    w = g_shim ? (PW)GetProcAddress(g_shim, "RexWantsOverride") : NULL;
    if (w && w(n) && (f = GetProcAddress(g_shim, n)) != NULL) return f;
    f = u ? GetProcAddress(u, n) : NULL;
    return f || !g_shim ? f : GetProcAddress(g_shim, n);
}
static int cc_find(const void *cls, int wide)
{
    int i, k;
    if (!g_nccls || !((ULONG_PTR)cls >> 16)) return -1;
    for (i = 0; i < g_nccls; i++) {
        const WCHAR *n = g_ccls[i].n;
        for (k = 0; k < 40; k++) {
            WCHAR a = wide ? ((const WCHAR *)cls)[k] : (WCHAR)((const BYTE *)cls)[k], b = n[k];
            if (a >= 'A' && a <= 'Z') a += 32;
            if (b >= 'A' && b <= 'Z') b += 32;
            if (a != b) break;
            if (!a) return i;
        }
    }
    return -1;
}
/* A program with a comctl32 6 manifest need not call InitCommonControls: since
 * Windows XP the first window of such a class loads and registers them.  Here
 * the first one was the system's control when nothing had asked for ours yet
 * (Rufus on Windows 98: the toolbar it takes its sizes from; that COMCTL32
 * does not know TB_GETIDEALSIZE, and the dialog was laid out with 6 pixels).
 * So RXCOMCTL.DLL, when the program has it (loaded, or beside it and not
 * loaded yet: delayed imports), registers its classes at the first name that
 * is one of them. */
static void cc_first(const void *cls, int wide)
{
    static const char *const pre[] = { "msctls_", "sys", "toolbarwindow32", "comboboxex32", "rebarwindow32", "tooltips_class32", "nativefontctl" };
    typedef BOOL (WINAPI *ICCEX)(const void *); static int done; int i, k; HMODULE m; ICCEX ex; DWORD icc[2], e; char al[MAX_PATH];
    if (done || !((ULONG_PTR)cls >> 16)) return;
    for (i = 0; i < (int)(sizeof pre / sizeof pre[0]); i++) {
        for (k = 0; pre[i][k]; k++) {
            WCHAR a = wide ? ((const WCHAR *)cls)[k] : (WCHAR)((const BYTE *)cls)[k];
            if (a >= 'A' && a <= 'Z') a += 32;
            if (a != (WCHAR)pre[i][k]) break;
        }
        if (!pre[i][k]) break;
    }
    if (i == (int)(sizeof pre / sizeof pre[0])) return;
    e = GetLastError(); m = cc_module();
    if (!m && ros_alias_a("comctl32.dll", 0, al) == al) { rexc_LoadLibraryA("comctl32.dll"); m = cc_module(); }
    if (!m) { SetLastError(e); return; }                 /* (a program with the system's controls) */
    done = 1;
    ex = (ICCEX)GetProcAddress(m, "InitCommonControlsEx"); icc[0] = sizeof icc; icc[1] = 0x3FFF;      /* every ICC_* class set */
    if (ex) ex(icc);
    SetLastError(e);
}
typedef ATOM (WINAPI *RX_RCW)(const WNDCLASSW *); typedef BOOL (WINAPI *RX_GCW)(HINSTANCE, LPCWSTR, LPWNDCLASSW); typedef BOOL (WINAPI *RX_UCW)(LPCWSTR, HINSTANCE);
static RX_RCW cc_rcw(void) { static RX_RCW f; if (!f) f = (RX_RCW)cc_next("RegisterClassW"); return f; }
static RX_GCW cc_gcw(void) { static RX_GCW f; if (!f) f = (RX_GCW)cc_next("GetClassInfoW"); return f; }
/* the module whose class is meant when INST wants a window of class CLS:
 * INST itself, with the class registered for it, or RXCOMCTL.DLL */
HINSTANCE WINAPI RexCcInst(HINSTANCE inst, const void *cls, int wide)
{
    int k, i; WNDCLASSW w; RX_RCW reg = cc_rcw(); RX_GCW get = cc_gcw();
    if (!g_nccls) cc_first(cls, wide);
    k = cc_find(cls, wide);
    if (k < 0) return inst;
    if (!inst || inst == (HINSTANCE)g_ccm || !reg || !get) return (HINSTANCE)g_ccm;
    memset(&w, 0, sizeof w);
    if (get(inst, g_ccls[k].n, &w) && (w.lpfnWndProc == g_ccls[k].c.lpfnWndProc || !(w.style & CS_GLOBALCLASS))) return inst;      /* there, or the program's own of that name */
    w = g_ccls[k].c; w.hInstance = inst; w.lpszClassName = g_ccls[k].n;
    if (!reg(&w)) { rexc_trace("a control class could not be registered for this module", "", (DWORD)(ULONG_PTR)inst, GetLastError()); return (HINSTANCE)g_ccm; }
    for (i = 0; i < g_ncci2 && g_cci2[i] != inst; i++) ;
    if (i == g_ncci2 && i < 64) g_cci2[g_ncci2++] = inst;
    return inst;
}
static ATOM cc_register(const WNDCLASSW *c)
{
    RX_CCLS *e; int k = cc_find(c->lpszClassName, 1); ATOM a; RX_RCW reg = cc_rcw(); WNDCLASSW w;
    if (!reg) return 0;
    if (g_ccm != cc_module()) { g_ccm = cc_module(); g_nccls = 0; k = -1; }
    w = *c; w.style &= ~(UINT)CS_GLOBALCLASS; w.hInstance = (HINSTANCE)g_ccm;
    a = reg(&w);
    if (k < 0 && ((ULONG_PTR)c->lpszClassName >> 16) && lstrlenW(c->lpszClassName) < 40 && g_nccls < 48) k = g_nccls;
    if (k < 0) return a;
    e = &g_ccls[k]; lstrcpyW(e->n, c->lpszClassName); e->c = w; e->c.lpszClassName = e->n;
    if (k == g_nccls) g_nccls++;
    return a;
}
ATOM WINAPI rexc_RegisterClassW(const WNDCLASSW *c)
{
    RX_RCW f = cc_rcw(); const void *ret = ((void *const *)&c)[-1];
    if (c && (c->style & CS_GLOBALCLASS) && cc_from(ret)) return cc_register(c);
    return f ? f(c) : 0;
}
ATOM WINAPI rexc_RegisterClassExW(const WNDCLASSEXW *c)
{
    typedef ATOM (WINAPI *P)(const WNDCLASSEXW *); static P f; const void *ret = ((void *const *)&c)[-1];
    if (c && (c->style & CS_GLOBALCLASS) && cc_from(ret)) {
        WNDCLASSW w; w.style = c->style; w.lpfnWndProc = c->lpfnWndProc; w.cbClsExtra = c->cbClsExtra; w.cbWndExtra = c->cbWndExtra; w.hInstance = c->hInstance; w.hIcon = c->hIcon;
        w.hCursor = c->hCursor; w.hbrBackground = c->hbrBackground; w.lpszMenuName = c->lpszMenuName; w.lpszClassName = c->lpszClassName;
        return cc_register(&w);
    }
    if (!f) f = (P)cc_next("RegisterClassExW");
    return f ? f(c) : 0;
}
BOOL WINAPI rexc_UnregisterClassW(LPCWSTR n, HINSTANCE inst)
{
    static RX_UCW f; const void *ret = ((void *const *)&n)[-1]; int k, i; BOOL r;
    if (!f) f = (RX_UCW)cc_next("UnregisterClassW");
    if (!f) return FALSE;
    if ((k = cc_find(n, 1)) < 0 || !cc_from(ret)) return f(n, inst);
    for (i = 0; i < g_ncci2; i++) f(n, g_cci2[i]);
    r = f(n, (HINSTANCE)g_ccm);
    if (k < --g_nccls) { g_ccls[k] = g_ccls[g_nccls]; g_ccls[k].c.lpszClassName = g_ccls[k].n; }
    return r;
}
BOOL WINAPI rexc_GetClassInfoW(HINSTANCE i, LPCWSTR n, LPWNDCLASSW c) { RX_GCW f = cc_gcw(); return f ? f(RexCcInst(i, n, 1), n, c) : FALSE; }
BOOL WINAPI rexc_GetClassInfoA(HINSTANCE i, LPCSTR n, LPWNDCLASSA c) { typedef BOOL (WINAPI *P)(HINSTANCE, LPCSTR, LPWNDCLASSA); static P f; if (!f) f = (P)cc_next("GetClassInfoA"); return f ? f(RexCcInst(i, n, 0), n, c) : FALSE; }
BOOL WINAPI rexc_GetClassInfoExW(HINSTANCE i, LPCWSTR n, LPWNDCLASSEXW c) { typedef BOOL (WINAPI *P)(HINSTANCE, LPCWSTR, LPWNDCLASSEXW); static P f; if (!f) f = (P)cc_next("GetClassInfoExW"); return f ? f(RexCcInst(i, n, 1), n, c) : FALSE; }
BOOL WINAPI rexc_GetClassInfoExA(HINSTANCE i, LPCSTR n, LPWNDCLASSEXA c) { typedef BOOL (WINAPI *P)(HINSTANCE, LPCSTR, LPWNDCLASSEXA); static P f; if (!f) f = (P)cc_next("GetClassInfoExA"); return f ? f(RexCcInst(i, n, 0), n, c) : FALSE; }

/* REX_TRACE_WIN=1 with REX_TRACE: every window a program makes, whose class it is, its procedure */
static HWND winlog(HWND w, const void *cls, int wide, HINSTANCE asked, HINSTANCE inst)
{
    static int on = -1; char c[80], d[180], v[4]; DWORD e = GetLastError(); int i;
    if (on < 0) on = GetEnvironmentVariableA("REX_TRACE_WIN", v, sizeof v) > 0;
    if (!on) return w;
    if (!((ULONG_PTR)cls >> 16)) wsprintfA(c, "#%lu", (DWORD)(ULONG_PTR)cls);
    else for (i = 0; i < 79; i++) if ((c[i] = wide ? (char)((const WCHAR *)cls)[i] : ((const char *)cls)[i]) == 0) break;
    c[79] = 0;
    wsprintfA(d, "%s for %08lx as %08lx, class of %08lx, procedure %08lx, parent %08lx", c, (DWORD)(ULONG_PTR)asked, (DWORD)(ULONG_PTR)inst, w ? GetClassLongA(w, -16 /* GCL_HMODULE */) : 0, w ? (DWORD)GetWindowLongA(w, -4 /* GWL_WNDPROC */) : 0, w ? (DWORD)(ULONG_PTR)GetParent(w) : 0);
    SetLastError(e); rexc_trace("window", d, (DWORD)(ULONG_PTR)w, (DWORD)g_nccls);
    SetLastError(e);
    return w;
}
/* A window of a common control's class in a program that never loaded COMCTL32: from Vista
 * on it is there all the same; 2000 and XP say 1407 (shimapi25.c does it for dialogs).
 * 1: loaded now, try again. */
static int cc_late(const void *cls, int wide)
{
    static const char *const pre[] = { "msctls_", "Sys", "ToolbarWindow32", "ComboBoxEx32", "ReBarWindow32", "tooltips_class32", "NativeFontCtl" };
    static int done; DWORD e = GetLastError(), v = GetVersion(), icc[2]; char c[64]; int i; HMODULE m; BOOL (WINAPI *ex)(const void *);
    if (done || (e != 1407 && e != 1411) || ((ULONG_PTR)cls >> 16) == 0 || (v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 5) return 0;
    for (i = 0; i < 63; i++) { c[i] = wide ? (char)((const WCHAR *)cls)[i] : ((const char *)cls)[i]; if (!c[i]) break; }
    c[i] = 0;
    for (i = 0; i < (int)(sizeof pre / sizeof pre[0]); i++) if (!rexl_strnicmp(c, pre[i], lstrlenA(pre[i]))) break;
    if (i == (int)(sizeof pre / sizeof pre[0])) return 0;
    done = 1; m = LoadLibraryA("COMCTL32.DLL"); *(FARPROC *)&ex = m ? p_GetProcAddress(m, "InitCommonControlsEx") : NULL;
    icc[0] = sizeof icc; icc[1] = 0x3FFF; if (!ex || !ex(icc)) { SetLastError(e); return 0; }
    rexc_trace("common controls loaded for a program that uses them without", c, 0, 0); return 1;
}
HWND WINAPI rexc_CreateWindowExW(DWORD ex, LPCWSTR cls, LPCWSTR name, DWORD st, int x, int y, int w, int h,
                                 HWND parent, HMENU menu, HINSTANCE inst, LPVOID param)
{
    static REX_CWW real = NULL; HINSTANCE asked = inst;
    if (!real) real = (REX_CWW)user32_fn("CreateWindowExW", 1);
    inst = RexCcInst(inst, cls, 1);
    if (!real) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return NULL; }
    if (parent == RX_HWND_MESSAGE && no_msgonly()) {
        parent = NULL; menu = NULL;
        st = (st & ~(WS_VISIBLE | WS_CHILD)) | WS_POPUP;
        ex |= WS_EX_TOOLWINDOW;
    }
    {
        int cm = !menu && !(st & WS_CHILD);
        if (cm) menu = class_menu(inst, cls, TRUE);
        st = align_style(bar_style(edge_style(ex, st, cls, TRUE), cls, TRUE), cls, TRUE);
        default_place(st, &x, &y, &w, &h);
        {
            HWND r = real(rexl_exstyle(ex), cls, name, st, x, y, w, h, parent, menu, inst, param);
            if (!r && cc_late(cls, 1)) r = real(rexl_exstyle(ex), cls, name, st, x, y, w, h, parent, menu, inst, param);
            if (!r) { char c[128]; rexc_trace("CreateWindowExW failed", rexc_wname(cls, c, sizeof c), (DWORD)(ULONG_PTR)inst, st); }
            else { edge_note(r, ex); ml_button(r, st, cls, TRUE); tab_fix(r, st, inst, name, TRUE, cls); if (cm && !menu && IsWindow(r)) class_menu_fix(r, inst, cls, TRUE); }
            return winlog(r, cls, 1, asked, inst);
        }
    }
}
HWND WINAPI rexc_CreateWindowExA(DWORD ex, LPCSTR cls, LPCSTR name, DWORD st, int x, int y, int w, int h,
                                 HWND parent, HMENU menu, HINSTANCE inst, LPVOID param)
{
    static REX_CWA real = NULL; HINSTANCE asked = inst;
    if (!real) real = (REX_CWA)user32_fn("CreateWindowExA", 0);
    inst = RexCcInst(inst, cls, 0);
    if (!real) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return NULL; }
    if (parent == RX_HWND_MESSAGE && no_msgonly()) {
        parent = NULL; menu = NULL;
        st = (st & ~(WS_VISIBLE | WS_CHILD)) | WS_POPUP;
        ex |= WS_EX_TOOLWINDOW;
    }
    {
        int cm = !menu && !(st & WS_CHILD);
        if (cm) menu = class_menu(inst, cls, FALSE);
        st = align_style(bar_style(edge_style(ex, st, cls, FALSE), cls, FALSE), cls, FALSE);
        default_place(st, &x, &y, &w, &h);
        {
            HWND r = real(rexl_exstyle(ex), cls, name, st, x, y, w, h, parent, menu, inst, param);
            if (!r && cc_late(cls, 0)) r = real(rexl_exstyle(ex), cls, name, st, x, y, w, h, parent, menu, inst, param);
            if (r) { edge_note(r, ex); ml_button(r, st, cls, FALSE); tab_fix(r, st, inst, name, FALSE, cls); if (cm && !menu && IsWindow(r)) class_menu_fix(r, inst, cls, FALSE); }
            return winlog(r, cls, 0, asked, inst);
        }
    }
}

/* GetEnvironmentVariable: a missing variable must report
 * ERROR_ENVVAR_NOT_FOUND.  Windows NT 3.1 returns 0 and leaves the last
 * error alone, and callers that clear it first (Rust's std::env::var) then
 * take the variable for an existing, empty one.  And one that is there and
 * empty ("HOMESHARE=" of every log-on) looks the same on NT 3.x: 0, no word in
 * the buffer.  There REXSHIM reads the environment itself (shimapi221.c;
 * Node.js could not start a worker thread, and so VS Code's debugger). */
#define RX_ENV_SENTINEL 0xA5E00001UL
typedef DWORD (WINAPI *REX_GEVW)(LPCWSTR, LPWSTR, DWORD);
typedef DWORD (WINAPI *REX_GEVA)(LPCSTR, LPSTR, DWORD);
static DWORD env_fix(DWORD r, DWORD e0)
{
    DWORD e = GetLastError();
    if (e == RX_ENV_SENTINEL) SetLastError(r ? e0 : 203 /* ERROR_ENVVAR_NOT_FOUND */);
    return r;
}
DWORD WINAPI rexc_GetEnvironmentVariableW(LPCWSTR n, LPWSTR b, DWORD c)
{
    static REX_GEVW real = NULL, shim = NULL;
    DWORD e0 = GetLastError();
    if (nt3x()) {
        if (!shim) { if (g_shim == NULL) g_shim = LoadLibraryA("REXSHIM.DLL"); shim = g_shim ? (REX_GEVW)p_GetProcAddress(g_shim, "GetEnvironmentVariableW") : NULL; SetLastError(e0); }
        if (shim) return shim(n, b, c);
    }
    if (!real) {
        if (GetVersion() & 0x80000000UL) {
            if (g_uni == NULL) g_uni = LoadLibraryA("REXUNI.DLL");
            if (g_uni) real = (REX_GEVW)GetProcAddress(g_uni, "GetEnvironmentVariableW");
        }
        if (!real) real = (REX_GEVW)GetProcAddress(GetModuleHandleA("kernel32.dll"), "GetEnvironmentVariableW");
        if (!real) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return 0; }
    }
    SetLastError(RX_ENV_SENTINEL);
    return env_fix(real(n, b, c), e0);
}
DWORD WINAPI rexc_GetEnvironmentVariableA(LPCSTR n, LPSTR b, DWORD c)
{
    static REX_GEVA real = NULL, shim = NULL;
    DWORD e0 = GetLastError();
    if (nt3x()) {
        if (!shim) { if (g_shim == NULL) g_shim = LoadLibraryA("REXSHIM.DLL"); shim = g_shim ? (REX_GEVA)p_GetProcAddress(g_shim, "GetEnvironmentVariableA") : NULL; SetLastError(e0); }
        if (shim) return shim(n, b, c);
    }
    if (!real) real = (REX_GEVA)GetProcAddress(GetModuleHandleA("kernel32.dll"), "GetEnvironmentVariableA");
    if (!real) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return 0; }
    SetLastError(RX_ENV_SENTINEL);
    return env_fix(real(n, b, c), e0);
}

/* ---- registry -------------------------------------------------------------
 * Windows NT 3.1's registry API reads and writes through every "optional"
 * pointer without a NULL check: RegQueryInfoKeyW(key, NULL, NULL, ...) is an
 * access violation inside ADVAPI32.  On NT 3.x the optional outputs a caller
 * left NULL are given somewhere to go.
 * KEY_WOW64_64KEY / KEY_WOW64_32KEY (0x100 / 0x200) are not access rights a
 * key object knows before Windows XP: they are dropped there. */
static int nt3_host(void) { DWORD v = GetVersion(); return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) < 4; }
static int pre_xp(void)
{
    DWORD v = GetVersion();
    return (v & 0x80000000UL) || LOBYTE(LOWORD(v)) < 5 || (LOBYTE(LOWORD(v)) == 5 && HIBYTE(LOWORD(v)) == 0);
}
static FARPROC adv_fn(const char *n, int wide)
{
    HMODULE a;
    if (wide && (GetVersion() & 0x80000000UL)) {      /* 9x: REXUNI's working *W */
        if (g_uni == NULL) g_uni = LoadLibraryA("REXUNI.DLL");
        if (g_uni) { FARPROC f = GetProcAddress(g_uni, n); if (f) return f; }
    }
    a = GetModuleHandleA("ADVAPI32.DLL");
    if (!a) a = LoadLibraryA("ADVAPI32.DLL");
    return a ? GetProcAddress(a, n) : NULL;
}
typedef LONG (WINAPI *REX_RQI)(HKEY, void *, LPDWORD, LPDWORD, LPDWORD, LPDWORD, LPDWORD, LPDWORD, LPDWORD, LPDWORD, LPDWORD, PFILETIME);
typedef LONG (WINAPI *REX_RQV)(HKEY, const void *, LPDWORD, LPDWORD, LPBYTE, LPDWORD);
typedef LONG (WINAPI *REX_REK)(HKEY, DWORD, void *, LPDWORD, LPDWORD, void *, LPDWORD, PFILETIME);
typedef LONG (WINAPI *REX_REV)(HKEY, DWORD, void *, LPDWORD, LPDWORD, LPDWORD, LPBYTE, LPDWORD);
typedef LONG (WINAPI *REX_RCK)(HKEY, const void *, DWORD, void *, DWORD, REGSAM, LPSECURITY_ATTRIBUTES, PHKEY, LPDWORD);
typedef LONG (WINAPI *REX_ROK)(HKEY, const void *, DWORD, REGSAM, PHKEY);

static LONG reg_qinfo(REX_RQI real, HKEY k, void *cls, LPDWORD ccls, LPDWORD res, LPDWORD nsub, LPDWORD maxsub,
                      LPDWORD maxcls, LPDWORD nval, LPDWORD maxname, LPDWORD maxval, LPDWORD sd, PFILETIME ft)
{
    WCHAR cbuf[260]; DWORD cc = 260, d[7]; FILETIME f; LONG r;
    if (!real) return ERROR_CALL_NOT_IMPLEMENTED;
    if (!nt3_host()) return real(k, cls, ccls, res, nsub, maxsub, maxcls, nval, maxname, maxval, sd, ft);
    if (!cls || !ccls) { cls = cbuf; ccls = &cc; }
    r = real(k, cls, ccls, NULL, nsub ? nsub : &d[0], maxsub ? maxsub : &d[1], maxcls ? maxcls : &d[2],
             nval ? nval : &d[3], maxname ? maxname : &d[4], maxval ? maxval : &d[5], sd ? sd : &d[6], ft ? ft : &f);
    if (r == ERROR_MORE_DATA && ccls == &cc) r = ERROR_SUCCESS;     /* a class name nobody asked for */
    return r;
}
static LONG reg_qval(REX_RQV real, HKEY k, const void *name, LPDWORD res, LPDWORD type, LPBYTE data, LPDWORD cb)
{
    DWORD t, c = 0; LONG r;
    if (!real) return ERROR_CALL_NOT_IMPLEMENTED;
    if (!nt3_host()) return real(k, name, res, type, data, cb);
    if (cb) return real(k, name, NULL, type ? type : &t, data, cb);
    r = real(k, name, NULL, type ? type : &t, NULL, &c);            /* "does it exist / which type" */
    return r == ERROR_MORE_DATA ? ERROR_SUCCESS : r;
}
static LONG reg_ekey(REX_REK real, HKEY k, DWORD i, void *name, LPDWORD cname, LPDWORD res, void *cls, LPDWORD ccls, PFILETIME ft)
{
    WCHAR cbuf[260]; DWORD cc = 260; FILETIME f;
    if (!real) return ERROR_CALL_NOT_IMPLEMENTED;
    if (!nt3_host()) return real(k, i, name, cname, res, cls, ccls, ft);
    if (!cls || !ccls) { cls = cbuf; ccls = &cc; }
    return real(k, i, name, cname, NULL, cls, ccls, ft ? ft : &f);
}
static LONG reg_eval(REX_REV real, HKEY k, DWORD i, void *name, LPDWORD cname, LPDWORD res, LPDWORD type, LPBYTE data, LPDWORD cb)
{
    DWORD t, c, n0, tries; LPBYTE tmp; LONG r;
    if (!real) return ERROR_CALL_NOT_IMPLEMENTED;
    if (!nt3_host()) return real(k, i, name, cname, res, type, data, cb);
    if (cb) return real(k, i, name, cname, NULL, type ? type : &t, data, cb);
    /* no data wanted: enumerate into a scratch buffer that is large enough */
    n0 = cname ? *cname : 0; c = 0x1000; r = ERROR_NOT_ENOUGH_MEMORY;
    for (tries = 0; tries < 4; tries++) {
        DWORD cc = c;
        tmp = (LPBYTE)HeapAlloc(GetProcessHeap(), 0, c);
        if (!tmp) return ERROR_NOT_ENOUGH_MEMORY;
        if (cname) *cname = n0;
        r = real(k, i, name, cname, NULL, type ? type : &t, tmp, &cc);
        HeapFree(GetProcessHeap(), 0, tmp);
        if (r != ERROR_MORE_DATA || cc <= c) break;
        c = cc + 16;
    }
    return r;
}
#define RX_WOW64_KEYS 0x300UL
LONG WINAPI rexc_RegQueryInfoKeyW(HKEY k, LPWSTR cls, LPDWORD ccls, LPDWORD res, LPDWORD a, LPDWORD b, LPDWORD c, LPDWORD d, LPDWORD e, LPDWORD f, LPDWORD g, PFILETIME ft)
{ static REX_RQI real; if (!real) real = (REX_RQI)adv_fn("RegQueryInfoKeyW", 1); return reg_qinfo(real, k, cls, ccls, res, a, b, c, d, e, f, g, ft); }
LONG WINAPI rexc_RegQueryInfoKeyA(HKEY k, LPSTR cls, LPDWORD ccls, LPDWORD res, LPDWORD a, LPDWORD b, LPDWORD c, LPDWORD d, LPDWORD e, LPDWORD f, LPDWORD g, PFILETIME ft)
{ static REX_RQI real; if (!real) real = (REX_RQI)adv_fn("RegQueryInfoKeyA", 0); return reg_qinfo(real, k, cls, ccls, res, a, b, c, d, e, f, g, ft); }
/* The Windows version as the registry has it: setup programs ask there for
 * the service pack and the build instead of calling GetVersionEx (measured:
 * the .NET Framework 2.0 SP1 setup wants CSDVersion >= 1024, Service Pack 4,
 * in System\\CurrentControlSet\\Control\\Windows and stopped on NT 3.1 in
 * the Windows 2000 mode).  Under a compatibility mode the values of
 *     ...\\Control\\Windows                  CSDVersion (a number)
 *     ...\\Microsoft\\Windows NT\\CurrentVersion  CurrentVersion, CurrentBuild,
 *         CurrentBuildNumber, CSDVersion, ProductName, and for Windows 10
 *         CurrentMajorVersionNumber / CurrentMinorVersionNumber
 * are the mode's.  Which key a handle is shows in its other values. */
static int ver_key(HKEY k)
{
    static REX_RQV q; DWORD c, t;
    if (!q) q = (REX_RQV)adv_fn("RegQueryValueExA", 0);
    if (!q) return 0;
#define HAS_VAL(n) (c = 0, t = 0, (q(k, n, NULL, &t, NULL, &c) == ERROR_SUCCESS || c) && (t == REG_SZ || t == REG_EXPAND_SZ))
    if (HAS_VAL("SystemRoot") && HAS_VAL("CurrentVersion")) return 2;
    if (GetVersion() & 0x80000000UL) return HAS_VAL("SystemRoot") && HAS_VAL("VersionNumber") ? 3 : 0;      /* ...\\Windows\\CurrentVersion of 9x, see nt9_cut */
    if (HAS_VAL("SystemDirectory") && !HAS_VAL("CurrentVersion")) return 1;
#undef HAS_VAL
    return 0;
}
/* the mode's answer: 0 none, 1 text in s, 2 number in v, 3 "no such value" */
static int ver_value(HKEY k, const char *n, char *s, DWORD *v)
{
    static const char *const N[] = { "CSDVersion", "CurrentVersion", "CurrentBuildNumber", "CurrentBuild", "ProductName", "CurrentMajorVersionNumber", "CurrentMinorVersionNumber",
                                     "VersionNumber", "SubVersionNumber", "Version" };      /* the last three: Windows 9x only, no NT has them */
    int i, w;
    if (!g_spoof_on || g_os.plat != 2) return 0;
    for (i = 0; i < 10; i++) if (!lstrcmpiA(n, N[i])) break;
    if (i == 10 || (i >= 7 && !(GetVersion() & 0x80000000UL)) || !(w = ver_key(k))) return 0;
    if (i >= 7) return 3;
    if (w == 1) { if (i) return 0; *v = (DWORD)g_os.sp << 8; return 2; }
    if (i >= 5) { if (g_os.major < 10) return 3; *v = i == 5 ? g_os.major : g_os.minor; return 2; }
    if (i == 0) { if (!g_os.csd || !g_os.csd[0]) return 3; lstrcpyA(s, g_os.csd); }
    else if (i == 1) { if (g_os.major >= 10) lstrcpyA(s, "6.3"); else wsprintfA(s, "%d.%d", (int)g_os.major, (int)g_os.minor); }
    else if (i == 4) { wsprintfA(s, g_os.major == 5 ? "Microsoft %s" : g_os.product == 1 ? (g_os.major >= 10 ? "%s Pro" : "%s Professional") : "%s Standard", g_os.label ? g_os.label : "Windows"); }
    else wsprintfA(s, "%lu", g_os.build);
    return 1;
}
#define VER_LETTER(c) ((c) == 'c' || (c) == 'p' || (c) == 'v' || (c) == 's')      /* how ver_value's names begin */
static LONG ver_answer(int r, const char *s, DWORD v, int wide, LPDWORD t, LPBYTE d, LPDWORD cb)
{
    DWORD n, i;
    if (r == 3) return ERROR_FILE_NOT_FOUND;
    if (t) *t = r == 2 ? REG_DWORD : REG_SZ;
    n = r == 2 ? 4 : ((DWORD)lstrlenA(s) + 1) * (wide ? 2 : 1);
    if (d && (!cb || *cb < n)) { if (!cb) return ERROR_INVALID_PARAMETER; *cb = n; return ERROR_MORE_DATA; }
    if (cb) *cb = n;
    if (d) {
        if (r == 2) *(DWORD *)d = v;
        else if (wide) for (i = 0; i < n / 2; i++) ((WCHAR *)d)[i] = (WCHAR)(BYTE)s[i];
        else memcpy(d, s, n);
    }
    return ERROR_SUCCESS;
}
/* Windows NT 3.x lists its TrueType fonts in the registry by .FOT files
 * (16-bit resource files that only name the font file), later systems by the
 * .TTF itself, which is what programs that read font files want (GDI+, Java,
 * FreeType users).  A value "ARIAL.FOT" is answered as "ARIAL.TTF" when that
 * file is in the 16-bit system folder, where NT 3.x keeps both. */
static void fot_value(int wide, const BYTE *d, const DWORD *cb)
{
    char n[MAX_PATH + 40]; int i, k, w = wide ? 2 : 1, len; BYTE *t = (BYTE *)d;
    if (!d || !cb || *cb < (DWORD)(6 * w) || *cb > (DWORD)(80 * w)) return;
    len = (int)(*cb / w);
    while (len > 0 && !t[(len - 1) * w] && (!wide || !t[(len - 1) * w + 1])) len--;
    if (len < 5) return;
    for (i = 0; i < 4; i++) { BYTE c = t[(len - 4 + i) * w]; if ((c | 32) != ".fot"[i] || (wide && t[(len - 4 + i) * w + 1])) return; }
    k = (int)GetWindowsDirectoryA(n, MAX_PATH);
    if (k <= 0 || k >= MAX_PATH) return;
    lstrcpyA(n + k, "\\SYSTEM\\"); k += 8;
    for (i = 0; i < len; i++) { if ((wide && t[i * w + 1]) || t[i * w] == '\\' || t[i * w] == ':') return; n[k + i] = (char)t[i * w]; }
    n[k + len] = 0; n[k + len - 3] = 'T'; n[k + len - 2] = 'T'; n[k + len - 1] = 'F';
    if (GetFileAttributesA(n) == 0xFFFFFFFFUL) return;
    for (i = 0; i < 3; i++) t[(len - 3 + i) * w] = (BYTE)("ttf"[i] - ((t[(len - 3 + i) * w] & 32) ? 0 : 32));
}
/* HKEY_PERFORMANCE_DATA with "Counter 009", "Help 009": the names of the
 * performance counters as a list of strings, since Windows NT 3.5.  NT 3.1
 * takes the text for an object to measure and answers with performance data
 * (REG_BINARY; measured - the .NET Framework's counters ended with an
 * InvalidCastException); it keeps the names in the registry, Perflib\009. */
static int perf_names(HKEY k, const char *n, int wide, LPDWORD t, LPBYTE d, LPDWORD cb, LONG *r)
{
    static const char base[] = "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Perflib\\"; const char *v; char sub[100]; int i, l; HKEY h; DWORD ver = GetVersion();
    if (k != HKEY_PERFORMANCE_DATA || (ver & 0x80000000UL) || LOBYTE(LOWORD(ver)) != 3 || HIBYTE(LOWORD(ver)) >= 50) return 0;
    if (!rexl_strnicmp(n, "Counter", 7)) { v = "Counters"; l = 7; } else if (!rexl_strnicmp(n, "Help", 4)) { v = "Help"; l = 4; }
    else if (!rexl_strnicmp(n, "Explain", 7)) { v = "Help"; l = 7; } else return 0;
    if (n[l] && n[l] != ' ') return 0;
    while (n[l] == ' ') l++;
    for (i = 0; n[l + i]; i++) if (i >= 4 || !((n[l + i] >= '0' && n[l + i] <= '9') || ((n[l + i] | 32) >= 'a' && (n[l + i] | 32) <= 'f'))) return 0;
    lstrcpyA(sub, base); lstrcatA(sub, n[l] ? n + l : "009");
    *r = ERROR_FILE_NOT_FOUND;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, sub, 0, KEY_READ, &h) == ERROR_SUCCESS) {
        if (wide) {
            typedef LONG (WINAPI *P)(HKEY, LPCWSTR, LPDWORD, LPDWORD, LPBYTE, LPDWORD); P f = (P)GetProcAddress(GetModuleHandleA("ADVAPI32.DLL"), "RegQueryValueExW"); WCHAR w[12];
            for (i = 0; v[i]; i++) w[i] = (WCHAR)(BYTE)v[i];
            w[i] = 0;
            if (f) *r = f(h, w, NULL, t, d, cb);
        } else *r = RegQueryValueExA(h, v, NULL, t, d, cb);
        RegCloseKey(h);
        if (t && (*r == ERROR_SUCCESS || *r == ERROR_MORE_DATA)) *t = REG_MULTI_SZ;
    }
    return 1;
}
#include "../common/rexperf.h"
#include "rexpdata.h"
/* the name of a performance library that is RexLibrary now: a program that asks for it by its real name finds it (.NET: is it a category of my own?) */
static int is_library(const void *n, int wide)
{
    static const char l[] = "library"; int i;
    for (i = 0; i < 8; i++) { int c = wide ? ((const WCHAR *)n)[i] : ((const BYTE *)n)[i]; if ((l[i] ? c | 32 : c) != l[i]) return 0; }
    return 1;
}
/* Env=REX_MAXMHZ=999 in a profile: a program that takes a faster processor for an error (VMware 1.0: 10 to 999 or it ends) */
static void max_mhz(const void *n, int wide, LONG r, const DWORD *t, LPBYTE d)
{
    char a[6], v[12]; int i; DWORD m, l; if (r || !d || !n || (wide ? ((const WCHAR *)n)[0] : (WCHAR)((const char *)n)[0]) != '~') return;
    for (i = 0; i < 5; i++) { a[i] = (char)(wide ? ((const WCHAR *)n)[i] : ((const char *)n)[i]); if (!a[i]) break; }
    if (i != 4 || lstrcmpiA(a, "~MHz") || (t && *t != REG_DWORD)) return;
    l = GetEnvironmentVariableA("REX_MAXMHZ", v, sizeof v); if (!l || l >= sizeof v) return;
    m = (DWORD)atoi(v); if (m && *(DWORD *)d > m) *(DWORD *)d = m;
}
/* values of a processor's key that this system does not write (shimapi35.c); a key is such a one by its other values */
static int cpu_value(HKEY k, const char *n, char *s, DWORD *v)
{
    static REX_RQV q; typedef int (WINAPI *PV)(const char *, char *, DWORD *); PV f; char id[40]; DWORD c = sizeof id - 1, t = 0, e = GetLastError(); int r = 0;
    if (lstrcmpiA(n, "~MHz") && lstrcmpiA(n, "ProcessorNameString") && lstrcmpiA(n, "VendorIdentifier")) return 0;
    if (!q) q = (REX_RQV)adv_fn("RegQueryValueExA", 0);
    id[0] = 0;
    if (q && q(k, "Identifier", NULL, &t, (LPBYTE)id, &c) == ERROR_SUCCESS && t == REG_SZ && c >= 5 && (!rexl_strnicmp(id, "x86 ", 4) || !rexl_strnicmp(id, "80", 2))) {
        if (g_shim == NULL) g_shim = LoadLibraryA("REXSHIM.DLL");
        f = g_shim ? (PV)p_GetProcAddress(g_shim, "RexCpuValue") : NULL;
        if (f) r = f(n, s, v);
        if (r) rexc_trace("a processor's value the system does not have", n, r == 2 ? *v : 0, 0);
    }
    SetLastError(e);
    return r;
}
LONG WINAPI rexc_RegQueryValueExW(HKEY k, LPCWSTR n, LPDWORD res, LPDWORD t, LPBYTE d, LPDWORD cb)
{
    DWORD cap = cb ? *cb : 0;
    static REX_RQV real; if (!real) real = (REX_RQV)adv_fn("RegQueryValueExW", 1);
    if (k == HKEY_PERFORMANCE_DATA && n) {
        char a[32]; int i; LONG r;
        for (i = 0; i < 31 && n[i]; i++) a[i] = (char)(n[i] < 128 ? n[i] : '?');
        a[i] = 0;
        if (!n[i] && perf_names(k, a, 1, t, d, cb, &r)) return r;
    }
    if (n && g_spoof_on && VER_LETTER(n[0] | 32)) {
        char a[32], s[128]; DWORD v = 0; int i, r;
        for (i = 0; i < 31 && n[i]; i++) a[i] = (char)(n[i] < 128 ? n[i] : '?');
        a[i] = 0;
        if (!n[i] && (r = ver_value(k, a, s, &v)) != 0) return ver_answer(r, s, v, 1, t, d, cb);
    }
    {
        LONG r = reg_qval(real, k, n, res, t, d, cb);
        if (!r && k == HKEY_PERFORMANCE_DATA) return rpd_add(n, d, cb, cap);
        if (r == ERROR_FILE_NOT_FOUND && n && (n[0] == '~' || (n[0] | 32) == 'p' || (n[0] | 32) == 'v')) {
            char a[32], s[72]; DWORD v = 0; int i, w;
            for (i = 0; i < 31 && n[i]; i++) a[i] = (char)(n[i] < 128 ? n[i] : '?');
            a[i] = 0;
            if (!n[i] && (w = cpu_value(k, a, s, &v)) != 0) { if (cb) *cb = cap; w = ver_answer(w, s, v, 1, t, d, cb); max_mhz(n, 1, w, t, d); return w; }
        }
        if (r == ERROR_FILE_NOT_FOUND && n && is_library(n, 1)) { if (cb) *cb = cap; return reg_qval(real, k, L"RexLibrary", res, t, d, cb); }
        if (!r && nt3_host()) fot_value(1, d, cb);
        max_mhz(n, 1, r, t, d);
        return r;
    }
}
LONG WINAPI rexc_RegQueryValueExA(HKEY k, LPCSTR n, LPDWORD res, LPDWORD t, LPBYTE d, LPDWORD cb)
{
    DWORD cap = cb ? *cb : 0;
    static REX_RQV real; LONG pr; if (!real) real = (REX_RQV)adv_fn("RegQueryValueExA", 0);
    if (k == HKEY_PERFORMANCE_DATA && n && perf_names(k, n, 0, t, d, cb, &pr)) return pr;
    if (n && g_spoof_on && VER_LETTER(n[0] | 32)) {
        char s[128]; DWORD v = 0; int r = ver_value(k, n, s, &v);
        if (r) return ver_answer(r, s, v, 0, t, d, cb);
    }
    {
        LONG r = reg_qval(real, k, n, res, t, d, cb);
        if (!r && k == HKEY_PERFORMANCE_DATA) { WCHAR w[512]; int i; for (i = 0; n && n[i] && i < 511; i++) w[i] = (WCHAR)(BYTE)n[i]; w[i] = 0; return rpd_add(w, d, cb, cap); }
        if (r == ERROR_FILE_NOT_FOUND && n && (n[0] == '~' || (n[0] | 32) == 'p' || (n[0] | 32) == 'v')) {
            char s[72]; DWORD v = 0; int w = cpu_value(k, n, s, &v);
            if (w) { if (cb) *cb = cap; w = ver_answer(w, s, v, 0, t, d, cb); max_mhz(n, 0, w, t, d); return w; }
        }
        if (r == ERROR_FILE_NOT_FOUND && n && is_library(n, 0)) { if (cb) *cb = cap; return reg_qval(real, k, "RexLibrary", res, t, d, cb); }
        if (!r && nt3_host()) fot_value(0, d, cb);
        max_mhz(n, 0, r, t, d);
        return r;
    }
}
LONG WINAPI rexc_RegEnumKeyExW(HKEY k, DWORD i, LPWSTR n, LPDWORD cn, LPDWORD res, LPWSTR cls, LPDWORD ccls, PFILETIME ft)
{ static REX_REK real; if (!real) real = (REX_REK)adv_fn("RegEnumKeyExW", 1); return reg_ekey(real, k, i, n, cn, res, cls, ccls, ft); }
LONG WINAPI rexc_RegEnumKeyExA(HKEY k, DWORD i, LPSTR n, LPDWORD cn, LPDWORD res, LPSTR cls, LPDWORD ccls, PFILETIME ft)
{ static REX_REK real; if (!real) real = (REX_REK)adv_fn("RegEnumKeyExA", 0); return reg_ekey(real, k, i, n, cn, res, cls, ccls, ft); }
LONG WINAPI rexc_RegEnumValueW(HKEY k, DWORD i, LPWSTR n, LPDWORD cn, LPDWORD res, LPDWORD t, LPBYTE d, LPDWORD cb)
{ static REX_REV real; LONG r; if (!real) real = (REX_REV)adv_fn("RegEnumValueW", 1); r = reg_eval(real, k, i, n, cn, res, t, d, cb); if (!r && nt3_host()) fot_value(1, d, cb); return r; }
LONG WINAPI rexc_RegEnumValueA(HKEY k, DWORD i, LPSTR n, LPDWORD cn, LPDWORD res, LPDWORD t, LPBYTE d, LPDWORD cb)
{ static REX_REV real; LONG r; if (!real) real = (REX_REV)adv_fn("RegEnumValueA", 0); r = reg_eval(real, k, i, n, cn, res, t, d, cb); if (!r && nt3_host()) fot_value(0, d, cb); return r; }
/* HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion on the
 * DOS-based Windows: there is no such key, and a program that asks the
 * registry for the version looks there first and takes a system without it
 * for Windows 95, whatever GetVersionEx says (measured on Windows 95:
 * Notepad++'s NSIS installer, "does not support your OS").  What NT keeps in
 * that key - SystemRoot, RegisteredOwner, ProductId, the subkeys Fonts and
 * Time Zones - Windows 9x keeps in ...\\Windows\\CurrentVersion.  So under an
 * NT compatibility mode the name leads there (the version values in it are
 * ver_value's); a subkey only when it is there and not under the NT name.
 * Returns where in the name the three characters " NT" are, or -1. */
static int nt9_cut(HKEY k, const void *sub, int wide, int *more)
{
    static const char P[] = "microsoft\\windows nt\\currentversion";
    int i, j, c;
    if (!sub || !g_spoof_on || g_os.plat != 2 || k == HKEY_CURRENT_USER || k == HKEY_USERS || !(GetVersion() & 0x80000000UL)) return -1;
#define NT9_CH(n) (wide ? (int)((const WCHAR *)sub)[n] : (int)((const BYTE *)sub)[n])
    for (i = 0; NT9_CH(i); i++) {
        if (i && NT9_CH(i - 1) != '\\') continue;
        for (j = 0; P[j]; j++) { c = NT9_CH(i + j); if (c >= 'A' && c <= 'Z') c |= 32; if (c != P[j]) break; }
        if (P[j]) continue;
        c = NT9_CH(i + j);
        if (c && c != '\\') continue;
        *more = c == '\\' && NT9_CH(i + j + 1) != 0;
        return i + 17;                                      /* behind "microsoft\\windows" */
    }
    return -1;
}
/* the name to use: sub itself, or (in o) the one without " NT" */
static const void *nt9_name(HKEY k, const void *sub, int wide, WCHAR *o, int cap)
{
    int cut, more = 0, i, n; HKEY t;
    cut = nt9_cut(k, sub, wide, &more);
    if (cut < 0) return sub;
    for (i = n = 0; NT9_CH(i) && n < cap - 1; i++) {
        if (i >= cut && i < cut + 3) continue;
        if (wide) o[n++] = ((const WCHAR *)sub)[i]; else ((char *)o)[n++] = ((const char *)sub)[i];
    }
    if (NT9_CH(i)) return sub;
    if (wide) o[n] = 0; else ((char *)o)[n] = 0;
    if (more) {
        REX_ROK f = (REX_ROK)adv_fn(wide ? "RegOpenKeyExW" : "RegOpenKeyExA", wide);
        if (!f) return sub;
        if (f(k, sub, 0, KEY_READ, &t) == ERROR_SUCCESS) { RegCloseKey(t); return sub; }
        if (f(k, o, 0, KEY_READ, &t) != ERROR_SUCCESS) return sub;
        RegCloseKey(t);
    }
    return o;
#undef NT9_CH
}
/* HKEY_CLASSES_ROOT with the user's classes over the computer's (rexclass.h); r0: what the system said */
static LONG user_class(LONG r0, HKEY k, const void *sub, int wide, REGSAM sam, PHKEY out)
{
    char a[400];
    if (k != HKEY_CLASSES_ROOT || !sub || !out || !rexl_pre2k()) return r0;
    if (wide) { if (!WideCharToMultiByte(CP_ACP, 0, (LPCWSTR)sub, -1, a, sizeof a, NULL, NULL)) return r0; sub = a; }
    return rexl_user_class(r0, (const char *)sub, sam & ~RX_WOW64_KEYS, out);
}
static LONG reg_create(REX_RCK real, HKEY k, const void *sub, int wide, DWORD res, void *cls, DWORD opt, REGSAM sam,
                       LPSECURITY_ATTRIBUTES sa, PHKEY out, LPDWORD disp)
{
    DWORD dd; WCHAR nb[512];
    if (!real) return ERROR_CALL_NOT_IMPLEMENTED;
    if (user_class(ERROR_FILE_NOT_FOUND, k, sub, wide, sam, out) == ERROR_SUCCESS) { if (disp) *disp = REG_OPENED_EXISTING_KEY; return ERROR_SUCCESS; }
    if (pre_xp()) sam &= ~RX_WOW64_KEYS;
    if (!disp && nt3_host()) disp = &dd;
    {
        LONG r = real(k, nt9_name(k, sub, wide, nb, 512), res, cls, opt, sam, sa, out, disp);
        if (r) { char t[MAX_PATH]; t[0] = 0; if (sub && !wide) rex_strlcpy(t, (const char *)sub, MAX_PATH); else if (sub) WideCharToMultiByte(CP_ACP, 0, (LPCWSTR)sub, -1, t, MAX_PATH, NULL, NULL); rexc_trace("a registry key was not made", t, (DWORD)r, sam); }
        return r;
    }
}
/* Java, .NET, Go, Qt and ICU read the list of time zones from the registry.  NT
 * 3.1 has none (measured), older systems than Windows 10 lack today's zones
 * ("Turkey Standard Time"): asked for one that is not there, REXSHIM adds what
 * is missing, once (shimapi214.c). */
static int zones_made(const void *sub, int wide)
{
    static int done; static const char T[] = "\\time zones"; int i, j; int (WINAPI *f)(int);
#define ZC_(q) (wide ? ((const WCHAR *)sub)[q] : (WCHAR)(BYTE)((const char *)sub)[q])
    if (done || !sub) return 0;
    for (i = 0; ZC_(i); i++) {
        for (j = 0; T[j] && (ZC_(i + j) == (WCHAR)T[j] || (T[j] >= 'a' && ZC_(i + j) == (WCHAR)(T[j] - 32))); j++) ;
        if (!T[j] && (!ZC_(i + j) || ZC_(i + j) == '\\')) break;
    }
    if (!ZC_(i)) return 0;
#undef ZC_
    done = 1; f = g_shim ? (int (WINAPI *)(int))p_GetProcAddress(g_shim, "RexTimeZones") : NULL;
    j = f ? f(1) : 0;
    rexc_trace("time zones added to the registry", NULL, (DWORD)j, 0);
    return j > 0;
}
/* "{...}" in the computer's CLSID, Interface, TypeLib or AppID that only the user has: Windows 2000 shows it there, too */
static struct { HKEY k; char n; } g_cf[32]; static int g_cfn;
static LONG class_folder(LONG r, HKEY k, const void *sub, int wide, REGSAM sam, PHKEY out)
{
    static const char *const f[] = { "CLSID", "Interface", "TypeLib", "AppID" }; char a[400]; int i;
    if (!sub || !out || !rexl_pre2k()) return r;
    if (k == HKEY_CLASSES_ROOT) {
        if (r != ERROR_SUCCESS) return r;
        if (wide) { for (i = 0; i < 12 && ((const WCHAR *)sub)[i]; i++) a[i] = (char)((const WCHAR *)sub)[i]; a[i] = 0; } else { rex_strlcpy(a, (const char *)sub, 13); }
        i = rexl_class_folder(a);
        if (i) { int j; for (j = 0; j < g_cfn && g_cf[j].k != *out; j++) ; if (j == g_cfn) { j = g_cfn < 32 ? g_cfn++ : (int)(GetTickCount() & 31); } g_cf[j].k = *out; g_cf[j].n = (char)(i - 1); }
        return r;
    }
    if (r != ERROR_FILE_NOT_FOUND || (wide ? ((const WCHAR *)sub)[0] : (WCHAR)((const char *)sub)[0]) != '{') return r;
    for (i = 0; i < g_cfn && g_cf[i].k != k; i++) ;
    if (i == g_cfn) return r;
    lstrcpyA(a, "Software\\Classes\\"); lstrcatA(a, f[(int)g_cf[i].n]); lstrcatA(a, "\\"); i = lstrlenA(a);
    if (wide) { if (!WideCharToMultiByte(CP_ACP, 0, (LPCWSTR)sub, -1, a + i, (int)sizeof a - i, NULL, NULL)) return r; } else { if (lstrlenA((const char *)sub) + i >= (int)sizeof a) return r; lstrcpyA(a + i, (const char *)sub); }
    return RegOpenKeyExA(HKEY_CURRENT_USER, a, 0, sam & ~RX_WOW64_KEYS, out) == ERROR_SUCCESS ? ERROR_SUCCESS : r;
}
/* HKEY_CURRENT_USER\Software\Classes is there for every user since Windows 2000; before, only when something was written in it.  2GIS 3.16 opens
 * it with all rights and gives up ("you need full access to HKEY_CURRENT_USER/Software/Classes", a tester on NT 3.51): it is made then */
static int user_classes_root(const void *sub, int wide)
{
    static const char N[] = "software\\classes"; int i, c; HKEY h; DWORD d;
    if (!sub || !rexl_pre2k()) return 0;
    for (i = 0; ; i++) {
        c = wide ? (int)((const WCHAR *)sub)[i] : (int)((const BYTE *)sub)[i]; if (c >= 'A' && c <= 'Z') c |= 32;
        if (!N[i]) { if (c == '\\') c = wide ? (int)((const WCHAR *)sub)[i + 1] : (int)((const BYTE *)sub)[i + 1]; if (c) return 0; break; }
        if (c != N[i]) return 0;
    }
    if (RegCreateKeyExA(HKEY_CURRENT_USER, "Software\\Classes", 0, NULL, 0, KEY_READ | KEY_WRITE, NULL, &h, &d) != ERROR_SUCCESS) return 0;
    RegCloseKey(h); rexc_trace("the user's own classes: the key is made", NULL, 0, 0);
    return 1;
}
/* RegOverridePredefKey (since Windows 2000): one of the great keys means another key for this process.  Set-ups register "for this user" with it */
static struct { HKEY k, to; } g_ovk[6]; static volatile LONG g_ovn;
static HKEY ovk(HKEY k) { int i; if (g_ovn) for (i = 0; i < 6; i++) if (g_ovk[i].to && g_ovk[i].k == k) return g_ovk[i].to; return k; }
LONG WINAPI rexc_RegOverridePredefKey(HKEY k, HKEY to)
{
    typedef LONG (WINAPI *P)(HKEY, HKEY); static P real; static int asked; static const HKEY G[6] = { HKEY_CLASSES_ROOT, HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE, HKEY_USERS, HKEY_PERFORMANCE_DATA, (HKEY)(ULONG_PTR)0x80000005UL };
    int i; HKEY d = NULL, old; LONG r;
    if (!asked) { HMODULE a = GetModuleHandleA("ADVAPI32.DLL"); real = a && p_GetProcAddress ? (P)p_GetProcAddress(a, "RegOverridePredefKey") : NULL; asked = 1; }
    if (real) return real(k, to);
    for (i = 0; i < 6 && G[i] != k; i++) ;
    if (i == 6) return ERROR_INVALID_HANDLE;
    if (to && (r = RegOpenKeyExA(to, "", 0, KEY_READ | KEY_WRITE, &d)) != ERROR_SUCCESS && (r = RegOpenKeyExA(to, "", 0, KEY_READ, &d)) != ERROR_SUCCESS) return r;      /* (its own: the caller may close his) */
    g_ovk[i].k = k; old = g_ovk[i].to; g_ovk[i].to = d; if (!old && d) InterlockedIncrement((LONG *)&g_ovn); else if (old && !d) InterlockedDecrement((LONG *)&g_ovn);
    if (old) RegCloseKey(old);
    return ERROR_SUCCESS;
}
static LONG reg_open(REX_ROK real, HKEY k, const void *sub, int wide, DWORD opt, REGSAM sam, PHKEY out)
{
    WCHAR nb[512]; LONG r; const void *name; REGSAM mask;
    if (!real) return ERROR_CALL_NOT_IMPLEMENTED;
    name = nt9_name(k, sub, wide, nb, 512); mask = pre_xp() ? (sam & ~RX_WOW64_KEYS) : sam;
    r = real(k, name, opt, mask, out);
    if (r == ERROR_FILE_NOT_FOUND && zones_made(name, wide)) r = real(k, name, opt, mask, out);
    if (r == ERROR_FILE_NOT_FOUND && k == HKEY_CURRENT_USER && user_classes_root(sub, wide)) r = real(k, name, opt, mask, out);
    return class_folder(user_class(r, k, sub, wide, sam, out), k, sub, wide, sam, out);
}
LONG WINAPI rexc_RegCreateKeyExW(HKEY k, LPCWSTR sub, DWORD res, LPWSTR cls, DWORD opt, REGSAM sam, LPSECURITY_ATTRIBUTES sa, PHKEY out, LPDWORD disp)
{ static REX_RCK real; if (!real) real = (REX_RCK)adv_fn("RegCreateKeyExW", 1); return reg_create(real, ovk(k), sub, 1, res, cls, opt, sam, sa, out, disp); }
LONG WINAPI rexc_RegCreateKeyExA(HKEY k, LPCSTR sub, DWORD res, LPSTR cls, DWORD opt, REGSAM sam, LPSECURITY_ATTRIBUTES sa, PHKEY out, LPDWORD disp)
{ static REX_RCK real; if (!real) real = (REX_RCK)adv_fn("RegCreateKeyExA", 0); return reg_create(real, ovk(k), sub, 0, res, cls, opt, sam, sa, out, disp); }
LONG WINAPI rexc_RegOpenKeyExW(HKEY k, LPCWSTR sub, DWORD opt, REGSAM sam, PHKEY out)
{ static REX_ROK real; if (!real) real = (REX_ROK)adv_fn("RegOpenKeyExW", 1); return reg_open(real, ovk(k), sub, 1, opt, sam, out); }
LONG WINAPI rexc_RegOpenKeyExA(HKEY k, LPCSTR sub, DWORD opt, REGSAM sam, PHKEY out)
{ static REX_ROK real; if (!real) real = (REX_ROK)adv_fn("RegOpenKeyExA", 0); return reg_open(real, ovk(k), sub, 0, opt, sam, out); }
/* the calls of Windows 3.1, which programs and SHLWAPI still use */
typedef LONG (WINAPI *REX_RO3)(HKEY, const void *, PHKEY);
LONG WINAPI rexc_RegOpenKeyW(HKEY k, LPCWSTR sub, PHKEY out)
{ static REX_RO3 real; WCHAR nb[512]; if (!real) real = (REX_RO3)adv_fn("RegOpenKeyW", 1); k = ovk(k); return real ? user_class(real(k, nt9_name(k, sub, 1, nb, 512), out), k, sub, 1, KEY_READ, out) : ERROR_CALL_NOT_IMPLEMENTED; }
LONG WINAPI rexc_RegOpenKeyA(HKEY k, LPCSTR sub, PHKEY out)
{ static REX_RO3 real; WCHAR nb[512]; if (!real) real = (REX_RO3)adv_fn("RegOpenKeyA", 0); k = ovk(k); return real ? user_class(real(k, nt9_name(k, sub, 0, nb, 512), out), k, sub, 0, KEY_READ, out) : ERROR_CALL_NOT_IMPLEMENTED; }

typedef LONG (WINAPI *REX_RDK)(HKEY, const void *); typedef LONG (WINAPI *REX_RQ3)(HKEY, const void *, void *, PLONG); typedef LONG (WINAPI *REX_RS3)(HKEY, const void *, DWORD, const void *, DWORD);
/* a class of this user only is taken out where it is */
static LONG reg_delete(REX_RDK real, HKEY k, const void *sub, int wide)
{
    LONG r; char a[400]; int n; HKEY o = ovk(k);
    if (!real) return ERROR_CALL_NOT_IMPLEMENTED;
    r = real(o, sub);
    if (r != ERROR_FILE_NOT_FOUND || o != HKEY_CLASSES_ROOT || !sub || !rexl_pre2k()) return r;
    lstrcpyA(a, "Software\\Classes\\"); n = lstrlenA(a);
    if (wide) { if (!WideCharToMultiByte(CP_ACP, 0, (LPCWSTR)sub, -1, a + n, (int)sizeof a - n, NULL, NULL)) return r; } else { if (lstrlenA((const char *)sub) + n >= (int)sizeof a) return r; lstrcpyA(a + n, (const char *)sub); }
    return RegDeleteKeyA(HKEY_CURRENT_USER, a) == ERROR_SUCCESS ? ERROR_SUCCESS : r;
}
LONG WINAPI rexc_RegDeleteKeyW(HKEY k, LPCWSTR sub) { static REX_RDK real; if (!real) real = (REX_RDK)adv_fn("RegDeleteKeyW", 1); return reg_delete(real, k, sub, 1); }
LONG WINAPI rexc_RegDeleteKeyA(HKEY k, LPCSTR sub) { static REX_RDK real; if (!real) real = (REX_RDK)adv_fn("RegDeleteKeyA", 0); return reg_delete(real, k, sub, 0); }
LONG WINAPI rexc_RegCreateKeyW(HKEY k, LPCWSTR sub, PHKEY out)
{ static REX_RO3 real; if (!real) real = (REX_RO3)adv_fn("RegCreateKeyW", 1); if (sub && *sub && ovk(k) != k) return rexc_RegCreateKeyExW(k, sub, 0, NULL, 0, KEY_READ | KEY_WRITE, NULL, out, NULL); return real ? real(k, sub, out) : ERROR_CALL_NOT_IMPLEMENTED; }
LONG WINAPI rexc_RegCreateKeyA(HKEY k, LPCSTR sub, PHKEY out)
{ static REX_RO3 real; if (!real) real = (REX_RO3)adv_fn("RegCreateKeyA", 0); if (sub && *sub && ovk(k) != k) return rexc_RegCreateKeyExA(k, sub, 0, NULL, 0, KEY_READ | KEY_WRITE, NULL, out, NULL); return real ? real(k, sub, out) : ERROR_CALL_NOT_IMPLEMENTED; }
LONG WINAPI rexc_RegQueryValueW(HKEY k, LPCWSTR sub, LPWSTR v, PLONG n)
{
    static REX_RQ3 real; HKEY h; LONG r; if (!real) real = (REX_RQ3)adv_fn("RegQueryValueW", 1); if (!real) return ERROR_CALL_NOT_IMPLEMENTED;
    if (!sub || !*sub || (ovk(k) == k && (k != HKEY_CLASSES_ROOT || !rexl_pre2k()))) return real(ovk(k), sub, v, n);
    if ((r = rexc_RegOpenKeyExW(k, sub, 0, KEY_READ, &h)) != ERROR_SUCCESS) return r;
    r = real(h, NULL, v, n); RegCloseKey(h); return r;
}
LONG WINAPI rexc_RegQueryValueA(HKEY k, LPCSTR sub, LPSTR v, PLONG n)
{
    static REX_RQ3 real; HKEY h; LONG r; if (!real) real = (REX_RQ3)adv_fn("RegQueryValueA", 0); if (!real) return ERROR_CALL_NOT_IMPLEMENTED;
    if (!sub || !*sub || (ovk(k) == k && (k != HKEY_CLASSES_ROOT || !rexl_pre2k()))) return real(ovk(k), sub, v, n);
    if ((r = rexc_RegOpenKeyExA(k, sub, 0, KEY_READ, &h)) != ERROR_SUCCESS) return r;
    r = real(h, NULL, v, n); RegCloseKey(h); return r;
}
LONG WINAPI rexc_RegSetValueW(HKEY k, LPCWSTR sub, DWORD t, LPCWSTR v, DWORD n) { static REX_RS3 real; if (!real) real = (REX_RS3)adv_fn("RegSetValueW", 1); return real ? real(ovk(k), sub, t, v, n) : ERROR_CALL_NOT_IMPLEMENTED; }
LONG WINAPI rexc_RegSetValueA(HKEY k, LPCSTR sub, DWORD t, LPCSTR v, DWORD n) { static REX_RS3 real; if (!real) real = (REX_RS3)adv_fn("RegSetValueA", 0); return real ? real(ovk(k), sub, t, v, n) : ERROR_CALL_NOT_IMPLEMENTED; }

/* CoCreateInstance: COM classes of newer Windows versions that REXSHIM
 * implements itself (the Vista file dialogs, application associations - see
 * src/shim/shimapi16.c) are created when the system has no such class. */
typedef HRESULT (WINAPI *REX_CCI)(const GUID *, void *, DWORD, const GUID *, void **);
typedef HRESULT (WINAPI *REX_RCI)(const GUID *, const GUID *, void **);
/* CoGetClassObject: the class objects of those classes and of the ones that
 * are RetroExtender's altogether (DirectX, DirectShow - src/shim/shimapi280.c),
 * for a program that creates its objects through them (.NET's runtime) */
typedef HRESULT (WINAPI *REX_GCO)(const GUID *, DWORD, void *, const GUID *, void **);
static void (WINAPI *g_linkw)(const GUID *, void *);                               /* RexLinkWatch (shimapi51.c) */
static REX_CCI g_cci; static REX_GCO g_gco; static REX_RCI g_cciown, g_gcoown;
static void com_init(void)
{
    static int init = 0; HMODULE o;
    if (init) return;
    o = GetModuleHandleA("OLE32.DLL");
    if (!o) o = LoadLibraryA("OLE32.DLL");
    if (LOBYTE(LOWORD(GetVersion())) == 3 && HIBYTE(LOWORD(GetVersion())) >= 50) o = NULL;             /* Windows NT 3.5x: OLE32 without threading models, asked by REXSHIM (shimapi49.c, own49) */
    {   /* 98, NT 4.0, 2000: the same, REXSHIM may have the web browser control for this program (shimapi388.c) */
        DWORD v = GetVersion(); if (LOBYTE(LOWORD(v)) == 4 || (LOBYTE(LOWORD(v)) == 5 && !HIBYTE(LOWORD(v)))) o = NULL; }
    if (o) { g_cci = (REX_CCI)GetProcAddress(o, "CoCreateInstance"); g_gco = (REX_GCO)GetProcAddress(o, "CoGetClassObject"); }
    if (g_shim == NULL) g_shim = LoadLibraryA("REXSHIM.DLL");
    if (g_shim) {
        *(FARPROC *)&g_linkw = GetProcAddress(g_shim, "RexLinkWatch");
        g_cciown = (REX_RCI)GetProcAddress(g_shim, "RexCoCreateInstance"); g_gcoown = (REX_RCI)GetProcAddress(g_shim, "RexGetClassObject");
        if (!g_cci) g_cci = (REX_CCI)GetProcAddress(g_shim, "CoCreateInstance");   /* no OLE32: NT 3.1 */
        if (!g_gco) g_gco = (REX_GCO)GetProcAddress(g_shim, "CoGetClassObject");
    }
    init = 1;
}
/* OLE32 loads the DLL of a class itself, past REXCORE: one that is not prepared came with Windows' own box (GrooveMonitor.exe of
 * Office 2007 on Windows NT 4.0 SP6a: "GetSystemWindowsDirectoryW could not be located in KERNEL32.dll", of the program's
 * GrooveShellExtensions.dll).  So an installed program's DLL is loaded the way every other one is; OLE32 finds it there. */
static HMODULE com_ready(const GUID *c, DWORD ctx)
{
    char key[80], v[MAX_PATH + 2], p[MAX_PATH]; HKEY k; DWORD n = sizeof v - 1, ty = 0, e = GetLastError(); LONG r; char *q = v, *x; HMODULE m = NULL;
    if (!c || !(ctx & 1)) return NULL;
    wsprintfA(key, "CLSID\\{%08lX-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X}\\InprocServer32", (DWORD)c->Data1, c->Data2, c->Data3, c->Data4[0], c->Data4[1], c->Data4[2], c->Data4[3], c->Data4[4], c->Data4[5], c->Data4[6], c->Data4[7]);
    if (rexl_class_key(key, KEY_READ, &k) == ERROR_SUCCESS) {
        r = RegQueryValueExA(k, NULL, NULL, &ty, (BYTE *)v, &n); RegCloseKey(k);
        if (r == ERROR_SUCCESS && (ty == REG_SZ || ty == REG_EXPAND_SZ)) {
            v[n < sizeof v ? n : sizeof v - 1] = 0;
            if (*q == '"') { for (x = ++q; *x && *x != '"'; x++) ; *x = 0; }
            n = ExpandEnvironmentStringsA(q, p, MAX_PATH);
            if (n && n <= MAX_PATH && p[0] && p[1] == ':' && !rexl_windows_file(p) && !(GetModuleHandleA)(p) && GetFileAttributesA(p) != 0xFFFFFFFFUL)
                m = rexc_LoadLibraryExA(p, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
        }
    }
    SetLastError(e);
    return m;
}
/* A class registered for this user only: OLE32 before Windows 2000 looks in the computer's classes alone.  Servers that are DLLs; for programs see user_program */
static int user_server(const GUID *c, const GUID *iid, void **out, HRESULT *hr)
{
    char k[120], v[MAX_PATH], f[MAX_PATH]; DWORD n = sizeof v - 1, t = 0; HKEY h; HMODULE m; REX_RCI g; LONG r;
    if (!c || !out || !rexl_pre2k()) return 0;
    wsprintfA(k, "Software\\Classes\\CLSID\\{%08lX-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X}\\InprocServer32", c->Data1, c->Data2, c->Data3, c->Data4[0], c->Data4[1], c->Data4[2], c->Data4[3], c->Data4[4], c->Data4[5], c->Data4[6], c->Data4[7]);
    if (RegOpenKeyExA(HKEY_CURRENT_USER, k, 0, KEY_READ, &h) != ERROR_SUCCESS) return 0;
    r = RegQueryValueExA(h, "", NULL, &t, (BYTE *)v, &n); RegCloseKey(h); if (r != ERROR_SUCCESS || !n || (t != REG_SZ && t != REG_EXPAND_SZ)) return 0;
    v[n] = 0; if (t == REG_SZ) lstrcpyA(f, v); else if (!ExpandEnvironmentStringsA(v, f, sizeof f)) return 0;
    if (f[0] == '"') { lstrcpyA(v, f + 1); for (n = 0; v[n] && v[n] != '"'; n++) ; v[n] = 0; lstrcpyA(f, v); }
    m = rexc_LoadLibraryExA(f, NULL, LOAD_WITH_ALTERED_SEARCH_PATH); g = m ? (REX_RCI)GetProcAddress(m, "DllGetClassObject") : NULL;
    *out = NULL; *hr = g ? g(c, iid, out) : (HRESULT)0x800401F9L /* CO_E_ERRORINDLL */; rexc_trace("a class of this user", f, c->Data1, (DWORD)*hr);
    return 1;
}
/* ... and one that is a program: started here as OLE would, then OLE is asked again until the program has said it is there (two minutes, as OLE waits) */
static int user_program(const GUID *c, const GUID *iid, void **out, HRESULT *hr)
{
    char k[120], v[MAX_PATH * 2], f[MAX_PATH * 2 + 16]; DWORD n = sizeof v - 1, t = 0, t0; HKEY h; LONG r; STARTUPINFOA si; PROCESS_INFORMATION pi;
    if (!c || !out || !g_gco || !rexl_pre2k()) return 0;
    wsprintfA(k, "Software\\Classes\\CLSID\\{%08lX-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X}\\LocalServer32", c->Data1, c->Data2, c->Data3, c->Data4[0], c->Data4[1], c->Data4[2], c->Data4[3], c->Data4[4], c->Data4[5], c->Data4[6], c->Data4[7]);
    if (RegOpenKeyExA(HKEY_CURRENT_USER, k, 0, KEY_READ, &h) != ERROR_SUCCESS) return 0;
    r = RegQueryValueExA(h, "", NULL, &t, (BYTE *)v, &n); RegCloseKey(h); if (r != ERROR_SUCCESS || !n || (t != REG_SZ && t != REG_EXPAND_SZ)) return 0;
    v[n] = 0; if (t == REG_SZ) lstrcpyA(f, v); else if (!ExpandEnvironmentStringsA(v, f, MAX_PATH * 2)) return 0;
    lstrcatA(f, " -Embedding"); memset(&si, 0, sizeof si); si.cb = sizeof si;
    if (!rexc_CreateProcessA(NULL, f, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) { *hr = (HRESULT)0x80080005L /* CO_E_SERVER_EXEC_FAILURE */; return 1; }
    CloseHandle(pi.hThread);
    for (t0 = GetTickCount();;) {
        *hr = g_gco(c, 4 /* CLSCTX_LOCAL_SERVER */, NULL, iid, out); if (*hr >= 0) break;
        if (WaitForSingleObject(pi.hProcess, 150) == WAIT_OBJECT_0 && GetTickCount() - t0 > 10000) break;           /* (a second copy of a program may hand over to the first and end) */
        if (GetTickCount() - t0 > 120000) { *hr = (HRESULT)0x80080005L; break; }
    }
    CloseHandle(pi.hProcess); rexc_trace("a class of this user, its program", f, c->Data1, (DWORD)*hr);
    return 1;
}
HRESULT WINAPI rexc_CoCreateInstance(const GUID *clsid, void *outer, DWORD ctx, const GUID *iid, void **out)
{
    HRESULT hr; HMODULE srv;
    com_init(); srv = com_ready(clsid, ctx);
    if ((GetVersion() & 0x80000000UL) && g_cciown && !outer && out && clsid && clsid->Data1 == 0x00021401UL && clsid->Data4[0] == 0xC0) {
        /* CLSID_ShellLink on Windows 9x: the shell's object has no
         * IShellLinkW; REXSHIM's works through it (shimapi51.c) */
        HRESULT h2 = g_cciown(clsid, iid, out);
        if (h2 >= 0) return h2;
        *out = NULL;
    }
    hr = g_cci ? g_cci(clsid, outer, ctx, iid, out) : (HRESULT)0x80040154L;
    /* OLE32 before DCOM (Windows NT 3.5, 3.51) refuses every flag above 0Fh, and CLSCTX_ALL has one, CLSCTX_REMOTE_SERVER:
     * the usual call of today's programs was E_INVALIDARG there (measured: Java 8's set-up on NT 3.51) */
    if (hr == (HRESULT)0x80070057L && g_cci && (ctx & ~0xFUL) && (ctx & 0xFUL)) hr = g_cci(clsid, outer, ctx & 0xFUL, iid, out);
    if (srv) (FreeLibrary)(srv);
    if (hr == (HRESULT)0x80040154L && out && (ctx & 5)) {
        static const GUID fac = { 1, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }; void *cf = NULL; HRESULT h2;
        if (((ctx & 1) && user_server(clsid, &fac, &cf, &h2)) || ((ctx & 4) && user_program(clsid, &fac, &cf, &h2))) {
            if (h2 < 0) return h2;
            h2 = ((HRESULT (WINAPI *)(void *, void *, const GUID *, void **))(*(void ***)cf)[3])(cf, outer, iid, out); ((ULONG (WINAPI *)(void *))(*(void ***)cf)[2])(cf); return h2;
        }
    }
    if (hr >= 0 && out && g_linkw) g_linkw(clsid, *out);                           /* a shell link: its target is prepared when it is saved */
    if (hr < 0 && g_cciown && out) {
        HRESULT h2 = (HRESULT)0x80040154L;
        if (!outer) h2 = g_cciown(clsid, iid, out);
        else if (g_gcoown) {                                                       /* as a part of another object */
            static const GUID fac = { 1, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }; void *c = NULL;
            if (g_gcoown(clsid, &fac, &c) >= 0) {
                h2 = ((HRESULT (WINAPI *)(void *, void *, const GUID *, void **))(*(void ***)c)[3])(c, outer, iid, out);
                ((ULONG (WINAPI *)(void *))(*(void ***)c)[2])(c);
            }
        }
        if (h2 >= 0) return h2;
        *out = NULL;
        if (hr == (HRESULT)0x80040154L) return h2;                                 /* the class is REXSHIM's: its answer (E_NOINTERFACE ...) */
    }
    return hr;
}
HRESULT WINAPI rexc_CoGetClassObject(const GUID *clsid, DWORD ctx, void *server, const GUID *iid, void **out)
{
    HRESULT hr; HMODULE srv;
    com_init(); srv = server ? NULL : com_ready(clsid, ctx);
    hr = g_gco ? g_gco(clsid, ctx, server, iid, out) : (HRESULT)0x80040154L;
    if (hr == (HRESULT)0x80070057L && g_gco && !server && (ctx & ~0xFUL) && (ctx & 0xFUL)) hr = g_gco(clsid, ctx & 0xFUL, NULL, iid, out);       /* (as above) */
    if (srv) (FreeLibrary)(srv);
    if (hr == (HRESULT)0x80040154L && !server && out && (ctx & 5)) { HRESULT h2; if (((ctx & 1) && user_server(clsid, iid, out, &h2)) || ((ctx & 4) && user_program(clsid, iid, out, &h2))) return h2; }
    if (hr < 0 && g_gcoown && !server && out) {
        if (g_gcoown(clsid, iid, out) >= 0) return S_OK;
        *out = NULL;
    }
    return hr;
}

/* names REXCORE replaces even where the host has them (dynamic lookups too) */
static const struct { const char *n; FARPROC f; } g_over[] = {
    /* a program that resolves its imports itself (UPX and other packers:
     * LoadLibraryA + GetProcAddress for every import) asks GetProcAddress
     * for GetProcAddress too; the system's would bypass REX for every later
     * lookup (Mozilla's 7-Zip installer stub: SetDllDirectoryW on NT 3.1) */
    { "GetProcAddress",          (FARPROC)rexc_GetProcAddress },
    { "CreateProcessW",          (FARPROC)rexc_CreateProcessW },
    { "CreateProcessA",          (FARPROC)rexc_CreateProcessA },
    { "WinExec",                 (FARPROC)rexc_WinExec },
    { "ShellExecuteExW",         (FARPROC)rexc_ShellExecuteExW },
    { "ShellExecuteExA",         (FARPROC)rexc_ShellExecuteExA },
    { "ShellExecuteW",           (FARPROC)rexc_ShellExecuteW },
    { "ShellExecuteA",           (FARPROC)rexc_ShellExecuteA },
    { "SetUnhandledExceptionFilter", (FARPROC)rexc_SetUnhandledExceptionFilter },
    { "VerifyVersionInfoW",      (FARPROC)rexc_VerifyVersionInfoW },
    { "VerifyVersionInfoA",      (FARPROC)rexc_VerifyVersionInfoA },
    { "RtlGetVersion",           (FARPROC)rexc_RtlGetVersion },
    { "GetProductInfo",          (FARPROC)rexc_GetProductInfo },
    { "GetKernelObjectSecurity", (FARPROC)rexc_GetKernelObjectSecurity },
    { "GetSecurityInfo",         (FARPROC)rexc_GetSecurityInfo },
    { "GetNamedSecurityInfoW",   (FARPROC)rexc_GetNamedSecurityInfoW },
    { "LoadLibraryExA",          (FARPROC)rexc_LoadLibraryExA },
    { "GetModuleHandleA",        (FARPROC)rexc_GetModuleHandleA },
    { "GetModuleHandleW",        (FARPROC)rexc_GetModuleHandleW },
    { "GetModuleFileNameA",      (FARPROC)rexc_GetModuleFileNameA },
    { "GetModuleFileNameW",      (FARPROC)rexc_GetModuleFileNameW },
    { "FreeLibrary",             (FARPROC)rexc_FreeLibrary },
    { "LoadLibraryExW",          (FARPROC)rexc_LoadLibraryExW },
    { "LoadLibraryA",            (FARPROC)rexc_LoadLibraryA },
    { "LoadLibraryW",            (FARPROC)rexc_LoadLibraryW },
    { "MultiByteToWideChar",     (FARPROC)rexc_MultiByteToWideChar },
    { "WideCharToMultiByte",     (FARPROC)rexc_WideCharToMultiByte },
    { "CreateThread",            (FARPROC)rexc_CreateThread },
    { "VirtualAlloc",            (FARPROC)rexc_VirtualAlloc },
    { "VirtualProtect",          (FARPROC)rexc_VirtualProtect },
    { "VirtualProtectEx",        (FARPROC)rexc_VirtualProtectEx },
    { "CreateWindowExW",         (FARPROC)rexc_CreateWindowExW },
    { "CreateWindowExA",         (FARPROC)rexc_CreateWindowExA },
    { "CreateRemoteThread",      (FARPROC)rexc_CreateRemoteThread },
    { "GetEnvironmentVariableW", (FARPROC)rexc_GetEnvironmentVariableW },
    { "GetEnvironmentVariableA", (FARPROC)rexc_GetEnvironmentVariableA },
    { "CoCreateInstance", (FARPROC)rexc_CoCreateInstance },
    { "CoGetClassObject", (FARPROC)rexc_CoGetClassObject },
    { "RegQueryInfoKeyW", (FARPROC)rexc_RegQueryInfoKeyW },
    { "RegQueryInfoKeyA", (FARPROC)rexc_RegQueryInfoKeyA },
    { "RegQueryValueExW", (FARPROC)rexc_RegQueryValueExW },
    { "RegQueryValueExA", (FARPROC)rexc_RegQueryValueExA },
    { "RegEnumKeyExW", (FARPROC)rexc_RegEnumKeyExW },
    { "RegEnumKeyExA", (FARPROC)rexc_RegEnumKeyExA },
    { "RegEnumValueW", (FARPROC)rexc_RegEnumValueW },
    { "RegEnumValueA", (FARPROC)rexc_RegEnumValueA },
    { "RegCreateKeyExW", (FARPROC)rexc_RegCreateKeyExW },
    { "RegCreateKeyExA", (FARPROC)rexc_RegCreateKeyExA },
    { "RegOpenKeyExW", (FARPROC)rexc_RegOpenKeyExW },
    { "RegOpenKeyExA", (FARPROC)rexc_RegOpenKeyExA },
    { "RegOpenKeyW", (FARPROC)rexc_RegOpenKeyW },
    { "RegOpenKeyA", (FARPROC)rexc_RegOpenKeyA },
    { "RegDeleteKeyA", (FARPROC)rexc_RegDeleteKeyA },
    { "RegDeleteKeyW", (FARPROC)rexc_RegDeleteKeyW },
    { "RegCreateKeyA", (FARPROC)rexc_RegCreateKeyA },
    { "RegCreateKeyW", (FARPROC)rexc_RegCreateKeyW },
    { "RegQueryValueA", (FARPROC)rexc_RegQueryValueA },
    { "RegQueryValueW", (FARPROC)rexc_RegQueryValueW },
    { "RegSetValueA", (FARPROC)rexc_RegSetValueA },
    { "RegSetValueW", (FARPROC)rexc_RegSetValueW },
    { "RegOverridePredefKey", (FARPROC)rexc_RegOverridePredefKey },
};
static const struct { const char *n; FARPROC f; } g_over_cc[] = {                    /* (REX_CC_APIS, rexcorel.h) */
    { "RegisterClassW", (FARPROC)rexc_RegisterClassW }, { "RegisterClassExW", (FARPROC)rexc_RegisterClassExW }, { "UnregisterClassW", (FARPROC)rexc_UnregisterClassW },
    { "GetClassInfoA", (FARPROC)rexc_GetClassInfoA }, { "GetClassInfoW", (FARPROC)rexc_GetClassInfoW }, { "GetClassInfoExA", (FARPROC)rexc_GetClassInfoExA }, { "GetClassInfoExW", (FARPROC)rexc_GetClassInfoExW },
};
static FARPROC override_of(LPCSTR name)
{
    int i;
    if (g_nccls) for (i = 0; i < (int)(sizeof g_over_cc / sizeof g_over_cc[0]); i++) if (!rexl_ncmp(name, g_over_cc[i].n)) return g_over_cc[i].f;
    for (i = 0; i < (int)(sizeof g_over / sizeof g_over[0]); i++) {
        const char *a = name, *b = g_over[i].n;       /* (NT 3.1's lstrcmpA converts both through the heap) */
        while (*a && *a == *b) { a++; b++; }
        if (*a == *b) return g_over[i].f;
    }
    return NULL;
}

__declspec(dllexport) long WINAPI RexCoreVersion(void) { return REX_VER_NUM; }
