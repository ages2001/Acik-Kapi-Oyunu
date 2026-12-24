#include <windows.h>
#include <stdio.h>
int main(int c, char **v)
{
    FILE *f = fopen(v[1], "w"); DWORD t0 = GetTickCount(); HWND last = (HWND)1, w; char cl[64], t[64]; DWORD pid;
    while (GetTickCount() - t0 < 25000) {
        w = GetForegroundWindow();
        if (w != last) { cl[0] = t[0] = 0; pid = 0; if (w) { GetClassNameA(w, cl, 64); GetWindowTextA(w, t, 64); GetWindowThreadProcessId(w, &pid); } fprintf(f, "%6lu %08lx pid %lu %s '%s' vis %d\n", GetTickCount() - t0, (DWORD)w, pid, cl, t, w ? IsWindowVisible(w) : 0); fflush(f); last = w; }
        Sleep(15);
    }
    fclose(f); return 0;
}
