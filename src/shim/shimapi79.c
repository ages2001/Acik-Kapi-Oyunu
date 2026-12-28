/*
 * shimapi79.c - RetroExtender shim, batch 79: the rest of SHLWAPI's string,
 *               path, registry, URL and colour helpers
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Where the system has no SHLWAPI.DLL (Windows NT 3.x, Windows 95 without
 * Internet Explorer 4) REX points the whole DLL at REXSHIM (rexdlls.h).
 * Process Explorer (StrCmpIW, PathIsUNCServerW, ColorHLSToRGB ...),
 * Everything (SHRegGetUSValueW) and SumatraPDF (SHGetValueW, UrlEscapeW,
 * StrRStrIW ...) needed more of it than earlier batches gave; this batch
 * adds the commonly used remainder, written after the documented behaviour
 * (MSDN) - case-insensitive comparisons as CompareString with
 * NORM_IGNORECASE, like SHLWAPI's own.
 *
 * Windows 9x has stubs for most W functions of KERNEL32/USER32/ADVAPI32,
 * so the W forms here use no system W function but lstrlenW, and go
 * through the A registry functions there.
 */
#define REXAPI
#include <windows.h>
#include <string.h>
#include <stdarg.h>
#include "rex.h"
#include "shimhost.h"

#define S_FALSE_ ((HRESULT)1L)
#define E_INVALIDARG_ ((HRESULT)0x80070057L)
#define E_POINTER_ ((HRESULT)0x80004003L)
#define E_NOTIMPL_ ((HRESULT)0x80004001L)
#define E_OUTOFMEM_ ((HRESULT)0x8007000EL)

REXAPI int WINAPI rex_CompareStringW(LCID, DWORD, LPCWSTR, int, LPCWSTR, int);   /* shimapi73.c */
REXAPI int WINAPI rex_CompareStringA(LCID, DWORD, LPCSTR, int, LPCSTR, int);       /* shimapi12.c */
/* lstrcpynA: not in NT 3.1's kernel32 */
static char *cpyna79(char *d, const char *s, int n)
{
    int i;
    if (n <= 0) return d;
    for (i = 0; i < n - 1 && s && s[i]; i++) d[i] = s[i];
    d[i] = 0;
    return d;
}
REXAPI DWORD WINAPI rex_SHCopyKeyA(HKEY, LPCSTR, HKEY, DWORD);   /* shimapi47.c */

static int is9x79(void) { return (GetVersion() & 0x80000000UL) != 0; }

/* ---- characters ----------------------------------------------------------- */

static WCHAR low79(WCHAR c)
{
    if (c < 0x80) return (c >= 'A' && c <= 'Z') ? (WCHAR)(c + 32) : c;
    if (!is9x79()) { WCHAR b[2]; b[0] = c; b[1] = 0; CharLowerBuffW(b, 1); return b[0]; }
    {
        char a[4]; BOOL bad = FALSE; WCHAR w = c;
        if (WideCharToMultiByte(CP_ACP, 0, &c, 1, a, sizeof a, NULL, &bad) == 1 && !bad) {
            a[1] = 0; CharLowerA(a);
            MultiByteToWideChar(CP_ACP, 0, a, 1, &w, 1);
        }
        return w;
    }
}

static int wlen79(const WCHAR *s) { int n = 0; if (s) while (s[n]) n++; return n; }

/* compare n characters (n < 0: to the end), case blind or not: <0, 0, >0 */
static int cmp79(const WCHAR *a, const WCHAR *b, int n, int ci)
{
    int la = wlen79(a), lb = wlen79(b), r;
    if (n >= 0) { if (la > n) la = n; if (lb > n) lb = n; }
    if (!is9x79()) {
        r = rex_CompareStringW(LOCALE_USER_DEFAULT, ci ? NORM_IGNORECASE : 0, a, la, b, lb);
        if (r) return r - 2;
    }
    for (r = 0; r < la && r < lb; r++) {
        WCHAR x = ci ? low79(a[r]) : a[r], y = ci ? low79(b[r]) : b[r];
        if (x != y) return x < y ? -1 : 1;
    }
    return la == lb ? 0 : (la < lb ? -1 : 1);
}

static int cmpa79(const char *a, const char *b, int n, int ci)
{
    int la = lstrlenA(a), lb = lstrlenA(b), r;
    if (n >= 0) { if (la > n) la = n; if (lb > n) lb = n; }
    r = rex_CompareStringA(LOCALE_USER_DEFAULT, ci ? NORM_IGNORECASE : 0, a, la, b, lb);
    return r ? r - 2 : 0;
}

/* ---- Str* ---------------------------------------------------------------- */

REXAPI int WINAPI rex_StrCmpW(LPCWSTR a, LPCWSTR b)              { return cmp79(a, b, -1, 0); }
REXAPI int WINAPI rex_StrCmpIW(LPCWSTR a, LPCWSTR b)             { return cmp79(a, b, -1, 1); }
REXAPI int WINAPI rex_StrCmpNW(LPCWSTR a, LPCWSTR b, int n)      { return cmp79(a, b, n, 0); }
REXAPI int WINAPI rex_StrCmpNIW(LPCWSTR a, LPCWSTR b, int n)     { return cmp79(a, b, n, 1); }
REXAPI int WINAPI rex_StrCmpIA(LPCSTR a, LPCSTR b)               { return cmpa79(a, b, -1, 1); }
REXAPI int WINAPI rex_StrCmpNA(LPCSTR a, LPCSTR b, int n)        { return cmpa79(a, b, n, 0); }
REXAPI int WINAPI rex_StrCmpNIA(LPCSTR a, LPCSTR b, int n)       { return cmpa79(a, b, n, 1); }

REXAPI LPWSTR WINAPI rex_StrChrW(LPCWSTR s, WCHAR c)
{
    if (!s) return NULL;
    for (; *s; s++) if (*s == c) return (LPWSTR)s;
    return NULL;
}
REXAPI LPWSTR WINAPI rex_StrChrIW(LPCWSTR s, WCHAR c)
{
    WCHAR l = low79(c);
    if (!s) return NULL;
    for (; *s; s++) if (low79(*s) == l) return (LPWSTR)s;
    return NULL;
}
REXAPI LPSTR WINAPI rex_StrChrA(LPCSTR s, WORD c)
{
    if (!s) return NULL;
    while (*s) {
        WORD ch = (WORD)(BYTE)*s;
        if (IsDBCSLeadByte((BYTE)*s) && s[1]) ch = (WORD)(((BYTE)s[0] << 8) | (BYTE)s[1]);
        if (ch == c) return (LPSTR)s;
        s = CharNextA(s);
    }
    return NULL;
}
REXAPI LPSTR WINAPI rex_StrChrIA(LPCSTR s, WORD c)
{
    char x[2], y[2];
    if (!s) return NULL;
    x[0] = (char)c; x[1] = 0; CharLowerA(x);
    for (; *s; s = CharNextA(s)) { y[0] = *s; y[1] = 0; CharLowerA(y); if (y[0] == x[0] && !IsDBCSLeadByte((BYTE)*s)) return (LPSTR)s; }
    return NULL;
}
REXAPI LPWSTR WINAPI rex_StrRChrW(LPCWSTR s, LPCWSTR end, WCHAR c)
{
    LPCWSTR r = NULL;
    if (!s) return NULL;
    if (!end) end = s + wlen79(s);
    for (; s < end; s++) if (*s == c) r = s;
    return (LPWSTR)r;
}
REXAPI LPSTR WINAPI rex_StrRChrA(LPCSTR s, LPCSTR end, WORD c)
{
    LPCSTR r = NULL;
    if (!s) return NULL;
    if (!end) end = s + lstrlenA(s);
    for (; s < end; s = CharNextA(s)) if ((BYTE)*s == (c & 0xFF) && !(c >> 8)) r = s;
    return (LPSTR)r;
}
REXAPI LPWSTR WINAPI rex_StrRStrIW(LPCWSTR s, LPCWSTR end, LPCWSTR f)
{
    int n; LPCWSTR p, r = NULL;
    if (!s || !f || !*f) return NULL;
    n = wlen79(f);
    if (!end) end = s + wlen79(s);
    for (p = s; p + n <= end; p++) if (!cmp79(p, f, n, 1)) r = p;
    return (LPWSTR)r;
}
REXAPI LPSTR WINAPI rex_StrRStrIA(LPCSTR s, LPCSTR end, LPCSTR f)
{
    int n; LPCSTR p, r = NULL;
    if (!s || !f || !*f) return NULL;
    n = lstrlenA(f);
    if (!end) end = s + lstrlenA(s);
    for (p = s; p + n <= end; p = CharNextA(p)) if (!cmpa79(p, f, n, 1)) r = p;
    return (LPSTR)r;
}
REXAPI LPWSTR WINAPI rex_StrCpyW(LPWSTR d, LPCWSTR s)
{
    int i = 0;
    if (!d || !s) return d;
    do d[i] = s[i]; while (s[i++]);
    return d;
}
REXAPI LPWSTR WINAPI rex_StrCpyNW(LPWSTR d, LPCWSTR s, int n)
{
    int i;
    if (!d || n <= 0) return d;
    for (i = 0; i < n - 1 && s && s[i]; i++) d[i] = s[i];
    d[i] = 0;
    return d;
}
REXAPI LPWSTR WINAPI rex_StrCatW(LPWSTR d, LPCWSTR s) { if (d) rex_StrCpyW(d + wlen79(d), s); return d; }
REXAPI LPWSTR WINAPI rex_StrCatBuffW(LPWSTR d, LPCWSTR s, int cap)
{
    int l = wlen79(d);
    if (d && l < cap) rex_StrCpyNW(d + l, s, cap - l);
    return d;
}
REXAPI LPSTR WINAPI rex_StrCatBuffA(LPSTR d, LPCSTR s, int cap)
{
    int l = d ? lstrlenA(d) : 0;
    if (d && l < cap) cpyna79(d + l, s, cap - l);
    return d;
}
REXAPI LPWSTR WINAPI rex_StrDupW(LPCWSTR s)
{
    int n = wlen79(s) + 1; LPWSTR d = (LPWSTR)LocalAlloc(LMEM_FIXED, n * sizeof(WCHAR));
    if (d) { if (s) memcpy(d, s, n * sizeof(WCHAR)); else d[0] = 0; }
    return d;
}
REXAPI LPSTR WINAPI rex_StrDupA(LPCSTR s)
{
    int n = (s ? lstrlenA(s) : 0) + 1; LPSTR d = (LPSTR)LocalAlloc(LMEM_FIXED, n);
    if (d) { if (s) memcpy(d, s, n); else d[0] = 0; }
    return d;
}
REXAPI int WINAPI rex_StrSpnW(LPCWSTR s, LPCWSTR set)
{
    int i = 0;
    if (!s || !set) return 0;
    while (s[i] && rex_StrChrW(set, s[i])) i++;
    return i;
}
REXAPI int WINAPI rex_StrCSpnW(LPCWSTR s, LPCWSTR set)
{
    int i = 0;
    if (!s || !set) return 0;
    while (s[i] && !rex_StrChrW(set, s[i])) i++;
    return i;
}
REXAPI int WINAPI rex_StrCSpnIW(LPCWSTR s, LPCWSTR set)
{
    int i = 0;
    if (!s || !set) return 0;
    while (s[i] && !rex_StrChrIW(set, s[i])) i++;
    return i;
}
REXAPI LPWSTR WINAPI rex_StrPBrkW(LPCWSTR s, LPCWSTR set)
{
    if (!s || !set) return NULL;
    for (; *s; s++) if (rex_StrChrW(set, *s)) return (LPWSTR)s;
    return NULL;
}
REXAPI BOOL WINAPI rex_StrTrimW(LPWSTR s, LPCWSTR trim)
{
    int a = 0, n, b;
    if (!s || !trim) return FALSE;
    n = wlen79(s);
    while (a < n && rex_StrChrW(trim, s[a])) a++;
    b = n;
    while (b > a && rex_StrChrW(trim, s[b - 1])) b--;
    if (a == 0 && b == n) return FALSE;
    memmove(s, s + a, (b - a) * sizeof(WCHAR)); s[b - a] = 0;
    return TRUE;
}
REXAPI BOOL WINAPI rex_StrTrimA(LPSTR s, LPCSTR trim)
{
    int a = 0, n, b;
    if (!s || !trim) return FALSE;
    n = lstrlenA(s);
    while (a < n && strchr(trim, s[a])) a++;
    b = n;
    while (b > a && strchr(trim, s[b - 1])) b--;
    if (a == 0 && b == n) return FALSE;
    memmove(s, s + a, b - a); s[b - a] = 0;
    return TRUE;
}

#define STIF_SUPPORT_HEX 1
static BOOL toint79(const WCHAR *s, DWORD fl, int *out)
{
    int neg = 0; unsigned v = 0; int any = 0;
    if (!s || !out) return FALSE;
    while (*s == ' ' || *s == '\t' || *s == '\n') s++;
    if (*s == '-') { neg = 1; s++; } else if (*s == '+') s++;
    if ((fl & STIF_SUPPORT_HEX) && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        s += 2;
        for (;; s++) {
            int d = (*s >= '0' && *s <= '9') ? *s - '0' : (*s >= 'a' && *s <= 'f') ? *s - 'a' + 10 : (*s >= 'A' && *s <= 'F') ? *s - 'A' + 10 : -1;
            if (d < 0) break;
            v = v * 16 + (unsigned)d; any = 1;
        }
    } else for (; *s >= '0' && *s <= '9'; s++) { v = v * 10 + (unsigned)(*s - '0'); any = 1; }
    if (!any) return FALSE;
    *out = neg ? -(int)v : (int)v;
    return TRUE;
}
REXAPI BOOL WINAPI rex_StrToIntExW(LPCWSTR s, DWORD fl, int *out) { return toint79(s, fl, out); }
REXAPI BOOL WINAPI rex_StrToIntExA(LPCSTR s, DWORD fl, int *out)
{
    WCHAR w[64]; int i;
    if (!s) return FALSE;
    for (i = 0; i < 63 && s[i]; i++) w[i] = (WCHAR)(BYTE)s[i];
    w[i] = 0;
    return toint79(w, fl, out);
}

/* "123 bytes", "1.17 KB", "2.40 MB" ... as StrFormatByteSize (3 digits) */
static void bytes79(ULONGLONG n, char *out, int cap, int kb)
{
    static const char *const u[] = { "KB", "MB", "GB", "TB", "PB", "EB" };
    char b[48]; int i = 0; ULONGLONG whole, frac, div = 1024;
    if (kb) {
        ULONGLONG k = (n + 1023) / 1024; char t[32]; int l = 0, j, c = 0, o = 0;
        do { t[l++] = (char)('0' + (int)(k % 10)); k /= 10; } while (k);
        for (j = l - 1; j >= 0; j--) { b[o++] = t[j]; if (j && (j % 3) == 0) b[o++] = ','; (void)c; }
        b[o] = 0; lstrcatA(b, " KB");
        cpyna79(out, b, cap); return;
    }
    if (n < 1024) { wsprintfA(b, "%u bytes", (unsigned)n); cpyna79(out, b, cap); return; }
    while (i < 5 && n >= div * 1024) { div *= 1024; i++; }
    whole = n / div; frac = (n % div) * 1000 / div;
    if (whole >= 100) wsprintfA(b, "%u %s", (unsigned)whole, u[i]);
    else if (whole >= 10) wsprintfA(b, "%u.%u %s", (unsigned)whole, (unsigned)(frac / 100), u[i]);
    else wsprintfA(b, "%u.%02u %s", (unsigned)whole, (unsigned)(frac / 10), u[i]);
    cpyna79(out, b, cap);
}
REXAPI LPSTR WINAPI rex_StrFormatByteSize64A(LONGLONG n, LPSTR out, UINT cap) { if (out && cap) bytes79((ULONGLONG)n, out, (int)cap, 0); return out; }
REXAPI LPSTR WINAPI rex_StrFormatByteSizeA(DWORD n, LPSTR out, UINT cap) { if (out && cap) bytes79(n, out, (int)cap, 0); return out; }
REXAPI LPWSTR WINAPI rex_StrFormatByteSizeW(LONGLONG n, LPWSTR out, UINT cap)
{
    char a[64];
    if (!out || !cap) return out;
    bytes79((ULONGLONG)n, a, sizeof a, 0);
    MultiByteToWideChar(CP_ACP, 0, a, -1, out, (int)cap); out[cap - 1] = 0;
    return out;
}
REXAPI LPWSTR WINAPI rex_StrFormatKBSizeW(LONGLONG n, LPWSTR out, UINT cap)
{
    char a[64];
    if (!out || !cap) return out;
    bytes79((ULONGLONG)n, a, sizeof a, 1);
    MultiByteToWideChar(CP_ACP, 0, a, -1, out, (int)cap); out[cap - 1] = 0;
    return out;
}

REXAPI int WINAPI rex_wvnsprintfA(LPSTR d, int cap, LPCSTR f, va_list ap)
{
    char b[1025]; int n;
    if (!d || cap <= 0) return -1;
    n = wvsprintfA(b, f, ap);
    cpyna79(d, b, cap);
    return n < cap ? n : -1;
}
REXAPI int WINAPI rex_wvnsprintfW(LPWSTR d, int cap, LPCWSTR f, va_list ap)
{
    WCHAR b[1025]; int n;
    if (!d || cap <= 0) return -1;
    if (is9x79()) {        /* wvsprintfW is a stub there: through the A form */
        char fa[1025], ba[1025];
        WideCharToMultiByte(CP_ACP, 0, f, -1, fa, sizeof fa, NULL, NULL); fa[1024] = 0;
        n = wvsprintfA(ba, fa, ap);
        MultiByteToWideChar(CP_ACP, 0, ba, -1, b, 1025); b[1024] = 0;
    } else n = wvsprintfW(b, f, ap);
    rex_StrCpyNW(d, b, cap);
    return n < cap ? n : -1;
}
REXAPI int __cdecl rex_wnsprintfA(LPSTR d, int cap, LPCSTR f, ...)
{ va_list ap; int n; va_start(ap, f); n = rex_wvnsprintfA(d, cap, f, ap); va_end(ap); return n; }
REXAPI int __cdecl rex_wnsprintfW(LPWSTR d, int cap, LPCWSTR f, ...)
{ va_list ap; int n; va_start(ap, f); n = rex_wvnsprintfW(d, cap, f, ap); va_end(ap); return n; }

/* ---- Path* ---------------------------------------------------------------- */

REXAPI LPSTR WINAPI rex_PathFindFileNameA(LPCSTR p)
{
    LPCSTR r = p;
    if (!p) return NULL;
    for (; *p; p = CharNextA(p))
        if ((*p == '\\' || *p == '/' || *p == ':') && p[1] && p[1] != '\\' && p[1] != '/') r = p + 1;
    return (LPSTR)r;
}
REXAPI BOOL WINAPI rex_PathIsUNCServerW(LPCWSTR p)
{
    if (!p || p[0] != '\\' || p[1] != '\\') return FALSE;
    return !rex_StrChrW(p + 2, '\\');
}
REXAPI BOOL WINAPI rex_PathIsUNCServerA(LPCSTR p)
{
    if (!p || p[0] != '\\' || p[1] != '\\') return FALSE;
    return !strchr(p + 2, '\\');
}
REXAPI BOOL WINAPI rex_PathIsUNCServerShareA(LPCSTR p)
{
    const char *s;
    if (!p || p[0] != '\\' || p[1] != '\\') return FALSE;
    s = strchr(p + 2, '\\');
    return s && s[1] && !strchr(s + 1, '\\');
}
REXAPI BOOL WINAPI rex_PathIsNetworkPathW(LPCWSTR p)
{
    WCHAR r[4]; char ra[4];
    if (!p) return FALSE;
    if (p[0] == '\\' && p[1] == '\\') return TRUE;
    if (!p[0] || p[1] != ':') return FALSE;
    ra[0] = (char)p[0]; ra[1] = ':'; ra[2] = '\\'; ra[3] = 0; (void)r;
    return GetDriveTypeA(ra) == DRIVE_REMOTE;
}
REXAPI BOOL WINAPI rex_PathIsNetworkPathA(LPCSTR p)
{
    char ra[4];
    if (!p) return FALSE;
    if (p[0] == '\\' && p[1] == '\\') return TRUE;
    if (!p[0] || p[1] != ':') return FALSE;
    ra[0] = p[0]; ra[1] = ':'; ra[2] = '\\'; ra[3] = 0;
    return GetDriveTypeA(ra) == DRIVE_REMOTE;
}
REXAPI BOOL WINAPI rex_PathIsFileSpecW(LPCWSTR p)
{
    if (!p) return FALSE;
    for (; *p; p++) if (*p == '\\' || *p == ':') return FALSE;
    return TRUE;
}
REXAPI BOOL WINAPI rex_PathIsFileSpecA(LPCSTR p)
{
    if (!p) return FALSE;
    for (; *p; p = CharNextA(p)) if (*p == '\\' || *p == ':') return FALSE;
    return TRUE;
}
REXAPI BOOL WINAPI rex_PathIsURLW(LPCWSTR p)
{
    int i;
    if (!p) return FALSE;
    for (i = 0; p[i] && p[i] != ':'; i++)
        if (!((p[i] >= 'a' && p[i] <= 'z') || (p[i] >= 'A' && p[i] <= 'Z') || (i && ((p[i] >= '0' && p[i] <= '9') || p[i] == '+' || p[i] == '-' || p[i] == '.')))) return FALSE;
    return p[i] == ':' && i > 1;     /* "c:" is a drive, not a scheme */
}
REXAPI BOOL WINAPI rex_PathIsURLA(LPCSTR p)
{
    WCHAR w[64]; int i;
    if (!p) return FALSE;
    for (i = 0; i < 63 && p[i]; i++) w[i] = (WCHAR)(BYTE)p[i];
    w[i] = 0;
    return rex_PathIsURLW(w);
}
REXAPI BOOL WINAPI rex_PathIsPrefixW(LPCWSTR pre, LPCWSTR p)
{
    int n = wlen79(pre);
    if (!pre || !p || !n || cmp79(pre, p, n, 1)) return FALSE;
    return !p[n] || p[n] == '\\' || pre[n - 1] == '\\';
}
REXAPI BOOL WINAPI rex_PathIsSameRootW(LPCWSTR a, LPCWSTR b)
{
    int i = 0;
    if (!a || !b) return FALSE;
    if (a[0] && a[1] == ':') return b[0] && b[1] == ':' && low79(a[0]) == low79(b[0]);
    if (a[0] == '\\' && a[1] == '\\') {      /* \\server\share */
        int sl = 0;
        for (i = 2; a[i]; i++) { if (a[i] == '\\' && ++sl == 2) break; }
        return !cmp79(a, b, i, 1) && (!b[i] || b[i] == '\\');
    }
    return FALSE;
}
REXAPI LPWSTR WINAPI rex_PathGetArgsW(LPCWSTR p)
{
    int q = 0;
    if (!p) return NULL;
    for (; *p; p++) {
        if (*p == '"') q = !q;
        else if (*p == ' ' && !q) return (LPWSTR)(p + 1);
    }
    return (LPWSTR)p;
}
REXAPI LPSTR WINAPI rex_PathGetArgsA(LPCSTR p)
{
    int q = 0;
    if (!p) return NULL;
    for (; *p; p = CharNextA(p)) {
        if (*p == '"') q = !q;
        else if (*p == ' ' && !q) return (LPSTR)(p + 1);
    }
    return (LPSTR)p;
}
REXAPI void WINAPI rex_PathRemoveArgsW(LPWSTR p)
{
    LPWSTR a = rex_PathGetArgsW(p);
    if (!a) return;
    if (*a) a[-1] = 0;
    else { int n = wlen79(p); if (n && p[n - 1] == ' ') p[n - 1] = 0; }
}
REXAPI void WINAPI rex_PathRemoveArgsA(LPSTR p)
{
    LPSTR a = rex_PathGetArgsA(p);
    if (!a) return;
    if (*a) a[-1] = 0;
    else { int n = lstrlenA(p); if (n && p[n - 1] == ' ') p[n - 1] = 0; }
}
REXAPI void WINAPI rex_PathRemoveBlanksW(LPWSTR p) { if (p) rex_StrTrimW(p, L" "); }
REXAPI void WINAPI rex_PathRemoveBlanksA(LPSTR p)  { if (p) rex_StrTrimA(p, " "); }

REXAPI BOOL WINAPI rex_PathAppendA(LPSTR p, LPCSTR more)
{
    int n;
    if (!p || !more) return FALSE;
    while (*more == '\\') more++;
    n = lstrlenA(p);
    if (n && p[n - 1] != '\\' && *more) { if (n + 1 >= MAX_PATH) return FALSE; p[n++] = '\\'; p[n] = 0; }
    if (n + lstrlenA(more) >= MAX_PATH) return FALSE;
    lstrcpyA(p + n, more);
    return TRUE;
}
REXAPI BOOL WINAPI rex_PathCanonicalizeA(LPSTR out, LPCSTR in)
{
    char b[MAX_PATH]; int o = 0; const char *s = in;
    if (!out || !in) return FALSE;
    if (lstrlenA(in) >= MAX_PATH) return FALSE;
    while (*s) {
        if (s[0] == '.' && (s[1] == '\\' || !s[1]) && (s == in || s[-1] == '\\')) { s += s[1] ? 2 : 1; continue; }
        if (s[0] == '.' && s[1] == '.' && (s[2] == '\\' || !s[2]) && (s == in || s[-1] == '\\')) {
            if (o > 0 && b[o - 1] == '\\') o--;
            while (o > 0 && b[o - 1] != '\\' && b[o - 1] != ':') o--;
            if (o > 0 && b[o - 1] == ':') { b[o++] = '\\'; }
            s += s[2] ? 3 : 2; continue;
        }
        b[o++] = *s++;
    }
    b[o] = 0;
    if (o == 2 && b[1] == ':') { b[2] = '\\'; b[3] = 0; }
    if (!b[0]) { b[0] = '\\'; b[1] = 0; }
    lstrcpyA(out, b);
    return TRUE;
}
REXAPI void WINAPI rex_PathStripPathA(LPSTR p)
{
    LPSTR f = rex_PathFindFileNameA(p);
    if (f && f != p) memmove(p, f, lstrlenA(f) + 1);
}
REXAPI void WINAPI rex_PathQuoteSpacesA(LPSTR p)
{
    int n;
    if (!p || !strchr(p, ' ')) return;
    n = lstrlenA(p);
    if (n + 3 > MAX_PATH) return;
    memmove(p + 1, p, n + 1); p[0] = '"'; p[n + 1] = '"'; p[n + 2] = 0;
}
REXAPI void WINAPI rex_PathUnquoteSpacesA(LPSTR p)
{
    int n;
    if (!p || p[0] != '"') return;
    n = lstrlenA(p);
    if (n < 2 || p[n - 1] != '"') return;
    p[n - 1] = 0; memmove(p, p + 1, n - 1);
}
REXAPI void WINAPI rex_PathMakePrettyW(LPWSTR p) { (void)p; }   /* Windows 2000+ leave the case as it is */

/* shorten with "..." in the middle so that it fits cch characters */
REXAPI BOOL WINAPI rex_PathCompactPathExW(LPWSTR out, LPCWSTR in, UINT cch, DWORD fl)
{
    int n = wlen79(in), f; LPCWSTR file;
    (void)fl;
    if (!out || !in || !cch) return FALSE;
    if ((UINT)n < cch) { rex_StrCpyW(out, in); return TRUE; }
    file = in + n; while (file > in && file[-1] != '\\') file--;
    f = wlen79(file);
    if ((UINT)f + 4 >= cch) {                 /* only the end of the file name */
        if (cch < 4) { rex_StrCpyNW(out, in, (int)cch); return TRUE; }
        out[0] = out[1] = out[2] = '.';
        rex_StrCpyNW(out + 3, file + f - (cch - 4), (int)cch - 3);
        return TRUE;
    }
    {
        int keep = (int)cch - 1 - 4 - f;      /* head + "...\" + file */
        memcpy(out, in, keep * sizeof(WCHAR));
        out[keep] = out[keep + 1] = out[keep + 2] = '.'; out[keep + 3] = '\\';
        rex_StrCpyW(out + keep + 4, file);
    }
    return TRUE;
}
REXAPI BOOL WINAPI rex_PathCompactPathExA(LPSTR out, LPCSTR in, UINT cch, DWORD fl)
{
    WCHAR wi[MAX_PATH], wo[MAX_PATH];
    if (!out || !in || !cch) return FALSE;
    MultiByteToWideChar(CP_ACP, 0, in, -1, wi, MAX_PATH); wi[MAX_PATH - 1] = 0;
    if (!rex_PathCompactPathExW(wo, wi, cch < MAX_PATH ? cch : MAX_PATH, fl)) return FALSE;
    WideCharToMultiByte(CP_ACP, 0, wo, -1, out, (int)cch, NULL, NULL); out[cch - 1] = 0;
    return TRUE;
}

/* the relative path from one folder (or file) to another: ".\\x", "..\\..\\y" */
REXAPI BOOL WINAPI rex_PathRelativePathToW(LPWSTR out, LPCWSTR from, DWORD afrom, LPCWSTR to, DWORD ato)
{
    WCHAR f[MAX_PATH]; int i, common = 0, n, up = 0, fl;
    (void)ato;
    if (!out || !from || !to) return FALSE;
    out[0] = 0;
    if (!rex_PathIsSameRootW(from, to)) return FALSE;
    rex_StrCpyNW(f, from, MAX_PATH);
    fl = wlen79(f);
    if (!(afrom & FILE_ATTRIBUTE_DIRECTORY)) { while (fl && f[fl - 1] != '\\') fl--; if (fl) f[--fl] = 0; }
    while (fl && f[fl - 1] == '\\') f[--fl] = 0;
    /* the longest common prefix that ends at a component boundary of both */
    for (i = 0; f[i] && to[i] && low79(f[i]) == low79(to[i]); i++)
        if (f[i] == '\\') common = i;
    if (!f[i] && (!to[i] || to[i] == '\\')) common = i;
    else if (f[i] == '\\' && !to[i]) common = i;
    for (i = common; f[i]; i++) if (f[i] == '\\' && f[i + 1]) up++;
    n = 0;
    if (!up) { out[n++] = '.'; }
    else for (i = 0; i < up; i++) {
        if (n + 3 >= MAX_PATH) return FALSE;
        if (i) out[n++] = '\\';
        out[n++] = '.'; out[n++] = '.';
    }
    out[n] = 0;
    i = common;
    while (to[i] == '\\') i++;
    if (to[i]) {
        if (n + 1 + wlen79(to + i) >= MAX_PATH) return FALSE;
        out[n++] = '\\'; rex_StrCpyW(out + n, to + i);
    }
    return TRUE;
}

/* ---- URLs ----------------------------------------------------------------- */

#define URL_UNESCAPE_INPLACE    0x00100000
#define URL_ESCAPE_SPACES_ONLY  0x04000000
#define URL_ESCAPE_PERCENT      0x00001000
#define URL_ESCAPE_SEGMENT_ONLY 0x00002000
#define URL_DONT_UNESCAPE_EXTRA_INFO 0x02000000

static int hex79(WCHAR c) { return (c >= '0' && c <= '9') ? c - '0' : (c >= 'a' && c <= 'f') ? c - 'a' + 10 : (c >= 'A' && c <= 'F') ? c - 'A' + 10 : -1; }

REXAPI HRESULT WINAPI rex_UrlUnescapeW(LPWSTR url, LPWSTR out, LPDWORD pcch, DWORD fl)
{
    WCHAR *d, *buf; const WCHAR *s; int n = wlen79(url), stop = 0; DWORD need;
    if (!url || (!(fl & URL_UNESCAPE_INPLACE) && (!out || !pcch))) return E_INVALIDARG_;
    buf = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (n + 1) * sizeof(WCHAR));
    if (!buf) return E_OUTOFMEM_;
    for (s = url, d = buf; *s; s++) {
        if (!stop && (fl & URL_DONT_UNESCAPE_EXTRA_INFO) && (*s == '?' || *s == '#')) stop = 1;
        if (!stop && *s == '%' && hex79(s[1]) >= 0 && hex79(s[2]) >= 0) { *d++ = (WCHAR)(hex79(s[1]) * 16 + hex79(s[2])); s += 2; }
        else *d++ = *s;
    }
    *d = 0; need = (DWORD)(d - buf);
    if (fl & URL_UNESCAPE_INPLACE) { rex_StrCpyW(url, buf); HeapFree(GetProcessHeap(), 0, buf); return S_OK; }
    if (*pcch <= need) { *pcch = need + 1; HeapFree(GetProcessHeap(), 0, buf); return E_POINTER_; }
    rex_StrCpyW(out, buf); *pcch = need;
    HeapFree(GetProcessHeap(), 0, buf);
    return S_OK;
}
REXAPI HRESULT WINAPI rex_UrlUnescapeA(LPSTR url, LPSTR out, LPDWORD pcch, DWORD fl)
{
    char *d, *buf; const char *s; int n, stop = 0; DWORD need;
    if (!url || (!(fl & URL_UNESCAPE_INPLACE) && (!out || !pcch))) return E_INVALIDARG_;
    n = lstrlenA(url);
    buf = (char *)HeapAlloc(GetProcessHeap(), 0, n + 1);
    if (!buf) return E_OUTOFMEM_;
    for (s = url, d = buf; *s; s++) {
        if (!stop && (fl & URL_DONT_UNESCAPE_EXTRA_INFO) && (*s == '?' || *s == '#')) stop = 1;
        if (!stop && *s == '%' && hex79((BYTE)s[1]) >= 0 && hex79((BYTE)s[2]) >= 0) { *d++ = (char)(hex79((BYTE)s[1]) * 16 + hex79((BYTE)s[2])); s += 2; }
        else *d++ = *s;
    }
    *d = 0; need = (DWORD)(d - buf);
    if (fl & URL_UNESCAPE_INPLACE) { lstrcpyA(url, buf); HeapFree(GetProcessHeap(), 0, buf); return S_OK; }
    if (*pcch <= need) { *pcch = need + 1; HeapFree(GetProcessHeap(), 0, buf); return E_POINTER_; }
    lstrcpyA(out, buf); *pcch = need;
    HeapFree(GetProcessHeap(), 0, buf);
    return S_OK;
}

/* which characters UrlEscape leaves: RFC 1738's unreserved and the
 * separators; with SEGMENT_ONLY '/' and '?' are escaped too */
static int keep79(WCHAR c, DWORD fl)
{
    if (fl & URL_ESCAPE_SPACES_ONLY) return c != ' ';
    if (c == '%') return !(fl & URL_ESCAPE_PERCENT);
    if (c <= 0x20 || c >= 0x7F) return 0;
    if (c == '"' || c == '<' || c == '>' || c == '\\' || c == '^' || c == '`' || c == '{' || c == '|' || c == '}' || c == '#') return 0;
    if ((fl & URL_ESCAPE_SEGMENT_ONLY) && (c == '/' || c == '?')) return 0;
    return 1;
}
REXAPI HRESULT WINAPI rex_UrlEscapeW(LPCWSTR url, LPWSTR out, LPDWORD pcch, DWORD fl)
{
    static const char hx[] = "0123456789ABCDEF";
    DWORD need = 0, o = 0; const WCHAR *s; int tail = 0;
    if (!url || !out || !pcch) return E_INVALIDARG_;
    for (s = url; *s; s++) {
        if (!tail && !(fl & URL_ESCAPE_SEGMENT_ONLY) && (*s == '?' || *s == '#')) tail = 1;
        need += (tail || keep79(*s, fl)) ? 1 : (*s < 0x80 ? 3 : 0);
        if (!tail && !keep79(*s, fl) && *s >= 0x80) { char u[4]; int k = WideCharToMultiByte(CP_UTF8, 0, s, 1, u, 4, NULL, NULL); need += k > 0 ? 3 * k : 3; }
    }
    if (*pcch <= need) { *pcch = need + 1; return E_POINTER_; }
    tail = 0;
    for (s = url; *s; s++) {
        if (!tail && !(fl & URL_ESCAPE_SEGMENT_ONLY) && (*s == '?' || *s == '#')) tail = 1;
        if (tail || keep79(*s, fl)) { out[o++] = *s; continue; }
        if (*s < 0x80) { out[o++] = '%'; out[o++] = hx[(*s >> 4) & 15]; out[o++] = hx[*s & 15]; }
        else {
            char u[4]; int k = WideCharToMultiByte(CP_UTF8, 0, s, 1, u, 4, NULL, NULL), j;
            if (k <= 0) { u[0] = '?'; k = 1; }
            for (j = 0; j < k; j++) { out[o++] = '%'; out[o++] = hx[((BYTE)u[j] >> 4) & 15]; out[o++] = hx[(BYTE)u[j] & 15]; }
        }
    }
    out[o] = 0; *pcch = o;
    return S_OK;
}
REXAPI HRESULT WINAPI rex_UrlEscapeA(LPCSTR url, LPSTR out, LPDWORD pcch, DWORD fl)
{
    static const char hx[] = "0123456789ABCDEF";
    DWORD need = 0, o = 0; const char *s; int tail = 0;
    if (!url || !out || !pcch) return E_INVALIDARG_;
    for (s = url; *s; s++) {
        if (!tail && !(fl & URL_ESCAPE_SEGMENT_ONLY) && (*s == '?' || *s == '#')) tail = 1;
        need += (tail || keep79((BYTE)*s, fl)) ? 1 : 3;
    }
    if (*pcch <= need) { *pcch = need + 1; return E_POINTER_; }
    tail = 0;
    for (s = url; *s; s++) {
        BYTE c = (BYTE)*s;
        if (!tail && !(fl & URL_ESCAPE_SEGMENT_ONLY) && (c == '?' || c == '#')) tail = 1;
        if (tail || keep79(c, fl)) out[o++] = (char)c;
        else { out[o++] = '%'; out[o++] = hx[c >> 4]; out[o++] = hx[c & 15]; }
    }
    out[o] = 0; *pcch = o;
    return S_OK;
}

/* file:///C:/dir/x <-> C:\dir\x */
REXAPI HRESULT WINAPI rex_PathCreateFromUrlW(LPCWSTR url, LPWSTR out, LPDWORD pcch, DWORD res)
{
    WCHAR b[MAX_PATH * 2]; const WCHAR *s; DWORD n, i; int o = 0;
    (void)res;
    if (!url || !out || !pcch) return E_INVALIDARG_;
    if (cmp79(url, L"file:", 5, 1)) return E_INVALIDARG_;
    s = url + 5;
    if (s[0] == '/' && s[1] == '/' && s[2] == '/') s += 3;              /* file:///C:/x */
    else if (s[0] == '/' && s[1] == '/') {
        s += 2;
        if (!(s[0] && (s[1] == ':' || s[1] == '|'))) { b[o++] = '\\'; b[o++] = '\\'; }   /* file://server/share */
    }
    rex_StrCpyNW(b + o, s, MAX_PATH * 2 - o);
    if (rex_UrlUnescapeW(b, NULL, NULL, URL_UNESCAPE_INPLACE) != S_OK) return E_INVALIDARG_;
    for (i = 0; b[i]; i++) { if (b[i] == '/') b[i] = '\\'; if (b[i] == '|' && i == 1) b[i] = ':'; }
    n = i;
    if (*pcch <= n) { *pcch = n + 1; return E_POINTER_; }
    rex_StrCpyW(out, b); *pcch = n;
    return S_OK;
}
REXAPI HRESULT WINAPI rex_UrlCreateFromPathW(LPCWSTR path, LPWSTR out, LPDWORD pcch, DWORD res)
{
    WCHAR b[MAX_PATH * 3 + 16], e[MAX_PATH * 3 + 16]; DWORD n = MAX_PATH * 3 + 16, i; HRESULT hr;
    (void)res;
    if (!path || !out || !pcch) return E_INVALIDARG_;
    if (rex_PathIsURLW(path)) { n = (DWORD)wlen79(path); if (*pcch <= n) { *pcch = n + 1; return E_POINTER_; } rex_StrCpyW(out, path); *pcch = n; return S_FALSE_; }
    rex_StrCpyW(b, (path[0] == '\\' && path[1] == '\\') ? L"file:" : L"file:///");
    rex_StrCatBuffW(b, path, MAX_PATH * 3);
    for (i = 5; b[i]; i++) if (b[i] == '\\') b[i] = '/';
    hr = rex_UrlEscapeW(b, e, &n, URL_ESCAPE_SPACES_ONLY);
    if (hr != S_OK) return hr;
    if (*pcch <= n) { *pcch = n + 1; return E_POINTER_; }
    rex_StrCpyW(out, e); *pcch = n;
    return S_OK;
}

/* ---- the registry ------------------------------------------------------------ */

static char *w2a79(LPCWSTR w)
{
    int n; char *a;
    if (!w) return NULL;
    n = WideCharToMultiByte(CP_ACP, 0, w, -1, NULL, 0, NULL, NULL);
    a = (char *)HeapAlloc(GetProcessHeap(), 0, n > 0 ? n : 1);
    if (a) { a[0] = 0; WideCharToMultiByte(CP_ACP, 0, w, -1, a, n, NULL, NULL); }
    return a;
}
static void fr79(void *p) { if (p) HeapFree(GetProcessHeap(), 0, p); }

/* read a value in the W form on every system: on 9x the A form and the
 * string types converted */
static LONG qv79(HKEY k, LPCWSTR name, LPDWORD type, LPVOID data, LPDWORD cb)
{
    char *an; DWORD t = 0, n = 0; LONG r; BYTE *tmp;
    if (!is9x79()) return RegQueryValueExW(k, name, NULL, type, (LPBYTE)data, cb);
    an = w2a79(name);
    r = RegQueryValueExA(k, an, NULL, &t, NULL, &n);
    if (r != ERROR_SUCCESS) { fr79(an); return r; }
    if (type) *type = t;
    if (t != REG_SZ && t != REG_EXPAND_SZ && t != REG_MULTI_SZ) {
        r = RegQueryValueExA(k, an, NULL, NULL, (LPBYTE)data, cb);
        fr79(an); return r;
    }
    tmp = (BYTE *)HeapAlloc(GetProcessHeap(), 0, n + 2);
    if (!tmp) { fr79(an); return ERROR_OUTOFMEMORY; }
    r = RegQueryValueExA(k, an, NULL, NULL, tmp, &n);
    fr79(an);
    if (r == ERROR_SUCCESS) {
        int w; tmp[n] = 0; tmp[n + 1] = 0;
        w = MultiByteToWideChar(CP_ACP, 0, (char *)tmp, (int)n, NULL, 0);
        if (!n || tmp[n - 1]) w++;
        if (!cb) r = ERROR_INVALID_PARAMETER;
        else if (!data) *cb = (DWORD)w * 2;
        else if (*cb < (DWORD)w * 2) { *cb = (DWORD)w * 2; r = ERROR_MORE_DATA; }
        else { MultiByteToWideChar(CP_ACP, 0, (char *)tmp, (int)n, (WCHAR *)data, w); ((WCHAR *)data)[w - 1] = 0; *cb = (DWORD)w * 2; }
    }
    HeapFree(GetProcessHeap(), 0, tmp);
    return r;
}

static LONG open79(HKEY root, LPCWSTR sub, REGSAM sam, HKEY *out)
{
    char *a; LONG r;
    if (!sub || !*sub) { *out = root; return ERROR_SUCCESS; }
    if (!is9x79()) return RegOpenKeyExW(root, sub, 0, sam, out);
    a = w2a79(sub); r = RegOpenKeyExA(root, a, 0, sam, out); fr79(a);
    return r;
}
static void close79(HKEY root, HKEY k) { if (k != root) RegCloseKey(k); }

REXAPI DWORD WINAPI rex_SHQueryValueExW(HKEY k, LPCWSTR name, LPDWORD res, LPDWORD type, LPVOID data, LPDWORD cb)
{
    DWORD t = 0, n = cb ? *cb : 0; LONG r;
    (void)res;
    r = qv79(k, name, &t, data, cb);
    if (type) *type = t;
    if (r == ERROR_SUCCESS && t == REG_EXPAND_SZ && data && cb) {   /* expanded, as SHLWAPI does */
        WCHAR *x = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, 4096 * sizeof(WCHAR));
        if (x) {
            DWORD m;
            if (is9x79()) {
                char sa[4096], da[4096];
                WideCharToMultiByte(CP_ACP, 0, (WCHAR *)data, -1, sa, sizeof sa, NULL, NULL);
                m = ExpandEnvironmentStringsA(sa, da, sizeof da);
                if (m) m = (DWORD)MultiByteToWideChar(CP_ACP, 0, da, -1, x, 4096);
            } else m = ExpandEnvironmentStringsW((WCHAR *)data, x, 4096);
            if (m && m <= 4096) {
                if (m * 2 > n) { *cb = m * 2; r = ERROR_MORE_DATA; }
                else { memcpy(data, x, m * 2); *cb = m * 2; }
                if (type) *type = REG_SZ;
            }
            HeapFree(GetProcessHeap(), 0, x);
        }
    }
    return (DWORD)r;
}
REXAPI DWORD WINAPI rex_SHQueryValueExA(HKEY k, LPCSTR name, LPDWORD res, LPDWORD type, LPVOID data, LPDWORD cb)
{
    DWORD t = 0, n = cb ? *cb : 0; LONG r;
    (void)res;
    r = RegQueryValueExA(k, name, NULL, &t, (LPBYTE)data, cb);
    if (type) *type = t;
    if (r == ERROR_SUCCESS && t == REG_EXPAND_SZ && data && cb) {
        char x[4096]; DWORD m = ExpandEnvironmentStringsA((char *)data, x, sizeof x);
        if (m && m <= sizeof x) {
            if (m > n) { *cb = m; r = ERROR_MORE_DATA; } else { memcpy(data, x, m); *cb = m; }
            if (type) *type = REG_SZ;
        }
    }
    return (DWORD)r;
}

REXAPI DWORD WINAPI rex_SHGetValueW(HKEY root, LPCWSTR sub, LPCWSTR name, LPDWORD type, LPVOID data, LPDWORD cb)
{
    HKEY k; LONG r = open79(root, sub, KEY_QUERY_VALUE, &k);
    if (r != ERROR_SUCCESS) return (DWORD)r;
    r = (LONG)rex_SHQueryValueExW(k, name, NULL, type, data, cb);
    close79(root, k);
    return (DWORD)r;
}
REXAPI DWORD WINAPI rex_SHGetValueA(HKEY root, LPCSTR sub, LPCSTR name, LPDWORD type, LPVOID data, LPDWORD cb)
{
    HKEY k = root; LONG r = ERROR_SUCCESS;
    if (sub && *sub) r = RegOpenKeyExA(root, sub, 0, KEY_QUERY_VALUE, &k);
    if (r != ERROR_SUCCESS) return (DWORD)r;
    r = (LONG)rex_SHQueryValueExA(k, name, NULL, type, data, cb);
    if (k != root) RegCloseKey(k);
    return (DWORD)r;
}

REXAPI DWORD WINAPI rex_SHSetValueA(HKEY root, LPCSTR sub, LPCSTR name, DWORD type, LPCVOID data, DWORD cb)
{
    HKEY k = root; LONG r = ERROR_SUCCESS; DWORD d;
    if (sub && *sub) r = RegCreateKeyExA(root, sub, 0, NULL, 0, KEY_SET_VALUE, NULL, &k, &d);
    if (r != ERROR_SUCCESS) return (DWORD)r;
    r = RegSetValueExA(k, name, 0, type, (const BYTE *)data, cb);
    if (k != root) RegCloseKey(k);
    return (DWORD)r;
}
REXAPI DWORD WINAPI rex_SHSetValueW(HKEY root, LPCWSTR sub, LPCWSTR name, DWORD type, LPCVOID data, DWORD cb)
{
    HKEY k = root; LONG r = ERROR_SUCCESS; DWORD d;
    if (!is9x79()) {
        if (sub && *sub) r = RegCreateKeyExW(root, sub, 0, NULL, 0, KEY_SET_VALUE, NULL, &k, &d);
        if (r != ERROR_SUCCESS) return (DWORD)r;
        r = RegSetValueExW(k, name, 0, type, (const BYTE *)data, cb);
        if (k != root) RegCloseKey(k);
        return (DWORD)r;
    } else {
        char *as = w2a79(sub), *an = w2a79(name), *ad = NULL;
        if ((type == REG_SZ || type == REG_EXPAND_SZ) && data) { ad = w2a79((LPCWSTR)data); data = ad; cb = ad ? (DWORD)lstrlenA(ad) + 1 : 0; }
        r = (LONG)rex_SHSetValueA(root, as, an, type, data, cb);
        fr79(as); fr79(an); fr79(ad);
        return (DWORD)r;
    }
}

REXAPI DWORD WINAPI rex_SHDeleteValueA(HKEY root, LPCSTR sub, LPCSTR name)
{
    HKEY k = root; LONG r = ERROR_SUCCESS;
    if (sub && *sub) r = RegOpenKeyExA(root, sub, 0, KEY_SET_VALUE, &k);
    if (r != ERROR_SUCCESS) return (DWORD)r;
    r = RegDeleteValueA(k, name);
    if (k != root) RegCloseKey(k);
    return (DWORD)r;
}
REXAPI DWORD WINAPI rex_SHDeleteValueW(HKEY root, LPCWSTR sub, LPCWSTR name)
{
    char *as = w2a79(sub), *an = w2a79(name); DWORD r;
    if (!is9x79()) {
        HKEY k; LONG l = open79(root, sub, KEY_SET_VALUE, &k);
        fr79(as); fr79(an);
        if (l != ERROR_SUCCESS) return (DWORD)l;
        l = RegDeleteValueW(k, name); close79(root, k);
        return (DWORD)l;
    }
    r = rex_SHDeleteValueA(root, as, an);
    fr79(as); fr79(an);
    return r;
}

/* a key with everything below it (NT's RegDeleteKey deletes only empty ones) */
static LONG delkey79(HKEY root, const char *sub)
{
    HKEY k; char n[260]; DWORD cn; LONG r;
    r = RegOpenKeyExA(root, sub, 0, KEY_ALL_ACCESS, &k);
    if (r != ERROR_SUCCESS) return r;
    for (;;) {
        cn = sizeof n;
        if (RegEnumKeyExA(k, 0, n, &cn, NULL, NULL, NULL, NULL) != ERROR_SUCCESS) break;
        if (delkey79(k, n) != ERROR_SUCCESS) break;
    }
    RegCloseKey(k);
    return RegDeleteKeyA(root, sub);
}
REXAPI DWORD WINAPI rex_SHDeleteKeyW(HKEY root, LPCWSTR sub)
{
    char *a = w2a79(sub); LONG r;
    if (!a || !*a) { fr79(a); return ERROR_INVALID_PARAMETER; }
    r = delkey79(root, a); fr79(a);
    return (DWORD)r;
}
REXAPI DWORD WINAPI rex_SHDeleteEmptyKeyA(HKEY root, LPCSTR sub)
{
    HKEY k; DWORD nk = 0, nv = 0; LONG r = RegOpenKeyExA(root, sub, 0, KEY_READ, &k);
    if (r != ERROR_SUCCESS) return (DWORD)r;
    r = RegQueryInfoKeyA(k, NULL, NULL, NULL, &nk, NULL, NULL, &nv, NULL, NULL, NULL, NULL);
    RegCloseKey(k);
    if (r != ERROR_SUCCESS) return (DWORD)r;
    if (nk || nv) return ERROR_KEY_HAS_CHILDREN;
    return (DWORD)RegDeleteKeyA(root, sub);
}
REXAPI DWORD WINAPI rex_SHDeleteEmptyKeyW(HKEY root, LPCWSTR sub)
{
    char *a = w2a79(sub); DWORD r = rex_SHDeleteEmptyKeyA(root, a);
    fr79(a);
    return r;
}

REXAPI LONG WINAPI rex_SHEnumKeyExA(HKEY k, DWORD i, LPSTR name, LPDWORD cch)
{
    return RegEnumKeyExA(k, i, name, cch, NULL, NULL, NULL, NULL);
}
REXAPI LONG WINAPI rex_SHEnumKeyExW(HKEY k, DWORD i, LPWSTR name, LPDWORD cch)
{
    char a[260]; DWORD n = sizeof a; LONG r; int w;
    if (!is9x79()) return RegEnumKeyExW(k, i, name, cch, NULL, NULL, NULL, NULL);
    r = RegEnumKeyExA(k, i, a, &n, NULL, NULL, NULL, NULL);
    if (r != ERROR_SUCCESS) return r;
    w = MultiByteToWideChar(CP_ACP, 0, a, -1, NULL, 0);
    if (!cch || (DWORD)w > *cch) { if (cch) *cch = w; return ERROR_MORE_DATA; }
    MultiByteToWideChar(CP_ACP, 0, a, -1, name, w); *cch = w - 1;
    return ERROR_SUCCESS;
}
REXAPI LONG WINAPI rex_SHEnumValueA(HKEY k, DWORD i, LPSTR name, LPDWORD cch, LPDWORD type, LPVOID data, LPDWORD cb)
{
    return RegEnumValueA(k, i, name, cch, NULL, type, (LPBYTE)data, cb);
}
REXAPI LONG WINAPI rex_SHEnumValueW(HKEY k, DWORD i, LPWSTR name, LPDWORD cch, LPDWORD type, LPVOID data, LPDWORD cb)
{
    char a[260]; DWORD n = sizeof a, t = 0; LONG r; int w;
    if (!is9x79()) return RegEnumValueW(k, i, name, cch, NULL, type, (LPBYTE)data, cb);
    r = RegEnumValueA(k, i, a, &n, NULL, &t, NULL, NULL);
    if (r != ERROR_SUCCESS) return r;
    if (type) *type = t;
    if (name) {
        w = MultiByteToWideChar(CP_ACP, 0, a, -1, NULL, 0);
        if (!cch || (DWORD)w > *cch) { if (cch) *cch = w; return ERROR_MORE_DATA; }
        MultiByteToWideChar(CP_ACP, 0, a, -1, name, w); *cch = w - 1;
    }
    if (data || cb) {
        WCHAR wn[260];
        MultiByteToWideChar(CP_ACP, 0, a, -1, wn, 260);
        r = qv79(k, wn, NULL, data, cb);
    }
    return r;
}
REXAPI LONG WINAPI rex_SHQueryInfoKeyA(HKEY k, LPDWORD nk, LPDWORD mk, LPDWORD nv, LPDWORD mv)
{
    return RegQueryInfoKeyA(k, NULL, NULL, NULL, nk, mk, NULL, nv, mv, NULL, NULL, NULL);
}
REXAPI LONG WINAPI rex_SHQueryInfoKeyW(HKEY k, LPDWORD nk, LPDWORD mk, LPDWORD nv, LPDWORD mv)
{
    return RegQueryInfoKeyA(k, NULL, NULL, NULL, nk, mk, NULL, nv, mv, NULL, NULL, NULL);
}

REXAPI LONG WINAPI rex_SHCopyKeyW(HKEY src, LPCWSTR sub, HKEY dst, DWORD res)
{
    char *a = w2a79(sub); LONG r = (LONG)rex_SHCopyKeyA(src, a, dst, res);
    fr79(a);
    return r;
}

/* the user's value, else the machine's (HKCU first unless fIgnoreHKCU) */
REXAPI LONG WINAPI rex_SHRegGetUSValueW(LPCWSTR sub, LPCWSTR name, LPDWORD type, LPVOID data, LPDWORD cb,
                                        BOOL ignhkcu, LPVOID def, DWORD cbdef)
{
    LONG r = ERROR_FILE_NOT_FOUND; DWORD keep = cb ? *cb : 0;
    if (!ignhkcu) r = (LONG)rex_SHGetValueW(HKEY_CURRENT_USER, sub, name, type, data, cb);
    if (r != ERROR_SUCCESS) { if (cb) *cb = keep; r = (LONG)rex_SHGetValueW(HKEY_LOCAL_MACHINE, sub, name, type, data, cb); }
    if (r != ERROR_SUCCESS && def && cbdef && data && cb) {
        DWORD n = cbdef < keep ? cbdef : keep;
        memcpy(data, def, n); *cb = n; r = ERROR_SUCCESS;
    }
    return r;
}
REXAPI LONG WINAPI rex_SHRegGetUSValueA(LPCSTR sub, LPCSTR name, LPDWORD type, LPVOID data, LPDWORD cb,
                                        BOOL ignhkcu, LPVOID def, DWORD cbdef)
{
    LONG r = ERROR_FILE_NOT_FOUND; DWORD keep = cb ? *cb : 0;
    if (!ignhkcu) r = (LONG)rex_SHGetValueA(HKEY_CURRENT_USER, sub, name, type, data, cb);
    if (r != ERROR_SUCCESS) { if (cb) *cb = keep; r = (LONG)rex_SHGetValueA(HKEY_LOCAL_MACHINE, sub, name, type, data, cb); }
    if (r != ERROR_SUCCESS && def && cbdef && data && cb) {
        DWORD n = cbdef < keep ? cbdef : keep;
        memcpy(data, def, n); *cb = n; r = ERROR_SUCCESS;
    }
    return r;
}

/* "yes"/"true"/"1" -> TRUE, "no"/"false"/"0" -> FALSE, DWORD != 0 */
static BOOL boolv79(DWORD t, const BYTE *d, DWORD n, BOOL def)
{
    if ((t == REG_DWORD || t == REG_BINARY) && n >= 4) return *(const DWORD *)d != 0;
    if (t == REG_SZ && n) {
        char s[16]; DWORD i; for (i = 0; i < 15 && i < n && d[i]; i++) s[i] = (char)d[i]; s[i] = 0;
        if (!lstrcmpiA(s, "yes") || !lstrcmpiA(s, "true") || !lstrcmpiA(s, "1")) return TRUE;
        if (!lstrcmpiA(s, "no") || !lstrcmpiA(s, "false") || !lstrcmpiA(s, "0")) return FALSE;
    }
    return def;
}
REXAPI BOOL WINAPI rex_SHRegGetBoolUSValueA(LPCSTR sub, LPCSTR name, BOOL ignhkcu, BOOL def)
{
    BYTE d[64]; DWORD t = 0, n = sizeof d;
    if (rex_SHRegGetUSValueA(sub, name, &t, d, &n, ignhkcu, NULL, 0) != ERROR_SUCCESS) return def;
    return boolv79(t, d, n, def);
}
REXAPI BOOL WINAPI rex_SHRegGetBoolUSValueW(LPCWSTR sub, LPCWSTR name, BOOL ignhkcu, BOOL def)
{
    char *as = w2a79(sub), *an = w2a79(name); BOOL r = rex_SHRegGetBoolUSValueA(as, an, ignhkcu, def);
    fr79(as); fr79(an);
    return r;
}

/* ---- colours (HLS 0..240, as the colour dialog) -------------------------- */

static WORD hue79(int n1, int n2, int h)
{
    if (h < 0) h += 240;
    if (h > 240) h -= 240;
    if (h < 40) return (WORD)(n1 + ((n2 - n1) * h + 20) / 40);
    if (h < 120) return (WORD)n2;
    if (h < 160) return (WORD)(n1 + ((n2 - n1) * (160 - h) + 20) / 40);
    return (WORD)n1;
}
REXAPI COLORREF WINAPI rex_ColorHLSToRGB(WORD h, WORD l, WORD s)
{
    int r, g, b, m1, m2;
    if (!s) { r = g = b = (l * 255) / 240; return RGB(r, g, b); }
    m2 = l <= 120 ? (l * (240 + s) + 120) / 240 : l + s - (l * s + 120) / 240;
    m1 = 2 * l - m2;
    r = (hue79(m1, m2, h + 80) * 255 + 120) / 240;
    g = (hue79(m1, m2, h) * 255 + 120) / 240;
    b = (hue79(m1, m2, h - 80) * 255 + 120) / 240;
    return RGB(r, g, b);
}
REXAPI void WINAPI rex_ColorRGBToHLS(COLORREF c, LPWORD ph, LPWORD pl, LPWORD ps)
{
    int r = GetRValue(c), g = GetGValue(c), b = GetBValue(c);
    int mx = r > g ? (r > b ? r : b) : (g > b ? g : b), mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
    int l = ((mx + mn) * 240 + 255) / 510, h = 0, s = 0;
    if (mx != mn) {
        int d = mx - mn, rd, gd, bd;
        s = l <= 120 ? (d * 240 + (mx + mn) / 2) / (mx + mn) : (d * 240 + (510 - mx - mn) / 2) / (510 - mx - mn);
        rd = ((mx - r) * 40 + d / 2) / d; gd = ((mx - g) * 40 + d / 2) / d; bd = ((mx - b) * 40 + d / 2) / d;
        if (r == mx) h = bd - gd; else if (g == mx) h = 80 + rd - bd; else h = 160 + gd - rd;
        if (h < 0) h += 240;
        if (h > 240) h -= 240;
    }
    if (ph) *ph = (WORD)h;
    if (pl) *pl = (WORD)l;
    if (ps) *ps = (WORD)s;
}
REXAPI COLORREF WINAPI rex_ColorAdjustLuma(COLORREF c, int n, BOOL scale)
{
    WORD h, l, s; int nl;
    if (!n) return c;
    rex_ColorRGBToHLS(c, &h, &l, &s);
    nl = scale ? (n > 0 ? l + ((240 - l) * n) / 1000 : l + (l * n) / 1000) : l + n;
    if (nl < 0) nl = 0;
    if (nl > 240) nl = 240;
    return rex_ColorHLSToRGB(h, (WORD)nl, s);
}

/* ---- auto-completion --------------------------------------------------------- */

/* SHLWAPI's asks BROWSEUI (Internet Explorer 4 and later) for the names; where
 * that is missing it fails, and so does the program - the set-ups of WiX 3.14
 * (Python 3.15) end without a window when a field for a folder cannot have its
 * completion.  Here the names of files and folders come from the drives: a list
 * below the field while something is typed, chosen by arrow keys or the mouse.
 * The history of addresses is empty on such a system, so nothing comes of it. */
typedef LRESULT (CALLBACK *SUB79)(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
BOOL WINAPI rex_SetWindowSubclass(HWND h, SUB79 p, UINT_PTR id, DWORD_PTR data); BOOL WINAPI rex_GetWindowSubclass(HWND h, SUB79 p, UINT_PTR id, DWORD_PTR *data);
BOOL WINAPI rex_RemoveWindowSubclass(HWND h, SUB79 p, UINT_PTR id); LRESULT WINAPI rex_DefSubclassProc(HWND h, UINT m, WPARAM w, LPARAM l);
typedef struct { HWND edit, list; DWORD fl; RECT at; int own; } AC79;
#define AC_ID 0x7901
static void achide79(AC79 *a) { if (a->list && IsWindowVisible(a->list)) { ShowWindow(a->list, SW_HIDE); KillTimer(a->edit, AC_ID); } }
static int acon79(AC79 *a) { return a->list && IsWindowVisible(a->list); }
static void actake79(AC79 *a)                                    /* the chosen name into the field */
{
    char t[MAX_PATH + 2]; int k = (int)SendMessageA(a->list, LB_GETCURSEL, 0, 0), n;
    if (k < 0 || SendMessageA(a->list, LB_GETTEXTLEN, (WPARAM)k, 0) >= MAX_PATH) return;
    SendMessageA(a->list, LB_GETTEXT, (WPARAM)k, (LPARAM)t); n = lstrlenA(t);
    a->own = 1; SetWindowTextA(a->edit, t); SendMessageA(a->edit, EM_SETSEL, (WPARAM)n, n); a->own = 0;
}
static LRESULT CALLBACK aclist79(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR d)
{
    AC79 *a = (AC79 *)d; RECT r; int k;
    switch (m) {
    case WM_MOUSEACTIVATE: return 3;                              /* MA_NOACTIVATE: the field keeps the keys */
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: case WM_MOUSEMOVE:
        k = (int)SendMessageA(h, LB_GETTOPINDEX, 0, 0) + (int)(short)HIWORD(l) / max(1, (int)SendMessageA(h, LB_GETITEMHEIGHT, 0, 0));
        GetClientRect(h, &r);
        if ((short)HIWORD(l) >= 0 && (short)HIWORD(l) < r.bottom && k < (int)SendMessageA(h, LB_GETCOUNT, 0, 0) && k != (int)SendMessageA(h, LB_GETCURSEL, 0, 0)) SendMessageA(h, LB_SETCURSEL, (WPARAM)k, 0);
        return 0;
    case WM_LBUTTONUP: actake79(a); achide79(a); return 0;
    case WM_NCDESTROY: rex_RemoveWindowSubclass(h, aclist79, id); break;
    }
    return rex_DefSubclassProc(h, m, w, l);
}
static void acfill79(AC79 *a, int typed)
{
    char t[MAX_PATH + 4], dir[MAX_PATH + 4]; int n = GetWindowTextA(a->edit, t, MAX_PATH - 1), i, k, cnt = 0, h1; WIN32_FIND_DATAA d; HANDLE f; RECT r; DWORD s0 = 0, s1 = 0;
    for (i = k = 0; i < n; i++) { if (IsDBCSLeadByte((BYTE)t[i])) { i++; continue; } if (t[i] == '\\') k = i + 1; if (t[i] == '*' || t[i] == '?' || t[i] == '"') { achide79(a); return; } }
    if (!k || !((t[1] == ':' && t[2] == '\\') || (t[0] == '\\' && t[1] == '\\' && k > 3)) || !(a->fl & 0x31)) { achide79(a); return; }
    if (!a->list) {
        a->list = CreateWindowExA(WS_EX_TOPMOST, "LISTBOX", "", WS_POPUP | WS_BORDER | WS_VSCROLL | LBS_SORT, 0, 0, 10, 10, GetParent(a->edit), NULL, GetModuleHandleA(NULL), NULL);
        if (!a->list) return;
        rex_SetWindowSubclass(a->list, aclist79, AC_ID, (DWORD_PTR)a);
    }
    SendMessageA(a->list, WM_SETFONT, (WPARAM)SendMessageA(a->edit, WM_GETFONT, 0, 0), 0); SendMessageA(a->list, WM_SETREDRAW, 0, 0); SendMessageA(a->list, LB_RESETCONTENT, 0, 0);
    memcpy(dir, t, (size_t)k); dir[k] = 0; lstrcpyA(t + n, "*"); f = FindFirstFileA(t, &d); t[n] = 0;
    if (f != INVALID_HANDLE_VALUE) {
        do {
            char x[MAX_PATH * 2]; if ((d.cFileName[0] == '.' && (!d.cFileName[1] || (d.cFileName[1] == '.' && !d.cFileName[2]))) || (d.dwFileAttributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM))) continue;
            if ((a->fl & 0x20) && !(d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
            for (i = 0; d.cFileName[i] && d.cFileName[i] != '?'; i++) ;
            if (d.cFileName[i] || k + i >= MAX_PATH) continue;      /* (no letters for it in this code page) */
            lstrcpyA(x, dir); lstrcpyA(x + k, d.cFileName); SendMessageA(a->list, LB_ADDSTRING, 0, (LPARAM)x); cnt++;
        } while (cnt < 300 && FindNextFileA(f, &d));
        FindClose(f);
    }
    SendMessageA(a->list, WM_SETREDRAW, 1, 0);
    if (cnt == 1 && SendMessageA(a->list, LB_GETTEXTLEN, 0, 0) == n) cnt = 0;                       /* it is there in full */
    if (cnt && typed && (a->fl & 0x40000000UL) && k < n) {                                       /* the rest of the first one, selected */
        char x[MAX_PATH * 2]; SendMessageA(a->edit, EM_GETSEL, (WPARAM)&s0, (LPARAM)&s1);
        if (SendMessageA(a->list, LB_GETTEXTLEN, 0, 0) < (int)sizeof x) { SendMessageA(a->list, LB_GETTEXT, 0, (LPARAM)x); if (lstrlenA(x) > n) { a->own = 1; SendMessageA(a->edit, EM_SETSEL, (WPARAM)n, n); SendMessageA(a->edit, EM_REPLACESEL, 0, (LPARAM)(x + n)); SendMessageA(a->edit, EM_SETSEL, (WPARAM)n, lstrlenA(x)); a->own = 0; } }
    }
    if (!cnt || (a->fl & 0x20000000UL)) { achide79(a); return; }
    GetWindowRect(a->edit, &r); a->at = r; h1 = (int)SendMessageA(a->list, LB_GETITEMHEIGHT, 0, 0); i = (cnt > 8 ? 8 : cnt) * max(1, h1) + 2;
    k = r.bottom + i > GetSystemMetrics(SM_CYSCREEN) ? r.top - i : r.bottom;
    SetWindowPos(a->list, HWND_TOP, r.left, k, r.right - r.left, i, SWP_NOACTIVATE | SWP_SHOWWINDOW); InvalidateRect(a->list, NULL, TRUE); SetTimer(a->edit, AC_ID, 150, NULL);
}
static LRESULT CALLBACK acedit79(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR d)
{
    AC79 *a = (AC79 *)d; LRESULT r; RECT c; int k, n;
    switch (m) {
    case WM_TIMER:
        if (w != AC_ID) break;
        GetWindowRect(h, &c); if (!EqualRect(&c, &a->at) || !IsWindowVisible(h)) achide79(a);          /* the window was moved */
        return 0;
    case WM_GETDLGCODE:
        r = rex_DefSubclassProc(h, m, w, l);
        if (acon79(a) && l && (((MSG *)l)->wParam == VK_ESCAPE)) r |= DLGC_WANTMESSAGE;
        return r;
    case WM_KEYDOWN:
        if (w == VK_DOWN || w == VK_UP || w == VK_NEXT || w == VK_PRIOR) {
            if (!acon79(a)) { if (w == VK_DOWN) { acfill79(a, 0); if (acon79(a)) return 0; } break; }
            n = (int)SendMessageA(a->list, LB_GETCOUNT, 0, 0); k = (int)SendMessageA(a->list, LB_GETCURSEL, 0, 0);
            k += w == VK_DOWN ? 1 : w == VK_UP ? -1 : w == VK_NEXT ? 7 : -7; if (k < 0) k = 0; if (k >= n) k = n - 1;
            SendMessageA(a->list, LB_SETCURSEL, (WPARAM)k, 0); actake79(a);
            return 0;
        }
        if (w == VK_ESCAPE && acon79(a)) { achide79(a); return 0; }
        if (w == VK_RETURN || w == VK_TAB) achide79(a);
        break;
    case WM_CHAR:
        if (w == VK_ESCAPE || w == VK_RETURN || w == VK_TAB) break;
        r = rex_DefSubclassProc(h, m, w, l);
        if (!a->own && !(GetWindowLongA(h, GWL_STYLE) & ES_READONLY) && (w >= ' ' || w == 8)) acfill79(a, w >= ' ');
        return r;
    case WM_KILLFOCUS: if (!a->list || (HWND)w != a->list) achide79(a); break;
    case WM_NCDESTROY:
        rex_RemoveWindowSubclass(h, acedit79, id); if (a->list) DestroyWindow(a->list); HeapFree(GetProcessHeap(), 0, a);
        break;
    }
    return rex_DefSubclassProc(h, m, w, l);
}
REXAPI HRESULT WINAPI rex_SHAutoComplete(HWND h, DWORD fl)
{
    typedef HRESULT (WINAPI *P)(HWND, DWORD); static P real; static int asked; AC79 *a; DWORD_PTR old = 0; HKEY k; HMODULE m;
    if (!asked) {                                                /* BROWSEUI is there: SHLWAPI's own */
        asked = 1;
        if (RegOpenKeyExA(HKEY_CLASSES_ROOT, "CLSID\\{00BB2765-6A77-11D0-A535-00C04FD7D062}\\InprocServer32", 0, KEY_READ, &k) == ERROR_SUCCESS) {
            RegCloseKey(k); m = GetModuleHandleA("SHLWAPI.DLL"); if (!m) m = LoadLibraryA("SHLWAPI.DLL"); real = m ? (P)GetProcAddress(m, "SHAutoComplete") : NULL;
            if (real == rex_SHAutoComplete) real = NULL;
        }
    }
    if (real) return real(h, fl);
    if (!IsWindow(h)) return E_INVALIDARG_;
    if (!(fl & 0xFFFF)) fl |= 0x07;                              /* SHACF_DEFAULT */
    if (rex_GetWindowSubclass(h, acedit79, AC_ID, &old) && old) { ((AC79 *)old)->fl = fl; return S_OK; }
    a = (AC79 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *a); if (!a) return (HRESULT)0x8007000EL;
    a->edit = h; a->fl = fl;
    if (!rex_SetWindowSubclass(h, acedit79, AC_ID, (DWORD_PTR)a)) { HeapFree(GetProcessHeap(), 0, a); return (HRESULT)0x80004005L; }
    return S_OK;
}

/* ---- COM ------------------------------------------------------------------- */

/* SHLWAPI ordinal 176 (no name): the object's IServiceProvider, asked for
 * the service; as XP's code does it (E_FAIL for no object) */
REXAPI HRESULT WINAPI rex_IUnknown_QueryService(IUnknown *u, REFGUID sid, REFIID riid, void **out)
{
    static const GUID iid_sp = { 0x6d5140c1, 0x7436, 0x11ce, { 0x80, 0x34, 0x00, 0xaa, 0x00, 0x60, 0x09, 0xfa } };
    typedef struct { void *qi, *ar, *rl; HRESULT (WINAPI *QueryService)(void *, REFGUID, REFIID, void **); } SPV;
    void *sp = NULL; HRESULT hr;
    if (!out) return E_INVALIDARG_;
    *out = NULL;
    if (!u) return (HRESULT)0x80004005L;
    hr = u->lpVtbl->QueryInterface(u, &iid_sp, &sp);
    if (FAILED(hr) || !sp) return hr;
    hr = (*(SPV **)sp)->QueryService(sp, sid, riid, out);
    ((IUnknown *)sp)->lpVtbl->Release((IUnknown *)sp);
    return hr;
}

/* ---- StrFromTimeInterval ----------------------------------------------------- */

/* " 1 hr 2 min 3 sec": iDigits significant digits in all, the rest zeros
 * (SHLWAPI's format; English unit names) */
static int tclass79(WCHAR *out, int cap, DWORD v, const WCHAR *unit, int digits)
{
    WCHAR num[16]; int n = 0, i, l = wlen79(out), sig;
    DWORD t = v;
    do { num[n++] = (WCHAR)('0' + t % 10); t /= 10; } while (t && n < 15);
    /* num is reversed; keep the first `digits` significant ones */
    sig = digits < n ? digits : n;
    for (i = 0; i < n - sig; i++) num[i] = '0';
    if (l + 1 + n + wlen79(unit) + 1 > cap) return 0;
    out[l++] = ' ';
    for (i = n - 1; i >= 0; i--) out[l++] = num[i];
    rex_StrCpyW(out + l, unit);
    return digits - sig;
}
REXAPI int WINAPI rex_StrFromTimeIntervalW(LPWSTR out, UINT cch, DWORD ms, int digits)
{
    WCHAR b[128]; DWORD h, m;
    if (!out || !cch) return 0;
    if (!digits || cch == 1) { out[0] = 0; return 0; }
    ms = (ms + 500) / 1000;
    h = ms / 3600; ms -= h * 3600;
    m = ms / 60; ms -= m * 60;
    b[0] = 0;
    if (h) digits = tclass79(b, 128, h, L" hr", digits);
    if (m && digits) digits = tclass79(b, 128, m, L" min", digits);
    if (digits) tclass79(b, 128, ms, L" sec", digits);
    rex_StrCpyNW(out, b, (int)cch);
    return wlen79(out);
}
REXAPI int WINAPI rex_StrFromTimeIntervalA(LPSTR out, UINT cch, DWORD ms, int digits)
{
    WCHAR w[128]; int i;
    if (!out || !cch) return 0;
    rex_StrFromTimeIntervalW(w, 128, ms, digits);
    for (i = 0; i < (int)cch - 1 && w[i]; i++) out[i] = (char)w[i];
    out[i] = 0;
    return i;
}
