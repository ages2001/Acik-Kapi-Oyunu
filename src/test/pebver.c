/*
 * pebver.c - does a program that reads Windows' version straight from the PEB
 *            get the answer GetVersion gives?
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Four ways compilers write it; a fifth place reads another field by the same
 * way and must see the true PEB.  Run it with and without RetroExtender: both
 * times all lines must say "right" on Windows NT.  Windows 9x has no PEB: there
 * only with RetroExtender.
 *   gcc -O1 -s -o PEBVER.EXE pebver.c
 */
#include <windows.h>
#include <stdio.h>
static FILE *o; static int bad;
static void say(const char *w, DWORD got, DWORD want)
{
    int ok = got == want; char l[160];
    if (!ok) bad++;
    sprintf(l, "%-46s %08lx, wanted %08lx  %s\n", w, got, want, ok ? "right" : "WRONG");
    printf("%s", l); if (o) { fprintf(o, "%s", l); fflush(o); }
}
static DWORD way1(void) { DWORD r; __asm__ __volatile__(".byte 0x64,0xa1,0x18,0,0,0\n movl 0x30(%%eax),%%eax\n movl 0xa4(%%eax),%%eax" : "=a"(r)); return r; }
static DWORD way2(void) { DWORD r; __asm__ __volatile__(".byte 0x64,0x8b,0x0d,0x18,0,0,0\n movl 0x30(%%ecx),%%ecx\n movl 0xa8(%%ecx),%%eax" : "=a"(r) : : "ecx"); return r; }
static DWORD way3(void) { DWORD r; __asm__ __volatile__(".byte 0x64,0xa1,0x30,0,0,0\n movzwl 0xac(%%eax),%%eax" : "=a"(r)); return r; }
/* major * 1: how many of 0..20 are below it, by "cmp [reg+0A4h], imm8" as in the DLL this was made for */
static DWORD way4(void) { DWORD r; __asm__ __volatile__(".byte 0x64,0x8b,0x15,0x30,0,0,0\n cmpl $5,0xa4(%%edx)\n seta %%al\n movzbl %%al,%%eax" : "=a"(r) : : "edx"); return r; }
static DWORD other(void) { DWORD r; __asm__ __volatile__(".byte 0x64,0xa1,0x18,0,0,0\n movl 0x30(%%eax),%%eax\n movl 0x18(%%eax),%%eax" : "=a"(r)); return r; }
static DWORD WINAPI thr(void *p) { return way1() + (p ? 1 : 0); }
int main(int c, char **v)
{
    OSVERSIONINFOA w; HANDLE h; DWORD x = 0; const char *f = c > 1 ? v[1] : "PEBVER.TXT";
    o = fopen(f, "w"); memset(&w, 0, sizeof w); w.dwOSVersionInfoSize = sizeof w; GetVersionExA(&w);
    say("major, by the thread block (eax)", way1(), w.dwMajorVersion);
    say("minor, by the thread block (ecx)", way2(), w.dwMinorVersion);
    say("build, by fs:[30h]", way3(), w.dwBuildNumber & 0xFFFF);
    say("newer than 5, compared in place", way4(), w.dwMajorVersion > 5);
    say("another field: the process heap", other(), (DWORD)(ULONG_PTR)GetProcessHeap());
    h = CreateThread(NULL, 0, thr, NULL, 0, &x); WaitForSingleObject(h, INFINITE); GetExitCodeThread(h, &x);
    say("major, in another thread", x, w.dwMajorVersion);
    printf("%d wrong\n", bad); if (o) { fprintf(o, "%d wrong\n", bad); fclose(o); }
    return bad;
}
