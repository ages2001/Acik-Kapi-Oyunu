/*
 * shimapi39.c - RetroExtender shim: data protection (CryptProtectData,
 *               CryptUnprotectData, CryptProtectMemory, CryptUnprotectMemory)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * DPAPI is Windows 2000.  Chromium keeps its cookie and password key with
 * it ("Failed to encrypt: This function is only valid in Windows NT mode"
 * on NT 3.1).  Where CRYPT32 lacks the functions REXSHIM protects the data
 * itself:
 *
 *   key       32 random bytes kept per user in REXDPAPI.KEY at the root of
 *             REXSHIM's per-user folders (%USERPROFILE% or <Windows
 *             drive>\REXDATA), or for CRYPTPROTECT_LOCAL_MACHINE in the
 *             Windows folder, made on first use (RtlGenRandom);
 *   blob      "RXDP", version, flags, a 16-byte random nonce, the description
 *             (UTF-16), the data encrypted with HMAC-SHA256 in counter mode,
 *             and an HMAC-SHA256 tag over all of it (encrypt-then-MAC); the
 *             encryption and MAC keys are derived from the key, the scope
 *             and the optional entropy, so a wrong entropy or a changed
 *             blob fails with ERROR_INVALID_DATA, as DPAPI does.
 *
 * What this protects against: the blob is useless on another machine, to
 * another user's key file and with other entropy.  The key file itself is
 * only as private as the user's folder - real DPAPI derives its key from
 * the logon password, which these systems never hand to a program.
 *
 * CryptProtectMemory / CryptUnprotectMemory (Vista): blocks of
 * CRYPTPROTECTMEMORY_BLOCK_SIZE (16) bytes, in place, with a key made for
 * the process (SAME_PROCESS) or kept with the per-user / machine key
 * (CROSS_PROCESS / SAME_LOGON).
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#include "rexhash.h"

#define REXAPI

int rexsh_folder_fallback(int csidl, int create, char *out);   /* shimapi10.c */
BOOL rexsh_soft_random(BYTE *buf, ULONG n);                     /* shimapi9.c */
REXAPI BOOLEAN WINAPI rex_SystemFunction036(PVOID buf, ULONG len);   /* shimapi4.c */

typedef struct { DWORD cb; BYTE *pb; } RX_BLOB;

static FARPROC host39(const char *fn)
{
    HMODULE m = GetModuleHandleA("CRYPT32.DLL"), self = GetModuleHandleA("REXSHIM.DLL");
    FARPROC f; MEMORY_BASIC_INFORMATION mi; DWORD e = GetLastError();
    if (!m) m = LoadLibraryA("CRYPT32.DLL");
    f = m ? GetProcAddress(m, fn) : NULL;
    if (!f && strstr(fn, "Memory")) {             /* Crypt(Un)ProtectMemory live in CRYPT32 and ADVAPI32 (SystemFunction040/041) */
        HMODULE a = GetModuleHandleA("ADVAPI32.DLL");
        f = a ? GetProcAddress(a, fn[5] == 'P' ? "SystemFunction040" : "SystemFunction041") : NULL;
    }
    SetLastError(e);
    if (f && self && VirtualQuery((LPCVOID)f, &mi, sizeof mi) && mi.AllocationBase == (PVOID)self) return NULL;
    return f;
}

/* ---- HMAC-SHA256 -------------------------------------------------------- */
static void hmac39(const BYTE *key, int klen, const BYTE *a, int alen, const BYTE *b, int blen, BYTE *out)
{
    BYTE k[64], pad[64], inner[32]; RXH_CTX c; int i;
    memset(k, 0, 64);
    if (klen > 64) { rxh_init(&c, RXH_SHA256); rxh_update(&c, key, (unsigned long)klen); rxh_final(&c, k); }
    else memcpy(k, key, klen);
    for (i = 0; i < 64; i++) pad[i] = (BYTE)(k[i] ^ 0x36);
    rxh_init(&c, RXH_SHA256); rxh_update(&c, pad, 64);
    if (alen) rxh_update(&c, a, (unsigned long)alen);
    if (blen) rxh_update(&c, b, (unsigned long)blen);
    rxh_final(&c, inner);
    for (i = 0; i < 64; i++) pad[i] = (BYTE)(k[i] ^ 0x5c);
    rxh_init(&c, RXH_SHA256); rxh_update(&c, pad, 64); rxh_update(&c, inner, 32); rxh_final(&c, out);
    memset(k, 0, 64); memset(pad, 0, 64);
}
/* data XOR HMAC(key, nonce || counter) blocks */
static void ctr39(const BYTE *key, const BYTE *nonce, BYTE *d, DWORD n)
{
    BYTE in[20], ks[32]; DWORD ctr = 0, i, k;
    memcpy(in, nonce, 16);
    for (i = 0; i < n; i += 32, ctr++) {
        memcpy(in + 16, &ctr, 4);
        hmac39(key, 32, in, 20, NULL, 0, ks);
        for (k = 0; k < 32 && i + k < n; k++) d[i + k] ^= ks[k];
    }
    memset(ks, 0, sizeof ks);
}
static int random39(BYTE *b, ULONG n)
{
    return rex_SystemFunction036(b, n) ? 1 : (rexsh_soft_random(b, n) ? 1 : 0);
}

/* ---- the key file -------------------------------------------------------- */
static int keyfile39(int machine, BYTE *key)
{
    char path[MAX_PATH + 16]; HANDLE h; DWORD got = 0, n;
    if (machine) { if (!GetWindowsDirectoryA(path, MAX_PATH)) return 0; }
    else {
        n = GetEnvironmentVariableA("USERPROFILE", path, MAX_PATH);
        if (!n || n >= MAX_PATH) { if (!rexsh_folder_fallback(0x28, 1, path)) return 0; }
    }
    lstrcatA(path, "\\REXDPAPI.KEY");
    h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h != INVALID_HANDLE_VALUE) {
        BOOL ok = ReadFile(h, key, 32, &got, NULL);
        CloseHandle(h);
        if (ok && got == 32) return 1;
    }
    if (!random39(key, 32)) return 0;
    h = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_HIDDEN, NULL);
    if (h == INVALID_HANDLE_VALUE) {                    /* made by someone else meanwhile: theirs */
        h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
        if (h == INVALID_HANDLE_VALUE) return 0;
        got = 0; ReadFile(h, key, 32, &got, NULL); CloseHandle(h);
        return got == 32;
    }
    WriteFile(h, key, 32, &got, NULL);
    CloseHandle(h);
    return got == 32;
}
/* the encryption and MAC keys for a scope and an entropy */
static int keys39(DWORD flags, const RX_BLOB *ent, BYTE *ek, BYTE *mk)
{
    BYTE master[32], ctx[8];
    if (!keyfile39((flags & 4) != 0, master)) return 0;      /* CRYPTPROTECT_LOCAL_MACHINE */
    memcpy(ctx, "RXenc", 5); ctx[5] = (BYTE)((flags & 4) != 0); ctx[6] = ctx[7] = 0;
    hmac39(master, 32, ctx, 8, ent && ent->cb ? ent->pb : NULL, ent ? (int)ent->cb : 0, ek);
    memcpy(ctx, "RXmac", 5);
    hmac39(master, 32, ctx, 8, ent && ent->cb ? ent->pb : NULL, ent ? (int)ent->cb : 0, mk);
    memset(master, 0, sizeof master);
    return 1;
}

REXAPI BOOL WINAPI rex_CryptProtectData(RX_BLOB *in, LPCWSTR desc, RX_BLOB *ent, PVOID res, PVOID prompt, DWORD flags, RX_BLOB *out)
{
    typedef BOOL (WINAPI *P)(RX_BLOB *, LPCWSTR, RX_BLOB *, PVOID, PVOID, DWORD, RX_BLOB *);
    P h = (P)host39("CryptProtectData");
    BYTE ek[32], mk[32], *b; DWORD dl = 0, n;
    if (h) return h(in, desc, ent, res, prompt, flags, out);
    if (!in || !out || (in->cb && !in->pb)) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    out->cb = 0; out->pb = NULL;
    if (desc) dl = (DWORD)lstrlenW(desc);
    if (!keys39(flags, ent, ek, mk)) { SetLastError(ERROR_ACCESS_DENIED); return FALSE; }
    n = 4 + 4 + 4 + 16 + 4 + dl * 2 + in->cb + 32;
    b = (BYTE *)LocalAlloc(LMEM_FIXED, n);
    if (!b) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
    memcpy(b, "RXDP", 4);
    { DWORD v = 1; memcpy(b + 4, &v, 4); }
    memcpy(b + 8, &flags, 4);
    if (!random39(b + 12, 16)) { LocalFree(b); SetLastError(ERROR_INTERNAL_ERROR); return FALSE; }
    memcpy(b + 28, &dl, 4);
    if (dl) memcpy(b + 32, desc, dl * 2);
    if (in->cb) memcpy(b + 32 + dl * 2, in->pb, in->cb);
    ctr39(ek, b + 12, b + 32 + dl * 2, in->cb);
    hmac39(mk, 32, b, (int)(n - 32), NULL, 0, b + n - 32);
    memset(ek, 0, 32); memset(mk, 0, 32);
    out->pb = b; out->cb = n;
    return TRUE;
}
REXAPI BOOL WINAPI rex_CryptUnprotectData(RX_BLOB *in, LPWSTR *desc, RX_BLOB *ent, PVOID res, PVOID prompt, DWORD flags, RX_BLOB *out)
{
    typedef BOOL (WINAPI *P)(RX_BLOB *, LPWSTR *, RX_BLOB *, PVOID, PVOID, DWORD, RX_BLOB *);
    P h = (P)host39("CryptUnprotectData");
    BYTE ek[32], mk[32], tag[32]; DWORD dl, sflags, v, len; BYTE *d; int diff = 0, i;
    if (h) return h(in, desc, ent, res, prompt, flags, out);
    if (desc) *desc = NULL;
    if (!in || !out || !in->pb) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    out->cb = 0; out->pb = NULL;
    if (in->cb < 64 || memcmp(in->pb, "RXDP", 4)) { SetLastError(ERROR_INVALID_DATA); return FALSE; }
    memcpy(&v, in->pb + 4, 4); memcpy(&sflags, in->pb + 8, 4); memcpy(&dl, in->pb + 28, 4);
    if (v != 1 || dl > (in->cb - 64) / 2) { SetLastError(ERROR_INVALID_DATA); return FALSE; }
    len = in->cb - 64 - dl * 2;
    if (!keys39(sflags, ent, ek, mk)) { SetLastError(ERROR_ACCESS_DENIED); return FALSE; }
    hmac39(mk, 32, in->pb, (int)(in->cb - 32), NULL, 0, tag);
    for (i = 0; i < 32; i++) diff |= tag[i] ^ in->pb[in->cb - 32 + i];
    if (diff) { memset(ek, 0, 32); memset(mk, 0, 32); SetLastError(ERROR_INVALID_DATA); return FALSE; }
    d = (BYTE *)LocalAlloc(LMEM_FIXED, len ? len : 1);
    if (!d) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
    memcpy(d, in->pb + 32 + dl * 2, len);
    ctr39(ek, in->pb + 12, d, len);
    memset(ek, 0, 32); memset(mk, 0, 32);
    if (desc) {
        *desc = (LPWSTR)LocalAlloc(LMEM_FIXED, (dl + 1) * sizeof(WCHAR));
        if (*desc) { memcpy(*desc, in->pb + 32, dl * 2); (*desc)[dl] = 0; }
    }
    out->pb = d; out->cb = len;
    return TRUE;
}

/* ---- memory ---------------------------------------------------------------- */
static BYTE g_memkey[32]; static LONG volatile g_memkey_st;
static CRITICAL_SECTION g_memcs;
static int memkey39(DWORD fl, BYTE *key)
{
    if (fl == 0) {                                      /* CRYPTPROTECTMEMORY_SAME_PROCESS */
        rexl_cs_once(&g_memkey_st, &g_memcs);
        EnterCriticalSection(&g_memcs);
        {
            static int made;
            if (!made) made = random39(g_memkey, 32);
            memcpy(key, g_memkey, 32);
            LeaveCriticalSection(&g_memcs);
            return made;
        }
    }
    if (fl == 1 || fl == 2) {                           /* CROSS_PROCESS (machine), SAME_LOGON (user) */
        BYTE ek[32], mk[32]; RX_BLOB e; BYTE tag[4] = { 'M', 'E', 'M', 0 };
        e.cb = 4; e.pb = tag;
        if (!keys39(fl == 1 ? 4 : 0, &e, ek, mk)) return 0;
        memcpy(key, ek, 32);
        memset(ek, 0, 32); memset(mk, 0, 32);
        return 1;
    }
    return -1;
}
BOOL rexsh_memcrypt(PVOID p, DWORD n, DWORD fl)      /* (any length: shimapi231.c asks for blocks of 8) */
{
    BYTE key[32], nonce[16]; int r;
    r = memkey39(fl, key);
    if (r < 0) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (!r) { SetLastError(ERROR_ACCESS_DENIED); return FALSE; }
    memset(nonce, 0, 16);                               /* in place, so the same stream both ways */
    ctr39(key, nonce, (BYTE *)p, n);
    memset(key, 0, 32);
    return TRUE;
}
static BOOL mem39(PVOID p, DWORD n, DWORD fl) { if (!p || n % 16) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; } return rexsh_memcrypt(p, n, fl); }
REXAPI BOOL WINAPI rex_CryptProtectMemory(PVOID p, DWORD n, DWORD fl)
{
    typedef BOOL (WINAPI *P)(PVOID, DWORD, DWORD);
    P h = (P)host39("CryptProtectMemory");
    if (h) return h(p, n, fl);
    return mem39(p, n, fl);
}
REXAPI BOOL WINAPI rex_CryptUnprotectMemory(PVOID p, DWORD n, DWORD fl)
{
    typedef BOOL (WINAPI *P)(PVOID, DWORD, DWORD);
    P h = (P)host39("CryptUnprotectMemory");
    if (h) return h(p, n, fl);
    return mem39(p, n, fl);
}
