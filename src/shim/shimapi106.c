/*
 * RetroExtender - REXSHIM: what Windows Installer engines need on old
 * systems: MD5 (ADVAPI32's MD5Init / MD5Update / MD5Final), IMAGEHLP's
 * BindImage, MSPATCHA's ApplyPatchToFile, SXS's CreateAssemblyCache and
 * LZ32's LZClose.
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
 * Measured on NT 3.1: ReactOS's MSI.DLL (Wine's Windows Installer, which
 * RetroExtender gives systems without one) did not load - ADVAPI32 there
 * has no MD5 functions (the installer checks file hashes with them).
 * MD5 here is RFC 1321.  BindImage only binds imports in advance: an
 * unbound image loads as well, so it succeeds without changing the file.
 * Delta patches (.msp with patch files) and side-by-side assemblies do not
 * exist on those systems: ApplyPatchToFile and CreateAssemblyCache say so.
 *
 * Measured next: ReactOS's MSI.DLL delay-loads APPHELP.DLL (Vista's
 * application compatibility database) before it opens a package, and the
 * process ended with exception c06d007e (delay-load module not found).
 * Systems before XP have no compatibility database: ApphelpCheckRunAppEx
 * answers "run it, nothing found", which is what Windows itself answers
 * for a program its database does not list.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"

#define REXAPI

typedef struct { ULONG i[2]; ULONG buf[4]; unsigned char in[64]; unsigned char digest[16]; } MD5_CTX106;

static FARPROC host106(const char *dll, const char *fn)
{
    HMODULE m = GetModuleHandleA(dll), self = GetModuleHandleA("REXSHIM.DLL");
    FARPROC f; MEMORY_BASIC_INFORMATION mi;
    if (!m) return NULL;
    f = GetProcAddress(m, fn);
    if (f && self && VirtualQuery((LPCVOID)f, &mi, sizeof mi) && mi.AllocationBase == (PVOID)self) return NULL;
    return f;
}

/* The system's own DLL, loaded if need be; a name REXCORE gives to REXSHIM
 * (none on this system) yields nothing rather than these same functions. */
static FARPROC load106(const char *dll, const char *fn)
{
    if (!GetModuleHandleA(dll) && !rexsh_host_lib(dll)) return NULL;
    return host106(dll, fn);
}

#define F1(x, y, z) (z ^ (x & (y ^ z)))
#define F2(x, y, z) F1(z, x, y)
#define F3(x, y, z) (x ^ y ^ z)
#define F4(x, y, z) (y ^ (x | ~z))
#define STEP(f, w, x, y, z, d, s) (w += f(x, y, z) + d, w = (w << s | w >> (32 - s)) + x)

static void transform106(ULONG buf[4], const ULONG in[16])
{
    ULONG a = buf[0], b = buf[1], c = buf[2], d = buf[3];
    STEP(F1, a, b, c, d, in[0] + 0xd76aa478UL, 7);   STEP(F1, d, a, b, c, in[1] + 0xe8c7b756UL, 12);
    STEP(F1, c, d, a, b, in[2] + 0x242070dbUL, 17);  STEP(F1, b, c, d, a, in[3] + 0xc1bdceeeUL, 22);
    STEP(F1, a, b, c, d, in[4] + 0xf57c0fafUL, 7);   STEP(F1, d, a, b, c, in[5] + 0x4787c62aUL, 12);
    STEP(F1, c, d, a, b, in[6] + 0xa8304613UL, 17);  STEP(F1, b, c, d, a, in[7] + 0xfd469501UL, 22);
    STEP(F1, a, b, c, d, in[8] + 0x698098d8UL, 7);   STEP(F1, d, a, b, c, in[9] + 0x8b44f7afUL, 12);
    STEP(F1, c, d, a, b, in[10] + 0xffff5bb1UL, 17); STEP(F1, b, c, d, a, in[11] + 0x895cd7beUL, 22);
    STEP(F1, a, b, c, d, in[12] + 0x6b901122UL, 7);  STEP(F1, d, a, b, c, in[13] + 0xfd987193UL, 12);
    STEP(F1, c, d, a, b, in[14] + 0xa679438eUL, 17); STEP(F1, b, c, d, a, in[15] + 0x49b40821UL, 22);
    STEP(F2, a, b, c, d, in[1] + 0xf61e2562UL, 5);   STEP(F2, d, a, b, c, in[6] + 0xc040b340UL, 9);
    STEP(F2, c, d, a, b, in[11] + 0x265e5a51UL, 14); STEP(F2, b, c, d, a, in[0] + 0xe9b6c7aaUL, 20);
    STEP(F2, a, b, c, d, in[5] + 0xd62f105dUL, 5);   STEP(F2, d, a, b, c, in[10] + 0x02441453UL, 9);
    STEP(F2, c, d, a, b, in[15] + 0xd8a1e681UL, 14); STEP(F2, b, c, d, a, in[4] + 0xe7d3fbc8UL, 20);
    STEP(F2, a, b, c, d, in[9] + 0x21e1cde6UL, 5);   STEP(F2, d, a, b, c, in[14] + 0xc33707d6UL, 9);
    STEP(F2, c, d, a, b, in[3] + 0xf4d50d87UL, 14);  STEP(F2, b, c, d, a, in[8] + 0x455a14edUL, 20);
    STEP(F2, a, b, c, d, in[13] + 0xa9e3e905UL, 5);  STEP(F2, d, a, b, c, in[2] + 0xfcefa3f8UL, 9);
    STEP(F2, c, d, a, b, in[7] + 0x676f02d9UL, 14);  STEP(F2, b, c, d, a, in[12] + 0x8d2a4c8aUL, 20);
    STEP(F3, a, b, c, d, in[5] + 0xfffa3942UL, 4);   STEP(F3, d, a, b, c, in[8] + 0x8771f681UL, 11);
    STEP(F3, c, d, a, b, in[11] + 0x6d9d6122UL, 16); STEP(F3, b, c, d, a, in[14] + 0xfde5380cUL, 23);
    STEP(F3, a, b, c, d, in[1] + 0xa4beea44UL, 4);   STEP(F3, d, a, b, c, in[4] + 0x4bdecfa9UL, 11);
    STEP(F3, c, d, a, b, in[7] + 0xf6bb4b60UL, 16);  STEP(F3, b, c, d, a, in[10] + 0xbebfbc70UL, 23);
    STEP(F3, a, b, c, d, in[13] + 0x289b7ec6UL, 4);  STEP(F3, d, a, b, c, in[0] + 0xeaa127faUL, 11);
    STEP(F3, c, d, a, b, in[3] + 0xd4ef3085UL, 16);  STEP(F3, b, c, d, a, in[6] + 0x04881d05UL, 23);
    STEP(F3, a, b, c, d, in[9] + 0xd9d4d039UL, 4);   STEP(F3, d, a, b, c, in[12] + 0xe6db99e5UL, 11);
    STEP(F3, c, d, a, b, in[15] + 0x1fa27cf8UL, 16); STEP(F3, b, c, d, a, in[2] + 0xc4ac5665UL, 23);
    STEP(F4, a, b, c, d, in[0] + 0xf4292244UL, 6);   STEP(F4, d, a, b, c, in[7] + 0x432aff97UL, 10);
    STEP(F4, c, d, a, b, in[14] + 0xab9423a7UL, 15); STEP(F4, b, c, d, a, in[5] + 0xfc93a039UL, 21);
    STEP(F4, a, b, c, d, in[12] + 0x655b59c3UL, 6);  STEP(F4, d, a, b, c, in[3] + 0x8f0ccc92UL, 10);
    STEP(F4, c, d, a, b, in[10] + 0xffeff47dUL, 15); STEP(F4, b, c, d, a, in[1] + 0x85845dd1UL, 21);
    STEP(F4, a, b, c, d, in[8] + 0x6fa87e4fUL, 6);   STEP(F4, d, a, b, c, in[15] + 0xfe2ce6e0UL, 10);
    STEP(F4, c, d, a, b, in[6] + 0xa3014314UL, 15);  STEP(F4, b, c, d, a, in[13] + 0x4e0811a1UL, 21);
    STEP(F4, a, b, c, d, in[4] + 0xf7537e82UL, 6);   STEP(F4, d, a, b, c, in[11] + 0xbd3af235UL, 10);
    STEP(F4, c, d, a, b, in[2] + 0x2ad7d2bbUL, 15);  STEP(F4, b, c, d, a, in[9] + 0xeb86d391UL, 21);
    buf[0] += a; buf[1] += b; buf[2] += c; buf[3] += d;
}
static void words106(ULONG out[16], const unsigned char *in)
{
    int k;
    for (k = 0; k < 16; k++) out[k] = (ULONG)in[4 * k] | ((ULONG)in[4 * k + 1] << 8) | ((ULONG)in[4 * k + 2] << 16) | ((ULONG)in[4 * k + 3] << 24);
}

REXAPI VOID WINAPI rex_MD5Init(MD5_CTX106 *c)
{
    typedef VOID (WINAPI *P)(MD5_CTX106 *);
    P h = (P)host106("ADVAPI32.DLL", "MD5Init");
    if (h) { h(c); return; }
    c->buf[0] = 0x67452301UL; c->buf[1] = 0xefcdab89UL; c->buf[2] = 0x98badcfeUL; c->buf[3] = 0x10325476UL;
    c->i[0] = c->i[1] = 0;
}
REXAPI VOID WINAPI rex_MD5Update(MD5_CTX106 *c, const unsigned char *p, unsigned int n)
{
    typedef VOID (WINAPI *P)(MD5_CTX106 *, const unsigned char *, unsigned int);
    P h = (P)host106("ADVAPI32.DLL", "MD5Update");
    ULONG t, w[16];
    if (h) { h(c, p, n); return; }
    t = c->i[0];
    if ((c->i[0] = t + ((ULONG)n << 3)) < t) c->i[1]++;
    c->i[1] += n >> 29;
    t = (t >> 3) & 0x3f;
    if (t) {
        unsigned char *q = c->in + t;
        t = 64 - t;
        if (n < t) { memcpy(q, p, n); return; }
        memcpy(q, p, t);
        words106(w, c->in); transform106(c->buf, w);
        p += t; n -= t;
    }
    while (n >= 64) {
        memcpy(c->in, p, 64);
        words106(w, c->in); transform106(c->buf, w);
        p += 64; n -= 64;
    }
    memcpy(c->in, p, n);
}
REXAPI VOID WINAPI rex_MD5Final(MD5_CTX106 *c)
{
    typedef VOID (WINAPI *P)(MD5_CTX106 *);
    P h = (P)host106("ADVAPI32.DLL", "MD5Final");
    unsigned int count; unsigned char *p; ULONG w[16]; int k;
    if (h) { h(c); return; }
    count = (c->i[0] >> 3) & 0x3F;
    p = c->in + count;
    *p++ = 0x80;
    count = 64 - 1 - count;
    if (count < 8) {
        memset(p, 0, count);
        words106(w, c->in); transform106(c->buf, w);
        memset(c->in, 0, 56);
    } else memset(p, 0, count - 8);
    words106(w, c->in);
    w[14] = c->i[0]; w[15] = c->i[1];
    transform106(c->buf, w);
    for (k = 0; k < 4; k++) {
        c->digest[4 * k] = (unsigned char)c->buf[k]; c->digest[4 * k + 1] = (unsigned char)(c->buf[k] >> 8);
        c->digest[4 * k + 2] = (unsigned char)(c->buf[k] >> 16); c->digest[4 * k + 3] = (unsigned char)(c->buf[k] >> 24);
    }
}

REXAPI BOOL WINAPI rex_BindImage(PCSTR image, PCSTR dll, PCSTR sym)
{
    typedef BOOL (WINAPI *P)(PCSTR, PCSTR, PCSTR);
    P h = (P)load106("IMAGEHLP.DLL", "BindImage");
    if (h) return h(image, dll, sym);
    (void)dll; (void)sym;
    return image && GetFileAttributesA(image) != 0xFFFFFFFFUL;   /* loads unbound as well */
}

REXAPI BOOL WINAPI rex_ApplyPatchToFileW(LPCWSTR patch, LPCWSTR old, LPCWSTR nw, ULONG fl)
{
    typedef BOOL (WINAPI *P)(LPCWSTR, LPCWSTR, LPCWSTR, ULONG);
    P h = (P)load106("MSPATCHA.DLL", "ApplyPatchToFileW");
    if (h) return h(patch, old, nw, fl);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}
REXAPI BOOL WINAPI rex_ApplyPatchToFileA(LPCSTR patch, LPCSTR old, LPCSTR nw, ULONG fl)
{
    typedef BOOL (WINAPI *P)(LPCSTR, LPCSTR, LPCSTR, ULONG);
    P h = (P)load106("MSPATCHA.DLL", "ApplyPatchToFileA");
    if (h) return h(patch, old, nw, fl);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

REXAPI HRESULT WINAPI rex_CreateAssemblyCache(void **cache, DWORD res)
{
    typedef HRESULT (WINAPI *P)(void **, DWORD);
    P h = (P)load106("SXS.DLL", "CreateAssemblyCache");
    if (h) return h(cache, res);
    if (cache) *cache = NULL;
    return 0x80004001L;                                 /* E_NOTIMPL: no side-by-side assemblies here */
}

void *rexsh_osf_lztake(INT h); void rexsh_osf_lzdone(void *o);                       /* shimapi460.c */
REXAPI VOID WINAPI rex_LZClose(INT f)
{
    void *o = rexsh_osf_lztake(f);
    typedef VOID (WINAPI *P)(INT);
    P h = (P)host106("KERNEL32.DLL", "LZClose");
    if (!h) h = (P)load106("LZ32.DLL", "LZClose");
    if (h) h(f); else if (f >= 0) _lclose((HFILE)f);
    if (o) rexsh_osf_lzdone(o);
}

/* APPHELP.DLL: the real one where the system has it, else "no entry" */
REXAPI BOOL WINAPI rex_ApphelpCheckRunAppEx(HANDLE fh, PVOID u1, PVOID u2, LPCWSTR app, PVOID env, USHORT type,
    PULONG reason, PVOID *qr, PULONG qrsize, PVOID *sxs, PULONG sxssize, PULONG fusion, ULONGLONG *f1, PULONG f2)
{
    typedef BOOL (WINAPI *P)(HANDLE, PVOID, PVOID, LPCWSTR, PVOID, USHORT, PULONG, PVOID *, PULONG, PVOID *, PULONG, PULONG, ULONGLONG *, PULONG);
    P h = (P)load106("APPHELP.DLL", "ApphelpCheckRunAppEx");
    if (h) return h(fh, u1, u2, app, env, type, reason, qr, qrsize, sxs, sxssize, fusion, f1, f2);
    if (reason) *reason = 0;                            /* neither APPHELP_VALID_RESULT nor _RESULT_FOUND */
    if (qr) *qr = NULL;
    if (qrsize) *qrsize = 0;
    if (sxs) *sxs = NULL;
    if (sxssize) *sxssize = 0;
    if (fusion) *fusion = 0;
    if (f1) *f1 = 0;
    if (f2) *f2 = 0;
    return TRUE;
}

REXAPI BOOL WINAPI rex_SE_DynamicShim(LPCWSTR image, PVOID hsdb, PVOID qr, LPCSTR module, LPDWORD token)
{
    typedef BOOL (WINAPI *P)(LPCWSTR, PVOID, PVOID, LPCSTR, LPDWORD);
    P h = (P)load106("APPHELP.DLL", "SE_DynamicShim");
    if (h) return h(image, hsdb, qr, module, token);
    return FALSE;                                       /* no shim engine: nothing applied */
}

REXAPI PVOID WINAPI rex_SdbInitDatabase(DWORD flags, LPCWSTR path)
{
    typedef PVOID (WINAPI *P)(DWORD, LPCWSTR);
    P h = (P)load106("APPHELP.DLL", "SdbInitDatabase");
    if (h) return h(flags, path);
    SetLastError(ERROR_FILE_NOT_FOUND);
    return NULL;                                        /* no compatibility database */
}

REXAPI VOID WINAPI rex_SdbReleaseDatabase(PVOID hsdb)
{
    typedef VOID (WINAPI *P)(PVOID);
    P h = (P)load106("APPHELP.DLL", "SdbReleaseDatabase");
    if (h) h(hsdb);
}
