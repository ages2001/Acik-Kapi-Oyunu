/* spitest.c - which SystemParametersInfo queries does the host answer?
 *
 * by the Retro Driver Consortium (initial development: ages2001) (RetroExtender test)
 *
 * Calls every "get" action known up to Windows 7 through the host's USER32
 * (ANSI) with a zeroed buffer whose first field is the structure size where
 * the action wants one, and reports the result, the error code and how many
 * bytes of the buffer changed.  Writes SPITEST.TXT next to the program
 * (C:\REXT\SPITEST.TXT when that folder exists).
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

static const struct { UINT a; UINT par; UINT cb; const char *n; } g_t[] = {
    { 0x0001, 0, 0, "GETBEEP" }, { 0x0003, 0, 0, "GETMOUSE" }, { 0x0005, 0, 0, "GETBORDER" },
    { 0x000A, 0, 0, "GETKEYBOARDSPEED" }, { 0x000D, 0, 0, "ICONHORIZONTALSPACING(get)" },
    { 0x000E, 0, 0, "GETSCREENSAVETIMEOUT" }, { 0x0010, 0, 0, "GETSCREENSAVEACTIVE" },
    { 0x0012, 0, 0, "GETGRIDGRANULARITY" }, { 0x0016, 0, 0, "GETKEYBOARDDELAY" },
    { 0x0018, 0, 0, "ICONVERTICALSPACING(get)" }, { 0x0019, 0, 0, "GETICONTITLEWRAP" },
    { 0x001B, 0, 0, "GETMENUDROPALIGNMENT" }, { 0x001F, 0, 0, "GETICONTITLELOGFONT size 0" },
    { 0x001F, 60, 0, "GETICONTITLELOGFONT size 60" }, { 0x0023, 0, 0, "GETFASTTASKSWITCH" },
    { 0x0026, 0, 0, "GETDRAGFULLWINDOWS" }, { 0x0029, 340, 340, "GETNONCLIENTMETRICS" },
    { 0x002B, 20, 20, "GETMINIMIZEDMETRICS" }, { 0x002D, 76, 76, "GETICONMETRICS" },
    { 0x0030, 0, 0, "GETWORKAREA" }, { 0x0032, 24, 24, "GETFILTERKEYS" }, { 0x0034, 8, 8, "GETTOGGLEKEYS" },
    { 0x0036, 28, 28, "GETMOUSEKEYS" }, { 0x0038, 0, 0, "GETSHOWSOUNDS" }, { 0x003A, 8, 8, "GETSTICKYKEYS" },
    { 0x003C, 12, 12, "GETACCESSTIMEOUT" }, { 0x0040, 48, 48, "GETSOUNDSENTRY" }, { 0x0042, 12, 12, "GETHIGHCONTRAST" },
    { 0x0044, 0, 0, "GETKEYBOARDPREF" }, { 0x0046, 0, 0, "GETSCREENREADER" }, { 0x0048, 8, 8, "GETANIMATION" },
    { 0x004A, 0, 0, "GETFONTSMOOTHING" }, { 0x004F, 0, 0, "GETLOWPOWERTIMEOUT" }, { 0x0050, 0, 0, "GETPOWEROFFTIMEOUT" },
    { 0x0053, 0, 0, "GETLOWPOWERACTIVE" }, { 0x0054, 0, 0, "GETPOWEROFFACTIVE" }, { 0x0059, 0, 0, "GETDEFAULTINPUTLANG" },
    { 0x005C, 0, 0, "GETWINDOWSEXTENSION" }, { 0x005E, 0, 0, "GETMOUSETRAILS" }, { 0x005F, 0, 0, "GETSNAPTODEFBUTTON" },
    { 0x0062, 0, 0, "GETMOUSEHOVERWIDTH" }, { 0x0064, 0, 0, "GETMOUSEHOVERHEIGHT" }, { 0x0066, 0, 0, "GETMOUSEHOVERTIME" },
    { 0x0068, 0, 0, "GETWHEELSCROLLLINES" }, { 0x006A, 0, 0, "GETMENUSHOWDELAY" }, { 0x006C, 0, 0, "GETWHEELSCROLLCHARS" },
    { 0x006E, 0, 0, "GETSHOWIMEUI" }, { 0x0070, 0, 0, "GETMOUSESPEED" }, { 0x0072, 0, 0, "GETSCREENSAVERRUNNING" },
    { 0x0073, 260, 0, "GETDESKWALLPAPER" }, { 0x1000, 0, 0, "GETACTIVEWINDOWTRACKING" }, { 0x1002, 0, 0, "GETMENUANIMATION" },
    { 0x1004, 0, 0, "GETCOMBOBOXANIMATION" }, { 0x1006, 0, 0, "GETLISTBOXSMOOTHSCROLLING" },
    { 0x1008, 0, 0, "GETGRADIENTCAPTIONS" }, { 0x100A, 0, 0, "GETKEYBOARDCUES" }, { 0x100E, 0, 0, "GETHOTTRACKING" },
    { 0x1012, 0, 0, "GETMENUFADE" }, { 0x1016, 0, 0, "GETTOOLTIPANIMATION" }, { 0x101A, 0, 0, "GETCURSORSHADOW" },
    { 0x1022, 0, 0, "GETFLATMENU" }, { 0x1024, 0, 0, "GETDROPSHADOW" }, { 0x103E, 0, 0, "GETUIEFFECTS" },
    { 0x1042, 0, 0, "GETCLIENTAREAANIMATION" }, { 0x1048, 0, 0, "GETCLEARTYPE" },
    { 0x2000, 0, 0, "GETFOREGROUNDLOCKTIMEOUT" }, { 0x2004, 0, 0, "GETFOREGROUNDFLASHCOUNT" },
    { 0x2006, 0, 0, "GETCARETWIDTH" }, { 0x200A, 0, 0, "GETFONTSMOOTHINGTYPE" }, { 0x200C, 0, 0, "GETFONTSMOOTHINGCONTRAST" },
    { 0x200E, 0, 0, "GETFOCUSBORDERWIDTH" }, { 0x2010, 0, 0, "GETFOCUSBORDERHEIGHT" },
};

/* a font as asked for and as realised: what a program sizing its own text sees */
static void font_line(FILE *f, const char *what, const LOGFONTA *lf)
{
    HDC dc = GetDC(NULL); HFONT h = CreateFontIndirectA(lf), o; TEXTMETRICA tm; char face[LF_FACESIZE];
    memset(&tm, 0, sizeof tm); face[0] = 0;
    if (dc && h) { o = (HFONT)SelectObject(dc, h); GetTextMetricsA(dc, &tm); GetTextFaceA(dc, sizeof face, face); SelectObject(dc, o); }
    fprintf(f, "%-10s lfHeight=%ld weight=%ld face=%.32s -> realised %s height=%ld ascent=%ld intlead=%ld\r\n",
            what, lf->lfHeight, lf->lfWeight, lf->lfFaceName, face, tm.tmHeight, tm.tmAscent, tm.tmInternalLeading);
    if (h) DeleteObject(h);
    if (dc) ReleaseDC(NULL, dc);
}

int WINAPI WinMain(HINSTANCE hi, HINSTANCE hp, LPSTR cl, int sh)
{
    FILE *f; char path[MAX_PATH], *p; int i, j;
    typedef BOOL (WINAPI *P)(UINT, UINT, PVOID, UINT);
    P spi = (P)GetProcAddress(GetModuleHandleA("USER32.DLL"), "SystemParametersInfoA");
    (void)hi; (void)hp; (void)sh;
    if (cl && cl[0] == 's') {                 /* through REXSHIM.DLL in the program's folder */
        HMODULE m;
        GetModuleFileNameA(NULL, path, sizeof path); p = strrchr(path, '\\'); if (p) lstrcpyA(p + 1, "REXSHIM.DLL");
        m = LoadLibraryA(path); if (m) spi = (P)GetProcAddress(m, "SystemParametersInfoA");
    }
    f = fopen(cl && cl[0] == 's' ? "C:\\REXT\\SPISHIM.TXT" : "C:\\REXT\\SPITEST.TXT", "wb");
    if (!f) {
        GetModuleFileNameA(NULL, path, sizeof path); p = strrchr(path, '\\'); if (p) lstrcpyA(p + 1, "SPITEST.TXT");
        f = fopen(path, "wb"); if (!f) return 1;
    }
    fprintf(f, "GetVersion=%08lx  %s\r\n", GetVersion(), cl && cl[0] == 's' ? "through REXSHIM" : "host USER32");
    for (i = 0; i < (int)(sizeof g_t / sizeof g_t[0]); i++) {
        union { BYTE b[1024]; DWORD d[256]; } u; BOOL r; DWORD e; int ch = 0;
        memset(&u, 0, sizeof u); if (g_t[i].cb) u.d[0] = g_t[i].cb;
        SetLastError(0); r = spi(g_t[i].a, g_t[i].par, &u, 0); e = GetLastError();
        for (j = g_t[i].cb ? 4 : 0; j < 1024; j++) if (u.b[j]) ch++;
        fprintf(f, "%04x %-28s ret=%d err=%-5lu bytes=%-3d first=%08lx %08lx", g_t[i].a, g_t[i].n, r, e, ch, u.d[0], u.d[1]);
        if (g_t[i].a == 0x1F) fprintf(f, "  height=%ld width=%ld face=%.32s", (long)u.d[0], (long)u.d[1], (char *)u.b + 28);
        if (g_t[i].a == 0x29 && r) fprintf(f, "  caption=%.32s menu=%.32s message=%.32s", (char *)u.b + 24 + 28, (char *)u.b + 160 + 28, (char *)u.b + 280 + 28);
        fprintf(f, "\r\n"); fflush(f);
    }
    {
        LOGFONTA lf; HFONT sf = (HFONT)GetStockObject(SYSTEM_FONT);
        memset(&lf, 0, sizeof lf); GetObjectA(sf, sizeof lf, &lf);
        fprintf(f, "SYSTEM_FONT height=%ld weight=%ld face=%s\r\n", lf.lfHeight, lf.lfWeight, lf.lfFaceName);
        for (i = 10; i <= 17; i++) {
            HGDIOBJ o = GetStockObject(i); memset(&lf, 0, sizeof lf);
            if (o && GetObjectA(o, sizeof lf, &lf)) fprintf(f, "stock font %d height=%ld weight=%ld face=%s\r\n", i, lf.lfHeight, lf.lfWeight, lf.lfFaceName);
            else fprintf(f, "stock font %d: none\r\n", i);
        }
    }
    {
        union { BYTE b[1024]; DWORD d[256]; } u; LOGFONTA lf; HDC dc = GetDC(NULL);
        static const char *nm[5] = { "caption", "smcaption", "menu", "status", "message" };
        static const int off[5] = { 24, 92, 160, 220, 280 };
        fprintf(f, "LOGPIXELSY=%d  screen=%dx%d\r\n", dc ? GetDeviceCaps(dc, LOGPIXELSY) : 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
        if (dc) ReleaseDC(NULL, dc);
        memset(&u, 0, sizeof u);
        if (spi(0x1F, sizeof lf, &u, 0)) font_line(f, "icontitle", (LOGFONTA *)u.b);
        memset(&u, 0, sizeof u); u.d[0] = 340;
        if (spi(0x29, 340, &u, 0)) for (i = 0; i < 5; i++) font_line(f, nm[i], (LOGFONTA *)(u.b + off[i]));
    }
    fclose(f);
    return 0;
}
