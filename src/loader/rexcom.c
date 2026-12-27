/*
 * RetroExtender - REXLDR: registration of the COM servers of ROSRT\.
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
 * Programs create the objects of components Windows brings by their class
 * id (Office 2007's setup reads its SETUP.XML with MSXML 3, class
 * {F5078F32-C551-11D3-89B9-0000F81FE221} - measured on NT 3.1: 80040154,
 * "class not registered").  On a system without such a component its ReactOS
 * counterpart is registered from RetroExtender's COM\ folder (rexldr.c,
 * com_servers).
 *
 * The registration script is in the DLL itself (resources of the type
 * WINE_REGISTRY, the format of ATL's registrar):
 *
 *     HKCR { NoRemove CLSID { '{...}' = s 'text' { InprocServer32 = s '%MODULE%'
 *            { val ThreadingModel = s 'Both' } } } }
 *
 * It is carried out here, without running the DLL.
 */
#include <windows.h>
#include <string.h>

void rexsys_trace(const char *what, const char *detail, DWORD a, DWORD b);   /* rexldr.c */

typedef struct { const char *p, *e; const char *mod; int del, n; } RGS;

static int word(RGS *r, char *o, int cap)       /* 0 end, 1 a word, else the character { } = */
{
    int n = 0, q = 0; const char *p = r->p;
    while (p < r->e && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n' || !*p)) p++;
    if (p >= r->e) { r->p = p; return 0; }
    if (*p == '{' || *p == '}' || *p == '=') { r->p = p + 1; return *p; }
    if (*p == '\'') { q = 1; p++; }
    while (p < r->e) {
        if (q ? *p == '\'' : (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n' || *p == '}' || *p == '=')) {
            if (!q) break;
            p++;
            if (p < r->e && *p == '\'') { if (n < cap - 1) o[n++] = '\''; p++; continue; }   /* '' */
            break;
        }
        if (*p == '%' && r->e - p > 8 && !memcmp(p, "%MODULE%", 8)) {
            const char *m = r->mod;
            while (*m && n < cap - 1) o[n++] = *m++;
            p += 8; continue;
        }
        if (n < cap - 1) o[n++] = *p;
        p++;
    }
    o[n] = 0; r->p = p;
    return 1;
}
static int peek(RGS *r) { const char *s = r->p; char t[4]; int k = word(r, t, sizeof t); if (k != '{' && k != '=') r->p = s; return k; }
static void del_tree(HKEY k, const char *sub)
{
    HKEY h; char n[260];
    if (RegOpenKeyExA(k, sub, 0, KEY_READ | KEY_WRITE, &h) != ERROR_SUCCESS) return;
    while (RegEnumKeyA(h, 0, n, sizeof n) == ERROR_SUCCESS) {
        HKEY t;
        del_tree(h, n);
        if (RegOpenKeyExA(h, n, 0, KEY_READ, &t) == ERROR_SUCCESS) { RegCloseKey(t); break; }     /* it stays: no endless loop */
    }
    RegCloseKey(h);
    RegDeleteKeyA(k, sub);
}
static void setval(HKEY k, const char *name, const char *type, const char *v)
{
    if (type[0] == 'd' || type[0] == 'D') {
        DWORD d = 0; const char *p = v; int hex = 0;
        if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) { hex = 1; p += 2; }
        for (; *p; p++) {
            int c = *p >= '0' && *p <= '9' ? *p - '0' : *p >= 'a' && *p <= 'f' ? *p - 'a' + 10 : *p >= 'A' && *p <= 'F' ? *p - 'A' + 10 : 99;
            if (c >= (hex ? 16 : 10)) break;
            d = d * (hex ? 16 : 10) + (DWORD)c;
        }
        RegSetValueExA(k, name, 0, REG_DWORD, (const BYTE *)&d, sizeof d);
    } else RegSetValueExA(k, name, 0, REG_SZ, (const BYTE *)v, (DWORD)lstrlenA(v) + 1);
}
/* the contents of one { } block for the key k (NULL: only read over it) */
static void block(RGS *r, HKEY k, int depth)
{
    char w[300], t[16], v[1024]; int c, keep;
    if (depth > 24) return;
    while ((c = word(r, w, sizeof w)) != 0 && c != '}') {
        HKEY s = NULL; DWORD disp;
        if (c != 1) continue;
        keep = 0;
        if (!lstrcmpiA(w, "val")) {
            if (word(r, w, sizeof w) != 1 || word(r, t, sizeof t) != '=' || word(r, t, sizeof t) != 1 || word(r, v, sizeof v) != 1) return;
            if (k && !r->del) setval(k, w, t, v);
            continue;
        }
        if (!lstrcmpiA(w, "NoRemove")) { keep = 1; if (word(r, w, sizeof w) != 1) return; }
        else if (!lstrcmpiA(w, "ForceRemove")) { if (word(r, w, sizeof w) != 1) return; }
        if (k && r->del) { if (keep) RegOpenKeyExA(k, w, 0, KEY_READ | KEY_WRITE, &s); }
        else if (k && RegCreateKeyExA(k, w, 0, NULL, 0, KEY_READ | KEY_WRITE, NULL, &s, &disp) == ERROR_SUCCESS) r->n++;
        c = peek(r);
        if (c == '=') {
            if (word(r, t, sizeof t) != 1 || word(r, v, sizeof v) != 1) { if (s) RegCloseKey(s); return; }
            if (s && !r->del) setval(s, NULL, t, v);
            c = peek(r);
        }
        if (c == '{') block(r, s, depth + 1);
        if (s) RegCloseKey(s);
        if (k && r->del && !keep) { del_tree(k, w); r->n++; }
    }
}

static WORD g16(const BYTE *p) { return (WORD)(p[0] | (p[1] << 8)); }
static DWORD g32(const BYTE *p) { return (DWORD)p[0] | ((DWORD)p[1] << 8) | ((DWORD)p[2] << 16) | ((DWORD)p[3] << 24); }
typedef struct { const BYTE *b, *r; DWORD n, va, rn; } RES;
/* entry i of the resource directory at offset at (relative to the resource section); its name or id into nm */
static DWORD ent(const RES *x, DWORD at, DWORD i, char *nm, int cap, int *dir)
{
    DWORD c, o; const BYTE *e; int k = 0;
    if (at + 16 > x->rn) return 0;
    c = (DWORD)g16(x->r + at + 12) + g16(x->r + at + 14);
    if (i >= c || at + 16 + i * 8 + 8 > x->rn) return 0;
    e = x->r + at + 16 + i * 8; o = g32(e);
    if (o & 0x80000000UL) {
        o &= 0x7FFFFFFFUL;
        if (o + 2 <= x->rn) { DWORD l = g16(x->r + o), j; for (j = 0; j < l && k < cap - 1 && o + 2 + 2 * j + 2 <= x->rn; j++) nm[k++] = (char)x->r[o + 2 + 2 * j]; }
        nm[k] = 0;
    } else wsprintfA(nm, "#%lu", o);
    o = g32(e + 4); *dir = (o & 0x80000000UL) != 0;
    return o & 0x7FFFFFFFUL;
}
/* DLL (a file) registered (del: taken out again) as the server at MODULE; how many keys, -1 when it has no script */
int rexcom_register(const char *dll, const char *module, int del)
{
    HANDLE h = CreateFileA(dll, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL); HANDLE m = NULL; const BYTE *b = NULL, *s;
    RES x; DWORD pe, ns, oh, i, t, lang, id; char nm[64]; int dir, n = -1;
    if (h == INVALID_HANDLE_VALUE) return -1;
    memset(&x, 0, sizeof x);
    x.n = GetFileSize(h, NULL);
    if (x.n != 0xFFFFFFFFUL && x.n > 0x200) m = CreateFileMappingA(h, NULL, PAGE_READONLY, 0, 0, NULL);
    if (m) b = (const BYTE *)MapViewOfFile(m, FILE_MAP_READ, 0, 0, 0);
    if (b && b[0] == 'M' && b[1] == 'Z' && (pe = g32(b + 0x3C)) < x.n - 0x180 && g32(b + pe) == 0x00004550UL) {
        ns = g16(b + pe + 6); oh = g16(b + pe + 20); x.b = b; x.va = g32(b + pe + 24 + (g16(b + pe + 24) == 0x20B ? 128 : 112));
        s = b + pe + 24 + oh;
        for (i = 0; i < ns && (DWORD)(s - b) + 40 <= x.n; i++, s += 40) {
            DWORD va = g32(s + 12), rs = g32(s + 16), rp = g32(s + 20);
            if (x.va && x.va >= va && x.va - va < rs && rp + rs <= x.n) { x.r = b + rp + (x.va - va); x.rn = rs - (x.va - va); break; }
        }
    }
    for (i = 0; x.r && (t = ent(&x, 0, i, nm, sizeof nm, &dir)) != 0; i++) {
        DWORD j;
        if (!dir || lstrcmpiA(nm, "WINE_REGISTRY")) continue;
        for (j = 0; (id = ent(&x, t, j, nm, sizeof nm, &dir)) != 0; j++) {
            RGS r; HKEY root; char w[16]; DWORD at, sz;
            lang = dir ? ent(&x, id, 0, nm, sizeof nm, &dir) : id;
            if (!lang || dir || lang + 8 > x.rn) continue;
            at = g32(x.r + lang); sz = g32(x.r + lang + 4);
            if (at < x.va || at - x.va >= x.rn || sz > x.rn - (at - x.va)) continue;
            r.p = (const char *)x.r + (at - x.va); r.e = r.p + sz; r.mod = module; r.del = del; r.n = 0;
            while (word(&r, w, sizeof w) == 1) {
                root = !lstrcmpiA(w, "HKCR") || !lstrcmpiA(w, "HKEY_CLASSES_ROOT") ? HKEY_CLASSES_ROOT :
                       !lstrcmpiA(w, "HKLM") || !lstrcmpiA(w, "HKEY_LOCAL_MACHINE") ? HKEY_LOCAL_MACHINE :
                       !lstrcmpiA(w, "HKCU") || !lstrcmpiA(w, "HKEY_CURRENT_USER") ? HKEY_CURRENT_USER : NULL;
                if (peek(&r) != '{') break;
                block(&r, root, 0);
            }
            n = (n < 0 ? 0 : n) + r.n;
        }
    }
    if (b) UnmapViewOfFile((LPVOID)b);
    if (m) CloseHandle(m);
    CloseHandle(h);
    rexsys_trace(del ? "REXLDR COM server taken out" : "REXLDR COM server registered", module, (DWORD)n, 0);
    return n;
}
