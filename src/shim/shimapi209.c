/*
 * shimapi209.c - RetroExtender shim, batch 209: C functions MSVCRT.DLL and NTDLL.DLL
 * got after the time of Visual C++ 6
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * MinGW programs (GIMP, Inkscape, the MSYS2 packages) and Microsoft's own DLLs
 * are bound to MSVCRT.DLL as Windows XP or Vista has it.  Windows 98, NT 4.0 and
 * 2000 have Visual C++ 6's: without the 64-bit times and aligned memory; none
 * before Vista has the functions with bounds ("_s").  (Windows NT 3.x and 95
 * have no MSVCRT.DLL; REX puts one with everything beside a program there.)
 *
 *   bounds    strcpy_s strcat_s strncpy_s strncat_s strnlen strtok_s sprintf_s
 *             vsprintf_s _snprintf_s _vsnprintf_s sscanf_s memcpy_s memmove_s, the
 *             wide ones, _itoa_s ... _ui64tow_s, _splitpath_s _makepath_s, fopen_s
 *             freopen_s _sopen_s _chsize_s getenv_s mbstowcs_s wcstombs_s fprintf_s,
 *             _strlwr_s _strupr_s, qsort_s bsearch_s, _controlfp_s rand_s,
 *             _initterm_e, _get_errno ...
 *   memory    _aligned_malloc _aligned_free _aligned_realloc
 *             _aligned_offset_malloc _aligned_offset_realloc _aligned_msize
 *   64 bits   _time64 _gmtime64 _localtime64 _mktime64 _ftime64 _fstat64 _stat64
 *             _wstat64 _futime64 _utime64 _wutime64 _wfindfirst64 _wfindnext64
 *             _strtoi64 _strtoui64 _wcstoi64 _wcstoui64
 *   console   _getwch _getwche _putwch _cputws
 *   compiler  __CxxFrameHandler3 _except_handler4_common _ftol2 _ftol2_sse
 *             operators new[] and delete[]
 *
 * What touches the run time's own state (files, errno, the heap a program
 * frees) goes through the copy of MSVCRT.DLL the program uses.  A wrong
 * argument gives the error code and errno; there is no handler to call.
 * NTDLL.DLL has some of these names too (its programs get the same ones).
 */
#include <windows.h>
#include <string.h>
#include <stdarg.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif
#define C209 __cdecl
#define TRUNC209 ((size_t)-1)
#define EINVAL209 22
#define ERANGE209 34
#define STRUNCATE209 80
typedef __int64 I64; typedef unsigned __int64 U64;

BOOLEAN WINAPI rex_SystemFunction036(PVOID buf, ULONG len);
HANDLE WINAPI rex_FindFirstFileW(LPCWSTR f, LPWIN32_FIND_DATAW fd);                  /* shimapi26.c: long names on NT 3.1's FAT, "\\\\?\\" */
HANDLE WINAPI rex_FindFirstFileA(LPCSTR f, LPWIN32_FIND_DATAA fd);
BOOL WINAPI rex_FindNextFileW(HANDLE h, LPWIN32_FIND_DATAW fd);
HANDLE WINAPI rex_CreateFileW(LPCWSTR f, DWORD acc, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disp, DWORD fl, HANDLE tmpl);
HANDLE WINAPI rex_CreateFileA(LPCSTR f, DWORD acc, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disp, DWORD fl, HANDLE tmpl);

/* ---- the program's C run time -------------------------------------------------------- */
static HMODULE crt209(void)
{
    static HMODULE m; HMODULE t = m;
    if (t) return t;
    t = GetModuleHandleA("RXMSVCRT.DLL");
    if (!t) t = GetModuleHandleA("MSVCRT.DLL");
    if (!t) t = LoadLibraryA("MSVCRT.DLL");
    if (!t) t = LoadLibraryA("CRTDLL.DLL");                                          /* (a program bound to NTDLL alone) */
    return m = t;
}
static FARPROC c209(const char *n) { HMODULE m = crt209(); return m ? GetProcAddress(m, n) : NULL; }
#define CRT(P, v, n) static P v##_; P v = v##_ ? v##_ : (v##_ = (P)c209(n))
static int *errno209(void)
{
    typedef int *(C209 *P)(void); static int none; CRT(P, f, "_errno");
    return f ? f() : &none;
}
static int bad209(int e) { *errno209() = e; return e; }
static void *new209(size_t n) { typedef void *(C209 *P)(size_t); CRT(P, f, "malloc"); return f ? f(n) : NULL; }
static void free209(void *p) { typedef void (C209 *P)(void *); CRT(P, f, "free"); if (f) f(p); }

/* ---- strings with bounds: once for char, once for WCHAR -------------------------------- */
#define STR209(T, nlen, cpy, cat, ncpy, ncat, tok, set, nset) \
REXAPI size_t C209 rex_##nlen(const T *s, size_t n) { size_t i = 0; if (s) while (i < n && s[i]) i++; return i; } \
REXAPI int C209 rex_##cpy(T *d, size_t n, const T *s) \
{ \
    size_t i; \
    if (!d || !n) return bad209(EINVAL209); \
    if (!s) { d[0] = 0; return bad209(EINVAL209); } \
    for (i = 0; i < n; i++) if ((d[i] = s[i]) == 0) return 0; \
    d[0] = 0; \
    return bad209(ERANGE209); \
} \
REXAPI int C209 rex_##cat(T *d, size_t n, const T *s) \
{ \
    size_t i, k; \
    if (!d || !n) return bad209(EINVAL209); \
    if (!s) { d[0] = 0; return bad209(EINVAL209); } \
    for (i = 0; i < n && d[i]; i++) ; \
    if (i == n) { d[0] = 0; return bad209(EINVAL209); }                              /* (no end in it) */ \
    for (k = 0; i < n; i++, k++) if ((d[i] = s[k]) == 0) return 0; \
    d[0] = 0; \
    return bad209(ERANGE209); \
} \
REXAPI int C209 rex_##ncpy(T *d, size_t n, const T *s, size_t c) \
{ \
    size_t i; \
    if (!d && !n && !c) return 0; \
    if (!d || !n) return bad209(EINVAL209); \
    if (!c) { d[0] = 0; return 0; } \
    if (!s) { d[0] = 0; return bad209(EINVAL209); } \
    for (i = 0; i < n && (c == TRUNC209 || i < c); i++) if ((d[i] = s[i]) == 0) return 0; \
    if (i < n) { d[i] = 0; return 0; } \
    if (c == TRUNC209) { d[n - 1] = 0; return STRUNCATE209; } \
    d[0] = 0; \
    return bad209(ERANGE209); \
} \
REXAPI int C209 rex_##ncat(T *d, size_t n, const T *s, size_t c) \
{ \
    size_t i, k; \
    if (!d && !n && !c) return 0; \
    if (!d || !n) return bad209(EINVAL209); \
    if (!s && c) { d[0] = 0; return bad209(EINVAL209); } \
    for (i = 0; i < n && d[i]; i++) ; \
    if (i == n) { d[0] = 0; return bad209(EINVAL209); } \
    if (!c) return 0; \
    for (k = 0; i < n && (c == TRUNC209 || k < c); i++, k++) if ((d[i] = s[k]) == 0) return 0; \
    if (i < n) { d[i] = 0; return 0; } \
    if (c == TRUNC209) { d[n - 1] = 0; return STRUNCATE209; } \
    d[0] = 0; \
    return bad209(ERANGE209); \
} \
static int in_##tok(T c, const T *set1) { for (; *set1; set1++) if (*set1 == c) return 1; return 0; } \
REXAPI T *C209 rex_##tok(T *s, const T *del, T **ctx) \
{ \
    T *r; \
    if (!del || !ctx || (!s && !*ctx)) { bad209(EINVAL209); return NULL; } \
    if (!s) s = *ctx; \
    while (*s && in_##tok(*s, del)) s++; \
    if (!*s) { *ctx = s; return NULL; } \
    r = s; \
    while (*s && !in_##tok(*s, del)) s++; \
    if (*s) *s++ = 0; \
    *ctx = s; \
    return r; \
} \
REXAPI int C209 rex_##set(T *d, size_t n, int c) \
{ \
    size_t i; \
    if (!d || !n) return bad209(EINVAL209); \
    for (i = 0; i < n && d[i]; i++) d[i] = (T)c; \
    if (i == n) { d[0] = 0; return bad209(EINVAL209); } \
    return 0; \
} \
REXAPI int C209 rex_##nset(T *d, size_t n, int c, size_t cnt) \
{ \
    size_t i; \
    if (!d || !n) return bad209(EINVAL209); \
    for (i = 0; i < n && d[i]; i++) if (i < cnt) d[i] = (T)c; \
    if (i == n) { d[0] = 0; return bad209(EINVAL209); } \
    return 0; \
}
STR209(char, strnlen, strcpy_s, strcat_s, strncpy_s, strncat_s, strtok_s, _strset_s, _strnset_s)
STR209(WCHAR, wcsnlen, wcscpy_s, wcscat_s, wcsncpy_s, wcsncat_s, wcstok_s, _wcsset_s, _wcsnset_s)
/* in small / capital letters, as the run time's locale has them */
#define CASE209(T, name, plain, len) \
REXAPI int C209 rex_##name(T *d, size_t n) \
{ \
    typedef T *(C209 *P)(T *); CRT(P, f, plain); \
    if (!d || !n) return bad209(EINVAL209); \
    if (len(d, n) == n) { d[0] = 0; return bad209(EINVAL209); } \
    if (f) f(d); \
    return 0; \
}
CASE209(char, _strlwr_s, "_strlwr", rex_strnlen)
CASE209(char, _strupr_s, "_strupr", rex_strnlen)
CASE209(WCHAR, _wcslwr_s, "_wcslwr", rex_wcsnlen)
CASE209(WCHAR, _wcsupr_s, "_wcsupr", rex_wcsnlen)

REXAPI int C209 rex_memcpy_s(void *d, size_t n, const void *s, size_t c)
{
    if (!c) return 0;
    if (!d) return bad209(EINVAL209);
    if (!s || n < c) { memset(d, 0, n); return bad209(s ? ERANGE209 : EINVAL209); }
    memmove(d, s, c);
    return 0;
}
REXAPI int C209 rex_memmove_s(void *d, size_t n, const void *s, size_t c)
{
    if (!c) return 0;
    if (!d || !s) return bad209(EINVAL209);
    if (n < c) return bad209(ERANGE209);
    memmove(d, s, c);
    return 0;
}

/* ---- printing with bounds ------------------------------------------------------------------ */
typedef int (C209 *PVA)(char *, size_t, const char *, va_list); typedef int (C209 *PVW)(WCHAR *, size_t, const WCHAR *, va_list);
#define PRN209(T, PF, plain, vs, s, vsn, sn, scp, vscp) \
static int v_##vs(T *d, size_t n, const T *f, va_list a) { CRT(PF, p, plain); return p ? p(d, n, f, a) : -1; } \
REXAPI int C209 rex_##vsn(T *d, size_t n, size_t c, const T *f, va_list a) \
{ \
    int r; size_t k; \
    if (!d && !n && !c) return 0; \
    if (!f || !d || !n) { bad209(EINVAL209); return -1; } \
    if (c != TRUNC209 && c < n) { k = c; r = v_##vs(d, k, f, a); d[r >= 0 && (size_t)r < k ? (size_t)r : k] = 0; return r; }        /* cut at the count: -1, no error */ \
    r = v_##vs(d, n, f, a); \
    if (r >= 0 && (size_t)r < n) return r; \
    if (c == TRUNC209) { d[n - 1] = 0; return -1; } \
    d[0] = 0; bad209(ERANGE209); \
    return -1; \
} \
REXAPI int C209 rex_##vs(T *d, size_t n, const T *f, va_list a) \
{ \
    int r; \
    if (!f || !d || !n) { bad209(EINVAL209); return -1; } \
    r = v_##vs(d, n, f, a); \
    if (r >= 0 && (size_t)r < n) { d[r] = 0; return r; } \
    d[0] = 0; bad209(ERANGE209); \
    return -1; \
} \
REXAPI int C209 rex_##s(T *d, size_t n, const T *f, ...) { va_list a; int r; va_start(a, f); r = rex_##vs(d, n, f, a); va_end(a); return r; } \
REXAPI int C209 rex_##sn(T *d, size_t n, size_t c, const T *f, ...) { va_list a; int r; va_start(a, f); r = rex_##vsn(d, n, c, f, a); va_end(a); return r; } \
REXAPI int C209 rex_##vscp(const T *f, va_list a)                                     /* how many letters would it be? */ \
{ \
    size_t n = 512; int r = -1; T *b; \
    if (!f) { bad209(EINVAL209); return -1; } \
    for (; n < 0x4000000; n *= 4) { \
        b = (T *)HeapAlloc(GetProcessHeap(), 0, n * sizeof(T)); if (!b) return -1; \
        r = v_##vs(b, n, f, a); \
        HeapFree(GetProcessHeap(), 0, b); \
        if (r >= 0) break; \
    } \
    return r; \
} \
REXAPI int C209 rex_##scp(const T *f, ...) { va_list a; int r; va_start(a, f); r = rex_##vscp(f, a); va_end(a); return r; }
PRN209(char, PVA, "_vsnprintf", vsprintf_s, sprintf_s, _vsnprintf_s, _snprintf_s, _scprintf, _vscprintf)
PRN209(WCHAR, PVW, "_vsnwprintf", vswprintf_s, swprintf_s, _vsnwprintf_s, _snwprintf_s, _scwprintf, _vscwprintf)
/* to files: the difference is in what the format may not have */
#define FPR209(T, plain, vname, name, vstd, std) \
REXAPI int C209 rex_##vname(void *file, const T *f, va_list a) \
{ typedef int (C209 *P)(void *, const T *, va_list); CRT(P, p, plain); if (!file || !f) { bad209(EINVAL209); return -1; } return p ? p(file, f, a) : -1; } \
REXAPI int C209 rex_##name(void *file, const T *f, ...) { va_list a; int r; va_start(a, f); r = rex_##vname(file, f, a); va_end(a); return r; } \
static void *out_##name(void) { typedef BYTE *(C209 *PI)(void); CRT(PI, q, "__p__iob"); return q ? q() + 32 : c209("_iob") ? (BYTE *)c209("_iob") + 32 : NULL; }        /* stdout: the second FILE, 32 bytes each */ \
REXAPI int C209 rex_##vstd(const T *f, va_list a) { return rex_##vname(out_##name(), f, a); } \
REXAPI int C209 rex_##std(const T *f, ...) { va_list a; int r; va_start(a, f); r = rex_##vstd(f, a); va_end(a); return r; }
FPR209(char, "vfprintf", vfprintf_s, fprintf_s, vprintf_s, printf_s)
FPR209(WCHAR, "vfwprintf", vfwprintf_s, fwprintf_s, vwprintf_s, wprintf_s)

/* ---- reading with bounds --------------------------------------------------------------------- */
/* The format is written again: behind the address of a %s, %c, %[ stands the
 * number of letters there is room for; it becomes the field's width, and one
 * letter more than fits is asked for in a buffer of ours to see the difference. */
#define SCN209(T, plain, name, isw) \
REXAPI int C209 rex_##name(const T *s, const T *f, ...) \
{ \
    typedef int (C209 *P)(const T *, const T *, ...); CRT(P, p, plain); \
    va_list a; T *g; int i = 0, o = 0, n = 0, r, k, j; void *v[24]; void *tmp[24]; void *dst[24]; size_t room[24]; BYTE kind[24]; size_t fl; \
    if (!s || !f || !p) { bad209(EINVAL209); return -1; } \
    for (fl = 0; f[fl]; fl++) ; \
    g = (T *)HeapAlloc(GetProcessHeap(), 0, (fl * 4 + 64) * sizeof(T)); if (!g) return -1; \
    va_start(a, f); \
    while (f[i]) { \
        size_t w = 0; int skip = 0, big = isw, st; \
        if (f[i] != '%') { g[o++] = f[i++]; continue; } \
        g[o++] = f[i++]; \
        if (f[i] == '%') { g[o++] = f[i++]; continue; } \
        if (f[i] == '*') { skip = 1; g[o++] = f[i++]; } \
        while (f[i] >= '0' && f[i] <= '9') w = w * 10 + (size_t)(f[i++] - '0'); \
        st = i; \
        while (f[i] == 'h' || f[i] == 'l' || f[i] == 'w' || f[i] == 'L' || f[i] == 'I' || f[i] == 'F' || f[i] == 'N' || (f[i] == '6' && f[i + 1] == '4') || (f[i] == '4' && f[i - 1] == '6') || (f[i] == '3' && f[i + 1] == '2') || (f[i] == '2' && f[i - 1] == '3')) { \
            if (f[i] == 'h') big = 0; else if (f[i] == 'l' || f[i] == 'w') big = 1; \
            i++; \
        } \
        if (f[i] == 'S' || f[i] == 'C') big = st == i ? !isw : big; \
        if ((f[i] == 's' || f[i] == 'S' || f[i] == 'c' || f[i] == 'C' || f[i] == '[') && !skip && n < 24) { \
            int c1 = f[i] == 'c' || f[i] == 'C'; \
            dst[n] = va_arg(a, void *); room[n] = (size_t)va_arg(a, unsigned int); kind[n] = (BYTE)(1 | (big ? 2 : 0) | (c1 ? 4 : 0)); \
            if (c1) { if (!w) w = 1; if (w > room[n]) kind[n] |= 8; } \
            else if (!w || w >= room[n]) w = room[n];                                 /* (one more than fits before the end) */ \
            tmp[n] = v[n] = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (w + 2) * (big ? sizeof(WCHAR) : 1)); n++; \
        } else if (!skip && n < 24) { v[n] = va_arg(a, void *); kind[n] = 0; tmp[n] = NULL; dst[n] = NULL; room[n] = w; n++; } \
        if (w) { T dg[12]; k = 0; do dg[k++] = (T)('0' + w % 10); while ((w /= 10) != 0 && k < 12); while (k) g[o++] = dg[--k]; } \
        for (; st < i; st++) g[o++] = f[st]; \
        if (f[i] == '[') { g[o++] = f[i++]; if (f[i] == '^') g[o++] = f[i++]; if (f[i] == ']') g[o++] = f[i++]; while (f[i] && f[i] != ']') g[o++] = f[i++]; } \
        if (f[i]) g[o++] = f[i++]; \
    } \
    va_end(a); g[o] = 0; \
    for (k = n; k < 24; k++) v[k] = NULL; \
    r = p(s, g, v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8], v[9], v[10], v[11], v[12], v[13], v[14], v[15], v[16], v[17], v[18], v[19], v[20], v[21], v[22], v[23]); \
    for (j = 0; j < n; j++) { \
        size_t len = 0; int b2 = kind[j] & 2; \
        if (!kind[j]) continue; \
        if (r > j || (r >= 0 && j < r)) { \
            if (kind[j] & 4) { if (!(kind[j] & 8) && tmp[j]) { for (len = 0; len < room[j]; len++) { WCHAR ch = b2 ? ((WCHAR *)tmp[j])[len] : ((BYTE *)tmp[j])[len]; if (!ch) break; if (b2) ((WCHAR *)dst[j])[len] = ch; else ((BYTE *)dst[j])[len] = (BYTE)ch; } } } \
            else if (tmp[j]) { \
                if (b2) while (((WCHAR *)tmp[j])[len]) len++; else while (((char *)tmp[j])[len]) len++; \
                if (len >= room[j] || !room[j]) { if (room[j]) { if (b2) ((WCHAR *)dst[j])[0] = 0; else ((char *)dst[j])[0] = 0; } r = j; bad209(ERANGE209); }     /* no room: the reading ends before it */ \
                else memcpy(dst[j], tmp[j], (len + 1) * (b2 ? sizeof(WCHAR) : 1)); \
            } \
        } \
        if (tmp[j]) HeapFree(GetProcessHeap(), 0, tmp[j]); \
    } \
    HeapFree(GetProcessHeap(), 0, g); \
    return r; \
}
SCN209(char, "sscanf", sscanf_s, 0)
SCN209(WCHAR, "swscanf", swscanf_s, 1)

/* ---- numbers ----------------------------------------------------------------------------------- */
#define NUM209(T, name, N, U, neg) \
REXAPI int C209 rex_##name(N v, T *d, size_t n, int base) \
{ \
    T b[72]; int k = 0; size_t i = 0; U u; int minus = neg && base == 10 && (I64)v < 0; \
    if (!d || !n || base < 2 || base > 36) { if (d && n) d[0] = 0; return bad209(EINVAL209); } \
    u = minus ? (U)0 - (U)v : (U)v; \
    do { int c = (int)(u % (U)base); b[k++] = (T)(c < 10 ? '0' + c : 'a' + c - 10); u /= (U)base; } while (u); \
    if (minus) b[k++] = '-'; \
    if ((size_t)k >= n) { d[0] = 0; return bad209(ERANGE209); } \
    while (k) d[i++] = b[--k]; \
    d[i] = 0; \
    return 0; \
}
NUM209(char, _itoa_s, int, unsigned int, 1)
NUM209(char, _ltoa_s, long, unsigned long, 1)
NUM209(char, _ultoa_s, unsigned long, unsigned long, 0)
NUM209(char, _i64toa_s, I64, U64, 1)
NUM209(char, _ui64toa_s, U64, U64, 0)
NUM209(WCHAR, _itow_s, int, unsigned int, 1)
NUM209(WCHAR, _ltow_s, long, unsigned long, 1)
NUM209(WCHAR, _ultow_s, unsigned long, unsigned long, 0)
NUM209(WCHAR, _i64tow_s, I64, U64, 1)
NUM209(WCHAR, _ui64tow_s, U64, U64, 0)
#define RD209(T, name, R, uns) \
REXAPI R C209 rex_##name(const T *s, T **end, int base) \
{ \
    const T *p = s, *q; U64 v = 0; int minus = 0, over = 0, any = 0; \
    if (end) *end = (T *)s; \
    if (!s || base == 1 || base < 0 || base > 36) { bad209(EINVAL209); return 0; } \
    while (*p == ' ' || (*p >= 9 && *p <= 13)) p++; \
    if (*p == '-') { minus = 1; p++; } else if (*p == '+') p++; \
    if ((base == 0 || base == 16) && *p == '0' && (p[1] | 32) == 'x') { \
        T c = (T)(p[2] | 32); \
        if ((p[2] >= '0' && p[2] <= '9') || (c >= 'a' && c <= 'f')) { p += 2; base = 16; } \
    } \
    if (!base) base = *p == '0' ? 8 : 10; \
    for (q = p; ; p++) { \
        int c = *p >= '0' && *p <= '9' ? *p - '0' : *p >= 'a' && *p <= 'z' ? *p - 'a' + 10 : *p >= 'A' && *p <= 'Z' ? *p - 'A' + 10 : 99; \
        if (c >= base) break; \
        if (v > (~(U64)0 - (U64)c) / (U64)base) over = 1; \
        v = v * (U64)base + (U64)c; any = 1; \
    } \
    (void)q; \
    if (any && end) *end = (T *)p; \
    if (uns) { if (over) { *errno209() = ERANGE209; return (R)~(U64)0; } return (R)(minus ? (U64)0 - v : v); } \
    if (over || v > ((U64)1 << 63) - (minus ? 0 : 1)) { *errno209() = ERANGE209; return (R)(minus ? (U64)1 << 63 : ((U64)1 << 63) - 1); } \
    return (R)(minus ? (U64)0 - v : v); \
}
RD209(char, _strtoi64, I64, 0)
RD209(char, _strtoui64, U64, 1)
RD209(WCHAR, _wcstoi64, I64, 0)
RD209(WCHAR, _wcstoui64, U64, 1)

/* ---- file names ------------------------------------------------------------------------------------ */
#define PATH209(T, split, make) \
static int part_##split(T *d, size_t n, const T *a, const T *e) \
{ \
    size_t k = (size_t)(e - a); \
    if (!d) return 0; \
    if (k >= n) return 1; \
    memcpy(d, a, k * sizeof(T)); d[k] = 0; \
    return 0; \
} \
REXAPI int C209 rex_##split(const T *p, T *dr, size_t ndr, T *di, size_t ndi, T *fn, size_t nfn, T *ex, size_t nex) \
{ \
    const T *a, *q, *name, *dot = NULL; \
    if (!p || (!dr) != (!ndr) || (!di) != (!ndi) || (!fn) != (!nfn) || (!ex) != (!nex)) { \
        if (dr && ndr) dr[0] = 0; \
        if (di && ndi) di[0] = 0; \
        if (fn && nfn) fn[0] = 0; \
        if (ex && nex) ex[0] = 0; \
        return bad209(EINVAL209); \
    } \
    a = p[0] && p[1] == ':' ? p + 2 : p; \
    for (name = q = a; *q; q++) { if (*q == '\\' || *q == '/') { name = q + 1; dot = NULL; } else if (*q == '.') dot = q; } \
    if (!dot) dot = q; \
    if (part_##split(dr, ndr, p, a) || part_##split(di, ndi, a, name) || part_##split(fn, nfn, name, dot) || part_##split(ex, nex, dot, q)) { \
        if (dr) dr[0] = 0; \
        if (di) di[0] = 0; \
        if (fn) fn[0] = 0; \
        if (ex) ex[0] = 0; \
        return bad209(ERANGE209); \
    } \
    return 0; \
} \
REXAPI int C209 rex_##make(T *d, size_t n, const T *dr, const T *di, const T *fn, const T *ex) \
{ \
    size_t o = 0; const T *s; \
    if (!d || !n) return bad209(EINVAL209); \
    if (dr && dr[0]) { if (o + 2 >= n) goto full; d[o++] = dr[0]; d[o++] = ':'; } \
    if (di && di[0]) { for (s = di; *s; s++) { if (o + 1 >= n) goto full; d[o++] = *s; } if (s[-1] != '\\' && s[-1] != '/') { if (o + 1 >= n) goto full; d[o++] = '\\'; } } \
    if (fn) for (s = fn; *s; s++) { if (o + 1 >= n) goto full; d[o++] = *s; } \
    if (ex && ex[0]) { if (ex[0] != '.') { if (o + 1 >= n) goto full; d[o++] = '.'; } for (s = ex; *s; s++) { if (o + 1 >= n) goto full; d[o++] = *s; } } \
    d[o] = 0; \
    return 0; \
full: \
    d[0] = 0; \
    return bad209(ERANGE209); \
}
PATH209(char, _splitpath_s, _makepath_s)
PATH209(WCHAR, _wsplitpath_s, _wmakepath_s)

/* ---- files --------------------------------------------------------------------------------------------- */
#define FILE209(T, open, plain, reopen, replain, sopen, splain) \
REXAPI int C209 rex_##open(void **f, const T *n, const T *m) \
{ \
    typedef void *(C209 *P)(const T *, const T *); CRT(P, p, plain); \
    if (!f) return bad209(EINVAL209); \
    *f = NULL; \
    if (!n || !m) return bad209(EINVAL209); \
    *f = p ? p(n, m) : NULL; \
    return *f ? 0 : *errno209() ? *errno209() : EINVAL209; \
} \
REXAPI int C209 rex_##reopen(void **f, const T *n, const T *m, void *old) \
{ \
    typedef void *(C209 *P)(const T *, const T *, void *); CRT(P, p, replain); \
    if (!f) return bad209(EINVAL209); \
    *f = NULL; \
    if (!n || !m || !old) return bad209(EINVAL209); \
    *f = p ? p(n, m, old) : NULL; \
    return *f ? 0 : *errno209() ? *errno209() : EINVAL209; \
} \
REXAPI int C209 rex_##sopen(int *fd, const T *n, int how, int share, int mode) \
{ \
    typedef int (C209 *P)(const T *, int, int, ...); CRT(P, p, splain); \
    if (!fd) return bad209(EINVAL209); \
    *fd = -1; \
    if (!n || (mode & ~(0x100 | 0x80))) return bad209(EINVAL209); \
    *fd = p ? p(n, how, share, mode) : -1; \
    return *fd != -1 ? 0 : *errno209() ? *errno209() : EINVAL209; \
}
FILE209(char, fopen_s, "fopen", freopen_s, "freopen", _sopen_s, "_sopen")
FILE209(WCHAR, _wfopen_s, "_wfopen", _wfreopen_s, "_wfreopen", _wsopen_s, "_wsopen")
static HANDLE osf209(int fd) { typedef ULONG_PTR (C209 *P)(int); CRT(P, f, "_get_osfhandle"); return f ? (HANDLE)f(fd) : INVALID_HANDLE_VALUE; }
REXAPI int C209 rex__chsize_s(int fd, I64 size)
{
    typedef int (C209 *PC)(int, long); CRT(PC, c, "_chsize"); HANDLE h; LONG hi, was = 0; DWORD lo, w;
    if (size < 0) return bad209(EINVAL209);
    if (size <= 0x7FFFFFFF && c) return c(fd, (long)size) == 0 ? 0 : *errno209();
    h = osf209(fd); if (h == INVALID_HANDLE_VALUE) return bad209(9);                  /* EBADF */
    w = SetFilePointer(h, 0, &was, FILE_CURRENT);
    hi = (LONG)(size >> 32); lo = SetFilePointer(h, (LONG)(DWORD)size, &hi, FILE_BEGIN);
    if ((lo == 0xFFFFFFFFUL && GetLastError() != NO_ERROR) || !SetEndOfFile(h)) return bad209(28);     /* ENOSPC */
    SetFilePointer(h, (LONG)w, &was, FILE_BEGIN);
    return 0;
}
#define ENV209(T, get, dup, plain, len) \
REXAPI int C209 rex_##get(size_t *need, T *b, size_t n, const T *name) \
{ \
    typedef T *(C209 *P)(const T *); CRT(P, f, plain); T *v; size_t k; \
    if (!need || (!b && n) || (b && !n) || !name) return bad209(EINVAL209); \
    *need = 0; if (b) b[0] = 0; \
    v = f ? f(name) : NULL; if (!v) return 0; \
    for (k = 0; v[k]; k++) ; \
    *need = k + 1; \
    if (!b) return 0; \
    if (k >= n) return ERANGE209; \
    memcpy(b, v, (k + 1) * sizeof(T)); \
    return 0; \
} \
REXAPI int C209 rex_##dup(T **b, size_t *n, const T *name) \
{ \
    typedef T *(C209 *P)(const T *); CRT(P, f, plain); T *v; size_t k; \
    if (!b || !name) return bad209(EINVAL209); \
    *b = NULL; if (n) *n = 0; \
    v = f ? f(name) : NULL; if (!v) return 0; \
    for (k = 0; v[k]; k++) ; \
    *b = (T *)new209((k + 1) * sizeof(T)); if (!*b) return bad209(12); \
    memcpy(*b, v, (k + 1) * sizeof(T)); if (n) *n = k + 1; \
    return 0; \
}
ENV209(char, getenv_s, _dupenv_s, "getenv", 0)
ENV209(WCHAR, _wgetenv_s, _wdupenv_s, "_wgetenv", 0)

/* ---- the other character set ------------------------------------------------------------------------------ */
REXAPI int C209 rex_wcstombs_s(size_t *ret, char *d, size_t n, const WCHAR *s, size_t c)
{
    typedef size_t (C209 *P)(char *, const WCHAR *, size_t); CRT(P, f, "wcstombs"); size_t k, lim;
    if (ret) *ret = 0;
    if ((!d) != (!n) || (!s && d)) { if (d && n) d[0] = 0; return bad209(EINVAL209); }
    if (!s || !f) return bad209(EINVAL209);
    if (!d) { k = f(NULL, s, 0); if (k == (size_t)-1) return bad209(42); if (ret) *ret = k + 1; return 0; }      /* EILSEQ */
    lim = c == TRUNC209 || c >= n ? n : c;                                             /* bytes that may be written; the end comes from us */
    k = f(d, s, lim);
    if (k == (size_t)-1) { d[0] = 0; return bad209(42); }
    if (k >= n) {
        if (c != TRUNC209) { d[0] = 0; return bad209(ERANGE209); }
        d[n - 1] = 0; if (ret) *ret = n;
        return STRUNCATE209;
    }
    d[k] = 0; if (ret) *ret = k + 1;
    return 0;
}
REXAPI int C209 rex_mbstowcs_s(size_t *ret, WCHAR *d, size_t n, const char *s, size_t c)
{
    typedef size_t (C209 *P)(WCHAR *, const char *, size_t); CRT(P, f, "mbstowcs"); size_t k, lim;
    if (ret) *ret = 0;
    if ((!d) != (!n) || (!s && d)) { if (d && n) d[0] = 0; return bad209(EINVAL209); }
    if (!s || !f) return bad209(EINVAL209);
    if (!d) { k = f(NULL, s, 0); if (k == (size_t)-1) return bad209(42); if (ret) *ret = k + 1; return 0; }
    lim = c == TRUNC209 || c >= n ? n : c;
    k = f(d, s, lim);
    if (k == (size_t)-1) { d[0] = 0; return bad209(42); }
    if (k >= n) {
        if (c != TRUNC209) { d[0] = 0; return bad209(ERANGE209); }
        d[n - 1] = 0; if (ret) *ret = n;
        return STRUNCATE209;
    }
    d[k] = 0; if (ret) *ret = k + 1;
    return 0;
}
REXAPI int C209 rex_wctomb_s(int *ret, char *d, size_t n, WCHAR c)
{
    typedef int (C209 *P)(char *, WCHAR); CRT(P, f, "wctomb"); char b[16]; int k;
    if (!d && n) { if (ret) *ret = 0; return 0; }                                     /* (no state-dependent encoding) */
    k = f ? f(b, c) : -1;
    if (ret) *ret = k;
    if (k < 0) return bad209(42);
    if ((size_t)k > n) return bad209(ERANGE209);
    memcpy(d, b, (size_t)k);
    return 0;
}
REXAPI int C209 rex____mb_cur_max_func(void)
{   /* the longest letter of the locale: a variable in Visual C++ 6's */
    typedef int (C209 *P)(void); typedef int *(C209 *PP)(void); CRT(P, f, "___mb_cur_max_func"); CRT(PP, g, "__p___mb_cur_max"); int *v;
    if (f) return f();
    if (g) return *g();
    v = (int *)c209("__mb_cur_max");
    return v ? *v : 1;
}

/* ---- sorting and searching ------------------------------------------------------------------------------------- */
typedef int (C209 *CMP209)(void *, const void *, const void *);
REXAPI void C209 rex_qsort_s(void *base, size_t n, size_t w, CMP209 cmp, void *ctx)
{   /* heapsort: no recursion, no bad case */
    BYTE *b = (BYTE *)base, *tmp; size_t s, e, r, c;
    if ((!b && n) || !w || !cmp) { if (n) bad209(EINVAL209); return; }
    if (n < 2) return;
    tmp = (BYTE *)HeapAlloc(GetProcessHeap(), 0, w); if (!tmp) return;
#define SWAP209(i, j) (memcpy(tmp, b + (i) * w, w), memcpy(b + (i) * w, b + (j) * w, w), memcpy(b + (j) * w, tmp, w))
    for (s = n / 2, e = n; ; ) {
        if (s) s--; else { if (--e == 0) break; SWAP209(0, e); }
        for (r = s; (c = 2 * r + 1) < e; r = c) {
            if (c + 1 < e && cmp(ctx, b + c * w, b + (c + 1) * w) < 0) c++;
            if (cmp(ctx, b + r * w, b + c * w) >= 0) break;
            SWAP209(r, c);
        }
    }
#undef SWAP209
    HeapFree(GetProcessHeap(), 0, tmp);
}
REXAPI void *C209 rex_bsearch_s(const void *key, const void *base, size_t n, size_t w, CMP209 cmp, void *ctx)
{
    size_t lo = 0, hi = n;
    if ((!base && n) || !w || !cmp) { bad209(EINVAL209); return NULL; }
    while (lo < hi) {
        size_t m = lo + (hi - lo) / 2; const BYTE *p = (const BYTE *)base + m * w; int c = cmp(ctx, key, p);
        if (!c) return (void *)p;
        if (c < 0) hi = m; else lo = m + 1;
    }
    return NULL;
}

/* ---- odds and ends ------------------------------------------------------------------------------------------------- */
REXAPI int C209 rex__initterm_e(int (C209 **a)(void), int (C209 **e)(void)) { int r = 0; for (; a < e && !r; a++) if (*a) r = (*a)(); return r; }
REXAPI int C209 rex__get_errno(int *v) { if (!v) return EINVAL209; *v = *errno209(); return 0; }
REXAPI int C209 rex__set_errno(int v) { *errno209() = v; return 0; }
REXAPI int C209 rex__get_doserrno(unsigned long *v)
{ typedef unsigned long *(C209 *P)(void); CRT(P, f, "__doserrno"); if (!v) return EINVAL209; *v = f ? *f() : 0; return 0; }
REXAPI int C209 rex_rand_s(unsigned int *v) { if (!v) return bad209(EINVAL209); if (!rex_SystemFunction036(v, sizeof *v)) { *v = 0; return bad209(12); } return 0; }
REXAPI int C209 rex__controlfp_s(unsigned int *cur, unsigned int v, unsigned int mask)
{
    typedef unsigned int (C209 *P)(unsigned int, unsigned int); CRT(P, f, "_controlfp"); unsigned int r;
    if (mask & v & ~(0x0008001FU | 0x03000000U | 0x00040000U | 0x00030000U | 0x00000300U)) { if (cur && f) *cur = f(0, 0); return bad209(EINVAL209); }
    r = f ? f(v, mask) : 0;
    if (cur) *cur = r;
    return 0;
}
/* one locale for all threads: that is what these run times have */
REXAPI int C209 rex__configthreadlocale(int how)
{
    if (how == 0 || how == 2) return 2;                                              /* _DISABLE_PER_THREAD_LOCALE: as it was */
    bad209(EINVAL209);
    return -1;
}

/* ---- aligned memory ---------------------------------------------------------------------------------------------------- */
/* the address the run time gave stands before the block, as in Microsoft's */
REXAPI void *C209 rex__aligned_offset_malloc(size_t n, size_t al, size_t off)
{
    BYTE *m, *p; const size_t P = sizeof(void *);
    if (!al || (al & (al - 1)) || (off && off >= n)) { bad209(EINVAL209); return NULL; }
    if (al < P) al = P;
    if (n + al + 2 * P < n) { bad209(12); return NULL; }
    m = (BYTE *)new209(n + al + 2 * P); if (!m) return NULL;
    p = (BYTE *)((((ULONG_PTR)m + 2 * P + off + al - 1) & ~(ULONG_PTR)(al - 1)) - off);
    memcpy(p - P - ((ULONG_PTR)p & (P - 1)), &m, P);
    return p;
}
static void *head209(void *p) { void *m; const size_t P = sizeof(void *); memcpy(&m, (BYTE *)p - P - ((ULONG_PTR)p & (P - 1)), P); return m; }
static size_t msize209(void *m) { typedef size_t (C209 *P)(void *); CRT(P, f, "_msize"); return f ? f(m) : 0; }
REXAPI void *C209 rex__aligned_malloc(size_t n, size_t al) { return rex__aligned_offset_malloc(n, al, 0); }
REXAPI void C209 rex__aligned_free(void *p) { if (p) free209(head209(p)); }
REXAPI size_t C209 rex__aligned_msize(void *p, size_t al, size_t off)
{ if (!p) { bad209(EINVAL209); return (size_t)-1; } (void)off; if (al < sizeof(void *)) al = sizeof(void *); return msize209(head209(p)) - al - 2 * sizeof(void *); }
REXAPI void *C209 rex__aligned_offset_realloc(void *p, size_t n, size_t al, size_t off)
{
    void *q; BYTE *m; size_t old;
    if (!p) return rex__aligned_offset_malloc(n, al, off);
    if (!n) { rex__aligned_free(p); return NULL; }
    q = rex__aligned_offset_malloc(n, al, off); if (!q) return NULL;
    m = (BYTE *)head209(p); old = msize209(m); old = old ? old - (size_t)((BYTE *)p - m) : 0;
    memcpy(q, p, old < n ? old : n);
    rex__aligned_free(p);
    return q;
}
REXAPI void *C209 rex__aligned_realloc(void *p, size_t n, size_t al) { return rex__aligned_offset_realloc(p, n, al, 0); }
REXAPI void *C209 rex__aligned_recalloc(void *p, size_t c, size_t n, size_t al)
{
    size_t was = p ? rex__aligned_msize(p, al, 0) : 0; BYTE *q;
    if (n && c > (size_t)-1 / n) { bad209(12); return NULL; }
    q = (BYTE *)rex__aligned_realloc(p, c * n, al);
    if (q && was < c * n) memset(q + was, 0, c * n - was);
    return q;
}
REXAPI void *C209 rex_opnew(size_t n) { typedef void *(C209 *P)(size_t); CRT(P, f, "??2@YAPAXI@Z"); return f ? f(n) : new209(n); }         /* operator new[] */
REXAPI void C209 rex_opdel(void *p) { typedef void (C209 *P)(void *); CRT(P, f, "??3@YAXPAX@Z"); if (f) f(p); else free209(p); }            /* operator delete[] */

/* ---- 64-bit times ---------------------------------------------------------------------------------------------------------- */
typedef struct { int sec, min, hour, mday, mon, year, wday, yday, isdst; } TM209;
#define EPOCH209 ((I64)116444736 * 1000000000)
static I64 now209(void) { SYSTEMTIME s; FILETIME f; GetSystemTime(&s); SystemTimeToFileTime(&s, &f); return (((I64)f.dwHighDateTime << 32 | f.dwLowDateTime) - EPOCH209) / 10000; }
static I64 ft209(const FILETIME *f) { I64 v = (I64)f->dwHighDateTime << 32 | f->dwLowDateTime; return v ? (v - EPOCH209) / 10000000 : 0; }
static I64 days209(int y, int m, int d)                                                /* days since 1 January 1970; m from 1 */
{
    I64 era; unsigned yoe, doy, doe;
    y -= m <= 2; era = (y >= 0 ? y : y - 399) / 400; yoe = (unsigned)(y - era * 400);
    doy = (unsigned)((153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1); doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + (I64)doe - 719468;
}
static void split209(I64 t, TM209 *r)
{
    I64 d = t / 86400, era; int s = (int)(t % 86400); unsigned doe, yoe, doy, mp; int y;
    if (s < 0) { s += 86400; d--; }
    r->hour = s / 3600; r->min = s / 60 % 60; r->sec = s % 60; r->wday = (int)((d + 4) % 7); if (r->wday < 0) r->wday += 7;
    d += 719468; era = (d >= 0 ? d : d - 146096) / 146097; doe = (unsigned)(d - era * 146097);
    yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365; doy = doe - (365 * yoe + yoe / 4 - yoe / 100); mp = (5 * doy + 2) / 153;
    r->mday = (int)(doy - (153 * mp + 2) / 5 + 1); r->mon = (int)(mp < 10 ? mp + 2 : mp - 10); y = (int)(yoe + era * 400) + (r->mon <= 1);
    r->year = y - 1900; r->yday = (int)(days209(y, r->mon + 1, r->mday) - days209(y, 1, 1)); r->isdst = 0;
}
#define TMAX209 ((I64)32535215999)                                                    /* the end of the year 3000 */
static TM209 *buf209(void)
{   /* one for each thread, as the run time has it */
    static LONG once; static DWORD slot = 0xFFFFFFFFUL; TM209 *b; static TM209 last;
    if (rexl_add(&once, 1) == 1) slot = TlsAlloc();
    if (slot == 0xFFFFFFFFUL) return &last;
    b = (TM209 *)TlsGetValue(slot);
    if (!b) { b = (TM209 *)HeapAlloc(GetProcessHeap(), 0, sizeof *b); if (!b) return &last; TlsSetValue(slot, b); }
    return b;
}
REXAPI I64 C209 rex__time64(I64 *t) { I64 v = now209() / 1000; if (t) *t = v; return v; }
REXAPI int C209 rex__gmtime64_s(TM209 *r, const I64 *t)
{
    if (!r) return bad209(EINVAL209);
    if (!t || *t < 0 || *t > TMAX209) { memset(r, 0xFF, sizeof *r); return bad209(EINVAL209); }
    split209(*t, r);
    return 0;
}
REXAPI TM209 *C209 rex__gmtime64(const I64 *t) { TM209 *b = buf209(); return rex__gmtime64_s(b, t) ? NULL : b; }
/* the day a time-zone rule means in a year ("the last Sunday of October"), in local seconds since 1970 */
static I64 rule209(const SYSTEMTIME *s, int year)
{
    I64 d; int wd, day;
    if (s->wYear) d = days209(s->wYear, s->wMonth, s->wDay);
    else {
        d = days209(year, s->wMonth, 1); wd = (int)((d + 4) % 7); if (wd < 0) wd += 7;
        day = 1 + (s->wDayOfWeek - wd + 7) % 7 + (s->wDay - 1) * 7;
        while (day > (int)(days209(s->wMonth == 12 ? year + 1 : year, s->wMonth == 12 ? 1 : s->wMonth + 1, 1) - d)) day -= 7;
        d += day - 1;
    }
    return d * 86400 + s->wHour * 3600 + s->wMinute * 60 + s->wSecond;
}
static int zone209(I64 t, int local, int *dst)                                        /* minutes to add to local time for UTC, at t (UTC or local) */
{
    TIME_ZONE_INFORMATION z; TM209 y; I64 a, b, l; int in;
    *dst = 0;
    if (GetTimeZoneInformation(&z) == 0xFFFFFFFFUL) return 0;
    if (!z.StandardDate.wMonth || !z.DaylightDate.wMonth) return (int)(z.Bias + z.StandardBias);
    l = local ? t : t - (I64)(z.Bias + z.StandardBias) * 60;                          /* standard local time */
    split209(l, &y);
    a = rule209(&z.DaylightDate, y.year + 1900); b = rule209(&z.StandardDate, y.year + 1900);
    if (!local) b -= (I64)(z.StandardBias - z.DaylightBias) * 60;                      /* (the end is told in daylight time) */
    in = a < b ? l >= a && l < b : l >= a || l < b;
    *dst = in;
    return (int)(z.Bias + (in ? z.DaylightBias : z.StandardBias));
}
REXAPI int C209 rex__localtime64_s(TM209 *r, const I64 *t)
{
    int dst, m;
    if (!r) return bad209(EINVAL209);
    if (!t || *t < 0 || *t > TMAX209) { memset(r, 0xFF, sizeof *r); return bad209(EINVAL209); }
    m = zone209(*t, 0, &dst); split209(*t - (I64)m * 60, r); r->isdst = dst;
    return 0;
}
REXAPI TM209 *C209 rex__localtime64(const I64 *t) { TM209 *b = buf209(); return rex__localtime64_s(b, t) ? NULL : b; }
static I64 join209(TM209 *r, int local)
{
    I64 v; int y, m, dst = 0;
    if (!r) { bad209(EINVAL209); return -1; }
    y = r->year + 1900; m = r->mon; y += m / 12; m %= 12; if (m < 0) { m += 12; y--; }
    v = (days209(y, m + 1, 1) + r->mday - 1) * 86400 + (I64)r->hour * 3600 + (I64)r->min * 60 + r->sec;
    if (local) {
        TIME_ZONE_INFORMATION z; int b = zone209(v, 1, &dst);
        if (r->isdst >= 0 && GetTimeZoneInformation(&z) != 0xFFFFFFFFUL && z.StandardDate.wMonth) b = (int)(z.Bias + (r->isdst ? z.DaylightBias : z.StandardBias));     /* the caller knows */
        v += (I64)b * 60;
        if (v >= 0 && v <= TMAX209) { rex__localtime64_s(r, &v); return v; }
    } else if (v >= 0 && v <= TMAX209) { split209(v, r); return v; }
    bad209(EINVAL209);
    return -1;
}
REXAPI I64 C209 rex__mktime64(TM209 *r) { return join209(r, 1); }
REXAPI I64 C209 rex__mkgmtime64(TM209 *r) { return join209(r, 0); }
REXAPI double C209 rex__difftime64(I64 a, I64 b) { return (double)(a - b); }
/* The same with times of 32 bits (Visual C++ 2005; in MSVCRT.DLL since Windows
 * Vista): what is behind 18 January 2038 does not fit and is refused.  86Box
 * and its libraries (MSYS2, 32 bits) are bound to _mkgmtime32 and _putenv_s. */
typedef long T32;
static T32 fit209(I64 v) { if (v < 0 || v > 0x7FFFFFFF) { if (v != -1) bad209(EINVAL209); return -1; } return (T32)v; }
REXAPI T32 C209 rex__time32(T32 *t) { T32 v = fit209(now209() / 1000); if (t) *t = v; return v; }
REXAPI T32 C209 rex__mktime32(TM209 *r) { return fit209(join209(r, 1)); }
REXAPI T32 C209 rex__mkgmtime32(TM209 *r) { return fit209(join209(r, 0)); }
REXAPI double C209 rex__difftime32(T32 a, T32 b) { return (double)a - (double)b; }
REXAPI int C209 rex__gmtime32_s(TM209 *r, const T32 *t) { I64 v = t ? *t : -1; return rex__gmtime64_s(r, t ? &v : NULL); }
REXAPI int C209 rex__localtime32_s(TM209 *r, const T32 *t) { I64 v = t ? *t : -1; return rex__localtime64_s(r, t ? &v : NULL); }
REXAPI TM209 *C209 rex__gmtime32(const T32 *t) { TM209 *b = buf209(); return rex__gmtime32_s(b, t) ? NULL : b; }
REXAPI TM209 *C209 rex__localtime32(const T32 *t) { TM209 *b = buf209(); return rex__localtime32_s(b, t) ? NULL : b; }
/* a variable of the program's own C run time; an empty value removes it */
#define PUTENV209(T, fn, put, len, eq) \
REXAPI int C209 fn(const T *n, const T *v) \
{ \
    typedef int (C209 *P)(const T *); T *b; size_t a, c, i; int r; CRT(P, f, put); \
    if (!n || !v || !*n) return bad209(EINVAL209); \
    a = (size_t)len(n); c = (size_t)len(v); \
    for (i = 0; i < a; i++) if (n[i] == eq) return bad209(EINVAL209); \
    if (!f) return bad209(12); \
    b = (T *)HeapAlloc(GetProcessHeap(), 0, (a + c + 2) * sizeof(T)); if (!b) return bad209(12); \
    memcpy(b, n, a * sizeof(T)); b[a] = eq; memcpy(b + a + 1, v, (c + 1) * sizeof(T)); \
    r = f(b); HeapFree(GetProcessHeap(), 0, b); \
    return r ? *errno209() : 0; \
}
PUTENV209(char, rex__putenv_s, "_putenv", lstrlenA, '=')
PUTENV209(WCHAR, rex__wputenv_s, "_wputenv", lstrlenW, '=')
typedef struct { I64 time; unsigned short ms; short zone, dst; } TIMEB209;
REXAPI void C209 rex__ftime64(TIMEB209 *t)
{
    I64 v = now209(); TIME_ZONE_INFORMATION z; DWORD k = GetTimeZoneInformation(&z);
    if (!t) { bad209(EINVAL209); return; }
    t->time = v / 1000; t->ms = (unsigned short)(v % 1000); t->zone = (short)(k == 0xFFFFFFFFUL ? 0 : z.Bias); t->dst = (short)(k == 2);
}
REXAPI int C209 rex__ftime64_s(TIMEB209 *t) { if (!t) return bad209(EINVAL209); rex__ftime64(t); return 0; }

/* files: 64-bit times and length; _stat64 as Visual C++ lays it out */
typedef struct { unsigned dev; unsigned short ino, mode; short nlink, uid, gid; unsigned rdev; I64 size, atime, mtime, ctime; } STAT209;
static unsigned short mode209(DWORD at, const WCHAR *n)
{
    unsigned short m = at & FILE_ATTRIBUTE_DIRECTORY ? 0x4000 | 0x40 : 0x8000; int k = n ? lstrlenW(n) : 0;
    if (k > 4 && n[k - 4] == '.') {
        WCHAR a = (WCHAR)(n[k - 3] | 32), b = (WCHAR)(n[k - 2] | 32), c = (WCHAR)(n[k - 1] | 32);
        if ((a == 'e' && b == 'x' && c == 'e') || (a == 'c' && b == 'o' && c == 'm') || (a == 'b' && b == 'a' && c == 't') || (a == 'c' && b == 'm' && c == 'd')) m |= 0x40;
    }
    m |= 0x100; if (!(at & FILE_ATTRIBUTE_READONLY)) m |= 0x80;
    return (unsigned short)(m | (m & 0x1C0) >> 3 | (m & 0x1C0) >> 6);                  /* the same for group and others */
}
static int wstat209(const WCHAR *n, STAT209 *s)
{
    WIN32_FIND_DATAW fd; HANDLE h; int k, i; WCHAR w[MAX_PATH + 4]; BOOL ok = FALSE; char a[MAX_PATH * 2];
    if (!n || !s) { bad209(EINVAL209); return -1; }
    k = lstrlenW(n); if (!k || k >= MAX_PATH) { bad209(2); return -1; }
    lstrcpyW(w, n); memset(s, 0, sizeof *s); memset(&fd, 0, sizeof fd);
    for (i = 0; i < k; i++) if (w[i] == '*' || w[i] == '?') { if (!(i == 2 && w[0] == '\\')) { bad209(2); return -1; } }
    while (k > 3 && (w[k - 1] == '\\' || w[k - 1] == '/')) w[--k] = 0;                 /* "folder\" */
    if (GetVersion() & 0x80000000UL) {
        WIN32_FIND_DATAA fa;
        if (WideCharToMultiByte(CP_ACP, 0, w, -1, a, sizeof a, NULL, NULL) && (h = rex_FindFirstFileA(a, &fa)) != INVALID_HANDLE_VALUE) { FindClose(h); memcpy(&fd, &fa, (size_t)((BYTE *)fa.cFileName - (BYTE *)&fa)); ok = TRUE; }
    } else if ((h = rex_FindFirstFileW(w, &fd)) != INVALID_HANDLE_VALUE) { FindClose(h); ok = TRUE; }
    if (!ok) {                                                                        /* the root of a drive has no entry */
        DWORD t; WideCharToMultiByte(CP_ACP, 0, w, -1, a, sizeof a, NULL, NULL); t = GetFileAttributesA(a);
        if (t == 0xFFFFFFFFUL) { bad209(2); return -1; }                               /* ENOENT */
        fd.dwFileAttributes = t; s->mtime = s->atime = s->ctime = days209(1980, 1, 1) * 86400;
    } else { s->mtime = ft209(&fd.ftLastWriteTime); s->atime = fd.ftLastAccessTime.dwHighDateTime ? ft209(&fd.ftLastAccessTime) : s->mtime; s->ctime = fd.ftCreationTime.dwHighDateTime ? ft209(&fd.ftCreationTime) : s->mtime; }
    s->mode = mode209(fd.dwFileAttributes, w); s->nlink = 1; s->size = (I64)fd.nFileSizeHigh << 32 | fd.nFileSizeLow;
    if (w[1] == ':') s->dev = (unsigned)((w[0] | 32) - 'a'); else { WCHAR c[MAX_PATH]; char ca[MAX_PATH]; if (GetVersion() & 0x80000000UL ? GetCurrentDirectoryA(MAX_PATH, ca) && ((c[0] = ca[0]) != 0) : GetCurrentDirectoryW(MAX_PATH, c) != 0) s->dev = (unsigned)((c[0] | 32) - 'a'); }
    s->rdev = s->dev;
    return 0;
}
REXAPI int C209 rex__wstat64(const WCHAR *n, STAT209 *s) { return wstat209(n, s); }
REXAPI int C209 rex__stat64(const char *n, STAT209 *s) { WCHAR w[MAX_PATH + 4]; if (!n || !s) { bad209(EINVAL209); return -1; } if (!MultiByteToWideChar(CP_ACP, 0, n, -1, w, MAX_PATH + 2)) { bad209(2); return -1; } return wstat209(w, s); }
REXAPI int C209 rex__fstat64(int fd, STAT209 *s)
{
    HANDLE h = osf209(fd); BY_HANDLE_FILE_INFORMATION fi; DWORD t;
    if (!s) { bad209(EINVAL209); return -1; }
    memset(s, 0, sizeof *s);
    if (h == INVALID_HANDLE_VALUE) { bad209(9); return -1; }
    t = GetFileType(h) & ~0x8000UL; s->nlink = 1; s->dev = s->rdev = (unsigned)fd;
    if (t == FILE_TYPE_CHAR) { s->mode = 0x2000; return 0; }                            /* _S_IFCHR, _S_IFIFO */
    if (t == FILE_TYPE_PIPE) { DWORD n = 0; s->mode = 0x1000; if (PeekNamedPipe(h, NULL, 0, NULL, &n, NULL)) s->size = n; return 0; }
    if (!GetFileInformationByHandle(h, &fi)) { bad209(9); return -1; }
    s->mode = (unsigned short)(mode209(fi.dwFileAttributes, NULL) & ~0111); s->size = (I64)fi.nFileSizeHigh << 32 | fi.nFileSizeLow; s->dev = s->rdev = 0; s->nlink = (short)fi.nNumberOfLinks;
    s->mtime = ft209(&fi.ftLastWriteTime); s->atime = fi.ftLastAccessTime.dwHighDateTime ? ft209(&fi.ftLastAccessTime) : s->mtime; s->ctime = fi.ftCreationTime.dwHighDateTime ? ft209(&fi.ftCreationTime) : s->mtime;
    return 0;
}
static int touch209(HANDLE h, const I64 *t)
{
    I64 n[2]; FILETIME f[2]; int i;
    if (h == INVALID_HANDLE_VALUE) { DWORD e = GetLastError(); bad209(e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND ? 2 : 13); return -1; }
    if (t) { n[0] = t[0]; n[1] = t[1]; } else n[0] = n[1] = now209() / 1000;
    for (i = 0; i < 2; i++) { I64 v = n[i] * 10000000 + EPOCH209; f[i].dwLowDateTime = (DWORD)v; f[i].dwHighDateTime = (DWORD)(v >> 32); }
    if (!SetFileTime(h, NULL, &f[0], &f[1])) { bad209(EINVAL209); return -1; }
    return 0;
}
REXAPI int C209 rex__futime64(int fd, const I64 *t) { return touch209(osf209(fd), t); }
REXAPI int C209 rex__utime64(const char *n, const I64 *t)
{
    HANDLE h; int r;
    if (!n) { bad209(EINVAL209); return -1; }
    h = rex_CreateFileA(n, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL); r = touch209(h, t); if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    return r;
}
REXAPI int C209 rex__wutime64(const WCHAR *n, const I64 *t)
{
    HANDLE h; int r; char a[MAX_PATH * 2];
    if (!n) { bad209(EINVAL209); return -1; }
    if (GetVersion() & 0x80000000UL) { WideCharToMultiByte(CP_ACP, 0, n, -1, a, sizeof a, NULL, NULL); return rex__utime64(a, t); }
    h = rex_CreateFileW(n, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL); r = touch209(h, t); if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    return r;
}
typedef struct { unsigned attrib; I64 ctime, atime, wtime; unsigned long size; WCHAR name[260]; } FIND209;      /* _wfinddata64i32_t, called _wfindfirst64i32 */
typedef struct { unsigned attrib; I64 ctime, atime, wtime; I64 size; WCHAR name[260]; } FIND64209;                /* __wfinddata64_t */
static void found209(const WIN32_FIND_DATAW *d, FIND64209 *f)
{
    f->attrib = d->dwFileAttributes == FILE_ATTRIBUTE_NORMAL ? 0 : d->dwFileAttributes; f->ctime = d->ftCreationTime.dwHighDateTime ? ft209(&d->ftCreationTime) : -1; f->atime = d->ftLastAccessTime.dwHighDateTime ? ft209(&d->ftLastAccessTime) : -1;
    f->wtime = ft209(&d->ftLastWriteTime); f->size = (I64)d->nFileSizeHigh << 32 | d->nFileSizeLow; lstrcpyW(f->name, d->cFileName);
}
REXAPI LONG_PTR C209 rex__wfindfirst64(const WCHAR *n, FIND64209 *f)
{   /* (_findclose is FindClose: the handle is the system's) */
    WIN32_FIND_DATAW d; HANDLE h;
    if (!n || !f) { bad209(EINVAL209); return -1; }
    h = rex_FindFirstFileW(n, &d); if (h == INVALID_HANDLE_VALUE) { bad209(2); return -1; }
    found209(&d, f);
    return (LONG_PTR)h;
}
REXAPI int C209 rex__wfindnext64(LONG_PTR h, FIND64209 *f)
{
    WIN32_FIND_DATAW d;
    if (!f) { bad209(EINVAL209); return -1; }
    if (!rex_FindNextFileW((HANDLE)h, &d)) { bad209(GetLastError() == ERROR_NO_MORE_FILES ? 2 : EINVAL209); return -1; }
    found209(&d, f);
    return 0;
}

/* ---- the console in UTF-16 --------------------------------------------------------------------------------------------------- */
static WCHAR key209(int echo)
{
    HANDLE h = CreateFileA("CONIN$", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL), o; INPUT_RECORD r; DWORD n, m; WCHAR c = 0; static WCHAR more;
    if (more) { c = more; more = 0; if (h != INVALID_HANDLE_VALUE) CloseHandle(h); return c; }
    if (h == INVALID_HANDLE_VALUE) return 0xFFFF;                                       /* WEOF */
    GetConsoleMode(h, &m); SetConsoleMode(h, 0);
    for (;;) {
        BOOL nine = (GetVersion() & 0x80000000UL) != 0;
        if (!(nine ? ReadConsoleInputA(h, &r, 1, &n) : ReadConsoleInputW(h, &r, 1, &n)) || !n) { c = 0xFFFF; break; }
        if (r.EventType != KEY_EVENT || !r.Event.KeyEvent.bKeyDown) continue;
        if (nine) { char a = r.Event.KeyEvent.uChar.AsciiChar; if (a) { MultiByteToWideChar(CP_OEMCP, 0, &a, 1, &c, 1); break; } }
        else if ((c = r.Event.KeyEvent.uChar.UnicodeChar) != 0) break;
        if (r.Event.KeyEvent.wVirtualKeyCode >= VK_PRIOR && r.Event.KeyEvent.wVirtualKeyCode <= VK_DELETE) { c = 0xE0; more = r.Event.KeyEvent.wVirtualScanCode; break; }     /* arrows and the like: two values */
        if (r.Event.KeyEvent.wVirtualKeyCode >= VK_F1 && r.Event.KeyEvent.wVirtualKeyCode <= VK_F12) { c = 0; more = r.Event.KeyEvent.wVirtualScanCode; break; }
    }
    SetConsoleMode(h, m); CloseHandle(h);
    if (echo && c != 0xFFFF && c) { o = GetStdHandle(STD_OUTPUT_HANDLE); WriteConsoleW(o, &c, 1, &n, NULL); }
    return c;
}
REXAPI WCHAR C209 rex__getwch(void) { return key209(0); }
REXAPI WCHAR C209 rex__getwche(void) { return key209(1); }
static int put209(const WCHAR *s, int k)
{
    HANDLE h = CreateFileA("CONOUT$", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL); DWORD n; BOOL ok;
    if (h == INVALID_HANDLE_VALUE) return 0;
    if (GetVersion() & 0x80000000UL) { char a[512]; int c = WideCharToMultiByte(CP_OEMCP, 0, s, k, a, sizeof a, NULL, NULL); ok = WriteConsoleA(h, a, (DWORD)c, &n, NULL); }
    else ok = WriteConsoleW(h, s, (DWORD)k, &n, NULL);
    CloseHandle(h);
    return ok;
}
REXAPI WCHAR C209 rex__putwch(WCHAR c) { return put209(&c, 1) ? c : 0xFFFF; }
REXAPI int C209 rex__cputws(const WCHAR *s)
{ int k; if (!s) { bad209(EINVAL209); return -1; } k = lstrlenW(s); while (k > 0) { int n = k > 200 ? 200 : k; if (!put209(s, n)) return -1; s += n; k -= n; } return 0; }

/* ---- what the compilers call ------------------------------------------------------------------------------------------------- */
#ifndef _WIN64
/* C++ exceptions of Visual C++ 2005 and later: the same tables as before with
 * two more fields behind them and another mark in front (0x19930522), which
 * the handler of Visual C++ 6 does not take.  It gets a copy with its own
 * mark; the thunk of the program has the address of the table in EAX. */
typedef struct FI209 { struct FI209 *next; const DWORD *of; DWORD t[10]; } FI209;
static FI209 *g_fi209; static CRITICAL_SECTION g_fics209; static LONG g_ficsi209;
PVOID g_cxx209;                                                                       /* MSVCRT's __CxxFrameHandler */
const DWORD *C209 rexsh_cxxinfo(const DWORD *t)
{
    FI209 *f;
    if (!g_cxx209) g_cxx209 = (PVOID)c209("__CxxFrameHandler");
    if ((t[0] & 0x1FFFFFFF) <= 0x19930520) return t;
    rexl_cs_once(&g_ficsi209, &g_fics209);
    EnterCriticalSection(&g_fics209);
    for (f = g_fi209; f && f->of != t; f = f->next) ;
    if (!f && (f = (FI209 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *f)) != NULL) {
        memcpy(f->t, t, 7 * sizeof(DWORD)); f->t[0] = (t[0] & 0xE0000000UL) | 0x19930520UL;
        f->of = t; f->next = g_fi209; g_fi209 = f;
    }
    LeaveCriticalSection(&g_fics209);
    return f ? f->t : t;
}
/* the machine code both compilers get as bytes would hide it; so twice */
int C209 rexsh_callbp(PVOID fn, PVOID ebp, PVOID arg);                                /* fn(arg) in the frame of another function */
void C209 rexsh_unwindto(PVOID frame);                                                /* RtlUnwind (on x86 it comes back; the address is not looked at), which loses EBX, ESI, EDI on Windows NT 3.1 */
#ifdef __WATCOMC__
__declspec(naked) void C209 rex___CxxFrameHandler3(void)
{
    __asm {
        push eax
        call rexsh_cxxinfo
        add esp, 4
        jmp dword ptr [g_cxx209]
    }
}
__declspec(naked) void C209 rex__ftol2(void)
{
    __asm {
        sub esp, 12
        fnstcw [esp + 8]
        mov ax, [esp + 8]
        or ax, 0C00h
        mov [esp + 10], ax
        fldcw [esp + 10]
        fistp qword ptr [esp]
        fldcw [esp + 8]
        mov eax, [esp]
        mov edx, [esp + 4]
        add esp, 12
        ret
    }
}
__declspec(naked) int C209 rexsh_callbp(PVOID fn, PVOID ebp0, PVOID arg)
{
    __asm {
        push ebp
        push ebx
        push esi
        push edi
        mov eax, [esp + 20]
        mov ecx, [esp + 28]
        mov ebp, [esp + 24]
        push ecx
        call eax
        add esp, 4
        pop edi
        pop esi
        pop ebx
        pop ebp
        ret
    }
}
__declspec(naked) void C209 rexsh_unwindto(PVOID frame)
{
    __asm {
        push ebp
        push ebx
        push esi
        push edi
        mov eax, [esp + 20]
        push 0
        push 0
        push 0
        push eax
        call dword ptr RtlUnwind
        pop edi
        pop esi
        pop ebx
        pop ebp
        ret
    }
}
#else
__asm__(".globl _rex___CxxFrameHandler3\n_rex___CxxFrameHandler3:\n\tpushl %eax\n\tcall _rexsh_cxxinfo\n\taddl $4, %esp\n\tjmp *_g_cxx209\n"
        ".globl _rex__ftol2\n_rex__ftol2:\n\tsubl $12, %esp\n\tfnstcw 8(%esp)\n\tmovw 8(%esp), %ax\n\torw $0x0C00, %ax\n\tmovw %ax, 10(%esp)\n\tfldcw 10(%esp)\n"
        "\tfistpll (%esp)\n\tfldcw 8(%esp)\n\tmovl (%esp), %eax\n\tmovl 4(%esp), %edx\n\taddl $12, %esp\n\tret\n"
        ".globl _rexsh_callbp\n_rexsh_callbp:\n\tpushl %ebp\n\tpushl %ebx\n\tpushl %esi\n\tpushl %edi\n\tmovl 20(%esp), %eax\n\tmovl 28(%esp), %ecx\n\tmovl 24(%esp), %ebp\n"
        "\tpushl %ecx\n\tcall *%eax\n\taddl $4, %esp\n\tpopl %edi\n\tpopl %esi\n\tpopl %ebx\n\tpopl %ebp\n\tret\n"
        ".globl _rexsh_unwindto\n_rexsh_unwindto:\n\tpushl %ebp\n\tpushl %ebx\n\tpushl %esi\n\tpushl %edi\n\tmovl 20(%esp), %eax\n\tpushl $0\n\tpushl $0\n\tpushl $0\n\tpushl %eax\n"
        "\tcall _RtlUnwind@16\n\tpopl %edi\n\tpopl %esi\n\tpopl %ebx\n\tpopl %ebp\n\tret\n");
#endif
/* Structured exceptions of Visual C++ 2005 and later: the address of the table
 * is hidden with the program's cookie and the levels count down to -2.  (After
 * Wine's dlls/msvcrt/except_i386.c, LGPL 2.1 or later.)  Each block: the level
 * around it, a filter - none: "finally" - and the code of the handler. */
typedef struct { DWORD gs_off, gs_xor, eh_off, eh_xor; struct { DWORD prev; PVOID filter, handler; } e[1]; } ST4;
typedef struct REG4 { struct REG4 *prev; PVOID handler; DWORD table; DWORD level; DWORD ebp; } REG4;
#define END4 0xFFFFFFFEUL
static void leave4(const ST4 *t, REG4 *f, DWORD to)                                   /* the "finally" blocks up to a level */
{
    while (f->level != END4 && f->level != to) {
        DWORD l = f->level;
        f->level = t->e[l].prev;
        if (!t->e[l].filter) rexsh_callbp(t->e[l].handler, &f->ebp, NULL);
    }
}
REXAPI int C209 rex__except_handler4_common(ULONG *cookie, void (*check)(void), EXCEPTION_RECORD *er, REG4 *f, CONTEXT *ctx, void *disp)
{
    const ST4 *t = (const ST4 *)(ULONG_PTR)(f->table ^ *cookie); EXCEPTION_POINTERS ep; DWORD l; int r;
    (void)check; (void)disp;
    if (er->ExceptionFlags & 6) { leave4(t, f, END4); return 1; }                     /* unwinding.  ExceptionContinueSearch */
    ep.ExceptionRecord = er; ep.ContextRecord = ctx;
    ((PVOID *)f)[-1] = &ep;                                                           /* where GetExceptionInformation looks */
    for (l = f->level; l != END4; l = t->e[l].prev) {
        if (!t->e[l].filter) continue;
        r = rexsh_callbp(t->e[l].filter, &f->ebp, &ep);
        if (r < 0) return 0;                                                          /* ExceptionContinueExecution */
        if (r > 0) {
            rexsh_unwindto(f);
            leave4(t, f, l);
            f->level = t->e[l].prev;
            rexsh_callbp(t->e[l].handler, &f->ebp, NULL);                             /* (it takes its own stack and goes on in its function) */
        }
    }
    return 1;
}
#else                                                                                 /* (64-bit programs are never bound to these) */
REXAPI void C209 rex___CxxFrameHandler3(void) { ExitProcess(0xC0000139UL); }
REXAPI void C209 rex__except_handler4_common(void) { ExitProcess(0xC0000139UL); }
REXAPI void C209 rex__ftol2(void) { ExitProcess(0xC0000139UL); }
#endif
