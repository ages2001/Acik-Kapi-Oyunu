/*
 * shimapi6.c - RetroExtender missing-API implementations, batch 6
 * by ages2001
 *
 * The Vista / Windows 7 kernel32 surface that current VC++ 2019-2022 runtimes
 * (msvcp140 14.2x+) and current Java 8 builds import, rebuilt on primitives
 * that Windows 2000 and XP already have:
 *
 *   Thread pool (Vista)   shimapi201.c
 *   Synchronisation       CreateEventExW/A, CreateSemaphoreExW, CreateMutexExW,
 *                         InitializeCriticalSectionEx, FlushProcessWriteBuffers
 *   Files                 GetFileInformationByHandleEx, SetFileInformationByHandle
 *                         -> NtQueryInformationFile / NtSetInformationFile
 *                         CreateSymbolicLinkW/A (no symbolic links: fails)
 *   psapi aliases (Win7)  K32EnumProcessModules, K32GetModuleFileNameExA/W, ...
 *                         -> psapi.dll
 *   advapi32 (XP)         SaferiIsExecutableFileType
 *   ncrypt.dll (Vista)    CNG key storage: whole-DLL redirect target; every
 *                         call reports NTE_NOT_SUPPORTED (no CNG providers)
 *
 * All non-core DLLs are resolved at run time.
 */
#define _WIN32_WINNT 0x0600
#define WINVER       0x0600
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#define REXAPI
#ifndef ERROR_NOT_SUPPORTED
#define ERROR_NOT_SUPPORTED 50L
#endif

static FARPROC proc6(const char *dll, const char *fn)
{
    HMODULE m = GetModuleHandleA(dll);
    if (!m) m = LoadLibraryA(dll);
    return m ? GetProcAddress(m, fn) : NULL;
}

/* The thread pool: shimapi201.c */

/* ======================================================================== */
/*  Synchronisation                                                         */
/* ======================================================================== */
LPCWSTR rexsh_objname_w(LPCWSTR n);                   /* shimapi96.c: no "Global\\" before Windows 2000 */
LPCSTR rexsh_objname_a(LPCSTR n);
REXAPI HANDLE WINAPI rex_CreateEventExW(LPSECURITY_ATTRIBUTES sa, LPCWSTR name, DWORD flags, DWORD acc)
{ (void)acc; return CreateEventW(sa, (flags & 1) != 0, (flags & 2) != 0, rexsh_objname_w(name)); }
REXAPI HANDLE WINAPI rex_CreateEventExA(LPSECURITY_ATTRIBUTES sa, LPCSTR name, DWORD flags, DWORD acc)
{ (void)acc; return CreateEventA(sa, (flags & 1) != 0, (flags & 2) != 0, rexsh_objname_a(name)); }
REXAPI HANDLE WINAPI rex_CreateSemaphoreExW(LPSECURITY_ATTRIBUTES sa, LONG init, LONG max,
                                            LPCWSTR name, DWORD flags, DWORD acc)
{ (void)flags; (void)acc; return CreateSemaphoreW(sa, init, max, rexsh_objname_w(name)); }
REXAPI HANDLE WINAPI rex_CreateMutexExW(LPSECURITY_ATTRIBUTES sa, LPCWSTR name, DWORD flags, DWORD acc)
{ (void)acc; return CreateMutexW(sa, (flags & 1) != 0, rexsh_objname_w(name)); }

REXAPI BOOL WINAPI rex_InitializeCriticalSectionEx(CRITICAL_SECTION *cs, DWORD spin, DWORD flags)
{
    typedef BOOL (WINAPI *P)(CRITICAL_SECTION *, DWORD);
    P f = (P)proc6("KERNEL32.DLL", "InitializeCriticalSectionAndSpinCount");
    (void)flags;
    if (f) return f(cs, spin);
    InitializeCriticalSection(cs);
    return TRUE;
}

/* Every processor that runs this process serialises its stores: changing
 * the protection of a touched page makes the kernel shoot down the TLB entry
 * on all of them (an inter-processor interrupt), the classic portable way to
 * get the effect of the Vista call. */
REXAPI void WINAPI rex_FlushProcessWriteBuffers(void)
{
    static volatile LONG *page;
    static CRITICAL_SECTION cs; static LONG init;
    DWORD old;
    if (rexl_cas((long volatile *)&init, 2, 0) == 0) { InitializeCriticalSection(&cs); init = 1; }
    while (init != 1) Sleep(0);
    EnterCriticalSection(&cs);
    if (!page) page = (volatile LONG *)VirtualAlloc(NULL, 4096, MEM_COMMIT, PAGE_READWRITE);
    if (page) {
        VirtualProtect((LPVOID)page, 4096, PAGE_READWRITE, &old);
        InterlockedIncrement((LONG *)page);
        VirtualProtect((LPVOID)page, 4096, PAGE_NOACCESS, &old);
    }
    LeaveCriticalSection(&cs);
}

/* ======================================================================== */
/*  Files                                                                   */
/* ======================================================================== */
typedef struct { LONG Status; ULONG_PTR Information; } REX_IOSB;
typedef LONG (WINAPI *NTQIF)(HANDLE, REX_IOSB *, PVOID, ULONG, int);
typedef LONG (WINAPI *NTQDF)(HANDLE, HANDLE, PVOID, PVOID, REX_IOSB *, PVOID, ULONG, int,
                             BOOLEAN, PVOID, BOOLEAN);
typedef ULONG (WINAPI *RTLERR)(LONG);

static BOOL nt_fail(LONG st)
{
    RTLERR e = (RTLERR)proc6("ntdll.dll", "RtlNtStatusToDosError");
    SetLastError(e ? e(st) : ERROR_GEN_FAILURE);
    return FALSE;
}

/* FILE_INFO_BY_HANDLE_CLASS -> FILE_INFORMATION_CLASS (identical layouts) */
static int map_query(int c)
{
    switch (c) {
    case 0:  return 4;     /* FileBasicInfo         -> FileBasicInformation      */
    case 1:  return 5;     /* FileStandardInfo      -> FileStandardInformation   */
    case 2:  return 9;     /* FileNameInfo          -> FileNameInformation       */
    case 7:  return 22;    /* FileStreamInfo        -> FileStreamInformation     */
    case 8:  return 28;    /* FileCompressionInfo   -> FileCompressionInformation*/
    case 9:  return 35;    /* FileAttributeTagInfo  -> FileAttributeTagInformation */
    default: return -1;
    }
}

void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);   /* shimapi25.c: REX_TRACE=file */
LONG WINAPI rex_NtQueryInformationFile(HANDLE h, void *io, PVOID buf, ULONG len, int cls);
REXAPI BOOL WINAPI rex_GetFileInformationByHandleEx(HANDLE h, int cls, LPVOID buf, DWORD size)
{
    REX_IOSB io; LONG st; int c;
    if (cls == 10 || cls == 11) {          /* FileIdBothDirectory(Restart)Info */
        NTQDF q = (NTQDF)proc6("ntdll.dll", "NtQueryDirectoryFile");
        if (!q) { SetLastError(ERROR_NOT_SUPPORTED); return FALSE; }
        st = q(h, NULL, NULL, NULL, &io, buf, size, 37 /* FileIdBothDirectoryInformation */,
               FALSE, NULL, (BOOLEAN)(cls == 11));
        return st >= 0 ? TRUE : nt_fail(st);
    }
    c = map_query(cls);
    if (c < 0) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    {
        NTQIF q = (NTQIF)proc6("ntdll.dll", "NtQueryInformationFile");
        if (!q) q = (NTQIF)rex_NtQueryInformationFile;    /* Windows 9x: shimapi31.c */
        if (!q) { SetLastError(ERROR_NOT_SUPPORTED); rexsh_trace("GetFileInformationByHandleEx", "no NtQueryInformationFile", (DWORD)cls, size); return FALSE; }
        st = q(h, &io, buf, size, c);
        if (st < 0) rexsh_trace("GetFileInformationByHandleEx", "status", (DWORD)cls, (DWORD)st);
        return st >= 0 ? TRUE : nt_fail(st);
    }
}

REXAPI BOOL WINAPI rex_SetFileInformationByHandle(HANDLE h, int cls, LPVOID buf, DWORD size)
{
    typedef LONG (WINAPI *NTSIF)(HANDLE, REX_IOSB *, PVOID, ULONG, int);
    NTSIF s = (NTSIF)proc6("ntdll.dll", "NtSetInformationFile");
    REX_IOSB io; LONG st; int c;
    if (!s) { SetLastError(ERROR_NOT_SUPPORTED); rexsh_trace("SetFileInformationByHandle", "no NtSetInformationFile", (DWORD)cls, size); return FALSE; }
    switch (cls) {
    case 0: c = 4;  break;     /* FileBasicInfo       -> FileBasicInformation       */
    case 4: c = 13; break;     /* FileDispositionInfo -> FileDispositionInformation */
    case 5: c = 19; break;     /* FileAllocationInfo  -> FileAllocationInformation  */
    case 6: c = 20; break;     /* FileEndOfFileInfo   -> FileEndOfFileInformation   */
    case 3: {                  /* FileRenameInfo: DOS path -> NT path */
        typedef BOOLEAN (WINAPI *DOS2NT)(LPCWSTR, void *, PWSTR *, void *);
        typedef struct { USHORT Length, MaximumLength; PWSTR Buffer; } USTR;
        typedef void (WINAPI *FREEUS)(USTR *);
        DOS2NT d2n = (DOS2NT)proc6("ntdll.dll", "RtlDosPathNameToNtPathName_U");
        FREEUS fus = (FREEUS)proc6("ntdll.dll", "RtlFreeUnicodeString");
        const BYTE *in = (const BYTE *)buf;
        const DWORD off = (DWORD)(2 * sizeof(HANDLE));      /* after Replace+Root */
        DWORD nlen = *(const DWORD *)(in + off);
        WCHAR name[MAX_PATH + 1]; USTR nt; BYTE *ri;
        if (!d2n || nlen / 2 >= MAX_PATH) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
        memcpy(name, in + off + 4, nlen); name[nlen / 2] = 0;
        if (*(HANDLE const *)(in + sizeof(HANDLE)) != NULL || name[0] == '\\' && name[1] == '?') {
            c = 10; break;     /* relative to a root handle or already NT: as is */
        }
        if (!d2n(name, &nt, NULL, NULL)) { SetLastError(ERROR_PATH_NOT_FOUND); return FALSE; }
        ri = (BYTE *)LocalAlloc(LPTR, off + 4 + nt.Length + 2);
        if (!ri) { if (fus) fus(&nt); SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
        memcpy(ri, in, off);
        *(DWORD *)(ri + off) = nt.Length;
        memcpy(ri + off + 4, nt.Buffer, nt.Length);
        st = s(h, &io, ri, off + 4 + nt.Length, 10 /* FileRenameInformation */);
        LocalFree(ri);
        if (fus) fus(&nt);
        return st >= 0 ? TRUE : nt_fail(st);
    }
    default: SetLastError(ERROR_INVALID_PARAMETER); return FALSE;
    }
    st = s(h, &io, buf, size, c);
    return st >= 0 ? TRUE : nt_fail(st);
}

/* no symbolic links before Vista */
REXAPI BOOLEAN WINAPI rex_CreateSymbolicLinkW(LPCWSTR l, LPCWSTR t, DWORD f)
{ (void)l;(void)t;(void)f; SetLastError(ERROR_NOT_SUPPORTED); return FALSE; }
REXAPI BOOLEAN WINAPI rex_CreateSymbolicLinkA(LPCSTR l, LPCSTR t, DWORD f)
{ (void)l;(void)t;(void)f; SetLastError(ERROR_NOT_SUPPORTED); return FALSE; }

/* ======================================================================== */
/*  psapi aliases exported by Windows 7's kernel32                          */
/* ======================================================================== */
/* PSAPI.DLL's function where the system has that DLL (Windows 2000 and
 * later, NT 4.0 with the redistributable); REXSHIM's own otherwise
 * (rexps_*, shimapi29.c). */
BOOL  rexps_enum_processes(DWORD *ids, DWORD cb, DWORD *ret);
BOOL  rexps_enum_modules(HANDLE p, HMODULE *m, DWORD cb, DWORD *need);
DWORD rexps_module_name(HANDLE p, HMODULE m, WCHAR *buf, DWORD n, int base_only);
BOOL  rexps_module_info(HANDLE p, HMODULE m, void *mi, DWORD cb);
BOOL  rexps_memory_info(HANDLE p, DWORD *pmc, DWORD cb);
DWORD rexps_image_name(HANDLE p, WCHAR *buf, DWORD n);
DWORD rexps_mapped_name(HANDLE p, void *addr, WCHAR *buf, DWORD n);
BOOL  rexps_empty_ws(HANDLE p);
/* the ANSI forms of the name functions: through a wide buffer */
static DWORD ps_name_a(DWORD k, const WCHAR *w, LPSTR b, DWORD n)
{
    int r;
    if (!k) return 0;
    if (!b || !n) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return 0; }
    r = WideCharToMultiByte(CP_ACP, 0, w, -1, b, (int)n, NULL, NULL);
    if (!r) { b[n - 1] = 0; return n - 1; }             /* did not fit: cut, as the system cuts */
    return (DWORD)(r - 1);
}
static DWORD ps_modname_a(HANDLE p, HMODULE m, LPSTR b, DWORD n, int base)
{ WCHAR w[MAX_PATH]; return ps_name_a(rexps_module_name(p, m, w, MAX_PATH, base), w, b, n); }
static DWORD ps_mapped_a(HANDLE p, LPVOID a, LPSTR b, DWORD n)
{ WCHAR w[MAX_PATH + 32]; return ps_name_a(rexps_mapped_name(p, a, w, MAX_PATH + 32), w, b, n); }
static DWORD ps_image_a(HANDLE p, LPSTR b, DWORD n)
{ WCHAR w[MAX_PATH + 32]; return ps_name_a(rexps_image_name(p, w, MAX_PATH + 32), w, b, n); }

#define PSAPI_FWD(name, real, ret, params, args, own) \
    REXAPI ret WINAPI rex_##name params \
    { typedef ret (WINAPI *P) params; P f = (P)proc6("PSAPI.DLL", real); \
      if (f) return f args; return own; }
PSAPI_FWD(K32EnumProcessModules, "EnumProcessModules", BOOL,
          (HANDLE p, HMODULE *m, DWORD cb, LPDWORD need), (p, m, cb, need), rexps_enum_modules(p, m, cb, need))
PSAPI_FWD(K32EnumProcesses, "EnumProcesses", BOOL, (DWORD *ids, DWORD cb, LPDWORD ret), (ids, cb, ret),
          rexps_enum_processes(ids, cb, ret))
PSAPI_FWD(K32GetModuleFileNameExA, "GetModuleFileNameExA", DWORD,
          (HANDLE p, HMODULE m, LPSTR b, DWORD n), (p, m, b, n), ps_modname_a(p, m, b, n, 0))
PSAPI_FWD(K32GetModuleFileNameExW, "GetModuleFileNameExW", DWORD,
          (HANDLE p, HMODULE m, LPWSTR b, DWORD n), (p, m, b, n), rexps_module_name(p, m, b, n, 0))
PSAPI_FWD(K32GetModuleBaseNameA, "GetModuleBaseNameA", DWORD,
          (HANDLE p, HMODULE m, LPSTR b, DWORD n), (p, m, b, n), ps_modname_a(p, m, b, n, 1))
PSAPI_FWD(K32GetModuleBaseNameW, "GetModuleBaseNameW", DWORD,
          (HANDLE p, HMODULE m, LPWSTR b, DWORD n), (p, m, b, n), rexps_module_name(p, m, b, n, 1))
PSAPI_FWD(K32GetModuleInformation, "GetModuleInformation", BOOL,
          (HANDLE p, HMODULE m, PVOID i, DWORD cb), (p, m, i, cb), rexps_module_info(p, m, i, cb))
PSAPI_FWD(K32GetProcessMemoryInfo, "GetProcessMemoryInfo", BOOL,
          (HANDLE p, PVOID c, DWORD cb), (p, c, cb), rexps_memory_info(p, (DWORD *)c, cb))
PSAPI_FWD(K32GetMappedFileNameA, "GetMappedFileNameA", DWORD,
          (HANDLE p, LPVOID a, LPSTR b, DWORD n), (p, a, b, n), ps_mapped_a(p, a, b, n))
PSAPI_FWD(K32GetMappedFileNameW, "GetMappedFileNameW", DWORD,
          (HANDLE p, LPVOID a, LPWSTR b, DWORD n), (p, a, b, n), rexps_mapped_name(p, a, b, n))
PSAPI_FWD(K32EmptyWorkingSet, "EmptyWorkingSet", BOOL, (HANDLE p), (p), rexps_empty_ws(p))
PSAPI_FWD(K32GetProcessImageFileNameA, "GetProcessImageFileNameA", DWORD,
          (HANDLE p, LPSTR b, DWORD n), (p, b, n), ps_image_a(p, b, n))
PSAPI_FWD(K32GetProcessImageFileNameW, "GetProcessImageFileNameW", DWORD,
          (HANDLE p, LPWSTR b, DWORD n), (p, b, n), rexps_image_name(p, b, n))
/* the Ex form adds a filter by 32 / 64-bit modules; a process here has one kind */
REXAPI BOOL WINAPI rex_K32EnumProcessModulesEx(HANDLE p, HMODULE *m, DWORD cb, LPDWORD need, DWORD filter)
{
    typedef BOOL (WINAPI *P)(HANDLE, HMODULE *, DWORD, LPDWORD, DWORD);
    P f = (P)proc6("PSAPI.DLL", "EnumProcessModulesEx");
    if (f) return f(p, m, cb, need, filter);
    return rex_K32EnumProcessModules(p, m, cb, need);
}

/* ======================================================================== */
/*  advapi32: SAFER executable-type test (XP)                               */
/* ======================================================================== */
REXAPI BOOL WINAPI rex_SaferiIsExecutableFileType(LPCWSTR path, BOOLEAN scripts)
{
    static const char *const bin[] = { "EXE", "COM", "BAT", "CMD", "PIF", "SCR", "MSI",
                                       "CPL", "DLL", "OCX", "HTA", "LNK", "REG", NULL };
    static const char *const scr[] = { "VBS", "VBE", "JS", "JSE", "WSF", "WSH", NULL };
    const WCHAR *dot = NULL, *p;
    char ext[8]; int i, n = 0;
    if (!path) return FALSE;
    for (p = path; *p; p++) if (*p == '.') dot = p; else if (*p == '\\') dot = NULL;
    if (!dot) return FALSE;
    for (p = dot + 1; *p && n < 7; p++) ext[n++] = (char)((*p >= 'a' && *p <= 'z') ? *p - 32 : *p);
    ext[n] = 0;
    for (i = 0; bin[i]; i++) if (!strcmp(ext, bin[i])) return TRUE;
    if (scripts) for (i = 0; scr[i]; i++) if (!strcmp(ext, scr[i])) return TRUE;
    return FALSE;
}

/* ======================================================================== */
/*  ncrypt.dll (CNG key storage, Vista): no providers on this host          */
/* ======================================================================== */
#define NTE_NOT_SUPPORTED_ ((LONG)0x80090029L)
#define NTE_INVALID_HANDLE_ ((LONG)0x80090026L)
REXAPI LONG WINAPI rex_NCryptOpenStorageProvider(ULONG_PTR *ph, LPCWSTR n, DWORD f)
{ (void)n;(void)f; if (ph) *ph = 0; return NTE_NOT_SUPPORTED_; }
REXAPI LONG WINAPI rex_NCryptOpenKey(ULONG_PTR p, ULONG_PTR *k, LPCWSTR n, DWORD s, DWORD f)
{ (void)p;(void)n;(void)s;(void)f; if (k) *k = 0; return NTE_INVALID_HANDLE_; }
REXAPI LONG WINAPI rex_NCryptFreeObject(ULONG_PTR o) { (void)o; return NTE_INVALID_HANDLE_; }
REXAPI LONG WINAPI rex_NCryptFreeBuffer(PVOID b) { (void)b; return 0; }
REXAPI LONG WINAPI rex_NCryptIsKeyHandle(ULONG_PTR k) { (void)k; return FALSE; }
REXAPI LONG WINAPI rex_NCryptTranslateHandle(ULONG_PTR *p, ULONG_PTR *k, ULONG_PTR l, ULONG_PTR x,
                                             DWORD spec, DWORD f)
{ (void)l;(void)x;(void)spec;(void)f; if (p) *p = 0; if (k) *k = 0; return NTE_NOT_SUPPORTED_; }
#define NCRYPT_NOSUP(name, params, use) \
    REXAPI LONG WINAPI rex_##name params { use; return NTE_INVALID_HANDLE_; }
NCRYPT_NOSUP(NCryptGetProperty, (ULONG_PTR o, LPCWSTR p, PBYTE b, DWORD c, DWORD *r, DWORD f),
             (void)o;(void)p;(void)b;(void)c;(void)f; if (r) *r = 0)
NCRYPT_NOSUP(NCryptSetProperty, (ULONG_PTR o, LPCWSTR p, PBYTE b, DWORD c, DWORD f),
             (void)o;(void)p;(void)b;(void)c;(void)f)
NCRYPT_NOSUP(NCryptExportKey, (ULONG_PTR k, ULONG_PTR e, LPCWSTR t, PVOID pl, PBYTE b, DWORD c, DWORD *r, DWORD f),
             (void)k;(void)e;(void)t;(void)pl;(void)b;(void)c;(void)f; if (r) *r = 0)
NCRYPT_NOSUP(NCryptImportKey, (ULONG_PTR p, ULONG_PTR i, LPCWSTR t, PVOID pl, ULONG_PTR *k, PBYTE b, DWORD c, DWORD f),
             (void)p;(void)i;(void)t;(void)pl;(void)b;(void)c;(void)f; if (k) *k = 0)
NCRYPT_NOSUP(NCryptSignHash, (ULONG_PTR k, PVOID pi, PBYTE h, DWORD hc, PBYTE s, DWORD sc, DWORD *r, DWORD f),
             (void)k;(void)pi;(void)h;(void)hc;(void)s;(void)sc;(void)f; if (r) *r = 0)
NCRYPT_NOSUP(NCryptVerifySignature, (ULONG_PTR k, PVOID pi, PBYTE h, DWORD hc, PBYTE s, DWORD sc, DWORD f),
             (void)k;(void)pi;(void)h;(void)hc;(void)s;(void)sc;(void)f)
NCRYPT_NOSUP(NCryptEncrypt, (ULONG_PTR k, PBYTE i, DWORD ic, PVOID pi, PBYTE o, DWORD oc, DWORD *r, DWORD f),
             (void)k;(void)i;(void)ic;(void)pi;(void)o;(void)oc;(void)f; if (r) *r = 0)
NCRYPT_NOSUP(NCryptDecrypt, (ULONG_PTR k, PBYTE i, DWORD ic, PVOID pi, PBYTE o, DWORD oc, DWORD *r, DWORD f),
             (void)k;(void)i;(void)ic;(void)pi;(void)o;(void)oc;(void)f; if (r) *r = 0)
NCRYPT_NOSUP(NCryptEnumKeys, (ULONG_PTR p, LPCWSTR s, PVOID *k, PVOID *st, DWORD f),
             (void)p;(void)s;(void)st;(void)f; if (k) *k = NULL)
NCRYPT_NOSUP(NCryptDeleteKey, (ULONG_PTR k, DWORD f), (void)k;(void)f)
NCRYPT_NOSUP(NCryptFinalizeKey, (ULONG_PTR k, DWORD f), (void)k;(void)f)
NCRYPT_NOSUP(NCryptCreatePersistedKey, (ULONG_PTR p, ULONG_PTR *k, LPCWSTR a, LPCWSTR n, DWORD s, DWORD f),
             (void)p;(void)a;(void)n;(void)s;(void)f; if (k) *k = 0)
