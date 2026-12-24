#include <windows.h>
#include <stdio.h>
#include <string.h>
static int CALLBACK ef(const LOGFONTA *l, const TEXTMETRICA *t, DWORD ty, LPARAM p) { printf("%s;", l->lfFaceName); return 1; }
static void face(const char *n) { HDC d = GetDC(NULL); HFONT f = CreateFontA(-15,0,0,0,400,0,0,0,0,0,0,0,0,n), o = SelectObject(d,f); char b[64]; TEXTMETRICA t; GetTextFaceA(d,64,b); GetTextMetricsA(d,&t); printf("\n%s -> %s h %ld", n, b, t.tmHeight); SelectObject(d,o); DeleteObject(f); ReleaseDC(NULL,d); }
int main(void)
{
    static const char *const t[] = { "CALIBRI.TTF", "CALIBRIB.TTF", "CAMBRIAB.TTF", "CANDARA.TTF", "CONSOLA.TTF", "TAHOMA.TTF", "SEGOEUI.TTF" };
    HKEY k; char n[128], v[260], sys[260]; DWORD i, a, b; int j; HDC d = GetDC(NULL);
    EnumFontFamiliesA(d, NULL, (FONTENUMPROCA)ef, 0);
    face("Calibri"); face("Cambria"); face("Candara");
    if (!RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Fonts", 0, KEY_READ, &k)) for (i = 0; ; i++) { a = 128; b = 260; if (RegEnumValueA(k, i, n, &a, NULL, NULL, (LPBYTE)v, &b)) break; if (strstr(n, "Cal") || strstr(n, "Cam") || strstr(n, "Can")) printf("\n[%s]=%s", n, v); }
    printf("\n%lu values", i);
    GetSystemDirectoryA(sys, 260); GetWindowsDirectoryA(v, 260);
    for (j = 0; j < 7; j++) { char p[300]; DWORD e; int r; sprintf(p, "%s\\SYSTEM\\%s", v, t[j]); SetLastError(0); r = AddFontResourceA(p); e = GetLastError(); printf("\nAddFontResource %s: %d err %lu, file %lx", p, r, e, GetFileAttributesA(p)); }
    face("Calibri"); face("Cambria"); face("Candara"); printf("\n");
    return 0;
}
