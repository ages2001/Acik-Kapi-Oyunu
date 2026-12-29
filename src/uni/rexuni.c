/*
 * rexuni.c - REXUNI.DLL : Unicode (*W) API layer for Windows 9x
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * On the Win9x family most wide-character (*W) exports are present but stubbed
 * to fail (ERROR_CALL_NOT_IMPLEMENTED), so a modern application that calls them
 * loads yet misbehaves.  REXUNI provides working *W implementations that convert
 * to the ANSI (*A) form and call it - the classic "unicows" approach.
 *
 * Because the 9x stubs *exist*, REXPATCH redirects these names to REXUNI only
 * for the Win9x tier (REXCORE can also IAT-patch them at runtime); on NT the
 * real *W functions work and are left alone.
 *
 * This first REXUNI covers the high-impact file / string / environment /
 * registry surface.  The window-system *W APIs (RegisterClassW, CreateWindowExW,
 * Def/Call WindowProcW, SendMessageW ...) need per-window A/W message thunking
 * and are a documented larger follow-on - that half is what unicows spends most
 * of its effort on.  Exports are controlled by the generated REXUNI.def.
 */
#include <windows.h>
#include "rex.h"
#include "rexlegacy.h"

#define U

/* ---- small conversion helpers ------------------------------------------ */
#include "unidev.h"
static int w2a(LPCWSTR w, char *a, int acap)
{
    int n = WideCharToMultiByte(CP_ACP, 0, w, -1, a, acap, NULL, NULL);
    if (n > 4 && a[0] == '\\' && a[1] == '\\' && a[2] == '?') { undev(a); n = lstrlenA(a) + 1; }
    return n;
}
static int a2w(const char *a, LPWSTR w, int wcap)
{ return MultiByteToWideChar(CP_ACP, 0, a, -1, w, wcap); }

/* ======================================================================== */
/*  kernel32 - files                                                        */
/* ======================================================================== */
void rexu_ftrace(const char *fn, const char *p1, const char *p2)
{
    static int on = -1; static char path[MAX_PATH];
    char line[720], v[8]; HANDLE h; DWORD n, err = GetLastError();
    if (on < 0) on = GetEnvironmentVariableA("REX_TRACE", path, sizeof path) > 0 &&
                     GetEnvironmentVariableA("REX_TRACE_FILES", v, sizeof v) > 0;
    if (on) {
        wsprintfA(line, "[%lu pid %lu tid %lu] FILE %s %.300s%s%.300s err=%lu\r\n", GetTickCount(), GetCurrentProcessId(),
                  GetCurrentThreadId(), fn, p1 ? p1 : "", p2 ? " -> " : "", p2 ? p2 : "", err);
        h = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        if (h != INVALID_HANDLE_VALUE) {
            SetFilePointer(h, 0, NULL, FILE_END);
            WriteFile(h, line, lstrlenA(line), &n, NULL);
            CloseHandle(h);
        }
    }
    SetLastError(err);
}
#define FT_BOOL(fn, call, p1, p2) { BOOL r_ = (call); if (!r_) rexu_ftrace(fn, p1, p2); return r_; }

/* A device name ("\\.\...") that Windows 9x has nothing behind - a local named
 * pipe, a drive ("\\.\C:") - is REXSHIM's to open (shimapi30.c, shimapi26.c);
 * REXSHIM is loaded for it if the program did not bring it in.  Everything
 * else REXSHIM hands on to the system unchanged. */
static FARPROC shim_fn(const char *fn)
{
    HMODULE m = GetModuleHandleA("REXSHIM.DLL");
    if (!m) m = LoadLibraryA("REXSHIM.DLL");
    return m ? GetProcAddress(m, fn) : NULL;
}
/* a file of a program does not come in the place of Windows' own, nor is that deleted or moved away (REXSHIM, shimapi460.c, says
 * whose it is; op 1 copy, 2 move, 3 delete).  Only where such files lie: REXSHIM is not loaded for the others.  0: go on; 1: done; -1: it failed */
static int sysname(const char *p)
{
    char f[MAX_PATH], *q; int n, k = 0;
    if (!p || !(n = (int)GetFullPathNameA(p, MAX_PATH, f, &q)) || n >= MAX_PATH) return 0;
    for (q = f; *q; q++) if (*q == '\\') k++;
    if (k == 1) return 1;                                                            /* the root of a drive */
    { char w[MAX_PATH], c; n = (int)GetWindowsDirectoryA(w, MAX_PATH); if (n <= 0 || n >= MAX_PATH || lstrlenA(f) < n) return 0; c = f[n]; f[n] = 0; k = !lstrcmpiA(f, w); f[n] = c; return k && c == '\\'; }
}
int rexu_osfile(int op, const char *s, const char *d, DWORD fl)
{
    typedef int (WINAPI *P)(int, const char *, const char *, DWORD); P f;
    if (!sysname(op == 1 ? d : s) && !(op == 2 && d && sysname(d))) return 0;
    f = (P)shim_fn("RexOsFile");
    return f ? f(op, s, d, fl) : 0;
}
/* y is gone to the program, though it is there */
int rexu_osgone(const char *y) { return GetFileAttributesA(y) != 0xFFFFFFFFUL && rexu_osfile(4, y, NULL, 0); }
#define p2a(w, a, n) (w2a(w, a, n), rexsep_one(a))          /* the name of a file */
U HANDLE WINAPI rexu_CreateFileW(LPCWSTR fn, DWORD acc, DWORD sh,
        LPSECURITY_ATTRIBUTES sa, DWORD disp, DWORD fl, HANDLE tpl)
{   /* FILE_SHARE_DELETE does not exist on Windows 9x: CreateFile answers
     * ERROR_INVALID_PARAMETER for it (measured on 95 RTM, src/test/fstest.c).
     * The file is opened without it - nobody can delete it while it is open,
     * which is what the system can do. */
    typedef HANDLE (WINAPI *P)(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
    char a[MAX_PATH*2]; p2a(fn,a,sizeof a);
    if ((a[0] == '\\' && a[1] == '\\' && (a[2] == '.' || a[2] == '?') && a[3] == '\\') || (fl & FILE_FLAG_BACKUP_SEMANTICS) || ((acc & (GENERIC_WRITE | GENERIC_ALL)) && fn && sysname(a))) {   /* + device interfaces ("\\?\usbstor#disk..."), directories */
        P f = (P)shim_fn("CreateFileA");
        if (f) {
            HANDLE d_ = f(a,acc,sh & ~4UL,sa,disp,fl,tpl);
            if (d_ != INVALID_HANDLE_VALUE || a[0] == '\\' || GetLastError() != ERROR_INVALID_PARAMETER) return d_;
        }
        /* a file, opened the way stat() of the Universal C Runtime does it (FILE_READ_ATTRIBUTES,
         * backup semantics): as any other file, below (src/test/ucstat.c) */
        if (a[0] != '\\') fl &= ~FILE_FLAG_BACKUP_SEMANTICS;
    }
    { HANDLE h_ = CreateFileA(a,acc,sh & ~4UL,sa,disp,fl,tpl);
      DWORD g = 0;
      /* the specific file rights of NT (FILE_APPEND_DATA alone: Chromium's log file) are
       * ERROR_INVALID_PARAMETER to Windows 9x: asked again with the generic rights they
       * belong to; append-only data starts at the end of the file */
      if (h_ == INVALID_HANDLE_VALUE && GetLastError() == ERROR_INVALID_PARAMETER && (acc & 0x01FF)) {
          if (acc & (FILE_READ_DATA | FILE_READ_EA | FILE_READ_ATTRIBUTES | FILE_EXECUTE)) g |= GENERIC_READ;
          if (acc & (FILE_WRITE_DATA | FILE_APPEND_DATA | FILE_WRITE_EA | FILE_WRITE_ATTRIBUTES)) g |= GENERIC_WRITE;
          g |= acc & (GENERIC_READ | GENERIC_WRITE);
          rexu_ftrace("CreateFileW (NT file rights, asked again with generic ones)", a, NULL);
          h_ = CreateFileA(a,g,sh & ~4UL,sa,disp,fl,tpl);
          if (h_ != INVALID_HANDLE_VALUE && (acc & FILE_APPEND_DATA) && !(acc & FILE_WRITE_DATA))
              SetFilePointer(h_, 0, NULL, FILE_END);
      }
      if (h_ == INVALID_HANDLE_VALUE) rexu_ftrace("CreateFileW", a, NULL);
      return h_; } }

U DWORD WINAPI rexu_GetFileAttributesW(LPCWSTR fn)
{ char a[MAX_PATH*2]; DWORD r; p2a(fn,a,sizeof a); r = GetFileAttributesA(a);
  if (r == 0xFFFFFFFFUL) rexu_ftrace("GetFileAttributesW", a, NULL);
  return r; }

U BOOL WINAPI rexu_SetFileAttributesW(LPCWSTR fn, DWORD at)
{ char a[MAX_PATH*2]; p2a(fn,a,sizeof a); FT_BOOL("SetFileAttributesW", SetFileAttributesA(a,at), a, NULL) }

U BOOL WINAPI rexu_DeleteFileW(LPCWSTR fn)
{ char a[MAX_PATH*2]; p2a(fn,a,sizeof a); if (rexu_osfile(3, a, NULL, 0) > 0) return TRUE; FT_BOOL("DeleteFileW", DeleteFileA(a), a, NULL) }

U BOOL WINAPI rexu_MoveFileW(LPCWSTR a1, LPCWSTR a2)
{ char x[MAX_PATH*2],y[MAX_PATH*2]; p2a(a1,x,sizeof x); p2a(a2,y,sizeof y); { int o = rexu_osfile(2, x, y, 0); if (o) return o > 0; } FT_BOOL("MoveFileW", MoveFileA(x,y), x, y) }

U BOOL WINAPI rexu_CopyFileW(LPCWSTR a1, LPCWSTR a2, BOOL noover)
{ char x[MAX_PATH*2],y[MAX_PATH*2]; p2a(a1,x,sizeof x); p2a(a2,y,sizeof y); if (!noover || rexu_osgone(y)) { int o = rexu_osfile(1, x, y, 0); if (o) return o > 0; } FT_BOOL("CopyFileW", CopyFileA(x,y,noover), x, y) }

U BOOL WINAPI rexu_CreateDirectoryW(LPCWSTR fn, LPSECURITY_ATTRIBUTES sa)
{ char a[MAX_PATH*2]; p2a(fn,a,sizeof a); FT_BOOL("CreateDirectoryW", CreateDirectoryA(a,sa), a, NULL) }

U BOOL WINAPI rexu_RemoveDirectoryW(LPCWSTR fn)
{ char a[MAX_PATH*2]; p2a(fn,a,sizeof a); FT_BOOL("RemoveDirectoryW", RemoveDirectoryA(a), a, NULL) }

static void fd_a2w(const WIN32_FIND_DATAA *fa, WIN32_FIND_DATAW *fw)
{
    fw->dwFileAttributes = fa->dwFileAttributes;
    fw->ftCreationTime = fa->ftCreationTime;
    fw->ftLastAccessTime = fa->ftLastAccessTime;
    fw->ftLastWriteTime = fa->ftLastWriteTime;
    fw->nFileSizeHigh = fa->nFileSizeHigh;
    fw->nFileSizeLow  = fa->nFileSizeLow;
    a2w(fa->cFileName, fw->cFileName, MAX_PATH);
    a2w(fa->cAlternateFileName, fw->cAlternateFileName, 14);
}
U HANDLE WINAPI rexu_FindFirstFileW(LPCWSTR fn, WIN32_FIND_DATAW *fw)
{
    char a[MAX_PATH*2]; WIN32_FIND_DATAA fa; HANDLE h;
    p2a(fn,a,sizeof a);
    h = FindFirstFileA(a,&fa);
    if (h != INVALID_HANDLE_VALUE) fd_a2w(&fa,fw);
    else rexu_ftrace("FindFirstFileW", a, NULL);
    return h;
}
U BOOL WINAPI rexu_FindNextFileW(HANDLE h, WIN32_FIND_DATAW *fw)
{
    WIN32_FIND_DATAA fa;
    if (!FindNextFileA(h,&fa)) return FALSE;
    fd_a2w(&fa,fw); return TRUE;
}

/* The length rules of the functions that fill a caller's buffer, which
 * programs rely on for their "ask for the size, allocate, ask again"
 * sequence (SQLite's winFullPathname calls GetFullPathNameW(name, 0, 0, 0)
 * first; the 0 it got here made every database open in Firefox fail with
 * "unable to open database file" on Windows 95):
 *
 *   outw_path   buffer large enough: characters written, without the NUL
 *               too small (or none): characters needed, with the NUL
 */
static DWORD outw_path(const char *a, LPWSTR buf, DWORD cch)
{
    DWORD need = (DWORD)MultiByteToWideChar(CP_ACP, 0, a, -1, NULL, 0);     /* with the NUL */
    if (!need) return 0;
    if (!buf || cch < need) return need;
    MultiByteToWideChar(CP_ACP, 0, a, -1, buf, (int)cch);
    return need - 1;
}

U DWORD WINAPI rexu_GetFullPathNameW(LPCWSTR fn, DWORD cch, LPWSTR buf, LPWSTR *part)
{
    char a[MAX_PATH*2], out[MAX_PATH*2]; char *pa=NULL; DWORD n, r;
    p2a(fn,a,sizeof a);
    n = GetFullPathNameA(a, sizeof out, out, &pa);
    if (!n || n >= sizeof out) return 0;
    r = outw_path(out, buf, cch);
    if (part) {
        *part = NULL;
        if (buf && r && r < cch && pa) {             /* the file part: after the last separator of the result */
            int k = (int)r;
            while (k > 0 && buf[k - 1] != '\\' && buf[k - 1] != '/') k--;
            if (buf[k]) *part = buf + k;
        }
    }
    return r;
}

U DWORD WINAPI rexu_GetCurrentDirectoryW(DWORD cch, LPWSTR buf)
{ char a[MAX_PATH*2]; DWORD n = GetCurrentDirectoryA(sizeof a,a); if(!n || n >= sizeof a) return 0; return outw_path(a,buf,cch); }
U BOOL  WINAPI rexu_SetCurrentDirectoryW(LPCWSTR fn)
{ char a[MAX_PATH*2]; p2a(fn,a,sizeof a); return SetCurrentDirectoryA(a); }
U DWORD WINAPI rexu_GetTempPathW(DWORD cch, LPWSTR buf)
{ char a[MAX_PATH*2]; DWORD n = GetTempPathA(sizeof a,a); if(!n || n >= sizeof a) return 0; return outw_path(a,buf,cch); }

/* ======================================================================== */
/*  kernel32 - modules / env                                                */
/* ======================================================================== */
U DWORD WINAPI rexu_GetModuleFileNameW(HMODULE m, LPWSTR buf, DWORD cch)
{   /* too small: the name cut to the buffer (with a NUL), the buffer size returned */
    char a[MAX_PATH*2]; WCHAR w[MAX_PATH*2]; DWORD n=GetModuleFileNameA(m,a,sizeof a), L, i;
    if(!n || !buf || !cch) return 0;
    L = (DWORD)MultiByteToWideChar(CP_ACP, 0, a, -1, w, MAX_PATH*2);
    if (!L) return 0;
    L--;
    if (L < cch) { for (i = 0; i <= L; i++) buf[i] = w[i]; return L; }
    for (i = 0; i + 1 < cch; i++) buf[i] = w[i];
    buf[cch - 1] = 0;
    SetLastError(ERROR_INSUFFICIENT_BUFFER);
    return cch;
}
U HMODULE WINAPI rexu_LoadLibraryW(LPCWSTR fn)
{ char a[MAX_PATH*2]; p2a(fn,a,sizeof a); return LoadLibraryA(a); }
U HMODULE WINAPI rexu_GetModuleHandleW(LPCWSTR fn)
{ char a[MAX_PATH*2]; if(!fn) return GetModuleHandleA(NULL); w2a(fn,a,sizeof a); return GetModuleHandleA(a); }
U DWORD WINAPI rexu_GetEnvironmentVariableW(LPCWSTR nm, LPWSTR buf, DWORD cch)
{   /* large values are asked for with the size the system reports */
    char an[256], sm[2048], *av = sm; DWORD n, r;
    w2a(nm,an,sizeof an);
    n = GetEnvironmentVariableA(an, sm, sizeof sm);
    if (!n) return 0;
    if (n >= sizeof sm) {
        av = (char *)HeapAlloc(GetProcessHeap(), 0, n + 1);
        if (!av) return 0;
        if (!GetEnvironmentVariableA(an, av, n + 1)) { HeapFree(GetProcessHeap(), 0, av); return 0; }
    }
    r = outw_path(av, buf, cch);
    if (av != sm) HeapFree(GetProcessHeap(), 0, av);
    return r;
}
U BOOL WINAPI rexu_SetEnvironmentVariableW(LPCWSTR nm, LPCWSTR val)
{ char an[256],av[2048]; w2a(nm,an,sizeof an); if(val) w2a(val,av,sizeof av); return SetEnvironmentVariableA(an, val?av:NULL); }
U DWORD WINAPI rexu_ExpandEnvironmentStringsW(LPCWSTR src, LPWSTR dst, DWORD cch)
{   /* returns the characters of the result with the NUL - stored, or needed */
    char s[2048],d[4096]; DWORD n, need;
    w2a(src,s,sizeof s);
    n = ExpandEnvironmentStringsA(s,d,sizeof d);
    if (!n || n > sizeof d) return 0;
    need = (DWORD)MultiByteToWideChar(CP_ACP, 0, d, -1, NULL, 0);
    if (dst && cch >= need) MultiByteToWideChar(CP_ACP, 0, d, -1, dst, (int)cch);
    return need;
}
U void WINAPI rexu_OutputDebugStringW(LPCWSTR s)
{ char a[1024]; w2a(s,a,sizeof a); OutputDebugStringA(a); }

/* ======================================================================== */
/*  kernel32 - string helpers                                               */
/* ======================================================================== */
U int WINAPI rexu_lstrlenW(LPCWSTR s){ int n=0; if(s) while(s[n]) n++; return n; }
U LPWSTR WINAPI rexu_lstrcpyW(LPWSTR d, LPCWSTR s){ LPWSTR r=d; while((*d++=*s++)!=0); return r; }
U LPWSTR WINAPI rexu_lstrcatW(LPWSTR d, LPCWSTR s){ LPWSTR r=d; while(*d)d++; while((*d++=*s++)!=0); return r; }

/* ======================================================================== */
/*  advapi32 - registry (names + REG_SZ data conversion)                    */
/* ======================================================================== */
/* Windows 9x keeps what Windows NT has under
 * HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion (product name,
 * version, install date) under ...\Windows\CurrentVersion.  Opening the
 * NT key, which does not exist there, opens the 9x one, and its install date
 * is given in the NT form: InstallDate, a REG_DWORD of seconds since 1970,
 * from the 9x FirstInstallDateTime (a DOS date and time, local), whenever the
 * NT key - missing, or holding only what programs put there - has none.
 * Nothing is written to the registry. */
static HKEY g_ntcv[8];
static int is_ntcv(HKEY k) { int i; for (i = 0; i < 8; i++) if (k && g_ntcv[i] == k) return 1; return 0; }
U LONG WINAPI rexu_RegOpenKeyExW(HKEY k, LPCWSTR sub, DWORD opt, REGSAM sam, PHKEY out)
{
    char a[512]; LONG rc; int ntcv;
    if (sub) w2a(sub, a, sizeof a);
    ntcv = sub && k == HKEY_LOCAL_MACHINE && out && !lstrcmpiA(a, "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion");
    rc = RegOpenKeyExA(k, sub ? a : NULL, opt, sam & ~0x0300UL /* KEY_WOW64_*: NT only */, out);
    /* (the key can exist on 9x with a few values in it - REXSETUP's FontSubstitutes below it, say) */
    if (ntcv && rc == ERROR_FILE_NOT_FOUND)
        rc = RegOpenKeyExA(k, "SOFTWARE\\Microsoft\\Windows\\CurrentVersion", 0, sam & ~0x0300UL, out);
    if (ntcv && rc == ERROR_SUCCESS) {
        static LONG next;      /* a ring: an entry left by a closed key is harmless (the value is looked up afresh) */
        g_ntcv[InterlockedIncrement(&next) & 7] = *out;
    }
    return rc;
}
static LONG ntcv_installdate(HKEY k, LPDWORD type, LPBYTE data, LPDWORD cb)
{
    BYTE b[8]; DWORD t = 0, n = sizeof b; FILETIME lf, ft; ULONGLONG v; HKEY w; LONG rc;
    (void)k;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Windows\\CurrentVersion", 0, KEY_READ, &w) != ERROR_SUCCESS) return ERROR_FILE_NOT_FOUND;
    rc = RegQueryValueExA(w, "FirstInstallDateTime", NULL, &t, b, &n);
    RegCloseKey(w);
    if (rc != ERROR_SUCCESS || n < 4) return ERROR_FILE_NOT_FOUND;
    if (!DosDateTimeToFileTime(*(WORD *)(b + 2), *(WORD *)b, &lf) || !LocalFileTimeToFileTime(&lf, &ft)) return ERROR_FILE_NOT_FOUND;
    v = ((ULONGLONG)ft.dwHighDateTime << 32 | ft.dwLowDateTime) / 10000000ULL - 11644473600ULL;
    if (type) *type = REG_DWORD;
    if (!data) { if (cb) *cb = 4; return ERROR_SUCCESS; }
    if (!cb || *cb < 4) { if (cb) *cb = 4; return ERROR_MORE_DATA; }
    *(DWORD *)data = (DWORD)v; *cb = 4;
    return ERROR_SUCCESS;
}
U LONG WINAPI rexu_RegCreateKeyExW(HKEY k, LPCWSTR sub, DWORD r, LPWSTR cls, DWORD opt,
        REGSAM sam, LPSECURITY_ATTRIBUTES sa, PHKEY out, LPDWORD disp)
{ char a[512],c[256]; w2a(sub,a,sizeof a); if(cls) w2a(cls,c,sizeof c);
  return RegCreateKeyExA(k,a,r,cls?c:NULL,opt,sam & ~0x0300UL /* KEY_WOW64_* */,sa,out,disp); }
/* the kinds of values that hold text: converted, whatever their length */
static int regtext(DWORD t) { return t == REG_SZ || t == REG_EXPAND_SZ || t == REG_MULTI_SZ || t == 6 /* REG_LINK */; }
U LONG WINAPI rexu_RegQueryValueExW(HKEY k, LPCWSTR val, LPDWORD rv, LPDWORD type, LPBYTE data, LPDWORD cb)
{
    char vn[512]; BYTE fix[512], *d = fix, *big = NULL; DWORD t = 0, sz, room, need; LONG rc; int i;
    if (data && !cb) return ERROR_INVALID_PARAMETER;
    room = data ? *cb : 0;                                 /* (without a buffer *cb may hold anything) */
    if (val) w2a(val, vn, sizeof vn);
    for (i = 0; ; i++) {                                    /* the value itself is read always: its size in UTF-16 depends on it */
        sz = big ? HeapSize(GetProcessHeap(), 0, big) : sizeof fix; d = big ? big : fix;
        rc = RegQueryValueExA(k, val ? vn : NULL, rv, &t, d, &sz);
        if (rc != ERROR_MORE_DATA || i == 4) break;
        if (big) HeapFree(GetProcessHeap(), 0, big);
        big = (BYTE *)HeapAlloc(GetProcessHeap(), 0, sz + 64);
        if (!big) return ERROR_OUTOFMEMORY;
    }
    if (rc == ERROR_FILE_NOT_FOUND && val && is_ntcv(k) && !lstrcmpiA(vn, "InstallDate")) { if (big) HeapFree(GetProcessHeap(), 0, big); return ntcv_installdate(k, type, data, cb); }
    if (type) *type = t;
    if (rc == ERROR_SUCCESS) {
        need = regtext(t) && sz ? (DWORD)MultiByteToWideChar(CP_ACP, 0, (char *)d, (int)sz, NULL, 0) * 2 : sz;
        if (data) {
            if (room < need) rc = ERROR_MORE_DATA;
            else if (regtext(t)) { if (sz) MultiByteToWideChar(CP_ACP, 0, (char *)d, (int)sz, (LPWSTR)data, (int)(need / 2)); }
            else CopyMemory(data, d, sz);
        }
        if (cb) *cb = need;
    }
    if (big) HeapFree(GetProcessHeap(), 0, big);
    return rc;
}
U LONG WINAPI rexu_RegSetValueExW(HKEY k, LPCWSTR val, DWORD r, DWORD type, const BYTE *data, DWORD cb)
{
    char vn[512], *a; int n; LONG rc;
    if (val) w2a(val, vn, sizeof vn);
    if (!regtext(type) || !data || cb < 2) return RegSetValueExA(k, val ? vn : NULL, r, type, data, cb);
    a = (char *)HeapAlloc(GetProcessHeap(), 0, cb + 2);     /* (two bytes for a character at the most) */
    if (!a) return ERROR_OUTOFMEMORY;
    n = WideCharToMultiByte(CP_ACP, 0, (LPCWSTR)data, (int)(cb / 2), a, (int)cb, NULL, NULL);
    a[n] = 0; if (n && a[n - 1] && type != REG_MULTI_SZ) n++;      /* a string given without its end: Windows 9x stores it with one */
    rc = RegSetValueExA(k, val ? vn : NULL, r, type, (const BYTE *)a, (DWORD)n);
    HeapFree(GetProcessHeap(), 0, a);
    return rc;
}

/* ======================================================================== */
/*  user32 / gdi32 - the simple, non-windowing wide APIs                    */
/* ======================================================================== */
/* a text of any length in the code page, in the heap; n < 0: up to its NUL */
static char *long_a(LPCWSTR s, int n, int *out)
{
    int k = n < 0 ? rexu_lstrlenW(s) + 1 : n, m; char *a = (char *)HeapAlloc(GetProcessHeap(), 0, (DWORD)k * 2 + 2);
    if (!a) return NULL;
    m = k ? WideCharToMultiByte(CP_ACP, 0, s, k, a, k * 2 + 1, NULL, NULL) : 0; a[m] = 0;
    if (out) *out = m;
    return a;
}
U int WINAPI rexu_MessageBoxW(HWND h, LPCWSTR text, LPCWSTR cap, UINT ty)
{
    char c[512], *t = text ? long_a(text, -1, NULL) : NULL; int r;
    if (cap) w2a(cap, c, sizeof c);
    r = MessageBoxA(h, t, cap ? c : NULL, ty);
    if (t) { DWORD e = GetLastError(); HeapFree(GetProcessHeap(), 0, t); SetLastError(e); }
    return r;
}
U BOOL WINAPI rexu_TextOutW(HDC dc, int x, int y, LPCWSTR s, int n)
{
    typedef BOOL (WINAPI *P)(HDC, int, int, LPCWSTR, int);
    static P sys; static int asked;
    char a[2048]; int na;
    if (!asked) { asked = 1; sys = (P)uni_real("GDI32.DLL", "TextOutW"); }
    if (sys) return sys(dc, x, y, s, n);            /* real on Windows 95: full Unicode */
    na = WideCharToMultiByte(CP_ACP,0,s,n,a,sizeof a,NULL,NULL); return TextOutA(dc,x,y,a,na);
}
U int WINAPI rexu_DrawTextW(HDC dc, LPCWSTR s, int n, LPRECT r, UINT fmt)
{
    char *a; int na = 0, h; DWORD e; RECT rc; LPRECT to = r;
    if (r) { rc = *r; r = &rc; }                /* (98 draws nothing for a rectangle in read-only memory: src/test/rodata.c) */
    if (!s) return DrawTextA(dc, NULL, n, r, fmt);
    a = long_a(s, n, &na); if (!a) return 0;
    h = DrawTextA(dc, a, n < 0 ? -1 : na, r, fmt);
    e = GetLastError(); HeapFree(GetProcessHeap(), 0, a); SetLastError(e);
    if (to && (fmt & DT_CALCRECT)) *to = rc;
    return h;
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID res)
{ (void)res; if (reason==DLL_PROCESS_ATTACH) rexl_disable_thread_calls(inst); return TRUE; }

long WINAPI rexu_UniVersion(void){ return REX_VER_NUM; }
