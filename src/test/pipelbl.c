/*
 * pipelbl.c - a named pipe whose security descriptor has an integrity label
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Chromium's crash reporter makes its pipe with the text below.  Prints what
 * the text became and whether the pipe can be made.  PIPELBL > file
 */
#include <windows.h>
#include <stdio.h>
#include <aclapi.h>
typedef BOOL (WINAPI *CV)(LPCWSTR, DWORD, PSECURITY_DESCRIPTOR *, PULONG);
static int bad, build;
typedef DWORD (WINAPI *BS)(void *, void *, ULONG, void *, ULONG, void *, PSECURITY_DESCRIPTOR, PULONG, PSECURITY_DESCRIPTOR *);
static void one(CV cv, const WCHAR *t, const char *what)
{
    PSECURITY_DESCRIPTOR sd = NULL; ULONG n = 0, i; BYTE *b; HANDLE h; SECURITY_ATTRIBUTES sa; static int k; WCHAR name[64];
    if (!cv(t, 1, &sd, &n)) { printf("%s: no descriptor, error %lu\n", what, GetLastError()); bad++; return; }
    if (build) {                                                  /* as Chromium 126: another one is built from it */
        BS bs = (BS)GetProcAddress(GetModuleHandleA("ADVAPI32.DLL"), "BuildSecurityDescriptorW"); PSECURITY_DESCRIPTOR w = NULL; DWORD e = bs ? bs(NULL, NULL, 0, NULL, 0, NULL, sd, &n, &w) : 127;
        if (e) { printf("%s: BuildSecurityDescriptor, error %lu\n", what, e); bad++; return; }
        sd = w;
    }
    b = (BYTE *)sd; printf("%s: %lu bytes, control %04X:", what, n, *(WORD *)(b + 2)); for (i = 0; i < n && i < 120; i++) printf(" %02X", b[i]); printf("\n");
    sa.nLength = sizeof sa; sa.lpSecurityDescriptor = sd; sa.bInheritHandle = TRUE;
    wsprintfW(name, L"\\\\.\\pipe\\pipelbl%d", k++);
    h = CreateNamedPipeW(name, PIPE_ACCESS_DUPLEX | 0x80000, PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE, 255, 512, 512, 0, &sa);
    if (h == INVALID_HANDLE_VALUE) { printf("  no pipe, error %lu\n", GetLastError()); bad++; } else { printf("  pipe\n"); CloseHandle(h); }
}
int main(void)
{
    CV cv = (CV)GetProcAddress(LoadLibraryA("ADVAPI32.DLL"), "ConvertStringSecurityDescriptorToSecurityDescriptorW");
    if (!cv) { printf("no such function\n"); return 1; }
    one(cv, L"D:(A;;GA;;;SY)(A;;GWGR;;;S-1-15-2-1)S:(ML;;;;;S-1-16-0)", "Chromium");
    one(cv, L"S:(ML;;;;;S-1-16-0)", "label alone");
    one(cv, L"D:(A;;GA;;;WD)", "no label");
    build = 1; one(cv, L"D:(A;;GA;;;SY)(A;;GWGR;;;S-1-15-2-1)S:(ML;;;;;S-1-16-0)", "built from Chromium's");
    printf("%d wrong\n", bad); return bad;
}
