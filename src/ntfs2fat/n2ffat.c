/*
 * n2ffat.c - NTFS2FAT: the new FAT16 or FAT32 volume, calculated from the list of files and written as one stream
 * by the Retro Driver Consortium (initial development: ages2001).  GPL-2.0
 *
 * Everything on the volume follows from the list and the layout: the same call writes it, reads it back and compares it, and
 * writes it once more after a power cut.  Files lie in one piece each.  Order on the disk: reserved sectors, two FATs, the root (FAT16),
 * then the folders and files in the order of the list.  The boot sector is not part of the stream; it is written when all the rest is there.
 */
#include "n2f.h"
#include <string.h>
#include "rexhash.h"

/* (NT 3.1's KERNEL32 has no lstrcpyn) */
static void cpyw(WCHAR *d, const WCHAR *s, int n) { while (--n > 0 && *s) *d++ = *s++; *d = 0; }

static const char *const OKSN = "$%'-_@~`!(){}^#&";
static int plain(WCHAR c) { return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || (c < 128 && c && strchr(OKSN, (char)c)); }
/* "NAME.EXT" in capitals of ASCII: needs no long name */
static int is83(const WCHAR *w, BYTE *s)
{
    int i = 0, k = 0; memset(s, ' ', 11);
    while (w[i] && w[i] != '.') { if (i >= 8 || !plain(w[i])) return 0; s[i] = (BYTE)w[i]; i++; }
    if (!i) return 0;
    if (w[i] == '.') { i++; if (!w[i]) return 0; while (w[i]) { if (k >= 3 || !plain(w[i])) return 0; s[8 + k++] = (BYTE)w[i++]; } }
    return 1;
}
/* the short name NTFS has given, in the letters of the system's DOS code page */
static int alt83(const WCHAR *w, BYTE *s)
{
    char o[40]; BOOL bad = FALSE; int i, k, n = WideCharToMultiByte(CP_OEMCP, 0, w, -1, o, sizeof o, NULL, &bad); BYTE *b = (BYTE *)o;
    memset(s, ' ', 11); if (n < 2 || bad) return 0;
    for (i = 0; b[i] && b[i] != '.'; i++) { if (i >= 8 || b[i] <= ' ' || (b[i] < 128 && !plain(b[i]))) return 0; s[i] = b[i]; }
    if (!i) return 0;
    if (b[i] == '.') for (i++, k = 0; b[i]; i++) { if (k >= 3 || b[i] <= ' ' || (b[i] < 128 && !plain(b[i]))) return 0; s[8 + k++] = b[i]; }
    return 1;
}
static DWORD hash(const void *p, DWORD n) { const BYTE *b = (const BYTE *)p; DWORD h = 2166136261UL; while (n--) h = (h ^ *b++) * 16777619UL; return h; }
static int same(const WCHAR *w, const WCHAR *up) { WCHAR b[260]; int n = lstrlenW(up); cpyw(b, w, 260); CharUpperW(b); return lstrlenW(b) == n && !memcmp(b, up, n * 2); }
/* the alternate names are kept behind the names themselves: "long name\0short name\0" */
int fat_names(LST *a, char *why)
{
    DWORD d, i, k, m, *t, h; WCHAR up[260]; ENT *e; const WCHAR *w; BYTE *b;
    for (d = 0; d < a->n; d++) {
        if (!(a->e[d].attr & FILE_ATTRIBUTE_DIRECTORY) || !a->e[d].count) continue;
        for (m = 64; m < a->e[d].count * 2; m *= 2) ;
        if (!(t = (DWORD *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, m * 8))) { lstrcpyA(why, "Not enough memory."); return 0; }
        for (i = a->e[d].first; i < a->e[d].first + a->e[d].count; i++) {              /* two names that differ in capitals only (POSIX): FAT cannot hold them */
            cpyw(up, a->nm + a->e[i].name, 260); CharUpperW(up);
            for (h = hash(up, lstrlenW(up) * 2) & (m - 1); t[h]; h = (h + 1) & (m - 1)) if (same(a->nm + a->e[t[h]].name, up)) {
                char o[600]; if (!WideCharToMultiByte(CP_OEMCP, 0, a->nm + a->e[i].name, -1, o, sizeof o, NULL, NULL)) o[0] = 0;
                wsprintfA(why, "Two names in one folder differ in capital letters only: %.200s", o); HeapFree(GetProcessHeap(), 0, t); return 0; }
            t[h] = i;
        }
        memset(t, 0, m * 4);
#define TAKEN(e) for (h = hash((e)->sn, 11) & (m - 1); t[h] && memcmp(a->e[t[h]].sn, (e)->sn, 11); h = (h + 1) & (m - 1)) ;
        for (k = 0; k < 2; k++) for (i = a->e[d].first; i < a->e[d].first + a->e[d].count; i++) {       /* first those that have a good short name, then the rest */
            e = a->e + i; w = a->nm + e->name; b = e->sn;
            if (k == 0) {
                WCHAR c[260]; const WCHAR *s = w + lstrlenW(w) + 1;
                e->lfn = 0; e->nclu = 1;                                               /* (nclu: a mark here, no short name so far) */
                if (!is83(w, b)) {
                    e->lfn = (BYTE)((lstrlenW(w) + 12) / 13); cpyw(c, w, 260); CharUpperW(c);
                    if (!(*s ? alt83(s, b) : is83(c, b))) continue;
                }
                TAKEN(e) if (t[h]) continue;
                t[h] = i; e->nclu = 0;
            } else if (e->nclu) {
                BYTE base[9], ext[4]; int n = 0, x = 0, dot = -1, j; DWORD q; char num[16];
                for (j = 0; w[j]; j++) if (w[j] == '.') dot = j;
                for (j = 0; w[j] && j != dot && n < 6; j++) if (w[j] != ' ' && w[j] != '.') { WCHAR c = w[j] >= 'a' && w[j] <= 'z' ? (WCHAR)(w[j] - 32) : w[j]; base[n++] = plain(c) ? (BYTE)c : '_'; }
                if (dot > 0) for (j = dot + 1; w[j] && x < 3; j++) if (w[j] != ' ') { WCHAR c = w[j] >= 'a' && w[j] <= 'z' ? (WCHAR)(w[j] - 32) : w[j]; ext[x++] = plain(c) ? (BYTE)c : '_'; }
                if (!n) base[n++] = '_';
                if (!e->lfn) e->lfn = (BYTE)((lstrlenW(w) + 12) / 13);
                for (q = 1; q < 1000000UL; q++) {
                    int nl = wsprintfA(num, "~%lu", q), l = n; if (l > 8 - nl) l = 8 - nl;
                    memset(b, ' ', 11); memcpy(b, base, l); memcpy(b + l, num, nl); memcpy(b + 8, ext, x);
                    TAKEN(e) if (!t[h]) break;
                }
                if (q == 1000000UL) { lstrcpyA(why, "Too many files with similar names in one folder."); HeapFree(GetProcessHeap(), 0, t); return 0; }
                t[h] = i; e->nclu = 0;
            }
        }
        HeapFree(GetProcessHeap(), 0, t);
    }
    return 1;
}

static DWORD slots(const LST *a, DWORD d) { DWORD i, s = 0; for (i = a->e[d].first; i < a->e[d].first + a->e[d].count; i++) s += 1 + a->e[i].lfn; return s; }
/* places for all folders and files; 0: they do not fit */
static int place(LAY *l, const LST *a)
{
    DWORD i, c = 2, cb = l->spc * 512, s; ENT *e; U64 all = 0;
    for (i = 0; i < a->n; i++) {
        e = a->e + i; e->clu = 0; e->nclu = 0;
        if (e->attr & FILE_ATTRIBUTE_DIRECTORY) {
            s = slots(a, i) + (i ? 2 : 1);                                             /* ".", ".." ; the root: the volume's name */
            if (s > 65535UL) return 0;
            if (!i && l->type == 16) continue;
            e->nclu = (s * 32 + cb - 1) / cb;
        } else e->nclu = e->size ? (e->size - 1) / cb + 1 : 0;
        all += e->nclu; if (all > l->nclu) return 0;
        if (e->nclu) { e->clu = c; c += e->nclu; }
    }
    l->used = c - 2;
    return 1;
}
int fat_layout(LAY *l, const LST *a, DWORD total, int type, char *why)
{
    static const DWORD big[5][2] = { { 532480UL, 1 }, { 16777216UL, 8 }, { 33554432UL, 16 }, { 67108864UL, 32 }, { 0xFFFFFFFFUL, 64 } }; DWORD i, spc, n, fs, k;
    l->type = type; l->total = total; l->nroot = 0;
    if (type == 16) {
        i = slots(a, 0) + 1; if (i > 65000UL) { lstrcpyA(why, "The root folder has too many files for FAT16."); return 0; }
        l->nroot = i <= 512 ? 512 : (i + 15) & ~15UL; spc = 1;
    } else for (i = 0, spc = 1; i < 5; i++) if (total <= big[i][0]) { spc = big[i][1]; break; }
    for (;; type == 16 ? (spc *= 2) : (spc /= 2)) {                                     /* FAT16: the smallest cluster it allows; FAT32: the usual one, smaller when the files need it */
        if (!spc || spc > 64) break;
        l->spc = spc; l->rsv = type == 16 ? 1 : 32; k = l->rsv + (l->nroot + 15) / 16; if (total < k + 64) break;
        for (fs = 1;; fs++) {                                                          /* sectors of one FAT */
            n = (total - k - 2 * fs) / spc; i = (n + 2 + (type == 16 ? 255 : 127)) / (type == 16 ? 256 : 128);
            if (i <= fs) break; if (i > fs + 1) fs = i - 1 - (i - fs) / 8;
        }
        l->fatsz = fs; l->data = k + 2 * fs; l->nclu = (total - l->data) / spc;
        if (type == 16 ? l->nclu > 65500UL : l->nclu < 65560UL) { if (type == 16) continue; continue; }
        if (type == 16 ? l->nclu < 4120UL : l->nclu > 0x0FFFFF00UL) break;
        if (place(l, a)) return 1;
        if (type == 16) break;                                                         /* (a larger cluster needs more room, not less) */
    }
    wsprintfA(why, "The files do not fit on a FAT%d volume of this size, or the size is not possible with FAT%d.", type, type);
    return 0;
}

static void w16(BYTE *p, DWORD v) { p[0] = (BYTE)v; p[1] = (BYTE)(v >> 8); }
static void w32(BYTE *p, DWORD v) { w16(p, v); w16(p + 2, v >> 16); }
void fat_boot(const LAY *l, BYTE *s)
{
    static const BYTE code[] = { 0x31, 0xC0, 0x8E, 0xD8, 0xBE, 0, 0, 0xFC, 0xAC, 0x84, 0xC0, 0x74, 0x09, 0xB4, 0x0E, 0xBB, 0x07, 0x00, 0xCD, 0x10, 0xEB, 0xF2, 0x31, 0xC0, 0xCD, 0x16, 0xCD, 0x19, 0xEB, 0xFE };
    static const char msg[] = "\r\nThis disk does not start Windows. Remove it and press a key.\r\n"; int e = l->type == 16 ? 36 : 64, c = e + 26;
    memset(s, 0, 512); s[0] = 0xEB; s[1] = (BYTE)(c - 2); s[2] = 0x90; memcpy(s + 3, "MSDOS5.0", 8); w16(s + 11, 512); s[13] = (BYTE)l->spc; w16(s + 14, l->rsv); s[16] = 2;
    w16(s + 17, l->nroot); if (l->type == 16 && l->total < 65536UL) w16(s + 19, l->total); else w32(s + 32, l->total);
    s[21] = 0xF8; w16(s + 24, l->spt); w16(s + 26, l->heads); w32(s + 28, l->hidden);
    if (l->type == 16) w16(s + 22, l->fatsz); else { w32(s + 36, l->fatsz); w32(s + 44, 2); w16(s + 48, 1); w16(s + 50, 6); }
    s[e] = 0x80; s[e + 2] = 0x29; w32(s + e + 3, l->serial); memcpy(s + e + 7, l->label, 11); memcpy(s + e + 18, l->type == 16 ? "FAT16   " : "FAT32   ", 8);
    memcpy(s + c, code, sizeof code); w16(s + c + 5, 0x7C00 + c + sizeof code); memcpy(s + c + sizeof code, msg, sizeof msg); s[510] = 0x55; s[511] = 0xAA;
}

/* ---- the stream ---- */
static HANDLE g_v; static int g_chk, g_bad; static U64 g_at, g_end; static DWORD g_fill; static BYTE *g_cmp;
static void out(void)
{
    LARGE_INTEGER p; DWORD g = 0; if (!g_fill || g_bad) return;
    p.QuadPart = (LONGLONG)g_at; SetLastError(0);
    if (SetFilePointer(g_v, (LONG)p.LowPart, &p.HighPart, FILE_BEGIN) == 0xFFFFFFFFUL && GetLastError()) g_bad = 1;
    else if (!g_chk) { if (!WriteFile(g_v, g_io, g_fill, &g, NULL) || g != g_fill) g_bad = 1; }
    else if (!ReadFile(g_v, g_cmp, g_fill, &g, NULL) || g != g_fill) g_bad = 1; else if (memcmp(g_cmp, g_io, g_fill)) g_bad = 2;
    if (g_bad) say(g_bad == 2 ? "  The disk does not hold what was written there: sector %lu of the volume.\n" : "  Error at sector %lu of the volume: Windows error %lu.\n", (DWORD)(g_at / 512), GetLastError());
    g_at += g_fill; g_fill = 0; progress(g_chk ? "Checking the new volume" : "Writing the new volume", g_at, g_end);
}
static void put(const void *p, DWORD n)                                                /* p = NULL: zeros */
{
    const BYTE *b = (const BYTE *)p; DWORD k;
    while (n && !g_bad) {
        k = IOSZ - g_fill; if (k > n) k = n;
        if (b) { memcpy(g_io + g_fill, b, k); b += k; } else memset(g_io + g_fill, 0, k);
        g_fill += k; n -= k; if (g_fill == IOSZ) out();
    }
}
static void when(const FILETIME *f, BYTE *t, BYTE *d, BYTE *cs)
{
    FILETIME l; WORD wd = 0x21, wt = 0; SYSTEMTIME s;
    if (FileTimeToLocalFileTime(f, &l) && FileTimeToSystemTime(&l, &s) && s.wYear >= 1980 && s.wYear <= 2107) {
        wd = (WORD)((s.wYear - 1980) << 9 | s.wMonth << 5 | s.wDay); wt = (WORD)(s.wHour << 11 | s.wMinute << 5 | s.wSecond / 2); if (cs) *cs = (BYTE)(s.wSecond % 2 * 100 + s.wMilliseconds / 10);
    }
    if (t) w16(t, wt);
    w16(d, wd);
}
static void entry(const ENT *e, const BYTE *name, BYTE attr, DWORD clu, DWORD size)
{
    BYTE b[32]; memset(b, 0, 32); memcpy(b, name, 11); if (b[0] == 0xE5) b[0] = 5; b[11] = attr;
    if (e) { when(&e->cr, b + 14, b + 16, b + 13); when(&e->ac, NULL, b + 18, NULL); when(&e->wr, b + 22, b + 24, NULL); }
    w16(b + 20, clu >> 16); w16(b + 26, clu); w32(b + 28, size); put(b, 32);
}
static void longname(const LST *a, const ENT *e)
{
    static const BYTE at[13] = { 1, 3, 5, 7, 9, 14, 16, 18, 20, 22, 24, 28, 30 }; const WCHAR *w = a->nm + e->name; int L = lstrlenW(w), s, i, k; BYTE c = 0, b[32];
    for (i = 0; i < 11; i++) c = (BYTE)(((c & 1) << 7) + (c >> 1) + (i == 0 && e->sn[0] == 0xE5 ? 5 : e->sn[i]));
    for (s = e->lfn; s; s--) {
        memset(b, 0, 32); b[0] = (BYTE)(s | (s == e->lfn ? 0x40 : 0)); b[11] = 15; b[13] = c;
        for (i = 0; i < 13; i++) { k = (s - 1) * 13 + i; w16(b + at[i], k < L ? w[k] : k == L ? 0 : 0xFFFF); }
        put(b, 32);
    }
}
static void folder(const LAY *l, const LST *a, DWORD d, DWORD bytes)
{
    const ENT *e = a->e + d, *c; DWORD i, n = 0;
    if (d) { DWORD up = e->parent ? a->e[e->parent].clu : 0; entry(e, (const BYTE *)".          ", 16, e->clu, 0); entry(e, (const BYTE *)"..         ", 16, up, 0); n = 2; }
    else { entry(e, l->label, 8, 0, 0); n = 1; }
    for (i = e->first; i < e->first + e->count; i++) {
        c = a->e + i; if (c->lfn) longname(a, c);
        entry(c, c->sn, (BYTE)(c->attr & 0x37), c->clu, c->attr & FILE_ATTRIBUTE_DIRECTORY ? 0 : c->size); n += 1 + c->lfn;
    }
    put(NULL, bytes - n * 32);
}
static int file(const LAY *l, ENT *e)
{
    char n[MAX_PATH + 32]; HANDLE h; DWORD left = e->size, g, k; static BYTE *b; RXH_CTX c; BYTE s[64];
    if (!b && !(b = (BYTE *)VirtualAlloc(NULL, IOSZ, MEM_COMMIT, PAGE_READWRITE))) return 0;
    copyname(e->no, n); h = CreateFileA(n, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    if (h == INVALID_HANDLE_VALUE) { say("  %s cannot be opened: Windows error %lu.\n", n, GetLastError()); return 0; }
    rxh_init(&c, RXH_SHA256);
    while (left && !g_bad) {
        k = left < IOSZ ? left : IOSZ; if (!ReadFile(h, b, k, &g, NULL) || g != k) { say("  %s cannot be read: Windows error %lu.\n", n, GetLastError()); CloseHandle(h); return 0; }
        rxh_update(&c, b, k); put(b, k); left -= k;
    }
    CloseHandle(h); rxh_final(&c, s); if (!g_bad && memcmp(s, e->sha, 32)) { say("  %s has changed since it was checked.\n", n); return 0; }
    k = l->spc * 512; k = e->size % k; if (k) put(NULL, l->spc * 512 - k);
    return !g_bad;
}
int fat_stream(HANDLE v, const LAY *l, LST *a, int check)
{
    BYTE s[512]; DWORD i, k, c, m = l->type == 16 ? 0xFFFFUL : 0x0FFFFFFFUL, w = l->type == 16 ? 2 : 4; int f;
    if (!g_cmp && !(g_cmp = (BYTE *)VirtualAlloc(NULL, IOSZ, MEM_COMMIT, PAGE_READWRITE))) return 0;
    g_v = v; g_chk = check; g_bad = 0; g_at = 512; g_fill = 0; g_end = ((U64)l->data + (U64)l->used * l->spc) * 512;
    for (i = 1; i < l->rsv; i++) {
        memset(s, 0, 512);
        if (i == 6) fat_boot(l, s);
        if (i == 1 || i == 7) { w32(s, 0x41615252UL); w32(s + 484, 0x61417272UL); w32(s + 488, l->nclu - l->used); w32(s + 492, 2 + l->used); w16(s + 510, 0xAA55); }
        if (i == 2 || i == 8) w16(s + 510, 0xAA55);
        put(s, 512);
    }
    for (f = 0; f < 2 && !g_bad; f++) {
        c = 2; w32(s, m & 0xFFFFFFF8UL); put(s, w); w32(s, m); put(s, w);              /* (the second: closed properly, no errors) */
        for (i = 0; i < a->n; i++) for (k = 1; k <= a->e[i].nclu; k++, c++) { w32(s, k == a->e[i].nclu ? m : c + 1); put(s, w); }
        put(NULL, l->fatsz * 512 - c * w);
    }
    if (l->type == 16) folder(l, a, 0, l->nroot * 32);
    for (i = 0; i < a->n && !g_bad; i++) {
        if (!a->e[i].nclu) continue;
        if (a->e[i].attr & FILE_ATTRIBUTE_DIRECTORY) folder(l, a, i, a->e[i].nclu * l->spc * 512); else if (!file(l, a->e + i)) { if (!g_bad) g_bad = 1; }
    }
    out();
    return !g_bad;
}
