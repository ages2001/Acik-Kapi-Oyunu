/*
 * shimapi261.c - RetroExtender shim, batch 261: a true-colour view of a
 *                display with fewer than 256 colours
 * by ages2001
 *
 * A VGA display of 16 colours is four planes of one bit: GetDeviceCaps
 * answers BITSPIXEL 1 and PLANES 4, and a bitmap compatible with it has the
 * same two numbers.  Programs of the last twenty-five years ask for BITSPIXEL
 * alone.  Java's AWT takes the 1 for the depth of the screen, chooses an
 * 8-bit surface for it, finds that the two do not belong together and then
 * drops every drawing call of a component (measured on NT 3.1 with Java 8:
 * AWT.DLL's GDIWindowSurfaceData marks the surface invalid, a Canvas stays
 * empty, Swing windows would, too).
 *
 * Nothing speaks against telling such a program that it draws on a screen of
 * 32 bits: GDI, and REXSHIM's dithering in front of it (shimapi17.c), turn
 * 32-bit pictures and any colour into what the display has.  In the view
 *
 *   GetDeviceCaps            BITSPIXEL 32, PLANES 1, no palette
 *   CreateCompatibleBitmap   a 32-bit picture (a DIB section, shimapi17.c),
 *                            so GetObject and GetDIBits answer 32 bits
 *   EnumDisplaySettings      32 bits, where REXSHIM answers it (shimapi14.c)
 *
 * It is on for a process that has loaded one of the libraries below, which
 * are known not to understand planes, and for a program whose profile says
 * Env=REX_DEEPCOLOR=1; REX_DEEPCOLOR=0 switches it off.  All others get the
 * display's own numbers, because a program that does understand them has
 * pictures made for 16 colours.
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

static const char *const g_noplanes[] = { "AWT.DLL" };         /* Java */

/* fewer than 256 colours? */
int rexsh_few_colours(void)
{
    static int few = -1;
    if (few < 0) {
        HDC dc = GetDC(NULL);
        if (!dc) return 0;
        few = GetDeviceCaps(dc, TECHNOLOGY) == DT_RASDISPLAY && GetDeviceCaps(dc, BITSPIXEL) * GetDeviceCaps(dc, PLANES) < 8;
        ReleaseDC(NULL, dc);
    }
    return few;
}
/* is this process shown a true-colour screen? */
int rexsh_deep_view(void)
{
    static int st = -1;                     /* 0 never, 1 yes, 2 not as long as none of the libraries is there */
    int i;
    if (st < 0) {
        char v[8]; DWORD n = GetEnvironmentVariableA("REX_DEEPCOLOR", v, sizeof v);
        st = !rexsh_few_colours() ? 0 : n && n < sizeof v ? v[0] == '1' : 2;
    }
    if (st == 2) for (i = 0; i < (int)(sizeof g_noplanes / sizeof g_noplanes[0]); i++) if (GetModuleHandleA(g_noplanes[i])) st = 1;
    return st == 1;
}
/* a DC of the screen or a memory DC (its caps are the screen's); a printer has its own */
int rexsh_screen_dc(HDC dc)
{
    DWORD t = GetObjectType(dc);
    return (t == OBJ_DC || t == OBJ_MEMDC) && GetDeviceCaps(dc, TECHNOLOGY) == DT_RASDISPLAY;
}
int WINAPI rex_GetDeviceCaps(HDC dc, int i)
{
    int r = GetDeviceCaps(dc, i);
    switch (i) {
    case BITSPIXEL: case PLANES: case NUMCOLORS: case SIZEPALETTE: case NUMRESERVED: case COLORRES: case RASTERCAPS: break;
    default: return r;
    }
    if (!rexsh_deep_view() || !rexsh_screen_dc(dc)) return r;
    switch (i) {
    case BITSPIXEL:  return 32;
    case PLANES:     return 1;
    case NUMCOLORS:  return -1;
    case COLORRES:   return 24;
    case RASTERCAPS: return r & ~RC_PALETTE;
    }
    return 0;                               /* no palette */
}
int rexsh_deep_override(const char *name) { return !rexl_ncmp(name, "GetDeviceCaps") && rexsh_few_colours(); }
