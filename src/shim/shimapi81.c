/*
 * shimapi81.c - RetroExtender shim, batch 81: stock objects the old
 *               systems do not have
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   DEFAULT_GUI_FONT (17)  Windows 95 / NT 4.0.  GetStockObject answers NULL
 *                          on Windows NT 3.x; MFC programs take its font
 *                          object and use it (CPU-Z 2.x faulted at 0x4 of a
 *                          NULL CFont on NT 3.51).  REXSHIM gives the font
 *                          those systems define it as: MS Sans Serif, 8 pt.
 *   DC_BRUSH (18), DC_PEN (19)  Windows 2000.  A brush and a pen whose
 *                          colour each DC keeps (SetDCBrushColor /
 *                          SetDCPenColor).  REXSHIM keeps the colours of
 *                          up to 128 DCs; selecting the DC brush or pen
 *                          selects a solid one of the DC's colour, and a
 *                          colour change while it is selected replaces it.
 *
 * Bound where the system answers NULL for the object (rexh_stock in
 * rexhost.h, rexsh_stock_override).
 *
 * Also: VerQueryValueA / W on Windows NT 3.x write into the sub-block name
 * while they take it apart.  A program that passes a constant
 * (L"\\VarFileInfo\\Translation" in its read-only data) faults inside
 * VERSION.DLL (CPU-Z 2.x on NT 3.51, measured with gdb).  REXSHIM hands
 * the system a copy (rexh_verq, rexsh_verq_override).
 */
#define REXAPI
#include <windows.h>
#include "rex.h"
#include "shimhost.h"
#include "../common/rexlegacy.h"

#define RX_DEFAULT_GUI_FONT 17
#define RX_DC_BRUSH 18
#define RX_DC_PEN 19

static HFONT g_guifont81;
static HBRUSH g_dcb81;          /* what GetStockObject(DC_BRUSH) answers */
static HPEN g_dcp81;            /* what GetStockObject(DC_PEN) answers   */
/* bc, pc: the DC's colours; b, p: the DC's own brush and pen while they are
 * selected; fb, fbc: the brush FillRect and FrameRect use */
typedef struct { HDC dc; COLORREF bc, pc; HBRUSH b; HPEN p; HBRUSH fb; COLORREF fbc; } DC81;
static DC81 g_dc81[128]; static int g_ndc81, g_next81;
static CRITICAL_SECTION g_cs81; static long volatile g_csinit81;

/* DeleteObject on a stock object or a system colour's brush does nothing and
 * succeeds.  MFC's font objects delete what was attached to them: the boxes
 * of WordPad's format bar lost DEFAULT_GUI_FONT and showed the System font
 * (NT 3.1).  Asked by rex_DeleteObject (shimapi17.c). */
int rexsh_sysbrush_is(HGDIOBJ o);                       /* shimapi11.c */
int rexsh_is_stock(HGDIOBJ o) { return o && (o == (HGDIOBJ)g_guifont81 || o == (HGDIOBJ)g_dcb81 || o == (HGDIOBJ)g_dcp81 || rexsh_sysbrush_is(o)); }
static void lock81(void)
{
    if (rexl_cas(&g_csinit81, 1, 0) == 0) { InitializeCriticalSection(&g_cs81); g_csinit81 = 2; }
    while (g_csinit81 != 2) Sleep(0);
    EnterCriticalSection(&g_cs81);
}

static int no_dcobj81(void)
{
    static int r = -1;
    if (r < 0) r = GetStockObject(RX_DC_BRUSH) == NULL;
    return r;
}

static HGDIOBJ sentinels81(int which)
{
    lock81();
    if (!g_dcb81) g_dcb81 = CreateSolidBrush(RGB(255, 255, 255));
    if (!g_dcp81) g_dcp81 = CreatePen(PS_SOLID, 0, RGB(0, 0, 0));
    LeaveCriticalSection(&g_cs81);
    return which == RX_DC_BRUSH ? (HGDIOBJ)g_dcb81 : (HGDIOBJ)g_dcp81;
}

/* the entry of a DC (made with the defaults: white brush, black pen) */
static DC81 *entry81(HDC dc, int make)
{
    int i;
    for (i = 0; i < g_ndc81; i++) if (g_dc81[i].dc == dc) return &g_dc81[i];
    if (!make) return NULL;
    for (i = 0; i < g_ndc81 && g_dc81[i].dc; i++) ;           /* a place a deleted DC left */
    if (i < g_ndc81) ;
    else if (g_ndc81 < 128) i = g_ndc81++;
    else {
        i = g_next81; g_next81 = (g_next81 + 1) % 128;          /* the oldest goes */
        if (g_dc81[i].b) DeleteObject(g_dc81[i].b);
        if (g_dc81[i].p) DeleteObject(g_dc81[i].p);
        if (g_dc81[i].fb) DeleteObject(g_dc81[i].fb);
    }
    g_dc81[i].fb = NULL; g_dc81[i].fbc = 0;
    g_dc81[i].dc = dc; g_dc81[i].bc = RGB(255, 255, 255); g_dc81[i].pc = RGB(0, 0, 0);
    g_dc81[i].b = NULL; g_dc81[i].p = NULL;
    return &g_dc81[i];
}

REXAPI HGDIOBJ WINAPI rex_GetStockObject(int i)
{
    HGDIOBJ h = GetStockObject(i);
    if (h) return h;
    if (i == RX_DEFAULT_GUI_FONT) {
        lock81();
        if (!g_guifont81) {
            LOGFONTA lf; HDC dc = GetDC(NULL);
            ZeroMemory(&lf, sizeof lf);
            lf.lfHeight = -MulDiv(8, dc ? GetDeviceCaps(dc, LOGPIXELSY) : 96, 72);
            lf.lfWeight = FW_NORMAL; lf.lfCharSet = DEFAULT_CHARSET;
            lf.lfPitchAndFamily = VARIABLE_PITCH | FF_SWISS;
            lstrcpyA(lf.lfFaceName, "MS Sans Serif");
            if (dc) ReleaseDC(NULL, dc);
            g_guifont81 = CreateFontIndirectA(&lf);
        }
        LeaveCriticalSection(&g_cs81);
        return g_guifont81 ? (HGDIOBJ)g_guifont81 : GetStockObject(ANSI_VAR_FONT);
    }
    if (i == RX_DC_BRUSH || i == RX_DC_PEN) return sentinels81(i);
    return NULL;
}

COLORREF rexsh_plain_colour(COLORREF c);                                     /* shimapi158.c */
/* select the DC's own brush / pen of its colour in place of the sentinel;
 * answers what was selected (the sentinel for the DC's previous own one) */
static HGDIOBJ dcsel81(HDC dc, int brush)
{
    DC81 *e; HGDIOBJ n, old, prev;
    lock81();
    e = entry81(dc, 1);
    prev = brush ? (HGDIOBJ)e->b : (HGDIOBJ)e->p;
    n = brush ? (HGDIOBJ)CreateSolidBrush(rexsh_plain_colour(e->bc)) : (HGDIOBJ)CreatePen(PS_SOLID, 0, e->pc);
    old = n ? SelectObject(dc, n) : NULL;
    if (n) {
        if (brush) e->b = (HBRUSH)n; else e->p = (HPEN)n;
        if (prev && prev != old) DeleteObject(prev);          /* not selected any more */
    }
    if (old && old == prev) { DeleteObject(prev); old = brush ? (HGDIOBJ)g_dcb81 : (HGDIOBJ)g_dcp81; }
    LeaveCriticalSection(&g_cs81);
    return old;
}

/* SelectObject (shimapi17.c's, which also follows DIB sections) asks these
 * first and last: the DC brush / pen sentinels select the DC's own object,
 * and the DC's own object comes back as the sentinel */
HGDIOBJ rexsh_dcobj_pre(HDC dc, HGDIOBJ o, int *done)
{
    *done = 0;
    if (!o || !no_dcobj81() || (o != (HGDIOBJ)g_dcb81 && o != (HGDIOBJ)g_dcp81)) return NULL;
    *done = 1;
    return dcsel81(dc, o == (HGDIOBJ)g_dcb81);
}
HGDIOBJ rexsh_dcobj_post(HDC dc, HGDIOBJ old)
{
    DC81 *e;
    if (!old || !g_ndc81 || !no_dcobj81()) return old;
    lock81();
    e = entry81(dc, 0);
    if (e && old == (HGDIOBJ)e->b) old = (HGDIOBJ)g_dcb81;
    else if (e && old == (HGDIOBJ)e->p) old = (HGDIOBJ)g_dcp81;
    LeaveCriticalSection(&g_cs81);
    return old;
}

static COLORREF setcol81(HDC dc, COLORREF c, int brush)
{
    typedef COLORREF (WINAPI *P)(HDC, COLORREF);
    HMODULE g = GetModuleHandleA("GDI32.DLL");
    P h = g ? (P)GetProcAddress(g, brush ? "SetDCBrushColor" : "SetDCPenColor") : NULL;
    DC81 *e; COLORREF old; HGDIOBJ cur;
    if (h && !no_dcobj81()) return h(dc, c);
    if (!dc) { SetLastError(ERROR_INVALID_HANDLE); return CLR_INVALID; }
    lock81();
    e = entry81(dc, 1);
    old = brush ? e->bc : e->pc;
    if (brush) e->bc = c; else e->pc = c;
    cur = GetCurrentObject(dc, brush ? OBJ_BRUSH : OBJ_PEN);
    if (cur && cur == (brush ? (HGDIOBJ)e->b : (HGDIOBJ)e->p)) { LeaveCriticalSection(&g_cs81); dcsel81(dc, brush); }
    else LeaveCriticalSection(&g_cs81);
    return old;
}
/* FillRect and FrameRect take the DC brush without its being selected: the
 * brush of the DC's colour (they filled with white, the stand-in's own
 * colour: tabs of Notepad++, measured with MBTEST on NT 3.1) */
HBRUSH rexsh_dcbrush(HDC dc, HBRUSH b)
{
    DC81 *e; HBRUSH n; COLORREF c;
    if (!b || b != g_dcb81) return b;
    lock81();
    e = entry81(dc, 0);
    if (e) {
        c = rexsh_plain_colour(e->bc);
        if (!e->fb || e->fbc != c) {
            n = CreateSolidBrush(c);
            if (n) { if (e->fb) DeleteObject(e->fb); e->fb = n; e->fbc = c; }
        }
        if (e->fb) b = e->fb;
    }
    LeaveCriticalSection(&g_cs81);
    return b;
}
/* a DC is gone: the next one with its handle begins with white and black */
void rexsh_dc_gone(HDC dc)
{
    DC81 *e;
    if (!g_ndc81) return;
    lock81();
    e = entry81(dc, 0);
    if (e) {
        if (e->b) DeleteObject(e->b);
        if (e->p) DeleteObject(e->p);
        if (e->fb) DeleteObject(e->fb);
        e->b = NULL; e->p = NULL; e->fb = NULL; e->dc = NULL; e->bc = RGB(255, 255, 255); e->pc = RGB(0, 0, 0);
    }
    LeaveCriticalSection(&g_cs81);
}
REXAPI COLORREF WINAPI rex_SetDCBrushColor(HDC dc, COLORREF c) { return setcol81(dc, c, 1); }
REXAPI COLORREF WINAPI rex_SetDCPenColor(HDC dc, COLORREF c)   { return setcol81(dc, c, 0); }

static COLORREF getcol81(HDC dc, int brush)
{
    typedef COLORREF (WINAPI *P)(HDC);
    HMODULE g = GetModuleHandleA("GDI32.DLL");
    P h = g ? (P)GetProcAddress(g, brush ? "GetDCBrushColor" : "GetDCPenColor") : NULL;
    DC81 *e; COLORREF r;
    if (h && !no_dcobj81()) return h(dc);
    lock81();
    e = entry81(dc, 0);
    r = e ? (brush ? e->bc : e->pc) : (brush ? RGB(255, 255, 255) : RGB(0, 0, 0));
    LeaveCriticalSection(&g_cs81);
    return r;
}
REXAPI COLORREF WINAPI rex_GetDCBrushColor(HDC dc) { return getcol81(dc, 1); }
REXAPI COLORREF WINAPI rex_GetDCPenColor(HDC dc)   { return getcol81(dc, 0); }

int rexsh_stock_override(const char *name)
{
    if (!rexl_ncmp(name, "GetStockObject") || !rexl_ncmp(name, "DeleteObject")) return GetStockObject(RX_DEFAULT_GUI_FONT) == NULL || no_dcobj81();
    if (!rexl_ncmp(name, "SelectObject")) return no_dcobj81();
    return 0;
}

/* ---- VerQueryValue on NT 3.x --------------------------------------------- */

static int nt3x81(void)
{
    DWORD v = GetVersion();
    return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) < 4;
}

REXAPI BOOL WINAPI rex_VerQueryValueW(LPCVOID blk, LPCWSTR sub, LPVOID *out, PUINT len)
{
    typedef BOOL (WINAPI *P)(LPCVOID, LPCWSTR, LPVOID *, PUINT);
    HMODULE m = LoadLibraryA("VERSION.DLL"); P h = m ? (P)GetProcAddress(m, "VerQueryValueW") : NULL;
    WCHAR cp[260]; int i;
    if (!h) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
    if (!sub || !nt3x81()) return h(blk, sub, out, len);
    for (i = 0; i < 259 && sub[i]; i++) cp[i] = sub[i];
    cp[i] = 0;
    return h(blk, cp, out, len);
}

REXAPI BOOL WINAPI rex_VerQueryValueA(LPCVOID blk, LPCSTR sub, LPVOID *out, PUINT len)
{
    typedef BOOL (WINAPI *P)(LPCVOID, LPCSTR, LPVOID *, PUINT);
    HMODULE m = LoadLibraryA("VERSION.DLL"); P h = m ? (P)GetProcAddress(m, "VerQueryValueA") : NULL;
    char cp[260]; int i;
    if (!h) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
    if (!sub || !nt3x81()) return h(blk, sub, out, len);
    for (i = 0; i < 259 && sub[i]; i++) cp[i] = sub[i];
    cp[i] = 0;
    return h(blk, cp, out, len);
}

int rexsh_verq_override(const char *name)
{
    return nt3x81() && (!rexl_ncmp(name, "VerQueryValueW") || !rexl_ncmp(name, "VerQueryValueA"));
}
