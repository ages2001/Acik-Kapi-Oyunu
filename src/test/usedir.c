/*
 * usedir.c - a folder goes although one of RetroExtender's DLLs in it is still loaded (Chrome's uninstaller)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   USEDIR             makes C:\UDIR\SUB.  Run it through REXLDR (Windows NT; 9x does not move a DLL that is loaded).
 */
#include <windows.h>
#include <stdio.h>
static int bad;
static void is(const char *t, int ok) { DWORD e = GetLastError(); if (!ok) bad++; printf("  %-60s %s (%lu)\n", t, ok ? "right" : "WRONG", ok ? 0 : e); }
static void put(const char *f) { HANDLE h = CreateFileA(f, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL); DWORD n; WriteFile(h, "x", 1, &n, NULL); CloseHandle(h); }
static DWORD WINAPI letgo(LPVOID h) { Sleep(1000); CloseHandle((HANDLE)h); return 0; }
int main(void)
{
    char s[MAX_PATH]; HMODULE m;
    CreateDirectoryA("C:\\UDIR", NULL); CreateDirectoryA("C:\\UDIR\\SUB", NULL); CreateDirectoryA("C:\\UDIR\\_REX", NULL); CreateDirectoryA("C:\\UDIR\\SUB\\_REX", NULL); put("C:\\UDIR\\_REX\\REXBASE.INI");
    GetSystemDirectoryA(s, MAX_PATH - 16); lstrcatA(s, "\\version.dll");
    is("a DLL is there", CopyFileA(s, "C:\\UDIR\\SUB\\REXWRT.DLL", FALSE)); m = LoadLibraryA("C:\\UDIR\\SUB\\REXWRT.DLL"); is("... and loaded", m != NULL);
    put("C:\\UDIR\\MINE.TXT"); is("the inner folder goes", RemoveDirectoryA("C:\\UDIR\\SUB")); is("... and is not there any more", GetFileAttributesA("C:\\UDIR\\SUB") == 0xFFFFFFFFUL);
    is("the outer one has a file of its own: it stays", !RemoveDirectoryA("C:\\UDIR") && GetLastError() == ERROR_DIR_NOT_EMPTY); is("... with REX's folder", GetFileAttributesA("C:\\UDIR\\_REX") != 0xFFFFFFFFUL);
    DeleteFileA("C:\\UDIR\\MINE.TXT"); is("without that file it goes", RemoveDirectoryW(L"C:\\UDIR")); if (m) is("the DLL still works", GetProcAddress(m, "VerQueryValueA") != NULL);
    {   /* the same by the folder's handle (SetFileInformationByHandle, FileDispositionInfo) */
        typedef BOOL (WINAPI *P)(HANDLE, int, void *, DWORD); P f = (P)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "SetFileInformationByHandle"); HANDLE h; BYTE yes = 1;
        CreateDirectoryA("C:\\UDIR", NULL); CreateDirectoryA("C:\\UDIR\\_REX", NULL); put("C:\\UDIR\\_REX\\OLD.EXE"); put("C:\\UDIR\\GONE.EXE"); put("C:\\UDIR\\_REX\\GONE.EXE");
        h = CreateFileA("C:\\UDIR\\GONE.EXE", DELETE | GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); is("a file marked for deletion", h != INVALID_HANDLE_VALUE && f && f(h, 4, &yes, 1)); CloseHandle(h);
        is("... it is gone", GetFileAttributesA("C:\\UDIR\\GONE.EXE") == 0xFFFFFFFFUL); is("... and what REX kept of it", GetFileAttributesA("C:\\UDIR\\_REX\\GONE.EXE") == 0xFFFFFFFFUL);
        put("C:\\UDIR\\MINE.TXT"); h = CreateFileA("C:\\UDIR", DELETE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0x02000000, NULL); is("with a file of its own the folder stays", f && !f(h, 4, &yes, 1) && GetLastError() == ERROR_DIR_NOT_EMPTY); CloseHandle(h); is("... and the file", DeleteFileA("C:\\UDIR\\MINE.TXT")); is("a DLL again", CopyFileA(s, "C:\\UDIR\\REXWRT.DLL", FALSE));
        h = CreateFileA("C:\\UDIR", DELETE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0x02000000 /* FILE_FLAG_BACKUP_SEMANTICS */, NULL); is("the folder is opened", h != INVALID_HANDLE_VALUE);
        is("removed by its handle", f && f(h, 4, &yes, 1)); CloseHandle(h); is("... and is not there any more", GetFileAttributesA("C:\\UDIR") == 0xFFFFFFFFUL);
    }
    {   /* one file: REX's DLL while it is loaded; a DLL of the program's own stays, as Windows does it */
        HMODULE d; CreateDirectoryA("C:\\UDIR", NULL); CopyFileA(s, "C:\\UDIR\\REXWRT.DLL", FALSE); CopyFileA(s, "C:\\UDIR\\MINE.DLL", FALSE);
        d = LoadLibraryA("C:\\UDIR\\REXWRT.DLL"); m = LoadLibraryA("C:\\UDIR\\MINE.DLL"); is("two DLLs, loaded", d && m);
        is("REX's is deleted all the same", DeleteFileW(L"C:\\UDIR\\REXWRT.DLL")); is("... and is not there any more", GetFileAttributesA("C:\\UDIR\\REXWRT.DLL") == 0xFFFFFFFFUL);
        is("the program's own is not", !DeleteFileW(L"C:\\UDIR\\MINE.DLL") && GetLastError() == ERROR_ACCESS_DENIED); if (m) FreeLibrary(m); is("... only when it is free", DeleteFileA("C:\\UDIR\\MINE.DLL")); RemoveDirectoryA("C:\\UDIR");
    }
    {   /* REX's DLL that is being copied there at this moment (nobody else may open it); a file of the program's own is refused at once */
        HANDLE h; DWORD id, t; CreateDirectoryA("C:\\UDIR", NULL); CopyFileA(s, "C:\\UDIR\\REXWRT.DLL", FALSE); put("C:\\UDIR\\MINE.TXT");
        h = CreateFileA("C:\\UDIR\\REXWRT.DLL", GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL); CloseHandle(CreateThread(NULL, 0, letgo, (LPVOID)h, 0, &id));
        t = GetTickCount(); is("REX's DLL, still being written: deleted when that is done", DeleteFileA("C:\\UDIR\\REXWRT.DLL")); printf("  after %lu ms\n", GetTickCount() - t);
        h = CreateFileA("C:\\UDIR\\MINE.TXT", GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL); t = GetTickCount();
        is("the program's own, open: refused at once (32)", !DeleteFileA("C:\\UDIR\\MINE.TXT") && GetLastError() == ERROR_SHARING_VIOLATION && GetTickCount() - t < 900); CloseHandle(h); DeleteFileA("C:\\UDIR\\MINE.TXT"); RemoveDirectoryA("C:\\UDIR");
    }
    printf("%d wrong\n", bad); return bad;
}
