/*
 * rexuni9.c - REXUNI.DLL batch 9: the common dialogs (COMDLG32.DLL)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * All nine *W functions of Windows 95's COMDLG32.DLL only return an error
 * (measured: PuTTY 0.85's "Browse..." did nothing).  Here the request is
 * converted, the ANSI function shows the dialog and the answer is converted
 * back:
 *
 *   GetOpenFileNameW GetSaveFileNameW ChooseFontW ChooseColorW FindTextW
 *   ReplaceTextW PrintDlgW PageSetupDlgW GetFileTitleW
 *
 * The structure sizes of later systems (OPENFILENAME of 88 bytes, Windows
 * 2000) are cut to what this COMDLG32 accepts.  A hook procedure is called
 * with the program's own UTF-16 structure, which has the dialog's present
 * values; the registered messages of the dialogs (FINDMSGSTRING ...) reach
 * the owner's UTF-16 window procedure the same way, and the CDM_ messages a
 * hook sends to the Explorer dialog are converted.
 */
#include <windows.h>
#include <commdlg.h>
#include <string.h>
#include "rex.h"
#include "rexlegacy.h"
#include "unimsg.h"

#define U

static LPVOID mem9(DWORD cb) { return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, cb); }
static void mfree9(LPVOID p) { if (p) HeapFree(GetProcessHeap(), 0, p); }
static int is_ptr(const void *p) { return ((ULONG_PTR)p >> 16) != 0; }
static FARPROC cd9(const char *fn)
{
    HMODULE m = GetModuleHandleA("COMDLG32.DLL"); FARPROC f;
    if (!m) m = LoadLibraryA("COMDLG32.DLL");
    f = m ? GetProcAddress(m, fn) : NULL;
    if (!f) SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return f;
}
/* a copy of its own in the other form; n characters, -1 = up to the NUL, -2 = a list ended by two NULs */
static char *dup_a(LPCWSTR w, int n)
{
    char *a; int k;
    if (!w) return NULL;
    if (n == -2) { n = 0; while (w[n] || w[n + 1]) n++; n += 2; }
    else if (n < 0) { n = 0; while (w[n]) n++; n++; }
    k = WideCharToMultiByte(CP_ACP, 0, w, n, NULL, 0, NULL, NULL);
    a = (char *)mem9((DWORD)k + 4);
    if (a) WideCharToMultiByte(CP_ACP, 0, w, n, a, k + 1, NULL, NULL);
    return a;
}
static LPCSTR res_a(LPCWSTR w, char **own) { *own = NULL; return is_ptr(w) ? (*own = dup_a(w, -1)) : (LPCSTR)w; }
/* n bytes of ANSI text into a buffer of cap characters; the characters written */
static int out_w(const char *a, int n, LPWSTR w, int cap)
{
    int k;
    if (!w || cap <= 0) return 0;
    k = MultiByteToWideChar(CP_ACP, 0, a, n, w, cap);
    if (!k && n) { w[cap - 1] = 0; k = cap; }
    return k;
}

/* ---- dialogs that are open --------------------------------------------------- */
enum { K_OFN = 1, K_FONT, K_COLOR, K_FIND, K_PRINT, K_PAGE };
typedef struct CD {
    struct CD *next; DWORD tid; int kind;
    void *a, *w;                        /* the ANSI structure and the program's */
    FARPROC hook, hook2;                /* the program's hooks (page setup and print: two) */
    HWND dlg;
    char *own[8];                       /* text of the ANSI structure */
    char *file; DWORD cfile;            /* its file buffer */
} CD;
static CD *g_cd; static CRITICAL_SECTION g_cs9; static long g_cs9i;
static void lock9(void) { rexl_cs_once(&g_cs9i, &g_cs9); EnterCriticalSection(&g_cs9); }
static void unlock9(void) { LeaveCriticalSection(&g_cs9); }
static CD *cd_new(int kind, void *w, DWORD cb)
{
    CD *c = (CD *)mem9(sizeof *c + cb);
    if (!c) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return NULL; }
    c->kind = kind; c->w = w; c->a = c + 1; c->tid = GetCurrentThreadId();
    lock9(); c->next = g_cd; g_cd = c; unlock9();
    return c;
}
static void cd_free(CD *c)
{
    CD **q; int i; DWORD e = GetLastError();
    lock9(); for (q = &g_cd; *q; q = &(*q)->next) if (*q == c) { *q = c->next; break; } unlock9();
    for (i = 0; i < 8; i++) mfree9(c->own[i]);
    mfree9(c->file); mfree9(c);
    SetLastError(e);
}
/* the dialog this window (a hook's) belongs to */
static CD *cd_of(HWND h, int kind)
{
    CD *c; DWORD t = GetCurrentThreadId(); HWND p = GetParent(h);
    lock9();
    for (c = g_cd; c; c = c->next) if (c->kind == kind && c->dlg && (c->dlg == h || c->dlg == p)) break;
    if (!c) for (c = g_cd; c; c = c->next) if (c->kind == kind && c->tid == t && !c->dlg) break;      /* not there yet: the innermost of this thread */
    unlock9();
    return c;
}
static CD *cd_by_a(const void *a) { CD *c; lock9(); for (c = g_cd; c && c->a != a; c = c->next) ; unlock9(); return c; }

/* ---- Open and Save -------------------------------------------------------------- */
#define OFN95 76                        /* OPENFILENAME up to Windows 98 */
typedef struct { DWORD cb; HWND owner; HINSTANCE inst; LPCWSTR filter; LPWSTR custom; DWORD ncustom, ifilter; LPWSTR file; DWORD nfile; LPWSTR title; DWORD ntitle;
                 LPCWSTR dir, caption; DWORD flags; WORD offfile, offext; LPCWSTR defext; LPARAM data; FARPROC hook; LPCWSTR tmpl; } OFW;
typedef struct { DWORD cb; HWND owner; HINSTANCE inst; LPCSTR filter; LPSTR custom; DWORD ncustom, ifilter; LPSTR file; DWORD nfile; LPSTR title; DWORD ntitle;
                 LPCSTR dir, caption; DWORD flags; WORD offfile, offext; LPCSTR defext; LPARAM data; FARPROC hook; LPCSTR tmpl; } OFA;
/* length of what the file buffer holds: one name, or folder NUL name NUL ... NUL NUL */
static int multi_len(const char *s, int max) { int n = 0; while (n < max - 1 && (s[n] || s[n + 1])) n++; return n + 2 > max ? max : n + 2; }
static void ofn_back(CD *c, int done)   /* the dialog's values into the program's structure */
{
    OFW *w = (OFW *)c->w; OFA *a = (OFA *)c->a; int multi;
    multi = (a->flags & (OFN_ALLOWMULTISELECT | OFN_EXPLORER)) == (OFN_ALLOWMULTISELECT | OFN_EXPLORER) && a->offfile && a->offfile < a->nfile && !a->file[a->offfile - 1];
    w->ifilter = a->ifilter;
    w->flags = done ? (w->flags & ~(DWORD)(OFN_READONLY | OFN_EXTENSIONDIFFERENT)) | (a->flags & (OFN_READONLY | OFN_EXTENSIONDIFFERENT)) : a->flags;
    if (a->file && w->file && w->nfile) {
        if (multi) { out_w(a->file, multi_len(a->file, (int)a->nfile), w->file, (int)w->nfile); if (w->nfile > 1) w->file[w->nfile - 1] = w->file[w->nfile - 2] = 0; }
        else out_w(a->file, -1, w->file, (int)w->nfile);
        w->offfile = (WORD)(a->offfile ? MultiByteToWideChar(CP_ACP, 0, a->file, a->offfile, NULL, 0) : 0);
        w->offext = (WORD)(a->offext && !multi ? MultiByteToWideChar(CP_ACP, 0, a->file, a->offext, NULL, 0) : 0);
    }
    if (a->title && w->title && w->ntitle) out_w(a->title, -1, w->title, (int)w->ntitle);
}
static UINT CALLBACK ofn_hook(HWND h, UINT m, WPARAM wp, LPARAM lp)
{
    CD *c = cd_of(h, K_OFN); OFW *w; OFA *a; UINT r; LRESULT v;
    typedef UINT (CALLBACK *HK)(HWND, UINT, WPARAM, LPARAM);
    static UINT ok, share, sel;
    if (!c || !c->hook) return 0;
    if (!c->dlg) c->dlg = h;
    w = (OFW *)c->w; a = (OFA *)c->a;
    if (!ok) { ok = RegisterWindowMessageA("commdlg_FileNameOK"); share = RegisterWindowMessageA("commdlg_ShareViolation"); sel = RegisterWindowMessageA("commdlg_LBSelChangedNotify"); }
    if (m == WM_INITDIALOG && lp == (LPARAM)a) return ((HK)c->hook)(h, m, wp, (LPARAM)w);
    if (m == WM_NOTIFY && lp && (int)((NMHDR *)lp)->code <= -601 && (int)((NMHDR *)lp)->code >= -699) {      /* CDN_... */
        struct { NMHDR hdr; void *ofn, *file; } n; UBUFW b; DWORD keep; WCHAR c0;
        memcpy(&n, (void *)lp, sizeof n);
        b.heap = NULL;
        if (n.ofn == a) n.ofn = w;
        if ((int)n.hdr.code == -604 /* CDN_SHAREVIOLATION */ && is_ptr(n.file)) n.file = rexu8_w(&b, (LPCSTR)n.file, -1);
        ofn_back(c, 0);
        keep = w->ifilter; c0 = w->file && w->nfile ? w->file[0] : 0;
        r = ((HK)c->hook)(h, m, wp, (LPARAM)&n);
        a->flags = w->flags; if (w->ifilter != keep) a->ifilter = w->ifilter;
        if (w->file && w->nfile && a->file && (int)n.hdr.code == -606 /* CDN_FILEOK */ && w->file[0] != c0)      /* another name put there by the program */
            WideCharToMultiByte(CP_ACP, 0, w->file, -1, a->file, (int)a->nfile, NULL, NULL);
        rexu8_fw(&b);
        return r;
    }
    if (m >= 0xC000 && lp && (m == ok || m == share || m == sel)) {
        UBUFW b; b.heap = NULL;
        if (m == share) { r = ((HK)c->hook)(h, m, wp, (LPARAM)rexu8_w(&b, (LPCSTR)lp, -1)); rexu8_fw(&b); return r; }
        if (lp == (LPARAM)a) { ofn_back(c, 0); return ((HK)c->hook)(h, m, wp, (LPARAM)w); }
    }
    {   LRESULT hookcall(void *, HWND, UINT, WPARAM, LPARAM); v = rexu8_a2w(hookcall, (void *)c->hook, h, m, wp, lp); }
    return (UINT)v;
}
LRESULT hookcall(void *ctx, HWND h, UINT m, WPARAM wp, LPARAM lp) { return (LRESULT)((UINT (CALLBACK *)(HWND, UINT, WPARAM, LPARAM))ctx)(h, m, wp, lp); }

static BOOL ofn9(OPENFILENAMEW *o, const char *fn)
{
    typedef BOOL (WINAPI *P)(OFA *);
    P f = (P)cd9(fn); OFW *w = (OFW *)o; OFA *a; CD *c; BOOL r; int k;
    if (!f) return FALSE;
    if (!o || o->lStructSize < OFN95) return f((OFA *)o);             /* COMDLG32 names the error */
    c = cd_new(K_OFN, o, sizeof(OFA));
    if (!c) return FALSE;
    a = (OFA *)c->a;
    memcpy(a, w, OFN95);
    a->cb = OFN95;
    a->filter = c->own[0] = dup_a(w->filter, -2);
    a->dir = c->own[1] = dup_a(w->dir, -1);
    a->caption = c->own[2] = dup_a(w->caption, -1);
    a->defext = c->own[3] = dup_a(w->defext, -1);
    if (w->custom && w->ncustom) {                                    /* two texts, the second is the pattern last used */
        a->ncustom = w->ncustom * 2 + 2;
        a->custom = c->own[4] = (char *)mem9(a->ncustom + 2);
        if (a->custom) for (k = 0; k < 2 && (DWORD)k < w->ncustom; k++) {
            LPCWSTR s = w->custom; char *d = a->custom;
            if (k) { s += lstrlenW(s) + 1; d += lstrlenA(d) + 1; }
            WideCharToMultiByte(CP_ACP, 0, s, -1, d, (int)(a->custom + a->ncustom - d), NULL, NULL);
        }
    }
    if (w->file && w->nfile) {
        a->nfile = w->nfile * 2 > 0xFFFE && w->nfile <= 0xFFFE ? 0xFFFE : w->nfile * 2;      /* (this COMDLG32 counts in 16 bits) */
        if (a->nfile > 0xFFFE) a->nfile = 0xFFFE;
        a->file = c->file = (char *)mem9(a->nfile + 2);
        if (a->file) WideCharToMultiByte(CP_ACP, 0, w->file, -1, a->file, (int)a->nfile, NULL, NULL);
    }
    if (w->title && w->ntitle) { a->ntitle = w->ntitle * 2; a->title = c->own[5] = (char *)mem9(a->ntitle + 2); }
    a->tmpl = (w->flags & OFN_ENABLETEMPLATE) ? res_a(w->tmpl, &c->own[6]) : NULL;
    a->flags &= 0x003FFFFFUL;                                         /* the flags up to Windows 95's */
    if (w->flags & OFN_ENABLEHOOK) { c->hook = w->hook; a->hook = (FARPROC)ofn_hook; }
    r = f(a);
    if (r) {
        ofn_back(c, 1);
        if (w->custom && w->ncustom && a->custom) {
            int n = out_w(a->custom, -1, w->custom, (int)w->ncustom);
            if (n > 0 && (DWORD)n < w->ncustom) out_w(a->custom + lstrlenA(a->custom) + 1, -1, w->custom + n, (int)w->ncustom - n);
        }
    } else if (w->file && w->nfile && a->file && w->nfile >= 1) {
        DWORD (WINAPI *err)(void) = (DWORD (WINAPI *)(void))cd9("CommDlgExtendedError");
        if (err && err() == 0x3003 /* FNERR_BUFFERTOOSMALL: the size needed */) *(WORD *)w->file = *(WORD *)a->file;
    }
    cd_free(c);
    return r;
}
U BOOL WINAPI rexu_GetOpenFileNameW(OPENFILENAMEW *o) { return ofn9(o, "GetOpenFileNameA"); }
U BOOL WINAPI rexu_GetSaveFileNameW(OPENFILENAMEW *o) { return ofn9(o, "GetSaveFileNameA"); }
U short WINAPI rexu_GetFileTitleW(LPCWSTR file, LPWSTR out, WORD cch)
{
    typedef short (WINAPI *P)(LPCSTR, LPSTR, WORD);
    P f = (P)cd9("GetFileTitleA"); char *a, b[MAX_PATH * 2]; short r; int n;
    if (!f || !file || !file[0]) return -1;
    a = dup_a(file, -1);
    r = a ? f(a, b, sizeof b) : (short)-1;
    mfree9(a);
    if (r) return r;
    n = MultiByteToWideChar(CP_ACP, 0, b, -1, NULL, 0);
    if (!out || n > (int)cch) return (short)n;
    MultiByteToWideChar(CP_ACP, 0, b, -1, out, cch);
    return 0;
}

/* CDM_GETSPEC ... from a hook to the Explorer dialog: the text of an ANSI dialog */
int rexu9_cdm(UCALL call, void *ctx, HWND h, UINT m, WPARAM wp, LPARAM lp, LRESULT *res)
{
    CD *c;
    if (m < WM_USER + 100 || m > WM_USER + 106 || !g_cd) return 0;
    lock9(); for (c = g_cd; c; c = c->next) if (c->kind == K_OFN && c->dlg && GetParent(c->dlg) == h) break; unlock9();
    if (!c || !(((OFA *)c->a)->flags & OFN_EXPLORER)) return 0;
    if (m <= WM_USER + 102) {                                         /* CDM_GETSPEC, GETFILEPATH, GETFOLDERPATH */
        char *b; LRESULT r; int n = (int)wp * 2 + 2;
        if (!is_ptr((void *)lp) || !wp) { *res = call(ctx, h, m, wp, lp); return 1; }
        b = (char *)mem9((DWORD)n + 2);
        if (!b) { *res = -1; return 1; }
        r = call(ctx, h, m, (WPARAM)n, (LPARAM)b);
        if (r > 0) {
            r = MultiByteToWideChar(CP_ACP, 0, b, -1, NULL, 0);
            if (r <= (LRESULT)wp) MultiByteToWideChar(CP_ACP, 0, b, -1, (LPWSTR)lp, (int)wp);
        }
        mfree9(b);
        *res = r;
        return 1;
    }
    if ((m == WM_USER + 104 || m == WM_USER + 106) && is_ptr((void *)lp)) {      /* CDM_SETCONTROLTEXT, SETDEFEXT */
        UBUFA b; *res = call(ctx, h, m, wp, (LPARAM)rexu8_a(&b, (LPCWSTR)lp, -1)); rexu8_fa(&b);
        return 1;
    }
    return 0;
}

/* ---- the other dialogs' hooks: WM_INITDIALOG brings the structure ------------------ */
typedef UINT (CALLBACK *HK9)(HWND, UINT, WPARAM, LPARAM);
static UINT hook9(int kind, int two, HWND h, UINT m, WPARAM wp, LPARAM lp, void (*back)(CD *))
{
    CD *c = cd_of(h, kind); FARPROC p;
    if (!c || (p = two ? c->hook2 : c->hook) == NULL) return 0;
    if (!c->dlg && !two) c->dlg = h;
    if (lp && lp == (LPARAM)c->a) { if (back) back(c); return ((HK9)p)(h, m, wp, (LPARAM)c->w); }
    return (UINT)rexu8_a2w(hookcall, (void *)p, h, m, wp, lp);
}

/* ---- fonts ---------------------------------------------------------------------------- */
typedef struct { DWORD cb; HWND owner; HDC dc; LOGFONTW *lf; INT size; DWORD flags; COLORREF color; LPARAM data; FARPROC hook; LPCWSTR tmpl; HINSTANCE inst;
                 LPWSTR style; WORD type, pad; INT min, max; } CFW;
typedef struct { DWORD cb; HWND owner; HDC dc; LOGFONTA *lf; INT size; DWORD flags; COLORREF color; LPARAM data; FARPROC hook; LPCSTR tmpl; HINSTANCE inst;
                 LPSTR style; WORD type, pad; INT min, max; } CFA;
#define LF_HEAD ((size_t)&((LOGFONTA *)0)->lfFaceName)
static void lf_a(const LOGFONTW *w, LOGFONTA *a)
{ memcpy(a, w, LF_HEAD); if (!WideCharToMultiByte(CP_ACP, 0, w->lfFaceName, -1, a->lfFaceName, LF_FACESIZE, NULL, NULL)) a->lfFaceName[LF_FACESIZE - 1] = 0; }
static void lf_w(const LOGFONTA *a, LOGFONTW *w)
{ memcpy(w, a, LF_HEAD); if (!MultiByteToWideChar(CP_ACP, 0, a->lfFaceName, -1, w->lfFaceName, LF_FACESIZE)) w->lfFaceName[LF_FACESIZE - 1] = 0; }
static UINT CALLBACK font_hook(HWND h, UINT m, WPARAM wp, LPARAM lp) { return hook9(K_FONT, 0, h, m, wp, lp, NULL); }
U BOOL WINAPI rexu_ChooseFontW(CFW *w)
{
    typedef BOOL (WINAPI *P)(CFA *);
    P f = (P)cd9("ChooseFontA"); CFA *a; CD *c; BOOL r; struct { LOGFONTA lf; char style[LF_FACESIZE * 2]; } *x;
    if (!f) return FALSE;
    if (!w || w->cb != sizeof *w) return f((CFA *)w);
    c = cd_new(K_FONT, w, sizeof(CFA) + sizeof *x);
    if (!c) return FALSE;
    a = (CFA *)c->a; memcpy(a, w, sizeof *a); x = (void *)(a + 1);
    if (w->lf) { a->lf = &x->lf; if (w->flags & CF_INITTOLOGFONTSTRUCT) lf_a(w->lf, &x->lf); }
    if (w->style) { a->style = x->style; if (w->flags & CF_USESTYLE) WideCharToMultiByte(CP_ACP, 0, w->style, -1, x->style, sizeof x->style, NULL, NULL); }
    a->tmpl = (w->flags & CF_ENABLETEMPLATE) ? res_a(w->tmpl, &c->own[0]) : NULL;
    if (w->flags & CF_ENABLEHOOK) { c->hook = w->hook; a->hook = (FARPROC)font_hook; }
    r = f(a);
    if (r) {
        if (w->lf) lf_w(&x->lf, w->lf);
        if (w->style) out_w(x->style, -1, w->style, LF_FACESIZE);
        w->size = a->size; w->color = a->color; w->type = a->type; w->flags = a->flags;
    }
    cd_free(c);
    return r;
}

/* ---- colours ---------------------------------------------------------------------------- */
typedef struct { DWORD cb; HWND owner, inst; COLORREF color, *custom; DWORD flags; LPARAM data; FARPROC hook; LPCWSTR tmpl; } CCW;
typedef struct { DWORD cb; HWND owner, inst; COLORREF color, *custom; DWORD flags; LPARAM data; FARPROC hook; LPCSTR tmpl; } CCA;
static void color_back(CD *c) { ((CCW *)c->w)->color = ((CCA *)c->a)->color; }
static UINT CALLBACK color_hook(HWND h, UINT m, WPARAM wp, LPARAM lp) { return hook9(K_COLOR, 0, h, m, wp, lp, color_back); }      /* (COLOROKSTRING has the structure too) */
U BOOL WINAPI rexu_ChooseColorW(CCW *w)
{
    typedef BOOL (WINAPI *P)(CCA *);
    P f = (P)cd9("ChooseColorA"); CCA *a; CD *c; BOOL r;
    if (!f) return FALSE;
    if (!w || w->cb != sizeof *w) return f((CCA *)w);
    c = cd_new(K_COLOR, w, sizeof(CCA));
    if (!c) return FALSE;
    a = (CCA *)c->a; memcpy(a, w, sizeof *a);
    a->tmpl = (w->flags & CC_ENABLETEMPLATE) ? res_a(w->tmpl, &c->own[0]) : NULL;
    if (w->flags & CC_ENABLEHOOK) { c->hook = w->hook; a->hook = (FARPROC)color_hook; }
    r = f(a);
    if (r) { w->color = a->color; w->flags = a->flags; }
    cd_free(c);
    return r;
}

/* ---- Find and Replace: the dialog stays open after the call --------------------------------- */
typedef struct { DWORD cb; HWND owner; HINSTANCE inst; DWORD flags; LPWSTR find, repl; WORD nfind, nrepl; LPARAM data; FARPROC hook; LPCWSTR tmpl; } FRW;
typedef struct { DWORD cb; HWND owner; HINSTANCE inst; DWORD flags; LPSTR find, repl; WORD nfind, nrepl; LPARAM data; FARPROC hook; LPCSTR tmpl; } FRA;
static UINT CALLBACK find_hook(HWND h, UINT m, WPARAM wp, LPARAM lp)
{
    UINT r = hook9(K_FIND, 0, h, m, wp, lp, NULL);
    if (m == WM_INITDIALOG) { CD *c = cd_of(h, K_FIND); if (c && !(((FRW *)c->w)->flags & FR_ENABLEHOOK)) r = TRUE; }
    return r;
}
static HWND find9(FRW *w, const char *fn)
{
    typedef HWND (WINAPI *P)(FRA *);
    P f = (P)cd9(fn); FRA *a; CD *c; HWND h;
    if (!f) return NULL;
    if (!w || w->cb != sizeof *w) return f((FRA *)w);
    c = cd_new(K_FIND, w, sizeof(FRA));
    if (!c) return NULL;
    a = (FRA *)c->a; memcpy(a, w, sizeof *a);
    if (w->find) { a->nfind = (WORD)(w->nfind * 2 + 2); a->find = c->own[0] = (char *)mem9(a->nfind); if (a->find) WideCharToMultiByte(CP_ACP, 0, w->find, -1, a->find, a->nfind, NULL, NULL); }
    if (w->repl) { a->nrepl = (WORD)(w->nrepl * 2 + 2); a->repl = c->own[1] = (char *)mem9(a->nrepl); if (a->repl) WideCharToMultiByte(CP_ACP, 0, w->repl, -1, a->repl, a->nrepl, NULL, NULL); }
    a->tmpl = (w->flags & FR_ENABLETEMPLATE) ? res_a(w->tmpl, &c->own[2]) : NULL;
    c->hook = (w->flags & FR_ENABLEHOOK) ? w->hook : NULL;
    if (c->hook) a->hook = (FARPROC)find_hook;
    h = f(a);
    if (h) c->dlg = h; else cd_free(c);
    return h;
}
U HWND WINAPI rexu_FindTextW(FRW *w) { return find9(w, "FindTextA"); }
U HWND WINAPI rexu_ReplaceTextW(FRW *w) { return find9(w, "ReplaceTextA"); }

/* FINDMSGSTRING, HELPMSGSTRING ... to a UTF-16 window procedure of the owner */
int rexu9_cdmsg(UCALL call, void *ctx, HWND h, UINT m, WPARAM wp, LPARAM lp, LRESULT *res)
{
    static UINT find, help; CD *c;
    if (!g_cd) return 0;
    if (!find) { find = RegisterWindowMessageA("commdlg_FindReplace"); help = RegisterWindowMessageA("commdlg_help"); }
    if (m != find && m != help) return 0;
    c = cd_by_a((const void *)lp);
    if (!c) return 0;
    if (c->kind == K_FIND) {
        FRW *w = (FRW *)c->w; FRA *a = (FRA *)c->a; int end = (a->flags & FR_DIALOGTERM) != 0;
        w->flags = a->flags;
        if (w->find && a->find) out_w(a->find, -1, w->find, w->nfind);
        if (w->repl && a->repl) out_w(a->repl, -1, w->repl, w->nrepl);
        *res = call(ctx, h, m, wp, (LPARAM)w);
        if (end) cd_free(c);
        return 1;
    }
    *res = call(ctx, h, m, wp, (LPARAM)c->w);
    return 1;
}

/* ---- printers ------------------------------------------------------------------------------------ */
#define DMN 32                          /* CCHDEVICENAME, CCHFORMNAME */
/* DEVMODE: two names, the rest is the same.  The driver's own data follows dmSize. */
static HGLOBAL dm_a(HGLOBAL h)
{
    const DEVMODEW *w; DEVMODEA *a; HGLOBAL g; DWORD tail, body;
    if (!h || (w = (const DEVMODEW *)GlobalLock(h)) == NULL) return NULL;
    tail = w->dmDriverExtra;
    body = w->dmSize > DMN * 2 ? w->dmSize - DMN : DMN; if (w->dmSize > (WORD)(size_t)&((DEVMODEW *)0)->dmFormName) body -= DMN;
    g = GlobalAlloc(GHND, sizeof *a + body + tail);
    if (g && (a = (DEVMODEA *)GlobalLock(g)) != NULL) {
        size_t f1 = (size_t)&((DEVMODEW *)0)->dmSpecVersion, f2 = (size_t)&((DEVMODEW *)0)->dmFormName, e1 = (size_t)&((DEVMODEA *)0)->dmSpecVersion, e2 = (size_t)&((DEVMODEA *)0)->dmFormName;
        WideCharToMultiByte(CP_ACP, 0, w->dmDeviceName, -1, (char *)a->dmDeviceName, DMN, NULL, NULL); a->dmDeviceName[DMN - 1] = 0;
        memcpy((char *)a + e1, (const char *)w + f1, f2 - f1);
        if (w->dmSize > f2) {
            WideCharToMultiByte(CP_ACP, 0, w->dmFormName, -1, (char *)a->dmFormName, DMN, NULL, NULL); a->dmFormName[DMN - 1] = 0;
            if (w->dmSize > f2 + DMN * 2) memcpy((char *)a + e2 + DMN, (const char *)w + f2 + DMN * 2, w->dmSize - f2 - DMN * 2);
        }
        a->dmSize = (WORD)body;
        memcpy((char *)a + body, (const char *)w + w->dmSize, tail);
        GlobalUnlock(g);
    }
    GlobalUnlock(h);
    return g;
}
static HGLOBAL dm_w(HGLOBAL h)
{
    const DEVMODEA *a; DEVMODEW *w; HGLOBAL g; DWORD tail, body; size_t f1, f2, e1, e2;
    if (!h || (a = (const DEVMODEA *)GlobalLock(h)) == NULL) return NULL;
    f1 = (size_t)&((DEVMODEW *)0)->dmSpecVersion; f2 = (size_t)&((DEVMODEW *)0)->dmFormName; e1 = (size_t)&((DEVMODEA *)0)->dmSpecVersion; e2 = (size_t)&((DEVMODEA *)0)->dmFormName;
    tail = a->dmDriverExtra; body = (DWORD)a->dmSize + DMN + (a->dmSize > e2 ? DMN : 0);
    g = GlobalAlloc(GHND, sizeof *w + body + tail);
    if (g && (w = (DEVMODEW *)GlobalLock(g)) != NULL) {
        out_w((const char *)a->dmDeviceName, -1, w->dmDeviceName, DMN);
        memcpy((char *)w + f1, (const char *)a + e1, e2 - e1);
        if (a->dmSize > e2) {
            out_w((const char *)a->dmFormName, -1, w->dmFormName, DMN);
            if (a->dmSize > e2 + DMN) memcpy((char *)w + f2 + DMN * 2, (const char *)a + e2 + DMN, a->dmSize - e2 - DMN);
        }
        w->dmSize = (WORD)body;
        memcpy((char *)w + body, (const char *)a + a->dmSize, tail);
        GlobalUnlock(g);
    }
    GlobalUnlock(h);
    return g;
}
/* DEVNAMES: offsets (in characters) of driver, device and port, and a flag */
static HGLOBAL dn_conv(HGLOBAL h, int to_wide)
{
    const WORD *s; WORD *d; HGLOBAL g; int i, o; DWORD cb = to_wide ? GlobalSize(h) * 2 + 32 : GlobalSize(h) + 32;
    if (!h || (s = (const WORD *)GlobalLock(h)) == NULL) return NULL;
    g = GlobalAlloc(GHND, cb);
    if (g && (d = (WORD *)GlobalLock(g)) != NULL) {
        o = to_wide ? 4 : 8;
        for (i = 0; i < 3; i++) {
            d[i] = (WORD)o;
            if (to_wide) o += MultiByteToWideChar(CP_ACP, 0, (const char *)s + s[i], -1, (WCHAR *)d + o, (int)(cb / 2) - o);
            else o += WideCharToMultiByte(CP_ACP, 0, (const WCHAR *)s + s[i], -1, (char *)d + o, (int)cb - o, NULL, NULL);
        }
        d[3] = s[3];
        GlobalUnlock(g);
    }
    GlobalUnlock(h);
    return g;
}
#pragma pack(1)
typedef struct { DWORD cb; HWND owner; HGLOBAL dm, dn; HDC dc; DWORD flags; WORD from, to, min, max, copies; HINSTANCE inst; LPARAM data; FARPROC hook, hook2; LPCWSTR tmpl, tmpl2; HGLOBAL ht, ht2; } PDW;
typedef struct { DWORD cb; HWND owner; HGLOBAL dm, dn; HDC dc; DWORD flags; WORD from, to, min, max, copies; HINSTANCE inst; LPARAM data; FARPROC hook, hook2; LPCSTR tmpl, tmpl2; HGLOBAL ht, ht2; } PDA;
#pragma pack()
static UINT CALLBACK print_hook(HWND h, UINT m, WPARAM wp, LPARAM lp) { return hook9(K_PRINT, 0, h, m, wp, lp, NULL); }
static UINT CALLBACK setup_hook(HWND h, UINT m, WPARAM wp, LPARAM lp) { return hook9(K_PRINT, 1, h, m, wp, lp, NULL); }
/* the printer's blocks back to the program: new ones in its place */
static void hand_back(HGLOBAL *w, HGLOBAL a, HGLOBAL (*conv)(HGLOBAL))
{
    HGLOBAL n = a ? conv(a) : NULL;
    if (*w) GlobalFree(*w);
    *w = n;
    if (a) GlobalFree(a);
}
static HGLOBAL dn_w(HGLOBAL h) { return dn_conv(h, 1); }
U BOOL WINAPI rexu_PrintDlgW(PDW *w)
{
    typedef BOOL (WINAPI *P)(PDA *);
    P f = (P)cd9("PrintDlgA"); PDA *a; CD *c; BOOL r; HGLOBAL d0, n0;
    if (!f) return FALSE;
    if (!w || w->cb != sizeof *w) return f((PDA *)w);
    c = cd_new(K_PRINT, w, sizeof(PDA));
    if (!c) return FALSE;
    a = (PDA *)c->a; memcpy(a, w, sizeof *a);
    a->dm = d0 = dm_a(w->dm); a->dn = n0 = w->dn ? dn_conv(w->dn, 0) : NULL;
    a->tmpl = (w->flags & PD_ENABLEPRINTTEMPLATE) ? res_a(w->tmpl, &c->own[0]) : NULL;
    a->tmpl2 = (w->flags & PD_ENABLESETUPTEMPLATE) ? res_a(w->tmpl2, &c->own[1]) : NULL;
    if (w->flags & PD_ENABLEPRINTHOOK) { c->hook = w->hook; a->hook = (FARPROC)print_hook; }
    if (w->flags & PD_ENABLESETUPHOOK) { c->hook2 = w->hook2; a->hook2 = (FARPROC)setup_hook; }
    r = f(a);
    if (r) {
        w->dc = a->dc; w->flags = a->flags; w->from = a->from; w->to = a->to; w->min = a->min; w->max = a->max; w->copies = a->copies;
        hand_back(&w->dm, a->dm, dm_w); hand_back(&w->dn, a->dn, dn_w);
    } else { if (a->dm) GlobalFree(a->dm); if (a->dn) GlobalFree(a->dn); }
    cd_free(c);
    return r;
}
typedef struct { DWORD cb; HWND owner; HGLOBAL dm, dn; DWORD flags; POINT paper; RECT minm, marg; HINSTANCE inst; LPARAM data; FARPROC hook, paint; LPCWSTR tmpl; HGLOBAL ht; } PSW;
typedef struct { DWORD cb; HWND owner; HGLOBAL dm, dn; DWORD flags; POINT paper; RECT minm, marg; HINSTANCE inst; LPARAM data; FARPROC hook, paint; LPCSTR tmpl; HGLOBAL ht; } PSA;
static UINT CALLBACK page_hook(HWND h, UINT m, WPARAM wp, LPARAM lp) { return hook9(K_PAGE, 0, h, m, wp, lp, NULL); }
static UINT CALLBACK paint_hook(HWND h, UINT m, WPARAM wp, LPARAM lp)
{   /* the sample page's window: every message carries data for this one hook only; WM_USER has the structure */
    CD *c; DWORD t = GetCurrentThreadId();
    lock9(); for (c = g_cd; c; c = c->next) if (c->kind == K_PAGE && c->tid == t) break; unlock9();
    if (!c || !c->hook2) return 0;
    return ((HK9)c->hook2)(h, m, wp, lp == (LPARAM)c->a ? (LPARAM)c->w : lp);
}
U BOOL WINAPI rexu_PageSetupDlgW(PSW *w)
{
    typedef BOOL (WINAPI *P)(PSA *);
    P f = (P)cd9("PageSetupDlgA"); PSA *a; CD *c; BOOL r;
    if (!f) return FALSE;
    if (!w || w->cb != sizeof *w) return f((PSA *)w);
    c = cd_new(K_PAGE, w, sizeof(PSA));
    if (!c) return FALSE;
    a = (PSA *)c->a; memcpy(a, w, sizeof *a);
    a->dm = dm_a(w->dm); a->dn = w->dn ? dn_conv(w->dn, 0) : NULL;
    a->tmpl = (w->flags & 0x00008000UL /* PSD_ENABLEPAGESETUPTEMPLATE */) ? res_a(w->tmpl, &c->own[0]) : NULL;
    if (w->flags & 0x00002000UL /* PSD_ENABLEPAGESETUPHOOK */) { c->hook = w->hook; a->hook = (FARPROC)page_hook; }
    if (w->flags & 0x00040000UL /* PSD_ENABLEPAGEPAINTHOOK */) { c->hook2 = w->paint; a->paint = (FARPROC)paint_hook; }
    r = f(a);
    if (r) {
        w->flags = a->flags; w->paper = a->paper; w->minm = a->minm; w->marg = a->marg;
        hand_back(&w->dm, a->dm, dm_w); hand_back(&w->dn, a->dn, dn_w);
    } else { if (a->dm) GlobalFree(a->dm); if (a->dn) GlobalFree(a->dn); }
    cd_free(c);
    return r;
}
