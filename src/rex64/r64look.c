/*
 * RetroExtender - REX64.EXE /L FILE: which functions an x64 program or DLL
 * imports and which of them there are, without running any of its code;
 * and the check of an image before it is loaded.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 * The idea of such a list: REXPATCH --inspect64 of the REX64-M3 study
 * (Copyright (C) 2026 ages2001).
 */
#include "r64.h"
int ldr_locate(const WCHAR *name, const WCHAR *from, WCHAR *out); const char *ldr_apiset(int i); int ldr_is_apiset(const char *u); void ldr_upname(char *d, const WCHAR *p);
#define W16(p) (*(const u16*)(p))
#define W32(p) (*(const u32*)(p))

/* ---- is this image (as it lies in memory, sections in place) sound?  0, or what is wrong with it ---- */
static int text_ok(const u8 *h, u32 size, u32 r) { if (!r || r >= size) return 0; for (; r < size; r++) if (!h[r]) return 1; return 0; }
const char *img_check(const u8 *h, u32 size)
{
    const u8 *o = h + W32(h + 0x3C) + 24; u32 n = W32(o + 108), i, r, z, k;
#define DIRN(i) r = n > (i) ? W32(o + 112 + 8 * (i)) : 0; z = n > (i) ? W32(o + 116 + 8 * (i)) : 0; if (r && (r >= size || z > size - r))
    if (n > 16) return "number of directories"; if (W32(o + 16) >= size) return "entry point";
    for (i = 0; i < 16; i++) if (i != 4) { DIRN(i) return i == 0 ? "export directory" : i == 1 ? "import directory" : i == 5 ? "relocations" : "directory"; }       /* (4: signatures lie in the file only) */
    DIRN(0) ; if (r) {
        u32 f, a, b, m; if (z < 40) return "export directory"; f = W32(h + r + 20); m = W32(h + r + 24); a = W32(h + r + 28); b = W32(h + r + 32); k = W32(h + r + 36);
        if (f > size / 4 || m > size / 6 || (f && (a >= size || f * 4 > size - a)) || (m && (b >= size || m * 4 > size - b || k >= size || m * 2 > size - k))) return "export directory";
        for (i = 0; i < m; i++) if (!text_ok(h, size, W32(h + b + 4 * i))) return "name of an export"; }
    DIRN(1) ; if (r) for (;; r += 20) {
        u32 t; if (r > size - 20) return "import directory"; if (!W32(h + r + 12)) break; if (!text_ok(h, size, W32(h + r + 12))) return "name of an imported DLL";
        t = W32(h + r) ? W32(h + r) : W32(h + r + 16); k = W32(h + r + 16); if (!k || (k & 3)) return "import table";
        for (;; t += 8, k += 8) { u64 v; if (t > size - 8 || k > size - 8) return "import table"; v = *(const u64*)(h + t); if (!v) break; if (!(v >> 63) && (v >> 31 || !text_ok(h, size, (u32)v + 2))) return "name of an import"; } }
    DIRN(5) ; if (r) { u32 e = r + z; while (e - r >= 8) { u32 pg = W32(h + r), s = W32(h + r + 4), j; if (!s) break; if (s < 8 || s > e - r || pg >= size) return "relocations";
        for (j = 8; j + 2 <= s; j += 2) { u32 x = W16(h + r + j); if (x >> 12 == 10 ? pg + (x & 0xfff) > size - 8 : x >> 12 == 3 && pg + (x & 0xfff) > size - 4) return "relocations"; } r += s; } }
    return 0;
#undef DIRN
}

/* ---- the list ---- */
typedef struct FM { struct FM *next; char name[64]; WCHAR path[MAX_PATH]; u8 *h; u32 size; int own, bad; } FM;
static FM *fms; static HANDLE out;
static void put(const char *f, ...) { char b[1200]; int n; DWORD w; __builtin_va_list v; __builtin_va_start(v, f); n = xfmt(b, sizeof b - 3, f, v); __builtin_va_end(v); b[n++] = '\r'; b[n++] = '\n'; WriteFile(out, b, n, &w, 0); }
static const char *map(FM *m)                                   /* the image in memory, nothing of it executable; 0 or what is wrong */
{
    HANDLE f = CreateFileW(m->path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0); u8 hd[0x1000], *s; u32 pe, i, n, hs; DWORD k; const char *e = "file cannot be read";
    if (f == INVALID_HANDLE_VALUE) return e; xset(hd, 0, sizeof hd);
    if (!ReadFile(f, hd, sizeof hd, &k, 0) || k < 0x100) goto no; e = "not a program or DLL"; if (W16(hd) != 0x5A4D || (pe = W32(hd + 0x3C)) > 0xC00 || W32(hd + pe) != 0x4550) goto no;
    e = W16(hd + pe + 4) == 0x14C ? "a 32-bit program: it does not need REX64" : W16(hd + pe + 4) == 0xAA64 ? "made for ARM64 processors: not possible here" : "not made for x64 processors"; if (W16(hd + pe + 4) != 0x8664 || W16(hd + pe + 24) != 0x20B) goto no;
    m->size = (W32(hd + pe + 80) + 0xfff) & ~0xfffu; hs = W32(hd + pe + 84); n = W16(hd + pe + 6); e = "damaged: sizes in the header"; if (!m->size || m->size >= 0x40000000 || hs > m->size || pe + 24 + W16(hd + pe + 20) + 40 * n > sizeof hd) goto no;
    e = "no memory"; m->h = VirtualAlloc(0, m->size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE); if (!m->h) goto no;
    e = "damaged: a section"; SetFilePointer(f, 0, 0, FILE_BEGIN); if (!ReadFile(f, m->h, hs, &k, 0)) goto no2;
    for (s = hd + pe + 24 + W16(hd + pe + 20), i = 0; i < n; i++, s += 40) { u32 v = W32(s + 8), r = W32(s + 16), va = W32(s + 12); if (!v) v = r; if (va >= m->size || v > m->size - va) goto no2; if (r > v) r = v; if (r && W32(s + 20)) { SetFilePointer(f, W32(s + 20), 0, FILE_BEGIN); if (!ReadFile(f, m->h + va, r, &k, 0) || k != r) goto no2; } }
    e = img_check(m->h, m->size); if (e) { static char b[80]; fmt(b, 80, "damaged: %s", e); e = b; goto no2; }
    CloseHandle(f); return 0;
no2: VirtualFree(m->h, 0, MEM_RELEASE); m->h = 0;
no: CloseHandle(f); return e;
}
static FM *get(const WCHAR *name, const WCHAR *from, const char **why)
{
    char up[64]; WCHAR p[MAX_PATH]; FM *m; ldr_upname(up, name); *why = "no such DLL"; if (!ldr_locate(name, from, p)) return 0;
    for (m = fms; m; m = m->next) { char a[MAX_PATH], b[MAX_PATH]; w2a(a, m->path, MAX_PATH); w2a(b, p, MAX_PATH); if (!xicmp(a, b)) { *why = "damaged"; return m->bad ? 0 : m; } }
    m = xalloc(sizeof *m); xset(m, 0, sizeof *m); xcpy(m->name, up, xlen(up) + 1); xcpy(m->path, p, 2 * wlen(p) + 2); { char a[MAX_PATH]; u32 l = xlen(r64_dir); w2a(a, p, l + 1); m->own = !xicmp(a, r64_dir) && l; }
    { FM **q; for (q = &fms; *q; q = &(*q)->next) ; *q = m; } *why = map(m); if (*why) m->bad = 1; return m->bad ? 0 : m;
}
enum { THERE, SYSTEM_, NOTHERE, REFUSED, MISSING };
static int proc(FM *m, const char *n, u32 ord, int depth);
static int any(const char *n, int depth) { int i, r = MISSING, q; for (i = 0; ldr_apiset(i) && r >= NOTHERE; i++) { WCHAR w[32]; const char *s = ldr_apiset(i), *y; u32 k; FM *m; for (k = 0; s[k]; k++) w[k] = s[k]; w[k] = 0; m = get(w, 0, &y); if (m && (q = proc(m, n, 0, depth + 1)) < r) r = q; } return r; }
static int proc(FM *m, const char *n, u32 ord, int depth)       /* is it there, and who does it */
{
    const u8 *h = m->h, *o = h + W32(h + 0x3C) + 24, *e, *p; u32 rva = W32(o + 112), sz = W32(o + 116), i, f; if (!rva || depth > 8) return MISSING; e = h + rva;
    if (n) { const u32 *nm = (const u32*)(h + W32(e + 32)); for (i = 0; i < W32(e + 24); i++) { const char *a = (const char*)h + nm[i], *b = n; while (*a && *a == *b) a++, b++; if (*a == *b) break; } if (i == W32(e + 24)) return MISSING; ord = W16(h + W32(e + 36) + 2 * i); } else ord -= W32(e + 16);
    if (ord >= W32(e + 20) || !(f = W32(h + W32(e + 28) + 4 * ord)) || f >= m->size) return MISSING;
    if (f >= rva && f < rva + sz) {                             /* a forward */
        const char *s = (const char*)h + f, *d = s, *q; WCHAR w[64]; char up[64]; FM *t; const char *y; for (q = s; *q; q++) if (*q == '.') d = q; for (i = 0; s + i < d && i < 58; i++) w[i] = (u8)s[i]; w[i] = 0; ldr_upname(up, w);
        if (ldr_is_apiset(up)) return d[1] == '#' ? MISSING : any(d + 1, depth); t = get(w, m->path, &y); if (!t) return MISSING; if (d[1] != '#') return proc(t, d + 1, 0, depth + 1); { u32 v = 0; for (q = d + 2; *q; q++) v = v * 10 + *q - '0'; return proc(t, 0, v, depth + 1); } }
    p = h + f; if (!m->own || f + 14 > m->size || p[0] != 0x49 || p[1] != 0x89 || p[2] != 0xCA || p[3] != 0xB8 || p[8] != 0xCD || p[9] != 0x2E || W32(p + 4) >= (u32)r64_napi) return THERE;
    { API *a = &r64_api[W32(p + 4)]; if (a->sys) return THERE; if (*a->sig == '!') return REFUSED; return api_there(a) ? SYSTEM_ : NOTHERE; }
}
static u32 tot[5], alltot[5];
static void list(FM *m)
{
    static const char *const say[] = { 0, 0, "not on this Windows", "refused     ", "MISSING     " }; const u8 *h = m->h, *o = h + W32(h + 0x3C) + 24; int late, k; u32 nd = W32(o + 108);
    put(""); put("%S", m->path); xset(tot, 0, sizeof tot);
    for (late = 0; late < 2; late++) {
        u32 r = nd > (late ? 13u : 1u) ? W32(o + 112 + (late ? 104 : 8)) : 0, step = late ? 32 : 20; if (!r) continue;
        for (; r <= m->size - step; r += step) {
            u32 nm = W32(h + r + (late ? 4 : 12)), t = late ? W32(h + r + 16) : W32(h + r) ? W32(h + r) : W32(h + r + 16), c[5]; const char *dn, *why = 0; WCHAR w[128]; char up[64]; FM *d = 0; int set, pass; u32 i, q; if (!nm) break; if (late && !(W32(h + r) & 1)) break;
            if (!text_ok(h, m->size, nm) || t > m->size - 8) { put("  damaged: %s", late ? "delay-loaded imports" : "imports"); break; }
            dn = (const char*)h + nm; for (i = 0; dn[i] && i < 120; i++) w[i] = (u8)dn[i]; w[i] = 0; ldr_upname(up, w); set = ldr_is_apiset(up); if (!set) d = get(w, m->path, &why); xset(c, 0, sizeof c);
            for (pass = 0; pass < 2; pass++) {
                if (pass) { if (!set && !d) put("  %s%s: %s (%d functions)", up, late ? " (loaded when needed)" : "", why, c[MISSING]); else if (c[2] + c[3] + c[4] + c[1] == 0) put("  %s%s: all %d there", up, late ? " (loaded when needed)" : "", c[0]); else put("  %s%s: there %d, Windows' or RetroExtender's 32-bit one %d, not on this Windows %d, refused %d, missing %d", up, late ? " (loaded when needed)" : "", c[0], c[1], c[2], c[3], c[4]); }
                for (q = t; q <= m->size - 8; q += 8) {
                    u64 v = *(const u64*)(h + q); const char *fn = 0; u32 od = 0; char b[16]; if (!v) break; if (v >> 63) od = (u16)v; else if (!(v >> 31) && text_ok(h, m->size, (u32)v + 2)) fn = (const char*)h + (u32)v + 2; else break;
                    k = set ? fn ? any(fn, 0) : MISSING : d ? proc(d, fn, od, 0) : MISSING; if (!pass) { c[k]++; tot[k]++; alltot[k]++; continue; }
                    if (k >= 2 && (set || d)) { if (!fn) fmt(b, 16, "#%d", od); put("      %s  %s", say[k], fn ? fn : b); } } }
        } }
    put("  together: there %d, Windows' or RetroExtender's 32-bit one %d, not on this Windows %d, refused %d, missing %d", tot[0], tot[1], tot[2], tot[3], tot[4]);
}
int look_list(const WCHAR *path)                                /* exit code: 0 nothing is missing, 1 something is, 2 not an x64 program or damaged */
{
    FM *m, *p; const char *why; out = GetStdHandle(STD_OUTPUT_HANDLE); if (!out || out == INVALID_HANDLE_VALUE || GetFileType(out) == FILE_TYPE_UNKNOWN) die("the list needs a console or a file: REX64.EXE /L PROGRAM.EXE > LIST.TXT");
    put("REX64: imports of an x64 program and the DLLs beside it (nothing of it was run)"); m = xalloc(sizeof *m); xset(m, 0, sizeof *m); xcpy(m->path, path, 2 * wlen(path) + 2); ldr_upname(m->name, path); fms = m;
    why = map(m); if (why) { put("%S: %s", path, why); return 2; }
    for (p = fms; p; p = p->next) if (!p->own && !p->bad) list(p);
    put(""); put("ALL: there %d, Windows' or RetroExtender's 32-bit one %d, not on this Windows %d, refused %d, missing %d", alltot[0], alltot[1], alltot[2], alltot[3], alltot[4]);
    put("(\"There\" means that the function exists. Whether it does all a program expects shows only when the program runs. What a program asks for by GetProcAddress is not in the list.)"); return alltot[2] + alltot[3] + alltot[4] != 0;
}
