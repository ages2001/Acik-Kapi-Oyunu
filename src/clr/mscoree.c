/*
 * mscoree.c - MSCOREE.DLL for systems that have none: the door to the .NET Framework
 * by the Retro Driver Consortium (initial development: ages2001) - GPL-2.0
 *
 * Every .NET program imports _CorExeMain from MSCOREE.DLL.  Windows 7 and
 * later have that file themselves, so the set-ups of .NET 4.5 to 4.8 do not
 * bring it: on a system without .NET 4.0 or older their set-up ends well and
 * no program starts ("The dynamic link library mscoree.dll could not be
 * found", seen on Windows NT 3.1).
 *
 * The file is a door only: what it is asked for is done by MSCOREEI.DLL in
 * the folder of the newest runtime (InstallRoot\v4.0.30319).  A function is
 * looked up at its first call and jumped to with the caller's registers,
 * stack and return address as they are; MSCOREEI looks at the return address
 * to see who asks.  Without a runtime a call gives 80131701h, and a program
 * says what it needs.
 *
 * MSCOREEI wants to know two functions of the door (one when it goes, one
 * for the version chosen) and to be told of threads that start and end.
 * _CorValidateImage is for Windows XP and later: their loader asks it about
 * every .NET file, and it puts the entry point right.
 *
 * REXLDR puts the file into the system folder when a .NET set-up that needs
 * it is started and there is none (key SystemDll in packages\NETFX45).  Its
 * version is below that of .NET 4.0's own, which so takes its place.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#define NO_RUNTIME ((HRESULT)0x80131701L)

#define F(i, n, b) n,
static const char *const g_name[] = {
#include "mscoree.lst"
};
#undef F
#define F(i, n, b) b,
const BYTE rxm_bytes[] = {
#include "mscoree.lst"
};
#undef F
#define COUNT ((int)(sizeof g_name / sizeof g_name[0]))

typedef int (WINAPI *TOLD)(HINSTANCE, DWORD, LPVOID);
static HINSTANCE g_self; static HMODULE volatile g_impl; static int volatile g_gone; static TOLD g_told; static LONG volatile g_lock;
static WCHAR g_version[64];

/* ---- which runtime ---- */
static int ver_of(const WCHAR *s, DWORD v[4])                                  /* "v4.0.30319" */
{
    int i;
    v[0] = v[1] = v[2] = v[3] = 0;
    if (*s != 'v' && *s != 'V') return 0;
    for (s++, i = 0; i < 4; i++) {
        if (*s < '0' || *s > '9') return 0;
        while (*s >= '0' && *s <= '9') v[i] = v[i] * 10 + (*s++ - '0');
        if (!*s) return i > 0;
        if (*s++ != '.') return 0;
    }
    return 0;
}
static int newer(const DWORD a[4], const DWORD b[4]) { int i; for (i = 0; i < 4; i++) if (a[i] != b[i]) return a[i] > b[i]; return 0; }
static int root(WCHAR *r)                                                      /* the runtimes' folder, with "\" */
{
    static const WCHAR KEY[] = L"SOFTWARE\\Microsoft\\.NETFramework"; HKEY k; DWORD n = MAX_PATH * sizeof(WCHAR), t = 0; int l;
    r[0] = 0;
    if (!RegOpenKeyExW(HKEY_LOCAL_MACHINE, KEY, 0, KEY_QUERY_VALUE, &k)) {
        if (RegQueryValueExW(k, L"InstallRoot", NULL, &t, (BYTE *)r, &n) || t != REG_SZ) r[0] = 0;
        RegCloseKey(k);
    }
    r[MAX_PATH] = 0;
    if (!r[0]) {
        l = (int)GetWindowsDirectoryW(r, MAX_PATH); if (!l || l > MAX_PATH - 32) return 0;
        lstrcatW(r, r[l - 1] == '\\' ? L"" : L"\\"); lstrcatW(r, sizeof(void *) == 8 ? L"Microsoft.NET\\Framework64\\" : L"Microsoft.NET\\Framework\\");
    }
    l = lstrlenW(r); if (r[l - 1] != '\\') { r[l] = '\\'; r[l + 1] = 0; }
    return lstrlenW(r) < MAX_PATH - 60;
}
/* the newest runtime with FILE in it, its full path in P */
static int newest(const WCHAR *file, WCHAR *p)
{
    WCHAR r[MAX_PATH + 40], f[MAX_PATH + 80]; WIN32_FIND_DATAW d; HANDLE h; DWORD v[4], best[4] = { 0, 0, 0, 0 }; int l, got = 0;
    if (!root(r)) return 0;
    l = lstrlenW(r); r[l] = 'v'; r[l + 1] = '*'; r[l + 2] = 0;
    h = FindFirstFileW(r, &d); r[l] = 0;
    if (h == INVALID_HANDLE_VALUE) return 0;
    do {
        if (!(d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || lstrlenW(d.cFileName) > 40 || !ver_of(d.cFileName, v) || !newer(v, best)) continue;
        lstrcpyW(f, r); lstrcatW(f, d.cFileName); lstrcatW(f, L"\\"); lstrcatW(f, file);
        if (GetFileAttributesW(f) == 0xFFFFFFFFUL) continue;
        lstrcpyW(p, f); lstrcpyW(g_version, d.cFileName); { int i; for (i = 0; i < 4; i++) best[i] = v[i]; } got = 1;
    } while (FindNextFileW(h, &d));
    FindClose(h);
    return got;
}

/* ---- the runtime's own door ---- */
static void WINAPI on_gone(void) { g_gone = 1; }
static void WINAPI on_version(WCHAR *v) { if (v && lstrlenW(v) < 64) lstrcpyW(g_version, v); }

static HMODULE impl(void)
{
    typedef void (WINAPI *TELL)(void (WINAPI *)(void), void (WINAPI *)(WCHAR *)); typedef void (WINAPI *INST)(HINSTANCE);
    WCHAR p[MAX_PATH + 80]; HMODULE m; TELL t; INST s;
    if (g_impl || g_gone) return g_gone ? NULL : g_impl;
    while (InterlockedExchange((LONG *)&g_lock, 1)) Sleep(1);
    if (!g_impl) {
        /* (a program of 1.1 or 2.0 alone: the runtime itself has the functions such a program needs) */
        m = newest(L"mscoreei.dll", p) || newest(L"mscorwks.dll", p) ? LoadLibraryExW(p, NULL, LOAD_WITH_ALTERED_SEARCH_PATH) : NULL;
        if (m) {
            t = (TELL)GetProcAddress(m, "RegisterShimImplCallback"); s = (INST)GetProcAddress(m, "SetShellShimInstance"); g_told = (TOLD)GetProcAddress(m, "OnShimDllMainCalled");
            if (s) s(g_self);
            if (t) t(on_gone, on_version);
            g_impl = m;
        }
    }
    InterlockedExchange((LONG *)&g_lock, 0);
    return g_impl;
}
static void none(void)
{
    char f[MAX_PATH], t[MAX_PATH + 200]; const char *b = f, *q; DWORD n = GetModuleFileNameA(NULL, f, MAX_PATH);
    f[n < MAX_PATH ? n : MAX_PATH - 1] = 0;
    for (q = f; *q; q++) if (*q == '\\') b = q + 1;
    wsprintfA(t, "%s needs the .NET Framework, which is not installed.\n\nInstall it first: the newest one is 4.8 (programs for 2.0 - 3.5 also run with 3.5 SP1).", b);
    MessageBoxA(NULL, t, ".NET Framework", MB_OK | MB_ICONSTOP | MB_SETFOREGROUND);
    ExitProcess(0x80131700UL);
}
/* the address function I has in the runtime; 0 = there is none */
void *WINAPI rxm_find(int i)
{
    DWORD e = GetLastError(); HMODULE m = i >= 0 && i < COUNT ? impl() : NULL; void *p = NULL; const char *n;
    if (m) {
        n = g_name[i];
        if (*n == '#') { int o = 0; for (n++; *n; n++) o = o * 10 + (*n - '0'); p = (void *)GetProcAddress(m, MAKEINTRESOURCEA(o)); }
        else p = (void *)GetProcAddress(m, n);
    }
    if (!p && i >= 0 && i < COUNT && !lstrcmpA(g_name[i], "_CorExeMain")) none();
    SetLastError(e);
    return p;
}

/* ---- the doors: each jumps to where its function is, the first time over rxm_find ---- */
#ifdef _WIN64
__asm__(".text\n"
    "rxm_slow:\n\t"                                                            /* (r10: the number) */
    "pushq %r10\n\tpushq %rcx\n\tpushq %rdx\n\tpushq %r8\n\tpushq %r9\n\tsubq $0x60,%rsp\n\t"
    "movdqu %xmm0,0x20(%rsp)\n\tmovdqu %xmm1,0x30(%rsp)\n\tmovdqu %xmm2,0x40(%rsp)\n\tmovdqu %xmm3,0x50(%rsp)\n\t"
    "movl %r10d,%ecx\n\tcall rxm_find\n\tmovq %rax,%r11\n\t"
    "movdqu 0x20(%rsp),%xmm0\n\tmovdqu 0x30(%rsp),%xmm1\n\tmovdqu 0x40(%rsp),%xmm2\n\tmovdqu 0x50(%rsp),%xmm3\n\t"
    "addq $0x60,%rsp\n\tpopq %r9\n\tpopq %r8\n\tpopq %rdx\n\tpopq %rcx\n\tpopq %r10\n\t"
    "testq %r11,%r11\n\tje 1f\n\tleaq rxm_at(%rip),%rax\n\tmovq %r11,(%rax,%r10,8)\n\tjmp *%r11\n"
    "1:\tmovl $0x80131701,%eax\n\tret\n");
#define F(i, n, b) __asm__(".text\n.globl rxm_" #i "\nrxm_" #i ":\n\tmovq rxm_at+8*" #i "(%rip),%rax\n\ttestq %rax,%rax\n\tje 1f\n\tjmp *%rax\n1:\tmovl $" #i ",%r10d\n\tjmp rxm_slow\n");
#include "mscoree.lst"
#undef F
void *volatile rxm_at[sizeof g_name / sizeof g_name[0]];
#else
__asm__(".text\n"
    "rxm_slow:\n\t"                                                            /* on the stack: the number, the return address, the parameters */
    "pushl %eax\n\tpushl %ecx\n\tpushl %edx\n\tpushl 12(%esp)\n\tcall _rxm_find@4\n\t"
    "movl 12(%esp),%ecx\n\ttestl %eax,%eax\n\tje 1f\n\t"
    "movl %eax,_rxm_at(,%ecx,4)\n\tmovl %eax,12(%esp)\n\tpopl %edx\n\tpopl %ecx\n\tpopl %eax\n\tret\n"           /* (to the function, its caller behind it) */
    "1:\tpopl %edx\n\taddl $12,%esp\n\tmovzbl _rxm_bytes(%ecx),%ecx\n\tpopl %edx\n\taddl %ecx,%esp\n\tmovl $0x80131701,%eax\n\tjmp *%edx\n");
#define F(i, n, b) __asm__(".text\n.globl _rxm_" #i "\n_rxm_" #i ":\n\tcmpl $0,_rxm_at+4*" #i "\n\tje 1f\n\tjmp *_rxm_at+4*" #i "\n1:\tpushl $" #i "\n\tjmp rxm_slow\n");
#include "mscoree.lst"
#undef F
void *volatile rxm_at[sizeof g_name / sizeof g_name[0]];
#endif

/* (the one function MSCOREEI also has in a form that is told who asks; its other form does not look) */
HRESULT WINAPI rxm_system_directory(LPWSTR buf, DWORD cch, DWORD *need)
{
    typedef HRESULT (WINAPI *PR)(LPWSTR, DWORD, DWORD *, void *); typedef HRESULT (WINAPI *P)(LPWSTR, DWORD, DWORD *);
    HMODULE m = impl(); PR r = m ? (PR)GetProcAddress(m, "GetCORSystemDirectory_RetAddr") : NULL; P f;
    if (r) return r(buf, cch, need, __builtin_return_address(0));
    f = m ? (P)GetProcAddress(m, "GetCORSystemDirectory") : NULL;
    return f ? f(buf, cch, need) : NO_RUNTIME;
}

/* ---- Windows XP and later: the loader asks about a .NET file ---- */
extern void rxm_exe(void) __asm__(
#ifdef _WIN64
    "rxm_"
#else
    "_rxm_"
#endif
    RXM_EXEMAIN);
LONG WINAPI _CorValidateImage(PVOID *base, LPCWSTR name)
{
    BYTE *b = (BYTE *)*base; IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew); IMAGE_COR20_HEADER *c; DWORD at, old; ULONG_PTR to;
    (void)name;
    at = nt->OptionalHeader.NumberOfRvaAndSizes > IMAGE_DIRECTORY_ENTRY_COM_DESCRIPTOR ? nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_COM_DESCRIPTOR].VirtualAddress : 0;
    if (!at) return (LONG)0xC000007BL;                                         /* STATUS_INVALID_IMAGE_FORMAT */
    c = (IMAGE_COR20_HEADER *)(b + at);
    if (!(c->Flags & COMIMAGE_FLAGS_ILONLY)) return 0;                         /* (native code of its own: its own entry point) */
    to = nt->FileHeader.Characteristics & IMAGE_FILE_DLL ? 0 : (ULONG_PTR)rxm_exe - (ULONG_PTR)b;
    if (!VirtualProtect(&nt->OptionalHeader.AddressOfEntryPoint, 4, PAGE_READWRITE, &old)) return (LONG)0xC0000022L;
    nt->OptionalHeader.AddressOfEntryPoint = (DWORD)to;
    VirtualProtect(&nt->OptionalHeader.AddressOfEntryPoint, 4, old, &old);
    return 0;
}
void WINAPI _CorImageUnloading(PVOID base) { (void)base; }

BOOL WINAPI DllMain(HINSTANCE i, DWORD why, LPVOID r)
{
    if (why == DLL_PROCESS_ATTACH) g_self = i;
    else if (g_told && !g_gone) g_told(i, why, r);
    return TRUE;
}
