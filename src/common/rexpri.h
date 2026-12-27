/*
 * rexpri.h - RetroExtender: reads resources.pri, the texts and pictures of a
 *            packaged program (a "Package Resource Index", Windows 8 and later)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * The file is a list of sections: names (a tree "Resources/AppName",
 * "Files/Assets/Logo.png"), decisions (which qualifiers the candidates of a
 * resource have: language, scale, theme ...), a map from the one to the other,
 * and data.  REXLDR takes the program's name and logo from it, REXWRT.DLL its
 * texts, pictures and compiled XAML pages (.xbf).  Everything read from the
 * file is checked against its length.
 */
#ifndef REXPRI_H
#define REXPRI_H
#include <windows.h>
#include <string.h>

typedef struct { BYTE *b; DWORD n; } REXPRI;
typedef struct { const BYTE *p; DWORD n; int kind; } REXPRIV;                         /* kind: 0 text, 1 the name of a file (beside resources.pri), 2 data; p, n: as it is in the file */
typedef struct { const char *lang; int scale, size, dark; } REXPRIQ;                  /* lang: "tr-TR;en-US"; scale in percent; size: a target size in pixels, 0: none wanted */

static BYTE *rexp_read(const char *file, DWORD *n)
{
    HANDLE h = REXPRI_OPEN(file); BYTE *b = NULL; DWORD z, got;
    *n = 0; if (h == INVALID_HANDLE_VALUE) return NULL;
    z = GetFileSize(h, NULL);
    if (z != 0xFFFFFFFFUL && z < 0x10000000UL && (b = (BYTE *)VirtualAlloc(NULL, z + 16, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE)) != NULL) { if (!ReadFile(h, b, z, &got, NULL) || got != z) { VirtualFree(b, 0, MEM_RELEASE); b = NULL; } else *n = z; }
    CloseHandle(h);
    return b;
}
#define RP2(o) ((o) + 2 <= p->n ? (DWORD)*(const WORD *)(p->b + (o)) : 0)
#define RP4(o) ((o) + 4 <= p->n ? *(const DWORD *)(p->b + (o)) : 0)
#ifndef REXPRI_OPEN                                          /* (the DLLs of REX open files by their long names on a disk that has none) */
#define REXPRI_OPEN(f) CreateFileA((f), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL)
#endif
static int rexp_open(const char *file, REXPRI *p)
{
    p->b = rexp_read(file, &p->n);
    if (p->b && (p->n < 48 || memcmp(p->b, "mrm_pri", 7) || RP4(12) > p->n)) { VirtualFree(p->b, 0, MEM_RELEASE); p->b = NULL; }
    return p->b != NULL;
}
static void rexp_close(REXPRI *p) { if (p->b) VirtualFree(p->b, 0, MEM_RELEASE); p->b = NULL; }
/* where the data of section i begins (behind its header); 0: there is none */
static DWORD rexp_sec(const REXPRI *p, DWORD i, char *id, DWORD *len)
{
    DWORD t = RP4(16) + i * 32, o;
    if (i >= RP2(24) || t + 32 > p->n) return 0;
    o = RP4(20) + RP4(t + 24); *len = RP4(t + 28);
    if (o > p->n || *len > p->n - o || *len < 40) return 0;
    memcpy(id, p->b + o, 16); id[15] = 0; *len -= 32;
    return o + 32;
}
static int rexp_low(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c == '\\' ? '/' : c; }
/* the last part of path (len characters) against the name at o; 0: another one */
static int rexp_name(const REXPRI *p, DWORD o, int ascii, const WCHAR *w, int len)
{
    int i, c;
    for (i = 0; ; i++) { c = ascii ? (o + i < p->n ? p->b[o + i] : 0) : (int)RP2(o + i * 2); if (!c) return i == len; if (i >= len || rexp_low(c) != rexp_low(w[i])) return 0; }
}
/* the number ("index property") of an item; -1 */
static long rexp_item(const REXPRI *p, DWORD o, DWORD len, int ex, const WCHAR *path, int dir)                 /* dir: a folder of that name */
{
    DWORD n, ns, ni, uni, asc, end = o + len, t, i, q, un = RP2(o + 2), nn = RP2(o + 4), hx = 0; int depth;
    if (ex) { hx = !memcmp(p->b + o + 8, "[def_hnamesx]", 13); o += 16; }
    o += 8 + 20 + (un + nn) * 2 + 2; if (o + 28 > end) return -1;
    n = RP4(o + 4); ns = RP4(o + 8); ni = RP4(o + 12); uni = RP4(o + 16); t = o + (hx ? 28 : 24);
    if (n > 0x40000UL || ns > n || ni > n || t + n * 12 + ns * 8 + ni * 2 > end) return -1;
    asc = t + n * 12 + ns * 8 + ni * 2; { DWORD u = asc; asc = u + uni * 2; uni = u; }
    for (i = 0; i < n; i++) {
        const BYTE *e = p->b + t + i * 12; int L = 0, k; if (!(e[7] & 0x10) != !dir) continue;
        for (k = 0; path[k]; k++) ; L = k;
        for (q = i, depth = 0; depth < 40; depth++) {        /* from the item up to the root */
            const BYTE *f = p->b + t + q * 12; DWORD at = *(const WORD *)(f + 8) | (DWORD)(f[7] & 15) << 16, up = *(const WORD *)f; int a = (f[7] & 0x20) != 0;
            if (up >= n) break;
            if (up == q || !*(const WORD *)(f + 2)) { if (!L) return *(const WORD *)(e + 10); break; }          /* the root has no name */
            for (k = L; k > 0 && rexp_low(path[k - 1]) != '/'; k--) ;
            if (L == 0 || !rexp_name(p, (a ? asc : uni) + (a ? at : at * 2), a, path + k, L - k)) break;
            L = k ? k - 1 : 0; q = up;
        }
    }
    return -1;
}
static int rexp_num(const REXPRI *p, DWORD o) { int v = 0, c; while ((c = (int)RP2(o)) >= '0' && c <= '9' && v < 100000) { v = v * 10 + c - '0'; o += 2; } return v; }
static int rexp_eq(const REXPRI *p, DWORD o, const char *s) { int i; for (i = 0; s[i]; i++) if (rexp_low((int)RP2(o + i * 2)) != rexp_low((BYTE)s[i])) return 0; return RP2(o + i * 2) == 0; }
/* how well a qualifier fits: 0 (not at all) to 1000 */
static int rexp_fit(const REXPRI *p, int type, DWORD v, int fallback, const REXPRIQ *q)
{
    int k, i, s; const char *l = q->lang ? q->lang : "en-US";
    switch (type) {
    case 0:                                                  /* language: the whole tag, or the part before the hyphen */
        for (s = 1000; *l; s -= 60) {
            for (i = 0; l[i] && l[i] != ';'; i++) ;
            for (k = 0; k < i && rexp_low((int)RP2(v + k * 2)) == rexp_low((BYTE)l[k]); k++) ;
            if (k == i && !RP2(v + k * 2)) return s;
            for (k = 0; k < i && l[k] != '-' && rexp_low((int)RP2(v + k * 2)) == rexp_low((BYTE)l[k]); k++) ;
            if ((k == i || l[k] == '-') && k > 1 && (!RP2(v + k * 2) || RP2(v + k * 2) == '-')) return s - 30;
            l += i; if (*l == ';') l++;
        }
        return fallback ? fallback / 10 : 0;
    case 2: k = rexp_num(p, v); s = q->scale ? q->scale : 100; return k == s ? 1000 : k > s ? 1000 - (k - s > 700 ? 700 : k - s) : 250 - (s - k > 200 ? 200 : s - k);        /* rather too large than too small */
    case 4: k = rexp_num(p, v); if (!q->size) return 1; return k == q->size ? 1000 : k > q->size ? 900 - (k - q->size > 600 ? 600 : k - q->size) : 250 - (q->size - k > 200 ? 200 : q->size - k);
    case 1: return rexp_eq(p, v, "standard") ? 1000 : 0;
    case 6: return rexp_eq(p, v, q->dark ? "dark" : "light") ? 1000 : 0;
    case 7: return 1;
    case 5: return rexp_eq(p, v, "LTR") || rexp_eq(p, v, "TTBLTR") ? 1000 : 0;
    case 8: return rexp_eq(p, v, "DX9") ? 1000 : 0;
    case 10: return rexp_eq(p, v, "Desktop") || rexp_eq(p, v, "Universal") ? 1000 : 0;
    default: return fallback;
    }
}
/* which candidate of a decision: its number */
static int rexp_choose(const REXPRI *p, DWORD o, DWORD dec, const REXPRIQ *q, int *cnt)
{
    static const BYTE order[12] = { 0, 3, 9, 8, 1, 6, 2, 4, 5, 7, 10, 11 };
    DWORD nd = RP2(o), nq = RP2(o + 2), ns = RP2(o + 4), nc = RP2(o + 6), nx = RP2(o + 8), D = o + 12, S = D + nc * 4, Q = S + ns * 4, U = Q + nq * 8, X = U + nd * 12, V = X + nx * 2, f, n, i; int best = 0; int bs[12], sc[12], k;
    *cnt = 0; if (dec >= nc) return -1;
    f = RP2(D + dec * 4); n = RP2(D + dec * 4 + 2); *cnt = (int)n;
    for (i = 0; i < n; i++) {
        DWORD s = RP2(X + (f + i) * 2), a = RP2(S + s * 4), b = RP2(S + s * 4 + 2), j; for (k = 0; k < 12; k++) sc[k] = 500;          /* (no such qualifier: better than one that does not fit, worse than one that does) */
        sc[4] = sc[7] = 600;
        for (j = 0; j < b && j < 32; j++) { DWORD z = Q + RP2(X + (a + j) * 2) * 8, u = U + RP2(z) * 12, ty = RP2(u + 2); if (ty < 12) sc[ty] = rexp_fit(p, (int)ty, V + RP4(u + 8) * 2, (int)RP2(z + 4), q); }
        for (k = 0; i && k < 12 && sc[order[k]] == bs[order[k]]; k++) ;
        if (!i || (k < 12 && sc[order[k]] > bs[order[k]])) { best = (int)i; memcpy(bs, sc, sizeof bs); }
    }
    return best;
}
/* path: "Resources/AppName", "Files/App.xbf"; 0: not there */
static int rexp_get(const REXPRI *p, const WCHAR *path, const REXPRIQ *q, REXPRIV *out)
{
    static const BYTE kinds[7] = { 0, 1, 2, 0, 0, 1, 1 };
    DWORD i, ns = RP2(24), o, len, h, hl; char id[16];
    out->p = NULL; out->n = 0; out->kind = 0;
    if (!p->b) return 0;
    for (i = 0; i < ns; i++) {
        DWORD env, sch, rl, dec, nt, ng, nh, nx, nc, dl, xl, T, G, H, I, X, C, k, item, g, first, at, sec; long it; int ex, cnt, c;
        if (!(o = rexp_sec(p, i, id, &len)) || memcmp(id, "[mrm_res_map", 12)) continue;
        env = RP2(o); sch = RP2(o + 4); rl = RP2(o + 6); dec = RP2(o + 8); nt = RP2(o + 10); ng = RP2(o + 12); nh = RP2(o + 14); nx = RP4(o + 16); nc = RP4(o + 20); dl = RP4(o + 24); xl = RP4(o + 28); (void)dl;
        if (!(h = rexp_sec(p, sch, id, &hl)) || memcmp(id, "[mrm_hschema", 12)) continue;
        ex = id[12] == 'e';
        if ((it = rexp_item(p, h, hl, ex, path, 0)) < 0) continue;
        item = (DWORD)it;
        T = o + 32 + env + rl; G = T + nt * 8; H = G + ng * 4; I = H + nh * 4; X = I + nx * 4; C = X + xl;
        {   /* the group this item is in: the last one that begins at or before it */
            DWORD ng2 = 0, nh2 = 0, nx2 = 0, a; if (xl >= 12) { ng2 = RP4(X); nh2 = RP4(X + 4); nx2 = RP4(X + 8); }
            first = 0xFFFFFFFFUL; g = 0;
#define RPG(k) ((k) < ng ? RP2(G + (k) * 4) : RP4(X + 12 + ((k) - ng) * 8))
#define RPV(k) ((k) < ng ? RP2(G + (k) * 4 + 2) : RP4(X + 12 + ((k) - ng) * 8 + 4))
            for (k = 0; k < ng + ng2 && k < 0x40000UL; k++) if (RPG(k) <= item && (first == 0xFFFFFFFFUL || RPG(k) >= first)) { first = RPG(k); g = RPV(k); }
            if (first == 0xFFFFFFFFUL) continue;
            item -= first;
            if (g >= nh + nh2) { if (item) continue; a = g - (nh + nh2); }
            else { DWORD z, f; if (g < nh) { z = RP2(H + g * 4); f = RP2(H + g * 4 + 2); } else { z = RP4(X + 12 + ng2 * 8 + (g - nh) * 8); f = RP4(X + 12 + ng2 * 8 + (g - nh) * 8 + 4); } if (item >= z) continue; a = f + item; }
            if (a < nx) { k = RP2(I + a * 4); at = RP2(I + a * 4 + 2); } else if (a - nx < nx2) { DWORD z = X + 12 + ng2 * 8 + nh2 * 8 + (a - nx) * 8; k = RP4(z); at = RP4(z + 4); } else continue;
        }
        if (!(h = rexp_sec(p, dec, id, &hl)) || memcmp(id, "[mrm_decn_info]", 15)) continue;
        if ((c = rexp_choose(p, h, k, q, &cnt)) < 0 || at + c >= nc) continue;
        /* the candidates have 8 bytes each */
        C += (at + c) * 8; if (C + 8 > p->n) continue;
        k = RP4(T + p->b[C + 1] * 8 + 4); if (k > 6) continue;
        out->kind = kinds[k] | (int)k << 8;
        if (p->b[C] == 0) { DWORD z = X + xl + nc * 8 + RP4(C + 4), l = RP2(C + 2); if (z > p->n || l > p->n - z) continue; out->p = p->b + z; out->n = l; return 1; }
        if (RP2(C + 2)) continue;                            /* (in another file: a language pack's) */
        at = RP2(C + 4); sec = RP2(C + 6);
        if (!(h = rexp_sec(p, sec, id, &hl)) || memcmp(id, "[mrm_dataitem]", 14)) continue;
        {
            DWORD a = RP2(h + 4), b = RP2(h + 6), z = h + 12 + a * 4 + b * 8, f, l;
            if (at < a) { f = RP2(h + 12 + at * 4); l = RP2(h + 12 + at * 4 + 2); } else if (at < a + b) { f = RP4(h + 12 + a * 4 + (at - a) * 8); l = RP4(h + 12 + a * 4 + (at - a) * 8 + 4); } else continue;
            if (z + f > p->n || l > p->n - z - f) continue;
            out->p = p->b + z + f; out->n = l; return 1;
        }
    }
    return 0;
}
/* is there anything below "Resources/Errors" */
static int rexp_dir(const REXPRI *p, const WCHAR *path)
{
    DWORD i, o, len; char id[16];
    if (!p->b) return 0;
    for (i = 0; i < RP2(24); i++) if ((o = rexp_sec(p, i, id, &len)) != 0 && !memcmp(id, "[mrm_hschema", 12) && rexp_item(p, o, len, id[12] == 'e', path, 1) >= 0) return 1;
    return 0;
}
/* a text or a file's name as UTF-16; its length without the 0 at the end */
static int rexp_text(const REXPRIV *v, WCHAR *w, int cw)
{
    int k = v->kind >> 8, n = 0; DWORD i = 0;
    while (i < v->n && n < cw - 1) {
        DWORD c = v->p[i];
        if (k == 0 || k == 1) { if (i + 1 >= v->n) break; c |= (DWORD)v->p[i + 1] << 8; i += 2; }
        else if (c < 0x80 || k == 3 || k == 5) i++;
        else { int m = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : 1; c &= 0x3F >> m; for (i++; m > 0 && i < v->n; m--) c = c << 6 | (v->p[i++] & 0x3F); if (c >= 0x10000UL) { if (n + 2 >= cw) break; c -= 0x10000UL; w[n++] = (WCHAR)(0xD800 | c >> 10); c = 0xDC00 | (c & 0x3FF); } }
        if (!c) break;
        w[n++] = (WCHAR)c;
    }
    w[n] = 0;
    return n;
}
#ifdef REXPRI_UNDER
static int rexp_mapname(const REXPRI *p, char *b, int cb)          /* the name of its map: the package it was made for */
{
    DWORD i, o, len, un, nn, k; char id[16]; b[0] = 0; if (!p->b) return 0;
    for (i = 0; i < RP2(24); i++) if ((o = rexp_sec(p, i, id, &len)) != 0 && !memcmp(id, "[mrm_hschema", 12)) { un = RP2(o + 2); nn = RP2(o + 4); if (id[12] == 'e') o += 16; o += 28 + un * 2; for (k = 0; k < nn && (int)k < cb - 1; k++) b[k] = (char)RP2(o + k * 2); b[k] = 0; return b[0] != 0; }
    return 0;
}
/* what stands below a name, one after the other: "Resources/okButton" gives "Content", "[using:...]ToolTipService/ToolTip" ...; at: 0 to begin with, then what it has given; 0: no more */
static DWORD rexp_under(const REXPRI *p, const WCHAR *path, DWORD at, char *rest, int cr)
{
    DWORD i, o, len, sec = at >> 20, from = at & 0xFFFFF; char id[16];
    if (!p->b) return 0;
    for (i = sec; i < RP2(24) && i < 0xFFF; i++, from = 0) {
        DWORD n, ns, ni, uni, asc, t, k, q, un, nn, hx = 0, end; int L;
        if ((o = rexp_sec(p, i, id, &len)) == 0 || memcmp(id, "[mrm_hschema", 12)) continue;
        end = o + len; un = RP2(o + 2); nn = RP2(o + 4); if (id[12] == 'e') { hx = !memcmp(p->b + o + 8, "[def_hnamesx]", 13); o += 16; }
        o += 8 + 20 + (un + nn) * 2 + 2; if (o + 28 > end) continue;
        n = RP4(o + 4); ns = RP4(o + 8); ni = RP4(o + 12); uni = RP4(o + 16); t = o + (hx ? 28 : 24);
        if (n > 0x40000UL || ns > n || ni > n || t + n * 12 + ns * 8 + ni * 2 > end) continue;
        asc = t + n * 12 + ns * 8 + ni * 2; { DWORD u = asc; asc = u + uni * 2; uni = u; }
        for (L = 0; path[L]; L++) ;
        for (k = from; k < n; k++) {
            WCHAR b[300]; int w = 299, depth, ok = 1; const BYTE *e = p->b + t + k * 12; if (e[7] & 0x10) continue; b[w] = 0;
            for (q = k, depth = 0; depth < 40; depth++) {
                const BYTE *f = p->b + t + q * 12; DWORD a = *(const WORD *)(f + 8) | (DWORD)(f[7] & 15) << 16, up = *(const WORD *)f; int as = (f[7] & 0x20) != 0, m, c; if (up >= n) { ok = 0; break; } if (up == q || !*(const WORD *)(f + 2)) break;
                o = (as ? asc : uni) + (as ? a : a * 2); for (m = 0; (c = as ? (o + m < p->n ? p->b[o + m] : 0) : (int)RP2(o + m * 2)) != 0; m++) ; if (w - m - 1 < 0) { ok = 0; break; }
                if (w != 299) b[--w] = '/'; while (m > 0) { m--; b[--w] = (WCHAR)(as ? p->b[o + m] : RP2(o + m * 2)); } q = up;
            }
            if (!ok) continue; for (q = 0; q < (DWORD)L && rexp_low(b[w + q]) == rexp_low(path[q]); q++) ; if (q < (DWORD)L || b[w + L] != '/') continue;
            for (q = 0; q < (DWORD)cr - 1 && b[w + L + 1 + q]; q++) rest[q] = (char)b[w + L + 1 + q]; rest[q] = 0; return i << 20 | (k + 1);
        }
    }
    return 0;
}
#endif
#endif
