/*
 * rexfver.h - whose file is it?  The version block of a driver or a system file, found by its own marks
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * VERSION.DLL reads what the loader calls resources; a VxD of Windows 95 (LE) keeps its block elsewhere, and a program that asks for
 * thousands of files should not load a DLL for it.  Every kind has the same block: "VS_VERSION_INFO", the numbers behind FEEF04BDh,
 * the texts "CompanyName" and "ProductName" with their values - in UTF-16 (PE) or in bytes (NE, LE).
 */
#ifndef REXFVER_H
#define REXFVER_H
typedef struct { int found, ms, windows, os; unsigned major, minor, build; char company[64], product[96]; } REX_OSVER_INFO;

static int osv_up(int c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }
static int osv_has(const char *s, const char *w)               /* w: capitals */
{
    int i;
    for (; *s; s++) { for (i = 0; w[i] && osv_up((unsigned char)s[i]) == w[i]; i++) ; if (!w[i]) return 1; }
    return 0;
}
/* the text w (st bytes a letter) in b[at, end); -1: none */
static long osv_find(const unsigned char *b, long at, long end, const char *w, int st)
{
    long n = 0, i; while (w[n]) n++;
    for (; at + n * st <= end; at++) {
        if (b[at] != (unsigned char)w[0]) continue;
        for (i = 0; i < n && b[at + i * st] == (unsigned char)w[i] && (st == 1 || !b[at + i * st + 1]); i++) ;
        if (i == n) return at;
    }
    return -1;
}
/* the value of the text key: behind the key's end and its padding */
static void osv_text(const unsigned char *b, long at, long end, const char *key, int st, char *out, int cap)
{
    long p = osv_find(b, at, end, key, st); int k = 0;
    out[0] = 0; if (p < 0) return;
    while (*key) { key++; p += st; }
    while (p < end && !b[p]) p++;                             /* (the end of the key, and up to three bytes more) */
    for (; p + st <= end && k < cap - 1 && b[p]; p += st) out[k++] = st == 2 && b[p + 1] ? '?' : (char)b[p];
    out[k] = 0;
}
/* b, n: the file (or all of it that can hold the block) */
static int osv_read(const unsigned char *b, long n, REX_OSVER_INFO *v)
{
    long at = 0, p, e, q; int st;
    char *c = (char *)v; unsigned i; for (i = 0; i < sizeof *v; i++) c[i] = 0;
    for (st = 2; st >= 1; st--) for (at = 0; (p = osv_find(b, at, n, "VS_VERSION_INFO", st)) >= 0; at = p + 1) {
        e = p + 4096 < n ? p + 4096 : n;
        for (q = p + 15 * st; q + 24 <= e && q < p + 64 && !(b[q] == 0xBD && b[q + 1] == 0x04 && b[q + 2] == 0xEF && b[q + 3] == 0xFE); q++) ;
        if (q + 24 > e || q >= p + 64) continue;
        v->found = 1; v->minor = b[q + 8] | b[q + 9] << 8; v->major = b[q + 10] | b[q + 11] << 8; v->build = b[q + 14] | b[q + 15] << 8;
        osv_text(b, q, e, "CompanyName", st, v->company, sizeof v->company);
        osv_text(b, q, e, "ProductName", st, v->product, sizeof v->product);
        v->ms = osv_has(v->company, "MICROSOFT") || osv_has(v->product, "MICROSOFT");
        v->windows = v->ms && osv_has(v->product, "WINDOWS");
        v->os = v->windows && osv_has(v->product, "OPERATING SYSTEM");
        return 1;
    }
    return 0;
}
#endif
