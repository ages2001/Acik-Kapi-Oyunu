/* tbwtest.c - how wide is a toolbar with CCS_NOPARENTALIGN: the system's COMCTL32 beside another one
 * by ages2001
 * TBWTEST file dll... : a parent of 500 pixels, a toolbar with three buttons, given 100 by 24 pixels */
#include <windows.h>
#include <commctrl.h>
#include <stdio.h>
#ifndef TB_GETMAXSIZE
#define TB_GETMAXSIZE (WM_USER + 83)
#endif
static int width(HWND w) { RECT r; GetWindowRect(w, &r); return (int)(r.right - r.left); }
static int height(HWND w) { RECT r; GetWindowRect(w, &r); return (int)(r.bottom - r.top); }
int main(int c, char **v)
{
    static const struct { const char *n; DWORD s; } ST[] = { { "NOPARENTALIGN|NODIVIDER (Rufus)", CCS_NOPARENTALIGN | CCS_NODIVIDER | 1 }, { "NOPARENTALIGN|TOP", CCS_NOPARENTALIGN | CCS_TOP }, { "NOPARENTALIGN|BOTTOM", CCS_NOPARENTALIGN | CCS_BOTTOM }, { "NOPARENTALIGN|NORESIZE", CCS_NOPARENTALIGN | CCS_NORESIZE },
        { "NORESIZE", CCS_NORESIZE }, { "TOP", CCS_TOP }, { "none", 0 } };
    FILE *f = fopen(v[1], "w"); int d, i, k; WNDCLASSA wc; if (!f) return 1;
    memset(&wc, 0, sizeof wc); wc.lpfnWndProc = DefWindowProcA; wc.hInstance = GetModuleHandleA(NULL); wc.lpszClassName = "TBWP"; RegisterClassA(&wc);
    for (d = 2; d < c; d++) {
        HMODULE m = LoadLibraryA(v[d]); void (WINAPI *ic)(void) = m ? (void (WINAPI *)(void))GetProcAddress(m, "InitCommonControls") : NULL; char p[MAX_PATH]; p[0] = 0; if (m) GetModuleFileNameA(m, p, sizeof p);
        fprintf(f, "== %s: %s\n", v[d], m ? p : "not loaded"); if (!m) continue; if (ic) ic();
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
