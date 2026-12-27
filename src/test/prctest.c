/*
 * prctest.c - RetroExtender probe: the system's process list, raw
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * NtQuerySystemInformation(SystemProcessInformation = 5) as the system gives
 * it: for each record its length, the dwords +40h ... +5Ch (base priority,
 * process id, parent id, handle count ... in the later layouts) and the name.
 *
 *   PRCTEST out.txt
 */
#include <windows.h>
#include <stdio.h>

typedef LONG (WINAPI *NQSI)(int, PVOID, ULONG, PULONG);

int main(int argc, char **argv)
{
    FILE *o; NQSI q; ULONG len = 0x20000, got = 0, off = 0, k; LONG st; BYTE *b;
    if (argc < 2 || (o = fopen(argv[1], "w")) == NULL) return 2;
    q = (NQSI)GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "NtQuerySystemInformation");
    b = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, len);
    if (!q || !b) { fclose(o); return 1; }
    st = q(5, b, len, &got);
    fprintf(o, "status %08lx returned %lu, own id %lu\n", (unsigned long)st, got, GetCurrentProcessId());
    if (st >= 0) for (;;) {
        BYTE *e = b + off; char name[64] = ""; USHORT nl = *(USHORT *)(e + 0x38); WCHAR *nm = *(WCHAR **)(e + 0x3C);
        if (nm && nl) WideCharToMultiByte(CP_ACP, 0, nm, nl / 2, name, sizeof name - 1, NULL, NULL);
        fprintf(o, "next %5lu threads %3lu |", *(ULONG *)e, *(ULONG *)(e + 4));
        for (k = 0x40; k < 0x60; k += 4) fprintf(o, " %08lx", *(ULONG *)(e + k));
        fprintf(o, " | %s\n", name);
        if (!*(ULONG *)e || off + *(ULONG *)e >= len) break;
        off += *(ULONG *)e;
    }
    fclose(o);
    return 0;
}
