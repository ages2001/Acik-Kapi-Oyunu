/* WHERE32 THREAD-ID (hex)...: where a thread of another 32-bit program stands (registers, its stack's return addresses)
   by the Retro Driver Consortium (initial development: ages2001), GPL-2.0 */
#include <windows.h>
typedef unsigned int u32;
static void say(const char *t) { DWORD n; WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), t, lstrlenA(t), &n, 0); }
void start(void)
{
    char *p = GetCommandLineA(), b[300]; HMODULE nt = GetModuleHandleA("NTDLL.DLL"); LONG (__stdcall *ot)(HANDLE*, u32, u32*, u32*) = (void*)GetProcAddress(nt, "NtOpenThread"), (__stdcall *op)(HANDLE*, u32, u32*, u32*) = (void*)GetProcAddress(nt, "NtOpenProcess");
    while (*p && *p != ' ') p++;
    for (;;) {
        u32 id = 0, oa[6] = { 24, 0, 0, 0, 0, 0 }, cid[2], i, s[512]; HANDLE t = 0, q = 0; LONG r; CONTEXT c; DWORD got = 0;
        while (*p == ' ') p++; if (!*p) break;
        for (; *p && *p != ' '; p++) id = id * 16 + (*p <= '9' ? *p - '0' : (*p | 32) - 'a' + 10);
        cid[0] = 0; cid[1] = id; r = ot(&t, 0x1F03FF, oa, cid); if (r < 0) { wsprintfA(b, "thread %x: %lx\r\n", id, r); say(b); continue; }
        r = op(&q, 0x1F0FFF, oa, cid); SuspendThread(t); c.ContextFlags = CONTEXT_FULL; if (!GetThreadContext(t, &c)) say("no context\r\n");
        wsprintfA(b, "thread %x: eip %lx esp %lx ebp %lx eax %lx ebx %lx ecx %lx edx %lx esi %lx edi %lx (process %lx)\r\n", id, c.Eip, c.Esp, c.Ebp, c.Eax, c.Ebx, c.Ecx, c.Edx, c.Esi, c.Edi, r); say(b);
        for (i = 0; i < 512; i++) s[i] = 0; ReadProcessMemory(q, (void*)c.Esp, s, 1024, &got); if (!got) ReadProcessMemory(q, (void*)c.Esp, s, 4096 - (c.Esp & 4095), &got);
        for (i = 0; i < got / 4; i++) { MEMORY_BASIC_INFORMATION m; if (s[i] > 0x10000 && VirtualQueryEx(q, (void*)s[i], &m, sizeof m) && (m.Protect & 0xF0) ) { wsprintfA(b, "  [%x] %x in %lx\r\n", i * 4, s[i], (u32)m.AllocationBase); say(b); } }
        ResumeThread(t); CloseHandle(t);
    }
    ExitProcess(0);
}
