/*
 * shimapi263.c - RetroExtender shim, batch 263: DBGHELP - the stack and the
 *                names on it, for programs that report their own crashes
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Windows NT 3.1 has no DBGHELP.DLL, NT 3.5 to 98 only an old IMAGEHLP.  The
 * programs that write crash reports (Java, Qt, crash handlers of all kinds)
 * look its functions up at the start and rely on what they find: Java 9 and
 * later call ImagehlpApiVersion before anything else and read the version
 * through the pointer it returns - with NULL the virtual machine ended before
 * its first line (measured on NT 3.1 with Java 11 and 17).
 *
 * What is here works with what every module has in memory:
 *
 *   - the module of an address by its image header, its name by the loader
 *   - the name of an address by the module's export table: the last exported
 *     function before it and the distance, which is what DBGHELP itself does
 *     for a module without a .PDB file
 *   - the frames of a 32-bit stack by the chain of EBP, the way for code
 *     without frame pointer data
 *   - no source lines: SymGetLineFromAddr answers "no such address", as
 *     DBGHELP does without a .PDB file
 *
 * Only this process is looked into; another one is refused.  UnDecorateSymbolName
 * and MiniDumpWriteDump are elsewhere.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#define REXAPI

static DWORD g_opt = 2;                             /* SYMOPT_UNDNAME: DBGHELP's own beginning */
static char g_path[MAX_PATH * 2]; static HANDLE g_proc; static int g_init;

/* DBGHELP of Windows 7 and later says 4.0.5 */
static struct { USHORT major, minor, rev, res; } g_ver = { 4, 0, 5, 0 };
REXAPI void *WINAPI rex_ImagehlpApiVersion(void) { return &g_ver; }
REXAPI void *WINAPI rex_ImagehlpApiVersionEx(void *app) { (void)app; return &g_ver; }

REXAPI DWORD WINAPI rex_SymSetOptions(DWORD o) { g_opt = o; return o; }
REXAPI DWORD WINAPI rex_SymGetOptions(void) { return g_opt; }

#define FITS(a) ((ULONGLONG)(ULONG_PTR)(a) == (a))           /* an address of this process? */
static int own(HANDLE p) { return p == GetCurrentProcess() || p == g_proc || p == (HANDLE)(ULONG_PTR)GetCurrentProcessId(); }
static BOOL init(HANDLE p)
{
    if (!own(p)) { SetLastError(ERROR_NOT_SUPPORTED); return FALSE; }
    g_proc = p; g_init = 1;
    return TRUE;
}
REXAPI BOOL WINAPI rex_SymInitialize(HANDLE p, LPCSTR path, BOOL all)
{
    (void)all;                                      /* (nothing is loaded ahead: the modules are there) */
    if (!init(p)) return FALSE;
    if (path) { strncpy(g_path, path, sizeof g_path - 1); g_path[sizeof g_path - 1] = 0; }
    else if (!GetEnvironmentVariableA("_NT_SYMBOL_PATH", g_path, sizeof g_path)) lstrcpyA(g_path, ".");
    return TRUE;
}
REXAPI BOOL WINAPI rex_SymInitializeW(HANDLE p, LPCWSTR path, BOOL all)
{
    char b[MAX_PATH * 2];
    if (path && !WideCharToMultiByte(CP_ACP, 0, path, -1, b, sizeof b, NULL, NULL)) return FALSE;
    return rex_SymInitialize(p, path ? b : NULL, all);
}
REXAPI BOOL WINAPI rex_SymCleanup(HANDLE p) { (void)p; g_init = 0; g_path[0] = 0; return TRUE; }
REXAPI BOOL WINAPI rex_SymRefreshModuleList(HANDLE p) { if (own(p)) return TRUE; SetLastError(ERROR_NOT_SUPPORTED); return FALSE; }
REXAPI BOOL WINAPI rex_SymSetSearchPath(HANDLE p, LPCSTR s)
{
    if (!own(p)) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    strncpy(g_path, s ? s : "", sizeof g_path - 1); g_path[sizeof g_path - 1] = 0;
    return TRUE;
}
REXAPI BOOL WINAPI rex_SymSetSearchPathW(HANDLE p, LPCWSTR s)
{
    char b[MAX_PATH * 2];
    if (s && !WideCharToMultiByte(CP_ACP, 0, s, -1, b, sizeof b, NULL, NULL)) return FALSE;
    return rex_SymSetSearchPath(p, s ? b : NULL);
}
REXAPI BOOL WINAPI rex_SymGetSearchPath(HANDLE p, LPSTR o, DWORD n)
{
    if (!own(p) || !o || !n) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    strncpy(o, g_path, n - 1); o[n - 1] = 0;
    return TRUE;
}
REXAPI BOOL WINAPI rex_SymGetSearchPathW(HANDLE p, LPWSTR o, DWORD n)
{
    if (!own(p) || !o || !n) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    o[0] = 0; MultiByteToWideChar(CP_ACP, 0, g_path, -1, o, (int)n); o[n - 1] = 0;
    return TRUE;
}

/* ---- modules and names ---- */
static BYTE *module_at(ULONG_PTR a)
{
    MEMORY_BASIC_INFORMATION m; BYTE *b; IMAGE_NT_HEADERS *nt;
    if (!a || !VirtualQuery((void *)a, &m, sizeof m) || m.State != MEM_COMMIT || !m.AllocationBase) return NULL;
    b = (BYTE *)m.AllocationBase;
    if (IsBadReadPtr(b, 0x40) || ((IMAGE_DOS_HEADER *)b)->e_magic != IMAGE_DOS_SIGNATURE) return NULL;
    nt = (IMAGE_NT_HEADERS *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew);
    if (IsBadReadPtr(nt, sizeof *nt) || nt->Signature != IMAGE_NT_SIGNATURE || a - (ULONG_PTR)b >= nt->OptionalHeader.SizeOfImage) return NULL;
    return b;
}
/* the exported function at or before a: its name, its address in *at, the next one's in *end */
static const char *nearest(ULONG_PTR a, ULONG_PTR *at, ULONG_PTR *end)
{
    BYTE *b = module_at(a); IMAGE_NT_HEADERS *nt; IMAGE_EXPORT_DIRECTORY *x; DWORD *f, *n, i, va, sz, best = 0, next = 0xFFFFFFFFUL, q; WORD *o; const char *r = NULL;
    if (!b) return NULL;
    nt = (IMAGE_NT_HEADERS *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew); va = nt->OptionalHeader.DataDirectory[0].VirtualAddress; sz = nt->OptionalHeader.DataDirectory[0].Size;
    if (!va || !sz) return NULL;
    x = (IMAGE_EXPORT_DIRECTORY *)(b + va); f = (DWORD *)(b + (DWORD)(ULONG_PTR)x->AddressOfFunctions); n = (DWORD *)(b + (DWORD)(ULONG_PTR)x->AddressOfNames); o = (WORD *)(b + (DWORD)(ULONG_PTR)x->AddressOfNameOrdinals);
    q = (DWORD)(a - (ULONG_PTR)b);
    for (i = 0; i < x->NumberOfNames; i++) {
        DWORD v = o[i] < x->NumberOfFunctions ? f[o[i]] : 0;
        if (!v || (v >= va && v < va + sz)) continue;                      /* (a forwarder) */
        if (v <= q && v >= best) { best = v; r = (const char *)(b + n[i]); }
        else if (v > q && v < next) next = v;
    }
    if (r) { *at = (ULONG_PTR)b + best; *end = (ULONG_PTR)b + (next == 0xFFFFFFFFUL ? q + 1 : next); }
    return r;
}
static BOOL nosym(HANDLE p) { SetLastError(own(p) ? 487 /* ERROR_INVALID_ADDRESS */ : ERROR_NOT_SUPPORTED); return FALSE; }
static ULONG name_out(char *o, ULONG max, const char *s) { ULONG n = 0; if (!max) return 0; while (s[n] && n + 1 < max) { o[n] = s[n]; n++; } o[n] = 0; return n; }

/* IMAGEHLP_SYMBOL64: SizeOfStruct, Address (at 8), Size 16, Flags 20, MaxNameLength 24, Name 28 */
REXAPI BOOL WINAPI rex_SymGetSymFromAddr64(HANDLE p, ULONGLONG a, ULONGLONG *disp, void *s)
{
    BYTE *o = (BYTE *)s; ULONG_PTR at, end; const char *n = own(p) && s && FITS(a) ? nearest((ULONG_PTR)a, &at, &end) : NULL;
    if (!n) return nosym(p);
    *(ULONGLONG *)(o + 8) = at; *(DWORD *)(o + 16) = (DWORD)(end - at); *(DWORD *)(o + 20) = 0x200 /* SYMF_EXPORT */; name_out((char *)o + 28, *(DWORD *)(o + 24), n);
    if (disp) *disp = a - at;
    return TRUE;
}
/* the old one: SizeOfStruct, Address 4, Size 8, Flags 12, MaxNameLength 16, Name 20 */
REXAPI BOOL WINAPI rex_SymGetSymFromAddr(HANDLE p, DWORD a, DWORD *disp, void *s)
{
    BYTE *o = (BYTE *)s; ULONG_PTR at, end; const char *n = own(p) && s ? nearest(a, &at, &end) : NULL;
    if (!n) return nosym(p);
    *(DWORD *)(o + 4) = (DWORD)at; *(DWORD *)(o + 8) = (DWORD)(end - at); *(DWORD *)(o + 12) = 0x200; name_out((char *)o + 20, *(DWORD *)(o + 16), n);
    if (disp) *disp = a - (DWORD)at;
    return TRUE;
}
/* SYMBOL_INFO: SizeOfStruct, TypeIndex 4, Reserved 8, Index 24, Size 28, ModBase 32, Flags 40, Value 48, Address 56, Register 64, Scope 68, Tag 72, NameLen 76, MaxNameLen 80, Name 84 */
static BOOL symbol(HANDLE p, ULONGLONG a, ULONGLONG *disp, BYTE *o, const char **n)
{
    ULONG_PTR at, end;
    *n = own(p) && o && FITS(a) ? nearest((ULONG_PTR)a, &at, &end) : NULL;
    if (!*n) return nosym(p);
    *(DWORD *)(o + 28) = (DWORD)(end - at); *(ULONGLONG *)(o + 32) = (ULONG_PTR)module_at((ULONG_PTR)a); *(DWORD *)(o + 40) = 0x200 /* SYMFLAG_EXPORT */;
    *(ULONGLONG *)(o + 48) = 0; *(ULONGLONG *)(o + 56) = at; *(DWORD *)(o + 64) = 0; *(DWORD *)(o + 68) = 0; *(DWORD *)(o + 72) = 10 /* SymTagPublicSymbol */; *(DWORD *)(o + 76) = (DWORD)strlen(*n);
    if (disp) *disp = a - at;
    return TRUE;
}
/* (SymFromAddr itself is in shimapi4.c: a system with an old DBGHELP or IMAGEHLP is asked first) */
BOOL rexsh_symfromaddr(HANDLE p, ULONGLONG a, ULONGLONG *disp, void *s)
{
    const char *n; BYTE *o = (BYTE *)s;
    if (!symbol(p, a, disp, o, &n)) return FALSE;
    name_out((char *)o + 84, *(DWORD *)(o + 80), n);
    return TRUE;
}
REXAPI BOOL WINAPI rex_SymFromAddrW(HANDLE p, ULONGLONG a, ULONGLONG *disp, void *s)
{
    const char *n; BYTE *o = (BYTE *)s; WCHAR *w = (WCHAR *)(o + 84); DWORD i, m;
    if (!symbol(p, a, disp, o, &n)) return FALSE;
    m = *(DWORD *)(o + 80);
    if (m) { for (i = 0; n[i] && i + 1 < m; i++) w[i] = (WCHAR)(BYTE)n[i]; w[i] = 0; }
    return TRUE;
}
REXAPI ULONGLONG WINAPI rex_SymGetModuleBase64(HANDLE p, ULONGLONG a)
{
    BYTE *b = own(p) && FITS(a) ? module_at((ULONG_PTR)a) : NULL;
    if (!b) nosym(p);
    return (ULONG_PTR)b;
}
REXAPI DWORD WINAPI rex_SymGetModuleBase(HANDLE p, DWORD a) { return (DWORD)rex_SymGetModuleBase64(p, a); }

/* IMAGEHLP_MODULE64: SizeOfStruct, BaseOfImage 8, ImageSize 16, TimeDateStamp 20, CheckSum 24, NumSyms 28, SymType 32,
 * ModuleName[32] 36, ImageName[256] 68, LoadedImageName[256] 324; what comes behind (newer versions) stays 0 */
static BOOL modinfo(HANDLE p, ULONGLONG a, BYTE *o, int wide)
{
    DWORD size; BYTE *b; IMAGE_NT_HEADERS *nt; char f[MAX_PATH], m[32]; const char *q; int i;
    if (!o || (size = *(DWORD *)o) < 324) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    b = own(p) && FITS(a) ? module_at((ULONG_PTR)a) : NULL;
    if (!b) { SetLastError(own(p) ? 126 /* ERROR_MOD_NOT_FOUND */ : ERROR_NOT_SUPPORTED); return FALSE; }
    nt = (IMAGE_NT_HEADERS *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew);
    if (!GetModuleFileNameA((HMODULE)b, f, sizeof f)) f[0] = 0;
    for (q = f + strlen(f); q > f && q[-1] != '\\'; q--) ;
    for (i = 0; q[i] && q[i] != '.' && i < 31; i++) m[i] = q[i]; m[i] = 0;
    memset(o + 4, 0, size - 4);
    *(ULONGLONG *)(o + 8) = (ULONG_PTR)b; *(DWORD *)(o + 16) = nt->OptionalHeader.SizeOfImage; *(DWORD *)(o + 20) = nt->FileHeader.TimeDateStamp; *(DWORD *)(o + 24) = nt->OptionalHeader.CheckSum;
    *(DWORD *)(o + 32) = nt->OptionalHeader.DataDirectory[0].Size ? 4 /* SymExport */ : 0;
    if (!wide) { lstrcpyA((char *)o + 36, m); if (size >= 324) rexl_strcpyn((char *)o + 68, f, 256); if (size >= 580) rexl_strcpyn((char *)o + 324, f, 256); }
    else {
        MultiByteToWideChar(CP_ACP, 0, m, -1, (WCHAR *)(o + 36), 32);
        if (size >= 100 + 512) MultiByteToWideChar(CP_ACP, 0, f, -1, (WCHAR *)(o + 100), 256);
        if (size >= 612 + 512) MultiByteToWideChar(CP_ACP, 0, f, -1, (WCHAR *)(o + 612), 256);
    }
    return TRUE;
}
REXAPI BOOL WINAPI rex_SymGetModuleInfo64(HANDLE p, ULONGLONG a, void *o) { return modinfo(p, a, (BYTE *)o, 0); }
REXAPI BOOL WINAPI rex_SymGetModuleInfoW64(HANDLE p, ULONGLONG a, void *o) { return modinfo(p, a, (BYTE *)o, 1); }
/* a module that is loaded is known already; its base is the answer */
REXAPI ULONGLONG WINAPI rex_SymLoadModule64(HANDLE p, HANDLE f, LPCSTR image, LPCSTR name, ULONGLONG base, DWORD size)
{
    HMODULE m = base ? (HMODULE)module_at((ULONG_PTR)base) : image ? GetModuleHandleA(image) : name ? GetModuleHandleA(name) : NULL;
    (void)f; (void)size;
    if (!own(p)) { SetLastError(ERROR_NOT_SUPPORTED); return 0; }
    SetLastError(m ? 0 : 126);
    return (ULONG_PTR)m;
}
/* no lines without a .PDB file; no frame pointer data (x86) */
REXAPI BOOL WINAPI rex_SymGetLineFromAddr64(HANDLE p, ULONGLONG a, DWORD *d, void *l) { (void)a; (void)d; (void)l; return nosym(p); }
REXAPI BOOL WINAPI rex_SymGetLineFromAddr(HANDLE p, DWORD a, DWORD *d, void *l) { (void)a; (void)d; (void)l; return nosym(p); }
REXAPI void *WINAPI rex_SymFunctionTableAccess64(HANDLE p, ULONGLONG a) { (void)a; nosym(p); return NULL; }
REXAPI void *WINAPI rex_SymFunctionTableAccess(HANDLE p, DWORD a) { (void)a; nosym(p); return NULL; }

/* ---- the stack ----
 * STACKFRAME64: AddrPC, AddrReturn 16, AddrFrame 32, AddrStack 48, AddrBStore 64 (each: offset 8 bytes, segment 2, mode 4), FuncTableEntry 80,
 * Params[4] 88, Far 120, Virtual 124, Reserved[3] 128.  Reserved[0] says here that the walk has begun. */
typedef BOOL (WINAPI *P_READ64)(HANDLE, ULONGLONG, void *, DWORD, DWORD *);
static int peek(HANDLE p, P_READ64 rd, DWORD a, void *o, DWORD n)
{
    DWORD k = 0; SIZE_T got = 0;
    if (rd) return rd(p, a, o, n, &k) && k == n;
    return ReadProcessMemory(own(p) ? GetCurrentProcess() : p, (void *)(ULONG_PTR)a, o, n, &got) && got == n;
}
REXAPI BOOL WINAPI rex_StackWalk64(DWORD machine, HANDLE p, HANDLE t, void *sf, void *ctx, P_READ64 rd, void *fta, void *mb, void *tr)
{
    BYTE *s = (BYTE *)sf; ULONGLONG *r = (ULONGLONG *)(s + 128); DWORD f[6], ebp, pc, i;
    (void)t; (void)ctx; (void)fta; (void)mb; (void)tr;
    if (machine != 0x14C || !s) { SetLastError(ERROR_NOT_SUPPORTED); return FALSE; }
    ebp = *(DWORD *)(s + 32);
    if (!r[0]) {                                    /* the first: where it stands, as given */
        r[0] = 0x58455255UL;
        if (!*(DWORD *)s) { SetLastError(487); return FALSE; }
    } else {                                        /* the caller of the last one */
        pc = *(DWORD *)(s + 16);
        if (!pc || !ebp || (ebp & 3) || !peek(p, rd, ebp, f, 8)) { SetLastError(487); return FALSE; }
        *(ULONGLONG *)(s + 48) = ebp + 8;
        if (f[0] <= ebp) { *(ULONGLONG *)s = pc; *(ULONGLONG *)(s + 16) = 0; *(ULONGLONG *)(s + 32) = 0; memset(s + 88, 0, 32); return TRUE; }     /* the last frame of the chain */
        *(ULONGLONG *)s = pc; *(ULONGLONG *)(s + 32) = ebp = f[0];
    }
    *(DWORD *)(s + 12) = *(DWORD *)(s + 28) = *(DWORD *)(s + 44) = *(DWORD *)(s + 60) = 3;       /* AddrModeFlat */
    *(DWORD *)(s + 80) = 0; *(DWORD *)(s + 120) = 0; *(DWORD *)(s + 124) = 1; memset(s + 88, 0, 32); *(ULONGLONG *)(s + 16) = 0;
    if (ebp && !(ebp & 3) && peek(p, rd, ebp, f, sizeof f)) { *(ULONGLONG *)(s + 16) = f[1]; for (i = 0; i < 4; i++) *(ULONGLONG *)(s + 88 + i * 8) = f[2 + i]; }
    return TRUE;
}
