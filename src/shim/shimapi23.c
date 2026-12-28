/*
 * shimapi23.c - REXSHIM batch 23: SystemParametersInfo
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * SystemParametersInfo grew with every Windows version, and a query the
 * running system does not know simply fails.  Measured on NT 3.1
 * (src/test/spitest.c): everything after SPI_SETFASTTASKSWITCH (0x24) -
 * SPI_GETNONCLIENTMETRICS, SPI_GETWORKAREA, SPI_GETICONMETRICS, the wheel,
 * hover and menu timings, all of the 0x1000 / 0x2000 ranges - returns FALSE
 * with ERROR_INVALID_SPI_VALUE, and SPI_GETICONTITLELOGFONT called with a
 * size of 0 (as the ReactOS common controls call it) "succeeds" after
 * writing four bytes, which left the list view with a font of random width.
 *
 * rex_SystemParametersInfoA / W ask the system first.  When it fails a
 * query, the answer is given here from what the system does have:
 *   - the fonts of NONCLIENTMETRICS / ICONMETRICS: the system font (caption,
 *     menu) and the icon title font (small caption, status, message);
 *   - sizes from GetSystemMetrics, the work area = the screen (no task bar);
 *   - features the system does not have are reported as off (animations,
 *     font smoothing, accessibility options, hot tracking, ...), timings and
 *     counts get the documented defaults; keyboard cues are always shown.
 * A NONCLIENTMETRICS of the Windows Vista size is retried in the older size
 * (iPaddedBorderWidth = 0).  Settings ("SPI_SET...") the system does not know
 * fail as before.
 *
 * rexsh_spi_override() / rexh_spi() (rexhost.h) bind the two functions to
 * REXSHIM on systems that do not know SPI_GETCLIENTAREAANIMATION, i.e.
 * everything before Windows Vista.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#define REXSH_NO_SPI
#include "shimhost.h"

#define REXAPI

int WINAPI rex_GetSystemMetrics(int i);       /* shimapi19.c: also the indices newer than the host */

typedef struct {
    UINT cbSize; int iBorderWidth, iScrollWidth, iScrollHeight, iCaptionWidth, iCaptionHeight; LOGFONTA lfCaptionFont;
    int iSmCaptionWidth, iSmCaptionHeight; LOGFONTA lfSmCaptionFont; int iMenuWidth, iMenuHeight;
    LOGFONTA lfMenuFont, lfStatusFont, lfMessageFont; int iPaddedBorderWidth;
} RX_NCMA;
typedef struct {
    UINT cbSize; int iBorderWidth, iScrollWidth, iScrollHeight, iCaptionWidth, iCaptionHeight; LOGFONTW lfCaptionFont;
    int iSmCaptionWidth, iSmCaptionHeight; LOGFONTW lfSmCaptionFont; int iMenuWidth, iMenuHeight;
    LOGFONTW lfMenuFont, lfStatusFont, lfMessageFont; int iPaddedBorderWidth;
} RX_NCMW;
typedef struct { UINT cbSize; int iHorzSpacing, iVertSpacing, iTitleWrap; LOGFONTA lfFont; } RX_ICMA;
typedef struct { UINT cbSize; int iHorzSpacing, iVertSpacing, iTitleWrap; LOGFONTW lfFont; } RX_ICMW;

#define NCMA_OLD ((UINT)(sizeof(RX_NCMA) - sizeof(int)))
#define NCMW_OLD ((UINT)(sizeof(RX_NCMW) - sizeof(int)))

static BOOL host23(UINT a, UINT par, PVOID pv, UINT ini, int wide)
{
    return wide ? SystemParametersInfoW(a, par, pv, ini) : SystemParametersInfoA(a, par, pv, ini);
}

static void wfont23(LOGFONTW *w, const LOGFONTA *a)
{
    memcpy(w, a, (char *)a->lfFaceName - (char *)a);
    MultiByteToWideChar(CP_ACP, 0, a->lfFaceName, -1, w->lfFaceName, LF_FACESIZE);
    w->lfFaceName[LF_FACESIZE - 1] = 0;
}
/* the icon title font: the small proportional font of the user interface */
static void small23(LOGFONTA *lf)
{
    memset(lf, 0, sizeof *lf);
    if (!SystemParametersInfoA(SPI_GETICONTITLELOGFONT, sizeof *lf, lf, 0) || !lf->lfFaceName[0]) {
        memset(lf, 0, sizeof *lf);
        GetObjectA(GetStockObject(ANSI_VAR_FONT), sizeof *lf, lf);
    }
    if (!lf->lfWeight) lf->lfWeight = FW_NORMAL;       /* NT 3.1 leaves it at "any"; WPF takes 1 to 999 only */
}
/* the system font: captions and menus of a system without NONCLIENTMETRICS */
static void big23(LOGFONTA *lf)
{
    memset(lf, 0, sizeof *lf);
    GetObjectA(GetStockObject(SYSTEM_FONT), sizeof *lf, lf);
    if (!lf->lfWeight) lf->lfWeight = FW_NORMAL;
}
static int get23(UINT a, int def)
{
    int v = 0;
    return SystemParametersInfoA(a, 0, &v, 0) ? v : def;
}

int rexsh_work_get(RECT *r); int rexsh_work_set(const RECT *r);
/* the answer to a query the system failed; FALSE: not one of ours */
static BOOL answer23(UINT a, UINT par, PVOID pv, int wide)
{
    UINT cb;
    if (!pv) return FALSE;
    cb = *(UINT *)pv;
    switch (a) {
    case 0x0029: {                                       /* SPI_GETNONCLIENTMETRICS */
        RX_NCMA n; LOGFONTA big, sm;
        if (cb != (wide ? NCMW_OLD : NCMA_OLD) && cb != (wide ? sizeof(RX_NCMW) : sizeof(RX_NCMA))) return FALSE;
        big23(&big); small23(&sm);
        memset(&n, 0, sizeof n);
        n.iBorderWidth = get23(SPI_GETBORDER, 1);
        n.iScrollWidth = GetSystemMetrics(SM_CXVSCROLL); n.iScrollHeight = GetSystemMetrics(SM_CYHSCROLL);
        n.iCaptionWidth = GetSystemMetrics(SM_CXSIZE); n.iCaptionHeight = GetSystemMetrics(SM_CYSIZE);
        n.iSmCaptionWidth = rex_GetSystemMetrics(52); n.iSmCaptionHeight = rex_GetSystemMetrics(53);
        n.iMenuWidth = rex_GetSystemMetrics(54); n.iMenuHeight = rex_GetSystemMetrics(55);
        if (wide) {
            RX_NCMW *w = (RX_NCMW *)pv;
            w->iBorderWidth = n.iBorderWidth; w->iScrollWidth = n.iScrollWidth; w->iScrollHeight = n.iScrollHeight;
            w->iCaptionWidth = n.iCaptionWidth; w->iCaptionHeight = n.iCaptionHeight; wfont23(&w->lfCaptionFont, &big);
            w->iSmCaptionWidth = n.iSmCaptionWidth; w->iSmCaptionHeight = n.iSmCaptionHeight; wfont23(&w->lfSmCaptionFont, &sm);
            w->iMenuWidth = n.iMenuWidth; w->iMenuHeight = n.iMenuHeight; wfont23(&w->lfMenuFont, &big);
            wfont23(&w->lfStatusFont, &sm); wfont23(&w->lfMessageFont, &sm);
            if (cb == sizeof(RX_NCMW)) w->iPaddedBorderWidth = 0;
        } else {
            RX_NCMA *o = (RX_NCMA *)pv;
            n.cbSize = cb; n.lfCaptionFont = big; n.lfSmCaptionFont = sm; n.lfMenuFont = big; n.lfStatusFont = sm; n.lfMessageFont = sm;
            memcpy(o, &n, cb);
        }
        return TRUE; }
    case 0x002D: {                                       /* SPI_GETICONMETRICS */
        LOGFONTA sm; RX_ICMA *o = (RX_ICMA *)pv;
        if (cb != (wide ? sizeof(RX_ICMW) : sizeof(RX_ICMA))) return FALSE;
        small23(&sm);
        o->iHorzSpacing = get23(SPI_ICONHORIZONTALSPACING, GetSystemMetrics(SM_CXICONSPACING));
        o->iVertSpacing = get23(SPI_ICONVERTICALSPACING, GetSystemMetrics(SM_CYICONSPACING));
        o->iTitleWrap = get23(SPI_GETICONTITLEWRAP, 1);
        if (wide) wfont23(&((RX_ICMW *)pv)->lfFont, &sm); else o->lfFont = sm;
        return TRUE; }
    case 0x002B: {                                       /* SPI_GETMINIMIZEDMETRICS: icons, no title bars */
        int *m = (int *)pv;
        if (cb < 20) return FALSE;
        m[1] = GetSystemMetrics(SM_CXICONSPACING); m[2] = 0; m[3] = 0; m[4] = 0;
        return TRUE; }
    case 0x0030: {                                       /* SPI_GETWORKAREA */
        RECT *r = (RECT *)pv;
        r->left = 0; r->top = 0; r->right = GetSystemMetrics(SM_CXSCREEN); r->bottom = GetSystemMetrics(SM_CYSCREEN);
        rexsh_work_get(r);
        return TRUE; }
    case 0x002F: return rexsh_work_set((const RECT *)pv);           /* SPI_SETWORKAREA: a taskbar (shimapi445.c) */
    case 0x0048: if (cb < 8) return FALSE; ((int *)pv)[1] = 0; return TRUE;                 /* SPI_GETANIMATION */
    /* the accessibility options: none of them exists, every flag is clear */
    case 0x0032: if (cb < 24) return FALSE; memset((BYTE *)pv + 4, 0, 20); return TRUE;      /* FILTERKEYS */
    case 0x0034: if (cb < 8) return FALSE; memset((BYTE *)pv + 4, 0, 4); return TRUE;        /* TOGGLEKEYS */
    case 0x0036: if (cb < 28) return FALSE; memset((BYTE *)pv + 4, 0, 24); return TRUE;      /* MOUSEKEYS */
    case 0x003A: if (cb < 8) return FALSE; memset((BYTE *)pv + 4, 0, 4); return TRUE;        /* STICKYKEYS */
    case 0x003C: if (cb < 12) return FALSE; memset((BYTE *)pv + 4, 0, 8); return TRUE;       /* ACCESSTIMEOUT */
    case 0x0040: if (cb < 48) return FALSE; memset((BYTE *)pv + 4, 0, 44); return TRUE;      /* SOUNDSENTRY */
    case 0x0042: if (cb < 12) return FALSE; memset((BYTE *)pv + 4, 0, 8); return TRUE;       /* HIGHCONTRAST */
    case 0x0059: {                                       /* SPI_GETDEFAULTINPUTLANG */
        typedef HKL (WINAPI *P)(DWORD);
        P g = (P)GetProcAddress(GetModuleHandleA("USER32.DLL"), "GetKeyboardLayout");
        *(HKL *)pv = g ? g(0) : (HKL)(ULONG_PTR)MAKELONG(GetSystemDefaultLangID(), GetSystemDefaultLangID());
        return TRUE; }
    case 0x0073: {                                       /* SPI_GETDESKWALLPAPER */
        char v[MAX_PATH]; DWORD n = sizeof v, ty = 0; HKEY k;
        v[0] = 0;
        if (RegOpenKeyExA(HKEY_CURRENT_USER, "Control Panel\\Desktop", 0, KEY_READ, &k) == ERROR_SUCCESS) {
            if (RegQueryValueExA(k, "Wallpaper", NULL, &ty, (BYTE *)v, &n) != ERROR_SUCCESS || ty != REG_SZ) v[0] = 0;
            RegCloseKey(k);
        }
        v[MAX_PATH - 1] = 0;
        if (!lstrcmpiA(v, "(None)")) v[0] = 0;
        if (!par) return FALSE;
        if (wide) { if (!MultiByteToWideChar(CP_ACP, 0, v, -1, (WCHAR *)pv, (int)par)) ((WCHAR *)pv)[0] = 0; }
        else { UINT q; for (q = 0; q + 1 < par && v[q]; q++) ((char *)pv)[q] = v[q]; ((char *)pv)[q] = 0; }   /* NT 3.1 has no lstrcpyn */
        return TRUE; }
    }
    {
        /* one value: features the system lacks are off, timings and counts have their defaults */
        static const struct { WORD a; WORD v; } t[] = {
            { 0x0026, 0 },    /* GETDRAGFULLWINDOWS */        { 0x0038, 0 },    /* GETSHOWSOUNDS */
            { 0x0044, 0 },    /* GETKEYBOARDPREF */           { 0x0046, 0 },    /* GETSCREENREADER */
            { 0x004A, 0 },    /* GETFONTSMOOTHING */          { 0x004F, 0 },    /* GETLOWPOWERTIMEOUT */
            { 0x0050, 0 },    /* GETPOWEROFFTIMEOUT */        { 0x0053, 0 },    /* GETLOWPOWERACTIVE */
            { 0x0054, 0 },    /* GETPOWEROFFACTIVE */         { 0x005E, 0 },    /* GETMOUSETRAILS */
            { 0x005F, 0 },    /* GETSNAPTODEFBUTTON */        { 0x0062, 4 },    /* GETMOUSEHOVERWIDTH */
            { 0x0064, 4 },    /* GETMOUSEHOVERHEIGHT */       { 0x0066, 400 },  /* GETMOUSEHOVERTIME */
            { 0x0068, 3 },    /* GETWHEELSCROLLLINES */       { 0x006A, 400 },  /* GETMENUSHOWDELAY */
            { 0x006C, 3 },    /* GETWHEELSCROLLCHARS */       { 0x006E, 0 },    /* GETSHOWIMEUI */
            { 0x0070, 10 },   /* GETMOUSESPEED */             { 0x0072, 0 },    /* GETSCREENSAVERRUNNING */
            { 0x1000, 0 },    /* GETACTIVEWINDOWTRACKING */   { 0x1002, 0 },    /* GETMENUANIMATION */
            { 0x1004, 0 },    /* GETCOMBOBOXANIMATION */      { 0x1006, 0 },    /* GETLISTBOXSMOOTHSCROLLING */
            { 0x1008, 0 },    /* GETGRADIENTCAPTIONS */       { 0x100A, 1 },    /* GETKEYBOARDCUES: always shown */
            { 0x100C, 0 },    /* GETACTIVEWNDTRKZORDER */     { 0x100E, 0 },    /* GETHOTTRACKING */
            { 0x1012, 0 },    /* GETMENUFADE */               { 0x1014, 0 },    /* GETSELECTIONFADE */
            { 0x1016, 0 },    /* GETTOOLTIPANIMATION */       { 0x1018, 0 },    /* GETTOOLTIPFADE */
            { 0x101A, 0 },    /* GETCURSORSHADOW */           { 0x101C, 0 },    /* GETMOUSESONAR */
            { 0x101E, 0 },    /* GETMOUSECLICKLOCK */         { 0x1020, 0 },    /* GETMOUSEVANISH */
            { 0x1022, 0 },    /* GETFLATMENU */               { 0x1024, 0 },    /* GETDROPSHADOW */
            { 0x1026, 0 },    /* GETBLOCKSENDINPUTRESETS */   { 0x103E, 0 },    /* GETUIEFFECTS */
            { 0x1040, 0 },    /* GETDISABLEOVERLAPPEDCONTENT */ { 0x1042, 0 },  /* GETCLIENTAREAANIMATION */
            { 0x1048, 0 },    /* GETCLEARTYPE */              { 0x104A, 0 },    /* GETSPEECHRECOGNITION */
            { 0x2000, 0 },    /* GETFOREGROUNDLOCKTIMEOUT */  { 0x2002, 0 },    /* GETACTIVEWNDTRKTIMEOUT */
            { 0x2004, 3 },    /* GETFOREGROUNDFLASHCOUNT */   { 0x2006, 1 },    /* GETCARETWIDTH */
            { 0x2008, 1200 }, /* GETMOUSECLICKLOCKTIME */     { 0x200A, 1 },    /* GETFONTSMOOTHINGTYPE: standard */
            { 0x200C, 1400 }, /* GETFONTSMOOTHINGCONTRAST */  { 0x200E, 1 },    /* GETFOCUSBORDERWIDTH */
            { 0x2010, 1 },    /* GETFOCUSBORDERHEIGHT */      { 0x2012, 1 },    /* GETFONTSMOOTHINGORIENTATION */
            { 0x2016, 5 },    /* GETMESSAGEDURATION */
        };
        int i;
        for (i = 0; i < (int)(sizeof t / sizeof t[0]); i++)
            if (t[i].a == a) { *(DWORD *)pv = t[i].v; return TRUE; }
    }
    return FALSE;
}


/* ---- REX_UIFONT: a scalable face where the user-interface fonts are raster ----
 *
 * The menu, caption and message fonts of NT 3.x / 4.0 and Windows 95 / 98 are
 * raster fonts ("System", "MS Sans Serif").  Programs whose text engines
 * know outline fonts only (Gecko, Chromium, ...) cannot use them and fall
 * back to whatever their default is - Firefox drew its menus in a bold serif
 * face.  A profile can name a replacement, Env=REX_UIFONT=Arial: every font
 * in the answers to SPI_GETNONCLIENTMETRICS, SPI_GETICONMETRICS and
 * SPI_GETICONTITLELOGFONT whose face is not a TrueType / vector face then
 * carries that name instead; height, weight and the rest stay the system's.
 * Without the variable nothing is changed, and a system whose fonts are
 * scalable already (2000, XP: Tahoma) is never touched. */
static int CALLBACK enum23(const LOGFONTA *lf, const TEXTMETRICA *tm, DWORD type, LPARAM p)
{
    (void)lf; (void)tm;
    if (type & TRUETYPE_FONTTYPE) { *(int *)p = 1; return 0; }
    if (!(type & RASTER_FONTTYPE)) { *(int *)p = 1; return 0; }     /* a vector font */
    return 1;
}
/* is this face an outline font?  Asked of the font list itself: creating
 * the font would let the mapper answer with some other, scalable face. */
static int scalable23(const char *face)
{
    static char known[4][LF_FACESIZE]; static int res[4]; static int n;
    int i, r = 0; HDC dc;
    for (i = 0; i < n; i++) if (!lstrcmpiA(known[i], face)) return res[i];
    dc = GetDC(NULL);
    if (dc) { EnumFontFamiliesA(dc, face, (FONTENUMPROCA)enum23, (LPARAM)&r); ReleaseDC(NULL, dc); }
    if (n < 4) { lstrcpyA(known[n], face); res[n] = r; n++; }
    return r;
}
static void uiface23(void *lf, int wide)
{
    char want[LF_FACESIZE], face[LF_FACESIZE];
    if (!GetEnvironmentVariableA("REX_UIFONT", want, sizeof want) || !want[0]) return;
    if (wide) {
        LOGFONTW *w = (LOGFONTW *)lf;
        if (!WideCharToMultiByte(CP_ACP, 0, w->lfFaceName, -1, face, sizeof face, NULL, NULL)) return;
        face[LF_FACESIZE - 1] = 0;
        if (!face[0] || scalable23(face)) return;
        MultiByteToWideChar(CP_ACP, 0, want, -1, w->lfFaceName, LF_FACESIZE);
        w->lfFaceName[LF_FACESIZE - 1] = 0;
    } else {
        LOGFONTA *a = (LOGFONTA *)lf;
        memcpy(face, a->lfFaceName, LF_FACESIZE); face[LF_FACESIZE - 1] = 0;
        if (!face[0] || scalable23(face)) return;
        lstrcpyA(a->lfFaceName, want);
    }
}
static void uifont23(UINT a, PVOID pv, int wide)
{
    if (!pv) return;
    if (a == 0x0029) {
        if (wide) { RX_NCMW *w = (RX_NCMW *)pv; uiface23(&w->lfCaptionFont, 1); uiface23(&w->lfSmCaptionFont, 1); uiface23(&w->lfMenuFont, 1); uiface23(&w->lfStatusFont, 1); uiface23(&w->lfMessageFont, 1); }
        else { RX_NCMA *o = (RX_NCMA *)pv; uiface23(&o->lfCaptionFont, 0); uiface23(&o->lfSmCaptionFont, 0); uiface23(&o->lfMenuFont, 0); uiface23(&o->lfStatusFont, 0); uiface23(&o->lfMessageFont, 0); }
    } else if (a == 0x002D) {
        if (wide) uiface23(&((RX_ICMW *)pv)->lfFont, 1); else uiface23(&((RX_ICMA *)pv)->lfFont, 0);
    } else if (a == SPI_GETICONTITLELOGFONT) uiface23(pv, wide);
}

/* ---- NT 3.51: the NONCLIENTMETRICS fonts carry a point size, not a height ----
 *
 * NT 3.51 answers SPI_GETNONCLIENTMETRICS itself, with "MS Shell Dlg" fonts
 * whose lfHeight is +8 (+4 for the small caption) - measured with SPITEST.
 * The raster face has no strike that small, so the system draws its 8 point
 * strike (cell 13, ascent 11) whatever the number says.  A scalable face
 * given the same LOGFONT really is 8 pixels tall: with REX_UIFONT=Arial the
 * realised font has a 6 pixel ascent, and a program that sizes its text from
 * it (Gecko takes tmAscent of a font with a positive lfHeight) draws its whole
 * user interface that small.  On NT 3.x a font with a positive lfHeight is
 * therefore realised with the face the system named, and the height is
 * rewritten as the em height of the font the system really draws with
 * (-(tmHeight - tmInternalLeading), here -11): the same strike for the raster
 * face, the matching size for any face put in its place.  Runs before
 * REX_UIFONT replaces the face. */
static void height23(void *lf, int wide)
{
    LOGFONTA a; HDC dc; HFONT h, o; TEXTMETRICA tm; LONG *ph = (LONG *)lf;
    if (*ph <= 0) return;
    if (wide) {
        const LOGFONTW *w = (const LOGFONTW *)lf;
        memcpy(&a, w, (const char *)w->lfFaceName - (const char *)w);
        if (!WideCharToMultiByte(CP_ACP, 0, w->lfFaceName, -1, a.lfFaceName, LF_FACESIZE, NULL, NULL)) return;
        a.lfFaceName[LF_FACESIZE - 1] = 0;
    } else a = *(const LOGFONTA *)lf;
    dc = GetDC(NULL); if (!dc) return;
    h = CreateFontIndirectA(&a);
    if (h) {
        memset(&tm, 0, sizeof tm);
        o = (HFONT)SelectObject(dc, h);
        if (GetTextMetricsA(dc, &tm) && tm.tmHeight > tm.tmInternalLeading) *ph = -(tm.tmHeight - tm.tmInternalLeading);
        SelectObject(dc, o); DeleteObject(h);
    }
    ReleaseDC(NULL, dc);
}
static void heights23(UINT a, PVOID pv, int wide)
{
    DWORD v = GetVersion();
    if (!pv || (v & 0x80000000UL) || LOBYTE(LOWORD(v)) >= 4) return;      /* NT 3.x only */
    if (a == 0x0029) {
        if (wide) { RX_NCMW *w = (RX_NCMW *)pv; height23(&w->lfCaptionFont, 1); height23(&w->lfSmCaptionFont, 1); height23(&w->lfMenuFont, 1); height23(&w->lfStatusFont, 1); height23(&w->lfMessageFont, 1); }
        else { RX_NCMA *o = (RX_NCMA *)pv; height23(&o->lfCaptionFont, 0); height23(&o->lfSmCaptionFont, 0); height23(&o->lfMenuFont, 0); height23(&o->lfStatusFont, 0); height23(&o->lfMessageFont, 0); }
    } else if (a == 0x002D) {
        if (wide) height23(&((RX_ICMW *)pv)->lfFont, 1); else height23(&((RX_ICMA *)pv)->lfFont, 0);
    } else if (a == SPI_GETICONTITLELOGFONT) height23(pv, wide);
}

static BOOL spi23x(UINT a, UINT par, PVOID pv, UINT ini, int wide);
/* REX_FONTSMOOTH=1 (a package's Env): the program is told that font smoothing
 * is on.  Programs that rasterise their own text - through DirectWrite
 * (REXDW.DLL), as browsers do - follow this setting and draw aliased text
 * when it is off; NT 3.x and Windows 95 have no font smoothing to turn on,
 * so there such a program could never smooth its text.  GDI's own text
 * output is not changed by this. */
static int smooth23(void)
{
    static int on = -1; char v[8];
    if (on < 0) on = GetEnvironmentVariableA("REX_FONTSMOOTH", v, sizeof v) && v[0] == '1';
    return on;
}
static BOOL spi23(UINT a, UINT par, PVOID pv, UINT ini, int wide)
{
    BOOL r;
    if (a == 0x004A /* SPI_GETFONTSMOOTHING */ && pv && smooth23()) { *(BOOL *)pv = TRUE; return TRUE; }
    if (a == 0x200A /* SPI_GETFONTSMOOTHINGTYPE */ && pv && smooth23()) { *(UINT *)pv = 1; /* FE_FONTSMOOTHINGSTANDARD */ return TRUE; }
    r = spi23x(a, par, pv, ini, wide);
    if (r && (a == 0x0029 || a == 0x002D || a == SPI_GETICONTITLELOGFONT)) { heights23(a, pv, wide); uifont23(a, pv, wide); }
    return r;
}

static BOOL spi23x(UINT a, UINT par, PVOID pv, UINT ini, int wide)
{
    DWORD v = GetVersion(), e; BOOL r;
    /* NT 3.x copies only as many bytes of the icon title font as the caller names */
    if (a == SPI_GETICONTITLELOGFONT && pv && !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) < 4 &&
        par < (wide ? sizeof(LOGFONTW) : sizeof(LOGFONTA)))
        par = wide ? sizeof(LOGFONTW) : sizeof(LOGFONTA);
    r = host23(a, par, pv, ini, wide);
    if (r) return TRUE;
    e = GetLastError();
    if (a == 0x0029 && pv && *(UINT *)pv == (wide ? sizeof(RX_NCMW) : sizeof(RX_NCMA))) {
        /* the structure of Windows Vista on an older system */
        UINT old = wide ? NCMW_OLD : NCMA_OLD;
        *(UINT *)pv = old; r = host23(a, old, pv, ini, wide); *(UINT *)pv = old + sizeof(int);
        if (r) { *(int *)((BYTE *)pv + old) = 0; return TRUE; }
    }
    if (answer23(a, par, pv, wide)) return TRUE;
    SetLastError(e);
    return FALSE;
}

REXAPI BOOL WINAPI rex_SystemParametersInfoA(UINT a, UINT par, PVOID pv, UINT ini) { return spi23(a, par, pv, ini, 0); }
REXAPI BOOL WINAPI rex_SystemParametersInfoW(UINT a, UINT par, PVOID pv, UINT ini) { return spi23(a, par, pv, ini, 1); }

/* Must these replace the system's functions on this host?  (rexh_spi() in rexhost.h is the install-time twin.) */
int rexsh_spi_override(const char *name)
{
    static int old = -1;
    if (rexl_ncmp(name, "SystemParametersInfoA") && rexl_ncmp(name, "SystemParametersInfoW")) return 0;
    if (GetVersion() & 0x80000000UL) return rexl_ncmp(name, "SystemParametersInfoA") == 0;   /* 9x: the W twin is REXUNI's */
    if (old < 0) { BOOL b = FALSE; old = !SystemParametersInfoA(0x1042, 0, &b, 0); }
    return old;
}
