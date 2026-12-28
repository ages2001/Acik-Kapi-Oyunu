/*
 * rexshort.c - shortcut creation across shell personalities
 * by the Retro Driver Consortium (initial development: ages2001)
 */
#include <windows.h>
#include "rexlegacy.h"
#include <ddeml.h>
#include "rexshort.h"

/* ======================================================================== */
/*  Explorer .lnk via IShellLink (NT4 / 9x / 2000 / XP)                     */
/*                                                                          */
/*  One binary for every tier: ole32/shell32 are loaded at run time, so the */
/*  image has no static dependency that NT 3.1 (no OLE32, no shell32 COM)   */
/*  or Windows 95 RTM (no SHGetSpecialFolderPathA) would refuse to load.    */
/* ======================================================================== */
#include <objbase.h>
#include <shlobj.h>

static const GUID REX_CLSID_ShellLink =
    {0x00021401,0x0000,0x0000,{0xC0,0x00,0x00,0x00,0x00,0x00,0x00,0x46}};
static const GUID REX_IID_IShellLinkA =
    {0x000214EE,0x0000,0x0000,{0xC0,0x00,0x00,0x00,0x00,0x00,0x00,0x46}};
static const GUID REX_IID_IPersistFile =
    {0x0000010B,0x0000,0x0000,{0xC0,0x00,0x00,0x00,0x00,0x00,0x00,0x46}};

typedef HRESULT (WINAPI *PFN_COINIT)(LPVOID);
typedef void    (WINAPI *PFN_COUNINIT)(void);
typedef HRESULT (WINAPI *PFN_COCREATE)(REFCLSID, LPUNKNOWN, DWORD, REFIID, LPVOID *);

int rex_make_lnk(const char *lnkpath, const char *target, const char *args,
                 const char *workdir, const char *iconpath, int iconindex,
                 const char *description)
{
    HMODULE ole = LoadLibraryA("OLE32.DLL");
    PFN_COINIT   coinit;  PFN_COUNINIT couninit;  PFN_COCREATE cocreate;
    IShellLinkA  *sl = NULL;
    IPersistFile *pf = NULL;
    HRESULT hr;
    WCHAR    wpath[MAX_PATH];
    int rc = 0;

    if (!ole) return 0;                    /* NT 3.x: Program Manager path  */
    coinit   = (PFN_COINIT)  GetProcAddress(ole, "CoInitialize");
    couninit = (PFN_COUNINIT)GetProcAddress(ole, "CoUninitialize");
    cocreate = (PFN_COCREATE)GetProcAddress(ole, "CoCreateInstance");
    if (!coinit || !couninit || !cocreate) { FreeLibrary(ole); return 0; }

    coinit(NULL);
    hr = cocreate(&REX_CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER,
                  &REX_IID_IShellLinkA, (void **)&sl);
    if (FAILED(hr) || sl == NULL) { couninit(); FreeLibrary(ole); return 0; }

    sl->lpVtbl->SetPath(sl, target);
    if (args    && *args)    sl->lpVtbl->SetArguments(sl, args);
    if (workdir && *workdir) sl->lpVtbl->SetWorkingDirectory(sl, workdir);
    if (iconpath&& *iconpath)sl->lpVtbl->SetIconLocation(sl, iconpath, iconindex);
    if (description)         sl->lpVtbl->SetDescription(sl, description);

    hr = sl->lpVtbl->QueryInterface(sl, &REX_IID_IPersistFile, (void **)&pf);
    if (SUCCEEDED(hr) && pf) {
        MultiByteToWideChar(CP_ACP, 0, lnkpath, -1, wpath, MAX_PATH);
        hr = pf->lpVtbl->Save(pf, wpath, TRUE);
        rc = SUCCEEDED(hr);
        pf->lpVtbl->Release(pf);
    }
    sl->lpVtbl->Release(sl);
    couninit();
    FreeLibrary(ole);
    return rc;
}

/* The user's Desktop folder on any Explorer host:
 *   SHGetSpecialFolderPathA       (shell32 4.71+, IE4 desktop update)
 *   SHGetSpecialFolderLocation +  (Windows 95 / NT 4.0 RTM shell32)
 *     SHGetPathFromIDListA
 *   "Shell Folders\Desktop"       (registry, last resort)          */
static int shell_dir(int csidl, const char *reg, char *out)
{
    typedef BOOL    (WINAPI *PFN_SGSFP)(HWND, LPSTR, int, BOOL);
    typedef HRESULT (WINAPI *PFN_SGSFL)(HWND, int, LPITEMIDLIST *);
    typedef BOOL    (WINAPI *PFN_SGPFI)(LPCITEMIDLIST, LPSTR);
    typedef HRESULT (WINAPI *PFN_SGM)(LPMALLOC *);
    HMODULE sh = rexl_syslib("SHELL32.DLL");
    char tmp[MAX_PATH];
    int ok = 0;
    if (sh) {
        PFN_SGSFP p1 = (PFN_SGSFP)GetProcAddress(sh, "SHGetSpecialFolderPathA");
        PFN_SGSFL p2 = (PFN_SGSFL)GetProcAddress(sh, "SHGetSpecialFolderLocation");
        PFN_SGPFI p3 = (PFN_SGPFI)GetProcAddress(sh, "SHGetPathFromIDListA");
        PFN_SGM   p4 = (PFN_SGM)  GetProcAddress(sh, "SHGetMalloc");
        tmp[0] = 0;
        if (p1 && p1(NULL, tmp, csidl, FALSE) && tmp[0]) ok = 1;
        if (!ok && p2 && p3) {
            LPITEMIDLIST pidl = NULL;
            if (SUCCEEDED(p2(NULL, csidl, &pidl)) && pidl) {
                if (p3(pidl, tmp) && tmp[0]) ok = 1;
                if (p4) { LPMALLOC m = NULL;
                          if (SUCCEEDED(p4(&m)) && m) { m->lpVtbl->Free(m, pidl);
                                                        m->lpVtbl->Release(m); } }
            }
        }
        FreeLibrary(sh);
    }
    if (!ok) {
        HKEY k; DWORD t, n = sizeof tmp;
        if (RegOpenKeyExA(HKEY_CURRENT_USER,
              "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Shell Folders",
              0, KEY_READ, &k) == ERROR_SUCCESS) {
            if (RegQueryValueExA(k, reg, NULL, &t, (LPBYTE)tmp, &n) == ERROR_SUCCESS
                && t == REG_SZ && tmp[0]) ok = 1;
            RegCloseKey(k);
        }
    }
    if (ok) lstrcpyA(out, tmp);   /* callers pass MAX_PATH buffers */
    return ok;
}
int rex_desktop_dir(char *out, int cb) { (void)cb; return shell_dir(CSIDL_DESKTOPDIRECTORY, "Desktop", out); }
int rex_programs_dir(char *out, int cb) { (void)cb; return shell_dir(CSIDL_PROGRAMS, "Programs", out); }

/* ======================================================================== */
/*  Program Manager group via DDE (Win32s / NT 3.1 / 3.5x)                  */
/* ======================================================================== */
static DWORD  g_dde = 0;
static HCONV  g_conv = NULL;

static HDDEDATA CALLBACK dde_cb(UINT t, UINT f, HCONV c, HSZ h1, HSZ h2,
                                HDDEDATA d, ULONG_PTR a, ULONG_PTR b)
{ (void)t;(void)f;(void)c;(void)h1;(void)h2;(void)d;(void)a;(void)b; return 0; }

static int dde_exec(const char *cmd)
{
    HDDEDATA r;
    if (g_conv == NULL) return 0;
    r = DdeClientTransaction((LPBYTE)cmd, (DWORD)(lstrlenA(cmd) + 1),
                             g_conv, 0, 0, XTYP_EXECUTE, 5000, NULL);
    if (r) { DdeFreeDataHandle(r); return 1; }
    return 0;
}

int rex_progman_begin(const char *group)
{
    HSZ svc, topic;
    char cmd[320];

    if (DdeInitializeA(&g_dde, dde_cb, APPCMD_CLIENTONLY, 0) != DMLERR_NO_ERROR)
        return 0;
    svc   = DdeCreateStringHandleA(g_dde, "PROGMAN", CP_WINANSI);
    topic = DdeCreateStringHandleA(g_dde, "PROGMAN", CP_WINANSI);
    g_conv = DdeConnect(g_dde, svc, topic, NULL);
    DdeFreeStringHandle(g_dde, svc);
    DdeFreeStringHandle(g_dde, topic);
    if (g_conv == NULL) { DdeUninitialize(g_dde); g_dde = 0; return 0; }

    wsprintfA(cmd, "[CreateGroup(%s)]", group);
    dde_exec(cmd);
    dde_exec("[ShowGroup(1,1)]");
    return 1;
}

int rex_progman_slot = -1;
int rex_progman_additem(const char *cmdline, const char *name,
                        const char *iconpath, int iconindex)
{
    char cmd[640];
    /* a reinstall replaces the item of the same name instead of adding a
     * second one (ReplaceItem fails harmlessly when there is none) */
    wsprintfA(cmd, "[ReplaceItem(%s)]", name);
    if (!dde_exec(cmd)) {
        /* a Program Manager without ReplaceItem: remove every older copy */
        int k;
        wsprintfA(cmd, "[DeleteItem(%s)]", name);
        for (k = 0; k < 16 && dde_exec(cmd); k++) ;
    }
    if (iconpath && *iconpath)
        wsprintfA(cmd, "[AddItem(%s,%s,%s,%d)]", cmdline, name, iconpath, iconindex);
    else
        wsprintfA(cmd, "[AddItem(%s,%s)]", cmdline, name);
    if (rex_progman_slot >= 0 && iconpath && *iconpath)
        wsprintfA(cmd + lstrlenA(cmd) - 2, ",%d,0)]", rex_progman_slot * GetSystemMetrics(SM_CXICONSPACING));
    return dde_exec(cmd);
}

int rex_progman_delgroup(const char *group)
{
    char cmd[320];
    int ok;
    if (!rex_progman_begin(group)) return 0;   /* ensures a connection       */
    wsprintfA(cmd, "[DeleteGroup(%s)]", group);
    ok = dde_exec(cmd);
    rex_progman_end();
    return ok;
}

void rex_progman_end(void)
{
    if (g_conv) { DdeDisconnect(g_conv); g_conv = NULL; }
    if (g_dde)  { DdeUninitialize(g_dde); g_dde = 0; }
}
