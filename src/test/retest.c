/*
 * retest.c - RetroExtender probe: a RichEdit 2.0 control
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * RETEST output-file
 *
 * Loads RICHED20.DLL, creates a RichEdit20W window, puts text in it with
 * WM_SETTEXT and prints what the control answers (text length, line count,
 * the first line read back).  The window stays on the screen for ten
 * seconds.  Inno Setup's license page on Windows NT 3.1 showed an empty
 * rich edit control.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

typedef struct { DWORD_PTR cookie; DWORD err; DWORD (CALLBACK *cb)(DWORD_PTR, LPBYTE, LONG, LONG *); } ES;
typedef struct { const char *p; int left; } SRC;
static DWORD CALLBACK feed(DWORD_PTR c, LPBYTE b, LONG n, LONG *got)
{
    SRC *s = (SRC *)c; int k = s->left < n ? s->left : n;
    memcpy(b, s->p, (size_t)k); s->p += k; s->left -= k; *got = k;
    return 0;
}
static void stream(FILE *o, HWND ed, const char *what, const char *txt, WPARAM fmt)
{
    ES es; SRC src; LRESULT r;
    src.p = txt; src.left = (int)strlen(txt);
    es.cookie = (DWORD_PTR)&src; es.err = 0; es.cb = feed;
    r = SendMessageW(ed, 0x0449 /* EM_STREAMIN */, fmt, (LPARAM)&es);
    fprintf(o, "%s: EM_STREAMIN=%ld err=%lu len=%d lines=%d\n", what, (long)r, es.err, (int)SendMessageW(ed, WM_GETTEXTLENGTH, 0, 0), (int)SendMessageW(ed, 0x00BA, 0, 0));
}
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) { return DefWindowProcW(h, m, w, l); }

int main(int argc, char **argv)
{
    FILE *o; HMODULE re; WNDCLASSW wc; HWND top, ed; WCHAR buf[128]; DWORD t0; MSG msg; int n;
    if (argc < 2 || (o = fopen(argv[1], "w")) == NULL) return 2;
    fprintf(o, "RETEST version %08lx\n", GetVersion());
    re = LoadLibraryA("riched20.dll");
    fprintf(o, "LoadLibrary riched20 %p err=%lu\n", (void *)re, GetLastError());
    ZeroMemory(&wc, sizeof wc); wc.lpfnWndProc = proc; wc.hInstance = GetModuleHandleA(NULL); wc.lpszClassName = L"ReTest";
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    RegisterClassW(&wc);
    top = CreateWindowExW(0, L"ReTest", L"RETEST", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 20, 20, 420, 300, NULL, NULL, GetModuleHandleA(NULL), NULL);
    SetLastError(0);
    ed = CreateWindowExW(0, L"RichEdit20W", L"", WS_CHILD | WS_VISIBLE | WS_BORDER | WS_VSCROLL | 0x0004 /* ES_MULTILINE */,
                         10, 10, 380, 200, top, (HMENU)1, GetModuleHandleA(NULL), NULL);
    fprintf(o, "RichEdit20W=%p err=%lu\n", (void *)ed, GetLastError());
    if (ed) {
        SendMessageW(ed, WM_SETFONT, (WPARAM)GetStockObject(ANSI_VAR_FONT), TRUE);
        n = (int)SendMessageW(ed, WM_SETTEXT, 0, (LPARAM)L"First line of text\r\nSecond line, RetroExtender");
        fprintf(o, "WM_SETTEXT=%d len=%d lines=%d\n", n, (int)SendMessageW(ed, WM_GETTEXTLENGTH, 0, 0), (int)SendMessageW(ed, 0x00BA /* EM_GETLINECOUNT */, 0, 0));
        buf[0] = 64; buf[1] = 0;
        n = (int)SendMessageW(ed, 0x00C4 /* EM_GETLINE */, 0, (LPARAM)buf);
        buf[n < 127 ? n : 127] = 0;
        { char a[128]; int i; for (i = 0; buf[i] && i < 127; i++) a[i] = (char)buf[i]; a[i] = 0; fprintf(o, "line0 (%d) \"%s\"\n", n, a); }
    }
    {
        HWND e2 = CreateWindowExW(0, L"RichEdit20W", L"", WS_CHILD | WS_VISIBLE | WS_BORDER | 0x0004, 10, 215, 185, 50, top, (HMENU)2, GetModuleHandleA(NULL), NULL);
        HWND e3 = CreateWindowExW(0, L"RichEdit20W", L"", WS_CHILD | WS_VISIBLE | WS_BORDER | 0x0004, 205, 215, 185, 50, top, (HMENU)3, GetModuleHandleA(NULL), NULL);
        if (e2) stream(o, e2, "UTF-8 BOM SF_TEXT", "\xEF\xBB\xBFUTF-8 stream \xC3\xA7\xC3\xB6\r\nline 2", 1 /* SF_TEXT */);
        {
            HMODULE mf = LoadLibraryA("msftedit.dll"); HWND e4;
            fprintf(o, "LoadLibrary msftedit %p err=%lu\n", (void *)mf, GetLastError());
            e4 = CreateWindowExW(0, L"RICHEDIT50W", L"", WS_CHILD | WS_VISIBLE | WS_BORDER | 0x0004, 10, 110, 380, 60, top, (HMENU)4, GetModuleHandleA(NULL), NULL);
            fprintf(o, "RICHEDIT50W=%p err=%lu\n", (void *)e4, GetLastError());
            if (e4) stream(o, e4, "50W UTF-8 BOM SF_TEXT", "\xEF\xBB\xBFMSFTEDIT stream \xC3\xA7\xC3\xB6\r\nline 2", 1);
        }
        if (e3) stream(o, e3, "RTF", "{\\rtf1\\ansi {\\fonttbl{\\f0 Arial;}}\\f0\\fs16 RTF stream\\par line 2}", 2 /* SF_RTF */);
    }
    fflush(o);
    t0 = GetTickCount();
    while (GetTickCount() - t0 < 15000) {
        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
        Sleep(50);
    }
    fclose(o);
    return 0;
}
