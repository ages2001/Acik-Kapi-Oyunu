/*
 * mfetst.c - MoveFileEx, both forms
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Replaces a file, refuses to where it may not, says so.  MFETST > file
 */
#include <windows.h>
#include <stdio.h>
static int bad;
static void mk(const char *n, const char *t) { FILE *f = fopen(n, "wb"); if (f) { fputs(t, f); fclose(f); } }
static char rd(const char *n) { FILE *f = fopen(n, "rb"); int c = '-'; if (f) { c = fgetc(f); fclose(f); } return (char)c; }
static void t(const char *s, int ok) { DWORD e = GetLastError(); printf("%s %s (%lu)\n", ok ? "ok  " : "FAIL", s, e); if (!ok) bad++; }
int main(void)
{
    BOOL r;
    mk("MF1.TMP", "a"); mk("MF2.TMP", "b");
    r = MoveFileExA("MF1.TMP", "MF2.TMP", MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED); t("A, replaces", r && rd("MF2.TMP") == 'a' && rd("MF1.TMP") == '-');
    mk("MF1.TMP", "c"); r = MoveFileExA("MF1.TMP", "MF2.TMP", 0); t("A, does not replace", !r && rd("MF2.TMP") == 'a');
    r = MoveFileExW(L"MF1.TMP", L"MF2.TMP", MOVEFILE_REPLACE_EXISTING); t("W, replaces", r && rd("MF2.TMP") == 'c' && rd("MF1.TMP") == '-');
    r = MoveFileExA("MFNONE.TMP", "MF2.TMP", MOVEFILE_REPLACE_EXISTING); t("A, nothing to move: the target stays", !r && rd("MF2.TMP") == 'c');
    DeleteFileA("MF1.TMP"); DeleteFileA("MF2.TMP"); printf("%d wrong\n", bad); return bad;
}
