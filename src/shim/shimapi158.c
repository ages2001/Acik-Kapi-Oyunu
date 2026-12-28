/*
 * shimapi158.c - RetroExtender shim, batch 158: dialogs of Windows 95 on
 *                Windows NT 3.x - their units, and plain colours on displays
 *                of few colours; the later flags of SetWindowPos
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Dialog units.  NT 3.x makes the font of every dialog template bold and
 * derives the units from it: for "MS Sans Serif" 8 a unit is 7/4 of a pixel
 * wide.  Since Windows 95 the font is as the template says and the unit 6/4
 * (measured on NT 3.1: MapDialogRect answers 7 where Windows answers 6).  The
 * dialogs of today's programs came out a sixth too wide - Winamp's setup did
 * not fit on a screen of 640 pixels.  The dialogs REXSHIM relays (shimapi25.c)
 * and that show the font as asked get the units of that font: before the
 * program sees WM_INITDIALOG every control and the dialog itself are put where
 * Windows 95 puts them, and MapDialogRect answers with the same units.
 *
 * Plain colours.  On a display of 16 or 256 colours GDI makes a solid brush of
 * a colour the display does not have from dots of several colours, but the
 * background of text (SetBkColor) is the nearest single colour.  The light
 * greys that programs since Windows XP give their pages (235, 233, 231) became
 * a pattern of dots with plain boxes behind each label.  A solid brush whose
 * colour is close to one of the display's is made of that one (NT 3.x and 4.0:
 * SumatraPDF's page, Process Explorer's columns).
 *
 * Flags of SetWindowPos.  SWP_NOSENDCHANGING (400h), SWP_DEFERERASE (2000h) and
 * SWP_ASYNCWINDOWPOS (4000h) came later.  NT 3.1 takes flags up to 3FFh (its
 * WINSRV: test eax, 0FFFFFC00h, error 87) and with any other does nothing at
 * all: the window stays where it was and as large as it was.  Winamp's skins
 * pass SWP_DEFERERASE with every call - its main window kept the 275 x 116
 * pixels it was made with (measured with POSTEST).
 *
 * Toolbars.  A toolbar with CCS_NOPARENTALIGN keeps its place and its width;
 * only the height follows the buttons.  ReactOS's (and Wine 11's) gives itself
 * the width of the parent each time its size is set (measured on 98 with
 * TBWTEST: 492 for the 100 asked for; Microsoft's 4.72 does not take the
 * parent's).  Rufus' row of icons lay over START and CLOSE, invisible, and no
 * click reached them.
 */
#define REXAPI
#include <windows.h>
#include "rex.h"
#include "shimhost.h"
#include "../common/rexlegacy.h"

static int nt3x158(void) { DWORD v = GetVersion(); return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3; }
static int nt4_158(void) { DWORD v = GetVersion(); return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 4; }

/* ---- dialog units ---- */
int rexsh_dlg_units(HWND h, int *bx, int *by);                            /* shimapi25.c: the units of a relayed dialog; 0: the system's */
REXAPI BOOL WINAPI rex_MapDialogRect(HWND h, LPRECT r)
{
    int bx, by;
    if (!r || !nt3x158() || !rexsh_dlg_units(h, &bx, &by)) return MapDialogRect(h, r);
    r->left = MulDiv(r->left, bx, 4); r->right = MulDiv(r->right, bx, 4);
    r->top = MulDiv(r->top, by, 8); r->bottom = MulDiv(r->bottom, by, 8);
    return TRUE;
}
/* the units a font gives, as USER32 works them out */
void rexsh_font_units(HFONT f, int *bx, int *by)
{
    static const char abc[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
    HDC dc = GetDC(NULL); HGDIOBJ o = f ? SelectObject(dc, f) : NULL; TEXTMETRICA tm; SIZE s;
    s.cx = 0; tm.tmHeight = 0;
    GetTextMetricsA(dc, &tm); GetTextExtentPointA(dc, abc, 52, &s);
    *bx = (int)(s.cx / 26 + 1) / 2; *by = (int)tm.tmHeight;
    if (o) SelectObject(dc, o);
    ReleaseDC(NULL, dc);
}
/* Every control of the template and the dialog itself from the system's units
 * (sx, sy) to these (bx, by).  tmpl: the template it was made from; at
 * WM_INITDIALOG, before the program's procedure.
 * Some controls choose their place when they are made, and it has to stay
 * theirs: a picture takes the size of its image; an up-down control goes into
 * the field before it, which gets narrower (Winamp's number fields had it
 * beside them, over the text that follows): the field gets its whole width and
 * the control takes its place again; tool and status bars go to their edge. */
static const WORD *skip158(const WORD *p) { if (*p == 0xFFFF) return p + 2; while (*p) p++; return p + 1; }
#define AL158(p, b) ((const WORD *)((const BYTE *)(b) + ((((const BYTE *)(p) - (const BYTE *)(b)) + 3) & ~(SIZE_T)3)))
static int near158(LONG a, LONG b) { return a - b <= 1 && b - a <= 1; }
static HWND buddy158(HWND u)                                 /* the field an up-down control went into by itself; NULL: none */
{
    char cl[24];
    if (!GetClassNameA(u, cl, sizeof cl) || lstrcmpiA(cl, "msctls_updown32") || !(GetWindowLongA(u, GWL_STYLE) & 0x0C)) return NULL;       /* UDS_ALIGNRIGHT, UDS_ALIGNLEFT */
    return (HWND)SendMessageA(u, WM_USER + 106 /* UDM_GETBUDDY */, 0, 0);
}
void rexsh_dlg_place(HWND h, const void *tmpl, int sx, int sy, int bx, int by)
{
    const WORD *b = (const WORD *)tmpl, *p; const short *q; int ex = b[0] == 1 && b[1] == 0xFFFF, n, i, w, ht, nf = 0; DWORD style; HWND c, k, field[32]; RECT r; POINT o;
    if (ex) { style = *(const DWORD *)(b + 6); n = b[8]; q = (const short *)(b + 9); p = b + 13; }
    else { style = *(const DWORD *)b; n = b[4]; q = (const short *)(b + 5); p = b + 9; }
    p = skip158(p); p = skip158(p); p = skip158(p);
    if (style & DS_SETFONT) { p += ex ? 3 : 1; while (*p) p++; p++; }
    GetWindowRect(h, &r);
    w = r.right - r.left + MulDiv(q[2], bx, 4) - MulDiv(q[2], sx, 4); ht = r.bottom - r.top + MulDiv(q[3], by, 8) - MulDiv(q[3], sy, 8);
    o.x = o.y = 0;
    if (q[0] == (short)0x8000) { o.x = r.left; o.y = r.top; if ((GetWindowLongA(h, GWL_STYLE) & WS_CHILD) && GetParent(h)) ScreenToClient(GetParent(h), &o); }
    else {
        HWND own = GetWindow(h, GW_OWNER); int child = (GetWindowLongA(h, GWL_STYLE) & WS_CHILD) != 0, sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
        if (!child && own && !(style & DS_ABSALIGN)) ClientToScreen(own, &o);
        o.x += MulDiv(q[0], bx, 4); o.y += MulDiv(q[1], by, 8);
        if (!child) { if (o.x + w > sw) o.x = sw - w; if (o.y + ht > sh) o.y = sh - ht; if (o.x < 0) o.x = 0; if (o.y < 0) o.y = 0; }        /* on the screen, as USER32 does it */
    }
    SetWindowPos(h, NULL, o.x, o.y, w, ht, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOREDRAW);
    for (k = GetWindow(h, GW_CHILD); k && nf < 32; k = GetWindow(k, GW_HWNDNEXT)) if ((c = buddy158(k)) != NULL) field[nf++] = c;
    c = GetWindow(h, GW_CHILD);
    for (i = 0; i < n && i < 512 && c; i++) {
        WORD id; int x, y, cx, cy, box; char cl[24];
        p = AL158(p, b);
        q = (const short *)(ex ? p + 6 : p + 4); id = ex ? p[10] : p[8];
        p += ex ? 12 : 9;
        p = skip158(p); p = skip158(p); p += 1 + (*p + 1) / 2;
        for (k = c; k && (WORD)GetDlgCtrlID(k) != id; k = GetWindow(k, GW_HWNDNEXT)) ;        /* (a control may have made others beside itself) */
        if (!k) continue;
        x = MulDiv(q[0], bx, 4); y = MulDiv(q[1], by, 8); cx = MulDiv(q[2], bx, 4); cy = MulDiv(q[3], by, 8);
        if (!GetClassNameA(k, cl, sizeof cl)) cl[0] = 0;
        box = !lstrcmpiA(cl, "ComboBox") ? 2 : !lstrcmpiA(cl, "ListBox") ? 1 : 0;             /* (their height is a matter of their lines) */
        for (w = 0; w < nf && field[w] != k; w++) ;
        if (box == 2 && (GetWindowLongA(k, GWL_STYLE) & 3) != CBS_SIMPLE) {
            SetRect(&r, 0, 0, 0, 0); SendMessageA(k, 0x0152 /* CB_GETDROPPEDCONTROLRECT */, 0, (LPARAM)&r);
            if (r.bottom - r.top > cy) cy = r.bottom - r.top;
        }
        else if (!box && w == nf) {                          /* a place of its own? then not the template's */
            GetWindowRect(k, &r); o.x = r.left; o.y = r.top; ScreenToClient(h, &o);
            if (!near158(r.right - r.left, MulDiv(q[2], sx, 4))) cx = r.right - r.left;
            if (!near158(r.bottom - r.top, MulDiv(q[3], sy, 8))) cy = r.bottom - r.top;
            if (!near158(o.x, MulDiv(q[0], sx, 4))) x = o.x;
            if (!near158(o.y, MulDiv(q[1], sy, 8))) y = o.y;
        }
        SetWindowPos(k, NULL, x, y, cx, cy, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOREDRAW);
        c = GetWindow(k, GW_HWNDNEXT);
    }
    for (k = GetWindow(h, GW_CHILD); k; k = GetWindow(k, GW_HWNDNEXT)) {
        char cl[24]; DWORD st = GetWindowLongA(k, GWL_STYLE);
        if ((c = buddy158(k)) != NULL) { SendMessageA(k, WM_USER + 105 /* UDM_SETBUDDY */, (WPARAM)c, 0); continue; }
        if (!GetClassNameA(k, cl, sizeof cl) || (st & 0x0C)) continue;                        /* CCS_NORESIZE, CCS_NOPARENTALIGN */
        if (!lstrcmpiA(cl, "ToolbarWindow32")) SendMessageA(k, WM_USER + 33 /* TB_AUTOSIZE */, 0, 0);
        else if (!lstrcmpiA(cl, "msctls_statusbar32") || !lstrcmpiA(cl, "ReBarWindow32")) SendMessageA(k, WM_SIZE, 0, 0);
    }
}

/* ---- plain colours ---- */
COLORREF rexsh_plain_colour(COLORREF c)
{
    static const BYTE v[20][3] = { {0,0,0}, {128,0,0}, {0,128,0}, {128,128,0}, {0,0,128}, {128,0,128}, {0,128,128}, {192,192,192}, {128,128,128}, {255,0,0}, {0,255,0}, {255,255,0},
                                   {0,0,255}, {255,0,255}, {0,255,255}, {255,255,255}, {192,220,192}, {166,202,240}, {255,251,240}, {160,160,164} };
    static int bpp = -1; int i, best = -1, r = GetRValue(c), g = GetGValue(c), b = GetBValue(c), dr, dg, db; long d, bd = 0x7FFFFFFFL;
    if (c >> 24) return c;                                   /* PALETTEINDEX, PALETTERGB */
    if (bpp < 0) { HDC dc = GetDC(NULL); i = GetDeviceCaps(dc, BITSPIXEL) * GetDeviceCaps(dc, PLANES); ReleaseDC(NULL, dc); bpp = nt3x158() || nt4_158() ? i : 32; }
    if (bpp > 8 || bpp < 4) return c;
    for (i = 0; i < (bpp == 8 ? 20 : 16); i++) {
        dr = r - v[i][0]; dg = g - v[i][1]; db = b - v[i][2]; d = (long)dr * dr + (long)dg * dg + (long)db * db;
        if (d < bd) { bd = d; best = i; }
    }
    if (best < 0) return c;
    dr = r - v[best][0]; dg = g - v[best][1]; db = b - v[best][2];
    if (dr > 48 || dr < -48 || dg > 48 || dg < -48 || db > 48 || db < -48) return c;          /* too far: GDI's dots are closer to it */
    return RGB(v[best][0], v[best][1], v[best][2]);
}
void rexsh_brush_note(HBRUSH b, COLORREF c);                  /* shimapi17.c: the colour asked for, for pictures of more colours */
REXAPI HBRUSH WINAPI rex_CreateSolidBrush(COLORREF c) { COLORREF p = rexsh_plain_colour(c); HBRUSH b = CreateSolidBrush(p); if (p != c) rexsh_brush_note(b, c); return b; }

/* ---- the later flags of SetWindowPos ---- */
#define NOSEND158 0x0400u
#define ASYNC158 0x4000u
#define LATER158 (NOSEND158 | 0x2000u | ASYNC158)
void rexsh_quiet_pos(HWND h, int on);                                     /* shimapi80.c */
/* those this system refuses: asked once, with a window of no size */
static UINT refused158(void)
{
    static UINT m = ~0u; static const UINT f[3] = { NOSEND158, 0x2000u, ASYNC158 }; HWND h; UINT r = 0; int i; DWORD e;
    if (m != ~0u) return m;
    if (!nt3x158()) return m = 0;
    e = GetLastError(); h = CreateWindowA("STATIC", "", WS_POPUP, 0, 0, 0, 0, NULL, NULL, GetModuleHandleA(NULL), NULL);
    for (i = 0; i < 3; i++) if (!h || !SetWindowPos(h, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOREDRAW | f[i])) r |= f[i];
    if (h) DestroyWindow(h);
    SetLastError(e);
    return m = r;
}
static BOOL pos158(HWND h, HWND a, int x, int y, int cx, int cy, UINT f)
{
    BOOL r; UINT bad = f & refused158();
    if (bad & NOSEND158) rexsh_quiet_pos(h, 1);
    r = SetWindowPos(h, a, x, y, cx, cy, f & ~bad);
    if (bad & NOSEND158) { DWORD e = GetLastError(); rexsh_quiet_pos(h, 0); SetLastError(e); }
    return r;
}
/* SWP_ASYNCWINDOWPOS: who moves the window of another thread does not wait
 * for that thread.  One thread of our own does it, in the order asked for, and
 * ends when nothing is left to do. */
typedef struct POS158 { struct POS158 *next; HWND h, a; int x, y, cx, cy; UINT f; } POS158;
static POS158 *g_first158, *g_last158; static int g_on158; static CRITICAL_SECTION g_cs158; static LONG volatile g_ci158;
static DWORD WINAPI mover158(LPVOID u)
{
    POS158 *p; (void)u;
    for (;;) {
        EnterCriticalSection(&g_cs158);
        p = g_first158;
        if (p) { g_first158 = p->next; if (!g_first158) g_last158 = NULL; } else g_on158 = 0;
        LeaveCriticalSection(&g_cs158);
        if (!p) return 0;
        pos158(p->h, p->a, p->x, p->y, p->cx, p->cy, p->f);
        HeapFree(GetProcessHeap(), 0, p);
    }
}
static int later158(HWND h, HWND a, int x, int y, int cx, int cy, UINT f)
{
    POS158 *p = (POS158 *)HeapAlloc(GetProcessHeap(), 0, sizeof *p); HANDLE t; DWORD id; int ok = 1;
    if (!p) return 0;
    p->next = NULL; p->h = h; p->a = a; p->x = x; p->y = y; p->cx = cx; p->cy = cy; p->f = f;
    rexl_cs_once(&g_ci158, &g_cs158); EnterCriticalSection(&g_cs158);
    if (g_last158) g_last158->next = p; else g_first158 = p;
    g_last158 = p;
    if (!g_on158) {
        t = CreateThread(NULL, 0, mover158, NULL, 0, &id);
        if (t) { g_on158 = 1; CloseHandle(t); }
        else { g_first158 = g_last158 = NULL; ok = 0; }      /* (nobody works: this one was the only entry) */
    }
    LeaveCriticalSection(&g_cs158);
    if (!ok) HeapFree(GetProcessHeap(), 0, p);
    return ok;
}
int rexsh_ros_caller(const void *ra);                      /* shimapi17.c: a DLL of the ReactOS runtime */
static int toolwidth158(HWND h, int cx)                    /* TOOLBAR_AutoSize wants the parent's width: the width there is */
{
    char c[24]; RECT r, p; LONG st = GetWindowLongA(h, GWL_STYLE);
    if ((st & 0x0C /* CCS_NORESIZE | CCS_NOPARENTALIGN */) != 0x08 || !GetClassNameA(h, c, sizeof c) || lstrcmpiA(c, "ToolbarWindow32")) return cx;
    if (!GetWindowRect(h, &r) || !GetClientRect(GetParent(h), &p) || cx < p.right) return cx;
    return (int)(r.right - r.left);
}
static BOOL swp158(HWND h, HWND a, int x, int y, int cx, int cy, UINT f, void *from)
{
    if (f == (SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOMOVE) && !a && rexsh_ros_caller(from)) cx = toolwidth158(h, cx);
    if (!(f & LATER158) || !(f & refused158())) return SetWindowPos(h, a, x, y, cx, cy, f);
    if ((f & refused158() & ASYNC158) && IsWindow(h) && GetWindowThreadProcessId(h, NULL) != GetCurrentThreadId() && later158(h, a, x, y, cx, cy, f)) return TRUE;
    return pos158(h, a, x, y, cx, cy, f);
}
void rexsh_front_new(HWND h);                                                   /* shimapi345.c */
/* A 3D edge taken off or put on with SetWindowLong and SWP_FRAMECHANGED makes the client area larger or smaller, and since Windows
 * NT 4.0 / 95 the window gets WM_SIZE for it.  NT 3.x knows no such edges and sends nothing.  MFC takes WS_EX_CLIENTEDGE off every frame
 * it makes, before the frame is shown: WordPad notes its place at that WM_SIZE and puts its window there (seen on NT 3.1: as
 * small as a window can be). */
/* A child still in its WM_NCCREATE: NT 3.x has it among the parent's children already, NT 4.0 not until the message is answered (measured
 * with src/test/nccre.c on NT 3.51 and NT 4.0).  Its client area has no place yet: 0,0 of the screen, outside its window.
 * The WM_SIZE below must not come then: a parent would lay out a window that is not ready (UsbTray.exe of Inside Out Networks, on NT 3.51:
 * a splitter window takes the edge off its frame there and was given a size before it had rows and columns - access violation). */
static int unborn158(HWND h)
{
    HWND c; RECT w, r; POINT o;
    for (c = GetWindow(h, GW_CHILD); c; c = GetWindow(c, GW_HWNDNEXT)) {
        o.x = o.y = 0;
        if (GetWindowRect(c, &w) && GetClientRect(c, &r) && !r.right && !r.bottom && ClientToScreen(c, &o) && !o.x && !o.y && (w.left || w.top)) return 1;
    }
    return 0;
}
static void edge158(HWND h)
{
    RECT r; if (!RemovePropA(h, "RexEdgeSet") || IsIconic(h) || GetWindowThreadProcessId(h, NULL) != GetCurrentThreadId() || unborn158(h)) return;
    GetClientRect(h, &r); SendMessageA(h, WM_SIZE, IsZoomed(h) ? SIZE_MAXIMIZED : SIZE_RESTORED, MAKELPARAM(r.right, r.bottom));
}
void rexsh_firstbase(HWND h), rexsh_prebase(HWND h);                                                   /* shimapi368.c */
REXAPI BOOL WINAPI rex_SetWindowPos(HWND h, HWND a, int x, int y, int cx, int cy, UINT f)
{
    BOOL r;
    if (f & SWP_SHOWWINDOW) rexsh_prebase(h);
    r = swp158(h, a, x, y, cx, cy, f, ((void *const *)&h)[-1]);
    if (r && (f & (SWP_FRAMECHANGED | SWP_NOSIZE)) == (SWP_FRAMECHANGED | SWP_NOSIZE) && nt3x158() && GetPropA(h, "RexEdgeSet")) { DWORD e = GetLastError(); edge158(h); SetLastError(e); }
    if ((f & SWP_SHOWWINDOW) || (r && (f & SWP_FRAMECHANGED))) rexsh_firstbase(h);
    if (r && (f & (SWP_SHOWWINDOW | SWP_NOACTIVATE)) == SWP_SHOWWINDOW) { DWORD e = GetLastError(); rexsh_front_new(h); SetLastError(e); }
    return r;
}
/* (SWP_NOSENDCHANGING is left out here: the window hears of the move before,
 * as on every NT 3.1, when EndDeferWindowPos makes it) */
REXAPI HDWP WINAPI rex_DeferWindowPos(HDWP d, HWND h, HWND a, int x, int y, int cx, int cy, UINT f)
{
    return DeferWindowPos(d, h, a, x, y, cx, cy, f & LATER158 ? f & ~refused158() : f);
}

int rexsh_dlglook_override(const char *name)                /* (rexh_dlglook in rexhost.h) */
{
    if (GetVersion() & 0x80000000UL) return !rexl_ncmp(name, "SetWindowPos");
    if (nt4_158()) return !rexl_ncmp(name, "CreateSolidBrush") || !rexl_ncmp(name, "SetWindowPos");
    return nt3x158() && (!rexl_ncmp(name, "MapDialogRect") || !rexl_ncmp(name, "CreateSolidBrush") || !rexl_ncmp(name, "SetWindowPos") || !rexl_ncmp(name, "DeferWindowPos"));
}

/* ---- a toolbar that keeps the width it is given -------------------------------------------
 * CCS_NOPARENTALIGN without CCS_NORESIZE: common controls 6 leave the width as
 * it is set.  COMCTL32 before that makes such a toolbar wider with every call
 * (measured on Windows 2000 with TBWTEST: 100 points became 360, then 630, then
 * 900), and it lies over what stands beside it (Rufus: START could not be
 * clicked).  A program with the manifest for version 6 gets its toolbar with
 * CCS_NORESIZE where the system's control is the older one (REXCORE,
 * CreateWindowEx). */
int rexsh_cc6(void);                                            /* shimapi74.c */
REXAPI DWORD WINAPI rex_RexBarStyle(DWORD st)
{
    DWORD v = GetVersion();          /* (XP's version 6.0 does it as well: Rufus' START lay under the toolbar there too) */
    return (st & 0x0C) == 0x08 && ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) < 6) && !GetModuleHandleA("RXCOMCTL.DLL") && rexsh_cc6() ? st | 0x04 : st;
}
