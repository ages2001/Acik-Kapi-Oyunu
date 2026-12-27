/* thrtop.c - RetroExtender (REX) by the Retro Driver Consortium (initial development: ages2001), GPL-2.0
 * Windows NT 3.x: which threads have the processor, and which want it and do
 * not get it?  "thrtop SECONDS": the times of all threads at the start and at
 * the end, a look at their state ten times a second in between.  Threads that
 * could run at least half of the looks and got less than 1 % are "HUNGRY". */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef LONG (WINAPI *Q)(ULONG, void *, ULONG, ULONG *);
#define RD(p, o) (*(const DWORD *)((const BYTE *)(p) + (o)))
typedef struct { DWORD pid, tid, c0, c1, base, ready, looks, sw0, sw1; } T;
static T t[1200]; static int nt; static BYTE buf[0x60000];
int main(int argc, char **argv)
{
    Q q = (Q)GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "NtQuerySystemInformation"); int s = argc > 1 ? atoi(argv[1]) : 10, k, i, j, m, all = 0; ULONG got; DWORD t0, span;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL); t0 = GetTickCount();
    for (k = 0; k <= s * 10; k++) {
        DWORD off = 0;
        if (q(5, buf, sizeof buf, &got) < 0) { printf("no answer\n"); return 1; }
        for (;;) {
            const BYTE *p = buf + off; DWORD n = RD(p, 4);
            for (i = 0; i < (int)n; i++) {
                const BYTE *x = p + 0x88 + i * 0x40; DWORD id = RD(x, 0x24), c = RD(x, 0) + RD(x, 8);
                if (!RD(x, 0x20)) continue;
                for (j = 0; j < nt && t[j].tid != id; j++) ;
                if (j == nt) { if (nt >= 1200) continue; nt++; t[j].tid = id; t[j].pid = RD(x, 0x20); t[j].c0 = c; t[j].sw0 = RD(x, 0x30); }
                t[j].c1 = c; t[j].sw1 = RD(x, 0x30); t[j].base = RD(x, 0x2C); t[j].looks++; if (RD(x, 0x34) == 1) t[j].ready++;
            }
            if (!RD(p, 0)) break; off += RD(p, 0);
        }
        Sleep(100);
    }
    span = GetTickCount() - t0;
    for (k = 0; k < 30; k++) {
        for (m = -1, j = 0; j < nt; j++) if (t[j].looks && t[j].c1 - t[j].c0 >= 100000 && (m < 0 || t[j].c1 - t[j].c0 > t[m].c1 - t[m].c0)) m = j;
        if (m < 0) break; all += (t[m].c1 - t[m].c0) / 10000;
        if (k < 14) printf("pid %4lu tid %4lu base %2lu  %3lu %%  ready in %3lu of %3lu looks, %lu switches\n", t[m].pid, t[m].tid, t[m].base, (t[m].c1 - t[m].c0) / 100 / span, t[m].ready, t[m].looks, t[m].sw1 - t[m].sw0);
        if (t[m].ready * 2 < t[m].looks || (t[m].c1 - t[m].c0) / 100 / span) t[m].looks = 0; else t[m].c1 = t[m].c0;
    }
    printf("together %lu %% of %lu ms\n", (DWORD)all * 100 / span, span);
    for (j = 0, k = 0; j < nt; j++) if (t[j].looks && t[j].ready * 2 >= t[j].looks) { k++; if (k <= 25) printf("HUNGRY pid %4lu tid %4lu base %2lu ready in %3lu of %3lu looks, %lu switches\n", t[j].pid, t[j].tid, t[j].base, t[j].ready, t[j].looks, t[j].sw1 - t[j].sw0); }
    printf("%d hungry of %d threads\n", k, nt); return 0;
}
