/*
 * rnmain.c - REXNET.DLL: entry point, trace, and what ties the modules together
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * REXNET.DLL is the Internet and certificate side of Windows for systems
 * that have none (Windows NT 3.x, Windows 95 and NT 4.0 without Internet
 * Explorer): WININET, WINHTTP, URLMON, CRYPT32, CRYPTNET, CRYPTUI, WINTRUST,
 * SECUR32 / SCHANNEL (SSPI), BCRYPT and the CryptoAPI of ADVAPI32 in one
 * file - Wine's implementations (LGPL) on mbed TLS.  REXSHIM loads it when a
 * program first calls one of its functions (src/shim/shimnet.c).
 */
#include "ntstatus.h"
#define WIN32_NO_STATUS
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <windef.h>
#include <winbase.h>
#include <winuser.h>
#include <winreg.h>
#include <winternl.h>
#define COBJMACROS
#include <objbase.h>
#include <wincrypt.h>
#include "wine/debug.h"

HINSTANCE rn_instance;
int rn_dbg_level;

/* ---- trace: REX_TRACE's file, a line like REXCORE's and REXSHIM's ---------- */
static char g_file[MAX_PATH];
int vsnprintf(char *b, size_t n, const char *f, va_list ap);
int rn_dbg_printf(int cls, const char *chan, const char *func, const char *fmt, ...)
{
    static const char *const C[] = { "", "warn ", "fixme ", "err " };
    char b[1200]; va_list ap; int n; HANDLE h; DWORD w, e = GetLastError();
    if (!g_file[0]) return 0;
    n = snprintf(b, sizeof b, "[%lu pid %lu] REXNET %s%s:%s ", GetTickCount(), GetCurrentProcessId(), C[cls & 3], chan, func);
    va_start(ap, fmt); n += vsnprintf(b + n, sizeof b - n - 2, fmt, ap); va_end(ap);
    if (n > (int)sizeof b - 3) n = sizeof b - 3;
    while (n > 0 && (b[n - 1] == '\n' || b[n - 1] == '\r')) n--;
    b[n++] = '\r'; b[n++] = '\n';
    h = CreateFileA(g_file, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h != INVALID_HANDLE_VALUE) { SetFilePointer(h, 0, NULL, FILE_END); WriteFile(h, b, n, &w, NULL); CloseHandle(h); }
    SetLastError(e);
    return n;
}
static char *ring(void) { static char b[16][300]; static LONG i; return b[(ULONG)InterlockedIncrement(&i) & 15]; }
const char *rn_dbg_sprintf(const char *f, ...) { char *b = ring(); va_list ap; va_start(ap, f); vsnprintf(b, 300, f, ap); va_end(ap); return b; }
const char *rn_dbgstr_an(const char *s, int n)
{
    char *b, *o;
    if (!s) return "(null)";
    if (IsBadReadPtr(s, 1)) return "(bad)";
    b = o = ring(); *o++ = '"';
    for (; (n < 0 ? *s : n > 0) && o < b + 290; s++, n--) *o++ = *s >= 32 ? *s : '.';
    *o++ = '"'; *o = 0;
    return b;
}
const char *rn_dbgstr_wn(const WCHAR *s, int n)
{
    char *b, *o;
    if (!s) return "(null)";
    if (!((ULONG_PTR)s >> 16)) return rn_dbg_sprintf("#%04x", (unsigned)(ULONG_PTR)s);
    if (IsBadReadPtr(s, 2)) return "(bad)";
    b = o = ring(); *o++ = 'L'; *o++ = '"';
    for (; (n < 0 ? *s : n > 0) && o < b + 290; s++, n--) *o++ = *s >= 32 && *s < 127 ? (char)*s : *s < 32 ? '.' : '?';
    *o++ = '"'; *o = 0;
    return b;
}
const char *rn_dbgstr_guid(const GUID *g)
{
    if (!g) return "(null)";
    return rn_dbg_sprintf("{%08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x}", g->Data1, g->Data2, g->Data3, g->Data4[0], g->Data4[1],
                          g->Data4[2], g->Data4[3], g->Data4[4], g->Data4[5], g->Data4[6], g->Data4[7]);
}

/* ---- "LoadLibrary" of a DLL that is part of this one -------------------------- */
#undef LoadLibraryW
HMODULE WINAPI rn_LoadLibraryW(const WCHAR *name)
{
    static const WCHAR *const OURS[] = { L"wininet", L"winhttp", L"urlmon", L"crypt32", L"cryptnet", L"cryptui", L"wintrust", L"softpub" /* the trust providers in the registry of Windows 98 and later: Wine has them in WINTRUST */, L"secur32", L"schannel", L"rsaenh", L"bcrypt" };
    const WCHAR *b = name, *p; WCHAR self[MAX_PATH]; unsigned i; int n;
    for (p = name; *p; p++) if (*p == '\\' || *p == '/' || *p == ':') b = p + 1;
    n = lstrlenW(b);
    if (n > 4 && !lstrcmpiW(b + n - 4, L".dll")) n -= 4;
    for (i = 0; i < sizeof OURS / sizeof OURS[0]; i++)
        if (lstrlenW(OURS[i]) == n && !_wcsnicmp(OURS[i], b, n) && GetModuleFileNameW(rn_instance, self, MAX_PATH)) return LoadLibraryW(self);
    return LoadLibraryW(name);
}

/* A function of one of them.  Windows 98, ME, NT 4.0 and 2000 have WINTRUST's
 * decoders in the registry by their old names ("OssX509SpcIndirectData-
 * ContentDecode"); they are the same functions, and Wine has the later names. */
#undef GetProcAddress
FARPROC WINAPI rn_GetProcAddress(HMODULE m, LPCSTR name)
{
    FARPROC f = GetProcAddress(m, name); char n[80];
    if (f || m != (HMODULE)rn_instance || ((ULONG_PTR)name >> 16) == 0 || strncmp(name, "OssX509", 7) || strlen(name) >= sizeof n) return f;
    strcpy(n, "WVTAsn1"); strcat(n, name + 7);
    return GetProcAddress(m, n);
}

/* ---- parts of Windows the modules ask for that are not here --------------------- */
/* proxy auto-configuration scripts (jsproxy.dll): no script engine */
#ifndef _WIN64                                  /* (64 bits: names say nothing of the arguments; wininet's own of this name refuses, too) */
BOOL WINAPI InternetInitializeAutoProxyDll(DWORD v, LPSTR file, LPSTR mime, void *cb, void *buf) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
#endif
BOOL WINAPI InternetDeInitializeAutoProxyDll(LPSTR mime, DWORD res) { return TRUE; }
BOOL WINAPI InternetGetProxyInfo(LPCSTR url, DWORD urllen, LPSTR host, DWORD hostlen, LPSTR *proxy, LPDWORD proxylen) { SetLastError(ERROR_CAN_NOT_COMPLETE); return FALSE; }
/* ActiveX installation from cabinets (advpack.dll) */
HRESULT WINAPI ExtractFilesW(LPCWSTR cab, LPCWSTR dir, DWORD fl, LPCWSTR list, LPVOID rsv, DWORD rsv2) { return E_NOTIMPL; }
HRESULT WINAPI RunSetupCommandW(HWND h, LPCWSTR cmd, LPCWSTR sec, LPCWSTR dir, LPCWSTR title, HANDLE *exe, DWORD fl, LPVOID rsv) { return E_NOTIMPL; }
/* urlmon's marshalling (its proxy/stub classes): objects stay in their process */
HINSTANCE hProxyDll;
BOOL WINAPI URLMON_DllMain(HINSTANCE h, DWORD why, LPVOID r) { hProxyDll = h; return TRUE; }
HRESULT WINAPI URLMON_DllGetClassObject(REFCLSID c, REFIID i, void **o) { *o = NULL; return CLASS_E_CLASSNOTAVAILABLE; }
HRESULT WINAPI URLMON_DllRegisterServer(void) { return S_OK; }
HRESULT WINAPI URLMON_DllUnregisterServer(void) { return S_OK; }

/* the "save this password" box of wininet's log-on dialogs (MPR's password
 * cache of Windows 95): kept per user, protected with CryptProtectData */
#define PWKEY "Software\\RetroExtender\\Passwords"
static void hexname(const char *res, WORD n, char *o) { static const char H[] = "0123456789abcdef"; int k; for (k = 0; k < n && k < 120; k++) { *o++ = H[(BYTE)res[k] >> 4]; *o++ = H[res[k] & 15]; } *o = 0; }
DWORD WINAPI WNetCachePassword(LPSTR res, WORD rn, LPSTR pw, WORD pn, BYTE type, WORD fl)
{
    DATA_BLOB in, out; char nm[260]; HKEY k; DWORD r = ERROR_NOT_SUPPORTED;
    in.cbData = pn; in.pbData = (BYTE *)pw; hexname(res, rn, nm);
    if (!CryptProtectData(&in, NULL, NULL, NULL, NULL, CRYPTPROTECT_UI_FORBIDDEN, &out)) return r;
    if (!RegCreateKeyExA(HKEY_CURRENT_USER, PWKEY, 0, NULL, 0, KEY_ALL_ACCESS, NULL, &k, NULL)) { r = RegSetValueExA(k, nm, 0, REG_BINARY, out.pbData, out.cbData); RegCloseKey(k); }
    LocalFree(out.pbData);
    return r;
}
DWORD WINAPI WNetGetCachedPassword(LPSTR res, WORD rn, LPSTR pw, LPWORD pn, BYTE type)
{
    DATA_BLOB in, out; char nm[260]; BYTE b[1024]; HKEY k; DWORD n = sizeof b, r = ERROR_NOT_FOUND;
    hexname(res, rn, nm);
    if (RegOpenKeyExA(HKEY_CURRENT_USER, PWKEY, 0, KEY_READ, &k)) return r;
    if (!RegQueryValueExA(k, nm, NULL, NULL, b, &n)) {
        in.cbData = n; in.pbData = b;
        if (CryptUnprotectData(&in, NULL, NULL, NULL, NULL, CRYPTPROTECT_UI_FORBIDDEN, &out)) {
            if (out.cbData <= *pn) { memcpy(pw, out.pbData, out.cbData); *pn = (WORD)out.cbData; r = 0; } else { *pn = (WORD)out.cbData; r = ERROR_MORE_DATA; }
            memset(out.pbData, 0, out.cbData); LocalFree(out.pbData);
        }
    }
    RegCloseKey(k);
    return r;
}

/* ---- COM classes: REXSHIM's CoCreateInstance asks here ---------------------------- */
HRESULT WINAPI urlmon_DllGetClassObject(REFCLSID, REFIID, void **);
HRESULT WINAPI RexNetGetClassObject(REFCLSID c, REFIID i, void **o) { return urlmon_DllGetClassObject(c, i, o); }

/* ---- entry point -------------------------------------------------------------------- */
#define MODULES X(rsaenh) X(bcrypt) X(crypt32) X(secur32) X(wininet) X(winhttp) X(urlmon) X(cryptui)
#define X(m) BOOL WINAPI m##_DllMain(HINSTANCE, DWORD, LPVOID);
MODULES
#undef X
#define X(m) m##_DllMain,
static BOOL (WINAPI *const g_main[])(HINSTANCE, DWORD, LPVOID) = { MODULES };
#undef X
#define NMOD (int)(sizeof g_main / sizeof g_main[0])

BOOL WINAPI DllMainCRTStartup(HINSTANCE inst, DWORD why, LPVOID r)
{
    int i; BOOL ok = TRUE;
    if (why == DLL_PROCESS_ATTACH) {
        char t[8];
        rn_instance = inst;
        if (GetEnvironmentVariableA("REX_TRACE", g_file, sizeof g_file) - 1 < sizeof g_file - 1)
            rn_dbg_level = GetEnvironmentVariableA("REX_NETTRACE", t, sizeof t) ? 2 : 1;
        else g_file[0] = 0;
        for (i = 0; i < NMOD; i++)
            if (!g_main[i](inst, why, r)) { rn_dbg_printf(3, "main", "attach", "module %d failed\n", i); ok = FALSE; break; }
#ifdef _WIN64
        { static BYTE w[600]; extern int WINAPI WSAStartup(WORD, void *); WSAStartup(0x202, w); }      /* names are looked up with it; for 32-bit programs REXSHIM starts Winsock (shimapi182.c) */
#endif
        return ok;
    }
    for (i = NMOD - 1; i >= 0; i--) g_main[i](inst, why, r);
    return TRUE;
}
