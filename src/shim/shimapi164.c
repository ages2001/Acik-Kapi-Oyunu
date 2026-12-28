/*
 * shimapi164.c - RetroExtender shim, batch 164: long file names on Windows
 *                NT 3.1 for the other functions that take a file's path
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * shimapi90.c keeps long names on NT 3.1's FAT drives and shimapi26.c hands
 * the short ones to CreateFile, DeleteFile, FindFirstFile and so on.  A path
 * reaches the system through many more doors: a font to add, a metafile, a
 * sound, a help file, the rights of a file, a folder to watch, a search along
 * a path.  With "C:\Program Files\..." each of them fails on NT 3.1
 * (measured: GetFileSecurity answers ERROR_INVALID_NAME for the data folder
 * "Microsoft Help", and Office 2007's help system took that for "no access").
 *
 *   kernel32  SearchPath OpenFile _lopen _lcreat FindFirstChangeNotification
 *   advapi32  GetFileSecurity SetFileSecurity
 *   gdi32     AddFontResource RemoveFontResource CreateScalableFontResource
 *             GetEnhMetaFile CopyEnhMetaFile CreateEnhMetaFile
 *             GetMetaFile CopyMetaFile CreateMetaFile
 *   user32    WinHelp
 *   shell32   FindExecutable (ExtractIcon: shimapi146.c)
 *   winmm     sndPlaySound PlaySound mmioOpen mciSendString mciSendCommand
 *
 * Programs get these only on NT 3.1 (rexhost.h, rexh_path31; MCI's four on
 * every NT before 2000, shimapi281.c).  A path that has
 * no long name in it goes on as it came.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#define REXAPI
const WCHAR *rexsh_lfn(const WCHAR *in, WCHAR *out, int cap, int create);               /* shimapi90.c */
const char *rexsh_lfn_a(const char *in, char *out, int cap, int create);
void rexsh_lfn_gone(const WCHAR *p, int check);
int rexsh_lfn_active(void);
const WCHAR *rexsh_lfn_long(const WCHAR *in, WCHAR *out, int cap);

static FARPROC sys164(const char *dll, const char *fn)
{
    HMODULE m = GetModuleHandleA(dll); FARPROC p;
    if (!m) m = rexsh_host_lib(dll);
    p = m ? GetProcAddress(m, fn) : NULL;
    if (!p) SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return p;
}
#define PL (MAX_PATH * 2)
#define W1(n, p, c) WCHAR n##b[PL]; LPCWSTR n = rexsh_lfn(p, n##b, PL, c)
#define A1(n, p, c) char n##b[PL]; LPCSTR n = rexsh_lfn_a(p, n##b, PL, c)
/* name, type of the result and value without the function, parameters, the call: x is the path in its short form */
#define WRAP(ret, bad, conv, fn, params, path, create, dll, types, args) \
    REXAPI ret WINAPI rex_##fn params \
    { typedef ret (WINAPI *P) types; P p = (P)sys164(dll, #fn); conv(x, path, create); return p ? p args : bad; }

WRAP(HANDLE, INVALID_HANDLE_VALUE, W1, FindFirstChangeNotificationW, (LPCWSTR d, BOOL sub, DWORD fl), d, 0, "KERNEL32.DLL", (LPCWSTR, BOOL, DWORD), (x, sub, fl))
WRAP(HANDLE, INVALID_HANDLE_VALUE, A1, FindFirstChangeNotificationA, (LPCSTR d, BOOL sub, DWORD fl), d, 0, "KERNEL32.DLL", (LPCSTR, BOOL, DWORD), (x, sub, fl))
/* (read only: a file REX prepared in place as it was before, shimapi167.c) */
const char *rexsh_orig_a(const char *p, char *out);
REXAPI HFILE WINAPI rex__lopen(LPCSTR f, int mode)
{
    typedef HFILE (WINAPI *P)(LPCSTR, int); P p = (P)sys164("KERNEL32.DLL", "_lopen"); char o[PL]; A1(x, f, 0);
    return p ? p((mode & 3) == OF_READ ? rexsh_orig_a(x, o) : x, mode) : HFILE_ERROR;
}
static void gone164(const char *x)                                                       /* (made or deleted: the list of the long names; keeps the last error) */
{ WCHAR w[PL]; if (rexsh_lfn_active() && x && MultiByteToWideChar(CP_ACP, 0, x, -1, w, PL)) rexsh_lfn_gone(w, 1); }
REXAPI HFILE WINAPI rex__lcreat(LPCSTR f, int attr)
{
    typedef HFILE (WINAPI *P)(LPCSTR, int); P p = (P)sys164("KERNEL32.DLL", "_lcreat"); HFILE h; int k = f ? lstrlenA(f) : 0; A1(x, f, 1);
    if (k && (f[k - 1] == '/' || f[k - 1] == '\\')) { SetLastError(ERROR_INVALID_NAME); return HFILE_ERROR; }     /* a folder's name (NT 3.1 made a file of it) */
    h = p ? p(x, attr) : HFILE_ERROR;
    if (h == HFILE_ERROR) gone164(x);
    return h;
}
/* the path it notes down has the long names, where they fit; size and error are in it too (NT 3.1 leaves the size as it was) */
REXAPI HFILE WINAPI rex_OpenFile(LPCSTR f, LPOFSTRUCT o, UINT st)
{
    typedef HFILE (WINAPI *P)(LPCSTR, LPOFSTRUCT, UINT); P p = (P)sys164("KERNEL32.DLL", "OpenFile"); HFILE h; DWORD e; char fp[PL], *part; A1(x, f, (st & OF_CREATE) != 0);
    if ((st & OF_REOPEN) && o) x = f = o->szPathName;                                    /* (the path in it counts then) */
    if (x == f && (st & OF_REOPEN) && o) x = rexsh_lfn_a(f, xb, PL, 0);
    if (x == xb && (st & OF_REOPEN) && o && lstrlenA(x) < OFS_MAXPATHNAME) lstrcpyA(o->szPathName, x);
    if (o && f && !(st & OF_REOPEN) && (f[0] == '.' || f[0] == '\\' || f[0] == '/' || (f[0] && f[1] == ':')) &&
        GetFullPathNameA(f, PL, fp, &part) >= OFS_MAXPATHNAME) {                          /* no room for it there */
        if (st & OF_CREATE) gone164(x);
        o->nErrCode = ERROR_FILENAME_EXCED_RANGE; SetLastError(ERROR_FILENAME_EXCED_RANGE);
        return HFILE_ERROR;
    }
    h = p ? p(x, o, st) : HFILE_ERROR; e = GetLastError();
    if ((st & OF_DELETE) ? h != HFILE_ERROR : (st & OF_CREATE) && h == HFILE_ERROR) gone164(x);
    if (o && h != HFILE_ERROR) {
        WCHAR w[PL], l[PL]; const WCHAR *r; char a[PL];
        o->cBytes = sizeof *o; o->nErrCode = 0;
        if (rexsh_lfn_active() && MultiByteToWideChar(CP_OEMCP, 0, o->szPathName, -1, w, PL) && (r = rexsh_lfn_long(w, l, PL)) != w &&
            WideCharToMultiByte(CP_OEMCP, 0, r, -1, a, PL, NULL, NULL) && lstrlenA(a) < OFS_MAXPATHNAME) lstrcpyA(o->szPathName, a);
    } else if (o) {
        o->nErrCode = (WORD)e;
        if (x == xb && f && !(st & OF_REOPEN) && GetFullPathNameA(f, PL, fp, &part) && lstrlenA(fp) < OFS_MAXPATHNAME) lstrcpyA(o->szPathName, fp);     /* not the short name made up for it */
    }
    SetLastError(e);
    return h;
}

WRAP(BOOL, FALSE, W1, GetFileSecurityW, (LPCWSTR f, SECURITY_INFORMATION si, PSECURITY_DESCRIPTOR sd, DWORD n, LPDWORD need), f, 0, "ADVAPI32.DLL", (LPCWSTR, SECURITY_INFORMATION, PSECURITY_DESCRIPTOR, DWORD, LPDWORD), (x, si, sd, n, need))
WRAP(BOOL, FALSE, A1, GetFileSecurityA, (LPCSTR f, SECURITY_INFORMATION si, PSECURITY_DESCRIPTOR sd, DWORD n, LPDWORD need), f, 0, "ADVAPI32.DLL", (LPCSTR, SECURITY_INFORMATION, PSECURITY_DESCRIPTOR, DWORD, LPDWORD), (x, si, sd, n, need))
WRAP(BOOL, FALSE, W1, SetFileSecurityW, (LPCWSTR f, SECURITY_INFORMATION si, PSECURITY_DESCRIPTOR sd), f, 0, "ADVAPI32.DLL", (LPCWSTR, SECURITY_INFORMATION, PSECURITY_DESCRIPTOR), (x, si, sd))
WRAP(BOOL, FALSE, A1, SetFileSecurityA, (LPCSTR f, SECURITY_INFORMATION si, PSECURITY_DESCRIPTOR sd), f, 0, "ADVAPI32.DLL", (LPCSTR, SECURITY_INFORMATION, PSECURITY_DESCRIPTOR), (x, si, sd))

/* (NT 3.1's font functions take a module handle in the low word as well) */
#define NAME(p) (((ULONG_PTR)(p) >> 16) ? (p) : NULL)
#define WRAPF(ret, conv, T, fn) \
    REXAPI ret WINAPI rex_##fn(T f) \
    { typedef ret (WINAPI *P)(T); P p = (P)sys164("GDI32.DLL", #fn); conv(x, NAME(f), 0); return p ? p(x ? x : f) : 0; }
WRAPF(int, W1, LPCWSTR, AddFontResourceW)
WRAPF(int, A1, LPCSTR, AddFontResourceA)
WRAPF(BOOL, W1, LPCWSTR, RemoveFontResourceW)
WRAPF(BOOL, A1, LPCSTR, RemoveFontResourceA)
REXAPI BOOL WINAPI rex_CreateScalableFontResourceW(DWORD hid, LPCWSTR res, LPCWSTR font, LPCWSTR dir)
{
    typedef BOOL (WINAPI *P)(DWORD, LPCWSTR, LPCWSTR, LPCWSTR); P p = (P)sys164("GDI32.DLL", "CreateScalableFontResourceW");
    W1(r, res, 1); W1(f, font, 0); W1(d, dir, 0);
    return p ? p(hid, r, f, d) : FALSE;
}
REXAPI BOOL WINAPI rex_CreateScalableFontResourceA(DWORD hid, LPCSTR res, LPCSTR font, LPCSTR dir)
{
    typedef BOOL (WINAPI *P)(DWORD, LPCSTR, LPCSTR, LPCSTR); P p = (P)sys164("GDI32.DLL", "CreateScalableFontResourceA");
    A1(r, res, 1); A1(f, font, 0); A1(d, dir, 0);
    return p ? p(hid, r, f, d) : FALSE;
}
WRAP(HENHMETAFILE, NULL, W1, GetEnhMetaFileW, (LPCWSTR f), f, 0, "GDI32.DLL", (LPCWSTR), (x))
WRAP(HENHMETAFILE, NULL, A1, GetEnhMetaFileA, (LPCSTR f), f, 0, "GDI32.DLL", (LPCSTR), (x))
WRAP(HENHMETAFILE, NULL, W1, CopyEnhMetaFileW, (HENHMETAFILE m, LPCWSTR f), f, 1, "GDI32.DLL", (HENHMETAFILE, LPCWSTR), (m, x))
WRAP(HENHMETAFILE, NULL, A1, CopyEnhMetaFileA, (HENHMETAFILE m, LPCSTR f), f, 1, "GDI32.DLL", (HENHMETAFILE, LPCSTR), (m, x))
WRAP(HDC, NULL, W1, CreateEnhMetaFileW, (HDC dc, LPCWSTR f, const RECT *r, LPCWSTR t), f, 1, "GDI32.DLL", (HDC, LPCWSTR, const RECT *, LPCWSTR), (dc, x, r, t))
WRAP(HDC, NULL, A1, CreateEnhMetaFileA, (HDC dc, LPCSTR f, const RECT *r, LPCSTR t), f, 1, "GDI32.DLL", (HDC, LPCSTR, const RECT *, LPCSTR), (dc, x, r, t))
WRAP(HMETAFILE, NULL, W1, GetMetaFileW, (LPCWSTR f), f, 0, "GDI32.DLL", (LPCWSTR), (x))
WRAP(HMETAFILE, NULL, A1, GetMetaFileA, (LPCSTR f), f, 0, "GDI32.DLL", (LPCSTR), (x))
WRAP(HMETAFILE, NULL, W1, CopyMetaFileW, (HMETAFILE m, LPCWSTR f), f, 1, "GDI32.DLL", (HMETAFILE, LPCWSTR), (m, x))
WRAP(HMETAFILE, NULL, A1, CopyMetaFileA, (HMETAFILE m, LPCSTR f), f, 1, "GDI32.DLL", (HMETAFILE, LPCSTR), (m, x))
WRAP(HDC, NULL, W1, CreateMetaFileW, (LPCWSTR f), f, 1, "GDI32.DLL", (LPCWSTR), (x))
WRAP(HDC, NULL, A1, CreateMetaFileA, (LPCSTR f), f, 1, "GDI32.DLL", (LPCSTR), (x))

/* "file>window" is one string: only the file has a path */
REXAPI BOOL WINAPI rex_WinHelpW(HWND w, LPCWSTR f, UINT cmd, ULONG_PTR data)
{
    typedef BOOL (WINAPI *P)(HWND, LPCWSTR, UINT, ULONG_PTR); P p = (P)sys164("USER32.DLL", "WinHelpW"); WCHAR a[PL], b[PL]; LPCWSTR x = f; int i;
    if (f) {
        for (i = 0; f[i] && f[i] != '>' && i < PL - 1; i++) a[i] = f[i];
        a[i] = 0;
        if (rexsh_lfn(a, b, PL, 0) == b && lstrlenW(b) + lstrlenW(f + i) < PL) { lstrcatW(b, f + i); x = b; }
    }
    return p ? p(w, x, cmd, data) : FALSE;
}
REXAPI BOOL WINAPI rex_WinHelpA(HWND w, LPCSTR f, UINT cmd, ULONG_PTR data)
{
    typedef BOOL (WINAPI *P)(HWND, LPCSTR, UINT, ULONG_PTR); P p = (P)sys164("USER32.DLL", "WinHelpA"); char a[PL], b[PL]; LPCSTR x = f; int i;
    if (f) {
        for (i = 0; f[i] && f[i] != '>' && i < PL - 1; i++) a[i] = f[i];
        a[i] = 0;
        if (rexsh_lfn_a(a, b, PL, 0) == b && lstrlenA(b) + lstrlenA(f + i) < PL) { lstrcatA(b, f + i); x = b; }
    }
    return p ? p(w, x, cmd, data) : FALSE;
}
/* the program of the user's own classes and default programs, which the system's SHELL32 before Windows 2000 does not see */
int WINAPI rex_RexOpenCommand(LPCSTR what, LPSTR cmd, int cap);              /* shimapi192.c */
static int opens164(LPCSTR f, LPSTR out)
{
    char c[1400]; int i, q; DWORD v = GetVersion();
    if (!((v & 0x80000000UL) || LOBYTE(LOWORD(v)) < 5) || !rex_RexOpenCommand(f, c, sizeof c)) return 0;
    q = c[0] == '"';
    for (i = q; c[i] && c[i] != (q ? '"' : ' '); i++) ;
    if (i == q || i - q >= MAX_PATH) return 0;
    c[i] = 0; lstrcpyA(out, c + q);
    return 1;
}
REXAPI HINSTANCE WINAPI rex_FindExecutableW(LPCWSTR f, LPCWSTR dir, LPWSTR out)
{
    typedef HINSTANCE (WINAPI *P)(LPCWSTR, LPCWSTR, LPWSTR); P p = (P)sys164("SHELL32.DLL", "FindExecutableW");
    HINSTANCE r; char a[PL], o[MAX_PATH];
    W1(x, f, 0); W1(d, dir, 0);
    r = p ? p(x, d, out) : (HINSTANCE)31;                        /* SE_ERR_NOASSOC */
    if ((INT_PTR)r == 31 && f && out && WideCharToMultiByte(CP_ACP, 0, f, -1, a, PL, NULL, NULL) && opens164(a, o) && MultiByteToWideChar(CP_ACP, 0, o, -1, out, MAX_PATH)) r = (HINSTANCE)33;
    return r;
}
REXAPI HINSTANCE WINAPI rex_FindExecutableA(LPCSTR f, LPCSTR dir, LPSTR out)
{
    typedef HINSTANCE (WINAPI *P)(LPCSTR, LPCSTR, LPSTR); P p = (P)sys164("SHELL32.DLL", "FindExecutableA");
    HINSTANCE r;
    A1(x, f, 0); A1(d, dir, 0);
    r = p ? p(x, d, out) : (HINSTANCE)31;
    return (INT_PTR)r == 31 && f && out && opens164(f, out) ? (HINSTANCE)33 : r;
}

/* ---- sound ---- */
#define SND_MEMORY164   0x0004
#define SND_ALIAS164    0x00010000L
#define SND_RES164      0x00040004L
#define SNDFILE(f, fl) ((f) && !((fl) & (SND_MEMORY164 | SND_ALIAS164)) && ((fl) & SND_RES164) != SND_RES164)
#define WRAPS(conv, T, fn) \
    REXAPI BOOL WINAPI rex_##fn(T f, UINT fl) \
    { typedef BOOL (WINAPI *P)(T, UINT); P p = (P)sys164("WINMM.DLL", #fn); conv(x, SNDFILE(f, fl) ? f : NULL, 0); return p ? p(x ? x : f, fl) : FALSE; }
WRAPS(W1, LPCWSTR, sndPlaySoundW)
WRAPS(A1, LPCSTR, sndPlaySoundA)
#define WRAPT(conv, T, fn) \
    REXAPI BOOL WINAPI rex_##fn(T f, HMODULE m, DWORD fl) \
    { typedef BOOL (WINAPI *P)(T, HMODULE, DWORD); P p = (P)sys164("WINMM.DLL", #fn); conv(x, SNDFILE(f, fl) ? f : NULL, 0); return p ? p(x ? x : f, m, fl) : FALSE; }
WRAPT(W1, LPCWSTR, PlaySoundW)
WRAPT(A1, LPCSTR, PlaySoundA)
/* mmioOpen: the name may be changed (MMIO_GETTEMP, MMIO_PARSE), "file.ext+element" is a compound file: both go on as they are */
#define MMIO_CREATE164 0x1000
#define MMIO_KEEP164   0x00020100L                              /* GETTEMP, PARSE */
REXAPI HANDLE WINAPI rex_mmioOpenW(LPWSTR f, LPVOID info, DWORD fl)
{
    typedef HANDLE (WINAPI *P)(LPWSTR, LPVOID, DWORD); P p = (P)sys164("WINMM.DLL", "mmioOpenW"); W1(x, (fl & MMIO_KEEP164) ? NULL : f, (fl & MMIO_CREATE164) != 0);
    return p ? p(x ? (LPWSTR)x : f, info, fl) : NULL;
}
REXAPI HANDLE WINAPI rex_mmioOpenA(LPSTR f, LPVOID info, DWORD fl)
{
    typedef HANDLE (WINAPI *P)(LPSTR, LPVOID, DWORD); P p = (P)sys164("WINMM.DLL", "mmioOpenA"); A1(x, (fl & MMIO_KEEP164) ? NULL : f, (fl & MMIO_CREATE164) != 0);
    return p ? p(x ? (LPSTR)x : f, info, fl) : NULL;
}
/* MCI: open "C:\Program Files\Game\music.mid" type sequencer alias m.  Each
 * word (or quoted string) with a drive or a folder in it is a path. */
static int path164(const WCHAR *s, int n) { int i; for (i = 0; i < n; i++) if (s[i] == '\\' || (s[i] == ':' && i == 1)) return 1; return 0; }
static int mci164(const WCHAR *in, WCHAR *out, int cap)         /* 1: out differs */
{
    WCHAR one[PL], sh[PL]; int o = 0, changed = 0, i, n;
    while (*in) {
        int quoted = *in == '"', mark = quoted; const WCHAR *s = in + quoted, *e;
        if (*in == ' ' || *in == '\t') { if (o + 1 >= cap) return 0; out[o++] = *in++; continue; }
        for (i = 0; (s[i] >= '0' && s[i] <= '9') || ((s[i] | 32) >= 'a' && (s[i] | 32) <= 'z'); i++) ;
        if (i && s[i] == '!') {                                  /* "avivideo!C:\Films\film.avi": the device's name is no part of the path */
            if (o + i + 4 >= cap) return 0;
            if (quoted) out[o++] = '"';
            for (i++; i; i--) out[o++] = *s++;
            mark = !quoted && *s == '"'; if (mark) { quoted = 1; s++; }
        }
        for (e = s; *e && (quoted ? *e != '"' : *e != ' ' && *e != '\t'); e++) ;
        n = (int)(e - s);
        if (n < PL && path164(s, n)) {
            const WCHAR *r;
            for (i = 0; i < n; i++) one[i] = s[i];
            one[n] = 0; r = rexsh_lfn(one, sh, PL, 0);
            if (r == sh) { changed = 1; s = sh; n = lstrlenW(sh); }
        }
        if (o + n + 3 >= cap) return 0;
        if (mark) out[o++] = '"';
        for (i = 0; i < n; i++) out[o++] = s[i];
        if (quoted) { out[o++] = '"'; if (*e) e++; }
        in = e;
    }
    out[o] = 0;
    return changed;
}
/* RetroExtender's film devices where the system has none, and for AVI films its own driver refuses: shimapi281.c */
int rexsh_mci_ready(void); int rexsh_mci_again(DWORD err); int rexsh_mci_avi(const WCHAR *type, const WCHAR *file); int rexsh_mci_other(const WCHAR *in, WCHAR *out, int cap, DWORD err);
REXAPI DWORD WINAPI rex_mciSendStringW(LPCWSTR cmd, LPWSTR ret, UINT n, HWND cb)
{
    typedef DWORD (WINAPI *P)(LPCWSTR, LPWSTR, UINT, HWND); P p = (P)sys164("WINMM.DLL", "mciSendStringW"); WCHAR b[1024], o[1024]; DWORD r, r2; int ours;
    if (!p) return 263;                                          /* MCIERR_INVALID_DEVICE_NAME */
    ours = rexsh_mci_ready();
    if (cmd && mci164(cmd, b, 1024)) cmd = b;
    r = p(cmd, ret, n, cb);
    if (!ours || !cmd || !rexsh_mci_again(r) || !rexsh_mci_other(cmd, o, 1024, r)) return r;
    r2 = p(o, ret, n, cb);
    if (r2 && ret && n) ret[0] = 0;
    return r2 ? r : 0;                                           /* (the system's own answer when neither can) */
}
REXAPI DWORD WINAPI rex_mciSendStringA(LPCSTR cmd, LPSTR ret, UINT n, HWND cb)
{
    typedef DWORD (WINAPI *P)(LPCSTR, LPSTR, UINT, HWND); P p = (P)sys164("WINMM.DLL", "mciSendStringA"); WCHAR w[1024], b[1024], o[1024]; const WCHAR *c = NULL; char a[1024]; DWORD r, r2; int ours;
    if (!p) return 263;
    ours = rexsh_mci_ready();
    if (cmd && MultiByteToWideChar(CP_ACP, 0, cmd, -1, w, 1024)) {
        c = w;
        if (mci164(w, b, 1024) && WideCharToMultiByte(CP_ACP, 0, b, -1, a, sizeof a, NULL, NULL)) { cmd = a; c = b; }
    }
    r = p(cmd, ret, n, cb);
    if (!ours || !c || !rexsh_mci_again(r) || !rexsh_mci_other(c, o, 1024, r) || !WideCharToMultiByte(CP_ACP, 0, o, -1, a, sizeof a, NULL, NULL)) return r;
    r2 = p(a, ret, n, cb);
    if (r2 && ret && n) ret[0] = 0;
    return r2 ? r : 0;
}
/* MCI_OPEN 0x803 with an element (0x200, not an id 0x800): callback, device id, type, element, alias; MCI_SAVE 0x813, MCI_LOAD 0x850: callback, file name (0x100) */
REXAPI DWORD WINAPI rex_mciSendCommandW(UINT dev, UINT msg, DWORD_PTR fl, DWORD_PTR parm)
{
    typedef DWORD (WINAPI *P)(UINT, UINT, DWORD_PTR, DWORD_PTR); P p = (P)sys164("WINMM.DLL", "mciSendCommandW"); LPCWSTR *f = NULL, old = NULL, ty; WCHAR b[PL]; DWORD r, r2; int ours;
    if (!p) return 263;
    ours = rexsh_mci_ready();
    if (parm && msg == 0x803 && (fl & 0x200) && !(fl & 0x800)) f = &((LPCWSTR *)parm)[3];
    else if (parm && (msg == 0x813 || msg == 0x850) && (fl & 0x100)) f = &((LPCWSTR *)parm)[1];
    if (f) { old = *f; *f = rexsh_lfn(old, b, PL, msg == 0x813); }
    r = p(dev, msg, fl, parm);
    /* (type: 0x2000 a name, with 0x1000 a number - 520 is "digitalvideo") */
    if (ours && f && msg == 0x803 && *f && r != 275 && rexsh_mci_again(r)) {
        ty = ((LPCWSTR *)parm)[2];
        if ((fl & 0x3000) == 0x3000 ? LOWORD((DWORD_PTR)ty) == 520 : rexsh_mci_avi((fl & 0x2000) ? ty : NULL, *f)) {
            ((LPCWSTR *)parm)[2] = L"REXVideo";
            r2 = p(dev, msg, (fl & ~(DWORD_PTR)0x1000) | 0x2000, parm);
            ((LPCWSTR *)parm)[2] = ty;
            if (!r2) r = 0;
        }
    }
    if (f) *f = old;
    return r;
}
REXAPI DWORD WINAPI rex_mciSendCommandA(UINT dev, UINT msg, DWORD_PTR fl, DWORD_PTR parm)
{
    typedef DWORD (WINAPI *P)(UINT, UINT, DWORD_PTR, DWORD_PTR); P p = (P)sys164("WINMM.DLL", "mciSendCommandA"); LPCSTR *f = NULL, old = NULL, ty; char b[PL]; WCHAR wt[40], wf[PL]; DWORD r, r2; int ours;
    if (!p) return 263;
    ours = rexsh_mci_ready();
    if (parm && msg == 0x803 && (fl & 0x200) && !(fl & 0x800)) f = &((LPCSTR *)parm)[3];
    else if (parm && (msg == 0x813 || msg == 0x850) && (fl & 0x100)) f = &((LPCSTR *)parm)[1];
    if (f) { old = *f; *f = rexsh_lfn_a(old, b, PL, msg == 0x813); }
    r = p(dev, msg, fl, parm);
    if (ours && f && msg == 0x803 && *f && r != 275 && rexsh_mci_again(r) && MultiByteToWideChar(CP_ACP, 0, *f, -1, wf, PL)) {
        ty = ((LPCSTR *)parm)[2]; wt[0] = 0;
        if ((fl & 0x3000) == 0x2000 && ty) MultiByteToWideChar(CP_ACP, 0, ty, -1, wt, 40);
        if ((fl & 0x3000) == 0x3000 ? LOWORD((DWORD_PTR)ty) == 520 : rexsh_mci_avi((fl & 0x2000) ? wt : NULL, wf)) {
            ((LPCSTR *)parm)[2] = "REXVideo";
            r2 = p(dev, msg, (fl & ~(DWORD_PTR)0x1000) | 0x2000, parm);
            ((LPCSTR *)parm)[2] = ty;
            if (!r2) r = 0;
        }
    }
    if (f) *f = old;
    return r;
}

/* ---- SearchPath ----
 * The system searches; what it does not find is looked for again when the
 * name or a folder of the path is a long one.  path NULL: the program's
 * folder, the current one, the system's, Windows', then PATH. */
static int long164(const WCHAR *s)                               /* could a folder in this list be a long name? */
{
    int n = 0, dot = 0;
    for (; s && *s; s++) {
        if (*s == ' ' || *s == '+' || *s == ',' || *s == '=' || *s == '[' || *s == ']') return 1;
        if (*s == '\\' || *s == ';' || *s == ':' || *s == '/') n = dot = 0;
        else if (*s == '.') { if (dot) return 1; dot = 1; n = 0; }
        else if (++n > (dot ? 3 : 8)) return 1;
    }
    return 0;
}
static int try164(const WCHAR *dir, int n, const WCHAR *file, const WCHAR *ext, WCHAR *out)
{
    int k = n; const WCHAR *q; int dot = 0;
    if (n + lstrlenW(file) + (ext ? lstrlenW(ext) : 0) + 2 >= PL) return 0;
    memcpy(out, dir, n * sizeof(WCHAR));
    if (k && out[k - 1] != '\\' && out[k - 1] != ':') out[k++] = '\\';
    lstrcpyW(out + k, file);
    for (q = file; *q; q++) dot = *q == '.' ? 1 : *q == '\\' ? 0 : dot;
    if (!dot && ext) lstrcatW(out, ext);
    return GetFileAttributesW(out) != 0xFFFFFFFFUL;
}
WCHAR *rexsh_safepath(void);                                                          /* shimapi211.c: the current folder last (SetSearchPathMode) */
REXAPI DWORD WINAPI rex_SearchPathW(LPCWSTR path, LPCWSTR file, LPCWSTR ext, DWORD n, LPWSTR out, LPWSTR *part)
{
    typedef DWORD (WINAPI *P)(LPCWSTR, LPCWSTR, LPCWSTR, DWORD, LPWSTR, LPWSTR *); P p = (P)sys164("KERNEL32.DLL", "SearchPathW");
    DWORD r, e; WCHAR *all, *s, *q, f[PL], full[PL], *fp = NULL; int ok = 0, k; DWORD cap;
    if (!path && (all = rexsh_safepath()) != NULL) { r = rex_SearchPathW(all, file, ext, n, out, part); e = GetLastError(); HeapFree(GetProcessHeap(), 0, all); SetLastError(e); return r; }
    r = p && file ? p(path, file, ext, n, out, part) : 0; e = GetLastError();
    if (r || !file || !*file) return r;
    if (!path) {
        cap = GetEnvironmentVariableW(L"PATH", NULL, 0) + 4 * MAX_PATH + 8;
        all = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, cap * sizeof(WCHAR));
        if (!all) return 0;
        GetModuleFileNameW(NULL, all, MAX_PATH); for (k = lstrlenW(all); k && all[k - 1] != '\\'; k--) ;
        lstrcpyW(all + k, L";.;"); k = lstrlenW(all);
        GetSystemDirectoryW(all + k, MAX_PATH); lstrcatW(all, L";"); k = lstrlenW(all);
        GetWindowsDirectoryW(all + k, MAX_PATH); lstrcatW(all, L";"); k = lstrlenW(all);
        GetEnvironmentVariableW(L"PATH", all + k, cap - k);
    } else {
        all = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (lstrlenW(path) + 1) * sizeof(WCHAR));
        if (!all) return 0;
        lstrcpyW(all, path);
    }
    if (long164(file) || long164(ext) || long164(all)) {
        if (file[0] == '\\' || (file[0] && file[1] == ':')) ok = try164(L"", 0, file, ext, f);
        else for (s = all; !ok && *s; s = q) {
            for (q = s; *q && *q != ';'; q++) ;
            if (q > s) ok = try164(s, (int)(q - s), file, ext, f);
            if (*q) q++;
        }
    }
    HeapFree(GetProcessHeap(), 0, all);
    if (!ok) { SetLastError(e); return 0; }
    r = GetFullPathNameW(f, PL, full, &fp);
    if (!r || r >= PL) return 0;
    if (r + 1 > n || !out) return r + 1;
    lstrcpyW(out, full);
    if (part) *part = fp ? out + (fp - full) : NULL;
    return r;
}
REXAPI DWORD WINAPI rex_SearchPathA(LPCSTR path, LPCSTR file, LPCSTR ext, DWORD n, LPSTR out, LPSTR *part)
{
    typedef DWORD (WINAPI *P)(LPCSTR, LPCSTR, LPCSTR, DWORD, LPSTR, LPSTR *); P p = (P)sys164("KERNEL32.DLL", "SearchPathA");
    DWORD r, e; WCHAR *w = NULL, wf[PL], we[64], o[PL], *op = NULL; char a[PL]; int k;
    if (!path && !(GetVersion() & 0x80000000UL) && (w = rexsh_safepath()) != NULL) { HeapFree(GetProcessHeap(), 0, w); w = NULL; r = 0; e = ERROR_FILE_NOT_FOUND; }     /* (through the W form) */
    else { r = p && file ? p(path, file, ext, n, out, part) : 0; e = GetLastError(); }
    if (r || !file || !*file) return r;
    if (!MultiByteToWideChar(CP_ACP, 0, file, -1, wf, PL) || (ext && !MultiByteToWideChar(CP_ACP, 0, ext, -1, we, 64))) { SetLastError(e); return 0; }
    if (path) {
        k = lstrlenA(path) + 1; w = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, k * sizeof(WCHAR));
        if (!w || !MultiByteToWideChar(CP_ACP, 0, path, -1, w, k)) { if (w) HeapFree(GetProcessHeap(), 0, w); SetLastError(e); return 0; }
    }
    r = rex_SearchPathW(w, wf, ext ? we : NULL, PL, o, &op);
    if (w) HeapFree(GetProcessHeap(), 0, w);
    if (!r || r >= PL) return 0;
    k = WideCharToMultiByte(CP_ACP, 0, o, -1, a, PL, NULL, NULL);
    if (k <= 0) return 0;
    if ((DWORD)k > n || !out) return (DWORD)k;
    lstrcpyA(out, a);
    if (part) { *part = NULL; for (k = 0; a[k]; k++) if (a[k] == '\\' && a[k + 1]) *part = out + k + 1; }
    return (DWORD)lstrlenA(a);
}
