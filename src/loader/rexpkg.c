/*
 * rexpkg.c - REXLDR: packages of today's Windows (.appx, .msix, .appxbundle, .msixbundle)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   REXLDR X.APPX             asks, unpacks, makes the icons, starts the program
 *   REXLDR DIR\AppxManifest.xml  a folder that is already unpacked (copied
 *                             from another computer): makes the icons, starts
 *   REXLDR /UNPKG DIR         takes a program unpacked this way off again
 *   REXLDR /PKGQ X.APPX       without questions, does not start it
 *
 * A package is a ZIP file with an AppxManifest.xml.  On Windows 10 it is
 * unpacked to Program Files\WindowsApps; the frameworks it names (Visual C++
 * runtime, WinUI ...) are packages of their own there.  Here everything goes
 * into one folder, <drive>:\REXAPPS\<name>: the program's files, then the
 * files of the frameworks found beside the package or in its Dependencies
 * folder - the loader of an old Windows looks for DLLs beside the program.
 * Their manifests stay as REXDEP0.XML ..., their resources as REXDEP0.PRI ...
 *
 * An encrypted package (.eappx, .emsix ...) is not opened, and a package for
 * another processor is refused; both are said.  The signature is not checked
 * (and that is said in the trace): what was changed on the way shows itself
 * by the CRC of every file and the hashes of AppxBlockMap.xml are not used.
 */
#include <windows.h>
#include <string.h>
#include <stdlib.h>
#include "rex.h"
#include "rexstr.h"
#include "rexlegacy.h"
#include "../common/rexappx.h"
#include "../common/rexpri.h"
#include "../setup/rexshort.h"

void rexw_trace(const char *what, const char *detail, DWORD a, DWORD b);         /* rexldr.c */
void rexpk_begin(const char *line, const char *note); void rexpk_file(const char *n); void rexpk_pos(long d, long t); void rexpk_end(void); void rexpk_die(const char *msg);

/* ---- files: long names on every drive through REXSHIM.DLL ----------------------------- */
typedef HANDLE (WINAPI *P_CF)(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE); typedef BOOL (WINAPI *P_CD)(LPCWSTR, LPSECURITY_ATTRIBUTES);
static P_CF g_cf; static P_CD g_cd; static int g_9x;
static void files(const char *instdir)
{
    char f[MAX_PATH]; HMODULE m, k = GetModuleHandleA("KERNEL32.DLL");
    if (g_cf) return;
    g_9x = (GetVersion() & 0x80000000UL) != 0; rex_path_join(instdir, "REXSHIM.DLL", f, MAX_PATH);
    m = g_9x ? NULL : LoadLibraryA(f);
    g_cf = m ? (P_CF)GetProcAddress(m, "CreateFileW") : NULL; g_cd = m ? (P_CD)GetProcAddress(m, "CreateDirectoryW") : NULL;
    if (!g_cf) g_cf = (P_CF)GetProcAddress(k, "CreateFileW"); if (!g_cd) g_cd = (P_CD)GetProcAddress(k, "CreateDirectoryW");
}
static HANDLE wopen(const WCHAR *w)
{
    if (g_9x) { char a[MAX_PATH * 2]; WideCharToMultiByte(CP_ACP, 0, w, -1, a, sizeof a, NULL, NULL); return CreateFileA(a, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL); }
    return g_cf(w, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
}
static int wthere(const WCHAR *w)                       /* asked for the way it was made: long names on the FAT disks of NT 3.1 */
{
    HANDLE h; if (g_9x) { char a[MAX_PATH * 2]; WideCharToMultiByte(CP_ACP, 0, w, -1, a, sizeof a, NULL, NULL); return GetFileAttributesA(a) != 0xFFFFFFFFUL; }
    h = g_cf(w, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL); if (h == INVALID_HANDLE_VALUE) return 0; CloseHandle(h); return 1;
}
static void wdirs(WCHAR *w)                              /* every folder on the way to that file */
{
    int i;
    for (i = 3; w[i]; i++) if (w[i] == '\\') { w[i] = 0; if (g_9x) { char a[MAX_PATH * 2]; WideCharToMultiByte(CP_ACP, 0, w, -1, a, sizeof a, NULL, NULL); CreateDirectoryA(a, NULL); } else g_cd(w, NULL); w[i] = '\\'; }
}

/* ---- inflate (RFC 1951) from a file to a file or into memory ------------------------------- */
typedef struct {
    HANDLE in, out; BYTE *mem; DWORD memn; ULONGLONG left; BYTE ib[16384]; DWORD in_n, in_at; DWORD bits; int nb; int bad;
    BYTE win[32768]; DWORD wp, flushed; DWORD crc; ULONGLONG total;
} INF;
static DWORD g_crc[256];
static void crc_init(void) { DWORD i, k, c; if (g_crc[1]) return; for (i = 0; i < 256; i++) { c = i; for (k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320UL ^ (c >> 1) : c >> 1; g_crc[i] = c; } }
static int fill(INF *z)
{
    DWORD n = z->left > sizeof z->ib ? sizeof z->ib : (DWORD)z->left, got = 0;
    if (!n || !ReadFile(z->in, z->ib, n, &got, NULL) || !got) return 0;
    z->left -= got; z->in_n = got; z->in_at = 0;
    return 1;
}
static int nextb(INF *z) { if (z->in_at == z->in_n && !fill(z)) { z->bad = 1; return 0; } return z->ib[z->in_at++]; }
static DWORD getb(INF *z, int n) { DWORD v; while (z->nb < n) { z->bits |= (DWORD)nextb(z) << z->nb; z->nb += 8; if (z->bad) return 0; } v = z->bits & ((1UL << n) - 1); z->bits >>= n; z->nb -= n; return v; }
static void flush(INF *z)
{
    DWORD n = z->wp - z->flushed, i, c = z->crc, w; const BYTE *p = z->win + z->flushed;
    if (!n) return;
    for (i = 0; i < n; i++) c = g_crc[(c ^ p[i]) & 255] ^ (c >> 8);
    z->crc = c;
    if (z->mem) { if (z->total + n <= z->memn) memcpy(z->mem + (DWORD)z->total, p, n); else z->bad = 1; }
    else if (z->out && (!WriteFile(z->out, p, n, &w, NULL) || w != n)) z->bad = 2;       /* the disk is full */
    z->total += n; if (z->wp == sizeof z->win) z->wp = 0; z->flushed = z->wp;
}
#define PUT(z, b) { (z)->win[(z)->wp++] = (BYTE)(b); if ((z)->wp == sizeof (z)->win) flush(z); }
typedef struct { WORD count[16], sym[288]; } HUF;
static int build(HUF *h, const BYTE *len, int n)
{
    int i, left = 1; WORD off[16];
    memset(h->count, 0, sizeof h->count); for (i = 0; i < n; i++) h->count[len[i]]++;
    for (i = 1; i < 16; i++) { left = (left << 1) - h->count[i]; if (left < 0) return 0; }
    off[1] = 0; for (i = 1; i < 15; i++) off[i + 1] = (WORD)(off[i] + h->count[i]);
    for (i = 0; i < n; i++) if (len[i]) h->sym[off[len[i]]++] = (WORD)i;
    return 1;
}
static int sym(INF *z, const HUF *h)
{
    int code = 0, first = 0, index = 0, len, c;
    for (len = 1; len < 16; len++) {
        if (!z->nb) { z->bits = (DWORD)nextb(z); z->nb = 8; if (z->bad) return -1; }
        code |= (int)(z->bits & 1); z->bits >>= 1; z->nb--; c = h->count[len];
        if (code - c < first) return h->sym[index + (code - first)];
        index += c; first = (first + c) << 1; code <<= 1;
    }
    z->bad = 1;
    return -1;
}
static void codes(INF *z, const HUF *ll, const HUF *dd)
{
    static const WORD lb[] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 }, db[] = { 1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577 };
    static const BYTE le[] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 }, de[] = { 0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13 };
    for (;;) {
        int s = sym(z, ll), n; DWORD d, at;
        if (z->bad || s == 256) return;
        if (s < 256) { PUT(z, s); continue; }
        s -= 257; if (s >= 29) { z->bad = 1; return; }
        n = lb[s] + (int)getb(z, le[s]); s = sym(z, dd); if (s < 0 || s >= 30) { z->bad = 1; return; }
        d = db[s] + getb(z, de[s]); if (z->bad || (ULONGLONG)d > z->total + (z->wp - z->flushed)) { z->bad = 1; return; }
        at = (z->wp - d) & 32767; while (n--) { BYTE b = z->win[at]; at = (at + 1) & 32767; PUT(z, b); }
    }
}
static int inflate(INF *z)                               /* 1 done */
{
    static HUF ll, dd; BYTE len[320]; int last, type, i, n, nl, nd, k;
    do {
        last = (int)getb(z, 1); type = (int)getb(z, 2);
        if (type == 0) { z->bits = 0; z->nb = 0; n = nextb(z); n |= nextb(z) << 8; k = nextb(z); k |= nextb(z) << 8; if (n != (~k & 0xFFFF)) z->bad = 1; while (n-- && !z->bad) { int b = nextb(z); PUT(z, b); } }
        else if (type == 1) { for (i = 0; i < 144; i++) len[i] = 8; for (; i < 256; i++) len[i] = 9; for (; i < 280; i++) len[i] = 7; for (; i < 288; i++) len[i] = 8; build(&ll, len, 288); for (i = 0; i < 30; i++) len[i] = 5; build(&dd, len, 30); codes(z, &ll, &dd); }
        else if (type == 2) {
            static const BYTE ord[19] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };
            nl = (int)getb(z, 5) + 257; nd = (int)getb(z, 5) + 1; n = (int)getb(z, 4) + 4; memset(len, 0, sizeof len); for (i = 0; i < n; i++) len[ord[i]] = (BYTE)getb(z, 3);
            if (z->bad || nl > 286 || nd > 30 || !build(&ll, len, 19)) { z->bad = 1; break; }
            for (i = 0; i < nl + nd && !z->bad; ) { int s = sym(z, &ll), r, v = 0; if (s < 16) { len[i++] = (BYTE)s; continue; } if (s == 16) { if (!i) { z->bad = 1; break; } v = len[i - 1]; r = 3 + (int)getb(z, 2); } else if (s == 17) r = 3 + (int)getb(z, 3); else r = 11 + (int)getb(z, 7); if (i + r > nl + nd) { z->bad = 1; break; } while (r--) len[i++] = (BYTE)v; }
            if (z->bad || !build(&dd, len + nl, nd) || !build(&ll, len, nl)) { z->bad = 1; break; }
            codes(z, &ll, &dd);
        } else z->bad = 1;
        if ((z->total & 0xFFFFF) < 0x8000) rexpk_pos(-1, 0);
    } while (!last && !z->bad);
    flush(z);
    return !z->bad;
}

/* ---- ZIP ---------------------------------------------------------------------------------------- */
typedef struct { HANDLE h; ULONGLONG base, size; BYTE *dir; DWORD dirn; int n; char name[MAX_PATH]; } ZIP;        /* base: a package that lies inside a bundle */
typedef struct { ULONGLONG at, packed, size; DWORD crc; WORD method; const BYTE *name; int nl; } ZEN;
static int rd(HANDLE h, ULONGLONG at, void *p, DWORD n) { LONG hi = (LONG)(at >> 32); DWORD got = 0; SetLastError(0); if (SetFilePointer(h, (LONG)(DWORD)at, &hi, FILE_BEGIN) == 0xFFFFFFFFUL && GetLastError()) return 0; return ReadFile(h, p, n, &got, NULL) && got == n; }
#define W2(p) ((DWORD)(p)[0] | (DWORD)(p)[1] << 8)
#define W4(p) (W2(p) | W2((p) + 2) << 16)
#define W8(p) ((ULONGLONG)W4(p) | (ULONGLONG)W4((p) + 4) << 32)
static int zopen(ZIP *z, HANDLE h, ULONGLONG base, ULONGLONG size)
{
    BYTE *b; DWORD n = size > 65600 + 76 ? 65600 + 76 : (DWORD)size, i; ULONGLONG at, dn; int ok = 0;
    memset(z, 0, sizeof *z); z->h = h; z->base = base; z->size = size; if (size < 22 || (b = (BYTE *)malloc(n)) == NULL) return 0;
    if (rd(h, base + size - n, b, n)) for (i = n - 22; ; i--) {
        if (W4(b + i) == 0x06054B50UL) {
            z->n = (int)W2(b + i + 10); dn = W4(b + i + 12); at = W4(b + i + 16);
            if (i >= 20 && W4(b + i - 20) == 0x07064B50UL) { BYTE e[56]; if (rd(h, base + W8(b + i - 20 + 8), e, 56) && W4(e) == 0x06064B50UL) { z->n = (int)W8(e + 32); dn = W8(e + 40); at = W8(e + 48); } }          /* ZIP64: MakeAppx writes it always */
            if (dn < 0x4000000 && (z->dir = (BYTE *)malloc((DWORD)dn + 4)) != NULL && rd(h, base + at, z->dir, (DWORD)dn)) { z->dirn = (DWORD)dn; ok = 1; }
            break;
        }
        if (!i) break;
    }
    free(b);
    return ok;
}
static int znext(const ZIP *z, DWORD *at, ZEN *e)
{
    const BYTE *p = z->dir + *at, *x, *xe;
    if (*at + 46 > z->dirn || W4(p) != 0x02014B50UL) return 0;
    e->method = (WORD)W2(p + 10); e->crc = W4(p + 16); e->packed = W4(p + 20); e->size = W4(p + 24); e->nl = (int)W2(p + 28); e->at = W4(p + 42); e->name = p + 46;
    for (x = p + 46 + e->nl, xe = x + W2(p + 30); x + 4 <= xe; x += 4 + W2(x + 2)) if (W2(x) == 1) { const BYTE *q = x + 4; if (e->size == 0xFFFFFFFFUL) { e->size = W8(q); q += 8; } if (e->packed == 0xFFFFFFFFUL) { e->packed = W8(q); q += 8; } if (e->at == 0xFFFFFFFFUL) e->at = W8(q); }
    *at += 46 + e->nl + W2(p + 30) + W2(p + 32);
    return *at <= z->dirn;
}
static int zname(const ZEN *e, WCHAR *w)                 /* %xx and UTF-8 -> letters, / -> \ */
{
    BYTE b[600]; int i, k = 0, n = 0;
    for (i = 0; i < e->nl && k < 598; i++) { int c = e->name[i]; if (c == '%' && i + 2 < e->nl) { int a = e->name[i + 1], d = e->name[i + 2]; a = a <= '9' ? a - '0' : (a | 32) - 'a' + 10; d = d <= '9' ? d - '0' : (d | 32) - 'a' + 10; if (a >= 0 && a < 16 && d >= 0 && d < 16) { c = a << 4 | d; i += 2; } } b[k++] = (BYTE)c; }
    for (i = 0; i < k; ) { unsigned c = b[i++]; if (c >= 0xE0 && i + 1 < k) { c = (c & 15) << 12 | (b[i] & 63) << 6 | (b[i + 1] & 63); i += 2; } else if (c >= 0xC0 && i < k) c = (c & 31) << 6 | (b[i++] & 63); w[n++] = c == '/' ? (WCHAR)'\\' : (WCHAR)c; }
    w[n] = 0;
    if (n && w[n - 1] == '\\') return 0;                 /* a folder */
    for (i = 0; i < n; i++) if (w[i] == ':' || (w[i] == '.' && w[i + 1] == '.' && (i == 0 || w[i - 1] == '\\'))) return 0;        /* never outside of the folder */
    return n;
}
static int zfind(const ZIP *z, const char *name, ZEN *e) { DWORD at = 0; int L = lstrlenA(name), i; while (znext(z, &at, e)) if (e->nl == L) { for (i = 0; i < L && (e->name[i] | 32) == (name[i] | 32); i++) ; if (i == L) return 1; } return 0; }
static int zstart(const ZIP *z, const ZEN *e, INF *f) { BYTE h[30]; if (!rd(z->h, z->base + e->at, h, 30) || W4(h) != 0x04034B50UL) return 0; memset(f, 0, sizeof *f); f->in = z->h; f->left = e->packed; f->crc = 0xFFFFFFFFUL; return rd(z->h, z->base + e->at + 30 + W2(h + 26) + W2(h + 28), h, 0) ; }
static int zget(const ZIP *z, const ZEN *e, HANDLE out, BYTE *mem)      /* 1 done, 0 damaged, 2 the disk is full */
{
    static INF f; int ok;
    if (!zstart(z, e, &f)) return 0;
    f.out = out; f.mem = mem; f.memn = (DWORD)e->size;
    if (e->method == 8) ok = inflate(&f);
    else if (!e->method) { while (f.left && !f.bad) { if (!fill(&f)) { f.bad = 1; break; } while (f.in_at < f.in_n && !f.bad) { DWORD n = f.in_n - f.in_at, r = sizeof f.win - f.wp; if (n > r) n = r; memcpy(f.win + f.wp, f.ib + f.in_at, n); f.wp += n; f.in_at += n; if (f.wp == sizeof f.win) flush(&f); } } flush(&f); ok = !f.bad; }
    else return 0;
    if (f.bad == 2) return 2;
    return ok && f.total == e->size && (f.crc ^ 0xFFFFFFFFUL) == e->crc;
}
static char *ztext(const ZIP *z, const char *name, DWORD *n)
{ ZEN e; char *b; if (!zfind(z, name, &e) || e.size > 0x400000 || (b = (char *)malloc((DWORD)e.size + 1)) == NULL) return NULL; if (zget(z, &e, NULL, (BYTE *)b) != 1) { free(b); return NULL; } b[(DWORD)e.size] = 0; *n = (DWORD)e.size; return b; }

/* ---- a PNG picture as an icon ----------------------------------------------------------------------- */
typedef struct { int w, h; BYTE *p; } PIC;               /* RGBA */
static int png(const BYTE *d, DWORD n, PIC *o)
{
    static const BYTE sig[8] = { 0x89, 'P', 'N', 'G', 13, 10, 26, 10 }; DWORD at = 8, idn = 0; int w = 0, h = 0, bd = 0, ct = 0, il = 0, ch, bpp, x, y, i, pitch; BYTE pal[256][4], *z = NULL, *raw, *q; static INF f; int np = 0;
    char tmp[MAX_PATH], td[MAX_PATH]; HANDLE t; DWORD wr;
    memset(o, 0, sizeof *o); if (n < 40 || memcmp(d, sig, 8)) return 0;
    memset(pal, 255, sizeof pal); z = (BYTE *)malloc(n); if (!z) return 0;
    while (at + 12 <= n) {
        DWORD L = (DWORD)d[at] << 24 | (DWORD)d[at + 1] << 16 | (DWORD)d[at + 2] << 8 | d[at + 3]; const BYTE *c = d + at + 8;
        if (L > n - at - 12) break;
        if (!memcmp(d + at + 4, "IHDR", 4)) { w = c[2] << 8 | c[3]; h = c[6] << 8 | c[7]; bd = c[8]; ct = c[9]; il = c[12]; }
        else if (!memcmp(d + at + 4, "PLTE", 4)) { np = (int)(L / 3); for (i = 0; i < np && i < 256; i++) { pal[i][0] = c[3 * i]; pal[i][1] = c[3 * i + 1]; pal[i][2] = c[3 * i + 2]; } }
        else if (!memcmp(d + at + 4, "tRNS", 4) && ct == 3) { for (i = 0; i < (int)L && i < 256; i++) pal[i][3] = c[i]; }
        else if (!memcmp(d + at + 4, "IDAT", 4)) { memcpy(z + idn, c, L); idn += L; }
        at += 12 + L;
    }
    ch = ct == 0 || ct == 3 ? 1 : ct == 2 ? 3 : ct == 4 ? 2 : ct == 6 ? 4 : 0;
    if (!w || !h || w > 2048 || h > 2048 || il || !ch || idn < 6 || (bd != 8 && bd != 16 && !(ch == 1 && (bd == 1 || bd == 2 || bd == 4)))) { free(z); return 0; }
    pitch = (w * ch * bd + 7) / 8; bpp = (ch * bd + 7) / 8; raw = (BYTE *)malloc((pitch + 1) * h); o->p = (BYTE *)malloc(w * h * 4);
    /* (inflate reads a file: the picture's data goes through one) */
    GetTempPathA(MAX_PATH, td); if (!raw || !o->p || !GetTempFileNameA(td, "rxp", 0, tmp)) { free(z); free(raw); free(o->p); o->p = NULL; return 0; }
    t = CreateFileA(tmp, GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_FLAG_DELETE_ON_CLOSE, NULL); i = 0;
    if (t != INVALID_HANDLE_VALUE) { WriteFile(t, z + 2, idn - 2, &wr, NULL); SetFilePointer(t, 0, NULL, FILE_BEGIN); memset(&f, 0, sizeof f); f.in = t; f.left = idn - 2; f.mem = raw; f.memn = (DWORD)(pitch + 1) * h; i = inflate(&f) && f.total == f.memn; CloseHandle(t); DeleteFileA(tmp); }
    free(z); if (!i) { free(raw); free(o->p); o->p = NULL; return 0; }
    for (y = 0; y < h; y++) {
        BYTE *r = raw + (pitch + 1) * y + 1, *u = y ? r - pitch - 1 : NULL; int ft = r[-1];
        for (x = 0; x < pitch; x++) { int a = x >= bpp ? r[x - bpp] : 0, b = u ? u[x] : 0, c = u && x >= bpp ? u[x - bpp] : 0, pr = 0; if (ft == 1) pr = a; else if (ft == 2) pr = b; else if (ft == 3) pr = (a + b) / 2; else if (ft == 4) { int p = a + b - c, pa = abs(p - a), pb = abs(p - b), pc = abs(p - c); pr = pa <= pb && pa <= pc ? a : pb <= pc ? b : c; } r[x] = (BYTE)(r[x] + pr); }
        for (x = 0, q = o->p + y * w * 4; x < w; x++, q += 4) {
            const BYTE *s = r + (bd == 16 ? x * ch * 2 : x * ch); int st = bd == 16 ? 2 : 1, v;
            if (ct == 3 || ct == 0) { v = bd >= 8 ? *s : r[x * bd / 8] >> (8 - bd - x * bd % 8) & ((1 << bd) - 1); if (ct == 3) memcpy(q, pal[v], 4); else { if (bd < 8) v = v * 255 / ((1 << bd) - 1); q[0] = q[1] = q[2] = (BYTE)v; q[3] = 255; } }
            else if (ct == 4) { q[0] = q[1] = q[2] = s[0]; q[3] = s[st]; } else { q[0] = s[0]; q[1] = s[st]; q[2] = s[2 * st]; q[3] = ct == 6 ? s[3 * st] : 255; }
        }
    }
    free(raw); o->w = w; o->h = h;
    return 1;
}
static void shrink(const PIC *s, int n, BYTE *d, const BYTE *bg)         /* to n x n RGBA, the mean of what falls together; bg: behind what is see-through, NULL none */
{
    int x, y, i, k, m = s->w > s->h ? s->w : s->h, ox = (m - s->w) / 2, oy = (m - s->h) / 2;
    for (y = 0; y < n; y++) for (x = 0; x < n; x++) {
        int x0 = x * m / n, x1 = (x + 1) * m / n, y0 = y * m / n, y1 = (y + 1) * m / n; DWORD c[4], cnt = 0, al; memset(c, 0, sizeof c); if (x1 <= x0) x1 = x0 + 1; if (y1 <= y0) y1 = y0 + 1;
        for (i = y0; i < y1; i++) for (k = x0; k < x1; k++) { cnt++; if (i >= oy && i < oy + s->h && k >= ox && k < ox + s->w) { const BYTE *p = s->p + ((i - oy) * s->w + k - ox) * 4; c[0] += p[0] * p[3]; c[1] += p[1] * p[3]; c[2] += p[2] * p[3]; c[3] += p[3]; } }
        al = c[3] / cnt; for (i = 0; i < 3; i++) d[i] = c[3] ? (BYTE)(c[i] / c[3]) : 0;
        if (bg) { for (i = 0; i < 3; i++) d[i] = (BYTE)((d[i] * al + bg[i] * (255 - al)) / 255); al = 255; }
        d[3] = (BYTE)al; d += 4;
    }
}
static const BYTE g_vga[16][3] = { { 0, 0, 0 }, { 128, 0, 0 }, { 0, 128, 0 }, { 128, 128, 0 }, { 0, 0, 128 }, { 128, 0, 128 }, { 0, 128, 128 }, { 128, 128, 128 }, { 192, 192, 192 }, { 255, 0, 0 }, { 0, 255, 0 }, { 255, 255, 0 }, { 0, 0, 255 }, { 255, 0, 255 }, { 0, 255, 255 }, { 255, 255, 255 } };
/* an .ICO with 16, 256 and - for Windows XP - all colours */
static int make_icon(const PIC *p, const char *file, const BYTE *bg)
{
    static const struct { int n, bpp; } im[] = { { 32, 4 }, { 32, 8 }, { 16, 4 }, { 16, 8 }, { 48, 32 }, { 32, 32 }, { 16, 32 } }; BYTE dir[6 + 16 * 7], *all, *q; DWORD at = sizeof dir, w; int i, x, y, k; HANDLE h; static BYTE px[48 * 48 * 4];
    int cnt = (GetVersion() & 0x80000000UL) || LOBYTE(LOWORD(GetVersion())) < 5 ? 4 : 7;       /* (Windows before XP does not know pictures with 32 bits; Program Manager stops at them) */
    if ((all = (BYTE *)calloc(1, 65536)) == NULL) return 0;
    at = 6 + 16 * cnt; memset(dir, 0, sizeof dir); dir[2] = 1; dir[4] = (BYTE)cnt; q = all;
    for (i = 0; i < cnt; i++) {
        int n = im[i].n, b = im[i].bpp, pitch = (n * b + 31) / 32 * 4, mp = (n + 31) / 32 * 4, pal = b == 4 ? 16 : b == 8 ? 256 : 0; BITMAPINFOHEADER *bh = (BITMAPINFOHEADER *)q; BYTE *c = q + 40, *bits = c + pal * 4, *mask = bits + pitch * n; DWORD sz = 40 + pal * 4 + (pitch + mp) * n;
        shrink(p, n, px, bg); bh->biSize = 40; bh->biWidth = n; bh->biHeight = 2 * n; bh->biPlanes = 1; bh->biBitCount = (WORD)b; bh->biSizeImage = (pitch + mp) * n;
        if (b == 4) for (k = 0; k < 16; k++) { c[4 * k] = g_vga[k][2]; c[4 * k + 1] = g_vga[k][1]; c[4 * k + 2] = g_vga[k][0]; }
        if (b == 8) { for (k = 0; k < 216; k++) { c[4 * k] = (BYTE)(k % 6 * 51); c[4 * k + 1] = (BYTE)(k / 6 % 6 * 51); c[4 * k + 2] = (BYTE)(k / 36 * 51); } for (k = 0; k < 40; k++) c[4 * (216 + k)] = c[4 * (216 + k) + 1] = c[4 * (216 + k) + 2] = (BYTE)(k * 255 / 39); }
        for (y = 0; y < n; y++) for (x = 0; x < n; x++) {
            static const signed char dz[4][4] = { { -8, 0, -6, 2 }, { 4, -4, 6, -2 }, { -5, 3, -7, 1 }, { 7, -1, 5, -3 } }; const BYTE *s = px + ((n - 1 - y) * n + x) * 4; int op = s[3] >= 128, best = 0, bd = 0x7FFFFFFF, r = s[0], g = s[1], bl = s[2], t;
            if (!op) mask[y * mp + x / 8] |= (BYTE)(0x80 >> (x & 7));
            if (b == 32) { BYTE *o = bits + y * pitch + x * 4; o[0] = s[2]; o[1] = s[1]; o[2] = s[0]; o[3] = s[3]; continue; }
            if (!op) continue;
            t = dz[y & 3][x & 3] * (b == 4 ? 6 : 3); r += t; g += t; bl += t; if (r < 0) r = 0; if (r > 255) r = 255; if (g < 0) g = 0; if (g > 255) g = 255; if (bl < 0) bl = 0; if (bl > 255) bl = 255;
            if (b == 8) { bits[y * pitch + x] = (BYTE)((r + 25) / 51 * 36 + (g + 25) / 51 * 6 + (bl + 25) / 51); continue; }
            for (k = 0; k < 16; k++) { int dr = r - g_vga[k][0], dg = g - g_vga[k][1], db = bl - g_vga[k][2], e = dr * dr * 3 + dg * dg * 5 + db * db * 2; if (e < bd) { bd = e; best = k; } }
            bits[y * pitch + x / 2] |= (BYTE)(x & 1 ? best : best << 4);
        }
        dir[6 + 16 * i] = (BYTE)n; dir[7 + 16 * i] = (BYTE)n; dir[8 + 16 * i] = (BYTE)(b == 4 ? 16 : 0); *(WORD *)(dir + 10 + 16 * i) = 1; *(WORD *)(dir + 12 + 16 * i) = (WORD)b; *(DWORD *)(dir + 14 + 16 * i) = sz; *(DWORD *)(dir + 18 + 16 * i) = at; at += sz; q += sz;
    }
    h = CreateFileA(file, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL); i = 0;
    if (h != INVALID_HANDLE_VALUE) { i = WriteFile(h, dir, 6 + 16 * cnt, &w, NULL) && WriteFile(h, all, (DWORD)(q - all), &w, NULL); CloseHandle(h); }
    free(all);
    return i;
}
/* the picture a manifest names: "Assets\Logo.png" is Assets\Logo.scale-100.png, .targetsize-32.png ... in the package */
static int logo_rank(const WCHAR *w, const char *name)   /* 0: not that picture; else the bigger the better */
{
    int L = lstrlenA(name), i, d = L, r = 1; char t[260]; const char *p;
    while (d > 0 && name[d - 1] != '.') d--; if (!d) return 0; d--;
    WideCharToMultiByte(CP_ACP, 0, w, -1, t, sizeof t, NULL, NULL);
    for (i = 0; i < d; i++) if ((t[i] | 32) != (name[i] | 32)) return 0;
    p = t + d; if (!lstrcmpiA(p, name + d)) return 60; if (*p != '.' || lstrlenA(p) < 5 || lstrcmpiA(p + lstrlenA(p) - 4, ".png")) return 0;
    if (strstr(p, "contrast")) return 1; if (strstr(p, "targetsize-32")) return 100; if (strstr(p, "targetsize-48")) return 99; if (strstr(p, "scale-100")) return 90; if (strstr(p, "scale-150") || strstr(p, "scale-140") || strstr(p, "scale-125")) return 85; if (strstr(p, "scale-200") || strstr(p, "scale-180")) return 80; if (strstr(p, "targetsize")) return 70;
    return r + 30;
}

/* ---- where it goes ---------------------------------------------------------------------------------------- */
static ULONGLONG room(char d) { char r[4]; DWORD s, b, f, t; r[0] = d; r[1] = ':'; r[2] = '\\'; r[3] = 0; if (GetDriveTypeA(r) != DRIVE_FIXED || !GetDiskFreeSpaceA(r, &s, &b, &f, &t)) return 0; return (ULONGLONG)s * b * f; }
static void folder_for(const REXAPPX *a, const char *nice, ULONGLONG need, char *dir)
{
    char n[12], w[MAX_PATH], f[MAX_PATH]; int i, k = 0, no; char d; REXAPPX o; const char *p = nice[0] && strncmp(nice, "ms-resource", 11) ? nice : a->name;
    if (p == a->name) { const char *q = strrchr(p, '.'); if (q && lstrlenA(q) > 3) p = q + 1; }
    for (i = 0; p[i] && k < 8; i++) { char c = p[i]; if (c >= 'a' && c <= 'z') c -= 32; if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) n[k++] = c; }
    if (!k) { lstrcpyA(n, "PACKAGE"); k = 7; } n[k] = 0;
    GetWindowsDirectoryA(w, MAX_PATH); d = w[0];
    if (room(d) < need + need / 8 + 0x1000000) { char c, best = d; for (c = 'C'; c <= 'Z'; c++) if (room(c) > room(best)) best = c; d = best; }
    for (no = 1; no < 100; no++) {
        if (no == 1) wsprintfA(dir, "%c:\\REXAPPS\\%s", d, n); else { n[k > 6 ? 6 : k] = 0; wsprintfA(dir, "%c:\\REXAPPS\\%s%d", d, n, no); }
        if (GetFileAttributesA(dir) == 0xFFFFFFFFUL) return;
        memset(&o, 0, sizeof o); wsprintfA(f, "%s\\REXAPPX.XML", dir); if (rexa_file(f, &o) && !lstrcmpA(o.family, a->family)) return;       /* the same program: over the old one */
    }
}

/* ---- icons and the entry for taking it off ------------------------------------------------------------------ */
#define UNREG "Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\"
static void nice_name(const char *dir, const REXAPPX *a, char *n)
{
    char t[MAX_PATH]; HANDLE h; DWORD got; const char *s = a->appname[0] ? a->appname : a->display; int i, k = 0;
    /* (a name that is not in the resources: what the package's name says) */
    if (!s[0] || !strncmp(s, "ms-resource", 11)) s = !strncmp(a->display, "ms-resource", 11) || !a->display[0] ? a->name : a->display;
    if (s == a->name) { const char *q = strrchr(s, '.'); if (q && lstrlenA(q) > 3) s = q + 1; for (i = 0; s[i] && k < 70; i++) { if (i && s[i] >= 'A' && s[i] <= 'Z' && s[i - 1] >= 'a' && s[i - 1] <= 'z') n[k++] = ' '; n[k++] = s[i]; } n[k] = 0; } else rex_strlcpy(n, s, 80);
    for (i = 0; n[i]; i++) if (strchr("()[],\"", n[i])) n[i] = ' ';      /* (they mean something to Program Manager) */
    wsprintfA(t, "%s\\REXAPPX.NAM", dir); h = CreateFileA(t, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL); if (h != INVALID_HANDLE_VALUE) { WriteFile(h, n, (DWORD)lstrlenA(n), &got, NULL); CloseHandle(h); }
}
static void icons(const char *self, const char *dir, const REXAPPX *a, const char *exe)
{
    char n[96], cmd[MAX_PATH * 2 + 20], un[MAX_PATH * 2 + 20], ico[MAX_PATH], uni[120], b[MAX_PATH]; const char *q = strchr(self, ' ') || strchr(exe, ' ') ? "\"" : "";
    nice_name(dir, a, n); wsprintfA(ico, "%s\\REXAPPX.ICO", dir); if (GetFileAttributesA(ico) == 0xFFFFFFFFUL) rex_strlcpy(ico, self, MAX_PATH);
    wsprintfA(cmd, "%s%s%s %s%s%s", q, self, q, q, exe, q); wsprintfA(un, "%s%s%s /UNPKG %s", q, self, q, dir); wsprintfA(uni, "Uninstall %.80s", n);
    if (rex_detect_shell(rex_detect_tier()) == REX_SHELL_PROGMAN) {
        if (rex_progman_begin(n)) { rex_progman_additem(cmd, n, ico, 0); rex_progman_additem(un, uni, self, 0); rex_progman_end(); }
    } else {
        char d[MAX_PATH], l[MAX_PATH + 100], ar[MAX_PATH + 12];
        wsprintfA(ar, "\"%s\"", exe);
        if (rex_programs_dir(d, MAX_PATH)) { wsprintfA(l, "%s\\%s.lnk", d, n); rex_make_lnk(l, self, ar, dir, ico, 0, a->desc); }
        if (rex_desktop_dir(d, MAX_PATH)) { wsprintfA(l, "%s\\%s.lnk", d, n); rex_make_lnk(l, self, ar, dir, ico, 0, a->desc); }
    }
    { HKEY k; DWORD disp; wsprintfA(b, UNREG "%.100s", a->family); if (RegCreateKeyExA(HKEY_LOCAL_MACHINE, b, 0, NULL, 0, KEY_WRITE, NULL, &k, &disp) == ERROR_SUCCESS) {
        RegSetValueExA(k, "DisplayName", 0, REG_SZ, (const BYTE *)n, (DWORD)lstrlenA(n) + 1); RegSetValueExA(k, "UninstallString", 0, REG_SZ, (const BYTE *)un, (DWORD)lstrlenA(un) + 1); RegSetValueExA(k, "DisplayVersion", 0, REG_SZ, (const BYTE *)a->version, (DWORD)lstrlenA(a->version) + 1);
        RegSetValueExA(k, "Publisher", 0, REG_SZ, (const BYTE *)a->pubdisp, (DWORD)lstrlenA(a->pubdisp) + 1); RegSetValueExA(k, "DisplayIcon", 0, REG_SZ, (const BYTE *)ico, (DWORD)lstrlenA(ico) + 1); RegSetValueExA(k, "InstallLocation", 0, REG_SZ, (const BYTE *)dir, (DWORD)lstrlenA(dir) + 1); RegCloseKey(k); } }
}
static void wipe(const char *dir)
{
    WIN32_FIND_DATAA f; HANDLE h; char p[MAX_PATH]; rex_path_join(dir, "*.*", p, MAX_PATH); h = FindFirstFileA(p, &f);
    if (h != INVALID_HANDLE_VALUE) { do { if (!lstrcmpA(f.cFileName, ".") || !lstrcmpA(f.cFileName, "..")) continue; rex_path_join(dir, f.cFileName, p, MAX_PATH); if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) wipe(p); else { SetFileAttributesA(p, FILE_ATTRIBUTE_NORMAL); DeleteFileA(p); } } while (FindNextFileA(h, &f)); FindClose(h); }
    RemoveDirectoryA(dir);
}
int rexpkg_remove(const char *self, const char *dir)     /* REXLDR /UNPKG */
{
    REXAPPX a; char f[MAX_PATH], n[96], m[400], b[300]; HANDLE h; DWORD got = 0; (void)self;
    memset(&a, 0, sizeof a); wsprintfA(f, "%s\\REXAPPX.XML", dir); if (!rexa_file(f, &a)) rexpk_die("There is no program RetroExtender has unpacked from a package in this folder.");
    wsprintfA(f, "%s\\REXAPPX.NAM", dir); h = CreateFileA(f, GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL); if (h != INVALID_HANDLE_VALUE) { ReadFile(h, n, 90, &got, NULL); CloseHandle(h); } n[got] = 0; if (!n[0]) rex_strlcpy(n, a.name, 90);
    wsprintfA(m, "Remove %s and all of its files in\n%s ?\n\n(What it has saved in your data folder stays.)", n, dir); if (MessageBoxA(NULL, m, REX_NAME, MB_ICONQUESTION | MB_YESNO) != IDYES) return 1;
    if (rex_detect_shell(rex_detect_tier()) == REX_SHELL_PROGMAN) rex_progman_delgroup(n);
    else { char d[MAX_PATH], l[MAX_PATH + 100]; if (rex_programs_dir(d, MAX_PATH)) { wsprintfA(l, "%s\\%s.lnk", d, n); DeleteFileA(l); } if (rex_desktop_dir(d, MAX_PATH)) { wsprintfA(l, "%s\\%s.lnk", d, n); DeleteFileA(l); } }
    wsprintfA(b, UNREG "%.100s", a.family); RegDeleteKeyA(HKEY_LOCAL_MACHINE, b);
    wipe(dir); if (GetFileAttributesA(dir) != 0xFFFFFFFFUL) { MessageBoxA(NULL, "Some files are in use and stay where they are. End the program and remove it again.", REX_NAME, MB_ICONEXCLAMATION); return 1; }
    return 0;
}

/* ---- a package --------------------------------------------------------------------------------------------------- */
static int open_pkg(const char *path, HANDLE *h, ZIP *z, REXAPPX *a, char **text, DWORD *tn)      /* 1 a package, 2 a bundle, 0 neither, -1 encrypted */
{
    BYTE m[4]; DWORD hi = 0, lo; memset(a, 0, sizeof *a); *text = NULL;
    *h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL); if (*h == INVALID_HANDLE_VALUE) return 0;
    if (rd(*h, 0, m, 4) && m[0] == 'E' && m[1] == 'X' && (m[2] == 'P' || m[2] == 'B' || m[2] == 'S') && m[3] == 'H') { CloseHandle(*h); return -1; }        /* EXPH, EXBH */
    lo = GetFileSize(*h, &hi); if (!zopen(z, *h, 0, (ULONGLONG)hi << 32 | lo)) { CloseHandle(*h); return 0; }
    rex_strlcpy(z->name, path, MAX_PATH);
    if ((*text = ztext(z, "AppxManifest.xml", tn)) != NULL && rexa_read(*text, *tn, a)) return 1;
    free(*text); if ((*text = ztext(z, "AppxMetadata/AppxBundleManifest.xml", tn)) != NULL && rexa_read(*text, *tn, a)) return 2;
    free(*text); *text = NULL; free(z->dir); CloseHandle(*h);
    return 0;
}
static ULONGLONG unpacked(const ZIP *z) { DWORD at = 0; ZEN e; ULONGLONG n = 0; while (znext(z, &at, &e)) n += e.size + 4096; return n; }
/* all files of one package; dep < 0: the program's own; else a framework's number: what names it gets a name of its own, and a file that is there already stays */
static void unpack(const ZIP *z, const char *dir, int dep, const char *skip, ULONGLONG *done, ULONGLONG total, const char *logo, PIC *pic, int *rank)
{
    DWORD at = 0; ZEN e; WCHAR w[600], full[MAX_PATH * 2]; char a[300], msg[600]; int n, r; HANDLE h; (void)skip;
    n = MultiByteToWideChar(CP_ACP, 0, dir, -1, full, MAX_PATH) - 1; full[n++] = '\\';
    while (znext(z, &at, &e)) {
        int L = zname(&e, w); *done += e.size + 4096; rexpk_pos((long)(*done >> 12), (long)(total >> 12));
        if (!L || L > 400) continue;
        WideCharToMultiByte(CP_ACP, 0, w, -1, a, sizeof a, NULL, NULL);
        if (!lstrcmpiA(a, "AppxBlockMap.xml") || (dep >= 0 && !lstrcmpiA(a, "AppxSignature.p7x")) || !lstrcmpiA(a, "[Content_Types].xml") || !rexl_strnicmp(a, "AppxMetadata\\", 13)) continue;
        if (dep >= 0) {
            if (!lstrcmpiA(a, "AppxManifest.xml")) wsprintfA(a, "REXDEP%d.XML", dep); else if (!lstrcmpiA(a, "resources.pri")) wsprintfA(a, "REXDEP%d.PRI", dep);
            else if (n + L < MAX_PATH - 1) { lstrcpyW(full + n, w); if (wthere(full)) continue; }          /* (the framework named first is asked first) */
            MultiByteToWideChar(CP_ACP, 0, a, -1, w, 600);
        }
        rexpk_file(a); lstrcpyW(full + n, w); wdirs(full);
        if (n + lstrlenW(w) >= MAX_PATH - 1) { rexw_trace("REXLDR package: this name is too long for Windows, the file is left out:", a, 0, 0); continue; }
        if (logo && (r = logo_rank(w, logo)) > *rank && e.size < 0x200000) { BYTE *b = (BYTE *)malloc((DWORD)e.size + 1); PIC p; if (b && zget(z, &e, NULL, b) == 1 && png(b, (DWORD)e.size, &p)) { free(pic->p); *pic = p; *rank = r; } free(b); }
        h = wopen(full); if (h == INVALID_HANDLE_VALUE) { wsprintfA(msg, "%s cannot be written (error %lu).", a, GetLastError()); rexpk_die(msg); }
        r = zget(z, &e, h, NULL); CloseHandle(h);
        if (r == 2) rexpk_die("The disk is full.");
        if (!r) { wsprintfA(msg, "The package is damaged: %s does not have the contents it should have.", a); rexpk_die(msg); }
        if (dep < 0 && !lstrcmpiA(a, "AppxManifest.xml")) { MultiByteToWideChar(CP_ACP, 0, "REXAPPX.XML", -1, full + n, 32); h = wopen(full); if (h != INVALID_HANDLE_VALUE) { zget(z, &e, h, NULL); CloseHandle(h); } }
    }
}
static int arch_ok(const char *a) { return !lstrcmpiA(a, "x86") || !lstrcmpiA(a, "neutral") || !a[0]; }
static int vcmp(const char *a, const char *b) { WORD v[4], w[4]; int i; rexa_ver(a, v); rexa_ver(b, w); for (i = 0; i < 4; i++) if (v[i] != w[i]) return v[i] < w[i] ? -1 : 1; return 0; }
/* a framework's package: beside the program's, in Dependencies\ or Dependencies\x86\ there; the newest */
static int find_dep(const char *pkg, const REXAPPDEP *d, char *out)
{
    static const char *const sub[] = { "", "Dependencies\\", "Dependencies\\x86\\", "DEPS\\" }; char dir[MAX_PATH], p[MAX_PATH], best[32]; int i, k; WIN32_FIND_DATAA f; HANDLE h, ph; ZIP z; static REXAPPX a; char *t; DWORD tn;
    best[0] = 0; rex_dirname(pkg, dir, MAX_PATH);
    for (i = 0; i < 4; i++) {
        wsprintfA(p, "%s\\%s*.*", dir, sub[i]); h = FindFirstFileA(p, &f); if (h == INVALID_HANDLE_VALUE) continue;
        do {
            int L = lstrlenA(f.cFileName); if (L < 5 || (lstrcmpiA(f.cFileName + L - 4, ".app") && lstrcmpiA(f.cFileName + L - 5, ".appx") && lstrcmpiA(f.cFileName + L - 5, ".msix") && lstrcmpiA(f.cFileName + L - 4, ".msi") && lstrcmpiA(f.cFileName + L - 4, ".apx"))) continue;
            wsprintfA(p, "%s\\%s%s", dir, sub[i], f.cFileName); if (!lstrcmpiA(p, pkg)) continue;
            k = open_pkg(p, &ph, &z, &a, &t, &tn); if (k <= 0) continue;
            free(t); free(z.dir); CloseHandle(ph);
            if (k == 1 && !lstrcmpiA(a.name, d->name) && arch_ok(a.arch) && vcmp(a.version, d->minver) >= 0 && (!best[0] || vcmp(a.version, best) > 0)) { rex_strlcpy(best, a.version, 32); rex_strlcpy(out, p, MAX_PATH); }
        } while (FindNextFileA(h, &f));
        FindClose(h);
    }
    return best[0] != 0;
}
static int language_fits(const char *res)                /* "language-tr", "scale-140", "split.language-en" ... */
{
    typedef int (WINAPI *P)(LCID, LCTYPE, LPSTR, int); P f = (P)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "GetLocaleInfoA"); char l[12]; const char *p = strstr(res, "language-");
    if (!p) return strstr(res, "scale-") ? (strstr(res, "scale-100") || strstr(res, "scale-125") || strstr(res, "scale-140") || strstr(res, "scale-150")) != 0 : 1;
    l[0] = 0; if (f) f(GetUserDefaultLCID(), 0x59, l, sizeof l); p += 9;
    return !rexl_strnicmp(p, "en", 2) || (l[0] && !rexl_strnicmp(p, l, lstrlenA(l)));
}
static void missing(const REXAPPX *a, const char *names)  /* frameworks nobody has brought */
{
    char m[1200]; (void)a;
    wsprintfA(m, "The program needs these packages as well, and they are not beside it:\n\n%.700s\nPut them (x86, .appx or .msix) into the same folder and try again. RetroExtender goes on without them now: the program may not start.", names);
    MessageBoxA(NULL, m, REX_NAME, MB_ICONEXCLAMATION | MB_OK);
}
/* "C:\REXAPPS\HILLCLIM" and the manifest's "HillClimbRacing.exe": the names the disk has (NT 3.1's FAT: HILLCL~1.EXE) */
int rexl_name83(const char *dir, const char *name, char *sh);           /* rexldr.c */
static void program(const char *dir, const char *rel, char *exe)
{
    char part[MAX_PATH], sh[16]; int i;
    rex_strlcpy(exe, dir, MAX_PATH);
    while (*rel) {
        for (i = 0; *rel && *rel != '/' && *rel != '\\' && i < MAX_PATH - 1; ) part[i++] = *rel++;
        part[i] = 0; while (*rel == '/' || *rel == '\\') rel++;
        if (!i) continue;
        if (rexl_name83(exe, part, sh)) rex_strlcpy(part, sh, sizeof part);
        if (lstrlenA(exe) + lstrlenA(part) + 2 > MAX_PATH) return;
        lstrcatA(exe, "\\"); lstrcatA(exe, part);
    }
    /* a packaged program finds the DLLs of its package wherever it lies in it (Notepad\\Notepad.exe and riched20.dll beside the manifest) */
    rex_dirname(exe, part, MAX_PATH);
    if (lstrcmpiA(part, dir)) { DWORD n = GetEnvironmentVariableA("PATH", NULL, 0); char *p = (char *)malloc(n + MAX_PATH + 4); if (p) { rex_strlcpy(p, dir, MAX_PATH); i = lstrlenA(p); if (n) { p[i++] = ';'; GetEnvironmentVariableA("PATH", p + i, n + 1); } SetEnvironmentVariableA("PATH", p); free(p); } }
}
/* the whole way; exe: what is to be started.  1 done, 0 the user said no */
/* the names a manifest takes from its resources ("ms-resource:AppName"): from the resources.pri of these packages */
static void names(const ZIP *in, int n, int main_, REXAPPX *a)
{
    char *f[3], lang[64], b[256]; int cb[3], i, k, m; WCHAR w[300], p[340]; REXPRI pr; REXPRIQ q; REXPRIV v; ZEN e;
    f[0] = a->display; cb[0] = sizeof a->display; f[1] = a->pubdisp; cb[1] = sizeof a->pubdisp; f[2] = a->appname; cb[2] = sizeof a->appname;
    for (i = 0; i < 3 && strncmp(f[i], "ms-resource", 11); i++) ;
    if (i == 3) return;
    memset(&q, 0, sizeof q); lang[0] = b[0] = 0;
    { typedef int (WINAPI *P)(LCID, LCTYPE, LPSTR, int); P g = (P)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "GetLocaleInfoA"); LCID l = GetUserDefaultLCID(); if (g && g(l, 0x59, lang, 9) > 0) { lstrcatA(lang, "-"); if (g(l, 0x5A, b, 9) > 0) lstrcatA(lang, b); lstrcatA(lang, ";"); } }
    lstrcatA(lang, "en-US"); q.lang = lang;
    for (m = 0; m < n; m++) {                                /* a language's own package first */
        int z = m < n - 1 ? m + (m >= main_) : main_;
        if (!zfind(&in[z], "resources.pri", &e) || e.size < 48 || e.size > 0x2000000UL || (pr.b = (BYTE *)malloc((DWORD)e.size + 16)) == NULL) continue;
        pr.n = (DWORD)e.size;
        if (zget(&in[z], &e, NULL, pr.b) == 1 && !memcmp(pr.b, "mrm_pri", 7)) for (i = 0; i < 3; i++) if (!strncmp(f[i], "ms-resource:", 12)) {
            const char *s = f[i] + 12; int own = 1;
            if (s[0] == '/' && s[1] == '/') { for (s += 2; *s && *s != '/'; s++) ; own = 0; } else if (*s == '/') own = 0;
            while (*s == '/') s++;
            wsprintfA(b, "%s%.200s", own ? "Resources/" : "", s); MultiByteToWideChar(CP_ACP, 0, b, -1, p, 340); if (!rexp_get(&pr, p, &q, &v) && (!own || !rexp_get(&pr, p + 10, &q, &v))) continue; if (v.kind & 255) continue;          /* ("Resources/Name", with its map in front) */
            rexp_text(&v, w, 300); k = WideCharToMultiByte(CP_ACP, 0, w, -1, b, 250, NULL, NULL); if (k > 1) rex_strlcpy(f[i], b, cb[i]);
        }
        free(pr.b);
    }
}
int rexpkg_install(const char *self, const char *instdir, const char *path, int quiet, char *exe)
{
    static REXAPPX a, b; ZIP z, in[24]; HANDLE h, dh; char *t, *t2, m[900], dir[MAX_PATH], dp[MAX_PATH], logo[164], lack[800]; DWORD tn, at, n2; int k, i, nin = 0, main_ = -1, other = 0, rank = 0, ndep = 0; ULONGLONG total = 0, done = 0; ZEN e; PIC pic; char other_arch[16];
    files(instdir); crc_init(); memset(&pic, 0, sizeof pic); lack[0] = 0; other_arch[0] = 0;
    k = open_pkg(path, &h, &z, &a, &t, &tn);
    if (k < 0) rexpk_die("This package is encrypted: only the Microsoft Store of the Windows 10 or 11 it was made for can open it.\n\nRetroExtender does not open such packages.");
    if (!k && GetFileAttributesA(path) == 0xFFFFFFFFUL) { wsprintfA(m, "The package %.300s cannot be found.\n\n(On the FAT disks of Windows NT 3.1 a name ends after three letters: X.APP for X.APPX, X.MSI for X.MSIX.)", path); rexpk_die(m); }
    if (!k) rexpk_die("This is not a package RetroExtender can read (.appx, .msix, .appxbundle, .msixbundle).");
    if (k == 2) {                                        /* a bundle: packages for each processor, language and size of screen */
        for (at = 0; nin < 24 && znext(&z, &at, &e); ) {
            WCHAR w[600]; char nm[300]; BYTE lh[30]; int L = zname(&e, w); if (!L) continue; WideCharToMultiByte(CP_ACP, 0, w, -1, nm, sizeof nm, NULL, NULL); L = lstrlenA(nm);
            if (L < 6 || (lstrcmpiA(nm + L - 5, ".appx") && lstrcmpiA(nm + L - 5, ".msix")) || e.method || !rd(h, e.at, lh, 30)) continue;
            { static const char st[] = "AppxMetadata/"; int i; for (i = 0; st[i] && (nm[i] == st[i] || (st[i] == '/' && nm[i] == '\\')); i++) ; if (!st[i]) continue; }          /* AppxMetadata/Stub: a placeholder that fetches the program from the Store */
            if (!zopen(&in[nin], h, e.at + 30 + W2(lh + 26) + W2(lh + 28), e.size)) continue;
            memset(&b, 0, sizeof b); t2 = ztext(&in[nin], "AppxManifest.xml", &n2); if (!t2 || !rexa_read(t2, n2, &b)) { free(t2); free(in[nin].dir); continue; } free(t2);
            if (b.resid[0] || b.resource) { if (!language_fits(b.resid[0] ? b.resid : nm)) { free(in[nin].dir); continue; } in[nin].name[0] = 'r'; nin++; continue; }
            if (!arch_ok(b.arch)) { other = 1; rex_strlcpy(other_arch, b.arch, 16); free(in[nin].dir); continue; }
            if (main_ >= 0) { free(in[nin].dir); continue; }
            main_ = nin; in[nin].name[0] = 'm'; a = b; nin++;
        }
        if (main_ < 0) { wsprintfA(m, "There is no 32-bit (x86) program in this bundle%s%s%s.\n\nThis Windows is a 32-bit one and cannot run it, with or without RetroExtender.", other ? ", only one for " : "", other_arch, ""); rexpk_die(m); }
    } else {
        if (!arch_ok(a.arch)) { wsprintfA(m, "This package is for %s processors.\n\nThis Windows is a 32-bit (x86) one and cannot run it, with or without RetroExtender. Look for the program's x86 package.", a.arch); rexpk_die(m); }
        if (a.framework) rexpk_die("This package is a part of others (a framework), not a program. Put it beside the package of the program that needs it.");
        in[0] = z; in[0].name[0] = 'm'; main_ = 0; nin = 1;
    }
    if (!a.exe[0]) rexpk_die("The package names no program to start: it is an extension, or a program made of web pages only.");
    names(in, nin, main_, &a);
    { char nn[96]; const char *s = strncmp(a.display, "ms-resource", 11) && a.display[0] ? a.display : a.name, *p = strncmp(a.pubdisp, "ms-resource", 11) && a.pubdisp[0] ? a.pubdisp : a.publisher; rex_strlcpy(nn, s, sizeof nn);
      if (!quiet) { wsprintfA(m, "Install %s ?\n\nPublisher: %.200s\nVersion: %s\n\nIt was made for Windows 10 or 11. RetroExtender unpacks it, makes an icon for it and starts it.", nn, p, a.version); if (MessageBoxA(NULL, m, REX_NAME, MB_ICONQUESTION | MB_YESNO) != IDYES) return 0; } }
    for (i = 0; i < nin; i++) total += unpacked(&in[i]);
    folder_for(&a, a.display, total, dir);
    { char r[MAX_PATH]; rex_dirname(dir, r, MAX_PATH); CreateDirectoryA(r, NULL); CreateDirectoryA(dir, NULL); if (GetFileAttributesA(dir) == 0xFFFFFFFFUL) { wsprintfA(m, "The folder %s cannot be made (error %lu).", dir, GetLastError()); rexpk_die(m); } }
    if (room(dir[0]) < total) rexpk_die("There is not enough room on any disk for this program.");
    rexw_trace("REXLDR package", a.full, (DWORD)(total >> 10), 0); rexw_trace("REXLDR package: the signature is not checked; into", dir, 0, 0);
    rexpk_begin("Unpacking the program.", "This is done only once.");
    rex_strlcpy(logo, a.small_[0] ? a.small_ : a.tile[0] ? a.tile : a.logo, sizeof logo);
    unpack(&in[main_], dir, -1, NULL, &done, total, logo, &pic, &rank);
    for (i = 0; i < nin; i++) if (i != main_) { unpack(&in[i], dir, 20 + i, NULL, &done, total, logo, &pic, &rank); }       /* what a language or a screen needs: REXDEP20.PRI ... */
    for (i = 0; i < a.ndep; i++) {
        if (!find_dep(path, &a.dep[i], dp)) { if (lstrlenA(lack) < 600) wsprintfA(lack + lstrlenA(lack), "   %s %s or later\n", a.dep[i].name, a.dep[i].minver); rexw_trace("REXLDR package: a framework is missing:", a.dep[i].name, 0, 0); continue; }
        memset(&b, 0, sizeof b); if (open_pkg(dp, &dh, &z, &b, &t2, &n2) != 1) continue;
        free(t2); done = 0; rexw_trace("REXLDR package: with the framework", b.full, 0, 0); unpack(&z, dir, ndep++, NULL, &done, unpacked(&z), NULL, NULL, NULL); free(z.dir); CloseHandle(dh);
    }
    { char ic[MAX_PATH]; BYTE bg[3]; COLORREF c = 0; int hb = a.bg[0] == '#'; const char *s = a.bg + 1; for (; hb && *s; s++) c = c << 4 | (COLORREF)(*s <= '9' ? *s - '0' : (*s | 32) - 'a' + 10); bg[0] = (BYTE)(c >> 16); bg[1] = (BYTE)(c >> 8); bg[2] = (BYTE)c;
      wsprintfA(ic, "%s\\REXAPPX.ICO", dir); if (pic.p) { DWORD x, dark = 0, seen = 0; for (x = 0; x < (DWORD)(pic.w * pic.h); x++) if (pic.p[4 * x + 3] > 128) { seen++; if (pic.p[4 * x] > 230 && pic.p[4 * x + 1] > 230 && pic.p[4 * x + 2] > 230) dark++; } make_icon(&pic, ic, hb && seen && dark * 10 > seen * 9 ? bg : NULL); free(pic.p); } }          /* (a white picture is made for the tile's colour) */
    program(dir, a.exe, exe);
    icons(self, dir, &a, exe); rexpk_end();
    if (lack[0] && !quiet) missing(&a, lack);
    free(t); CloseHandle(h);
    return 1;
}
/* a folder with an AppxManifest.xml, unpacked by somebody else */
int rexpkg_folder(const char *self, const char *instdir, const char *xml, char *exe)
{
    static REXAPPX a; char dir[MAX_PATH], x[MAX_PATH]; files(instdir); crc_init(); memset(&a, 0, sizeof a);
    if (!rexa_file(xml, &a)) return 0;
    if (!arch_ok(a.arch)) rexpk_die("This program is not for 32-bit (x86) processors: this Windows cannot run it, with or without RetroExtender.");
    if (a.framework || !a.exe[0]) rexpk_die("This is a part of other programs (a framework), not a program. Copy its files beside the program that needs it.");
    rex_dirname(xml, dir, MAX_PATH); wsprintfA(x, "%s\\REXAPPX.XML", dir); if (lstrcmpiA(xml, x)) CopyFileA(xml, x, FALSE);
    program(dir, a.exe, exe);
    icons(self, dir, &a, exe);
    return 1;
}
