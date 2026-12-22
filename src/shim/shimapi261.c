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
 * are known not to understand planes, for programs made with Lazarus, for
 * programs linked with Visual C++ 2005 or later, and for a program whose
 * profile says Env=REX_DEEPCOLOR=1; REX_DEEPCOLOR=0 switches it off.  All
 * others get the display's own numbers, because a program that does
 * understand them has pictures made for 16 colours.
 *
 * Visual C++ 2005 (linker 8): Windows XP starts with 256 colours at least, and
 * what was made since then for 16 is made for the contrast colours of people
 * who see badly.  Office 2007 on NT 3.1's VGA display: no Office button, no
 * frames, black for white in the document, because its back buffer had the
 * first 16 colours of its palette of 256 and WHITENESS means the last of them
 * (seen); with the view it looks as it does everywhere.
 *
 * .NET programs are left out of that rule (their compilers call themselves
 * linker 8 and later, too): Windows Forms and WPF look at the depth of the
 * display and have their own way of drawing for few colours.
 *
 * Lazarus: its LCL makes a bitmap "of the display's depth" as a DIB section
 * whose colour table it leaves unset (custombitmap.inc,
 * CreateDefaultBitmapHandle: a header with room for one colour) and reads the
 * colour numbers back as shades of grey (win32proc.pp,
 * FillRawImageDescriptionColors).  Seen on NT 3.1: every small picture of
 * PeaZip black with white stripes.  It is the same on a Windows of today set
 * to 256 colours; the LCL is made for screens without a palette.
 *
 * REX's own OPENGL32.DLL and REXDX.DLL get the display's own numbers in such a
 * process, too: they bring a finished frame to the screen in its own layout
 * and mix its colours there (src/dx/dxscreen.c).  Minecraft's LWJGL loads
 * AWT.DLL; with the view OPENGL32 handed over 32-bit frames, and its title
 * screen had the nearest of 16 colours everywhere (seen on NT 3.1).
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#ifndef IMAGE_DIRECTORY_ENTRY_COM_DESCRIPTOR
#define IMAGE_DIRECTORY_ENTRY_COM_DESCRIPTOR 14
#endif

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
/* A program made with Lazarus: the class of its window layer, TWin32WidgetSet,
 * is named in its class tables (a Pascal string: the length comes first).
 * Free Pascal's linker and GNU's have version numbers below 5; the files of
 * Microsoft's are not searched. */
static int lazarus261(void)
{
    static const char name[] = "\017TWin32WidgetSet";
    const BYTE *b = (const BYTE *)GetModuleHandleA(NULL), *p, *e; const IMAGE_NT_HEADERS *n; const IMAGE_SECTION_HEADER *s; int i; unsigned k;
    if (!b || *(const WORD *)b != IMAGE_DOS_SIGNATURE) return 0;
    n = (const IMAGE_NT_HEADERS *)(b + ((const IMAGE_DOS_HEADER *)b)->e_lfanew);
    if (n->OptionalHeader.MajorLinkerVersion >= 5) return 0;
    s = (const IMAGE_SECTION_HEADER *)((const BYTE *)&n->OptionalHeader + n->FileHeader.SizeOfOptionalHeader);
    for (i = 0; i < n->FileHeader.NumberOfSections; i++, s++) {
        DWORD c = s->Misc.VirtualSize && s->Misc.VirtualSize < s->SizeOfRawData ? s->Misc.VirtualSize : s->SizeOfRawData;
        if (!(s->Characteristics & IMAGE_SCN_CNT_INITIALIZED_DATA) || !(s->Characteristics & IMAGE_SCN_MEM_READ) || c < sizeof name || c > 0x4000000UL ||
            s->VirtualAddress > n->OptionalHeader.SizeOfImage || c > n->OptionalHeader.SizeOfImage - s->VirtualAddress || !lstrcmpA((const char *)s->Name, ".rsrc")) continue;
        for (p = b + s->VirtualAddress, e = p + c - sizeof name; p < e; p++) {
            if (*p != 15 || p[1] != 'T' || p[2] != 'W') continue;
            for (k = 3; k < sizeof name - 1 && p[k] == (BYTE)name[k]; k++) ;
            if (k == sizeof name - 1) return 1;
        }
    }
    return 0;
}
/* linked with Visual C++ 2005 or later (GNU's and Delphi's linkers say 2, Open
 * Watcom's as well)?  REX's own programs are not. */
static int late261(void)
{
    const BYTE *b = (const BYTE *)GetModuleHandleA(NULL); const IMAGE_NT_HEADERS *n;
    if (!b || *(const WORD *)b != IMAGE_DOS_SIGNATURE) return 0;
    n = (const IMAGE_NT_HEADERS *)(b + ((const IMAGE_DOS_HEADER *)b)->e_lfanew);
    if (n->OptionalHeader.NumberOfRvaAndSizes > IMAGE_DIRECTORY_ENTRY_COM_DESCRIPTOR && n->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_COM_DESCRIPTOR].VirtualAddress) return 0;      /* .NET */
    return n->OptionalHeader.MajorLinkerVersion >= 8;
}
/* is this process shown a true-colour screen? */
int rexsh_deep_view(void)
{
    static int st = -1;                     /* 0 never, 1 yes, 2 not as long as none of the libraries is there */
    int i;
    if (st < 0) {
        char v[8]; DWORD n = GetEnvironmentVariableA("REX_DEEPCOLOR", v, sizeof v);
        st = !rexsh_few_colours() ? 0 : n && n < sizeof v ? v[0] == '1' : lazarus261() || late261() ? 1 : 2;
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
/* does the code at ra belong to one of REX's own libraries that know planes? */
int rexsh_knows_planes(const void *ra)
{
    static const char *const own[2] = { "OPENGL32.DLL", "REXDX.DLL" };
    int i;
    for (i = 0; i < 2; i++) {
        const BYTE *b = (const BYTE *)GetModuleHandleA(own[i]);
        if (b && (const BYTE *)ra >= b && (DWORD)((const BYTE *)ra - b) < ((const IMAGE_NT_HEADERS *)(b + ((const IMAGE_DOS_HEADER *)b)->e_lfanew))->OptionalHeader.SizeOfImage) return 1;
    }
    return 0;
}
int WINAPI rex_GetDeviceCaps(HDC dc, int i)
{
    const void *ra = ((void *const *)&dc)[-1];         /* the caller (stdcall: just below the first argument) */
    int r = GetDeviceCaps(dc, i);
    switch (i) {
    case BITSPIXEL: case PLANES: case NUMCOLORS: case SIZEPALETTE: case NUMRESERVED: case COLORRES: case RASTERCAPS: break;
    default: return r;
    }
    if (!rexsh_deep_view() || !rexsh_screen_dc(dc) || rexsh_knows_planes(ra)) return r;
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
