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
int main(void)
{
    char s[MAX_PATH]; HMODULE m;
    CreateDirectoryA("C:\\UDIR", NULL); CreateDirectoryA("C:\\UDIR\\SUB", NULL); CreateDirectoryA("C:\\UDIR\\_REX", NULL); CreateDirectoryA("C:\\UDIR\\SUB\\_REX", NULL); put("C:\\UDIR\\_REX\\REXBASE.INI");
    GetSystemDirectoryA(s, MAX_PATH - 16); lstrcatA(s, "\\version.dll");
    is("a DLL is there", CopyFileA(s, "C:\\UDIR\\SUB\\REXWRT.DLL", FALSE)); m = LoadLibraryA("C:\\UDIR\\SUB\\REXWRT.DLL"); is("... and loaded", m != NULL);
    put("C:\\UDIR\\MINE.TXT"); is("the inner folder goes", RemoveDirectoryA("C:\\UDIR\\SUB")); is("... and is not there any more", GetFileAttributesA("C:\\UDIR\\SUB") == 0xFFFFFFFFUL);
    is("the outer one has a file of its own: it stays", !RemoveDirectoryA("C:\\UDIR") && GetLastError() == ERROR_DIR_NOT_EMPTY); is("... with REX's folder", GetFileAttributesA("C:\\UDIR\\_REX") != 0xFFFFFFFFUL);
    DeleteFileA("C:\\UDIR\\MINE.TXT"); is("without that file it goes", RemoveDirectoryW(L"C:\\UDIR")); if (m) is("the DLL still works", GetProcAddress(m, "VerQueryValueA") != NULL);
    printf("%d wrong\n", bad); return bad;
}
