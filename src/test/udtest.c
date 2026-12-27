/*
 * udtest.c - RetroExtender probe: the windows beside a window that is being created
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * UDTEST output-file [show]        (show: each dialog stays for four seconds)
 *
 * What GetWindow answers for a child window in WM_NCCREATE, WM_CREATE and
 * afterwards, for windows made with CreateWindow and for the controls of a
 * dialog; then controls that choose their own place when they are made, in a
 * dialog without and with a font: an up-down control (UDS_AUTOBUDDY,
 * UDS_ALIGNRIGHT) after an edit field, a picture (SS_ICON of no size), a list
 * box of whole lines, a tool bar and a status bar.  (The picture is the
 * program's icon 1: link one with "wrc -bt=nt x.rc udtest.exe"; without it the
 * control has no size.)
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

static FILE *out; static HWND first; static const char *phase = "";

static void say(HWND h, const char *when)
{
    HWND p = GetWindow(h, GW_HWNDPREV), n = GetWindow(h, GW_HWNDNEXT), f = GetParent(h) ? GetWindow(GetParent(h), GW_CHILD) : NULL, l = GetWindow(h, GW_HWNDLAST);
    fprintf(out, "%-7s id %-3ld %-12s parent %s, previous %ld, next %ld, first %ld, last %ld\n", phase, GetWindowLongA(h, GWL_ID), when, GetParent(h) ? "yes" : "none",
        p ? GetWindowLongA(p, GWL_ID) : -1L, n ? GetWindowLongA(n, GWL_ID) : -1L, f ? GetWindowLongA(f, GWL_ID) : -1L, l ? GetWindowLongA(l, GWL_ID) : -1L);
}
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_NCCREATE) say(h, "WM_NCCREATE");
    if (m == WM_CREATE) say(h, "WM_CREATE");
    return DefWindowProcA(h, m, w, l);
}
static WORD *put(WORD *p, const char *s) { while (*s) *p++ = (BYTE)*s++; *p++ = 0; return p; }
static WORD *item(WORD *p, DWORD st, int x, int y, int cx, int cy, int id, const char *cls)
{
    DLGITEMTEMPLATE *t; if ((DWORD)p & 2) p++;
    t = (DLGITEMTEMPLATE *)p; t->style = st; t->dwExtendedStyle = 0; t->x = (short)x; t->y = (short)y; t->cx = (short)cx; t->cy = (short)cy; t->id = (WORD)id;
    p = put((WORD *)(t + 1), cls); *p++ = 0; *p++ = 0; return p;
}
static BOOL CALLBACK dlg(HWND h, UINT m, WPARAM w, LPARAM l) { (void)h; (void)w; (void)l; return m == WM_INITDIALOG; }
static WORD *pict(WORD *p, int x, int y, int id)
{
    DLGITEMTEMPLATE *t; if ((DWORD)p & 2) p++;
    t = (DLGITEMTEMPLATE *)p; t->style = WS_CHILD | WS_VISIBLE | SS_ICON; t->dwExtendedStyle = 0; t->x = (short)x; t->y = (short)y; t->cx = t->cy = 0; t->id = (WORD)id;
    p = put((WORD *)(t + 1), "Static"); *p++ = 0xFFFF; *p++ = 1; *p++ = 0; return p;
}
static HWND dialog(int kind)
{
    static DWORD b[256]; DLGTEMPLATE *t = (DLGTEMPLATE *)b; WORD *p; HWND h;
    ZeroMemory(b, sizeof b);
    t->style = WS_POPUP | WS_CAPTION | WS_VISIBLE; t->cdit = (WORD)(kind ? 7 : 4); t->x = t->y = 10; t->cx = 200; t->cy = 110; if (kind == 2) t->style |= DS_SETFONT;
    p = (WORD *)(t + 1); *p++ = 0; *p++ = 0; p = put(p, "udtest"); if (kind == 2) { *p++ = 8; p = put(p, "MS Shell Dlg"); }
    if (!kind) { int i; for (i = 0; i < 4; i++) p = item(p, WS_CHILD | WS_VISIBLE, 5, 5 + 12 * i, 40, 10, 201 + i, "RexUdTest"); }
    else {
        p = item(p, WS_CHILD | WS_VISIBLE | WS_BORDER | WS_TABSTOP | ES_NUMBER, 10, 10, 30, 12, 301, "Edit");
        p = item(p, WS_CHILD | WS_VISIBLE | 0xB6, 60, 40, 11, 14, 302, "msctls_updown32");
        p = item(p, WS_CHILD | WS_VISIBLE | WS_BORDER | WS_TABSTOP, 10, 60, 30, 12, 303, "Edit");
        p = pict(p, 100, 20, 304);
        p = item(p, WS_CHILD | WS_VISIBLE | WS_BORDER, 150, 20, 40, 43, 305, "ListBox");
        p = item(p, WS_CHILD | WS_VISIBLE, 30, 30, 20, 10, 306, "ToolbarWindow32");
        p = item(p, WS_CHILD | WS_VISIBLE, 30, 30, 20, 10, 307, "msctls_statusbar32");
    }
    h = CreateDialogIndirectParamA(GetModuleHandleA(NULL), t, NULL, dlg, 0);
    if (!h) fprintf(out, "CreateDialogIndirectParam: error %lu\n", GetLastError());
    return h;
}
static void rect(HWND d, int id, const char *what)
{
    RECT r; HWND h = GetDlgItem(d, id);
    if (!h) { fprintf(out, "%s: not there\n", what); return; }
    GetWindowRect(h, &r); ScreenToClient(d, (POINT *)&r.left); ScreenToClient(d, (POINT *)&r.right); fprintf(out, "%s: %ld,%ld to %ld,%ld\n", what, r.left, r.top, r.right, r.bottom);
}
int main(int argc, char **argv)
{
    WNDCLASSA wc; HWND h, d; int i; HMODULE c; BOOL (WINAPI *init)(DWORD *); DWORD ic[2]; char t[32];
    out = argc > 1 ? fopen(argv[1], "w") : stdout; if (!out) return 1;
    ZeroMemory(&wc, sizeof wc); wc.lpfnWndProc = proc; wc.hInstance = GetModuleHandleA(NULL); wc.lpszClassName = "RexUdTest"; RegisterClassA(&wc);
    phase = "window"; h = CreateWindowA("RexUdTest", "", WS_POPUP, 0, 0, 100, 100, NULL, NULL, wc.hInstance, NULL);
    for (i = 0; i < 3; i++) { HWND k = CreateWindowA("RexUdTest", "", WS_CHILD, 0, 0, 10, 10, h, (HMENU)(101 + i), wc.hInstance, NULL); say(k, "afterwards"); }
    for (i = 0; i < 3; i++) say(GetDlgItem(h, 101 + i), "at the end");
    phase = "dialog"; d = dialog(0); for (i = 0; d && i < 4; i++) say(GetDlgItem(d, 201 + i), "at the end"); if (d) DestroyWindow(d);
    c = LoadLibraryA("comctl32.dll"); init = c ? (BOOL (WINAPI *)(DWORD *))GetProcAddress(c, "InitCommonControlsEx") : NULL;
    ic[0] = 8; ic[1] = 0x14; fprintf(out, "comctl32 %s, InitCommonControlsEx %s\n", c ? "loaded" : "NOT loaded", init ? init(ic) ? "yes" : "NO" : "not there");
    for (i = 1; i < 3; i++) {
        RECT r; d = dialog(i); if (!d) continue;
        GetClientRect(d, &r); fprintf(out, "-- dialog %s font: %ld x %ld\n", i == 1 ? "without a" : "with a", r.right, r.bottom);
        SetRect(&r, 0, 0, 120, 80); MapDialogRect(d, &r); fprintf(out, "120 x 80 units: %ld x %ld\n", r.right, r.bottom);
        rect(d, 301, "edit field of 30 units"); rect(d, 302, "up-down control"); rect(d, 303, "the same field without it");
        rect(d, 304, "picture without a size"); rect(d, 305, "list box"); rect(d, 306, "tool bar"); rect(d, 307, "status bar");
        fprintf(out, "UDM_GETBUDDY: %s\n", (HWND)SendDlgItemMessageA(d, 302, WM_USER + 106, 0, 0) == GetDlgItem(d, 301) ? "the edit field" : "NOT the edit field");
        SendDlgItemMessageA(d, 302, WM_USER + 101, 0, MAKELONG(100, 0)); SendDlgItemMessageA(d, 302, WM_USER + 103, 0, 42); t[0] = 0; GetDlgItemTextA(d, 301, t, sizeof t); fprintf(out, "UDM_SETPOS 42: the field shows \"%s\"\n", t);
        if (argc > 2) { MSG m; DWORD e = GetTickCount() + 4000; while ((LONG)(e - GetTickCount()) > 0) { while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&m); Sleep(50); } }
        DestroyWindow(d);
    }
    fprintf(out, "end\n"); fclose(out); return 0;
}
