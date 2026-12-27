/*
 * shimapi336.c - RetroExtender shim, batch 336: the scripts of a font
 *                (Windows NT 3.x)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * EnumFontFamiliesEx tells every font once per script it has: "Western",
 * "Turkish", "Greek" ...  NT 3.x has only EnumFontFamilies, which tells a font
 * once, in the system's own character set, without a name of the script.  A
 * font dialog's or WordPad's box "Script" stayed empty.
 *
 * What the font can write is looked up in the font itself: one letter that
 * each script needs (rexsh_font_has, shimapi18.c).  The answer is kept per
 * face.  A bitmap font has the one character set it says.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

int rexsh_font_has(HDC dc, WCHAR c);                                           /* shimapi18.c */

static const struct { BYTE cs; WCHAR a, b; DWORD csb; const char *name; } SCR336[] = {
    { 0,   0x0041, 0x00E9, 0x00000001UL, "Western" },
    { 238, 0x0158, 0x0171, 0x00000002UL, "Central European" },
    { 204, 0x0416, 0x044F, 0x00000004UL, "Cyrillic" },
    { 161, 0x03A9, 0x03CE, 0x00000008UL, "Greek" },
    { 162, 0x011E, 0x0131, 0x00000010UL, "Turkish" },
    { 177, 0x05D0, 0x05EA, 0x00000020UL, "Hebrew" },
    { 178, 0x0627, 0x064A, 0x00000040UL, "Arabic" },
    { 186, 0x0101, 0x0173, 0x00000080UL, "Baltic" },
    { 163, 0x01A0, 0x20AB, 0x00000100UL, "Vietnamese" },
    { 222, 0x0E01, 0x0E3F, 0x00010000UL, "Thai" },
    { 128, 0x3042, 0x30A2, 0x00020000UL, "Japanese" },
    { 134, 0x4E2A, 0x8FD9, 0x00040000UL, "CHINESE_GB2312" },
    { 129, 0xAC00, 0xD55C, 0x00080000UL, "Hangul" },
    { 136, 0x500B, 0x9019, 0x00100000UL, "CHINESE_BIG5" },
};
#define NS336 ((int)(sizeof SCR336 / sizeof SCR336[0]))
/* the Unicode ranges (fsUsb) by a letter of each */
static const struct { WCHAR c; BYTE bit; } USB336[] = {
    { 0x0041, 0 }, { 0x00E9, 1 }, { 0x0101, 2 }, { 0x0192, 3 }, { 0x03A9, 7 }, { 0x0416, 9 }, { 0x05D0, 11 }, { 0x0627, 13 }, { 0x0E01, 24 },
    { 0x1EA1, 29 }, { 0x2013, 31 }, { 0x20AC, 33 }, { 0x2122, 35 }, { 0x2190, 37 }, { 0x221E, 38 }, { 0x2500, 43 }, { 0x25A0, 45 },
    { 0x3042, 49 }, { 0x30A2, 50 }, { 0xAC00, 56 }, { 0x4E2A, 59 },
};

static CRITICAL_SECTION g_cs336; static LONG volatile g_csi336;
static struct { WCHAR face[LF_FACESIZE]; DWORD sig[6]; } g_f336[64]; static int g_n336;
static HDC g_dc336;

/* the signature of the TrueType font lf: usb[4], csb[2] */
static void sig336(const LOGFONTW *lf, DWORD *sig)
{
    HFONT f; HGDIOBJ o; int i;
    memset(sig, 0, 6 * sizeof(DWORD));
    rexl_cs_once((long *)&g_csi336, &g_cs336); EnterCriticalSection(&g_cs336);
    for (i = 0; i < g_n336; i++) if (!lstrcmpW(g_f336[i].face, lf->lfFaceName)) { memcpy(sig, g_f336[i].sig, sizeof g_f336[i].sig); LeaveCriticalSection(&g_cs336); return; }
    if (!g_dc336) g_dc336 = CreateCompatibleDC(NULL);
    f = CreateFontIndirectW(lf);
    if (g_dc336 && f) {
        o = SelectObject(g_dc336, f);
        for (i = 0; i < NS336; i++) if (rexsh_font_has(g_dc336, SCR336[i].a) && rexsh_font_has(g_dc336, SCR336[i].b)) sig[4] |= SCR336[i].csb;
        for (i = 0; i < (int)(sizeof USB336 / sizeof USB336[0]); i++) if (rexsh_font_has(g_dc336, USB336[i].c)) sig[USB336[i].bit >> 5] |= 1UL << (USB336[i].bit & 31);
        SelectObject(g_dc336, o);
        if (g_n336 < 64) { lstrcpyW(g_f336[g_n336].face, lf->lfFaceName); memcpy(g_f336[g_n336].sig, sig, 6 * sizeof(DWORD)); g_n336++; }
    }
    if (f) DeleteObject(f);
    LeaveCriticalSection(&g_cs336);
}

/* The scripts of a font EnumFontFamilies told, one after the other: *k is the
 * place to go on from (0 at first).  Gives 0 at the end; else the character
 * set, the script's name and the signature are filled in. */
int rexsh_font_script(const LOGFONTW *lf, int tt, int *k, BYTE *cs, const char **name, DWORD *sig)
{
    int i;
    if (tt && lf->lfCharSet != SYMBOL_CHARSET) {
        sig336(lf, sig);
        if (sig[4]) {
            for (i = *k; i < NS336; i++) if (sig[4] & SCR336[i].csb) { *k = i + 1; *cs = SCR336[i].cs; *name = SCR336[i].name; return 1; }
            return 0;
        }
    }
    if (*k) return 0;
    *k = 1; *cs = lf->lfCharSet; *name = "";
    memset(sig, 0, 6 * sizeof(DWORD));
    if (*cs == SYMBOL_CHARSET) { *name = "Symbol"; sig[4] = 0x80000000UL; return 1; }
    if (*cs == OEM_CHARSET) { *name = "OEM/DOS"; sig[4] = 0x40000000UL; return 1; }
    for (i = 0; i < NS336; i++) if (SCR336[i].cs == *cs) { *name = SCR336[i].name; sig[4] = SCR336[i].csb; }
    return 1;
}
