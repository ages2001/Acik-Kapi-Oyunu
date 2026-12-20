/*
 * hndtest.c - RetroExtender probe: the system's handle list
 * by ages2001
 *
 * NtQuerySystemInformation(SystemHandleInformation = 16), as Process
 * Explorer reads it without its driver: status, length, the count and the
 * first entries (raw, 16 bytes each in the Windows NT 4.0 - XP layout).
 *
 *   HNDTEST out.txt
 */
#include <windows.h>
#include <stdio.h>

typedef LONG (WINAPI *NQSI)(int, PVOID, ULONG, PULONG);

int main(int argc, char **argv)
{
    FILE *o; NQSI q; ULONG len = 0x10000, got = 0, i; LONG st = 0; BYTE *b = NULL;
    if (argc < 2 || (o = fopen(argv[1], "w")) == NULL) return 2;
    q = (NQSI)GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "NtQuerySystemInformation");
    fprintf(o, "NtQuerySystemInformation=%p version %08lx\n", (void *)q, (unsigned long)GetVersion());
    if (!q) { fclose(o); return 1; }
    for (;;) {
        b = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, len);
        if (!b) break;
        st = q(16, b, len, &got);
        fprintf(o, "class 16, buffer %lu: status %08lx returned %lu\n", len, (unsigned long)st, got);
        if (st != (LONG)0xC0000004L || len >= 0x1000000) break;   /* STATUS_INFO_LENGTH_MISMATCH */
        HeapFree(GetProcessHeap(), 0, b); b = NULL;
        len *= 2;
    }
    if (b && st >= 0) {
        ULONG n = *(ULONG *)b;
        fprintf(o, "count %lu, own process id %lu\n", n, GetCurrentProcessId());
        for (i = 0; i < 160 && 4 + i < len; i += 16) {
            ULONG k;
            fprintf(o, "%04lx:", 4 + i);
            for (k = 0; k < 16; k++) fprintf(o, " %02x", b[4 + i + k]);
            fprintf(o, "\n");
        }
        {   /* NT 3.1: 24-byte entries (count * 24 + 4 = returned length, measured) */
            ULONG k, shown = 0;
            for (i = 0; i < n && 4 + (i + 1) * 24 <= got; i++) {
                BYTE *e = b + 4 + i * 24;
                if (i < 12 || (*(ULONG *)e == GetCurrentProcessId() && shown++ < 40) || (i % 97) == 0) {
                    fprintf(o, "#%lu:", i);
                    for (k = 0; k < 24; k += 4) fprintf(o, " %08lx", *(ULONG *)(e + k));
                    fprintf(o, "\n");
                }
            }
        }
        {   /* entries of this process in the NT 4.0+ layout */
            ULONG mine = 0;
            for (i = 0; i < n && 4 + (i + 1) * 16 <= got; i++)
                if (*(ULONG *)(b + 4 + i * 16) == GetCurrentProcessId()) mine++;
            fprintf(o, "entries with this process id at +0 (16-byte layout): %lu\n", mine);
        }
    }
    fclose(o);
    return 0;
}
