/* pipels: all named pipes with their instance counts, and all processes */
#include <windows.h>
#include <stdio.h>
typedef struct { USHORT L, M; PWSTR B; } US;
typedef struct { ULONG Length; HANDLE Root; US *Name; ULONG Attr; void *Sd, *Qos; } OA;
typedef struct { LONG st; ULONG info; } IOS;
typedef LONG (NTAPI *NOF)(HANDLE *, ULONG, OA *, IOS *, ULONG, ULONG);
typedef LONG (NTAPI *NQD)(HANDLE, HANDLE, void *, void *, IOS *, void *, ULONG, ULONG, BOOLEAN, US *, BOOLEAN);
typedef LONG (NTAPI *NQS)(ULONG, void *, ULONG, ULONG *);
static BYTE b[65536];
int main(void)
{
    US u; OA a; IOS io; HANDLE h; LONG r; WCHAR *s = L"\\DosDevices\\PIPE\\"; int first = 1; ULONG l; BYTE *p;
    HMODULE n = GetModuleHandleA("NTDLL"); NOF of = (NOF)GetProcAddress(n, "NtOpenFile"); NQD qd = (NQD)GetProcAddress(n, "NtQueryDirectoryFile"); NQS qs = (NQS)GetProcAddress(n, "NtQuerySystemInformation");
    u.B = s; u.L = (USHORT)(lstrlenW(s) * 2); u.M = (USHORT)(u.L + 2); ZeroMemory(&a, sizeof a); a.Length = sizeof a; a.Name = &u; a.Attr = 0x40;
    r = of(&h, 0x100001, &a, &io, 3, 0x20); if (r < 0) { printf("open %08lx\n", r); return 1; }
    for (;;) {
        WCHAR w[100]; r = qd(h, 0, 0, 0, &io, b, sizeof b, 1, TRUE, NULL, (BOOLEAN)first); first = 0; if (r < 0) break;
        l = *(ULONG *)(b + 60); memcpy(w, b + 64, l > 190 ? 190 : l); w[(l > 190 ? 190 : l) / 2] = 0;
        printf("%-50ls instances %ld max %ld\n", w, *(LONG *)(b + 40), *(LONG *)(b + 48));
    }
    r = qs(5, b, sizeof b, &l); printf("processes %08lx\n", r);
    for (p = b; r >= 0;) { US *nm = (US *)(p + 56); printf("  pid %lu parent %lu threads %lu handles? %ls\n", *(ULONG *)(p + 68), *(ULONG *)(p + 72), *(ULONG *)(p + 4), nm->B ? nm->B : L"(none)"); if (!*(ULONG *)p) break; p += *(ULONG *)p; }
    fflush(stdout); ExitProcess(0); return 0;
}
