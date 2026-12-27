/*
 * modtest.c - RetroExtender probe: the system's kernel module list
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * NtQuerySystemInformation(SystemModuleInformation = 11), as PSAPI's
 * EnumDeviceDrivers reads it: status, length, the count and the first
 * 640 bytes raw (284-byte entries in the Windows NT 3.51 - XP layout),
 * then what REXSHIM's EnumDeviceDrivers / GetDeviceDriverBaseNameA return.
 *
 *   MODTEST out.txt
 */
#include <windows.h>
#include <stdio.h>

typedef LONG (WINAPI *NQSI)(int, PVOID, ULONG, PULONG);
typedef BOOL (WINAPI *EDD)(LPVOID *, DWORD, LPDWORD);
typedef DWORD (WINAPI *GDN)(LPVOID, LPSTR, DWORD);

int main(int argc, char **argv)
{
    FILE *o; NQSI q; ULONG len = 0x1000, got = 0, i; LONG st = 0; BYTE *b = NULL;
    HMODULE sh; EDD edd; GDN gbn, gfn;
    if (argc < 2 || (o = fopen(argv[1], "w")) == NULL) return 2;
    q = (NQSI)GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "NtQuerySystemInformation");
    fprintf(o, "NtQuerySystemInformation=%p version %08lx\n", (void *)q, (unsigned long)GetVersion());
    if (q) for (;;) {
        b = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, len);
        if (!b) break;
        st = q(11, b, len, &got);
        fprintf(o, "class 11, buffer %lu: status %08lx returned %lu\n", len, (unsigned long)st, got);
        if (st != (LONG)0xC0000004L || len >= 0x1000000) break;
        HeapFree(GetProcessHeap(), 0, b); b = NULL;
        len *= 2;
    }
    if (b && st >= 0) {
        fprintf(o, "count %lu\n", *(ULONG *)b);
        for (i = 0; i < 640 && i + 16 <= len; i += 16) {
            ULONG k;
            fprintf(o, "%04lx:", i);
            for (k = 0; k < 16; k++) fprintf(o, " %02x", b[i + k]);
            fprintf(o, "  ");
            for (k = 0; k < 16; k++) fputc(b[i + k] >= 32 && b[i + k] < 127 ? b[i + k] : '.', o);
            fprintf(o, "\n");
        }
    }
    sh = LoadLibraryA("REXSHIM.DLL");
    edd = sh ? (EDD)GetProcAddress(sh, "EnumDeviceDrivers") : NULL;
    gbn = sh ? (GDN)GetProcAddress(sh, "GetDeviceDriverBaseNameA") : NULL;
    gfn = sh ? (GDN)GetProcAddress(sh, "GetDeviceDriverFileNameA") : NULL;
    fprintf(o, "REXSHIM %p EnumDeviceDrivers %p\n", (void *)sh, (void *)edd);
    if (edd && gbn && gfn) {
        LPVOID d[256]; DWORD need = 0;
        BOOL r = edd(d, sizeof d, &need);
        fprintf(o, "EnumDeviceDrivers %d need %lu err %lu\n", r, need, GetLastError());
        for (i = 0; r && i < need / sizeof(LPVOID) && i < 256; i++) {
            char n[MAX_PATH], f[MAX_PATH];
            n[0] = f[0] = 0;
            gbn(d[i], n, MAX_PATH); gfn(d[i], f, MAX_PATH);
            fprintf(o, "%08lx %s %s\n", (unsigned long)(DWORD_PTR)d[i], n, f);
        }
    }
    fclose(o);
    return 0;
}
