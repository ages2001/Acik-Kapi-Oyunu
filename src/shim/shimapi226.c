/*
 * shimapi226.c - RetroExtender shim, batch 226: the folders a program's DLLs come from
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   kernel32  AddDllDirectory RemoveDllDirectory SetDefaultDllDirectories   (Windows 8, 7 with KB2533623)
 *             SetDllDirectoryA/W GetDllDirectoryA/W                         (Windows XP SP1)
 *   ntdll     LdrAddDllDirectory LdrRemoveDllDirectory LdrSetDefaultDllDirectories
 *             LdrSetDllDirectory LdrGetDllDirectory
 *
 * An older loader searches one list of folders and knows no other.  The folders
 * and the default given here are kept, and REXCORE, through which a prepared
 * program loads its DLLs, asks for them (RexDllDirs) and finds the file itself
 * (src/core/rexdirs.h); for the DLLs that one imports they are put behind PATH.
 * Python's packages (os.add_dll_directory), Qt and Chromium need the folders,
 * and many programs start with SetDefaultDllDirectories and end when it fails
 * (Process Explorer 17, measured on NT 3.51).
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif
#define K226(P, n) P f = (P)rexl_proc("KERNEL32.DLL", n)
static BOOL no226(DWORD e) { SetLastError(e); return FALSE; }

typedef struct DIR226 { struct DIR226 *next; WCHAR path[1]; } DIR226;
static DIR226 *g_dir226;                                                     /* the last one added first: they are searched in that order */
static WCHAR *g_one226;                                                      /* SetDllDirectory: NULL none, "" without the current folder */
static DWORD g_def226; static CRITICAL_SECTION g_cs226; static LONG g_i226;
#define lock226() (rexl_cs_once(&g_i226, &g_cs226), EnterCriticalSection(&g_cs226))
#define unlock226() LeaveCriticalSection(&g_cs226)
DWORD WINAPI rex_GetFileAttributesW(LPCWSTR p);                              /* shimapi26.c: long names */

/* for REXCORE: the default flags, the folders as "a;b;c" in their order, SetDllDirectory's at the end (one: only that); the number of folders */
REXAPI int WINAPI rex_RexDllDirs(DWORD *def, WCHAR *out, int cap, int one)
{
    DIR226 *d; int n = 0, k = 0, L;
    if (out && cap) out[0] = 0;
    if (def) *def = g_def226;
    if (!g_dir226 && !g_one226) return 0;
    if (!out) return (g_dir226 != NULL) + (g_one226 && *g_one226);
    lock226();
    for (d = one ? NULL : g_dir226; d && out; d = d->next) { L = lstrlenW(d->path); if (k + L + 2 > cap) continue; if (k) out[k++] = ';'; lstrcpyW(out + k, d->path); k += L; n++; }
    if (g_one226 && *g_one226 && out && k + lstrlenW(g_one226) + 2 <= cap) { if (k) out[k++] = ';'; lstrcpyW(out + k, g_one226); n++; }
    unlock226();
    return n;
}
/* the one extra folder Windows XP SP1 - Server 2003 search: the last added, or the one set, or none */
static void host226(void)
{
    typedef BOOL (WINAPI *P)(LPCWSTR); K226(P, "SetDllDirectoryW");
    if (f) f(g_dir226 ? g_dir226->path : g_one226 ? g_one226 : g_def226 ? L"" : NULL);
}
REXAPI PVOID WINAPI rex_AddDllDirectory(LPCWSTR path)
{
    typedef PVOID (WINAPI *P)(LPCWSTR); K226(P, "AddDllDirectory"); DIR226 *d; int n = path ? lstrlenW(path) : 0; DWORD a;
    if (f) return f(path);
    /* a whole path: "C:\dir", "\\server\share"; not "dir", "C:dir", "\dir" (that one the systems take) */
    if (n < 2 || n >= MAX_PATH * 2 || !((path[1] == ':' && (path[2] == '\\' || path[2] == '/')) || path[0] == '\\' || path[0] == '/')) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    a = rex_GetFileAttributesW(path); if (a == 0xFFFFFFFFUL) { SetLastError(ERROR_FILE_NOT_FOUND); return NULL; }
    d = (DIR226 *)HeapAlloc(GetProcessHeap(), 0, sizeof *d + (SIZE_T)n * sizeof(WCHAR)); if (!d) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return NULL; }
    lstrcpyW(d->path, path);
    lock226(); d->next = g_dir226; g_dir226 = d; host226(); unlock226();
    return (PVOID)d;
}
REXAPI BOOL WINAPI rex_RemoveDllDirectory(PVOID cookie)
{
    typedef BOOL (WINAPI *P)(PVOID); K226(P, "RemoveDllDirectory"); DIR226 **p, *d;
    if (f) return f(cookie);
    lock226();
    for (p = &g_dir226; (d = *p) != NULL && d != (DIR226 *)cookie; p = &d->next) ;
    if (d) { *p = d->next; host226(); }
    unlock226();
    if (!d) return no226(ERROR_INVALID_PARAMETER);
    HeapFree(GetProcessHeap(), 0, d);
    return TRUE;
}
REXAPI BOOL WINAPI rex_SetDefaultDllDirectories(DWORD fl)
{
    typedef BOOL (WINAPI *P)(DWORD); K226(P, "SetDefaultDllDirectories");
    if (f) return f(fl);
    if (!fl || (fl & ~0x1E00UL)) return no226(ERROR_INVALID_PARAMETER);      /* (LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR is none of them) */
    lock226(); g_def226 = fl; host226(); unlock226();
    return TRUE;
}
REXAPI BOOL WINAPI rex_SetDllDirectoryW(LPCWSTR d)
{
    typedef BOOL (WINAPI *P)(LPCWSTR); K226(P, "SetDllDirectoryW"); WCHAR *n = NULL, *o; const WCHAR *p;
    if (f) return f(d);
    if (d) {
        for (p = d; *p; p++) if (*p == ';') return no226(ERROR_INVALID_PARAMETER);
        n = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, ((SIZE_T)lstrlenW(d) + 1) * sizeof(WCHAR)); if (!n) return no226(ERROR_NOT_ENOUGH_MEMORY);
        lstrcpyW(n, d);
    }
    lock226(); o = g_one226; g_one226 = n; unlock226();
    if (o) HeapFree(GetProcessHeap(), 0, o);
    return TRUE;
}
REXAPI BOOL WINAPI rex_SetDllDirectoryA(LPCSTR d)
{
    typedef BOOL (WINAPI *P)(LPCSTR); K226(P, "SetDllDirectoryA"); WCHAR *w; int n; BOOL r;
    if (f) return f(d);
    if (!d) return rex_SetDllDirectoryW(NULL);
    n = MultiByteToWideChar(CP_ACP, 0, d, -1, NULL, 0); w = (WCHAR *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, ((SIZE_T)n + 1) * sizeof(WCHAR)); if (!w) return no226(ERROR_NOT_ENOUGH_MEMORY);
    MultiByteToWideChar(CP_ACP, 0, d, -1, w, n); r = rex_SetDllDirectoryW(w); HeapFree(GetProcessHeap(), 0, w);
    return r;
}
/* it fits: its length; it does not: the size it needs */
REXAPI DWORD WINAPI rex_GetDllDirectoryW(DWORD n, LPWSTR buf)
{
    typedef DWORD (WINAPI *P)(DWORD, LPWSTR); K226(P, "GetDllDirectoryW"); DWORD L;
    if (f) return f(n, buf);
    lock226();
    L = g_one226 ? (DWORD)lstrlenW(g_one226) : 0;
    if (buf && n > L) { if (L) memcpy(buf, g_one226, L * sizeof(WCHAR)); buf[L] = 0; } else { L++; if (buf && n) buf[0] = 0; }
    unlock226();
    return L;
}
REXAPI DWORD WINAPI rex_GetDllDirectoryA(DWORD n, LPSTR buf)
{
    typedef DWORD (WINAPI *P)(DWORD, LPSTR); K226(P, "GetDllDirectoryA"); DWORD L;
    if (f) return f(n, buf);
    lock226();
    L = g_one226 && *g_one226 ? (DWORD)WideCharToMultiByte(CP_ACP, 0, g_one226, lstrlenW(g_one226), NULL, 0, NULL, NULL) : 0;
    if (buf && n > L) { if (L) WideCharToMultiByte(CP_ACP, 0, g_one226, lstrlenW(g_one226), buf, (int)L, NULL, NULL); buf[L] = 0; } else { L++; if (buf && n) buf[0] = 0; }
    unlock226();
    return L;
}
/* the loader's own names for them */
typedef struct { USHORT n, max; WCHAR *s; } US226;
static LONG st226(BOOL r) { return r ? 0 : GetLastError() == ERROR_FILE_NOT_FOUND ? (LONG)0xC0000034L : GetLastError() == ERROR_NOT_ENOUGH_MEMORY ? (LONG)0xC0000017L : (LONG)0xC000000DL; }
REXAPI LONG WINAPI rex_LdrAddDllDirectory(const US226 *d, PVOID *cookie) { PVOID c = rex_AddDllDirectory(d ? d->s : NULL); if (c && cookie) *cookie = c; return st226(c != NULL); }
REXAPI LONG WINAPI rex_LdrRemoveDllDirectory(PVOID cookie) { return st226(rex_RemoveDllDirectory(cookie)); }
REXAPI LONG WINAPI rex_LdrSetDefaultDllDirectories(ULONG fl) { return st226(rex_SetDefaultDllDirectories(fl)); }
REXAPI LONG WINAPI rex_LdrSetDllDirectory(const US226 *d) { return st226(rex_SetDllDirectoryW(d && d->s ? d->s : NULL)); }
REXAPI LONG WINAPI rex_LdrGetDllDirectory(US226 *d)
{
    DWORD L;
    if (!d) return (LONG)0xC000000DL;
    L = rex_GetDllDirectoryW(d->max / sizeof(WCHAR), d->s); d->n = (USHORT)(L * sizeof(WCHAR));       /* (too small: what it needs) */
    return L >= d->max / sizeof(WCHAR) ? (LONG)0xC0000023L : 0;
}
