/* fc.c: does a font that is in use stay what it is when another program of RetroExtender ends (which takes its fonts out of the system's table)? */
#include <windows.h>
#include <stdio.h>
#include <string.h>
static void show(const char *w, HFONT f)
{
    HDC d = GetDC(NULL); char t[64]; TEXTMETRICA m; SIZE z; HGDIOBJ o = SelectObject(d, f);
    t[0] = 0; GetTextFaceA(d, 64, t); GetTextMetricsA(d, &m); GetTextExtentPointA(d, "Description", 11, &z);
    printf("%-34s select %s face \"%s\" height %ld weight %ld type %02x width %ld\n", w, o ? "ok" : "FAILED", t, m.tmHeight, m.tmWeight, m.tmPitchAndFamily, z.cx); SelectObject(d, o); ReleaseDC(NULL, d); fflush(stdout);
}
int main(int c, char **v)
{
    NONCLIENTMETRICSA n; HFONT f[6], g; int i, k; char a[80]; const char *nm[6] = { "message font", "Arial 13", "MS Sans Serif 13", "DejaVu Sans 14", "FreeSerif 15", "WenQuanYi Zen Hei 16" }; STARTUPINFOA si; PROCESS_INFORMATION pi; char cmd[300];
    if (c > 1 && !strcmp(v[1], "x")) return 0;
    memset(&n, 0, sizeof n); n.cbSize = sizeof n; SystemParametersInfoA(SPI_GETNONCLIENTMETRICS, sizeof n, &n, 0); printf("message font asked: \"%s\" %ld weight %ld\n", n.lfMessageFont.lfFaceName, n.lfMessageFont.lfHeight, n.lfMessageFont.lfWeight);
    f[0] = CreateFontIndirectA(&n.lfMessageFont); f[1] = CreateFontA(-13, 0, 0, 0, 400, 0, 0, 0, DEFAULT_CHARSET, 0, 0, 0, 0, "Arial"); f[2] = CreateFontA(-13, 0, 0, 0, 400, 0, 0, 0, DEFAULT_CHARSET, 0, 0, 0, 0, "MS Sans Serif");
    f[3] = CreateFontA(-14, 0, 0, 0, 400, 0, 0, 0, DEFAULT_CHARSET, 0, 0, 0, 0, "DejaVu Sans"); f[4] = CreateFontA(-15, 0, 0, 0, 400, 0, 0, 0, DEFAULT_CHARSET, 0, 0, 0, 0, "FreeSerif"); f[5] = CreateFontA(-16, 0, 0, 0, 400, 0, 0, 0, DEFAULT_CHARSET, 0, 0, 0, 0, "WenQuanYi Zen Hei");
    for (i = 0; i < 6; i++) { sprintf(a, "%s, first", nm[i]); show(a, f[i]); }
    for (c = 0; c < 2; c++) {
        memset(&si, 0, sizeof si); si.cb = sizeof si; sprintf(cmd, "\"%s\" x", v[0]);
        if (CreateProcessA(NULL, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) { WaitForSingleObject(pi.hProcess, INFINITE); Sleep(1500); } else printf("no second program: %lu\n", GetLastError());
        for (i = 0; i < 6; i++) { sprintf(a, "%s, another ended (%d)", nm[i], c + 1); show(a, f[i]); }
    }
    for (i = 0; i < 6; i++) for (k = 0; k < 40; k++) { HDC d = GetDC(NULL); HFONT h; LOGFONTA l; HGDIOBJ o; GetObjectA(f[i], sizeof l, &l); h = k ? (l.lfHeight = -10 - k, CreateFontIndirectA(&l)) : f[i]; o = SelectObject(d, h); if (!k) { printf("drawing with %s\n", nm[i]); fflush(stdout); } { WCHAR w[8]; int j; for (j = 0; j < 8; j++) w[j] = (WCHAR)(0x41 + k * 3 + j * 11); TextOutW(d, 10, 10 + i * 30, w, 8); } GdiFlush(); SelectObject(d, o); if (k) DeleteObject(h); ReleaseDC(NULL, d); }
    g = CreateFontIndirectA(&n.lfMessageFont); show("message font, made anew", g);
    return 0;
}
