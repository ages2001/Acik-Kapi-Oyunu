/*
 * shimapi84.c - RetroExtender shim, batch 84: UTF-8 text streamed into a
 *               RichEdit control
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * RichEdit 4.1 (MSFTEDIT, Windows XP SP1+) reads plain text that starts
 * with a UTF-8 byte-order mark (EF BB BF) as UTF-8.  The RichEdit of the
 * older systems - and the ReactOS one REX gives them - read it in the ANSI
 * code page: Inno Setup's licence pages showed "ï»¿HxD License ... MaÃ«l
 * HÃ¶rz" on NT 3.51.
 *
 * REXSHIM's SendMessage (bound on NT 3.x, shimapi22.c) hands EM_STREAMIN
 * here: for SF_TEXT without SF_UNICODE / SF_USECODEPAGE the first bytes of
 * the stream are read through the program's callback; after a UTF-8 mark
 * the whole text is read, converted to UTF-16 here and streamed as
 * SF_TEXT | SF_UNICODE, which every RichEdit takes (RichEdit 2.0 ignores
 * SF_USECODEPAGE; measured on NT 3.51).  Without the mark the bytes read are
 * handed to the control first and the rest comes from the program as before.
 *
 * EM_SETTEXTEX with code page 65001 (UTF-8), which Rufus's About window uses
 * for RTF: Windows' RichEdit reads the bytes above 7Fh of the RTF as UTF-8,
 * ReactOS's in the ANSI code page ("Copyright Â© 2011").  RTF is
 * passed on with those characters as \u escapes, plain text as UTF-16.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"

#define RX_EM_STREAMIN 0x0449
#define RX_SF_TEXT 0x0001
#define RX_SF_UNICODE 0x0010
#define RX_SF_USECODEPAGE 0x0020

typedef DWORD (CALLBACK *RX_ESCB)(DWORD_PTR, LPBYTE, LONG, LONG *);
typedef struct { DWORD_PTR dwCookie; DWORD dwError; RX_ESCB pfnCallback; } RX_ES;
typedef struct { RX_ES *orig; BYTE head[64]; LONG n, pos; BYTE *all; LONG alln; } PEEK84;

/* UTF-8 -> UTF-16 (malformed bytes become U+FFFD); d NULL: count only */
static LONG u8to16_84(const BYTE *s, LONG n, WCHAR *d)
{
    LONG i = 0, o = 0;
    while (i < n) {
        unsigned c = s[i], cp, need, k;
        if (c < 0x80) { cp = c; need = 0; }
        else if (c >= 0xC2 && c <= 0xDF) { cp = c & 0x1F; need = 1; }
        else if (c >= 0xE0 && c <= 0xEF) { cp = c & 0x0F; need = 2; }
        else if (c >= 0xF0 && c <= 0xF4) { cp = c & 0x07; need = 3; }
        else { cp = 0xFFFD; need = 0; }
        for (k = 1; k <= need; k++) {
            if (i + (LONG)k >= n || (s[i + k] & 0xC0) != 0x80) break;
            cp = (cp << 6) | (s[i + k] & 0x3F);
        }
        if (k <= need) { cp = 0xFFFD; i += k; } else i += need + 1;
        if (cp >= 0x10000 && cp <= 0x10FFFF) {
            if (d) { d[o] = (WCHAR)(0xD800 + ((cp - 0x10000) >> 10)); d[o + 1] = (WCHAR)(0xDC00 + ((cp - 0x10000) & 0x3FF)); }
            o += 2;
        } else { if (d) d[o] = (WCHAR)(cp > 0xFFFF ? 0xFFFD : cp); o++; }
    }
    return o;
}

static DWORD CALLBACK feed84(DWORD_PTR cookie, LPBYTE buf, LONG cb, LONG *got)
{
    PEEK84 *p = (PEEK84 *)cookie; LONG k;
    if (p->all) {                                       /* the converted text */
        k = p->alln - p->pos; if (k > cb) k = cb; if (k < 0) k = 0;
        memcpy(buf, p->all + p->pos, (size_t)k); p->pos += k;
        *got = k;
        return 0;
    }
    if (p->pos < p->n) {
        k = p->n - p->pos; if (k > cb) k = cb;
        memcpy(buf, p->head + p->pos, (size_t)k); p->pos += k;
        *got = k;
        return 0;
    }
    return p->orig->pfnCallback(p->orig->dwCookie, buf, cb, got);
}

void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
/* 1: handled (the message was sent here, *r its result) */
int rexsh_streamin(HWND h, UINT m, WPARAM w, LPARAM l, int wide, LRESULT *r)
{
    RX_ES *es = (RX_ES *)l, mine; PEEK84 pk; LONG got = 0; DWORD e;
    if (m != RX_EM_STREAMIN || !es || !es->pfnCallback) return 0;
    rexsh_trace("EM_STREAMIN", "", (DWORD)w, 0);
    if (!(w & RX_SF_TEXT) || (w & (RX_SF_UNICODE | RX_SF_USECODEPAGE))) return 0;
    memset(&pk, 0, sizeof pk); pk.orig = es;
    /* the first bytes: a short read is fine, the callback says how many */
    while (pk.n < 3) {
        got = 0;
        e = es->pfnCallback(es->dwCookie, pk.head + pk.n, (LONG)sizeof pk.head - pk.n, &got);
        if (e || got <= 0) break;
        pk.n += got;
    }
    if (pk.n >= 3 && pk.head[0] == 0xEF && pk.head[1] == 0xBB && pk.head[2] == 0xBF) {
        /* all of it, then UTF-16 */
        LONG cap = 65536, n = pk.n - 3, wn; BYTE *b = (BYTE *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)cap);
        if (b) {
            memcpy(b, pk.head + 3, (size_t)n);
            for (;;) {
                if (cap - n < 4096) { BYTE *nb = (BYTE *)HeapReAlloc(GetProcessHeap(), 0, b, (SIZE_T)cap * 2); if (!nb) break; b = nb; cap *= 2; }
                got = 0;
                if (es->pfnCallback(es->dwCookie, b + n, cap - n, &got) || got <= 0) break;
                n += got;
            }
            wn = u8to16_84(b, n, NULL);
            pk.all = (BYTE *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)(wn + 1) * sizeof(WCHAR));
            if (pk.all) { u8to16_84(b, n, (WCHAR *)pk.all); pk.alln = wn * (LONG)sizeof(WCHAR); pk.pos = 0; w = (w & 0xFFFF) | RX_SF_UNICODE; }
            HeapFree(GetProcessHeap(), 0, b);
        }
    }
    mine.dwCookie = (DWORD_PTR)&pk; mine.dwError = 0; mine.pfnCallback = feed84;
    *r = wide ? SendMessageW(h, m, w, (LPARAM)&mine) : SendMessageA(h, m, w, (LPARAM)&mine);
    es->dwError = mine.dwError;
    if (pk.all) HeapFree(GetProcessHeap(), 0, pk.all);
    return 1;
}

/* EM_SETTEXTEX (SETTEXTEX { DWORD flags; UINT codepage; }, text).  1: sent here */
int rexsh_settextex(HWND h, WPARAM w, LPARAM l, int wide, LRESULT *r)
{
    const DWORD *st = (const DWORD *)w; const BYTE *s = (const BYTE *)l; DWORD t[2]; LONG n, i, wn, o = 0; WCHAR *u; BYTE *b;
    if (!st || !s || st[1] != 65001UL) return 0;
    for (n = 0, i = 0; s[n]; n++) if (s[n] >= 0x80) i = 1;
    if (!i) return 0;
    t[0] = st[0];
    if (s[0] == '{' && s[1] == '\\' && (s[2] == 'r' || s[2] == 'u')) {          /* "{\rtf", "{\urtf" */
        t[1] = 0 /* CP_ACP */;
        b = (BYTE *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)n * 6 + 16);          /* two bytes or more become "\u-12345?" */
        if (!b) return 0;
        for (i = 0; i < n; ) {
            WCHAR c[2]; LONG k, j;
            if (s[i] < 0x80) { b[o++] = s[i++]; continue; }
            for (k = 1; i + k < n && (s[i + k] & 0xC0) == 0x80 && k < 4; k++) ;
            wn = u8to16_84(s + i, k, NULL);
            if (wn > 2) wn = 1, c[0] = 0xFFFD; else u8to16_84(s + i, k, c);
            for (j = 0; j < wn; j++) o += wsprintfA((char *)b + o, "\\u%d?", (int)(short)c[j]);
            i += k;
        }
        b[o] = 0;
        *r = wide ? SendMessageW(h, 0x0461, (WPARAM)t, (LPARAM)b) : SendMessageA(h, 0x0461, (WPARAM)t, (LPARAM)b);
        HeapFree(GetProcessHeap(), 0, b);
        return 1;
    }
    wn = u8to16_84(s, n, NULL);
    u = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)(wn + 1) * sizeof(WCHAR));
    if (!u) return 0;
    u8to16_84(s, n, u); u[wn] = 0;
    t[1] = 1200;                                                                /* CP_UNICODE */
    *r = wide ? SendMessageW(h, 0x0461, (WPARAM)t, (LPARAM)u) : SendMessageA(h, 0x0461, (WPARAM)t, (LPARAM)u);
    HeapFree(GetProcessHeap(), 0, u);
    return 1;
}
