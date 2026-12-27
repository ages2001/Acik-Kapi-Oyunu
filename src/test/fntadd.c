/*
 * fntadd.c - FNTADD.EXE: which font files of a folder the system takes
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   FNTADD FOLDER [keep]     AddFontResource for each .TTF, .TTC and .FON of the
 *                            folder, one line each, flushed before the call (a
 *                            font that ends the system is the last one named);
 *                            how many faces there are before and after.  Without
 *                            "keep" they are taken out again.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

static int CALLBACK count(const LOGFONTA *l, const TEXTMETRICA *t, DWORD ty, LPARAM p) { (void)l; (void)t; (void)ty; ++*(int *)p; return 1; }
static int faces(void) { HDC d = GetDC(NULL); int n = 0; EnumFontFamiliesA(d, NULL, (FONTENUMPROCA)count, (LPARAM)&n); ReleaseDC(NULL, d); return n; }
int main(int c, char **v)
{
    WIN32_FIND_DATAA f; char p[MAX_PATH * 2]; HANDLE h; int all = 0, good = 0, a, i; DWORD t0 = GetTickCount(), t;
    if (c < 2) { printf("FNTADD FOLDER [keep]\n"); return 2; }
    printf("%d families before\n", faces()); fflush(stdout);
    sprintf(p, "%s\\*.*", v[1]); h = FindFirstFileA(p, &f); if (h == INVALID_HANDLE_VALUE) { printf("no such folder\n"); return 1; }
    do {
        const char *e = strrchr(f.cFileName, '.');
        if (!e || (lstrcmpiA(e, ".ttf") && lstrcmpiA(e, ".ttc") && lstrcmpiA(e, ".fon"))) continue;
        sprintf(p, "%s\\%s", v[1], f.cFileName); all++;
        printf("%-14s %8lu ", f.cFileName, f.nFileSizeLow); fflush(stdout); t = GetTickCount(); SetLastError(0);
        a = AddFontResourceA(p); if (a) good++; printf("%d  error %lu  %lu ms\n", a, a ? 0UL : GetLastError(), GetTickCount() - t); fflush(stdout);
        if (a && c < 3) for (i = 0; i < a; i++) RemoveFontResourceA(p);
    } while (FindNextFileA(h, &f));
    FindClose(h);
    printf("%d families after\n%d of %d taken, %lu ms\n", faces(), good, all, GetTickCount() - t0);
    if (c > 2) SendMessageA(HWND_BROADCAST, WM_FONTCHANGE, 0, 0);
    return 0;
}
