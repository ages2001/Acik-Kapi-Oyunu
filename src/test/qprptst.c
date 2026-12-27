/*
 * qprptst.c - RetroExtender probe: what a disk answers to IOCTL_STORAGE_QUERY_PROPERTY
 * by the Retro Driver Consortium (initial development: ages2001) - GPL-2.0
 *
 *   QPRPTST output-file
 *
 * The first eight physical drives and the drives A: to F:, properties 0 to 13
 * (0 the device, 1 its adapter, 6 the size of its sectors, 7 seek penalty, 8 TRIM).
 * Before Windows Vista a driver knows the first ones; what it says to the
 * others, and whether it says anything at all, differs.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv)
{
    static BYTE b[1024]; FILE *f; int i, p, k; char n[32]; HANDLE h; DWORD q[3], r, e, g[6]; BOOL ok;
    if (argc < 2 || !(f = fopen(argv[1], "w"))) return 2;
    SetErrorMode(SEM_FAILCRITICALERRORS);                      /* (no box for an empty drive) */
    fprintf(f, "QPRPTST  host GetVersion=0x%08lx\n", (unsigned long)GetVersion());
    for (i = 0; i < 14; i++) {
        if (i < 8) sprintf(n, "\\\\.\\PhysicalDrive%d", i); else sprintf(n, "\\\\.\\%c:", 'A' + i - 8);
        h = CreateFileA(n, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
        if (h == INVALID_HANDLE_VALUE) { if ((e = GetLastError()) != 2) fprintf(f, "%s: not opened, error %lu\n", n, (unsigned long)e); continue; }
        r = 0; memset(g, 0, sizeof g); ok = DeviceIoControl(h, 0x00070000UL, NULL, 0, g, sizeof g, &r, NULL); e = GetLastError();
        fprintf(f, "%s: geometry %d (error %lu), %lu bytes a sector\n", n, ok, (unsigned long)(ok ? 0 : e), (unsigned long)g[5]);
        for (p = 0; p < 14; p++) {
            q[0] = (DWORD)p; q[1] = 0; q[2] = 0; r = 0xEEEEEEEEUL; memset(b, 0xEE, sizeof b); SetLastError(0);
            ok = DeviceIoControl(h, 0x002D1400UL, q, sizeof q, b, p == 6 ? 28 : sizeof b, &r, NULL); e = GetLastError();
            fprintf(f, "  %2d: %d error %lu bytes %ld", p, ok, (unsigned long)e, (long)r);
            if (ok) for (k = 0; k < 7; k++) fprintf(f, " %08lx", (unsigned long)((DWORD *)b)[k]);
            fprintf(f, "\n");
        }
        CloseHandle(h); fflush(f);
    }
    fprintf(f, "end\n"); fclose(f); return 0;
}
