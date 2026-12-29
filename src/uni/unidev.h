/*
 * unidev.h - REXUNI: device-syntax paths ("\\?\C:\dir\file") on Windows 9x
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * NT programs prefix a path with "\\?\" to pass it to the system unparsed.
 * The DOS-based Windows versions do not know the prefix and look for a
 * server named "?".  Every wide string REXUNI converts for an ANSI call
 * goes through undev(), which removes the prefix where it can only be one:
 *
 *      \\?\X:\...               ->  X:\...
 *      \\?\UNC\server\share\..  ->  \\server\share\..
 *
 * Any other text is left as it is.
 */
#ifndef UNIDEV_H
#define UNIDEV_H

/* REX_TRACE=file together with REX_TRACE_FILES=1 in the environment: REXUNI
 * appends a line for every file function of its own that failed, with the
 * path(s) and the error (rexuni.c; a diagnostic aid, off without both). */
void rexu_ftrace(const char *fn, const char *p1, const char *p2);

#include "rexvol.h"
#include "rexsep.h"
REXVOL_MATCH(char, undev_volume)
static void undev(char *a)
{
    int n; char v;
    if (!a || a[0] != '\\' || a[1] != '\\' || a[2] != '?' || a[3] != '\\') return;
    n = lstrlenA(a);
    if ((v = undev_volume(a + 4)) != 0) {                /* a volume's name (REXSHIM's, rexvol.h): "X:\..." */
        if (!a[4 + REXVOL_LEN]) { a[2] = '.'; a[4] = v; a[5] = ':'; a[6] = 0; return; }      /* the volume itself */
        a[0] = v; a[1] = ':'; MoveMemory(a + 2, a + 4 + REXVOL_LEN, n - 4 - REXVOL_LEN + 1);
        return;
    }
    if (a[4] && a[5] == ':') { MoveMemory(a, a + 4, n - 4 + 1); return; }
    if ((a[4] == 'U' || a[4] == 'u') && (a[5] == 'N' || a[5] == 'n') && (a[6] == 'C' || a[6] == 'c') && a[7] == '\\')
        MoveMemory(a + 1, a + 7, n - 7 + 1);          /* keep one '\', the second is the one before "server" */
}

/* The few *W functions Windows 95 really implements (read from the export
 * tables of 95 RTM: ExtTextOutW, TextOutW, GetTextExtentPointW,
 * GetTextExtentPoint32W, GetCharWidthW in GDI32; MessageBoxW, MessageBoxExW,
 * wsprintfW in USER32) do full Unicode - and glyph indices, which a
 * conversion to ANSI destroys.  uni_real() returns the system's function
 * when it is not one of the "not implemented" stubs, else NULL. */
static FARPROC uni_real(const char *dll, const char *fn)
{
    HMODULE m = GetModuleHandleA(dll);
    FARPROC f = m ? GetProcAddress(m, fn) : NULL;
    const BYTE *c = (const BYTE *)f;
    if (!f) return NULL;
    if (c[0] == 0x33 && c[1] == 0xC0 && c[2] == 0xB1 && c[4] == 0xE9) return NULL;      /* xor eax,eax / mov cl,n / jmp */
    if (c[0] == 0x6A && c[1] == 0x78 && c[2] == 0xFF && c[3] == 0x15) return NULL;        /* push 120 / call [SetLastError] */
    return f;
}

#endif
