/* oldntfs.c - RetroExtender probe: locks a volume as disk tools do.  oldntfs X: [seconds]
 * by the Retro Driver Consortium (initial development: ages2001)
 * An NTFS volume of the old kind: with write rights REX asks first ("No": error 5, nothing locked); read-only is not asked.
 * Writes nothing to the volume; results in OLDNTFS.TXT next to the program's current directory. */
#include <windows.h>
#include <stdio.h>
int main(int c, char **v)
{
    char n[16]; HANDLE h; DWORD g, i, t; BOOL r; FILE *f = fopen("OLDNTFS.TXT", "w"); DWORD acc[3] = { GENERIC_READ, GENERIC_READ | GENERIC_WRITE, GENERIC_READ | GENERIC_WRITE };
    if (c < 2 || !f) return 2;
    sprintf(n, "\\\\.\\%c:", v[1][0]);
    for (i = 0; i < 3; i++) {
        h = CreateFileA(n, acc[i], FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
        if (h == INVALID_HANDLE_VALUE) { fprintf(f, "%lu open error %lu\n", i, GetLastError()); fflush(f); continue; }
        t = GetTickCount(); SetLastError(0); r = DeviceIoControl(h, 0x00090018, NULL, 0, NULL, 0, &g, NULL);
        fprintf(f, "%lu %s lock %d error %lu after %lu ms\n", i, i ? "read+write" : "read only ", r, r ? 0 : GetLastError(), GetTickCount() - t); fflush(f);
        if (r) DeviceIoControl(h, 0x0009001C, NULL, 0, NULL, 0, &g, NULL);
        CloseHandle(h);
    }
    fprintf(f, "end\n"); fclose(f); return 0;
}
