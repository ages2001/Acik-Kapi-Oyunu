/* u8.c - text files with ccs=UTF-8 through MSVCRT, as 86Box writes its settings (test tool of the games worker) */
#include <windows.h>
#include <stdio.h>
#include <wchar.h>
#include <io.h>
#include <string.h>
#include <errno.h>
static FILE *o;
static void dump(const char *n) { unsigned char b[200]; int i, k; FILE *f = fopen(n, "rb"); if (!f) { fprintf(o, "  not there\n"); return; } k = (int)fread(b, 1, sizeof b, f); fclose(f); fprintf(o, "  %d:", k); for (i = 0; i < k; i++) fprintf(o, b[i] >= 32 && b[i] < 127 ? "%c" : "<%02x>", b[i]); fprintf(o, "\n"); }
int main(void)
{
    FILE *f; int r; wchar_t w[100];
    o = fopen("D:\\U8.TXT", "w");
    f = _wfopen(L"D:\\U8A.TXT", L"wt, ccs=UTF-8"); fprintf(o, "wfopen %p mode %d\n", f, f ? _fileno(f) : -1);
    if (f) { r = fwprintf(f, L"[%ls]\n", L"Gener\x131l"); fprintf(o, "fwprintf %d errno %d\n", r, errno); r = fclose(f); fprintf(o, "close %d\n", r); dump("D:\\U8A.TXT"); }
    f = fopen("D:\\U8B.TXT", "wt, ccs=UTF-8"); fprintf(o, "fopen %p\n", f);
    if (f) { r = fputws(L"ab\x15f\n", f); fprintf(o, "fputws %d\n", r); r = fputwc(L'c', f); r = fputwc(0x11f, f); fprintf(o, "fputwc %x\n", r); fclose(f); dump("D:\\U8B.TXT"); }
    f = fopen("D:\\U8C.TXT", "wt, ccs=UNICODE"); if (f) { r = fwprintf(f, L"x%dy\n", 5); fprintf(o, "unicode: fwprintf %d\n", r); fclose(f); dump("D:\\U8C.TXT"); }
    f = fopen("D:\\U8D.TXT", "wb"); if (f) { r = fwprintf(f, L"x%dy\n", 5); fprintf(o, "binary: fwprintf %d\n", r); fclose(f); dump("D:\\U8D.TXT"); }
    f = fopen("D:\\U8E.TXT", "wt"); if (f) { r = fwprintf(f, L"x%dy\n", 5); fprintf(o, "text: fwprintf %d\n", r); fclose(f); dump("D:\\U8E.TXT"); }
    f = fopen("D:\\U8F.TXT", "wb"); if (f) { fwrite("\xEF\xBB\xBF""abc\xC5\x9F\r\nzeile2\r\n", 1, 18, f); fclose(f); }
    f = _wfopen(L"D:\\U8F.TXT", L"rt, ccs=UTF-8"); if (f) { while (fgetws(w, 100, f)) { int i; fprintf(o, "read:"); for (i = 0; w[i]; i++) fprintf(o, " %x", w[i]); fprintf(o, "\n"); } fclose(f); }
    fclose(o); MessageBoxA(0, "done", "U8", 0); return 0;
}
