/*
 * shimapi445.c - RetroExtender shim, batch 445: what a shell asks of the system
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   user32  SetShellWindow, SetShellWindowEx, GetShellWindow, Set- and GetProgmanWindow, Set- and GetTaskmanWindow,
 *           DrawCaptionTempA / W, PrivateExtractIconExA / W
 *   mpr     WNetUseConnectionA / W
 *
 * The windows a shell reports are kept for all programs in a section the shell's own process holds: with the process they are
 * gone.  Without such a shell the Program Manager is the shell's window, as before.
 */
#define REXAPI
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
int WINAPI rex_GetSystemMetrics(int i);                       /* shimapi19.c: NT 3.1 reads past its table */

HBRUSH WINAPI rex_GetSysColorBrush(int i);
int WINAPI rex_DrawTextW(HDC dc, LPCWSTR s, int n, LPRECT r, UINT f);
BOOL WINAPI rex_DrawIconEx(HDC dc, int x, int y, HICON ic, int cx, int cy, UINT step, HBRUSH br, UINT fl);
UINT WINAPI rex_PrivateExtractIconsW(LPCWSTR file, int idx, int cx, int cy, HICON *out, UINT *ids, UINT n, UINT fl);

static FARPROC sys445(const char *d, const char *n) { return rexl_proc(d, n); }
/* ---- the windows of the shell ------------------------------------------------- */
typedef struct { DWORD magic; DWORD w[4]; LONG work[4]; } SH445;                    /* the shell, its list, "Progman", "Taskman" */
#define MAG445 0x4C485352UL
static const char name445[] = "RetroExtenderShellWindows";
static HANDLE own445; static SH445 *map445;
static HWND get445(int i)
{
    HANDLE m; SH445 *s; HWND h = NULL;
    if (map445) h = (HWND)(ULONG_PTR)map445->w[i];
    else if ((m = OpenFileMappingA(FILE_MAP_READ, FALSE, name445)) != NULL) {
        s = (SH445 *)MapViewOfFile(m, FILE_MAP_READ, 0, 0, 0);
        if (s) { if (s->magic == MAG445) h = (HWND)(ULONG_PTR)s->w[i]; UnmapViewOfFile(s); }
        CloseHandle(m);
    }
    return h && IsWindow(h) ? h : NULL;
}
static int hold445(void)                                                 /* this process holds the section */
{
    if (map445) return 1;
    own445 = CreateFileMappingA((HANDLE)(LONG_PTR)-1, NULL, PAGE_READWRITE, 0, sizeof(SH445), name445);
    map445 = own445 ? (SH445 *)MapViewOfFile(own445, FILE_MAP_WRITE, 0, 0, 0) : NULL;
    if (!map445) { if (own445) CloseHandle(own445); own445 = NULL; return 0; }
    map445->magic = MAG445;
    return 1;
}
/* the work area: what a shell's taskbar leaves of the screen (SPI_SETWORKAREA; NT 3.x has none).  get: 0 - the whole screen */
int rexsh_work_set(const RECT *r) { if (!r || !hold445()) return 0; map445->work[0] = r->left; map445->work[1] = r->top; map445->work[2] = r->right; map445->work[3] = r->bottom; return 1; }
int rexsh_work_get(RECT *r)
{
    HANDLE m; SH445 *s = map445, *t = NULL;
    if (!s && (m = OpenFileMappingA(FILE_MAP_READ, FALSE, name445)) != NULL) { s = t = (SH445 *)MapViewOfFile(m, FILE_MAP_READ, 0, 0, 0); CloseHandle(m); }
    if (s && s->magic == MAG445 && s->work[2] > s->work[0] && s->work[3] > s->work[1] && (IsWindow((HWND)(ULONG_PTR)s->w[0]) || s == map445)) SetRect(r, s->work[0], s->work[1], s->work[2], s->work[3]); else s = NULL;
    if (t) UnmapViewOfFile(t);
    return s != NULL;
}
static BOOL set445(int i, HWND h)
{
    HWND was = get445(i); DWORD pid = 0;
    if (h && (!IsWindow(h) || (was && was != h))) return FALSE;              /* there is one already */
    if (h) { GetWindowThreadProcessId(h, &pid); if (pid != GetCurrentProcessId()) { SetLastError(ERROR_ACCESS_DENIED); return FALSE; } }
    if (!map445 && !h) return TRUE;
    if (!hold445()) return FALSE;
    map445->w[i] = (DWORD)(ULONG_PTR)h;
    return TRUE;
}
REXAPI BOOL WINAPI rex_SetShellWindowEx(HWND shell, HWND list)
{
    typedef BOOL (WINAPI *P)(HWND, HWND); P f = (P)sys445("USER32.DLL", "SetShellWindowEx");
    if (f) return f(shell, list);
    if (!shell || !set445(0, shell)) return FALSE;
    set445(1, list ? list : shell); SetWindowPos(shell, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    return TRUE;
}
REXAPI BOOL WINAPI rex_SetShellWindow(HWND h) { typedef BOOL (WINAPI *P)(HWND); P f = (P)sys445("USER32.DLL", "SetShellWindow"); return f ? f(h) : rex_SetShellWindowEx(h, h); }
/* is this program a shell itself?  It imports SetShellWindow or SetShellWindowEx.  Windows NT 4.0's Explorer asks for the shell's
 * window first; told of the Program Manager it left the work to that one and ended */
static int shell445(void)
{
    static int is = -1; BYTE *b = (BYTE *)GetModuleHandleA(NULL); IMAGE_NT_HEADERS *nt; IMAGE_IMPORT_DESCRIPTOR *d; DWORD rva, size, k; ULONG_PTR *t;
    if (is >= 0) return is;
    { char f[MAX_PATH]; DWORD n = GetModuleFileNameA(NULL, f, MAX_PATH); if (n > 13 && n < MAX_PATH && !lstrcmpiA(f + n - 13, "\\EXPLORER.EXE")) return is = 1; }        /* (Windows 2000's: SHELL32 and BROWSEUI make its desktop) */
    is = 0; nt = (IMAGE_NT_HEADERS *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew); size = nt->OptionalHeader.SizeOfImage;
    rva = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress;
    if (!rva || rva >= size || IsBadReadPtr(b + rva, sizeof *d)) return 0;
    for (d = (IMAGE_IMPORT_DESCRIPTOR *)(b + rva); d->Name && !is; d++) {
        k = *(DWORD *)d;                                                 /* OriginalFirstThunk */
        if (!k || k >= size) continue;
        for (t = (ULONG_PTR *)(b + k); *t && !is; t++)
            if (*t < size - 24 && !IsBadReadPtr(b + *t + 2, 17) && !memcmp(b + *t + 2, "SetShellWindow", 14)) is = 1;
    }
    return is;
}
REXAPI HWND WINAPI rexp_GetShellWindow(void)
{
    typedef HWND (WINAPI *P)(void); P f = (P)sys445("USER32.DLL", "GetShellWindow"); HWND h;
    if (f) return f();
    h = get445(0); return h || shell445() ? h : FindWindowA("Progman", NULL);
}
#define ONE445(set, get, i) \
REXAPI BOOL WINAPI rex_##set(HWND h) { typedef BOOL (WINAPI *P)(HWND); P f = (P)sys445("USER32.DLL", #set); return f ? f(h) : set445(i, h); } \
REXAPI HWND WINAPI rex_##get(void) { typedef HWND (WINAPI *P)(void); P f = (P)sys445("USER32.DLL", #get); return f ? f() : get445(i); }
ONE445(SetProgmanWindow, GetProgmanWindow, 2)
ONE445(SetTaskmanWindow, GetTaskmanWindow, 3)

/* [boot] shell of SYSTEM.INI: since Windows NT 3.5 this is the registry's Winlogon\\Shell (IniFileMapping), on NT 3.1 the line for
 * 16-bit programs.  A shell reads it to learn whether it is this user's shell (Explorer).  -1: not asked for that */
int rexsh_ini_shell(LPCWSTR sec, LPCWSTR key, LPCWSTR file, LPWSTR out, DWORD size)
{
    DWORD v = GetVersion(), n, t; HKEY k; LONG e; LPCWSTR b = file; WCHAR w[512];
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3 || HIBYTE(LOWORD(v)) >= 50 || !sec || !key || !file || !out || !size) return -1;
    for (; *file; file++) if (*file == '\\' || *file == '/') b = file + 1;
    if (lstrcmpiW(key, L"shell") || lstrcmpiW(sec, L"boot") || lstrcmpiW(b, L"system.ini")) return -1;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Winlogon", 0, KEY_READ, &k) != ERROR_SUCCESS) return -1;
    n = sizeof w - 2; e = RegQueryValueExW(k, L"Shell", NULL, &t, (BYTE *)w, &n); RegCloseKey(k);
    if (e != ERROR_SUCCESS || t != REG_SZ) return -1;
    w[n / 2] = 0; for (n = 0; w[n] && n + 1 < size; n++) out[n] = w[n];
    out[n] = 0;
    return (int)n;
}

/* ---- a caption that is no window's --------------------------------------------- */
REXAPI BOOL WINAPI rex_DrawCaptionTempW(HWND h, HDC dc, const RECT *r, HFONT font, HICON ic, LPCWSTR text, UINT fl)
{
    typedef BOOL (WINAPI *P)(HWND, HDC, const RECT *, HFONT, HICON, LPCWSTR, UINT); P f = (P)sys445("USER32.DLL", "DrawCaptionTempW");
    RECT t; WCHAR s[256]; int act = fl & 1 /* DC_ACTIVE */, btn = fl & 0x10 /* DC_INBUTTON */, k, om, whole = 1; COLORREF oc; HFONT of; HBRUSH br;
    if (f && !(GetVersion() & 0x80000000UL)) return f(h, dc, r, font, ic, text, fl);
    if (!r || !dc) return FALSE;
    t = *r; br = rex_GetSysColorBrush(btn ? COLOR_BTNFACE : act ? COLOR_ACTIVECAPTION : COLOR_INACTIVECAPTION);
    FillRect(dc, &t, br);
    if (fl & 4 /* DC_ICON */) {
        k = rex_GetSystemMetrics(49 /* SM_CXSMICON */); if (k < 8) k = 16;
        if (k > t.bottom - t.top) k = t.bottom - t.top;
        if (!ic && h) { ic = (HICON)SendMessageA(h, 0x7F /* WM_GETICON */, 0, 0); if (!ic) ic = (HICON)GetClassLongPtrA(h, GCLP_HICON); }
        if (ic && k > 0) { rex_DrawIconEx(dc, t.left + 2, t.top + (t.bottom - t.top - k) / 2, ic, k, k, 0, NULL, 3); t.left += k + 2; }
    }
    if (fl & 8 /* DC_TEXT */) {
        if (!text) { s[0] = 0; if (h) GetWindowTextW(h, s, 256); text = s; }
        om = SetBkMode(dc, TRANSPARENT); oc = SetTextColor(dc, GetSysColor(btn ? COLOR_BTNTEXT : act ? COLOR_CAPTIONTEXT : COLOR_INACTIVECAPTIONTEXT));
        of = (HFONT)SelectObject(dc, font ? font : (HFONT)GetStockObject(SYSTEM_FONT)); t.left += 2;
        { RECT m; SetRectEmpty(&m); rex_DrawTextW(dc, text, -1, &m, DT_SINGLELINE | DT_NOPREFIX | DT_CALCRECT); whole = m.right <= t.right - t.left; }
        rex_DrawTextW(dc, text, -1, &t, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_LEFT | 0x8000 /* DT_END_ELLIPSIS */);
        SelectObject(dc, of); SetTextColor(dc, oc); SetBkMode(dc, om);
    }
    return whole;                                                        /* (Explorer shows a tip where the words had no room) */
}
static LPWSTR wide445(LPCSTR a)
{
    int n; LPWSTR w;
    if (!a) return NULL;
    n = MultiByteToWideChar(CP_ACP, 0, a, -1, NULL, 0); w = (LPWSTR)HeapAlloc(GetProcessHeap(), 0, (n + 1) * 2);
    if (w) MultiByteToWideChar(CP_ACP, 0, a, -1, w, n + 1);
    return w;
}
static void drop445(LPVOID p) { if (p) HeapFree(GetProcessHeap(), 0, p); }
REXAPI BOOL WINAPI rex_DrawCaptionTempA(HWND h, HDC dc, const RECT *r, HFONT font, HICON ic, LPCSTR text, UINT fl)
{
    typedef BOOL (WINAPI *P)(HWND, HDC, const RECT *, HFONT, HICON, LPCSTR, UINT); P f = (P)sys445("USER32.DLL", "DrawCaptionTempA"); LPWSTR w; BOOL b;
    if (f) return f(h, dc, r, font, ic, text, fl);
    w = wide445(text); b = rex_DrawCaptionTempW(h, dc, r, font, ic, w, fl); drop445(w);
    return b;
}

/* ---- icons of a file in the two usual sizes ------------------------------------ */
REXAPI UINT WINAPI rex_PrivateExtractIconExW(LPCWSTR file, int idx, HICON *big, HICON *sm, UINT n)
{
    typedef UINT (WINAPI *P)(LPCWSTR, int, HICON *, HICON *, UINT); P f = (P)sys445("USER32.DLL", "PrivateExtractIconExW"); UINT a = 0, b = 0; int k;
    if (f && !(GetVersion() & 0x80000000UL)) return f(file, idx, big, sm, n);
    if (idx == -1 || (!big && !sm)) return rex_PrivateExtractIconsW(file, 0, 0, 0, NULL, NULL, 0, 0);       /* how many there are */
    if (big) { a = rex_PrivateExtractIconsW(file, idx, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), big, NULL, n, 0); if (a == 0xFFFFFFFFU) a = 0; }
    if (sm) { k = rex_GetSystemMetrics(49); if (k < 8) k = 16; b = rex_PrivateExtractIconsW(file, idx, k, k, sm, NULL, n, 0); if (b == 0xFFFFFFFFU) b = 0; }
    return a > b ? a : b;
}
REXAPI UINT WINAPI rex_PrivateExtractIconExA(LPCSTR file, int idx, HICON *big, HICON *sm, UINT n) { LPWSTR w = wide445(file); UINT r = w ? rex_PrivateExtractIconExW(w, idx, big, sm, n) : 0; drop445(w); return r; }

/* ---- a network connection, with a free drive letter if one is wanted ----------- */
REXAPI DWORD WINAPI rex_WNetUseConnectionW(HWND own, NETRESOURCEW *nr, LPCWSTR pass, LPCWSTR user, DWORD fl, LPWSTR name, DWORD *size, DWORD *res)
{
    typedef DWORD (WINAPI *P)(HWND, NETRESOURCEW *, LPCWSTR, LPCWSTR, DWORD, LPWSTR, DWORD *, DWORD *); typedef DWORD (WINAPI *A)(NETRESOURCEW *, LPCWSTR, LPCWSTR, DWORD); P f = (P)sys445("MPR.DLL", "WNetUseConnectionW"); A add; NETRESOURCEW t; WCHAR d[3]; char r[4]; DWORD e, n; LPCWSTR o; int c;
    if (f) return f(own, nr, pass, user, fl, name, size, res);
    if (!nr || !nr->lpRemoteName) return ERROR_INVALID_PARAMETER;
    if (name && !size) return ERROR_INVALID_PARAMETER;
    add = (A)sys445("MPR.DLL", "WNetAddConnection2W"); if (!add) return ERROR_NO_NETWORK;
    t = *nr; if (res) *res = 0;
    if ((fl & 0x80 /* CONNECT_REDIRECT */) && (!t.lpLocalName || !t.lpLocalName[0]) && t.dwType == 1 /* RESOURCETYPE_DISK */) {
        for (c = 'Z'; c > 'C'; c--) { r[0] = (char)c; r[1] = ':'; r[2] = '\\'; r[3] = 0; if (GetDriveTypeA(r) == 1 /* DRIVE_NO_ROOT_DIR */) break; }
        if (c == 'C') return 1202 /* ERROR_DEVICE_ALREADY_REMEMBERED: none is free */;
        d[0] = (WCHAR)c; d[1] = ':'; d[2] = 0; t.lpLocalName = d;
    }
    o = t.lpLocalName && t.lpLocalName[0] ? t.lpLocalName : t.lpRemoteName; n = (DWORD)lstrlenW(o) + 1;
    if (name && *size < n) { *size = n; return ERROR_MORE_DATA; }
    e = add(&t, pass, user, fl & 1 /* CONNECT_UPDATE_PROFILE */);
    if (e != NO_ERROR) return e;
    if (name) { memcpy(name, o, n * 2); *size = n; }
    if (res && o == t.lpLocalName) *res = 0x100;                        /* CONNECT_LOCALDRIVE */
    return NO_ERROR;
}
REXAPI DWORD WINAPI rex_WNetUseConnectionA(HWND own, NETRESOURCEA *nr, LPCSTR pass, LPCSTR user, DWORD fl, LPSTR name, DWORD *size, DWORD *res)
{
    typedef DWORD (WINAPI *P)(HWND, NETRESOURCEA *, LPCSTR, LPCSTR, DWORD, LPSTR, DWORD *, DWORD *); P f = (P)sys445("MPR.DLL", "WNetUseConnectionA"); NETRESOURCEW w; WCHAR b[MAX_PATH]; DWORD n = MAX_PATH, e, k; LPWSTR p, u;
    if (f) return f(own, nr, pass, user, fl, name, size, res);
    if (!nr || (name && !size)) return ERROR_INVALID_PARAMETER;
    w.dwScope = nr->dwScope; w.dwType = nr->dwType; w.dwDisplayType = nr->dwDisplayType; w.dwUsage = nr->dwUsage;
    w.lpLocalName = wide445(nr->lpLocalName); w.lpRemoteName = wide445(nr->lpRemoteName); w.lpComment = NULL; w.lpProvider = wide445(nr->lpProvider); p = wide445(pass); u = wide445(user);
    e = rex_WNetUseConnectionW(own, &w, p, u, fl, name ? b : NULL, &n, res);
    if (e == NO_ERROR && name) { k = (DWORD)WideCharToMultiByte(CP_ACP, 0, b, -1, NULL, 0, NULL, NULL); if (*size < k) e = ERROR_MORE_DATA; else WideCharToMultiByte(CP_ACP, 0, b, -1, name, (int)*size, NULL, NULL); *size = k; }
    drop445(w.lpLocalName); drop445(w.lpRemoteName); drop445(w.lpProvider); drop445(p); drop445(u);
    return e;
}
