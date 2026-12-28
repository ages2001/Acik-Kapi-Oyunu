/*
 * dlgunit.c - how large does a dialog of today's programs come out, and in which font?
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   DLGUNIT        Windows since 95 gives a dialog 1.5 pixels for each horizontal unit with an 8 point dialog font at 96 dpi
 *                  (6 x 13 a letter).  Templates old and extended, by their font: the client area and one button of 100 x 20 units,
 *                  MapDialogRect's answer, the font the dialog says it has.  Run it as it is and through REXLDR.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
static BOOL CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) { (void)h; (void)w; (void)l; return m == WM_INITDIALOG; }
static WORD *ws(WORD *p, const char *s) { do *p++ = (WORD)(BYTE)*s; while (*s++); return p; }
static int one(int ex, const char *font, DWORD style)
{
    static DWORD buf[256]; WORD *p = (WORD *)buf; HWND d, b; RECT c, r, u; HFONT f; LOGFONTA lf; int bad; char face[40]; HDC dc; HGDIOBJ o;
    memset(buf, 0, sizeof buf); style |= DS_SETFONT | WS_POPUP | WS_CAPTION | WS_SYSMENU;
    if (ex) { *p++ = 1; *p++ = 0xFFFF; p += 2; p += 2; *(DWORD *)p = style; p += 2; } else { *(DWORD *)p = style; p += 4; }
    *p++ = 1; *p++ = 0; *p++ = 0; *p++ = 400; *p++ = 200; *p++ = 0; *p++ = 0; p = ws(p, "units"); *p++ = 8;
    if (ex) { *p++ = 400; *p++ = 0x100; }
    p = ws(p, font); if (((ULONG)p) & 2) p++;
    if (ex) { p += 2; p += 2; *(DWORD *)p = WS_CHILD | WS_VISIBLE; p += 2; } else { *(DWORD *)p = WS_CHILD | WS_VISIBLE; p += 4; }
    *p++ = 100; *p++ = 50; *p++ = 100; *p++ = 20; *p++ = 77; if (ex) *p++ = 0; *p++ = 0xFFFF; *p++ = 0x80; p = ws(p, "Button"); *p++ = 0;
    d = CreateDialogIndirectParamA(GetModuleHandleA(NULL), (LPCDLGTEMPLATE)buf, NULL, (DLGPROC)proc, 0);
    if (!d) { printf("  %s %-14s not made (%lu)\n", ex ? "ex " : "old", font, GetLastError()); return 1; }
    GetClientRect(d, &c); b = GetDlgItem(d, 77); GetWindowRect(b, &r); SetRect(&u, 0, 0, 400, 800); MapDialogRect(d, &u);
    f = (HFONT)SendMessageA(d, WM_GETFONT, 0, 0); memset(&lf, 0, sizeof lf); if (f) GetObjectA(f, sizeof lf, &lf);
    dc = GetDC(d); o = SelectObject(dc, f ? (HGDIOBJ)f : GetStockObject(SYSTEM_FONT)); GetTextFaceA(dc, sizeof face, face); SelectObject(dc, o); ReleaseDC(d, dc);
    bad = c.right < 590 || c.right > 610;
    printf("  %s %-14s client %3ld x %3ld  button %3ld x %2ld  units %3ld/100 x %3ld/100  font \"%s\" %ld weight %ld = %s  %s\n", ex ? "ex " : "old", font, c.right, c.bottom, r.right - r.left, r.bottom - r.top,
        u.right, u.bottom, lf.lfFaceName, lf.lfHeight, lf.lfWeight, face, bad ? "WIDE" : "right");
    DestroyWindow(d); return bad;
}
int main(void)
{
    static const char *const f[] = { "MS Shell Dlg", "MS Shell Dlg 2", "MS Sans Serif", "Segoe UI", "Tahoma" }; int i, bad = 0; DWORD v = GetVersion();
    printf("Windows %d.%d\n", LOBYTE(LOWORD(v)), HIBYTE(LOWORD(v)));
    for (i = 0; i < 5; i++) { bad += one(0, f[i], 0); bad += one(1, f[i], 0); }
    bad += one(0, "MS Shell Dlg", WS_VISIBLE | 0x800 /* DS_CENTER */); 
    printf("%d wrong\n", bad); return bad;
}
