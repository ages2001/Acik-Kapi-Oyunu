/*
 * shimapi160.c - RetroExtender shim, batch 160: version resources read from
 *                the file itself
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * VERSION.DLL of Windows NT 3.1 loads a file as a program image
 * (LoadLibraryEx with DONT_RESOLVE_DLL_REFERENCES) to read its version
 * resource (read in its GetFileVersionInfoSizeW).  Its loader refuses every
 * image marked for a newer Windows and every 64-bit one, so the version of
 * most of today's files "does not exist" there - measured: Office 2007's
 * setup, "Failed to retrieve version information size for file
 * OSETUPUI.DLL. ErrorCode: 193", exit code 30015.  Windows Installer
 * compares file versions the same way.
 *
 * Here the resource is found in the file: sections, resource directory,
 * type 16 (RT_VERSION), the name 1 (else the first), and of its languages the
 * one FindResource takes: the neutral one, the user's, English, else the
 * first.  (NETFX35_X86.EXE has two: a neutral one with its real version and
 * an English one of the self-extractor it is made of.  The setup of the .NET
 * Framework 3.5 SP1 compares it: "File version mismatch".)  Called by the GetFileVersionInfo
 * functions of shimapi90.c before the system's (which still reads 16-bit
 * files).
 *
 * The buffer has the layout NT 3.1's VerQueryValue works on: the resource
 * (its first word is its length) and half that length again, where the ANSI
 * form puts the strings it converts.
 */
#define REXAPI
#include <windows.h>
#include <string.h>
#include "rex.h"

typedef struct { HANDLE f, m; const BYTE *v; DWORD n; } VF160;

static WORD w16(const BYTE *p) { return (WORD)(p[0] | (p[1] << 8)); }
static DWORD w32(const BYTE *p) { return (DWORD)p[0] | ((DWORD)p[1] << 8) | ((DWORD)p[2] << 16) | ((DWORD)p[3] << 24); }

static void vf_close(VF160 *x)
{
    if (x->v) UnmapViewOfFile((LPVOID)x->v);
    if (x->m) CloseHandle(x->m);
    if (x->f != INVALID_HANDLE_VALUE) CloseHandle(x->f);
}
/* one step down a resource directory: the entry with this id (0xFFFF: the
 * first one), its offset from the start of the resource section; 0: none */
static DWORD dir_ent(const BYTE *r, DWORD rn, DWORD at, DWORD id, int *isdir)
{
    DWORD n, i, nn;
    at &= 0x7FFFFFFFUL;
    if (at + 16 > rn) return 0;
    nn = w16(r + at + 12); n = nn + w16(r + at + 14);
    for (i = 0; i < n; i++) {
        const BYTE *e = r + at + 16 + i * 8;
        if (at + 16 + i * 8 + 8 > rn) return 0;
        if (id != 0xFFFF && (i < nn || w32(e) != id)) continue;
        *isdir = (w32(e + 4) & 0x80000000UL) != 0;
        return w32(e + 4) & 0x7FFFFFFFUL;
    }
    return 0;
}
/* the version resource of the PE file `file`: a pointer into the view, its length; NULL when it has none or is no PE file */
static const BYTE *vf_find(LPCWSTR file, VF160 *x, DWORD *len)
{
    BYTE mz[2]; DWORD got = 0, pe, ns, oh, i, rva, rn, off = 0, d, n; const BYTE *b, *s, *r; int isdir = 0;
    x->m = NULL; x->v = NULL; x->n = 0;
    x->f = CreateFileW(file, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (x->f == INVALID_HANDLE_VALUE) x->f = CreateFileW(file, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (x->f == INVALID_HANDLE_VALUE) return NULL;
    if (!ReadFile(x->f, mz, 2, &got, NULL) || got != 2 || mz[0] != 'M' || mz[1] != 'Z') return NULL;
    x->n = GetFileSize(x->f, NULL);
    if (x->n == 0xFFFFFFFFUL || x->n < 0x40) return NULL;
    x->m = CreateFileMappingW(x->f, NULL, PAGE_READONLY, 0, 0, NULL);
    if (!x->m) return NULL;
    x->v = (const BYTE *)MapViewOfFile(x->m, FILE_MAP_READ, 0, 0, 0);
    if (!x->v) return NULL;
    b = x->v; pe = w32(b + 0x3C);
    if (pe > x->n - 0x40 || pe + 24 + 240 > x->n || w32(b + pe) != 0x00004550UL) return NULL;
    ns = w16(b + pe + 6); oh = w16(b + pe + 20);
    if (w16(b + pe + 24) == 0x20B) { if (oh < 136) return NULL; rva = w32(b + pe + 24 + 128); rn = w32(b + pe + 24 + 132); }
    else { if (oh < 120) return NULL; rva = w32(b + pe + 24 + 112); rn = w32(b + pe + 24 + 116); }
    if (!rva) return NULL;
    s = b + pe + 24 + oh;
    if (pe + 24 + oh + ns * 40 > x->n) return NULL;
    for (i = 0; i < ns; i++, s += 40) {
        DWORD va = w32(s + 12), rs = w32(s + 16), rp = w32(s + 20);
        if (rva < va || rva - va >= rs) continue;
        off = rp + (rva - va);
        if (off >= x->n) return NULL;
        rn = rs - (rva - va);                            /* the whole rest of the section: the directory's size may be cut short */
        if (rn > x->n - off) rn = x->n - off;
        break;
    }
    if (!off) return NULL;
    r = b + off;
    d = dir_ent(r, rn, 0, 16, &isdir);                   /* RT_VERSION */
    if (!d || !isdir) return NULL;
    i = d; d = dir_ent(r, rn, i, 1, &isdir);             /* VS_VERSION_INFO */
    if (!d) d = dir_ent(r, rn, i, 0xFFFF, &isdir);
    if (!d) return NULL;
    if (isdir) {
        DWORD l = 0, lg = GetUserDefaultLangID();
        l = dir_ent(r, rn, d, 0, &isdir);
        if (!l) l = dir_ent(r, rn, d, lg, &isdir);
        if (!l) l = dir_ent(r, rn, d, lg & 0x3FF, &isdir);
        if (!l) l = dir_ent(r, rn, d, 0x0409, &isdir);
        if (!l) l = dir_ent(r, rn, d, 0xFFFF, &isdir);
        if (!l || isdir) return NULL;
        d = l;
    }
    if (d + 16 > rn) return NULL;
    n = w32(r + d + 4); d = w32(r + d);                  /* IMAGE_RESOURCE_DATA_ENTRY: address, size */
    s = b + pe + 24 + oh;
    for (i = 0; i < ns; i++, s += 40) {
        DWORD va = w32(s + 12), rs = w32(s + 16), rp = w32(s + 20);
        if (d < va || d - va >= rs) continue;
        off = rp + (d - va);
        if (off >= x->n || n > x->n - off || n < 0x30) return NULL;
        r = b + off;
        if (w16(r) < 0x30 || w16(r) > n || w32(r + 0x28) != 0xFEEF04BDUL) return NULL;
        *len = w16(r);
        return r;
    }
    return NULL;
}
/* GetFileVersionInfoSizeW; 0: not found here (ask the system) */
DWORD rexsh_fvi_size(LPCWSTR file)
{
    VF160 x; DWORD n = 0;
    if (!vf_find(file, &x, &n)) n = 0;
    vf_close(&x);
    return n ? n + n / 2 + 4 : 0;
}
/* GetFileVersionInfoW; -1: not found here (ask the system) */
int rexsh_fvi_get(LPCWSTR file, DWORD cb, LPVOID buf)
{
    VF160 x; DWORD n = 0; const BYTE *r = vf_find(file, &x, &n); int ok = -1;
    if (r) {
        if (cb < 2) { SetLastError(ERROR_INSUFFICIENT_BUFFER); ok = 0; }
        else {
            DWORD k = n;
            if (n + n / 2 > cb) k = (cb / 3) * 2;         /* a short buffer: what fits, with room for the ANSI strings */
            memcpy(buf, r, k);
            if (k < n) { ((BYTE *)buf)[0] = (BYTE)k; ((BYTE *)buf)[1] = (BYTE)(k >> 8); }
            if (cb > k) memset((BYTE *)buf + k, 0, cb - k);
            ok = 1;
        }
    }
    vf_close(&x);
    return ok;
}
