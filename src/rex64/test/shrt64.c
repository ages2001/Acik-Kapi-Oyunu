/* SHRT: an image in common: the program starts itself; both write to read-only pages after VirtualProtect, from their own code and through a 32-bit function */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#define K(x) (((x) + 1023) / 1024)
__attribute__((section(".rdata$zz"))) const char pad[0x90000] = "read only data for the test";
__attribute__((section(".rdata$zz"))) const char file[0x3000] = "a buffer that a 32-bit function fills";
static char var[0x20000] = "data";
static int bad; static void t(const char *n, int ok) { printf("%s: %s\n", n, ok ? "right" : "WRONG"); if (!ok) bad++; fflush(stdout); }
__attribute__((noinline, aligned(64))) static int f1(int a) { __asm__ volatile(".rept 16\n nop\n .endr"); return a * 3 + 1; }
__attribute__((noinline, aligned(64), used)) static int f2(int a) { return a; }
/* a function far from everything that is written to: its page is one in common */
__asm__(".text\n.globl tp1\ntp1: .fill 0x30000,1,0xCC\n.p2align 4\n.globl mid\nmid: movl $5,%eax\n ret\n.fill 0x30000,1,0xCC\n"); int mid(void);
int main(int c, char **v)
{
    DWORD o = 0, o2, n; MEMORY_BASIC_INFORMATION m; char me[MAX_PATH], tmp[MAX_PATH], *p = (char*)pad + 0x23456, *volatile q = (char*)file; HANDLE h; HMODULE x = GetModuleHandleA(0); int child = c > 1; volatile char *vp = p;
    printf("%s: base %p\n", child ? "CHILD" : "PARENT", x);
    t("the text as in the file", !strcmp(pad, "read only data for the test") && !*vp && !strcmp(file, "a buffer that a 32-bit function fills") && !strcmp(var, "data")); var[0] = 'D';
    t("VirtualQuery: an image", VirtualQuery(pad, &m, sizeof m) == sizeof m && m.AllocationBase == (void*)x && m.Type == MEM_IMAGE && m.Protect == PAGE_READONLY && (char*)m.BaseAddress + m.RegionSize >= pad + sizeof pad - 4096);
    t("VirtualProtect across pieces", VirtualProtect((void*)pad, sizeof pad, PAGE_READWRITE, &o) && o == PAGE_READONLY); *vp = child ? 'c' : 'p'; ((char*)pad)[0x8ffff] = 7; t("written", *vp == (child ? 'c' : 'p'));
    GetModuleFileNameA(0, me, MAX_PATH);
    printf("%s\n", me);     t("back to read only", VirtualProtect((void*)pad, sizeof pad, PAGE_READONLY, &o2) && o2 == PAGE_READWRITE);
    t("the buffer may be written", VirtualProtect(q, 0x3000, PAGE_READWRITE, &o)); h = CreateFileA(me, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0); n = 0; memset(q + 100, 1, 100); ReadFile(h, q, 0x3000, &n, 0); printf("%p %u %02x\n", h, n, q[0]); CloseHandle(h); t("ReadFile into it is seen", n == 0x3000 && q[0] == 'M' && q[1] == 'Z');
    { char *g = (char*)((ULONG_PTR)f1 & ~4095ull); int (*volatile f)(int) = f1; unsigned char *b = (unsigned char*)f1; t("before", f(5) == 16); t("code writable", VirtualProtect(b, 16, PAGE_EXECUTE_READWRITE, &o) && o == PAGE_EXECUTE_READ); b[0] = 0xB8; *(int*)(b + 1) = child ? 77 : 66; b[5] = 0xC3; VirtualProtect(b, 16, o, &o); FlushInstructionCache(GetCurrentProcess(), b, 16); t("patched code runs", f(5) == (child ? 77 : 66)); }
    { DWORD q = 0; unsigned char *b = (unsigned char*)mid; int (*volatile f)(void) = mid; t("code in common runs", f() == 5); t("... made writable, may still run", VirtualProtect(b, 6, PAGE_EXECUTE_READWRITE, &q) && f() == 5); *(int*)(b + 1) = child ? 9 : 8; FlushInstructionCache(GetCurrentProcess(), b, 6); t("... patched, runs", f() == (child ? 9 : 8)); t("... no longer writable, runs", VirtualProtect(b, 6, PAGE_EXECUTE_READ, &q) && f() == (child ? 9 : 8)); }
    if (!child) { STARTUPINFOA s; PROCESS_INFORMATION pi; int k; memset(&s, 0, sizeof s); s.cb = sizeof s; sprintf(tmp, "\"%s\" x", me);
        printf("[%s]\n", tmp); for (k = 0; k < 2; k++) { DWORD e = 99; if (!CreateProcessA(0, tmp, 0, 0, 0, k ? CREATE_SUSPENDED : 0, 0, 0, &s, &pi)) { printf("error %d\n", GetLastError()); t("start", 0); break; } if (k) { Sleep(300); t("a suspended one waits", WaitForSingleObject(pi.hProcess, 0) == WAIT_TIMEOUT); ResumeThread(pi.hThread); } WaitForSingleObject(pi.hProcess, 60000); GetExitCodeProcess(pi.hProcess, &e); t("the child", e == 0); }
        t("mine is as it was", *vp == 'p' && f1(5) == 66 && q[0] == 'M' && var[0] == 'D'); }
    printf("%d wrong\n", bad); return bad;
}
