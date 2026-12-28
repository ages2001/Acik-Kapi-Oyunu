/*
 * rmfind.c - guest probe: a folder is removed while a search in it is still open
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   RMFIND LOG     (in a folder it may write to)
 *
 * NT 4.0 and later: every file deleted, the folder removed, then FindClose.
 */
#include <windows.h>
#include <stdio.h>
int main(int argc, char **argv)
{
    WIN32_FIND_DATAA f; HANDLE h, x; char p[MAX_PATH]; int i, n = 0; FILE *o = fopen(argc > 1 ? argv[1] : "RMFIND.TXT", "w"); BOOL r;
    CreateDirectoryA("RMFTEST.D", NULL);
    for (i = 0; i < 40; i++) { sprintf(p, "RMFTEST.D\\F%d.TXT", i); x = CreateFileA(p, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL); CloseHandle(x); }
    h = FindFirstFileA("RMFTEST.D\\*.*", &f);
    do { if (f.cFileName[0] == '.') continue; sprintf(p, "RMFTEST.D\\%s", f.cFileName); if (DeleteFileA(p)) n++; else fprintf(o, "%s: error %lu\n", p, GetLastError()); } while (FindNextFileA(h, &f));
    fprintf(o, "%d files deleted (40), the search ends with error %lu (18)\n", n, GetLastError());
    r = RemoveDirectoryA("RMFTEST.D"); fprintf(o, "folder removed: %d (1), error %lu\n", r, r ? 0 : GetLastError());
    r = FindNextFileA(h, &f); fprintf(o, "FindNextFile after it: %d (0)\n", r);
    r = FindClose(h); fprintf(o, "FindClose: %d (1)\n", r);
    fprintf(o, "the folder is %s\n", GetFileAttributesA("RMFTEST.D") == 0xFFFFFFFF ? "gone" : "still there"); fclose(o);
    RemoveDirectoryA("RMFTEST.D");
    return 0;
}
