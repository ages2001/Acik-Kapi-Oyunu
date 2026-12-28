/*
 * shimapi27.c - RetroExtender shim: world transforms on Windows 95 / 98 / ME
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * GDI32 of the DOS-based Windows versions exports SetWorldTransform,
 * GetWorldTransform and ModifyWorldTransform as "not implemented" stubs, and
 * SetGraphicsMode(GM_ADVANCED) fails.  A program that positions what it draws
 * with a world transform - Skia's GDI glyph rasteriser, which every text run
 * of Firefox goes through, moves each glyph into its bitmap that way - draws
 * at the wrong place: of a line of text only the descenders were left.
 *
 * On those hosts the three functions come here (rexh_9x_stub() in rexhost.h
 * sends an import of a stub to REXSHIM).  The transform is kept per DC and
 * carried out with what the 16-bit GDI does have:
 *
 *   translation and scaling   the window/viewport mapping (MM_ANISOTROPIC,
 *                             viewport origin), so every drawing call of the
 *                             DC follows it; the mapping the DC had before is
 *                             put back with the identity transform
 *   rotation and shear        cannot be expressed as a mapping.  The matrix is
 *                             kept and glyph-index text (ExtTextOutW with
 *                             ETO_GLYPH_INDEX, which REXUNI hands to
 *                             RexXformText) is drawn glyph by glyph from
 *                             GetGlyphOutline bitmaps made with that matrix.
 *                             Other drawing calls are not rotated.
 *
 * On NT the real functions are called and nothing else happens.
 *
 *   gdi32     SetWorldTransform GetWorldTransform ModifyWorldTransform
 *             SetGraphicsMode GetGraphicsMode (cairo gives up on a DC that
 *             has no GM_ADVANCED: Firefox 4 - 40 had no text at all, and all
 *             widths were 0.  The transforms work as described, so the mode is
 *             kept per DC.  Not done: Rectangle, Ellipse and the like include
 *             the right and bottom edge in this mode)
 *   (REXSHIM) RexXformText
 *
 * Further down: the REXFONTS folder (fonts a package brings) and fonts
 * loaded from memory (AddFontMemResourceEx).
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#define REXSH_NO_DEVPATH
#include "shimhost.h"

#ifndef REXAPI
#define REXAPI
#endif
#ifndef MWT_IDENTITY
#define MWT_IDENTITY      1
#define MWT_LEFTMULTIPLY  2
#define MWT_RIGHTMULTIPLY 3
#endif
#ifndef ETO_GLYPH_INDEX
#define ETO_GLYPH_INDEX 0x0010
#endif
#ifndef GGO_GLYPH_INDEX
#define GGO_GLYPH_INDEX 0x0080
#endif

#define XF_SLOTS 48
#define XF_UNIT  4096           /* window extent of the scaling mapping */

typedef struct {
    HDC   dc;
    XFORM x;                    /* the transform the program set */
    int   mapped;               /* 1: a mapping of ours is on the DC */
    int   mm;                   /* what the DC had before */
    POINT vo; SIZE we, ve;
    POINT avo; SIZE ave;        /* what we put there (to notice a recycled handle) */
} XF27;

static XF27 g_xf[XF_SLOTS];
static LONG g_xflock;

static void lock27(void)   { while (InterlockedExchange(&g_xflock, 1)) Sleep(0); }
static void unlock27(void) { InterlockedExchange(&g_xflock, 0); }

static int is9x27(void) { return (GetVersion() & 0x80000000UL) != 0; }

static FARPROC host27(const char *fn)
{
    HMODULE m = GetModuleHandleA("GDI32.DLL");
    return m ? GetProcAddress(m, fn) : NULL;
}

/* GetObjectType is not in NT 3.1's GDI32, so it is looked up (only 9x gets here) */
static int alive27(HDC dc)
{
    typedef DWORD (WINAPI *P)(HGDIOBJ);
    static P got;
    if (!got) got = (P)host27("GetObjectType");
    return got ? got((HGDIOBJ)dc) != 0 : 1;
}

static int ident27(const XFORM *x)
{
    return x->eM11 == 1.0f && x->eM12 == 0.0f && x->eM21 == 0.0f && x->eM22 == 1.0f &&
           x->eDx == 0.0f && x->eDy == 0.0f;
}
static int rot27(const XFORM *x) { return x->eM12 != 0.0f || x->eM21 != 0.0f; }

static int round27(float f) { return (int)(f < 0 ? f - 0.5f : f + 0.5f); }

static XF27 *find27(HDC dc, int make)
{
    int i; XF27 *freep = NULL;
    for (i = 0; i < XF_SLOTS; i++) {
        if (g_xf[i].dc == dc) return &g_xf[i];
        if (!g_xf[i].dc && !freep) freep = &g_xf[i];
    }
    if (!make) return NULL;
    if (!freep) {                                   /* table full: drop entries of DCs that are gone */
        for (i = 0; i < XF_SLOTS; i++)
            if (!alive27(g_xf[i].dc)) { g_xf[i].dc = NULL; if (!freep) freep = &g_xf[i]; }
        if (!freep) return NULL;
    }
    ZeroMemory(freep, sizeof *freep);
    freep->dc = dc;
    freep->x.eM11 = freep->x.eM22 = 1.0f;
    return freep;
}

/* is the mapping we put on this DC still there?  (a deleted DC's handle can
 * come back for a new DC, which then has nothing of ours) */
static int ours27(XF27 *e)
{
    POINT vo; SIZE ve;
    if (!e->mapped) return 0;
    if (!GetViewportOrgEx(e->dc, &vo) || !GetViewportExtEx(e->dc, &ve)) return 0;
    return vo.x == e->avo.x && vo.y == e->avo.y && ve.cx == e->ave.cx && ve.cy == e->ave.cy;
}

static void unmap27(XF27 *e)
{
    if (!ours27(e)) { e->mapped = 0; return; }
    SetMapMode(e->dc, e->mm);
    if (e->mm == MM_ISOTROPIC || e->mm == MM_ANISOTROPIC) {
        SetWindowExtEx(e->dc, e->we.cx, e->we.cy, NULL);
        SetViewportExtEx(e->dc, e->ve.cx, e->ve.cy, NULL);
    }
    SetViewportOrgEx(e->dc, e->vo.x, e->vo.y, NULL);
    e->mapped = 0;
}

static BOOL set27(HDC dc, const XFORM *x)
{
    XF27 *e; int scaled;
    if (!x || !alive27(dc)) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (x->eM11 * x->eM22 - x->eM12 * x->eM21 == 0.0f) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    lock27();
    e = find27(dc, 1);
    if (!e) { unlock27(); SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
    unmap27(e);
    e->x = *x;
    if (ident27(x)) { e->dc = NULL; unlock27(); return TRUE; }
    if (rot27(x)) { unlock27(); return TRUE; }      /* kept for RexXformText */
    e->mm = GetMapMode(dc);
    GetViewportOrgEx(dc, &e->vo);
    GetWindowExtEx(dc, &e->we);
    GetViewportExtEx(dc, &e->ve);
    scaled = x->eM11 != 1.0f || x->eM22 != 1.0f;
    if (scaled) {
        float sx = x->eM11, sy = x->eM22;
        if (e->mm != MM_TEXT && e->we.cx && e->we.cy) {         /* keep the mapping that was there */
            sx *= (float)e->ve.cx / (float)e->we.cx;
            sy *= (float)e->ve.cy / (float)e->we.cy;
        }
        SetMapMode(dc, MM_ANISOTROPIC);
        SetWindowExtEx(dc, XF_UNIT, XF_UNIT, NULL);
        SetViewportExtEx(dc, round27(sx * XF_UNIT), round27(sy * XF_UNIT), NULL);
    }
    SetViewportOrgEx(dc, e->vo.x + round27(x->eDx), e->vo.y + round27(x->eDy), NULL);
    GetViewportOrgEx(dc, &e->avo);
    GetViewportExtEx(dc, &e->ave);
    e->mapped = 1;
    unlock27();
    return TRUE;
}

static void get27(HDC dc, XFORM *out)
{
    XF27 *e;
    out->eM11 = out->eM22 = 1.0f; out->eM12 = out->eM21 = out->eDx = out->eDy = 0.0f;
    lock27();
    e = find27(dc, 0);
    if (e && (rot27(&e->x) || ours27(e))) *out = e->x;
    unlock27();
}

/* a then b */
static void mul27(const XFORM *a, const XFORM *b, XFORM *r)
{
    XFORM t;
    t.eM11 = a->eM11 * b->eM11 + a->eM12 * b->eM21;
    t.eM12 = a->eM11 * b->eM12 + a->eM12 * b->eM22;
    t.eM21 = a->eM21 * b->eM11 + a->eM22 * b->eM21;
    t.eM22 = a->eM21 * b->eM12 + a->eM22 * b->eM22;
    t.eDx  = a->eDx * b->eM11 + a->eDy * b->eM21 + b->eDx;
    t.eDy  = a->eDx * b->eM12 + a->eDy * b->eM22 + b->eDy;
    *r = t;
}

void rexsh_dc_changed(void);                             /* shimapi17.c: DIB sections on NT 3.1 look at the DC again */
REXAPI BOOL WINAPI rex_SetWorldTransform(HDC dc, const XFORM *x)
{
    typedef BOOL (WINAPI *P)(HDC, const XFORM *);
    P h = (P)host27("SetWorldTransform");
    if (!is9x27()) {
        if (h) { BOOL r = h(dc, x); rexsh_dc_changed(); return r; }
        SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE;
    }
    return set27(dc, x);
}

REXAPI BOOL WINAPI rex_GetWorldTransform(HDC dc, XFORM *x)
{
    typedef BOOL (WINAPI *P)(HDC, XFORM *);
    P h = (P)host27("GetWorldTransform");
    if (!is9x27()) {
        if (h) return h(dc, x);
        SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE;
    }
    if (!x || !alive27(dc)) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    get27(dc, x);
    return TRUE;
}

REXAPI BOOL WINAPI rex_ModifyWorldTransform(HDC dc, const XFORM *x, DWORD mode)
{
    typedef BOOL (WINAPI *P)(HDC, const XFORM *, DWORD);
    P h = (P)host27("ModifyWorldTransform");
    XFORM cur, n;
    if (!is9x27()) {
        if (h) { BOOL r = h(dc, x, mode); rexsh_dc_changed(); return r; }
        SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE;
    }
    if (mode == MWT_IDENTITY) {
        n.eM11 = n.eM22 = 1.0f; n.eM12 = n.eM21 = n.eDx = n.eDy = 0.0f;
        return set27(dc, &n);
    }
    if (!x || (mode != MWT_LEFTMULTIPLY && mode != MWT_RIGHTMULTIPLY)) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    get27(dc, &cur);
    if (mode == MWT_LEFTMULTIPLY) mul27(x, &cur, &n); else mul27(&cur, x, &n);
    return set27(dc, &n);
}

/* The mapping mode belongs to the DC and not to its world transform: Cairo sets a
 * transform (its fonts are 32 times as large) and MM_TEXT after it.  Here the
 * transform is a mapping, and MM_TEXT took it away: letters 32 times too large, none
 * of them inside the small bitmap their mask is made in (measured on 98 with
 * src/test/glymask.c; no text on transparent grounds in Pale Moon, its About box).
 * So the new mode goes below the transform.  1: done, *old is the answer. */
int rexsh_mapmode9x(HDC dc, int mode, int *old)
{
    XF27 *e; XFORM x; int r;
    if (!is9x27()) return 0;
    lock27(); e = find27(dc, 0);
    if (!e || !ours27(e)) { unlock27(); return 0; }
    x = e->x; r = e->mm; unmap27(e);
    if (!(SetMapMode)(dc, mode)) r = 0;
    unlock27();
    set27(dc, &x); *old = r; return 1;
}
REXAPI int WINAPI rex_GetMapMode(HDC dc)
{
    XF27 *e; int r = 0;
    if (is9x27()) { lock27(); e = find27(dc, 0); if (e && ours27(e)) r = e->mm; unlock27(); }
    return r ? r : (GetMapMode)(dc);
}

#define GM_SLOTS 256
static HDC g_adv27[GM_SLOTS];                            /* the DCs in GM_ADVANCED (none twice) */
REXAPI int WINAPI rex_GetGraphicsMode(HDC dc)
{
    typedef int (WINAPI *P)(HDC);
    P h = (P)host27("GetGraphicsMode"); int i, r;
    if (!is9x27()) return h ? h(dc) : 0;
    if (!alive27(dc)) { SetLastError(ERROR_INVALID_HANDLE); return 0; }
    lock27();
    for (i = 0; i < GM_SLOTS && g_adv27[i] != dc; i++) ;
    r = i < GM_SLOTS ? GM_ADVANCED : GM_COMPATIBLE;
    unlock27();
    return r;
}
REXAPI int WINAPI rex_SetGraphicsMode(HDC dc, int mode)
{
    typedef int (WINAPI *P)(HDC, int);
    P h = (P)host27("SetGraphicsMode"); int i, k = -1, at = -1; XFORM x;
    if (!is9x27()) return h ? h(dc, mode) : 0;
    if (!alive27(dc)) { SetLastError(ERROR_INVALID_HANDLE); return 0; }
    if (mode != GM_ADVANCED && mode != GM_COMPATIBLE) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    if (mode == GM_COMPATIBLE) { get27(dc, &x); if (!ident27(&x)) { SetLastError(ERROR_INVALID_PARAMETER); return 0; } }   /* (as on NT) */
    lock27();
    for (i = 0; i < GM_SLOTS; i++) { if (g_adv27[i] == dc) at = i; else if (!g_adv27[i] && k < 0) k = i; }
    if (at >= 0) { if (mode == GM_COMPATIBLE) g_adv27[at] = NULL; unlock27(); return GM_ADVANCED; }
    if (mode == GM_COMPATIBLE) { unlock27(); return GM_COMPATIBLE; }
    if (k < 0) for (i = 0; i < GM_SLOTS; i++) if (!alive27(g_adv27[i])) { g_adv27[i] = NULL; if (k < 0) k = i; }
    if (k >= 0) g_adv27[k] = dc;
    unlock27();
    if (k < 0) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return 0; }
    return GM_COMPATIBLE;
}

static FIXED fix27(float f)
{
    FIXED r; long v = (long)(f * 65536.0f);
    r.fract = (WORD)(v & 0xFFFF); r.value = (short)(v >> 16);
    return r;
}

/*
 * RexXformText - glyph-index text under a rotating / shearing transform.
 * Returns -1 when the DC has no such transform (the caller then draws as
 * usual), else the BOOL the text call returns.
 */
REXAPI int WINAPI RexXformText(HDC dc, int x, int y, UINT opt, const RECT *rc, const WORD *g, UINT n, const INT *dx)
{
    XF27 *e; XFORM f; MAT2 m; UINT i, al; TEXTMETRICA tm;
    float px, py; long devx = 0, devy = 0; int have_dev = 0;
    HBRUSH br, obr; COLORREF otc, obk;
    if (!is9x27() || !(opt & ETO_GLYPH_INDEX)) return -1;
    lock27();
    e = find27(dc, 0);
    if (!e || !rot27(&e->x)) { unlock27(); return -1; }
    f = e->x;
    unlock27();
    (void)rc;
    /* the outline matrix works on glyph space, y upwards */
    m.eM11 = fix27(f.eM11); m.eM12 = fix27(-f.eM12);
    m.eM21 = fix27(-f.eM21); m.eM22 = fix27(f.eM22);
    al = GetTextAlign(dc);
    px = (float)x; py = (float)y;
    if ((al & TA_BASELINE) != TA_BASELINE && GetTextMetricsA(dc, &tm))
        py += (al & TA_BOTTOM) ? -(float)tm.tmDescent : (float)tm.tmAscent;
    br = CreateSolidBrush(GetTextColor(dc));
    if (!br) return FALSE;
    obr = (HBRUSH)SelectObject(dc, br);
    otc = SetTextColor(dc, RGB(0, 0, 0));
    obk = SetBkColor(dc, RGB(255, 255, 255));
    for (i = 0; i < n; i++) {
        GLYPHMETRICS gm; DWORD cb; BYTE *buf;
        long ox, oy;
        if (dx || !have_dev) {
            devx = (long)round27(px * f.eM11 + py * f.eM21 + f.eDx);
            devy = (long)round27(px * f.eM12 + py * f.eM22 + f.eDy);
            have_dev = 1;
        }
        ox = devx; oy = devy;
        ZeroMemory(&gm, sizeof gm);
        cb = GetGlyphOutlineA(dc, g[i], GGO_GLYPH_INDEX | GGO_BITMAP, &gm, 0, NULL, &m);
        if (cb != GDI_ERROR && cb && gm.gmBlackBoxX && gm.gmBlackBoxY &&
            (buf = (BYTE *)HeapAlloc(GetProcessHeap(), 0, cb)) != NULL) {
            if (GetGlyphOutlineA(dc, g[i], GGO_GLYPH_INDEX | GGO_BITMAP, &gm, cb, buf, &m) != GDI_ERROR) {
                int w = (int)gm.gmBlackBoxX, hgt = (int)gm.gmBlackBoxY, r;
                int srow = ((w + 31) >> 5) << 2, drow = ((w + 15) >> 4) << 1;
                BYTE *wb = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (DWORD)drow * hgt);
                if (wb) {
                    HBITMAP bm; HDC mdc;
                    for (r = 0; r < hgt; r++) CopyMemory(wb + r * drow, buf + r * srow, (w + 7) >> 3);
                    bm = CreateBitmap(w, hgt, 1, 1, wb);
                    mdc = CreateCompatibleDC(dc);
                    if (bm && mdc) {
                        HGDIOBJ ob = SelectObject(mdc, bm);
                        /* glyph bits (1 -> white) take the brush, the rest keeps the destination */
                        BitBlt(dc, (int)ox + gm.gmptGlyphOrigin.x, (int)oy - gm.gmptGlyphOrigin.y, w, hgt,
                               mdc, 0, 0, 0x00E20746UL);
                        SelectObject(mdc, ob);
                    }
                    if (mdc) DeleteDC(mdc);
                    if (bm) DeleteObject(bm);
                    HeapFree(GetProcessHeap(), 0, wb);
                }
            }
            HeapFree(GetProcessHeap(), 0, buf);
        }
        if (dx) px += (float)dx[i];
        else { devx += gm.gmCellIncX; devy += gm.gmCellIncY; }
    }
    SetBkColor(dc, obk); SetTextColor(dc, otc);
    SelectObject(dc, obr); DeleteObject(br);
    return TRUE;
}

/* ------------------------------------------------------------------------
 * REXFONTS: fonts a package brings for hosts whose own fonts stop at Latin
 *
 * Windows NT 3.x / 4.0 and 95 / 98 / ME come with fonts for Western (some
 * also Greek, Cyrillic, ...) text.  A program that shows Unicode text - a
 * browser on today's web - finds no font for the rest and draws boxes.  A
 * package can carry TrueType fonts in a folder REXFONTS next to REXSHIM.DLL
 * (tools/mkpkg.py --fonts).  They are added to the session's font table
 * while a program of the package runs and taken out again when it ends
 * (AddFontResource counts, so two running programs do not disturb each
 * other).  Nothing is copied to the system and no setting is written.
 * Windows 2000, XP and 2003 have fonts for those scripts: there only the
 * stand-ins for Segoe UI (REXUI*.TTF) and its signs (REXSYM.TTF) and what the user put beside it (the
 * real SEG*.TTF) are added, for the program alone.  Later systems have it.
 */
static char g_fontdir[MAX_PATH];

/* the pack's Marlett (arrows, check marks and window buttons that programs
 * draw as text) only where Windows has none: NT 3.x */
static int sys_marlett27(void)
{
    static int have = -1; char d[MAX_PATH]; int i, n;
    static const char *const at[] = { "\\FONTS\\MARLETT.TTF", "\\SYSTEM\\MARLETT.TTF", "\\MARLETT.TTF" };
    if (have >= 0) return have;
    have = 0;
    for (i = 0; i < 3 && !have; i++) {
        n = (int)(i < 2 ? GetWindowsDirectoryA(d, MAX_PATH - 24) : GetSystemDirectoryA(d, MAX_PATH - 24));
        if (n <= 0 || n >= MAX_PATH - 24) continue;
        lstrcpyA(d + n, at[i]);
        if (GetFileAttributesA(d) != 0xFFFFFFFFUL) have = 1;
    }
    return have;
}

static int g_nt5f27;
static int ui27(const char *f)                               /* REXUI*.TTF, REXSYM.TTF, SEG*.TTF */
{
    char b[6]; int i;
    for (i = 0; i < 5 && f[i]; i++) b[i] = (char)(f[i] >= 'a' && f[i] <= 'z' ? f[i] - 32 : f[i]);
    b[i] = 0;
    return !lstrcmpA(b, "REXUI") || !lstrcmpA(b, "REXSY") || (b[0] == 'S' && b[1] == 'E' && b[2] == 'G');
}
static void fonts27(int add)
{
    typedef int (WINAPI *PX)(LPCSTR, DWORD, PVOID); PX x = g_nt5f27 ? (PX)host27(add ? "AddFontResourceExA" : "RemoveFontResourceExA") : NULL;
    WIN32_FIND_DATAA fd; HANDLE h; char pat[MAX_PATH + 16], f[MAX_PATH + 16];
    if (!g_fontdir[0]) return;
    lstrcpyA(pat, g_fontdir); lstrcatA(pat, "*.TTF");
    h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        if (lstrlenA(g_fontdir) + lstrlenA(fd.cFileName) >= MAX_PATH) continue;
        if (!lstrcmpiA(fd.cFileName, "MARLETT.TTF") && sys_marlett27()) continue;
        lstrcpyA(f, g_fontdir); lstrcatA(f, fd.cFileName);
        if (g_nt5f27) { if (x && ui27(fd.cFileName)) x(f, 0x10 /* FR_PRIVATE */, NULL); }
        else if (add) AddFontResourceA(f); else RemoveFontResourceA(f);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
}

void rexsh_fonts_attach(HINSTANCE self)
{
    DWORD v = GetVersion(); int n;
    if (!(v & 0x80000000UL) && LOBYTE(LOWORD(v)) >= 6) return;
    g_nt5f27 = !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 5;
    n = (int)GetModuleFileNameA((HMODULE)self, g_fontdir, MAX_PATH - 12);
    while (n > 0 && g_fontdir[n - 1] != '\\') n--;
    if (n <= 0) { g_fontdir[0] = 0; return; }
    lstrcpyA(g_fontdir + n, "REXFONTS\\");
    if (GetFileAttributesA(g_fontdir) == 0xFFFFFFFFUL) {
        /* none beside the program: the ones of RetroExtender's own folder,
         * for programs started through REXLDR (REX_LDR names it) */
        n = (int)GetEnvironmentVariableA("REX_LDR", g_fontdir, MAX_PATH - 12);
        if (n <= 0 || n >= MAX_PATH - 12) { g_fontdir[0] = 0; return; }
        while (n > 0 && g_fontdir[n - 1] != '\\') n--;
        if (n <= 0) { g_fontdir[0] = 0; return; }
        lstrcpyA(g_fontdir + n, "REXFONTS\\");
        if (GetFileAttributesA(g_fontdir) == 0xFFFFFFFFUL) { g_fontdir[0] = 0; return; }
    }
    fonts27(1);
}

void rexsh_memfonts_detach(void);
void rexsh_fonts_detach(void) { rexsh_memfonts_detach(); fonts27(0); }

/* ------------------------------------------------------------------------
 * Fonts from memory: AddFontMemResourceEx / RemoveFontMemResourceEx
 *
 * Windows 2000 loads a font from a memory block, visible to the calling
 * process only.  Browsers load every downloaded web font that way; with the
 * function missing, pages lost their own typefaces and - visibly - their
 * icon fonts (boxes where the symbols belong).
 *
 * Before 2000 a font can only come from a file and belongs to the session.
 * The block is written to a file in the temporary directory and added with
 * AddFontResource; RemoveFontMemResourceEx and the end of the process take
 * it out and delete the file.  Two things differ from the real function and
 * cannot be helped: the font can be seen by other programs while it is
 * loaded, and only TrueType outlines work - the GDI of these systems has no
 * rasteriser for PostScript-flavoured OpenType ("OTTO"), so such a block is
 * refused (the program then uses its fallback font, as it does on a system
 * that rejects the font).
 */
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);   /* shimapi25.c: REX_TRACE=file */
#define MF_MAX 96
typedef struct { int used; char path[MAX_PATH]; } MF27;
static MF27 g_mf[MF_MAX];

REXAPI HANDLE WINAPI rex_AddFontMemResourceEx(PVOID p, DWORD cb, PVOID r, DWORD *n)
{
    typedef HANDLE (WINAPI *P)(PVOID, DWORD, PVOID, DWORD *);
    P h = (P)host27("AddFontMemResourceEx");
    char dir[MAX_PATH], tmp[MAX_PATH]; HANDLE f; DWORD wr = 0; int i, cnt, L; const BYTE *d = (const BYTE *)p;
    if (h) return h(p, cb, r, n);
    if (n) *n = 0;
    if (!p || cb < 12 || r) { rexsh_trace("AddFontMemResourceEx", "refused: a = size, b = reserved", cb, (DWORD)(ULONG_PTR)r); SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    if (!((d[0] == 0 && d[1] == 1 && d[2] == 0 && d[3] == 0) || !memcmp(d, "true", 4))) {
        rexsh_trace("AddFontMemResourceEx", "not TrueType outlines: a = size, b = first four bytes", cb, *(const DWORD *)d);
        SetLastError(ERROR_INVALID_DATA); return NULL;          /* OTTO, ttcf, anything else */
    }
    /* a name of our own: GetTempFileName only looks for its .TMP name and
     * hands out the number of a font that is still loaded */
    if (!GetTempPathA(sizeof dir, dir) || lstrlenA(dir) > MAX_PATH - 16) return NULL;
    {   /* once: files a program left behind that ended without unloading its fonts
         * (a file whose font is still loaded cannot be deleted and stays) */
        static LONG swept;
        if (!InterlockedExchange(&swept, 1)) {
            WIN32_FIND_DATAA fd; HANDLE fh;
            wsprintfA(tmp, "%sRX??????.TTF", dir);
            fh = FindFirstFileA(tmp, &fd);
            if (fh != INVALID_HANDLE_VALUE) {
                do {
                    if (lstrlenA(fd.cFileName) == 12) { wsprintfA(tmp, "%s%s", dir, fd.cFileName); DeleteFileA(tmp); }
                } while (FindNextFileA(fh, &fd));
                FindClose(fh);
            }
        }
    }
    f = INVALID_HANDLE_VALUE;
    for (L = 0; L < 4096 && f == INVALID_HANDLE_VALUE; L++) {
        static LONG seq;
        InterlockedIncrement(&seq);       /* (its return value is only a sign on NT 3.1 and Windows 95) */
        wsprintfA(tmp, "%sRX%03lX%03lX.TTF", dir, GetCurrentProcessId() & 0xFFFUL, (DWORD)seq & 0xFFFUL);
        f = CreateFileA(tmp, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
        if (f == INVALID_HANDLE_VALUE && GetLastError() != ERROR_FILE_EXISTS && GetLastError() != ERROR_ALREADY_EXISTS &&
            GetLastError() != ERROR_SHARING_VIOLATION && GetLastError() != ERROR_ACCESS_DENIED) return NULL;
    }
    if (f == INVALID_HANDLE_VALUE) { rexsh_trace("AddFontMemResourceEx: no temporary file", dir, cb, 0); return NULL; }
    if (!WriteFile(f, p, cb, &wr, NULL) || wr != cb) { CloseHandle(f); DeleteFileA(tmp); return NULL; }
    CloseHandle(f);
    cnt = AddFontResourceA(tmp);
    rexsh_trace("AddFontMemResourceEx", tmp, cb, (DWORD)cnt);          /* a = size, b = fonts added */
    if (cnt <= 0) { DeleteFileA(tmp); SetLastError(ERROR_INVALID_DATA); return NULL; }
    lock27();
    for (i = 0; i < MF_MAX && g_mf[i].used; i++) ;
    if (i < MF_MAX) { g_mf[i].used = 1; lstrcpyA(g_mf[i].path, tmp); }
    unlock27();
    if (i == MF_MAX) { RemoveFontResourceA(tmp); DeleteFileA(tmp); SetLastError(ERROR_NOT_ENOUGH_MEMORY); return NULL; }
    if (n) *n = (DWORD)cnt;
    return (HANDLE)(ULONG_PTR)(0x52460000UL + (DWORD)i + 1);
}

static BOOL memfont_drop27(int i)
{
    char path[MAX_PATH];
    lock27();
    if (i < 0 || i >= MF_MAX || !g_mf[i].used) { unlock27(); return FALSE; }
    lstrcpyA(path, g_mf[i].path); g_mf[i].used = 0;
    unlock27();
    RemoveFontResourceA(path);
    DeleteFileA(path);
    return TRUE;
}

REXAPI BOOL WINAPI rex_RemoveFontMemResourceEx(HANDLE f)
{
    typedef BOOL (WINAPI *P)(HANDLE);
    P h = (P)host27("RemoveFontMemResourceEx");
    ULONG_PTR v = (ULONG_PTR)f;
    if (h) return h(f);
    if ((v & 0xFFFF0000UL) != 0x52460000UL || !memfont_drop27((int)(v & 0xFFFF) - 1)) {
        SetLastError(ERROR_INVALID_HANDLE); return FALSE;
    }
    return TRUE;
}

void rexsh_memfonts_detach(void)
{
    int i;
    for (i = 0; i < MF_MAX; i++) memfont_drop27(i);
}
