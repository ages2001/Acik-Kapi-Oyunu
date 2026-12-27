/*
 * rexappx.h - what a packaged program's AppxManifest.xml says
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Read by REXLDR (which unpacks .appx / .msix files), REXSHIM (GetCurrent-
 * PackageFullName ...) and REXWRT (Windows.ApplicationModel.Package).  Header
 * only; C89; only functions Windows NT 3.1 has.  Everything becomes text in
 * the ANSI code page; values from resources ("ms-resource:...") stay as they
 * are written, rexpri.h looks them up.
 */
#ifndef REXAPPX_H
#define REXAPPX_H
#include <windows.h>
#include <string.h>
#include "../shim/rexhash.h"

typedef struct { char name[96], publisher[16], minver[32]; } REXAPPDEP;
typedef struct {
    int have; char dir[MAX_PATH];                            /* the package's folder, without a \ at the end */
    char name[128], publisher[256], pubid[16], version[32], arch[16], resid[32], full[260], family[160];
    char app[80], display[128], pubdisp[128], desc[256], logo[160], exe[160], entry[160], splash[160], bg[32], appname[128], tile[160], small_[160], trust[64];
    WORD ver[4]; int framework, resource, bundle, napps, ndep; REXAPPDEP dep[16];
    char minos[32]; char family0[64];                        /* TargetDeviceFamily: least version, name */
} REXAPPX;

/* one attribute of the tag that begins at p ("<Name a="1" ...>"): decoded; 1 there */
static int rexa_attr(const char *p, const char *end, const char *name, char *out, int cb)
{
    int L = lstrlenA(name), q, n = 0; const char *s;
    out[0] = 0;
    while (p < end && *p != '>' && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n') p++;
    for (;;) {
        while (p < end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) p++;
        if (p >= end || *p == '>' || *p == '/' || *p == '?') return 0;
        s = p; while (p < end && *p != '=' && *p != '>') p++;
        if (p >= end || *p != '=') return 0;
        q = (int)(p - s); while (q > 0 && (s[q - 1] == ' ' || s[q - 1] == '\t' || s[q - 1] == '\r' || s[q - 1] == '\n')) q--;
        p++; while (p < end && *p != '"' && *p != '\'') p++;
        if (p >= end) return 0;
        { char c = *p++; const char *v = p; while (p < end && *p != c) p++;
          if (q == L && !strncmp(s, name, L)) {
            WCHAR w[512]; int k = 0; const BYTE *u = (const BYTE *)v, *e = (const BYTE *)p;
            while (u < e && k < 511) {
                unsigned ch = *u++;
                if (ch == '&') {
                    if (!strncmp((const char *)u, "amp;", 4)) { ch = '&'; u += 4; } else if (!strncmp((const char *)u, "lt;", 3)) { ch = '<'; u += 3; } else if (!strncmp((const char *)u, "gt;", 3)) { ch = '>'; u += 3; }
                    else if (!strncmp((const char *)u, "quot;", 5)) { ch = '"'; u += 5; } else if (!strncmp((const char *)u, "apos;", 5)) { ch = '\''; u += 5; }
                    else if (*u == '#') { int hex = u[1] == 'x'; ch = 0; for (u += hex ? 2 : 1; u < e && *u != ';'; u++) ch = hex ? ch * 16 + (*u <= '9' ? *u - '0' : (*u | 32) - 'a' + 10) : ch * 10 + *u - '0'; if (u < e) u++; }
                } else if (ch >= 0xE0 && u + 1 < e) { ch = (ch & 15) << 12 | (u[0] & 63) << 6 | (u[1] & 63); u += 2; } else if (ch >= 0xC0 && u < e) { ch = (ch & 31) << 6 | (u[0] & 63); u++; }
                w[k++] = (WCHAR)ch;
            }
            w[k] = 0; n = WideCharToMultiByte(CP_ACP, 0, w, k, out, cb - 1, NULL, NULL); out[n > 0 ? n : 0] = 0;
            return 1;
          } }
        if (p < end) p++;
    }
}
/* the next tag with that name (without its prefix) from p on; "Name" also finds uap:Name */
static const char *rexa_tag(const char *p, const char *end, const char *name)
{
    int L = lstrlenA(name);
    for (; p < end; p++) if (*p == '<') {
        const char *s = p + 1, *c;
        if (end - p > 4 && !strncmp(p, "<!--", 4)) { while (p < end - 3 && strncmp(p, "-->", 3)) p++; continue; }
        for (c = s; c < end && *c != ':' && *c != ' ' && *c != '>' && *c != '/' && *c != '\r' && *c != '\n' && *c != '\t'; c++) ;
        if (c < end && *c == ':') s = c + 1;
        if (end - s > L && !strncmp(s, name, L) && (s[L] == ' ' || s[L] == '>' || s[L] == '/' || s[L] == '\r' || s[L] == '\n' || s[L] == '\t')) return p;
    }
    return NULL;
}
static const char *rexa_end(const char *p, const char *end, const char *name)          /* behind </name> */
{
    int L = lstrlenA(name);
    for (; p < end - L - 2; p++) if (p[0] == '<' && p[1] == '/') { const char *s = p + 2, *c; for (c = s; c < end && *c != ':' && *c != '>'; c++) ; if (c < end && *c == ':') s = c + 1; if (!strncmp(s, name, L) && (s[L] == '>' || s[L] == ' ')) return p; }
    return end;
}
static void rexa_text(const char *p, const char *end, const char *name, char *out, int cb)      /* <name>text</name> */
{
    const char *t = rexa_tag(p, end, name), *e; char b[600]; int n;
    out[0] = 0; if (!t) return;
    while (t < end && *t != '>') t++;
    if (t >= end || t[-1] == '/') return;
    t++; for (e = t; e < end && *e != '<'; e++) ;
    n = (int)(e - t); if (n > 580) n = 580;
    /* (the attribute reader does the decoding) */
    b[0] = '<'; b[1] = 'x'; b[2] = ' '; b[3] = 'v'; b[4] = '='; b[5] = '\001'; memcpy(b + 6, t, n); b[6 + n] = '\001'; b[7 + n] = '>'; b[8 + n] = 0;
    { int k; char c = '"'; for (k = 6; k < 6 + n; k++) if (b[k] == '"') c = '\''; b[5] = b[6 + n] = c; }
    rexa_attr(b, b + 8 + n, "v", out, cb);
}
/* the 13 letters that stand for a publisher: 64 bits of the SHA-256 of its name in UTF-16, 5 bits each */
static void rexa_pubid(const char *publisher, char *out)
{
    static const char d[] = "0123456789abcdefghjkmnpqrstvwxyz"; WCHAR w[260]; BYTE h[64]; RXH_CTX c; int n, i, k; unsigned v;
    n = MultiByteToWideChar(CP_ACP, 0, publisher, -1, w, 260); if (n > 0) n--;
    rxh_init(&c, RXH_SHA256); rxh_update(&c, (const unsigned char *)w, (unsigned)n * 2); rxh_final(&c, h);
    for (i = 0; i < 13; i++) { v = 0; for (k = 0; k < 5; k++) { int bit = i * 5 + k; v = v << 1 | (bit < 64 ? (unsigned)(h[bit / 8] >> (7 - bit % 8) & 1) : 0); } out[i] = d[v]; }
    out[13] = 0;
}
static void rexa_ver(const char *s, WORD *v) { int i; for (i = 0; i < 4; i++) { DWORD n = 0; while (*s >= '0' && *s <= '9') n = n * 10 + *s++ - '0'; v[i] = (WORD)n; if (*s == '.') s++; } }
static int rexa_read(const char *x, DWORD n, REXAPPX *a)     /* the text of the manifest (UTF-8, or UTF-16 with a mark); 1 it is one */
{
    const char *end = x + n, *id, *ap, *ae, *t, *pr; char b[64];
    if (n > 3 && (BYTE)x[0] == 0xEF) x += 3;
    if ((id = rexa_tag(x, end, "Identity")) == NULL) return 0;
    rexa_attr(id, end, "Name", a->name, sizeof a->name); rexa_attr(id, end, "Publisher", a->publisher, sizeof a->publisher); rexa_attr(id, end, "Version", a->version, sizeof a->version);
    rexa_attr(id, end, "ProcessorArchitecture", a->arch, sizeof a->arch); rexa_attr(id, end, "ResourceId", a->resid, sizeof a->resid);
    if (!a->name[0] || !a->publisher[0]) return 0;
    if (!a->arch[0]) lstrcpyA(a->arch, "neutral");
    rexa_ver(a->version, a->ver); rexa_pubid(a->publisher, a->pubid);
    wsprintfA(a->full, "%s_%d.%d.%d.%d_%s_%s_%s", a->name, a->ver[0], a->ver[1], a->ver[2], a->ver[3], a->arch, a->resid, a->pubid); wsprintfA(a->family, "%s_%s", a->name, a->pubid);
    a->bundle = rexa_tag(x, end, "Bundle") != NULL;
    if ((pr = rexa_tag(x, end, "Properties")) != NULL) {
        const char *pe = rexa_end(pr, end, "Properties");
        rexa_text(pr, pe, "DisplayName", a->display, sizeof a->display); rexa_text(pr, pe, "PublisherDisplayName", a->pubdisp, sizeof a->pubdisp); rexa_text(pr, pe, "Description", a->desc, sizeof a->desc); rexa_text(pr, pe, "Logo", a->logo, sizeof a->logo);
        rexa_text(pr, pe, "Framework", b, sizeof b); a->framework = b[0] == 't' || b[0] == '1'; rexa_text(pr, pe, "ResourcePackage", b, sizeof b); a->resource = b[0] == 't' || b[0] == '1';
    }
    if ((t = rexa_tag(x, end, "TargetDeviceFamily")) != NULL) { rexa_attr(t, end, "MinVersion", a->minos, sizeof a->minos); rexa_attr(t, end, "Name", a->family0, sizeof a->family0); }
    for (t = x; a->ndep < 16 && (t = rexa_tag(t, end, "PackageDependency")) != NULL; t++) { rexa_attr(t, end, "Name", a->dep[a->ndep].name, 96); rexa_attr(t, end, "MinVersion", a->dep[a->ndep].minver, 32); a->ndep++; }
    for (ap = x; (ap = rexa_tag(ap, end, "Application")) != NULL; ap++) {
        if (a->napps++) continue;                            /* (the first one is the one that is started) */
        ae = rexa_end(ap, end, "Application");
        rexa_attr(ap, ae, "Id", a->app, sizeof a->app); rexa_attr(ap, ae, "Executable", a->exe, sizeof a->exe); rexa_attr(ap, ae, "EntryPoint", a->entry, sizeof a->entry); rexa_attr(ap, ae, "TrustLevel", a->trust, sizeof a->trust);
        if ((t = rexa_tag(ap, ae, "VisualElements")) != NULL) { rexa_attr(t, ae, "DisplayName", a->appname, sizeof a->appname); rexa_attr(t, ae, "BackgroundColor", a->bg, sizeof a->bg); if (!rexa_attr(t, ae, "Square150x150Logo", a->tile, sizeof a->tile)) rexa_attr(t, ae, "Logo", a->tile, sizeof a->tile); if (!rexa_attr(t, ae, "Square44x44Logo", a->small_, sizeof a->small_)) rexa_attr(t, ae, "SmallLogo", a->small_, sizeof a->small_); }
        if ((t = rexa_tag(ap, ae, "SplashScreen")) != NULL) { rexa_attr(t, ae, "Image", a->splash, sizeof a->splash); if (rexa_attr(t, ae, "BackgroundColor", b, sizeof b) && b[0]) lstrcpyA(a->bg, b); }
    }
    if (!a->appname[0]) lstrcpyA(a->appname, a->display);
    return 1;
}
static int rexa_file(const char *path, REXAPPX *a)
{
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); DWORD n, got = 0; char *b; int r = 0;
    if (h == INVALID_HANDLE_VALUE) return 0;
    n = GetFileSize(h, NULL);
    if (n && n < 0x200000UL && (b = (char *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n + 4)) != NULL) { if (ReadFile(h, b, n, &got, NULL) && got == n) r = rexa_read(b, n, a); HeapFree(GetProcessHeap(), 0, b); }
    CloseHandle(h);
    return r;
}
/* The package a program belongs to: the folder with AppxManifest.xml its EXE
 * lies in, or one above it.  (On the FAT of NT 3.1 the file is APPXMA~1.XML:
 * REXLDR also writes REXAPPX.XML, a copy with a name that stays.) */
static int rexa_find(const char *exe, REXAPPX *a)
{
    static const char *const f[] = { "\\REXAPPX.XML", "\\AppxManifest.xml" }; char d[MAX_PATH], p[MAX_PATH + 24]; int i, k, up;
    memset(a, 0, sizeof *a);
    for (i = 0; exe[i] && i < MAX_PATH - 1; i++) d[i] = exe[i];
    d[i] = 0;
    for (up = 0; up < 5; up++) {
        while (i > 0 && d[i - 1] != '\\') i--;
        if (i <= 1) break;
        d[--i] = 0;
        for (k = 0; k < 2; k++) { lstrcpyA(p, d); lstrcatA(p, f[k]); if (rexa_file(p, a)) { a->have = 1; lstrcpyA(a->dir, d); return 1; } }
    }
    memset(a, 0, sizeof *a);
    return 0;
}
#endif
