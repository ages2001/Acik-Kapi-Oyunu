/*
 * rexuni6.c - REXUNI batch 6: the *W calls Firefox 115 ESR and the VC++ 14
 * runtime use that Windows 95 / 98 / ME only stub out
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * kernel32  lstrcmpW lstrcpynW GetStartupInfoW GetComputerNameW
 *           Get/WritePrivateProfileStringW SearchPathW FindResourceW
 *           GetFileAttributesExW FindFirstFileExW QueryDosDeviceW
 *           GetDateFormatW GetTimeFormatW EnumSystemLocalesW
 *           WriteConsoleW ReadConsoleW ReadConsoleInputW
 *           CreateNamedPipeW WaitNamedPipeW CallNamedPipeW (REXSHIM's pipes)
 * user32    FindWindowExW Get/Set/RemovePropW SendMessageTimeoutW
 *           SetClassLongW MessageBoxIndirectW wsprintfW
 * advapi32  RegOpenKeyW RegCreateKeyW RegEnumKeyW CryptAcquireContextW
 *           CryptSignHashW, the event log (accepted, not stored), and the
 *           NT service / security calls (documented "not supported" results)
 */
#include <windows.h>
#include <string.h>
#include <stdarg.h>
#include "rex.h"
#include "rexlegacy.h"

#define U

static FARPROC up6(const char *dll, const char *fn)
{
    HMODULE m = GetModuleHandleA(dll);
    if (!m) m = LoadLibraryA(dll);
    return m ? GetProcAddress(m, fn) : NULL;
}
#include "unidev.h"
static char *wa6(LPCWSTR w, char *buf, int cb)
{
    if (!w) return NULL;
    if (!WideCharToMultiByte(CP_ACP, 0, w, -1, buf, cb, NULL, NULL)) buf[0] = 0;
    undev(buf);
    return buf;
}
static int aw6(const char *a, LPWSTR w, int cch)
{
    int n;
    if (!w || cch <= 0) return 0;
    n = MultiByteToWideChar(CP_ACP, 0, a ? a : "", -1, w, cch);
    if (!n) { w[cch - 1] = 0; n = cch; }
    return n;
}
/* a resource / atom name: integer ids pass unchanged */
static LPCSTR rname(LPCWSTR w, char *buf, int cb)
{
    if (((ULONG_PTR)w >> 16) == 0) return (LPCSTR)w;
    return wa6(w, buf, cb);
}

/* ---- strings ---------------------------------------------------------- */
U LPWSTR WINAPI rexu_lstrcpynW(LPWSTR d, LPCWSTR s, int n)
{
    int i;
    if (!d || n <= 0) return d;
    for (i = 0; i < n - 1 && s && s[i]; i++) d[i] = s[i];
    d[i] = 0;
    return d;
}

/* wvsprintfW over the ANSI one: the format is converted, %s/%c take wide
 * arguments (as in the W version), %S/%C take narrow ones */
static int wfmt(LPWSTR out, LPCWSTR fmt, va_list ap)
{
    char f[1024], tmp[1100]; int o = 0, i = 0, L = 0;
    WCHAR w[1100];
    if (!out || !fmt) return 0;
    out[0] = 0;
    while (fmt[i] && L < 1023) {
        if (fmt[i] != '%') {
            /* copy literal text up to the next % */
            int s = i; char lit[512]; int n;
            while (fmt[i] && fmt[i] != '%' && i - s < 500) i++;
            n = WideCharToMultiByte(CP_ACP, 0, fmt + s, i - s, lit, sizeof lit - 1, NULL, NULL);
            lit[n] = 0;
            n = MultiByteToWideChar(CP_ACP, 0, lit, -1, out + o, 1024 - o);
            o += n > 0 ? n - 1 : 0;
            continue;
        }
        /* one conversion: %[flags][width][.prec][h|l|I64]type */
        {
            int s = i++, n; char spec[32]; int k = 0;
            spec[k++] = '%';
            if (fmt[i] == '%') { out[o++] = '%'; out[o] = 0; i++; continue; }
            while (fmt[i] && strchr("-+#0 ", (char)fmt[i]) && k < 30) spec[k++] = (char)fmt[i++];
            while (fmt[i] >= '0' && fmt[i] <= '9' && k < 30) spec[k++] = (char)fmt[i++];
            if (fmt[i] == '.') { spec[k++] = '.'; i++; while (fmt[i] >= '0' && fmt[i] <= '9' && k < 30) spec[k++] = (char)fmt[i++]; }
            {
                int wide = 1, isl = 0;
                if (fmt[i] == 'h') { wide = 0; i++; }
                else if (fmt[i] == 'l') { isl = 1; i++; }
                switch (fmt[i]) {
                case 's': case 'S': {
                    int narrow = (fmt[i] == 'S') || !wide;
                    char sb[1024];
                    if (isl) narrow = 0;
                    spec[k++] = 's'; spec[k] = 0;
                    if (narrow) { const char *a = va_arg(ap, const char *); wsprintfA(tmp, spec, a ? a : "(null)"); }
                    else { LPCWSTR ws = va_arg(ap, LPCWSTR); wa6(ws ? ws : L"(null)", sb, sizeof sb); wsprintfA(tmp, spec, sb); }
                    break; }
                case 'c': case 'C': {
                    int c = va_arg(ap, int); char cb[4]; WCHAR wc = (WCHAR)c;
                    if (fmt[i] == 'c' && wide) { int m = WideCharToMultiByte(CP_ACP, 0, &wc, 1, cb, 3, NULL, NULL); cb[m] = 0; }
                    else { cb[0] = (char)c; cb[1] = 0; }
                    spec[k++] = 's'; spec[k] = 0; wsprintfA(tmp, spec, cb);
                    break; }
                case 'd': case 'i': case 'u': case 'x': case 'X': case 'p': {
                    if (fmt[i] == 'I' ) { }
                    spec[k++] = isl ? 'l' : 0; if (!isl) k--;
                    spec[k++] = (char)fmt[i]; spec[k] = 0;
                    wsprintfA(tmp, spec, va_arg(ap, long));
                    break; }
                default:
                    tmp[0] = 0;
                    break;
                }
                if (fmt[i]) i++;
                (void)s;
            }
            n = MultiByteToWideChar(CP_ACP, 0, tmp, -1, w, 1100);
            if (n > 0 && o + n - 1 < 1024) { memcpy(out + o, w, (n - 1) * sizeof(WCHAR)); o += n - 1; out[o] = 0; }
        }
        L = o;
    }
    out[o] = 0;
    return o;
}
U int WINAPI rexu_wvsprintfW(LPWSTR out, LPCWSTR fmt, va_list ap) { return wfmt(out, fmt, ap); }
U int __cdecl rexu_wsprintfW(LPWSTR out, LPCWSTR fmt, ...)
{
    va_list ap; int r;
    va_start(ap, fmt);
    r = wfmt(out, fmt, ap);
    va_end(ap);
    return r;
}

/* ---- kernel32 ------------------------------------------------------------ */
U void WINAPI rexu_GetStartupInfoW(LPSTARTUPINFOW si)
{
    STARTUPINFOA a; static WCHAR desk[MAX_PATH], title[MAX_PATH];
    if (!si) return;
    a.cb = sizeof a;
    GetStartupInfoA(&a);
    memcpy(si, &a, sizeof a);              /* same layout; strings replaced */
    si->cb = sizeof *si;
    si->lpReserved = NULL;
    aw6(a.lpDesktop, desk, MAX_PATH); si->lpDesktop = a.lpDesktop ? desk : NULL;
    aw6(a.lpTitle, title, MAX_PATH); si->lpTitle = a.lpTitle ? title : NULL;
}

U BOOL WINAPI rexu_GetComputerNameW(LPWSTR b, LPDWORD n)
{
    char a[MAX_COMPUTERNAME_LENGTH + 2]; DWORD k = sizeof a;
    if (!b || !n) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (!GetComputerNameA(a, &k)) return FALSE;
    if (*n < k + 1) { *n = k + 1; SetLastError(ERROR_BUFFER_OVERFLOW); return FALSE; }
    aw6(a, b, (int)*n);
    *n = k;
    return TRUE;
}

/* A profile file in UTF-16 (FF FE first): Windows 9x reads it as ANSI text
 * and finds nothing.  REXSHIM reads and writes such files itself
 * (src/shim/shimapi72.c); its function of that name is returned for one,
 * NULL for every other file. */
FARPROC rexu_ini_shim(const WCHAR *file, const char *name)
{
    char f[MAX_PATH], p[MAX_PATH * 2]; HANDLE h; BYTE mark[2]; DWORD got = 0; int i, sep = 0; HMODULE m;
    if (!file) return NULL;
    rexsep_one(wa6(file, f, sizeof f));
    for (i = 0; f[i]; i++) if (f[i] == '\\' || f[i] == '/' || f[i] == ':') sep = 1;
    p[0] = 0;
    if (!sep) { UINT n = GetWindowsDirectoryA(p, MAX_PATH - 2); if (n && p[n - 1] != '\\') lstrcatA(p, "\\"); }
    lstrcatA(p, f);
    h = CreateFileA(p, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return NULL;
    if (!ReadFile(h, mark, 2, &got, NULL)) got = 0;
    CloseHandle(h);
    if (got != 2 || mark[0] != 0xFF || mark[1] != 0xFE) return NULL;
    m = GetModuleHandleA("REXSHIM.DLL");
    if (!m) m = LoadLibraryA("REXSHIM.DLL");
    return m ? GetProcAddress(m, name) : NULL;
}

U DWORD WINAPI rexu_GetPrivateProfileStringW(LPCWSTR sec, LPCWSTR key, LPCWSTR def, LPWSTR out, DWORD n, LPCWSTR file)
{
    char s[256], k[256], d[1024], f[MAX_PATH]; char *buf; DWORD r, i;
    typedef DWORD (WINAPI *P)(LPCWSTR, LPCWSTR, LPCWSTR, LPWSTR, DWORD, LPCWSTR);
    P sh = (P)rexu_ini_shim(file, "GetPrivateProfileStringW");
    if (sh) return sh(sec, key, def, out, n, file);
    if (!out || !n) return 0;
    buf = (char *)HeapAlloc(GetProcessHeap(), 0, n * 2 + 2);
    if (!buf) return 0;
    r = GetPrivateProfileStringA(wa6(sec, s, sizeof s), wa6(key, k, sizeof k), wa6(def ? def : L"", d, sizeof d),
                                 buf, n * 2, rexsep_one(wa6(file, f, sizeof f)));
    /* lists (NULL section or key) are double-NUL separated: convert piecewise */
    {
        DWORD o = 0; i = 0;
        while (i < r && o < n - 1) {
            int L = lstrlenA(buf + i), m;
            m = MultiByteToWideChar(CP_ACP, 0, buf + i, L, out + o, (int)(n - 1 - o));
            o += (DWORD)m;
            i += (DWORD)L;
            if (i < r) { out[o++] = 0; i++; }        /* list separator */
        }
        out[o] = 0;
        if (o + 1 < n && (!sec || !key)) out[o + 1] = 0;
        r = o;
    }
    HeapFree(GetProcessHeap(), 0, buf);
    return r;
}

int rexu_osfile(int op, const char *s, const char *d, DWORD fl);        /* rexuni.c */
U BOOL WINAPI rexu_WritePrivateProfileStringW(LPCWSTR sec, LPCWSTR key, LPCWSTR val, LPCWSTR file)
{
    char s[256], k[256], v[2048], f[MAX_PATH];
    typedef BOOL (WINAPI *P)(LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR);
    P sh = (P)rexu_ini_shim(file, "WritePrivateProfileStringW");
    if (sh) return sh(sec, key, val, file);
    if (file && sec && key && val && !lstrcmpiA(wa6(sec, s, sizeof s), "rename")) {            /* WININIT.INI: Windows' own files stay (shimapi460.c) */
        int n = lstrlenA(wa6(file, f, sizeof f)); wa6(key, k, sizeof k); wa6(val, v, sizeof v);
        if (n >= 11 && !lstrcmpiA(f + n - 11, "WININIT.INI") && (lstrcmpiA(k, "NUL") ? rexu_osfile(2, v, k, 5) : rexu_osfile(3, v, NULL, 0)) > 0) return TRUE;
    }
    return WritePrivateProfileStringA(wa6(sec, s, sizeof s), wa6(key, k, sizeof k), wa6(val, v, sizeof v),
                                      rexsep_one(wa6(file, f, sizeof f)));
}

U DWORD WINAPI rexu_SearchPathW(LPCWSTR path, LPCWSTR file, LPCWSTR ext, DWORD n, LPWSTR out, LPWSTR *part)
{
    char p[2048], f[MAX_PATH], e[32], o[MAX_PATH]; LPSTR fp = NULL; DWORD r;
    r = SearchPathA(wa6(path, p, sizeof p), rexsep_one(wa6(file, f, sizeof f)), wa6(ext, e, sizeof e), MAX_PATH, o, &fp);
    /* the drivers of the media control interface are 16-bit here: MCICDA.DRV is Windows NT's MCICDA.DLL (CD Player of Windows 2000 asks for the file) */
    if (!r && !path && file && f[0] && lstrlenA(f) > 7) {
        char *q = f + lstrlenA(f) - 4; DWORD e2 = GetLastError();
        f[3] = 0; if (!lstrcmpiA(f, "mci") && !lstrcmpiA(q, ".dll")) { rexsep_one(wa6(file, f, sizeof f)); lstrcpyA(q, ".DRV"); r = SearchPathA(NULL, f, NULL, MAX_PATH, o, &fp); }
        if (!r) SetLastError(e2);
    }
    if (!r) return 0;
    if (r >= MAX_PATH || !out || n < r + 1) return r + 1;
    aw6(o, out, (int)n);
    if (part) {
        int k = lstrlenW(out);
        while (k > 0 && out[k - 1] != '\\' && out[k - 1] != '/') k--;
        *part = out + k;
    }
    return (DWORD)lstrlenW(out);
}

U HRSRC WINAPI rexu_FindResourceW(HMODULE m, LPCWSTR name, LPCWSTR type)
{
    char a[256], b[256]; HRSRC r;
    r = FindResourceA(m, rname(name, a, sizeof a), rname(type, b, sizeof b));
    if (!r && ((ULONG_PTR)name >> 16) == 0 && (ULONG_PTR)name >= 0x8000)      /* lowered by REXSETUP (rexpe_low_resids) */
        r = FindResourceA(m, (LPCSTR)((ULONG_PTR)name & 0x7FFF), rname(type, b, sizeof b));
    return r;
}
U HRSRC WINAPI rexu_FindResourceExW(HMODULE m, LPCWSTR type, LPCWSTR name, WORD lang)
{
    char a[256], b[256]; HRSRC r;
    r = FindResourceExA(m, rname(type, b, sizeof b), rname(name, a, sizeof a), lang);
    if (!r && ((ULONG_PTR)name >> 16) == 0 && (ULONG_PTR)name >= 0x8000)
        r = FindResourceExA(m, rname(type, b, sizeof b), (LPCSTR)((ULONG_PTR)name & 0x7FFF), lang);
    return r;
}

U BOOL WINAPI rexu_GetFileAttributesExW(LPCWSTR f, int lvl, LPVOID info)
{
    typedef BOOL (WINAPI *P)(LPCSTR, int, LPVOID);
    P g = (P)up6("KERNEL32.DLL", "GetFileAttributesExA");
    char a[MAX_PATH * 2];
    if (g) { BOOL r = g(rexsep_one(wa6(f, a, sizeof a)), lvl, info); if (!r) rexu_ftrace("GetFileAttributesExW", a, NULL); return r; }
    {   /* 95 RTM: FindFirstFile carries the same data */
        WIN32_FIND_DATAA fd; HANDLE h = FindFirstFileA(rexsep_one(wa6(f, a, sizeof a)), &fd);
        WIN32_FILE_ATTRIBUTE_DATA *d = (WIN32_FILE_ATTRIBUTE_DATA *)info;
        if (h == INVALID_HANDLE_VALUE) { rexu_ftrace("GetFileAttributesExW (FindFirstFile)", a, NULL); return FALSE; }
        FindClose(h);
        d->dwFileAttributes = fd.dwFileAttributes;
        d->ftCreationTime = fd.ftCreationTime; d->ftLastAccessTime = fd.ftLastAccessTime;
        d->ftLastWriteTime = fd.ftLastWriteTime;
        d->nFileSizeHigh = fd.nFileSizeHigh; d->nFileSizeLow = fd.nFileSizeLow;
        return TRUE;
    }
}

HANDLE WINAPI rexu_FindFirstFileW(LPCWSTR p, LPWIN32_FIND_DATAW fd);
U HANDLE WINAPI rexu_FindFirstFileExW(LPCWSTR p, int lvl, LPVOID fd, int op, LPVOID filt, DWORD fl)
{
    (void)lvl; (void)op; (void)filt; (void)fl;
    return rexu_FindFirstFileW(p, (LPWIN32_FIND_DATAW)fd);
}

U DWORD WINAPI rexu_QueryDosDeviceW(LPCWSTR dev, LPWSTR out, DWORD n)
{
    typedef DWORD (WINAPI *P)(LPCSTR, LPSTR, DWORD);
    HMODULE m = GetModuleHandleA("REXSHIM.DLL"); P q = m ? (P)GetProcAddress(m, "QueryDosDeviceA") : NULL;      /* (it knows the drives' devices) */
    char d[64], o[1024]; DWORD r, i, k = 0;
    if (!q) q = (P)up6("KERNEL32.DLL", "QueryDosDeviceA");
    if (!q) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return 0; }
    r = q(wa6(dev, d, sizeof d), o, sizeof o);
    if (!r) return 0;
    for (i = 0; i < r && k + 1 < n; i++) out[k++] = (WCHAR)(unsigned char)o[i];
    return k;
}

U int WINAPI rexu_GetDateFormatW(LCID lc, DWORD f, const SYSTEMTIME *t, LPCWSTR fmt, LPWSTR out, int n)
{
    char a[256], o[512]; int r;
    r = GetDateFormatA(lc, f, t, wa6(fmt, a, sizeof a), o, sizeof o);
    if (!r) return 0;
    if (!n) return MultiByteToWideChar(CP_ACP, 0, o, -1, NULL, 0);
    return MultiByteToWideChar(CP_ACP, 0, o, -1, out, n);
}
U int WINAPI rexu_GetTimeFormatW(LCID lc, DWORD f, const SYSTEMTIME *t, LPCWSTR fmt, LPWSTR out, int n)
{
    char a[256], o[512]; int r;
    r = GetTimeFormatA(lc, f, t, wa6(fmt, a, sizeof a), o, sizeof o);
    if (!r) return 0;
    if (!n) return MultiByteToWideChar(CP_ACP, 0, o, -1, NULL, 0);
    return MultiByteToWideChar(CP_ACP, 0, o, -1, out, n);
}

typedef BOOL (CALLBACK *RXU_LOCW)(LPWSTR);
static RXU_LOCW g_elw; static CRITICAL_SECTION g_elcs; static LONG g_elinit;
static BOOL CALLBACK elw_cb(LPSTR s) { WCHAR w[32]; aw6(s, w, 32); return g_elw(w); }
U BOOL WINAPI rexu_EnumSystemLocalesW(RXU_LOCW fn, DWORD f)
{
    BOOL r;
    if (!fn) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    rexl_cs_once(&g_elinit, &g_elcs);
    EnterCriticalSection(&g_elcs);
    g_elw = fn;
    r = EnumSystemLocalesA(elw_cb, f);
    LeaveCriticalSection(&g_elcs);
    return r;
}

U BOOL WINAPI rexu_WriteConsoleW(HANDLE h, const void *b, DWORD n, LPDWORD w, LPVOID r)
{
    char *a; int m; BOOL ok; DWORD done = 0;
    (void)r;
    a = (char *)HeapAlloc(GetProcessHeap(), 0, n * 2 + 2);
    if (!a) return FALSE;
    m = WideCharToMultiByte(GetConsoleOutputCP(), 0, (LPCWSTR)b, (int)n, a, (int)n * 2 + 1, NULL, NULL);
    ok = WriteConsoleA(h, a, (DWORD)m, &done, NULL);
    HeapFree(GetProcessHeap(), 0, a);
    if (w) *w = ok ? n : 0;
    return ok;
}
U BOOL WINAPI rexu_ReadConsoleW(HANDLE h, LPVOID b, DWORD n, LPDWORD got, LPVOID ctl)
{
    char a[1024]; DWORD r = 0; BOOL ok;
    (void)ctl;
    if (n > sizeof a) n = sizeof a;
    ok = ReadConsoleA(h, a, n, &r, NULL);
    if (ok) r = (DWORD)MultiByteToWideChar(GetConsoleCP(), 0, a, (int)r, (LPWSTR)b, (int)n);
    if (got) *got = ok ? r : 0;
    return ok;
}
U BOOL WINAPI rexu_ReadConsoleInputW(HANDLE h, PINPUT_RECORD b, DWORD n, LPDWORD got)
{
    DWORD i;
    BOOL ok = ReadConsoleInputA(h, b, n, got);
    if (ok && got)
        for (i = 0; i < *got; i++)
            if (b[i].EventType == KEY_EVENT) {
                char c = b[i].Event.KeyEvent.uChar.AsciiChar; WCHAR w = 0;
                if (c) MultiByteToWideChar(GetConsoleCP(), 0, &c, 1, &w, 1);
                b[i].Event.KeyEvent.uChar.UnicodeChar = w;
            }
    return ok;
}

U BOOL WINAPI rexu_FillConsoleOutputCharacterW(HANDLE h, WCHAR c, DWORD n, COORD at, LPDWORD done)
{
    char a[4] = { 0 }; BOOL d = FALSE;
    if (WideCharToMultiByte(GetConsoleOutputCP(), 0, &c, 1, a, sizeof a, "?", &d) != 1) a[0] = '?';
    return FillConsoleOutputCharacterA(h, a[0], n, at, done);
}
U BOOL WINAPI rexu_SetConsoleTitleW(LPCWSTR t)
{
    char a[1024];
    if (!t) return SetConsoleTitleA(NULL);
    WideCharToMultiByte(CP_ACP, 0, t, -1, a, sizeof a, NULL, NULL);
    a[sizeof a - 1] = 0;
    return SetConsoleTitleA(a);
}
U DWORD WINAPI rexu_GetConsoleTitleW(LPWSTR b, DWORD n)
{
    char a[1024]; DWORD k; int w;
    if (!b || !n) return 0;
    k = GetConsoleTitleA(a, sizeof a); b[0] = 0;
    if (!k) return 0;
    w = MultiByteToWideChar(CP_ACP, 0, a, -1, NULL, 0);
    if ((DWORD)w > n) { WCHAR t[1024]; MultiByteToWideChar(CP_ACP, 0, a, -1, t, 1024); memcpy(b, t, (n - 1) * sizeof(WCHAR)); b[n - 1] = 0; }
    else MultiByteToWideChar(CP_ACP, 0, a, -1, b, w);
    return (DWORD)(w - 1);
}
/* ---- rectangles of characters: each cell converted by itself ------------- */
static char narrow6(WCHAR w)
{
    char c[4]; BOOL d = FALSE;
    if (w >= 32 && w < 127) return (char)w;
    if (!w) return 0;
    return WideCharToMultiByte(GetConsoleOutputCP(), 0, &w, 1, c, sizeof c, "?", &d) == 1 ? c[0] : '?';
}
static WCHAR wide6(char c) { WCHAR w = 0; if (c >= 32 && c < 127) return (WCHAR)c; if (c) MultiByteToWideChar(GetConsoleOutputCP(), 0, &c, 1, &w, 1); return w; }
U BOOL WINAPI rexu_WriteConsoleOutputW(HANDLE h, const CHAR_INFO *b, COORD size, COORD at, PSMALL_RECT r)
{
    DWORD n = (DWORD)size.X * (DWORD)size.Y, i; CHAR_INFO *a; BOOL ok;
    if (size.X <= 0 || size.Y <= 0 || !b) return WriteConsoleOutputA(h, b, size, at, r);
    a = (CHAR_INFO *)HeapAlloc(GetProcessHeap(), 0, n * sizeof *a);
    if (!a) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
    for (i = 0; i < n; i++) { a[i].Attributes = b[i].Attributes; a[i].Char.UnicodeChar = 0; a[i].Char.AsciiChar = narrow6(b[i].Char.UnicodeChar); }
    ok = WriteConsoleOutputA(h, a, size, at, r);
    HeapFree(GetProcessHeap(), 0, a);
    return ok;
}
U BOOL WINAPI rexu_ReadConsoleOutputW(HANDLE h, PCHAR_INFO b, COORD size, COORD at, PSMALL_RECT r)
{   /* the cells outside of what was read stay the caller's */
    DWORD x, y; BOOL ok = ReadConsoleOutputA(h, b, size, at, r);
    if (ok && b && r && r->Right >= r->Left && r->Bottom >= r->Top)
        for (y = 0; y <= (DWORD)(r->Bottom - r->Top); y++) for (x = 0; x <= (DWORD)(r->Right - r->Left); x++)
            if ((DWORD)at.Y + y < (DWORD)size.Y && (DWORD)at.X + x < (DWORD)size.X) { CHAR_INFO *c = &b[((DWORD)at.Y + y) * (DWORD)size.X + (DWORD)at.X + x]; c->Char.UnicodeChar = wide6(c->Char.AsciiChar); }
    return ok;
}
U BOOL WINAPI rexu_WriteConsoleOutputCharacterW(HANDLE h, LPCWSTR s, DWORD n, COORD at, LPDWORD done)
{
    char *a = (char *)HeapAlloc(GetProcessHeap(), 0, n + 1); DWORD i; BOOL ok;
    if (!a) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
    for (i = 0; i < n; i++) a[i] = narrow6(s[i]);
    ok = WriteConsoleOutputCharacterA(h, a, n, at, done);
    HeapFree(GetProcessHeap(), 0, a);
    return ok;
}
U BOOL WINAPI rexu_ReadConsoleOutputCharacterW(HANDLE h, LPWSTR s, DWORD n, COORD at, LPDWORD got)
{
    char *a = (char *)HeapAlloc(GetProcessHeap(), 0, n + 1); DWORD i, k = 0; BOOL ok;
    if (!a) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
    ok = ReadConsoleOutputCharacterA(h, a, n, at, &k);
    for (i = 0; ok && i < k; i++) s[i] = wide6(a[i]);
    if (got) *got = k;
    HeapFree(GetProcessHeap(), 0, a);
    return ok;
}
U BOOL WINAPI rexu_ScrollConsoleScreenBufferW(HANDLE h, const SMALL_RECT *r, const SMALL_RECT *clip, COORD to, const CHAR_INFO *fill)
{
    CHAR_INFO c;
    if (fill) { c.Attributes = fill->Attributes; c.Char.UnicodeChar = 0; c.Char.AsciiChar = narrow6(fill->Char.UnicodeChar); }
    return ScrollConsoleScreenBufferA(h, r, clip, to, fill ? &c : NULL);
}
U BOOL WINAPI rexu_WriteConsoleInputW(HANDLE h, const INPUT_RECORD *b, DWORD n, LPDWORD done)
{   /* key events carry the character in the console code page */
    INPUT_RECORD *a; DWORD i; BOOL ok;
    if (!n) { if (done) *done = 0; return TRUE; }
    a = (INPUT_RECORD *)HeapAlloc(GetProcessHeap(), 0, n * sizeof *a);
    if (!a) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
    for (i = 0; i < n; i++) {
        a[i] = b[i];
        if (a[i].EventType == KEY_EVENT) {
            WCHAR w = b[i].Event.KeyEvent.uChar.UnicodeChar; char c[4] = { 0 };
            if (w && WideCharToMultiByte(GetConsoleCP(), 0, &w, 1, c, sizeof c, NULL, NULL) != 1) c[0] = '?';
            a[i].Event.KeyEvent.uChar.UnicodeChar = 0;
            a[i].Event.KeyEvent.uChar.AsciiChar = c[0];
        }
    }
    ok = WriteConsoleInputA(h, a, n, done);
    HeapFree(GetProcessHeap(), 0, a);
    return ok;
}

/* 9x can open named pipes of another machine but never create them: a local
 * pipe is REXSHIM's (shimapi30.c, made of sections and events).  These call
 * its ANSI functions; REXSHIM is loaded for it if the program did not bring
 * it in. */
static FARPROC shim6(const char *fn)
{
    HMODULE m = GetModuleHandleA("REXSHIM.DLL");
    if (!m) m = LoadLibraryA("REXSHIM.DLL");
    return m ? GetProcAddress(m, fn) : NULL;
}
U HANDLE WINAPI rexu_CreateNamedPipeW(LPCWSTR n, DWORD om, DWORD pm, DWORD mi, DWORD ob, DWORD ib, DWORD to,
                                      LPSECURITY_ATTRIBUTES sa)
{
    typedef HANDLE (WINAPI *P)(LPCSTR, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, LPSECURITY_ATTRIBUTES);
    char a[MAX_PATH * 2]; P f = (P)shim6("CreateNamedPipeA");
    if (!f) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return INVALID_HANDLE_VALUE; }
    return f(wa6(n, a, sizeof a), om, pm, mi, ob, ib, to, sa);
}
U BOOL WINAPI rexu_WaitNamedPipeW(LPCWSTR n, DWORD to)
{
    char a[MAX_PATH * 2];
    typedef BOOL (WINAPI *P)(LPCSTR, DWORD);
    P w = (P)shim6("WaitNamedPipeA");
    if (!w) w = (P)up6("KERNEL32.DLL", "WaitNamedPipeA");
    if (!w) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
    return w(wa6(n, a, sizeof a), to);
}
U BOOL WINAPI rexu_CallNamedPipeW(LPCWSTR n, LPVOID in, DWORD nin, LPVOID out, DWORD nout, LPDWORD got, DWORD to)
{
    char a[MAX_PATH * 2];
    typedef BOOL (WINAPI *P)(LPCSTR, LPVOID, DWORD, LPVOID, DWORD, LPDWORD, DWORD);
    P c = (P)shim6("CallNamedPipeA");
    if (!c) c = (P)up6("KERNEL32.DLL", "CallNamedPipeA");
    if (!c) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
    return c(wa6(n, a, sizeof a), in, nin, out, nout, got, to);
}

/* ---- user32 ------------------------------------------------------------- */
U HWND WINAPI rexu_FindWindowExW(HWND p, HWND after, LPCWSTR cls, LPCWSTR title)
{
    char c[256], t[512];
    if (p == (HWND)(LONG_PTR)-3) p = NULL;                /* HWND_MESSAGE: REXCORE makes such windows hidden ones of their own */
    return FindWindowExA(p, after, rname(cls, c, sizeof c), wa6(title, t, sizeof t));
}
U HANDLE WINAPI rexu_GetPropW(HWND h, LPCWSTR s) { char a[256]; return GetPropA(h, rname(s, a, sizeof a)); }
U BOOL WINAPI rexu_SetPropW(HWND h, LPCWSTR s, HANDLE d) { char a[256]; return SetPropA(h, rname(s, a, sizeof a), d); }
U HANDLE WINAPI rexu_RemovePropW(HWND h, LPCWSTR s) { char a[256]; return RemovePropA(h, rname(s, a, sizeof a)); }

U int WINAPI rexu_MessageBoxIndirectW(const MSGBOXPARAMSW *p)
{
    MSGBOXPARAMSA a; char t[2048], c[512], ic[256];
    if (!p) return 0;
    memcpy(&a, p, sizeof a);
    a.cbSize = sizeof a;
    a.lpszText = wa6(p->lpszText, t, sizeof t);
    a.lpszCaption = wa6(p->lpszCaption, c, sizeof c);
    a.lpszIcon = rname(p->lpszIcon, ic, sizeof ic);
    return MessageBoxIndirectA(&a);
}

/* ---- advapi32 ------------------------------------------------------------- */
U LONG WINAPI rexu_RegOpenKeyW(HKEY k, LPCWSTR s, PHKEY o) { char a[MAX_PATH * 2]; return RegOpenKeyA(k, wa6(s, a, sizeof a), o); }
U LONG WINAPI rexu_RegCreateKeyW(HKEY k, LPCWSTR s, PHKEY o) { char a[MAX_PATH * 2]; return RegCreateKeyA(k, wa6(s, a, sizeof a), o); }
U LONG WINAPI rexu_RegEnumKeyW(HKEY k, DWORD i, LPWSTR n, DWORD cch)
{
    char a[MAX_PATH]; LONG r = RegEnumKeyA(k, i, a, sizeof a);
    if (r == ERROR_SUCCESS) {
        if ((DWORD)MultiByteToWideChar(CP_ACP, 0, a, -1, NULL, 0) > cch) return ERROR_MORE_DATA;
        aw6(a, n, (int)cch);
    }
    return r;
}

U BOOL WINAPI rexu_CryptAcquireContextW(ULONG_PTR *h, LPCWSTR c, LPCWSTR p, DWORD t, DWORD f)
{
    typedef BOOL (WINAPI *P)(ULONG_PTR *, LPCSTR, LPCSTR, DWORD, DWORD);
    P a = (P)up6("ADVAPI32.DLL", "CryptAcquireContextA");
    char x[256], y[256];
    if (!a) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
    return a(h, wa6(c, x, sizeof x), wa6(p, y, sizeof y), t, f);
}
U BOOL WINAPI rexu_CryptSignHashW(ULONG_PTR h, DWORD k, LPCWSTR d, DWORD f, BYTE *s, DWORD *n)
{
    typedef BOOL (WINAPI *P)(ULONG_PTR, DWORD, LPCSTR, DWORD, BYTE *, DWORD *);
    P a = (P)up6("ADVAPI32.DLL", "CryptSignHashA");
    (void)d;
    if (!a) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
    return a(h, k, NULL, f, s, n);
}

/* event log: 9x has none; reports are accepted and dropped */
U HANDLE WINAPI rexu_RegisterEventSourceW(LPCWSTR srv, LPCWSTR src) { (void)srv; (void)src; return (HANDLE)(LONG_PTR)0x45564C47; }
U BOOL WINAPI rexu_ReportEventW(HANDLE h, WORD t, WORD c, DWORD id, PSID s, WORD n, DWORD d, LPCWSTR *str, LPVOID raw)
{ (void)h; (void)t; (void)c; (void)id; (void)s; (void)n; (void)d; (void)str; (void)raw; return TRUE; }

/* services: Windows 9x has no service control manager.  Opening the local
 * one for reading gives a handle to an empty service database - which is
 * what the machine has: there is no service to open or query (programs that
 * only look whether a service exists, Firefox for SysMain, get their answer).
 * Creating or changing services stays impossible.  A remote machine's
 * manager is not reachable this way either. */
#define NOSVC(ret) do { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return ret; } while (0)
static char g_scm9x;                      /* the handle is the address of this */
/* one service is there for a program that has RetroExtender's OLE32: "RpcSs", RetroExtender's own process (../shim/shimapi360.c) */
static SC_HANDLE g_rpc9x; int WINAPI rexu_lstrcmpiW(LPCWSTR a, LPCWSTR b);
static FARPROC svc_shim(const char *fn) { HMODULE m = GetModuleHandleA("REXSHIM.DLL"); return m ? GetProcAddress(m, fn) : NULL; }
U SC_HANDLE WINAPI rexu_OpenSCManagerW(LPCWSTR m, LPCWSTR d, DWORD a)
{
    (void)d;
    if (m && m[0]) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return NULL; }
    if (a & (SC_MANAGER_CREATE_SERVICE | SC_MANAGER_MODIFY_BOOT_CONFIG | SC_MANAGER_LOCK | WRITE_DAC | WRITE_OWNER)) {
        SetLastError(ERROR_ACCESS_DENIED); return NULL;
    }
    return (SC_HANDLE)&g_scm9x;
}
U BOOL WINAPI rexu_CloseServiceHandle(SC_HANDLE s)
{
    if (s == (SC_HANDLE)&g_scm9x || (s && s == g_rpc9x)) return TRUE;
    SetLastError(ERROR_INVALID_HANDLE);        /* there are no other service handles on 9x */
    return FALSE;
}
U SC_HANDLE WINAPI rexu_OpenServiceW(SC_HANDLE s, LPCWSTR n, DWORD a)
{
    (void)a;
    if (s != (SC_HANDLE)&g_scm9x) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    if (n && (n[0] | 32) == 'r' && !rexu_lstrcmpiW(n, L"RpcSs")) {
        typedef SC_HANDLE (WINAPI *P)(SC_HANDLE, LPCWSTR, DWORD); P f = (P)svc_shim("OpenServiceW"); SC_HANDLE h = f ? f(s, n, a) : NULL;
        if (h) return g_rpc9x = h;
    }
    SetLastError(n && n[0] ? ERROR_SERVICE_DOES_NOT_EXIST : ERROR_INVALID_NAME);
    return NULL;
}
U SC_HANDLE WINAPI rexu_CreateServiceW(SC_HANDLE s, LPCWSTR n, LPCWSTR dn, DWORD a, DWORD t, DWORD st, DWORD e,
                                       LPCWSTR bin, LPCWSTR g, LPDWORD tag, LPCWSTR dep, LPCWSTR u, LPCWSTR pw)
{ (void)s; (void)n; (void)dn; (void)a; (void)t; (void)st; (void)e; (void)bin; (void)g; (void)tag; (void)dep; (void)u; (void)pw; NOSVC(NULL); }
U BOOL WINAPI rexu_ChangeServiceConfigW(SC_HANDLE s, DWORD t, DWORD st, DWORD e, LPCWSTR bin, LPCWSTR g, LPDWORD tag,
                                        LPCWSTR dep, LPCWSTR u, LPCWSTR pw, LPCWSTR dn)
{ (void)s; (void)t; (void)st; (void)e; (void)bin; (void)g; (void)tag; (void)dep; (void)u; (void)pw; (void)dn; NOSVC(FALSE); }
U BOOL WINAPI rexu_QueryServiceConfigW(SC_HANDLE s, LPVOID c, DWORD n, LPDWORD need)
{ (void)s; (void)c; (void)n; if (need) *need = 0; NOSVC(FALSE); }
U BOOL WINAPI rexu_StartServiceW(SC_HANDLE s, DWORD n, LPCWSTR *a)
{
    typedef BOOL (WINAPI *P)(SC_HANDLE, DWORD, LPCWSTR *); P f = s && s == g_rpc9x ? (P)svc_shim("StartServiceW") : NULL;
    if (f) return f(s, n, a);
    NOSVC(FALSE);
}
U BOOL WINAPI rexu_StartServiceCtrlDispatcherW(const void *t) { (void)t; NOSVC(FALSE); }
U PVOID WINAPI rexu_RegisterServiceCtrlHandlerW(LPCWSTR n, PVOID f) { (void)n; (void)f; NOSVC(NULL); }
U BOOL WINAPI rexu_LogonUserW(LPCWSTR u, LPCWSTR d, LPCWSTR p, DWORD t, DWORD pr, PHANDLE h)
{ (void)u; (void)d; (void)p; (void)t; (void)pr; if (h) *h = NULL; NOSVC(FALSE); }
U BOOL WINAPI rexu_CreateProcessAsUserW(HANDLE tok, LPCWSTR app, LPWSTR cmd, LPSECURITY_ATTRIBUTES pa,
                                        LPSECURITY_ATTRIBUTES ta, BOOL inh, DWORD f, LPVOID env, LPCWSTR dir,
                                        LPSTARTUPINFOW si, LPPROCESS_INFORMATION pi)
{
    BOOL WINAPI rexu_CreateProcessW(LPCWSTR, LPWSTR, LPSECURITY_ATTRIBUTES, LPSECURITY_ATTRIBUTES, BOOL, DWORD,
                                    LPVOID, LPCWSTR, LPSTARTUPINFOW, LPPROCESS_INFORMATION);
    typedef BOOL (WINAPI *CP)(LPCWSTR, LPWSTR, LPSECURITY_ATTRIBUTES, LPSECURITY_ATTRIBUTES, BOOL, DWORD, LPVOID, LPCWSTR, LPSTARTUPINFOW, LPPROCESS_INFORMATION);
    HMODULE c = GetModuleHandleA("REXCORE.DLL"); CP w = c ? (CP)GetProcAddress(c, "CreateProcessW") : NULL;
    (void)tok;            /* one user on 9x: the token changes nothing */
    if (w) return w(app, cmd, pa, ta, inh, f, env, dir, si, pi);      /* prepares the program, knows the stand-ins for system tools; comes back below */
    return rexu_CreateProcessW(app, cmd, pa, ta, inh, f, env, dir, si, pi);
}
U DWORD WINAPI rexu_GetNamedSecurityInfoW(LPCWSTR n, int t, DWORD si, PSID *o, PSID *g, PACL *d, PACL *s, PVOID *sd)
{
    (void)n; (void)t; (void)si;
    if (o) *o = NULL; if (g) *g = NULL; if (d) *d = NULL; if (s) *s = NULL; if (sd) *sd = NULL;
    return ERROR_CALL_NOT_IMPLEMENTED;
}
U DWORD WINAPI rexu_SetNamedSecurityInfoW(LPWSTR n, int t, DWORD si, PSID o, PSID g, PACL d, PACL s)
{ (void)n; (void)t; (void)si; (void)o; (void)g; (void)d; (void)s; return ERROR_CALL_NOT_IMPLEMENTED; }
U DWORD WINAPI rexu_SetEntriesInAclW(ULONG n, PVOID e, PACL old, PACL *out)
{ (void)n; (void)e; (void)old; if (out) *out = NULL; return ERROR_CALL_NOT_IMPLEMENTED; }
U void WINAPI rexu_BuildTrusteeWithSidW(PVOID t, PSID s)
{
    /* TRUSTEE_W: pMultipleTrustee, MultipleTrusteeOperation, TrusteeForm, TrusteeType, ptstrName */
    if (!t) return;
    memset(t, 0, 20);
    ((DWORD *)t)[2] = 0;       /* TRUSTEE_IS_SID */
    ((PVOID *)t)[4] = s;
}
