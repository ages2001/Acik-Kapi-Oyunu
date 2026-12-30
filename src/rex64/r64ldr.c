/*
 * RetroExtender - REX64.EXE: loads PE32+ images (programs and DLLs for x64).
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 *
 * Images go below 2 GB when they can be relocated: then every address in
 * them is one 32-bit Windows understands.  An image without relocations
 * whose own base is above 4 GB is put anywhere and gets a window there.
 */
#include "r64.h"

MOD *r64_mods, *r64_main;
static int ntls, busy;

static WORD W16(const u8 *p) { return *(const WORD*)p; }
static u32 W32(const u8 *p) { return *(const u32*)p; }
#define OPT(h) ((h) + W32((h) + 0x3C) + 24)
#define DIR(h, n) (OPT(h) + (W16(OPT(h)) == 0x10B ? 96 : 112) + 8 * (n))      /* (a 32-bit file can be here for its resources) */

/* names longer than 8.3 as they are called in the folder SYSTEM64 */
static const struct { const char *l, *s; } shortn[] = {
    { "VCRUNTIME140.DLL", "VCRT140.DLL" }, { "VCRUNTIME140_1.DLL", "VCRT1401.DLL" }, { "WINSPOOL.DRV", "WINSPOOL.DLL" }, { "MSVCP140_1.DLL", "MSVCP141.DLL" }, { "MSVCP140_2.DLL", "MSVCP142.DLL" },
    { "KERNELBASE.DLL", "KERNEL32.DLL" }, { "WINDOWSCODECS.DLL", "WINCODEC.DLL" }, { "BCRYPTPRIMITIVES.DLL", "BCRYPTPR.DLL" }, { "COMBASE.DLL", "OLE32.DLL" }, { "UIAUTOMATIONCORE.DLL", "UIAUTCOR.DLL" }, { "PATHCCH.DLL", "KERNEL32.DLL" }, { "NORMALIZ.DLL", "KERNEL32.DLL" }, { "API-MS-WIN.DLL", "KERNEL32.DLL" }, { "SECURITY.DLL", "SECUR32.DLL" }, { "SSPICLI.DLL", "SECUR32.DLL" }, { "SCHANNEL.DLL", "SECUR32.DLL" }, { "CRYPTSP.DLL", "ADVAPI32.DLL" }, { "CRYPTBASE.DLL", "ADVAPI32.DLL" }, { "SECHOST.DLL", "ADVAPI32.DLL" }, { "WINMMBASE.DLL", "WINMM.DLL" }, { 0, 0 } };
/* API sets: where their functions are looked for, one after the other */
static const char *const apiset[] = { "KERNEL32.DLL", "NTDLL.DLL", "UCRTBASE.DLL", "ADVAPI32.DLL", "USER32.DLL", "GDI32.DLL", "OLE32.DLL", "SHLWAPI.DLL", "SHELL32.DLL", "WINMM.DLL", "VERSION.DLL", "SHCORE.DLL", 0 };

/* the DLL a program gets when it asks for an API set by name: the one with most of that set's functions */
static const char *setdll(const char *u)
{
    static const struct { const char *p, *d; } t[] = { { "API-MS-WIN-CORE-WINRT", "OLE32.DLL" }, { "API-MS-WIN-CORE-COM", "OLE32.DLL" }, { "API-MS-WIN-CRT-", "UCRTBASE.DLL" }, { "API-MS-WIN-SHCORE-", "SHCORE.DLL" }, { "API-MS-WIN-SHELL-", "SHELL32.DLL" }, { "API-MS-WIN-CORE-VERSION-", "VERSION.DLL" },
        { "API-MS-WIN-SECURITY-", "ADVAPI32.DLL" }, { "API-MS-WIN-EVENTING-", "ADVAPI32.DLL" }, { "API-MS-WIN-CORE-REGISTRY-", "ADVAPI32.DLL" }, { "API-MS-WIN-SERVICE-", "ADVAPI32.DLL" }, { "API-MS-WIN-RTCORE-NTUSER", "USER32.DLL" }, { "EXT-MS-WIN-NTUSER", "USER32.DLL" }, { "EXT-MS-WIN-RTCORE-NTUSER", "USER32.DLL" }, { "EXT-MS-WIN-GDI", "GDI32.DLL" }, { "API-MS-WIN-CORE-SHLWAPI-", "SHLWAPI.DLL" } };
    u32 i; for (i = 0; i < sizeof t / sizeof *t; i++) if (!xcmp(u, t[i].p, xlen(t[i].p))) return t[i].d; return "KERNEL32.DLL";
}
/* the handle for it: KERNELBASE is not KERNEL32 (KERNELBS.DLL, tools/mk64.py) */
static const char *sethandle(const char *u) { const char *d = setdll(u); return !xicmp(d, "KERNEL32.DLL") && (!xcmp(u, "API-MS-WIN-CORE-", 16) || !xcmp(u, "KERNELBASE.DLL", 15)) ? "KERNELBS.DLL" : d; }
/* what Windows 10 has in KERNELBASE only.  VLC takes these three from KERNEL32 when they are there - and then does without a condition variable it has not looked up */
static int only_base(const MOD *m, const char *n) { return !xicmp(m->name, "KERNEL32.DLL") && (!xcmp(n, "WaitOnAddress", 14) || !xcmp(n, "WakeByAddressAll", 17) || !xcmp(n, "WakeByAddressSingle", 20)); }
static void upname(char *d, const WCHAR *p)                     /* the file's name, upper case, with .DLL when it has no extension */
{
    const WCHAR *s = p; int i, dot = 0; for (; *p; p++) if (*p == '\\' || *p == '/') s = p + 1;
    for (i = 0; s[i] && i < 58; i++) { int c = s[i]; d[i] = (char)(c >= 'a' && c <= 'z' ? c - 32 : c < 256 ? c : '?'); if (c == '.') dot = 1; }
    d[i] = 0; if (!dot) { d[i++] = '.'; d[i++] = 'D'; d[i++] = 'L'; d[i++] = 'L'; d[i] = 0; } else if (i && d[i - 1] == '.') d[i - 1] = 0;
}
MOD *mod_find(const char *n) { MOD *m; for (m = r64_mods; m; m = m->next) if (!xicmp(m->name, n)) return m; return 0; }
MOD *mod_byaddr(u64 a) { MOD *m; for (m = r64_mods; m; m = m->next) if (a - m->base < m->size) return m; return 0; }

static u64 missing(const char *dll, const char *fn)             /* a function that is not there: calling it says so */
{
    static u8 *pg; static u32 left; u8 *s; char *n; u32 k = xlen(dll) + xlen(fn) + 2;
    if (left < 16) { pg = VirtualAlloc(0, 4096, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE); left = 4096; if (!pg) return 0; }
    n = xalloc(k); fmt(n, k, "%s!%s", dll, fn); s = pg; pg += 16; left -= 16;
    s[0] = 0x41; s[1] = 0xBA; *(u32*)(s + 2) = (u32)n; s[6] = 0xB8; *(u32*)(s + 7) = 1; s[11] = 0xCD; s[12] = 0x2E; s[13] = 0xC3;      /* mov r10d,name ; mov eax,1 ; int 2Eh ; ret */
    trace("missing: %s", n); return (u32)s;
}
SYS(RexMissing) { MOD *m = mod_byaddr(*(u64*)(u32)c->r[RSP]); die("the program calls %s (from %s), which RetroExtender's 64-bit files do not have yet", (char*)(u32)c->r[R10], m ? m->name : "?"); }

/* names without a DLL of ours behind them: their functions are looked for in several (KERNELBASE: the string functions are SHLWAPI's) */
static int is_apiset(const char *u) { return !xcmp(u, "API-MS-", 7) || !xcmp(u, "EXT-MS-", 7) || !xcmp(u, "KERNELBASE.DLL", 15); }
static u64 sym_import(MOD *t, const char *dll, const char *n, u32 ord);
u64 mod_proc(MOD *m, const char *name, u32 ord, int depth)
{
    const u8 *h = (const u8*)m->host, *e; u32 rva = W32(DIR(h, 0)), sz = W32(DIR(h, 0) + 4), f, n; const u32 *fn, *nm; const u16 *od; int lo, hi, k;
    if (!rva || depth > 8) return 0;
    e = h + rva; fn = (const u32*)(h + W32(e + 28)); nm = (const u32*)(h + W32(e + 32)); od = (const u16*)(h + W32(e + 36)); n = W32(e + 20);
    if (name) {
        for (lo = 0, hi = (int)W32(e + 24) - 1, k = -1; lo <= hi; ) { int mi = (lo + hi) / 2; const char *a = name, *b = (const char*)h + nm[mi]; while (*a && *a == *b) a++, b++; if (*a == *b) { k = mi; break; } if ((u8)*a < (u8)*b) hi = mi - 1; else lo = mi + 1; }
        if (k < 0) return 0;
        ord = od[k];
    } else ord -= W32(e + 16);
    if (ord >= n || !(f = fn[ord])) return 0;
    if (f >= rva && f < rva + sz) {                              /* DLL.Function or DLL.#ordinal */
        WCHAR w[64]; const char *s = (const char*)h + f, *dot = s, *p; int i, err; MOD *t;
        for (p = s; *p; p++) if (*p == '.') dot = p;
        for (i = 0; s + i < dot && i < 58; i++) w[i] = (u8)s[i]; w[i] = 0;
        { char up[64]; upname(up, w); if (is_apiset(up) && dot[1] != '#') return sym_import(0, up, dot + 1, 0); }
        t = mod_load(w, m->path, &err); if (!t) return 0;
        if (dot[1] == '#') { u32 o = 0; for (p = dot + 2; *p; p++) o = o * 10 + *p - '0'; return mod_proc(t, 0, o, depth + 1); }
        return mod_proc(t, dot + 1, 0, depth + 1);
    }
    return m->base + f;
}

static int exists(const WCHAR *p)
{
    u32 a = GetFileAttributesW(p), e; HANDLE h; if (a != 0xffffffff) return !(a & FILE_ATTRIBUTE_DIRECTORY);
    e = GetLastError(); if (e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND) return 0;
    h = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0); trace("%S: its attributes are not told (error %d), opened: %d", p, e, h != INVALID_HANDLE_VALUE); if (h == INVALID_HANDLE_VALUE) return 0; CloseHandle(h); return 1;
}
static void dirof(WCHAR *d, const WCHAR *p) { u32 i = 0, k = 0; for (; p[i]; i++) { d[i] = p[i]; if (p[i] == '\\' || p[i] == '/') k = i + 1; } d[k] = 0; }
static void a2w(WCHAR *d, const char *s) { while ((*d++ = (u8)*s++)) ; }
static int locate(const WCHAR *name, const char *up, const WCHAR *from, WCHAR *out)
{
    const WCHAR *p; int i, path = 0, redist = up[0] == 'V' && up[1] == 'C' && up[2] == 'R'; WCHAR w[64], sys[MAX_PATH]; const char *s = up;
    if (up[0] == 'M' && up[1] == 'S' && up[2] == 'V' && up[3] == 'C' && up[4] == 'P') redist = 1;
    for (p = name; *p; p++) if (*p == '\\' || *p == '/') path = 1;
    for (i = 0; shortn[i].l; i++) if (!xicmp(shortn[i].l, up)) s = shortn[i].s;
    a2w(sys, r64_dir); wcat(sys, L"SYSTEM64\\"); a2w(w, s); wcat(sys, w);
    if (path) {                                                  /* with a folder: that file; Windows' own folder means ours */
        WCHAR wd[MAX_PATH], full[MAX_PATH], *fp; char x[MAX_PATH], y[MAX_PATH]; u32 n;
        full[0] = 0; GetFullPathNameW(name, MAX_PATH, full, &fp); GetSystemDirectoryW(wd, MAX_PATH); n = wlen(wd);
        w2a(x, full, n + 1); w2a(y, wd, n + 1);
        if (full[n] == '\\' && !xicmp(x, y) && exists(sys)) { xcpy(out, sys, 2 * wlen(sys) + 2); return 1; }
        xcpy(out, full, 2 * wlen(full) + 2); if (exists(out)) return 1;
        { u32 k = wlen(out); for (i = k; i > 0 && out[i - 1] != '\\' && out[i - 1] != '.'; i--) ; if ((i == 0 || out[i - 1] == '\\') && k < MAX_PATH - 5) { wcat(out, L".dll"); return exists(out); } }
        return 0;
    }
    if ((!redist || mit_sys32()) && exists(sys)) { xcpy(out, sys, 2 * wlen(sys) + 2); return 1; }
    a2w(w, up);
    if (r64_main) { dirof(out, r64_main->path); wcat(out, w); if (exists(out)) return 1; } else if (from) { dirof(out, from); wcat(out, w); if (exists(out)) return 1; }
    if (from) { dirof(out, from); wcat(out, w); if (exists(out)) return 1; }
    if (exists(sys)) { xcpy(out, sys, 2 * wlen(sys) + 2); return 1; }
    { WCHAR *fp; DWORD n = SearchPathW(0, w, 0, MAX_PATH, out, &fp); if (n && n < MAX_PATH) { out[n] = 0; return 1; } }
    return 0;
}

/* for the list of imports (r64look.c) */
int ldr_is_apiset(const char *u) { return is_apiset(u); }
const char *ldr_apiset(int i) { return apiset[i]; }
void ldr_upname(char *d, const WCHAR *p) { upname(d, p); }
int ldr_locate(const WCHAR *name, const WCHAR *from, WCHAR *out) { char up[64]; upname(up, name); return locate(!xicmp(up, "KERNEL32.DLL") ? L"KERNEL32.DLL" : name, up, from, out); }
const char *img_check(const u8 *h, u32 size);

static const API *api_of(u64 a);
/* why the last DLL was not loaded, for the message (one thread at a time: the loader's caller shows it at once) */
char ldr_why[500];
static void why(const char *f, ...) { __builtin_va_list v; __builtin_va_start(v, f); xfmt(ldr_why, sizeof ldr_why, f, v); __builtin_va_end(v); trace("%s", ldr_why); }
/* A megabyte at a time: how much a file system takes in one go is its own affair.  Folders of another computer (VMware's Shared Folders, reported with a
 * LIBCEF.DLL of 262 MB on Windows 2000) or Windows' own network client can refuse hundreds.  What fails is asked for again in smaller pieces, the
 * smallest by way of a buffer of ordinary memory */
static const WCHAR *rd_path = L"the file";
static int rd(HANDLE f, u32 at, void *to, u32 n)
{
    u32 done = 0, step = 1u << 20, k; u8 *b = 0; int ok = 1; DWORD e = 0;
    while (done < n) {
        u32 z = n - done < step ? n - done : step; k = 0;
        if (SetFilePointer(f, at + done, 0, FILE_BEGIN) == at + done && ReadFile(f, b ? b : (u8*)to + done, z, (DWORD*)&k, 0) && k) { if (b) xcpy((u8*)to + done, b, k); done += k; continue; }
        e = GetLastError(); if (!k && !e) e = ERROR_HANDLE_EOF; trace("reading %d bytes at %x: error %d", z, at + done, e);
        if (step > 4096) { step >>= 2; if (step <= 65536 && !b) b = xalloc(65536); continue; }
        why("%S could not be read at byte %d (error %d)", rd_path, at + done, e); ok = 0; break;
    }
    if (b) xfree(b); SetLastError(e); return ok;
}
static u64 sym_import(MOD *t, const char *dll, const char *n, u32 ord)
{
    u64 a = 0; int i, err; WCHAR w[64];
    if (t) return mod_proc(t, n, ord, 0);
    { u64 b = 0; const API *x; char first[16];                                    /* (several have it: the first that this Windows can do) */
      { char up[64]; a2w(w, dll); upname(up, w); xcpy(first, setdll(up), 13); }
      for (i = -1; (i < 0 || apiset[i]) && !a; i++) { MOD *m; a2w(w, i < 0 ? first : apiset[i]); m = mod_load(w, 0, &err); if (m && n) a = mod_proc(m, n, 0, 0); if (a && (x = api_of(a)) != 0 && !api_there((API*)x)) { if (!b) b = a; a = 0; } }
      if (!a) a = b; }
    return a;
}

static volatile LONG dyn;                                       /* LoadLibrary at work: what is not there makes it fail; at the start of the program it ends it */
static int bind(MOD *m, int *err)                               /* the imports */
{
    u8 *h = (u8*)m->host, *d; u32 rva = W32(DIR(h, 1));
    if (!rva) return 1;
    for (d = h + rva; W32(d + 12); d += 20) {
        const char *dn = (char*)h + W32(d + 12); u64 *in = (u64*)(h + (W32(d) ? W32(d) : W32(d + 16))), *at = (u64*)(h + W32(d + 16)); WCHAR w[128]; char up[64]; MOD *t = 0; u32 i;
        a2w(w, dn); upname(up, w);
        if (!is_apiset(up)) { t = mod_load(w, m->path, err); if (!t) { trace("%s needs %s: error %d", m->name, dn, *err); if (!m->own && !dyn) { if (*err == ERROR_MOD_NOT_FOUND || !ldr_why[0]) die("%s needs %s, which was not found (error %d)", m->name, dn, *err); die("%s needs %s. The file is there, but it cannot be used: %s", m->name, dn, ldr_why); } return 0; } }
        if (m->shared) { for (i = 0; in[i]; i++) ; if (!shr_writable(at, 8 * i)) die("%s cannot be prepared: Windows gives no memory that can be written to at %x (error %d). With the environment variable REX64_SHARE=0 it is loaded in another way.", m->name, at, GetLastError()); }
        for (i = 0; in[i]; i++) {
            u64 a; const char *n = 0; u32 o = 0;
            if ((s64)in[i] < 0) o = (u16)in[i]; else n = (char*)h + (u32)in[i] + 2;
            a = sym_import(t, dn, n, o);
            if (!a) { char b[16]; if (!n) fmt(b, 16, "#%d", o); a = missing(dn, n ? n : b); }
            at[i] = a;
        }
    }
    return 1;
}
static void protect(MOD *m)
{
    u8 *h = (u8*)m->host, *s = OPT(h) + W16(h + W32(h + 0x3C) + 20); int i, n = W16(h + W32(h + 0x3C) + 6); DWORD o;
    for (i = 0; i < n; i++, s += 40) { u32 v = W32(s + 8), c = W32(s + 36); if (!v) v = W32(s + 16); if (v) shr_protect(h + W32(s + 12), v, c & 0x80000000u ? (c & 0x20000000 ? PAGE_EXECUTE_READWRITE : PAGE_READWRITE) : c & 0x20000000 ? PAGE_EXECUTE_READ : PAGE_READONLY, &o); }
}
/* a data entry holds an RVA.  What lies in the copied section moves with it; what lies elsewhere in the image (UPX leaves it there) is
 * reached where it is: the distance from the small head, modulo 4 GB */
static void res_move(u8 *r, u32 at, u32 rva, u32 sz, u32 out, int depth)
{
    u8 *d = r + at; u32 n = W16(d + 12) + W16(d + 14), i; if (depth > 4) return;
    for (i = 0; i < n; i++) { u32 o = W32(d + 16 + 8 * i + 4); if (o & 0x80000000u) res_move(r, o & 0x7fffffff, rva, sz, out, depth + 1); else *(u32*)(r + o) += *(u32*)(r + o) - rva < sz ? 0x1000 - rva : out; }
}
/* Windows 9x finds resources only in modules that it has loaded itself: the small PE32 becomes a file in the folder for temporary files and is
 * loaded.  Its name is REX64xxx.TMP; those that a program left behind (it was ended from outside) go at the next start. */
static char tmp9[MAX_PATH];
static void sweep9(void)
{
    WIN32_FIND_DATAA d; HANDLE f; char p[MAX_PATH]; u32 n; if (!GetTempPathA(MAX_PATH - 20, tmp9)) { tmp9[0] = 0; return; } n = lstrlenA(tmp9);
    lstrcpyA(p, tmp9); lstrcpyA(p + n, "R64*.TMP"); f = FindFirstFileA(p, &d); if (f == INVALID_HANDLE_VALUE) return;
    do { lstrcpyA(p + n, d.cFileName); DeleteFileA(p); } while (FindNextFileA(f, &d)); FindClose(f);       /* (one that is in use stays) */
}
static u32 load9(u8 *f, u32 size, u32 base)
{
    static u32 no; char p[MAX_PATH]; HANDLE h; DWORD n = 0; HMODULE m; int i; if (!tmp9[0]) { sweep9(); if (!tmp9[0]) return 0; }
    for (i = 0; i < 1000; i++) {
        fmt(p, MAX_PATH, "%sR64%x%x.TMP", tmp9, (GetCurrentProcessId() ^ GetTickCount()) & 0xfff, no++ & 0xff);
        if ((h = CreateFileA(p, GENERIC_WRITE, 0, 0, CREATE_NEW, FILE_ATTRIBUTE_TEMPORARY, 0)) != INVALID_HANDLE_VALUE) break; if (GetLastError() != ERROR_FILE_EXISTS && GetLastError() != ERROR_ALREADY_EXISTS) break; }
    if (h == INVALID_HANDLE_VALUE) { trace("%s: not made (error %d)", p, GetLastError()); return 0; }
    WriteFile(h, f, size, &n, 0); CloseHandle(h); m = n == size ? LoadLibraryA(p) : 0;
    if (!m) { trace("%s: not loaded (error %d)", p, GetLastError()); DeleteFileA(p); return 0; }
    if ((u32)m != base) trace("%s: at %x, not at %x", p, m, base); return (u32)m;
}
void mod_gone9(void)                                            /* the program ends */
{
    MOD *m; char p[MAX_PATH]; if (!(r64_ver() >> 31)) return;
    for (m = r64_mods; m; m = m->next) if (m->res32 && GetModuleFileNameA((HMODULE)m->res32, p, MAX_PATH)) { while (FreeLibrary((HMODULE)m->res32)) ; m->res32 = 0; DeleteFileA(p); }
}
/* what 32-bit Windows gets as module handle: a small PE32 head with a copy of the resources */
u32 mod_h32(u64 hm)
{
    MOD *m; u8 *h, *f; u32 rva, sz, base, ver9 = r64_ver() >> 31; static const u8 mz[2] = { 'M', 'Z' };
    if (!hm) m = r64_main; else for (m = r64_mods; m && m->base != (hm & ~3ull); m = m->next) ;
    if (!m) return h32(hm);
    if (m->res32) return m->res32;
    h = (u8*)m->host; rva = W32(DIR(h, 2)); sz = W32(DIR(h, 2) + 4); if (!rva) sz = 0;
    if (sz) { u8 *s = OPT(h) + W16(h + W32(h + 0x3C) + 20); int n = W16(h + W32(h + 0x3C) + 6); for (; n--; s += 40) if (rva >= W32(s + 12) && rva < W32(s + 12) + W32(s + 8) && W32(s + 12) + W32(s + 8) - rva > sz) sz = W32(s + 12) + W32(s + 8) - rva; }
    f = VirtualAlloc(0, 0x1000 + sz, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE); if (!f) return m->host; base = (u32)f;
    if (ver9) { void *b = r64_high(0x1000 + ((sz + 0xfff) & ~0xfffu), MEM_RESERVE, PAGE_NOACCESS); if (b) { base = (u32)b; VirtualFree(b, 0, MEM_RELEASE); } }       /* where it will be loaded: a free place */
    xcpy(f, mz, 2); *(u32*)(f + 0x3C) = 0x80; *(u32*)(f + 0x80) = 0x4550; *(u16*)(f + 0x84) = 0x14C; *(u16*)(f + 0x86) = 1; *(u16*)(f + 0x94) = 0xE0; *(u16*)(f + 0x96) = 0x210E;
    f[0x98] = 0x0B; f[0x99] = 1; *(u32*)(f + 0x98 + 28) = base; *(u32*)(f + 0x98 + 32) = 0x1000; *(u32*)(f + 0x98 + 36) = 0x200; *(u16*)(f + 0x98 + 48) = 4; *(u16*)(f + 0x98 + 40) = 4; *(u32*)(f + 0x98 + 56) = 0x1000 + ((sz + 0xfff) & ~0xfffu); *(u32*)(f + 0x98 + 60) = 0x1000;
    *(u16*)(f + 0x98 + 68) = 2; *(u32*)(f + 0x98 + 92) = 16;
    if (sz) {
        u8 *r = f + 0x1000;
        *(u32*)(f + 0x98 + 96 + 16) = 0x1000; *(u32*)(f + 0x98 + 96 + 20) = sz; xcpy(r, h + rva, sz);
        xcpy(f + 0x178, ".rsrc", 5); *(u32*)(f + 0x178 + 8) = sz; *(u32*)(f + 0x178 + 12) = 0x1000; *(u32*)(f + 0x178 + 16) = (sz + 0x1ff) & ~0x1ffu; *(u32*)(f + 0x178 + 20) = 0x1000; *(u32*)(f + 0x178 + 36) = 0x40000040;
        res_move(r, 0, rva, sz, m->host - base, 0);
    }
    if (ver9) { u32 g = load9(f, 0x1000 + ((sz + 0x1ff) & ~0x1ffu), base); VirtualFree(f, 0, MEM_RELEASE); m->res32 = g ? g : m->host; return m->res32; }
    m->res32 = (u32)f; return m->res32;
}
u64 mod_h64(u32 h) { MOD *m; for (m = r64_mods; m; m = m->next) if (m->res32 == h && h) return m->base; return h; }

#define TLSCAP(arr) (*(u32*)((u8*)(arr) - 16))                  /* places; behind them as many 32-bit words: what was allocated for each */
u32 *tls_raw(u32 *arr) { return arr + 2 * TLSCAP(arr); }
void mod_tls(THR *t, MOD *m)                                    /* one thread's copy of one module's TLS data */
{
    u8 *d = (u8*)m->tlsdir; u32 a = h32(*(u64*)d), n = h32(*(u64*)(d + 8)) - a, z = W32(d + 32), raw, *arr = (u32*)TEB64(t, 0x58, u32), cap = arr ? TLSCAP(arr) : 0;
    if ((u32)m->tlsidx >= cap) {                                /* (VLC: 330 plug-ins, each with such data).  The old list stays: the thread may be reading it */
        u32 c = cap ? 2 * cap : 128, k, *q; u8 *b; while (c <= (u32)m->tlsidx) c *= 2; b = xalloc(16 + 12 * c); if (!b) return; q = (u32*)(b + 16); TLSCAP(q) = c;
        for (k = 0; k < cap; k++) { q[2 * k] = arr[2 * k]; tls_raw(q)[k] = tls_raw(arr)[k]; } *(u32**)((u8*)q - 12) = arr; TEB64(t, 0x58, u64) = (u32)q; arr = q; }
    if (arr[2 * m->tlsidx]) return;
    raw = (u32)xalloc(n + z + 64); if (!raw) return; tls_raw(arr)[m->tlsidx] = raw; raw = (raw + 63) & ~63u; xcpy((void*)raw, (void*)a, n); arr[2 * m->tlsidx] = raw;
}
static void tls_calls(MOD *m, int reason)
{
    u64 cb; u64 *p; if (!m->tlsdir || !(cb = *(u64*)(m->tlsdir + 24))) return;
    for (p = (u64*)h32(cb); *p; p++) gcall(*p, m->base, reason, 0, 0);
}
void mod_thread(int reason)
{
    MOD *m;
    if (reason == DLL_PROCESS_ATTACH) { r64_main->inited = 1; tls_calls(r64_main, reason); return; }
    for (m = r64_mods; m; m = m->next) if (m->inited) { tls_calls(m, reason); if (m != r64_main && m->entry && !m->nothread) gcall(m->entry, m->base, reason, 0, 0); }
}
static void link64(u32 head, u32 e) { u32 tail = *(u32*)(head + 8); *(u64*)e = head; *(u64*)(e + 8) = tail; *(u64*)tail = e; *(u64*)(head + 8) = e; }
static void ldr_entry(MOD *m)                                   /* PEB->Ldr: programs walk these lists */
{
    u32 l = r64_peb + 0x800, e; int i; u32 n = wlen(m->path), b = 0, k;
    if (!*(u32*)(l + 0x10)) for (i = 0; i < 3; i++) *(u64*)(l + 0x10 + 16 * i) = *(u64*)(l + 0x18 + 16 * i) = l + 0x10 + 16 * i;
    e = (u32)xalloc(0x120); if (!e) return; m->ldr = e; for (k = 0; k < n; k++) if (m->path[k] == '\\') b = k + 1;
    for (i = 0; i < 3; i++) if (i < 2 || m->entry) link64(l + 0x10 + 16 * i, e + 16 * i);
    *(u64*)(e + 0x30) = m->base; *(u64*)(e + 0x38) = m->entry; *(u32*)(e + 0x40) = m->size;
    *(u16*)(e + 0x48) = n * 2; *(u16*)(e + 0x4A) = n * 2 + 2; *(u64*)(e + 0x50) = (u32)m->path; *(u16*)(e + 0x58) = (n - b) * 2; *(u16*)(e + 0x5A) = (n - b) * 2 + 2; *(u64*)(e + 0x60) = (u32)(m->path + b);
    *(u32*)(e + 0x68) = 0x80004; *(u16*)(e + 0x6C) = 1;
}
void peb_modules(void) { }

static u32 largest(void) { MEMORY_BASIC_INFORMATION q; u32 a = 0x10000, r = 0; while (a < 0x7fff0000 && VirtualQuery((void*)a, &q, sizeof q) && q.RegionSize) { if (q.State == MEM_FREE && q.RegionSize > r) r = q.RegionSize; a = (u32)q.BaseAddress + q.RegionSize; } return r; }
MOD *mod_load(const WCHAR *name, const WCHAR *from, int *err)
{
    char up[64]; WCHAR path[MAX_PATH]; MOD *m, **q; HANDLE f; u8 hd[0x1000], *o, *s, *h; u32 pe, n, i, size, hs, pref, sec = 0, had = 0; DWORD k; u64 base; int hi = 0;
    *err = ERROR_MOD_NOT_FOUND; upname(up, name);
    if (is_apiset(up)) { const char *sd = sethandle(up); xcpy(up, sd, xlen(sd) + 1); }
    EnterCriticalSection(&r64_cs);
    for (m = r64_mods; m; m = m->next) if (!xicmp(m->name, up)) { m->refs++; LeaveCriticalSection(&r64_cs); return m; }
    LeaveCriticalSection(&r64_cs);
    if (up[0] == 'K' && !xicmp(up, "KERNELBASE.DLL") && !locate(name, up, from, path)) { WCHAR w[16]; a2w(w, "KERNEL32.DLL"); return mod_load(w, from, err); }
    if (!is_apiset(up) && !locate(!xicmp(up, "KERNEL32.DLL") ? L"KERNEL32.DLL" : name, up, from, path)) return 0;
    for (m = r64_mods; m; m = m->next) { char a[MAX_PATH], b[MAX_PATH]; w2a(a, m->path, MAX_PATH); w2a(b, path, MAX_PATH); if (!xicmp(a, b)) { m->refs++; return m; } }
    *err = ERROR_BAD_EXE_FORMAT; ldr_why[0] = 0;
    f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0); if (f == INVALID_HANDLE_VALUE) { *err = GetLastError(); why("%S cannot be opened (error %d)", path, *err); return 0; }
    xset(hd, 0, sizeof hd); if (!ReadFile(f, hd, sizeof hd, &k, 0)) { *err = GetLastError(); why("%S cannot be read (error %d)", path, *err); goto bad; }
    if (k < 0x100 || W16(hd) != 0x5A4D || (pe = W32(hd + 0x3C)) > 0xC00 || W32(hd + pe) != 0x4550) { why("%S is no program file (its first %d bytes)", path, k); goto bad; }
    o = hd + pe + 24; if (W16(hd + pe + 4) != 0x8664 || W16(o) != 0x20B) { if (!r64_main && W16(hd + pe + 4) != 0x8664) trace("machine %x, not x64", W16(hd + pe + 4));
        why("%S is not for x64 processors (machine %x)", path, W16(hd + pe + 4));
        /* (Windows' own x86 DLL: 64-bit programs do not see that directory, for them there is none) */
        { WCHAR sd[MAX_PATH]; char x[MAX_PATH], y[MAX_PATH]; u32 z = GetSystemDirectoryW(sd, MAX_PATH); if (z && z < MAX_PATH) { w2a(x, sd, MAX_PATH); w2a(y, path, MAX_PATH); y[z] = 0; if (!xicmp(x, y)) *err = ERROR_MOD_NOT_FOUND; } } goto bad; }
    if (!(up[0] == 'N' && !xicmp(up, "NTDLL.DLL")) && (k = mit_image(path, hd)) != 0) { *err = k; why("%S is not allowed in this process (its protections)", path); goto bad; }
    base = *(u64*)(o + 24); size = (W32(o + 56) + 0xfff) & ~0xfffu; hs = W32(o + 60); n = W16(hd + pe + 6);
    if (!size || size >= 0x70000000 || hs > size || hs < pe + 24 + W16(hd + pe + 20) || pe + 24 + W16(hd + pe + 20) + 40 * n > sizeof hd) { why("%S is damaged (sizes in its header)", path); goto bad; }
    h = 0; pref = (u32)base; { u32 mv = mit_moved(hd); if (mv && pref < 0x70000000 && pref + mv + size < 0x7F000000) pref += mv; } if ((had = shr_find(path, f, hd, size)) != 0) h = (u8*)had; else {
    if (!(u32)(base >> 32)) h = VirtualAlloc((void*)pref, size, MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!h && !W32(o + 112 + 40) && (W16(hd + pe + 22) & 1)) {                              /* no relocations: a window at its own address */
        if (!(u32)(base >> 32)) { why("%S must be at address %x, which is taken", path, pref); *err = 487; goto bad; }
        hi = 1; h = r64_high(size, MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    } else if (!h) { if (pref >= 0x10000000 && pref < 0x70000000) h = VirtualAlloc((void*)pref, size, MEM_RESERVE, PAGE_EXECUTE_READWRITE); if (!h) h = r64_high(size, MEM_RESERVE, PAGE_EXECUTE_READWRITE); }
    if (h && !hi) { void *p = h; sec = shr_new(&p, size); h = p; }
    if (!h) { *err = ERROR_NOT_ENOUGH_MEMORY; why("%S needs %d MB in one piece, and the largest free piece of the 2 GB that a program has here is %d MB", path, size >> 20, largest() >> 20); goto bad; }
    if (!sec && !VirtualAlloc(h, size, MEM_COMMIT, PAGE_EXECUTE_READWRITE)) { *err = ERROR_NOT_ENOUGH_MEMORY; why("%S needs %d MB of memory, which Windows does not give (error %d)", path, size >> 20, GetLastError()); SetLastError(ERROR_COMMITMENT_LIMIT); no_memory("One of its parts could not be loaded."); goto bad; }
    rd_path = path; if (!rd(f, 0, h, hs)) { *err = GetLastError(); goto bad2; }
    s = OPT(h) + W16(h + pe + 20);
    for (i = 0; i < n; i++, s += 40) { u32 v = W32(s + 8), r = W32(s + 16), va = W32(s + 12); if (!v) v = r; if (va >= size || v > size - va) { why("%S is damaged (part %d lies outside)", path, i + 1); goto bad2; } if (r > v) r = v; if (r && W32(s + 20) && !rd(f, W32(s + 20), h + va, r)) { *err = GetLastError(); goto bad2; } }
    { const char *w = img_check(h, size); if (w) { why("%S is damaged (%s)", path, w); goto bad2; } }
    }
    m = xalloc(sizeof *m); xcpy(m->path, path, 2 * wlen(path) + 2); xcpy(m->name, up, xlen(up) + 1); m->host = (u32)h; m->size = size; m->refs = 1; m->base = hi ? base : (u32)h; m->tlsidx = -1;
    if (hi) add_window(base, size, (u32)h);
    { char a[MAX_PATH]; u32 l = xlen(r64_dir); w2a(a, path, l + 1); m->own = !xicmp(a, r64_dir) && l; }
    if (!had && m->base != base && W32(DIR(h, 5))) {                                       /* relocations */
        u64 dl = m->base - base; u8 *r = h + W32(DIR(h, 5)), *e = r + W32(DIR(h, 5) + 4);
        while (r + 8 <= e && W32(r + 4)) { u8 *pg = h + W32(r); u32 c = (W32(r + 4) - 8) / 2; const u16 *x = (u16*)(r + 8); for (; c--; x++) if (*x >> 12 == 10) *(u64*)(pg + (*x & 0xfff)) += dl; else if (*x >> 12 == 3) *(u32*)(pg + (*x & 0xfff)) += (u32)dl; r += W32(r + 4); }
    }
    if (!had) *(u64*)(OPT(h) + 24) = m->base;
    if (sec) m->shared = shr_done(sec, (u32)h, size, path, f, hd); else if (had) m->shared = 1;
    CloseHandle(f); f = 0;
    m->entry = W32(OPT(h) + 16) ? m->base + W32(OPT(h) + 16) : 0;
    EnterCriticalSection(&r64_cs); for (q = &r64_mods; *q; q = &(*q)->next) ; *q = m; LeaveCriticalSection(&r64_cs);
    ldr_entry(m); busy++;
    trace("%S at %I%s", path, m->base, hi ? " (window)" : had ? " (in common with the program that started this one)" : "");
    if (!r64_main) { if (W16(h + pe + 22) & 0x2000) ; else { r64_main = m; *(u64*)(r64_peb + 0x10) = m->base; shr_start(r64_peb); } }
    if (!bind(m, err)) { busy--; m->name[0] = 0; return 0; }
    if (W32(DIR(h, 9))) { THR *t; m->tlsdir = (u32)h + W32(DIR(h, 9)); m->tlsidx = ntls++; if (*(u64*)(m->tlsdir + 16)) shr_writable((void*)h32(*(u64*)(m->tlsdir + 16)), 4), *(u32*)h32(*(u64*)(m->tlsdir + 16)) = m->tlsidx; EnterCriticalSection(&r64_cs); for (t = r64_thrs; t; t = t->next) mod_tls(t, m); LeaveCriticalSection(&r64_cs); }
    /* NTDLL's functions look at 7FFE0308h whether SYSCALL is there, as on Windows 10.  Where that page does not exist (NT 3.1, Windows 9x) they go on to INT 2Eh at once */
    if (!xicmp(m->name, "NTDLL.DLL") && IsBadReadPtr((void*)0x7FFE0308, 1)) { static const u8 t[10] = { 0xF6, 4, 0x25, 8, 3, 0xFE, 0x7F, 1, 0x75, 3 }; for (i = 0x1000; i + 10 < size; i++) if (h[i] == 0xF6 && !xcmp(h + i, t, 10)) { shr_writable(h + i, 2); h[i] = 0xEB; h[i + 1] = 0x0B; } trace("no page 7FFE0000 on this Windows"); }
    protect(m); busy--;
    if (r64_main != m) {
        m->inited = 1; tls_calls(m, DLL_PROCESS_ATTACH);
        if (m->entry && !(u32)gcall(m->entry, m->base, DLL_PROCESS_ATTACH, 0, 0)) { trace("%s: its start function failed", m->name); m->inited = 0; m->name[0] = 0; *err = ERROR_DLL_INIT_FAILED; return 0; }
    }
    *err = 0; return m;
bad2: rd_path = L"the file"; if (sec) shr_drop(sec, (u32)h); else VirtualFree(h, 0, MEM_RELEASE);
bad: if (f) CloseHandle(f); return 0;
}

/* An x64 file opened for its resources only, on a Windows whose loader refuses it (before 2000; NT 3.1 even with a box): its sections in memory, nothing of it runs */
static int under(const char *p, const char *d) { for (; *d; p++, d++) if ((*p | 32) != (*d | 32)) return 0; return 1; }
static int samepath(const WCHAR *a, const WCHAR *b) { for (; *a && (*a | (*a - 'A' < 26u ? 32 : 0)) == (*b | (*b - 'A' < 26u ? 32 : 0)); a++, b++) ; return *a == *b; }
static MOD *mod_data(const WCHAR *name, const char *up)
{
    WCHAR path[MAX_PATH]; char us[MAX_PATH]; u8 hd[0x1000], *o, *s, *h = 0; u32 pe, n, i, size, hs; DWORD k; HANDLE f; MOD *m, **q; if (!locate(name, up, 0, path)) { trace("%S: not found, for its resources", name); return 0; }
    EnterCriticalSection(&r64_cs); for (m = r64_mods; m && !(m->data && m->host && samepath(m->path, path)); m = m->next) ; if (m) m->refs++; LeaveCriticalSection(&r64_cs); if (m) return m;
    f = CreateFileW(path, GENERIC_READ, 7, 0, OPEN_EXISTING, 0, 0); if (f == INVALID_HANDLE_VALUE) f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    if (f == INVALID_HANDLE_VALUE) { trace("%S: not opened for its resources (error %d)", path, GetLastError()); return 0; } xset(hd, 0, sizeof hd);
    if (!ReadFile(f, hd, sizeof hd, &k, 0) || k < 0x100 || W16(hd) != 0x5A4D || (pe = W32(hd + 0x3C)) > 0xC00 || W32(hd + pe) != 0x4550 || W16(o = hd + pe + 24) != (W16(hd + pe + 4) == 0x8664 ? 0x20B : 0x10B)) goto bad;
    size = (W32(o + 56) + 0xfff) & ~0xfffu; hs = W32(o + 60); n = W16(hd + pe + 6); if (!size || size >= 0x40000000 || hs > size || pe + 24 + W16(hd + pe + 20) + 40 * n > sizeof hd) goto bad;
    h = VirtualAlloc(0, size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE); if (!h || !rd(f, 0, h, hs)) goto bad; s = o + W16(hd + pe + 20);
    for (i = 0; i < n; i++, s += 40) { u32 v = W32(s + 8), r = W32(s + 16), va = W32(s + 12); if (!v) v = r; if (va >= size || v > size - va) goto bad; if (r > v) r = v; if (r && W32(s + 20) && !rd(f, W32(s + 20), h + va, r)) goto bad; }
    CloseHandle(f); m = xalloc(sizeof *m); if (!m) { VirtualFree(h, 0, MEM_RELEASE); return 0; } w2a(us, path, MAX_PATH); m->data = under(us, r64_dir) ? 2 : 1; /* (2: ours, stays; Firefox asks for the versions of all DLLs again and again) */ xcpy(m->path, path, 2 * wlen(path) + 2); m->host = (u32)h; m->size = size; m->refs = 1; m->base = (u32)h; m->tlsidx = -1; m->nothread = 1;      /* (without a name: GetModuleHandle does not find it) */
    EnterCriticalSection(&r64_cs); for (q = &r64_mods; *q; q = &(*q)->next) ; *q = m; LeaveCriticalSection(&r64_cs); trace("%S at %I, for its resources", path, m->base); return m;
bad: trace("%S: not laid out as an image (error %d)", path, GetLastError()); if (h) VirtualFree(h, 0, MEM_RELEASE); CloseHandle(f); return 0;
}

/* ---- the functions of KERNEL32 about modules ---- */
void lasterr(u32 e) { TEB64(thr_cur(), 0x68, u32) = e; }
static void load(CPU *c, const WCHAR *w, u32 fl)
{
    int err = 0; MOD *m;
    if (!w || !*w) { lasterr(ERROR_INVALID_PARAMETER); RET(0); return; }
    if (fl & (LOAD_LIBRARY_AS_DATAFILE | 0x20 | 0x40)) {         /* for its resources only: any image, Windows does it */
        HMODULE h; u32 k; char up[64]; upname(up, w); m = mod_find(up); if (m) { RET(m->base); return; }
        /* 0x20 = "as an image": the sections where they lie in memory, bit 1 in the handle says so.  Windows before Vista has no such flag and would hand
         * out the plain file (bit 0), where a program that walks the headers itself runs past the end (Firefox 164 looks for a DLL's version that way) */
        if ((fl & 0x20) && (m = mod_data(w, up)) != 0) { RET(m->base | 2); return; }
        if ((r64_ver() & 0xff) < 5 && (m = mod_data(w, up)) != 0) { RET(m->base); return; }
        { UINT em = SetErrorMode(1); SetErrorMode(em | 1); h = LoadLibraryExW(w, 0, LOAD_LIBRARY_AS_DATAFILE); k = GetLastError(); SetErrorMode(em); } if (!h) lasterr(k); trace("%S (flags %x): at %x as it is in the file", w, fl, h); RET((u32)h); return; }
    InterlockedIncrement(&dyn); m = mod_load(w, 0, &err); InterlockedDecrement(&dyn); if (!m) { trace("LoadLibrary(%S): error %d", w, err); lasterr(err); RET(0); } else RET(m->base);
}
static void loada(CPU *c, const char *a, u32 fl) { WCHAR w[MAX_PATH]; if (!a) { load(c, 0, 0); return; } MultiByteToWideChar(CP_ACP, 0, a, -1, w, MAX_PATH); load(c, w, fl); }
SYS(LoadLibraryW) { load(c, PA(WCHAR, 0), 0); }
SYS(LoadLibraryA) { loada(c, PA(char, 0), 0); }
SYS(LoadLibraryExW) { load(c, PA(WCHAR, 0), (u32)ARG(c, 2)); }
SYS(LoadLibraryExA) { loada(c, PA(char, 0), (u32)ARG(c, 2)); }
SYS(FreeLibrary)                                                 /* (a module stays loaded; a file that was opened for its resources goes) */
{
    MOD *m; u64 h = ARG(c, 0); u32 at = 0, r32 = 0; EnterCriticalSection(&r64_cs); for (m = r64_mods; m && m->base != (h & ~2ull); m = m->next) ;
    if (m) { if (m->refs > 1) m->refs--; else if (m->data == 1) { at = m->host; r32 = m->res32; m->size = 0; m->base = ~2ull; m->host = m->res32 = 0; m->path[0] = 0; } }
    LeaveCriticalSection(&r64_cs); if (at) VirtualFree((void*)at, 0, MEM_RELEASE); if (r32 && r32 != at && !(r64_ver() >> 31)) VirtualFree((void*)r32, 0, MEM_RELEASE);
    if (m) RET(1); else RET(FreeLibrary((HMODULE)(u32)h));
}
SYS(FreeLibraryAndExitThread) { c->r[RCX] = c->r[RDX]; sys_ExitThread(c); }
SYS(DisableThreadLibraryCalls) { MOD *m = mod_byaddr(ARG(c, 0)); if (m && !m->tlsdir) m->nothread = 1; RET(m != 0); }
static void getmod(CPU *c, const WCHAR *w)
{
    MOD *m; char up[64]; if (!w) { RET(r64_main->base); return; }
    upname(up, w); if (is_apiset(up)) { const char *sd = sethandle(up); xcpy(up, sd, xlen(sd) + 1); } m = mod_find(up); if (!m) lasterr(ERROR_MOD_NOT_FOUND); RET(m ? m->base : 0);
}
SYS(GetModuleHandleW) { getmod(c, PA(WCHAR, 0)); }
SYS(GetModuleHandleA) { WCHAR w[MAX_PATH]; if (!ARG(c, 0)) { getmod(c, 0); return; } MultiByteToWideChar(CP_ACP, 0, PA(char, 0), -1, w, MAX_PATH); getmod(c, w); }
static void getmodex(CPU *c, int wide)
{
    u32 fl = (u32)ARG(c, 0); u64 *out = PA(u64, 2); 
    if (fl & 4) { MOD *m = mod_byaddr(ARG(c, 1)); if (!m) lasterr(ERROR_MOD_NOT_FOUND); *out = m ? m->base : 0; RET(m != 0); return; }
    { u64 s = c->r[RCX]; c->r[RCX] = c->r[RDX]; if (wide) sys_GetModuleHandleW(c); else sys_GetModuleHandleA(c); c->r[RCX] = s; *out = c->r[RAX]; RET(*out != 0); }
}
SYS(GetModuleHandleExW) { getmodex(c, 1); }
SYS(GetModuleHandleExA) { getmodex(c, 0); }
static const API *api_of(u64 a)                                  /* the thunk at this address, if it is one */
{
    const u8 *p = (const u8*)h32(a); if (p[0] == 0x49 && p[1] == 0x89 && p[2] == 0xCA && p[3] == 0xB8 && p[8] == 0xCD && p[9] == 0x2E && *(u32*)(p + 4) < (u32)r64_napi) return &r64_api[*(u32*)(p + 4)]; return 0;
}
/* The unpacker of UPX in the program's file fetches the program's imports this way, and ends without a word when one is not there.  It is not a
 * question of the program: it gets what an import gets, the function that refuses or the one that says its name. */
static int unpacker(u64 from)
{
    const u8 *h, *s; u32 r; MOD *m = mod_byaddr(from); if (!m || m->own) return 0; h = (const u8*)m->host; s = OPT(h) + W16(h + W32(h + 0x3C) + 20); if (xcmp(s, "UPX0", 5) || xcmp(s + 40, "UPX1", 5)) return 0;
    r = (u32)(from - m->base); return r >= W32(OPT(h) + 16) && r < W32(s + 52) + W32(s + 48);
}
/* Is it the program's own table of functions to be loaded when needed that asks?  Then a function that this Windows cannot do is given as for the
 * other imports: it refuses.  Nothing at all would end the program (exception C06D007F). */
static int late(u64 from, const char *dll, const char *fn)
{
    MOD *m = mod_byaddr(from); const u8 *h; u32 r, t; if (!m || m->own) return 0; h = (const u8*)m->host; if (W32(OPT(h) + 108) <= 13 || !(r = W32(DIR(h, 13)))) return 0;
    for (; r <= m->size - 32 && W32(h + r + 4); r += 32) {
        WCHAR w[64]; char up[64]; const char *n = (const char*)h + W32(h + r + 4), *sh; u32 i; if (!(W32(h + r) & 1) || W32(h + r + 4) >= m->size) return 0; for (i = 0; n[i] && i < 60; i++) w[i] = (u8)n[i]; w[i] = 0; upname(up, w); sh = up;
        if (is_apiset(up)) sh = sethandle(up); else if (xicmp(up, dll)) { for (i = 0; shortn[i].l; i++) if (!xicmp(shortn[i].l, up)) sh = shortn[i].s; } if (xicmp(sh, dll)) continue;
        for (t = W32(h + r + 16); t <= m->size - 8 && *(const u64*)(h + t); t += 8) { u64 v = *(const u64*)(h + t); const char *a, *b = fn; if (v >> 31) continue; for (a = (const char*)h + (u32)v + 2; *a && *a == *b; a++, b++) ; if (*a == *b) return 1; }
    }
    return 0;
}
SYS(GetProcAddress)
{
    u64 h = ARG(c, 0), n = ARG(c, 1), a, was; MOD *m; const char *s = n >> 16 ? (char*)h32(n) : 0; const API *x;
    if (!h) m = r64_main; else for (m = r64_mods; m && m->base != (h & ~2ull); m = m->next) ;
    was = a = m ? mod_proc(m, s, s ? 0 : (u32)n, 0) : 0; if (a && s && only_base(m, s)) was = a = 0;
    if (a && m->own && (x = api_of(a)) != 0 && !api_there((API*)x)) a = 0;       /* this Windows has it not, and RetroExtender has none of its own */
    if (!a && was && s && late(*(u64*)(u32)c->r[RSP], m->name, s)) a = was;
    if (!a && m && unpacker(*(u64*)(u32)c->r[RSP])) { char b[16]; fmt(b, 16, "#%d", (u32)n); a = was ? was : missing(m->name, s ? s : b); }
    if (!a) { { char b[16]; fmt(b, 16, "#%d", (u32)n); trace("GetProcAddress(%s, %s): not there", m ? m->name : "?", s ? s : b); }; lasterr(ERROR_PROC_NOT_FOUND); } RET(a);
}
static void modname(CPU *c, int wide)
{
    u64 h = ARG(c, 0); MOD *m; u32 n = (u32)ARG(c, 2), k; char *a = PA(char, 1); WCHAR *w = PA(WCHAR, 1);
    if (!h) m = r64_main; else for (m = r64_mods; m && m->base != (h & ~2ull); m = m->next) ;
    if (!m) { RET(wide ? GetModuleFileNameW((HMODULE)(u32)h, w, n) : GetModuleFileNameA((HMODULE)(u32)h, a, n)); return; }
    k = wlen(m->path); if (!n) { RET(0); return; }
    if (wide) { if (k >= n) { xcpy(w, m->path, 2 * n - 2); w[n - 1] = 0; lasterr(ERROR_INSUFFICIENT_BUFFER); k = n; } else { xcpy(w, m->path, 2 * k + 2); lasterr(0); } }
    else { char b[MAX_PATH * 2]; WideCharToMultiByte(CP_ACP, 0, m->path, -1, b, sizeof b, 0, 0); k = xlen(b); if (k >= n) { xcpy(a, b, n - 1); a[n - 1] = 0; lasterr(ERROR_INSUFFICIENT_BUFFER); k = n; } else { xcpy(a, b, k + 1); lasterr(0); } }
    RET(k);
}
SYS(GetModuleFileNameW) { modname(c, 1); }
SYS(GetModuleFileNameA) { modname(c, 0); }
SYS(RtlPcToFileHeader) { MOD *m = mod_byaddr(ARG(c, 0)); u64 *o = PA(u64, 1); if (o) *o = m ? m->base : 0; RET(m ? m->base : 0); }
