/* volnoacc.c - RetroExtender probe: questions to a volume handle that was opened without data rights.  volnoacc X: [first [last]]
 * by the Retro Driver Consortium (initial development: ages2001)
 * Windows NT 3.1 hands some of them to NTFS, which does not know the handle: STOP 0x24.  So each step is written to
 * VOLNOACC.TXT (write-through) BEFORE it is done.  Use a test machine.  Changes nothing on the volume. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
typedef LONG (WINAPI *Q5)(HANDLE, PVOID, PVOID, ULONG, int); typedef LONG (WINAPI *QO)(HANDLE, int, PVOID, ULONG, PULONG);
static HANDLE f; static void w(const char *s) { DWORD g; WriteFile(f, s, strlen(s), &g, NULL); }
int main(int c, char **v)
{
    static const char *nm[] = { "GetFileType", "GetFileSize", "GetFileTime", "GetFileInformationByHandle", "SetFilePointer begin", "SetFilePointer end", "LockFile", "FlushFileBuffers", "NtQueryObject basic", "NtQueryVolumeInformationFile device",
        "NtQueryVolumeInformationFile volume", "NtQueryInformationFile standard", "NtQueryInformationFile position", "NtQueryInformationFile name", "NtQueryObject type", "NtQueryObject name", "ReadFile", "SetEndOfFile", "FSCTL unlock", "disk geometry" };
    int i, a = c > 2 ? atoi(v[2]) : 0, z = c > 3 ? atoi(v[3]) : 19; char n[16], t[200]; HMODULE nt = GetModuleHandleA("NTDLL.DLL"); QO qo = (QO)GetProcAddress(nt, "NtQueryObject");
    Q5 qv = (Q5)GetProcAddress(nt, "NtQueryVolumeInformationFile"), qi = (Q5)GetProcAddress(nt, "NtQueryInformationFile"); static BYTE b[2048]; DWORD io[2], g, hi; LONG s; BY_HANDLE_FILE_INFORMATION bi; FILETIME x, y, k; HANDLE h;
    f = CreateFileA("VOLNOACC.TXT", GENERIC_WRITE, FILE_SHARE_READ, NULL, OPEN_ALWAYS, FILE_FLAG_WRITE_THROUGH, NULL); if (f == INVALID_HANDLE_VALUE || c < 2) return 2;
    SetFilePointer(f, 0, NULL, FILE_END); sprintf(n, "%c:\\", v[1][0]); GetFileAttributesA(n); FindClose(FindFirstFileA((sprintf(t, "%c:\\*.*", v[1][0]), t), (WIN32_FIND_DATAA *)b));     /* mounted */
    sprintf(n, "\\\\.\\%c:", v[1][0]); h = CreateFileA(n, 0, 3, NULL, OPEN_EXISTING, 0, NULL); sprintf(t, "%s handle %d\r\n", n, h != INVALID_HANDLE_VALUE); w(t);
    for (i = a; i <= z; i++) {
        sprintf(t, "%2d %s: ", i, nm[i]); w(t); s = 0; SetLastError(0); io[0] = io[1] = 0; memset(b, 0, sizeof b);
        switch (i) {
        case 0: s = GetFileType(h); break; case 1: s = GetFileSize(h, &hi); break; case 2: s = GetFileTime(h, &x, &y, &k); break; case 3: s = GetFileInformationByHandle(h, &bi); break;
        case 4: s = SetFilePointer(h, 512, NULL, FILE_BEGIN); break; case 5: s = SetFilePointer(h, 0, NULL, FILE_END); break; case 6: s = LockFile(h, 0, 0, 1, 0); break; case 7: s = FlushFileBuffers(h); break;
        case 8: s = qo(h, 0, b, 56, &g); break; case 9: s = qv(h, io, b, 8, 4); break; case 10: s = qv(h, io, b, 512, 1); break; case 11: s = qi(h, io, b, 24, 5); break;
        case 12: s = qi(h, io, b, 8, 14); break; case 13: s = qi(h, io, b, 600, 9); break; case 14: s = qo(h, 2, b, 1024, &g); break; case 15: s = qo(h, 1, b, 600, &g); break;
        case 16: s = ReadFile(h, b, 512, &g, NULL); break; case 17: s = SetEndOfFile(h); break; case 18: s = DeviceIoControl(h, 0x9001C, NULL, 0, NULL, 0, &g, NULL); break; case 19: s = DeviceIoControl(h, 0x70000, NULL, 0, b, 24, &g, NULL); break; }
        g = GetLastError(); sprintf(t, "%08lX error %lu\r\n", s, g); w(t);
    }
    w("end\r\n"); return 0;
}
