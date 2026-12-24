#include <windows.h>
#include <richedit.h>
#include <stdio.h>
#include <string.h>
static FILE *f;
static void get(HWND e, const char *w, WPARAM k) { CHARFORMATW c; char a[40]; LRESULT r; memset(&c, 0, sizeof c); c.cbSize = sizeof c; r = SendMessageW(e, EM_GETCHARFORMAT, k, (LPARAM)&c); WideCharToMultiByte(CP_ACP, 0, c.szFaceName, -1, a, 40, NULL, NULL); fprintf(f, "%s (%d): %08lx mask %08lx face '%s' charset %d size %ld effects %08lx\n", w, (int)k, (long)r, c.dwMask, a, c.bCharSet, c.yHeight, c.dwEffects); fflush(f); }
int main(int n, char **v)
{
    HWND e; CHARFORMATW c; HMODULE m = LoadLibraryA("RICHED20.DLL"); f = fopen(v[1], "w"); fprintf(f, "dll %p size %u\n", m, (unsigned)sizeof c);
    e = CreateWindowExW(0, L"RichEdit20W", NULL, WS_POPUP | ES_MULTILINE, 0, 0, 200, 100, NULL, NULL, GetModuleHandleA(NULL), NULL); fprintf(f, "window %p\n", e); if (!e) return 1;
    get(e, "at first", 0); get(e, "at first", 1);
    memset(&c, 0, sizeof c); c.cbSize = sizeof c; c.dwMask = CFM_ALL; c.yHeight = 200; lstrcpyW(c.szFaceName, L"Arial"); c.bCharSet = 0; c.dwEffects = 0x40000000; fprintf(f, "set %ld\n", (long)SendMessageW(e, EM_SETCHARFORMAT, 0, (LPARAM)&c));
    get(e, "default set", 0); get(e, "default set", 1); SendMessageW(e, WM_SETTEXT, 0, (LPARAM)L"abc"); get(e, "with text", 1);
    SendMessageW(e, EM_SETSEL, 0, 2); SendMessageW(e, EM_SETCHARFORMAT, 1, (LPARAM)&c); get(e, "selection set", 1); SendMessageW(e, EM_SETSEL, 3, 3); get(e, "end", 1);
    fclose(f); return 0;
}
