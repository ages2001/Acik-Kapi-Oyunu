/*
 * shimapi238.c - RetroExtender shim, batch 238: drawing into a buffer, text of a theme, input contexts, sessions, profiles
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   uxtheme   BeginBufferedPaint EndBufferedPaint GetBufferedPaintDC GetBufferedPaintTargetDC
 *             GetBufferedPaintTargetRect GetBufferedPaintBits BufferedPaintClear BufferedPaintSetAlpha
 *             BeginBufferedAnimation EndBufferedAnimation DrawThemeTextEx GetThemeTransitionDuration
 *             SetWindowThemeAttribute OpenThemeDataForDpi
 *   imm32     ImmAssociateContextEx (Windows 95, NT 3.51 and 4.0 have ImmAssociateContext only)
 *   wtsapi32  WTSEnumerateSessionsA/W WTSEnumerateSessionsExA/W WTSFreeMemoryExA/W
 *   userenv   LoadUserProfileA/W UnloadUserProfile (Windows NT 4.0)
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif
#ifndef S_OK
#define S_OK 0L
#endif
#define EFAIL238 ((HRESULT)0x80004005L)
#define EPTR238 ((HRESULT)0x80004003L)
#define EARG238 ((HRESULT)0x80070057L)
#define EHANDLE238 ((HRESULT)0x80070006L)
#define UX238(P, n) P f = (P)rexl_proc("UXTHEME.DLL", n)

/* ======================================================================== */
/*  UXTHEME: a buffer to draw into                                          */
/* ======================================================================== */
/* GDI's own functions do not know the DIB sections of a system without them:
 * the ones of shimapi17.c do */
HBITMAP WINAPI rex_CreateDIBSection(HDC dc, const BITMAPINFO *bi, UINT use, void **bits, HANDLE sec, DWORD off);
HBITMAP WINAPI rex_CreateCompatibleBitmap(HDC dc, int w, int h);
HGDIOBJ WINAPI rex_SelectObject(HDC dc, HGDIOBJ o);
BOOL WINAPI rex_DeleteObject(HGDIOBJ o);
BOOL WINAPI rex_DeleteDC(HDC dc);
BOOL WINAPI rex_GdiFlush(void);
BOOL WINAPI rex_PatBlt(HDC dc, int x, int y, int w, int h, DWORD rop);
BOOL WINAPI rex_BitBlt(HDC dc, int x, int y, int w, int h, HDC src, int sx, int sy, DWORD rop);
BOOL WINAPI rex_AlphaBlend(HDC d, int dx, int dy, int dw, int dh, HDC s, int sx, int sy, int sw, int sh, DWORD bf);

typedef struct { DWORD cb, fl; const RECT *ex; const BLENDFUNCTION *bf; } PP238;                                   /* BP_PAINTPARAMS */
typedef struct { DWORD sig; HDC target, dc; HBITMAP bm; HGDIOBJ old; RECT rc, ex; void *bits; int fmt, w, h, hasex; DWORD bf; } BUF238;
#define SIG238 0x46554252UL                                                                                         /* "RBUF" */
#define SIGA238 0x4E414252UL                                                                                        /* "RBAN": an animation */
enum { BP_COMPAT, BP_DIB, BP_TOPDOWN, BP_MONO };
static BUF238 *buf238(void *h, DWORD sig) { BUF238 *b = (BUF238 *)h; return b && !((ULONG_PTR)b & 3) && !IsBadReadPtr(b, sizeof *b) && b->sig == sig ? b : NULL; }
static void end238(BUF238 *b)
{
    b->sig = 0;
    if (b->dc) { if (b->old) rex_SelectObject(b->dc, b->old); rex_DeleteDC(b->dc); }
    if (b->bm) rex_DeleteObject(b->bm);
    HeapFree(GetProcessHeap(), 0, b);
}
static BUF238 *new238(HDC target, const RECT *rc, int fmt, const PP238 *pp, DWORD sig)
{
    BUF238 *b; struct { BITMAPINFOHEADER h; RGBQUAD c[2]; } bi;
    if (!target || !rc || rc->right <= rc->left || rc->bottom <= rc->top || fmt < BP_COMPAT || fmt > BP_MONO || (pp && pp->cb != sizeof *pp)) { SetLastError((DWORD)EARG238); return NULL; }
    b = (BUF238 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *b); if (!b) return NULL;
    b->sig = sig; b->target = target; b->rc = *rc; b->fmt = fmt; b->w = rc->right - rc->left; b->h = rc->bottom - rc->top;
    if (pp && pp->ex) { b->ex = *pp->ex; b->hasex = 1; }
    if (pp && pp->bf) memcpy(&b->bf, pp->bf, sizeof b->bf); else b->bf = 0xFFFFFFFFUL;                               /* (no blending function has that number) */
    b->dc = CreateCompatibleDC(target);
    if (fmt == BP_COMPAT) b->bm = rex_CreateCompatibleBitmap(target, b->w, b->h);
    else {
        memset(&bi, 0, sizeof bi); bi.h.biSize = sizeof bi.h; bi.h.biWidth = b->w; bi.h.biHeight = fmt == BP_DIB ? b->h : -b->h; bi.h.biPlanes = 1; bi.h.biBitCount = (WORD)(fmt == BP_MONO ? 1 : 32);
        bi.c[1].rgbRed = bi.c[1].rgbGreen = bi.c[1].rgbBlue = 255;
        b->bm = rex_CreateDIBSection(b->dc, (const BITMAPINFO *)&bi, DIB_RGB_COLORS, &b->bits, NULL, 0);
    }
    if (!b->dc || !b->bm) { DWORD e = GetLastError(); end238(b); SetLastError(e); return NULL; }
    b->old = rex_SelectObject(b->dc, b->bm);
    if (fmt == BP_COMPAT && pp && (pp->fl & 1 /* BPPF_ERASE */)) rex_PatBlt(b->dc, 0, 0, b->w, b->h, BLACKNESS);     /* (a DIB section is born empty) */
    /* the buffer's coordinates are those of the target */
    SetWindowOrgEx(b->dc, rc->left, rc->top, NULL);
    IntersectClipRect(b->dc, rc->left, rc->top, rc->right, rc->bottom);
    if (b->hasex) ExcludeClipRect(b->dc, b->ex.left, b->ex.top, b->ex.right, b->ex.bottom);
    return b;
}
static void show238(BUF238 *b)
{
    int s = b->hasex ? SaveDC(b->target) : 0;
    if (s) ExcludeClipRect(b->target, b->ex.left, b->ex.top, b->ex.right, b->ex.bottom);
    if (b->bf != 0xFFFFFFFFUL) rex_AlphaBlend(b->target, b->rc.left, b->rc.top, b->w, b->h, b->dc, b->rc.left, b->rc.top, b->w, b->h, b->bf);
    else rex_BitBlt(b->target, b->rc.left, b->rc.top, b->w, b->h, b->dc, b->rc.left, b->rc.top, SRCCOPY);
    if (s) RestoreDC(b->target, s);
}
/* the part of rc (NULL = all) that lies in the buffer, counted from its top left corner */
static int part238(const BUF238 *b, const RECT *rc, RECT *r)
{
    if (!rc) { r->left = r->top = 0; r->right = b->w; r->bottom = b->h; return 1; }
    r->left = rc->left - b->rc.left; r->top = rc->top - b->rc.top; r->right = rc->right - b->rc.left; r->bottom = rc->bottom - b->rc.top;
    if (r->left < 0) r->left = 0; if (r->top < 0) r->top = 0; if (r->right > b->w) r->right = b->w; if (r->bottom > b->h) r->bottom = b->h;
    return r->right > r->left && r->bottom > r->top;
}
static DWORD *row238(const BUF238 *b, int y) { return (DWORD *)b->bits + (b->fmt == BP_DIB ? b->h - 1 - y : y) * b->w; }
REXAPI HANDLE WINAPI rex_BeginBufferedPaint(HDC target, const RECT *rc, int fmt, const PP238 *pp, HDC *out)
{
    typedef HANDLE (WINAPI *P)(HDC, const RECT *, int, const PP238 *, HDC *); UX238(P, "BeginBufferedPaint"); BUF238 *b;
    if (f) return f(target, rc, fmt, pp, out);
    if (out) *out = NULL;
    b = new238(target, rc, fmt, pp, SIG238);
    if (b && out) *out = b->dc;
    return (HANDLE)b;
}
REXAPI HRESULT WINAPI rex_EndBufferedPaint(HANDLE h, BOOL update)
{
    typedef HRESULT (WINAPI *P)(HANDLE, BOOL); UX238(P, "EndBufferedPaint"); BUF238 *b;
    if (f) return f(h, update);
    b = buf238(h, SIG238); if (!b) return EARG238;
    if (update) show238(b);
    end238(b);
    return S_OK;
}
REXAPI HDC WINAPI rex_GetBufferedPaintDC(HANDLE h)
{ typedef HDC (WINAPI *P)(HANDLE); UX238(P, "GetBufferedPaintDC"); BUF238 *b; if (f) return f(h); b = buf238(h, SIG238); return b ? b->dc : NULL; }
REXAPI HDC WINAPI rex_GetBufferedPaintTargetDC(HANDLE h)
{ typedef HDC (WINAPI *P)(HANDLE); UX238(P, "GetBufferedPaintTargetDC"); BUF238 *b; if (f) return f(h); b = buf238(h, SIG238); return b ? b->target : NULL; }
REXAPI HRESULT WINAPI rex_GetBufferedPaintTargetRect(HANDLE h, RECT *rc)
{
    typedef HRESULT (WINAPI *P)(HANDLE, RECT *); UX238(P, "GetBufferedPaintTargetRect"); BUF238 *b;
    if (f) return f(h, rc);
    if (!rc) return EPTR238;
    b = buf238(h, SIG238); if (!b) return EFAIL238;
    *rc = b->rc;
    return S_OK;
}
REXAPI HRESULT WINAPI rex_GetBufferedPaintBits(HANDLE h, RGBQUAD **bits, int *row)
{
    typedef HRESULT (WINAPI *P)(HANDLE, RGBQUAD **, int *); UX238(P, "GetBufferedPaintBits"); BUF238 *b;
    if (f) return f(h, bits, row);
    if (!bits || !row) return EPTR238;
    b = buf238(h, SIG238); if (!b || !b->bits) return EFAIL238;
    rex_GdiFlush();
    *bits = (RGBQUAD *)b->bits; *row = b->w;
    return S_OK;
}
REXAPI HRESULT WINAPI rex_BufferedPaintClear(HANDLE h, const RECT *rc)
{
    typedef HRESULT (WINAPI *P)(HANDLE, const RECT *); UX238(P, "BufferedPaintClear"); BUF238 *b; RECT r; int y;
    if (f) return f(h, rc);
    b = buf238(h, SIG238); if (!b) return EFAIL238;
    if (!part238(b, rc, &r)) return S_OK;
    if (b->fmt == BP_COMPAT || b->fmt == BP_MONO) { rex_PatBlt(b->dc, r.left + b->rc.left, r.top + b->rc.top, r.right - r.left, r.bottom - r.top, BLACKNESS); return S_OK; }
    rex_GdiFlush();
    for (y = r.top; y < r.bottom; y++) memset(row238(b, y) + r.left, 0, (size_t)(r.right - r.left) * 4);
    return S_OK;
}
REXAPI HRESULT WINAPI rex_BufferedPaintSetAlpha(HANDLE h, const RECT *rc, BYTE alpha)
{
    typedef HRESULT (WINAPI *P)(HANDLE, const RECT *, BYTE); UX238(P, "BufferedPaintSetAlpha"); BUF238 *b; RECT r; int x, y;
    if (f) return f(h, rc, alpha);
    b = buf238(h, SIG238); if (!b) return EFAIL238;
    if (b->fmt == BP_COMPAT || b->fmt == BP_MONO) return alpha == 255 ? S_OK : EFAIL238;                             /* no such channel: they are opaque */
    if (!part238(b, rc, &r)) return S_OK;
    rex_GdiFlush();
    for (y = r.top; y < r.bottom; y++) { BYTE *p = (BYTE *)(row238(b, y) + r.left) + 3; for (x = r.left; x < r.right; x++, p += 4) *p = alpha; }
    return S_OK;
}
/* Fading from one state to the next: as with the animations switched off
 * (System Properties, "Animate controls"): there is no picture of the state
 * before to be drawn, and the new one stands at once. */
REXAPI HANDLE WINAPI rex_BeginBufferedAnimation(HWND w, HDC target, const RECT *rc, int fmt, const PP238 *pp, const DWORD *ap, HDC *from, HDC *to)
{
    typedef HANDLE (WINAPI *P)(HWND, HDC, const RECT *, int, const PP238 *, const DWORD *, HDC *, HDC *); UX238(P, "BeginBufferedAnimation"); BUF238 *b;
    if (f) return f(w, target, rc, fmt, pp, ap, from, to);
    if (from) *from = NULL;
    if (to) *to = NULL;
    if (!IsWindow(w) || !ap || !from || !to || ap[0] != 16) { SetLastError((DWORD)EARG238); return NULL; }           /* (BP_ANIMATIONPARAMS: cbSize, dwFlags, style, dwDuration) */
    b = new238(target, rc, fmt, pp, SIGA238);
    if (b) *to = b->dc;
    return (HANDLE)b;
}
REXAPI HRESULT WINAPI rex_EndBufferedAnimation(HANDLE h, BOOL update)
{
    typedef HRESULT (WINAPI *P)(HANDLE, BOOL); UX238(P, "EndBufferedAnimation"); BUF238 *b;
    if (f) return f(h, update);
    b = buf238(h, SIGA238); if (!b) return EARG238;
    if (update) show238(b);
    end238(b);
    return S_OK;
}

/* ======================================================================== */
/*  UXTHEME: the rest                                                       */
/* ======================================================================== */
typedef struct { DWORD cb, fl; COLORREF text, border, shadow; int stype; POINT soff; int bsize, font, color, state; BOOL overlay; int glow; int (WINAPI *draw)(HDC, LPWSTR, int, RECT *, UINT, LPARAM); LPARAM lp; } DTT238;        /* DTTOPTS */
int rexsh_istheme29(HANDLE t); HRESULT rexsh_text29(HDC dc, LPCWSTR s, int n, DWORD fl, RECT *rc, DWORD k, DWORD color);          /* shimapi429.c */
/* Windows XP has DrawThemeText only.  (Without a theme - every system before
 * XP - there is no handle to come here with.) */
REXAPI HRESULT WINAPI rex_DrawThemeTextEx(HANDLE th, HDC dc, int part, int state, LPCWSTR s, int n, DWORD fl, RECT *rc, const DTT238 *o)
{
    typedef HRESULT (WINAPI *P)(HANDLE, HDC, int, int, LPCWSTR, int, DWORD, RECT *, const DTT238 *); UX238(P, "DrawThemeTextEx");
    typedef HRESULT (WINAPI *PT)(HANDLE, HDC, int, int, LPCWSTR, int, DWORD, DWORD, const RECT *); typedef HRESULT (WINAPI *PE)(HANDLE, HDC, int, int, LPCWSTR, int, DWORD, const RECT *, RECT *); typedef HRESULT (WINAPI *PF)(HANDLE, HDC, int, int, int, LOGFONTW *);
    PT t; PE e; PF g; DWORD k = o ? o->fl : 0; HRESULT hr;
    if (rexsh_istheme29(th)) return rexsh_text29(dc, s, n, fl, rc, k, o ? o->text : 0);
    if (f) return f(th, dc, part, state, s, n, fl, rc, o);
    if (!th) return EHANDLE238;
    if (!rc || (o && o->cb != sizeof *o)) return EARG238;
    t = (PT)rexl_proc("UXTHEME.DLL", "DrawThemeText"); e = (PE)rexl_proc("UXTHEME.DLL", "GetThemeTextExtent"); g = (PF)rexl_proc("UXTHEME.DLL", "GetThemeFont");
    if (!t || !e || !g) return EHANDLE238;
    if (k & 0x100 /* DTT_STATEID */) state = o->state;
    if ((k & 0x200 /* DTT_CALCRECT */) || (fl & DT_CALCRECT)) { RECT r; hr = e(th, dc, part, state, s, n, fl & ~(DWORD)DT_CALCRECT, rc, &r); if (hr == S_OK) *rc = r; return hr; }
    if (k & 0x1001 /* DTT_TEXTCOLOR, DTT_CALLBACK */) {                                                               /* the theme's letters in another colour, or drawn by the program */
        LOGFONTW lf; HFONT hf = NULL; HGDIOBJ old = NULL; COLORREF was = CLR_INVALID; int bk = SetBkMode(dc, TRANSPARENT);
        if (g(th, dc, part, state, (k & 0x40 /* DTT_FONTPROP */) ? o->font : 210 /* TMT_FONT */, &lf) == S_OK) hf = CreateFontIndirectW(&lf);
        if (hf) old = SelectObject(dc, hf);
        if (k & 1) was = SetTextColor(dc, o->text);
        if ((k & 0x1000) && o->draw) o->draw(dc, (LPWSTR)s, n, rc, fl, o->lp); else DrawTextW(dc, s, n, rc, fl);
        if (k & 1) SetTextColor(dc, was);
        if (hf) { SelectObject(dc, old); DeleteObject(hf); }
        SetBkMode(dc, bk);
        return S_OK;
    }
    return t(th, dc, part, state, s, n, fl, 0, rc);
}
REXAPI HRESULT WINAPI rex_GetThemeTransitionDuration(HANDLE th, int part, int from, int to, int prop, DWORD *ms)
{   /* XP's themes have no such times: at once */
    typedef HRESULT (WINAPI *P)(HANDLE, int, int, int, int, DWORD *); UX238(P, "GetThemeTransitionDuration");
    if (f) return f(th, part, from, to, prop, ms);
    if (!ms) return EARG238;
    *ms = 0;
    return th ? S_OK : EHANDLE238;
}
/* What a frame drawn by the desktop composition leaves out (its caption's
 * text, icon, menu).  Without composition Windows keeps the wish with the
 * window and draws the frame as always. */
REXAPI HRESULT WINAPI rex_SetWindowThemeAttribute(HWND w, int kind, const DWORD *o, DWORD cb)
{
    typedef HRESULT (WINAPI *P)(HWND, int, const DWORD *, DWORD); UX238(P, "SetWindowThemeAttribute"); DWORD v;
    if (f) return f(w, kind, o, cb);
    if (kind != 1 /* WTA_NONCLIENT */ || !o || cb != 8) return EARG238;
    if (!IsWindow(w)) return EHANDLE238;
    v = (DWORD)(ULONG_PTR)GetPropA(w, "RXWTNCA"); v = (v & ~o[1]) | (o[0] & o[1]);                                   /* dwFlags, dwMask */
    if (v) SetPropA(w, "RXWTNCA", (HANDLE)(ULONG_PTR)v); else RemovePropA(w, "RXWTNCA");
    return S_OK;
}
HANDLE WINAPI rex_OpenThemeData(HWND w, LPCWSTR cls);                                                                /* shimapi5.c */
REXAPI HANDLE WINAPI rex_OpenThemeDataForDpi(HWND w, LPCWSTR cls, UINT dpi)
{
    typedef HANDLE (WINAPI *P)(HWND, LPCWSTR, UINT); typedef HANDLE (WINAPI *PO)(HWND, LPCWSTR); UX238(P, "OpenThemeDataForDpi"); PO o;
    if (f) return f(w, cls, dpi);
    o = (PO)rexl_proc("UXTHEME.DLL", "OpenThemeData");                                                                /* one resolution for all windows */
    return o ? o(w, cls) : rex_OpenThemeData(w, cls);
}

/* ======================================================================== */
/*  IMM32                                                                   */
/* ======================================================================== */
/* The context a window had before the program took it away is what
 * IACE_DEFAULT brings back. */
typedef HANDLE (WINAPI *ASSOC238)(HWND, HANDLE);
static void assoc238(ASSOC238 a, HWND w, HANDLE imc, DWORD fl)
{
    HANDLE had, keep = GetPropA(w, "RXIMC");
    if (fl & 0x20 /* IACE_IGNORENOCONTEXT */) {
        typedef HANDLE (WINAPI *PG)(HWND); typedef BOOL (WINAPI *PR)(HWND, HANDLE); PG g = (PG)rexl_proc("IMM32.DLL", "ImmGetContext"); PR r = (PR)rexl_proc("IMM32.DLL", "ImmReleaseContext");
        HANDLE c = g ? g(w) : NULL; if (c && r) r(w, c); if (!c) return;
    }
    if (fl & 0x10 /* IACE_DEFAULT */) { if (keep) { a(w, keep); RemovePropA(w, "RXIMC"); } return; }                  /* (never taken away: it still has it) */
    had = a(w, imc);
    if (had && had != imc && !keep) SetPropA(w, "RXIMC", had);
}
typedef struct { ASSOC238 a; HANDLE imc; DWORD fl, tid; } KIDS238;
static BOOL CALLBACK kid238(HWND w, LPARAM l) { KIDS238 *k = (KIDS238 *)l; if (GetWindowThreadProcessId(w, NULL) == k->tid) assoc238(k->a, w, k->imc, k->fl); return TRUE; }
REXAPI BOOL WINAPI rex_ImmAssociateContextEx(HWND w, HANDLE imc, DWORD fl)
{
    typedef BOOL (WINAPI *P)(HWND, HANDLE, DWORD); P f = (P)rexl_proc("IMM32.DLL", "ImmAssociateContextEx"); KIDS238 k;
    if (f) return f(w, imc, fl);
    k.a = (ASSOC238)rexl_proc("IMM32.DLL", "ImmAssociateContext"); k.tid = GetCurrentThreadId();
    if (!k.a || !IsWindow(w) || GetWindowThreadProcessId(w, NULL) != k.tid || (fl & ~0x31UL)) return FALSE;
    k.imc = imc; k.fl = fl;
    if (fl & 1 /* IACE_CHILDREN */) EnumChildWindows(w, kid238, (LPARAM)&k);
    assoc238(k.a, w, imc, fl);
    return TRUE;
}

/* ======================================================================== */
/*  WTSAPI32: the sessions of a computer with one                           */
/* ======================================================================== */
BOOL WINAPI rex_WTSQuerySessionInformationW(HANDLE srv, DWORD sid, int cls, LPWSTR *buf, DWORD *len);               /* shimapi37.c */
BOOL WINAPI rex_WTSQuerySessionInformationA(HANDLE srv, DWORD sid, int cls, LPSTR *buf, DWORD *len);
typedef struct { DWORD id; void *name; int state; } SES238;
typedef struct { DWORD env; int state; DWORD id; void *name, *host, *user, *domain, *farm; } SES1_238;
static BOOL no238(DWORD e) { SetLastError(e); return FALSE; }
static BOOL ses238(DWORD res, DWORD ver, SES238 **out, DWORD *n, int wide)
{
    SES238 *s;
    if (res || ver != 1 || !out || !n) return no238(ERROR_INVALID_PARAMETER);
    s = (SES238 *)LocalAlloc(LPTR, sizeof *s + 16); if (!s) return no238(ERROR_NOT_ENOUGH_MEMORY);
    s->id = 0; s->state = 0 /* WTSActive */; s->name = s + 1;
    if (wide) memcpy(s->name, L"Console", 16); else memcpy(s->name, "Console", 8);
    *out = s; *n = 1;
    return TRUE;
}
REXAPI BOOL WINAPI rex_WTSEnumerateSessionsW(HANDLE srv, DWORD res, DWORD ver, SES238 **out, DWORD *n)
{ typedef BOOL (WINAPI *P)(HANDLE, DWORD, DWORD, SES238 **, DWORD *); P f = (P)rexl_proc("WTSAPI32.DLL", "WTSEnumerateSessionsW"); return f ? f(srv, res, ver, out, n) : ses238(res, ver, out, n, 1); }
REXAPI BOOL WINAPI rex_WTSEnumerateSessionsA(HANDLE srv, DWORD res, DWORD ver, SES238 **out, DWORD *n)
{ typedef BOOL (WINAPI *P)(HANDLE, DWORD, DWORD, SES238 **, DWORD *); P f = (P)rexl_proc("WTSAPI32.DLL", "WTSEnumerateSessionsA"); return f ? f(srv, res, ver, out, n) : ses238(res, ver, out, n, 0); }
static BOOL sesx238(HANDLE srv, DWORD *level, DWORD filter, SES1_238 **out, DWORD *n, int wide)
{   /* the strings are blocks of their own: WTSFreeMemoryEx knows the structure */
    SES1_238 *s; DWORD l; int i;
    if (!level || *level != 1 || filter || !out || !n) return no238(ERROR_INVALID_PARAMETER);
    s = (SES1_238 *)LocalAlloc(LPTR, sizeof *s); if (!s) return no238(ERROR_NOT_ENOUGH_MEMORY);
    s->name = LocalAlloc(LPTR, 16); if (s->name) { if (wide) memcpy(s->name, L"Console", 16); else memcpy(s->name, "Console", 8); }
    for (i = 0; i < 2; i++) { void **p = i ? &s->domain : &s->user; int c = i ? 7 : 5;                                /* WTSDomainName, WTSUserName */
        if (!(wide ? rex_WTSQuerySessionInformationW(srv, 0, c, (LPWSTR *)p, &l) : rex_WTSQuerySessionInformationA(srv, 0, c, (LPSTR *)p, &l))) *p = NULL; }
    *out = s; *n = 1;
    return TRUE;
}
REXAPI BOOL WINAPI rex_WTSEnumerateSessionsExW(HANDLE srv, DWORD *level, DWORD filter, SES1_238 **out, DWORD *n)
{ typedef BOOL (WINAPI *P)(HANDLE, DWORD *, DWORD, SES1_238 **, DWORD *); P f = (P)rexl_proc("WTSAPI32.DLL", "WTSEnumerateSessionsExW"); return f ? f(srv, level, filter, out, n) : sesx238(srv, level, filter, out, n, 1); }
REXAPI BOOL WINAPI rex_WTSEnumerateSessionsExA(HANDLE srv, DWORD *level, DWORD filter, SES1_238 **out, DWORD *n)
{ typedef BOOL (WINAPI *P)(HANDLE, DWORD *, DWORD, SES1_238 **, DWORD *); P f = (P)rexl_proc("WTSAPI32.DLL", "WTSEnumerateSessionsExA"); return f ? f(srv, level, filter, out, n) : sesx238(srv, level, filter, out, n, 0); }
static BOOL free238(int cls, void *p, ULONG n)
{
    ULONG i; void **q; int k;
    if (cls < 0 || cls > 2) return no238(ERROR_INVALID_PARAMETER);
    if (!p) return TRUE;
    if (cls == 2) for (i = 0; i < n; i++) for (q = &((SES1_238 *)p)[i].name, k = 0; k < 5; k++) if (q[k]) LocalFree((HLOCAL)q[k]);
    LocalFree((HLOCAL)p);
    return TRUE;
}
REXAPI BOOL WINAPI rex_WTSFreeMemoryExW(int cls, void *p, ULONG n) { typedef BOOL (WINAPI *P)(int, void *, ULONG); P f = (P)rexl_proc("WTSAPI32.DLL", "WTSFreeMemoryExW"); return f ? f(cls, p, n) : free238(cls, p, n); }
REXAPI BOOL WINAPI rex_WTSFreeMemoryExA(int cls, void *p, ULONG n) { typedef BOOL (WINAPI *P)(int, void *, ULONG); P f = (P)rexl_proc("WTSAPI32.DLL", "WTSFreeMemoryExA"); return f ? f(cls, p, n) : free238(cls, p, n); }

/* ======================================================================== */
/*  USERENV: a user's part of the registry                                  */
/* ======================================================================== */
/* Windows NT 3.x keeps the users' hives in system32\config and their files'
 * names under ProfileList, as its successors do. */
typedef struct { DWORD cb, fl; LPWSTR user, path, def, server, policy; HANDLE prof; } PI238;                         /* PROFILEINFOW */
#define NINE238 ((GetVersion() & 0x80000000UL) != 0)
static int sid238(HANDLE tok, char *t)                                  /* the token's user as text, S-1-5-... */
{
    BYTE b[200]; DWORD n, i; TOKEN_USER *u = (TOKEN_USER *)b; SID_IDENTIFIER_AUTHORITY *a; DWORD k;
    if (!GetTokenInformation(tok, TokenUser, b, sizeof b, &n)) return 0;
    a = GetSidIdentifierAuthority(u->User.Sid); k = (DWORD)a->Value[2] << 24 | (DWORD)a->Value[3] << 16 | (DWORD)a->Value[4] << 8 | a->Value[5];
    n = (DWORD)wsprintfA(t, "S-%d-%lu", ((BYTE *)u->User.Sid)[0], k);
    for (i = 0; i < *GetSidSubAuthorityCount(u->User.Sid); i++) n += (DWORD)wsprintfA(t + n, "-%lu", *GetSidSubAuthority(u->User.Sid, i));
    return 1;
}
static void right238(const char *name, int on)
{
    HANDLE t; TOKEN_PRIVILEGES p;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &t)) return;
    p.PrivilegeCount = 1; p.Privileges[0].Attributes = on ? SE_PRIVILEGE_ENABLED : 0;
    if (LookupPrivilegeValueA(NULL, name, &p.Privileges[0].Luid)) AdjustTokenPrivileges(t, FALSE, &p, 0, NULL, NULL);
    CloseHandle(t);
}
static BOOL load238(HANDLE tok, HANDLE *prof)
{
    char sid[200], key[300], v[MAX_PATH], path[MAX_PATH]; HKEY h; LONG r; DWORD n = sizeof v, t;
    if (NINE238) return no238(ERROR_CALL_NOT_IMPLEMENTED);
    if (!sid238(tok, sid)) return FALSE;
    if (RegOpenKeyExA(HKEY_USERS, sid, 0, MAXIMUM_ALLOWED, &h) == ERROR_SUCCESS) { *prof = (HANDLE)h; return TRUE; }  /* loaded: this user, or a service of it */
    lstrcpyA(key, "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\ProfileList\\"); lstrcatA(key, sid);
    r = RegOpenKeyExA(HKEY_LOCAL_MACHINE, key, 0, KEY_READ, &h); if (r) return no238((DWORD)r);
    r = RegQueryValueExA(h, "ProfileImagePath", NULL, &t, (BYTE *)v, &n); RegCloseKey(h); if (r) return no238((DWORD)r);
    if (!ExpandEnvironmentStringsA(v, path, MAX_PATH)) return FALSE;
    if (GetFileAttributesA(path) != 0xFFFFFFFFUL && (GetFileAttributesA(path) & FILE_ATTRIBUTE_DIRECTORY)) lstrcatA(path, "\\NTUSER.DAT");      /* NT 4.0: a folder with the hive in it */
    right238("SeRestorePrivilege", 1); right238("SeBackupPrivilege", 1);
    r = RegLoadKeyA(HKEY_USERS, sid, path);
    right238("SeRestorePrivilege", 0); right238("SeBackupPrivilege", 0);
    if (!r) r = RegOpenKeyExA(HKEY_USERS, sid, 0, MAXIMUM_ALLOWED, &h);
    if (r) return no238((DWORD)r);
    *prof = (HANDLE)h;
    return TRUE;
}
REXAPI BOOL WINAPI rex_LoadUserProfileW(HANDLE tok, PI238 *p)
{
    typedef BOOL (WINAPI *P)(HANDLE, PI238 *); P f = (P)rexl_proc("USERENV.DLL", "LoadUserProfileW");
    if (f) return f(tok, p);
    if (!p || p->cb != sizeof *p || !p->user || !p->user[0]) return no238(ERROR_INVALID_PARAMETER);
    return load238(tok, &p->prof);
}
REXAPI BOOL WINAPI rex_LoadUserProfileA(HANDLE tok, PI238 *p)
{
    typedef BOOL (WINAPI *P)(HANDLE, PI238 *); P f = (P)rexl_proc("USERENV.DLL", "LoadUserProfileA");
    if (f) return f(tok, p);
    if (!p || p->cb != sizeof *p || !p->user || !*(char *)p->user) return no238(ERROR_INVALID_PARAMETER);
    return load238(tok, &p->prof);
}
REXAPI BOOL WINAPI rex_UnloadUserProfile(HANDLE tok, HANDLE prof)
{
    typedef BOOL (WINAPI *P)(HANDLE, HANDLE); P f = (P)rexl_proc("USERENV.DLL", "UnloadUserProfile"); char sid[200], me[200]; HANDLE t; LONG r;
    if (f) return f(tok, prof);
    if (NINE238) return no238(ERROR_CALL_NOT_IMPLEMENTED);
    r = RegCloseKey((HKEY)prof); if (r) return no238((DWORD)r);
    if (!sid238(tok, sid)) return FALSE;
    me[0] = 0; if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &t)) { sid238(t, me); CloseHandle(t); }
    if (!lstrcmpA(sid, me)) return TRUE;                                /* the user who is logged on: it stays */
    right238("SeRestorePrivilege", 1); right238("SeBackupPrivilege", 1);
    RegUnLoadKeyA(HKEY_USERS, sid);                                     /* (still in use by somebody else: it stays too) */
    right238("SeRestorePrivilege", 0); right238("SeBackupPrivilege", 0);
    return TRUE;
}
