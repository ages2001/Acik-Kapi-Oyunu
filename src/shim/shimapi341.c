/*
 * shimapi341.c - RetroExtender shim, batch 341: the system's cursors of later Windows versions
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   user32   LoadCursorA LoadCursorW   (without a module: the hand, arrow with question mark, "not here",
 *            arrow with hourglass, four arrows)
 *
 * The hand came with Windows 98 and 2000, the others with 95 and NT 3.5/4.0.  A
 * program that asks for one the system does not have gets NULL, "the specified
 * resource name cannot be found"; WPF takes that for the end of the world (every
 * hyperlink's style names the hand: System.Windows.Markup.XamlParseException on
 * Windows NT 3.1), others go on with an invisible or a wrong pointer.  Here the
 * missing ones are made from their masks.  The masks are Wine's (Wine 11.0,
 * dlls/user32/resources/ocr_*.cur, 32 x 32 in black and white; LGPL 2.1 or later).
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#ifndef REXAPI
#define REXAPI
#endif

static const struct { WORD id; BYTE x, y; DWORD and_[32], xor_[32]; } g_c341[] = {
    { 32649, 7, 0,                                         /* a hand */
        { 0xFE7FFFFF, 0xFC3FFFFF, 0xFC3FFFFF, 0xFC3FFFFF, 0xFC3FFFFF, 0xFC0FFFFF, 0xFC01FFFF, 0x9C003FFF,
          0x04001FFF, 0x04000FFF, 0x80000FFF, 0x80000FFF, 0xC0000FFF, 0xC0000FFF, 0xE0000FFF, 0xE0000FFF,
          0xF0000FFF, 0xF8001FFF, 0xFC003FFF, 0xFC003FFF, 0xFE003FFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF,
          0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF },
        { 0x00000000, 0x00000000, 0x01800000, 0x01800000, 0x01800000, 0x01800000, 0x01800000, 0x01B00000,
          0x01B20000, 0x31FE4000, 0x31FFE000, 0x19FFE000, 0x1FFFE000, 0x0FFFE000, 0x0FFFE000, 0x07FFE000,
          0x03FFC000, 0x01FF8000, 0x01FF8000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
          0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000 } },
    { 32651, 0, 0,                                         /* arrow and question mark */
        { 0x3FFFFFFF, 0x1FFFFFFF, 0x0FFC0FFF, 0x07F807FF, 0x03F003FF, 0x01E001FF, 0x00E001FF, 0x006081FF,
          0x002181FF, 0x001F01FF, 0x000E03FF, 0x000407FF, 0x000007FF, 0x007C0FFF, 0x003E1FFF, 0x003C0FFF,
          0x181C0FFF, 0x381C0FFF, 0x7C1C0FFF, 0xFC1E1FFF, 0xFE3FFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF,
          0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF },
        { 0x00000000, 0x00000000, 0x40000000, 0x6001E000, 0x7003F000, 0x7807F800, 0x7C0E3C00, 0x7E0C3C00,
          0x7F003C00, 0x7F803800, 0x7FC07000, 0x7FE0F000, 0x7E01E000, 0x7700C000, 0x67000000, 0x4380C000,
          0x0381E000, 0x01C1E000, 0x01C0C000, 0x00800000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
          0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000 } },
    { 32648, 8, 8,                                         /* not here */
        { 0xF81FFFFF, 0xF007FFFF, 0xC003FFFF, 0xC001FFFF, 0x80C0FFFF, 0x0060FFFF, 0x0030FFFF, 0x00107FFF,
          0x08087FFF, 0x0C007FFF, 0x0600FFFF, 0x8700FFFF, 0x8180FFFF, 0xC001FFFF, 0xE003FFFF, 0xF007FFFF,
          0xFC3FFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF,
          0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF },
        { 0x00000000, 0x03E00000, 0x0FF80000, 0x1C1C0000, 0x3C0E0000, 0x3E060000, 0x67060000, 0x63830000,
          0x61C30000, 0x60E30000, 0x60760000, 0x303E0000, 0x381C0000, 0x1E380000, 0x0FF00000, 0x01C00000,
          0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
          0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000 } },
    { 32650, 0, 0,                                         /* arrow and hourglass */
        { 0x3FFFFFFF, 0x1FFFFFFF, 0x0FE003FF, 0x07E003FF, 0x03E003FF, 0x01F007FF, 0x00F007FF, 0x007007FF,
          0x003007FF, 0x00180FFF, 0x000C1FFF, 0x00063FFF, 0x00001FFF, 0x00780FFF, 0x003007FF, 0x003007FF,
          0x181007FF, 0x381007FF, 0x7C0003FF, 0xFC0003FF, 0xFE2003FF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF,
          0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF },
        { 0x00000000, 0x00000000, 0x40000000, 0x600FF800, 0x70000000, 0x7807F000, 0x7C07B000, 0x7E041000,
          0x7F043000, 0x7F826000, 0x7FC1C000, 0x7FE08000, 0x7E01C000, 0x7703E000, 0x6707F000, 0x43877000,
          0x03863000, 0x01C41000, 0x01C00000, 0x008FF800, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
          0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000 } },
    { 32646, 10, 10,                                         /* four arrows */
        { 0xFF9FFFFF, 0xFF0FFFFF, 0xFE07FFFF, 0xFC03FFFF, 0xF801FFFF, 0xF000FFFF, 0xE30C7FFF, 0xC30C3FFF,
          0x80001FFF, 0x00000FFF, 0x00000FFF, 0x80001FFF, 0xC30C3FFF, 0xE30C7FFF, 0xF000FFFF, 0xF801FFFF,
          0xFC03FFFF, 0xFE07FFFF, 0xFF0FFFFF, 0xFF9FFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF,
          0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF },
        { 0x00000000, 0x00000000, 0x00600000, 0x00F00000, 0x01F80000, 0x00600000, 0x00600000, 0x08610000,
          0x18618000, 0x3FFFC000, 0x3FFFC000, 0x18618000, 0x08610000, 0x00600000, 0x00600000, 0x01F80000,
          0x00F00000, 0x00600000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
          0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000 } },
};
#define N341 ((int)(sizeof g_c341 / sizeof g_c341[0]))
static HCURSOR g_h341[N341];

static HCURSOR own341(ULONG_PTR id)
{
    BYTE a[128], x[128]; int i, k; HCURSOR h;
    for (i = 0; i < N341 && g_c341[i].id != id; i++) ;
    if (i == N341) return NULL;
    if (g_h341[i]) return g_h341[i];
    for (k = 0; k < 128; k++) { a[k] = (BYTE)(g_c341[i].and_[k / 4] >> (24 - 8 * (k & 3))); x[k] = (BYTE)(g_c341[i].xor_[k / 4] >> (24 - 8 * (k & 3))); }
    h = CreateCursor(GetModuleHandleA(NULL), g_c341[i].x, g_c341[i].y, 32, 32, a, x);
    if (h && rexl_cas((long volatile *)&g_h341[i], (long)(LONG_PTR)h, 0) != 0) { DestroyCursor(h); h = g_h341[i]; }
    if (h) rexsh_trace("LoadCursor: a cursor this system does not have", "", (DWORD)id, 0);
    return h;
}
REXAPI HCURSOR WINAPI rex_LoadCursorA(HINSTANCE m, LPCSTR n)
{
    typedef HCURSOR (WINAPI *P)(HINSTANCE, LPCSTR); P f = (P)rexl_proc("USER32.DLL", "LoadCursorA"); HCURSOR h = f ? f(m, n) : NULL;
    if (!h && !m && (ULONG_PTR)n < 0x10000) h = own341((ULONG_PTR)n);
    return h;
}
REXAPI HCURSOR WINAPI rex_LoadCursorW(HINSTANCE m, LPCWSTR n)
{
    typedef HCURSOR (WINAPI *P)(HINSTANCE, LPCWSTR); P f = (P)rexl_proc("USER32.DLL", "LoadCursorW"); HCURSOR h = f ? f(m, n) : NULL;
    if (!h && !m && (ULONG_PTR)n < 0x10000) h = own341((ULONG_PTR)n);
    return h;
}
/* taken over at run time where the hand is missing (at install time: rexfix.h) */
int rexsh_cursor_override(const char *name)
{
    static int want;
    if (rexl_ncmp(name, "LoadCursorA") && rexl_ncmp(name, "LoadCursorW")) return 0;
    if (!want) { DWORD e = GetLastError(); typedef HCURSOR (WINAPI *P)(HINSTANCE, LPCSTR); P f = (P)rexl_proc("USER32.DLL", "LoadCursorA"); want = f && !f(NULL, (LPCSTR)(ULONG_PTR)32649) ? 1 : -1; SetLastError(e); }
    return want > 0;
}
