/*
 * dhtest.c - RetroExtender guest probe: DBGHELP.DLL (Wine's, a runtime DLL of RetroExtender's)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *     DHTEST.EXE OUT [DBGHELP.DLL]
 *
 * It imports from DBGHELP.DLL itself, so that RetroExtender brings one: to be
 * started with REXLDR on systems that have none, or an older one.
 */
#include "rxt.h"
#define F(ret, name, args) typedef ret (WINAPI *P##name) args; P##name name = (P##name)t_fn(#name)
#define ERR() SetLastError(0xDEADBEEF)
#define LE() GetLastError()
typedef struct { ULONG size, type; ULONGLONG r[2]; ULONG index, sz; ULONGLONG base; ULONG flags; ULONGLONG value, addr; ULONG reg, scope, tag, namelen, max; char name[256]; } SI;       /* SYMBOL_INFO */
typedef struct { DWORD off_lo, off_hi; WORD seg; WORD pad; DWORD mode; } A64;
typedef struct { A64 pc, ret, frame, stack, bstore; PVOID table; ULONGLONG par[4]; BOOL far_, virt; ULONGLONG res[3]; BYTE kd[256]; } SF64;
static int g_mods, g_me; static char g_leaf[64];
static BOOL CALLBACK mod(PCSTR name, ULONGLONG base, ULONG size, PVOID ctx) { const char *b = name, *q; (void)size; (void)ctx; for (q = name; *q; q++) if (*q == '\\') b = q + 1; g_mods++; if ((DWORD)base == (DWORD)GetModuleHandleA(NULL)) g_me++; if (!lstrcmpiA(b, g_leaf)) g_me += 10; return TRUE; }
static int g_enum; static BOOL CALLBACK sym(SI *s, ULONG size, PVOID ctx) { (void)size; (void)ctx; g_enum++; if (!strcmp(s->name, "CreateFileA")) g_enum += 100000; return TRUE; }
static DWORD g_deep; static HANDLE g_in, g_out;
static int deep(int n) { if (n) return deep(n - 1) + 1; SetEvent(g_in); WaitForSingleObject(g_out, INFINITE); return g_deep; }
static DWORD WINAPI th(LPVOID p) { (void)p; return (DWORD)deep(5); }
__declspec(dllimport) BOOL WINAPI SymSetSearchPathW(HANDLE, LPCWSTR); __declspec(dllimport) BOOL WINAPI MiniDumpWriteDump(HANDLE, DWORD, HANDLE, int, PVOID, PVOID, PVOID);
static PVOID g_need[2] = { (PVOID)SymSetSearchPathW, (PVOID)MiniDumpWriteDump };
int main(int argc, char **argv)
{
    HANDLE me = GetCurrentProcess(), t, f; DWORD id, n, off; BOOL ok; SI s; char p[MAX_PATH], *q; ULONGLONG d; int i; DWORD_PTR kb = (DWORD_PTR)GetModuleHandleA("KERNEL32.DLL"), fn = (DWORD_PTR)GetProcAddress((HMODULE)kb, "CreateFileA");
    if (t_begin(argc, argv)) return 2;
    GetModuleFileNameA(NULL, p, MAX_PATH); for (q = p + strlen(p); q > p && q[-1] != '\\'; q--) ; lstrcpyA(g_leaf, q);
    {
        F(DWORD, SymSetOptions, (DWORD)); F(BOOL, SymInitialize, (HANDLE, PCSTR, BOOL)); F(BOOL, SymCleanup, (HANDLE)); F(ULONGLONG, SymGetModuleBase64, (HANDLE, ULONGLONG)); F(BOOL, SymFromAddr, (HANDLE, ULONGLONG, ULONGLONG *, SI *)); F(BOOL, SymFromName, (HANDLE, PCSTR, SI *)); F(BOOL, SymEnumSymbols, (HANDLE, ULONGLONG, PCSTR, PVOID, PVOID)); F(BOOL, SymGetLineFromAddr64, (HANDLE, ULONGLONG, DWORD *, PVOID));
        F(BOOL, EnumerateLoadedModules64, (HANDLE, PVOID, PVOID)); F(PVOID, SymFunctionTableAccess64, (HANDLE, ULONGLONG)); F(BOOL, StackWalk64, (DWORD, HANDLE, HANDLE, SF64 *, PVOID, PVOID, PVOID, PVOID, PVOID)); F(DWORD, UnDecorateSymbolName, (PCSTR, PSTR, DWORD, DWORD)); F(BOOL, MiniDumpWriteDump, (HANDLE, DWORD, HANDLE, int, PVOID, PVOID, PVOID)); F(PVOID, ImageDirectoryEntryToData, (PVOID, BOOLEAN, USHORT, ULONG *)); F(BOOL, SymSetSearchPathW, (HANDLE, LPCWSTR)); F(BOOL, SymGetSearchPathW, (HANDLE, LPWSTR, DWORD));
        if (t_missing) return t_end("DHTEST");
        SymSetOptions(0x12 /* undecorated names, line numbers */); ERR(); ok = SymInitialize(me, NULL, TRUE); if (!OK2(ok, "SymInitialize: %lu", LE())) return t_end("DHTEST");
        d = SymGetModuleBase64(me, fn); OK3((DWORD_PTR)d == kb, "the module of CreateFileA: %lx of %lx", (DWORD)d, (DWORD)kb); d = SymGetModuleBase64(me, 0x10); OK2(!d, "nobody's: %lx", (DWORD)d);
        memset(&s, 0, sizeof s); s.size = 88; s.max = 255; d = 99; ok = SymFromAddr(me, fn + 3, &d, &s); OK4(ok && !lstrcmpA(s.name, "CreateFileA") && (DWORD)d == 3, "its name: %lu, %s + %lu", LE(), s.name, (DWORD)d);
        memset(&s, 0, sizeof s); s.size = 88; s.max = 255; ok = SymFromName(me, "kernel32!CreateFileA", &s); OK3(ok && (DWORD_PTR)s.addr == fn, "by its name: %lu, %lx", LE(), (DWORD)s.addr);
        ok = SymEnumSymbols(me, kb, "Create*", (PVOID)sym, NULL); OK3(ok && g_enum > 100010, "all that begin with Create: %lu, %d", LE(), g_enum);
        { struct { DWORD size; PVOID key; DWORD line; char *file; ULONGLONG a; } l; memset(&l, 0, sizeof l); l.size = sizeof l; ERR(); ok = SymGetLineFromAddr64(me, fn, &off, &l); OK2(!ok && LE(), "no line numbers there: %lu", LE()); }
        ok = EnumerateLoadedModules64(me, (PVOID)mod, NULL); OK4(ok && g_mods > 3 && g_me >= 1, "modules: %lu, %d, this one %d", LE(), g_mods, g_me);
        /* the stack of a thread */
        g_in = CreateEventA(NULL, TRUE, FALSE, NULL); g_out = CreateEventA(NULL, TRUE, FALSE, NULL); t = CreateThread(NULL, 0, th, NULL, 0, &id); WaitForSingleObject(g_in, 10000); Sleep(50); SuspendThread(t);
        { CONTEXT c; SF64 k; int frames = 0, mine = 0, waits = 0; DWORD_PTR lo = (DWORD_PTR)GetModuleHandleA(NULL); memset(&c, 0, sizeof c); c.ContextFlags = CONTEXT_FULL; GetThreadContext(t, &c); memset(&k, 0, sizeof k); k.pc.off_lo = c.Eip; k.frame.off_lo = c.Ebp; k.stack.off_lo = c.Esp; k.pc.mode = k.frame.mode = k.stack.mode = 3;
          while (frames < 60 && StackWalk64(IMAGE_FILE_MACHINE_I386, me, t, &k, &c, NULL, (PVOID)SymFunctionTableAccess64, (PVOID)SymGetModuleBase64, NULL)) { DWORD a = k.pc.off_lo; frames++; if (a >= lo && a < lo + 0x10000) mine++; memset(&s, 0, sizeof s); s.size = 88; s.max = 255; if (SymFromAddr(me, a, &d, &s) && strstr(s.name, "WaitForSingleObject")) waits++; if (!a) break; }
          OK4(frames >= 7 && mine >= 6 && waits, "its frames: %d, in this program %d, waiting %d", frames, mine, waits); }
        /* a small dump */
        GetTempPathA(MAX_PATH, p); lstrcatA(p, "RXDH.DMP"); f = CreateFileA(p, GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_FLAG_DELETE_ON_CLOSE, NULL); ERR(); ok = MiniDumpWriteDump(me, GetCurrentProcessId(), f, 0, NULL, NULL, NULL); OK2(ok, "a dump: %lx", LE());
        if (ok) { static BYTE b[65536]; DWORD *h = (DWORD *)b, k; int thr = 0, mods = 0, sys = 0; SetFilePointer(f, 0, NULL, FILE_BEGIN); ReadFile(f, b, sizeof b, &n, NULL); OK3(h[0] == 0x504D444DUL, "its mark: %lx, %lu bytes", h[0], GetFileSize(f, NULL)); for (k = 0; k < h[2] && h[3] + 12 * k + 12 <= n; k++) { DWORD *e = (DWORD *)(b + h[3]) + 3 * k; if (e[0] == 3 && e[2] < n) thr = (int)*(DWORD *)(b + e[2]); if (e[0] == 4 && e[2] < n) mods = (int)*(DWORD *)(b + e[2]); if (e[0] == 7) sys = 1; } OK4(thr >= 2 && mods > 3 && sys, "threads %d, modules %d, the system %d", thr, mods, sys); }
        CloseHandle(f); ResumeThread(t); g_deep = 1; SetEvent(g_out); WaitForSingleObject(t, 5000); CloseHandle(t);
        n = UnDecorateSymbolName("?f@Cages2001QAEHH@Z", p, sizeof p, 0); OK3(n && strstr(p, "C::f(int)"), "a C++ name: %lu, %s", n, p);
        { ULONG sz = 0; BYTE *e = (BYTE *)ImageDirectoryEntryToData((PVOID)kb, TRUE, 0, &sz); OK3(e && sz > 100, "an export table: %p, %lu", e, sz); }
        { WCHAR w[64]; ok = SymSetSearchPathW(me, L"C:\\SYM"); OK2(ok, "where to look: %lu", LE()); w[0] = 0; ok = SymGetSearchPathW(me, w, 64); OK2(ok && !lstrcmpW(w, L"C:\\SYM"), "asked back: %lu", LE()); }
        ok = SymCleanup(me); OK2(ok, "given back: %lu", LE()); ERR(); ok = SymCleanup(me); OK2(!ok, "not twice: %lu", LE()); (void)i;
    }
    return t_end("DHTEST");
}
