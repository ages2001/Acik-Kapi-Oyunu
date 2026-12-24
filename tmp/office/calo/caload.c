/* CALOAD DLL N M : N times a new copy of the DLL and a new process; in it M times a new thread that loads and frees the DLL.
   Every first-chance exception is written down (the dispatcher of ntdll is watched). */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static HANDLE g_log; static char g_name[MAX_PATH]; static int g_exc, g_bad; static DWORD g_dll;
static void out(const char *s) { DWORD n; SetFilePointer(g_log, 0, NULL, FILE_END); WriteFile(g_log, s, lstrlenA(s), &n, NULL); }
static void where(DWORD a, char *o)
{
    MEMORY_BASIC_INFORMATION m; char n[MAX_PATH], *b; o[0] = 0;
    if (!VirtualQuery((void *)a, &m, sizeof m) || m.State != MEM_COMMIT) { sprintf(o, "%08lx(none)", a); return; }
    n[0] = 0; if (!GetModuleFileNameA((HMODULE)m.AllocationBase, n, sizeof n)) { sprintf(o, "%08lx(data)", a); return; }
    b = strrchr(n, '\\'); sprintf(o, "%s+%lx", b ? b + 1 : n, a - (DWORD)m.AllocationBase);
}
static void __cdecl seen(EXCEPTION_RECORD *r, CONTEXT *c)
{
    char b[900], w[300]; DWORD *s; int i, n; static int in;
    static DWORD k32; DWORD at = (DWORD)r->ExceptionAddress;
    if (!k32) k32 = (DWORD)GetModuleHandleA("KERNEL32.DLL");
    if (in || r->ExceptionCode == 0x406d1388 || (at >= k32 + 0x18900 && at < k32 + 0x18b00)) return;   /* (IsBadReadPtr and the like) */
    in = 1; g_exc++;
    where((DWORD)r->ExceptionAddress, w);
    wsprintfA(b, "  exception %08lx at %s info %08lx %08lx eax=%08lx ebx=%08lx ecx=%08lx edx=%08lx esi=%08lx edi=%08lx ebp=%08lx esp=%08lx tid %lu\r\n", r->ExceptionCode, w,
              r->ExceptionInformation[0], r->ExceptionInformation[1], c->Eax, c->Ebx, c->Ecx, c->Edx, c->Esi, c->Edi, c->Ebp, c->Esp, GetCurrentThreadId());
    out(b);
    s = (DWORD *)c->Esp;
    for (i = n = 0; i < 400 && n < 16 && !IsBadReadPtr(s + i, 4); i++) {
        MEMORY_BASIC_INFORMATION m;
        if (s[i] < 0x10000 || !VirtualQuery((void *)s[i], &m, sizeof m) || m.State != MEM_COMMIT || !(m.Protect & 0xF0)) continue;
        where(s[i], w); wsprintfA(b, "    esp+%x: %s\r\n", i * 4, w); out(b); n++;
    }
    in = 0;
}
extern void hookcode(void);
#pragma aux hookcode "*"
static BYTE g_code[64];
static int watch(void)
{
    static const BYTE want[7] = { 0x8B, 0x4C, 0x24, 0x04, 0x8B, 0x1C, 0x24 };
    BYTE *p = (BYTE *)GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "KiUserExceptionDispatcher"); DWORD old, i = 0;
    if (!p || memcmp(p, want, 7)) return 0;
    /* pushad; push [esp+36]; push [esp+36]; call seen; add esp,8; popad; the 7 bytes; jmp back */
    g_code[i++] = 0x60; g_code[i++] = 0xFF; g_code[i++] = 0x74; g_code[i++] = 0x24; g_code[i++] = 36;
    g_code[i++] = 0xFF; g_code[i++] = 0x74; g_code[i++] = 0x24; g_code[i++] = 36;
    g_code[i++] = 0xE8; *(DWORD *)(g_code + i) = (DWORD)seen - (DWORD)(g_code + i + 4); i += 4;
    g_code[i++] = 0x83; g_code[i++] = 0xC4; g_code[i++] = 8; g_code[i++] = 0x61;
    memcpy(g_code + i, want, 7); i += 7;
    g_code[i++] = 0xE9; *(DWORD *)(g_code + i) = (DWORD)(p + 7) - (DWORD)(g_code + i + 4); i += 4;
    VirtualProtect(g_code, sizeof g_code, PAGE_EXECUTE_READWRITE, &old);
    if (!VirtualProtect(p, 7, PAGE_EXECUTE_READWRITE, &old)) return 0;
    p[0] = 0xE9; *(DWORD *)(p + 1) = (DWORD)g_code - (DWORD)(p + 5);
    FlushInstructionCache(GetCurrentProcess(), p, 7);
    return 1;
}
static DWORD WINAPI one(LPVOID a)
{
    HMODULE m; char b[300]; DWORD e; (void)a;
    SetLastError(0); m = LoadLibraryA(g_name); e = GetLastError();
    if (!m) { g_bad++; wsprintfA(b, "  LoadLibrary %s: error %lu\r\n", g_name, e); out(b); return 1; }
    g_dll = (DWORD)m;
    FreeLibrary(m); return 0;
}
int main(int c, char **v)
{
    char b[600], self[MAX_PATH]; int i, n, m, bad = 0; DWORD x, t0; SECURITY_ATTRIBUTES sa;
    if (c < 4) return 2;
    sa.nLength = sizeof sa; sa.lpSecurityDescriptor = NULL; sa.bInheritHandle = FALSE;
    g_log = CreateFileA("D:\\T1\\CALOAD.TXT", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_ALWAYS, 0, NULL);
    if (g_log == INVALID_HANDLE_VALUE) return 3;
    if (!strcmp(v[1], "child")) {
        lstrcpyA(g_name, v[2]); m = atoi(v[3]);
        if (!watch()) out("  the dispatcher is not watched\r\n");
        for (i = 0; i < m; i++) { DWORD id; HANDLE h = CreateThread(NULL, 0, one, NULL, 0, &id); WaitForSingleObject(h, INFINITE); CloseHandle(h); }
        return g_bad > 99 ? 99 : g_bad;
    }
    n = atoi(v[2]); m = atoi(v[3]); SetFilePointer(g_log, 0, NULL, FILE_BEGIN); SetEndOfFile(g_log);
    GetModuleFileNameA(NULL, self, sizeof self); t0 = GetTickCount();
    for (i = 1; i <= n; i++) {
        STARTUPINFOA si; PROCESS_INFORMATION pi; char nm[MAX_PATH];
        sprintf(nm, "C:\\TEMP\\cl%03d.tmp", i);
        if (!CopyFileA(v[1], nm, FALSE)) { sprintf(b, "copy %s: error %lu\r\n", nm, GetLastError()); out(b); return 4; }
        memset(&si, 0, sizeof si); si.cb = sizeof si; sprintf(b, "\"%s\" child %s %d", self, nm, m);
        if (!CreateProcessA(self, b, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) { sprintf(b, "CreateProcess: error %lu\r\n", GetLastError()); out(b); return 5; }
        WaitForSingleObject(pi.hProcess, INFINITE); x = 0; GetExitCodeProcess(pi.hProcess, &x); CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
        sprintf(b, "%d: exit %lx, %lu ms\r\n", i, x, GetTickCount() - t0); t0 = GetTickCount(); if (x || i % 10 == 0 || i == n) out(b);
        if (x) bad++;
        DeleteFileA(nm);
    }
    sprintf(b, "done: %d of %d processes with an error\r\n", bad, n); out(b);
    return bad;
}
