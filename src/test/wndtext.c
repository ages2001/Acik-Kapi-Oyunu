/*
 * RetroExtender - Copyright (C) 2026 Retro Driver Consortium
 * Initial development by ages2001.  GPL-2.0.
 *
 * WNDTEXT.EXE [seconds] [file] - waits, then writes class, style and text of
 * every visible window and its children, the characters above 7Eh as \xxxx:
 * what a control really holds when its picture shows "?".
 */
#include <windows.h>
#include <stdlib.h>
static HANDLE g_f; static int g_deep;
static void put(const char *s) { DWORD w; WriteFile(g_f, s, lstrlenA(s), &w, NULL); }
static BOOL CALLBACK each(HWND h, LPARAM l)
{
    WCHAR t[256]; char o[2048], c[64]; int i, n, k;
    if (!IsWindowVisible(h)) return TRUE;
    c[0] = 0; GetClassNameA(h, c, sizeof c); t[0] = 0; n = GetWindowTextW(h, t, 256);
    if (g_deep) { DWORD r = 0; if (SendMessageTimeoutW(h, WM_GETTEXT, 256, (LPARAM)t, SMTO_ABORTIFHUNG, 2000, &r)) n = (int)r; }
    k = wsprintfA(o, "%s%08lX %-16s %08lX U%d %d \"", l ? "   " : "", (DWORD)h, c, GetWindowLongA(h, GWL_STYLE), IsWindowUnicode(h) ? 1 : 0, n);
    for (i = 0; i < n && i < 255 && k < 1900; i++) if (t[i] >= 32 && t[i] < 127) o[k++] = (char)t[i]; else k += wsprintfA(o + k, "\\%04X", t[i]);
    o[k++] = '"'; o[k++] = '\r'; o[k++] = '\n'; o[k] = 0; put(o);
    if (!l) { g_deep = 1; EnumChildWindows(h, each, 1); g_deep = 0; }
    return TRUE;
}
int main(int argc, char **argv)
{
    int s = argc > 1 ? atoi(argv[1]) : 0; Sleep(s * 1000);
    g_f = CreateFileA(argc > 2 ? argv[2] : "WNDTEXT.TXT", GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, 0, NULL);
    if (g_f == INVALID_HANDLE_VALUE) return 1;
    EnumWindows(each, 0); put("end\r\n"); CloseHandle(g_f); return 0;
}
