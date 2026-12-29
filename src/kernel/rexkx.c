/*
 * RetroExtender - REXK.SYS: newer kernel functions, built on what Windows
 * NT 3.1 has.
 *
 * Copyright (C) 2026 Retro Driver Consortium; initial development by ages2001
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License version 2 as published
 * by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY
 * or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
 * for more details.
 *
 * Every function here is one Windows XP's NTOSKRNL.EXE or HAL.DLL exports
 * and NT 3.1's do not.  REXK.SYS uses the system's own export when there is
 * one (NT 3.5 and later have many of these); the versions below are used
 * only where the system lacks the name.  What they call of the system is
 * found by name when REXK starts (rkx_init), all of it present in NT 3.1.
 *
 * Limits, stated where they apply: no processor affinity on multiprocessor
 * systems, no WMI, no power management (NT 3.x sends no power IRPs).
 */
#include <ddk/ntddk.h>
#include <stdarg.h>

/* the system's functions this file calls (NT 3.1 has all of them) */
typedef VOID (NTAPI *t_KeAcquireSpinLock)(PKSPIN_LOCK, PKIRQL);
typedef VOID (NTAPI *t_KeReleaseSpinLock)(PKSPIN_LOCK, KIRQL);
typedef VOID (NTAPI *t_KeSpinLockDpc)(PKSPIN_LOCK);
typedef NTSTATUS (NTAPI *t_IoCallDriver)(PDEVICE_OBJECT, PIRP);
typedef NTSTATUS (NTAPI *t_ObReferenceObjectByPointer)(PVOID, ACCESS_MASK, PVOID, KPROCESSOR_MODE);
typedef VOID (NTAPI *t_ObDereferenceObject)(PVOID);
typedef PLIST_ENTRY (NTAPI *t_ExIntIns)(PLIST_ENTRY, PLIST_ENTRY, PKSPIN_LOCK);
typedef PLIST_ENTRY (NTAPI *t_ExIntRem)(PLIST_ENTRY, PKSPIN_LOCK);
typedef PSINGLE_LIST_ENTRY (NTAPI *t_ExIntPop)(PSINGLE_LIST_ENTRY, PKSPIN_LOCK);
typedef PSINGLE_LIST_ENTRY (NTAPI *t_ExIntPush)(PSINGLE_LIST_ENTRY, PSINGLE_LIST_ENTRY, PKSPIN_LOCK);
typedef ULONG (NTAPI *t_ExIntAdd)(PULONG, ULONG, PKSPIN_LOCK);
typedef VOID (NTAPI *t_KeInitializeEvent)(PRKEVENT, EVENT_TYPE, BOOLEAN);
typedef NTSTATUS (NTAPI *t_KeWaitForSingleObject)(PVOID, KWAIT_REASON, KPROCESSOR_MODE, BOOLEAN, PLARGE_INTEGER);
typedef LONG (NTAPI *t_KeSetEvent)(PRKEVENT, KPRIORITY, BOOLEAN);
typedef LONG (NTAPI *t_KeResetEvent)(PRKEVENT);
typedef VOID (NTAPI *t_ExQueueWorkItem)(PVOID, ULONG);
typedef NTSTATUS (NTAPI *t_IoAttachDeviceByPointer)(PDEVICE_OBJECT, PDEVICE_OBJECT);
typedef PVOID (NTAPI *t_MmMapLockedPages)(PMDL, KPROCESSOR_MODE);
typedef VOID (NTAPI *t_MmFreeContiguousMemory)(PVOID);
typedef ULONG (NTAPI *t_KeQueryTimeIncrement)(VOID);
typedef PKTHREAD (NTAPI *t_KeGetCurrentThread)(VOID);
typedef KIRQL (NTAPI *t_KeGetCurrentIrql)(VOID);
typedef VOID (NTAPI *t_KeQueryTickCount)(PLARGE_INTEGER);
typedef VOID (NTAPI *t_KeRaiseIrql)(KIRQL, PKIRQL);
typedef VOID (NTAPI *t_KeLowerIrql)(KIRQL);
typedef ULONG (NTAPI *t_DbgPrint)(PCH, ...);
typedef ULONG (NTAPI *t_RtlRandom)(PULONG);
typedef VOID (NTAPI *t_IoInitializeIrp)(PIRP, USHORT, CCHAR);
typedef BOOLEAN (NTAPI *t_KeSetTimer)(PKTIMER, LARGE_INTEGER, PKDPC);
typedef VOID (NTAPI *t_KeInitializeTimer)(PKTIMER);
typedef VOID (NTAPI *t_KeInitializeDpc)(PRKDPC, PKDEFERRED_ROUTINE, PVOID);
typedef PVOID (NTAPI *t_ExAllocatePool)(POOL_TYPE, SIZE_T);
typedef VOID (NTAPI *t_ExFreePool)(PVOID);
typedef WCHAR (NTAPI *t_RtlUpcaseUnicodeChar)(WCHAR);
typedef VOID (NTAPI *t_KeBugCheckEx)(ULONG, ULONG_PTR, ULONG_PTR, ULONG_PTR, ULONG_PTR);
typedef NTSTATUS (NTAPI *t_RtlAnsiStringToUnicodeString)(PUNICODE_STRING, PANSI_STRING, BOOLEAN);

static t_KeAcquireSpinLock s_KeAcquireSpinLock; static t_KeReleaseSpinLock s_KeReleaseSpinLock;
static t_KeSpinLockDpc s_KeAcquireSpinLockAtDpcLevel, s_KeReleaseSpinLockFromDpcLevel;
static t_IoCallDriver s_IoCallDriver; static t_ObReferenceObjectByPointer s_ObReferenceObjectByPointer;
static t_ObDereferenceObject s_ObDereferenceObject;
static t_ExIntIns s_ExInterlockedInsertHeadList, s_ExInterlockedInsertTailList; static t_ExIntRem s_ExInterlockedRemoveHeadList;
static t_ExIntPop s_ExInterlockedPopEntryList; static t_ExIntPush s_ExInterlockedPushEntryList; static t_ExIntAdd s_ExInterlockedAddUlong;
static t_KeInitializeEvent s_KeInitializeEvent; static t_KeWaitForSingleObject s_KeWaitForSingleObject;
static t_KeSetEvent s_KeSetEvent; static t_KeResetEvent s_KeResetEvent; static t_ExQueueWorkItem s_ExQueueWorkItem;
static t_IoAttachDeviceByPointer s_IoAttachDeviceByPointer; static t_MmMapLockedPages s_MmMapLockedPages;
static t_MmFreeContiguousMemory s_MmFreeContiguousMemory; static t_KeQueryTimeIncrement s_KeQueryTimeIncrement;
static t_KeGetCurrentThread s_KeGetCurrentThread; static t_KeGetCurrentIrql s_KeGetCurrentIrql; static t_KeQueryTickCount s_KeQueryTickCount;
static t_KeRaiseIrql s_KeRaiseIrql; static t_KeLowerIrql s_KeLowerIrql; static t_DbgPrint s_DbgPrint;
static t_RtlRandom s_RtlRandom; static t_IoInitializeIrp s_IoInitializeIrp; static t_KeSetTimer s_KeSetTimer;
static t_KeInitializeTimer s_KeInitializeTimer; static t_KeInitializeDpc s_KeInitializeDpc;
static t_ExAllocatePool s_ExAllocatePool; static t_ExFreePool s_ExFreePool; static t_RtlUpcaseUnicodeChar s_RtlUpcaseUnicodeChar;
static t_KeBugCheckEx s_KeBugCheckEx; static t_RtlAnsiStringToUnicodeString s_RtlAnsiStringToUnicodeString;
PVOID rk_RtlUnwind;                                            /* used by rexka.S */
static PUCHAR s_KeNumberProcessors;
static LONG s_apcoff = -1; static int s_apcsize;                /* KTHREAD's KernelApcDisable */
LONG rkx_tidoff = -1;                                         /* ETHREAD's Cid.UniqueThread (calibrated) */
extern LONG rkx_pidoff;                                       /* EPROCESS's UniqueProcessId (rexk.c) */
static ULONG s_major = 3, s_minor = 10, s_build = 528;

/* ---- small library ---- */
static SIZE_T rx_strlen(const char *s) { SIZE_T n = 0; while (s[n]) n++; return n; }
static SIZE_T rx_wcslen(const WCHAR *s) { SIZE_T n = 0; while (s[n]) n++; return n; }
static int rk_strcmp97(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return (unsigned char)*a - (unsigned char)*b; }
static int rx_lower(int c) { return (c >= 'A' && c <= 'Z') ? c + 32 : c; }
static int rx_upper(int c) { return (c >= 'a' && c <= 'z') ? c - 32 : c; }

/* ===================== C run-time (cdecl) ===================== */
void *__cdecl rk_impl_memset(void *d, int c, size_t n) { unsigned char *p = d; while (n--) *p++ = (unsigned char)c; return d; }
/* strncpy_s (secure CRT): 0, EINVAL 22, ERANGE 34, STRUNCATE 80 */
int __cdecl rk_impl_strncpy_s(char *d, size_t dsz, const char *s, size_t cnt)
{
    size_t n = 0;
    if (!d || !dsz) return 22;
    if (!s) { d[0] = 0; return 22; }
    if (cnt == (size_t)-1) {                                    /* _TRUNCATE */
        while (n < dsz - 1 && s[n]) { d[n] = s[n]; n++; }
        d[n] = 0;
        return s[n] ? 80 : 0;
    }
    while (n < cnt && s[n]) n++;
    if (n >= dsz) { d[0] = 0; return 34; }
    { size_t i; for (i = 0; i < n; i++) d[i] = s[i]; }
    d[n] = 0;
    return 0;
}

void *__cdecl rk_impl_memcpy(void *d, const void *s, size_t n) { unsigned char *p = d; const unsigned char *q = s; while (n--) *p++ = *q++; return d; }
void *__cdecl rk_impl_memmove(void *d, const void *s, size_t n)
{
    unsigned char *p = d; const unsigned char *q = s;
    if (p < q) while (n--) *p++ = *q++;
    else { p += n; q += n; while (n--) *--p = *--q; }
    return d;
}
void *__cdecl rk_impl_memchr(const void *s, int c, size_t n)
{ const unsigned char *p = s; for (; n; n--, p++) if (*p == (unsigned char)c) return (void *)p; return NULL; }
size_t __cdecl rk_impl_strlen(const char *s) { return rx_strlen(s); }
char *__cdecl rk_impl_strcpy(char *d, const char *s) { char *r = d; while ((*d++ = *s++) != 0) ; return r; }
char *__cdecl rk_impl_strcat(char *d, const char *s) { rk_impl_strcpy(d + rx_strlen(d), s); return d; }
char *__cdecl rk_impl_strncat(char *d, const char *s, size_t n)
{ char *p = d + rx_strlen(d); while (n-- && *s) *p++ = *s++; *p = 0; return d; }
int __cdecl rk_impl_strcmp(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return (unsigned char)*a - (unsigned char)*b; }
int __cdecl rk_impl_strncmp(const char *a, const char *b, size_t n)
{ for (; n; n--, a++, b++) { if (*a != *b) return (unsigned char)*a - (unsigned char)*b; if (!*a) break; } return 0; }
char *__cdecl rk_impl_strchr(const char *s, int c) { for (;; s++) { if (*s == (char)c) return (char *)s; if (!*s) return NULL; } }
char *__cdecl rk_impl_strrchr(const char *s, int c) { const char *r = NULL; for (;; s++) { if (*s == (char)c) r = s; if (!*s) return (char *)r; } }
size_t __cdecl rk_impl_strspn(const char *s, const char *set)
{ size_t n = 0; while (s[n] && rk_impl_strchr(set, s[n])) n++; return n; }
char *__cdecl rk_impl__strlwr(char *s) { char *p = s; for (; *p; p++) *p = (char)rx_lower((unsigned char)*p); return s; }
char *__cdecl rk_impl__strupr(char *s) { char *p = s; for (; *p; p++) *p = (char)rx_upper((unsigned char)*p); return s; }
char *__cdecl rk_impl__strrev(char *s) { size_t n = rx_strlen(s), i; for (i = 0; i < n / 2; i++) { char t = s[i]; s[i] = s[n - 1 - i]; s[n - 1 - i] = t; } return s; }
char *__cdecl rk_impl__strset(char *s, int c) { char *p = s; while (*p) *p++ = (char)c; return s; }
char *__cdecl rk_impl__strnset(char *s, int c, size_t n) { char *p = s; while (n-- && *p) *p++ = (char)c; return s; }
int __cdecl rk_impl_tolower(int c) { return rx_lower(c); }
int __cdecl rk_impl_toupper(int c) { return rx_upper(c); }
int __cdecl rk_impl_isdigit(int c) { return c >= '0' && c <= '9'; }
int __cdecl rk_impl_islower(int c) { return c >= 'a' && c <= 'z'; }
int __cdecl rk_impl_isupper(int c) { return c >= 'A' && c <= 'Z'; }
int __cdecl rk_impl_isspace(int c) { return c == ' ' || (c >= 9 && c <= 13); }
int __cdecl rk_impl_isxdigit(int c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); }
int __cdecl rk_impl_isprint(int c) { return c >= 0x20 && c < 0x7F; }
WCHAR __cdecl rk_impl_towlower(WCHAR c) { return (WCHAR)((c >= 'A' && c <= 'Z') ? c + 32 : c); }
WCHAR __cdecl rk_impl_towupper(WCHAR c) { return (WCHAR)((c >= 'a' && c <= 'z') ? c - 32 : (c < 128 ? c : (s_RtlUpcaseUnicodeChar ? s_RtlUpcaseUnicodeChar(c) : c))); }
long __cdecl rk_impl_atol(const char *s)
{
    long v = 0; int neg = 0;
    while (rk_impl_isspace((unsigned char)*s)) s++;
    if (*s == '-' || *s == '+') neg = *s++ == '-';
    while (*s >= '0' && *s <= '9') v = v * 10 + (*s++ - '0');
    return neg ? -v : v;
}
int __cdecl rk_impl_atoi(const char *s) { return (int)rk_impl_atol(s); }
static ULONG s_seed = 1;
int __cdecl rk_impl_rand(void) { s_seed = s_seed * 214013UL + 2531011UL; return (int)((s_seed >> 16) & 0x7FFF); }
void __cdecl rk_impl_srand(unsigned s) { s_seed = s; }
WCHAR *__cdecl rk_impl_wcscat(WCHAR *d, const WCHAR *s) { WCHAR *p = d + rx_wcslen(d); while ((*p++ = *s++) != 0) ; return d; }
WCHAR *__cdecl rk_impl_wcsncat(WCHAR *d, const WCHAR *s, size_t n) { WCHAR *p = d + rx_wcslen(d); while (n-- && *s) *p++ = *s++; *p = 0; return d; }
int __cdecl rk_impl_wcscmp(const WCHAR *a, const WCHAR *b) { while (*a && *a == *b) { a++; b++; } return (int)*a - (int)*b; }
int __cdecl rk_impl_wcsncmp(const WCHAR *a, const WCHAR *b, size_t n)
{ for (; n; n--, a++, b++) { if (*a != *b) return (int)*a - (int)*b; if (!*a) break; } return 0; }
WCHAR *__cdecl rk_impl_wcsncpy(WCHAR *d, const WCHAR *s, size_t n)
{ size_t i = 0; for (; i < n && s[i]; i++) d[i] = s[i]; for (; i < n; i++) d[i] = 0; return d; }
WCHAR *__cdecl rk_impl_wcsrchr(const WCHAR *s, WCHAR c) { const WCHAR *r = NULL; for (;; s++) { if (*s == c) r = s; if (!*s) return (WCHAR *)r; } }
size_t __cdecl rk_impl_wcsspn(const WCHAR *s, const WCHAR *set)
{ size_t n = 0; for (; s[n]; n++) { const WCHAR *q = set; while (*q && *q != s[n]) q++; if (!*q) break; } return n; }
int __cdecl rk_impl__wcsicmp(const WCHAR *a, const WCHAR *b)
{ for (;; a++, b++) { WCHAR x = rk_impl_towlower(*a), y = rk_impl_towlower(*b); if (x != y) return (int)x - (int)y; if (!x) return 0; } }
WCHAR *__cdecl rk_impl__wcslwr(WCHAR *s) { WCHAR *p = s; for (; *p; p++) *p = rk_impl_towlower(*p); return s; }
WCHAR *__cdecl rk_impl__wcsupr(WCHAR *s) { WCHAR *p = s; for (; *p; p++) *p = rk_impl_towupper(*p); return s; }
WCHAR *__cdecl rk_impl__wcsrev(WCHAR *s) { size_t n = rx_wcslen(s), i; for (i = 0; i < n / 2; i++) { WCHAR t = s[i]; s[i] = s[n - 1 - i]; s[n - 1 - i] = t; } return s; }
WCHAR *__cdecl rk_impl__wcsnset(WCHAR *s, WCHAR c, size_t n) { WCHAR *p = s; while (n-- && *p) *p++ = c; return s; }
WCHAR *__cdecl rk_impl__itow(int v, WCHAR *o, int radix)
{
    WCHAR t[34]; int n = 0, neg = 0; unsigned u = (unsigned)v; WCHAR *p = o;
    if (radix == 10 && v < 0) { neg = 1; u = (unsigned)-v; }
    do { unsigned d = u % (unsigned)radix; t[n++] = (WCHAR)(d < 10 ? '0' + d : 'a' + d - 10); u /= (unsigned)radix; } while (u);
    if (neg) *p++ = '-';
    while (n) *p++ = t[--n];
    *p = 0;
    return o;
}
/* the system's code page: NT 3.1's kernel is single-byte here (ANSI = Latin-1 range) */
size_t __cdecl rk_impl_mbstowcs(WCHAR *d, const char *s, size_t n)
{ size_t i = 0; if (!d) return rx_strlen(s); for (; i < n && s[i]; i++) d[i] = (UCHAR)s[i]; if (i < n) d[i] = 0; return i; }
size_t __cdecl rk_impl_wcstombs(char *d, const WCHAR *s, size_t n)
{ size_t i = 0; if (!d) return rx_wcslen(s); for (; i < n && s[i]; i++) d[i] = s[i] < 256 ? (char)s[i] : '?'; if (i < n) d[i] = 0; return i; }
int __cdecl rk_impl_mbtowc(WCHAR *d, const char *s, size_t n) { if (!s || !n) return 0; if (d) *d = (UCHAR)*s; return *s ? 1 : 0; }
int __cdecl rk_impl_wctomb(char *d, WCHAR c) { if (!d) return 0; *d = c < 256 ? (char)c : '?'; return 1; }
static void q_swap(char *a, char *b, size_t n) { while (n--) { char t = *a; *a++ = *b; *b++ = t; } }
void __cdecl rk_impl_qsort(void *base, size_t num, size_t width, int (__cdecl *cmp)(const void *, const void *))
{
    /* shell sort: no recursion on a kernel stack */
    size_t gap, i, j; char *b = base;
    for (gap = num / 2; gap; gap /= 2)
        for (i = gap; i < num; i++)
            for (j = i; j >= gap && cmp(b + (j - gap) * width, b + j * width) > 0; j -= gap)
                q_swap(b + (j - gap) * width, b + j * width, width);
}
int __cdecl rk_impl__purecall(void) { if (s_KeBugCheckEx) s_KeBugCheckEx(0x52455801, 0, 0, 0, 0); return 0; }

/* ---- printf: one engine for narrow / wide format and output ----
 * %s %S %ls %ws %hs %c %C %d %i %u %x %X %o %p %Z %wZ %%, flags - 0 + space #,
 * width, precision, sizes l h w I64 ll */
typedef struct { void *o; size_t cap, at; int wide; } RX_OUT;
static void put(RX_OUT *t, unsigned c)
{
    if (t->at < t->cap) { if (t->wide) ((WCHAR *)t->o)[t->at] = (WCHAR)c; else ((char *)t->o)[t->at] = (char)c; }
    t->at++;
}
static int fmt(RX_OUT *t, const void *fv, int wf, va_list ap)
{
    const char *fa = fv; const WCHAR *fw = fv; size_t i = 0;
#define FC(k) (wf ? (unsigned)fw[k] : (unsigned)(unsigned char)fa[k])
    while (FC(i)) {
        int left = 0, zero = 0, plus = 0, space = 0, alt = 0, width = 0, prec = -1, l = 0, h = 0, q64 = 0; unsigned c;
        if (FC(i) != '%') { put(t, FC(i)); i++; continue; }
        i++;
        if (FC(i) == '%') { put(t, '%'); i++; continue; }
        for (;; i++) {
            c = FC(i);
            if (c == '-') left = 1; else if (c == '0') zero = 1; else if (c == '+') plus = 1;
            else if (c == ' ') space = 1; else if (c == '#') alt = 1; else break;
        }
        if (FC(i) == '*') { width = va_arg(ap, int); if (width < 0) { left = 1; width = -width; } i++; }
        else while (FC(i) >= '0' && FC(i) <= '9') { width = width * 10 + (int)(FC(i) - '0'); i++; }
        if (FC(i) == '.') {
            i++; prec = 0;
            if (FC(i) == '*') { prec = va_arg(ap, int); i++; }
            else while (FC(i) >= '0' && FC(i) <= '9') { prec = prec * 10 + (int)(FC(i) - '0'); i++; }
        }
        for (;;) {
            c = FC(i);
            if (c == 'l') { if (FC(i + 1) == 'l') { q64 = 1; i++; } else l = 1; i++; }
            else if (c == 'w') { l = 1; i++; }
            else if (c == 'h') { h = 1; i++; }
            else if (c == 'I' && FC(i + 1) == '6' && FC(i + 2) == '4') { q64 = 1; i += 3; }
            else if (c == 'I' && FC(i + 1) == '3' && FC(i + 2) == '2') { i += 3; }
            else break;
        }
        c = FC(i);
        if (!c) break;
        i++;
        if (c == 's' || c == 'S' || c == 'Z') {
            const void *s; int ws, n = 0, k;
            if (c == 'Z') {
                PUNICODE_STRING u = va_arg(ap, PUNICODE_STRING);   /* ANSI_STRING has the same layout */
                ws = l;
                if (u && u->Buffer) { s = u->Buffer; n = u->Length / (ws ? 2 : 1); if (prec >= 0 && n > prec) n = prec; }
                else { s = "(null)"; ws = 0; n = 6; }
            } else {
                ws = (c == 's') ? (l ? 1 : h ? 0 : wf) : (h ? 0 : l ? 1 : !wf);
                s = va_arg(ap, const void *);
                if (!s) { s = "(null)"; ws = 0; }
                if (ws) { const WCHAR *w = s; while (w[n] && (prec < 0 || n < prec)) n++; }
                else { const char *a = s; while (a[n] && (prec < 0 || n < prec)) n++; }
            }
            if (!left) for (k = n; k < width; k++) put(t, ' ');
            for (k = 0; k < n; k++) put(t, ws ? ((const WCHAR *)s)[k] : (unsigned char)((const char *)s)[k]);
            if (left) for (k = n; k < width; k++) put(t, ' ');
        } else if (c == 'c' || c == 'C') {
            int k; unsigned ch = (unsigned)va_arg(ap, int);
            if (!left) for (k = 1; k < width; k++) put(t, ' ');
            put(t, (c == 'c' && !l && !wf) || h ? (ch & 0xFF) : (ch & 0xFFFF));
            if (left) for (k = 1; k < width; k++) put(t, ' ');
        } else if (c == 'd' || c == 'i' || c == 'u' || c == 'x' || c == 'X' || c == 'o' || c == 'p') {
            unsigned long long v; int neg = 0, base = (c == 'o') ? 8 : (c == 'd' || c == 'i' || c == 'u') ? 10 : 16;
            char d[24]; int n = 0, k, pre = 0, digits; const char *dig = (c == 'X' || c == 'p') ? "0123456789ABCDEF" : "0123456789abcdef";
            if (q64) v = va_arg(ap, unsigned long long); else v = va_arg(ap, unsigned int);
            if (c == 'd' || c == 'i') {
                if (q64 && (long long)v < 0) { neg = 1; v = (unsigned long long)(-(long long)v); }
                else if (!q64) { int s = (int)(unsigned)v; if (h) s = (short)s; if (s < 0) { neg = 1; v = (unsigned)(-s); } else v = (unsigned)s; }
            } else if (h && !q64) v &= 0xFFFF;
            if (c == 'p') { if (prec < 0) prec = 8; }
            if (!(v == 0 && prec == 0)) do { d[n++] = dig[v % (unsigned)base]; v /= (unsigned)base; } while (v && n < 23);
            digits = n < prec ? prec : n;
            pre = (neg || plus || space) + ((alt && base == 16 && n) ? 2 : 0);
            if (!left && !(zero && prec < 0)) for (k = digits + pre; k < width; k++) put(t, ' ');
            if (neg) put(t, '-'); else if (plus && (c == 'd' || c == 'i')) put(t, '+'); else if (space && (c == 'd' || c == 'i')) put(t, ' ');
            if (alt && base == 16 && n) { put(t, '0'); put(t, c == 'X' ? 'X' : 'x'); }
            if (!left && zero && prec < 0) for (k = digits + pre; k < width; k++) put(t, '0');
            for (k = n; k < digits; k++) put(t, '0');
            while (n) put(t, (unsigned char)d[--n]);
            if (left) for (k = digits + pre; k < width; k++) put(t, ' ');
        } else if (c == 'n') {
            int *p = va_arg(ap, int *); if (p) *p = (int)t->at;
        } else {
            put(t, c);
        }
    }
#undef FC
    return (int)t->at;
}
/* _snprintf / _vsnwprintf: count without the zero, -1 (and no zero) when cut short */
static int sn_end(RX_OUT *t)
{
    if (t->at < t->cap) { put(t, 0); return (int)t->at - 1; }
    return -1;
}
int __cdecl rk_impl__vsnprintf_x(char *o, size_t n, const char *f, va_list ap) { RX_OUT t = { o, n, 0, 0 }; fmt(&t, f, 0, ap); return sn_end(&t); }
int __cdecl rk_impl__snprintf(char *o, size_t n, const char *f, ...) { va_list ap; int r; va_start(ap, f); r = rk_impl__vsnprintf_x(o, n, f, ap); va_end(ap); return r; }
int __cdecl rk_impl__vsnwprintf(WCHAR *o, size_t n, const WCHAR *f, va_list ap) { RX_OUT t = { o, n, 0, 1 }; fmt(&t, f, 1, ap); return sn_end(&t); }
int __cdecl rk_impl__snwprintf(WCHAR *o, size_t n, const WCHAR *f, ...) { va_list ap; int r; va_start(ap, f); r = rk_impl__vsnwprintf(o, n, f, ap); va_end(ap); return r; }
int __cdecl rk_impl_vsprintf(char *o, const char *f, va_list ap) { RX_OUT t = { o, (size_t)-1 / 2, 0, 0 }; fmt(&t, f, 0, ap); put(&t, 0); return (int)t.at - 1; }
int __cdecl rk_impl_swprintf(WCHAR *o, const WCHAR *f, ...) { va_list ap; RX_OUT t = { o, (size_t)-1 / 4, 0, 1 }; va_start(ap, f); fmt(&t, f, 1, ap); va_end(ap); put(&t, 0); return (int)t.at - 1; }
ULONG NTAPI rk_impl_vDbgPrintEx(ULONG comp, ULONG level, PCCH f, va_list ap)
{
    char b[512]; RX_OUT t = { b, sizeof b - 1, 0, 0 };
    (void)comp; (void)level;
    fmt(&t, f, 0, ap); b[t.at < sizeof b - 1 ? t.at : sizeof b - 1] = 0;
    if (s_DbgPrint) s_DbgPrint("%s", b);
    return 0;
}
ULONG NTAPI rk_impl_vDbgPrintExWithPrefix(PCCH pre, ULONG comp, ULONG level, PCCH f, va_list ap)
{ if (s_DbgPrint && pre) s_DbgPrint("%s", pre); return rk_impl_vDbgPrintEx(comp, level, f, ap); }
ULONG __cdecl rk_impl_DbgPrintEx(ULONG comp, ULONG level, PCCH f, ...)
{ va_list ap; ULONG r; va_start(ap, f); r = rk_impl_vDbgPrintEx(comp, level, f, ap); va_end(ap); return r; }

/* ===================== locks, lists, objects ===================== */
static KIRQL rx_lock(PKSPIN_LOCK l) { KIRQL o; s_KeAcquireSpinLock(l, &o); return o; }
static void rx_unlock(PKSPIN_LOCK l, KIRQL o) { s_KeReleaseSpinLock(l, o); }

KIRQL FASTCALL rk_impl_KfAcquireSpinLock(PKSPIN_LOCK l) { return rx_lock(l); }
VOID FASTCALL rk_impl_KfReleaseSpinLock(PKSPIN_LOCK l, KIRQL o) { rx_unlock(l, o); }
KIRQL FASTCALL rk_impl_KeAcquireSpinLockRaiseToSynch(PKSPIN_LOCK l) { return rx_lock(l); }
VOID FASTCALL rk_impl_KefAcquireSpinLockAtDpcLevel(PKSPIN_LOCK l) { s_KeAcquireSpinLockAtDpcLevel(l); }
VOID FASTCALL rk_impl_KefReleaseSpinLockFromDpcLevel(PKSPIN_LOCK l) { s_KeReleaseSpinLockFromDpcLevel(l); }
/* in-stack queued spin locks: the handle keeps the lock and the old IRQL */
typedef struct { PVOID next; PKSPIN_LOCK lock; KIRQL old; } RX_LQH;
VOID FASTCALL rk_impl_KeAcquireInStackQueuedSpinLock(PKSPIN_LOCK l, RX_LQH *h) { h->next = NULL; h->lock = l; h->old = rx_lock(l); }
VOID FASTCALL rk_impl_KeReleaseInStackQueuedSpinLock(RX_LQH *h) { rx_unlock(h->lock, h->old); }
VOID FASTCALL rk_impl_KeAcquireInStackQueuedSpinLockAtDpcLevel(PKSPIN_LOCK l, RX_LQH *h) { h->next = NULL; h->lock = l; s_KeAcquireSpinLockAtDpcLevel(l); }
VOID FASTCALL rk_impl_KeReleaseInStackQueuedSpinLockFromDpcLevel(RX_LQH *h) { s_KeReleaseSpinLockFromDpcLevel(h->lock); }
VOID FASTCALL rk_impl_KeAcquireInStackQueuedSpinLockRaiseToSynch(PKSPIN_LOCK l, RX_LQH *h) { h->next = NULL; h->lock = l; h->old = rx_lock(l); }

/* NT 3.1's driver object has room for the requests 0 to 15h only; a driver of
 * today puts its functions for 16h (power), 17h (WMI) and 1Bh (Plug and Play)
 * behind it, and a request with such a number jumps to whatever stands there
 * (measured: USBHUB.SYS sends one of 1Bh to its own device and counts on the
 * system's "invalid request" - STOP 1E at address 0).  rk_driver_entry_c keeps
 * those functions (RX_MORE); these requests are dispatched here. */
#define RX_ENTRIES(drv) (((int)*(PUSHORT)((PUCHAR)(drv) + 2) - 0x38) / 4)              /* DRIVER_OBJECT: Size at 2, MajorFunction[] at 38h */
static PVOID rx_more(PVOID drv, int major);
static PVOID (*s_host)(const char *);
static NTSTATUS call_driver(PDEVICE_OBJECT d, PIRP irp)
{
    static VOID (NTAPI *done)(PIRP, CCHAR); PIO_STACK_LOCATION sl; int n = RX_ENTRIES(d->DriverObject); NTSTATUS (NTAPI *f)(PDEVICE_OBJECT, PIRP);
    if (n >= 0x1C || n <= 0) return s_IoCallDriver(d, irp);
    sl = irp->Tail.Overlay.CurrentStackLocation - 1;
    if (sl->MajorFunction < n) return s_IoCallDriver(d, irp);
    irp->CurrentLocation--; irp->Tail.Overlay.CurrentStackLocation = sl; sl->DeviceObject = d;
    f = (NTSTATUS (NTAPI *)(PDEVICE_OBJECT, PIRP))rx_more(d->DriverObject, sl->MajorFunction);
    if (f) return f(d, irp);
    if (!done) done = (VOID (NTAPI *)(PIRP, CCHAR))s_host("IoCompleteRequest");
    irp->IoStatus.Status = STATUS_INVALID_DEVICE_REQUEST; irp->IoStatus.Information = 0; done(irp, IO_NO_INCREMENT);
    return STATUS_INVALID_DEVICE_REQUEST;
}
NTSTATUS FASTCALL rk_impl_IofCallDriver(PDEVICE_OBJECT d, PIRP irp) { return call_driver(d, irp); }
NTSTATUS NTAPI rk_impl_PoCallDriver(PDEVICE_OBJECT d, PIRP irp) { return call_driver(d, irp); }
VOID NTAPI rk_impl_PoStartNextPowerIrp(PIRP irp) { (void)irp; }          /* NT 3.x sends no power IRPs */
LONG NTAPI rk_impl_PoSetPowerState(PDEVICE_OBJECT d, ULONG type, ULONG state) { (void)d; (void)type; (void)state; return 1; /* PowerDeviceD0 / PowerSystemWorking */ }
/* NDIS.SYS before Windows NT 4.0: these two were macros of its header and not functions (VMware 1.0's VMNET.SYS on NT 3.51).
 * A pool is { spin lock (8 bytes), first free packet, length of a packet, the packets }; NdisAllocatePacket takes the first free
 * one and has the next in the packet's Head (at 8); at 10h a packet has its pool. */
VOID NTAPI rk_impl_NdisFreePacket(PUCHAR k)
{
    PUCHAR pool = *(PUCHAR *)(k + 0x10); KIRQL o = rx_lock((PKSPIN_LOCK)pool);
    *(PVOID *)(k + 8) = *(PVOID *)(pool + 8); *(PVOID *)(pool + 8) = k;
    rx_unlock((PKSPIN_LOCK)pool, o);
}
VOID NTAPI rk_impl_NdisFreePacketPool(PVOID pool) { s_ExFreePool(pool); }
LONG_PTR FASTCALL rk_impl_ObfReferenceObject(PVOID o) { s_ObReferenceObjectByPointer(o, 0, NULL, KernelMode); return 1; }
LONG_PTR FASTCALL rk_impl_ObfDereferenceObject(PVOID o) { s_ObDereferenceObject(o); return 0; }

PLIST_ENTRY FASTCALL rk_impl_ExfInterlockedInsertHeadList(PLIST_ENTRY h, PLIST_ENTRY e, PKSPIN_LOCK l) { return s_ExInterlockedInsertHeadList(h, e, l); }
PLIST_ENTRY FASTCALL rk_impl_ExfInterlockedInsertTailList(PLIST_ENTRY h, PLIST_ENTRY e, PKSPIN_LOCK l) { return s_ExInterlockedInsertTailList(h, e, l); }
PLIST_ENTRY FASTCALL rk_impl_ExfInterlockedRemoveHeadList(PLIST_ENTRY h, PKSPIN_LOCK l) { return s_ExInterlockedRemoveHeadList(h, l); }
PSINGLE_LIST_ENTRY FASTCALL rk_impl_ExfInterlockedPopEntryList(PSINGLE_LIST_ENTRY h, PKSPIN_LOCK l) { return s_ExInterlockedPopEntryList(h, l); }
PSINGLE_LIST_ENTRY FASTCALL rk_impl_ExfInterlockedPushEntryList(PSINGLE_LIST_ENTRY h, PSINGLE_LIST_ENTRY e, PKSPIN_LOCK l) { return s_ExInterlockedPushEntryList(h, e, l); }
ULONG FASTCALL rk_impl_ExfInterlockedAddUlong(PULONG a, ULONG v, PKSPIN_LOCK l) { return s_ExInterlockedAddUlong(a, v, l); }
LONG FASTCALL rk_impl_Exfi386InterlockedExchangeUlong(PULONG t, ULONG v) { return (LONG)__sync_lock_test_and_set(t, v); }

/* SLIST: header = { Next, Depth (USHORT), Sequence (USHORT) }; one lock for all */
typedef struct { PSINGLE_LIST_ENTRY next; USHORT depth, seq; } RX_SLIST;
static KSPIN_LOCK s_slock;
PSINGLE_LIST_ENTRY FASTCALL rk_impl_InterlockedPopEntrySList(RX_SLIST *h)
{
    KIRQL o = rx_lock(&s_slock); PSINGLE_LIST_ENTRY e = h->next;
    if (e) { h->next = e->Next; h->depth--; h->seq++; }
    rx_unlock(&s_slock, o);
    return e;
}
PSINGLE_LIST_ENTRY FASTCALL rk_impl_InterlockedPushEntrySList(RX_SLIST *h, PSINGLE_LIST_ENTRY e)
{
    KIRQL o = rx_lock(&s_slock); PSINGLE_LIST_ENTRY f = h->next;
    e->Next = f; h->next = e; h->depth++; h->seq++;
    rx_unlock(&s_slock, o);
    return f;
}
PSINGLE_LIST_ENTRY FASTCALL rk_impl_ExInterlockedPopEntrySList(RX_SLIST *h, PKSPIN_LOCK l) { (void)l; return rk_impl_InterlockedPopEntrySList(h); }
PSINGLE_LIST_ENTRY FASTCALL rk_impl_ExInterlockedPushEntrySList(RX_SLIST *h, PSINGLE_LIST_ENTRY e, PKSPIN_LOCK l) { (void)l; return rk_impl_InterlockedPushEntrySList(h, e); }
PSINGLE_LIST_ENTRY FASTCALL rk_impl_ExInterlockedFlushSList(RX_SLIST *h)
{
    KIRQL o = rx_lock(&s_slock); PSINGLE_LIST_ENTRY e = h->next;
    h->next = NULL; h->depth = 0;
    rx_unlock(&s_slock, o);
    return e;
}

/* lookaside lists (XP layout): depth 0, so the drivers' inline code always
 * calls Allocate / Free - pool, no caching */
typedef PVOID (NTAPI *RX_ALLOC)(POOL_TYPE, SIZE_T, ULONG);
typedef VOID (NTAPI *RX_FREE)(PVOID);
typedef struct {
    RX_SLIST list; USHORT depth, maxdepth; ULONG totalalloc, allocmiss, totalfree, freemiss;
    POOL_TYPE type; ULONG tag, size; RX_ALLOC alloc; RX_FREE freef; LIST_ENTRY le; ULONG lasta, lastm, fut[2];
} RX_LOOKASIDE;
extern PVOID NTAPI rk_impl_ExAllocatePoolWithTag(POOL_TYPE, SIZE_T, ULONG);
static PVOID NTAPI rx_la_alloc(POOL_TYPE t, SIZE_T n, ULONG tag) { return rk_impl_ExAllocatePoolWithTag(t, n, tag); }
static VOID NTAPI rx_la_free(PVOID p) { s_ExFreePool(p); }
static void la_init(RX_LOOKASIDE *l, RX_ALLOC a, RX_FREE f, POOL_TYPE t, ULONG size, ULONG tag)
{
    rk_impl_memset(l, 0, sizeof *l);
    l->type = t; l->tag = tag; l->size = size;
    l->alloc = a ? a : rx_la_alloc; l->freef = f ? f : rx_la_free;
    l->le.Flink = l->le.Blink = &l->le;
}
VOID NTAPI rk_impl_ExInitializeNPagedLookasideList(RX_LOOKASIDE *l, RX_ALLOC a, RX_FREE f, ULONG flags, SIZE_T size, ULONG tag, USHORT depth)
{ (void)flags; (void)depth; la_init(l, a, f, NonPagedPool, (ULONG)size, tag); }
VOID NTAPI rk_impl_ExInitializePagedLookasideList(RX_LOOKASIDE *l, RX_ALLOC a, RX_FREE f, ULONG flags, SIZE_T size, ULONG tag, USHORT depth)
{ (void)flags; (void)depth; la_init(l, a, f, PagedPool, (ULONG)size, tag); }
VOID NTAPI rk_impl_ExDeleteNPagedLookasideList(RX_LOOKASIDE *l)
{ PSINGLE_LIST_ENTRY e; while ((e = rk_impl_InterlockedPopEntrySList(&l->list)) != NULL) l->freef(e); }
VOID NTAPI rk_impl_ExDeletePagedLookasideList(RX_LOOKASIDE *l) { rk_impl_ExDeleteNPagedLookasideList(l); }
PVOID NTAPI rk_impl_ExAllocateFromPagedLookasideList(RX_LOOKASIDE *l) { l->totalalloc++; l->allocmiss++; return l->alloc(l->type, l->size, l->tag); }
VOID NTAPI rk_impl_ExFreeToPagedLookasideList(RX_LOOKASIDE *l, PVOID p) { l->totalfree++; l->freemiss++; l->freef(p); }

/* fast mutexes (XP layout: Count, Owner, Contention, Event, OldIrql) */
typedef struct { LONG count; PVOID owner; ULONG contention; KEVENT ev; ULONG oldirql; } RX_FMUTEX;
VOID FASTCALL rk_impl_ExAcquireFastMutexUnsafe(RX_FMUTEX *m)
{
    if (__sync_sub_and_fetch(&m->count, 1) != 0) { m->contention++; s_KeWaitForSingleObject(&m->ev, Executive, KernelMode, FALSE, NULL); }
    m->owner = s_KeGetCurrentThread();
}
VOID FASTCALL rk_impl_ExReleaseFastMutexUnsafe(RX_FMUTEX *m)
{
    m->owner = NULL;
    if (__sync_add_and_fetch(&m->count, 1) <= 0) s_KeSetEvent(&m->ev, 0, FALSE);
}
VOID FASTCALL rk_impl_ExAcquireFastMutex(RX_FMUTEX *m)
{ KIRQL o; s_KeRaiseIrql(APC_LEVEL, &o); rk_impl_ExAcquireFastMutexUnsafe(m); m->oldirql = o; }
VOID FASTCALL rk_impl_ExReleaseFastMutex(RX_FMUTEX *m)
{ KIRQL o = (KIRQL)m->oldirql; rk_impl_ExReleaseFastMutexUnsafe(m); s_KeLowerIrql(o); }
BOOLEAN FASTCALL rk_impl_ExTryToAcquireFastMutex(RX_FMUTEX *m)
{
    KIRQL o; s_KeRaiseIrql(APC_LEVEL, &o);
    if (__sync_val_compare_and_swap(&m->count, 1, 0) == 1) { m->owner = s_KeGetCurrentThread(); m->oldirql = o; return TRUE; }
    s_KeLowerIrql(o);
    return FALSE;
}

/* executive resources (ERESOURCE "lite", 0x38 bytes in XP): REXK keeps its
 * own reader / writer lock in that space */
typedef struct { KSPIN_LOCK lock; PVOID owner; LONG shared; USHORT excl, wait_ex; LONG wait_sh; KEVENT ev_ex, ev_sh; } RX_RES;
NTSTATUS NTAPI rk_impl_ExInitializeResourceLite(RX_RES *r)
{
    rk_impl_memset(r, 0, sizeof *r);
    s_KeInitializeEvent(&r->ev_ex, SynchronizationEvent, FALSE);
    s_KeInitializeEvent(&r->ev_sh, SynchronizationEvent, FALSE);
    return STATUS_SUCCESS;
}
NTSTATUS NTAPI rk_impl_ExReinitializeResourceLite(RX_RES *r) { return rk_impl_ExInitializeResourceLite(r); }
NTSTATUS NTAPI rk_impl_ExDeleteResourceLite(RX_RES *r) { (void)r; return STATUS_SUCCESS; }
BOOLEAN NTAPI rk_impl_ExAcquireResourceExclusiveLite(RX_RES *r, BOOLEAN wait)
{
    PVOID me = s_KeGetCurrentThread();
    for (;;) {
        KIRQL o = rx_lock(&r->lock);
        if ((r->excl == 0 && r->shared == 0) || (r->excl && r->owner == me)) { r->owner = me; r->excl++; rx_unlock(&r->lock, o); return TRUE; }
        if (!wait) { rx_unlock(&r->lock, o); return FALSE; }
        r->wait_ex++;
        rx_unlock(&r->lock, o);
        s_KeWaitForSingleObject(&r->ev_ex, Executive, KernelMode, FALSE, NULL);
        o = rx_lock(&r->lock); r->wait_ex--; rx_unlock(&r->lock, o);
    }
}
static BOOLEAN res_shared(RX_RES *r, BOOLEAN wait, int yield)
{
    PVOID me = s_KeGetCurrentThread();
    for (;;) {
        KIRQL o = rx_lock(&r->lock);
        if (r->excl && r->owner == me) { r->excl++; rx_unlock(&r->lock, o); return TRUE; }
        if (r->excl == 0 && !(yield && r->wait_ex && r->shared == 0)) {
            r->shared++;
            if (r->wait_sh) s_KeSetEvent(&r->ev_sh, 0, FALSE);       /* let the next shared waiter in too */
            rx_unlock(&r->lock, o);
            return TRUE;
        }
        if (!wait) { rx_unlock(&r->lock, o); return FALSE; }
        r->wait_sh++;
        rx_unlock(&r->lock, o);
        s_KeWaitForSingleObject(&r->ev_sh, Executive, KernelMode, FALSE, NULL);
        o = rx_lock(&r->lock); r->wait_sh--; rx_unlock(&r->lock, o);
    }
}
BOOLEAN NTAPI rk_impl_ExAcquireResourceSharedLite(RX_RES *r, BOOLEAN wait) { return res_shared(r, wait, 0); }
BOOLEAN NTAPI rk_impl_ExAcquireSharedStarveExclusive(RX_RES *r, BOOLEAN wait) { return res_shared(r, wait, 0); }
BOOLEAN NTAPI rk_impl_ExAcquireSharedWaitForExclusive(RX_RES *r, BOOLEAN wait) { return res_shared(r, wait, 1); }
VOID NTAPI rk_impl_ExReleaseResourceForThreadLite(RX_RES *r, PVOID thread)
{
    KIRQL o = rx_lock(&r->lock);
    (void)thread;
    if (r->excl) { if (--r->excl == 0) r->owner = NULL; }
    else if (r->shared) r->shared--;
    if (r->excl == 0) {
        if (r->shared == 0 && r->wait_ex) s_KeSetEvent(&r->ev_ex, 0, FALSE);
        else if (r->wait_sh) s_KeSetEvent(&r->ev_sh, 0, FALSE);
    }
    rx_unlock(&r->lock, o);
}
VOID FASTCALL rk_impl_ExReleaseResourceLite(RX_RES *r) { rk_impl_ExReleaseResourceForThreadLite(r, NULL); }
VOID NTAPI rk_impl_ExConvertExclusiveToSharedLite(RX_RES *r)
{
    KIRQL o = rx_lock(&r->lock);
    r->shared += r->excl; r->excl = 0; r->owner = NULL;
    if (r->wait_sh) s_KeSetEvent(&r->ev_sh, 0, FALSE);
    rx_unlock(&r->lock, o);
}
BOOLEAN NTAPI rk_impl_ExIsResourceAcquiredExclusiveLite(RX_RES *r) { return r->excl && r->owner == s_KeGetCurrentThread(); }
USHORT NTAPI rk_impl_ExIsResourceAcquiredSharedLite(RX_RES *r) { return (USHORT)(rk_impl_ExIsResourceAcquiredExclusiveLite(r) ? r->excl : r->shared); }
ULONG NTAPI rk_impl_ExGetExclusiveWaiterCount(RX_RES *r) { return r->wait_ex; }
ULONG NTAPI rk_impl_ExGetSharedWaiterCount(RX_RES *r) { return (ULONG)r->wait_sh; }
VOID NTAPI rk_impl_ExSetResourceOwnerPointer(RX_RES *r, PVOID p) { if (r->excl) r->owner = p; }
VOID NTAPI rk_impl_ExDisableResourceBoostLite(RX_RES *r) { (void)r; }

/* work items */
typedef struct { WORK_QUEUE_ITEM wq; PDEVICE_OBJECT dev; VOID (NTAPI *routine)(PDEVICE_OBJECT, PVOID); PVOID ctx; } RX_WORK;
static VOID NTAPI work_run(PVOID p)
{
    RX_WORK *w = p; PDEVICE_OBJECT d = w->dev;
    w->routine(d, w->ctx);
    s_ObDereferenceObject(d);
}
RX_WORK *NTAPI rk_impl_IoAllocateWorkItem(PDEVICE_OBJECT d)
{
    RX_WORK *w = s_ExAllocatePool(NonPagedPool, sizeof *w);
    if (w) { rk_impl_memset(w, 0, sizeof *w); w->dev = d; }
    return w;
}
VOID NTAPI rk_impl_IoFreeWorkItem(RX_WORK *w) { s_ExFreePool(w); }
VOID NTAPI rk_impl_IoQueueWorkItem(RX_WORK *w, VOID (NTAPI *routine)(PDEVICE_OBJECT, PVOID), ULONG queue, PVOID ctx)
{
    w->routine = routine; w->ctx = ctx;
    s_ObReferenceObjectByPointer(w->dev, 0, NULL, KernelMode);
    w->wq.List.Flink = NULL;
    w->wq.WorkerRoutine = work_run;
    w->wq.Parameter = w;
    s_ExQueueWorkItem(&w->wq, queue);
}

/* device stacks */
PDEVICE_OBJECT NTAPI rk_impl_IoGetAttachedDevice(PDEVICE_OBJECT d) { while (d->AttachedDevice) d = d->AttachedDevice; return d; }
PDEVICE_OBJECT NTAPI rk_impl_IoGetAttachedDeviceReference(PDEVICE_OBJECT d)
{ d = rk_impl_IoGetAttachedDevice(d); s_ObReferenceObjectByPointer(d, 0, NULL, KernelMode); return d; }
PDEVICE_OBJECT NTAPI rk_impl_IoAttachDeviceToDeviceStack(PDEVICE_OBJECT src, PDEVICE_OBJECT target)
{
    PDEVICE_OBJECT top = rk_impl_IoGetAttachedDevice(target);
    if (!NT_SUCCESS(s_IoAttachDeviceByPointer(src, top))) return NULL;
    return top;
}
VOID NTAPI rk_impl_IoReuseIrp(PIRP irp, NTSTATUS st)
{
    USHORT size = irp->Size; CCHAR n = irp->StackCount;
    s_IoInitializeIrp(irp, size, n);
    irp->IoStatus.Status = st;
}
NTSTATUS NTAPI rk_impl_IoWMIRegistrationControl(PDEVICE_OBJECT d, ULONG action) { (void)d; (void)action; return STATUS_NOT_IMPLEMENTED; }  /* no WMI */

/* ===================== memory ===================== */
PVOID NTAPI rk_impl_MmMapLockedPagesSpecifyCache(PMDL mdl, KPROCESSOR_MODE mode, MEMORY_CACHING_TYPE c, PVOID base, ULONG bugcheck, ULONG prio)
{ (void)c; (void)base; (void)bugcheck; (void)prio; return s_MmMapLockedPages(mdl, mode); }
VOID NTAPI rk_impl_MmFreeContiguousMemorySpecifyCache(PVOID p, SIZE_T n, MEMORY_CACHING_TYPE c) { (void)n; (void)c; s_MmFreeContiguousMemory(p); }
/* REXK's drivers are never paged out on NT 3.x: these keep them resident */
PVOID NTAPI rk_impl_MmPageEntireDriver(PVOID a) { return a; }
VOID NTAPI rk_impl_MmResetDriverPaging(PVOID a) { (void)a; }
PVOID NTAPI rk_impl_MmLockPagableDataSection(PVOID a) { return a; }
PVOID NTAPI rk_impl_MmLockPagableImageSection(PVOID a) { return a; }
VOID NTAPI rk_impl_MmUnlockPagableImageSection(PVOID h) { (void)h; }
VOID NTAPI rk_impl_MmLockPagableSectionByHandle(PVOID h) { (void)h; }
BOOLEAN NTAPI rk_impl_MmIsThisAnNtAsSystem(VOID) { return FALSE; }

/* ===================== kernel ===================== */
ULONGLONG NTAPI rk_impl_KeQueryInterruptTime(VOID)
{ LARGE_INTEGER t; s_KeQueryTickCount(&t); return (ULONGLONG)t.QuadPart * s_KeQueryTimeIncrement(); }
ULONG NTAPI rk_impl_KeQueryActiveProcessors(VOID)
{ int n = s_KeNumberProcessors ? *s_KeNumberProcessors : 1; return n >= 32 ? 0xFFFFFFFFUL : ((1UL << n) - 1); }
/* processor affinity: exact on one processor (nothing to change) */
VOID NTAPI rk_impl_KeSetSystemAffinityThread(ULONG mask) { (void)mask; }
VOID NTAPI rk_impl_KeRevertToUserAffinityThread(VOID) { }
LONG NTAPI rk_impl_KeClearEvent(PRKEVENT e) { return s_KeResetEvent(e); }
/* KePulseEvent (not in NT 3.1; ImDisk's driver imports it): set - every
 * waiter of a notification event, one of a synchronization event, is
 * satisfied then - and reset; the previous state is returned.  Wait=TRUE
 * would leave the dispatcher locked for the caller's next wait; the event is
 * set and reset unlocked instead and that wait runs as an ordinary one. */
/* MmAllocatePagesForMdl (Windows 2000): physical pages outside any address
 * space.  NT 3.x's memory manager gives a driver no such pages; the call
 * answers as when there is no memory to give - NULL - which its callers
 * handle (ImDisk's AWEAlloc driver: the AWE memory request fails, the
 * driver stays loaded). */
PVOID NTAPI rk_impl_MmAllocatePagesForMdl(PHYSICAL_ADDRESS lo, PHYSICAL_ADDRESS hi, PHYSICAL_ADDRESS skip, SIZE_T n)
{ (void)lo; (void)hi; (void)skip; (void)n; return NULL; }
VOID NTAPI rk_impl_MmFreePagesFromMdl(PVOID mdl) { (void)mdl; }       /* never one of REXK's */
LONG NTAPI rk_impl_KePulseEvent(PRKEVENT e, KPRIORITY inc, BOOLEAN wait)
{
    LONG prev;
    (void)wait;
    prev = s_KeSetEvent(e, inc, FALSE);
    s_KeResetEvent(e);
    return prev;
}
VOID NTAPI rk_impl_KeEnterCriticalRegion(VOID)
{
    PUCHAR t = (PUCHAR)s_KeGetCurrentThread();
    if (s_apcoff < 0) return;
    if (s_apcsize == 1) (*(PCHAR)(t + s_apcoff))--;
    else if (s_apcsize == 2) (*(PSHORT)(t + s_apcoff))--;
    else (*(PLONG)(t + s_apcoff))--;
}
BOOLEAN NTAPI rk_impl_KeAreApcsDisabled(VOID)
{
    PUCHAR t = (PUCHAR)s_KeGetCurrentThread(); LONG v = 0;
    if (s_apcoff >= 0) v = s_apcsize == 1 ? *(PCHAR)(t + s_apcoff) : s_apcsize == 2 ? *(PSHORT)(t + s_apcoff) : *(PLONG)(t + s_apcoff);
    return v != 0 || (s_KeGetCurrentIrql && s_KeGetCurrentIrql() >= APC_LEVEL);
}
/* timers: synchronization timers act as notification timers; a period
 * re-arms the timer from REXK's own DPC, which then runs the driver's */
typedef struct { PKTIMER t; PKDPC user; KDPC own; LONG period; } RX_PTIMER;
static RX_PTIMER s_pt[32]; static KSPIN_LOCK s_ptlock;
static VOID NTAPI pt_dpc(PKDPC d, PVOID ctx, PVOID a1, PVOID a2)
{
    RX_PTIMER *p = ctx; LARGE_INTEGER due;
    (void)d;
    if (p->period) { due.QuadPart = -(LONGLONG)p->period * 10000; s_KeSetTimer(p->t, due, &p->own); }
    if (p->user) p->user->DeferredRoutine(p->user, p->user->DeferredContext, a1, a2);
}
VOID NTAPI rk_impl_KeInitializeTimerEx(PKTIMER t, TIMER_TYPE type) { (void)type; s_KeInitializeTimer(t); }
BOOLEAN NTAPI rk_impl_KeSetTimerEx(PKTIMER t, LARGE_INTEGER due, LONG period, PKDPC dpc)
{
    RX_PTIMER *p = NULL; KIRQL o; int i;
    if (period <= 0) return s_KeSetTimer(t, due, dpc);
    o = rx_lock(&s_ptlock);
    for (i = 0; i < 32; i++) if (s_pt[i].t == t) { p = &s_pt[i]; break; }
    if (!p) for (i = 0; i < 32; i++) if (!s_pt[i].t) { p = &s_pt[i]; p->t = t; s_KeInitializeDpc(&p->own, pt_dpc, p); break; }
    if (p) { p->user = dpc; p->period = period; }
    rx_unlock(&s_ptlock, o);
    if (!p) return s_KeSetTimer(t, due, dpc);              /* table full: once only */
    return s_KeSetTimer(t, due, &p->own);
}
/* floating point in kernel code: the state is saved and the code runs at
 * DISPATCH_LEVEL until the restore, so no thread switch can touch it */
typedef struct { ULONG cr0, irql; PVOID area; ULONG spare[5]; } RX_FSAVE;
NTSTATUS NTAPI rk_impl_KeSaveFloatingPointState(RX_FSAVE *s)
{
    KIRQL o; PVOID a; ULONG cr0;
    a = s_ExAllocatePool(NonPagedPool, 128);
    if (!a) return STATUS_INSUFFICIENT_RESOURCES;
    s_KeRaiseIrql(DISPATCH_LEVEL, &o);
    __asm__ volatile ("movl %%cr0, %0" : "=r"(cr0));
    __asm__ volatile ("clts; fnsave (%0); fninit" : : "r"(a) : "memory");
    s->cr0 = cr0; s->irql = o; s->area = a;
    return STATUS_SUCCESS;
}
NTSTATUS NTAPI rk_impl_KeRestoreFloatingPointState(RX_FSAVE *s)
{
    ULONG cr0 = s->cr0;
    __asm__ volatile ("frstor (%0)" : : "r"(s->area) : "memory");
    __asm__ volatile ("movl %0, %%cr0" : : "r"(cr0));
    s_ExFreePool(s->area);
    s_KeLowerIrql((KIRQL)s->irql);
    return STATUS_SUCCESS;
}
BOOLEAN NTAPI rk_impl_ExIsProcessorFeaturePresent(ULONG f)
{
    ULONG a, b, c, d, cr4 = 0, max;
    __asm__ volatile ("pushfl; popl %%eax; movl %%eax, %%ecx; xorl $0x200000, %%eax; pushl %%eax; popfl; pushfl; popl %%eax; pushl %%ecx; popfl; xorl %%ecx, %%eax"
                      : "=a"(a) : : "ecx");
    if (!(a & 0x200000)) return FALSE;                        /* no CPUID */
    __asm__ volatile ("cpuid" : "=a"(max), "=b"(b), "=c"(c), "=d"(d) : "a"(0));
    if (max < 1) return FALSE;
    __asm__ volatile ("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(1));
    if (d & (1UL << 3)) __asm__ volatile ("movl %%cr4, %0" : "=r"(cr4));
    switch (f) {
    case 0: return FALSE;                                      /* PF_FLOATING_POINT_PRECISION_ERRATA */
    case 1: return !(d & 1);                                   /* PF_FLOATING_POINT_EMULATED */
    case 2: return (d >> 8) & 1;                               /* PF_COMPARE_EXCHANGE_DOUBLE */
    case 3: return (d >> 23) & 1;                              /* PF_MMX_INSTRUCTIONS_AVAILABLE */
    case 6: return ((d >> 25) & 1) && (cr4 & 0x200);           /* PF_XMMI (SSE: the system must save it) */
    case 8: return (d >> 4) & 1;                               /* PF_RDTSC_INSTRUCTION_AVAILABLE */
    case 9: return (cr4 >> 5) & 1;                             /* PF_PAE_ENABLED */
    case 10: return ((d >> 26) & 1) && (cr4 & 0x200);          /* PF_XMMI64 (SSE2) */
    case 13: return ((c & 1) != 0) && (cr4 & 0x200);           /* PF_SSE3 */
    default: return FALSE;
    }
}
ULONG NTAPI rk_impl_ExSetTimerResolution(ULONG want, BOOLEAN set) { (void)want; (void)set; return s_KeQueryTimeIncrement(); }

/* processes and threads (offsets REXLDR helps REXK find: rexk.c) */
PEPROCESS NTAPI rk_impl_PsGetCurrentProcess(VOID);
PETHREAD NTAPI rk_impl_PsGetCurrentThread(VOID) { return (PETHREAD)s_KeGetCurrentThread(); }
HANDLE NTAPI rk_impl_PsGetProcessId(PEPROCESS p) { return rkx_pidoff >= 0 ? *(HANDLE *)((PUCHAR)p + rkx_pidoff) : (HANDLE)((ULONG_PTR)p >> 3); }
HANDLE NTAPI rk_impl_PsGetCurrentThreadId(VOID)
{ PUCHAR t = (PUCHAR)s_KeGetCurrentThread(); return rkx_tidoff >= 0 ? *(HANDLE *)(t + rkx_tidoff) : (HANDLE)((ULONG_PTR)t >> 3); }
HANDLE NTAPI rk_impl_PsGetThreadId(PETHREAD t) { return rkx_tidoff >= 0 ? *(HANDLE *)((PUCHAR)t + rkx_tidoff) : (HANDLE)((ULONG_PTR)t >> 3); }
HANDLE NTAPI rk_impl_PsGetThreadProcessId(PETHREAD t) { return rkx_tidoff >= 4 ? *(HANDLE *)((PUCHAR)t + rkx_tidoff - 4) : NULL; }
ULONG NTAPI rk_impl_PsGetCurrentProcessSessionId(VOID) { return 0; }   /* no sessions before Terminal Server */
ULONG NTAPI rk_impl_PsGetProcessSessionId(PEPROCESS p) { (void)p; return 0; }

/* Process Explorer's driver (PROCEXP152.SYS) on NT 3.1, which exports none
 * of these.  What they call is found when REXK starts: by name from the
 * system (s_host) or REXK's own table (rk_find: ZwOpenProcess, a service
 * NT 3.1 does not export, through its number). */
PVOID rk_find(const char *name);                                /* rexk.c */
static PVOID (*s_host)(const char *);
typedef struct { HANDLE UniqueProcess, UniqueThread; } RX_CID;
typedef NTSTATUS (NTAPI *t_ZwOpenProcess)(PHANDLE, ACCESS_MASK, POBJECT_ATTRIBUTES, RX_CID *);
typedef NTSTATUS (NTAPI *t_ObRefByHandle)(HANDLE, ACCESS_MASK, POBJECT_TYPE, KPROCESSOR_MODE, PVOID *, PVOID);
typedef NTSTATUS (NTAPI *t_ZwClose)(HANDLE);
typedef PEPROCESS (NTAPI *t_IoGetCurrentProcess)(VOID);
typedef VOID (NTAPI *t_KeAttachProcess)(PVOID);
typedef VOID (NTAPI *t_KeDetachProcess)(VOID);
typedef BOOLEAN (NTAPI *t_SeSinglePrivilegeCheck)(LUID, KPROCESSOR_MODE);

/* the process of a process id: opened by its client id (NtOpenProcess, which
 * NT 3.1 has as a service) and the handle turned into a reference.  The
 * handle lives in the current process for that moment only. */
NTSTATUS NTAPI rk_impl_PsLookupProcessByProcessId(HANDLE pid, PEPROCESS *out)
{
    t_ZwOpenProcess op = (t_ZwOpenProcess)rk_find("ZwOpenProcess");
    t_ObRefByHandle rb = (t_ObRefByHandle)s_host("ObReferenceObjectByHandle");
    t_ZwClose cl = (t_ZwClose)s_host("ZwClose");
    POBJECT_TYPE *pt = (POBJECT_TYPE *)s_host("PsProcessType");
    OBJECT_ATTRIBUTES oa; RX_CID cid; HANDLE h; NTSTATUS st; PVOID o = NULL;
    if (!out) return STATUS_INVALID_PARAMETER;
    *out = NULL;
    if (!op || !rb || !cl || !pt) return STATUS_NOT_IMPLEMENTED;
    if (s_KeGetCurrentIrql() != PASSIVE_LEVEL) return STATUS_NOT_IMPLEMENTED;
    InitializeObjectAttributes(&oa, NULL, 0, NULL, NULL);
    cid.UniqueProcess = pid; cid.UniqueThread = NULL;
    st = op(&h, 0x0400 /* PROCESS_QUERY_INFORMATION */, &oa, &cid);
    if (!NT_SUCCESS(st)) return STATUS_INVALID_PARAMETER;      /* what Windows XP answers for an unknown id */
    st = rb(h, 0, *pt, KernelMode, &o, NULL);
    cl(h);
    if (NT_SUCCESS(st)) *out = (PEPROCESS)o;
    return st;
}

/* the process a thread belongs to: by the process id in the thread's client
 * id (offset found by REXK's calibration), not referenced, as on Windows XP.
 * Before the calibration only the current thread is answered, with the
 * process it runs in (IoGetCurrentProcess). */
PEPROCESS NTAPI rk_impl_IoThreadToProcess(PETHREAD t)
{
    PEPROCESS p = NULL;
    if (rkx_tidoff >= 4 && NT_SUCCESS(rk_impl_PsLookupProcessByProcessId(*(HANDLE *)((PUCHAR)t + rkx_tidoff - 4), &p))) {
        s_ObDereferenceObject(p);
        return p;
    }
    if ((PKTHREAD)t == s_KeGetCurrentThread()) return ((t_IoGetCurrentProcess)s_host("IoGetCurrentProcess"))();
    return NULL;
}

/* KeStackAttachProcess on KeAttachProcess, which does not nest: a thread
 * that is attached already is detached first and attached back to that
 * process afterwards.  The KAPC_STATE (24 bytes) keeps what to undo.  Whether
 * the thread is attached is known by its own process (IoThreadToProcess) at
 * PASSIVE_LEVEL; above it the thread is taken as not attached. */
typedef struct { ULONG mark; PEPROCESS prev; } RX_APCST;
#define RX_ATT_NONE  0x6E6F7852UL                               /* 'Rxno' nothing done */
#define RX_ATT_OWN   0x776F7852UL                               /* 'Rxow' attached from its own process */
#define RX_ATT_PREV  0x72707852UL                               /* 'Rxpr' was attached to prev */
VOID NTAPI rk_impl_KeStackAttachProcess(PEPROCESS p, PVOID state)
{
    RX_APCST *a = (RX_APCST *)state;
    t_IoGetCurrentProcess cur = (t_IoGetCurrentProcess)s_host("IoGetCurrentProcess");
    t_KeAttachProcess at = (t_KeAttachProcess)s_host("KeAttachProcess");
    t_KeDetachProcess dt = (t_KeDetachProcess)s_host("KeDetachProcess");
    PEPROCESS now = cur(), own = NULL;
    a->mark = RX_ATT_NONE; a->prev = NULL;
    if (p == now) return;
    if (s_KeGetCurrentIrql() == PASSIVE_LEVEL) own = rk_impl_IoThreadToProcess((PETHREAD)s_KeGetCurrentThread());
    if (own && own != now) {                                    /* attached to another one */
        dt();
        a->prev = now;
        if (p != own) at(p);
        a->mark = RX_ATT_PREV;
        return;
    }
    at(p);
    a->mark = RX_ATT_OWN;
}
VOID NTAPI rk_impl_KeUnstackDetachProcess(PVOID state)
{
    RX_APCST *a = (RX_APCST *)state;
    t_KeAttachProcess at = (t_KeAttachProcess)s_host("KeAttachProcess");
    t_KeDetachProcess dt = (t_KeDetachProcess)s_host("KeDetachProcess");
    t_IoGetCurrentProcess cur = (t_IoGetCurrentProcess)s_host("IoGetCurrentProcess");
    if (a->mark == RX_ATT_OWN) dt();
    else if (a->mark == RX_ATT_PREV) {
        PEPROCESS own = rk_impl_IoThreadToProcess((PETHREAD)s_KeGetCurrentThread());
        if (cur() != own) dt();
        if (a->prev) at(a->prev);
    }
    a->mark = RX_ATT_NONE;
}

/* SePrivilegeCheck on SeSinglePrivilegeCheck, which judges the current
 * thread's subject - the one a driver captures with SeCaptureSubjectContext
 * when it calls this; from KernelMode every privilege is held (as on XP) */
BOOLEAN NTAPI rk_impl_SePrivilegeCheck(PPRIVILEGE_SET set, PVOID subj, KPROCESSOR_MODE mode)
{
    t_SeSinglePrivilegeCheck one = (t_SeSinglePrivilegeCheck)s_host("SeSinglePrivilegeCheck");
    ULONG i, have = 0;
    (void)subj;
    if (!set) return FALSE;
    for (i = 0; i < set->PrivilegeCount; i++) {
        BOOLEAN ok = mode == KernelMode || (one && one(set->Privilege[i].Luid, mode));
        if (ok) { set->Privilege[i].Attributes |= SE_PRIVILEGE_USED_FOR_ACCESS; have++; }
    }
    if (set->Control & PRIVILEGE_SET_ALL_NECESSARY) return have == set->PrivilegeCount;
    return have > 0;
}

/* ExEventObjectType where the kernel does not export it (NT 3.1; ImDisk's
 * driver checks event handles with it).  The type of an object is kept in
 * the object header in front of its body; at which offset is measured here,
 * not assumed: it is the one where the current process's header holds
 * *PsProcessType and the current thread's holds *PsThreadType.  Then an
 * event is made and the type read from its header the same way.  NULL when
 * that cannot be established (PREPSYS then still lets drivers bind, and
 * ObReferenceObjectByHandle with a NULL type checks no type). */
typedef BOOLEAN (NTAPI *t_MmIsAddressValid)(PVOID);
typedef NTSTATUS (NTAPI *t_ZwCreateEvent)(PHANDLE, ACCESS_MASK, POBJECT_ATTRIBUTES, ULONG, BOOLEAN);
static ULONG head_type_off(void)                       /* 0: not established */
{
    static ULONG off; static int asked;
    t_MmIsAddressValid ok = (t_MmIsAddressValid)s_host("MmIsAddressValid");
    t_IoGetCurrentProcess cur = (t_IoGetCurrentProcess)s_host("IoGetCurrentProcess");
    POBJECT_TYPE *pt = (POBJECT_TYPE *)s_host("PsProcessType"), *tt = (POBJECT_TYPE *)s_host("PsThreadType");
    PUCHAR pr, th; ULONG o;
    if (asked) return off;
    if (!ok || !cur || !pt || !tt) return 0;
    pr = (PUCHAR)cur(); th = (PUCHAR)s_KeGetCurrentThread();
    for (o = 4; o <= 0x40 && !off; o += 4)
        if (ok(pr - o) && ok(th - o) && *(PVOID *)(pr - o) == (PVOID)*pt && *(PVOID *)(th - o) == (PVOID)*tt) off = o;
    asked = 1;
    return off;
}
PVOID rkx_event_type(void)
{
    t_MmIsAddressValid ok = (t_MmIsAddressValid)s_host("MmIsAddressValid");
    POBJECT_TYPE *pt = (POBJECT_TYPE *)s_host("PsProcessType"), *tt = (POBJECT_TYPE *)s_host("PsThreadType");
    t_ZwCreateEvent ce = (t_ZwCreateEvent)rk_find("ZwCreateEvent");
    t_ObRefByHandle rb = (t_ObRefByHandle)s_host("ObReferenceObjectByHandle");
    t_ZwClose cl = (t_ZwClose)s_host("ZwClose");
    ULONG found = head_type_off(); HANDLE h; OBJECT_ATTRIBUTES oa; PVOID ev = NULL, ty = NULL;
    if (!ok || !pt || !tt || !ce || !rb || !cl || !found || s_KeGetCurrentIrql() != PASSIVE_LEVEL) return NULL;
    InitializeObjectAttributes(&oa, NULL, 0, NULL, NULL);
    if (!NT_SUCCESS(ce(&h, 0x1F0003 /* EVENT_ALL_ACCESS */, &oa, 0 /* NotificationEvent */, FALSE))) return NULL;
    if (NT_SUCCESS(rb(h, 0, NULL, KernelMode, &ev, NULL))) {
        if (ok((PUCHAR)ev - found)) ty = *(PVOID *)((PUCHAR)ev - found);
        if (ty == (PVOID)*pt || ty == (PVOID)*tt || (ty && !ok(ty))) ty = NULL;
        s_ObDereferenceObject(ev);
    }
    cl(h);
    return ty;
}

/* ObCloseHandle: NT 3.1 has one handle table per process, kernel handles
 * included - ZwClose */
NTSTATUS NTAPI rk_impl_ObCloseHandle(HANDLE h, KPROCESSOR_MODE mode)
{
    (void)mode;
    return ((t_ZwClose)s_host("ZwClose"))(h);
}

/* ObOpenObjectByName: NT 3.1's kernel exports no way to look an object up by
 * name for an object of any type (no ObReferenceObjectByName either); the
 * caller gets the failure it must handle anyway.  Measured: Process
 * Explorer's driver opens "\ObjectTypes\Mutant" so and goes on without it. */
NTSTATUS NTAPI rk_impl_ObOpenObjectByName(PVOID oa, PVOID type, KPROCESSOR_MODE mode, PVOID as, ACCESS_MASK acc,
                                          PVOID parse, PHANDLE h)
{
    (void)oa; (void)type; (void)mode; (void)as; (void)acc; (void)parse;
    if (h) *h = NULL;
    return STATUS_NOT_IMPLEMENTED;
}

/* ObReferenceObjectByName: Windows NT 4.0's (NT 3.51 has none either).  Bus
 * drivers of that time look other drivers up with it: "\Driver\UsbMs", which
 * they have just loaded with ZwLoadDriver, to call its AddDevice (measured:
 * the USB stack of Inside Out Networks, usbhub.sys and ionpnp.sys).
 * The folder is opened by name (ZwOpenDirectoryObject) and its entries are
 * gone through: an object directory begins with 37 pointers to lists of
 * { next, object }, on every Windows NT up to XP.  Nothing is believed that
 * MmIsAddressValid does not confirm, an object counts only if the system
 * itself gives its name (ObQueryNameString), and it is referenced with the
 * type the caller asks for.  Not covered: names without a folder, and symbolic
 * links on the way.  The folder's lock is not exported: an entry that is taken
 * out in this very moment is the caller's risk, as it knows the object. */
typedef struct _DENT { struct _DENT *next; PVOID obj; } DENT;
typedef NTSTATUS (NTAPI *t_ZwOpenDir)(PHANDLE, ACCESS_MASK, POBJECT_ATTRIBUTES);
typedef NTSTATUS (NTAPI *t_ObQueryName)(PVOID, PVOID, ULONG, PULONG);
static int same_name(const WCHAR *a, ULONG na, const WCHAR *b, ULONG nb)
{
    ULONG i;
    if (na != nb) return 0;
    for (i = 0; i < na; i++) if (a[i] != b[i] && s_RtlUpcaseUnicodeChar(a[i]) != s_RtlUpcaseUnicodeChar(b[i])) return 0;
    return 1;
}
NTSTATUS NTAPI rk_impl_ObReferenceObjectByName(PUNICODE_STRING name, ULONG attr, PVOID as, ACCESS_MASK acc, POBJECT_TYPE type,
                                               KPROCESSOR_MODE mode, PVOID parse, PVOID *out)
{
    t_MmIsAddressValid ok = (t_MmIsAddressValid)s_host("MmIsAddressValid");
    t_ZwOpenDir od = (t_ZwOpenDir)rk_find("ZwOpenDirectoryObject"); t_ObQueryName qn = (t_ObQueryName)s_host("ObQueryNameString");
    t_ObRefByHandle rb = (t_ObRefByHandle)s_host("ObReferenceObjectByHandle"); t_ZwClose cl = (t_ZwClose)s_host("ZwClose");
    UNICODE_STRING dir; OBJECT_ATTRIBUTES oa; HANDLE h; PVOID d = NULL; NTSTATUS st; ULONG n, at = 0, i, b, got; UNICODE_STRING *q; DENT *e;
    (void)attr; (void)as; (void)mode; (void)parse;
    if (!out) return STATUS_INVALID_PARAMETER;
    *out = NULL;
    if (!name || !name->Buffer || !name->Length || name->Buffer[0] != '\\') return STATUS_OBJECT_PATH_SYNTAX_BAD;
    if (!ok || !od || !qn || !rb || !cl) return STATUS_NOT_IMPLEMENTED;
    n = name->Length / 2;
    for (i = 0; i < n; i++) if (name->Buffer[i] == '\\') at = i;
    if (at + 1 >= n) return STATUS_OBJECT_NAME_INVALID;
    dir.Buffer = name->Buffer; dir.Length = dir.MaximumLength = (USHORT)((at ? at : 1) * 2);
    InitializeObjectAttributes(&oa, &dir, OBJ_CASE_INSENSITIVE, NULL, NULL);
    st = od(&h, 1 /* DIRECTORY_QUERY */, &oa);
    if (!NT_SUCCESS(st)) return st;
    st = rb(h, 0, NULL, KernelMode, &d, NULL);
    cl(h);
    if (!NT_SUCCESS(st)) return st;
    st = STATUS_OBJECT_NAME_NOT_FOUND;
    q = (UNICODE_STRING *)s_ExAllocatePool(PagedPool, 1024);
    if (!q) { s_ObDereferenceObject(d); return STATUS_INSUFFICIENT_RESOURCES; }
    for (b = 0; b < 37 && !*out; b++) {
        if (!ok((DENT **)d + b)) break;
        for (e = ((DENT **)d)[b], i = 0; e && i < 4096; e = e->next, i++) {
            if ((ULONG_PTR)e < 0x80000000UL || !ok(e) || !ok(&e->obj)) break;
            if ((ULONG_PTR)e->obj < 0x80000000UL || !ok(e->obj)) continue;
            if (!NT_SUCCESS(qn(e->obj, q, 1000, &got)) || !q->Buffer || !same_name(q->Buffer, q->Length / 2, name->Buffer, n)) continue;
            st = s_ObReferenceObjectByPointer(e->obj, acc, type, KernelMode);
            if (NT_SUCCESS(st)) *out = e->obj;
            break;
        }
    }
    s_ExFreePool(q);
    s_ObDereferenceObject(d);
    return st;
}

/* IoSetThreadHardErrorMode (Windows NT 4.0): whether a device that is not ready
 * may bring a message box up.  NT 3.x has the switch in the thread, but no
 * function for it: the answer is that it was on, and the box may come. */
BOOLEAN NTAPI rk_impl_IoSetThreadHardErrorMode(BOOLEAN on) { (void)on; return TRUE; }


/* ===================== Rtl ===================== */
typedef struct { ULONG size, major, minor, build, platform; WCHAR csd[128]; USHORT spmaj, spmin, suite; UCHAR type, res; } RX_OSVI;
NTSTATUS NTAPI rk_impl_RtlGetVersion(RX_OSVI *v)
{
    v->major = s_major; v->minor = s_minor; v->build = s_build; v->platform = 2; v->csd[0] = 0;
    if (v->size >= sizeof(RX_OSVI)) { v->spmaj = v->spmin = 0; v->suite = 0; v->type = 1; v->res = 0; }
    return STATUS_SUCCESS;
}
ULONGLONG NTAPI rk_impl_VerSetConditionMask(ULONGLONG m, ULONG type, UCHAR cond)
{
    int i;
    for (i = 0; i < 8; i++) if (type & (1UL << i)) { m &= ~((ULONGLONG)7 << (i * 3)); m |= (ULONGLONG)(cond & 7) << (i * 3); }
    return m;
}
static int ver_cmp(ULONG have, ULONG want, int c)
{
    switch (c) { case 1: return have == want; case 2: return have > want; case 3: return have >= want;
                 case 4: return have < want; case 5: return have <= want; default: return 0; }
}
NTSTATUS NTAPI rk_impl_RtlVerifyVersionInfo(RX_OSVI *v, ULONG type, ULONGLONG m)
{
    int c;
    /* major / minor / service pack compared together, as Windows does */
    if (type & 3) {
        ULONG have = (s_major << 16) | s_minor, want = (v->major << 16) | v->minor;
        c = (int)((m >> ((type & 2) ? 3 : 0)) & 7);
        if (type & 2 && !(type & 1)) { have = s_minor; want = v->minor; }
        if (!ver_cmp(have, want, c)) return STATUS_REVISION_MISMATCH;
    }
    if ((type & 4) && !ver_cmp(s_build, v->build, (int)((m >> 6) & 7))) return STATUS_REVISION_MISMATCH;
    if ((type & 8) && !ver_cmp(2, v->platform, (int)((m >> 9) & 7))) return STATUS_REVISION_MISMATCH;
    if ((type & 0x30) && !ver_cmp(0, v->spmaj, (int)((m >> 15) & 7))) return STATUS_REVISION_MISMATCH;
    return STATUS_SUCCESS;
}
typedef struct { ULONG size; PULONG buf; } RX_BITMAP;
BOOLEAN NTAPI rk_impl_RtlTestBit(RX_BITMAP *b, ULONG i) { return (b->buf[i / 32] >> (i % 32)) & 1; }
VOID NTAPI rk_impl_RtlSetBit(RX_BITMAP *b, ULONG i) { b->buf[i / 32] |= 1UL << (i % 32); }
VOID NTAPI rk_impl_RtlClearBit(RX_BITMAP *b, ULONG i) { b->buf[i / 32] &= ~(1UL << (i % 32)); }
CCHAR NTAPI rk_impl_RtlFindMostSignificantBit(ULONGLONG v) { int i; for (i = 63; i >= 0; i--) if ((v >> i) & 1) return (CCHAR)i; return -1; }
CCHAR NTAPI rk_impl_RtlFindLeastSignificantBit(ULONGLONG v) { int i; for (i = 0; i < 64; i++) if ((v >> i) & 1) return (CCHAR)i; return -1; }
NTSTATUS NTAPI rk_impl_RtlCreateUnicodeString(PUNICODE_STRING u, PCWSTR s)
{
    SIZE_T n = (rx_wcslen(s) + 1) * 2;
    if (n > 0xFFFE) return FALSE;
    u->Buffer = s_ExAllocatePool(PagedPool, n);
    if (!u->Buffer) return FALSE;
    rk_impl_memcpy(u->Buffer, s, n);
    u->Length = (USHORT)(n - 2); u->MaximumLength = (USHORT)n;
    return TRUE;
}
NTSTATUS NTAPI rk_impl_RtlDowncaseUnicodeString(PUNICODE_STRING d, PCUNICODE_STRING s, BOOLEAN alloc)
{
    USHORT i;
    if (alloc) { d->Buffer = s_ExAllocatePool(PagedPool, s->Length + 2); if (!d->Buffer) return STATUS_NO_MEMORY; d->MaximumLength = s->Length + 2; }
    else if (d->MaximumLength < s->Length) return STATUS_BUFFER_OVERFLOW;
    for (i = 0; i < s->Length / 2; i++) d->Buffer[i] = rk_impl_towlower(s->Buffer[i]);
    d->Length = s->Length;
    return STATUS_SUCCESS;
}
NTSTATUS NTAPI rk_impl_RtlUnicodeStringToInteger(PCUNICODE_STRING s, ULONG base, PULONG v)
{
    USHORT i = 0, n = s->Length / 2; ULONG r = 0; int neg = 0;
    while (i < n && s->Buffer[i] == ' ') i++;
    if (i < n && (s->Buffer[i] == '-' || s->Buffer[i] == '+')) neg = s->Buffer[i++] == '-';
    if (!base) {
        base = 10;
        if (i + 1 < n && s->Buffer[i] == '0') {
            WCHAR c = s->Buffer[i + 1];
            if (c == 'x') base = 16; else if (c == 'o') base = 8; else if (c == 'b') base = 2;
            if (base != 10) i += 2;
        }
    } else if (base != 2 && base != 8 && base != 10 && base != 16) return STATUS_INVALID_PARAMETER;
    for (; i < n; i++) {
        WCHAR c = s->Buffer[i]; ULONG d;
        if (c >= '0' && c <= '9') d = c - '0'; else if (c >= 'a' && c <= 'f') d = c - 'a' + 10; else if (c >= 'A' && c <= 'F') d = c - 'A' + 10; else break;
        if (d >= base) break;
        r = r * base + d;
    }
    *v = neg ? (ULONG)-(LONG)r : r;
    return STATUS_SUCCESS;
}
NTSTATUS NTAPI rk_impl_RtlInt64ToUnicodeString(ULONGLONG v, ULONG base, PUNICODE_STRING s)
{
    WCHAR t[66]; int n = 0; USHORT i;
    if (!base) base = 10;
    if (base != 2 && base != 8 && base != 10 && base != 16) return STATUS_INVALID_PARAMETER;
    do { ULONG d = (ULONG)(v % base); t[n++] = (WCHAR)(d < 10 ? '0' + d : 'A' + d - 10); v /= base; } while (v);
    if ((USHORT)(n * 2) > s->MaximumLength) return STATUS_BUFFER_OVERFLOW;
    for (i = 0; i < n; i++) s->Buffer[i] = t[n - 1 - i];
    s->Length = (USHORT)(n * 2);
    if (s->Length < s->MaximumLength) s->Buffer[n] = 0;
    return STATUS_SUCCESS;
}
NTSTATUS NTAPI rk_impl_RtlStringFromGUID(const GUID *g, PUNICODE_STRING s)
{
    s->Buffer = s_ExAllocatePool(PagedPool, 78);
    if (!s->Buffer) return STATUS_NO_MEMORY;
    rk_impl__snwprintf(s->Buffer, 39, L"{%08lX-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X}", g->Data1, g->Data2, g->Data3,
                       g->Data4[0], g->Data4[1], g->Data4[2], g->Data4[3], g->Data4[4], g->Data4[5], g->Data4[6], g->Data4[7]);
    s->Buffer[38] = 0; s->Length = 76; s->MaximumLength = 78;
    return STATUS_SUCCESS;
}
static int hexv(WCHAR c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
NTSTATUS NTAPI rk_impl_RtlGUIDFromString(PUNICODE_STRING s, GUID *g)
{
    static const signed char at[16] = { 1, 3, 5, 7, 10, 12, 15, 17, 20, 22, 25, 27, 29, 31, 33, 35 };
    UCHAR b[16]; int i;
    if (s->Length != 76 || s->Buffer[0] != '{' || s->Buffer[37] != '}' || s->Buffer[9] != '-' || s->Buffer[14] != '-'
        || s->Buffer[19] != '-' || s->Buffer[24] != '-') return STATUS_INVALID_PARAMETER;
    for (i = 0; i < 16; i++) {
        int h = hexv(s->Buffer[at[i]]), l = hexv(s->Buffer[at[i] + 1]);
        if (h < 0 || l < 0) return STATUS_INVALID_PARAMETER;
        b[i] = (UCHAR)(h * 16 + l);
    }
    g->Data1 = ((ULONG)b[0] << 24) | ((ULONG)b[1] << 16) | ((ULONG)b[2] << 8) | b[3];
    g->Data2 = (USHORT)((b[4] << 8) | b[5]); g->Data3 = (USHORT)((b[6] << 8) | b[7]);
    for (i = 0; i < 8; i++) g->Data4[i] = b[8 + i];
    return STATUS_SUCCESS;
}
NTSTATUS NTAPI rk_impl_RtlHashUnicodeString(PCUNICODE_STRING s, BOOLEAN ci, ULONG alg, PULONG h)
{
    ULONG v = 0; USHORT i;
    if (!s || !h || alg > 1) return STATUS_INVALID_PARAMETER;
    for (i = 0; i < s->Length / 2; i++) v = v * 65599 + (ci ? rk_impl_towupper(s->Buffer[i]) : s->Buffer[i]);   /* X65599 */
    *h = v;
    return STATUS_SUCCESS;
}
PVOID NTAPI rk_impl_RtlImageNtHeader(PVOID base)
{
    PUCHAR b = base; LONG e;
    if (!b || *(PUSHORT)b != 0x5A4D) return NULL;
    e = *(PLONG)(b + 0x3C);
    if (e <= 0 || e > 0x10000000 || *(PULONG)(b + e) != 0x00004550) return NULL;
    return b + e;
}
/* PE32 offsets: FileHeader.NumberOfSections +6, SizeOfOptionalHeader +20,
 * optional header at +24: SizeOfHeaders +60, NumberOfRvaAndSizes +92,
 * DataDirectory +96; a section header: VirtualAddress +12, SizeOfRawData +16,
 * PointerToRawData +20 (40 bytes each) */
PVOID NTAPI rk_impl_RtlImageDirectoryEntryToData(PVOID base, BOOLEAN image, USHORT dir, PULONG size)
{
    PUCHAR b = (PUCHAR)((ULONG_PTR)base & ~(ULONG_PTR)1), nt = rk_impl_RtlImageNtHeader(b), opt, sec;
    ULONG rva; int i, n;
    if (!nt) return NULL;
    opt = nt + 24;
    if (dir >= *(PULONG)(opt + 92)) return NULL;
    rva = *(PULONG)(opt + 96 + dir * 8);
    if (!rva) return NULL;
    *size = *(PULONG)(opt + 100 + dir * 8);
    if (image || rva < *(PULONG)(opt + 60)) return b + rva;
    sec = opt + *(PUSHORT)(nt + 20); n = *(PUSHORT)(nt + 6);
    for (i = 0; i < n; i++, sec += 40) {
        ULONG va = *(PULONG)(sec + 12), raw = *(PULONG)(sec + 16);
        if (rva >= va && rva < va + raw) return b + rva - va + *(PULONG)(sec + 20);
    }
    return NULL;
}
/* code page conversions: NT 3.1's ANSI code page is single-byte */
NTSTATUS NTAPI rk_impl_RtlMultiByteToUnicodeN(PWCH d, ULONG dmax, PULONG dn, const CHAR *s, ULONG sn)
{
    ULONG i, n = dmax / 2 < sn ? dmax / 2 : sn;
    for (i = 0; i < n; i++) d[i] = (UCHAR)s[i];
    if (dn) *dn = n * 2;
    return STATUS_SUCCESS;
}
NTSTATUS NTAPI rk_impl_RtlMultiByteToUnicodeSize(PULONG n, const CHAR *s, ULONG sn) { (void)s; *n = sn * 2; return STATUS_SUCCESS; }
NTSTATUS NTAPI rk_impl_RtlUnicodeToMultiByteSize(PULONG n, PCWCH s, ULONG sn) { (void)s; *n = sn / 2; return STATUS_SUCCESS; }
ULONG NTAPI rk_impl_RtlxAnsiStringToUnicodeSize(PANSI_STRING a) { return (a->Length + 1) * 2; }
ULONG NTAPI rk_impl_RtlxOemStringToUnicodeSize(PANSI_STRING a) { return (a->Length + 1) * 2; }
ULONG NTAPI rk_impl_RtlxUnicodeStringToAnsiSize(PUNICODE_STRING u) { return u->Length / 2 + 1; }
ULONG NTAPI rk_impl_RtlxUnicodeStringToOemSize(PUNICODE_STRING u) { return u->Length / 2 + 1; }
ULONG NTAPI rk_impl_RtlRandomEx(PULONG seed) { return s_RtlRandom(seed); }
USHORT NTAPI rk_impl_RtlCaptureStackBackTrace(ULONG skip, ULONG n, PVOID *b, PULONG h) { (void)skip; (void)n; (void)b; if (h) *h = 0; return 0; }
ULONG NTAPI rk_impl_RtlWalkFrameChain(PVOID *b, ULONG n, ULONG f) { (void)b; (void)n; (void)f; return 0; }
BOOLEAN NTAPI rk_impl_KeRegisterBugCheckCallback(PVOID rec, PVOID cb, PVOID buf, ULONG len, PUCHAR comp)
{ (void)rec; (void)cb; (void)buf; (void)len; (void)comp; return FALSE; }   /* not registered: NT 3.1 has no such list */
BOOLEAN NTAPI rk_impl_KeDeregisterBugCheckCallback(PVOID rec) { (void)rec; return FALSE; }

/* ===================== structured exception handling ===================== */
/* MSVC's registration record for _except_handler3:
 *   [reg-8] esp of the frame, [reg-4] exception pointers,
 *   reg: next, handler, scope table, try level, then the frame's ebp */
typedef struct { LONG prev; PVOID filter; PVOID handler; } RX_SCOPE;
typedef struct { PVOID next, handler; RX_SCOPE *scope; LONG level; ULONG ebp; } RX_EH3;
extern LONG __cdecl rk_seh_call(PVOID code, ULONG ebp);
extern void __cdecl rk_seh_jump(PVOID code, ULONG ebp) __attribute__((noreturn));
extern void __cdecl rk_local_unwind(RX_EH3 *reg, LONG stop);
extern void __cdecl rk_impl__global_unwind2(PVOID reg);
void __cdecl rk_local_unwind_c(RX_EH3 *reg, LONG stop)
{
    while (reg->level != -1 && reg->level != stop) {
        RX_SCOPE *s = &reg->scope[reg->level];
        reg->level = s->prev;
        if (!s->filter) rk_seh_call(s->handler, (ULONG)&reg->ebp);      /* a __finally block */
    }
}
int __cdecl rk_impl__except_handler3(PEXCEPTION_RECORD rec, RX_EH3 *reg, PCONTEXT ctx, PVOID dc)
{
    EXCEPTION_POINTERS ep; LONG level;
    (void)dc;
    if (rec->ExceptionFlags & (2 | 4)    /* EXCEPTION_UNWINDING | EXCEPTION_EXIT_UNWIND */) {
        rk_local_unwind(reg, -1);
        return ExceptionContinueSearch;
    }
    ep.ExceptionRecord = rec; ep.ContextRecord = ctx;
    ((PEXCEPTION_POINTERS *)reg)[-1] = &ep;
    for (level = reg->level; level != -1; level = reg->scope[level].prev) {
        RX_SCOPE *s = &reg->scope[level]; LONG r;
        if (!s->filter) continue;
        r = rk_seh_call(s->filter, (ULONG)&reg->ebp);
        if (r < 0) return ExceptionContinueExecution;
        if (r > 0) {
            rk_impl__global_unwind2(reg);
            rk_local_unwind(reg, level);
            reg->level = s->prev;
            rk_seh_jump(s->handler, (ULONG)&reg->ebp);
        }
    }
    return ExceptionContinueSearch;
}

/* ===================== object attributes before Windows 2000 =====================
 * Newer drivers open handles with OBJ_KERNEL_HANDLE (0x200) and other flags
 * NT 3.x / 4.0 do not know; those systems refuse the call with
 * STATUS_INVALID_PARAMETER.  Below Windows 2000 REXK passes such calls on
 * with the unknown flags removed (a handle then belongs to the process the
 * driver runs in, as every handle did on those systems). */
#define RX_OBJ_OLD 0x000001F2UL          /* INHERIT PERMANENT EXCLUSIVE CASE_INSENSITIVE OPENIF OPENLINK */
/* "\??\X" names (NT 4.0's DOS device directory) are "\DosDevices\X" on
 * NT 3.x - measured with GPU-Z 2.72's driver: its "\??\GPU-Z-v8" link,
 * STATUS_OBJECT_PATH_NOT_FOUND; a "\??" link to "\DosDevices" does not help,
 * NT 3.1's object manager does not create through it (STATUS_OBJECT_TYPE_MISMATCH) */
typedef struct { OBJECT_ATTRIBUTES oa; UNICODE_STRING us; WCHAR b[300]; } RX_OAT;
static int rx_qq(PCUNICODE_STRING in, UNICODE_STRING *out, WCHAR *b, int cap)
{
    static const WCHAR dd[] = L"\\DosDevices\\"; int n, i, k;
    if (s_major != 3 || !in || !in->Buffer || in->Length < 8) return 0;
    if (in->Buffer[0] != '\\' || in->Buffer[1] != '?' || in->Buffer[2] != '?' || in->Buffer[3] != '\\') return 0;
    n = in->Length / 2;
    if (n - 4 + 12 >= cap) return 0;
    for (k = 0; dd[k]; k++) b[k] = dd[k];
    for (i = 4; i < n; i++) b[k++] = in->Buffer[i];
    b[k] = 0;
    out->Buffer = b; out->Length = (USHORT)(k * 2); out->MaximumLength = (USHORT)(k * 2 + 2);
    return 1;
}
static POBJECT_ATTRIBUTES rx_oa(POBJECT_ATTRIBUTES a, RX_OAT *t)
{
    int q;
    if (!a) return a;
    q = !a->RootDirectory && a->ObjectName && rx_qq(a->ObjectName, &t->us, t->b, 300);
    if (!q && !(a->Attributes & ~RX_OBJ_OLD)) return a;
    t->oa = *a; t->oa.Attributes &= RX_OBJ_OLD;
    if (q) t->oa.ObjectName = &t->us;
    return &t->oa;
}
typedef PVOID P;
#define RXW_REAL(name) static NTSTATUS (NTAPI *rw_##name)()
/* wrappers by argument count, the OBJECT_ATTRIBUTES argument at position k */
#define RXW3(name, k) RXW_REAL(name); NTSTATUS NTAPI rk_w_##name(P a1, P a2, P a3) \
    { RX_OAT t; P v[3] = { a1, a2, a3 }; v[k - 1] = rx_oa(v[k - 1], &t); return rw_##name(v[0], v[1], v[2]); }
#define RXW4(name, k) RXW_REAL(name); NTSTATUS NTAPI rk_w_##name(P a1, P a2, P a3, P a4) \
    { RX_OAT t; P v[4] = { a1, a2, a3, a4 }; v[k - 1] = rx_oa(v[k - 1], &t); return rw_##name(v[0], v[1], v[2], v[3]); }
#define RXW6(name, k) RXW_REAL(name); NTSTATUS NTAPI rk_w_##name(P a1, P a2, P a3, P a4, P a5, P a6) \
    { RX_OAT t; P v[6] = { a1, a2, a3, a4, a5, a6 }; v[k - 1] = rx_oa(v[k - 1], &t); return rw_##name(v[0], v[1], v[2], v[3], v[4], v[5]); }
#define RXW7(name, k) RXW_REAL(name); NTSTATUS NTAPI rk_w_##name(P a1, P a2, P a3, P a4, P a5, P a6, P a7) \
    { RX_OAT t; P v[7] = { a1, a2, a3, a4, a5, a6, a7 }; v[k - 1] = rx_oa(v[k - 1], &t); return rw_##name(v[0], v[1], v[2], v[3], v[4], v[5], v[6]); }
#define RXW11(name, k) RXW_REAL(name); NTSTATUS NTAPI rk_w_##name(P a1, P a2, P a3, P a4, P a5, P a6, P a7, P a8, P a9, P a10, P a11) \
    { RX_OAT t; P v[11] = { a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11 }; v[k - 1] = rx_oa(v[k - 1], &t); \
      return rw_##name(v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8], v[9], v[10]); }
#define RXW14(name, k) RXW_REAL(name); NTSTATUS NTAPI rk_w_##name(P a1, P a2, P a3, P a4, P a5, P a6, P a7, P a8, P a9, P a10, P a11, P a12, P a13, P a14) \
    { RX_OAT t; P v[14] = { a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14 }; v[k - 1] = rx_oa(v[k - 1], &t); \
      return rw_##name(v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8], v[9], v[10], v[11], v[12], v[13]); }
RXW11(ZwCreateFile, 3) RXW6(ZwOpenFile, 3) RXW3(ZwOpenKey, 3) RXW7(ZwCreateKey, 3) RXW7(ZwCreateSection, 3)
RXW3(ZwOpenSection, 3) RXW3(ZwOpenSymbolicLinkObject, 3) RXW4(ZwCreateSymbolicLinkObject, 3) RXW3(ZwCreateDirectoryObject, 3)
RXW3(ZwOpenDirectoryObject, 3) RXW3(ZwOpenEvent, 3) RXW4(ZwOpenProcess, 3) RXW4(ZwOpenThread, 3) RXW3(ZwOpenTimer, 3)
RXW7(PsCreateSystemThread, 3) RXW14(IoCreateFile, 3) RXW7(ObOpenObjectByName, 1)
/* ZwCreateEvent(handle, access, oa, type, state) and ZwCreateTimer(handle, access, oa, type) */
RXW_REAL(ZwCreateEvent); NTSTATUS NTAPI rk_w_ZwCreateEvent(P a1, P a2, POBJECT_ATTRIBUTES a3, P a4, P a5)
{ RX_OAT t; return rw_ZwCreateEvent(a1, a2, rx_oa(a3, &t), a4, a5); }
RXW4(ZwCreateTimer, 3)
RXW_REAL(ZwDeleteFile); NTSTATUS NTAPI rk_w_ZwDeleteFile(POBJECT_ATTRIBUTES a1) { RX_OAT t; return rw_ZwDeleteFile(rx_oa(a1, &t)); }
RXW_REAL(ZwQueryFullAttributesFile); NTSTATUS NTAPI rk_w_ZwQueryFullAttributesFile(POBJECT_ATTRIBUTES a1, P a2)
{ RX_OAT t; return rw_ZwQueryFullAttributesFile(rx_oa(a1, &t), a2); }
/* the handle attributes as a number */
RXW_REAL(ObOpenObjectByPointer); NTSTATUS NTAPI rk_w_ObOpenObjectByPointer(P a1, ULONG attr, P a3, P a4, P a5, P a6, P a7)
{ return rw_ObOpenObjectByPointer(a1, attr & RX_OBJ_OLD, a3, a4, a5, a6, a7); }
RXW_REAL(ObReferenceObjectByName); NTSTATUS NTAPI rk_w_ObReferenceObjectByName(P a1, ULONG attr, P a3, P a4, P a5, P a6, P a7, P a8)
{ return rw_ObReferenceObjectByName(a1, attr & RX_OBJ_OLD, a3, a4, a5, a6, a7, a8); }

/* symbolic links by name */
RXW_REAL(IoCreateSymbolicLink); NTSTATUS NTAPI rk_w_IoCreateSymbolicLink(PUNICODE_STRING l, PUNICODE_STRING d)
{ RX_OAT a, b; if (rx_qq(l, &a.us, a.b, 300)) l = &a.us; if (rx_qq(d, &b.us, b.b, 300)) d = &b.us; return rw_IoCreateSymbolicLink(l, d); }
RXW_REAL(IoCreateUnprotectedSymbolicLink); NTSTATUS NTAPI rk_w_IoCreateUnprotectedSymbolicLink(PUNICODE_STRING l, PUNICODE_STRING d)
{ RX_OAT a, b; if (rx_qq(l, &a.us, a.b, 300)) l = &a.us; if (rx_qq(d, &b.us, b.b, 300)) d = &b.us; return rw_IoCreateUnprotectedSymbolicLink(l, d); }
RXW_REAL(IoDeleteSymbolicLink); NTSTATUS NTAPI rk_w_IoDeleteSymbolicLink(PUNICODE_STRING l)
{ RX_OAT a; if (rx_qq(l, &a.us, a.b, 300)) l = &a.us; return rw_IoDeleteSymbolicLink(l); }

/* Windows NT 3.1 gives its administrators no SeLoadDriverPrivilege, although they load drivers through the service
 * controller there; from NT 3.5 on they have it.  A driver that lets only its loader in asks for that privilege
 * (HWiNFO32: "Cannot install the HWiNFO driver", its device answered "access denied").  On NT 3.1 this one question, and no
 * other, is answered with yes when
 *   - the user has allowed it for the program that runs (REXSHIM's box, shimapi490.c; told with IOCTL_REXK_DRVRIGHT), and
 *   - the caller is an administrator: SeAccessCheck against a list that names nobody else.
 * (The project's owner agreed to this, 28 Dec 2026.) */
static int rx_caller_is_admin(void)
{
    typedef VOID (NTAPI *CAP)(PVOID); typedef BOOLEAN (NTAPI *ACC)(PVOID, PVOID, BOOLEAN, ACCESS_MASK, ACCESS_MASK, PVOID *, PVOID, KPROCESSOR_MODE, ACCESS_MASK *, NTSTATUS *);
    static const ULONG sd[] = {
        0x80040001UL, 20, 20, 0, 36,                                              /* self-relative, a DACL; owner and group: the SID behind */
        0x00000201UL, 0x05000000UL, 32, 544,                                      /* S-1-5-32-544 */
        0x00200002UL, 1, 0x00180000UL, 1, 0x00000201UL, 0x05000000UL, 32, 544     /* one entry: Administrators, access 1 */
    };
    static const GENERIC_MAPPING gm = { 1, 1, 1, 1 };
    CAP cap = (CAP)s_host("SeCaptureSubjectContext"), rel = (CAP)s_host("SeReleaseSubjectContext"); ACC acc = (ACC)s_host("SeAccessCheck");
    ULONG subj[8]; ACCESS_MASK got = 0; NTSTATUS st = STATUS_ACCESS_DENIED; PVOID privs = NULL; BOOLEAN ok;
    if (!cap || !rel || !acc || s_KeGetCurrentIrql() != PASSIVE_LEVEL) return 0;
    cap(subj);
    ok = acc((PVOID)sd, subj, FALSE, 1, 0, &privs, (PVOID)&gm, UserMode, &got, &st);
    rel(subj);
    return ok && (got & 1);
}
HANDLE NTAPI rk_impl_PsGetCurrentProcessId(VOID); PEPROCESS NTAPI rk_impl_PsGetCurrentProcess(VOID);      /* rexk.c */
/* the processes the user has said Yes for: EPROCESS and process id (0 while REXK does not know where that is) */
static struct { PVOID ep; ULONG pid; } s_dr[64]; static KSPIN_LOCK s_drlock; static int s_drn;
static ULONG rx_pid(void) { return rkx_pidoff >= 0 ? (ULONG)(ULONG_PTR)rk_impl_PsGetCurrentProcessId() : 0; }
NTSTATUS rkx_drvright(int on)
{
    PVOID ep = (PVOID)rk_impl_PsGetCurrentProcess(); ULONG pid = rx_pid(); KIRQL o; int i;
    if (!(s_major == 3 && s_minor < 50)) return STATUS_INVALID_DEVICE_REQUEST;
    if (on && !rx_caller_is_admin()) return STATUS_ACCESS_DENIED;
    o = rx_lock(&s_drlock);
    for (i = 0; i < 64; i++) if (s_dr[i].ep == ep) s_dr[i].ep = NULL;
    if (on) {
        for (i = 0; i < 64 && s_dr[i].ep; i++) ;
        if (i == 64) i = s_drn++ & 63;                           /* the oldest ones ended without a word */
        s_dr[i].ep = ep; s_dr[i].pid = pid;
    }
    rx_unlock(&s_drlock, o);
    return STATUS_SUCCESS;
}
static int rx_drv_allowed(void)
{
    PVOID ep = (PVOID)rk_impl_PsGetCurrentProcess(); ULONG pid = rx_pid(); KIRQL o; int i, r = 0;
    o = rx_lock(&s_drlock);
    for (i = 0; i < 64; i++) if (s_dr[i].ep == ep && (!s_dr[i].pid || !pid || s_dr[i].pid == pid)) r = 1;
    rx_unlock(&s_drlock, o);
    return r;
}
RXW_REAL(SeSinglePrivilegeCheck); BOOLEAN NTAPI rk_w_SeSinglePrivilegeCheck(LUID l, KPROCESSOR_MODE m)
{
    if (((t_SeSinglePrivilegeCheck)rw_SeSinglePrivilegeCheck)(l, m)) return TRUE;
    return m == UserMode && s_major == 3 && s_minor < 50 && l.LowPart == SE_LOAD_DRIVER_PRIVILEGE && !l.HighPart && rx_drv_allowed() && rx_caller_is_admin();
}

typedef struct { const char *n; PVOID w; PVOID *real; } RX_WRAP;
#define W(x) { #x, (PVOID)rk_w_##x, (PVOID *)&rw_##x }
const RX_WRAP rkx_wrap[] = {
    W(ZwCreateFile), W(ZwOpenFile), W(ZwOpenKey), W(ZwCreateKey), W(ZwCreateSection), W(ZwOpenSection),
    W(ZwOpenSymbolicLinkObject), W(ZwCreateSymbolicLinkObject), W(ZwCreateDirectoryObject), W(ZwOpenDirectoryObject),
    W(ZwOpenEvent), W(ZwOpenProcess), W(ZwOpenThread), W(ZwOpenTimer), W(PsCreateSystemThread), W(IoCreateFile),
    W(ObOpenObjectByName), W(ZwCreateEvent), W(ZwCreateTimer), W(ZwDeleteFile), W(ZwQueryFullAttributesFile),
    W(ObOpenObjectByPointer), W(ObReferenceObjectByName),
    W(IoCreateSymbolicLink), W(IoCreateUnprotectedSymbolicLink), W(IoDeleteSymbolicLink), W(SeSinglePrivilegeCheck),
    { NULL, NULL, NULL }
};
/* whether this system needs the wrappers (before Windows 2000) */
int rkx_old_objects(void) { return s_major < 5; }

/* ===================== SeExports before Windows 2000 =====================
 * Drivers read SE_EXPORTS with Windows XP's (and later) layout; NT 3.x / 4.0
 * have a shorter structure with other offsets, so a SID pointer read from it
 * may be a privilege number.  Below Windows 2000 REXK gives its own, in the
 * newer layout: privilege numbers and well-known SIDs are fixed values. */
typedef struct { UCHAR rev, n; UCHAR auth[6]; ULONG sub[2]; } RX_SID;
#define SID1(a, s0) { 1, 1, { 0, 0, 0, 0, 0, a }, { s0, 0 } }
#define SID0(a) { 1, 0, { 0, 0, 0, 0, 0, a }, { 0, 0 } }
#define SID2(a, s0, s1) { 1, 2, { 0, 0, 0, 0, 0, a }, { s0, s1 } }
static RX_SID rx_sids[] = {
    SID1(0, 0), SID1(1, 0), SID1(2, 0), SID1(3, 0), SID1(3, 1), SID0(5), SID1(5, 1), SID1(5, 2), SID1(5, 3), SID1(5, 4),
    SID1(5, 18), SID2(5, 32, 544), SID2(5, 32, 545), SID2(5, 32, 546), SID2(5, 32, 547), SID2(5, 32, 548), SID2(5, 32, 549),
    SID2(5, 32, 550), SID2(5, 32, 551), SID1(5, 11), SID1(5, 12), SID1(5, 7),                       /* ..AnonymousLogon: 22 */
    SID1(5, 19), SID1(5, 20),                                                                        /* LocalService, NetworkService */
    SID1(5, 17), SID1(16, 0), SID1(16, 4096), SID1(16, 8192), SID1(16, 12288), SID1(16, 16384), SID1(3, 4)
};
typedef struct { ULONG lo; LONG hi; } RX_LUID;
static struct {
    RX_LUID p1[23];                    /* SeCreateTokenPrivilege .. SeRemoteShutdownPrivilege */
    PVOID s1[22];                      /* SeNullSid .. SeAnonymousLogonSid */
    RX_LUID p2[3];                     /* SeUndock, SeSyncAgent, SeEnableDelegation */
    PVOID s2[2];                       /* SeLocalServiceSid, SeNetworkServiceSid */
    RX_LUID p3[8];                     /* SeManageVolume .. SeCreateSymbolicLink */
    PVOID s3[7];                       /* SeIUserSid .. SeOwnerRightsSid */
} rx_seexports;
PVOID rkx_seexports(void)
{
    static const UCHAR p1[23] = { 2, 3, 4, 5, 6, 7, 8, 9, 10, 15, 14, 11, 12, 13, 16, 17, 18, 19, 20, 21, 22, 23, 24 };
    int i;
    if (s_major >= 5) return NULL;                            /* the system's own has this layout */
    for (i = 0; i < 23; i++) rx_seexports.p1[i].lo = p1[i];
    for (i = 0; i < 22; i++) rx_seexports.s1[i] = &rx_sids[i];
    for (i = 0; i < 3; i++) rx_seexports.p2[i].lo = 25 + i;
    rx_seexports.s2[0] = &rx_sids[22]; rx_seexports.s2[1] = &rx_sids[23];
    for (i = 0; i < 8; i++) rx_seexports.p3[i].lo = 28 + i;
    for (i = 0; i < 7; i++) rx_seexports.s3[i] = &rx_sids[24 + i];
    return &rx_seexports;
}

/* "\\Device\\Harddisk0\\DR0": the whole disk's device from Windows 2000 on.  Before, it is "...\\Partition0"; a link of the later name
 * leads to it, so that a bound driver and its program find the disk under both (AOMEI's looks for "\\DR").  Who opens it is
 * asked by the device itself, as ever. */
static void disk_links(void)
{
    t_ZwOpenDir od = (t_ZwOpenDir)rk_find("ZwOpenDirectoryObject"); t_ZwClose cl = (t_ZwClose)s_host("ZwClose");
    NTSTATUS (NTAPI *mk)(PUNICODE_STRING, PUNICODE_STRING) = (NTSTATUS (NTAPI *)(PUNICODE_STRING, PUNICODE_STRING))s_host("IoCreateSymbolicLink");
    static const WCHAR base[] = L"\\Device\\Harddisk"; WCHAR a[48], b[48]; UNICODE_STRING d, l, t; OBJECT_ATTRIBUTES oa; HANDLE h; int i, k, n;
    if (s_major >= 5 || !od || !cl || !mk) return;
    for (i = 0; i < 16; i++) {
        for (n = 0; base[n]; n++) a[n] = b[n] = base[n];
        if (i > 9) { a[n] = b[n] = L'1'; n++; }
        a[n] = b[n] = (WCHAR)(L'0' + i % 10); n++;
        d.Buffer = a; d.Length = d.MaximumLength = (USHORT)(n * 2);
        InitializeObjectAttributes(&oa, &d, OBJ_CASE_INSENSITIVE, NULL, NULL);
        if (!NT_SUCCESS(od(&h, 1 /* DIRECTORY_QUERY */, &oa))) continue;
        cl(h); k = n;
        a[k++] = L'\\'; a[k++] = L'D'; a[k++] = L'R'; if (i > 9) a[k++] = L'1'; a[k++] = (WCHAR)(L'0' + i % 10);
        l.Buffer = a; l.Length = l.MaximumLength = (USHORT)(k * 2);
        { static const WCHAR p0[] = L"\\Partition0"; for (k = 0; p0[k]; k++) b[n + k] = p0[k]; }
        t.Buffer = b; t.Length = t.MaximumLength = (USHORT)((n + k) * 2);
        mk(&l, &t);                                          /* (there already: nothing to do) */
    }
}
/* ===================== a driver's start on NT 3.x =====================
 * Drivers read DriverObject->DriverExtension (ServiceKeyName, AddDevice);
 * NT 3.x leaves that field empty.  REXK fills it before the driver's own
 * DriverEntry runs (RexKDriverEntry in rexka.S calls this). */
typedef struct { PDRIVER_OBJECT drv; PVOID adddevice; ULONG count; UNICODE_STRING service; PVOID more[8]; ULONG magic; volatile LONG entering; PVOID was[8]; } RX_DRVEXT;      /* more: the functions 16h to 1Bh */
#define RX_MORE 0x65726F4DUL
static PVOID rx_more(PVOID drv, int major)
{
    RX_DRVEXT *x = *(RX_DRVEXT **)((PUCHAR)drv + 0x18);
    return x && (ULONG_PTR)x >= 0x80000000UL && x->magic == RX_MORE && x->drv == drv && major >= 0x16 && major < 0x1E ? x->more[major - 0x16] : NULL;
}
typedef NTSTATUS (NTAPI *RX_ENTRY)(PDRIVER_OBJECT, PUNICODE_STRING);
/* The words behind the driver object are a pool block of somebody else: whoever gets that block while DriverEntry runs writes over the
 * driver's functions (USBHUB.SYS lost its Plug and Play function that way at every second start).  They are taken away at the driver's
 * next call that could use the pool, and the words put back. */
static PDRIVER_OBJECT s_enter;
static void rx_grab(void)
{
    PDRIVER_OBJECT drv = s_enter; RX_DRVEXT *x; PUCHAR *t, a; int i;
    if (!drv || (x = *(RX_DRVEXT **)((PUCHAR)drv + 0x18)) == NULL || !x->entering) return;
    t = (PUCHAR *)((PUCHAR)drv + 0x38); a = (PUCHAR)drv->DriverStart;
    for (i = RX_ENTRIES(drv); i < 0x1C; i++) if (t[i] != x->was[i - 0x16] && t[i] >= a && t[i] < a + drv->DriverSize) { x->more[i - 0x16] = t[i]; t[i] = x->was[i - 0x16]; }
}
#define GRAB(ret, name, args, call) typedef ret (NTAPI *tg_##name) args; static ret NTAPI rg_##name args { static tg_##name f; if (!f) f = (tg_##name)s_host(#name); rx_grab(); return f call; }
GRAB(PVOID, ExAllocatePool, (POOL_TYPE t, SIZE_T n), (t, n))
GRAB(NTSTATUS, IoCreateDevice, (PDRIVER_OBJECT d, ULONG n, PUNICODE_STRING u, DEVICE_TYPE t, ULONG c, BOOLEAN e, PDEVICE_OBJECT *o), (d, n, u, t, c, e, o))
GRAB(NTSTATUS, PsCreateSystemThread, (PHANDLE h, ULONG m, PVOID o, HANDLE p, PVOID c, PKSTART_ROUTINE r, PVOID x), (h, m, o, p, c, r, x))
GRAB(NTSTATUS, RtlAnsiStringToUnicodeString, (PUNICODE_STRING d, PVOID s, BOOLEAN a), (d, s, a))
GRAB(VOID, RtlInitUnicodeString, (PUNICODE_STRING d, PCWSTR s), (d, s))
GRAB(VOID, KeInitializeSpinLock, (PKSPIN_LOCK l), (l))
GRAB(VOID, KeInitializeEvent, (PRKEVENT e, EVENT_TYPE t, BOOLEAN s), (e, t, s))
static PVOID NTAPI rg_ExAllocatePoolWithTag(POOL_TYPE t, SIZE_T n, ULONG tag) { (void)tag; return rg_ExAllocatePool(t, n); }
/* Since NT 3.5 a driver's DriverEntry runs in the System process, whoever
 * asked for the driver; on NT 3.1 in the caller's - the service controller -
 * and the handles it opens and closes are that program's.  (Measured with
 * IONPNP.SYS of Inside Out Networks: right after its start the controller's
 * connection to its caller was gone, error 1726.)  A system thread runs it. */
#define IS_NT31() (s_major == 3 && s_minor < 50)                          /* Windows NT 3.1 */
/* SCSI drivers.  The structure a miniport hands to ScsiPortInitialize grew
 * with NT 3.5 (vendor and device number of a PCI card, 4Ch bytes), and the
 * one it gets in its HwFindAdapter (second channel, 7Ch bytes).  NT 3.1's
 * SCSIPORT.SYS answers "revision mismatch" to the first (measured: USBMS.SYS)
 * and has no room for the end of the second.  The import of the driver is
 * exchanged before its DriverEntry runs. */
typedef ULONG (NTAPI *RX_SPINIT)(PVOID, PVOID, PULONG, PVOID);
typedef ULONG (NTAPI *RX_SPFIND)(PVOID, PVOID, PVOID, PCHAR, PULONG, PBOOLEAN);
static RX_SPINIT s_spinit; static RX_SPFIND s_spfind;           /* (drivers start one after the other: IopLoadDriver holds a lock) */
static ULONG NTAPI sp_find(PVOID ext, PVOID ctx, PVOID bus, PCHAR arg, PULONG cfg, PBOOLEAN again)
{
    ULONG big[0x20], len = cfg[0], r, i;
    if (len >= 0x7C || len < 0x40) return s_spfind(ext, ctx, bus, arg, cfg, again);
    for (i = 0; i < 0x20; i++) big[i] = i < len / 4 ? cfg[i] : 0;
    big[0] = 0x7C; if (len <= 0x58) ((PUCHAR)big)[0x59] = 8;                 /* MaximumNumberOfTargets */
    r = s_spfind(ext, ctx, bus, arg, big, again);
    big[0] = len; for (i = 0; i < len / 4; i++) cfg[i] = big[i];
    return r;
}
/* ... and a miniport without an adapter gets REXK's own port (rexksp.c) */
extern int rksp_ready(PVOID (*)(const char *)), rksp_ours(PVOID); extern ULONG rksp_init(PDRIVER_OBJECT, PULONG, PVOID); extern void rksp_notify(ULONG, PVOID, PULONG), rksp_complete(PVOID, UCHAR, UCHAR, UCHAR, UCHAR);
static int s_spplain; static VOID (__cdecl *s_spnotify)(ULONG, PVOID, ULONG, ULONG, ULONG, ULONG); static VOID (NTAPI *s_spcomplete)(PVOID, UCHAR, UCHAR, UCHAR, UCHAR);
static VOID __cdecl sp_notify(ULONG type, PVOID ext, ULONG a, ULONG b, ULONG c, ULONG d)
{
    ULONG v[4]; if (!rksp_ours(ext)) { s_spnotify(type, ext, a, b, c, d); return; }
    v[0] = a; v[1] = b; v[2] = c; v[3] = d; rksp_notify(type, ext, v);
}
static VOID NTAPI sp_complete(PVOID ext, UCHAR path, UCHAR t, UCHAR l, UCHAR st) { if (rksp_ours(ext)) rksp_complete(ext, path, t, l, st); else s_spcomplete(ext, path, t, l, st); }
static ULONG NTAPI sp_init(PVOID drv, PVOID reg, PULONG hw, PVOID ctx)
{
    ULONG c[0x10], i, r;
    if (s_spplain && !hw[4] && !hw[12] && hw[0] >= 0x40 && rksp_ready(s_host)) return rksp_init((PDRIVER_OBJECT)drv, hw, ctx);
    if (hw[0] <= 0x40) return s_spinit(drv, reg, hw, ctx);
    for (i = 0; i < 0x10; i++) c[i] = hw[i];
    c[0] = 0x40; if (c[1] == 5 /* PCIBus: a bus this SCSIPORT does not know */) c[1] = 1;
    s_spfind = (RX_SPFIND)c[5]; c[5] = (ULONG)sp_find;
    r = s_spinit(drv, reg, c, ctx);
    return r;
}
static void sp_imports(PDRIVER_OBJECT drv)
{
    PUCHAR b = (PUCHAR)drv->DriverStart; PULONG d, o, t; ULONG at, sz;
    if (!b || *(PUSHORT)b != 0x5A4D) return;
    at = *(PULONG)(b + *(PLONG)(b + 0x3C) + 0x80); sz = drv->DriverSize; s_spplain = 1;
    if (!at || at >= sz) return;
    for (d = (PULONG)(b + at); d[3] && d[3] < sz; d += 5) {
        PUCHAR n = b + d[3]; int i; static const char w[] = "scsiport.sys";
        for (i = 0; w[i] && (n[i] | 0x20) == (UCHAR)(w[i] | 0x20); i++) ;
        if (w[i] || !d[0] || d[0] >= sz || !d[4] || d[4] >= sz) continue;
        for (o = (PULONG)(b + d[0]), t = (PULONG)(b + d[4]); *o; o++, t++)
            if (!(*o & 0x80000000UL) && *o < sz) {
                const char *f = (const char *)b + *o + 2;
                if (!rk_strcmp97(f, "ScsiPortInitialize")) { if (*t != (ULONG)sp_init) { s_spinit = (RX_SPINIT)*t; *t = (ULONG)sp_init; } }
                else if (!rk_strcmp97(f, "ScsiPortNotification")) { if (*t != (ULONG)sp_notify) { *(PULONG)&s_spnotify = *t; *t = (ULONG)sp_notify; } }
                else if (!rk_strcmp97(f, "ScsiPortCompleteRequest")) { if (*t != (ULONG)sp_complete) { *(PULONG)&s_spcomplete = *t; *t = (ULONG)sp_complete; } }
                else if (rk_strcmp97(f, "ScsiPortStallExecution") && rk_strcmp97(f, "ScsiPortMoveMemory") && rk_strcmp97(f, "ScsiDebugPrint")) s_spplain = 0;
            }
    }
}
typedef struct { RX_ENTRY entry; PDRIVER_OBJECT drv; PUNICODE_STRING reg; NTSTATUS st; KEVENT done; } RX_RUN;
static VOID NTAPI run_entry(PVOID c)
{
    RX_RUN *r = (RX_RUN *)c; NTSTATUS (NTAPI *end)(NTSTATUS) = (NTSTATUS (NTAPI *)(NTSTATUS))s_host("PsTerminateSystemThread");
    r->st = r->entry(r->drv, r->reg);
    s_KeSetEvent(&r->done, 0, FALSE);
    end(STATUS_SUCCESS);
}
static NTSTATUS in_system(RX_ENTRY entry, PDRIVER_OBJECT drv, PUNICODE_STRING reg)
{
    NTSTATUS (NTAPI *ct)(PHANDLE, ULONG, PVOID, HANDLE, PVOID, PKSTART_ROUTINE, PVOID) = (NTSTATUS (NTAPI *)(PHANDLE, ULONG, PVOID, HANDLE, PVOID, PKSTART_ROUTINE, PVOID))s_host("PsCreateSystemThread");
    NTSTATUS (NTAPI *cl)(HANDLE) = (NTSTATUS (NTAPI *)(HANDLE))s_host("ZwClose"); PVOID (NTAPI *cur)(VOID) = (PVOID (NTAPI *)(VOID))s_host("IoGetCurrentProcess");
    PVOID *sys = (PVOID *)s_host("PsInitialSystemProcess"); RX_RUN r; HANDLE h;
    if (!IS_NT31() || !ct || !cl || !cur || !s_host("PsTerminateSystemThread") || (sys && cur() == *sys) || s_KeGetCurrentIrql() != PASSIVE_LEVEL) return entry(drv, reg);
    r.entry = entry; r.drv = drv; r.reg = reg; r.st = STATUS_UNSUCCESSFUL; s_KeInitializeEvent(&r.done, NotificationEvent, FALSE);
    if (!NT_SUCCESS(ct(&h, 0x1F03FF, NULL, NULL, NULL, (PKSTART_ROUTINE)run_entry, &r))) return entry(drv, reg);
    s_KeWaitForSingleObject(&r.done, Executive, KernelMode, FALSE, NULL);
    cl(h);
    return r.st;
}
static PVOID own_impl(const char *n);
/* what the driver wants of a library that has it not (NDIS.SYS): REXLDR /PREPSYS left a table behind the entry stub (rexsys.c) */
static void lib_fix(PDRIVER_OBJECT drv)
{
    PUCHAR b = (PUCHAR)drv->DriverStart, t; ULONG at, sz, i, n; PVOID f;
    if (!b || *(PUSHORT)b != 0x5A4D) return;
    at = *(PULONG)(b + *(PULONG)(b + 0x3C) + 0x80); sz = *(PULONG)(b + *(PULONG)(b + 0x3C) + 0x84);          /* the import directory */
    if (!at || at + sz + 72 > drv->DriverSize) return;
    t = b + at + sz + 8 + 8 + 20 + 12 + 16;
    if (*(PULONG)t != 0x58465852UL /* RXFX */ || (n = *(PULONG)(t + 4)) > 64) return;
    for (i = 0, t += 8; i < n; i++, t += 8) if ((f = own_impl((const char *)b + *(PULONG)(t + 4))) != NULL) *(PVOID *)(b + *(PULONG)t) = f;
}
NTSTATUS NTAPI rk_driver_entry_c(RX_ENTRY entry, PDRIVER_OBJECT drv, PUNICODE_STRING reg)
{
    RX_DRVEXT **slot = (RX_DRVEXT **)((PUCHAR)drv + 0x18);
    PVOID *dt = (PVOID *)rk_find("IoDriverObjectType");
    lib_fix(drv);
    if (dt && !*dt && head_type_off()) *dt = *(PVOID *)((PUCHAR)drv - head_type_off());       /* NT 3.1 exports none: the type of this very object */
    if (!*slot) {
        USHORT n = 0, at = 0, i;
        if (reg && reg->Buffer) {
            n = reg->Length / 2;
            for (i = 0; i < n; i++) if (reg->Buffer[i] == '\\') at = i + 1;
        }
        *slot = s_ExAllocatePool(NonPagedPool, sizeof(RX_DRVEXT) + (n - at + 1) * 2);
        if (*slot) {
            RX_DRVEXT *x = *slot; PWCHAR name = (PWCHAR)(x + 1);
            rk_impl_memset(x, 0, sizeof *x);
            x->drv = drv; x->magic = RX_MORE;
            for (i = at; i < n; i++) name[i - at] = reg->Buffer[i];
            name[n - at] = 0;
            x->service.Buffer = name; x->service.Length = (USHORT)((n - at) * 2); x->service.MaximumLength = x->service.Length + 2;
        }
    }
    {   /* what the driver writes behind the object belongs to somebody else: kept, and put back as it was */
        PVOID *t = (PVOID *)((PUCHAR)drv + 0x38); int n = RX_ENTRIES(drv), i; NTSTATUS st; PDRIVER_OBJECT before = s_enter;
        if (n < 0x16 || n >= 0x1C || !*slot) return in_system(entry, drv, reg);
        for (i = n; i < 0x1C; i++) (*slot)->was[i - 0x16] = t[i];
        sp_imports(drv);
        (*slot)->entering = 1; s_enter = drv;
        disk_links();
        st = in_system(entry, drv, reg);
        rx_grab(); (*slot)->entering = 0; s_enter = before;
        return st;
    }
}
extern void rk_impl_RexKDriverEntry(void);

/* ===================== the performance counter on NT 3.x =====================
 * NT 3.x's HAL counts with the 8254 timer and the clock interrupt: with
 * interrupts off (HIGH_LEVEL) the count does not move.  Measured: CPU-Z's
 * driver raises to HIGH_LEVEL, reads an MSR and waits 5 ms on
 * KeQueryPerformanceCounter - on NT 3.1 for ever (the system stood still).
 * With a time stamp counter REXK counts with it instead, its rate measured
 * against the system's counter when REXK starts.  NT 4.0's HAL for one
 * processor counts the same way (measured on SP1: CPU-Z froze it at
 * "Processors"), later ones may ("Standard PC"): so the system is asked. */
typedef LARGE_INTEGER (NTAPI *t_KeQueryPerformanceCounter)(PLARGE_INTEGER);
typedef VOID (NTAPI *t_KeStallExecutionProcessor)(ULONG);
static t_KeQueryPerformanceCounter s_qpc;
static ULONGLONG s_tscfreq;
static ULONGLONG rdtsc97(void) { ULONG lo, hi; __asm__ volatile ("rdtsc" : "=a"(lo), "=d"(hi)); return ((ULONGLONG)hi << 32) | lo; }
/* does the system's counter stand still while interrupts are off?  25 ms, two and a half clock interrupts */
static int qpc_stands(t_KeStallExecutionProcessor stall)
{
    LARGE_INTEGER f, p0, p1; ULONG fl; int i;
    __asm__ volatile ("pushfl; popl %0; cli" : "=r"(fl));
    p0 = s_qpc(&f);
    for (i = 0; i < 5; i++) stall(5000);
    p1 = s_qpc(NULL);
    __asm__ volatile ("pushl %0; popfl" : : "r"(fl) : "cc");
    return f.QuadPart > 0 && (p1.QuadPart - p0.QuadPart) * 1000 < 15 * f.QuadPart;
}
static void tsc_calibrate(PVOID (*h)(const char *))
{
    t_KeStallExecutionProcessor stall = (t_KeStallExecutionProcessor)h("KeStallExecutionProcessor");
    ULONG a, b, c, d; LARGE_INTEGER f, p0, p1; ULONGLONG t0, t1;
    s_qpc = (t_KeQueryPerformanceCounter)h("KeQueryPerformanceCounter");
    if (!s_qpc || !stall || (s_major >= 4 && !qpc_stands(stall))) return;
    __asm__ volatile ("pushfl; popl %%eax; movl %%eax, %%ecx; xorl $0x200000, %%eax; pushl %%eax; popfl; pushfl; popl %%eax; pushl %%ecx; popfl; xorl %%ecx, %%eax"
                      : "=a"(a) : : "ecx");
    if (!(a & 0x200000)) return;
    __asm__ volatile ("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(1));
    if (!(d & 0x10)) return;                                      /* no TSC */
    p0 = s_qpc(&f); t0 = rdtsc97();
    stall(50000); stall(50000);
    p1 = s_qpc(NULL); t1 = rdtsc97();
    if (f.QuadPart <= 0 || p1.QuadPart <= p0.QuadPart || t1 <= t0) return;
    s_tscfreq = (t1 - t0) * (ULONGLONG)f.QuadPart / (ULONGLONG)(p1.QuadPart - p0.QuadPart);
}
LARGE_INTEGER NTAPI rk_impl_KeQueryPerformanceCounter(PLARGE_INTEGER freq)
{
    LARGE_INTEGER r;
    if (!s_tscfreq) return s_qpc(freq);
    if (freq) freq->QuadPart = (LONGLONG)s_tscfreq;
    r.QuadPart = (LONGLONG)rdtsc97();
    return r;
}
/* ===================== the PCI bus of Windows NT 3.1 ===================== */
/* NT 3.1's HAL knows Isa, Eisa and Internal; PCIBus came with NT 3.5.  A
 * driver for a PCI card asks it with InterfaceType 5 (measured with USBD.SYS
 * of Inside Out Networks).  On a PC the bus addresses of a PCI card are the
 * processor's, and its interrupt line is an input of the interrupt
 * controllers like one of ISA. */
typedef BOOLEAN (NTAPI *t_HalTranslateBusAddress)(INTERFACE_TYPE, ULONG, PHYSICAL_ADDRESS, PULONG, PPHYSICAL_ADDRESS);
typedef ULONG (NTAPI *t_HalGetInterruptVector)(INTERFACE_TYPE, ULONG, ULONG, ULONG, PKIRQL, PKAFFINITY);
typedef PVOID (NTAPI *t_HalGetAdapter)(PDEVICE_DESCRIPTION, PULONG);
ULONG NTAPI rk_impl_HalGetBusDataByOffset(BUS_DATA_TYPE, ULONG, ULONG, PVOID, ULONG, ULONG);       /* rexk.c */
ULONG NTAPI rk_impl_HalSetBusDataByOffset(BUS_DATA_TYPE, ULONG, ULONG, PVOID, ULONG, ULONG);
ULONG NTAPI rk_impl_HalGetBusData(BUS_DATA_TYPE t, ULONG bus, ULONG slot, PVOID buf, ULONG len)
{
    static ULONG (NTAPI *f)(BUS_DATA_TYPE, ULONG, ULONG, PVOID, ULONG);
    if (t == PCIConfiguration) return rk_impl_HalGetBusDataByOffset(t, bus, slot, buf, 0, len);
    if (!f) f = (ULONG (NTAPI *)(BUS_DATA_TYPE, ULONG, ULONG, PVOID, ULONG))s_host("HalGetBusData");
    return f(t, bus, slot, buf, len);
}
BOOLEAN NTAPI rk_impl_HalTranslateBusAddress(INTERFACE_TYPE t, ULONG bus, PHYSICAL_ADDRESS a, PULONG space, PPHYSICAL_ADDRESS out)
{
    static t_HalTranslateBusAddress f;
    if (t == PCIBus) { *out = a; return TRUE; }                /* (the kind of address stays: 1 ports, 0 memory) */
    if (!f) f = (t_HalTranslateBusAddress)s_host("HalTranslateBusAddress");
    return f(t, bus, a, space, out);
}
ULONG NTAPI rk_impl_HalGetInterruptVector(INTERFACE_TYPE t, ULONG bus, ULONG level, ULONG vec, PKIRQL irql, PKAFFINITY aff)
{
    static t_HalGetInterruptVector f;
    if (!f) f = (t_HalGetInterruptVector)s_host("HalGetInterruptVector");
    return t == PCIBus ? f(Isa, 0, level, level, irql, aff) : f(t, bus, level, vec, irql, aff);
}
PVOID NTAPI rk_impl_HalGetAdapter(PDEVICE_DESCRIPTION d, PULONG regs)
{
    static t_HalGetAdapter f; DEVICE_DESCRIPTION c; PVOID a;
    if (!f) f = (t_HalGetAdapter)s_host("HalGetAdapter");
    if (d->InterfaceType != PCIBus) return f(d, regs);
    /* a bus master with 32 address lines: as one of EISA, else of ISA */
    c = *d; c.Version = 0; c.InterfaceType = Eisa; c.BusNumber = 0; c.DmaWidth = Width32Bits;
    a = f(&c, regs);
    if (!a) { c.InterfaceType = Isa; a = f(&c, regs); }
    return a;
}
/* HalAssignSlotResources (NT 3.5): what the BIOS gave the card, read from its
 * configuration space - the interrupt first, then the address ranges, as NT's
 * own list has them.  The card's decoders are switched on.  Nothing is moved,
 * and nothing is written into the registry's list of used resources. */
NTSTATUS NTAPI rk_impl_HalAssignSlotResources(PUNICODE_STRING reg, PUNICODE_STRING cls, PDRIVER_OBJECT drv, PDEVICE_OBJECT dev,
                                              INTERFACE_TYPE t, ULONG bus, ULONG slot, PCM_RESOURCE_LIST *out)
{
    ULONG id = 0, v, m, n = 0, i, bars; USHORT cmd = 0, on = 0; UCHAR hdr = 0, irq[2]; PCM_RESOURCE_LIST l; PCM_PARTIAL_RESOURCE_DESCRIPTOR p; PHYSICAL_ADDRESS z;
    (void)reg; (void)cls; (void)drv; (void)dev; *out = NULL;
    if (t != PCIBus) return STATUS_NOT_SUPPORTED;
    if (rk_impl_HalGetBusDataByOffset(PCIConfiguration, bus, slot, &id, 0, 4) != 4 || (id & 0xFFFF) == 0xFFFF) return STATUS_NO_SUCH_DEVICE;
    l = (PCM_RESOURCE_LIST)s_ExAllocatePool(PagedPool, sizeof(CM_RESOURCE_LIST) + 8 * sizeof(CM_PARTIAL_RESOURCE_DESCRIPTOR));
    if (!l) return STATUS_INSUFFICIENT_RESOURCES;
    l->Count = 1; l->List[0].InterfaceType = PCIBus; l->List[0].BusNumber = bus;
    l->List[0].PartialResourceList.Version = l->List[0].PartialResourceList.Revision = 1;
    p = l->List[0].PartialResourceList.PartialDescriptors;
    rk_impl_HalGetBusDataByOffset(PCIConfiguration, bus, slot, irq, 0x3C, 2);          /* line, pin */
    if (irq[1] && irq[0] && irq[0] != 0xFF) {
        p[n].Type = CmResourceTypeInterrupt; p[n].ShareDisposition = CmResourceShareShared; p[n].Flags = CM_RESOURCE_INTERRUPT_LEVEL_SENSITIVE;
        p[n].u.Interrupt.Level = p[n].u.Interrupt.Vector = irq[0]; p[n].u.Interrupt.Affinity = 0xFFFFFFFFUL; n++;
    }
    rk_impl_HalGetBusDataByOffset(PCIConfiguration, bus, slot, &hdr, 0x0E, 1);
    bars = (hdr & 0x7F) == 0 ? 6 : (hdr & 0x7F) == 1 ? 2 : 0;
    rk_impl_HalGetBusDataByOffset(PCIConfiguration, bus, slot, &cmd, 4, 2);
    on = cmd & ~3; rk_impl_HalSetBusDataByOffset(PCIConfiguration, bus, slot, &on, 4, 2);              /* (not decoding while the sizes are asked) */
    on = cmd;
    for (i = 0; i < bars; i++) {
        ULONG o = 0x10 + 4 * i, all = 0xFFFFFFFFUL; int wide = 0;
        rk_impl_HalGetBusDataByOffset(PCIConfiguration, bus, slot, &v, o, 4);
        rk_impl_HalSetBusDataByOffset(PCIConfiguration, bus, slot, &all, o, 4);
        rk_impl_HalGetBusDataByOffset(PCIConfiguration, bus, slot, &m, o, 4);
        rk_impl_HalSetBusDataByOffset(PCIConfiguration, bus, slot, &v, o, 4);
        if (!m) continue;
        z.QuadPart = 0;
        if (m & 1) {
            m = (m & 0xFFFC) | 0xFFFF0000UL; if (!(v & 0xFFFC)) continue;
            z.LowPart = v & 0xFFFC; p[n].Type = CmResourceTypePort; p[n].Flags = CM_RESOURCE_PORT_IO; p[n].u.Port.Start = z; p[n].u.Port.Length = ~m + 1; on |= 1;
        } else {
            wide = (m & 6) == 4; m &= ~15UL; if (!(v & ~15UL)) { i += wide; continue; }
            z.LowPart = v & ~15UL; p[n].Type = CmResourceTypeMemory; p[n].Flags = 0; p[n].u.Memory.Start = z; p[n].u.Memory.Length = ~m + 1; on |= 2;
        }
        p[n].ShareDisposition = CmResourceShareDeviceExclusive; n++; i += wide;
    }
    rk_impl_HalSetBusDataByOffset(PCIConfiguration, bus, slot, &on, 4, 2);
    l->List[0].PartialResourceList.Count = n;
    if (!n) { s_ExFreePool(l); return STATUS_INSUFFICIENT_RESOURCES; }
    *out = l;
    return STATUS_SUCCESS;
}
/* IoAssignResources (NT 3.5): the first choice of every requirement, where it
 * begins.  NT 3.1 has no arbiter to ask whether somebody else has it. */
NTSTATUS NTAPI rk_impl_IoAssignResources(PUNICODE_STRING reg, PUNICODE_STRING cls, PDRIVER_OBJECT drv, PDEVICE_OBJECT dev,
                                         PIO_RESOURCE_REQUIREMENTS_LIST q, PCM_RESOURCE_LIST *out)
{
    PCM_RESOURCE_LIST l; PCM_PARTIAL_RESOURCE_DESCRIPTOR p; PIO_RESOURCE_DESCRIPTOR d; ULONG i, n = 0, c;
    (void)reg; (void)cls; (void)drv; (void)dev;
    if (!q) return STATUS_SUCCESS;                             /* (the driver gives back what it had) */
    if (!out || !q->AlternativeLists) return STATUS_INVALID_PARAMETER;
    *out = NULL; c = q->List[0].Count; d = q->List[0].Descriptors;
    l = (PCM_RESOURCE_LIST)s_ExAllocatePool(PagedPool, sizeof(CM_RESOURCE_LIST) + c * sizeof(CM_PARTIAL_RESOURCE_DESCRIPTOR));
    if (!l) return STATUS_INSUFFICIENT_RESOURCES;
    l->Count = 1; l->List[0].InterfaceType = q->InterfaceType; l->List[0].BusNumber = q->BusNumber;
    l->List[0].PartialResourceList.Version = l->List[0].PartialResourceList.Revision = 1;
    p = l->List[0].PartialResourceList.PartialDescriptors;
    for (i = 0; i < c; i++) {
        if (d[i].Option & IO_RESOURCE_ALTERNATIVE) continue;
        p[n].Type = d[i].Type; p[n].ShareDisposition = d[i].ShareDisposition; p[n].Flags = d[i].Flags;
        switch (d[i].Type) {
            case CmResourceTypePort: p[n].u.Port.Start = d[i].u.Port.MinimumAddress; p[n].u.Port.Length = d[i].u.Port.Length; break;
            case CmResourceTypeMemory: p[n].u.Memory.Start = d[i].u.Memory.MinimumAddress; p[n].u.Memory.Length = d[i].u.Memory.Length; break;
            case CmResourceTypeInterrupt: p[n].u.Interrupt.Level = p[n].u.Interrupt.Vector = d[i].u.Interrupt.MinimumVector; p[n].u.Interrupt.Affinity = 0xFFFFFFFFUL; break;
            case CmResourceTypeDma: p[n].u.Dma.Channel = d[i].u.Dma.MinimumChannel; p[n].u.Dma.Port = 0; p[n].u.Dma.Reserved1 = 0; break;
            default: continue;
        }
        n++;
    }
    l->List[0].PartialResourceList.Count = n; *out = l;
    return STATUS_SUCCESS;
}
/* functions REXK answers itself even where the system has them */
NTSTATUS NTAPI rk_impl_IoGetDeviceObjectPointer(PUNICODE_STRING name, ACCESS_MASK acc, PFILE_OBJECT *file, PDEVICE_OBJECT *dev);
const struct { const char *n; PVOID f; } rkx_over[] = {
    { "KeQueryPerformanceCounter", (PVOID)rk_impl_KeQueryPerformanceCounter },
    { "HalGetBusData", (PVOID)rk_impl_HalGetBusData }, { "HalTranslateBusAddress", (PVOID)rk_impl_HalTranslateBusAddress },
    { "HalGetInterruptVector", (PVOID)rk_impl_HalGetInterruptVector }, { "HalGetAdapter", (PVOID)rk_impl_HalGetAdapter },
    { "ExAllocatePool", (PVOID)rg_ExAllocatePool }, { "ExAllocatePoolWithTag", (PVOID)rg_ExAllocatePoolWithTag }, { "IoCreateDevice", (PVOID)rg_IoCreateDevice },
    { "PsCreateSystemThread", (PVOID)rg_PsCreateSystemThread }, { "RtlAnsiStringToUnicodeString", (PVOID)rg_RtlAnsiStringToUnicodeString }, { "RtlInitUnicodeString", (PVOID)rg_RtlInitUnicodeString },
    { "KeInitializeSpinLock", (PVOID)rg_KeInitializeSpinLock }, { "KeInitializeEvent", (PVOID)rg_KeInitializeEvent },
    { "IoGetDeviceObjectPointer", (PVOID)rk_impl_IoGetDeviceObjectPointer },
    { NULL, NULL }
};
int rkx_over_active(const char *n) { return !rk_strcmp97(n, "KeQueryPerformanceCounter") ? s_tscfreq != 0 : IS_NT31(); }

/* ===================== setup ===================== */
typedef struct { const char *n; PVOID f; } RX_IMPL;

/* ===================== GPU-Z's driver (GPU-Z-v8.sys) ===================== */
/* PsSetCreateProcessNotifyRoutine (NT 4.0): NT 3.x has no notification.  A
 * system thread of REXK compares the process list (ZwQuerySystemInformation,
 * class 5: the process id at 44h, the parent's at 48h - as on NT 3.1, where
 * the parent is not filled in) every half second and calls the routines for
 * each new process (create) and each one that is gone - from that thread,
 * not from the process's own creating thread, and up to half a second late. */
typedef VOID (NTAPI *RX_PNOTIFY)(HANDLE, HANDLE, BOOLEAN);
typedef NTSTATUS (NTAPI *t_ZwQSI)(ULONG, PVOID, ULONG, PULONG);
typedef NTSTATUS (NTAPI *t_PsCreateSystemThread)(PHANDLE, ULONG, PVOID, HANDLE, PVOID, PKSTART_ROUTINE, PVOID);
typedef NTSTATUS (NTAPI *t_KeDelay)(KPROCESSOR_MODE, BOOLEAN, PLARGE_INTEGER);
HANDLE NTAPI rk_impl_PsGetCurrentProcessId(VOID);                 /* rexk.c */
#define RX_PNMAX 8
#define RX_PIDMAX 1024
static RX_PNOTIFY s_pn[RX_PNMAX]; static KSPIN_LOCK s_pnlock; static LONG s_pnstarted;
static ULONG s_pid[RX_PIDMAX], s_ppid[RX_PIDMAX]; static int s_npid = -1;
static ULONG s_gone[64]; static LONG s_ngone;                 /* exits told already (rkx_pn_exit) */

static int pn_list(ULONG *pid, ULONG *ppid, int max)
{
    t_ZwQSI q = (t_ZwQSI)rk_find("ZwQuerySystemInformation");
    ULONG size = 0x10000, ret = 0, off = 0; PUCHAR b; NTSTATUS st; int n = 0;
    if (!q) return -1;
    for (;;) {
        b = (PUCHAR)s_ExAllocatePool(PagedPool, size);
        if (!b) return -1;
        st = q(5, b, size, &ret);
        if (NT_SUCCESS(st)) break;
        s_ExFreePool(b);
        if (st != (NTSTATUS)0xC0000004L || size >= 0x400000) return -1;
        size *= 2;
    }
    for (;;) {
        ULONG next = *(ULONG *)(b + off);
        if (off + 0x4C > size) break;
        if (n < max) { pid[n] = *(ULONG *)(b + off + 0x44); ppid[n] = *(ULONG *)(b + off + 0x48); n++; }
        if (!next) break;
        off += next;
    }
    s_ExFreePool(b);
    return n;
}
static void pn_call(HANDLE parent, HANDLE pid, BOOLEAN create)
{
    RX_PNOTIFY r[RX_PNMAX]; KIRQL o; int i;
    s_KeAcquireSpinLock(&s_pnlock, &o);
    for (i = 0; i < RX_PNMAX; i++) r[i] = s_pn[i];
    s_KeReleaseSpinLock(&s_pnlock, o);
    for (i = 0; i < RX_PNMAX; i++) if (r[i]) r[i](parent, pid, create);
}
static VOID NTAPI pn_thread(PVOID ctx)
{
    static ULONG cur[RX_PIDMAX], cpp[RX_PIDMAX];
    t_KeDelay dl = (t_KeDelay)s_host("KeDelayExecutionThread");
    LARGE_INTEGER t; int n, i, j;
    (void)ctx;
    t.QuadPart = -5000000;                                     /* 0.5 s */
    for (;;) {
        n = pn_list(cur, cpp, RX_PIDMAX);
        if (n >= 0) {
            if (s_npid >= 0) {
                for (i = 0; i < n; i++) {                       /* new */
                    for (j = 0; j < s_npid && s_pid[j] != cur[i]; j++) ;
                    if (j == s_npid && cur[i]) pn_call((HANDLE)(ULONG_PTR)cpp[i], (HANDLE)(ULONG_PTR)cur[i], TRUE);
                }
                /* a process that is gone was told by rkx_pn_exit, in its own
                 * context, if it ended through REXCORE; one that ended
                 * otherwise is not told here: Windows calls the routine in the
                 * exiting process, and a driver may touch that process's memory
                 * (GPU-Z 2.72's did: a page fault in its routine, called from
                 * this thread) */
                for (j = 0; j < s_npid; j++) {
                    for (i = 0; i < n && cur[i] != s_pid[j]; i++) ;
                    if (i == n) { int g; for (g = 0; g < 64; g++) if (s_gone[g] == s_pid[j]) s_gone[g] = 0; }
                }
            }
            for (i = 0; i < n; i++) { s_pid[i] = cur[i]; s_ppid[i] = cpp[i]; }
            s_npid = n;
        }
        if (!dl) break;
        dl(KernelMode, FALSE, &t);
    }
}
/* IOCTL_REXK_PROCEXIT (REXCORE, at the end of a process, in its context):
 * the routines are told now, as Windows tells them, in the exiting process */
void rkx_pn_exit(void)
{
    HANDLE pid = rk_impl_PsGetCurrentProcessId();
    int i, any = 0;
    for (i = 0; i < RX_PNMAX; i++) if (s_pn[i]) any = 1;
    if (!any || rkx_pidoff < 0) return;
    s_gone[(ULONG)InterlockedIncrement(&s_ngone) & 63] = (ULONG)(ULONG_PTR)pid;
    pn_call(NULL, pid, FALSE);
}
NTSTATUS NTAPI rk_impl_PsSetCreateProcessNotifyRoutine(RX_PNOTIFY r, BOOLEAN remove)
{
    KIRQL o; int i; NTSTATUS st = remove ? STATUS_PROCEDURE_NOT_FOUND : STATUS_INVALID_PARAMETER;
    if (!r) return STATUS_INVALID_PARAMETER;
    s_KeAcquireSpinLock(&s_pnlock, &o);
    for (i = 0; i < RX_PNMAX; i++) {
        if (remove && s_pn[i] == r) { s_pn[i] = NULL; st = STATUS_SUCCESS; break; }
        if (!remove && !s_pn[i]) { s_pn[i] = r; st = STATUS_SUCCESS; break; }
    }
    s_KeReleaseSpinLock(&s_pnlock, o);
    if (NT_SUCCESS(st) && !remove && InterlockedExchange(&s_pnstarted, 1) == 0) {
        t_PsCreateSystemThread ct = (t_PsCreateSystemThread)s_host("PsCreateSystemThread");
        HANDLE h;
        if (!ct || !NT_SUCCESS(ct(&h, 0x1F03FF, NULL, NULL, NULL, (PKSTART_ROUTINE)pn_thread, NULL))) {
            s_pnstarted = 0;
            s_KeAcquireSpinLock(&s_pnlock, &o); s_pn[i] = NULL; s_KeReleaseSpinLock(&s_pnlock, o);
            return STATUS_INSUFFICIENT_RESOURCES;
        }
        ((t_ZwClose)s_host("ZwClose"))(h);
    }
    return st;
}
/* the device objects of a driver, each referenced (Windows XP) */
NTSTATUS NTAPI rk_impl_IoEnumerateDeviceObjectList(PDRIVER_OBJECT drv, PDEVICE_OBJECT *list, ULONG size, PULONG actual)
{
    PDEVICE_OBJECT d; ULONG n = 0, i = 0;
    if (!drv || !actual) return STATUS_INVALID_PARAMETER;
    for (d = drv->DeviceObject; d; d = d->NextDevice) n++;
    *actual = n;
    if (size < n * sizeof(PDEVICE_OBJECT) || !list) return STATUS_BUFFER_TOO_SMALL;
    for (d = drv->DeviceObject; d && i < n; d = d->NextDevice) {
        s_ObReferenceObjectByPointer(d, 0, NULL, KernelMode);
        list[i++] = d;
    }
    return STATUS_SUCCESS;
}
/* the lowest device of a stack, referenced.  NT 3.x keeps only the upward
 * link (AttachedDevice): its stacks are entered at the bottom, so the device
 * itself is the one a driver gets here */
PDEVICE_OBJECT NTAPI rk_impl_IoGetDeviceAttachmentBaseRef(PDEVICE_OBJECT d)
{
    if (!d) return NULL;
    s_ObReferenceObjectByPointer(d, 0, NULL, KernelMode);
    return d;
}
/* A disk's device by its name.  Windows NT 3.1 answers with the volume that is mounted there, if there is one: any program that has
 * "\\\\.\\PhysicalDrive0" open makes one, of the raw file system, and it is gone when that program closes its handle.  From Windows 2000 on
 * an open that wants no data is one of the device itself.  Measured with AMPA.SYS (AOMEI) and three programs at a time: its requests
 * went to a volume that was no more - "invalid access" (998), requests that never ended, STOP 35. */
NTSTATUS NTAPI rk_impl_IoGetDeviceObjectPointer(PUNICODE_STRING name, ACCESS_MASK acc, PFILE_OBJECT *file, PDEVICE_OBJECT *dev)
{
    static NTSTATUS (NTAPI *f)(PUNICODE_STRING, ACCESS_MASK, PFILE_OBJECT *, PDEVICE_OBJECT *); NTSTATUS st; PFILE_OBJECT o;
    if (!f) f = (NTSTATUS (NTAPI *)(PUNICODE_STRING, ACCESS_MASK, PFILE_OBJECT *, PDEVICE_OBJECT *))s_host("IoGetDeviceObjectPointer");
    if (!f) return STATUS_NOT_IMPLEMENTED;
    st = f(name, acc, file, dev);
    if (!NT_SUCCESS(st) || (acc & ~(ACCESS_MASK)(SYNCHRONIZE | FILE_READ_ATTRIBUTES | READ_CONTROL | WRITE_DAC | WRITE_OWNER | ACCESS_SYSTEM_SECURITY))) return st;
    o = *file;
    if (!o->FileName.Length && o->DeviceObject) *dev = rk_impl_IoGetAttachedDevice(o->DeviceObject);
    return st;
}
/* the device a filter device lies on, referenced; NULL for the lowest one.  No downward link there either: the
 * device whose AttachedDevice this one is, among the devices of all drivers and file systems. */
PDEVICE_OBJECT NTAPI rk_impl_IoGetLowerDeviceObject(PDEVICE_OBJECT x)
{
    static WCHAR dn[2][12] = { L"\\Driver", L"\\FileSystem" };
    t_MmIsAddressValid ok; t_ZwOpenDir od; t_ObRefByHandle rb; t_ZwClose cl;
    UNICODE_STRING dir; OBJECT_ATTRIBUTES oa; HANDLE h; PVOID d; PDEVICE_OBJECT v, f = NULL; DENT *e; ULONG b, i, k, n;
    /* A device that lies on another one has a stack of two or more (attaching sets it to one more than the lower one's): most questions
     * end here.  It must be quick: AMPA.SYS (AOMEI) keeps the disk it is opening in one variable for all while it asks this, and with the
     * long way through all drivers another program's open came in between - its handle for disk 0 read disk 1 (measured) */
    if (!x || x->StackSize <= 1) return NULL;
    ok = (t_MmIsAddressValid)s_host("MmIsAddressValid"); od = (t_ZwOpenDir)rk_find("ZwOpenDirectoryObject");
    rb = (t_ObRefByHandle)s_host("ObReferenceObjectByHandle"); cl = (t_ZwClose)s_host("ZwClose");
    if (!ok || !od || !rb || !cl || s_KeGetCurrentIrql() != PASSIVE_LEVEL) return NULL;
    for (k = 0; k < 2 && !f; k++) {
        for (n = 0; dn[k][n]; n++) ;
        dir.Buffer = dn[k]; dir.Length = dir.MaximumLength = (USHORT)(n * 2);
        InitializeObjectAttributes(&oa, &dir, OBJ_CASE_INSENSITIVE, NULL, NULL);
        if (!NT_SUCCESS(od(&h, 1 /* DIRECTORY_QUERY */, &oa))) continue;
        n = NT_SUCCESS(rb(h, 0, NULL, KernelMode, &d, NULL)); cl(h); if (!n) continue;
        for (b = 0; b < 37 && !f; b++) {
            if (!ok((DENT **)d + b)) break;
            for (e = ((DENT **)d)[b], i = 0; e && i < 4096 && !f; e = e->next, i++) {
                PDRIVER_OBJECT o;
                if ((ULONG_PTR)e < 0x80000000UL || !ok(e) || !ok(&e->obj)) break;
                o = (PDRIVER_OBJECT)e->obj;
                if ((ULONG_PTR)o < 0x80000000UL || !ok(o) || o->Type != 4 /* IO_TYPE_DRIVER */) continue;
                for (v = o->DeviceObject, n = 0; v && n < 4096 && ok(v) && v->Type == 3 /* IO_TYPE_DEVICE */; v = v->NextDevice, n++)
                    if (v != x && v->AttachedDevice == x) { f = v; break; }
            }
        }
        if (f && !NT_SUCCESS(s_ObReferenceObjectByPointer(f, 0, NULL, KernelMode))) f = NULL;
        s_ObDereferenceObject(d);
    }
    return f;
}
/* The start picture of Windows 2000 and later.  These systems have none: the answers are the ones Windows gives when the
 * screen is not the start picture's - nothing is drawn, FALSE. */
BOOLEAN NTAPI rk_impl_InbvResetDisplay(VOID) { return FALSE; }
BOOLEAN NTAPI rk_impl_InbvDisplayString(PUCHAR t) { (void)t; return FALSE; }
VOID NTAPI rk_impl_InbvSetScrollRegion(ULONG l, ULONG t, ULONG w, ULONG h) { (void)l; (void)t; (void)w; (void)h; }
VOID NTAPI rk_impl_InbvSetTextColor(ULONG c) { (void)c; }
VOID NTAPI rk_impl_InbvSolidColorFill(ULONG l, ULONG t, ULONG w, ULONG h, ULONG c) { (void)l; (void)t; (void)w; (void)h; (void)c; }
/* Plug and Play device properties: NT 3.x has no physical device objects,
 * and Windows answers this for a device that is not one */
NTSTATUS NTAPI rk_impl_IoGetDeviceProperty(PDEVICE_OBJECT d, ULONG prop, ULONG len, PVOID buf, PULONG ret)
{
    (void)d; (void)prop; (void)len; (void)buf;
    if (ret) *ret = 0;
    return STATUS_INVALID_DEVICE_REQUEST;
}

#define I(x) { #x, (PVOID)rk_impl_##x }
#define IF(x, f) { #x, (PVOID)f }
extern void rk_impl__allmul(void), rk_impl__aulldiv(void), rk_impl__aullrem(void), rk_impl__alldiv(void), rk_impl__allrem(void),
    rk_impl__aulldvrm(void), rk_impl__alldvrm(void), rk_impl__allshl(void), rk_impl__allshr(void), rk_impl__aullshr(void),
    rk_impl__alloca_probe(void), rk_impl__abnormal_termination(void);
/* fastcall code in rexka.S, named by its decorated label */
extern char rk_impl_InterlockedIncrement[] __asm__("@rk_impl_InterlockedIncrement@4");
extern char rk_impl_InterlockedDecrement[] __asm__("@rk_impl_InterlockedDecrement@4");
extern char rk_impl_InterlockedExchange[] __asm__("@rk_impl_InterlockedExchange@8");
extern char rk_impl_InterlockedExchangeAdd[] __asm__("@rk_impl_InterlockedExchangeAdd@8");
extern char rk_impl_InterlockedCompareExchange[] __asm__("@rk_impl_InterlockedCompareExchange@12");
extern char rk_impl_Exfi386InterlockedIncrementLong[] __asm__("@rk_impl_Exfi386InterlockedIncrementLong@4");
extern char rk_impl_Exfi386InterlockedDecrementLong[] __asm__("@rk_impl_Exfi386InterlockedDecrementLong@4");
extern char rk_impl_ExInterlockedAddLargeStatistic[] __asm__("@rk_impl_ExInterlockedAddLargeStatistic@8");
extern char rk_impl_ExfInterlockedCompareExchange64[] __asm__("@rk_impl_ExfInterlockedCompareExchange64@12");
extern char rk_impl_ExInterlockedCompareExchange64[] __asm__("@rk_impl_ExInterlockedCompareExchange64@16");
extern char rk_impl_RtlUshortByteSwap[] __asm__("@rk_impl_RtlUshortByteSwap@4");
extern char rk_impl_RtlUlongByteSwap[] __asm__("@rk_impl_RtlUlongByteSwap@4");
extern char rk_impl_RtlUlonglongByteSwap[] __asm__("@rk_impl_RtlUlonglongByteSwap@8");
const RX_IMPL rkx_impl[] = {
    I(memset), I(memcpy), I(memmove), I(memchr), I(strlen), I(strcpy), I(strcat), I(strncat), I(strcmp), I(strncmp), I(strchr),
    I(strrchr), I(strspn), I(_strlwr), I(_strupr), I(_strrev), I(_strset), I(_strnset), I(tolower), I(toupper), I(isdigit), I(islower),
    I(isupper), I(isspace), I(isxdigit), I(isprint), I(towlower), I(towupper), I(atol), I(atoi), I(rand), I(srand), I(wcscat), I(wcsncat),
    I(wcscmp), I(wcsncmp), I(wcsncpy), I(wcsrchr), I(wcsspn), I(_wcsicmp), I(_wcslwr), I(_wcsupr), I(_wcsrev), I(_wcsnset), I(_itow),
    I(mbstowcs), I(wcstombs), I(mbtowc), I(wctomb), I(qsort), I(_purecall), I(_snprintf), I(_vsnwprintf), I(_snwprintf), I(vsprintf),
    I(swprintf), I(vDbgPrintEx), I(vDbgPrintExWithPrefix), I(DbgPrintEx),
    I(_allmul), I(_aulldiv), I(_aullrem), I(_alldiv), I(_allrem), I(_aulldvrm), I(_alldvrm), I(_allshl), I(_allshr), I(_aullshr),
    I(_alloca_probe), I(_abnormal_termination), I(_global_unwind2), I(_except_handler3),
    I(InterlockedIncrement), I(InterlockedDecrement), I(InterlockedExchange), I(InterlockedExchangeAdd), I(InterlockedCompareExchange),
    I(Exfi386InterlockedIncrementLong), I(Exfi386InterlockedDecrementLong), I(Exfi386InterlockedExchangeUlong),
    I(ExInterlockedAddLargeStatistic), I(ExfInterlockedCompareExchange64), I(ExInterlockedCompareExchange64),
    I(RtlUshortByteSwap), I(RtlUlongByteSwap), I(RtlUlonglongByteSwap),
    I(KfAcquireSpinLock), I(KfReleaseSpinLock), I(KeAcquireSpinLockRaiseToSynch), I(KefAcquireSpinLockAtDpcLevel),
    I(KefReleaseSpinLockFromDpcLevel), I(KeAcquireInStackQueuedSpinLock), I(KeReleaseInStackQueuedSpinLock),
    I(KeAcquireInStackQueuedSpinLockAtDpcLevel), I(KeReleaseInStackQueuedSpinLockFromDpcLevel), I(KeAcquireInStackQueuedSpinLockRaiseToSynch),
    I(IofCallDriver), I(PoCallDriver), I(PoStartNextPowerIrp), I(PoSetPowerState), I(ObfReferenceObject), I(ObfDereferenceObject),
    I(ExfInterlockedInsertHeadList), I(ExfInterlockedInsertTailList), I(ExfInterlockedRemoveHeadList), I(ExfInterlockedPopEntryList),
    I(ExfInterlockedPushEntryList), I(ExfInterlockedAddUlong), I(InterlockedPopEntrySList), I(InterlockedPushEntrySList),
    I(ExInterlockedPopEntrySList), I(ExInterlockedPushEntrySList), I(ExInterlockedFlushSList),
    I(ExInitializeNPagedLookasideList), I(ExInitializePagedLookasideList), I(ExDeleteNPagedLookasideList), I(ExDeletePagedLookasideList),
    I(ExAllocateFromPagedLookasideList), I(ExFreeToPagedLookasideList),
    I(ExAcquireFastMutexUnsafe), I(ExReleaseFastMutexUnsafe), I(ExAcquireFastMutex), I(ExReleaseFastMutex), I(ExTryToAcquireFastMutex),
    I(ExInitializeResourceLite), I(ExReinitializeResourceLite), I(ExDeleteResourceLite), I(ExAcquireResourceExclusiveLite),
    I(ExAcquireResourceSharedLite), I(ExAcquireSharedStarveExclusive), I(ExAcquireSharedWaitForExclusive), I(ExReleaseResourceForThreadLite),
    I(ExReleaseResourceLite), I(ExConvertExclusiveToSharedLite), I(ExIsResourceAcquiredExclusiveLite), I(ExIsResourceAcquiredSharedLite),
    I(ExGetExclusiveWaiterCount), I(ExGetSharedWaiterCount), I(ExSetResourceOwnerPointer), I(ExDisableResourceBoostLite),
    I(IoAllocateWorkItem), I(IoFreeWorkItem), I(IoQueueWorkItem), I(IoGetAttachedDevice), I(IoGetAttachedDeviceReference),
    I(IoAttachDeviceToDeviceStack), I(IoReuseIrp), I(IoWMIRegistrationControl),
    I(MmMapLockedPagesSpecifyCache), I(MmFreeContiguousMemorySpecifyCache), I(MmPageEntireDriver), I(MmResetDriverPaging),
    I(MmLockPagableDataSection), I(MmLockPagableImageSection), I(MmUnlockPagableImageSection), I(MmLockPagableSectionByHandle),
    I(MmIsThisAnNtAsSystem),
    I(KeQueryInterruptTime), I(KeQueryActiveProcessors), I(KeSetSystemAffinityThread), I(KeRevertToUserAffinityThread), I(KeClearEvent),
    I(KeEnterCriticalRegion), I(KeAreApcsDisabled), I(KeInitializeTimerEx), I(KeSetTimerEx), I(KeSaveFloatingPointState),
    I(KeRestoreFloatingPointState), I(ExIsProcessorFeaturePresent), I(ExSetTimerResolution),
    I(PsGetCurrentThread), I(PsGetProcessId), I(PsGetCurrentThreadId), I(PsGetThreadId), I(PsGetThreadProcessId),
    I(PsGetCurrentProcessSessionId), I(PsGetProcessSessionId), I(PsLookupProcessByProcessId), I(IoThreadToProcess), I(KePulseEvent), I(MmAllocatePagesForMdl), I(MmFreePagesFromMdl),
    I(NdisFreePacket), I(NdisFreePacketPool), I(KeStackAttachProcess), I(KeUnstackDetachProcess), I(SePrivilegeCheck), I(ObCloseHandle), I(ObOpenObjectByName), I(ObReferenceObjectByName), I(IoSetThreadHardErrorMode), I(IoAssignResources), I(HalAssignSlotResources), I(strncpy_s),
    I(RtlGetVersion), I(VerSetConditionMask), I(RtlVerifyVersionInfo), I(RtlTestBit), I(RtlSetBit), I(RtlClearBit),
    I(RtlFindMostSignificantBit), I(RtlFindLeastSignificantBit), I(RtlCreateUnicodeString), I(RtlDowncaseUnicodeString),
    I(RtlUnicodeStringToInteger), I(RtlInt64ToUnicodeString), I(RtlStringFromGUID), I(RtlGUIDFromString), I(RtlHashUnicodeString),
    I(RtlImageNtHeader), I(RtlImageDirectoryEntryToData), I(RtlMultiByteToUnicodeN), I(RtlMultiByteToUnicodeSize),
    I(RtlUnicodeToMultiByteSize), I(RtlxAnsiStringToUnicodeSize), I(RtlxOemStringToUnicodeSize), I(RtlxUnicodeStringToAnsiSize),
    I(RtlxUnicodeStringToOemSize), I(RtlRandomEx), I(RtlCaptureStackBackTrace), I(RtlWalkFrameChain),
    I(KeRegisterBugCheckCallback), I(KeDeregisterBugCheckCallback), I(RexKDriverEntry),
    I(PsSetCreateProcessNotifyRoutine), I(IoEnumerateDeviceObjectList), I(IoGetDeviceAttachmentBaseRef), I(IoGetDeviceProperty),
    I(IoGetLowerDeviceObject), I(InbvResetDisplay), I(InbvDisplayString), I(InbvSetScrollRegion), I(InbvSetTextColor), I(InbvSolidColorFill),
    { NULL, NULL }
};
static PVOID own_impl(const char *n) { int i; for (i = 0; rkx_impl[i].n; i++) if (!rk_strcmp97(n, rkx_impl[i].n)) return rkx_impl[i].f; return NULL; }

/* the system's functions, the version, and KTHREAD's KernelApcDisable
 * (read from the first instructions of the system's KeLeaveCriticalRegion) */
typedef PVOID (*RX_HOST)(const char *);
void rkx_init(RX_HOST h)
{
#define H(n) s_##n = (t_##n)h(#n)
    s_host = h;
    PUCHAR p; ULONG *nb; int i;
    H(KeAcquireSpinLock); H(KeReleaseSpinLock); H(IoCallDriver); H(ObReferenceObjectByPointer); H(ObDereferenceObject);
    s_KeAcquireSpinLockAtDpcLevel = (t_KeSpinLockDpc)h("KeAcquireSpinLockAtDpcLevel");
    s_KeReleaseSpinLockFromDpcLevel = (t_KeSpinLockDpc)h("KeReleaseSpinLockFromDpcLevel");
    s_ExInterlockedInsertHeadList = (t_ExIntIns)h("ExInterlockedInsertHeadList");
    s_ExInterlockedInsertTailList = (t_ExIntIns)h("ExInterlockedInsertTailList");
    s_ExInterlockedRemoveHeadList = (t_ExIntRem)h("ExInterlockedRemoveHeadList");
    s_ExInterlockedPopEntryList = (t_ExIntPop)h("ExInterlockedPopEntryList");
    s_ExInterlockedPushEntryList = (t_ExIntPush)h("ExInterlockedPushEntryList");
    s_ExInterlockedAddUlong = (t_ExIntAdd)h("ExInterlockedAddUlong");
    H(KeInitializeEvent); H(KeWaitForSingleObject); H(KeSetEvent); H(KeResetEvent); H(ExQueueWorkItem); H(IoAttachDeviceByPointer);
    H(MmMapLockedPages); H(MmFreeContiguousMemory); H(KeQueryTimeIncrement); H(KeGetCurrentThread); H(KeGetCurrentIrql); H(KeQueryTickCount);
    H(KeRaiseIrql); H(KeLowerIrql); H(DbgPrint); H(RtlRandom); H(IoInitializeIrp); H(KeSetTimer); H(KeInitializeTimer);
    H(KeInitializeDpc); H(ExAllocatePool); H(ExFreePool); H(RtlUpcaseUnicodeChar); H(KeBugCheckEx); H(RtlAnsiStringToUnicodeString);
#undef H
    rk_RtlUnwind = h("RtlUnwind");
    s_KeNumberProcessors = (PUCHAR)h("KeNumberProcessors");
    /* KernelApcDisable: "mov reg, [reg+disp32]" (8B / 8A, mod 10) after the KeGetCurrentThread() */
    p = (PUCHAR)h("KeLeaveCriticalRegion");
    for (i = 0; p && i < 40; i++) {
        int pre = p[i] == 0x66, o = i + pre;
        if ((p[o] == 0x8B || p[o] == 0x8A || p[o] == 0x66) && (p[o + 1] & 0xC0) == 0x80 && *(PULONG)(p + o + 2) > 0x20
            && *(PULONG)(p + o + 2) < 0x400) {
            s_apcoff = (LONG)*(PULONG)(p + o + 2);
            s_apcsize = p[o] == 0x8A ? 1 : pre ? 2 : 4;
            break;
        }
    }
    /* version from the build number: 528 3.10, 807 3.50, 1057 3.51, 1381 4.0, 2195 5.0 */
    nb = (ULONG *)h("NtBuildNumber");
    if (nb) s_build = *nb & 0x3FFF;
    if (s_build >= 2600) { s_major = 5; s_minor = 1; } else if (s_build >= 2195) { s_major = 5; s_minor = 0; }
    else if (s_build >= 1381) { s_major = 4; s_minor = 0; } else if (s_build >= 1057) { s_major = 3; s_minor = 51; }
    else if (s_build >= 807) { s_major = 3; s_minor = 50; } else { s_major = 3; s_minor = 10; }
    tsc_calibrate(h);
}
void rkx_version(PULONG maj, PULONG min, PULONG build) { *maj = s_major; *min = s_minor; *build = s_build; }
