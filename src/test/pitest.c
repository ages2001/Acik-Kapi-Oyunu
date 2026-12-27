/*
 * pitest.c - RetroExtender guest probe: what NtQueryInformationProcess tells (batch 63)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *     PITEST.EXE OUT [REXSHIM.DLL]
 */
#include "rxt.h"
#define F(ret, name, args) typedef ret (WINAPI *P##name) args; static P##name p##name
#define G(name) p##name = (P##name)t_fn(#name)
F(LONG, NtQueryInformationProcess, (HANDLE, int, PVOID, ULONG, PULONG)); F(LONG, NtSetInformationProcess, (HANDLE, int, PVOID, ULONG));
typedef struct { USHORT len, max; PWSTR s; } US;
static HANDLE g_me;
static LONG ask(HANDLE h, int c, void *b, ULONG n, ULONG *r) { *r = 0xAAAA; return pNtQueryInformationProcess(h, c, b, n, r); }
/* a number of n bytes: too short, too long, no buffer, no handle, right */
static void num(int c, ULONG n, DWORD want, const char *what)
{
    DWORD b[20]; LONG st; ULONG r;
    memset(b, 0xCC, sizeof b);
    st = ask(g_me, c, b, n + 1, &r); OK3((DWORD)st == 0xC0000004UL && b[0] == 0xCCCCCCCCUL, "%s, a byte too long: %lx", what, st); if (n > 1) { st = ask(g_me, c, b, n - 1, &r); OK4((DWORD)st == 0xC0000004UL && r == n, "%s, a byte short: %lx, %lu", what, st, r); }
    st = ask((HANDLE)0xDEADBEE4, c, b, n, &r); OK3((DWORD)st == 0xC0000008UL && b[0] == 0xCCCCCCCCUL, "%s, no such process: %lx", what, st);
    st = ask(g_me, c, b, n, &r); OK4(!st && r == n && (n == 1 ? *(BYTE *)b == (BYTE)want : n == 2 ? *(WORD *)b == (WORD)want : b[0] == want), "%s: %lx, %lx", what, st, b[0]);
}
int main(int argc, char **argv)
{
    static BYTE b[8192]; US *u = (US *)b; ULONG r, n; LONG st; WCHAR w[600]; char c[700]; STARTUPINFOA si; PROCESS_INFORMATION pi; HANDLE me, x; DWORD v, e; int i; IMAGE_NT_HEADERS *nt; BYTE *base;
    if (argc > 1 && !strcmp(argv[1], "child")) return 0;
    if (t_begin(argc, argv)) return 2;
    G(NtQueryInformationProcess); G(NtSetInformationProcess); if (t_missing) return t_end("PITEST");
    g_me = me = GetCurrentProcess();
    num(22, 4, 0, "priority boost"); num(24, 4, 0, "session"); num(26, 4, 0, "WOW64"); num(29, 4, 0, "break on its end"); num(31, 4, 1, "debug flags"); num(33, 4, 2, "transfers"); num(39, 4, 5, "pages"); num(34, 4, 2, "execution"); num(61, 1, 0, "protection"); num(75, 4, 0, "subsystem"); num(77, 12, 1, "throttling");
    st = ask(me, 30, b, 4, &r); OK2((DWORD)st == 0xC0000353UL && !*(DWORD *)b, "no debug object: %lx", st); st = ask(me, 7, b, 4, &r); OK3(!st && !*(DWORD *)b, "no debug port: %lx, %lx", st, *(DWORD *)b);
    st = ask(me, 99, b, 4, &r); OK2((DWORD)st == 0xC0000003UL, "no such class: %lx", st);
    st = ask(me, 18, b, 2, &r); OK4(!st && b[1] == 2, "its priority: %lx, %d %d", st, b[0], b[1]); SetPriorityClass(me, HIGH_PRIORITY_CLASS); st = ask(me, 18, b, 2, &r); OK3(!st && b[1] == 3, "high: %lx, %d", st, b[1]); b[0] = 0; b[1] = 2; st = pNtSetInformationProcess(me, 18, b, 2); OK3(!st && GetPriorityClass(me) == NORMAL_PRIORITY_CLASS, "back to normal: %lx, %lx", st, GetPriorityClass(me));
    v = 1; st = pNtSetInformationProcess(me, 33, &v, 4); OK2(!st, "slower transfers: %lx", st); st = ask(me, 33, b, 4, &r); OK3(!st && *(DWORD *)b == 1, "it is told: %lx, %lu", st, *(DWORD *)b); v = 9; st = pNtSetInformationProcess(me, 33, &v, 4); OK2((DWORD)st == 0xC000000DUL, "9: %lx", st); v = 3; st = pNtSetInformationProcess(me, 39, &v, 4); OK2(!st, "pages: %lx", st); st = ask(me, 39, b, 4, &r); OK3(!st && *(DWORD *)b == 3, "it is told: %lx, %lu", st, *(DWORD *)b); v = 1; st = pNtSetInformationProcess(me, 29, &v, 4); OK2(st < 0, "the system does not fall with it: %lx", st);
    /* texts */
    st = ask(me, 27, b, 2, &r); OK2((DWORD)st == 0xC0000004UL && r > 20, "the name: %lx", st); n = r; st = ask(me, 27, b, n, &r); OK4(!st && u->max == u->len + 2 && u->s[0] == '\\' && u->s[1] == 'D' && u->s[7] == '\\', "a device's: %lx, %u, %u", st, u->len, u->max);
    n = GetModuleFileNameW(NULL, w, 600); st = ask(me, 43, b, sizeof b, &r); OK4(!st && u->len == n * 2 && !memcmp(u->s, w, n * 2), "a drive's: %lx, %u of %lu", st, u->len / 2, n);
    n = lstrlenW(GetCommandLineW()); st = ask(me, 60, b, 8, &r); OK3((DWORD)st == 0xC0000004UL && r == 8 + (n + 1) * 2, "the command line: %lx, %lu", st, r); st = ask(me, 60, b, sizeof b, &r); OK4(!st && u->len == n * 2 && !memcmp(u->s, GetCommandLineW(), n * 2 + 2), "it is ours: %lx, %u of %lu", st, u->len / 2, n);
    st = ask(me, 50, b, sizeof b, &r); GetStartupInfoA(&si); OK4(!st && *(WORD *)(b + 4) == 2 * lstrlenA(si.lpTitle ? si.lpTitle : ""), "its title: %lx, %u, %s", st, *(WORD *)(b + 4), si.lpTitle ? si.lpTitle : "-");
    /* the image */
    base = (BYTE *)GetModuleHandleA(NULL); nt = (IMAGE_NT_HEADERS *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew); st = ask(me, 37, b, 48, &r); OK4(!st && r == 48 && *(DWORD *)b == (DWORD)base + nt->OptionalHeader.AddressOfEntryPoint, "the image: %lx, %lu, %lx", st, r, *(DWORD *)b); OK4(*(DWORD *)(b + 8) == nt->OptionalHeader.SizeOfStackReserve && *(DWORD *)(b + 16) == 3 && *(WORD *)(b + 32) == 0x14C, "its stack, kind, machine: %lx, %lu, %x", *(DWORD *)(b + 8), *(DWORD *)(b + 16), *(WORD *)(b + 32)); OK3(*(DWORD *)(b + 40) == nt->OptionalHeader.SizeOfImage, "its size: %lx of %lx", *(DWORD *)(b + 40), nt->OptionalHeader.SizeOfImage);
    st = ask(me, 36, &v, 4, &r); e = v; ask(me, 36, &v, 4, &r); OK4(!st && v && v == e, "the cookie: %lx, %lx, %lx", st, v, e); st = ask(me, 38, b, 16, &r); OK2(!st, "cycles: %lx", st); st = ask(me, 47, b, 64, &r); OK4(!st && r == 2 && !*(WORD *)b, "groups: %lx, %lu, %u", st, r, *(WORD *)b); st = ask(me, 23, b, 36, &r); OK4(!st && (*(DWORD *)b & 4) && b[4 + 2] == DRIVE_FIXED, "drives: %lx, %lx, %u", st, *(DWORD *)b, b[6]);
    /* handles */
    x = CreateEventA(NULL, TRUE, FALSE, NULL); { static BYTE t[65536]; DWORD k, *d; st = ask(me, 51, t, sizeof t, &r); k = *(DWORD *)t; for (i = 0; i < (int)k && *(HANDLE *)(t + 8 + 28 * i) != x; i++) ; OK4(!st && r == 8 + 28 * k && i < (int)k, "its handles: %lx, %lu, %lu bytes", st, k, r); OK2(i < (int)k && (*(DWORD *)(t + 8 + 28 * i + 12) & 0x1F0003UL) == 0x1F0003UL, "the event's rights: %lx", *(DWORD *)(t + 8 + 28 * i + 12)); st = ask(me, 58, t, sizeof t, &r); for (d = (DWORD *)t, i = 0; i < (int)(r / 4) && (HANDLE)d[i] != x; i++) ; OK3(!st && i < (int)(r / 4), "their numbers: %lx, %lu", st, r / 4); } CloseHandle(x);
    /* another process: before it runs, and when it is over */
    memset(&si, 0, sizeof si); si.cb = sizeof si; GetModuleFileNameA(NULL, c + 300, 300); { char q[320]; wsprintfA(q, "\"%s\" child  of  \xE4", c + 300); lstrcpyA(c, q); }
    if (OK2(CreateProcessA(c + 300, c, NULL, NULL, FALSE, CREATE_SUSPENDED, NULL, NULL, &si, &pi), "a child: %lu", GetLastError())) {
        n = MultiByteToWideChar(CP_ACP, 0, c, -1, w, 600) - 1; st = ask(pi.hProcess, 60, b, sizeof b, &r); OK4(!st && u->len == n * 2 && !memcmp(u->s, w, n * 2 + 2), "its command line: %lx, %u of %lu", st, u->len / 2, n); st = ask(pi.hProcess, 37, b, 48, &r); OK3(!st && *(DWORD *)(b + 40) == nt->OptionalHeader.SizeOfImage, "its image: %lx, %lx", st, *(DWORD *)(b + 40)); st = ask(pi.hProcess, 26, b, 4, &r); OK2(!st, "no WOW64: %lx", st); st = ask(pi.hProcess, 36, b, 4, &r); OK2((DWORD)st == 0xC000000DUL, "its cookie is its own: %lx", st); st = ask(pi.hProcess, 34, b, 4, &r); OK2((DWORD)st == 0xC000000DUL, "and that: %lx", st);
        ResumeThread(pi.hThread); WaitForSingleObject(pi.hProcess, 60000); Sleep(100); st = ask(pi.hProcess, 60, b, sizeof b, &r); OK2((DWORD)st == 0xC000010AUL, "over, its command line: %lx", st); st = ask(pi.hProcess, 37, b, 48, &r); OK2((DWORD)st == 0xC000010AUL, "its image: %lx", st); st = ask(pi.hProcess, 27, b, sizeof b, &r); OK2(st == 0 || (DWORD)st == 0xC000010AUL, "its name: %lx", st); st = ask(pi.hProcess, 24, b, 4, &r); OK2(!st, "its session: %lx", st);
        CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    }
    return t_end("PITEST");
}
