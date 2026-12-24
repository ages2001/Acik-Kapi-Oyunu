#include <windows.h>
#include <stdio.h>
/* what does this KERNEL32's GetLocaleInfoW answer for each LCTYPE? */
int main(int c, char **v)
{
    FILE *f = fopen(c > 1 ? v[1] : "D:\\JT\\LCT2.TXT", "w"); DWORD t; WCHAR w[128]; char a[128]; int r, i; DWORD e;
    static const DWORD L[] = { 0x409, 0x41f, 0x411, 0x400, 0x800 };
    for (i = 0; i < 5; i++)
        for (t = 0; t < 0x1040; t++) {
            if (t == 0x80) t = 0x1000;
            SetLastError(0); w[0] = 0;
            r = GetLocaleInfoW(L[i], t, w, 128); e = GetLastError();
            if (!r && e == 87) continue;
            a[0] = 0; WideCharToMultiByte(CP_ACP, 0, w, -1, a, 128, NULL, NULL);
            fprintf(f, "%04lx %04lx -> %d err %lu '%s'\n", L[i], t, r, r ? 0 : e, a);
        }
    r = GetLocaleInfoW(0x409, 0x40001004, w, 128); fprintf(f, "40001004 -> %d %lu\n", r, GetLastError());
    fprintf(f, "ACP %u OEMCP %u user %lx system %lx\n", GetACP(), GetOEMCP(), GetUserDefaultLCID(), GetSystemDefaultLCID());
    fclose(f); return 0;
}
