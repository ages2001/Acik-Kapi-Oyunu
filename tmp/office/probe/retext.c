/* retext.c - RETEXT : how wide a RichEdit control must be to keep a text on one line, against DrawText's width of it */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <richedit.h>
#ifndef EM_SETTEXTMODE
#define EM_SETTEXTMODE (WM_USER + 89)
#endif
static const WCHAR T[] = L"Microsoft Office Enterprise 2007 setup did not complete successfully. We are sorry for the inconvenience.";
int main(int c, char **v)
{
    static const struct { const char *face; int h, w; } F[] = { { "MS Shell Dlg", -11, 400 }, { "Tahoma", -11, 400 }, { "Arial", -11, 400 }, { "Arial", -13, 400 }, { "Arial", -13, 700 }, { "MS Sans Serif", -11, 400 }, { "MS Sans Serif", -13, 400 }, { "Verdana", -11, 400 } };
    HMODULE m = LoadLibraryA("RICHED20.DLL"); HWND top, e; HDC dc = GetDC(NULL); int i, w, need; char a[200]; LRESULT r;
    printf("RICHED20 %lx, %d dpi\n", (DWORD)m, GetDeviceCaps(dc, LOGPIXELSY));
    top = CreateWindowA("STATIC", "retext", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, 900, 200, NULL, NULL, GetModuleHandleA(NULL), NULL);
    for (i = 0; i < 8; i++) {
        HFONT f = CreateFontA(F[i].h, 0, 0, 0, F[i].w, 0, 0, 0, DEFAULT_CHARSET, 0, 0, 0, 0, F[i].face), o = (HFONT)SelectObject(dc, f); RECT rc; SIZE s; TEXTMETRICA tm;
        memset(&rc, 0, sizeof rc); rc.right = 5000; DrawTextW(dc, T, -1, &rc, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX); GetTextExtentPoint32W(dc, T, lstrlenW(T), &s); GetTextMetricsA(dc, &tm); a[0] = 0; GetTextFaceA(dc, sizeof a, a);
        e = CreateWindowExW(0, L"RichEdit20W", L"", WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_READONLY, 0, 0, 800, 60, top, NULL, GetModuleHandleA(NULL), NULL);
        if (!e) { printf("no control, error %lu\n", GetLastError()); break; }
        SendMessageW(e, WM_SETFONT, (WPARAM)f, 0); r = SendMessageW(e, EM_SETTEXTMODE, 1, 0); SetWindowTextW(e, T);
        for (need = 0, w = rc.right - 12; w < rc.right + 60; w++) { MoveWindow(e, 0, 0, w, 60, FALSE); if (SendMessageW(e, EM_GETLINECOUNT, 0, 0) == 1) { need = w; break; } }
        printf("%-14s %d %d -> \"%s\" height %ld: DrawText %ld x %ld, extent %ld, RichEdit wants %d (%+ld); EM_SETTEXTMODE %lx\n", F[i].face, F[i].h, F[i].w, a, tm.tmHeight, rc.right, rc.bottom, s.cx, need, need ? need - rc.right : 0L, (DWORD)r);
        DestroyWindow(e); SelectObject(dc, o); DeleteObject(f);
    }
    return 0;
}
