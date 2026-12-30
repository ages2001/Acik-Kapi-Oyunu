/* rexicon.h - a program's own icon as an .ICO that Program Manager can read
 * RetroExtender - a project of the Retro Driver Consortium
 * Initial development by ages2001.  GNU GPL version 2.
 *
 * Program Manager (Windows NT 3.x) shows the MS-DOS icon for a program whose
 * icons have 32 bits a pixel, on screens with more than 256 colours.  The
 * first icon group of the program is read from the file (the program is not
 * loaded) and written as 32 x 32 in 16 colours: its own 16 colour picture
 * where it has one, else the nearest colours of the best other one.
 * rex_icon_file2: icon ix of the file as ExtractIcon counts them (negative:
 * the resource's number), or of an .ICO file. */
#ifndef REXICON_H
#define REXICON_H
typedef struct { const BYTE *b; DWORD n, rs, rn; } RXI;          /* the file, its resources (file offset, length) */
#define RXW(p) (*(const WORD *)(p))
#define RXD(p) (*(const DWORD *)(p))
/* entry of a resource directory (offset in the resources): by id, or the first (id 0) */
static DWORD rxi_find(const RXI *x, DWORD dir, DWORD id)
{
    const BYTE *d; DWORD i, k;
    dir &= 0x7FFFFFFFUL; if (dir + 16 > x->rn) return 0;
    d = x->b + x->rs + dir; k = (DWORD)RXW(d + 12) + RXW(d + 14);
    for (i = 0; i < k && dir + 24 + 8 * i <= x->rn; i++) if (!id || RXD(d + 16 + 8 * i) == id) return RXD(d + 20 + 8 * i);
    return 0;
}
/* the number of the nth entry (0: none, or a name) */
static DWORD rxi_nth(const RXI *x, DWORD dir, DWORD nth)
{
    const BYTE *d; DWORD k;
    dir &= 0x7FFFFFFFUL; if (dir + 16 > x->rn) return 0;
    d = x->b + x->rs + dir; k = (DWORD)RXW(d + 12) + RXW(d + 14);
    if (nth >= k || dir + 24 + 8 * nth > x->rn || (RXD(d + 16 + 8 * nth) & 0x80000000UL)) return 0;
    return RXD(d + 16 + 8 * nth);
}
/* the data of type/id: its file offset, 0: none */
static DWORD rxi_data(const RXI *x, DWORD type, DWORD id, const BYTE *sec, WORD ns, DWORD *len)
{
    DWORD e = rxi_find(x, 0, type), rva; WORD i;
    if (!(e & 0x80000000UL) || !((e = rxi_find(x, e, id)) & 0x80000000UL)) return 0;
    e = rxi_find(x, e, 0); if (!e || (e & 0x80000000UL) || e + 8 > x->rn) return 0;
    rva = RXD(x->b + x->rs + e); *len = RXD(x->b + x->rs + e + 4);
    for (i = 0; i < ns; i++, sec += 40) {
        DWORD v = RXD(sec + 12), n = RXD(sec + 16), o = RXD(sec + 20);
        if (rva >= v && rva - v < n && *len <= n - (rva - v) && o + n <= x->n && o + n >= o) return o + (rva - v);
    }
    return 0;
}
static const BYTE rxi_pal[16][3] = { {0,0,0},{0,0,128},{0,128,0},{0,128,128},{128,0,0},{128,0,128},{128,128,0},{128,128,128},
    {192,192,192},{0,0,255},{0,255,0},{0,255,255},{255,0,0},{255,0,255},{255,255,0},{255,255,255} };          /* blue, green, red are stored */
static int rxi_near(int r, int g, int b)
{
    /* how strong and how bright a colour is counts too: by distance alone orange became grey (Firefox) */
    int i, k = 0, hi = r > g ? (r > b ? r : b) : (g > b ? g : b), lo = r < g ? (r < b ? r : b) : (g < b ? g : b); long best = 0x7FFFFFFFL;
    for (i = 0; i < 16; i++) {
        const BYTE *p = rxi_pal[i]; int ph = p[0] > p[1] ? (p[0] > p[2] ? p[0] : p[2]) : (p[1] > p[2] ? p[1] : p[2]), pl = p[0] < p[1] ? (p[0] < p[2] ? p[0] : p[2]) : (p[1] < p[2] ? p[1] : p[2]);
        long dr = r - p[0], dg = g - p[1], db = b - p[2], ds = (hi - lo) - (ph - pl), dv = hi - ph, d = 3 * dr * dr + 6 * dg * dg + db * db + 2 * ds * ds + 2 * dv * dv;
        if (d < best) { best = d; k = i; }
    }
    return k;
}
/* 1: ico was written */
static int rex_icon_file2(const char *exe, int ix, const char *ico)
{
    HANDLE h, m = NULL; const BYTE *b = NULL; RXI x; int ok = 0;
    h = CreateFileA(exe, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    x.n = GetFileSize(h, NULL);
    if (x.n != 0xFFFFFFFFUL && x.n > 0x200) m = CreateFileMappingA(h, NULL, PAGE_READONLY, 0, 0, NULL);
    if (m) b = (const BYTE *)MapViewOfFile(m, FILE_MAP_READ, 0, 0, 0);
    x.b = b; x.rs = x.rn = 0;
    if (b && x.n > 100 && (RXD(b) == 0x00010000UL || (b[0] == 'M' && b[1] == 'Z' && RXD(b + 60) < x.n - 0x200 && RXD(b + RXD(b + 60)) == 0x4550UL))) {
        int isico = b[0] != 'M', es = isico ? 16 : 14;                               /* (an .ICO: the same list, the picture's place in the file instead of its number) */
        const BYTE *pe = isico ? b : b + RXD(b + 60), *opt = pe + 24, *sec = opt + (isico ? 0 : RXW(pe + 20)), *s = sec; WORD ns = isico ? 0 : RXW(pe + 6), i;
        DWORD rr = isico ? 0 : RXD(opt + (RXW(opt) == 0x20B ? 112 : 96) + 16), len = isico ? x.n : 0, g = 0, id = 0;
        if (!isico && (DWORD)(sec - b) + 40UL * ns <= x.n)
            for (i = 0; i < ns; i++, s += 40) if (rr && rr >= RXD(s + 12) && rr - RXD(s + 12) < RXD(s + 16) && RXD(s + 20) + RXD(s + 16) <= x.n) { x.rs = RXD(s + 20) + rr - RXD(s + 12); x.rn = RXD(s + 16) - (rr - RXD(s + 12)); }
        if (x.rs) {
            if (ix < 0) id = (DWORD)-ix;
            else if (ix > 0) { DWORD e = rxi_find(&x, 0, 14); id = e & 0x80000000UL ? rxi_nth(&x, e, (DWORD)ix) : 0; }
            if (!ix || id) g = rxi_data(&x, 14 /* RT_GROUP_ICON */, id, sec, ns, &len);
        }
        if ((g || isico) && len >= 20) {
            DWORD best = 0, bl = 0; int bs = 0; WORD k = RXW(b + g + 4);
            for (i = 0; i < k && 6 + (DWORD)es * (i + 1) <= len; i++) {
                const BYTE *e = b + g + 6 + es * i; DWORD l = 0, o; int sc, w, bpp;
                if (isico) { o = RXD(e + 12); l = RXD(e + 8); if (o > x.n || l > x.n - o) o = 0; } else o = rxi_data(&x, 3 /* RT_ICON */, RXW(e + 12), sec, ns, &l);
                if (!o || l < 48 || RXD(b + o) != 40) continue;                       /* (a PNG) */
                w = (int)RXD(b + o + 4); bpp = RXW(b + o + 14);
                if (w < 16 || w > 256 || (bpp != 4 && bpp != 8 && bpp != 24 && bpp != 32) || (int)RXD(b + o + 8) != 2 * w) continue;
                if (40UL + (bpp <= 8 ? 4UL << bpp : 0) + (DWORD)((w * bpp + 31) / 32 * 4 + (w + 31) / 32 * 4) * w > l) continue;
                sc = (w == 32 ? 100 : w == 48 ? 60 : w == 64 ? 50 : w > 32 ? 40 : 20) + (bpp == 4 ? 9 : bpp == 32 ? 8 : bpp == 24 ? 6 : 5);
                if (sc > bs) { bs = sc; best = o; bl = l; }
            }
            if (best && bl) {
                static BYTE f[22 + 40 + 64 + 512 + 128]; const BYTE *p = b + best; int w = (int)RXD(p + 4), bpp = RXW(p + 14), xx, y, c, al = 0;
                const BYTE *pal = p + 40, *px = pal + (bpp <= 8 ? 4 << bpp : 0), *mk; int st = (w * bpp + 31) / 32 * 4, ms = (w + 31) / 32 * 4; HANDLE t; DWORD n;
                mk = px + st * w; ZeroMemory(f, sizeof f);
                if (bpp == 32) for (c = 0; c < w * w && !al; c++) al = px[4 * c + 3] != 0;      /* (32 bits without any: the mask alone counts) */
                f[2] = 1; f[4] = 1; f[6] = f[7] = 32; f[8] = 16; f[10] = 1; f[12] = 4; *(DWORD *)(f + 14) = sizeof f - 22; f[18] = 22;
                f[22] = 40; f[26] = 32; f[30] = 64; f[34] = 1; f[36] = 4; *(DWORD *)(f + 42) = 512 + 128;
                for (c = 0; c < 16; c++) { f[62 + 4 * c] = rxi_pal[c][2]; f[63 + 4 * c] = rxi_pal[c][1]; f[64 + 4 * c] = rxi_pal[c][0]; }
                for (y = 0; y < 32; y++) for (xx = 0; xx < 32; xx++) {
                    int sx0 = xx * w / 32, sx1 = (xx + 1) * w / 32, sy0 = y * w / 32, sy1 = (y + 1) * w / 32, sx, sy, cnt = 0, all = 0; long r = 0, gg = 0, bb = 0;
                    if (sx1 <= sx0) sx1 = sx0 + 1;
                    if (sy1 <= sy0) sy1 = sy0 + 1;
                    for (sy = sy0; sy < sy1; sy++) for (sx = sx0; sx < sx1; sx++) {
                        const BYTE *q = px + st * sy, *z; int clear; all++;
                        clear = (mk[ms * sy + (sx >> 3)] >> (7 - (sx & 7))) & 1;
                        if (bpp == 32) { z = q + 4 * sx; if (al && z[3] < 128) clear = 1; }
                        else if (bpp == 24) z = q + 3 * sx;
                        else if (bpp == 8) z = pal + 4 * q[sx];
                        else z = pal + 4 * ((q[sx >> 1] >> (sx & 1 ? 0 : 4)) & 15);
                        if (!clear) { cnt++; bb += z[0]; gg += z[1]; r += z[2]; }
                    }
                    if (cnt * 2 < all || !cnt) { f[22 + 40 + 64 + 512 + 4 * y + (xx >> 3)] |= (BYTE)(0x80 >> (xx & 7)); continue; }
                    c = rxi_near((int)(r / cnt), (int)(gg / cnt), (int)(bb / cnt));
                    f[22 + 40 + 64 + 16 * y + (xx >> 1)] |= (BYTE)(xx & 1 ? c : c << 4);
                }
                t = CreateFileA(ico, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
                if (t != INVALID_HANDLE_VALUE) { ok = WriteFile(t, f, sizeof f, &n, NULL) && n == sizeof f; CloseHandle(t); }
            }
        }
    }
    if (b) UnmapViewOfFile((LPVOID)b);
    if (m) CloseHandle(m);
    CloseHandle(h);
    return ok;
}
#ifndef REXICON_ONLY2
static int rex_icon_file(const char *exe, const char *ico) { return rex_icon_file2(exe, 0, ico); }
#endif
#ifdef REXICON_WHOLE
/* the whole icon as it is, every size and depth, but no PNG (Windows before Vista reads none): Explorer of Windows 2000 finds no icon in an x64 program.  1: written */
static int rex_icon_whole(const char *exe, int ix, const char *ico)
{
    HANDLE h, m = NULL, t; const BYTE *b = NULL; RXI x; int ok = 0; DWORD n;
    h = CreateFileA(exe, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); if (h == INVALID_HANDLE_VALUE) return 0;
    x.n = GetFileSize(h, NULL); if (x.n != 0xFFFFFFFFUL && x.n > 0x400) m = CreateFileMappingA(h, NULL, PAGE_READONLY, 0, 0, NULL); if (m) b = (const BYTE *)MapViewOfFile(m, FILE_MAP_READ, 0, 0, 0);
    x.b = b; x.rs = x.rn = 0;
    if (b && b[0] == 'M' && b[1] == 'Z' && RXD(b + 60) < x.n - 0x200 && RXD(b + RXD(b + 60)) == 0x4550UL) {
        const BYTE *pe = b + RXD(b + 60), *opt = pe + 24, *sec = opt + RXW(pe + 20), *s = sec; WORD ns = RXW(pe + 6), i, k, c = 0; DWORD rr = RXD(opt + (RXW(opt) == 0x20B ? 112 : 96) + 16), len = 0, g = 0, id = 0, off[32], sz[32], at; WORD en[32];
        if ((DWORD)(sec - b) + 40UL * ns <= x.n) for (i = 0; i < ns; i++, s += 40) if (rr && rr >= RXD(s + 12) && rr - RXD(s + 12) < RXD(s + 16) && RXD(s + 20) + RXD(s + 16) <= x.n) { x.rs = RXD(s + 20) + rr - RXD(s + 12); x.rn = RXD(s + 16) - (rr - RXD(s + 12)); }
        if (x.rs) { if (ix < 0) id = (DWORD)-ix; else if (ix > 0) { DWORD e = rxi_find(&x, 0, 14); id = e & 0x80000000UL ? rxi_nth(&x, e, (DWORD)ix) : 0; } if (!ix || id) g = rxi_data(&x, 14, id, sec, ns, &len); }
        if (g && len >= 20) {
            k = RXW(b + g + 4); for (i = 0; i < k && c < 32 && 6 + 14UL * (i + 1) <= len; i++) { DWORD l = 0, o = rxi_data(&x, 3, RXW(b + g + 6 + 14 * i + 12), sec, ns, &l); if (o && l > 48 && RXD(b + o) == 40) { off[c] = o; sz[c] = l; en[c++] = i; } }
            t = c ? CreateFileA(ico, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL) : INVALID_HANDLE_VALUE;
            if (t != INVALID_HANDLE_VALUE) {
                BYTE f[16]; ZeroMemory(f, 6); f[2] = 1; f[4] = (BYTE)c; ok = WriteFile(t, f, 6, &n, NULL) && n == 6; at = 6 + 16UL * c;
                for (i = 0; ok && i < c; i++) { CopyMemory(f, b + g + 6 + 14 * en[i], 12); *(DWORD *)(f + 8) = sz[i]; *(DWORD *)(f + 12) = at; at += sz[i]; ok = WriteFile(t, f, 16, &n, NULL) && n == 16; }
                for (i = 0; ok && i < c; i++) {
                    /* before Windows XP nobody looks at the alpha channel: what it makes invisible goes into the mask (Firefox's leave that empty) */
                    DWORD v = GetVersion(); const BYTE *p = b + off[i]; BYTE *q = NULL; int w = (int)RXD(p + 4), xx, yy, any = 0, ms = (w + 31) / 32 * 4;
                    if (RXW(p + 14) == 32 && w > 0 && w <= 256 && RXD(p + 8) == 2UL * w && 40UL + 4UL * w * w + (DWORD)ms * w <= sz[i] && ((v & 0x80000000UL) || LOWORD(v) == 5 || LOBYTE(LOWORD(v)) < 5)) q = (BYTE *)GlobalAlloc(GMEM_FIXED, sz[i]);
                    if (q) {
                        BYTE *px = q + 40, *mk = px + 4UL * w * w; CopyMemory(q, p, sz[i]); for (xx = 0; xx < w * w && !any; xx++) any = px[4 * xx + 3] != 0;
                        if (any) for (yy = 0; yy < w; yy++) for (xx = 0; xx < w; xx++) { BYTE *z = px + 4 * (yy * w + xx); if (z[3] < 128) { mk[ms * yy + (xx >> 3)] |= (BYTE)(0x80 >> (xx & 7)); z[0] = z[1] = z[2] = 0; } }
                    }
                    ok = WriteFile(t, q ? q : p, sz[i], &n, NULL) && n == sz[i]; if (q) GlobalFree((HGLOBAL)q);
                }
                CloseHandle(t); if (!ok) DeleteFileA(ico);
            }
        }
    }
    if (b) UnmapViewOfFile((LPVOID)b); if (m) CloseHandle(m); CloseHandle(h); return ok;
}
#endif
/* <home>\ICONS\<number made of the file's name and ix>.ICO; home without the last backslash */
static void rex_icon_name(const char *home, const char *file, int ix, char *out)
{
    const char *c; DWORD k = 2166136261UL;
    for (c = file; *c; c++) k = (k ^ (BYTE)(*c >= 'a' && *c <= 'z' ? *c - 32 : *c)) * 16777619UL;
    if (ix) k = (k ^ (DWORD)ix) * 16777619UL;
    wsprintfA(out, "%s\\ICONS", home); CreateDirectoryA(out, NULL);
    wsprintfA(out + lstrlenA(out), "\\%08lX.ICO", k);
}
#endif
