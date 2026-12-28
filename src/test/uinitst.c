/*
 * uinitst.c - a profile (.INI) file in UTF-16 whose last line has no line end, written to
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * UINITST OUT.TXT [FILE]: what Unicode NSIS does with ioSpecial.ini (a byte order mark, text,
 * then WriteINIStr again and again), the values read back, and the bytes of the file.
 */
#include <windows.h>
#include <stdio.h>
static int bad; static FILE *o;
static void is(const char *f, const WCHAR *s, const WCHAR *k, const WCHAR *want)
{
    WCHAR w[80]; WCHAR wf[MAX_PATH]; int ok; MultiByteToWideChar(CP_ACP, 0, f, -1, wf, MAX_PATH); GetPrivateProfileStringW(s, k, L"(none)", w, 80, wf);
    ok = !lstrcmpW(w, want); bad += !ok; fprintf(o, "  [%ls] %ls = %ls  %s\n", s, k, w, ok ? "ok" : "WRONG");
}
static void one(const char *f, const WCHAR *body, const char *what)
{
    HANDLE h; DWORD n; WCHAR wf[MAX_PATH]; BYTE b[1024]; DWORD i, z = 0; int r;
    MultiByteToWideChar(CP_ACP, 0, f, -1, wf, MAX_PATH); fprintf(o, "%s\n", what);
    h = CreateFileA(f, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL); WriteFile(h, "\xFF\xFE", 2, &n, NULL); WriteFile(h, body, lstrlenW(body) * 2, &n, NULL); CloseHandle(h);
    r = WritePrivateProfileStringW(L"Settings", L"RTL", L"0", wf); r += WritePrivateProfileStringW(L"Field 1", L"Text", L"C:\\T\\\x011F.bmp", wf);
    r += WritePrivateProfileStringA("Settings", "NumFields", "3", f); r += WritePrivateProfileStringW(L"Field 2", L"Text", L"Welcome \x015F", wf); if (r != 4) bad++;
    if (*body) { is(f, L"Settings", L"Rect", L"1044"); is(f, L"Field 1", L"Left", L"5"); }
    is(f, L"Settings", L"RTL", L"0"); is(f, L"Settings", L"NumFields", L"3"); is(f, L"Field 1", L"Text", L"C:\\T\\\x011F.bmp"); is(f, L"Field 2", L"Text", L"Welcome \x015F");
    h = CreateFileA(f, GENERIC_READ, 3, NULL, OPEN_EXISTING, 0, NULL); n = 0; ReadFile(h, b, sizeof b, &n, NULL); CloseHandle(h);
    for (i = 2; i + 1 < n; i += 2) if (!b[i] && !b[i + 1]) z++;
    if (n & 1 || z || b[0] != 0xFF || b[1] != 0xFE) bad++; fprintf(o, "  %lu bytes, %lu NULs, starts %02X %02X %02X %02X\n", n, z, b[0], b[1], b[2], b[3]);
}
int main(int c, char **v)
{
    const char *f = c > 2 ? v[2] : "C:\\UINITST.INI"; o = c > 1 ? fopen(v[1], "w") : stdout; if (!o) return 2;
    one(f, L"[Settings]\r\nRect=1044\r\n[Field 1]\r\nType=bitmap\r\nLeft=5", "text without a line end");
    one(f, L"[Settings]\r\nRect=1044\r\n[Field 1]\r\nType=bitmap\r\nLeft=5\r\n", "text with a line end");
    one(f, L"", "the mark alone");
    fprintf(o, "%d wrong\n", bad); if (o != stdout) fclose(o); return bad != 0;
}
