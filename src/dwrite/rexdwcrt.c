/*
 * rexdwcrt.c - RetroExtender DirectWrite (REXDW.DLL): the C library it needs, and its entry point
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * REXDW.DLL must load on every Windows from NT 3.1 and 95 on.  Those have
 * no common C runtime DLL (NT 3.1: CRTDLL only; msvcrt.dll came later and
 * lacks newer names; the Universal CRT needs XP SP2).  So the DLL brings the
 * few C functions Wine's dwrite and FreeType use, and imports only KERNEL32,
 * GDI32, USER32 and ADVAPI32.  It is linked with -nostdlib; this file also
 * holds the DLL entry point.
 *
 * Compile with -fno-builtin -fno-tree-loop-distribute-patterns (the mem*
 * functions must not be turned into calls to themselves).
 */
#include <windows.h>
#include <stddef.h>
#include <stdarg.h>

/* ---- memory -------------------------------------------------------- */

void *malloc(size_t n)             { return HeapAlloc(GetProcessHeap(), 0, n ? n : 1); }
void  free(void *p)                { if (p) HeapFree(GetProcessHeap(), 0, p); }
void *calloc(size_t a, size_t b)
{
    size_t n = a * b;
    if (b && n / b != a) return NULL;
    return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n ? n : 1);
}
void *realloc(void *p, size_t n)
{
    if (!p) return malloc(n);
    if (!n) { free(p); return NULL; }
    return HeapReAlloc(GetProcessHeap(), 0, p, n);
}

void *memcpy(void *d, const void *s, size_t n)
{
    unsigned char *a = d; const unsigned char *b = s;
    while (n--) *a++ = *b++;
    return d;
}
void *memmove(void *d, const void *s, size_t n)
{
    unsigned char *a = d; const unsigned char *b = s;
    if (a <= b || a >= b + n) while (n--) *a++ = *b++;
    else { a += n; b += n; while (n--) *--a = *--b; }
    return d;
}
void *memset(void *d, int c, size_t n)
{
    unsigned char *a = d;
    while (n--) *a++ = (unsigned char)c;
    return d;
}
int memcmp(const void *x, const void *y, size_t n)
{
    const unsigned char *a = x, *b = y;
    for (; n--; a++, b++) if (*a != *b) return *a < *b ? -1 : 1;
    return 0;
}
void *memchr(const void *s, int c, size_t n)
{
    const unsigned char *a = s;
    for (; n--; a++) if (*a == (unsigned char)c) return (void *)a;
    return NULL;
}

/* ---- narrow strings ------------------------------------------------- */

size_t strlen(const char *s) { const char *p = s; while (*p) p++; return (size_t)(p - s); }
int strcmp(const char *a, const char *b)
{
    for (; *a && *a == *b; a++, b++) ;
    return (unsigned char)*a < (unsigned char)*b ? -1 : (unsigned char)*a > (unsigned char)*b;
}
int strncmp(const char *a, const char *b, size_t n)
{
    for (; n && *a && *a == *b; a++, b++, n--) ;
    if (!n) return 0;
    return (unsigned char)*a < (unsigned char)*b ? -1 : (unsigned char)*a > (unsigned char)*b;
}
char *strcpy(char *d, const char *s) { char *r = d; while ((*d++ = *s++)) ; return r; }
char *strncpy(char *d, const char *s, size_t n)
{
    char *r = d;
    for (; n && *s; n--) *d++ = *s++;
    for (; n; n--) *d++ = 0;
    return r;
}
char *strcat(char *d, const char *s) { strcpy(d + strlen(d), s); return d; }
char *strchr(const char *s, int c)
{
    for (;; s++) { if (*s == (char)c) return (char *)s; if (!*s) return NULL; }
}
char *strrchr(const char *s, int c)
{
    const char *r = NULL;
    for (;; s++) { if (*s == (char)c) r = s; if (!*s) return (char *)r; }
}
char *strstr(const char *h, const char *n)
{
    size_t l = strlen(n);
    if (!l) return (char *)h;
    for (; *h; h++) if (*h == *n && !strncmp(h, n, l)) return (char *)h;
    return NULL;
}

static int digit_of(int c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'z') return c - 'a' + 10;
    if (c >= 'A' && c <= 'Z') return c - 'A' + 10;
    return 99;
}
unsigned long strtoul(const char *s, char **end, int base)
{
    const char *p = s, *start; unsigned long v = 0; int neg = 0, d, over = 0;
    while (*p == ' ' || (*p >= 9 && *p <= 13)) p++;
    if (*p == '+' || *p == '-') neg = *p++ == '-';
    if ((base == 0 || base == 16) && p[0] == '0' && (p[1] == 'x' || p[1] == 'X') && digit_of(p[2]) < 16) { p += 2; base = 16; }
    else if (base == 0) base = *p == '0' ? 8 : 10;
    for (start = p; (d = digit_of(*p)) < base; p++) {
        if (v > (0xFFFFFFFFUL - (unsigned long)d) / (unsigned long)base) over = 1;
        v = v * (unsigned long)base + (unsigned long)d;
    }
    if (end) *end = (char *)(p == start ? s : p);
    if (over) return 0xFFFFFFFFUL;
    return neg ? (unsigned long)(0 - v) : v;
}
long strtol(const char *s, char **end, int base)
{
    const char *p = s; int neg; unsigned long v;
    while (*p == ' ' || (*p >= 9 && *p <= 13)) p++;
    neg = *p == '-';
    v = strtoul(*p == '-' || *p == '+' ? p + 1 : p, end, base);
    if (end && *end == (*p == '-' || *p == '+' ? p + 1 : p)) *end = (char *)s;
    if (neg) return v > 0x80000000UL ? (long)0x80000000UL : -(long)v;
    return v > 0x7FFFFFFFUL ? 0x7FFFFFFFL : (long)v;
}
char *getenv(const char *name) { (void)name; return NULL; }      /* FreeType's FREETYPE_PROPERTIES: not used */

/* ---- wide strings ---------------------------------------------------- */

size_t wcslen(const wchar_t *s) { const wchar_t *p = s; while (*p) p++; return (size_t)(p - s); }
wchar_t *wcscpy(wchar_t *d, const wchar_t *s) { wchar_t *r = d; while ((*d++ = *s++)) ; return r; }
wchar_t *wcscat(wchar_t *d, const wchar_t *s) { wcscpy(d + wcslen(d), s); return d; }
int wcscmp(const wchar_t *a, const wchar_t *b)
{
    for (; *a && *a == *b; a++, b++) ;
    return *a < *b ? -1 : *a > *b;
}
wchar_t *wcschr(const wchar_t *s, wchar_t c)
{
    for (;; s++) { if (*s == c) return (wchar_t *)s; if (!*s) return NULL; }
}
/* simple case folding: ASCII, Latin-1, Greek and Cyrillic capitals (font
 * family names are compared with it; the system's own tables are no help
 * here, Windows 95's wide-character ones are stubs) */
static wchar_t fold(wchar_t c)
{
    if (c < 0x80) return (wchar_t)(c >= 'A' && c <= 'Z' ? c + 32 : c);
    if (c >= 0xC0 && c <= 0xDE && c != 0xD7) return (wchar_t)(c + 32);
    if (c >= 0x391 && c <= 0x3A9 && c != 0x3A2) return (wchar_t)(c + 32);
    if (c >= 0x410 && c <= 0x42F) return (wchar_t)(c + 32);
    if (c >= 0x400 && c <= 0x40F) return (wchar_t)(c + 80);
    return c;
}
int _wcsicmp(const wchar_t *a, const wchar_t *b)
{
    for (; *a && fold(*a) == fold(*b); a++, b++) ;
    return fold(*a) < fold(*b) ? -1 : fold(*a) > fold(*b);
}
int _wcsnicmp(const wchar_t *a, const wchar_t *b, size_t n)
{
    for (; n && *a && fold(*a) == fold(*b); a++, b++, n--) ;
    if (!n) return 0;
    return fold(*a) < fold(*b) ? -1 : fold(*a) > fold(*b);
}
wchar_t *_wcslwr(wchar_t *s) { wchar_t *p; for (p = s; *p; p++) *p = fold(*p); return s; }
wchar_t *_wcsdup(const wchar_t *s)
{
    size_t n = (wcslen(s) + 1) * sizeof(wchar_t); wchar_t *r = malloc(n);
    if (r) memcpy(r, s, n);
    return r;
}
int      wcsicmp(const wchar_t *a, const wchar_t *b)            { return _wcsicmp(a, b); }
int      wcsnicmp(const wchar_t *a, const wchar_t *b, size_t n) { return _wcsnicmp(a, b, n); }
wchar_t *wcslwr(wchar_t *s)                                     { return _wcslwr(s); }
wchar_t *wcsdup(const wchar_t *s)                               { return _wcsdup(s); }

int iswctype(unsigned short c, unsigned short type)
{
    unsigned short t = 0;
    if (c == 0x20 || (c >= 9 && c <= 13) || c == 0x85 || c == 0xA0 || c == 0x1680 || (c >= 0x2000 && c <= 0x200A) ||
        c == 0x2028 || c == 0x2029 || c == 0x202F || c == 0x205F || c == 0x3000) t |= 0x8;      /* _SPACE */
    if (c >= '0' && c <= '9') t |= 0x4 | 0x80;                                                  /* _DIGIT, _HEX */
    if (c >= 'A' && c <= 'Z') t |= 0x1 | 0x100 | (c <= 'F' ? 0x80 : 0);                         /* _UPPER, _ALPHA */
    if (c >= 'a' && c <= 'z') t |= 0x2 | 0x100 | (c <= 'f' ? 0x80 : 0);                         /* _LOWER, _ALPHA */
    if (c == 0x20 || c == 9) t |= 0x40;                                                         /* _BLANK */
    if (c < 0x20 || c == 0x7F) t |= 0x20;                                                       /* _CONTROL */
    if (c > 0x20 && c < 0x7F && !(t & (0x4 | 0x100))) t |= 0x10;                                /* _PUNCT */
    return t & type;
}

/* the two formats dwrite prints: L"W%d" and L"EUDC\\%u" (also %x %c %s %%) */
int rexdw_swprintf(wchar_t *buf, size_t cap, const wchar_t *fmt, ...)
{
    va_list ap; size_t n = 0;
    if (!cap) return -1;
    va_start(ap, fmt);
    for (; *fmt; fmt++) {
        wchar_t tmp[16]; int k = 0;
        if (*fmt != '%') { if (n + 1 < cap) buf[n] = *fmt; n++; continue; }
        fmt++;
        if (*fmt == 'd' || *fmt == 'u' || *fmt == 'x') {
            unsigned int v = va_arg(ap, unsigned int), base = *fmt == 'x' ? 16 : 10; int neg = 0;
            if (*fmt == 'd' && (int)v < 0) { neg = 1; v = 0 - v; }
            do { unsigned int d = v % base; tmp[k++] = (wchar_t)(d < 10 ? '0' + d : 'a' + d - 10); v /= base; } while (v);
            if (neg) tmp[k++] = '-';
            while (k) { if (n + 1 < cap) buf[n] = tmp[k - 1]; n++; k--; }
        } else if (*fmt == 's') {
            const wchar_t *s = va_arg(ap, const wchar_t *);
            for (; s && *s; s++) { if (n + 1 < cap) buf[n] = *s; n++; }
        } else if (*fmt == 'c') {
            wchar_t c = (wchar_t)va_arg(ap, int);
            if (n + 1 < cap) buf[n] = c;
            n++;
        } else if (*fmt) {
            if (n + 1 < cap) buf[n] = *fmt;
            n++;
        } else break;
    }
    va_end(ap);
    buf[n < cap ? n : cap - 1] = 0;
    return n < cap ? (int)n : -1;
}

/* ---- text formatting for the trace file (rexdw.c) -------------------- *
 * printf as Wine's TRACE lines use it: flags # 0 - + space, width and
 * precision (also *), sizes hh h l ll z I64, conversions d i u x X p c s S
 * (%ls, %S: UTF-16, shown as ASCII with \x escapes) e f g %.  Floating
 * point is printed without the C library: %f and %g as fixed notation with
 * the precision asked for (6 by default), %e as d.ddd...e+dd. */
static size_t fmt_put(char *buf, size_t cap, size_t n, char c) { if (n + 1 < cap) buf[n] = c; return n + 1; }
static size_t fmt_fixed(char *buf, size_t cap, size_t n, double v, int prec)
{
    unsigned __int64 ip; double fr; char tmp[24]; int k = 0, i;
    if (v >= 1.8e19) { const char *b = "(big)"; while (*b) n = fmt_put(buf, cap, n, *b++); return n; }
    ip = (unsigned __int64)v; fr = v - (double)ip;
    { double r = 0.5; for (i = 0; i < prec; i++) r /= 10.0; fr += r; if (fr >= 1.0) { ip++; fr -= 1.0; } }
    do { tmp[k++] = (char)('0' + (int)(ip % 10)); ip /= 10; } while (ip);
    while (k) n = fmt_put(buf, cap, n, tmp[--k]);
    if (prec > 0) {
        n = fmt_put(buf, cap, n, '.');
        for (i = 0; i < prec; i++) { int d; fr *= 10.0; d = (int)fr; if (d > 9) d = 9; fr -= d; n = fmt_put(buf, cap, n, (char)('0' + d)); }
    }
    return n;
}
int rexdw_vsnprintf(char *buf, size_t cap, const char *fmt, va_list ap)
{
    size_t n = 0;
    if (!cap) return 0;
    for (; *fmt; fmt++) {
        int left = 0, zero = 0, alt = 0, plus = 0, width = 0, prec = -1, size = 0;   /* size: 1 l, 2 ll/I64, -1 h */
        char tmp[72]; size_t start; int len, pad;
        if (*fmt != '%') { n = fmt_put(buf, cap, n, *fmt); continue; }
        fmt++;
        for (;; fmt++) {
            if (*fmt == '-') left = 1; else if (*fmt == '0') zero = 1; else if (*fmt == '#') alt = 1;
            else if (*fmt == '+') plus = '+'; else if (*fmt == ' ') { if (!plus) plus = ' '; } else break;
        }
        if (*fmt == '*') { width = va_arg(ap, int); if (width < 0) { left = 1; width = -width; } fmt++; }
        else while (*fmt >= '0' && *fmt <= '9') width = width * 10 + (*fmt++ - '0');
        if (*fmt == '.') {
            fmt++; prec = 0;
            if (*fmt == '*') { prec = va_arg(ap, int); fmt++; }
            else while (*fmt >= '0' && *fmt <= '9') prec = prec * 10 + (*fmt++ - '0');
        }
        for (;; fmt++) {
            if (*fmt == 'l') size = size == 1 ? 2 : 1; else if (*fmt == 'h') size = -1;
            else if (*fmt == 'z' || *fmt == 't') size = sizeof(size_t) == 8 ? 2 : 0;
            else if (*fmt == 'I' && fmt[1] == '6' && fmt[2] == '4') { size = 2; fmt += 2; }
            else if (*fmt == 'I' && fmt[1] == '3' && fmt[2] == '2') { size = 0; fmt += 2; }
            else if (*fmt == 'w') size = 1;
            else break;
        }
        if (!*fmt) break;
        start = n; len = 0;
        switch (*fmt) {
        case 'd': case 'i': case 'u': case 'x': case 'X': case 'p': {
            unsigned __int64 v; int neg = 0, base = 10, k = 0; const char *dig = *fmt == 'X' ? "0123456789ABCDEF" : "0123456789abcdef";
            if (*fmt == 'p') { v = (unsigned __int64)(size_t)va_arg(ap, void *); base = 16; if (prec < 0) prec = 2 * (int)sizeof(void *); }
            else if (*fmt == 'd' || *fmt == 'i') {
                __int64 sv = size == 2 ? va_arg(ap, __int64) : (__int64)va_arg(ap, int);
                if (sv < 0) { neg = 1; v = (unsigned __int64)0 - (unsigned __int64)sv; } else v = (unsigned __int64)sv;
            } else {
                v = size == 2 ? va_arg(ap, unsigned __int64) : (unsigned __int64)va_arg(ap, unsigned int);
                if (*fmt != 'u') base = 16;
            }
            do { tmp[k++] = dig[v % base]; v /= base; } while (v && k < 40);
            while (k < prec && k < 40) tmp[k++] = '0';
            if (zero && !left && prec < 0) { int w = width - (neg || plus ? 1 : 0) - (alt && base == 16 ? 2 : 0); while (k < w && k < 60) tmp[k++] = '0'; }
            if (alt && base == 16) { tmp[k++] = *fmt == 'X' ? 'X' : 'x'; tmp[k++] = '0'; }
            if (neg) tmp[k++] = '-'; else if (plus && (*fmt == 'd' || *fmt == 'i')) tmp[k++] = (char)plus;
            len = k;
            if (!left) for (pad = width - len; pad > 0; pad--) n = fmt_put(buf, cap, n, ' ');
            while (k) n = fmt_put(buf, cap, n, tmp[--k]);
            break; }
        case 'c': {
            int c = va_arg(ap, int); len = 1;
            if (!left) for (pad = width - len; pad > 0; pad--) n = fmt_put(buf, cap, n, ' ');
            n = fmt_put(buf, cap, n, (char)c);
            break; }
        case 's': case 'S': {
            if ((*fmt == 's' && size != 1) ) {
                const char *s = va_arg(ap, const char *); if (!s) s = "(null)";
                while (s[len] && (prec < 0 || len < prec)) len++;
                if (!left) for (pad = width - len; pad > 0; pad--) n = fmt_put(buf, cap, n, ' ');
                for (pad = 0; pad < len; pad++) n = fmt_put(buf, cap, n, s[pad]);
            } else {
                const wchar_t *s = va_arg(ap, const wchar_t *); static const wchar_t nul[] = { '(','n','u','l','l',')',0 };
                if (!s) s = nul;
                while (s[len] && (prec < 0 || len < prec)) len++;
                if (!left) for (pad = width - len; pad > 0; pad--) n = fmt_put(buf, cap, n, ' ');
                for (pad = 0; pad < len; pad++) n = fmt_put(buf, cap, n, s[pad] < 127 && s[pad] >= 32 ? (char)s[pad] : '?');
            }
            break; }
        case 'e': case 'E': case 'f': case 'F': case 'g': case 'G': {
            double v = va_arg(ap, double); size_t n0;
            if (prec < 0) prec = 6;
            if (v != v) { const char *b = "nan"; while (*b) n = fmt_put(buf, cap, n, *b++); len = 3; break; }
            if (v < 0) { n = fmt_put(buf, cap, n, '-'); v = -v; } else if (plus) n = fmt_put(buf, cap, n, (char)plus);
            n0 = n;
            if (*fmt == 'e' || *fmt == 'E') {
                int ex = 0;
                if (v != 0.0) { while (v >= 10.0 && ex < 400) { v /= 10.0; ex++; } while (v < 1.0 && ex > -400) { v *= 10.0; ex--; } }
                n = fmt_fixed(buf, cap, n, v, prec);
                n = fmt_put(buf, cap, n, *fmt); n = fmt_put(buf, cap, n, ex < 0 ? '-' : '+'); if (ex < 0) ex = -ex;
                if (ex >= 100) n = fmt_put(buf, cap, n, (char)('0' + ex / 100));
                n = fmt_put(buf, cap, n, (char)('0' + ex / 10 % 10)); n = fmt_put(buf, cap, n, (char)('0' + ex % 10));
            } else n = fmt_fixed(buf, cap, n, v, prec);
            len = (int)(n - n0);
            break; }
        case '%': n = fmt_put(buf, cap, n, '%'); len = 1; break;
        default:  n = fmt_put(buf, cap, n, '%'); n = fmt_put(buf, cap, n, *fmt); len = 2; break;
        }
        if (left) for (pad = width - (int)(n - start); pad > 0; pad--) n = fmt_put(buf, cap, n, ' ');
        (void)len;
    }
    buf[n < cap ? n : cap - 1] = 0;
    return (int)n;
}

/* ---- searching and sorting ------------------------------------------- */

void *bsearch(const void *key, const void *base, size_t n, size_t size, int (*cmp)(const void *, const void *))
{
    size_t lo = 0, hi = n;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2; const void *p = (const char *)base + mid * size; int c = cmp(key, p);
        if (!c) return (void *)p;
        if (c < 0) hi = mid; else lo = mid + 1;
    }
    return NULL;
}

static void swap_bytes(char *a, char *b, size_t size)
{
    while (size--) { char t = *a; *a++ = *b; *b++ = t; }
}
static void sift(char *base, size_t start, size_t n, size_t size, int (*cmp)(const void *, const void *))
{
    size_t root = start, child;
    while ((child = 2 * root + 1) < n) {
        if (child + 1 < n && cmp(base + child * size, base + (child + 1) * size) < 0) child++;
        if (cmp(base + root * size, base + child * size) >= 0) return;
        swap_bytes(base + root * size, base + child * size, size);
        root = child;
    }
}
void qsort(void *base, size_t n, size_t size, int (*cmp)(const void *, const void *))     /* heap sort */
{
    char *b = base; size_t i;
    if (n < 2 || !size) return;
    for (i = n / 2; i-- > 0; ) sift(b, i, n, size, cmp);
    for (i = n - 1; i > 0; i--) { swap_bytes(b, b + i * size, size); sift(b, 0, i, size, cmp); }
}

/* ---- arithmetic ------------------------------------------------------- */

float floorf(float x)
{
    int i; float f;
    if (x != x || x >= 8388608.0f || x <= -8388608.0f) return x;      /* NaN, or already whole */
    i = (int)x; f = (float)i;
    return f > x ? f - 1.0f : f;
}
float ceilf(float x)
{
    int i; float f;
    if (x != x || x >= 8388608.0f || x <= -8388608.0f) return x;
    i = (int)x; f = (float)i;
    return f < x ? f + 1.0f : f;
}
double floor(double x)
{
    double f;
    if (x != x || x >= 4503599627370496.0 || x <= -4503599627370496.0) return x;
    f = (double)(long long)x;
    return f > x ? f - 1.0 : f;
}
double ceil(double x)
{
    double f;
    if (x != x || x >= 4503599627370496.0 || x <= -4503599627370496.0) return x;
    f = (double)(long long)x;
    return f < x ? f + 1.0 : f;
}

/* ---- assert, entry point ---------------------------------------------- */

void _assert(const char *expr, const char *file, unsigned line)
{
    char msg[300]; size_t n = 0; const char *p;
    static const char head[] = "REXDW.DLL: assertion failed: ";
    (void)line;
    for (p = head; *p; p++) msg[n++] = *p;
    for (p = expr; p && *p && n < 200; p++) msg[n++] = *p;
    msg[n++] = ' '; msg[n++] = '(';
    for (p = file; p && *p && n < 290; p++) msg[n++] = *p;
    msg[n++] = ')'; msg[n] = 0;
    FatalAppExitA(0, msg);
}

void rexdw_sys_init(void);
BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID reserved);          /* Wine's dwrite, main.c */

BOOL WINAPI DllMainCRTStartup(HINSTANCE inst, DWORD reason, LPVOID reserved)
{
    if (reason == DLL_PROCESS_ATTACH) rexdw_sys_init();
    return DllMain(inst, reason, reserved);
}
