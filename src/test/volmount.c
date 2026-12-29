/* volmount.c - lock, dismount and raw writing of a volume, as disk tools do it.  VOLMOUNT X: out.txt.  Sector 0 is read and
 * the same bytes are written back; use a test volume.  GPL-2.0 */
#include <windows.h>
#include <stdio.h>
static HANDLE h; static char root[8];
static void ctl(const char *t, DWORD c) { DWORD g = 0; BOOL ok; SetLastError(0); ok = DeviceIoControl(h, c, NULL, 0, NULL, 0, &g, NULL); printf("  %s: %d err %lu\n", t, ok, ok ? 0 : GetLastError()); }
static void look(void) { DWORD a = 0, m = 0, f = 0; char fs[20] = "", v[40] = ""; BOOL ok; SetLastError(0); ok = GetVolumeInformationA(root, v, 40, &a, &m, &f, fs, 20); printf("  volume: %d err %lu %s %s\n", ok, ok ? 0 : GetLastError(), v, fs); }
static void op(char d) { char n[16]; wsprintfA(n, "\\\\.\\%c:", d); h = CreateFileA(n, GENERIC_READ | GENERIC_WRITE, 3, NULL, OPEN_EXISTING, 0, NULL); printf(" open %s: %d err %lu\n", n, h != INVALID_HANDLE_VALUE, h != INVALID_HANDLE_VALUE ? 0 : GetLastError()); }
static void wr(void) { static BYTE b[512]; DWORD g = 0; BOOL ok; SetFilePointer(h, 0, NULL, FILE_BEGIN); ok = ReadFile(h, b, 512, &g, NULL); printf("  read %d (%lu) %.8s", ok, g, b + 3); SetFilePointer(h, 0, NULL, FILE_BEGIN); SetLastError(0); ok = WriteFile(h, b, 512, &g, NULL); printf(", write back %d err %lu\n", ok, ok ? 0 : GetLastError()); }
#define L 0x90018
#define U 0x9001C
#define D 0x90020
int main(int c, char **a)
{
    char d = a[1][0], f[20]; HANDLE x; if (c > 2) freopen(a[2], "w", stdout); wsprintfA(root, "%c:\\", d);
    printf("A nothing open\n"); look(); op(d); ctl("dismount", D); ctl("lock", L); wr(); ctl("dismount", D); ctl("lock", L); wr(); ctl("unlock", U); CloseHandle(h); look();
    printf("B lock, dismount, unlock\n"); op(d); ctl("lock", L); ctl("dismount", D); ctl("unlock", U); ctl("lock", L); ctl("unlock", U); CloseHandle(h); look();
    printf("C a file is open\n"); wsprintfA(f, "%c:\\VOLMOUNT.TMP", d); x = CreateFileA(f, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_FLAG_DELETE_ON_CLOSE, NULL); printf(" file %d\n", x != INVALID_HANDLE_VALUE);
    op(d); ctl("lock", L); ctl("dismount", D); ctl("lock", L); CloseHandle(h); { DWORD g; printf(" the file: write %d", WriteFile(x, "x", 1, &g, NULL)); printf(" err %lu\n", GetLastError()); } CloseHandle(x); look();
    return 0;
}
