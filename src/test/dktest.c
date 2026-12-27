/*
 * dktest.c - RetroExtender probe: raw disk access on Windows 9x and NT
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * DKTEST output-file
 *
 * Windows NT: opens \\.\PhysicalDrive0..3 and \\.\C:, reads sector 0 and
 * asks the geometry / length / layout / device number IOCTLs.
 * Windows 9x: what VWIN32 offers for whole disks -
 *   DIOC 4 (Int 13h): AH=08h drive parameters, AH=41h extensions present,
 *                     AH=48h extended parameters, AH=02h CHS read of
 *                     sector 0, AH=42h extended read of sector 0
 *   DIOC 1 (Int 21h IOCTL) 440Dh CL=60h/61h on drive C:
 *   DIOC 2 (Int 25h) absolute read of logical sector 0 of C:
 * and through the REXSHIM.DLL named on the command line (optional) the
 * same "\\.\PhysicalDriveN" calls a program makes.  Writes every result.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

typedef struct { DWORD ebx, edx, ecx, eax, edi, esi, flags; } DIOCR;
static FILE *out;
static BYTE sec[4096];

static void dump(const char *what, const BYTE *b, int n)
{
    int i;
    fprintf(out, "  %s:", what);
    for (i = 0; i < n; i++) fprintf(out, " %02X", b[i]);
    fprintf(out, "\n");
}
static BOOL dioc(HANDLE vw, DWORD code, DIOCR *r)
{
    DWORD cb = 0;
    r->flags = 1;                                    /* carry set: "failed" unless the call clears it */
    return DeviceIoControl(vw, code, r, sizeof *r, r, sizeof *r, &cb, NULL);
}

static void nt_disk(const char *name)
{
    HANDLE h; DWORD got = 0; BYTE b[1024];
    h = CreateFileA(name, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    fprintf(out, "%s: handle %p err %lu\n", name, h, h == INVALID_HANDLE_VALUE ? GetLastError() : 0UL);
    if (h == INVALID_HANDLE_VALUE) return;
    if (ReadFile(h, sec, 512, &got, NULL)) { fprintf(out, "  read %lu\n", got); dump("bytes 0-15", sec, 16); dump("510-511", sec + 510, 2); }
    else fprintf(out, "  read failed %lu\n", GetLastError());
    if (DeviceIoControl(h, 0x00070000UL, NULL, 0, b, sizeof b, &got, NULL))
        fprintf(out, "  GET_DRIVE_GEOMETRY cyl %lu type %lu tpc %lu spt %lu bps %lu\n", *(DWORD *)b, *(DWORD *)(b + 8),
                *(DWORD *)(b + 12), *(DWORD *)(b + 16), *(DWORD *)(b + 20));
    else fprintf(out, "  GET_DRIVE_GEOMETRY err %lu\n", GetLastError());
    if (DeviceIoControl(h, 0x0007405CUL, NULL, 0, b, sizeof b, &got, NULL))
        fprintf(out, "  GET_LENGTH_INFO %lu:%lu\n", *(DWORD *)(b + 4), *(DWORD *)b);
    else fprintf(out, "  GET_LENGTH_INFO err %lu\n", GetLastError());
    if (DeviceIoControl(h, 0x002D1080UL, NULL, 0, b, sizeof b, &got, NULL))
        fprintf(out, "  STORAGE_GET_DEVICE_NUMBER type %lu num %lu part %ld\n", *(DWORD *)b, *(DWORD *)(b + 4), *(LONG *)(b + 8));
    else fprintf(out, "  STORAGE_GET_DEVICE_NUMBER err %lu\n", GetLastError());
    if (DeviceIoControl(h, 0x0007400CUL, NULL, 0, b, sizeof b, &got, NULL))
        fprintf(out, "  GET_DRIVE_LAYOUT count %lu sig %08lX\n", *(DWORD *)b, *(DWORD *)(b + 4));
    else fprintf(out, "  GET_DRIVE_LAYOUT err %lu\n", GetLastError());
    if (DeviceIoControl(h, 0x00070050UL, NULL, 0, b, sizeof b, &got, NULL))
        fprintf(out, "  GET_DRIVE_LAYOUT_EX style %lu count %lu (%lu bytes)\n", *(DWORD *)b, *(DWORD *)(b + 4), got);
    else fprintf(out, "  GET_DRIVE_LAYOUT_EX err %lu\n", GetLastError());
    CloseHandle(h);
}

int main(int argc, char **argv)
{
    int d;
    if (argc < 2) return 2;
    out = fopen(argv[1], "w");
    if (!out) return 3;
    fprintf(out, "GetVersion=%08lX\n", GetVersion());
    if (argc > 2) {                                  /* through REXSHIM: the program's view */
        HMODULE m = LoadLibraryA(argv[2]);
        typedef HANDLE (WINAPI *CF)(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
        typedef BOOL (WINAPI *RF)(HANDLE, LPVOID, DWORD, LPDWORD, LPOVERLAPPED);
        typedef BOOL (WINAPI *DI)(HANDLE, DWORD, LPVOID, DWORD, LPVOID, DWORD, LPDWORD, LPOVERLAPPED);
        typedef BOOL (WINAPI *CH)(HANDLE);
        typedef DWORD (WINAPI *SP)(HANDLE, LONG, PLONG, DWORD);
        CF cf = m ? (CF)GetProcAddress(m, "CreateFileA") : NULL;
        RF rf = m ? (RF)GetProcAddress(m, "ReadFile") : NULL;
        DI di = m ? (DI)GetProcAddress(m, "DeviceIoControl") : NULL;
        CH ch = m ? (CH)GetProcAddress(m, "CloseHandle") : NULL;
        SP sp = m ? (SP)GetProcAddress(m, "SetFilePointer") : NULL;
        fprintf(out, "%s: %p CreateFileA %p ReadFile %p DeviceIoControl %p SetFilePointer %p\n", argv[2], m, cf, rf, di, sp);
        if (cf && rf && di && ch) {
            for (d = 0; d < 4; d++) {
                char nm[32]; HANDLE h; DWORD got = 0; BYTE b[1024];
                wsprintfA(nm, "\\\\.\\PhysicalDrive%d", d);
                h = cf(nm, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
                fprintf(out, "REXSHIM %s: %p err %lu\n", nm, h, h == INVALID_HANDLE_VALUE ? GetLastError() : 0UL);
                if (h == INVALID_HANDLE_VALUE) continue;
                if (rf(h, sec, 512, &got, NULL)) { fprintf(out, "  read %lu\n", got); dump("bytes 0-15", sec, 16); dump("446-461", sec + 446, 16); dump("510-511", sec + 510, 2); }
                else fprintf(out, "  read failed %lu\n", GetLastError());
                if (sp) {
                    LONG hi = 0; DWORD lo = sp(h, 512, &hi, FILE_BEGIN);
                    fprintf(out, "  SetFilePointer(512) = %lu err %lu\n", lo, GetLastError());
                    if (rf(h, sec, 512, &got, NULL)) { fprintf(out, "  read@512 %lu\n", got); dump("bytes 0-15", sec, 16); }
                }
                if (di(h, 0x00070000UL, NULL, 0, b, sizeof b, &got, NULL))
                    fprintf(out, "  GEOMETRY cyl %lu type %lu tpc %lu spt %lu bps %lu\n", *(DWORD *)b, *(DWORD *)(b + 8),
                            *(DWORD *)(b + 12), *(DWORD *)(b + 16), *(DWORD *)(b + 20));
                else fprintf(out, "  GEOMETRY err %lu\n", GetLastError());
                if (di(h, 0x0007405CUL, NULL, 0, b, sizeof b, &got, NULL))
                    fprintf(out, "  LENGTH %lu:%lu\n", *(DWORD *)(b + 4), *(DWORD *)b);
                else fprintf(out, "  LENGTH err %lu\n", GetLastError());
                if (di(h, 0x002D1080UL, NULL, 0, b, sizeof b, &got, NULL))
                    fprintf(out, "  DEVICE_NUMBER type %lu num %lu part %ld\n", *(DWORD *)b, *(DWORD *)(b + 4), *(LONG *)(b + 8));
                else fprintf(out, "  DEVICE_NUMBER err %lu\n", GetLastError());
                if (di(h, 0x00070050UL, NULL, 0, b, sizeof b, &got, NULL))
                    fprintf(out, "  LAYOUT_EX style %lu count %lu (%lu bytes)\n", *(DWORD *)b, *(DWORD *)(b + 4), got);
                else fprintf(out, "  LAYOUT_EX err %lu\n", GetLastError());
                ch(h);
            }
        }
    }
    if (!(GetVersion() & 0x80000000UL)) {
        for (d = 0; d < 4; d++) { char nm[32]; wsprintfA(nm, "\\\\.\\PhysicalDrive%d", d); nt_disk(nm); }
        nt_disk("\\\\.\\C:");
        fclose(out);
        return 0;
    }
    {
        HANDLE vw = CreateFileA("\\\\.\\vwin32", 0, 0, NULL, 0, FILE_FLAG_DELETE_ON_CLOSE, NULL);
        DIOCR r; BOOL ok;
        fprintf(out, "vwin32 handle %p\n", vw);
        if (vw == INVALID_HANDLE_VALUE) { fclose(out); return 0; }
        for (d = 0x80; d < 0x84; d++) {
            struct { BYTE size, res; WORD n; DWORD buf; DWORD lo, hi; } pk;
            BYTE ep[0x42];
            memset(&r, 0, sizeof r); r.eax = 0x0800; r.edx = (DWORD)d;
            ok = dioc(vw, 4, &r);
            fprintf(out, "drive %02X AH=08: ok %d CF %lu AX %04lX CX %04lX DX %04lX\n", d, ok, r.flags & 1,
                    r.eax & 0xFFFF, r.ecx & 0xFFFF, r.edx & 0xFFFF);
            memset(&r, 0, sizeof r); r.eax = 0x4100; r.ebx = 0x55AA; r.edx = (DWORD)d;
            ok = dioc(vw, 4, &r);
            fprintf(out, "  AH=41: ok %d CF %lu AX %04lX BX %04lX CX %04lX\n", ok, r.flags & 1, r.eax & 0xFFFF, r.ebx & 0xFFFF, r.ecx & 0xFFFF);
            memset(ep, 0, sizeof ep); *(WORD *)ep = 0x1A;
            memset(&r, 0, sizeof r); r.eax = 0x4800; r.edx = (DWORD)d; r.esi = (DWORD)(ULONG_PTR)ep;
            ok = dioc(vw, 4, &r);
            fprintf(out, "  AH=48 (flat DS:SI): ok %d CF %lu AX %04lX\n", ok, r.flags & 1, r.eax & 0xFFFF);
            dump("params", ep, 0x1A);
            memset(sec, 0xEE, 512);
            memset(&r, 0, sizeof r); r.eax = 0x0201; r.ecx = 0x0001; r.edx = (DWORD)d; r.ebx = (DWORD)(ULONG_PTR)sec;
            ok = dioc(vw, 4, &r);
            fprintf(out, "  AH=02 CHS 0/0/1 (flat ES:BX): ok %d CF %lu AX %04lX\n", ok, r.flags & 1, r.eax & 0xFFFF);
            dump("bytes 0-15", sec, 16); dump("510-511", sec + 510, 2);
            memset(sec, 0xEE, 512);
            pk.size = 16; pk.res = 0; pk.n = 1; pk.buf = (DWORD)(ULONG_PTR)sec; pk.lo = 0; pk.hi = 0;
            memset(&r, 0, sizeof r); r.eax = 0x4200; r.edx = (DWORD)d; r.esi = (DWORD)(ULONG_PTR)&pk;
            ok = dioc(vw, 4, &r);
            fprintf(out, "  AH=42 LBA 0 (flat packet, flat buffer): ok %d CF %lu AX %04lX\n", ok, r.flags & 1, r.eax & 0xFFFF);
            dump("bytes 0-15", sec, 16); dump("510-511", sec + 510, 2);
        }
        {   /* Int 25h: logical sector 0 of C: */
            struct { DWORD start; WORD n; DWORD buf; } dcb;
            memset(sec, 0xEE, 512);
            dcb.start = 0; dcb.n = 1; dcb.buf = (DWORD)(ULONG_PTR)sec;
            memset(&r, 0, sizeof r); r.eax = 2; r.ebx = (DWORD)(ULONG_PTR)&dcb; r.ecx = 0xFFFF;
            ok = dioc(vw, 2, &r);
            fprintf(out, "INT25 C: sector 0: ok %d CF %lu AX %04lX\n", ok, r.flags & 1, r.eax & 0xFFFF);
            dump("bytes 0-15", sec, 16); dump("510-511", sec + 510, 2);
        }
        {   /* Int 21h 440Dh CL=60h: device parameters of C: */
            BYTE dp[64];
            memset(dp, 0, sizeof dp); dp[0] = 1;
            memset(&r, 0, sizeof r); r.eax = 0x440D; r.ebx = 3; r.ecx = 0x0860; r.edx = (DWORD)(ULONG_PTR)dp;
            ok = dioc(vw, 1, &r);
            fprintf(out, "440D/60 C:: ok %d CF %lu AX %04lX\n", ok, r.flags & 1, r.eax & 0xFFFF);
            dump("params", dp, 40);
        }
        CloseHandle(vw);
    }
    fclose(out);
    return 0;
}
