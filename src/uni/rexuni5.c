/*
 * rexuni5.c - REXUNI.DLL batch 5: common controls in both directions
 * by ages2001
 *
 * Windows 95's comctl32 (4.00) knows only the ANSI forms of the common-control
 * messages and notifications.  A Unicode program sends LVM_INSERTITEMW,
 * TB_ADDSTRINGW, SB_SETTEXTW ... (ignored by such a comctl32) and answers
 * LVN_GETDISPINFOW / TTN_GETDISPINFOW (never sent by it).  The result is an
 * application whose lists, toolbars and tooltips stay empty.
 *
 * Outgoing: rexu5_send() turns the W messages into their A twins - the
 *           structures are identical except for the text pointer, which is
 *           converted (and converted back for the GET messages).
 * Incoming: the application's window procedures (classes registered through
 *           RegisterClass[Ex]W, dialogs created through the *W dialog calls)
 *           are wrapped: A notifications are presented as W notifications,
 *           the application's answers are converted back, WM_CHAR carries a
 *           UTF-16 character and WM_[NC]CREATE a CREATESTRUCTW.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "rexlegacy.h"

#define U

static void a2w5(const char *a, LPWSTR w, int cch)
{ if (w && cch > 0 && !MultiByteToWideChar(CP_ACP, 0, a ? a : "", -1, w, cch)) w[0] = 0; }
static void w2a5(LPCWSTR w, char *a, int cb)
{ if (a && cb > 0 && !WideCharToMultiByte(CP_ACP, 0, w ? w : L"", -1, a, cb, NULL, NULL)) a[0] = 0; }

#define TEXTCB_W ((LPWSTR)(LONG_PTR)-1)          /* LPSTR_TEXTCALLBACKW */

/* ======================================================================== */
/*  Outgoing W messages                                                     */
/* ======================================================================== */
enum { K_NONE, K_LV, K_HD, K_TB, K_CBEX, K_SB, K_TV, K_TC, K_LB, K_CB, K_ED };

static int ctl_kind(HWND h)
{
    char c[64];
    if (!GetClassNameA(h, c, sizeof c)) return K_NONE;
    if (!lstrcmpiA(c, "SysListView32"))      return K_LV;
    if (!lstrcmpiA(c, "SysHeader32"))        return K_HD;
    if (!lstrcmpiA(c, "ToolbarWindow32"))    return K_TB;
    if (!lstrcmpiA(c, "ComboBoxEx32"))       return K_CBEX;
    if (!lstrcmpiA(c, "msctls_statusbar32")) return K_SB;
    if (!lstrcmpiA(c, "SysTreeView32"))      return K_TV;
    if (!lstrcmpiA(c, "SysTabControl32"))    return K_TC;
    if (!lstrcmpiA(c, "ListBox") || !lstrcmpiA(c, "ComboLBox")) return K_LB;
    if (!lstrcmpiA(c, "ComboBox"))           return K_CB;
    if (!lstrcmpiA(c, "Edit"))               return K_ED;
    return K_NONE;
}

/* Structures with one text pointer at a fixed position (identical A/W
 * layouts): copy, swap the pointer for an ANSI buffer, send, copy back. */
typedef struct { UINT mA; int off_text; int off_cch; int size; int get; } XL;

static int xl_find(int kind, UINT m, XL *x)
{
    /* LVITEM: mask,iItem,iSubItem,state,stateMask,pszText@20,cchTextMax@24 */
    /* LVCOLUMN: mask,fmt,cx,pszText@12,cchTextMax@16                        */
    /* HDITEM: mask,cxy,pszText@8,hbm,cchTextMax@16                          */
    /* TVITEM: mask,hItem,state,stateMask,pszText@16,cchTextMax@20           */
    /* TVINSERTSTRUCT: hParent,hInsertAfter, TVITEM -> text@24, cch@28       */
    /* TCITEM: mask,dwState,dwStateMask,pszText@12,cchTextMax@16             */
    /* COMBOBOXEXITEM: mask,iItem,pszText@8,cchTextMax@12                    */
    static const struct { int k; UINT mW; XL x; } t[] = {
        { K_LV, 0x104B, { 0x1005, 20, 24, 60, 1 } },  /* LVM_GETITEMW      */
        { K_LV, 0x104C, { 0x1006, 20, 24, 60, 0 } },  /* LVM_SETITEMW      */
        { K_LV, 0x104D, { 0x1007, 20, 24, 60, 0 } },  /* LVM_INSERTITEMW   */
        { K_LV, 0x1073, { 0x102D, 20, 24, 60, 1 } },  /* LVM_GETITEMTEXTW  */
        { K_LV, 0x1074, { 0x102E, 20, 24, 60, 0 } },  /* LVM_SETITEMTEXTW  */
        { K_LV, 0x105F, { 0x1019, 12, 16, 44, 1 } },  /* LVM_GETCOLUMNW    */
        { K_LV, 0x1060, { 0x101A, 12, 16, 44, 0 } },  /* LVM_SETCOLUMNW    */
        { K_LV, 0x1061, { 0x101B, 12, 16, 44, 0 } },  /* LVM_INSERTCOLUMNW */
        { K_HD, 0x120B, { 0x1203,  8, 16, 48, 1 } },  /* HDM_GETITEMW      */
        { K_HD, 0x120C, { 0x1204,  8, 16, 48, 0 } },  /* HDM_SETITEMW      */
        { K_HD, 0x120A, { 0x1201,  8, 16, 48, 0 } },  /* HDM_INSERTITEMW   */
        { K_TV, 0x113E, { 0x110C, 16, 20, 40, 1 } },  /* TVM_GETITEMW      */
        { K_TV, 0x113F, { 0x110D, 16, 20, 40, 0 } },  /* TVM_SETITEMW      */
        { K_TV, 0x1132, { 0x1100, 24, 28, 48, 0 } },  /* TVM_INSERTITEMW   */
        { K_TC, 0x133C, { 0x1305, 12, 16, 28, 1 } },  /* TCM_GETITEMW      */
        { K_TC, 0x133D, { 0x1306, 12, 16, 28, 0 } },  /* TCM_SETITEMW      */
        { K_TC, 0x133E, { 0x1307, 12, 16, 28, 0 } },  /* TCM_INSERTITEMW   */
        { K_CBEX, 0x040B, { 0x0401, 8, 12, 36, 0 } }, /* CBEM_INSERTITEMW  */
        { K_CBEX, 0x040C, { 0x0405, 8, 12, 36, 0 } }, /* CBEM_SETITEMW     */
        { K_CBEX, 0x040D, { 0x0404, 8, 12, 36, 1 } }, /* CBEM_GETITEMW     */
    };
    int i;
    for (i = 0; i < (int)(sizeof t / sizeof t[0]); i++)
        if (t[i].k == kind && t[i].mW == m) { *x = t[i].x; return 1; }
    return 0;
}

/* returns 1 when handled (result in *res) */
int rexu5_send(HWND h, UINT m, WPARAM wp, LPARAM lp, LRESULT *res)
{
    int kind;
    XL x;
    if (m < 0x0143 || !lp) return 0;               /* fast path */
    kind = ctl_kind(h);
    if (kind == K_NONE) return 0;

    if (xl_find(kind, m, &x)) {
        BYTE s[64]; char buf[1024];
        LPWSTR wt = *(LPWSTR *)((BYTE *)lp + x.off_text);
        int cch = *(int *)((BYTE *)lp + x.off_cch);
        memcpy(s, (void *)lp, x.size);
        if (x.get) {
            *(char **)(s + x.off_text) = buf;
            *(int *)(s + x.off_cch) = (int)sizeof buf;
        } else if (wt && wt != TEXTCB_W) {
            w2a5(wt, buf, sizeof buf);
            *(char **)(s + x.off_text) = buf;
        }
        *res = SendMessageA(h, x.mA, wp, (LPARAM)s);
        if (x.get) {
            char *got = *(char **)(s + x.off_text);   /* control may repoint it */
            memcpy((void *)lp, s, x.size);
            *(LPWSTR *)((BYTE *)lp + x.off_text) = wt;
            *(int *)((BYTE *)lp + x.off_cch) = cch;
            if (wt && wt != TEXTCB_W && cch > 0 && got) a2w5(got, wt, cch);
            if (m == 0x1073 /* GETITEMTEXT returns length */ && wt) *res = lstrlenW(wt);
        }
        return 1;
    }

    switch (kind) {
    case K_SB:
        if (m == 0x040B) {                         /* SB_SETTEXTW */
            char b[1024];
            if (((ULONG_PTR)lp >> 16) == 0) return 0;
            w2a5((LPCWSTR)lp, b, sizeof b);
            *res = SendMessageA(h, 0x0401, wp, (LPARAM)b); return 1;
        }
        if (m == 0x040D) {                         /* SB_GETTEXTW */
            char b[1024]; LRESULT r = SendMessageA(h, 0x0402, wp, (LPARAM)b);
            a2w5(b, (LPWSTR)lp, LOWORD(r) + 1); *res = r; return 1;
        }
        break;
    case K_TB:
        if (m == 0x044D && HIWORD(lp)) {           /* TB_ADDSTRINGW (string list) */
            char b[2048]; LPCWSTR w = (LPCWSTR)lp; int o = 0;
            while (*w && o < (int)sizeof b - 2) {
                int n = WideCharToMultiByte(CP_ACP, 0, w, -1, b + o, sizeof b - o - 1, NULL, NULL);
                if (n <= 0) break;
                o += n; w += lstrlenW(w) + 1;
            }
            b[o] = 0; b[o + 1] = 0;
            *res = SendMessageA(h, 0x041C, wp, (LPARAM)b); return 1;
        }
        if (m == 0x0443 || m == 0x0444) {          /* TB_INSERTBUTTONW / TB_ADDBUTTONSW */
            /* TBBUTTON (20 bytes): iString is an index or a string pointer */
            int n = (m == 0x0443) ? 1 : (int)wp, i;
            BYTE *a = (BYTE *)LocalAlloc(LPTR, n * 20 + n * 128);
            if (!a) return 0;
            memcpy(a, (void *)lp, n * 20);
            for (i = 0; i < n; i++) {
                INT_PTR s = *(INT_PTR *)(a + i * 20 + 16);
                if (s && ((ULONG_PTR)s >> 16)) {
                    char *dst = (char *)(a + n * 20 + i * 128);
                    w2a5((LPCWSTR)s, dst, 128);
                    *(INT_PTR *)(a + i * 20 + 16) = (INT_PTR)dst;
                }
            }
            *res = SendMessageA(h, m == 0x0443 ? 0x0415 : 0x0414, wp, (LPARAM)a);
            LocalFree(a);
            return 1;
        }
        break;
    case K_LB: case K_CB: {
        /* string messages of list/combo boxes without owner-draw data */
        static const UINT lbm[] = { 0x0180, 0x0181, 0x018F, 0x018C, 0x01A2 };  /* ADD,INSERT,FIND,SELECT,FINDEXACT */
        static const UINT cbm[] = { 0x0143, 0x014A, 0x014C, 0x014D, 0x0158 };
        const UINT *mm = kind == K_LB ? lbm : cbm;
        DWORD st = (DWORD)GetWindowLongA(h, GWL_STYLE);
        int i, hasstr = kind == K_LB ? (!(st & 0x30) || (st & 0x40)) : (!(st & 0x30) || (st & 0x200));
        if (!hasstr) return 0;
        for (i = 0; i < 5; i++) if (mm[i] == m) {
            char b[1024]; w2a5((LPCWSTR)lp, b, sizeof b);
            *res = SendMessageA(h, m, wp, (LPARAM)b); return 1;
        }
        if (m == (kind == K_LB ? 0x0189u : 0x0148u)) {   /* LB_GETTEXT / CB_GETLBTEXT */
            char b[1024]; LRESULT r = SendMessageA(h, m, wp, (LPARAM)b);
            if (r >= 0) { a2w5(b, (LPWSTR)lp, (int)r + 1); }
            *res = r; return 1;
        }
        break;
    }
    case K_ED:
        if (m == 0x00C2) {                         /* EM_REPLACESEL */
            char b[2048]; w2a5((LPCWSTR)lp, b, sizeof b);
            *res = SendMessageA(h, m, wp, (LPARAM)b); return 1;
        }
        break;
    }
    return 0;
}

/* ======================================================================== */
/*  Incoming: window and dialog procedure wrappers                          */
/* ======================================================================== */
typedef struct { ATOM atom; WNDPROC app; } CLSMAP;
static CLSMAP g_cls[128]; static int g_ncls;
static CRITICAL_SECTION g_cs5; static LONG g_cs5init;

static void lock5(void)
{
    rexl_cs_once(&g_cs5init, &g_cs5);
    EnterCriticalSection(&g_cs5);
}

static WNDPROC cls_proc(HWND h)
{
    ATOM a = (ATOM)GetClassWord(h, GCW_ATOM);
    int i;
    for (i = 0; i < g_ncls; i++) if (g_cls[i].atom == a) return g_cls[i].app;
    return NULL;
}

void rexu5_register(ATOM a, WNDPROC app)
{
    if (!a || !app) return;
    lock5();
    if (g_ncls < 128) { g_cls[g_ncls].atom = a; g_cls[g_ncls].app = app; g_ncls++; }
    LeaveCriticalSection(&g_cs5);
}

/* NMHDR codes: A form, W form */
#define LVN_GETDISPINFOA_ (-150)
#define LVN_GETDISPINFOW_ (-177)
#define LVN_BEGINLABELEDITA_ (-105)
#define LVN_BEGINLABELEDITW_ (-175)
#define LVN_ENDLABELEDITA_ (-106)
#define LVN_ENDLABELEDITW_ (-176)
#define LVN_GETINFOTIPA_ (-157)
#define LVN_GETINFOTIPW_ (-158)
#define TTN_GETDISPINFOA_ (-520)
#define TTN_GETDISPINFOW_ (-530)
#define TVN_GETDISPINFOA_ (-403)
#define TVN_GETDISPINFOW_ (-452)
#define TVN_SELCHANGEDA_ (-402)
#define TVN_SELCHANGEDW_ (-451)
#define TVN_ENDLABELEDITA_ (-411)
#define TVN_ENDLABELEDITW_ (-460)
#define HDN_ITEMCLICKA_ (-302)
#define HDN_ITEMCLICKW_ (-322)

typedef LRESULT (*CALLAPP)(void *ctx, HWND, UINT, WPARAM, LPARAM);

static void lock5(void);

/* converted CREATESTRUCTs in flight: when the application passes our wide
 * copy on to DefWindowProcW, the system must get the ANSI original back */
static struct { const void *w, *a; } g_csx[32];
static int cs_push(const void *w, const void *a)
{
    int i;
    lock5();
    for (i = 0; i < 32; i++) if (!g_csx[i].w) { g_csx[i].w = w; g_csx[i].a = a; break; }
    LeaveCriticalSection(&g_cs5);
    return i;
}
static void cs_pop(int i) { if (i >= 0 && i < 32) { g_csx[i].w = NULL; g_csx[i].a = NULL; } }
LPARAM rexu5_cs_original(LPARAM lp)
{
    int i;
    for (i = 0; i < 32; i++) if (g_csx[i].w == (const void *)lp) return (LPARAM)g_csx[i].a;
    return lp;
}

/* LVITEM/TVITEM-bearing notification: hdr(12) + item */
static LRESULT notify_item(CALLAPP call, void *ctx, HWND h, WPARAM wp, NMHDR *n,
                           int codeW, int off_text, int off_cch, int total, int outText)
{
    BYTE w[96]; WCHAR wbuf[1024]; LRESULT r;
    char *atext; int acch; LPWSTR wt;
    memcpy(w, n, total);
    ((NMHDR *)w)->code = (UINT)codeW;
    atext = *(char **)((BYTE *)n + off_text);
    acch = *(int *)((BYTE *)n + off_cch);
    if (!(*(UINT *)((BYTE *)n + 12) & 1)) { atext = NULL; acch = 0; }   /* no text */
    if (outText) {                       /* app fills text: give it a W buffer */
        wbuf[0] = 0;
        *(LPWSTR *)(w + off_text) = wbuf;
        *(int *)(w + off_cch) = acch > 0 && acch < 1024 ? acch : 1024;
    } else if (atext && atext != (char *)(LONG_PTR)-1) {   /* text in: convert */
        a2w5(atext, wbuf, 1024);
        *(LPWSTR *)(w + off_text) = wbuf;
    }
    r = call(ctx, h, WM_NOTIFY, wp, (LPARAM)w);
    /* copy back every field the app may have set, then the text */
    wt = *(LPWSTR *)(w + off_text);
    memcpy((BYTE *)n + 12, w + 12, total - 12);
    if (*(UINT *)((BYTE *)n + 12) & 1) {
        *(char **)((BYTE *)n + off_text) = atext;
        *(int *)((BYTE *)n + off_cch) = acch;
        if (outText && atext && acch > 0 && wt && wt != TEXTCB_W) w2a5(wt, atext, acch);
    }
    return r;
}

static LRESULT thunk_msg(CALLAPP call, void *ctx, HWND h, UINT m, WPARAM wp, LPARAM lp)
{
    if (m == WM_NOTIFY && lp) {
        NMHDR *n = (NMHDR *)lp;
        switch ((int)n->code) {
        case LVN_GETDISPINFOA_:  return notify_item(call, ctx, h, wp, n, LVN_GETDISPINFOW_, 32, 36, 12 + 36, 1);
        case LVN_BEGINLABELEDITA_: return notify_item(call, ctx, h, wp, n, LVN_BEGINLABELEDITW_, 32, 36, 12 + 36, 0);
        case LVN_ENDLABELEDITA_: return notify_item(call, ctx, h, wp, n, LVN_ENDLABELEDITW_, 32, 36, 12 + 36, 0);
        case TVN_GETDISPINFOA_:  return notify_item(call, ctx, h, wp, n, TVN_GETDISPINFOW_, 28, 32, 12 + 40, 1);
        case TVN_ENDLABELEDITA_: return notify_item(call, ctx, h, wp, n, TVN_ENDLABELEDITW_, 28, 32, 12 + 40, 0);
        case TVN_SELCHANGEDA_: {             /* NMTREEVIEW: action, itemOld, itemNew, pt */
            BYTE w[104]; LRESULT r;
            memcpy(w, n, 104); ((NMHDR *)w)->code = (UINT)TVN_SELCHANGEDW_;
            *(LPWSTR *)(w + 16 + 16) = NULL; *(LPWSTR *)(w + 56 + 16) = NULL;  /* texts not provided */
            r = call(ctx, h, m, wp, (LPARAM)w);
            return r;
        }
        case LVN_GETINFOTIPA_: {             /* NMLVGETINFOTIP: hdr,flags,pszText@16,cch@20 */
            BYTE w[40]; WCHAR wb[1024]; char *at = *(char **)((BYTE *)n + 16);
            int ac = *(int *)((BYTE *)n + 20); LRESULT r;
            memcpy(w, n, 40); ((NMHDR *)w)->code = (UINT)LVN_GETINFOTIPW_;
            a2w5(at, wb, 1024);
            *(LPWSTR *)(w + 16) = wb; *(int *)(w + 20) = ac > 0 && ac < 1024 ? ac : 1024;
            r = call(ctx, h, m, wp, (LPARAM)w);
            if (at && ac > 0) w2a5(wb, at, ac);
            return r;
        }
        case TTN_GETDISPINFOA_: {            /* NMTTDISPINFO: hdr, lpszText@12, szText[80]@16, hinst, uFlags, lParam */
            BYTE w[12 + 4 + 160 + 16]; LRESULT r; LPWSTR t; char *atx = (char *)n + 16;
            memset(w, 0, sizeof w);
            memcpy(w, n, 16);
            ((NMHDR *)w)->code = (UINT)TTN_GETDISPINFOW_;
            *(LPWSTR *)(w + 12) = (LPWSTR)(w + 16);
            memcpy(w + 16 + 160, (BYTE *)n + 16 + 80, 12);       /* hinst, uFlags, lParam */
            r = call(ctx, h, m, wp, (LPARAM)w);
            t = *(LPWSTR *)(w + 12);
            memcpy((BYTE *)n + 16 + 80, w + 16 + 160, 12);
            if (((ULONG_PTR)t >> 16) == 0 && t) *(LPSTR *)((BYTE *)n + 12) = (LPSTR)t;  /* resource id */
            else { w2a5(t, atx, 80); *(LPSTR *)((BYTE *)n + 12) = atx; }
            return r;
        }
        }
    } else if ((m == WM_CHAR || m == WM_SYSCHAR || m == WM_DEADCHAR) && wp >= 0x80 && wp < 0x100) {
        char c = (char)wp; WCHAR u = 0;
        MultiByteToWideChar(CP_ACP, 0, &c, 1, &u, 1);
        return call(ctx, h, m, (WPARAM)u, lp);
    } else if ((m == WM_CREATE || m == WM_NCCREATE) && lp) {
        CREATESTRUCTA *ca = (CREATESTRUCTA *)lp;
        CREATESTRUCTW cw; WCHAR nm[512], cl[256]; LRESULT r; int slot;
        memcpy(&cw, ca, sizeof cw);
        if (ca->lpszName) { a2w5(ca->lpszName, nm, 512); cw.lpszName = nm; }
        if (ca->lpszClass && ((ULONG_PTR)ca->lpszClass >> 16)) { a2w5(ca->lpszClass, cl, 256); cw.lpszClass = cl; }
        slot = cs_push(&cw, ca);
        r = call(ctx, h, m, wp, (LPARAM)&cw);
        cs_pop(slot);
        return r;
    }
    return call(ctx, h, m, wp, lp);
}

/* window classes */
static LRESULT call_wnd(void *ctx, HWND h, UINT m, WPARAM wp, LPARAM lp)
{ return CallWindowProcA((WNDPROC)ctx, h, m, wp, lp); }

LRESULT CALLBACK rexu5_wndthunk(HWND h, UINT m, WPARAM wp, LPARAM lp)
{
    WNDPROC app = cls_proc(h);
    if (!app) return DefWindowProcA(h, m, wp, lp);
    return thunk_msg(call_wnd, (void *)app, h, m, wp, lp);
}

/* dialogs: the application's DLGPROC and its init parameter travel in a
 * small block given as the dialog's init parameter, then live in a window
 * property */
typedef struct { DLGPROC app; LPARAM lp; } DLGCTX;
static const char DLGPROP[] = "REXUNIDLG";

static LRESULT call_dlg(void *ctx, HWND h, UINT m, WPARAM wp, LPARAM lp)
{ return (LRESULT)((DLGPROC)ctx)(h, m, wp, lp); }

INT_PTR CALLBACK rexu5_dlgthunk(HWND h, UINT m, WPARAM wp, LPARAM lp)
{
    DLGCTX *c;
    if (m == WM_INITDIALOG) {
        c = (DLGCTX *)lp;
        SetPropA(h, DLGPROP, (HANDLE)c);
        return (INT_PTR)c->app(h, m, wp, c->lp);
    }
    c = (DLGCTX *)GetPropA(h, DLGPROP);
    if (!c) return FALSE;
    if (m == WM_NCDESTROY) {
        INT_PTR r = c->app(h, m, wp, lp);
        RemovePropA(h, DLGPROP);
        LocalFree(c);
        return r;
    }
    return (INT_PTR)thunk_msg(call_dlg, (void *)c->app, h, m, wp, lp);
}

LPARAM rexu5_dlgctx(DLGPROC app, LPARAM lp)
{
    DLGCTX *c = (DLGCTX *)LocalAlloc(LPTR, sizeof *c);
    if (!c) return 0;
    c->app = app; c->lp = lp;
    return (LPARAM)c;
}
