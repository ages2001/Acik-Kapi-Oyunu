/*
 * fsctst.c - RetroExtender test: the fonts EnumFontFamiliesEx tells, with
 * their scripts and code pages
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   FSCTST.EXE [face]     -> FSCTST.TXT beside the program
 */
#define WINVER 0x0400
#include <windows.h>
#include <stdio.h>
#include <string.h>

#ifndef DEFAULT_CHARSET
#define DEFAULT_CHARSET 1
#endif
typedef int (WINAPI *EFX)(HDC, LOGFONTW *, FARPROC, LPARAM, DWORD);
static FILE *g_o; static int g_n;

static int CALLBACK each(const BYTE *elf, const BYTE *ntm, DWORD type, LPARAM p)
{
    const LOGFONTW *lf = (const LOGFONTW *)elf; const WCHAR *script = (const WCHAR *)(elf + sizeof(LOGFONTW) + 192); const DWORD *sig = (const DWORD *)(ntm + sizeof(TEXTMETRICW) + 16);
    char a[64], b[64];
    (void)p; a[0] = b[0] = 0;
    WideCharToMultiByte(CP_ACP, 0, lf->lfFaceName, -1, a, sizeof a, NULL, NULL);
    WideCharToMultiByte(CP_ACP, 0, script, -1, b, sizeof b, NULL, NULL);
    fprintf(g_o, "%-28s type %lu charset %3d %-18s csb %08lX usb %08lX %08lX\n", a, type, lf->lfCharSet, b, sig[4], sig[0], sig[1]);
    g_n++;
    return 1;
}
int main(int argc, char **argv)
{
    HMODULE g = LoadLibraryA("GDI32.DLL"); EFX f = (EFX)GetProcAddress(g, "EnumFontFamiliesExW"); HDC dc = GetDC(NULL); LOGFONTW lf; HFONT h; HGDIOBJ o; char face[64]; DWORD t = GetTickCount();
    static const BYTE cs[] = { 0, 162, 204, 161 }; int i;
    g_o = fopen("FSCTST.TXT", "w"); if (!g_o) return 1;
    memset(&lf, 0, sizeof lf); lf.lfCharSet = DEFAULT_CHARSET;
    if (argc > 1) MultiByteToWideChar(CP_ACP, 0, argv[1], -1, lf.lfFaceName, 32);
    if (!f) { fprintf(g_o, "EnumFontFamiliesExW: not there\n"); fclose(g_o); return 1; }
    f(dc, &lf, (FARPROC)each, 0, 0);
    fprintf(g_o, "%d lines, %lu ms\n", g_n, GetTickCount() - t);
    for (i = 0; i < 4; i++) {                                   /* the font a program gets for a script */
        h = CreateFontA(-16, 0, 0, 0, 400, 0, 0, 0, cs[i], 0, 0, 0, 0, "Arial"); o = SelectObject(dc, h); face[0] = 0; GetTextFaceA(dc, 64, face);
        fprintf(g_o, "CreateFont Arial, charset %d: %s\n", cs[i], face); SelectObject(dc, o); DeleteObject(h);
    }
    fclose(g_o); ReleaseDC(NULL, dc);
    return 0;
}
