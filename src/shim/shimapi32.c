/*
 * shimapi32.c - RetroExtender shim: directory handles on Windows 9x, and
 *               GetFinalPathNameByHandle as Vista answers it
 * by ages2001
 *
 * Directory handles.  Windows NT opens a directory like a file when
 * CreateFile is given FILE_FLAG_BACKUP_SEMANTICS, and programs do that to ask
 * about a directory (Rust's std::fs::metadata, Gecko's path resolution,
 * LMDB and Glean's databases, Chromium's base::File).  Windows 9x answers
 * ERROR_ACCESS_DENIED.  There REXSHIM gives such a CreateFile a handle of its
 * own: a small unnamed section that holds the directory's full path.  The
 * system then duplicates, inherits and closes it like any handle, and
 * REXSHIM answers for it, from the path:
 *
 *   GetFileInformationByHandle GetFileTime GetFileType GetFileSize(Ex)
 *   GetFinalPathNameByHandle NtQueryInformationFile / GetFileInformationByHandleEx
 *   FlushFileBuffers (nothing to flush)
 *   ReadFile / WriteFile: ERROR_INVALID_FUNCTION, as for a real directory
 *   SetFileTime: ERROR_ACCESS_DENIED (Windows 9x keeps no directory times
 *       that a program could set)
 *
 * GetFinalPathNameByHandle (Vista).  Before Vista the name of an open file
 * is the object name the kernel keeps: NtQueryObject(ObjectNameInformation)
 * gives "\Device\HarddiskN\PartitionM\path" (NT 3.1) or
 * "\Device\HarddiskVolumeN\path", which is turned into a drive path through
 * QueryDosDevice.  The forms Vista returns: VOLUME_NAME_DOS
 * "\\?\C:\path", VOLUME_NAME_NT the device form, VOLUME_NAME_NONE "\path";
 * VOLUME_NAME_GUID needs volume GUIDs (Windows 2000) and is refused with
 * ERROR_PATH_NOT_FOUND where there are none.  Too small a buffer: the size
 * needed, with the NUL.  Windows 9x: directory handles of REXSHIM's; for a
 * file the mapped-file name as before (shimapi2.c).
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#define REXAPI

#define D9_MAGIC 0x39445852UL           /* "RXD9" */
#define D9_SIZE  4096
typedef struct { DWORD magic, size; char path[MAX_PATH * 2]; } D9;

static int is9x32(void) { return (GetVersion() & 0x80000000UL) != 0; }

/* ---- which handles are directories of ours (a hint: every call looks) ------ */
#define D9_TAB 128
static HANDLE volatile g_d9[D9_TAB];
static unsigned slot32(HANDLE h) { ULONG_PTR v = (ULONG_PTR)h; return (unsigned)((v >> 2) ^ (v >> 9)) & (D9_TAB - 1); }
static int known32(HANDLE h)
{
    unsigned i = slot32(h), k;
    for (k = 0; k < 16; k++) { HANDLE v = g_d9[(i + k) & (D9_TAB - 1)]; if (v == h) return 1; if (!v) return 0; }
    return 0;
}
static void note32(HANDLE h)
{
    unsigned i = slot32(h), k;
    if (known32(h)) return;
    for (k = 0; k < 16; k++) {
        HANDLE volatile *s = &g_d9[(i + k) & (D9_TAB - 1)];
        if (!*s || *s == (HANDLE)(ULONG_PTR)1) { *s = h; return; }
    }
}
static void forget32(HANDLE h)
{
    unsigned i = slot32(h), k;
    for (k = 0; k < 16; k++) {
        HANDLE volatile *s = &g_d9[(i + k) & (D9_TAB - 1)];
        if (*s == h) { *s = (HANDLE)(ULONG_PTR)1; return; }
        if (!*s) return;
    }
}
/* the path behind a directory handle of ours: 1 */
static int path32(HANDLE h, char *out, int cb)
{
    D9 *d;
    if (!is9x32() || !h || h == INVALID_HANDLE_VALUE) return 0;
    d = (D9 *)MapViewOfFile(h, FILE_MAP_READ, 0, 0, D9_SIZE);
    if (!d) return 0;
    if (d->magic != D9_MAGIC || d->size != D9_SIZE) { UnmapViewOfFile(d); return 0; }
    rexl_strcpyn(out, d->path, cb);
    UnmapViewOfFile(d);
    note32(h);
    return 1;
}
/* for the other batches: is it one?  (cheap for every other handle once seen) */
int rexsh_d9_is(HANDLE h)
{
    if (!is9x32()) return 0;
    if (known32(h)) { char q[MAX_PATH * 2]; if (path32(h, q, sizeof q)) return 1; forget32(h); return 0; }
    return 0;                                     /* only handles CreateFile gave out can be ours */
}
int rexsh_d9_path(HANDLE h, char *out, int cb) { return known32(h) && path32(h, out, cb); }
void rexsh_dq_closed(HANDLE h);                         /* shimapi61.c: its enumeration */
void rexsh_d9_closed(HANDLE h) { if (known32(h)) { forget32(h); rexsh_dq_closed(h); } }

/* CreateFile(A) of a directory with FILE_FLAG_BACKUP_SEMANTICS (shimapi26.c):
 * 0 = not such a call; 1 = *out is the answer */
int rexsh_d9_open(LPCSTR name, DWORD acc, DWORD disp, DWORD fl, LPSECURITY_ATTRIBUTES sa, HANDLE *out)
{
    char full[MAX_PATH * 2], *fp; DWORD at; HANDLE m; D9 *d;
    (void)acc;
    if (!is9x32() || !(fl & FILE_FLAG_BACKUP_SEMANTICS) || !name) return 0;
    at = GetFileAttributesA(name);
    if (at == 0xFFFFFFFFUL || !(at & FILE_ATTRIBUTE_DIRECTORY)) return 0;   /* a file, or nothing: the system answers */
    if (disp == CREATE_NEW) { SetLastError(ERROR_ALREADY_EXISTS); *out = INVALID_HANDLE_VALUE; return 1; }
    if (disp != OPEN_EXISTING && disp != OPEN_ALWAYS) { SetLastError(ERROR_ACCESS_DENIED); *out = INVALID_HANDLE_VALUE; return 1; }
    if (!GetFullPathNameA(name, sizeof full, full, &fp)) rexl_strcpyn(full, name, sizeof full);
    {   /* no separator at the end, except after "C:" */
        int L = lstrlenA(full);
        while (L > 3 && (full[L - 1] == '\\' || full[L - 1] == '/')) full[--L] = 0;
    }
    m = CreateFileMappingA(INVALID_HANDLE_VALUE, sa, PAGE_READWRITE, 0, D9_SIZE, NULL);
    if (!m) { *out = INVALID_HANDLE_VALUE; return 1; }
    d = (D9 *)MapViewOfFile(m, FILE_MAP_WRITE, 0, 0, D9_SIZE);
    if (!d) { DWORD e = GetLastError(); CloseHandle(m); SetLastError(e); *out = INVALID_HANDLE_VALUE; return 1; }
    rexl_strcpyn(d->path, full, sizeof d->path);
    d->size = D9_SIZE; d->magic = D9_MAGIC;
    UnmapViewOfFile(d);
    note32(m);
    SetLastError(disp == OPEN_ALWAYS ? ERROR_ALREADY_EXISTS : 0);
    *out = m;
    return 1;
}

/* what FindFirstFile knows of the directory */
static int find32(const char *path, WIN32_FIND_DATAA *fd, DWORD *serial)
{
    HANDLE f; char root[4];
    if (lstrlenA(path) <= 3) {                    /* a root has no entry of its own */
        memset(fd, 0, sizeof *fd);
        fd->dwFileAttributes = FILE_ATTRIBUTE_DIRECTORY;
    } else {
        f = FindFirstFileA(path, fd);
        if (f == INVALID_HANDLE_VALUE) return 0;
        FindClose(f);
    }
    *serial = 0;
    root[0] = path[0]; root[1] = ':'; root[2] = '\\'; root[3] = 0;
    if (path[1] == ':') GetVolumeInformationA(root, NULL, 0, serial, NULL, NULL, NULL, 0);
    return 1;
}

REXAPI BOOL WINAPI rex_GetFileInformationByHandle(HANDLE h, LPBY_HANDLE_FILE_INFORMATION fi)
{
    char p[MAX_PATH * 2]; WIN32_FIND_DATAA fd; DWORD ser;
    if (!rexsh_d9_path(h, p, sizeof p)) return GetFileInformationByHandle(h, fi);
    if (!fi) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (!find32(p, &fd, &ser)) return FALSE;
    memset(fi, 0, sizeof *fi);
    fi->dwFileAttributes = fd.dwFileAttributes;
    fi->ftCreationTime = fd.ftCreationTime; fi->ftLastAccessTime = fd.ftLastAccessTime; fi->ftLastWriteTime = fd.ftLastWriteTime;
    fi->dwVolumeSerialNumber = ser;
    fi->nNumberOfLinks = 1;
    {   /* a file index: Windows 9x has none for directories; one made from the path keeps two handles of one directory equal */
        DWORD a = 0x811C9DC5UL, b = 0x01000193UL; const char *q;
        for (q = p; *q; q++) { char c = *q; if (c >= 'a' && c <= 'z') c = (char)(c - 32); a = (a ^ (BYTE)c) * 0x01000193UL; b = b * 31 + (BYTE)c; }
        fi->nFileIndexLow = a; fi->nFileIndexHigh = b & 0x7FFFFFFFUL;
    }
    return TRUE;
}
REXAPI BOOL WINAPI rex_GetFileTime(HANDLE h, LPFILETIME c, LPFILETIME a, LPFILETIME w)
{
    BY_HANDLE_FILE_INFORMATION fi;
    if (!known32(h)) return GetFileTime(h, c, a, w);
    if (!rex_GetFileInformationByHandle(h, &fi)) return FALSE;
    if (c) *c = fi.ftCreationTime;
    if (a) *a = fi.ftLastAccessTime;
    if (w) *w = fi.ftLastWriteTime;
    return TRUE;
}
REXAPI BOOL WINAPI rex_SetFileTime(HANDLE h, const FILETIME *c, const FILETIME *a, const FILETIME *w)
{
    if (!rexsh_d9_is(h)) return SetFileTime(h, c, a, w);
    SetLastError(ERROR_ACCESS_DENIED);
    return FALSE;
}
REXAPI DWORD WINAPI rex_GetFileSize(HANDLE h, LPDWORD hi)
{
    if (!rexsh_d9_is(h)) return GetFileSize(h, hi);
    if (hi) *hi = 0;
    SetLastError(0);
    return 0;
}

/* ---- GetFinalPathNameByHandle --------------------------------------------- */
DWORD rexsh_final_mapped_a(HANDLE h, LPSTR buf, DWORD cch);   /* shimapi2.c: the mapping way */
typedef struct { USHORT Length, MaximumLength; PWSTR Buffer; } USTR32;
typedef LONG (WINAPI *NTQO)(HANDLE, int, PVOID, ULONG, PULONG);

static int wl32(const WCHAR *s) { int n = 0; while (s[n]) n++; return n; }   /* (lstrlenW / lstrcpynW: not on every host) */
/* the object name of an open file, NT: L"\\Device\\...\\path" into out */
static int ntname32(HANDLE h, WCHAR *out, int cch)
{
    NTQO q = (NTQO)GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "NtQueryObject");
    static BYTE buf[sizeof(USTR32) + 2 * (MAX_PATH * 4) + 8]; ULONG ret = 0; USTR32 *u = (USTR32 *)buf; int n;
    static CRITICAL_SECTION cs; static LONG csi;
    if (!q) return 0;
    rexl_cs_once(&csi, &cs);
    EnterCriticalSection(&cs);
    if (q(h, 1 /* ObjectNameInformation */, buf, sizeof buf, &ret) < 0 || !u->Buffer || !u->Length) { LeaveCriticalSection(&cs); return 0; }
    n = u->Length / 2;
    if (n >= cch) { LeaveCriticalSection(&cs); return 0; }
    memcpy(out, u->Buffer, n * 2);
    out[n] = 0;
    LeaveCriticalSection(&cs);
    return n;
}
/* "\\Device\\X\\rest" -> drive letter + rest; 0 when no drive maps to it */
static int dosof32(const WCHAR *nt, WCHAR *drive, const WCHAR **rest)
{
    char d[3]; WCHAR t[MAX_PATH]; char ta[MAX_PATH]; int c;
    for (c = 'A'; c <= 'Z'; c++) {
        int L, i;
        d[0] = (char)c; d[1] = ':'; d[2] = 0;
        if (!QueryDosDeviceA(d, ta, sizeof ta)) continue;
        if (!MultiByteToWideChar(CP_ACP, 0, ta, -1, t, MAX_PATH)) continue;
        L = wl32(t);
        for (i = 0; i < L; i++) {
            WCHAR x = nt[i], y = t[i];
            if (x >= 'a' && x <= 'z') x = (WCHAR)(x - 32);
            if (y >= 'a' && y <= 'z') y = (WCHAR)(y - 32);
            if (x != y) break;
        }
        if (i == L && (nt[L] == '\\' || !nt[L])) { *drive = (WCHAR)c; *rest = nt + L; return 1; }
    }
    return 0;
}
static DWORD give32(const WCHAR *s, LPWSTR buf, DWORD cch)
{
    DWORD n = (DWORD)wl32(s);
    if (!buf || cch <= n) return n + 1;
    memcpy(buf, s, (n + 1) * 2);
    return n;
}
REXAPI DWORD WINAPI rex_GetFinalPathNameByHandleW(HANDLE h, LPWSTR buf, DWORD cch, DWORD flags)
{
    static WCHAR nt[MAX_PATH * 4], out[MAX_PATH * 4 + 8];       /* (callers are serialised below) */
    static CRITICAL_SECTION cs; static LONG csi;
    DWORD vol = flags & 7, r; WCHAR drive; const WCHAR *rest; char p[MAX_PATH * 2];
    if (vol == 1 /* VOLUME_NAME_GUID */) { SetLastError(ERROR_PATH_NOT_FOUND); return 0; }
    rexl_cs_once(&csi, &cs);
    EnterCriticalSection(&cs);
    if (rexsh_d9_path(h, p, sizeof p)) {                         /* 9x: a directory of ours */
        int n = MultiByteToWideChar(CP_ACP, 0, p, -1, nt + 4, MAX_PATH * 4 - 4);
        if (!n) { LeaveCriticalSection(&cs); return 0; }
        nt[0] = '\\'; nt[1] = '\\'; nt[2] = '?'; nt[3] = '\\';
        if (vol == 4 /* NONE */) r = give32(nt + 6, buf, cch);
        else if (vol == 2 /* NT: there is no device name on 9x */) { LeaveCriticalSection(&cs); SetLastError(ERROR_PATH_NOT_FOUND); return 0; }
        else r = give32(nt, buf, cch);
        LeaveCriticalSection(&cs);
        if (r > cch || !buf) SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return r;
    }
    if (!is9x32() && ntname32(h, nt, MAX_PATH * 4)) {
        if (vol == 2) r = give32(nt, buf, cch);
        else if (!dosof32(nt, &drive, &rest)) { LeaveCriticalSection(&cs); SetLastError(ERROR_PATH_NOT_FOUND); return 0; }
        else if (vol == 4) r = give32(*rest ? rest : L"\\", buf, cch);
        else {
            out[0] = '\\'; out[1] = '\\'; out[2] = '?'; out[3] = '\\'; out[4] = drive; out[5] = ':';
            { const WCHAR *q = *rest ? rest : L"\\"; int i = 0; while (q[i] && i < MAX_PATH * 4 - 1) { out[6 + i] = q[i]; i++; } out[6 + i] = 0; }
            r = give32(out, buf, cch);
        }
        LeaveCriticalSection(&cs);
        if (r > cch || !buf) SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return r;
    }
    LeaveCriticalSection(&cs);
    {   /* 9x files (or no object name): the mapped-file way, "C:\path" */
        char a[MAX_PATH * 2]; DWORD n = rexsh_final_mapped_a(h, a, sizeof a);
        WCHAR w[MAX_PATH * 2 + 8];
        if (!n) return 0;
        w[0] = '\\'; w[1] = '\\'; w[2] = '?'; w[3] = '\\';
        if (!MultiByteToWideChar(CP_ACP, 0, a, -1, w + 4, MAX_PATH * 2)) return 0;
        if (vol == 4) return give32(w + 6, buf, cch);
        if (vol == 2) { SetLastError(ERROR_PATH_NOT_FOUND); return 0; }
        return give32(w, buf, cch);
    }
}

REXAPI DWORD WINAPI rex_GetFinalPathNameByHandleA(HANDLE h, LPSTR buf, DWORD cch, DWORD flags)
{
    WCHAR w[MAX_PATH * 4 + 8]; char a[MAX_PATH * 4 + 8]; DWORD n = rex_GetFinalPathNameByHandleW(h, w, MAX_PATH * 4 + 8, flags), L;
    if (!n || n > MAX_PATH * 4) return n;
    if (!WideCharToMultiByte(CP_ACP, 0, w, -1, a, sizeof a, NULL, NULL)) return 0;
    L = (DWORD)lstrlenA(a);
    if (!buf || cch <= L) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return L + 1; }
    memcpy(buf, a, L + 1);
    return L;
}

/* asked by RexWantsOverride (shimapi17.c) */
int rexsh_dir9x_override(const char *name)
{
    static const char *const names[] = { "GetFileInformationByHandle", "GetFileTime", "SetFileTime", "GetFileSize" };
    int i;
    if (!is9x32()) return 0;
    for (i = 0; i < (int)(sizeof names / sizeof names[0]); i++) if (!rexl_ncmp(name, names[i])) return 1;
    return 0;
}
