/*
 * wprog.h - what the programs of runtime/cmd use of a newer C library, included before their sources (tools/mkwine.sh, mkprog)
 * by the Retro Driver Consortium (initial development: ages2001)
 */
#ifndef REX_WPROG_H
#define REX_WPROG_H
#include <stdarg.h>
#include <windef.h>
#include <winbase.h>
#include <string.h>
#include <wchar.h>
#include <errno.h>

/* wcstok with a place of its own to remember (C99) */
static inline WCHAR *rxp_wcstok(WCHAR *s, const WCHAR *d, WCHAR **next)
{
    if (!s && !(s = *next)) return NULL;
    while (*s && wcschr(d, *s)) s++;
    if (!*s) { *next = NULL; return NULL; }
    for (*next = s; **next && !wcschr(d, **next); (*next)++) ;
    if (**next) *(*next)++ = 0; else *next = NULL;
    return s;
}
#define wcstok rxp_wcstok
/* the two that cut (count: _TRUNCATE) or stop at count characters */
static inline int rxp_wcsncpy_s(WCHAR *d, size_t cap, const WCHAR *s, size_t n)
{
    size_t i;
    if (!d || !cap) return 22;
    for (i = 0; i < cap - 1 && i < n && s[i]; i++) d[i] = s[i];
    d[i] = 0;
    return 0;
}
static inline int rxp_wcsncat_s(WCHAR *d, size_t cap, const WCHAR *s, size_t n) { size_t l = wcslen(d); return l < cap ? rxp_wcsncpy_s(d + l, cap - l, s, n) : 22; }
/* Windows XP's MSVCRT has it; REG.EXE started directly on Windows NT 3.51 with version 6.10 did not load ("entry point not found") */
static inline unsigned __int64 rxp_wcstoui64(const WCHAR *s, WCHAR **end, int base)
{
    const WCHAR *b = s, *p = s; unsigned __int64 v = 0; int neg = 0, any = 0, over = 0;
    while (*p == ' ' || (*p >= 9 && *p <= 13)) p++;
    if (*p == '-' || *p == '+') neg = *p++ == '-';
    if ((!base || base == 16) && p[0] == '0' && (p[1] == 'x' || p[1] == 'X') &&
        ((p[2] >= '0' && p[2] <= '9') || ((p[2] | 32) >= 'a' && (p[2] | 32) <= 'f'))) { p += 2; base = 16; }
    if (!base) base = *p == '0' ? 8 : 10;
    for (;; p++)
    {
        unsigned d = *p >= '0' && *p <= '9' ? *p - '0' : (*p | 32) >= 'a' && (*p | 32) <= 'z' && *p < 128 ? (*p | 32) - 'a' + 10 : 99;
        unsigned __int64 lo, hi;
        if (d >= (unsigned)base) break;
        lo = (v & 0xffffffff) * base + d; hi = (v >> 32) * base + (lo >> 32);       /* (no 64-bit division) */
        if (hi >> 32) over = 1;
        v = hi << 32 | (lo & 0xffffffff); any = 1;
    }
    if (end) *end = (WCHAR *)(any ? p : b);
    if (over) errno = ERANGE;
    return over ? ~(unsigned __int64)0 : neg ? 0 - v : v;
}
#define _wcstoui64 rxp_wcstoui64
#define wcsncpy_s rxp_wcsncpy_s
#define wcsncat_s rxp_wcsncat_s
#endif
