/*
 * rexuni8.c - REXUNI.DLL batch 8: window procedures and messages
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * On Windows 95 / 98 / ME every window is an ANSI window: the system sends
 * WM_SETTEXT, WM_GETTEXT, WM_CREATE, WM_CHAR, LB_ADDSTRING ... with ANSI text
 * and its own controls want them so.  A UNICODE program expects the opposite
 * from every procedure it registers and gives UTF-16 to every procedure it
 * calls.  Windows NT keeps for each procedure which form it wants and
 * converts where the two meet; so does this file, with two kinds of stubs:
 *
 *   "AW"  stands in the window (or the class) in place of the program's
 *         procedure.  The system calls it with ANSI text, the program's
 *         procedure gets UTF-16.
 *   "WA"  is what the program gets as "the previous procedure" when that is
 *         an ANSI one (the system's Edit, a dialog's DefDlgProcA).  Called
 *         with UTF-16 - through CallWindowProcW or directly - it calls the
 *         ANSI procedure with ANSI text.
 *
 * So RegisterClassW, SetWindowLongW, GetClassInfoW, SetClassLongW give the
 * system AW stubs and the program its own procedures or WA stubs, and
 * SetWindowLongW(GWL_WNDPROC, what it returned before) puts back exactly what
 * was there.
 *
 * Between two UTF-16 procedures of one process no text has to become ANSI on
 * the way: a text message to a window whose top procedure is an AW stub
 * travels in a registered message (packet), so characters outside the code
 * page of the system arrive (the common controls of RetroExtender's own
 * RXCOMCTL.DLL draw them - TextOutW and ExtTextOutW are real on Windows 95).
 *
 * Measured before (Windows 95 RTM, 7-Zip 26.06): the window procedure of a
 * UNICODE class got the ANSI text of a WM_SETTEXT, passed it on with
 * SendMessageW and the text was converted a second time: "?" in 7-Zip's
 * address box.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "../common/rexpeek.h"
#include "rexlegacy.h"
#include "unimsg.h"
#include "unifit.h"
#include "unitrace.h"

#define U
#ifndef WM_NOTIFYFORMAT
#define WM_NOTIFYFORMAT 0x0055
#endif
#define NF_QUERY_ 3
#define NFR_UNICODE_ 2

/* ---- text buffers -------------------------------------------------------- */
static LPVOID mem8(DWORD cb) { return HeapAlloc(GetProcessHeap(), 0, cb); }
static void mfree8(LPVOID p) { if (p) HeapFree(GetProcessHeap(), 0, p); }

char *rexu8_a(UBUFA *o, LPCWSTR w, int n)
{
    int k;
    o->heap = NULL;
    if (!w) return NULL;
    if (n < 0) { n = 0; while (w[n]) n++; }
    if (!n) { o->b[0] = 0; return o->b; }
    k = n < (int)sizeof o->b ? rexu_fit_a(w, n, o->b, sizeof o->b - 1) : 0;
    if (k > 0) { o->b[k] = 0; return o->b; }
    k = rexu_fit_a(w, n, NULL, 0);
    o->heap = (char *)mem8((DWORD)k + 2);
    if (!o->heap) { o->b[0] = 0; return o->b; }
    if (k) k = rexu_fit_a(w, n, o->heap, k + 1);
    o->heap[k] = 0;
    return o->heap;
}
WCHAR *rexu8_w(UBUFW *o, LPCSTR a, int n)
{
    int k;
    o->heap = NULL;
    if (!a) return NULL;
    if (n < 0) n = lstrlenA(a);
    if (!n) { o->b[0] = 0; return o->b; }
    k = n < (int)(sizeof o->b / sizeof o->b[0]) ? MultiByteToWideChar(CP_ACP, 0, a, n, o->b, sizeof o->b / sizeof o->b[0] - 1) : 0;
    if (k > 0) { o->b[k] = 0; return o->b; }
    o->heap = (WCHAR *)mem8((DWORD)(n + 1) * sizeof(WCHAR));
    if (!o->heap) { o->b[0] = 0; return o->b; }
    k = MultiByteToWideChar(CP_ACP, 0, a, n, o->heap, n);
    o->heap[k] = 0;
    return o->heap;
}
void rexu8_fa(UBUFA *o) { mfree8(o->heap); }
void rexu8_fw(UBUFW *o) { mfree8(o->heap); }
/* text into a buffer of cap characters, cut to fit and ended by NUL; its length */
static int put_w(LPCSTR a, int na, LPWSTR w, int cap)
{
    UBUFW b; WCHAR *s; int n = 0;
    if (!w || cap <= 0) return 0;
    s = rexu8_w(&b, a, na);
    if (s) for (; n < cap - 1 && s[n]; n++) w[n] = s[n];
    w[n] = 0;
    rexu8_fw(&b);
    return n;
}
static int put_a(LPCWSTR w, int nw, char *a, int cap)
{
    UBUFA b; char *s; int n = 0;
    if (!a || cap <= 0) return 0;
    s = rexu8_a(&b, w, nw);
    if (s) for (; n < cap - 1 && s[n]; n++) {
        if (IsDBCSLeadByte((BYTE)s[n])) { if (n + 1 >= cap - 1 || !s[n + 1]) break; a[n] = s[n]; n++; }
        a[n] = s[n];
    }
    a[n] = 0;
    rexu8_fa(&b);
    return n;
}
static int is_ptr(LPARAM l) { return ((ULONG_PTR)l >> 16) != 0; }
static int dbcs8(void) { static int d = -1; if (d < 0) { CPINFO c; d = GetCPInfo(CP_ACP, &c) && c.MaxCharSize > 1; } return d; }

/* ---- characters typed: in the code page of the keyboard layout ----------- */
static UINT key_cp(void)
{
    typedef HKL (WINAPI *P)(DWORD);
    static P gkl; static int asked; static HKL last; static UINT cp; HKL k; char b[12];
    if (!asked) { gkl = (P)rexl_proc("USER32.DLL", "GetKeyboardLayout"); asked = 1; }
    k = gkl ? gkl(0) : NULL;
    if (!cp || k != last) {
        UINT c = 0; int i;
        if (GetLocaleInfoA(k ? MAKELCID(LOWORD((ULONG_PTR)k), SORT_DEFAULT) : LOCALE_USER_DEFAULT, 0x1004 /* LOCALE_IDEFAULTANSICODEPAGE */, b, sizeof b))
            for (i = 0; b[i] >= '0' && b[i] <= '9'; i++) c = c * 10 + (UINT)(b[i] - '0');
        cp = c && IsValidCodePage(c) ? c : GetACP();
        last = k;
    }
    return cp;
}
static WCHAR ch_w(BYTE lead, BYTE c)
{
    char b[2]; WCHAR w[2]; int n = 1;
    if (!lead && c < 0x80) return (WCHAR)c;
    if (lead) { b[0] = (char)lead; b[1] = (char)c; n = 2; } else b[0] = (char)c;
    w[0] = 0;
    MultiByteToWideChar(key_cp(), 0, b, n, w, 2);
    return w[0] ? w[0] : (WCHAR)c;
}
/* the byte or two bytes of a character; 0: the code page has none */
static int ch_a(WCHAR w, BYTE *o)
{
    char b[4]; int n; BOOL used = FALSE;
    if (w < 0x80) { o[0] = (BYTE)w; return 1; }
    n = WideCharToMultiByte(key_cp(), 0, &w, 1, b, sizeof b, NULL, &used);
    if (n < 1 || n > 2 || used) return 0;
    o[0] = (BYTE)b[0]; o[1] = (BYTE)b[1];
    return n;
}
static int ch_msg(UINT m) { return m == WM_CHAR || m == WM_SYSCHAR || m == WM_DEADCHAR || m == WM_SYSDEADCHAR; }

/* ---- stubs --------------------------------------------------------------- */
#define K_AW 1
#define K_WA 2
#define K_HK 3                                          /* a hook procedure (rexu8_hook) */
typedef struct STUB { BYTE code[16]; FARPROC proc; struct STUB *next; int kind, id; } STUB;      /* 32 bytes */
#define PER_BLOCK 512
static STUB *g_blk[256], *g_hash[128];
static int g_nblk, g_used = PER_BLOCK;
static CRITICAL_SECTION g_cs8; static long g_cs8i;
static void lock8(void) { rexl_cs_once(&g_cs8i, &g_cs8); EnterCriticalSection(&g_cs8); }
static void unlock8(void) { LeaveCriticalSection(&g_cs8); }

static LRESULT CALLBACK aw_entry(STUB *s, HWND h, UINT m, WPARAM wp, LPARAM lp);
static LRESULT CALLBACK wa_entry(STUB *s, HWND h, UINT m, WPARAM wp, LPARAM lp);
static LRESULT CALLBACK hk_entry(STUB *s, int code, WPARAM wp, LPARAM lp);

/* the stub at this address, or NULL (no memory is read) */
static STUB *stub_of(const void *a)
{
    int i;
    for (i = g_nblk - 1; i >= 0; i--) {
        ULONG_PTR d = (ULONG_PTR)a - (ULONG_PTR)g_blk[i];
        if (d < PER_BLOCK * sizeof(STUB)) return d % sizeof(STUB) ? NULL : (STUB *)a;
    }
    return NULL;
}
static STUB *stub_find(FARPROC p, int kind, int id, unsigned k)
{
    STUB *s;
    for (s = g_hash[k]; s; s = s->next) if (s->proc == p && s->kind == kind && s->id == id) return s;
    return NULL;
}
static FARPROC stub_get(FARPROC p, int kind, int id)
{
    unsigned k = (unsigned)(((ULONG_PTR)p >> 4) ^ ((ULONG_PTR)p >> 12)) & 127; STUB *s; BYTE *c; FARPROC to;
    s = stub_find(p, kind, id, k);
    if (s) return (FARPROC)s;
    lock8();
    s = stub_find(p, kind, id, k);
    if (!s) {
        if (g_used == PER_BLOCK && g_nblk < 256) {
            STUB *b = (STUB *)VirtualAlloc(NULL, PER_BLOCK * sizeof(STUB), MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
            if (b) { g_blk[g_nblk++] = b; g_used = 0; }
        }
        if (g_used < PER_BLOCK) {
            s = &g_blk[g_nblk - 1][g_used++];
            s->proc = p; s->kind = kind; s->id = id;
            /* the caller's arguments with the stub's address in front of them:
             * pop eax / push s / push eax / jmp entry */
            to = kind == K_AW ? (FARPROC)aw_entry : kind == K_WA ? (FARPROC)wa_entry : (FARPROC)hk_entry;
            c = s->code;
            c[0] = 0x58; c[1] = 0x68; *(DWORD *)(c + 2) = (DWORD)(ULONG_PTR)s; c[6] = 0x50;
            c[7] = 0xE9; *(DWORD *)(c + 8) = (DWORD)((ULONG_PTR)to - (ULONG_PTR)(c + 12));
            s->next = g_hash[k]; g_hash[k] = s;
        }
    }
    unlock8();
    return s ? (FARPROC)s : p;
}
/* what the system gets for a procedure of the program ... */
WNDPROC rexu8_tosys(WNDPROC p)
{
    STUB *s;
    if (!p) return p;
    s = stub_of((const void *)p);
    if (s) return s->kind == K_WA ? (WNDPROC)s->proc : p;
    if ((ULONG_PTR)p >= 0x80000000UL) return p;           /* the system's own (its memory is shared by all) */
    return (WNDPROC)stub_get((FARPROC)p, K_AW, 0);
}
/* ... and the program for one of the system's */
WNDPROC rexu8_toapp(WNDPROC p)
{
    STUB *s;
    if (!p) return p;
    s = stub_of((const void *)p);
    if (s) return s->kind == K_AW ? (WNDPROC)s->proc : p;
    return (WNDPROC)stub_get((FARPROC)p, K_WA, 0);
}
/* the AW stub on top of a window of this process, or NULL */
static STUB *wide_top(HWND h)
{
    DWORD pid = 0; STUB *s;
    if (!g_nblk || !h || h == HWND_BROADCAST) return NULL;
    GetWindowThreadProcessId(h, &pid);
    if (pid != GetCurrentProcessId()) return NULL;
    s = stub_of((const void *)(ULONG_PTR)GetWindowLongA(h, GWL_WNDPROC));
    return s && s->kind == K_AW ? s : NULL;
}

/* ---- packets: a message of UTF-16 text to a UTF-16 procedure -------------- */
typedef struct { UINT m; WPARAM wp; LPARAM lp; } PKT;
#define PKT_WP 0x52455855UL
static UINT g_pkt, g_chr;
static void pkt_init(void)
{
    if (g_pkt) return;
    g_chr = RegisterWindowMessageA("RetroExtender UTF-16 character");
    g_pkt = RegisterWindowMessageA("RetroExtender UTF-16 message");
}

/* ---- which messages carry text -------------------------------------------- */
/* list and combo boxes whose items are the program's data, not text */
static int has_str(HWND h, UINT m)
{
    DWORD st = (DWORD)GetWindowLongA(h, GWL_STYLE);
    if (!(st & 0x30)) return 1;                             /* not owner-drawn */
    return (st & (m < 0x0180 ? 0x200UL /* CBS_HASSTRINGS */ : 0x40UL /* LBS_HASSTRINGS */)) != 0;
}
enum { T_NONE, T_IN, T_ITEM, T_GET, T_LEN, T_LINE, T_GETITEM, T_CREATE, T_MDI, T_CHAR, T_LOCHAR };
static int text_kind(UINT m)
{
    switch (m) {
    case WM_SETTEXT: case WM_SETTINGCHANGE: case WM_DEVMODECHANGE: case EM_REPLACESEL: case CB_DIR: case LB_DIR: case 0x0196 /* LB_ADDFILE */: return T_IN;
    case CB_ADDSTRING: case CB_INSERTSTRING: case CB_FINDSTRING: case CB_SELECTSTRING: case CB_FINDSTRINGEXACT:
    case LB_ADDSTRING: case LB_INSERTSTRING: case LB_FINDSTRING: case LB_SELECTSTRING: case LB_FINDSTRINGEXACT: return T_ITEM;
    case WM_GETTEXT: case WM_ASKCBFORMATNAME: return T_GET;
    case WM_GETTEXTLENGTH: return T_LEN;
    case EM_GETLINE: return T_LINE;
    case LB_GETTEXT: case CB_GETLBTEXT: return T_GETITEM;
    case WM_NCCREATE: case WM_CREATE: return T_CREATE;
    case WM_MDICREATE: return T_MDI;
    case WM_CHAR: case WM_SYSCHAR: case WM_DEADCHAR: case WM_SYSDEADCHAR: case 0x0286 /* WM_IME_CHAR */: return T_CHAR;
    case WM_CHARTOITEM: case WM_MENUCHAR: case EM_SETPASSWORDCHAR: return T_LOCHAR;
    }
    return T_NONE;
}

/* ---- CREATESTRUCT ----------------------------------------------------------- */
/* converted CREATESTRUCTs in flight: when the program passes the wide copy on
 * to DefWindowProcW, the system must get the ANSI original back */
static struct { const void *w; void *a; } g_csx[64];
static int cs_push(const void *w, void *a)
{
    int i;
    lock8();
    for (i = 0; i < 64; i++) if (!g_csx[i].w) { g_csx[i].a = a; g_csx[i].w = w; break; }
    unlock8();
    return i;
}
static void cs_pop(int i) { if (i >= 0 && i < 64) g_csx[i].w = NULL; }
static void *cs_original(LPARAM lp)
{
    int i;
    for (i = 0; i < 64; i++) if (g_csx[i].w == (const void *)lp) return g_csx[i].a;
    return NULL;
}
/* the text and class CreateWindowExW was called with, while the ANSI call
 * creates the window: WM_NCCREATE and WM_CREATE show them unchanged */
typedef struct PEND { struct PEND *next; DWORD tid; LPCWSTR name; LPCSTR an; } PEND;
static PEND *g_pend;
static LPCWSTR pend_name(LPCSTR a)
{
    PEND *p; DWORD t = GetCurrentThreadId(); LPCWSTR r = NULL;
    lock8();
    for (p = g_pend; p; p = p->next) if (p->tid == t) break;    /* the innermost of this thread */
    if (p && p->name && p->an && a && !strcmp(p->an, a)) r = p->name;
    unlock8();
    return r;
}

/* ---- ANSI in, a UTF-16 procedure ------------------------------------------- */
LRESULT rexu8_a2w(UCALL call, void *ctx, HWND h, UINT m, WPARAM wp, LPARAM lp)
{
    LRESULT r;
    switch (text_kind(m)) {
    case T_ITEM:
        if (!has_str(h, m)) break;                          /* fall through */
    case T_IN: {
        UBUFW b;
        if (!is_ptr(lp)) break;
        r = call(ctx, h, m, wp, (LPARAM)rexu8_w(&b, (LPCSTR)lp, -1));
        rexu8_fw(&b);
        return r;
    }
    case T_GET: {
        LPWSTR b;
        if (!wp || !is_ptr(lp)) break;
        b = (LPWSTR)mem8(((DWORD)wp + 1) * sizeof(WCHAR));
        if (!b) { *(char *)lp = 0; return 0; }
        b[0] = 0;
        r = call(ctx, h, m, wp, (LPARAM)b);
        b[wp - 1] = 0;
        r = put_a(b, -1, (char *)lp, (int)wp);
        mfree8(b);
        return r;
    }
    case T_LEN:
        r = call(ctx, h, m, wp, lp);
        return dbcs8() ? r * 2 : r;                         /* never less than it needs */
    case T_LINE: {
        LPWSTR b; WORD n; UBUFA t; char *s; int k;
        if (!is_ptr(lp) || !(n = *(WORD *)lp)) break;
        b = (LPWSTR)mem8(((DWORD)n + 2) * sizeof(WCHAR));
        if (!b) return 0;
        *(WORD *)b = n;
        r = call(ctx, h, m, wp, (LPARAM)b);
        if (r < 0 || r > n) r = 0;
        s = rexu8_a(&t, b, (int)r); k = lstrlenA(s);
        if (k > n) k = n;
        memcpy((char *)lp, s, (size_t)k); if (k < n) ((char *)lp)[k] = 0;
        rexu8_fa(&t); mfree8(b);
        return k;
    }
    case T_GETITEM: {
        LPWSTR b; LRESULT n;
        if (!is_ptr(lp) || !has_str(h, m)) break;
        n = call(ctx, h, m == LB_GETTEXT ? LB_GETTEXTLEN : CB_GETLBTEXTLEN, wp, 0);
        if (n < 0) return n;
        b = (LPWSTR)mem8(((DWORD)n + 2) * sizeof(WCHAR));
        if (!b) return -1;
        b[0] = 0;
        r = call(ctx, h, m, wp, (LPARAM)b);
        if (r >= 0) { b[n + 1] = 0; r = put_a(b, -1, (char *)lp, (int)n * 2 + 2); }
        mfree8(b);
        return r;
    }
    case T_CREATE: {
        CREATESTRUCTA *ca = (CREATESTRUCTA *)lp; CREATESTRUCTW cw; UBUFW n, c; int slot; LPCWSTR own;
        if (!is_ptr(lp)) break;
        n.heap = c.heap = NULL;
        memcpy(&cw, ca, sizeof cw);
        if (is_ptr((LPARAM)ca->lpszName) && (BYTE)ca->lpszName[0] != 0xFF) {
            own = pend_name(ca->lpszName);
            cw.lpszName = own ? own : rexu8_w(&n, ca->lpszName, -1);
        }
        if (is_ptr((LPARAM)ca->lpszClass)) cw.lpszClass = rexu8_w(&c, ca->lpszClass, -1);
        slot = cs_push(&cw, ca);
        r = call(ctx, h, m, wp, (LPARAM)&cw);
        cs_pop(slot);
        /* a program may change the size and the style here */
        if (m == WM_NCCREATE) { ca->x = cw.x; ca->y = cw.y; ca->cx = cw.cx; ca->cy = cw.cy; ca->style = cw.style; }
        rexu8_fw(&n); rexu8_fw(&c);
        return r;
    }
    case T_MDI: {
        MDICREATESTRUCTA *a = (MDICREATESTRUCTA *)lp; MDICREATESTRUCTW w; UBUFW c, t;
        if (!is_ptr(lp)) break;
        c.heap = t.heap = NULL;
        memcpy(&w, a, sizeof w);
        if (is_ptr((LPARAM)a->szClass)) w.szClass = rexu8_w(&c, a->szClass, -1);
        if (is_ptr((LPARAM)a->szTitle)) w.szTitle = rexu8_w(&t, a->szTitle, -1);
        r = call(ctx, h, m, wp, (LPARAM)&w);
        rexu8_fw(&c); rexu8_fw(&t);
        return r;
    }
    case T_CHAR: {
        static HWND lh; static BYTE lead; BYTE c = (BYTE)wp, l;
        if (wp > 0xFF || c < 0x80) { lead = 0; break; }
        if (m == WM_CHAR && dbcs8()) {                       /* two bytes, two messages, one character */
            if (lead && lh == h) { l = lead; lead = 0; return call(ctx, h, m, (WPARAM)ch_w(l, c), lp); }
            if (IsDBCSLeadByteEx(key_cp(), c)) { lead = c; lh = h; return 0; }
        }
        return call(ctx, h, m, (WPARAM)ch_w(0, c), lp);
    }
    case T_LOCHAR:
        if (LOWORD(wp) > 0xFF || LOBYTE(LOWORD(wp)) < 0x80) break;
        return call(ctx, h, m, (WPARAM)MAKELONG(ch_w(0, LOBYTE(LOWORD(wp))), HIWORD(wp)), lp);
    default:
        if (m == WM_NOTIFY && lp && rexu5_notify(call, ctx, h, wp, lp, &r)) return r;
        if (m >= 0xC000 && lp && rexu9_cdmsg(call, ctx, h, m, wp, lp, &r)) return r;
        break;
    }
    return call(ctx, h, m, wp, lp);
}

/* ---- UTF-16 in, an ANSI procedure ------------------------------------------- */
LRESULT rexu8_w2a(UCALL call, void *ctx, HWND h, UINT m, WPARAM wp, LPARAM lp)
{
    LRESULT r;
    switch (text_kind(m)) {
    case T_ITEM:
        if (!has_str(h, m)) break;                          /* fall through */
    case T_IN: {
        UBUFA b;
        if (!is_ptr(lp)) break;
        r = call(ctx, h, m, wp, (LPARAM)rexu8_a(&b, (LPCWSTR)lp, -1));
        rexu8_fa(&b);
        return r;
    }
    case T_GET: {
        char *b; DWORD cb = ((DWORD)wp) * (dbcs8() ? 2 : 1);
        if (!wp || !is_ptr(lp)) break;
        b = (char *)mem8(cb + 2);
        if (!b) { *(LPWSTR)lp = 0; return 0; }
        b[0] = 0;
        call(ctx, h, m, (WPARAM)cb, (LPARAM)b);
        b[cb] = 0;
        r = put_w(b, -1, (LPWSTR)lp, (int)wp);
        mfree8(b);
        return r;
    }
    case T_LEN:
        r = call(ctx, h, m, wp, lp);
        if (r > 0 && dbcs8()) {
            char *b = (char *)mem8((DWORD)r + 2);
            if (b) { b[0] = 0; call(ctx, h, WM_GETTEXT, (WPARAM)(r + 1), (LPARAM)b); r = MultiByteToWideChar(CP_ACP, 0, b, -1, NULL, 0) - 1; if (r < 0) r = 0; mfree8(b); }
        }
        return r;
    case T_LINE: {
        char *b; WORD n; UBUFW t; WCHAR *s; int k; DWORD cb;
        if (!is_ptr(lp) || !(n = *(WORD *)lp)) break;
        cb = (DWORD)n * (dbcs8() ? 2 : 1); if (cb > 0xFFFE) cb = 0xFFFE;
        b = (char *)mem8(cb + 4);
        if (!b) return 0;
        *(WORD *)b = (WORD)cb;
        r = call(ctx, h, m, wp, (LPARAM)b);
        if (r < 0 || (DWORD)r > cb) r = 0;
        s = rexu8_w(&t, b, (int)r);
        for (k = 0; k < n && s[k]; k++) ((LPWSTR)lp)[k] = s[k];
        if (k < n) ((LPWSTR)lp)[k] = 0;
        rexu8_fw(&t); mfree8(b);
        return k;
    }
    case T_GETITEM: {
        char *b; LRESULT n;
        if (!is_ptr(lp) || !has_str(h, m)) break;
        n = call(ctx, h, m == LB_GETTEXT ? LB_GETTEXTLEN : CB_GETLBTEXTLEN, wp, 0);
        if (n < 0) return n;
        b = (char *)mem8((DWORD)n + 4);
        if (!b) return -1;
        b[0] = 0;
        r = call(ctx, h, m, wp, (LPARAM)b);
        if (r >= 0) { b[n + 1] = 0; r = put_w(b, -1, (LPWSTR)lp, (int)n + 1); }
        mfree8(b);
        return r;
    }
    case T_CREATE: {
        CREATESTRUCTW *cw = (CREATESTRUCTW *)lp; CREATESTRUCTA ca; UBUFA n, c; void *own;
        if (!is_ptr(lp)) break;
        own = cs_original(lp);
        if (own) return call(ctx, h, m, wp, (LPARAM)own);
        n.heap = c.heap = NULL;
        memcpy(&ca, cw, sizeof ca);
        if (is_ptr((LPARAM)cw->lpszName) && cw->lpszName[0] != 0xFFFF) ca.lpszName = rexu8_a(&n, cw->lpszName, -1);
        if (is_ptr((LPARAM)cw->lpszClass)) ca.lpszClass = rexu8_a(&c, cw->lpszClass, -1);
        r = call(ctx, h, m, wp, (LPARAM)&ca);
        rexu8_fa(&n); rexu8_fa(&c);
        return r;
    }
    case T_MDI: {
        MDICREATESTRUCTW *w = (MDICREATESTRUCTW *)lp; MDICREATESTRUCTA a; UBUFA c, t;
        if (!is_ptr(lp)) break;
        c.heap = t.heap = NULL;
        memcpy(&a, w, sizeof a);
        if (is_ptr((LPARAM)w->szClass)) a.szClass = rexu8_a(&c, w->szClass, -1);
        if (is_ptr((LPARAM)w->szTitle)) a.szTitle = rexu8_a(&t, w->szTitle, -1);
        r = call(ctx, h, m, wp, (LPARAM)&a);
        rexu8_fa(&c); rexu8_fa(&t);
        return r;
    }
    case T_CHAR: {
        BYTE c[2]; int n;
        if (LOWORD(wp) < 0x80) break;
        n = ch_a((WCHAR)wp, c);
        if (n == 2) { call(ctx, h, m, c[0], lp); return call(ctx, h, m, c[1], lp); }
        return call(ctx, h, m, n ? (WPARAM)c[0] : (WPARAM)'?', lp);
    }
    case T_LOCHAR: {
        BYTE c[2];
        if (LOWORD(wp) < 0x80) break;
        if (ch_a((WCHAR)LOWORD(wp), c) != 1) c[0] = m == EM_SETPASSWORDCHAR ? '*' : '?';      /* (U+25CF is in no code page) */
        return call(ctx, h, m, (WPARAM)MAKELONG(c[0], HIWORD(wp)), lp);
    }
    }
    return call(ctx, h, m, wp, lp);
}

/* ---- the stubs' own code ------------------------------------------------------ */
static LRESULT call_proc(void *ctx, HWND h, UINT m, WPARAM wp, LPARAM lp) { return ((WNDPROC)ctx)(h, m, wp, lp); }
static LRESULT call_cwp(void *ctx, HWND h, UINT m, WPARAM wp, LPARAM lp) { return CallWindowProcA((WNDPROC)ctx, h, m, wp, lp); }
static LRESULT call_send(void *ctx, HWND h, UINT m, WPARAM wp, LPARAM lp) { (void)ctx; return SendMessageA(h, m, wp, lp); }

/* What a program answers to WM_GETMINMAXINFO is a wish: under Windows NT a window with a title is never smaller than
 * the system's least one, nor its largest size below its smallest.  Windows 98 takes what it gets: CrystalDiskInfo
 * answers before it knows its sizes, its window was 8 x 8 points, had no client area, and stayed so. */
static void least8(HWND h, MINMAXINFO *i)
{
    int x, y;
    if ((GetWindowLongA(h, GWL_STYLE) & WS_CAPTION) != WS_CAPTION) return;
    x = GetSystemMetrics(SM_CXMIN); y = GetSystemMetrics(SM_CYMIN);
    if (i->ptMinTrackSize.x < x) i->ptMinTrackSize.x = x;
    if (i->ptMinTrackSize.y < y) i->ptMinTrackSize.y = y;
    if (i->ptMaxTrackSize.x < i->ptMinTrackSize.x) i->ptMaxTrackSize.x = i->ptMinTrackSize.x;
    if (i->ptMaxTrackSize.y < i->ptMinTrackSize.y) i->ptMaxTrackSize.y = i->ptMinTrackSize.y;
}
static LRESULT CALLBACK aw_entry(STUB *s, HWND h, UINT m, WPARAM wp, LPARAM lp)
{
    if (m >= 0xC000 && g_pkt) {
        if (m == g_pkt && wp == PKT_WP && lp) { const PKT *k = (const PKT *)lp; return ((WNDPROC)s->proc)(h, k->m, k->wp, k->lp); }
        if (m == g_chr) return ((WNDPROC)s->proc)(h, HIWORD(wp), LOWORD(wp), lp);
    }
    if (m == WM_GETMINMAXINFO && is_ptr(lp)) { LRESULT r = rexu8_a2w(call_proc, (void *)s->proc, h, m, wp, lp); least8(h, (MINMAXINFO *)lp); return r; }
    return rexu8_a2w(call_proc, (void *)s->proc, h, m, wp, lp);
}
static LRESULT to_ansi_proc(WNDPROC p, HWND h, UINT m, WPARAM wp, LPARAM lp)
{
    LRESULT r;
    if (m >= WM_USER && m < 0xC000 && lp && rexu5_ctl(call_cwp, (void *)p, h, m, wp, lp, &r)) return r;
    return rexu8_w2a(call_cwp, (void *)p, h, m, wp, lp);
}
static LRESULT CALLBACK wa_entry(STUB *s, HWND h, UINT m, WPARAM wp, LPARAM lp) { return to_ansi_proc((WNDPROC)s->proc, h, m, wp, lp); }

U LRESULT WINAPI rexu_CallWindowProcW(WNDPROC prev, HWND h, UINT m, WPARAM wp, LPARAM lp)
{
    STUB *s = stub_of((const void *)prev);
    if (!prev) return 0;
    if (s) return s->kind == K_AW ? ((WNDPROC)s->proc)(h, m, wp, lp) : to_ansi_proc((WNDPROC)s->proc, h, m, wp, lp);
    if ((ULONG_PTR)prev >= 0x80000000UL) return to_ansi_proc(prev, h, m, wp, lp);
    return prev(h, m, wp, lp);
}

/* ---- classes ------------------------------------------------------------------ */
/* class and menu names: a string, or a number in the low word */
static LPCSTR name_a(UBUFA *b, LPCWSTR w) { b->heap = NULL; return is_ptr((LPARAM)w) ? rexu8_a(b, w, -1) : (LPCSTR)w; }
/* a background that is a system colour this Windows does not have yet: a brush of it (shimapi80.c does the same for the A functions) */
static HBRUSH g_bgmade[32];
static HBRUSH bg_w(HBRUSH b) { int k; if (b) for (k = 22; k < 32; k++) if (g_bgmade[k] == b) return (HBRUSH)(ULONG_PTR)k; return b; }      /* ... and the number again for who asks */
static HBRUSH bg_a(HBRUSH b)
{
    typedef HBRUSH (WINAPI *PB)(int); typedef DWORD (WINAPI *PC)(int);
    ULONG_PTR k = (ULONG_PTR)b; PB have; COLORREF c;
    if (k < 22 || k > 31) return b;
    have = (PB)rexl_proc("USER32.DLL", "GetSysColorBrush");
    if (have && have((int)k - 1)) return b;
    switch (k - 1) {
    case 22: c = GetSysColor(15); break; case 24: c = RGB(255, 255, 225); break; case 26: c = RGB(0, 0, 128); break;
    case 27: c = GetSysColor(2); break; case 28: c = GetSysColor(3); break; case 29: c = GetSysColor(13); break;
    case 30: c = GetSysColor(4); break; default: c = 0; break;
    }
    if (!g_bgmade[k]) {
        HBRUSH n = CreateSolidBrush(c); int i, dup = 0;
        for (i = 22; i < 32; i++) if (n && g_bgmade[i] == n) dup = 1;
        if (dup) {                                                /* Windows 95 gives the same handle for the same colour: this one as a pattern, or the number could not be told */
            HDC s = GetDC(NULL), d = CreateCompatibleDC(s); HBITMAP bm = CreateCompatibleBitmap(s, 8, 8); RECT r; HGDIOBJ o; HBRUSH p = NULL;
            ReleaseDC(NULL, s); SetRect(&r, 0, 0, 8, 8);
            if (d && bm) { o = SelectObject(d, bm); FillRect(d, &r, n); SelectObject(d, o); p = CreatePatternBrush(bm); }
            if (bm) DeleteObject(bm);
            if (d) DeleteDC(d);
            if (p) { DeleteObject(n); n = p; }
        }
        g_bgmade[k] = n;
    }
    return g_bgmade[k] ? g_bgmade[k] : b;
}
U ATOM WINAPI rexu_RegisterClassW(const WNDCLASSW *wc)
{
    WNDCLASSA a; UBUFA c, m; ATOM at;
    if (!wc) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    memcpy(&a, wc, sizeof a);                                /* the same layout */
    a.lpfnWndProc = rexu8_tosys(wc->lpfnWndProc);
    a.hbrBackground = bg_a(wc->hbrBackground);
    a.lpszClassName = name_a(&c, wc->lpszClassName);
    a.lpszMenuName = name_a(&m, wc->lpszMenuName);
    at = RegisterClassA(&a);
    rexu8_fa(&c); rexu8_fa(&m);
    return at;
}
U ATOM WINAPI rexu_RegisterClassExW(const WNDCLASSEXW *wc)
{
    typedef ATOM (WINAPI *PFN)(const WNDCLASSEXA *);
    PFN f = (PFN)rexl_proc("USER32.DLL", "RegisterClassExA");
    WNDCLASSEXA a; UBUFA c, m; ATOM at;
    if (!wc) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    memcpy(&a, wc, sizeof a);
    a.lpfnWndProc = rexu8_tosys(wc->lpfnWndProc);
    a.hbrBackground = bg_a(wc->hbrBackground);
    a.lpszClassName = name_a(&c, wc->lpszClassName);
    a.lpszMenuName = name_a(&m, wc->lpszMenuName);
    if (f) at = f(&a);
    else {
        WNDCLASSA o;
        o.style = a.style; o.lpfnWndProc = a.lpfnWndProc; o.cbClsExtra = a.cbClsExtra; o.cbWndExtra = a.cbWndExtra;
        o.hInstance = a.hInstance; o.hIcon = a.hIcon; o.hCursor = a.hCursor; o.hbrBackground = a.hbrBackground;
        o.lpszMenuName = a.lpszMenuName; o.lpszClassName = a.lpszClassName;
        at = RegisterClassA(&o);
    }
    if (!at) rex_note("RegisterClassEx: none", is_ptr((LPARAM)a.lpszClassName) ? a.lpszClassName : "", a.style, (DWORD)(ULONG_PTR)a.hInstance);
    rexu8_fa(&c); rexu8_fa(&m);
    return at;
}
U BOOL WINAPI rexu_UnregisterClassW(LPCWSTR cls, HINSTANCE inst)
{ UBUFA c; BOOL r = UnregisterClassA(name_a(&c, cls), inst); rexu8_fa(&c); return r; }
U BOOL WINAPI rexu_GetClassInfoW(HINSTANCE h, LPCWSTR cls, LPWNDCLASSW wc)
{
    WNDCLASSA a; UBUFA c; BOOL r = GetClassInfoA(h, name_a(&c, cls), &a);
    rexu8_fa(&c);
    if (!r) return FALSE;
    memcpy(wc, &a, sizeof a);
    wc->lpfnWndProc = rexu8_toapp(a.lpfnWndProc); wc->hbrBackground = bg_w(a.hbrBackground);
    wc->lpszClassName = cls;                                 /* the text pointers are ANSI: the caller's own name, and */
    wc->lpszMenuName = is_ptr((LPARAM)a.lpszMenuName) ? NULL : (LPCWSTR)a.lpszMenuName;      /* only a menu's number */
    return TRUE;
}
U BOOL WINAPI rexu_GetClassInfoExW(HINSTANCE h, LPCWSTR cls, LPWNDCLASSEXW wc)
{
    typedef BOOL (WINAPI *PFN)(HINSTANCE, LPCSTR, LPWNDCLASSEXA);
    PFN f = (PFN)rexl_proc("USER32.DLL", "GetClassInfoExA");
    WNDCLASSEXA a; UBUFA c; BOOL r; UINT cb;
    if (!f || !wc) return FALSE;
    cb = wc->cbSize;
    memset(&a, 0, sizeof a); a.cbSize = sizeof a;
    r = f(h, name_a(&c, cls), &a);
    rexu8_fa(&c);
    if (!r) return FALSE;
    memcpy(wc, &a, sizeof a);
    wc->cbSize = cb;
    wc->lpfnWndProc = rexu8_toapp(a.lpfnWndProc); wc->hbrBackground = bg_w(a.hbrBackground);
    wc->lpszClassName = cls;
    wc->lpszMenuName = is_ptr((LPARAM)a.lpszMenuName) ? NULL : (LPCWSTR)a.lpszMenuName;
    return r;
}
U DWORD WINAPI rexu_GetClassLongW(HWND h, int i)
{ DWORD v = GetClassLongA(h, i); if (i == -10 /* GCL_HBRBACKGROUND */) return (DWORD)(ULONG_PTR)bg_w((HBRUSH)(ULONG_PTR)v); return i == GCL_WNDPROC ? (DWORD)(ULONG_PTR)rexu8_toapp((WNDPROC)(ULONG_PTR)v) : v; }
U DWORD WINAPI rexu_SetClassLongW(HWND h, int i, LONG v)
{
    if (i == GCL_WNDPROC) return (DWORD)(ULONG_PTR)rexu8_toapp((WNDPROC)(ULONG_PTR)SetClassLongA(h, i, (LONG)(ULONG_PTR)rexu8_tosys((WNDPROC)(ULONG_PTR)v)));
    if (i == -10) return (DWORD)(ULONG_PTR)bg_w((HBRUSH)(ULONG_PTR)SetClassLongA(h, i, (LONG)(ULONG_PTR)bg_a((HBRUSH)(ULONG_PTR)v)));
    if (i == GCL_MENUNAME && is_ptr(v)) { UBUFA b; DWORD r = SetClassLongA(h, i, (LONG)(ULONG_PTR)rexu8_a(&b, (LPCWSTR)(ULONG_PTR)v, -1)); rexu8_fa(&b); return r; }
    return SetClassLongA(h, i, v);
}

/* ---- windows -------------------------------------------------------------------- */
HMENU rexu4_class_menu(HINSTANCE h, LPCSTR n);              /* rexuni4.c */
LPCWSTR rexu_plain(LPCWSTR s, WCHAR *b, int cap);           /* rexuni10.c */
U HWND WINAPI rexu_CreateWindowExW(DWORD ex, LPCWSTR cls, LPCWSTR title, DWORD style,
    int x, int y, int w, int h, HWND parent, HMENU menu, HINSTANCE inst, LPVOID param)
{
    UBUFA c, t; PEND p, **q; HWND r; LPCSTR ca, ta; char ord[4]; HMENU cm = NULL; WCHAR plain[1024];
    ca = name_a(&c, cls);
    t.heap = NULL;
    p.name = NULL; p.an = NULL;
    if (!is_ptr((LPARAM)title)) ta = (LPCSTR)title;           /* a static control's picture by its number */
    else if (title[0] == 0xFFFF) { ord[0] = (char)0xFF; ord[1] = (char)LOBYTE(title[1]); ord[2] = (char)HIBYTE(title[1]); ord[3] = 0; ta = ord; }
    else {
        if ((is_ptr((LPARAM)ca) && (!lstrcmpiA(ca, "Button") || !lstrcmpiA(ca, "Static"))) || (ULONG_PTR)ca == 0x80 || (ULONG_PTR)ca == 0x82) title = rexu_plain(title, plain, 1024);
        ta = rexu8_a(&t, title, -1); p.name = title; p.an = ta; }
    p.tid = GetCurrentThreadId();
    lock8(); p.next = g_pend; g_pend = &p; unlock8();
    if (!menu && !(style & WS_CHILD)) {                       /* the class's menu, when it has characters the code page lacks */
        WNDCLASSA wc;
        if (GetClassInfoA(inst, ca, &wc) && wc.lpszMenuName) menu = cm = rexu4_class_menu(inst, wc.lpszMenuName);
    }
    r = CreateWindowExA(ex, ca, ta, style, x, y, w, h, parent, menu, inst, param);
    if (!r) rex_note("CreateWindowEx: none", is_ptr((LPARAM)ca) ? ca : "(atom)", style, (DWORD)(ULONG_PTR)parent);
    if (cm && !r) { DWORD e = GetLastError(); DestroyMenu(cm); SetLastError(e); }
    lock8(); for (q = &g_pend; *q; q = &(*q)->next) if (*q == &p) { *q = p.next; break; } unlock8();
    {   DWORD e = GetLastError(); rexu8_fa(&c); rexu8_fa(&t); SetLastError(e); }
    return r;
}
U HWND WINAPI rexu_CreateMDIWindowW(LPCWSTR cls, LPCWSTR title, DWORD style, int x, int y, int w, int h, HWND parent, HINSTANCE inst, LPARAM lp)
{
    UBUFA c, t; HWND r;
    r = CreateMDIWindowA((LPSTR)name_a(&c, cls), rexu8_a(&t, title, -1), style, x, y, w, h, parent, inst, lp);
    rexu8_fa(&c); rexu8_fa(&t);
    return r;
}
U LONG WINAPI rexu_GetWindowLongW(HWND h, int i)
{
    LONG v = GetWindowLongA(h, i); DLGPROC *d;
    if (i == GWL_WNDPROC) return (LONG)(ULONG_PTR)rexu8_toapp((WNDPROC)(ULONG_PTR)v);
    if (i == DWL_DLGPROC && (d = rexu5_dlgproc(h)) != NULL) return (LONG)(ULONG_PTR)*d;
    return v;
}
U LONG WINAPI rexu_SetWindowLongW(HWND h, int i, LONG v)
{
    DLGPROC *d;
    if (i == GWL_WNDPROC) return (LONG)(ULONG_PTR)rexu8_toapp((WNDPROC)(ULONG_PTR)SetWindowLongA(h, i, (LONG)(ULONG_PTR)rexu8_tosys((WNDPROC)(ULONG_PTR)v)));
    if (i == DWL_DLGPROC && (d = rexu5_dlgproc(h)) != NULL) { LONG o = (LONG)(ULONG_PTR)*d; *d = (DLGPROC)(ULONG_PTR)v; return o; }
    return SetWindowLongA(h, i, v);
}
/* Windows NT: a window is a UNICODE one when its class was registered with
 * RegisterClassW - and the system's own classes are.  The system here answers
 * "no" for every window, and the common controls and the message loops of
 * many programs choose the form of their calls by it. */
U BOOL WINAPI rexu_IsWindowUnicode(HWND h)
{
    static const char *const sys[] = { "Edit", "Button", "Static", "ListBox", "ComboBox", "ComboLBox", "ScrollBar", "MDIClient", NULL };
    char c[32]; DWORD pid = 0; int i;
    if (wide_top(h)) return TRUE;
    if (!IsWindow(h)) return FALSE;
    GetWindowThreadProcessId(h, &pid);
    if (pid != GetCurrentProcessId()) return FALSE;
    if (rexu5_dlgproc(h)) return TRUE;
    if (!GetClassNameA(h, c, sizeof c)) return FALSE;
    for (i = 0; sys[i]; i++) if (!lstrcmpiA(c, sys[i])) return TRUE;
    return FALSE;
}

/* ---- the system's default procedures ---------------------------------------------- */
static LRESULT call_def(void *ctx, HWND h, UINT m, WPARAM wp, LPARAM lp) 
{
    (void)ctx;
    if (m == WM_SETTEXT || m == WM_NCACTIVATE || (m == WM_NCPAINT && wp == 1)) {          /* not over a title bar of the program's own (REXSHIM, shimapi80.c) */
        typedef LRESULT (WINAPI *P)(HWND, UINT, WPARAM, LPARAM); static P f; HMODULE s;
        if (!f && (s = GetModuleHandleA("REXSHIM.DLL")) != NULL) f = (P)GetProcAddress(s, "DefWindowProcA");
        if (f) return f(h, m, wp, lp);
    }
    return DefWindowProcA(h, m, wp, lp);
}
static LRESULT call_dlg(void *ctx, HWND h, UINT m, WPARAM wp, LPARAM lp) { (void)ctx; return DefDlgProcA(h, m, wp, lp); }
static LRESULT call_frm(void *ctx, HWND h, UINT m, WPARAM wp, LPARAM lp) { return DefFrameProcA(h, (HWND)ctx, m, wp, lp); }
static LRESULT call_mdi(void *ctx, HWND h, UINT m, WPARAM wp, LPARAM lp) { (void)ctx; return DefMDIChildProcA(h, m, wp, lp); }
#define ASKED(m, lp) ((m) == WM_NOTIFYFORMAT && (lp) == NF_QUERY_)      /* "which form for WM_NOTIFY?" */
/* (WM_NCCREATE without a CREATESTRUCT: Windows NT answers TRUE and does nothing, Windows 95 takes it for a window without
 * a name and empties its title.  Inno Setup's wizard sends itself one: its title bar was empty, measured on 95 RTM.) */
U LRESULT WINAPI rexu_DefWindowProcW(HWND h, UINT m, WPARAM wp, LPARAM lp)
{ return m == WM_NCCREATE && !lp ? TRUE : ASKED(m, lp) ? NFR_UNICODE_ : rexu8_w2a(call_def, NULL, h, m, wp, lp); }
U LRESULT WINAPI rexu_DefDlgProcW(HWND h, UINT m, WPARAM wp, LPARAM lp)
{ return rexu8_w2a(call_dlg, NULL, h, m, wp, lp); }
U LRESULT WINAPI rexu_DefFrameProcW(HWND h, HWND c, UINT m, WPARAM wp, LPARAM lp)
{ return ASKED(m, lp) ? NFR_UNICODE_ : rexu8_w2a(call_frm, (void *)c, h, m, wp, lp); }
U LRESULT WINAPI rexu_DefMDIChildProcW(HWND h, UINT m, WPARAM wp, LPARAM lp)
{ return ASKED(m, lp) ? NFR_UNICODE_ : rexu8_w2a(call_mdi, NULL, h, m, wp, lp); }

/* ---- sending ------------------------------------------------------------------------ */
typedef LRESULT (*SENDA)(void *ctx, HWND h, UINT m, WPARAM wp, LPARAM lp);
static LRESULT send8(SENDA send, void *ctx, HWND h, UINT m, WPARAM wp, LPARAM lp)
{
    LRESULT r; PKT k;
    if (text_kind(m)) {
        if (wide_top(h)) { pkt_init(); k.m = m; k.wp = wp; k.lp = lp; return send(ctx, h, g_pkt, PKT_WP, (LPARAM)&k); }
        return rexu8_w2a(send, ctx, h, m, wp, lp);
    }
    if (m >= WM_USER && m < 0xC000 && lp && !wide_top(h)) {   /* a control that knows ANSI text only */
        if (rexu5_ctl(send, ctx, h, m, wp, lp, &r)) return r;
        if (rexu9_cdm(send, ctx, h, m, wp, lp, &r)) return r;
    }
    return send(ctx, h, m, wp, lp);
}
U LRESULT WINAPI rexu_SendMessageW(HWND h, UINT m, WPARAM wp, LPARAM lp) { return send8(call_send, NULL, h, m, wp, lp); }
typedef struct { UINT flags, to; DWORD_PTR res; LRESULT ok; } TMO;
static LRESULT call_tmo(void *ctx, HWND h, UINT m, WPARAM wp, LPARAM lp)
{
    TMO *t = (TMO *)ctx;
    t->res = 0;
    t->ok = SendMessageTimeoutA(h, m, wp, lp, t->flags, t->to, (PDWORD_PTR)&t->res);
    return (LRESULT)t->res;
}
U LRESULT WINAPI rexu_SendMessageTimeoutW(HWND h, UINT m, WPARAM wp, LPARAM lp, UINT f, UINT to, PDWORD_PTR r)
{
    TMO t; LRESULT v;
    t.flags = f; t.to = to; t.res = 0; t.ok = 0;
    v = send8(call_tmo, &t, h, m, wp, lp);
    if (r) *r = (DWORD_PTR)v;
    return t.ok;
}
static LRESULT call_ntf(void *ctx, HWND h, UINT m, WPARAM wp, LPARAM lp) { *(BOOL *)ctx = SendNotifyMessageA(h, m, wp, lp); return 0; }
U BOOL WINAPI rexu_SendNotifyMessageW(HWND h, UINT m, WPARAM wp, LPARAM lp)
{
    BOOL ok = FALSE;
    if (text_kind(m) >= T_IN && text_kind(m) <= T_MDI && is_ptr(lp)) { SetLastError(1159 /* ERROR_MESSAGE_SYNC_ONLY */); return FALSE; }      /* as Windows NT: nobody waits for the pointer */
    send8(call_ntf, &ok, h, m, wp, lp);
    return ok;
}
U BOOL WINAPI rexu_SendMessageCallbackW(HWND h, UINT m, WPARAM wp, LPARAM lp, SENDASYNCPROC fn, DWORD data)
{
    if (!text_kind(m)) return SendMessageCallbackA(h, m, wp, lp, fn, data);
    {   LRESULT r = rexu_SendMessageW(h, m, wp, lp); if (fn) fn(h, m, data, r); }
    return TRUE;
}
/* a control's number has 16 bits: -1 is kept as 65535 (shim, shimapi329.c) */
static HWND item8(HWND d, int id) { HWND h = GetDlgItem(d, id); return h || id == (int)LOWORD((DWORD)id) ? h : GetDlgItem(d, (int)LOWORD((DWORD)id)); }
U LRESULT WINAPI rexu_SendDlgItemMessageW(HWND d, int id, UINT m, WPARAM wp, LPARAM lp)
{ HWND h = item8(d, id); return h ? rexu_SendMessageW(h, m, wp, lp) : 0; }

/* ---- the message queue ----------------------------------------------------------------- */
U BOOL WINAPI rexu_PostMessageW(HWND h, UINT m, WPARAM wp, LPARAM lp)
{
    if (ch_msg(m) && LOWORD(wp) >= 0x80) {
        BYTE c[2]; int n = ch_a((WCHAR)wp, c);
        if (n == 0 && wide_top(h)) { pkt_init(); return PostMessageA(h, g_chr, (WPARAM)MAKELONG(LOWORD(wp), m), lp); }
        if (n == 2) { PostMessageA(h, m, c[0], lp); return PostMessageA(h, m, c[1], lp); }
        return PostMessageA(h, m, n ? (WPARAM)c[0] : (WPARAM)'?', lp);
    }
    return PostMessageA(h, m, wp, lp);
}
U BOOL WINAPI rexu_PostThreadMessageW(DWORD tid, UINT m, WPARAM wp, LPARAM lp)
{
    BYTE c[2];
    if (ch_msg(m) && LOWORD(wp) >= 0x80) wp = ch_a((WCHAR)wp, c) == 1 ? (WPARAM)c[0] : (WPARAM)'?';
    return PostThreadMessageA(tid, m, wp, lp);
}
/* a message taken from the queue, as a UNICODE loop sees it */
static void got8(LPMSG g, int removed)
{
    if (ch_msg(g->message) && g->wParam >= 0x80 && g->wParam <= 0xFF) {
        BYTE c = (BYTE)g->wParam; MSG n;
        if (g->message == WM_CHAR && dbcs8() && removed && IsDBCSLeadByteEx(key_cp(), c) &&
            PeekMessageA(&n, g->hwnd, WM_CHAR, WM_CHAR, PM_REMOVE)) g->wParam = (WPARAM)ch_w(c, (BYTE)n.wParam);
        else g->wParam = (WPARAM)ch_w(0, c);
    } else if (g_chr && g->message == g_chr) { g->message = HIWORD(g->wParam); g->wParam = LOWORD(g->wParam); }
}
U BOOL WINAPI rexu_GetMessageW(LPMSG g, HWND h, UINT f1, UINT f2)
{ BOOL r = GetMessageA(g, h, f1, f2); if (r && r != -1) got8(g, 1); return r; }
U BOOL WINAPI rexu_PeekMessageW(LPMSG g, HWND h, UINT f1, UINT f2, UINT rm)
{ BOOL r = g && (rm & 0xFFFF0000UL) && LOWORD(GetVersion()) == 4 /* 95 */ ? rexpeek_qs(PeekMessageA, g, h, f1, f2, rm) : PeekMessageA(g, h, f1, f2, rm); if (r) got8(g, rm & PM_REMOVE); return r; }
/* ... and back to what the system knows; 0: the character is in no code page */
static int back8(const MSG *g, MSG *a)
{
    BYTE c[2]; int n;
    *a = *g;
    if (!ch_msg(g->message) || LOWORD(g->wParam) < 0x80) return 1;
    n = ch_a((WCHAR)g->wParam, c);
    if (n == 1) a->wParam = c[0];
    return n == 1;
}
U LRESULT WINAPI rexu_DispatchMessageW(const MSG *g)
{
    MSG a;
    if (!back8(g, &a)) return rexu_SendMessageW(g->hwnd, g->message, g->wParam, g->lParam);
    return DispatchMessageA(&a);
}
U BOOL WINAPI rexu_IsDialogMessageW(HWND d, LPMSG g)
{
    MSG a;
    if (!back8(g, &a)) {
        /* no character of the code page: straight to a control of this dialog that wants text */
        if (!d || !g->hwnd || (d != g->hwnd && !IsChild(d, g->hwnd))) return FALSE;
        rexu_SendMessageW(g->hwnd, g->message, g->wParam, g->lParam);
        return TRUE;
    }
    return IsDialogMessageA(d, &a);
}
U int WINAPI rexu_TranslateAcceleratorW(HWND h, HACCEL t, LPMSG g) { MSG a; back8(g, &a); return TranslateAcceleratorA(h, t, &a); }
U BOOL WINAPI rexu_CallMsgFilterW(LPMSG g, int code) { MSG a; back8(g, &a); return CallMsgFilterA(&a, code); }

/* ---- hooks: what a UNICODE hook procedure sees --------------------------------------------- */
static LRESULT CALLBACK hk_entry(STUB *s, int code, WPARAM wp, LPARAM lp)
{
    HOOKPROC p = (HOOKPROC)s->proc; LRESULT r;
    if (code >= 0 && lp) {
        if (s->id == WH_CBT && code == HCBT_CREATEWND) {
            CBT_CREATEWNDA *a = (CBT_CREATEWNDA *)lp; CBT_CREATEWNDW w; CREATESTRUCTW cw; UBUFW n, c; int slot; LPCWSTR own;
            if (!a->lpcs) return p(code, wp, lp);
            n.heap = c.heap = NULL;
            memcpy(&cw, a->lpcs, sizeof cw);
            if (is_ptr((LPARAM)a->lpcs->lpszName) && (BYTE)a->lpcs->lpszName[0] != 0xFF) {
                own = pend_name(a->lpcs->lpszName);
                cw.lpszName = own ? own : rexu8_w(&n, a->lpcs->lpszName, -1);
            }
            if (is_ptr((LPARAM)a->lpcs->lpszClass)) cw.lpszClass = rexu8_w(&c, a->lpcs->lpszClass, -1);
            w.lpcs = &cw; w.hwndInsertAfter = a->hwndInsertAfter;
            slot = cs_push(&w, a);
            r = p(code, wp, (LPARAM)&w);
            cs_pop(slot);
            a->hwndInsertAfter = w.hwndInsertAfter;
            a->lpcs->x = cw.x; a->lpcs->y = cw.y; a->lpcs->cx = cw.cx; a->lpcs->cy = cw.cy;
            rexu8_fw(&n); rexu8_fw(&c);
            return r;
        }
        if (s->id == WH_GETMESSAGE || s->id == WH_MSGFILTER) {
            MSG *g = (MSG *)lp;
            if (ch_msg(g->message) && g->wParam >= 0x80 && g->wParam <= 0xFF) {
                MSG w = *g, a; got8(&w, 0);
                r = p(code, wp, (LPARAM)&w);
                if (back8(&w, &a)) *g = a;
                return r;
            }
        }
    }
    return p(code, wp, lp);
}
U HHOOK WINAPI rexu_SetWindowsHookExW(int id, HOOKPROC fn, HINSTANCE hi, DWORD th)
{
    if (fn && (id == WH_CBT || id == WH_GETMESSAGE || id == WH_MSGFILTER) && th)      /* (a system-wide hook runs in other processes too: as it is) */
        fn = (HOOKPROC)stub_get((FARPROC)fn, K_HK, id);
    return SetWindowsHookExA(id, fn, hi, th);
}
/* the next hook gets the ANSI original again */
U LRESULT WINAPI rexu_CallNextHookEx(HHOOK hk, int code, WPARAM wp, LPARAM lp)
{
    void *a = lp ? cs_original(lp) : NULL;
    return CallNextHookEx(hk, code, wp, a ? (LPARAM)a : lp);
}

/* ---- window text ------------------------------------------------------------------------------ */
static int own_window(HWND h) { DWORD pid = 0; GetWindowThreadProcessId(h, &pid); return pid == GetCurrentProcessId(); }
U int WINAPI rexu_GetWindowTextW(HWND h, LPWSTR buf, int cch)
{
    char *a; int n;
    if (!buf || cch <= 0) return 0;
    buf[0] = 0;
    if (!IsWindow(h)) { SetLastError(ERROR_INVALID_WINDOW_HANDLE); return 0; }
    if (own_window(h)) return (int)rexu_SendMessageW(h, WM_GETTEXT, (WPARAM)cch, (LPARAM)buf);
    n = cch * (dbcs8() ? 2 : 1);
    a = (char *)mem8((DWORD)n + 1);
    if (!a) return 0;
    a[0] = 0;
    GetWindowTextA(h, a, n); a[n] = 0;
    n = put_w(a, -1, buf, cch);
    mfree8(a);
    return n;
}
/* a text that is only shown: a button's or a label's (rexuni10.c, rexu_plain) */
LPCWSTR rexu_plain(LPCWSTR s, WCHAR *b, int cap);
static int shown8(HWND h) { char c[16]; DWORD e = GetLastError(); c[0] = 0; GetClassNameA(h, c, sizeof c); SetLastError(e); return !lstrcmpiA(c, "Button") || !lstrcmpiA(c, "Static"); }
U BOOL WINAPI rexu_SetWindowTextW(HWND h, LPCWSTR s)
{
    UBUFA b; BOOL r; WCHAR w[1024];
    if (!IsWindow(h)) { SetLastError(ERROR_INVALID_WINDOW_HANDLE); return FALSE; }
    if (wide_top(h)) return rexu_SendMessageW(h, WM_SETTEXT, 0, (LPARAM)s) != 0;
    if (shown8(h)) s = rexu_plain(s, w, 1024);
    r = SetWindowTextA(h, rexu8_a(&b, s, -1));
    if (s) rexu8_fa(&b);
    return r;
}
U int WINAPI rexu_GetWindowTextLengthW(HWND h)
{
    if (IsWindow(h) && own_window(h)) return (int)rexu_SendMessageW(h, WM_GETTEXTLENGTH, 0, 0);
    return GetWindowTextLengthA(h);
}
U BOOL WINAPI rexu_SetDlgItemTextW(HWND d, int id, LPCWSTR s) { HWND h = item8(d, id); return h ? rexu_SetWindowTextW(h, s) : FALSE; }
U UINT WINAPI rexu_GetDlgItemTextW(HWND d, int id, LPWSTR s, int n)
{
    HWND h = item8(d, id);
    if (s && n > 0) s[0] = 0;
    return h ? (UINT)rexu_GetWindowTextW(h, s, n) : 0;
}
