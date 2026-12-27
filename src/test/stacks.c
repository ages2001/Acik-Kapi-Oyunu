/*
 * stacks.c - RetroExtender tool: what every thread of a running process is doing
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * STACKS output-file process-id...
 *
 * For Windows NT 3.x and 4.0 (the process list of these).  A program that
 * stands still leaves no trace; this looks at it from outside, while it runs:
 * each thread's state, reason of waiting, context switches, processor time,
 * where it is, and every address on its stack that a call would come back to,
 * as module+offset (old values among them: the stack is read, not unwound).
 * Behind the first fourteen: the two values that follow - for a function with
 * parameters the first two of them, and what the first points at.
 * Wait reasons: 6 an object, 13 an object asked for by a system DLL (NT 3.1's
 * loader lock), 4 Sleep, 14 a window message sent to another thread.
 * It found the deadlock between Chrome's allocator and the loader's lock
 * (src/shim/shimlook.c).
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef LONG (WINAPI *QSI)(ULONG, PVOID, ULONG, PULONG); typedef LONG (WINAPI *OT)(PHANDLE, ULONG, PVOID, PVOID);
static struct { DWORD b, e, cs, ce; char n[40]; } M[300]; static int nm; static FILE *o; static HANDLE P;
static BYTE stk[0x6000];
static int rd(DWORD a, void *p, DWORD n) { DWORD g = 0; return ReadProcessMemory(P, (void *)a, p, n, &g) && g == n; }
static void modules(void)
{
    MEMORY_BASIC_INFORMATION mi; BYTE *p = (BYTE *)0x10000; BYTE h[0x400]; DWORD pe, exp, nr; 
    nm = 0;
    while ((DWORD)p < 0x7FFE0000UL && VirtualQueryEx(P, p, &mi, sizeof mi) == sizeof mi && mi.RegionSize) {
        if (mi.State == MEM_COMMIT && mi.AllocationBase == mi.BaseAddress && nm < 300 && rd((DWORD)mi.BaseAddress, h, sizeof h) && h[0] == 'M' && h[1] == 'Z' && (pe = *(DWORD *)(h + 0x3C)) < 0x300 && *(DWORD *)(h + pe) == 0x4550) {
            M[nm].b = (DWORD)mi.BaseAddress; M[nm].e = M[nm].b + *(DWORD *)(h + pe + 0x50); M[nm].cs = M[nm].b + 0x1000; M[nm].ce = M[nm].e; strcpy(M[nm].n, "EXE");
            exp = *(DWORD *)(h + pe + 0x78); if (exp && rd(M[nm].b + exp + 12, &nr, 4)) { memset(M[nm].n, 0, 40); rd(M[nm].b + nr, M[nm].n, 32); }
            nm++;
        }
        p = (BYTE *)mi.BaseAddress + mi.RegionSize;
    }
}
static int mod(DWORD a) { int i; for (i = 0; i < nm; i++) if (a >= M[i].b && a < M[i].e) return i; return -1; }
static int called(DWORD a) { BYTE b[7]; if (!rd(a - 7, b, 7)) return 0; return b[2] == 0xE8 || (b[5] == 0xFF && (b[6] & 0x38) == 0x10) || (b[4] == 0xFF && (b[5] & 0x38) == 0x10) || (b[1] == 0xFF && (b[2] & 0x38) == 0x10) || (b[0] == 0xFF && (b[1] & 0x38) == 0x10) || (b[3] == 0xFF && (b[4] & 0x38) == 0x10); }
int main(int c, char **v)
{
    HMODULE nt = GetModuleHandleA("NTDLL.DLL"); QSI q = (QSI)GetProcAddress(nt, "NtQuerySystemInformation"); OT ot = (OT)GetProcAddress(nt, "NtOpenThread");
    static BYTE buf[0x40000]; ULONG g; BYTE *e; int a, i, k, n; DWORD t;
    if (c < 3 || !(o = fopen(v[1], "w"))) return 1;
    for (a = 2; a < c; a++) {
        DWORD pid = atoi(v[a]);
        P = OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, FALSE, pid); if (!P) { fprintf(o, "pid %lu: not opened, %lu\n", pid, GetLastError()); continue; }
        modules(); fprintf(o, "==== pid %lu, %d modules\n", pid, nm);
        if (q(5, buf, sizeof buf, &g) < 0) { fprintf(o, "no list\n"); break; }
        for (e = buf; *(DWORD *)(e + 0x44) != pid; e += *(ULONG *)e) if (!*(ULONG *)e) { e = NULL; break; }
        if (!e) { fprintf(o, "not in the list\n"); continue; }
        for (t = 0; t < *(ULONG *)(e + 4); t++) {
            BYTE *th = e + 0x88 + t * 0x40; DWORD tid = *(DWORD *)(th + 0x24); HANDLE h = NULL; CONTEXT x; DWORD got = 0; struct { ULONG l; HANDLE r; void *nn; ULONG at; void *s, *qos; } oa; struct { DWORD p, t; } id;
            memset(&oa, 0, sizeof oa); oa.l = sizeof oa; id.p = 0; id.t = tid;
            fprintf(o, "-- tid %lu state %lu wait %lu switches %lu cpu %lu ms prio %ld", tid, *(DWORD *)(th + 0x34), *(DWORD *)(th + 0x38), *(DWORD *)(th + 0x30), (DWORD)((*(__int64 *)th + *(__int64 *)(th + 8)) / 10000), *(LONG *)(th + 0x28));
            if (ot(&h, THREAD_GET_CONTEXT | THREAD_SUSPEND_RESUME, &oa, &id) < 0) { fprintf(o, " (not opened)\n"); continue; }
            SuspendThread(h); memset(&x, 0, sizeof x); x.ContextFlags = CONTEXT_CONTROL | CONTEXT_INTEGER; GetThreadContext(h, &x);
            for (n = sizeof stk; n >= 0x200 && !rd(x.Esp, stk, n); n = n > 0x1000 ? n - 0x400 : n / 2) ; if (n < 0x200) n = 0;
            if (!n) { DWORD room = 0x1000 - (x.Esp & 0xFFF); if (rd(x.Esp, stk, room)) n = room; }
            ResumeThread(h); CloseHandle(h);
            k = mod(x.Eip); fprintf(o, " eip %s+%lx\n   ", k < 0 ? "?" : M[k].n, k < 0 ? x.Eip : x.Eip - M[k].b);
            for (i = 0, got = 0; i + 4 <= n && got < 60; i += 4) { DWORD w = *(DWORD *)(stk + i); k = mod(w); if (k >= 0 && w - M[k].b >= 0x1000 && called(w)) { fprintf(o, " %s+%lx", M[k].n, w - M[k].b); if (got < 14 && i + 8 <= n) { DWORD a1 = *(DWORD *)(stk + i + 4), a2 = i + 12 <= n ? *(DWORD *)(stk + i + 8) : 0, m1[2]; if (rd(a1, m1, 8)) fprintf(o, "(%lx->%lx,%lx; %lx)", a1, m1[0], m1[1], a2); else fprintf(o, "(%lx; %lx)", a1, a2); } if (++got % 6 == 0) fprintf(o, "\n   "); } }
            fprintf(o, "\n");
        }
        CloseHandle(P);
    }
    fclose(o); return 0;
}
