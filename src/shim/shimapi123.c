/*
 * shimapi123.c - REXSHIM batch 123: RegSetValueEx counts the end of a string, on Windows NT 3.x
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Many programs give RegSetValueEx the length of a string without its closing
 * zero.  Windows NT 4.0 and later store one character more when the one
 * behind the data is a zero (Wine and ReactOS do the same), Windows 95 takes
 * the string to its end.  NT 3.1 (ADVAPI32 77f73da0) and NT 3.51 (77e33fb7)
 * store what they were told, and whoever reads the value back gets a string
 * without an end.  Measured: the set-up of the GTA 2 demo stores its film
 * player that way, and the game then looked for "dmavideo.dlle" on NT 3.1.
 */
#include <windows.h>
#include "rex.h"
int rexsh_cmpia(LPCSTR a, LPCSTR b);            /* shimhost.h */
#define lstrcmpiA(a, b) rexsh_cmpia(a, b)
#define REXAPI

static int text123(DWORD t) { return t == REG_SZ || t == REG_EXPAND_SZ || t == REG_MULTI_SZ; }

static int font123(const WCHAR *w, DWORD n, WCHAR *o);
/* the files to be exchanged at the next start: not Windows' own (shimapi460.c).  The value without them, to be freed; NULL: no such value */
DWORD rexsh_osf_pending(WCHAR *w, DWORD n);
static WCHAR *pend123(const WCHAR *w, DWORD *n) { WCHAR *o = (WCHAR *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (*n + 2) * sizeof(WCHAR)); if (o) { memcpy(o, w, *n * sizeof(WCHAR)); *n = rexsh_osf_pending(o, *n); } return o; }
static LONG put123(HKEY k, WCHAR *o, DWORD n)
{
    LONG r; if (n > 1) r = RegSetValueExW(k, L"PendingFileRenameOperations", 0, REG_MULTI_SZ, (const BYTE *)o, n * sizeof(WCHAR));
    else { r = RegDeleteValueW(k, L"PendingFileRenameOperations"); if (r == ERROR_FILE_NOT_FOUND) r = 0; }
    HeapFree(GetProcessHeap(), 0, o); return r;
}
REXAPI LONG WINAPI rex_RegSetValueExA(HKEY k, LPCSTR name, DWORD res, DWORD type, const BYTE *d, DWORD cb)
{
    WCHAR w[MAX_PATH], o[MAX_PATH], *m, *q; char a[MAX_PATH]; int n; DWORD c;
    if (type == REG_MULTI_SZ && d && cb > 1 && name && !lstrcmpiA(name, "PendingFileRenameOperations") && (n = MultiByteToWideChar(CP_ACP, 0, (const char *)d, (int)cb, NULL, 0)) > 0 &&
        (m = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (DWORD)n * sizeof(WCHAR))) != NULL) {
        MultiByteToWideChar(CP_ACP, 0, (const char *)d, (int)cb, m, n); c = (DWORD)n; q = pend123(m, &c); HeapFree(GetProcessHeap(), 0, m); if (q) return put123(k, q, c);
    }
    if (type == REG_SZ && d && cb > 9 && cb < MAX_PATH && d[1] == ':' && (n = MultiByteToWideChar(CP_ACP, 0, (const char *)d, (int)cb, w, MAX_PATH - 1)) > 0 && font123(w, (DWORD)n, o) &&
        WideCharToMultiByte(CP_ACP, 0, o, -1, a, MAX_PATH, NULL, NULL)) return RegSetValueExA(k, name, res, type, (const BYTE *)a, (DWORD)lstrlenA(a) + 1);
    if (text123(type) && d && cb && d[cb - 1] && !IsBadReadPtr(d + cb, 1) && !d[cb]) cb++;
    return RegSetValueExA(k, name, res, type, d, cb);
}
/* The system loads the fonts named in the registry when it starts, and knows
 * nothing of a Fonts folder that is really \\SYSTEM (shimapi90.c): it gets the
 * file's own path.  (Office 2007's 200 fonts were gone after a restart.) */
int rexsh_fonts_path(const WCHAR *in, WCHAR *out, int cap);
static int font123(const WCHAR *w, DWORD n, WCHAR *o)
{
    WCHAR t[MAX_PATH]; static const WCHAR *const x[] = { L".TTF", L".TTC", L".FON", L".FOT", L".OTF" }; int i, k;
    if (n < 10 || n >= MAX_PATH) return 0;
    memcpy(t, w, n * sizeof(WCHAR)); t[n] = 0; k = lstrlenW(t);
    if (k < 10 || t[1] != ':') return 0;
    for (i = 0; i < 5; i++) if (!lstrcmpiW(t + k - 4, x[i])) return rexsh_fonts_path(t, o, MAX_PATH);
    return 0;
}
REXAPI LONG WINAPI rex_RegSetValueExW(HKEY k, LPCWSTR name, DWORD res, DWORD type, const BYTE *d, DWORD cb)
{
    const WCHAR *w = (const WCHAR *)d; DWORD n = cb / sizeof(WCHAR); WCHAR o[MAX_PATH], *q;
    if (type == REG_MULTI_SZ && d && n > 1 && name && !lstrcmpiW(name, L"PendingFileRenameOperations")) { DWORD c = n; if ((q = pend123(w, &c)) != NULL) return put123(k, q, c); }
    if (type == REG_SZ && d && font123(w, n, o)) return RegSetValueExW(k, name, res, type, (const BYTE *)o, (DWORD)(lstrlenW(o) + 1) * sizeof(WCHAR));
    if (text123(type) && d && n && !(cb & 1) && w[n - 1] && !IsBadReadPtr(w + n, sizeof(WCHAR)) && !w[n]) cb += sizeof(WCHAR);
    return RegSetValueExW(k, name, res, type, d, cb);
}

/* (rexh_regset() in rexhost.h is the same test at install time) */
int rexsh_regset_override(const char *name)
{
    DWORD v = GetVersion();
    if (name[0] != 'R' || name[3] != 'S' || (v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3) return 0;
    return !rexl_ncmp(name, "RegSetValueExA") || !rexl_ncmp(name, "RegSetValueExW");
}
