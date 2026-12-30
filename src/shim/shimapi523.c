/*
 * shimapi523.c - RetroExtender shim, batch 523: what the Explorer of Windows XP asks for besides
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   gdi32     CreateColorSpaceW, QueryFontAssocStatus, SetLayoutWidth, SetMagicColors
 *   user32    GetCursorFrameInfo, AlignRects, SetSysColorsTemp, DrawMenuBarTemp
 *   advapi32  InstallApplication, CommandLineFromMsiDescriptor, WmiOpenBlock, WmiCloseBlock, WmiReceiveNotificationsW
 *   mpr       WNetGetConnection3W, WNetRestoreConnectionA / W, WNetRestoreConnection2W, WNetGetProviderTypeW, WNetFormatNetworkNameW, Multinet...W
 *   netapi32  I_NetNameValidate
 *   powrprof  EnumPwrSchemes, GetActivePwrScheme, SetActivePwrScheme, ReadGlobalPwrPolicy, WriteGlobalPwrPolicy
 *   batmeter  CreateBatMeter, DestroyBatMeter, UpdateBatMeter, BatMeterCapabilities, PowerCapabilities
 *   cryptui   CryptUIDlgViewSignerInfoW
 *   apphelp   ApphelpCheckShellObject
 *   msrating  RatingEnabledQuery
 *   urlmon    GetMarkOfTheWeb
 *   winsta    WinStationRegisterConsoleNotification, WinStationUnRegisterConsoleNotification, WinStationSetInformationW
 *
 * Where the system has the function it answers.  Else: what needs a part of Windows that is not there (power schemes, WMI, colour
 * spaces, the battery's window) says so and nothing is changed; only what can be worked out is.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif
#define HAS(P, dll, name) P f = (P)rexl_proc(dll, name)
#define NO(r) do { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return r; } while (0)

REXAPI HANDLE WINAPI rex_CreateColorSpaceW(void *lcs) { typedef HANDLE (WINAPI *P)(void *); HAS(P, "GDI32.DLL", "CreateColorSpaceW"); if (f) return f(lcs); NO(NULL); }
REXAPI UINT WINAPI rex_QueryFontAssocStatus(void) { typedef UINT (WINAPI *P)(void); HAS(P, "GDI32.DLL", "QueryFontAssocStatus"); return f ? f() : 0; }          /* no fonts are linked to others */
REXAPI DWORD WINAPI rex_SetLayoutWidth(HDC dc, LONG w, DWORD l) { typedef DWORD (WINAPI *P)(HDC, LONG, DWORD); HAS(P, "GDI32.DLL", "SetLayoutWidth"); if (f) return f(dc, w, l); NO(GDI_ERROR); }
REXAPI BOOL WINAPI rex_SetMagicColors(HDC dc, DWORD c, ULONG i) { typedef BOOL (WINAPI *P)(HDC, DWORD, ULONG); HAS(P, "GDI32.DLL", "SetMagicColors"); if (f) return f(dc, c, i); NO(FALSE); }

/* a cursor's picture number i, how long it stands (1/60 s) and how many there are: a cursor of one picture has itself */
REXAPI HCURSOR WINAPI rex_GetCursorFrameInfo(HCURSOR c, LPCWSTR id, int i, DWORD *rate, int *n)
{
    typedef HCURSOR (WINAPI *P)(HCURSOR, LPCWSTR, int, DWORD *, int *); HAS(P, "USER32.DLL", "GetCursorFrameInfo"); if (f) return f(c, id, i, rate, n);
    if (!c || i) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    if (rate) *rate = 0; if (n) *n = 1;
    return c;
}
REXAPI BOOL WINAPI rex_AlignRects(RECT *r, DWORD n, DWORD first, DWORD fl) { typedef BOOL (WINAPI *P)(RECT *, DWORD, DWORD, DWORD); HAS(P, "USER32.DLL", "AlignRects"); if (f) return f(r, n, first, fl); NO(FALSE); }
REXAPI HANDLE WINAPI rex_SetSysColorsTemp(const COLORREF *c, const HBRUSH *b, UINT_PTR n) { typedef HANDLE (WINAPI *P)(const COLORREF *, const HBRUSH *, UINT_PTR); HAS(P, "USER32.DLL", "SetSysColorsTemp"); if (f) return f(c, b, n); NO(NULL); }
REXAPI DWORD WINAPI rex_DrawMenuBarTemp(HWND h, HDC dc, RECT *r, HMENU m, HFONT t) { typedef DWORD (WINAPI *P)(HWND, HDC, RECT *, HMENU, HFONT); HAS(P, "USER32.DLL", "DrawMenuBarTemp"); if (f) return f(h, dc, r, m, t); NO(0); }

REXAPI DWORD WINAPI rex_InstallApplication(void *d) { typedef DWORD (WINAPI *P)(void *); HAS(P, "ADVAPI32.DLL", "InstallApplication"); return f ? f(d) : ERROR_CALL_NOT_IMPLEMENTED; }
REXAPI DWORD WINAPI rex_CommandLineFromMsiDescriptor(WCHAR *d, WCHAR *out, DWORD *n) { typedef DWORD (WINAPI *P)(WCHAR *, WCHAR *, DWORD *); HAS(P, "ADVAPI32.DLL", "CommandLineFromMsiDescriptor"); return f ? f(d, out, n) : ERROR_CALL_NOT_IMPLEMENTED; }
REXAPI ULONG WINAPI rex_WmiOpenBlock(const GUID *g, ULONG a, HANDLE *h) { typedef ULONG (WINAPI *P)(const GUID *, ULONG, HANDLE *); HAS(P, "ADVAPI32.DLL", "WmiOpenBlock"); if (f) return f(g, a, h); if (h) *h = NULL; return ERROR_CALL_NOT_IMPLEMENTED; }
REXAPI ULONG WINAPI rex_WmiCloseBlock(HANDLE h) { typedef ULONG (WINAPI *P)(HANDLE); HAS(P, "ADVAPI32.DLL", "WmiCloseBlock"); return f ? f(h) : ERROR_INVALID_HANDLE; }
REXAPI ULONG WINAPI rex_WmiReceiveNotificationsW(ULONG n, HANDLE *h, void *cb, ULONG_PTR ctx) { typedef ULONG (WINAPI *P)(ULONG, HANDLE *, void *, ULONG_PTR); HAS(P, "ADVAPI32.DLL", "WmiReceiveNotificationsW"); return f ? f(n, h, cb, ctx) : ERROR_CALL_NOT_IMPLEMENTED; }

/* MPR's, for the shell: is this drive letter a network connection, and does it stand?  (level 1: one DWORD, 1 connected, 2 not) */
DWORD WINAPI rexsh_WNetGetConnectionW(LPCWSTR d, LPWSTR r, DWORD *n) { typedef DWORD (WINAPI *P)(LPCWSTR, LPWSTR, DWORD *); static P f; static int t; if (!t) { f = (P)rexl_proc("MPR.DLL", "WNetGetConnectionW"); t = 1; } return f ? f(d, r, n) : ERROR_NOT_CONNECTED; }
REXAPI DWORD WINAPI rex_WNetGetConnection3W(LPCWSTR local, LPCWSTR prov, DWORD level, void *buf, DWORD *size)
{
    typedef DWORD (WINAPI *P)(LPCWSTR, LPCWSTR, DWORD, void *, DWORD *); static P f; static int t; WCHAR r[MAX_PATH]; DWORD n = MAX_PATH, e;
    if (!t) { f = (P)rexl_proc("MPR.DLL", "WNetGetConnection3W"); t = 1; }
    if (f) return f(local, prov, level, buf, size);
    if (!local || !size) return ERROR_INVALID_PARAMETER; if (level != 1) return ERROR_INVALID_LEVEL;
    e = rexsh_WNetGetConnectionW(local, r, &n); if (e != NO_ERROR && e != ERROR_MORE_DATA && e != ERROR_CONNECTION_UNAVAIL) return e;
    if (*size < 4 || !buf) { *size = 4; return ERROR_MORE_DATA; }
    *(DWORD *)buf = e == ERROR_CONNECTION_UNAVAIL ? 2 : 1; *size = 4;
    return NO_ERROR;
}
/* the characters no name of a share, a computer or a user may have */
REXAPI DWORD WINAPI rex_I_NetNameValidate(LPWSTR server, LPWSTR name, DWORD type, DWORD fl)
{
    typedef DWORD (WINAPI *P)(LPWSTR, LPWSTR, DWORD, DWORD); HAS(P, "NETAPI32.DLL", "I_NetNameValidate"); int i;
    if (f) return f(server, name, type, fl);
    if (!name || !name[0]) return ERROR_INVALID_NAME;
    for (i = 0; name[i]; i++) if (name[i] < 32 || (name[i] < 128 && strchr("\"/\\[]:|<>+=;,?*", (int)name[i]))) return ERROR_INVALID_NAME;
    return i > 80 ? ERROR_INVALID_NAME : NO_ERROR;
}

REXAPI BOOLEAN WINAPI rex_EnumPwrSchemes(void *cb, LPARAM l) { typedef BOOLEAN (WINAPI *P)(void *, LPARAM); HAS(P, "POWRPROF.DLL", "EnumPwrSchemes"); if (f) return f(cb, l); NO(FALSE); }
REXAPI BOOLEAN WINAPI rex_GetActivePwrScheme(UINT *i) { typedef BOOLEAN (WINAPI *P)(UINT *); HAS(P, "POWRPROF.DLL", "GetActivePwrScheme"); if (f) return f(i); NO(FALSE); }
REXAPI BOOLEAN WINAPI rex_SetActivePwrScheme(UINT i, void *g, void *p) { typedef BOOLEAN (WINAPI *P)(UINT, void *, void *); HAS(P, "POWRPROF.DLL", "SetActivePwrScheme"); if (f) return f(i, g, p); NO(FALSE); }
REXAPI BOOLEAN WINAPI rex_ReadGlobalPwrPolicy(void *g) { typedef BOOLEAN (WINAPI *P)(void *); HAS(P, "POWRPROF.DLL", "ReadGlobalPwrPolicy"); if (f) return f(g); NO(FALSE); }
REXAPI BOOLEAN WINAPI rex_WriteGlobalPwrPolicy(void *g) { typedef BOOLEAN (WINAPI *P)(void *); HAS(P, "POWRPROF.DLL", "WriteGlobalPwrPolicy"); if (f) return f(g); NO(FALSE); }

REXAPI HWND WINAPI rex_CreateBatMeter(HWND p, HWND fr, BOOL show, void *st) { typedef HWND (WINAPI *P)(HWND, HWND, BOOL, void *); HAS(P, "BATMETER.DLL", "CreateBatMeter"); if (f) return f(p, fr, show, st); NO(NULL); }
REXAPI BOOL WINAPI rex_DestroyBatMeter(HWND h) { typedef BOOL (WINAPI *P)(HWND); HAS(P, "BATMETER.DLL", "DestroyBatMeter"); if (f) return f(h); NO(FALSE); }
REXAPI BOOL WINAPI rex_UpdateBatMeter(HWND h, BOOL show, BOOL force, void *st) { typedef BOOL (WINAPI *P)(HWND, BOOL, BOOL, void *); HAS(P, "BATMETER.DLL", "UpdateBatMeter"); if (f) return f(h, show, force, st); NO(FALSE); }
REXAPI BOOL WINAPI rex_BatMeterCapabilities(UINT **ids) { typedef BOOL (WINAPI *P)(UINT **); HAS(P, "BATMETER.DLL", "BatMeterCapabilities"); if (f) return f(ids); if (ids) *ids = NULL; NO(FALSE); }
REXAPI BOOL WINAPI rex_PowerCapabilities(void) { typedef BOOL (WINAPI *P)(void); HAS(P, "BATMETER.DLL", "PowerCapabilities"); if (f) return f(); NO(FALSE); }

REXAPI BOOL WINAPI rex_CryptUIDlgViewSignerInfoW(void *p) { typedef BOOL (WINAPI *P)(void *); HAS(P, "CRYPTUI.DLL", "CryptUIDlgViewSignerInfoW"); if (f) return f(p); NO(FALSE); }
REXAPI BOOL WINAPI rex_WinStationRegisterConsoleNotification(HANDLE s, HWND h, DWORD fl) { typedef BOOL (WINAPI *P)(HANDLE, HWND, DWORD); HAS(P, "WINSTA.DLL", "WinStationRegisterConsoleNotification"); if (f) return f(s, h, fl); NO(FALSE); }
REXAPI BOOL WINAPI rex_WinStationUnRegisterConsoleNotification(HANDLE s, HWND h) { typedef BOOL (WINAPI *P)(HANDLE, HWND); HAS(P, "WINSTA.DLL", "WinStationUnRegisterConsoleNotification"); if (f) return f(s, h); NO(FALSE); }
REXAPI BOOL WINAPI rex_WinStationSetInformationW(HANDLE s, ULONG id, ULONG cl, void *b, ULONG n) { typedef BOOL (WINAPI *P)(HANDLE, ULONG, ULONG, void *, ULONG); HAS(P, "WINSTA.DLL", "WinStationSetInformationW"); if (f) return f(s, id, cl, b, n); NO(FALSE); }

/* may this class be loaded into the shell?  Windows XP asks its list of programs known to be bad; here is no such list, so nothing is barred */
REXAPI BOOL WINAPI rex_ApphelpCheckShellObject(const CLSID *c, BOOL shim, ULONGLONG *flags) { typedef BOOL (WINAPI *P)(const CLSID *, BOOL, ULONGLONG *); HAS(P, "APPHELP.DLL", "ApphelpCheckShellObject"); if (f) return f(c, shim, flags); if (flags) *flags = 0; return TRUE; }
REXAPI HRESULT WINAPI rex_RatingEnabledQuery(void) { typedef HRESULT (WINAPI *P)(void); HAS(P, "MSRATING.DLL", "RatingEnabledQuery"); return f ? f() : S_FALSE; }          /* the content advisor is not switched on */
REXAPI HRESULT WINAPI rex_GetMarkOfTheWeb(LPCSTR u, LPCSTR file, DWORD fl, LPSTR *m) { typedef HRESULT (WINAPI *P)(LPCSTR, LPCSTR, DWORD, LPSTR *); HAS(P, "URLMON.DLL", "GetMarkOfTheWeb"); if (f) return f(u, file, fl, m); if (m) *m = NULL; return E_NOTIMPL; }
REXAPI DWORD WINAPI rex_WNetRestoreConnectionA(HWND h, LPCSTR d) { typedef DWORD (WINAPI *P)(HWND, LPCSTR); HAS(P, "MPR.DLL", "WNetRestoreConnectionA"); return f ? f(h, d) : ERROR_NO_NETWORK; }
REXAPI DWORD WINAPI rex_WNetRestoreConnectionW(HWND h, LPCWSTR d) { typedef DWORD (WINAPI *P)(HWND, LPCWSTR); HAS(P, "MPR.DLL", "WNetRestoreConnectionW"); return f ? f(h, d) : ERROR_NO_NETWORK; }
REXAPI DWORD WINAPI rex_WNetRestoreConnection2W(HWND h, LPCWSTR d, DWORD fl, BOOL *re) { typedef DWORD (WINAPI *P)(HWND, LPCWSTR, DWORD, BOOL *); HAS(P, "MPR.DLL", "WNetRestoreConnection2W"); return f ? f(h, d, fl, re) : ERROR_NO_NETWORK; }
REXAPI DWORD WINAPI rex_WNetGetProviderTypeW(LPCWSTR n, DWORD *t) { typedef DWORD (WINAPI *P)(LPCWSTR, DWORD *); HAS(P, "MPR.DLL", "WNetGetProviderTypeW"); return f ? f(n, t) : ERROR_NO_NETWORK; }
REXAPI DWORD WINAPI rex_WNetFormatNetworkNameW(LPCWSTR p, LPCWSTR r, LPWSTR o, DWORD *n, DWORD fl, DWORD ave)
{
    typedef DWORD (WINAPI *P)(LPCWSTR, LPCWSTR, LPWSTR, DWORD *, DWORD, DWORD); HAS(P, "MPR.DLL", "WNetFormatNetworkNameW"); DWORD l;
    if (f) return f(p, r, o, n, fl, ave);
    if (!r || !n) return ERROR_INVALID_PARAMETER;             /* no provider with rules of its own: the name as it is */
    l = (DWORD)lstrlenW(r) + 1; if (!o || *n < l) { *n = l; return ERROR_MORE_DATA; }
    lstrcpyW(o, r); return NO_ERROR;
}
REXAPI DWORD WINAPI rex_MultinetGetConnectionPerformanceW(void *r, void *i) { typedef DWORD (WINAPI *P)(void *, void *); HAS(P, "MPR.DLL", "MultinetGetConnectionPerformanceW"); return f ? f(r, i) : ERROR_NO_NETWORK; }
REXAPI DWORD WINAPI rex_MultinetGetErrorTextW(DWORD e, LPWSTR t, LPWSTR prov) { typedef DWORD (WINAPI *P)(DWORD, LPWSTR, LPWSTR); HAS(P, "MPR.DLL", "MultinetGetErrorTextW"); if (f) return f(e, t, prov); if (t) *t = 0; if (prov) *prov = 0; return ERROR_NO_NETWORK; }

/*
 * rexsh_nofn: what Windows XP's own DLLs get for a function of a DLL which is not here (DelayLoadFailureHook): one that takes its
 * arguments and gives the answer for "failed", as the KERNEL32 of Windows XP has it for the DLLs of Windows.  NULL: not known.
 */
typedef struct { const char *dll, *fn; int ord, args; DWORD ret; } NOFN;
#define F_NI ERROR_CALL_NOT_IMPLEMENTED
static const NOFN nofn[] = {
    { "APPHELP", "ApphelpCheckExe", 0, 4, 1 },                /* no list of bad programs: nothing barred */
    { "DUSER", "InitGadgets", 0, 1, 0 }, { "CREDUI", "CredUIInitControls", 0, 0, 0 }, { "CREDUI", "CredUIParseUserNameW", 0, 5, F_NI },
    { "MSGINA", NULL, 1, 3, F_NI }, { "MSGINA", NULL, 4, 0, 0 }, { "MSGINA", NULL, 9, 1, 0 }, { "MSGINA", NULL, 13, 0, 0 }, { "MSGINA", NULL, 16, 2, 0x80004001UL }, { "MSGINA", NULL, 20, 1, 0 },
    { "EFSADU", "EfsDetail", 0, 2, 0 }, { "VERSION", "VerQueryValueIndexW", 0, 6, 0 },
    { "CSCDLL", NULL, 9, 0, 0 },                              /* offline files: not switched on */
    { "SYSSETUP", "SetupChangeFontSize", 0, 2, F_NI },
};
static BYTE *nothunk; static LONG nolock;
FARPROC rexsh_nofn(const char *dll, const char *fn)
{
    int i, n = sizeof nofn / sizeof nofn[0], ord = ((ULONG_PTR)fn >> 16) ? 0 : (int)(ULONG_PTR)fn, l; BYTE *t; const char *b, *p;
    if (!dll) return NULL;
    for (b = p = dll; *p; p++) if (*p == '\\') b = p + 1;
    for (l = 0; b[l] && b[l] != '.'; l++) ;
    for (i = 0; i < n; i++) if ((int)strlen(nofn[i].dll) == l && !_strnicmp(nofn[i].dll, b, (size_t)l) && (ord ? nofn[i].ord == ord : nofn[i].fn && !strcmp(nofn[i].fn, fn))) break;
    if (i == n) return NULL;
    while (InterlockedExchange(&nolock, 1)) Sleep(0);
    if (!nothunk && (t = (BYTE *)VirtualAlloc(NULL, 4096, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE)) != NULL) {
        int k; for (k = 0; k < n; k++) { t[k * 8] = 0xB8; memcpy(t + k * 8 + 1, &nofn[k].ret, 4); t[k * 8 + 5] = 0xC2; t[k * 8 + 6] = (BYTE)(nofn[k].args * 4); t[k * 8 + 7] = 0; }
        nothunk = t;
    }
    InterlockedExchange(&nolock, 0);
    return nothunk ? (FARPROC)(nothunk + i * 8) : NULL;
}
