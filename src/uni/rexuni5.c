/*
 * rexuni5.c - REXUNI.DLL batch 5: common controls in both directions, and
 *             dialog procedures
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Windows 95's comctl32 (4.00) knows only the ANSI forms of the common-control
 * messages and notifications.  A Unicode program sends LVM_INSERTITEMW,
 * TB_ADDSTRINGW, SB_SETTEXTW ... (ignored by such a comctl32) and answers
 * LVN_GETDISPINFOW / TTN_GETDISPINFOW (never sent by it).  The result is an
 * application whose lists, toolbars and tooltips stay empty.
 *
 * Outgoing: rexu5_ctl() turns the W messages into their A twins - the
 *           structures are identical except for the text pointer, which is
 *           converted (and converted back for the GET messages).
 * Incoming: rexu5_notify() presents A notifications as W notifications and
 *           converts the application's answers back.
 * Which window wants what is decided in rexuni8.c; the dialog procedures of
 * the *W dialog calls are wrapped here.
 */
#include <windows.h>
#include <string.h>
#include "unifit.h"
#include "rex.h"
#include "rexlegacy.h"
#include "unimsg.h"

#define U

static void a2w5(const char *a, LPWSTR w, int cch)
{ if (w && cch > 0 && !MultiByteToWideChar(CP_ACP, 0, a ? a : "", -1, w, cch)) w[0] = 0; }
static void w2a5(LPCWSTR w, char *a, int cb)
{ if (a && cb > 0 && !rexu_fit_a(w ? w : L"", -1, a, cb)) a[0] = 0; }

#define TEXTCB_W ((LPWSTR)(LONG_PTR)-1)          /* LPSTR_TEXTCALLBACKW */

/* ======================================================================== */
/*  Outgoing W messages                                                     */
/* ======================================================================== */
enum { K_NONE, K_LV, K_HD, K_TB, K_CBEX, K_SB, K_TV, K_TC };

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
    return K_NONE;
}

/* Structures with one text pointer at a fixed position (identical A/W
 * layouts): copy, swap the pointer for an ANSI buffer, send, copy back. */
typedef struct { UINT mA; int off_text; int off_cch; int size; int get, off_mask; UINT text; } XL;      /* off_mask, text: where the structure says that its text counts; 0: always */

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
        { K_LV, 0x104B, { 0x1005, 20, 24, 60, 1, 0, 1 } },  /* LVM_GETITEMW      */
        { K_LV, 0x104C, { 0x1006, 20, 24, 60, 0, 0, 1 } },  /* LVM_SETITEMW      */
        { K_LV, 0x104D, { 0x1007, 20, 24, 60, 0, 0, 1 } },  /* LVM_INSERTITEMW   */
        { K_LV, 0x1073, { 0x102D, 20, 24, 60, 1, 0, 0 } },  /* LVM_GETITEMTEXTW  */
        { K_LV, 0x1074, { 0x102E, 20, 24, 60, 0, 0, 0 } },  /* LVM_SETITEMTEXTW  */
        { K_LV, 0x105F, { 0x1019, 12, 16, 44, 1, 0, 4 } },  /* LVM_GETCOLUMNW    */
        { K_LV, 0x1060, { 0x101A, 12, 16, 44, 0, 0, 4 } },  /* LVM_SETCOLUMNW    */
        { K_LV, 0x1061, { 0x101B, 12, 16, 44, 0, 0, 4 } },  /* LVM_INSERTCOLUMNW */
        { K_HD, 0x120B, { 0x1203,  8, 16, 48, 1, 0, 2 } },  /* HDM_GETITEMW      */
        { K_HD, 0x120C, { 0x1204,  8, 16, 48, 0, 0, 2 } },  /* HDM_SETITEMW      */
        { K_HD, 0x120A, { 0x1201,  8, 16, 48, 0, 0, 2 } },  /* HDM_INSERTITEMW   */
        { K_TV, 0x113E, { 0x110C, 16, 20, 40, 1, 0, 1 } },  /* TVM_GETITEMW      */
        { K_TV, 0x113F, { 0x110D, 16, 20, 40, 0, 0, 1 } },  /* TVM_SETITEMW      */
        { K_TV, 0x1132, { 0x1100, 24, 28, 48, 0, 8, 1 } },  /* TVM_INSERTITEMW   */
        { K_TC, 0x133C, { 0x1305, 12, 16, 28, 1, 0, 1 } },  /* TCM_GETITEMW      */
        { K_TC, 0x133D, { 0x1306, 12, 16, 28, 0, 0, 1 } },  /* TCM_SETITEMW      */
        { K_TC, 0x133E, { 0x1307, 12, 16, 28, 0, 0, 1 } },  /* TCM_INSERTITEMW   */
        { K_CBEX, 0x040B, { 0x0401,  8, 12, 36, 0, 0, 1 } }, /* CBEM_INSERTITEMW  */
        { K_CBEX, 0x040C, { 0x0405,  8, 12, 36, 0, 0, 1 } }, /* CBEM_SETITEMW     */
        { K_CBEX, 0x040D, { 0x0404,  8, 12, 36, 1, 0, 1 } }, /* CBEM_GETITEMW     */
    };
    int i;
    for (i = 0; i < (int)(sizeof t / sizeof t[0]); i++)
        if (t[i].k == kind && t[i].mW == m) { *x = t[i].x; return 1; }
    return 0;
}

/* returns 1 when handled (result in *res) */
int rexu5_ctl(UCALL call, void *ctx, HWND h, UINT m, WPARAM wp, LPARAM lp, LRESULT *res)
{
    int kind;
    XL x;
    if (m < WM_USER || !lp) return 0;              /* fast path */
    kind = ctl_kind(h);
    if (kind == K_NONE) return 0;

    if (xl_find(kind, m, &x)) {
        BYTE s[64]; char buf[1024];
        LPWSTR wt = *(LPWSTR *)((BYTE *)lp + x.off_text);
        int cch = *(int *)((BYTE *)lp + x.off_cch);
        memcpy(s, (void *)lp, x.size);
        /* a structure without a text may hold anything there (Everything 1.4
         * asks a header item for its width with the rest left as it was: the
         * text went to where that pointed, in the program's code) */
        if (x.text && !(*(UINT *)(s + x.off_mask) & x.text)) {
            *res = call(ctx, h, x.mA, wp, (LPARAM)s);
            if (x.get) { memcpy((void *)lp, s, x.size); *(LPWSTR *)((BYTE *)lp + x.off_text) = wt; *(int *)((BYTE *)lp + x.off_cch) = cch; }
            return 1;
        }
        if (x.get) {
            *(char **)(s + x.off_text) = buf;
            *(int *)(s + x.off_cch) = (int)sizeof buf;
        } else if (wt && wt != TEXTCB_W) {
            w2a5(wt, buf, sizeof buf);
            *(char **)(s + x.off_text) = buf;
        }
        *res = call(ctx, h, x.mA, wp, (LPARAM)s);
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
            *res = call(ctx, h, 0x0401, wp, (LPARAM)b); return 1;
        }
        if (m == 0x040D) {                         /* SB_GETTEXTW */
            char b[1024]; LRESULT r = call(ctx, h, 0x0402, wp, (LPARAM)b);
            a2w5(b, (LPWSTR)lp, LOWORD(r) + 1); *res = r; return 1;
        }
        break;
    case K_TB:
        if (m == 0x044D && HIWORD(lp)) {           /* TB_ADDSTRINGW (string list) */
            char b[2048]; LPCWSTR w = (LPCWSTR)lp; int o = 0;
            while (*w && o < (int)sizeof b - 2) {
                int n = rexu_fit_a(w, -1, b + o, sizeof b - o - 1);
                if (n <= 0) break;
                o += n; w += lstrlenW(w) + 1;
            }
            b[o] = 0; b[o + 1] = 0;
            *res = call(ctx, h, 0x041C, wp, (LPARAM)b); return 1;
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
            *res = call(ctx, h, m == 0x0443 ? 0x0415 : 0x0414, wp, (LPARAM)a);
            LocalFree(a);
            return 1;
        }
        break;
    }
    return 0;
}

/* ======================================================================== */
/*  Incoming: window and dialog procedure wrappers                          */
/* ======================================================================== */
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

/* LVITEM/TVITEM-bearing notification: hdr(12) + item */
static LRESULT notify_item(UCALL call, void *ctx, HWND h, WPARAM wp, NMHDR *n,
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

int rexu5_notify(UCALL call, void *ctx, HWND h, WPARAM wp, LPARAM lp, LRESULT *res)
{
    const UINT m = WM_NOTIFY;
    {
        NMHDR *n = (NMHDR *)lp;
        switch ((int)n->code) {
        case LVN_GETDISPINFOA_:  *res = notify_item(call, ctx, h, wp, n, LVN_GETDISPINFOW_, 32, 36, 12 + 36, 1); return 1;
        case LVN_BEGINLABELEDITA_: *res = notify_item(call, ctx, h, wp, n, LVN_BEGINLABELEDITW_, 32, 36, 12 + 36, 0); return 1;
        case LVN_ENDLABELEDITA_: *res = notify_item(call, ctx, h, wp, n, LVN_ENDLABELEDITW_, 32, 36, 12 + 36, 0); return 1;
        case TVN_GETDISPINFOA_:  *res = notify_item(call, ctx, h, wp, n, TVN_GETDISPINFOW_, 28, 32, 12 + 40, 1); return 1;
        case TVN_ENDLABELEDITA_: *res = notify_item(call, ctx, h, wp, n, TVN_ENDLABELEDITW_, 28, 32, 12 + 40, 0); return 1;
        case TVN_SELCHANGEDA_: {             /* NMTREEVIEW: action, itemOld, itemNew, pt */
            BYTE w[104]; LRESULT r;
            memcpy(w, n, 104); ((NMHDR *)w)->code = (UINT)TVN_SELCHANGEDW_;
            *(LPWSTR *)(w + 16 + 16) = NULL; *(LPWSTR *)(w + 56 + 16) = NULL;  /* texts not provided */
            r = call(ctx, h, m, wp, (LPARAM)w);
            *res = r; return 1;
        }
        case LVN_GETINFOTIPA_: {             /* NMLVGETINFOTIP: hdr,flags,pszText@16,cch@20 */
            BYTE w[40]; WCHAR wb[1024]; char *at = *(char **)((BYTE *)n + 16);
            int ac = *(int *)((BYTE *)n + 20); LRESULT r;
            memcpy(w, n, 40); ((NMHDR *)w)->code = (UINT)LVN_GETINFOTIPW_;
            a2w5(at, wb, 1024);
            *(LPWSTR *)(w + 16) = wb; *(int *)(w + 20) = ac > 0 && ac < 1024 ? ac : 1024;
            r = call(ctx, h, m, wp, (LPARAM)w);
            if (at && ac > 0) w2a5(wb, at, ac);
            *res = r; return 1;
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
            *res = r; return 1;
        }
        }
    }
    return 0;
}

/* ---- dialogs ----------------------------------------------------------------
 * The application's DLGPROC and its init parameter travel in a small block
 * given as the dialog's init parameter, then live in a window property.  The
 * dialog gets messages before WM_INITDIALOG - WM_SETFONT, WM_MEASUREITEM of
 * its owner-drawn controls - and the application must see them: until then
 * the block is found as the innermost dialog this thread is creating. */
typedef struct DLGCTX { DLGPROC app; LPARAM lp; struct DLGCTX *next; DWORD tid; } DLGCTX;
static const char DLGPROP[] = "REXUNIDLG";
static DLGCTX *g_dpend; static CRITICAL_SECTION g_cs5; static long g_cs5init;
static void lock5(void) { rexl_cs_once(&g_cs5init, &g_cs5); EnterCriticalSection(&g_cs5); }
static void unlock5(void) { LeaveCriticalSection(&g_cs5); }
static DLGCTX *pend_get(void)
{
    DLGCTX *c; DWORD t = GetCurrentThreadId();
    lock5(); for (c = g_dpend; c && c->tid != t; c = c->next) ; unlock5();
    return c;
}
static int pend_del(DLGCTX *x)
{
    DLGCTX **q; int r = 0;
    lock5(); for (q = &g_dpend; *q; q = &(*q)->next) if (*q == x) { *q = x->next; r = 1; break; } unlock5();
    return r;
}
static LRESULT call_dlg(void *ctx, HWND h, UINT m, WPARAM wp, LPARAM lp)
{ return (LRESULT)((DLGPROC)ctx)(h, m, wp, lp); }

/* what a dialog's buttons and edit fields have since Windows XP / 98 (REXSHIM's RexCtlFix: shimapi337.c, 338.c) */
typedef BOOL (WINAPI *CTLFIX5)(HWND, HINSTANCE, const void *, BOOL);
static BOOL CALLBACK fix5(HWND c, LPARAM l) { ((CTLFIX5)l)(c, NULL, NULL, FALSE); return TRUE; }
void rexu5_dlgfix(HWND h)
{
    static CTLFIX5 f; static int asked;
    if (!asked) { HMODULE s = GetModuleHandleA("REXSHIM.DLL"); asked = 1; if (s) f = (CTLFIX5)GetProcAddress(s, "RexCtlFix"); }
    if (f && h) EnumChildWindows(h, fix5, (LPARAM)f);
}
HWND rexu5_dlgfixed(HWND h) { DWORD e = GetLastError(); if (h && !GetPropA(h, DLGPROP)) rexu5_dlgfix(h); SetLastError(e); return h; }
INT_PTR CALLBACK rexu5_dlgthunk(HWND h, UINT m, WPARAM wp, LPARAM lp)
{
    DLGCTX *c = (DLGCTX *)GetPropA(h, DLGPROP);
    if (!c) {
        c = m == WM_INITDIALOG ? (DLGCTX *)lp : pend_get();
        if (!c) return FALSE;
        if (m == WM_INITDIALOG) {
            pend_del(c);
            SetPropA(h, DLGPROP, (HANDLE)c);
            rexu5_dlgfix(h);
            return (INT_PTR)c->app(h, m, wp, c->lp);
        }
        return (INT_PTR)rexu8_a2w(call_dlg, (void *)c->app, h, m, wp, lp);
    }
    if (m == WM_NCDESTROY) {
        INT_PTR r = c->app(h, m, wp, lp);
        RemovePropA(h, DLGPROP);
        LocalFree(c);
        return r;
    }
    if (m == 0x0055 /* WM_NOTIFYFORMAT */ && lp == 3 /* NF_QUERY */) {
        INT_PTR r = c->app(h, m, wp, lp);
        if (!r) { SetWindowLongA(h, DWL_MSGRESULT, 2 /* NFR_UNICODE */); r = TRUE; }
        return r;
    }
    return (INT_PTR)rexu8_a2w(call_dlg, (void *)c->app, h, m, wp, lp);
}
DLGPROC *rexu5_dlgproc(HWND h)
{
    DWORD pid = 0; DLGCTX *c;
    GetWindowThreadProcessId(h, &pid);
    if (pid != GetCurrentProcessId()) return NULL;
    c = (DLGCTX *)GetPropA(h, DLGPROP);
    return c ? &c->app : NULL;
}
/* before and after a dialog call */
LPARAM rexu5_dlgbegin(DLGPROC app, LPARAM lp)
{
    DLGCTX *c = (DLGCTX *)LocalAlloc(LPTR, sizeof *c);
    if (!c) return 0;
    c->app = app; c->lp = lp; c->tid = GetCurrentThreadId();
    lock5(); c->next = g_dpend; g_dpend = c; unlock5();
    return (LPARAM)c;
}
void rexu5_dlgend(LPARAM l) { if (l && pend_del((DLGCTX *)l)) LocalFree((HLOCAL)l); }       /* the dialog never came to life */
