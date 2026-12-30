/*
 * shimapi167.c - RetroExtender shim, batch 167: files REX prepared in place,
 *                as programs know them
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * REXLDR changes a program or DLL where it lies and keeps the original in the
 * folder _REX\ beside it.  For everybody who only reads or copies such a file
 * it is the original:
 *
 *   opening for reading    the original's bytes.  Setups check the files of
 *                          their source: Office 2007's found MSVCR80.DLL
 *                          "not there" after its error reporter had been
 *                          started from the same folder.
 *   copying                a copy of the original, so that no prepared file is
 *                          left somewhere without one
 *   moving                 the original goes along
 *   deleting               the original goes too
 *   removing a folder      what is left in it is only REX's (runtime DLLs,
 *                          profiles, originals of files that are gone): goes
 *                          too, as an uninstaller expects
 *
 * Called by the file functions of shimapi26.c and 164.c, so on systems where
 * those are REXSHIM's (Windows NT 3.x).
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#define REXSH_NO_DEVPATH                                /* the system's own file functions here */
#include "shimhost.h"
#include "rexlegacy.h"

#define CAP167 (MAX_PATH * 2)
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
static void tr167(const char *what, const WCHAR *f)
{ char a[MAX_PATH]; DWORD e = GetLastError(); a[0] = 0; WideCharToMultiByte(CP_ACP, 0, f, -1, a, MAX_PATH, NULL, NULL); a[MAX_PATH - 1] = 0; rexsh_trace(what, a, 0, 0); SetLastError(e); }

/* does this PE file have REX's section?  -1: it cannot be read */
static int has167(const WCHAR *f)
{
    HANDLE h = CreateFileW(f, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    BYTE b[2048]; DWORD got = 0, pe; int r = -1; unsigned ns, oh, i;
    if (h == INVALID_HANDLE_VALUE) return -1;
    if (ReadFile(h, b, sizeof b, &got, NULL)) {
        r = 0;
        if (got >= 0x40 && b[0] == 'M' && b[1] == 'Z' && (pe = *(DWORD *)(b + 0x3C)) + 24 < got && pe < got && !memcmp(b + pe, "PE\0\0", 4))
            for (ns = *(WORD *)(b + pe + 6), oh = *(WORD *)(b + pe + 20), i = 0; i < ns && pe + 24 + oh + 40 * (i + 1) <= got; i++)
                if (!memcmp(b + pe + 24 + oh + 40 * i, ".rex\0", 5)) r = 1;
    }
    CloseHandle(h);
    return r;
}
static int base167(const WCHAR *p) { int i, k = 0; for (i = 0; p[i]; i++) if (p[i] == '\\' || p[i] == '/' || p[i] == ':') k = i + 1; return k; }
static int same167(const WCHAR *a, const WCHAR *b, int n)
{
    int i;
    for (i = 0; i < n; i++) { WCHAR x = a[i], y = b[i]; if (x >= 'a' && x <= 'z') x -= 32; if (y >= 'a' && y <= 'z') y -= 32; if (x != y) return 0; }
    return 1;
}
/* The original of p, in out (CAP167), or p itself.  Most folders have no
 * _REX\: the last one found so is remembered for a second. */
static CRITICAL_SECTION g_cs167; static LONG volatile g_ci167;
static WCHAR g_none167[CAP167]; static int g_nn167; static DWORD g_nt167;
const WCHAR *rexsh_orig_w(const WCHAR *p, WCHAR *out)
{
    static const WCHAR rx[] = L"_REX"; int n, k, hit; DWORD a, e = GetLastError();
    if (!p || (n = lstrlenW(p)) < 1 || n + 6 >= CAP167 || (p[0] == '\\' && p[1] == '\\' && (p[2] == '.' || p[2] == '?'))) return p;
    k = base167(p);
    if (!p[k]) return p;
    rexl_cs_once(&g_ci167, &g_cs167);
    EnterCriticalSection(&g_cs167);
    hit = g_nn167 == k && GetTickCount() - g_nt167 < 1000 && same167(p, g_none167, k);
    LeaveCriticalSection(&g_cs167);
    if (hit) return p;
    memcpy(out, p, k * sizeof(WCHAR)); memcpy(out + k, rx, sizeof rx);
    a = GetFileAttributesW(out);
    if (a == 0xFFFFFFFFUL || !(a & FILE_ATTRIBUTE_DIRECTORY)) {
        EnterCriticalSection(&g_cs167);
        memcpy(g_none167, p, k * sizeof(WCHAR)); g_nn167 = k; g_nt167 = GetTickCount();
        LeaveCriticalSection(&g_cs167);
        SetLastError(e);
        return p;
    }
    out[k + 4] = '\\'; lstrcpyW(out + k + 5, p + k);
    a = GetFileAttributesW(out);
    if (a == 0xFFFFFFFFUL || (a & FILE_ATTRIBUTE_DIRECTORY) || has167(p) != 1 || has167(out) != 0) { SetLastError(e); return p; }
    SetLastError(e);
    tr167("read as it was before REX prepared it:", p);
    return out;
}
const char *rexsh_orig_a(const char *p, char *out)
{
    WCHAR w[CAP167], o[CAP167]; const WCHAR *r;
    if (!p || !MultiByteToWideChar(CP_ACP, 0, p, -1, w, CAP167)) return p;
    r = rexsh_orig_w(w, o);
    return r != w && WideCharToMultiByte(CP_ACP, 0, r, -1, out, CAP167, NULL, NULL) ? out : p;
}

/* "...\_REX\NAME" of a file; 0: no such folder */
static int kept167(const WCHAR *p, WCHAR *out)
{
    int n = p ? lstrlenW(p) : 0, k; DWORD a;
    if (n < 1 || n + 12 >= CAP167) return 0;
    k = base167(p); memcpy(out, p, k * sizeof(WCHAR)); lstrcpyW(out + k, L"_REX");
    a = GetFileAttributesW(out);
    if (a == 0xFFFFFFFFUL || !(a & FILE_ATTRIBUTE_DIRECTORY)) return 0;
    out[k + 4] = '\\'; lstrcpyW(out + k + 5, p + k);
    return k + 5;
}
/* the marks REXLDR sets beside an original (rexl_mark83: NAME.xTR, .xNP, .xUP, .xNW) */
static void marks167(const WCHAR *orig, int del, const WCHAR *to)
{
    static const char *const t[] = { "TR", "NP", "UP", "NW" }; char o[CAP167], m[CAP167], q[CAP167]; WCHAR w[CAP167], v[CAP167]; int i;
    if (!WideCharToMultiByte(CP_ACP, 0, orig, -1, o, CAP167, NULL, NULL)) return;
    if (to && !WideCharToMultiByte(CP_ACP, 0, to, -1, q, CAP167, NULL, NULL)) to = NULL;
    for (i = 0; i < 4; i++) {
        rexl_mark83(o, t[i], m, CAP167);
        if (!m[0] || !MultiByteToWideChar(CP_ACP, 0, m, -1, w, CAP167) || GetFileAttributesW(w) == 0xFFFFFFFFUL) continue;
        if (to && !i) { rexl_mark83(q, t[i], m, CAP167); if (m[0] && MultiByteToWideChar(CP_ACP, 0, m, -1, v, CAP167)) { DeleteFileW(v); MoveFileW(w, v); continue; } }
        if (del) { SetFileAttributesW(w, FILE_ATTRIBUTE_NORMAL); DeleteFileW(w); }
    }
}
static void alone167(const WCHAR *d);
/* is RetroExtender's runtime in the folder of P? */
static int puthere167(const WCHAR *p, WCHAR *f)       /* f: the folder */
{
    int k = base167(p), r; if (k < 4 || k + 16 >= CAP167) return 0;
    memcpy(f, p, k * sizeof(WCHAR)); lstrcpyW(f + k, L"REXSHIM.DLL"); r = GetFileAttributesW(f) != 0xFFFFFFFFUL; f[k - 1] = 0; return r;
}
/* A file that was open elsewhere has its prepared copy in _REX\INUSE (rexldr.c): it goes too, or at the next start of Windows while
 * it is loaded.  Office 2007's set-up left 16 MB of them in TEMP: Microsoft Help's Hx*.tmp, on Windows NT 4.0. */
static void inuse167(const WCHAR *p)
{
    WCHAR o[CAP167]; int k = kept167(p, o), n = lstrlenW(p); if (!k || n + 18 >= CAP167) return;
    lstrcpyW(o + k, L"INUSE\\"); lstrcpyW(o + k + 6, p + base167(p)); if (GetFileAttributesW(o) == 0xFFFFFFFFUL) return;
    SetFileAttributesW(o, FILE_ATTRIBUTE_NORMAL); if (DeleteFileW(o)) { o[k + 5] = 0; RemoveDirectoryW(o); return; }
    MoveFileExW(o, NULL, MOVEFILE_DELAY_UNTIL_REBOOT); o[k + 5] = 0; MoveFileExW(o, NULL, MOVEFILE_DELAY_UNTIL_REBOOT);
}
/* p was deleted: so is what REX kept of it, and the folder when that was the last */
void rexsh_orig_deleted(const WCHAR *p)
{
    WCHAR o[CAP167]; DWORD e = GetLastError(); int k = kept167(p, o);
    if (k && GetFileAttributesW(p) == 0xFFFFFFFFUL) {
        SetFileAttributesW(o, FILE_ATTRIBUTE_NORMAL); DeleteFileW(o); marks167(o, 1, NULL); inuse167(p);
        o[k - 1] = 0; RemoveDirectoryW(o);
    }
    if (p && puthere167(p, o)) alone167(o);
    SetLastError(e);
}
/* p goes at the next start of Windows: what REX kept of it goes with it (GrooveUtil.DLL, which Explorer had loaded when Office
 * was removed) */
void rexsh_orig_later(const WCHAR *p)
{
    static const char *const t[] = { "TR", "NP", "UP", "NW" }; WCHAR o[CAP167], w[CAP167]; char a[CAP167], m[CAP167]; DWORD e = GetLastError(); int i, k = kept167(p, o);
    if (k && GetFileAttributesW(o) != 0xFFFFFFFFUL && has167(p) == 1) {
        MoveFileExW(o, NULL, MOVEFILE_DELAY_UNTIL_REBOOT); inuse167(p);
        if (WideCharToMultiByte(CP_ACP, 0, o, -1, a, CAP167, NULL, NULL)) for (i = 0; i < 4; i++) {
            rexl_mark83(a, t[i], m, CAP167);
            if (m[0] && MultiByteToWideChar(CP_ACP, 0, m, -1, w, CAP167) && GetFileAttributesW(w) != 0xFFFFFFFFUL) MoveFileExW(w, NULL, MOVEFILE_DELAY_UNTIL_REBOOT);
        }
        o[k - 1] = 0; MoveFileExW(o, NULL, MOVEFILE_DELAY_UNTIL_REBOOT);            /* (the folder: only an empty one goes) */
    }
    if (p && puthere167(p, o)) alone167(o);
    SetLastError(e);
}
/* from was moved to to: its original follows */
void rexsh_orig_moved(const WCHAR *from, const WCHAR *to)
{
    WCHAR o[CAP167], t[CAP167]; DWORD e = GetLastError(); int k = kept167(from, o), j;
    if (k && to && GetFileAttributesW(o) != 0xFFFFFFFFUL && lstrlenW(to) + 12 < CAP167 && has167(to) == 1) {
        j = base167(to); memcpy(t, to, j * sizeof(WCHAR)); lstrcpyW(t + j, L"_REX"); CreateDirectoryW(t, NULL);
        t[j + 4] = '\\'; lstrcpyW(t + j + 5, to + j);
        SetFileAttributesW(t, FILE_ATTRIBUTE_NORMAL); DeleteFileW(t);
        if (MoveFileW(o, t)) marks167(o, 1, t);
        o[k - 1] = 0; RemoveDirectoryW(o);
    }
    SetLastError(e);
}

/* A runtime DLL that a program still has loaded cannot be deleted, but moved (Windows NT): out of the folder that is to
 * go, into <RetroExtender's folder>\OLD, or \REXOLD of another drive.  It is deleted the next time this comes by, or at
 * the next start of Windows.  Chrome's uninstaller is one: it runs from the folder it removes - it moves its own .EXE
 * away before, but it does not know of the DLLs beside it. */
int rexsh_home(char *out);                                              /* shimapi140.c: RetroExtender's folder, with the backslash */
/* a file in RetroExtender's own folder (or below) */
static int home167(const WCHAR *f)
{
    char h[MAX_PATH]; WCHAR w[MAX_PATH]; int n;
    if (!rexsh_home(h) || !MultiByteToWideChar(CP_ACP, 0, h, -1, w, MAX_PATH)) return 0;
    n = lstrlenW(w); return n && lstrlenW(f) >= n && same167(f, w, n);
}
static int aside167(const WCHAR *f)
{
    static LONG n; char h[MAX_PATH]; WCHAR d[MAX_PATH], t[MAX_PATH]; WIN32_FIND_DATAW fd; HANDLE s; int k, i;
    if ((GetVersion() & 0x80000000UL) || !f[0] || f[1] != ':') return 0;
    d[0] = 0;
    if (rexsh_home(h) && lstrlenA(h) < MAX_PATH - 32 && ((h[0] ^ (char)f[0]) & 0xDF) == 0) { MultiByteToWideChar(CP_ACP, 0, h, -1, d, MAX_PATH); lstrcatW(d, L"OLD"); }
    if (!d[0]) { d[0] = f[0]; d[1] = 0; lstrcatW(d, L":\\REXOLD"); }
    CreateDirectoryW(d, NULL); k = lstrlenW(d);
    lstrcpyW(t, d); lstrcatW(t, L"\\*.OLD"); s = FindFirstFileW(t, &fd);
    if (s != INVALID_HANDLE_VALUE) { do { if (lstrlenW(fd.cFileName) < 16) { lstrcpyW(t + k + 1, fd.cFileName); DeleteFileW(t); } } while (FindNextFileW(s, &fd)); FindClose(s); }
    for (i = 0; ; i++) {                    /* (InterlockedIncrement gives no number on NT 3.x: files of one moment got one name, the second stayed - Chrome's uninstaller: "failed") */
        wsprintfW(t + k, L"\\%08lX.OLD", GetTickCount() * 16 + (DWORD)rexl_add(&n, 1));
        if (MoveFileW(f, t)) break;
        if (i == 40 || (GetLastError() != ERROR_ALREADY_EXISTS && GetLastError() != ERROR_FILE_EXISTS)) return 0;
    }
    MoveFileExW(t, NULL, MOVEFILE_DELAY_UNTIL_REBOOT);
    tr167("in use, moved out of the folder that goes:", f);
    return 1;
}

/* FindFirstFile / FindNextFile for "folder\*.*", also when a program has the folder open for deletion: before Windows
 * NT 4.0 the system lists a folder without sharing that, and gets a sharing violation.  Then through a handle that
 * shares everything (names and attributes only). */
typedef struct { USHORT len, max; WCHAR *s; } US167;
typedef struct { ULONG len; HANDLE root; US167 *name; ULONG attr; void *sd, *qos; } OA167;
typedef struct { LONG st; ULONG_PTR info; } IOSB167;
typedef LONG (NTAPI *PQD167)(HANDLE, HANDLE, void *, void *, IOSB167 *, void *, ULONG, int, BOOLEAN, US167 *, BOOLEAN);
static HANDLE raw167(const WCHAR *dir)
{
    typedef BOOLEAN (NTAPI *PD)(const WCHAR *, US167 *, WCHAR **, void *); typedef LONG (NTAPI *PO)(HANDLE *, ULONG, OA167 *, IOSB167 *, ULONG, ULONG); typedef void (NTAPI *PF)(US167 *);
    PD d = (PD)rexl_proc("NTDLL.DLL", "RtlDosPathNameToNtPathName_U"); PO o = (PO)rexl_proc("NTDLL.DLL", "NtOpenFile"); PF r = (PF)rexl_proc("NTDLL.DLL", "RtlFreeUnicodeString");
    US167 n; OA167 oa; IOSB167 io; HANDLE h = NULL; LONG st;
    if (!d || !o || !d(dir, &n, NULL, NULL)) return NULL;
    memset(&oa, 0, sizeof oa); oa.len = sizeof oa; oa.name = &n; oa.attr = 0x40;      /* OBJ_CASE_INSENSITIVE */
    st = o(&h, 0x00100001UL /* SYNCHRONIZE | FILE_LIST_DIRECTORY */, &oa, &io, 7, 0x21 /* FILE_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT */);
    if (r) r(&n);
    return st >= 0 ? h : NULL;
}
static int rawnext167(HANDLE h, WIN32_FIND_DATAW *fd)
{
    PQD167 q = (PQD167)rexl_proc("NTDLL.DLL", "NtQueryDirectoryFile"); LONGLONG buf[(64 + MAX_PATH * 2) / 8 + 1]; BYTE *b = (BYTE *)buf; IOSB167 io; ULONG n;
    if (!q || q(h, NULL, NULL, NULL, &io, b, sizeof buf, 1 /* FileDirectoryInformation */, TRUE, NULL, FALSE) < 0) return 0;
    n = *(ULONG *)(b + 60) / 2; if (n >= MAX_PATH) return 0;
    fd->dwFileAttributes = *(ULONG *)(b + 56); memcpy(fd->cFileName, b + 64, n * 2); fd->cFileName[n] = 0;
    return 1;
}
int rexsh_dir_first(const WCHAR *dir, WIN32_FIND_DATAW *fd, REXDIR *l)
{
    WCHAR f[CAP167]; l->find = INVALID_HANDLE_VALUE; l->raw = NULL;
    if (lstrlenW(dir) + 5 >= CAP167) return 0;
    lstrcpyW(f, dir); lstrcatW(f, L"\\*.*");
    l->find = FindFirstFileW(f, fd); if (l->find != INVALID_HANDLE_VALUE) return 1;
    if (GetLastError() != ERROR_SHARING_VIOLATION || (GetVersion() & 0x80000000UL)) return 0;
    l->raw = raw167(dir); if (!l->raw) { SetLastError(ERROR_SHARING_VIOLATION); return 0; }
    if (rawnext167(l->raw, fd)) return 1;
    CloseHandle(l->raw); l->raw = NULL; return 0;
}
int rexsh_dir_next(REXDIR *l, WIN32_FIND_DATAW *fd) { return l->raw ? rawnext167(l->raw, fd) : FindNextFileW(l->find, fd) != 0; }
void rexsh_dir_close(REXDIR *l) { if (l->raw) CloseHandle(l->raw); else if (l->find != INVALID_HANDLE_VALUE) FindClose(l->find); l->raw = NULL; l->find = INVALID_HANDLE_VALUE; }

/* Is this file one that REX put there: a profile, the map of long names, a runtime DLL? */
static int own167(const WCHAR *f)
{
    static const WCHAR *const own[] = { L"_REXLFN.TXT", L"REXSHIM.DLL", L"REXCORE.DLL", L"REXUNI.DLL", L"REXNET.DLL", L"REXDX.DLL", L"REXWRT.DLL" }; int i, l; WCHAR o[CAP167]; const WCHAR *n = f + base167(f);
    for (i = 0; i < 7 && lstrcmpiW(n, own[i]); i++) ;
    l = lstrlenW(n); if (i < 7 || (l > 4 && !lstrcmpiW(n + l - 4, L".RXP"))) return 1;
    if (kept167(f, o)) {                                    /* Microsoft's runtime DLLs that REXLDR put there (note_put) */
        char a[MAX_PATH], v[4]; int k = base167(o); WCHAR c = o[k]; o[k] = 0;
        if (lstrlenW(o) < MAX_PATH - 10 && WideCharToMultiByte(CP_ACP, 0, o, -1, a, MAX_PATH - 10, NULL, NULL)) {
            char b[MAX_PATH]; lstrcatA(a, "PUT.INI"); o[k] = c;
            if (GetFileAttributesA(a) != 0xFFFFFFFFUL && WideCharToMultiByte(CP_ACP, 0, n, -1, b, MAX_PATH, NULL, NULL) && GetPrivateProfileStringA("put", b, "", v, sizeof v, a) && v[0] == '1') return 1;
        }
    }
    /* a runtime DLL: REX's section, and no original (the program's own files have one) */
    return !(kept167(f, o) && GetFileAttributesW(o) != 0xFFFFFFFFUL) && has167(f) == 1;
}
/* DeleteFile failed.  A runtime DLL of REX's that is loaded: the program that clears its folder file by file did not put
 * it there and cannot know that it runs with it itself (Chrome's uninstaller ended with "failed").  Out of the folder. */
int rexsh_own_deleted(const WCHAR *p)
{
    DWORD e = GetLastError(), a; WCHAR w[CAP167], *part; int r = 0;
    if ((GetVersion() & 0x80000000UL) || !p || (e != ERROR_ACCESS_DENIED && e != ERROR_SHARING_VIOLATION)) return 0;
    a = GetFileAttributesW(p);
    if (a != 0xFFFFFFFFUL && !(a & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_READONLY)) && (a = GetFullPathNameW(p, CAP167, w, &part)) != 0 && a < CAP167 && !home167(w) && own167(w)) {
        /* (error 32: REXLDR is copying it there at this moment, for a program that has just been started) */
        for (a = 0; e == ERROR_SHARING_VIOLATION && a < 30 && !r; a++) { Sleep(100); if (DeleteFileW(w)) r = 1; else if (GetLastError() != ERROR_SHARING_VIOLATION) break; }
        if (!r) r = aside167(w);
    }
    SetLastError(e);
    return r;
}
/* Is all that is left in a folder REX's?  Then it goes (1), so that the folder can be removed. */
static WCHAR g_gone167[CAP167]; static int g_going167;                  /* something in it is deleted already and stays in the list until the last handle is closed */
static int drop167(const WCHAR *dir, int any)            /* any: every file in it, and the folder; else only look */
{
    WCHAR f[CAP167]; WIN32_FIND_DATAW fd; REXDIR h; int ok = 1;
    if (lstrlenW(dir) + 20 >= CAP167) return 0;
    if (!rexsh_dir_first(dir, &fd, &h)) { tr167("a folder that is to go cannot be listed:", dir); return 0; }
    do {
        WCHAR *n = fd.cFileName; int l = lstrlenW(n);
        if (!lstrcmpW(n, L".") || !lstrcmpW(n, L"..")) continue;
        if (lstrlenW(dir) + l + 8 >= CAP167) { ok = 0; break; }
        lstrcpyW(f, dir); lstrcatW(f, L"\\"); lstrcatW(f, n);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (lstrcmpiW(n, L"_REX") && !(any && !lstrcmpiW(n, L"INUSE"))) { if (GetFileAttributesW(f) == 0xFFFFFFFFUL) { g_going167 = 1; lstrcpyW(g_gone167, f); } else if (!any) tr167("not REX's, in a folder that is to go:", f); ok = 0; break; }
            if (any) drop167(f, 1);
            continue;
        }
        if (!any) {
            if (!own167(f)) { if (GetFileAttributesW(f) == 0xFFFFFFFFUL) { g_going167 = 1; lstrcpyW(g_gone167, f); } else tr167("not REX's, in a folder that is to go:", f); ok = 0; break; }
        } else { SetFileAttributesW(f, FILE_ATTRIBUTE_NORMAL); if (!DeleteFileW(f) && !aside167(f)) ok = 0; }
    } while (rexsh_dir_next(&h, &fd));
    rexsh_dir_close(&h);
    if (any && lstrlenW(dir) > 5) { int k = base167(dir); if (!lstrcmpiW(dir + k, L"_REX") || !lstrcmpiW(dir + k, L"INUSE")) RemoveDirectoryW(dir); }
    return ok;
}
#include "rexboot.h"
static void later167(const WCHAR *f) { SetFileAttributesW(f, FILE_ATTRIBUTE_NORMAL); MoveFileExW(f, NULL, MOVEFILE_DELAY_UNTIL_REBOOT); }
/* What is there of a program in a folder?  0: a file of its own; 1: none, but some go at the next start of Windows; 2: none at all.
 * Nothing is said (0) of folders without RetroExtender's files, and of RetroExtender's own. */
static int rest167(const WCHAR *dir)
{
    WCHAR f[CAP167]; char a[CAP167]; WIN32_FIND_DATAW fd; REXDIR h; int r = 2, k = lstrlenW(dir);
    if (k < 4 || k + 16 >= CAP167) return 0;
    lstrcpyW(f, dir); lstrcatW(f, L"\\REXSHIM.DLL"); if (GetFileAttributesW(f) == 0xFFFFFFFFUL || home167(f)) return 0;
    if (!rexsh_dir_first(dir, &fd, &h)) return 0;
    do {
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || k + lstrlenW(fd.cFileName) + 2 > CAP167) continue;
        lstrcpyW(f + k + 1, fd.cFileName); if (own167(f)) continue;
        r = WideCharToMultiByte(CP_ACP, 0, f, -1, a, CAP167, NULL, NULL) && lstrlenA(a) < MAX_PATH && rexb_going(a);
    } while (r && rexsh_dir_next(&h, &fd));
    rexsh_dir_close(&h);
    return r;
}
/* The last file of a program in a folder that stays (another folder is in it) is gone: so are the runtime DLLs beside it.  Office's
 * common folder kept 6 MB of them.  Not in TEMP: set-ups come and go there with one DLL after the other. */
static void alone167(const WCHAR *d)
{
    WCHAR t[CAP167], f[CAP167]; WIN32_FIND_DATAW fd; REXDIR h; int n, r, i;
    if (lstrlenW(d) < 4 || lstrlenW(d) + 16 >= CAP167) return;
    n = (int)GetTempPathW(CAP167, t); if (n > 3 && n < CAP167 && lstrlenW(d) >= n - 1 && same167(d, t, n - 1)) return;
    if (!(r = rest167(d))) return;
    for (i = 0; i < 2; i++) {
        lstrcpyW(t, d); if (i) lstrcatW(t, L"\\_REX"); if (!rexsh_dir_first(t, &fd, &h)) continue;
        do {
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || lstrlenW(t) + lstrlenW(fd.cFileName) + 2 > CAP167) continue;
            lstrcpyW(f, t); lstrcatW(f, L"\\"); lstrcatW(f, fd.cFileName); if (!i && !own167(f)) continue;
            if (r == 1) later167(f); else { SetFileAttributesW(f, FILE_ATTRIBUTE_NORMAL); if (!DeleteFileW(f)) MoveFileExW(f, NULL, MOVEFILE_DELAY_UNTIL_REBOOT); }
        } while (rexsh_dir_next(&h, &fd));
        rexsh_dir_close(&h); if (i && !RemoveDirectoryW(t)) MoveFileExW(t, NULL, MOVEFILE_DELAY_UNTIL_REBOOT);
    }
    tr167("the last file of the program there is gone, so are RetroExtender's:", d);
}
/* A folder that a program wants to have removed at the next start of Windows, as set-ups remove the copy they ran from (NSIS:
 * ~nsu1.tmp with Un.exe): the runtime DLLs beside that copy would keep it.  They go first - outside of TEMP only when all the rest
 * in it goes then, too. */
void rexsh_orig_dirlater(const WCHAR *dir)
{
    WCHAR t[CAP167], f[CAP167]; WIN32_FIND_DATAW fd; REXDIR h; DWORD a, e = GetLastError(); int n, r;
    if (dir && dir[0] && lstrlenW(dir) + 16 < CAP167 && (a = GetFileAttributesW(dir)) != 0xFFFFFFFFUL && (a & FILE_ATTRIBUTE_DIRECTORY)) {
        n = (int)GetTempPathW(CAP167, t);
        if (n > 3 && n < CAP167 && ((lstrlenW(dir) > n && same167(dir, t, n)) || rest167(dir) > 0)) for (r = 0; r < 2; r++) {
            lstrcpyW(t, dir); if (r) lstrcatW(t, L"\\_REX"); if (!rexsh_dir_first(t, &fd, &h)) continue;
            do {
                if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || lstrlenW(t) + lstrlenW(fd.cFileName) + 2 > CAP167) continue;
                lstrcpyW(f, t); lstrcatW(f, L"\\"); lstrcatW(f, fd.cFileName); if (r || own167(f)) later167(f);
            } while (rexsh_dir_next(&h, &fd));
            rexsh_dir_close(&h); if (r) MoveFileExW(t, NULL, MOVEFILE_DELAY_UNTIL_REBOOT);
        }
    }
    SetLastError(e);
}
int rexsh_orig_emptied(const WCHAR *dir)
{
    WCHAR o[CAP167]; DWORD a; int k; if (!dir || !dir[0]) return 0;
    /* (only a folder REX has been in: runtime DLLs without REXSHIM do not occur) */
    k = lstrlenW(dir); if (k + 16 >= CAP167) return 0;
    lstrcpyW(o, dir); lstrcatW(o, L"\\REXSHIM.DLL"); a = GetFileAttributesW(o);
    if (a == 0xFFFFFFFFUL) { lstrcpyW(o + k, L"\\_REX"); a = GetFileAttributesW(o); }
    if (a == 0xFFFFFFFFUL) return 0;
    /* (Chrome's uninstaller on NT 3.51: the version's folder right after its folder Installer, "Failed to delete folder") */
    for (k = 0; g_going167 = 0, !drop167(dir, 0); k++) { if (!g_going167) { alone167(dir); return 0; } if (k >= 20) { tr167("still being deleted after two seconds, in a folder that is to go:", g_gone167); return 0; } Sleep(100); }
    if (k) tr167("waited for what was being deleted there:", dir);
    tr167("only REX's files are left, removed:", dir);
    return drop167(dir, 1);
}
