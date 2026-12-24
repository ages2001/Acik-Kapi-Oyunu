#include <windows.h>
#include <stdio.h>
#include <string.h>
int main(int argc, char **argv)
{
    typedef LONG (WINAPI *Q)(int, PVOID, ULONG, PULONG); Q q = (Q)GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "NtQuerySystemInformation"); static const int c[] = { 0, 2, 3, 21, 16 }; static DWORD b[4096]; int i, k; FILE *f = fopen(argc > 1 ? argv[1] : "SYSQ.TXT", "w");
    static const int len[] = { 0x2C, 0x138, 0x30, 36, 16000 };
    for (i = 0; i < 5; i++) { ULONG r = 0; LONG s; memset(b, 0xEE, sizeof b); s = q(c[i], b, len[i], &r); fprintf(f, "class %d len %x: %08lx returned %lx\n", c[i], len[i], s, r); for (k = 0; k < (i == 4 ? 24 : (len[i] + 3) / 4); k++) fprintf(f, "%s%03x:%08lx", k % 8 ? " " : "\n  ", k * 4, b[k]); fprintf(f, "\n"); }
    { ULONG r = 0; LONG s; memset(b, 0xEE, sizeof b); for (k = 0x60; k <= 0x138; k += 4) { s = q(2, b, k, &r); if (s >= 0) break; } fprintf(f, "class 2: shortest %x (%08lx)\n", k, s); for (k = 0x10; k <= 0x40; k += 4) { s = q(21, b, k, &r); if (s >= 0) break; } fprintf(f, "class 21: shortest %x (%08lx)\n", k, s); }
    fclose(f); return 0;
}
