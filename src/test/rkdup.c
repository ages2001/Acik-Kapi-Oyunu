/*
 * rkdup.c - RetroExtender probe: DuplicateHandle on a registry key
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * RKDUP output-file
 *
 * Opens a key, copies the handle, closes the copy and reads through the first
 * handle, then the other way round; and a copy of something that is no handle,
 * which has to be refused.  Started as it is: the system's own answer;
 * prepared by REXLDR: what a program gets.
 */
#include <windows.h>
#include <stdio.h>

static int reads(HKEY k) { char b[260]; DWORD n = sizeof b, t = 0; return RegQueryValueExA(k, "ProgramFilesDir", NULL, &t, (BYTE *)b, &n) == ERROR_SUCCESS; }
int main(int argc, char **argv)
{
    static const char path[] = "SOFTWARE\\Microsoft\\Windows\\CurrentVersion"; HKEY k = NULL, c = NULL; FILE *o; BOOL ok; DWORD e; HANDLE me = GetCurrentProcess(), x = NULL; int turn;
    if (argc < 2 || !(o = fopen(argv[1], "w"))) return 2;
    fprintf(o, "RKDUP  host GetVersion=0x%08lx\n", (unsigned long)GetVersion());
    for (turn = 0; turn < 2; turn++) {
        if ((e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_READ, &k)) != 0) { fprintf(o, "RegOpenKeyEx: error %lu\n", (unsigned long)e); break; }
        SetLastError(0); ok = DuplicateHandle(me, (HANDLE)k, me, (HANDLE *)&c, KEY_READ, TRUE, 0); e = GetLastError();
        fprintf(o, "DuplicateHandle(key %08lx): %s (error %lu), copy %08lx%s\n", (unsigned long)(ULONG_PTR)k, ok ? "ok" : "FAILED", (unsigned long)e, (unsigned long)(ULONG_PTR)c, ok && c == k ? " (the same number)" : "");
        if (!ok) { RegCloseKey(k); break; }
        RegCloseKey(turn ? k : c);
        fprintf(o, "  %s closed; reading through the other: %s\n", turn ? "first" : "copy", reads(turn ? c : k) ? "ok" : "FAILED");
        RegCloseKey(turn ? c : k);
    }
    SetLastError(0); ok = DuplicateHandle(me, (HANDLE)(ULONG_PTR)0x8C0DE123UL, me, &x, 0, FALSE, DUPLICATE_SAME_ACCESS); e = GetLastError();
    fprintf(o, "DuplicateHandle(no handle): %s (error %lu)\n", ok ? "ACCEPTED" : "refused", (unsigned long)e);
    fclose(o);
    return 0;
}
