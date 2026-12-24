/* nptest: WaitNamedPipe on pipes that do not exist, and their directory */
#include <windows.h>
#include <stdio.h>
typedef struct { USHORT L, M; PWSTR B; } US;
typedef struct { ULONG Length; HANDLE Root; US *Name; ULONG Attr; void *Sd, *Qos; } OA;
typedef struct { LONG st; ULONG info; } IOS;
typedef LONG (NTAPI *NOF)(HANDLE *, ULONG, OA *, IOS *, ULONG, ULONG);
typedef LONG (NTAPI *NQD)(HANDLE, HANDLE, void *, void *, IOS *, void *, ULONG, ULONG, BOOLEAN, US *, BOOLEAN);
static void us(US *u, WCHAR *s) { u->B = s; u->L = (USHORT)(lstrlenW(s) * 2); u->M = (USHORT)(u->L + 2); }
static LONG look(WCHAR *nm, ULONG cls)
{
    static BYTE b[8192]; US u, p; OA a; IOS io; HANDLE h; LONG r;
    HMODULE n = GetModuleHandleA("NTDLL"); NOF of = (NOF)GetProcAddress(n, "NtOpenFile"); NQD qd = (NQD)GetProcAddress(n, "NtQueryDirectoryFile");
    us(&u, L"\\DosDevices\\PIPE\\"); ZeroMemory(&a, sizeof a); a.Length = sizeof a; a.Name = &u; a.Attr = 0x40;
    r = of(&h, 0x100001, &a, &io, 3, 0x20); printf("open dir %08lx\n", r);
    if (r < 0) return r;
    us(&p, nm); r = qd(h, 0, 0, 0, &io, b, sizeof b, cls, TRUE, &p, TRUE);
    printf("query class %lu: %08lx info %lu\n", cls, r, io.info);
    if (r >= 0) { ULONG l; WCHAR w[80]; if (cls == 1) { l = *(ULONG *)(b + 60); memcpy(w, b + 64, l > 150 ? 150 : l); } else { l = *(ULONG *)(b + 8); memcpy(w, b + 12, l > 150 ? 150 : l); } w[l / 2] = 0; printf("  name '%ls'\n", w); }
    CloseHandle(h); return r;
}
static DWORD WINAPI forever(void *p) { DWORD t = GetTickCount(); BOOL r = WaitNamedPipeA("\\\\.\\pipe\\NOSUCH2", NMPWAIT_WAIT_FOREVER); printf("forever returned %d err %lu after %lu ms\n", r, GetLastError(), GetTickCount() - t); return 0; }
int main(void)
{
    DWORD t = GetTickCount(), i; BOOL r; HANDLE h; WIN32_FIND_DATAA fd;
    r = WaitNamedPipeA("\\\\.\\pipe\\NOSUCH", 1500); printf("wait 1500: %d err %lu after %lu ms\n", r, GetLastError(), GetTickCount() - t);
    t = GetTickCount(); r = WaitNamedPipeA("\\\\.\\pipe\\NOSUCH", 0); printf("wait default: %d err %lu after %lu ms\n", r, GetLastError(), GetTickCount() - t);
    h = CreateThread(NULL, 0, forever, NULL, 0, &i); if (WaitForSingleObject(h, 4000)) printf("forever still waits after 4 s\n");
    look(L"NOSUCH", 1); look(L"NOSUCH", 12); look(L"lsarpc", 1); look(L"LSARPC", 1); look(L"lsarpc", 12); look(L"*", 1);
    h = CreateNamedPipeA("\\\\.\\pipe\\lrpc\\{12-34}", PIPE_ACCESS_DUPLEX, 0, 2, 512, 512, 100, NULL); printf("pipe %p err %lu\n", h, GetLastError());
    look(L"lrpc\\{12-34}", 1); look(L"LRPC\\{12-34}", 1);
    h = FindFirstFileA("\\\\.\\pipe\\*", &fd); printf("FindFirstFile %p err %lu %s\n", h, GetLastError(), h != INVALID_HANDLE_VALUE ? fd.cFileName : "");
    fflush(stdout); ExitProcess(0); return 0;
}
