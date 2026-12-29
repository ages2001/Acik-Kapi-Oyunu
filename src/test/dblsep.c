/*
 * dblsep.c - file names with two separators in a row ("C:\\" + "\\name"), as set-ups and
 *            scripts put them together
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Windows NT takes such a name as if there were one, everywhere, and GetFullPathName gives
 * it with one.  DBLSEP OUT.TXT: each file function, A and W, with the pair after the drive,
 * in the middle, and with "/".  Works in C:\DBLSEP.D, which it makes and removes.
 */
#include <windows.h>
#include <stdio.h>
static FILE *o; static int bad, n; static const char *form;
static void say(const char *f, int w, int ok, const char *more) { n++; if (!ok) { bad++; fprintf(o, "  %-18s %c  WRONG, error %lu %s\n", f, w ? 'W' : 'A', GetLastError(), more ? more : ""); fflush(o); } }
#define W2(a, b) MultiByteToWideChar(CP_ACP, 0, a, -1, b, 300)
static void run(const char *d, const char *what)          /* d: the folder, spelled in some way */
{
    char f[300], g[300], t[300], *part; WCHAR wf[300], wg[300], wt[300], *wp; HANDLE h; WIN32_FIND_DATAA fa; WIN32_FIND_DATAW fw; int w, was = bad; DWORD k; const char *sep = strchr(d, '/') ? "/" : "\\";
    form = what; fprintf(o, "%s: %s\n", what, d);
    for (w = 0; w < 2; w++) {
        sprintf(f, "%s%sONE.TXT", d, sep); sprintf(g, "%s%sTWO.TXT", d, sep); W2(f, wf); W2(g, wg); SetLastError(0);
        h = w ? CreateFileW(wf, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL) : CreateFileA(f, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL); say("CreateFile", w, h != INVALID_HANDLE_VALUE, NULL); if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
        h = CreateFileA("C:\\DBLSEP.D\\ONE.TXT", GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, 0, NULL); CloseHandle(h); SetLastError(0);
        k = w ? GetFileAttributesW(wf) : GetFileAttributesA(f); say("GetFileAttributes", w, k != 0xFFFFFFFFUL, NULL); SetLastError(0);
        h = w ? FindFirstFileW(wf, &fw) : FindFirstFileA(f, &fa); say("FindFirstFile", w, h != INVALID_HANDLE_VALUE, NULL); if (h != INVALID_HANDLE_VALUE) FindClose(h); W2(d, wt); SetLastError(0);
        if (!strchr("\\/", d[strlen(d) - 1])) {       /* (with one behind it: an error on Windows NT as well) */
            h = w ? FindFirstFileW(wt, &fw) : FindFirstFileA(d, &fa); say("FindFirstFile, dir", w, h != INVALID_HANDLE_VALUE, NULL); if (h != INVALID_HANDLE_VALUE) FindClose(h); }
        SetLastError(0);
        t[0] = 0; if (w) { wt[0] = 0; k = GetFullPathNameW(wf, 300, wt, &wp); WideCharToMultiByte(CP_ACP, 0, wt, -1, t, 300, NULL, NULL); } else k = GetFullPathNameA(f, 300, t, &part);
        say("GetFullPathName", w, k == 19 && !lstrcmpiA(t, "C:\\DBLSEP.D\\ONE.TXT"), t); SetLastError(0);
        k = w ? CopyFileW(wf, wg, FALSE) : CopyFileA(f, g, FALSE); say("CopyFile", w, k, NULL); CopyFileA("C:\\DBLSEP.D\\ONE.TXT", "C:\\DBLSEP.D\\TWO.TXT", FALSE); SetLastError(0);
        k = w ? DeleteFileW(wf) : DeleteFileA(f); say("DeleteFile", w, k, NULL); DeleteFileA("C:\\DBLSEP.D\\ONE.TXT"); SetLastError(0);
        k = w ? MoveFileW(wg, wf) : MoveFileA(g, f); say("MoveFile", w, k, NULL); DeleteFileA("C:\\DBLSEP.D\\ONE.TXT"); DeleteFileA("C:\\DBLSEP.D\\TWO.TXT"); SetLastError(0);
        sprintf(f, "%s%sSUB", d, sep); W2(f, wf); k = w ? CreateDirectoryW(wf, NULL) : CreateDirectoryA(f, NULL); say("CreateDirectory", w, k, NULL); CreateDirectoryA("C:\\DBLSEP.D\\SUB", NULL); SetLastError(0);
        k = w ? SetCurrentDirectoryW(wf) : SetCurrentDirectoryA(f); say("SetCurrentDirectory", w, k, NULL); if (k) { GetCurrentDirectoryA(300, t); say("GetCurrentDirectory", w, !lstrcmpiA(t, "C:\\DBLSEP.D\\SUB"), t); } SetCurrentDirectoryA("C:\\"); SetLastError(0);
        k = w ? RemoveDirectoryW(wf) : RemoveDirectoryA(f); say("RemoveDirectory", w, k, NULL); RemoveDirectoryA("C:\\DBLSEP.D\\SUB"); W2(d, wf); SetLastError(0);
        t[0] = 0; if (w) { wt[0] = 0; k = GetTempFileNameW(wf, L"ds", 0, wt); WideCharToMultiByte(CP_ACP, 0, wt, -1, t, 300, NULL, NULL); } else k = GetTempFileNameA(d, "ds", 0, t); say("GetTempFileName", w, k && GetFileAttributesA(t) != 0xFFFFFFFFUL, t); DeleteFileA(t); SetLastError(0);
        k = w ? GetShortPathNameW(wf, wt, 300) : GetShortPathNameA(d, t, 300); say("GetShortPathName", w, k && k < 300, NULL);
    }
    if (bad == was) fprintf(o, "  all as with one\n");
}
int main(int c, char **v)
{
    if (c < 2 || !(o = fopen(v[1], "w"))) return 2;
    CreateDirectoryA("C:\\DBLSEP.D", NULL);
    run("C:\\DBLSEP.D", "one separator"); run("C:\\\\DBLSEP.D", "two after the drive"); run("C:\\DBLSEP.D\\", "two in the middle"); run("C:\\\\\\DBLSEP.D\\\\", "three"); run("C:/DBLSEP.D", "with /"); run("C://DBLSEP.D/", "two /");
    RemoveDirectoryA("C:\\DBLSEP.D"); fprintf(o, "%d calls, %d wrong\n", n, bad); fclose(o); return bad != 0;
}
