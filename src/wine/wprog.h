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
#define wcsncpy_s rxp_wcsncpy_s
#define wcsncat_s rxp_wcsncat_s
#endif
