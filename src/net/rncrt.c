/*
 * rncrt.c - REXNET.DLL: the C library functions its parts use
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * REXNET.DLL has to load on every Windows from NT 3.1 and 95 on; they have
 * no C runtime DLL in common.  It is linked with -nostdlib, and this file
 * has what mbed TLS, LibTomCrypt, zlib and the Wine modules ask for - only
 * that, with Microsoft's meanings where they differ from the standard's
 * (%s of a wide printf is a wide string, %I64x, _vsnprintf returns -1 when
 * the text does not fit).
 *
 * Compiled with -fno-builtin -fno-tree-loop-distribute-patterns: the mem*
 * functions must not become calls of themselves.
 */
#define _CRTBLD 1
#include <windows.h>
#include <stddef.h>
#include <stdarg.h>
/* the C headers are left out on purpose: they define some of these inline */
#undef isspace
#undef isdigit
#undef isupper
#undef islower
#undef isalpha
#undef isalnum
#undef isxdigit
#undef tolower
#undef toupper
#undef iswspace
#undef iswdigit
#undef iswxdigit
#undef iswalpha
#undef iswalnum
#undef iswupper
#undef iswcntrl
#undef iswprint
#undef towlower
#undef towupper
#define RN_ERANGE 34
typedef void RN_FILE;
size_t strlen(const char *s);
size_t wcslen(const wchar_t *s);
void *memset(void *d, int c, size_t n);
void *memcpy(void *d, const void *s, size_t n);

/* ---- memory ---------------------------------------------------------------- */
void *malloc(size_t n)  { return HeapAlloc(GetProcessHeap(), 0, n ? n : 1); }
void  free(void *p)     { if (p) HeapFree(GetProcessHeap(), 0, p); }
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
void *_recalloc(void *p, size_t a, size_t b)
{
    size_t n = a * b, old; void *q;
    if (b && n / b != a) return NULL;
    if (!p) return calloc(a, b);
    old = HeapSize(GetProcessHeap(), 0, p);
    q = realloc(p, n);
    if (q && old != (size_t)-1 && n > old) memset((char *)q + old, 0, n - old);
    return q;
}
#if defined(__i386__)
void *memcpy(void *d, const void *s, size_t n)
{
    void *r = d; size_t w = n >> 2;
    __asm__ __volatile__("cld; rep; movsl; movl %3, %0; rep; movsb" : "+c"(w), "+D"(d), "+S"(s) : "r"(n & 3) : "memory");
    return r;
}
void *memset(void *d, int c, size_t n)
{
    void *r = d; size_t w = n >> 2; unsigned v = (unsigned char)c * 0x01010101u;
    __asm__ __volatile__("cld; rep; stosl; movl %3, %0; rep; stosb" : "+c"(w), "+D"(d) : "a"(v), "r"(n & 3) : "memory");
    return r;
}
#else
void *memcpy(void *d, const void *s, size_t n) { unsigned char *a = d; const unsigned char *b = s; while (n--) *a++ = *b++; return d; }
void *memset(void *d, int c, size_t n) { unsigned char *a = d; while (n--) *a++ = (unsigned char)c; return d; }
#endif
void *memmove(void *d, const void *s, size_t n)
{
    unsigned char *a = d; const unsigned char *b = s;
    if (a <= b || a >= b + n) return memcpy(d, s, n);
    a += n; b += n;
    while (n--) *--a = *--b;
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

/* ---- characters: the C locale; case of WCHARs from the system --------------- */
int isspace(int c)  { return c == ' ' || (c >= 9 && c <= 13); }
int isdigit(int c)  { return c >= '0' && c <= '9'; }
int isupper(int c)  { return c >= 'A' && c <= 'Z'; }
int islower(int c)  { return c >= 'a' && c <= 'z'; }
int isalpha(int c)  { return isupper(c) || islower(c); }
int isalnum(int c)  { return isalpha(c) || isdigit(c); }
int isxdigit(int c) { return isdigit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); }
int tolower(int c)  { return isupper(c) ? c + 32 : c; }
int toupper(int c)  { return islower(c) ? c - 32 : c; }
static WORD ctype1(unsigned short c) { WCHAR w = (WCHAR)c; WORD t = 0; if (!GetStringTypeW(CT_CTYPE1, &w, 1, &t)) t = 0; return t; }
int iswspace(unsigned short c)  { return c < 128 ? isspace(c) : (ctype1(c) & C1_SPACE) != 0; }
int iswdigit(unsigned short c)  { return c >= '0' && c <= '9'; }
int iswxdigit(unsigned short c) { return c < 128 && isxdigit(c); }
int iswalpha(unsigned short c)  { return c < 128 ? isalpha(c) : (ctype1(c) & C1_ALPHA) != 0; }
int iswalnum(unsigned short c)  { return c < 128 ? isalnum(c) : (ctype1(c) & (C1_ALPHA | C1_DIGIT)) != 0; }
int iswupper(unsigned short c)  { return c < 128 ? isupper(c) : (ctype1(c) & C1_UPPER) != 0; }
int iswcntrl(unsigned short c)  { return c < 32 || c == 127 || (c >= 128 && (ctype1(c) & C1_CNTRL)); }
int iswprint(unsigned short c)  { return c < 128 ? c >= 32 && c < 127 : !(ctype1(c) & C1_CNTRL); }
unsigned short towlower(unsigned short c) { if (c < 128) return tolower(c); return (unsigned short)(ULONG_PTR)CharLowerW((LPWSTR)(ULONG_PTR)(WCHAR)c) & 0xFFFF; }
unsigned short towupper(unsigned short c) { if (c < 128) return toupper(c); return (unsigned short)(ULONG_PTR)CharUpperW((LPWSTR)(ULONG_PTR)(WCHAR)c) & 0xFFFF; }

/* ---- char strings ------------------------------------------------------------ */
size_t strlen(const char *s) { const char *p = s; while (*p) p++; return (size_t)(p - s); }
size_t strnlen(const char *s, size_t n) { size_t k = 0; while (k < n && s[k]) k++; return k; }
char *strcpy(char *d, const char *s) { char *r = d; while ((*d++ = *s++)) ; return r; }
char *strcat(char *d, const char *s) { strcpy(d + strlen(d), s); return d; }
char *strncpy(char *d, const char *s, size_t n) { size_t k = 0; for (; k < n && s[k]; k++) d[k] = s[k]; for (; k < n; k++) d[k] = 0; return d; }
int strcmp(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return (unsigned char)*a < (unsigned char)*b ? -1 : (unsigned char)*a > (unsigned char)*b; }
int strncmp(const char *a, const char *b, size_t n) { for (; n && *a && *a == *b; a++, b++, n--) ; return !n ? 0 : (unsigned char)*a < (unsigned char)*b ? -1 : (unsigned char)*a > (unsigned char)*b; }
int _stricmp(const char *a, const char *b) { int x, y; do { x = tolower((unsigned char)*a++); y = tolower((unsigned char)*b++); } while (x && x == y); return x - y; }
int _strnicmp(const char *a, const char *b, size_t n) { int x = 0, y = 0; while (n--) { x = tolower((unsigned char)*a++); y = tolower((unsigned char)*b++); if (!x || x != y) break; } return x - y; }
char *strchr(const char *s, int c) { for (;; s++) { if (*s == (char)c) return (char *)s; if (!*s) return NULL; } }
char *strrchr(const char *s, int c) { const char *r = NULL; for (;; s++) { if (*s == (char)c) r = s; if (!*s) return (char *)r; } }
char *strstr(const char *s, const char *f) { size_t n = strlen(f); for (; ; s++) { if (!strncmp(s, f, n)) return (char *)s; if (!*s) return NULL; } }
char *_strdup(const char *s) { size_t n; char *r; if (!s) return NULL; n = strlen(s) + 1; r = malloc(n); if (r) memcpy(r, s, n); return r; }
static size_t span(const char *s, const char *set, int want) { size_t n = 0; for (; s[n]; n++) if ((strchr(set, s[n]) != NULL) != want) break; return n; }
char *strtok(char *s, const char *sep)
{
    static DWORD tls = TLS_OUT_OF_INDEXES; char *r;
    if (tls == TLS_OUT_OF_INDEXES) tls = TlsAlloc();
    if (!s) s = TlsGetValue(tls);
    if (!s) return NULL;
    s += span(s, sep, 1);
    if (!*s) { TlsSetValue(tls, NULL); return NULL; }
    r = s; s += span(s, sep, 0);
    if (*s) *s++ = 0; else s = NULL;
    TlsSetValue(tls, s);
    return r;
}

/* ---- WCHAR strings ----------------------------------------------------------- */
size_t wcslen(const wchar_t *s) { const wchar_t *p = s; while (*p) p++; return (size_t)(p - s); }
size_t wcsnlen(const wchar_t *s, size_t n) { size_t k = 0; while (k < n && s[k]) k++; return k; }
wchar_t *wcscpy(wchar_t *d, const wchar_t *s) { wchar_t *r = d; while ((*d++ = *s++)) ; return r; }
wchar_t *wcscat(wchar_t *d, const wchar_t *s) { wcscpy(d + wcslen(d), s); return d; }
wchar_t *wcsncpy(wchar_t *d, const wchar_t *s, size_t n) { size_t k = 0; for (; k < n && s[k]; k++) d[k] = s[k]; for (; k < n; k++) d[k] = 0; return d; }
int wcscmp(const wchar_t *a, const wchar_t *b) { while (*a && *a == *b) { a++; b++; } return *a < *b ? -1 : *a > *b; }
int wcsncmp(const wchar_t *a, const wchar_t *b, size_t n) { for (; n && *a && *a == *b; a++, b++, n--) ; return !n ? 0 : *a < *b ? -1 : *a > *b; }
int _wcsicmp(const wchar_t *a, const wchar_t *b) { int x, y; do { x = towlower(*a++); y = towlower(*b++); } while (x && x == y); return x - y; }
int _wcsnicmp(const wchar_t *a, const wchar_t *b, size_t n) { int x = 0, y = 0; while (n--) { x = towlower(*a++); y = towlower(*b++); if (!x || x != y) break; } return x - y; }
wchar_t *wcschr(const wchar_t *s, wchar_t c) { for (;; s++) { if (*s == c) return (wchar_t *)s; if (!*s) return NULL; } }
wchar_t *wcsrchr(const wchar_t *s, wchar_t c) { const wchar_t *r = NULL; for (;; s++) { if (*s == c) r = s; if (!*s) return (wchar_t *)r; } }
wchar_t *wcsstr(const wchar_t *s, const wchar_t *f) { size_t n = wcslen(f); for (;; s++) { if (!wcsncmp(s, f, n)) return (wchar_t *)s; if (!*s) return NULL; } }
wchar_t *wcspbrk(const wchar_t *s, const wchar_t *set) { for (; *s; s++) if (wcschr(set, *s)) return (wchar_t *)s; return NULL; }
size_t wcscspn(const wchar_t *s, const wchar_t *set) { size_t n = 0; for (; s[n] && !wcschr(set, s[n]); n++) ; return n; }
size_t wcsspn(const wchar_t *s, const wchar_t *set) { size_t n = 0; for (; s[n] && wcschr(set, s[n]); n++) ; return n; }
wchar_t *_wcsdup(const wchar_t *s) { size_t n; wchar_t *r; if (!s) return NULL; n = (wcslen(s) + 1) * sizeof *s; r = malloc(n); if (r) memcpy(r, s, n); return r; }
wchar_t *_wcslwr(wchar_t *s) { wchar_t *p; for (p = s; *p; p++) *p = (wchar_t)towlower(*p); return s; }

/* ---- numbers ------------------------------------------------------------------ */
static int g_errno;                                    /* read by wininet only, right after a call */
int *_errno(void) { return &g_errno; }
static unsigned long long scan_u(const wchar_t *w, const char *c, int base, int *used, int *neg)
{
#define CH(k) (w ? (int)w[k] : (int)(unsigned char)c[k])
    int k = 0, any = 0, d; unsigned long long v = 0;
    *neg = 0;
    while (w ? iswspace(w[k]) : isspace((unsigned char)c[k])) k++;
    if (CH(k) == '-') { *neg = 1; k++; } else if (CH(k) == '+') k++;
    if ((base == 0 || base == 16) && CH(k) == '0' && (CH(k + 1) | 32) == 'x' && CH(k + 2) < 128 && isxdigit(CH(k + 2))) { base = 16; k += 2; }
    else if (base == 0) base = CH(k) == '0' ? 8 : 10;
    for (;; k++) {
        d = CH(k);
        if (d >= '0' && d <= '9') d -= '0'; else if ((d | 32) >= 'a' && (d | 32) <= 'z') d = (d | 32) - 'a' + 10; else break;
        if (d >= base) break;
        v = v * base + d; any = 1;
    }
    *used = any ? k : 0;
    return v;
#undef CH
}
static long clamp_l(unsigned long long v, int neg)
{
    if (neg) { if (v > 0x80000000ULL) { g_errno = RN_ERANGE; return (long)0x80000000UL; } return -(long)v; }
    if (v > 0x7FFFFFFFULL) { g_errno = RN_ERANGE; return 0x7FFFFFFFL; }
    return (long)v;
}
long strtol(const char *s, char **end, int base) { int u, n; unsigned long long v = scan_u(NULL, s, base, &u, &n); if (end) *end = (char *)s + u; return clamp_l(v, n); }
long wcstol(const wchar_t *s, wchar_t **end, int base) { int u, n; unsigned long long v = scan_u(s, NULL, base, &u, &n); if (end) *end = (wchar_t *)s + u; return clamp_l(v, n); }
unsigned long wcstoul(const wchar_t *s, wchar_t **end, int base)
{
    int u, n; unsigned long long v = scan_u(s, NULL, base, &u, &n);
    if (end) *end = (wchar_t *)s + u;
    if (v > 0xFFFFFFFFULL) { g_errno = RN_ERANGE; return 0xFFFFFFFFUL; }
    return n ? 0UL - (unsigned long)v : (unsigned long)v;
}
unsigned long long wcstoull(const wchar_t *s, wchar_t **end, int base) { int u, n; unsigned long long v = scan_u(s, NULL, base, &u, &n); if (end) *end = (wchar_t *)s + u; return n ? 0ULL - v : v; }
int atoi(const char *s)  { return (int)strtol(s, NULL, 10); }
long atol(const char *s) { return strtol(s, NULL, 10); }
wchar_t *_ltow(long v, wchar_t *out, int base)
{
    wchar_t t[40]; int k = 0, n = 0; unsigned long u = (unsigned long)v;
    if (base == 10 && v < 0) { out[n++] = '-'; u = 0UL - u; }
    do { int d = (int)(u % base); t[k++] = (wchar_t)(d < 10 ? '0' + d : 'a' + d - 10); u /= base; } while (u);
    while (k) out[n++] = t[--k];
    out[n] = 0;
    return out;
}
static unsigned long g_rand = 1;
int rand(void) { g_rand = g_rand * 214013UL + 2531011UL; return (int)((g_rand >> 16) & 0x7FFF); }

void qsort(void *base, size_t n, size_t w, int (*cmp)(const void *, const void *))
{   /* heap sort: no recursion, no worst case */
    char *a = base; size_t i, r, c, k; char t;
#define SWAP(x, y) for (k = 0; k < w; k++) { t = a[(x) * w + k]; a[(x) * w + k] = a[(y) * w + k]; a[(y) * w + k] = t; }
    if (n < 2) return;
    for (i = n / 2; i-- > 0; )
        for (r = i; (c = 2 * r + 1) < n; r = c) { if (c + 1 < n && cmp(a + c * w, a + (c + 1) * w) < 0) c++; if (cmp(a + r * w, a + c * w) >= 0) break; SWAP(r, c) }
    for (i = n - 1; i > 0; i--) {
        SWAP(0, i)
        for (r = 0; (c = 2 * r + 1) < i; r = c) { if (c + 1 < i && cmp(a + c * w, a + (c + 1) * w) < 0) c++; if (cmp(a + r * w, a + c * w) >= 0) break; SWAP(r, c) }
    }
#undef SWAP
}

/* ---- time --------------------------------------------------------------------- */
long _time32(long *t)
{
    SYSTEMTIME st; FILETIME ft; ULONGLONG v; long r;
    GetSystemTime(&st); SystemTimeToFileTime(&st, &ft);
    v = ((ULONGLONG)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
    r = (long)((v - 116444736000000000ULL) / 10000000ULL);
    if (t) *t = r;
    return r;
}
long long _time64(long long *t) { long long r = (unsigned long)_time32(NULL); if (t) *t = r; return r; }
#if defined(_WIN64)
long long time(long long *t) { return _time64(t); }
#else
long time(long *t) { return _time32(t); }
#endif

/* ---- formatted output ----------------------------------------------------------- */
typedef struct { char *a; wchar_t *w; size_t cap, n; } RN_OUT;
static void put(RN_OUT *o, int c) { if (o->n < o->cap) { if (o->w) o->w[o->n] = (wchar_t)c; else if (o->a) o->a[o->n] = (char)c; } o->n++; }
static void pad(RN_OUT *o, int c, int n) { while (n-- > 0) put(o, c); }
static void fmt_core(RN_OUT *o, const char *fa, const wchar_t *fw, va_list ap)
{
    int wide = fw != NULL;
#define F(k) (wide ? (int)fw[k] : (int)(unsigned char)fa[k])
    size_t i = 0;
    for (; F(i); i++) {
        int left = 0, plus = 0, space = 0, alt = 0, zero = 0, width = 0, prec = -1, sz = 0, c, sw;
        char num[48]; int nn = 0, neg = 0, base = 10, up = 0; unsigned long long v = 0; const char *pre = "";
        if (F(i) != '%') { put(o, F(i)); continue; }
        for (i++; ; i++) { c = F(i); if (c == '-') left = 1; else if (c == '+') plus = 1; else if (c == ' ') space = 1; else if (c == '#') alt = 1; else if (c == '0') zero = 1; else break; }
        if (F(i) == '*') { width = va_arg(ap, int); if (width < 0) { left = 1; width = -width; } i++; }
        else while (isdigit(F(i))) width = width * 10 + F(i++) - '0';
        if (F(i) == '.') { i++; prec = 0; if (F(i) == '*') { prec = va_arg(ap, int); i++; } else while (isdigit(F(i))) prec = prec * 10 + F(i++) - '0'; }
        for (;; i++) {                                 /* sizes: h l ll I64 I32 w z t j */
            c = F(i);
            if (c == 'h') sz = 'h'; else if (c == 'l') sz = sz == 'l' ? 'L' : 'l'; else if (c == 'w') sz = 'l';
            else if (c == 'I' && F(i + 1) == '6' && F(i + 2) == '4') { sz = 'L'; i += 2; }
            else if (c == 'I' && F(i + 1) == '3' && F(i + 2) == '2') i += 2;
            else if (c == 'I' || c == 'z' || c == 't') { if (sizeof(size_t) == 8) sz = 'L'; }
            else if (c == 'j') sz = 'L'; else break;
        }
        c = F(i);
        if (!c) break;
        switch (c) {
        case 'd': case 'i': { long long s = sz == 'L' ? va_arg(ap, long long) : (long long)va_arg(ap, int); if (sz == 'h') s = (short)s; neg = s < 0; v = neg ? 0ULL - (unsigned long long)s : (unsigned long long)s; goto number; }
        case 'X': up = 1; /* fall through */
        case 'x': base = 16; goto unsig;
        case 'o': base = 8; goto unsig;
        case 'p': base = 16; up = 1; prec = (int)sizeof(void *) * 2; v = (ULONG_PTR)va_arg(ap, void *); alt = 0; goto number2;
        case 'u':
        unsig: v = sz == 'L' ? va_arg(ap, unsigned long long) : (unsigned long long)va_arg(ap, unsigned int); if (sz == 'h') v = (unsigned short)v;
        number2: if (alt && v && base == 16) pre = up ? "0X" : "0x"; plus = space = 0;
        number: {
            int len, z; char sign = 0;
            if (neg) sign = '-'; else if (plus) sign = '+'; else if (space) sign = ' ';
            if (v || prec) do { int d = (int)(v % base); num[nn++] = (char)(d < 10 ? '0' + d : (up ? 'A' : 'a') + d - 10); v /= base; } while (v);
            z = prec > nn ? prec - nn : 0;
            len = nn + z + (sign ? 1 : 0) + (int)strlen(pre);
            if (zero && !left && prec < 0 && width > len) { z += width - len; len = width; }
            if (!left) pad(o, ' ', width - len);
            if (sign) put(o, sign);
            while (*pre) put(o, *pre++);
            pad(o, '0', z);
            while (nn) put(o, num[--nn]);
            if (left) pad(o, ' ', width - len);
            break; }
        case 'c': case 'C': {
            int ch = va_arg(ap, int);
            sw = c == 'C' ? !wide : wide; if (sz == 'l') sw = 1; if (sz == 'h') sw = 0;
            if (!left) pad(o, ' ', width - 1);
            put(o, sw ? (wchar_t)ch : (unsigned char)ch);
            if (left) pad(o, ' ', width - 1);
            break; }
        case 's': case 'S': {
            const void *p = va_arg(ap, const void *); int n = 0, k;
            sw = c == 'S' ? !wide : wide; if (sz == 'l' || sz == 'L') sw = 1; if (sz == 'h') sw = 0;
            if (!p) { p = "(null)"; sw = 0; }
            if (sw) { const wchar_t *s = p; while ((prec < 0 || n < prec) && s[n]) n++; } else { const char *s = p; while ((prec < 0 || n < prec) && s[n]) n++; }
            if (!left) pad(o, zero ? '0' : ' ', width - n);
            for (k = 0; k < n; k++) put(o, sw ? ((const wchar_t *)p)[k] : ((const unsigned char *)p)[k]);
            if (left) pad(o, ' ', width - n);
            break; }
        case '%': put(o, '%'); break;
        default: put(o, '%'); put(o, c); break;
        }
    }
#undef F
}
int _vsnprintf(char *b, size_t cap, const char *f, va_list ap) { RN_OUT o = { b, NULL, cap, 0 }; fmt_core(&o, f, NULL, ap); if (o.n < cap) b[o.n] = 0; return o.n <= cap ? (int)o.n : -1; }
int _vsnwprintf(wchar_t *b, size_t cap, const wchar_t *f, va_list ap) { RN_OUT o = { NULL, b, cap, 0 }; fmt_core(&o, NULL, f, ap); if (o.n < cap) b[o.n] = 0; return o.n <= cap ? (int)o.n : -1; }
int vsnprintf(char *b, size_t cap, const char *f, va_list ap)
{
    RN_OUT o = { b, NULL, cap ? cap - 1 : 0, 0 };
    fmt_core(&o, f, NULL, ap);
    if (cap) b[o.n < cap ? o.n : cap - 1] = 0;
    return (int)o.n;
}
int __mingw_vsnprintf(char *b, size_t cap, const char *f, va_list ap) { return vsnprintf(b, cap, f, ap); }
int snprintf(char *b, size_t cap, const char *f, ...) { va_list ap; int r; va_start(ap, f); r = vsnprintf(b, cap, f, ap); va_end(ap); return r; }
int _snprintf(char *b, size_t cap, const char *f, ...) { va_list ap; int r; va_start(ap, f); r = _vsnprintf(b, cap, f, ap); va_end(ap); return r; }
int sprintf(char *b, const char *f, ...) { va_list ap; int r; va_start(ap, f); r = vsnprintf(b, 0x7FFFFFFF, f, ap); va_end(ap); return r; }
int _snwprintf(wchar_t *b, size_t cap, const wchar_t *f, ...) { va_list ap; int r; va_start(ap, f); r = _vsnwprintf(b, cap, f, ap); va_end(ap); return r; }
int _scprintf(const char *f, ...) { va_list ap; RN_OUT o = { NULL, NULL, 0, 0 }; va_start(ap, f); fmt_core(&o, f, NULL, ap); va_end(ap); return (int)o.n; }
int vsnprintf_s(char *b, size_t cap, size_t max, const char *f, va_list ap)
{   /* _TRUNCATE: what fits, -1 when it did not */
    int r = vsnprintf(b, max != (size_t)-1 && max + 1 < cap ? max + 1 : cap, f, ap);
    return r >= 0 && (size_t)r >= cap ? -1 : r;
}
/* swprintf(buffer, size, format, ...), as Wine's headers declare it with _MSVCR_VER 0 */
int swprintf(wchar_t *b, size_t cap, const wchar_t *f, ...)
{
    va_list ap; RN_OUT o = { NULL, b, cap ? cap - 1 : 0, 0 };
    va_start(ap, f); fmt_core(&o, NULL, f, ap); va_end(ap);
    if (cap) b[o.n < cap ? o.n : cap - 1] = 0;
    return o.n < cap ? (int)o.n : -1;
}
/* sscanf: what the modules use of it - %d %u %lu %x %n, literals, spaces */
int sscanf(const char *s, const char *f, ...)
{
    va_list ap; int got = 0; const char *p = s;
    va_start(ap, f);
    for (; *f; f++) {
        if (isspace((unsigned char)*f)) { while (isspace((unsigned char)*p)) p++; continue; }
        if (*f != '%') { if (*p != *f) break; p++; continue; }
        f++;
        while (*f == 'l' || *f == 'h' || isdigit((unsigned char)*f)) f++;
        if (*f == 'n') { *va_arg(ap, int *) = (int)(p - s); continue; }
        if (*f == 'd' || *f == 'u' || *f == 'x') {
            int used, neg; unsigned long long v = scan_u(NULL, p, *f == 'x' ? 16 : 10, &used, &neg);
            if (!used) break;
            *va_arg(ap, int *) = neg ? -(int)v : (int)v; p += used; got++;
            continue;
        }
        break;
    }
    va_end(ap);
    return got;
}

/* ---- the environment, files, assert ----------------------------------------------- */
wchar_t *_wgetenv(const wchar_t *name)
{   /* http_proxy / no_proxy: one buffer each, the caller copies */
    static wchar_t v[2][1024]; int k = towlower(name[0]) == 'n';
    DWORD n = GetEnvironmentVariableW(name, v[k], 1024);
    return n > 0 && n < 1024 ? v[k] : NULL;
}
/* cryptnet's cache of retrieved objects: _wfsopen / fread / fwrite / fclose on a file handle */
RN_FILE *_wfsopen(const wchar_t *path, const wchar_t *mode, int share)
{
    int wr = mode[0] == 'w'; HANDLE h;
    (void)share;
    h = CreateFileW(path, wr ? GENERIC_WRITE : GENERIC_READ, FILE_SHARE_READ, NULL, wr ? CREATE_ALWAYS : OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    return h == INVALID_HANDLE_VALUE ? NULL : (RN_FILE *)h;
}
size_t fread(void *b, size_t w, size_t n, RN_FILE *f)  { DWORD g = 0; if (!w || !ReadFile((HANDLE)f, b, (DWORD)(w * n), &g, NULL)) return 0; return g / w; }
size_t fwrite(const void *b, size_t w, size_t n, RN_FILE *f) { DWORD g = 0; if (!w || !WriteFile((HANDLE)f, b, (DWORD)(w * n), &g, NULL)) return 0; return g / w; }
int fclose(RN_FILE *f) { return CloseHandle((HANDLE)f) ? 0 : -1; }

int rn_dbg_printf(int cls, const char *chan, const char *func, const char *fmt, ...);
void _assert(const char *e, const char *file, unsigned line)
{
    rn_dbg_printf(3, "assert", file, "%s (line %u)\n", e, line);
    RaiseException(0xC0000420UL /* STATUS_ASSERTION_FAILURE */, EXCEPTION_NONCONTINUABLE, 0, NULL);
}
/* mbed TLS's default for its printf hook (self tests and debug only) */
RN_FILE *__cdecl __acrt_iob_func(unsigned i) { return (RN_FILE *)(ULONG_PTR)(i + 1); }
int __mingw_vfprintf(RN_FILE *f, const char *fmt, va_list ap) { (void)f; (void)fmt; (void)ap; return 0; }
