/*
 * shimapi113.c - RetroExtender shim, batch 113: where SETUPAPI's functions
 *                are found, LZ32 under KERNEL32's name, RtlIsTextUnicode
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * The doors of shimapi112.c go to the system's SETUPAPI.DLL where there is
 * one (it may lack a newer function: then REXSHIM's own follows, if there is
 * one), else to RXSETUP.DLL, ReactOS's SETUPAPI.DLL among RetroExtender's
 * runtime DLLs, which REXCORE loads from RT\.  INF handles, queues and lists
 * are that module's own, so there is one answer for all of them.
 *
 * The functions of LZ32.DLL are KERNEL32's too in later systems; programs
 * built for those ask KERNEL32 for them.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#undef LoadLibraryA                   /* the system's own here, by full path */

#ifndef REXAPI
#define REXAPI
#endif
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);

FARPROC rexsh_ros(int i, const char *name)
{
    static FARPROC t[400]; static HMODULE h; static int st;       /* 1 the system's, 2 RXSETUP.DLL, 3 neither */
    FARPROC f; DWORD e;
    if (i >= 0 && i < 400 && t[i]) return t[i] == (FARPROC)(ULONG_PTR)1 ? NULL : t[i];
    e = GetLastError();
    if (!st) {
        char p[MAX_PATH]; UINT n = GetSystemDirectoryA(p, MAX_PATH - 16); int s = 3;
        if (n && n < MAX_PATH - 16) {
            lstrcpyA(p + n, "\\SETUPAPI.DLL");
            if (GetFileAttributesA(p) != 0xFFFFFFFFUL && (h = LoadLibraryA(p)) != NULL) s = 1;
        }
        if (s == 3) {
            typedef HMODULE (WINAPI *ND)(LPCSTR);
            HMODULE core = GetModuleHandleA("REXCORE.DLL"); ND nd = core ? (ND)GetProcAddress(core, "RexNeedDll") : NULL;
            if (nd && (h = nd("RXSETUP.DLL")) != NULL) s = 2;
            rexsh_trace(h ? "SETUPAPI: RXSETUP.DLL" : "SETUPAPI: no RXSETUP.DLL, REXSHIM's own functions", name, (DWORD)(ULONG_PTR)h, GetLastError());
        }
        st = s;
    }
    f = st == 3 ? NULL : GetProcAddress(h, name);
    if (i >= 0 && i < 400) t[i] = f ? f : (FARPROC)(ULONG_PTR)1;
    SetLastError(e);
    return f;
}

/* ---- LZ32 ---- */
static FARPROC lz113(const char *n)
{
    static HMODULE m; FARPROC f = GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), n);
    if (f) return f;
    if (!m) m = LoadLibraryA("LZ32.DLL");
    f = m ? GetProcAddress(m, n) : NULL;
    if (!f) SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return f;
}
#define LZ113(ret, fail, n, decl, call) \
    REXAPI ret WINAPI rex_##n decl { typedef ret (WINAPI *P) decl; P f = (P)lz113(#n); return f ? f call : (ret)(fail); }
LZ113(INT, -1, GetExpandedNameA, (LPSTR s, LPSTR d), (s, d))
LZ113(INT, -1, GetExpandedNameW, (LPWSTR s, LPWSTR d), (s, d))
LZ113(INT, -1, LZInit, (INT h), (h))
/* (a long name on NT 3.1's FAT drives: the 8.3 one, shimapi90.c; OF_CREATE makes one) */
const char *rexsh_lfn_a(const char *in, char *out, int cap, int create); const WCHAR *rexsh_lfn(const WCHAR *in, WCHAR *out, int cap, int create);
int rexsh_osf_lz(const char *f, WORD m, char *to); void rexsh_osf_lzopen(INT h, const char *f, const char *prg);        /* shimapi460.c: Windows' own files */
REXAPI INT WINAPI rex_LZOpenFileA(LPSTR n, LPOFSTRUCT o, WORD m)
{
    typedef INT (WINAPI *P)(LPCSTR, LPOFSTRUCT, WORD); P f = (P)lz113("LZOpenFileA"); char b[MAX_PATH * 2], p[MAX_PATH];
    if (f && n && !(m & 0x8000) && rexsh_osf_lz(n, m, p)) { INT h = f(p, o, m); rexsh_osf_lzopen(h, n, p); return h; }
    return f ? f(n && !(m & 0x8000 /* OF_REOPEN */) ? rexsh_lfn_a(n, b, sizeof b, (m & 0x1000) != 0) : n, o, m) : -1;
}
REXAPI INT WINAPI rex_LZOpenFileW(LPWSTR n, LPOFSTRUCT o, WORD m)
{
    typedef INT (WINAPI *P)(LPCWSTR, LPOFSTRUCT, WORD); P f = (P)lz113("LZOpenFileW"); WCHAR b[MAX_PATH * 2], q[MAX_PATH]; char c[MAX_PATH], p[MAX_PATH];
    if (f && n && (m & 0x1000) && !(m & 0x8000) && WideCharToMultiByte(CP_ACP, 0, n, -1, c, MAX_PATH, NULL, NULL) && rexsh_osf_lz(c, m, p) && MultiByteToWideChar(CP_ACP, 0, p, -1, q, MAX_PATH)) { INT h = f(q, o, m); rexsh_osf_lzopen(h, c, p); return h; }
    return f ? f(n && !(m & 0x8000) ? rexsh_lfn(n, b, MAX_PATH * 2, (m & 0x1000) != 0) : n, o, m) : -1;
}
LZ113(LONG, -1, LZCopy, (INT s, INT d), (s, d))
LZ113(LONG, -1, CopyLZFile, (INT s, INT d), (s, d))
LZ113(INT, -1, LZRead, (INT h, CHAR *b, INT n), (h, b, n))
LZ113(LONG, -1, LZSeek, (INT h, LONG o, INT w), (h, o, w))
LZ113(INT, 1, LZStart, (void), ())
REXAPI void WINAPI rex_LZDone(void) { typedef void (WINAPI *P)(void); P f = (P)lz113("LZDone"); if (f) f(); }

/* ---- NTDLL, ADVAPI32 ---- */
BOOL WINAPI rex_IsTextUnicode(const void *buf, int cb, LPINT res);
REXAPI BOOLEAN WINAPI rex_RtlIsTextUnicode(const void *buf, INT cb, INT *res)
{
    typedef BOOLEAN (WINAPI *P)(const void *, INT, INT *);
    static P h; static int seen;
    if (!seen) { h = (P)GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "RtlIsTextUnicode"); seen = 1; }
    return (BOOLEAN)(h ? h(buf, cb, res) : rex_IsTextUnicode(buf, cb, res) != 0);
}
/* (which service of a shared process a handler belongs to; RXSETUP.DLL asks for device notifications only) */
REXAPI DWORD WINAPI rex_I_ScPnPGetServiceName(PVOID h, LPWSTR name, DWORD n) { (void)h; (void)name; (void)n; return ERROR_CALL_NOT_IMPLEMENTED; }
