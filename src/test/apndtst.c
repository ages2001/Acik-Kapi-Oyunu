/* apndtst.c - RetroExtender (REX) by the Retro Driver Consortium, GPL-2.0
 * A file opened for appending only (FILE_APPEND_DATA without FILE_WRITE_DATA):
 * every write goes to its end, wherever the position is and whoever else has
 * made it longer (the log files of Chromium programs).  Run it through REXLDR. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
static int bad; static char f[MAX_PATH];
static void is(const char *what, int ok, DWORD v) { if (!ok) bad++; printf("  %-50s %6lu  %s\n", what, v, ok ? "right" : "WRONG"); fflush(stdout); }
static HANDLE op(void) { return CreateFileA(f, FILE_APPEND_DATA | SYNCHRONIZE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS, 0, NULL); }
static void wr(HANDLE h, const char *t, OVERLAPPED *o) { DWORD n = 0; BOOL r = WriteFile(h, t, (DWORD)strlen(t), &n, o); is("written", r && n == strlen(t), r ? n : GetLastError()); }
static void look(const char *want) { char b[200]; DWORD n = 0; HANDLE h = CreateFileA(f, GENERIC_READ, 7, NULL, OPEN_EXISTING, 0, NULL); ReadFile(h, b, sizeof b - 1, &n, NULL); CloseHandle(h); b[n] = 0; printf("    \"%s\"\n", b); is("the file as it has to be", !strcmp(b, want), n); }
int main(void)
{
    HANDLE a, b; OVERLAPPED o; GetTempPathA(sizeof f, f); lstrcatA(f, "APND.TMP"); DeleteFileA(f);
    a = op(); is("opened, new", a != INVALID_HANDLE_VALUE, GetLastError()); wr(a, "one ", NULL); CloseHandle(a); a = op(); wr(a, "two ", NULL); look("one two ");
    b = op(); wr(b, "three ", NULL); wr(a, "four ", NULL); wr(b, "five ", NULL); look("one two three four five ");
    SetFilePointer(a, 0, NULL, FILE_BEGIN); wr(a, "six ", NULL); memset(&o, 0, sizeof o); wr(a, "seven", &o); look("one two three four five six seven");
    CloseHandle(a); CloseHandle(b); DeleteFileA(f); printf("%d wrong\n", bad); fflush(stdout); return bad;
}
