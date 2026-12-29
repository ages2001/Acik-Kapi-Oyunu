/*
 * RetroExtender - REX64.EXE: calls of the 64-bit system DLLs carried out by
 * the 32-bit functions of the same names.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 *
 * Every function has a short text that says what its arguments are (made by
 * tools/mk64.py from api/).  What this Windows does not have is taken from
 * REXSHIM.DLL, as for 32-bit programs.
 */
#include "r64.h"
#include "r64str.h"                                             /* structures: made by tools/mk64.py */

static const char *fields(const char *n, u32 k) { int i; for (i = 0; r64_str[i].n; i++) if (!xcmp(r64_str[i].n, n, k) && !r64_str[i].n[k]) return r64_str[i].f; return 0; }
#define AL(v, a) (((v) + (a) - 1) & ~((a) - 1))
static u32 num(const char **f) { u32 n = 0; while (**f >= '0' && **f <= '9') n = n * 10 + *(*f)++ - '0'; if (**f == ';') (*f)++; return n; }
/* a security descriptor of the program: in one piece it is the same in both worlds, else its four pointers have 8 bytes there (dll/secdesc.c) */
u32 sd32(u64 a)
{
    static u32 ring[256][5], mark[256][5]; static LONG at; u8 *s = (u8*)h32(a); u32 *d; int i, k; if (!s) return 0; k = InterlockedIncrement(&at) & 255; if (*(u16*)(s + 2) & 0x8000) return il_descr((u32)s, mark[k]);
    d = ring[k]; d[0] = *(u32*)s; for (i = 0; i < 4; i++) d[1 + i] = h32(*(u64*)(s + 8 + 8 * i)); return il_descr((u32)d, mark[k]);         /* (a label in it: r64il.c) */
}
/* sizes of both layouts */
void str_size(const char *f, u32 *s64_, u32 *s32_)
{
    u32 a = 0, b = 0, al = 1; int c;
    while ((c = *f++)) switch (c) {
    case 'd': case 'c': a = AL(a, 4) + 4; b = AL(b, 4) + 4; if (al < 4) al = 4; break;
    case 'w': a = AL(a, 2) + 2; b = AL(b, 2) + 2; if (al < 2) al = 2; break;
    case 'b': a++; b++; break;
    case 'q': a = AL(a, 8) + 8; b = AL(b, 8) + 8; al = 8; break;
    case 'B': { u32 n = num(&f); a += n; b += n; break; }
    case 'F': f++; /* fall through */
    default: a = AL(a, 8) + 8; b = AL(b, 4) + 4; al = 8; break;
    }
    *s64_ = AL(a, al); *s32_ = AL(b, al > 4 ? 4 : al);
}
void str_to32(const char *f, const u8 *s, u8 *d)
{
    u32 a = 0, b = 0, z64, z32; int c; const char *f0 = f; str_size(f0, &z64, &z32);
    while ((c = *f++)) switch (c) {
    case 'c': a = AL(a, 4); b = AL(b, 4); *(u32*)(d + b) = z32; a += 4; b += 4; break;
    case 'd': a = AL(a, 4); b = AL(b, 4); *(u32*)(d + b) = *(u32*)(s + a); a += 4; b += 4; break;
    case 'w': a = AL(a, 2); b = AL(b, 2); *(u16*)(d + b) = *(u16*)(s + a); a += 2; b += 2; break;
    case 'b': d[b++] = s[a++]; break;
    case 'q': a = AL(a, 8); b = AL(b, 8); *(u64*)(d + b) = *(u64*)(s + a); a += 8; b += 8; break;
    case 'B': { u32 n = num(&f); xcpy(d + b, s + a, n); a += n; b += n; break; }
    case 'S': a = AL(a, 8); b = AL(b, 4); *(u32*)(d + b) = sd32(*(u64*)(s + a)); a += 8; b += 4; break;
    case 'N': a = AL(a, 8) + 8; b = AL(b, 4); *(u32*)(d + b) = 0; b += 4; break;        /* a function we do not give on */
    case 'F': case 'W': a = AL(a, 8); b = AL(b, 4); *(u32*)(d + b) = cb_make(*(u64*)(s + a), c == 'W' ? 'W' : *f++ - '0'); a += 8; b += 4; break;
    default: a = AL(a, 8); b = AL(b, 4); *(u32*)(d + b) = c == 'h' ? mod_h32(*(u64*)(s + a)) : h32(*(u64*)(s + a)); a += 8; b += 4; break;
    }
}
void str_to64(const char *f, const u8 *s, u8 *d)
{
    u32 a = 0, b = 0; int c;
    while ((c = *f++)) switch (c) {
    case 'c': a = AL(a, 4) + 4; b = AL(b, 4) + 4; break;        /* stays as the program has set it */
    case 'd': a = AL(a, 4); b = AL(b, 4); *(u32*)(d + a) = *(u32*)(s + b); a += 4; b += 4; break;
    case 'w': a = AL(a, 2); b = AL(b, 2); *(u16*)(d + a) = *(u16*)(s + b); a += 2; b += 2; break;
    case 'b': d[a++] = s[b++]; break;
    case 'q': a = AL(a, 8); b = AL(b, 8); *(u64*)(d + a) = *(u64*)(s + b); a += 8; b += 8; break;
    case 'B': { u32 n = num(&f); xcpy(d + a, s + b, n); a += n; b += n; break; }
    case 'N': case 'S': a = AL(a, 8) + 8; b = AL(b, 4) + 4; break;
    case 'F': f++; /* fall through */
    case 'W': a = AL(a, 8); b = AL(b, 4); *(u64*)(d + a) = proc64(*(u32*)(s + b)); a += 8; b += 4; break;
    case 's': a = AL(a, 8); b = AL(b, 4); *(u64*)(d + a) = *(u32*)(s + b); a += 8; b += 4; break;
    case 'h': a = AL(a, 8); b = AL(b, 4); *(u64*)(d + a) = mod_h64(*(u32*)(s + b)); a += 8; b += 4; break;
    default: a = AL(a, 8); b = AL(b, 4); *(u64*)(d + a) = g64s(*(u32*)(s + b)); a += 8; b += 4; break;
    }
}
/* (Windows 9x: from 2 to 3 GB lies memory of all programs - views of files, bitmaps, KERNEL32 itself - and a pointer there is no negative number) */
u64 g64s(u32 v) { static u32 top = 1; if (top == 1) top = r64_ver() >> 31 ? 0xC0000000u : 0x80000000u; return v >= top ? (u64)(s64)(s32)v : (s32)v < 0 ? v : g64(v); }

/* ---- functions of the program that Windows calls ---- */
typedef struct CB { u8 code[12]; u32 n; u64 fn; struct CB *next; } CB;
static CB *cbs; static u32 cb_left; static CB *cb_free;
extern void cb_entry(void);
__asm__(".text\n.globl _cb_entry\n_cb_entry:\n"
    " pushl %ebp\n movl %esp,%ebp\n pushl %ebx\n pushl %esi\n pushl %edi\n pushl %eax\n"
    " leal 8(%ebp),%ecx\n pushl %ecx\n pushl %eax\n call _cb_c\n addl $8,%esp\n"
    " popl %edx\n popl %edi\n popl %esi\n popl %ebx\n popl %ebp\n"
    " popl %ecx\n movl 12(%edx),%edx\n cmpl $16,%edx\n jb 1f\n cmpl $87,%edx\n movl $4,%edx\n je 1f\n movl $3,%edx\n1: leal (%esp,%edx,4),%esp\n jmp *%ecx\n");
u32 __attribute__((used)) cb_c(CB *b, u32 *a)
{
    u64 v[16]; u32 i, r;
    if (b->n == 'W') r = wnd_call(b->fn, a);
    else if (b->n > 0x30 && b->n < 0x50) r = hook_call(b->fn, (int)b->n - 0x40, a);
    else { for (i = 0; i < b->n; i++) v[i] = g64s(a[i]); r = (u32)guest_call(b->fn, b->n, v); }
    return r;
}
u32 cb_make(u64 fn, int n)                                      /* the 32-bit function that stands for the program's one */
{
    CB *b; if (!fn) return 0;
    { u32 a = proc32(fn); if (a) return a; }                     /* window procedure "handles", constants, a 32-bit function given out before */
    EnterCriticalSection(&r64_cs);
    for (b = cbs; b; b = b->next) if (b->fn == fn && b->n == (u32)n) goto out;
    if (!cb_left) { cb_free = VirtualAlloc(0, 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE); cb_left = cb_free ? 0x1000 / sizeof(CB) : 0; if (!cb_free) { LeaveCriticalSection(&r64_cs); return 0; } }
    b = cb_free++; cb_left--; b->fn = fn; b->n = n; b->code[0] = 0xB8; *(u32*)(b->code + 1) = (u32)b; b->code[5] = 0xE9; *(u32*)(b->code + 6) = (u32)cb_entry - (u32)(b->code + 10); b->next = cbs; cbs = b;
out: LeaveCriticalSection(&r64_cs); return (u32)b;
}
u64 cb_orig(u32 p) { CB *b; for (b = cbs; b; b = b->next) if ((u32)b == p) return b->fn; return g64s(p); }

/* ---- where the 32-bit function is ---- */
HMODULE r64_shim(void);
extern HMODULE r64_uni; int r64_stub9(const char *n, void *p);
static HMODULE shim(void) { return r64_shim(); }
HMODULE r64_shim(void) { static HMODULE h; static int t; if (!t) { char p[MAX_PATH]; fmt(p, MAX_PATH, "%sREXSHIM.DLL", r64_rex); h = LoadLibraryA(p); t = 1; if (!h) trace("no REXSHIM.DLL (error %d)", GetLastError()); } return h; }
/* The system DLL's own function, from its export table: REXCORE answers our GetProcAddress with RetroExtender's version of many (dialogs,
   fonts, bitmaps, windows: what 32-bit programs of today need).  From Windows 2000 on x64 programs do better with Windows' own - seen on
   XP: PuTTY with the system font and white fields, 7-Zip's File Manager fell. */
void *own_proc(HMODULE h, const char *n)
{
    u8 *b = (u8*)h; u32 pe = *(u32*)(b + 0x3C), d = *(u32*)(b + pe + 0x78), z = *(u32*)(b + pe + 0x7C), lo = 0, hi; u32 *e, *names, *fn; u16 *ord;
    if (!d) return 0; e = (u32*)(b + d); fn = (u32*)(b + e[7]); names = (u32*)(b + e[8]); ord = (u16*)(b + e[9]); hi = e[6];
    while (lo < hi) { u32 m = (lo + hi) / 2; const char *x = (char*)b + names[m], *y = n; while (*x && *x == *y) { x++; y++; } if (*(u8*)x == *(u8*)y) { u32 r = fn[ord[m]]; return r >= d && r < d + z ? 0 : b + r; } if (*(u8*)x < *(u8*)y) lo = m + 1; else hi = m; }
    return 0;                                                    /* (not there, or in another DLL: GetProcAddress) */
}
/* A DLL from RetroExtender's folder.  What it imports by name Windows looks for beside REX64.EXE, in the current directory, in the system's folder and in
 * PATH - not beside the DLL: NT 3.1 took an IMAGEHLP.DLL of 1993 for REXNET.DLL's, and said so in a box.  So those that lie beside it are loaded
 * first, each after its own, by their full paths; a name that is loaded already is not looked for again. */
static void beside(const char *f, int deep)
{
    static char was[32][32]; static int nwas; HANDLE h, s; u8 *b, *o, *e; u32 r, i, k, n, size; char p[MAX_PATH]; const char *nm;
    if (deep > 8 || (h = CreateFileA(f, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0)) == INVALID_HANDLE_VALUE) return;
    size = GetFileSize(h, 0); s = CreateFileMappingA(h, 0, PAGE_READONLY, 0, 0, 0); b = s ? MapViewOfFile(s, FILE_MAP_READ, 0, 0, 0) : 0; if (s) CloseHandle(s); CloseHandle(h); if (!b) return;
    if (size > 0x400 && *(u16*)b == 0x5A4D && (i = *(u32*)(b + 0x3C)) < size - 0x200 && *(u32*)(b + i) == 0x4550 && *(u16*)(b + i + 24) == 0x10B) {
        o = b + i + 24; n = *(u16*)(b + i + 6); e = o + *(u16*)(b + i + 20);
#define AT(rva) for (k = 0, r = 0; k < n && !r; k++) { u32 *q = (u32*)(e + 40 * k); if ((rva) >= q[3] && (rva) - q[3] < q[4]) r = (rva) - q[3] + q[5]; } if (r > size - 64) r = 0
        i = *(u32*)(o + 96 + 8); if (i) { AT(i); i = r; }
        for (; i && i < size - 64 && *(u32*)(b + i + 12); i += 20) {
            int j; AT(*(u32*)(b + i + 12)); if (!r) break; nm = (char*)b + r; if (xlen(nm) > 31 || GetModuleHandleA(nm)) continue;
            for (j = 0; j < nwas && xicmp(was[j], nm); j++) ; if (j < nwas || nwas == 32) continue; lstrcpyA(was[nwas++], nm);
            fmt(p, MAX_PATH, "%s%s", r64_rex, nm); if (GetFileAttributesA(p) == 0xffffffff) continue;
            beside(p, deep + 1); if (!LoadLibraryA(p)) trace("%s is not loaded (error %d)", p, GetLastError());
        }
#undef AT
    }
    UnmapViewOfFile(b);
}
HMODULE r64_rexlib(const char *name)
{
    static LONG busy; char p[MAX_PATH]; UINT m; HMODULE h = 0; fmt(p, MAX_PATH, "%s%s", r64_rex, name); if (GetFileAttributesA(p) == 0xffffffff) return 0;
    m = SetErrorMode(1); SetErrorMode(m | 1); while (InterlockedExchange(&busy, 1)) Sleep(1); beside(p, 0); InterlockedExchange(&busy, 0); h = LoadLibraryA(p); if (!h) trace("%s is not loaded (error %d)", p, GetLastError()); SetErrorMode(m); return h;
}
/* Windows' own DLL, or else the one RetroExtender has; never one that lies in the current directory or in PATH by chance */
HMODULE r64_lib(const char *name)
{
    char p[MAX_PATH]; u32 k; UINT m; HMODULE h = GetModuleHandleA(name); if (h) return h; k = GetSystemDirectoryA(p, MAX_PATH - 40); if (k && p[k - 1] != '\\') p[k++] = '\\'; lstrcpyA(p + k, name);
    if (GetFileAttributesA(p) != 0xffffffff) { m = SetErrorMode(1); SetErrorMode(m | 1); h = LoadLibraryA(p); SetErrorMode(m); } return h ? h : r64_rexlib(name);
}
/* this Windows' version.  Not by the import: a program prepared by RetroExtender that starts this one brings REXCORE along, and that says 6.1 or 10 */
u32 r64_ver(void) { static u32 v; DWORD (WINAPI *p)(void); if (!v) { p = own_proc(GetModuleHandleA("KERNEL32.DLL"), "GetVersion"); v = p ? p() : GetVersion(); } return v; }
int api_there(API *a)
{
    char f[32]; HMODULE h; u32 n;
    if (a->sys) return 1;
    if (a->proc) return a->proc != (void*)1;
    if (*a->sig == '!') { a->proc = (void*)1; return 0; }
    n = xlen(r64_dlls[a->dll]); xcpy(f, r64_dlls[a->dll], n + 1);
    if (!xicmp(f, "WINSPOOL.DLL")) lstrcpyA(f, "WINSPOOL.DRV"), n = 12;      /* (its 32-bit name) */
    { char p[MAX_PATH]; u32 k = GetSystemDirectoryA(p, MAX_PATH - 16); p[k] = '\\'; xcpy(p + k + 1, f, n + 1); h = GetModuleHandleA(f); if (!h && GetFileAttributesA(p) != 0xffffffff) { UINT m = SetErrorMode(1); SetErrorMode(m | 1); h = LoadLibraryA(p); SetErrorMode(m); } }       /* Windows' own only */
    if (r64_lacks(f, a->name) && shim()) { a->proc = (void*)GetProcAddress(shim(), a->name); if (!a->proc && xlen(a->name) < 60) { char x[66]; fmt(x, 66, "rex_%s", a->name); a->proc = (void*)GetProcAddress(shim(), x); }       /* (some have only the name that 32-bit programs are led to) */
        if (a->proc) trace("RetroExtender's %s in place of %s's", a->name, f); }       /* RetroExtender's own takes its place, as for 32-bit programs */
    if (r64_uni && !a->proc) { a->proc = (void*)GetProcAddress(r64_uni, a->name); if (!a->proc && h) { void *q = (void*)GetProcAddress(h, a->name); if (q && r64_stub9(a->name, q)) h = 0; } }        /* Windows 9x: the W functions, and those that are there in name only */
    if (h && !a->proc && (r64_ver() & 0xff) >= 5) a->proc = own_proc(h, a->name);
    if (h && !a->proc) a->proc = (void*)GetProcAddress(h, a->name);
    if (!a->proc && !xicmp(f, "WS2_32.DLL")) {                 /* before Winsock 2: RetroExtender's network layer, then WSOCK32 */
        HMODULE n; if ((n = r64_rexlib("REXNET.DLL")) != 0) a->proc = (void*)GetProcAddress(n, a->name);
        if (!a->proc && (n = r64_lib("WSOCK32.DLL")) != 0) a->proc = (void*)GetProcAddress(n, a->name); }
    if (!a->proc && !xcmp(a->name, "K32", 3)) { HMODULE ps = r64_lib("PSAPI.DLL"); if (ps) a->proc = (void*)GetProcAddress(ps, a->name + 3); }       /* before Windows 7 they are PSAPI's */
    if (!a->proc && shim()) a->proc = (void*)GetProcAddress(shim(), a->name);
    if (!a->proc && !h) { if ((h = r64_lib(f)) != 0) a->proc = (void*)GetProcAddress(h, a->name); }                /* one RetroExtender has */
    if (!a->proc && !xcmp(a->name, "Reg", 3) && (h = LoadLibraryA("ADVAPI32.DLL")) != 0) a->proc = (void*)GetProcAddress(h, a->name);        /* before Windows 7 KERNEL32 has none of them */
    if (!a->proc) { a->proc = (void*)1; trace("%s!%s: neither Windows nor REXSHIM has it", f, a->name); return 0; }
    if (r64_trace) { MEMORY_BASIC_INFORMATION m; char p[MAX_PATH]; u32 k; if (VirtualQuery(a->proc, &m, sizeof m) && GetModuleFileNameA(m.AllocationBase, p, MAX_PATH)) { for (k = xlen(p); k && p[k - 1] != '\\'; k--) ; if ((p[k] | 32) == 'r') trace("%s!%s is %s's", f, a->name, p + k); } }
    return 1;
}
/* "not there" in the language of the function: an error number, a status or an HRESULT where 0 would say that all went well */
static u32 refusal(API *a)
{
    switch (a->ret) { case 'H': return 0x80004001u; case 'N': return 0xC0000002u; case 'M': return 8; case 'C': return 0x20; case 'S': return 0x80090302u; case 'E': return ERROR_CALL_NOT_IMPLEMENTED; case 'I': return 0xffffffffu; }        /* (api/ret.txt) */
    const char *d = r64_dlls[a->dll], *n = a->name; if (!xicmp(d, "IPHLPAPI.DLL") || !xicmp(d, "MPR.DLL") || !xicmp(d, "TDH.DLL")) return !xcmp(n, "Icmp", 4) ? 0 : ERROR_CALL_NOT_IMPLEMENTED;
    if (!xicmp(d, "GDIPLUS.DLL")) return 6; if (!xicmp(d, "OLEACC.DLL") || !xicmp(d, "DWMAPI.DLL") || !xicmp(d, "UXTHEME.DLL")) return 0x80004001u; if (!xicmp(d, "SETUPAPI.DLL")) return !xcmp(n, "CM_", 3) ? 0x20 : 0;
    { static const struct { const char *d; u32 e; } t[] = { { "BCRYPT.DLL", 0xC00000BBu }, { "CFGMGR32.DLL", 0x20 }, { "DNSAPI.DLL", ERROR_CALL_NOT_IMPLEMENTED }, { "DHCPCSVC.DLL", ERROR_CALL_NOT_IMPLEMENTED }, { "NETAPI32.DLL", ERROR_CALL_NOT_IMPLEMENTED }, { "NCRYPT.DLL", 0x80090029u },
        { "CREDUI.DLL", ERROR_CALL_NOT_IMPLEMENTED }, { "URLMON.DLL", 0x80004001u } }; u32 i; for (i = 0; i < sizeof t / sizeof *t; i++) if (!xicmp(d, t[i].d)) return t[i].e; }
    if (!xicmp(d, "SECUR32.DLL") && !xcmp(n, "Lsa", 3)) return 0xC0000002u; if (!xicmp(d, "USERENV.DLL") && (!xcmp(n, "Derive", 6) || n[3] == 'A' || !xcmp(n, "CreateApp", 9) || !xcmp(n, "DeleteApp", 9))) return 0x80004001u; if (!xcmp(n, "PathCch", 7)) return 0x80004001u;
    if (!xicmp(d, "WS2_32.DLL")) return 0xffffffffu;
    if (!xicmp(d, "NTDLL.DLL") && (n[0] == 'N' || n[0] == 'Z') && (n[1] == 't' || n[1] == 'w')) return 0xC0000002u; if ((!xicmp(d, "ADVAPI32.DLL") || !xicmp(d, "KERNEL32.DLL")) && !xcmp(n, "Reg", 3) && n[3] >= 'A' && n[3] <= 'Z' && xcmp(n, "RegisterEv", 10) && xcmp(n, "RegisterSe", 10)) return ERROR_CALL_NOT_IMPLEMENTED;
    if (!xicmp(d, "SHELL32.DLL") && (!xcmp(n, "SHCreate", 8) || !xcmp(n, "SHGetProperty", 13) || !xcmp(n, "SHGetItem", 9) || !xcmp(n, "SHGetIDL", 8) || !xcmp(n, "SHGetImageL", 11) || !xcmp(n, "SHGetInst", 9) || !xcmp(n, "SHGetReal", 9) || !xcmp(n, "SHGetData", 9) || !xcmp(n, "SHAssoc", 7) || !xcmp(n, "SHCoCreate", 10) || !xcmp(n, "SHOpen", 6) || !xcmp(n, "SHGetKnown", 10) || !xcmp(n, "SHGetMalloc", 12) || !xcmp(n, "SHGetDesktopFolder", 19) || !xcmp(n, "SHBind", 6) || !xcmp(n, "SHParse", 7) || !xcmp(n, "DllGetClass", 11))) return 0x80004001u; return 0;
}
/* The locale of no country (LOCALE_INVARIANT, 7Fh) came with XP: before it the functions fail - measured on 2000: the C runtime's tables of letters
   stayed empty, every text was equal to every other of its length, and Firefox ended.  American English gives the same letters and formats. */
static int invariant(const API *a)
{
    static const char *const f[] = { "LCMapString", "CompareString", "GetLocaleInfo", "GetStringTypeA", "GetStringTypeExA", "GetStringTypeExW", "GetDateFormat", "GetTimeFormat", "GetNumberFormat", "GetCurrencyFormat", "GetCalendarInfo", "ConvertDefaultLocale", "IsValidLocale" }; static int there; int i;
    if (!there) there = GetLocaleInfoW(0x7F, 3, 0, 0) ? 1 : 2; if (there == 1) return 0;
    for (i = 0; i < (int)(sizeof f / sizeof *f); i++) if (!xcmp(a->name, f[i], xlen(f[i]))) return 1; return 0;
}
void generic(CPU *c, API *a)
{
    u32 v[40]; int n = 0, i, k, no = 0; const char *s = a->sig; u64 x, r; THR *t = thr_cur(); u32 buf[400], used = 0, tmp[8];
    struct { const char *f; u32 at64; u8 *at32; char how; } o[8]; float ff; double fd;
    if (!api_there(a)) { trace("%s: not there on this Windows", a->name); TEB64(t, 0x68, u32) = ERROR_CALL_NOT_IMPLEMENTED; { u32 e = refusal(a); if (e >> 31) RETS(e); else RET(e); } return; }
    for (i = 0; *s && *s != '>' && *s != '~'; s++, i++) {
        if (*s == '-') break;
        if (*s == 'f' || *s == 'd') { x = i < 4 ? c->x[i].q[0] : ARG(c, i); v[n++] = (u32)x; if (*s == 'd') v[n++] = (u32)(x >> 32); continue; }
        x = ARG(c, i);
        switch (*s) {
        case 'l': case 'p': v[n++] = h32(x); break;
        case 'S': v[n++] = sd32(x); break;                       /* a security descriptor that goes in */
        case '0': v[n++] = 0; break;                             /* something this Windows has no use for, or that cannot be handed on */
        case 'z': v[n++] = (u32)(x >> 32) ? 0xFFFFFFFFu : (u32)x; break;
        case 'q': v[n++] = (u32)x; v[n++] = (u32)(x >> 32); break;
        case 'm': v[n++] = mod_h32(x); break;
        case 'M': v[n++] = x ? mod_h32(x) : 0; break;
        case 'W': v[n++] = cb_make(x, 'W'); break;
        case 'F': v[n++] = cb_make(x, *++s - '0'); break;
        case 'H': if (!x) { v[n++] = 0; break; } tmp[no] = h32(*(u64*)h32(x)); o[no].f = 0; o[no].how = '='; o[no].at64 = h32(x); o[no].at32 = (u8*)&tmp[no]; v[n++] = (u32)&tmp[no]; no++; break;
        case '{': {
            char how = *++s; const char *e = ++s, *f; u32 z64, z32; while (*e != '}') e++;
            f = fields(s, e - s); s = e; if (!x) { v[n++] = 0; break; }
            if (!f) die("no structure for %s", a->name);
            str_size(f, &z64, &z32); z32 = (z32 + 7) & ~7u; if (used + z32 / 4 > 400) die("structure too large: %s", a->name);
            o[no].f = f; o[no].how = how; o[no].at64 = h32(x); o[no].at32 = (u8*)(buf + used); used += z32 / 4;
            xset(o[no].at32, 0, z32);
            if (how == '>') { if (*f == 'c') str_size(f, &z64, (u32*)o[no].at32); } else str_to32(f, (u8*)o[no].at64, o[no].at32);
            v[n++] = (u32)o[no].at32; no++; break; }
        default: die("%s: %c in its description", a->name, *s);
        }
    }
    if (r64_trace > 1) { char b[300]; int j = fmt(b, 300, "%s(", a->name); for (k = 0; k < n; k++) j += fmt(b + j, 300 - j, k ? ", %x" : "%x", v[k]); { u32 z = 0; WCHAR *w = (WCHAR*)v[0]; char *q = (char*)w; k = xlen(a->name); if (n && a->sig[0] == 'p' && v[0] > 0xffff && a->name[k - 1] == 'W' && !IsBadReadPtr(w, 4)) { while (z < 160 && !IsBadReadPtr(w + z, 2) && w[z] >= 32) z++; if (z > 1 && !w[z]) { trace("%s) \"%S\"", b, w); b[0] = 0; } } else if (n && a->sig[0] == 'p' && v[0] > 0xffff && a->name[k - 1] == 'A' && !IsBadReadPtr(q, 2)) { while (z < 160 && !IsBadReadPtr(q + z, 1) && (u8)q[z] >= 32) z++; if (z > 1 && !q[z]) { trace("%s) \"%s\"", b, q); b[0] = 0; } } if (b[0]) trace("%s)", b); } }
    if (n && v[0] == 0x7F && invariant(a)) v[0] = 0x409;
    while (*s && *s != '>') s++;
    if (a->name[0] == 'H' && !xcmp(a->name, "HtmlHelp", 8)) {      /* commands with structures of their own (window types, keyword and A-link search, text pop-ups, messages) are not done */
        u32 m = v[2]; if (m >= 0x100 || (m > 3 && m != 6 && m != 0xF && m != 0x10 && m != 0x11 && m != 0x12 && m != 0x1C && m != 0x1D)) { trace("%s: command %x is not done for x64 programs", a->name, m); TEB64(t, 0x68, u32) = ERROR_CALL_NOT_IMPLEMENTED; RET(0); return; } }
    SetLastError(TEB64(t, 0x68, u32));
    r = call32(a->proc, v, n);
    if ((u32)r == 0xffffffffu && a->name[0] == 'C' && !xcmp(a->name, "CreateFile", 11 - 1) && (a->name[10] == 'A' || a->name[10] == 'W') && !a->name[11] && v[0] && ((u8*)v[0])[0] == '\\') {      /* a device of an x64 driver? (r64dev.c) */
        u32 e = GetLastError(); WCHAR wn[300]; const WCHAR *w = (WCHAR*)v[0]; HANDLE h; if (a->name[10] == 'A') { wn[0] = 0; MultiByteToWideChar(CP_ACP, 0, (char*)v[0], -1, wn, 300); w = wn; }
        h = dev_open(w, v[1], v[2], v[5], &e); if (h) r = (u32)h; SetLastError(e); }
    if (a->name[0] == 'D' && r && !xcmp(a->name, "DuplicateHandle", 16)) dev_dup((HANDLE)v[1], (HANDLE)tmp[0], v[6]);
    if (!(u32)r && a->name[0] == 'L' && (!xcmp(a->name, "LoadImage", 9) || !xcmp(a->name, "LoadIcon", 8)) && shim()) {      /* Windows before Vista knows no icon that is a PNG picture (seen on XP: Notepad++ ended with "501") */
        void *p = (void*)GetProcAddress(shim(), a->name); if (p && p != a->proc) { r = call32(p, v, n); if ((u32)r) trace("%s(%x, %x): by RetroExtender", a->name, v[0], v[1]); } }
    if (*s == '>') {
        if (s[1] == 'f') { __asm__ __volatile__("fstps %0" : "=m"(ff) : : "st"); c->x[0].f[0] = ff; c->x[0].d[1] = 0; c->x[0].q[1] = 0; }
        else if (s[1] == 'd') { __asm__ __volatile__("fstpl %0" : "=m"(fd) : : "st"); c->x[0].g[0] = fd; c->x[0].q[1] = 0; }
    }
    TEB64(t, 0x68, u32) = GetLastError();
    for (k = 0; k < no; k++) if (o[k].how != '<') { if (o[k].f) str_to64(o[k].f, o[k].at32, (u8*)o[k].at64); else *(u64*)o[k].at64 = g64s(*(u32*)o[k].at32); }
    if (*s == '>' && s[1] == 'q') RET(r); else if (*s == '>' && s[1] == 'm') RET(mod_h64((u32)r)); else if (a->num) RETS(r); else RET(g64s((u32)r));       /* (a number is no address: HWiNFO64's colour FFFFFFh lay in its image) */
    if (r64_trace > 2) trace("  %s = %I (error %d)", a->name, c->r[RAX], TEB64(t, 0x68, u32));
}
