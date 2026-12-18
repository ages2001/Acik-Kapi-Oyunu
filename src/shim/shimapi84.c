/*
 * shimapi84.c - RetroExtender shim, batch 84: UTF-8 text streamed into a
 *               RichEdit control
 * by ages2001
 *
 * RichEdit 4.1 (MSFTEDIT, Windows XP SP1+) reads plain text that starts
 * with a UTF-8 byte-order mark (EF BB BF) as UTF-8.  The RichEdit of the
 * older systems - and the ReactOS one REX gives them - read it in the ANSI
 * code page: Inno Setup's licence pages showed "ï»¿HxD License ... MaÃ«l
 * HÃ¶rz" on NT 3.51.
 *
 * REXSHIM's SendMessage (bound on NT 3.x, shimapi22.c) hands EM_STREAMIN
 * here: for SF_TEXT without SF_UNICODE / SF_USECODEPAGE the first bytes of
 * the stream are read through the program's callback; a UTF-8 mark turns
 * the call into SF_TEXT | SF_USECODEPAGE with CP_UTF8 (the mark itself
 * left out), and the bytes read are handed to the control first.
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
typedef struct { RX_ES *orig; BYTE head[64]; LONG n, pos; } PEEK84;

static DWORD CALLBACK feed84(DWORD_PTR cookie, LPBYTE buf, LONG cb, LONG *got)
{
    PEEK84 *p = (PEEK84 *)cookie; LONG k;
    if (p->pos < p->n) {
        k = p->n - p->pos; if (k > cb) k = cb;
        memcpy(buf, p->head + p->pos, (size_t)k); p->pos += k;
        *got = k;
        return 0;
    }
    return p->orig->pfnCallback(p->orig->dwCookie, buf, cb, got);
}

/* 1: handled (the message was sent here, *r its result) */
int rexsh_streamin(HWND h, UINT m, WPARAM w, LPARAM l, int wide, LRESULT *r)
{
    RX_ES *es = (RX_ES *)l, mine; PEEK84 pk; LONG got = 0; DWORD e;
    if (m != RX_EM_STREAMIN || !es || !es->pfnCallback) return 0;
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
        pk.pos = 3;
        w = (w & 0xFFFF) | RX_SF_USECODEPAGE | ((WPARAM)CP_UTF8 << 16);
    }
    mine.dwCookie = (DWORD_PTR)&pk; mine.dwError = 0; mine.pfnCallback = feed84;
    *r = wide ? SendMessageW(h, m, w, (LPARAM)&mine) : SendMessageA(h, m, w, (LPARAM)&mine);
    es->dwError = mine.dwError;
    return 1;
}
