/* CBH: the height of an owner-drawn drop-down list's field, and its clipping while it is drawn.  by ages2001 */
#include <windows.h>
#include <stdio.h>
static FILE *o; static int n; static HFONT f;
static LRESULT CALLBACK wp(HWND w, UINT m, WPARAM a, LPARAM b)
{
    if (m == WM_DESTROY) PostQuitMessage(0);
    if (m == WM_MEASUREITEM) { MEASUREITEMSTRUCT *s = (MEASUREITEMSTRUCT *)b; fprintf(o, "WM_MEASUREITEM id %u item %d height given %u\n", s->CtlID, (int)s->itemID, s->itemHeight); s->itemHeight = 15; return TRUE; }
    if (m == WM_DRAWITEM && n < 40) {
        DRAWITEMSTRUCT *s = (DRAWITEMSTRUCT *)b; RECT c; int t = GetClipBox(s->hDC, &c); HFONT g = SelectObject(s->hDC, f); char x[40];
        fprintf(o, "WM_DRAWITEM id %u item %d action %u state %X rc %ld,%ld-%ld,%ld clip type %d %ld,%ld-%ld,%ld\n", s->CtlID, (int)s->itemID, s->itemAction, s->itemState, s->rcItem.left, s->rcItem.top, s->rcItem.right, s->rcItem.bottom, t, c.left, c.top, c.right, c.bottom); n++;
        sprintf(x, "choice %d", (int)s->itemID); SetBkColor(s->hDC, RGB(255, 255, 0)); TextOut(s->hDC, s->rcItem.left + 1, s->rcItem.top, x, lstrlen(x)); SelectObject(s->hDC, g); return TRUE;
    }
    return DefWindowProc(w, m, a, b);
}
int WINAPI WinMain(HINSTANCE hi, HINSTANCE p, LPSTR cl, int sh)
{
    WNDCLASS c; MSG m; int i; HWND w, k; RECT r, q;
    static const DWORD st[] = { CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED, CBS_DROPDOWNLIST | CBS_OWNERDRAWVARIABLE, CBS_DROPDOWNLIST, CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED };
    o = fopen("CBH.TXT", "w"); if (!o) return 1;
    f = CreateFont(-13, 0, 0, 0, 400, 0, 0, 0, 0, 0, 0, 0, 0, "Arial");
    memset(&c, 0, sizeof c); c.lpfnWndProc = wp; c.hInstance = hi; c.lpszClassName = "CBH"; c.hbrBackground = (HBRUSH)GetStockObject(LTGRAY_BRUSH); c.hCursor = LoadCursor(0, IDC_ARROW); RegisterClass(&c);
    w = CreateWindow("CBH", "combo heights", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 20, 20, 300, 260, 0, 0, hi, 0);
    for (i = 0; i < 4; i++) {
        fprintf(o, "-- style %lX\n", st[i]);
        k = CreateWindow("COMBOBOX", "", WS_CHILD | WS_VISIBLE | WS_VSCROLL | st[i], 20, 10 + 40 * i, 120, 100, w, (HMENU)(i + 1), hi, 0);
        SendMessage(k, WM_SETFONT, (WPARAM)f, 0); SendMessage(k, CB_ADDSTRING, 0, (LPARAM)"one"); SendMessage(k, CB_ADDSTRING, 0, (LPARAM)"two"); 
        if (i == 3) SendMessage(k, CB_SETITEMHEIGHT, (WPARAM)-1, 15);
        SendMessage(k, CB_SETCURSEL, 0, 0); UpdateWindow(k); GetWindowRect(k, &r); GetClientRect(k, &q);
        fprintf(o, "  field %ld high, client %ld; CB_GETITEMHEIGHT -1: %ld, 0: %ld\n", r.bottom - r.top, q.bottom, SendMessage(k, CB_GETITEMHEIGHT, (WPARAM)-1, 0), SendMessage(k, CB_GETITEMHEIGHT, 0, 0));
    }
    fclose(o); o = fopen("NUL", "w");
    while (GetMessage(&m, 0, 0, 0)) { TranslateMessage(&m); DispatchMessage(&m); }
    return 0;
}
