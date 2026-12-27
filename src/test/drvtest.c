/*
 * drvtest.c - RetroExtender probe: a program's own kernel driver
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * DRVTEST output-file driver.sys service-name [device-name]
 *
 * Installs driver.sys as a kernel driver service the way CPU-Z or ImDisk
 * do (CreateServiceW, StartServiceA), opens \\.\device-name when given,
 * asks DRVPROBE.SYS (IOCTL 0x222000) for its checks when that is the driver,
 * then stops and deletes the service.  Writes what each step answers.
 * Under REXLDR, REXSHIM binds the driver to REXK.SYS first where the system
 * lacks what it imports (REXLDR /PREPSYS).
 */
#include <windows.h>
#include <stdio.h>

int main(int argc, char **argv)
{
    FILE *o; SC_HANDLE m, s; WCHAR wpath[MAX_PATH], wname[64]; char full[MAX_PATH], *fp; BOOL ok; SERVICE_STATUS st;
    if (argc < 4 || (o = fopen(argv[1], "w")) == NULL) return 2;
    fprintf(o, "DRVTEST version %08lx\n", GetVersion());
    GetFullPathNameA(argv[2], MAX_PATH, full, &fp);
    MultiByteToWideChar(CP_ACP, 0, full, -1, wpath, MAX_PATH);
    MultiByteToWideChar(CP_ACP, 0, argv[3], -1, wname, 64);
    m = OpenSCManagerA(NULL, NULL, SC_MANAGER_ALL_ACCESS);
    fprintf(o, "OpenSCManager=%p err=%lu\n", (void *)m, GetLastError());
    if (!m) { fclose(o); return 1; }
    s = OpenServiceA(m, argv[3], SERVICE_ALL_ACCESS);
    if (s) { ControlService(s, SERVICE_CONTROL_STOP, &st); DeleteService(s); CloseServiceHandle(s); fprintf(o, "old service removed\n"); }
    s = CreateServiceW(m, wname, wname, SERVICE_ALL_ACCESS, SERVICE_KERNEL_DRIVER, SERVICE_DEMAND_START,
                       SERVICE_ERROR_IGNORE, wpath, NULL, NULL, NULL, NULL, NULL);
    fprintf(o, "CreateServiceW(%s)=%p err=%lu\n", full, (void *)s, GetLastError());
    if (s) {
        CloseServiceHandle(s);
        s = OpenServiceA(m, argv[3], SERVICE_ALL_ACCESS);
        SetLastError(0);
        ok = StartServiceA(s, 0, NULL);
        fprintf(o, "StartServiceA=%d err=%lu\n", ok, GetLastError()); fflush(o);
        if (ok && argc > 4) {
            char dev[96]; HANDLE d;
            sprintf(dev, "\\\\.\\%s", argv[4]);
            d = CreateFileA(dev, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
            fprintf(o, "CreateFile(%s)=%p err=%lu\n", dev, (void *)d, GetLastError());
            if (d != INVALID_HANDLE_VALUE) {
                static char out[2048]; DWORD pid = GetCurrentProcessId(), got = 0;
                memcpy(out, &pid, 4);
                ok = DeviceIoControl(d, 0x00222000, out, 4, out, sizeof out, &got, NULL);
                fprintf(o, "DeviceIoControl(0x222000)=%d got=%lu err=%lu\n", ok, got, GetLastError());
                if (ok && got > 1) { out[sizeof out - 1] = 0; fputs(out, o); }
                CloseHandle(d);
            }
        }
        { BOOL k = ControlService(s, SERVICE_CONTROL_STOP, &st); fprintf(o, "ControlService(STOP)=%d err=%lu\n", k, GetLastError()); fflush(o); }
        ok = DeleteService(s);
        fprintf(o, "DeleteService=%d err=%lu\n", ok, GetLastError());
        CloseServiceHandle(s);
    }
    CloseServiceHandle(m);
    fclose(o);
    return 0;
}
