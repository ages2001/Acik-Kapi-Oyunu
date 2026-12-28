/*
 * shimapi440.c - RetroExtender shim, batch 440: compound files newer than the system's OLE32
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   ole32     StgOpenStorage StgOpenStorageOnILockBytes
 *
 * Windows 2000 brought compound files with sectors of 4096 bytes (version 4);
 * the OLE32 of Windows NT 3.5 to 4.0 and of 95, 98 and ME says
 * STG_E_OLDDLL to them.  Packages of Windows Installer are often made so
 * (measured: Java 8's set-up on NT 3.51, "MSI error 1627").  The version is
 * read from the file's beginning (the system's function finds the file locked
 * by another reader before it says that), and only such a file is opened by
 * RXSTG.DLL, the storage part of Wine's OLE32 (tools/mkwine.sh rxstg), whose
 * objects take their memory from the system's OLE32 - so both kinds live in
 * one program.  (Windows NT 3.1 has Wine's OLE32 as a whole.)
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif
#define OLDDLL440 ((HRESULT)0x80030105L)                                       /* STG_E_OLDDLL */
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);

static FARPROC own440(const char *name)
{
    static HMODULE h; static int tried; DWORD e = GetLastError(); FARPROC f;
    if (!tried) {
        typedef HMODULE (WINAPI *ND)(LPCSTR); HMODULE core = GetModuleHandleA("REXCORE.DLL"); ND nd = core ? (ND)GetProcAddress(core, "RexNeedDll") : NULL;
        if (nd) h = nd("RXSTG.DLL");
        rexsh_trace("a compound file too new for this OLE32: RXSTG.DLL", name, (DWORD)(ULONG_PTR)h, 0); tried = 1;
    }
    f = h ? GetProcAddress(h, name) : NULL; SetLastError(e);
    return f;
}
/* the beginning of a compound file of version 4? */
static int v4_440(const BYTE *b) { static const BYTE sig[8] = { 0xD0, 0xCF, 0x11, 0xE0, 0xA1, 0xB1, 0x1A, 0xE1 }; return !memcmp(b, sig, 8) && b[26] == 4 && !b[27]; }
static int file440(LPCWSTR name)
{
    typedef HANDLE (WINAPI *CF)(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE); CF cf = (CF)rexl_proc("KERNEL32.DLL", "CreateFileW");
    BYTE b[32]; DWORD n = 0, e = GetLastError(); HANDLE h; int r = 0;
    if (!name || !cf) return 0;
    h = GetVersion() & 0x80000000UL ? INVALID_HANDLE_VALUE : cf(name, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        char a[MAX_PATH]; if (WideCharToMultiByte(CP_ACP, 0, name, -1, a, MAX_PATH, NULL, NULL)) h = CreateFileA(a, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    }
    if (h != INVALID_HANDLE_VALUE) { r = ReadFile(h, b, sizeof b, &n, NULL) && n == sizeof b && v4_440(b); CloseHandle(h); }
    SetLastError(e);
    return r;
}
REXAPI HRESULT WINAPI rex_StgOpenStorage(LPCWSTR name, void *prio, DWORD mode, void *excl, DWORD res, void **out)
{
    typedef HRESULT (WINAPI *P)(LPCWSTR, void *, DWORD, void *, DWORD, void **); P f = (P)rexl_proc("OLE32.DLL", "StgOpenStorage"), o; HRESULT hr;
    if (!f) return (HRESULT)0x80004001L;
    if (!prio && file440(name) && (o = (P)own440("StgOpenStorage")) != NULL) return o(name, prio, mode, excl, res, out);
    hr = f(name, prio, mode, excl, res, out);
    if (hr == OLDDLL440 && !prio && (o = (P)own440("StgOpenStorage")) != NULL) hr = o(name, prio, mode, excl, res, out);
    return hr;
}
REXAPI HRESULT WINAPI rex_StgOpenStorageOnILockBytes(void *lb, void *prio, DWORD mode, void *excl, DWORD res, void **out)
{
    typedef HRESULT (WINAPI *P)(void *, void *, DWORD, void *, DWORD, void **); P f = (P)rexl_proc("OLE32.DLL", "StgOpenStorageOnILockBytes"), o; HRESULT hr;
    if (!f) return (HRESULT)0x80004001L;
    hr = f(lb, prio, mode, excl, res, out);
    if (hr == OLDDLL440 && !prio && (o = (P)own440("StgOpenStorageOnILockBytes")) != NULL) hr = o(lb, prio, mode, excl, res, out);
    return hr;
}
