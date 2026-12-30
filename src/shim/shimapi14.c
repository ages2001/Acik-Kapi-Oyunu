/*
 * shimapi14.c - REXSHIM batch 14: functions programs reach through
 * delay-load imports (resolved at first call by the delay helper's
 * GetProcAddress, which REXCORE answers from the host, then from REXSHIM)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Found by tools/simrex.py's delay-import check against Firefox 115 ESR's
 * xul.dll and firefox.exe on Windows NT 3.1 / 3.5 / 95.  Each function uses
 * the host's own when it has one, otherwise does what the call can mean on a
 * system without the feature:
 *
 *   shell32   CommandLineToArgvW (the real parser), SHGetSpecialFolderPathA,
 *             ILFree, ILCreateFromPathW
 *   user32    EnumDisplayDevicesW (one primary display), GetCursorInfo,
 *             AnimateWindow (plain show/hide), EnumDisplaySettings[Ex]W
 *             (the current mode, from the screen DC), GetAncestor,
 *             GetGUIThreadInfo (the caller's own thread), GetLastInputInfo,
 *             InSendMessageEx, window-station/desktop calls (fail cleanly),
 *             device and WinEvent notifications (accepted, never fire)
 *   gdi32     AddFontResourceExW (private flag ignored), RemoveFontMemResourceEx,
 *             GetFontUnicodeRanges (Latin-1, the range every font of these
 *             systems covers), GetTextExtentPointI (average-width estimate),
 *             SetLayout (left-to-right only), GetICMProfileW, the OpenGL pixel
 *             format calls (no OpenGL before NT 3.5: they fail as with no ICD)
 *   others    (PrintDlgExW: shimapi237.c)
 *             GetDefaultPrinterW (WIN.INI [windows] device=), IsOS,
 *             the msi.dll calls Firefox makes (no Windows Installer)
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
int WINAPI rex_GetSystemMetrics(int i);                       /* shimapi19.c: NT 3.1 reads past its table */
#include "rexfix.h"
HANDLE WINAPI rex_CreateWindowStationA(LPCSTR n, DWORD f, DWORD a, LPSECURITY_ATTRIBUTES sa); HANDLE WINAPI rex_CreateDesktopA(LPCSTR n, LPCSTR d, LPVOID dm, DWORD f, DWORD a, LPSECURITY_ATTRIBUTES sa); HANDLE WINAPI rex_OpenDesktopA(LPCSTR n, DWORD f, BOOL inh, DWORD a);
#include "rexlegacy.h"

#define REXAPI
static FARPROC p14(const char *dll, const char *fn)
{
    HMODULE m = GetModuleHandleA(dll);
    if (!m) m = rexsh_host_lib(dll);
    return m ? GetProcAddress(m, fn) : NULL;
}
/* the host's function, never REXSHIM's own (REXCORE's GetProcAddress
 * falls back to REXSHIM) */
static FARPROC host14(const char *dll, const char *fn)
{
    FARPROC f = p14(dll, fn);
    HMODULE self = GetModuleHandleA("REXSHIM.DLL");
    MEMORY_BASIC_INFORMATION mi;
    if (f && self && VirtualQuery((LPCVOID)f, &mi, sizeof mi) && mi.AllocationBase == (PVOID)self) return NULL;
    return f;
}
static int wl14(LPCWSTR s) { int n = 0; if (s) while (s[n]) n++; return n; }
static int is_nt14(void) { return (GetVersion() & 0x80000000UL) == 0; }

/* ======================================================================== */
/*  shell32                                                                 */
/* ======================================================================== */

/*
 * CommandLineToArgvW, with the rules of shell32 (and of the MSVC start-up
 * code): argv[0] ends at the first space/tab unless quoted, and is taken
 * verbatim; afterwards 2n backslashes + quote -> n backslashes and a quote
 * toggles, 2n+1 backslashes + quote -> n backslashes and a literal quote,
 * and "" inside a quoted run is a literal quote.  The result is one
 * LocalAlloc block (pointer array followed by the strings), freed with
 * LocalFree as the documentation says.
 */
REXAPI LPWSTR *WINAPI rex_CommandLineToArgvW(LPCWSTR cmd, int *pn)
{
    typedef LPWSTR *(WINAPI *P)(LPCWSTR, int *);
    P h = (P)host14("SHELL32.DLL", "CommandLineToArgvW");
    int len, argc, pass;
    LPWSTR *argv = NULL; WCHAR *out = NULL;
    WCHAR self[MAX_PATH];
    if (h) {                                  /* Windows 9x: SHELL32 exports it as a stub (measured on 95 RTM, CLTEST) */
        LPWSTR *r = h(cmd, pn);
        if (r || GetLastError() != ERROR_CALL_NOT_IMPLEMENTED) return r;
    }
    if (!pn) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    if (!cmd || !*cmd) {                      /* the program's own path */
        char a[MAX_PATH]; int k;
        k = (int)GetModuleFileNameA(NULL, a, MAX_PATH);
        if (!MultiByteToWideChar(CP_ACP, 0, a, k + 1, self, MAX_PATH)) self[0] = 0;
        cmd = self;
    }
    len = wl14(cmd);
    /* pass 0 counts, pass 1 fills */
    for (pass = 0; pass < 2; pass++) {
        const WCHAR *p = cmd; WCHAR *o = out; int inq = 0;
        argc = 0;
        /* argv[0] */
        if (*p == L'"') {
            p++;
            if (pass) argv[argc] = o;
            while (*p && *p != L'"') { if (pass) *o++ = *p; p++; }
            if (*p == L'"') p++;
        } else {
            if (pass) argv[argc] = o;
            while (*p && *p != L' ' && *p != L'\t') { if (pass) *o++ = *p; p++; }
        }
        if (pass) *o++ = 0;
        argc++;
        while (*p == L' ' || *p == L'\t') p++;
        while (*p) {
            if (pass) argv[argc] = o;
            inq = 0;
            for (;;) {
                if (*p == L'\\') {
                    int nb = 0;
                    while (*p == L'\\') { nb++; p++; }
                    if (*p == L'"') {
                        int i;
                        for (i = 0; i < nb / 2; i++) if (pass) *o++ = L'\\';
                        if (nb & 1) { if (pass) *o++ = L'"'; p++; }
                        continue;
                    }
                    { int i; for (i = 0; i < nb; i++) if (pass) *o++ = L'\\'; }
                    continue;
                }
                if (*p == L'"') {
                    if (inq && p[1] == L'"') { if (pass) *o++ = L'"'; p += 2; continue; }
                    inq = !inq; p++; continue;
                }
                if (!*p || (!inq && (*p == L' ' || *p == L'\t'))) break;
                if (pass) *o++ = *p;
                p++;
            }
            if (pass) *o++ = 0;
            argc++;
            while (*p == L' ' || *p == L'\t') p++;
        }
        if (!pass) {
            SIZE_T sz = (SIZE_T)(argc + 1) * sizeof(LPWSTR) + (SIZE_T)(len + argc + 1) * sizeof(WCHAR);
            argv = (LPWSTR *)LocalAlloc(LMEM_FIXED, sz);
            if (!argv) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return NULL; }
            out = (WCHAR *)(argv + argc + 1);
        }
    }
    argv[argc] = NULL;
    *pn = argc;
    return argv;
}

int rexsh_folder_fallback(int csidl, int create, char *out);   /* shimapi10.c */
REXAPI BOOL WINAPI rex_SHGetSpecialFolderPathA(HWND hw, LPSTR out, int csidl, BOOL create)
{
    typedef BOOL (WINAPI *P)(HWND, LPSTR, int, BOOL);
    typedef HRESULT (WINAPI *PF)(HWND, int, HANDLE, DWORD, LPSTR);
    P h = (P)host14("SHELL32.DLL", "SHGetSpecialFolderPathA");
    PF f = (PF)host14("SHELL32.DLL", "SHGetFolderPathA");
    if (!out) return FALSE;
    if (h && h(hw, out, csidl, create)) return TRUE;
    if (h && !(GetVersion() & 0x80000000UL) && LOBYTE(LOWORD(GetVersion())) >= 5) return FALSE;
    if (f && f(hw, csidl | (create ? 0x8000 : 0), NULL, 0, out) == S_OK) return TRUE;
    return rexsh_folder_fallback(csidl, create, out) ? TRUE : FALSE;
}

/* PIDLs on a system without a namespace: REXSHIM never hands any out, so
 * one reaching ILFree came from the host (CoTaskMemAlloc / SHGetMalloc) */
LPVOID WINAPI rex_CoTaskMemAlloc(SIZE_T n);   /* shimapi11.c */
void WINAPI rex_CoTaskMemFree(LPVOID p);
REXAPI void WINAPI rex_ILFree(LPVOID pidl)
{
    typedef void (WINAPI *P)(LPVOID);
    P h = (P)host14("SHELL32.DLL", "ILFree");
    if (h) { h(pidl); return; }
    if (pidl) rex_CoTaskMemFree(pidl);
}
LPVOID rexsh_pidl_from_path(const WCHAR *p);   /* shimapi50.c */
REXAPI LPVOID WINAPI rex_ILCreateFromPathW(LPCWSTR path)
{
    typedef LPVOID (WINAPI *P)(LPCWSTR);
    typedef HRESULT (WINAPI *PP)(LPCWSTR, LPVOID, LPVOID *, ULONG, ULONG *);
    P h = (P)host14("SHELL32.DLL", "ILCreateFromPathW");
    PP pd = (PP)host14("SHELL32.DLL", "SHParseDisplayName");
    LPVOID r = NULL;
    if (h) return h(path);
    if (pd && pd(path, NULL, &r, 0, NULL) == S_OK) return r;
    r = rexsh_pidl_from_path(path);                /* no shell namespace (NT 3.x): shimapi50.c */
    if (!r) SetLastError(ERROR_FILE_NOT_FOUND);
    return r;
}

/* ======================================================================== */
/*  user32                                                                  */
/* ======================================================================== */
#define U14(fn) host14("USER32.DLL", fn)

REXAPI BOOL WINAPI rex_AnimateWindow(HWND w, DWORD ms, DWORD fl)
{
    typedef BOOL (WINAPI *P)(HWND, DWORD, DWORD);
    P h = (P)U14("AnimateWindow");
    if (h) return h(w, ms, fl);
    if (!IsWindow(w)) { SetLastError(ERROR_INVALID_WINDOW_HANDLE); return FALSE; }
    if (fl & 0x00010000L) ShowWindow(w, SW_HIDE);                 /* AW_HIDE */
    else ShowWindow(w, (fl & 0x00020000L) ? SW_SHOW : SW_SHOWNA); /* AW_ACTIVATE */
    return TRUE;
}

/* DEVMODEW up to and including dmDisplayFrequency */
typedef struct {
    WCHAR dmDeviceName[32];
    WORD dmSpecVersion, dmDriverVersion, dmSize, dmDriverExtra;
    DWORD dmFields;
    short dmOrientation, dmPaperSize, dmPaperLength, dmPaperWidth, dmScale, dmCopies,
          dmDefaultSource, dmPrintQuality, dmColor, dmDuplex, dmYResolution, dmTTOption, dmCollate;
    WCHAR dmFormName[32];
    WORD dmLogPixels;
    DWORD dmBitsPerPel, dmPelsWidth, dmPelsHeight, dmDisplayFlags, dmDisplayFrequency;
} RX14_DEVMODEW;

int rexsh_deep_view(void);                             /* shimapi261.c */
static BOOL cur_mode14(DWORD i, void *dmv)
{
    RX14_DEVMODEW *dm = (RX14_DEVMODEW *)dmv;
    HDC dc;
    WORD sz;
    if (!dm || (i != (DWORD)-1 && i != (DWORD)-2 && i != 0)) { SetLastError(ERROR_NO_MORE_FILES); return FALSE; }
    sz = dm->dmSize >= sizeof *dm && dm->dmSize <= 220 ? dm->dmSize : (WORD)sizeof *dm;
    dc = GetDC(NULL);
    if (!dc) return FALSE;
    memset(dm, 0, sizeof *dm);
    dm->dmSize = sz;
    dm->dmSpecVersion = 0x0400;
    memcpy(dm->dmDeviceName, L"DISPLAY", 8 * sizeof(WCHAR));
    dm->dmBitsPerPel = rexsh_deep_view() ? 32UL : (DWORD)(GetDeviceCaps(dc, BITSPIXEL) * GetDeviceCaps(dc, PLANES));
    dm->dmPelsWidth = (DWORD)GetDeviceCaps(dc, HORZRES);
    dm->dmPelsHeight = (DWORD)GetDeviceCaps(dc, VERTRES);
    dm->dmLogPixels = (WORD)GetDeviceCaps(dc, LOGPIXELSY);
    dm->dmDisplayFrequency = 60;
    dm->dmFields = 0x00040000L | 0x00080000L | 0x00100000L | 0x00400000L | 0x00020000L; /* BPP W H FREQ LOGPIX */
    ReleaseDC(NULL, dc);
    return TRUE;
}
/* Windows NT 3.51 lists the modes and does not know ENUM_CURRENT_SETTINGS yet (VMware 1.0: "Couldn't get current display mode") */
static void deep14(DWORD *bpp) { if (*bpp < 15 && rexsh_deep_view()) *bpp = 32; }              /* the display's modes in the true-colour view (shimapi261.c) */
static int nt351_14(void) { DWORD v = GetVersion(); return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3; }
REXAPI BOOL WINAPI rex_EnumDisplaySettingsW(LPCWSTR dev, DWORD i, void *dm)
{
    typedef BOOL (WINAPI *P)(LPCWSTR, DWORD, void *);
    P h = (P)U14("EnumDisplaySettingsW");
    if (h) { BOOL r = h(dev, i, dm); if (r) deep14(&((RX14_DEVMODEW *)dm)->dmBitsPerPel); if (r || (i && i < (DWORD)-2) || !nt351_14()) return r; }
    return cur_mode14(i, dm);
}
REXAPI BOOL WINAPI rex_EnumDisplaySettingsExW(LPCWSTR dev, DWORD i, void *dm, DWORD fl)
{
    typedef BOOL (WINAPI *P)(LPCWSTR, DWORD, void *, DWORD);
    typedef BOOL (WINAPI *P2)(LPCWSTR, DWORD, void *);
    P h = (P)U14("EnumDisplaySettingsExW");
    P2 h2 = (P2)U14("EnumDisplaySettingsW");
    if (h) return h(dev, i, dm, fl);
    if (h2) return rex_EnumDisplaySettingsW(dev, i == (DWORD)-2 ? (DWORD)-1 : i, dm);
    return cur_mode14(i, dm);
}

/* the ANSI DEVMODE, same members */
typedef struct {
    CHAR dmDeviceName[32];
    WORD dmSpecVersion, dmDriverVersion, dmSize, dmDriverExtra;
    DWORD dmFields;
    short dmOrientation, dmPaperSize, dmPaperLength, dmPaperWidth, dmScale, dmCopies,
          dmDefaultSource, dmPrintQuality, dmColor, dmDuplex, dmYResolution, dmTTOption, dmCollate;
    CHAR dmFormName[32];
    WORD dmLogPixels;
    DWORD dmBitsPerPel, dmPelsWidth, dmPelsHeight, dmDisplayFlags, dmDisplayFrequency;
} RX14_DEVMODEA;
static BOOL cur_mode14a(DWORD i, void *dmv)
{
    RX14_DEVMODEA *dm = (RX14_DEVMODEA *)dmv; RX14_DEVMODEW w; WORD sz;
    if (!dm) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    w.dmSize = sizeof w;
    if (!cur_mode14(i, &w)) return FALSE;
    sz = dm->dmSize >= sizeof *dm && dm->dmSize <= 220 ? dm->dmSize : (WORD)sizeof *dm;
    memset(dm, 0, sizeof *dm);
    dm->dmSize = sz; dm->dmSpecVersion = w.dmSpecVersion;
    lstrcpyA(dm->dmDeviceName, "DISPLAY");
    dm->dmFields = w.dmFields; dm->dmLogPixels = w.dmLogPixels;
    dm->dmBitsPerPel = w.dmBitsPerPel; dm->dmPelsWidth = w.dmPelsWidth; dm->dmPelsHeight = w.dmPelsHeight;
    dm->dmDisplayFrequency = w.dmDisplayFrequency;
    return TRUE;
}
/* EnumDisplaySettings arrived with NT 3.51 / 95: before it the one mode a
 * program can learn about is the current one (index 0 and ENUM_CURRENT). */
REXAPI BOOL WINAPI rex_EnumDisplaySettingsA(LPCSTR dev, DWORD i, void *dm)
{
    typedef BOOL (WINAPI *P)(LPCSTR, DWORD, void *);
    P h = (P)U14("EnumDisplaySettingsA");
    if (h) { BOOL r = h(dev, i, dm); if (r) deep14(&((RX14_DEVMODEA *)dm)->dmBitsPerPel); if (r || (i && i < (DWORD)-2) || !nt351_14()) return r; }
    return cur_mode14a(i, dm);
}
REXAPI BOOL WINAPI rex_EnumDisplaySettingsExA(LPCSTR dev, DWORD i, void *dm, DWORD fl)
{
    typedef BOOL (WINAPI *P)(LPCSTR, DWORD, void *, DWORD);
    typedef BOOL (WINAPI *P2)(LPCSTR, DWORD, void *);
    P h = (P)U14("EnumDisplaySettingsExA");
    P2 h2 = (P2)U14("EnumDisplaySettingsA");
    if (h) return h(dev, i, dm, fl);
    if (h2) return rex_EnumDisplaySettingsA(dev, i == (DWORD)-2 ? (DWORD)-1 : i, dm);
    return cur_mode14a(i, dm);
}
/* ChangeDisplaySettings where the host cannot switch modes at run time
 * (NT 3.x: a mode change needs a restart): asking for the mode that is
 * already set (or NULL = the registry mode) succeeds, anything else is
 * DISP_CHANGE_BADMODE, so programs fall back to a window. */
static LONG chg14(DWORD bpp, DWORD w, DWORD h, DWORD fields, int have)
{
    RX14_DEVMODEW c;
    if (!have) return 0;                                   /* DISP_CHANGE_SUCCESSFUL */
    c.dmSize = sizeof c;
    if (!cur_mode14((DWORD)-1, &c)) return -1;             /* DISP_CHANGE_FAILED */
    if ((fields & 0x00040000L) && bpp && bpp != c.dmBitsPerPel) return -2;
    if ((fields & 0x00080000L) && w != c.dmPelsWidth) return -2;
    if ((fields & 0x00100000L) && h != c.dmPelsHeight) return -2;
    return 0;
}
REXAPI LONG WINAPI rex_ChangeDisplaySettingsA(void *dmv, DWORD fl)
{
    typedef LONG (WINAPI *P)(void *, DWORD);
    P h = (P)U14("ChangeDisplaySettingsA");
    RX14_DEVMODEA *dm = (RX14_DEVMODEA *)dmv;
    if (h && !(dm && rexsh_deep_view() && !chg14(dm->dmBitsPerPel, dm->dmPelsWidth, dm->dmPelsHeight, dm->dmFields, 1))) return h(dmv, fl);     /* (the mode it is shown is there already) */
    return dm ? chg14(dm->dmBitsPerPel, dm->dmPelsWidth, dm->dmPelsHeight, dm->dmFields, 1) : chg14(0, 0, 0, 0, 0);
}
REXAPI LONG WINAPI rex_ChangeDisplaySettingsW(void *dmv, DWORD fl)
{
    typedef LONG (WINAPI *P)(void *, DWORD);
    P h = (P)U14("ChangeDisplaySettingsW");
    RX14_DEVMODEW *dm = (RX14_DEVMODEW *)dmv;
    if (h && !(dm && rexsh_deep_view() && !chg14(dm->dmBitsPerPel, dm->dmPelsWidth, dm->dmPelsHeight, dm->dmFields, 1))) return h(dmv, fl);     /* (the mode it is shown is there already) */
    return dm ? chg14(dm->dmBitsPerPel, dm->dmPelsWidth, dm->dmPelsHeight, dm->dmFields, 1) : chg14(0, 0, 0, 0, 0);
}
REXAPI LONG WINAPI rex_ChangeDisplaySettingsExA(LPCSTR dev, void *dmv, HWND w, DWORD fl, LPVOID p)
{
    typedef LONG (WINAPI *P)(LPCSTR, void *, HWND, DWORD, LPVOID);
    P h = (P)U14("ChangeDisplaySettingsExA");
    (void)w;
    if (h) return h(dev, dmv, NULL, fl, p);
    return rex_ChangeDisplaySettingsA(dmv, fl);
}
REXAPI LONG WINAPI rex_ChangeDisplaySettingsExW(LPCWSTR dev, void *dmv, HWND w, DWORD fl, LPVOID p)
{
    typedef LONG (WINAPI *P)(LPCWSTR, void *, HWND, DWORD, LPVOID);
    P h = (P)U14("ChangeDisplaySettingsExW");
    (void)w;
    if (h) return h(dev, dmv, NULL, fl, p);
    return rex_ChangeDisplaySettingsW(dmv, fl);
}

REXAPI HWND WINAPI rex_GetAncestor(HWND w, UINT how)
{
    typedef HWND (WINAPI *P)(HWND, UINT);
    P h = (P)U14("GetAncestor");
    HWND p;
    if (h) return h(w, how);
    if (!IsWindow(w)) { SetLastError(ERROR_INVALID_WINDOW_HANDLE); return NULL; }
    if (w == GetDesktopWindow()) return NULL;
    switch (how) {
    case 1:                                            /* GA_PARENT */
        if (GetWindowLongA(w, GWL_STYLE) & WS_CHILD) return GetParent(w);
        return GetDesktopWindow();
    case 2:                                            /* GA_ROOT */
        while ((GetWindowLongA(w, GWL_STYLE) & WS_CHILD) && (p = GetParent(w)) != NULL && p != GetDesktopWindow())
            w = p;
        return w;
    case 3:                                            /* GA_ROOTOWNER */
        while ((p = GetParent(w)) != NULL && p != GetDesktopWindow()) w = p;
        return w;
    }
    SetLastError(ERROR_INVALID_PARAMETER);
    return NULL;
}

typedef struct { DWORD cbSize, flags; HWND hwndActive, hwndFocus, hwndCapture, hwndMenuOwner,
                 hwndMoveSize, hwndCaret; RECT rcCaret; } RX14_GUITI;
REXAPI BOOL WINAPI rex_GetGUIThreadInfo(DWORD tid, RX14_GUITI *gi)
{
    typedef BOOL (WINAPI *P)(DWORD, RX14_GUITI *);
    P h = (P)U14("GetGUIThreadInfo");
    POINT cp;
    if (h) return h(tid, gi);
    if (!gi || gi->cbSize != sizeof *gi) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    /* only the calling thread's (or the foreground thread's) state is known */
    if (tid && tid != GetCurrentThreadId()) { SetLastError(ERROR_ACCESS_DENIED); return FALSE; }
    memset(&gi->flags, 0, sizeof *gi - sizeof gi->cbSize);
    gi->hwndActive = GetActiveWindow();
    gi->hwndFocus = GetFocus();
    gi->hwndCapture = GetCapture();
    if (GetCaretPos(&cp) && gi->hwndFocus) {
        gi->hwndCaret = gi->hwndFocus;
        gi->rcCaret.left = cp.x; gi->rcCaret.top = cp.y;
        gi->rcCaret.right = cp.x + 1; gi->rcCaret.bottom = cp.y + 16;
    }
    return TRUE;
}

typedef struct { UINT cbSize; DWORD dwTime; } RX14_LII;
REXAPI BOOL WINAPI rex_GetLastInputInfo(RX14_LII *li)
{
    typedef BOOL (WINAPI *P)(RX14_LII *);
    P h = (P)U14("GetLastInputInfo");
    if (h) return h(li);
    if (!li || li->cbSize != sizeof *li) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    li->dwTime = GetTickCount();          /* no idle tracking: "active now" */
    return TRUE;
}

REXAPI DWORD WINAPI rex_InSendMessageEx(LPVOID r)
{
    typedef DWORD (WINAPI *P)(LPVOID);
    P h = (P)U14("InSendMessageEx");
    if (h) return h(r);
    return InSendMessage() ? 0x00000001L : 0;        /* ISMEX_SEND : ISMEX_NOSEND */
}

/* window stations and desktops (the sandbox's alternate desktop): the
 * oldest systems have one of each, so creating more fails and the caller
 * keeps using the default */
REXAPI HANDLE WINAPI rex_CreateWindowStationW(LPCWSTR n, DWORD f, DWORD a, LPSECURITY_ATTRIBUTES sa)
{
    typedef HANDLE (WINAPI *P)(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES);
    P h = (P)U14("CreateWindowStationW"); char b[MAX_PATH];
    if (h && !(GetVersion() & 0x80000000UL)) return h(n, f, a, sa);
    if (n) { b[0] = 0; WideCharToMultiByte(CP_ACP, 0, n, -1, b, MAX_PATH, NULL, NULL); }
    return rex_CreateWindowStationA(n ? b : NULL, f, a, sa);                            /* shimapi233.c */
}
int rexsh_nine382(void); BOOL rexsh_closesta382(HANDLE h);                                 /* shimapi382.c */
REXAPI BOOL WINAPI rex_CloseWindowStation(HANDLE w)
{
    typedef BOOL (WINAPI *P)(HANDLE);
    P h = (P)U14("CloseWindowStation");
    if (h) return h(w);
    if (rexsh_nine382()) return rexsh_closesta382(w);
    SetLastError(ERROR_INVALID_HANDLE);
    return FALSE;
}
REXAPI HANDLE WINAPI rex_CreateDesktopW(LPCWSTR n, LPCWSTR d, LPVOID dm, DWORD f, DWORD a, LPSECURITY_ATTRIBUTES sa)
{
    typedef HANDLE (WINAPI *P)(LPCWSTR, LPCWSTR, LPVOID, DWORD, DWORD, LPSECURITY_ATTRIBUTES);
    P h = (P)U14("CreateDesktopW"); char b[MAX_PATH];
    if (h && !(GetVersion() & 0x80000000UL)) return h(n, d, dm, f, a, sa);
    if (!n || dm) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }              /* (another screen for a desktop there is not) */
    b[0] = 0; WideCharToMultiByte(CP_ACP, 0, n, -1, b, MAX_PATH, NULL, NULL);
    return rex_CreateDesktopA(b, NULL, NULL, f, a, sa);                                /* shimapi233.c */
}
REXAPI HANDLE WINAPI rex_OpenInputDesktop(DWORD f, BOOL inh, DWORD a)
{
    typedef HANDLE (WINAPI *P)(DWORD, BOOL, DWORD);
    P h = (P)U14("OpenInputDesktop");
    if (h) return h(f, inh, a);
    return rex_OpenDesktopA("Default", f, inh, a);                                 /* Windows NT 3.1: the user's; the system's own (logon, locked) are out of a program's reach on every Windows */
}

/* RegisterDeviceNotification: shimapi326.c */
/* SetWinEventHook, UnhookWinEvent: shimapi236.c */


/* DISPLAY_DEVICEW: one display, the primary one */
typedef struct { DWORD cb; WCHAR DeviceName[32]; WCHAR DeviceString[128]; DWORD StateFlags;
                 WCHAR DeviceID[128]; WCHAR DeviceKey[128]; } RX14_DDW;
/* Windows NT 4.0's (measured: SP1) takes three arguments, no flags, and "ret 12": called with four it left the stack four bytes
 * off, and the caller returned into nothing (Gecko's screen list: Java 8's set-up on NT 4.0).  It knows the structure up to
 * StateFlags only and copies as many bytes as cb says out of that: asked with that size, the rest is empty.
 * -1: not that form, else its answer */
#if !defined(_WIN64)
#include "rexfix.h"
static int three14(FARPROC h, LPCWSTR dev, DWORD i, RX14_DDW *dd)
{
    typedef BOOL (WINAPI *P3)(LPCWSTR, DWORD, void *); RX14_DDW t; DWORD cb, k, n;
    if (rexfix_takes((const unsigned char *)h) != 12) return -1;
    if (!dd || dd->cb < 328) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    if (dev) return 0;
    /* its numbers have gaps (0 was none, 1 the display), and programs stop at the first that is none: counted without them */
    for (k = 0, n = 0; k < 16; k++) {
        memset(&t, 0, sizeof t); t.cb = 328;
        if (((P3)h)(NULL, k, &t) && n++ == i) break;
    }
    if (k == 16) return 0;
    if (t.StateFlags & 4) t.StateFlags |= 1;                     /* the primary one is a part of the desktop; NT 4.0 has no flag for that */
    if (!t.DeviceString[0]) memcpy(t.DeviceString, L"Display adapter", sizeof L"Display adapter");
    cb = dd->cb < sizeof t ? dd->cb : sizeof t; t.cb = dd->cb; memcpy(dd, &t, cb);
    return 1;
}
#else
#define three14(h, dev, i, dd) (-1)
#endif
REXAPI BOOL WINAPI rex_EnumDisplayDevicesW(LPCWSTR dev, DWORD i, RX14_DDW *dd, DWORD fl)
{
    typedef BOOL (WINAPI *P)(LPCWSTR, DWORD, RX14_DDW *, DWORD);
    P h = (P)U14("EnumDisplayDevicesW");
    static const WCHAR nm[] = L"\\\\.\\DISPLAY1", ds[] = L"Display adapter";
    /* NT 3.x's export of this name is an older, callback-based call */
    if (h && is_nt14() && (GetVersion() & 0xFF) >= 4) { int r = three14((FARPROC)h, dev, i, dd); return r >= 0 ? r : h(dev, i, dd, fl); }
    if (!dd || dd->cb < 4 + 32 * 2 + 128 * 2 + 4) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (dev || i != 0) return FALSE;                    /* no monitors below the adapter */
    memset(dd->DeviceName, 0, dd->cb - 4 > sizeof *dd - 4 ? sizeof *dd - 4 : dd->cb - 4);
    memcpy(dd->DeviceName, nm, sizeof nm);
    memcpy(dd->DeviceString, ds, sizeof ds);
    dd->StateFlags = 0x00000001L | 0x00000004L;        /* ATTACHED_TO_DESKTOP | PRIMARY_DEVICE */
    return TRUE;
}

typedef struct { DWORD cb; char DeviceName[32]; char DeviceString[128]; DWORD StateFlags;
                 char DeviceID[128]; char DeviceKey[128]; } RX14_DDA;
REXAPI BOOL WINAPI rex_EnumDisplayDevicesA(LPCSTR dev, DWORD i, RX14_DDA *dd, DWORD fl)
{
    typedef BOOL (WINAPI *P)(LPCSTR, DWORD, RX14_DDA *, DWORD);
    P h = (P)U14("EnumDisplayDevicesA");
    RX14_DDW w;
#if !defined(_WIN64)
    if (h && (GetVersion() & 0xFF) >= 4 && (!is_nt14() || rexfix_takes((const unsigned char *)h) != 12)) return h(dev, i, dd, fl);   /* not NT 3.x's, nor NT 4.0's (above) */
#else
    if (h) return h(dev, i, dd, fl);
#endif
    if (!dd || dd->cb < 4 + 32 + 128 + 4) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    w.cb = sizeof w;
    if (!rex_EnumDisplayDevicesW(dev ? L"?" : NULL, i, &w, fl)) return FALSE;
    memset(dd->DeviceName, 0, dd->cb - 4 > sizeof *dd - 4 ? sizeof *dd - 4 : dd->cb - 4);
    WideCharToMultiByte(CP_ACP, 0, w.DeviceName, -1, dd->DeviceName, 32, NULL, NULL);
    WideCharToMultiByte(CP_ACP, 0, w.DeviceString, -1, dd->DeviceString, 128, NULL, NULL);
    dd->StateFlags = w.StateFlags;
    return TRUE;
}

typedef struct { DWORD cbSize, flags; HCURSOR hCursor; POINT ptScreenPos; } RX14_CURI;
/* how often the cursor was shown and hidden: nobody tells but ShowCursor itself */
static int g_show14;
REXAPI int WINAPI rex_ShowCursor(BOOL on) { return g_show14 = ShowCursor(on); }
int rexsh_cursor_hidden(void) { return g_show14 < 0 || !GetCursor(); }                /* shimapi235.c */
REXAPI BOOL WINAPI rex_GetCursorInfo(RX14_CURI *ci)
{
    typedef BOOL (WINAPI *P)(RX14_CURI *);
    P h = rexfix("GetCursorInfo") ? NULL : (P)U14("GetCursorInfo");                  /* (that name is another function on Windows NT before 4.0 SP6) */
    if (h) return h(ci);
    if (!ci || ci->cbSize != sizeof *ci) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    ci->hCursor = GetCursor();
    ci->flags = ci->hCursor && g_show14 >= 0 ? 1 : 0;  /* CURSOR_SHOWING */
    return GetCursorPos(&ci->ptScreenPos);
}

/* ======================================================================== */
/*  gdi32                                                                   */
/* ======================================================================== */
#define G14(fn) host14("GDI32.DLL", fn)

REXAPI int WINAPI rex_AddFontResourceExW(LPCWSTR name, DWORD fl, PVOID res)
{
    typedef int (WINAPI *P)(LPCWSTR, DWORD, PVOID);
    typedef int (WINAPI *PW)(LPCWSTR);
    typedef int (WINAPI *PA)(LPCSTR);
    P h = (P)G14("AddFontResourceExW");
    PW w = (PW)G14("AddFontResourceW");
    PA a = (PA)G14("AddFontResourceA");
    char an[MAX_PATH];
    if (h) return h(name, fl, res);
    if (!name) return 0;
    /* FR_PRIVATE / FR_NOT_ENUM cannot be honoured: the font is public
     * until RemoveFontResource */
    if (w && is_nt14()) return w(name);
    if (a && WideCharToMultiByte(CP_ACP, 0, name, -1, an, MAX_PATH, NULL, NULL)) return a(an);
    return 0;
}
/* RemoveFontMemResourceEx: shimapi27.c (with AddFontMemResourceEx) */

/* GLYPHSET with two ranges: printable ASCII and Latin-1 */
REXAPI DWORD WINAPI rex_GetFontUnicodeRanges(HDC dc, LPVOID gsv)
{
    typedef DWORD (WINAPI *P)(HDC, LPVOID);
    P h = (P)G14("GetFontUnicodeRanges");
    DWORD *gs = (DWORD *)gsv;
    DWORD need = 4 * 4 + 2 * 4;             /* cbThis flAccel cGlyphs cRanges + 2 WCRANGE */
    if (h) return h(dc, gsv);
    if (!dc) return 0;
    if (gs) {
        WORD *r;
        gs[0] = need; gs[1] = 0; gs[2] = (0x7E - 0x20 + 1) + (0xFF - 0xA0 + 1); gs[3] = 2;
        r = (WORD *)(gs + 4);
        r[0] = 0x20; r[1] = 0x7E - 0x20 + 1;
        r[2] = 0xA0; r[3] = 0xFF - 0xA0 + 1;
    }
    return need;
}

/* GetTextExtentPointI: shimapi18.c */

REXAPI DWORD WINAPI rex_SetLayout(HDC dc, DWORD l)
{
    typedef DWORD (WINAPI *P)(HDC, DWORD);
    P h = (P)G14("SetLayout");
    if (h) return h(dc, l);
    if (!dc) return GDI_ERROR;
    return l == 0 ? 0 : GDI_ERROR;             /* only LTR exists before Windows 98/2000 */
}

REXAPI BOOL WINAPI rex_GetICMProfileW(HDC dc, LPDWORD n, LPWSTR out)
{
    typedef BOOL (WINAPI *P)(HDC, LPDWORD, LPWSTR);
    P h = (P)G14("GetICMProfileW");
    if (h) return h(dc, n, out);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;                       /* no colour management: callers use sRGB */
}

/* OpenGL pixel formats.  NT 3.1's GDI32 has none of the five functions (they
 * and OpenGL came with NT 3.5).  When an OPENGL32.DLL is installed there the
 * calls go to it - to its export of the same name, else to wglXxx (the names
 * Microsoft's and Mesa's OPENGL32 use); without one they fail and the caller
 * takes its non-OpenGL path. */
FARPROC rexsh_glpf(const char *name);
/* GDI32's own; on Windows NT 3.1 never: a GDI32 that has the five there was
 * given them by a display driver (WINVBE 1.3) and forwards them to "OPENGL32",
 * which is the one beside the program when there is one - no program with
 * RetroExtender's OPENGL32.DLL started any more (rexfix.h has the imports).
 * Later systems have the five for their own OPENGL32.DLL; a program
 * there, without a display driver that has OpenGL, gets RetroExtender's (rexl_soft_gl), which knows nothing of a format
 * chosen in GDI32: no context, "no OpenGL 3.1 or newer context could be made"
 * (measured: Falcon 1.4.5 on NT 3.51).  Where that DLL is, it is asked. */
FARPROC rexsh_gdipf(const char *name)
{
    if (rexl_nt31_gl() || (rexl_soft_gl("OPENGL32.DLL") && rexsh_glpf(name))) return NULL;
    return host14("GDI32.DLL", name);
}
FARPROC rexsh_glpf(const char *name)
{
    static HMODULE gl; static int tried;
    char w[40]; FARPROC f;
    if (!tried) {
        tried = 1; gl = GetModuleHandleA("OPENGL32.DLL");
        if (rexl_soft_gl("OPENGL32.DLL") && !rexl_nt31_gl()) gl = GetModuleHandleA("RXOPENGL.DLL");       /* (the system has one of the name: REXLDR's alias; the other may be loaded as well) */
        /* (nobody has it yet: GDI32 of later systems loads it here.  Java 1.3 asks for a pixel format before its first window, and
         * ended without one.  On Windows NT 3.x it is RetroExtender's, as for a program that imports it: rexlegacy.h) */
        if (!gl && rexl_soft_gl("OPENGL32.DLL")) {
            HMODULE core = GetModuleHandleA("REXCORE.DLL"); typedef HMODULE (WINAPI *ND)(LPCSTR); ND nd = core ? (ND)GetProcAddress(core, "RexNeedDll") : NULL;
            if (nd) gl = nd("OPENGL32.DLL");
        }
        if (!gl) gl = LoadLibraryA("OPENGL32.DLL");
        if (gl && rexl_soft_gl("OPENGL32.DLL") && !rexl_nt31_gl() && gl == GetModuleHandleA("OPENGL32.DLL") && GetProcAddress(GetModuleHandleA("GDI32.DLL"), name)) gl = NULL;      /* (the system's own: GDI32 knows the way) */
    }
    if (!gl) return NULL;
    f = GetProcAddress(gl, name);
    if (!f && lstrlenA(name) < 36) { lstrcpyA(w, "wgl"); lstrcatA(w, name); f = GetProcAddress(gl, w); }
    return f;
}
REXAPI int WINAPI rex_ChoosePixelFormat(HDC dc, const void *pfd)
{
    typedef int (WINAPI *P)(HDC, const void *);
    P h = (P)rexsh_gdipf("ChoosePixelFormat");
    if (!h) h = (P)rexsh_glpf("ChoosePixelFormat");
    if (h) return h(dc, pfd);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return 0;
}
REXAPI BOOL WINAPI rex_SetPixelFormat(HDC dc, int f, const void *pfd)
{
    typedef BOOL (WINAPI *P)(HDC, int, const void *);
    P h = (P)rexsh_gdipf("SetPixelFormat");
    if (!h) h = (P)rexsh_glpf("SetPixelFormat");
    if (h) return h(dc, f, pfd);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}
REXAPI BOOL WINAPI rex_SwapBuffers(HDC dc)
{
    typedef BOOL (WINAPI *P)(HDC);
    P h = (P)rexsh_gdipf("SwapBuffers");
    if (!h) h = (P)rexsh_glpf("SwapBuffers");
    if (h) return h(dc);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

/* ======================================================================== */
/*  comdlg32 / winspool / shlwapi / msi                                     */
/* ======================================================================== */
/* PrintDlgEx: shimapi237.c */

/* the default printer is WIN.INI's [windows] device=<name>,<driver>,<port> */
REXAPI BOOL WINAPI rex_GetDefaultPrinterW(LPWSTR buf, LPDWORD pcch)
{
    typedef BOOL (WINAPI *P)(LPWSTR, LPDWORD);
    P h = (P)host14("WINSPOOL.DRV", "GetDefaultPrinterW");
    char dev[260]; int k; DWORD need;
    if (h) return h(buf, pcch);
    if (!pcch) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    GetProfileStringA("windows", "device", "", dev, sizeof dev);
    for (k = 0; dev[k] && dev[k] != ','; k++) ;
    dev[k] = 0;
    if (!dev[0]) { SetLastError(ERROR_FILE_NOT_FOUND); return FALSE; }
    need = (DWORD)MultiByteToWideChar(CP_ACP, 0, dev, -1, NULL, 0);
    if (!buf || *pcch < need) { *pcch = need; SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    MultiByteToWideChar(CP_ACP, 0, dev, -1, buf, (int)*pcch);
    *pcch = need;
    return TRUE;
}

/* shlwapi!IsOS (ordinal 437): what kind of Windows the program is told of.  The SHLWAPI that is put beside programs says yes
 * to nearly everything - "member of a domain" among it: Chrome told a private computer's user "Your device is managed by
 * your organization". */
DWORD WINAPI rex_NetGetJoinInformation(LPCWSTR server, LPWSTR *name, int *status);          /* shimapi171.c */
DWORD WINAPI rex_NetApiBufferFree(LPVOID p);
BOOL WINAPI rex_GetVersionExW(LPOSVERSIONINFOW v);
int rexsh_says64(void);                                  /* shimapi530.c */
REXAPI BOOL WINAPI rex_IsOS(DWORD q)
{
    typedef BOOL (WINAPI *P)(DWORD); typedef DWORD (WINAPI *PF)(void *);
    struct { OSVERSIONINFOW v; WORD spmaj, spmin, suite; BYTE type, res; } o; DWORD v = GetVersion(), ver; int nt, server, home, own = is_nt14() && LOBYTE(LOWORD(v)) >= 5;
    P h = own ? (P)host14("SHLWAPI.DLL", "IsOS") : NULL;
    if (own && !h) { HMODULE m = GetModuleHandleA("SHLWAPI.DLL"); h = m ? (P)GetProcAddress(m, (LPCSTR)437) : NULL; }
    if (q == 30) return (h && h(q)) || rexsh_says64();      /* OS_WOW6432: NSIS asks this, and without it writes nothing into the 64-bit view of the registry (shimapi530.c) */
    if (h) return h(q);
    memset(&o, 0, sizeof o); o.v.dwOSVersionInfoSize = sizeof o;
    if (!rex_GetVersionExW((LPOSVERSIONINFOW)&o)) { memset(&o, 0, sizeof o); o.v.dwOSVersionInfoSize = sizeof o.v; rex_GetVersionExW(&o.v); }
    nt = o.v.dwPlatformId == 2; ver = o.v.dwMajorVersion * 100 + o.v.dwMinorVersion; server = nt && o.type > 1; home = nt && (o.suite & 0x0200);
    switch (q) {
    case 0:  return !nt;                                   /* OS_WINDOWS */
    case 1:  return nt;                                    /* OS_NT */
    case 2:  return !nt;                                   /* OS_WIN95ORGREATER */
    case 3:  return nt && ver >= 400;                      /* OS_NT4ORGREATER */
    case 5:  return !nt && ver >= 410;                     /* OS_WIN98ORGREATER */
    case 6:  return !nt && ver == 410 && LOWORD(o.v.dwBuildNumber) == 1998;
    case 7:  return nt && ver >= 500;                      /* OS_WIN2000ORGREATER */
    case 8:  return nt && ver == 500 && !server;           /* OS_WIN2000PRO */
    case 9:  return nt && ver == 500 && server && !(o.suite & 0x82);
    case 10: return nt && ver == 500 && server && (o.suite & 0x82) == 2;
    case 11: return nt && ver == 500 && server && (o.suite & 0x80);
    case 14: return nt && rex_GetSystemMetrics(0x1000) != 0;   /* OS_TERMINALCLIENT: SM_REMOTESESSION */
    case 16: return !nt && ver == 400;                     /* OS_WIN95_GOLD */
    case 17: return !nt && ver >= 490;                     /* OS_MEORGREATER */
    case 18: return nt && ver >= 501;                      /* OS_XPORGREATER */
    case 19: return home;                                  /* OS_HOME */
    case 20: return nt && ver >= 501 && !server && !home;  /* OS_PROFESSIONAL */
    case 21: return server && (o.suite & 0x80) != 0;       /* OS_DATACENTER */
    case 22: return server && (o.suite & 0x82) == 2;       /* OS_ADVSERVER */
    case 23: return server && !(o.suite & 0x82);           /* OS_SERVER */
    case 29: return server;                                /* OS_ANYSERVER */
    case 31: return server && (o.suite & 0x0400) != 0;     /* OS_WEBSERVER */
    case 32: return server && (o.suite & 0x21) != 0;       /* OS_SMALLBUSINESSSERVER */
    case 28: {                                             /* OS_DOMAINMEMBER */
        LPWSTR n = NULL; int st = 0; HMODULE m = GetModuleHandleA("NETAPI32.DLL"); PF f = m ? (PF)GetProcAddress(m, "NetApiBufferFree") : NULL;
        if (rex_NetGetJoinInformation(NULL, &n, &st)) return FALSE;
        if (n) { if (f) f(n); else rex_NetApiBufferFree(n); }
        return st == 3;
    }
    }
    return FALSE;                                          /* sessions, tablets: there are none here */
}

/* Windows Installer: none on these systems */
#define RX_ERROR_UNKNOWN_PRODUCT 1605L
#define RX_ERROR_INSTALL_SERVICE_FAILURE 1601L
REXAPI UINT WINAPI rex_MsiCloseHandle(DWORD h) { (void)h; return ERROR_SUCCESS; }
REXAPI UINT WINAPI rex_MsiOpenDatabaseW(LPCWSTR p, LPCWSTR m, DWORD *h)
{ (void)p; (void)m; if (h) *h = 0; return (UINT)RX_ERROR_INSTALL_SERVICE_FAILURE; }
REXAPI UINT WINAPI rex_MsiDatabaseOpenViewW(DWORD db, LPCWSTR q, DWORD *v)
{ (void)db; (void)q; if (v) *v = 0; return ERROR_INVALID_HANDLE; }
REXAPI UINT WINAPI rex_MsiViewExecute(DWORD v, DWORD r) { (void)v; (void)r; return ERROR_INVALID_HANDLE; }
REXAPI UINT WINAPI rex_MsiViewFetch(DWORD v, DWORD *r) { (void)v; if (r) *r = 0; return ERROR_INVALID_HANDLE; }
REXAPI UINT WINAPI rex_MsiRecordGetStringW(DWORD r, UINT f, LPWSTR b, LPDWORD n)
{ (void)r; (void)f; if (b && n && *n) b[0] = 0; return ERROR_INVALID_HANDLE; }
REXAPI UINT WINAPI rex_MsiGetProductInfoW(LPCWSTR p, LPCWSTR a, LPWSTR b, LPDWORD n)
{ (void)p; (void)a; if (b && n && *n) b[0] = 0; return (UINT)RX_ERROR_UNKNOWN_PRODUCT; }
