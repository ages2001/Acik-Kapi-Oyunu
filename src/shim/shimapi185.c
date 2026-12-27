/*
 * shimapi185.c - RetroExtender shim: wsprintf and wvsprintf with the formats
 *                of later systems
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * USER32's wsprintf family learned %p, %I64d / %I64u / %I64x, %I32d and %Id
 * with Windows 2000 / XP.  Older ones print the letters (measured on NT 3.1:
 * "0x%p" gives "0xp" - Notepad++ reported "Exception address: 0xp"), and with
 * %I64d every argument after it is read from the wrong place.  NT 3.1 also
 * faults on a NULL for %s, which later ones print as "(null)".
 *
 * The rules are USER32's as NT 3.1's own function shows them for the formats it
 * knows (src/test/wsptest.c prints the same for both): at most
 * 1023 characters, and 1024 is the answer when that was not enough; flags - #
 * in any order, then 0, width, precision; sizes l h w (for text; numbers are 32
 * bits whatever they say), I64 I32 I; types c C d i u x X s S p, any other
 * character stands for itself.  "0" fills texts too, but not numbers with a
 * precision or a "-"; the 0x of "#" is not part of the width.  %p is eight
 * upper-case hexadecimal digits, sixteen in 64-bit programs.  A %s whose
 * address is no memory gives an empty result and 0, as on Windows 95 (KERNEL32
 * bffa66ee: the whole function stands in a __try); the GTA 2 demo reports its
 * slow pictures with "Process <%s> took %d" and only the number.  Bound where the
 * system's function fails the test in src/common/rexhost.h (rexh_wsprintf).
 */
#include <windows.h>
#include <string.h>
#include <stdarg.h>
#include "rex.h"
#include "shimhost.h"

#define REXAPI
#ifdef __WATCOMC__
typedef unsigned __int64 U185; typedef __int64 S185;
#else
typedef unsigned long long U185; typedef long long S185;
#endif

/* the output: narrow or wide, 1023 characters */
typedef struct { char *a; WCHAR *w; int n, full; } OUT185;
static void put185(OUT185 *o, WCHAR c)
{
    if (o->n >= 1023) { o->full = 1; return; }
    if (o->w) o->w[o->n++] = c;
    else if (c < 0x80) o->a[o->n++] = (char)c;
    else {
        char b[4]; int k = WideCharToMultiByte(CP_ACP, 0, &c, 1, b, sizeof b, NULL, NULL), i;
        for (i = 0; i < k && o->n < 1023; i++) o->a[o->n++] = b[i];
    }
}
static void raw185(OUT185 *o, char c) { if (o->n < 1023) { if (o->w) o->w[o->n++] = (BYTE)c; else o->a[o->n++] = c; } else o->full = 1; }
static void pad185(OUT185 *o, char c, int n) { while (n-- > 0) raw185(o, c); }

/* the length of a text, at most prec characters; -1: there is no memory at it */
static int len185(const void *s, int w, int prec)
{
    const char *p = (const char *)s; int n = 0, z = w ? 2 : 1;
    for (; prec < 0 || n < prec; n++, p += z) {
        if ((!n || ((ULONG_PTR)p & 0xFFF) < (ULONG_PTR)z) && IsBadReadPtr(p, (UINT)z)) return -1;
        if (w ? !*(const WCHAR *)p : !*p) break;
    }
    return n;
}
static int format185(char *oa, WCHAR *ow, const void *f, va_list ap)
{
    const char *a = (const char *)f; const WCHAR *w = (const WCHAR *)f; int i = 0, wide = ow != NULL; OUT185 o;
#define CH(k) (wide ? w[k] : (WCHAR)(BYTE)a[k])
    o.a = oa; o.w = ow; o.n = o.full = 0;
    while (CH(i)) {
        int left = 0, alt = 0, width = 0, prec = -1, big = 0, isw = wide, setw = 0; WCHAR c; char fill = ' ';
        if (CH(i) != '%') { if (wide) put185(&o, w[i]); else raw185(&o, a[i]); i++; continue; }
        i++;
        for (; CH(i) == '-' || CH(i) == '#'; i++) if (CH(i) == '-') left = 1; else alt = 1;
        if (CH(i) == '0') { fill = '0'; i++; }
        while (CH(i) >= '0' && CH(i) <= '9') width = width * 10 + (CH(i++) - '0');
        if (CH(i) == '.') { i++; prec = 0; while (CH(i) >= '0' && CH(i) <= '9') prec = prec * 10 + (CH(i++) - '0'); }
        if (CH(i) == 'I') {
            i++;
            if (CH(i) == '6' && CH(i + 1) == '4') { big = 1; i += 2; }
            else if (CH(i) == '3' && CH(i + 1) == '2') i += 2;
            else big = sizeof(void *) == 8;
        }
        else if (CH(i) == 'l') { i++; isw = 1; setw = 1; }
        else if (CH(i) == 'w') { i++; isw = 1; setw = 1; }
        else if (CH(i) == 'h') { i++; isw = 0; setw = 1; }
        c = CH(i);
        if (!c) break;
        i++;
        if ((c == 'S' || c == 'C') && !setw) isw = !wide;
        switch (c) {
        case 'c': case 'C': {
            WCHAR v = (WCHAR)va_arg(ap, int);
            if (!left) pad185(&o, fill, width - 1);
            if (isw) put185(&o, v); else if (wide) { char n = (char)v; WCHAR x = 0; MultiByteToWideChar(CP_ACP, 0, &n, 1, &x, 1); put185(&o, x); } else raw185(&o, (char)v);
            if (left) pad185(&o, fill, width - 1);
            break; }
        case 's': case 'S': {
            const void *s = va_arg(ap, const void *); int n, k;
            if (!s) { s = isw ? (const void *)L"(null)" : (const void *)"(null)"; }
            n = len185(s, isw, prec);
            if (n < 0) { if (ow) ow[0] = 0; else oa[0] = 0; return 0; }
            if (!left) pad185(&o, fill, width - n);
            if (isw) for (k = 0; k < n; k++) put185(&o, ((const WCHAR *)s)[k]);
            else if (!wide) for (k = 0; k < n; k++) raw185(&o, ((const char *)s)[k]);
            else for (k = 0; k < n; ) {                     /* a character may have two bytes */
                int b = IsDBCSLeadByte((BYTE)((const char *)s)[k]) && k + 1 < n ? 2 : 1; WCHAR x = 0;
                MultiByteToWideChar(CP_ACP, 0, (const char *)s + k, b, &x, 1); put185(&o, x); k += b;
            }
            if (left) pad185(&o, fill, width - n);
            break; }
        case 'd': case 'i': case 'u': case 'x': case 'X': case 'p': {
            U185 v; char num[32]; int n = 0, neg = 0, zeros, base = c == 'x' || c == 'X' || c == 'p' ? 16 : 10;
            if (c == 'p') { v = (U185)va_arg(ap, ULONG_PTR); width = 2 * (int)sizeof(void *); fill = '0'; }
            else if (big) v = va_arg(ap, U185);
            else { DWORD d = va_arg(ap, DWORD); v = c == 'd' || c == 'i' ? (U185)(S185)(LONG)d : (U185)d; }
            if ((c == 'd' || c == 'i') && (S185)v < 0) { neg = 1; v = (U185)0 - v; }
            do { int d = (int)(v % (unsigned)base); num[n++] = (char)(d < 10 ? '0' + d : (c == 'x' ? 'a' : 'A') + d - 10); v /= (unsigned)base; } while (v && n < 31);
            zeros = prec > n ? prec - n : 0;
            width -= n + zeros + neg;
            if (left || prec >= 0) fill = ' ';
            if (!left && fill == ' ') pad185(&o, ' ', width);
            if (alt && base == 16) { raw185(&o, '0'); raw185(&o, c == 'x' ? 'x' : 'X'); }
            if (neg) raw185(&o, '-');
            if (!left && fill == '0') pad185(&o, '0', width);
            pad185(&o, '0', zeros);
            while (n) raw185(&o, num[--n]);
            if (left) pad185(&o, ' ', width);
            break; }
        default:                                             /* %% and what is no format */
            if (wide) put185(&o, c); else raw185(&o, (char)c);
        }
    }
#undef CH
    if (ow) ow[o.n] = 0; else oa[o.n] = 0;
    return o.full ? 1024 : o.n;
}
REXAPI int WINAPI rex_wvsprintfA(LPSTR out, LPCSTR f, va_list ap) { return format185(out, NULL, f, ap); }
REXAPI int WINAPI rex_wvsprintfW(LPWSTR out, LPCWSTR f, va_list ap) { return format185(NULL, out, f, ap); }
REXAPI int __cdecl rex_wsprintfA(LPSTR out, LPCSTR f, ...)
{ va_list ap; int r; va_start(ap, f); r = rex_wvsprintfA(out, f, ap); va_end(ap); return r; }
REXAPI int __cdecl rex_wsprintfW(LPWSTR out, LPCWSTR f, ...)
{ va_list ap; int r; va_start(ap, f); r = rex_wvsprintfW(out, f, ap); va_end(ap); return r; }

/* rexhost.h's twin */
int rexsh_wsprintf_override(const char *name)
{
    static int old = -1;
    if (name[0] != 'w' || (rexl_ncmp(name, "wsprintfA") && rexl_ncmp(name, "wsprintfW") && rexl_ncmp(name, "wvsprintfA") && rexl_ncmp(name, "wvsprintfW"))) return 0;
    if (old < 0) { char b[40]; b[0] = 0; wsprintfA(b, "%p", (void *)0x12AB); old = lstrlenA(b) < 8; }
    return old;
}
