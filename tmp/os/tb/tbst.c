#include <windows.h>
#include <stdio.h>
static FILE *o;
static BOOL CALLBACK e(HWND h, LPARAM l)
{
    char c[64], t[64]; RECT r; int i, n;
    (void)l; GetClassName(h, c, 64); t[0]=0; GetWindowText(h, t, 64); GetWindowRect(h, &r);
    fprintf(o, "font %08lx ", SendMessage(h, WM_GETFONT, 0, 0)); fprintf(o, "%08lx %-20s '%s' style %08lx id %d  %ld,%ld %ldx%ld\n", (DWORD)h, c, t, GetWindowLong(h, GWL_STYLE), GetDlgCtrlID(h), r.left, r.top, r.right-r.left, r.bottom-r.top);
    if (!lstrcmpi(c, "ToolbarWindow32")) {
        n = (int)SendMessage(h, WM_USER+24, 0, 0); fprintf(o, "  buttons %d  tbstyle %lx image list %lx dis %lx\n", n, SendMessage(h, WM_USER+57, 0, 0), SendMessage(h, WM_USER+49, 0, 0), SendMessage(h, WM_USER+55, 0, 0));
        for (i = 490; i < 560; i++) { LONG s = SendMessage(h, WM_USER+18, i, 0); if (s != -1) fprintf(o, "  id %d state %lx bitmap %ld\n", i, s, SendMessage(h, WM_USER+44, i, 0)); }
    }
    if (!lstrcmpi(c, "msctls_trackbar32") || GetDlgCtrlID(h) == 0) fprintf(o, "  range %ld..%ld pos %ld ticks %ld\n", SendMessage(h, WM_USER+1, 0, 0), SendMessage(h, WM_USER+2, 0, 0), SendMessage(h, WM_USER, 0, 0), SendMessage(h, WM_USER+16, 0, 0));
    return TRUE;
}
int main(int ac, char **av)
{
    HWND w; o = fopen("TBST.TXT", "w"); w = FindWindow(NULL, ac > 1 ? av[1] : "Media Player");
    if (!w) fprintf(o, "no window\n"); else { e(w, 0); EnumChildWindows(w, e, 0); }
    fclose(o); return 0;
}
