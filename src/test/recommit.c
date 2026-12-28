/*
 * recommit.c - pages committed a second time: do they get the new protection?
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   RECOMMIT [FILE]     Windows 2000 and later give pages that are committed already the protection of the second VirtualAlloc; NT 3.x
 *                       leaves the old one and reports success.  Script engines switch their code between writing and running so.
 *                       VirtualAlloc, VirtualAllocEx and NTDLL's NtAllocateVirtualMemory; run it as it is and through REXLDR.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
typedef LPVOID (WINAPI *VAX)(HANDLE, LPVOID, DWORD, DWORD, DWORD); typedef LONG (WINAPI *NTA)(HANDLE, PVOID *, ULONG, ULONG *, ULONG, ULONG);
static VAX vax; static NTA nta; static FILE *o; static int bad;
static int again(int how, void *p, DWORD n, DWORD pr)
{
    if (how == 0) return VirtualAlloc(p, n, MEM_COMMIT, pr) == p;
    if (how == 1) return vax(GetCurrentProcess(), p, n, MEM_COMMIT, pr) == p;
    { PVOID b = p; ULONG k = n; return nta(GetCurrentProcess(), &b, 0, &k, MEM_COMMIT, pr) >= 0 && b == p; }
}
static DWORD prot(void *p) { MEMORY_BASIC_INFORMATION m; return VirtualQuery(p, &m, sizeof m) && m.State == MEM_COMMIT ? m.Protect : 0; }
int main(int c, char **v)
{
    static const char *const t[] = { "VirtualAlloc", "VirtualAllocEx", "NtAllocateVirtualMemory" }; static const DWORD pr[] = { PAGE_EXECUTE_READ, PAGE_READWRITE, PAGE_READONLY, PAGE_NOACCESS, PAGE_EXECUTE_READWRITE };
    int h, i; DWORD w = GetVersion(), a, b, d; BYTE *p;
    o = c > 1 ? fopen(v[1], "w") : stdout; if (!o) return 99;
    vax = (VAX)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "VirtualAllocEx"); nta = (NTA)GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "NtAllocateVirtualMemory");
    fprintf(o, "Windows %d.%d\n", LOBYTE(LOWORD(w)), HIBYTE(LOWORD(w)));
    for (h = 0; h < 3; h++) {
        int wrong = 0, lost = 0;
        if ((h == 1 && !vax) || (h == 2 && !nta)) { fprintf(o, "  %-24s not there\n", t[h]); continue; }
        p = (BYTE *)VirtualAlloc(NULL, 0x40000, MEM_RESERVE, PAGE_NOACCESS); if (!p) return 98;
        VirtualAlloc(p + 0x1000, 0x2000, MEM_COMMIT, PAGE_READWRITE); p[0x1000] = 77;
        for (i = 0; i < 5; i++) {                       /* over a page never committed, two that are, and one more */
            if (!again(h, p, 0x4000, pr[i])) { fprintf(o, "  %-24s refused for %02lX (%lu)\n", t[h], pr[i], GetLastError()); wrong++; continue; }
            a = prot(p); b = prot(p + 0x1000); d = prot(p + 0x3000);
            if (a != pr[i] || b != pr[i] || d != pr[i]) { fprintf(o, "  %-24s asked for %02lX, the pages have %02lX %02lX %02lX\n", t[h], pr[i], a, b, d); wrong++; }
        }
        if (prot(p + 0x1000) != PAGE_NOACCESS && p[0x1000] != 77) lost = 1;
        fprintf(o, "  %-24s %s%s\n", t[h], wrong ? "WRONG" : "right", lost ? ", contents LOST" : ""); bad += wrong + lost; VirtualFree(p, 0, MEM_RELEASE);
    }
    fprintf(o, "%d wrong\n", bad); if (o != stdout) fclose(o); return bad;
}
