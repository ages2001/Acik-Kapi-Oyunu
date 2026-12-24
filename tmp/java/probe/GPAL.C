#include <windows.h>
#include <stdio.h>
/* NT 3.1's GetProcAddress and long names: does it keep the exception list (fs:[0]) and what does it answer? */
extern unsigned long getfs(void);
#pragma aux getfs = "mov eax, fs:[0]" value [eax] modify exact [eax];
extern void setfs(unsigned long v);
#pragma aux setfs = "mov fs:[0], eax" parm [eax] modify exact [];
int main(void)
{
    FILE *f = fopen("D:\\JT\\GPAL.TXT", "w"); HMODULE k = GetModuleHandleA("KERNEL32.DLL"); char n[200]; int i, j; unsigned long a, b; DWORD e; FARPROC p;
    for (i = 40; i < 90; i++) {
        for (j = 0; j < i; j++) n[j] = 'q'; n[i] = 0;
        SetLastError(0); a = getfs(); p = GetProcAddress(k, n); b = getfs(); e = GetLastError(); setfs(a);
        fprintf(f, "%d characters: %p error %lu, fs:[0] %08lx -> %08lx%s\n", i, p, e, a, b, a != b ? "  CHANGED" : ""); fflush(f);
    }
    fclose(f); return 0;
}
