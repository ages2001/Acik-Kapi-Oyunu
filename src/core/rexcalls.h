/*
 * rexcalls.h - REXCORE: a record of the calls a module makes
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 *
 * SET REX_TRACE=file and SET REX_CALLS=PROGRAM.EXE,ONE.DLL: every function these modules import is written down with its first
 * arguments (texts are shown) and what it answered.  For programs that end without a word.  Windows NT, 32-bit.
 * What is asked for by GetProcAddress, or called through an object's table, is not seen.
 */
#if defined(_M_IX86) || defined(__i386__)
typedef struct { const char *dll, *fn; DWORD ord; FARPROC real; } CLH;
typedef struct { int n; struct { DWORD ret, at, i; } s[200]; } CLS;
static CLH *g_clh; static int g_nclh; static DWORD g_cltls = 0xFFFFFFFFUL; static BYTE *g_clcode, *g_clret; static char g_clmods[256]; static HMODULE g_cldone[32]; static int g_ncldone;
#define CL_MAX 6000
static int cl_text(DWORD v, char *o)                         /* a pointer to a text: the text */
{
    const BYTE *p = (const BYTE *)v; int i, w; if (v < 0x10000UL || IsBadReadPtr(p, 8)) return 0;
    w = p[0] >= 32 && p[0] < 127 && !p[1] && p[2] >= 32 && p[2] < 127 && !p[3];
    if (!w) for (i = 0; i < 3; i++) if (p[i] < 32 || p[i] > 126) return 0;
    *o++ = w ? 'L' : ' '; *o++ = '"';
    for (i = 0; i < 60; i++) { const BYTE *q = p + (w ? i * 2 : i); if (IsBadReadPtr(q, 2) || q[0] < 32 || q[0] > 126 || (w && q[1])) break; *o++ = (char)q[0]; }
    *o++ = '"'; *o = 0; return 1;
}
static CLS *cl_st(void) { CLS *s = (CLS *)TlsGetValue(g_cltls); if (!s) { s = (CLS *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *s); TlsSetValue(g_cltls, s); } return s; }
static void cl_name(const CLH *h, char *b) { if (h->fn) wsprintfA(b, "%.24s!%.60s", h->dll, h->fn); else wsprintfA(b, "%.24s!#%lu", h->dll, h->ord); }
static DWORD __cdecl cl_in(DWORD i, DWORD *st)               /* st: the return address, then the arguments */
{
    DWORD e = GetLastError(); CLS *s = cl_st(); const CLH *h = &g_clh[i]; char b[900], *o = b; int k;
    k = s ? s->n : 0; if (k > 20) o += wsprintfA(o, "[%d]", k); else for (; k > 0; k--) *o++ = '.';
    cl_name(h, o); o += lstrlenA(o); *o++ = '(';
    for (k = 1; k <= 8; k++) { if (IsBadReadPtr(st + k, 4)) break; if (!cl_text(st[k], o)) wsprintfA(o, " %lX", st[k]); o += lstrlenA(o); }
    if (!IsBadReadPtr(st + 2, 12) && st[2] == WM_NOTIFY && !IsBadReadPtr((void *)st[4], 12)) { const DWORD *q = (const DWORD *)st[4]; wsprintfA(o, " {from %lX id %lX code %ld}", q[0], q[1], (LONG)q[2]); o += lstrlenA(o); }
    lstrcpyA(o, " ..."); if (lstrlenA(b) > 240) b[240] = 0; rexc_trace(b, "", 0, 0);
    if (s && s->n < 200) { s->s[s->n].ret = st[0]; s->s[s->n].at = (DWORD)st; s->s[s->n].i = i; s->n++; st[0] = (DWORD)g_clret; }
    SetLastError(e); return (DWORD)h->real;
}
static DWORD __cdecl cl_out(DWORD r, DWORD sp)
{
    DWORD e = GetLastError(), ret = 0, i = 0; CLS *s = cl_st(); char b[400], *o = b, t[80]; int k;
    while (s->n > 0 && s->s[s->n - 1].at < sp) { s->n--; ret = s->s[s->n].ret; i = s->s[s->n].i; }          /* (calls left by a jump go with it) */
    k = s->n; if (k > 20) o += wsprintfA(o, "[%d]", k); else for (; k > 0; k--) *o++ = '.';
    cl_name(&g_clh[i], o); o += lstrlenA(o); wsprintfA(o, " = %lX", r); o += lstrlenA(o); if (cl_text(r, t)) lstrcpyA(o, t);
    SetLastError(e); rexc_trace(b, "", 0, 0); SetLastError(e); return ret;
}
static void cl_code(void)
{
    static const BYTE in[] = { 0x60, 0x9C, 0x8D, 0x44, 0x24, 0x28, 0x50, 0xFF, 0x74, 0x24, 0x28, 0xB8, 0, 0, 0, 0, 0xFF, 0xD0, 0x83, 0xC4, 0x08, 0x89, 0x44, 0x24, 0x24, 0x9D, 0x61, 0xC3 };
    static const BYTE out[] = { 0x6A, 0x00, 0x60, 0x9C, 0x8D, 0x4C, 0x24, 0x28, 0x51, 0x50, 0xB8, 0, 0, 0, 0, 0xFF, 0xD0, 0x83, 0xC4, 0x08, 0x89, 0x44, 0x24, 0x24, 0x9D, 0x61, 0xC3 };
    g_clcode = (BYTE *)VirtualAlloc(NULL, 64 + CL_MAX * 10, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE); if (!g_clcode) return;
    memcpy(g_clcode, in, sizeof in); *(DWORD *)(g_clcode + 12) = (DWORD)cl_in; g_clret = g_clcode + 32; memcpy(g_clret, out, sizeof out); *(DWORD *)(g_clret + 11) = (DWORD)cl_out;
}
static int cl_skip(const char *n)                            /* called all the time and never the reason */
{
    static const char *const k[] = { "EnterCriticalSection", "LeaveCriticalSection", "InitializeCriticalSection", "DeleteCriticalSection", "HeapAlloc", "HeapFree", "HeapReAlloc", "HeapSize", "LocalAlloc", "LocalFree", "GlobalLock", "GlobalUnlock",
        "InterlockedIncrement", "InterlockedDecrement", "InterlockedExchange", "InterlockedCompareExchange", "TlsGetValue", "TlsSetValue", "GetLastError", "SetLastError", "lstrlenA", "lstrlenW", "lstrcpyA", "lstrcpyW", "lstrcpynA", "lstrcpynW", "lstrcatA", "lstrcatW",
        "GetTickCount", "GetCurrentThreadId", "GetCurrentProcessId", "GetProcessHeap", "MulDiv", "RtlUnwind", "memcpy", "memset", "memmove", "malloc", "free", "_ftol", "_alloca_probe", "_chkstk", "_except_handler3", "_CxxThrowException", "__CxxFrameHandler",
        "MultiByteToWideChar", "WideCharToMultiByte", "PeekMessageA", "PeekMessageW", "TranslateMessage", "DispatchMessageA", "DispatchMessageW", NULL }; int i;
    for (i = 0; k[i]; i++) if (!lstrcmpA(n, k[i])) return 1;
    return n[0] == '?';
}
static const char *cl_exp(const BYTE *b, DWORD at)            /* the name a DLL exports this address under */
{
    const IMAGE_NT_HEADERS32 *nt; const IMAGE_EXPORT_DIRECTORY *e; const DWORD *f, *n; const WORD *o; DWORD i;
    if (IsBadReadPtr(b, 0x40) || *(const WORD *)b != 0x5A4D) return NULL;
    nt = (const IMAGE_NT_HEADERS32 *)(b + ((const IMAGE_DOS_HEADER *)b)->e_lfanew); if (!nt->OptionalHeader.DataDirectory[0].VirtualAddress) return NULL;
    e = (const IMAGE_EXPORT_DIRECTORY *)(b + nt->OptionalHeader.DataDirectory[0].VirtualAddress); f = (const DWORD *)(b + (DWORD)e->AddressOfFunctions); n = (const DWORD *)(b + (DWORD)e->AddressOfNames); o = (const WORD *)(b + (DWORD)e->AddressOfNameOrdinals);
    for (i = 0; i < e->NumberOfNames; i++) if (f[o[i]] == at - (DWORD)b) return (const char *)(b + n[i]);
    return NULL;
}
static void cl_hook(HMODULE m)
{
    BYTE *b = (BYTE *)m; IMAGE_NT_HEADERS32 *nt = (IMAGE_NT_HEADERS32 *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew); IMAGE_IMPORT_DESCRIPTOR *d; DWORD rva = nt->OptionalHeader.DataDirectory[1].VirtualAddress, n0 = (DWORD)g_nclh;
    if (!rva) return;
    for (d = (IMAGE_IMPORT_DESCRIPTOR *)(b + rva); d->Name && d->FirstThunk; d++) {
        DWORD *nm = (DWORD *)(b + (d->Characteristics ? d->Characteristics : d->FirstThunk)), *at = (DWORD *)(b + d->FirstThunk); int names = d->Characteristics != 0;
        for (; *at; nm++, at++) {
            MEMORY_BASIC_INFORMATION mb; DWORD old; BYTE *c; CLH *h; const char *fn = names && !(*nm & 0x80000000UL) ? (const char *)(b + *nm + 2) : NULL;
            if (g_nclh >= CL_MAX) return; if (fn && cl_skip(fn)) continue;
            if (!VirtualQuery((void *)*at, &mb, sizeof mb) || mb.State != MEM_COMMIT || !(mb.Protect & 0xF0)) continue;       /* (a variable) */
            h = &g_clh[g_nclh]; h->dll = (const char *)(b + d->Name); h->fn = fn; h->ord = names ? *nm & 0xFFFF : 0; h->real = (FARPROC)*at;
            if (mb.AllocationBase != (void *)GetModuleHandleA(h->dll) && (fn = cl_exp((const BYTE *)mb.AllocationBase, *at)) != NULL) { h->fn = fn; h->dll = ""; if (cl_skip(fn)) continue; }      /* (REXCORE put another function there) */
            c = g_clcode + 64 + g_nclh * 10; c[0] = 0x68; *(DWORD *)(c + 1) = (DWORD)g_nclh; c[5] = 0xE9; *(DWORD *)(c + 6) = (DWORD)(g_clcode - (c + 10));
            if (!VirtualProtect(at, 4, PAGE_EXECUTE_READWRITE, &old)) continue;
            *at = (DWORD)c; g_nclh++;
        }
    }
    { char f[MAX_PATH]; if (GetModuleFileNameA(m, f, MAX_PATH)) rexc_trace("the calls of this module are written down", f, (DWORD)g_nclh - n0, (DWORD)m); }
}
static void calls_go(void)                                   /* at the start of the program, and after each DLL that is loaded */
{
    static int st; static volatile LONG busy; char *p, *q; HMODULE m; int i;
    if (!st) {
        st = -1; if (!GetEnvironmentVariableA("REX_CALLS", g_clmods, sizeof g_clmods) || (GetVersion() & 0x80000000UL)) return;
        g_clh = (CLH *)HeapAlloc(GetProcessHeap(), 0, CL_MAX * sizeof *g_clh); g_cltls = TlsAlloc(); if (g_clh && g_cltls != 0xFFFFFFFFUL) cl_code(); if (g_clcode) st = 1;
    }
    if (st < 0 || InterlockedExchange((LONG *)&busy, 1)) return;
    for (p = g_clmods; *p; p = q) {
        char n[64]; for (q = p, i = 0; *q && *q != ','; q++) if (i < 63) n[i++] = *q;
        n[i] = 0; if (*q) q++; if (!n[0] || (m = GetModuleHandleA(n)) == NULL) continue;
        for (i = 0; i < g_ncldone && g_cldone[i] != m; i++) ; if (i < g_ncldone || g_ncldone >= 32) continue;
        g_cldone[g_ncldone++] = m; cl_hook(m);
    }
    InterlockedExchange((LONG *)&busy, 0);
}
#else
static void calls_go(void) { }
#endif
