/*
 * fonttest.c - guest probe: what the host's GDI says about font data
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   FONTTEST [FACE] [FILE.TTF [FACE-IN-FILE]]     writes FONTTEST.TXT to the current directory
 *
 * For the face (default Arial): GetFontData for the whole file (table 0),
 * for the collection tag 'ttcf', for 'head' and for a table that does not
 * exist - sizes asked with a NULL buffer and with a real one.  Programs
 * tell a single font from a collection by the answer to 'ttcf' (Firefox:
 * GDI_ERROR means "not a collection").  With FILE.TTF: AddFontResource of
 * the same file twice, and whether MultiByteToWideChar knows UTF-8.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

static FILE *out;
static void say(const char *fmt, ...)
{
    char b[400]; va_list a;
    va_start(a, fmt); vsprintf(b, fmt, a); va_end(a);
    fputs(b, stdout); if (out) fputs(b, out);
}

static void table(HDC dc, const char *name, DWORD tag)
{
    BYTE buf[64]; DWORD a, b; DWORD e1, e2;
    SetLastError(0); a = GetFontData(dc, tag, 0, NULL, 0); e1 = GetLastError();
    memset(buf, 0xEE, sizeof buf);
    SetLastError(0); b = GetFontData(dc, tag, 0, buf, 16); e2 = GetLastError();
    say("%-6s size query = %08lX (err %lu)   16 bytes = %08lX (err %lu)  data %02X %02X %02X %02X\n",
        name, a, e1, b, e2, buf[0], buf[1], buf[2], buf[3]);
}

int main(int argc, char **argv)
{
    const char *face = argc > 1 ? argv[1] : "Arial";
    HDC dc = GetDC(NULL); HFONT f; HGDIOBJ of; char got[64]; WCHAR w[4]; int r;
    out = fopen("FONTTEST.TXT", "w");
    say("GetVersion %08lX\n", GetVersion());
    f = CreateFontA(-16, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, 0, 0, face);
    of = SelectObject(dc, f);
    got[0] = 0; GetTextFaceA(dc, sizeof got, got);
    say("asked \"%s\", got \"%s\"\n", face, got);
    table(dc, "0", 0);
    table(dc, "ttcf", 0x66637474UL);
    table(dc, "head", 0x64616568UL);
    table(dc, "zzzz", 0x7A7A7A7AUL);
    SelectObject(dc, of); DeleteObject(f); ReleaseDC(NULL, dc);
    if (argc > 2) {
        int a = AddFontResourceA(argv[2]), b = AddFontResourceA(argv[2]);
        say("AddFontResource(\"%s\") = %d, again = %d\n", argv[2], a, b);
        say("RemoveFontResource = %d, again = %d\n", RemoveFontResourceA(argv[2]), RemoveFontResourceA(argv[2]));
        {   /* the same font from two different files, as a program loading one font twice from memory does */
            char ta[MAX_PATH], tb[MAX_PATH], dir[MAX_PATH]; int x, y; DWORD sz;
            GetTempPathA(sizeof dir, dir);
            wsprintfA(ta, "%sFTA.TTF", dir); wsprintfA(tb, "%sFTB.TTF", dir);
            say("temp dir \"%s\" copy A = %d, copy B = %d\n", dir, CopyFileA(argv[2], ta, FALSE), CopyFileA(argv[2], tb, FALSE));
            x = AddFontResourceA(ta); y = AddFontResourceA(tb);
            say("AddFontResource(copy A) = %d, AddFontResource(copy B) = %d (err %lu)\n", x, y, GetLastError());
            if (argc > 3) {
                HDC d2 = GetDC(NULL); HFONT f2 = CreateFontA(-16, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, 0, 0, argv[3]);
                HGDIOBJ o2 = SelectObject(d2, f2); char g2[64]; g2[0] = 0; GetTextFaceA(d2, sizeof g2, g2);
                sz = GetFontData(d2, 0, 0, NULL, 0);
                say("face \"%s\" -> \"%s\": whole-file size %08lX (file on disk: see below)\n", argv[3], g2, sz);
                table(d2, "0", 0); table(d2, "ttcf", 0x66637474UL);
                SelectObject(d2, o2); DeleteObject(f2); ReleaseDC(NULL, d2);
            }
            say("Remove A = %d, B = %d\n", RemoveFontResourceA(ta), RemoveFontResourceA(tb));
            DeleteFileA(ta); DeleteFileA(tb);
        }
    }
    SetLastError(0); r = MultiByteToWideChar(65001, 0, "\xC3\xA9", 2, w, 4);
    say("MultiByteToWideChar(CP_UTF8) = %d (err %lu) U+%04X\n", r, GetLastError(), r ? w[0] : 0);
    if (out) fclose(out);
    return 0;
}
