/*
 * shimhost.h - REXSHIM: "does the host really have this function?"
 * by ages2001
 *
 * Included by every shimapi*.c after its other headers.
 *
 * KERNEL32 of Windows 95 / 98 / ME exports many NT functions only as stubs:
 * "xor eax,eax / mov cl,<arguments> / jmp <common routine>", which sets
 * ERROR_CALL_NOT_IMPLEMENTED and returns (read from the Windows 95 RTM and
 * Windows 98 files: CreateIoCompletionPort, MoveFileExA, LockFileEx,
 * SetHandleInformation and every *W function share such entry points).  A
 * lookup that finds one of these has not found the function: GetProcAddress
 * inside REXSHIM answers NULL for them, so each "use the host's, else our
 * own" decision picks REXSHIM's implementation there.  A *W function that is
 * a stub or missing is REXUNI's there.
 * (rexh_9x_stub() in src/common/rexhost.h is the same test at install time.)
 */
#ifndef SHIMHOST_H
#define SHIMHOST_H

#include <windows.h>

/* shimmain.c: the modules REXSHIM is linked to, without the loader's lock */
HMODULE rexsh_module(LPCSTR n);
FARPROC rexsh_export(HMODULE m, LPCSTR n, int *known);
int rexsh_own_code(const void *p);
#define GetModuleHandleA rexsh_module
static FARPROC rexsh_gpa(HMODULE m, LPCSTR n)
{
    int known; DWORD e = GetLastError(); FARPROC p = rexsh_export(m, n, &known);
    if (!known) { p = (GetProcAddress)(m, n); if (!p) SetLastError(e); }     /* a program sees no error of a question it did not ask (Wine's locale and sync tests: 127) */
    if ((GetVersion() & 0x80000000UL) && ((ULONG_PTR)n >> 16) != 0) {
        const BYTE *c = (const BYTE *)p; int L = lstrlenA(n), stub = p && c[0] == 0x33 && c[1] == 0xC0 && c[2] == 0xB1 && c[4] == 0xE9;
        if (L && n[L - 1] != 'W') { if (stub) return NULL; }
        else if (L && (stub || !p)) {                                /* REXUNI's, as in REXSHIM's own import table (rexwide9.h) */
            HMODULE u = GetModuleHandleA("REXUNI.DLL"); FARPROC q = u && u != m ? (GetProcAddress)(u, n) : NULL;
            if (q) return q;
            SetLastError(e);
        }
    }
    /* SHELL32 of Windows NT 3.5 / 3.51 exports the Windows 95 shell functions
     * as stubs: "push 3 / push 78h / call [SetLastErrorEx]" and a failure
     * value (SHFileOperation, SHGetSpecialFolderLocation, SHGetFileInfo,
     * ShellExecuteEx, Shell_NotifyIcon, ...; measured with SFTEST and by
     * disassembly).  Such an export is not the function. */
    if (p && !(GetVersion() & 0x80000000UL)) {
        const BYTE *c = (const BYTE *)p;
        if (c[0] == 0x6A && c[1] == 0x03 && c[2] == 0x6A && c[3] == 0x78 && c[4] == 0xFF && c[5] == 0x15) return NULL;
    }
    /* REXSHIM's own function: on NT 3.x REXCORE adds REXSHIM's functions to
     * the export tables of the system DLLs (programs that read export tables
     * themselves find them there), so a "does the system have it" lookup can
     * come back to REXSHIM - that is the system not having it */
    return p && rexsh_own_code((const void *)p) ? NULL : p;
}
#define GetProcAddress rexsh_gpa

/* LoadLibraryA inside REXSHIM ("the system's COMCTL32"): a ReactOS DLL put
 * beside the program under its alias (RXCOMCTL.DLL) is the one the program
 * uses, so REXSHIM takes it too; else the system folder's copy - never one
 * found further down the search path.  (NT 3.1 has no COMCTL32: REXSHIM's
 * TrackMouseEvent loaded the unprepared ReactOS COMCTL32.DLL of
 * RetroExtender's own folder and jumped into an unbound import - HxD's
 * Inno Setup, "Access violation at address 000CFB86".) */
static HMODULE rexsh_ll(LPCSTR n)
{
    char al[16], p[MAX_PATH]; int i, k, sep = 0; HMODULE m; UINT sl;
    if (!n || !n[0]) return (LoadLibraryA)(n);
    for (i = 0; n[i]; i++) if (n[i] == '\\' || n[i] == '/' || n[i] == ':') sep = 1;
    if (sep) return (LoadLibraryA)(n);
    for (k = 0; n[k] && n[k] != '.'; k++) ;
    if (k > 0 && !((n[0] == 'r' || n[0] == 'R') && (n[1] == 'x' || n[1] == 'X'))) {
        al[0] = 'R'; al[1] = 'X';
        for (i = 0; i < k && i < 6; i++) { char c = n[i]; al[2 + i] = (char)(c >= 'a' && c <= 'z' ? c - 32 : c); }
        lstrcpyA(al + 2 + i, ".DLL");
        m = GetModuleHandleA(al);
        if (m) return m;
        sl = GetModuleFileNameA(NULL, p, MAX_PATH);
        if (sl > 0 && sl < MAX_PATH) {
            while (sl > 0 && p[sl - 1] != '\\') sl--;
            if (sl + (UINT)lstrlenA(al) < MAX_PATH) {
                lstrcpyA(p + sl, al);
                if (GetFileAttributesA(p) != 0xFFFFFFFFUL && !GetModuleHandleA(n)) return (LoadLibraryA)(p);
            }
        }
    }
    m = GetModuleHandleA(n);
    if (m) return m;
    sl = GetSystemDirectoryA(p, MAX_PATH);
    if (sl > 0 && sl + (UINT)lstrlenA(n) + 6 < MAX_PATH) {
        p[sl] = '\\'; lstrcpyA(p + sl + 1, n);
        if (GetFileAttributesA(p) != 0xFFFFFFFFUL) return (LoadLibraryA)(p);
        if (!n[k]) { lstrcatA(p, ".DLL"); if (GetFileAttributesA(p) != 0xFFFFFFFFUL) return (LoadLibraryA)(p); }
    }
    return (LoadLibraryA)(n);
}
#define LoadLibraryA rexsh_ll


/* SystemParametersInfo: REXSHIM's own queries get the same answers a program
 * gets (shimapi23.c: work area, non-client metrics, ... on hosts that fail
 * them).  shimapi23.c defines REXSH_NO_SPI and reaches the system. */
#ifndef REXSH_NO_SPI
BOOL WINAPI rex_SystemParametersInfoA(UINT, UINT, PVOID, UINT);
BOOL WINAPI rex_SystemParametersInfoW(UINT, UINT, PVOID, UINT);
#define SystemParametersInfoA rex_SystemParametersInfoA
#define SystemParametersInfoW rex_SystemParametersInfoW
#endif

/* Icons whose image REXSHIM keeps in a table (shimapi146.c): the table has to
 * see every icon that comes and goes. */
#ifndef REXSH_NO_ICONS
BOOL WINAPI rex_DestroyIcon(HICON);
HICON WINAPI rex_CopyIcon(HICON);
#define DestroyIcon rex_DestroyIcon
#define CopyIcon rex_CopyIcon
BOOL WINAPI rex_GetIconInfo(HICON, PICONINFO);
#define GetIconInfo rex_GetIconInfo
HICON WINAPI rex_CreateIconIndirect(PICONINFO);
#define CreateIconIndirect rex_CreateIconIndirect
#endif

/* Device-syntax paths ("\\?\C:\..."): Windows NT 3.x takes them for network
 * names (shimapi26.c).  REXSHIM's own calls of the path-taking functions go
 * through the wrappers that remove the prefix there, so every batch accepts
 * such a path whatever it does with it.  shimapi26.c itself defines
 * REXSH_NO_DEVPATH and reaches the system's functions. */
const WCHAR *rexsh_devpath(const WCHAR *in, WCHAR *buf, int cap);
const char *rexsh_devpath_a(const char *in, char *buf, int cap);
#ifndef REXSH_NO_DEVPATH
HANDLE WINAPI rex_CreateFileW(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
HANDLE WINAPI rex_CreateFileA(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
BOOL WINAPI rex_CreateDirectoryW(LPCWSTR, LPSECURITY_ATTRIBUTES);
BOOL WINAPI rex_CreateDirectoryA(LPCSTR, LPSECURITY_ATTRIBUTES);
BOOL WINAPI rex_CreateDirectoryExW(LPCWSTR, LPCWSTR, LPSECURITY_ATTRIBUTES);
BOOL WINAPI rex_RemoveDirectoryW(LPCWSTR);
BOOL WINAPI rex_RemoveDirectoryA(LPCSTR);
BOOL WINAPI rex_DeleteFileW(LPCWSTR);
BOOL WINAPI rex_DeleteFileA(LPCSTR);
DWORD WINAPI rex_GetFileAttributesW(LPCWSTR);
DWORD WINAPI rex_GetFileAttributesA(LPCSTR);
BOOL WINAPI rex_SetFileAttributesW(LPCWSTR, DWORD);
BOOL WINAPI rex_SetFileAttributesA(LPCSTR, DWORD);
HANDLE WINAPI rex_FindFirstFileW(LPCWSTR, LPWIN32_FIND_DATAW);
HANDLE WINAPI rex_FindFirstFileA(LPCSTR, LPWIN32_FIND_DATAA);
BOOL WINAPI rex_MoveFileW(LPCWSTR, LPCWSTR);
BOOL WINAPI rex_MoveFileA(LPCSTR, LPCSTR);
BOOL WINAPI rex_MoveFileExW(LPCWSTR, LPCWSTR, DWORD);
BOOL WINAPI rex_MoveFileExA(LPCSTR, LPCSTR, DWORD);
BOOL WINAPI rex_CopyFileW(LPCWSTR, LPCWSTR, BOOL);
BOOL WINAPI rex_CopyFileA(LPCSTR, LPCSTR, BOOL);
DWORD WINAPI rex_GetFullPathNameW(LPCWSTR, DWORD, LPWSTR, LPWSTR *);
BOOL WINAPI rex_GetDiskFreeSpaceW(LPCWSTR, LPDWORD, LPDWORD, LPDWORD, LPDWORD);
BOOL WINAPI rex_GetVolumeInformationW(LPCWSTR, LPWSTR, DWORD, LPDWORD, LPDWORD, LPDWORD, LPWSTR, DWORD);
UINT WINAPI rex_GetDriveTypeW(LPCWSTR);
BOOL WINAPI rex_SetCurrentDirectoryW(LPCWSTR);
UINT WINAPI rex_GetTempFileNameW(LPCWSTR, LPCWSTR, UINT, LPWSTR);
#define CreateFileW rex_CreateFileW
#define CreateFileA rex_CreateFileA
#define CreateDirectoryW rex_CreateDirectoryW
#define CreateDirectoryA rex_CreateDirectoryA
#define CreateDirectoryExW rex_CreateDirectoryExW
#define RemoveDirectoryW rex_RemoveDirectoryW
#define RemoveDirectoryA rex_RemoveDirectoryA
#define DeleteFileW rex_DeleteFileW
#define DeleteFileA rex_DeleteFileA
#define GetFileAttributesW rex_GetFileAttributesW
#define GetFileAttributesA rex_GetFileAttributesA
#define SetFileAttributesW rex_SetFileAttributesW
#define SetFileAttributesA rex_SetFileAttributesA
#define FindFirstFileW rex_FindFirstFileW
#define FindFirstFileA rex_FindFirstFileA
#define MoveFileW rex_MoveFileW
#define MoveFileA rex_MoveFileA
#define MoveFileExW rex_MoveFileExW
#define MoveFileExA rex_MoveFileExA
#define CopyFileW rex_CopyFileW
#define CopyFileA rex_CopyFileA
#define GetFullPathNameW rex_GetFullPathNameW
#define GetDiskFreeSpaceW rex_GetDiskFreeSpaceW
#define GetVolumeInformationW rex_GetVolumeInformationW
#define GetDriveTypeW rex_GetDriveTypeW
#define SetCurrentDirectoryW rex_SetCurrentDirectoryW
#define GetTempFileNameW rex_GetTempFileNameW
#endif

/* REXSHIM's own per-window values (shimapi91.c): never window properties,
 * whose string atoms collide with programs' global atoms on NT 3.1 */
HANDLE rexsh_prop_get(HWND h, LPCSTR k);
BOOL rexsh_prop_set(HWND h, LPCSTR k, HANDLE v);
HANDLE rexsh_prop_remove(HWND h, LPCSTR k);
#ifndef REX_PROP_IMPL
#undef GetPropA
#undef SetPropA
#undef RemovePropA
#define GetPropA rexsh_prop_get
#define SetPropA rexsh_prop_set
#define RemovePropA rexsh_prop_remove
#endif

#endif
