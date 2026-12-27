/*
 * RetroExtender - REXSHIM: icons Program Manager can take on Windows NT 3.1.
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
 * NT 3.1's USER server sizes an icon's colour table as 1 << biBitCount for
 * every depth: a 24-bit icon gives 2^24 entries, the copy runs off the end
 * of the resource and CSRSS stops with an access violation (measured with
 * gdb: winsrv.dll+0x6E191 "rep movsd" of 0x04000028 bytes, when Program
 * Manager took the icon of HxD 2.5, which has only one 32x32 24-bit icon;
 * every program on the desktop then lost its USER connection).  Icons in
 * PNG form are not read there at all.
 *
 * Icons of 8 bits per pixel are taken but drawn as noise by Program Manager
 * on the 16-colour display (measured: the Firefox and the first Notepad++
 * items on NT 3.1).
 *
 * rexsh_safe_icon() looks at the icon a shell link names.  If that icon
 * group has an image of up to 4 bits per pixel the file is used as it is;
 * otherwise a 16-colour 32x32 icon file is made from its best image in
 * <REXDATA>\ICONS and named instead.
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"

#define REXAPI
int rexsh_folder_fallback(int csidl, int create, char *out);   /* shimapi10.c */
BYTE *rexsh_png_bgra(const BYTE *p, DWORD n, int *pw, int *ph); /* shimapi86.c */
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);

typedef struct { const BYTE *b; DWORD n; const IMAGE_SECTION_HEADER *sec; int nsec; DWORD rsrc; } PE92;

static const BYTE *at92(const PE92 *p, DWORD rva, DWORD len)
{
    int i;
    for (i = 0; i < p->nsec; i++) {
        const IMAGE_SECTION_HEADER *s = p->sec + i;
        DWORD sz = s->Misc.VirtualSize > s->SizeOfRawData ? s->Misc.VirtualSize : s->SizeOfRawData;
        if (rva >= s->VirtualAddress && rva - s->VirtualAddress < sz) {
            DWORD off = s->PointerToRawData + (rva - s->VirtualAddress);
            if (off > p->n || len > p->n - off) return NULL;
            return p->b + off;
        }
    }
    return NULL;
}
static int open92(PE92 *p, const BYTE *b, DWORD n)
{
    const IMAGE_NT_HEADERS *nt; DWORD e;
    if (n < 0x40 || b[0] != 'M' || b[1] != 'Z') return 0;
    e = *(const DWORD *)(b + 0x3C);
    if (e > n - sizeof(IMAGE_NT_HEADERS)) return 0;
    nt = (const IMAGE_NT_HEADERS *)(b + e);
    if (nt->Signature != IMAGE_NT_SIGNATURE || nt->OptionalHeader.NumberOfRvaAndSizes <= 2) return 0;
    p->b = b; p->n = n;
    p->sec = (const IMAGE_SECTION_HEADER *)((const BYTE *)&nt->OptionalHeader + nt->FileHeader.SizeOfOptionalHeader);
    p->nsec = nt->FileHeader.NumberOfSections;
    if ((const BYTE *)(p->sec + p->nsec) > b + n) return 0;
    p->rsrc = nt->OptionalHeader.DataDirectory[2].VirtualAddress;
    return p->rsrc != 0;
}
/* one level of the resource tree: entry k (k >= 0) or the entry with id -k-1 */
static const IMAGE_RESOURCE_DIRECTORY_ENTRY *ent92(const PE92 *p, DWORD dirrva, int k, int *count)
{
    const IMAGE_RESOURCE_DIRECTORY *d = (const IMAGE_RESOURCE_DIRECTORY *)at92(p, dirrva, sizeof *d);
    const IMAGE_RESOURCE_DIRECTORY_ENTRY *e; int n, i;
    if (!d) return NULL;
    n = d->NumberOfNamedEntries + d->NumberOfIdEntries;
    if (count) *count = n;
    e = (const IMAGE_RESOURCE_DIRECTORY_ENTRY *)at92(p, dirrva + sizeof *d, (DWORD)n * sizeof *e);
    if (!e) return NULL;
    if (k >= 0) return k < n ? e + k : NULL;
    for (i = 0; i < n; i++) if (!(e[i].Name & 0x80000000UL) && (int)(e[i].Name & 0xFFFF) == -k - 1) return e + i;
    return NULL;
}
/* type, then name (entry or id), first language: the data and its size */
static const BYTE *res92(const PE92 *p, int type, int name, DWORD *len)
{
    const IMAGE_RESOURCE_DIRECTORY_ENTRY *e; const IMAGE_RESOURCE_DATA_ENTRY *d;
    e = ent92(p, p->rsrc, -type - 1, NULL);
    if (!e || !(e->OffsetToData & 0x80000000UL)) return NULL;
    e = ent92(p, p->rsrc + (e->OffsetToData & 0x7FFFFFFFUL), name, NULL);
    if (!e || !(e->OffsetToData & 0x80000000UL)) return NULL;
    e = ent92(p, p->rsrc + (e->OffsetToData & 0x7FFFFFFFUL), 0, NULL);
    if (!e || (e->OffsetToData & 0x80000000UL)) return NULL;
    d = (const IMAGE_RESOURCE_DATA_ENTRY *)at92(p, p->rsrc + e->OffsetToData, sizeof *d);
    if (!d) return NULL;
    *len = d->Size;
    return at92(p, d->OffsetToData, d->Size);
}

/* an icon image (DIB of 16, 24 or 32 bits, or PNG) -> 32x32 BGRA */
static int img92(const BYTE *r, DWORD n, BYTE *out)
{
    int w, h, x, y, sx, sy;
    if (n >= 8 && r[0] == 0x89 && r[1] == 'P' && r[2] == 'N' && r[3] == 'G') {
        BYTE *px = rexsh_png_bgra(r, n, &w, &h);
        if (!px) return 0;
        for (y = 0; y < 32; y++) for (x = 0; x < 32; x++) {
            sx = x * w / 32; sy = y * h / 32;
            CopyMemory(out + (y * 32 + x) * 4, px + ((DWORD)sy * w + sx) * 4, 4);
        }
        HeapFree(GetProcessHeap(), 0, px);
        return 1;
    } else {
        const BITMAPINFOHEADER *bh = (const BITMAPINFOHEADER *)r;
        DWORD xs, as, need; const BYTE *xr, *ar, *ctab = NULL; int bpp, anyalpha = 0;
        DWORD gm = 0x03E0;
        if (n < sizeof *bh || bh->biSize < 40) return 0;
        w = bh->biWidth; h = bh->biHeight / 2; bpp = bh->biBitCount;
        if (w <= 0 || h <= 0 || w > 1024 || h > 1024 || (bpp != 8 && bpp != 16 && bpp != 24 && bpp != 32)) return 0;
        xr = r + bh->biSize;
        if (bh->biCompression == BI_BITFIELDS) {
            if (n < bh->biSize + 12) return 0;
            gm = ((const DWORD *)xr)[1]; xr += 12;
        } else if (bh->biCompression != BI_RGB) return 0;
        if (bpp == 8) {                                   /* colour table */
            DWORD nc = bh->biClrUsed ? bh->biClrUsed : 256;
            if (nc > 256 || n < bh->biSize + nc * 4) return 0;
            ctab = xr; xr += nc * 4;
        }
        xs = (((DWORD)w * bpp + 31) / 32) * 4; as = (((DWORD)w + 31) / 32) * 4;
        need = (DWORD)(xr - r) + xs * h;
        if (n < need) return 0;
        ar = n >= need + as * h ? xr + xs * h : NULL;
        if (bpp == 32) for (y = 0; y < h && !anyalpha; y++) for (x = 0; x < w; x++) if (xr[y * xs + x * 4 + 3]) { anyalpha = 1; break; }
        for (y = 0; y < 32; y++) for (x = 0; x < 32; x++) {
            const BYTE *s; BYTE *d = out + (y * 32 + x) * 4; int a = 255;
            sx = x * w / 32; sy = h - 1 - y * h / 32;           /* bottom-up */
            s = xr + (DWORD)sy * xs;
            if (bpp == 16) {                                /* 5-5-5, or 5-6-5 by bit fields */
                DWORD v = s[sx * 2] | ((DWORD)s[sx * 2 + 1] << 8);
                if (gm == 0x07E0) {
                    d[2] = (BYTE)((v >> 11 & 31) * 255 / 31); d[1] = (BYTE)((v >> 5 & 63) * 255 / 63);
                } else {
                    d[2] = (BYTE)((v >> 10 & 31) * 255 / 31); d[1] = (BYTE)((v >> 5 & 31) * 255 / 31);
                }
                d[0] = (BYTE)((v & 31) * 255 / 31);
            } else if (bpp == 8) {
                const BYTE *q = ctab + s[sx] * 4;
                d[0] = q[0]; d[1] = q[1]; d[2] = q[2];
            } else {
                int bp = bpp / 8;
                d[0] = s[sx * bp]; d[1] = s[sx * bp + 1]; d[2] = s[sx * bp + 2];
                if (bpp == 32 && anyalpha) a = s[sx * 4 + 3];
            }
            if (!(bpp == 32 && anyalpha) && ar && (ar[(DWORD)sy * as + sx / 8] & (0x80 >> (sx & 7)))) a = 0;
            d[3] = (BYTE)a;
        }
        return 1;
    }
}

/* the 16 colours of the VGA palette (R, G, B), which NT 3.1 draws icons in */
static const BYTE vga92[16][3] = {
    {0,0,0}, {128,0,0}, {0,128,0}, {128,128,0}, {0,0,128}, {128,0,128}, {0,128,128}, {192,192,192},
    {128,128,128}, {255,0,0}, {0,255,0}, {255,255,0}, {0,0,255}, {255,0,255}, {0,255,255}, {255,255,255}
};
static BYTE near92(int r, int g, int b)
{
    int i, best = 0; long bd = 0x7FFFFFFFL;
    for (i = 0; i < 16; i++) {
        long dr = r - vga92[i][0], dg = g - vga92[i][1], db = b - vga92[i][2];
        long d = dr * dr * 3 + dg * dg * 4 + db * db * 2;
        if (d < bd) { bd = d; best = i; }
    }
    return (BYTE)best;
}

static int write92(const char *path, const BYTE *bgra)
{
    /* ICONDIR 6 + entry 16 + BITMAPINFOHEADER 40 + 16 colours 64 + XOR 32x32x4 bits 512 + AND 128 */
    BYTE *f; DWORD sz = 6 + 16 + 40 + 64 + 512 + 128, wr; HANDLE h; int x, y, i, ok;
    BITMAPINFOHEADER *bh; BYTE *pal, *xr, *ar;
    f = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sz);
    if (!f) return 0;
    f[2] = 1; f[4] = 1;                                   /* ICONDIR: type 1, one image */
    f[6] = 32; f[7] = 32; f[8] = 16; f[10] = 1; f[12] = 4;    /* 32x32, 16 colours, planes 1, 4 bits */
    *(DWORD *)(f + 14) = sz - 22; *(DWORD *)(f + 18) = 22;
    bh = (BITMAPINFOHEADER *)(f + 22);
    bh->biSize = 40; bh->biWidth = 32; bh->biHeight = 64; bh->biPlanes = 1; bh->biBitCount = 4;
    bh->biSizeImage = 512 + 128;
    pal = f + 62; xr = pal + 64; ar = xr + 512;
    for (i = 0; i < 16; i++) { pal[i * 4] = vga92[i][2]; pal[i * 4 + 1] = vga92[i][1]; pal[i * 4 + 2] = vga92[i][0]; }
    for (y = 0; y < 32; y++) for (x = 0; x < 32; x++) {
        const BYTE *s = bgra + ((31 - y) * 32 + x) * 4;    /* rows bottom-up */
        BYTE c;
        if (s[3] < 128) { c = 0; ar[y * 4 + x / 8] |= (BYTE)(0x80 >> (x & 7)); }
        else c = near92(s[2], s[1], s[0]);
        xr[y * 16 + x / 2] |= (BYTE)((x & 1) ? c : (c << 4));
    }
    h = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    ok = h != INVALID_HANDLE_VALUE && WriteFile(h, f, sz, &wr, NULL) && wr == sz;
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    HeapFree(GetProcessHeap(), 0, f);
    return ok;
}

/* path (ANSI, cap bytes) and *idx name the icon a link shows; on NT 3.1 an
 * icon group with no image of up to 8 bits is replaced by an icon file of
 * REXSHIM's.  1: path and *idx changed. */
int rexsh_safe_icon(char *path, int cap, int *idx)
{
    DWORD v = GetVersion(), n = 0, glen = 0; HANDLE fh, mh = NULL; const BYTE *b = NULL, *g;
    PE92 p; int i, cnt, best = -1, bestd = 1 << 30, done = 0, safe = 0;
    BYTE *px = NULL;
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3 || HIBYTE(LOWORD(v)) > 10) return 0;
    fh = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (fh == INVALID_HANDLE_VALUE) return 0;
    n = GetFileSize(fh, NULL);
    if (n != 0xFFFFFFFFUL && n > 0x40) mh = CreateFileMappingA(fh, NULL, PAGE_READONLY, 0, 0, NULL);
    if (mh) b = (const BYTE *)MapViewOfFile(mh, FILE_MAP_READ, 0, 0, 0);
    if (b && open92(&p, b, n)) {
        g = res92(&p, 14, *idx >= 0 ? *idx : 0, &glen);   /* the idx-th icon group */
        if (g && glen >= 6) {
            cnt = *(const WORD *)(g + 4);
            for (i = 0; i < cnt && 6 + (DWORD)(i + 1) * 14 <= glen; i++) {
                const BYTE *e = g + 6 + i * 14; DWORD rl = 0;
                const BYTE *r = res92(&p, 3, -(int)*(const WORD *)(e + 12) - 1, &rl);
                int w = e[0] ? e[0] : 256, d;
                if (!r || rl < 40) continue;
                if (!(r[0] == 0x89 && r[1] == 'P') && ((const BITMAPINFOHEADER *)r)->biBitCount <= 4) { safe = 1; break; }
                d = w >= 32 ? (w - 32) : (32 - w) * 4;
                if (d < bestd) { bestd = d; best = i; }
            }
            if (!safe && best >= 0) {
                const BYTE *e = g + 6 + best * 14; DWORD rl = 0;
                const BYTE *r = res92(&p, 3, -(int)*(const WORD *)(e + 12) - 1, &rl);
                px = (BYTE *)HeapAlloc(GetProcessHeap(), 0, 32 * 32 * 4);
                if (r && px && img92(r, rl, px)) {
                    char out[MAX_PATH], nm[16]; const char *s; int k;
                    DWORD hsh = 5381;
                    for (s = path; *s; s++) hsh = hsh * 33 + (BYTE)CharUpperA((LPSTR)(ULONG_PTR)(BYTE)*s);
                    if (rexsh_folder_fallback(0x28, 1, out) && lstrlenA(out) + 24 < MAX_PATH) {
                        lstrcatA(out, "\\ICONS"); CreateDirectoryA(out, NULL);
                        wsprintfA(nm, "\\%08lX.ICO", (unsigned long)(hsh ^ (DWORD)*idx));
                        lstrcatA(out, nm);
                        if (write92(out, px) && lstrlenA(out) < cap) {
                            k = lstrlenA(out); CopyMemory(path, out, (DWORD)k + 1); *idx = 0; done = 1;
                            rexsh_trace("shell link: 16-colour icon made for NT 3.1", out, 0, 0);
                        }
                    }
                }
            }
        }
    }
    if (px) HeapFree(GetProcessHeap(), 0, px);
    if (b) UnmapViewOfFile(b);
    if (mh) CloseHandle(mh);
    CloseHandle(fh);
    return done;
}
