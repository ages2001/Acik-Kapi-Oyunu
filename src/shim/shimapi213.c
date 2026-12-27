/*
 * shimapi213.c - RetroExtender shim, batch 213: volumes by name
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Windows 2000's mount manager gives every volume a name of its own
 * ("\\?\Volume{GUID}\"), lists the volumes and says on which drive letters and
 * folders they are.  Installers, backup and disk programs and every run time
 * library that asks "which disk is this file on" use it.  NT 3.1 - 4.0 and
 * 95 / 98 / ME know drive letters only.  There each drive's volume gets a name
 * made of its letter (rexvol.h): the path functions of REXSHIM (NT 3.x) and
 * REXUNI (9x) take it, and on Windows NT the name also becomes a device name
 * next to "C:" (DefineDosDevice, until the system is started again), so that
 * the system's own functions of NT 4.0 and the native ones open it too.
 *
 * On Windows NT a volume can lose its letter and get another one, as with the
 * mount manager: DeleteVolumeMountPoint("F:\\") takes the letter away, the
 * volume stays in the list under its name (the device name of above keeps
 * it), and SetVolumeMountPoint gives it a free letter.  Disk programs do so
 * around every write (Rufus: without the volume it waited in vain for the
 * drive it had written).  On 9x a letter belongs to its drive for good.
 *
 * Errors as measured by Wine's kernel32 volume test on Windows XP and later.
 * No file system of these systems can mount a volume on a folder: the answer
 * there is "not a mount point" / "not supported".
 *
 *   kernel32  GetVolumeNameForVolumeMountPointA/W GetVolumePathNameA/W
 *             GetVolumePathNamesForVolumeNameA/W
 *             FindFirstVolumeA/W FindNextVolumeA/W FindVolumeClose
 *             FindFirstVolumeMountPointA/W FindNextVolumeMountPointA/W
 *             FindVolumeMountPointClose SetVolumeMountPointA/W
 *             DeleteVolumeMountPointA/W GetDiskSpaceInformationA/W
 *             QueryDosDeviceA/W DefineDosDeviceA/W (NT 3.x: "\DosDevices\" is "\??\")
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#include "rexvol.h"

#ifndef REXAPI
#define REXAPI
#endif
#define K213(P, n) P f = (P)rexl_proc("KERNEL32.DLL", n)
#define NAME213 50                                        /* a name with its closing zero */
#define E_REPARSE 4390                                    /* ERROR_NOT_A_REPARSE_POINT */

REXVOL_MATCH(WCHAR, letter213)
static BOOL no213(DWORD e) { SetLastError(e); return FALSE; }
static int nine213(void) { return (GetVersion() & 0x80000000UL) != 0; }
static WCHAR up213(WCHAR c) { return (WCHAR)(c >= 'a' && c <= 'z' ? c - 32 : c); }
static void name213(char letter, WCHAR *out)
{
    static const char t[] = "\\\\?\\Volume{52455856-0000-0000-0000-0000000000", hx[] = "0123456789abcdef"; int i;
    for (i = 0; t[i]; i++) out[i] = (WCHAR)t[i];
    out[i++] = (WCHAR)hx[letter >> 4]; out[i++] = (WCHAR)hx[letter & 15]; out[i++] = '}'; out[i++] = '\\'; out[i] = 0;
}
/* what a drive letter is: 0 nothing, 1 a volume, 2 a network drive or a folder (SUBST) */
static int state213(char c)
{
    char r[4], t[MAX_PATH]; UINT ty;
    r[0] = c; r[1] = ':'; r[2] = '\\'; r[3] = 0;
    ty = GetDriveTypeA(r);
    if (ty == DRIVE_REMOTE) return 2;
    if (!nine213()) {
        r[2] = 0;
        if (!QueryDosDeviceA(r, t, sizeof t)) return 0;
        if (!memcmp(t, "\\??\\", 4) || !memcmp(t, "\\DosDevices\\", 12)) return 2;
    }
    return ty > DRIVE_NO_ROOT_DIR;
}
/* the volume's name as a device name, for the system's own functions */
static void device213(char c)
{
    static DWORD done = 0; char r[3], t[MAX_PATH], v[NAME213 + 2]; WCHAR w[NAME213]; int i; DWORD e, bit;
    if (nine213() || c < 'A' || c > 'Z') return;
    bit = 1UL << (c - 'A'); if (done & bit) return;
    e = GetLastError();
    r[0] = c; r[1] = ':'; r[2] = 0; name213(c, w);
    for (i = 0; w[i + 4] && w[i + 4] != '\\'; i++) v[i] = (char)w[i + 4];
    v[i] = 0;
    if (QueryDosDeviceA(r, t, sizeof t)) {
        char o[MAX_PATH]; o[0] = 0;
        if (QueryDosDeviceA(v, o, sizeof o) && lstrcmpiA(o, t)) { DefineDosDeviceA(DDD_REMOVE_DEFINITION, v, NULL); o[0] = 0; if (QueryDosDeviceA(v, o, sizeof o)) t[0] = 0; }      /* the letter is another drive's now */
        else if (!lstrcmpiA(o, t)) t[0] = 0;
        if (t[0]) DefineDosDeviceA(DDD_RAW_TARGET_PATH, v, t);
    }
    done |= bit;
    SetLastError(e);
}
/* the device behind a name of "\\DosDevices" ("F:"), or behind a volume's name; 0: none */
static int target213(char c, int vol, char *t, char *v)
{
    char b[NAME213 + 2]; WCHAR w[NAME213]; int i;
    if (!v) v = b;
    if (vol) { name213(c, w); for (i = 0; w[i + 4] && w[i + 4] != '\\'; i++) v[i] = (char)w[i + 4]; v[i] = 0; } else { v[0] = c; v[1] = ':'; v[2] = 0; }
    return QueryDosDeviceA(v, t, MAX_PATH) != 0;
}
/* the letter the volume called C is on now; 0: on none.  (NT; on 9x always its own) */
char rexsh_volletter(char c)
{
    char v[MAX_PATH], t[MAX_PATH]; int i; DWORD e = GetLastError();
    if (nine213() || target213(c, 0, t, NULL)) { SetLastError(e); return c; }
    if (target213(c, 1, v, NULL)) for (i = 'A'; i <= 'Z'; i++) if (i != c && target213((char)i, 0, t, NULL) && !lstrcmpiA(v, t)) { SetLastError(e); return (char)i; }
    SetLastError(e);
    return 0;
}
/* is there a volume of that name: with a letter, or without one and its medium is in */
static int vstate213(char c)
{
    char l = rexsh_volletter(c), t[MAX_PATH], v[NAME213 + 2], f[NAME213 + 8]; HANDLE h; DWORD n = 0, e; BOOL ok;
    if (l) return state213(l);
    if (!target213(c, 1, t, v)) return 0;
    lstrcpyA(f, "\\\\.\\"); lstrcatA(f, v); e = SetErrorMode(SEM_FAILCRITICALERRORS);
    h = (CreateFileA)(f, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL); ok = h != INVALID_HANDLE_VALUE;
    if (ok) {
        ok = (DeviceIoControl)(h, 0x00074800UL /* IOCTL_DISK_CHECK_VERIFY */, NULL, 0, NULL, 0, &n, NULL) || GetLastError() == ERROR_INVALID_FUNCTION || GetLastError() == 1110 /* ERROR_MEDIA_CHANGED: one is in */;
        (CloseHandle)(h);
    }
    SetErrorMode(e);
    return ok;
}
/* the name of the volume on a letter: a volume that had another letter before keeps its name */
static char canon213(char l)
{
    char v[MAX_PATH], t[MAX_PATH], x[MAX_PATH]; int i;
    if (nine213() || !target213(l, 0, t, NULL)) return l;
    for (i = 'A'; i <= 'Z'; i++) if (i != l && target213((char)i, 1, v, NULL) && !lstrcmpiA(v, t) && !target213((char)i, 0, x, NULL)) return (char)i;
    return l;
}
static char cur213(void) { WCHAR d[MAX_PATH]; d[0] = 0; if (!GetCurrentDirectoryW(MAX_PATH, d)) { char a[MAX_PATH]; a[0] = 0; GetCurrentDirectoryA(MAX_PATH, a); d[0] = (WCHAR)a[0]; d[1] = (WCHAR)a[1]; } return d[1] == ':' ? (char)up213(d[0]) : 0; }
static int alpha213(WCHAR c) { c |= 32; return c >= 'a' && c <= 'z'; }

/* ---- the name of the volume on a drive ----------------------------------------- */
REXAPI BOOL WINAPI rex_GetVolumeNameForVolumeMountPointW(LPCWSTR mp, LPWSTR out, DWORD cch)
{
    typedef BOOL (WINAPI *P)(LPCWSTR, LPWSTR, DWORD); K213(P, "GetVolumeNameForVolumeMountPointW");
    int n; char c; DWORD at;
    if (f) return f(mp, out, cch);
    if (!mp || !out) return no213(ERROR_INVALID_PARAMETER);
    n = lstrlenW(mp);
    if (!n || mp[n - 1] != '\\') { if (cch) out[0] = 0; return no213(ERROR_INVALID_NAME); }
    if (cch) out[0] = 0;
    if (cch < NAME213) return no213(ERROR_FILENAME_EXCED_RANGE);
    if (n > 4 && mp[0] == '\\' && mp[1] == '\\' && (mp[2] == '?' || mp[2] == '.') && mp[3] == '\\') {
        if ((c = letter213(mp + 4)) != 0 && mp[4 + REXVOL_LEN] == '\\' && !mp[5 + REXVOL_LEN]) {
            if (vstate213(c) != 1) return no213(ERROR_FILE_NOT_FOUND);
            name213(c, out); return TRUE;
        }
        mp += 4; n -= 4;
    }
    if (n == 1) c = cur213();
    else if (n == 3 && mp[1] == ':' && alpha213(mp[0])) c = (char)up213(mp[0]);
    else {
        at = GetFileAttributesW(mp);
        return no213(at == 0xFFFFFFFFUL ? ERROR_FILE_NOT_FOUND : E_REPARSE);
    }
    switch (state213(c)) {
    case 0: return no213(ERROR_FILE_NOT_FOUND);
    case 2: return no213(ERROR_INVALID_PARAMETER);
    }
    c = canon213(c); name213(c, out); device213(c);
    return TRUE;
}
/* an ANSI form over its wide one: the output is plain ASCII but for paths */
static BOOL back213(const WCHAR *w, LPSTR out, DWORD cch)
{ int n = WideCharToMultiByte(CP_ACP, 0, w, -1, NULL, 0, NULL, NULL); if ((DWORD)n > cch) return no213(ERROR_FILENAME_EXCED_RANGE); WideCharToMultiByte(CP_ACP, 0, w, -1, out, (int)cch, NULL, NULL); return TRUE; }
static const WCHAR *in213(LPCSTR a, WCHAR *w) { if (!a) return NULL; if (!MultiByteToWideChar(CP_ACP, 0, a, -1, w, MAX_PATH * 2)) w[0] = 0; return w; }
REXAPI BOOL WINAPI rex_GetVolumeNameForVolumeMountPointA(LPCSTR mp, LPSTR out, DWORD cch)
{
    typedef BOOL (WINAPI *P)(LPCSTR, LPSTR, DWORD); K213(P, "GetVolumeNameForVolumeMountPointA"); WCHAR w[MAX_PATH * 2], v[NAME213];
    if (f) return f(mp, out, cch);
    if (!mp || !out) return no213(ERROR_INVALID_PARAMETER);
    if (cch) out[0] = 0;
    if (!rex_GetVolumeNameForVolumeMountPointW(in213(mp, w), v, cch < NAME213 ? cch : NAME213)) return FALSE;
    return back213(v, out, cch);
}

/* ---- the root of the volume a path is on ------------------------------------------ */
REXAPI BOOL WINAPI rex_GetVolumePathNameW(LPCWSTR path, LPWSTR out, DWORD cch)
{
    typedef BOOL (WINAPI *P)(LPCWSTR, LPWSTR, DWORD); K213(P, "GetVolumePathNameW");
    WCHAR r[MAX_PATH * 2]; int i, pre = 0, L; char c; const WCHAR *p;
    if (f) return f(path, out, cch);
    if (path && path[0] == '\\' && path[1] == '?' && path[2] == '?' && path[3] == '\\') {      /* no name of this level: like a relative path */
        if (!out || cch < 3) return no213(ERROR_FILENAME_EXCED_RANGE);
        r[0] = (WCHAR)cur213(); goto root;
    }
    if (!path || !path[0] || !out || !cch) return no213(ERROR_INVALID_PARAMETER);
    p = path;
    if (p[0] == '\\' && p[1] == '\\' && (p[2] == '?' || p[2] == '.') && (p[3] == '\\' || p[3] == '/')) {
        pre = 4; p += 4;
        if ((c = letter213(p)) != 0) {                                                       /* a volume's name */
            if (vstate213(c) != 1) return no213(ERROR_FILE_NOT_FOUND);
            if (cch < NAME213) return no213(ERROR_FILENAME_EXCED_RANGE);
            memcpy(out, path, (4 + REXVOL_LEN) * sizeof(WCHAR)); out[4 + REXVOL_LEN] = '\\'; out[5 + REXVOL_LEN] = 0;
            return TRUE;
        }
        if (!(alpha213(p[0]) && p[1] == ':' && (p[2] == '\\' || !p[2]))) return no213(ERROR_INVALID_NAME);
        r[0] = p[0];
    } else if ((p[0] == '\\' || p[0] == '/') && (p[1] == '\\' || p[1] == '/')) {              /* \\server\share\... */
        for (i = 2, L = 0; p[i] && i < MAX_PATH * 2 - 2; i++) if (p[i] == '\\' || p[i] == '/') { if (++L == 2) break; }
        if (L < 1 || i < 5) return no213(ERROR_INVALID_NAME);
        memcpy(r, p, (size_t)i * sizeof(WCHAR)); r[i] = 0;
        for (L = 0; r[L]; L++) if (r[L] == '/') r[L] = '\\'; else if (r[L] == ':' || r[L] == '*' || r[L] == '?') return no213(ERROR_INVALID_NAME);
        r[i] = '\\'; r[i + 1] = 0;
        if (GetFileAttributesW(r) == 0xFFFFFFFFUL) return no213(ERROR_INVALID_NAME);
        if (cch <= (DWORD)i + 1) return no213(ERROR_FILENAME_EXCED_RANGE);
        lstrcpyW(out, r);
        return TRUE;
    } else if (p[1] == ':') r[0] = up213(p[0]);
    else r[0] = (WCHAR)cur213();                                                             /* \dir, dir */
    if (!alpha213(r[0]) || !state213((char)up213(r[0]))) return no213(ERROR_FILE_NOT_FOUND);
    if (cch < (DWORD)(pre + 3)) return no213(ERROR_FILENAME_EXCED_RANGE);
root:
    if (pre) memcpy(out, path, (size_t)pre * sizeof(WCHAR));
    r[1] = ':'; r[2] = '\\'; r[3] = 0;
    for (i = 0; i < 3 && pre + i + 1 < (int)cch; i++) out[pre + i] = r[i];                   /* three characters' room: "C:" */
    out[pre + i] = 0;
    return TRUE;
}
REXAPI BOOL WINAPI rex_GetVolumePathNameA(LPCSTR path, LPSTR out, DWORD cch)
{
    typedef BOOL (WINAPI *P)(LPCSTR, LPSTR, DWORD); K213(P, "GetVolumePathNameA"); WCHAR w[MAX_PATH * 2], r[MAX_PATH * 2];
    if (f) return f(path, out, cch);
    if (!rex_GetVolumePathNameW(in213(path, w), out ? r : NULL, cch < MAX_PATH * 2 ? cch : MAX_PATH * 2)) return FALSE;
    return back213(r, out, cch);
}

/* ---- the drive letters of a volume -------------------------------------------------- */
REXAPI BOOL WINAPI rex_GetVolumePathNamesForVolumeNameW(LPCWSTR v, LPWSTR out, DWORD cch, PDWORD need)
{
    typedef BOOL (WINAPI *P)(LPCWSTR, LPWSTR, DWORD, PDWORD); K213(P, "GetVolumePathNamesForVolumeNameW"); int n; char c;
    if (f) return f(v, out, cch, need);
    n = v ? lstrlenW(v) : 0;
    if (n == 1 && v[0] == '\\') return no213(ERROR_INVALID_PARAMETER);
    if (n != NAME213 - 1 || v[0] != '\\' || v[1] != '\\' || v[2] != '?' || v[3] != '\\' || v[n - 1] != '\\') return no213(ERROR_INVALID_NAME);
    c = letter213(v + 4);
    if (!c || vstate213(c) != 1) return no213(ERROR_FILE_NOT_FOUND);
    if ((c = rexsh_volletter(c)) == 0) { if (need) *need = 1; if (!out || !cch) return no213(ERROR_MORE_DATA); out[0] = 0; return TRUE; }      /* no letter: an empty list */
    if (need) *need = 5;
    if (!out || cch < 5) return no213(ERROR_MORE_DATA);
    out[0] = (WCHAR)c; out[1] = ':'; out[2] = '\\'; out[3] = 0; out[4] = 0;
    return TRUE;
}
REXAPI BOOL WINAPI rex_GetVolumePathNamesForVolumeNameA(LPCSTR v, LPSTR out, DWORD cch, PDWORD need)
{
    typedef BOOL (WINAPI *P)(LPCSTR, LPSTR, DWORD, PDWORD); K213(P, "GetVolumePathNamesForVolumeNameA"); WCHAR w[MAX_PATH * 2], r[8]; int i;
    if (f) return f(v, out, cch, need);
    if (!rex_GetVolumePathNamesForVolumeNameW(in213(v, w), out ? r : NULL, cch < 8 ? cch : 8, need)) return FALSE;
    for (i = 0; i < 5; i++) { out[i] = (char)r[i]; if (!i && !r[0]) break; }
    return TRUE;
}

/* ---- all volumes: the hard disks first ------------------------------------------------- */
typedef struct { DWORD magic; char list[27]; int at; } ENUM213;
#define MAGIC213 0x314C4F56UL
static BOOL step213(ENUM213 *e, LPWSTR out, DWORD cch)
{
    if (!e->list[e->at]) return no213(ERROR_NO_MORE_FILES);
    if (cch < NAME213) return no213(ERROR_FILENAME_EXCED_RANGE);
    name213(e->list[e->at], out); device213(e->list[e->at]); e->at++;
    return TRUE;
}
REXAPI HANDLE WINAPI rex_FindFirstVolumeW(LPWSTR out, DWORD cch)
{
    typedef HANDLE (WINAPI *P)(LPWSTR, DWORD); K213(P, "FindFirstVolumeW"); ENUM213 *e; DWORD m; int i, k, n = 0; char r[4];
    if (f) return f(out, cch);
    if (!out) { SetLastError(ERROR_INVALID_PARAMETER); return INVALID_HANDLE_VALUE; }
    if (cch < NAME213) { SetLastError(ERROR_FILENAME_EXCED_RANGE); return INVALID_HANDLE_VALUE; }
    e = (ENUM213 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *e);
    if (!e) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return INVALID_HANDLE_VALUE; }
    e->magic = MAGIC213; m = GetLogicalDrives(); r[1] = ':'; r[2] = '\\'; r[3] = 0;
    for (k = 0; k < 2; k++) for (i = 0; i < 26; i++) {
        r[0] = (char)('A' + i);
        if ((m >> i & 1) && (GetDriveTypeA(r) == DRIVE_FIXED) == !k && state213(r[0]) == 1) e->list[n++] = canon213(r[0]);
    }
    if (!nine213()) for (i = 'A'; i <= 'Z' && n < 26; i++) if (!rexsh_volletter((char)i) && vstate213((char)i) == 1) e->list[n++] = (char)i;      /* those without a letter */
    if (step213(e, out, cch)) return (HANDLE)e;
    HeapFree(GetProcessHeap(), 0, e);
    return INVALID_HANDLE_VALUE;
}
static ENUM213 *enum213(HANDLE h) { ENUM213 *e = (ENUM213 *)h; if (!e || h == INVALID_HANDLE_VALUE || IsBadReadPtr(e, sizeof *e) || e->magic != MAGIC213) { SetLastError(ERROR_INVALID_HANDLE); return NULL; } return e; }
REXAPI BOOL WINAPI rex_FindNextVolumeW(HANDLE h, LPWSTR out, DWORD cch)
{ typedef BOOL (WINAPI *P)(HANDLE, LPWSTR, DWORD); K213(P, "FindNextVolumeW"); ENUM213 *e; if (f) return f(h, out, cch); e = enum213(h); return e ? step213(e, out, cch) : FALSE; }
REXAPI BOOL WINAPI rex_FindVolumeClose(HANDLE h)
{ typedef BOOL (WINAPI *P)(HANDLE); K213(P, "FindVolumeClose"); ENUM213 *e; if (f) return f(h); e = enum213(h); if (!e) return FALSE; e->magic = 0; return HeapFree(GetProcessHeap(), 0, e); }
REXAPI HANDLE WINAPI rex_FindFirstVolumeA(LPSTR out, DWORD cch)
{
    typedef HANDLE (WINAPI *P)(LPSTR, DWORD); K213(P, "FindFirstVolumeA"); WCHAR w[NAME213]; HANDLE h;
    if (f) return f(out, cch);
    h = rex_FindFirstVolumeW(out ? w : NULL, cch < NAME213 ? cch : NAME213);
    if (h != INVALID_HANDLE_VALUE) back213(w, out, cch);
    return h;
}
REXAPI BOOL WINAPI rex_FindNextVolumeA(HANDLE h, LPSTR out, DWORD cch)
{ typedef BOOL (WINAPI *P)(HANDLE, LPSTR, DWORD); K213(P, "FindNextVolumeA"); WCHAR w[NAME213]; if (f) return f(h, out, cch); return rex_FindNextVolumeW(h, w, cch < NAME213 ? cch : NAME213) && back213(w, out, cch); }

/* ---- volumes mounted on folders: none ---------------------------------------------------- */
static DWORD vol213(LPCWSTR v)                             /* is it one of the volumes: 0, or the error */
{ int n = v ? lstrlenW(v) : 0; char c; if (n == 3 && v[1] == ':' && v[2] == '\\') return state213((char)up213(v[0])) == 1 ? 0 : ERROR_FILE_NOT_FOUND; if (n != NAME213 - 1 || v[n - 1] != '\\') return ERROR_INVALID_NAME; c = letter213(v + 4); return c && vstate213(c) == 1 ? 0 : ERROR_FILE_NOT_FOUND; }
REXAPI HANDLE WINAPI rex_FindFirstVolumeMountPointW(LPCWSTR v, LPWSTR out, DWORD cch)
{ typedef HANDLE (WINAPI *P)(LPCWSTR, LPWSTR, DWORD); K213(P, "FindFirstVolumeMountPointW"); DWORD e; if (f) return f(v, out, cch); e = vol213(v); if (out && cch) out[0] = 0; SetLastError(e ? e : ERROR_NO_MORE_FILES); return INVALID_HANDLE_VALUE; }
REXAPI HANDLE WINAPI rex_FindFirstVolumeMountPointA(LPCSTR v, LPSTR out, DWORD cch)
{ typedef HANDLE (WINAPI *P)(LPCSTR, LPSTR, DWORD); K213(P, "FindFirstVolumeMountPointA"); WCHAR w[MAX_PATH * 2]; if (f) return f(v, out, cch); if (out && cch) out[0] = 0; return rex_FindFirstVolumeMountPointW(in213(v, w), NULL, 0); }
REXAPI BOOL WINAPI rex_FindNextVolumeMountPointW(HANDLE h, LPWSTR out, DWORD cch)
{ typedef BOOL (WINAPI *P)(HANDLE, LPWSTR, DWORD); K213(P, "FindNextVolumeMountPointW"); return f ? f(h, out, cch) : no213(ERROR_INVALID_HANDLE); }
REXAPI BOOL WINAPI rex_FindNextVolumeMountPointA(HANDLE h, LPSTR out, DWORD cch)
{ typedef BOOL (WINAPI *P)(HANDLE, LPSTR, DWORD); K213(P, "FindNextVolumeMountPointA"); return f ? f(h, out, cch) : no213(ERROR_INVALID_HANDLE); }
REXAPI BOOL WINAPI rex_FindVolumeMountPointClose(HANDLE h)
{ typedef BOOL (WINAPI *P)(HANDLE); K213(P, "FindVolumeMountPointClose"); return f ? f(h) : no213(ERROR_INVALID_HANDLE); }
/* a folder (or an unused letter) and a volume's name: neither can be joined here */
REXAPI BOOL WINAPI rex_SetVolumeMountPointW(LPCWSTR mp, LPCWSTR v)
{
    typedef BOOL (WINAPI *P)(LPCWSTR, LPCWSTR); K213(P, "SetVolumeMountPointW"); int n; DWORD e, at;
    if (f) return f(mp, v);
    n = mp ? lstrlenW(mp) : 0;
    if (!n || !v) return no213(ERROR_INVALID_PARAMETER);
    if (mp[n - 1] != '\\') return no213(ERROR_INVALID_NAME);
    if ((e = vol213(v)) != 0) return no213(e == ERROR_FILE_NOT_FOUND ? ERROR_INVALID_PARAMETER : e);
    if (n == 3 && mp[1] == ':') {
        char l = (char)up213(mp[0]), t[MAX_PATH], r[3], c = v[1] == ':' ? canon213((char)up213(v[0])) : letter213(v + 4);
        if (!alpha213(mp[0])) return no213(ERROR_INVALID_NAME);
        if (state213(l) || target213(l, 0, t, r)) return no213(ERROR_DIR_NOT_EMPTY);
        if (nine213()) return no213(ERROR_NOT_SUPPORTED);
        if (rexsh_volletter(c)) return no213(ERROR_INVALID_PARAMETER);                    /* it has a letter */
        r[0] = l; r[1] = ':'; r[2] = 0;
        return target213(c, 1, t, NULL) ? DefineDosDeviceA(DDD_RAW_TARGET_PATH, r, t) : no213(ERROR_INVALID_PARAMETER);
    }
    at = GetFileAttributesW(mp); if (at == 0xFFFFFFFFUL) return no213(ERROR_FILE_NOT_FOUND);
    return no213(at & FILE_ATTRIBUTE_DIRECTORY ? ERROR_NOT_SUPPORTED : ERROR_DIRECTORY);
}
REXAPI BOOL WINAPI rex_SetVolumeMountPointA(LPCSTR mp, LPCSTR v)
{ typedef BOOL (WINAPI *P)(LPCSTR, LPCSTR); K213(P, "SetVolumeMountPointA"); WCHAR a[MAX_PATH * 2], b[MAX_PATH * 2]; if (f) return f(mp, v); return rex_SetVolumeMountPointW(in213(mp, a), in213(v, b)); }
REXAPI BOOL WINAPI rex_DeleteVolumeMountPointW(LPCWSTR mp)
{
    typedef BOOL (WINAPI *P)(LPCWSTR); K213(P, "DeleteVolumeMountPointW"); int n;
    if (f) return f(mp);
    n = mp ? lstrlenW(mp) : 0;
    if (!n) return no213(ERROR_INVALID_PARAMETER);
    if (mp[n - 1] != '\\') return no213(ERROR_INVALID_NAME);
    if (n == 3 && mp[1] == ':') {
        char l = (char)up213(mp[0]), t[MAX_PATH], w[MAX_PATH], r[3], c;
        switch (state213(l)) { case 0: return no213(ERROR_FILE_NOT_FOUND); case 2: return no213(ERROR_INVALID_PARAMETER); }
        if (nine213()) return no213(ERROR_NOT_SUPPORTED);
        if (GetWindowsDirectoryA(w, MAX_PATH) && up213((WCHAR)(unsigned char)w[0]) == l) return no213(ERROR_ACCESS_DENIED);      /* the system's own drive */
        c = canon213(l); device213(c);
        if (!target213(c, 1, t, NULL)) return no213(ERROR_NOT_SUPPORTED);                 /* its volume would be lost */
        r[0] = l; r[1] = ':'; r[2] = 0;
        return DefineDosDeviceA(DDD_REMOVE_DEFINITION, r, NULL);
    }
    return no213(GetFileAttributesW(mp) == 0xFFFFFFFFUL ? ERROR_FILE_NOT_FOUND : E_REPARSE);
}
REXAPI BOOL WINAPI rex_DeleteVolumeMountPointA(LPCSTR mp)
{ typedef BOOL (WINAPI *P)(LPCSTR); K213(P, "DeleteVolumeMountPointA"); WCHAR w[MAX_PATH * 2]; if (f) return f(mp); return rex_DeleteVolumeMountPointW(in213(mp, w)); }

/* ---- Windows 10's form of GetDiskFreeSpaceEx (no quotas, no reserves here) ---------------- */
typedef struct { ULONGLONG total, avail, poolno, ctotal, cavail, cpoolno, used, reserved, vreserve, commit, pool; DWORD spc, bps; } DSI213;
BOOL WINAPI rex_GetDiskFreeSpaceW(LPCWSTR r, LPDWORD spc, LPDWORD bps, LPDWORD fc, LPDWORD tc);                              /* shimapi26.c */
BOOL WINAPI rex_GetDiskFreeSpaceA(LPCSTR r, LPDWORD spc, LPDWORD bps, LPDWORD fc, LPDWORD tc);
static HRESULT space213(BOOL ok, DWORD s, DWORD b, ULONGLONG fr, ULONGLONG t, DSI213 *d)
{
    if (!ok) { DWORD e = GetLastError(); return (HRESULT)(0x80070000UL | (e == ERROR_FILE_NOT_FOUND || e == ERROR_INVALID_NAME ? ERROR_PATH_NOT_FOUND : e & 0xFFFF)); }
    memset(d, 0, sizeof *d);
    d->total = d->ctotal = t; d->avail = d->cavail = d->commit = fr; d->used = t - fr; d->spc = s; d->bps = b;
    return S_OK;
}
/* clusters: beyond 4 GB of them only GetDiskFreeSpaceEx knows */
static void large213(BOOL w, LPCVOID root, DWORD s, DWORD b, ULONGLONG *fr, ULONGLONG *t)
{
    typedef BOOL (WINAPI *P)(LPCVOID, PULARGE_INTEGER, PULARGE_INTEGER, PULARGE_INTEGER); P f = (P)rexl_proc("KERNEL32.DLL", w ? "GetDiskFreeSpaceExW" : "GetDiskFreeSpaceExA"); ULARGE_INTEGER a, c, d;
    if (f && s && b && f(root, &a, &c, &d)) { *fr = d.QuadPart / ((ULONGLONG)s * b); *t = c.QuadPart / ((ULONGLONG)s * b); }
}
REXAPI HRESULT WINAPI rex_GetDiskSpaceInformationW(LPCWSTR root, PVOID d)
{
    typedef HRESULT (WINAPI *P)(LPCWSTR, PVOID); K213(P, "GetDiskSpaceInformationW"); DWORD s = 0, b = 0, fc = 0, tc = 0; ULONGLONG x, y; BOOL ok;
    if (f) return f(root, d);
    if (!d) return (HRESULT)0xD000000DUL;                                                    /* HRESULT_FROM_NT(STATUS_INVALID_PARAMETER) */
    ok = rex_GetDiskFreeSpaceW(root, &s, &b, &fc, &tc); x = fc; y = tc; if (ok) large213(TRUE, root, s, b, &x, &y);
    return space213(ok, s, b, x, y, (DSI213 *)d);
}
REXAPI HRESULT WINAPI rex_GetDiskSpaceInformationA(LPCSTR root, PVOID d)
{
    typedef HRESULT (WINAPI *P)(LPCSTR, PVOID); K213(P, "GetDiskSpaceInformationA"); DWORD s = 0, b = 0, fc = 0, tc = 0; ULONGLONG x, y; BOOL ok;
    if (f) return f(root, d);
    if (!d) return (HRESULT)0xD000000DUL;
    ok = rex_GetDiskFreeSpaceA(root, &s, &b, &fc, &tc); x = fc; y = tc; if (ok) large213(FALSE, root, s, b, &x, &y);
    return space213(ok, s, b, x, y, (DSI213 *)d);
}

/* ---- device names -----------------------------------------------------------------------------
 * The object directory of the names of devices is "\DosDevices" on NT 3.x and
 * "\??" since NT 4.0.  Programs that ask what a SUBST drive stands for look for
 * "\??\C:\dir" (measured on NT 3.1: "\DosDevices\C:\dir"). */
REXAPI DWORD WINAPI rex_QueryDosDeviceW(LPCWSTR name, LPWSTR out, DWORD cch)
{
    typedef DWORD (WINAPI *P)(LPCWSTR, LPWSTR, DWORD); P f = (P)(FARPROC)QueryDosDeviceW; static const char dd[] = "\\dosdevices\\"; DWORD n, i, o; int k, st = 1;
    n = f(name, out, cch);
    if (!n || !name || !out) return n;
    for (i = o = 0; i < n; i++) {
        if (st) {
            for (k = 0; dd[k] && i + (DWORD)k < n && ((out[i + k] >= 'A' && out[i + k] <= 'Z') ? out[i + k] + 32 : out[i + k]) == dd[k]; k++) ;
            if (!dd[k]) { out[o++] = '\\'; out[o++] = '?'; out[o++] = '?'; out[o++] = '\\'; i += 11; st = 0; continue; }
        }
        st = !out[i]; out[o++] = out[i];
    }
    return o;
}
/* Windows 9x says "module not found" for every drive.  Here: the disk and partition the drive is on, in the
 * names of Windows NT (IOCTL_STORAGE_GET_DEVICE_NUMBER, shimapi245.c); what has none keeps the system's error */
REXVOL_MATCH(char, letter213a)
HANDLE WINAPI rex_CreateFileA(LPCSTR f, DWORD acc, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disp, DWORD fl, HANDLE tmpl);
BOOL WINAPI rex_CloseHandle(HANDLE h);
BOOL WINAPI rex_DeviceIoControl(HANDLE h, DWORD code, LPVOID in, DWORD inlen, LPVOID out, DWORD outlen, LPDWORD ret, LPOVERLAPPED ov);
static DWORD dosdev9x(const char *name, char *out, DWORD cch)
{
    DWORD n = QueryDosDeviceA(name, out, cch), e = GetLastError(), b[3], got = 0; char t[64], r[8], c = 0; int i, k; UINT ty; HANDLE h;
    if (n || !name) return n;
    t[0] = 0;
    if (name[0] && name[1] == ':' && !name[2]) c = (char)up213((WCHAR)(unsigned char)name[0]);
    else if (lstrlenA(name) == REXVOL_LEN) c = letter213a(name);
    else if (!rexl_strnicmp(name, "PhysicalDrive", 13) && lstrlenA(name) < 16) {
        wsprintfA(t, "\\\\.\\%s", name); h = rex_CreateFileA(t, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL); t[0] = 0;
        if (h != INVALID_HANDLE_VALUE) { rex_CloseHandle(h); wsprintfA(t, "\\Device\\Harddisk%s\\Partition0", name + 13); } else e = ERROR_FILE_NOT_FOUND;
    }
    if (c >= 'A' && c <= 'Z') {
        lstrcpyA(r, "A:\\"); r[0] = c; ty = GetDriveTypeA(r);
        if (ty == DRIVE_CDROM) { for (k = i = 0; i < c - 'A'; i++) { r[0] = (char)('A' + i); k += GetDriveTypeA(r) == DRIVE_CDROM; } wsprintfA(t, "\\Device\\CdRom%d", k); }
        else if (ty == DRIVE_REMOVABLE && c < 'C') wsprintfA(t, "\\Device\\Floppy%d", c - 'A');
        else if (ty == DRIVE_REMOVABLE || ty == DRIVE_FIXED) {
            lstrcpyA(r, "\\\\.\\A:"); r[4] = c; h = rex_CreateFileA(r, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
            if (h != INVALID_HANDLE_VALUE) { if (rex_DeviceIoControl(h, 0x002D1080UL /* IOCTL_STORAGE_GET_DEVICE_NUMBER */, NULL, 0, b, sizeof b, &got, NULL) && got >= 12 && b[0] == 7) wsprintfA(t, "\\Device\\Harddisk%lu\\Partition%lu", b[1], b[2]); rex_CloseHandle(h); }
        } else if (ty == DRIVE_NO_ROOT_DIR || ty == DRIVE_UNKNOWN) e = ERROR_FILE_NOT_FOUND;
    }
    if (!t[0]) { SetLastError(e); return 0; }
    n = (DWORD)lstrlenA(t) + 2; if (!out || cch < n) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return 0; }
    lstrcpyA(out, t); out[n - 1] = 0; SetLastError(0);
    return n;
}
REXAPI DWORD WINAPI rex_QueryDosDeviceA(LPCSTR name, LPSTR out, DWORD cch)
{
    static const char dd[] = "\\dosdevices\\"; DWORD n, i, o; int k, st = 1;
    if (nine213()) return dosdev9x(name, out, cch);
    n = QueryDosDeviceA(name, out, cch);
    if (!n || !name || !out) return n;
    for (i = o = 0; i < n; i++) {
        if (st) {
            for (k = 0; dd[k] && i + (DWORD)k < n && ((out[i + k] >= 'A' && out[i + k] <= 'Z') ? out[i + k] + 32 : out[i + k]) == dd[k]; k++) ;
            if (!dd[k]) { memcpy(out + o, "\\??\\", 4); o += 4; i += 11; st = 0; continue; }
        }
        st = !out[i]; out[o++] = out[i];
    }
    return o;
}
/* a target given in the native form: "\??\C:\dir" is "\DosDevices\C:\dir" there */
REXAPI BOOL WINAPI rex_DefineDosDeviceW(DWORD fl, LPCWSTR name, LPCWSTR to)
{
    WCHAR t[MAX_PATH * 2]; static const WCHAR dd[] = { '\\','D','o','s','D','e','v','i','c','e','s','\\',0 };
    if ((fl & DDD_RAW_TARGET_PATH) && to && to[0] == '\\' && to[1] == '?' && to[2] == '?' && to[3] == '\\' && lstrlenW(to) < MAX_PATH * 2 - 12) { lstrcpyW(t, dd); lstrcatW(t, to + 4); to = t; }
    if ((fl & DDD_REMOVE_DEFINITION) && name && alpha213(name[0]) && name[1] == ':' && !name[2]) device213((char)up213(name[0]));      /* a letter goes: its volume keeps a name */
    return DefineDosDeviceW(fl & 7, name, to);                                                /* (flags of later systems: no message to windows ...) */
}
REXAPI BOOL WINAPI rex_DefineDosDeviceA(DWORD fl, LPCSTR name, LPCSTR to)
{
    char t[MAX_PATH * 2];
    if ((fl & DDD_RAW_TARGET_PATH) && to && !memcmp(to, "\\??\\", 4) && lstrlenA(to) < MAX_PATH * 2 - 12) { lstrcpyA(t, "\\DosDevices\\"); lstrcatA(t, to + 4); to = t; }
    if ((fl & DDD_REMOVE_DEFINITION) && name && alpha213((WCHAR)(unsigned char)name[0]) && name[1] == ':' && !name[2]) device213((char)up213((WCHAR)(unsigned char)name[0]));
    return DefineDosDeviceA(fl & 7, name, to);
}
