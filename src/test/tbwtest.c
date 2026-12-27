/* tbwtest.c - how wide is a toolbar with CCS_NOPARENTALIGN: the system's COMCTL32 beside another one
 * by the Retro Driver Consortium (initial development: ages2001)
 * TBWTEST file dll... : a parent of 500 pixels, a toolbar with three buttons, given 100 by 24 pixels */
#include <windows.h>
#include <commctrl.h>
#include <stdio.h>
#ifndef TB_GETMAXSIZE
#define TB_GETMAXSIZE (WM_USER + 83)
#endif
static int width(HWND w) { RECT r; GetWindowRect(w, &r); return (int)(r.right - r.left); }
static int height(HWND w) { RECT r; GetWindowRect(w, &r); return (int)(r.bottom - r.top); }
/* one self-sizing button with a 16 by 16 picture, asked for its size at once, as Rufus does before it places the bar */
static void one(FILE *f, HMODULE m)
{
    typedef HIMAGELIST (WINAPI *IC)(int, int, UINT, int, int); typedef BOOL (WINAPI *GI)(HIMAGELIST, int *, int *); typedef int (WINAPI *AI)(HIMAGELIST, int, HICON);
    IC ic = (IC)GetProcAddress(m, "ImageList_Create"); GI gi = (GI)GetProcAddress(m, "ImageList_GetIconSize"); AI ai = (AI)GetProcAddress(m, "ImageList_ReplaceIcon");
    HWND w, t = CreateWindowA("TBWP", "p", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, 500, 300, NULL, NULL, GetModuleHandleA(NULL), NULL); TBBUTTON b; SIZE sz; RECT r; HIMAGELIST h; int x = -1, y = -1, i; LRESULT q; DWORD d;
    if (!ic || !gi || !ai) { fprintf(f, "  no image lists\n"); return; }
    for (i = 0; i < 3; i++) {
        w = CreateWindowExA(0, "ToolbarWindow32", NULL, WS_CHILD | WS_TABSTOP | WS_VISIBLE | TBSTYLE_TRANSPARENT | CCS_NOPARENTALIGN | CCS_NODIVIDER | TBSTYLE_FLAT | 0x1000 /* TBSTYLE_LIST */ | TBSTYLE_TOOLTIPS, 0, 0, 0, 0, t, (HMENU)8, m, NULL);
        h = ic(16, 16, i == 0 ? ILC_COLOR32 | 0x20000 | 0x2000 : i == 1 ? ILC_COLOR32 : ILC_COLOR16 | ILC_MASK, 1, 0); q = ai(h, -1, LoadIconA(NULL, (LPCSTR)IDI_APPLICATION)); gi(h, &x, &y);
        fprintf(f, "  list %d: %08lx, picture %ld, %d x %d", i, (unsigned long)(ULONG_PTR)h, (long)q, x, y);
        SendMessageA(w, TB_SETIMAGELIST, 0, (LPARAM)h); SendMessageA(w, TB_BUTTONSTRUCTSIZE, sizeof(TBBUTTON), 0);
        memset(&b, 0, sizeof b); b.idCommand = 5; b.fsStyle = 0x10 /* BTNS_AUTOSIZE */; b.fsState = TBSTATE_ENABLED; SendMessageA(w, TB_ADDBUTTONSA, 1, (LPARAM)&b);
        sz.cx = 6; sz.cy = 13; q = SendMessageA(w, WM_USER + 99, 0, (LPARAM)&sz); d = (DWORD)SendMessageA(w, WM_USER + 86, 0, 0);
        fprintf(f, "; ideal %ld (answer %ld), padding %d x %d", (long)sz.cx, (long)q, (int)LOWORD(d), (int)HIWORD(d)); d = (DWORD)SendMessageA(w, TB_GETBUTTONSIZE, 0, 0); memset(&r, 0, sizeof r); SendMessageA(w, TB_GETITEMRECT, 0, (LPARAM)&r);
        fprintf(f, ", button %d x %d, item %ld..%ld, version %ld\n", (int)LOWORD(d), (int)HIWORD(d), (long)r.left, (long)r.right, (long)SendMessageA(w, 0x2008 /* CCM_GETVERSION */, 0, 0));
        DestroyWindow(w);
    }
    DestroyWindow(t);
}
int main(int c, char **v)
{
    static const struct { const char *n; DWORD s; } ST[] = { { "NOPARENTALIGN|NODIVIDER (Rufus)", CCS_NOPARENTALIGN | CCS_NODIVIDER | 1 }, { "NOPARENTALIGN|TOP", CCS_NOPARENTALIGN | CCS_TOP }, { "NOPARENTALIGN|BOTTOM", CCS_NOPARENTALIGN | CCS_BOTTOM }, { "NOPARENTALIGN|NORESIZE", CCS_NOPARENTALIGN | CCS_NORESIZE },
        { "NORESIZE", CCS_NORESIZE }, { "TOP", CCS_TOP }, { "none", 0 } };
    FILE *f = fopen(v[1], "w"); int d, i, k; WNDCLASSA wc; if (!f) return 1;
    memset(&wc, 0, sizeof wc); wc.lpfnWndProc = DefWindowProcA; wc.hInstance = GetModuleHandleA(NULL); wc.lpszClassName = "TBWP"; RegisterClassA(&wc);
    for (d = 2; d < c; d++) {
        HMODULE m = LoadLibraryA(v[d]); void (WINAPI *ic)(void) = m ? (void (WINAPI *)(void))GetProcAddress(m, "InitCommonControls") : NULL; char p[MAX_PATH]; p[0] = 0; if (m) GetModuleFileNameA(m, p, sizeof p);
        fprintf(f, "== %s: %s\n", v[d], m ? p : "not loaded"); if (!m) continue; if (ic) ic();
        one(f, m);
        for (i = 0; i < 7; i++) {
            TBBUTTON b[3]; SIZE sz; HWND w, t = CreateWindowA("TBWP", "p", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, 500, 300, NULL, NULL, GetModuleHandleA(NULL), NULL); RECT pr; GetClientRect(t, &pr);
            w = CreateWindowExA(0, "ToolbarWindow32", NULL, WS_CHILD | WS_VISIBLE | TBSTYLE_FLAT | ST[i].s, 0, 0, 0, 0, t, (HMENU)7, m, NULL);
            if (!w) { fprintf(f, "  no toolbar, error %lu\n", GetLastError()); DestroyWindow(t); continue; }
            memset(b, 0, sizeof b); for (k = 0; k < 3; k++) { b[k].idCommand = k + 1; b[k].fsState = TBSTATE_ENABLED; b[k].iBitmap = k; }
            SendMessageA(w, TB_BUTTONSTRUCTSIZE, sizeof(TBBUTTON), 0); SendMessageA(w, TB_SETBITMAPSIZE, 0, MAKELONG(16, 16)); SendMessageA(w, TB_ADDBUTTONSA, 3, (LPARAM)b);
            fprintf(f, "  %-34s parent %ld: made %d", ST[i].n, (long)pr.right, width(w));
            SetWindowPos(w, NULL, 10, 40, 100, 24, SWP_NOZORDER); fprintf(f, ", SetWindowPos 100: %d x %d", width(w), height(w));
            SendMessageA(w, TB_AUTOSIZE, 0, 0); fprintf(f, ", AUTOSIZE: %d x %d", width(w), height(w));
            SendMessageA(w, WM_SIZE, 0, 0); fprintf(f, ", WM_SIZE: %d", width(w));
            sz.cx = sz.cy = 0; SendMessageA(w, TB_GETMAXSIZE, 0, (LPARAM)&sz); fprintf(f, ", max %ld x %ld\n", (long)sz.cx, (long)sz.cy);
            DestroyWindow(t);
        }
    }
    fprintf(f, "end\n"); fclose(f); return 0;
}
