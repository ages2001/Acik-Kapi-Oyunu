/*
 * RetroExtender - REXSHIM: international host names, IPv6 addresses as text,
 * GUIDs from text, and the certificates inside program files.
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
 *   kernel32 / normaliz  IdnToAscii, IdnToUnicode, IdnToNameprepUnicode
 *             (Vista): Punycode, RFC 3492.  The name preparation is what the
 *             system's own case mapping gives (LCMapString), not the whole
 *             of RFC 3491's tables.
 *   ntdll     RtlIpv6AddressToString(Ex)W/A, RtlIpv6StringToAddress(Ex)W/A,
 *             RtlGUIDFromString (Windows XP / 2000)
 *   ws2_32    InetPtonW, InetNtopW (Vista)
 *   shlwapi   ChrCmpIW, ChrCmpIA; ntdll RtlDowncaseUnicodeChar
 *   imagehlp  ImageEnumerateCertificates, ImageGetCertificateHeader,
 *             ImageGetCertificateData, ImageAddCertificate,
 *             ImageRemoveCertificate (NT 4.0): the attribute certificate
 *             table at the end of a signed program - WinVerifyTrust reads a
 *             program's signature with them
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#define REXAPI
#define ST_OK       0x00000000L
#define ST_PARAM    0xC000000DL

/* ---- Punycode ------------------------------------------------------------ */
#define PB 36
static int adapt181(int delta, int num, int first)
{
    int k = 0;
    delta = first ? delta / 700 : delta / 2;
    delta += delta / num;
    while (delta > ((PB - 1) * 26) / 2) { delta /= PB - 1; k += PB; }
    return k + (PB * delta) / (delta + 38);
}
static int digit181(int d) { return d < 26 ? 'a' + d : '0' + d - 26; }
static int thr181(int k, int bias) { return k <= bias ? 1 : k >= bias + 26 ? 26 : k - bias; }
/* one label (UTF-16, surrogate pairs as one character) to "xn--..."; the length or -1 */
static int encode181(const WCHAR *s, int n, WCHAR *o, int cap)
{
    DWORD c[256]; int len = 0, i, h, b = 0, out = 0, bias = 72, delta = 0; DWORD m, nn = 128;
#define PUT(x) { if (out < cap && o) o[out] = (WCHAR)(x); out++; }
    for (i = 0; i < n; i++) {
        DWORD v = s[i];
        if (v >= 0xD800 && v < 0xDC00 && i + 1 < n && s[i + 1] >= 0xDC00 && s[i + 1] < 0xE000) v = 0x10000 + ((v - 0xD800) << 10) + (s[++i] - 0xDC00);
        if (len >= 256) return -1;
        c[len++] = v;
    }
    PUT('x') PUT('n') PUT('-') PUT('-')
    for (i = 0; i < len; i++) if (c[i] < 128) { PUT(c[i]) b++; }
    h = b;
    if (b) PUT('-')
    while (h < len) {
        for (m = 0x7FFFFFFF, i = 0; i < len; i++) if (c[i] >= nn && c[i] < m) m = c[i];
        delta += (int)(m - nn) * (h + 1); nn = m;
        for (i = 0; i < len; i++) {
            if (c[i] < nn) delta++;
            if (c[i] == nn) {
                int q = delta, k;
                for (k = PB; ; k += PB) { int t = thr181(k, bias); if (q < t) break; PUT(digit181(t + (q - t) % (PB - t))) q = (q - t) / (PB - t); }
                PUT(digit181(q))
                bias = adapt181(delta, h + 1, h == b);
                delta = 0; h++;
            }
        }
        delta++; nn++;
    }
    return out;
#undef PUT
}
/* the part after "xn--" back to UTF-16; the length or -1 */
static int decode181(const WCHAR *s, int n, WCHAR *o, int cap)
{
    DWORD c[256]; int len = 0, i = 0, b = -1, k, bias = 72, in, out = 0; DWORD nn = 128;
    for (k = 0; k < n; k++) if (s[k] == '-') b = k;
    for (k = 0; k < b; k++) { if (s[k] >= 128 || len >= 256) return -1; c[len++] = s[k]; }
    in = b >= 0 ? b + 1 : 0;
    while (in < n) {
        int old = i, w = 1;
        for (k = PB; ; k += PB) {
            int d, t;
            if (in >= n) return -1;
            d = s[in++];
            if (d >= 'a' && d <= 'z') d -= 'a'; else if (d >= 'A' && d <= 'Z') d -= 'A'; else if (d >= '0' && d <= '9') d = d - '0' + 26; else return -1;
            if (d > (0x7FFFFFFF - i) / w) return -1;
            i += d * w;
            t = thr181(k, bias);
            if (d < t) break;
            if (w > 0x7FFFFFFF / (PB - t)) return -1;
            w *= PB - t;
        }
        if (len >= 255) return -1;
        bias = adapt181(i - old, len + 1, old == 0);
        nn += (DWORD)(i / (len + 1)); i %= len + 1;
        if (nn > 0x10FFFF) return -1;
        memmove(c + i + 1, c + i, (size_t)(len - i) * sizeof c[0]);
        c[i++] = nn; len++;
    }
    for (k = 0; k < len; k++) {
        if (c[k] >= 0x10000) {
            if (out + 1 < cap && o) { o[out] = (WCHAR)(0xD800 + ((c[k] - 0x10000) >> 10)); o[out + 1] = (WCHAR)(0xDC00 + ((c[k] - 0x10000) & 0x3FF)); }
            out += 2;
        } else { if (out < cap && o) o[out] = (WCHAR)c[k]; out++; }
    }
    return out;
}
static int idn181(DWORD fl, LPCWSTR in, int n, LPWSTR out, int cap, int mode)   /* 0 ToAscii, 1 ToUnicode, 2 nameprep only */
{
    static const WCHAR xn[4] = { 'x', 'n', '-', '-' };
    WCHAR lab[64 * 4], low[256]; int i, st, at = 0, term;
    (void)fl;
    if (!in || n < -1 || n == 0 || cap < 0 || (cap && !out)) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    if (n == -1) n = lstrlenW(in) + 1;
    term = in[n - 1] == 0;
    if (term) n--;
    for (st = 0; st <= n; st = i + 1) {
        int l, k, ascii = 1; const WCHAR *src;
        for (i = st; i < n && in[i] != '.' && in[i] != 0x3002; i++) if (in[i] >= 128) ascii = 0;
        l = i - st;
        if (l > 63 * 2 || (l == 0 && i < n)) { SetLastError(ERROR_INVALID_NAME); return 0; }
        src = in + st;
        if (!ascii || mode == 2) {                       /* name preparation: lower case */
            for (k = 0; k < l; k++) low[k] = in[st + k] < 128 ? (WCHAR)(in[st + k] >= 'A' && in[st + k] <= 'Z' ? in[st + k] + 32 : in[st + k])
                                                             : (WCHAR)(ULONG_PTR)CharLowerW((LPWSTR)(ULONG_PTR)in[st + k]);
            src = low;
        }
        if (mode == 0 && !ascii) { l = encode181(src, l, lab, 256); src = lab; if (l < 0 || l > 63) { SetLastError(ERROR_INVALID_NAME); return 0; } }
        else if (mode == 1 && ascii && l > 4) {
            for (k = 0; k < 4 && (WCHAR)(src[k] >= 'A' && src[k] <= 'Z' ? src[k] + 32 : src[k]) == xn[k]; k++) ;
            if (k == 4) { l = decode181(src + 4, l - 4, lab, 256); src = lab; if (l < 0) { SetLastError(ERROR_INVALID_NAME); return 0; } }
        }
        if (cap) { if (at + l > cap) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return 0; } memcpy(out + at, src, (size_t)l * sizeof(WCHAR)); }
        at += l;
        if (i < n) { if (cap) { if (at + 1 > cap) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return 0; } out[at] = '.'; } at++; }
        else break;
    }
    if (term) { if (cap) { if (at + 1 > cap) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return 0; } out[at] = 0; } at++; }
    return at;
}
REXAPI int WINAPI rex_IdnToAscii(DWORD fl, LPCWSTR in, int n, LPWSTR out, int cap) { return idn181(fl, in, n, out, cap, 0); }
REXAPI int WINAPI rex_IdnToUnicode(DWORD fl, LPCWSTR in, int n, LPWSTR out, int cap) { return idn181(fl, in, n, out, cap, 1); }
REXAPI int WINAPI rex_IdnToNameprepUnicode(DWORD fl, LPCWSTR in, int n, LPWSTR out, int cap) { return idn181(fl, in, n, out, cap, 2); }

/* ---- IPv6 addresses --------------------------------------------------------- */
static int fmt6_181(const BYTE *a, char *o)
{
    int i, best = -1, bl = 1, n = 0, v4, end;
    WORD w[8];
    for (i = 0; i < 8; i++) w[i] = (WORD)((a[2 * i] << 8) | a[2 * i + 1]);
    /* ::ffff:1.2.3.4 and ::1.2.3.4 */
    v4 = !w[0] && !w[1] && !w[2] && !w[3] && !w[4] && (w[5] == 0xFFFF || (!w[5] && w[6]));
    end = v4 ? 6 : 8;
    for (i = 0; i < end; i++) { int k = i; while (k < end && !w[k]) k++; if (k - i > bl) { best = i; bl = k - i; } if (k > i) i = k; }
    for (i = 0; i < end; i++) {
        if (i == best) { o[n++] = ':'; if (i == 0) o[n++] = ':'; i += bl - 1; if (i + 1 >= end && best) ; continue; }
        n += wsprintfA(o + n, "%x", w[i]);
        if (i + 1 < 8) o[n++] = ':';
    }
    if (v4) n += wsprintfA(o + n, "%u.%u.%u.%u", a[12], a[13], a[14], a[15]);
    else if (best >= 0 && best + bl == 8 && n >= 2 && o[n - 1] == ':' && o[n - 2] != ':') o[n++] = ':';
    o[n] = 0;
    return n;
}
/* text to 16 bytes; *end = the first character not taken; 0 on error */
static int parse6_181(const char *s, BYTE *a, const char **end)
{
    WORD w[8]; int n = 0, gap = -1, i;
    if (s[0] == ':' && s[1] == ':') { gap = 0; s += 2; }
    else if (s[0] == ':') return 0;
    while (n < 8) {
        DWORD v = 0; int d = 0; const char *st = s;
        while (d < 5) {
            char c = *s;
            if (c >= '0' && c <= '9') v = v * 16 + (DWORD)(c - '0'); else if ((c | 32) >= 'a' && (c | 32) <= 'f') v = v * 16 + (DWORD)((c | 32) - 'a' + 10); else break;
            s++; d++;
        }
        if (!d) break;
        if (*s == '.' && n <= 6) {                       /* an IPv4 tail */
            int b[4], k;
            for (s = st, k = 0; k < 4; k++) {
                int x = 0, q = 0;
                while (*s >= '0' && *s <= '9' && q < 4) { x = x * 10 + (*s++ - '0'); q++; }
                if (!q || x > 255 || (k < 3 && *s++ != '.')) return 0;
                b[k] = x;
            }
            w[n++] = (WORD)((b[0] << 8) | b[1]); w[n++] = (WORD)((b[2] << 8) | b[3]);
            break;
        }
        if (d > 4) return 0;
        w[n++] = (WORD)v;
        if (*s != ':' || n == 8) break;
        if (s[1] == ':') { if (gap >= 0) return 0; gap = n; s += 2; if (!((*s >= '0' && *s <= '9') || ((*s | 32) >= 'a' && (*s | 32) <= 'f'))) break; }
        else s++;
    }
    if (gap < 0 ? n != 8 : n > 7) return 0;
    memset(a, 0, 16);
    for (i = 0; i < n; i++) {
        int at = gap >= 0 && i >= gap ? 8 - (n - i) : i;
        a[2 * at] = (BYTE)(w[i] >> 8); a[2 * at + 1] = (BYTE)w[i];
    }
    *end = s;
    return 1;
}
static WORD swap181(WORD v) { return (WORD)((v << 8) | (v >> 8)); }
REXAPI LONG WINAPI rex_RtlIpv6AddressToStringExA(const BYTE *a, ULONG scope, WORD port, LPSTR s, PULONG len)
{
    char t[100]; int n = 0;
    if (!a || !len || (*len && !s)) return (LONG)ST_PARAM;
    if (port) t[n++] = '[';
    n += fmt6_181(a, t + n);
    if (scope) n += wsprintfA(t + n, "%%%lu", scope);
    if (port) n += wsprintfA(t + n, "]:%u", swap181(port));
    if ((ULONG)n + 1 > *len) { *len = (ULONG)n + 1; return (LONG)ST_PARAM; }
    memcpy(s, t, (size_t)n + 1); *len = (ULONG)n + 1;
    return ST_OK;
}
REXAPI LONG WINAPI rex_RtlIpv6AddressToStringExW(const BYTE *a, ULONG scope, WORD port, LPWSTR s, PULONG len)
{
    char t[100]; ULONG n = sizeof t, i; LONG r;
    if (!len || (*len && !s)) return (LONG)ST_PARAM;
    r = rex_RtlIpv6AddressToStringExA(a, scope, port, t, &n);
    if (r) return r;
    if (n > *len) { *len = n; return (LONG)ST_PARAM; }
    for (i = 0; i < n; i++) s[i] = (BYTE)t[i];
    *len = n;
    return ST_OK;
}
REXAPI LPSTR WINAPI rex_RtlIpv6AddressToStringA(const BYTE *a, LPSTR s) { return s + fmt6_181(a, s); }
REXAPI LPWSTR WINAPI rex_RtlIpv6AddressToStringW(const BYTE *a, LPWSTR s)
{
    char t[80]; int n = fmt6_181(a, t), i;
    for (i = 0; i <= n; i++) s[i] = (BYTE)t[i];
    return s + n;
}
REXAPI LONG WINAPI rex_RtlIpv6StringToAddressA(LPCSTR s, LPCSTR *end, BYTE *a)
{
    const char *e = s;
    if (!s || !a) return (LONG)ST_PARAM;
    if (!parse6_181(s, a, &e)) return (LONG)ST_PARAM;
    if (end) *end = e;
    return ST_OK;
}
static int narrow181(LPCWSTR s, char *t, int cap) { int i; for (i = 0; s[i] && i < cap - 1; i++) t[i] = s[i] < 128 ? (char)s[i] : '?'; t[i] = 0; return i; }
REXAPI LONG WINAPI rex_RtlIpv6StringToAddressW(LPCWSTR s, LPCWSTR *end, BYTE *a)
{
    char t[100]; const char *e = t;
    if (!s || !a) return (LONG)ST_PARAM;
    narrow181(s, t, sizeof t);
    if (!parse6_181(t, a, &e)) return (LONG)ST_PARAM;
    if (end) *end = s + (e - t);
    return ST_OK;
}
/* "address", "address%scope", "[address%scope]:port" */
REXAPI LONG WINAPI rex_RtlIpv6StringToAddressExA(LPCSTR s, BYTE *a, PULONG scope, PWORD port)
{
    const char *e; ULONG sc = 0, p = 0; int br;
    if (!s || !a || !scope || !port) return (LONG)ST_PARAM;
    br = s[0] == '[';
    if (!parse6_181(s + br, a, &e)) return (LONG)ST_PARAM;
    if (*e == '%') { e++; if (*e < '0' || *e > '9') return (LONG)ST_PARAM; while (*e >= '0' && *e <= '9') sc = sc * 10 + (ULONG)(*e++ - '0'); }
    if (br) {
        if (*e++ != ']') return (LONG)ST_PARAM;
        if (*e == ':') { e++; while (*e >= '0' && *e <= '9' && p < 65536) p = p * 10 + (ULONG)(*e++ - '0'); if (p > 65535) return (LONG)ST_PARAM; }
    }
    if (*e) return (LONG)ST_PARAM;
    *scope = sc; *port = swap181((WORD)p);
    return ST_OK;
}
REXAPI LONG WINAPI rex_RtlIpv6StringToAddressExW(LPCWSTR s, BYTE *a, PULONG scope, PWORD port)
{
    char t[120];
    if (!s) return (LONG)ST_PARAM;
    narrow181(s, t, sizeof t);
    return rex_RtlIpv6StringToAddressExA(t, a, scope, port);
}
int WINAPI rex_inet_pton(int af, const char *src, void *dst);          /* shimapi9.c */
const char *WINAPI rex_inet_ntop(int af, const void *src, char *dst, size_t n);
REXAPI int WINAPI rex_InetPtonW(int af, LPCWSTR s, PVOID a)
{
    char t[100]; const char *e;
    if (!s || !a) return -1;
    narrow181(s, t, sizeof t);
    if (af == 23) return parse6_181(t, (BYTE *)a, &e) && !*e;
    return rex_inet_pton(af, t, a);
}
REXAPI LPCWSTR WINAPI rex_InetNtopW(int af, const void *a, LPWSTR s, size_t n)
{
    char t[80]; int l, i;
    if (af == 23) l = fmt6_181((const BYTE *)a, t);
    else { if (!rex_inet_ntop(af, a, t, sizeof t)) return NULL; l = lstrlenA(t); }
    if ((size_t)l + 1 > n) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    for (i = 0; i <= l; i++) s[i] = (BYTE)t[i];
    return s;
}

/* "{xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx}" in a UNICODE_STRING */
typedef struct { WORD len, max; LPCWSTR s; } US181;
REXAPI LONG WINAPI rex_RtlGUIDFromString(const US181 *u, GUID *g)
{
    static const BYTE at[16] = { 1, 3, 5, 7, 10, 12, 15, 17, 20, 22, 25, 27, 29, 31, 33, 35 };
    BYTE b[16]; int i, k;
    if (!u || !g || !u->s || u->len < 38 * 2 || u->s[0] != '{' || u->s[37] != '}' || u->s[9] != '-' || u->s[14] != '-' || u->s[19] != '-' || u->s[24] != '-') return (LONG)ST_PARAM;
    for (i = 0; i < 16; i++) {
        int v = 0;
        for (k = 0; k < 2; k++) {
            WCHAR c = u->s[at[i] + k];
            if (c >= '0' && c <= '9') v = v * 16 + c - '0'; else if ((c | 32) >= 'a' && (c | 32) <= 'f') v = v * 16 + (c | 32) - 'a' + 10; else return (LONG)ST_PARAM;
        }
        b[i] = (BYTE)v;
    }
    g->Data1 = ((DWORD)b[0] << 24) | ((DWORD)b[1] << 16) | ((DWORD)b[2] << 8) | b[3];
    g->Data2 = (WORD)((b[4] << 8) | b[5]); g->Data3 = (WORD)((b[6] << 8) | b[7]);
    memcpy(g->Data4, b + 8, 8);
    return ST_OK;
}

/* ---- the certificates in a program file (attribute certificate table) ------------ */
typedef struct { DWORD len; WORD rev, type; BYTE data[1]; } WC181;       /* WIN_CERTIFICATE */
static BOOL rd181(HANDLE h, DWORD at, void *b, DWORD n) { DWORD g; return SetFilePointer(h, (LONG)at, NULL, FILE_BEGIN) == at && ReadFile(h, b, n, &g, NULL) && g == n; }
static BOOL wr181(HANDLE h, DWORD at, const void *b, DWORD n) { DWORD g; return SetFilePointer(h, (LONG)at, NULL, FILE_BEGIN) == at && WriteFile(h, b, n, &g, NULL) && g == n; }
/* where the file keeps the directory entry (file offset), and the entry */
static BOOL dir181(HANDLE h, DWORD *entry, DWORD *va, DWORD *size)
{
    BYTE dos[64], nt[24 + 112]; DWORD pe, o, v[2];
    if (!rd181(h, 0, dos, sizeof dos) || dos[0] != 'M' || dos[1] != 'Z') { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    pe = *(DWORD *)(dos + 60);
    if (!rd181(h, pe, nt, sizeof nt) || *(DWORD *)nt != 0x00004550) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    o = pe + 24 + (*(WORD *)(nt + 24) == 0x20B ? 112 : 96) + 4 * 8;       /* IMAGE_DIRECTORY_ENTRY_SECURITY */
    if (!rd181(h, o, v, 8)) return FALSE;
    *entry = o; *va = v[0]; *size = v[1];
    return TRUE;
}
static BOOL find181(HANDLE h, DWORD idx, DWORD *at, WC181 *w)
{
    DWORD e, va, sz, p;
    if (!dir181(h, &e, &va, &sz)) return FALSE;
    for (p = 0; va && p + 8 <= sz; p += (w->len + 7) & ~7UL) {
        if (!rd181(h, va + p, w, 8) || w->len < 8) break;
        if (idx-- == 0) { *at = va + p; return TRUE; }
    }
    SetLastError(ERROR_INVALID_PARAMETER);
    return FALSE;
}
REXAPI BOOL WINAPI rex_ImageEnumerateCertificates(HANDLE h, WORD type, PDWORD count, PDWORD idx, DWORD nidx)
{
    DWORD e, va, sz, p, i = 0, n = 0; WC181 w;
    if (!count) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    *count = 0;
    if (!dir181(h, &e, &va, &sz)) return FALSE;
    for (p = 0; va && p + 8 <= sz; p += (w.len + 7) & ~7UL, i++) {
        if (!rd181(h, va + p, &w, 8) || w.len < 8) break;
        if (type == 0xFF || w.type == type) { if (idx && n < nidx) idx[n] = i; n++; }
    }
    *count = n;
    return TRUE;
}
REXAPI BOOL WINAPI rex_ImageGetCertificateHeader(HANDLE h, DWORD idx, WC181 *c)
{
    DWORD at; WC181 w;
    if (!c) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (!find181(h, idx, &at, &w)) return FALSE;
    c->len = w.len; c->rev = w.rev; c->type = w.type;
    return TRUE;
}
REXAPI BOOL WINAPI rex_ImageGetCertificateData(HANDLE h, DWORD idx, WC181 *c, PDWORD len)
{
    DWORD at; WC181 w;
    if (!len) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (!find181(h, idx, &at, &w)) return FALSE;
    if (*len < w.len) { *len = w.len; SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    if (!c) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (!rd181(h, at, c, w.len)) return FALSE;
    *len = w.len;
    return TRUE;
}
REXAPI BOOL WINAPI rex_ImageAddCertificate(HANDLE h, const WC181 *c, PDWORD idx)
{
    DWORD e, va, sz, v[2], n, z = 0, i = 0, p; WC181 w; char zero[8];
    if (!c || c->len < 8) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (!dir181(h, &e, &va, &sz)) return FALSE;
    memset(zero, 0, sizeof zero);
    if (!va) { va = (GetFileSize(h, NULL) + 7) & ~7UL; sz = 0; }
    else for (p = 0; p + 8 <= sz && rd181(h, va + p, &w, 8) && w.len >= 8; p += (w.len + 7) & ~7UL) i++;
    n = (c->len + 7) & ~7UL;
    if (GetFileSize(h, NULL) < va + sz && !wr181(h, GetFileSize(h, NULL), zero, va + sz - GetFileSize(h, NULL))) return FALSE;
    if (!wr181(h, va + sz, c, c->len)) return FALSE;
    if (n > c->len && !wr181(h, va + sz + c->len, zero, n - c->len)) return FALSE;
    v[0] = va; v[1] = sz + n;
    (void)z;
    if (!wr181(h, e, v, 8)) return FALSE;
    if (idx) *idx = i;
    return TRUE;
}
REXAPI BOOL WINAPI rex_ImageRemoveCertificate(HANDLE h, DWORD idx)
{
    DWORD at, e, va, sz, n, rest, v[2]; WC181 w; char *b;
    if (!find181(h, idx, &at, &w) || !dir181(h, &e, &va, &sz)) return FALSE;
    n = (w.len + 7) & ~7UL; rest = va + sz - (at + n);
    if (rest) {
        b = (char *)HeapAlloc(GetProcessHeap(), 0, rest);
        if (!b) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
        if (!rd181(h, at + n, b, rest) || !wr181(h, at, b, rest)) { HeapFree(GetProcessHeap(), 0, b); return FALSE; }
        HeapFree(GetProcessHeap(), 0, b);
    }
    v[1] = sz - n; v[0] = v[1] ? va : 0;
    if (SetFilePointer(h, (LONG)(va + v[1]), NULL, FILE_BEGIN) != va + v[1] || !SetEndOfFile(h)) return FALSE;
    return wr181(h, e, v, 8);
}

/* ---- one character ------------------------------------------------------- */
REXAPI BOOL WINAPI rex_ChrCmpIW(WCHAR a, WCHAR b)      /* SHLWAPI: 0 when they are the same letter */
{
    return a != b && CompareStringW(GetThreadLocale(), NORM_IGNORECASE, &a, 1, &b, 1) != 2;
}
REXAPI BOOL WINAPI rex_ChrCmpIA(WORD a, WORD b)        /* a double-byte character has its first byte in the low half */
{
    WCHAR w[2][2]; char c[2][2]; int k, n[2];
    if (a == b) return FALSE;
    c[0][0] = (char)a; c[0][1] = (char)(a >> 8); c[1][0] = (char)b; c[1][1] = (char)(b >> 8);
    for (k = 0; k < 2; k++) {
        n[k] = MultiByteToWideChar(CP_ACP, 0, c[k], c[k][1] ? 2 : 1, w[k], 2);
        if (n[k] != 1) return TRUE;
    }
    return rex_ChrCmpIW(w[0][0], w[1][0]);
}
REXAPI WCHAR WINAPI rex_RtlDowncaseUnicodeChar(WCHAR c)
{
    WCHAR w = c;
    if (c < 128) return (WCHAR)(c >= 'A' && c <= 'Z' ? c + 32 : c);
    if (CharLowerBuffW(&w, 1) == 1) return w;                           /* Windows 9x has the name only */
    return (WCHAR)(c >= 0xC0 && c <= 0xDE && c != 0xD7 ? c + 32 : c);
}
