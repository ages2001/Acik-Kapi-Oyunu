/*
 * RetroExtender - REX64.EXE: whose 32-bit DLLs come into the process of an
 * x64 program.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 *
 * Two protections of later Windows need it: "no extension points" (DLLs that
 * other programs bring in: window hooks, input methods, providers of the
 * network, AppInit_DLLs) and "signatures" (only DLLs of the system).  Windows
 * loads all of them through KERNEL32.  So KERNEL32's, USER32's, IMM32's and
 * WS2_32's tables of imports get functions of ours - in this process alone,
 * in its own copy of those pages.  No file is changed.
 * Windows 95, 98 and ME have these DLLs once for all programs: nothing is
 * changed there, and the two protections are refused.
 */
#include "r64.h"
#include "../common/rexmitig.h"
extern volatile u32 r64_mit[];
#define NOW ((REXMIT*)r64_mit)
typedef struct { u16 n, max; WCHAR *p; } US32;
typedef LONG (WINAPI *LDR)(void*, void*, US32*, HANDLE*); typedef HMODULE (WINAPI *LLW)(const WCHAR*); typedef HMODULE (WINAPI *LLA)(const char*); typedef HMODULE (WINAPI *LEW)(const WCHAR*, HANDLE, DWORD); typedef HMODULE (WINAPI *LEA)(const char*, HANDLE, DWORD);
static LDR ldr0; static LLW llw0; static LLA lla0; static LEW lew0; static LEA lea0; static int all, ui; static char sysdir[MAX_PATH]; static u32 nsys;

static const char *leaf(const char *p) { const char *q = p; for (; *p; p++) if (*p == '\\' || *p == '/' || *p == ':') q = p + 1; return q; }
static int under(const char *p, const char *dir, u32 n) { char t[MAX_PATH]; u32 i; if (!n || xlen(p) <= n) return 0; for (i = 0; i < n; i++) t[i] = p[i]; t[n] = 0; return !xicmp(t, dir); }
/* the file that this name means, as LoadLibrary finds it; "" if none */
static void where(const WCHAR *w, char *out) { WCHAR f[MAX_PATH], *fp; char a[MAX_PATH]; u32 n; out[0] = 0; if (!w) return; n = SearchPathW(0, w, L".DLL", MAX_PATH, f, &fp); if (n && n < MAX_PATH) { w2a(a, f, MAX_PATH); xcpy(out, a, xlen(a) + 1); } }
/* of the system: Windows' own folder and RetroExtender's */
static int ofsystem(const char *p) { return !p[0] || (under(p, sysdir, nsys) && leaf(p) == p + nsys + 1) || under(p, r64_dir, xlen(r64_dir)) || (r64_rex[0] && under(p, r64_rex, xlen(r64_rex))); }
int inj_system(const WCHAR *path)                               /* an x64 DLL: of the system?  (here: SYSTEM64) */
{
    char a[MAX_PATH], d[MAX_PATH]; u32 n = xlen(r64_dir); w2a(a, path, MAX_PATH); xcpy(d, r64_dir, n); xcpy(d + n, "SYSTEM64\\", 10); return under(a, d, n + 9);
}
/* what USER32, IMM32 and WS2_32 load for themselves */
static int own(const char *p) { static const char *const k[] = { "IMM32.DLL", "LPK.DLL", "USP10.DLL", "UXTHEME.DLL", "USER32.DLL", "GDI32.DLL", "ADVAPI32.DLL", "KERNEL32.DLL", "NTDLL.DLL", "OLE32.DLL", "WINSTA.DLL", "MSWSOCK.DLL", "MSAFD.DLL", "WSHNETBS.DLL", "WSHQOS.DLL", "RSVPSP.DLL", "WINRNR.DLL", "RNR20.DLL", "WS2HELP.DLL", "WSHTCPIP.DLL", "DNSAPI.DLL", "RASADHLP.DLL", "HNETCFG.DLL", "WSOCK32.DLL" }; u32 i; if (!p[0]) return 1; if (!ofsystem(p)) return 0;
    if (!under(p, sysdir, nsys)) return 1; for (i = 0; i < sizeof k / sizeof *k; i++) if (!xicmp(leaf(p), k[i])) return 1; return 0; }
static int brought(const WCHAR *w)                              /* asked for by the user interface or the network: brought in by somebody? */
{
    char p[MAX_PATH]; DWORD e; int r; if (!(NOW->f[MP_EXTPOINT] & MF_EXT_NONE)) return 0; e = GetLastError(); where(w, p); r = !own(p); if (r) trace("no extension points in this process: %s refused", p); SetLastError(r ? ERROR_ACCESS_DENIED : e); return r;
}
static int broughta(const char *a) { WCHAR w[MAX_PATH]; w[0] = 0; if (!a) return 0; MultiByteToWideChar(CP_ACP, 0, a, -1, w, MAX_PATH); return brought(w); }
static HMODULE WINAPI llw(const WCHAR *n) { return brought(n) ? 0 : llw0(n); }
static HMODULE WINAPI lla(const char *n) { return broughta(n) ? 0 : lla0(n); }
static HMODULE WINAPI lew(const WCHAR *n, HANDLE f, DWORD fl) { return !(fl & 2) && brought(n) ? 0 : lew0(n, f, fl); }
static HMODULE WINAPI lea(const char *n, HANDLE f, DWORD fl) { return !(fl & 2) && broughta(n) ? 0 : lea0(n, f, fl); }
static int hook(void);
static LONG WINAPI ldr(void *path, void *fl, US32 *n, HANDLE *h)    /* every one, whoever asks */
{
    WCHAR w[MAX_PATH]; char p[MAX_PATH]; DWORD e; LONG r;
    if ((NOW->f[MP_SIGNED] & MF_SIGNED_MS) && n && n->p && n->n < sizeof w - 2) { e = GetLastError(); xcpy(w, n->p, n->n); w[n->n / 2] = 0; where(w, p); SetLastError(e); if (!ofsystem(p) && !GetModuleHandleW(w)) { trace("only DLLs of the system in this process: %s refused", p); return 0xC0000428; } }
    r = ldr0(path, fl, n, h); if (r >= 0) hook(); return r;
}
static int iat(HMODULE m, const char *from, const char *fn, void *neu, void **old)
{
    u8 *b = (u8*)m, *o; u32 *d, i; if (!m || *(u16*)b != 0x5A4D) return 0; o = b + *(u32*)(b + 0x3C); if (!*(u32*)(o + 0x80)) return 0; d = (u32*)(b + *(u32*)(o + 0x80));
    for (; d[3]; d += 5) {
        u32 *n = (u32*)(b + d[0]), *t = (u32*)(b + d[4]); if (!d[0] || xicmp((char*)b + d[3], from)) continue;
        for (i = 0; n[i]; i++) if (!(n[i] >> 31) && !xcmp((char*)b + n[i] + 2, fn, xlen(fn) + 1)) { DWORD p, q; if ((void*)t[i] == neu) return 1; if (!VirtualProtect(&t[i], 4, PAGE_EXECUTE_READWRITE, &p) && !VirtualProtect(&t[i], 4, PAGE_READWRITE, &p)) return 0; if (!*old) *old = (void*)t[i]; t[i] = (u32)neu; VirtualProtect(&t[i], 4, p, &q); return 1; }
    }
    return 0;
}
/* the DLLs that every program gets: a list in the registry, read when USER32 starts - before anything of ours */
static int appinit(void)
{
    LONG (WINAPI *op)(HKEY, const char*, DWORD, REGSAM, HKEY*) = (void*)GetProcAddress(LoadLibraryA("ADVAPI32.DLL"), "RegOpenKeyExA"); LONG (WINAPI *qu)(HKEY, const char*, DWORD*, DWORD*, BYTE*, DWORD*) = (void*)GetProcAddress(GetModuleHandleA("ADVAPI32.DLL"), "RegQueryValueExA"); HKEY k; char v[512]; DWORD n = sizeof v - 1, ty = 0; u32 i; int r = 0;
    if (!op || !qu || op(HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Windows", 0, KEY_READ, &k)) return 0; if (!qu(k, "AppInit_DLLs", 0, &ty, (BYTE*)v, &n)) { for (i = 0; i < n && v[i]; i++) if (v[i] != ' ' && v[i] != ',') r = 1; } else r = 0; RegCloseKey(k); return r;
}
/* USER32, IMM32 and WS2_32, as far as they are here (again after every DLL that comes in) */
static int hook(void)
{
    static const char *const d[3] = { "USER32.DLL", "IMM32.DLL", "WS2_32.DLL" }; static HMODULE done[3]; HMODULE m; int i, n; DWORD e = GetLastError();
    for (i = 0; i < 3; i++) if ((m = GetModuleHandleA(d[i])) != 0 && m != done[i]) { done[i] = m; n = iat(m, "KERNEL32.DLL", "LoadLibraryW", llw, (void**)&llw0) + iat(m, "KERNEL32.DLL", "LoadLibraryA", lla, (void**)&lla0) + iat(m, "KERNEL32.DLL", "LoadLibraryExW", lew, (void**)&lew0) + iat(m, "KERNEL32.DLL", "LoadLibraryExA", lea, (void**)&lea0); if (!i) ui = n > 0; }
    SetLastError(e); return ui;
}
/* can it be enforced?  what: MP_EXTPOINT or MP_SIGNED; start: from the start of a new process */
int inj_can(int what, int start)
{
    static int t; if (r64_ver() >> 31) return 0; if (start && appinit()) { trace("AppInit_DLLs are set: they come into a process before it can say no"); return 0; }
    if (!t) { t = 1; nsys = GetSystemDirectoryA(sysdir, MAX_PATH); if (nsys >= MAX_PATH) nsys = 0; llw0 = (LLW)k32("LoadLibraryW"); lla0 = (LLA)k32("LoadLibraryA"); lew0 = (LEW)k32("LoadLibraryExW"); lea0 = (LEA)k32("LoadLibraryExA");
        all = nsys && iat(GetModuleHandleA("KERNEL32.DLL"), "NTDLL.DLL", "LdrLoadDll", ldr, (void**)&ldr0); hook(); if (!all || !ui) trace("Windows' way of loading DLLs was not found: %d %d", all, ui); }
    return all && (ui || what == MP_SIGNED);
}
