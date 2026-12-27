/*
 * dlgid.c - RetroExtender probe: controls with the number -1 (IDC_STATIC)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * DLGID output-file
 *
 * A dialog from an extended template and one from a classic template, each
 * with two labels numbered -1 (FFFFh in the classic one) and a button 1:
 * what GetDlgCtrlID says, and which window GetDlgItem finds for -1 and FFFFh.
 * Later systems: an extended template's -1 is found with -1.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

static FILE *g_f; static WORD g_t[400];
static WORD *al(WORD *p) { return (WORD *)(((ULONG_PTR)p + 3) & ~(ULONG_PTR)3); }
static WORD *str(WORD *p, const char *s) { do *p++ = (WORD)(BYTE)*s; while (*s++); return p; }
static BOOL CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    HWND a, b, c, d; (void)w; (void)l;
    if (m != WM_INITDIALOG) return FALSE;
    a = GetWindow(h, GW_CHILD); b = a ? GetWindow(a, GW_HWNDNEXT) : NULL; c = b ? GetWindow(b, GW_HWNDNEXT) : NULL;
    fprintf(g_f, "  numbers: %ld (GWL_ID %ld), %ld, %ld\n", (long)GetDlgCtrlID(a), (long)GetWindowLongA(a, GWL_ID), (long)GetDlgCtrlID(b), (long)GetDlgCtrlID(c));
    d = GetDlgItem(h, -1); fprintf(g_f, "  GetDlgItem(-1): %s\n", !d ? "NONE" : d == a ? "the first label" : d == b ? "the second label" : "another window");
    d = GetDlgItem(h, 0xFFFF); fprintf(g_f, "  GetDlgItem(FFFFh): %s\n", !d ? "none" : d == a ? "the first label" : d == b ? "the second label" : "another window");
    SetLastError(0); d = GetDlgItem(h, 77); fprintf(g_f, "  GetDlgItem(77): %s, error %lu\n", d ? "A WINDOW" : "none", GetLastError());
    EndDialog(h, 5);
    return TRUE;
}
int main(int argc, char **argv)
{
    int ex, i; WORD *p; int r;
    if (argc < 2 || !(g_f = fopen(argv[1], "w"))) return 2;
    fprintf(g_f, "DLGID  host GetVersion=0x%08lx\n", (unsigned long)GetVersion());
    for (ex = 1; ex >= 0; ex--) {
        memset(g_t, 0, sizeof g_t); p = al(g_t);
        if (ex) { *p++ = 1; *p++ = 0xFFFF; p += 2; p += 2; }                            /* version, signature, help, extended style */
        *(DWORD *)p = WS_POPUP | WS_CAPTION | WS_VISIBLE; p += 2; if (!ex) p += 2;
        *p++ = 3; *p++ = 10; *p++ = 10; *p++ = 120; *p++ = 50; *p++ = 0; *p++ = 0; p = str(p, "DLGID");
        for (i = 0; i < 3; i++) {
            p = al(p);
            if (ex) p += 4;
            *(DWORD *)p = WS_CHILD | WS_VISIBLE; p += 2; if (!ex) p += 2;
            *p++ = 5; *p++ = (WORD)(5 + 14 * i); *p++ = 60; *p++ = 12;
            if (ex) { *(DWORD *)p = i == 2 ? 1 : 0xFFFFFFFFUL; p += 2; } else *p++ = i == 2 ? 1 : 0xFFFF;
            *p++ = 0xFFFF; *p++ = i == 2 ? 0x0080 : 0x0082; p = str(p, i == 2 ? "OK" : i ? "two" : "one"); *p++ = 0;
        }
        fprintf(g_f, "== %s template\n", ex ? "extended" : "classic"); fflush(g_f);
        r = DialogBoxIndirectParamA(GetModuleHandleA(NULL), (LPCDLGTEMPLATEA)al(g_t), NULL, (DLGPROC)proc, 0);
        fprintf(g_f, "  result %d%s\n", r, r == 5 ? "" : " (NO DIALOG)"); fflush(g_f);
    }
    fclose(g_f);
    return 0;
}
